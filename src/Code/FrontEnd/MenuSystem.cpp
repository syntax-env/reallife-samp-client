#include "menusystem.h"
#include "Frontend.h"
#include "HID.h"
#include "hud_colour.h"
#include "../Audio/AudioEngine.h"
#include "../Audio/PC/GameAudioEvents.h"
#include "../Core/Pad.h"
#include "../Core/Timer.h"
#include "../Maths/Rect.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Renderer/font.h"
#include "../Renderer/sprite2d.h"
#include "../skeleton/skeleton.h"
#include "../Text/messages.h"
#include "../Text/text.h"
#include "../../OSWrapper/OS_BASE/OS/OSTime.h"

#include <string.h>

// The scripts' menus: up to two at once (MenuNumber), each a standard menu of up to 4 columns of 12 text items or an
// 8 x 8 grid of car colours. -99 means no option accepted (CurrentOptionInUse, CheckForAccept) and, for Process,
// every menu in use
bool8 CMenuSystem::MenuInUse[2];
int8 CMenuSystem::CurrentMenuInUse;
uint8 CMenuSystem::num_menus_in_use;

CSelectableMenu *MenuNumber[2];

static float m_fLastAnalogTime;

void CMenuSystem::Initialise()
{
    for (uint32 i = 0; i < 2; i++)
    {
        if (MenuInUse[i])
            SwitchOffMenu(i);
    }

    CurrentMenuInUse = 0;
}

