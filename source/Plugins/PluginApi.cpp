#include "PluginApi.h"

#include "../Audio/ScriptAudioStream.h"
#include "../Core/Charset.h"
#include "../Core/Console.h"
#include "../Core/FileMgr.h"
#include "../Core/Log.h"
#include "../Core/Platform/platform.h"
#include "../Core/Timer.h"
#include "../FrontEnd/Frontend.h"
#include "../FrontEnd/Hud.h"
#include "../FrontEnd/Messages.h"
#include "../FrontEnd/Text.h"
#include "../GUI/Windows/ConsoleWindow.h"
#include "../Scripts/Commands.h"
#include "../Scripts/CustomScript.h"
#include "../Scripts/Script.h"
#include "../Scripts/ScriptMemory.h"

#include <SDL3/SDL.h>
#include <deque>

#include <algorithm>
#include <iterator>
#include <map>
#include <string.h>
#include <string>
#include <vector>

// the last two are the timers, which run on
#define PLUGIN_THREAD_LOCALS SCRIPT_TIMERA
#define PLUGIN_MESSAGE_LENGTH 256
#define MAX_CALLBACK_DEPTH 8
// a callback that isn't done by then is cut off
#define MAX_CALLBACK_COMMANDS 1000000

// a plugin sees the start of the game's script
#define ASSERT_SCRIPT_FIELD(field, original)                                                                                                                                       \
    static_assert(offsetof(ReSAMPScript, field) == offsetof(CRunningScript, original) && sizeof(ReSAMPScript::field) == sizeof(CRunningScript::original))
ASSERT_SCRIPT_FIELD(next, pNext);
ASSERT_SCRIPT_FIELD(previous, pPrevious);
ASSERT_SCRIPT_FIELD(name, ScriptName);
ASSERT_SCRIPT_FIELD(base, BaseAddressOfThisScript);
ASSERT_SCRIPT_FIELD(pc, PCPointer);
ASSERT_SCRIPT_FIELD(stack, PCStack);
ASSERT_SCRIPT_FIELD(stackDepth, StackDepth);
ASSERT_SCRIPT_FIELD(locals, Locals);
ASSERT_SCRIPT_FIELD(active, bActive);
ASSERT_SCRIPT_FIELD(condition, CmpFlag);
ASSERT_SCRIPT_FIELD(mission, IsThisAMissionScript);
ASSERT_SCRIPT_FIELD(miniGame, bIsThisAMiniGameScript);
ASSERT_SCRIPT_FIELD(wakeTime, ActivateTime);
ASSERT_SCRIPT_FIELD(andOr, AndOrState);
ASSERT_SCRIPT_FIELD(negated, NotForLatestExpression);
ASSERT_SCRIPT_FIELD(deathArrestCheck, DeatharrestCheckEnabled);
ASSERT_SCRIPT_FIELD(deathArrestDone, DoneDeatharrest);
ASSERT_SCRIPT_FIELD(cutsceneSkip, EndOfScriptedCutscenePC);
ASSERT_SCRIPT_FIELD(missionLocals, ThisMustBeTheOnlyMissionRunning);
ASSERT_SCRIPT_FIELD(custom, IsCustomScript);
static_assert((int)RESAMP_TYPE_END == ARGLIST_END && (int)RESAMP_TYPE_FLOAT == ARGLIST_FLOAT && (int)RESAMP_TYPE_LABEL == ARGLIST_TEXT_LABEL &&
              (int)RESAMP_TYPE_STRING == ARGLIST_LONG_TEXT_LABEL && (int)RESAMP_TYPE_LABEL16 == ARGLIST_TEXT_LABEL16 &&
              (int)RESAMP_TYPE_LOCAL_LABEL16_ARRAY == ARGLIST_LOCAL_TEXT_LABEL16_ARRAY);

static CRunningScript* ToGame(ReSAMPScript* script)
{
    return (CRunningScript*)script;
}

static bool s_bScriptsStarted;

static void RunCommand(void* pThread)
{
    ((CRunningScript*)pThread)->ProcessOneCommand();
}

