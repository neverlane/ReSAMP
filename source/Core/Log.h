#pragma once

// a line's reader, called from the thread that printed it
typedef void (*LogListener)(const char* line);

// the game's log: "!" starts an error's line, "*" the rest's
class CLog
{
public:
    // bNew empties the file first
    static void Open(const char* path, bool bNew);
    static void Close();
    // gets every line, whether the file is open or not
    static void SetListener(LogListener listener);

    // the console's debug mode: lines only a developer needs are printed
    static void SetDebug(bool bDebug);
    static bool IsDebug();

    // utf-8 with sa-mp's {RRGGBB} colours, from any thread
    static void Print(const char* format, ...);
};
