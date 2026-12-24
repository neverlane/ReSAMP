#include "GuiBase.h"

#include "../../App/App.h"
#include "../../App/Skeleton.h"
#include "../../Core/Archive/ArchiveFiles.h"
#include "../../Core/FileMgr.h"
#include "../../Core/Maths/Rect.h"
#include "../../Core/Platform/platform.h"
#include "../../Peds/Input/Pad.h"
#include "../../Renderer/Sprite.h"
#include "../../Renderer/Sprite2d.h"
#include "../Menu/ImGuiMenu.h"
#include "FontRender.h"

#include <SDL3/SDL.h>
#include <stb/stb_image.h>

#include <stdio.h>
#include <string.h>

GuiSettings g_guiSettings = {0, 0, "Arial", 10, false, false, 2};
GuiMouse g_guiMouse;
static int s_cursorMode;
static int s_inputEnableWaitFrames;

int GuiScreenWidth()
{
    return RsGlobal.screenWidth;
}

int GuiScreenHeight()
{
    return RsGlobal.screenHeight;
}

void GuiDrawRect(float x, float y, float w, float h, uint32 argb)
{
    CRGBA color((argb >> 16) & 0xff, (argb >> 8) & 0xff, argb & 0xff, argb >> 24);
    CSprite2d::DrawRect(CRect(x, y, x + w, y + h), color);
    // DrawRect leaves vertex alpha off, the rest of the gui relies on it
    rw::SetRenderState(rw::VERTEXALPHA, TRUE);
}

void GuiDrawRects(const GuiRect* rects, int count)
{
    // DrawRect's triangles (its fan as a list), vertex alpha only when one isn't opaque: blending an opaque one is a copy
    const int batch = 256;
    static rw::RWDEVICE::Im2DVertex verts[batch * 6];
    bool alpha = false;
    for (int i = 0; i < count; i++)
        alpha |= (rects[i].argb >> 24) != 0xff;
    rw::SetRenderStatePtr(rw::TEXTURERASTER, nullptr);
    rw::SetRenderState(rw::VERTEXALPHA, alpha);
    int n = 0;
    for (int i = 0; i < count; i++)
    {
        const GuiRect& r = rects[i];
        float x0 = r.x, y0 = r.y, x1 = r.x + r.w, y1 = r.y + r.h;
        GuiSetVertex(verts[n + 0], x0, y0, 0.0f, 0.0f, r.argb);
        GuiSetVertex(verts[n + 1], x1, y0, 0.0f, 0.0f, r.argb);
        GuiSetVertex(verts[n + 2], x1, y1, 0.0f, 0.0f, r.argb);
        verts[n + 3] = verts[n + 0];
        verts[n + 4] = verts[n + 2];
        GuiSetVertex(verts[n + 5], x0, y1, 0.0f, 0.0f, r.argb);
        n += 6;
        if (n == batch * 6 || i + 1 == count)
        {
            rw::im2d::RenderPrimitive(rw::PRIMTYPETRILIST, verts, n);
            n = 0;
        }
    }
    rw::SetRenderState(rw::VERTEXALPHA, TRUE);
}

void GuiDrawFrame(float x, float y, float w, float h, uint32 argb)
{
    GuiDrawRect(x, y, w, 1, argb);
    GuiDrawRect(x, y + h - 1, w, 1, argb);
    GuiDrawRect(x, y, 1, h, argb);
    GuiDrawRect(x + w - 1, y, 1, h, argb);
}

