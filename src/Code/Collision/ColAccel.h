// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../Buildings/IplStore.h"
#include "ColModel.h"
#include "ColStore.h"
#include "../Core/Endianness.h"
#include "../Maths/Rect.h"

class CEntity;

struct CColAccelItem
{
    CBoundingBox m_bounds;
    int32 m_iModelIndex;
#ifdef SAMP_BUILD
    uint16 m_level;
    uint16 m_hasCollisionVols;
#else
    uint16 m_level : 8;
    uint16 m_hasCollisionVols : 8;
#endif
};

struct CIplAccelItem
{
    int32 m_iIndex;
    int32 m_iLodIndex;
    int32 m_iModelIndex;
    int32 m_iLodModelIndex;
    int32 m_iActions;
};

struct CColDefAccelItem
{
    CRect bb;
    int16 firstModel;
    int16 lastModel;
    bool inMemoryAlways;
    bool interior;
};

// CIplAccelItem::m_iActions: what loading the cache does for an IPL entity, in the order cacheIPLSection checks
// them. Names ours, not the original's (unconfirmed)
#define IPLACTION_UNDERWATER 1  // the entity's bUnderwater, copied to its LOD (at m_iLodIndex) when it's the only child
#define IPLACTION_SHARE_LOD_COL 2  // the LOD's model takes the model's collision instead of its own
#define IPLACTION_LOD_DISTANCE 4  // a LOD model under a LOD with several children: its draw distance becomes 400
#define IPLACTION_IS_LOD 8  // the entity has LOD children or draws further than 300: its model is marked a LOD

// the cache's fixed-size arrays; names ours, not the original's (unconfirmed)
#define MAX_IPL_SECTIONS 64
#define MAX_COL_DEFS 256

class CColAccel
{
public:
    // the IPL pool's size (CIplStore); the original's name (its DWARF, ColAccel.h:100)
    enum
    {
        MAX_IPLDEFS = 256
    };
    enum CacheState
    {
        STATE_NONE,
        STATE_SAVING,
        STATE_LOADING,
    };
protected:
    static CColAccel::CacheState m_iCacheState;
    static char *mp_cCacheName;
    static CColAccelItem *mp_caccColItems;
    static int32 m_iNumColItems;
    static int32 m_iCachingColSize;
    static CIplAccelItem *mp_caccIPLItems;
    static int32 m_iNumIPLItems;
    static int32 m_iCachingIPLSize;
    static int32 *m_iSectionSize;
    static int32 m_iNumSections;
    static IplDef *m_iplDefs;
    static CColDefAccelItem *m_colBounds;
    static int32 m_iNumColBounds;
public:
    static bool isCacheLoading();
    static void startCache();
    static void endCache();
    static void cacheLoadCol();
    static void addCacheCol(int32 iModelIndex, const CColModel &r_colModel);
    static void cacheIPLSection(CEntity **ppListIn, int32 iListSize);
    static void addIPLEntity(CEntity **ppListIn, int32 iListSize, int32 iEntityIndex);
    static void setIplDef(int32 index, IplDef rect);
    static IplDef getIplDef(int32 index);
    static void addColDef(ColDef colDef);
    static void getColDef(ColDef &colDef);
};
