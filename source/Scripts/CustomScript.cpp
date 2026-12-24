#include "CustomScript.h"

#include "../Audio/ScriptAudioStream.h"
#include "../FrontEnd/Text.h"
#include "../Plugins/PluginManager.h"
#include "ScriptMemory.h"

#include <algorithm>
#include <string.h>

struct tCustomCommand
{
    CustomCommandProc pProc;
    bool bVariadic;
};
static tCustomCommand s_aCommands[NUM_CUSTOM_COMMANDS];

static std::vector<CCustomScript*> s_Scripts;
static std::vector<CCustomScript*> s_Ended;
static CCustomScript* s_pMission;
static bool s_bInitialised;

void CCustomScripts::Init()
{
    ScriptMemoryInit();
    s_bInitialised = true;
    CPluginManager::ScriptsStart();
}

void CCustomScripts::Shutdown()
{
    if (!s_bInitialised)
        return;
    while (!s_Scripts.empty())
        Terminate(s_Scripts.back());
    if (s_pMission)
        Terminate(s_pMission);
    for (CCustomScript* pScript : s_Ended)
        delete pScript;
    s_Ended.clear();
    CPluginManager::ScriptsStop();
    TheText.ClearCustom();
    ScriptAudioStreamsReleaseAll();
    ScriptMemoryShutdown();
    s_bInitialised = false;
}

void CCustomScripts::Process()
{
    for (CCustomScript* pScript : s_Ended)
        delete pScript;
    s_Ended.clear();
    CPluginManager::ScriptsProcessed();
}

CCustomScript* CCustomScripts::StartCode(const uint8* pCode, size_t size, size_t start, const char* pName, bool bMission)
{
    if (!pCode || start >= size || (bMission && s_pMission))
        return NULL;

    CCustomScript* pScript = new CCustomScript;
    pScript->Init();
    pScript->Code.assign(pCode, pCode + size);
    pScript->IsCustomScript = true;
    pScript->BaseAddressOfThisScript = pScript->Code.data();
    pScript->PCPointer = pScript->Code.data() + start;
    memset(pScript->ScriptName, 0, sizeof(pScript->ScriptName));
    strncpy(pScript->ScriptName, pName, CUSTOM_SCRIPT_NAME_LENGTH);
    pScript->FileName = pName;

    if (bMission)
    {
        pScript->IsThisAMissionScript = true;
        pScript->ThisMustBeTheOnlyMissionRunning = true;
        CTheScripts::WipeLocalVariableMemoryForMissionScript();
        s_pMission = pScript;
    }
    else
        s_Scripts.push_back(pScript);

    ScriptMemoryAddScript(pScript, pScript->Code.data(), pScript->Code.size());
    pScript->AddScriptToList(&CTheScripts::pActiveScripts);
    pScript->bActive = true;
    return pScript;
}

void CCustomScripts::Terminate(CCustomScript* pScript)
{
    if (pScript == s_pMission)
        s_pMission = NULL;
    else
    {
        auto it = std::find(s_Scripts.begin(), s_Scripts.end(), pScript);
        if (it == s_Scripts.end())
            return;
        s_Scripts.erase(it);
    }
    pScript->RemoveScriptFromList(&CTheScripts::pActiveScripts);
    pScript->bActive = false;
    ScriptEnded(pScript);
    s_Ended.push_back(pScript);
}

void CCustomScripts::ScriptEnded(CRunningScript* pScript)
{
    CPluginManager::ScriptEnded(pScript);
    ScriptMemoryRemoveScript(pScript);
}

bool CCustomScripts::RegisterCommand(uint16 command, CustomCommandProc pProc, bool bVariadic)
{
    if (command < FIRST_CUSTOM_COMMAND || command - FIRST_CUSTOM_COMMAND >= NUM_CUSTOM_COMMANDS)
        return false;
    s_aCommands[command - FIRST_CUSTOM_COMMAND] = {pProc, bVariadic};
    return true;
}

bool CCustomScripts::IsVariadic(int32 command)
{
    return command >= FIRST_CUSTOM_COMMAND && command - FIRST_CUSTOM_COMMAND < NUM_CUSTOM_COMMANDS && s_aCommands[command - FIRST_CUSTOM_COMMAND].bVariadic;
}

int8 CCustomScripts::ProcessCommand(CRunningScript* pScript, int32 command)
{
    if (command < FIRST_CUSTOM_COMMAND || command - FIRST_CUSTOM_COMMAND >= NUM_CUSTOM_COMMANDS)
        return -1;
    CustomCommandProc pProc = s_aCommands[command - FIRST_CUSTOM_COMMAND].pProc;
    return pProc ? pProc(pScript) : -1;
}
