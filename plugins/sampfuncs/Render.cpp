// drawing: what the commands draw goes in a queue, drawn over the gui at the frame's end as sf's present hook did
#include "SampFuncs.h"

#include <unordered_map>

#include <math.h>
#include <string.h>
#include <vector>

#define PI 3.14159265f

static IRender* g_render;
static IGui* g_gui;

enum
{
    DRAW_BOX = 1,
    DRAW_TEXT,
    DRAW_LINE,
    DRAW_POLYGON,
    DRAW_TEXTURE,
    DRAW_BEGIN,
    DRAW_END,
    DRAW_VERTEX,
    DRAW_TEXTURE_COORDS,
    DRAW_COLOR,
    DRAW_BIND_TEXTURE,
    DRAW_RENDER_STATE
};

struct tDrawCommand
{
    int32 type;
    float x, y, w, h;
    // line width, rotation in radians
    float value;
    // border size, corners, primitive type, render state
    int32 count;
    uint32 color;
    // border colour, render state value
    uint32 color2;
    // font or texture
    uint32 handle;
    std::string text;
};

static std::vector<tDrawCommand> s_DrawCommands;

// sf's 0x2000 byte vertex buffer
#define MAX_PRIMITIVE_VERTICES 1024

static tDrawCommand& NewDrawCommand(int32 type)
{
    s_DrawCommands.emplace_back();
    tDrawCommand& command = s_DrawCommands.back();
    command.type = type;
    command.x = command.y = command.w = command.h = command.value = 0.0f;
    command.count = 0;
    command.color = command.color2 = 0;
    command.handle = 0;
    return command;
}

// fonts: sf's d3dfont, its handle an address with the line height where sf's struct has it

#define FONT_STRUCT_SIZE 0xE54
#define FONT_HEIGHT_OFFSET 0xE48

enum
{
    FONT_BOLD = 1,
    FONT_ITALIC = 2,
    FONT_BORDER = 4,
    FONT_SHADOW = 8
};

struct tFont
{
    void* pFont;
    uint32 flags;
};

static std::unordered_map<uint32, tFont*> s_Fonts;

static tFont* GetFont(uint32 handle)
{
    auto it = s_Fonts.find(handle);
    return it != s_Fonts.end() ? it->second : NULL;
}

static void FreeFont(uint32 handle)
{
    auto it = s_Fonts.find(handle);
    if (it == s_Fonts.end())
        return;
    g_gui->ReleaseFont(it->second->pFont);
    delete it->second;
    s_Fonts.erase(it);
    g_memory->Free(handle);
}

// textures: the handle has the image's size where sf's struct keeps d3dx's image info

#define TEXTURE_STRUCT_SIZE 0x13C
#define TEXTURE_WIDTH_OFFSET 8
#define TEXTURE_HEIGHT_OFFSET 0xC

struct tTexture
{
    void* pTexture;
    int32 width;
    int32 height;
};

static std::unordered_map<uint32, tTexture> s_Textures;

static const tTexture* GetTexture(uint32 handle)
{
    auto it = s_Textures.find(handle);
    return it != s_Textures.end() ? &it->second : NULL;
}

static uint32 NewTexture(void* pTexture, int32 width, int32 height)
{
    if (!pTexture)
        return 0;
    uint32 handle = g_memory->Allocate(TEXTURE_STRUCT_SIZE);
    if (!handle)
    {
        g_render->ReleaseTexture(pTexture);
        return 0;
    }
    s_Textures[handle] = {pTexture, width, height};
    WriteMemory(handle + TEXTURE_WIDTH_OFFSET, 4, (uint32)width);
    WriteMemory(handle + TEXTURE_HEIGHT_OFFSET, 4, (uint32)height);
    return handle;
}

static void FreeTexture(uint32 handle)
{
    auto it = s_Textures.find(handle);
    if (it == s_Textures.end())
        return;
    g_render->ReleaseTexture(it->second.pTexture);
    s_Textures.erase(it);
    g_memory->Free(handle);
}

// 0B68=6,render draw_line_point1 %1d% %2d% point2 %3d% %4d% width %5d% color %6d%
static int8 CmdDrawLine(CScript* pScript)
{
    tDrawCommand& command = NewDrawCommand(DRAW_LINE);
    command.x = (float)ReadInt(pScript);
    command.y = (float)ReadInt(pScript);
    command.w = (float)ReadInt(pScript);
    command.h = (float)ReadInt(pScript);
    command.value = (float)ReadInt(pScript);
    command.color = (uint32)ReadInt(pScript);
    return 0;
}

