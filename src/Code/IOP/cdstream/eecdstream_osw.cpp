#include <stdlib.h>
#include <string.h>
#include "cdstream.h"
#include "../../Core/dma.h"
#include "../../../OSWrapper/OS_BASE/OS/OSFile.h"
#include "../../../OSWrapper/OS_BASE/OS/OSMutex.h"
#include "../../../OSWrapper/OS_BASE/OS/OSSemaphore.h"
#include "../../../OSWrapper/OS_BASE/OS/OSThread.h"
#ifdef SAMP_BUILD
#include "reallife/ImgCrypto.h"
#endif

// defined in RWMBR/SDK/src/texdb/batexdb_runtime.cpp (which header declared them is unknown)
void StartTexdbThread();
void StopTexdbThread();

// names ours, not the original's (unconfirmed)
#define MAX_CDIMAGES 32  // image files open at once

char gCdImageNames[MAX_CDIMAGES][64];

static int gNumChannels;

typedef struct
{
    unsigned int posn;
    unsigned int size;
    void *pBuffer;
    char dmaToEE;
    char sync;
    char loading;
    int error;
    OSSemaphore semaphore;
    OSMutex mutex;
    OSFile hImgFile;
#ifdef SAMP_BUILD
    int imgIdx;
#endif
} CdStreamReadInfo;

// A ring buffer of channel ids waiting for the stream thread; one slot more than the channels, so first == last
// always means empty
typedef struct
{
    int *pMem;
    int first;
    int last;
    int size;
} Queue;

static OSFile gImgHandleArray[MAX_CDIMAGES];
#ifdef SAMP_BUILD
static bool gImgEncrypted[MAX_CDIMAGES];
static uint8_t gImgNonce[MAX_CDIMAGES][RlImgCrypto::kNonceSize];
#endif
static OSThreadHandle cdThread;
OSSemaphore cdSemaphore;
static CdStreamReadInfo *gpReadInfo;
static Queue gChannelRequestQ;
static int lastPosnRead;

unsigned int CdStreamThread(void *data);

void CdStreamInitThread()
{
    {
        int i;

        for (i = 0; i < gNumChannels; i++)
        {
            gpReadInfo[i].semaphore = OS_SemaphoreCreate();
            gpReadInfo[i].mutex = OS_MutexCreate(NULL);
            if (gpReadInfo[i].semaphore == NULL || gpReadInfo[i].mutex == NULL)
                return;
        }
    }

    gChannelRequestQ.pMem = (int *)malloc(sizeof(int) * (gNumChannels + 1));
    memset(gChannelRequestQ.pMem, 0, sizeof(int) * (gNumChannels + 1));
    gChannelRequestQ.first = 0;
    gChannelRequestQ.last = 0;
    gChannelRequestQ.size = gNumChannels + 1;

    cdSemaphore = OS_SemaphoreCreate();
    if (cdSemaphore == NULL)
        return;

    cdThread = OS_ThreadLaunch(CdStreamThread, NULL, 3, "CdStream", 0, OSTP_MAX);
    if (cdThread == NULL)
        return;

    StartTexdbThread();
}

void CdStreamInit(int numChannels)
{
    char *pTempBuffer;
    int rt;

    {
        int i;

        for (i = 0; i < MAX_CDIMAGES; i++)
        {
            gImgHandleArray[i] = NULL;
            gCdImageNames[i][0] = '\0';
#ifdef SAMP_BUILD
            gImgEncrypted[i] = false;
            memset(gImgNonce[i], 0, RlImgCrypto::kNonceSize);
#endif
        }
    }

    gNumChannels = numChannels;

    gpReadInfo = (CdStreamReadInfo *)malloc(sizeof(CdStreamReadInfo) * numChannels);
    memset(gpReadInfo, 0, sizeof(CdStreamReadInfo) * numChannels);

    CdStreamInitThread();
}

int32 GetGTA3ImgSize()
{
    return OS_FileSize(gImgHandleArray[0]);
}

void CdStreamShutdown()
{
    free(gChannelRequestQ.pMem);
    OS_SemaphoreDelete(cdSemaphore);
    OS_ThreadClose(cdThread);
    StopTexdbThread();

    {
        int32 i;

        for (i = 0; i < gNumChannels; i++)
        {
            OS_SemaphoreDelete(gpReadInfo[i].semaphore);
            OS_MutexDelete(gpReadInfo[i].mutex);
            gpReadInfo[i].semaphore = NULL;
        }
    }

    free(gpReadInfo);
}

