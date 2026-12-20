#include "cargen.h"
#include "Automobile.h"
#include "Bike.h"
#include "Bmx.h"
#include "Boat.h"
#include "Heli.h"
#include "MonsterTruck.h"
#include "Planes.h"
#include "QuadBike.h"
#include "Trailer.h"
#include "train.h"
#include "../Animation/CutsceneMgr.h"
#include "../Collision/ColModel.h"
#include "../Collision/ColPoint.h"
#include "../Control/carctrl.h"
#include "../Control/pathfind.h"
#include "../Control/script.h"
#include "../Core/Camera.h"
#include "../Core/Clock.h"
#include "../Core/Game.h"
#include "../Core/General.h"
#include "../Core/Pools.h"
#include "../Core/Timer.h"
#include "../Core/World.h"
#include "../Core/player.h"
#include "../Core/zones.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Peds/Ped.h"
#include "../Peds/population.h"
#include "../Renderer/occlusion.h"
#include "../RwStuff/VisibilityPlugins.h"
#include "../Renderer/Streaming.h"
#include "../Core/ModelIndices.h"
#include "../Core/ModelIds.h"

CCarGenerator CTheCarGenerators::CarGeneratorArray[500];
Int32 CTheCarGenerators::NumOfCarGenerators;
UInt8 CTheCarGenerators::ProcessCounter;
UInt8 CTheCarGenerators::GenerateEvenIfPlayerIsCloseCounter;
CSpecialPlateHandler CTheCarGenerators::m_SpecialPlateHandler;

void CSpecialPlateHandler::Init()
{
    m_nSpecialPlates = 0;

    for (int32 i = 0; i < MAX_SPECIAL_PLATES; i++)
    {
        m_aSpecialPlates[i].nCarIndex = -1;
        m_aSpecialPlates[i].szNumPlate[0] = '\0';
    }
}

int32 CSpecialPlateHandler::Find(int32 nIndex, char *str)
{
    str[0] = '\0';
    if (IsEmpty())
        return -1;

    for (int32 i = 0; i < MAX_SPECIAL_PLATES; i++)
    {
        if (m_aSpecialPlates[i].nCarIndex == nIndex)
        {
            strcpy(str, m_aSpecialPlates[i].szNumPlate);
            return i;
        }
    }

    return -1;
}

void CSpecialPlateHandler::Add(int32 nCarIndex, char *szNumPlate)
{
    if (m_nSpecialPlates == MAX_SPECIAL_PLATES)
        return;

    m_aSpecialPlates[m_nSpecialPlates].nCarIndex = nCarIndex;
    strcpy(m_aSpecialPlates[m_nSpecialPlates].szNumPlate, szNumPlate);
    m_nSpecialPlates++;
}

void CSpecialPlateHandler::Remove(int32 nIndex)
{
    if (nIndex < 0)
        return;

    if (m_nSpecialPlates == 0)
        return;

    m_aSpecialPlates[nIndex].nCarIndex = -1;
    m_aSpecialPlates[nIndex].szNumPlate[0] = '\0';
    if (nIndex < m_nSpecialPlates - 1)
    {
        m_aSpecialPlates[nIndex] = m_aSpecialPlates[m_nSpecialPlates - 1];
    }
    m_nSpecialPlates--;
}

void CCarGenerator::SwitchOff()
{
    GenerateCount = 0;
}

void CCarGenerator::SwitchOn()
{
    GenerateCount = 0xffff;
    NextGen = CalcNextGen();
}

UInt32 CCarGenerator::CalcNextGen()
{
    return CTimer::GetTimeInMilliseconds() + 4;
}

