#pragma once

#include "../Core/Endianness.h"
#include "../Core/dma.h"

class CSelectableMenu
{
public:
    uint8 CarColsNum[64];
    uint8 type;
    char Item[4][12][10];
    Int32 FirstNumberToInsert[4][12];
    Int32 SecondNumberToInsert[4][12];
    char ColumnHeader[4][10];
    char MainHeader[10];
    bool8 ItemActive[12];
    bool8 ItemHighlight[12];
    uint8 ItemOrientation[4];
    int8 HeaderOrientation[4];
    uint8 TotalItemsInThisMenu;
    uint8 TotalColumnsInThisMenu;
    bool8 InputEnabled;
    bool8 UseDPad;
    float ColumnSize[4];
    float x_pos;
    float y_pos;
    bool border;
    int8 CurrentSelectedItem;
    int8 CurrentOptionInUse;
};

// CSelectableMenu::type's values (CMenuSystem::CreateNewMenu's type): the DWARF's anonymous enum (menusystem.h:28)
enum
{
    MENU_TYPE_STANDARD,
    MENU_TYPE_GRID,
    MAX_MENU_TYPES,
};

class CMenuSystem
{
public:
    static bool8 MenuInUse[2];
    static int8 CurrentMenuInUse;
private:
    static uint8 num_menus_in_use;
public:
    static uint8 CreateNewMenu(uint8 type, char *Header, float x, float y, float column_size, uint8 num_columns,
                               bool8 input, bool8 border, uint8 orientation);
    static void SwitchOffMenu(uint8 id);
    static void Process(int8 menu_num);
    static int8 CheckForAccept(uint8 id);
    static int8 CheckForSelected(uint8 id);
    static void SetActiveMenuItem(uint8 id, int8 item);
    static void ActivateItems(uint8 id, bool8 active1, bool8 active2, bool8 active3, bool8 active4, bool8 active5,
                              bool8 active6, bool8 active7, bool8 active8, bool8 active9, bool8 active10,
                              bool8 active11, bool8 active12);
    static void ActivateOneItem(uint8 id, uint8 item, bool8 active);
    static void HighlightOneItem(uint8 id, uint8 item, bool8 highlight);
    static void SetColumnHeader(uint8 id, uint8 column, char *Item);
    static void SetDPadInput(uint8 id, bool8 input);
    static void GetMenuPosition(uint8 id, float *x, float *y);
    static void InsertOneMenuItem(uint8 id, uint8 column, uint8 item, char *Item);
    static void InsertOneMenuItemWithNumber(UInt8 MenuIndex, UInt8 ColumnIndex, UInt8 RowIndex, char *String,
                                            Int32 FirstNumber, Int32 SecondNumber);
    static void InsertMenu(uint8 id, uint8 column, char *Header, char *Item1, char *Item2, char *Item3, char *Item4,
                           char *Item5, char *Item6, char *Item7, char *Item8, char *Item9, char *Item10, char *Item11,
                           char *Item12);
    static void SetColumnWidth(uint8 id, uint8 column, uint16 size);
    static void SetColumnOrientation(uint8 id, uint8 column, uint8 orientation);
    static void SetHeaderOrientation(uint8 id, uint8 column, uint8 orientation);
    static uint8 NumMenusInUse() { return num_menus_in_use; }
    static uint8 GetCarColourFromGrid(uint8 id, uint8 col_id);
    static uint8 FindCarColourFromGrid(uint8 id, uint8 col_id);
    static bool IsCarColourInGrid(uint8 id, uint8 col_id);
    static void Initialise();
private:
    static void Display(uint8 id, bool8 selected);
    static void DisplayStandardMenu(uint8 id, bool8 selected);
    static void DisplayGridMenu(uint8 id, bool8 selected);
    static void Input(uint8 id);
    static void InputStandardMenu(uint8 id);
    static void InputGridMenu(uint8 id);
    static void FillGridWithCarColours(uint8 id);
};
