#pragma once

// gui primitives drawn through the game's 2d path, the widgets live in DXUTGui.h

#include "../WinTypes.h"

#include <string>
#include <vector>

class CGuiFont;

// client settings samp kept in sa-mp.cfg
struct GuiSettings
{
    int fontSize;   // -3..5 step, added twice to the base height
    int fontWeight; // 0 bold, 1 normal
    char fontFace[64];
    int pageSize;
    bool timestamps;
    bool directMode;
    int chatMode;
};
extern GuiSettings g_guiSettings;

int GuiScreenWidth();
int GuiScreenHeight();

void GuiDrawRect(float x, float y, float w, float h, uint32 argb);
// optimisation: many GuiDrawRects in one draw, the same pixels in the same order
struct GuiRect
{
    float x, y, w, h;
    uint32 argb;
};
void GuiDrawRects(const GuiRect* rects, int count);
void GuiDrawFrame(float x, float y, float w, float h, uint32 argb);
void GuiDrawTexture(rw::Texture* texture, float x, float y, float w, float h, uint32 argb, float u0 = 0.0f, float v0 = 0.0f, float u1 = 1.0f, float v1 = 1.0f);
// screen space vertex for rw im2d
void GuiSetVertex(rw::RWDEVICE::Im2DVertex& vertex, float x, float y, float u, float v, uint32 argb);

// a png, bmp or jpeg decoded to 0xAARRGGBB pixels
struct GuiImage
{
    int width, height;
    std::vector<uint32> pixels;
};
bool GuiLoadImage(const char* file, GuiImage& image);
bool GuiLoadImageFromMemory(const uint8* data, int size, GuiImage& image);
// an 0xAARRGGBB colour as the 32 bits a C8888 raster lock holds: rgba bytes on gl3, bgra on d3d9
uint32 GuiRasterPixel(uint32 argb);
// the locked row holding image row y: gl3 keeps rows bottom up and samples 1-v, d3d top down
int GuiRasterRow(int y, int height);
// added to whole pixel screen corners so texels land 1:1: d3d9's -0.5 half pixel, none on gl
float GuiPixelOffset();
// D3DXCreateTextureFromFileEx with default sizes: power of two, box filtered mip chain when mipmaps is set
rw::Raster* GuiCreateRaster(const GuiImage& image, bool mipmaps);

// world to screen, false when behind the camera
bool GuiWorldToScreen(const rw::V3d& world, float* sx, float* sy, float* depth = nullptr);

// the gui's mouse, once a frame: position from the system cursor, clicks and wheel from the window messages
struct GuiMouse
{
    float x, y;
    // samp's d3d cursor (ShowCursor), also gates the dialogs' mouse
    bool visible;
    bool left, leftPressed, leftReleased, leftDouble;
    // wheel notches this frame
    float wheel;
    uint32 lastClickTime;
};
extern GuiMouse g_guiMouse;

// samp's CGame::SetCursorMode: 0 game input, 1 keyboard off, 2 cursor with keyboard and camera off,
// 3 cursor with camera off, 4 camera off without cursor. back to 0 the input returns in GuiProcessInputEnabling
void GuiSetCursorMode(int mode, bool immediately);
int GuiGetCursorMode();
// samp's CGame::ProcessInputEnabling, every frame after the 2d stuff
void GuiProcessInputEnabling();
// samp's m_nInputEnableWaitFrames = 0 then ProcessInputEnabling
void GuiForceInputEnabling();
// samp's d3d ShowCursor
void GuiShowCursor(bool show);
// window mouse messages the frame's gui mouse is built from
void GuiMouseMessage(UINT message, WPARAM wparam, LPARAM lparam);
void GuiUpdateMouse();
// the system cursor in gui coordinates, and back
void GuiGetCursorPos(POINT* point);
void GuiSetMousePos(int x, int y);
// a mouse message's client coordinates in gui coordinates
POINT GuiMessagePoint(LPARAM lparam);
HWND GuiGetWindow();
// samp's hardware cursor: mouse.png in a 32x32 surface, hotspot 0,0
void GuiDrawCursor();
// an imgui frame has the system cursor instead of samp's this frame. False if it's hidden or another frame has it
bool GuiClaimCursor();
// the claimed cursor's imgui shape, -1 hides it
void GuiSetCursorShape(int shape);
void GuiReleaseCursor();
bool GuiMouseIn(float x, float y, float w, float h);
void GuiDrawTriangle(float x0, float y0, float x1, float y1, float x2, float y2, uint32 argb);

// the gui cursor is up, the mouse goes through windows messages
bool GuiCursorVisible();
