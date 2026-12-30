#pragma once

#include "../../Core/Templates/NetPool.h"
#include "../NetGame.h"

class CTextDraw;
struct TextDrawTransmit;

#define MAX_TEXT_DRAWS_TOTAL (MAX_TEXT_DRAWS + MAX_PLAYER_TEXT_DRAWS)            // ids 0..2047 global, 2048..2303 per-player

class CTextDrawPool : public CNetPool<CTextDraw*, MAX_TEXT_DRAWS_TOTAL>
{
public:
    CTextDrawPool();
    ~CTextDrawPool();

    void Delete(uint16 id);
    CTextDraw* Create(uint16 id, const TextDrawTransmit* info, const char* text);
    void Draw();
    void PrepareModelPreviews();
    void RefreshCustomModels();            // the server's models came, what shows them is made again
    void OnLostDevice();

    CTextDraw* GetAt(uint16 id)
    {
        return GetSlotState(id) ? m_aSlots[id] : nullptr;
    }
};
