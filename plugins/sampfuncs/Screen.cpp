// what's on the screen: samp's dialog, chat, 3d texts and textdraws, the cursor, objects and pickups
#include "SampFuncs.h"

#include <Core/_crt_extensions.h>

#include <algorithm>
#include <string.h>

// dialogs

// the last client side dialog's response (0B3C)
static int32 s_nDialogResponseId = -1;
static int32 s_nDialogResponseButton;
static int32 s_nDialogResponseListItem;
static char s_szDialogResponseInput[MAX_TEXT];
static bool s_bDialogResponded;

void OnDialogAnswer(int32 id, int32 button, int32 item, const char* pInput)
{
    s_nDialogResponseId = id;
    s_nDialogResponseButton = button;
    s_nDialogResponseListItem = item;
    StrCopy(s_szDialogResponseInput, pInput);
    s_bDialogResponded = true;
}

// 0B3B=6,samp show_dialog id %1d% caption %2d% text %3d% button1 %4d% button2 %5d% style %6d%
static int8 CmdShowDialog(CScript* pScript)
{
    int32 id = ReadInt(pScript);
    std::string caption = ReadString(pScript);
    std::string text = ReadString(pScript);
    std::string button1 = ReadString(pScript);
    std::string button2 = ReadString(pScript);
    int32 style = ReadInt(pScript);
    g_screen->ShowDialog(id, style, caption.c_str(), text.c_str(), button1.c_str(), button2.c_str());
    return 0;
}

// 0B3C=4,  samp is_dialog_responded %1d% button %2d% list_item %3d% input %4d%
static int8 CmdHasDialogResponded(CScript* pScript)
{
    int32 id = ReadInt(pScript);
    bool bResult = id == s_nDialogResponseId && s_bDialogResponded;
    WriteInt(pScript, s_nDialogResponseButton);
    WriteInt(pScript, s_nDialogResponseListItem);
    WriteStringArg(pScript, s_szDialogResponseInput);
    if (bResult)
        s_bDialogResponded = false;
    SetCondition(pScript, bResult);
    return 0;
}

// 0B47=1,  samp close_current_dialog_with_button %1d%
static int8 CmdCloseDialogWithButton(CScript* pScript)
{
    g_screen->CloseDialog(ReadInt(pScript));
    SetCondition(pScript, g_screen->HasDialog());
    return 0;
}

// 0B48=1,  %1d% = samp get_current_dialog_list_item
static int8 CmdGetDialogListItem(CScript* pScript)
{
    int32 item = g_screen->GetDialogSelection();
    WriteInt(pScript, item);
    SetCondition(pScript, item != -1);
    return 0;
}

// 0B49=1,  samp set_current_dialog_list_item %1d%
static int8 CmdSelectDialogListItem(CScript* pScript)
{
    SetCondition(pScript, g_screen->SelectDialogItem(ReadInt(pScript)));
    return 0;
}

// 0B4A=1,  %1d% = samp get_current_dialog_input_text
static int8 CmdGetDialogEditboxText(CScript* pScript)
{
    const char* pText = g_screen->GetDialogInput();
    WriteStringArg(pScript, pText ? pText : "");
    SetCondition(pScript, pText != NULL);
    return 0;
}

// 0B4B=1,  samp set_current_dialog_input_text %1d%
static int8 CmdSetDialogEditboxText(CScript* pScript)
{
    SetCondition(pScript, g_screen->SetDialogInput(ReadString(pScript).c_str()));
    return 0;
}

// 0B4C=1,  samp is_dialog_active %1d%
static int8 CmdIsDialogActive(CScript* pScript)
{
    int32 id = ReadInt(pScript);
    SetCondition(pScript, g_screen->IsDialogOpen() && (id == -1 || g_screen->GetDialogId() == id));
    return 0;
}

// 0B4D=1,  %1d% = samp get_current_dialog_type
static int8 CmdGetDialogStyle(CScript* pScript)
{
    WriteInt(pScript, g_screen->GetDialogStyle());
    SetCondition(pScript, g_screen->HasDialog());
    return 0;
}

// 0B4E=1,  %1d% = samp get_current_dialog_id
static int8 CmdGetDialogId(CScript* pScript)
{
    WriteInt(pScript, g_screen->GetDialogId());
    SetCondition(pScript, g_screen->HasDialog());
    return 0;
}

// 0B54=1,  %1d% = samp get_current_dialog_list_items_count
static int8 CmdGetDialogListItemsCount(CScript* pScript)
{
    int32 count = g_screen->GetNumDialogItems();
    WriteInt(pScript, count);
    SetCondition(pScript, count != -1);
    return 0;
}

