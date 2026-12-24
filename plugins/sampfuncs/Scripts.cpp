// what the scripts have among themselves: threads, shared variables and functions, console commands, timers and keys
#include "SampFuncs.h"

#include <Core/_crt_extensions.h>
#include <chrono>
#include <unordered_map>

#include <algorithm>
#include <map>
#include <string.h>
#include <vector>

struct tScriptData
{
    // 0BFA's locals
    int32 aSavedLocals[32];
    // 0BDE's, with what its wait was
    bool bPaused;
    uint32 savedActivateTime;
};

// zeroed when it's new
static std::unordered_map<CScript*, tScriptData> s_ScriptData;

static tScriptData& GetScriptData(CScript* pScript)
{
    return s_ScriptData[pScript];
}

// a script argument: 0 for this one, else its address (0A9F's)
static CScript* GetScriptArg(CScript* pScript, int32 address)
{
    return address ? g_memory->GetScript((uint32)address) : pScript;
}

// scripts

// 0BDE=1,pause_thread %1d%
static int8 CmdPauseScript(CScript* pScript)
{
    CScript* pTarget = GetScriptArg(pScript, ReadInt(pScript));
    if (pTarget)
    {
        tScriptData& data = GetScriptData(pTarget);
        if (!data.bPaused)
        {
            data.bPaused = true;
            data.savedActivateTime = pTarget->wakeTime;
            pTarget->wakeTime = 0xFFFFFFFF;
        }
    }
    // the rest of the frame goes too, as sampfuncs' did
    return 1;
}

// 0BDF=1,resume_thread %1d%
static int8 CmdResumeScript(CScript* pScript)
{
    CScript* pTarget = GetScriptArg(pScript, ReadInt(pScript));
    if (pTarget)
    {
        tScriptData& data = GetScriptData(pTarget);
        if (data.bPaused)
        {
            data.bPaused = false;
            pTarget->wakeTime = data.savedActivateTime;
        }
    }
    return 0;
}

// 0BFA=0,push_local_variables
static int8 CmdPushLocals(CScript* pScript)
{
    tScriptData& data = GetScriptData(pScript);
    memcpy(data.aSavedLocals, g_scripts->GetLocals(pScript), sizeof(data.aSavedLocals));
    return 0;
}

// 0BFB=0,pop_local_variables
static int8 CmdPopLocals(CScript* pScript)
{
    tScriptData& data = GetScriptData(pScript);
    memcpy(g_scripts->GetLocals(pScript), data.aSavedLocals, sizeof(data.aSavedLocals));
    return 0;
}

// custom global variables

enum
{
    SCOPE_NONE,
    SCOPE_READ,
    SCOPE_READ_WRITE
};

struct tGlobalVariable
{
    int32 value;
    CScript* pOwner;
    int32 scope;
    std::unordered_map<CScript*, int32> scopes;
};

static std::map<std::string, tGlobalVariable> s_GlobalVariables;

// what a script may do with it: false if neither
static bool GetGlobalVariableAccess(const tGlobalVariable& variable, CScript* pScript, bool* pbRead, bool* pbWrite)
{
    int32 scope = variable.scope;
    if (pScript == variable.pOwner)
        scope = SCOPE_READ_WRITE;
    else
    {
        auto it = variable.scopes.find(pScript);
        if (it != variable.scopes.end())
            scope = it->second;
    }
    *pbRead = scope != SCOPE_NONE;
    *pbWrite = scope == SCOPE_READ_WRITE;
    return scope != SCOPE_NONE;
}

static tGlobalVariable* FindGlobalVariable(const std::string& name)
{
    auto it = s_GlobalVariables.find(name);
    return it != s_GlobalVariables.end() ? &it->second : NULL;
}

