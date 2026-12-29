#include "ColAccel.h"
#include "../Core/Entity.h"
#include "../Core/Pools.h"
#include "../Core/fileMgr.h"
#include "../ModelInfo/ModelInfo.h"

extern bool bDontBuildPaths;

CColAccel::CacheState CColAccel::m_iCacheState;
char *CColAccel::mp_cCacheName = "CINFO.BIN";
CColAccelItem *CColAccel::mp_caccColItems;
int32 CColAccel::m_iNumColItems;
int32 CColAccel::m_iCachingColSize;
CIplAccelItem *CColAccel::mp_caccIPLItems;
int32 CColAccel::m_iNumIPLItems;
int32 CColAccel::m_iCachingIPLSize = 20000;
int32 CColAccel::m_iNumSections;
int32 *CColAccel::m_iSectionSize;
IplDef *CColAccel::m_iplDefs;
CColDefAccelItem *CColAccel::m_colBounds;
int32 CColAccel::m_iNumColBounds;
#ifdef SAMP_BUILD
static int32 s_iLoadedColBounds = 0;
#endif

void CColAccel::startCache()
{
    m_iCachingColSize = CPools::GetColModelPool().GetSize();

    m_iSectionSize = new int32[MAX_IPL_SECTIONS];
    m_iplDefs = new IplDef[MAX_IPLDEFS];
    m_colBounds = new CColDefAccelItem[MAX_COL_DEFS];

    u_native fd = CFileMgr::OpenFile(mp_cCacheName, "r");

    if (fd == 0 || !bDontBuildPaths)
    {
        mp_caccColItems = new CColAccelItem[m_iCachingColSize];
        mp_caccIPLItems = new CIplAccelItem[m_iCachingIPLSize];
        m_iNumIPLItems = 0;

        m_iCacheState = STATE_SAVING;

        if (fd)
            CFileMgr::CloseFile(fd);
        return;
    }

    int32 readSize = MAX_IPLDEFS * sizeof(IplDef);  // DWARF: const 13312, unused
    int32 inputSize;

    CFileMgr::ReadEndian(fd, &m_iNumColItems, 1);
    mp_caccColItems = new CColAccelItem[m_iNumColItems];
    CFileMgr::ReadEndian(fd, mp_caccColItems, m_iNumColItems);

    CFileMgr::ReadEndian(fd, &m_iNumSections, 1);
    CFileMgr::ReadEndian(fd, m_iSectionSize, m_iNumSections);

    CFileMgr::ReadEndian(fd, m_iplDefs, MAX_IPLDEFS);

    CFileMgr::ReadEndian(fd, &m_iNumColBounds, 1);
#ifdef SAMP_BUILD
    if (m_iNumColBounds < 0)
        m_iNumColBounds = 0;
    if (m_iNumColBounds > MAX_COL_DEFS)
        m_iNumColBounds = MAX_COL_DEFS;
    s_iLoadedColBounds = m_iNumColBounds;
#endif
    CFileMgr::ReadEndian(fd, m_colBounds, m_iNumColBounds);

    CFileMgr::ReadEndian(fd, &m_iNumIPLItems, 1);
    mp_caccIPLItems = new CIplAccelItem[m_iNumIPLItems];
    CFileMgr::ReadEndian(fd, mp_caccIPLItems, m_iNumIPLItems);

    m_iNumSections = 0;
    m_iNumIPLItems = 0;
    m_iNumColBounds = 0;

    CFileMgr::CloseFile(fd);

    m_iCacheState = STATE_LOADING;
}

bool CColAccel::isCacheLoading()
{
    return m_iCacheState == STATE_LOADING;
}

