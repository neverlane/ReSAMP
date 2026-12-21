// sampfuncs' console on imgui: its window, its commands, its options in console.ini and its log
#include "console.h"

#include "../Audio/AEAudioEnvironment.h"
#include "../Audio/AEAudioMixer.h"
#include "../Audio/AESoundManager.h"
#include "../Buildings/Building.h"
#include "../Buildings/IplStore.h"
#include "../Collision/ColPoint.h"
#include "../Collision/ColStore.h"
#include "../Core/Camera.h"
#include "../Core/Clock.h"
#include "../Core/Dummy.h"
#include "../Core/EntryInfoNode.h"
#include "../Core/Main.h"
#include "../Core/Pools.h"
#include "../Core/Renderer.h"
#include "../Core/TimeCycle.h"
#include "../Core/Timer.h"
#include "../Core/World.h"
#include "../Core/player.h"
#include "../Core/zones.h"
#include "../ModLoader/ModLoaderIni.h"
#include "../ModelInfo/ModelInfo.h"
#include "../Network/actorpool.h"
#include "../Network/labelpool.h"
#include "../Network/netgame.h"
#include "../Network/objectpool.h"
#include "../Network/pickuppool.h"
#include "../Network/playerpool.h"
#include "../Network/remoteplayer.h"
#include "../Network/textdrawpool.h"
#include "../Network/vehiclepool.h"
#include "../Objects/Object.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/PlayerPed.h"
#include "../Renderer/Streaming.h"
#include "../Renderer/occlusion.h"
#ifdef USE_AMD_FSR
#include "../Renderer/MotionVectors.h"
#endif
#include "../Renderer/specialfx.h"
#include "../Renderer/weather.h"
#include "../Renderer/zonecull.h"
#include "../RwStuff/TxdStore.h"
#include "../Text/text.h"
#include "../Vehicles/Vehicle.h"
#include "../app/app.h"
#include "../platform/platform.h"
#include "DXUT/dxutgui.h"
#include "DXUT/fontface.h"
#include "chatwindow.h"
#include "cmdwindow.h"
#include "netstats.h"

#include <SDL3/SDL.h>
#include <condition_variable>
#include <deque>
#include <imgui.h>
#include <imgui_internal.h>
#include <mutex>

#include <algorithm>
#include <iostream>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <vector>

#define CONSOLE_FILE "console.ini"
#define CONSOLE_LOG_FILE "console.log"

static const char* const CONSOLE_SECTION = "console";
static const char* const CONSOLE_MACRO_SECTION = "macro";

// the oldest lines go past this many
static const size_t CONSOLE_MAX_LINES = 2000;
// macros in macros, this deep
static const int CONSOLE_MAX_MACRO_DEPTH = 8;
// autocomplete's rows
static const int CONSOLE_MAX_SUGGESTIONS = 10;
// the font height sampfuncs' sizes are for, they grow with the menu's font past it
static const float CONSOLE_BASE_FONT_SIZE = 13.0f;

// sampfuncs' colours, argb
enum : uint32
{
    COLOUR_WINDOW = 0xff2a2a2a,
    COLOUR_SHADOW = 0x80262626,
    // the output's and the input's, inside a frame of COLOUR_FIELD_FRAME
    COLOUR_FIELD = 0xff353535,
    COLOUR_FIELD_FRAME = 0xff262626,
    COLOUR_LIST = 0xff262626,
    COLOUR_CLOSE = 0xff383838,
    COLOUR_TEXT = 0xffd5dadd,
    COLOUR_COMMAND = 0xffced2d7,
    COLOUR_SELECTION = 0x506482d2,
    COLOUR_BUTTON = 0xff3e3e3e,
    COLOUR_BUTTON_HOVERED = 0xff484f60,
    COLOUR_BUTTON_ACTIVE = 0xff3b414f,
    COLOUR_SUBMIT = 0xff434e61,
    COLOUR_SUBMIT_HOVERED = 0xff515d72,
    COLOUR_SUBMIT_ACTIVE = 0xff394253,
    // autocomplete's rows
    COLOUR_LIST_ROW = 0x1e485060,
    COLOUR_LIST_HOVERED = 0x6450596b,
    COLOUR_LIST_SELECTED = 0x78485060,
    COLOUR_SELECTED_TEXT = 0xffffffff,
    // its options dialog's
    COLOUR_OPTIONS_BORDER = 0xff202020,
    COLOUR_OPTIONS_CLOSE = 0xff383838,
    COLOUR_CHECKBOX_FRAME = 0xff353535,
    COLOUR_CHECKBOX = 0xff2a2a2a,
    COLOUR_CHECKBOX_CHECKED = 0xff3b5d91,
    COLOUR_CLOSE_HOVERED = 0xff724444,
    COLOUR_CLOSE_ACTIVE = 0xff5c3d3d,
    COLOUR_SCROLLBAR = 0xff2a2a2a,
    COLOUR_SCROLL_GRAB = 0xff434343,
    COLOUR_SCROLL_HOVERED = 0xff6a6a6a,
    COLOUR_SCROLL_ACTIVE = 0xff4e4e4e,
    COLOUR_OWNED_COMMAND = 0xff9cb2d8,
    COLOUR_MACRO = 0xffb9d99d,
    COLOUR_DEBUG = 0xffdddddd,
    COLOUR_FPS = 0xc8ffd23f,
};

// sampfuncs' sizes in pixels at CONSOLE_BASE_FONT_SIZE
static const float CONSOLE_MIN_WIDTH = 260.0f;
static const float CONSOLE_MIN_HEIGHT = 200.0f;
static const float CONSOLE_PADDING = 5.0f;
static const float CONSOLE_TITLE_HEIGHT = 22.0f;
static const float CONSOLE_SCROLLBAR = 6.0f;
static const float CONSOLE_TEXT_PADDING = 4.0f;
static const float CONSOLE_INPUT_HEIGHT = 25.0f;
static const float CONSOLE_SUBMIT_WIDTH = 60.0f;
static const float CONSOLE_GAP = 4.0f;
static const float CONSOLE_PROMPT_WIDTH = 18.0f;
static const float CONSOLE_BUTTON_WIDTH = 36.0f;
static const float CONSOLE_BUTTON_HEIGHT = 18.0f;
static const float CONSOLE_LIST_X = 19.0f;
static const float CONSOLE_LIST_WIDTH = 240.0f;

// sampfuncs' small fonts 8 (tahoma stands in) and consolas 8 bold for the title, a bit bigger to be readable
static const float CONSOLE_FONT_SIZE = 16.0f;
// the fps counter's lucida console 9, an em of 12 pixels, its line as high, half as big again
static const float CONSOLE_FPS_FONT_SIZE = 18.0f;

// its options dialog's
static const float OPTIONS_WIDTH = 300.0f;
static const float OPTIONS_TITLE_HEIGHT = 24.0f;
static const float OPTIONS_PADDING = 12.0f;
static const float OPTIONS_ROW_HEIGHT = 11.0f;
static const float OPTIONS_ROW_GAP = 7.0f;
static const float OPTIONS_BOX = 12.0f;
static const float OPTIONS_BOX_INSET = 2.0f;
static const char* const CONSOLE_TITLE = "{D1CEC1}console";

// console.ini's keys, sampfuncs' names, and the options' labels
static const struct
{
    const char* pKey;
    const char* pLabel;
    bool bRestart;
} aOptionInfo[NUM_CONSOLE_OPTIONS] = {
    {"logging", "Enable logging", false},
    {"console-use-alternate-key", "Use 2 + tilde key combo to show console", false},
    {"multiprocess", "Enable multiprocess", true},
    {"exception-handler", "Use built-in exception handler", true},
    {"window-mode", "Window mode", false},
    {"window-mode-topmost", "Window topmost", false},
    {"window-mode-no-border", "Window mode without titlebar", false},
    {"fps", "Show fps counter", false},
    {"debug-mode", "Debug mode", false},
};

static const char* const aRectKeys[4] = {"x", "y", "width", "height"};

struct ColourRun
{
    uint32 start;
    uint32 end;
    ImU32 colour;
};

struct Line
{
    std::string text; // without the colour tags
    std::vector<ColourRun> runs;
    float width; // at s_fMeasuredSize, < 0 until measured
};

struct Command
{
    std::string name;
    std::string description;
    ConsoleCommandProc proc;
    bool bBuiltIn;
    ConsoleNamedCommandProc namedProc;
};

struct Suggestion
{
    const char* pText;
    ImU32 colour;
};

static CModLoaderIni s_ini;
static char s_iniPath[GAME_MAX_PATH];
static char s_logPath[GAME_MAX_PATH];
static bool s_aOptions[NUM_CONSOLE_OPTIONS];
static bool s_bWindowOptionsChanged;
// the window's place and size at CONSOLE_BASE_FONT_SIZE, they grow with the font as the rest
static int32 s_aRect[4] = {20, 20, 600, 500};

// the lines and the log, Print's from any thread
static std::mutex s_mutex;
static std::deque<Line> s_lines;
static FILE* s_pLog;
static bool s_bNewLines;

static std::vector<Command> s_commands;
static CModLoaderIni::KeyList s_macros;
static ConsoleUnknownCommandProc s_pUnknownCommandProc;

static bool s_bOpen;
static ImFont* s_pTextFont;
static ImFont* s_pTitleFont;
static ImFont* s_pFpsFont;

// the window's frame after it opened: its place and the focus
static bool s_bAppearing;
static bool s_bOptionsOpen;
static bool s_bOptionsAppearing;
static char s_szInput[512];
static std::vector<Suggestion> s_suggestions;
// the autocomplete row with the keyboard, -1 while the input has it
static int s_listIndex = -1;
static bool s_bEnterList;
static bool s_bFocusInput;
static bool s_bCaretToEnd;
// the selected lines, inclusive, -1 without
static int s_selectionAnchor = -1;
static int s_selectionEnd = -1;
// lines measured at this font size, the widest of them
static float s_fMeasuredSize;
static size_t s_numMeasured;
static float s_fMaxWidth;

