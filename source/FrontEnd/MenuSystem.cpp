#include "MenuSystem.h"

#include "../App/Skeleton.h"
#include "../Audio/AudioEngine.h"
#include "../Audio/GameAudioEvents.h"
#include "../Core/Maths/Rect.h"
#include "../Core/Timer.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Peds/Input/Pad.h"
#include "../Renderer/Font.h"
#include "../Renderer/ScreenScale.h"
#include "../Renderer/Sprite2d.h"
#include "../World/Camera/Camera.h"
#include "Frontend.h"
#include "HudColour.h"
#include "Messages.h"
#include "Text.h"

#include <tracy/Tracy.hpp>

#include <string.h>

int8 CMenuSystem::CurrentMenuInUse;
bool CMenuSystem::MenuInUse[MAX_NUM_MENUS];
uint8 CMenuSystem::num_menus_in_use;

CSelectableMenu* MenuNumber[MAX_NUM_MENUS];

void CMenuSystem::Initialise()
{
    for (uint32 i = 0; i < MAX_NUM_MENUS; i++)
    {
        if (MenuInUse[i])
            SwitchOffMenu(i);
    }

    CurrentMenuInUse = 0;
}

uint8 CMenuSystem::CreateNewMenu(uint8 type, const char* Header, float x, float y, float column_size, uint8 num_columns, bool input, bool border, uint8 orientation)
{
    // the first free place. the original takes the number of open menus: one more than fit went past the list, and with
    // the first one closed the new one took the place of the other
    uint8 this_menu_id = 0;
    while (this_menu_id < MAX_NUM_MENUS && MenuInUse[this_menu_id])
        this_menu_id++;
    if (this_menu_id == MAX_NUM_MENUS)
    {
        this_menu_id = MAX_NUM_MENUS - 1;
        SwitchOffMenu(this_menu_id);
    }
    uint8 count;

    MenuNumber[this_menu_id] = new CSelectableMenu;

    MenuInUse[this_menu_id] = true;
    MenuNumber[this_menu_id]->type = type;

    switch (type)
    {
        case MENU_TYPE_STANDARD:
            MenuNumber[this_menu_id]->TotalItemsInThisMenu = 0;
            MenuNumber[this_menu_id]->TotalColumnsInThisMenu = num_columns < MAX_MENU_COLUMNS ? num_columns : MAX_MENU_COLUMNS;
            MenuNumber[this_menu_id]->CurrentSelectedItem = 0;
            MenuNumber[this_menu_id]->InputEnabled = input;
            MenuNumber[this_menu_id]->UseDPad = true;
            MenuNumber[this_menu_id]->x_pos = x;
            MenuNumber[this_menu_id]->y_pos = y;
            MenuNumber[this_menu_id]->border = border;

            if (Header)
                StrCopy(MenuNumber[this_menu_id]->MainHeader, Header);
            else
                MenuNumber[this_menu_id]->MainHeader[0] = 0;

            MenuNumber[this_menu_id]->CurrentOptionInUse = MENU_NONE;

            ActivateItems(this_menu_id, true, true, true, true, true, true, true, true, true, true, true, true);

            for (count = 0; count < MAX_MENU_COLUMNS; count++)
            {
                MenuNumber[this_menu_id]->ColumnSize[count] = column_size;
                MenuNumber[this_menu_id]->ItemOrientation[count] = orientation;
                MenuNumber[this_menu_id]->HeaderOrientation[count] = -1;
                MenuNumber[this_menu_id]->ColumnHeader[count][0] = 0;

                for (uint8 c = 0; c < MAX_MENU_ITEMS; c++)
                {
                    MenuNumber[this_menu_id]->Item[count][c][0] = 0;
                    MenuNumber[this_menu_id]->ItemHighlight[c] = false;
                }
            }
            break;
        case MENU_TYPE_GRID:
            MenuNumber[this_menu_id]->ColumnSize[0] = column_size;
            MenuNumber[this_menu_id]->border = border;
            MenuNumber[this_menu_id]->InputEnabled = input;
            MenuNumber[this_menu_id]->UseDPad = true;
            MenuNumber[this_menu_id]->TotalColumnsInThisMenu = num_columns < MAX_GRID_COLUMNS ? num_columns : MAX_GRID_COLUMNS;
            MenuNumber[this_menu_id]->x_pos = x;
            MenuNumber[this_menu_id]->y_pos = y;
            MenuNumber[this_menu_id]->CurrentOptionInUse = MENU_NONE;
            MenuNumber[this_menu_id]->CurrentSelectedItem = 0;
            MenuNumber[this_menu_id]->TotalItemsInThisMenu = MenuNumber[this_menu_id]->TotalColumnsInThisMenu * MenuNumber[this_menu_id]->TotalColumnsInThisMenu;

            FillGridWithCarColours(this_menu_id);
            break;
    }

    num_menus_in_use++;

    return this_menu_id;
}

