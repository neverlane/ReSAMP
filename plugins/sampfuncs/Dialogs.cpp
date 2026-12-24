// dxut dialogs: each script's own, gone with it, their events queued for 0B81
#include "SampFuncs.h"

#include <deque>

#include <map>
#include <vector>

static IGui* g_gui;

#define DIALOG_STRUCT_SIZE 0x208
#define DIALOG_MAX_EVENTS 32

struct tScriptDialog
{
    void* pWindow;
    CScript* pScript;
    std::deque<std::pair<int32, int32>> events;
};

static std::map<uint32, tScriptDialog*> s_Dialogs;

static void OnDialogEvent(void* pUser, int32 event, int32 control)
{
    tScriptDialog* pDialog = (tScriptDialog*)pUser;
    if (pDialog->events.size() >= DIALOG_MAX_EVENTS)
        pDialog->events.pop_front();
    pDialog->events.push_back({event, control});
}

static tScriptDialog* GetDialog(uint32 handle)
{
    auto it = s_Dialogs.find(handle);
    return it != s_Dialogs.end() ? it->second : NULL;
}

static tScriptDialog* ReadDialog(CScript* pScript)
{
    return GetDialog((uint32)ReadInt(pScript));
}

// a dialog and one of its controls: with a type only of that one
struct tControlArg
{
    void* pWindow;
    int32 id;
};

static bool ReadControl(CScript* pScript, tControlArg* pControl, eReSAMPControl type = RESAMP_CONTROL_NONE)
{
    tScriptDialog* pDialog = ReadDialog(pScript);
    pControl->pWindow = pDialog ? pDialog->pWindow : NULL;
    pControl->id = ReadInt(pScript);
    if (!pDialog)
        return false;
    eReSAMPControl found = g_gui->GetControlType(pControl->pWindow, pControl->id);
    return found != RESAMP_CONTROL_NONE && (type == RESAMP_CONTROL_NONE || type == found);
}

static void FreeDialog(uint32 handle)
{
    auto it = s_Dialogs.find(handle);
    if (it == s_Dialogs.end())
        return;
    g_gui->ReleaseWindow(it->second->pWindow);
    delete it->second;
    s_Dialogs.erase(it);
    g_memory->Free(handle);
}

// 0B80=2,dialog %2d% = create %1d%
static int8 CmdCreateDialog(CScript* pScript)
{
    std::string caption = ToUtf8(ReadString(pScript).c_str());
    uint32 handle = g_memory->Allocate(DIALOG_STRUCT_SIZE);
    if (handle)
    {
        tScriptDialog* pDialog = new tScriptDialog;
        pDialog->pScript = pScript;
        pDialog->pWindow = g_gui->NewWindow(caption.c_str(), OnDialogEvent, pDialog);
        if (pDialog->pWindow)
            s_Dialogs[handle] = pDialog;
        else
        {
            delete pDialog;
            g_memory->Free(handle);
            handle = 0;
        }
    }
    WriteInt(pScript, handle);
    return 0;
}

// 0B81=3,dialog %1d% pop_event_to %2d% control_id_to %3d%
static int8 CmdPopDialogEvent(CScript* pScript)
{
    tScriptDialog* pDialog = ReadDialog(pScript);
    std::pair<int32, int32> event = {0, 0};
    bool bResult = pDialog && !pDialog->events.empty();
    if (bResult)
    {
        event = pDialog->events.front();
        pDialog->events.pop_front();
    }
    WriteInt(pScript, event.first);
    WriteInt(pScript, event.second);
    SetCondition(pScript, bResult);
    return 0;
}

