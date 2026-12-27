#include "font.h"
#include "Sprite.h"
#include "sprite2d.h"
#include "../../RWMBR/SDK/src/plcore/baimmedi.h"
#include "../Control/script.h"
#include "../Core/Debug.h"
#include "../Core/FileLoader.h"
#include "../Core/fileMgr.h"
#include "../FrontEnd/Frontend.h"
#include "../FrontEnd/TouchInterface.h"
#include "../FrontEnd/hud_colour.h"
#include "../Maths/Maths.h"
#include "../Maths/Rect.h"
#include "../RwStuff/TxdStore.h"
#include "../Text/messages.h"
#include "../Text/text.h"
#include "../skeleton/skeleton.h"
#include <stdio.h>
#include <string.h>

// name ours, not the original's (unconfirmed)
#define MAX_FONT_METRICS 1800  // the characters a .met file can describe
#define FONT_FIRST_CHARACTER 32  // ' ', a font's glyph 0: glyph indices are character codes less this

// credits_overlay.cpp
extern "C" bool printingCredits;

bool8 CFont::NewLine;
uint8 CFont::PS2Symbol;
CFontDetails CFont::Details;
CFontRenderState CFont::RenderState;
CSprite2d CFont::Sprite[3];
CSprite2d CFont::PS2Sprite[FO_MAX_PS2_SYMBOLS];
CFontSize CFont::Size[2];

extern "C"
{
    UInt16 foreign_table[128] = {
        0,    0,    0,    0,    0,    0, 0,    0,    0,    0,    0,    0,    0,    0,    0,    0,
        0,    0,    0,    0,    0,    0, 0,    0,    0,    0,    0,    0,    0,    0,    0,    0,
        0,    0xb0, 0,    0,    0,    0, 0,    0,    0,    0,    0,    0,    0,    0,    0,    0,
        0x5f, 0,    0,    0,    0xb1, 0, 0,    0,    0,    0,    0x5f, 0,    0,    0,    0,    0xaf,
        0x80, 0x81, 0x82, 0,    0x83, 0, 0x84, 0x85, 0x86, 0x87, 0x88, 0x89, 0x8a, 0x8b, 0x8c, 0x8d,
        0,    0xad, 0x8e, 0x8f, 0x90, 0, 0x91, 0,    0,    0x92, 0x93, 0x94, 0x95, 0,    0,    0x96,
        0x97, 0x98, 0x99, 0,    0x9a, 0, 0x9b, 0x9c, 0x9d, 0x9e, 0x9f, 0xa0, 0xa1, 0xa2, 0xa3, 0xa4,
        0,    0xae, 0xa5, 0xa6, 0xa7, 0, 0xa8, 0,    0,    0xa9, 0xaa, 0xab, 0xac, 0,    0,    0,
    };

    UInt16 russian_table[128] = {
        0,    0,    0,    0,    0,    0x85, 0,    0,    0,    0,    0,    0,    0,    0x8d, 0x8e, 0x8f,
        0,    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,
        0x20, 0,    0,    0,    0,    0,    0,    0,    0xb1, 0,    0,    0,    0,    0,    0,    0,
        0,    0,    0,    0,    0,    0,    0,    0,    0xd2, 0,    0,    0,    0,    0,    0,    0,
        0xc1, 0xd0, 0xc0, 0xb8, 0xc6, 0xb6, 0xc7, 0xbb, 0xcd, 0xb2, 0xb5, 0xc5, 0xcc, 0xb7, 0xc4, 0xc2,
        0xc3, 0xcb, 0xce, 0xb4, 0xbe, 0xbc, 0xb3, 0xca, 0xb9, 0xba, 0xbd, 0xbf, 0xcf, 0xc8, 0xd1, 0xc9,
        0xe2, 0xf1, 0xe1, 0xd9, 0xe7, 0xd7, 0xe8, 0xdc, 0xee, 0xd3, 0xd6, 0xe6, 0xed, 0xd8, 0xe5, 0xe3,
        0xe4, 0xec, 0xef, 0xd5, 0xdf, 0xdd, 0xd4, 0xeb, 0xda, 0xdb, 0xde, 0xe0, 0xf0, 0xe9, 0xf2, 0xea,
    };

    UInt16 russian_unicode_table[128] = {
        0,     0,     0,     0,     0,     0x2026, 0,     0,     0,     0,     0,     0,     0,     0xfa0, 0xfa1, 0xfa2,
        0,     0,     0,     0,     0,     0,      0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
        0,     0,     0,     0,     0,     0,      0,     0,     0x401, 0,     0,     0,     0,     0,     0,     0,
        0,     0,     0,     0,     0,     0,      0,     0,     0x451, 0,     0,     0,     0,     0,     0,     0,
        0x410, 0x411, 0x412, 0x413, 0x414, 0x415,  0x416, 0x417, 0x418, 0x419, 0x41a, 0x41b, 0x41c, 0x41d, 0x41e, 0x41f,
        0x420, 0x421, 0x422, 0x423, 0x424, 0x425,  0x426, 0x427, 0x428, 0x429, 0x42a, 0x42b, 0x42c, 0x42d, 0x42e, 0x42f,
        0x430, 0x431, 0x432, 0x433, 0x434, 0x435,  0x436, 0x437, 0x438, 0x439, 0x43a, 0x43b, 0x43c, 0x43d, 0x43e, 0x43f,
        0x440, 0x441, 0x442, 0x443, 0x444, 0x445,  0x446, 0x447, 0x448, 0x449, 0x44a, 0x44b, 0x44c, 0x44d, 0x44e, 0x44f,
    };
}

static GxtChar fontBuffer[512] __attribute__((aligned(4)));

static GxtChar *pFontBufferPosn;

extern "C"
{
    float GLOBAL_FONT_SCALE = 1.0f;

    int ForiegnCharFontStart = 128;
    int numOfPunctIndexes;
    short JPNIndexPunct[9];
    int FullWidthSpaceChar;
    bool IsJapanese;

    struct jChar_st
    {
        int Index;
        uint16 unicode;
        float tu1;
        float tv1;
        float tu2;
        float tv2;
        float tu3;
        float tv3;
        float tu4;
        float tv4;
        int width;
        int height;
    };

    jChar_st JMet[MAX_FONT_METRICS];
    int jCount;

    const int JPNPunctCount = 9;
    unsigned short JPNUnicodePunct[JPNPunctCount] = {0x3002, 0x141, 0x3001, 0x3002, 0x30fb, 0x300d, ':', '?', ')'};
}

Bool8 CFont::UsingJapaneseLanguage;
Bool8 CFont::UsingRussianLanguage;
Bool8 CFont::UsingKoreanLanguage;
Bool8 CFont::UsingEFIGSLanguage;

int GetJIndex(uint16 C)
{
    if (CFont::UsingJapaneseLanguage || CFont::UsingKoreanLanguage || CFont::UsingRussianLanguage)
    {
        if (C >= 0x80b4 && C <= 0x80b6)
            return C - 0x80b7 + jCount;

        if (C & 0x8000)
            return C & 0x7fff;

        if (C < jCount + FONT_FIRST_CHARACTER)
            return C - FONT_FIRST_CHARACTER;
        return 32;
    }
    else if (CFont::UsingRussianLanguage)
    {
        if (C < jCount + FONT_FIRST_CHARACTER)
            return C - FONT_FIRST_CHARACTER;
        return 32;
    }

    for (int i = 0; i < jCount; i++)
    {
        if (JMet[i].unicode == C)
            return i;
    }
    return 31;
}

