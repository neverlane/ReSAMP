// Mod Loader's in-game menu (the original's menu.cpp) on the game's own menu screens
#include "ModLoaderMenu.h"

#include "../Audio/AudioEngine.h"
#include "../Audio/GameAudioEvents.h"
#include "../Core/Platform/platform.h"
#include "../Core/Timer.h"
#include "../Core/_stl_extensions.h"
#include "../FrontEnd/Menus.h"
#include "../Peds/Input/Pad.h"
#include "ModLoader.h"

#include <algorithm>
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>

// mod loader: the menu's sizes (menu.cpp)
#define ML_MODS_PER_PAGE 9
#define ML_TITLE_LENGTH 17
#define ML_LOG_SIZE_STEP (1024 * 1024) // a megabyte
#define ML_LOG_SIZE_MAX 100            // megabytes
// how long a typed search stays on the helper, and goes on with the next key
#define ML_SEARCH_TIME 2000
// how long an error stays on the helper
#define ML_ERROR_TIME 2000
#define ML_MENU_TEXT_LENGTH 64

// mod loader: the menu's texts, .data/text/1033/menu.fxt's
static struct
{
    const char* key;
    char text[96];
} MenuTexts[] = {
    // common
    {"ML_FEO", "Mod Configuration"},
    {"ML_ONN", "ON"},
    {"ML_OFF", "OFF"},
    {"ML_FTN", "Next"},
    {"ML_FTP", "Prev"},
    {"ML_FTB", "Back"},
    // main page
    {"ML_F0HH", "Mod Configuration"},
    {"ML_F0E0", "Enable Menu"},
    {"ML_F0EP", "Enable Plugins"},
    {"ML_F0EL", "Enable Logging"},
    {"ML_F0LF", "Log Immediate Flush"},
    {"ML_F0LS", "Log Maximum Size"},
    {"ML_F0MM", "Modifications"},
    {"ML_F0RR", "Refresh Modifications"},
    {"ML_F0RA", "Automatic Refresh"},
    // modifications page, its entries are the mods'
    {"ML_FMHH", "Modifications"},
    // selected modification, its title is the mod's
    {"ML_FYE0", "Enabled"},
    {"ML_FYPR", "Priority"},
    // helper texts
    {"ML_H0NM", "No mods installed"},
    {"ML_H0E0", "ON/OFF this in-game menu.~n~Needs restart."},
    {"ML_H0EP", "ON/OFF the loader plugins.~n~Needs restart."},
    {"ML_H0EL", "ON/OFF the log file.~n~OFF Increases performance."},
    {"ML_H0LF", "ON/OFF flushing log to disk.~n~OFF Increases performance."},
    {"ML_H0LS", "Maximum size of the log file on disk."},
    {"ML_H0RR", "Rescan and reinstall mods (be careful)"},
    {"ML_H0RA", "ON/OFF the automatic detection of changes."},
    {"ML_HMHH", "Type some keywords to find a mod.~n~Use ~<~~>~ to switch pages."},
    {"ML_HYE0", "ON/OFF the mod from the game.~n~Be careful. May need restart for some files."},
    {"ML_HYPR", "Changes the priority of this mod over others."},
};

// the mods screen: the mods the search finds, by name, and the page of them shown
static std::vector<std::string> s_modsFound;
static int32 s_modsPage;
static int32 s_modsOnPage;
static char s_modTexts[ML_MODS_PER_PAGE][ML_MENU_TEXT_LENGTH]; // ML_FMY1-9
// the search's keywords, lowered, and when the last key was typed
static std::string s_search;
static uint32 s_searchTime;
static bool s_bSearchShown;
static char s_searchText[ML_MENU_TEXT_LENGTH]; // ML__SM
// the mod screen's mod and its title (ML_FYHH)
static std::string s_workingMod;
static char s_workingModTitle[ML_MENU_TEXT_LENGTH];
// a helper text for a while on one screen (the original's SetHelperText)
static const char* s_pTimedHelper;
static int8 s_timedHelperScreen;
static uint32 s_timedHelperEnd;
// the mods' settings changed in the menu, they're scanned again when it's left
static bool s_bModsChanged;

static char s_valueText[ML_MENU_TEXT_LENGTH];
static char s_helperKey[MENU_TEXT_KEY_LENGTH];