static ImU32 Argb(uint32 colour)
{
    return IM_COL32((colour >> 16) & 0xff, (colour >> 8) & 0xff, colour & 0xff, colour >> 24);
}

// {RRGGBB} at text, its colour
static bool ParseColourTag(const char* text, const char* end, ImU32& colour)
{
    if (end - text < 8 || text[0] != '{' || text[7] != '}')
        return false;
    uint32 value = 0;
    for (int i = 1; i < 7; i++)
    {
        char c = text[i];
        int digit = c >= '0' && c <= '9' ? c - '0' : (c >= 'a' && c <= 'f' ? c - 'a' + 10 : (c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1));
        if (digit < 0)
            return false;
        value = value << 4 | digit;
    }
    colour = Argb(0xff000000 | value);
    return true;
}

// the options

static void MakePath(char* buffer, size_t size, const char* name)
{
    snprintf(buffer, size, "%s" PATH_SEPARATOR_STRING "%s", InitUserDirectories(), name);
}

static void SaveIni()
{
    char value[16];

    if (!s_iniPath[0])
        return;
    for (int32 i = 0; i < NUM_CONSOLE_OPTIONS; i++)
        s_ini.Set(CONSOLE_SECTION, aOptionInfo[i].pKey, s_aOptions[i] ? "1" : "0");
    for (int32 i = 0; i < 4; i++)
    {
        snprintf(value, sizeof(value), "%d", s_aRect[i]);
        s_ini.Set(CONSOLE_SECTION, aRectKeys[i], value);
    }
    s_ini.Save(s_iniPath);
}

static void OpenLog(const char* mode)
{
    std::lock_guard<std::mutex> lock(s_mutex);
    if (!s_pLog)
        s_pLog = fopen(s_logPath, mode);
}

static void CloseLog()
{
    std::lock_guard<std::mutex> lock(s_mutex);
    if (s_pLog)
    {
        fclose(s_pLog);
        s_pLog = NULL;
    }
}

bool CConsole::GetOption(eConsoleOption option)
{
    return s_aOptions[option];
}

void CConsole::SetOption(eConsoleOption option, bool bValue)
{
    if (s_aOptions[option] == bValue)
        return;
    s_aOptions[option] = bValue;

    switch (option)
    {
        case CONSOLE_LOGGING:
            if (bValue)
                OpenLog("a");
            else
                CloseLog();
            break;
        case CONSOLE_WINDOW_MODE:
        case CONSOLE_WINDOW_TOPMOST:
        case CONSOLE_WINDOW_NO_BORDER:
            s_bWindowOptionsChanged = true;
            break;
        default:
            break;
    }
    SaveIni();
}

bool CConsole::TakeWindowOptionsChanged()
{
    bool bChanged = s_bWindowOptionsChanged;
    s_bWindowOptionsChanged = false;
    return bChanged;
}

// the output

static void AddLine(const char* text, const char* end)
{
    Line line;
    ImU32 colour = Argb(COLOUR_TEXT);
    uint32 runStart = 0;

    line.width = -1.0f;
    line.text.reserve(end - text);
    while (text < end)
    {
        ImU32 tagColour;
        if (ParseColourTag(text, end, tagColour))
        {
            if (line.text.size() > runStart)
                line.runs.push_back({runStart, (uint32)line.text.size(), colour});
            runStart = (uint32)line.text.size();
            colour = tagColour;
            text += 8;
            continue;
        }
        line.text += *text++;
    }
    if (line.text.size() > runStart)
        line.runs.push_back({runStart, (uint32)line.text.size(), colour});

    if (s_pLog)
    {
        SDL_DateTime date;
        SDL_Time now = 0;
        SDL_GetCurrentTime(&now);
        if (!SDL_TimeToDateTime(now, &date, true))
            memset(&date, 0, sizeof(date));
        fprintf(s_pLog, "[%02d:%02d:%02d] %s\n", date.hour, date.minute, date.second, line.text.c_str());
        fflush(s_pLog);
    }

    s_lines.push_back(std::move(line));
    if (s_lines.size() > CONSOLE_MAX_LINES)
    {
        s_lines.pop_front();
        if (s_numMeasured > 0)
            s_numMeasured--;
        if (s_selectionAnchor >= 0)
        {
            s_selectionAnchor = SDL_max(s_selectionAnchor - 1, 0);
            s_selectionEnd = SDL_max(s_selectionEnd - 1, 0);
        }
    }
    s_bNewLines = true;
}

void CConsole::Print(const char* format, ...)
{
    char buffer[4096];
    va_list args;

    va_start(args, format);
    vsnprintf(buffer, sizeof(buffer), format, args);
    va_end(args);

    std::lock_guard<std::mutex> lock(s_mutex);
    const char* text = buffer;
    for (;;)
    {
        const char* newLine = strchr(text, '\n');
        AddLine(text, newLine ? newLine : text + strlen(text));
        if (!newLine)
            break;
        text = newLine + 1;
    }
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
        CConsole::Print("%s", m_line.c_str());
        m_line.clear();
    }
};

// std::cin's: what's typed in the console while something waits on it
class CInputBuffer : public std::streambuf
{
public:
    // the lines go to it, not to the commands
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
        if (SDL_GetCurrentThreadID() == m_mainThread)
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
    SDL_ThreadID m_mainThread = 0;
};

// not statics: an exit past Shutdown still flushes the streams into them
static COutputBuffer* s_pCout;
static COutputBuffer* s_pCerr;
static COutputBuffer* s_pDebugOutput;
static CInputBuffer* s_pCin;
static std::streambuf* s_pOldCin;

static void DebugOutput(const char* text, size_t length)
{
    s_pDebugOutput->sputn(text, (std::streamsize)length);
}