bool containsNonAscii(GxtChar *pCharacters, int length)
{
    if (CFont::UsingJapaneseLanguage)
        return true;
    if (CFont::UsingRussianLanguage || CFont::UsingKoreanLanguage)
        return false;

    int len = 0;
    while (*pCharacters != 0 && (length == -1 || len < length))
    {
        if (*pCharacters > 127)
            return true;
        pCharacters++;
        len++;
    }
    return false;
}

bool isJapanesePunctuation(GxtChar c)
{
    for (int i = 0; i < numOfPunctIndexes; i++)
    {
        if (JPNIndexPunct[i] == c)
            return true;
    }
    return false;
}

bool IsPunctuation(GxtChar chr)
{
    switch (chr)
    {
    case '!':
    case '$':
    case ',':
    case '.':
    case '/':
    case ':':
    case '?':
    case '\\':
        return true;
    }

    if (CFont::UsingJapaneseLanguage)
        return isJapanesePunctuation(chr - FONT_FIRST_CHARACTER);
    return false;
}

float GetJapaneseWidth(GxtChar Character, bool UseFullSpacePuntuation)
{
    int Index = GetJIndex(Character);
    if (Character == ' ' || Character - ' ' == FullWidthSpaceChar)
        return 15.0f;

    // '$', '.' and ':' are punctuation but keep their own width: the original's jump table (IsPunctuation's switch,
    // inlined) sends them to the width code. Tested before IsPunctuation, so the compares fold into its switch
    if (UseFullSpacePuntuation == true && Character != '$' && Character != '.' && Character != ':' &&
        IsPunctuation(Character))
        return 20.0f;

    // in this order (the line table's columns say so): `Character < 128` first gives one select of the or'd
    // inverted tests instead of the original's three selects
    if (CFont::UsingRussianLanguage && printingCredits && Character < 128)
        return JMet[Index].width * 1.5f;
    return JMet[Index].width;
}

void ReadMetFile(char *filename, int textureSize)
{
    char jStr[200];
    u_native fd = CFileMgr::OpenFile(filename, "r");
    bool doIt = false;
    int index = 0;
    ForiegnCharFontStart = 0;
    numOfPunctIndexes = 0;
    FullWidthSpaceChar = 0;
    while (CFileMgr::ReadLine(fd, jStr, 200) == true)
    {
        if (doIt)
        {
            int x1, x2, y1, y2;
            if (strlen(jStr) < 10)
                break;
            int jmetval;
            sscanf(jStr, "%d %d %d %d %d", &jmetval, &x1, &y1, &x2, &y2);
            JMet[index].unicode = jmetval;
            JMet[index].width = x2 - x1;
            JMet[index].height = y2 - y1;
            JMet[index].tu1 = (float)x1 / textureSize;
            JMet[index].tv1 = (float)y1 / textureSize;
            JMet[index].tu2 = (float)x2 / textureSize;
            JMet[index].tv2 = (float)y1 / textureSize;
            JMet[index].tu3 = (float)x1 / textureSize;
            JMet[index].tv3 = (float)y2 / textureSize;
            JMet[index].tu4 = (float)x2 / textureSize;
            JMet[index].tv4 = (float)y2 / textureSize;
            if (CFont::UsingJapaneseLanguage)
            {
                for (int i = 0; i < JPNPunctCount; i++)
                {
                    if (JMet[index].unicode == JPNUnicodePunct[i])
                    {
                        JPNIndexPunct[numOfPunctIndexes++] = index;
                        break;
                    }
                }
                if (JMet[index].unicode == 0x3000)
                    FullWidthSpaceChar = index;
            }
            if (ForiegnCharFontStart <= 0 && JMet[index].unicode >= 128)
                ForiegnCharFontStart = index;

            if (++index >= MAX_FONT_METRICS)
                break;
        }
        else if (strncmp(jStr, "METRICS1", 8) != 0 && strncmp(jStr, "JapaneseFont", 12) != 0)
            doIt = strncmp(jStr, "RussianFont", 11) != 0 && jStr[0] == '5';
    }
    jCount = index;
    CFileMgr::CloseFile(fd);
}

bool IsInitialized;

void CFont::ClearSpecialLanguages()
{
    UsingJapaneseLanguage = false;
    UsingRussianLanguage = false;
    UsingKoreanLanguage = false;
    UsingEFIGSLanguage = false;
}

void CFont::AddJapaneseTexture()
{
    bool FirstTime;

    if (IsInitialized && !UsingJapaneseLanguage)
    {
        ClearSpecialLanguages();
        AddStandardTexture();
        UsingJapaneseLanguage = true;
        Sprite[2].SetTexture("Textures\\Fonts\\JapaneseFont.png");
        ReadMetFile("Textures\\Fonts\\JapaneseFont.met", 1024);
    }
}

void CFont::AddStandardTexture()
{
    if (!Sprite[0].mpTexture || !Sprite[1].mpTexture)
    {
        int32 fontTxdId = CTxdStore::AddTxdSlot("fonts", "txd", false);
        CTxdStore::LoadTxd(fontTxdId, "MODELS/FONTS.TXD");
        CTxdStore::AddRef(fontTxdId);
        CTxdStore::PushCurrentTxd();
        CTxdStore::SetCurrentTxd(fontTxdId, NULL);
        Sprite[0].SetTexture("font2", "font2m");
        Sprite[1].SetTexture("font1", "font1m");
        CTxdStore::PopCurrentTxd();
    }
}

void CFont::AddEFIGSFont()
{
    int32 fontTxdId;

    if (IsInitialized && !UsingEFIGSLanguage)
    {
        ClearSpecialLanguages();
        UsingEFIGSLanguage = true;
        AddStandardTexture();
        Sprite[2].Delete();
    }
}

void CFont::AddRussianTexture()
{
    bool FirstTime;

    if (IsInitialized && !UsingRussianLanguage)
    {
        ClearSpecialLanguages();
        AddStandardTexture();
        ReadMetFile("Textures\\Fonts\\RussianFont.met", 512);
        Sprite[2].SetTexture("Textures\\Fonts\\RussianFont.png");
    }
    UsingRussianLanguage = true;
}

void AsciiToGxtChar(const Char *aStr, GxtChar *pOutput)
{
    if (aStr)
    {
        while (*aStr)
            *pOutput++ = *aStr++;
        *pOutput = 0;
    }
}

GxtChar *GxtCharStrcat(GxtChar *Base, GxtChar *Tail)
{
    GxtChar *base = Base;
    GxtChar *tail = Tail;
    GxtChar *ptr = base;
    while (*ptr)
        ptr++;
    while (*tail)
        *ptr++ = *tail++;
    *ptr = 0;
    return Base;
}

GxtChar *GxtCharStrcpy(GxtChar *Dest, const GxtChar *Src)
{
    GxtChar *dest = Dest;
    GxtChar *src = (GxtChar *)Src;
    while (*src)
        *dest++ = *src++;
    *dest = 0;
    return Dest;
}

uint32 GxtCharStrlen(const GxtChar *str)
{
    uint32 i = 0;
    while (*str)
    {
        i++;
        str++;
    }
    return i;
}

GxtChar *GxtCharOvrStr(GxtChar *Base, GxtChar *Tail, int place)
{
    GxtChar *base = Base;
    GxtChar *tail = Tail;
    GxtChar *ptr = base;
    int count;
    for (count = 0; count < place; count++)
        ptr++;
    while (*tail)
        *ptr++ = *tail++;
    *ptr = 0;
    return Base;
}