// 0B82=7,dialog %1d% add_button id %2d% text %3d% pos_XY %4d% %5d% size %6d% %7d%
// 0B83=7,dialog %1d% add_checkbox id %2d% text %3d% pos_XY %4d% %5d% size %6d% %7d%
// 0B88=7,dialog %1d% add_editbox id %2d% text %3d% pos_XY %4d% %5d% size %6d% %7d%
// 0B91=7,dialog %1d% add_static id %2d% text %3d% pos_XY %4d% %5d% size %6d% %7d%
static int8 CmdAddTextControl(CScript* pScript)
{
    tScriptDialog* pDialog = ReadDialog(pScript);
    int32 id = ReadInt(pScript);
    std::string text = ToUtf8(ReadString(pScript).c_str());
    int32 x = ReadInt(pScript);
    int32 y = ReadInt(pScript);
    int32 w = ReadInt(pScript);
    int32 h = ReadInt(pScript);
    eReSAMPControl type = RESAMP_CONTROL_NONE;
    switch (g_scripts->GetCommand())
    {
        case 0x0B82:
            type = RESAMP_CONTROL_BUTTON;
            break;
        case 0x0B83:
            type = RESAMP_CONTROL_CHECKBOX;
            break;
        case 0x0B88:
            type = RESAMP_CONTROL_EDITBOX;
            break;
        case 0x0B91:
            type = RESAMP_CONTROL_STATIC;
            break;
    }
    if (pDialog)
        g_gui->AddControl(pDialog->pWindow, type, id, text.c_str(), x, y, w, h);
    return 0;
}

// 0B96=7,dialog %1d% add_slider id %2d% pos_XY %3d% %4d% size %5d% %6d% max %7d%
static int8 CmdAddSlider(CScript* pScript)
{
    tScriptDialog* pDialog = ReadDialog(pScript);
    int32 id = ReadInt(pScript);
    int32 x = ReadInt(pScript);
    int32 y = ReadInt(pScript);
    int32 w = ReadInt(pScript);
    int32 h = ReadInt(pScript);
    int32 max = ReadInt(pScript);
    if (pDialog)
    {
        g_gui->AddControl(pDialog->pWindow, RESAMP_CONTROL_SLIDER, id, "", x, y, w, h);
        g_gui->SetControlMax(pDialog->pWindow, id, max);
    }
    return 0;
}

// 0B99=6,dialog %1d% add_listbox id %2d% pos_XY %3d% %4d% size %5d% %6d%
static int8 CmdAddListBox(CScript* pScript)
{
    tScriptDialog* pDialog = ReadDialog(pScript);
    int32 id = ReadInt(pScript);
    int32 x = ReadInt(pScript);
    int32 y = ReadInt(pScript);
    int32 w = ReadInt(pScript);
    int32 h = ReadInt(pScript);
    if (pDialog)
        g_gui->AddControl(pDialog->pWindow, RESAMP_CONTROL_LISTBOX, id, "", x, y, w, h);
    return 0;
}

// 0B84=5,dialog %1d% set_pos_XY %2d% %3d% size %4d% %5d%
static int8 CmdSetDialogRect(CScript* pScript)
{
    tScriptDialog* pDialog = ReadDialog(pScript);
    int32 x = ReadInt(pScript);
    int32 y = ReadInt(pScript);
    int32 w = ReadInt(pScript);
    int32 h = ReadInt(pScript);
    if (pDialog)
        g_gui->SetWindowRect(pDialog->pWindow, x, y, w, h);
    return 0;
}

// 0B85=5,dialog %1d% get_position_to %2d% %3d% size_to %4d% %5d%
static int8 CmdGetDialogRect(CScript* pScript)
{
    tScriptDialog* pDialog = ReadDialog(pScript);
    int32 aRect[4] = {};
    if (pDialog)
        g_gui->GetWindowRect(pDialog->pWindow, &aRect[0], &aRect[1], &aRect[2], &aRect[3]);
    for (int32 value : aRect)
        WriteInt(pScript, value);
    return 0;
}

// 0B86=2,dialog %1d% set_visible %2d%
// 0B9F=2,dialog %1d% enable_caption %2d%
// 0BA1=2,dialog %1d% set_minimized %2d%
static int8 CmdSetDialogFlag(CScript* pScript)
{
    tScriptDialog* pDialog = ReadDialog(pScript);
    bool bValue = ReadInt(pScript) != 0;
    if (!pDialog)
        return 0;
    switch (g_scripts->GetCommand())
    {
        case 0x0B86:
            g_gui->SetWindowFlag(pDialog->pWindow, RESAMP_WINDOW_VISIBLE, bValue);
            break;
        case 0x0B9F:
            g_gui->SetWindowFlag(pDialog->pWindow, RESAMP_WINDOW_CAPTION, bValue);
            break;
        case 0x0BA1:
            g_gui->SetWindowFlag(pDialog->pWindow, RESAMP_WINDOW_MINIMIZED, bValue);
            break;
    }
    return 0;
}