void CCarGenerator::DoInternalProcessing()
{
    float NewZ, ZOffset;
    CVehicle *pNewVehicle;
    bool ZFound, bAtNight;
    CVector TestCoors;
    CColPoint TestColPoint;
    CEntity *TestEntity;
    CZoneInfo *pCurrZoneInfo;
    int32 CarModelToUse;
    CBaseModelInfo *pBaseModelInfo;
    float fCarLength = 0.0f;

    bAtNight = CClock::GetGameClockHours() < 7 || CClock::GetGameClockHours() >= 22;

    if (!bIgnorePopulationLimit)
    {
        if (bAtNight)
        {
            if (CCarCtrl::NumParkedCars >= 10)
                return;
        }
        else
        {
            if (CCarCtrl::NumParkedCars >= 5)
                return;
        }
    }

    if (VisibleModel < 0)
    {
        if (VisibleModel != -1 && CStreaming::HasModelLoaded(-VisibleModel))
        {
            CarModelToUse = -VisibleModel;
        }
        else
        {
            CVector playerPosn = FindPlayerCoors(-1);

            pCurrZoneInfo = CTheZones::GetZoneInfo(&playerPosn, NULL);

            CarModelToUse = CPopulation::m_AppropriateLoadedCars.PickRandomCar(true, true);

            if (CarModelToUse < 0)
                return;

            pBaseModelInfo = CModelInfo::GetModelInfo(CarModelToUse);

            if (((CVehicleModelInfo *)pBaseModelInfo)->GetVehicleList() == 5)
                return;

            if (pBaseModelInfo->HasColModel())
            {
                CColModel &colModel = pBaseModelInfo->GetColModel();
                fCarLength = colModel.GetBoundBoxMax().y - colModel.GetBoundBoxMin().y;

                if (fCarLength > 8.0f)
                    return;
            }

            VisibleModel = -CarModelToUse;
            car_remap1 = 0xff;
            car_remap2 = 0xff;
        }

        if (CheckForBlockage(CarModelToUse))
        {
            NextGen += 4;
            return;
        }
    }
    else
    {
        if (CheckForBlockage(VisibleModel))
        {
            NextGen += 4;
            return;
        }

        CStreaming::RequestModel(VisibleModel, STRFLAG_FORCE_LOAD);
        CarModelToUse = VisibleModel;

        if (CarModelToUse == MODEL_HOTDOG)
        {
            CStreaming::RequestModel(MODEL_BMOCHIL, STRFLAG_FORCE_LOAD);
        }
    }

    if (!CStreaming::HasModelLoaded(CarModelToUse))
        return;

    if (CarModelToUse == MODEL_HOTDOG && VisibleModel == MODEL_HOTDOG && !CStreaming::HasModelLoaded(MODEL_BMOCHIL))
        return;

    if (CModelInfo::IsBoatModel(CarModelToUse) || CarModelToUse == MODEL_LEVIATHN || CarModelToUse == MODEL_SKIMMER ||
        CarModelToUse == MODEL_SEASPAR)
    {
        switch (((CVehicleModelInfo *)CModelInfo::GetModelInfo(CarModelToUse))->GetVehicleClass())
        {
        case VEHICLE_TYPE_HELI:
            pNewVehicle = new CHeli(CarModelToUse, PARKED_VEHICLE);
            break;
        case VEHICLE_TYPE_PLANE:
            pNewVehicle = new CPlane(CarModelToUse, PARKED_VEHICLE);
            break;
        case VEHICLE_TYPE_BOAT:
            pNewVehicle = new CBoat(CarModelToUse, PARKED_VEHICLE);
            break;
        default:
            pNewVehicle = NULL;
            break;
        }

        NewZ = GetZ();
        if (NewZ <= -100.0f)
            NewZ = CWorld::FindGroundZForCoord(GetX(), GetY());
        pNewVehicle->ExtendedRemovalRange = 255;
    }
    else
    {
        TestCoors.z = GetZ();
        TestCoors.x = GetX();
        TestCoors.y = GetY();
        if (TestCoors.z <= -100.0f)
            TestCoors.z = 1000.0f;
        else
            TestCoors.z += 2.0f;
        ZFound = CWorld::ProcessVerticalLine(TestCoors, -1000.0f, TestColPoint, TestEntity, true, false, false, false,
                                             false, false, NULL);
        if (!ZFound)
            return;

        NewZ = TestColPoint.GetPosition().z;

        {
            uint32 nIndex = ((u_native)this - (u_native)CTheCarGenerators::CarGeneratorArray) / sizeof(CCarGenerator);
            char str[9];
            CTheCarGenerators::m_SpecialPlateHandler.Find(nIndex, str);
            if (str[0])
            {
                CBaseModelInfo *pModelInfo = CModelInfo::GetModelInfo(CarModelToUse);
                CVehicleModelInfo *pVehicleModelInfo = (CVehicleModelInfo *)pModelInfo;
                if (pVehicleModelInfo->CustomCarPlatingAvailable())
                {
                    pVehicleModelInfo->SetCustomCarPlateText(str);
                }
            }
        }

        switch (((CVehicleModelInfo *)CModelInfo::GetModelInfo(CarModelToUse))->GetVehicleClass())
        {
        case VEHICLE_TYPE_MONSTERTRUCK:
            pNewVehicle = new CMonsterTruck(CarModelToUse, PARKED_VEHICLE);
            break;
        case VEHICLE_TYPE_QUADBIKE:
            pNewVehicle = new CQuadBike(CarModelToUse, PARKED_VEHICLE);
            break;
        case VEHICLE_TYPE_HELI:
            pNewVehicle = new CHeli(CarModelToUse, PARKED_VEHICLE);
            break;
        case VEHICLE_TYPE_PLANE:
            pNewVehicle = new CPlane(CarModelToUse, PARKED_VEHICLE);
            break;
        case VEHICLE_TYPE_BIKE:
            pNewVehicle = new CBike(CarModelToUse, PARKED_VEHICLE);
            ((CBike *)pNewVehicle)->m_nBikeFlags.bOnSideStand = true;
            break;
        case VEHICLE_TYPE_BMX:
            pNewVehicle = new CBmx(CarModelToUse, PARKED_VEHICLE);
            ((CBike *)pNewVehicle)->m_nBikeFlags.bOnSideStand = true;
            break;
        case VEHICLE_TYPE_TRAILER:
            pNewVehicle = new CTrailer(CarModelToUse, PARKED_VEHICLE);
            break;
        case VEHICLE_TYPE_TRAIN:
            pNewVehicle = new CTrain(CarModelToUse, PARKED_VEHICLE);
            break;
        default:
            pNewVehicle = new CAutomobile(CarModelToUse, PARKED_VEHICLE, true);
            break;
        }

        ZOffset = pNewVehicle->GetDistanceFromCentreOfMassToBaseOfModel();

        pNewVehicle->OverrideLights = NO_CAR_LIGHT_OVERRIDE;
        pNewVehicle->m_nVehicleFlags.bLightsOn = false;
        pNewVehicle->SetCollisionLighting(TestColPoint.GetLightingB());
    }

    pNewVehicle->SetIsStatic(false);
    pNewVehicle->m_nVehicleFlags.bEngineOn = false;

    ZOffset = pNewVehicle->GetDistanceFromCentreOfMassToBaseOfModel();

    pNewVehicle->SetPosition(GetX(), GetY(), NewZ + ZOffset);
    pNewVehicle->SetOrientation(0.0f, 0.0f, GetRot());
    pNewVehicle->SetStatus(STATUS_ABANDONED);
    pNewVehicle->m_eDoorLockState = CARLOCK_UNLOCKED;
    pNewVehicle->m_nVehicleFlags.bHasBeenOwnedByPlayer = bPlayerHasAlreadyOwnedCar;

    // The DWARF gives iSetDriver -1 and 4: the occupants' setting passed below, not a flag
    int32 iSetDriver = -1;

    if (!bAtNight && (pNewVehicle->GetModelIndex() == MODEL_TRACTOR || pNewVehicle->GetModelIndex() == MODEL_COMBINE))
    {
        CNodeAddress NearestNode =
            ThePaths.FindNodeClosestToCoors(pNewVehicle->GetPosition(), 0, 20.0f, false, false, false, false, true);
        if (!NearestNode.IsEmpty())
        {
            CPathNode *pNode = ThePaths.FindNodePointer(NearestNode);
            if (pNode->NumberAdjNodes)
            {
                CNodeAddress OtherNode = ThePaths.pAdjacentNodes[NearestNode.GetRegion()][pNode->IndexAdjacentNodes];
                if (ThePaths.IsRegionLoaded(OtherNode))
                {
                    pNewVehicle->SetVehicleCreatedBy(RANDOM_VEHICLE, false);

                    pNewVehicle->AutoPilot.CruiseSpeed = 7;
                    pNewVehicle->AutoPilot.Mission = CAutoPilot::MISSION_CRUISE;
                    pNewVehicle->SetStatus(STATUS_PHYSICS);
                    pNewVehicle->AutoPilot.OldNode = NearestNode;
                    pNewVehicle->AutoPilot.NewNode = OtherNode;
                    pNewVehicle->m_nVehicleFlags.bNeverUseSmallerRemovalRange = true;
                    pNewVehicle->ExtendedRemovalRange = 255;
                    bWaitUntilFarFromPlayer = true;
                    iSetDriver = 4;
                }
            }
        }
    }

    CWorld::Add(pNewVehicle);

    if (iSetDriver != -1)
    {
        CCarCtrl::SetUpDriverAndPassengersForVehicle(pNewVehicle, iSetDriver, 0, false, false, 99);
    }

    if (CarModelToUse == MODEL_HOTDOG && VisibleModel == MODEL_HOTDOG && CStreaming::HasModelLoaded(MODEL_BMOCHIL))
    {
        CPed *pPed = CPopulation::AddPed(
            PEDTYPE_CIVMALE, 168, pNewVehicle->GetPosition() - 3.0f * pNewVehicle->GetMatrix().GetRight(), false);
        if (pPed)
        {
            static CVector vecHotDogPedOffset(0.0f, 0.0f, 0.6f);
            pPed->AttachPedToEntity(pNewVehicle, vecHotDogPedOffset, 3, 0.0f, WEAPONTYPE_UNARMED);
            CTheScripts::ScriptsForBrains.CheckIfNewEntityNeedsScript(pPed, CScriptsForBrains::PED_STREAMED, NULL);
        }
    }

    if (CGeneral::GetRandomNumberInRange(0, 100) < ChanceOfCarAlarm)
    {
        pNewVehicle->CarAlarmState = CAR_ALARM_PENDING;
    }

    if (CGeneral::GetRandomNumberInRange(0, 100) < ChanceOfCarLocked)
    {
        pNewVehicle->m_eDoorLockState = CARLOCK_LOCKED;
    }

    if (car_remap1 != 0xff && car_remap2 != 0xff)
    {
        pNewVehicle->m_colour1 = car_remap1;
        pNewVehicle->m_colour2 = car_remap2;
    }
    else if (VisibleModel < -1)
    {
        car_remap1 = pNewVehicle->m_colour1;
        car_remap2 = pNewVehicle->m_colour2;
    }

    CVisibilityPlugins::SetClumpAlpha((RpClump *)pNewVehicle->GetRwObject(), 0);

    LatestCarID = CPools::GetVehiclePool().GetIndex(pNewVehicle);

    if (GenerateCount != 0xffff)
        GenerateCount--;

    NextGen = CalcNextGen();
}

