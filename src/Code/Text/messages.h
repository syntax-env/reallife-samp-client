// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../Core/dma.h"
#include <stddef.h>

#define NUM_PREVIOUS_BRIEFS 20  // name ours, not the original's (unconfirmed)

class CQueuedMessage
{
public:
    char TextLabel[8];
    GxtChar *pMessage;
    UInt16 Colour;
    UInt32 Duration;
    UInt32 WhenStarted;
    Int32 NumberToInsert;
    Int32 NumberToInsert2;
    Int32 NumberToInsert3;
    Int32 NumberToInsert4;
    Int32 NumberToInsert5;
    Int32 NumberToInsert6;
    GxtChar *pShortMessage;
    Bool8 bAddToPreviousBriefs;
};

class CPreviousMessage
{
public:
    char TextLabel[8];
    GxtChar *pMessage;
    Int32 NumberToInsert;
    Int32 NumberToInsert2;
    Int32 NumberToInsert3;
    Int32 NumberToInsert4;
    Int32 NumberToInsert5;
    Int32 NumberToInsert6;
    GxtChar *pShortMessage;

    CPreviousMessage()
    {
        pMessage = NULL;
        NumberToInsert = NumberToInsert2 = NumberToInsert3 = NumberToInsert4 = NumberToInsert5 = NumberToInsert6 = -1;
        pShortMessage = NULL;
    }
};

// the rows CHud draws big messages in (CMessages's Row)
enum
{
    BIG_MESSAGE_COMPLETE,
    BIG_MESSAGE_TITLE,
    BIG_MESSAGE_WASTED,
    BIG_MESSAGE_4,
    BIG_MESSAGE_5,
    BIG_MESSAGE_6,
    BIG_MESSAGE_7,
    BIG_MESSAGE_8,
    NUM_BIG_MESSAGE_ROWS,
};

class CMessages
{
public:
    enum
    {
        MAX_NUM_BRIEF_MESSAGES = 8
    };
    enum
    {
        MAX_NUM_BIG_MESSAGES = 4
    };

    static CQueuedMessage BIGMessages[NUM_BIG_MESSAGE_ROWS][MAX_NUM_BIG_MESSAGES];
    static CQueuedMessage BriefMessages[MAX_NUM_BRIEF_MESSAGES];
    static CPreviousMessage PreviousBriefs[NUM_PREVIOUS_BRIEFS];

    static void Init();
    static UInt16 GetGxtStringLength(GxtChar *pGxtString);
    static void GxtStringCopy(GxtChar *pDest, GxtChar *pSource, UInt16 MaxLength);
    static Bool8 GxtStringCompare(GxtChar *pGxtString1, GxtChar *pGxtString2, UInt16 NumOfCharsToCompare);
    static void Process();
    static void Display(Bool8 bBeforeFade);
    static Int16 CutString(Int16 CharNum, char *pInString, char **ppCutStrings);
    static void AddMessage(const char *Label, GxtChar *pText, UInt32 Duration, UInt16 Colour, bool bAddToPrevBriefs);
    static void AddMessageJumpQ(const char *Label, GxtChar *pText, UInt32 Duration, UInt16 Colour,
                                bool bAddToPrevBriefs);
    static void ClearMessages(bool8 bIgnoreMissionTitle);
    static void ClearSmallMessagesOnly();
    static void AddBigMessage(GxtChar *pText, UInt32 Duration, UInt16 Row);
    static void AddBigMessageQ(GxtChar *pText, UInt32 Duration, UInt16 Row);
    static void AddToPreviousBriefArray(const char *Label, GxtChar *pText, Int32 NumToInsert, Int32 NumToInsert2,
                                        Int32 NumToInsert3, Int32 NumToInsert4, Int32 NumToInsert5, Int32 NumToInsert6,
                                        GxtChar *pShortText);
    static void ClearPreviousBriefArray();
    static void ReloadPreviousBriefArray();
    static void InsertNumberInString(GxtChar *pOriginalString, Int32 NumberToInsert, Int32 NumberToInsert2,
                                     Int32 NumberToInsert3, Int32 NumberToInsert4, Int32 NumberToInsert5,
                                     Int32 NumberToInsert6, GxtChar *pNewString);
    static void InsertStringInString(GxtChar *pBigString, GxtChar *pSmallString);
    static void AddMessageWithNumber(const char *Label, GxtChar *pText, UInt32 Duration, UInt16 Colour,
                                     Int32 NumToInsert, Int32 NumToInsert2, Int32 NumToInsert3, Int32 NumToInsert4,
                                     Int32 NumToInsert5, Int32 NumToInsert6, bool bAddToPrevBriefs);
    static void AddMessageJumpQWithNumber(GxtChar *pText, UInt32 Duration, UInt16 Colour, Int32 NumToInsert,
                                          Int32 NumToInsert2, Int32 NumToInsert3, Int32 NumToInsert4,
                                          Int32 NumToInsert5, Int32 NumToInsert6, bool bAddToPrevBriefs);
    static void AddBigMessageWithNumber(GxtChar *pText, UInt32 Duration, UInt16 Row, Int32 NumToInsert,
                                        Int32 NumToInsert2, Int32 NumToInsert3, Int32 NumToInsert4, Int32 NumToInsert5,
                                        Int32 NumToInsert6);
    static void AddBigMessageWithNumberQ(GxtChar *pText, UInt32 Duration, UInt16 Row, Int32 NumToInsert,
                                         Int32 NumToInsert2, Int32 NumToInsert3, Int32 NumToInsert4, Int32 NumToInsert5,
                                         Int32 NumToInsert6);
    static void AddMessageWithString(GxtChar *pText, UInt32 Duration, UInt16 Colour, GxtChar *pShortText,
                                     bool bAddToPrevBriefs);
    static void AddMessageJumpQWithString(GxtChar *pText, UInt32 Duration, UInt16 Colour, GxtChar *pShortText,
                                          bool bAddToPrevBriefs);
    static void ClearThisPrint(GxtChar *pText);
    static void ClearThisBigPrint(GxtChar *pText);
    static void ClearThisBigPrintNow(UInt32 Row);
    static void ClearAllMessagesDisplayedByGame(bool8 bIgnoreMissionTitle);
};
