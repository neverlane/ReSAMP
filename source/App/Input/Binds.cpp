#include "Binds.h"

#include "../../Core/Console.h"
#include "../../Core/Log.h"
#include "../../Core/_stl_extensions.h"
#include "../../FrontEnd/Frontend.h"
#include "../../GUI/Gui.h"
#include "../../Peds/Input/ControllerConfig.h"
#include "../../Peds/Input/Pad.h"
#include "../App.h"
#include "../Internal.h"
#include "../Skeleton.h"

#include <algorithm>
#include <stdlib.h>
#include <string.h>

struct KeyName
{
    int32 key;
    const char* pName;
};

// the first name of a key is the one that's shown. A character has its own as a name too
static const KeyName s_aKeyNames[] = {
    {' ', "space"},
    {';', "semicolon"},
    {'#', "hash"},
    {'=', "equals"},
    {'[', "lbracket"},
    {']', "rbracket"},
    {'"', "quote"},
    {'\'', "apostrophe"},
    {'`', "grave"},
    {'\\', "backslash"},
    {',', "comma"},
    {'.', "period"},
    {'/', "slash"},
    {'-', "minus"},
    {'+', "plus"},
    {rsESC, "esc"},
    {rsINS, "ins"},
    {rsDEL, "del"},
    {rsHOME, "home"},
    {rsEND, "end"},
    {rsPGUP, "pgup"},
    {rsPGDN, "pgdn"},
    {rsUP, "up"},
    {rsDOWN, "down"},
    {rsLEFT, "left"},
    {rsRIGHT, "right"},
    {rsNUMPAD_FRW_SLASH, "kp_slash"},
    {rsNUMPAD_STAR, "kp_star"},
    {rsNUMPAD_PLUS_SIGN, "kp_plus"},
    {rsNUMPAD_MINUS, "kp_minus"},
    {rsNUMPAD_DOT, "kp_dot"},
    {rsNUMPAD_ZERO, "kp_0"},
    {rsNUMPAD_ONE, "kp_1"},
    {rsNUMPAD_TWO, "kp_2"},
    {rsNUMPAD_THREE, "kp_3"},
    {rsNUMPAD_FOUR, "kp_4"},
    {rsNUMPAD_FIVE, "kp_5"},
    {rsNUMPAD_SIX, "kp_6"},
    {rsNUMPAD_SEVEN, "kp_7"},
    {rsNUMPAD_EIGHT, "kp_8"},
    {rsNUMPAD_NINE, "kp_9"},
    {rsNUMPAD_ENTER, "kp_enter"},
    {rsNUMLOCK, "numlock"},
    {rsSCROLL_LOCK, "scrolllock"},
    {rsPAUSE_BREAK, "pause"},
    {rsBACKSP, "backspace"},
    {rsTAB, "tab"},
    {rsCAPSLK, "capslock"},
    {rsENTER, "enter"},
    {rsLSHIFT, "shift"},
    {rsRSHIFT, "rshift"},
    {rsLCTRL, "ctrl"},
    {rsRCTRL, "rctrl"},
    {rsLALT, "alt"},
    {rsRALT, "ralt"},
    {rsLEFT_WINDOW_KEY, "win"},
    {rsRIGHT_WINDOW_KEY, "rwin"},
    {rsRIGHT_CLICK_MENU, "menu"},
    {BIND_KEY_MOUSE + LEFT_MS_BUTTON, "mouse1"},
    {BIND_KEY_MOUSE + RIGHT_MS_BUTTON, "mouse2"},
    {BIND_KEY_MOUSE + MIDDLE_MS_BUTTON, "mouse3"},
    {BIND_KEY_MOUSE + FIRST_MS_X_BUTTON, "mouse4"},
    {BIND_KEY_MOUSE + SECOND_MS_X_BUTTON, "mouse5"},
    {BIND_KEY_MOUSE + WHEEL_MS_UP, "mwheelup"},
    {BIND_KEY_MOUSE + WHEEL_MS_DOWN, "mwheeldown"},
};

struct DefaultBind
{
    const char* pCommand;
    const char* apKeys[4];
};

