#include "messages.h"
#include "text.h"
#include "../Control/script.h"
#include "../Core/Timer.h"
#include "../FrontEnd/hud.h"
#include "../Renderer/font.h"
#include <stdio.h>
#include <string.h>

extern "C" bool SkipBriefsClear;
extern "C" float BigMessageInUse[NUM_BIG_MESSAGE_ROWS];

UInt32 TextColourTable[7] = {0xffb0b0b0, 0xffff0000, 0xff00ff00, 0xff3979a0, 0xffff00ff, 0xffffff00, 0xff000000};
UInt32 BrightTextColourTable[7] = {0xffffffff, 0xffff8080, 0xff80ff80, 0xff8080ff, 0xffff80ff, 0xffffff80, 0xff808080};

// BIGMessages: a queue of up to 4 big messages for each of the HUD's 8 rows, the first one shown; BriefMessages: the
// queue of subtitles, the first one shown; PreviousBriefs: the briefs shown, newest first
CQueuedMessage CMessages::BIGMessages[NUM_BIG_MESSAGE_ROWS][MAX_NUM_BIG_MESSAGES];
CQueuedMessage CMessages::BriefMessages[MAX_NUM_BRIEF_MESSAGES];
CPreviousMessage CMessages::PreviousBriefs[NUM_PREVIOUS_BRIEFS];

void CMessages::Init()
{
    Int16 C, Counter2;

    for (C = 0; C < NUM_BIG_MESSAGE_ROWS; C++)
    {
        for (Counter2 = 0; Counter2 < MAX_NUM_BIG_MESSAGES; Counter2++)
        {
            BIGMessages[C][Counter2].pMessage = NULL;
            BIGMessages[C][Counter2].pShortMessage = NULL;
        }
    }

    for (C = 0; C < MAX_NUM_BRIEF_MESSAGES; C++)
    {
        BriefMessages[C].pMessage = NULL;
        BriefMessages[C].pShortMessage = NULL;
    }

    ClearPreviousBriefArray();
}

UInt16 CMessages::GetGxtStringLength(GxtChar *pGxtString)
{
    GxtChar *pCurrChar = pGxtString;
    UInt16 StringLength = 0;

    while (*pCurrChar != 0)
    {
        pCurrChar++;
        StringLength++;
    }

    return StringLength;
}

void CMessages::GxtStringCopy(GxtChar *pDest, GxtChar *pSource, UInt16 MaxLength)
{
    UInt16 loop = 0;

    if (pSource == NULL)
    {
        while (loop < MaxLength - 1)
        {
            pDest[loop] = 0;
            loop++;
        }
    }
    else
    {
        while (loop < MaxLength - 1 && pSource[loop] != 0)
        {
            pDest[loop] = pSource[loop];
            loop++;
        }
    }

    pDest[loop] = 0;
}

Bool8 CMessages::GxtStringCompare(GxtChar *pGxtString1, GxtChar *pGxtString2, UInt16 NumOfCharsToCompare)
{
    UInt16 loop;
    UInt16 FirstLength, SecondLength;

    FirstLength = GetGxtStringLength(pGxtString1);
    SecondLength = GetGxtStringLength(pGxtString2);

    if (FirstLength != SecondLength && (FirstLength < NumOfCharsToCompare || SecondLength < NumOfCharsToCompare))
        return false;

    loop = 0;
    while (pGxtString1[loop] != 0 && loop < NumOfCharsToCompare)
    {
        if (pGxtString1[loop] != pGxtString2[loop])
            return false;

        loop++;
    }

    return true;
}

// When a queue's shown message expires, the rest of the queue moves up and the next one starts (a brief going on
// screen is added to the previous briefs then if it asked for that)
void CMessages::Process()
{
    Int16 CopyIndex;
    UInt16 BigMessageRow;

    for (BigMessageRow = 0; BigMessageRow < NUM_BIG_MESSAGE_ROWS; BigMessageRow++)
    {
        if (BIGMessages[BigMessageRow][0].pMessage != NULL)
        {
            if (CTimer::GetTimeInMilliseconds() >
                BIGMessages[BigMessageRow][0].WhenStarted + BIGMessages[BigMessageRow][0].Duration)
            {
                BIGMessages[BigMessageRow][0].pMessage = NULL;

                CopyIndex = 0;
                while (CopyIndex < MAX_NUM_BIG_MESSAGES - 1 &&
                       BIGMessages[BigMessageRow][CopyIndex + 1].pMessage != NULL)
                {
                    BIGMessages[BigMessageRow][CopyIndex] = BIGMessages[BigMessageRow][CopyIndex + 1];
                    CopyIndex++;
                }

                BIGMessages[BigMessageRow][CopyIndex].pMessage = NULL;

                BIGMessages[BigMessageRow][0].WhenStarted = CTimer::GetTimeInMilliseconds();
            }
        }
    }

    if (BriefMessages[0].pMessage != NULL)
    {
        if (CTimer::GetTimeInMilliseconds() > BriefMessages[0].WhenStarted + BriefMessages[0].Duration)
        {
            BriefMessages[0].pMessage = NULL;

            CopyIndex = 0;
            while (CopyIndex < MAX_NUM_BRIEF_MESSAGES - 1 && BriefMessages[CopyIndex + 1].pMessage != NULL)
            {
                BriefMessages[CopyIndex] = BriefMessages[CopyIndex + 1];
                CopyIndex++;
            }

            BriefMessages[CopyIndex].pMessage = NULL;

            BriefMessages[0].WhenStarted = CTimer::GetTimeInMilliseconds();

            if (BriefMessages[0].pMessage != NULL && BriefMessages[0].bAddToPreviousBriefs)
            {
                AddToPreviousBriefArray(BriefMessages[0].TextLabel, BriefMessages[0].pMessage,
                                        BriefMessages[0].NumberToInsert, BriefMessages[0].NumberToInsert2,
                                        BriefMessages[0].NumberToInsert3, BriefMessages[0].NumberToInsert4,
                                        BriefMessages[0].NumberToInsert5, BriefMessages[0].NumberToInsert6,
                                        BriefMessages[0].pShortMessage);
            }
        }
    }
}

