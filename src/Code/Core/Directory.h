#pragma once

#include "dma.h"

class CDirectory
{
public:
    struct DirectoryInfo
    {
        uint32 posn;
        uint16 size;
        uint16 realSize;
        char name[24];
    };
private:
    CDirectory::DirectoryInfo *m_pDirInfo;
    int32 m_size;
    int32 m_number;
    bool m_bOwnBuffer;
public:
    CDirectory();
    CDirectory(int32);
    ~CDirectory();
    void Init(int32 size, void *pBuffer);
    void AddItem(const CDirectory::DirectoryInfo &dirInfo);
    void ReadDirFile(const char *pFilename);
    bool WriteDirFile(const char *pFilename);
    bool FindItem(const char *pFilename, uint32 &posn, uint32 &size);
    bool FindItem(uint32 key, uint32 &posn, uint32 &size);
    CDirectory::DirectoryInfo *FindItem(const char *pFilename);
    // inline: CutsceneMgr_overlay.cpp's copy is at Directory.h:37
    void Empty() { m_number = 0; }
    // inline: CutsceneMgr.cpp's copy is at Directory.h:38
    bool IsEmpty() { return m_number == 0; }
};
