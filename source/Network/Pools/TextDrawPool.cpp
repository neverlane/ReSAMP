#include "TextDrawPool.h"

#include "../../GUI/Gui.h"

// ShowTextDraw is read as TEXT_DRAW_TRANSMIT and handed to CTextDraw as TextDrawTransmit, field for field
VALIDATE_SIZE(TextDrawTransmit, 63);

CTextDrawPool::CTextDrawPool()
{
    GameInitializeTextDrawTextures();
}

void CTextDrawPool::Delete(uint16 id)
{
    CTextDraw* draw = GetAt(id);
    if (!draw)
        return;
    delete draw;
    FreeSlot(id);
}

CTextDrawPool::~CTextDrawPool()
{
    for (int i = 0; i < MAX_TEXT_DRAWS_TOTAL; ++i)
        Delete((uint16)i);
}

CTextDraw* CTextDrawPool::Create(uint16 id, const TextDrawTransmit* info, const char* text)
{
    // samp indexes unchecked
    if (id >= MAX_TEXT_DRAWS_TOTAL)
        return nullptr;
    if (GetSlotState(id))
        Delete(id);
    CTextDraw* draw = new CTextDraw(info, text);
    *TakeSlot(id) = draw;
    return draw;
}

void CTextDrawPool::Draw()
{
    // no textdraws under the scoreboard
    if (pScoreBoard && pScoreBoard->m_bToggle)
        return;
    for (int i = 0; i <= GetLastId(); ++i)
        if (CTextDraw* draw = GetAt((uint16)i))
            draw->Draw();
}

void CTextDrawPool::PrepareModelPreviews()
{
    for (int i = 0; i <= GetLastId(); i++)
        if (CTextDraw* draw = GetAt((uint16)i))
            draw->PrepareModelPreview();
}

void CTextDrawPool::RefreshCustomModels()
{
    for (int i = 0; i <= GetLastId(); i++)
        if (CTextDraw* draw = GetAt((uint16)i))
            draw->RefreshCustomModel();
}

void CTextDrawPool::OnLostDevice()
{
    for (int i = 0; i <= GetLastId(); i++)
        if (CTextDraw* draw = GetAt((uint16)i))
            draw->OnLostDevice();
}