uint8 CMenuSystem::CreateNewMenu(uint8 type, char *Header, float x, float y, float column_size, uint8 num_columns,
                                 bool8 input, bool8 border, uint8 orientation)
{
    uint8 this_menu_id = NumMenusInUse();
    uint8 count;

    MenuNumber[this_menu_id] = new CSelectableMenu;

    MenuInUse[this_menu_id] = true;
    MenuNumber[this_menu_id]->type = type;

    switch (type)
    {
    case MENU_TYPE_STANDARD:
        MenuNumber[this_menu_id]->TotalItemsInThisMenu = 0;
        MenuNumber[this_menu_id]->TotalColumnsInThisMenu = num_columns > 4 ? 4 : num_columns;
        MenuNumber[this_menu_id]->CurrentSelectedItem = 0;
        MenuNumber[this_menu_id]->InputEnabled = input;
        MenuNumber[this_menu_id]->UseDPad = true;
        MenuNumber[this_menu_id]->x_pos = x;
        MenuNumber[this_menu_id]->y_pos = y;
        MenuNumber[this_menu_id]->border = border;

        if (Header)
            strcpy(MenuNumber[this_menu_id]->MainHeader, Header);
        else
            MenuNumber[this_menu_id]->MainHeader[0] = 0;

        MenuNumber[this_menu_id]->CurrentOptionInUse = -99;

        ActivateItems(this_menu_id, true, true, true, true, true, true, true, true, true, true, true, true);

        for (count = 0; count < 4; count++)
        {
            MenuNumber[this_menu_id]->ColumnSize[count] = column_size;
            MenuNumber[this_menu_id]->ItemOrientation[count] = orientation;
            MenuNumber[this_menu_id]->HeaderOrientation[count] = -1;
            MenuNumber[this_menu_id]->ColumnHeader[count][0] = 0;

            for (uint8 c = 0; c < 12; c++)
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
        MenuNumber[this_menu_id]->TotalColumnsInThisMenu = num_columns > 8 ? 8 : num_columns;
        MenuNumber[this_menu_id]->x_pos = x;
        MenuNumber[this_menu_id]->y_pos = y;
        MenuNumber[this_menu_id]->CurrentOptionInUse = -99;
        MenuNumber[this_menu_id]->CurrentSelectedItem = 0;
        MenuNumber[this_menu_id]->TotalItemsInThisMenu =
            MenuNumber[this_menu_id]->TotalColumnsInThisMenu * MenuNumber[this_menu_id]->TotalColumnsInThisMenu;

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

        // the first menu still in use becomes the current one (original bug: reads MenuInUse[2] before the bound test)
        CurrentMenuInUse = 0;
        while (!MenuInUse[CurrentMenuInUse] && CurrentMenuInUse < 2)
            CurrentMenuInUse++;

        if (CurrentMenuInUse == 2)
            CurrentMenuInUse = 0;
    }
}

void CMenuSystem::Process(int8 menu_num)
{
    // -99: every menu in use, the current one last (on top) and the only one taking input
    if (menu_num == -99)
    {
        for (uint8 count = 0; count < 2; count++)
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
    if (!MenuInUse[id])
        return -99;

    return MenuNumber[id]->CurrentOptionInUse;
}

int8 CMenuSystem::CheckForSelected(uint8 id)
{
    if (!MenuInUse[id])
        return -99;

    return MenuNumber[id]->CurrentSelectedItem;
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

void CMenuSystem::InputStandardMenu(uint8 id)
{
    if (CurrentMenuInUse < 0)
        CurrentMenuInUse = 1;
    while (!MenuInUse[CurrentMenuInUse] && CurrentMenuInUse > 0)
        CurrentMenuInUse--;

    if (CurrentMenuInUse > 1)
        CurrentMenuInUse = 0;
    while (!MenuInUse[CurrentMenuInUse] && CurrentMenuInUse < 2)
        CurrentMenuInUse++;

    if (CPad::GetPad(0)->ButtonTriangleJustDown())
    {
        if (!CTimer::m_UserPause && !CTimer::m_CodePause)
            AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_BACK, 0.0f, 1.0f);
    }

    if (CPad::GetPad(0)->ButtonCrossJustDown() ||
        ((CTimer::m_UserPause || CTimer::m_CodePause) && LIB_KeyboardPressed(KK_ENTER)))
    {
        if (!CTimer::m_UserPause && !CTimer::m_CodePause)
            AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_SELECT, 0.0f, 1.0f);

        if (MenuNumber[id]->ItemActive[MenuNumber[id]->CurrentSelectedItem])
            MenuNumber[id]->CurrentOptionInUse = MenuNumber[id]->CurrentSelectedItem;
    }

    // an accepted option lasts only while it stays selected
    if (MenuNumber[id]->CurrentOptionInUse != MenuNumber[id]->CurrentSelectedItem)
        MenuNumber[id]->CurrentOptionInUse = -99;

    if (MenuNumber[id]->TotalItemsInThisMenu < 2)
        return;

    // up and down (at most every 0.15 seconds) move to the previous or next active, non-empty item, wrapping round
    // (original bug, here and in the loops below: each test reads the item before checking the index is in range)
    if (OS_TimeAccurate() - m_fLastAnalogTime > 0.15f)
    {
        if (CHID::IsPressedNegative(HID_MAPPING_PED_MOVE_Y) ||
            (MenuNumber[id]->UseDPad && CHID::IsPressed(HID_MAPPING_MENU_UP, NULL) == true))
        {
            m_fLastAnalogTime = OS_TimeAccurate();

            AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_HIGHLIGHT, 0.0f, 1.0f);
            do
            {
                MenuNumber[id]->CurrentSelectedItem--;
            } while ((!MenuNumber[id]->ItemActive[MenuNumber[id]->CurrentSelectedItem] ||
                      !MenuNumber[id]->Item[0][MenuNumber[id]->CurrentSelectedItem][0]) &&
                     MenuNumber[id]->CurrentSelectedItem >= 0);
        }

        if (CHID::IsPressedPositive(HID_MAPPING_PED_MOVE_Y) ||
            (MenuNumber[id]->UseDPad && CHID::IsPressed(HID_MAPPING_MENU_DOWN, NULL) == true))
        {
            m_fLastAnalogTime = OS_TimeAccurate();

            AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_HIGHLIGHT, 0.0f, 1.0f);
            do
            {
                MenuNumber[id]->CurrentSelectedItem++;
            } while ((!MenuNumber[id]->ItemActive[MenuNumber[id]->CurrentSelectedItem] ||
                      !MenuNumber[id]->Item[0][MenuNumber[id]->CurrentSelectedItem][0]) &&
                     MenuNumber[id]->CurrentSelectedItem < MenuNumber[id]->TotalItemsInThisMenu);
        }
    }

    if (MenuNumber[id]->CurrentSelectedItem < 0)
    {
        MenuNumber[id]->CurrentSelectedItem = MenuNumber[id]->TotalItemsInThisMenu - 1;
        while ((!MenuNumber[id]->ItemActive[MenuNumber[id]->CurrentSelectedItem] ||
                !MenuNumber[id]->Item[0][MenuNumber[id]->CurrentSelectedItem][0]) &&
               MenuNumber[id]->CurrentSelectedItem >= 0)
            MenuNumber[id]->CurrentSelectedItem--;
    }

    if (MenuNumber[id]->CurrentSelectedItem >= MenuNumber[id]->TotalItemsInThisMenu)
    {
        MenuNumber[id]->CurrentSelectedItem = 0;
        while ((!MenuNumber[id]->ItemActive[MenuNumber[id]->CurrentSelectedItem] ||
                !MenuNumber[id]->Item[0][MenuNumber[id]->CurrentSelectedItem][0]) &&
               MenuNumber[id]->CurrentSelectedItem < MenuNumber[id]->TotalItemsInThisMenu)
            MenuNumber[id]->CurrentSelectedItem++;
    }
}

