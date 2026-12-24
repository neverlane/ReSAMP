// the plugins' side of sa-mp's screen, and windows and fonts of their own
#include "../GUI/DXUT/DXUTGui.h"
#include "../GUI/DXUT/FontRender.h"
#include "../GUI/DXUT/GuiBase.h"
#include "../GUI/Gui.h"
#include "../GUI/Labels/Label.h"
#include "../GUI/TextDraw/TextDraw.h"
#include "../GUI/Windows/ChatWindow.h"
#include "../GUI/Windows/CmdWindow.h"
#include "../GUI/Windows/Dialog.h"
#include "../GUI/Windows/ScoreBoard.h"
#include "../Network/NetGame.h"
#include "../Network/Pools/LabelPool.h"
#include "../Network/Pools/TextDrawPool.h"
#include "PluginApi.h"
#include "PluginManager.h"

#include <SDL3/SDL_stdinc.h>

#include <algorithm>
#include <string.h>
#include <string>
#include <vector>

// sampfuncs' dialogs' own
#define WINDOW_COLOR 0x960A0A0A
#define CHAT_PREFIX_LENGTH 24

// 0xAARRGGBB here, rgba in the label pool
static uint32 ArgbToRgba(uint32 color)
{
    return (color << 8) | (color >> 24);
}

// the textdraws' are abgr
static uint32 SwapRedBlue(uint32 color)
{
    return (color & 0xff00ff00) | ((color >> 16) & 0xff) | ((color & 0xff) << 16);
}

static CLabelPool* GetLabelPool()
{
    return pNetGame ? pNetGame->GetLabelPool() : NULL;
}

static CTextDrawPool* GetTextDrawPool()
{
    return pNetGame ? pNetGame->GetTextDrawPool() : NULL;
}

static uint8 GetAlign(const TextDrawData& format)
{
    if (format.alignRight)
        return 3;
    if (format.centered)
        return 2;
    return format.alignLeft ? 1 : 0;
}

static bool HasList()
{
    return pDialog && pDialog->m_pList && (pDialog->m_nType == DIALOG_STYLE_LIST || pDialog->m_nType == DIALOG_STYLE_TABLIST || pDialog->m_nType == DIALOG_STYLE_TABLIST_HEADERS);
}

static bool HasInput()
{
    return pDialog && pDialog->m_pInput && (pDialog->m_nType == DIALOG_STYLE_INPUT || pDialog->m_nType == DIALOG_STYLE_PASSWORD);
}

class CPluginSampScreen final : public ISampScreen
{
public:
    bool IsChatInputOpen() override
    {
        return pCmdWindow && pCmdWindow->IsActive();
    }

    void OpenChatInput(bool open) override
    {
        if (pCmdWindow && open)
            pCmdWindow->Open();
        else if (pCmdWindow)
            pCmdWindow->Close();
    }

    const char* GetChatInput() override
    {
        return pCmdWindow && pCmdWindow->m_pEditbox ? Return(pCmdWindow->m_pEditbox->GetText()) : NULL;
    }

    void SetChatInput(const char* text) override
    {
        if (pCmdWindow && pCmdWindow->m_pEditbox)
            pCmdWindow->m_pEditbox->SetText(PluginApiToUtf8(text).c_str(), false);
    }

    void ProcessChatInput(const char* text) override
    {
        if (pCmdWindow)
            pCmdWindow->ProcessText(PluginApiToUtf8(text).c_str());
    }

    void AddChatMessage(const char* text, uint32_t rgb) override
    {
        // the chat takes the rpc's rgba
        if (pChatWindow)
            pChatWindow->AddClientMessage(rgb << 8, PluginApiToUtf8(text).c_str());
    }

    bool GetChatLine(int32_t line, ReSAMPChatLine* data) override
    {
        CChatWindow::ChatEntry* pEntry = GetEntry(line);
        if (!pEntry)
            return false;
        data->text = Return(pEntry->text);
        m_prefix = PluginApiFromUtf8(pEntry->prefix);
        data->prefix = m_prefix.c_str();
        data->argb = pEntry->textColor;
        data->prefixArgb = pEntry->prefixColor;
        return true;
    }