static char* FindMenuText(const char* pKey)
{
    for (auto& menuText : MenuTexts)
    {
        if (strcmp(pKey, menuText.key) == 0)
            return menuText.text;
    }
    return NULL;
}

// a name as the font can show it: ascii, '?' for the rest and for '~', which starts the text's tags. Off windows the
// names are utf-8, one '?' a character
static void MakeMenuText(const std::string& text, char* pOut, size_t size)
{
    size_t length = 0;
    for (size_t i = 0; i < text.size() && length + 1 < size; i++)
    {
        unsigned char c = (unsigned char)text[i];
#if !defined(PLATFORM_WINDOWS)
        if ((c & 0xc0) == 0x80)
            continue;
#endif
        pOut[length++] = (c < ' ' || c >= '~') ? '?' : (char)c;
    }
    pOut[length] = '\0';
}

static void ReportAudio(tAudioEvent event)
{
    AudioEngine.ReportFrontendAudioEvent(event, 0.0f, 1.0f);
}

static void SetTimedHelper(const char* pKey, int8 screen, uint32 time)
{
    s_pTimedHelper = pKey;
    s_timedHelperScreen = screen;
    s_timedHelperEnd = TickCount() + time;
}

// the mods whose names have every keyword, by name (RetrieveModsList)
static void FindMods(const std::string& keywords)
{
    std::vector<std::string> words;
    size_t start = 0;
    while (start < keywords.size())
    {
        size_t end = keywords.find(' ', start);
        if (end == std::string::npos)
            end = keywords.size();
        if (end > start)
            words.push_back(keywords.substr(start, end - start));
        start = end + 1;
    }

    s_modsFound.clear();
    for (const CMod* pMod : CModLoader::GetModsByName())
    {
        std::string name = ToLower(pMod->name);
        bool bFound = true;
        for (const std::string& word : words)
        {
            if (name.find(word) == std::string::npos)
            {
                bFound = false;
                break;
            }
        }
        if (bFound)
            s_modsFound.push_back(pMod->name);
    }
}

static int32 GetNumModsPages()
{
    return ((int32)s_modsFound.size() + ML_MODS_PER_PAGE - 1) / ML_MODS_PER_PAGE;
}

// the page change steps through the pages round, then the page's entries get its mods (BuildCurrentModsPage)
static bool BuildModsPage(int32 change)
{
    int32 numPages = GetNumModsPages();

    s_modsOnPage = 0;
    if (numPages == 0)
        s_modsPage = 0;
    else
    {
        s_modsPage += change;
        if (s_modsPage < 0)
            s_modsPage = numPages - 1;
        else if (s_modsPage >= numPages)
            s_modsPage = 0;
        s_modsOnPage = std::min<int32>(ML_MODS_PER_PAGE, (int32)s_modsFound.size() - s_modsPage * ML_MODS_PER_PAGE);
    }

    for (int32 i = 0; i < ML_MODS_PER_PAGE; i++)
    {
        if (i < s_modsOnPage)
            MakeMenuText(s_modsFound[s_modsPage * ML_MODS_PER_PAGE + i], s_modTexts[i], sizeof(s_modTexts[i]));
        else
            s_modTexts[i][0] = '\0';
    }
    return numPages != 0;
}

static void ChangeModsPage(int32 change)
{
    ReportAudio(AUDIO_EVENT_FRONTEND_HIGHLIGHT);
    BuildModsPage(change);
}

// typed keys search the mods (ProcessModsSearch)
static void ProcessModsSearch()
{
    uint32 now = TickCount();
    bool bExpired = now - s_searchTime > ML_SEARCH_TIME;
    if (bExpired)
        s_bSearchShown = false;

    std::string typed;
    for (int32 c = ' '; c < '~'; c++)
    {
        if (CPad::NewKeyState.kAscii[c] && !CPad::OldKeyState.kAscii[c])
        {
            char lowered = (char)AsciiToLower(c);
            if (typed.find(lowered) == std::string::npos)
                typed += lowered;
        }
    }
    bool bBackspace = CPad::GetPad(0)->GetBackspaceJustDown();
    if (typed.empty() && !bBackspace)
        return;

    // the next key after a while starts a new search
    if (bExpired)
        s_search.clear();
    if (!typed.empty())
        s_search += typed;
    else if (!s_search.empty())
        s_search.pop_back();

    s_searchTime = now;
    s_bSearchShown = true;
    MakeMenuText(s_search + '_', s_searchText, sizeof(s_searchText));

    FindMods(s_search);
    s_modsPage = 0;
    BuildModsPage(0);
}

