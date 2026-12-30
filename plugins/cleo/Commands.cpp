// cleo 4's opcodes, from its CCustomOpcodeSystem. handles are table ids, not pointers
#include "Cleo.h"

#include <Core/_crt_extensions.h>
#include <unordered_map>

#include <algorithm>
#include <ctype.h>
#include <math.h>
#include <memory>
#include <string.h>
#include <string>
#include <vector>

// sscanf's and fscanf's variables, cleo's limit
#define MAX_SCAN_ARGS 35
#define CLEO_CALL_ARGS 32
#define NUM_NEARBY_ENTITIES 16
// an if's conditions left, in the script's andOr
#define ANDOR_ALL_MIN 1
#define ANDOR_ALL_MAX 8
#define ANDOR_ANY_MIN 21
#define ANDOR_ANY_MAX 28

static std::unordered_map<int32, FILE*> s_Files;
static int32 s_nNextFile = 1;

struct tFileSearch
{
    void* pDirectory;
    std::string mask;
};
static std::unordered_map<int32, tFileSearch> s_Searches;
static int32 s_nNextSearch = 1;

struct tScmFunction
{
    uint8* pReturn;
    int32 aSavedLocals[CLEO_CALL_ARGS];
    bool bSavedCmpFlag;
    uint16 SavedAndOrState;
    bool bSavedNot;
    // the caller's gosubs: a function can return from inside its own
    uint8* aSavedStack[SCRIPT_STACK_DEPTH];
    uint16 savedStackDepth;
    // the literal strings passed, and what was mapped for the arguments
    std::vector<std::unique_ptr<std::string>> strings;
    std::vector<uint32> mapped;
};
static std::unordered_map<CScript*, std::vector<std::unique_ptr<tScmFunction>>> s_ScmFunctions;

static int32 NextHandle(int32& next)
{
    int32 handle = next++;
    if (next <= 0)
        next = 1;
    return handle;
}

static FILE* GetFile(int32 handle)
{
    auto it = s_Files.find(handle);
    return it != s_Files.end() ? it->second : NULL;
}

static bool FileExists(const char* pPath)
{
    char resolved[MAX_RESOLVED_PATH];
    return g_resamp->GetFiles()->GetPathType(ResolvePath(pPath, resolved, sizeof(resolved))) == RESAMP_PATH_FILE;
}

// '*' and '?', case-insensitive as windows' find
static bool MatchMask(const char* pMask, const char* pName)
{
    if (*pMask == '\0')
        return *pName == '\0';
    if (*pMask == '*')
        return MatchMask(pMask + 1, pName) || (*pName && MatchMask(pMask, pName + 1));
    if (*pName == '\0')
        return false;
    if (*pMask != '?' && tolower((uint8)*pMask) != tolower((uint8)*pName))
        return false;
    return MatchMask(pMask + 1, pName + 1);
}

static bool NextSearchMatch(tFileSearch& search, char* pName, size_t size)
{
    while (g_resamp->GetFiles()->ReadDirectory(search.pDirectory, pName, (uint32)size, NULL))
    {
        if (MatchMask(search.mask.c_str(), pName))
            return true;
    }
    return false;
}

// commands without a 64-bit form: count arguments read, outputs stored as value

static int8 NotSupported(CScript* pScript, int32 numIn, int32 numOut, int32 value)
{
    TellNotSupported(pScript);
    SkipArgs(pScript, numIn);
    for (int32 i = 0; i < numOut; i++)
        WriteInt(pScript, value);
    return 0;
}

// 0A8C=4,write_memory %1d% size %2d% value %3d% virtual_protect %4d%
static int8 CmdWriteMemory(CScript* pScript)
{
    CollectParams(pScript, 4);
    WriteMemory(ScriptParams[0], ScriptParams[1], ScriptParams[2]);
    return 0;
}

// 0A8D=4,%4d% = read_memory %1d% size %2d% virtual_protect %3d%
static int8 CmdReadMemory(CScript* pScript)
{
    CollectParams(pScript, 3);
    WriteInt(pScript, ReadMemory(ScriptParams[0], ScriptParams[1]));
    return 0;
}

// 0A8E=3,%3d% = %1d% + %2d% ; int
static int8 CmdIntAdd(CScript* pScript)
{
    CollectParams(pScript, 2);
    ScriptParams[0] += ScriptParams[1];
    StoreParams(pScript, 1);
    return 0;
}

// 0A8F=3,%3d% = %1d% - %2d% ; int
static int8 CmdIntSub(CScript* pScript)
{
    CollectParams(pScript, 2);
    ScriptParams[0] -= ScriptParams[1];
    StoreParams(pScript, 1);
    return 0;
}

// 0A90=3,%3d% = %1d% * %2d% ; int
static int8 CmdIntMul(CScript* pScript)
{
    CollectParams(pScript, 2);
    ScriptParams[0] *= ScriptParams[1];
    StoreParams(pScript, 1);
    return 0;
}

// 0A91=3,%3d% = %1d% / %2d% ; int
static int8 CmdIntDiv(CScript* pScript)
{
    CollectParams(pScript, 2);
    // a division by zero (or INT_MIN / -1) faulted the original
    if (ScriptParams[1] == 0 || (ScriptParams[0] == INT32_MIN && ScriptParams[1] == -1))
        ScriptParams[0] = 0;
    else
        ScriptParams[0] /= ScriptParams[1];
    StoreParams(pScript, 1);
    return 0;
}

// 0A92=-1,create_custom_thread %1d%
static int8 CmdCreateCustomThread(CScript* pScript)
{
    char name[MAX_STRING_ARG + 1];
    ReadStringArg(pScript, name, sizeof(name));
    CScript* pNew = StartScript(name, false);
    SetCondition(pScript, pNew != NULL);
    if (pNew)
        g_scripts->PassParams(pScript, pNew);
    else
    {
        Print("! cleo: %s couldn't start %s", pScript->name, name);
        SkipUnusedArgs(pScript);
    }
    return 0;
}

// 0A93=0,end_custom_thread
static int8 CmdEndCustomThread(CScript* pScript)
{
    if (!pScript->custom || pScript->mission)
        return 0;
    g_scripts->EndScript(pScript);
    return 1;
}

// 0A94=-1,create_custom_mission %1d%
static int8 CmdCreateCustomMission(CScript* pScript)
{
    char name[MAX_STRING_ARG + 4];
    ReadStringArg(pScript, name, MAX_STRING_ARG + 1);
    strcat(name, ".cm");
    CScript* pNew = StartScript(name, true);
    SetCondition(pScript, pNew != NULL);
    if (pNew)
    {
        g_scripts->PassParams(pScript, pNew);
        memcpy(g_scripts->GetLocals(pNew), pNew->locals, SCRIPT_TIMERA * sizeof(int32));
    }
    else
    {
        Print("! cleo: %s couldn't start mission %s", pScript->name, name);
        SkipUnusedArgs(pScript);
    }
    return 0;
}

// 0A95=0,enable_thread_saving
static int8 CmdEnableThreadSaving(CScript* pScript)
{
    return 0;
}