// 0B87=1,dialog %1d% is_visible
// 0BA0=1,dialog %1d% is_caption_enabled
// 0BA2=1,dialog %1d% is_minimized
// 0BAB=1,dialog %1d% is_exists
static int8 CmdGetDialogFlag(CScript* pScript)
{
    tScriptDialog* pDialog = ReadDialog(pScript);
    bool bResult = false;
    if (pDialog)
    {
        switch (g_scripts->GetCommand())
        {
            case 0x0B87:
                bResult = g_gui->GetWindowFlag(pDialog->pWindow, RESAMP_WINDOW_VISIBLE);
                break;
            case 0x0BA0:
                bResult = g_gui->GetWindowFlag(pDialog->pWindow, RESAMP_WINDOW_CAPTION);
                break;
            case 0x0BA2:
                bResult = g_gui->GetWindowFlag(pDialog->pWindow, RESAMP_WINDOW_MINIMIZED);
                break;
            case 0x0BAB:
                bResult = true;
                break;
        }
    }
    SetCondition(pScript, bResult);
    return 0;
}

// 0B89=3,dialog %1d% get_control %2d% text_to %3d%
static int8 CmdGetControlText(CScript* pScript)
{
    tControlArg control;
    bool bControl = ReadControl(pScript, &control);
    WriteStringArg(pScript, bControl ? FromUtf8(g_gui->GetControlText(control.pWindow, control.id)).c_str() : "");
    return 0;
}

// 0B94=3,dialog %1d% set_control %2d% text %3d%
static int8 CmdSetControlText(CScript* pScript)
{
    tControlArg control;
    bool bControl = ReadControl(pScript, &control);
    std::string text = ToUtf8(ReadString(pScript).c_str());
    if (bControl)
        g_gui->SetControlText(control.pWindow, control.id, text.c_str());
    return 0;
}

// 0B90=3,dialog %1d% control %2d% set_visible %3d%
static int8 CmdSetControlVisible(CScript* pScript)
{
    tControlArg control;
    bool bControl = ReadControl(pScript, &control);
    bool bVisible = ReadInt(pScript) != 0;
    if (bControl)
        g_gui->ShowControl(control.pWindow, control.id, bVisible);
    return 0;
}

// 0B95=2,dialog %1d% control %2d% is_visible
static int8 CmdIsControlVisible(CScript* pScript)
{
    tControlArg control;
    bool bControl = ReadControl(pScript, &control);
    SetCondition(pScript, bControl && g_gui->IsControlShown(control.pWindow, control.id));
    return 0;
}

// 0B92=2,dialog %1d% checkbox %2d% is_checked
static int8 CmdIsCheckBoxChecked(CScript* pScript)
{
    tControlArg control;
    bool bControl = ReadControl(pScript, &control, RESAMP_CONTROL_CHECKBOX);
    SetCondition(pScript, bControl && g_gui->GetControlValue(control.pWindow, control.id) != 0);
    return 0;
}

// 0B9E=3,dialog %1d% checkbox %2d% set_checked %3d%
static int8 CmdSetCheckBoxChecked(CScript* pScript)
{
    tControlArg control;
    bool bControl = ReadControl(pScript, &control, RESAMP_CONTROL_CHECKBOX);
    int32 value = ReadInt(pScript);
    if (bControl)
        g_gui->SetControlValue(control.pWindow, control.id, value);
    return 0;
}

// 0BAA=3,dialog %1d% set_checkbox %2d% color %3d%
static int8 CmdSetCheckBoxColor(CScript* pScript)
{
    tControlArg control;
    bool bControl = ReadControl(pScript, &control, RESAMP_CONTROL_CHECKBOX);
    int32 value = ReadInt(pScript);
    if (bControl)
        g_gui->SetControlColor(control.pWindow, control.id, (uint32)value);
    return 0;
}

