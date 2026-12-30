#pragma once

#include "_types.h"

#include <string>
#include <vector>

// the console's base: its lines, commands, variables and aliases. It knows nothing of the game, which adds its own on top,
// and nothing of the window (GUI/Windows/ConsoleWindow.h)

enum eConVarFlags
{
    CVAR_SAVE = 1 << 0,               // kept in console.cfg
    CVAR_RESTART = 1 << 1,            // takes effect on the next start
    CVAR_OPTION = 1 << 2,             // a bool with a checkbox in the options window
};

class CConVarBase
{
public:
    typedef void (*ChangeProc)(CConVarBase& variable);            // after a change, not for a file's value

    CConVarBase(const CConVarBase&) = delete;
    CConVarBase& operator=(const CConVarBase&) = delete;

    static CConVarBase* GetFirst();
    CConVarBase* GetNext() const
    {
        return m_pNext;
    }
    static CConVarBase* Find(const char* pName);

    const char* GetName() const
    {
        return m_pName;
    }
    const char* GetDescription() const
    {
        return m_pDescription;
    }
    bool HasFlag(eConVarFlags flag) const
    {
        return (m_flags & flag) != 0;
    }

    virtual std::string GetText() const = 0;
    virtual std::string GetDefaultText() const = 0;
    virtual std::string GetLimitsText() const = 0;            // "0.1 to 4", empty without
    virtual bool SetText(const char* pText) = 0;              // false if the text's no value of its type
    virtual void LoadText(const char* pText) = 0;             // a file's value, one that's no value of its type leaves it as it is
    virtual void Reset() = 0;
    virtual void Toggle() = 0;                    // between 0 and 1, off and on
    virtual bool IsSwitch() const = 0;            // off or on, its name alone switches it

protected:
    CConVarBase(const char* pName, const char* pDescription, int32 flags, ChangeProc pChangeProc);
    void Changed();

private:
    const char* m_pName;
    const char* m_pDescription;
    int32 m_flags;
    ChangeProc m_pChangeProc;
    CConVarBase* m_pNext;
};

// a static of the file that uses it, there's no list to add it to: static CConVar s_fps("cl_showfps", false,
// "Show fps counter", CVAR_SAVE). T is bool, int32 or float, the default's
template <typename T>
class CConVar : public CConVarBase
{
public:
    CConVar(const char* pName, T defaultValue, const char* pDescription, int32 flags = 0, ChangeProc pChangeProc = NULL);
    CConVar(const char* pName, T defaultValue, T min, T max, const char* pDescription, int32 flags = 0, ChangeProc pChangeProc = NULL);

    T Get() const
    {
        return m_value;
    }
    void Set(T value);
    T GetMin() const
    {
        return m_min;
    }
    T GetMax() const
    {
        return m_max;
    }

    std::string GetText() const override;
    std::string GetDefaultText() const override;
    std::string GetLimitsText() const override;
    bool SetText(const char* pText) override;
    void LoadText(const char* pText) override;
    void Reset() override;
    void Toggle() override;
    bool IsSwitch() const override;

protected:
    virtual std::string ValueToText(T value) const;
    virtual bool TextToValue(const char* pText, T& value) const;
    // where the value is, a variable of something that's kept elsewhere has its own (FrontEnd/MenuSettings.cpp)
    virtual T GetValue() const
    {
        return m_value;
    }
    virtual void SetValue(T value)
    {
        m_value = value;
    }

private:
    T Limit(T value) const;

    T m_value;
    T m_default;
    T m_min;
    T m_max;
    bool m_bLimits;
};

// a number whose values have names, the console and the files take either and show the name
class CConVarList : public CConVar<int32>
{
public:
    template <int32 N>
    CConVarList(const char* pName, int32 defaultValue, const char* const (&aNames)[N], const char* pDescription, int32 flags = 0, ChangeProc pChangeProc = NULL) :
        CConVar<int32>(pName, defaultValue, 0, N - 1, pDescription, flags, pChangeProc), m_pNames(aNames), m_numNames(N)
    {}
    CConVarList(const char* pName, bool bDefault, const char* pDescription, int32 flags = 0, ChangeProc pChangeProc = NULL);            // off or on, as a bool one