// 0A96=2,%2d% = actor %1d% struct (0A97 car, 0A98 object): the game's memory isn't there, the pointer only goes
// back to the handle through 0AEA-0AEC
static int8 CmdEntityStruct(CScript* pScript)
{
    int32 handle = ReadInt(pScript);
    uint16 command = g_scripts->GetCommand();
    eReSAMPEntity type = command == 0x0A96 ? RESAMP_ENTITY_PED : command == 0x0A97 ? RESAMP_ENTITY_VEHICLE : RESAMP_ENTITY_OBJECT;
    WriteInt(pScript, g_resamp->GetEntities()->GetAddress(type, handle));
    return 0;
}

// 0A99=1,chdir %1b:userdir/rootdir%
static int8 CmdChangeDirectory(CScript* pScript)
{
    if (IsNumberType(GetArgType(pScript)))
    {
        if (ReadInt(pScript))
            SetDirectoryToUser();
        else
            SetDirectoryToGame();
    }
    else
    {
        char path[MAX_STRING_ARG + 1];
        ReadStringArg(pScript, path, sizeof(path));
        SetDirectory(path);
    }
    return 0;
}

// 0A9A=3,%3d% = openfile %1d% mode %2d% // IF and SET
static int8 CmdOpenFile(CScript* pScript)
{
    char name[MAX_STRING_ARG + 1];
    char mode[16] = {};
    ReadStringArg(pScript, name, sizeof(name));
    if (IsNumberType(GetArgType(pScript)))
    {
        // cleo 3's mode: the characters packed in an integer
        int32 packed = ReadInt(pScript);
        memcpy(mode, &packed, sizeof(packed));
    }
    else
        ReadStringArg(pScript, mode, sizeof(mode));

    char resolved[MAX_RESOLVED_PATH];
    FILE* fp = fopen(ResolvePath(name, resolved, sizeof(resolved)), mode);
    int32 handle = 0;
    if (fp)
    {
        handle = NextHandle(s_nNextFile);
        s_Files[handle] = fp;
    }
    WriteInt(pScript, handle);
    SetCondition(pScript, fp != NULL);
    return 0;
}

// 0A9B=1,closefile %1d%
static int8 CmdCloseFile(CScript* pScript)
{
    int32 handle = ReadInt(pScript);
    auto it = s_Files.find(handle);
    if (it != s_Files.end())
    {
        fclose(it->second);
        s_Files.erase(it);
    }
    return 0;
}

// 0A9C=2,%2d% = file %1d% size
static int8 CmdGetFileSize(CScript* pScript)
{
    FILE* fp = GetFile(ReadInt(pScript));
    if (!fp)
    {
        // cleo left the variable as it was
        SkipArgs(pScript, 1);
        return 0;
    }
    long pos = ftell(fp);
    fseek(fp, 0, SEEK_END);
    int32 size = (int32)ftell(fp);
    fseek(fp, pos, SEEK_SET);
    WriteInt(pScript, size);
    return 0;
}

// 0A9D=3,readfile %1d% size %2d% to %3d%
static int8 CmdReadFile(CScript* pScript)
{
    CollectParams(pScript, 2);
    FILE* fp = GetFile(ScriptParams[0]);
    uint32 size = ScriptParams[1];
    size_t capacity;
    char* pVariable = GetVariable(pScript, &capacity);
    if (fp && pVariable)
        fread(pVariable, std::min((size_t)size, capacity), 1, fp);
    return 0;
}

// 0A9E=3,writefile %1d% size %2d% from %3d%
static int8 CmdWriteFile(CScript* pScript)
{
    CollectParams(pScript, 2);
    FILE* fp = GetFile(ScriptParams[0]);
    uint32 size = ScriptParams[1];
    size_t capacity;
    char* pVariable = GetVariable(pScript, &capacity);
    if (fp && pVariable)
    {
        fwrite(pVariable, std::min((size_t)size, capacity), 1, fp);
        fflush(fp);
    }
    return 0;
}

// 0A9F=1,%1d% = current_thread_pointer
static int8 CmdCurrentThreadPointer(CScript* pScript)
{
    WriteInt(pScript, g_memory->GetScriptAddress(pScript));
    return 0;
}

// 0AA0=1,gosub_if_false %1p%
static int8 CmdGosubIfFalse(CScript* pScript)
{
    int32 offset = ReadInt(pScript);
    if (pScript->condition)
        return 0;
    if (pScript->stackDepth >= SCRIPT_STACK_DEPTH)
    {
        Print("! script %.8s: gosub stack overflow, the script ends", pScript->name);
        g_scripts->Jump(pScript, 0);
        return 0;
    }
    pScript->stack[pScript->stackDepth++] = pScript->pc;
    g_scripts->Jump(pScript, offset);
    return 0;
}

// 0AA1=0,return_if_false
static int8 CmdReturnIfFalse(CScript* pScript)
{
    if (pScript->condition || pScript->stackDepth == 0)
        return 0;
    pScript->pc = pScript->stack[--pScript->stackDepth];
    return 0;
}

// 0AA2=2,%2h% = load_library %1d% // IF and SET
static int8 CmdLoadLibrary(CScript* pScript)
{
    TellNotSupported(pScript);
    ReadStringArg(pScript);
    WriteInt(pScript, 0);
    SetCondition(pScript, false);
    return 0;
}

// 0AA3=1,free_library %1h%
static int8 CmdFreeLibrary(CScript* pScript)
{
    return NotSupported(pScript, 1, 0, 0);
}

// 0AA4=3,%3d% = get_proc_address %1d% library %2d% // IF and SET
static int8 CmdGetProcAddress(CScript* pScript)
{
    TellNotSupported(pScript);
    ReadStringArg(pScript);
    SkipArgs(pScript, 1);
    WriteInt(pScript, 0);
    SetCondition(pScript, false);
    return 0;
}

// 0AA5=-1,call %1d% num_params %2h% pop %3h%, 0AA6 call_method, 0AA7 call_function, 0AA8 call_function_method:
// the result variable stays as it was
static int8 CmdCallFunction(CScript* pScript)
{
    TellNotSupported(pScript);
    SkipUnusedArgs(pScript);
    return 0;
}

// 0AA9=0,  is_game_version_original
static int8 CmdIsGameVersionOriginal(CScript* pScript)
{
    // the scripts that test it go on to patch 1.0's memory
    SetCondition(pScript, false);
    return 0;
}

// 0AAA=2,  %2d% = thread %1d% pointer  // IF and SET
static int8 CmdThreadPointer(CScript* pScript)
{
    char name[SCRIPT_LABEL_LENGTH];
    ReadStringArg(pScript, name, sizeof(name));
    CScript* pFound = FindNamedScript(name);
    for (CScript* pCurrent = g_scripts->GetFirst(); pCurrent && !pFound; pCurrent = pCurrent->next)
    {
        if (StrNICmp(pCurrent->name, name, SCRIPT_LABEL_LENGTH) == 0)
            pFound = pCurrent;
    }
    WriteInt(pScript, pFound ? g_memory->GetScriptAddress(pFound) : 0);
    SetCondition(pScript, pFound != NULL);
    return 0;
}

