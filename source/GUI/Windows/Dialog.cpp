#include "Dialog.h"

#include "../../Core/Charset.h"
#include "../../Core/MemoryMgr.h"
#include "../ClientConfig.h"
#include "../DXUT/DXUTGui.h"
#include "../DXUT/FontRender.h"
#include "../Gui.h"
#include "CmdWindow.h"
#include "ScoreBoard.h"

#include <string.h>

CDialog* pDialog;

enum
{
    ID_INPUT = 19,
    ID_BUTTON1 = 20,
    ID_BUTTON2 = 21
};

CDialog::CDialog()
{
    m_nX = m_nY = 0;
    m_nWidth = 600;
    m_nHeight = 300;
    m_nButtonWidth = 100;
    m_nButtonHeight = 30;
    m_pDialog = nullptr;
    m_pList = nullptr;
    m_pInput = nullptr;
    m_bActive = FALSE;
    m_nType = m_nId = 0;
    m_szText = nullptr;
    m_nTextWidth = m_nTextHeight = 0;
    memset(m_szTitle, 0, sizeof(m_szTitle));
    m_bServerSide = FALSE;
    m_nColumnCount = 0;
    memset(m_szColumnTitles, 0, sizeof(m_szColumnTitles));
    memset(m_nColumnWidths, 0, sizeof(m_nColumnWidths));
    m_pResponseProc = nullptr;
    m_pClientResponseProc = nullptr;
}

CDialog::~CDialog()
{
    CMemoryMgr::Free(m_szText);
}

void CDialog::ResetDialogControls(CDXUTDialog* dialog)
{
    m_pDialog = dialog;
    if (!dialog)
        return;
    m_pList = new CDXUTListBox(dialog);
    dialog->AddControl(m_pList);
    m_pList->SetLocation(10, 10);
    m_pList->SetSize(m_nWidth, m_nHeight - 100);
    m_pList->OnInit();
    m_pList->GetElement(0)->TextureColor.Init(0xc8ffffff, 0xc8808080, 0);
    m_pList->m_nColumnCount = 0;
    m_pList->SetEnabled(false);
    m_pList->SetVisible(false);
    dialog->AddButton(ID_BUTTON1, "BUTTON1", 10, 5, m_nButtonWidth, m_nButtonHeight, 0, false);
    dialog->AddButton(ID_BUTTON2, "BUTTON2", 110, 5, m_nButtonWidth, m_nButtonHeight, 0, false);
    dialog->AddIMEEditBox(ID_INPUT, "", 10, 175, 570, 40, true, &m_pInput);
    if (g_pConfig && g_pConfig->GetIntValue("ime"))
    {
        InputEnableIme(true);
        InputResetIme();
    }
    m_pInput->GetElement(0)->TextureColor.Init(0xf0050505, 0xc8808080, 0);
    m_pInput->SetTextColor(0xffffffff);
    m_pInput->SetCaretColor(0xff969696);
    m_pInput->SetSelectedBackColor(0xffb92228);
    m_pInput->SetSelectedTextColor(0xff0a0a0f);
    m_pInput->SetEnabled(false);
    m_pInput->SetVisible(false);
}

bool CDialog::IsInputHidden()
{
    if (m_pInput)
        return ChatImeActive();
    return false;
}

RECT* CDialog::GetRect(RECT* rect)
{
    rect->left = m_nX;
    rect->right = m_nX + m_nWidth;
    rect->top = m_nY;
    rect->bottom = m_nY + m_nHeight;
    return rect;
}

int CDialog::GetTextWidth(const char* text)
{
    CGuiFont* font = m_pDialog->GetFont(1)->pFont;
    RECT rect = {0, 0, 0, 0};
    char buffer[256 * UTF8_MAX_CHAR + 1];
    if (text && *text && font)
    {
        Utf8Copy(buffer, sizeof(buffer), text, 256);
        ChatStripColorTags(buffer);
        font->DrawTextA(false, buffer, -1, &rect, DT_CALCRECT | DT_NOCLIP | DT_EXPANDTABS, 0xffffffff);
        return rect.right - rect.left;
    }
    return -1;
}