    bool SetChatLine(int32_t line, const ReSAMPChatLine* data) override
    {
        CChatWindow::ChatEntry* pEntry = GetEntry(line);
        if (!pEntry)
            return false;
        pEntry->textColor = data->argb;
        pEntry->prefixColor = data->prefixArgb;
        Utf8Copy(pEntry->text, sizeof(pEntry->text), PluginApiToUtf8(data->text).c_str(), CChatWindow::MAX_MESSAGE_LENGTH);
        Utf8Copy(pEntry->prefix, sizeof(pEntry->prefix), PluginApiToUtf8(data->prefix).c_str(), CHAT_PREFIX_LENGTH);
        pChatWindow->m_nContentVersion++;
        return true;
    }

    int32_t GetChatMode() override
    {
        return pChatWindow ? pChatWindow->GetMode() : CHAT_WINDOW_MODE_OFF;
    }

    void SetChatMode(int32_t mode) override
    {
        if (!pChatWindow || mode < CHAT_WINDOW_MODE_OFF || mode > CHAT_WINDOW_MODE_FULL)
            return;
        pChatWindow->m_nMode = mode;
        pChatWindow->m_nContentVersion++;
    }

    bool IsScoreboardOpen() override
    {
        return pScoreBoard && pScoreBoard->m_bToggle;
    }

    void OpenScoreboard(bool open) override
    {
        if (pScoreBoard && open)
            pScoreBoard->Enable();
        else if (pScoreBoard)
            pScoreBoard->Close(true);
    }

    bool HasDialog() override
    {
        return pDialog != NULL;
    }

    void ShowDialog(int32_t id, int32_t style, const char* title, const char* text, const char* button1, const char* button2) override
    {
        if (pDialog)
            pDialog->Show(id, style, PluginApiToUtf8(title).c_str(), PluginApiToUtf8(text).c_str(), PluginApiToUtf8(button1).c_str(), PluginApiToUtf8(button2).c_str(), false);
    }

    void CloseDialog(int32_t button) override
    {
        if (pDialog)
            pDialog->Close((char)button);
    }

    bool IsDialogOpen() override
    {
        return pDialog && pDialog->IsActive();
    }

    int32_t GetDialogId() override
    {
        return pDialog ? pDialog->m_nId : -1;
    }

    int32_t GetDialogStyle() override
    {
        return pDialog ? pDialog->m_nType : -1;
    }

    const char* GetDialogTitle() override
    {
        return pDialog ? Return(pDialog->m_szTitle) : NULL;
    }

    const char* GetDialogText() override
    {
        return pDialog && pDialog->m_szText ? Return(pDialog->m_szText) : NULL;
    }

    const char* GetDialogInput() override
    {
        return HasInput() ? Return(pDialog->m_pInput->GetText()) : NULL;
    }

    bool SetDialogInput(const char* text) override
    {
        if (!HasInput())
            return false;
        pDialog->m_pInput->SetText(PluginApiToUtf8(text).c_str(), false);
        return true;
    }

    int32_t GetNumDialogItems() override
    {
        return HasList() ? pDialog->m_pList->m_Items.GetSize() : -1;
    }

    const char* GetDialogItem(int32_t item) override
    {
        DXUTListBoxItem* pItem = HasList() ? pDialog->m_pList->GetItem(item) : NULL;
        return pItem ? Return(pItem->strText) : NULL;
    }

    int32_t GetDialogSelection() override
    {
        return HasList() ? pDialog->m_pList->GetSelectedIndex(-1) : -1;
    }

    bool SelectDialogItem(int32_t item) override
    {
        if (!HasList())
            return false;
        pDialog->m_pList->SelectItem(item);
        return true;
    }

    bool IsDialogClientSide() override
    {
        return pDialog && !pDialog->m_bServerSide;
    }

    void SetDialogClientSide(bool clientSide) override
    {
        if (pDialog)
            pDialog->m_bServerSide = !clientSide;
    }

    bool GetLabel(int32_t id, ReSAMPLabel* label) override
    {
        CLabelPool* pPool = GetLabelPool();
        TEXT_LABELS* pLabel = pPool && id >= 0 && id < MAX_LABELS ? pPool->GetSlot((uint16)id) : NULL;
        if (!pLabel)
            return false;
        label->text = Return(pLabel->text);
        label->argb = pLabel->color;
        label->position[0] = pLabel->pos.x;
        label->position[1] = pLabel->pos.y;
        label->position[2] = pLabel->pos.z;
        label->distance = pLabel->drawDistance;
        label->throughWalls = !pLabel->useLineOfSight;
        label->player = pLabel->attachedToPlayerID;
        label->vehicle = pLabel->attachedToVehicleID;
        return true;
    }

