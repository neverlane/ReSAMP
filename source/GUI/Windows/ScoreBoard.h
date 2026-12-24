#pragma once

#include "../WinTypes.h"

class CDXUTDialog;
class CDXUTListBox;

// RPC_ClickPlayer and the periodic RPC_UpdateScoresPingsIPs request, set by the netcode
typedef void (*ScoreBoardClickProc)(uint16 playerId, uint8 source);
typedef void (*ScoreBoardUpdateProc)();

struct ScoreboardRow
{
    uint32 color;
    // utf-8, 28 characters
    char name[28 * 4 + 1];
    uint32 id;
    int score;
    uint32 ping;
};

// samp's CScoreboard: a list box on the shared scoreboard dialog, header text drawn on top
class CScoreBoard
{
public:
    bool m_bToggle;
    int m_nPlayerCount;
    float m_fX, m_fY, m_fScale, m_fWidth, m_fHeight, m_fHeaderHeight;
    float m_fIdWidthRatio, m_fScoreWidthRatio, m_fNameWidthRatio;
    CDXUTDialog* m_pDialog;
    CDXUTListBox* m_pList;
    int m_nSortMode; // 0 id, 1 name, 2 score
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
    // the scoreboard's part of samp's wndproc while it is up, true when consumed
    bool MsgProc(UINT message, WPARAM wparam, LPARAM lparam);
    void Draw();
};

// samp's class name
typedef CScoreBoard CScoreboard;

extern CScoreBoard* pScoreBoard;