// 0BFC=2,set_global_var %1d% = %2d%
static int8 CmdSetGlobalVariable(CScript* pScript)
{
    std::string name = ReadString(pScript);
    int32 value = ReadInt(pScript);
    bool bResult = false;
    if (!name.empty())
    {
        if (tGlobalVariable* pVariable = FindGlobalVariable(name))
        {
            bool bRead, bWrite;
            GetGlobalVariableAccess(*pVariable, pScript, &bRead, &bWrite);
            if (bWrite)
            {
                pVariable->value = value;
                bResult = true;
            }
        }
        else
        {
            tGlobalVariable& variable = s_GlobalVariables[name];
            variable.value = value;
            variable.pOwner = pScript;
            variable.scope = SCOPE_READ_WRITE;
            bResult = true;
        }
    }
    SetCondition(pScript, bResult);
    return 0;
}

// 0BFD=2,%2d% = get_global_var %1d%
static int8 CmdGetGlobalVariable(CScript* pScript)
{
    std::string name = ReadString(pScript);
    int32 value = 0;
    bool bResult = false;
    if (tGlobalVariable* pVariable = FindGlobalVariable(name))
    {
        bool bRead, bWrite;
        GetGlobalVariableAccess(*pVariable, pScript, &bRead, &bWrite);
        if (bRead)
        {
            value = pVariable->value;
            bResult = true;
        }
    }
    WriteInt(pScript, value);
    SetCondition(pScript, bResult);
    return 0;
}

// 0C5F=1,is_global_var_exists %1d%
static int8 CmdDoesGlobalVariableExist(CScript* pScript)
{
    SetCondition(pScript, FindGlobalVariable(ReadString(pScript)) != NULL);
    return 0;
}

// 0C60=4,set_global_var %1d% access_for_thread %2d% read %3d% write %4d%
static int8 CmdSetGlobalVariableScope(CScript* pScript)
{
    std::string name = ReadString(pScript);
    int32 thread = ReadInt(pScript);
    bool bRead = ReadInt(pScript) != 0;
    bool bWrite = ReadInt(pScript) != 0;
    tGlobalVariable* pVariable = FindGlobalVariable(name);
    // only its owner sets it, for the others: 0 for all of them
    CScript* pTarget = thread ? g_memory->GetScript((uint32)thread) : NULL;
    bool bResult = pVariable && pVariable->pOwner == pScript && (!thread || (pTarget && pTarget != pScript));
    if (bResult)
    {
        int32 scope = bWrite ? SCOPE_READ_WRITE : bRead ? SCOPE_READ : SCOPE_NONE;
        if (pTarget)
            pVariable->scopes[pTarget] = scope;
        else
            pVariable->scope = scope;
    }
    SetCondition(pScript, bResult);
    return 0;
}

// 0C61=4,get_global_var %1d% access_for_thread %2d% read_to %3d% write_to %4d%
static int8 CmdGetGlobalVariableScope(CScript* pScript)
{
    std::string name = ReadString(pScript);
    int32 thread = ReadInt(pScript);
    bool bRead = false, bWrite = false, bResult = false;
    if (tGlobalVariable* pVariable = FindGlobalVariable(name))
        bResult = GetGlobalVariableAccess(*pVariable, thread ? g_memory->GetScript((uint32)thread) : pScript, &bRead, &bWrite);
    WriteInt(pScript, bRead);
    WriteInt(pScript, bWrite);
    SetCondition(pScript, bResult);
    return 0;
}

// misc

// milliseconds
static uint32 GetTicks()
{
    static const auto start = std::chrono::steady_clock::now();
    return (uint32)std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start).count();
}

// 0BFE=1,%1d% = get_tick_count
static int8 CmdGetTickCount(CScript* pScript)
{
    WriteInt(pScript, (int32)GetTicks());
    return 0;
}

// gta's CColPoint
struct tColPoint
{
    float position[3];
    float pad0;
    float normal[3];
    float pad1;
    uint8 surfaceA;
    uint8 pieceA;
    uint8 lightA;
    uint8 surfaceB;
    uint8 pieceB;
    uint8 lightB;
    uint8 pad2[2];
    float depth;
};
static_assert(sizeof(tColPoint) == 0x2C);