    int32_t SetLabel(int32_t id, const ReSAMPLabel* label) override
    {
        CLabelPool* pPool = GetLabelPool();
        if (!pPool || id >= MAX_LABELS)
            return -1;
        if (id < 0)
        {
            id = MAX_LABELS - 1;
            while (id >= 0 && pPool->GetSlotState((uint16)id))
                id--;
            if (id < 0)
                return -1;
        }
        CVector pos(label->position[0], label->position[1], label->position[2]);
        pPool->New((uint16)id, PluginApiToUtf8(label->text).c_str(), ArgbToRgba(label->argb), pos, label->distance, !label->throughWalls, label->player, label->vehicle);
        return pPool->GetSlotState((uint16)id) ? id : -1;
    }

    bool RemoveLabel(int32_t id) override
    {
        CLabelPool* pPool = GetLabelPool();
        return pPool && id >= 0 && id < MAX_LABELS && pPool->Delete((uint16)id);
    }

    bool GetTextDraw(int32_t id, ReSAMPTextDraw* textDraw) override
    {
        CTextDraw* pTextDraw = GetDraw(id);
        if (!pTextDraw)
            return false;
        // packed, so field by field
        const TextDrawData& format = pTextDraw->data.format;
        m_text = pTextDraw->data.text;
        textDraw->text = m_text.c_str();
        textDraw->x = format.x;
        textDraw->y = format.y;
        textDraw->style = format.style;
        textDraw->letterWidth = format.letterWidth;
        textDraw->letterHeight = format.letterHeight;
        textDraw->argb = SwapRedBlue(format.letterColor);
        textDraw->lineWidth = format.lineWidth;
        textDraw->lineHeight = format.lineHeight;
        textDraw->boxArgb = SwapRedBlue(format.boxColor);
        textDraw->backgroundArgb = SwapRedBlue(format.backgroundColor);
        textDraw->align = GetAlign(format);
        textDraw->box = format.box;
        textDraw->proportional = format.proportional;
        textDraw->shadow = format.shadow;
        textDraw->outline = format.outline;
        textDraw->selectable = format.selectable;
        textDraw->model = format.model;
        memcpy(textDraw->rotation, format.rotation, sizeof(textDraw->rotation));
        textDraw->zoom = format.zoom;
        textDraw->vehicleColor1 = format.vehicleColor1;
        textDraw->vehicleColor2 = format.vehicleColor2;
        return true;
    }

    bool SetTextDraw(int32_t id, const ReSAMPTextDraw* textDraw) override
    {
        CTextDrawPool* pPool = GetTextDrawPool();
        if (!pPool || id < 0 || id >= MAX_TEXT_DRAWS_TOTAL)
            return false;
        CTextDraw* pTextDraw = GetDraw(id);
        // its text and its texture (a sprite's, a model's) are only made with it
        if (!pTextDraw || HasToBeMade(pTextDraw, *textDraw))
        {
            TextDrawTransmit info = {};
            info.flags = (textDraw->box ? TD_FLAG_BOX : 0) | (textDraw->align == 1 ? TD_FLAG_LEFT : 0) | (textDraw->align == 2 ? TD_FLAG_CENTER : 0) |
                         (textDraw->align == 3 ? TD_FLAG_RIGHT : 0) | (textDraw->proportional ? TD_FLAG_PROPORTIONAL : 0);
            info.letterWidth = textDraw->letterWidth;
            info.letterHeight = textDraw->letterHeight;
            info.letterColor = SwapRedBlue(textDraw->argb);
            info.lineWidth = textDraw->lineWidth;
            info.lineHeight = textDraw->lineHeight;
            info.boxColor = SwapRedBlue(textDraw->boxArgb);
            info.shadow = textDraw->shadow;
            info.outline = textDraw->outline;
            info.backgroundColor = SwapRedBlue(textDraw->backgroundArgb);
            info.style = (uint8)textDraw->style;
            info.selectable = textDraw->selectable;
            info.x = textDraw->x;
            info.y = textDraw->y;
            info.model = textDraw->model;
            memcpy(info.rotation, textDraw->rotation, sizeof(info.rotation));
            info.zoom = textDraw->zoom;
            info.vehicleColor1 = textDraw->vehicleColor1;
            info.vehicleColor2 = textDraw->vehicleColor2;
            // the text may be the old one's
            std::string text = textDraw->text ? textDraw->text : "";
            return pPool->Create((uint16)id, &info, text.c_str()) != NULL;
        }
        TextDrawData& format = pTextDraw->data.format;
        format.x = textDraw->x;
        format.y = textDraw->y;
        format.style = textDraw->style;
        format.letterWidth = textDraw->letterWidth;
        format.letterHeight = textDraw->letterHeight;
        format.letterColor = SwapRedBlue(textDraw->argb);
        format.lineWidth = textDraw->lineWidth;
        format.lineHeight = textDraw->lineHeight;
        format.boxColor = SwapRedBlue(textDraw->boxArgb);
        format.backgroundColor = SwapRedBlue(textDraw->backgroundArgb);
        if (textDraw->align != GetAlign(format))
        {
            format.alignLeft = textDraw->align == 1;
            format.centered = textDraw->align == 2;
            format.alignRight = textDraw->align == 3;
        }
        format.box = textDraw->box;
        format.proportional = textDraw->proportional;
        format.shadow = textDraw->shadow;
        format.outline = textDraw->outline;
        format.selectable = textDraw->selectable;
        return true;
    }