// 0AAB=1,  file_exists %1d%
static int8 CmdFileExists(CScript* pScript)
{
    SetCondition(pScript, FileExists(ReadStringArg(pScript)));
    return 0;
}

// 0AAC=2,  %2d% = load_audiostream %1d%  // IF and SET (0AC1 with 3d support)
static int8 LoadAudioStreamCommon(CScript* pScript, bool b3D)
{
    char resolved[MAX_RESOLVED_PATH];
    const char* pPath = ReadStringArg(pScript);
    if (!pPath)
        pPath = "";
    bool bURL = StrNICmp(pPath, "http://", 7) == 0 || StrNICmp(pPath, "https://", 8) == 0;
    int32 handle = g_resamp->GetAudio()->Load(bURL ? pPath : ResolvePath(pPath, resolved, sizeof(resolved)), b3D);
    WriteInt(pScript, handle);
    SetCondition(pScript, handle != 0);
    return 0;
}

static int8 CmdLoadAudioStream(CScript* pScript)
{
    return LoadAudioStreamCommon(pScript, false);
}

static int8 CmdLoad3dAudioStream(CScript* pScript)
{
    return LoadAudioStreamCommon(pScript, true);
}

// 0AAD=2,set_audiostream %1d% perform_action %2d%
static int8 CmdSetAudioStreamAction(CScript* pScript)
{
    CollectParams(pScript, 2);
    g_resamp->GetAudio()->SetAction(ScriptParams[0], ScriptParams[1]);
    return 0;
}

// 0AAE=1,release_audiostream %1d%
static int8 CmdReleaseAudioStream(CScript* pScript)
{
    g_resamp->GetAudio()->Release(ReadInt(pScript));
    return 0;
}

// 0AAF=2,%2d% = get_audiostream_length %1d%
static int8 CmdGetAudioStreamLength(CScript* pScript)
{
    WriteInt(pScript, g_resamp->GetAudio()->GetLength(ReadInt(pScript)));
    return 0;
}

// 0AB0=1,  key_pressed %1d%
static int8 CmdKeyPressed(CScript* pScript)
{
    int32 key = ReadInt(pScript);
    SetCondition(pScript, g_resamp->GetInput()->IsKeyDown(key));
    return 0;
}

// 0AB1=-1,call_scm_func %1p%
static int8 CmdCallScmFunction(CScript* pScript)
{
    CollectParams(pScript, 2);
    int32 label = ScriptParams[0];
    int32 numParams = ScriptParams[1];

    std::unique_ptr<tScmFunction> pFunction(new tScmFunction);
    int32* pLocals = g_scripts->GetLocals(pScript);
    memcpy(pFunction->aSavedLocals, pLocals, sizeof(pFunction->aSavedLocals));
    pFunction->bSavedCmpFlag = pScript->condition;
    pFunction->SavedAndOrState = pScript->andOr;
    pFunction->bSavedNot = pScript->negated;
    memcpy(pFunction->aSavedStack, pScript->stack, sizeof(pFunction->aSavedStack));
    pFunction->savedStackDepth = pScript->stackDepth;

    int32 aArguments[CLEO_CALL_ARGS] = {};
    for (int32 i = 0; i < numParams && i < CLEO_CALL_ARGS; i++)
    {
        uint8 type = GetArgType(pScript);
        if (type == RESAMP_TYPE_END)
            break;
        if (IsNumberType(type))
            aArguments[i] = ReadInt(pScript);
        else if (IsVariableType(type))
        {
            // a string variable goes as its address; one of the caller's locals is the saved copy once inside
            g_memory->GetScriptAddress(pScript);
            char* pVariable = GetVariable(pScript, NULL);
            if (pVariable >= (char*)pLocals && pVariable < (char*)(pLocals + CLEO_CALL_ARGS))
            {
                uint32 saved = g_memory->Map(pFunction->aSavedLocals, sizeof(pFunction->aSavedLocals), true);
                pFunction->mapped.push_back(saved);
                aArguments[i] = saved ? saved + (uint32)(pVariable - (char*)pLocals) : 0;
            }
            else
                aArguments[i] = g_memory->GetAddress(pVariable);
        }
        else
        {
            // a literal: the script's text has no terminator, so a copy
            pFunction->strings.emplace_back(new std::string(ReadStringArg(pScript)));
            std::string& copy = *pFunction->strings.back();
            aArguments[i] = g_memory->Map(&copy[0], (uint32_t)copy.size() + 1, false);
            pFunction->mapped.push_back(aArguments[i]);
        }
    }
    if (numParams > CLEO_CALL_ARGS)
        SkipArgs(pScript, numParams - CLEO_CALL_ARGS);

    pFunction->pReturn = pScript->pc;
    memcpy(pLocals, aArguments, sizeof(aArguments));
    pScript->condition = false;
    pScript->andOr = 0;
    pScript->negated = false;

    s_ScmFunctions[pScript].push_back(std::move(pFunction));
    g_scripts->Jump(pScript, label);
    return 0;
}

// 0AB2=-1,ret
static int8 CmdReturnFromScmFunction(CScript* pScript)
{
    auto it = s_ScmFunctions.find(pScript);
    if (it == s_ScmFunctions.end() || it->second.empty())
    {
        Print("! script %.8s: ret without cleo_call, the script ends", pScript->name);
        g_scripts->Jump(pScript, 0);
        return 0;
    }
    std::unique_ptr<tScmFunction> pFunction = std::move(it->second.back());
    it->second.pop_back();
    if (it->second.empty())
        s_ScmFunctions.erase(it);

    int32 numReturns = std::min(ReadInt(pScript), NUM_SCRIPT_PARAMS);
    if (numReturns > 0)
        CollectParams(pScript, numReturns);

    // the caller's scope back, the function's condition folded into the caller's and/or
    memcpy(g_scripts->GetLocals(pScript), pFunction->aSavedLocals, sizeof(pFunction->aSavedLocals));
    bool bResult = pScript->condition;
    if (pFunction->bSavedNot)
        bResult = !bResult;
    uint16 andOr = pFunction->SavedAndOrState;
    if (andOr >= ANDOR_ALL_MIN && andOr < ANDOR_ALL_MAX)
    {
        pScript->condition = pFunction->bSavedCmpFlag && bResult;
        pScript->andOr = andOr - 1;
    }
    else if (andOr >= ANDOR_ANY_MIN && andOr < ANDOR_ANY_MAX)
    {
        pScript->condition = pFunction->bSavedCmpFlag || bResult;
        pScript->andOr = andOr - 1;
    }
    else
    {
        pScript->condition = bResult;
        pScript->andOr = andOr;
    }
    memcpy(pScript->stack, pFunction->aSavedStack, sizeof(pFunction->aSavedStack));
    pScript->stackDepth = pFunction->savedStackDepth;
    pScript->pc = pFunction->pReturn;

    if (numReturns > 0)
        StoreParams(pScript, numReturns);
    SkipUnusedArgs(pScript);

    for (uint32 address : pFunction->mapped)
        g_memory->Unmap(address);
    return 0;
}