// 0B69=5,render draw_box_pos %1d% %2d% size %3d% %4d% color %5d%
// 0B6A=7,render draw_box_with_border_pos %1d% %2d% size %3d% %4d% color %5d% border_size %6d% border_color %7d%
static int8 CmdDrawBox(CScript* pScript)
{
    tDrawCommand& command = NewDrawCommand(DRAW_BOX);
    command.x = (float)ReadInt(pScript);
    command.y = (float)ReadInt(pScript);
    command.w = (float)ReadInt(pScript);
    command.h = (float)ReadInt(pScript);
    command.color = (uint32)ReadInt(pScript);
    if (g_scripts->GetCommand() == 0x0B6A)
    {
        command.count = ReadInt(pScript);
        command.color2 = (uint32)ReadInt(pScript);
    }
    return 0;
}

static void MeasureText(const tFont* pFont, const char* pText, int32* pWidth, int32* pHeight)
{
    g_gui->MeasureString(pFont->pFont, pText, pWidth, pHeight);
    if (pFont->flags & FONT_BORDER)
    {
        *pWidth += 2;
        *pHeight += 2;
    }
}

// 0B6B=3,render %3d% = font %1d% draw_text %2d% length
static int8 CmdGetTextWidth(CScript* pScript)
{
    const tFont* pFont = GetFont((uint32)ReadInt(pScript));
    std::string text = ToUtf8(ReadString(pScript).c_str());
    int32 width = 0, height = 0;
    if (pFont)
        MeasureText(pFont, text.c_str(), &width, &height);
    WriteInt(pScript, width);
    return 0;
}

// 0B6C=2,render %2d% = font %1d% draw_height
static int8 CmdGetFontHeight(CScript* pScript)
{
    const tFont* pFont = GetFont((uint32)ReadInt(pScript));
    int32 width = 0, height = 0;
    if (pFont)
        MeasureText(pFont, "A", &width, &height);
    WriteInt(pScript, height);
    return 0;
}

// 0B6D=4,render %4d% = create_font %1d% height %2d% flags %3d%
static int8 CmdCreateFont(CScript* pScript)
{
    std::string face = ToUtf8(ReadString(pScript).c_str());
    int32 height = ReadInt(pScript);
    uint32 flags = (uint32)ReadInt(pScript);
    // d3dfont's point size at 96 dpi
    void* pFont = g_gui->LoadFont(face.empty() ? "Arial" : face.c_str(), height * 96 / 72, flags & FONT_BOLD ? 700 : 400);
    uint32 handle = pFont ? g_memory->Allocate(FONT_STRUCT_SIZE) : 0;
    if (handle)
    {
        s_Fonts[handle] = new tFont{pFont, flags};
        int32 width, lineHeight;
        MeasureText(s_Fonts[handle], "A", &width, &lineHeight);
        float value = (float)lineHeight;
        uint32 bits;
        memcpy(&bits, &value, sizeof(bits));
        WriteMemory(handle + FONT_HEIGHT_OFFSET, 4, bits);
    }
    else if (pFont)
        g_gui->ReleaseFont(pFont);
    WriteInt(pScript, handle);
    return 0;
}

// 0B6E=1,render release_font %1d%
static int8 CmdReleaseFont(CScript* pScript)
{
    uint32 handle = (uint32)ReadInt(pScript);
    bool bResult = GetFont(handle) != NULL;
    FreeFont(handle);
    SetCondition(pScript, bResult);
    return 0;
}

// 0B6F=5,render font %1d% draw_text %2d% pos %3d% %4d% color %5d%
static int8 CmdDrawText(CScript* pScript)
{
    tDrawCommand& command = NewDrawCommand(DRAW_TEXT);
    command.handle = (uint32)ReadInt(pScript);
    command.text = ToUtf8(ReadString(pScript).c_str());
    command.x = (float)ReadInt(pScript);
    command.y = (float)ReadInt(pScript);
    command.color = (uint32)ReadInt(pScript);
    return 0;
}

// 0B70=7,render draw_polygon_pos %1d% %2d% size %3d% %4d% corners %5d% rotation %6d% color %7d%
static int8 CmdDrawPolygon(CScript* pScript)
{
    tDrawCommand& command = NewDrawCommand(DRAW_POLYGON);
    command.x = (float)ReadInt(pScript);
    command.y = (float)ReadInt(pScript);
    command.w = (float)ReadInt(pScript);
    command.h = (float)ReadInt(pScript);
    command.count = ReadInt(pScript);
    command.value = ReadFloat(pScript) * (PI / 180.0f);
    command.color = (uint32)ReadInt(pScript);
    return 0;
}

