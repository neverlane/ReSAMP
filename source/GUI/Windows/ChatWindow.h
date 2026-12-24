#pragma once

#include "../../Core/Charset.h"
#include "../../Core/Platform/platform.h"
#include "../WinTypes.h"

#include <stdint.h>

#include <time.h>

class CFonts;
class CDXUTDialog;
class CDXUTScrollBar;

#define CHAT_WINDOW_MODE_OFF 0
#define CHAT_WINDOW_MODE_LIGHT 1
#define CHAT_WINDOW_MODE_FULL 2

class CChatWindow
{
public:
    enum EntryType
    {
        ENTRY_TYPE_NONE = 0,
        ENTRY_TYPE_CHAT = 2,
        ENTRY_TYPE_INFO = 4,
        ENTRY_TYPE_DEBUG = 8
    };
    enum
    {
        MAX_MESSAGES = 100,
        MAX_LINE_LENGTH = 72,
        MAX_MESSAGE_LENGTH = 144
    };
    struct ChatEntry
    {
        time_t timestamp;
        // utf-8, the lengths above are in characters
        char prefix[24 * UTF8_MAX_CHAR + 2];
        char text[MAX_MESSAGE_LENGTH * UTF8_MAX_CHAR + 1];
        int type;
        uint32 textColor, prefixColor;
    };

    unsigned int m_nPageSize;
    int m_nMode;
    // the mode f7 brings back, and the hud hidden with the chat
    int m_nShownMode;
    bool m_bHudHidden;
    bool m_bTimestamps;
    bool m_bDoesLogExist;
    char m_szLogPath[GAME_MAX_PATH];
    CDXUTDialog* m_pGameUi;
    CDXUTScrollBar* m_pScrollbar;
    uint32 m_textColor, m_infoColor, m_debugColor;
    long m_nWindowBottom;
    ChatEntry m_entry[MAX_MESSAGES];
    CFonts* m_pFontRenderer;
    long m_nCharHeight, m_nTimestampWidth;
    // samp's render to surface mode (directmode 0): the page is drawn into a texture when it changes and the
    // texture is what goes on screen every frame
    rw::Raster* m_pCacheRaster;
    rw::Camera* m_pCacheCamera;
    uint32 m_nContentVersion;
    uintptr_t m_cacheKey[9];
    bool m_bCacheValid;

    CChatWindow(CFonts* fonts, const char* logPath);
    ~CChatWindow();

    int GetMode()
    {
        return m_nMode;
    }
    bool IsHudHidden()
    {
        return m_bHudHidden;
    }
    void SwitchMode();
    void RecalcFontSize();
    void SetTimestamps(uint8 enabled)
    {
        m_bTimestamps = enabled != 0;
    }
    uint8 GetTimestamps()
    {
        return m_bTimestamps;
    }

    void ResetDialogControls(CDXUTDialog* dialog);
    void UpdateScrollbar();
    void SetPageSize(int size);
    void PageUp();
    void PageDown();
    void ScrollToBottom();
    void Scroll(int delta);

    void FilterOutInvalidChars(char* text);
    void PushBack();
    void Log(int type, const char* text, const char* prefix);
    void AddEntry(int type, const char* text, const char* prefix, uint32 color, uint32 prefixColor);

    // samp api used by the netcode
    void AddChatMessage(const char* prefix, uint32 prefixColor, const char* text);
    // color is rgba as sent by the server
    void AddClientMessage(uint32 color, const char* text);
    void AddMessage(uint32 color, const char* text)
    {
        AddClientMessage(color, text);
    }
    void AddInfoMessage(const char* format, ...);
    void AddDebugMessage(const char* format, ...);

    void RenderEntry(const char* text, RECT rect, uint32 color);
    void Render();
    void Draw();
    bool UpdateCache();
    void ReleaseCache();
};

// samp's class name
typedef CChatWindow CChat;

int ChatPrepareMessage(char* text, int maximumLength, int size);

extern CChatWindow* pChatWindow;