// 0BFF=15,%15d% = process_line_of_sight %1d% %2d% %3d% %4d% %5d% %6d% flags %7d% %8d% %9d% %10d% %11d% %12d% %13d% colpoint %14d%
static int8 CmdProcessLineOfSight(CScript* pScript)
{
    float start[3], end[3];
    for (float& value : start)
        value = ReadFloat(pScript);
    for (float& value : end)
        value = ReadFloat(pScript);
    // in eReSAMPSight's order
    uint32 flags = 0;
    for (int32 i = 0; i < 7; i++)
        flags |= (uint32)(ReadInt(pScript) != 0) << i;
    uint32 colPoint = (uint32)ReadInt(pScript);
    ReSAMPHit hit;
    bool bResult = g_resamp->GetWorld()->FindHit(start, end, flags, &hit);
    uint8* pDest = bResult && colPoint ? GetMemory(colPoint, sizeof(tColPoint), NULL, true) : NULL;
    if (pDest)
    {
        tColPoint point = {};
        memcpy(point.position, hit.position, sizeof(point.position));
        memcpy(point.normal, hit.normal, sizeof(point.normal));
        point.surfaceA = (uint8)hit.lineSurface;
        point.pieceA = (uint8)hit.linePiece;
        point.lightA = (uint8)hit.lineLight;
        point.surfaceB = (uint8)hit.surface;
        point.pieceB = (uint8)hit.piece;
        point.lightB = (uint8)hit.light;
        point.depth = hit.depth;
        memcpy(pDest, &point, sizeof(point));
    }
    WriteInt(pScript, bResult ? (int32)hit.entityAddress : 0);
    SetCondition(pScript, bResult);
    return 0;
}

// custom global functions: run there and then in their script, the arguments in its first locals (kept around
// the call), what 0C36 returns into the caller's outputs

#define MAX_FUNCTION_ARGS 32

struct tGlobalFunction
{
    CScript* pScript;
    int32 label;
};

static std::map<std::string, tGlobalFunction> s_GlobalFunctions;
static std::vector<int32> s_FunctionReturns;

// 0C34=2,register_global_function %1d% label %2p%
static int8 CmdRegisterGlobalFunction(CScript* pScript)
{
    std::string name = ReadString(pScript);
    int32 label = ReadInt(pScript);
    bool bResult = !name.empty() && s_GlobalFunctions.find(name) == s_GlobalFunctions.end();
    if (bResult)
        s_GlobalFunctions[name] = {pScript, label};
    SetCondition(pScript, bResult);
    return 0;
}

// 0C35=-1,call_global_function %1d% num_params %2d% (the params, then the return variables)
static int8 CmdCallGlobalFunction(CScript* pScript)
{
    std::string name = ReadString(pScript);
    int32 count = ReadInt(pScript);
    int32 aArgs[MAX_FUNCTION_ARGS] = {};
    for (int32 i = 0; i < count; i++)
    {
        int32 value = GetArgType(pScript) == RESAMP_TYPE_END ? 0 : ReadInt(pScript);
        if (i < MAX_FUNCTION_ARGS)
            aArgs[i] = value;
    }
    auto it = s_GlobalFunctions.find(name);
    bool bResult = false;
    if (it != s_GlobalFunctions.end() && it->second.pScript->active)
    {
        tGlobalFunction function = it->second;
        int32* pLocals = g_scripts->GetLocals(function.pScript);
        int32 aSavedLocals[MAX_FUNCTION_ARGS];
        memcpy(aSavedLocals, pLocals, sizeof(aSavedLocals));
        memset(pLocals, 0, sizeof(aSavedLocals));
        memcpy(pLocals, aArgs, std::clamp(count, 0, MAX_FUNCTION_ARGS) * sizeof(int32));
        s_FunctionReturns.clear();
        bResult = RunCallback(function.pScript, function.label) == CALLBACK_FUNCTION_RETURN;
        std::vector<int32> returns = s_FunctionReturns;
        memcpy(g_scripts->GetLocals(function.pScript), aSavedLocals, sizeof(aSavedLocals));
        for (size_t i = 0; bResult && i < returns.size() && GetArgType(pScript) != RESAMP_TYPE_END; i++)
            WriteInt(pScript, returns[i]);
    }
    SkipUnusedArgs(pScript);
    SetCondition(pScript, bResult);
    return 0;
}