GxtChar *GxtCharMakeUpperCase(GxtChar *Dest, const GxtChar *Src)
{
    GxtChar *dest = Dest;
    GxtChar *src = (GxtChar *)Src;
    while (*src)
    {
        // The store subtracts a float: `(GxtChar)(*src - 32.0f)` (`32.0` gives the same code). With an int `- 32`,
        // EarlyCSE gives the then-block the condition's zext and SimplifyCFG speculates the one-`add` then-block into a
        // select (`cmp #0x1a; addlo`); the float round trip keeps `uitofp`/`fadd`/`fptoui` there through the function
        // passes, until the late Float2Int pass turns it into `zext` + `add` in the then-block, so the branch stays and
        // becomes the original's `uxtahls`. The line table fits: the range test's sub/uxth/cmp at the `&&` (554:21),
        // the add at the `-` (556:27). Every int spelling tried misses on armv7; arm64 matches either way (#465).
        if ((*src >= 'a') && (*src <= 'z'))
        {
            *dest = (GxtChar)(*src - 32.0f);
        }
        else
            *dest = *src;
        dest++;
        src++;
    }
    *dest = 0;
    return Dest;
}

void MakeUpperCase(char *pString)
{
    while (*pString)
    {
        if (*pString >= 'a' && *pString <= 'z')
            *pString -= 'a' - 'A';
        pString++;
    }
}

void MakeLowerCase(char *pString)
{
    while (*pString)
    {
        if (*pString >= 'A' && *pString <= 'Z')
            *pString += 'a' - 'A';
        pString++;
    }
}

inline float CFont::GetRenderedCharacterWidth(GxtChar Character)
{
    if (RenderState.Style == FO_FONT_STYLE_JAPAN &&
        (UsingRussianLanguage || UsingJapaneseLanguage || UsingKoreanLanguage))
        return GetJapaneseWidth(Character + FONT_FIRST_CHARACTER, UsingJapaneseLanguage);

    if (RenderState.Proportional == true)
        return Size[RenderState.Style].x[Character == 63 ? 0 : Character];

    return Size[RenderState.Style].NonProportionalWidth;
}

inline float CFont::GetCharacterSizeFromScript(GxtChar Character)
{
    if (Character == 63)
        Character = 0;

    uint8 new_font;
    uint8 extrafont;
    float scale;
    int8 edge;
    bool8 proportional;

    edge = CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].ScriptTextEdge;
    scale = CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].ScriptTextXScale;
    proportional = CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].ScriptTextProportional;
    switch (CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].ScriptTextFontStyle)
    {
    case FO_FONT_STYLE_HEADING:
        new_font = FO_FONT_STYLE_STANDARD;
        extrafont = SUBFONT_STANDARD;
        break;
    case FO_FONT_STYLE_SPACEAGE:
        new_font = FO_FONT_STYLE_BANK;
        extrafont = SUBFONT_LETTERS_ONLY;
        break;
    default:
        new_font = CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].ScriptTextFontStyle;
        extrafont = SUBFONT_NOT_USED;
        break;
    }

    if (extrafont)
        Character = FindSubFontCharacter(Character, extrafont);
    else
        Character = RemapCharacterWithoutGraphic(Character);

    if (proportional)
        return ((float)Size[new_font].x[Character] + edge) * scale;
    return ((float)Size[new_font].NonProportionalWidth + edge) * scale;
}

// The Japanese branch of GetCharacterSize is a macro: the original's line table gives the whole branch one row
// (696:60), call included, which only a macro expansion does (LLVM 5 merges differing locations to line 0). Its name
// and text are ours. Its order is the original's on armv7 and arm64: the call, then the scale, then the edge, so that
// Reassociate ranks the scale below the sum and the multiply is scale * sum like the other two branches' (one shared
// vmul). Single expressions (`(call + edge) * scale`, `scale * (call + edge)`, the edge first, `+=`/`*=`) differ on
// both builds (#669).
#define JAPANESE_CHAR_WIDTH(Character) \
    Width = GetJapaneseWidth((Character) + FONT_FIRST_CHARACTER, UsingJapaneseLanguage); \
    Width = (fromRenderState ? RenderState.ScaleX : Details.ScaleX) * \
            (Width + (fromRenderState ? RenderState.EdgeAmount : Details.EdgeAmount))

float CFont::GetCharacterSize(GxtChar Character, bool fromRenderState)
{
    float Width;
    if (Details.Style == FO_FONT_STYLE_JAPAN && (UsingRussianLanguage || UsingJapaneseLanguage || UsingKoreanLanguage))
    {
        JAPANESE_CHAR_WIDTH(Character);
    }
    else
    {
        if (Character == '?')
            Character = 0;

        if (Details.ExtraFont)
            Character = FindSubFontCharacter(Character, Details.ExtraFont);
        else
            Character = RemapCharacterWithoutGraphic(Character);

        if (Details.Proportional)
            Width = ((float)Size[Details.Style].x[Character] + Details.EdgeAmount) * Details.ScaleX;
        else
            Width = ((float)Size[Details.Style].NonProportionalWidth + Details.EdgeAmount) * Details.ScaleX;
    }
    return Width;
}

void CFont::LoadFontValues()
{
    char title[32];
    uint8 font_number_in_use = 0;
    int32 num[8];
    char *pLine;

    CFileMgr::SetDir("");
    u_native fid = CFileMgr::OpenFile("DATA\\FONTS.DAT", "rb");

    while ((pLine = CFileLoader::LoadLine(fid)) != NULL)
    {
        if (*pLine == 0 || *pLine == '#')
            continue;

        sscanf(pLine, "%s", title);

        if (strcmp(title, "[TOTAL_FONTS]") == 0)
        {
            pLine = CFileLoader::LoadLine(fid);
            sscanf(pLine, "%d", &num[0]);
        }
        else if (strcmp(title, "[FONT_ID]") == 0)
        {
            pLine = CFileLoader::LoadLine(fid);
            sscanf(pLine, "%d", &num[0]);
            font_number_in_use = num[0];
        }
        else if (strcmp(title, "[REPLACEMENT_SPACE_CHAR]") == 0)
        {
            pLine = CFileLoader::LoadLine(fid);
            sscanf(pLine, "%d", &num[0]);
            Size[font_number_in_use].x[FONT_NUM_CHARACTERS] = num[0];
        }
        else if (strcmp(title, "[PROP]") == 0)
        {
            for (uint16 char_num = 0; char_num < FONT_NUM_CHARACTERS; char_num += 8)
            {
                pLine = CFileLoader::LoadLine(fid);
                sscanf(pLine, "%d  %d  %d  %d  %d  %d  %d  %d", &num[0], &num[1], &num[2], &num[3], &num[4], &num[5],
                       &num[6], &num[7]);
                for (uint8 c = 0; c < 8; c++)
                    Size[font_number_in_use].x[char_num + c] = num[c];
            }
        }
        else if (strcmp(title, "[UNPROP]") == 0)
        {
            pLine = CFileLoader::LoadLine(fid);
            sscanf(pLine, "%d", &num[0]);
            Size[font_number_in_use].NonProportionalWidth = num[0];
        }
    }

    CFileMgr::CloseFile(fid);
}

void CFont::Shutdown()
{
    Sprite[0].Delete();
    Sprite[1].Delete();

    int32 fontTxdId = CTxdStore::FindTxdSlot("fonts");

    CTxdStore::RemoveTxdSlot(fontTxdId);

    for (uint8 c = 1; c < 5; c++)
        PS2Sprite[c].Delete();

    fontTxdId = CTxdStore::FindTxdSlot("ps2btns");
    CTxdStore::RemoveTxdSlot(fontTxdId);
}

void CFont::InitPerFrame()
{
    SetDropShadowPosition(0);
    NewLine = false;
    PS2Symbol = FO_PS2_NONE;
    RenderState.Style = -1;
    pFontBufferPosn = fontBuffer;
    CSprite::InitSpriteBuffer();
}