// 0B5B=2,  %2d% = samp get_current_dialog_list_item_text %1d%
static int8 CmdGetDialogListItemText(CScript* pScript)
{
    const char* pText = g_screen->GetDialogItem(ReadInt(pScript));
    if (pText)
        WriteStringArg(pScript, pText);
    else
        SkipArgs(pScript, 1);
    SetCondition(pScript, pText != NULL);
    return 0;
}

// 0BD7=1,samp get_dialog_text %1d%
static int8 CmdGetDialogContent(CScript* pScript)
{
    const char* pText = g_screen->GetDialogText();
    if (pText)
        WriteStringArg(pScript, pText);
    else
        SkipArgs(pScript, 1);
    return 0;
}

// 0BD8=1,samp get_dialog_caption %1d%
static int8 CmdGetDialogTitle(CScript* pScript)
{
    const char* pText = g_screen->GetDialogTitle();
    if (pText)
        WriteStringArg(pScript, pText);
    else
        SkipArgs(pScript, 1);
    return 0;
}

// 0BD9=1,samp set_dialog_clientside %1d%
static int8 CmdSetDialogClientside(CScript* pScript)
{
    g_screen->SetDialogClientSide(ReadInt(pScript) != 0);
    return 0;
}

// 0BDA=0,  samp is_dialog_clientside
static int8 CmdIsDialogClientside(CScript* pScript)
{
    SetCondition(pScript, g_screen->IsDialogClientSide());
    return 0;
}

// objects and pickups

// 0B50=2,  %2d% = samp get_object_handle_by_id %1d%
static int8 CmdGetObjectById(CScript* pScript)
{
    // 0 for none, not -1
    int32 handle = std::max(g_samp->GetHandle(RESAMP_ENTITY_OBJECT, ReadInt(pScript)), 0);
    WriteInt(pScript, handle);
    SetCondition(pScript, handle != 0);
    return 0;
}

// 0B51=2,  %2d% = samp get_pickup_handle_by_id %1d%
static int8 CmdGetPickupById(CScript* pScript)
{
    int32 handle = g_samp->GetPickupHandle(ReadInt(pScript));
    WriteInt(pScript, handle);
    SetCondition(pScript, handle != 0);
    return 0;
}

// 0B52=2,  %2d% = samp get_object_id_by_handle %1d%
static int8 CmdGetObjectId(CScript* pScript)
{
    int32 id = g_samp->GetId(RESAMP_ENTITY_OBJECT, ReadInt(pScript));
    WriteInt(pScript, id);
    SetCondition(pScript, id != -1);
    return 0;
}

// 0B53=2,  %2d% = samp get_pickup_id_by_handle %1d%
static int8 CmdGetPickupId(CScript* pScript)
{
    int32 id = g_samp->GetPickupId(ReadInt(pScript));
    WriteInt(pScript, id);
    SetCondition(pScript, id != -1);
    return 0;
}

// screen and cursor

// 0B55=5,  convert_3d_coords %1d% %2d% %3d% to_screen %4d% %5d%
static int8 CmdWorldToScreen(CScript* pScript)
{
    CollectParams(pScript, 3);
    ReSAMPScreenPoint point = {};
    bool bResult = g_resamp->GetRender()->WorldToScreen((const float*)ScriptParams, false, false, &point);
    WriteInt(pScript, (int32)point.x);
    WriteInt(pScript, (int32)point.y);
    SetCondition(pScript, bResult);
    return 0;
}

// 0B56=2,set_game_key %1d% state %2d%
static int8 CmdSetButton(CScript* pScript)
{
    // the pad's fields, as sampfuncs wrote them at 0xB73458
    CollectParams(pScript, 2);
    g_resamp->GetInput()->SetPadField(ScriptParams[0], ScriptParams[1]);
    return 0;
}

// 0B5A=2,get_screen_resolution %1d% %2d%
static int8 CmdGetScreenResolution(CScript* pScript)
{
    int32 width, height;
    g_resamp->GetRender()->GetScreenSize(&width, &height);
    WriteInt(pScript, width);
    WriteInt(pScript, height);
    return 0;
}

// 0B5D=1,samp toggle_cursor %1d%
static int8 CmdSetCursorVisibility(CScript* pScript)
{
    bool bVisible = ReadInt(pScript) != 0;
    g_resamp->GetInput()->SetCursor(bVisible ? RESAMP_CURSOR_LOCKS_CAMERA : RESAMP_CURSOR_HIDDEN, !bVisible);
    return 0;
}

// 0B5E=2,get_cursor_pos %1d% %2d%
static int8 CmdGetCursorCoords(CScript* pScript)
{
    int32 x, y;
    g_resamp->GetInput()->GetCursorPos(&x, &y);
    WriteInt(pScript, x);
    WriteInt(pScript, y);
    return 0;
}