static void HookStreams()
{
    s_pCout = new COutputBuffer;
    s_pCerr = new COutputBuffer;
    s_pCin = new CInputBuffer;
    s_pCin->m_mainThread = SDL_GetCurrentThreadID();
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

static void Clear()
{
    std::lock_guard<std::mutex> lock(s_mutex);
    s_lines.clear();
    s_numMeasured = 0;
    s_fMaxWidth = 0.0f;
    s_selectionAnchor = -1;
    s_selectionEnd = -1;
}

// the commands

static Command* FindCommand(const char* name)
{
    for (Command& command : s_commands)
    {
        if (command.name == name)
            return &command;
    }
    return NULL;
}

static void AddCommand(const char* name, const char* description, ConsoleCommandProc proc, bool bBuiltIn)
{
    if (Command* command = FindCommand(name))
    {
        command->description = description ? description : "";
        command->proc = proc;
        command->bBuiltIn = bBuiltIn;
        command->namedProc = NULL;
        return;
    }
    s_commands.push_back({name, description ? description : "", proc, bBuiltIn, NULL});
}

void CConsole::AddCommand(const char* name, const char* description, ConsoleCommandProc proc)
{
    ::AddCommand(name, description, proc, false);
}

void CConsole::AddNamedCommand(const char* name, const char* description, ConsoleNamedCommandProc proc)
{
    ::AddCommand(name, description, NULL, false);
    FindCommand(name)->namedProc = proc;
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

bool CConsole::HasCommand(const char* name)
{
    return FindCommand(name) != NULL;
}

void CConsole::SetCommandDescription(const char* name, const char* description)
{
    if (Command* command = FindCommand(name))
        command->description = description ? description : "";
}

static void PrintCommand(const Command& command)
{
    CConsole::Print("%s  ---  %s", command.name.c_str(), command.description.empty() ? "[no description]" : command.description.c_str());
}

static void CmdList(const char* params)
{
    std::vector<const Command*> sorted;
    for (const Command& command : s_commands)
        sorted.push_back(&command);
    std::sort(sorted.begin(), sorted.end(), [](const Command* a, const Command* b) { return a->name < b->name; });

    CConsole::Print("* Console commands:");
    for (const Command* command : sorted)
    {
        if (command->bBuiltIn)
            PrintCommand(*command);
    }
    bool bHeader = false;
    for (const Command* command : sorted)
    {
        if (command->bBuiltIn)
            continue;
        if (!bHeader)
        {
            CConsole::Print("\n* Custom console commands:");
            bHeader = true;
        }
        PrintCommand(*command);
    }
}

static void CmdChatCommands(const char* params)
{
    CConsole::Print("* Chat commands:");
    if (!pCmdWindow)
        return;
    std::vector<const char*> sorted;
    for (int i = 0; i < pCmdWindow->m_nCommandCount; i++)
        sorted.push_back(pCmdWindow->m_szCommandName[i]);
    std::sort(sorted.begin(), sorted.end(), [](const char* a, const char* b) { return strcmp(a, b) < 0; });
    for (const char* name : sorted)
        CConsole::Print("/%s", name);
}

static void CmdHelp(const char* params)
{
    if (!*params)
    {
        CmdList(params);
        return;
    }
    if (const Command* command = FindCommand(params))
        PrintCommand(*command);
    else
        CConsole::Print("! Unknown command '%s'", params);
}

// the fps over the last second's frames, steadier than the timer's
static const uint64 CONSOLE_FPS_WINDOW_NS = SDL_NS_PER_SECOND;
static std::deque<uint64> s_frameTimes;
// the counter's number is taken this often, one a frame flickers past reading at high frame rates
static const uint64 CONSOLE_FPS_SHOW_NS = SDL_NS_PER_SECOND / 4;
static int s_nShownFps = -1;
static uint64 s_nFpsShownTime;
static uint64 s_nDebugShownTime;

static void SampleFps()
{
    uint64 now = SDL_GetTicksNS();
    s_frameTimes.push_back(now);
    while (now - s_frameTimes.front() > CONSOLE_FPS_WINDOW_NS)
        s_frameTimes.pop_front();
}

static int GetFps()
{
    if (s_frameTimes.size() < 2)
        return (int)CTimer::game_FPS;
    uint64 elapsed = s_frameTimes.back() - s_frameTimes.front();
    return (int)SDL_roundf((float)(s_frameTimes.size() - 1) * SDL_NS_PER_SECOND / (float)elapsed);
}

// a frame's milliseconds over the same frames
static float GetFrameTime()
{
    if (s_frameTimes.size() < 2)
        return CTimer::game_FPS > 0.0f ? 1000.0f / CTimer::game_FPS : 0.0f;
    uint64 elapsed = s_frameTimes.back() - s_frameTimes.front();
    return (float)elapsed / SDL_NS_PER_MS / (float)(s_frameTimes.size() - 1);
}

static void CmdClear(const char* params)
{
    Clear();
}

static void CmdFps(const char* params)
{
    bool bFps = !CConsole::GetOption(CONSOLE_FPS);
    CConsole::SetOption(CONSOLE_FPS, bFps);
    CConsole::Print(bFps ? "* fps counter enabled" : "* fps counter disabled");
}

static void CmdDebug(const char* params)
{
    bool bDebug = !CConsole::GetOption(CONSOLE_DEBUG);
    CConsole::SetOption(CONSOLE_DEBUG, bDebug);
    CConsole::Print(bDebug ? "* debug enabled" : "* debug disabled");
}

#ifdef USE_AMD_FSR
static void CmdMotionDebug(const char* params)
{
    bool bDebug = !MotionVectorsGetDebug();
    MotionVectorsSetDebug(bDebug);
    CConsole::Print(bDebug ? "* motion vectors shown" : "* motion vectors hidden");
}
#endif

static void CmdGetFps(const char* params)
{
    CConsole::Print("* fps: %d", GetFps());
}

static bool IsWordChar(char c)
{
    return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
}

// [macro]'s names as whole words become their text, the macros in that too
static void ExpandMacros(std::string& text)
{
    for (int depth = 0; depth < CONSOLE_MAX_MACRO_DEPTH; depth++)
    {
        bool bReplaced = false;
        for (const auto& macro : s_macros)
        {
            const std::string& name = macro.first;
            if (name.empty())
                continue;
            size_t pos = 0;
            while ((pos = text.find(name, pos)) != std::string::npos)
            {
                size_t end = pos + name.size();
                if ((pos > 0 && IsWordChar(text[pos - 1])) || (end < text.size() && IsWordChar(text[end])))
                {
                    pos = end;
                    continue;
                }
                text.replace(pos, name.size(), macro.second);
                pos += macro.second.size();
                bReplaced = true;
            }
        }
        if (!bReplaced)
            break;
    }
}

void CConsole::Execute(const char* text)
{
    std::string line = text;
    ExpandMacros(line);

    size_t start = line.find_first_not_of(' ');
    if (start == std::string::npos)
        return;
    size_t end = line.find_last_not_of(' ');
    line = line.substr(start, end - start + 1);

    size_t space = line.find(' ');
    std::string name = line.substr(0, space);
    std::string params = space == std::string::npos ? std::string() : line.substr(line.find_first_not_of(' ', space));

    const Command* command = FindCommand(name.c_str());
    if (!command)
    {
        if (s_pUnknownCommandProc && s_pUnknownCommandProc(line.c_str()))
            return;
        Print("Unknown command '%s'", name.c_str());
        return;
    }
    if (command->namedProc)
        command->namedProc(name.c_str(), params.c_str());
    else
        command->proc(params.c_str());
}

void CConsole::SetUnknownCommandHandler(ConsoleUnknownCommandProc proc)
{
    s_pUnknownCommandProc = proc;
}

// the console

void CConsole::Init()
{
    MakePath(s_iniPath, sizeof(s_iniPath), CONSOLE_FILE);
    MakePath(s_logPath, sizeof(s_logPath), CONSOLE_LOG_FILE);
    s_ini.Load(s_iniPath);

    for (int32 i = 0; i < NUM_CONSOLE_OPTIONS; i++)
    {
        const std::string* value = s_ini.Get(CONSOLE_SECTION, aOptionInfo[i].pKey);
        s_aOptions[i] = value && atoi(value->c_str()) != 0;
    }
    for (int32 i = 0; i < 4; i++)
    {
        const std::string* value = s_ini.Get(CONSOLE_SECTION, aRectKeys[i]);
        if (value && !value->empty())
            s_aRect[i] = atoi(value->c_str());
    }
    s_ini.GetKeys(CONSOLE_MACRO_SECTION, s_macros);

    ::AddCommand("cmdlist", "show all console commands", CmdList, true);
    ::AddCommand("chatcmds", "show all samp chat commands", CmdChatCommands, true);
    ::AddCommand("help", "show help message (use 'help <command>' to get command description)", CmdHelp, true);
    ::AddCommand("clear", "clear console output", CmdClear, true);
    ::AddCommand("fps", "toggle fps indicator", CmdFps, true);
    ::AddCommand("getfps", "print current fps to console output", CmdGetFps, true);
    ::AddCommand("debug", "toggle debug mode", CmdDebug, true);
#ifdef USE_AMD_FSR
    ::AddCommand("mvdebug", "toggle the upscaler's motion vectors over the scene", CmdMotionDebug, true);
#endif
}

void CConsole::Start()
{
    // the log starts over each time
    if (s_aOptions[CONSOLE_LOGGING])
        OpenLog("w");
    if (s_aOptions[CONSOLE_CRASH_HANDLER])
        InstallCrashHandler(s_logPath);
    HookStreams();
}

void CConsole::Shutdown()
{
    UnhookStreams();
    SaveIni();
    CloseLog();
}

// NULL keeps the menu's
static ImFont* AddFont(const char* faceName, int weight)
{
    std::string path;
    int index = 0;
    if (!FontFindFile(faceName, weight, path, index))
        return NULL;
    ImFontConfig config;
    config.FontNo = index;
    return ImGui::GetIO().Fonts->AddFontFromFileTTF(path.c_str(), 0.0f, &config);
}

void CConsole::InitFonts()
{
    s_pTextFont = AddFont("Tahoma", 400);
    s_pTitleFont = AddFont("Consolas", 700);
    s_pFpsFont = AddFont("Lucida Console", 400);
}

bool CConsole::IsOpen()
{
    return s_bOpen;
}

void CConsole::SetOpen(bool bOpen)
{
    if (bOpen == s_bOpen)
        return;
    s_bOpen = bOpen;
    if (bOpen)
    {
        s_bAppearing = true;
        s_bFocusInput = true;
        s_listIndex = -1;
    }
    else
    {
        s_bOptionsOpen = false;
        SaveIni();
    }
}

bool CConsole::IsToggleKey(int scancode)
{
    if (scancode != SDL_SCANCODE_GRAVE)
        return false;
    return !s_aOptions[CONSOLE_ALTERNATE_KEY] || SDL_GetKeyboardState(NULL)[SDL_SCANCODE_2];
}

bool CConsole::HasOverlay()
{
    return s_aOptions[CONSOLE_FPS] || s_aOptions[CONSOLE_DEBUG];
}

// drawing

static void DrawColouredText(ImDrawList* drawList, ImVec2 pos, const char* text)
{
    const char* end = text + strlen(text);
    ImU32 colour = Argb(COLOUR_TEXT);
    while (text < end)
    {
        if (ParseColourTag(text, end, colour))
        {
            text += 8;
            continue;
        }
        const char* next = text;
        ImU32 unused;
        while (next < end && !(*next == '{' && ParseColourTag(next, end, unused)))
            next++;
        drawList->AddText(pos, colour, text, next);
        pos.x += ImGui::CalcTextSize(text, next).x;
        text = next;
    }
}

static bool DrawButton(const char* id, const char* label, ImVec2 pos, ImVec2 size, uint32 colour, uint32 hovered, uint32 active)
{
    ImGui::SetCursorScreenPos(pos);
    ImGui::PushStyleColor(ImGuiCol_Button, Argb(colour));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, Argb(hovered));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, Argb(active));
    ImGui::PushID(id);
    bool bPressed = ImGui::Button(label, size);
    ImGui::PopID();
    ImGui::PopStyleColor(3);
    return bPressed;
}

static std::string SelectedText()
{
    std::string text;
    int first = SDL_min(s_selectionAnchor, s_selectionEnd);
    int last = SDL_max(s_selectionAnchor, s_selectionEnd);
    for (int i = first; i <= last && i < (int)s_lines.size(); i++)
    {
        if (i > first)
            text += '\n';
        text += s_lines[i].text;
    }
    return text;
}

