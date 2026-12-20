#pragma once

#include "../FrontEnd/MobileSettings.h"

#include "../Core/Game.h"
#include "../Core/dma.h"
#include "PedType.h"

class C2dEffect;
class CDummy;
class CDummyObject;
class CEntity;
class CObject;
class CPed;
class CVector;
class CVehicle;

// inline: no out-of-line copy; CPed::Render inlines it. The body is from that copy
inline float GetDriverViewMult()
{
    return MobileSettings::Get(MS_Visuals) == 0 ? 0.65f : MobileSettings::Get(MS_Visuals) == 1 ? 0.83f : 1.0f;
}

// The ped creation and removal distances, all scaled by PedCreationDistMultiplier(). Names ours, not the original's
// (unconfirmed)
#define PED_CREATION_MIN_RADIUS \
    42.5f  // AddToPopulation's fMinRad: no ped is created (or a group kept) nearer the player
#define PED_CREATION_MAX_RADIUS 50.5f  // AddToPopulation's fMaxRad
#define PED_CREATION_CLOSE_RADIUS 25.0f  // fMaxRadClose; and peds beyond it may go when off screen
#define PED_CREATION_CLOSE_DEPTH 10.0f  // fMinRadClose is this much inside PED_CREATION_CLOSE_RADIUS
#define PED_CULL_EXTRA_FAR_RADIUS 105.0f  // beyond this (times the camera's GenerationDistMultiplier) any ped goes
#define PED_CULL_RADIUS 75.5f  // and beyond this one without bCullExtraFarAway

// The DWARF's anonymous enum (population.h:44): the world zones CPopulation's ped groups have models for
// (CPopulation::CurrentWorldZone, the WorldZone arguments)
enum
{
    POP_WORLD_ZONE_DEFAULT,
    POP_WORLD_ZONE_SF,
    POP_WORLD_ZONE_VEGAS,
    POP_WORLD_ZONES,
};

// The DWARF's anonymous enum (population.h:62): a ped model's race (CPopulation::FindPedRaceFromName)
enum
{
    RACE_UNKNOWN,
    RACE_BLACK,
    RACE_WHITE,
    RACE_ORIENTAL,
    RACE_HISPANIC,
};

class CLoadedCarGroup
{
public:
    Int16 aMembers[23];
    void Clear();
    void AddMember(Int32 NewMember);
    void RemoveMember(Int32 OldMember);
    Int32 GetMember(Int32 Member);
    Int32 CountMembers();
    Int32 PickRandomCar(bool bNotTooMany, const bool bOnlyPickNormalCars);
    void SortBasedOnUsage();
    Int32 PickLeastUsedModel(Int32 MaxUsage);
};

