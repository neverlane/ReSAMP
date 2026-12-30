#pragma once

typedef void (*LogListener)(const char* line);

// the game's log: "!" starts an error's line, "*" the rest's
class CLog
{
public:
    static void Open(const char* path);
    static void Close();
    static void SetListener(LogListener listener);            // gets every line, whether the file is open or not

    static void SetDebug(bool bDebug);            // the console's dbg_overlay: lines only a developer needs are printed
    static bool IsDebug();

    static void Print(const char* format, ...);            // utf-8 with sa-mp's {RRGGBB} colours, from any thread
};