class CPluginThread final : public IScriptThread
{
public:
    CPluginThread(const char* name)
    {
        m_thread.Init();
        SDL_strlcpy(m_thread.ScriptName, name ? name : "plugin", sizeof(m_thread.ScriptName));
    }

    eReSAMPCall Call(uint16_t opcode, const ReSAMPArg* args, uint32_t count) override
    {
        if ((opcode & COMMAND_ID_MASK) == COMMAND_TERMINATE_THIS_SCRIPT)
            return RESAMP_CALL_FAILED;

        // a command's event (what it sends) can get back here: the outer call's code and state wait
        CRunningScript outer = m_thread;
        if (m_depth == m_frames.size())
            m_frames.emplace_back();
        SFrame& frame = m_frames[m_depth];
        m_depth++;
        frame.code.clear();
        frame.allocations.clear();
        Write(frame, &opcode, 2);
        bool bOk = WriteArgs(frame, args, count);
        bool bCondition = false;
        if (bOk)
        {
            // should it jump on or read too far
            uint16 end = COMMAND_TERMINATE_THIS_SCRIPT;
            Write(frame, &end, 2);
            bOk = Run(frame);
            bCondition = m_thread.CmpFlag;
            if (bOk)
                ReadResults(args, count);
            else
                CLog::Print("! plugin: opcode %04X crashed (a bad handle?)", opcode & COMMAND_ID_MASK);
        }
        for (uint32 address : frame.allocations)
            ScriptMemoryFree(address);
        m_depth--;
        if (m_depth > 0)
            m_thread = outer;
        if (!bOk)
            return RESAMP_CALL_FAILED;
        return bCondition ? RESAMP_CALL_TRUE : RESAMP_CALL_FALSE;
    }

    void Release() override
    {
        ScriptMemoryRemoveScript(&m_thread);
        delete this;
    }

private:
    struct SFrame
    {
        std::vector<uint8> code;
        // the long strings', freed after the call
        std::vector<uint32> allocations;
    };

    static void Write(SFrame& frame, const void* data, size_t size)
    {
        frame.code.insert(frame.code.end(), (const uint8*)data, (const uint8*)data + size);
    }

    static void Write8(SFrame& frame, uint8 value)
    {
        frame.code.push_back(value);
    }

    static bool WriteString(SFrame& frame, const ReSAMPArg& arg)
    {
        if (arg.size <= 255)
        {
            Write8(frame, ARGLIST_LONG_TEXT_LABEL);
            Write8(frame, (uint8)arg.size);
            Write(frame, arg.s, arg.size);
            return true;
        }
        uint32 address = ScriptMemoryAllocate((size_t)arg.size + 1);
        if (!address)
            return false;
        frame.allocations.push_back(address);
        memcpy(ScriptMemoryGet(address, (size_t)arg.size + 1, NULL, true), arg.s, arg.size);
        Write8(frame, ARGLIST_VALUE);
        Write(frame, &address, 4);
        return true;
    }

