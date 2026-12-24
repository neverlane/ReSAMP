// mimgui's d3d9 and win32 back-ends under their names and signatures (what dx9.lua declares), on the game's im2d and
// window messages: textures are the game's, the device and the window handles are unused
#include "../../MoonPlugin.h"
#include <GUI/WinTypes.h>
#include "mimgui.h"

#include <vector>

using namespace mimgui;

#if defined(_WIN32)
#define MIMGUI_EXPORT extern "C" __declspec(dllexport)
#else
#define MIMGUI_EXPORT extern "C" __attribute__((visibility("default")))
#endif

#ifndef WM_MOUSEHWHEEL
#define WM_MOUSEHWHEEL 0x020E
#endif
#ifndef WM_XBUTTONDBLCLK
#define WM_XBUTTONDBLCLK 0x020D
#endif

// dx9.lua's ImGui_ImplDX9_Context, only ever a handle to the scripts
struct MimguiContext
{
    void* pFontTexture;
};

// win32.lua's WPARAM, LPARAM and LRESULT are 32 bits
MIMGUI_EXPORT bool ImGui_ImplWin32_Init(void* hwnd, int64_t* pTicksPerSecond, int64_t* pTime)
{
    *pTicksPerSecond = 1000000000;
    *pTime = (int64_t)ClockNanoseconds();

    ImGuiIO& io = ImGui::GetIO();
    io.BackendFlags |= ImGuiBackendFlags_HasSetMousePos;
    io.BackendPlatformName = "moonloader";
    io.KeyMap[ImGuiKey_Tab] = VK_TAB;
    io.KeyMap[ImGuiKey_LeftArrow] = VK_LEFT;
    io.KeyMap[ImGuiKey_RightArrow] = VK_RIGHT;
    io.KeyMap[ImGuiKey_UpArrow] = VK_UP;
    io.KeyMap[ImGuiKey_DownArrow] = VK_DOWN;
    io.KeyMap[ImGuiKey_PageUp] = VK_PRIOR;
    io.KeyMap[ImGuiKey_PageDown] = VK_NEXT;
    io.KeyMap[ImGuiKey_Home] = VK_HOME;
    io.KeyMap[ImGuiKey_End] = VK_END;
    io.KeyMap[ImGuiKey_Insert] = VK_INSERT;
    io.KeyMap[ImGuiKey_Delete] = VK_DELETE;
    io.KeyMap[ImGuiKey_Backspace] = VK_BACK;
    io.KeyMap[ImGuiKey_Space] = VK_SPACE;
    io.KeyMap[ImGuiKey_Enter] = VK_RETURN;
    io.KeyMap[ImGuiKey_Escape] = VK_ESCAPE;
    io.KeyMap[ImGuiKey_KeyPadEnter] = VK_RETURN;
    io.KeyMap[ImGuiKey_A] = 'A';
    io.KeyMap[ImGuiKey_C] = 'C';
    io.KeyMap[ImGuiKey_V] = 'V';
    io.KeyMap[ImGuiKey_X] = 'X';
    io.KeyMap[ImGuiKey_Y] = 'Y';
    io.KeyMap[ImGuiKey_Z] = 'Z';
    return true;
}

// the context that has the system cursor this frame
static ImGuiContext* s_pCursorContext;

MIMGUI_EXPORT void ImGui_ImplWin32_NewFrame(void* hwnd, int64_t ticksPerSecond, int64_t* pTime)
{
    ImGuiIO& io = ImGui::GetIO();
    IInput* pInput = g_resamp->GetInput();
    int32 width, height;
    g_resamp->GetRender()->GetScreenSize(&width, &height);
    io.DisplaySize = ImVec2((float)width, (float)height);

    int64_t time = (int64_t)ClockNanoseconds();
    io.DeltaTime = (float)(time - *pTime) / ticksPerSecond;
    // imgui asserts on a zero step
    if (io.DeltaTime <= 0.0f)
        io.DeltaTime = 1.0f / 1000.0f;
    *pTime = time;

    uint32 modifiers = pInput->GetModifiers();
    io.KeyCtrl = (modifiers & RESAMP_MODIFIER_CTRL) != 0;
    io.KeyShift = (modifiers & RESAMP_MODIFIER_SHIFT) != 0;
    io.KeyAlt = (modifiers & RESAMP_MODIFIER_ALT) != 0;
    io.KeySuper = false;

    if (io.WantSetMousePos)
        pInput->SetCursorPos((int)io.MousePos.x, (int)io.MousePos.y);
    // the system cursor in imgui's shapes over samp's, as the original's SetCursor
    if (pInput->ClaimCursor())
        s_pCursorContext = ImGui::GetCurrentContext();
    else if (s_pCursorContext == ImGui::GetCurrentContext())
        s_pCursorContext = nullptr;
    io.MousePos = ImVec2(-FLT_MAX, -FLT_MAX);
    if (g_resamp->GetRender()->IsFocused())
    {
        int32 x, y;
        pInput->GetCursorPos(&x, &y);
        io.MousePos = ImVec2((float)x, (float)y);
    }
}

