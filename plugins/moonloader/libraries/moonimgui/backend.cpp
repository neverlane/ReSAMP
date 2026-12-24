// moonimgui's renderer on the game's im2d, as mimgui's: textures are the game's, the clip rectangles are cut on the cpu
#include "../../MoonPlugin.h"
#include "moonimgui.h"

#include <vector>

namespace moonimgui
{

struct Backend
{
    void* pFontTexture;
    uint64_t time;
};

static const char* GetClipboardText(void*)
{
    const char* text = g_resamp->GetInput()->GetClipboard();
    return text ? text : "";
}

static void SetClipboardText(void*, const char* text)
{
    g_resamp->GetInput()->SetClipboard(text);
}

Backend* BackendCreate()
{
    ImGuiIO& io = ImGui::GetIO();
    io.GetClipboardTextFn = GetClipboardText;
    io.SetClipboardTextFn = SetClipboardText;
    io.ClipboardUserData = nullptr;
    Backend* pBackend = new Backend{};
    pBackend->time = ClockNanoseconds();
    return pBackend;
}

void BackendInvalidateFonts(Backend* pBackend)
{
    if (!pBackend->pFontTexture)
        return;
    g_resamp->GetRender()->ReleaseTexture(pBackend->pFontTexture);
    pBackend->pFontTexture = nullptr;
    ImGui::GetIO().Fonts->TexID = nullptr;
}

void BackendDestroy(Backend* pBackend)
{
    BackendInvalidateFonts(pBackend);
    delete pBackend;
}

static void CreateFontsTexture(Backend* pBackend)
{
    BackendInvalidateFonts(pBackend);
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
    pBackend->pFontTexture = g_resamp->GetRender()->CreateTexture(width, height, argb.data());
    io.Fonts->TexID = pBackend->pFontTexture;
}

// the context that has the system cursor this frame
static ImGuiContext* s_pCursorContext;

void BackendNewFrame(Backend* pBackend)
{
    ImGuiIO& io = ImGui::GetIO();
    // a font added since the texture was made cleared the atlas' pixels
    if (!pBackend->pFontTexture || !io.Fonts->TexPixelsRGBA32 || io.Fonts->TexID != pBackend->pFontTexture)
        CreateFontsTexture(pBackend);

    IInput* pInput = g_resamp->GetInput();
    int32 width, height;
    g_resamp->GetRender()->GetScreenSize(&width, &height);
    io.DisplaySize = ImVec2((float)width, (float)height);
    uint64_t time = ClockNanoseconds();
    io.DeltaTime = (float)((double)(time - pBackend->time) / 1000000000.0);
    // imgui asserts on a zero step
    if (io.DeltaTime <= 0.0f)
        io.DeltaTime = 1.0f / 1000.0f;
    pBackend->time = time;

    uint32 modifiers = pInput->GetModifiers();
    io.KeyCtrl = (modifiers & RESAMP_MODIFIER_CTRL) != 0;
    io.KeyShift = (modifiers & RESAMP_MODIFIER_SHIFT) != 0;
    io.KeyAlt = (modifiers & RESAMP_MODIFIER_ALT) != 0;
    io.KeySuper = false;

    if (io.WantMoveMouse)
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

void BackendInputCharacter(unsigned int character)
{
    ImGuiIO& io = ImGui::GetIO();
    if (character < 0x80)
    {
        io.AddInputCharacter((ImWchar)character);
        return;
    }
    char ansi[2] = {(char)character, 0};
    char utf8[8];
    if (g_resamp->GetText()->ToUtf8(ansi, utf8, sizeof(utf8)))
        io.AddInputCharactersUTF8(utf8);
}

// a triangle's corner while it's cut to the clip rectangle
struct ClipVertex
{
    float x, y, u, v;
    float color[4];
};

static ClipVertex MakeClipVertex(const ImDrawVert& vertex)
{
    ClipVertex out;
    out.x = vertex.pos.x;
    out.y = vertex.pos.y;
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

void BackendRender(Backend* pBackend, ImDrawData* pData)
{
    if (s_pCursorContext && s_pCursorContext == ImGui::GetCurrentContext())
        g_resamp->GetInput()->SetCursorShape(ImGui::GetMouseCursor());
    if (!pData || !pData->Valid || pData->CmdListsCount == 0)
        return;

    IRender* pRender = g_resamp->GetRender();
    pRender->Begin();

    static std::vector<ReSAMPVertex> vertices;
    static std::vector<uint16> indices;
    static std::vector<ReSAMPVertex> clipped;

    for (int l = 0; l < pData->CmdListsCount; l++)
    {
        const ImDrawList* pList = pData->CmdLists[l];
        const ImDrawVert* pVertices = pList->VtxBuffer.Data;
        const ImDrawIdx* pIndices = pList->IdxBuffer.Data;
        vertices.resize(pList->VtxBuffer.Size);
        for (int i = 0; i < pList->VtxBuffer.Size; i++)
        {
            const ImDrawVert& v = pVertices[i];
            SetVertex(vertices[i], v.pos.x, v.pos.y, v.uv.x, v.uv.y, v.col);
        }

        const ImDrawIdx* pCmdIndices = pIndices;
        for (int c = 0; c < pList->CmdBuffer.Size; pCmdIndices += pList->CmdBuffer[c].ElemCount, c++)
        {
            const ImDrawCmd& cmd = pList->CmdBuffer[c];
            if (cmd.UserCallback)
            {
                cmd.UserCallback(pList, &cmd);
                continue;
            }
            float x0 = cmd.ClipRect.x, y0 = cmd.ClipRect.y, x1 = cmd.ClipRect.z, y1 = cmd.ClipRect.w;
            if (x1 <= x0 || y1 <= y0 || cmd.ElemCount == 0)
                continue;

            uint32 first = 0xffffffff, last = 0;
            for (unsigned int i = 0; i < cmd.ElemCount; i++)
            {
                first = pCmdIndices[i] < first ? pCmdIndices[i] : first;
                last = pCmdIndices[i] > last ? pCmdIndices[i] : last;
            }
            bool bInside = true;
            for (uint32 i = first; i <= last && bInside; i++)
            {
                float x = pVertices[i].pos.x, y = pVertices[i].pos.y;
                bInside = x >= x0 && x <= x1 && y >= y0 && y <= y1;
            }

            if (bInside)
            {
                indices.resize(cmd.ElemCount);
                for (unsigned int i = 0; i < cmd.ElemCount; i++)
                    indices[i] = (uint16)(pCmdIndices[i] - first);
                pRender->DrawTriangles(cmd.TextureId, &vertices[first], last - first + 1, indices.data(), cmd.ElemCount);
                continue;
            }

            clipped.clear();
            for (unsigned int i = 0; i + 2 < cmd.ElemCount; i += 3)
            {
                ClipVertex polygon[9], temp[9];
                for (int k = 0; k < 3; k++)
                    polygon[k] = MakeClipVertex(pVertices[pCmdIndices[i + k]]);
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

void* BackendCreateTextureFromMemory(const void* pData, size_t size)
{
    return pData ? g_resamp->GetRender()->LoadTexture(pData, (uint32)size) : nullptr;
}

void* BackendCreateTextureFromFile(const char* path)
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
    return BackendCreateTextureFromMemory(data.data(), data.size());
}

void BackendReleaseTexture(void* pTexture)
{
    g_resamp->GetRender()->ReleaseTexture(pTexture);
}

} // namespace moonimgui
