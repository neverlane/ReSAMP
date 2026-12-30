#include "Console.h"

#include "Charset.h"
#include "Log.h"
#include "Platform/platform.h"
#include "_stl_extensions.h"

#include <condition_variable>
#include <deque>
#include <mutex>
#include <thread>
#include <type_traits>

#include <algorithm>
#include <iostream>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char* const CONSOLE_CONFIG_NAME = "console.cfg";

static const size_t CONSOLE_MAX_LINES = 2000;
static const int CONSOLE_MAX_ALIAS_DEPTH = 8;
static const int CONSOLE_MAX_FILE_DEPTH = 8;
static const size_t CONSOLE_MAX_HISTORY = 50;

struct Command
{
    std::string name;
    std::string description;
    ConsoleCommandProc proc;
    bool bBuiltIn;
    ConsoleNamedCommandProc namedProc;
    // its name is with the '+'
    ConsoleHoldCommandProc holdProc;
};

struct ConsoleAlias
{
    std::string name;
    std::string text;
};

// with the slash
static std::string s_folder;
static std::vector<ConsoleConfigProc> s_configProcs;
static bool s_bConfigLoaded;
static bool s_bLoadingConfig;
static bool s_bHoldSaving;

static std::mutex s_mutex;
static std::deque<std::string> s_lines;
static uint64 s_firstLine;

static std::vector<Command> s_commands;
static std::vector<ConsoleAlias> s_aliases;
static std::vector<std::string> s_history;
static ConsoleUnknownCommandProc s_pUnknownCommandProc;

// set before any static's constructor runs
static CConVarBase* s_pFirstVariable;

CConVarBase::CConVarBase(const char* pName, const char* pDescription, int32 flags, ChangeProc pChangeProc) :
    m_pName(pName), m_pDescription(pDescription), m_flags(flags), m_pChangeProc(pChangeProc)
{
    CConVarBase** ppNext = &s_pFirstVariable;
    while (*ppNext && strcmp((*ppNext)->m_pName, pName) < 0)
        ppNext = &(*ppNext)->m_pNext;
    m_pNext = *ppNext;
    *ppNext = this;
}

CConVarBase* CConVarBase::GetFirst()
{
    return s_pFirstVariable;
}

CConVarBase* CConVarBase::Find(const char* pName)
{
    for (CConVarBase* variable = s_pFirstVariable; variable; variable = variable->m_pNext)
    {
        if (strcmp(variable->m_pName, pName) == 0)
            return variable;
    }
    return NULL;
}

void CConVarBase::Changed()
{
    if (m_pChangeProc)
        m_pChangeProc(*this);
    if (HasFlag(CVAR_SAVE))
        CConsole::SaveConfig();
}

static std::string ToText(int32 value)
{
    return std::to_string(value);
}

static std::string ToText(float value)
{
    char text[32];
    snprintf(text, sizeof(text), "%g", value);
    return text;
}

static bool FromText(const char* text, int32& value)
{
    char* end;
    long number = strtol(text, &end, 10);
    if (end == text || *end)
        return false;
    value = (int32)number;
    return true;
}

static bool FromText(const char* text, float& value)
{
    char* end;
    float number = strtof(text, &end);
    if (end == text || *end || !isfinite(number))
        return false;
    value = number;
    return true;
}

static bool FromText(const char* text, bool& value)
{
    static const char* const aOff[] = {"0", "off", "false", "no"};
    static const char* const aOn[] = {"1", "on", "true", "yes"};
    for (size_t i = 0; i < sizeof(aOff) / sizeof(aOff[0]); i++)
    {
        value = EqualNoCase(aOn[i], text);
        if (value || EqualNoCase(aOff[i], text))
            return true;
    }
    return false;
}

template <typename T>
CConVar<T>::CConVar(const char* pName, T defaultValue, const char* pDescription, int32 flags, ChangeProc pChangeProc) :
    CConVarBase(pName, pDescription, flags, pChangeProc), m_value(defaultValue), m_default(defaultValue), m_min(), m_max(), m_bLimits(false)
{}