    bool RemoveTextDraw(int32_t id) override
    {
        if (!GetDraw(id))
            return false;
        GetTextDrawPool()->Delete((uint16)id);
        return true;
    }

private:
    static CChatWindow::ChatEntry* GetEntry(int32 line)
    {
        return pChatWindow && line >= 0 && line < CChatWindow::MAX_MESSAGES ? &pChatWindow->m_entry[line] : NULL;
    }

    static CTextDraw* GetDraw(int32 id)
    {
        CTextDrawPool* pPool = GetTextDrawPool();
        return pPool && id >= 0 && id < MAX_TEXT_DRAWS_TOTAL ? pPool->GetAt((uint16)id) : NULL;
    }

    static bool HasToBeMade(const CTextDraw* pTextDraw, const ReSAMPTextDraw& data)
    {
        const TextDrawData& format = pTextDraw->data.format;
        if (strcmp(pTextDraw->data.text, data.text ? data.text : "") != 0)
            return true;
        if (data.style != format.style && (data.style >= 4 || format.style >= 4))
            return true;
        return data.model != format.model || memcmp(data.rotation, format.rotation, sizeof(data.rotation)) != 0 || data.zoom != format.zoom ||
               data.vehicleColor1 != format.vehicleColor1 || data.vehicleColor2 != format.vehicleColor2;
    }

    const char* Return(const char* utf8)
    {
        m_text = PluginApiFromUtf8(utf8);
        return m_text.c_str();
    }

    std::string m_text;
    std::string m_prefix;
};

struct SWindow
{
    CDXUTDialog dialog;
    ReSAMPWindowProc proc;
    void* user;
};
static std::vector<SWindow*> s_windows;

static void CALLBACK OnWindowEvent(UINT event, int control, CDXUTControl*, void* window)
{
    SWindow* pWindow = (SWindow*)window;
    if (pWindow->proc)
        pWindow->proc(pWindow->user, (int32)event, control);
}

static void DrawGui(bool bDraw)
{
    // the menu's open
    if (!bDraw)
        return;
    CPluginManager::GuiDraw();
    for (SWindow* pWindow : s_windows)
        if (pWindow->dialog.GetVisible())
            pWindow->dialog.OnRender(10.0f);
}

static bool WindowsMsgProc(UINT message, WPARAM wparam, LPARAM lparam)
{
    // an event may close one
    std::vector<SWindow*> windows = s_windows;
    for (SWindow* pWindow : windows)
    {
        if (std::find(s_windows.begin(), s_windows.end(), pWindow) == s_windows.end())
            continue;
        if (pWindow->dialog.GetVisible() && pWindow->dialog.MsgProc(GuiGetWindow(), message, wparam, lparam))
            return true;
    }
    return false;
}

void PluginApiHookGui(bool bHook)
{
    GuiSetScriptHooks(bHook ? DrawGui : NULL, bHook ? WindowsMsgProc : NULL);
}

