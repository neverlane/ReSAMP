#pragma once

// sampfuncs' console on imgui: ` (or 2 + ` with the alternate key) opens and closes it, its commands run what's typed.
// Its options and its window's place are in console.ini in the user's files
enum eConsoleOption
{
    CONSOLE_LOGGING,          // what it prints goes to console.log too
    CONSOLE_ALTERNATE_KEY,    // 2 + ` opens it, ` alone types
    CONSOLE_MULTIPROCESS,     // more than one copy of the game can run, from the next start
    CONSOLE_CRASH_HANDLER,    // a crash's report goes to console.log and a window shows it
    CONSOLE_WINDOW_MODE,      // windowed, from the start
    CONSOLE_WINDOW_TOPMOST,   // windowed on top of the others
    CONSOLE_WINDOW_NO_BORDER, // windowed without the frame
    CONSOLE_FPS,              // the fps counter in the corner
    CONSOLE_DEBUG,            // the debug overlay: frame times, memory, pools, culling
    NUM_CONSOLE_OPTIONS
};

// a command's handler, params is what follows its name and the space
typedef void (*ConsoleCommandProc)(const char* params);
// a line that's no command's, true if it took it
typedef bool (*ConsoleUnknownCommandProc)(const char* line);
// one proc for many commands (sampfuncs' script commands)
typedef void (*ConsoleNamedCommandProc)(const char* name, const char* params);

class CConsole
{
public:
    // console.ini, once the user's files are there
    static void Init();
    // the log and the crash handler, once this copy is the one that runs
    static void Start();
    // the options and the window's place back to console.ini
    static void Shutdown();
    // the fonts, once imgui is up
    static void InitFonts();

    static bool GetOption(eConsoleOption option);
    static void SetOption(eConsoleOption option, bool bValue);
    // the window options changed since the last call
    static bool TakeWindowOptionsChanged();

    static bool IsOpen();
    static void SetOpen(bool bOpen);
    // its key went down: whether it's the console's (` or 2 + `)
    static bool IsToggleKey(int scancode);
    // the fps counter is on
    static bool HasOverlay();

    static void AddCommand(const char* name, const char* description, ConsoleCommandProc proc);
    static void AddNamedCommand(const char* name, const char* description, ConsoleNamedCommandProc proc);
    // false for a built in one or none
    static bool RemoveCommand(const char* name);
    static bool HasCommand(const char* name);
    static void SetCommandDescription(const char* name, const char* description);
    static void Execute(const char* text);
    static void SetUnknownCommandHandler(ConsoleUnknownCommandProc proc);

    // each frame the menu's run for the console or the overlay, before Draw: whether the overlay's to be drawn again
    static bool UpdateOverlay();
    // in imgui's frame, at the font size of the menu
    static void Draw(float fFontSize);
};
