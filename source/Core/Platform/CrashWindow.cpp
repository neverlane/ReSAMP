#define UNICODE
#define _UNICODE
#include <windows.h>

#include "CrashWindow.h"

#include <BugTrap.h>
#include <crtdbg.h>
#include <dbghelp.h>

#include <algorithm>
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>

#define MAX_SAVED_REPORTS 10

static wchar_t s_exeFolder[MAX_PATH];

#if defined(BUGTRAP_STATIC)
// bugtrap's, it's a dll by its sources: its start is there
BOOL WINAPI DllMain(HINSTANCE module, DWORD reason, PVOID reserved);
#endif

static HMODULE GetBugTrapModule()
{
#if defined(BUGTRAP_STATIC)
    return GetModuleHandleW(NULL);
#else
    return GetModuleHandleW(L"BugTrap.dll");
#endif
}

void InitCrashWindow()
{
    DWORD length = GetModuleFileNameW(NULL, s_exeFolder, MAX_PATH);
    wchar_t* name = length && length < MAX_PATH ? wcsrchr(s_exeFolder, L'\\') : NULL;
    if (name)
        *name = L'\0';
#if defined(BUGTRAP_STATIC)
    DllMain(GetBugTrapModule(), DLL_PROCESS_ATTACH, NULL);
#endif
#if defined(_DEBUG)
    // in debug it has the whole heap checked at each allocation, and the runtime is the game's too: loading took minutes
    _CrtSetDbgFlag(_CRTDBG_ALLOC_MEM_DF);
#endif
    // it takes the unhandled exceptions as it starts, the report is ours
    BT_UninstallSehFilter();
}

// the report has the environment and the command line in it, and players post it: only what bugtrap itself needs stays
static void HidePrivateData()
{
    static const wchar_t* const keptNames[] = {L"TEMP", L"TMP", L"SystemRoot", L"SystemDrive", L"APPDATA", L"LOCALAPPDATA", L"USERPROFILE"};

    if (wchar_t* environment = GetEnvironmentStringsW())
    {
        for (wchar_t* entry = environment; *entry;)
        {
            wchar_t* next = entry + wcslen(entry) + 1;
            // windows' own start with '='
            wchar_t* end = wcschr(entry + 1, L'=');
            bool bKept = !end;
            if (end)
            {
                *end = L'\0';
                for (const wchar_t* kept : keptNames)
                    bKept |= _wcsicmp(entry, kept) == 0;
            }
            if (!bKept)
                SetEnvironmentVariableW(entry, NULL);
            entry = next;
        }
        FreeEnvironmentStringsW(environment);
    }

    wchar_t* password = wcsstr(GetCommandLineW(), L" -z ");
    if (!password)
        return;
    for (password += 4; *password == L' '; password++)
        ;
    for (; *password && *password != L' '; password++)
        *password = L'*';
}

// bugtrap shows the icon of the crashed thread's active window, or the exe's own: this one has its green bug
static void ShowBugIcon()
{
    HWND window = CreateWindowExW(WS_EX_TOOLWINDOW, L"STATIC", L"", WS_POPUP, 0, 0, 0, 0, NULL, NULL, NULL, NULL);
    if (!window)
        return;
    const WPARAM sizes[] = {ICON_BIG, ICON_SMALL};
    for (WPARAM size : sizes)
    {
        int width = GetSystemMetrics(size == ICON_BIG ? SM_CXICON : SM_CXSMICON);
        int height = GetSystemMetrics(size == ICON_BIG ? SM_CYICON : SM_CYSMICON);
        SendMessageW(window, WM_SETICON, size, (LPARAM)LoadImageW(GetBugTrapModule(), MAKEINTRESOURCEW(105), IMAGE_ICON, width, height, LR_DEFAULTCOLOR));            // IDI_BUG
    }
    SetActiveWindow(window);
}

static void ToWide(const char* text, wchar_t* out, int outSize)
{
    if (!MultiByteToWideChar(CP_ACP, 0, text, -1, out, outSize))
        out[outSize - 1] = L'\0';
}

