#pragma once

#include "Endianness.h"
#include "Game.h"
#include "PtrList.h"
#include "Sector.h"
#include "dma.h"

class CBox;
class CColLine;
class CColPoint;
class CEntity;
class CMatrix;
class CPed;
class CPhysical;
class CPlayerInfo;
class CPtrList;
class CPtrListDoubleLink;
class CPtrListSingleLink;
class CRepeatSector;
class CSector;
struct CStoredCollPoly;
class CVector;
class CVehicle;

// names ours, not the original's (unconfirmed): the world's grid of sectors
#define WORLD_SECTOR_SIZE 50.0f  // a sector's side in metres
#define WORLD_SECTOR_OFFSET 60.0f  // the sector at the world's origin (coordinate / WORLD_SECTOR_SIZE + this)
#define WORLD_NUM_SECTORS_X 120
#define WORLD_NUM_SECTORS_Y 120
#define WORLD_MAX_SECTOR_X 119
#define WORLD_MAX_SECTOR_Y 119
#define WORLD_NUM_SECTORS 14400  // ms_aSectors: WORLD_NUM_SECTORS_X by as many
#define WORLD_ORIGIN_SECTOR 60  // the sector at coordinate 0 (sector * WORLD_SECTOR_SIZE back to coordinates)
#define WORLD_NUM_REPEAT_SECTORS 256  // ms_aRepeatSectors: 16 by 16, repeating over the world
#define WORLD_NUM_LOD_SECTORS 900  // ms_aLodPtrLists: 30 by 30...
#define WORLD_LOD_SECTOR_SIZE 200.0f  // ...of this side
#define WORLD_LOD_SECTOR_OFFSET 15.0f  // the LOD sector at the world's origin

