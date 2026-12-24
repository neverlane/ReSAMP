// the input natives: the keys and the wheel as the window's messages left them, and the messages' event
#include "LuaNatives.h"
#include "MoonLoader.h"

#include <GUI/WinTypes.h>

#include <string.h>
#include <string>

#ifdef PLATFORM_WINDOWS
#include <shlobj.h>
#endif

// the game's 640x448 screen the scripts' game coordinates are in
#define GAME_SCREEN_WIDTH 640.0f
#define GAME_SCREEN_HEIGHT 448.0f

// one state for every script: down, pressed and released by virtual key. A press or release is 1 until a script
// reads it, 2 for the rest of that frame, then gone
struct SKeyState
{
    uint8 down;
    uint8 pressed;
    uint8 released;
};

static SKeyState ms_keys[256];
static int16 ms_wheelDelta;
static uint32 ms_wheelTime;
static bool ms_bWheelRead;
// consumeWindowMessage's, for the message being dispatched
static bool ms_bConsumeGame;
static bool ms_bConsumeScripts;

static void SetKey(int vk, bool bDown)
{
    SKeyState& key = ms_keys[vk & 0xff];
    if (bDown)
    {
        if (!key.down)
            key.pressed = 1;
        key.released = 0;
        key.down = 1;
    }
    else
    {
        if (key.down)
            key.released = 1;
        key.down = 0;
        key.pressed = 0;
    }
}

static void InputMessage(uint32 message, uintptr_t wparam, intptr_t lparam)
{
    switch (message)
    {
        case WM_KEYDOWN:
        case WM_SYSKEYDOWN:
        case WM_KEYUP:
        case WM_SYSKEYUP:
        {
            bool bDown = message == WM_KEYDOWN || message == WM_SYSKEYDOWN;
            int vk = (int)wparam;
            // the side's key and the generic one
            bool bExtended = (lparam & (1 << 24)) != 0;
            if (vk == VK_SHIFT)
                SetKey(((lparam >> 16) & 0xff) == 0x36 ? VK_RSHIFT : VK_LSHIFT, bDown);
            else if (vk == VK_CONTROL)
                SetKey(bExtended ? VK_RCONTROL : VK_LCONTROL, bDown);
            else if (vk == VK_MENU)
                SetKey(bExtended ? VK_RMENU : VK_LMENU, bDown);
            SetKey(vk, bDown);
            break;
        }
        case WM_LBUTTONDOWN:
        case WM_LBUTTONUP:
        case WM_LBUTTONDBLCLK:
            SetKey(VK_LBUTTON, message != WM_LBUTTONUP);
            break;
        case WM_RBUTTONDOWN:
        case WM_RBUTTONUP:
        case WM_RBUTTONDBLCLK:
            SetKey(VK_RBUTTON, message != WM_RBUTTONUP);
            break;
        case WM_MBUTTONDOWN:
        case WM_MBUTTONUP:
        case WM_MBUTTONDBLCLK:
            SetKey(VK_MBUTTON, message != WM_MBUTTONUP);
            break;
        case WM_XBUTTONDOWN:
        case WM_XBUTTONUP:
        case WM_XBUTTONDBLCLK:
            SetKey(HIWORD(wparam) == XBUTTON1 ? VK_XBUTTON1 : VK_XBUTTON2, message != WM_XBUTTONUP);
            break;
        case WM_MOUSEWHEEL:
        {
            // the turns close together add up
            uint32 time = TickCount();
            ms_wheelDelta = (int16)HIWORD(wparam) + (time - ms_wheelTime <= 100 ? ms_wheelDelta : 0);
            ms_wheelTime = time;
            break;
        }
    }
}

static int PushWindowMessage(lua_State* L, void* user)
{
    const uintptr_t* message = (const uintptr_t*)user;
    lua_pushnumber(L, (lua_Number)message[0]);
    lua_pushnumber(L, (lua_Number)message[1]);
    lua_pushnumber(L, (lua_Number)(intptr_t)message[2]);
    return 3;
}