// 0AB3=2,var %1d% = %2d%
static int8 CmdSetCleoVariable(CScript* pScript)
{
    CollectParams(pScript, 2);
    if ((uint32)ScriptParams[0] < NUM_CLEO_VARIABLES)
        g_aVariables[ScriptParams[0]] = ScriptParams[1];
    return 0;
}

static int8 CmdGetCleoVariable(CScript* pScript)
{
    uint32 index = ReadInt(pScript);
    WriteInt(pScript, index < NUM_CLEO_VARIABLES ? g_aVariables[index] : 0);
    return 0;
}

// the traffic's closest ped or vehicle, -1 if there's none
static int32 GetNearestRandom(int32 ped, eReSAMPEntity type)
{
    IEntities* pEntities = g_resamp->GetEntities();
    for (int32 i = 0; i < NUM_NEARBY_ENTITIES; i++)
    {
        int32 handle = pEntities->GetNearby(ped, type, i);
        if (handle != -1 && handle != ped && !(pEntities->GetFlags(type, handle) & (RESAMP_ENTITY_MISSION | RESAMP_ENTITY_FADING_OUT)))
            return handle;
    }
    return -1;
}

// 0AB5=3,store_actor %1d% closest_vehicle_to %2d% closest_ped_to %3d%
static int8 CmdStoreClosestEntities(CScript* pScript)
{
    int32 handle = ReadInt(pScript);
    int32 vehicle = GetNearestRandom(handle, RESAMP_ENTITY_VEHICLE);
    int32 ped = GetNearestRandom(handle, RESAMP_ENTITY_PED);
    WriteInt(pScript, vehicle);
    WriteInt(pScript, ped);
    return 0;
}

// 0AB6=3,store_target_marker_coords_to %1d% %2d% %3d% // IF and SET
static int8 CmdStoreTargetMarkerCoords(CScript* pScript)
{
    float* pPosition = (float*)ScriptParams;
    if (g_resamp->GetWorld()->GetWaypoint(pPosition))
    {
        pPosition[2] = g_resamp->GetWorld()->GetGroundZ(pPosition[0], pPosition[1]);
        StoreParams(pScript, 3);
        SetCondition(pScript, true);
    }
    else
    {
        SkipArgs(pScript, 3);
        SetCondition(pScript, false);
    }
    return 0;
}

// 0AB7=2,get_vehicle %1d% number_of_gears_to %2d%
static int8 CmdGetVehicleNumberOfGears(CScript* pScript)
{
    WriteInt(pScript, g_resamp->GetEntities()->GetNumGears(ReadInt(pScript)));
    return 0;
}

// 0AB8=2,get_vehicle %1d% current_gear_to %2d%
static int8 CmdGetVehicleCurrentGear(CScript* pScript)
{
    WriteInt(pScript, g_resamp->GetEntities()->GetGear(ReadInt(pScript)));
    return 0;
}

// 0AB9=2,get_audiostream %1d% state_to %2d%
static int8 CmdGetAudioStreamState(CScript* pScript)
{
    WriteInt(pScript, g_resamp->GetAudio()->GetState(ReadInt(pScript)));
    return 0;
}

// 0ABA=1,end_custom_thread_named %1d%
static int8 CmdEndCustomThreadNamed(CScript* pScript)
{
    char name[SCRIPT_LABEL_LENGTH];
    ReadStringArg(pScript, name, sizeof(name));
    CScript* pFound = FindNamedScript(name);
    if (pFound)
        g_scripts->EndScript(pFound);
    return pFound == pScript ? 1 : 0;
}

// 0ABB=2,%2d% = audiostream %1d% volume
static int8 CmdGetAudioStreamVolume(CScript* pScript)
{
    WriteFloat(pScript, g_resamp->GetAudio()->GetVolume(ReadInt(pScript)));
    return 0;
}

// 0ABC=2,set_audiostream %1d% volume %2d%
static int8 CmdSetAudioStreamVolume(CScript* pScript)
{
    CollectParams(pScript, 2);
    g_resamp->GetAudio()->SetVolume(ScriptParams[0], *(float*)&ScriptParams[1]);
    return 0;
}

// 0ABD=1,  vehicle %1d% siren_on
static int8 CmdIsVehicleSirenOn(CScript* pScript)
{
    SetCondition(pScript, (g_resamp->GetEntities()->GetFlags(RESAMP_ENTITY_VEHICLE, ReadInt(pScript)) & RESAMP_ENTITY_SIREN_ON) != 0);
    return 0;
}

// 0ABE=1,  vehicle %1d% engine_on
static int8 CmdIsVehicleEngineOn(CScript* pScript)
{
    SetCondition(pScript, (g_resamp->GetEntities()->GetFlags(RESAMP_ENTITY_VEHICLE, ReadInt(pScript)) & RESAMP_ENTITY_ENGINE_ON) != 0);
    return 0;
}

// 0ABF=2,set_vehicle %1d% engine_state_to %2d%
static int8 CmdSetVehicleEngineState(CScript* pScript)
{
    CollectParams(pScript, 2);
    g_resamp->GetEntities()->SetEngineOn(ScriptParams[0], ScriptParams[1] != 0);
    return 0;
}

// 0AC0=2,loop_audiostream %1d% flag %2d%
static int8 CmdLoopAudioStream(CScript* pScript)
{
    CollectParams(pScript, 2);
    g_resamp->GetAudio()->SetLooped(ScriptParams[0], ScriptParams[1] != 0);
    return 0;
}

// 0AC2=4,set_3d_audiostream %1d% position %2d% %3d% %4d%
static int8 CmdSet3dAudioStreamPosition(CScript* pScript)
{
    CollectParams(pScript, 4);
    g_resamp->GetAudio()->SetPosition(ScriptParams[0], (float*)&ScriptParams[1]);
    return 0;
}

// 0AC3=2,link_3d_audiostream %1d% to_object %2d%
static int8 CmdLink3dAudioStreamToObject(CScript* pScript)
{
    CollectParams(pScript, 2);
    g_resamp->GetAudio()->SetEntity(ScriptParams[0], RESAMP_ENTITY_OBJECT, ScriptParams[1]);
    return 0;
}

// 0AC4=2,link_3d_audiostream %1d% to_actor %2d%
static int8 CmdLink3dAudioStreamToPed(CScript* pScript)
{
    CollectParams(pScript, 2);
    g_resamp->GetAudio()->SetEntity(ScriptParams[0], RESAMP_ENTITY_PED, ScriptParams[1]);
    return 0;
}

// 0AC5=2,link_3d_audiostream %1d% to_vehicle %2d%
static int8 CmdLink3dAudioStreamToVehicle(CScript* pScript)
{
    CollectParams(pScript, 2);
    g_resamp->GetAudio()->SetEntity(ScriptParams[0], RESAMP_ENTITY_VEHICLE, ScriptParams[1]);
    return 0;
}

// 0AC6=2,%2d% = label %1p% offset
static int8 CmdGetLabelPointer(CScript* pScript)
{
    int32 label = ReadInt(pScript);
    // a main.scm label (positive) has no code here
    WriteInt(pScript, label < 0 ? g_memory->GetAddress(pScript->base - label) : 0);
    return 0;
}

