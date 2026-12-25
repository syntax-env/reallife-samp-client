#include "modelinfoaccel.h"
#include "ModelInfo.h"
#include "../Core/fileMgr.h"
#include <string.h>

CModelInfoAccelerator gModelInfoAccelerator;

CModelInfoAccelerator::CModelInfoAccelerator()
{
    Init();
}

CModelInfoAccelerator::~CModelInfoAccelerator()
{
}

void CModelInfoAccelerator::Init()
{
    m_nModelInfosAdded = 0;
    m_bFileFound = false;
    m_pArrayModelInfoIds = NULL;
    m_bHasRun = false;
    strcpy(m_FileName, "");
}

bool CModelInfoAccelerator::GetModelInfoIdFile()
{
#ifdef SAMP_BUILD
    // Custom IDE/IMG archives (samp.ide, reallife.ide, reallife.img) change across updates;
    // reading a stale MODELS\MINFO.BIN maps DFFs to wrong model IDs and corrupts streaming.
    m_bFileFound = false;
    AllocModelInfoIds();
    return false;
#else
    u_native fd = CFileMgr::OpenFile(m_FileName, "rb");

    m_bFileFound = (fd != 0);

    AllocModelInfoIds();

    if (fd)
    {
        // the DWARF has sizeRead (41100) and an unused readSize; the count passed is NUM_MODEL_INFO_IDS
        int32 sizeRead = NUM_MODEL_INFO_IDS * sizeof(uint16);
        int32 readSize = CFileMgr::ReadEndian(fd, m_pArrayModelInfoIds, sizeRead / sizeof(uint16));

        CFileMgr::CloseFile(fd);
    }

    return m_bFileFound;
#endif
}

void CModelInfoAccelerator::EndOfLoadPhase()
{
#ifndef SAMP_BUILD
    if (!m_bFileFound)
    {
        u_native fd = CFileMgr::OpenFileForWriting(m_FileName);

        if (fd)
        {
            // the DWARF has sizeWrite (41100) and an unused writeSize
            int32 sizeWrite = NUM_MODEL_INFO_IDS * sizeof(uint16);
            int32 writeSize = CFileMgr::Write(fd, (char *)m_pArrayModelInfoIds, sizeWrite);

            CFileMgr::CloseFile(fd);
        }
    }
#endif

    FreeModelInfoIds();
}

void CModelInfoAccelerator::AddModelInfoId(uint16 id)
{
    m_pArrayModelInfoIds[m_nModelInfosAdded] = id;
    m_nModelInfosAdded++;
}

uint16 CModelInfoAccelerator::GetNextModelInfoId()
{
    uint16 id = m_pArrayModelInfoIds[m_nModelInfosAdded];
    m_nModelInfosAdded++;
    return id;
}

void CModelInfoAccelerator::AllocModelInfoIds()
{
    m_pArrayModelInfoIds = new uint16[NUM_MODEL_INFO_IDS];

    memset(m_pArrayModelInfoIds, 0, NUM_MODEL_INFO_IDS * sizeof(uint16));
}

void CModelInfoAccelerator::FreeModelInfoIds()
{
    delete[] m_pArrayModelInfoIds;
    m_pArrayModelInfoIds = NULL;
}

void CModelInfoAccelerator::GetEntry(CBaseModelInfo **ppModelInfo, int32 *pIndex, char *pName)
{
    if (m_bFileFound)
    {
        *ppModelInfo = CModelInfo::GetModelInfoFast(this, pName, pIndex);
    }
    else
    {
        *ppModelInfo = CModelInfo::GetModelInfo(pName, pIndex);

        if (*ppModelInfo)
            AddModelInfoId(*pIndex);
        else
            AddModelInfoId(-1);  // not found: GetModelInfoFast finds nothing for it either
    }
}

void CModelInfoAccelerator::Begin(char *pFileName)
{
    strcpy(m_FileName, pFileName);

    if (!m_bHasRun)
        GetModelInfoIdFile();
}

void CModelInfoAccelerator::End(char *pFileName)
{
    if (m_bHasRun)
        return;

    gModelInfoAccelerator.EndOfLoadPhase();
    m_bHasRun = true;
}