template <typename T>
CConVar<T>::CConVar(const char* pName, T defaultValue, T min, T max, const char* pDescription, int32 flags, ChangeProc pChangeProc) :
    CConVarBase(pName, pDescription, flags, pChangeProc), m_value(defaultValue), m_default(defaultValue), m_min(min), m_max(max), m_bLimits(true)
{}

template <typename T>
T CConVar<T>::Limit(T value) const
{
    if (!m_bLimits)
        return value;
    return value < m_min ? m_min : (value > m_max ? m_max : value);
}

template <typename T>
void CConVar<T>::Set(T value)
{
    value = Limit(value);
    if (value == GetValue())
        return;
    SetValue(value);
    Changed();
}

template <typename T>
std::string CConVar<T>::GetText() const
{
    return ValueToText(GetValue());
}

template <typename T>
std::string CConVar<T>::GetDefaultText() const
{
    return ValueToText(m_default);
}

template <typename T>
std::string CConVar<T>::GetLimitsText() const
{
    return m_bLimits ? ToText(m_min) + " to " + ToText(m_max) : std::string();
}

template <typename T>
bool CConVar<T>::SetText(const char* pText)
{
    T value;
    if (!TextToValue(pText, value))
        return false;
    Set(value);
    return true;
}

template <typename T>
void CConVar<T>::Reset()
{
    Set(m_default);
}

template <typename T>
void CConVar<T>::LoadText(const char* pText)
{
    T value;
    if (TextToValue(pText, value))
        SetValue(Limit(value));
}

template <typename T>
void CConVar<T>::Toggle()
{
    Set(GetValue() == T() ? T(1) : T());
}

template <typename T>
bool CConVar<T>::IsSwitch() const
{
    return std::is_same<T, bool>::value;
}

template <typename T>
std::string CConVar<T>::ValueToText(T value) const
{
    return ToText(value);
}

template <typename T>
bool CConVar<T>::TextToValue(const char* pText, T& value) const
{
    return FromText(pText, value);
}

template class CConVar<bool>;
template class CConVar<int32>;
template class CConVar<float>;

static const char* const aSwitchNames[] = {"0", "1"};

CConVarList::CConVarList(const char* pName, bool bDefault, const char* pDescription, int32 flags, ChangeProc pChangeProc) :
    CConVarList(pName, bDefault, aSwitchNames, pDescription, flags, pChangeProc)
{}

bool CConVarList::IsSwitch() const
{
    return m_pNames == aSwitchNames;
}

std::string CConVarList::GetLimitsText() const
{
    std::string text;
    if (IsSwitch())
        return text;
    for (int32 i = 0; i < m_numNames; i++)
    {
        if (i > 0)
            text += ", ";
        text += m_pNames[i];
    }
    return text;
}

std::string CConVarList::ValueToText(int32 value) const
{
    return m_pNames[value];
}

bool CConVarList::TextToValue(const char* pText, int32& value) const
{
    if (IsSwitch())
    {
        bool bOn;
        if (!FromText(pText, bOn))
            return false;
        value = bOn;
        return true;
    }
    for (int32 i = 0; i < m_numNames; i++)
    {
        if (EqualNoCase(m_pNames[i], pText))
        {
            value = i;
            return true;
        }
    }
    int32 number;
    if (!FromText(pText, number) || number < 0 || number >= m_numNames)
        return false;
    value = number;
    return true;
}

static void AddLine(const char* text)
{
    std::lock_guard<std::mutex> lock(s_mutex);
    s_lines.push_back(text);
    if (s_lines.size() > CONSOLE_MAX_LINES)
    {
        s_lines.pop_front();
        s_firstLine++;
    }
}

uint64 CConsole::GetLines(uint64 from, std::vector<std::string>& lines)
{
    std::lock_guard<std::mutex> lock(s_mutex);
    for (size_t i = from > s_firstLine ? (size_t)(from - s_firstLine) : 0; i < s_lines.size(); i++)
        lines.push_back(s_lines[i]);
    return s_firstLine;
}

