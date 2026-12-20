// CPopulation::AddToPopulation: the loop's exit test after SetClumpAlpha (NumPedsInGroup <= 1) is a guess with no
// source line: see the function.
#include "population.h"
#include "../Animation/CutsceneMgr.h"
#include "../Control/darkel.h"
#include "../Control/gangwars.h"
#include "../Collision/ColPoint.h"
#include "../Collision/ColStore.h"
#include "../Collision/Collision.h"
#include "../Animation/AnimManager.h"
#include "../Control/cheat.h"
#include "../Control/pathfind.h"
#include "../Control/script.h"
#include "../Core/Camera.h"
#include "../Core/Clock.h"
#include "../Core/SurfaceTable.h"
#include "../Core/General.h"
#include "../Core/ModelIndices.h"
#include "../Core/Pools.h"
#include "../Core/Timer.h"
#include "../Core/World.h"
#include "../Core/player.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/PedModelInfo.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Objects/CutsceneObject.h"
#include "../Objects/DummyObject.h"
#include "../Objects/Object.h"
#include "../Peds/Ped.h"
#include "../Peds/PedGroup.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/PlayerPed.h"
#include "../Peds/copped.h"
#include "../Peds/CivilianPed.h"
#include "../Peds/EmergencyPed.h"
#include "../Weapons/WeaponInfo.h"
#include "../Renderer/2DEffect.h"
#include "../Vehicles/Vehicle.h"
#include "../Vehicles/Automobile.h"
#include "../Control/carctrl.h"
#include "../Task/TaskAttack.h"
#include "../Vehicles/WaterLevel.h"
#include "../FrontEnd/MobileSettings.h"
#include "../Task/TaskCarUtils.h"
#include "../Peds/PopCycle.h"
#include "../Renderer/Streaming.h"
#include "../Renderer/glass.h"
#include "../Renderer/specialfx.h"
#include "../Renderer/weather.h"
#include "../Renderer/zonecull.h"
#include "../RwStuff/VisibilityPlugins.h"
#include "../Task/TaskSecondary.h"
#include "../Task/TaskTypes.h"
#include "Gangs.h"
#include "../Event/Events.h"
#include "../Peds/PedAttractor.h"
#include "../Task/TaskBasic.h"
#include "../Task/TaskGoTo.h"
#include "../Task/TaskPartner.h"
#include "../Task/TaskSeekEntity.h"
#include "../Control/gamelogic.h"
#include "../Peds/pedplacement.h"
#include <float.h>
#include <string.h>
#include <strings.h>
#include "../Core/ModelIds.h"

int32 CPopulation::ms_nNumCivMale;
int32 CPopulation::ms_nNumCivFemale;
int32 CPopulation::ms_nNumCop;
int32 CPopulation::ms_nNumEmergency;
int32 CPopulation::ms_nNumGang[10];
int32 CPopulation::ms_nNumDealers;
int32 CPopulation::ms_nTotalCarPassengerPeds;
int32 CPopulation::ms_nTotalCivPeds;
int32 CPopulation::ms_nTotalGangPeds;
int32 CPopulation::ms_nTotalPeds;
int32 CPopulation::ms_nTotalMissionPeds;
UInt8 CPopulation::m_CountDownToPedsAtStart;
bool CPopulation::m_bIsHospital;
bool CPopulation::m_bDontCreateRandomGangMembers;
bool CPopulation::m_bOnlyCreateRandomGangMembers;
bool CPopulation::m_bDontCreateRandomCops;
bool CPopulation::m_bMoreCarsAndFewerPeds;
CVector CPopulation::RegenerationPoint_a;
CVector CPopulation::RegenerationPoint_b;
CVector CPopulation::RegenerationFront;
bool CPopulation::bZoneChangeHasHappened;
bool CPopulation::bInPoliceStation;
Int32 CPopulation::NumMiamiViceCops;
Int32 CPopulation::CurrentWorldZone;
UInt16 CPopulation::m_PedGroups[57][21];
UInt16 CPopulation::m_CarGroups[34][23];
Int16 CPopulation::m_nNumPedsInGroup[57];
Int16 CPopulation::m_nNumCarsInGroup[34];
CLoadedCarGroup CPopulation::m_LoadedGangCars[11];
CLoadedCarGroup CPopulation::m_AppropriateLoadedCars;
CLoadedCarGroup CPopulation::m_InAppropriateLoadedCars;
CLoadedCarGroup CPopulation::m_LoadedBoats;

float CPopulation::PedDensityMultiplier = 1.0f;
Int32 CPopulation::m_AllRandomPedsThisType = -1;
Int32 CPopulation::MaxNumberOfPedsInUse = 25;
Int32 CPopulation::NumberOfPedsInUseInterior = 40;
UInt32 CPopulation::m_TranslationArray[33][3] = {
    {0, 1, 2},    {3, 4, 5},    {6, 7, 8},    {9, 9, 9},    {10, 10, 10}, {11, 12, 13}, {14, 15, 16},
    {17, 18, 19}, {20, 21, 22}, {23, 24, 25}, {26, 27, 28}, {29, 29, 29}, {30, 31, 32}, {33, 34, 35},
    {36, 37, 38}, {39, 39, 39}, {40, 40, 40}, {41, 41, 41}, {42, 42, 42}, {43, 43, 43}, {44, 44, 44},
    {45, 45, 45}, {46, 46, 46}, {47, 47, 47}, {48, 48, 48}, {49, 49, 49}, {50, 50, 50}, {51, 51, 51},
    {52, 52, 52}, {53, 53, 53}, {54, 54, 54}, {55, 55, 55}, {56, 56, 56},
};

void CPopulation::Initialise()
{
    ms_nNumCivMale = 0;
    ms_nNumCivFemale = 0;
    ms_nNumCop = 0;
    ms_nNumEmergency = 0;
    for (Int32 C = 0; C < 10; C++)
    {
        ms_nNumGang[C] = 0;
    }
    ms_nTotalCarPassengerPeds = 0;
    ms_nTotalCivPeds = 0;
    ms_nTotalGangPeds = 0;
    ms_nTotalPeds = 0;
    ms_nTotalMissionPeds = 0;

    m_CountDownToPedsAtStart = 5;

    m_bIsHospital = false;

    bZoneChangeHasHappened = false;

    PedDensityMultiplier = 1.0f;
    m_AllRandomPedsThisType = -1;
    MaxNumberOfPedsInUse = 25;
    NumberOfPedsInUseInterior = 40;
    bInPoliceStation = false;
    m_bDontCreateRandomGangMembers = false;
    m_bOnlyCreateRandomGangMembers = false;
    m_bDontCreateRandomCops = false;
    m_bMoreCarsAndFewerPeds = false;

    LoadPedGroups();
    LoadCarGroups();
}

void CPopulation::Shutdown()
{
}

void CPopulation::Update(bool bAddPeds)
{
    switch (CWeather::WeatherRegion)
    {
    case WEATHERREGION_DEFAULT:
    case WEATHERREGION_LA:
    case WEATHERREGION_DESERT:
        CurrentWorldZone = POP_WORLD_ZONE_DEFAULT;
        break;
    case WEATHERREGION_SF:
        CurrentWorldZone = POP_WORLD_ZONE_SF;
        break;
    case WEATHERREGION_VEGAS:
        CurrentWorldZone = POP_WORLD_ZONE_VEGAS;
        break;
    }

    ManagePopulation();
    RemovePedsIfThePoolGetsFull();

    // lines 350-353 left no code: the call to this empty function is inlined away, but it places the function
    // between RemovePedsIfThePoolGetsFull and GeneratePedsAtStartOfGame (first reference)
    MoveCarsAndPedsOutOfAbandonedZones();

    if (m_CountDownToPedsAtStart)
    {
        if (--m_CountDownToPedsAtStart == 0)
            GeneratePedsAtStartOfGame();
    }
    else
    {
        ms_nTotalCivPeds = ms_nNumCivMale + ms_nNumCivFemale;
        ms_nTotalGangPeds = 0;
        for (Int32 C = 0; C < 10; C++)
        {
            ms_nTotalGangPeds += ms_nNumGang[C];
        }
        ms_nTotalPeds = ms_nTotalCivPeds + ms_nTotalGangPeds + ms_nNumCop + ms_nNumEmergency;

        if (!CCutsceneMgr::IsCutsceneProcessing() && bAddPeds)
        {
            bool bMorePedsNeeded = AddToPopulation(
                TheCamera.GenerationDistMultiplier * PED_CREATION_MIN_RADIUS * PedCreationDistMultiplier(),
                TheCamera.GenerationDistMultiplier * PED_CREATION_MAX_RADIUS * PedCreationDistMultiplier(),
                PED_CREATION_CLOSE_RADIUS * PedCreationDistMultiplier() - PED_CREATION_CLOSE_DEPTH,
                PED_CREATION_CLOSE_RADIUS * PedCreationDistMultiplier());

            if (bMorePedsNeeded)
            {
                GeneratePedsAtAttractors(
                    FindPlayerCentreOfWorld(CWorld::PlayerInFocus),
                    TheCamera.GenerationDistMultiplier * PED_CREATION_MIN_RADIUS * PedCreationDistMultiplier(),
                    TheCamera.GenerationDistMultiplier * PED_CREATION_MAX_RADIUS * PedCreationDistMultiplier(),
                    PED_CREATION_CLOSE_RADIUS * PedCreationDistMultiplier() - PED_CREATION_CLOSE_DEPTH,
                    PED_CREATION_CLOSE_RADIUS * PedCreationDistMultiplier(), !CGame::currArea ? -1 : 7, 1);
            }
        }
    }
}

void CPopulation::GeneratePedsAtStartOfGame()
{
    Int16 Tries;

    for (Tries = 0; Tries < 100; Tries++)
    {
        ms_nTotalCivPeds = ms_nNumCivMale + ms_nNumCivFemale;
        ms_nTotalGangPeds = 0;
        for (Int32 C = 0; C < 10; C++)
        {
            ms_nTotalGangPeds += ms_nNumGang[C];
        }
        ms_nTotalPeds =
            ms_nTotalCivPeds + ms_nTotalGangPeds + ms_nNumCop + ms_nNumEmergency - ms_nTotalCarPassengerPeds;

        AddToPopulation(10.0f, PED_CREATION_MAX_RADIUS * PedCreationDistMultiplier(), 10.0f,
                        PED_CREATION_MAX_RADIUS * PedCreationDistMultiplier());
    }

    m_bIsHospital = false;

    GeneratePedsAtAttractors(FindPlayerCentreOfWorld(CWorld::PlayerInFocus), 10.0f,
                             PED_CREATION_MAX_RADIUS * PedCreationDistMultiplier(), 10.0f,
                             PED_CREATION_MAX_RADIUS * PedCreationDistMultiplier(), -1, 1);
}

float CPopulation::FindDummyDistForModel(Int32 ModelIndex)
{
    if (ModelIndex == MI_SAMSITE || ModelIndex == MI_SAMSITE2)
        return 750.0f;
    return 80.0f;
}

void CPopulation::ManageObject(CObject *pObj, const CVector &vecCentre)
{
    if (pObj->CanBeDeleted())
    {
        CVector vecTargetObject = pObj->GetPosition() - vecCentre;
        float fDistance = vecTargetObject.Magnitude();

        if (pObj->ObjectCreatedBy == TEMP_OBJECT)
        {
            if (pObj->GetModelIndex() == MI_ROADWORKBARRIER1 || pObj->GetModelIndex() == MI_ROADBLOCKFUCKEDCAR1 ||
                pObj->GetModelIndex() == MI_ROADBLOCKFUCKEDCAR2 || pObj->GetModelIndex() == MI_BEACHBALL)
            {
                if (fDistance > 120.0f)
                {
                    CWorld::Remove(pObj);
                    delete pObj;
                }
            }
            else if (pObj->GetModelIndex() >= MI_BEACHTOWEL01 && pObj->GetModelIndex() <= MI_BEACHTOWEL04)
            {
                if (fDistance > 85.5f || (fDistance > 35.0f && !pObj->GetIsOnScreen()))
                {
                    CWorld::Remove(pObj);
                    delete pObj;
                }
            }
            else
            {
                if (fDistance > 75.5f || (fDistance > 25.0f && pObj->GetIsOnScreen() != true) ||
                    CTimer::GetTimeInMilliseconds() > pObj->m_nEndOfLifeTime)
                {
                    CWorld::Remove(pObj);
                    delete pObj;
                }
                else if (pObj->GetRwObject())
                {
                    if (RwObjectGetType(pObj->GetRwObject()) == rpCLUMP)
                    {
                        if (pObj->m_nObjectFlags.bFadeOut)
                        {
                            if (CVisibilityPlugins::GetClumpAlpha((RpClump *)pObj->GetRwObject()) == 0 ||
                                !pObj->IsVisible())
                            {
                                CWorld::Remove(pObj);
                                delete pObj;
                            }
                        }
                    }
                }
            }
        }
        else
        {
            float fResetDist;
            if (pObj->GetRelatedDummy())
            {
                CVector vecResetDist = pObj->GetRelatedDummy()->GetPosition() - vecCentre;
                fResetDist = vecResetDist.Magnitude();
            }
            else
            {
                fResetDist = 100000.0f;
            }

            if (fDistance > FindDummyDistForModel(pObj->GetModelIndex()) &&
                fResetDist > FindDummyDistForModel(pObj->GetModelIndex()))
            {
                ConvertToDummyObject(pObj);
            }
        }
    }
}

void CPopulation::ManageDummy(CDummy *pDummy, const CVector &vecCentre)
{
    if (pDummy->IsInCurrentArea())
    {
        if (pDummy->m_nFlags.bIsVisible)
        {
            CDummyObject *pDummyObject = (CDummyObject *)pDummy;
            CVector vecTargetObject = pDummyObject->GetPosition() - vecCentre;
            float fDistance = vecTargetObject.Magnitude();

            if (fDistance < FindDummyDistForModel(pDummyObject->GetModelIndex()))
            {
                ConvertToRealObject(pDummyObject);
            }
        }
    }
}

