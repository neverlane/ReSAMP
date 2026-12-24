#pragma once

#include "../WinTypes.h"

#include <stddef.h>

#define MAX_TEXT_DRAW_TEXTURES 200

#pragma pack(push, 1)
// wire layout of RPC_ShowTextDraw
struct TextDrawTransmit
{
    uint8 flags; // 1 box, 2 left, 4 right, 8 center, 16 proportional
    float letterWidth, letterHeight;
    uint32 letterColor;
    float lineWidth, lineHeight;
    uint32 boxColor;
    uint8 shadow, outline;
    uint32 backgroundColor;
    uint8 style, selectable;
    float x, y;
    short model;
    float rotation[3];
    float zoom;
    short vehicleColor1, vehicleColor2;
};

// colours are kept in CRGBA byte order, as sent
struct TextDrawData
{
    float letterWidth, letterHeight;
    uint32 letterColor;
    uint8 unknown0c, centered, box;
    float lineWidth, lineHeight;
    uint32 boxColor;
    uint8 proportional;
    uint32 backgroundColor;
    uint8 shadow, outline, alignLeft, alignRight;
    uint32 style;
    float x, y;
    uint8 unknown30[8];
    uint32 parameter1, parameter2;
    int textureSlot;
    uint8 selectable;
    short model;
    float rotation[3];
    float zoom;
    short vehicleColor1, vehicleColor2;
};

struct TextDrawState
{
    char text[801];
    char processedText[801];
    uint8 unknown642[801];
    TextDrawData format;
    uint8 unknown9be;
    uint8 hasSelectableRect, hasKeyCodes;
    RECT selectableRect;
    uint8 hovered;
    uint32 hoverColor;
};

class CTextDraw
{
public:
    TextDrawState data;

    CTextDraw(const TextDrawTransmit* info, const char* text);
    ~CTextDraw();

    void SetText(const char* text);
    void LoadTexture();
    void Draw();
    void PrepareModelPreview();
    void OnLostDevice();
    void DrawTexture();
    void DrawText();
};
#pragma pack(pop)

static_assert(sizeof(TextDrawTransmit) == 63, "TextDrawTransmit size");
static_assert(sizeof(TextDrawData) == 91, "TextDrawData size");
static_assert(offsetof(TextDrawData, textureSlot) == 0x40, "TextDrawData::textureSlot");
static_assert(offsetof(TextDrawState, format) == 0x963, "TextDrawState::format");
static_assert(offsetof(TextDrawState, hovered) == 0x9d1, "TextDrawState::hovered");
static_assert(sizeof(CTextDraw) == 0x9d6, "CTextDraw size");

// texture slots shared by style 4 sprites and style 5 previews, each a CSprite2d's texture
extern rw::Texture* g_textDrawTextures[MAX_TEXT_DRAW_TEXTURES];
extern uint32 g_textDrawTextureUsed[MAX_TEXT_DRAW_TEXTURES];

int GameAllocateTextDrawTexture();
void GameReleaseTextDrawTexture(int slot);
void GameDestroyTextDrawTexture(rw::Texture* texture);
bool GameInitializeTextDrawTextures();
