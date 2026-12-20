#include "AEMP3TrackLoader.h"
#include "AEDataStream.h"
#include "../Core/fileMgr.h"
#include "../RwStuff/MemoryMgr.h"
#include "../MSVC PC files/msvc_pch_emu.h"
#include "../../OSWrapper/OS_BASE/LIB/LIBZipFile.h"
#include "../../OSWrapper/OS_BASE/OS/OSFile.h"
#include <stdio.h>
#include <string.h>

template <typename T>
void SwapEndianness(T *pData);

template <>
void SwapEndianness(tTrackLookup *pData)
{
}

CAEMP3TrackLoader::CAEMP3TrackLoader()
    : m_bInitialised(false)
{
}

CAEMP3TrackLoader::~CAEMP3TrackLoader()
{
    if (m_bInitialised)
    {
        CMemoryMgr::Free(m_pTrackLookupTable);
        CMemoryMgr::Free(m_pStreamPackTable);

        CFileMgr::CloseFile(headerFile);
        headerFile = 0;
    }
}

bool CAEMP3TrackLoader::Initialise()
{
    char *fileName;

    if (!LoadStreamPackTable())
        return false;

    if (!LoadTrackLookupTable())
        return false;

    headerFile = CFileMgr::OpenFile("AUDIO/CONFIG/TRKHEAD.DAT", "rb");
    if (headerFile == 0)
        return false;

    m_bInitialised = true;

    return true;
}

bool CAEMP3TrackLoader::LoadStreamPackTable()
{
    OSFile file = NULL;
    OSFileError err = OS_FileOpen(OSFDA_Storage, &file, "AUDIO\\CONFIG\\STRMPAKS.DAT", OSFAT_Read);
    if (err != OSFE_NoError)
        return false;

    DWORD dwSize = OS_FileSize(file);

    m_pStreamPackTable = (tStreamPackFile *)CMemoryMgr::Malloc(dwSize);

    OS_FileRead(file, m_pStreamPackTable, dwSize);

    OS_FileClose(file);

    m_numPacks = dwSize / sizeof(tStreamPackFile);
    zipFiles.AddZeroed(m_numPacks);
    zipFiles.Shrink();

    return true;
}

bool CAEMP3TrackLoader::LoadTrackLookupTable()
{
    DWORD dwSize, read;

    OSFile file = NULL;
    OSFileError err = OS_FileOpen(OSFDA_Storage, &file, "AUDIO\\CONFIG\\TRAKLKUP.DAT", OSFAT_Read);
    if (err != OSFE_NoError)
        return false;

    dwSize = OS_FileSize(file);

    m_pTrackLookupTable = (tTrackLookup *)CMemoryMgr::Malloc(dwSize);

    read = OS_FileRead(file, m_pTrackLookupTable, dwSize);

    OS_FileClose(file);

    for (unsigned int i = 0; i < dwSize / sizeof(tTrackLookup); i++)
        SwapEndianness(&m_pTrackLookupTable[i]);

    m_numTracks = dwSize / sizeof(tTrackLookup);

    return true;
}

CAEDataStream *CAEMP3TrackLoader::GetDataStream(unsigned int TrackID)
{
    char *fileName;
    int len;
    tTrackHeader *header;

    if (TrackID >= m_numTracks)
        return NULL;

    tTrackLookup &lookup = m_pTrackLookupTable[TrackID];

    if (lookup.PackFile > m_numPacks)
        return NULL;

    // The DWARF's `int len` (line 149): arm64 sign-extends `len + 25` for new[]
    len = strlen(m_pStreamPackTable[lookup.PackFile].BaseFilename);
    fileName = new char[len + 25];
    strcpy(fileName, "AUDIO\\STREAMS\\");
    strcat(fileName, m_pStreamPackTable[lookup.PackFile].BaseFilename);
    strcat(fileName, ".osw");

    if (zipFiles[lookup.PackFile] == NULL)
        zipFiles[lookup.PackFile] = ZIP_FileCreate(fileName);

    ZIPFile *streamZip = zipFiles[lookup.PackFile];

    int indexInPack = 0;
    for (unsigned int i = 0; i < m_numTracks; i++)
    {
        if (m_pTrackLookupTable[i].PackFile == lookup.PackFile &&
            m_pTrackLookupTable[i].FileOffset <= lookup.FileOffset)
            indexInPack++;
    }

    char trackNm[MP3_TRACK_FILENAME_SIZE];
    snprintf(trackNm, sizeof(trackNm), "Track_%03d.mp3", indexInPack);
    int trackFileIdx = streamZip->Find(trackNm);

    if (trackFileIdx == -1)
        return NULL;

    unsigned int entryOffset = streamZip->GetEntryOffset(trackFileIdx);
    unsigned int entryLength = streamZip->GetEntryLength(trackFileIdx);

    CAEDataStream *stream = new CAEDataStream(TrackID, fileName, entryOffset, entryLength, false);
    CFileMgr::SetDir("");
    if (!stream->Initialise())
    {
        delete stream;
        return NULL;
    }

    {
        header = new tTrackHeader;
        CFileMgr::Seek(headerFile, TrackID * sizeof(tTrackHeader), 0);
        CFileMgr::ReadEndian(headerFile, header, 1);

        tBeatInfoBeat ShortBeatInfoList[MAX_TRACK_BEATS];
        if (header->BeatInfoList[0].Type != 0)
        {
            unsigned int nCurBeat = 0;
            unsigned int nEndBeat = 0;
            for (unsigned int nDX = 0; nDX < MAX_TRACK_BEATS; nDX++)
            {
                if (header->BeatInfoList[nDX].Type == 33)
                {
                    ShortBeatInfoList[nCurBeat] = header->BeatInfoList[nDX];
                    nEndBeat = nCurBeat + 1;
                    break;
                }

                if (!(nDX & 1))
                {
                    ShortBeatInfoList[nCurBeat] = header->BeatInfoList[nDX];
                    nCurBeat++;
                }
            }

            for (; nEndBeat < MAX_TRACK_BEATS; nEndBeat++)
            {
                ShortBeatInfoList[nEndBeat].Time = -1;
                ShortBeatInfoList[nEndBeat].Type = 0;
            }

            memcpy(header->BeatInfoList, ShortBeatInfoList, sizeof(ShortBeatInfoList));
        }
    }

    stream->SetHeader(header);
    stream->Seek(0, SEEK_SET);

    return stream;
}