void GuiDrawTexture(rw::Texture* texture, float x, float y, float w, float h, uint32 argb, float u0, float v0, float u1, float v1)
{
    if (!texture)
        return;
    rw::RWDEVICE::Im2DVertex verts[4];
    float z = CSprite2d::NearScreenZ, rz = CSprite2d::RecipNearClip;
    float px[4] = {x, x + w, x + w, x};
    float py[4] = {y, y, y + h, y + h};
    float pu[4] = {u0, u1, u1, u0};
    float pv[4] = {v0, v0, v1, v1};
    for (int i = 0; i < 4; i++)
    {
        verts[i].setScreenX(px[i]);
        verts[i].setScreenY(py[i]);
        verts[i].setScreenZ(z);
        verts[i].setRecipCameraZ(rz);
        verts[i].setU(pu[i], rz);
        verts[i].setV(pv[i], rz);
        verts[i].setColor((argb >> 16) & 0xff, (argb >> 8) & 0xff, argb & 0xff, argb >> 24);
    }
    rw::SetRenderStatePtr(rw::TEXTURERASTER, texture->raster);
    rw::SetRenderState(rw::TEXTUREFILTER, rw::Texture::LINEAR);
    rw::SetRenderState(rw::VERTEXALPHA, TRUE);
    rw::im2d::RenderPrimitive(rw::PRIMTYPETRIFAN, verts, 4);
}

bool GuiWorldToScreen(const rw::V3d& world, float* sx, float* sy, float* depth)
{
    rw::V3d out;
    float w, h;
    if (!CSprite::CalcScreenCoors(world, &out, &w, &h, true, true))
        return false;
    *sx = out.x;
    *sy = out.y;
    if (depth)
        *depth = out.z;
    return true;
}

HWND GuiGetWindow()
{
    return (HWND)PSGLOBAL(m_field0);
}

// the gui lays out in RsGlobal's screen size, samp in client pixels: the same unless they ever differ
static void GuiClientScale(float* sx, float* sy)
{
    int width = 0, height = 0;
    SDL_GetWindowSize(gWindow, &width, &height);
    *sx = width > 0 ? (float)GuiScreenWidth() / width : 1.0f;
    *sy = height > 0 ? (float)GuiScreenHeight() / height : 1.0f;
}

POINT GuiMessagePoint(LPARAM lparam)
{
    float sx, sy;
    GuiClientScale(&sx, &sy);
    POINT point = {(LONG)((short)LOWORD(lparam) * sx), (LONG)((short)HIWORD(lparam) * sy)};
    return point;
}

void GuiGetCursorPos(POINT* point)
{
    // the global position, as GetCursorPos's: the window's own is stale while the cursor is outside it
    float cursorX = 0.0f, cursorY = 0.0f;
    int windowX = 0, windowY = 0;
    SDL_GetGlobalMouseState(&cursorX, &cursorY);
    SDL_GetWindowPosition(gWindow, &windowX, &windowY);
    point->x = (LONG)cursorX - windowX;
    point->y = (LONG)cursorY - windowY;
    float sx, sy;
    GuiClientScale(&sx, &sy);
    point->x = (LONG)(point->x * sx);
    point->y = (LONG)(point->y * sy);
}

void GuiSetMousePos(int x, int y)
{
    float sx, sy;
    GuiClientScale(&sx, &sy);
    WarpMouse((float)(LONG)(x / sx), (float)(LONG)(y / sy));
}

void GuiShowCursor(bool show)
{
    // the exclusive mouse eats windows' mouse messages: the pad makes it again for the new state
    if (g_guiMouse.visible != show)
        DIReleaseMouse();
    g_guiMouse.visible = show;
}

bool GuiCursorVisible()
{
    return g_guiMouse.visible;
}

// samp: zeroes the mouse movement, CPad::ClearMouseHistory and maybe CPad::UpdatePads
static void GuiClearPadMouse(bool updatePads)
{
    CPad::NewMouseControllerState.m_AmountMoved.x = 0.0f;
    CPad::NewMouseControllerState.m_AmountMoved.y = 0.0f;
    CPad::GetPad(0)->ClearMouseHistory();
    if (updatePads)
        CPad::UpdatePads();
}