// The style-2 block tests RenderState.Style again for its styleScale (the DWARF: styleScale at line 926, HeightBase
// at 933, nothing with a row between; any other style's arm is dead here, so the binary can't show it). The second
// test's load and compare are still in that block at the first JumpThreading after inlining (EarlyCSE folds them
// later), so its six-instruction load scan (`available-load-scan-limit`) stops before the block's top and doesn't PRE
// the inlined GetJIndex's UsingRussianLanguage load; with a plain `styleScale = 1.0f` it does, and the language flags
// get or'd as (Japanese | Russian) | Korean instead of the original's (Korean | Japanese) | Russian (#865). An
// if/else, a `?:` or a switch on the style match too
void CFont::PrintChar(float x, float y, GxtChar Character)
{
    if (y < -GetHeight(true) || y > RsGlobal.screenHeight || x < -GetCharacterSize(Character, true) ||
        x > RsGlobal.screenWidth || PS2Symbol)
        return;

    // The DWARF puts CharacterIsSpace, Texx, Texy and Width in a lexical block (and the line table has the rest of the
    // function one tab deeper: the `||` of line 915 at column 22, the AddToBuffer of 953 at column 4); what opened it
    // (a bare block, an else) gives the same code
    {
        bool8 CharacterIsSpace;
        float Texx, Texy;
        float Width;

        CharacterIsSpace = false;
        if (Character == 0 || Character == '?')
        {
            Character = 0;
            CharacterIsSpace = true;
        }

        Width = GetRenderedCharacterWidth(Character) / 32.0f;

        if (RenderState.Style == FO_FONT_STYLE_JAPAN &&
            (UsingKoreanLanguage || UsingRussianLanguage || (UsingJapaneseLanguage && IsJapanese)))
        {
            wchar_t output;
            float styleScale;
            if (RenderState.Style == FO_FONT_STYLE_JAPAN)
                styleScale = 1.0f;
            static int ShowLog;
            float HeightBase = 32.0f;
            int JIndex = GetJIndex(Character + FONT_FIRST_CHARACTER);
            CSprite2d::AddToBuffer(
                CRect(x, y, x + Width * (RenderState.ScaleX * HeightBase * styleScale) * GLOBAL_FONT_SCALE,
                      y + RenderState.ScaleY * HeightBase * styleScale * 0.5f),
                RenderState.Colour, JMet[JIndex].tu1, JMet[JIndex].tv1, JMet[JIndex].tu2, JMet[JIndex].tv2,
                JMet[JIndex].tu3, JMet[JIndex].tv3, JMet[JIndex].tu4, JMet[JIndex].tv4);
            return;
        }

        if (RenderState.ExtraFont == true && Character == 208)
            Character = 0;

        Texx = (int16)Character & 0xF;
        Texy = (int16)Character >> 4;
        Texx = Texx / 16.0f;

        switch (RenderState.Style)
        {
        case FO_FONT_STYLE_BANK:
        case FO_FONT_STYLE_STANDARD:
        case FO_FONT_STYLE_JAPAN:
            Texy = Texy / 12.8;
            // no code: the DWARF has Width as the constant 1 from this case's `if` to the end of the function
            Width = 1.0f;
            if (!CharacterIsSpace && RenderState.Slope == 0.0f)
            {
                if (Character >= 192)
                    CSprite2d::AddToBuffer(
                        CRect(x, y, x + RenderState.ScaleX * 32.0f, y + RenderState.ScaleY * 32.0f * 0.5f),
                        RenderState.Colour, Texx, Texy + 0.0021f, Texx + 0.0625f - 0.001f, Texy + 0.0021f, Texx,
                        Texy + 0.078125f - 0.016f, Texx + 0.0625f - 0.001f, Texy + 0.078125f - 0.015f);
                else
                    CSprite2d::AddToBuffer(
                        CRect(x, y, x + RenderState.ScaleX * 32.0f, y + RenderState.ScaleY * 40.0f * 0.5f),
                        RenderState.Colour, Texx, Texy + 0.0021f, Texx + 0.0625f - 0.001f, Texy + 0.0021f, Texx,
                        Texy + 0.078125f - 0.0021f, Texx + 0.0625f - 0.001f, Texy + 0.078125f - 0.0021f);
            }
            else if (!CharacterIsSpace)
                CSprite2d::AddToBuffer(CRect(x, y + 0.015f, x + RenderState.ScaleX * 32.0f,
                                             y + 0.015f + RenderState.ScaleY * 40.0f * 0.5f),
                                       RenderState.Colour, Texx, Texy + 0.00055f, Texx + 0.0625f - 0.001f,
                                       Texy + 0.0021f + 0.01f, Texx, Texy + 0.078125f - 0.009f, Texx + 0.0625f - 0.001f,
                                       Texy + 0.078125f - 0.0021f + 0.01f);
            break;
        default:
            Texy = Texy / 16.0f;
            if (!CharacterIsSpace)
                CSprite2d::AddToBuffer(
                    CRect(x, y, x + Width * (RenderState.ScaleX * 32.0f), y + RenderState.ScaleY * 32.0f * 0.5f),
                    RenderState.Colour, Texx, Texy, Texx + Width / 16.0f, Texy, Texx, Texy + 0.0625f,
                    Texx + Width / 16.0f - 0.0001f, Texy + 0.0625f - 0.0001f);
            break;
        }
    }
}

void CFont::RenderFontBuffer()
{
    GxtChar ThisChar;
    CRGBA rgba;
    CRGBA temp_rgba;

    if (pFontBufferPosn == fontBuffer)
        return;

    Sprite[RenderState.Style].SetRenderState();

    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);

    GxtChar *pBufferPosn = fontBuffer;
    RenderState = *(CFontRenderState *)pBufferPosn;

    float x = RenderState.x;
    float y = RenderState.y;

    rgba = RenderState.Colour;

    pBufferPosn += sizeof(CFontRenderState) / sizeof(GxtChar);

    while (pBufferPosn < pFontBufferPosn)
    {
        if (*pBufferPosn == '\0')
        {
            do
            {
                pBufferPosn++;
            } while ((u_native)pBufferPosn & 3);

            if (pBufferPosn >= pFontBufferPosn)
                break;

            RenderState = *(CFontRenderState *)pBufferPosn;

            x = RenderState.x;
            y = RenderState.y;

            rgba = RenderState.Colour;

            pBufferPosn += sizeof(CFontRenderState) / sizeof(GxtChar);
        }

        PS2Symbol = FO_PS2_NONE;

        if (*pBufferPosn == '~' && pBufferPosn[1] == 'm')
        {
            CTouchInterface::DrawHelpIcon(GxtCharToAscii(pBufferPosn, 0), x, y, ComputeHeight(RenderState.ScaleY),
                                          RenderState.Colour.alpha);
            x += ComputeHeight(RenderState.ScaleY);
        }

        bool first = true;
        while (*pBufferPosn == '~' && !PS2Symbol)
        {
            if (!first && pBufferPosn[1] == 'm')
                PS2Symbol = FO_PS2_L2;
            else
                pBufferPosn = ParseToken(pBufferPosn, rgba, RenderState.Shadow, NULL);

            if (!RenderState.Shadow)
                RenderState.Colour = rgba;
            first = false;
        }

        if (*pBufferPosn > 0 && *pBufferPosn < ' ')
            pBufferPosn++;
        else if (*pBufferPosn != '\0')
        {
            ThisChar = *pBufferPosn - ' ';

            if (!(RenderState.Style == FO_FONT_STYLE_JAPAN &&
                  (UsingJapaneseLanguage || UsingKoreanLanguage || UsingRussianLanguage)))
            {
                if (RenderState.ExtraFont)
                    ThisChar = FindSubFontCharacter(ThisChar, RenderState.ExtraFont);
                else
                    ThisChar = RemapCharacterWithoutGraphic(ThisChar);
            }

            if (RenderState.Slope != 0.0f)
                y = RenderState.Slope * (RenderState.SlopeRefX - x) + RenderState.SlopeRefY;

            if (!PS2Symbol || !RenderState.Shadow)
                PrintChar(x, y, ThisChar);

            if (!PS2Symbol)
                x += (GetRenderedCharacterWidth(ThisChar) + RenderState.EdgeAmount) * RenderState.ScaleX;

            if (ThisChar == 0)
                x += RenderState.PixelsToAdd;

            if (*pBufferPosn != '\0' && PS2Symbol == FO_PS2_NONE)
                pBufferPosn++;

            if (PS2Symbol)
            {
                PS2Symbol = FO_PS2_NONE;
                Sprite[RenderState.Style].SetRenderState();
            }
        }
    }

    CSprite::FlushSpriteBuffer();

    CSprite2d::RenderVertexBuffer();

    pFontBufferPosn = fontBuffer;
}