bool CMoonLoader::WindowMessage(uint32_t message, uintptr_t wparam, intptr_t lparam)
{
    // what was held when the focus went is let go, consumed or not
    if (message == WM_KILLFOCUS)
        memset(ms_keys, 0, sizeof(ms_keys));
    ms_bConsumeGame = false;
    ms_bConsumeScripts = false;
    uintptr_t args[3] = {message, wparam, (uintptr_t)lparam};
    // consuming doesn't stop it, every script sees it
    DispatchEvent("onWindowMessage", PushWindowMessage, args);
    if (!ms_bConsumeScripts)
        InputMessage(message, wparam, lparam);
    return ms_bConsumeGame;
}

void InputEndFrame()
{
    if (ms_bWheelRead)
    {
        ms_bWheelRead = false;
        ms_wheelDelta = 0;
        ms_wheelTime = TickCount();
    }
    for (SKeyState& key : ms_keys)
    {
        if (key.pressed == 2)
            key.pressed = 0;
        if (key.released == 2)
            key.released = 0;
    }
}

static SKeyState& CheckKey(lua_State* L)
{
    return ms_keys[luaL_checkinteger(L, 1) & 0xff];
}

// a press or release read is kept for the other scripts' this frame
static bool ReadFlag(uint8& flag)
{
    if (flag == 1)
        flag = 2;
    return flag != 0;
}

static int isKeyDown(lua_State* L)
{
    lua_pushboolean(L, CheckKey(L).down);
    return 1;
}

static int wasKeyPressed(lua_State* L)
{
    lua_pushboolean(L, ReadFlag(CheckKey(L).pressed));
    return 1;
}

static int wasKeyReleased(lua_State* L)
{
    lua_pushboolean(L, ReadFlag(CheckKey(L).released));
    return 1;
}

static int getMousewheelDelta(lua_State* L)
{
    ms_bWheelRead = true;
    int16 delta = TickCount() - ms_wheelTime <= 100 ? ms_wheelDelta : 0;
    lua_pushinteger(L, delta / WHEEL_DELTA);
    return 1;
}

static int consumeWindowMessage(lua_State* L)
{
    ms_bConsumeGame = lua_isnoneornil(L, 1) || lua_toboolean(L, 1);
    ms_bConsumeScripts = lua_isnoneornil(L, 2) || lua_toboolean(L, 2);
    return 0;
}

static int setVirtualKeyDown(lua_State* L)
{
    g_resamp->GetInput()->SendKey((int32)(luaL_checkinteger(L, 1) & 0xff), lua_toboolean(L, 2) != 0);
    return 0;
}

static int setCharKeyDown(lua_State* L)
{
    int32 key = g_resamp->GetInput()->GetCharKey((int32)luaL_checkinteger(L, 1) & 0xff);
    if (key)
        g_resamp->GetInput()->SendKey(key, lua_toboolean(L, 2) != 0);
    return 0;
}

// the pad's state by its fields' order: 0 the left stick's x ... 23 the radio's track skip
static int setGameKeyState(lua_State* L)
{
    g_resamp->GetInput()->SetPadField((int32)(luaL_checkinteger(L, 1) & 0xff), (int16)luaL_checkinteger(L, 2));
    return 0;
}

// ---- the cursor and the controls ----

static bool ms_bControlLocked;

static void LockControl(bool bLock)
{
    ms_bControlLocked = bLock;
    if (!bLock)
        g_resamp->GetInput()->LockControls(false);
}

// kept every frame, past whatever clears the pad's
void InputProcess()
{
    if (ms_bControlLocked)
        g_resamp->GetInput()->LockControls(true);
}

static int getCursorPos(lua_State* L)
{
    int32 x, y;
    g_resamp->GetInput()->GetCursorPos(&x, &y);
    lua_pushinteger(L, x);
    lua_pushinteger(L, y);
    return 2;
}

// sa-mp's cursor: the camera stops, the controls too with lockControls
static int showCursor(lua_State* L)
{
    bool bShow = lua_toboolean(L, 1) != 0;
    bool bLock = lua_toboolean(L, 2) != 0;
    g_resamp->GetInput()->SetCursor(!bShow ? RESAMP_CURSOR_HIDDEN : bLock ? RESAMP_CURSOR_LOCKS_CONTROLS : RESAMP_CURSOR_LOCKS_CAMERA);
    if (bShow && bLock)
        LockControl(true);
    else if (!bShow)
        LockControl(false);
    return 0;
}