// 0B71=2,render %2d% = load_texture_from_file %1d%
static int8 CmdLoadTexture(CScript* pScript)
{
    std::string path = ReadString(pScript);
    int32 width = 0, height = 0;
    void* pTexture = path.empty() ? NULL : g_render->LoadTextureFile(path.c_str(), &width, &height);
    uint32 handle = NewTexture(pTexture, width, height);
    WriteInt(pScript, handle);
    SetCondition(pScript, handle != 0);
    return 0;
}

// 0C8C=3,render %3d% = load_texture_from_file_in_memory %1d% size %2d%
static int8 CmdLoadTextureFromMemory(CScript* pScript)
{
    uint32 address = (uint32)ReadInt(pScript);
    int32 size = ReadInt(pScript);
    const uint8* pData = size > 0 ? GetMemory(address, size) : NULL;
    int32 width = 0, height = 0;
    void* pTexture = pData ? g_render->LoadTexture(pData, size, &width, &height) : NULL;
    uint32 handle = NewTexture(pTexture, width, height);
    WriteInt(pScript, handle);
    SetCondition(pScript, handle != 0);
    return 0;
}

// 0B72=1,render release_texture %1d%
static int8 CmdReleaseTexture(CScript* pScript)
{
    uint32 handle = (uint32)ReadInt(pScript);
    bool bResult = GetTexture(handle) != NULL;
    FreeTexture(handle);
    SetCondition(pScript, bResult);
    return 0;
}

// 0B73=7,render draw_texture %1d% pos %2d% %3d% size %4d% %5d% rotation %6d% color %7d%
static int8 CmdDrawTexture(CScript* pScript)
{
    uint32 handle = (uint32)ReadInt(pScript);
    float x = (float)ReadInt(pScript);
    float y = (float)ReadInt(pScript);
    int32 w = ReadInt(pScript);
    int32 h = ReadInt(pScript);
    float rotation = ReadFloat(pScript);
    uint32 color = (uint32)ReadInt(pScript);
    const tTexture* pTexture = GetTexture(handle);
    if (!pTexture)
        return 0;
    tDrawCommand& command = NewDrawCommand(DRAW_TEXTURE);
    command.handle = handle;
    command.x = x;
    command.y = y;
    // 0 is the texture's own size
    command.w = (float)(w ? w : pTexture->width);
    command.h = (float)(h ? h : pTexture->height);
    command.value = rotation * (PI / 180.0f);
    command.color = color;
    return 0;
}

// 0C3B=1,render begin %1d%: d3d's primitive types, 1 points to 6 a triangle fan
static int8 CmdBegin(CScript* pScript)
{
    NewDrawCommand(DRAW_BEGIN).count = ReadInt(pScript);
    return 0;
}

// 0C3C=0,render end
static int8 CmdEnd(CScript* pScript)
{
    NewDrawCommand(DRAW_END);
    return 0;
}

// 0C3D=1,render color %1d%
static int8 CmdColor(CScript* pScript)
{
    NewDrawCommand(DRAW_COLOR).color = (uint32)ReadInt(pScript);
    return 0;
}

// 0C3E=2,render vertex %1d% %2d%
// 0C3F=2,render set_texture_coords %1d% %2d%
static int8 CmdVertex(CScript* pScript)
{
    tDrawCommand& command = NewDrawCommand(g_scripts->GetCommand() == 0x0C3E ? DRAW_VERTEX : DRAW_TEXTURE_COORDS);
    command.x = ReadFloat(pScript);
    command.y = ReadFloat(pScript);
    return 0;
}

// 0C40=1,render bind_texture %1d%
static int8 CmdBindTexture(CScript* pScript)
{
    uint32 handle = (uint32)ReadInt(pScript);
    if (handle)
        NewDrawCommand(DRAW_BIND_TEXTURE).handle = handle;
    SetCondition(pScript, handle != 0);
    return 0;
}

// 0C41=2,%2d% = get_texture_struct %1d%
// 0C42=2,%2d% = get_texture_sprite %1d%
// d3d's texture and sprite: the handle stands for both
static int8 CmdGetTextureObject(CScript* pScript)
{
    uint32 handle = (uint32)ReadInt(pScript);
    uint32 result = GetTexture(handle) ? handle : 0;
    WriteInt(pScript, result);
    SetCondition(pScript, result != 0);
    return 0;
}

