// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../Core/Endianness.h"
#include "../Core/dma.h"
#include "../Maths/Rect.h"
#include "../Templates/Pool.h"

class CEntity;
class CQuadTreeNode;
class CVector;

typedef struct
{
    CRect bb;
    char name[18];
    int16 firstBuilding;
    int16 lastBuilding;
    int16 firstDummy;
    int16 lastDummy;
    int16 staticIplIndex;
    bool interior;
    bool loaded;
    bool required;
    bool ignore;
    bool ignoreWhenDeleted;
    bool largeIpl;
} IplDef;

class CIplStore
{
public:
    static bool Save();
    static bool Load();
    static CPool<IplDef, IplDef> *ms_pPool;
private:
    static CQuadTreeNode *ms_pQuadTree;
    static bool m_onlyBB;
public:
    static void Initialise();
    static void Shutdown();
    static int32 AddIplSlot(const char *pName);
    static void RemoveIplSlot(int32 index);
    static bool IsValidSlot(int32 index) { return ms_pPool->GetSlot(index) != NULL; }
    static bool IsIgnored(int32 index)
    {
        IplDef *pIplDef = ms_pPool->GetSlot(index);
        return pIplDef->ignore;
    }
    static void SetIsInterior(int32 index, bool bInterior);
    static const char *GetIplName(int32 index);
    static int32 FindIplSlot(const char *pName);
    static int32 FindRelatedIplSlot(const char *pFilename);
    static bool LoadIpl(int32 index, uint8 *pData, int32 size);
    static bool LoadIplBoundingBox(int32 index, uint8 *pData, int32 size);
    static void RemoveIpl(int32 index);
    static void IncludeEntity(int32 index, CEntity *pEntity);
    static void EnableDynamicStreaming(int32 index, bool bEnable);
    static int32 SetupRelatedIpls(const char *pFilename, int32 index, CEntity **ppLoadedBuildingsArray);
    static void RemoveRelatedIpls(int32 index);
    static CRect &GetBoundingBox(int32 index);
    static void LoadIpls(CVector posn, bool bLoadScene);
    static void EnsureIplsAreInMemory(const CVector &posn);
    static void AddIplsNeededAtPosn(const CVector &posn);
    static void ClearIplsNeededAtPosn();
    static void RequestIpls(const CVector &posn, int32 areaCode);
    static bool HaveIplsLoaded(const CVector &posn, int32 areaCode);
    static void RemoveAllIpls();
    static void LoadAllRemainingIpls();
    static void RequestIplAndIgnore(int32 index);
    static void RemoveIplAndIgnore(int32 index);
    static void RemoveIplWhenFarAway(int32 index);
    static CEntity **GetIplEntityIndexArray(int32 ipl);
    static int32 GetNewIplEntityIndexArray(int32 size);
private:
    static void SetIplsRequired(const CVector &posn, int32 areaCode);
};