void CConsole::Clear()
{
    std::lock_guard<std::mutex> lock(s_mutex);
    s_firstLine += s_lines.size();
    s_lines.clear();
}

// std::cout's and std::cerr's lines, the console's and the terminal's both
class COutputBuffer : public std::streambuf
{
public:
    std::streambuf* m_pTerminal = NULL;

    void Flush()
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        if (!m_line.empty())
            PrintLine();
    }

protected:
    int overflow(int c) override
    {
        if (c == traits_type::eof())
            return traits_type::not_eof(c);
        char ch = (char)c;
        xsputn(&ch, 1);
        return c;
    }

    std::streamsize xsputn(const char* s, std::streamsize n) override
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        if (m_pTerminal)
            m_pTerminal->sputn(s, n);
        for (std::streamsize i = 0; i < n; i++)
        {
            if (s[i] == '\n')
                PrintLine();
            else if (s[i] != '\r')
                m_line += s[i];
        }
        return n;
    }

    int sync() override
    {
        if (m_pTerminal)
            m_pTerminal->pubsync();
        return 0;
    }

private:
    std::mutex m_mutex;
    std::string m_line;

    void PrintLine()
    {
        CLog::Print("%s", m_line.c_str());
        m_line.clear();
    }
};

// std::cin's: what's typed in the console while something waits on it
class CInputBuffer : public std::streambuf
{
public:
    bool IsWaiting()
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        return m_numWaiting > 0;
    }

    void Push(const char* text)
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_lines.push_back(std::string(text) + "\n");
        m_ready.notify_one();
    }

    void Close()
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_bClosed = true;
        m_ready.notify_all();
    }

protected:
    int underflow() override
    {
        // the game's thread would never draw the console it waits on
        if (std::this_thread::get_id() == m_mainThread)
            return traits_type::eof();
        std::unique_lock<std::mutex> lock(m_mutex);
        m_numWaiting++;
        m_ready.wait(lock, [this] { return !m_lines.empty() || m_bClosed; });
        m_numWaiting--;
        if (m_lines.empty())
            return traits_type::eof();
        m_current = std::move(m_lines.front());
        m_lines.pop_front();
        setg(&m_current[0], &m_current[0], &m_current[0] + m_current.size());
        return traits_type::to_int_type(m_current[0]);
    }

private:
    std::mutex m_mutex;
    std::condition_variable m_ready;
    std::deque<std::string> m_lines;
    std::string m_current;
    int m_numWaiting = 0;
    bool m_bClosed = false;

public:
    std::thread::id m_mainThread;
};

// not statics: an exit past Shutdown still flushes the streams into them
static COutputBuffer* s_pCout;
static COutputBuffer* s_pCerr;
static COutputBuffer* s_pDebugOutput;
static CInputBuffer* s_pCin;
static std::streambuf* s_pOldCin;

static void DebugOutput(const char* text, size_t length)
{
    // windows gives it in the system's charset, the console is utf-8
    std::string ansi(text, length);
    std::string utf8(length * UTF8_MAX_CHAR + 1, '\0');
    s_pDebugOutput->sputn(utf8.data(), (std::streamsize)SystemToUtf8(ansi.c_str(), &utf8[0], utf8.size()));
}

void CConsole::HookStreams()
{
    s_pCout = new COutputBuffer;
    s_pCerr = new COutputBuffer;
    s_pCin = new CInputBuffer;
    s_pCin->m_mainThread = std::this_thread::get_id();
    s_pCout->m_pTerminal = std::cout.rdbuf(s_pCout);
    s_pCerr->m_pTerminal = std::cerr.rdbuf(s_pCerr);
    s_pOldCin = std::cin.rdbuf(s_pCin);
    // OutputDebugString's to the terminal as well
    if (!s_pDebugOutput)
        s_pDebugOutput = new COutputBuffer;
    s_pDebugOutput->m_pTerminal = s_pCerr->m_pTerminal;
    SetDebugOutputHandler(DebugOutput);
}

