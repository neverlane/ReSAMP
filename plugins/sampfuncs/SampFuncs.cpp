// the plugin itself and what its files share
#include "SampFuncs.h"

#include <Core/_crt_extensions.h>

#include <algorithm>
#include <string.h>
#include <vector>

// strings handed out as pointers: the last ones stay readable
#define NUM_STRING_SLOTS 16
#define STRING_SLOT_SIZE 4096

ISamp* g_samp;
ISampScreen* g_screen;

struct tOpcodeInfo
{
    uint16 command;
    uint8 numIn;
    uint8 numOut;
    bool bVariadic;
    const char* pName;
};

// every opcode's arguments, after sanny builder's library: those not done here still read theirs
static const tOpcodeInfo s_aOpcodes[] = {
#include "Opcodes.inc"
};

static const tOpcodeInfo* FindOpcode(int32 command)
{
    for (const tOpcodeInfo& info : s_aOpcodes)
    {
        if (info.command == command)
            return &info;
    }
    return NULL;
}

void RegisterCommands(const tCommand* commands, size_t count)
{
    for (size_t i = 0; i < count; i++)
    {
        const tOpcodeInfo* pInfo = FindOpcode(commands[i].opcode);
        g_scripts->RegisterCommand(commands[i].opcode, commands[i].proc, pInfo && pInfo->bVariadic);
    }
}

// what isn't done reads its arguments and does nothing
static int8 NotSupported(CScript* pScript)
{
    int32 command = g_scripts->GetCommand();
    static std::vector<int32> s_Told;
    const tOpcodeInfo* pInfo = FindOpcode(command);
    if (std::find(s_Told.begin(), s_Told.end(), command) == s_Told.end())
    {
        s_Told.push_back(command);
        Print("! sampfuncs: %04X %s isn't supported (%.8s)", command, pInfo ? pInfo->pName : "", pScript->name);
    }
    if (!pInfo)
    {
        SkipUnusedArgs(pScript);
        return 0;
    }
    SkipArgs(pScript, pInfo->numIn);
    if (pInfo->bVariadic)
        SkipUnusedArgs(pScript);
    for (int32 i = 0; i < pInfo->numOut; i++)
        WriteAny(pScript, 0);
    SetCondition(pScript, false);
    return 0;
}

bool IsTextLabelVariable(uint8 type)
{
    return IsVariableType(type) && !IsNumberType(type);
}

void WriteAny(CScript* pScript, int32 value, const char* pText)
{
    if (IsTextLabelVariable(GetArgType(pScript)))
        WriteStringArg(pScript, pText);
    else
        WriteInt(pScript, value);
}

std::string ReadString(CScript* pScript)
{
    char buffer[MAX_TEXT];
    const char* pText = ReadStringArg(pScript, buffer, sizeof(buffer));
    return pText ? pText : "";
}

std::string ReadFormatted(CScript* pScript)
{
    char format[MAX_TEXT];
    char out[MAX_TEXT];
    ReadStringArg(pScript, format, sizeof(format));
    FormatArgs(pScript, out, sizeof(out), format);
    SkipUnusedArgs(pScript);
    return out;
}

void ReadPointerArg(CScript* pScript, tStringArg* pArg, bool bWrite)
{
    pArg->buffer[0] = '\0';
    pArg->p = pArg->buffer;
    pArg->address = 0;
    if (!IsNumberType(GetArgType(pScript)))
    {
        ReadStringArg(pScript, pArg->buffer, sizeof(pArg->buffer));
        return;
    }
    uint32 address = (uint32)ReadInt(pScript);
    size_t available;
    char* p = (char*)GetMemory(address, 1, &available, bWrite);
    if (p && memchr(p, 0, available))
    {
        pArg->p = p;
        pArg->address = address;
    }
    else if (p)
        StrCopyN(pArg->buffer, p, available);
}

uint32 StringArgPointer(const tStringArg& arg, const char* p)
{
    if (!p)
        return 0;
    if (arg.address)
        return arg.address + (uint32)(p - arg.p);
    return StringPointer(p);
}

char* ReadDestination(CScript* pScript, size_t* pAvailable)
{
    uint32 address = (uint32)ReadInt(pScript);
    *pAvailable = 0;
    return address ? (char*)GetMemory(address, 1, pAvailable, true) : NULL;
}

static char s_aStringSlots[NUM_STRING_SLOTS][STRING_SLOT_SIZE];
static uint32 s_aStringSlotAddresses[NUM_STRING_SLOTS];
static int32 s_nNextStringSlot;

