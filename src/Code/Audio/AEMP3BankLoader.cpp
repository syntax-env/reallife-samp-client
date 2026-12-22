#include "AEMP3BankLoader.h"
#include "AEAudioUtility.h"
#include "AEMP3Decoder.h"
#include "AEWaveDecoder.h"
#include "OALManagement.h"
#include "PC/SoundBanks.h"
#include "../Core/fileMgr.h"
#include "../../OSWrapper/OS_BASE/LIB/LIBArray.h"
#include "../../OSWrapper/OS_BASE/LIB/LIBZipFile.h"
#include "../../OSWrapper/OS_BASE/OS/OSFile.h"
#include "../../OSWrapper/OS_BASE/OS/OSMutex.h"
#include "../../OSWrapper/OS_BASE/OS/OSSemaphore.h"
#include "../../OSWrapper/OS_BASE/OS/OSThread.h"
#include "../../OSWrapper/arch64define.h"
#include <stdio.h>
#include <string.h>

template <typename T>
void SwapEndianness(T *pData);

template <>
void SwapEndianness(WaveHeader *pData)
{
}

OSArray<BankData> bankInfo;
u_native soundInfoFile;
OSThreadHandle loaderThread;
OSSemaphore loaderSemaphore;
bool killLoaderThread;

struct LoadTask
{
    OSArray<SoundData> result;
    static ZIPFile *lastZIP;
    static OSFile lastHandle;
    ZIPFile *fromZIP;
    int bankId;
    int soundId;
    int intoSlotId;

    // The bank's index within its pack (the Bank_%03d directory): each pack starts at its first bank's ID.
    int GetBankOffset()
    {
        if (bankId >= SND_BANK_SPC_PA_AG)
            return bankId - SND_BANK_SPC_PA_AG;
        if (bankId >= SND_BANK_SPC_NA_BALLAS1)
            return bankId - SND_BANK_SPC_NA_BALLAS1;
        if (bankId >= SND_BANK_SPC_GA_BBDYG1)
            return bankId - SND_BANK_SPC_GA_BBDYG1;
        if (bankId >= SND_BANK_SPC_FA_BARBARA)
            return bankId - SND_BANK_SPC_FA_BARBARA;
        if (bankId >= SND_BANK_SPC_EA_ARMY1)
            return bankId - SND_BANK_SPC_EA_ARMY1;
        if (bankId >= SND_BANK_SCRIPT_SCANNER_AREAS)
            return bankId - SND_BANK_SCRIPT_SCANNER_AREAS;
        if (bankId >= SND_BANK_PAIN_A_CARL)
            return bankId - SND_BANK_PAIN_A_CARL;
        if (bankId >= SND_BANK_GENRL_90S_D)
            return bankId - SND_BANK_GENRL_90S_D;
        return bankId;
    }