void CMenuSystem::InputGridMenu(uint8 id)
{
    if (CPad::GetPad(0)->ButtonCrossJustDown() ||
        ((CTimer::m_UserPause || CTimer::m_CodePause) && LIB_KeyboardPressed(KK_ENTER)))
    {
        if (MenuNumber[id]->ItemActive[MenuNumber[id]->CurrentSelectedItem])
            MenuNumber[id]->CurrentOptionInUse = MenuNumber[id]->CurrentSelectedItem;
    }

    if (MenuNumber[id]->CurrentOptionInUse != MenuNumber[id]->CurrentSelectedItem)
        MenuNumber[id]->CurrentOptionInUse = -99;

    // the grid's items are row by row: up and down move a row, left and right one item (no wrapping)
    if (OS_TimeAccurate() - m_fLastAnalogTime > 0.15f)
    {
        if (CHID::IsPressedNegative(HID_MAPPING_PED_MOVE_Y) ||
            (MenuNumber[id]->UseDPad && CHID::IsPressed(HID_MAPPING_MENU_UP, NULL) == true))
        {
            m_fLastAnalogTime = OS_TimeAccurate();

            if (MenuNumber[id]->CurrentSelectedItem >= MenuNumber[id]->TotalColumnsInThisMenu)
                MenuNumber[id]->CurrentSelectedItem -= MenuNumber[id]->TotalColumnsInThisMenu;
        }

        if (CHID::IsPressedPositive(HID_MAPPING_PED_MOVE_Y) ||
            (MenuNumber[id]->UseDPad && CHID::IsPressed(HID_MAPPING_MENU_DOWN, NULL) == true))
        {
            m_fLastAnalogTime = OS_TimeAccurate();

            if (MenuNumber[id]->CurrentSelectedItem <
                MenuNumber[id]->TotalItemsInThisMenu - MenuNumber[id]->TotalColumnsInThisMenu)
                MenuNumber[id]->CurrentSelectedItem += MenuNumber[id]->TotalColumnsInThisMenu;
        }

        if (CHID::IsPressedNegative(HID_MAPPING_PED_MOVE_X) ||
            (MenuNumber[id]->UseDPad && CHID::IsPressed(HID_MAPPING_MENU_LEFT, NULL) == true))
        {
            m_fLastAnalogTime = OS_TimeAccurate();

            if (MenuNumber[id]->CurrentSelectedItem > 0)
                MenuNumber[id]->CurrentSelectedItem--;
        }

        if (CHID::IsPressedPositive(HID_MAPPING_PED_MOVE_X) ||
            (MenuNumber[id]->UseDPad && CHID::IsPressed(HID_MAPPING_MENU_RIGHT, NULL) == true))
        {
            m_fLastAnalogTime = OS_TimeAccurate();

            if (MenuNumber[id]->CurrentSelectedItem < MenuNumber[id]->TotalItemsInThisMenu - 1)
                MenuNumber[id]->CurrentSelectedItem++;
        }
    }
}

void CMenuSystem::Display(uint8 id, bool8 selected)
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