void CMessages::Display(Bool8 bBeforeFade)
{
    UInt16 BigMessageRow;
    GxtChar StringToDisplay[400];

    if (bBeforeFade)
    {
        for (BigMessageRow = 0; BigMessageRow < NUM_BIG_MESSAGE_ROWS; BigMessageRow++)
        {
            InsertNumberInString(
                BIGMessages[BigMessageRow][0].pMessage, BIGMessages[BigMessageRow][0].NumberToInsert,
                BIGMessages[BigMessageRow][0].NumberToInsert2, BIGMessages[BigMessageRow][0].NumberToInsert3,
                BIGMessages[BigMessageRow][0].NumberToInsert4, BIGMessages[BigMessageRow][0].NumberToInsert5,
                BIGMessages[BigMessageRow][0].NumberToInsert6, StringToDisplay);

            InsertStringInString(StringToDisplay, BIGMessages[BigMessageRow][0].pShortMessage);
            CHud::SetBigMessage(StringToDisplay, BigMessageRow);
        }
    }

    if (CTheScripts::bDrawSubtitlesBeforeFade == bBeforeFade)
    {
        InsertNumberInString(BriefMessages[0].pMessage, BriefMessages[0].NumberToInsert,
                             BriefMessages[0].NumberToInsert2, BriefMessages[0].NumberToInsert3,
                             BriefMessages[0].NumberToInsert4, BriefMessages[0].NumberToInsert5,
                             BriefMessages[0].NumberToInsert6, StringToDisplay);

        InsertStringInString(StringToDisplay, BriefMessages[0].pShortMessage);

        CHud::SetMessage(StringToDisplay);
    }
}

// Cut a string into up to 8 lines of at most CharNum characters at the spaces (written over with terminators),
// pointing ppCutStrings at each; returns their number
Int16 CMessages::CutString(Int16 CharNum, char *pInString, char **ppCutStrings)
{
    Int16 NumStrings = 0;
    Int16 Pos, TotalLength;

    TotalLength = strlen(pInString);
    Pos = 0;

    while (Pos < TotalLength && NumStrings < 8)
    {
        ppCutStrings[NumStrings] = &pInString[Pos];
        NumStrings++;

        if (Pos + CharNum < TotalLength)
        {
            Pos += CharNum;
            while (pInString[Pos] != ' ')
            {
                Pos--;
            }

            pInString[Pos] = 0;
            Pos++;
        }
        else
        {
            Pos = TotalLength;
        }
    }

    return NumStrings;
}

void CMessages::AddMessage(const char *Label, GxtChar *pText, UInt32 Duration, UInt16 Colour, bool bAddToPrevBriefs)
{
    Int16 Index;
    UInt16 StringLength;
    GxtChar TestString[800];

    Index = 0;
    while (Index < MAX_NUM_BRIEF_MESSAGES && BriefMessages[Index].pMessage != NULL)
        Index++;

    if (Index < MAX_NUM_BRIEF_MESSAGES)
    {
        if (Label)
            strncpy(BriefMessages[Index].TextLabel, Label, 8);
        else
            BriefMessages[Index].TextLabel[0] = 0;
        BriefMessages[Index].TextLabel[7] = 0;
        BriefMessages[Index].pMessage = pText;
        BriefMessages[Index].Colour = Colour;
        BriefMessages[Index].Duration = Duration;
        BriefMessages[Index].WhenStarted = CTimer::GetTimeInMilliseconds();
        BriefMessages[Index].NumberToInsert = -1;
        BriefMessages[Index].NumberToInsert2 = -1;
        BriefMessages[Index].NumberToInsert3 = -1;
        BriefMessages[Index].NumberToInsert4 = -1;
        BriefMessages[Index].NumberToInsert5 = -1;
        BriefMessages[Index].NumberToInsert6 = -1;
        BriefMessages[Index].pShortMessage = NULL;
        BriefMessages[Index].bAddToPreviousBriefs = bAddToPrevBriefs;

        if (Index == 0 && bAddToPrevBriefs)
        {
            AddToPreviousBriefArray(
                BriefMessages[0].TextLabel, BriefMessages[0].pMessage, BriefMessages[0].NumberToInsert,
                BriefMessages[0].NumberToInsert2, BriefMessages[0].NumberToInsert3, BriefMessages[0].NumberToInsert4,
                BriefMessages[0].NumberToInsert5, BriefMessages[0].NumberToInsert6, BriefMessages[0].pShortMessage);
        }
    }
}

