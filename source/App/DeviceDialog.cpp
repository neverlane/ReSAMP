// the device selection dialog (gta_sa.rc's 104), windows only
// windows' types and messages, which the gui takes (windows.h itself on windows)
#include "../Core/Platform/platform.h"
#include "../FrontEnd/Frontend.h"
#include "../GUI/DXUT/DXUTGui.h"
#include "../GUI/WinTypes.h"
#include "App.h"
#include "Internal.h"

#include <SDL3/SDL.h>
#include <commctrl.h>

#include <stdio.h>

// the device dialog's list of modes (win32 only, as the dialog)
static void Resolutions(HWND wnd)
{
    int32 numModes = rw::Engine::getNumVideoModes();

    for (int32 i = 0; i < numModes; i++)
    {
        rw::VideoMode vm;
        char text[100];

        rw::Engine::getVideoModeInfo(&vm, i);

        if (0 != (vm.flags & rw::VIDEOMODEEXCLUSIVE) && vm.width >= 640 && vm.height >= 480)
        {
            // the resolution alone, the modes are all 32 bit
            StrPrintf(text, "%dx%d", vm.width, vm.height);

            int32 index = (int32)SendMessageA(wnd, CB_ADDSTRING, 0, (LPARAM)text);

            SendMessageA(wnd, CB_SETITEMDATA, index, i);
        }
    }
}

// the device selection dialog (gta_sa.rc's 104), win32's
static void DialogInitDialog(HWND hDlg, UINT message, WPARAM wParam, LPARAM lParam)
{
    HWND hWndDevice = GetDlgItem(hDlg, 1000);
    HWND hWndVM = GetDlgItem(hDlg, 1001);
    // the subsystems are sdl's displays, named by sdl (the monitor's model where windows has it)
    for (int32 i = 0; i < monitorCount; i++)
    {
        SendMessageA(hWndDevice, CB_ADDSTRING, 0, (LPARAM)subsystemInfo[i].name);
        SendMessageA(hWndDevice, CB_SETITEMDATA, i, i);
    }

    SendMessageA(hWndDevice, CB_SETCURSEL, uiAdapter, 0);

    Resolutions(hWndVM);

    char** modes = GetVideoModeStringArray_();

    if (GcurSelVM == -1 && FrontEndMenuManager.m_PrefsResolutionDisp < rw::Engine::getNumVideoModes() && modes[FrontEndMenuManager.m_PrefsResolutionDisp])
    {
        for (int32 i = 0; i < rw::Engine::getNumVideoModes(); i++)
        {
            if (SendMessageA(hWndVM, CB_GETITEMDATA, i, 0) == FrontEndMenuManager.m_PrefsResolutionDisp)
            {
                GcurSelVM = i;
                break;
            }
        }
    }
    else
    {
        // sa-mp: the current mode is rw's windowed mode 0, which the list doesn't have: its first entry instead
        GcurSelVM = 0;
    }

    SendMessageA(hWndVM, CB_SETCURSEL, GcurSelVM, 0);
    SetFocus(hWndDevice);
}

static void DialogCommandOk(HWND hDlg, UINT message, WPARAM wParam, LPARAM lParam)
{
    HWND hWndDevice = GetDlgItem(hDlg, 1000);
    HWND hWndVM = GetDlgItem(hDlg, 1001);
    int32 selection = (int32)SendMessageA(hWndDevice, CB_GETCURSEL, 0, 0);

    if (selection != uiAdapter)
    {
        uiAdapter = (int32)SendMessageA(hWndDevice, CB_GETITEMDATA, selection, 0);
        rw::Engine::setSubSystem(uiAdapter);

        hWndVM = GetDlgItem(hDlg, 1001);

        SendMessageA(hWndVM, CB_RESETCONTENT, 0, 0);

        Resolutions(hWndVM);

        GcurSelVM = rw::Engine::getCurrentVideoMode();
        SendMessageA(hWndVM, CB_SETCURSEL, GcurSelVM, 0);
    }
}

// silentpatch's: how to get the dialog back
static void AddRememberChoiceTooltip(HWND hDlg)
{
    HWND hCheckbox = GetDlgItem(hDlg, 1003);
    HWND hTip = CreateWindowExA(WS_EX_TOPMOST, TOOLTIPS_CLASSA, NULL, WS_POPUP | TTS_ALWAYSTIP, CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, hDlg, NULL,
                                GetModuleHandleA(NULL), NULL);
    if (!hCheckbox || !hTip)
        return;

    TOOLINFOA toolInfo = {sizeof(toolInfo)};
    toolInfo.hwnd = hDlg;
    toolInfo.uFlags = TTF_IDISHWND | TTF_SUBCLASS;
    toolInfo.uId = (UINT_PTR)hCheckbox;
    toolInfo.lpszText = (LPSTR) "Delete '" DEVICE_REMEMBERED_FILE "' from GTA San Andreas User Files to show this dialog again.";
    SendMessageA(hTip, TTM_ADDTOOLA, 0, (LPARAM)&toolInfo);
}

// INT_PTR, DLGPROC's return type: x64's DLGPROC needs it
INT_PTR CALLBACK DialogFunc(HWND hDlg, UINT message, WPARAM wParam, LPARAM lParam)
{
    switch (message)
    {
        case WM_INITDIALOG:
            DialogInitDialog(hDlg, message, wParam, lParam);
            // silentpatch: a remembered choice takes the saved adapter and mode as ok would, the dialog never shows
            if (ShouldSkipDeviceSelection())
            {
                DialogFunc(hDlg, WM_COMMAND, MAKEWPARAM(IDOK, BN_CLICKED), 0);
                return FALSE;
            }
            SendMessageA(hDlg, WM_SETICON, ICON_SMALL, (LPARAM)LoadIconA(GetModuleHandleA(NULL), MAKEINTRESOURCEA(100)));
            AddRememberChoiceTooltip(hDlg);
            // always on top, the game's window covered it
            SetWindowPos(hDlg, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
            SetForegroundWindow(hDlg);
            return FALSE;

        case WM_COMMAND:
            switch (LOWORD(wParam))
            {
                case 1000:
                    DialogCommandOk(hDlg, message, wParam, lParam);
                    return TRUE;

                case 1001:
                    if (HIWORD(wParam) == CBN_SELCHANGE)
                    {
                        HWND hWndVM = GetDlgItem(hDlg, 1001);
                        int32 selection = (int32)SendMessageA(hWndVM, CB_GETCURSEL, 0, 0);

                        GcurSelVM = (int32)SendMessageA(hWndVM, CB_GETITEMDATA, selection, 0);
                    }

                    return TRUE;

                case IDOK:
                    if (HIWORD(wParam) == BN_CLICKED)
                    {
                        // silentpatch: the adapter is saved with the settings, the next start picks it from there
                        if (IsDlgButtonChecked(hDlg, 1003) == BST_CHECKED)
                        {
                            RememberDeviceSelection(true);
                            gbSaveDialogMode = TRUE;
                        }
                        HWND hWndVM = GetDlgItem(hDlg, 1001);
                        int32 selection = (int32)SendMessageA(hWndVM, CB_GETCURSEL, 0, 0);

                        GcurSelVM = (int32)SendMessageA(hWndVM, CB_GETITEMDATA, selection, 0);
                        EndDialog(hDlg, TRUE);
                    }

                    return TRUE;

                // silentpatch: escape and the close button cancel as well
                case IDCANCEL:
                case 1002:
                    if (HIWORD(wParam) == BN_CLICKED)
                    {
                        EndDialog(hDlg, FALSE);
                    }

                    return TRUE;
            }
    }

    return FALSE;
}