static void UnhookStreams()
{
    if (!s_pCout)
        return;
    // another thread may be in the handler still, it keeps its buffer
    SetDebugOutputHandler(NULL);
    s_pDebugOutput->Flush();
    // a thread still waiting on std::cin keeps it
    s_pCin->Close();
    std::cin.rdbuf(s_pOldCin);
    std::cout.rdbuf(s_pCout->m_pTerminal);
    std::cerr.rdbuf(s_pCerr->m_pTerminal);
    s_pCout->Flush();
    s_pCerr->Flush();
    delete s_pCout;
    delete s_pCerr;
    s_pCout = s_pCerr = NULL;
    s_pCin = NULL;
}

static Command* FindCommand(const char* name)
{
    for (Command& command : s_commands)
    {
        if (command.name == name)
            return &command;
    }
    return NULL;
}

void CConsole::AddCommand(const char* name, const char* description, ConsoleCommandProc proc, bool bBuiltIn)
{
    if (Command* command = FindCommand(name))
    {
        command->description = description ? description : "";
        command->proc = proc;
        command->bBuiltIn = bBuiltIn;
        command->namedProc = NULL;
        command->holdProc = NULL;
        return;
    }
    s_commands.push_back({name, description ? description : "", proc, bBuiltIn, NULL, NULL});
}

void CConsole::AddNamedCommand(const char* name, const char* description, ConsoleNamedCommandProc proc)
{
    AddCommand(name, description, NULL);
    FindCommand(name)->namedProc = proc;
}

void CConsole::AddHoldCommand(const char* name, const char* description, ConsoleHoldCommandProc proc)
{
    std::string down = std::string("+") + name;
    AddCommand(down.c_str(), description, NULL, true);
    FindCommand(down.c_str())->holdProc = proc;
}

bool CConsole::RemoveCommand(const char* name)
{
    for (auto it = s_commands.begin(); it != s_commands.end(); ++it)
    {
        if (it->name == name && !it->bBuiltIn)
        {
            s_commands.erase(it);
            return true;
        }
    }
    return false;
}

// the hold command a "-name" ends
static const Command* FindReleased(const char* name)
{
    const Command* command = name[0] == '-' ? FindCommand((std::string("+") + (name + 1)).c_str()) : NULL;
    return command && command->holdProc ? command : NULL;
}

static std::string* FindAlias(const char* name)
{
    for (auto& alias : s_aliases)
    {
        if (alias.name == name)
            return &alias.text;
    }
    return NULL;
}

static bool IsNameTaken(const char* name)
{
    return FindCommand(name) || FindReleased(name) || CConVarBase::Find(name);
}

bool CConsole::HasCommand(const char* name)
{
    return IsNameTaken(name) || FindAlias(name);
}

void CConsole::SetCommandDescription(const char* name, const char* description)
{
    if (Command* command = FindCommand(name))
        command->description = description ? description : "";
}

// the window starts the second column at the tab, the spaces line it up in the log's file
static void PrintColumns(const std::string& first, const std::string& second)
{
    CLog::Print("%-30s\t%s", first.c_str(), second.c_str());
}

static void PrintCommand(const Command& command)
{
    PrintColumns(command.name, command.description.empty() ? "[no description]" : command.description);
}

static void PrintVariable(const CConVarBase& variable)
{
    std::string limits = variable.GetLimitsText();
    std::string text = std::string(variable.GetDescription()) + " (";
    if (!limits.empty())
        text += limits + "; ";
    text += "default " + variable.GetDefaultText();
    if (variable.HasFlag(CVAR_RESTART))
        text += ", from the next start";
    PrintColumns(std::string(variable.GetName()) + " = " + variable.GetText(), text + ")");
}