// 0AC7=2,%2d% = var %1d% offset
static int8 CmdGetVarPointer(CScript* pScript)
{
    // the script's locals are mapped with its struct
    g_memory->GetScriptAddress(pScript);
    char* pVariable = GetVariable(pScript, NULL);
    WriteInt(pScript, pVariable ? g_memory->GetAddress(pVariable) : 0);
    return 0;
}

// 0AC8=2,%2d% = allocate_memory_size %1d%
static int8 CmdAllocateMemory(CScript* pScript)
{
    int32 size = ReadInt(pScript);
    uint32 address = size > 0 ? g_memory->Allocate(size) : 0;
    WriteInt(pScript, address);
    SetCondition(pScript, address != 0);
    return 0;
}

// 0AC9=1,free_allocated_memory %1d%
static int8 CmdFreeAllocatedMemory(CScript* pScript)
{
    g_memory->Free((uint32)ReadInt(pScript));
    return 0;
}

// 0ACA=1,show_text_box %1d%
static int8 CmdShowTextBox(CScript* pScript)
{
    g_resamp->GetText()->ShowHelp(ReadStringArg(pScript));
    return 0;
}

// 0ACB=3,show_styled_text %1d% time %2d% style %3d%
static int8 CmdShowStyledText(CScript* pScript)
{
    const char* pText = ReadStringArg(pScript);
    CollectParams(pScript, 2);
    g_resamp->GetText()->ShowBigMessage(pText, ScriptParams[0], ScriptParams[1] - 1);
    return 0;
}

// 0ACC=2,show_text_lowpriority %1d% time %2d%
static int8 CmdShowTextLowPriority(CScript* pScript)
{
    const char* pText = ReadStringArg(pScript);
    g_resamp->GetText()->ShowMessage(pText, ReadInt(pScript), false);
    return 0;
}

// 0ACD=2,show_text_highpriority %1d% time %2d%
static int8 CmdShowTextHighPriority(CScript* pScript)
{
    const char* pText = ReadStringArg(pScript);
    g_resamp->GetText()->ShowMessage(pText, ReadInt(pScript), true);
    return 0;
}

// 0ACE=-1,show_formatted_text_box %1d%
static int8 CmdShowFormattedTextBox(CScript* pScript)
{
    char format[MAX_STRING_ARG + 1];
    char text[MAX_STRING_ARG + 1];
    ReadStringArg(pScript, format, sizeof(format));
    FormatArgs(pScript, text, sizeof(text), format);
    g_resamp->GetText()->ShowHelp(text);
    SkipUnusedArgs(pScript);
    return 0;
}

// 0ACF=-1,show_formatted_styled_text %1d% time %2d% style %3d%
static int8 CmdShowFormattedStyledText(CScript* pScript)
{
    char format[MAX_STRING_ARG + 1];
    char text[MAX_STRING_ARG + 1];
    ReadStringArg(pScript, format, sizeof(format));
    CollectParams(pScript, 2);
    int32 time = ScriptParams[0];
    int32 style = ScriptParams[1];
    FormatArgs(pScript, text, sizeof(text), format);
    g_resamp->GetText()->ShowBigMessage(text, time, style - 1);
    SkipUnusedArgs(pScript);
    return 0;
}

// 0AD0=-1,show_formatted_text_lowpriority %1d% time %2d%
static int8 CmdShowFormattedTextLowPriority(CScript* pScript)
{
    char format[MAX_STRING_ARG + 1];
    char text[MAX_STRING_ARG + 1];
    ReadStringArg(pScript, format, sizeof(format));
    int32 time = ReadInt(pScript);
    FormatArgs(pScript, text, sizeof(text), format);
    g_resamp->GetText()->ShowMessage(text, time, false);
    SkipUnusedArgs(pScript);
    return 0;
}

// 0AD1=-1,show_formatted_text_highpriority %1d% time %2d%
static int8 CmdShowFormattedTextHighPriority(CScript* pScript)
{
    char format[MAX_STRING_ARG + 1];
    char text[MAX_STRING_ARG + 1];
    ReadStringArg(pScript, format, sizeof(format));
    int32 time = ReadInt(pScript);
    FormatArgs(pScript, text, sizeof(text), format);
    g_resamp->GetText()->ShowMessage(text, time, true);
    SkipUnusedArgs(pScript);
    return 0;
}

// 0AD2=2,  %2d% = player %1d% targeted_actor //IF and SET
static int8 CmdGetPlayerTargetedPed(CScript* pScript)
{
    int32 ped = g_resamp->GetEntities()->GetTargetedPed(ReadInt(pScript));
    WriteInt(pScript, ped);
    SetCondition(pScript, ped != -1);
    return 0;
}

// 0AD3=-1,string %1d% format %2d% ...
static int8 CmdStringFormat(CScript* pScript)
{
    size_t size;
    char* pDestination = GetStringDestination(pScript, &size);
    char format[MAX_STRING_ARG + 1];
    ReadStringArg(pScript, format, sizeof(format));
    if (pDestination && size > 0)
        FormatArgs(pScript, pDestination, size, format);
    else
    {
        TellNotSupported(pScript);
        char discard[MAX_STRING_ARG + 1];
        FormatArgs(pScript, discard, sizeof(discard), format);
    }
    SkipUnusedArgs(pScript);
    return 0;
}

// sscanf's and fscanf's variables to the terminator; a literal gets a scratch slot
static int32 CollectScanTargets(CScript* pScript, void** ppTargets, int32* pScratch)
{
    int32 count = 0;
    while (GetArgType(pScript) != RESAMP_TYPE_END)
    {
        char* pVariable = GetVariable(pScript, NULL);
        if (count < MAX_SCAN_ARGS)
        {
            ppTargets[count] = pVariable ? (void*)pVariable : (void*)&pScratch[count];
            count++;
        }
    }
    pScript->pc++;
    for (int32 i = count; i < MAX_SCAN_ARGS; i++)
        ppTargets[i] = &pScratch[i];
    return count;
}

#define SCAN_ARGS(p)                                                                                                                                                               \
    p[0], p[1], p[2], p[3], p[4], p[5], p[6], p[7], p[8], p[9], p[10], p[11], p[12], p[13], p[14], p[15], p[16], p[17], p[18], p[19], p[20], p[21], p[22], p[23], p[24], p[25],    \
        p[26], p[27], p[28], p[29], p[30], p[31], p[32], p[33], p[34]

// 0AD4=-1,%3d% = scan_string %1d% format %2d%  //IF and SET
static int8 CmdScanString(CScript* pScript)
{
    char source[MAX_STRING_ARG + 1];
    char format[MAX_STRING_ARG + 1];
    ReadStringArg(pScript, source, sizeof(source));
    ReadStringArg(pScript, format, sizeof(format));
    int32 resultScratch;
    char* pResult = GetVariable(pScript, NULL);
    if (!pResult)
        pResult = (char*)&resultScratch;

    void* apTargets[MAX_SCAN_ARGS];
    int32 aScratch[MAX_SCAN_ARGS * 4];
    int32 count = CollectScanTargets(pScript, apTargets, aScratch);
    int32 result = sscanf(source, format, SCAN_ARGS(apTargets));
    memcpy(pResult, &result, sizeof(result));
    SetCondition(pScript, count == result);
    return 0;
}