    bool TryLoadSound(int idx, SoundData &intoSound)
    {
        intoSound.buffer = NULL;
        intoSound.frequency = 0;
        intoSound.channels = 1;
        intoSound.length = 0;

        if (fromZIP == NULL)
            return idx < bankInfo[bankId].numSounds;

        char buffer[256];
        bool isMP3;
        int zipIndex;

        snprintf(buffer, sizeof(buffer), "Bank_%03d/sound_%03d.mp3", GetBankOffset() + 1, idx + 1);
        zipIndex = fromZIP->Find(buffer);

        if (zipIndex != -1)
            isMP3 = true;
        else
        {
            snprintf(buffer, sizeof(buffer), "Bank_%03d/sound_%03d.wav", GetBankOffset() + 1, idx + 1);
            zipIndex = fromZIP->Find(buffer);

            if (zipIndex == -1)
                return false;

            isMP3 = false;
        }

        if (lastZIP != fromZIP)
        {
            if (lastHandle)
                OS_FileClose(lastHandle);

            OSFileError ret = OS_FileOpen(OSFDA_Storage, &lastHandle, fromZIP->GetFilename(), OSFAT_Read);

            lastZIP = fromZIP;
        }

        unsigned int size = fromZIP->GetEntryLength(zipIndex);

        if (size == 0)
            return true;

        lastZIP = fromZIP;

        unsigned char *soundData = (unsigned char *)malloc(size);

        fromZIP->ReadExisting(lastHandle, zipIndex, soundData, size);

        unsigned int rawSize = 0;
        void *rawData;

        if (isMP3)
        {
            rawData = CAEMP3Decoder::DecodeEntireFile(soundData, size, &rawSize, &intoSound.channels,
                                                      &intoSound.frequency, &intoSound.length);
        }
        else
        {
            WaveHeader *header = (WaveHeader *)soundData;
            SwapEndianness(header);

            intoSound.channels = 1;
            intoSound.frequency = header->dwSRate;
            intoSound.length = header->dwDataSize * 500 / intoSound.frequency;
            rawSize = header->dwDataSize;
            rawData = header + 1;
        }

        CFileMgr::Seek(soundInfoFile, bankInfo[bankId].soundInfoOffset + idx * sizeof(tSound), 0);
        CFileMgr::ReadEndian(soundInfoFile, &intoSound.info, 1);

        short *data = (short *)rawData;
        unsigned int dataSize = rawSize;

        if (isMP3 && (intoSound.info.LoopStartOffset > -1 || intoSound.length < 1000))
        {
            const int testVal = 2048;

            // The term orders follow the line table's columns: the dataSize test is the second `&&`'s in this
            // loop (the two sample tests stay two branches) and the first `&&`'s in the third loop (where they
            // fold into one range check)
            while (*data > -testVal && *data < testVal && dataSize > 1024)
            {
                data++;
                dataSize -= 2;
            }

            while (data[0] * data[1] > 0)
            {
                data--;
                dataSize += 2;
            }

            short *end = data + (dataSize / 2 - 1);
            while (*end > -testVal && dataSize > 1024 && *end < testVal)
            {
                dataSize -= 2;
                end--;
            }

            intoSound.length = dataSize * 500 / intoSound.frequency;
        }

        if (intoSound.info.LoopStartOffset > 0)
        {
            unsigned int offset =
                intoSound.info.LoopStartOffset * intoSound.frequency / intoSound.info.Frequency * intoSound.channels;

            intoSound.buffer = new OALBuffer(data, offset * 2, (char *)data + offset * 2, dataSize - offset * 2,
                                             intoSound.frequency, intoSound.channels);
        }
        else
            intoSound.buffer = new OALBuffer(data, dataSize, intoSound.frequency, intoSound.channels);

        if (isMP3)
            free(rawData);

        free(soundData);

        return true;
    }

    void Load()
    {
        SoundData sound;

        if (soundId == -1)
        {
            unsigned int curSound = 0;

            while (TryLoadSound(curSound, sound))
            {
                result.Add(sound);
                curSound++;

                if (killLoaderThread)
                    break;
            }
        }
        else
        {
            bool ret = TryLoadSound(soundId, sound);
            result.Add(sound);
        }
    }
};

ZIPFile *LoadTask::lastZIP;
OSFile LoadTask::lastHandle;

OSArray<LoadTask *> loaderTasks;
OSArray<LoadTask *> finishedTasks;
OSMutex loaderMutex;

void AddLoaderTask(LoadTask *toAdd)
{
    OS_MutexObtain(loaderMutex);
    loaderTasks.Add(toAdd);
    OS_MutexRelease(loaderMutex);

    OS_SemaphorePost(loaderSemaphore);
}

bool HasLoadTask(ZIPFile *zip, int bank, int sound, int intoSlot)
{
    bool found = false;

    OS_MutexObtain(loaderMutex);

    for (unsigned int i = 0; i < loaderTasks.n(); i++)
    {
        if (loaderTasks[i]->fromZIP == zip && loaderTasks[i]->bankId == bank &&
            (loaderTasks[i]->soundId == -1 || loaderTasks[i]->soundId == sound))
        {
            found = true;
            break;
        }
    }

    OS_MutexRelease(loaderMutex);

    return found;
}

