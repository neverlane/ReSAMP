#include "ScoreBoard.h"

#include "../../Core/Charset.h"
#include "../../Core/MemoryMgr.h"
#include "../../Core/Platform/platform.h"
#include "../../Network/LocalPlayer.h"
#include "../../Network/NetGame.h"
#include "../../Network/Pools/PlayerPool.h"
#include "../../Network/RemotePlayer.h"
#include "../DXUT/DXUTGui.h"
#include "../DXUT/FontRender.h"
#include "../Gui.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

CScoreBoard* pScoreBoard;

static void SwapRows(ScoreboardRow* first, ScoreboardRow* second)
{
    ScoreboardRow temporary = *first;
    *first = *second;
    *second = temporary;
}

CScoreBoard::CScoreBoard() : m_bToggle(FALSE), m_nPlayerCount(0), m_pDialog(nullptr), m_pList(nullptr), m_nSortMode(0), m_pClickProc(nullptr), m_pUpdateProc(nullptr)
{
    // samp picks the size once, from the resolution at startup
    if (GuiScreenWidth() <= 800)
    {
        m_fWidth = 640.0f;
        m_fHeight = 480.0f;
    }
    else
    {
        m_fWidth = 800.0f;
        m_fHeight = 600.0f;
    }
    m_fHeaderHeight = 60.0f;
    m_fIdWidthRatio = 0.085f;
    m_fScoreWidthRatio = 0.265625f;
    m_fNameWidthRatio = 0.4375f;
    Recalc();
}

CScoreBoard::~CScoreBoard() {}

void CScoreBoard::ResetDialogControls(CDXUTDialog* dialog)
{
    m_pDialog = dialog;
    if (!dialog)
        return;
    dialog->SetSize((int)m_fWidth, (int)m_fHeight);
    m_pList = new CDXUTListBox(dialog);
    dialog->AddControl(m_pList);
    m_pList->SetLocation(0, (int)m_fHeaderHeight);
    m_pList->SetSize((int)m_fWidth, (int)(m_fHeight - m_fHeaderHeight));
    m_pList->OnInit();
    m_pList->GetElement(0)->TextureColor.Init(0xc8ffffff, 0xc8808080, 0);
    m_pList->m_nColumnCount = 3;
    m_pList->m_nColumnWidth[0] = (int)(m_fIdWidthRatio * m_fWidth);
    m_pList->m_nColumnWidth[2] = (int)(m_fScoreWidthRatio * m_fWidth);
    m_pList->m_nColumnWidth[1] = (int)(m_fNameWidthRatio * m_fWidth);
    m_pList->SetEnabled(false);
    m_pList->SetVisible(false);
    Recalc();
}

void CScoreBoard::Recalc()
{
    m_fScale = 1.0f;
    m_fX = GuiScreenWidth() * 0.5f - m_fWidth * 0.5f;
    m_fY = GuiScreenHeight() * 0.5f - m_fHeight * 0.5f;
}

void CScoreBoard::GetRect(RECT* rect)
{
    rect->left = (int)m_fX;
    rect->right = rect->left + (int)m_fWidth;
    rect->top = (int)m_fY;
    rect->bottom = rect->top + (int)m_fHeight;
}

void CScoreBoard::Show(bool show)
{
    if (show)
        Enable();
    else
        Close(true);
}

void CScoreBoard::Enable()
{
    if (m_bToggle || !m_pDialog)
        return;
    m_pDialog->SetVisible(true);
    m_pList->SetEnabled(true);
    m_pList->UpdateRects();
    m_pList->SetVisible(true);
    // samp keeps the old count, a fresh one forces the list rebuild below
    UpdateList();
    // samp: mode 3, the cursor takes the mouse and the keyboard still moves the player
    GuiSetCursorMode(3, false);
    m_bToggle = TRUE;
    if (m_pUpdateProc)
        m_pUpdateProc();
}

