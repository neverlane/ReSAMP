#pragma once

#include "../Core/_types.h"

// the menus that can be open at once (MenuInUse's size), a menu's columns and items, the length of an item's and a
// header's GXT key, a car colour grid's columns and colours, and the "none" that CheckForAccept and CheckForSelected
// return for a menu that isn't open (CurrentOptionInUse until an item is accepted; Process takes it for all menus)
#define MAX_NUM_MENUS 2
#define MAX_MENU_COLUMNS 4
#define MAX_MENU_ITEMS 12
#define MENU_ITEM_TEXT_LENGTH 10
#define MAX_GRID_COLUMNS 8
#define NUM_GRID_CAR_COLOURS 64
#define MENU_NONE (-99)

// the menus' drawing, on the 640 x 448 screen: a menu that isn't selected is faded by MENU_UNSELECTED_FADE; the border
// is MENU_BORDER_EXTRA_WIDTH wider than the columns and MENU_BORDER_EXTRA_HEIGHT (or
// MENU_BORDER_EXTRA_HEIGHT_HEADERS with column headers) taller than the rows, MENU_ROW_HEIGHT each, which start
// MENU_FIRST_ROW_Y (or MENU_FIRST_ROW_Y_HEADERS) down, below the headers at MENU_HEADER_Y; the text is
// MENU_TEXT_X_OFFSET in, at MENU_TEXT_SCALE, shrunk by MENU_TEXT_SCALE_STEP until it fits its column
#define MENU_UNSELECTED_FADE 120
#define MENU_BORDER_EXTRA_WIDTH 20.0f
#define MENU_BORDER_EXTRA_HEIGHT 50
#define MENU_BORDER_EXTRA_HEIGHT_HEADERS 70
#define MENU_ROW_HEIGHT 16.0f
#define MENU_FIRST_ROW_Y 20.0f
#define MENU_FIRST_ROW_Y_HEADERS 40.0f
#define MENU_HEADER_Y 20.0f
#define MENU_TEXT_X_OFFSET 10.0f
#define MENU_TEXT_SCALE 0.52f
#define MENU_TEXT_SCALE_STEP 0.05f

// a car colour grid: each colour's swatch is inset GRID_SWATCH_INSET in its cell, and FillGridWithCarColours skips a
// colour within CAR_COLOUR_MATCH_RANGE (each of red, green and blue) of one already in the grid
#define GRID_SWATCH_INSET 3.0f
#define CAR_COLOUR_MATCH_RANGE 15

class CSelectableMenu
{
public:
    uint8 CarColsNum[NUM_GRID_CAR_COLOURS];
    uint8 type;
    char Item[MAX_MENU_COLUMNS][MAX_MENU_ITEMS][MENU_ITEM_TEXT_LENGTH];
    int32 FirstNumberToInsert[MAX_MENU_COLUMNS][MAX_MENU_ITEMS];
    int32 SecondNumberToInsert[MAX_MENU_COLUMNS][MAX_MENU_ITEMS];
    char ColumnHeader[MAX_MENU_COLUMNS][MENU_ITEM_TEXT_LENGTH];
    char MainHeader[MENU_ITEM_TEXT_LENGTH];
    bool ItemActive[MAX_MENU_ITEMS];
    bool ItemHighlight[MAX_MENU_ITEMS];
    uint8 ItemOrientation[MAX_MENU_COLUMNS];
    int8 HeaderOrientation[MAX_MENU_COLUMNS];
    uint8 TotalItemsInThisMenu;
    uint8 TotalColumnsInThisMenu;
    bool InputEnabled;
    bool UseDPad;
    float ColumnSize[MAX_MENU_COLUMNS];
    float x_pos;
    float y_pos;
    bool border;
    int8 CurrentSelectedItem;
    int8 CurrentOptionInUse;
};

// CSelectableMenu::type's values (CMenuSystem::CreateNewMenu's type)
enum
{
    MENU_TYPE_STANDARD,
    MENU_TYPE_GRID,
    MAX_MENU_TYPES,
};

class CMenuSystem
{
public:
    static bool MenuInUse[MAX_NUM_MENUS];
    static int8 CurrentMenuInUse;

private:
    static uint8 num_menus_in_use;

public:
    static uint8 CreateNewMenu(uint8 type, const char* Header, float x, float y, float column_size, uint8 num_columns, bool input, bool border, uint8 orientation);
    static void SwitchOffMenu(uint8 id);
    static void Process(int8 menu_num);
    static int8 CheckForAccept(uint8 id);
    static int8 CheckForSelected(uint8 id);
    static void SetActiveMenuItem(uint8 id, int8 item);
    static void ActivateItems(uint8 id, bool active1, bool active2, bool active3, bool active4, bool active5, bool active6, bool active7, bool active8, bool active9, bool active10,
                              bool active11, bool active12);
    static void ActivateOneItem(uint8 id, uint8 item, bool active);
    static void HighlightOneItem(uint8 id, uint8 item, bool highlight);
    static void SetColumnHeader(uint8 id, uint8 column, char* Item);
    static void InsertOneMenuItem(uint8 id, uint8 column, uint8 item, char* Item);
    static void InsertOneMenuItemWithNumber(uint8 MenuIndex, uint8 ColumnIndex, uint8 RowIndex, char* String, int32 FirstNumber, int32 SecondNumber);
    static void InsertItems(uint8 id, uint8 column, const char* Header, const char* Item1, const char* Item2, const char* Item3, const char* Item4, const char* Item5,
                            const char* Item6, const char* Item7, const char* Item8, const char* Item9, const char* Item10, const char* Item11, const char* Item12);
    static void SetColumnWidth(uint8 id, uint8 column, uint16 size);
    static void SetColumnOrientation(uint8 id, uint8 column, uint8 orientation);
    static uint8 NumMenusInUse()
    {
        return num_menus_in_use;
    }
    static uint8 GetCarColourFromGrid(uint8 id, uint8 col_id);
    static void Initialise();

private:
    static void Display(uint8 id, bool selected);
    static void DisplayStandardMenu(uint8 id, bool selected);
    static void DisplayGridMenu(uint8 id, bool selected);
    static void Input(uint8 id);
    static void InputStandardMenu(uint8 id);
    static void InputGridMenu(uint8 id);
    static void FillGridWithCarColours(uint8 id);
};
