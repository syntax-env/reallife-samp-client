#include "TxdStore.h"
#include "../Core/KeyGen.h"
#include "../../RWMBR/SDK/os/mbr/ostypes.h"
#include "../../RWMBR/SDK/src/texdb/batexdb.h"
#include <string.h>

#define rwID_TXDPARENTPLUGIN 0x0253F2F5

CPool<TxdDef, TxdDef> *CTxdStore::ms_pTxdPool;
TextureDatabaseRuntime *CTxdStore::ms_curDB;
TextureDatabaseRuntime *CTxdStore::ms_storedDB;
char CTxdStore::ms_curName[64];
char CTxdStore::ms_storedName[64];
int32 CTxdStore::ms_lastSlotFound;

static RwInt32 ms_txdPluginOffset;
static int16 gSpecialSlots[4];

void *TxdParentConstructor(void *pTxd, RwInt32 offset, RwInt32 size)
{
    *(RwTexDictionary **)((RwUInt8 *)pTxd + ms_txdPluginOffset) = NULL;
    return pTxd;
}

void *TxdParentDestructor(void *pTxd, RwInt32 offset, RwInt32 size)
{
    return pTxd;
}

void *TxdParentCopyConstructor(void *pDestTxd, const void *pSrcTxd, RwInt32 offset, RwInt32 size)
{
    *(RwTexDictionary **)((RwUInt8 *)pDestTxd + ms_txdPluginOffset) =
        *(RwTexDictionary *const *)((const RwUInt8 *)pSrcTxd + ms_txdPluginOffset);
    return pDestTxd;
}

RwTexture *TxdStoreLoadCB(const char *pTexname, const char *pMaskName);

void CTxdStore::Initialise()
{
    if (ms_pTxdPool == NULL)
        ms_pTxdPool = new CPool<TxdDef, TxdDef>(TXDSTORE_SIZE, "TexDictionary");

    for (int32 i = 0; i < 4; i++)
        gSpecialSlots[i] = AddTxdSlot("*", "player", false);

    RwTextureSetFindCallBack(TxdStoreFindCB);
    RwTextureSetReadCallBack(TxdStoreLoadCB);
}

bool CTxdStore::PluginAttach()
{
    int plugInSize = sizeof(RwTexDictionary *);
    ms_txdPluginOffset = RwTexDictionaryRegisterPlugin(plugInSize, rwID_TXDPARENTPLUGIN, TxdParentConstructor,
                                                       TxdParentDestructor, TxdParentCopyConstructor);

    return ms_txdPluginOffset != -1;
}

void CTxdStore::Shutdown()
{
    if (ms_pTxdPool)
        delete ms_pTxdPool;
}

void CTxdStore::GameShutdown()
{
    for (int32 i = 0; i < TXDSTORE_SIZE; i++)
    {
        if (IsValidSlot(i) && GetNumRefs(i) == 0)
            RemoveTxdSlot(i);
    }
}

int32 CTxdStore::AddTxdSlot(const char *pName, const char *dbName, bool keepCPU)
{
    TxdDef *pTxdDef = ms_pTxdPool->New();

    pTxdDef->pTxd = NULL;
    pTxdDef->refCount = 0;
    pTxdDef->parentId = -1;

    pTxdDef->keepCPU = keepCPU;

    pTxdDef->m_hashKey = CKeyGen::GetUppercaseKey(pName);

    strcpy(pTxdDef->name, pName);

    strcpy(pTxdDef->dbname, dbName);

    return ms_pTxdPool->GetJustIndex(pTxdDef);
}

void CTxdStore::RemoveTxdSlot(int32 index)
{
    TxdDef *pTxdDef = ms_pTxdPool->GetSlot(index);

    if (pTxdDef->pTxd)
        RwTexDictionaryDestroy(pTxdDef->pTxd);

    ms_pTxdPool->Delete(ms_pTxdPool->GetSlot(index));
}