class CPluginGui final : public IGui
{
public:
    void* LoadFont(const char* face, int32_t height, int32_t weight) override
    {
        CGuiFont* pFont = new CGuiFont;
        if (!pFont->Create(-height, 0, weight, FONT_CHARSET_DEFAULT, FONT_QUALITY_ANTIALIASED, face))
        {
            delete pFont;
            return NULL;
        }
        pFont->SetColorTags(true);
        return pFont;
    }

    void ReleaseFont(void* font) override
    {
        delete (CGuiFont*)font;
    }

    void MeasureString(void* font, const char* text, int32_t* width, int32_t* height) override
    {
        RECT rect = {0, 0, 0, 0};
        ((CGuiFont*)font)->DrawTextPlain(text, -1, &rect, DT_CALCRECT | DT_NOCLIP, 0xff000000);
        *width = rect.right - rect.left;
        *height = rect.bottom - rect.top;
    }

    void DrawString(void* font, const char* text, int32_t x, int32_t y, uint32_t argb, bool tags) override
    {
        RECT rect = {x, y, x, y};
        if (tags)
            ((CGuiFont*)font)->DrawTextA(true, text, -1, &rect, DT_NOCLIP, argb);
        else
            ((CGuiFont*)font)->DrawTextPlain(text, -1, &rect, DT_NOCLIP, argb);
    }

    void* NewWindow(const char* caption, ReSAMPWindowProc proc, void* user) override
    {
        if (!g_pDialogResources)
            return NULL;
        SWindow* pWindow = new SWindow;
        pWindow->proc = proc;
        pWindow->user = user;
        CDXUTDialog& dialog = pWindow->dialog;
        dialog.Init(g_pDialogResources);
        dialog.SetCallback(OnWindowEvent, pWindow);
        dialog.SetBackgroundColors(WINDOW_COLOR);
        dialog.SetCaptionText(caption);
        dialog.EnableCaption(true);
        dialog.EnableKeyboardInput(true);
        dialog.EnableMouseInput(true);
        dialog.m_bNonUserEvents = false;
        dialog.SetLocation(0, 0);
        dialog.SetSize(0, 0);
        dialog.SetVisible(true);
        s_windows.push_back(pWindow);
        return pWindow;
    }

    void ReleaseWindow(void* window) override
    {
        auto it = std::find(s_windows.begin(), s_windows.end(), (SWindow*)window);
        if (it == s_windows.end())
            return;
        s_windows.erase(it);
        ((SWindow*)window)->dialog.RemoveAllControls();
        delete (SWindow*)window;
    }

    void SetWindowRect(void* window, int32_t x, int32_t y, int32_t width, int32_t height) override
    {
        GetDialog(window).SetLocation(x, y);
        GetDialog(window).SetSize(width, height);
    }

    void GetWindowRect(void* window, int32_t* x, int32_t* y, int32_t* width, int32_t* height) override
    {
        POINT location = GetDialog(window).GetLocation();
        *x = location.x;
        *y = location.y;
        *width = GetDialog(window).GetWidth();
        *height = GetDialog(window).GetHeight();
    }

    void SetWindowFlag(void* window, eReSAMPWindowFlag flag, bool value) override
    {
        if (flag == RESAMP_WINDOW_VISIBLE)
            GetDialog(window).SetVisible(value);
        else if (flag == RESAMP_WINDOW_CAPTION)
            GetDialog(window).EnableCaption(value);
        else if (flag == RESAMP_WINDOW_MINIMIZED)
            GetDialog(window).SetMinimized(value);
    }

    bool GetWindowFlag(void* window, eReSAMPWindowFlag flag) override
    {
        if (flag == RESAMP_WINDOW_VISIBLE)
            return GetDialog(window).GetVisible();
        if (flag == RESAMP_WINDOW_CAPTION)
            return GetDialog(window).GetCaptionEnabled();
        return flag == RESAMP_WINDOW_MINIMIZED && GetDialog(window).GetMinimized();
    }

    void SetWindowColor(void* window, uint32_t argb) override
    {
        GetDialog(window).SetBackgroundColors(argb);
    }