// 0B5F=4,convert_screen_coords %1d% %2d% to_game_screen %3d% %4d%
static int8 CmdWindowToGameScreen(CScript* pScript)
{
    CollectParams(pScript, 2);
    int32 x = ScriptParams[0];
    int32 y = ScriptParams[1];
    int32 width, height;
    g_resamp->GetRender()->GetScreenSize(&width, &height);
    WriteFloat(pScript, 640.0f / width * x);
    WriteFloat(pScript, 448.0f / height * y);
    return 0;
}

// 0B60=4,convert_game_screen_coords %1d% %2d% to_screen %3d% %4d%
static int8 CmdGameToWindowScreen(CScript* pScript)
{
    CollectParams(pScript, 2);
    float x = *(float*)&ScriptParams[0];
    float y = *(float*)&ScriptParams[1];
    int32 width, height;
    g_resamp->GetRender()->GetScreenSize(&width, &height);
    WriteInt(pScript, (int32)(width / 640.0f * x));
    WriteInt(pScript, (int32)(height / 448.0f * y));
    return 0;
}

// 0B8F=6,convert_screen_coords %1d% %2d% depth %3d% to_3d %4d% %5d% %6d%
static int8 CmdScreenToWorld(CScript* pScript)
{
    CollectParams(pScript, 3);
    float world[3];
    g_resamp->GetRender()->ScreenToWorld((float)ScriptParams[0], (float)ScriptParams[1], *(float*)&ScriptParams[2], world);
    for (float value : world)
        WriteFloat(pScript, value);
    return 0;
}

// 0B8C=0,  samp is_cursor_active
static int8 CmdIsCursorActive(CScript* pScript)
{
    SetCondition(pScript, g_resamp->GetInput()->GetCursorMode() != RESAMP_CURSOR_HIDDEN);
    return 0;
}

// 0B8D=1,samp set_cursor_mode %1d%
static int8 CmdSetCursorMode(CScript* pScript)
{
    int32 mode = ReadInt(pScript);
    g_resamp->GetInput()->SetCursor((eReSAMPCursor)mode, mode >= RESAMP_CURSOR_NONE_LOCKS_KEYS && mode <= RESAMP_CURSOR_NONE_LOCKS_CAMERA);
    return 0;
}

// 0B8E=1,  %1d% = samp get_cursor_mode
static int8 CmdGetCursorMode(CScript* pScript)
{
    int32 mode = g_resamp->GetInput()->GetCursorMode();
    WriteInt(pScript, mode);
    SetCondition(pScript, mode != 0);
    return 0;
}

// colours

// 0B66=5,get_argb %1d% %2d% %3d% %4d% %5d%
static int8 CmdHexToArgb(CScript* pScript)
{
    uint32 color = (uint32)ReadInt(pScript);
    WriteInt(pScript, color >> 24);
    WriteInt(pScript, (color >> 16) & 0xff);
    WriteInt(pScript, (color >> 8) & 0xff);
    WriteInt(pScript, color & 0xff);
    return 0;
}

// 0B67=5,%5d% = argb %1d% %2d% %3d% %4d%
static int8 CmdArgbToHex(CScript* pScript)
{
    CollectParams(pScript, 4);
    uint32 color = ((uint32)(uint8)ScriptParams[0] << 24) | ((uint32)(uint8)ScriptParams[1] << 16) | ((uint32)(uint8)ScriptParams[2] << 8) | (uint8)ScriptParams[3];
    WriteInt(pScript, (int32)color);
    return 0;
}

// chat

// 0B74=5,  samp set_chat_string %1d% text %2d% prefix %3d% color_t %4d% color_p %5d%
static int8 CmdSetChatLine(CScript* pScript)
{
    int32 id = ReadInt(pScript);
    std::string text = ReadString(pScript);
    std::string prefix = ReadString(pScript);
    ReSAMPChatLine line;
    line.text = text.c_str();
    line.prefix = prefix.c_str();
    line.argb = (uint32)ReadInt(pScript);
    line.prefixArgb = (uint32)ReadInt(pScript);
    SetCondition(pScript, g_screen->SetChatLine(id, &line));
    return 0;
}

// 0B75=5,  samp get_chat_string %1d% text %2d% prefix %3d% color_t %4d% color_p %5d%
static int8 CmdGetChatLine(CScript* pScript)
{
    ReSAMPChatLine line;
    bool bResult = g_screen->GetChatLine(ReadInt(pScript), &line);
    if (bResult)
    {
        WriteStringArg(pScript, line.text);
        WriteStringArg(pScript, line.prefix);
        WriteInt(pScript, (int32)line.argb);
        WriteInt(pScript, (int32)line.prefixArgb);
    }
    else
        SkipArgs(pScript, 4);
    SetCondition(pScript, bResult);
    return 0;
}