// the DWARF has m_PedGroups to m_TranslationArray private; they're public here for the units that predate the
// accessors' bodies
class CPopulation
{
public:
    static int32 ms_nNumCivMale;
    static int32 ms_nNumCivFemale;
    static int32 ms_nNumCop;
    static int32 ms_nNumEmergency;
    static int32 ms_nNumGang[10];
    static int32 ms_nNumDealers;
    static int32 ms_nTotalCarPassengerPeds;
    static int32 ms_nTotalCivPeds;
    static int32 ms_nTotalGangPeds;
    static int32 ms_nTotalMissionPeds;
    static int32 ms_nTotalPeds;
    static UInt8 m_CountDownToPedsAtStart;
    static bool m_bIsHospital;
    static bool m_bDontCreateRandomGangMembers;
    static bool m_bOnlyCreateRandomGangMembers;
    static bool m_bDontCreateRandomCops;
    static bool m_bMoreCarsAndFewerPeds;
    static UInt16 m_PedGroups[57][21];
    static UInt16 m_CarGroups[34][23];
    static Int16 m_nNumPedsInGroup[57];
    static Int16 m_nNumCarsInGroup[34];
    static UInt32 m_TranslationArray[33][3];
    static CLoadedCarGroup m_LoadedGangCars[11];
    static CLoadedCarGroup m_AppropriateLoadedCars;
    static CLoadedCarGroup m_InAppropriateLoadedCars;
    static CLoadedCarGroup m_LoadedBoats;
    static CVector RegenerationPoint_a;
    static CVector RegenerationPoint_b;
    static CVector RegenerationFront;
    static bool bZoneChangeHasHappened;
    static float PedDensityMultiplier;
    static Int32 m_AllRandomPedsThisType;
    static Int32 MaxNumberOfPedsInUse;
    static Int32 NumberOfPedsInUseInterior;
    static bool bInPoliceStation;
    static Int32 NumMiamiViceCops;
    static Int32 CurrentWorldZone;
    static void Initialise();
    static void LoadPedGroups();
    static void LoadCarGroups();
    static void Shutdown();
    static void Update(bool bAddPeds);
    static bool AddToPopulation(float fMinRad, float fMaxRad, float fMinRadClose, float fMaxRadClose);
    static CPed *AddPedInCar(CVehicle *pVehicle, bool bDriver, Int32 CarRating, int32 seat_num, bool bMustBeMale,
                             bool bCriminal);
    static CPed *AddExistingPedInCar(CPed *pPed, CVehicle *pVehicle);
    static CPed *AddPed(ePedType PedType, UInt32 PedOcc, const CVector &vecPosition, bool bGiveDefaultTask);
    static CPed *AddDeadPedInFrontOfCar(const CVector &vPedPos, CVehicle *pVehicle);
    static void RemovePed(CPed *pPed);
    static void GeneratePedsAtStartOfGame();
    static float FindDummyDistForModel(Int32 ModelIndex);
    static void ManageObject(CObject *pObj, const CVector &vecCentre);
    static void ManageDummy(CDummy *pDummy, const CVector &vecCentre);
    static void ManagePed(CPed *pPed, const CVector &vecCentre);
    static void ManageAllPopulation();
    static void ManagePopulation();
    static Int32 FindNumberOfPedsWeCanPlaceOnBenches();
    static float FindPedDensityMultiplierCullZone();
    static void RemovePedsIfThePoolGetsFull();
    static void ConvertAllObjectsToDummyObjects();
    static void RemoveAllRandomPeds();
    static void ConvertToRealObject(CDummyObject *pDummyObject);
    static void ConvertToDummyObject(CObject *pObject);
    static bool TestRoomForDummyObject(CObject *pObject);
    static bool TestSafeForRealObject(CDummyObject *pDummy);
    static int32 ChoosePolicePedOccupation();
    static bool8 ArePedStatsCompatible(int32 pedStat1, int32 pedStat2);
    static bool PedMICanBeCreatedAtAttractor(Int32 MI);
    static bool PedMICanBeCreatedAtThisAttractor(Int32 MI, char *pBrain);
    static bool PedMICanBeCreatedInInterior(Int32 MI);
    static int32 ChooseCivilianOccupation(bool bMustBeMale, bool bMustBeFemale, Int32 MustHaveAnimGroup,
                                          Int32 AvoidThisOccupation, Int32 compatibleWithThisPedStat, bool bOnlyOnFoots,
                                          bool bTestForUsedOccupations, bool bAtAttractor, char *pAttractorScriptName);
    static int32 ChooseCivilianOccupationForVehicle(bool bMustBeMale, CVehicle *pVeh);
    static int32 ChooseGangOccupation(int32 gang);
    static void PlaceGangMembers(const ePedType eGangPedType, const int iNoOfGangMembers, const CVector &vCentrePos);
    static void PlaceMallPedsAsStationaryGroup(const CVector &vCentrePos, const Int32 iPedGroup);
    static void PlaceCouple(const ePedType malePedType, const Int32 iMaleOccupation, const ePedType femalePedType,
                            const Int32 iFemaleOccupation, const CVector vManPos);
    static void ChooseCivilianCoupleOccupations(Int32 &iPedMaleOccupation, Int32 &iPedFemaleOccupation);
    static bool IsMale(const Int32 iOccupation);
    static bool IsFemale(const Int32 iOccupation);
    static bool IsSecurityGuard(const ePedType pedType);
    static bool IsSkateable(const CVector &vPos);
    static void CreateWaitingCoppers(CVector SpawnCoors, float SpawnOrientation);
    static void UpdatePedCount(CPed *pPed, UInt8 AddOrSub);
    static void MoveCarsAndPedsOutOfAbandonedZones();
    static void FindCollisionZoneForCoors(CVector *, Int32 *, eLevelName *);
    static bool IsPointInSafeZone(CVector *);
    static void FindClosestZoneForCoors(CVector *, Int32 *, eLevelName, eLevelName);
    static void DealWithZoneChange(eLevelName OldLevel, eLevelName NewLevel, bool bAtStart);
    static float PedCreationDistMultiplier();
    static bool IsSunbather(const Int32 iModelID);
    static bool CanSolicitPlayerOnFoot(const Int32 iModelID);
    static bool CanSolicitPlayerInCar(const Int32 iModelID);
    static bool CanJeerAtStripper(const Int32 iModelID);
    static void LoadSpecificDriverModelsForCar(Int32 CarMI);
    static Int32 FindSpecificDriverModelForCar_ToUse(Int32 CarMI);
    static void RemoveSpecificDriverModelsForCar(Int32 CarMI);
    static Int32 FindPedRaceFromName(char *NameString);
    static void PopulateInterior(Int32 NumPeds, CVector Coors);
    static Int32 GeneratePedsAtAttractors(CVector Coors, float minRad, float maxRad, float minRadClose,
                                          float maxRadClose, int32 decisionMaker, Int32 NumToCreate);
    static bool8 AddPedAtAttractor(int32 pedModelIndex, C2dEffect *pEffect, CVector effectPos, CEntity *pEntity,
                                   int32 decisionMaker);
    static float FindDistanceToNearestPedOfType(ePedType PedType, CVector TestCoors);
    static bool IsCorrectTimeOfDayForEffect(const C2dEffect *pEffect);
    static Int32 PickGangCar(Int32 Gang);
    static Int32 PickRiotRoadBlockCar();
    static float FindCarMultiplierMotorway();
    static float FindPedMultiplierMotorway();
    static Int32 GetPedGroupPed(Int32 PedGroup, Int32 PedWithinGroup, Int32 WorldZone);
    static bool GetPedGroupPedIsEmpty(Int32 PedGroup, Int32 PedWithinGroup, Int32 WorldZone);
    static void SetPedGroupPed(Int32 TotalPedGroup, Int32 PedWithinGroup, Int32 MI);
    static void SetPedGroupPedIsEmpty(Int32 TotalPedGroup, Int32 PedWithinGroup);
    static Int32 GetCarGroupCar(Int32 CarGroup, Int32 CarWithinGroup);
    static bool GetCarGroupCarIsEmpty(Int32 CarGroup, Int32 CarWithinGroup);
    static void SetCarGroupCar(Int32 CarGroup, Int32 CarWithinGroup, Int32 MI);
    static void SetCarGroupCarIsEmpty(Int32 CarGroup, Int32 CarWithinGroup);
    static Int32 GetNumPedsInGroup(Int32 PedGroup, Int32 WorldZone);
    static void SetNumPedsInGroup(Int32 TotalPedGroup, Int32 Num);
    static Int32 GetNumCarsInGroup(Int32 CarGroup);
    static void SetNumCarsInGroup(Int32 CarGroup, Int32 Num);
    static bool IsCarInCarGroup(Int32 CarGroup, Int32 MI);
};