// 0C36=-1,global_function_return num_ret %1d% (the values)
static int8 CmdGlobalFunctionReturn(CScript* pScript)
{
    int32 count = ReadInt(pScript);
    std::vector<int32> returns;
    for (int32 i = 0; i < count && GetArgType(pScript) != RESAMP_TYPE_END; i++)
        returns.push_back(ReadInt(pScript));
    SkipUnusedArgs(pScript);
    bool bResult = EndCallback(pScript, CALLBACK_FUNCTION_RETURN);
    if (bResult)
        s_FunctionReturns = returns;
    SetCondition(pScript, bResult);
    return 0;
}

// 0C37=1,is_global_function_registered %1d%
static int8 CmdIsGlobalFunctionRegistered(CScript* pScript)
{
    SetCondition(pScript, s_GlobalFunctions.find(ReadString(pScript)) != s_GlobalFunctions.end());
    return 0;
}

// 0C38=3,get_global_function %1d% thread %2d% label %3d%
static int8 CmdGetGlobalFunctionOrigin(CScript* pScript)
{
    auto it = s_GlobalFunctions.find(ReadString(pScript));
    bool bResult = it != s_GlobalFunctions.end();
    WriteInt(pScript, bResult ? (int32)g_memory->GetScriptAddress(it->second.pScript) : 0);
    WriteInt(pScript, bResult ? it->second.label : 0);
    SetCondition(pScript, bResult);
    return 0;
}

// 0C39=1,unregister_global_function %1d%
static int8 CmdUnregisterGlobalFunction(CScript* pScript)
{
    s_GlobalFunctions.erase(ReadString(pScript));
    return 0;
}

// console commands

struct tConsoleCommand
{
    CScript* pScript;
    int32 label;
};

static std::map<std::string, tConsoleCommand> s_ConsoleCommands;

static void OnConsoleCommand(void*, const char* pName, const char* pParams)
{
    auto it = s_ConsoleCommands.find(pName);
    if (it == s_ConsoleCommands.end())
        return;
    SetCommandParams(FromUtf8(pParams).c_str());
    tConsoleCommand command = it->second;
    RunCallback(command.pScript, command.label);
}

// 0C62=1,execute_console_command %1d%
static int8 CmdExecuteConsoleCommand(CScript* pScript)
{
    std::string text = ReadString(pScript);
    g_resamp->GetConsole()->Execute(ToUtf8(text.c_str()).c_str());
    return 0;
}

// 0C63=2,register_console_command %1d% to_label %2p%
static int8 CmdRegisterConsoleCommand(CScript* pScript)
{
    std::string name = ToUtf8(ReadString(pScript).c_str());
    int32 label = ReadInt(pScript);
    bool bResult = !name.empty() && g_resamp->GetConsole()->AddCommand(name.c_str(), "", OnConsoleCommand, NULL);
    if (bResult)
        s_ConsoleCommands[name] = {pScript, label};
    SetCondition(pScript, bResult);
    return 0;
}

static void RemoveConsoleCommand(const std::string& name)
{
    s_ConsoleCommands.erase(name);
    g_resamp->GetConsole()->RemoveCommand(name.c_str());
}

// 0C64=1,unregister_console_command %1d%
static int8 CmdUnregisterConsoleCommand(CScript* pScript)
{
    std::string name = ToUtf8(ReadString(pScript).c_str());
    bool bResult = s_ConsoleCommands.find(name) != s_ConsoleCommands.end();
    if (bResult)
        RemoveConsoleCommand(name);
    SetCondition(pScript, bResult);
    return 0;
}

// 0C7E=0,is_console_open
static int8 CmdIsConsoleOpen(CScript* pScript)
{
    SetCondition(pScript, g_resamp->GetConsole()->IsOpen());
    return 0;
}

