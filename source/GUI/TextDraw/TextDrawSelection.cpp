#include "TextDrawSelection.h"

#include "../../FrontEnd/Hud.h"
#include "../../Network/NetGame.h"
#include "../../Network/Pools/TextDrawPool.h"
#include "../DXUT/GuiBase.h"
#include "../Windows/CmdWindow.h"
#include "TextDraw.h"

CTextDrawSelection* pTextDrawSelection;

CTextDrawSelection::CTextDrawSelection() : m_bEnabled(FALSE), m_wHoveredId(0xffff), m_dwHoverColor(0xffffffff), m_pClickProc(nullptr) {}

void CTextDrawSelection::Enable(uint32 color)
{
    m_bEnabled = TRUE;
    // keep the CRGBA byte order the textdraws use
    m_dwHoverColor = ((color & 0xff) << 24) | ((color & 0xff00) << 8) | ((color & 0xff0000) >> 8) | ((color & 0xff000000) >> 24);
    m_wHoveredId = 0xffff;
}

void CTextDrawSelection::Disable()
{
    m_bEnabled = FALSE;
    GuiSetCursorMode(0, false);
    if (pCmdWindow && pCmdWindow->IsActive())
    {
        pCmdWindow->Close();
        pCmdWindow->Open();
    }
    m_wHoveredId = 0xffff;
    SendNotification();
    ResetTextDraws();
}

void CTextDrawSelection::ResetTextDraws()
{
    CTextDrawPool* pool = pNetGame ? pNetGame->GetTextDrawPool() : nullptr;
    if (!pool)
        return;
    for (int id = 0; id != MAX_TEXT_DRAWS_TOTAL; id++)
    {
        CTextDraw* textDraw = pool->GetAt((uint16)id);
        if (!textDraw)
            continue;
        textDraw->data.hovered = 0;
        textDraw->data.hoverColor = 0;
    }
}

void CTextDrawSelection::UpdateHovered()
{
    // samp reads the system cursor here
    POINT point;
    GuiGetCursorPos(&point);
    CTextDrawPool* pool = pNetGame ? pNetGame->GetTextDrawPool() : nullptr;
    if (!pool)
        return;
    m_wHoveredId = 0xffff;
    for (int id = 0; id != MAX_TEXT_DRAWS_TOTAL; id++)
    {
        CTextDraw* textDraw = pool->GetAt((uint16)id);
        if (!textDraw)
            continue;
        textDraw->data.hovered = 0;
        textDraw->data.hoverColor = 0;
        // the rect the last DrawText or DrawTexture left
        if (!textDraw->data.format.selectable || !textDraw->data.hasSelectableRect)
            continue;
        // PtInRect's: the right and bottom edges are outside
        const RECT& rect = textDraw->data.selectableRect;
        if (point.x < rect.left || point.x >= rect.right || point.y < rect.top || point.y >= rect.bottom)
            continue;
        m_wHoveredId = (uint16)id;
        textDraw->data.hovered = 1;
        textDraw->data.hoverColor = m_dwHoverColor;
    }
}

void CTextDrawSelection::SendNotification()
{
    if (m_pClickProc)
        m_pClickProc(m_wHoveredId);
}

// escape (WM_CHAR) is the window procedure's
bool CTextDrawSelection::MsgProc(UINT message, WPARAM wparam, LPARAM lparam)
{
    if (m_bEnabled && message == WM_LBUTTONUP)
    {
        if (m_wHoveredId != 0xffff)
            SendNotification();
        return TRUE;
    }
    return FALSE;
}

void CTextDrawSelection::Process()
{
    if (!m_bEnabled)
        return;
    GuiSetCursorMode(2, false);
    UpdateHovered();
}
