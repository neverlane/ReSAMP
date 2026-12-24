#include "ChatWindow.h"

#include "../../Core/Charset.h"
#include "../../Core/Platform/platform.h"
#include "../../FrontEnd/Messages.h"
#include "../../Renderer/RwStuff/Setup.h"
#include "../DXUT/DXUTGui.h"
#include "../DXUT/FontRender.h"
#include "../DXUT/GuiBase.h"
#include "../Gui.h"
#include "CmdWindow.h"

#include <tracy/Tracy.hpp>

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

CChatWindow* pChatWindow;

CChatWindow::CChatWindow(CFonts* fonts, const char* logPath)
{
    m_pFontRenderer = fonts;
    m_nMode = g_guiSettings.chatMode;
    m_nShownMode = m_nMode != CHAT_WINDOW_MODE_OFF ? m_nMode : CHAT_WINDOW_MODE_FULL;
    m_bHudHidden = false;
    memset(m_entry, 0, sizeof(m_entry));
    m_textColor = 0xffffffff;
    m_infoColor = 0xff88aa62;
    m_debugColor = 0xffa9c4e4;
    m_nPageSize = g_guiSettings.pageSize;
    m_bTimestamps = g_guiSettings.timestamps;
    m_bDoesLogExist = FALSE;
    m_szLogPath[0] = 0;
    m_nWindowBottom = 0;
    if (logPath && *logPath)
    {
        StrCopy(m_szLogPath, logPath);
        FILE* file = GameFOpen(m_szLogPath, "w");
        if (file)
        {
            m_bDoesLogExist = TRUE;
            fclose(file);
        }
    }
    m_pGameUi = nullptr;
    m_pScrollbar = nullptr;
    m_pCacheRaster = nullptr;
    m_pCacheCamera = nullptr;
    m_nContentVersion = 0;
    m_bCacheValid = false;
    RecalcFontSize();
}

CChatWindow::~CChatWindow()
{
    ReleaseCache();
}

void CChatWindow::ResetDialogControls(CDXUTDialog* dialog)
{
    m_pGameUi = dialog;
    if (!dialog)
        return;
    m_pScrollbar = new CDXUTScrollBar(dialog);
    dialog->AddControl(m_pScrollbar);
    m_pScrollbar->SetVisible(true);
    m_pScrollbar->SetEnabled(true);
    UpdateScrollbar();
}

void CChatWindow::SwitchMode()
{
    // chat and hud -> no chat -> no chat and no hud. samp cycled full -> light -> off, off hiding the hud too
    if (m_nMode != CHAT_WINDOW_MODE_OFF)
    {
        m_nShownMode = m_nMode;
        m_nMode = CHAT_WINDOW_MODE_OFF;
    }
    else if (!m_bHudHidden)
    {
        m_bHudHidden = true;
    }
    else
    {
        m_nMode = m_nShownMode;
        m_bHudHidden = false;
    }
    g_guiSettings.chatMode = m_nMode;
}

void CChatWindow::RecalcFontSize()
{
    RECT rect = {0, 0, 0, 0};
    m_pFontRenderer->m_pFont->DrawTextA(false, "Y", -1, &rect, DT_CALCRECT | DT_SINGLELINE, 0xff000000);
    m_nCharHeight = rect.bottom - rect.top;
    m_pFontRenderer->m_pFont->DrawTextA(false, "[19:58:34]", -1, &rect, DT_CALCRECT | DT_SINGLELINE, 0xff000000);
    m_nTimestampWidth = rect.right - rect.left;
    ++m_nContentVersion;
}

void CChatWindow::UpdateScrollbar()
{
    if (!m_pScrollbar)
        return;
    m_pScrollbar->SetLocation(10, 40);
    m_pScrollbar->SetSize(20, (m_nCharHeight + 1) * m_nPageSize - 60);
    m_pScrollbar->SetTrackRange(1, MAX_MESSAGES);
    m_pScrollbar->SetPageSize(m_nPageSize);
    m_pScrollbar->SetTrackPos(MAX_MESSAGES - m_nPageSize);
}

void CChatWindow::SetPageSize(int size)
{
    // samp accepts 10-100, /pagesize itself keeps it within 10-20
    if (size >= 10 && size <= 100)
    {
        m_nPageSize = size;
        g_guiSettings.pageSize = size;
        UpdateScrollbar();
    }
}