void CPopulation::ManagePed(CPed *pPed, const CVector &vecCentre)
{
    // the columns at line 560 have a `!` before the call: the body is nested, not an early return
    if (!pPed->IsPlayer())
    {
        if (pPed->CanBeDeleted() && !pPed->m_nPedFlags.bInVehicle &&
            !(pPed->m_pAttachToEntity && pPed->m_pAttachToEntity->GetType() == ENTITY_TYPE_VEHICLE))
        {
            int32 timeSinceDead = CTimer::GetTimeInMilliseconds() - pPed->m_nTimeOfDeath;
            if (pPed->GetPedState() == PED_DEAD &&
                (timeSinceDead > 30000 || (CDarkel::FrenzyOnGoing() && timeSinceDead > 15000) ||
                 (timeSinceDead > 8000 && CGangWars::GangWarFightingGoingOn() == true)))
            {
                pPed->m_nPedFlags.bFadeOut = true;
            }

            if (pPed->m_nPedFlags.bFadeOut && CVisibilityPlugins::GetClumpAlpha((RpClump *)pPed->GetRwObject()) == 0)
            {
                RemovePed(pPed);
            }
            else
            {
                float DiffX = pPed->GetPosition().x - vecCentre.x;
                float DiffY = pPed->GetPosition().y - vecCentre.y;
                float Dist = CMaths::Sqrt(DiffX * DiffX + DiffY * DiffY);
                bool bRemovePed = false;

                {
                    float fDist = pPed->fRemoveRangeMultiplier * Dist;
                    if (pPed->GetPedType() >= PEDTYPE_GANG1 && pPed->GetPedType() <= PEDTYPE_GANG10)
                    {
                        fDist -= 30.0f;
                    }
                    else if (pPed->m_nPedFlags.bDeadPedInFrontOfCar && pPed->m_pMyAccidentVehicle)
                    {
                        fDist = 0.0f;
                    }

                    if (TheCamera.GenerationDistMultiplier <= 0.0001f)
                        return;

                    if (fDist >
                        PED_CULL_EXTRA_FAR_RADIUS * TheCamera.GenerationDistMultiplier * PedCreationDistMultiplier())
                    {
                        bRemovePed = true;
                    }
                    else if (!pPed->m_nPedFlags.bCullExtraFarAway &&
                             fDist > PED_CULL_RADIUS * PedCreationDistMultiplier() * TheCamera.GenerationDistMultiplier)
                    {
                        bRemovePed = true;
                    }
                    else if (fDist > PED_CREATION_CLOSE_RADIUS * PedCreationDistMultiplier())
                    {
                        bool bPedIsOnScreen = pPed->GetIsOnScreen();

                        // the time test comes first (the member at column 54, the `&&` at 81, which the on-screen test
                        // takes): written the other way round, jump threading merges this test with line 667's
                        if (CTimer::GetTimeInMilliseconds() > pPed->DontUseSmallerRemovalRange && !bPedIsOnScreen)
                        {
                            // not while aiming through a scope or camera, or looking around. The Looking* tests are
                            // a continuation of the same condition (line 663 starts at the condition's column, 12)
                            if (TheCamera.Cams[TheCamera.ActiveCam].Mode != CCam::MODE_SNIPER &&
                                TheCamera.Cams[TheCamera.ActiveCam].Mode != CCam::MODE_SNIPER_RUNABOUT &&
                                TheCamera.Cams[TheCamera.ActiveCam].Mode != CCam::MODE_CAMERA &&
                                (!TheCamera.Cams[TheCamera.ActiveCam].LookingLeft) &&
                                (!TheCamera.Cams[TheCamera.ActiveCam].LookingRight) &&
                                (!TheCamera.Cams[TheCamera.ActiveCam].LookingBehind))
                            {
                                bRemovePed = true;
                            }
                        }

                        if (bPedIsOnScreen == true)
                        {
                            pPed->DontUseSmallerRemovalRange =
                                CTimer::GetTimeInMilliseconds() + (pPed->GetPedType() == PEDTYPE_COP ? 10000 : 4000);
                        }
                    }
                    else
                    {
                        pPed->DontUseSmallerRemovalRange =
                            CTimer::GetTimeInMilliseconds() + (pPed->GetPedType() == PEDTYPE_COP ? 10000 : 4000);
                    }
                }

                if (bRemovePed == true)
                {
                    if (pPed->GetIsOnScreen() == true)
                        pPed->m_nPedFlags.bFadeOut = true;
                    else
                        RemovePed(pPed);
                }
            }
        }
    }
}

void CPopulation::ManageAllPopulation()
{
    CVector vecCentre = FindPlayerCentreOfWorld(CWorld::PlayerInFocus);

    CObject *pObjHeld = NULL;
    CTask *pTask = FindPlayerPed(0)->GetPedIntelligence()->GetTaskHold(false);
    if (pTask && pTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_HOLD_ENTITY)
    {
        if (((CTaskSimpleHoldEntity *)pTask)->GetEntityBeingHeld()->GetIsTypeObject())
            pObjHeld = (CObject *)((CTaskSimpleHoldEntity *)pTask)->GetEntityBeingHeld();
    }

    CObjectPool &objectPool = CPools::GetObjectPool();
    int32 i = objectPool.GetSize();
    while (i--)
    {
        CObject *pObject = objectPool.GetSlot(i);
        if (pObject && pObject != pObjHeld)
            ManageObject(pObject, vecCentre);
    }

    CDummyPool &dummyPool = CPools::GetDummyPool();
    i = dummyPool.GetSize();
    while (i--)
    {
        CDummy *pDummy = dummyPool.GetSlot(i);
        if (pDummy)
            ManageDummy(pDummy, vecCentre);
    }
}

void CPopulation::ManagePopulation()
{
    CVector vecCentre;
    CVector vecTargetObject, vecResetDist;
    CVector vecTargetPed;
    CPedPool &pPedPool = CPools::GetPedPool();
    CDummyPool &pDummyPool = CPools::GetDummyPool();
    CObjectPool &pObjPool = CPools::GetObjectPool();
    CPed *pPed;
    CDummy *pDummy;
    CObject *pObj;
    Int32 CurrSlot;
    Int16 Batch;
    int32 PoolSize;

    Batch = CTimer::m_FrameCounter & 31;

    vecCentre = FindPlayerCentreOfWorld(CWorld::PlayerInFocus);

    PoolSize = pObjPool.GetSize();
    for (CurrSlot = PoolSize * Batch / 32; CurrSlot < PoolSize * (Batch + 1) / 32; CurrSlot++)
    {
        pObj = pObjPool.GetSlot(CurrSlot);
        if (pObj)
            ManageObject(pObj, vecCentre);
    }

    PoolSize = pDummyPool.GetSize();
    for (CurrSlot = PoolSize * Batch / 32; CurrSlot < PoolSize * (Batch + 1) / 32; CurrSlot++)
    {
        pDummy = pDummyPool.GetSlot(CurrSlot);
        if (pDummy)
            ManageDummy(pDummy, vecCentre);
    }

    CurrSlot = pPedPool.GetSize();
    while (CurrSlot--)
    {
        pPed = pPedPool.GetSlot(CurrSlot);
        if (pPed)
            ManagePed(pPed, vecCentre);
    }
}

Int32 CPopulation::FindNumberOfPedsWeCanPlaceOnBenches()
{
    Int32 ReturnVal;
    Int32 MaxNumCivilians = MIN(MaxNumberOfPedsInUse, CPopCycle::m_NumOther_Peds);
    MaxNumCivilians *= CPopulation::PedDensityMultiplier * CPopulation::FindPedMultiplierMotorway() *
                       CPopulation::FindPedDensityMultiplierCullZone();

    if (CGame::currArea)
    {
        MaxNumCivilians = NumberOfPedsInUseInterior;
    }

    ReturnVal = MaxNumCivilians - ms_nNumCivMale - ms_nNumCivFemale;

    ReturnVal += 2;

    return ReturnVal;
}

float CPopulation::FindPedDensityMultiplierCullZone()
{
    if (CCullZones::FewerPeds())
        return 0.6f;
    return 1.0f;
}

void CPopulation::RemovePedsIfThePoolGetsFull()
{
    if ((CTimer::m_FrameCounter & 7) == 5)
    {
        CPedPool &pool = CPools::GetPedPool();

        if (pool.GetNoOfFreeSpaces() < 8)
        {
            int32 i;
            CPed *pPed;
            float NearestDist, Dist;
            CPed *pNearestPed;

            NearestDist = 10000000.0f;
            pNearestPed = NULL;
            i = pool.GetSize();
            while (i--)
            {
                pPed = pool.GetSlot(i);
                if (pPed)
                {
                    if (pPed->CanBeDeleted())
                    {
                        Dist = (TheCamera.GetPosition() - pPed->GetPosition()).Magnitude();
                        if (Dist < NearestDist)
                        {
                            NearestDist = Dist;
                            pNearestPed = pPed;
                        }
                    }
                }
            }

            if (pNearestPed)
            {
                CWorld::Remove(pNearestPed);
                delete pNearestPed;
            }
        }
    }
}

void CPopulation::RemoveAllRandomPeds()
{
    CPedPool &pool = CPools::GetPedPool();

    Int32 i = pool.GetSize();
    CPed *pPed;
    while (i--)
    {
        pPed = pool.GetSlot(i);
        if (pPed)
        {
            if (pPed->CanBeDeleted())
            {
                CWorld::Remove(pPed);
                delete pPed;
            }
        }
    }
}

void CPopulation::ConvertAllObjectsToDummyObjects()
{
    CObject *pObj;
    int32 i = CPools::GetObjectPool().GetSize();

    while (i--)
    {
        pObj = CPools::GetObjectPool().GetSlot(i);
        if (pObj && pObj->ObjectCreatedBy == RANDOM_OBJECT)
        {
            ConvertToDummyObject(pObj);
        }
    }
}

void CPopulation::ConvertToRealObject(CDummyObject *pDummyObject)
{
    CObject *pObject;

    if (TestSafeForRealObject(pDummyObject) == true)
    {
        pObject = pDummyObject->CreateObject();
        if (pObject)
        {
            CWorld::Remove(pDummyObject);
            pDummyObject->m_nFlags.bIsVisible = false;

            pDummyObject->ResolveReferences();

            pObject->SetRelatedDummy(pDummyObject);

            CWorld::Add(pObject);

            if (CGlass::IsObjectGlass(pObject) && !CGlass::GlassObjectKeepsOwnModel(pObject))
            {
                pObject->m_nFlags.bIsVisible = false;
            }
            else if (pObject->GetModelIndex() == MI_BUOY || pObject->m_nPhysicalFlags.bNeverGoStatic)
            {
                pObject->SetIsStatic(false);
                pObject->SetMoveSpeed(0.0f, 0.0f, -0.001f);
                pObject->m_nPhysicalFlags.bForceFullWaterCheck = true;
                pObject->AddToMovingList();
            }
        }
    }
}

void CPopulation::ConvertToDummyObject(CObject *pObject)
{
    CDummyObject *pDummyObject = pObject->GetRelatedDummy();

    if (pDummyObject)
    {
        if (!TestRoomForDummyObject(pObject))
            return;

        pDummyObject->m_nFlags.bIsVisible = true;
        pDummyObject->UpdateFromObject(pObject);
    }

    // a bug in the original: this runs without a related dummy too, and writes through the null pointer for glass
    if (CGlass::IsObjectGlass(pObject) && !CGlass::GlassObjectKeepsOwnModel(pObject))
    {
        pDummyObject->m_nFlags.bIsVisible = false;
    }

    CWorld::Remove(pObject);
    delete pObject;

    if (pDummyObject)
    {
        CWorld::Add(pDummyObject);
    }
}

bool CPopulation::TestRoomForDummyObject(CObject *pObject)
{
    CVector Center;
    float Radius;
    Int16 Num;

    Center = pObject->GetRelatedDummy()->GetBoundCentre();
    Radius = CModelInfo::GetColModel(pObject->GetModelIndex()).GetBoundRadius();

    CWorld::FindObjectsKindaColliding(Center, Radius, false, &Num, 2, NULL, false, true, true, false, false);

    if (Num)
        return false;

    return true;
}

bool CPopulation::TestSafeForRealObject(CDummyObject *pDummy)
{
    CColModel &cCol = CModelInfo::GetColModel(pDummy->GetModelIndex());
    int32 nLeft = MAX((Int32)CMaths::Floor((pDummy->GetPosition().x - cCol.GetBoundRadius()) / WORLD_SECTOR_SIZE +
                                           WORLD_SECTOR_OFFSET),
                      0);
    int32 nBottom = MAX((Int32)CMaths::Floor((pDummy->GetPosition().y - cCol.GetBoundRadius()) / WORLD_SECTOR_SIZE +
                                             WORLD_SECTOR_OFFSET),
                        0);
    int32 nRight = MIN((Int32)CMaths::Floor((pDummy->GetPosition().x + cCol.GetBoundRadius()) / WORLD_SECTOR_SIZE +
                                            WORLD_SECTOR_OFFSET),
                       WORLD_NUM_SECTORS_X);
    int32 nTop = MIN((Int32)CMaths::Floor((pDummy->GetPosition().y + cCol.GetBoundRadius()) / WORLD_SECTOR_SIZE +
                                          WORLD_SECTOR_OFFSET),
                     WORLD_NUM_SECTORS_Y);

    CVector centre;
    float radius = pDummy->GetBoundRadius();
    pDummy->GetBoundCentre(centre);

    int32 nNoOfCollisions;
    static CColPoint aTempColPoints[32];

    for (int32 y = nBottom; y <= nTop; y++)
    {
        for (int32 x = nLeft; x <= nRight; x++)
        {
            CRepeatSector &rsector = CWorld::GetRepeatSector(x, y);
            CPtrNode *pNode = rsector.GetOverlapVehiclePtrList().GetHeadPtr();
            while (pNode)
            {
                CEntity *pEntity3 = (CEntity *)pNode->GetPtr();
                pNode = pNode->GetNextPtr();

                if (pEntity3->GetScanCode() != CWorld::GetCurrentScanCode() && pEntity3->GetIsTouching(centre, radius))
                {
                    pEntity3->SetScanCode(CWorld::GetCurrentScanCode());
                    nNoOfCollisions =
                        CCollision::ProcessColModels(pDummy->GetMatrix(), cCol, pEntity3->GetMatrix(),
                                                     pEntity3->GetColModel(), aTempColPoints, NULL, NULL, false);
                    if (nNoOfCollisions > 0)
                        return false;
                }
            }
        }
    }

    return true;
}