char* CModLoaderMenu::GetText(const char* pKey)
{
    if (strncmp(pKey, "ML_", 3) != 0)
        return NULL;

    // the mods screen's entries and the mod screen's title are the mods'
    if (strncmp(pKey, "ML_FMY", 6) == 0 && pKey[6] >= '1' && pKey[6] < '1' + ML_MODS_PER_PAGE && pKey[7] == '\0')
        return s_modTexts[pKey[6] - '1'];
    if (strcmp(pKey, "ML_FYHH") == 0)
        return s_workingModTitle;
    if (strcmp(pKey, "ML__SM") == 0)
        return s_searchText;
    return FindMenuText(pKey);
}

bool CModLoaderMenu::IsOptionHidden(int8 screen, int32 option)
{
    const sMenuEntry& entry = aScreens[screen].m_aEntries[option];
    if (entry.m_nAction == MENUOPT_JUMP && entry.m_nTargetMenu == SCR_ML_MAIN)
        return !CModLoader::IsPresent() || !CModLoader::ms_bEnableMenu;
    if (entry.m_nAction == MENUOPT_ML_MOD)
        return option >= s_modsOnPage;
    return false;
}

char* CModLoaderMenu::GetOptionValue(uint8 action)
{
    switch (action)
    {
        case MENUOPT_ML_ENABLE_LOG:
            return FindMenuText(CModLoader::ms_bEnableLog ? "ML_ONN" : "ML_OFF");
        case MENUOPT_ML_LOG_FLUSH:
            return FindMenuText(CModLoader::ms_bImmediateFlushLog ? "ML_ONN" : "ML_OFF");
        case MENUOPT_ML_AUTO_REFRESH:
            return FindMenuText(CModLoader::ms_bAutoRefresh ? "ML_ONN" : "ML_OFF");
        case MENUOPT_ML_LOG_SIZE:
            snprintf(s_valueText, sizeof(s_valueText), "%uMB", CModLoader::ms_nMaxLogSize / ML_LOG_SIZE_STEP);
            return s_valueText;
        case MENUOPT_ML_MOD_ENABLED:
            return FindMenuText(CModLoader::IsModOnIgnoreList(s_workingMod) ? "ML_OFF" : "ML_ONN");
        case MENUOPT_ML_MOD_PRIORITY:
            snprintf(s_valueText, sizeof(s_valueText), "%d", CModLoader::GetModPriority(s_workingMod));
            return s_valueText;
    }
    return NULL;
}

char* CModLoaderMenu::GetHelperKey(int8 screen, int32 option)
{
    // an entry's own helper, its key with H for F (the original's HelpLabel), takes over the timed one
    const char* pName = aScreens[screen].m_aEntries[option].m_szName;
    if (strncmp(pName, "ML_F", 4) == 0)
    {
        snprintf(s_helperKey, sizeof(s_helperKey), "%s", pName);
        s_helperKey[3] = 'H';
        if (FindMenuText(s_helperKey))
        {
            s_pTimedHelper = NULL;
            return s_helperKey;
        }
    }

    if (s_pTimedHelper)
    {
        if (s_timedHelperScreen == screen && (int32)(s_timedHelperEnd - TickCount()) > 0)
        {
            snprintf(s_helperKey, sizeof(s_helperKey), "%s", s_pTimedHelper);
            return s_helperKey;
        }
        s_pTimedHelper = NULL;
    }

    if (screen == SCR_ML_MODS)
    {
        // what's typed for a while, then the screen's own
        if (s_bSearchShown && TickCount() - s_searchTime <= ML_SEARCH_TIME)
            snprintf(s_helperKey, sizeof(s_helperKey), "%s", "ML__SM");
        else
            snprintf(s_helperKey, sizeof(s_helperKey), "%s", "ML_HMHH");
        return s_helperKey;
    }
    return NULL;
}