static std::vector<const Command*> GetSortedCommands()
{
    std::vector<const Command*> sorted;
    for (const Command& command : s_commands)
        sorted.push_back(&command);
    std::sort(sorted.begin(), sorted.end(), [](const Command* a, const Command* b) { return a->name < b->name; });
    return sorted;
}

static void PrintAll()
{
    std::vector<const Command*> sorted = GetSortedCommands();
    CLog::Print("* Console commands:");
    for (const Command* command : sorted)
    {
        if (command->bBuiltIn && !command->holdProc)
            PrintCommand(*command);
    }
    CLog::Print("\n* Actions for bind, held while the key is:");
    for (const Command* command : sorted)
    {
        if (command->holdProc)
            PrintCommand(*command);
    }
    CLog::Print("\n* Console variables:");
    for (const CConVarBase* variable = CConVarBase::GetFirst(); variable; variable = variable->GetNext())
        PrintVariable(*variable);
    bool bHeader = false;
    for (const Command* command : sorted)
    {
        if (command->bBuiltIn)
            continue;
        if (!bHeader)
        {
            CLog::Print("\n* Custom console commands:");
            bHeader = true;
        }
        PrintCommand(*command);
    }
}

static void CmdHelp(const char* params)
{
    if (!*params)
    {
        PrintAll();
        return;
    }
    if (const Command* command = FindCommand(params))
        PrintCommand(*command);
    else if (const CConVarBase* variable = CConVarBase::Find(params))
        PrintVariable(*variable);
    else if (const std::string* alias = FindAlias(params))
        PrintColumns(params, *alias);
    else
        CLog::Print("! Unknown command '%s'", params);
}

static void CmdFind(const char* params)
{
    if (!*params)
    {
        CLog::Print("! find what? find <text>");
        return;
    }
    std::string text = ToLower(params);
    auto matches = [&text](const std::string& name, const std::string& description) {
        return ToLower(name).find(text) != std::string::npos || ToLower(description).find(text) != std::string::npos;
    };

    bool bFound = false;
    for (const Command* command : GetSortedCommands())
    {
        if (matches(command->name, command->description))
        {
            PrintCommand(*command);
            bFound = true;
        }
    }
    for (const CConVarBase* variable = CConVarBase::GetFirst(); variable; variable = variable->GetNext())
    {
        if (matches(variable->GetName(), variable->GetDescription()))
        {
            PrintVariable(*variable);
            bFound = true;
        }
    }
    if (!bFound)
        CLog::Print("! nothing with '%s'", params);
}

static void PrintValue(const CConVarBase& variable)
{
    CLog::Print("%s = %s%s", variable.GetName(), variable.GetText().c_str(), variable.HasFlag(CVAR_RESTART) ? " (from the next start)" : "");
}

static void CmdReset(const char* params)
{
    CConVarBase* variable = CConVarBase::Find(params);
    if (!variable)
    {
        CLog::Print("! no variable '%s'", params);
        return;
    }
    variable->Reset();
    PrintValue(*variable);
}

static void CmdToggle(const char* params)
{
    CConVarBase* variable = CConVarBase::Find(params);
    if (!variable)
    {
        CLog::Print("! no variable '%s'", params);
        return;
    }
    variable->Toggle();
    PrintValue(*variable);
}

static void CmdExec(const char* params)
{
    if (!CConsole::ExecuteFile(params))
        CLog::Print("! can't run '%s'", params);
}

static void CmdEcho(const char* params)
{
    CLog::Print("%s", CConsole::Unquote(params).c_str());
}

static void CmdClear(const char* params)
{
    CConsole::Clear();
}