void CMenuSystem::SwitchOffMenu(uint8 id)
{
    if (MenuInUse[id])
    {
        delete MenuNumber[id];
        num_menus_in_use--;
        MenuInUse[id] = false;

        CurrentMenuInUse = 0;
        // the limit first: read before it, the compiler takes the index as in range and leaves the limit out
        while (CurrentMenuInUse < MAX_NUM_MENUS && !MenuInUse[CurrentMenuInUse])
            CurrentMenuInUse++;

        if (CurrentMenuInUse == MAX_NUM_MENUS)
            CurrentMenuInUse = 0;
    }
}

void CMenuSystem::Process(int8 menu_num)
{
    ZoneScopedN("CMenuSystem::Process");
    if (menu_num == MENU_NONE)
    {
        for (uint8 count = 0; count < MAX_NUM_MENUS; count++)
        {
            if (count != CurrentMenuInUse)
            {
                if (MenuInUse[count])
                    Display(count, false);
            }
        }

        if (MenuInUse[CurrentMenuInUse])
        {
            Display(CurrentMenuInUse, true);

            if (MenuNumber[CurrentMenuInUse]->InputEnabled)
                Input(CurrentMenuInUse);
        }
    }
    else
    {
        if (MenuInUse[menu_num])
        {
            Display(menu_num, true);

            if (MenuNumber[menu_num]->InputEnabled)
                Input(menu_num);
        }
    }
}

int8 CMenuSystem::CheckForAccept(uint8 id)
{
    if (MenuInUse[id])
        return MenuNumber[id]->CurrentOptionInUse;

    return MENU_NONE;
}

int8 CMenuSystem::CheckForSelected(uint8 id)
{
    if (MenuInUse[id])
        return MenuNumber[id]->CurrentSelectedItem;

    return MENU_NONE;
}

void CMenuSystem::Input(uint8 id)
{
    switch (MenuNumber[id]->type)
    {
        case MENU_TYPE_STANDARD:
            InputStandardMenu(id);
            break;
        case MENU_TYPE_GRID:
            InputGridMenu(id);
            break;
    }
}

// each direction steps once and then keeps stepping while the item is inactive or blank
void CMenuSystem::InputStandardMenu(uint8 id)
{
    if (CurrentMenuInUse < 0)
        CurrentMenuInUse = MAX_NUM_MENUS - 1;
    while (CurrentMenuInUse > 0 && !MenuInUse[CurrentMenuInUse])
        CurrentMenuInUse--;

    if (CurrentMenuInUse >= MAX_NUM_MENUS)
        CurrentMenuInUse = 0;
    while (CurrentMenuInUse < MAX_NUM_MENUS && !MenuInUse[CurrentMenuInUse])
        CurrentMenuInUse++;

    if (CPad::GetPad(0)->ButtonTriangleJustDown())
    {
        if (TIMER_NOT_PAUSED)
            AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_BACK, 0.0f, 1.0f);
    }

    if (CPad::GetPad(0)->ButtonCrossJustDown() || (TIMER_PAUSED && CPad::GetPad(0)->NewKeyState.kENTER && !CPad::GetPad(0)->OldKeyState.kENTER))
    {
        if (TIMER_NOT_PAUSED)
            AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_SELECT, 0.0f, 1.0f);

        if (MenuNumber[id]->ItemActive[MenuNumber[id]->CurrentSelectedItem])
            MenuNumber[id]->CurrentOptionInUse = MenuNumber[id]->CurrentSelectedItem;
    }

    if (MenuNumber[id]->CurrentOptionInUse != MenuNumber[id]->CurrentSelectedItem)
        MenuNumber[id]->CurrentOptionInUse = MENU_NONE;

    if (MenuNumber[id]->TotalItemsInThisMenu <= 1)
        return;

    if (CPad::GetPad(0)->GetAnaloguePadUp() || (MenuNumber[id]->UseDPad && CPad::GetPad(0)->DPadUpJustDown()) ||
        (TIMER_PAUSED && CPad::GetPad(0)->NewKeyState.kUP && !CPad::GetPad(0)->OldKeyState.kUP))
    {
        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_HIGHLIGHT, 0.0f, 1.0f);
        MenuNumber[id]->CurrentSelectedItem--;
        while ((!MenuNumber[id]->ItemActive[MenuNumber[id]->CurrentSelectedItem] || !MenuNumber[id]->Item[0][MenuNumber[id]->CurrentSelectedItem][0]) &&
               MenuNumber[id]->CurrentSelectedItem >= 0)
            MenuNumber[id]->CurrentSelectedItem--;
    }

    if (CPad::GetPad(0)->GetAnaloguePadDown() || (MenuNumber[id]->UseDPad && CPad::GetPad(0)->DPadDownJustDown()) ||
        (TIMER_PAUSED && CPad::GetPad(0)->NewKeyState.kDOWN && !CPad::GetPad(0)->OldKeyState.kDOWN))
    {
        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_HIGHLIGHT, 0.0f, 1.0f);
        MenuNumber[id]->CurrentSelectedItem++;
        while ((!MenuNumber[id]->ItemActive[MenuNumber[id]->CurrentSelectedItem] || !MenuNumber[id]->Item[0][MenuNumber[id]->CurrentSelectedItem][0]) &&
               MenuNumber[id]->CurrentSelectedItem < MenuNumber[id]->TotalItemsInThisMenu)
            MenuNumber[id]->CurrentSelectedItem++;
    }

    if (MenuNumber[id]->CurrentSelectedItem < 0)
    {
        MenuNumber[id]->CurrentSelectedItem = MenuNumber[id]->TotalItemsInThisMenu - 1;
        while ((!MenuNumber[id]->ItemActive[MenuNumber[id]->CurrentSelectedItem] || !MenuNumber[id]->Item[0][MenuNumber[id]->CurrentSelectedItem][0]) &&
               MenuNumber[id]->CurrentSelectedItem >= 0)
            MenuNumber[id]->CurrentSelectedItem--;
    }

    if (MenuNumber[id]->CurrentSelectedItem >= MenuNumber[id]->TotalItemsInThisMenu)
    {
        MenuNumber[id]->CurrentSelectedItem = 0;
        while ((!MenuNumber[id]->ItemActive[MenuNumber[id]->CurrentSelectedItem] || !MenuNumber[id]->Item[0][MenuNumber[id]->CurrentSelectedItem][0]) &&
               MenuNumber[id]->CurrentSelectedItem < MenuNumber[id]->TotalItemsInThisMenu)
            MenuNumber[id]->CurrentSelectedItem++;
    }
}