void AddToQueue(Queue *pQ, int value);

// Queue a read on channel cid. posn holds the image (the CdStreamOpen handle) in its top 8 bits and the start
// sector in the low 24; posn and size count CDSTREAM_SECTOR_SIZE-byte sectors. Returns 0 if the channel is still busy
int CdStreamRead(int cid, void *pBuffer, unsigned int posn, unsigned int size)
{
    volatile CdStreamReadInfo *pReadInfo = &gpReadInfo[cid];
    int rtn;

    lastPosnRead = posn + size;

#ifdef SAMP_BUILD
    unsigned int imgIdx = posn >> CDSTREAM_IMAGE_SHIFT;
    OSFile hFile = (imgIdx < MAX_CDIMAGES) ? gImgHandleArray[imgIdx] : NULL;
#else
    OSFile hFile = gImgHandleArray[posn >> CDSTREAM_IMAGE_SHIFT];
#endif
    posn &= CDSTREAM_SECTOR_MASK;

    pReadInfo->hImgFile = hFile;
#ifdef SAMP_BUILD
    pReadInfo->imgIdx = (int)imgIdx;
#endif

    if (pReadInfo->size || pReadInfo->loading)
        return 0;

#ifdef SAMP_BUILD
    if (size == 0)
        return 1;
#endif

    pReadInfo->error = 0;
    pReadInfo->posn = posn;
    pReadInfo->size = size;
    pReadInfo->pBuffer = pBuffer;
    pReadInfo->sync = false;

    AddToQueue(&gChannelRequestQ, cid);

    OS_SemaphorePost(cdSemaphore);
    return 1;
}

// CDSTREAM_STATUS_READING while the thread is reading, CDSTREAM_STATUS_QUEUED while queued, else the last read's
// error once (CDSTREAM_STATUS_READ_ERROR for a failed read), 0 when idle
int CdStreamGetStatus(int cid)
{
    volatile CdStreamReadInfo *pReadInfo = &gpReadInfo[cid];
    int error;

    if (pReadInfo->loading)
        return CDSTREAM_STATUS_READING;

    if (pReadInfo->size)
        return CDSTREAM_STATUS_QUEUED;

    if (pReadInfo->error)
    {
        error = pReadInfo->error;
        pReadInfo->error = 0;
        return error;
    }

    return 0;
}

int CdStreamGetLastPosn()
{
    return lastPosnRead;
}

// Wait for the channel's read to finish (the stream thread posts its semaphore when sync is set) and return its
// error
int CdStreamSync(int cid)
{
    volatile CdStreamReadInfo *pReadInfo = &gpReadInfo[cid];

    OS_MutexObtain(pReadInfo->mutex);

    if (pReadInfo->size == 0)
    {
        pReadInfo->loading = false;
        OS_MutexRelease(pReadInfo->mutex);
        return pReadInfo->error;
    }

    pReadInfo->sync = true;
    OS_MutexRelease(pReadInfo->mutex);
    OS_SemaphoreWait(pReadInfo->semaphore);

    pReadInfo->loading = false;
    return pReadInfo->error;
}

void AddToQueue(Queue *pQ, int value)
{
    pQ->pMem[pQ->last] = value;
    pQ->last = (pQ->last + 1) % pQ->size;
}

int GetFirstInQueue(Queue *pQ)
{
    int value;

    if (pQ->first == pQ->last)
        return -1;

    value = pQ->pMem[pQ->first];
    return value;
}

void RemoveFirstInQueue(Queue *pQ)
{
    if (pQ->first == pQ->last)
        return;

    pQ->first = (pQ->first + 1) % pQ->size;
}