// 0C80=2,set_console_command %1d% description %2d%
static int8 CmdSetConsoleCommandDescription(CScript* pScript)
{
    std::string name = ToUtf8(ReadString(pScript).c_str());
    std::string description = ToUtf8(ReadString(pScript).c_str());
    g_resamp->GetConsole()->SetCommandDescription(name.c_str(), description.c_str());
    return 0;
}

// 0C91=1,is_console_command_defined %1d%
static int8 CmdIsConsoleCommandRegistered(CScript* pScript)
{
    SetCondition(pScript, g_resamp->GetConsole()->HasCommand(ToUtf8(ReadString(pScript).c_str()).c_str()));
    return 0;
}

// scripts started from one: a copy of the code, run from the label

// and where it started
static std::unordered_map<CScript*, size_t> s_StartedScripts;

// the rest of the arguments into the script's first locals
static void ReadLocalsArgs(CScript* pScript, CScript* pTarget)
{
    int32* pLocals = pTarget ? g_scripts->GetLocals(pTarget) : NULL;
    for (int32 i = 0; GetArgType(pScript) != RESAMP_TYPE_END; i++)
    {
        int32 value = ReadInt(pScript);
        if (pLocals && i < NUM_SCRIPT_LOCALS)
            pLocals[i] = value;
    }
    SkipUnusedArgs(pScript);
}

static CScript* StartScript(const uint8* pCode, size_t size, size_t start, CScript* pParent)
{
    if (!pCode || start >= size)
        return NULL;
    char name[SCRIPT_NAME_LENGTH + 1];
    StrCopyN(name, pParent->name, SCRIPT_NAME_LENGTH);
    CScript* pNew = g_scripts->CreateScript(name, pCode, (uint32)size, (uint32)start, false);
    if (pNew)
        s_StartedScripts[pNew] = start;
    return pNew;
}

// 0C6A=-1,%2d% = create_thread_at_label %1p% (its locals)
static int8 CmdStartScriptFromLabel(CScript* pScript)
{
    int32 label = ReadInt(pScript);
    CScript* pNew = NULL;
    // a custom script's label: negative, from its start
    if (pScript->custom && label <= 0)
        pNew = StartScript(pScript->base, g_memory->GetSize(g_memory->GetAddress(pScript->base)), (size_t)-label, pScript);
    WriteInt(pScript, pNew ? (int32)g_memory->GetScriptAddress(pNew) : 0);
    ReadLocalsArgs(pScript, pNew);
    return 0;
}

// 0C6B=-1,%2d% = create_thread_at_pointer %1d% (its locals)
static int8 CmdStartScriptFromPointer(CScript* pScript)
{
    uint32 address = (uint32)ReadInt(pScript);
    size_t available = 0;
    const uint8* pCode = address ? GetMemory(address, 1, &available) : NULL;
    CScript* pNew = StartScript(pCode, available, 0, pScript);
    WriteInt(pScript, pNew ? (int32)g_memory->GetScriptAddress(pNew) : 0);
    ReadLocalsArgs(pScript, pNew);
    return 0;
}

// 0C6C=3,thread %1d% set_local_var %2d% = %3d%
static int8 CmdSetScriptLocal(CScript* pScript)
{
    CScript* pTarget = g_memory->GetScript((uint32)ReadInt(pScript));
    int32 index = ReadInt(pScript);
    int32 value = ReadInt(pScript);
    if (pTarget && index >= 0 && index < NUM_SCRIPT_LOCALS)
        g_scripts->GetLocals(pTarget)[index] = value;
    return 0;
}

// 0C6D=3,%3d% = thread %1d% get_local_var %2d%
static int8 CmdGetScriptLocal(CScript* pScript)
{
    CScript* pTarget = g_memory->GetScript((uint32)ReadInt(pScript));
    int32 index = ReadInt(pScript);
    WriteInt(pScript, pTarget && index >= 0 && index < NUM_SCRIPT_LOCALS ? g_scripts->GetLocals(pTarget)[index] : 0);
    return 0;
}