    // the results go to the thread's locals, a label takes two
    static bool WriteArgs(SFrame& frame, const ReSAMPArg* args, uint32 count)
    {
        uint16 local = 0;
        for (uint32 i = 0; i < count; i++)
        {
            const ReSAMPArg& arg = args[i];
            switch (arg.type)
            {
                case RESAMP_ARG_INT:
                    Write8(frame, ARGLIST_VALUE);
                    Write(frame, &arg.i, 4);
                    break;
                case RESAMP_ARG_FLOAT:
                    Write8(frame, ARGLIST_FLOAT);
                    Write(frame, &arg.f, 4);
                    break;
                case RESAMP_ARG_LABEL:
                {
                    if (arg.size >= SCRIPT_TEXT_LABEL16_LENGTH || (!arg.s && arg.size))
                        return false;
                    char label[SCRIPT_TEXT_LABEL16_LENGTH] = {};
                    if (arg.size)
                        memcpy(label, arg.s, arg.size);
                    bool bLong = arg.size >= SCRIPT_TEXT_LABEL_LENGTH;
                    Write8(frame, bLong ? ARGLIST_TEXT_LABEL16 : ARGLIST_TEXT_LABEL);
                    Write(frame, label, bLong ? SCRIPT_TEXT_LABEL16_LENGTH : SCRIPT_TEXT_LABEL_LENGTH);
                    break;
                }
                case RESAMP_ARG_STRING:
                    if ((!arg.s && arg.size) || !WriteString(frame, arg))
                        return false;
                    break;
                case RESAMP_ARG_GLOBAL:
                {
                    if (arg.i < 0 || arg.i > UINT16_MAX)
                        return false;
                    uint16 offset = (uint16)arg.i;
                    Write8(frame, ARGLIST_GLOBAL);
                    Write(frame, &offset, 2);
                    break;
                }
                case RESAMP_ARG_END:
                    Write8(frame, ARGLIST_END);
                    break;
                case RESAMP_ARG_OUT:
                case RESAMP_ARG_OUT_LABEL:
                {
                    bool bLabel = arg.type == RESAMP_ARG_OUT_LABEL;
                    uint16 size = bLabel ? 2 : 1;
                    if (!arg.out || local + size > PLUGIN_THREAD_LOCALS)
                        return false;
                    Write8(frame, bLabel ? ARGLIST_LOCAL_TEXT_LABEL_VARIABLE : ARGLIST_LOCAL);
                    Write(frame, &local, 2);
                    local += size;
                    break;
                }
                default:
                    return false;
            }
        }
        return true;
    }

    bool Run(SFrame& frame)
    {
        memset(m_thread.Locals, 0, sizeof(m_thread.Locals));
        m_thread.BaseAddressOfThisScript = frame.code.data();
        m_thread.PCPointer = frame.code.data();
        m_thread.StackDepth = 0;
        m_thread.AndOrState = 0;
        m_thread.CmpFlag = false;
        m_thread.bActive = true;
        bool bOk = RunGuarded(RunCommand, &m_thread);
        m_thread.BaseAddressOfThisScript = NULL;
        m_thread.PCPointer = NULL;
        return bOk;
    }

    void ReadResults(const ReSAMPArg* args, uint32 count)
    {
        int32 local = 0;
        for (uint32 i = 0; i < count; i++)
        {
            if (args[i].type == RESAMP_ARG_OUT)
                memcpy(args[i].out, &m_thread.Locals[local++], 4);
            else if (args[i].type == RESAMP_ARG_OUT_LABEL)
            {
                char label[SCRIPT_TEXT_LABEL_LENGTH + 1] = {};
                memcpy(label, &m_thread.Locals[local], SCRIPT_TEXT_LABEL_LENGTH);
                SDL_strlcpy((char*)args[i].out, label, args[i].size);
                local += 2;
            }
        }
    }

    CRunningScript m_thread;
    // one for each call inside another, a deque so the outer ones stay in place
    std::deque<SFrame> m_frames;
    size_t m_depth = 0;
};

struct SCallback
{
    CRunningScript* pScript;
    const bool* pDone;
    uint16 stackDepth;
};

// 0AA1, the cleo plugin's
#define CLEO_RETURN_IF_FALSE 0x0AA1

static void RunCallbackCommands(void* data)
{
    const SCallback& callback = *(SCallback*)data;
    for (int32 i = 0; !*callback.pDone; i++)
    {
        if (i == MAX_CALLBACK_COMMANDS)
        {
            CLog::Print("! script %.8s: a callback didn't return, cut off", callback.pScript->ScriptName);
            return;
        }
        // a return outside the callback's own gosubs ends the callback, not the script
        if (callback.pScript->StackDepth <= callback.stackDepth)
        {
            uint8* pPC = callback.pScript->PCPointer;
            const int32 command = CTheScripts::ReadInt16FromScript(pPC) & COMMAND_ID_MASK;
            if (command == COMMAND_RETURN || (command == CLEO_RETURN_IF_FALSE && !callback.pScript->CmpFlag))
                return;
        }
        // a wait, or the script's end
        if (callback.pScript->ProcessOneCommand())
        {
            if (!*callback.pDone && callback.pScript->bActive)
                CLog::Print("! script %.8s: waited in a callback, cut off", callback.pScript->ScriptName);
            return;
        }
    }
}