// an action's first key is the one a server's hint shows
static const DefaultBind s_aGameDefaults[] = {
    {"+forward", {"up", "w"}},
    {"+back", {"down", "s"}},
    {"+left", {"left", "a"}},
    {"+right", {"right", "d"}},
    {"+sprint", {"space", "joy2"}},
    {"+jump", {"shift", "rctrl", "joy3"}},
    {"+duck", {"c", "joy10"}},
    {"+walk", {"alt"}},
    {"+attack", {"kp_0", "ctrl", "mouse1", "joy1"}},
    {"+attack2", {"backslash", "joy7"}},
    {"+aim", {"del", "capslock", "mouse2", "joy8"}},
    {"+next_weapon", {"e", "kp_enter", "mwheeldown", "joy6"}},
    {"+prev_weapon", {"q", "kp_dot", "mwheelup", "joy5"}},
    {"+zoom_in", {"pgup", "x", "mwheelup", "joy3"}},
    {"+zoom_out", {"pgdn", "z", "mwheeldown", "joy2"}},
    {"+use", {"enter", "f", "joy4"}},
    {"+action", {"tab", "joy7"}},
    {"+yes", {"y", "joy14"}},
    {"+no", {"n", "joy16"}},
    {"+group_forward", {"g", "joy13"}},
    {"+group_back", {"h", "joy15"}},
    {"+camera", {"v", "home", "joy9"}},
    {"+look_behind", {"kp_1", "mouse3", "joy11"}},
    {"+look_left", {"kp_4"}},
    {"+look_right", {"kp_6"}},
    {"+look_up", {"kp_2"}},
    {"+look_down", {"kp_8"}},
    {"+center_camera", {"hash"}},
    {"+accelerate", {"w", "joy2"}},
    {"+brake", {"s", "joy3"}},
    {"+steer_left", {"a", "left"}},
    {"+steer_right", {"d", "right"}},
    {"+steer_up", {"up"}},
    {"+steer_down", {"down"}},
    {"+handbrake", {"space", "rctrl", "joy8"}},
    {"+horn", {"capslock", "h", "joy10"}},
    {"+submission", {"2", "kp_plus", "joy11"}},
    {"+vehicle_attack", {"rctrl", "alt", "mouse1", "joy1"}},
    {"+vehicle_attack2", {"ctrl", "kp_0", "joy7"}},
    {"+vehicle_look_left", {"q", "joy5"}},
    {"+vehicle_look_right", {"e", "joy6"}},
    {"+vehicle_look_behind", {"mouse3"}},
    {"+mouse_look", {"mouse2"}},
    {"+turret_left", {"kp_4"}},
    {"+turret_right", {"kp_6"}},
    {"+turret_up", {"kp_2", "end"}},
    {"+turret_down", {"kp_8", "del"}},
    {"+radio_next", {"ins", "4", "mwheelup", "joy13"}},
    {"+radio_prev", {"del", "r", "mwheeldown", "joy15"}},
    {"+radio_skip", {"f5"}},
};

static const DefaultBind s_aClientDefaults[] = {
    {"chat_open", {"t"}},    {"chat_toggle", {"f6"}},       {"chat_pageup", {"pgup"}},    {"chat_pagedown", {"pgdn"}}, {"chat_mode", {"f7"}},
    {"scoreboard", {"tab"}}, {"deathwindow", {"f9"}},       {"screenshot", {"f8"}},       {"showhelp", {"f1"}},        {"change_class", {"f4"}},
    {"+netstats", {"f5"}},   {"+netstats_server", {"f10"}}, {"toggleconsole", {"grave"}},
};

// sa-mp runs these on WM_KEYUP: tab held to aim doesn't open the scoreboard
static const char* const s_apReleaseCommands[] = {"scoreboard", "chat_toggle", "chat_mode", "screenshot", "deathwindow", "chat_pageup", "chat_pagedown"};

struct HeldKey
{
    int32 key;
    bool bRan;
    // it runs once the game takes keys again
    bool bPending;
    std::vector<std::string> aHolds;
    std::vector<std::string> aOnRelease;
};

static std::vector<KeyBind> s_binds;
static uint32 s_version = 1;
static bool s_bSaved;
static std::vector<HeldKey> s_held;
static int32 s_currentKey = BIND_KEY_NONE;
static bool s_bReleasing;