// 0AD5=3,file %1d% seek %2d% from_origin %3d% //IF and SET
static int8 CmdFileSeek(CScript* pScript)
{
    CollectParams(pScript, 3);
    FILE* fp = GetFile(ScriptParams[0]);
    SetCondition(pScript, fp && fseek(fp, ScriptParams[1], ScriptParams[2]) == 0);
    return 0;
}

// 0AD6=1,end_of_file %1d% reached
static int8 CmdIsEndOfFileReached(CScript* pScript)
{
    FILE* fp = GetFile(ReadInt(pScript));
    SetCondition(pScript, !fp || ferror(fp) || feof(fp));
    return 0;
}

// 0AD7=3,read_string_from_file %1d% to %2d% size %3d% //IF and SET
static int8 CmdReadStringFromFile(CScript* pScript)
{
    FILE* fp = GetFile(ReadInt(pScript));
    size_t capacity;
    char* pDestination = GetStringDestination(pScript, &capacity);
    int32 size = ReadInt(pScript);
    if (size > (int32)capacity)
        size = (int32)capacity;
    SetCondition(pScript, fp && pDestination && size > 0 && fgets(pDestination, size, fp) == pDestination);
    return 0;
}

// 0AD8=2,write_string_to_file %1d% from %2d% //IF and SET
static int8 CmdWriteStringToFile(CScript* pScript)
{
    FILE* fp = GetFile(ReadInt(pScript));
    const char* pText = ReadStringArg(pScript);
    if (fp)
    {
        SetCondition(pScript, pText && fputs(pText, fp) > 0);
        fflush(fp);
    }
    else
        SetCondition(pScript, false);
    return 0;
}

// 0AD9=-1,write_formated_text %2d% to_file %1d%
static int8 CmdWriteFormattedText(CScript* pScript)
{
    FILE* fp = GetFile(ReadInt(pScript));
    char format[MAX_STRING_ARG + 1];
    char text[MAX_STRING_ARG + 1];
    ReadStringArg(pScript, format, sizeof(format));
    FormatArgs(pScript, text, sizeof(text), format);
    if (fp)
    {
        fputs(text, fp);
        fflush(fp);
    }
    SkipUnusedArgs(pScript);
    return 0;
}

// 0ADA=-1,%3d% = scan_file %1d% format %2d% //IF and SET
static int8 CmdScanFile(CScript* pScript)
{
    FILE* fp = GetFile(ReadInt(pScript));
    char format[MAX_STRING_ARG + 1];
    ReadStringArg(pScript, format, sizeof(format));
    int32 resultScratch;
    char* pResult = GetVariable(pScript, NULL);
    if (!pResult)
        pResult = (char*)&resultScratch;

    void* apTargets[MAX_SCAN_ARGS];
    int32 aScratch[MAX_SCAN_ARGS * 4];
    int32 count = CollectScanTargets(pScript, apTargets, aScratch);
    int32 result = 0;
    if (fp)
    {
        result = fscanf(fp, format, SCAN_ARGS(apTargets));
        memcpy(pResult, &result, sizeof(result));
    }
    SetCondition(pScript, count == result);
    return 0;
}

// 0ADB=2,%2d% = car_model %1o% name
static int8 CmdGetCarModelName(CScript* pScript)
{
    int32 model = ReadInt(pScript);
    const char* pName = g_resamp->GetEntities()->GetVehicleName(model);
    char name[SCRIPT_LABEL_LENGTH] = {};
    if (pName)
        StrCopy(name, pName);
    WriteStringArg(pScript, name);
    return 0;
}

// 0ADC=1, test_cheat %1d%
static int8 CmdTestCheat(CScript* pScript)
{
    const char* pCheat = ReadStringArg(pScript);
    SetCondition(pScript, pCheat && TestCheat(pCheat));
    return 0;
}

// 0ADD=1,spawn_car_with_model %1o% at_player_location
static int8 CmdSpawnCar(CScript* pScript)
{
    // the vehicle cheat, gone with the cheats
    return NotSupported(pScript, 1, 0, 0);
}

// 0ADE=2,%2d% = text_by_GXT_entry %1d%
static int8 CmdGetTextByGxtEntry(CScript* pScript)
{
    char key[SCRIPT_LABEL16_LENGTH];
    ReadStringArg(pScript, key, sizeof(key));
    const char* pText = g_resamp->GetText()->GetGameText(key);
    if (IsNumberType(GetArgType(pScript)))
    {
        // cleo stored the text's pointer
        NotSupported(pScript, 0, 1, 0);
        return 0;
    }
    size_t capacity;
    char* pDestination = GetVariable(pScript, &capacity);
    if (pDestination && capacity > 0)
        StrCopy(pDestination, capacity, pText);
    return 0;
}

// 0ADF=2,add_dynamic_GXT_entry %1d% text %2d%
static int8 CmdAddDynamicGxtEntry(CScript* pScript)
{
    char key[SCRIPT_LABEL_LENGTH];
    ReadStringArg(pScript, key, sizeof(key));
    const char* pText = ReadStringArg(pScript);
    g_resamp->GetText()->SetGameText(key, pText ? pText : "");
    return 0;
}

// 0AE0=1,remove_dynamic_GXT_entry %1d%
static int8 CmdRemoveDynamicGxtEntry(CScript* pScript)
{
    char key[SCRIPT_LABEL_LENGTH];
    ReadStringArg(pScript, key, sizeof(key));
    g_resamp->GetText()->RemoveGameText(key);
    return 0;
}

static tCleoScript s_OtherScripts;

// the next entity in the radius from the slot on, which goes past it. Those with any of the skipped flags aren't it
static int8 FindNearPoint(CScript* pScript, eReSAMPEntity type, int32 tCleoScript::* pLastSlot, bool bNext, uint32 skipFlags)
{
    const float* pCentre = (float*)&ScriptParams[0];
    float x = pCentre[0], y = pCentre[1], z = pCentre[2];
    float radius = pCentre[3];
    tCleoScript* pCleoScript = FindScript(pScript);
    int32& nextSlot = (pCleoScript ? pCleoScript : &s_OtherScripts)->*pLastSlot;

    IEntities* pEntities = g_resamp->GetEntities();
    int32 numSlots = pEntities->GetNumSlots(type);
    for (int32 slot = bNext ? nextSlot : 0; slot < numSlots; slot++)
    {
        int32 handle = pEntities->GetHandle(type, slot);
        if (handle == -1 || (skipFlags && (pEntities->GetFlags(type, handle) & skipFlags)))
            continue;
        float position[3];
        pEntities->GetPosition(type, handle, position);
        float dx = position[0] - x, dy = position[1] - y, dz = position[2] - z;
        if (radius >= 1000.0f || dx * dx + dy * dy + dz * dz <= radius * radius)
        {
            nextSlot = slot + 1;
            WriteInt(pScript, handle);
            SetCondition(pScript, true);
            return 0;
        }
    }
    nextSlot = 0;
    WriteInt(pScript, -1);
    SetCondition(pScript, false);
    return 0;
}