void CChatWindow::PageUp()
{
    if (m_nMode && m_pScrollbar && !GuiIsMenuVisible() && !(pCmdWindow && pCmdWindow->IsImeActive()))
    {
        int pos = m_pScrollbar->GetTrackPos() - m_nPageSize;
        if (pos < 1)
            pos = 1;
        m_pScrollbar->SetTrackPos(pos);
    }
}

void CChatWindow::PageDown()
{
    if (m_nMode && m_pScrollbar && !GuiIsMenuVisible() && !(pCmdWindow && pCmdWindow->IsImeActive()))
    {
        int pos = m_pScrollbar->GetTrackPos();
        if (pos == 1)
            pos = m_nPageSize;
        else
            pos += m_nPageSize;
        if (pos > MAX_MESSAGES)
            pos = MAX_MESSAGES;
        m_pScrollbar->SetTrackPos(pos);
    }
}

void CChatWindow::ScrollToBottom()
{
    // samp sets 90, the bottom only for the default page size of 10
    if (m_pScrollbar)
        m_pScrollbar->SetTrackPos(MAX_MESSAGES - m_nPageSize);
}

void CChatWindow::Scroll(int delta)
{
    if (m_nMode && m_pScrollbar)
    {
        UINT lines = GetWheelScrollLines();
        m_pScrollbar->Scroll(-(int)(lines * delta));
    }
}

void CChatWindow::FilterOutInvalidChars(char* text)
{
    for (; *text; ++text)
        if (*text > 0 && *text < ' ')
            *text = ' ';
}

void CChatWindow::PushBack()
{
    memmove(m_entry, m_entry + 1, sizeof(ChatEntry) * (MAX_MESSAGES - 1));
    memset(&m_entry[MAX_MESSAGES - 1], 0, sizeof(ChatEntry));
    // every new entry pushes first, so the cached page is redrawn
    ++m_nContentVersion;
}

void CChatWindow::Log(int type, const char* text, const char* prefix)
{
    if (!m_bDoesLogExist)
        return;
    FILE* file = GameFOpen(m_szLogPath, "a");
    if (!file)
        return;
    // the log keeps the server's bytes like samp's, the window's text is utf-8
    char systemText[MAX_MESSAGE_LENGTH * UTF8_MAX_CHAR + 1];
    char systemPrefix[sizeof(ChatEntry::prefix)];
    Utf8ToServer(text, systemText, sizeof(systemText));
    Utf8ToServer(prefix ? prefix : "", systemPrefix, sizeof(systemPrefix));
    char stamp[32] = {0};
    time_t now = time(nullptr);
    tm info;
    if (LocalTime(now, &info))
        strftime(stamp, sizeof(stamp), "[%H:%M:%S]", &info);
    if (type == ENTRY_TYPE_CHAT)
        fprintf(file, "%s <%s> %s\r\n", stamp, systemPrefix, systemText);
    else
        fprintf(file, "%s %s\r\n", stamp, systemText);
    fclose(file);
}

void CChatWindow::AddEntry(int type, const char* text, const char* prefix, uint32 color, uint32 prefixColor)
{
    // samp pushes before the prefix check, a long prefix leaves an empty line
    PushBack();
    if (prefix && Utf8Length(prefix) > 24)
        return;
    ChatEntry* entry = &m_entry[MAX_MESSAGES - 1];
    entry->type = type;
    entry->textColor = color;
    entry->prefixColor = prefixColor;
    entry->timestamp = time(nullptr);
    if (prefix)
    {
        Utf8Copy(entry->prefix, sizeof(entry->prefix) - 1, prefix, 24);
        StrCat(entry->prefix, ":");
    }
    else
        entry->prefix[0] = 0;
    Log(type, text, prefix);
    // long chat lines wrap onto a second entry at a word boundary; lengths count characters, the text is utf-8
    if (type == ENTRY_TYPE_CHAT && Utf8Length(text) > MAX_LINE_LENGTH)
    {
        char line[MAX_LINE_LENGTH * UTF8_MAX_CHAR + 1];
        int end = (int)Utf8Copy(line, sizeof(line), text, MAX_LINE_LENGTH);
        int split = end;
        while (text[split] != ' ' && split)
            --split;
        int skip = 1;
        if (Utf8Length(text + split) - Utf8Length(text + end) > 12)
        {
            split = end;
            skip = 0;
        }
        StrCopyN(entry->text, text, split);
        PushBack();
        entry->type = type;
        entry->textColor = color;
        entry->prefixColor = prefixColor;
        entry->prefix[0] = 0;
        StrCopy(entry->text, text + split + skip);
    }
    else
        StrCopy(entry->text, text);
}

