// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../Core/Endianness.h"
#include "../Core/dma.h"
#include "../Maths/Rect.h"
#include "../Templates/Pool.h"

class CQuadTreeNode;
class CRect;
class CVector;

typedef struct
{
    CRect bb;
    char name[18];
    int16 firstModel;
    int16 lastModel;
    int16 refCount;
    bool loaded;
    bool required;
    bool inMemoryAlways;
    bool interior;
} ColDef;

#ifdef SAMP_BUILD
#define NUM_COL_SLOTS 512  // expanded for custom SAMP / RealLife .col archives
#else
#define NUM_COL_SLOTS 255  // the collision file pool's size; name ours, not the original's (unconfirmed)
#endif

class CColStore
{
    static CPool<ColDef, ColDef> *ms_pColPool;
    static CQuadTreeNode *ms_pQuadTree;
    static bool m_onlyBB;
public:
    static void Initialise();
    static void Shutdown();
    static int32 GetSize();
    static int32 AddColSlot(const char *pName);
    static void RemoveColSlot(int32 index);
    static bool IsValidSlot(int32 index) { return ms_pColPool->GetSlot(index) != NULL; }
    static const char *GetColName(int32);
    static int32 FindColSlot(const char *pName);
    static void AddRef(int32 index);
    static void RemoveRef(int32 index);
    static void LoadCol(int32 index, const char *pFilename);
    static bool LoadCol(int32 index, uint8 *pBuffer, int32 size);
    static void RemoveCol(int32 index);
    static void IncludeModelIndex(int32 index, int32 modelIndex);
    static int32 GetFirstModel(int32 index)
    {
        ColDef *pColDef = ms_pColPool->GetSlot(index);
        return pColDef->firstModel;
    }

    static int32 GetLastModel(int32 index)
    {
        ColDef *pColDef = ms_pColPool->GetSlot(index);
        return pColDef->lastModel;
    }
    static CRect &GetBoundingBox(int32 index);
    static void SetCollisionRequired(const CVector &posn, int32 areaCode);
    static void LoadCollision(CVector posn, bool bLoadScene);
    static void EnsureCollisionIsInMemory(const CVector &posn);
    static void AddCollisionNeededAtPosn(const CVector &posn);
    static void RequestCollision(const CVector &posn, int32 areaCode);
    static bool HasCollisionLoaded(const CVector &posn, int32 areaCode);
    static void LoadAllBoundingBoxes();
    static void BoundingBoxesPostProcess();
    static void RemoveAllCollision();
    static void LoadAllCollision();
};