void CScoreBoard::Close(bool restoreCursor)
{
    if (!m_bToggle || !m_pDialog)
        return;
    m_pDialog->SetVisible(false);
    m_pList->SetEnabled(false);
    m_pList->SetVisible(false);
    if (restoreCursor)
        GuiSetCursorMode(0, false);
    m_bToggle = FALSE;
}

void CScoreBoard::SendNotification()
{
    if (!m_bToggle || !m_pDialog)
        return;
    DXUTListBoxItem* item = m_pList->GetItem(m_pList->GetSelectedIndex(-1));
    if (item && m_pClickProc)
        m_pClickProc((uint16)atoi(item->strText), 0);
    Close(true);
}

void CScoreBoard::UpdateList()
{
    CPlayerPool* players = pNetGame ? pNetGame->GetPlayerPool() : nullptr;
    if (!players || !m_pDialog)
        return;
    int selected = m_pList->GetSelectedIndex(-1);
    CDXUTScrollBar* scroll = &m_pList->m_ScrollBar;
    int position = scroll->GetTrackPos();
    m_pList->RemoveAllItems();

    // the local player first, then every connected human like samp's GetCount(FALSE)
    ScoreboardRow* rows = (ScoreboardRow*)CMemoryMgr::Calloc(MAX_PLAYERS + 1, sizeof(ScoreboardRow), 0);
    if (!rows)
        return;
    uint16 localId = players->GetLocalPlayerID();
    Utf8Copy(rows[0].name, sizeof(rows[0].name), players->GetLocalPlayerName(), 28);
    rows[0].color = players->GetLocalPlayer() ? players->GetLocalPlayer()->GetPlayerColorAsARGB() : 0xffffffff;
    rows[0].score = players->GetLocalPlayerScore();
    rows[0].ping = players->GetLocalPlayerPing();
    rows[0].id = localId;
    int count = 1;
    for (int id = 0; id <= players->GetLastId() && id < MAX_PLAYERS; id++)
    {
        if (!players->GetSlotState((uint16)id) || id == localId || players->IsNPC((uint16)id))
            continue;
        ScoreboardRow* row = &rows[count++];
        CRemotePlayer* remote = players->GetAt((uint16)id);
        row->ping = players->GetPlayerPing((uint16)id);
        Utf8Copy(row->name, sizeof(row->name), players->GetPlayerName((uint16)id), 28);
        row->score = players->GetPlayerScore((uint16)id);
        row->color = remote ? remote->GetPlayerColorAsARGB() : 0xffffffff;
        row->id = id;
    }
    // samp bubble sorts the whole table, the local row included
    if (m_nSortMode == 1)
    {
        for (int last = count - 1; last > 0; last--)
            for (int i = 1; i <= last; i++)
                if (strcmp(rows[i].name, rows[i - 1].name) < 0)
                    SwapRows(rows + i - 1, rows + i);
    }
    else if (m_nSortMode == 2)
    {
        for (int last = count - 1; last > 0; last--)
            for (int i = 1; i <= last; i++)
                if (rows[i].score > rows[i - 1].score)
                    SwapRows(rows + i - 1, rows + i);
    }
    char text[256];
    for (int i = 0; i < count; i++)
    {
        ScoreboardRow* row = rows + i;
        snprintf(text, sizeof(text), "%u", row->id);
        m_pList->AddItem(text, (void*)(INT_PTR)row->id, row->color);
        if (m_pList->GetItem(i) && row->name[0])
        {
            m_pList->SetSubItemText(i, 0, row->name);
            snprintf(text, sizeof(text), "%d", row->score);
            m_pList->SetSubItemText(i, 1, text);
            snprintf(text, sizeof(text), "%u", row->ping);
            m_pList->SetSubItemText(i, 2, text);
        }
    }
    m_pList->SelectItem(selected >= 0 ? selected : -1);
    CMemoryMgr::Free(rows);
    scroll->SetTrackPos(position);
}