void GuiSetCursorMode(int mode, bool immediately)
{
    if (mode == 2)
    {
        // reapplied every call like samp's
        gbPadKeyboardDisabled = true;
        gbPadMouseDisabled = true;
        GuiClearPadMouse(true);
        gbMouseSetPosDisabled = true;
        GuiShowCursor(true);
        s_cursorMode = 2;
    }
    else if (mode == 1)
    {
        if (s_cursorMode != 1)
        {
            gbPadKeyboardDisabled = true;
            s_cursorMode = 1;
        }
    }
    else if (mode == 3)
    {
        if (s_cursorMode != 3)
        {
            gbPadMouseDisabled = true;
            GuiClearPadMouse(true);
            gbMouseSetPosDisabled = true;
            GuiShowCursor(true);
            s_cursorMode = 3;
        }
    }
    else if (mode == 4)
    {
        if (s_cursorMode != 4)
        {
            CPad::PCTempMouseControllerState.m_fWheelMoved = 0.0f;
            CPad::PCTempMouseControllerState.m_AmountMoved.x = 0.0f;
            CPad::PCTempMouseControllerState.m_AmountMoved.y = 0.0f;
            gbPadMousePointersDisabled = true;
            GuiClearPadMouse(true);
            gbMouseSetPosDisabled = true;
            s_cursorMode = 4;
        }
    }
    else if (mode == 0 && s_cursorMode != 0)
    {
        s_inputEnableWaitFrames = immediately ? 0 : 10;
        GuiShowCursor(false);
        s_cursorMode = 0;
    }
}

int GuiGetCursorMode()
{
    return s_cursorMode;
}

void GuiProcessInputEnabling()
{
    if (s_cursorMode != 0)
        return;
    if (s_inputEnableWaitFrames == 0)
    {
        gbPadKeyboardDisabled = false;
        gbPadMouseDisabled = false;
        gbPadMousePointersDisabled = false;
        // one read swallows what the mouse moved under the cursor
        GuiClearPadMouse(true);
        GuiClearPadMouse(false);
        gbMouseSetPosDisabled = false;
        GuiShowCursor(false);
        --s_inputEnableWaitFrames;
    }
    else if (s_inputEnableWaitFrames > 0)
        --s_inputEnableWaitFrames;
}

void GuiForceInputEnabling()
{
    s_inputEnableWaitFrames = 0;
    GuiProcessInputEnabling();
}

// left button and wheel messages since the last frame
static bool s_mouseDown, s_mouseUp, s_mouseDouble, s_mouseLeft;
static int s_mouseWheel;

void GuiMouseMessage(UINT message, WPARAM wparam, LPARAM lparam)
{
    switch (message)
    {
        case WM_LBUTTONDOWN:
            s_mouseDown = s_mouseLeft = true;
            break;
        case WM_LBUTTONDBLCLK:
            s_mouseDown = s_mouseDouble = s_mouseLeft = true;
            break;
        case WM_LBUTTONUP:
            s_mouseUp = true;
            s_mouseLeft = false;
            break;
        case WM_MOUSEWHEEL:
            // dxut's whole notches per message
            s_mouseWheel += (short)HIWORD(wparam) / WHEEL_DELTA;
            break;
    }
}

void GuiUpdateMouse()
{
    // optimisation: the position only for a cursor that's shown, the system's is a call into the kernel
    if (g_guiMouse.visible)
    {
        POINT point;
        GuiGetCursorPos(&point);
        if (point.x < 0)
            point.x = 0;
        if (point.y < 0)
            point.y = 0;
        if (point.x > GuiScreenWidth() - 1)
            point.x = GuiScreenWidth() - 1;
        if (point.y > GuiScreenHeight() - 1)
            point.y = GuiScreenHeight() - 1;
        g_guiMouse.x = (float)point.x;
        g_guiMouse.y = (float)point.y;
    }
    g_guiMouse.left = s_mouseLeft;
    g_guiMouse.leftPressed = s_mouseDown;
    g_guiMouse.leftDouble = s_mouseDouble;
    g_guiMouse.leftReleased = s_mouseUp;
    g_guiMouse.wheel = (float)s_mouseWheel;
    s_mouseDown = s_mouseUp = s_mouseDouble = false;
    s_mouseWheel = 0;
}