// 0B76=1,samp set_chat_input_text %1d%
static int8 CmdSetChatInputText(CScript* pScript)
{
    g_screen->SetChatInput(ReadString(pScript).c_str());
    return 0;
}

// 0B77=1,  %1d% = samp get_chat_input_text
static int8 CmdGetChatInputText(CScript* pScript)
{
    const char* pText = g_screen->GetChatInput();
    WriteStringArg(pScript, pText ? pText : "");
    SetCondition(pScript, pText != NULL);
    return 0;
}

// 0B78=-1,sampfuncs_log %1d%
static int8 CmdLogToConsole(CScript* pScript)
{
    std::string text = ReadFormatted(pScript);
    Print("%s", ToUtf8(text.c_str()).c_str());
    return 0;
}

// 0B79=1,samp toggle_chat_input %1d%
static int8 CmdSetChatInputVisibility(CScript* pScript)
{
    g_screen->OpenChatInput(ReadInt(pScript) != 0);
    return 0;
}

// 0BD5=0,  samp is_scoreboard_open
static int8 CmdIsScoreboardVisible(CScript* pScript)
{
    SetCondition(pScript, g_screen->IsScoreboardOpen());
    return 0;
}

// 0BD6=1,samp toggle_scoreboard %1d%
static int8 CmdSetScoreboardVisibility(CScript* pScript)
{
    g_screen->OpenScoreboard(ReadInt(pScript) != 0);
    return 0;
}

// 0BDB=0,  samp is_chat_visible
static int8 CmdIsChatVisible(CScript* pScript)
{
    SetCondition(pScript, g_screen->GetChatMode() != 0);
    return 0;
}

// 0BDC=1,%1d% = samp get_chat_display_mode
static int8 CmdGetChatDisplayMode(CScript* pScript)
{
    WriteInt(pScript, g_screen->GetChatMode());
    return 0;
}

// 0BDD=1,samp set_chat_display_mode %1d%
static int8 CmdSetChatDisplayMode(CScript* pScript)
{
    g_screen->SetChatMode(ReadInt(pScript));
    return 0;
}

// 3d texts

struct tLabelArgs
{
    std::string text;
    ReSAMPLabel label;
};

static void ReadLabelArgs(CScript* pScript, tLabelArgs* pArgs)
{
    ReSAMPLabel& label = pArgs->label;
    pArgs->text = ReadString(pScript);
    label.text = pArgs->text.c_str();
    label.argb = (uint32)ReadInt(pScript);
    for (float& value : label.position)
        value = ReadFloat(pScript);
    label.distance = ReadFloat(pScript);
    label.throughWalls = ReadInt(pScript) != 0;
    label.player = (uint16)ReadInt(pScript);
    label.vehicle = (uint16)ReadInt(pScript);
}

// 0B44=10,samp %10d% = create_3d_text %1s% color %2d% at %3d% %4d% %5d% dist %6d% ignore_walls %7d% player_id %8d% vehicle_id %9d%
static int8 CmdCreateLabel(CScript* pScript)
{
    tLabelArgs args;
    ReadLabelArgs(pScript, &args);
    // from the top down, away from the server's
    int32 id = g_screen->SetLabel(-1, &args.label);
    WriteInt(pScript, id);
    SetCondition(pScript, id != -1);
    return 0;
}

// 0B45=1,samp destroy_3d_text %1d%
static int8 CmdDeleteLabel(CScript* pScript)
{
    SetCondition(pScript, g_screen->RemoveLabel(ReadInt(pScript)));
    return 0;
}

// 0B46=1,samp is_3d_text_exists %1d%
static int8 CmdDoesLabelExist(CScript* pScript)
{
    ReSAMPLabel label;
    SetCondition(pScript, g_screen->GetLabel(ReadInt(pScript), &label));
    return 0;
}

// 0C45=10,samp create_3d_text_with_id %1d% text %2d% color %3d% position %4d% %5d% %6d% distance %7d% ignore_walls %8d% player_id %9d% vehicle_id %10d%
static int8 CmdCreateLabelWithId(CScript* pScript)
{
    int32 id = ReadInt(pScript);
    tLabelArgs args;
    ReadLabelArgs(pScript, &args);
    if (id >= 0)
        g_screen->SetLabel(id, &args.label);
    return 0;
}