static void CmdAlias(const char* params)
{
    std::string line = params;
    if (line.empty())
    {
        if (s_aliases.empty())
            CLog::Print("no aliases, make one: alias <name> \"<commands>\"");
        for (const auto& alias : s_aliases)
            PrintColumns(alias.name, alias.text);
        return;
    }

    std::string name = CConsole::GetLineName(line);
    size_t start = line.find_first_not_of(' ', name.size());
    std::string* current = FindAlias(name.c_str());
    if (start == std::string::npos)
    {
        if (current)
            PrintColumns(name, *current);
        else
            CLog::Print("! no alias '%s'", name.c_str());
        return;
    }
    if (name.empty() || name.find('"') != std::string::npos)
    {
        CLog::Print("! '%s' can't be a name", name.c_str());
        return;
    }
    if (IsNameTaken(name.c_str()))
    {
        CLog::Print("! '%s' is a command or a variable already", name.c_str());
        return;
    }

    std::string text = CConsole::Unquote(line.substr(start));
    if (current && *current == text)
        return;
    if (current)
        *current = text;
    else
        s_aliases.push_back({name, text});
    CConsole::SaveConfig();
}

static void CmdUnalias(const char* params)
{
    for (auto it = s_aliases.begin(); it != s_aliases.end(); ++it)
    {
        if (it->name == params)
        {
            s_aliases.erase(it);
            CConsole::SaveConfig();
            return;
        }
    }
    CLog::Print("! no alias '%s'", params);
}

void CConsole::FindCompletions(const char* text, std::vector<ConsoleCompletion>& completions)
{
    completions.clear();
    size_t length = strlen(text);
    if (!length)
        return;

    for (const Command& command : s_commands)
    {
        if (strncmp(command.name.c_str(), text, length) == 0)
            completions.push_back({command.name.c_str(), command.bBuiltIn ? COMPLETION_BUILT_IN : COMPLETION_COMMAND});
    }
    for (const CConVarBase* variable = CConVarBase::GetFirst(); variable; variable = variable->GetNext())
    {
        if (strncmp(variable->GetName(), text, length) == 0)
            completions.push_back({variable->GetName(), COMPLETION_VARIABLE});
    }
    for (const auto& alias : s_aliases)
    {
        if (strncmp(alias.name.c_str(), text, length) == 0)
            completions.push_back({alias.name.c_str(), COMPLETION_ALIAS});
    }
    std::sort(completions.begin(), completions.end(), [](const ConsoleCompletion& a, const ConsoleCompletion& b) { return strcmp(a.pText, b.pText) < 0; });
    // nothing more to complete, a variable's shows its value
    if (completions.size() == 1 && completions[0].type != COMPLETION_VARIABLE && strcmp(completions[0].pText, text) == 0)
        completions.clear();
}

// "name" switches a switch and shows the rest, "name value" sets it
static void ExecuteVariable(CConVarBase& variable, const char* params)
{
    if (s_bLoadingConfig)
    {
        variable.LoadText(params);
        return;
    }
    if (!*params && !variable.IsSwitch())
    {
        PrintVariable(variable);
        return;
    }
    if (!*params)
        variable.Toggle();
    else if (!variable.SetText(params))
    {
        CLog::Print("! '%s' is no value for %s", params, variable.GetName());
        return;
    }
    PrintValue(variable);
}

// from the first character that isn't blank to the last
static std::string TrimLine(const std::string& line)
{
    size_t start = line.find_first_not_of(' ');
    return start == std::string::npos ? std::string() : line.substr(start, line.find_last_not_of(' ') - start + 1);
}

std::string CConsole::GetLineName(const std::string& line)
{
    size_t start = line.find_first_not_of(' ');
    return start == std::string::npos ? std::string() : line.substr(start, line.find_first_of("; ", start) - start);
}

std::string CConsole::Unquote(const std::string& text)
{
    if (text.size() >= 2 && text.front() == '"' && text.back() == '"')
        return TrimLine(text.substr(1, text.size() - 2));
    return text;
}

std::string CConsole::Quote(const std::string& text)
{
    return "\"" + text + "\"";
}

static void ExecuteAlias(const char* name, const std::string& text, const std::string& params)
{
    static int s_depth;
    if (s_depth >= CONSOLE_MAX_ALIAS_DEPTH)
    {
        CLog::Print("! alias '%s' runs itself or is too deep", name);
        return;
    }
    // a copy, the alias may change what it is
    std::string line = params.empty() ? text : text + " " + params;
    s_depth++;
    CConsole::Execute(line.c_str());
    s_depth--;
}

