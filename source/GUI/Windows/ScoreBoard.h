#pragma once

#include "../WinTypes.h"

class CDXUTDialog;
class CDXUTListBox;

typedef void (*ScoreBoardClickProc)(uint16 playerId, uint8 source);            // RPC_ClickPlayer and the periodic RPC_UpdateScoresPingsIPs request, set by the netcode
typedef void (*ScoreBoardUpdateProc)();

struct ScoreboardRow
{
    uint32 color;
    char name[28 * 4 + 1];            // utf-8, 28 characters
    uint32 id;
    int score;
    uint32 ping;
};

class CScoreBoard
{
public:
    bool m_bToggle;
    int m_nPlayerCount;
    float m_fX, m_fY, m_fScale, m_fWidth, m_fHeight, m_fHeaderHeight;
    float m_fIdWidthRatio, m_fScoreWidthRatio, m_fNameWidthRatio;
    CDXUTDialog* m_pDialog;
    CDXUTListBox* m_pList;
    int m_nSortMode;            // 0 id, 1 name, 2 score
    ScoreBoardClickProc m_pClickProc;
    ScoreBoardUpdateProc m_pUpdateProc;

    CScoreBoard();
    ~CScoreBoard();

    void ResetDialogControls(CDXUTDialog* dialog);
    void Show(bool show);
    void Enable();
    void Close(bool restoreCursor);
    void Recalc();
    void GetRect(RECT* rect);
    void UpdateList();
    void SendNotification();
    bool MsgProc(UINT message, WPARAM wparam, LPARAM lparam);            // the scoreboard's part of samp's wndproc while it is up, true when consumed
    void Draw();
};

typedef CScoreBoard CScoreboard;

extern CScoreBoard* pScoreBoard;