int32 CTxdStore::FindTxdSlot(const char *pName)
{
    TxdDef *pTxdDef;
    uint32 key = CKeyGen::GetUppercaseKey(pName);

    for (int32 i = ms_lastSlotFound; i >= 0; i--)
    {
        pTxdDef = ms_pTxdPool->GetSlot(i);

        if (pTxdDef && pTxdDef->m_hashKey == key)
        {
            ms_lastSlotFound = i;
            return i;
        }
    }

    for (int32 i = ms_lastSlotFound + 1; i < ms_pTxdPool->GetSize(); i++)
    {
        pTxdDef = ms_pTxdPool->GetSlot(i);

        if (pTxdDef && pTxdDef->m_hashKey == key)
        {
            ms_lastSlotFound = i;
            return i;
        }
    }

    return -1;
}

int32 CTxdStore::FindTxdSlotFromHashKey(const int32 hashKey)
{
    TxdDef *pTxdDef;

    for (int32 i = 0; i < ms_pTxdPool->GetSize(); i++)
    {
        pTxdDef = ms_pTxdPool->GetSlot(i);

        if (pTxdDef && pTxdDef->m_hashKey == hashKey)
            return i;
    }

    return -1;
}

bool CTxdStore::LoadTxd(int32 index, const char *pFilename)
{
    return true;
}

void CTxdStore::SetupTxdParent(int32 index)
{
    TxdDef *pTxdDef = ms_pTxdPool->GetSlot(index);

    if (pTxdDef->parentId != -1)
    {
        TxdDef *pParentTxdDef = ms_pTxdPool->GetSlot(pTxdDef->parentId);

        SetTxdParent(pTxdDef->pTxd, pParentTxdDef->pTxd);
        AddRef(pTxdDef->parentId);
    }
}

bool CTxdStore::LoadTxd(int32 index, RwStream *pStream)
{
    return true;
}

bool CTxdStore::StartLoadTxd(int32 index, RwStream *pStream)
{
    return true;
}

bool CTxdStore::FinishLoadTxd(int32 index, RwStream *pStream)
{
    return true;
}

void CTxdStore::Create(int32 index)
{
    TxdDef *pTxdDef = ms_pTxdPool->GetSlot(index);

    pTxdDef->pTxd = RwTexDictionaryCreate();
}

RwTexture *RemoveIfRefCountIsGreaterThanOne(RwTexture *pTexture, void *pData)
{
    if (pTexture->refCount > 1)
    {
        RwTextureDestroy(pTexture);
        RwTexDictionaryRemoveTexture(pTexture);
    }

    return pTexture;
}

void CTxdStore::RemoveTxd(int32 index)
{
    TxdDef *pTxdDef = ms_pTxdPool->GetSlot(index);

    if (pTxdDef->pTxd)
    {
        RwTexDictionaryForAllTextures(pTxdDef->pTxd, RemoveIfRefCountIsGreaterThanOne, NULL);
        RwTexDictionaryDestroy(pTxdDef->pTxd);
    }

    if (pTxdDef->parentId != -1)
        RemoveRef(pTxdDef->parentId);

    pTxdDef->pTxd = NULL;
}

void CTxdStore::SetCurrentTxd(int32 index, const char *dbOverride)
{
    TxdDef *pTxdDef = ms_pTxdPool->GetSlot(index);

    TextureDatabaseRuntime *db = TextureDatabaseRuntime::GetDatabase(dbOverride ? dbOverride : pTxdDef->dbname);

    if (ms_curDB != db)
    {
        if (ms_curDB && ms_curDB->name[0] != 't')
            TextureDatabaseRuntime::Unregister(ms_curDB);

        TextureDatabaseRuntime::Register(db);
        ms_curDB = db;
    }

    TextureDatabaseRuntime::SetParentName(pTxdDef->name);

    strcpy(ms_curName, pTxdDef->name);
}

void CTxdStore::PushCurrentTxd()
{
    ms_storedDB = ms_curDB;
    strcpy(ms_storedName, ms_curName);
}

void CTxdStore::PopCurrentTxd()
{
    if (ms_storedDB != ms_curDB)
    {
        if (ms_curDB && ms_curDB->name[0] != 't')
            TextureDatabaseRuntime::Unregister(ms_curDB);

        if (ms_storedDB)
            TextureDatabaseRuntime::Register(ms_storedDB);

        ms_curDB = ms_storedDB;
    }

    ms_storedDB = NULL;

    TextureDatabaseRuntime::SetParentName(ms_storedName);

    strcpy(ms_curName, ms_storedName);
}