void CMenuSystem::InputGridMenu(uint8 id)
{
    if (CPad::GetPad(0)->ButtonCrossJustDown() || (TIMER_PAUSED && CPad::GetPad(0)->NewKeyState.kENTER && !CPad::GetPad(0)->OldKeyState.kENTER))
    {
        if (MenuNumber[id]->ItemActive[MenuNumber[id]->CurrentSelectedItem])
            MenuNumber[id]->CurrentOptionInUse = MenuNumber[id]->CurrentSelectedItem;
    }

    if (MenuNumber[id]->CurrentOptionInUse != MenuNumber[id]->CurrentSelectedItem)
        MenuNumber[id]->CurrentOptionInUse = MENU_NONE;

    if (CPad::GetPad(0)->GetAnaloguePadUp() || (MenuNumber[id]->UseDPad && CPad::GetPad(0)->DPadUpJustDown()))
    {
        if (MenuNumber[id]->CurrentSelectedItem >= MenuNumber[id]->TotalColumnsInThisMenu)
            MenuNumber[id]->CurrentSelectedItem -= MenuNumber[id]->TotalColumnsInThisMenu;
    }

    if (CPad::GetPad(0)->GetAnaloguePadDown() || (MenuNumber[id]->UseDPad && CPad::GetPad(0)->DPadDownJustDown()))
    {
        if (MenuNumber[id]->CurrentSelectedItem < MenuNumber[id]->TotalItemsInThisMenu - MenuNumber[id]->TotalColumnsInThisMenu)
            MenuNumber[id]->CurrentSelectedItem += MenuNumber[id]->TotalColumnsInThisMenu;
    }

    if (CPad::GetPad(0)->GetAnaloguePadLeft() || (MenuNumber[id]->UseDPad && CPad::GetPad(0)->DPadLeftJustDown()))
    {
        if (MenuNumber[id]->CurrentSelectedItem > 0)
            MenuNumber[id]->CurrentSelectedItem--;
    }

    if (CPad::GetPad(0)->GetAnaloguePadRight() || (MenuNumber[id]->UseDPad && CPad::GetPad(0)->DPadRightJustDown()))
    {
        if (MenuNumber[id]->CurrentSelectedItem < MenuNumber[id]->TotalItemsInThisMenu - 1)
            MenuNumber[id]->CurrentSelectedItem++;
    }
}

void CMenuSystem::Display(uint8 id, bool selected)
{
    switch (MenuNumber[id]->type)
    {
        case MENU_TYPE_STANDARD:
            DisplayStandardMenu(id, selected);
            break;
        case MENU_TYPE_GRID:
            DisplayGridMenu(id, selected);
            break;
    }
}