#ifdef SAMP_BUILD
int SkipBankLoader = 0;
#else
int SkipBankLoader = 1;
#endif

unsigned int BankLoadingThread(void *data)
{
    while (!killLoaderThread)
    {
        if (SkipBankLoader == 2)
            OS_ThreadSleep(10000);
        else
        {
            OS_SemaphoreWait(loaderSemaphore);

            if (killLoaderThread)
                break;

            OS_MutexObtain(loaderMutex);
            LoadTask *curTask = loaderTasks[0];
            OS_MutexRelease(loaderMutex);

            ((CAEMP3BankLoader *)data)->bankIsLoading = true;
            curTask->Load();
            ((CAEMP3BankLoader *)data)->bankIsLoading = false;

            OS_MutexObtain(loaderMutex);
            loaderTasks.Remove(0);
            finishedTasks.Add(curTask);
            OS_MutexRelease(loaderMutex);

            if (SkipBankLoader == 1)
                SkipBankLoader = 2;
        }
    }

    return 0;
}

CAEMP3BankLoader::CAEMP3BankLoader()
{
    bankIsLoading = false;

    loaderSemaphore = OS_SemaphoreCreate();
    loaderMutex = OS_MutexCreate("BankLoaderMutex");

    loaderThread = OS_ThreadLaunch(BankLoadingThread, this, 4, "BankLoader", 1, OSTP_LOW);

    m_bInitialised = false;
}

CAEMP3BankLoader::~CAEMP3BankLoader()
{
    killLoaderThread = true;
    OS_SemaphorePost(loaderSemaphore);
    OS_ThreadWait(loaderThread);
    OS_ThreadClose(loaderThread);
    loaderThread = NULL;

    OS_SemaphoreDelete(loaderSemaphore);
    loaderSemaphore = NULL;

    while (bankIsLoading)
        OS_ThreadSleep(1000);

    OS_MutexDelete(loaderMutex);
    loaderMutex = NULL;

    CFileMgr::CloseFile(soundInfoFile);
    soundInfoFile = 0;

    for (int i = 0; i < zipFiles.n(); i++)
        delete zipFiles[i];
}

Bool8 CAEMP3BankLoader::Initialise()
{
    if (CAEBankLoader::Initialise())
    {
        char pakFile[128];

        for (int i = 0; i < m_nSfxPakCount; i++)
        {
            strcpy(pakFile, "AUDIO\\SFX\\");
            strcat(pakFile, m_pSfxPakLookupData[i].BaseFilename);
            strcat(pakFile, ".osw");

            ZIPFile *newFile = ZIP_FileCreate(pakFile);
            zipFiles.Add(newFile);
        }

        if (m_pSfxPakLookupData)
            delete[] m_pSfxPakLookupData;
        m_pSfxPakLookupData = NULL;

        bankSlots.AddZeroed(m_nBankSlotCount);
        for (unsigned int i = 0; i < m_nBankSlotCount; i++)
            bankSlots[i].Bank = 0xffff;

        soundInfoFile = CFileMgr::OpenFile("AUDIO/CONFIG/SOUNDINF.DAT", "rb");

        unsigned int numBanks = 0;
        CFileMgr::ReadEndian(soundInfoFile, &numBanks, 1);

        unsigned int curOffset = sizeof(numBanks) + numBanks * sizeof(int);

        bankInfo.Reserve(numBanks);
        for (unsigned int i = 0; i < numBanks; i++)
        {
            BankData newData;

            CFileMgr::ReadEndian(soundInfoFile, &newData.numSounds, 1);
            newData.soundInfoOffset = curOffset;
            bankInfo.Add(newData);

            curOffset += newData.numSounds * sizeof(tSound);
        }

        return true;
    }

    return false;
}

