// the plugins' input and drawing
#include "../App/App.h"
#include "../App/Input/Keyboard.h"
#include "../App/Skeleton.h"
#include "../Core/Maths/Matrix.h"
#include "../GUI/DXUT/GuiBase.h"
#include "../Peds/Input/Pad.h"
#include "../Renderer/RwStuff/TxdStore.h"
#include "../Renderer/Sprite.h"
#include "../Renderer/Sprite2d.h"
#include "../Scripts/Script.h"
#include "../World/Camera/Camera.h"
#include "PluginApi.h"

#include <SDL3/SDL.h>

#include <string.h>
#include <string>
#include <vector>

static int32 VirtualKeyToScancode(int32 vk)
{
    switch (vk)
    {
        case VK_LSHIFT:
        case VK_SHIFT:
            return SDL_SCANCODE_LSHIFT;
        case VK_RSHIFT:
            return SDL_SCANCODE_RSHIFT;
        case VK_LCONTROL:
        case VK_CONTROL:
            return SDL_SCANCODE_LCTRL;
        case VK_RCONTROL:
            return SDL_SCANCODE_RCTRL;
        case VK_LMENU:
        case VK_MENU:
            return SDL_SCANCODE_LALT;
        case VK_RMENU:
            return SDL_SCANCODE_RALT;
    }
    for (int32 scancode = 1; scancode < SDL_SCANCODE_COUNT; scancode++)
        if (ScancodeToVirtualKey(scancode) == vk)
            return scancode;
    return SDL_SCANCODE_UNKNOWN;
}

static uint8 VirtualKeyToMouseButton(int32 vk)
{
    switch (vk)
    {
        case VK_LBUTTON:
            return SDL_BUTTON_LEFT;
        case VK_RBUTTON:
            return SDL_BUTTON_RIGHT;
        case VK_MBUTTON:
            return SDL_BUTTON_MIDDLE;
        case VK_XBUTTON1:
            return SDL_BUTTON_X1;
        case VK_XBUTTON2:
            return SDL_BUTTON_X2;
        default:
            return 0;
    }
}

class CPluginInput final : public IInput
{
public:
    // SendInput's: it goes through the window's events as a real one would
    void SendKey(int32_t key, bool down) override
    {
        SDL_Event event;
        SDL_zero(event);
        if (uint8 button = VirtualKeyToMouseButton(key))
        {
            float x, y;
            SDL_GetMouseState(&x, &y);
            event.type = down ? SDL_EVENT_MOUSE_BUTTON_DOWN : SDL_EVENT_MOUSE_BUTTON_UP;
            event.button.windowID = SDL_GetWindowID(gWindow);
            event.button.button = button;
            event.button.down = down;
            event.button.clicks = 1;
            event.button.x = x;
            event.button.y = y;
            SDL_PushEvent(&event);
            return;
        }

        int32 scancode = VirtualKeyToScancode(key);
        if (scancode == SDL_SCANCODE_UNKNOWN)
            return;
        event.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
        event.key.windowID = SDL_GetWindowID(gWindow);
        event.key.scancode = (SDL_Scancode)scancode;
        event.key.key = SDL_GetKeyFromScancode((SDL_Scancode)scancode, SDL_KMOD_NONE, false);
        event.key.mod = SDL_GetModState();
        event.key.down = down;
        SDL_PushEvent(&event);
    }

    // VkKeyScan's: the letters' and digits' own, the rest the layout's
    int32_t GetCharKey(int32_t character) override
    {
        if (character >= 'a' && character <= 'z')
            return character - 'a' + 'A';
        if ((character >= 'A' && character <= 'Z') || (character >= '0' && character <= '9'))
            return character;
        SDL_Scancode scancode = SDL_GetScancodeFromKey((SDL_Keycode)character, NULL);
        return scancode != SDL_SCANCODE_UNKNOWN ? ScancodeToVirtualKey(scancode) : 0;
    }