// 0C46=10,samp get_3d_text_info_by_id %1d% text %2d% color %3d% position %4d% %5d% %6d% distance %7d% ignore_walls %8d% player_id %9d% vehicle_id %10d%
static int8 CmdGetLabelParams(CScript* pScript)
{
    ReSAMPLabel label;
    bool bResult = g_screen->GetLabel(ReadInt(pScript), &label);
    if (bResult)
    {
        WriteInt(pScript, (int32)StringPointer(label.text));
        // rgba, as samp keeps it
        WriteInt(pScript, (int32)((label.argb << 8) | (label.argb >> 24)));
        for (float value : label.position)
            WriteFloat(pScript, value);
        WriteFloat(pScript, label.distance);
        WriteInt(pScript, label.throughWalls);
        WriteInt(pScript, label.player);
        WriteInt(pScript, label.vehicle);
    }
    else
        SkipArgs(pScript, 9);
    SetCondition(pScript, bResult);
    return 0;
}

// 0C47=2,samp set_3d_text_string %1d% text %2d%
static int8 CmdSetLabelText(CScript* pScript)
{
    int32 id = ReadInt(pScript);
    std::string text = ReadString(pScript);
    ReSAMPLabel label;
    bool bResult = g_screen->GetLabel(id, &label);
    if (bResult)
    {
        label.text = text.c_str();
        g_screen->SetLabel(id, &label);
    }
    SetCondition(pScript, bResult);
    return 0;
}

// textdraws

// 0C48=4,samp create_textdraw %1d% text %2d% position %3d% %4d%
static int8 CmdCreateTextDraw(CScript* pScript)
{
    int32 id = ReadInt(pScript);
    std::string text = ReadString(pScript);
    ReSAMPTextDraw textDraw = {};
    textDraw.text = text.c_str();
    textDraw.x = ReadFloat(pScript);
    textDraw.y = ReadFloat(pScript);
    textDraw.align = 1;
    textDraw.proportional = 1;
    textDraw.letterWidth = 0.25f;
    textDraw.letterHeight = 1.0f;
    textDraw.argb = 0xffffffff;
    textDraw.boxArgb = 0xff000000;
    textDraw.backgroundArgb = 0xff000000;
    textDraw.style = 1;
    textDraw.selectable = 1;
    g_screen->RemoveTextDraw(id);
    SetCondition(pScript, g_screen->SetTextDraw(id, &textDraw));
    return 0;
}

// 0C49=5,samp textdraw %1d% box %2d% color %3d% size %4d% %5d%
static int8 CmdSetTextDrawBox(CScript* pScript)
{
    int32 id = ReadInt(pScript);
    int32 use = ReadInt(pScript);
    uint32 color = (uint32)ReadInt(pScript);
    float width = ReadFloat(pScript);
    float height = ReadFloat(pScript);
    ReSAMPTextDraw textDraw;
    bool bResult = g_screen->GetTextDraw(id, &textDraw);
    if (bResult)
    {
        textDraw.box = (uint8)use;
        textDraw.boxArgb = color;
        textDraw.lineWidth = width;
        textDraw.lineHeight = height;
        bResult = g_screen->SetTextDraw(id, &textDraw);
    }
    SetCondition(pScript, bResult);
    return 0;
}

// 0C4A=2,samp textdraw %1d% align %2d%
static int8 CmdSetTextDrawAlignment(CScript* pScript)
{
    int32 id = ReadInt(pScript);
    int32 align = ReadInt(pScript);
    ReSAMPTextDraw textDraw;
    bool bResult = g_screen->GetTextDraw(id, &textDraw);
    if (bResult)
    {
        textDraw.align = (uint8)align;
        bResult = g_screen->SetTextDraw(id, &textDraw);
    }
    SetCondition(pScript, bResult);
    return 0;
}

// 0C4B=2,samp textdraw %1d% proportional %2d%
static int8 CmdSetTextDrawProportional(CScript* pScript)
{
    int32 id = ReadInt(pScript);
    int32 proportional = ReadInt(pScript);
    ReSAMPTextDraw textDraw;
    bool bResult = g_screen->GetTextDraw(id, &textDraw);
    if (bResult)
    {
        textDraw.proportional = (uint8)proportional;
        bResult = g_screen->SetTextDraw(id, &textDraw);
    }
    SetCondition(pScript, bResult);
    return 0;
}

// 0C4C=2,samp textdraw %1d% style %2d%
static int8 CmdSetTextDrawStyle(CScript* pScript)
{
    int32 id = ReadInt(pScript);
    int32 style = ReadInt(pScript);
    ReSAMPTextDraw textDraw;
    bool bResult = g_screen->GetTextDraw(id, &textDraw);
    if (bResult)
    {
        textDraw.style = (uint8)style;
        bResult = g_screen->SetTextDraw(id, &textDraw);
    }
    SetCondition(pScript, bResult);
    return 0;
}