static void ExecuteLine(const std::string& line)
{
    if (line.empty())
        return;

    size_t space = line.find(' ');
    std::string name = line.substr(0, space);
    std::string params = space == std::string::npos ? std::string() : line.substr(line.find_first_not_of(' ', space));

    if (const Command* command = FindCommand(name.c_str()))
    {
        if (command->holdProc)
            command->holdProc(name.c_str() + 1, true);
        else if (command->namedProc)
            command->namedProc(name.c_str(), params.c_str());
        else
            command->proc(params.c_str());
    }
    else if (const Command* released = FindReleased(name.c_str()))
        released->holdProc(name.c_str() + 1, false);
    else if (CConVarBase* variable = CConVarBase::Find(name.c_str()))
        ExecuteVariable(*variable, params.c_str());
    else if (const std::string* alias = FindAlias(name.c_str()))
        ExecuteAlias(name.c_str(), *alias, params);
    else if (!s_pUnknownCommandProc || !s_pUnknownCommandProc(line.c_str()))
        CLog::Print("Unknown command '%s'", name.c_str());
}

// a ';' ends the console's own commands, a script's or a plugin's may have it in its text and ends only before a known name
static bool IsSeparator(const std::string& line, size_t start, size_t pos)
{
    std::string name = CConsole::GetLineName(line.substr(start, pos - start));
    const Command* command = FindCommand(name.c_str());
    if (command ? command->bBuiltIn : name.empty() || CConsole::HasCommand(name.c_str()))
        return true;
    size_t next = line.find_first_not_of("; ", pos);
    return next != std::string::npos && CConsole::HasCommand(CConsole::GetLineName(line.substr(next)).c_str());
}

// "//" after a space, a '#' only where a command begins (it's a key and a colour too), and a line that begins with ';'
static bool IsComment(const std::string& line, size_t start, size_t pos)
{
    bool bBegins = line.find_first_not_of(' ', start) == pos;
    if (line.compare(pos, 2, "//") == 0)
        return bBegins || line[pos - 1] == ' ';
    return bBegins && (line[pos] == '#' || (line[pos] == ';' && start == 0));
}

void CConsole::Split(const char* text, std::vector<std::string>& lines)
{
    std::string line = text;
    lines.clear();
    auto add = [&lines](const std::string& part) {
        std::string trimmed = TrimLine(part);
        if (!trimmed.empty())
            lines.push_back(trimmed);
    };

    size_t start = 0;
    bool bQuoted = false;
    for (size_t i = 0; i < line.size(); i++)
    {
        if (line[i] == '"')
            bQuoted = !bQuoted;
        if (!bQuoted && IsComment(line, start, i))
        {
            line.resize(i);
            break;
        }
        if (line[i] != ';' || bQuoted || !IsSeparator(line, start, i))
            continue;
        add(line.substr(start, i - start));
        start = i + 1;
    }
    add(line.substr(start));
}

void CConsole::Execute(const char* text)
{
    std::vector<std::string> lines;
    Split(text, lines);
    for (const std::string& line : lines)
        ExecuteLine(line);
}

static FILE* OpenConfig(const std::string& name)
{
    std::string path = s_folder + name;
    FILE* file = GameFOpen(path.c_str(), "rb");
    return file ? file : GameFOpen((path + ".cfg").c_str(), "rb");
}

bool CConsole::ExecuteFile(const char* name)
{
    static int s_depth;
    if (!*name || s_depth >= CONSOLE_MAX_FILE_DEPTH)
        return false;
    FILE* file = OpenConfig(name);
    if (!file)
        return false;
    std::string data;
    char buffer[4096];
    size_t read;
    while ((read = fread(buffer, 1, sizeof(buffer), file)) > 0)
        data.append(buffer, read);
    fclose(file);

    s_depth++;
    size_t start = data.compare(0, 3, "\xEF\xBB\xBF") == 0 ? 3 : 0;
    while (start < data.size())
    {
        size_t end = data.find_first_of("\r\n", start);
        if (end == std::string::npos)
            end = data.size();
        std::string line = data.substr(start, end - start);
        std::replace(line.begin(), line.end(), '\t', ' ');
        Execute(line.c_str());
        start = end + 1;
    }
    s_depth--;
    return true;
}