void CMenuSystem::DisplayStandardMenu(uint8 id, bool selected)
{
    uint8 colour_fade = 0;
    uint16 y = MENU_FIRST_ROW_Y * (RsGlobal.screenHeight * (1.0f / DEFAULT_SCREEN_HEIGHT));

    if (!selected)
        colour_fade = MENU_UNSELECTED_FADE;

    if (MenuNumber[id]->border)
    {
        uint8 adjust_value;
        uint16 total_col_size = 0;

        adjust_value = MENU_BORDER_EXTRA_HEIGHT;

        for (uint8 Column = 0; Column < MenuNumber[id]->TotalColumnsInThisMenu; Column++)
        {
            total_col_size += MenuNumber[id]->ColumnSize[Column];

            if (MenuNumber[id]->ColumnHeader[Column][0])
            {
                adjust_value = MENU_BORDER_EXTRA_HEIGHT_HEADERS;
                y = MENU_FIRST_ROW_Y_HEADERS * (RsGlobal.screenHeight * (1.0f / DEFAULT_SCREEN_HEIGHT));
            }
        }

        FrontEndMenuManager.DrawWindow(CRect(MenuNumber[id]->x_pos, MenuNumber[id]->y_pos,
                                             MenuNumber[id]->x_pos + MENU_BORDER_EXTRA_WIDTH * (RsGlobal.screenWidth * (1.0f / DEFAULT_SCREEN_WIDTH)) + total_col_size,
                                             MenuNumber[id]->y_pos +
                                                 ((MENU_ROW_HEIGHT * (RsGlobal.screenHeight * (1.0f / DEFAULT_SCREEN_HEIGHT))) * MenuNumber[id]->TotalItemsInThisMenu) +
                                                 (RsGlobal.screenHeight * (1.0f / DEFAULT_SCREEN_HEIGHT)) * adjust_value),
                                       MenuNumber[id]->MainHeader, colour_fade, CRGBA(0, 0, 0, 190), SWIRLS_NONE, true);
    }

    CFont::SetFontStyle(FO_FONT_STYLE_STANDARD);
    CFont::SetScale(MENU_TEXT_SCALE * (RsGlobal.screenWidth * (1.0f / DEFAULT_SCREEN_WIDTH)), (RsGlobal.screenHeight * (1.0f / DEFAULT_SCREEN_HEIGHT)));
    CFont::SetDropShadowPosition(2);
    CFont::SetDropColor(CRGBA(0, 0, 0, 255));
    CFont::SetOrientation(FO_CENTRE);

    for (uint8 Column = 0; Column < MenuNumber[id]->TotalColumnsInThisMenu; Column++)
    {
        if (MenuNumber[id]->ColumnHeader[Column][0])
        {
            uint8 CurrentOrientation;
            if (MenuNumber[id]->HeaderOrientation[Column] < 0)
                CurrentOrientation = MenuNumber[id]->ItemOrientation[Column];
            else
                CurrentOrientation = MenuNumber[id]->HeaderOrientation[Column];

            CFont::SetOrientation(CurrentOrientation);
            CFont::SetColor(CRGBA(225 - colour_fade, 225 - colour_fade, 225 - colour_fade, 255));

            uint16 total_column_width = 0;

            for (uint8 c = 0; c < Column; c++)
                total_column_width += MenuNumber[id]->ColumnSize[c];

            switch (CurrentOrientation)
            {
                case FO_RIGHT:
                    CFont::PrintString(MenuNumber[id]->x_pos + MENU_TEXT_X_OFFSET * (RsGlobal.screenWidth * (1.0f / DEFAULT_SCREEN_WIDTH)) + total_column_width +
                                           MenuNumber[id]->ColumnSize[Column],
                                       MenuNumber[id]->y_pos + MENU_HEADER_Y * (RsGlobal.screenHeight * (1.0f / DEFAULT_SCREEN_HEIGHT)),
                                       TheText.Get(MenuNumber[id]->ColumnHeader[Column]));
                    break;
                case FO_CENTRE:
                    CFont::PrintString(MenuNumber[id]->x_pos + MENU_TEXT_X_OFFSET * (RsGlobal.screenWidth * (1.0f / DEFAULT_SCREEN_WIDTH)) + total_column_width +
                                           MenuNumber[id]->ColumnSize[Column] * 0.5f,
                                       MenuNumber[id]->y_pos + MENU_HEADER_Y * (RsGlobal.screenHeight * (1.0f / DEFAULT_SCREEN_HEIGHT)),
                                       TheText.Get(MenuNumber[id]->ColumnHeader[Column]));
                    break;
                default:
                    CFont::PrintString(MenuNumber[id]->x_pos + MENU_TEXT_X_OFFSET * (RsGlobal.screenWidth * (1.0f / DEFAULT_SCREEN_WIDTH)) + total_column_width,
                                       MenuNumber[id]->y_pos + MENU_HEADER_Y * (RsGlobal.screenHeight * (1.0f / DEFAULT_SCREEN_HEIGHT)),
                                       TheText.Get(MenuNumber[id]->ColumnHeader[Column]));
                    break;
            }
        }
    }

    for (uint8 count = 0; count < MenuNumber[id]->TotalItemsInThisMenu; count++)
    {
        for (uint8 Column = 0; Column < MenuNumber[id]->TotalColumnsInThisMenu; Column++)
        {
            if (MenuNumber[id]->Item[Column][count][0])
            {
                if (MenuNumber[id]->InputEnabled)
                {
                    if (count == MenuNumber[id]->CurrentSelectedItem && MenuNumber[id]->ItemActive[count])
                        CFont::SetColor(CRGBA(HudColour.value[HUD_COLOUR_LIGHTBLUE].red - colour_fade, HudColour.value[HUD_COLOUR_LIGHTBLUE].green - colour_fade,
                                              HudColour.value[HUD_COLOUR_LIGHTBLUE].blue - colour_fade, 255));
                    else if (MenuNumber[id]->ItemHighlight[count])
                        CFont::SetColor(CRGBA(HudColour.value[HUD_COLOUR_GREEN].red - colour_fade, HudColour.value[HUD_COLOUR_GREEN].green - colour_fade,
                                              HudColour.value[HUD_COLOUR_GREEN].blue - colour_fade, 255));
                    else if (MenuNumber[id]->ItemActive[count])
                        CFont::SetColor(CRGBA(HudColour.value[HUD_COLOUR_DARKBLUE_FRONTEND].red - colour_fade, HudColour.value[HUD_COLOUR_DARKBLUE_FRONTEND].green - colour_fade,
                                              HudColour.value[HUD_COLOUR_DARKBLUE_FRONTEND].blue - colour_fade, 255));
                    else
                        CFont::SetColor(CRGBA(HudColour.value[HUD_COLOUR_GREY].red - colour_fade, HudColour.value[HUD_COLOUR_GREY].green - colour_fade,
                                              HudColour.value[HUD_COLOUR_GREY].blue - colour_fade, 255));
                }
                else
                {
                    if (MenuNumber[id]->ItemHighlight[count])
                        CFont::SetColor(CRGBA(HudColour.value[HUD_COLOUR_GREEN].red - colour_fade, HudColour.value[HUD_COLOUR_GREEN].green - colour_fade,
                                              HudColour.value[HUD_COLOUR_GREEN].blue - colour_fade, 255));
                    else if (MenuNumber[id]->ItemActive[count])
                        CFont::SetColor(CRGBA(HudColour.value[HUD_COLOUR_LIGHTBLUE].red - colour_fade, HudColour.value[HUD_COLOUR_LIGHTBLUE].green - colour_fade,
                                              HudColour.value[HUD_COLOUR_LIGHTBLUE].blue - colour_fade, 255));
                    else
                        CFont::SetColor(CRGBA(HudColour.value[HUD_COLOUR_DARKBLUE_FRONTEND].red - colour_fade, HudColour.value[HUD_COLOUR_DARKBLUE_FRONTEND].green - colour_fade,
                                              HudColour.value[HUD_COLOUR_DARKBLUE_FRONTEND].blue - colour_fade, 255));
                }

                if (MenuNumber[id]->Item[Column][count][0])
                {
                    char TempString[400];
                    CMessages::InsertNumberInString(TheText.Get(MenuNumber[id]->Item[Column][count]), MenuNumber[id]->FirstNumberToInsert[Column][count],
                                                    MenuNumber[id]->SecondNumberToInsert[Column][count], -1, -1, -1, -1, TempString);

                    CFont::SetOrientation(MenuNumber[id]->ItemOrientation[Column]);
                    CMessages::InsertPlayerControlKeysInString(TempString);

                    float adptsize = MENU_TEXT_SCALE;
                    CFont::SetScale(MENU_TEXT_SCALE * (RsGlobal.screenWidth * (1.0f / DEFAULT_SCREEN_WIDTH)), RsGlobal.screenHeight * (1.0f / DEFAULT_SCREEN_HEIGHT));

                    float width = CFont::GetStringWidth(TempString, true);
                    while (width > MenuNumber[id]->ColumnSize[Column])
                    {
                        adptsize -= MENU_TEXT_SCALE_STEP;
                        CFont::SetScale(adptsize * (RsGlobal.screenWidth * (1.0f / DEFAULT_SCREEN_WIDTH)), RsGlobal.screenHeight * (1.0f / DEFAULT_SCREEN_HEIGHT));
                        width = CFont::GetStringWidth(TempString, true);
                    }

                    uint16 total_column_width = 0;

                    for (uint8 c = 0; c < Column; c++)
                        total_column_width += MenuNumber[id]->ColumnSize[c];

                    switch (MenuNumber[id]->ItemOrientation[Column])
                    {
                        case FO_RIGHT:
                            CFont::PrintString(MenuNumber[id]->x_pos + MENU_TEXT_X_OFFSET * (RsGlobal.screenWidth * (1.0f / DEFAULT_SCREEN_WIDTH)) + total_column_width +
                                                   MenuNumber[id]->ColumnSize[Column],
                                               MenuNumber[id]->y_pos + y, TempString);
                            break;
                        case FO_CENTRE:
                            CFont::PrintString(MenuNumber[id]->x_pos + MENU_TEXT_X_OFFSET * (RsGlobal.screenWidth * (1.0f / DEFAULT_SCREEN_WIDTH)) + total_column_width +
                                                   MenuNumber[id]->ColumnSize[Column] * 0.5f,
                                               MenuNumber[id]->y_pos + y, TempString);
                            break;
                        default:
                            CFont::PrintString(MenuNumber[id]->x_pos + MENU_TEXT_X_OFFSET * (RsGlobal.screenWidth * (1.0f / DEFAULT_SCREEN_WIDTH)) + total_column_width,
                                               MenuNumber[id]->y_pos + y, TempString);
                            break;
                    }
                }
            }
        }

        y += MENU_ROW_HEIGHT * (RsGlobal.screenHeight * (1.0f / DEFAULT_SCREEN_HEIGHT));
    }
}

