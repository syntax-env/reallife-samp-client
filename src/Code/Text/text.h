// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../Core/dma.h"
#include "chunk.h"
#include "../../OSWrapper/arch64define.h"

class CKeyEntry
{
public:
    GxtChar *pData;
    UInt32 TextHashKey;
};

class CKeyArray
{
public:
    CKeyEntry *pBuffer;
    UInt32 Count;

    CKeyArray()
    {
        pBuffer = NULL;
        Count = 0;
    }
    ~CKeyArray() { Unload(); }
    bool8 Load(const UInt32 Bytes, u_native FileId, UInt32 *pNumCharsRead, bool8 LoadFromMemoryCard);
    void Unload();
    void Update(GxtChar *pDataBuffer);
    GxtChar *Search(const Char *pSearchKey, Bool8 *bFoundTheText);
    CKeyEntry *BinarySearch(const UInt32 hash_key, CKeyEntry *pBuffer, Int16 StartIndex, Int16 EndIndex);
};

class CData
{
public:
    GxtChar *pBuffer;
    Int32 Count;

    CData()
    {
        pBuffer = NULL;
        Count = 0;
    }
    ~CData() { Unload(); }
    bool8 Load(const UInt32 Bytes, u_native FileId, UInt32 *pNumCharsRead, bool8 LoadFromMemoryCard);
    void Unload();
};

struct MissionTextOffset
{
    char KeyStem[8];
    UInt32 Offset;
};

class CMissionTextOffsets
{
public:
    MissionTextOffset OffsetEntries[200];
    UInt16 NumberOfEntries;

    CMissionTextOffsets() { NumberOfEntries = 0; }
    void Load(const UInt32 Bytes, u_native FileId, UInt32 *pNumCharsRead, int32 ActualFileSize);
};

class CText
{
    CKeyArray KeyArray;
    CData Data;
    CKeyArray MissionTextKeyArray;
    CData MissionTextData;
    Char LanguageCode;
    Bool8 bUsesMultipleTextChunks;
    Bool8 bTextIsLoaded;
    Bool8 bMissionTextIsLoaded;
    Char LoadedMissionTextName[8];
    Char LoadedCDErrorText[255];
    CMissionTextOffsets MissionTextOffsets;

    GxtChar GetUpperCase(const GxtChar C);
    void ChunkLoad(Char *, UInt32);

public:
    CText();
    ~CText();
    void GetNameOfLoadedMissionText(char *pStringToFill);
    bool8 IsBasicTextLoaded() { return bTextIsLoaded; }
    char *GetLoadedCDErrorText() { return LoadedCDErrorText; }
    bool8 ReadChunkHeader(ChunkHeader *pHead, u_native FileId, UInt32 *pNumCharsRead, bool8 LoadFromMemoryCard);
    void Load(bool8 bKeepMissionText);
    void LoadMissionPackText();
    void ReloadMissionText(Int16);
    void LoadMissionText(char *pMissionTextStem);
    void Unload(bool8 bKeepMissionText);
    GxtChar *Get(const char *Ident);
    Bool8 IsJapanese();
};

// defined in text.cpp
extern CText TheText;
extern "C" GxtChar gGxtString[550];
extern "C" GxtChar gGxtString2[550];
// GxtErrorString's size, which CText clears (name ours, not the original's (unconfirmed))
#define GXT_ERROR_STRING_SIZE 25
extern "C" GxtChar GxtErrorString[GXT_ERROR_STRING_SIZE];
Char *GxtCharToAscii(GxtChar *pInString, UInt8 amount_to_shift);
char *GxtCharToAsciiForSaveLoad(GxtChar *pInString);
void TextCopy(GxtChar *pOutStr, const GxtChar *pInStr);