class CPluginScripts final : public IScripts
{
public:
    IScriptThread* CreateThread(const char* name) override
    {
        return s_bScriptsStarted ? new CPluginThread(name) : NULL;
    }

    int32_t* GetGlobal(uint32_t index) override
    {
        return index < SIZE_SCRIPT_SPACE / 4 ? (int32_t*)&CTheScripts::ScriptSpace[index * 4] : NULL;
    }

    bool RegisterCommand(uint16_t opcode, ReSAMPScriptProc proc, bool anyNumber) override
    {
        return proc && CCustomScripts::RegisterCommand(opcode, (CustomCommandProc)proc, anyNumber);
    }

    uint16_t GetCommand() override
    {
        return (uint16_t)CRunningScript::LastCommand;
    }

    int32_t* GetParams() override
    {
        return ScriptParams;
    }

    void CollectParams(ReSAMPScript* script, int32_t count) override
    {
        if (count > 0 && count <= NUM_SCRIPT_PARAMS)
            ToGame(script)->CollectParameters((int16)count);
    }

    void StoreParams(ReSAMPScript* script, int32_t count) override
    {
        if (count > 0 && count <= NUM_SCRIPT_PARAMS)
            ToGame(script)->StoreParameters((int16)count);
    }

    void ReadText(ReSAMPScript* script, char* buffer, uint8_t size) override
    {
        ToGame(script)->ReadTextLabelFromScript(buffer, size);
    }

    void* GetVariable(ReSAMPScript* script, uint32_t* size) override
    {
        uint8* pVariable = (uint8*)ToGame(script)->GetPointerToScriptVariable(SCOPE_DONTMATTER);
        // the globals', the mission's locals' or its own locals' end
        uint8* pMissionLocals = (uint8*)CTheScripts::LocalVariablesForCurrentMission;
        uint8* pEnd = (uint8*)(ToGame(script)->Locals + NUM_LOCAL_VARIABLES);
        if (pVariable >= CTheScripts::ScriptSpace && pVariable < CTheScripts::ScriptSpace + SIZE_SCRIPT_SPACE)
            pEnd = CTheScripts::ScriptSpace + SIZE_SCRIPT_SPACE;
        else if (pVariable >= pMissionLocals && pVariable < pMissionLocals + sizeof(CTheScripts::LocalVariablesForCurrentMission))
            pEnd = pMissionLocals + sizeof(CTheScripts::LocalVariablesForCurrentMission);
        if (size)
            *size = pVariable && pEnd > pVariable ? (uint32_t)(pEnd - pVariable) : 0;
        return pVariable;
    }

    void PassParams(ReSAMPScript* script, ReSAMPScript* to) override
    {
        ToGame(script)->ReadParametersForNewlyStartedScript(ToGame(to));
    }

    void SetCondition(ReSAMPScript* script, bool condition) override
    {
        ToGame(script)->UpdateCompareFlag(condition);
    }

    void Jump(ReSAMPScript* script, int32_t label) override
    {
        ToGame(script)->UpdatePC(label);
    }

    void NotSupported(ReSAMPScript* script, uint16_t opcode) override
    {
        ToGame(script)->CommandNotSupported(opcode);
    }

    int32_t* GetLocals(ReSAMPScript* script) override
    {
        return ToGame(script)->GetPointerToLocalVariable(0);
    }

    ReSAMPScript* GetFirst() override
    {
        return (ReSAMPScript*)CTheScripts::pActiveScripts;
    }

    ReSAMPScript* CreateScript(const char* name, const void* code, uint32_t size, uint32_t start, bool mission) override
    {
        return (ReSAMPScript*)CCustomScripts::StartCode((const uint8*)code, size, start, name, mission);
    }