void CMenuSystem::DisplayGridMenu(uint8 id, bool selected)
{
    uint8 colour_fade = 0;

    if (!selected)
        colour_fade = MENU_UNSELECTED_FADE;

    if (MenuNumber[id]->border)
    {
        FrontEndMenuManager.DrawWindow(CRect(MenuNumber[id]->x_pos, MenuNumber[id]->y_pos,
                                             MenuNumber[id]->x_pos + MenuNumber[id]->ColumnSize[0] * MenuNumber[id]->TotalColumnsInThisMenu,
                                             MenuNumber[id]->y_pos + MenuNumber[id]->ColumnSize[0] * MenuNumber[id]->TotalColumnsInThisMenu),
                                       NULL, colour_fade, CRGBA(0, 0, 0, 190), SWIRLS_NONE, true);
    }

    uint8 colour_count = 0;
    for (uint8 Row = 0; Row < MenuNumber[id]->TotalColumnsInThisMenu; Row++)
    {
        for (uint8 Column = 0; Column < MenuNumber[id]->TotalColumnsInThisMenu; Column++)
        {
            rw::RGBA col = CVehicleModelInfo::GetVehicleColour(MenuNumber[id]->CarColsNum[colour_count]);

            if (colour_count == MenuNumber[id]->CurrentSelectedItem)
            {
                CSprite2d::DrawRect(CRect(MenuNumber[id]->x_pos + MenuNumber[id]->ColumnSize[0] * Column, MenuNumber[id]->y_pos + MenuNumber[id]->ColumnSize[0] * Row,
                                          MenuNumber[id]->x_pos + MenuNumber[id]->ColumnSize[0] + MenuNumber[id]->ColumnSize[0] * Column,
                                          MenuNumber[id]->y_pos + MenuNumber[id]->ColumnSize[0] + MenuNumber[id]->ColumnSize[0] * Row),
                                    CRGBA(225, 225, 225, 255));
            }

            CSprite2d::DrawRect(CRect(MenuNumber[id]->x_pos + GRID_SWATCH_INSET * (RsGlobal.screenWidth * (1.0f / DEFAULT_SCREEN_WIDTH)) + MenuNumber[id]->ColumnSize[0] * Column,
                                      (MenuNumber[id]->y_pos + GRID_SWATCH_INSET * (RsGlobal.screenHeight * (1.0f / DEFAULT_SCREEN_HEIGHT)) + MenuNumber[id]->ColumnSize[0] * Row),
                                      MenuNumber[id]->x_pos + MenuNumber[id]->ColumnSize[0] - GRID_SWATCH_INSET * (RsGlobal.screenWidth * (1.0f / DEFAULT_SCREEN_WIDTH)) +
                                          MenuNumber[id]->ColumnSize[0] * Column,
                                      MenuNumber[id]->y_pos + MenuNumber[id]->ColumnSize[0] - GRID_SWATCH_INSET * (RsGlobal.screenHeight * (1.0f / DEFAULT_SCREEN_HEIGHT)) +
                                          MenuNumber[id]->ColumnSize[0] * Row),
                                CRGBA(col.red, col.green, col.blue, 255));

            colour_count++;
        }
    }
}