int CDialog::GetFontHeight()
{
    return m_pDialog->GetFont(1)->nHeight;
}

const char* CDialog::CopyColumn(const char* text, char* output, int limit)
{
    while (*text == '\t')
        ++text;
    int n = 0, count = 0;
    while (*text && count < limit && *text != '\n' && *text != '\t')
    {
        const size_t length = Utf8CharLength(text);
        memcpy(output + n, text, length);
        n += (int)length;
        text += length;
        ++count;
    }
    output[n] = 0;
    if (!*text || *text == '\n')
        return nullptr;
    return text;
}

const char* CDialog::CopyLine(const char* text, char* output, int limit)
{
    int n = 0, count = 0;
    while (*text && count < limit && *text != '\n')
    {
        const size_t length = Utf8CharLength(text);
        memcpy(output + n, text, length);
        n += (int)length;
        text += length;
        ++count;
    }
    output[n] = 0;
    return *text ? text : nullptr;
}

void CDialog::Hide()
{
    GuiSetCursorMode(0, false);
    if (m_pDialog)
        m_pDialog->SetVisible(false);
    m_bActive = FALSE;
}

void CDialog::Recalc()
{
    if (m_nWidth < m_nButtonWidth * 2 + 30)
        m_nWidth = m_nButtonWidth * 2 + 30;
    m_pDialog->SetSize(m_nWidth, m_nHeight);
    m_nX = GuiScreenWidth() / 2 - m_nWidth / 2;
    m_nY = GuiScreenHeight() / 2 - m_nHeight / 2;
    m_pDialog->SetLocation(m_nX, m_nY);
    int contentHeight = m_nHeight - m_pDialog->GetCaptionHeight();
    if (m_pDialog->GetControl(ID_BUTTON2, DXUT_CONTROL_BUTTON)->GetVisible())
    {
        m_pDialog->GetControl(ID_BUTTON1, DXUT_CONTROL_BUTTON)->SetLocation(m_nWidth / 2 - m_nButtonWidth - 10, contentHeight - m_nButtonHeight - 5);
        m_pDialog->GetControl(ID_BUTTON2, DXUT_CONTROL_BUTTON)->SetLocation(m_nWidth / 2 + 10, contentHeight - m_nButtonHeight - 5);
    }
    else
    {
        m_pDialog->GetControl(ID_BUTTON1, DXUT_CONTROL_BUTTON)->SetLocation(m_nWidth / 2 - m_nButtonWidth / 2, contentHeight - m_nButtonHeight - 5);
    }
    int editHeight = 14 - (int)(m_pDialog->GetFont(0)->nHeight * -1.5f);
    m_pInput->SetSize(m_nWidth - 10, editHeight);
    int editFontOffset = (int)(m_pDialog->GetFont(0)->nHeight * 1.5f);
    m_pInput->SetLocation(5, contentHeight - editFontOffset - m_nButtonHeight - 24);
}

void CDialog::Draw()
{
    if (!m_bActive || (pCmdWindow && pCmdWindow->m_bEnabled) || (pScoreBoard && pScoreBoard->m_bToggle))
        return;
    GuiSetCursorMode(2, false);
    if (!m_pDialog)
        return;
    m_pDialog->OnRender(10.0f);
    RECT rect;
    GetRect(&rect);
    if (m_szText && (m_nType == DIALOG_STYLE_INPUT || m_nType == DIALOG_STYLE_MSGBOX || m_nType == DIALOG_STYLE_PASSWORD))
    {
        rect.left += 20;
        rect.top += m_pDialog->GetCaptionHeight() + 5;
        pDefaultFont->DrawLittleText(m_szText, rect, DT_NOCLIP | DT_EXPANDTABS, 0xffa9c4e4, true);
        return;
    }
    if (m_nType == DIALOG_STYLE_TABLIST_HEADERS)
    {
        rect.top += m_pDialog->GetCaptionHeight() + 3;
        int left = rect.left + 16;
        for (int i = 0; i < m_nColumnCount; ++i)
        {
            rect.left = left;
            pDefaultFont->DrawLittleText(m_szColumnTitles[i], rect, DT_NOCLIP | DT_SINGLELINE, 0xffa9c4e4, true);
            left += m_nColumnWidths[i];
        }
    }
}

