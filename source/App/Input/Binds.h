#pragma once

#include "../../Core/_types.h"

#include <string>
#include <vector>

class CMouseControllerState;
struct SDL_KeyboardEvent;
struct JoyState;

// the keys' binds: a key runs its console line when it goes down, and what it started with a '+' command it ends with the
// '-' one when it goes up. Sa-mp's windows open on the release, as there. They're kept in console.cfg, docs/binds.md tells how
// it's used

// a key is its character (the layout's unshifted one, latin letters in capitals), a RsKeyCodes, or a mouse's or a
// joypad's button: these and an eMouseButtons or an eJOY_BUTTONS
#define BIND_KEY_NONE 0
#define BIND_KEY_MOUSE 2000
#define BIND_KEY_JOY 3000

struct KeyBind
{
    int32 key;
    std::string text;
};

class CBinds
{
public:
    static void Init();
    static bool HasSaved();            // false until the first save: the keys are in the original game's settings then
    static void Save();

    static const std::vector<KeyBind>& GetAll();
    static uint32 GetVersion();            // another one after each change
    static const std::string* Get(int32 key);
    static void Set(int32 key, const std::string& text);                // an empty text unbinds it
    static void AddCommand(int32 key, const char* pCommand);            // a command into the key's text or out of it, what else the key does stays
    static void RemoveCommand(int32 key, const char* pCommand);
    static void AddGameDefaults(bool bJoyOnly = false);
    static void AddClientDefaults();

    static bool IsMouse(int32 key)
    {
        return key >= BIND_KEY_MOUSE && key < BIND_KEY_JOY;
    }
    static bool IsJoy(int32 key)
    {
        return key >= BIND_KEY_JOY;
    }
    static std::string GetKeyName(int32 key);
    static std::vector<int32> GetKeysOf(const char* pCommand);
    static int32 FindKey(const char* pName);            // BIND_KEY_NONE if there's no such key
    static int32 GetKeyOf(const SDL_KeyboardEvent& event);

    static bool IsConsoleKey(int32 key);            // it has toggleconsole, or it's ` and no key has
    static void RunConsoleKey(int32 key);

    // bTaken: sa-mp's gui used the press. A repeated one runs only if the first couldn't, and only what's held
    static void KeyDown(int32 key, bool bRepeat, bool bTaken);
    // bTaken: only what's held ends
    static void KeyUp(int32 key, bool bTaken);
    // once a frame, before the pad is filled: the mouse's and the joypad's buttons, bWheel if the wheel's move is a new one
    static void Update(const CMouseControllerState& mouse, bool bWheel, const JoyState& joy);
    static void ReleaseAll();

    static int32 GetCurrentKey();            // the key whose bind runs, BIND_KEY_NONE for a typed line
    static bool IsReleasing();
};