void CMenuSystem::ActivateItems(uint8 id, bool active1, bool active2, bool active3, bool active4, bool active5, bool active6, bool active7, bool active8, bool active9,
                                bool active10, bool active11, bool active12)
{
    MenuNumber[id]->ItemActive[0] = active1;
    MenuNumber[id]->ItemActive[1] = active2;
    MenuNumber[id]->ItemActive[2] = active3;
    MenuNumber[id]->ItemActive[3] = active4;
    MenuNumber[id]->ItemActive[4] = active5;
    MenuNumber[id]->ItemActive[5] = active6;
    MenuNumber[id]->ItemActive[6] = active7;
    MenuNumber[id]->ItemActive[7] = active8;
    MenuNumber[id]->ItemActive[8] = active9;
    MenuNumber[id]->ItemActive[9] = active10;
    MenuNumber[id]->ItemActive[10] = active11;
    MenuNumber[id]->ItemActive[11] = active12;

    while ((!MenuNumber[id]->ItemActive[MenuNumber[id]->CurrentSelectedItem] || !MenuNumber[id]->Item[0][MenuNumber[id]->CurrentSelectedItem][0]) &&
           MenuNumber[id]->CurrentSelectedItem < MenuNumber[id]->TotalItemsInThisMenu)
        MenuNumber[id]->CurrentSelectedItem++;

    if (MenuNumber[id]->CurrentSelectedItem >= MenuNumber[id]->TotalItemsInThisMenu)
    {
        MenuNumber[id]->CurrentSelectedItem = 0;

        while ((!MenuNumber[id]->ItemActive[MenuNumber[id]->CurrentSelectedItem] || !MenuNumber[id]->Item[0][MenuNumber[id]->CurrentSelectedItem][0]) &&
               MenuNumber[id]->CurrentSelectedItem < MenuNumber[id]->TotalItemsInThisMenu)
            MenuNumber[id]->CurrentSelectedItem++;
    }

    if (MenuNumber[id]->CurrentSelectedItem >= MenuNumber[id]->TotalItemsInThisMenu)
        MenuNumber[id]->CurrentSelectedItem = 0;
}

