#pragma once

#include "../WinTypes.h"

// RPC_ClickTextDraw, 0xffff when the player cancels, set by the netcode
typedef void (*TextDrawClickProc)(uint16 textDrawId);

class CTextDrawSelection
{
public:
    bool m_bEnabled;
    uint16 m_wHoveredId;
    uint32 m_dwHoverColor;
    TextDrawClickProc m_pClickProc;

    CTextDrawSelection();

    // color is rgba as sent by SelectTextDraw
    void Enable(uint32 color);
    void Disable();
    bool IsActive()
    {
        return m_bEnabled;
    }
    void ResetTextDraws();
    void UpdateHovered();
    void SendNotification();
    bool MsgProc(UINT message, WPARAM wparam, LPARAM lparam);
    void Process();
    void SetClickHandler(TextDrawClickProc proc)
    {
        m_pClickProc = proc;
    }
};

extern CTextDrawSelection* pTextDrawSelection;