unsigned int CdStreamThread(void *data)
{
    volatile CdStreamReadInfo *pReadInfo;
    unsigned long BytesRead;
    int rtn;
    int32 i;

    while (true)
    {
        OS_SemaphoreWait(cdSemaphore);

        i = GetFirstInQueue(&gChannelRequestQ);
#ifdef SAMP_BUILD
        if (i < 0 || i >= gNumChannels)
            continue;
#endif
        pReadInfo = &gpReadInfo[i];
        pReadInfo->loading = true;

        if (pReadInfo->error == 0)
        {
#ifdef SAMP_BUILD
            if (pReadInfo->hImgFile == NULL)
            {
                pReadInfo->error = CDSTREAM_STATUS_READ_ERROR;
            }
            else
#endif
            {
#ifdef SAMP_BUILD
                bool isEncrypted =
                    (pReadInfo->imgIdx >= 0 && pReadInfo->imgIdx < MAX_CDIMAGES && gImgEncrypted[pReadInfo->imgIdx]);
                uint64_t logicalOffset = (uint64_t)pReadInfo->posn * CDSTREAM_SECTOR_SIZE;
                uint64_t fileOffset = logicalOffset + (isEncrypted ? RlImgCrypto::kHeaderSize : 0u);
                size_t byteLen = (size_t)pReadInfo->size * CDSTREAM_SECTOR_SIZE;
                OS_FileSetPosition(pReadInfo->hImgFile, (int)fileOffset);
                OSFileError err = OS_FileRead(pReadInfo->hImgFile, pReadInfo->pBuffer, (int)byteLen);
                if (err == OSFE_NoError && isEncrypted)
                {
                    RlImgCrypto::XorStream(pReadInfo->pBuffer, byteLen, gImgNonce[pReadInfo->imgIdx], logicalOffset);
                }
#else
                OS_FileSetPosition(pReadInfo->hImgFile, pReadInfo->posn * CDSTREAM_SECTOR_SIZE);
                OSFileError err =
                    OS_FileRead(pReadInfo->hImgFile, pReadInfo->pBuffer, pReadInfo->size * CDSTREAM_SECTOR_SIZE);
#endif

                if (err == OSFE_NoError)
                    pReadInfo->error = 0;
                else
                    pReadInfo->error = CDSTREAM_STATUS_READ_ERROR;
            }
        }

        RemoveFirstInQueue(&gChannelRequestQ);

        OS_MutexObtain(pReadInfo->mutex);
        pReadInfo->size = 0;
        if (pReadInfo->sync)
            OS_SemaphorePost(pReadInfo->semaphore);
        pReadInfo->loading = false;
        OS_MutexRelease(pReadInfo->mutex);
    }
}

void CdStreamRemoveImages()
{
    {
        int i;

        for (i = 0; i < gNumChannels; i++)
            CdStreamSync(i);
    }
}

void CdStreamSuspend()
{
}

void CdStreamResume()
{
}

int CdStreamOpen(const char *pFilename, bool bUseHardDrive)
{
    int i;

    for (i = 0; i < MAX_CDIMAGES; i++)
    {
        if (gImgHandleArray[i] == NULL)
            break;
    }

    // original bug: with all MAX_CDIMAGES slots in use, i is 32 and this writes past the end of gImgHandleArray
    OSFileError err = OS_FileOpen(OSFDA_Storage, &gImgHandleArray[i], pFilename, OSFAT_Read);

    if (gImgHandleArray[i] == NULL)
#ifdef SAMP_BUILD
        return -1;
#else
        return 0;
#endif

    strcpy(gCdImageNames[i], pFilename);

#ifdef SAMP_BUILD
    gImgEncrypted[i] = false;
    memset(gImgNonce[i], 0, RlImgCrypto::kNonceSize);
    {
        uint8_t prefix[20];
        if (OS_FileRead(gImgHandleArray[i], prefix, 20) == OSFE_NoError &&
            RlImgCrypto::ParseHeaderPrefix(prefix, gImgNonce[i]))
        {
            gImgEncrypted[i] = true;
        }
        OS_FileSetPosition(gImgHandleArray[i], 0);
    }
#endif

    // the handle is the image's index in the top 8 bits of a stream position
    return i << CDSTREAM_IMAGE_SHIFT;
}

bool CdStreamClose(int32 image)
{
    int32 i = image >> CDSTREAM_IMAGE_SHIFT;

    if (gImgHandleArray[i] == NULL)
        return false;

    OS_FileClose(gImgHandleArray[i]);
    gImgHandleArray[i] = NULL;
    gCdImageNames[i][0] = '\0';
#ifdef SAMP_BUILD
    gImgEncrypted[i] = false;
    memset(gImgNonce[i], 0, RlImgCrypto::kNonceSize);
#endif

    return true;
}
