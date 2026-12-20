// Partial: declarations are added as decompiled units need them.
#pragma once

#include "dma.h"
#include "../../OSWrapper/OS_BASE/OS/OSFile.h"
#include "../../OSWrapper/arch64define.h"

class CFileMgr
{
public:
    static void Initialise();
    static void SetDir(const char *pDirName);
    static void SetDirMyDocuments();
    static OSFileDataArea fileDataArea;
    static void ChangeDir(const char *pDirName);
    static u_native LoadFile(const char *pFilename, uint8 *pBuffer, int32 bufferSize, const char *pReadString);
    static u_native OpenFile(const char *pFilename, const char *pReadString);
    static u_native OpenFileForWriting(const char *pFilename);
    static u_native OpenFileForAppending(const char *pFilename);
    static int32 Read_old(u_native id, char *pData, int32 size);
    static int32 ReadBytes(u_native id, char *pData, int32 size);
    // the DWARF has a local err; the return value is from CAEBankLoader's users (the bytes read, or 0 on an error)
    template <typename T>
    static int32 ReadEndian(u_native id, T *pData, int32 count)
    {
        OSFileError err = OS_FileRead((OSFile)id, pData, sizeof(T) * count);
        if (err != OSFE_NoError)
            return 0;
        return sizeof(T) * count;
    }
    template <typename T>
    static int32 ReadNoEndian(u_native id, T *pData, int32 count)
    {
        OSFileError err = OS_FileRead((OSFile)id, pData, sizeof(T) * count);
        if (err != OSFE_NoError)
            return 0;
        return sizeof(T) * count;
    }
    static int32 Write(u_native id, char *pData, int32 size);
    static int32 Tell(u_native id);
    static bool Seek(u_native id, int32 offset, int32 origin);
    static bool ReadLine(u_native id, char *pLine, int32 maxLen);
    static int32 GetTotalSize(u_native id);
    static int32 CloseFile(u_native id);
    static void InitCdSystem();
    static void InitCd();
    static int32 IsDVDDualLayer() { return ms_dualLayer; }
    static uint32 GetDVDLayer1Start();
    static int32 GetCdError();
    static const char *GetCdErrorString(int32 err);
    static bool GetCdFile(const char *pFilename, uint32 &posn, uint32 &size);
    static int32 ReadCd(uint32 sector, char *pData, uint32 size);
    static bool SyncCd();
    static int GetErrorReadWrite(u_native FileHandle);
    static char *GetRootDirectory();
    static char *GetCurrentDirectory();
    // private in the DWARF, yet OSWOpenFile (a free function in FileMgr.cpp) reads ms_dirName; the DWARF has no
    // friend entries, so how the original allowed it is unconfirmed
    friend OSFileError OSWOpenFile(OSFileDataArea area, OSFile *intoFile, const char *filename, OSFileAccessType type);
    // private in the DWARF, yet CStreaming::GetCdImageOffset reads ms_layerStart (friend unconfirmed, as above)
    friend class CStreaming;
private:
    static char ms_rootDirName[128];
    static char ms_dirName[128];
    static int32 ms_dualLayer;
    static uint32 ms_layerStart;
};