bool CDialog::PopulateList(const char* text, SIZE* size)
{
    m_pList->RemoveAllItems();
    m_pList->m_nColumnCount = 0;
    int widest = 0, totalHeight = 0, row = 0;
    while (text && *text)
    {
        char line[256 * UTF8_MAX_CHAR + 1] = {0};
        text = CopyLine(text, line, 256);
        if (line[0])
        {
            int measured = GetTextWidth(line);
            if (measured > widest)
                widest = measured;
            totalHeight += GetFontHeight();
            m_pList->AddItem(line, (void*)(INT_PTR)row, (uint32)-1);
            ++row;
        }
        if (!text)
            break;
        if (*text == '\n')
            ++text;
    }
    if (size)
    {
        size->cx = widest + 20;
        size->cy = totalHeight;
    }
    return TRUE;
}

int CDialog::PopulateTable(const char* text, SIZE* size, bool header)
{
    m_pList->RemoveAllItems();
    m_pList->m_nColumnCount = 0;
    int widths[4] = {0, 0, 0, 0};
    char cell[128 * UTF8_MAX_CHAR + 1];
    char line[256 * UTF8_MAX_CHAR + 1] = {0};
    int totalHeight = 0;
    const char* cursor = text;
    const char* next = CopyLine(text, line, 256);
    if (header)
        cursor = next;
    if (!line[0])
        return -1;
    int columns = 0;
    const char* column = line;
    do
    {
        if (columns >= 4)
            break;
        memset(cell, 0, sizeof(cell));
        column = CopyColumn(column, cell, 128);
        memset(m_szColumnTitles[columns], 0, sizeof(m_szColumnTitles[columns]));
        if (header)
        {
            StrCopy(m_szColumnTitles[columns], cell);
            int measured = GetTextWidth(cell);
            if (measured > widths[columns])
                widths[columns] = measured;
        }
        ++columns;
    }
    while (column);
    m_nColumnCount = columns;
    m_pList->m_nColumnCount = columns - 1;
    int row = 0;
    while (cursor && *cursor)
    {
        memset(line, 0, sizeof(line));
        cursor = CopyLine(cursor, line, 256);
        bool added = false;
        if (line[0])
        {
            int col = 0;
            column = line;
            do
            {
                // one cell past the columns isn't shown but still widens the window, samp overruns widths on a fifth
                if (col > m_nColumnCount || col >= 4)
                    break;
                memset(cell, 0, sizeof(cell));
                column = CopyColumn(column, cell, 128);
                int measured = GetTextWidth(cell);
                if (measured > widths[col])
                    widths[col] = measured;
                if (col == 0)
                {
                    m_pList->AddItem(cell, (void*)(INT_PTR)row, (uint32)-1);
                    added = true;
                    totalHeight += GetFontHeight();
                }
                else
                    m_pList->SetSubItemText(row, col - 1, cell);
                ++col;
            }
            while (column);
        }
        if (added)
            ++row;
        if (!cursor)
            break;
        if (*cursor == '\n')
            ++cursor;
    }
    for (int i = 0; i < 3; i++)
    {
        m_pList->m_nColumnWidth[i] = widths[i] + 20;
        m_nColumnWidths[i] = widths[i] + 20;
    }
    if (size)
    {
        size->cx = widths[0] + widths[1] + widths[2] + widths[3] + 80;
        size->cy = totalHeight;
    }
    return 1;
}