void CMenuSystem::DisplayStandardMenu(uint8 id, bool8 selected)
{
    uint8 colour_fade = 0;
    uint16 y = SCALE_HUD_Y(20.0f);

    // a menu other than the current one is drawn darker
    if (!selected)
        colour_fade = 120;

    if (MenuNumber[id]->border)
    {
        // the window is taller, and the items start lower, when a column has a header
        uint8 adjust_value;
        uint16 total_col_size = 0;

        adjust_value = 50;

        for (uint8 Column = 0; Column < MenuNumber[id]->TotalColumnsInThisMenu; Column++)
        {
            total_col_size += MenuNumber[id]->ColumnSize[Column];

            if (MenuNumber[id]->ColumnHeader[Column][0])
            {
                adjust_value = 70;
                y = SCALE_HUD_Y(40.0f);
            }
        }

        FrontEndMenuManager.DrawWindow(CRect(MenuNumber[id]->x_pos, MenuNumber[id]->y_pos,
                                             MenuNumber[id]->x_pos + SCALE_HUD_X(20.0f) + total_col_size,
                                             MenuNumber[id]->y_pos +
                                                 HUD_MULT_Y * 16.0f * MenuNumber[id]->TotalItemsInThisMenu +
                                                 HUD_MULT_Y * adjust_value),
                                       MenuNumber[id]->MainHeader, colour_fade, CRGBA(0, 0, 0, 190), SWIRLS_NONE, true);
    }

    CFont::SetFontStyle(FO_FONT_STYLE_STANDARD);
    CFont::SetScale(HUD_MULT_Y);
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
                CFont::PrintString(MenuNumber[id]->x_pos + SCALE_HUD_X(10.0f) + total_column_width +
                                       MenuNumber[id]->ColumnSize[Column],
                                   MenuNumber[id]->y_pos + SCALE_HUD_Y(20.0f),
                                   TheText.Get(MenuNumber[id]->ColumnHeader[Column]));
                break;
            case FO_CENTRE:
                CFont::PrintString(MenuNumber[id]->x_pos + SCALE_HUD_X(10.0f) + total_column_width +
                                       MenuNumber[id]->ColumnSize[Column] * 0.5f,
                                   MenuNumber[id]->y_pos + SCALE_HUD_Y(20.0f),
                                   TheText.Get(MenuNumber[id]->ColumnHeader[Column]));
                break;
            default:
                CFont::PrintString(MenuNumber[id]->x_pos + SCALE_HUD_X(10.0f) + total_column_width,
                                   MenuNumber[id]->y_pos + SCALE_HUD_Y(20.0f),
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
                // with input: the selected item light blue, highlighted ones green, active ones dark blue, inactive
                // ones grey; without: highlighted green, active light blue, inactive dark blue
                if (MenuNumber[id]->InputEnabled)
                {
                    if (count == MenuNumber[id]->CurrentSelectedItem && MenuNumber[id]->ItemActive[count])
                        CFont::SetColor(CRGBA(HudColour.value[HUD_COLOUR_LIGHTBLUE].red - colour_fade,
                                              HudColour.value[HUD_COLOUR_LIGHTBLUE].green - colour_fade,
                                              HudColour.value[HUD_COLOUR_LIGHTBLUE].blue - colour_fade, 255));
                    else if (MenuNumber[id]->ItemHighlight[count])
                        CFont::SetColor(CRGBA(HudColour.value[HUD_COLOUR_GREEN].red - colour_fade,
                                              HudColour.value[HUD_COLOUR_GREEN].green - colour_fade,
                                              HudColour.value[HUD_COLOUR_GREEN].blue - colour_fade, 255));
                    else if (MenuNumber[id]->ItemActive[count])
                        CFont::SetColor(CRGBA(HudColour.value[HUD_COLOUR_DARKBLUE_FRONTEND].red - colour_fade,
                                              HudColour.value[HUD_COLOUR_DARKBLUE_FRONTEND].green - colour_fade,
                                              HudColour.value[HUD_COLOUR_DARKBLUE_FRONTEND].blue - colour_fade, 255));
                    else
                        CFont::SetColor(CRGBA(HudColour.value[HUD_COLOUR_GREY].red - colour_fade,
                                              HudColour.value[HUD_COLOUR_GREY].green - colour_fade,
                                              HudColour.value[HUD_COLOUR_GREY].blue - colour_fade, 255));
                }
                else
                {
                    if (MenuNumber[id]->ItemHighlight[count])
                        CFont::SetColor(CRGBA(HudColour.value[HUD_COLOUR_GREEN].red - colour_fade,
                                              HudColour.value[HUD_COLOUR_GREEN].green - colour_fade,
                                              HudColour.value[HUD_COLOUR_GREEN].blue - colour_fade, 255));
                    else if (MenuNumber[id]->ItemActive[count])
                        CFont::SetColor(CRGBA(HudColour.value[HUD_COLOUR_LIGHTBLUE].red - colour_fade,
                                              HudColour.value[HUD_COLOUR_LIGHTBLUE].green - colour_fade,
                                              HudColour.value[HUD_COLOUR_LIGHTBLUE].blue - colour_fade, 255));
                    else
                        CFont::SetColor(CRGBA(HudColour.value[HUD_COLOUR_DARKBLUE_FRONTEND].red - colour_fade,
                                              HudColour.value[HUD_COLOUR_DARKBLUE_FRONTEND].green - colour_fade,
                                              HudColour.value[HUD_COLOUR_DARKBLUE_FRONTEND].blue - colour_fade, 255));
                }

                if (MenuNumber[id]->Item[Column][count][0])
                {
                    GxtChar TempString[400];
                    CMessages::InsertNumberInString(TheText.Get(MenuNumber[id]->Item[Column][count]),
                                                    MenuNumber[id]->FirstNumberToInsert[Column][count],
                                                    MenuNumber[id]->SecondNumberToInsert[Column][count], -1, -1, -1, -1,
                                                    TempString);

                    CFont::SetOrientation(MenuNumber[id]->ItemOrientation[Column]);

                    // shrunk until it fits its column
                    float adptsize = 1.0f;
                    CFont::SetScale(HUD_MULT_Y);

                    float width = CFont::GetStringWidth(TempString, true, false);
                    while (width > MenuNumber[id]->ColumnSize[Column])
                    {
                        adptsize -= 0.01f;
                        CFont::SetScale(adptsize * HUD_MULT_Y);
                        width = CFont::GetStringWidth(TempString, true, false);
                    }

                    uint16 total_column_width = 0;

                    for (uint8 c = 0; c < Column; c++)
                        total_column_width += MenuNumber[id]->ColumnSize[c];

                    switch (MenuNumber[id]->ItemOrientation[Column])
                    {
                    case FO_RIGHT:
                        CFont::PrintString(MenuNumber[id]->x_pos + SCALE_HUD_X(10.0f) + total_column_width +
                                               MenuNumber[id]->ColumnSize[Column],
                                           MenuNumber[id]->y_pos + y, TempString);
                        break;
                    case FO_CENTRE:
                        CFont::PrintString(MenuNumber[id]->x_pos + SCALE_HUD_X(10.0f) + total_column_width +
                                               MenuNumber[id]->ColumnSize[Column] * 0.5f,
                                           MenuNumber[id]->y_pos + y, TempString);
                        break;
                    default:
                        CFont::PrintString(MenuNumber[id]->x_pos + SCALE_HUD_X(10.0f) + total_column_width,
                                           MenuNumber[id]->y_pos + y, TempString);
                        break;
                    }
                }
            }
        }

        y += SCALE_HUD_Y(16.0f);
    }
}

