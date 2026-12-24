#include "CmdWindow.h"

#include "../ClientConfig.h"
#include "../DXUT/DXUTGui.h"
#include "../DXUT/FontRender.h"
#include "../Gui.h"
#include "ChatWindow.h"

#include <string.h>

CCmdWindow* pCmdWindow;

CCmdWindow::CCmdWindow()
{
    m_bEnabled = FALSE;
    m_pGameUi = nullptr;
    m_pEditbox = nullptr;
    m_nCommandCount = 0;
    m_nTotalRecall = 0;
    m_nCurrentRecall = -1;
    m_pDefaultCommand = nullptr;
    m_pSendCommand = nullptr;
    m_pCommandHook = nullptr;
    memset(m_szRecallBuffer, 0, sizeof(m_szRecallBuffer));
    memset(m_szInput, 0, sizeof(m_szInput));
    memset(m_szCurrentBuffer, 0, sizeof(m_szCurrentBuffer));
}

CCmdWindow::~CCmdWindow() {}

void CCmdWindow::ResetDialogControls(CDXUTDialog* dialog)
{
    m_pGameUi = dialog;
    if (!dialog)
        return;
    dialog->AddIMEEditBox(1, "", 10, 175, 570, 40, true, &m_pEditbox);
    if (g_pConfig && g_pConfig->GetIntValue("ime"))
    {
        InputEnableIme(true);
        InputResetIme();
    }
    m_pEditbox->m_Elements[0]->TextureColor.Init(0xf0050505, 0xc8808080, 0);
    m_pEditbox->SetTextColor(0xffffffff);
    m_pEditbox->SetCaretColor(0xff969696);
    m_pEditbox->SetSelectedBackColor(0xffb92228);
    m_pEditbox->SetSelectedTextColor(0xff0a0a0f);
    m_pEditbox->SetEnabled(false);
    m_pEditbox->SetVisible(false);
}

void CCmdWindow::GetRect(RECT* rect)
{
    memset(rect, 0, sizeof(*rect));
    if (m_pGameUi)
    {
        rect->right = m_pGameUi->GetWidth();
        rect->bottom = m_pGameUi->GetHeight();
    }
}

void CCmdWindow::Open()
{
    if (m_bEnabled)
        return;
    if (m_pEditbox)
    {
        m_pEditbox->SetEnabled(true);
        m_pEditbox->SetVisible(true);
        ResetLayout();
        m_pGameUi->RequestFocus(m_pEditbox);
        m_pEditbox->OnFocusIn();
    }
    m_bEnabled = TRUE;
}

void CCmdWindow::ResetLayout()
{
    if (!m_pEditbox)
        return;
    int width = (int)(GuiScreenWidth() * 0.6f);
    if (width > 800)
        width = 800;
    int bottom = pChatWindow ? pChatWindow->m_nWindowBottom : 0;
    m_pEditbox->SetLocation(40, bottom);
    m_pEditbox->SetSize(width, 14 - (int)(m_pGameUi->GetFont(0)->nHeight * -1.5f));
    m_pGameUi->SetSize(width + 100, bottom + 50);
}

void CCmdWindow::Close()
{
    if (!m_bEnabled)
        return;
    if (m_pEditbox)
    {
        m_pEditbox->OnFocusOut();
        m_pEditbox->SetEnabled(false);
        m_pEditbox->SetVisible(false);
    }
    GuiSetCursorMode(0, true);
    m_bEnabled = FALSE;
}

void CCmdWindow::AddRecall(const char* text)
{
    for (int i = MAX_RECALLS - 2; i >= 0; --i)
        StrCopy(m_szRecallBuffer[i + 1], m_szRecallBuffer[i]);
    StrCopy(m_szRecallBuffer[0], text);
    if (m_nTotalRecall < MAX_RECALLS)
        ++m_nTotalRecall;
}

void CCmdWindow::RecallUp()
{
    if (m_nCurrentRecall >= m_nTotalRecall - 1)
        return;
    if (m_nCurrentRecall == -1)
        StrCopy(m_szCurrentBuffer, m_pEditbox->GetText());
    ++m_nCurrentRecall;
    m_pEditbox->SetText(m_szRecallBuffer[m_nCurrentRecall], false);
}

void CCmdWindow::RecallDown()
{
    --m_nCurrentRecall;
    if (m_nCurrentRecall >= 0)
    {
        m_pEditbox->SetText(m_szRecallBuffer[m_nCurrentRecall], false);
        return;
    }
    if (m_nCurrentRecall == -1)
        m_pEditbox->SetText(m_szCurrentBuffer, false);
    m_nCurrentRecall = -1;
}

void CCmdWindow::EnableCursor()
{
    if (m_bEnabled)
        GuiSetCursorMode(2, false);
}

CMDPROC CCmdWindow::GetCommandHandler(const char* name)
{
    for (int i = 0; i < m_nCommandCount; ++i)
        if (!StrICmp(name, m_szCommandName[i]))
            return m_pCommandProc[i];
    return nullptr;
}

void CCmdWindow::AddCommand(const char* name, CMDPROC command)
{
    if (m_nCommandCount < MAX_CMDS && strlen(name) < MAX_CMD_STRLEN)
    {
        m_pCommandProc[m_nCommandCount] = command;
        StrCopy(m_szCommandName[m_nCommandCount], name);
        ++m_nCommandCount;
    }
}

bool CCmdWindow::IsImeActive()
{
    return m_pEditbox && ChatImeActive();
}

// samp's game ui dialog MsgProc while open (the ime part runs first in the wndproc), true when it used the message
bool CCmdWindow::MsgProc(UINT message, WPARAM wparam, LPARAM lparam)
{
    if (!m_bEnabled || !m_pGameUi)
        return FALSE;
    bool used = m_pGameUi->MsgProc(DXUTGetHWND(), message, wparam, lparam);
    // a click on the dialog beside the box drops its focus, the open box takes it back
    if (message == WM_LBUTTONDOWN && m_pEditbox)
        m_pGameUi->RequestFocus(m_pEditbox);
    return used;
}

void CCmdWindow::Send(const char* text)
{
    if (m_pSendCommand)
        m_pSendCommand((char*)text);
}

void CCmdWindow::ProcessText(const char* text)
{
    char input[MAX_CMD_INPUT_BYTES + 1];
    StrCopy(input, text);
    if (input[0] != '/')
    {
        if (m_pDefaultCommand)
            m_pDefaultCommand(input);
        return;
    }
    char* name = input + 1;
    char* space = name;
    while (*space && *space != ' ')
        ++space;
    char* params = (char*)"";
    if (*space)
    {
        *space = 0;
        params = space + 1;
    }
    if (m_pCommandHook && m_pCommandHook(name, params))
        return;
    CMDPROC command = GetCommandHandler(name);
    if (command)
        command(params);
    else if (m_pSendCommand)
        Send(text);
    else if (pChatWindow)
        pChatWindow->AddDebugMessage("I don't know that command.");
}

void CCmdWindow::ProcessInput()
{
    if (!m_pEditbox)
        return;
    StrCopy(m_szInput, m_pEditbox->GetText());
    if (m_szInput[0])
    {
        AddRecall(m_szInput);
        m_nCurrentRecall = -1;
        ProcessText(m_szInput);
        m_szInput[0] = 0;
        m_pEditbox->SetText("", false);
    }
    if (m_bEnabled)
    {
        if (pChatWindow)
            pChatWindow->ScrollToBottom();
        Close();
    }
}