// 0B93=2,dialog %1d% set_background_color %2d%
static int8 CmdSetDialogColor(CScript* pScript)
{
    tScriptDialog* pDialog = ReadDialog(pScript);
    uint32 color = (uint32)ReadInt(pScript);
    if (pDialog)
        g_gui->SetWindowColor(pDialog->pWindow, color);
    return 0;
}

// 0B97=3,dialog %1d% slider %2d% get_value_to %3d%
static int8 CmdGetSliderValue(CScript* pScript)
{
    tControlArg control;
    bool bControl = ReadControl(pScript, &control, RESAMP_CONTROL_SLIDER);
    WriteInt(pScript, bControl ? g_gui->GetControlValue(control.pWindow, control.id) : 0);
    return 0;
}

// 0B98=3,dialog %1d% slider %2d% set_value_to %3d%
static int8 CmdSetSliderValue(CScript* pScript)
{
    tControlArg control;
    bool bControl = ReadControl(pScript, &control, RESAMP_CONTROL_SLIDER);
    int32 value = ReadInt(pScript);
    if (bControl)
        g_gui->SetControlValue(control.pWindow, control.id, value);
    return 0;
}

// 0B9A=5,dialog %1d% listbox %2d% insert_element %3d% with_data %4d% after %5d%
static int8 CmdInsertListBoxItem(CScript* pScript)
{
    tControlArg control;
    bool bControl = ReadControl(pScript, &control, RESAMP_CONTROL_LISTBOX);
    std::string text = ToUtf8(ReadString(pScript).c_str());
    int32 data = ReadInt(pScript);
    int32 index = ReadInt(pScript);
    if (bControl)
        g_gui->InsertItem(control.pWindow, control.id, index, text.c_str(), (uint32)data);
    return 0;
}

// 0B9B=4,dialog %1d% listbox %2d% selected_element_to %3d% elements_count_to %4d%
static int8 CmdGetListBoxSelected(CScript* pScript)
{
    tControlArg control;
    bool bControl = ReadControl(pScript, &control, RESAMP_CONTROL_LISTBOX);
    WriteInt(pScript, bControl ? g_gui->GetControlValue(control.pWindow, control.id) : -1);
    WriteInt(pScript, bControl ? g_gui->GetNumItems(control.pWindow, control.id) : 0);
    return 0;
}

// 0B9C=3,dialog %1d% listbox %2d% delete_element %3d%
static int8 CmdDeleteListBoxItem(CScript* pScript)
{
    tControlArg control;
    bool bControl = ReadControl(pScript, &control, RESAMP_CONTROL_LISTBOX);
    int32 value = ReadInt(pScript);
    if (bControl)
        g_gui->RemoveItem(control.pWindow, control.id, value);
    return 0;
}

// 0B9D=5,dialog %1d% listbox %2d% element %3d% store_text_to %4d% data_to %5d%
static int8 CmdGetListBoxItem(CScript* pScript)
{
    tControlArg control;
    bool bControl = ReadControl(pScript, &control, RESAMP_CONTROL_LISTBOX);
    int32 index = ReadInt(pScript);
    uintptr_t data = 0;
    const char* pText = bControl ? g_gui->GetItem(control.pWindow, control.id, index, &data) : NULL;
    WriteStringArg(pScript, pText ? FromUtf8(pText).c_str() : "");
    WriteInt(pScript, (int32)data);
    SetCondition(pScript, pText != NULL);
    return 0;
}

// 0BA3=2,dialog %1d% control %2d% free
static int8 CmdDeleteControl(CScript* pScript)
{
    tScriptDialog* pDialog = ReadDialog(pScript);
    int32 id = ReadInt(pScript);
    if (pDialog)
        g_gui->RemoveControl(pDialog->pWindow, id);
    return 0;
}

// 0BA4=1,dialog %1d% free
static int8 CmdDeleteDialog(CScript* pScript)
{
    FreeDialog((uint32)ReadInt(pScript));
    return 0;
}

// 0BA5=2,dialog %1d% set_focus_on_control %2d%
static int8 CmdFocusControl(CScript* pScript)
{
    tControlArg control;
    if (ReadControl(pScript, &control))
        g_gui->FocusControl(control.pWindow, control.id);
    return 0;
}