// the oldest go once there are more than MAX_SAVED_REPORTS, the names sort by date
static void DeleteOldReports(const std::wstring& folder)
{
    std::vector<std::wstring> names;
    WIN32_FIND_DATAW data;
    HANDLE find = FindFirstFileW((folder + L"\\crash_*.zip").c_str(), &data);
    if (find == INVALID_HANDLE_VALUE)
        return;
    do
    {
        if (!(data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
            names.push_back(data.cFileName);
    }
    while (FindNextFileW(find, &data));
    FindClose(find);
    std::sort(names.begin(), names.end());
    for (size_t i = 0; i + MAX_SAVED_REPORTS < names.size(); i++)
        DeleteFileW((folder + L"\\" + names[i]).c_str());
}

// into crashes next to the log, with the date in its name. path is empty if it couldn't be saved
static void SaveReport(EXCEPTION_POINTERS* pointers, const wchar_t* logPath, std::wstring& path)
{
    std::wstring folder = logPath;
    size_t slash = folder.find_last_of(L"\\/");
    folder = (slash == std::wstring::npos ? L"." : folder.substr(0, slash)) + L"\\crashes";
    CreateDirectoryW(folder.c_str(), NULL);

    SYSTEMTIME time;
    GetLocalTime(&time);
    wchar_t name[64];
    swprintf_s(name, L"\\crash_%04d-%02d-%02d_%02d-%02d-%02d.zip", time.wYear, time.wMonth, time.wDay, time.wHour, time.wMinute, time.wSecond);
    path = folder + name;
    if (BT_SaveSnapshotEx(pointers, path.c_str()))
        DeleteOldReports(folder);
    else
        path.clear();
}

static bool SaveReportGuarded(EXCEPTION_POINTERS* pointers, const wchar_t* logPath, std::wstring& path)
{
    __try
    {
        SaveReport(pointers, logPath, path);
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return false;
    }
    return !path.empty();
}

bool ShowCrashWindow(EXCEPTION_POINTERS* pointers, const char* title, const char* reason, const char* logPath)
{
    // it doesn't take a stack overflow
    if (pointers->ExceptionRecord->ExceptionCode == EXCEPTION_STACK_OVERFLOW)
        return false;

    static wchar_t wideTitle[64];
    static wchar_t wideReason[512];
    static wchar_t wideLogPath[MAX_PATH];
    ToWide(title, wideTitle, ARRAYSIZE(wideTitle));
    ToWide(reason, wideReason, ARRAYSIZE(wideReason));
    ToWide(logPath, wideLogPath, ARRAYSIZE(wideLogPath));
    HidePrivateData();
    // where it finds the pdb
    SetEnvironmentVariableW(L"_NT_SYMBOL_PATH", s_exeFolder);
    ShowBugIcon();

    BT_SetAppName(wideTitle);
    BT_SetUserMessage(wideReason);
    BT_SetSupportURL(L"https://github.com/1therealcloud/ReSAMP/issues");
    BT_SetReportFormat(BTRF_TEXT);
    BT_SetActivityType(BTA_SHOWUI);
    // the small window would take another program's as its owner once the game's is minimized
    BT_SetFlags(BTF_DETAILEDMODE | BTF_SHOWADVANCEDUI);
    BT_SetDumpType(MiniDumpWithIndirectlyReferencedMemory | MiniDumpWithThreadInfo | MiniDumpWithUnloadedModules);
    BT_AddLogFile(wideLogPath);
    BT_SetExitMode(BTEM_EXECUTEHANDLER);

    std::wstring message;
    if (SaveReportGuarded(pointers, wideLogPath, message))
        BT_SetDialogMessage(BTDM_INTRO1, L"The game crashed. The report is saved, attach it to an issue on the site below:");
    else
    {
        BT_SetDialogMessage(BTDM_INTRO1, L"The game crashed. Save the report and attach it to an issue on the site below");
        message.clear();
    }
    if (wideReason[0])
        message += (message.empty() ? L"" : L"\n") + std::wstring(wideReason);
    BT_SetDialogMessage(BTDM_INTRO2, message.c_str());
    return BT_SehFilter(pointers) == EXCEPTION_EXECUTE_HANDLER;
}