// samp's scoreboard dialog MsgProc: the list takes its keys, the caller ignores the result so the
// game keeps the keyboard (tab, escape and outside clicks are the window procedure's)
bool CScoreBoard::MsgProc(UINT message, WPARAM wparam, LPARAM lparam)
{
    if (!m_bToggle || !m_pDialog)
        return FALSE;
    return m_pDialog->MsgProc(DXUTGetHWND(), message, wparam, lparam) ? TRUE : FALSE;
}

void CScoreBoard::Draw()
{
    if (!m_bToggle)
        return;
    CPlayerPool* players = pNetGame ? pNetGame->GetPlayerPool() : nullptr;
    int count = 0;
    if (players)
    {
        for (int id = 0; id <= players->GetLastId() && id < MAX_PLAYERS; id++)
            if (players->GetSlotState((uint16)id) && !players->IsNPC((uint16)id))
                ++count;
        ++count;
        if (count != m_nPlayerCount)
        {
            m_nPlayerCount = count;
            UpdateList();
        }
        // RPC_UpdateScoresPingsIPs, rate limited by the netcode
        if (m_pUpdateProc)
            m_pUpdateProc();
    }
    if (m_pDialog)
    {
        int screenWidth = GuiScreenWidth(), screenHeight = GuiScreenHeight();
        if (screenWidth > 0 && screenHeight > 0)
            m_pDialog->SetLocation(screenWidth / 2 - (int)m_fWidth / 2, screenHeight / 2 - (int)m_fHeight / 2);
        m_pDialog->OnRender(10.0f);
    }
    char counter[64];
    snprintf(counter, sizeof(counter), "Players: %d", count);
    RECT host = {(LONG)(m_fX + 5.0f), (LONG)(m_fY + 5.0f), (LONG)(m_fX + m_fWidth), (LONG)(m_fHeaderHeight + m_fY)};
    pDefaultFont->DrawLittleText(pNetGame ? pNetGame->GetHostName() : "", host, DT_NOCLIP | DT_SINGLELINE, 0xffbebebe, true);
    FontSize size = pDefaultFont->GetLittleTextScreenSize("Players: 10000", 0);
    RECT total = {(LONG)((m_fWidth - size.cx) + m_fX), host.top, (LONG)(m_fX + m_fWidth), host.bottom};
    pDefaultFont->DrawLittleText(counter, total, DT_NOCLIP | DT_SINGLELINE, 0xffbebebe, true);

    LONG left = (LONG)(m_fScale * 10.0f + m_fX);
    LONG right = (LONG)(m_fScale * 56.0f + m_fX);
    LONG header = (LONG)m_fHeaderHeight;
    LONG top = (LONG)((float)(header - pDefaultFont->m_nLittleFontHeight - 3) + m_fY);
    LONG bottom = (LONG)((float)header + m_fY);
    RECT column = {left, top, right, bottom};
    pDefaultFont->DrawLittleText("id", column, DT_NOCLIP | DT_SINGLELINE, 0xff95b0d0, true);
    LONG advance = (LONG)(m_fIdWidthRatio * m_fWidth);
    column.left += advance;
    column.right += advance;
    pDefaultFont->DrawLittleText("name", column, DT_NOCLIP | DT_SINGLELINE, 0xff95b0d0, true);
    advance = (LONG)(m_fNameWidthRatio * m_fWidth);
    column.left += advance;
    column.right += advance;
    pDefaultFont->DrawLittleText("score", column, DT_NOCLIP | DT_SINGLELINE, 0xff95b0d0, true);
    advance = (LONG)(m_fScoreWidthRatio * m_fWidth);
    column.left += advance;
    column.right += advance;
    pDefaultFont->DrawLittleText("ping", column, DT_NOCLIP | DT_SINGLELINE, 0xff95b0d0, true);
}