    uint32_t GetModifiers() override
    {
        SDL_Keymod mod = SDL_GetModState();
        uint32 modifiers = 0;
        if (mod & SDL_KMOD_CTRL)
            modifiers |= RESAMP_MODIFIER_CTRL;
        if (mod & SDL_KMOD_SHIFT)
            modifiers |= RESAMP_MODIFIER_SHIFT;
        if (mod & SDL_KMOD_ALT)
            modifiers |= RESAMP_MODIFIER_ALT;
        return modifiers;
    }

    void SetPadField(int32_t field, int32_t value) override
    {
        if (field >= 0 && field < (int32)(sizeof(CControllerState) / sizeof(int16)))
            ((int16*)&CPad::GetPad(0)->NewState)[field] = (int16)value;
    }

    void LockControls(bool lock) override
    {
        if (lock)
            CPad::GetPad(0)->DisablePlayerControls |= DISABLE_CONTROLS_PLUGIN;
        else
            CPad::GetPad(0)->DisablePlayerControls &= ~DISABLE_CONTROLS_PLUGIN;
    }

    void SetCursor(eReSAMPCursor mode, bool now) override
    {
        GuiSetCursorMode(mode, now);
    }

    bool IsCursorShown() override
    {
        return GuiGetCursorMode() != 0;
    }

    void GetCursorPos(int32_t* x, int32_t* y) override
    {
        POINT point;
        GuiGetCursorPos(&point);
        *x = point.x;
        *y = point.y;
    }

    void SetCursorPos(int32_t x, int32_t y) override
    {
        GuiSetMousePos(x, y);
    }

    bool ClaimCursor() override
    {
        return GuiClaimCursor();
    }

    void SetCursorShape(int32_t shape) override
    {
        GuiSetCursorShape(shape);
    }

    const char* GetClipboard() override
    {
        char* text = SDL_GetClipboardText();
        m_clipboard = text ? text : "";
        SDL_free(text);
        return text ? m_clipboard.c_str() : NULL;
    }

    bool SetClipboard(const char* text) override
    {
        return SDL_SetClipboardText(text);
    }

    bool IsKeyDown(int32_t key) override
    {
        return (AsyncKeyState(key) & 0x8000) != 0;
    }

    bool IsCharPressed(int32_t character) override
    {
        return character >= 0 && character < PAD_NUM_ASCII_KEYS && CPad::NewKeyState.kAscii[character] && !CPad::OldKeyState.kAscii[character];
    }

    eReSAMPCursor GetCursorMode() override
    {
        return (eReSAMPCursor)GuiGetCursorMode();
    }

    void GetKeysDown(bool* down) override
    {
        ::GetKeysDown(down);
    }

    void HoldKey(int32_t key, bool down) override
    {
        EmulateVirtualKey(key, down);
    }

private:
    std::string m_clipboard;
};

static const int32 s_aStates[] = {rw::VERTEXALPHA, rw::SRCBLEND,  rw::DESTBLEND,     rw::ZTESTENABLE,   rw::ZWRITEENABLE,
                                  rw::CULLMODE,    rw::FOGENABLE, rw::TEXTUREFILTER, rw::TEXTUREADDRESS};

// the d3d9 states librw has
static int32 GetRwState(int32 state)
{
    switch (state)
    {
        case 7:
            return rw::ZTESTENABLE;
        case 14:
            return rw::ZWRITEENABLE;
        case 19:
            return rw::SRCBLEND;
        case 20:
            return rw::DESTBLEND;
        case 22:
            return rw::CULLMODE;
        case 27:
            return rw::VERTEXALPHA;
        case 28:
            return rw::FOGENABLE;
        default:
            return -1;
    }
}

class CPluginRender final : public IRender
{
public:
    void GetScreenSize(int32_t* width, int32_t* height) override
    {
        *width = RsGlobal.screenWidth;
        *height = RsGlobal.screenHeight;
    }

    bool IsFocused() override
    {
        return gWindow && (SDL_GetWindowFlags(gWindow) & SDL_WINDOW_INPUT_FOCUS) != 0;
    }

    float GetDisplayScale() override
    {
        float scale = gWindow ? SDL_GetWindowDisplayScale(gWindow) : 0.0f;
        return scale > 0.0f ? scale : 1.0f;
    }