void CColAccel::endCache()
{
    if (m_iCacheState == STATE_SAVING)
    {
        u_native fd = CFileMgr::OpenFileForWriting(mp_cCacheName);
        int32 writeSize;
        int32 outputSize;

        CFileMgr::Write(fd, (char *)&m_iNumColItems, sizeof(int32));
        writeSize = m_iNumColItems * sizeof(CColAccelItem);
        outputSize = CFileMgr::Write(fd, (char *)mp_caccColItems, writeSize);

        CFileMgr::Write(fd, (char *)&m_iNumSections, sizeof(int32));
        writeSize = m_iNumSections * sizeof(int32);
        outputSize = CFileMgr::Write(fd, (char *)m_iSectionSize, writeSize);

        writeSize = MAX_IPLDEFS * sizeof(IplDef);
        outputSize = CFileMgr::Write(fd, (char *)m_iplDefs, writeSize);

        CFileMgr::Write(fd, (char *)&m_iNumColBounds, sizeof(int32));
        writeSize = m_iNumColBounds * sizeof(CColDefAccelItem);
        outputSize = CFileMgr::Write(fd, (char *)m_colBounds, writeSize);

        CFileMgr::Write(fd, (char *)&m_iNumIPLItems, sizeof(int32));
        writeSize = m_iNumIPLItems * sizeof(CIplAccelItem);
        outputSize = CFileMgr::Write(fd, (char *)mp_caccIPLItems, writeSize);

        CFileMgr::CloseFile(fd);
    }

    if (mp_caccIPLItems)
    {
        delete[] mp_caccIPLItems;
        mp_caccIPLItems = NULL;
    }

    if (mp_caccColItems)
    {
        delete[] mp_caccColItems;
        mp_caccColItems = NULL;
    }

    delete[] m_iSectionSize;
    m_iSectionSize = NULL;
    delete[] m_iplDefs;
    m_iplDefs = NULL;
    delete[] m_colBounds;
    m_colBounds = NULL;

    m_iCacheState = STATE_NONE;
}

void CColAccel::addCacheCol(int32 iModelIndex, const CColModel &r_colModel)
{
    if (m_iCacheState == STATE_SAVING)
    {
        mp_caccColItems[m_iNumColItems].m_iModelIndex = iModelIndex;
        // a CBoundingBox temporary: arm64 copies it with a memmove (MemCpyOpt forwarding the temporary's memcpy
        // when the destination may alias the source), not a memcpy; the spelling of the cast is unconfirmed
        mp_caccColItems[m_iNumColItems].m_bounds = (CBoundingBox)r_colModel;
        mp_caccColItems[m_iNumColItems].m_level = r_colModel.m_level;
        mp_caccColItems[m_iNumColItems].m_hasCollisionVols = r_colModel.m_hasCollisionVolumes;

        m_iNumColItems++;
    }
}

void CColAccel::cacheLoadCol()
{
    CBaseModelInfo *pModel;

    if (m_iCacheState == STATE_LOADING)
    {
        for (int32 i = 0; i < m_iNumColItems; i++)
        {
            pModel = CModelInfo::GetModelInfo(mp_caccColItems[i].m_iModelIndex);

            CColModel *pColModel = new CColModel;

            *(CBoundingBox *)pColModel = mp_caccColItems[i].m_bounds;
            pColModel->SetLevel(mp_caccColItems[i].m_level);
            pColModel->m_hasCollisionVolumes = mp_caccColItems[i].m_hasCollisionVols;

            pModel->SetColModel(pColModel, true);

            CColStore::IncludeModelIndex(mp_caccColItems[i].m_level, mp_caccColItems[i].m_iModelIndex);
        }
    }
}

void CColAccel::addColDef(ColDef colDef)
{
#ifdef SAMP_BUILD
    if (m_iNumColBounds >= MAX_COL_DEFS)
        return;
#endif
    m_colBounds[m_iNumColBounds].bb = colDef.bb;
    m_colBounds[m_iNumColBounds].firstModel = colDef.firstModel;
    m_colBounds[m_iNumColBounds].lastModel = colDef.lastModel;
    m_colBounds[m_iNumColBounds].inMemoryAlways = colDef.inMemoryAlways;
    m_colBounds[m_iNumColBounds].interior = colDef.interior;

    m_iNumColBounds++;
}

void CColAccel::getColDef(ColDef &colDef)
{
#ifdef SAMP_BUILD
    // Custom .col slots (e.g. from reallife.img) are not in stock CINFO.BIN.
    // Do not overwrite them with uninitialized entries past s_iLoadedColBounds.
    if (m_iNumColBounds >= s_iLoadedColBounds || m_iNumColBounds >= MAX_COL_DEFS)
    {
        m_iNumColBounds++;
        return;
    }
#endif
    CColDefAccelItem ret = m_colBounds[m_iNumColBounds];

    colDef.bb = ret.bb;
    colDef.firstModel = ret.firstModel;
    colDef.lastModel = ret.lastModel;
    colDef.inMemoryAlways = ret.inMemoryAlways;
    colDef.interior = ret.interior;

    m_iNumColBounds++;
}