void GuiSetVertex(rw::RWDEVICE::Im2DVertex& vertex, float x, float y, float u, float v, uint32 argb)
{
    float rz = CSprite2d::RecipNearClip;
    vertex.setScreenX(x);
    vertex.setScreenY(y);
    vertex.setScreenZ(CSprite2d::NearScreenZ);
    vertex.setRecipCameraZ(rz);
    vertex.setU(u, rz);
    vertex.setV(v, rz);
    vertex.setColor((argb >> 16) & 0xff, (argb >> 8) & 0xff, argb & 0xff, argb >> 24);
}

// deviation: d3dx's file loader, here stb's (png, bmp, jpeg are what samp's files use)
bool GuiLoadImage(const char* file, GuiImage& image)
{
    // the archive first, as d3dx went through samp's file hook
    FILE* f = ArchiveFOpen(file, "rb");
    if (!f)
    {
        CFileMgr::LogOpenError(file);
        return false;
    }
    std::vector<uint8> data;
    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (size > 0)
    {
        data.resize(size);
        if (fread(data.data(), 1, size, f) != (size_t)size)
            data.clear();
    }
    fclose(f);
    if (data.empty())
        return false;
    return GuiLoadImageFromMemory(data.data(), (int)data.size(), image);
}

bool GuiLoadImageFromMemory(const uint8* data, int size, GuiImage& image)
{
    if (!data || size <= 0)
        return false;
    int w = 0, h = 0, channels = 0;
    uint8* pixels = stbi_load_from_memory(data, size, &w, &h, &channels, 4);
    if (!pixels)
        return false;
    image.width = w;
    image.height = h;
    image.pixels.resize(w * h);
    for (int i = 0; i < w * h; i++)
    {
        const uint8* c = pixels + i * 4;
        image.pixels[i] = ((uint32)c[3] << 24) | ((uint32)c[0] << 16) | ((uint32)c[1] << 8) | c[2];
    }
    stbi_image_free(pixels);
    return true;
}

uint32 GuiRasterPixel(uint32 argb)
{
    if (rw::platform == rw::PLATFORM_D3D8 || rw::platform == rw::PLATFORM_D3D9)
        return argb;
    return (argb & 0xff00ff00) | ((argb >> 16) & 0xff) | ((argb & 0xff) << 16);
}

int GuiRasterRow(int y, int height)
{
    if (rw::platform == rw::PLATFORM_D3D8 || rw::platform == rw::PLATFORM_D3D9)
        return y;
    return height - 1 - y;
}

float GuiPixelOffset()
{
    if (rw::platform == rw::PLATFORM_D3D8 || rw::platform == rw::PLATFORM_D3D9)
        return -0.5f;
    // deviation: gl's pixel centres are at +0.5, whole pixel corners already map texels 1:1
    return 0.0f;
}

static int GuiNextPow2(int v)
{
    int p = 1;
    while (p < v)
        p <<= 1;
    return p;
}

// d3dx triangle filter approximated with a bilinear stretch, only hit by non power of two files
static void GuiResample(const GuiImage& image, int w, int h, std::vector<uint32>& out)
{
    out.resize(w * h);
    for (int y = 0; y < h; y++)
    {
        float fy = (y + 0.5f) * image.height / h - 0.5f;
        int y0 = (int)floorf(fy);
        float ty = fy - y0;
        int ya = y0 < 0 ? 0 : (y0 >= image.height ? image.height - 1 : y0);
        int yb = y0 + 1 >= image.height ? image.height - 1 : (y0 + 1 < 0 ? 0 : y0 + 1);
        for (int x = 0; x < w; x++)
        {
            float fx = (x + 0.5f) * image.width / w - 0.5f;
            int x0 = (int)floorf(fx);
            float tx = fx - x0;
            int xa = x0 < 0 ? 0 : (x0 >= image.width ? image.width - 1 : x0);
            int xb = x0 + 1 >= image.width ? image.width - 1 : (x0 + 1 < 0 ? 0 : x0 + 1);
            uint32 c00 = image.pixels[ya * image.width + xa], c10 = image.pixels[ya * image.width + xb];
            uint32 c01 = image.pixels[yb * image.width + xa], c11 = image.pixels[yb * image.width + xb];
            uint32 result = 0;
            for (int shift = 0; shift < 32; shift += 8)
            {
                float a = (float)((c00 >> shift) & 0xff) * (1 - tx) + (float)((c10 >> shift) & 0xff) * tx;
                float b = (float)((c01 >> shift) & 0xff) * (1 - tx) + (float)((c11 >> shift) & 0xff) * tx;
                result |= (uint32)(a * (1 - ty) + b * ty + 0.5f) << shift;
            }
            out[y * w + x] = result;
        }
    }
}