// what win32.lua read from user32 and shcore: the window's display scale
MIMGUI_EXPORT float ImGui_ImplWin32_GetDpiScale(void* hwnd)
{
    return g_resamp->GetRender()->GetDisplayScale();
}

// what dx9.lua's MultiByteToWideChar did: a WM_CHAR byte, in the server's charset, as unicode
MIMGUI_EXPORT uint32_t ImGui_ImplWin32_CharToUnicode(uint32_t character)
{
    if (character < 0x80 || character > 0xFF)
        return character;
    char ansi[2] = {(char)character, 0};
    unsigned char utf8[8] = {};
    if (!g_resamp->GetText()->ToUtf8(ansi, (char*)utf8, sizeof(utf8)))
        return character;
    if (utf8[0] < 0x80)
        return utf8[0];
    if ((utf8[0] & 0xE0) == 0xC0)
        return ((utf8[0] & 0x1F) << 6) | (utf8[1] & 0x3F);
    if ((utf8[0] & 0xF0) == 0xE0)
        return ((utf8[0] & 0x0F) << 12) | ((utf8[1] & 0x3F) << 6) | (utf8[2] & 0x3F);
    return character;
}

MIMGUI_EXPORT int32_t ImGui_ImplWin32_WndProcHandler(void* hwnd, uint32_t msg, uint32_t wparam, int32_t lparam)
{
    if (!ImGui::GetCurrentContext())
        return 0;
    ImGuiIO& io = ImGui::GetIO();
    switch (msg)
    {
        case WM_LBUTTONDOWN:
        case WM_LBUTTONDBLCLK:
            io.MouseDown[0] = true;
            return 0;
        case WM_RBUTTONDOWN:
        case WM_RBUTTONDBLCLK:
            io.MouseDown[1] = true;
            return 0;
        case WM_MBUTTONDOWN:
        case WM_MBUTTONDBLCLK:
            io.MouseDown[2] = true;
            return 0;
        case WM_XBUTTONDOWN:
        case WM_XBUTTONDBLCLK:
            io.MouseDown[HIWORD(wparam) == XBUTTON1 ? 3 : 4] = true;
            return 0;
        case WM_LBUTTONUP:
            io.MouseDown[0] = false;
            return 0;
        case WM_RBUTTONUP:
            io.MouseDown[1] = false;
            return 0;
        case WM_MBUTTONUP:
            io.MouseDown[2] = false;
            return 0;
        case WM_XBUTTONUP:
            io.MouseDown[HIWORD(wparam) == XBUTTON1 ? 3 : 4] = false;
            return 0;
        case WM_MOUSEWHEEL:
            io.MouseWheel += (float)(int16_t)HIWORD(wparam) / (float)WHEEL_DELTA;
            return 0;
        case WM_MOUSEHWHEEL:
            io.MouseWheelH += (float)(int16_t)HIWORD(wparam) / (float)WHEEL_DELTA;
            return 0;
        case WM_KEYDOWN:
        case WM_SYSKEYDOWN:
            if (wparam < 256)
                io.KeysDown[wparam] = true;
            return 0;
        case WM_KEYUP:
        case WM_SYSKEYUP:
            if (wparam < 256)
                io.KeysDown[wparam] = false;
            return 0;
        case WM_CHAR:
            io.AddInputCharacter(wparam);
            return 0;
    }
    return 0;
}

MIMGUI_EXPORT MimguiContext* ImGui_ImplDX9_Init(void* device)
{
    ImGuiIO& io = ImGui::GetIO();
    io.BackendRendererName = "moonloader";
    return new MimguiContext{};
}

MIMGUI_EXPORT void ImGui_ImplDX9_InvalidateFontsTexture(MimguiContext* pContext)
{
    if (!pContext->pFontTexture)
        return;
    g_resamp->GetRender()->ReleaseTexture(pContext->pFontTexture);
    pContext->pFontTexture = nullptr;
    ImGui::GetIO().Fonts->TexID = nullptr;
}

MIMGUI_EXPORT void ImGui_ImplDX9_InvalidateDeviceObjects(MimguiContext* pContext)
{
    ImGui_ImplDX9_InvalidateFontsTexture(pContext);
}