// 0C6E=1,terminate_thread %1d%: only one started by 0C6A/0C6B
static int8 CmdTerminateStartedScript(CScript* pScript)
{
    CScript* pTarget = g_memory->GetScript((uint32)ReadInt(pScript));
    if (pTarget && s_StartedScripts.count(pTarget))
    {
        g_scripts->EndScript(pTarget);
        // the script itself: nothing more of it runs
        if (pTarget == pScript)
            return 1;
    }
    return 0;
}

// 0C6F=-1,restart_thread %1d% (its locals)
static int8 CmdRestartScript(CScript* pScript)
{
    CScript* pTarget = g_memory->GetScript((uint32)ReadInt(pScript));
    if (pTarget && pTarget->custom && pTarget->active)
    {
        auto it = s_StartedScripts.find(pTarget);
        pTarget->pc = pTarget->base + (it != s_StartedScripts.end() ? it->second : 0);
        pTarget->stackDepth = 0;
        pTarget->condition = false;
        pTarget->andOr = 0;
        pTarget->negated = false;
        pTarget->wakeTime = 0;
        memset(g_scripts->GetLocals(pTarget), 0, NUM_SCRIPT_LOCALS * sizeof(int32));
        tScriptData& data = GetScriptData(pTarget);
        data.bPaused = false;
    }
    ReadLocalsArgs(pScript, pTarget && pTarget->custom ? pTarget : NULL);
    // restarted itself: it goes on from its start next frame
    return pTarget == pScript ? 1 : 0;
}

// 1337=1,make_script_private %1d%
static int8 CmdMakeScriptPrivate(CScript* pScript)
{
    ReadInt(pScript);
    return 0;
}

// 0C92=1,%1d% = get_cleo_version
static int8 CmdGetCleoVersion(CScript* pScript)
{
    // cleo 4.4.4's
    WriteInt(pScript, 0x04040400);
    return 0;
}

// keys

static bool s_abKeysDown[256];
static bool s_abKeysDownBefore[256];

// 0C72=2,set_virtual_key %1d% down %2d%
static int8 CmdSetKeyStatus(CScript* pScript)
{
    int32 key = ReadInt(pScript);
    g_resamp->GetInput()->HoldKey(key, ReadInt(pScript) != 0);
    return 0;
}

// 0C73=2,set_char_key %1d% down %2d%
static int8 CmdSetCharacterKeyStatus(CScript* pScript)
{
    int32 key = g_resamp->GetInput()->GetCharKey(ReadInt(pScript) & 0xff);
    bool bDown = ReadInt(pScript) != 0;
    if (key)
        g_resamp->GetInput()->HoldKey(key, bDown);
    return 0;
}

// 0C89=1,key_just_pressed %1d%
static int8 CmdKeyJustPressed(CScript* pScript)
{
    int32 key = ReadInt(pScript);
    SetCondition(pScript, key > 0 && key < 256 && s_abKeysDown[key] && !s_abKeysDownBefore[key]);
    return 0;
}

static void UpdateKeys()
{
    memcpy(s_abKeysDownBefore, s_abKeysDown, sizeof(s_abKeysDown));
    g_resamp->GetInput()->GetKeysDown(s_abKeysDown);
}

// clipboard

// 0C8D=1,set_clipboard_text %1d%
static int8 CmdSetClipboardText(CScript* pScript)
{
    tStringArg str;
    ReadPointerArg(pScript, &str);
    g_resamp->GetInput()->SetClipboard(ToUtf8(str.p).c_str());
    return 0;
}

// 0C8E=2,get_clipboard_text %1d% size %2d%
static int8 CmdGetClipboardText(CScript* pScript)
{
    uint32 dest = (uint32)ReadInt(pScript);
    int32 size = ReadInt(pScript);
    size_t available = 0;
    char* pDest = dest && size > 0 ? (char*)GetMemory(dest, 1, &available, true) : NULL;
    if (pDest)
    {
        const char* pText = g_resamp->GetInput()->GetClipboard();
        StrCopy(pDest, std::min((size_t)size, available), FromUtf8(pText ? pText : "").c_str());
    }
    SetCondition(pScript, pDest != NULL);
    return 0;
}

