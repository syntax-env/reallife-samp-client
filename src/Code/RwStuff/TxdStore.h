// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../Core/Endianness.h"
#include "../Core/dma.h"
#include "../Templates/Pool.h"
#include "../../RWMBR/SDK/src/batextur.h"
#include "../../RWMBR/SDK/src/plcore/bastream.h"

struct TextureDatabaseRuntime;

typedef struct
{
    RwTexDictionary *pTxd;  // 0x0
    int16 refCount;  // 0x4
    int16 parentId;  // 0x6
    uint32 m_hashKey;  // 0x8
    char name[20];  // 0xc
    char dbname[20];  // 0x20
    bool keepCPU;  // 0x34
} TxdDef;

// the texture dictionary slots (the streaming's RESOURCE_ID_COL - RESOURCE_ID_TXD) (name ours, not the original's
// (unconfirmed))
#define TXDSTORE_SIZE 5000

class CTxdStore
{
    static CPool<TxdDef, TxdDef> *ms_pTxdPool;
    static int32 ms_lastSlotFound;
    static TextureDatabaseRuntime *ms_storedDB;
    static TextureDatabaseRuntime *ms_curDB;
    static char ms_curName[64];
    static char ms_storedName[64];

public:
    static void Initialise();
    static void Shutdown();
    static void GameShutdown();
    static bool PluginAttach();
    static int32 AddTxdSlot(const char *pName, const char *dbName, bool keepCPU);
    static void RemoveTxdSlot(int32 index);
    static bool IsValidSlot(int32 index) { return ms_pTxdPool->GetSlot(index) != NULL; }
    static RwTexDictionary *GetTxd(int32 index) { return ms_pTxdPool->GetSlot(index)->pTxd; }
    static void SetTxd(int32 index, RwTexDictionary *newTxd) { ms_pTxdPool->GetSlot(index)->pTxd = newTxd; }
    static void SetParentTxdSlot(int32 index, int32 parent) { ms_pTxdPool->GetSlot(index)->parentId = parent; }
    static int32 GetParentTxdSlot(int32 index) { return ms_pTxdPool->GetSlot(index)->parentId; }
    static int32 FindTxdSlot(const char *pName);
    static int32 FindTxdSlotFromHashKey(const int32 hashKey);
    static void Create(int32 index);
    static bool LoadTxd(int32 index, const char *pFilename);
    static bool LoadTxd(int32 index, RwStream *pStream);
    static bool StartLoadTxd(int32 index, RwStream *pStream);
    static bool FinishLoadTxd(int32 index, RwStream *pStream);
    static void RemoveTxd(int32 index);
    static void SetCurrentTxd(int32 index, const char *dbOverride);
    static void PushCurrentTxd();
    static void PopCurrentTxd();
    static void AddRef(int32 index);
    static void RemoveRef(int32 index);
    static void RemoveRefWithoutDelete(int32 index);
    static int32 GetNumRefs(int32 index);
    static int32 GetSpecialTxdSlot(int32 index);
    static RwTexture *TxdStoreFindCB(const char *pTexname);

private:
    static void SetTxdParent(RwTexDictionary *pTxd, RwTexDictionary *pParent);
    static RwTexDictionary *GetTxdParent(RwTexDictionary *pTxd);
    static void SetupTxdParent(int32 index);
};