void CCarGenerator::Process()
{
    CVehicle *pVehicle;

    if (LatestCarID == -1)
    {
        if (CTheCarGenerators::GenerateEvenIfPlayerIsCloseCounter || CTimer::GetTimeInMilliseconds() >= NextGen)
        {
            if (GenerateCount)
            {
                if (CheckIfWithinRangeOfAnyPlayers())
                    DoInternalProcessing();
            }
        }
    }

    if (LatestCarID == -1)
        return;

    pVehicle = CPools::GetVehiclePool().GetAt(LatestCarID);
    if (pVehicle)
    {
        if (pVehicle->GetStatus() == STATUS_PLAYER)
        {
            NextGen += 60000;
            LatestCarID = -1;
            bWaitUntilFarFromPlayer = true;
            pVehicle->ExtendedRemovalRange = 0;
            if (VisibleModel < 0)
                VisibleModel = -1;
        }
    }
    else
    {
        LatestCarID = -1;
    }
}

void CCarGenerator::Setup(const float ix, const float iy, const float iz, const float new_rot, const int visible_model,
                          const Int16 remap1_for_car, const Int16 remap2_for_car, const Bool8 high_priority,
                          const UInt8 alarm_likelihood, const UInt8 locked_likelihood, const UInt16 imin_delay,
                          const UInt16 imax_delay, const uint8 level, const Bool8 ignore_population_limit)
{
    SetX(ix);
    SetY(iy);
    SetZ(iz);

    float myRot = new_rot;
    while (myRot < 0.0f)
        myRot += 360.0f;
    while (myRot >= 360.0f)
        myRot -= 360.0f;
    SetRot(myRot * (PI / 180.0f));

    VisibleModel = visible_model;
    car_remap1 = remap1_for_car;
    car_remap2 = remap2_for_car;

    bHighPriority = high_priority;
    bWaitUntilFarFromPlayer = false;
    bIgnorePopulationLimit = ignore_population_limit;
    ChanceOfCarAlarm = alarm_likelihood;
    ChanceOfCarLocked = locked_likelihood;
    MinDelay = imin_delay;
    MaxDelay = imax_delay;

    LatestCarID = -1;

    NextGen = CTimer::GetTimeInMilliseconds() + 1;

    GenerateCount = 0;
    bPlayerHasAlreadyOwnedCar = false;

    m_level = level;
    m_used = true;
}