void CChatWindow::AddChatMessage(const char* prefix, uint32 prefixColor, const char* text)
{
    char buffer[MAX_MESSAGE_LENGTH * UTF8_MAX_CHAR + 1];
    Utf8Copy(buffer, sizeof(buffer), text, MAX_MESSAGE_LENGTH);
    FilterOutInvalidChars(buffer);
    AddEntry(ENTRY_TYPE_CHAT, buffer, prefix, m_textColor, prefixColor);
}

void CChatWindow::AddClientMessage(uint32 color, const char* text)
{
    if (Utf8Length(text) > MAX_MESSAGE_LENGTH)
        return;
    char buffer[MAX_MESSAGE_LENGTH * UTF8_MAX_CHAR + 1];
    StrCopy(buffer, text);
    ChatPrepareMessage(buffer, 255, sizeof(buffer));
    FilterOutInvalidChars(buffer);
    AddEntry(ENTRY_TYPE_INFO, buffer, nullptr, (color >> 8) | 0xff000000, 0);
}

void CChatWindow::AddInfoMessage(const char* format, ...)
{
    char text[512];
    va_list args;
    va_start(args, format);
    vsnprintf(text, sizeof(text), format, args);
    va_end(args);
    FilterOutInvalidChars(text);
    AddEntry(ENTRY_TYPE_INFO, text, nullptr, m_infoColor, 0);
}

void CChatWindow::AddDebugMessage(const char* format, ...)
{
    char text[512];
    va_list args;
    va_start(args, format);
    vsnprintf(text, sizeof(text), format, args);
    va_end(args);
    FilterOutInvalidChars(text);
    AddEntry(ENTRY_TYPE_DEBUG, text, nullptr, m_debugColor, 0);
}

void CChatWindow::RenderEntry(const char* text, RECT rect, uint32 color)
{
    CGuiFont* shadow = m_pFontRenderer->m_pShadow;
    CGuiFont* font = m_pFontRenderer->m_pFont;
    const uint32 format = DT_NOCLIP | DT_SINGLELINE;
    if (m_nMode == CHAT_WINDOW_MODE_FULL)
    {
        // black outline from the plain text, two pixels wide above 1280
        static const POINT thin[] = {{0, -1}, {0, 1}, {-1, 0}, {1, 0}};
        static const POINT thick[] = {{0, -2}, {-1, -1}, {1, -1}, {0, 2}, {-1, 1}, {1, 1}, {-2, 0}, {2, 0}};
        const POINT* offsets = thin;
        int count = 4;
        if (GuiScreenWidth() > 1280)
        {
            offsets = thick;
            count = 8;
        }
        for (int i = 0; i < count; i++)
        {
            RECT moved = {rect.left + offsets[i].x, rect.top + offsets[i].y, rect.right + offsets[i].x, rect.bottom + offsets[i].y};
            shadow->DrawTextPlain(text, -1, &moved, format, 0xff000000);
        }
    }
    font->DrawTextA(true, text, (int)strlen(text), &rect, format, color | 0xff000000);
}