void CMenuSystem::DisplayGridMenu(uint8 id, bool8 selected)
{
    uint8 colour_fade = 0;
    uint16 y;

    if (!selected)
        colour_fade = 120;

    if (MenuNumber[id]->border)
    {
        uint8 adjust_value = 50;  // DWARF: const 50, unused

        FrontEndMenuManager.DrawWindow(
            CRect(MenuNumber[id]->x_pos, MenuNumber[id]->y_pos,
                  MenuNumber[id]->x_pos + MenuNumber[id]->ColumnSize[0] * MenuNumber[id]->TotalColumnsInThisMenu,
                  MenuNumber[id]->y_pos + MenuNumber[id]->ColumnSize[0] * MenuNumber[id]->TotalColumnsInThisMenu),
            NULL, colour_fade, CRGBA(0, 0, 0, 190), SWIRLS_NONE, true);
    }

    uint8 colour_count = 0;
    for (uint8 Row = 0; Row < MenuNumber[id]->TotalColumnsInThisMenu; Row++)
    {
        for (uint8 Column = 0; Column < MenuNumber[id]->TotalColumnsInThisMenu; Column++)
        {
            RwRGBA col = CVehicleModelInfo::ms_vehicleColourTable[MenuNumber[id]->CarColsNum[colour_count]];

            // the selected colour gets a white frame
            if (colour_count == MenuNumber[id]->CurrentSelectedItem)
            {
                CSprite2d::DrawRect(
                    CRect(MenuNumber[id]->x_pos + MenuNumber[id]->ColumnSize[0] * Column,
                          MenuNumber[id]->y_pos + MenuNumber[id]->ColumnSize[0] * Row,
                          MenuNumber[id]->x_pos + MenuNumber[id]->ColumnSize[0] +
                              MenuNumber[id]->ColumnSize[0] * Column,
                          MenuNumber[id]->y_pos + MenuNumber[id]->ColumnSize[0] + MenuNumber[id]->ColumnSize[0] * Row),
                    CRGBA(225, 225, 225, 255));
            }

            CSprite2d::DrawRect(
                CRect(MenuNumber[id]->x_pos + SCALE_HUD_X(3.0f) + MenuNumber[id]->ColumnSize[0] * Column,
                      MenuNumber[id]->y_pos + SCALE_HUD_Y(3.0f) + MenuNumber[id]->ColumnSize[0] * Row,
                      MenuNumber[id]->x_pos + MenuNumber[id]->ColumnSize[0] - SCALE_HUD_X(3.0f) +
                          MenuNumber[id]->ColumnSize[0] * Column,
                      MenuNumber[id]->y_pos + MenuNumber[id]->ColumnSize[0] - SCALE_HUD_Y(3.0f) +
                          MenuNumber[id]->ColumnSize[0] * Row),
                CRGBA(col.red, col.green, col.blue, 255));

            colour_count++;
        }
    }
}

