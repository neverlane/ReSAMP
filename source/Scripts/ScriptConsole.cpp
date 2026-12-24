#include "ScriptConsole.h"

#include "../Core/Log.h"
#include "../Core/Platform/platform.h"
#include "../GUI/Windows/Console.h"
#include "../ModelInfo/ModelInfo.h"
#include "Commands.h"
#include "CustomScript.h"
#include "Script.h"

#include <SDL3/SDL.h>

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <vector>

// sanny builder's syntax made into bytecode, run on the console's own thread; no arrays or labels, as in sampfuncs

#define SCRIPT_CONSOLE_MAX_LINE 1024
#define SCRIPT_CONSOLE_MAX_PARAMS NUM_SCRIPT_PARAMS

static CRunningScript s_script;
static bool s_bScriptInited;
// lines typed this frame, run at the scripts' time
static std::vector<std::string> s_pending;

static void Write8(std::vector<uint8>& code, uint8 value)
{
    code.push_back(value);
}

static void Write16(std::vector<uint8>& code, uint16 value)
{
    code.push_back(value & 0xff);
    code.push_back(value >> 8);
}

static void Write32(std::vector<uint8>& code, uint32 value)
{
    for (int32 i = 0; i < 4; i++)
        code.push_back((value >> (i * 8)) & 0xff);
}

static bool IsDigits(const char* text)
{
    if (!*text)
        return false;
    for (; *text; text++)
    {
        if (*text < '0' || *text > '9')
            return false;
    }
    return true;
}

// a variable's type and index: $N, s$N, v$N, N@, N@s, N@v and the two named globals
static bool ParseVariable(const std::string& token, uint8* pType, uint16* pIndex)
{
    std::string name = token;
    uint8 global = ARGLIST_GLOBAL, local = ARGLIST_LOCAL;
    if (name.size() > 2 && (name[0] == 's' || name[0] == 'v') && name[1] == '$')
    {
        global = name[0] == 's' ? ARGLIST_GLOBAL_TEXT_LABEL_VARIABLE : ARGLIST_GLOBAL_TEXT_LABEL16_VARIABLE;
        name = name.substr(1);
    }
    else if (name.size() > 2 && name[name.size() - 2] == '@' && (name.back() == 's' || name.back() == 'v'))
    {
        local = name.back() == 's' ? ARGLIST_LOCAL_TEXT_LABEL_VARIABLE : ARGLIST_LOCAL_TEXT_LABEL16_VARIABLE;
        name.pop_back();
    }

    if (name[0] == '$')
    {
        std::string number = name.substr(1);
        int32 index;
        if (!SDL_strcasecmp(number.c_str(), "PLAYER_CHAR"))
            index = SCRIPT_VAR_PLAYER_CHAR;
        else if (!SDL_strcasecmp(number.c_str(), "PLAYER_ACTOR"))
            index = SCRIPT_VAR_PLAYER_ACTOR;
        else if (IsDigits(number.c_str()))
            index = atoi(number.c_str());
        else
            return false;
        if (index * 4 + 16 > SIZE_MAIN_SCRIPT)
            return false;
        *pType = global;
        // globals are byte offsets in the script space
        *pIndex = (uint16)(index * 4);
        return true;
    }
    if (name.size() > 1 && name.back() == '@')
    {
        std::string number = name.substr(0, name.size() - 1);
        if (!IsDigits(number.c_str()))
            return false;
        int32 index = atoi(number.c_str());
        if (index >= NUM_LOCAL_VARIABLES)
            return false;
        *pType = local;
        *pIndex = (uint16)index;
        return true;
    }
    return false;
}

// whether the token's a number, and which kind
static bool ParseNumber(const std::string& token, bool* pbFloat, int32* pInt, float* pFloat)
{
    const char* text = token.c_str();
    char* end;
    if (token.find_first_of(".eE") != std::string::npos && token.find("0x") == std::string::npos && token.find("0X") == std::string::npos)
    {
        *pFloat = strtof(text, &end);
        if (*end == 'f')
            end++;
        *pbFloat = true;
    }
    else
    {
        *pInt = (int32)strtoll(text, &end, 0);
        *pbFloat = false;
    }
    return end != text && !*end && (isdigit((uint8)text[0]) || ((text[0] == '-' || text[0] == '+' || text[0] == '.') && text[1]));
}

