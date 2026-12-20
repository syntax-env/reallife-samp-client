#pragma once

#include "../Core/Endianness.h"
#include "../Core/dma.h"
#include "color.h"

// name ours, not the original's (unconfirmed)
#define FONT_NUM_CHARACTERS 208  // the proportional widths in a font's [PROP] table; the replacement space's follows

struct CFontDetails;
struct CFontRenderState;
class CFontSize;
class CRGBA;
class CRect;
class CSprite2d;

class CFontSize
{
public:
    uint8 x[FONT_NUM_CHARACTERS + 1];
    uint8 NonProportionalWidth;
};

struct CFontDetails
{
    CRGBA Color;
    float ScaleX;
    float ScaleY;
    float Slope;
    float SlopeRefX;
    float SlopeRefY;
    bool8 Justify;
    bool8 Centre;
    bool8 RightJustify;
    bool8 Background;
    bool8 BackgroundOutline;
    bool8 Proportional;
    bool8 Shadow;
    float AlphaFade;
    CRGBA BGColor;
    float WrapEnd;
    float Centrex;
    float RightJustifyWrap;
    uint8 Style;
    uint8 ExtraFont;
    Int8 DropAmount;
    CRGBA DropColor;
    Int8 EdgeAmount;
    Int8 EdgeSpace;
};

struct CFontRenderState
{
    int32 id;
    float x;
    float y;
    float ScaleX;
    float ScaleY;
    CRGBA Colour;
    float PixelsToAdd;
    float Slope;
    float SlopeRefX;
    float SlopeRefY;
    bool8 Shadow;
    uint8 ExtraFont;
    bool8 Proportional;
    int16 Style;
    Int8 EdgeAmount;
};

// The DWARF's anonymous enums (font.h:141 and font.h:155): CFont::SetFontStyle's styles (FO_FONT_STYLE_JAPAN is the
// same style as SPACEAGE) and CFont::SetOrientation's alignments
enum
{
    FO_FONT_STYLE_BANK,
    FO_FONT_STYLE_STANDARD,
    FO_FONT_STYLE_SPACEAGE,
    FO_FONT_STYLE_HEADING,
    FO_FONT_STYLE_JAPAN_BANK,
    FO_FONT_STYLE_HEADING_JAPAN,
    FO_FONT_STYLE_STANDARD_JAPAN,
    FO_FONT_STYLE_JAPAN = 2,
};

enum
{
    FO_CENTRE,
    FO_LEFT,
    FO_RIGHT,
};

// The DWARF's anonymous enum (font.h:24): the sub-font CFontDetails::ExtraFont selects (CFont::FindSubFontCharacter's
// subfont_type): none, the standard font's extra glyphs, or letters only (the space-age style)
enum
{
    SUBFONT_NOT_USED,
    SUBFONT_STANDARD,
    SUBFONT_LETTERS_ONLY,
};

// The DWARF's anonymous enum (font.h:161): the button icons CFont::PS2Symbol selects (the `~u~`, `~x~`... tokens)
enum
{
    FO_PS2_NONE,
    FO_PS2_DPAD_UP,
    FO_PS2_DPAD_DOWN,
    FO_PS2_DPAD_LEFT,
    FO_PS2_DPAD_RIGHT,
    FO_PS2_CROSS,
    FO_PS2_CIRCLE,
    FO_PS2_SQUARE,
    FO_PS2_TRIANGLE,
    FO_PS2_L1,
    FO_PS2_L2,
    FO_PS2_L3,
    FO_PS2_R1,
    FO_PS2_R2,
    FO_PS2_R3,
    FO_MAX_PS2_SYMBOLS,
};