void CMenuSystem::ActivateItems(uint8 id, bool8 active1, bool8 active2, bool8 active3, bool8 active4, bool8 active5,
                                bool8 active6, bool8 active7, bool8 active8, bool8 active9, bool8 active10,
                                bool8 active11, bool8 active12)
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

    // keeps the selection on an active, non-empty item: the next one, else the first, else item 0
    while ((!MenuNumber[id]->ItemActive[MenuNumber[id]->CurrentSelectedItem] ||
            !MenuNumber[id]->Item[0][MenuNumber[id]->CurrentSelectedItem][0]) &&
           MenuNumber[id]->CurrentSelectedItem < MenuNumber[id]->TotalItemsInThisMenu)
        MenuNumber[id]->CurrentSelectedItem++;

    if (MenuNumber[id]->CurrentSelectedItem >= MenuNumber[id]->TotalItemsInThisMenu)
    {
        MenuNumber[id]->CurrentSelectedItem = 0;

        while ((!MenuNumber[id]->ItemActive[MenuNumber[id]->CurrentSelectedItem] ||
                !MenuNumber[id]->Item[0][MenuNumber[id]->CurrentSelectedItem][0]) &&
               MenuNumber[id]->CurrentSelectedItem < MenuNumber[id]->TotalItemsInThisMenu)
            MenuNumber[id]->CurrentSelectedItem++;
    }

    if (MenuNumber[id]->CurrentSelectedItem >= MenuNumber[id]->TotalItemsInThisMenu)
        MenuNumber[id]->CurrentSelectedItem = 0;
}

void CMenuSystem::ActivateOneItem(uint8 id, uint8 item, bool8 active)
{
    MenuNumber[id]->ItemActive[item] = active;

    while ((!MenuNumber[id]->ItemActive[MenuNumber[id]->CurrentSelectedItem] ||
            !MenuNumber[id]->Item[0][MenuNumber[id]->CurrentSelectedItem][0]) &&
           MenuNumber[id]->CurrentSelectedItem < MenuNumber[id]->TotalItemsInThisMenu)
        MenuNumber[id]->CurrentSelectedItem++;

    if (MenuNumber[id]->CurrentSelectedItem >= MenuNumber[id]->TotalItemsInThisMenu)
    {
        MenuNumber[id]->CurrentSelectedItem = 0;

        while ((!MenuNumber[id]->ItemActive[MenuNumber[id]->CurrentSelectedItem] ||
                !MenuNumber[id]->Item[0][MenuNumber[id]->CurrentSelectedItem][0]) &&
               MenuNumber[id]->CurrentSelectedItem < MenuNumber[id]->TotalItemsInThisMenu)
            MenuNumber[id]->CurrentSelectedItem++;
    }

    if (MenuNumber[id]->CurrentSelectedItem >= MenuNumber[id]->TotalItemsInThisMenu)
        MenuNumber[id]->CurrentSelectedItem = 0;
}