    void EndScript(ReSAMPScript* script) override
    {
        if (CCustomScript* pCustom = CCustomScripts::AsCustom(ToGame(script)))
            CCustomScripts::Terminate(pCustom);
    }

    bool RunCallback(ReSAMPScript* script, int32_t label, const bool* done) override
    {
        CRunningScript* pScript = ToGame(script);
        if (!pScript->bActive || m_callbackDepth >= MAX_CALLBACK_DEPTH)
            return false;
        uint8* pPC = pScript->PCPointer;
        uint8* aStack[MAX_STACK_DEPTH];
        memcpy(aStack, pScript->PCStack, sizeof(aStack));
        uint16 stackDepth = pScript->StackDepth;
        bool bCondition = pScript->CmpFlag;
        uint16 andOr = pScript->AndOrState;
        bool bNegated = pScript->NotForLatestExpression;
        uint32 wakeTime = pScript->ActivateTime;
        int16 command = CRunningScript::LastCommand;

        m_callbackDepth++;
        SCallback callback = {pScript, done, stackDepth};
        pScript->UpdatePC(label);
        pScript->AndOrState = 0;
        pScript->NotForLatestExpression = false;
        if (!RunGuarded(RunCallbackCommands, &callback))
            CLog::Print("! script %.8s: a callback crashed in opcode %04X", pScript->ScriptName, CRunningScript::LastCommand);
        m_callbackDepth--;

        pScript->PCPointer = pPC;
        memcpy(pScript->PCStack, aStack, sizeof(aStack));
        pScript->StackDepth = stackDepth;
        pScript->CmpFlag = bCondition;
        pScript->AndOrState = andOr;
        pScript->NotForLatestExpression = bNegated;
        pScript->ActivateTime = wakeTime;
        CRunningScript::LastCommand = command;
        return *done;
    }

private:
    int32 m_callbackDepth = 0;
};

class CPluginScriptMemory final : public IScriptMemory
{
public:
    uint32_t Allocate(uint32_t size) override
    {
        return ScriptMemoryAllocate(size);
    }

    bool Free(uint32_t address) override
    {
        return ScriptMemoryFree(address);
    }

    void* GetPointer(uint32_t address, uint32_t size, bool write) override
    {
        return ScriptMemoryGet(address, size, NULL, write);
    }

    uint32_t GetSize(uint32_t address) override
    {
        size_t available = 0;
        ScriptMemoryGet(address, 1, &available);
        return (uint32_t)available;
    }

    bool IsHostPointer(uint64_t address) override
    {
        return ScriptMemoryIsHostPointer(address);
    }

    uint32_t GetAddress(const void* pointer) override
    {
        return ScriptMemoryAddressOf(pointer);
    }

    uint32_t Read(uint32_t address, uint32_t size) override
    {
        return ScriptMemoryRead(address, (int32)SDL_min(size, 4u));
    }

    void Write(uint32_t address, uint32_t size, uint32_t value) override
    {
        ScriptMemoryWrite(address, (int32)SDL_min(size, 4u), value);
    }

    uint32_t Map(void* pointer, uint32_t size, bool writable) override
    {
        return ScriptMemoryMap(pointer, size, writable);
    }

    void Unmap(uint32_t address) override
    {
        ScriptMemoryUnmap(address);
    }

    uint32_t GetScriptAddress(ReSAMPScript* script) override
    {
        return ScriptMemoryScriptAddress(ToGame(script));
    }

    ReSAMPScript* GetScript(uint32_t address) override
    {
        return address ? (ReSAMPScript*)ScriptMemoryScriptAt(address) : NULL;
    }
};

struct SPluginCommand
{
    ReSAMPCommandProc proc;
    void* user;
};
static std::map<std::string, SPluginCommand> s_commands;

static void RunPluginCommand(const char* name, const char* params)
{
    auto it = s_commands.find(name);
    if (it == s_commands.end())
        return;
    // it may remove itself
    SPluginCommand command = it->second;
    command.proc(command.user, name, params);
}

class CPluginConsole final : public IConsole
{
public:
    void Print(const char* text) override
    {
        CLog::Print("%s", text);
    }