class CWorld
{
public:
    static CPlayerInfo Players[2];
    static uint8 PlayerInFocus;
    static bool8 bDoingCarCollisions;
    static bool8 bNoMoreCollisionTorque;
    static bool8 bForceProcessControl;
    static bool8 bProcessCutsceneOnly;
    static bool8 bSecondShift;
    static bool8 bIncludeDeadPeds;
    static bool8 bIncludeCarTyres;
    static bool8 bIncludeBikers;
    static CEntity *pIgnoreEntity;
    static float fWeaponSpreadRate;
    static uint32 ms_iProcessLineNumCrossings;
    static CVector SnookerTableMax;
    static CVector SnookerTableMin;
    static CSector ms_aSectors[WORLD_NUM_SECTORS];
    static CRepeatSector ms_aRepeatSectors[WORLD_NUM_REPEAT_SECTORS];
    static CPtrListSingleLink ms_aLodPtrLists[WORLD_NUM_LOD_SECTORS];
    static CPtrListDoubleLink ms_listMovingEntityPtrs;
    static CPtrListDoubleLink ms_listObjectsWithControlCode;
    static uint16 ms_nCurrentScanCode;
    static CColPoint m_aTempColPts[32];
    static void ResetLineTestOptions();
    static void Initialise();
    static void ShutDown();
    static void ClearForRestart();
    static CSector &GetSector(int32 x, int32 y)
    {
        x = x > 0 ? x : 0;
        x = x < WORLD_MAX_SECTOR_X ? x : WORLD_MAX_SECTOR_X;
        y = y > 0 ? y : 0;
        y = y < WORLD_MAX_SECTOR_Y ? y : WORLD_MAX_SECTOR_Y;
        return ms_aSectors[x + y * WORLD_NUM_SECTORS_X];
    }
    static CRepeatSector &GetRepeatSector(int32 x, int32 y)
    {
        x = x & 15;
        y = y & 15;
        return ms_aRepeatSectors[x + y * 16];
    }
    static CPtrListSingleLink &GetLodPtrList(int32 x, int32 y) { return ms_aLodPtrLists[y * 30 + x]; }
    static CPtrListDoubleLink &GetMovingEntityPtrList();
    static CPtrListDoubleLink &GetObjectsWithControlCodePtrList();
    static void AdvanceCurrentScanCode()
    {
        if (ms_nCurrentScanCode == 0xffff)
        {
            ClearScanCodes();
            ms_nCurrentScanCode = 1;
        }
        else
            ms_nCurrentScanCode++;
    }
    static uint16 GetCurrentScanCode() { return ms_nCurrentScanCode; }
    static void Add(CEntity *pEntity);
    static void Remove(CEntity *pEntity);
    // bool: CBirds::CreateNumberOfBirds only matches with it. CEventGunShot::AffectsPed (wip) compares the result with 1,
    // which a Bool8 return reproduced; that compare is still unexplained
    static bool GetIsLineOfSightClear(const CVector &vecStart, const CVector &vecEnd, bool bCheckBuildings,
                                      bool bCheckVehicles, bool bCheckPeds, bool bCheckObjects, bool bCheckDummies,
                                      bool bSeeThroughStuff, bool bIgnoreSomeObjectsForCamera);
    static bool ProcessLineOfSight(const CVector &vecStart, const CVector &vecEnd, CColPoint &colPoint,
                                   CEntity *&refEntityPtr, bool bCheckBuildings, bool bCheckVehicles, bool bCheckPeds,
                                   bool bCheckObjects, bool bCheckDummies, bool bSeeThroughStuff,
                                   bool bIgnoreSomeObjectsForCamera, bool bShootThroughStuff);
    static bool ProcessVerticalLine(const CVector &vecStart, float zEnd, CColPoint &colPoint, CEntity *&refEntityPtr,
                                    bool bCheckBuildings, bool bCheckVehicles, bool bCheckPeds, bool bCheckObjects,
                                    bool bCheckDummies, bool bSeeThroughStuff, CStoredCollPoly *pStoredPoly);
    static bool ProcessVerticalLine_FillGlobeColPoints(const CVector &vecStart, float zEnd, CEntity *&refEntityPtr,
                                                       bool bCheckBuildings, bool bCheckVehicles, bool bCheckPeds,
                                                       bool bCheckObjects, bool bCheckDummies, bool bSeeThroughStuff,
                                                       CStoredCollPoly *pStoredPoly);
    static float GetLightingAtPoint(const CVector &, float);
    static void TriggerExplosion(const CVector &vecPosition, float fEffectRadius, float fImpulseMagnitude,
                                 CEntity *pExplodingEntity, CEntity *pExplosionOwner, bool BlowUpQuick,
                                 float DamagePercentage);
    static void CastShadow(float xmin, float ymin, float xmax, float ymax);
    static void ProcessForAnimViewer();
    static void Process();
    static void Render();
    static void FindObjectsInRange(const CVector &Coors, float Range, bool Dist2D, Int16 *pNum, Int16 MaxNum,
                                   CEntity **ppResults, bool bCheckBuildings, bool bCheckVehicles, bool bCheckPeds,
                                   bool bCheckObjects, bool bCheckDummies);
    static void FindObjectsInRangeSectorList(CPtrList &list, const CVector &Coors, float Range, bool Dist2D,
                                             Int16 *pNum, Int16 MaxNum, CEntity **ppResults);
    static void FindObjectsOfTypeInRange(uint32 ModelIndx, const CVector &Coors, float Range, bool Dist2D, Int16 *pNum,
                                         Int16 MaxNum, CEntity **ppResults, bool bCheckBuildings, bool bCheckVehicles,
                                         bool bCheckPeds, bool bCheckObjects, bool bCheckDummies);
    static void FindLodOfTypeInRange(uint32 ModelIndx, const CVector &Coors, float Range, bool Dist2D, Int16 *pNum,
                                     Int16 MaxNum, CEntity **ppResults);
    static void FindObjectsOfTypeInRangeSectorList(uint32 ModelIndx, CPtrList &list, const CVector &Coors, float Range,
                                                   bool Dist2D, Int16 *pNum, Int16 MaxNum, CEntity **ppResults);
    static void FindObjectsKindaColliding(const CVector &Coors, float Range, bool Dist2D, Int16 *pNum, Int16 MaxNum,
                                          CEntity **ppResults, bool bCheckBuildings, bool bCheckVehicles,
                                          bool bCheckPeds, bool bCheckObjects, bool bCheckDummies);
    static void FindObjectsKindaCollidingSectorList(CPtrList &list, const CVector &Coors, float Range, bool Dist2D,
                                                    Int16 *pNum, Int16 MaxNum, CEntity **ppResults);
    static void FindObjectsIntersectingCube(const CVector &CoorsMin, const CVector &CoorsMax, Int16 *pNum, Int16 MaxNum,
                                            CEntity **ppResults, bool bCheckBuildings, bool bCheckVehicles,
                                            bool bCheckPeds, bool bCheckObjects, bool bCheckDummies);
    static void FindObjectsIntersectingCubeSectorList(CPtrList &list, const CVector &CoorsMin, const CVector &CoorsMax,
                                                      Int16 *pNum, Int16 MaxNum, CEntity **ppResults);
    static void FindObjectsIntersectingAngledCollisionBox(const CBox &Box, const CMatrix &RotationOfBoxMatrix,
                                                          const CVector &BoxCentre, float MinX, float MinY, float MaxX,
                                                          float MaxY, Int16 *pNum, Int16 MaxNum, CEntity **ppResults,
                                                          bool bCheckBuildings, bool bCheckVehicles, bool bCheckPeds,
                                                          bool bCheckObjects, bool bCheckDummies);
    static void FindObjectsIntersectingAngledCollisionBoxSectorList(CPtrList &list, const CBox &Box,
                                                                    const CMatrix &RotationOfBoxMatrix,
                                                                    const CVector &BoxCentre, Int16 *pNum, Int16 MaxNum,
                                                                    CEntity **ppResults);
    static void FindMissionEntitiesIntersectingCube(const CVector &CoorsMin, const CVector &CoorsMax, Int16 *pNum,
                                                    Int16 MaxNum, CEntity **ppResults, bool bCheckVehicles,
                                                    bool bCheckPeds, bool bCheckObjects);
    static void FindMissionEntitiesIntersectingCubeSectorList(CPtrList &list, const CVector &CoorsMin,
                                                              const CVector &CoorsMax, Int16 *pNum, Int16 MaxNum,
                                                              CEntity **ppResults, bool EntitiesAreVehicles,
                                                              bool EntitiesArePeds, bool EntitiesAreObjects);
    static CEntity *FindNearestObjectOfType(Int32 ModelIndex, const CVector &Coors, float Range, bool Dist2D,
                                            bool bCheckBuildings, bool bCheckVehicles, bool bCheckPeds,
                                            bool bCheckObjects, bool bCheckDummies);
    static void FindNearestObjectOfTypeSectorList(Int32 ModelIndex, CPtrList &list, const CVector &Coors, float Range,
                                                  bool Dist2D, CEntity **ppResult, float *pNearestDist);
    static float FindGroundZForCoord(float x, float y);
    static float FindGroundZFor3DCoord(float x, float y, float z, bool *pBool, CEntity **ppEnt);
    static float FindRoofZFor3DCoord(float x, float y, float z, bool *pBool);
    static float FindLowestZForCoord(float x, float y);
    static void CheckBlockListIntegrity();
    static void RemoveReferencesToDeletedObject(CEntity *pToBeDeletedEntity);
    static void SetPedsOnFire(float CenterX, float CenterY, float CenterZ, float Radius, CEntity *pCulprit);
    static void SetPedsChoking(float CenterX, float CenterY, float CenterZ, float Radius, CEntity *pCulprit);
    static void SetCarsOnFire(float CenterX, float CenterY, float CenterZ, float Radius, CEntity *pCulprit);
    static void SetWorldOnFire(float CenterX, float CenterY, float CenterZ, float Radius, CEntity *pCulprit);
    static int SprayPaintWorld(CVector &vecPos, CVector &vecHitNormal, float fRadius, bool bFadeUp);
    static void CheckBuildingOrientations();
    static void RemoveFallenPeds();
    static void RemoveFallenCars();
    static void RepositionCertainDynamicObjects();
    static void RepositionOneObject(CEntity *pEntity);
    static void UseDetonator(CEntity *pUser);
    static void PrintCarChanges();
    static void RemoveStaticObjects();
    static CEntity *TestSphereAgainstWorld(CVector Coors, float Radius, CEntity *pException, bool bCheckBuildings,
                                           bool bCheckVehicles, bool bCheckPeds, bool bCheckObjects, bool bCheckDummies,
                                           bool bCamIgnoreCertainObjects);
    static CEntity *TestSphereAgainstSectorList(CPtrList &list, CVector Coors, float Radius, CEntity *pException,
                                                bool bCamIgnoreCertainObjects);
    static void TestForBuildingsOnTopOfEachOther();
    static void TestForBuildingsOnTopOfEachOther(CPtrList &list);
    static void TestForUnusedModels();
    static void TestForUnusedModels(CPtrList &list, int32 *modelCounts);
    static void RemoveEntityInsteadOfProcessingIt(CEntity *pEntityToRemove);
    static void ClearExcitingStuffFromArea(const CVector &Centre, float Radius, Bool8 bRemoveProjectiles);
    static void ClearCarsFromArea(float MinX, float MinY, float MinZ, float MaxX, float MaxY, float MaxZ);
    static void ClearPedsFromArea(float MinX, float MinY, float MinZ, float MaxX, float MaxY, float MaxZ);
    static void SetAllCarsCanBeDamaged(bool DmgeFlag);
    static void ExtinguishAllCarFiresInArea(CVector Centre, float Radius);
    static void CallOffChaseForArea(float MinX, float MinY, float MaxX, float MaxY);
    static void CallOffChaseForAreaSectorListVehicles(CPtrList &list, float MinX, float MinY, float MaxX, float MaxY,
                                                      float BiggerMinX, float BiggerMinY, float BiggerMaxX,
                                                      float BiggerMaxY);
    static void CallOffChaseForAreaSectorListPeds(CPtrList &list, float MinX, float MinY, float MaxX, float MaxY,
                                                  float BiggerMinX, float BiggerMinY, float BiggerMaxX,
                                                  float BiggerMaxY);
    static void HandleCollisionZoneChange(eLevelName OldZone, eLevelName NewZone);
    static void FindZoneRespawnPoint(eLevelName, eLevelName, CVector *);
    static void DoZoneTestForChaser(CPhysical *pPhysical);
    static void StopAllLawEnforcersInTheirTracks();
    static Int32 FindPlayerSlotWithPedPointer(void *pPlayersPed);
    static Int32 FindPlayerSlotWithRemoteVehiclePointer(void *pRemote);
    static Int32 FindPlayerSlotWithVehiclePointer(CEntity *pVehicle);
    static bool IsPointInWorld(float, float);
    static void ProcessAttachedEntities();
    static void ProcessPedsAfterPreRender();
    static CVehicle *FindUnsuspectingTargetCar(CVector Coors, CVector AimTowardsCoors);
    static CPed *FindUnsuspectingTargetPed(CVector Coors, CVector AimTowardsCoors);
protected:
    static void ClearScanCodes();
    static bool GetIsLineOfSightSectorClear(CSector &sector, CRepeatSector &rsector, const CColLine &line,
                                            bool bCheckBuildings, bool bCheckVehicles, bool bCheckPeds,
                                            bool bCheckObjects, bool bCheckDummies, bool bSeeThroughStuff,
                                            bool bIgnoreSomeObjectsForCamera);
    static bool ProcessLineOfSightSector(CSector &sector, CRepeatSector &rsector, const CColLine &line,
                                         CColPoint &colPoint, float &fCollisionRatio, CEntity *&refEntityPtr,
                                         bool bCheckBuildings, bool bCheckVehicles, bool bCheckPeds, bool bCheckObjects,
                                         bool bCheckDummies, bool bSeeThroughStuff, bool bIgnoreSomeObjectsForCamera,
                                         bool bShootThroughStuff);
    static bool ProcessVerticalLineSector(CSector &sector, CRepeatSector &rsector, const CColLine &Line,
                                          CColPoint &colPoint, CEntity *&refEntityPtr, bool bCheckBuildings,
                                          bool bCheckVehicles, bool bCheckPeds, bool bCheckObjects, bool bCheckDummies,
                                          bool bSeeThroughStuff, CStoredCollPoly *pStoredPoly);
    static bool ProcessVerticalLineSector_FillGlobeColPoints(CSector &sector, CRepeatSector &rsector,
                                                             const CColLine &Line, CEntity *&refEntityPtr,
                                                             bool bCheckBuildings, bool bCheckVehicles, bool bCheckPeds,
                                                             bool bCheckObjects, bool bCheckDummies,
                                                             bool bSeeThroughStuff, CStoredCollPoly *pStoredPoly);
    static bool GetIsLineOfSightSectorListClear(CPtrList &list, const CColLine &line, bool bSeeThroughStuff,
                                                bool bIgnoreSomeObjectsForCamera);
    static bool ProcessLineOfSightSectorList(CPtrList &list, const CColLine &line, CColPoint &colPoint,
                                             float &fCollisionRatio, CEntity *&refEntityPtr, bool bSeeThroughStuff,
                                             bool bIgnoreSomeObjectsForCamera, bool bShootThroughStuff);
    static bool ProcessVerticalLineSectorList(CPtrList &list, const CColLine &Line, CColPoint &colPoint,
                                              float &fCollisionRatio, CEntity *&refEntityPtr, bool bSeeThroughStuff,
                                              CStoredCollPoly *pStoredPoly);
    static bool ProcessVerticalLineSectorList_FillGlobeColPoints(CPtrList &list, const CColLine &Line,
                                                                 CEntity *&refEntityPtr, bool bSeeThroughStuff,
                                                                 CStoredCollPoly *pStoredPoly);
    static void TriggerExplosionSectorList(CPtrList &list, const CVector &vecPosition, float fEffectRadius,
                                           float fImpulseMagnitude, CEntity *pExplodingEntity, CEntity *pExplosionOwner,
                                           bool BlowUpQuick, float DamagePercentage);
    static void CastShadowSectorList(CPtrList &list, float xmin, float ymin, float xmax, float ymax);
public:
    static bool CameraToIgnoreThisObject(CEntity *pObject);
};

// World.cpp (C linkage, unmangled in the original)
extern "C" CColPoint gaTempSphereColPoints[32];