    void AddControl(void* window, eReSAMPControl type, int32_t id, const char* text, int32_t x, int32_t y, int32_t width, int32_t height) override
    {
        CDXUTDialog& dialog = GetDialog(window);
        CDXUTControl* pControl = NULL;
        switch (type)
        {
            case RESAMP_CONTROL_BUTTON:
                dialog.AddButton(id, text ? text : "", x, y, width, height);
                return;
            case RESAMP_CONTROL_CHECKBOX:
                pControl = new CDXUTCheckBox(&dialog);
                break;
            case RESAMP_CONTROL_EDITBOX:
                pControl = new CDXUTEditBox(&dialog);
                break;
            case RESAMP_CONTROL_STATIC:
                pControl = new CDXUTStatic(&dialog);
                break;
            case RESAMP_CONTROL_SLIDER:
                pControl = new CDXUTSlider(&dialog);
                break;
            case RESAMP_CONTROL_LISTBOX:
                pControl = new CDXUTListBox(&dialog);
                break;
            default:
                return;
        }
        if (FAILED(dialog.AddControl(pControl)))
            return;
        pControl->SetID(id);
        pControl->SetLocation(x, y);
        pControl->SetSize(width, height);
        SetText(pControl, text);
        if (type == RESAMP_CONTROL_EDITBOX)
        {
            CDXUTEditBox* pEditBox = (CDXUTEditBox*)pControl;
            pEditBox->SetTextColor(0xC8FFFFFF);
            pEditBox->SetSelectedTextColor(0xC8000000);
            pEditBox->SetSelectedBackColor(0xC8FFFFFF);
            pEditBox->SetCaretColor(0xC8C8C8C8);
        }
    }

    void RemoveControl(void* window, int32_t id) override
    {
        GetDialog(window).RemoveControl(id);
    }

    eReSAMPControl GetControlType(void* window, int32_t id) override
    {
        CDXUTControl* pControl = GetDialog(window).GetControl(id);
        switch (pControl ? (int)pControl->GetType() : -1)
        {
            case DXUT_CONTROL_BUTTON:
                return RESAMP_CONTROL_BUTTON;
            case DXUT_CONTROL_CHECKBOX:
                return RESAMP_CONTROL_CHECKBOX;
            case DXUT_CONTROL_EDITBOX:
            case DXUT_CONTROL_IMEEDITBOX:
                return RESAMP_CONTROL_EDITBOX;
            case DXUT_CONTROL_STATIC:
                return RESAMP_CONTROL_STATIC;
            case DXUT_CONTROL_SLIDER:
                return RESAMP_CONTROL_SLIDER;
            case DXUT_CONTROL_LISTBOX:
                return RESAMP_CONTROL_LISTBOX;
        }
        return RESAMP_CONTROL_NONE;
    }

    void SetControlRect(void* window, int32_t id, int32_t x, int32_t y, int32_t width, int32_t height) override
    {
        if (CDXUTControl* pControl = GetDialog(window).GetControl(id))
        {
            pControl->SetLocation(x, y);
            pControl->SetSize(width, height);
        }
    }

    bool GetControlRect(void* window, int32_t id, int32_t* x, int32_t* y, int32_t* width, int32_t* height) override
    {
        CDXUTControl* pControl = GetDialog(window).GetControl(id);
        if (!pControl)
            return false;
        *x = pControl->m_x;
        *y = pControl->m_y;
        *width = pControl->m_width;
        *height = pControl->m_height;
        return true;
    }

    void ShowControl(void* window, int32_t id, bool show) override
    {
        if (CDXUTControl* pControl = GetDialog(window).GetControl(id))
        {
            pControl->SetVisible(show);
            pControl->SetEnabled(show);
        }
    }

    bool IsControlShown(void* window, int32_t id) override
    {
        CDXUTControl* pControl = GetDialog(window).GetControl(id);
        return pControl && pControl->GetVisible();
    }

    void FocusControl(void* window, int32_t id) override
    {
        if (CDXUTControl* pControl = GetDialog(window).GetControl(id))
            GetDialog(window).RequestFocus(pControl);
    }

    const char* GetControlText(void* window, int32_t id) override
    {
        m_text.clear();
        CDXUTControl* pControl = GetDialog(window).GetControl(id);
        if (pControl && IsEditBox(pControl))
            m_text = ((CDXUTEditBox*)pControl)->GetText();
        else if (pControl && HasText(pControl))
            m_text = ((CDXUTStatic*)pControl)->GetText();
        return m_text.c_str();
    }

    void SetControlText(void* window, int32_t id, const char* text) override
    {
        if (CDXUTControl* pControl = GetDialog(window).GetControl(id))
            SetText(pControl, text);
    }