// 0C4D=3,samp textdraw %1d% shadow %2d% color %3d%
static int8 CmdSetTextDrawShadow(CScript* pScript)
{
    int32 id = ReadInt(pScript);
    int32 shadow = ReadInt(pScript);
    uint32 color = (uint32)ReadInt(pScript);
    ReSAMPTextDraw textDraw;
    bool bResult = g_screen->GetTextDraw(id, &textDraw);
    if (bResult)
    {
        textDraw.shadow = (uint8)shadow;
        textDraw.backgroundArgb = color;
        bResult = g_screen->SetTextDraw(id, &textDraw);
    }
    SetCondition(pScript, bResult);
    return 0;
}

// 0C4E=3,samp textdraw %1d% outline %2d% color %3d%
static int8 CmdSetTextDrawOutline(CScript* pScript)
{
    int32 id = ReadInt(pScript);
    int32 outline = ReadInt(pScript);
    uint32 color = (uint32)ReadInt(pScript);
    ReSAMPTextDraw textDraw;
    bool bResult = g_screen->GetTextDraw(id, &textDraw);
    if (bResult)
    {
        textDraw.outline = (uint8)outline;
        textDraw.backgroundArgb = color;
        bResult = g_screen->SetTextDraw(id, &textDraw);
    }
    SetCondition(pScript, bResult);
    return 0;
}

// 0C4F=8,samp textdraw %1d% model %2d% rotation %3d% %4d% %5d% zoom %6d% colors %7d% %8d%
static int8 CmdSetTextDrawModel(CScript* pScript)
{
    int32 id = ReadInt(pScript);
    int32 model = ReadInt(pScript);
    float rotation[3];
    for (float& value : rotation)
        value = ReadFloat(pScript);
    float zoom = ReadFloat(pScript);
    int32 color1 = ReadInt(pScript);
    int32 color2 = ReadInt(pScript);
    ReSAMPTextDraw textDraw;
    bool bResult = g_screen->GetTextDraw(id, &textDraw);
    if (bResult)
    {
        textDraw.model = (int16)model;
        memcpy(textDraw.rotation, rotation, sizeof(rotation));
        textDraw.zoom = zoom;
        textDraw.vehicleColor1 = (int16)color1;
        textDraw.vehicleColor2 = (int16)color2;
        bResult = g_screen->SetTextDraw(id, &textDraw);
    }
    SetCondition(pScript, bResult);
    return 0;
}

// 0C50=2,samp textdraw %1d% set_string %2d%
static int8 CmdSetTextDrawText(CScript* pScript)
{
    int32 id = ReadInt(pScript);
    std::string text = ReadString(pScript);
    ReSAMPTextDraw textDraw;
    bool bResult = g_screen->GetTextDraw(id, &textDraw);
    if (bResult)
    {
        textDraw.text = text.c_str();
        bResult = g_screen->SetTextDraw(id, &textDraw);
    }
    SetCondition(pScript, bResult);
    return 0;
}

// 0C51=3,samp textdraw %1d% set_pos %2d% %3d%
static int8 CmdSetTextDrawPosition(CScript* pScript)
{
    int32 id = ReadInt(pScript);
    float x = ReadFloat(pScript);
    float y = ReadFloat(pScript);
    ReSAMPTextDraw textDraw;
    bool bResult = g_screen->GetTextDraw(id, &textDraw);
    if (bResult)
    {
        textDraw.x = x;
        textDraw.y = y;
        bResult = g_screen->SetTextDraw(id, &textDraw);
    }
    SetCondition(pScript, bResult);
    return 0;
}

// 0C52=4,samp textdraw %1d% set_letter_size %2d% %3d% color %4d%
static int8 CmdSetTextDrawLetter(CScript* pScript)
{
    int32 id = ReadInt(pScript);
    float width = ReadFloat(pScript);
    float height = ReadFloat(pScript);
    uint32 color = (uint32)ReadInt(pScript);
    ReSAMPTextDraw textDraw;
    bool bResult = g_screen->GetTextDraw(id, &textDraw);
    if (bResult)
    {
        textDraw.letterWidth = width;
        textDraw.letterHeight = height;
        textDraw.argb = color;
        bResult = g_screen->SetTextDraw(id, &textDraw);
    }
    SetCondition(pScript, bResult);
    return 0;
}

// the getters: the outputs skipped for no textdraw
static bool ReadTextDrawForGet(CScript* pScript, int32 numOutputs, ReSAMPTextDraw* pTextDraw)
{
    bool bResult = g_screen->GetTextDraw(ReadInt(pScript), pTextDraw);
    if (!bResult)
        SkipArgs(pScript, numOutputs);
    SetCondition(pScript, bResult);
    return bResult;
}