// The gang size and radius tests come after the cop/civilian if/else (lines 1407 and 1431 share their column, one
// tab less than the else arm's), so the cop path goes through both (jump-threaded); fMinR..fMaxRClose are copies of
// the radii (the DWARF has fMaxR, fMinRClose and fMaxRClose in the radii's registers and the closer radii's
// parameters with no location after the adds), and the four adds' columns (9, 9, 14, 14) are those names' `+=`.
bool CPopulation::AddToPopulation(float fMinRad, float fMaxRad, float fMinRadClose, float fMaxRadClose)
{
    ePedType NewPedType;
    Int32 NewPedOccupation;
    Int32 NewPedMaleOccupation = -1;
    Int32 NewPedFemaleOccupation = -1;
    CVector PlayerPos;
    CVector vecResult;
    bool bResult;
    bool bMoreCopsNeeded;
    CNodeAddress FromNode, ToNode;
    float fFraction;
    float GroundZ, RandomFraction;
    Int32 NumPedsInGroup, PedInGroup;
    float MaxNumPeds;
    CPed *pFirstPed, *pThisPed;
    bool FoundGround;
    Int32 PlayerForGeneration = CWorld::PlayerInFocus;
    bool bIsSecurityGuard = false;
    UInt8 MaxCopsInPursuit;
    CPlayerInfo *pPlayer = &CWorld::Players[PlayerForGeneration];
    bool bMorePedsNeeded = false;  // the DWARF has const_value 0 for both flags

    if (CGangWars::DontCreateCivilians() || CCheat::IsCheatActive(CCheat::WASTELAND_CHEAT))
        return false;

    PlayerPos = FindPlayerCentreOfWorld(CWorld::PlayerInFocus);

    static int iter = 0;
    iter++;
    if (!(iter & 1) && FindPlayerVehicle(-1, false))
    {
        float lookAhead = 1.5f;
        PlayerPos.x += FindPlayerVehicle(-1, false)->m_vecMoveSpeed.x * lookAhead;
        PlayerPos.y += FindPlayerVehicle(-1, false)->m_vecMoveSpeed.y * lookAhead;
    }

    CVector vecPedSpawnOrigin, vecPedSpawnLookahead;

    if (pPlayer->pPed->GetPlayerWanted()->GetWantedLevel() >= 3 &&
        ms_nNumCop < pPlayer->pPed->GetPlayerWanted()->m_nMaxCopsInPursuit && !CGangWars::GangWarFightingGoingOn() &&
        !pPlayer->pPed->m_nPedFlags.bInVehicle &&
        (CCarCtrl::NumLawEnforcerCars >= pPlayer->pPed->GetPlayerWanted()->m_nMaxCopCarsInPursuit ||
         CCarCtrl::NumRandomCars >=
             CWorld::Players[PlayerForGeneration].CarDensityForCurrentZone * CCarCtrl::CarDensityMultiplier ||
         CCarCtrl::NumLawEnforcerCars + CCarCtrl::NumRandomCars + CCarCtrl::NumMissionCars + CCarCtrl::NumParkedCars +
                 CCarCtrl::NumAmbulancesOnDuty + CCarCtrl::NumFireTrucksOnDuty >=
             CCarCtrl::MaxNumberOfCarsInUse))
    {
        fMinRad = PedCreationDistMultiplier() * PED_CREATION_MIN_RADIUS;
        fMaxRad = PedCreationDistMultiplier() * PED_CREATION_MAX_RADIUS;
        bMoreCopsNeeded = true;
    }
    else
    {
        bMoreCopsNeeded = false;
    }

    if (CGameLogic::LaRiotsActiveHere() && PedDensityMultiplier > 0.1f && ms_nNumCop < 1)
        bMoreCopsNeeded = true;

    MaxNumberOfPedsInUse = MobileSettings::Get(MS_Visuals) < 3 ? 17 : 25;
    MaxNumPeds = MaxNumberOfPedsInUse;
    {
        // the frenzy multiplier is 1, so only the call is left
        float Mult = 1.0f;
        if (CDarkel::FrenzyOnGoing())
            Mult = 1.0f;
        MaxNumPeds *= Mult;
    }

    MaxNumPeds = MIN(CPopCycle::m_NumDealers_Peds + CPopCycle::m_NumGangs_Peds + CPopCycle::m_NumCops_Peds +
                         CPopCycle::m_NumOther_Peds,
                     MaxNumPeds);

    if (CGame::currArea)
        MaxNumPeds = NumberOfPedsInUseInterior;

    MaxNumPeds *= PedDensityMultiplier * FindPedDensityMultiplierCullZone();

    if (m_bIsHospital)
        MaxNumPeds *= 0.42f;

    if (ms_nTotalPeds < MaxNumPeds)
        bMorePedsNeeded = true;

    // one block, not an early return (#2630): the original's `||` is at column 35 one tab in, as the parentheses
    // give
    if ((ms_nTotalPeds < MaxNumPeds) || bMoreCopsNeeded)
    {
        if (bMoreCopsNeeded)
        {
            NewPedType = PEDTYPE_COP;
            NewPedOccupation = ChoosePolicePedOccupation();
        }
        else
        {
            if (!CPopCycle::FindNewPedType(&NewPedType, &NewPedOccupation, PlayerPos.z > 950.0f, PlayerPos.z > 950.0f))
                return bMorePedsNeeded;

            if (NewPedType == PEDTYPE_CIVMALE || NewPedType == PEDTYPE_CIVFEMALE)
            {
                if (CGeneral::GetRandomNumberInRange(0.0f, 1.0f) > 0.9f)
                {
                    ChooseCivilianCoupleOccupations(NewPedMaleOccupation, NewPedFemaleOccupation);
                    if (NewPedMaleOccupation == -1 || NewPedFemaleOccupation == -1)
                        return bMorePedsNeeded;
                    NewPedType = ((CPedModelInfo *)CModelInfo::GetModelInfo(NewPedMaleOccupation))->GetDefaultPedType();
                }
            }

            if (m_AllRandomPedsThisType > 0)
                NewPedType = (ePedType)m_AllRandomPedsThisType;
        }

        if (NewPedType >= PEDTYPE_GANG1 && NewPedType <= PEDTYPE_GANG10)
            NumPedsInGroup = CPedGroupPlacer::ComputeRandomisedGangSize();
        else
            NumPedsInGroup = 1;

        float fMinR = fMinRad;
        float fMaxR = fMaxRad;
        float fMinRClose = fMinRadClose;
        float fMaxRClose = fMaxRadClose;
        if (NewPedType >= PEDTYPE_GANG1 && NewPedType <= PEDTYPE_GANG10)
        {
            fMinR += 30.0f;
            fMaxR += 30.0f;
            fMinRClose += 0.0f;
            fMaxRClose += 0.0f;
        }

        bResult = ThePaths.GeneratePedCreationCoors(
            PlayerPos.x, PlayerPos.y, fMinR, fMaxR, fMinRClose, fMaxRClose, &vecResult, &FromNode, &ToNode, &fFraction,
            NewPedType == PEDTYPE_COP && FindPlayerWanted(-1)->m_WantedLevel > 0, NULL);

        if (!bResult)
            return bMorePedsNeeded;

        {
            Int32 Density = MIN(ThePaths.FindNodePointer(FromNode)->Density, ThePaths.FindNodePointer(ToNode)->Density);
            if ((CGeneral::GetRandomNumber() & 15) > Density)
                return bMorePedsNeeded;

            ThePaths.TakeWidthIntoAccountForCoors(FromNode, ToNode, CGeneral::GetRandomNumber(), &vecResult.x,
                                                  &vecResult.y);

            if (NewPedType >= PEDTYPE_GANG1 && NewPedType <= PEDTYPE_GANG10)
            {
                PlaceGangMembers(NewPedType, NumPedsInGroup, vecResult);
                return bMorePedsNeeded;
            }

            if (NewPedMaleOccupation >= 0 && NewPedFemaleOccupation >= 0)
            {
                PlaceCouple(PEDTYPE_CIVMALE, NewPedMaleOccupation, PEDTYPE_CIVFEMALE, NewPedFemaleOccupation,
                            vecResult);
                return bMorePedsNeeded;
            }

            // the model IDs are literals: there's no enum for them in the DWARF
            pFirstPed = NULL;
            for (PedInGroup = 0; PedInGroup < NumPedsInGroup; PedInGroup++)
            {
                if (NewPedType == PEDTYPE_COP)
                {
                    if (NewPedOccupation == COPTYPE_FBI)
                    {
                        if (!CStreaming::HasModelLoaded(MODEL_FBI))
                            return bMorePedsNeeded;
                        if (!CStreaming::HasModelLoaded(CWeaponInfo::GetWeaponInfo(WEAPONTYPE_MP5, 1)->GetModelId()))
                            return bMorePedsNeeded;
                    }
                    else if (NewPedOccupation == COPTYPE_SWAT)
                    {
                        if (!CStreaming::HasModelLoaded(MODEL_SWAT))
                            return bMorePedsNeeded;
                        if (!CStreaming::HasModelLoaded(
                                CWeaponInfo::GetWeaponInfo(WEAPONTYPE_MICRO_UZI, 1)->GetModelId()))
                            return bMorePedsNeeded;
                    }
                    else if (NewPedOccupation == COPTYPE_ARMY)
                    {
                        if (!CStreaming::HasModelLoaded(MODEL_ARMY))
                            return bMorePedsNeeded;
                        if (!CStreaming::HasModelLoaded(CWeaponInfo::GetWeaponInfo(WEAPONTYPE_MP5, 1)->GetModelId()))
                            return bMorePedsNeeded;
                        if (!CStreaming::HasModelLoaded(
                                CWeaponInfo::GetWeaponInfo(WEAPONTYPE_GRENADE, 1)->GetModelId()))
                            return bMorePedsNeeded;
                    }
                }
                else if (!CModelInfo::GetModelInfo(NewPedOccupation)->GetRwObject())
                {
                    return bMorePedsNeeded;
                }

                vecResult.z += 0.7f;
                RandomFraction = CGeneral::GetRandomNumber();

                if (pFirstPed)
                {
                    float fx = CGeneral::GetRandomNumberInRange(PedInGroup * 0.75f, (PedInGroup + 1.0f) * 0.75f);
                    float fy = CGeneral::GetRandomNumberInRange(PedInGroup * 0.75f, (PedInGroup + 1.0f) * 0.75f);
                    if (CGeneral::GetRandomNumber() & 1)
                        fx = -fx;
                    if (CGeneral::GetRandomNumber() & 1)
                        fy = -fy;
                    vecResult.x = pFirstPed->GetPosition().x + fx;
                    vecResult.y = fy + pFirstPed->GetPosition().y;
                }

                if (!CPedPlacement::IsPositionClearForPed(vecResult, -1.0f, -1, NULL, true, true, true))
                    return bMorePedsNeeded;

                if (PedInGroup + 1 < NumPedsInGroup)
                {
                    GroundZ = CWorld::FindGroundZFor3DCoord(vecResult.x, vecResult.y, vecResult.z + 2.0f, &FoundGround,
                                                            NULL) +
                              0.7f;
                    if (!FoundGround)
                        return bMorePedsNeeded;
                    vecResult.z = MAX(vecResult.z, GroundZ);
                }

                bool bGoAhead = true;
                if (TheCamera.IsSphereVisible(vecResult, 2.0f) &&
                    (vecResult - PlayerPos).Magnitude2D() < PedCreationDistMultiplier() * PED_CREATION_MIN_RADIUS)
                    bGoAhead = false;
                else if (((CPedModelInfo *)CModelInfo::GetModelInfo(NewPedOccupation))->GetDefaultPedStats() ==
                         PEDSTAT_SKATER)
                    bGoAhead = IsSkateable(vecResult);

                if (IsSunbather(NewPedOccupation) &&
                    (CClock::GetGameClockHours() < 8 || CClock::GetGameClockHours() > 19))
                    return bMorePedsNeeded;

                if (NewPedType == PEDTYPE_DEALER && bGoAhead &&
                    FindDistanceToNearestPedOfType(PEDTYPE_DEALER, vecResult) < 20.0f)
                    bGoAhead = false;

                if (bGoAhead && NewPedType >= PEDTYPE_GANG1 && NewPedType <= PEDTYPE_GANG10 &&
                    NewPedType != PEDTYPE_GANG2)
                {
                    if (vecResult.x > 2400.0f && vecResult.x < 2540.0f && vecResult.y > -1730.0f &&
                        vecResult.y < -1625.0f)
                        bGoAhead = false;
                }

                if (!bGoAhead)
                    return bMorePedsNeeded;

                pThisPed = AddPed(NewPedType, NewPedOccupation, vecResult, true);

                {
                    bool bIsSunbather = false;
                    bool bCreateBeachToys = false;

                    if (IsSunbather(NewPedOccupation) && (CGeneral::GetRandomNumber() & 3))
                    {
                        CColPoint colPoint;
                        CEntity *pColEntity = NULL;
                        CWorld::ProcessVerticalLine(vecResult + CVector(0.0f, 0.0f, 2.0f), vecResult.z - 2.0f, colPoint,
                                                    pColEntity, true, false, false, false, false, false, NULL);
                        if (pColEntity)
                        {
                            if (g_surfaceInfos.IsBeach(colPoint.GetSurfaceTypeB()) ||
                                colPoint.GetSurfaceTypeB() == SURFACE_TYPE_CONCRETE_BEACH ||
                                colPoint.GetSurfaceTypeB() == SURFACE_TYPE_PARKGRASS ||
                                CCheat::IsCheatActive(CCheat::BEACHPARTY_CHEAT))
                            {
                                if (CTaskComplexSunbathe::CanSunbathe() ||
                                    CCheat::IsCheatActive(CCheat::BEACHPARTY_CHEAT))
                                {
                                    bIsSunbather = true;
                                    CEntity *hitPeds[2] = {NULL, NULL};
                                    int NumHitPeds = 2;
                                    if (CPedPlacement::IsPositionClearForPed(vecResult, 3.0f, NumHitPeds, hitPeds, true,
                                                                             true, true) == true)
                                    {
                                        bool bHit;  // in the DWARF, unused
                                        for (int k = 0; k < NumHitPeds; k++)
                                        {
                                            if (hitPeds[k] && hitPeds[k] != pThisPed)
                                                bIsSunbather = false;
                                        }
                                    }
                                    // the original reads this surface here (line 1698) and tests it at the towel; which
                                    // outer local holds it is a guess
                                    bCreateBeachToys = colPoint.GetSurfaceTypeB() != SURFACE_TYPE_PARKGRASS;
                                }
                            }
                        }
                    }

                    if (bIsSunbather)
                    {
                        CVector pos = pThisPed->GetPosition();
                        CColPoint TestColPoint;
                        CEntity *TestEntity;
                        if (CWorld::ProcessVerticalLine(pos + CVector(0.0f, 0.0f, 10.0f), -10.0f, TestColPoint,
                                                        TestEntity, true, false, false, false, true, false,
                                                        NULL) == true)
                            if (DotProduct(TestColPoint.GetNormal(), CVector(0.0f, 0.0f, 1.0f)) > 0.95f)
                            {
                                const float fHeading = CGeneral::GetRandomNumberInRange(0.0f, 1.0f) * (2.0f * PI);
                                pThisPed->m_fDesiredHeading = fHeading;
                                pThisPed->m_fCurrentHeading = fHeading;
                                pThisPed->SetHeading(fHeading);

                                CObject *pTowel = NULL;
                                if (bCreateBeachToys)
                                {
                                    pos.z = TestColPoint.m_vecPosition.z + 0.04f;
                                    pTowel = CWaterLevel::CreateBeachToy(pos, BEACHTOY_BEACHTOWEL_ANY);
                                    if (pTowel)
                                    {
                                        float heading = fHeading;
                                        pTowel->SetHeading(heading);
                                        pTowel->GetMatrix().GetUp() = TestColPoint.GetNormal();
                                        pTowel->GetMatrix().GetRight() =
                                            CrossProduct(pTowel->GetMatrix().GetUp(), pTowel->GetMatrix().GetForward());
                                        pTowel->GetMatrix().GetForward() =
                                            CrossProduct(pTowel->GetMatrix().GetUp(), pTowel->GetMatrix().GetRight());
                                        pTowel->UpdateRwMatrix();
                                        pTowel->UpdateRwFrame();

                                        if (!(CGeneral::GetRandomNumber() & 3))
                                        {
                                            CVector toyPos = pos;
                                            toyPos += pTowel->GetMatrix().GetRight() *
                                                      CGeneral::GetRandomNumberInRange(-0.5f, 0.5f);
                                            toyPos += pTowel->GetMatrix().GetForward() *
                                                      CGeneral::GetRandomNumberInRange(-1.0f, 1.0f);
                                            CWaterLevel::CreateBeachToy(toyPos, BEACHTOY_LOTION);
                                        }
                                    }
                                }

                                if (CGeneral::GetRandomNumber() & 3)
                                    pThisPed->GetPedIntelligence()->AddTaskPrimary(
                                        new CTaskComplexSunbathe(pTowel, false), false);
                                else
                                    pThisPed->GetPedIntelligence()->AddTaskPrimary(
                                        new CTaskComplexSunbathe(pTowel, true), false);
                            }
                    }
                    else if (CGameLogic::LaRiotsActiveHere() == true)
                    {
                        if (CGeneral::GetRandomNumber() & 3)
                        {
                            CTaskComplexWander *pTaskWander =
                                new CTaskComplexWanderCriminal(6, CGeneral::GetRandomNumberInRange(0, 8), true);
                            pThisPed->GetPedIntelligence()->AddTaskDefault(pTaskWander, false);
                        }
                        else if (NewPedType != PEDTYPE_COP)
                        {
                            CObject *pNewTelly = new CObject(MI_TELLY, true);
                            CWorld::Add(pNewTelly);
                            pThisPed->GetPedIntelligence()->AddTaskDefault(
                                CTaskComplexWander::GetWanderTaskByPedType(*pThisPed), false);
                            CVector HoldOffset(0.0f, 0.45f, 0.35f);
                            CTask *pTaskSecond = new CTaskSimpleHoldEntity(pNewTelly, &HoldOffset, 1, 1,
                                                                           (AnimationId)318, (AssocGroupId)81, false);
                            pThisPed->GetPedIntelligence()->AddTaskSecondaryPartialAnim(pTaskSecond);
                        }
                    }
                    else
                    {
                        CTheScripts::ScriptsForBrains.CheckIfNewEntityNeedsScript(
                            pThisPed, CScriptsForBrains::PED_STREAMED, NULL);
                    }
                }

                if (PedInGroup == 0)
                    pFirstPed = pThisPed;

                CVisibilityPlugins::SetClumpAlpha((RpClump *)pThisPed->GetRwObject(), 0);
                // A guess: the original's latch tests NumPedsInGroup > 1 (line 0) before the loop condition, which keeps
                // the loop unrotated (laid out as the original's); no line of the source is left for it
                if (NumPedsInGroup <= 1)
                    return bMorePedsNeeded;
            }
        }
    }

    return bMorePedsNeeded;
}

