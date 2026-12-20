#pragma once

#include "../Core/dma.h"

// Names ours, not the original's (unconfirmed): fixed bank/pack metadata capacities.
#define SFX_BANK_MAX_SOUNDS 400
#define SFX_PACK_BASENAME_SIZE 9
#define SFX_PACK_COPY_LOCATIONS 10

typedef struct
{
    int BankOffset;
    int LoopStartOffset;
    unsigned short Frequency;
    short Headroom;
} tSound;

typedef struct
{
    unsigned int SRAMAddress;
    unsigned int NumBytes;
    int LoadSemaID;
    int PlaySemaID;
    short Bank;
    short NumSounds;
    tSound Sounds[SFX_BANK_MAX_SOUNDS];
} tBankSlot;

typedef struct
{
    unsigned char PackFile;
    unsigned int FileOffset;
    unsigned int NumBytes;
} tBankLookup;

typedef struct
{
    char BaseFilename[SFX_PACK_BASENAME_SIZE];
    unsigned int FileCopyLSNs[SFX_PACK_COPY_LOCATIONS];
} tSfxPackFile;

class CAEBankLoader
{
protected:
    tBankSlot *m_pBankSlotData;
    tBankLookup *m_pBankLookupData;
    tSfxPackFile *m_pSfxPakLookupData;
    Int16 m_nBankSlotCount;
    Int16 m_nBankCount;
    Int16 m_nSfxPakCount;
    Int16 m_lastBankSlotLoaded;
    Bool8 m_bInitialised;

public:
    CAEBankLoader();
    ~CAEBankLoader();
    Bool8 Initialise();

protected:
    tBankLookup *GetBankLookup(UInt16 BankID);
    Bool8 LoadBankSlotFile();
    Bool8 LoadBankLookupFile();
    Bool8 LoadSFXPakLookupFile();
};
