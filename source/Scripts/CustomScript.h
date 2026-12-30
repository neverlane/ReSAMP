#pragma once

// what the plugins add to the scm: commands past sa's own and scripts with a code buffer of their own, their labels
// negative as a mission's are, run in the active list with the rest

#include "Script.h"

#include <stddef.h>
#include <string>
#include <vector>

// sa's own end before it
#define FIRST_CUSTOM_COMMAND 0x0A8C
#define NUM_CUSTOM_COMMANDS (0x8000 - FIRST_CUSTOM_COMMAND)
#define CUSTOM_SCRIPT_NAME_LENGTH (SCRIPT_TEXT_LABEL_LENGTH - 1)            // the name's cut to the text label

class CCustomScript : public CRunningScript
{
public:
    std::vector<uint8> Code;
    std::string FileName;            // the whole name, ScriptName is cut to 7
};

typedef int8 (*CustomCommandProc)(CRunningScript* pScript);            // 0 goes on with the next command, 1 waits for the next frame

class CCustomScripts
{
public:
    static void Init();
    static void Shutdown();
    static void Process();            // after the scripts ran: frees the ended ones

    // a copy of the code run from start, NULL if it's empty or a custom mission already runs
    static CCustomScript* StartCode(const uint8* pCode, size_t size, size_t start, const char* pName, bool bMission = false);
    static void Terminate(CCustomScript* pScript);            // takes it out of the active list, it's freed after this frame's scripts ran
    static CCustomScript* AsCustom(CRunningScript* pScript)
    {
        return pScript->IsCustomScript ? (CCustomScript*)pScript : NULL;
    }
    static void ScriptEnded(CRunningScript* pScript);            // any script's end: what's kept of it goes

    // the last one to take a command has it. bVariadic: any number of arguments up to an ARGLIST_END
    static bool RegisterCommand(uint16 command, CustomCommandProc pProc, bool bVariadic);
    static bool IsVariadic(int32 command);
    static int8 ProcessCommand(CRunningScript* pScript, int32 command);            // -1 if nobody has it
};