    bool AddCommand(const char* name, const char* description, ReSAMPCommandProc proc, void* user) override
    {
        if (!name || !*name || !proc || CConsole::HasCommand(name))
            return false;
        s_commands[name] = {proc, user};
        CConsole::AddNamedCommand(name, description, RunPluginCommand);
        return true;
    }

    bool RemoveCommand(const char* name) override
    {
        return name && s_commands.erase(name) && CConsole::RemoveCommand(name);
    }

    bool HasCommand(const char* name) override
    {
        return CConsole::HasCommand(name);
    }

    void SetCommandDescription(const char* name, const char* description) override
    {
        CConsole::SetCommandDescription(name, description);
    }

    void Execute(const char* text) override
    {
        CConsole::Execute(text);
    }

    bool IsOpen() override
    {
        return CConsoleWindow::IsOpen();
    }
};

class CPluginFiles final : public IFiles
{
public:
    bool ResolvePath(const char* path, char* buffer, uint32_t size) override
    {
        const char* resolved = ResolveGamePath(path, buffer, size);
        if (resolved == buffer)
            return true;
        return SDL_strlcpy(buffer, resolved, size) < size;
    }

    eReSAMPPath GetPathType(const char* path) override
    {
        switch (::GetPathType(path))
        {
            case PATH_FILE:
                return RESAMP_PATH_FILE;
            case PATH_DIRECTORY:
                return RESAMP_PATH_DIRECTORY;
            default:
                return RESAMP_PATH_NONE;
        }
    }

    bool MakeDirectory(const char* path) override
    {
        return ::MakeDirectory(path);
    }

    void* OpenDirectory(const char* path) override
    {
        return ::OpenDirectory(path);
    }

    bool ReadDirectory(void* directory, char* name, uint32_t size, bool* isDirectory) override
    {
        DirectoryEntry entry;
        if (!::ReadDirectory((Directory*)directory, &entry))
            return false;
        SDL_strlcpy(name, entry.name, size);
        if (isDirectory)
            *isDirectory = entry.isDirectory;
        return true;
    }

    void CloseDirectory(void* directory) override
    {
        ::CloseDirectory((Directory*)directory);
    }

    const char* GetUserFolder(eReSAMPFolder folder) override
    {
        static const SDL_Folder folders[] = {SDL_FOLDER_HOME, SDL_FOLDER_DESKTOP, SDL_FOLDER_DOCUMENTS, SDL_FOLDER_MUSIC, SDL_FOLDER_PICTURES, SDL_FOLDER_VIDEOS};
        if (folder < 0 || folder >= (int32)SDL_arraysize(folders))
            return NULL;
        return SDL_GetUserFolder(folders[folder]);
    }

    const char* GetUserDirectory() override
    {
        return CFileMgr::GetUserDirectory();
    }
};

class CPluginText final : public IText
{
public:
    uint32_t ToUtf8(const char* text, char* buffer, uint32_t size) override
    {
        return (uint32_t)ServerToUtf8(text, buffer, size);
    }

    uint32_t FromUtf8(const char* text, char* buffer, uint32_t size) override
    {
        return (uint32_t)Utf8ToServer(text, buffer, size);
    }

    const char* GetGameText(const char* key) override
    {
        return TheText.Get(key);
    }

    void SetGameText(const char* key, const char* text) override
    {
        TheText.SetCustom(key, text);
    }

    void RemoveGameText(const char* key) override
    {
        TheText.RemoveCustom(key);
    }

    void ShowHelp(const char* text) override
    {
        SDL_strlcpy(m_szHelp, text, sizeof(m_szHelp));
        CHud::SetHelpMessage(m_szHelp, false, false);
    }

    void ShowBigMessage(const char* text, int32_t time, int32_t style) override
    {
        if (style < 0 || style >= NUM_BIG_MESSAGE_ROWS)
            return;
        SDL_strlcpy(m_aBigMessages[style], text, sizeof(m_aBigMessages[0]));
        CMessages::AddBigMessage(m_aBigMessages[style], time, style);
    }