std::string CBinds::GetKeyName(int32 key)
{
    for (const KeyName& name : s_aKeyNames)
    {
        if (name.key == key)
            return name.pName;
    }
    if (key >= rsF1 && key <= rsF12)
        return "f" + std::to_string(key - rsF1 + 1);
    if (key > BIND_KEY_JOY && key <= BIND_KEY_JOY + JOYBUTTON_SIXTEEN)
        return "joy" + std::to_string(key - BIND_KEY_JOY);
    if (key >= 'A' && key <= 'Z')
        return std::string(1, (char)(key + 'a' - 'A'));
    if (key > ' ' && key < 0x7F)
        return std::string(1, (char)key);
    if (key >= 0xA0 && key < 0x100)
        return {(char)(0xC0 | (key >> 6)), (char)(0x80 | (key & 0x3F))};
    return std::string();
}

int32 CBinds::FindKey(const char* pName)
{
    std::string name = ToLower(pName);
    for (const KeyName& keyName : s_aKeyNames)
    {
        if (name == keyName.pName)
            return keyName.key;
    }
    for (int32 key = rsF1; key <= rsF12; key++)
    {
        if (name == GetKeyName(key))
            return key;
    }
    for (int32 key = BIND_KEY_JOY + JOYBUTTON_ONE; key <= BIND_KEY_JOY + JOYBUTTON_SIXTEEN; key++)
    {
        if (name == GetKeyName(key))
            return key;
    }
    if (name.size() == 1 && name[0] > ' ' && name[0] < 0x7F)
        return name[0] >= 'a' && name[0] <= 'z' ? name[0] - 'a' + 'A' : name[0];
    for (int32 key = 0xA0; key < 0x100; key++)
    {
        if (name == GetKeyName(key))
            return key;
    }
    return BIND_KEY_NONE;
}

int32 CBinds::GetKeyOf(const SDL_KeyboardEvent& event)
{
    if (event.scancode == SDL_SCANCODE_LSHIFT)
        return rsLSHIFT;
    if (event.scancode == SDL_SCANCODE_RSHIFT)
        return rsRSHIFT;
    RsKeyCodes key;
    return gtaTranslateKey(&key, event.scancode, event.key) ? key : BIND_KEY_NONE;
}

static KeyBind* FindBind(int32 key)
{
    auto it = std::find_if(s_binds.begin(), s_binds.end(), [key](const KeyBind& bind) { return bind.key == key; });
    return it == s_binds.end() ? NULL : &*it;
}

const std::vector<KeyBind>& CBinds::GetAll()
{
    return s_binds;
}

uint32 CBinds::GetVersion()
{
    return s_version;
}

const std::string* CBinds::Get(int32 key)
{
    const KeyBind* bind = FindBind(key);
    return bind ? &bind->text : NULL;
}

void CBinds::Set(int32 key, const std::string& text)
{
    KeyBind* bind = FindBind(key);
    if (GetKeyName(key).empty())
        return;

    s_version++;
    if (text.empty())
    {
        if (bind)
            s_binds.erase(s_binds.begin() + (bind - s_binds.data()));
    }
    else if (bind)
        bind->text = text;
    else
        s_binds.push_back({key, text});
}

static std::string JoinLines(const std::vector<std::string>& lines)
{
    std::string text;
    for (const std::string& line : lines)
        text += (text.empty() ? "" : "; ") + line;
    return text;
}

void CBinds::AddCommand(int32 key, const char* pCommand)
{
    std::vector<std::string> lines;
    if (const std::string* text = Get(key))
        CConsole::Split(text->c_str(), lines);
    if (std::find(lines.begin(), lines.end(), pCommand) != lines.end())
        return;
    lines.push_back(pCommand);
    Set(key, JoinLines(lines));
}

void CBinds::RemoveCommand(int32 key, const char* pCommand)
{
    std::vector<std::string> lines;
    if (const std::string* text = Get(key))
        CConsole::Split(text->c_str(), lines);
    auto end = std::remove(lines.begin(), lines.end(), pCommand);
    if (end == lines.end())
        return;
    lines.erase(end, lines.end());
    Set(key, JoinLines(lines));
}