class CFont
{
protected:
    static CFontSize Size[2];
    static CSprite2d Sprite[3];
    static CSprite2d PS2Sprite[FO_MAX_PS2_SYMBOLS];
    static CFontDetails Details;
    static bool8 NewLine;
    static uint8 PS2Symbol;
public:
    static CFontRenderState RenderState;
    static CSprite2d PS2_Button_Cross;
    static CSprite2d PS2_Button_Circle;
    static Bool8 UsingJapaneseLanguage;
    static Bool8 UsingRussianLanguage;
    static Bool8 UsingKoreanLanguage;
    static Bool8 UsingEFIGSLanguage;
    CFont();
    ~CFont();
    static void LoadFontValues();
    static void Initialise();
    static void Shutdown();
    static void InitPerFrame();
    static void ClearSpecialLanguages();
    static void AddEFIGSFont();
    static void AddJapaneseTexture();
    static void AddRussianTexture();
    static void AddStandardTexture();
    static void PrintChar(float x, float y, GxtChar Character);
    static void RenderFontBuffer();
    static void PrintStringFromBottom(float x, float Bottomy, GxtChar *pCharacters);
    static void PrintString(float x, float y, GxtChar *pCharacters);
    static void RenderString(float x, float y, GxtChar *pCharacterStart, GxtChar *pCharacterEnd, float PixelsToAdd);
    static Int16 GetNumberLines(float x, float y, GxtChar *pCharacters);
    static void ProcessStringToDisplay(float x, float y, GxtChar *pCharacters);
    static Int16 ProcessCurrentString(bool8 PrintTheString, float x, float y, GxtChar *NewStringChars);
    static Int16 GetMaximumWidth(float, float, GxtChar *);
    static void GetTextRect(CRect *pRect, float x, float y, GxtChar *pCharacters);
    static float GetRenderedCharacterWidth(GxtChar Character);
    static float GetCharacterSizeFromScript(GxtChar Character);
    static float GetCharacterSize(GxtChar Character, bool fromRenderState);
    static float GetStringWidth(GxtChar *pInCharacters, bool8 bIncludeSpaces, bool8 bUsingWithScriptValues);
    static float GetStringWidth(GxtChar *pCharacters, bool8 bIncludeSpaces, bool8 bUsingWithScriptValues,
                                bool8 isAscii);
    static float GetHeight(bool UseRenderState);
    static float ComputeHeight(float fHeight);
    static GxtChar *GetNextSpace(GxtChar *pCharacters);
    static GxtChar *ParseToken(GxtChar *pCharacters, CRGBA &color, bool8 shadow, char *latest_token);
    static void FilterOutTokensFromString(GxtChar *String);
    static CRGBA GetTokenColour(GxtChar *);
    static const CFontDetails &GetDetails();
    static void SetProportional(bool8 prop);
    static void SetBackground(bool8 bground, bool8 outline);
    static void SetScale(float fHeight);
    static void SetSlant(float angle);
    static void SetSlantRefPoint(float x, float y);
    static void SetColor(CRGBA Color);
    static void SetRightJustifyWrap(float Wrap);
    static void SetWrapx(float x);
    static void SetCentreSize(float x);
    static void SetFontStyle(uint8 NewStyle);
    static void SetAlphaFade(float Alpha);
    static void SetDropShadowPosition(int8 Amount);
    static void SetDropColor(CRGBA Color);
    static void SetEdge(int8 Amount);
    static void SetBackgroundColor(CRGBA Color);
    static void SetJustify(bool8 justify);
    static void SetOrientation(uint8 orientation);
    static GxtChar FindSubFontCharacter(GxtChar Character, uint8 subfont_type);
    static GxtChar RemapCharacterWithoutGraphic(GxtChar Character);
    static GxtChar character_code(UInt8 a);
};

// defined in font.cpp
void AsciiToGxtChar(const Char *aStr, GxtChar *pOutput);
GxtChar *GxtCharStrcat(GxtChar *Base, GxtChar *Tail);
uint32 GxtCharStrlen(const GxtChar *str);
void MakeUpperCase(char *pString);
GxtChar *GxtCharStrcpy(GxtChar *Dest, const GxtChar *Src);