void CChatWindow::Render()
{
    RECT rect = {45, 10, 550, 110}, measure;
    char stamp[65];
    if (m_pScrollbar->GetTrackPos() < 1)
        m_pScrollbar->SetTrackPos(1);
    int pos = m_pScrollbar->GetTrackPos();
    if (pos < 1)
        pos = 1;
    for (unsigned int line = 0; line < m_nPageSize && pos < MAX_MESSAGES; ++line, ++pos)
    {
        ChatEntry& entry = m_entry[pos];
        stamp[0] = 0;
        if (m_bTimestamps)
        {
            tm info;
            if (LocalTime(entry.timestamp, &info))
                strftime(stamp, sizeof(stamp), "[%H:%M:%S]", &info);
        }
        switch (entry.type)
        {
            case ENTRY_TYPE_CHAT:
                if (m_bTimestamps && stamp[0] && entry.prefix[0])
                {
                    RenderEntry(stamp, rect, entry.textColor);
                    rect.left = m_nTimestampWidth + 50;
                }
                if (entry.prefix[0])
                {
                    measure = rect;
                    m_pFontRenderer->m_pFont->DrawTextA(false, entry.prefix, -1, &measure, DT_CALCRECT, 0xff000000);
                    RenderEntry(entry.prefix, rect, entry.prefixColor);
                    rect.left += measure.right - measure.left + 5;
                }
                RenderEntry(entry.text, rect, entry.textColor);
                break;
            case ENTRY_TYPE_INFO:
            case ENTRY_TYPE_DEBUG:
                if (m_bTimestamps && stamp[0])
                {
                    RenderEntry(stamp, rect, entry.textColor);
                    rect.left = m_nTimestampWidth + 50;
                }
                RenderEntry(entry.text, rect, entry.textColor);
                break;
        }
        rect.top += m_nCharHeight + 1;
        rect.bottom = rect.top + m_nCharHeight + 1;
        rect.left = 45;
    }
    m_nWindowBottom = rect.bottom;
}

void CChatWindow::Draw()
{
    if (!m_pScrollbar)
        return;
    bool inputOpen = pCmdWindow && pCmdWindow->m_bEnabled;
    if (!m_nMode || (m_pScrollbar->GetTrackPos() == MAX_MESSAGES - (int)m_nPageSize && !inputOpen))
        m_pScrollbar->SetVisible(false);
    else
        m_pScrollbar->SetVisible(true);
    if (!m_nMode)
        return;
    // samp's default mode draws the page into a surface only when it changed, directmode 1 every frame
    if (!g_guiSettings.directMode && UpdateCache())
    {
        float offset = GuiPixelOffset();
        float x1 = (float)m_pCacheRaster->width, y1 = (float)m_pCacheRaster->height;
        rw::RWDEVICE::Im2DVertex verts[6];
        GuiSetVertex(verts[0], offset, offset, 0.0f, 0.0f, 0xffffffff);
        GuiSetVertex(verts[1], x1 + offset, offset, 1.0f, 0.0f, 0xffffffff);
        GuiSetVertex(verts[2], offset, y1 + offset, 0.0f, 1.0f, 0xffffffff);
        GuiSetVertex(verts[3], x1 + offset, offset, 1.0f, 0.0f, 0xffffffff);
        GuiSetVertex(verts[4], x1 + offset, y1 + offset, 1.0f, 1.0f, 0xffffffff);
        GuiSetVertex(verts[5], offset, y1 + offset, 0.0f, 1.0f, 0xffffffff);
        // the surface holds premultiplied colour, as the glyphs that went into it
        rw::SetRenderState(rw::VERTEXALPHA, TRUE);
        rw::SetRenderState(rw::SRCBLEND, rw::BLENDONE);
        rw::SetRenderState(rw::DESTBLEND, rw::BLENDINVSRCALPHA);
        rw::SetRenderState(rw::TEXTUREFILTER, rw::Texture::NEAREST);
        rw::SetRenderState(rw::TEXTUREADDRESS, rw::Texture::CLAMP);
        rw::SetRenderStatePtr(rw::TEXTURERASTER, m_pCacheRaster);
        rw::im2d::RenderPrimitive(rw::PRIMTYPETRILIST, verts, 6);
        rw::SetRenderState(rw::SRCBLEND, rw::BLENDSRCALPHA);
        return;
    }
    // deviation: the shadow and text glyphs are batched per font, the shadows all go under the text
    CGuiFont* shadow = m_pFontRenderer->m_pShadow;
    CGuiFont* font = m_pFontRenderer->m_pFont;
    shadow->BeginBatch();
    font->BeginBatch();
    Render();
    shadow->EndBatch();
    font->EndBatch();
}

void CChatWindow::ReleaseCache()
{
    if (m_pCacheCamera)
    {
        rw::Frame* frame = m_pCacheCamera->getFrame();
        m_pCacheCamera->setFrame(nullptr);
        if (frame)
            frame->destroy();
        m_pCacheCamera->frameBuffer = nullptr;
        m_pCacheCamera->destroy();
        m_pCacheCamera = nullptr;
    }
    if (m_pCacheRaster)
    {
        m_pCacheRaster->destroy();
        m_pCacheRaster = nullptr;
    }
    m_bCacheValid = false;
}