void CFont::RenderString(float x, float y, GxtChar *pCharacterStart, GxtChar *pCharacterEnd, float PixelsToAdd)
{
    CRGBA ColourInUse = Details.Color;

    if (RenderState.Style != Details.Style)
    {
        RenderFontBuffer();
        RenderState.Style = Details.Style;
    }

    if (Details.DropAmount)
    {
        Details.Shadow = true;

        CRGBA colour = Details.Color;
        Int16 dropAmount = Details.DropAmount;

        Details.Color = Details.DropColor;
        Details.DropAmount = 0;

        if (Details.Slope != 0.0f)
        {
            Details.SlopeRefX += dropAmount * HUD_MULT_X;
            Details.SlopeRefY += dropAmount * HUD_MULT_Y;
        }

        RenderString(x + HUD_MULT_X * dropAmount, y + HUD_MULT_Y * dropAmount, pCharacterStart, pCharacterEnd,
                     PixelsToAdd);

        Details.Color = colour;
        Details.DropAmount = dropAmount;
        Details.Shadow = false;
    }
    else if (Details.EdgeAmount)
    {
        Details.Shadow = true;

        CRGBA colour = Details.Color;
        Int16 edgeAmount = Details.EdgeAmount;

        Details.Color = Details.DropColor;
        Details.EdgeAmount = 0;

        if (Details.Slope != 0.0f)
        {
            Details.SlopeRefX += edgeAmount * HUD_MULT_X;
            Details.SlopeRefY += edgeAmount * HUD_MULT_Y;
        }

        RenderString(x + HUD_MULT_X * edgeAmount, y - HUD_MULT_Y * edgeAmount, pCharacterStart, pCharacterEnd,
                     PixelsToAdd);
        RenderString(x - HUD_MULT_X * edgeAmount, y - HUD_MULT_Y * edgeAmount, pCharacterStart, pCharacterEnd,
                     PixelsToAdd);
        RenderString(x + HUD_MULT_X * edgeAmount, y + HUD_MULT_Y * edgeAmount, pCharacterStart, pCharacterEnd,
                     PixelsToAdd);
        RenderString(x - HUD_MULT_X * edgeAmount, y + HUD_MULT_Y * edgeAmount, pCharacterStart, pCharacterEnd,
                     PixelsToAdd);

        RenderString(x + HUD_MULT_X * edgeAmount, y, pCharacterStart, pCharacterEnd, PixelsToAdd);
        RenderString(x - HUD_MULT_X * edgeAmount, y, pCharacterStart, pCharacterEnd, PixelsToAdd);
        RenderString(x, y + HUD_MULT_Y * edgeAmount, pCharacterStart, pCharacterEnd, PixelsToAdd);
        RenderString(x, y - HUD_MULT_Y * edgeAmount, pCharacterStart, pCharacterEnd, PixelsToAdd);

        Details.Color = colour;
        Details.EdgeAmount = edgeAmount;
        Details.Shadow = false;
    }

    if (pFontBufferPosn >= &fontBuffer[512] - (pCharacterEnd - pCharacterStart + 26))
        RenderFontBuffer();

    CFontRenderState *pFontRenderState = (CFontRenderState *)pFontBufferPosn;
    pFontRenderState->x = x;
    pFontRenderState->y = y;
    pFontRenderState->ScaleX = Details.ScaleX;
    pFontRenderState->ScaleY = Details.ScaleY;
    pFontRenderState->Colour = Details.Color;
    pFontRenderState->PixelsToAdd = PixelsToAdd;
    pFontRenderState->Slope = Details.Slope;
    pFontRenderState->SlopeRefX = Details.SlopeRefX;
    pFontRenderState->SlopeRefY = Details.SlopeRefY;
    pFontRenderState->ExtraFont = Details.ExtraFont;
    pFontRenderState->Proportional = Details.Proportional;
    pFontRenderState->Style = Details.Style;
    pFontRenderState->Shadow = Details.Shadow;
    pFontRenderState->EdgeAmount = Details.EdgeSpace;

    pFontBufferPosn = (GxtChar *)((CFontRenderState *)pFontBufferPosn + 1);

    while (pCharacterStart < pCharacterEnd)
    {
        if (*pCharacterStart == '~')
        {
            CRGBA colour = Details.Color;
            const GxtChar *pTokenEnd = ParseToken(pCharacterStart, colour, RenderState.Shadow, NULL);

            if (!Details.Shadow && !PS2Symbol)
            {
                Details.Color.red = colour.red;
                Details.Color.green = colour.green;
                Details.Color.blue = colour.blue;
                ColourInUse = Details.Color;
            }

            PS2Symbol = FO_PS2_NONE;

            while (pCharacterStart != pTokenEnd)
                *pFontBufferPosn++ = *pCharacterStart++;
        }
        else
            *pFontBufferPosn++ = *pCharacterStart++;
    }

    *pFontBufferPosn++ = 0;

    while ((u_native)pFontBufferPosn & 3)
        pFontBufferPosn++;

    if (!Details.Shadow)
        Details.Color = ColourInUse;
}

void CFont::PrintStringFromBottom(float x, float Bottomy, GxtChar *pCharacters)
{
    Int16 NumberLines = GetNumberLines(x, Bottomy, pCharacters);

    Bottomy -= GetHeight(false) * NumberLines;

    if (Details.Slope != 0.0f)
        Bottomy -= Details.Slope * (Details.SlopeRefX - x) + Details.SlopeRefY;

    PrintString(x, Bottomy, pCharacters);
}

void CFont::PrintString(float x, float y, GxtChar *pCharacters)
{
    if (*pCharacters != '\0' && *pCharacters != '*')
    {
        if (Details.Background)
        {
            RenderState.Colour.red = Details.Color.red;
            RenderState.Colour.green = Details.Color.green;
            RenderState.Colour.blue = Details.Color.blue;

            CRect TextBox;
            GetTextRect(&TextBox, x, y, pCharacters);

            if (Details.BackgroundOutline)
            {
                TextBox.top -= 1.0f;
                TextBox.bottom += 1.0f;
                TextBox.left -= 1.0f;
                TextBox.right += 1.0f;

                FrontEndMenuManager.DrawWindow(TextBox, NULL, 0, Details.BGColor, false, true);
            }
            else
                CSprite2d::DrawRect(TextBox, Details.BGColor);

            Details.Background = false;
        }

        ProcessStringToDisplay(x, y, pCharacters);
    }
}