// the lines, selected by the mouse, copied with ctrl+c
static void DrawOutput(ImVec2 pos, ImVec2 size, float k)
{
    ImGuiIO& io = ImGui::GetIO();
    float fontSize = ImGui::GetFontSize();
    float lineHeight = fontSize;

    // the frame, the child inside it
    float frame = SDL_max(1.0f, SDL_roundf(k));
    ImGui::GetWindowDrawList()->AddRectFilled(pos, ImVec2(pos.x + size.x, pos.y + size.y), Argb(COLOUR_FIELD_FRAME));
    pos = ImVec2(pos.x + frame, pos.y + frame);
    size = ImVec2(size.x - 2.0f * frame, size.y - 2.0f * frame);
    ImGui::SetCursorScreenPos(pos);
    ImGui::PushStyleColor(ImGuiCol_ChildBg, Argb(COLOUR_FIELD));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(CONSOLE_TEXT_PADDING * k, CONSOLE_TEXT_PADDING * k));
    // sampfuncs' scrollbars sit off the frame
    ImGui::PushStyleVar(ImGuiStyleVar_ScrollbarPadding, frame);
    ImGui::BeginChild("##output", size, ImGuiChildFlags_AlwaysUseWindowPadding, ImGuiWindowFlags_HorizontalScrollbar);
    ImGui::PopStyleVar(2);

    ImGuiWindow* window = ImGui::GetCurrentWindow();
    ImDrawList* drawList = ImGui::GetWindowDrawList();
    ImVec2 origin = ImGui::GetCursorScreenPos();
    const ImRect& inner = window->InnerRect;
    bool bStick = ImGui::GetScrollY() >= ImGui::GetScrollMaxY() - 1.0f;

    std::lock_guard<std::mutex> lock(s_mutex);
    int numLines = (int)s_lines.size();

    if (fontSize != s_fMeasuredSize)
    {
        s_fMeasuredSize = fontSize;
        s_numMeasured = 0;
        s_fMaxWidth = 0.0f;
    }
    for (; s_numMeasured < s_lines.size(); s_numMeasured++)
    {
        Line& line = s_lines[s_numMeasured];
        line.width = ImGui::CalcTextSize(line.text.c_str(), line.text.c_str() + line.text.size()).x;
        s_fMaxWidth = SDL_max(s_fMaxWidth, line.width);
    }

    // the mouse selects lines, shift+click to the anchor
    ImGuiID id = window->GetID("##lines");
    ImGui::ItemAdd(inner, id);
    bool bHovered, bHeld;
    bool bPressed = ImGui::ButtonBehavior(inner, id, &bHovered, &bHeld, ImGuiButtonFlags_PressedOnClick);
    int mouseLine = numLines ? SDL_clamp((int)SDL_floorf((io.MousePos.y - origin.y) / lineHeight), 0, numLines - 1) : -1;
    if (bPressed && mouseLine >= 0)
    {
        if (!io.KeyShift || s_selectionAnchor < 0)
            s_selectionAnchor = mouseLine;
        s_selectionEnd = mouseLine;
    }
    else if (bHeld && mouseLine >= 0 && s_selectionAnchor >= 0)
    {
        s_selectionEnd = mouseLine;
        // dragged past an edge it scrolls
        if (io.MousePos.y < inner.Min.y)
            ImGui::SetScrollY(ImGui::GetScrollY() - lineHeight);
        else if (io.MousePos.y > inner.Max.y)
            ImGui::SetScrollY(ImGui::GetScrollY() + lineHeight);
    }

    bool bFocused = ImGui::IsWindowFocused();
    if (bFocused && io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_A, false) && numLines)
    {
        s_selectionAnchor = 0;
        s_selectionEnd = numLines - 1;
    }
    if (bFocused && io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_C, false) && s_selectionAnchor >= 0)
        ImGui::SetClipboardText(SelectedText().c_str());

    int first = SDL_max(0, (int)((inner.Min.y - origin.y) / lineHeight));
    int last = SDL_min(numLines, (int)((inner.Max.y - origin.y) / lineHeight) + 1);
    int selectionFirst = SDL_min(s_selectionAnchor, s_selectionEnd);
    int selectionLast = SDL_max(s_selectionAnchor, s_selectionEnd);
    float textOffset = SDL_roundf((lineHeight - fontSize) * 0.5f);
    for (int i = first; i < last; i++)
    {
        const Line& line = s_lines[i];
        ImVec2 linePos(origin.x, origin.y + i * lineHeight);
        bool bSelected = s_selectionAnchor >= 0 && i >= selectionFirst && i <= selectionLast;
        if (bSelected)
            drawList->AddRectFilled(ImVec2(inner.Min.x, linePos.y), ImVec2(inner.Max.x, linePos.y + lineHeight), Argb(COLOUR_SELECTION));
        float x = linePos.x;
        for (const ColourRun& run : line.runs)
        {
            const char* begin = line.text.c_str() + run.start;
            const char* end = line.text.c_str() + run.end;
            drawList->AddText(ImVec2(x, linePos.y + textOffset), bSelected ? Argb(COLOUR_SELECTED_TEXT) : run.colour, begin, end);
            x += ImGui::CalcTextSize(begin, end).x;
        }
    }
    ImGui::SetCursorScreenPos(origin);
    ImGui::Dummy(ImVec2(s_fMaxWidth, numLines * lineHeight));

    // new lines keep it at the bottom if it was there
    bool bNewLines = s_bNewLines;
    s_bNewLines = false;
    // page up and down from the input too
    bool bFieldKeys = ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows);
    float page = inner.GetHeight() - lineHeight;
    if (bFieldKeys && ImGui::IsKeyPressed(ImGuiKey_PageUp))
        ImGui::SetScrollY(ImGui::GetScrollY() - page);
    if (bFieldKeys && ImGui::IsKeyPressed(ImGuiKey_PageDown))
        ImGui::SetScrollY(ImGui::GetScrollY() + page);
    bool bHome = ImGui::IsKeyPressed(ImGuiKey_Home) && (bFocused || io.KeyCtrl);
    bool bEnd = ImGui::IsKeyPressed(ImGuiKey_End) && (bFocused || io.KeyCtrl);
    if (bFocused && ImGui::IsKeyPressed(ImGuiKey_UpArrow))
        ImGui::SetScrollY(ImGui::GetScrollY() - lineHeight);
    if (bFocused && ImGui::IsKeyPressed(ImGuiKey_DownArrow))
        ImGui::SetScrollY(ImGui::GetScrollY() + lineHeight);
    if (bFocused && ImGui::IsKeyPressed(ImGuiKey_LeftArrow))
        ImGui::SetScrollX(ImGui::GetScrollX() - fontSize);
    if (bFocused && ImGui::IsKeyPressed(ImGuiKey_RightArrow))
        ImGui::SetScrollX(ImGui::GetScrollX() + fontSize);
    if (bHome)
        ImGui::SetScrollY(0.0f);
    if (bEnd || s_bAppearing || (bNewLines && bStick))
        ImGui::SetScrollHereY(1.0f);

    ImGui::EndChild();
    ImGui::PopStyleColor();
}

static void FindSuggestions()
{
    s_suggestions.clear();
    size_t length = strlen(s_szInput);
    if (!length)
        return;

    for (const Command& command : s_commands)
    {
        if (strncmp(command.name.c_str(), s_szInput, length) == 0)
            s_suggestions.push_back({command.name.c_str(), Argb(command.bBuiltIn ? COLOUR_COMMAND : COLOUR_OWNED_COMMAND)});
    }
    for (const auto& macro : s_macros)
    {
        if (strncmp(macro.first.c_str(), s_szInput, length) == 0)
            s_suggestions.push_back({macro.first.c_str(), Argb(COLOUR_MACRO)});
    }
    std::sort(s_suggestions.begin(), s_suggestions.end(), [](const Suggestion& a, const Suggestion& b) { return strcmp(a.pText, b.pText) < 0; });
    // nothing more to complete
    if (s_suggestions.size() == 1 && strcmp(s_suggestions[0].pText, s_szInput) == 0)
        s_suggestions.clear();
}

// a suggestion into the input, the keyboard back to it
static void AcceptSuggestion(int index, bool bSpace)
{
    snprintf(s_szInput, sizeof(s_szInput), "%s%s", s_suggestions[index].pText, bSpace ? " " : "");
    s_listIndex = -1;
    s_bFocusInput = true;
    s_bCaretToEnd = true;
}

static void ReturnToInput()
{
    s_listIndex = -1;
    s_bFocusInput = true;
    s_bCaretToEnd = true;
}

static void ReplaceInput(ImGuiInputTextCallbackData* data, const char* text)
{
    data->DeleteChars(0, data->BufTextLen);
    data->InsertChars(0, text);
}

static int InputCallback(ImGuiInputTextCallbackData* data)
{
    switch (data->EventFlag)
    {
        // tab takes the first suggestion
        case ImGuiInputTextFlags_CallbackCompletion:
            if (!s_suggestions.empty())
                ReplaceInput(data, s_suggestions[0].pText);
            break;
        // down goes into the list
        case ImGuiInputTextFlags_CallbackHistory:
            if (data->EventKey == ImGuiKey_DownArrow && !s_suggestions.empty())
                s_bEnterList = true;
            break;
        case ImGuiInputTextFlags_CallbackAlways:
            if (s_bCaretToEnd)
            {
                data->CursorPos = data->SelectionStart = data->SelectionEnd = data->BufTextLen;
                s_bCaretToEnd = false;
            }
            // right at the end takes the first suggestion
            else if (ImGui::IsKeyPressed(ImGuiKey_RightArrow) && data->CursorPos == data->BufTextLen && !data->HasSelection() && !s_suggestions.empty())
                ReplaceInput(data, s_suggestions[0].pText);
            break;
        default:
            break;
    }
    return 0;
}

// the list has the keyboard: the input's widget is inactive, its keys come here
static void ProcessListKeys(ImGuiID id)
{
    if (s_suggestions.empty())
    {
        ReturnToInput();
        return;
    }
    s_listIndex = SDL_min(s_listIndex, (int)s_suggestions.size() - 1);

    static const ImGuiKey keys[] = {ImGuiKey_UpArrow, ImGuiKey_DownArrow,   ImGuiKey_LeftArrow, ImGuiKey_RightArrow,
                                    ImGuiKey_Enter,   ImGuiKey_KeypadEnter, ImGuiKey_Tab,       ImGuiKey_Backspace};
    for (ImGuiKey key : keys)
        ImGui::SetKeyOwner(key, id);

    ImGuiIO& io = ImGui::GetIO();
    if (ImGui::IsKeyPressed(ImGuiKey_DownArrow, ImGuiInputFlags_Repeat, id))
        s_listIndex = SDL_min(s_listIndex + 1, (int)s_suggestions.size() - 1);
    else if (ImGui::IsKeyPressed(ImGuiKey_UpArrow, ImGuiInputFlags_Repeat, id))
    {
        if (--s_listIndex < 0)
            ReturnToInput();
    }
    else if (ImGui::IsKeyPressed(ImGuiKey_Enter, 0, id) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter, 0, id) || ImGui::IsKeyPressed(ImGuiKey_Tab, 0, id) ||
             ImGui::IsKeyPressed(ImGuiKey_RightArrow, 0, id))
        AcceptSuggestion(s_listIndex, true);
    else if (ImGui::IsKeyPressed(ImGuiKey_LeftArrow, 0, id) || ImGui::IsKeyPressed(ImGuiKey_Backspace, 0, id))
        ReturnToInput();
    else if (!io.InputQueueCharacters.empty())
    {
        // typing goes on in the input
        size_t length = strlen(s_szInput);
        for (ImWchar c : io.InputQueueCharacters)
        {
            char utf8[5];
            int size = ImTextCharToUtf8(utf8, c);
            if (length + size >= sizeof(s_szInput))
                break;
            memcpy(s_szInput + length, utf8, size);
            length += size;
        }
        s_szInput[length] = '\0';
        io.InputQueueCharacters.resize(0);
        ReturnToInput();
    }
}