// the commands that take any number of arguments to a terminator
static bool IsVariadic(int32 command)
{
    return command == COMMAND_START_NEW_SCRIPT || command == 0x0913 || command == 0x0E6F || CCustomScripts::IsVariadic(command);
}

// the line's command as bytecode
static bool Compile(const char* line, std::vector<uint8>& code, uint16* pCommand)
{
    const char* p = line;
    while (*p == ' ' || *p == '\t')
        p++;

    char* end;
    uint32 command = strtoul(p, &end, 16);
    if (end - p != 4 || *end != ':')
    {
        CLog::Print("! expected an opcode first, as 0109:");
        return false;
    }
    p = end + 1;
    Write16(code, (uint16)command);
    *pCommand = (uint16)command;

    int32 numParams = 0;
    while (*p)
    {
        while (*p == ' ' || *p == '\t' || *p == ',')
            p++;
        if (!*p)
            break;

        if (*p == '"' || *p == '\'')
        {
            char quote = *p++;
            std::string text;
            while (*p && *p != quote)
                text += *p++;
            if (*p)
                p++;
            if (quote == '"')
            {
                if (text.size() > 255)
                    text.resize(255);
                Write8(code, ARGLIST_LONG_TEXT_LABEL);
                Write8(code, (uint8)text.size());
                code.insert(code.end(), text.begin(), text.end());
            }
            else
            {
                int32 length = text.size() < SCRIPT_TEXT_LABEL_LENGTH ? SCRIPT_TEXT_LABEL_LENGTH : SCRIPT_TEXT_LABEL16_LENGTH;
                text.resize(length);
                Write8(code, length == SCRIPT_TEXT_LABEL_LENGTH ? ARGLIST_TEXT_LABEL : ARGLIST_TEXT_LABEL16);
                code.insert(code.end(), text.begin(), text.end());
            }
            numParams++;
            continue;
        }

        std::string token;
        while (*p && *p != ' ' && *p != '\t' && *p != ',')
            token += *p++;

        uint8 type;
        uint16 index;
        bool bFloat;
        int32 intValue;
        float floatValue;
        if (ParseVariable(token, &type, &index))
        {
            Write8(code, type);
            Write16(code, index);
        }
        else if (token[0] == '#')
        {
            int32 modelIndex;
            if (!CModelInfo::GetModelInfo(token.c_str() + 1, &modelIndex))
            {
                CLog::Print("! unknown model '%s'", token.c_str() + 1);
                return false;
            }
            Write8(code, ARGLIST_VALUE);
            Write32(code, (uint32)modelIndex);
        }
        else if (ParseNumber(token, &bFloat, &intValue, &floatValue))
        {
            Write8(code, bFloat ? ARGLIST_FLOAT : ARGLIST_VALUE);
            if (bFloat)
                Write32(code, *(uint32*)&floatValue);
            else
                Write32(code, (uint32)intValue);
        }
        else if (token.find('(') != std::string::npos || token.find('[') != std::string::npos)
        {
            CLog::Print("! arrays aren't supported: '%s'", token.c_str());
            return false;
        }
        else
        {
            // the opcode's words
            continue;
        }
        if (++numParams > SCRIPT_CONSOLE_MAX_PARAMS)
        {
            CLog::Print("! too many parameters");
            return false;
        }
    }
    // those that take any number of them
    if (IsVariadic(command & COMMAND_ID_MASK))
        Write8(code, ARGLIST_END);
    return true;
}

static void InitScript()
{
    if (s_bScriptInited)
        return;
    s_script.Init();
    strcpy(s_script.ScriptName, "console");
    s_bScriptInited = true;
}