Bool8 CCarGenerator::CheckForBlockage(int32 CarModel)
{
    float BoundingRadius;
    CEntity *collidingObjs[8];
    CBaseModelInfo *pBaseModelInfo = CModelInfo::GetModelInfo(CarModel);

    if (pBaseModelInfo->HasColModel())
    {
        CColModel &colModel = pBaseModelInfo->GetColModel();
        BoundingRadius = colModel.GetBoundRadius();
    }
    else
    {
        BoundingRadius = 2.0f;
    }

    Int16 Num;

    CWorld::FindObjectsKindaColliding(CVector(GetX(), GetY(), GetZ()), BoundingRadius, true, &Num, 8, collidingObjs,
                                      false, true, true, false, false);

    for (int32 i = 0; i < Num; i++)
    {
        CColModel &colModel2 = CModelInfo::GetColModel(collidingObjs[i]->GetModelIndex());

        if (pBaseModelInfo->HasColModel())
        {
            CColModel &colModel = CModelInfo::GetColModel(CarModel);
            if (GetZ() + colModel.GetBoundBoxMin().z <
                    collidingObjs[i]->GetPosition().z + colModel2.GetBoundBoxMax().z + 1.0f &&
                GetZ() + colModel.GetBoundBoxMax().z >
                    collidingObjs[i]->GetPosition().z + colModel2.GetBoundBoxMin().z - 1.0f)
            {
                bWaitUntilFarFromPlayer = true;
                return true;
            }
        }
        else
        {
            if (GetZ() - 1.0f < collidingObjs[i]->GetPosition().z + colModel2.GetBoundBoxMax().z + 1.0f &&
                GetZ() + 1.0f > collidingObjs[i]->GetPosition().z + colModel2.GetBoundBoxMin().z - 1.0f)
            {
                bWaitUntilFarFromPlayer = true;
                return true;
            }
        }
    }

    return false;
}