    int32 GetNumNames() const
    {
        return m_numNames;
    }
    const char* GetValueName(int32 value) const
    {
        return m_pNames[value];
    }
    std::string GetLimitsText() const override;
    bool IsSwitch() const override;

protected:
    std::string ValueToText(int32 value) const override;
    bool TextToValue(const char* pText, int32& value) const override;

private:
    const char* const* m_pNames;
    int32 m_numNames;
};

// a variable only for the debug and mixed builds: a release has none, it's always 0 there and the code behind it goes
#ifdef RELEASE_BUILD
template <typename T>
class CDebugVar
{
public:
    constexpr CDebugVar(const char*, T, const char*, int32 = 0, CConVarBase::ChangeProc = NULL) {}
    constexpr CDebugVar(const char*, T, T, T, const char*, int32 = 0, CConVarBase::ChangeProc = NULL) {}

    constexpr T Get() const
    {
        return T();
    }
};
#else
template <typename T>
using CDebugVar = CConVar<T>;
#endif

enum eConsoleCompletion
{
    COMPLETION_BUILT_IN,
    COMPLETION_COMMAND,
    COMPLETION_VARIABLE,
    COMPLETION_ALIAS,
};

// what a typed text can become, pText is good until a command's added or removed
struct ConsoleCompletion
{
    const char* pText;
    eConsoleCompletion type;
};

typedef void (*ConsoleCommandProc)(const char* params);                 // a command's handler, params is what follows its name and the space
typedef bool (*ConsoleUnknownCommandProc)(const char* line);            // a line that's no command's, true if it took it
typedef void (*ConsoleNamedCommandProc)(const char* name, const char* params);
typedef void (*ConsoleHoldCommandProc)(const char* name, bool bDown);            // a hold command's, name is without its sign: down for "+name", up for "-name"
typedef void (*ConsoleConfigProc)(std::vector<std::string>& lines);              // adds its lines to console.cfg

class CConsole
{
public:
    static void Init(const char* pFolder);            // the commands and the log's lines from here on. The .cfg files are in this folder
    static void HookStreams();                        // std::cout, std::cerr and the debug output print here, std::cin reads what's typed
    static void Shutdown();                           // the streams back, console.cfg saved

    // console.cfg: the commands that bring the aliases, the variables and what else is added here back at the next start.
    // The game writes it over at a change, but not before it ran
    static void AddConfigProc(ConsoleConfigProc proc);
    static void LoadConfig();
    static bool IsLoadingConfig();
    static void SaveConfig();
    static void HoldSaving(bool bHold);            // a few changes saved at once, at the end

    // the printed lines are numbered from the start, the oldest go with time: adds those from this number on, with their
    // {RRGGBB} tags, and gives the number of the oldest one there is
    static uint64 GetLines(uint64 from, std::vector<std::string>& lines);
    static void Clear();

    // the built in ones are first in cmdlist and can't be removed
    static void AddCommand(const char* name, const char* description, ConsoleCommandProc proc, bool bBuiltIn = false);
    static void AddNamedCommand(const char* name, const char* description, ConsoleNamedCommandProc proc);
    // "+name" and "-name", what a bind holds while its key is down
    static void AddHoldCommand(const char* name, const char* description, ConsoleHoldCommandProc proc);
    static bool RemoveCommand(const char* name);            // false for a built in one or none
    static bool HasCommand(const char* name);               // a variable's name is taken too, and an alias's
    static void SetCommandDescription(const char* name, const char* description);
    static void SetUnknownCommandHandler(ConsoleUnknownCommandProc proc);
    static void FindCompletions(const char* text, std::vector<ConsoleCompletion>& completions);

    static void Execute(const char* text);                                           // a line, or a few with ';' between them. "//" and '#' begin a comment
    static void Split(const char* text, std::vector<std::string>& lines);            // the lines Execute would run
    static std::string GetLineName(const std::string& line);
    static std::string Unquote(const std::string& text);            // the text without the quotes around it, and with them
    static std::string Quote(const std::string& text);
    static bool ExecuteFile(const char* name);            // a file's lines, its name is from Init's folder, with or without .cfg. False if there's none
    static void Submit(const char* text);                 // a line the user typed: std::cin's if a thread waits on it, else executed and kept in the history
    static const std::vector<std::string>& GetHistory();
};