std::vector<int32> CBinds::GetKeysOf(const char* pCommand)
{
    std::vector<int32> keys;
    std::vector<std::string> lines;
    for (const KeyBind& bind : s_binds)
    {
        CConsole::Split(bind.text.c_str(), lines);
        if (std::find(lines.begin(), lines.end(), pCommand) != lines.end())
            keys.push_back(bind.key);
    }
    return keys;
}

static const char* GetLayoutKey(const char* pName)
{
    static const char* const aFrench[][2] = {{"a", "q"}, {"q", "a"}, {"w", "z"}, {"z", "w"}};
    static const char* const aGerman[][2] = {{"y", "z"}, {"z", "y"}};

    if (FrontEndMenuManager.m_PrefsKeyboardLanguage == LANGUAGE_FRENCH)
    {
        for (const auto& pair : aFrench)
        {
            if (strcmp(pName, pair[0]) == 0)
                return pair[1];
        }
    }
    else if (FrontEndMenuManager.m_PrefsKeyboardLanguage == LANGUAGE_GERMAN)
    {
        for (const auto& pair : aGerman)
        {
            if (strcmp(pName, pair[0]) == 0)
                return pair[1];
        }
    }
    return pName;
}

template <size_t N>
static void AddDefaults(const DefaultBind (&aDefaults)[N], bool bJoyOnly = false)
{
    for (const DefaultBind& bind : aDefaults)
    {
        for (const char* pKey : bind.apKeys)
        {
            int32 key = pKey ? CBinds::FindKey(GetLayoutKey(pKey)) : BIND_KEY_NONE;
            if (key != BIND_KEY_NONE && (CBinds::IsJoy(key) || !bJoyOnly))
                CBinds::AddCommand(key, bind.pCommand);
        }
    }
}

void CBinds::AddGameDefaults(bool bJoyOnly)
{
    AddDefaults(s_aGameDefaults, bJoyOnly);
}

void CBinds::AddClientDefaults()
{
    AddDefaults(s_aClientDefaults);
}

bool CBinds::HasSaved()
{
    return s_bSaved;
}

void CBinds::Save()
{
    s_bSaved = true;
    CConsole::SaveConfig();
}

static void RemoveAll()
{
    s_binds.clear();
    s_version++;
}

static void WriteConfig(std::vector<std::string>& lines)
{
    if (!s_bSaved)
        return;
    lines.push_back("unbindall");
    for (const KeyBind& bind : s_binds)
        lines.push_back("bind " + CBinds::GetKeyName(bind.key) + " " + CConsole::Quote(bind.text));
}

static bool IsFixedKey(int32 key)
{
    return key == rsESC || key == rsF11;
}

static void PrintBind(const KeyBind& bind)
{
    CLog::Print("%-12s %s", CBinds::GetKeyName(bind.key).c_str(), bind.text.c_str());
}

static void CmdBind(const char* params)
{
    std::string line = params;
    if (line.empty())
    {
        for (const KeyBind& bind : s_binds)
            PrintBind(bind);
        if (s_binds.empty())
            CLog::Print("no binds, make one: bind <key> \"<commands>\", or bind_defaults");
        return;
    }

    size_t space = line.find(' ');
    std::string name = line.substr(0, space);
    int32 key = CBinds::FindKey(name.c_str());
    if (key == BIND_KEY_NONE)
    {
        CLog::Print("! no key '%s', their names are in docs/binds.md", name.c_str());
        return;
    }

    size_t start = line.find_first_not_of(' ', space);
    if (start == std::string::npos)
    {
        if (const KeyBind* bind = FindBind(key))
            PrintBind(*bind);
        else
            CLog::Print("'%s' isn't bound", name.c_str());
        return;
    }
    if (IsFixedKey(key))
    {
        CLog::Print("! '%s' can't be bound", name.c_str());
        return;
    }

    std::string text = CConsole::Unquote(line.substr(start));
    std::vector<std::string> lines;
    CConsole::Split(text.c_str(), lines);
    for (const std::string& command : lines)
    {
        if (CConsole::IsLoadingConfig())
            break;
        std::string commandName = CConsole::GetLineName(command);
        if (!CConsole::HasCommand(commandName.c_str()))
            CLog::Print("there's no command '%s' yet", commandName.c_str());
    }

    const std::string* current = CBinds::Get(key);
    if (current ? *current == text : text.empty())
        return;
    CBinds::Set(key, text);
    CBinds::Save();
}