Bool8 CCarGenerator::CheckIfWithinRangeOfAnyPlayers()
{
    float XDiff, YDiff, ZDiff;
    float Distance, DotProd;
    const CVector &PlayerPos = FindPlayerCentreOfWorld(CWorld::PlayerInFocus);
    bool IsBoatVisible = false;

    XDiff = PlayerPos.x - GetX();
    YDiff = PlayerPos.y - GetY();
    ZDiff = PlayerPos.z - GetZ();

    if (CMaths::Abs(ZDiff) > 50.0f)
        return false;

    Distance = CMaths::Sqrt(XDiff * XDiff + YDiff * YDiff);

    if (VisibleModel >= 1 &&
        ((CVehicleModelInfo *)CModelInfo::GetModelInfo(VisibleModel))->GetVehicleClass() == VEHICLE_TYPE_BOAT &&
        Distance < 240.0f * TheCamera.GenerationDistMultiplier &&
        TheCamera.IsSphereVisible(CVector(GetX(), GetY(), GetZ()), 0.0f) &&
        !COcclusion::IsPositionOccluded(CVector(GetX(), GetY(), GetZ()), 0.0f))
    {
        IsBoatVisible = true;
    }

    if (Distance < 160.0f * TheCamera.GenerationDistMultiplier || IsBoatVisible)
    {
        if (CTheCarGenerators::GenerateEvenIfPlayerIsCloseCounter)
            return true;

        if (bWaitUntilFarFromPlayer)
            return false;

        // one condition over two lines, as the original's rows (705, 706) have it
        // clang-format off
        if (GetZ() >= 950.0f && CGame::currArea == AREA_MAIN_MAP ||
            GetZ() < 950.0f && CGame::currArea != AREA_MAIN_MAP)
            return false;
        // clang-format on

        if (Distance < 160.0f * TheCamera.GenerationDistMultiplier - 20.0f && !bHighPriority)
            return false;

        const CVector &PlayerSpeed = FindPlayerSpeed(-1);

        DotProd = XDiff * PlayerSpeed.x + YDiff * PlayerSpeed.y;

        if (DotProd > 0.0f)
            return false;

        return true;
    }

    if (bWaitUntilFarFromPlayer)
    {
        bWaitUntilFarFromPlayer = false;
    }

    return false;
}