// The JumpQ versions replace the message on screen instead of queueing behind it
void CMessages::AddMessageJumpQ(const char *Label, GxtChar *pText, UInt32 Duration, UInt16 Colour,
                                bool bAddToPrevBriefs)
{
    UInt16 StringLength;
    GxtChar TestString[800];

    if (Label)
        strncpy(BriefMessages[0].TextLabel, Label, 8);
    else
        BriefMessages[0].TextLabel[0] = 0;
    BriefMessages[0].TextLabel[7] = 0;
    BriefMessages[0].pMessage = pText;
    BriefMessages[0].Colour = Colour;
    BriefMessages[0].Duration = Duration;
    BriefMessages[0].WhenStarted = CTimer::GetTimeInMilliseconds();
    BriefMessages[0].NumberToInsert = -1;
    BriefMessages[0].NumberToInsert2 = -1;
    BriefMessages[0].NumberToInsert3 = -1;
    BriefMessages[0].NumberToInsert4 = -1;
    BriefMessages[0].NumberToInsert5 = -1;
    BriefMessages[0].NumberToInsert6 = -1;
    BriefMessages[0].pShortMessage = NULL;
    BriefMessages[0].bAddToPreviousBriefs = bAddToPrevBriefs;

    if (bAddToPrevBriefs)
    {
        AddToPreviousBriefArray(BriefMessages[0].TextLabel, pText, -1, -1, -1, -1, -1, -1, NULL);
    }
}

void CMessages::ClearMessages(bool8 bIgnoreMissionTitle)
{
    Int16 C, Counter2;

    for (C = 0; C < NUM_BIG_MESSAGE_ROWS; C++)
    {
        // rows 1 and 4 hold the mission title, kept when bIgnoreMissionTitle (CHud::GetRidOfAllHudMessages does the
        // same)
        if (!bIgnoreMissionTitle || (C != BIG_MESSAGE_TITLE && C != BIG_MESSAGE_5))
        {
            for (Counter2 = 0; Counter2 < MAX_NUM_BIG_MESSAGES; Counter2++)
            {
                BIGMessages[C][Counter2].pMessage = NULL;
                BIGMessages[C][Counter2].pShortMessage = NULL;
            }
        }
    }

    for (C = 0; C < MAX_NUM_BRIEF_MESSAGES; C++)
    {
        BriefMessages[C].pMessage = NULL;
        BriefMessages[C].pShortMessage = NULL;
    }
}

void CMessages::ClearSmallMessagesOnly()
{
    Int16 C;
    for (C = 0; C < MAX_NUM_BRIEF_MESSAGES; C++)
    {
        BriefMessages[C].pMessage = NULL;
        BriefMessages[C].pShortMessage = NULL;
    }
}

void CMessages::AddBigMessage(GxtChar *pText, UInt32 Duration, UInt16 Row)
{
    UInt16 StringLength;
    GxtChar TestString[800];

    BIGMessages[Row][0].pMessage = pText;
    BIGMessages[Row][0].Colour = 0;
    BIGMessages[Row][0].Duration = Duration;
    BIGMessages[Row][0].WhenStarted = CTimer::GetTimeInMilliseconds();
    BIGMessages[Row][0].NumberToInsert = -1;
    BIGMessages[Row][0].NumberToInsert2 = -1;
    BIGMessages[Row][0].NumberToInsert3 = -1;
    BIGMessages[Row][0].NumberToInsert4 = -1;
    BIGMessages[Row][0].NumberToInsert5 = -1;
    BIGMessages[Row][0].NumberToInsert6 = -1;
    BIGMessages[Row][0].pShortMessage = NULL;
}

void CMessages::AddBigMessageQ(GxtChar *pText, UInt32 Duration, UInt16 Row)
{
    Int16 Index;
    UInt16 StringLength;
    GxtChar TestString[800];

    Index = 0;
    while (Index < MAX_NUM_BIG_MESSAGES && BIGMessages[Row][Index].pMessage != NULL)
        Index++;

    if (Index < MAX_NUM_BIG_MESSAGES)
    {
        BIGMessages[Row][Index].pMessage = pText;
        BIGMessages[Row][Index].Colour = 0;
        BIGMessages[Row][Index].Duration = Duration;
        BIGMessages[Row][Index].WhenStarted = CTimer::GetTimeInMilliseconds();
        BIGMessages[Row][Index].NumberToInsert = -1;
        BIGMessages[Row][Index].NumberToInsert2 = -1;
        BIGMessages[Row][Index].NumberToInsert3 = -1;
        BIGMessages[Row][Index].NumberToInsert4 = -1;
        BIGMessages[Row][Index].NumberToInsert5 = -1;
        BIGMessages[Row][Index].NumberToInsert6 = -1;
        BIGMessages[Row][Index].pShortMessage = NULL;
    }
}

