#pragma once

#include "AEBankLoader.h"
#include "IOPAudioRPC.h"
#include "../Core/dma.h"
#include "../../OSWrapper/OS_BASE/LIB/LIBArray.h"

class OALBuffer;
class ZIPFile;

struct SoundData
{
    OALBuffer *buffer;
    UInt32 frequency;
    UInt32 channels;
    UInt32 length;
    tSound info;
};

struct BankData
{
    Int32 numSounds;
    Int32 soundInfoOffset;
};

class CAEMP3BankLoader : public CAEBankLoader
{
public:
    bool bankIsLoading;
private:
    OSArray<ZIPFile *> zipFiles;
public:
    struct LoadedBankData
    {
        UInt16 Bank;  // 0xffff: the slot holds no bank
        OSArray<SoundData> sounds;
        UInt16 singleSound;  // the one sound of Bank the slot holds (sounds[0]), or 0xffff for the whole bank
    };
private:
    OSArray<CAEMP3BankLoader::LoadedBankData> bankSlots;
public:
    CAEMP3BankLoader();
    virtual ~CAEMP3BankLoader();  // vtable 0
    Bool8 Initialise();
    void LoadSoundBank(UInt16 BankID, Int16 BankSlotID);
    Bool8 IsSoundBankLoaded(UInt16 BankID, Int16 BankSlotID);
    float GetSoundHeadroom(UInt16 SoundID, Int16 BankSlotID);
    UInt8 GetSoundBankLoadingStatus(UInt16 BankID, Int16 BankSlotID);
    void LoadSound(UInt16 BankID, UInt16 SoundID, Int16 BankSlotID);
    Bool8 IsSoundLoaded(UInt16 BankID, UInt16 SoundID, Int16 BankSlotID);
    UInt8 GetSoundLoadingStatus(UInt16 BankID, UInt16 SoundID, Int16 BankSlotID);
    OALBuffer *GetSoundBuffer(UInt16 SoundID, Int16 BankSlotID, UInt16 *frequency);
    int GetLoopOffset(UInt16 SoundID, Int16 BankSlotID);
    void UpdateVirtualChannels(tVirtualChannelSettings *pSettings, Int16 *pSoundLengths, Int16 *pLoopTimes);
    void Service();
private:
    void LoadRequest(ZIPFile *inFile, int bankId, int soundId, int intoSlot);
};