Int16 CFont::GetNumberLines(float x, float y, GxtChar *pCharacters)
{
    return ProcessCurrentString(false, x, y, pCharacters);
}

void CFont::ProcessStringToDisplay(float x, float y, GxtChar *pCharacters)
{
    ProcessCurrentString(true, x, y, pCharacters);
}

Int16 CFont::ProcessCurrentString(bool8 PrintTheString, float x, float y, GxtChar *NewStringChars)
{
    GxtChar *pNewStringChars = NewStringChars;
    GxtChar NewTempChars[400];
    bool8 FirstWord;
    Int16 NumberSpaces;
    float LastWordEndx;
    GxtChar *LineCharStart;
    float TempLengthTest;
    float TempCoorx;
    Int16 NumberLines;
    char PreviousColourTokenUsed = 0;

    CRGBA original_colour = Details.Color;

    float fCurrentX = 0.0f;
    if (!Details.Centre && !Details.RightJustify)
        fCurrentX = x;

    float fCurrentY = y;

    bool isAscii = true;
    if (Details.Style == FO_FONT_STYLE_JAPAN && (UsingJapaneseLanguage || UsingKoreanLanguage || UsingRussianLanguage))
        IsJapanese = containsNonAscii(NewStringChars, -1);

    LineCharStart = pNewStringChars;
    NumberLines = 0;
    NumberSpaces = 0;
    FirstWord = true;
    LastWordEndx = 0.0f;

    while (*pNewStringChars != '\0')
    {
        PS2Symbol = FO_PS2_NONE;

        float WordWidth = GetStringWidth(pNewStringChars, false, false);

        if (*pNewStringChars == '~')
        {
            CRGBA colour;
            pNewStringChars = ParseToken(pNewStringChars, colour, true, &PreviousColourTokenUsed);
        }

        if (!Details.Centre)
        {
            if (Details.RightJustify)
                TempLengthTest = x - Details.RightJustifyWrap;
            else
                TempLengthTest = Details.WrapEnd;
        }
        else
            TempLengthTest = Details.Centrex;

        if ((fCurrentX + WordWidth > TempLengthTest && !FirstWord && !IsPunctuation(*pNewStringChars)) || NewLine)
        {
            float PixelsToAdd = 0.0f;
            GxtChar *LastCharOfLine;

            if (PS2Symbol)
                pNewStringChars -= 3;

            LastCharOfLine = pNewStringChars;

            if (NewLine)
                LastCharOfLine -= 3;

            if (Details.Justify && !Details.Centre)
                PixelsToAdd = (Details.WrapEnd - LastWordEndx) / NumberSpaces;

            if (!Details.Centre)
            {
                TempCoorx = x;
                if (Details.RightJustify)
                {
                    fCurrentX -= GetCharacterSize(0, false);
                    TempCoorx = x - fCurrentX;
                }
            }
            else
                TempCoorx = x - fCurrentX * 0.5f;

            NumberLines++;
            if (PrintTheString)
                RenderString(TempCoorx, fCurrentY, LineCharStart, LastCharOfLine, PixelsToAdd);

            if (PreviousColourTokenUsed)
            {
                GxtChar NewTilda[10];
                sprintf(gString, "~%c~", PreviousColourTokenUsed);

                if (NewLine)
                    LastCharOfLine += 3;

                if (NewTempChars <= LastCharOfLine && &NewTempChars[400] > LastCharOfLine)
                {
                    AsciiToGxtChar(gString, NewTilda);
                    LastCharOfLine -= 3;
                    for (int i = 0; i < 3; i++)
                        LastCharOfLine[i] = NewTilda[i];
                }
                else
                {
                    AsciiToGxtChar(gString, NewTempChars);
                    GxtCharStrcat(NewTempChars, LastCharOfLine);
                    LastCharOfLine = NewTempChars;
                }
                pNewStringChars = LastCharOfLine;

                PreviousColourTokenUsed = 0;
            }

            LineCharStart = pNewStringChars;
            NewLine = false;

            fCurrentY += GetHeight(false);

            NumberSpaces = 0;
            FirstWord = true;
            LastWordEndx = 0.0f;

            if (Details.Centre || Details.RightJustify)
                fCurrentX = 0.0f;
            else
                fCurrentX = x;
        }
        else
        {
            pNewStringChars = GetNextSpace(pNewStringChars);
            fCurrentX += WordWidth;

            if (*pNewStringChars == '\0')
            {
                if (!Details.Centre)
                {
                    TempCoorx = x;
                    if (Details.RightJustify)
                        TempCoorx = x - fCurrentX;
                }
                else
                    TempCoorx = x - fCurrentX * 0.5f;

                NumberLines++;
                if (PrintTheString)
                    RenderString(TempCoorx, fCurrentY, LineCharStart, pNewStringChars, 0.0f);
            }
            else
            {
                if (!FirstWord)
                {
                    if (!UsingJapaneseLanguage || !IsJapanese || *pNewStringChars == ' ')
                        NumberSpaces++;
                }

                if (*pNewStringChars == '~')
                {
                }
                else if (UsingJapaneseLanguage && IsJapanese)
                {
                    if (*pNewStringChars == ' ')
                    {
                        fCurrentX += GetCharacterSize(*pNewStringChars - ' ', false);
                        pNewStringChars++;
                    }
                }
                else
                {
                    fCurrentX += GetCharacterSize(*pNewStringChars - ' ', false);
                    if (*pNewStringChars == ' ')
                        pNewStringChars++;
                }

                FirstWord = false;
                LastWordEndx = fCurrentX;
            }
        }

        if (PS2Symbol)
            PS2Symbol = FO_PS2_NONE;
    }

    if (PrintTheString)
        SetColor(original_colour);

    return NumberLines;
}

void CFont::GetTextRect(CRect *pRect, float x, float y, GxtChar *pCharacters)
{
    UInt8 NumberLines = GetNumberLines(x, y, pCharacters);

    if (Details.Centre)
    {
        pRect->left = x - (Details.Centrex * 0.5f + 4.0f);
        pRect->right = Details.Centrex * 0.5f + 4.0f + x;
    }
    else if (Details.RightJustify)
    {
        pRect->left = Details.RightJustifyWrap - 4.0f;
        pRect->right = x + 4.0f;
    }
    else
    {
        pRect->left = x - 4.0f;
        pRect->right = Details.WrapEnd + 4.0f;
    }

    pRect->top = y - 4.0f;
    // NumberLines first: arm64 converts it before GetHeight's inlined arithmetic (an IR reorder of the conversion
    // matches the original exactly; armv7 matches either way)
    pRect->bottom = y + NumberLines * GetHeight(false) + 4.0f;
}

inline GxtChar *skipToken(GxtChar *c)
{
    if (*c == '~')
    {
        c++;
        while (*c++ != '~')
            ;
    }
    return c;
}

float CFont::GetStringWidth(GxtChar *pCharacters, bool8 bIncludeSpaces, bool8 bUsingWithScriptValues, bool8 isAscii)
{
#ifdef SAMP_BUILD
    if (!pCharacters)
        return 0.0f;
#endif
    float width = 0.0f;
    GxtChar *end = GetNextSpace(pCharacters);

    while (pCharacters < end || (bIncludeSpaces && *pCharacters != '\0'))
    {
        pCharacters = skipToken(pCharacters);

        if (*pCharacters != '\0' && *pCharacters != '~')
        {
            width += GetCharacterSize(*pCharacters - ' ', false);
            pCharacters++;
        }
    }

    return width;
}