static void DrawSuggestions(ImVec2 pos, float k)
{
    if (s_suggestions.empty())
        return;

    float rowHeight = SDL_roundf(ImGui::GetFontSize() + 4.0f * k);
    int numRows = SDL_min((int)s_suggestions.size(), CONSOLE_MAX_SUGGESTIONS);
    ImGui::SetNextWindowPos(pos);
    ImGui::SetNextWindowSize(ImVec2(SDL_roundf(CONSOLE_LIST_WIDTH * k), numRows * rowHeight));
    ImGui::PushStyleColor(ImGuiCol_WindowBg, Argb(COLOUR_LIST));
    ImGui::PushStyleColor(ImGuiCol_Border, Argb(COLOUR_FIELD_FRAME));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    // a row's list is a row high
    ImGui::PushStyleVar(ImGuiStyleVar_WindowMinSize, ImVec2(1.0f, 1.0f));
    ImGuiWindowFlags flags =
        ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav;
    if (ImGui::Begin("##console_suggestions", NULL, flags))
    {
        // the selected row stays in view
        int firstRow = 0;
        if (s_listIndex >= CONSOLE_MAX_SUGGESTIONS)
            firstRow = s_listIndex - CONSOLE_MAX_SUGGESTIONS + 1;
        ImDrawList* drawList = ImGui::GetWindowDrawList();
        ImVec2 origin = ImGui::GetCursorScreenPos();
        float width = ImGui::GetContentRegionAvail().x;
        for (int row = 0; row < numRows; row++)
        {
            int i = firstRow + row;
            ImVec2 rowPos(origin.x, origin.y + row * rowHeight);
            ImGui::SetCursorScreenPos(rowPos);
            ImGui::PushID(i);
            if (ImGui::InvisibleButton("##row", ImVec2(width, rowHeight)))
                AcceptSuggestion(i, true);
            ImGui::PopID();
            uint32 rowColour = i == s_listIndex ? COLOUR_LIST_SELECTED : (ImGui::IsItemHovered() ? COLOUR_LIST_HOVERED : COLOUR_LIST_ROW);
            drawList->AddRectFilled(rowPos, ImVec2(rowPos.x + width, rowPos.y + rowHeight), Argb(rowColour));
            drawList->AddText(ImVec2(rowPos.x + CONSOLE_TEXT_PADDING * k, rowPos.y + SDL_roundf((rowHeight - ImGui::GetFontSize()) * 0.5f)), s_suggestions[i].colour,
                              s_suggestions[i].pText);
        }
    }
    ImGui::End();
    ImGui::PopStyleVar(3);
    ImGui::PopStyleColor(2);
}

// sampfuncs' OptionsDialog: a window of its own over the console, a checkbox a row
static void DrawOptions(ImVec2 consolePos, ImVec2 consoleSize, float k)
{
    float titleHeight = SDL_roundf(OPTIONS_TITLE_HEIGHT * k);
    float padding = SDL_roundf(OPTIONS_PADDING * k);
    float rowHeight = SDL_roundf(OPTIONS_ROW_HEIGHT * k);
    float rowGap = SDL_roundf(OPTIONS_ROW_GAP * k);
    float boxSize = SDL_roundf(OPTIONS_BOX * k);
    float inset = SDL_roundf(OPTIONS_BOX_INSET * k);
    float fontSize = ImGui::GetFontSize();
    ImVec2 size(SDL_roundf(OPTIONS_WIDTH * k), titleHeight + padding + NUM_CONSOLE_OPTIONS * (rowHeight + rowGap) + SDL_roundf(3.0f * k) + fontSize + padding);

    if (s_bOptionsAppearing)
    {
        ImGui::SetNextWindowPos(ImVec2(SDL_roundf(consolePos.x + (consoleSize.x - size.x) * 0.5f), SDL_roundf(consolePos.y + (consoleSize.y - size.y) * 0.5f)));
        ImGui::SetNextWindowFocus();
        s_bOptionsAppearing = false;
    }
    ImGui::SetNextWindowSize(size);
    ImGui::PushStyleColor(ImGuiCol_WindowBg, Argb(COLOUR_WINDOW));
    ImGui::PushStyleColor(ImGuiCol_Border, Argb(COLOUR_OPTIONS_BORDER));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
    ImGuiWindowFlags flags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoScrollbar |
                             ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoSavedSettings;
    if (ImGui::Begin("##console_options", NULL, flags))
    {
        // over the console it was opened from
        ImGui::BringWindowToDisplayFront(ImGui::GetCurrentWindow());
        ImVec2 pos = ImGui::GetWindowPos();
        ImDrawList* drawList = ImGui::GetWindowDrawList();

        drawList->AddText(ImVec2(pos.x + padding, pos.y + SDL_roundf((titleHeight - fontSize) * 0.5f)), Argb(COLOUR_TEXT), "Options");
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(0.0f, 0.0f));
        ImVec2 buttonSize(SDL_roundf(CONSOLE_BUTTON_WIDTH * k), SDL_roundf(CONSOLE_BUTTON_HEIGHT * k));
        float buttonMargin = SDL_roundf(3.0f * k);
        if (DrawButton("close", "x", ImVec2(pos.x + size.x - buttonSize.x - buttonMargin, pos.y + buttonMargin), buttonSize, COLOUR_OPTIONS_CLOSE, COLOUR_CLOSE_HOVERED,
                       COLOUR_CLOSE_ACTIVE))
            s_bOptionsOpen = false;
        ImGui::PopStyleVar();

        float y = pos.y + titleHeight + padding;
        for (int32 i = 0; i < NUM_CONSOLE_OPTIONS; i++)
        {
            char label[128];
            snprintf(label, sizeof(label), "%s%s", aOptionInfo[i].pLabel, aOptionInfo[i].bRestart ? " *" : "");
            ImVec2 boxPos(pos.x + padding, SDL_roundf(y + (rowHeight - boxSize) * 0.5f));
            ImVec2 textPos(boxPos.x + boxSize + SDL_roundf(6.0f * k), SDL_roundf(y + (rowHeight - fontSize) * 0.5f));

            ImGui::SetCursorScreenPos(ImVec2(boxPos.x, y));
            ImGui::PushID(i);
            if (ImGui::InvisibleButton("##option", ImVec2(textPos.x - boxPos.x + ImGui::CalcTextSize(label).x, rowHeight)))
                CConsole::SetOption((eConsoleOption)i, !s_aOptions[i]);
            ImGui::PopID();

            drawList->AddRectFilled(boxPos, ImVec2(boxPos.x + boxSize, boxPos.y + boxSize), Argb(COLOUR_CHECKBOX));
            drawList->AddRect(boxPos, ImVec2(boxPos.x + boxSize, boxPos.y + boxSize), Argb(COLOUR_CHECKBOX_FRAME));
            if (s_aOptions[i])
                drawList->AddRectFilled(ImVec2(boxPos.x + inset, boxPos.y + inset), ImVec2(boxPos.x + boxSize - inset, boxPos.y + boxSize - inset), Argb(COLOUR_CHECKBOX_CHECKED));
            drawList->AddText(textPos, Argb(ImGui::IsItemHovered() ? COLOUR_TEXT : COLOUR_COMMAND), label);
            y += rowHeight + rowGap;
        }
        y += SDL_roundf(3.0f * k);
        drawList->AddText(ImVec2(pos.x + padding, y), Argb(COLOUR_COMMAND), "* - requires a restart to take effect");
    }
    ImGui::End();
    ImGui::PopStyleVar();
    ImGui::PopStyleColor(2);
}

// sampfuncs' font has its glyphs outlined, and a shadow of them
static void DrawOutlinedText(ImVec2 pos, uint32 colour, const char* text, float k)
{
    ImDrawList* drawList = ImGui::GetForegroundDrawList();
    float offset = SDL_max(1.0f, SDL_roundf(k));
    ImU32 black = Argb(colour & 0xff000000);
    // the shadow first, a step down and right, then the outline
    for (int pass = 1; pass >= 0; pass--)
    {
        ImVec2 at(pos.x + pass * offset, pos.y + pass * offset);
        for (int y = -1; y <= 1; y++)
            for (int x = -1; x <= 1; x++)
                if (x || y || pass == 1)
                    drawList->AddText(ImVec2(at.x + x * offset, at.y + y * offset), black, text);
    }
    drawList->AddText(pos, Argb(colour), text);
}

static void DrawFps(float k)
{
    char text[16];
    snprintf(text, sizeof(text), "%d", s_nShownFps);
    ImVec2 size = ImGui::CalcTextSize(text);
    DrawOutlinedText(ImVec2(SDL_roundf(ImGui::GetIO().DisplaySize.x - size.x - 4.0f * k), SDL_roundf(2.0f * k)), COLOUR_FPS, text, k);
}

static int Percent(int32 part, int32 total)
{
    return total ? (int)((int64)part * 100 / total) : 0;
}

// the frame's times, in ms
struct DebugTimes
{
    float update, scene, ui, net, present, wait, gpu;
};

// the streaming counters and the frame's times over the last second
struct DebugRates
{
    uint64 time;
    CStreaming::DebugStats last;
    uint32 rwObjectsAdded;
    uint64 bytesLoaded;
    DebugTimes sum;
    int numFrames;
    DebugTimes times;
};
static DebugRates s_debugRates;