// 0AE1=7,%7d% = find_actor_near_point %1d% %2d% %3d% in_radius %4d% find_next %5h% pass_deads %6h% //IF and SET
static int8 CmdFindPedNearPoint(CScript* pScript)
{
    CollectParams(pScript, 6);
    uint32 skipFlags = 0;
    if (ScriptParams[5] != -1)
        skipFlags = RESAMP_ENTITY_PLAYER | RESAMP_ENTITY_FADING_OUT | (ScriptParams[5] ? RESAMP_ENTITY_DEAD : 0);
    return FindNearPoint(pScript, RESAMP_ENTITY_PED, &tCleoScript::LastSearchPed, ScriptParams[4] != 0, skipFlags);
}

// 0AE2=7,%7d% = find_vehicle_near_point %1d% %2d% %3d% in_radius %4d% find_next %5h% pass_wrecked %6h% //IF and SET
static int8 CmdFindVehicleNearPoint(CScript* pScript)
{
    CollectParams(pScript, 6);
    uint32 skipFlags = RESAMP_ENTITY_FADING_OUT | (ScriptParams[5] ? RESAMP_ENTITY_WRECKED : 0);
    return FindNearPoint(pScript, RESAMP_ENTITY_VEHICLE, &tCleoScript::LastSearchVehicle, ScriptParams[4] != 0, skipFlags);
}

// 0AE3=6,%6d% = find_object_near_point %1d% %2d% %3d% in_radius %4d% find_next %5h% //IF and SET
static int8 CmdFindObjectNearPoint(CScript* pScript)
{
    CollectParams(pScript, 5);
    return FindNearPoint(pScript, RESAMP_ENTITY_OBJECT, &tCleoScript::LastSearchObject, ScriptParams[4] != 0, RESAMP_ENTITY_FADING_OUT);
}

// 0AE4=1,  directory_exist %1d%
static int8 CmdDirectoryExists(CScript* pScript)
{
    char resolved[MAX_RESOLVED_PATH];
    const char* pPath = ReadStringArg(pScript);
    SetCondition(pScript, pPath && g_resamp->GetFiles()->GetPathType(ResolvePath(pPath, resolved, sizeof(resolved))) == RESAMP_PATH_DIRECTORY);
    return 0;
}

// 0AE5=1,create_directory %1d% //IF and SET
static int8 CmdCreateDirectory(CScript* pScript)
{
    char resolved[MAX_RESOLVED_PATH];
    const char* pPath = ReadStringArg(pScript);
    const char* pFull = ResolvePath(pPath ? pPath : "", resolved, sizeof(resolved));
    // CreateDirectory fails on one that's there already
    bool bResult = g_resamp->GetFiles()->GetPathType(pFull) == RESAMP_PATH_NONE && g_resamp->GetFiles()->MakeDirectory(pFull);
    SetCondition(pScript, bResult);
    return 0;
}

// 0AE6=3,%2d% = find_first_file %1d% get_filename_to %3d% //IF and SET
static int8 CmdFindFirstFile(CScript* pScript)
{
    char pattern[MAX_STRING_ARG + 1];
    ReadStringArg(pScript, pattern, sizeof(pattern));
    char* pMask = pattern;
    for (char* p = pattern; *p; p++)
    {
        if (*p == '\\' || *p == '/')
            pMask = p + 1;
    }
    std::string mask = pMask;
    *pMask = '\0';
    char resolved[MAX_RESOLVED_PATH];
    void* pDirectory = g_resamp->GetFiles()->OpenDirectory(ResolvePath(pattern[0] ? pattern : ".", resolved, sizeof(resolved)));

    char name[MAX_RESOLVED_PATH];
    tFileSearch search = {pDirectory, mask};
    if (pDirectory && NextSearchMatch(search, name, sizeof(name)))
    {
        int32 handle = NextHandle(s_nNextSearch);
        s_Searches[handle] = search;
        WriteInt(pScript, handle);
        WriteStringArg(pScript, name);
        SetCondition(pScript, true);
    }
    else
    {
        if (pDirectory)
            g_resamp->GetFiles()->CloseDirectory(pDirectory);
        // windows' INVALID_HANDLE_VALUE
        WriteInt(pScript, -1);
        SkipArgs(pScript, 1);
        SetCondition(pScript, false);
    }
    return 0;
}

// 0AE7=2,%2d% = find_next_file %1d% //IF and SET
static int8 CmdFindNextFile(CScript* pScript)
{
    auto it = s_Searches.find(ReadInt(pScript));
    char name[MAX_RESOLVED_PATH];
    if (it != s_Searches.end() && NextSearchMatch(it->second, name, sizeof(name)))
    {
        WriteStringArg(pScript, name);
        SetCondition(pScript, true);
    }
    else
    {
        SkipArgs(pScript, 1);
        SetCondition(pScript, false);
    }
    return 0;
}

// 0AE8=1,find_close %1d%
static int8 CmdFindClose(CScript* pScript)
{
    auto it = s_Searches.find(ReadInt(pScript));
    if (it != s_Searches.end())
    {
        g_resamp->GetFiles()->CloseDirectory(it->second.pDirectory);
        s_Searches.erase(it);
    }
    return 0;
}

// 0AE9=0,pop_float
static int8 CmdPopFloat(CScript* pScript)
{
    // the x87 stack after a call, and the calls aren't there
    TellNotSupported(pScript);
    WriteFloat(pScript, 0.0f);
    return 0;
}

// 0AEA=2,%2d% = actor_struct %1d% handle (0AEB car, 0AEC object): only 0A96-0A98's pointers
static int8 CmdStructHandle(CScript* pScript)
{
    uint32 pointer = (uint32)ReadInt(pScript);
    uint16 command = g_scripts->GetCommand();
    eReSAMPEntity type = command == 0x0AEA ? RESAMP_ENTITY_PED : command == 0x0AEB ? RESAMP_ENTITY_VEHICLE : RESAMP_ENTITY_OBJECT;
    WriteInt(pScript, g_resamp->GetEntities()->GetHandleAt(type, pointer));
    return 0;
}

// 0AED=3,%3d% = float %1d% to_string_format %2d%
static int8 CmdFloatToString(CScript* pScript)
{
    float value = ReadFloat(pScript);
    char format[MAX_STRING_ARG + 1];
    ReadStringArg(pScript, format, sizeof(format));
    size_t size;
    char* pDestination = GetStringDestination(pScript, &size);
    if (pDestination && size > 0)
        snprintf(pDestination, size, format, (double)value);
    else
        TellNotSupported(pScript);
    return 0;
}

// 0AEE=3,%3d% = %1d% exp %2d% //all floats
static int8 CmdExp(CScript* pScript)
{
    CollectParams(pScript, 2);
    WriteFloat(pScript, powf(*(float*)&ScriptParams[0], *(float*)&ScriptParams[1]));
    return 0;
}