float CFont::GetStringWidth(GxtChar *pInCharacters, bool8 bIncludeSpaces, bool8 bUsingWithScriptValues)
{
#ifdef SAMP_BUILD
    if (!pInCharacters)
        return 0.0f;
#endif
    GxtChar *pCharacters = pInCharacters;
    bool isAscii = true;

    if (Details.Style == FO_FONT_STYLE_JAPAN && (UsingJapaneseLanguage || UsingKoreanLanguage || UsingRussianLanguage))
    {
        IsJapanese = containsNonAscii(pCharacters, -1);
        isAscii = !IsJapanese;
        if (!isAscii)
            return GetStringWidth(pCharacters, bIncludeSpaces, bUsingWithScriptValues, isAscii);
    }

    float Width = 0.0f;
    bool8 FoundTilda = false;
    bool8 FoundWord = false;
    GxtChar TempString[400];
    Int32 NewCharLoop;

    Int32 TotalLength = CMessages::GetGxtStringLength(pCharacters);
    if (TotalLength > 399)
        TotalLength = 399;

    for (NewCharLoop = 0; NewCharLoop < TotalLength; NewCharLoop++)
        TempString[NewCharLoop] = pCharacters[NewCharLoop];
    TempString[NewCharLoop] = 0;

    pCharacters = TempString;

    while ((*pCharacters != ' ' || bIncludeSpaces) && *pCharacters != '\0')
    {
        if (*pCharacters == '~')
        {
            if (!bIncludeSpaces && (FoundWord || FoundTilda))
                return Width;

            pCharacters++;
            if (*pCharacters == 'm')
            {
                Width += Details.ScaleY * 20.0f;
                FoundWord = true;
            }

            while (*pCharacters++ != '~')
                ;

            if (FoundWord || *pCharacters == '~')
                FoundTilda = true;
        }
        else
        {
            if (!bIncludeSpaces && *pCharacters == ' ' && FoundTilda)
                return Width;

            if (!bUsingWithScriptValues)
                Width += GetCharacterSize(*pCharacters - ' ', false);
            else
                Width += GetCharacterSizeFromScript(*pCharacters - ' ');

            pCharacters++;
            FoundWord = true;
        }
    }

    return Width;
}

// The original's DWARF records no inlined ComputeHeight here and its arithmetic has no line rows of its own (each
// branch's copy, merged when SimplifyCFG speculates both): the expression is written out in each branch. Calling
// ComputeHeight in each branch sinks the two calls before inlining and loads RenderState's ScaleY before Details' on
// arm64 (armv7 matches either way)
float CFont::GetHeight(bool UseRenderState)
{
    if (UseRenderState)
        return RenderState.ScaleY * 2.0f + RenderState.ScaleY * 32.0f / 2.0f;
    return Details.ScaleY * 2.0f + Details.ScaleY * 32.0f / 2.0f;
}

float CFont::ComputeHeight(float fHeight)
{
    return fHeight * 2.0f + fHeight * 32.0f / 2.0f;
}

GxtChar *CFont::GetNextSpace(GxtChar *pCharacters)
{
    bool isAscii = true;

    if (Details.Style == FO_FONT_STYLE_JAPAN && (UsingJapaneseLanguage || UsingKoreanLanguage || UsingRussianLanguage))
    {
        IsJapanese = containsNonAscii(pCharacters, -1);
        isAscii = !IsJapanese;
    }

    GxtChar *pTemp = pCharacters;

    if (isAscii)
    {
        while (*pTemp != '\0' && *pTemp != ' ' && *pTemp != '~')
            pTemp++;
    }
    else
    {
        if (*pTemp >= 0x80 && UsingJapaneseLanguage)
        {
            while (IsPunctuation(*++pTemp))
                ;
        }
        else
        {
            while (*pTemp == '~')
                pTemp = skipToken(pTemp);
            while (*pTemp != ' ' && *pTemp != '\0' && *pTemp < 0x80 && *pTemp != '~')
                pTemp++;
        }
    }

    return pTemp;
}

GxtChar *CFont::ParseToken(GxtChar *pCharacters, CRGBA &color, bool8 shadow, char *latest_token)
{
    pCharacters++;

    if (pCharacters[1] == '~')
    {
        switch (*pCharacters)
        {
        case 'R':
        case 'r':
            if (!shadow)
                color = HudColour.GetRGB(HUD_COLOUR_RED, color.alpha);
            if (latest_token)
                *latest_token = *pCharacters;
            break;
        case 'G':
        case 'g':
            if (!shadow)
                color = HudColour.GetRGB(HUD_COLOUR_GREEN, color.alpha);
            if (latest_token)
                *latest_token = *pCharacters;
            break;
        case 'B':
        case 'b':
            if (!shadow)
                color = HudColour.GetRGB(HUD_COLOUR_DARKBLUE, color.alpha);
            if (latest_token)
                *latest_token = *pCharacters;
            break;
        case 'F':
        case 'f':
            if (!shadow)
                color = HudColour.GetRGB(HUD_COLOUR_NEWBLUE, color.alpha);
            if (latest_token)
                *latest_token = *pCharacters;
            break;
        case 'W':
        case 'w':
            if (!shadow)
                color = HudColour.GetRGB(HUD_COLOUR_WHITE, color.alpha);
            if (latest_token)
                *latest_token = *pCharacters;
            break;
        case 'H':
        case 'h':
            if (!shadow)
            {
                uint32 r, g, b;
                if (color.red == 255 && color.green == 255 && color.blue == 255)
                {
                    r = 220;
                    g = 255;
                    b = 220;
                }
                else
                {
                    r = CMaths::Min(color.red * 1.5f, 255.0f);
                    g = CMaths::Min(color.green * 1.5f, 255.0f);
                    b = CMaths::Min(color.blue * 1.5f, 255.0f);
                }
                color = CRGBA(r, g, b, color.alpha);
            }
            if (latest_token)
                *latest_token = *pCharacters;
            break;
        case 'Y':
        case 'y':
            if (!shadow)
                color = HudColour.GetRGB(HUD_COLOUR_LIGHTYELLOW, color.alpha);
            if (latest_token)
                *latest_token = *pCharacters;
            break;
        case 'P':
        case 'p':
            if (!shadow)
                color = HudColour.GetRGB(HUD_COLOUR_PURPLE, color.alpha);
            if (latest_token)
                *latest_token = *pCharacters;
            break;
        case 'l':
            if (!shadow)
                color = HudColour.GetRGB(HUD_COLOUR_BLACK, color.alpha);
            if (latest_token)
                *latest_token = *pCharacters;
            break;
        case 'S':
        case 's':
            if (!shadow)
                color = HudColour.GetRGB(HUD_COLOUR_WHITE, color.alpha);
            if (latest_token)
                *latest_token = *pCharacters;
            break;
        case 'Q':
        case 'q':
            PS2Symbol = FO_PS2_SQUARE;
            break;
        case 'T':
        case 't':
            PS2Symbol = FO_PS2_TRIANGLE;
            break;
        case 'O':
        case 'o':
            PS2Symbol = FO_PS2_CIRCLE;
            break;
        case 'X':
        case 'x':
            PS2Symbol = FO_PS2_CROSS;
            break;
        case '<':
            PS2Symbol = FO_PS2_DPAD_LEFT;
            break;
        case '>':
            PS2Symbol = FO_PS2_DPAD_RIGHT;
            break;
        case 'U':
        case 'u':
            PS2Symbol = FO_PS2_DPAD_UP;
            break;
        case 'D':
        case 'd':
            PS2Symbol = FO_PS2_DPAD_DOWN;
            break;
        case 'K':
        case 'k':
            PS2Symbol = FO_PS2_L1;
            break;
        case 'M':
        case 'm':
            PS2Symbol = FO_PS2_L2;
            break;
        case 'A':
        case 'a':
            PS2Symbol = FO_PS2_L3;
            break;
        case 'J':
        case 'j':
            PS2Symbol = FO_PS2_R1;
            break;
        case 'V':
        case 'v':
            PS2Symbol = FO_PS2_R2;
            break;
        case 'C':
        case 'c':
            PS2Symbol = FO_PS2_R3;
            break;
        case 'N':
        case 'n':
            NewLine = true;
            break;
        }
    }

    while (*pCharacters++ != '~')
        ;

    return pCharacters;
}