rw::Raster* GuiCreateRaster(const GuiImage& image, bool mipmaps)
{
    if (image.width <= 0 || image.height <= 0)
        return nullptr;
    int w = GuiNextPow2(image.width), h = GuiNextPow2(image.height);
    std::vector<uint32> level;
    if (w == image.width && h == image.height)
        level = image.pixels;
    else
        GuiResample(image, w, h, level);
    rw::Raster* raster = rw::Raster::create(w, h, 32, rw::Raster::TEXTURE | rw::Raster::C8888 | (mipmaps ? rw::Raster::MIPMAP : 0));
    if (!raster)
        return nullptr;
    int levels = raster->getNumLevels();
    for (int i = 0; i < levels; i++)
    {
        uint8* pixels = raster->lock((uint8)i, rw::Raster::LOCKWRITE | rw::Raster::LOCKNOFETCH);
        if (pixels)
        {
            int stride = raster->stride;
            for (int y = 0; y < h; y++)
            {
                uint32* row = (uint32*)(pixels + GuiRasterRow(y, h) * stride);
                for (int x = 0; x < w; x++)
                    row[x] = GuiRasterPixel(level[y * w + x]);
            }
            raster->unlock(i);
        }
        if (i + 1 == levels)
            break;
        // D3DX_FILTER_BOX for the next level
        int nw = w > 1 ? w / 2 : 1, nh = h > 1 ? h / 2 : 1;
        std::vector<uint32> next(nw * nh);
        for (int y = 0; y < nh; y++)
            for (int x = 0; x < nw; x++)
            {
                int x0 = x * 2, y0 = y * 2;
                int x1 = x0 + 1 < w ? x0 + 1 : x0, y1 = y0 + 1 < h ? y0 + 1 : y0;
                uint32 c[4] = {level[y0 * w + x0], level[y0 * w + x1], level[y1 * w + x0], level[y1 * w + x1]};
                uint32 result = 0;
                for (int shift = 0; shift < 32; shift += 8)
                {
                    uint32 sum = 2;
                    for (int k = 0; k < 4; k++)
                        sum += (c[k] >> shift) & 0xff;
                    result |= (sum / 4) << shift;
                }
                next[y * nw + x] = result;
            }
        level.swap(next);
        w = nw;
        h = nh;
    }
    return raster;
}

static rw::Raster* s_cursorRaster;
static bool s_cursorLoaded;
static bool s_cursorClaimed;
static int s_cursorShape;
static bool s_systemCursorShown;

void GuiReleaseCursor()
{
    if (s_cursorRaster)
        s_cursorRaster->destroy();
    s_cursorRaster = nullptr;
    s_cursorLoaded = false;
}

bool GuiClaimCursor()
{
    if (!g_guiMouse.visible || s_cursorClaimed)
        return false;
    s_cursorClaimed = true;
    s_cursorShape = 0;
    return true;
}

void GuiSetCursorShape(int shape)
{
    s_cursorShape = shape;
}