// 0BA6=4,dialog %1d% set_control %2d% size_XY %3d% %4d%
// 0BA8=4,dialog %1d% set_control %2d% pos_XY %3d% %4d%
static int8 CmdSetControlRect(CScript* pScript)
{
    tControlArg control;
    bool bControl = ReadControl(pScript, &control);
    int32 x = 0, y = 0, w = 0, h = 0;
    if (bControl)
        g_gui->GetControlRect(control.pWindow, control.id, &x, &y, &w, &h);
    int32 a = ReadInt(pScript);
    int32 b = ReadInt(pScript);
    if (bControl && g_scripts->GetCommand() == 0x0BA6)
        g_gui->SetControlRect(control.pWindow, control.id, x, y, a, b);
    else if (bControl)
        g_gui->SetControlRect(control.pWindow, control.id, a, b, w, h);
    return 0;
}

// 0BA7=4,dialog %1d% get_control %2d% size_to %3d% %4d%
// 0BA9=4,dialog %1d% get_control %2d% pos_to %3d% %4d%
static int8 CmdGetControlRect(CScript* pScript)
{
    tControlArg control;
    bool bControl = ReadControl(pScript, &control);
    int32 x = 0, y = 0, w = 0, h = 0;
    if (bControl)
        g_gui->GetControlRect(control.pWindow, control.id, &x, &y, &w, &h);
    bool bSize = g_scripts->GetCommand() == 0x0BA7;
    WriteInt(pScript, bSize ? w : x);
    WriteInt(pScript, bSize ? h : y);
    return 0;
}

void RegisterDialogCommands()
{
    g_gui = g_resamp->GetGui();
    static const tCommand s_aCommands[] = {
        {0x0B80, CmdCreateDialog},      {0x0B81, CmdPopDialogEvent},     {0x0B82, CmdAddTextControl},    {0x0B83, CmdAddTextControl}, {0x0B84, CmdSetDialogRect},
        {0x0B85, CmdGetDialogRect},     {0x0B86, CmdSetDialogFlag},      {0x0B87, CmdGetDialogFlag},     {0x0B88, CmdAddTextControl}, {0x0B89, CmdGetControlText},
        {0x0B90, CmdSetControlVisible}, {0x0B91, CmdAddTextControl},     {0x0B92, CmdIsCheckBoxChecked}, {0x0B93, CmdSetDialogColor}, {0x0B94, CmdSetControlText},
        {0x0B95, CmdIsControlVisible},  {0x0B96, CmdAddSlider},          {0x0B97, CmdGetSliderValue},    {0x0B98, CmdSetSliderValue}, {0x0B99, CmdAddListBox},
        {0x0B9A, CmdInsertListBoxItem}, {0x0B9B, CmdGetListBoxSelected}, {0x0B9C, CmdDeleteListBoxItem}, {0x0B9D, CmdGetListBoxItem}, {0x0B9E, CmdSetCheckBoxChecked},
        {0x0B9F, CmdSetDialogFlag},     {0x0BA0, CmdGetDialogFlag},      {0x0BA1, CmdSetDialogFlag},     {0x0BA2, CmdGetDialogFlag},  {0x0BA3, CmdDeleteControl},
        {0x0BA4, CmdDeleteDialog},      {0x0BA5, CmdFocusControl},       {0x0BA6, CmdSetControlRect},    {0x0BA7, CmdGetControlRect}, {0x0BA8, CmdSetControlRect},
        {0x0BA9, CmdGetControlRect},    {0x0BAA, CmdSetCheckBoxColor},   {0x0BAB, CmdGetDialogFlag},
    };
    RegisterCommands(s_aCommands);
}

void DialogScriptEnded(CScript* pScript)
{
    std::vector<uint32> dialogs;
    for (auto& it : s_Dialogs)
    {
        if (it.second->pScript == pScript)
            dialogs.push_back(it.first);
    }
    for (uint32 handle : dialogs)
        FreeDialog(handle);
}

void DialogStop()
{
    while (!s_Dialogs.empty())
        FreeDialog(s_Dialogs.begin()->first);
}