CPed *CPopulation::AddPed(ePedType PedType, UInt32 PedOcc, const CVector &vecPosition, bool bGiveDefaultTask)
{
    CPed *pPed = NULL;
    eWeaponType weaponType;
    Int32 RandomInt;

    switch (PedType)
    {
    case PEDTYPE_CIVMALE:
    case PEDTYPE_CIVFEMALE:
        pPed = new CCivilianPed(PedType, PedOcc);
        if (CCheat::IsCheatActive(CCheat::WEAPONSFORALL_CHEAT) || CCheat::IsCheatActive(CCheat::MAYHEM_CHEAT))
        {
            switch (CGeneral::GetRandomNumber() % 5)
            {
            case 1:
                weaponType = WEAPONTYPE_BASEBALLBAT;
                break;
            case 2:
                weaponType = WEAPONTYPE_SHOTGUN;
                break;
            case 3:
                weaponType = WEAPONTYPE_M4;
                break;
            case 4:
                weaponType = WEAPONTYPE_ROCKETLAUNCHER;
                break;
            default:
                weaponType = WEAPONTYPE_PISTOL;
                break;
            }
            pPed->GiveDelayedWeapon(weaponType, 25001);
            pPed->SetCurrentWeapon(CWeaponInfo::GetWeaponInfo(weaponType, 1)->m_nWeaponSlot);
        }
        break;
    case PEDTYPE_COP:
        pPed = new CCopPed((eCopType)PedOcc);
        break;
    case PEDTYPE_MEDIC:
        pPed = new CEmergencyPed(PEDTYPE_MEDIC, PedOcc);
        break;
    case PEDTYPE_FIRE:
        pPed = new CEmergencyPed(PEDTYPE_FIRE, PedOcc);
        break;
    case PEDTYPE_GANG1:
    case PEDTYPE_GANG2:
    case PEDTYPE_GANG3:
    case PEDTYPE_GANG4:
    case PEDTYPE_GANG5:
    case PEDTYPE_GANG6:
    case PEDTYPE_GANG7:
    case PEDTYPE_GANG8:
    case PEDTYPE_GANG9:
    case PEDTYPE_GANG10:
    {
        pPed = new CCivilianPed(PedType, PedOcc);
        if (PedType == PEDTYPE_GANG7 && CCheat::IsCheatActive(CCheat::NINJA_CHEAT))
        {
            weaponType = (eWeaponType)8;
        }
        else
        {
            if (CGeneral::GetRandomNumberInRange(0, 100) > 32)
                break;

            RandomInt = CGeneral::GetRandomNumberInRange(0, 100);
            if (CGangs::Gang[PedType - PEDTYPE_GANG1].ThirdWeapon)
            {
                if (RandomInt <= 32)
                    weaponType = CGangs::Gang[PedType - PEDTYPE_GANG1].FirstWeapon;
                else if (RandomInt <= 65)
                    weaponType = CGangs::Gang[PedType - PEDTYPE_GANG1].SecondWeapon;
                else
                    weaponType = CGangs::Gang[PedType - PEDTYPE_GANG1].ThirdWeapon;
            }
            else if (CGangs::Gang[PedType - PEDTYPE_GANG1].SecondWeapon)
            {
                if (RandomInt <= 49)
                    weaponType = CGangs::Gang[PedType - PEDTYPE_GANG1].FirstWeapon;
                else
                    weaponType = CGangs::Gang[PedType - PEDTYPE_GANG1].SecondWeapon;
            }
            else
            {
                weaponType = CGangs::Gang[PedType - PEDTYPE_GANG1].FirstWeapon;
            }
        }

        if (weaponType)
        {
            pPed->GiveDelayedWeapon(weaponType, 25001);
            pPed->SetCurrentWeapon(CWeaponInfo::GetWeaponInfo(weaponType, 1)->m_nWeaponSlot);
        }
        break;
    }
    case PEDTYPE_DEALER:
    case PEDTYPE_CRIMINAL:
    case PEDTYPE_PROSTITUTE:
    case PEDTYPE_SPECIAL:
    case PEDTYPE_MISSION1:
    case PEDTYPE_MISSION2:
    case PEDTYPE_MISSION3:
    case PEDTYPE_MISSION4:
    case PEDTYPE_MISSION5:
    case PEDTYPE_MISSION6:
    case PEDTYPE_MISSION7:
    case PEDTYPE_MISSION8:
        pPed = new CCivilianPed(PedType, PedOcc);
        break;
    }

    pPed->SetPosition(vecPosition);
    pPed->SetOrientation(0.0f, 0.0f, 0.0f);
    CWorld::Add(pPed);

    if (bGiveDefaultTask == true)
    {
        if (pPed->GetPedType() == PEDTYPE_COP)
        {
            pPed->GetPedIntelligence()->AddTaskPrimary(
                new CTaskComplexWanderCop(4, CGeneral::GetRandomNumberInRange(0, 8)), false);
            pPed->GetPedIntelligence()->AddTaskDefault(new CTaskSimpleStandStill(0, true, false, 8.0f), false);
        }
        else
        {
            pPed->GetPedIntelligence()->AddTaskDefault(CTaskComplexWander::GetWanderTaskByPedType(*pPed), false);
        }

        if (PedType == PEDTYPE_PROSTITUTE && CCheat::IsCheatActive(CCheat::LOVECONQUERSALL_CHEAT))
        {
            CEventSexyPed event(FindPlayerPed(-1));
            event.SetResponseTaskType(CTaskTypes::TASK_COMPLEX_GANG_HASSLE_PED);
            pPed->GetPedIntelligence()->AddEvent(event, false);
            eWeaponType sexToy = (eWeaponType)(CGeneral::GetRandomNumberInRange(0, 4) + 10);
            pPed->GiveDelayedWeapon(sexToy, 0);
            pPed->SetCurrentWeapon(sexToy);
        }

        if (CCheat::IsCheatActive(CCheat::MAYHEM_CHEAT))
        {
            CPed *pClosest = NULL;
            float closestDist;

            CPedPool &pool = CPools::GetPedPool();
            CPed *pTestPed;
            int i;
            CVector dir;
            float dist;
            i = pool.GetSize();
            while (i--)
            {
                pTestPed = pool.GetSlot(i);
                if (pTestPed && pTestPed != pPed)
                {
                    dir = pPed->GetPosition() - pTestPed->GetPosition();
                    dist = dir.MagnitudeSqr();
                    if (!pClosest || dist < closestDist)
                    {
                        closestDist = dist;
                        pClosest = pTestPed;
                    }
                }
            }

            if (pClosest)
            {
                CEventAcquaintancePedHate eventHate(pClosest);
                eventHate.SetResponseTaskType(CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT);
                pPed->GetPedIntelligence()->AddEvent(eventHate, false);
            }
        }
    }

    return pPed;
}

CPed *CPopulation::AddDeadPedInFrontOfCar(const CVector &vPedPos, CVehicle *pVehicle)
{
    const float fRadius = 2.0f;
    if (TheCamera.IsSphereVisible(vPedPos, fRadius) == true)
    {
        if ((vPedPos - FindPlayerPed(-1)->GetPosition()).Magnitude2D() <
            PED_CREATION_MIN_RADIUS * PedCreationDistMultiplier())
            return NULL;
    }

    bool bFoundGround;
    const float fGroundZ =
        CWorld::FindGroundZFor3DCoord(vPedPos.x, vPedPos.y, vPedPos.z + 1.0f, &bFoundGround, NULL) + 1.0f;
    if (!bFoundGround)
        return NULL;

    const float z = MAX(vPedPos.z, fGroundZ);

    const int iOccupation = 7;
    if (!CModelInfo::GetModelInfo(iOccupation)->GetRwObject())
        return NULL;

    CPed *pPed = AddPed(PEDTYPE_CIVMALE, iOccupation, CVector(vPedPos.x, vPedPos.y, z), false);
    CTask *pTask =
        new CTaskComplexDie(WEAPONTYPE_UNARMED, ANIM_STD_PED, (AnimationId)15, 4.0f, 0.0f, false, false, 0, false);
    CEventScriptCommand event(CTaskManager::TASK_PRIORITY_DEFAULT, pTask, false);
    pPed->GetPedIntelligence()->AddEvent(event, false);
    pPed->m_MoneyCarried = 0;
    pPed->m_nPedFlags.bDeadPedInFrontOfCar = true;
    pPed->m_pMyAccidentVehicle = pVehicle;
    REGREF(pVehicle, (CEntity **)&pPed->m_pMyAccidentVehicle);

    CEntity *pCollidingObjects[3] = {NULL, NULL, NULL};
    if (!CPedPlacement::IsPositionClearForPed(vPedPos, fRadius, 3, pCollidingObjects, true, true, true))
    {
        for (int i = 0; i < 3; i++)
        {
            CEntity *pHit = pCollidingObjects[i];
            if (pHit && pHit != pVehicle && pHit != pPed)
            {
                RemovePed(pPed);
                return NULL;
            }
        }
    }

    CColPoint colPoints[32];
    if (CCollision::ProcessColModels(pVehicle->GetMatrix(), pVehicle->GetColModel(), pPed->GetMatrix(),
                                     CModelInfo::GetColModel(pPed->GetModelIndex()), colPoints, NULL, NULL, false))
    {
        RemovePed(pPed);
        return NULL;
    }

    CVisibilityPlugins::SetClumpAlpha((RpClump *)pPed->GetRwObject(), 0);
    return pPed;
}

