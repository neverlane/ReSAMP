#pragma once

#include "../../Core/Templates/NetPool.h"
#include "../NetGame.h"

#pragma pack(push, 1)
// wire layout of ShowTextDraw (0.3.7)
// flag bits of TEXT_DRAW_TRANSMIT::byteFlags, explicit masks instead of compiler bitfields
#define TD_FLAG_BOX 0x01
#define TD_FLAG_LEFT 0x02
#define TD_FLAG_RIGHT 0x04
#define TD_FLAG_CENTER 0x08
#define TD_FLAG_PROPORTIONAL 0x10

struct TEXT_DRAW_TRANSMIT
{
    uint8_t byteFlags;
    float fLetterWidth;
    float fLetterHeight;
    uint32_t dwLetterColor;
    float fLineWidth;
    float fLineHeight;
    uint32_t dwBoxColor;
    uint8_t byteShadow;
    uint8_t byteOutline;
    uint32_t dwBackgroundColor;
    uint8_t byteStyle;
    uint8_t byteSelectable;
    float fX;
    float fY;
    int16_t wModelID;
    CVector vecRot;
    float fZoom;
    int16_t wColor1; // -1 is the model's own colour
    int16_t wColor2;
};
#pragma pack(pop)
static_assert(sizeof(TEXT_DRAW_TRANSMIT) == 63, "TEXT_DRAW_TRANSMIT wire size");

#define MAX_TEXT_DRAW_LINE 800

class CTextDraw;
struct TextDrawTransmit;

// ids 0..2047 global, 2048..2303 per-player
#define MAX_TEXT_DRAWS_TOTAL (MAX_TEXT_DRAWS + MAX_PLAYER_TEXT_DRAWS)

class CTextDrawPool : public CNetPool<CTextDraw*, MAX_TEXT_DRAWS_TOTAL>
{
public:
    CTextDrawPool();
    ~CTextDrawPool();

    void Delete(uint16 id);
    CTextDraw* Create(uint16 id, const TextDrawTransmit* info, const char* text);
    void Draw();
    void PrepareModelPreviews();
    void OnLostDevice();

    CTextDraw* GetAt(uint16 id)
    {
        return GetSlotState(id) ? m_aSlots[id] : nullptr;
    }
};