void CTxdStore::AddRef(int32 index)
{
    TxdDef *pTxdDef = ms_pTxdPool->GetSlot(index);

    pTxdDef->refCount++;
}

void CTxdStore::RemoveRef(int32 index)
{
    TxdDef *pTxdDef = ms_pTxdPool->GetSlot(index);

    pTxdDef->refCount--;
}

void CTxdStore::RemoveRefWithoutDelete(int32 index)
{
    TxdDef *pTxdDef = ms_pTxdPool->GetSlot(index);

    pTxdDef->refCount--;
}

int32 CTxdStore::GetNumRefs(int32 index)
{
    TxdDef *pTxdDef = ms_pTxdPool->GetSlot(index);

    return pTxdDef->refCount;
}

int32 CTxdStore::GetSpecialTxdSlot(int32 index)
{
    return gSpecialSlots[index];
}

void CTxdStore::SetTxdParent(RwTexDictionary *pTxd, RwTexDictionary *pParent)
{
    *(RwTexDictionary **)((RwUInt8 *)pTxd + ms_txdPluginOffset) = pParent;
}

RwTexDictionary *CTxdStore::GetTxdParent(RwTexDictionary *pTxd)
{
    return *(RwTexDictionary **)((RwUInt8 *)pTxd + ms_txdPluginOffset);
}

RwTexture *TxdStoreLoadCB(const char *pTexname, const char *pMaskName)
{
    return NULL;
}

RwTexture *CTxdStore::TxdStoreFindCB(const char *pTexname)
{
    RwTexture *tryTex;
#ifdef SAMP_BUILD
    if (TextureDatabaseRuntime *reallifeDB = TextureDatabaseRuntime::GetDatabase("reallife"))
    {
        if (!TextureDatabaseRuntime::IsRegistered(reallifeDB))
        {
            TextureDatabaseRuntime::Register(reallifeDB);
            tryTex = TextureDatabaseRuntime::GetTexture(pTexname);
            TextureDatabaseRuntime::Unregister(reallifeDB);

            if (tryTex)
                return tryTex;
        }
    }
#endif
    TextureDatabaseRuntime *intDB = TextureDatabaseRuntime::GetDatabase("gta_int");
    TextureDatabaseRuntime *mainDB = TextureDatabaseRuntime::GetDatabase("gta3");

    if (!TextureDatabaseRuntime::IsRegistered(intDB))
    {
        TextureDatabaseRuntime::Register(intDB);
        tryTex = TextureDatabaseRuntime::GetTexture(pTexname);
        TextureDatabaseRuntime::Unregister(intDB);

        if (tryTex)
            return tryTex;
    }

    if (!TextureDatabaseRuntime::IsRegistered(mainDB))
    {
        TextureDatabaseRuntime::Register(mainDB);
        tryTex = TextureDatabaseRuntime::GetTexture(pTexname);
        TextureDatabaseRuntime::Unregister(mainDB);

        if (tryTex)
            return tryTex;
    }

#ifdef SAMP_BUILD
    if (TextureDatabaseRuntime *sampDB = TextureDatabaseRuntime::GetDatabase("samp"))
    {
        if (!TextureDatabaseRuntime::IsRegistered(sampDB))
        {
            TextureDatabaseRuntime::Register(sampDB);
            tryTex = TextureDatabaseRuntime::GetTexture(pTexname);
            TextureDatabaseRuntime::Unregister(sampDB);

            if (tryTex)
                return tryTex;
        }
    }
#endif

    RwTexDictionary *pCurrent = RwTexDictionaryGetCurrent();

    while (pCurrent)
    {
        RwTexture *pTexture = RwTexDictionaryFindNamedTexture(pCurrent, pTexname);

        if (pTexture)
            return pTexture;

        pCurrent = GetTxdParent(pCurrent);
    }

    return NULL;
}
