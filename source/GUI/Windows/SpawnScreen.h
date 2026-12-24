#pragma once

#include "../WinTypes.h"

class CDXUTDialog;

enum
{
    SPAWN_BUTTON_PREV = 0,
    SPAWN_BUTTON_NEXT = 1,
    SPAWN_BUTTON_SPAWN = 2
};

// class selection input, handled by the local player's class selection in the netcode
typedef void (*SpawnScreenButtonProc)(int button);

// samp's spawn dialog (gui.cpp's second dialog): 310x40, << >> Spawn
class CSpawnScreen
{
public:
    bool m_bEnabled;
    CDXUTDialog* m_pDialog;
    SpawnScreenButtonProc m_pButtonProc;

    CSpawnScreen();
    ~CSpawnScreen();

    void ResetDialogControls(CDXUTDialog* dialog);
    void Show(bool show);
    bool IsVisible()
    {
        return m_bEnabled;
    }
    bool MsgProc(UINT message, WPARAM wparam, LPARAM lparam);
    // the dialog is drawn by the gui, kept for callers
    void Draw() {}
    void SetButtonHandler(SpawnScreenButtonProc proc)
    {
        m_pButtonProc = proc;
    }
    // samp's ClientGuiSpawnEvent
    void OnButton(int id);
};

extern CSpawnScreen* pSpawnScreen;