static void UpdateDebugRates()
{
    const float NS_PER_MS = 1000000.0f;
    const FrameTimings& timings = GetFrameTimings();
    DebugTimes& sum = s_debugRates.sum;
    sum.update += timings.update / NS_PER_MS;
    sum.scene += timings.scene / NS_PER_MS;
    sum.ui += timings.ui / NS_PER_MS;
    sum.net += timings.net / NS_PER_MS;
    sum.present += timings.present / NS_PER_MS;
#ifdef RW_VULKAN
    rw::vk::FrameStats frameStats;
    rw::vk::getFrameStats(&frameStats);
    sum.wait += frameStats.waitTime;
    sum.gpu += frameStats.gpuTime;
#elif !defined(RW_METAL)
    sum.gpu += (std::max)(rw::gl3::getGpuTime(), 0.0f);
#endif
    s_debugRates.numFrames++;

    const CStreaming::DebugStats& stats = CStreaming::GetDebugStats();
    uint64 now = SDL_GetTicksNS();
    if (now - s_debugRates.time < SDL_NS_PER_SECOND)
        return;
    const float n = (float)s_debugRates.numFrames;
    s_debugRates.times = {sum.update / n, sum.scene / n, sum.ui / n, sum.net / n, sum.present / n, sum.wait / n, sum.gpu / n};
    sum = {};
    s_debugRates.numFrames = 0;
    s_debugRates.rwObjectsAdded = stats.numRwObjectsAdded - s_debugRates.last.numRwObjectsAdded;
    s_debugRates.bytesLoaded = stats.numBytesLoaded - s_debugRates.last.numBytesLoaded;
    s_debugRates.last = stats;
    s_debugRates.time = now;
}

// m/s in a speed of units per frame at 50 frames a second
static const float MS_PER_SPEED_UNIT = 50.0f;
// how far the aim line looks
static const float DEBUG_AIM_RANGE = 300.0f;

// up to two decimals, without the trailing zeros
static const char* FormatFloat(char* text, size_t size, float value)
{
    snprintf(text, size, "%.2f", value);
    char* pEnd = text + strlen(text);
    while (pEnd[-1] == '0')
        *--pEnd = 0;
    if (pEnd[-1] == '.')
        pEnd[-1] = 0;
    return text;
}

// the entity at the middle of the screen and how far it is
static CEntity* GetAimEntity(const CVector& camPos, const CVector& camFront, CEntity* pIgnore, float* pDistance)
{
    CColPoint colPoint;
    CEntity* pEntity = NULL;
    CEntity* pOldIgnore = CWorld::pIgnoreEntity;
    CWorld::pIgnoreEntity = pIgnore;
    bool bHit = CWorld::ProcessLineOfSight(camPos, camPos + camFront * DEBUG_AIM_RANGE, colPoint, pEntity, true, true, true, true, true, false, false, false);
    CWorld::pIgnoreEntity = pOldIgnore;
    if (!bHit || !pEntity)
        return NULL;
    *pDistance = (colPoint.GetPosition() - camPos).Magnitude();
    return pEntity;
}

// the script handle of a ped, vehicle or object, -1 for the rest
static int32 GetEntityHandle(CEntity* pEntity)
{
    if (pEntity->GetIsTypePed())
        return CPools::GetPedPool().GetIndex((CPed*)pEntity);
    if (pEntity->GetIsTypeVehicle())
        return CPools::GetVehiclePool().GetIndex((CVehicle*)pEntity);
    if (pEntity->GetIsTypeObject())
        return CPools::GetObjectPool().GetIndex((CObject*)pEntity);
    return -1;
}

static const char* GetPlayerState(CPlayerPed* pPlayer, CVehicle* pVehicle)
{
    if (!pPlayer->IsAlive())
        return "dead";
    if (pVehicle)
        return pVehicle->pDriver == pPlayer ? "incar" : "passenger";
    if (pPlayer->GetPedIntelligence()->GetTaskJetPack())
        return "jetpack";
    if (pPlayer->GetPedIntelligence()->GetTaskSwim())
        return "swimming";
    return pPlayer->GetIsStanding() ? "onfoot" : "inair";
}