static void CmdUnbind(const char* params)
{
    int32 key = CBinds::FindKey(params);
    if (key == BIND_KEY_NONE)
        CLog::Print("! no key '%s', their names are in docs/binds.md", params);
    else if (!CBinds::Get(key))
        CLog::Print("'%s' isn't bound", params);
    else
    {
        CBinds::Set(key, std::string());
        CBinds::Save();
    }
}

static void CmdUnbindAll(const char* params)
{
    RemoveAll();
    CBinds::Save();
}

static void CmdBindDefaults(const char* params)
{
    RemoveAll();
    CBinds::AddGameDefaults();
    CBinds::AddClientDefaults();
    CBinds::Save();
}

void CBinds::Init()
{
    CConsole::AddCommand("bind", "show the keys' commands, one key's, or set them: bind <key> \"<commands>\"", CmdBind, true);
    CConsole::AddCommand("unbind", "a key does nothing any more: unbind <key>", CmdUnbind, true);
    CConsole::AddCommand("unbindall", "no key does anything any more", CmdUnbindAll, true);
    CConsole::AddCommand("bind_defaults", "all the binds as they were at first", CmdBindDefaults, true);
    CConsole::AddConfigProc(WriteConfig);
}

int32 CBinds::GetCurrentKey()
{
    return s_currentKey;
}

bool CBinds::IsReleasing()
{
    return s_bReleasing;
}

// the keys that type nothing work under the chat's input and the dialogs too
static bool CanRun(int32 key, bool bTaken)
{
    bool bFunctionKey = key >= rsF1 && key <= rsF12;

    if (gGameState != GS_PLAYING_GAME)
        return false;
    if (FrontEndMenuManager.IsMenuActive())
        return bFunctionKey && !FrontEndMenuManager.m_EditingControlOptions;
    if (CBinds::IsJoy(key))
        return true;

    bool bChat = pCmdWindow && pCmdWindow->IsActive();
    if (bChat || (pDialog && pDialog->IsActive()))
        return bFunctionKey || key == rsPGUP || key == rsPGDN || (key == rsTAB && !bChat);
    return !bTaken;
}

static HeldKey* FindHeld(int32 key)
{
    auto it = std::find_if(s_held.begin(), s_held.end(), [key](const HeldKey& held) { return held.key == key; });
    return it == s_held.end() ? NULL : &*it;
}

static void ExecuteFor(int32 key, bool bReleasing, const std::vector<std::string>& lines)
{
    int32 previousKey = s_currentKey;
    bool bPreviousReleasing = s_bReleasing;
    s_currentKey = key;
    s_bReleasing = bReleasing;
    for (const std::string& line : lines)
        CConsole::Execute(line.c_str());
    s_currentKey = previousKey;
    s_bReleasing = bPreviousReleasing;
}

bool CBinds::IsConsoleKey(int32 key)
{
    const std::vector<int32> keys = GetKeysOf("toggleconsole");
    if (keys.empty())
        return key == '`';
    return std::find(keys.begin(), keys.end(), key) != keys.end();
}

void CBinds::RunConsoleKey(int32 key)
{
    std::vector<std::string> lines;
    if (const std::string* text = Get(key))
        CConsole::Split(text->c_str(), lines);
    // its release goes to the console
    lines.erase(std::remove_if(lines.begin(), lines.end(), [](const std::string& line) { return line[0] == '+'; }), lines.end());
    if (std::find(lines.begin(), lines.end(), "toggleconsole") == lines.end())
        lines.push_back("toggleconsole");
    ExecuteFor(key, false, lines);
}

static bool RunsOnRelease(const std::string& line)
{
    const std::string name = CConsole::GetLineName(line);
    return std::any_of(std::begin(s_apReleaseCommands), std::end(s_apReleaseCommands), [&name](const char* pCommand) { return name == pCommand; });
}