void CModLoaderMenu::ProcessOption(uint8 action, int8 LeftRight)
{
    // entering a value's entry steps it up
    int32 step = LeftRight ? LeftRight : 1;

    switch (action)
    {
        case MENUOPT_ML_ENABLE_LOG:
            CModLoader::ms_bEnableLog = !CModLoader::ms_bEnableLog;
            CModLoader::UpdateLogState();
            CModLoader::SaveBasicConfig();
            break;
        case MENUOPT_ML_LOG_FLUSH:
            CModLoader::ms_bImmediateFlushLog = !CModLoader::ms_bImmediateFlushLog;
            CModLoader::SaveBasicConfig();
            break;
        case MENUOPT_ML_LOG_SIZE:
        {
            int32 size = (int32)(CModLoader::ms_nMaxLogSize / ML_LOG_SIZE_STEP) + step;
            size = std::max(1, std::min(size, ML_LOG_SIZE_MAX));
            CModLoader::ms_nMaxLogSize = (uint32)size * ML_LOG_SIZE_STEP;
            CModLoader::SaveBasicConfig();
            break;
        }
        case MENUOPT_ML_AUTO_REFRESH:
            CModLoader::ms_bAutoRefresh = !CModLoader::ms_bAutoRefresh;
            CModLoader::SaveBasicConfig();
            CModLoader::UpdateWatcher();
            break;
        case MENUOPT_ML_REFRESH:
            s_bModsChanged = false;
            CModLoader::Rescan();
            break;
        case MENUOPT_ML_PREV:
            ChangeModsPage(-1);
            break;
        case MENUOPT_ML_NEXT:
            ChangeModsPage(1);
            break;
        case MENUOPT_ML_MOD_ENABLED:
        {
            bool bIgnored = CModLoader::IsModOnIgnoreList(s_workingMod);
            CModLoader::SetModIgnored(s_workingMod, !bIgnored);
            // a wildcard or a parent profile's list still has it
            if (bIgnored && CModLoader::IsModOnIgnoreList(s_workingMod))
                ReportAudio(AUDIO_EVENT_FRONTEND_ERROR);
            s_bModsChanged = true;
            break;
        }
        case MENUOPT_ML_MOD_PRIORITY:
        {
            int32 priority = CModLoader::GetModPriority(s_workingMod) + step;
            priority = std::max(0, std::min(priority, CModLoader::GetPriorityLimit()));
            CModLoader::SetModPriority(s_workingMod, priority);
            s_bModsChanged = true;
            break;
        }
    }
}

bool CModLoaderMenu::OpenModsPage()
{
    s_search.clear();
    s_bSearchShown = false;
    s_modsPage = 0;
    FindMods(s_search);
    if (!BuildModsPage(0))
    {
        // no mods installed
        SetTimedHelper("ML_H0NM", SCR_ML_MAIN, ML_ERROR_TIME);
        ReportAudio(AUDIO_EVENT_FRONTEND_ERROR);
        return false;
    }
    return true;
}

bool CModLoaderMenu::OpenModPage(int32 option)
{
    if (option < 0 || option >= s_modsOnPage)
        return false;

    s_workingMod = s_modsFound[s_modsPage * ML_MODS_PER_PAGE + option];

    // the title: upper case, cut to ML_TITLE_LENGTH with "..."
    std::string title = s_workingMod;
    for (char& c : title)
        c = (char)toupper((unsigned char)c);
    if (title.size() > ML_TITLE_LENGTH)
    {
        title.resize(ML_TITLE_LENGTH - 3);
        title += "...";
    }
    MakeMenuText(title, s_workingModTitle, sizeof(s_workingModTitle));
    return true;
}

bool CModLoaderMenu::ProcessScreenInput(int8 screen, int8 LeftRight)
{
    if (screen != SCR_ML_MODS)
        return false;

    ProcessModsSearch();
    if (LeftRight)
    {
        ChangeModsPage(LeftRight);
        return true;
    }
    return false;
}

void CModLoaderMenu::OnScreenChange(int8 previous, int8 current)
{
    if (previous == SCR_OPTIONS && current == SCR_ML_MAIN)
    {
        // mod loader: the watcher doesn't pause, the menu's own profile writes are ignored (IgnoreOwnChanges) and
        // the frame's start is a safe point with the menu open too
        s_bModsChanged = false;
    }
    else if (previous == SCR_ML_MAIN && current == SCR_OPTIONS)
    {
        // the mods take the changes once the menu is left (the original's journal)
        if (s_bModsChanged)
        {
            s_bModsChanged = false;
            CModLoader::Rescan();
        }
    }
}
