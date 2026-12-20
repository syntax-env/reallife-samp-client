#pragma once

#include "../Core/Endianness.h"
#include "../Core/dma.h"

class CBaseModelInfo;

// the model indices the accelerator's file holds: name ours, not the original's (unconfirmed)
#define NUM_MODEL_INFO_IDS 20550

// Speeds up the model lookups by name while the game's data loads: the first run records each lookup's model index,
// in order, to a file (EndOfLoadPhase); later runs read them back and only check each one's hash key
// (CModelInfo::GetModelInfoFast)
class CModelInfoAccelerator
{
    uint16 *m_pArrayModelInfoIds;
    uint16 m_nModelInfosAdded;
    char m_FileName[20];
    bool m_bHasRun;
    bool m_bFileFound;
    void AllocModelInfoIds();
    void FreeModelInfoIds();
    bool GetModelInfoIdFile();
    void EndOfLoadPhase();
    void AddModelInfoId(uint16 id);
public:
    CModelInfoAccelerator();
    ~CModelInfoAccelerator();
    void Init();
    void Begin(char *pFileName);
    void End(char *pFileName);
    uint16 GetNextModelInfoId();
    void GetEntry(CBaseModelInfo **ppModelInfo, int32 *pIndex, char *pName);
};