// 0AEF=3,%3d% = log %1d% base %2d% //all floats
static int8 CmdLog(CScript* pScript)
{
    CollectParams(pScript, 2);
    WriteFloat(pScript, logf(*(float*)&ScriptParams[0]) / logf(*(float*)&ScriptParams[1]));
    return 0;
}

void RegisterCleoCommands()
{
    static const struct
    {
        uint16 command;
        ReSAMPScriptProc pProc;
        bool bVariadic;
    } s_aCommands[] = {
        {0x0A8C, CmdWriteMemory, false},
        {0x0A8D, CmdReadMemory, false},
        {0x0A8E, CmdIntAdd, false},
        {0x0A8F, CmdIntSub, false},
        {0x0A90, CmdIntMul, false},
        {0x0A91, CmdIntDiv, false},
        {0x0A92, CmdCreateCustomThread, true},
        {0x0A93, CmdEndCustomThread, false},
        {0x0A94, CmdCreateCustomMission, true},
        {0x0A95, CmdEnableThreadSaving, false},
        {0x0A96, CmdEntityStruct, false},
        {0x0A97, CmdEntityStruct, false},
        {0x0A98, CmdEntityStruct, false},
        {0x0A99, CmdChangeDirectory, false},
        {0x0A9A, CmdOpenFile, false},
        {0x0A9B, CmdCloseFile, false},
        {0x0A9C, CmdGetFileSize, false},
        {0x0A9D, CmdReadFile, false},
        {0x0A9E, CmdWriteFile, false},
        {0x0A9F, CmdCurrentThreadPointer, false},
        {0x0AA0, CmdGosubIfFalse, false},
        {0x0AA1, CmdReturnIfFalse, false},
        {0x0AA2, CmdLoadLibrary, false},
        {0x0AA3, CmdFreeLibrary, false},
        {0x0AA4, CmdGetProcAddress, false},
        {0x0AA5, CmdCallFunction, true},
        {0x0AA6, CmdCallFunction, true},
        {0x0AA7, CmdCallFunction, true},
        {0x0AA8, CmdCallFunction, true},
        {0x0AA9, CmdIsGameVersionOriginal, false},
        {0x0AAA, CmdThreadPointer, false},
        {0x0AAB, CmdFileExists, false},
        {0x0AAC, CmdLoadAudioStream, false},
        {0x0AAD, CmdSetAudioStreamAction, false},
        {0x0AAE, CmdReleaseAudioStream, false},
        {0x0AAF, CmdGetAudioStreamLength, false},
        {0x0AB0, CmdKeyPressed, false},
        {0x0AB1, CmdCallScmFunction, true},
        {0x0AB2, CmdReturnFromScmFunction, true},
        {0x0AB3, CmdSetCleoVariable, false},
        {0x0AB4, CmdGetCleoVariable, false},
        {0x0AB5, CmdStoreClosestEntities, false},
        {0x0AB6, CmdStoreTargetMarkerCoords, false},
        {0x0AB7, CmdGetVehicleNumberOfGears, false},
        {0x0AB8, CmdGetVehicleCurrentGear, false},
        {0x0AB9, CmdGetAudioStreamState, false},
        {0x0ABA, CmdEndCustomThreadNamed, false},
        {0x0ABB, CmdGetAudioStreamVolume, false},
        {0x0ABC, CmdSetAudioStreamVolume, false},
        {0x0ABD, CmdIsVehicleSirenOn, false},
        {0x0ABE, CmdIsVehicleEngineOn, false},
        {0x0ABF, CmdSetVehicleEngineState, false},
        {0x0AC0, CmdLoopAudioStream, false},
        {0x0AC1, CmdLoad3dAudioStream, false},
        {0x0AC2, CmdSet3dAudioStreamPosition, false},
        {0x0AC3, CmdLink3dAudioStreamToObject, false},
        {0x0AC4, CmdLink3dAudioStreamToPed, false},
        {0x0AC5, CmdLink3dAudioStreamToVehicle, false},
        {0x0AC6, CmdGetLabelPointer, false},
        {0x0AC7, CmdGetVarPointer, false},
        {0x0AC8, CmdAllocateMemory, false},
        {0x0AC9, CmdFreeAllocatedMemory, false},
        {0x0ACA, CmdShowTextBox, false},
        {0x0ACB, CmdShowStyledText, false},
        {0x0ACC, CmdShowTextLowPriority, false},
        {0x0ACD, CmdShowTextHighPriority, false},
        {0x0ACE, CmdShowFormattedTextBox, true},
        {0x0ACF, CmdShowFormattedStyledText, true},
        {0x0AD0, CmdShowFormattedTextLowPriority, true},
        {0x0AD1, CmdShowFormattedTextHighPriority, true},
        {0x0AD2, CmdGetPlayerTargetedPed, false},
        {0x0AD3, CmdStringFormat, true},
        {0x0AD4, CmdScanString, true},
        {0x0AD5, CmdFileSeek, false},
        {0x0AD6, CmdIsEndOfFileReached, false},
        {0x0AD7, CmdReadStringFromFile, false},
        {0x0AD8, CmdWriteStringToFile, false},
        {0x0AD9, CmdWriteFormattedText, true},
        {0x0ADA, CmdScanFile, true},
        {0x0ADB, CmdGetCarModelName, false},
        {0x0ADC, CmdTestCheat, false},
        {0x0ADD, CmdSpawnCar, false},
        {0x0ADE, CmdGetTextByGxtEntry, false},
        {0x0ADF, CmdAddDynamicGxtEntry, false},
        {0x0AE0, CmdRemoveDynamicGxtEntry, false},
        {0x0AE1, CmdFindPedNearPoint, false},
        {0x0AE2, CmdFindVehicleNearPoint, false},
        {0x0AE3, CmdFindObjectNearPoint, false},
        {0x0AE4, CmdDirectoryExists, false},
        {0x0AE5, CmdCreateDirectory, false},
        {0x0AE6, CmdFindFirstFile, false},
        {0x0AE7, CmdFindNextFile, false},
        {0x0AE8, CmdFindClose, false},
        {0x0AE9, CmdPopFloat, false},
        {0x0AEA, CmdStructHandle, false},
        {0x0AEB, CmdStructHandle, false},
        {0x0AEC, CmdStructHandle, false},
        {0x0AED, CmdFloatToString, false},
        {0x0AEE, CmdExp, false},
        {0x0AEF, CmdLog, false},
    };
    for (const auto& command : s_aCommands)
        g_scripts->RegisterCommand(command.command, command.pProc, command.bVariadic);
}

void CommandsShutdown()
{
    for (auto& it : s_Files)
        fclose(it.second);
    s_Files.clear();
    for (auto& it : s_Searches)
        g_resamp->GetFiles()->CloseDirectory(it.second.pDirectory);
    s_Searches.clear();
    s_ScmFunctions.clear();
    s_OtherScripts = {};
}

void CommandsScriptEnded(CScript* pScript)
{
    auto it = s_ScmFunctions.find(pScript);
    if (it != s_ScmFunctions.end())
    {
        for (auto& pFunction : it->second)
        {
            for (uint32 address : pFunction->mapped)
                g_memory->Unmap(address);
        }
        s_ScmFunctions.erase(it);
    }
}