void CMenuSystem::ActivateOneItem(uint8 id, uint8 item, bool active)
{
    MenuNumber[id]->ItemActive[item] = active;

    while ((!MenuNumber[id]->ItemActive[MenuNumber[id]->CurrentSelectedItem] || !MenuNumber[id]->Item[0][MenuNumber[id]->CurrentSelectedItem][0]) &&
           MenuNumber[id]->CurrentSelectedItem < MenuNumber[id]->TotalItemsInThisMenu)
        MenuNumber[id]->CurrentSelectedItem++;

    if (MenuNumber[id]->CurrentSelectedItem >= MenuNumber[id]->TotalItemsInThisMenu)
    {
        MenuNumber[id]->CurrentSelectedItem = 0;

        while ((!MenuNumber[id]->ItemActive[MenuNumber[id]->CurrentSelectedItem] || !MenuNumber[id]->Item[0][MenuNumber[id]->CurrentSelectedItem][0]) &&
               MenuNumber[id]->CurrentSelectedItem < MenuNumber[id]->TotalItemsInThisMenu)
            MenuNumber[id]->CurrentSelectedItem++;
    }

    if (MenuNumber[id]->CurrentSelectedItem >= MenuNumber[id]->TotalItemsInThisMenu)
        MenuNumber[id]->CurrentSelectedItem = 0;
}

void CMenuSystem::HighlightOneItem(uint8 id, uint8 item, bool highlight)
{
    MenuNumber[id]->ItemHighlight[item] = highlight;
    MenuNumber[id]->ItemActive[item] = true;
}

void CMenuSystem::SetColumnHeader(uint8 id, uint8 column, char* Item)
{
    if (Item)
        StrCopy(MenuNumber[id]->ColumnHeader[column], Item);
    else
        MenuNumber[id]->ColumnHeader[column][0] = 0;
}

void CMenuSystem::InsertOneMenuItem(uint8 id, uint8 column, uint8 item, char* Item)
{
    if (Item)
        StrCopy(MenuNumber[id]->Item[column][item], Item);
    else
        MenuNumber[id]->Item[column][item][0] = 0;

    MenuNumber[id]->FirstNumberToInsert[column][item] = -1;
    MenuNumber[id]->SecondNumberToInsert[column][item] = -1;

    uint8 temp_count = 0;
    MenuNumber[id]->TotalItemsInThisMenu = 0;
    for (uint8 c = 0; c < MAX_MENU_ITEMS; c++)
    {
        temp_count++;

        if (MenuNumber[id]->Item[0][c][0])
        {
            MenuNumber[id]->TotalItemsInThisMenu += temp_count;
            temp_count = 0;
        }
    }
}

void CMenuSystem::InsertOneMenuItemWithNumber(uint8 MenuIndex, uint8 ColumnIndex, uint8 RowIndex, char* String, int32 FirstNumber, int32 SecondNumber)
{
    if (String)
        StrCopy(MenuNumber[MenuIndex]->Item[ColumnIndex][RowIndex], String);
    else
        MenuNumber[MenuIndex]->Item[ColumnIndex][RowIndex][0] = 0;

    MenuNumber[MenuIndex]->FirstNumberToInsert[ColumnIndex][RowIndex] = FirstNumber;
    MenuNumber[MenuIndex]->SecondNumberToInsert[ColumnIndex][RowIndex] = SecondNumber;

    uint8 temp_count = 0;
    MenuNumber[MenuIndex]->TotalItemsInThisMenu = 0;
    for (uint8 c = 0; c < MAX_MENU_ITEMS; c++)
    {
        temp_count++;

        if (MenuNumber[MenuIndex]->Item[0][c][0])
        {
            MenuNumber[MenuIndex]->TotalItemsInThisMenu += temp_count;
            temp_count = 0;
        }
    }
}