void CTheCarGenerators::Process()
{
    if (FindPlayerTrain(-1) || CCutsceneMgr::IsCutsceneProcessing())
        return;

    Int32 i;

    ProcessCounter++;
    if (ProcessCounter == 4)
        ProcessCounter = 0;

    for (i = ProcessCounter; i < 500; i += 4)
    {
        if (CarGeneratorArray[i].m_used)
        {
            CarGeneratorArray[i].Process();
        }
    }

    if (GenerateEvenIfPlayerIsCloseCounter)
    {
        GenerateEvenIfPlayerIsCloseCounter--;
    }
}

Int32 CTheCarGenerators::CreateCarGenerator(const float x, const float y, const float z, const float rot,
                                            const int VisMod, const Int16 car_rmap1, const Int16 car_rmap2,
                                            const Bool8 high_priority, const UInt8 chance_of_alarm,
                                            const UInt8 chance_of_locked, const UInt16 imin_delay,
                                            const UInt16 imax_delay, const uint8 level,
                                            const Bool8 ignore_population_limit)
{
    if (VisMod != -1 && (VisMod < MODEL_VEHICLE_FIRST || VisMod > 630))
        return -1;

    int32 i;

    for (i = 0; i < 500; i++)
    {
        if (!CarGeneratorArray[i].m_used)
        {
            CarGeneratorArray[i].Setup(x, y, z, rot, VisMod, car_rmap1, car_rmap2, high_priority, chance_of_alarm,
                                       chance_of_locked, imin_delay, imax_delay, level, ignore_population_limit);
            NumOfCarGenerators++;
            return i;
        }
    }

    return -1;
}

void CTheCarGenerators::RemoveCarGenerators(uint8 level)
{
    int32 i;

    for (i = 0; i < 500; i++)
    {
        if (CarGeneratorArray[i].m_level == level)
        {
            CarGeneratorArray[i].m_used = false;
            CarGeneratorArray[i].m_level = 0;
            NumOfCarGenerators--;
        }
    }
}

void CTheCarGenerators::Init()
{
    NumOfCarGenerators = 0;
    ProcessCounter = 0;
    GenerateEvenIfPlayerIsCloseCounter = 0;

    m_SpecialPlateHandler.Init();

    for (int32 i = 0; i < 500; i++)
    {
        CarGeneratorArray[i].m_used = false;
    }
}
