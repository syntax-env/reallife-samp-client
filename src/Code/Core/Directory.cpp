#include "Directory.h"
#include "fileMgr.h"
#include "KeyGen.h"
#include <stdio.h>
#include <strings.h>

CDirectory::CDirectory()
{
    m_pDirInfo = NULL;
    m_size = 0;
    m_number = 0;
}

CDirectory::CDirectory(int32 size)
{
    m_size = size;
    m_number = 0;
    m_pDirInfo = new DirectoryInfo[size];
    m_bOwnBuffer = true;
}

CDirectory::~CDirectory()
{
    if (m_pDirInfo && m_bOwnBuffer)
        delete[] m_pDirInfo;
}

void CDirectory::Init(int32 size, void *pBuffer)
{
    // in the order of the line table's columns (lines 44 to 47 in both builds)
    m_number = 0;
    m_size = size;
    m_pDirInfo = (DirectoryInfo *)pBuffer;
    m_bOwnBuffer = false;
}

void CDirectory::AddItem(const CDirectory::DirectoryInfo &dirInfo)
{
    if (m_number < m_size)
        m_pDirInfo[m_number++] = dirInfo;
#ifndef SAMP_BUILD
    else
        printf("Too many objects without modelinfo structures\n");
#endif
}

// A .dir/.img directory: a 4-byte tag, the entry count, then the entries
void CDirectory::ReadDirFile(const char *pFilename)
{
    u_native fid = CFileMgr::OpenFile(pFilename, "rb");
    DirectoryInfo info;
    char tag[5] = "";
    int32 numEntries;
    CFileMgr::ReadBytes(fid, tag, 4);
    CFileMgr::ReadEndian(fid, &numEntries, 1);
    while (numEntries--)
    {
        CFileMgr::ReadEndian(fid, &info, 1);
        AddItem(info);
    }
    CFileMgr::CloseFile(fid);
}

bool CDirectory::WriteDirFile(const char *pFilename)
{
    u_native fid = CFileMgr::OpenFileForWriting(pFilename);
    int32 size = CFileMgr::Write(fid, (char *)m_pDirInfo, m_number * sizeof(DirectoryInfo));
    CFileMgr::CloseFile(fid);
    return size == m_number * sizeof(DirectoryInfo);
}

CDirectory::DirectoryInfo *CDirectory::FindItem(const char *pFilename)
{
    int32 i;

    for (i = 0; i < m_number; i++)
    {
        if (!strcasecmp(m_pDirInfo[i].name, pFilename))
            return &m_pDirInfo[i];
    }
    return NULL;
}

bool CDirectory::FindItem(const char *pFilename, uint32 &posn, uint32 &size)
{
    DirectoryInfo *pDirInfo = FindItem(pFilename);
    if (pDirInfo)
    {
        size = pDirInfo->size;
        posn = pDirInfo->posn;
        return true;
    }
    return false;
}

bool CDirectory::FindItem(uint32 key, uint32 &posn, uint32 &size)
{
    int32 i;

    for (i = 0; i < m_number; i++)
    {
        uint32 key2 = CKeyGen::GetUppercaseKey(m_pDirInfo[i].name);
        if (key == key2)
        {
            size = m_pDirInfo[i].size;
            posn = m_pDirInfo[i].posn;
            return true;
        }
    }
    return false;
}