// timers: their label runs every interval, until 0B43

struct tTimer
{
    CScript* pScript;
    int32 label;
    uint32 interval;
    uint32 start;
    bool bActive;
};

static std::map<int32, tTimer> s_Timers;
static int32 s_nLastTimer;

static void ProcessTimers()
{
    std::vector<int32> due;
    uint32 now = GetTicks();
    for (auto& it : s_Timers)
    {
        if (it.second.bActive && now - it.second.start >= it.second.interval)
            due.push_back(it.first);
    }
    for (int32 id : due)
    {
        // deleted by one before it
        auto it = s_Timers.find(id);
        if (it == s_Timers.end())
            continue;
        it->second.start = now;
        tTimer timer = it->second;
        RunCallback(timer.pScript, timer.label);
    }
}

static tTimer* ReadTimer(CScript* pScript)
{
    auto it = s_Timers.find(ReadInt(pScript));
    return it != s_Timers.end() ? &it->second : NULL;
}

// 0C74=3,%3d% = create_timer_interval %1d% on_label %2p%
static int8 CmdCreateTimer(CScript* pScript)
{
    uint32 interval = (uint32)ReadInt(pScript);
    int32 label = ReadInt(pScript);
    int32 id = ++s_nLastTimer;
    s_Timers[id] = {pScript, label, interval, GetTicks(), true};
    WriteInt(pScript, id);
    SetCondition(pScript, true);
    return 0;
}

// 0C75=1,delete_timer %1d%
static int8 CmdDeleteTimer(CScript* pScript)
{
    SetCondition(pScript, s_Timers.erase(ReadInt(pScript)) != 0);
    return 0;
}

// 0C76=1,reset_timer %1d%
static int8 CmdResetTimer(CScript* pScript)
{
    tTimer* pTimer = ReadTimer(pScript);
    if (pTimer)
        pTimer->start = GetTicks();
    SetCondition(pScript, pTimer != NULL);
    return 0;
}

// 0C77=2,set_timer %1d% interval %2d%
static int8 CmdSetTimerInterval(CScript* pScript)
{
    tTimer* pTimer = ReadTimer(pScript);
    uint32 interval = (uint32)ReadInt(pScript);
    if (pTimer)
        pTimer->interval = interval;
    SetCondition(pScript, pTimer != NULL);
    return 0;
}

// 0C78=2,set_timer %1d% active %2d%
static int8 CmdSetTimerStatus(CScript* pScript)
{
    tTimer* pTimer = ReadTimer(pScript);
    bool bActive = ReadInt(pScript) != 0;
    if (pTimer)
        pTimer->bActive = bActive;
    SetCondition(pScript, pTimer != NULL);
    return 0;
}

// 0C79=1,is_timer_active %1d%
static int8 CmdIsTimerActive(CScript* pScript)
{
    tTimer* pTimer = ReadTimer(pScript);
    SetCondition(pScript, pTimer && pTimer->bActive);
    return 0;
}

// 0C7A=2,%2d% = get_timer %1d% interval (0C7B the time since it last ran, 0C7C the time to the next)
static int8 CmdGetTimerTime(CScript* pScript)
{
    tTimer* pTimer = ReadTimer(pScript);
    uint32 value = 0;
    if (pTimer)
    {
        uint32 elapsed = GetTicks() - pTimer->start;
        if (g_scripts->GetCommand() == 0x0C7A)
            value = pTimer->interval;
        else if (g_scripts->GetCommand() == 0x0C7B)
            value = elapsed;
        else if (elapsed < pTimer->interval)
            value = pTimer->interval - elapsed;
    }
    WriteInt(pScript, (int32)value);
    SetCondition(pScript, pTimer != NULL);
    return 0;
}