void CPopulation::RemovePed(CPed *pPed)
{
    CWorld::Remove(pPed);
    delete pPed;
}

int32 CPopulation::ChoosePolicePedOccupation()
{
    return 0;
}

bool8 CPopulation::ArePedStatsCompatible(int32 pedStat1, int32 pedStat2)
{
    if (pedStat1 == PEDSTAT_PLAYER || pedStat2 == PEDSTAT_PLAYER || pedStat1 == PEDSTAT_COP ||
        pedStat2 == PEDSTAT_COP || pedStat1 == PEDSTAT_MEDIC || pedStat2 == PEDSTAT_MEDIC || pedStat1 == PEDSTAT_FIRE ||
        pedStat2 == PEDSTAT_FIRE || pedStat1 == PEDSTAT_TRAMP_MALE || pedStat2 == PEDSTAT_TRAMP_MALE ||
        pedStat1 == PEDSTAT_TRAMP_FEMALE || pedStat2 == PEDSTAT_TRAMP_FEMALE || pedStat1 == PEDSTAT_TOURIST ||
        pedStat2 == PEDSTAT_TOURIST || pedStat1 == PEDSTAT_PROSTITUTE || pedStat2 == PEDSTAT_PROSTITUTE ||
        pedStat1 == PEDSTAT_CRIMINAL || pedStat2 == PEDSTAT_CRIMINAL || pedStat1 == PEDSTAT_BUSKER ||
        pedStat2 == PEDSTAT_BUSKER || pedStat1 == PEDSTAT_TAXIDRIVER || pedStat2 == PEDSTAT_TAXIDRIVER ||
        pedStat1 == PEDSTAT_PSYCHO || pedStat2 == PEDSTAT_PSYCHO || pedStat1 == PEDSTAT_STEWARD ||
        pedStat2 == PEDSTAT_STEWARD || pedStat1 == PEDSTAT_SPORTSFAN || pedStat2 == PEDSTAT_SPORTSFAN ||
        pedStat1 == PEDSTAT_SHOPPER || pedStat2 == PEDSTAT_SHOPPER || pedStat1 == PEDSTAT_OLDSHOPPER ||
        pedStat2 == PEDSTAT_OLDSHOPPER || pedStat1 == PEDSTAT_BEACH_GUY || pedStat2 == PEDSTAT_BEACH_GUY ||
        pedStat1 == PEDSTAT_BEACH_GIRL || pedStat2 == PEDSTAT_BEACH_GIRL || pedStat1 == PEDSTAT_SKATER ||
        pedStat2 == PEDSTAT_SKATER || pedStat1 == PEDSTAT_STD_MISSION || pedStat2 == PEDSTAT_STD_MISSION ||
        pedStat1 == PEDSTAT_COWARD || pedStat2 == PEDSTAT_COWARD)
        return false;

    if ((pedStat1 >= PEDSTAT_GANG1 && pedStat1 <= PEDSTAT_GANG7) ||
        (pedStat2 >= PEDSTAT_GANG1 && pedStat2 <= PEDSTAT_GANG7))
        return false;

    if (pedStat1 == PEDSTAT_OLD_GUY || pedStat1 == PEDSTAT_OLD_GIRL)
    {
        if (pedStat2 == PEDSTAT_OLD_GUY || pedStat2 == PEDSTAT_OLD_GIRL)
            return true;
        return false;
    }

    return true;
}

bool CPopulation::PedMICanBeCreatedAtAttractor(Int32 MI)
{
    switch (((CPedModelInfo *)CModelInfo::GetModelInfo(MI))->GetDefaultPedType())
    {
    case PEDTYPE_DEALER:
    case PEDTYPE_MEDIC:
    case PEDTYPE_FIRE:
    case PEDTYPE_CRIMINAL:
    case PEDTYPE_BUM:
    case PEDTYPE_PROSTITUTE:
        return false;
    default:
        return true;
    }
}

bool CPopulation::PedMICanBeCreatedAtThisAttractor(Int32 MI, char *pBrain)
{
    if (pBrain == NULL)
        return true;

    ePedType PedType = ((CPedModelInfo *)CModelInfo::GetModelInfo(MI))->GetDefaultPedType();

    if (!strcasecmp(pBrain, "COPSIT") || !strcasecmp(pBrain, "COPLOOK") || !strcasecmp(pBrain, "BROWSE"))
    {
        return PedType == PEDTYPE_COP;
    }
    else if (PedType == PEDTYPE_COP)
    {
        return false;
    }
    else if (!strcasecmp(pBrain, "DANCER"))
    {
        switch (MI)
        {
        case 12:
        case 20:
        case 22:
        case 40:
        case 46:
        case 56:
        case 58:
        case 59:
        case 60:
        case 91:
        case 93:
        case 98:
        case 101:
            return true;
        }
        return false;
    }
    else if (!strcasecmp(pBrain, "BARGUY") || !strcasecmp(pBrain, "PEDROUL") || !strcasecmp(pBrain, "PEDCARD") ||
             !strcasecmp(pBrain, "PEDSLOT"))
    {
        switch (MI)
        {
        case 27:
        case 35:
        case 50:
        case 69:
        case 71:
        case 72:
        case 73:
        case 77:
        case 134:
        case 135:
        case 136:
        case 137:
        case 142:
        case 153:
        case 170:
        case 218:
        case 225:
        case 226:
        case 229:
        case 230:
        case 232:
        case 233:
        case 236:
        case 239:
            return false;
        }
        return true;
    }
    else if (!strcasecmp(pBrain, "STRIPW"))
    {
        switch (MI)
        {
        case 87:
        case 244:
        case 246:
        case 256:
        case 257:
            return true;
        }
        return false;
    }
    else if (!strcasecmp(pBrain, "STRIPM") && PedType == PEDTYPE_CIVFEMALE)
    {
        return false;
    }

    return true;
}

bool CPopulation::PedMICanBeCreatedInInterior(Int32 MI)
{
    switch (((CPedModelInfo *)CModelInfo::GetModelInfo(MI))->GetDefaultPedType())
    {
    case PEDTYPE_COP:
    case PEDTYPE_GANG1:
    case PEDTYPE_GANG2:
    case PEDTYPE_GANG3:
    case PEDTYPE_GANG4:
    case PEDTYPE_GANG5:
    case PEDTYPE_GANG6:
    case PEDTYPE_GANG7:
    case PEDTYPE_GANG8:
    case PEDTYPE_GANG9:
    case PEDTYPE_GANG10:
    case PEDTYPE_DEALER:
    case PEDTYPE_MEDIC:
    case PEDTYPE_FIRE:
    case PEDTYPE_CRIMINAL:
    case PEDTYPE_BUM:
    case PEDTYPE_PROSTITUTE:
        return false;
    default:
        return true;
    }
}