// Push a brief onto the front of PreviousBriefs (the oldest drops off the end once it's full), unless the same text
// with the same numbers and string is already there
void CMessages::AddToPreviousBriefArray(const char *Label, GxtChar *pText, Int32 NumToInsert, Int32 NumToInsert2,
                                        Int32 NumToInsert3, Int32 NumToInsert4, Int32 NumToInsert5, Int32 NumToInsert6,
                                        GxtChar *pShortText)
{
    UInt16 NumberOfPreviousBriefs = 0;
    Int16 copy_loop;

    while (NumberOfPreviousBriefs < NUM_PREVIOUS_BRIEFS && PreviousBriefs[NumberOfPreviousBriefs].pMessage != NULL)
    {
        if (PreviousBriefs[NumberOfPreviousBriefs].NumberToInsert == NumToInsert &&
            PreviousBriefs[NumberOfPreviousBriefs].NumberToInsert2 == NumToInsert2 &&
            PreviousBriefs[NumberOfPreviousBriefs].NumberToInsert3 == NumToInsert3 &&
            PreviousBriefs[NumberOfPreviousBriefs].NumberToInsert4 == NumToInsert4 &&
            PreviousBriefs[NumberOfPreviousBriefs].NumberToInsert5 == NumToInsert5 &&
            PreviousBriefs[NumberOfPreviousBriefs].NumberToInsert6 == NumToInsert6 &&
            PreviousBriefs[NumberOfPreviousBriefs].pMessage == pText &&
            PreviousBriefs[NumberOfPreviousBriefs].pShortMessage == pShortText)
        {
            return;
        }

        NumberOfPreviousBriefs++;
    }

    if (NumberOfPreviousBriefs > 0)
    {
        copy_loop = (NumberOfPreviousBriefs - 1);
        if (copy_loop == 19)
            copy_loop = 18;

        for (; copy_loop >= 0; copy_loop--)
        {
            PreviousBriefs[copy_loop + 1] = PreviousBriefs[copy_loop];
        }
    }

    if (Label)
        strncpy(PreviousBriefs[0].TextLabel, Label, 8);
    else
        PreviousBriefs[0].TextLabel[0] = 0;
    PreviousBriefs[0].TextLabel[7] = 0;
    PreviousBriefs[0].pMessage = pText;
    PreviousBriefs[0].NumberToInsert = NumToInsert;
    PreviousBriefs[0].NumberToInsert2 = NumToInsert2;
    PreviousBriefs[0].NumberToInsert3 = NumToInsert3;
    PreviousBriefs[0].NumberToInsert4 = NumToInsert4;
    PreviousBriefs[0].NumberToInsert5 = NumToInsert5;
    PreviousBriefs[0].NumberToInsert6 = NumToInsert6;
    PreviousBriefs[0].pShortMessage = pShortText;
}

void CMessages::ClearPreviousBriefArray()
{
    Int16 C;
    for (C = 0; C < NUM_PREVIOUS_BRIEFS; C++)
    {
        if (!SkipBriefsClear)
            PreviousBriefs[C].TextLabel[0] = 0;
        PreviousBriefs[C].pMessage = NULL;
        PreviousBriefs[C].pShortMessage = NULL;
    }
}

// After a load (GenericGameStorage) the briefs' text pointers are stale: look them up again by label
void CMessages::ReloadPreviousBriefArray()
{
    Int16 C;
    for (C = 0; C < NUM_PREVIOUS_BRIEFS; C++)
    {
        if (PreviousBriefs[C].TextLabel[0] != 0)
        {
            PreviousBriefs[C].pMessage = TheText.Get(PreviousBriefs[C].TextLabel);
            PreviousBriefs[C].pShortMessage = NULL;
        }
    }
}

