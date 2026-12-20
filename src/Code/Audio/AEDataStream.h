#pragma once

#include <stddef.h>
#include "../../OSWrapper/OS_BASE/OS/OSFile.h"

struct tTrackHeader;

class CAEDataStream
{
    tTrackHeader *m_pHeader;
    OSFile m_File;
    char *m_pFileName;
    bool m_bInitialised;
    unsigned int m_cur;
    unsigned int m_start;
    unsigned int m_size;
    int m_ID;
    bool m_bEncrypted;
    long m_cRefs;

public:
    CAEDataStream(int, char *, int, int, bool);
    ~CAEDataStream();
    size_t FillBuffer(void *dest, size_t destSize);
    long GetCurrentPosition();
    int Seek(long pos, int whence);  // inline in AEDataStream.cpp
    int Close();  // inline in AEDataStream.cpp
    bool Initialise();
    int GetID() { return m_ID; }
    void SetHeader(tTrackHeader *pHeader) { m_pHeader = pHeader; }
    tTrackHeader *GetHeader() { return m_pHeader; }
    void SetStartOffset(unsigned long);
    void SetSize(unsigned long);
    unsigned long GetSize() { return m_size; }
};
