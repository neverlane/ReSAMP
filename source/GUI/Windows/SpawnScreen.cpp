#include "SpawnScreen.h"

#include "../DXUT/DXUTGui.h"
#include "../Gui.h"

CSpawnScreen* pSpawnScreen;

enum
{
    ID_SPAWN = 4,
    ID_NEXT = 5,
    ID_PREV = 6
};

CSpawnScreen::CSpawnScreen() : m_bEnabled(FALSE), m_pDialog(nullptr), m_pButtonProc(nullptr) {}

CSpawnScreen::~CSpawnScreen() {}

void CSpawnScreen::ResetDialogControls(CDXUTDialog* dialog)
{
    m_pDialog = dialog;
    if (!dialog)
        return;
    dialog->AddButton(ID_PREV, "<<", 10, 5, 90, 30, 0, false);
    dialog->AddButton(ID_NEXT, ">>", 110, 5, 90, 30, 0, false);
    dialog->AddButton(ID_SPAWN, "Spawn", 210, 5, 90, 30, 0, false);
}

void CSpawnScreen::OnButton(int id)
{
    if (!m_pButtonProc)
        return;
    switch (id)
    {
        case ID_SPAWN:
            m_pButtonProc(SPAWN_BUTTON_SPAWN);
            break;
        case ID_NEXT:
            m_pButtonProc(SPAWN_BUTTON_NEXT);
            break;
        case ID_PREV:
            m_pButtonProc(SPAWN_BUTTON_PREV);
            break;
    }
}

// samp only flips the dialog's visibility, the class selection owns the cursor mode
void CSpawnScreen::Show(bool show)
{
    if (!m_pDialog)
        return;
    if (show && !m_bEnabled)
        Recalc();
    m_bEnabled = show;
    m_pDialog->SetVisible(show != FALSE);
}

// samp places it once, when the class selection starts: centred, 50 above the bottom
void CSpawnScreen::Recalc()
{
    if (m_pDialog)
        m_pDialog->SetLocation(GuiScreenWidth() / 2 - m_pDialog->GetWidth() / 2, GuiScreenHeight() - m_pDialog->GetHeight() - 50);
}

// samp's spawn dialog MsgProc, it has no keyboard input and the caller ignores the result
bool CSpawnScreen::MsgProc(UINT message, WPARAM wparam, LPARAM lparam)
{
    if (!m_pDialog || !m_pDialog->GetVisible())
        return FALSE;
    return m_pDialog->MsgProc(DXUTGetHWND(), message, wparam, lparam) ? TRUE : FALSE;
}
