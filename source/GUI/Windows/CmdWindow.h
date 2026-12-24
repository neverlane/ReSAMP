#pragma once

#include "../WinTypes.h"

class CDXUTDialog;
class CDXUTIMEEditBox;

typedef void (*CMDPROC)(char* params);
// takes a /command ahead of the registered ones (sampfuncs' script commands), true when it did
typedef bool (*CMDHOOK)(const char* name, const char* params);
typedef CMDPROC InputCommand;

#define MAX_CMDS 144
#define MAX_CMD_INPUT 128
// the input is utf-8, MAX_CMD_INPUT characters
#define MAX_CMD_INPUT_BYTES (MAX_CMD_INPUT * 4)
#define MAX_CMD_STRLEN 32
#define MAX_RECALLS 10

// samp's CInput: an ime edit box on the shared game ui dialog
class CCmdWindow
{
public:
    CDXUTDialog* m_pGameUi;
    CDXUTIMEEditBox* m_pEditbox;
    CMDPROC m_pCommandProc[MAX_CMDS];
    char m_szCommandName[MAX_CMDS][MAX_CMD_STRLEN + 1];
    int m_nCommandCount;
    bool m_bEnabled;
    char m_szInput[MAX_CMD_INPUT_BYTES + 1];
    // samp's recall, the newest first
    char m_szRecallBuffer[MAX_RECALLS][MAX_CMD_INPUT_BYTES + 1];
    char m_szCurrentBuffer[MAX_CMD_INPUT_BYTES + 1];
    int m_nCurrentRecall, m_nTotalRecall;
    CMDPROC m_pDefaultCommand;
    // sends an unknown /command to the server (RPC_ServerCommand), set by the netcode
    CMDPROC m_pSendCommand;
    CMDHOOK m_pCommandHook;

    CCmdWindow();
    ~CCmdWindow();

    void ResetDialogControls(CDXUTDialog* dialog);
    // samp's game ui dialog rect, (0, 0) to its size takes clicks without closing
    void GetRect(RECT* rect);
    void Open();
    void Close();
    // the box under the chat and the dialog around both for the screen size, as open sizes them
    void ResetLayout();
    // the game ui dialog is drawn by the gui, kept for callers
    void Draw() {}
    // samp: mode 2 every frame while open
    void EnableCursor();
    void AddRecall(const char* text);
    void RecallUp();
    void RecallDown();
    CMDPROC GetCommandHandler(const char* name);
    void SetDefaultCommand(CMDPROC command)
    {
        m_pDefaultCommand = command;
    }
    void SetSendCommand(CMDPROC command)
    {
        m_pSendCommand = command;
    }
    void AddCommand(const char* name, CMDPROC command);
    void SetCommandHook(CMDHOOK hook)
    {
        m_pCommandHook = hook;
    }
    // samp's input dialog MsgProc while open, true when the edit box used the message
    bool MsgProc(UINT message, WPARAM wparam, LPARAM lparam);
    void Send(const char* text);
    void ProcessInput();
    // a line as if typed: a /command or chat
    void ProcessText(const char* text);
    // the box is open, samp tests m_bEnabled for this
    bool IsActive()
    {
        return m_bEnabled != FALSE;
    }
    // samp's CInput::IsActive: an ime composition is running in the box
    bool IsImeActive();
};

// samp's class name
typedef CCmdWindow CInput;

extern CCmdWindow* pCmdWindow;