    int32_t GetControlValue(void* window, int32_t id) override
    {
        CDXUTControl* pControl = GetDialog(window).GetControl(id);
        switch (GetControlType(window, id))
        {
            case RESAMP_CONTROL_CHECKBOX:
                return ((CDXUTCheckBox*)pControl)->GetChecked();
            case RESAMP_CONTROL_SLIDER:
                return ((CDXUTSlider*)pControl)->GetValue();
            case RESAMP_CONTROL_LISTBOX:
                return ((CDXUTListBox*)pControl)->GetSelectedIndex();
            default:
                return 0;
        }
    }

    void SetControlValue(void* window, int32_t id, int32_t value) override
    {
        CDXUTControl* pControl = GetDialog(window).GetControl(id);
        switch (GetControlType(window, id))
        {
            case RESAMP_CONTROL_CHECKBOX:
                ((CDXUTCheckBox*)pControl)->SetChecked(value != 0);
                break;
            case RESAMP_CONTROL_SLIDER:
                ((CDXUTSlider*)pControl)->SetValue(value);
                break;
            case RESAMP_CONTROL_LISTBOX:
                ((CDXUTListBox*)pControl)->SelectItem(value);
                break;
            default:
                break;
        }
    }

    void SetControlMax(void* window, int32_t id, int32_t value) override
    {
        if (GetControlType(window, id) == RESAMP_CONTROL_SLIDER)
            ((CDXUTSlider*)GetDialog(window).GetControl(id))->SetRange(0, value);
    }

    void SetControlColor(void* window, int32_t id, uint32_t argb) override
    {
        if (GetControlType(window, id) != RESAMP_CONTROL_CHECKBOX)
            return;
        CDXUTElement* pElement = GetDialog(window).GetControl(id)->GetElement(0);
        if (pElement)
            pElement->TextureColor.Init(argb, argb, argb);
    }

    int32_t GetNumItems(void* window, int32_t id) override
    {
        CDXUTListBox* pList = GetList(window, id);
        return pList ? pList->m_Items.GetSize() : 0;
    }

    void InsertItem(void* window, int32_t id, int32_t index, const char* text, uintptr_t data) override
    {
        if (CDXUTListBox* pList = GetList(window, id))
            pList->InsertItem(index, text, (void*)data);
    }

    void RemoveItem(void* window, int32_t id, int32_t index) override
    {
        CDXUTListBox* pList = GetList(window, id);
        if (pList && index >= 0 && index < pList->m_Items.GetSize())
            pList->RemoveItem(index);
    }

    const char* GetItem(void* window, int32_t id, int32_t index, uintptr_t* data) override
    {
        CDXUTListBox* pList = GetList(window, id);
        DXUTListBoxItem* pItem = pList && index >= 0 && index < pList->m_Items.GetSize() ? pList->GetItem(index) : NULL;
        if (data)
            *data = pItem ? (uintptr_t)pItem->pData : 0;
        return pItem ? pItem->strText : NULL;
    }

private:
    static CDXUTDialog& GetDialog(void* window)
    {
        return ((SWindow*)window)->dialog;
    }

    static CDXUTListBox* GetList(void* window, int32 id)
    {
        return (CDXUTListBox*)GetDialog(window).GetControl(id, DXUT_CONTROL_LISTBOX);
    }

    static bool IsEditBox(CDXUTControl* pControl)
    {
        UINT type = pControl->GetType();
        return type == DXUT_CONTROL_EDITBOX || type == DXUT_CONTROL_IMEEDITBOX;
    }

    static bool HasText(CDXUTControl* pControl)
    {
        UINT type = pControl->GetType();
        return type == DXUT_CONTROL_BUTTON || type == DXUT_CONTROL_STATIC || type == DXUT_CONTROL_CHECKBOX;
    }

    static void SetText(CDXUTControl* pControl, const char* text)
    {
        if (!text)
            text = "";
        if (IsEditBox(pControl))
            ((CDXUTEditBox*)pControl)->SetText(text);
        else if (HasText(pControl))
            ((CDXUTStatic*)pControl)->SetText(text);
    }

    std::string m_text;
};

ISampScreen* PluginApiGetSampScreen()
{
    static CPluginSampScreen s_screen;
    return &s_screen;
}

IGui* PluginApiGetGui()
{
    static CPluginGui s_gui;
    return &s_gui;
}
