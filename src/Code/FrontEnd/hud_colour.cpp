#include "hud_colour.h"

CHudColours HudColour;

CHudColours::CHudColours()
{
    SetRGBAValue(HUD_COLOUR_RED, 180, 25, 29, 255);
    SetRGBAValue(HUD_COLOUR_GREEN, 54, 104, 44, 255);
    SetRGBAValue(HUD_COLOUR_DARKBLUE, 50, 60, 127, 255);
    SetRGBAValue(HUD_COLOUR_LIGHTBLUE, 172, 203, 241, 255);
    SetRGBAValue(HUD_COLOUR_NEWBLUE, 100, 156, 204, 255);
    SetRGBAValue(HUD_COLOUR_WHITE, 255, 255, 255, 255);
    SetRGBAValue(HUD_COLOUR_BLACK, 0, 0, 0, 255);
    SetRGBAValue(HUD_COLOUR_YELLOW, 144, 98, 16, 255);
    SetRGBAValue(HUD_COLOUR_PURPLE, 168, 110, 252, 255);
    SetRGBAValue(HUD_COLOUR_GREY, 150, 150, 150, 255);
    SetRGBAValue(HUD_COLOUR_DARKRED, 104, 15, 17, 255);
    SetRGBAValue(HUD_COLOUR_DARKGREEN, 38, 71, 31, 255);
    SetRGBAValue(HUD_COLOUR_LIGHTYELLOW, 226, 192, 99, 255);
    SetRGBAValue(HUD_COLOUR_DARKBLUE_FRONTEND, 74, 90, 107, 255);
    SetRGBAValue(HUD_COLOUR_DARKBLUE_RADAR, 20, 25, 200, 255);
    SetRGBAValue(HUD_COLOUR_ENTRYEXIT_YELLOW, 255, 255, 0, 255);
}

void CHudColours::SetRGBAValue(uint8 colour_id, uint8 r, uint8 g, uint8 b, uint8 a)
{
    value[colour_id].red = r;
    value[colour_id].green = g;
    value[colour_id].blue = b;
    value[colour_id].alpha = a;
}

CRGBA CHudColours::GetRGBA(uint8 colour_id)
{
    return CRGBA(value[colour_id].red, value[colour_id].green, value[colour_id].blue, value[colour_id].alpha);
}

UInt32 CHudColours::GetIntColour(uint8 colour_id)
{
    // the original's arithmetic (0xff or'ed into each term); how its source wrote it is unknown (unconfirmed).
    // original bug: adding the terms adds three 0xffs, so the low byte is 0xfd and blue comes out 2 higher, not
    // 0xRRGGBBff
    return ((value[colour_id].red << 24) | 0xff) + ((value[colour_id].green << 16) | 0xff) +
           ((value[colour_id].blue << 8) | 0xff);
}

CRGBA CHudColours::GetRGB(uint8 colour_id, uint8 alpha)
{
    return CRGBA(value[colour_id].red, value[colour_id].green, value[colour_id].blue, alpha);
}