void RegisterScriptCommands()
{
    static const tCommand s_aCommands[] = {
        {0x0BDE, CmdPauseScript},
        {0x0BDF, CmdResumeScript},
        {0x0BFA, CmdPushLocals},
        {0x0BFB, CmdPopLocals},
        {0x0BFC, CmdSetGlobalVariable},
        {0x0BFD, CmdGetGlobalVariable},
        {0x0BFE, CmdGetTickCount},
        {0x0BFF, CmdProcessLineOfSight},
        {0x0C34, CmdRegisterGlobalFunction},
        {0x0C35, CmdCallGlobalFunction},
        {0x0C36, CmdGlobalFunctionReturn},
        {0x0C37, CmdIsGlobalFunctionRegistered},
        {0x0C38, CmdGetGlobalFunctionOrigin},
        {0x0C39, CmdUnregisterGlobalFunction},
        {0x0C5F, CmdDoesGlobalVariableExist},
        {0x0C60, CmdSetGlobalVariableScope},
        {0x0C61, CmdGetGlobalVariableScope},
        {0x0C62, CmdExecuteConsoleCommand},
        {0x0C63, CmdRegisterConsoleCommand},
        {0x0C64, CmdUnregisterConsoleCommand},
        {0x0C6A, CmdStartScriptFromLabel},
        {0x0C6B, CmdStartScriptFromPointer},
        {0x0C6C, CmdSetScriptLocal},
        {0x0C6D, CmdGetScriptLocal},
        {0x0C6E, CmdTerminateStartedScript},
        {0x0C6F, CmdRestartScript},
        {0x0C72, CmdSetKeyStatus},
        {0x0C73, CmdSetCharacterKeyStatus},
        {0x0C74, CmdCreateTimer},
        {0x0C75, CmdDeleteTimer},
        {0x0C76, CmdResetTimer},
        {0x0C77, CmdSetTimerInterval},
        {0x0C78, CmdSetTimerStatus},
        {0x0C79, CmdIsTimerActive},
        {0x0C7A, CmdGetTimerTime},
        {0x0C7B, CmdGetTimerTime},
        {0x0C7C, CmdGetTimerTime},
        {0x0C7E, CmdIsConsoleOpen},
        {0x0C80, CmdSetConsoleCommandDescription},
        {0x0C89, CmdKeyJustPressed},
        {0x0C8D, CmdSetClipboardText},
        {0x0C8E, CmdGetClipboardText},
        {0x0C91, CmdIsConsoleCommandRegistered},
        {0x0C92, CmdGetCleoVersion},
        {0x1337, CmdMakeScriptPrivate},
    };
    RegisterCommands(s_aCommands);
}

void ScriptCommandsProcess()
{
    UpdateKeys();
    ProcessTimers();
}

void ScriptCommandsScriptEnded(CScript* pScript)
{
    for (auto it = s_GlobalFunctions.begin(); it != s_GlobalFunctions.end();)
        it = it->second.pScript == pScript ? s_GlobalFunctions.erase(it) : std::next(it);
    for (auto it = s_Timers.begin(); it != s_Timers.end();)
        it = it->second.pScript == pScript ? s_Timers.erase(it) : std::next(it);
    std::vector<std::string> commands;
    for (auto& it : s_ConsoleCommands)
    {
        if (it.second.pScript == pScript)
            commands.push_back(it.first);
    }
    for (const std::string& name : commands)
        RemoveConsoleCommand(name);
    for (auto& it : s_GlobalVariables)
    {
        if (it.second.pOwner == pScript)
            it.second.pOwner = NULL;
        it.second.scopes.erase(pScript);
    }
    s_StartedScripts.erase(pScript);
    s_ScriptData.erase(pScript);
}

void ScriptCommandsStop()
{
    while (!s_ConsoleCommands.empty())
        RemoveConsoleCommand(std::string(s_ConsoleCommands.begin()->first));
    s_GlobalFunctions.clear();
    s_FunctionReturns.clear();
    s_GlobalVariables.clear();
    s_StartedScripts.clear();
    s_Timers.clear();
    s_ScriptData.clear();
}