// 0C53=5,samp textdraw %1d% get_box_enabled %2d% color %3d% size %4d% %5d%
static int8 CmdGetTextDrawBox(CScript* pScript)
{
    ReSAMPTextDraw textDraw;
    if (ReadTextDrawForGet(pScript, 4, &textDraw))
    {
        WriteInt(pScript, textDraw.box);
        WriteInt(pScript, (int32)textDraw.boxArgb);
        WriteFloat(pScript, textDraw.lineWidth);
        WriteFloat(pScript, textDraw.lineHeight);
    }
    return 0;
}

// 0C54=2,samp textdraw %1d% get_align %2d%
static int8 CmdGetTextDrawAlignment(CScript* pScript)
{
    ReSAMPTextDraw textDraw;
    if (ReadTextDrawForGet(pScript, 1, &textDraw))
    {
        WriteInt(pScript, textDraw.align);
    }
    return 0;
}

// 0C55=2,samp textdraw %1d% get_proportional %2d%
static int8 CmdGetTextDrawProportional(CScript* pScript)
{
    ReSAMPTextDraw textDraw;
    if (ReadTextDrawForGet(pScript, 1, &textDraw))
        WriteInt(pScript, textDraw.proportional);
    return 0;
}

// 0C56=2,samp textdraw %1d% get_style %2d%
static int8 CmdGetTextDrawStyle(CScript* pScript)
{
    ReSAMPTextDraw textDraw;
    if (ReadTextDrawForGet(pScript, 1, &textDraw))
        WriteInt(pScript, (int32)textDraw.style);
    return 0;
}

// 0C57=3,samp textdraw %1d% get_shadow %2d% color %3d%
static int8 CmdGetTextDrawShadow(CScript* pScript)
{
    ReSAMPTextDraw textDraw;
    if (ReadTextDrawForGet(pScript, 2, &textDraw))
    {
        WriteInt(pScript, textDraw.shadow);
        WriteInt(pScript, (int32)textDraw.backgroundArgb);
    }
    return 0;
}

// 0C58=3,samp textdraw %1d% get_outline %2d% color %3d%
static int8 CmdGetTextDrawOutline(CScript* pScript)
{
    ReSAMPTextDraw textDraw;
    if (ReadTextDrawForGet(pScript, 2, &textDraw))
    {
        WriteInt(pScript, textDraw.outline);
        WriteInt(pScript, (int32)textDraw.backgroundArgb);
    }
    return 0;
}

// 0C59=8,samp textdraw %1d% get_model %2d% rotation %3d% %4d% %5d% zoom %6d% colors %7d% %8d%
static int8 CmdGetTextDrawModel(CScript* pScript)
{
    ReSAMPTextDraw textDraw;
    if (ReadTextDrawForGet(pScript, 7, &textDraw))
    {
        WriteInt(pScript, (uint16)textDraw.model);
        WriteFloat(pScript, textDraw.rotation[0]);
        WriteFloat(pScript, textDraw.rotation[1]);
        WriteFloat(pScript, textDraw.rotation[2]);
        WriteFloat(pScript, textDraw.zoom);
        WriteInt(pScript, (uint16)textDraw.vehicleColor1);
        WriteInt(pScript, (uint16)textDraw.vehicleColor2);
    }
    return 0;
}

// 0C5A=2,samp textdraw %1d% get_string %2d%
static int8 CmdGetTextDrawText(CScript* pScript)
{
    ReSAMPTextDraw textDraw;
    if (ReadTextDrawForGet(pScript, 1, &textDraw))
        WriteStringArg(pScript, textDraw.text);
    return 0;
}

// 0C5B=3,samp textdraw %1d% get_pos %2d% %3d%
static int8 CmdGetTextDrawPosition(CScript* pScript)
{
    ReSAMPTextDraw textDraw;
    if (ReadTextDrawForGet(pScript, 2, &textDraw))
    {
        WriteFloat(pScript, textDraw.x);
        WriteFloat(pScript, textDraw.y);
    }
    return 0;
}

// 0C5C=4,samp textdraw %1d% get_letter_size %2d% %3d% color %4d%
static int8 CmdGetTextDrawLetter(CScript* pScript)
{
    ReSAMPTextDraw textDraw;
    if (ReadTextDrawForGet(pScript, 3, &textDraw))
    {
        WriteFloat(pScript, textDraw.letterWidth);
        WriteFloat(pScript, textDraw.letterHeight);
        WriteInt(pScript, (int32)textDraw.argb);
    }
    return 0;
}