// what imgui_impl_win32 did with SetCursor, the claimed frame's shape as the system cursor
static void GuiUpdateSystemCursor(bool bClaimed)
{
    // the imgui menu runs the cursor itself
    if (CImGuiMenu::IsOpen())
    {
        s_systemCursorShown = false;
        return;
    }
    static SDL_Cursor* s_cursors[9];
    static const SDL_SystemCursor systemCursors[] = {SDL_SYSTEM_CURSOR_DEFAULT,     SDL_SYSTEM_CURSOR_TEXT,      SDL_SYSTEM_CURSOR_MOVE,
                                                     SDL_SYSTEM_CURSOR_NS_RESIZE,   SDL_SYSTEM_CURSOR_EW_RESIZE, SDL_SYSTEM_CURSOR_NESW_RESIZE,
                                                     SDL_SYSTEM_CURSOR_NWSE_RESIZE, SDL_SYSTEM_CURSOR_POINTER,   SDL_SYSTEM_CURSOR_NOT_ALLOWED};
    if (bClaimed && s_cursorShape >= 0 && SDL_GetKeyboardFocus())
    {
        int shape = s_cursorShape < 9 ? s_cursorShape : 0;
        if (!s_cursors[shape])
            s_cursors[shape] = SDL_CreateSystemCursor(systemCursors[shape]);
        SDL_SetCursor(s_cursors[shape]);
        SDL_ShowCursor();
        s_systemCursorShown = true;
    }
    else if (s_systemCursorShown)
    {
        SDL_HideCursor();
        s_systemCursorShown = false;
    }
}

void GuiDrawCursor()
{
    bool bClaimed = s_cursorClaimed;
    s_cursorClaimed = false;
    GuiUpdateSystemCursor(bClaimed);
    if (!g_guiMouse.visible || bClaimed)
        return;
    if (!s_cursorLoaded)
    {
        s_cursorLoaded = true;
        // D3DXLoadSurfaceFromFile into 32x32 with D3DX_FILTER_NONE: crops, pads with transparent black
        GuiImage file;
        if (GuiLoadImage("mouse.png", file))
        {
            GuiImage surface;
            surface.width = surface.height = 32;
            surface.pixels.assign(32 * 32, 0);
            for (int y = 0; y < 32 && y < file.height; y++)
                for (int x = 0; x < 32 && x < file.width; x++)
                    surface.pixels[y * 32 + x] = file.pixels[y * file.width + x];
            s_cursorRaster = GuiCreateRaster(surface, false);
        }
    }
    if (!s_cursorRaster)
        return;
    // hardware cursor, hotspot 0,0, drawn 1:1
    float x = (float)(int)g_guiMouse.x + GuiPixelOffset(), y = (float)(int)g_guiMouse.y + GuiPixelOffset();
    rw::RWDEVICE::Im2DVertex verts[4];
    GuiSetVertex(verts[0], x, y, 0.0f, 0.0f, 0xffffffff);
    GuiSetVertex(verts[1], x + 32, y, 1.0f, 0.0f, 0xffffffff);
    GuiSetVertex(verts[2], x + 32, y + 32, 1.0f, 1.0f, 0xffffffff);
    GuiSetVertex(verts[3], x, y + 32, 0.0f, 1.0f, 0xffffffff);
    rw::SetRenderStatePtr(rw::TEXTURERASTER, s_cursorRaster);
    rw::SetRenderState(rw::TEXTUREFILTER, rw::Texture::NEAREST);
    rw::SetRenderState(rw::TEXTUREADDRESS, rw::Texture::CLAMP);
    rw::SetRenderState(rw::VERTEXALPHA, TRUE);
    rw::SetRenderState(rw::SRCBLEND, rw::BLENDSRCALPHA);
    rw::SetRenderState(rw::DESTBLEND, rw::BLENDINVSRCALPHA);
    rw::im2d::RenderPrimitive(rw::PRIMTYPETRIFAN, verts, 4);
}

bool GuiMouseIn(float x, float y, float w, float h)
{
    return g_guiMouse.visible && g_guiMouse.x >= x && g_guiMouse.y >= y && g_guiMouse.x < x + w && g_guiMouse.y < y + h;
}

void GuiDrawTriangle(float x0, float y0, float x1, float y1, float x2, float y2, uint32 argb)
{
    CRGBA color((argb >> 16) & 0xff, (argb >> 8) & 0xff, argb & 0xff, argb >> 24);
    CSprite2d::Draw2DPolygon(x0, y0, x0, y0, x1, y1, x2, y2, color);
    rw::SetRenderState(rw::VERTEXALPHA, TRUE);
}