// bLate: the press was before, only what lasts starts now
static void Run(HeldKey& held, bool bLate)
{
    held.bRan = true;
    held.bPending = false;
    const std::string* text = CBinds::Get(held.key);
    if (!text)
        return;

    std::vector<std::string> lines, run;
    CConsole::Split(text->c_str(), lines);
    for (const std::string& line : lines)
    {
        if (line[0] == '+')
            held.aHolds.push_back(CConsole::GetLineName(line));
        if (line[0] != '+' && RunsOnRelease(line))
        {
            if (!bLate)
                held.aOnRelease.push_back(line);
        }
        else if (line[0] == '+' || !bLate)
            run.push_back(line);
    }
    // the last thing here, a command can release every key
    ExecuteFor(held.key, false, run);
}

static void Release(const HeldKey& held)
{
    std::vector<std::string> run;
    for (const std::string& name : held.aHolds)
    {
        std::string released = "-" + name.substr(1);
        if (CConsole::HasCommand(released.c_str()))
            run.push_back(released);
    }
    ExecuteFor(held.key, true, run);
}

void CBinds::KeyDown(int32 key, bool bRepeat, bool bTaken)
{
    HeldKey* held = FindHeld(key);
    bool bLate = bRepeat || held;
    if (held && held->bRan)
        return;
    if (!held)
    {
        s_held.push_back({key, false, false, {}, {}});
        held = &s_held.back();
    }

    if (CanRun(key, bTaken))
        Run(*held, bLate);
    // the keyboard's don't go on from the pause menu into the game
    else if (!bTaken && (IsMouse(key) || IsJoy(key) || !FrontEndMenuManager.IsMenuActive()))
        held->bPending = true;
}

void CBinds::KeyUp(int32 key, bool bTaken)
{
    HeldKey* held = FindHeld(key);
    if (!held)
        return;
    HeldKey released = std::move(*held);
    s_held.erase(s_held.begin() + (held - s_held.data()));
    Release(released);
    if (!bTaken && !released.aOnRelease.empty() && CanRun(key, false))
        ExecuteFor(key, false, released.aOnRelease);
}

void CBinds::Update(const CMouseControllerState& mouse, bool bWheel, const JoyState& joy)
{
    // a command that opens a window clears the mouse, which updates the pads again
    static bool s_bUpdating;
    if (s_bUpdating)
        return;
    s_bUpdating = true;

    auto update = [](int32 key, bool bDown) {
        if (!bDown)
            KeyUp(key, false);
        else if (!FindHeld(key))
            KeyDown(key, false, false);
    };
    const int32 wheelKey = !bWheel                   ? BIND_KEY_NONE
                           : mouse.m_bWheelMovedUp   ? BIND_KEY_MOUSE + WHEEL_MS_UP
                           : mouse.m_bWheelMovedDown ? BIND_KEY_MOUSE + WHEEL_MS_DOWN
                                                     : BIND_KEY_NONE;

    update(BIND_KEY_MOUSE + LEFT_MS_BUTTON, mouse.m_bLeftButton);
    update(BIND_KEY_MOUSE + RIGHT_MS_BUTTON, mouse.m_bRightButton);
    update(BIND_KEY_MOUSE + MIDDLE_MS_BUTTON, mouse.m_bMiddleButton);
    update(BIND_KEY_MOUSE + FIRST_MS_X_BUTTON, mouse.m_bMsFirstXButton);
    update(BIND_KEY_MOUSE + SECOND_MS_X_BUTTON, mouse.m_bMsSecondXButton);
    if (wheelKey != BIND_KEY_NONE)
    {
        KeyDown(wheelKey, false, false);
        KeyUp(wheelKey, false);
    }
    for (int32 button = JOYBUTTON_ONE; button <= JOYBUTTON_SIXTEEN; button++)
        update(BIND_KEY_JOY + button, joy.rgbButtons[button - JOYBUTTON_ONE] & PAD_DI_BUTTON_DOWN);

    for (size_t i = 0; i < s_held.size(); i++)
    {
        if (s_held[i].bPending && CanRun(s_held[i].key, false))
            Run(s_held[i], true);
    }
    s_bUpdating = false;
}

void CBinds::ReleaseAll()
{
    while (!s_held.empty())
        KeyUp(s_held.back().key, true);
}