// a highlighted item is also made active
void CMenuSystem::HighlightOneItem(uint8 id, uint8 item, bool8 highlight)
{
    MenuNumber[id]->ItemHighlight[item] = highlight;
    MenuNumber[id]->ItemActive[item] = true;
}

void CMenuSystem::SetColumnHeader(uint8 id, uint8 column, char *Item)
{
    if (Item)
        strcpy(MenuNumber[id]->ColumnHeader[column], Item);
    else
        MenuNumber[id]->ColumnHeader[column][0] = 0;
}

void CMenuSystem::SetDPadInput(uint8 id, bool8 input)
{
    MenuNumber[id]->UseDPad = input;
}

void CMenuSystem::GetMenuPosition(uint8 id, float *x, float *y)
{
    *x = MenuNumber[id]->x_pos;
    *y = MenuNumber[id]->y_pos;
}

void CMenuSystem::InsertOneMenuItem(uint8 id, uint8 column, uint8 item, char *Item)
{
    if (Item)
        strcpy(MenuNumber[id]->Item[column][item], Item);
    else
        MenuNumber[id]->Item[column][item][0] = 0;

    MenuNumber[id]->FirstNumberToInsert[column][item] = -1;
    MenuNumber[id]->SecondNumberToInsert[column][item] = -1;

    // the menu's length: up to the last non-empty item of the first column, gaps included
    uint8 temp_count = 0;
    MenuNumber[id]->TotalItemsInThisMenu = 0;
    for (uint8 c = 0; c < 12; c++)
    {
        temp_count++;

        if (MenuNumber[id]->Item[0][c][0])
        {
            MenuNumber[id]->TotalItemsInThisMenu += temp_count;
            temp_count = 0;
        }
    }
}

void CMenuSystem::InsertOneMenuItemWithNumber(UInt8 MenuIndex, UInt8 ColumnIndex, UInt8 RowIndex, char *String,
                                              Int32 FirstNumber, Int32 SecondNumber)
{
    if (String)
        strcpy(MenuNumber[MenuIndex]->Item[ColumnIndex][RowIndex], String);
    else
        MenuNumber[MenuIndex]->Item[ColumnIndex][RowIndex][0] = 0;

    MenuNumber[MenuIndex]->FirstNumberToInsert[ColumnIndex][RowIndex] = FirstNumber;
    MenuNumber[MenuIndex]->SecondNumberToInsert[ColumnIndex][RowIndex] = SecondNumber;

    uint8 temp_count = 0;
    MenuNumber[MenuIndex]->TotalItemsInThisMenu = 0;
    for (uint8 c = 0; c < 12; c++)
    {
        temp_count++;

        if (MenuNumber[MenuIndex]->Item[0][c][0])
        {
            MenuNumber[MenuIndex]->TotalItemsInThisMenu += temp_count;
            temp_count = 0;
        }
    }
}