    bool WorldToScreen(const float* world, bool checkNear, bool checkFar, ReSAMPScreenPoint* point) override
    {
        rw::V3d in = {world[0], world[1], world[2]};
        rw::V3d out = {0.0f, 0.0f, 0.0f};
        point->width = point->height = 0.0f;
        bool bResult = CSprite::CalcScreenCoors(in, &out, &point->width, &point->height, checkFar, checkNear);
        point->x = out.x;
        point->y = out.y;
        point->z = out.z;
        return bResult;
    }

    // CalcScreenCoors' way back: the view space point at depth on the screen's spot, into the world
    void ScreenToWorld(float x, float y, float depth, float* world) override
    {
        CVector view(x / RsGlobal.screenWidth * depth, y / RsGlobal.screenHeight * depth, depth);
        CVector pos = Invert(TheCamera.GetViewMatrix()) * view;
        world[0] = pos.x;
        world[1] = pos.y;
        world[2] = pos.z;
    }

    void* CreateTexture(int32_t width, int32_t height, const uint32_t* pixels) override
    {
        if (width <= 0 || height <= 0 || !pixels)
            return NULL;
        GuiImage image;
        image.width = width;
        image.height = height;
        image.pixels.assign(pixels, pixels + (size_t)width * height);
        return GuiCreateRaster(image, false);
    }

    void* LoadTexture(const void* data, uint32_t size, int32_t* width, int32_t* height) override
    {
        GuiImage image;
        if (!data || !GuiLoadImageFromMemory((const uint8*)data, (int)size, image))
            return NULL;
        return CreateRaster(image, width, height);
    }

    void ReleaseTexture(void* texture) override
    {
        if (texture)
            ((rw::Raster*)texture)->destroy();
    }

    void Begin() override
    {
        SSavedState saved;
        for (size_t i = 0; i < SDL_arraysize(s_aStates); i++)
            saved.states[i] = rw::GetRenderState(s_aStates[i]);
        saved.pRaster = rw::GetRenderStatePtr(rw::TEXTURERASTER);
        m_saved.push_back(saved);
        ResetState();
    }

    void End() override
    {
        if (m_saved.empty())
            return;
        const SSavedState& saved = m_saved.back();
        for (size_t i = 0; i < SDL_arraysize(s_aStates); i++)
            rw::SetRenderState(s_aStates[i], saved.states[i]);
        rw::SetRenderStatePtr(rw::TEXTURERASTER, saved.pRaster);
        m_saved.pop_back();
    }

    void ResetState() override
    {
        rw::SetRenderState(rw::VERTEXALPHA, TRUE);
        rw::SetRenderState(rw::SRCBLEND, rw::BLENDSRCALPHA);
        rw::SetRenderState(rw::DESTBLEND, rw::BLENDINVSRCALPHA);
        rw::SetRenderState(rw::ZTESTENABLE, FALSE);
        rw::SetRenderState(rw::ZWRITEENABLE, FALSE);
        rw::SetRenderState(rw::CULLMODE, rw::CULLNONE);
        rw::SetRenderState(rw::FOGENABLE, FALSE);
        rw::SetRenderState(rw::TEXTUREFILTER, rw::Texture::LINEAR);
        rw::SetRenderState(rw::TEXTUREADDRESS, rw::Texture::CLAMP);
    }

    void DrawTriangles(void* texture, const ReSAMPVertex* vertices, uint32_t numVertices, const uint16_t* indices, uint32_t numIndices) override
    {
        if (!numVertices || (indices && !numIndices))
            return;
        SetVertices(texture, vertices, numVertices);
        if (indices)
            rw::im2d::RenderIndexedPrimitive(rw::PRIMTYPETRILIST, m_vertices.data(), (int32)numVertices, (void*)indices, (int32)numIndices);
        else
            rw::im2d::RenderPrimitive(rw::PRIMTYPETRILIST, m_vertices.data(), (int32)numVertices);
    }