// 0C43=3,get_texture_size %1d% %2d% %3d%
static int8 CmdGetTextureSize(CScript* pScript)
{
    const tTexture* pTexture = GetTexture((uint32)ReadInt(pScript));
    WriteInt(pScript, pTexture ? pTexture->width : 0);
    WriteInt(pScript, pTexture ? pTexture->height : 0);
    SetCondition(pScript, pTexture != NULL);
    return 0;
}

// 0C44=2,render set_render_state %1d% value %2d%
static int8 CmdSetRenderState(CScript* pScript)
{
    tDrawCommand& command = NewDrawCommand(DRAW_RENDER_STATE);
    command.count = ReadInt(pScript);
    command.color2 = (uint32)ReadInt(pScript);
    return 0;
}

// the queue's drawing

static void DrawVertices(eReSAMPPrimitive type, const ReSAMPVertex* pVertices, size_t count, void* pTexture)
{
    if (count)
        g_render->DrawPrimitive(type, pTexture, pVertices, (uint32)count);
}

static void DrawBox(float x, float y, float w, float h, uint32 color)
{
    ReSAMPVertex aVertices[4] = {{x, y, 0.0f, 0.0f, color}, {x + w, y, 0.0f, 0.0f, color}, {x, y + h, 0.0f, 0.0f, color}, {x + w, y + h, 0.0f, 0.0f, color}};
    DrawVertices(RESAMP_TRIANGLE_STRIP, aVertices, 4, NULL);
}

static void DrawFontText(const tFont* pFont, const std::string& text, int32 x, int32 y, uint32 color)
{
    uint32 black = color & 0xFF000000;
    if (pFont->flags & FONT_BORDER)
    {
        for (int32 dy = 0; dy <= 2; dy++)
        {
            for (int32 dx = 0; dx <= 2; dx++)
            {
                if (dx != 1 || dy != 1)
                    g_gui->DrawString(pFont->pFont, text.c_str(), x + dx, y + dy, black, false);
            }
        }
        x++;
        y++;
    }
    if (pFont->flags & FONT_SHADOW)
        g_gui->DrawString(pFont->pFont, text.c_str(), x + 1, y + 1, black, false);
    g_gui->DrawString(pFont->pFont, text.c_str(), x, y, color, true);
}

static void DrawTexture(const tDrawCommand& command)
{
    const tTexture* pTexture = GetTexture(command.handle);
    if (!pTexture)
        return;
    // rotated about its middle, as d3dx's sprite transform did
    float cx = command.x + command.w * 0.5f, cy = command.y + command.h * 0.5f;
    float c = cosf(command.value), s = sinf(command.value);
    float ax[4] = {-0.5f, 0.5f, -0.5f, 0.5f};
    float ay[4] = {-0.5f, -0.5f, 0.5f, 0.5f};
    ReSAMPVertex aVertices[4];
    for (int32 i = 0; i < 4; i++)
    {
        float px = ax[i] * command.w, py = ay[i] * command.h;
        aVertices[i] = {cx + px * c - py * s, cy + px * s + py * c, ax[i] + 0.5f, ay[i] + 0.5f, command.color};
    }
    DrawVertices(RESAMP_TRIANGLE_STRIP, aVertices, 4, pTexture->pTexture);
}

