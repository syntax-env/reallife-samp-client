// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../Core/dma.h"

// the error codes (anonymous in the DWARF, PCSave.h:20)
enum
{
    NO_ERR_SUCCESS,
    SAVE_NOT_SUCCESS_OPEN_ERR,
    SAVE_NOT_SUCCESS_WRITE_ERR,
    SAVE_NOT_SUCCESS_CLOSE_ERR,
    LOAD_NOT_SUCCESS_OPEN_ERR,
    LOAD_NOT_SUCCESS_READ_ERR,
    LOAD_NOT_SUCCESS_CLOSE_ERR,
    LOAD_NOT_SUCCESS_FILE_CORRUPT,
    DELETE_NOT_SUCCESS_OPEN_ERR,
    DELETE_NOT_SUCCESS_WRITE_ERR,
    DELETE_NOT_SUCCESS_CLOSE_ERR,
    LOAD_NOT_SUCCESS_WRITE_ERR,
};

class C_PcSave
{
    int ErrorCode;
public:
    // inline: the original has no out-of-line copy and PcSaveHelper no static initialiser (body unconfirmed)
    C_PcSave()
        : ErrorCode(0)
    {
    }
    Int8 SaveSlot(int8 SlotNum, bool QuickSave);
    void PopulateSlotInfo();
    bool DeleteSlot(int8 SlotNumber);
    static void SetSaveDirectory(const char *pDirName);
    // inline (PCSave.h:49 and 50 in the line table of their users)
    int GetErrorCode() { return ErrorCode; }
    void SetErrorCode(int err) { ErrorCode = err; }
    void GenerateGameFilename(int SlotIndex, char *pString);
};

// defined in PCSave.cpp
extern C_PcSave PcSaveHelper;
extern char DefaultPCSaveFileName[260];
extern char MarketingPCSaveFileName[260];