// where sampfuncs' debug mode put its lines
static void DrawDebug(float k)
{
    const int MB = 1024 * 1024;
    char lines[24][192];
    int numLines = 0;
    char a[16], b[16];

    snprintf(lines[numLines++], sizeof(lines[0]), "fps: %d, %s ms", GetFps(), FormatFloat(a, sizeof(a), GetFrameTime()));
    const DebugTimes& times = s_debugRates.times;
    // the waits for the gpu aren't the cpu's work
    float cpu = times.update + times.scene + times.ui + times.net + times.present - times.wait;
#ifdef RW_VULKAN
    snprintf(lines[numLines++], sizeof(lines[0]), "cpu: %s ms, gpu: %s ms", FormatFloat(a, sizeof(a), cpu), FormatFloat(b, sizeof(b), times.gpu));
#elif defined(RW_METAL)
    snprintf(lines[numLines++], sizeof(lines[0]), "cpu: %s ms", FormatFloat(a, sizeof(a), cpu));
#else
    // no timer queries on gles and below gl 3.3
    if (rw::gl3::getGpuTime() >= 0.0f)
        snprintf(lines[numLines++], sizeof(lines[0]), "cpu: %s ms, gpu: %s ms", FormatFloat(a, sizeof(a), cpu), FormatFloat(b, sizeof(b), times.gpu));
    else
        snprintf(lines[numLines++], sizeof(lines[0]), "cpu: %s ms", FormatFloat(a, sizeof(a), cpu));
#endif
    int ram = (int)(GetProcessMemoryUsage() / MB);
#ifdef RW_VULKAN
    rw::uint64 vramUsed, vramBudget;
    rw::vk::getVideoMemory(&vramUsed, &vramBudget);
    snprintf(lines[numLines++], sizeof(lines[0]), "ram: %d/%d mb, vram: %d/%d mb", ram, SDL_GetSystemRAM(), (int)(vramUsed / MB), (int)(vramBudget / MB));
    rw::vk::FrameStats frameStats;
    rw::vk::getFrameStats(&frameStats);
    snprintf(lines[numLines++], sizeof(lines[0]), "draws: %u, pipeline: %u", frameStats.numDraws, frameStats.numPipelineBinds);
#elif defined(RW_METAL)
    snprintf(lines[numLines++], sizeof(lines[0]), "ram: %d/%d mb", ram, SDL_GetSystemRAM());
#else
    rw::uint64 vramTotal, vramAvailable;
    if (!rw::gl3::getVideoMemory(&vramTotal, &vramAvailable))
        snprintf(lines[numLines++], sizeof(lines[0]), "ram: %d/%d mb, vram: unknown mb", ram, SDL_GetSystemRAM());
    else if (vramTotal == 0)
        snprintf(lines[numLines++], sizeof(lines[0]), "ram: %d/%d mb, vram: %d mb free", ram, SDL_GetSystemRAM(), (int)(vramAvailable / MB));
    else
        snprintf(lines[numLines++], sizeof(lines[0]), "ram: %d/%d mb, vram: %d/%d mb", ram, SDL_GetSystemRAM(), (int)((vramTotal - vramAvailable) / MB), (int)(vramTotal / MB));
#endif

    snprintf(lines[numLines++], sizeof(lines[0]), "streaming: %d/%d mb, %s mb/s", CStreaming::GetMemoryUsed() / MB, (int)(CStreaming::ms_memoryAvailable / MB),
             FormatFloat(a, sizeof(a), (float)s_debugRates.bytesLoaded / MB));
    snprintf(lines[numLines++], sizeof(lines[0]), "rw objects: %d/%d, %u/s", CStreaming::GetDebugStats().numRwObjects, MAX_RW_OBJECT_INSTANCES, s_debugRates.rwObjectsAdded);

    // the console draws before the pools exist
    if (CPools::ms_pPedPool)
    {
        int32 numColSlots, numColsLoaded;
        CColStore::GetNumLoaded(&numColSlots, &numColsLoaded);
        snprintf(lines[numLines++], sizeof(lines[0]), "txds: %d/%d, cols: %d/%d", CTxdStore::GetNumLoaded(), TXDSTORE_SIZE, numColsLoaded, NUM_COL_SLOTS);
        snprintf(lines[numLines++], sizeof(lines[0]), "peds: %d/%d, vehicles: %d/%d", CPools::GetPedPool().GetNoOfUsedSpaces(), CPools::GetPedPool().GetSize(),
                 CPools::GetVehiclePool().GetNoOfUsedSpaces(), CPools::GetVehiclePool().GetSize());
        snprintf(lines[numLines++], sizeof(lines[0]), "builds: %d/%d, objs: %d/%d, dummies: %d/%d", CPools::GetBuildingPool().GetNoOfUsedSpaces(),
                 CPools::GetBuildingPool().GetSize(), CPools::GetObjectPool().GetNoOfUsedSpaces(), CPools::GetObjectPool().GetSize(), CPools::GetDummyPool().GetNoOfUsedSpaces(),
                 CPools::GetDummyPool().GetSize());
    }

    const CRenderer::CullStats& cull = CRenderer::GetCullStats();
    int32 numCulled = cull.numFrustum + cull.numOccluded + cull.numBehindDepth;
    snprintf(lines[numLines++], sizeof(lines[0]), "culling: %d of %d tested (%d%%), frustum %d (%d%%), occlusion %d (%d%%), hi-z %d (%d%%), gpu %d", numCulled, cull.numTested,
             Percent(numCulled, cull.numTested), cull.numFrustum, Percent(cull.numFrustum, cull.numTested), cull.numOccluded, Percent(cull.numOccluded, cull.numTested),
             cull.numBehindDepth, Percent(cull.numBehindDepth, cull.numTested), cull.numGpu);
    int32 depthAge = COcclusion::GetDepthAge();
    if (depthAge == -2)
        snprintf(lines[numLines++], sizeof(lines[0]), "hi-z: no depth");
    else if (depthAge >= 0)
        snprintf(lines[numLines++], sizeof(lines[0]), "hi-z: depth %d ms old", depthAge);

    CVector camPos = TheCamera.GetPosition();
    CVector camFront = TheCamera.GetForward();
    CEntity* pIgnore = NULL;
    if (CPlayerPed* pPlayer = FindPlayerPed())
    {
        const CVector& playerPos = pPlayer->GetPosition();
        CVehicle* pVehicle = FindPlayerVehicle();
        pIgnore = pVehicle ? (CEntity*)pVehicle : pPlayer;
        CVector speed = pVehicle ? pVehicle->GetMoveSpeed() : pPlayer->GetMoveSpeed();
        snprintf(lines[numLines++], sizeof(lines[0]), "player: %.2f %.2f %.2f, rotating %.1f, %s m/s", playerPos.x, playerPos.y, playerPos.z, RADTODEG(pPlayer->GetHeading()),
                 FormatFloat(a, sizeof(a), speed.Magnitude() * MS_PER_SPEED_UNIT));
        snprintf(lines[numLines++], sizeof(lines[0]), "interior: %d, state: %s", pPlayer->GetAreaCode(), GetPlayerState(pPlayer, pVehicle));
    }
    float aimDistance = 0.0f;
    CEntity* pAim = GetAimEntity(camPos, camFront, pIgnore, &aimDistance);
    if (pAim)
    {
        snprintf(lines[numLines++], sizeof(lines[0]), "camera: %.2f, %.2f, %.2f, distance %s", camPos.x, camPos.y, camPos.z, FormatFloat(a, sizeof(a), aimDistance));
        static const char* const aEntityTypes[] = {"nothing", "building", "vehicle", "ped", "object", "dummy", "not in pools"};
        static const char* const aModelTypes[] = {"none", "atomic", "mlo", "timed", "weapon", "clump", "vehicle", "ped", "lod", "extra comps"};
        CBaseModelInfo* pModelInfo = CModelInfo::GetModelInfo(pAim->GetModelIndex());
        const char* pName = pModelInfo ? pModelInfo->GetModelName() : NULL;
        int32 entityType = pAim->GetType();
        int32 modelType = pModelInfo ? pModelInfo->GetModelType() : MI_TYPE_NONE;
        char handle[16] = "-";
        if (GetEntityHandle(pAim) != -1)
            snprintf(handle, sizeof(handle), "%d", GetEntityHandle(pAim));
        snprintf(lines[numLines++], sizeof(lines[0]), "obj: %s (%d), %s, handle: %s, type: %s", pName && *pName ? pName : "-", pAim->GetModelIndex(),
                 entityType < (int32)SDL_arraysize(aEntityTypes) ? aEntityTypes[entityType] : "?", handle,
                 modelType < (int32)SDL_arraysize(aModelTypes) ? aModelTypes[modelType] : "?");
    }
    else
    {
        snprintf(lines[numLines++], sizeof(lines[0]), "camera: %.2f, %.2f, %.2f, distance -", camPos.x, camPos.y, camPos.z);
        snprintf(lines[numLines++], sizeof(lines[0]), "obj: -");
    }

    // the zones load with the map
    if (CPools::ms_pPedPool)
    {
        static const char* const aZoneTypes[] = {"navigation", "local navigation", "information", "map"};
        static const char* const aLevels[] = {"countryside", "los santos", "san fierro", "las venturas"};
        CZone* pZone = CTheZones::FindSmallestZoneForPosition(&camPos, false);
        if (pZone)
            snprintf(lines[numLines++], sizeof(lines[0]), "zone: %s, %s, %s", GxtCharToAscii((char*)pZone->GetTranslatedName(), 0),
                     pZone->ZoneType < SDL_arraysize(aZoneTypes) ? aZoneTypes[pZone->ZoneType] : "?", pZone->Level < SDL_arraysize(aLevels) ? aLevels[pZone->Level] : "?");
        else
            snprintf(lines[numLines++], sizeof(lines[0]), "zone: -");
        int32 numSounds, numPlaying, numChannels;
        AESoundManager.GetDebugStats(&numSounds, &numPlaying, &numChannels);
        snprintf(lines[numLines++], sizeof(lines[0]), "audio: sounds %d/%d, playing %d on %d channels", numSounds, MAX_VIRTUAL_SOUNDS, numPlaying, numChannels);
        const tAEReverb& reverb = CAEAudioEnvironment::ms_Reverb;
        if (CWeather::UnderWaterness >= 0.5f)
            snprintf(lines[numLines++], sizeof(lines[0]), "reverb: underwater");
        else if (reverb.fGain < 0.001f)
            snprintf(lines[numLines++], sizeof(lines[0]), "reverb: none");
        else
            snprintf(lines[numLines++], sizeof(lines[0]), "reverb: %.0f db, %.2f s, echo: %.0f db, %.0f ms", 20.0f * log10f(reverb.fGain), reverb.fDecayTime,
                     20.0f * log10f(SDL_max(reverb.fEchoGain, 0.001f)), reverb.fEchoDelay * 1000.0f);
    }

    // minecraft's f3 crosshair at half its length: the world's axes from the screen's centre in the camera's orientation,
    // 5 of its gui pixels long at its automatic gui scale, 4 pixels wide black lines under 2 pixels wide coloured ones. its x, y and z
    // are east, up and south, those directions keep its colours here
    ImDrawList* drawList = ImGui::GetForegroundDrawList();
    const ImVec2& displaySize = ImGui::GetIO().DisplaySize;
    ImVec2 centre(SDL_roundf(displaySize.x * 0.5f), SDL_roundf(displaySize.y * 0.5f));
    float guiScale = SDL_max(SDL_min(SDL_floorf(displaySize.x / 320.0f), SDL_floorf(displaySize.y / 240.0f)), 1.0f);
    CVector camUp = TheCamera.GetUp();
    CVector camRight = CrossProduct(camFront, camUp);
    struct
    {
        CVector dir;
        uint32 colour;
        float depth;
    } axes[] = {{CVector(1.0f, 0.0f, 0.0f), 0xffff0000}, {CVector(0.0f, 0.0f, 1.0f), 0xff00ff00}, {CVector(0.0f, -1.0f, 0.0f), 0xff7f7fff}};
    for (auto& axis : axes)
        axis.depth = DotProduct(axis.dir, camFront);
    // the farthest first, the nearer ones cover it
    std::sort(std::begin(axes), std::end(axes), [](const auto& a, const auto& b) { return a.depth > b.depth; });
    for (const auto& axis : axes)
    {
        ImVec2 end(centre.x + DotProduct(axis.dir, camRight) * 5.0f * guiScale, centre.y - DotProduct(axis.dir, camUp) * 5.0f * guiScale);
        drawList->AddLine(centre, end, Argb(0xff000000), 4.0f);
        drawList->AddLine(centre, end, Argb(axis.colour), 2.0f);
    }

    // under where the chat's input box opens (CChatWindow::Render's bottom, CCmdWindow::ResetLayout's height), and
    // the f5 stats then: a title and up to 27 lines in its font from 10 down
    float top = 0.0f;
    DXUTFontNode* pInputFont = pCmdWindow && pCmdWindow->m_pGameUi ? pCmdWindow->m_pGameUi->GetFont(0) : nullptr;
    if (pChatWindow && pInputFont)
        top = 10.0f + (pChatWindow->m_nPageSize + 1) * (pChatWindow->m_nCharHeight + 1.0f) + 14.0f + pInputFont->nHeight * 1.5f;
    if (pNetStats && pNetStats->m_bVisible && pChatWindow)
        top = SDL_max(top, 10.0f + 28.0f * pChatWindow->m_nCharHeight);
    ImVec2 pos(SDL_roundf(10.0f * k), SDL_roundf(top + 10.0f * k));
    for (int i = 0; i < numLines; i++)
    {
        DrawOutlinedText(pos, COLOUR_DEBUG, lines[i], k);
        pos.y += ImGui::GetFontSize();
    }
}

#ifdef RW_VULKAN
// the swapchain's only changes on its recreation, it's printed then
static void PrintSwapchain()
{
    static const char* s_pPresentMode;
    static const char* s_pFormat;
    static rw::uint32 s_numImages;
    rw::vk::FrameStats frameStats;
    rw::vk::getFrameStats(&frameStats);
    if (frameStats.numImages == 0)
        return;

    const char* format = rw::vk::getSwapchainFormatName();
    if (frameStats.numImages == s_numImages && s_pPresentMode && strcmp(frameStats.presentMode, s_pPresentMode) == 0 && s_pFormat && strcmp(format, s_pFormat) == 0)
        return;

    s_pPresentMode = frameStats.presentMode;
    s_pFormat = format;
    s_numImages = frameStats.numImages;
    CConsole::Print("* swapchain: %s, %u images, %s", frameStats.presentMode, frameStats.numImages, format);
}
#endif