    void ShowMessage(const char* text, int32_t time, bool now) override
    {
        if (now)
        {
            SDL_strlcpy(m_szMessageNow, text, sizeof(m_szMessageNow));
            CMessages::AddMessageJumpQ(m_szMessageNow, time, 0);
            return;
        }
        SDL_strlcpy(m_szMessage, text, sizeof(m_szMessage));
        CMessages::AddMessage(m_szMessage, time, 0);
    }

private:
    // the messages keep the pointer
    char m_szHelp[PLUGIN_MESSAGE_LENGTH];
    char m_aBigMessages[NUM_BIG_MESSAGE_ROWS][PLUGIN_MESSAGE_LENGTH];
    char m_szMessage[PLUGIN_MESSAGE_LENGTH];
    char m_szMessageNow[PLUGIN_MESSAGE_LENGTH];
};

class CPluginAudio final : public IAudio
{
public:
    int32_t Load(const char* path, bool is3d) override
    {
        return ScriptAudioStreamLoad(path, is3d);
    }

    int32_t LoadMemory(const void* data, uint32_t size, bool is3d) override
    {
        return ScriptAudioStreamLoadMemory(data, size, is3d);
    }

    void Release(int32_t stream) override
    {
        ScriptAudioStreamRelease(stream);
    }

    bool Exists(int32_t stream) override
    {
        return ScriptAudioStreamExists(stream);
    }

    void SetAction(int32_t stream, int32_t action) override
    {
        ScriptAudioStreamAction(stream, action);
    }

    int32_t GetState(int32_t stream) override
    {
        return ScriptAudioStreamGetState(stream);
    }

    int32_t GetLength(int32_t stream) override
    {
        return ScriptAudioStreamGetLength(stream);
    }

    float GetVolume(int32_t stream) override
    {
        return ScriptAudioStreamGetVolume(stream);
    }

    void SetVolume(int32_t stream, float volume) override
    {
        ScriptAudioStreamSetVolume(stream, volume);
    }

    void SetLooped(int32_t stream, bool looped) override
    {
        ScriptAudioStreamSetLooped(stream, looped);
    }

    void SetPosition(int32_t stream, const float* position) override
    {
        ScriptAudioStreamLink(stream, NULL);
        ScriptAudioStreamSetPosition(stream, CVector(position[0], position[1], position[2]));
    }

    void SetEntity(int32_t stream, eReSAMPEntity type, int32_t handle) override
    {
        ScriptAudioStreamLink(stream, PluginApiGetEntity(type, handle));
    }
};

class CPluginReSAMP final : public IReSAMP
{
public:
    uint32_t GetApiVersion() override
    {
        return RESAMP_API_VERSION;
    }

    const char* GetGameDirectory() override
    {
        if (!m_directory[0] && !GetWorkingDirectory(m_directory, sizeof(m_directory)))
            strcpy(m_directory, ".");
        return m_directory;
    }

    bool IsPaused() override
    {
        return FrontEndMenuManager.m_bMenuActive || TIMER_PAUSED;
    }

    bool IsMenuOpen() override
    {
        return FrontEndMenuManager.m_bMenuActive;
    }

    float GetTimeStep() override
    {
        return CTimer::ms_fTimeStep;
    }

    IConsole* GetConsole() override
    {
        return &m_console;
    }

    IScripts* GetScripts() override
    {
        return &m_scripts;
    }

    IScriptMemory* GetScriptMemory() override
    {
        return &m_scriptMemory;
    }

    IFiles* GetFiles() override
    {
        return &m_files;
    }

    IText* GetText() override
    {
        return &m_text;
    }

    IEntities* GetEntities() override
    {
        return PluginApiGetEntities();
    }

    IWorld* GetWorld() override
    {
        return PluginApiGetWorld();
    }

    IAudio* GetAudio() override
    {
        return &m_audio;
    }

    IInput* GetInput() override
    {
        return PluginApiGetInput();
    }

    IRender* GetRender() override
    {
        return PluginApiGetRender();
    }