void CAEMP3BankLoader::Service()
{
    OS_MutexObtain(loaderMutex);

    for (unsigned int i = 0; i < finishedTasks.n(); i++)
    {
        int destSlot = finishedTasks[i]->intoSlotId;

        for (unsigned int j = 0; j < bankSlots[destSlot].sounds.n(); j++)
        {
            if (bankSlots[destSlot].sounds[j].buffer)
                bankSlots[destSlot].sounds[j].buffer->Release();
        }

        bankSlots[destSlot].sounds.Clear();
        bankSlots[destSlot].sounds.AddArray(finishedTasks[i]->result.dataPtr, finishedTasks[i]->result.n());
        bankSlots[destSlot].Bank = finishedTasks[i]->bankId;
        bankSlots[destSlot].singleSound = finishedTasks[i]->soundId;
        m_pBankSlotData[destSlot].Bank = finishedTasks[i]->bankId;

        delete finishedTasks[i];
    }

    finishedTasks.Clear();
    OS_MutexRelease(loaderMutex);
}

OALBuffer *CAEMP3BankLoader::GetSoundBuffer(UInt16 SoundID, Int16 BankSlotID, UInt16 *frequency)
{
#ifdef SAMP_BUILD
    if (BankSlotID < 0 || BankSlotID >= (Int16)bankSlots.n())
        return NULL;
#endif
    const CAEMP3BankLoader::LoadedBankData &slot = bankSlots[BankSlotID];

    if (slot.singleSound == SoundID)
    {
#ifdef SAMP_BUILD
        if (slot.sounds.n() == 0)
            return NULL;
#endif
        *frequency = slot.sounds[0].frequency;
        return slot.sounds[0].buffer;
    }

    if (SoundID >= slot.sounds.n())
        return NULL;

    *frequency = slot.sounds[SoundID].frequency;
    return slot.sounds[SoundID].buffer;
}

void CAEMP3BankLoader::LoadRequest(ZIPFile *inFile, int bankId, int soundId, int intoSlot)
{
    if (HasLoadTask(inFile, bankId, soundId, intoSlot))
        return;

    // Value-initialised: arm64 zeroes the task's fields before the OSArray constructor runs
    LoadTask *newTask = new LoadTask();
    newTask->fromZIP = inFile;
    newTask->bankId = bankId;
    newTask->soundId = soundId;
    newTask->intoSlotId = intoSlot;
    AddLoaderTask(newTask);
}

void CAEMP3BankLoader::LoadSoundBank(UInt16 BankID, Int16 BankSlotID)
{
    if (!m_bInitialised)
        return;

    if (BankID > m_nBankCount || BankSlotID < 0 || BankSlotID > m_nBankSlotCount)
        return;

    if (IsSoundBankLoaded(BankID, BankSlotID))
        return;

    tBankLookup *bankLookup = GetBankLookup(BankID);

#ifdef SAMP_BUILD
    if (bankLookup && bankLookup->PackFile < zipFiles.n())
        LoadRequest(zipFiles[bankLookup->PackFile], BankID, -1, BankSlotID);
#else
    LoadRequest(zipFiles[bankLookup->PackFile], BankID, -1, BankSlotID);
#endif
}

void CAEMP3BankLoader::LoadSound(UInt16 BankID, UInt16 SoundID, Int16 BankSlotID)
{
    if (!m_bInitialised)
        return;

    if (SoundID >= SFX_BANK_MAX_SOUNDS || BankID > m_nBankCount || BankSlotID < 0 || BankSlotID > m_nBankSlotCount)
        return;

    if (IsSoundLoaded(BankID, SoundID, BankSlotID))
        return;

    tBankLookup *bankLookup = GetBankLookup(BankID);

    if (bankLookup->PackFile < zipFiles.n())
        LoadRequest(zipFiles[bankLookup->PackFile], BankID, SoundID, BankSlotID);
}

