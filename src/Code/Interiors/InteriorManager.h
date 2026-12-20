// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../Core/dma.h"
#include "../Effects/fxList.h"
#include "Interior.h"
#include "InteriorGroup.h"
#include "../Maths/Rect.h"
#include "../Maths/Vector.h"

class C2dEffect;
class CEntity;
class CEntryExit;
class CPed;
class CVector;
class InteriorGroup_c;
class Interior_c;

typedef struct
{
    CEntity *pEntity;
    int32 numEffects;
    C2dEffect *pEffects[8];
    int32 effectIds[8];
    float distSq;
    bool8 culled;
} InteriorEffectInfo_t;

typedef struct
{
    CEntity *pEntity;
    int32 modelIndex;
    int32 interiorId;
    CVector pos;
    bool8 isStolen;
} StealableInfo_t;

class InteriorManager_c
{
    // not in the DWARF (friends never are): the groups read the ped lists
    friend class InteriorGroup_c;
    friend class Interior_c;

    Interior_c m_interiors[8];
    List_c m_interiorPool;
    InteriorGroup_c m_interiorGroups[8];
    List_c m_interiorGroupList;
    List_c m_interiorGroupPool;
    int32 m_numStealInfosIds;
    int32 m_stealInfoSetupIds[64];
    int32 m_numStealableObjects;
    StealableInfo_t m_stealableInfos[32];
    bool8 m_pedsAlive[16];
    CEntryExit *m_pEntryExit;
    CRect m_entryExitRect;
    bool8 m_freeze;
    bool8 m_active;
    bool8 m_activePeds;
    int32 m_timeLastPickupsGenerated;
public:
    bool8 Init();
    void Exit();
    bool Update();
    void Freeze(bool8 freeze);
    void Activate(bool8 active);
    void ActivatePeds(bool8 active);
    bool8 GetBoundingBox(CEntity *pEntity, CVector *pCorners);
    bool8 AreAnimsLoaded(int32 groupType);
    void SetEntryExitPtr(CEntryExit *pEntryExit);
    InteriorGroup_c *GetPedsInteriorGroup(CPed *pPed);
    Interior_c *GetPedsInterior(CPed *pPed);
    Interior_c *GetVectorsInterior(CVector *pVector);
    bool8 IsGroupActive(int32 groupId);
    bool8 HasInteriorHadStealDataSetup(Interior_c *pInterior);
    int32 FindStealableObjectId(int32 interiorId, int32 modelIndex, CVector pos);
    int32 FindStealableObjectId(CEntity *pEntity);
    void SetStealableObjectStolen(CEntity *pEntity, bool8 isStolen);
    Interior_c *GetInteriorFromPool();
    void ReturnInteriorToPool(Interior_c *pInterior);
private:
    int32 GetVisibleEffects(InteriorEffectInfo_t *pInteriorEffectInfos, int32 maxSize);
    bool8 IsInteriorEffectVisible(C2dEffect *pEffect, CEntity *pEntity);
    void AddSameGroupEffectInfos(InteriorEffectInfo_t *pInteriorEffectInfo, int32 maxSize);
    void PruneVisibleEffects(InteriorEffectInfo_t *pInteriorEffectInfos, int32 numInfos, int32 reqdNumInfos,
                             float maxDist);
};

// defined in InteriorManager.cpp
extern InteriorManager_c g_interiorMan;