// Copy pOriginalString to pNewString with each ~1~ replaced by the next number, in order (up to six)
void CMessages::InsertNumberInString(GxtChar *pOriginalString, Int32 NumberToInsert, Int32 NumberToInsert2,
                                     Int32 NumberToInsert3, Int32 NumberToInsert4, Int32 NumberToInsert5,
                                     Int32 NumberToInsert6, GxtChar *pNewString)
{
    char NumberAsAsciiString[10];
    GxtChar NumberAsGxtString[10];
    UInt32 NumberStringLength, OriginalStringLength, UpdatedStringLength;
    UInt32 CharLoop, NewCharLoop, NumberCharLoop;
    GxtChar *pCurrChar;
    UInt8 NumberOfNumbersInserted;

    if (pOriginalString == NULL)
    {
        pNewString[0] = 0;
        return;
    }

    sprintf(NumberAsAsciiString, "%d", NumberToInsert);
    NumberStringLength = strlen(NumberAsAsciiString);
    AsciiToGxtChar(NumberAsAsciiString, NumberAsGxtString);

    pCurrChar = pOriginalString;
    OriginalStringLength = 0;
    while (*pCurrChar != 0)
    {
        pCurrChar++;
        OriginalStringLength++;
    }

    UpdatedStringLength = OriginalStringLength;

    NumberOfNumbersInserted = 0;
    NewCharLoop = 0;
    CharLoop = 0;
    while (CharLoop < UpdatedStringLength)
    {
        if (pOriginalString[CharLoop] == '~' && pOriginalString[CharLoop + 1] == '1' &&
            pOriginalString[CharLoop + 2] == '~')
        {
            CharLoop += 3;
            for (NumberCharLoop = 0; NumberCharLoop < NumberStringLength; NumberCharLoop++)
            {
                pNewString[NewCharLoop++] = NumberAsGxtString[NumberCharLoop];
            }

            NumberOfNumbersInserted++;

            switch (NumberOfNumbersInserted)
            {
            case 1:
                sprintf(NumberAsAsciiString, "%d", NumberToInsert2);
                break;
            case 2:
                sprintf(NumberAsAsciiString, "%d", NumberToInsert3);
                break;
            case 3:
                sprintf(NumberAsAsciiString, "%d", NumberToInsert4);
                break;
            case 4:
                sprintf(NumberAsAsciiString, "%d", NumberToInsert5);
                break;
            case 5:
                sprintf(NumberAsAsciiString, "%d", NumberToInsert6);
                break;
            }

            NumberStringLength = strlen(NumberAsAsciiString);
            AsciiToGxtChar(NumberAsAsciiString, NumberAsGxtString);
        }
        else
        {
            pNewString[NewCharLoop++] = pOriginalString[CharLoop++];
        }
    }

    pNewString[NewCharLoop] = 0;
}

// Replace each ~a~ in pBigString with pSmallString, in place (pBigString holds 400 characters, zero-filled after the
// result); a NULL or -1 pSmallString leaves it as it is
void CMessages::InsertStringInString(GxtChar *pBigString, GxtChar *pSmallString)
{
    GxtChar TotalString[400];
    UInt8 NumberOfSubstringsInserted;
    UInt16 BigStringLength, SmallStringLength, TotalLength;
    UInt16 CharLoop, NewCharLoop, SmallStringCharLoop;
    GxtChar *pCurrChar;

    if ((pBigString == NULL) || (pSmallString == NULL) || (pSmallString == (GxtChar *)-1))
        return;

    pCurrChar = pBigString;
    BigStringLength = 0;
    while (*pCurrChar != 0)
    {
        pCurrChar++;
        BigStringLength++;
    }

    pCurrChar = pSmallString;
    SmallStringLength = 0;
    while (*pCurrChar != 0)
    {
        pCurrChar++;
        SmallStringLength++;
    }

    TotalLength = (BigStringLength + SmallStringLength);

    NumberOfSubstringsInserted = 0;
    NewCharLoop = 0;
    CharLoop = 0;
    while (NewCharLoop < TotalLength)
    {
        if (pBigString[CharLoop] == '~' && pBigString[CharLoop + 1] == 'a' && pBigString[CharLoop + 2] == '~')
        {
            NumberOfSubstringsInserted++;
            CharLoop += 3;

            for (SmallStringCharLoop = 0; SmallStringCharLoop < SmallStringLength; SmallStringCharLoop++)
            {
                TotalString[NewCharLoop++] = pSmallString[SmallStringCharLoop];
            }
        }
        else
        {
            TotalString[NewCharLoop++] = pBigString[CharLoop++];
        }
    }

    TotalString[NewCharLoop] = 0;

    for (NewCharLoop = 0; NewCharLoop < TotalLength; NewCharLoop++)
    {
        pBigString[NewCharLoop] = TotalString[NewCharLoop];
    }

    while (NewCharLoop < 400)
    {
        pBigString[NewCharLoop] = 0;
        NewCharLoop++;
    }
}