// the bodies are from their inlined copies (CGangs::ChooseGangPedModel)
inline Int32 CPopulation::GetPedGroupPed(Int32 PedGroup, Int32 PedWithinGroup, Int32 WorldZone)
{
    Int32 Result = m_PedGroups[m_TranslationArray[PedGroup][WorldZone]][PedWithinGroup];
    return Result;
}

inline Int32 CPopulation::GetNumPedsInGroup(Int32 PedGroup, Int32 WorldZone)
{
    return m_nNumPedsInGroup[m_TranslationArray[PedGroup][WorldZone]];
}

// the bodies are from their inlined copies (CPopulation::LoadPedGroups, LoadCarGroups)
inline void CPopulation::SetPedGroupPed(Int32 TotalPedGroup, Int32 PedWithinGroup, Int32 MI)
{
    m_PedGroups[TotalPedGroup][PedWithinGroup] = MI;
}

inline void CPopulation::SetPedGroupPedIsEmpty(Int32 TotalPedGroup, Int32 PedWithinGroup)
{
    m_PedGroups[TotalPedGroup][PedWithinGroup] = 2000;
}

inline void CPopulation::SetCarGroupCar(Int32 CarGroup, Int32 CarWithinGroup, Int32 MI)
{
    m_CarGroups[CarGroup][CarWithinGroup] = MI;
}

inline void CPopulation::SetCarGroupCarIsEmpty(Int32 CarGroup, Int32 CarWithinGroup)
{
    m_CarGroups[CarGroup][CarWithinGroup] = 2000;
}

inline void CPopulation::SetNumPedsInGroup(Int32 TotalPedGroup, Int32 Num)
{
    m_nNumPedsInGroup[TotalPedGroup] = Num;
}

inline void CPopulation::SetNumCarsInGroup(Int32 CarGroup, Int32 Num)
{
    m_nNumCarsInGroup[CarGroup] = Num;
}

// the body is from its inlined copies (CStreaming::RemoveCurrentZonesModels)
inline bool CPopulation::GetPedGroupPedIsEmpty(Int32 PedGroup, Int32 PedWithinGroup, Int32 WorldZone)
{
    return m_PedGroups[m_TranslationArray[PedGroup][WorldZone]][PedWithinGroup] == 2000;
}

// the body is from its inlined copies (CStreaming::AddToLoadedVehiclesList)
inline bool CPopulation::IsCarInCarGroup(Int32 CarGroup, Int32 MI)
{
    for (Int32 C = 0; C < m_nNumCarsInGroup[CarGroup]; C++)
    {
        if (m_CarGroups[CarGroup][C] == MI)
            return true;
    }
    return false;
}

// the bodies are from their inlined copies (CStreaming::StreamZoneModels_Gangs)
inline Int32 CPopulation::GetCarGroupCar(Int32 CarGroup, Int32 CarWithinGroup)
{
    return m_CarGroups[CarGroup][CarWithinGroup];
}

inline bool CPopulation::GetCarGroupCarIsEmpty(Int32 CarGroup, Int32 CarWithinGroup)
{
    return m_CarGroups[CarGroup][CarWithinGroup] == 2000;
}

inline Int32 CPopulation::GetNumCarsInGroup(Int32 CarGroup)
{
    return m_nNumCarsInGroup[CarGroup];
}