MIMGUI_EXPORT void ImGui_ImplDX9_Shutdown(MimguiContext* pContext)
{
    ImGui_ImplDX9_InvalidateFontsTexture(pContext);
    delete pContext;
}

MIMGUI_EXPORT bool ImGui_ImplDX9_CreateFontsTexture(MimguiContext* pContext)
{
    ImGui_ImplDX9_InvalidateFontsTexture(pContext);
    ImGuiIO& io = ImGui::GetIO();
    unsigned char* pixels;
    int width, height;
    io.Fonts->GetTexDataAsRGBA32(&pixels, &width, &height);

    std::vector<uint32> argb((size_t)width * height);
    for (size_t i = 0; i < argb.size(); i++)
    {
        const unsigned char* p = &pixels[i * 4];
        argb[i] = ((uint32)p[3] << 24) | ((uint32)p[0] << 16) | ((uint32)p[1] << 8) | p[2];
    }
    pContext->pFontTexture = g_resamp->GetRender()->CreateTexture(width, height, argb.data());
    io.Fonts->TexID = pContext->pFontTexture;
    return pContext->pFontTexture != nullptr;
}

MIMGUI_EXPORT void ImGui_ImplDX9_NewFrame(MimguiContext* pContext)
{
    if (!pContext->pFontTexture)
        ImGui_ImplDX9_CreateFontsTexture(pContext);
}

// a triangle's corner while it's cut to the clip rectangle
struct ClipVertex
{
    float x, y, u, v;
    float color[4];
};

static ClipVertex MakeClipVertex(const ImDrawVert& vertex, const ImVec2& origin)
{
    ClipVertex out;
    out.x = vertex.pos.x - origin.x;
    out.y = vertex.pos.y - origin.y;
    out.u = vertex.uv.x;
    out.v = vertex.uv.y;
    for (int i = 0; i < 4; i++)
        out.color[i] = (float)((vertex.col >> (i * 8)) & 0xff);
    return out;
}

// one side of the rectangle (Sutherland-Hodgman): what lies past bound on the axis is cut off, the kept side's sign
static int ClipPolygon(const ClipVertex* in, int count, ClipVertex* out, int axis, float bound, float side)
{
    int n = 0;
    for (int i = 0; i < count; i++)
    {
        const ClipVertex& a = in[i];
        const ClipVertex& b = in[(i + 1) % count];
        float da = ((axis ? a.y : a.x) - bound) * side;
        float db = ((axis ? b.y : b.x) - bound) * side;
        if (da >= 0.0f)
            out[n++] = a;
        if ((da >= 0.0f) != (db >= 0.0f))
        {
            float t = da / (da - db);
            ClipVertex& c = out[n++];
            c.x = a.x + (b.x - a.x) * t;
            c.y = a.y + (b.y - a.y) * t;
            c.u = a.u + (b.u - a.u) * t;
            c.v = a.v + (b.v - a.v) * t;
            for (int k = 0; k < 4; k++)
                c.color[k] = a.color[k] + (b.color[k] - a.color[k]) * t;
        }
    }
    return n;
}

static void SetVertex(ReSAMPVertex& out, float x, float y, float u, float v, uint32 abgr)
{
    // imgui's colours are r in the low byte
    out = {x, y, u, v, (abgr & 0xff00ff00) | ((abgr & 0xff) << 16) | ((abgr >> 16) & 0xff)};
}

static uint32 ClipVertexColor(const ClipVertex& vertex)
{
    uint32 color = 0;
    for (int i = 0; i < 4; i++)
        color |= (uint32)(vertex.color[i] + 0.5f) << (i * 8);
    return color;
}

