#include "AEBankLoader.h"
#include "../Core/fileMgr.h"
#include "../MSVC PC files/msvc_pch_emu.h"

CAEBankLoader::CAEBankLoader()
{
    m_bInitialised = false;
}

CAEBankLoader::~CAEBankLoader()
{
    if (m_bInitialised)
    {
        delete[] m_pBankSlotData;
        delete[] m_pBankLookupData;
    }
}

Bool8 CAEBankLoader::Initialise()
{
    if (!LoadBankSlotFile())
        return false;

    if (!LoadBankLookupFile())
        return false;

    if (!LoadSFXPakLookupFile())
        return false;

    m_bInitialised = true;

    return true;
}

Bool8 CAEBankLoader::LoadBankSlotFile()
{
    DWORD dwFileSize = 0, dwBytesRead = 0;

    u_native hFile = CFileMgr::OpenFile("AUDIO\\CONFIG\\BANKSLOT.DAT", "rb");

    if (hFile == 0)
        return false;

    dwFileSize = CFileMgr::GetTotalSize(hFile);

    if (dwFileSize <= 2)
    {
        CFileMgr::CloseFile(hFile);
        return false;
    }

    CFileMgr::ReadEndian(hFile, &m_nBankSlotCount, 1);

    m_pBankSlotData = new tBankSlot[m_nBankSlotCount];

    // `sizeof(Int16)` (the count's size; the columns leave 13 characters for it) makes the size 64-bit on arm64
    dwBytesRead = CFileMgr::ReadEndian(hFile, m_pBankSlotData, (dwFileSize - sizeof(Int16)) / sizeof(tBankSlot));

    if ((dwFileSize - sizeof(Int16)) != dwBytesRead)
    {
        CFileMgr::CloseFile(hFile);
        delete[] m_pBankSlotData;
        m_pBankSlotData = NULL;
        return false;
    }

    CFileMgr::CloseFile(hFile);

    return true;
}

Bool8 CAEBankLoader::LoadBankLookupFile()
{
    DWORD dwFileSize = 0, dwBytesRead = 0;
    u_native hFile = CFileMgr::OpenFile("AUDIO\\CONFIG\\BANKLKUP.DAT", "rb");

    if (hFile == 0)
        return false;

    dwFileSize = CFileMgr::GetTotalSize(hFile);

    if (dwFileSize == 0)
    {
        CFileMgr::CloseFile(hFile);
        return false;
    }

    m_nBankCount = dwFileSize / sizeof(tBankLookup);
    m_pBankLookupData = new tBankLookup[m_nBankCount];

    dwBytesRead = CFileMgr::ReadEndian(hFile, m_pBankLookupData, m_nBankCount);

    if (dwFileSize != dwBytesRead)
    {
        delete[] m_pBankLookupData;
        m_pBankLookupData = NULL;
        CFileMgr::CloseFile(hFile);
        return false;
    }

    CFileMgr::CloseFile(hFile);

    return true;
}

Bool8 CAEBankLoader::LoadSFXPakLookupFile()
{
    DWORD dwFileSize = 0, dwBytesRead = 0;

    u_native hFile = CFileMgr::OpenFile("AUDIO\\CONFIG\\PAKFILES.DAT", "rb");

    if (hFile == 0)
        return false;

    dwFileSize = CFileMgr::GetTotalSize(hFile);
    if (dwFileSize == 0)
    {
        CFileMgr::CloseFile(hFile);
        return false;
    }

    m_nSfxPakCount = dwFileSize / sizeof(tSfxPackFile);
    m_pSfxPakLookupData = new tSfxPackFile[m_nSfxPakCount];

    dwBytesRead = CFileMgr::ReadEndian(hFile, m_pSfxPakLookupData, m_nSfxPakCount);

    if (dwFileSize != dwBytesRead)
    {
        CFileMgr::CloseFile(hFile);
        delete[] m_pSfxPakLookupData;
        m_pSfxPakLookupData = NULL;
        return false;
    }

    CFileMgr::CloseFile(hFile);

    return true;
}

tBankLookup *CAEBankLoader::GetBankLookup(UInt16 BankID)
{
    if (m_bInitialised)
    {
        if (BankID < m_nBankCount)
            return &m_pBankLookupData[BankID];
    }

    return NULL;
}