void CMenuSystem::InsertMenu(uint8 id, uint8 column, char *Header, char *Item1, char *Item2, char *Item3, char *Item4,
                             char *Item5, char *Item6, char *Item7, char *Item8, char *Item9, char *Item10,
                             char *Item11, char *Item12)
{
    UInt8 row_loop;

    if (Header)
        strcpy(MenuNumber[id]->ColumnHeader[column], Header);
    else
        MenuNumber[id]->ColumnHeader[column][0] = 0;

    if (Item1)
        strcpy(MenuNumber[id]->Item[column][0], Item1);
    else
        MenuNumber[id]->Item[column][0][0] = 0;
    if (Item2)
        strcpy(MenuNumber[id]->Item[column][1], Item2);
    else
        MenuNumber[id]->Item[column][1][0] = 0;
    if (Item3)
        strcpy(MenuNumber[id]->Item[column][2], Item3);
    else
        MenuNumber[id]->Item[column][2][0] = 0;
    if (Item4)
        strcpy(MenuNumber[id]->Item[column][3], Item4);
    else
        MenuNumber[id]->Item[column][3][0] = 0;
    if (Item5)
        strcpy(MenuNumber[id]->Item[column][4], Item5);
    else
        MenuNumber[id]->Item[column][4][0] = 0;
    if (Item6)
        strcpy(MenuNumber[id]->Item[column][5], Item6);
    else
        MenuNumber[id]->Item[column][5][0] = 0;
    if (Item7)
        strcpy(MenuNumber[id]->Item[column][6], Item7);
    else
        MenuNumber[id]->Item[column][6][0] = 0;
    if (Item8)
        strcpy(MenuNumber[id]->Item[column][7], Item8);
    else
        MenuNumber[id]->Item[column][7][0] = 0;
    if (Item9)
        strcpy(MenuNumber[id]->Item[column][8], Item9);
    else
        MenuNumber[id]->Item[column][8][0] = 0;
    if (Item10)
        strcpy(MenuNumber[id]->Item[column][9], Item10);
    else
        MenuNumber[id]->Item[column][9][0] = 0;
    if (Item11)
        strcpy(MenuNumber[id]->Item[column][10], Item11);
    else
        MenuNumber[id]->Item[column][10][0] = 0;
    if (Item12)
        strcpy(MenuNumber[id]->Item[column][11], Item12);
    else
        MenuNumber[id]->Item[column][11][0] = 0;

    for (row_loop = 0; row_loop < 12; row_loop++)
    {
        MenuNumber[id]->FirstNumberToInsert[column][row_loop] = -1;
        MenuNumber[id]->SecondNumberToInsert[column][row_loop] = -1;
    }

    if (column == 0)
    {
        uint8 temp_count = 0;
        MenuNumber[id]->TotalItemsInThisMenu = 0;
        for (uint8 c = 0; c < 12; c++)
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

void CMenuSystem::SetHeaderOrientation(uint8 id, uint8 column, uint8 orientation)
{
    MenuNumber[id]->HeaderOrientation[column] = orientation;
}

void CMenuSystem::SetActiveMenuItem(uint8 id, int8 item)
{
    MenuNumber[id]->CurrentSelectedItem = item;
}

// Fills the 8 x 8 grid with car colours that differ: each slot takes the first colour of the table that isn't within
// 15 of one already in the grid in every channel (after 128 tries, whatever the last one was). Original bug: the
// search also compares with the slot being filled (cc <= num), still black, so colours near black are never taken
// from the search
void CMenuSystem::FillGridWithCarColours(uint8 id)
{
    CRGBA TempCarCols[64];

    for (uint8 ca = 0; ca < 64; ca++)
        TempCarCols[ca] = CRGBA(0, 0, 0, 255);

    uint8 colour_count = 0;
    uint8 num = 0;

    while (num < 64)
    {
        RwRGBA col = CVehicleModelInfo::GetVehicleColour(colour_count);
        uint8 temp_col_num = colour_count;
        CRGBA temp_col(col.red, col.green, col.blue, 255);

        bool8 found = false;

        for (uint8 cc = 0; cc <= num; cc++)
        {
            if (num > 0)
            {
                if (TempCarCols[cc].red - 15 < temp_col.red && TempCarCols[cc].green - 15 < temp_col.green &&
                    TempCarCols[cc].blue - 15 < temp_col.blue && TempCarCols[cc].red + 15 > temp_col.red &&
                    TempCarCols[cc].green + 15 > temp_col.green && TempCarCols[cc].blue + 15 > temp_col.blue)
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

uint8 CMenuSystem::FindCarColourFromGrid(uint8 id, uint8 col_id)
{
    for (int ndx = 0; ndx < 64; ndx++)
    {
        if (MenuNumber[id]->CarColsNum[ndx] == col_id)
            return ndx;
    }

    return 0;
}

bool CMenuSystem::IsCarColourInGrid(uint8 id, uint8 col_id)
{
    for (int ndx = 0; ndx < 64; ndx++)
    {
        if (MenuNumber[id]->CarColsNum[ndx] == col_id)
            return true;
    }

    return false;
}