void CColAccel::setIplDef(int32 index, IplDef rect)
{
    m_iplDefs[index] = rect;
}

IplDef CColAccel::getIplDef(int32 index)
{
    return m_iplDefs[index];
}

void CColAccel::cacheIPLSection(CEntity **ppListIn, int32 iListSize)
{
    if (m_iCacheState == STATE_LOADING)
    {
        CBaseModelInfo *pModelInfo;

        for (; m_iNumIPLItems < m_iSectionSize[m_iNumSections]; m_iNumIPLItems++)
        {
            if (mp_caccIPLItems[m_iNumIPLItems].m_iActions & IPLACTION_UNDERWATER)
                ppListIn[mp_caccIPLItems[m_iNumIPLItems].m_iLodIndex]->m_nFlags.bUnderwater = true;

            if (mp_caccIPLItems[m_iNumIPLItems].m_iActions & IPLACTION_IS_LOD)
            {
                pModelInfo = CModelInfo::GetModelInfo(mp_caccIPLItems[m_iNumIPLItems].m_iModelIndex);
                pModelInfo->SetIsLod(true);
            }

            if (mp_caccIPLItems[m_iNumIPLItems].m_iActions & IPLACTION_LOD_DISTANCE)
            {
                pModelInfo = CModelInfo::GetModelInfo(mp_caccIPLItems[m_iNumIPLItems].m_iModelIndex);
                pModelInfo->SetLodDistance(400.0f);
            }

            if (mp_caccIPLItems[m_iNumIPLItems].m_iActions & IPLACTION_SHARE_LOD_COL)
            {
                // pModelInfo first: the arm64 DWARF's inlined GetModelInfo calls (lines 359, then 361 with
                // pLodModelInfo's declaration) and its registers
                pModelInfo = CModelInfo::GetModelInfo(mp_caccIPLItems[m_iNumIPLItems].m_iModelIndex);

                CBaseModelInfo *pLodModelInfo =
                    CModelInfo::GetModelInfo(mp_caccIPLItems[m_iNumIPLItems].m_iLodModelIndex);

                pLodModelInfo->DeleteCollisionModel();
                pLodModelInfo->SetColModel(&pModelInfo->GetColModel(), false);
            }
        }
        m_iNumSections++;
    }
    else if (m_iCacheState == STATE_SAVING)
    {
        m_iSectionSize[m_iNumSections] = m_iNumIPLItems;
        m_iNumSections++;
    }
}

void CColAccel::addIPLEntity(CEntity **ppListIn, int32 iListSize, int32 iEntityIndex)
{
    CIplAccelItem add;

    if (m_iCacheState != STATE_SAVING)
        return;

    CEntity *pEntity = ppListIn[iEntityIndex];
    CEntity *pLod = pEntity->GetLod();

    add.m_iIndex = iEntityIndex;
    add.m_iModelIndex = pEntity->GetModelIndex();
    add.m_iLodModelIndex = pLod->GetModelIndex();
    add.m_iActions = 0;

    if (pEntity->GetNumLodChildren() || CModelInfo::GetModelInfo(pEntity->GetModelIndex())->GetLodDistance() > 300.0f)
        add.m_iActions |= IPLACTION_IS_LOD;

    if (pLod)
    {
        add.m_iLodIndex = -1;
        for (int32 i = 0; i < iListSize; i++)
        {
            if (ppListIn[i] == pLod)
            {
                add.m_iLodIndex = i;
                break;
            }
        }

        CBaseModelInfo *pModelInfo = CModelInfo::GetModelInfo(pEntity->GetModelIndex());
        CBaseModelInfo *pLodModelInfo = CModelInfo::GetModelInfo(pLod->GetModelIndex());

        if (pLod->GetNumLodChildren() == 1)
        {
            add.m_iActions |= pEntity->m_nFlags.bUnderwater;  // IPLACTION_UNDERWATER when set

            if (pModelInfo->HasColModel() &&
                (!pLodModelInfo->HasColModel() || &pLodModelInfo->GetColModel() != &pModelInfo->GetColModel()))
                add.m_iActions |= IPLACTION_SHARE_LOD_COL;
        }
        else if (pModelInfo->GetIsLod())
        {
            add.m_iActions |= IPLACTION_LOD_DISTANCE;
        }
    }

    if (add.m_iActions)
    {
        mp_caccIPLItems[m_iNumIPLItems] = add;
        m_iNumIPLItems++;
    }
}