// The With versions keep the numbers or string to insert for when the message is shown (Display); the TestString they
// build first is never used
void CMessages::AddMessageWithNumber(const char *Label, GxtChar *pText, UInt32 Duration, UInt16 Colour,
                                     Int32 NumToInsert, Int32 NumToInsert2, Int32 NumToInsert3, Int32 NumToInsert4,
                                     Int32 NumToInsert5, Int32 NumToInsert6, bool bAddToPrevBriefs)
{
    Int16 Index;
    UInt16 StringLength;
    GxtChar TestString[800];

    InsertNumberInString(pText, NumToInsert, NumToInsert2, NumToInsert3, NumToInsert4, NumToInsert5, NumToInsert6,
                         TestString);

    Index = 0;
    while (Index < MAX_NUM_BRIEF_MESSAGES && BriefMessages[Index].pMessage != NULL)
        Index++;

    if (Index < MAX_NUM_BRIEF_MESSAGES)
    {
        if (Label)
            strncpy(BriefMessages[Index].TextLabel, Label, 8);
        else
            BriefMessages[Index].TextLabel[0] = 0;
        BriefMessages[Index].TextLabel[7] = 0;
        BriefMessages[Index].pMessage = pText;
        BriefMessages[Index].Colour = Colour;
        BriefMessages[Index].Duration = Duration;
        BriefMessages[Index].WhenStarted = CTimer::GetTimeInMilliseconds();
        BriefMessages[Index].NumberToInsert = NumToInsert;
        BriefMessages[Index].NumberToInsert2 = NumToInsert2;
        BriefMessages[Index].NumberToInsert3 = NumToInsert3;
        BriefMessages[Index].NumberToInsert4 = NumToInsert4;
        BriefMessages[Index].NumberToInsert5 = NumToInsert5;
        BriefMessages[Index].NumberToInsert6 = NumToInsert6;
        BriefMessages[Index].pShortMessage = NULL;
        BriefMessages[Index].bAddToPreviousBriefs = bAddToPrevBriefs;

        if (Index == 0 && bAddToPrevBriefs)
        {
            AddToPreviousBriefArray(
                BriefMessages[0].TextLabel, BriefMessages[0].pMessage, BriefMessages[0].NumberToInsert,
                BriefMessages[0].NumberToInsert2, BriefMessages[0].NumberToInsert3, BriefMessages[0].NumberToInsert4,
                BriefMessages[0].NumberToInsert5, BriefMessages[0].NumberToInsert6, BriefMessages[0].pShortMessage);
        }
    }
}

void CMessages::AddMessageJumpQWithNumber(GxtChar *pText, UInt32 Duration, UInt16 Colour, Int32 NumToInsert,
                                          Int32 NumToInsert2, Int32 NumToInsert3, Int32 NumToInsert4,
                                          Int32 NumToInsert5, Int32 NumToInsert6, bool bAddToPrevBriefs)
{
    UInt16 StringLength;
    GxtChar TestString[800];

    InsertNumberInString(pText, NumToInsert, NumToInsert2, NumToInsert3, NumToInsert4, NumToInsert5, NumToInsert6,
                         TestString);

    BriefMessages[0].pMessage = pText;
    BriefMessages[0].Colour = Colour;
    BriefMessages[0].Duration = Duration;
    BriefMessages[0].WhenStarted = CTimer::GetTimeInMilliseconds();
    BriefMessages[0].NumberToInsert = NumToInsert;
    BriefMessages[0].NumberToInsert2 = NumToInsert2;
    BriefMessages[0].NumberToInsert3 = NumToInsert3;
    BriefMessages[0].NumberToInsert4 = NumToInsert4;
    BriefMessages[0].NumberToInsert5 = NumToInsert5;
    BriefMessages[0].NumberToInsert6 = NumToInsert6;
    BriefMessages[0].pShortMessage = NULL;
    BriefMessages[0].bAddToPreviousBriefs = bAddToPrevBriefs;

    if (bAddToPrevBriefs)
    {
        AddToPreviousBriefArray(BriefMessages[0].TextLabel, pText, NumToInsert, NumToInsert2, NumToInsert3,
                                NumToInsert4, NumToInsert5, NumToInsert6, NULL);
    }
}

void CMessages::AddBigMessageWithNumber(GxtChar *pText, UInt32 Duration, UInt16 Row, Int32 NumToInsert,
                                        Int32 NumToInsert2, Int32 NumToInsert3, Int32 NumToInsert4, Int32 NumToInsert5,
                                        Int32 NumToInsert6)
{
    UInt16 StringLength;
    GxtChar TestString[800];

    InsertNumberInString(pText, NumToInsert, NumToInsert2, NumToInsert3, NumToInsert4, NumToInsert5, NumToInsert6,
                         TestString);

    BIGMessages[Row][0].pMessage = pText;
    BIGMessages[Row][0].Colour = 0;
    BIGMessages[Row][0].Duration = Duration;
    BIGMessages[Row][0].WhenStarted = CTimer::GetTimeInMilliseconds();
    BIGMessages[Row][0].NumberToInsert = NumToInsert;
    BIGMessages[Row][0].NumberToInsert2 = NumToInsert2;
    BIGMessages[Row][0].NumberToInsert3 = NumToInsert3;
    BIGMessages[Row][0].NumberToInsert4 = NumToInsert4;
    BIGMessages[Row][0].NumberToInsert5 = NumToInsert5;
    BIGMessages[Row][0].NumberToInsert6 = NumToInsert6;
    BIGMessages[Row][0].pShortMessage = NULL;
}