void CFont::FilterOutTokensFromString(GxtChar *String)
{
    GxtChar buf[256];
    GxtCharStrcpy(buf, String);

    GxtChar *pCharacters = buf;

    int32 i = 0;

    while (true)
    {
        if (*pCharacters == '~')
        {
            do
                pCharacters++;
            while (*pCharacters != '~');
        }
        else if (*pCharacters == '\0')
            break;
        else
            String[i++] = *pCharacters;

        pCharacters++;
    }

    String[i] = 0;
}

GxtChar CFont::FindSubFontCharacter(GxtChar Character, uint8 subfont_type)
{
    if (subfont_type == SUBFONT_STANDARD)
    {
        if (Character == 26)
            return Character + 128;

        if (Character >= 8 && Character <= 9)
            return Character + 86;

        switch (Character)
        {
        case 7:
            return 206;
        case 1:
            return 208;
        case 4:
            return Character + 89;
        case 14:
            return 207;
        }
    }

    switch (Character)
    {
    case 31:
        return Character + 60;
    case 6:
        return subfont_type == SUBFONT_LETTERS_ONLY ? 206 : Character + 4;
    case 143:
        return 205;
    case 62:
        return subfont_type == SUBFONT_STANDARD ? 32 : 62;
    }

    if (Character >= 16 && Character <= 25)
        return Character + 128;
    if (Character >= 33 && Character <= 58)
        return Character + 122;
    if (Character >= 65 && Character <= 90)
        return Character + 90;
    if (Character >= 96 && Character <= 118)
        return Character + 85;
    if (Character >= 119 && Character <= 140)
        return Character + 62;
    if (Character >= 141 && Character <= 142)
        return 204;

    return Character;
}

GxtChar CFont::character_code(UInt8 a)
{
    GxtChar c;
    if (a < 128)
        c = a;
    else
        c = foreign_table[a - 128];
    return c;
}

void CFont::SetScale(float fHeight)
{
    Details.ScaleX = fHeight * 0.54f;
    Details.ScaleY = fHeight;
}

void CFont::SetSlantRefPoint(float x, float y)
{
    Details.SlopeRefX = x;
    Details.SlopeRefY = y;
}

void CFont::SetSlant(float angle)
{
    Details.Slope = angle;
}

void CFont::SetColor(CRGBA Color)
{
    Details.Color = Color;

    if (Details.AlphaFade < 255.0f)
    {
        float Temp = Details.Color.alpha;
        Temp = Details.AlphaFade * Temp;
        Temp /= 255.0f;
        Details.Color.alpha = Temp;
    }
}

void CFont::SetFontStyle(uint8 NewStyle)
{
    bool UseMetFont = UsingJapaneseLanguage || UsingKoreanLanguage || UsingRussianLanguage;

    if (UseMetFont)
    {
        switch (NewStyle)
        {
        case FO_FONT_STYLE_JAPAN_BANK:
            Details.Style = FO_FONT_STYLE_BANK;
            Details.ExtraFont = SUBFONT_NOT_USED;
            break;
        case FO_FONT_STYLE_HEADING_JAPAN:
            Details.Style = FO_FONT_STYLE_STANDARD;
            Details.ExtraFont = SUBFONT_STANDARD;
            break;
        case FO_FONT_STYLE_STANDARD_JAPAN:
            Details.Style = FO_FONT_STYLE_STANDARD;
            Details.ExtraFont = SUBFONT_NOT_USED;
            break;
        default:
            Details.Style = FO_FONT_STYLE_JAPAN;
            Details.ExtraFont = SUBFONT_NOT_USED;
            break;
        }
    }
    else
    {
        switch (NewStyle)
        {
        case FO_FONT_STYLE_HEADING:
            Details.Style = FO_FONT_STYLE_STANDARD;
            Details.ExtraFont = SUBFONT_STANDARD;
            break;
        case FO_FONT_STYLE_SPACEAGE:
            Details.Style = FO_FONT_STYLE_BANK;
            Details.ExtraFont = SUBFONT_LETTERS_ONLY;
            break;
        case FO_FONT_STYLE_JAPAN_BANK:
            Details.Style = FO_FONT_STYLE_BANK;
            Details.ExtraFont = SUBFONT_NOT_USED;
            break;
        case FO_FONT_STYLE_HEADING_JAPAN:
            Details.Style = FO_FONT_STYLE_STANDARD;
            Details.ExtraFont = SUBFONT_STANDARD;
            break;
        case FO_FONT_STYLE_STANDARD_JAPAN:
            Details.Style = FO_FONT_STYLE_STANDARD;
            Details.ExtraFont = SUBFONT_NOT_USED;
            break;
        default:
            Details.Style = NewStyle;
            Details.ExtraFont = SUBFONT_NOT_USED;
            break;
        }
    }
}

void CFont::SetWrapx(float x)
{
    Details.WrapEnd = x;
}

void CFont::SetCentreSize(float x)
{
    Details.Centrex = x;
}

void CFont::SetRightJustifyWrap(float Wrap)
{
    Details.RightJustifyWrap = Wrap;
}

void CFont::SetAlphaFade(float Alpha)
{
    Details.AlphaFade = Alpha;
}

void CFont::SetDropColor(CRGBA Color)
{
    Details.DropColor = Color;

    if (Details.AlphaFade < 255.0f)
    {
        float Temp = Details.Color.alpha;
        Temp = Details.AlphaFade * Temp;
        Temp /= 255.0f;
        Details.DropColor.alpha = Temp;
    }
}

void CFont::SetDropShadowPosition(int8 Amount)
{
    Details.EdgeAmount = 0;
    Details.EdgeSpace = 0;
    Details.DropAmount = Amount;
}

void CFont::SetEdge(int8 Amount)
{
    if (UsingJapaneseLanguage && Amount > 1)
        Amount = 1;

    Details.DropAmount = 0;
    Details.EdgeAmount = Amount;
    Details.EdgeSpace = Amount;
}

void CFont::SetProportional(bool8 prop)
{
    Details.Proportional = prop;
}

void CFont::SetBackground(bool8 bground, bool8 outline)
{
    Details.Background = bground;
    Details.BackgroundOutline = outline;
}

void CFont::SetBackgroundColor(CRGBA Color)
{
    Details.BGColor = Color;
}

void CFont::SetJustify(bool8 justify)
{
    Details.Justify = justify;
}

void CFont::SetOrientation(uint8 orientation)
{
    switch (orientation)
    {
    case FO_CENTRE:
        Details.Centre = true;
        Details.RightJustify = false;
        break;
    case FO_LEFT:
        Details.Centre = false;
        Details.RightJustify = false;
        break;
    case FO_RIGHT:
        Details.Centre = false;
        Details.RightJustify = true;
        break;
    }
}

GxtChar CFont::RemapCharacterWithoutGraphic(GxtChar Character)
{
    if (Character == 145)
        Character = 64;
    else if (Character > 155)
        Character = 0;
    return Character;
}