static int isCursorActive(lua_State* L)
{
    lua_pushboolean(L, g_resamp->GetInput()->IsCursorShown());
    return 1;
}

static int lockPlayerControl(lua_State* L)
{
    LockControl(lua_toboolean(L, 1) != 0);
    return 0;
}

static int isPlayerControlLocked(lua_State* L)
{
    lua_pushboolean(L, ms_bControlLocked);
    return 1;
}

// ---- the screen ----

static int getScreenResolution(lua_State* L)
{
    int32 width, height;
    g_resamp->GetRender()->GetScreenSize(&width, &height);
    lua_pushinteger(L, width);
    lua_pushinteger(L, height);
    return 2;
}

static int convert3DCoordsToScreen(lua_State* L)
{
    float world[3] = {(float)luaL_checknumber(L, 1), (float)luaL_checknumber(L, 2), (float)luaL_checknumber(L, 3)};
    ReSAMPScreenPoint point;
    g_resamp->GetRender()->WorldToScreen(world, false, false, &point);
    lua_pushnumber(L, point.x);
    lua_pushnumber(L, point.y);
    return 2;
}

static int convert3DCoordsToScreenEx(lua_State* L)
{
    float world[3] = {(float)luaL_checknumber(L, 1), (float)luaL_checknumber(L, 2), (float)luaL_checknumber(L, 3)};
    ReSAMPScreenPoint point;
    bool bResult = g_resamp->GetRender()->WorldToScreen(world, lua_toboolean(L, 4) != 0, lua_toboolean(L, 5) != 0, &point);
    lua_pushboolean(L, bResult);
    lua_pushnumber(L, point.x);
    lua_pushnumber(L, point.y);
    lua_pushnumber(L, point.z);
    lua_pushnumber(L, point.width);
    lua_pushnumber(L, point.height);
    return 6;
}

static int convertScreenCoordsToWorld3D(lua_State* L)
{
    float world[3];
    g_resamp->GetRender()->ScreenToWorld((float)luaL_checknumber(L, 1), (float)luaL_checknumber(L, 2), (float)luaL_checknumber(L, 3), world);
    lua_pushnumber(L, world[0]);
    lua_pushnumber(L, world[1]);
    lua_pushnumber(L, world[2]);
    return 3;
}

static int convertWindowScreenCoordsToGameScreenCoords(lua_State* L)
{
    int32 width, height;
    g_resamp->GetRender()->GetScreenSize(&width, &height);
    lua_pushnumber(L, luaL_checknumber(L, 1) / width * GAME_SCREEN_WIDTH);
    lua_pushnumber(L, luaL_checknumber(L, 2) / height * GAME_SCREEN_HEIGHT);
    return 2;
}

static int convertGameScreenCoordsToWindowScreenCoords(lua_State* L)
{
    int32 width, height;
    g_resamp->GetRender()->GetScreenSize(&width, &height);
    lua_pushnumber(L, luaL_checknumber(L, 1) / GAME_SCREEN_WIDTH * width);
    lua_pushnumber(L, luaL_checknumber(L, 2) / GAME_SCREEN_HEIGHT * height);
    return 2;
}

// ---- the window and the system ----

static int setClipboardText(lua_State* L)
{
    const char* text = luaL_checkstring(L, 1);
    std::string utf8(strlen(text) * 4 + 1, '\0');
    g_resamp->GetText()->ToUtf8(text, &utf8[0], (uint32)utf8.size());
    lua_pushboolean(L, g_resamp->GetInput()->SetClipboard(utf8.c_str()));
    return 1;
}

static int getClipboardText(lua_State* L)
{
    const char* utf8 = g_resamp->GetInput()->GetClipboard();
    if (!utf8)
    {
        lua_pushliteral(L, "");
        return 1;
    }
    std::string text(strlen(utf8) + 1, '\0');
    g_resamp->GetText()->FromUtf8(utf8, &text[0], (uint32)text.size());
    lua_pushstring(L, text.c_str());
    return 1;
}

static int isGameWindowForeground(lua_State* L)
{
    lua_pushboolean(L, g_resamp->GetRender()->IsFocused());
    return 1;
}