static void DrawWindow(float k)
{
    ImGuiIO& io = ImGui::GetIO();
    float padding = SDL_roundf(CONSOLE_PADDING * k);
    float titleHeight = SDL_roundf(CONSOLE_TITLE_HEIGHT * k);
    float inputHeight = SDL_roundf(CONSOLE_INPUT_HEIGHT * k);
    float gap = SDL_roundf(CONSOLE_GAP * k);

    if (s_bAppearing)
    {
        // kept on the screen
        ImVec2 size(SDL_roundf(s_aRect[2] * k), SDL_roundf(s_aRect[3] * k));
        float x = SDL_clamp(SDL_roundf(s_aRect[0] * k), 50.0f - size.x, io.DisplaySize.x - 50.0f);
        float y = SDL_clamp(SDL_roundf(s_aRect[1] * k), 0.0f, io.DisplaySize.y - 50.0f);
        ImGui::SetNextWindowPos(ImVec2(x, y));
        ImGui::SetNextWindowSize(size);
        ImGui::SetNextWindowFocus();
    }
    ImGui::SetNextWindowSizeConstraints(ImVec2(SDL_roundf(CONSOLE_MIN_WIDTH * k), SDL_roundf(CONSOLE_MIN_HEIGHT * k)), ImVec2(FLT_MAX, FLT_MAX));

    ImGui::PushStyleColor(ImGuiCol_WindowBg, Argb(COLOUR_WINDOW));
    ImGui::PushStyleColor(ImGuiCol_Border, Argb(COLOUR_SHADOW));
    ImGui::PushStyleColor(ImGuiCol_Text, Argb(COLOUR_TEXT));
    ImGui::PushStyleColor(ImGuiCol_ScrollbarBg, Argb(COLOUR_SCROLLBAR));
    ImGui::PushStyleColor(ImGuiCol_ScrollbarGrab, Argb(COLOUR_SCROLL_GRAB));
    ImGui::PushStyleColor(ImGuiCol_ScrollbarGrabHovered, Argb(COLOUR_SCROLL_HOVERED));
    ImGui::PushStyleColor(ImGuiCol_ScrollbarGrabActive, Argb(COLOUR_SCROLL_ACTIVE));
    ImGui::PushStyleColor(ImGuiCol_FrameBg, IM_COL32(0, 0, 0, 0));
    ImGui::PushStyleColor(ImGuiCol_TextSelectedBg, Argb(COLOUR_SELECTION));
    // no resize grip, the corner still sizes it
    ImGui::PushStyleColor(ImGuiCol_ResizeGrip, IM_COL32(0, 0, 0, 0));
    ImGui::PushStyleColor(ImGuiCol_ResizeGripHovered, IM_COL32(0, 0, 0, 0));
    ImGui::PushStyleColor(ImGuiCol_ResizeGripActive, IM_COL32(0, 0, 0, 0));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_ScrollbarRounding, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_ScrollbarSize, SDL_roundf(CONSOLE_SCROLLBAR * k));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 1.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_ChildBorderSize, 1.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(padding, padding));

    ImGuiWindowFlags flags =
        ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoSavedSettings;
    std::string execute;
    bool bExecute = false;
    ImVec2 consolePos, consoleSize;
    if (ImGui::Begin("##console", NULL, flags))
    {
        ImVec2 pos = ImGui::GetWindowPos();
        ImVec2 size = ImGui::GetWindowSize();
        ImDrawList* drawList = ImGui::GetWindowDrawList();

        s_aRect[0] = (int32)SDL_roundf(pos.x / k);
        s_aRect[1] = (int32)SDL_roundf(pos.y / k);
        s_aRect[2] = (int32)SDL_roundf(size.x / k);
        s_aRect[3] = (int32)SDL_roundf(size.y / k);

        // the title
        // sampfuncs' smaller bold consolas
        ImGui::PushFont(s_pTitleFont, 0.0f);
        DrawColouredText(drawList, ImVec2(pos.x + padding + 2.0f * k, pos.y + SDL_roundf((titleHeight + padding - ImGui::GetFontSize()) * 0.5f)), CONSOLE_TITLE);
        ImGui::PopFont();

        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(0.0f, 0.0f));
        ImVec2 buttonSize(SDL_roundf(CONSOLE_BUTTON_WIDTH * k), SDL_roundf(CONSOLE_BUTTON_HEIGHT * k));
        ImVec2 closePos(pos.x + size.x - buttonSize.x - SDL_roundf(6.0f * k), pos.y + padding);
        if (DrawButton("close", "x", closePos, buttonSize, COLOUR_CLOSE, COLOUR_CLOSE_HOVERED, COLOUR_CLOSE_ACTIVE))
            CConsole::SetOpen(false);
        if (DrawButton("options", "...", ImVec2(closePos.x - buttonSize.x, closePos.y), buttonSize, COLOUR_BUTTON, COLOUR_BUTTON_HOVERED, COLOUR_BUTTON_ACTIVE))
        {
            s_bOptionsOpen = !s_bOptionsOpen;
            s_bOptionsAppearing = s_bOptionsOpen;
        }
        ImGui::PopStyleVar();
        consolePos = pos;
        consoleSize = size;

        // the output
        ImVec2 outputPos(pos.x + padding, pos.y + titleHeight + padding);
        ImVec2 outputSize(size.x - 2.0f * padding, size.y - 2.0f * padding - titleHeight - gap - inputHeight);
        DrawOutput(outputPos, outputSize, k);

        // the input: the prompt, the field and submit in one frame
        ImVec2 inputPos(pos.x + padding, pos.y + size.y - padding - inputHeight);
        float frame = SDL_max(1.0f, SDL_roundf(k));
        drawList->AddRectFilled(inputPos, ImVec2(inputPos.x + size.x - 2.0f * padding, inputPos.y + inputHeight), Argb(COLOUR_FIELD_FRAME));
        drawList->AddRectFilled(ImVec2(inputPos.x + frame, inputPos.y + frame), ImVec2(inputPos.x + size.x - 2.0f * padding - frame, inputPos.y + inputHeight - frame),
                                Argb(COLOUR_FIELD));
        // sampfuncs' centred label in the field's left padding
        float promptWidth = ImGui::CalcTextSize(">").x;
        drawList->AddText(ImVec2(inputPos.x + SDL_roundf((CONSOLE_PROMPT_WIDTH * k - promptWidth) * 0.5f), inputPos.y + SDL_roundf((inputHeight - ImGui::GetFontSize()) * 0.5f)),
                          Argb(COLOUR_TEXT), ">");

        ImGuiID listId = ImGui::GetID("##suggestions");
        FindSuggestions();
        // a click off the windows gives the keyboard back to the input
        if (!ImGui::IsWindowFocused(ImGuiFocusedFlags_AnyWindow))
            s_bFocusInput = true;
        // a click into the input takes the keyboard from the list
        if (s_listIndex >= 0 && ImGui::GetActiveID() == ImGui::GetID("##input"))
            s_listIndex = -1;
        if (s_listIndex >= 0)
            ProcessListKeys(listId);

        float submitWidth = SDL_roundf(CONSOLE_SUBMIT_WIDTH * k);
        float fieldX = inputPos.x + SDL_roundf(CONSOLE_PROMPT_WIDTH * k);
        ImGui::SetCursorScreenPos(ImVec2(fieldX, inputPos.y));
        ImGui::SetNextItemWidth(inputPos.x + size.x - 2.0f * padding - submitWidth - SDL_roundf(5.0f * k) - fieldX);
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(0.0f, SDL_roundf((inputHeight - ImGui::GetFontSize()) * 0.5f)));
        if (s_bFocusInput)
        {
            ImGui::SetKeyboardFocusHere();
            s_bFocusInput = false;
        }
        ImGuiInputTextFlags inputFlags =
            ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_CallbackCompletion | ImGuiInputTextFlags_CallbackHistory | ImGuiInputTextFlags_CallbackAlways;
        if (ImGui::InputText("##input", s_szInput, sizeof(s_szInput), inputFlags, InputCallback))
            bExecute = true;
        ImGui::PopStyleVar();
        if (s_bEnterList)
        {
            s_bEnterList = false;
            s_listIndex = 0;
            ImGui::ClearActiveID();
        }

        // sampfuncs': inside the frame, as high as the field
        ImVec2 submitPos(inputPos.x + size.x - 2.0f * padding - submitWidth - frame, inputPos.y + frame);
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(0.0f, 0.0f));
        if (DrawButton("submit", "Submit", submitPos, ImVec2(submitWidth, inputHeight - 2.0f * frame), COLOUR_SUBMIT, COLOUR_SUBMIT_HOVERED, COLOUR_SUBMIT_ACTIVE))
            bExecute = true;
        ImGui::PopStyleVar();

        if (bExecute)
        {
            execute = s_szInput;
            s_szInput[0] = '\0';
            s_listIndex = -1;
            s_bFocusInput = true;
        }
        FindSuggestions();
        DrawSuggestions(ImVec2(pos.x + SDL_roundf(CONSOLE_LIST_X * k), pos.y + size.y + 2.0f), k);
    }
    ImGui::End();
    ImGui::PopStyleVar(8);
    ImGui::PopStyleColor(12);
    s_bAppearing = false;

    if (s_bOptionsOpen)
        DrawOptions(consolePos, consoleSize, k);

    // after the frame's lines are drawn, clear changes them
    if (bExecute)
    {
        if (s_pCin && s_pCin->IsWaiting())
            s_pCin->Push(execute.c_str());
        else
            CConsole::Execute(execute.c_str());
    }
}

bool CConsole::UpdateOverlay()
{
    if (!s_bOpen && !CConsole::HasOverlay())
    {
        s_frameTimes.clear();
        return false;
    }
    SampleFps();
#ifdef RW_VULKAN
    PrintSwapchain();
#endif

    bool bChanged = false;
    uint64 now = SDL_GetTicksNS();
    // optimisation: the debug lines are drawn again 4 times a second, an imgui frame each frame cost 0.2 ms
    if (s_aOptions[CONSOLE_DEBUG])
    {
        UpdateDebugRates();
        if (now - s_nDebugShownTime >= CONSOLE_FPS_SHOW_NS)
        {
            bChanged = true;
            s_nDebugShownTime = now;
        }
    }
    if (s_nShownFps < 0 || now - s_nFpsShownTime >= CONSOLE_FPS_SHOW_NS)
    {
        int fps = GetFps();
        bChanged |= fps != s_nShownFps;
        s_nShownFps = fps;
        s_nFpsShownTime = now;
    }
    return bChanged;
}

void CConsole::Draw(float fFontSize)
{
    if (!s_bOpen && !CConsole::HasOverlay())
        return;

    // scaled as the menu, by sa-mp's chat font's height
    float k = fFontSize / CONSOLE_BASE_FONT_SIZE;
    float fontSize = SDL_roundf(CONSOLE_FONT_SIZE * k);
    if (s_bOpen)
    {
        ImGui::PushFont(s_pTextFont, fontSize);
        DrawWindow(k);
        ImGui::PopFont();
    }
    if (s_aOptions[CONSOLE_FPS])
    {
        ImGui::PushFont(s_pFpsFont, SDL_roundf(CONSOLE_FPS_FONT_SIZE * k));
        DrawFps(k);
        ImGui::PopFont();
    }
    if (s_aOptions[CONSOLE_DEBUG])
    {
        ImGui::PushFont(s_pFpsFont, SDL_roundf(CONSOLE_FPS_FONT_SIZE * k));
        DrawDebug(k);
        ImGui::PopFont();
    }
}