    ISamp* GetSamp() override
    {
        return PluginApiGetSamp();
    }

    ISampScreen* GetSampScreen() override
    {
        return PluginApiGetSampScreen();
    }

    IGui* GetGui() override
    {
        return PluginApiGetGui();
    }

    IPeds* GetPeds() override
    {
        return PluginApiGetPeds();
    }

    IVehicles* GetVehicles() override
    {
        return PluginApiGetVehicles();
    }

    ICamera* GetCamera() override
    {
        return PluginApiGetCamera();
    }

private:
    char m_directory[GAME_MAX_PATH] = {};
    CPluginConsole m_console;
    CPluginScripts m_scripts;
    CPluginScriptMemory m_scriptMemory;
    CPluginFiles m_files;
    CPluginText m_text;
    CPluginAudio m_audio;
};

IReSAMP* GetPluginApi()
{
    static CPluginReSAMP s_api;
    return &s_api;
}

// the texts and rectangles the plugins' commands made: CTheScripts::Process clears them after the plugins' frame, so
// they go back after that
static std::vector<intro_text_line> s_introTexts;
static std::vector<intro_script_rectangle> s_introRectangles;
// the last frame's, put aside while the plugins run: with them in the lists the plugins had room for less every other
// frame
static intro_text_line s_lastTexts[NUM_INTRO_TEXT_LINES + 1];
static intro_script_rectangle s_lastRectangles[NUM_INTRO_RECTANGLES + 1];
static uint16 s_nNumTexts;
static uint16 s_nNumRectangles;

void PluginApiBeginFrame()
{
    s_bScriptsStarted = true;
    s_nNumTexts = CTheScripts::NumberOfIntroTextLinesThisFrame;
    s_nNumRectangles = CTheScripts::NumberOfIntroRectanglesThisFrame;
    std::copy(std::begin(CTheScripts::IntroTextLines), std::end(CTheScripts::IntroTextLines), s_lastTexts);
    std::copy(std::begin(CTheScripts::IntroRectangles), std::end(CTheScripts::IntroRectangles), s_lastRectangles);
    CTheScripts::ClearIntroTextsAndRectangles();
}

void PluginApiEndFrame()
{
    s_introTexts.assign(CTheScripts::IntroTextLines, CTheScripts::IntroTextLines + CTheScripts::NumberOfIntroTextLinesThisFrame);
    s_introRectangles.assign(CTheScripts::IntroRectangles, CTheScripts::IntroRectangles + CTheScripts::NumberOfIntroRectanglesThisFrame);
    std::copy(std::begin(s_lastTexts), std::end(s_lastTexts), CTheScripts::IntroTextLines);
    std::copy(std::begin(s_lastRectangles), std::end(s_lastRectangles), CTheScripts::IntroRectangles);
    CTheScripts::NumberOfIntroTextLinesThisFrame = s_nNumTexts;
    CTheScripts::NumberOfIntroRectanglesThisFrame = s_nNumRectangles;
}

void PluginApiSubmitDraws()
{
    for (const intro_text_line& text : s_introTexts)
        if (CTheScripts::NumberOfIntroTextLinesThisFrame < NUM_INTRO_TEXT_LINES)
            CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame++] = text;
    for (const intro_script_rectangle& rectangle : s_introRectangles)
        if (CTheScripts::NumberOfIntroRectanglesThisFrame < NUM_INTRO_RECTANGLES)
            CTheScripts::IntroRectangles[CTheScripts::NumberOfIntroRectanglesThisFrame++] = rectangle;
    // with 03f0 off the lists aren't cleared any more, and its last clear came before these: one more
    if (CTheScripts::UseTextCommands == 0 && (!s_introTexts.empty() || !s_introRectangles.empty()))
        CTheScripts::UseTextCommands = 1;
    s_introTexts.clear();
    s_introRectangles.clear();
}

void PluginApiInitialise()
{
    // moonloader's lua takes low addresses, the scripts' are kept free before it's loaded
    ScriptMemoryReserve();
}