void CDialog::MeasureContent()
{
    FontSize measured = pDefaultFont->GetLittleTextScreenSize(m_szText, DT_EXPANDTABS);
    m_nTextWidth = measured.cx;
    m_nTextHeight = measured.cy;
    if (m_szTitle[0])
        m_pDialog->SetCaptionHeight(pDefaultFont->GetTextScreenSize("Y", 0).cy + 4);

    SIZE size = {0, 0};
    switch (m_nType)
    {
        case DIALOG_STYLE_MSGBOX:
            m_nWidth = m_nTextWidth + 40;
            m_nHeight = m_pDialog->GetCaptionHeight() + m_nTextHeight + m_nButtonHeight + 25;
            m_pInput->SetVisible(false);
            m_pInput->SetEnabled(false);
            m_pList->SetVisible(false);
            m_pList->SetEnabled(false);
            break;
        case DIALOG_STYLE_INPUT:
        case DIALOG_STYLE_PASSWORD:
        {
            m_nWidth = m_nTextWidth + 40;
            int editHeight = (int)(m_pDialog->GetFont(1)->nHeight * 1.6f + 14.0f);
            m_nHeight = editHeight + m_nTextHeight + m_nButtonHeight + m_pDialog->GetCaptionHeight() + 25;
            m_pInput->SetVisible(true);
            m_pInput->SetEnabled(true);
            m_pInput->SetPasswordMode(m_nType == DIALOG_STYLE_PASSWORD);
            m_pList->SetVisible(false);
            m_pList->SetEnabled(false);
            break;
        }
        case DIALOG_STYLE_LIST:
        {
            PopulateList(m_szText, &size);
            m_nWidth = size.cx + 40;
            if (m_nWidth < 400)
                m_nWidth = 400;
            if (m_nWidth > 800)
                m_nWidth = 800;
            if (m_nWidth < m_nButtonWidth * 2 + 30)
                m_nWidth = m_nButtonWidth * 2 + 30;
            int listHeight = size.cy + m_pList->m_nBorder * 2;
            if (listHeight < 200)
                listHeight = 200;
            else if (listHeight > 400)
                listHeight = 400;
            m_nHeight = m_pDialog->GetCaptionHeight() + m_nButtonHeight + listHeight + 15;
            m_pList->SetLocation(5, 5);
            m_pList->SetSize(m_nWidth - 10, listHeight);
            m_pInput->SetVisible(false);
            m_pInput->SetEnabled(false);
            m_pList->SetVisible(true);
            m_pList->SetEnabled(true);
            m_pList->UpdateRects();
            break;
        }
        case DIALOG_STYLE_TABLIST:
        case DIALOG_STYLE_TABLIST_HEADERS:
        {
            bool header = m_nType == DIALOG_STYLE_TABLIST_HEADERS;
            PopulateTable(m_szText, &size, header);
            m_nWidth = size.cx + 40;
            if (m_nWidth < 400)
            {
                m_nWidth = 400;
                int columns = m_pList->m_nColumnCount;
                if (columns > 0)
                {
                    int extra = (360 - size.cx) / columns;
                    for (int i = 0; i < columns && i < 3; i++)
                    {
                        m_nColumnWidths[i] += extra;
                        m_pList->m_nColumnWidth[i] += extra;
                    }
                }
            }
            if (m_nWidth < m_nButtonWidth * 2 + 30)
                m_nWidth = m_nButtonWidth * 2 + 30;
            int listHeight = size.cy + m_pList->m_nBorder * 2;
            if (listHeight < 200)
                listHeight = 200;
            else if (listHeight > 400)
                listHeight = 400;
            if (header)
            {
                FontSize headerSize = pDefaultFont->GetLittleTextScreenSize("Y", 0);
                m_nHeight = m_pDialog->GetCaptionHeight() + m_nButtonHeight + headerSize.cy + listHeight + 15;
                m_pList->SetLocation(5, headerSize.cy + 5);
            }
            else
            {
                m_nHeight = m_pDialog->GetCaptionHeight() + m_nButtonHeight + listHeight + 15;
                m_pList->SetLocation(5, 5);
            }
            m_pList->SetSize(m_nWidth - 10, listHeight);
            m_pInput->SetVisible(false);
            m_pInput->SetEnabled(false);
            m_pList->SetVisible(true);
            m_pList->SetEnabled(true);
            m_pList->UpdateRects();
            break;
        }
    }
}