// 0C5D=1,samp is_textdraw_exists %1d%
static int8 CmdDoesTextDrawExist(CScript* pScript)
{
    ReSAMPTextDraw textDraw;
    SetCondition(pScript, g_screen->GetTextDraw(ReadInt(pScript), &textDraw));
    return 0;
}

// 0C5E=1,samp textdraw_delete %1d%
static int8 CmdDeleteTextDraw(CScript* pScript)
{
    SetCondition(pScript, g_screen->RemoveTextDraw(ReadInt(pScript)));
    return 0;
}

void RegisterScreenCommands()
{
    static const tCommand s_aCommands[] = {
        {0x0B3B, CmdShowDialog},
        {0x0B3C, CmdHasDialogResponded},
        {0x0B44, CmdCreateLabel},
        {0x0B45, CmdDeleteLabel},
        {0x0B46, CmdDoesLabelExist},
        {0x0B47, CmdCloseDialogWithButton},
        {0x0B48, CmdGetDialogListItem},
        {0x0B49, CmdSelectDialogListItem},
        {0x0B4A, CmdGetDialogEditboxText},
        {0x0B4B, CmdSetDialogEditboxText},
        {0x0B4C, CmdIsDialogActive},
        {0x0B4D, CmdGetDialogStyle},
        {0x0B4E, CmdGetDialogId},
        {0x0B50, CmdGetObjectById},
        {0x0B51, CmdGetPickupById},
        {0x0B52, CmdGetObjectId},
        {0x0B53, CmdGetPickupId},
        {0x0B54, CmdGetDialogListItemsCount},
        {0x0B55, CmdWorldToScreen},
        {0x0B56, CmdSetButton},
        {0x0B5A, CmdGetScreenResolution},
        {0x0B5B, CmdGetDialogListItemText},
        {0x0B5D, CmdSetCursorVisibility},
        {0x0B5E, CmdGetCursorCoords},
        {0x0B5F, CmdWindowToGameScreen},
        {0x0B60, CmdGameToWindowScreen},
        {0x0B66, CmdHexToArgb},
        {0x0B67, CmdArgbToHex},
        {0x0B74, CmdSetChatLine},
        {0x0B75, CmdGetChatLine},
        {0x0B76, CmdSetChatInputText},
        {0x0B77, CmdGetChatInputText},
        {0x0B78, CmdLogToConsole},
        {0x0B79, CmdSetChatInputVisibility},
        {0x0B8C, CmdIsCursorActive},
        {0x0B8D, CmdSetCursorMode},
        {0x0B8E, CmdGetCursorMode},
        {0x0B8F, CmdScreenToWorld},
        {0x0BD5, CmdIsScoreboardVisible},
        {0x0BD6, CmdSetScoreboardVisibility},
        {0x0BD7, CmdGetDialogContent},
        {0x0BD8, CmdGetDialogTitle},
        {0x0BD9, CmdSetDialogClientside},
        {0x0BDA, CmdIsDialogClientside},
        {0x0BDB, CmdIsChatVisible},
        {0x0BDC, CmdGetChatDisplayMode},
        {0x0BDD, CmdSetChatDisplayMode},
        {0x0C45, CmdCreateLabelWithId},
        {0x0C46, CmdGetLabelParams},
        {0x0C47, CmdSetLabelText},
        {0x0C48, CmdCreateTextDraw},
        {0x0C49, CmdSetTextDrawBox},
        {0x0C4A, CmdSetTextDrawAlignment},
        {0x0C4B, CmdSetTextDrawProportional},
        {0x0C4C, CmdSetTextDrawStyle},
        {0x0C4D, CmdSetTextDrawShadow},
        {0x0C4E, CmdSetTextDrawOutline},
        {0x0C4F, CmdSetTextDrawModel},
        {0x0C50, CmdSetTextDrawText},
        {0x0C51, CmdSetTextDrawPosition},
        {0x0C52, CmdSetTextDrawLetter},
        {0x0C53, CmdGetTextDrawBox},
        {0x0C54, CmdGetTextDrawAlignment},
        {0x0C55, CmdGetTextDrawProportional},
        {0x0C56, CmdGetTextDrawStyle},
        {0x0C57, CmdGetTextDrawShadow},
        {0x0C58, CmdGetTextDrawOutline},
        {0x0C59, CmdGetTextDrawModel},
        {0x0C5A, CmdGetTextDrawText},
        {0x0C5B, CmdGetTextDrawPosition},
        {0x0C5C, CmdGetTextDrawLetter},
        {0x0C5D, CmdDoesTextDrawExist},
        {0x0C5E, CmdDeleteTextDraw},
    };
    RegisterCommands(s_aCommands);
}