void CMessages::AddBigMessageWithNumberQ(GxtChar *pText, UInt32 Duration, UInt16 Row, Int32 NumToInsert,
                                         Int32 NumToInsert2, Int32 NumToInsert3, Int32 NumToInsert4, Int32 NumToInsert5,
                                         Int32 NumToInsert6)
{
    Int16 Index;
    UInt16 StringLength;
    GxtChar TestString[800];

    InsertNumberInString(pText, NumToInsert, NumToInsert2, NumToInsert3, NumToInsert4, NumToInsert5, NumToInsert6,
                         TestString);

    Index = 0;
    while (Index < MAX_NUM_BIG_MESSAGES && BIGMessages[Row][Index].pMessage != NULL)
        Index++;

    if (Index < MAX_NUM_BIG_MESSAGES)
    {
        BIGMessages[Row][Index].pMessage = pText;
        BIGMessages[Row][Index].Colour = 0;
        BIGMessages[Row][Index].Duration = Duration;
        BIGMessages[Row][Index].WhenStarted = CTimer::GetTimeInMilliseconds();
        BIGMessages[Row][Index].NumberToInsert = NumToInsert;
        BIGMessages[Row][Index].NumberToInsert2 = NumToInsert2;
        BIGMessages[Row][Index].NumberToInsert3 = NumToInsert3;
        BIGMessages[Row][Index].NumberToInsert4 = NumToInsert4;
        BIGMessages[Row][Index].NumberToInsert5 = NumToInsert5;
        BIGMessages[Row][Index].NumberToInsert6 = NumToInsert6;
        BIGMessages[Row][Index].pShortMessage = NULL;
    }
}

void CMessages::AddMessageWithString(GxtChar *pText, UInt32 Duration, UInt16 Colour, GxtChar *pShortText,
                                     bool bAddToPrevBriefs)
{
    Int16 Index;
    UInt16 StringLength;
    GxtChar TestString[800];

    GxtStringCopy(TestString, pText, 400);
    InsertStringInString(TestString, pShortText);

    Index = 0;
    while (Index < MAX_NUM_BRIEF_MESSAGES && BriefMessages[Index].pMessage != NULL)
        Index++;

    if (Index < MAX_NUM_BRIEF_MESSAGES)
    {
        BriefMessages[Index].pMessage = pText;
        BriefMessages[Index].Colour = Colour;
        BriefMessages[Index].Duration = Duration;
        BriefMessages[Index].WhenStarted = CTimer::GetTimeInMilliseconds();
        BriefMessages[Index].NumberToInsert = -1;
        BriefMessages[Index].NumberToInsert2 = -1;
        BriefMessages[Index].NumberToInsert3 = -1;
        BriefMessages[Index].NumberToInsert4 = -1;
        BriefMessages[Index].NumberToInsert5 = -1;
        BriefMessages[Index].NumberToInsert6 = -1;
        BriefMessages[Index].pShortMessage = pShortText;
        BriefMessages[Index].bAddToPreviousBriefs = bAddToPrevBriefs;

        if (Index == 0 && bAddToPrevBriefs)
        {
            AddToPreviousBriefArray(
                BriefMessages[0].TextLabel, BriefMessages[0].pMessage, BriefMessages[0].NumberToInsert,
                BriefMessages[0].NumberToInsert2, BriefMessages[0].NumberToInsert3, BriefMessages[0].NumberToInsert4,
                BriefMessages[0].NumberToInsert5, BriefMessages[0].NumberToInsert6, BriefMessages[0].pShortMessage);
        }
    }
}

void CMessages::AddMessageJumpQWithString(GxtChar *pText, UInt32 Duration, UInt16 Colour, GxtChar *pShortText,
                                          bool bAddToPrevBriefs)
{
    UInt16 StringLength;
    GxtChar TestString[800];

    GxtStringCopy(TestString, pText, 400);
    InsertStringInString(TestString, pShortText);

    BriefMessages[0].pMessage = pText;
    BriefMessages[0].Colour = Colour;
    BriefMessages[0].Duration = Duration;
    BriefMessages[0].WhenStarted = CTimer::GetTimeInMilliseconds();
    BriefMessages[0].NumberToInsert = -1;
    BriefMessages[0].NumberToInsert2 = -1;
    BriefMessages[0].NumberToInsert3 = -1;
    BriefMessages[0].NumberToInsert4 = -1;
    BriefMessages[0].NumberToInsert5 = -1;
    BriefMessages[0].NumberToInsert6 = -1;
    BriefMessages[0].pShortMessage = pShortText;
    BriefMessages[0].bAddToPreviousBriefs = bAddToPrevBriefs;

    if (bAddToPrevBriefs)
    {
        AddToPreviousBriefArray(BriefMessages[0].TextLabel, pText, -1, -1, -1, -1, -1, -1, pShortText);
    }
}

