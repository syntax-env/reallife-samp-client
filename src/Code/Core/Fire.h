#pragma once

#include "Endianness.h"
#include "dma.h"
#include "../Maths/Vector.h"
#include "../../RWMBR/SDK/src/plcore/bamatrix.h"
#include "../../RWMBR/SDK/src/plcore/batypes.h"

class CEntity;
class CFire;
class CVector;
class FxSystem_c;

class CFire
{
public:
    UInt8 m_bActive : 1;
    UInt8 m_bCreatedByScript : 1;
    UInt8 m_bMakesNoise : 1;
    UInt8 m_bBeingExtinguished : 1;
    UInt8 m_bFirstGeneration : 1;
    UInt16 ScriptReferenceIndex;
    CVector m_vLocation;
    CEntity *m_pEntityOnFire;
    CEntity *m_pEntityStartedFire;
    uint32 m_nTimeToBurn;
    float m_Strength;
    Int8 m_nNumGenerationsAllowed;
    uint8 m_RemovalDist;
    FxSystem_c *m_fxSysPtr;
    CFire();
    ~CFire();
    void Initialise();
    void ProcessFire();
    void Extinguish();
    void CreateFxSysForStrength(RwV3d *vecPosition, RwMatrix *parentMat);
};

// names ours, not the original's (unconfirmed)
#define MAX_FIRES 60  // m_Fires' size
#define FLAME_FIRE_TIME_MS 7000  // the burn time of a fire a flame (a flamethrower's hit or shot) starts

class CFireManager
{
public:
    CFire m_Fires[MAX_FIRES];
    Int32 m_nMaxGenerationsAllowed;
    CFireManager();
    ~CFireManager();
    void Init();
    void Shutdown();
    CFire *GetNextFreeFire(Bool8 bCanOverwriteAnExistingFire);
    UInt16 GetNumOfNonScriptFires();
    CFire *FindNearestFire(const CVector &vSearchPosition, const bool bRequireUnattendedFire,
                           const bool bRequireNonScriptFire);
    CFire *StartFire(CVector vecLocation, float fFireSize, bool8 bExtinguishEnabled, CEntity *pStartedFireEntity,
                     UInt32 ArgBurnTime, Int8 NumGenerationsAllowed, Bool8 bReportFire);
    CFire *StartFire(CEntity *pBurningEntity, CEntity *pStartedFireEntity, float fFireSize, bool8 bExtinguishEnabled,
                     UInt32 ArgBurnTime, Int8 NumGenerationsAllowed);
    Int32 StartScriptFire(const CVector &Coors, CEntity *pEntity, float fFireSize, bool8 bExtinguishEnabled,
                          Int8 NumGenerationsAllowed, Int32 Strength);
    void Update();
    void ExtinguishPoint(CVector Coors, float Radius);
    bool ExtinguishPointWithWater(CVector Coors, float Radius, float fStrength);
    bool8 IsScriptFireExtinguished(Int16 FireNum);
    void RemoveScriptFire(Int16 FireNum);
    void RemoveAllScriptFires();
    void ClearAllScriptFireFlags();
    void SetScriptFireAudio(Int16 FireNum, bool bAudioFlag);
    CVector &GetScriptFireCoords(Int16 FireNum);
    int32 GetNumFiresInRange(CVector *pos, float range);
    int32 GetNumFiresInArea(float MinX, float MinY, float MinZ, float MaxX, float MaxY, float MaxZ);
    bool PlentyFiresAvailable();
};

class CCreepingFire
{
public:
    // the DWARF's anonymous enum (Fire.h:149)
    enum
    {
        CRFIRE_GRIDSIZE = 32,
    };

    // a cell's state, the DWARF's anonymous enum (Fire.h:150)
    enum
    {
        CRFRSTAT_READY,
        CRFRSTAT_ALMOSTBURNING1,
        CRFRSTAT_ALMOSTBURNING2,
        CRFRSTAT_ALMOSTBURNING3,
        CRFRSTAT_BURNT1,
        CRFRSTAT_BURNT2,
        CRFRSTAT_BURNT3,
    };

    // per cell (world x and y wrapped to the grid): CRFRSTAT_READY, CRFRSTAT_BURNT3 when a fire starts there, then
    // BURNT2 and BURNT1 as Update passes, back to READY (the ALMOSTBURNING states are never used)
    static UInt8 m_aFireStatus[CRFIRE_GRIDSIZE][CRFIRE_GRIDSIZE];
    static void SetReadyToBurn();
    static void Update();
    static bool TryToStartFireAtCoors(CVector NewFireCoors, Int8 NewNumGenerationsAllowed, bool bIgnoreMaterial,
                                      bool bCreatedByScript, float MaxDownDist);
};

// defined in Fire.cpp
extern CFireManager gFireManager;