// redraws the cached page when anything it shows changed, false when there's no surface to draw
bool CChatWindow::UpdateCache()
{
    rw::Camera* current = (rw::Camera*)rw::engine->currentCamera;
    if (!current || !Scene.camera)
        return false;
    if (m_pScrollbar->GetTrackPos() < 1)
        m_pScrollbar->SetTrackPos(1);
    // the page reaches 10 + pagesize lines down, the outline and descenders a little further
    int width = GuiScreenWidth();
    int height = 10 + ((int)m_nPageSize + 1) * (m_nCharHeight + 1) + 4;
    if (height > GuiScreenHeight())
        height = GuiScreenHeight();
    if (width <= 0 || height <= 0)
        return false;
    if (m_pCacheRaster && (m_pCacheRaster->width != width || m_pCacheRaster->height != height))
        ReleaseCache();
    if (!m_pCacheRaster)
    {
        m_pCacheRaster = rw::Raster::create(width, height, 32, rw::Raster::CAMERATEXTURE | rw::Raster::C8888);
        if (!m_pCacheRaster)
            return false;
        m_bCacheValid = false;
    }
    if (!m_pCacheCamera)
    {
        m_pCacheCamera = rw::Camera::create();
        if (!m_pCacheCamera)
            return false;
        m_pCacheCamera->setFrame(rw::Frame::create());
        m_pCacheCamera->setProjection(rw::Camera::PARALLEL);
    }

    uintptr_t key[9] = {m_nContentVersion,        (uintptr_t)m_pScrollbar->GetTrackPos(), (uintptr_t)m_nMode, m_nPageSize, m_bTimestamps, (uintptr_t)m_pFontRenderer->m_pFont,
                        (uintptr_t)m_nCharHeight, (uintptr_t)(GuiScreenWidth() > 1280),   (uintptr_t)height};
    if (m_bCacheValid && memcmp(key, m_cacheKey, sizeof(key)) == 0)
        return true;
    memcpy(m_cacheKey, key, sizeof(key));
    m_bCacheValid = true;
    ZoneScopedN("chat redraw");

    // a z-less camera on the surface, the game's camera goes back on afterwards
    m_pCacheCamera->frameBuffer = m_pCacheRaster;
    m_pCacheCamera->zBuffer = nullptr;
    m_pCacheCamera->setNearPlane(Scene.camera->nearPlane);
    m_pCacheCamera->setFarPlane(Scene.camera->farPlane);
    rw::RGBA clear = {0, 0, 0, 0};
    m_pCacheCamera->clear(&clear, rw::Camera::CLEARIMAGE);
    m_pCacheCamera->beginUpdate();
    uint32 zTest = rw::GetRenderState(rw::ZTESTENABLE), zWrite = rw::GetRenderState(rw::ZWRITEENABLE);
    rw::SetRenderState(rw::ZTESTENABLE, FALSE);
    rw::SetRenderState(rw::ZWRITEENABLE, FALSE);
    CGuiFont* shadow = m_pFontRenderer->m_pShadow;
    CGuiFont* font = m_pFontRenderer->m_pFont;
    shadow->BeginBatch();
    font->BeginBatch();
    Render();
    shadow->EndBatch();
    font->EndBatch();
    m_pCacheCamera->endUpdate();
    m_pCacheCamera->frameBuffer = nullptr;
    current->beginUpdate();
    rw::SetRenderState(rw::ZTESTENABLE, zTest);
    rw::SetRenderState(rw::ZWRITEENABLE, zWrite);
    return true;
}

int ChatPrepareMessage(char* text, int maximumLength, int size)
{
    // expands ~k~ key tokens with the game's own routine; the limits count utf-8 characters
    if (!text || Utf8Length(text) >= 400 || !strstr(text, "~k~"))
        return 0;
    char buffer[2049 * UTF8_MAX_CHAR];
    StrCopy(buffer, text);
    CMessages::InsertPlayerControlKeysInString(buffer);
    int length = (int)strlen(buffer);
    if ((int)Utf8Length(buffer) > maximumLength || length >= size)
        return 0;
    memcpy(text, buffer, length + 1);
    return length;
}