    int32_t LoadDictionary(const char* name, const char* path) override
    {
        int32 slot = CTxdStore::AddTxdSlot(name);
        if (slot == -1)
            return -1;
        if (!CTxdStore::LoadTxd(slot, path))
        {
            CTxdStore::RemoveTxdSlot(slot);
            return -1;
        }
        CTxdStore::AddRef(slot);
        return slot;
    }

    void ReleaseDictionary(int32_t dictionary) override
    {
        if (dictionary != -1)
            CTxdStore::RemoveTxdSlot(dictionary);
    }

    // from the last one down, the scripts' own are at the start
    int32_t LoadSprite(int32_t dictionary, const char* texture) override
    {
        int32 index = NUM_SCRIPT_SPRITES - 1;
        while (index >= 0 && (m_abSprites[index] || CTheScripts::ScriptSprites[index].mpTexture))
            index--;
        if (index < 0 || dictionary == -1)
            return 0;
        std::string lower = texture;
        for (char& c : lower)
            c = (char)SDL_tolower((unsigned char)c);
        CTxdStore::PushCurrentTxd();
        CTxdStore::SetCurrentTxd(dictionary);
        CTheScripts::ScriptSprites[index].SetTexture(lower.c_str());
        CTxdStore::PopCurrentTxd();
        m_abSprites[index] = true;
        return index + 1;
    }

    void ReleaseSprite(int32_t sprite) override
    {
        if (sprite < 1 || sprite > NUM_SCRIPT_SPRITES || !m_abSprites[sprite - 1])
            return;
        CTheScripts::ScriptSprites[sprite - 1].Delete();
        m_abSprites[sprite - 1] = false;
    }

    void* LoadTextureFile(const char* path, int32_t* width, int32_t* height) override
    {
        GuiImage image;
        return GuiLoadImage(path, image) ? CreateRaster(image, width, height) : NULL;
    }

    void DrawPrimitive(eReSAMPPrimitive type, void* texture, const ReSAMPVertex* vertices, uint32_t numVertices) override
    {
        static const rw::PrimitiveType types[] = {rw::PRIMTYPEPOINTLIST, rw::PRIMTYPELINELIST, rw::PRIMTYPEPOLYLINE, rw::PRIMTYPETRILIST, rw::PRIMTYPETRISTRIP, rw::PRIMTYPETRIFAN};
        if (!numVertices || type < RESAMP_POINTS || type > RESAMP_TRIANGLE_FAN)
            return;
        SetVertices(texture, vertices, numVertices);
        rw::im2d::RenderPrimitive(types[type - RESAMP_POINTS], m_vertices.data(), (int32)numVertices);
    }

    bool SetState(int32_t state, uint32_t value) override
    {
        int32 rwState = GetRwState(state);
        if (rwState != -1)
            rw::SetRenderState(rwState, value);
        return rwState != -1;
    }

private:
    static rw::Raster* CreateRaster(const GuiImage& image, int32_t* width, int32_t* height)
    {
        if (width)
            *width = image.width;
        if (height)
            *height = image.height;
        return GuiCreateRaster(image, false);
    }

    void SetVertices(void* texture, const ReSAMPVertex* vertices, uint32 numVertices)
    {
        float offset = GuiPixelOffset();
        m_vertices.resize(numVertices);
        for (uint32 i = 0; i < numVertices; i++)
        {
            const ReSAMPVertex& v = vertices[i];
            GuiSetVertex(m_vertices[i], v.x + offset, v.y + offset, v.u, v.v, v.argb);
        }
        rw::SetRenderStatePtr(rw::TEXTURERASTER, texture);
    }

    struct SSavedState
    {
        uint32 states[SDL_arraysize(s_aStates)];
        void* pRaster;
    };
    std::vector<SSavedState> m_saved;
    std::vector<rw::RWDEVICE::Im2DVertex> m_vertices;
    // the plugins', without a texture too
    bool m_abSprites[NUM_SCRIPT_SPRITES] = {};
};

IInput* PluginApiGetInput()
{
    static CPluginInput s_input;
    return &s_input;
}

IRender* PluginApiGetRender()
{
    static CPluginRender s_render;
    return &s_render;
}