uint32 StringPointer(const char* pText)
{
    int32 slot = s_nNextStringSlot;
    s_nNextStringSlot = (s_nNextStringSlot + 1) % NUM_STRING_SLOTS;
    if (!s_aStringSlotAddresses[slot])
        s_aStringSlotAddresses[slot] = g_memory->Map(s_aStringSlots[slot], STRING_SLOT_SIZE, true);
    StrCopy(s_aStringSlots[slot], pText);
    return s_aStringSlotAddresses[slot];
}

static char s_szCommandParams[MAX_TEXT];
static uint32 s_nCommandParamsAddress;

void SetCommandParams(const char* pParams)
{
    StrCopy(s_szCommandParams, pParams);
}

uint32 GetCommandParamsAddress()
{
    if (!s_nCommandParamsAddress)
        s_nCommandParamsAddress = g_memory->Map(s_szCommandParams, sizeof(s_szCommandParams), true);
    return s_nCommandParamsAddress;
}

std::string ToUtf8(const char* pText)
{
    std::string out(strlen(pText) * 4 + 1, '\0');
    g_resamp->GetText()->ToUtf8(pText, &out[0], (uint32)out.size());
    out.resize(strlen(out.c_str()));
    return out;
}

std::string FromUtf8(const char* pText)
{
    std::string out(strlen(pText) + 1, '\0');
    g_resamp->GetText()->FromUtf8(pText, &out[0], (uint32)out.size());
    out.resize(strlen(out.c_str()));
    return out;
}

struct tCallback
{
    CScript* pScript;
    int8 result;
    bool bDone;
};

// running callbacks, the innermost last
static std::vector<tCallback*> s_Callbacks;

int8 RunCallback(CScript* pScript, int32 label)
{
    tCallback callback = {pScript, -1, false};
    s_Callbacks.push_back(&callback);
    g_scripts->RunCallback(pScript, label, &callback.bDone);
    s_Callbacks.pop_back();
    return callback.result;
}

bool EndCallback(CScript* pScript, int8 result)
{
    for (auto it = s_Callbacks.rbegin(); it != s_Callbacks.rend(); ++it)
    {
        if ((*it)->pScript == pScript)
        {
            (*it)->result = result;
            (*it)->bDone = true;
            return true;
        }
    }
    return false;
}

class CSampFuncsPlugin final : public IPlugin
{
public:
    const char* GetName() override
    {
        return "SAMPFUNCS 5.7.1";
    }

    bool OnLoad(IReSAMP* resamp) override
    {
        InitScriptArgs(resamp);
        g_samp = resamp->GetSamp();
        g_screen = resamp->GetSampScreen();
        for (const tOpcodeInfo& info : s_aOpcodes)
            g_scripts->RegisterCommand(info.command, NotSupported, info.bVariadic);
        RegisterSampCommands();
        RegisterScreenCommands();
        RegisterRakNetCommands();
        RegisterMemoryCommands();
        RegisterScriptCommands();
        RegisterDownloadCommands();
        RegisterDialogCommands();
        RegisterRenderCommands();
        return true;
    }

    void OnScriptsProcessed() override
    {
        ScriptCommandsProcess();
    }

    void OnScriptEnded(ReSAMPScript* script) override
    {
        SampScriptEnded(script);
        RakNetScriptEnded(script);
        ScriptCommandsScriptEnded(script);
        DialogScriptEnded(script);
    }

    void OnScriptsStop() override
    {
        SampStop();
        RakNetStop();
        MemoryStop();
        ScriptCommandsStop();
        DownloadStop();
        DialogStop();
        RenderStop();
        for (uint32& address : s_aStringSlotAddresses)
        {
            if (address)
                g_memory->Unmap(address);
            address = 0;
        }
        if (s_nCommandParamsAddress)
            g_memory->Unmap(s_nCommandParamsAddress);
        s_nCommandParamsAddress = 0;
    }

    bool OnNetMessage(ReSAMPNetMessage& message) override
    {
        return RakNetMessage(message);
    }

    void OnGuiDraw() override
    {
        RenderDraw();
    }

    void OnPresent() override
    {
        RenderClear();
    }

    void OnDialogResponse(int32_t id, int32_t button, int32_t item, const char* input) override
    {
        OnDialogAnswer(id, button, item, input);
    }
};

RESAMP_PLUGIN(CSampFuncsPlugin)