// The usage test comes before MI != AvoidThisOccupation on line 2471 (the inlined GetModelInfo is there); the
// compare of AvoidThisOccupation is that if's last leaf (column 8, the condition's start). The -1/7 select's row is
// a nested return's keyword (2522:3, the closing brace at 2533), not a one-line ?: return; an if would give it the
// same row, the switch is the PC 1.0 build's form (#2487).
int32 CPopulation::ChooseCivilianOccupation(bool bMustBeMale, bool bMustBeFemale, Int32 MustHaveAnimGroup,
                                            Int32 AvoidThisOccupation, Int32 compatibleWithThisPedStat,
                                            bool bOnlyOnFoots, bool bTestForUsedOccupations, bool bAtAttractor,
                                            char *pAttractorScriptName)
{
    Int32 MaxUsage;
    Int32 Usage, i;
    Int32 MI;

    MaxUsage = (CGame::currArea && NumberOfPedsInUseInterior > 20) ? 5 : 3;

    if (!bTestForUsedOccupations)
        MaxUsage = 7;

    for (Usage = 0; Usage < MaxUsage; Usage++)
    {
        for (i = 0; i < 8; i++)
        {
            MI = CStreaming::ms_pedsLoaded[i];

            if (MI >= 0 && CStreaming::HasModelLoaded(MI) && CModelInfo::GetModelInfo(MI)->GetNumRefs() == Usage &&
                MI != AvoidThisOccupation)
            {
                if ((CPopCycle::PedIsAcceptableInCurrentZone(MI) || CGame::currArea) &&
                    (bOnlyOnFoots == false || ((CPedModelInfo *)CModelInfo::GetModelInfo(MI))->CanPedDriveCars(12)))
                {
                    if (bMustBeMale == false || IsMale(MI))
                    {
                        if (bMustBeFemale == false || IsFemale(MI))
                        {
                            if (MustHaveAnimGroup < 0 ||
                                ((CPedModelInfo *)CModelInfo::GetModelInfo(MI))->GetMotionAnimGroup() ==
                                    MustHaveAnimGroup)
                            {
                                if (!bAtAttractor ||
                                    (PedMICanBeCreatedAtAttractor(MI) &&
                                     PedMICanBeCreatedAtThisAttractor(MI, pAttractorScriptName) == true))
                                {
                                    if (!CGame::currArea || PedMICanBeCreatedInInterior(MI))
                                    {
                                        if (compatibleWithThisPedStat >= 0)
                                        {
                                            if (!ArePedStatsCompatible(((CPedModelInfo *)CModelInfo::GetModelInfo(MI))
                                                                           ->GetDefaultPedStats(),
                                                                       compatibleWithThisPedStat))
                                                continue;
                                        }
                                        if (CWeather::Rain < 0.1f || !IsSunbather(MI))
                                            return MI;
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    switch (bTestForUsedOccupations)
    {
    case true:
        return -1;
    default:
        return 7;
    }
}

void CPopulation::ChooseCivilianCoupleOccupations(Int32 &iPedMaleOccupation, Int32 &iPedFemaleOccupation)
{
    bool bFirstIsMale = true;
    bool bSecondIsMale = false;

    if (CWeather::WeatherRegion == WEATHERREGION_SF && (CGeneral::GetRandomNumber() & 16))
    {
        bFirstIsMale = bSecondIsMale = (CGeneral::GetRandomNumber() & 32) != 0;
    }

    iPedMaleOccupation = ChooseCivilianOccupation(bFirstIsMale, bSecondIsMale, -1, -1, -1, false, true, false, NULL);

    if (iPedMaleOccupation >= 0)
    {
        iPedFemaleOccupation = ChooseCivilianOccupation(
            bSecondIsMale, bFirstIsMale, -1, iPedMaleOccupation,
            ((CPedModelInfo *)CModelInfo::GetModelInfo(iPedMaleOccupation))->GetDefaultPedStats(), false, true, false,
            NULL);
    }

    if (iPedFemaleOccupation < 0)
    {
        iPedFemaleOccupation = -1;
        iPedMaleOccupation = -1;
    }
    else
    {
        CPedModelInfo *pMaleModelInfo = (CPedModelInfo *)CModelInfo::GetModelInfo(iPedMaleOccupation);
        CPedModelInfo *pFemaleModelInfo = (CPedModelInfo *)CModelInfo::GetModelInfo(iPedFemaleOccupation);

        if (pMaleModelInfo->GetDefaultPedStats() == PEDSTAT_SKATER)
        {
            if (pFemaleModelInfo->GetDefaultPedStats() != PEDSTAT_SKATER)
            {
                iPedFemaleOccupation = -1;
                iPedMaleOccupation = -1;
            }
        }
        else if (pFemaleModelInfo->GetDefaultPedStats() == PEDSTAT_SKATER)
        {
            iPedFemaleOccupation = -1;
            iPedMaleOccupation = -1;
        }
    }
}

int32 CPopulation::ChooseCivilianOccupationForVehicle(bool bMustBeMale, CVehicle *pVeh)
{
    Int32 Usage, i;
    Int32 MI;

    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(pVeh->GetModelIndex());
    Int32 VehicleList = pModelInfo->GetVehicleList();

    if (VehicleList != -1)
    {
        for (Int32 Pass = 0; Pass < 2; Pass++)
        {
            for (Usage = 0; Usage < 5; Usage++)
            {
                for (i = 0; i < 8; i++)
                {
                    MI = CStreaming::ms_pedsLoaded[i];
                    if (MI >= 0 && CStreaming::HasModelLoaded(MI) &&
                        (Usage == 4 || CModelInfo::GetModelInfo(MI)->GetNumRefs() == Usage))
                    {
                        if (CCheat::IsPopulationCheatActive() ||
                            (CPopCycle::PedIsAcceptableInCurrentZone(MI) == true &&
                             ((CPedModelInfo *)CModelInfo::GetModelInfo(MI))->CanPedDriveCars(VehicleList)))
                        {
                            if (bMustBeMale == true && !IsMale(MI))
                                continue;

                            if (Pass == 1)
                                return MI;

                            bool bIdenticalPedInCar = false;
                            if (pVeh->pDriver && MI == pVeh->pDriver->GetModelIndex())
                                bIdenticalPedInCar = true;

                            for (Int32 P = 0; P < 3; P++)
                            {
                                if (pVeh->pPassengers[P] && MI == pVeh->pPassengers[P]->GetModelIndex())
                                    bIdenticalPedInCar = true;
                            }

                            if (!bIdenticalPedInCar)
                                return MI;
                        }
                    }
                }
            }
        }
    }

    return 7;
}

bool CPopulation::IsMale(const Int32 iOccupation)
{
    CPedModelInfo *pModelInfo = (CPedModelInfo *)CModelInfo::GetModelInfo(iOccupation);
    return pModelInfo->GetDefaultPedType() == PEDTYPE_CIVMALE;
}

bool CPopulation::IsFemale(const Int32 iOccupation)
{
    CPedModelInfo *pModelInfo = (CPedModelInfo *)CModelInfo::GetModelInfo(iOccupation);
    return pModelInfo->GetDefaultPedType() == PEDTYPE_CIVFEMALE;
}

bool CPopulation::IsSecurityGuard(const ePedType pedType)
{
    return false;
}

bool CPopulation::IsSkateable(const CVector &vPos)
{
    CColPoint colPoint;
    CEntity *pColEntity = NULL;

    CWorld::ProcessVerticalLine(vPos + CVector(0.0f, 0.0f, 2.0f), vPos.z - 2.0f, colPoint, pColEntity, true, false,
                                false, false, false, false, NULL);
    if (pColEntity)
    {
        return g_surfaceInfos.IsSkateable(colPoint.GetSurfaceTypeB());
    }

    return false;
}

void CPopulation::CreateWaitingCoppers(CVector SpawnCoors, float SpawnOrientation)
{
    Int32 NumberCopPeds = 0;
    Int32 NumberCopCars = 0;
    float Distance, Random, Angle, PedOrientation;
    CVector PedCoors;

    SpawnCoors.z += 1.0f;

    switch (FindPlayerPed(-1)->GetWantedLevel())
    {
    case WANTED_LEVEL1:
        NumberCopPeds = 1;
        NumberCopCars = 0;
        break;
    case WANTED_LEVEL2:
        NumberCopPeds = 2;
        NumberCopCars = 0;
        break;
    case WANTED_LEVEL3:
        NumberCopPeds = 4;
        NumberCopCars = 1;
        break;
    case WANTED_LEVEL4:
        NumberCopPeds = 5;
        NumberCopCars = 1;
        break;
    case WANTED_LEVEL5:
        NumberCopPeds = 6;
        NumberCopCars = 2;
        break;
    case WANTED_LEVEL6:
        NumberCopPeds = 7;
        NumberCopCars = 2;
        break;
    }

    if (NumberCopCars > 0)
    {
        Int32 ModelIndex = CStreaming::GetDefaultCopCarModel(true);

        if (ModelIndex > 0)
        {
            CNodeAddress Nodes[3];
            Nodes[0] =
                ThePaths.FindNthNodeClosestToCoors(SpawnCoors, 0, 30.0f, false, false, 3, false, true, &Nodes[1]);

            for (Int32 Attempts = 0; Attempts < 3; Attempts++)
            {
                if (NumberCopCars != 0 && !Nodes[Attempts].IsEmpty())
                {
                    CAutomobile *pNewCar = new CAutomobile(ModelIndex, 1, true);
                    pNewCar->SetStatus(STATUS_ABANDONED);
                    pNewCar->SetPosition(ThePaths.FindNodePointer(Nodes[Attempts])->GetCoors());

                    CVector Facing = SpawnCoors - pNewCar->GetPosition();
                    Facing.z = 0.0f;
                    Facing.Normalise();
                    pNewCar->GetMatrix().GetForward() = Facing;
                    pNewCar->GetMatrix().GetRight() = CVector(-Facing.y, Facing.x, 0.0f);
                    pNewCar->PlaceOnRoadProperly();
                    pNewCar->SetIsStatic(false);
                    pNewCar->UpdateRwMatrix();
                    CCarCtrl::JoinCarWithRoadSystem(pNewCar);
                    if (pNewCar->UsesSiren())
                    {
                        if (CGeneral::GetRandomNumber() & 1)
                            pNewCar->m_nVehicleFlags.bSirenOrAlarm = true;
                    }
                    CWorld::Add(pNewCar);
                    NumberCopCars--;
                }
            }
        }
    }

    for (Int32 Attempts = 0; Attempts < 20; Attempts++)
    {
        if (NumberCopPeds != 0)
        {
            Distance = CGeneral::GetRandomNumberInRange(8.0f, 10.0f);
            Angle = CGeneral::GetRandomNumberInRange(-Attempts * 0.2f, Attempts * 0.2f);
            Angle += SpawnOrientation;

            PedCoors = SpawnCoors;
            PedCoors.x += CMaths::Sin(Angle) * Distance;
            PedCoors.y += Distance * CMaths::Cos(Angle);

            if (CWorld::GetIsLineOfSightClear(SpawnCoors, PedCoors, true, true, false, true, false, false, false) ==
                true)
            {
                Int16 Num;
                CEntity *pDummy;
                CWorld::FindObjectsInRange(PedCoors, 1.0f, true, &Num, 1, &pDummy, false, true, true, false, false);
                if (Num == 0)
                {
                    bool bGround;
                    PedCoors.z =
                        CWorld::FindGroundZFor3DCoord(PedCoors.x, PedCoors.y, PedCoors.z, &bGround, NULL) + 1.0f;
                    if (bGround)
                    {
                        CCopPed *pPed = new CCopPed(COPTYPE_NORMAL);
                        pPed->SetPosition(PedCoors);

                        CVector Temp = SpawnCoors - PedCoors;
                        Temp.Normalise();
                        PedOrientation = CMaths::ATan2(-Temp.x, Temp.y);
                        pPed->m_fCurrentHeading = pPed->m_fDesiredHeading = PedOrientation;
                        pPed->SetHeading(PedOrientation);
                        CWorld::Add(pPed);

                        if (FindPlayerPed(-1)->GetWantedLevel() >= 2)
                        {
                            pPed->GiveWeapon(WEAPONTYPE_PISTOL, 30000, true);
                            pPed->SetCurrentWeapon(WEAPONTYPE_PISTOL);
                        }

                        CPed *pTargetPed = FindPlayerPed(-1);
                        CTaskComplexKillPedOnFoot *pTask =
                            new CTaskComplexKillPedOnFoot(pTargetPed, -1, CTaskComplexKillPedOnFoot::NO_DUCKING, 0, 0,
                                                          CTaskComplexKillPedOnFoot::COMPETENCE_GOOD);
                        pTask->SetAimImmediate(true);
                        pTask->SetWaitForPlayerToBeSafe(true);
                        CEventScriptCommand event(CTaskManager::TASK_PRIORITY_PRIMARY, pTask, false);
                        pPed->GetPedIntelligence()->AddEvent(event, false);
                        pPed->GetPedIntelligence()->Process();
                        NumberCopPeds--;
                    }
                }
            }
        }
    }
}

int32 CPopulation::ChooseGangOccupation(int32 gang)
{
    return CGangs::ChooseGangPedModel(gang);
}

CPed *CPopulation::AddPedInCar(CVehicle *pVehicle, bool bDriver, Int32 CarRating, int32 seat_num, bool bMustBeMale,
                               bool bCriminal)
{
    ePedType NewPedType;
    Int32 NewPedOccupation;
    bool assumePedIsAvailable = true;
    CVector vecDriverPosition;
    int32 defaultPed = 7;
    int door = -1;
    CVector posn = FindPlayerCoors(-1);

    vecDriverPosition = pVehicle->GetPosition();

    Int32 DriverMI = FindSpecificDriverModelForCar_ToUse(pVehicle->GetModelIndex());

    if (bDriver && DriverMI >= 0 && CStreaming::HasModelLoaded(DriverMI))
    {
        NewPedOccupation = DriverMI;
        NewPedType = ((CPedModelInfo *)CModelInfo::GetModelInfo(DriverMI))->GetDefaultPedType();
    }
    else
    {
        // the vehicle model IDs are literals: there's no enum for them in the DWARF. The plain cop cars come first:
        // their values are the ones set before the jump table; the other cop cases' order leaves no trace, and the
        // line table puts all of them before the ambulance (2948), the fire truck (2954) and 570
        switch (pVehicle->GetModelIndex())
        {
        case MODEL_PREDATOR:
        case MODEL_POLMAV:
        case MODEL_COPCARLA:
        case MODEL_COPCARSF:
        case MODEL_COPCARVG:
        case MODEL_COPCARRU:
            NewPedType = PEDTYPE_COP;
            NewPedOccupation = COPTYPE_NORMAL;
            break;
        case MODEL_ENFORCER:
            NewPedType = PEDTYPE_COP;
            NewPedOccupation = COPTYPE_SWAT;
            break;
        case MODEL_FBIRANCH:
            NewPedType = PEDTYPE_COP;
            NewPedOccupation = COPTYPE_FBI;
            break;
        case MODEL_RHINO:
        case MODEL_BARRACKS:
            NewPedType = PEDTYPE_COP;
            NewPedOccupation = COPTYPE_ARMY;
            break;
        case MODEL_COPBIKE:
            NewPedType = PEDTYPE_COP;
            NewPedOccupation = COPTYPE_MOTORCYCLE;
            break;
        case MODEL_AMBULAN:
            NewPedType = PEDTYPE_MEDIC;
            NewPedOccupation = CStreaming::GetDefaultMedicModel();
            break;
        case MODEL_FIRETRUK:
            NewPedType = PEDTYPE_FIRE;
            NewPedOccupation = CStreaming::GetDefaultFiremanModel();
            break;
        case MODEL_STREAKC:
            NewPedOccupation = ChooseCivilianOccupation(false, false, -1, -1, -1, false, true, false, NULL);
            if (NewPedOccupation == -1)
                NewPedOccupation = defaultPed;
            NewPedType = ((CPedModelInfo *)CModelInfo::GetModelInfo(NewPedOccupation))->GetDefaultPedType();
            break;
        default:
            assumePedIsAvailable = false;
            if (CarRating >= 14 && CarRating <= 23)
            {
                NewPedType = (ePedType)(CarRating - 7);
                NewPedOccupation = ChooseGangOccupation(CarRating - 14);
            }
            else
            {
                NewPedOccupation = ChooseCivilianOccupationForVehicle(bMustBeMale, pVehicle);
                if (NewPedOccupation < 0)
                    NewPedOccupation = defaultPed;
                NewPedType = ((CPedModelInfo *)CModelInfo::GetModelInfo(NewPedOccupation))->GetDefaultPedType();
            }
            break;
        }
    }

    if (NewPedOccupation < 0)
        NewPedOccupation = defaultPed;

    if (!assumePedIsAvailable && !CModelInfo::GetModelInfo(NewPedOccupation)->GetRwObject())
    {
        NewPedOccupation = defaultPed;
        NewPedType = ((CPedModelInfo *)CModelInfo::GetModelInfo(NewPedOccupation))->GetDefaultPedType();
    }

    CPed *pPed = AddPed(NewPedType, NewPedOccupation, vecDriverPosition, false);

    // The DWARF's door starts at -1; where the 0 the code passes for a driver is set is a guess
    if (seat_num < 0)
        door = 0;
    else
        door = CCarEnterExit::ComputeTargetDoorToEnterAsPassenger(*pVehicle, seat_num);

    CCarEnterExit::SetPedInCarDirect(pPed, pVehicle, door, bDriver);

    if (bCriminal == true)
    {
        UpdatePedCount(pPed, 1);
        pPed->SetPedType(PEDTYPE_CRIMINAL);
        UpdatePedCount(pPed, 0);
    }

    return pPed;
}

CPed *CPopulation::AddExistingPedInCar(CPed *pPed, CVehicle *pVehicle)
{
    // the original's `bx lr` is at a return statement (line 3102, column 2) and leaves r0 alone
    return pPed;
}

void CPopulation::UpdatePedCount(CPed *pPed, UInt8 AddOrSub)
{
    if (AddOrSub == 0)
    {
        if (pPed->m_nPedFlags.bHasBeenAddedToPopulation)
            return;
        pPed->m_nPedFlags.bHasBeenAddedToPopulation = true;
        switch (pPed->GetPedType())
        {
        case PEDTYPE_CIVMALE:
            ms_nNumCivMale++;
            return;
        case PEDTYPE_CIVFEMALE:
            ms_nNumCivFemale++;
            return;
        case PEDTYPE_COP:
            ms_nNumCop++;
            return;
        case PEDTYPE_MEDIC:
        case PEDTYPE_FIRE:
            ms_nNumEmergency++;
            return;
        case PEDTYPE_GANG1:
        case PEDTYPE_GANG2:
        case PEDTYPE_GANG3:
        case PEDTYPE_GANG4:
        case PEDTYPE_GANG5:
        case PEDTYPE_GANG6:
        case PEDTYPE_GANG7:
        case PEDTYPE_GANG8:
        case PEDTYPE_GANG9:
        case PEDTYPE_GANG10:
            ms_nNumGang[pPed->GetPedType() - PEDTYPE_GANG1]++;
            return;
        case PEDTYPE_DEALER:
            ms_nNumDealers++;
            return;
        case PEDTYPE_CRIMINAL:
            ms_nNumCivMale++;
            return;
        case PEDTYPE_PROSTITUTE:
            ms_nNumCivFemale++;
            return;
        }
    }
    else
    {
        if (!pPed->m_nPedFlags.bHasBeenAddedToPopulation)
            return;
        pPed->m_nPedFlags.bHasBeenAddedToPopulation = false;
        switch (pPed->GetPedType())
        {
        case PEDTYPE_CIVMALE:
            ms_nNumCivMale--;
            return;
        case PEDTYPE_CIVFEMALE:
            ms_nNumCivFemale--;
            return;
        case PEDTYPE_COP:
            ms_nNumCop--;
            return;
        case PEDTYPE_MEDIC:
        case PEDTYPE_FIRE:
            ms_nNumEmergency--;
            return;
        case PEDTYPE_GANG1:
        case PEDTYPE_GANG2:
        case PEDTYPE_GANG3:
        case PEDTYPE_GANG4:
        case PEDTYPE_GANG5:
        case PEDTYPE_GANG6:
        case PEDTYPE_GANG7:
        case PEDTYPE_GANG8:
        case PEDTYPE_GANG9:
        case PEDTYPE_GANG10:
            ms_nNumGang[pPed->GetPedType() - PEDTYPE_GANG1]--;
            return;
        case PEDTYPE_DEALER:
            ms_nNumDealers--;
            return;
        case PEDTYPE_CRIMINAL:
            ms_nNumCivMale--;
            return;
        case PEDTYPE_PROSTITUTE:
            ms_nNumCivFemale--;
            return;
        }
    }
}

void CPopulation::MoveCarsAndPedsOutOfAbandonedZones()
{
}

void CPopulation::DealWithZoneChange(eLevelName OldLevel, eLevelName NewLevel, bool bAtStart)
{
}

float CPopulation::PedCreationDistMultiplier()
{
    if (FindPlayerVehicle(-1, false))
    {
        float Speed, Result;

        Speed = CMaths::Sqrt(
            FindPlayerVehicle(-1, false)->m_vecMoveSpeed.x * FindPlayerVehicle(-1, false)->m_vecMoveSpeed.x +
            FindPlayerVehicle(-1, false)->m_vecMoveSpeed.y * FindPlayerVehicle(-1, false)->m_vecMoveSpeed.y);

        Result = Speed - 0.1f + 1.0f;
        Result = MAX(Result, 1.0f);
        Result = MIN(Result, 1.5f);
        return Result;
    }

    return 1.0f;
}

bool CPopulation::IsSunbather(const Int32 iModelID)
{
    CPedModelInfo *pModelInfo = (CPedModelInfo *)CModelInfo::GetModelInfo(iModelID);
    if (pModelInfo->GetDefaultPedStats() == PEDSTAT_BEACH_GUY || pModelInfo->GetDefaultPedStats() == PEDSTAT_BEACH_GIRL)
    {
        return true;
    }
    return false;
}

bool CPopulation::CanSolicitPlayerOnFoot(const Int32 iModelID)
{
    return false;
}

bool CPopulation::CanSolicitPlayerInCar(const Int32 iModelID)
{
    CPedModelInfo *pModelInfo = (CPedModelInfo *)CModelInfo::GetModelInfo(iModelID);
    return pModelInfo->GetDefaultPedType() == PEDTYPE_PROSTITUTE;
}

bool CPopulation::CanJeerAtStripper(const Int32 iModelID)
{
    CPedModelInfo *pModelInfo = (CPedModelInfo *)CModelInfo::GetModelInfo(iModelID);
    return pModelInfo->GetDefaultPedType() == PEDTYPE_CIVMALE;
}

void CPopulation::PlaceGangMembers(const ePedType eGangPedType, const int iNoOfGangMembers, const CVector &vCentrePos)
{
    CPedGroupPlacer groupPlacer;
    groupPlacer.PlaceGroup(eGangPedType, iNoOfGangMembers, vCentrePos, 5);
}

void CPopulation::PlaceMallPedsAsStationaryGroup(const CVector &vCentrePos, const Int32 iPedGroup)
{
    if (CGame::currArea != 4)
        return;

    const int iOccupation = ChooseCivilianOccupation(false, false, -1, -1, -1, false, true, false, NULL);
    const ePedType pedType = ((CPedModelInfo *)CModelInfo::GetModelInfo(iOccupation))->GetDefaultPedType();
    const int iGangSize = CPedGroupPlacer::ComputeRandomisedGangSize();
    CPedGroupPlacer groupPlacer;
    groupPlacer.PlaceGroup(pedType, iGangSize, vCentrePos, 2);
}

void CPopulation::PlaceCouple(const ePedType malePedType, const Int32 iMaleOccupation, const ePedType femalePedType,
                              const Int32 iFemaleOccupation, const CVector vManPos)
{
    if (malePedType == PEDTYPE_CIVMALE && femalePedType == PEDTYPE_CIVFEMALE)
    {
        if (CGameLogic::LaRiotsActiveHere())
            return;

        const float fRadius = 1.5f;
        if (TheCamera.IsSphereVisible(vManPos, fRadius) == true)
        {
            if ((vManPos - FindPlayerPed(-1)->GetPosition()).Magnitude2D() <
                PED_CREATION_MIN_RADIUS * PedCreationDistMultiplier())
                return;
        }

        if (CPedPlacement::IsPositionClearForPed(vManPos, CModelInfo::GetColModel(iMaleOccupation).GetBoundRadius(), -1,
                                                 NULL, true, true, true) != true)
            return;

        bool bFoundGround;
        const float fGroundZ =
            CWorld::FindGroundZFor3DCoord(vManPos.x, vManPos.y, vManPos.z + 1.0f, &bFoundGround, NULL) + 1.0f;
        if (!bFoundGround)
            return;

        const float z = MAX(vManPos.z, fGroundZ);

        if (!CModelInfo::GetModelInfo(iMaleOccupation)->GetRwObject())
            return;

        CPed *pManPed = AddPed(malePedType, iMaleOccupation, CVector(vManPos.x, vManPos.y, z), true);
        if (!pManPed)
            return;

        CVisibilityPlugins::SetClumpAlpha((RpClump *)pManPed->GetRwObject(), 0);

        if (!CModelInfo::GetModelInfo(iFemaleOccupation)->GetRwObject())
            return;

        CPed *pWomanPed = AddPed(femalePedType, iFemaleOccupation, CVector(vManPos.x, vManPos.y, z), true);
        if (!pWomanPed)
            return;

        {
            const CVector2D &vOffset2D = CTaskComplexFollowLeaderInFormation::ms_offsets.GetOffSet(1, 0);

            float fWomanWalkSpeed = pWomanPed->GetWalkAnimSpeed();
            float fManWalkSpeed = pManPed->GetWalkAnimSpeed();
            if (fWomanWalkSpeed < 0.75f || fManWalkSpeed < 0.75f ||
                CMaths::Abs(fWomanWalkSpeed - fManWalkSpeed) > 0.45f)
                return;

            if (fWomanWalkSpeed > fManWalkSpeed)
            {
                pManPed->GetPedIntelligence()->AddTaskPrimary(
                    new CTaskComplexBeInCouple(pWomanPed, false, true, true, 10.0f), false);
                pWomanPed->GetPedIntelligence()->AddTaskPrimary(
                    new CTaskComplexBeInCouple(pManPed, true, true, true, 10.0f), false);
            }
            else
            {
                pWomanPed->GetPedIntelligence()->AddTaskPrimary(
                    new CTaskComplexBeInCouple(pManPed, false, true, true, 10.0f), false);
                pManPed->GetPedIntelligence()->AddTaskPrimary(
                    new CTaskComplexBeInCouple(pWomanPed, true, true, true, 10.0f), false);
            }

            CVector vWomanPos = pManPed->GetPosition() + CVector(vOffset2D.x, vOffset2D.y, 0.0f);
            bool bFoundGround;
            const float fGroundZ =
                CWorld::FindGroundZFor3DCoord(vWomanPos.x, vWomanPos.y, vWomanPos.z + 1.0f, &bFoundGround, NULL) + 1.0f;
            if (bFoundGround)
            {
                const float z = MAX(vWomanPos.z, fGroundZ);
                pWomanPed->SetPosition(vWomanPos.x, vWomanPos.y, z);

                CEntity *pHitObjects[3] = {NULL, NULL, NULL};
                CPedPlacement::IsPositionClearForPed(vWomanPos,
                                                     CModelInfo::GetColModel(iFemaleOccupation).GetBoundRadius(), 3,
                                                     pHitObjects, true, true, true);
                for (int k = 0; k < 3; k++)
                {
                    CEntity *pHitEntity = pHitObjects[k];
                    if (pHitEntity && pHitEntity != pManPed && pHitEntity != pWomanPed)
                    {
                        RemovePed(pManPed);
                        RemovePed(pWomanPed);
                        return;
                    }
                }

                CVisibilityPlugins::SetClumpAlpha((RpClump *)pWomanPed->GetRwObject(), 0);
            }
            else
            {
                RemovePed(pManPed);
                RemovePed(pWomanPed);
            }
        }
    }
}

void CPopulation::LoadSpecificDriverModelsForCar(Int32 CarMI)
{
    switch (CarMI)
    {
    case MODEL_BMX:
        CStreaming::RequestModel(MODEL_WMYBMX, STRFLAG_DONTDELETE | STRFLAG_FORCE_LOAD);
        break;
    case MODEL_PIZZABOY:
        CStreaming::RequestModel(MODEL_WMYPIZZ, STRFLAG_DONTDELETE | STRFLAG_FORCE_LOAD);
        break;
    case MODEL_TAXI:
    case MODEL_CABBIE:
        CStreaming::RequestModel(CStreaming::GetDefaultCabDriverModel(), STRFLAG_DONTDELETE | STRFLAG_FORCE_LOAD);
        break;
    case MODEL_FREEWAY:
        CStreaming::RequestModel(MODEL_BIKERA, STRFLAG_DONTDELETE | STRFLAG_FORCE_LOAD);
        CStreaming::RequestModel(MODEL_BIKERB, STRFLAG_DONTDELETE | STRFLAG_FORCE_LOAD);
        break;
    case MODEL_STRETCH:
        CStreaming::RequestModel(MODEL_WMYCH, STRFLAG_DONTDELETE | STRFLAG_FORCE_LOAD);
        break;
    case MODEL_MRWHOOP:
        CStreaming::RequestModel(MODEL_WMOICE, STRFLAG_DONTDELETE | STRFLAG_FORCE_LOAD);
        break;
    case MODEL_SECURICA:
        CStreaming::RequestModel(MODEL_WMYSGRD, STRFLAG_DONTDELETE | STRFLAG_FORCE_LOAD);
        break;
    }
}

Int32 CPopulation::FindSpecificDriverModelForCar_ToUse(Int32 CarMI)
{
    switch (CarMI)
    {
    case MODEL_BMX:
        return MODEL_WMYBMX;
    case MODEL_PIZZABOY:
        return MODEL_WMYPIZZ;
    case MODEL_TAXI:
    case MODEL_CABBIE:
        return CStreaming::GetDefaultCabDriverModel();
    case MODEL_FREEWAY:
        switch (CGeneral::GetRandomNumberInRange(0, 3))
        {
        case MODEL_NULL:
            return MODEL_BIKERA;
        case MODEL_CSPLAY:
            return MODEL_BIKERB;
        }
        break;
    case MODEL_STRETCH:
        return MODEL_WMYCH;
    case MODEL_MRWHOOP:
        return MODEL_WMOICE;
    case MODEL_SECURICA:
        return MODEL_WMYSGRD;
    }
    return -1;
}

void CPopulation::RemoveSpecificDriverModelsForCar(Int32 CarMI)
{
    switch (CarMI)
    {
    case MODEL_BMX:
        CStreaming::SetModelIsDeletable(MODEL_WMYBMX);
        CStreaming::SetModelTxdIsDeletable(MODEL_WMYBMX);
        break;
    case MODEL_PIZZABOY:
        CStreaming::SetModelIsDeletable(MODEL_WMYPIZZ);
        CStreaming::SetModelTxdIsDeletable(MODEL_WMYPIZZ);
        break;
    case MODEL_TAXI:
    case MODEL_CABBIE:
    {
        int32 cabbie = CStreaming::GetDefaultCabDriverModel();
        CStreaming::SetModelIsDeletable(cabbie);
        CStreaming::SetModelTxdIsDeletable(cabbie);
        break;
    }
    case MODEL_FREEWAY:
        CStreaming::SetModelIsDeletable(MODEL_BIKERA);
        CStreaming::SetModelTxdIsDeletable(MODEL_BIKERA);
        CStreaming::SetModelIsDeletable(MODEL_BIKERB);
        CStreaming::SetModelTxdIsDeletable(MODEL_BIKERB);
        break;
    case MODEL_STRETCH:
        CStreaming::SetModelIsDeletable(MODEL_WMYCH);
        CStreaming::SetModelTxdIsDeletable(MODEL_WMYCH);
        break;
    case MODEL_MRWHOOP:
        CStreaming::SetModelIsDeletable(MODEL_WMOICE);
        CStreaming::SetModelTxdIsDeletable(MODEL_WMOICE);
        break;
    case MODEL_SECURICA:
        CStreaming::SetModelIsDeletable(MODEL_WMYSGRD);
        CStreaming::SetModelTxdIsDeletable(MODEL_WMYSGRD);
        break;
    }
}

void CPopulation::PopulateInterior(Int32 NumPeds, CVector Coors)
{
    float PedMult;

    if (Coors.z >= 900.0f)
    {
        RemoveAllRandomPeds();

        CColStore::LoadCollision(Coors, true);
        CStreaming::LoadAllRequestedModels(false);

        if (NumPeds > 0)
        {
            NumPeds -= GeneratePedsAtAttractors(Coors, 0.0f, 150.0f, 0.0f, 150.0f, 7, NumPeds * 0.95f);

            for (Int32 Tries = 0; Tries < 25 && NumPeds > 0; Tries++)
            {
                CVector PedCoors;
                CNodeAddress Node1, Node2;
                float Fraction;

                if (ThePaths.GeneratePedCreationCoors_Interior(Coors.x, Coors.y, &PedCoors, &Node1, &Node2,
                                                               &Fraction) == true)
                {
                    ePedType NewPedType;
                    Int32 NewPedOccupation;
                    if (CPopCycle::FindNewPedType(&NewPedType, &NewPedOccupation, true, true) == true)
                    {
                        PedCoors.z += 0.9f;
                        CPed *pNewPed = AddPed(NewPedType, NewPedOccupation, PedCoors, true);
                        NumPeds--;
                        pNewPed->GetPedIntelligence()->SetPedDecisionMakerType(
                            CDecisionMakerTypes::DECISION_MAKER_PED_INDOORS);

                        Int32 Loop = 0;
                        bool bFound = false;
                        while (Loop < CAnimManager::GetNumAnimAssocDefinitions() && !bFound)
                        {
                            if (!strcasecmp("jogger", CAnimManager::GetAnimGroupName((AssocGroupId)Loop)))
                                bFound = true;
                            else
                                Loop++;
                        }

                        if (pNewPed->m_motionAnimGroup == Loop)
                        {
                            Loop = 0;
                            bFound = false;
                            while (Loop < CAnimManager::GetNumAnimAssocDefinitions() && !bFound)
                            {
                                if (!strcasecmp("man", CAnimManager::GetAnimGroupName((AssocGroupId)Loop)))
                                    bFound = true;
                                else
                                    Loop++;
                            }

                            if (bFound)
                                pNewPed->m_motionAnimGroup = (AssocGroupId)Loop;
                        }
                    }
                }
            }
        }
    }
}

bool CPopulation::IsCorrectTimeOfDayForEffect(const C2dEffect *pEffect)
{
    // the attractor types are literals: the DWARF has no enum for them
    switch (pEffect->attr.q.m_type)
    {
    case 0:
    case 1:
    case 2:
    case 8:
    {
        const int iTime = CClock::GetGameClockHours();
        return iTime >= 9 && iTime < 20;
    }
    }
    return true;
}

Int32 CPopulation::GeneratePedsAtAttractors(CVector Coors, float minRad, float maxRad, float minRadClose,
                                            float maxRadClose, int32 decisionMaker, Int32 NumToCreate)
{
    Int32 PedsCreated = 0;
    Int32 Tries = 0;

    if (NumToCreate == 0)
        return 0;

    int16 numNearEntities = -1;
    CEntity *pNearEntities[512];

    CWorld::FindObjectsInRange(Coors, maxRad, false, &numNearEntities, 512, pNearEntities, true, false, false, true,
                               false);

    for (; Tries < 12 && NumToCreate > 0;)
    {
        Tries++;

        for (int32 i = 0; i < numNearEntities; i++)
        {
            if (NumToCreate == 0)
                return PedsCreated;

            uint32 modelIndex = pNearEntities[i]->GetModelIndex();
            CBaseModelInfo *pBaseModel = CModelInfo::GetModelInfo(modelIndex);

            if (!pNearEntities[i]->GetRwObject())
                continue;

            if (CGame::currArea != pNearEntities[i]->GetAreaCode())
                continue;

            C2dEffect *pEffect = pNearEntities[i]->GetRandom2dEffect(3, true);
            if (pEffect && IsCorrectTimeOfDayForEffect(pEffect))
            {
                if (!(pEffect->attr.q.m_flags & 1) ||
                    (pNearEntities[i]->GetIsTypeObject() &&
                     ((CObject *)pNearEntities[i])->m_nObjectFlags.bEnableDisabledAttractors))
                {
                    CVector effectPos = pEffect->m_posn;
                    effectPos = pNearEntities[i]->GetMatrix() * effectPos;
                    CVector vec = Coors - effectPos;
                    float dist = vec.Magnitude();

                    float minDist, maxDist;
                    if (TheCamera.IsSphereVisible(effectPos, 2.0f))
                    {
                        minDist = minRad;
                        maxDist = maxRad;
                    }
                    else
                    {
                        minDist = minRadClose;
                        maxDist = maxRadClose;
                    }

                    if (dist > minDist && dist < maxDist)
                    {
                        Int32 MI;
                        if (!bInPoliceStation || CGeneral::GetRandomNumberInRange(0, 100) > 70 ||
                            !PedMICanBeCreatedAtThisAttractor(CStreaming::GetDefaultCopModel(),
                                                              pEffect->attr.q.m_scriptName))
                        {
                            MI = ChooseCivilianOccupation(false, false, -1, -1, -1, true, true, true,
                                                          pEffect->attr.q.m_scriptName);
                        }
                        else
                        {
                            MI = CStreaming::GetDefaultCopModel();
                            decisionMaker = 1;
                        }

                        if (MI >= 1 && MI != MODEL_MALE01)
                        {
                            if (AddPedAtAttractor(MI, pEffect, effectPos, pNearEntities[i], decisionMaker))
                            {
                                PedsCreated++;
                                if (decisionMaker == -1)
                                    return PedsCreated;
                                NumToCreate--;
                                Tries = 0;
                            }
                        }
                    }
                }
            }
        }
    }

    return PedsCreated;
}

bool8 CPopulation::AddPedAtAttractor(int32 pedModelIndex, C2dEffect *pEffect, CVector effectPos, CEntity *pEntity,
                                     int32 decisionMaker)
{
    CPed *pClosestPed = NULL;
    float fClosest2 = FLT_MAX;
    CPedPool &pool = CPools::GetPedPool();
    CPed *pPed;
    int32 i = pool.GetSize();
    while (i--)
    {
        pPed = pool.GetSlot(i);
        if (pPed)
        {
            CVector vDiff;
            vDiff.FromSubtract(effectPos, pPed->GetPosition());
            vDiff.z = 0.0f;
            const float f2 = vDiff.MagnitudeSqr();
            if (f2 < fClosest2)
                fClosest2 = f2;
        }
    }

    if (fClosest2 > 0.35f * 0.35f)
    {
        if (GetPedAttractorManager()->HasQueueTailArrivedAtSlot(pEffect, pEntity) == true)
        {
            ePedType pedType = ((CPedModelInfo *)CModelInfo::GetModelInfo(pedModelIndex))->GetDefaultPedType();
            CPed *pPed = AddPed(pedType, pedModelIndex, effectPos, false);
            if (pPed)
            {
                pPed->SetCharCreatedBy(RANDOM_CHAR);
                if (decisionMaker == -1)
                    decisionMaker = 2;
                pPed->GetPedIntelligence()->SetPedDecisionMakerType(decisionMaker);
                pPed->GetPedIntelligence()->AddTaskDefault(CTaskComplexWander::GetWanderTaskByPedType(*pPed), false);
                CPedAttractorPedPlacer::PlacePedAtEffect(*pEffect, pEntity, pPed, 0.02f);
                pPed->m_nPedFlags.bUseAttractorInstantly = true;

                CEventAttractor event(pEffect, pEntity, true);
                event.SetResponseTaskType(CTaskTypes::TASK_COMPLEX_USE_EFFECT);
                pPed->GetPedIntelligence()->AddEvent(event, false);
                pPed->GetPedIntelligence()->ProcessEventHandler();
                pPed->GetPedIntelligence()->Process();
                return true;
            }
        }
    }

    return false;
}

float CPopulation::FindDistanceToNearestPedOfType(ePedType PedType, CVector TestCoors)
{
    CPedPool &pool = CPools::GetPedPool();

    int32 i = pool.GetSize();
    CPed *pPed;
    float NearestDist, Dist;
    CPed *pNearestPed;

    NearestDist = 10000000.0f;
    pNearestPed = NULL;
    while (i--)
    {
        pPed = pool.GetSlot(i);
        if (pPed && pPed->GetPedType() == PedType)
        {
            Dist = (TestCoors - pPed->GetPosition()).Magnitude();
            if (Dist < NearestDist)
            {
                NearestDist = Dist;
                pNearestPed = pPed;
            }
        }
    }

    return NearestDist;
}

Int32 CPopulation::PickGangCar(Int32 Gang)
{
    return m_LoadedGangCars[Gang].PickRandomCar(false, false);
}

Int32 CPopulation::PickRiotRoadBlockCar()
{
    Int32 StartGang = CGeneral::GetRandomNumberInRange(0, 10);

    for (Int32 C = 0; C < 10; C++)
    {
        Int32 GangToTry = (StartGang + C) % 10;

        Int32 MI = m_LoadedGangCars[GangToTry].PickRandomCar(false, false);
        if (MI >= 0)
            return MI;
    }

    // the vehicle lists are literals: the DWARF has no enum for them. Each test is one compare chain, not a switch: the
    // original has its rows at the line's first `&&` (#2566)
    for (Int32 C = 0; C < 23; C++)
    {
        Int32 MI = m_AppropriateLoadedCars.GetMember(C);
        if (((CVehicleModelInfo *)CModelInfo::GetModelInfo(MI))->GetVehicleList() != 5 &&
            ((CVehicleModelInfo *)CModelInfo::GetModelInfo(MI))->GetVehicleList() != 7 &&
            ((CVehicleModelInfo *)CModelInfo::GetModelInfo(MI))->GetVehicleList() != 8)
            return MI;
    }

    for (Int32 C = 0; C < 23; C++)
    {
        Int32 MI = m_InAppropriateLoadedCars.GetMember(C);
        if (((CVehicleModelInfo *)CModelInfo::GetModelInfo(MI))->GetVehicleList() != 5 &&
            ((CVehicleModelInfo *)CModelInfo::GetModelInfo(MI))->GetVehicleList() != 7 &&
            ((CVehicleModelInfo *)CModelInfo::GetModelInfo(MI))->GetVehicleList() != 8)
            return MI;
    }

    return CStreaming::GetDefaultCopCarModel(true);
}

float CPopulation::FindCarMultiplierMotorway()
{
    if (m_bMoreCarsAndFewerPeds)
        return 1.7f;
    return 1.0f;
}

float CPopulation::FindPedMultiplierMotorway()
{
    return 1.0f;
}

void CLoadedCarGroup::Clear()
{
    for (Int32 C = 0; C < 23; C++)
        aMembers[C] = -1;
}

void CLoadedCarGroup::AddMember(Int32 NewMember)
{
    for (Int32 C = 0; C < 23; C++)
    {
        if (aMembers[C] < 0)
        {
            aMembers[C] = NewMember;
            return;
        }
    }
}

void CLoadedCarGroup::RemoveMember(Int32 OldMember)
{
    for (Int32 C = 0; C < 23; C++)
    {
        if (aMembers[C] == OldMember)
        {
            for (Int32 K = C; K < 22; K++)
            {
                aMembers[K] = aMembers[K + 1];
            }
            aMembers[22] = -1;
            return;
        }
    }
}

Int32 CLoadedCarGroup::GetMember(Int32 Member)
{
    return aMembers[Member];
}

Int32 CLoadedCarGroup::CountMembers()
{
    Int32 Result = 0;

    for (Int32 C = 0; C < 23; C++)
    {
        if (aMembers[C] >= 0)
            Result++;
        else
            break;
    }

    return Result;
}

Int32 CLoadedCarGroup::PickRandomCar(bool bNotTooMany, const bool bOnlyPickNormalCars)
{
    Int32 Num = CountMembers();
    if (Num == 0)
        return -1;

    Int32 TotalFreq = 0;
    Int32 C;
    Int16 aNormalMembers[23];
    Int32 NumberOfNormalCars;
    int32 VehicleClass;

    if (bOnlyPickNormalCars == true)
    {
        for (C = 0; C < 23; C++)
        {
            aNormalMembers[C] = -1;
        }
        NumberOfNormalCars = 0;
        for (C = 0; C < Num; C++)
        {
            VehicleClass = ((CVehicleModelInfo *)CModelInfo::GetModelInfo(aMembers[C]))->GetVehicleList();
            switch (VehicleClass)
            {
            case 0:
            case 1:
            case 2:
            case 8:
                aNormalMembers[NumberOfNormalCars] = aMembers[C];
                TotalFreq += ((CVehicleModelInfo *)CModelInfo::GetModelInfo(aMembers[C]))->GetVehicleFreq();
                NumberOfNormalCars++;
                break;
            }
        }
    }
    else
    {
        for (C = 0; C < Num; C++)
        {
            TotalFreq += ((CVehicleModelInfo *)CModelInfo::GetModelInfo(aMembers[C]))->GetVehicleFreq();
        }
    }

    if (TotalFreq == 0)
        return -1;

    for (C = 0; C < 10; C++)
    {
        Int32 Member = 0, MI;
        Int32 FreqRandom = CGeneral::GetRandomNumberInRange(0, TotalFreq);

        if (bOnlyPickNormalCars)
            MI = aNormalMembers[Member];
        else
            MI = aMembers[Member];

        while (FreqRandom > ((CVehicleModelInfo *)CModelInfo::GetModelInfo(MI))->GetVehicleFreq())
        {
            FreqRandom -= ((CVehicleModelInfo *)CModelInfo::GetModelInfo(MI))->GetVehicleFreq();
            Member++;
            if (bOnlyPickNormalCars)
                MI = aNormalMembers[Member];
            else
                MI = aMembers[Member];
        }

        if (!CTheScripts::HasCarModelBeenSuppressed(MI) && !CTheScripts::HasVehicleModelBeenBlockedByScript(MI))
        {
            if (!CStreaming::WeAreTryingToPhaseVehicleOut(MI))
            {
                if (!bNotTooMany || CModelInfo::GetModelInfo(MI)->GetNumRefs() < 3)
                    return MI;
            }
        }
    }

    return -1;
}

void CLoadedCarGroup::SortBasedOnUsage()
{
    Int32 Num = CountMembers();

    bool bChangeMade = true;
    while (bChangeMade)
    {
        bChangeMade = false;
        for (Int32 C = 0; C < Num - 1; C++)
        {
            if (((CVehicleModelInfo *)CModelInfo::GetModelInfo(aMembers[C]))->GetNumTimesUsed() <
                ((CVehicleModelInfo *)CModelInfo::GetModelInfo(aMembers[C + 1]))->GetNumTimesUsed())
            {
                Int32 Temp = aMembers[C];
                aMembers[C] = aMembers[C + 1];
                aMembers[C + 1] = Temp;
                bChangeMade = true;
            }
        }
    }
}

Int32 CLoadedCarGroup::PickLeastUsedModel(Int32 MaxUsage)
{
    Int32 Num = CountMembers();

    Int32 MI = -1;
    Int32 BestRefs = 999;
    Int32 BestUsage = 999;

    for (Int32 C = 0; C < Num; C++)
    {
        if (CModelInfo::GetModelInfo(aMembers[C])->GetNumRefs() < BestRefs ||
            (CModelInfo::GetModelInfo(aMembers[C])->GetNumRefs() == BestRefs &&
             ((CVehicleModelInfo *)CModelInfo::GetModelInfo(aMembers[C]))->GetNumTimesUsed() < BestUsage))
        {
            MI = aMembers[C];
            BestRefs = CModelInfo::GetModelInfo(aMembers[C])->GetNumRefs();
            BestUsage = ((CVehicleModelInfo *)CModelInfo::GetModelInfo(aMembers[C]))->GetNumTimesUsed();
        }
    }

    if (BestUsage > MaxUsage)
        MI = -1;

    return MI;
}