void RenderDraw()
{
    if (s_DrawCommands.empty())
        return;
    std::vector<ReSAMPVertex> vertices;
    bool bPrimitive = false;
    int32 primitiveType = 0;
    uint32 color = 0xFFFFFFFF;
    float u = 0.0f, v = 0.0f;
    void* pPrimitiveTexture = NULL;
    g_render->Begin();
    for (const tDrawCommand& command : s_DrawCommands)
    {
        switch (command.type)
        {
            case DRAW_BOX:
                if (command.count < 1)
                    DrawBox(command.x, command.y, command.w, command.h, command.color);
                else
                {
                    float b = (float)command.count;
                    DrawBox(command.x, command.y, command.w, b, command.color2);
                    DrawBox(command.x, command.y + command.h - b, command.w, b, command.color2);
                    DrawBox(command.x, command.y + b, b, command.h - b * 2.0f, command.color2);
                    DrawBox(command.x + command.w - b, command.y + b, b, command.h - b * 2.0f, command.color2);
                    DrawBox(command.x + b, command.y + b, command.w - b * 2.0f, command.h - b * 2.0f, command.color);
                }
                break;
            case DRAW_TEXT:
                if (tFont* pFont = GetFont(command.handle))
                    DrawFontText(pFont, command.text, (int32)command.x, (int32)command.y, command.color);
                break;
            case DRAW_LINE:
            {
                // a quad the width across the line
                float dx = command.w - command.x, dy = command.h - command.y;
                float length = sqrtf(dx * dx + dy * dy);
                if (length <= 0.0f)
                    break;
                float nx = -dy / length * command.value * 0.5f, ny = dx / length * command.value * 0.5f;
                ReSAMPVertex aVertices[4] = {{command.x + nx, command.y + ny, 0.0f, 0.0f, command.color},
                                             {command.w + nx, command.h + ny, 0.0f, 0.0f, command.color},
                                             {command.x - nx, command.y - ny, 0.0f, 0.0f, command.color},
                                             {command.w - nx, command.h - ny, 0.0f, 0.0f, command.color}};
                DrawVertices(RESAMP_TRIANGLE_STRIP, aVertices, 4, NULL);
                break;
            }
            case DRAW_POLYGON:
            {
                // a fan about the position, corners + 1 points round to close it
                if (command.count <= 0)
                    break;
                std::vector<ReSAMPVertex> fan;
                fan.push_back({command.x, command.y, 0.0f, 0.0f, command.color});
                float step = 2.0f * PI / command.count;
                for (int32 i = command.count; i >= 0 && (int32)fan.size() < MAX_PRIMITIVE_VERTICES; i--)
                {
                    float angle = i * step + command.value;
                    fan.push_back({command.x - cosf(angle) * command.w * 0.5f, command.y - sinf(angle) * command.h * 0.5f, 0.0f, 0.0f, command.color});
                }
                DrawVertices(RESAMP_TRIANGLE_FAN, fan.data(), fan.size(), NULL);
                break;
            }
            case DRAW_TEXTURE:
                DrawTexture(command);
                break;
            case DRAW_BEGIN:
                bPrimitive = command.count >= 1 && command.count <= 6;
                primitiveType = command.count;
                vertices.clear();
                break;
            case DRAW_END:
                if (bPrimitive)
                {
                    DrawVertices((eReSAMPPrimitive)primitiveType, vertices.data(), vertices.size(), pPrimitiveTexture);
                }
                bPrimitive = false;
                pPrimitiveTexture = NULL;
                vertices.clear();
                break;
            case DRAW_VERTEX:
                if (bPrimitive && vertices.size() < MAX_PRIMITIVE_VERTICES)
                    vertices.push_back({command.x, command.y, u, v, color});
                break;
            case DRAW_TEXTURE_COORDS:
                u = command.x;
                v = command.y;
                break;
            case DRAW_COLOR:
                color = command.color;
                break;
            case DRAW_BIND_TEXTURE:
                if (bPrimitive)
                {
                    const tTexture* pTexture = GetTexture(command.handle);
                    pPrimitiveTexture = pTexture ? pTexture->pTexture : NULL;
                }
                break;
            case DRAW_RENDER_STATE:
                g_render->SetState(command.count, command.color2);
                break;
        }
    }
    // the frame's states back, the cursor's drawn after
    g_render->End();
}

void RegisterRenderCommands()
{
    g_render = g_resamp->GetRender();
    g_gui = g_resamp->GetGui();
    static const tCommand s_aCommands[] = {
        {0x0B68, CmdDrawLine},
        {0x0B69, CmdDrawBox},
        {0x0B6A, CmdDrawBox},
        {0x0B6B, CmdGetTextWidth},
        {0x0B6C, CmdGetFontHeight},
        {0x0B6D, CmdCreateFont},
        {0x0B6E, CmdReleaseFont},
        {0x0B6F, CmdDrawText},
        {0x0B70, CmdDrawPolygon},
        {0x0B71, CmdLoadTexture},
        {0x0B72, CmdReleaseTexture},
        {0x0B73, CmdDrawTexture},
        {0x0C3B, CmdBegin},
        {0x0C3C, CmdEnd},
        {0x0C3D, CmdColor},
        {0x0C3E, CmdVertex},
        {0x0C3F, CmdVertex},
        {0x0C40, CmdBindTexture},
        {0x0C41, CmdGetTextureObject},
        {0x0C42, CmdGetTextureObject},
        {0x0C43, CmdGetTextureSize},
        {0x0C44, CmdSetRenderState},
        {0x0C8C, CmdLoadTextureFromMemory},
    };
    RegisterCommands(s_aCommands);
}

void RenderClear()
{
    s_DrawCommands.clear();
}

void RenderStop()
{
    s_DrawCommands.clear();
    while (!s_Fonts.empty())
        FreeFont(s_Fonts.begin()->first);
    while (!s_Textures.empty())
        FreeTexture(s_Textures.begin()->first);
}