float CAEMP3BankLoader::GetSoundHeadroom(UInt16 SoundID, Int16 BankSlotID)
{
    if (!m_bInitialised)
        return 0.0f;

#ifdef SAMP_BUILD
    if (BankSlotID < 0 || BankSlotID >= 45)
        return 0.0f;
    UInt32 sIdx = bankSlots[BankSlotID].singleSound == SoundID ? 0 : SoundID;
    if (sIdx >= (UInt32)bankSlots[BankSlotID].sounds.n())
        return 0.0f;
#endif

    return bankSlots[BankSlotID].sounds[bankSlots[BankSlotID].singleSound == SoundID ? 0 : SoundID].info.Headroom /
           100.0f;
}

Bool8 CAEMP3BankLoader::IsSoundBankLoaded(UInt16 BankID, Int16 BankSlotID)
{
    if (!m_bInitialised)
        return false;

    return bankSlots[BankSlotID].Bank == BankID && bankSlots[BankSlotID].singleSound == 0xffff;
}

UInt8 CAEMP3BankLoader::GetSoundBankLoadingStatus(UInt16 BankID, Int16 BankSlotID)
{
    if (!m_bInitialised)
        return 0;

    if (IsSoundBankLoaded(BankID, BankSlotID))
        return 1;

    return 0;
}

int CAEMP3BankLoader::GetLoopOffset(UInt16 SoundID, Int16 BankSlotID)
{
    if (!m_bInitialised)
        return -1;

    SoundData &sound = bankSlots[BankSlotID].sounds[bankSlots[BankSlotID].singleSound == SoundID ? 0 : SoundID];

    if (sound.info.LoopStartOffset <= 0)
        return sound.info.LoopStartOffset;

    return sound.info.LoopStartOffset * sound.frequency / sound.info.Frequency;
}

Bool8 CAEMP3BankLoader::IsSoundLoaded(UInt16 BankID, UInt16 SoundID, Int16 BankSlotID)
{
    if (!m_bInitialised)
        return false;

    if (bankSlots[BankSlotID].Bank != BankID)
        return false;

    if (bankSlots[BankSlotID].singleSound == 0xffff && SoundID < bankSlots[BankSlotID].sounds.n())
        return true;

    return bankSlots[BankSlotID].singleSound == SoundID;
}

UInt8 CAEMP3BankLoader::GetSoundLoadingStatus(UInt16 BankID, UInt16 SoundID, Int16 BankSlotID)
{
    if (!m_bInitialised)
        return 0;

    if (IsSoundLoaded(BankID, SoundID, BankSlotID))
        return 1;

    return 0;
}

void CAEMP3BankLoader::UpdateVirtualChannels(tVirtualChannelSettings *pSettings, Int16 *pSoundLengths,
                                             Int16 *pLoopTimes)
{
    int SoundLength, LoopStartTime;
    int VirtualChannel, SoundBytes, LoopStartOffsetBytes;

    for (VirtualChannel = 0; VirtualChannel < 300; VirtualChannel++)
    {
        const short curBankSlot = pSettings->BankSlotIDs[VirtualChannel];
        const short curSound = pSettings->SoundIDs[VirtualChannel];

        pSoundLengths[VirtualChannel] = -1;
        pLoopTimes[VirtualChannel] = -1;

        if (curBankSlot < 0 || curSound < 0)
            continue;

        const CAEMP3BankLoader::LoadedBankData &loaded = bankSlots[curBankSlot];

        if (loaded.Bank == 0xffff || (loaded.singleSound != 0xffff && loaded.singleSound != curSound) ||
            (loaded.singleSound == 0xffff && curSound >= loaded.sounds.n()))
            continue;

        const SoundData &data = loaded.sounds[loaded.singleSound == 0xffff ? curSound : 0];

        pSoundLengths[VirtualChannel] = data.length;

        if (data.info.LoopStartOffset != -1)
        {
            int offset = GetLoopOffset(curSound, curBankSlot);
            pLoopTimes[VirtualChannel] = CAEAudioUtility::ConvertFromBytesToMS(offset, data.frequency, 1);
        }
    }
}