void CConsole::SetUnknownCommandHandler(ConsoleUnknownCommandProc proc)
{
    s_pUnknownCommandProc = proc;
}

void CConsole::Submit(const char* text)
{
    if (s_pCin && s_pCin->IsWaiting())
    {
        s_pCin->Push(text);
        return;
    }
    if (strspn(text, " ") != strlen(text) && (s_history.empty() || s_history.back() != text))
    {
        s_history.push_back(text);
        if (s_history.size() > CONSOLE_MAX_HISTORY)
            s_history.erase(s_history.begin());
    }
    Execute(text);
}

const std::vector<std::string>& CConsole::GetHistory()
{
    return s_history;
}

void CConsole::AddConfigProc(ConsoleConfigProc proc)
{
    s_configProcs.push_back(proc);
}

bool CConsole::IsLoadingConfig()
{
    return s_bLoadingConfig;
}

void CConsole::LoadConfig()
{
    s_bLoadingConfig = true;
    ExecuteFile(CONSOLE_CONFIG_NAME);
    s_bLoadingConfig = false;
    s_bConfigLoaded = true;
}

void CConsole::HoldSaving(bool bHold)
{
    s_bHoldSaving = bHold;
    if (!bHold)
        SaveConfig();
}

void CConsole::SaveConfig()
{
    if (!s_bConfigLoaded || s_bHoldSaving)
        return;

    std::vector<std::string> lines = {"// the game writes this file, your own commands go to autoexec.cfg"};
    for (ConsoleConfigProc proc : s_configProcs)
        proc(lines);
    for (const ConsoleAlias& alias : s_aliases)
        lines.push_back("alias " + alias.name + " " + Quote(alias.text));
    for (const CConVarBase* variable = CConVarBase::GetFirst(); variable; variable = variable->GetNext())
    {
        if (variable->HasFlag(CVAR_SAVE))
            lines.push_back(std::string(variable->GetName()) + " " + variable->GetText());
    }

    std::string data;
    for (const std::string& line : lines)
        data += line + "\r\n";
    static std::string s_saved;
    if (data == s_saved)
        return;
    FILE* file = GameFOpen((s_folder + CONSOLE_CONFIG_NAME).c_str(), "wb");
    if (!file)
        return;
    fwrite(data.data(), 1, data.size(), file);
    fclose(file);
    s_saved = data;
}

void CConsole::Init(const char* pFolder)
{
    s_folder = pFolder;
    CLog::SetListener(AddLine);

    AddCommand("help", "show all commands and variables, or one: help <name>", CmdHelp, true);
    AddCommand("cmdlist", "sampfuncs' name for help", CmdHelp, true);
    AddCommand("find", "find commands and variables by a part of the name or the description: find <text>", CmdFind, true);
    AddCommand("reset", "set a variable to its default: reset <name>", CmdReset, true);
    AddCommand("toggle", "switch a variable between 0 and 1: toggle <name>", CmdToggle, true);
    AddCommand("exec", "run the commands of a file from the user files: exec <file.cfg>", CmdExec, true);
    AddCommand("echo", "print a text: echo <text>", CmdEcho, true);
    AddCommand("clear", "clear console output", CmdClear, true);
    AddCommand("alias", "name a few commands, or show the names there are: alias <name> \"<commands>\"", CmdAlias, true);
    AddCommand("unalias", "forget an alias: unalias <name>", CmdUnalias, true);
}

void CConsole::Shutdown()
{
    UnhookStreams();
    HoldSaving(false);
}