void CDialog::ResetFonts()
{
    if (!m_bActive)
        return;
    int selection = m_pList->GetSelectedIndex(-1);
    MeasureContent();
    if (selection >= 0)
        m_pList->SelectItem(selection);
    Recalc();
}

void CDialog::Show(int id, int type, const char* title, const char* text, const char* button1, const char* button2, bool serverSide)
{
    if (id < 0)
    {
        if (m_bActive)
            Hide();
        return;
    }
    if (!m_pDialog)
        return;
    if (pCmdWindow && pCmdWindow->m_bEnabled)
        pCmdWindow->Close();
    if (!title)
        title = "";
    if (!text)
        text = "";
    if (!button1)
        button1 = "";
    if (!button2)
        button2 = "";

    m_nId = id;
    m_nType = type;
    m_bServerSide = serverSide;
    memset(m_szTitle, 0, sizeof(m_szTitle));
    Utf8Copy(m_szTitle, sizeof(m_szTitle), title, 64);
    CMemoryMgr::Free(m_szText);
    size_t length = strlen(text);
    m_szText = (char*)CMemoryMgr::Calloc(1, length + 64, 0);
    if (!m_szText)
        return;
    memcpy(m_szText, text, length + 1);
    if (title[0])
    {
        // samp leaves the old caption when the new one is empty
        m_pDialog->SetCaptionText(title);
        m_pDialog->EnableCaption(true);
    }
    if (type == DIALOG_STYLE_INPUT || type == DIALOG_STYLE_PASSWORD)
        m_pInput->SetText("", false);
    MeasureContent();

    bool second = button2[0] != 0;
    ((CDXUTStatic*)m_pDialog->GetControl(ID_BUTTON1, DXUT_CONTROL_BUTTON))->SetText(button1);
    ((CDXUTStatic*)m_pDialog->GetControl(ID_BUTTON2, DXUT_CONTROL_BUTTON))->SetText(second ? button2 : "");
    m_pDialog->GetControl(ID_BUTTON2, DXUT_CONTROL_BUTTON)->SetVisible(second);
    m_pDialog->SetVisible(true);
    if (type == DIALOG_STYLE_INPUT || type == DIALOG_STYLE_PASSWORD)
        m_pDialog->RequestFocus(m_pInput);
    if (type == DIALOG_STYLE_LIST || type == DIALOG_STYLE_TABLIST || type == DIALOG_STYLE_TABLIST_HEADERS)
    {
        m_pDialog->RequestFocus(m_pList);
        m_pList->SelectItem(0);
    }
    Recalc();
    m_bActive = TRUE;
}

void CDialog::Close(char response)
{
    if (!m_bActive)
        return;
    char reply[128 * UTF8_MAX_CHAR + 1] = {0};
    int selection = -1;
    if (m_nType == DIALOG_STYLE_INPUT || m_nType == DIALOG_STYLE_PASSWORD)
        Utf8Copy(reply, sizeof(reply), m_pInput->GetText(), 128);
    else if (m_nType == DIALOG_STYLE_LIST || m_nType == DIALOG_STYLE_TABLIST || m_nType == DIALOG_STYLE_TABLIST_HEADERS)
    {
        selection = m_pList->GetSelectedIndex(-1);
        DXUTListBoxItem* item = m_pList->GetItem(m_pList->GetSelectedIndex(-1));
        if (item)
            Utf8Copy(reply, sizeof(reply), item->strText, 128);
        ChatStripColorTags(reply);
    }
    if (m_bServerSide && m_pResponseProc)
        m_pResponseProc((uint16)m_nId, (uint8)response, (uint16)selection, reply);
    else if (!m_bServerSide && m_pClientResponseProc)
        m_pClientResponseProc((uint16)m_nId, (uint8)response, (uint16)selection, reply);
    Hide();
}

// samp's server dxut dialog MsgProc, the window procedure checks it is up and acts on the result
bool CDialog::MsgProc(UINT message, WPARAM wparam, LPARAM lparam)
{
    if (!m_bActive || !m_pDialog)
        return FALSE;
    return m_pDialog->MsgProc(DXUTGetHWND(), message, wparam, lparam) ? TRUE : FALSE;
}