// Remove every brief whose text equals pText (compared by content), restarting the search after each; removing the
// one on screen starts the next as Process does
void CMessages::ClearThisPrint(GxtChar *pText)
{
    Int16 Index, CopyIndex;
    Bool8 bAStringHasBeenCleared, bStringsMatch;
    GxtChar *HandyTextToClearPointer, *HandyBriefPointer;

    bAStringHasBeenCleared = true;

    while (bAStringHasBeenCleared)
    {
        bAStringHasBeenCleared = false;
        Index = 0;
        bStringsMatch = false;

        while (Index < MAX_NUM_BRIEF_MESSAGES && BriefMessages[Index].pMessage != NULL && !bStringsMatch)
        {
            HandyTextToClearPointer = pText;
            HandyBriefPointer = BriefMessages[Index].pMessage;

            while (*HandyBriefPointer == *HandyTextToClearPointer && !bStringsMatch)
            {
                HandyBriefPointer++;
                HandyTextToClearPointer++;

                if (*HandyTextToClearPointer == 0 && *HandyBriefPointer == 0)
                {
                    bStringsMatch = true;
                    bAStringHasBeenCleared = true;
                }
            }

            if (!bStringsMatch)
                Index++;
        }

        if (bStringsMatch)
        {
            if (Index == 0)
            {
                BriefMessages[0].pMessage = NULL;

                CopyIndex = 0;
                while (CopyIndex < MAX_NUM_BRIEF_MESSAGES - 1 && BriefMessages[CopyIndex + 1].pMessage != NULL)
                {
                    BriefMessages[CopyIndex] = BriefMessages[CopyIndex + 1];
                    CopyIndex++;
                }

                BriefMessages[CopyIndex].pMessage = NULL;

                BriefMessages[0].WhenStarted = CTimer::GetTimeInMilliseconds();

                if (BriefMessages[0].pMessage != NULL && BriefMessages[0].bAddToPreviousBriefs)
                {
                    AddToPreviousBriefArray(BriefMessages[0].TextLabel, BriefMessages[0].pMessage,
                                            BriefMessages[0].NumberToInsert, BriefMessages[0].NumberToInsert2,
                                            BriefMessages[0].NumberToInsert3, BriefMessages[0].NumberToInsert4,
                                            BriefMessages[0].NumberToInsert5, BriefMessages[0].NumberToInsert6,
                                            BriefMessages[0].pShortMessage);
                }
            }
            else
            {
                BriefMessages[Index].pMessage = NULL;

                while (Index < MAX_NUM_BRIEF_MESSAGES - 1 && BriefMessages[Index + 1].pMessage != NULL)
                {
                    BriefMessages[Index] = BriefMessages[Index + 1];
                    Index++;
                }

                BriefMessages[Index].pMessage = NULL;
            }
        }
    }
}

void CMessages::ClearThisBigPrint(GxtChar *pText)
{
    Int16 RowIndex, Index, CopyIndex;
    Bool8 bAStringHasBeenCleared, bStringsMatch;
    GxtChar *HandyTextToClearPointer, *HandyBIGPointer;

    bAStringHasBeenCleared = true;

    while (bAStringHasBeenCleared)
    {
        bAStringHasBeenCleared = false;
        RowIndex = 0;
        Index = 0;
        bStringsMatch = false;

        while (RowIndex < NUM_BIG_MESSAGE_ROWS && Index < MAX_NUM_BIG_MESSAGES && !bStringsMatch)
        {
            if (BIGMessages[RowIndex][Index].pMessage != NULL)
            {
                HandyTextToClearPointer = pText;
                HandyBIGPointer = BIGMessages[RowIndex][Index].pMessage;

                while (*HandyBIGPointer == *HandyTextToClearPointer && !bStringsMatch)
                {
                    HandyBIGPointer++;
                    HandyTextToClearPointer++;

                    if (*HandyTextToClearPointer == 0 && *HandyBIGPointer == 0)
                    {
                        bStringsMatch = true;
                        bAStringHasBeenCleared = true;
                    }
                }
            }

            if (!bStringsMatch)
            {
                Index++;
                if (Index == MAX_NUM_BIG_MESSAGES)
                {
                    RowIndex++;
                    Index = 0;
                }
            }
        }

        if (bStringsMatch)
        {
            if (Index == 0)
            {
                BIGMessages[RowIndex][0].pMessage = NULL;

                CopyIndex = 0;
                while (CopyIndex < MAX_NUM_BIG_MESSAGES - 1 && BIGMessages[RowIndex][CopyIndex + 1].pMessage != NULL)
                {
                    BIGMessages[RowIndex][CopyIndex] = BIGMessages[RowIndex][CopyIndex + 1];
                    CopyIndex++;
                }

                BIGMessages[RowIndex][CopyIndex].pMessage = NULL;

                BIGMessages[RowIndex][0].WhenStarted = CTimer::GetTimeInMilliseconds();
            }
            else
            {
                BIGMessages[RowIndex][Index].pMessage = NULL;

                while (Index < MAX_NUM_BIG_MESSAGES - 1 && BIGMessages[RowIndex][Index + 1].pMessage != NULL)
                {
                    BIGMessages[RowIndex][Index] = BIGMessages[RowIndex][Index + 1];
                    Index++;
                }

                BIGMessages[RowIndex][Index].pMessage = NULL;
            }
        }
    }
}

void CMessages::ClearThisBigPrintNow(UInt32 Row)
{
    if (BIGMessages[Row][0].pMessage != NULL)
    {
        ClearThisBigPrint(BIGMessages[Row][0].pMessage);
    }

    CHud::m_BigMessage[Row][0] = 0;
    BigMessageInUse[Row] = 0.0f;
}

void CMessages::ClearAllMessagesDisplayedByGame(bool8 bIgnoreMissionTitle)
{
    ClearMessages(bIgnoreMissionTitle);
    ClearPreviousBriefArray();
    CHud::GetRidOfAllHudMessages(bIgnoreMissionTitle);
}