void CMenuSystem::InsertItems(uint8 id, uint8 column, const char* Header, const char* Item1, const char* Item2, const char* Item3, const char* Item4, const char* Item5,
                              const char* Item6, const char* Item7, const char* Item8, const char* Item9, const char* Item10, const char* Item11, const char* Item12)
{
    uint8 row_loop;

    if (Header)
        StrCopy(MenuNumber[id]->ColumnHeader[column], Header);
    else
        MenuNumber[id]->ColumnHeader[column][0] = 0;

    if (Item1)
        StrCopy(MenuNumber[id]->Item[column][0], Item1);
    else
        MenuNumber[id]->Item[column][0][0] = 0;
    if (Item2)
        StrCopy(MenuNumber[id]->Item[column][1], Item2);
    else
        MenuNumber[id]->Item[column][1][0] = 0;
    if (Item3)
        StrCopy(MenuNumber[id]->Item[column][2], Item3);
    else
        MenuNumber[id]->Item[column][2][0] = 0;
    if (Item4)
        StrCopy(MenuNumber[id]->Item[column][3], Item4);
    else
        MenuNumber[id]->Item[column][3][0] = 0;
    if (Item5)
        StrCopy(MenuNumber[id]->Item[column][4], Item5);
    else
        MenuNumber[id]->Item[column][4][0] = 0;
    if (Item6)
        StrCopy(MenuNumber[id]->Item[column][5], Item6);
    else
        MenuNumber[id]->Item[column][5][0] = 0;
    if (Item7)
        StrCopy(MenuNumber[id]->Item[column][6], Item7);
    else
        MenuNumber[id]->Item[column][6][0] = 0;
    if (Item8)
        StrCopy(MenuNumber[id]->Item[column][7], Item8);
    else
        MenuNumber[id]->Item[column][7][0] = 0;
    if (Item9)
        StrCopy(MenuNumber[id]->Item[column][8], Item9);
    else
        MenuNumber[id]->Item[column][8][0] = 0;
    if (Item10)
        StrCopy(MenuNumber[id]->Item[column][9], Item10);
    else
        MenuNumber[id]->Item[column][9][0] = 0;
    if (Item11)
        StrCopy(MenuNumber[id]->Item[column][10], Item11);
    else
        MenuNumber[id]->Item[column][10][0] = 0;
    if (Item12)
        StrCopy(MenuNumber[id]->Item[column][11], Item12);
    else
        MenuNumber[id]->Item[column][11][0] = 0;

    for (row_loop = 0; row_loop < MAX_MENU_ITEMS; row_loop++)
    {
        MenuNumber[id]->FirstNumberToInsert[column][row_loop] = -1;
        MenuNumber[id]->SecondNumberToInsert[column][row_loop] = -1;
    }

    if (column == 0)
    {
        uint8 temp_count = 0;
        MenuNumber[id]->TotalItemsInThisMenu = 0;
        for (uint8 c = 0; c < MAX_MENU_ITEMS; c++)
        {
            temp_count++;

            if (MenuNumber[id]->Item[0][c][0])
            {
                MenuNumber[id]->TotalItemsInThisMenu += temp_count;
                temp_count = 0;
            }
        }
    }
}

void CMenuSystem::SetColumnWidth(uint8 id, uint8 column, uint16 size)
{
    MenuNumber[id]->ColumnSize[column] = size;
}

void CMenuSystem::SetColumnOrientation(uint8 id, uint8 column, uint8 orientation)
{
    MenuNumber[id]->ItemOrientation[column] = orientation;
}

void CMenuSystem::SetActiveMenuItem(uint8 id, int8 item)
{
    MenuNumber[id]->CurrentSelectedItem = item;
}

void CMenuSystem::FillGridWithCarColours(uint8 id)
{
    CRGBA TempCarCols[NUM_GRID_CAR_COLOURS];

    for (uint8 ca = 0; ca < NUM_GRID_CAR_COLOURS; ca++)
        TempCarCols[ca] = CRGBA(0, 0, 0, 255);

    uint8 colour_count = 0;
    uint8 num = 0;

    while (num < NUM_GRID_CAR_COLOURS)
    {
        rw::RGBA col = CVehicleModelInfo::GetVehicleColour(colour_count);
        uint8 temp_col_num = colour_count;
        CRGBA temp_col(col.red, col.green, col.blue, 255);

        bool found = false;

        for (uint8 cc = 0; cc <= num; cc++)
        {
            if (num > 0)
            {
                if (temp_col.red > TempCarCols[cc].red - CAR_COLOUR_MATCH_RANGE && temp_col.green > TempCarCols[cc].green - CAR_COLOUR_MATCH_RANGE &&
                    temp_col.blue > TempCarCols[cc].blue - CAR_COLOUR_MATCH_RANGE && temp_col.red < TempCarCols[cc].red + CAR_COLOUR_MATCH_RANGE &&
                    temp_col.green < TempCarCols[cc].green + CAR_COLOUR_MATCH_RANGE && temp_col.blue < TempCarCols[cc].blue + CAR_COLOUR_MATCH_RANGE)
                    found = true;
            }
        }

        if (!found)
        {
            TempCarCols[num] = temp_col;
            MenuNumber[id]->CarColsNum[num] = temp_col_num;
            num++;
            colour_count = 0;
        }
        else
        {
            colour_count++;

            if (colour_count >= 128)
            {
                TempCarCols[num] = temp_col;
                MenuNumber[id]->CarColsNum[num] = temp_col_num;
                num++;
                colour_count = 0;
            }
        }
    }
}

uint8 CMenuSystem::GetCarColourFromGrid(uint8 id, uint8 col_id)
{
    return MenuNumber[id]->CarColsNum[col_id];
}