// 1.0 us
static int getGameVersion(lua_State* L)
{
    lua_pushinteger(L, 1);
    lua_pushinteger(L, 0);
    lua_pushinteger(L, 0);
    lua_pushinteger(L, 0);
    lua_pushinteger(L, 1);
    lua_pushinteger(L, 0);
    lua_pushboolean(L, false);
    lua_pushboolean(L, false);
    return 8;
}

static int isGameVersionOriginal(lua_State* L)
{
    lua_pushboolean(L, true);
    return 1;
}

static int getTimeStepValue(lua_State* L)
{
    lua_pushnumber(L, g_resamp->GetTimeStep());
    return 1;
}

// SHGetFolderPath's, the system's charset
static int getFolderPath(lua_State* L)
{
    int csidl = (int)luaL_checkinteger(L, 1);
#ifdef PLATFORM_WINDOWS
    char path[MAX_PATH];
    if (FAILED(SHGetFolderPathA(NULL, csidl, NULL, SHGFP_TYPE_CURRENT, path)))
        return 0;
    lua_pushstring(L, path);
    return 1;
#else
    eReSAMPFolder folder;
    switch (csidl)
    {
        case 0x05: // CSIDL_PERSONAL
            folder = RESAMP_FOLDER_DOCUMENTS;
            break;
        case 0x10: // CSIDL_DESKTOPDIRECTORY
        case 0x00: // CSIDL_DESKTOP
            folder = RESAMP_FOLDER_DESKTOP;
            break;
        case 0x0d: // CSIDL_MYMUSIC
            folder = RESAMP_FOLDER_MUSIC;
            break;
        case 0x27: // CSIDL_MYPICTURES
            folder = RESAMP_FOLDER_PICTURES;
            break;
        case 0x0e: // CSIDL_MYVIDEO
            folder = RESAMP_FOLDER_VIDEOS;
            break;
        case 0x28: // CSIDL_PROFILE
            folder = RESAMP_FOLDER_HOME;
            break;
        default:
            return 0;
    }
    const char* path = g_resamp->GetFiles()->GetUserFolder(folder);
    if (!path)
        return 0;
    std::string result = path;
    while (result.size() > 1 && result.back() == '/')
        result.pop_back();
    lua_pushstring(L, result.c_str());
    return 1;
#endif
}

void RegisterInputNatives(lua_State* L)
{
    static const luaL_Reg natives[] = {
        {"isKeyDown", isKeyDown},
        {"isKeyJustPressed", wasKeyPressed},
        {"wasKeyPressed", wasKeyPressed},
        {"wasKeyReleased", wasKeyReleased},
        {"getMousewheelDelta", getMousewheelDelta},
        {"consumeWindowMessage", consumeWindowMessage},
        {"setVirtualKeyDown", setVirtualKeyDown},
        {"setCharKeyDown", setCharKeyDown},
        {"setGameKeyState", setGameKeyState},
        {"getCursorPos", getCursorPos},
        {"showCursor", showCursor},
        {"isCursorActive", isCursorActive},
        {"lockPlayerControl", lockPlayerControl},
        {"isPlayerControlLocked", isPlayerControlLocked},
        {"getScreenResolution", getScreenResolution},
        {"convert3DCoordsToScreen", convert3DCoordsToScreen},
        {"convert3DCoordsToScreenEx", convert3DCoordsToScreenEx},
        {"convertScreenCoordsToWorld3D", convertScreenCoordsToWorld3D},
        {"convertWindowScreenCoordsToGameScreenCoords", convertWindowScreenCoordsToGameScreenCoords},
        {"convertGameScreenCoordsToWindowScreenCoords", convertGameScreenCoordsToWindowScreenCoords},
        {"setClipboardText", setClipboardText},
        {"getClipboardText", getClipboardText},
        {"isGameWindowForeground", isGameWindowForeground},
        {"getGameVersion", getGameVersion},
        {"isGameVersionOriginal", isGameVersionOriginal},
        {"getTimeStepValue", getTimeStepValue},
        {"getFolderPath", getFolderPath},
    };
    for (const luaL_Reg& reg : natives)
    {
        lua_pushcfunction(L, reg.func);
        lua_setglobal(L, reg.name);
    }
}