static void RunOneCommand(void* pScript)
{
    ((CRunningScript*)pScript)->ProcessOneCommand();
}

static void RunLine(const std::string& line)
{
    std::vector<uint8> code;
    uint16 command;
    if (!Compile(line.c_str(), code, &command))
        return;
    if ((command & COMMAND_ID_MASK) == COMMAND_TERMINATE_THIS_SCRIPT)
    {
        CLog::Print("! the console's thread can't be ended");
        return;
    }
    // past the command, should it jump on or read too far
    Write16(code, COMMAND_TERMINATE_THIS_SCRIPT);

    InitScript();
    s_script.BaseAddressOfThisScript = code.data();
    s_script.PCPointer = code.data();
    s_script.StackDepth = 0;
    s_script.AndOrState = 0;
    s_script.ActivateTime = 0;
    s_script.bActive = true;
    if (!RunGuarded(RunOneCommand, &s_script))
        CLog::Print("! opcode %04X crashed (a bad handle?)", command & COMMAND_ID_MASK);
    s_script.BaseAddressOfThisScript = NULL;
    s_script.PCPointer = NULL;
}

// printv's and prints' variable: $N or $NAME for a global, N (or N@) for one of the console thread's locals
static int32* GetVariable(const char* name, int32* pIndex)
{
    std::string token = name;
    while (!token.empty() && token.back() == ' ')
        token.pop_back();
    uint8 type;
    uint16 index;
    if (!token.empty() && token[0] != '$' && token.back() != '@' && IsDigits(token.c_str()))
        token += '@';
    if (token.empty() || !ParseVariable(token, &type, &index))
    {
        CLog::Print("! expected a variable, as 0 or $5");
        return NULL;
    }
    InitScript();
    if (type == ARGLIST_GLOBAL)
    {
        *pIndex = index / 4;
        return (int32*)&CTheScripts::ScriptSpace[index];
    }
    *pIndex = index;
    return &s_script.Locals[index];
}

static void CmdOp(const char* params)
{
    if (*params)
        s_pending.push_back(params);
}

// sampfuncs' cs: 0A92 run as op, the file's name quoted unless it is
static void CmdCs(const char* params)
{
    if (!*params)
    {
        CLog::Print("! Command syntax: cs <filename> [params ...]");
        return;
    }
    if (*params == '"')
    {
        s_pending.push_back(std::string("0A92: ") + params);
        return;
    }
    const char* p = params;
    while (*p && *p != ' ')
        p++;
    s_pending.push_back(std::string("0A92: \"") + std::string(params, p) + "\"" + p);
}

static bool OnUnknownCommand(const char* line)
{
    // a line whose first word is an opcode runs as op would
    const char* p = line;
    for (int32 i = 0; i < 4; i++, p++)
    {
        if (!isxdigit((uint8)*p))
            return false;
    }
    if (*p != ':')
        return false;
    s_pending.push_back(line);
    return true;
}

static void CmdPrintV(const char* params)
{
    int32 index;
    if (int32* pValue = GetVariable(params, &index))
        CLog::Print("* %d = d: %d u: %u f: %f p: %08X", index, *pValue, (uint32)*pValue, *(float*)pValue, *pValue);
}

// sampfuncs' variable holds a pointer to the text, ours the text itself (a pointer doesn't fit in 32 bits)
static void CmdPrintS(const char* params)
{
    int32 index;
    if (int32* pValue = GetVariable(params, &index))
    {
        char text[SCRIPT_TEXT_LABEL16_LENGTH + 1];
        memcpy(text, pValue, SCRIPT_TEXT_LABEL16_LENGTH);
        text[SCRIPT_TEXT_LABEL16_LENGTH] = 0;
        CLog::Print("* %d = p: %08X s: %s", index, *pValue, text);
    }
}

static void CmdGetResult(const char* params)
{
    CLog::Print("* Result: %d", s_bScriptInited && s_script.CmpFlag ? 1 : 0);
}