MIMGUI_EXPORT void ImGui_ImplDX9_RenderDrawData(MimguiContext* pContext, ImDrawData* pData)
{
    if (s_pCursorContext && s_pCursorContext == ImGui::GetCurrentContext())
        g_resamp->GetInput()->SetCursorShape(ImGui::GetMouseCursor());
    if (!pData || pData->DisplaySize.x <= 0.0f || pData->DisplaySize.y <= 0.0f)
        return;

    IRender* pRender = g_resamp->GetRender();
    pRender->Begin();

    // there's no scissor in im2d: what pokes out of a clip rectangle is cut on the cpu
    static std::vector<ReSAMPVertex> vertices;
    static std::vector<uint16> indices;
    static std::vector<ReSAMPVertex> clipped;
    const ImVec2 origin = pData->DisplayPos;

    for (int l = 0; l < pData->CmdListsCount; l++)
    {
        const ImDrawList* pList = pData->CmdLists[l];
        const ImDrawVert* pVertices = pList->VtxBuffer.Data;
        const ImDrawIdx* pIndices = pList->IdxBuffer.Data;
        vertices.resize(pList->VtxBuffer.Size);
        for (int i = 0; i < pList->VtxBuffer.Size; i++)
        {
            const ImDrawVert& v = pVertices[i];
            SetVertex(vertices[i], v.pos.x - origin.x, v.pos.y - origin.y, v.uv.x, v.uv.y, v.col);
        }

        for (int c = 0; c < pList->CmdBuffer.Size; c++)
        {
            const ImDrawCmd& cmd = pList->CmdBuffer[c];
            if (cmd.UserCallback)
            {
                if (cmd.UserCallback == ImDrawCallback_ResetRenderState)
                    pRender->ResetState();
                else
                    cmd.UserCallback(pList, &cmd);
                continue;
            }
            float x0 = cmd.ClipRect.x - origin.x, y0 = cmd.ClipRect.y - origin.y;
            float x1 = cmd.ClipRect.z - origin.x, y1 = cmd.ClipRect.w - origin.y;
            if (x1 <= x0 || y1 <= y0 || cmd.ElemCount == 0)
                continue;

            const ImDrawIdx* pCmdIndices = pIndices + cmd.IdxOffset;
            const ImDrawVert* pCmdVertices = pVertices + cmd.VtxOffset;
            uint32 first = 0xffffffff, last = 0;
            for (unsigned int i = 0; i < cmd.ElemCount; i++)
            {
                first = pCmdIndices[i] < first ? pCmdIndices[i] : first;
                last = pCmdIndices[i] > last ? pCmdIndices[i] : last;
            }
            bool bInside = true;
            for (uint32 i = first; i <= last && bInside; i++)
            {
                float x = pCmdVertices[i].pos.x - origin.x, y = pCmdVertices[i].pos.y - origin.y;
                bInside = x >= x0 && x <= x1 && y >= y0 && y <= y1;
            }

            if (bInside)
            {
                indices.resize(cmd.ElemCount);
                for (unsigned int i = 0; i < cmd.ElemCount; i++)
                    indices[i] = (uint16)(pCmdIndices[i] - first);
                pRender->DrawTriangles(cmd.TextureId, &vertices[cmd.VtxOffset + first], last - first + 1, indices.data(), cmd.ElemCount);
                continue;
            }

            clipped.clear();
            for (unsigned int i = 0; i + 2 < cmd.ElemCount; i += 3)
            {
                ClipVertex polygon[9], temp[9];
                for (int k = 0; k < 3; k++)
                    polygon[k] = MakeClipVertex(pCmdVertices[pCmdIndices[i + k]], origin);
                int n = 3;
                n = ClipPolygon(polygon, n, temp, 0, x0, 1.0f);
                n = ClipPolygon(temp, n, polygon, 0, x1, -1.0f);
                n = ClipPolygon(polygon, n, temp, 1, y0, 1.0f);
                n = ClipPolygon(temp, n, polygon, 1, y1, -1.0f);
                for (int k = 1; k + 1 < n; k++)
                {
                    const ClipVertex* fan[3] = {&polygon[0], &polygon[k], &polygon[k + 1]};
                    for (const ClipVertex* p : fan)
                    {
                        clipped.emplace_back();
                        SetVertex(clipped.back(), p->x, p->y, p->u, p->v, ClipVertexColor(*p));
                    }
                }
            }
            if (!clipped.empty())
                pRender->DrawTriangles(cmd.TextureId, clipped.data(), (uint32)clipped.size(), nullptr, 0);
        }
    }

    pRender->End();
}

MIMGUI_EXPORT void* ImGui_ImplDX9_CreateTextureFromFileInMemory(void* device, const void* pData, uint32_t size)
{
    return pData ? g_resamp->GetRender()->LoadTexture(pData, size) : nullptr;
}

MIMGUI_EXPORT void* ImGui_ImplDX9_CreateTextureFromFile(void* device, const char* path)
{
    // the disk's file, not the archive's
    FILE* f = path ? GameFOpen(path, "rb") : nullptr;
    if (!f)
        return nullptr;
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
        return nullptr;
    return ImGui_ImplDX9_CreateTextureFromFileInMemory(device, data.data(), (uint32_t)data.size());
}

MIMGUI_EXPORT void ImGui_ImplDX9_ReleaseTexture(void* pTexture)
{
    g_resamp->GetRender()->ReleaseTexture(pTexture);
}