static void PrintThreads(CRunningScript* pList)
{
    CLog::Print(" name       |   pointer   |   base ip   |     ip     |   is active   |   file");
    for (CRunningScript* pScript = pList; pScript; pScript = pScript->pNext)
    {
        // a name set by 03A4 fills all 8 chars, no terminator
        CCustomScript* pCustom = CCustomScripts::AsCustom(pScript);
        CLog::Print(" %-8.8s       %p      %p     %p         %-5s         %s", pScript->ScriptName, pScript, pScript->BaseAddressOfThisScript, pScript->PCPointer,
                    pScript->bActive ? "true" : "false", pCustom ? pCustom->FileName.c_str() : "");
    }
}

static void CmdThreads(const char* params)
{
    if (!*params || !strcmp(params, "active") || !strcmp(params, "all"))
    {
        CLog::Print("* active:");
        PrintThreads(CTheScripts::pActiveScripts);
    }
    if (!strcmp(params, "inactive") || !strcmp(params, "all"))
    {
        CLog::Print("* inactive:");
        PrintThreads(CTheScripts::pIdleScripts);
    }
}

// the file's lines run one after another on the console's thread, as op's, its arguments in the thread's 0, 1 and on
static void CmdRun(const char* params)
{
    std::string path;
    const char* p = params;
    while (*p && *p != ' ')
        path += *p++;
    while (*p == ' ')
        p++;
    if (path.empty())
    {
        CLog::Print("! Command syntax: run <filename> [params ...]");
        return;
    }
    FILE* file = GameFOpen(path.c_str(), "r");
    if (!file)
    {
        CLog::Print("! Can't open file");
        return;
    }

    // the arguments, compiled as a command's: numbers as they are, variables' values
    std::vector<uint8> argCode;
    uint16 dummy;
    std::string argLine = std::string("0000: ") + p;
    if (!Compile(argLine.c_str(), argCode, &dummy))
    {
        fclose(file);
        return;
    }
    InitScript();
    const uint8* q = argCode.data() + 2;
    const uint8* end = argCode.data() + argCode.size();
    for (int32 i = 0; q < end && *q != ARGLIST_END && i < NUM_LOCAL_VARIABLES; i++)
    {
        uint8 type = *q++;
        if (type == ARGLIST_VALUE || type == ARGLIST_FLOAT)
        {
            memcpy(&s_script.Locals[i], q, 4);
            q += 4;
        }
        else if (type == ARGLIST_GLOBAL || type == ARGLIST_LOCAL)
        {
            uint16 index;
            memcpy(&index, q, 2);
            q += 2;
            s_script.Locals[i] = type == ARGLIST_GLOBAL ? *(int32*)&CTheScripts::ScriptSpace[index] : s_script.Locals[index];
        }
        else
        {
            CLog::Print("! only numbers and variables can be passed");
            break;
        }
    }

    char line[SCRIPT_CONSOLE_MAX_LINE];
    while (fgets(line, sizeof(line), file))
    {
        line[strcspn(line, "\r\n")] = 0;
        const char* text = line;
        while (*text == ' ' || *text == '\t')
            text++;
        if (*text)
            s_pending.push_back(text);
    }
    fclose(file);
}

void CScriptConsole::Init()
{
    CConsole::AddCommand("op", "call scm-opcode", CmdOp);
    CConsole::AddCommand("printv", "print integer and float value of scm-variable", CmdPrintV);
    CConsole::AddCommand("prints", "print string value of scm-variable", CmdPrintS);
    CConsole::AddCommand("getresult", "print result of last called scm-opcode", CmdGetResult);
    CConsole::AddCommand("threads", "print list of scm threads (available params: all, active, inactive)", CmdThreads);
    CConsole::AddCommand("run", "run opcodes sequence from file", CmdRun);
    CConsole::AddCommand("cs", "load cleo-script from file", CmdCs);
    CConsole::SetUnknownCommandHandler(OnUnknownCommand);
}

void CScriptConsole::Process()
{
    std::vector<std::string> lines;
    lines.swap(s_pending);
    for (const std::string& line : lines)
        RunLine(line);
}
