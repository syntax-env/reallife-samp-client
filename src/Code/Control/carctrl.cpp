// CCarCtrl: the 122 functions of carctrl.cpp (138 with the weak copies the object emits), drafted from the binary.
// DragCarToPoint's ThisRoadObjectCouldMove call is a stand-in for a use only the layout shows (see its note; #1184).
// SteerAICarWithPhysicsFollowPath_Racing has the dead OldDirX..NewDirY computations the original has (see its note).
// FindMaxSteerAngle (inlined everywhere) has the DWARF's locals (Speed, MaxForSpeed, BaseVal; MIN as a macro: no
// CMaths::Min is inlined in the original); same bytes either way.
// Data: the globals keep their .data values; CDebug::DebugLog's weak copy comes from Debug.h.
#include "carctrl.h"
#include "autopilot.h"
#include "carai.h"
#include "curves.h"
#include "gamelogic.h"
#include "gangwars.h"
#include "garages.h"
#include "pathfind.h"
#include "record.h"
#include "roadblocks.h"
#include "script.h"
#include "trafficlights.h"
#include "cheat.h"
#include "../Animation/AnimManager.h"
#include "../Animation/CutsceneMgr.h"
#include "../Collision/ColPoint.h"
#include "../Collision/ColStore.h"
#include "../Collision/Collision.h"
#include "../Core/Accident.h"
#include "../Core/Camera.h"
#include "../Core/Debug.h"
#include "../Core/Fire.h"
#include "../Core/Game.h"
#include "../Core/General.h"
#include "../Core/ModelIndices.h"
#include "../Core/Pools.h"
#include "../Core/PtrList.h"
#include "../Core/Sector.h"
#include "../Core/Stats.h"
#include "../Core/Timer.h"
#include "../Core/Wanted.h"
#include "../Core/World.h"
#include "../Core/player.h"
#include "../Core/zones.h"
#include "../Event/EventGroup.h"
#include "../Event/Events.h"
#include "../Maths/Maths.h"
#include "../Maths/matrix.h"
#include "../ModelInfo/AtomicModelInfo.h"
#include "../ModelInfo/ModelInfo.h"
#include "../Objects/Object.h"
#include "../Peds/Gangs.h"
#include "../Peds/Ped.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/PlayerPed.h"
#include "../Peds/PopCycle.h"
#include "../Peds/population.h"
#include "../Renderer/Draw.h"
#include "../Renderer/Streaming.h"
#include "../Renderer/specialfx.h"
#include "../Renderer/weather.h"
#include "../Renderer/zonecull.h"
#include "../RwStuff/VisibilityPlugins.h"
#include "../Task/TaskCar.h"
#include "../Vehicles/Automobile.h"
#include "../Vehicles/Bike.h"
#include "../Vehicles/Bmx.h"
#include "../Vehicles/Boat.h"
#include "../Vehicles/DamageMgr.h"
#include "../Vehicles/Heli.h"
#include "../Vehicles/MonsterTruck.h"
#include "../Vehicles/Planes.h"
#include "../Vehicles/QuadBike.h"
#include "../Vehicles/Trailer.h"
#include "../Vehicles/Vehicle.h"
#include "../Vehicles/WaterLevel.h"
#include "../Vehicles/cargen.h"
#include "../Vehicles/cranes.h"
#include "../Vehicles/train.h"
#include "../Weapons/ProjectileInfo.h"
#include <stdio.h>
#include "../Core/ModelIds.h"

// names ours, not the original's (unconfirmed):
// random cars' creation and removal
#define MAX_RANDOM_CARS 45  // no more random cars are made beyond this many
#define CARS_AT_START 100  // cars made at once when CountDownToCarsAtStart runs out
#define CREATION_NODES_UPDATE_DIST 10.0f  // the stored creation nodes are looked up again past this distance...
#define CREATION_NODES_UPDATE_TIME_MS 5000  // ...or this long after the last lookup
#define CREATION_MAX_DIST_ALONG_ROAD 230.0f  // how far along the roads creation nodes are searched
#define CREATION_DOT_WIDE 0.707f  // the creation point's least dot product with the direction looked in
#define CREATION_DOT_NARROW 0.85f  // the same, on the frames that want a point straighter ahead
#define CAR_CREATION_MIN_DIST_ON_SCREEN 150.0f  // a car made on screen is deleted closer than this to the player...
#define CAR_CREATION_MIN_CAMERA_DIST_ON_SCREEN 120.0f  // ...or to the camera
#define CAR_REMOVAL_DIST 170.0f  // cars further away are removed (scaled by ExtendedRemovalRange)
#define CAR_REMOVAL_DIST_SMALL 45.0f  // the smaller removal range, for cars off screen
#define CAR_REMOVAL_DIST_TOPDOWN 70.0f  // the removal range while the camera looks down
#define TOPDOWN_CAMERA_FORWARD_Z -0.9f  // the camera's forward z below which it looks straight down
#define STOPPED_CAR_REMOVAL_TIME_MS 5000  // a car stopped this long can be removed
#define WRECK_REMOVAL_TIME_MS 60000  // a wreck is removed this long after it died
#define CAR_TO_KEEP_TIME_MS 180000  // how long a car stays in apCarsToKeep
#define MAD_DRIVER_CHASE_DELAY_MIN 600.0f  // seconds to the next mad driver chase
#define MAD_DRIVER_CHASE_DELAY_MAX 1200.0f
#define MAD_DRIVER_CHASE_DELAY_RIOT_MIN 240.0f  // the same during the riots
#define MAD_DRIVER_CHASE_DELAY_RIOT_MAX 480.0f
#define LAW_ENFORCER_CREATION_DELAY_WANTED3_MS 5000  // between cop cars, at wanted level 3
#define LAW_ENFORCER_CREATION_DELAY_MS 8000  // between cop cars, otherwise
#define EMERGENCY_CAR_GENERATION_PERIOD_MS 4096  // GenerateEmergencyServicesCar runs once per this many ms
#define AMBULANCE_CREATION_DELAY_MS 30000  // between ambulances
#define FIRE_TRUCK_CREATION_DELAY_MS 35000  // between fire trucks
#define FIRES_FOR_FIRE_TRUCK 3  // non-script fires that call for a fire truck
// placing a car on the ground
#define NO_GROUND_Z 1.0e9f  // ClosestZ before any ground is found
#define GROUND_PROBE_DIST 1000.0f  // how far up and down the ground is looked for
#define MAX_GROUND_Z_CORRECTION 7.0f  // a car is not made further than this from the ground found
// driving
#define LANE_OFFSET_IN_LANES 0.27f  // added to the lane offsets, in lanes
#define LINK_DIRECTION_JITTER 0.009f  // a link direction's random offset per step of the car's RandomSeed
#define AVOID_BLOCK_SIZE_PLAYER 44.0f  // the area searched for cars to avoid, for the player's car
#define AVOID_BLOCK_SIZE 11.0f  // the same, for other cars
#define AVOID_ANGLE_STEP 0.10471976f  // 6 degrees: each step turning the free angles outwards
#define AVOID_ANGLE_TESTS 8  // the most steps
#define PED_SLOWDOWN_DIST 13.0f  // a car slows down for a ped closer than this in front
#define PED_WAIT_DIST 4.0f  // closer than this it waits
#define PED_BRAKE_DIST 2.5f  // closer than this it brakes
#define PED_TEMPACTION_TIME_MS 4000  // how long the wait or brake for a ped lasts
#define STUCK_TOGETHER_TIME_MS 15000  // two cars not moving this long stop waiting for each other
#define DELIVERIES_UNLOAD_WAIT_MS 10000  // the wait at a deliveries unloading node
#define MAX_STEER_SPEED 0.7f  // FindMaxSteerAngle: at this speed and above the angle is MAX_STEER_ANGLE_FAST
#define MAX_STEER_ANGLE_FAST 0.2f
#define MAX_STEER_ANGLE 0.7f  // the largest steer angle at any speed
#define BEND_MAX_ANGLE 0.4f  // FindSpeedMultiplier's angles and slowest speed for bends
#define BEND_MIN_ANGLE 1.2f
#define BEND_MIN_SPEED 0.4f
#define BEND_SLOWDOWN_DIST 40.0f  // a bend further than this doesn't slow the car down yet
// aircraft
#define PLANE_TERRAIN_CHECK_PERIOD_MS 1000  // a plane looks at the terrain ahead once per this many ms
#define HELI_TERRAIN_CHECK_PERIOD_MS 500  // the same for helis
#define HELI_THROTTLE_JITTER 0.002f  // a heli's random throttle change per step

CAutomobile *gpTestCar;
CAutomobile *gpPhysicsCar;

float CCarCtrl::CarDensityMultiplier = 1.0f;
int32 CCarCtrl::NumRandomCars;
int32 CCarCtrl::NumLawEnforcerCars;
int32 CCarCtrl::NumMissionCars;
int32 CCarCtrl::NumParkedCars;
int32 CCarCtrl::NumPermanentVehicles;
int32 CCarCtrl::NumAmbulancesOnDuty;
int32 CCarCtrl::NumFireTrucksOnDuty;
UInt32 CCarCtrl::LastTimeAmbulanceCreated;
UInt32 CCarCtrl::LastTimeFireTruckCreated;
UInt32 CCarCtrl::LastTimeLawEnforcerCreated;
float CCarCtrl::TimeNextMadDriverChaseCreated;
UInt8 CCarCtrl::CountDownToCarsAtStart;
bool CCarCtrl::bCarsGeneratedAroundCamera;
Int32 CCarCtrl::MaxNumberOfCarsInUse = 12;
Int32 CCarCtrl::MiamiViceCycle;
UInt32 CCarCtrl::LastTimeMiamiViceGenerated;
bool CCarCtrl::bAllowEmergencyServicesToBeCreated = true;
bool CCarCtrl::bCarIsBeingCreated;

CVehicle *apCarsToKeep[2];
UInt32 aCarsToKeepTime[2];

Int32 SequenceElements;
Int32 SequenceRandomOffset;
bool bSequenceOtherWay;

void CCarCtrl::Init()
{
    Int32 C;

    CarDensityMultiplier = 1.0f;
    NumLawEnforcerCars = NumRandomCars = 0;
    NumMissionCars = 0;
    NumParkedCars = 0;
    NumPermanentVehicles = 0;
    NumAmbulancesOnDuty = 0;
    NumFireTrucksOnDuty = 0;
    LastTimeAmbulanceCreated = 0;
    LastTimeFireTruckCreated = 0;
    TimeNextMadDriverChaseCreated =
        CGeneral::GetRandomNumberInRange(MAD_DRIVER_CHASE_DELAY_MIN, MAD_DRIVER_CHASE_DELAY_MAX);
    bAllowEmergencyServicesToBeCreated = true;
    bCarsGeneratedAroundCamera = false;

    CountDownToCarsAtStart = 2;

    for (C = 0; C < 2; C++)
    {
        apCarsToKeep[C] = NULL;
    }

    for (C = 0; C < 11; C++)
    {
        CPopulation::m_LoadedGangCars[C].Clear();
    }
    CPopulation::m_AppropriateLoadedCars.Clear();
    CPopulation::m_InAppropriateLoadedCars.Clear();
    CPopulation::m_LoadedBoats.Clear();
}

void CCarCtrl::ReInit()
{
    Int32 C;

    CarDensityMultiplier = 1.0f;
    NumLawEnforcerCars = NumRandomCars = 0;
    NumMissionCars = 0;
    NumParkedCars = 0;
    NumPermanentVehicles = 0;
    NumAmbulancesOnDuty = 0;
    NumFireTrucksOnDuty = 0;
    LastTimeLawEnforcerCreated = 0;

    bAllowEmergencyServicesToBeCreated = true;

    CountDownToCarsAtStart = 2;

    for (C = 0; C < 2; C++)
    {
        apCarsToKeep[C] = NULL;
    }

    for (C = 0; C < 11; C++)
    {
        CPopulation::m_LoadedGangCars[C].Clear();
    }
    CPopulation::m_AppropriateLoadedCars.Clear();
    CPopulation::m_InAppropriateLoadedCars.Clear();
    CPopulation::m_LoadedBoats.Clear();
}

CVehicle *CCarCtrl::GetNewVehicleDependingOnCarModel(Int32 CarModel, UInt8 CreatedBy)
{
    CVehicle *pNewVehicle;

    switch (((CVehicleModelInfo *)CModelInfo::GetModelInfo(CarModel))->GetVehicleClass())
    {
    case VEHICLE_TYPE_BOAT:
        pNewVehicle = new CBoat(CarModel, CreatedBy);
        break;
    case VEHICLE_TYPE_TRAIN:
        pNewVehicle = new CTrain(CarModel, CreatedBy);
        break;
    case VEHICLE_TYPE_BIKE:
        pNewVehicle = new CBike(CarModel, CreatedBy);
        ((CBike *)pNewVehicle)->m_nBikeFlags.bOnSideStand = true;
        break;
    case VEHICLE_TYPE_BMX:
        pNewVehicle = new CBmx(CarModel, CreatedBy);
        ((CBike *)pNewVehicle)->m_nBikeFlags.bOnSideStand = true;
        break;
    case VEHICLE_TYPE_MONSTERTRUCK:
        pNewVehicle = new CMonsterTruck(CarModel, CreatedBy);
        break;
    case VEHICLE_TYPE_QUADBIKE:
        pNewVehicle = new CQuadBike(CarModel, CreatedBy);
        break;
    case VEHICLE_TYPE_HELI:
        pNewVehicle = new CHeli(CarModel, CreatedBy);
        break;
    case VEHICLE_TYPE_PLANE:
        pNewVehicle = new CPlane(CarModel, CreatedBy);
        break;
    case VEHICLE_TYPE_TRAILER:
        pNewVehicle = new CTrailer(CarModel, CreatedBy);
        break;
    default:
        pNewVehicle = new CAutomobile(CarModel, CreatedBy, true);
        break;
    }
    return pNewVehicle;
}

void CCarCtrl::InitSequence(Int32 NumElements)
{
    SequenceElements = NumElements;

    SequenceRandomOffset = CGeneral::GetRandomNumber() % SequenceElements;

    bSequenceOtherWay = (CGeneral::GetRandomNumber() & 16) != 0;
}

Int32 CCarCtrl::FindSequenceElement(Int32 Element)
{
    if (bSequenceOtherWay)
    {
        return (Element + SequenceRandomOffset) % SequenceElements;
    }
    else
    {
        return (SequenceRandomOffset - Element + SequenceElements) % SequenceElements;
    }
}

// The dot-product test is two `&&` clauses joined by `||` (the line table puts the `and` on line 537 and the `or`
// on 538, both at the `&&` column); `DotPr <= RequiredDotProduct` in the second keeps the original's and/or/cmp.
bool CCarCtrl::GenerateCarCreationCoors2(CVector Center, float DirectionX, float DirectionY, float RequiredDotProduct,
                                         bool bRequiredInside, float CreationDistOnScreen, float CreationDistOffScreen,
                                         CVector *pResult, CNodeAddress *pFromNode, CNodeAddress *pToNode,
                                         float *pFraction, bool bIgnoreSwitchedOff, bool bNoWater)
{
    CNodeAddress NewNode, CurrentNode;
    CPathNode *pNewNode, *pCurrentNode;
    float DistanceAlongRoad, Dist2, Dist1, Diff1, Diff2;
    float VecToPointX, VecToPointY, Length, DotPr;
    Int32 NeighbourToTest;

    // Find the 2 nearest nodes now and then

    static CNodeAddress StoredNearestNode, StoredSecondNearestNode;
    static CNodeAddress StoredNearestNode_IncludingSwitchedOff, StoredSecondNearestNode_IncludingSwitchedOff;
    static CVector UpdateCoors;
    static UInt32 UpdateTime;

    if ((Center - UpdateCoors).Magnitude2D() > CREATION_NODES_UPDATE_DIST ||
        CTimer::GetTimeInMilliseconds() > UpdateTime)
    {
        ThePaths.Find2NodesForCarCreation(Center, &StoredNearestNode, &StoredSecondNearestNode, true);
        ThePaths.Find2NodesForCarCreation(Center, &StoredNearestNode_IncludingSwitchedOff,
                                          &StoredSecondNearestNode_IncludingSwitchedOff, false);

        UpdateCoors = Center;
        UpdateTime = CTimer::GetTimeInMilliseconds() + CREATION_NODES_UPDATE_TIME_MS;

        if (!StoredNearestNode.IsEmpty() && ThePaths.IsRegionLoaded(StoredNearestNode))
        {
            CPathNode *pNNode = ThePaths.FindNodePointer(StoredNearestNode);

            // Are we on a big road? If so: more cars, fewer peds.

            CLinkAddress FirstLink = ThePaths.pAdjacentLinks[pNNode->Address.GetRegion()][pNNode->IndexAdjacentNodes];
            if (ThePaths.IsRegionLoaded(FirstLink))
            {
                CCarPathLink *pLink = ThePaths.FindLinkPointer(FirstLink);
                if ((pLink->LanesTo > 1 || pLink->LanesFro > 1) && (pLink->GetCoors() - Center).Magnitude2D() < 40.0f)
                {
                    CPopulation::m_bMoreCarsAndFewerPeds = pNNode->Speed > 1;
                }
                else
                {
                    CPopulation::m_bMoreCarsAndFewerPeds = false;
                }
            }
        }
    }

    if ((CGeneral::GetRandomNumber() & 15) == 4 && !bNoWater)
    {
        CurrentNode = ThePaths.FindNodeClosestToCoors(Center, PFGRAPH_CARS, 50.0f, false, false, false, true, true);
        CreationDistOnScreen *= 1.5f;
    }
    else
    {
        if (CGeneral::GetRandomNumber() & 3)
        {
            if (bIgnoreSwitchedOff)
            {
                CurrentNode = StoredNearestNode;
            }
            else
            {
                CurrentNode = StoredNearestNode_IncludingSwitchedOff;
            }
        }
        else
        {
            if (bIgnoreSwitchedOff)
            {
                CurrentNode = StoredSecondNearestNode;
            }
            else
            {
                CurrentNode = StoredSecondNearestNode_IncludingSwitchedOff;
            }
        }
    }

    if (!CurrentNode.IsEmpty() && ThePaths.IsRegionLoaded(CurrentNode))
    {
        CNodeAddress aNodesFoundSoFar[30];
        aNodesFoundSoFar[0] = CurrentNode;
        Int32 NodesFoundSoFar = 1;
        DistanceAlongRoad = 0.0f;

        while (NodesFoundSoFar < 30 && DistanceAlongRoad < CREATION_MAX_DIST_ALONG_ROAD)
        {
            if (!ThePaths.IsRegionLoaded(CurrentNode))
                return false;
            pCurrentNode = ThePaths.FindNodePointer(CurrentNode);

            Int32 NumNeighbours = pCurrentNode->NumberAdjNodes;

            InitSequence(NumNeighbours);

            for (Int32 NeighbourI = 0; NeighbourI < NumNeighbours; NeighbourI++)
            {
                NeighbourToTest = FindSequenceElement(NeighbourI);
                NewNode =
                    ThePaths
                        .pAdjacentNodes[CurrentNode.GetRegion()][pCurrentNode->IndexAdjacentNodes + NeighbourToTest];
                CLinkAddress ConnectingLink =
                    ThePaths
                        .pAdjacentLinks[CurrentNode.GetRegion()][pCurrentNode->IndexAdjacentNodes + NeighbourToTest];

                if (ThePaths.IsRegionLoaded(NewNode) && ThePaths.IsRegionLoaded(ConnectingLink))
                {
                    // pNewNode is found here, before the goto (#819). After the FoundNewNode label, its index (the shift of
                    // NewNode) would have a second user when InstCombine folds CurrentNode's index phi at the loop's top.
                    // The phi would then stay, and armv7 would be 12 bytes long. The DWARF has no FindNodePointer record for
                    // this call (it leaves no code of its own), so the line table can't place it. Here (free lines 443-445)
                    // and just before `if (!bInList)` give the same bytes and rows on both builds.
                    pNewNode = ThePaths.FindNodePointer(NewNode);
                    // Make sure we haven't visited this node yet
                    bool bInList = false;

                    for (Int32 C = 0; C < NodesFoundSoFar; C++)
                    {
                        if (aNodesFoundSoFar[C] == NewNode)
                            bInList = true;
                    }
                    if (!bInList)
                        goto FoundNewNode;
                }
            }
            return false;

        FoundNewNode:
            Dist1 = (Center - pCurrentNode->GetCoors()).Magnitude2D();
            Dist2 = (Center - pNewNode->GetCoors()).Magnitude2D();

            bool bThisPointWillDo = false;

            if ((!pNewNode->SwitchedOff && !pCurrentNode->SwitchedOff) || !bIgnoreSwitchedOff)
            {
                if ((Dist1 - CreationDistOnScreen) * (Dist2 - CreationDistOnScreen) < 0.0f)
                {
                    Diff1 = ABS(Dist1 - CreationDistOnScreen);
                    Diff2 = ABS(Dist2 - CreationDistOnScreen);

                    *pResult = (Diff1 * pNewNode->GetCoors() + Diff2 * pCurrentNode->GetCoors()) / (Diff1 + Diff2);

                    if (TheCamera.IsSphereVisible(*pResult, 5.0f))
                    {
                        *pFraction = Diff1 / (Diff1 + Diff2);
                        bThisPointWillDo = true;
                    }
                }
                if (!bThisPointWillDo && (Dist1 - CreationDistOffScreen) * (Dist2 - CreationDistOffScreen) < 0.0f)
                {
                    Diff1 = ABS(Dist1 - CreationDistOffScreen);
                    Diff2 = ABS(Dist2 - CreationDistOffScreen);

                    *pResult = (Diff1 * pNewNode->GetCoors() + Diff2 * pCurrentNode->GetCoors()) / (Diff1 + Diff2);

                    if (!TheCamera.IsSphereVisible(*pResult, 5.0f))
                    {
                        *pFraction = Diff1 / (Diff1 + Diff2);
                        bThisPointWillDo = true;
                    }
                }
            }

            if (bThisPointWillDo)
            {
                float Dist = (pCurrentNode->GetCoors() - pNewNode->GetCoors()).Magnitude2D();
                float HeightDiff = CMaths::Abs(pCurrentNode->GetCoors().z - pNewNode->GetCoors().z);
                if (HeightDiff > Dist * 0.5f)
                    bThisPointWillDo = false;
            }

            if (bThisPointWillDo)
            {
                if (CGeneral::GetRandomNumber() & 8)
                {
                    *pFromNode = CurrentNode;
                    *pToNode = NewNode;
                }
                else
                {
                    *pFromNode = NewNode;
                    *pToNode = CurrentNode;
                    *pFraction = 1.0f - *pFraction;
                }

                CPathNode *pNewNode = ThePaths.FindNodePointer(*pToNode);
                CPathNode *pOldNode = ThePaths.FindNodePointer(*pFromNode);
                if (pNewNode->OnDeadEnd && ThePaths.ThisNodeWillLeadIntoADeadEnd(pNewNode, pOldNode) &&
                    bIgnoreSwitchedOff)
                    return false;

                VecToPointX = pResult->x - Center.x;
                VecToPointY = pResult->y - Center.y;
                Length = CMaths::Sqrt(VecToPointX * VecToPointX + VecToPointY * VecToPointY);
                VecToPointX /= Length;
                VecToPointY /= Length;
                DotPr = VecToPointX * DirectionX + VecToPointY * DirectionY;
                if (!((bRequiredInside && DotPr > RequiredDotProduct) ||
                      (!bRequiredInside && DotPr <= RequiredDotProduct)))
                    return false;

                {
                    Int32 Link = 0;
                    CLinkAddress TempNewLink;
                    while (Link < ThePaths.FindNodePointer(*pFromNode)->NumberAdjNodes &&
                           ThePaths.pAdjacentNodes[pFromNode->GetRegion()]
                                                  [ThePaths.FindNodePointer(*pFromNode)->IndexAdjacentNodes + Link] !=
                               *pToNode)
                    {
                        Link++;
                    }
                    sprintf(gString, "tell Obbe it happened again %d/%d %d/%d", pFromNode->GetRegion(),
                            pFromNode->GetIndex(), pToNode->GetRegion(), pToNode->GetIndex());
                }
                return true;
            }

            DistanceAlongRoad += (pNewNode->GetCoors() - pCurrentNode->GetCoors()).Magnitude2D();
            CurrentNode = NewNode;  // on the free line 559: the loop's first row (427) is the region test
            aNodesFoundSoFar[NodesFoundSoFar++] = NewNode;
        }
    }
    return false;
}

void CCarCtrl::GenerateRandomCars()
{
    Int16 Tries;

    if (CCutsceneMgr::IsCutsceneRunning())
    {
        CountDownToCarsAtStart = 2;
        return;
    }

    if (CGangWars::DontCreateCivilians())
    {
        return;
    }

    if (CGame::currArea != AREA_MAIN_MAP)
    {
        return;
    }

    if (CGameLogic::LaRiotsActiveHere() && TimeNextMadDriverChaseCreated > MAD_DRIVER_CHASE_DELAY_RIOT_MAX)
    {
        TimeNextMadDriverChaseCreated =
            CGeneral::GetRandomNumberInRange(MAD_DRIVER_CHASE_DELAY_RIOT_MIN, MAD_DRIVER_CHASE_DELAY_RIOT_MAX);
    }
    TimeNextMadDriverChaseCreated -= CTimer::GetTimeStepInSeconds();

    if (NumRandomCars < MAX_RANDOM_CARS)
    {
        if (CountDownToCarsAtStart)
        {
            CountDownToCarsAtStart--;
            if (CountDownToCarsAtStart == 0)
            {
                for (Tries = 0; Tries < CARS_AT_START; Tries++)
                {
                    GenerateOneRandomCar();
                }

                CTheCarGenerators::GenerateEvenIfPlayerIsCloseCounter = 20;
            }
        }
        else
        {
            GenerateOneRandomCar();
            GenerateOneRandomCar();
        }
    }

    CTrain::DoTrainGenerationAndRemoval();
    CPlane::DoPlaneGenerationAndRemoval();

    if (CTimer::GetTimeInMilliseconds() / EMERGENCY_CAR_GENERATION_PERIOD_MS !=
        CTimer::GetPreviousTimeInMilliseconds() / EMERGENCY_CAR_GENERATION_PERIOD_MS)
    {
        GenerateEmergencyServicesCar();
    }
}

// Matches (7296 bytes) once GenerateCarCreationCoors2 has a definition in this unit (clang then infers nocapture for
// &FromNode/&ToNode/&Result and keeps their values in registers); with it only declared, register allocation differs.
void CCarCtrl::GenerateOneRandomCar()
{
    float Fraction, Length, Interp, Length2;
    float OldDirX, OldDirY, NewDirX, NewDirY, ClosestZ;
    CNodeAddress FromNode, ToNode;
    CPlayerInfo *pPlayer;
    int32 CarRating, CarModel;
    CVehicle *pNewVehicle;
    CVector Result, Dir, SetCoors, ResultSpeed, DirF, Diff;
    CVector RelSpeed, RelCoors, TempVec;
    Int16 Link, RandomLinkIndex;
    Int16 TempLanesOurWay, TempLanesOtherWay;
    CLinkAddress RandomLink;
    CColPoint TestColPoint;
    CEntity *TestEntity;
    CVector PlayerPos, PlayerSpeed;
    float OldLaneOffset, NewLaneOffset;  // in this order: the BMX test's selects come out New first on arm64
    float DirX;
    float DirY;
    float RequiredDistance, RequiredDotProduct, Dist;
    CVehicle *pPlayerVehicle;
    Int32 FractionMadDrivers;
    bool bClearAreaTest, bRequiredInside;
    Int32 PlayerForGeneration;
    bool bTopDown = false;
    bool bMadDriver = false;
    bool bNoPoliceChasing = false;

    PlayerForGeneration = CWorld::PlayerInFocus;
    PlayerPos = FindPlayerCentreOfWorld(PlayerForGeneration);
    PlayerSpeed = FindPlayerSpeed(-1);

    {
        Int32 TotalCarsOnMap =
            NumRandomCars + NumLawEnforcerCars + NumMissionCars + NumAmbulancesOnDuty + NumFireTrucksOnDuty;

        float LocalCarDensityMultiplier = CarDensityMultiplier;
        if (CCullZones::FewerCars())
            LocalCarDensityMultiplier *= 0.6f;

        // The count on the left and the limit's factors in this order (lines 824/826: TotalCarsOnMap at column 7,
        // `CCarCtrl::MaxNumberOfCarsInUse` at 26, its `*`s at 57 and 85; LocalCarDensityMultiplier at 25 on 826).
        if (TotalCarsOnMap >=
            (CCarCtrl::MaxNumberOfCarsInUse * LocalCarDensityMultiplier * CPopulation::FindCarMultiplierMotorway()))
            return;

        if (TotalCarsOnMap >= LocalCarDensityMultiplier * CPopulation::FindCarMultiplierMotorway() *
                                  (CPopCycle::m_NumDealers_Cars + CPopCycle::m_NumGangs_Cars +
                                   CPopCycle::m_NumCops_Cars + CPopCycle::m_NumOther_Cars))
            return;
    }

    if (FindPlayerWanted(-1)->GetWantedLevel() > WANTED_LEVEL1 &&
        NumLawEnforcerCars < FindPlayerWanted(-1)->m_nMaxCopCarsInPursuit &&
        FindPlayerWanted(-1)->m_nCopsInPursuit < FindPlayerWanted(-1)->m_nMaxCopsInPursuit &&
        CGame::currArea == AREA_MAIN_MAP && !CGangWars::GangWarFightingGoingOn() &&
        (FindPlayerWanted(-1)->GetWantedLevel() > WANTED_LEVEL3 ||
         (FindPlayerWanted(-1)->GetWantedLevel() > WANTED_LEVEL2 &&
          CTimer::GetTimeInMilliseconds() > LastTimeLawEnforcerCreated + LAW_ENFORCER_CREATION_DELAY_WANTED3_MS) ||
         CTimer::GetTimeInMilliseconds() > LastTimeLawEnforcerCreated + LAW_ENFORCER_CREATION_DELAY_MS))
    {
        CarModel = ChoosePoliceCarModel(false);
        CarRating = CARRATING_COPS;
    }
    else
    {
        CarModel = ChooseModel(&CarRating);
        if (CarModel == -1)
            return;

        if (CarRating == CARRATING_POLICEBOAT || CarRating == CARRATING_COPS)
        {
            if (FindPlayerWanted(-1)->GetWantedLevel() > WANTED_CLEAN)
                return;
        }
    }

    if (CGameLogic::LaRiotsActiveHere() == true && !gbLARiots_NoPoliceCars && (CGeneral::GetRandomNumber() & 127) < 55)
    {
        CarModel = ChoosePoliceCarModel(false);
        CarRating = CARRATING_COPS;
    }

    if (TheCamera.GetMatrix().GetForward().z < TOPDOWN_CAMERA_FORWARD_Z)
    {
        // top-down camera: cars can be created in any direction
        bTopDown = true;
        DirX = 0.707f;
        DirY = 0.707f;
        RequiredDotProduct = -1.0f;
        bRequiredInside = true;
    }
    else
    {
        pPlayerVehicle = FindPlayerVehicle(-1, false);
        if (pPlayerVehicle)
        {
            float SpeedX, SpeedY, Speed;

            SpeedX = pPlayerVehicle->GetMoveSpeed().x;
            SpeedY = pPlayerVehicle->GetMoveSpeed().y;

            Speed = CMaths::Sqrt(SpeedX * SpeedX + SpeedY * SpeedY);

            if (Speed > 0.4f)
            {
                DirX = SpeedX / Speed;
                DirY = SpeedY / Speed;

                switch (CTimer::m_FrameCounter & 3)
                {
                case 0:
                case 1:
                    RequiredDotProduct = CREATION_DOT_NARROW;
                    bRequiredInside = true;
                    break;
                case 2:
                    RequiredDotProduct = CREATION_DOT_WIDE;
                    bRequiredInside = true;
                    break;
                case 3:
                    RequiredDotProduct = CREATION_DOT_WIDE;
                    bRequiredInside = false;
                    break;
                }
            }
            else if (Speed > 0.1f)
            {
                DirX = SpeedX / Speed;
                DirY = SpeedY / Speed;

                switch (CTimer::m_FrameCounter & 3)
                {
                case 0:
                    RequiredDotProduct = CREATION_DOT_NARROW;
                    bRequiredInside = true;
                    break;
                case 1:
                    RequiredDotProduct = CREATION_DOT_WIDE;
                    bRequiredInside = true;
                    break;
                case 2:
                case 3:
                    RequiredDotProduct = CREATION_DOT_WIDE;
                    bRequiredInside = false;
                    break;
                }
            }
            else
            {
                DirX = TheCamera.CamFrontXNorm;
                DirY = TheCamera.CamFrontYNorm;

                switch (CTimer::m_FrameCounter & 1)
                {
                case 0:
                    RequiredDotProduct = CREATION_DOT_WIDE;
                    bRequiredInside = true;
                    break;
                case 1:
                    RequiredDotProduct = CREATION_DOT_WIDE;
                    bRequiredInside = false;
                    break;
                }
            }
        }
        else
        {
            DirX = TheCamera.CamFrontXNorm;
            DirY = TheCamera.CamFrontYNorm;

            switch (CTimer::m_FrameCounter & 1)
            {
            case 0:
                RequiredDotProduct = CREATION_DOT_WIDE;
                bRequiredInside = true;
                break;
            case 1:
                RequiredDotProduct = CREATION_DOT_WIDE;
                bRequiredInside = false;
                break;
            }
        }
    }

    if (GenerateCarCreationCoors2(
            PlayerPos, DirX, DirY, RequiredDotProduct, bRequiredInside, TheCamera.GenerationDistMultiplier * 160.0f,
            38.0f, &Result, &FromNode, &ToNode, &Fraction,
            !(CarRating == CARRATING_COPS && FindPlayerWanted(-1)->GetWantedLevel() > WANTED_CLEAN), false))
    {
        bool bIsBoat = false;
        UInt32 Density;

        Density = ThePaths.FindNodePointer(FromNode)->Density < ThePaths.FindNodePointer(ToNode)->Density
                      ? ThePaths.FindNodePointer(FromNode)->Density
                      : ThePaths.FindNodePointer(ToNode)->Density;

        if ((CGeneral::GetRandomNumber() & 15) <= Density)
        {
            if (ThePaths.FindNodePointer(FromNode)->WaterNode)
            {
                if (CarRating == CARRATING_COPS)
                {
                    CarRating = CARRATING_POLICEBOAT;
                    if (CStreaming::HasModelLoaded(MODEL_PREDATOR))
                    {
                        CarModel = MODEL_PREDATOR;
                    }
                    else
                    {
                        CStreaming::RequestModel(MODEL_PREDATOR, STRFLAG_FORCE_LOAD);
                        return;
                    }
                }
                else
                {
                    CarModel = ChooseBoatModel();
                    if (CarModel == -1 || !CStreaming::HasModelLoaded(CarModel))
                        return;
                }
                bIsBoat = true;
            }

            Int16 Num;
            CWorld::FindObjectsKindaColliding(Result, bIsBoat ? 40.0f : 8.0f, true, &Num, 2, NULL, false, true, true,
                                              false, false);
            if (Num == 0)
            {
                CLinkAddress TempNewLink;

                for (Link = 0;
                     Link < ThePaths.FindNodePointer(FromNode)->NumberAdjNodes &&
                     ThePaths.pAdjacentNodes[FromNode.GetRegion()]
                                            [ThePaths.FindNodePointer(FromNode)->IndexAdjacentNodes + Link] != ToNode;
                     Link++)
                {
                }

                TempNewLink = ThePaths.pAdjacentLinks[FromNode.GetRegion()]
                                                     [ThePaths.FindNodePointer(FromNode)->IndexAdjacentNodes + Link];

                if (ThePaths.pLinks[TempNewLink.GetRegion()][TempNewLink.GetIndex()].Node1 == ToNode)
                {
                    TempLanesOurWay = ThePaths.pLinks[TempNewLink.GetRegion()][TempNewLink.GetIndex()].LanesTo;
                    TempLanesOtherWay = ThePaths.pLinks[TempNewLink.GetRegion()][TempNewLink.GetIndex()].LanesFro;
                }
                else
                {
                    TempLanesOurWay = ThePaths.pLinks[TempNewLink.GetRegion()][TempNewLink.GetIndex()].LanesFro;
                    TempLanesOtherWay = ThePaths.pLinks[TempNewLink.GetRegion()][TempNewLink.GetIndex()].LanesTo;
                }

                // BMXs stay off the big roads
                if (TempLanesOurWay >= 2 &&
                    ((CVehicleModelInfo *)CModelInfo::GetModelInfo(CarModel))->GetVehicleClass() == VEHICLE_TYPE_BMX)
                    return;

                // no buses and coaches on the small roads
                if (TempLanesOurWay < 2 && (CarModel == MODEL_BUS || CarModel == MODEL_COACH))
                    return;

                if (TempLanesOurWay != 0)
                {
                    if (CPopCycle::m_pCurrZone)
                    {
                        CZoneInfo *pZoneInfo = CTheZones::GetZoneInfo(&Result, NULL);
                        Int32 ZoneType = pZoneInfo->ZonePopulationType;
                        switch (ZoneType)
                        {
                        case 17:
                        case 18:
                        case 19:
                            // only create the car in the zone type we're in
                            if (CPopCycle::m_nCurrentZoneType != ZoneType)
                                return;
                            bNoPoliceChasing = true;
                            break;
                        }
                    }

                    pNewVehicle = GetNewVehicleDependingOnCarModel(CarModel, RANDOM_VEHICLE);

                    pNewVehicle->AutoPilot.VeryOldNode.SetEmpty();
                    pNewVehicle->AutoPilot.OldNode = FromNode;
                    pNewVehicle->AutoPilot.NewNode = ToNode;

                    if (CarRating == CARRATING_COPS)
                    {
                        pNewVehicle->AutoPilot.TempAction = CAutoPilot::TEMPACT_NONE;
                        if (FindPlayerWanted(-1)->m_WantedLevel == WANTED_CLEAN)
                        {
                            pNewVehicle->AutoPilot.CruiseSpeed = CGeneral::GetRandomNumberInRange(18.0f, 24.0f);
                            pNewVehicle->AutoPilot.DrivingMode = CAutoPilot::DRIVINGMODE_STOPFORCARS;
                            pNewVehicle->AutoPilot.Mission = CAutoPilot::MISSION_CRUISE;
                        }
                        else
                        {
                            pNewVehicle->AutoPilot.CruiseSpeed = CCarAI::FindPoliceCarSpeedForWantedLevel(pNewVehicle);

                            if (pNewVehicle->GetVehicleAppearance() == APR_BIKE)
                            {
                                pNewVehicle->AutoPilot.Mission = CCarAI::FindPoliceBikeMissionForWantedLevel();
                            }
                            else
                            {
                                pNewVehicle->AutoPilot.Mission = CCarAI::FindPoliceCarMissionForWantedLevel();
                            }
                            pNewVehicle->AutoPilot.DrivingMode = CAutoPilot::DRIVINGMODE_AVOIDCARS;
                        }

                        if (CarModel == MODEL_FBIRANCH)
                        {
                            pNewVehicle->m_colour1 = pNewVehicle->m_colour2 = 0;
                        }
                        pNewVehicle->m_nVehicleFlags.bCreatedAsPoliceVehicle = true;
                    }
                    else if (CarRating == CARRATING_POLICEBOAT)
                    {
                        pNewVehicle->AutoPilot.TempAction = CAutoPilot::TEMPACT_NONE;
                        pNewVehicle->AutoPilot.CruiseSpeed = CGeneral::GetRandomNumberInRange(14.0f, 18.0f);
                        pNewVehicle->AutoPilot.DrivingMode = CAutoPilot::DRIVINGMODE_AVOIDCARS;
                        pNewVehicle->AutoPilot.Mission = CCarAI::FindPoliceBoatMissionForWantedLevel();
                        pNewVehicle->m_nVehicleFlags.bCreatedAsPoliceVehicle = true;
                    }
                    else
                    {
                        pNewVehicle->AutoPilot.CruiseSpeed = CGeneral::GetRandomNumberInRange(13.0f, 21.0f);
                        switch (CarRating)
                        {
                        case CARRATING_EXECUTIVE:
                            pNewVehicle->AutoPilot.CruiseSpeed = CGeneral::GetRandomNumberInRange(18.0f, 27.0f);
                            break;
                        case CARRATING_POORFAMILY:
                            pNewVehicle->AutoPilot.CruiseSpeed = CGeneral::GetRandomNumberInRange(10.0f, 15.0f);
                            break;
                        }

                        Length = CModelInfo::GetColModel(pNewVehicle->GetModelIndex()).GetBoundBox().m_vecMax.y -
                                 CModelInfo::GetColModel(pNewVehicle->GetModelIndex()).GetBoundBox().m_vecMin.y;
                        if (Length > 10.0f || CarRating == CARRATING_BIG)
                        {
                            pNewVehicle->AutoPilot.CruiseSpeed = pNewVehicle->AutoPilot.CruiseSpeed * 3 / 4;
                        }

                        if (bIsBoat)
                        {
                            if (pNewVehicle->GetModelIndex() == MODEL_SQUALO ||
                                pNewVehicle->GetModelIndex() == MODEL_JETMAX ||
                                pNewVehicle->GetModelIndex() == MODEL_SPEEDER)
                            {
                                pNewVehicle->AutoPilot.CruiseSpeed = CGeneral::GetRandomNumberInRange(25.0f, 35.0f);
                            }
                            else
                            {
                                pNewVehicle->AutoPilot.CruiseSpeed = CGeneral::GetRandomNumberInRange(15.0f, 24.0f);
                            }
                        }

                        pNewVehicle->AutoPilot.TempAction = CAutoPilot::TEMPACT_NONE;
                        pNewVehicle->AutoPilot.DrivingMode = CAutoPilot::DRIVINGMODE_STOPFORCARS;
                        pNewVehicle->AutoPilot.Mission = CAutoPilot::MISSION_CRUISE;
                    }

                    if (pNewVehicle->GetModelIndex() == MODEL_MRWHOOP)
                    {
                        pNewVehicle->m_nVehicleFlags.bSirenOrAlarm = true;
                    }

                    pNewVehicle->AutoPilot.NewLink = TempNewLink;

                    pNewVehicle->AutoPilot.NewLane = pNewVehicle->AutoPilot.OldLane =
                        CGeneral::GetRandomNumber() % TempLanesOurWay;

                    if (CGameLogic::LaRiotsActiveHere())
                    {
                        FractionMadDrivers = 80;
                    }
                    else
                    {
                        switch (pNewVehicle->GetVehicleAppearance())
                        {
                        case APR_BIKE:
                            FractionMadDrivers = 50;
                            break;
                        case APR_BOAT:
                            FractionMadDrivers = 10;
                            break;
                        default:
                            FractionMadDrivers = 200;
                            break;
                        }
                    }

                    if (!bIsBoat && CarRating != CARRATING_COPS && !bNoPoliceChasing)
                    {
                        if (CGeneral::GetRandomNumberInRange(0, FractionMadDrivers) == 0 ||
                            CCheat::IsCheatActive(CCheat::MADDRIVERS_CHEAT))
                        {
                            bMadDriver = true;
                            Fraction = 1.0f;
                        }
                    }
                    float MinDistAwayFromNode =
                        (CModelInfo::GetColModel(pNewVehicle->GetModelIndex()).GetBoundBox().m_vecMax.y -
                         CModelInfo::GetColModel(pNewVehicle->GetModelIndex()).GetBoundBox().m_vecMin.y) *
                            0.5f +
                        1.0f;
                    float NodesDist = CMaths::Sqrt((ThePaths.FindNodePointer(FromNode)->GetCoors().x -
                                                    ThePaths.FindNodePointer(ToNode)->GetCoors().x) *
                                                       (ThePaths.FindNodePointer(FromNode)->GetCoors().x -
                                                        ThePaths.FindNodePointer(ToNode)->GetCoors().x) +
                                                   (ThePaths.FindNodePointer(FromNode)->GetCoors().y -
                                                    ThePaths.FindNodePointer(ToNode)->GetCoors().y) *
                                                       (ThePaths.FindNodePointer(FromNode)->GetCoors().y -
                                                        ThePaths.FindNodePointer(ToNode)->GetCoors().y));
                    if (NodesDist * 0.5f < MinDistAwayFromNode)
                    {
                        Fraction = 0.5f;
                    }
                    else
                    {
                        Fraction = MAX(Fraction, MinDistAwayFromNode / NodesDist);
                        Fraction = MIN(Fraction, 1.0f - MinDistAwayFromNode / NodesDist);
                    }

                    if (FromNode < ToNode)
                    {
                        pNewVehicle->AutoPilot.InvertDirNewLink = -1;
                    }
                    else
                    {
                        pNewVehicle->AutoPilot.InvertDirNewLink = 1;
                    }

                    if (ThePaths.pNodes[FromNode.GetRegion()][FromNode.GetIndex()].NumberAdjNodes == 1)
                    {
                        delete pNewVehicle;
                        return;
                    }

                    RandomLink = pNewVehicle->AutoPilot.NewLink;
                    while (RandomLink == pNewVehicle->AutoPilot.NewLink)
                    {
                        RandomLinkIndex =
                            CGeneral::GetRandomNumber() % ThePaths.FindNodePointer(FromNode)->NumberAdjNodes;
                        RandomLink = ThePaths.pAdjacentLinks[FromNode.GetRegion()]
                                                            [ThePaths.FindNodePointer(FromNode)->IndexAdjacentNodes +
                                                             RandomLinkIndex];
                    }

                    pNewVehicle->AutoPilot.OldLink = RandomLink;

                    if (!ThePaths.IsRegionLoaded(RandomLink))
                    {
                        delete pNewVehicle;
                        return;
                    }

                    if (ThePaths
                            .pAdjacentNodes[FromNode.GetRegion()]
                                           [ThePaths.FindNodePointer(FromNode)->IndexAdjacentNodes + RandomLinkIndex] <
                        FromNode)
                    {
                        pNewVehicle->AutoPilot.InvertDirOldLink = -1;
                    }
                    else
                    {
                        pNewVehicle->AutoPilot.InvertDirOldLink = 1;
                    }

                    // point the car from the old node to the new one
                    Dir = ThePaths.FindNodePointer(ToNode)->GetCoors() - ThePaths.FindNodePointer(FromNode)->GetCoors();
                    Length2 = CMaths::Sqrt(Dir.x * Dir.x + Dir.y * Dir.y);
                    NewDirX = 1.0f;
                    NewDirY = Dir.y;
                    if (Length2 != 0.0f)
                    {
                        NewDirX = Dir.x / Length2;
                        NewDirY = Dir.y / Length2;
                    }
                    Dir.Normalise();

                    pNewVehicle->GetMatrix().GetForward().x = Dir.x;
                    pNewVehicle->GetMatrix().GetForward().y = Dir.y;
                    pNewVehicle->GetMatrix().GetForward().z = Dir.z;
                    pNewVehicle->GetMatrix().GetRight().x = NewDirY;
                    pNewVehicle->GetMatrix().GetRight().y = -NewDirX;
                    pNewVehicle->GetMatrix().GetRight().z = 0.0f;
                    pNewVehicle->GetMatrix().GetUp().x = 0.0f;
                    pNewVehicle->GetMatrix().GetUp().y = 0.0f;
                    pNewVehicle->GetMatrix().GetUp().z = 1.0f;

                    float DistNewLinkToOldNode, DistNewLinkToNewNode, FractionOfLinkBetweenNodes;
                    float OurDistToOldNode, DistOldLinkToOldNode, FractionBetweenLinks;

                    DistNewLinkToOldNode = (ThePaths.FindLinkPointer(pNewVehicle->AutoPilot.NewLink)->GetCoors() -
                                            ThePaths.FindNodePointer(pNewVehicle->AutoPilot.OldNode)->GetCoors())
                                               .Magnitude2D();
                    DistNewLinkToNewNode = (ThePaths.FindLinkPointer(pNewVehicle->AutoPilot.NewLink)->GetCoors() -
                                            ThePaths.FindNodePointer(pNewVehicle->AutoPilot.NewNode)->GetCoors())
                                               .Magnitude2D();
                    FractionOfLinkBetweenNodes = DistNewLinkToOldNode / (DistNewLinkToOldNode + DistNewLinkToNewNode);

                    if (Fraction < FractionOfLinkBetweenNodes)
                    {
                        // we're between the old link and the old node
                        // The link's distance first (line 1394 loads OldLink; OurDistToOldNode is on 1395).
                        DistOldLinkToOldNode = (ThePaths.FindLinkPointer(pNewVehicle->AutoPilot.OldLink)->GetCoors() -
                                                ThePaths.FindNodePointer(pNewVehicle->AutoPilot.OldNode)->GetCoors())
                                                   .Magnitude2D();
                        OurDistToOldNode =
                            (Result - ThePaths.FindNodePointer(pNewVehicle->AutoPilot.OldNode)->GetCoors())
                                .Magnitude2D();
                        FractionBetweenLinks =
                            (OurDistToOldNode + DistOldLinkToOldNode) / (DistNewLinkToOldNode + DistOldLinkToOldNode);
                    }
                    else
                    {
                        // we're past the new link: move on to the next one
                        PickNextNodeRandomly(pNewVehicle);
                        DistNewLinkToOldNode = (ThePaths.FindLinkPointer(pNewVehicle->AutoPilot.NewLink)->GetCoors() -
                                                ThePaths.FindNodePointer(pNewVehicle->AutoPilot.OldNode)->GetCoors())
                                                   .Magnitude2D();
                        DistOldLinkToOldNode = (ThePaths.FindLinkPointer(pNewVehicle->AutoPilot.OldLink)->GetCoors() -
                                                ThePaths.FindNodePointer(pNewVehicle->AutoPilot.OldNode)->GetCoors())
                                                   .Magnitude2D();
                        OurDistToOldNode =
                            (Result - ThePaths.FindNodePointer(pNewVehicle->AutoPilot.OldNode)->GetCoors())
                                .Magnitude2D();
                        FractionBetweenLinks =
                            (DistOldLinkToOldNode - OurDistToOldNode) / (DistNewLinkToOldNode + DistOldLinkToOldNode);
                    }
                    FractionBetweenLinks = MIN(MAX(FractionBetweenLinks, 0.0f), 1.0f);

                    OldDirX = DIRB_TO_FLT(ThePaths.FindLinkPointer(pNewVehicle->AutoPilot.OldLink)->DirXb) *
                              pNewVehicle->AutoPilot.InvertDirOldLink;
                    OldDirY = DIRB_TO_FLT(ThePaths.FindLinkPointer(pNewVehicle->AutoPilot.OldLink)->DirYb) *
                              pNewVehicle->AutoPilot.InvertDirOldLink;
                    NewDirX = DIRB_TO_FLT(ThePaths.FindLinkPointer(pNewVehicle->AutoPilot.NewLink)->DirXb) *
                              pNewVehicle->AutoPilot.InvertDirNewLink;
                    NewDirY = DIRB_TO_FLT(ThePaths.FindLinkPointer(pNewVehicle->AutoPilot.NewLink)->DirYb) *
                              pNewVehicle->AutoPilot.InvertDirNewLink;

                    OldLaneOffset = (pNewVehicle->AutoPilot.OldLane +
                                     ThePaths.FindLinkPointer(pNewVehicle->AutoPilot.OldLink)->OneWayLaneOffset()) *
                                    LANE_WIDTH;
                    NewLaneOffset = (pNewVehicle->AutoPilot.NewLane +
                                     ThePaths.FindLinkPointer(pNewVehicle->AutoPilot.NewLink)->OneWayLaneOffset()) *
                                    LANE_WIDTH;

                    if (pNewVehicle->GetVehicleType() == VEHICLE_TYPE_BMX)
                    {
                        OldLaneOffset += LANE_OFFSET_IN_LANES * LANE_WIDTH;
                        NewLaneOffset += LANE_OFFSET_IN_LANES * LANE_WIDTH;
                    }

                    pNewVehicle->AutoPilot.SpeedFromNodes =
                        ThePaths.FindNodePointer(pNewVehicle->AutoPilot.NewNode)->Speed;
                    pNewVehicle->AutoPilot.SpeedMultiplier =
                        FindSpeedMultiplierWithSpeedFromNodes(pNewVehicle->AutoPilot.SpeedFromNodes);
                    pNewVehicle->AutoPilot.ActualSpeed =
                        pNewVehicle->AutoPilot.SpeedMultiplier * pNewVehicle->AutoPilot.CruiseSpeed;

                    // The lane offsets multiply the directions (line 1431: `+` at column 124, `*` at 133, no spaces).
                    pNewVehicle->AutoPilot.TimeToGetToNextLink =
                        1000.0f / pNewVehicle->AutoPilot.ActualSpeed *
                        CCurves::CalcSpeedScaleFactor(
                            CVector(ThePaths.FindLinkPointer(pNewVehicle->AutoPilot.OldLink)->GetCoorsX() +
                                        OldDirY * OldLaneOffset,
                                    ThePaths.FindLinkPointer(pNewVehicle->AutoPilot.OldLink)->GetCoorsY() -
                                        OldDirX * OldLaneOffset,
                                    0.0f),
                            CVector(ThePaths.FindLinkPointer(pNewVehicle->AutoPilot.NewLink)->GetCoorsX() +
                                        NewDirY * NewLaneOffset,
                                    ThePaths.FindLinkPointer(pNewVehicle->AutoPilot.NewLink)->GetCoorsY() -
                                        NewDirX * NewLaneOffset,
                                    0.0f),
                            DIRB_TO_FLT(ThePaths.FindLinkPointer(pNewVehicle->AutoPilot.OldLink)->DirXb) *
                                pNewVehicle->AutoPilot.InvertDirOldLink,
                            DIRB_TO_FLT(ThePaths.FindLinkPointer(pNewVehicle->AutoPilot.OldLink)->DirYb) *
                                pNewVehicle->AutoPilot.InvertDirOldLink,
                            DIRB_TO_FLT(ThePaths.FindLinkPointer(pNewVehicle->AutoPilot.NewLink)->DirXb) *
                                pNewVehicle->AutoPilot.InvertDirNewLink,
                            DIRB_TO_FLT(ThePaths.FindLinkPointer(pNewVehicle->AutoPilot.NewLink)->DirYb) *
                                pNewVehicle->AutoPilot.InvertDirNewLink);

                    pNewVehicle->AutoPilot.TimeToLeaveLink =
                        CTimer::GetTimeInMilliseconds() -
                        FractionBetweenLinks * pNewVehicle->AutoPilot.TimeToGetToNextLink;

                    Interp = (CTimer::GetTimeInMilliseconds() - pNewVehicle->AutoPilot.TimeToLeaveLink) /
                             (float)pNewVehicle->AutoPilot.TimeToGetToNextLink;

                    CCurves::CalcCurvePoint(
                        CVector(ThePaths.FindLinkPointer(pNewVehicle->AutoPilot.OldLink)->GetCoorsX() +
                                    OldLaneOffset * OldDirY,
                                ThePaths.FindLinkPointer(pNewVehicle->AutoPilot.OldLink)->GetCoorsY() -
                                    OldLaneOffset * OldDirX,
                                0.0f),
                        CVector(ThePaths.FindLinkPointer(pNewVehicle->AutoPilot.NewLink)->GetCoorsX() +
                                    NewLaneOffset * NewDirY,
                                ThePaths.FindLinkPointer(pNewVehicle->AutoPilot.NewLink)->GetCoorsY() -
                                    NewLaneOffset * NewDirX,
                                0.0f),
                        CVector(OldDirX, OldDirY, 0.0f), CVector(NewDirX, NewDirY, 0.0f), Interp,
                        pNewVehicle->AutoPilot.TimeToGetToNextLink, Result, ResultSpeed);

                    // pull the car back a little towards the old node, at the height between the nodes
                    float PullBackDistance = 2.0f;
                    Diff =
                        ThePaths.FindNodePointer(FromNode)->GetCoors() - ThePaths.FindNodePointer(ToNode)->GetCoors();
                    SetCoors = Result + Diff * (PullBackDistance / Diff.Magnitude());
                    SetCoors.z = ThePaths.FindNodePointer(FromNode)->GetCoors().z * (1.0f - Fraction) +
                                 Fraction * ThePaths.FindNodePointer(ToNode)->GetCoors().z;

                    if (bIsBoat)
                    {
                        float WaterZ;
                        if (CWaterLevel::GetWaterLevel(SetCoors.x, SetCoors.y, SetCoors.z, &WaterZ, true, NULL))
                        {
                            ClosestZ = WaterZ;
                        }
                        else
                        {
                            delete pNewVehicle;
                            return;
                        }
                    }
                    else
                    {
                        ClosestZ = NO_GROUND_Z;
                        if (CWorld::ProcessVerticalLine(SetCoors, GROUND_PROBE_DIST, TestColPoint, TestEntity, true,
                                                        false, false, false, true, false, NULL))
                        {
                            ClosestZ = TestColPoint.m_vecPosition.z;
                        }
                        if (CWorld::ProcessVerticalLine(SetCoors, -GROUND_PROBE_DIST, TestColPoint, TestEntity, true,
                                                        false, false, false, true, false, NULL))
                        {
                            if (ABS(TestColPoint.m_vecPosition.z - SetCoors.z) < ABS(ClosestZ - SetCoors.z))
                            {
                                ClosestZ = TestColPoint.m_vecPosition.z;
                            }
                        }
                    }

                    if (ClosestZ == NO_GROUND_Z || ABS(ClosestZ - SetCoors.z) > MAX_GROUND_Z_CORRECTION)
                    {
                        delete pNewVehicle;
                        return;
                    }

                    if (CModelInfo::IsBoatModel(pNewVehicle->GetModelIndex()))
                    {
                        SetCoors.z = ClosestZ;
                        pNewVehicle->ExtendedRemovalRange = 255;
                    }
                    else
                    {
                        SetCoors.z = ClosestZ + pNewVehicle->GetHeightAboveRoad();
                    }

                    pNewVehicle->SetPosition(SetCoors);
                    pNewVehicle->SetMoveSpeed(CVector(0.0f, 0.0f, 0.0f));

                    RelSpeed = ResultSpeed / 60.0f - PlayerSpeed;
                    RelCoors = Result - PlayerPos;

                    switch (CarRating)
                    {
                    case CARRATING_COPS:
                        if (pNewVehicle->AutoPilot.Mission == CAutoPilot::MISSION_CRUISE)
                            pNewVehicle->SetStatus(STATUS_SIMPLE);
                        else
                            pNewVehicle->SetStatus(STATUS_PHYSICS);
                        break;
                    case CARRATING_POLICEBOAT:
                        pNewVehicle->SetStatus(STATUS_PHYSICS);
                        break;
                    default:
                        if (bIsBoat)
                        {
                            pNewVehicle->SetStatus(STATUS_PHYSICS);
                        }
                        else if (pNewVehicle->GetStatus() != STATUS_PHYSICS)
                        {
                            pNewVehicle->SetStatus(STATUS_SIMPLE);
                        }
                        break;
                    }

                    CVisibilityPlugins::SetClumpAlpha((RpClump *)pNewVehicle->GetRwObject(), 0);

                    if (CCheat::IsCheatActive(CCheat::FUNHOUSE_CHEAT) &&
                        pNewVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR)
                    {
                        pNewVehicle->AddVehicleUpgrade(MI_HYDRAULICS);
                    }

                    if (pNewVehicle->GetIsOnScreen() == true)
                    {
                        // on screen: only far away (in the fog) and not too close to the camera
                        Dist = (PlayerPos - pNewVehicle->GetPosition()).Magnitude2D();
                        // Three tests, each deleting (lines 1606/1607, 1612 and 1619: the `||` with bTopDown ends
                        // its own condition, compared with 1 on arm64).
                        // clang-format off
                        if (Dist > (CMaths::Max(CAR_REMOVAL_DIST, (float)pNewVehicle->ExtendedRemovalRange) * TheCamera.GenerationDistMultiplier) ||
                            !(Dist >= TheCamera.GenerationDistMultiplier * CAR_CREATION_MIN_DIST_ON_SCREEN))
                        {
                            delete pNewVehicle;
                            return;
                        }
                        // clang-format on
                        if (!((TheCamera.GetPosition() - pNewVehicle->GetPosition()).Magnitude2D() >=
                              TheCamera.GenerationDistMultiplier * CAR_CREATION_MIN_CAMERA_DIST_ON_SCREEN) ||
                            bTopDown)
                        {
                            delete pNewVehicle;
                            return;
                        }
                        if (pNewVehicle->GetModelIndex() == MODEL_MARQUIS)
                        {
                            delete pNewVehicle;
                            return;
                        }
                    }
                    else
                    {
                        Dist = (PlayerPos - pNewVehicle->GetPosition()).Magnitude2D();
                        if (Dist > CMaths::Max(pNewVehicle->ExtendedRemovalRange, CAR_REMOVAL_DIST) / CAR_REMOVAL_DIST *
                                       CAR_REMOVAL_DIST_SMALL &&
                            !bTopDown)
                        {
                            delete pNewVehicle;
                            return;
                        }
                    }

                    CWorld::FindObjectsKindaColliding(
                        pNewVehicle->GetPosition(),
                        CModelInfo::GetColModel(pNewVehicle->GetModelIndex()).GetBoundSphere().m_fRadius, true, &Num, 2,
                        NULL, false, true, true, false, false);
                    if (Num != 0 || RelSpeed.x * RelCoors.x + RelSpeed.y * RelCoors.y >= 0.0f)
                    {
                        delete pNewVehicle;
                        return;
                    }

                    ((CVehicleModelInfo *)CModelInfo::GetModelInfo(pNewVehicle->GetModelIndex()))
                        ->ChooseVehicleColour(pNewVehicle->m_colour1, pNewVehicle->m_colour2, pNewVehicle->m_colour3,
                                              pNewVehicle->m_colour4, 1);

                    CWorld::Add(pNewVehicle);

                    // tractors, combines and BMXs are slow
                    if (pNewVehicle->GetModelIndex() == MODEL_TRACTOR ||
                        pNewVehicle->GetModelIndex() == MODEL_COMBINE ||
                        pNewVehicle->GetVehicleType() == VEHICLE_TYPE_BMX)
                    {
                        pNewVehicle->AutoPilot.CruiseSpeed = pNewVehicle->AutoPilot.CruiseSpeed / 3;
                    }

                    if (CGameLogic::LaRiotsActiveHere() == true)
                    {
                        pNewVehicle->m_nHealth = CGeneral::GetRandomNumber() % 1000;
                    }

                    if (CarRating == CARRATING_COPS)
                    {
                        LastTimeLawEnforcerCreated = CTimer::GetTimeInMilliseconds();
                    }

                    if (pNewVehicle->GetModelIndex() == MODEL_CADDY)
                    {
                        pNewVehicle->SetStatus(STATUS_PHYSICS);  // first: the inlined call's line comes before
                        pNewVehicle->AutoPilot.DrivingMode = CAutoPilot::DRIVINGMODE_AVOIDCARS;
                    }

                    if (pNewVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR)
                    {
                        switch (CarRating)
                        {
                        case CARRATING_NORMAL:
                        case CARRATING_WORKER:
                        case CARRATING_BIG:
                        case CARRATING_TAXI:
                        case CARRATING_COPS:
                            if (CGeneral::GetRandomNumberInRange(0, 20) == 0)
                            {
                                ((CAutomobile *)pNewVehicle)->SetRandomDamage(false);
                            }
                            break;
                        case CARRATING_POORFAMILY:
                        case CARRATING_GANG1:
                        case CARRATING_GANG1 + 1:
                        case CARRATING_GANG1 + 2:
                        case CARRATING_GANG1 + 3:
                        case CARRATING_GANG1 + 4:
                        case CARRATING_GANG1 + 5:
                        case CARRATING_GANG1 + 6:
                        case CARRATING_GANG1 + 7:
                        case CARRATING_GANG1 + 8:
                        case CARRATING_GANG10:
                            if (CGeneral::GetRandomNumberInRange(0, 8) == 0)
                            {
                                ((CAutomobile *)pNewVehicle)->SetRandomDamage(true);
                            }
                            break;
                        }
                    }

                    if (pNewVehicle->GetVehicleType() == VEHICLE_TYPE_BIKE &&
                        pNewVehicle->AutoPilot.DrivingMode == CAutoPilot::DRIVINGMODE_STOPFORCARS)
                    {
                        pNewVehicle->SetStatus(STATUS_PHYSICS);  // first: the inlined call's line comes before
                        pNewVehicle->AutoPilot.DrivingMode = CAutoPilot::DRIVINGMODE_AVOIDCARS_STOPFORPEDS_OBEYLIGHTS;
                    }

                    {
                        bool bPoliceChaseCreated = false;

                        if (!bIsBoat && CarRating != CARRATING_COPS &&
                            FindPlayerPed(-1)->GetWantedLevel() == WANTED_CLEAN &&
                            !((!CCheat::IsCheatActive(CCheat::MADDRIVERS_CHEAT) &&
                               TimeNextMadDriverChaseCreated > 0.0f) ||
                              bNoPoliceChasing))
                        {
                            bPoliceChaseCreated = CreatePoliceChase(pNewVehicle, CarRating, FromNode);
                            if (bPoliceChaseCreated == true)
                            {
                                TimeNextMadDriverChaseCreated =
                                    CGameLogic::LaRiotsActiveHere()
                                        ? CGeneral::GetRandomNumberInRange(MAD_DRIVER_CHASE_DELAY_RIOT_MIN,
                                                                           MAD_DRIVER_CHASE_DELAY_RIOT_MAX)
                                        : CGeneral::GetRandomNumberInRange(MAD_DRIVER_CHASE_DELAY_MIN,
                                                                           MAD_DRIVER_CHASE_DELAY_MAX);
                            }
                        }

                        if (!bPoliceChaseCreated)
                        {
                            if (bMadDriver == true)
                            {
                                if ((pNewVehicle->GetModelIndex() == MODEL_PCJ600 ||
                                     pNewVehicle->GetModelIndex() == MODEL_FREEWAY ||
                                     pNewVehicle->GetModelIndex() == MODEL_FCR900 ||
                                     pNewVehicle->GetModelIndex() == MODEL_NRG500 ||
                                     pNewVehicle->GetModelIndex() == MODEL_BF400 ||
                                     pNewVehicle->GetModelIndex() == MODEL_WAYFARER) &&  // the bikes ride in convoys
                                    !gbLARiots &&
                                    CGeneral::GetRandomNumberInRange(0, 7) == 0 &&
                                    CreateConvoy(pNewVehicle, CarRating) == true)
                                {
                                    SetUpDriverAndPassengersForVehicle(pNewVehicle, CarRating, 1, true, false, 99);
                                }
                                else
                                {
                                    SetUpDriverAndPassengersForVehicle(pNewVehicle, CarRating, 1, true, false, 99);

                                    pNewVehicle->SetStatus(STATUS_PHYSICS);  // lines 1798-1800
                                    pNewVehicle->AutoPilot.DrivingMode = CAutoPilot::DRIVINGMODE_AVOIDCARS;
                                    pNewVehicle->AutoPilot.CruiseSpeed += 10;

                                    pNewVehicle->SetMoveSpeed(pNewVehicle->GetForward() *
                                                              pNewVehicle->AutoPilot.CruiseSpeed * 0.02f);

                                    if (CGameLogic::LaRiotsActiveHere() ||
                                        CCheat::IsCheatActive(CCheat::MADDRIVERS_CHEAT))
                                    {
                                        if (pNewVehicle->pDriver)
                                            pNewVehicle->pDriver->m_nPedFlags.bWantedByPolice = true;
                                    }
                                    pNewVehicle->m_nVehicleFlags.bMadDriver = true;
                                }
                            }
                            else if (CarRating == CARRATING_POLICEBOAT || CarRating == CARRATING_COPS)
                            {
                                CCarAI::AddPoliceCarOccupants(pNewVehicle, false);
                            }
                            else
                            {
                                bCarIsBeingCreated = true;
                                SetUpDriverAndPassengersForVehicle(pNewVehicle, CarRating, 0, false, false, 99);
                                bCarIsBeingCreated = false;
                            }
                        }
                    }

                    if (CarRating == CARRATING_POLICEBOAT || CarRating == CARRATING_COPS)
                    {
                        pNewVehicle->ChangeLawEnforcerState(true);
                    }

                    CStreaming::PossiblyStreamCarOutAfterCreation(pNewVehicle->GetModelIndex());
                    ((CVehicleModelInfo *)CModelInfo::GetModelInfo(pNewVehicle->GetModelIndex()))
                        ->IncreaseNumTimesUsed();
                }
            }
        }
    }
}

void CCarCtrl::SetUpDriverAndPassengersForVehicle(CVehicle *pNewVehicle, Int32 CarRating, Int32 MinPassengers,
                                                  bool bMustBeMale, bool bCriminal, Int32 MaxPassengers)
{
    pNewVehicle->SetUpDriver(CarRating, bMustBeMale, bCriminal);

    if (CarRating >= CARRATING_GANG1 && CarRating <= CARRATING_GANG10)
    {
        if (CGeneral::GetRandomTrueFalse())
        {
            pNewVehicle->pDriver->GiveObjectToPedToHold(MI_GANG_SMOKE, true);
        }
    }

    const int nMaxPassengers = MIN(pNewVehicle->m_nMaxPassengers, MaxPassengers);

    int iRandom;
    int nPassengers = MinPassengers;
    for (iRandom = MinPassengers; iRandom < nMaxPassengers; iRandom++)
    {
        const float f = CGeneral::GetRandomNumberInRange(0.0f, 1.0f);
        if (f < 0.125f)
        {
            nPassengers++;
        }
    }
    nPassengers = MIN(nPassengers, nMaxPassengers);

    const int iModelID = pNewVehicle->GetModelIndex();
    if (CModelInfo::IsCarModel(iModelID))
    {
        const int iVanAnimBlockIndex = CAnimManager::GetAnimationBlockIndex("van");
        CVehicleModelInfo *pVehicleModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(iModelID);
        const u_native iAnimBlockIndex = pVehicleModelInfo->GetAnimFileIndex();
        if (iAnimBlockIndex == iVanAnimBlockIndex)
        {
            nPassengers = MIN(nPassengers, 1);
        }
    }

    int k;
    for (k = 0; k < nPassengers; k++)
    {
        CPed *pNewPassenger = pNewVehicle->SetupPassenger(k, CarRating, bMustBeMale, bCriminal);
        if (pNewPassenger)
        {
            pNewPassenger->UpdateStatEnteringVehicle();

            if (CarRating >= CARRATING_GANG1 && CarRating <= CARRATING_GANG10)
            {
                if (CGeneral::GetRandomTrueFalse())
                {
                    pNewPassenger->GiveObjectToPedToHold(MI_GANG_SMOKE, true);
                }
            }
        }
    }
}

CVehicle *CCarCtrl::CreateCarForScript(Int32 ModelIndex, CVector vecPosition, Bool8 bAddToMissionCleanup)
{
    CBoat *pNewBoat;
    CVehicle *pNewVehicle;
    Int32 VehicleIndex;

    if (CModelInfo::IsBoatModel(ModelIndex))
    {
        pNewBoat = new CBoat(ModelIndex, MISSION_VEHICLE);

        if (vecPosition.z <= FIND_GROUND_Z_BELOW)
        {
            vecPosition.z = CWorld::FindGroundZForCoord(vecPosition.x, vecPosition.y);
        }

        vecPosition.z += pNewBoat->GetDistanceFromCentreOfMassToBaseOfModel();

        pNewBoat->SetPosition(vecPosition);

        CTheScripts::ClearSpaceForMissionEntity(vecPosition, pNewBoat);

        pNewBoat->SetStatus(STATUS_ABANDONED);
        pNewBoat->m_nVehicleFlags.bIsLocked = true;
        pNewBoat->m_nVehicleFlags.bEngineOn = false;
        JoinCarWithRoadSystem(pNewBoat);
        pNewBoat->AutoPilot.Mission = CAutoPilot::MISSION_NONE;
        pNewBoat->AutoPilot.TempAction = CAutoPilot::TEMPACT_NONE;
        pNewBoat->AutoPilot.CruiseSpeed = pNewBoat->AutoPilot.ActualSpeed = 20;

        if (bAddToMissionCleanup)
        {
            pNewBoat->m_nFlags.bIsStaticWaitingForCollision = true;
        }

        pNewBoat->AutoPilot.bWaitForValidNodes = true;

        CWorld::Add(pNewBoat);

        if (bAddToMissionCleanup)
        {
            VehicleIndex = CPools::GetVehiclePool().GetIndex(pNewBoat);
            CTheScripts::MissionCleanUp.AddEntityToList(VehicleIndex, CLEANUP_CAR);
        }

        return pNewBoat;
    }
    else
    {
        pNewVehicle = GetNewVehicleDependingOnCarModel(ModelIndex, MISSION_VEHICLE);

        if (vecPosition.z <= FIND_GROUND_Z_BELOW)
        {
            vecPosition.z = CWorld::FindGroundZForCoord(vecPosition.x, vecPosition.y);
        }

        vecPosition.z += pNewVehicle->GetDistanceFromCentreOfMassToBaseOfModel();

        pNewVehicle->SetPosition(vecPosition);

        if (!bAddToMissionCleanup)
        {
            switch (pNewVehicle->GetBaseVehicleType())
            {
            case VEHICLE_TYPE_CAR:
                ((CAutomobile *)pNewVehicle)->PlaceOnRoadProperly();
                break;
            case VEHICLE_TYPE_BIKE:
                ((CBike *)pNewVehicle)->PlaceOnRoadProperly();
                break;
            default:
                break;
            }
        }

        if (pNewVehicle->GetBaseVehicleType() == VEHICLE_TYPE_TRAIN)
        {
            ((CTrain *)pNewVehicle)->m_nTrainFlags.bDerailed = true;
        }

        CTheScripts::ClearSpaceForMissionEntity(vecPosition, pNewVehicle);

        pNewVehicle->SetStatus(STATUS_ABANDONED);
        pNewVehicle->m_nVehicleFlags.bIsLocked = true;
        JoinCarWithRoadSystem(pNewVehicle);

        pNewVehicle->AutoPilot.TempAction = CAutoPilot::TEMPACT_NONE;
        pNewVehicle->AutoPilot.DrivingMode = CAutoPilot::DRIVINGMODE_STOPFORCARS;
        pNewVehicle->AutoPilot.CruiseSpeed = pNewVehicle->AutoPilot.ActualSpeed = 13;
        pNewVehicle->AutoPilot.Mission = CAutoPilot::MISSION_NONE;
        pNewVehicle->AutoPilot.OldLane = pNewVehicle->AutoPilot.NewLane = 0;

        pNewVehicle->m_nVehicleFlags.bEngineOn = false;
        pNewVehicle->m_nVehicleFlags.bHasBeenOwnedByPlayer = true;

        if (bAddToMissionCleanup)
        {
            pNewVehicle->m_nFlags.bIsStaticWaitingForCollision = true;
        }

        CWorld::Add(pNewVehicle);

        if (bAddToMissionCleanup)
        {
            VehicleIndex = CPools::GetVehiclePool().GetIndex(pNewVehicle);
            CTheScripts::MissionCleanUp.AddEntityToList(VehicleIndex, CLEANUP_CAR);
        }

        if (pNewVehicle->GetVehicleType() != VEHICLE_TYPE_HELI && pNewVehicle->GetVehicleType() != VEHICLE_TYPE_PLANE &&
            pNewVehicle->GetVehicleType() != VEHICLE_TYPE_TRAIN)
        {
            pNewVehicle->AutoPilot.bWaitForValidNodes = true;
        }

        return pNewVehicle;
    }
}

// The trailer has a case of its own with its own CAutomobile call: the original's CAutomobile call has no line-table
// row (a line-0 run from the switch's compares to its branch), which is what branch folding leaves when it merges two
// identical call blocks, and the switch's four separate successors give register allocation the block frequencies
// that reload bClearCarOrientation at the Teleport call (with CAR and TRAILER sharing one block it stays in r10 from
// the bAddOffset test, 288 bytes). The rows put the bike call 7 lines below the switch and ClearSpaceForMissionEntity
// 15: CAR, BIKE, TRAILER with a blank line between the cases and no default fits; CAR, TRAILER, BIKE compiles alike.
void CCarCtrl::SetCoordsOfScriptCar(CVehicle *pVehicle, float NewX, float NewY, float NewZ, Bool8 bClearCarOrientation,
                                    Bool8 bAddOffset)
{
    Int32 VehicleIndex = CPools::GetVehiclePool().GetIndex(pVehicle);

    if (NewZ <= FIND_GROUND_Z_BELOW)
    {
        NewZ = CWorld::FindGroundZForCoord(NewX, NewY);
    }

    if (bAddOffset)
    {
        NewZ += pVehicle->GetDistanceFromCentreOfMassToBaseOfModel();
    }

    pVehicle->SetIsStatic(false);

    CTheScripts::StuckCars.ClearStuckFlagForCar(VehicleIndex);

    if (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
    {
        pVehicle->Teleport(CVector(NewX, NewY, NewZ), bClearCarOrientation);

        CTheScripts::ClearSpaceForMissionEntity(CVector(NewX, NewY, NewZ), pVehicle);
    }
    else
    {
        pVehicle->Teleport(CVector(NewX, NewY, NewZ), bClearCarOrientation);

        switch (pVehicle->GetBaseVehicleType())
        {
        case VEHICLE_TYPE_CAR:
            ((CAutomobile *)pVehicle)->PlaceOnRoadProperly();
            break;

        case VEHICLE_TYPE_BIKE:
            ((CBike *)pVehicle)->PlaceOnRoadProperly();
            break;

        case VEHICLE_TYPE_TRAILER:
            ((CAutomobile *)pVehicle)->PlaceOnRoadProperly();
            break;
        }

        CTheScripts::ClearSpaceForMissionEntity(CVector(NewX, NewY, NewZ), pVehicle);

        JoinCarWithRoadAccordingToMission(pVehicle);
    }
    pVehicle->AutoPilot.TempAction = CAutoPilot::TEMPACT_NONE;
}

// The line table's columns give the conditions' shapes: the random number is compared first, with the population
// counts cast with float(...) (`/` and `&&`/`||` columns), the cops' test is negated around the return (its
// `*CarRating = CARRATING_COPS` is one tab deeper) and the gang branch falls out of the if chain to the final `return -1` (no line
// for a return after its retry loop): that leaves the cleanup-destination switch the original keeps in the retry loop.
int32 CCarCtrl::ChooseModel(int32 *CarRating)
{
    Int32 MI, Tries;

    Int32 Total = CPopCycle::m_NumDealers_Cars + CPopCycle::m_NumGangs_Cars + CPopCycle::m_NumCops_Cars +
                  CPopCycle::m_NumOther_Cars;
    if (Total < 1)
    {
        return -1;
    }

    if (CCheat::IsCheatActive(CCheat::WASTELAND_CHEAT))
    {
        if (CGeneral::GetRandomNumberInRange(0, 100))
        {
            return -1;
        }
    }

    float Random = CGeneral::GetRandomNumberInRange(0.0f, 1.0f);

    if (Random < float(CPopCycle::m_NumDealers_Cars) / Total && !CCheat::IsCheatActive(CCheat::GANGLAND_CHEAT))
    {
        // The dealers' cars
        *CarRating = CARRATING_DEALERS;
        MI = CPopulation::GetCarGroupCar(28, 0);
        if (CStreaming::HasModelLoaded(MI))
            return MI;
        return -1;
    }
    else if (Random < float(CPopCycle::m_NumDealers_Cars + CPopCycle::m_NumGangs_Cars) / Total ||
             CCheat::IsCheatActive(CCheat::GANGLAND_CHEAT))
    {
        // The gangs' cars
        if (CPopulation::m_bDontCreateRandomGangMembers)
        {
            return -1;
        }

        Int32 TotalGangStrength, Gang;
        TotalGangStrength = 0;
        for (Int32 C = 0; C < 10; C++)
        {
            TotalGangStrength += CPopCycle::m_pCurrZoneInfo->aGangStrengths[C];
        }
        if (TotalGangStrength < 1)
        {
            return -1;
        }

        Int32 RandomG = CGeneral::GetRandomNumberInRange(0, TotalGangStrength);
        Gang = 0;
        while (CPopCycle::m_pCurrZoneInfo->aGangStrengths[Gang] < RandomG)
        {
            RandomG -= CPopCycle::m_pCurrZoneInfo->aGangStrengths[Gang];
            Gang++;
        }

        if (CCheat::IsCheatActive(CCheat::GANGLAND_CHEAT))
        {
            Gang = CGeneral::GetRandomNumberInRange(0, 9);
        }

        *CarRating = Gang + CARRATING_GANG1;

        if (CPopulation::PickGangCar(Gang) < 0)
        {
            return -1;
        }

        Tries = 0;
        while (Tries < 10)
        {
            while (TRUE)
            {
                Int32 R = CGeneral::GetRandomNumberInRange(0, 23);
                if (!CPopulation::GetCarGroupCarIsEmpty(Gang + POPCYCLE_TYPEGROUPS, R))
                {
                    MI = CPopulation::GetCarGroupCar(Gang + POPCYCLE_TYPEGROUPS, R);
                    if (CStreaming::HasModelLoaded(MI))
                        return MI;
                    break;
                }
            }
            Tries++;
        }
    }
    else if (Random <
             float(CPopCycle::m_NumDealers_Cars + CPopCycle::m_NumGangs_Cars + CPopCycle::m_NumCops_Cars) / Total)
    {
        // The cops' cars
        if (!CGangWars::GangWarFightingGoingOn() && !CPopulation::m_bDontCreateRandomCops)
        {
            *CarRating = CARRATING_COPS;
            return ChoosePoliceCarModel(false);
        }
    }
    else
    {
        *CarRating = CARRATING_NORMAL;

        if (CTheScripts::ForceRandomCarModel != -1)
        {
            return CTheScripts::ForceRandomCarModel;
        }

        return CPopulation::m_AppropriateLoadedCars.PickRandomCar(true, false);
    }

    return -1;
}

int32 CCarCtrl::ChooseCarModelToLoad(int32 CarGroup)
{
    for (Int32 C = 0; C < 16; C++)
    {
        int32 index = CGeneral::GetRandomNumberInRange(0, CPopulation::GetNumCarsInGroup(CarGroup));

        Int32 MI = CPopulation::GetCarGroupCar(CarGroup, index);
        if (!CStreaming::HasModelLoaded(MI))
        {
            return MI;
        }
    }
    return -1;
}

int32 CCarCtrl::ChooseBoatModel()
{
    return CPopulation::m_LoadedBoats.PickLeastUsedModel(1);
}

int32 CCarCtrl::ChoosePoliceCarModel(Bool bNoBikes)
{
    if (FindPlayerWanted(-1)->AreSwatRequired() && CStreaming::HasModelLoaded(MODEL_ENFORCER) &&
        CStreaming::HasModelLoaded(MODEL_SWAT))
    {
        if (CGeneral::GetRandomNumberInRange(0, 3) == 2)
        {
            return MODEL_ENFORCER;
        }
    }
    else if (FindPlayerWanted(-1)->AreFbiRequired() && CStreaming::HasModelLoaded(MODEL_FBIRANCH) &&
             CStreaming::HasModelLoaded(MODEL_FBI))
    {
        return MODEL_FBIRANCH;
    }
    else if (FindPlayerWanted(-1)->AreArmyRequired() && CStreaming::HasModelLoaded(MODEL_RHINO) &&
             CStreaming::HasModelLoaded(MODEL_BARRACKS) && CStreaming::HasModelLoaded(MODEL_ARMY))
    {
        if (CGeneral::GetRandomTrueFalse())
            return MODEL_BARRACKS;
        return MODEL_RHINO;
    }

    return CStreaming::GetDefaultCopCarModel(bNoBikes);
}

int32 CCarCtrl::ChooseGangCarModel(int32 gang)
{
    return CPopulation::PickGangCar(gang);
}

void CCarCtrl::RemoveDistantCars()
{
    CVehiclePool &pool = CPools::GetVehiclePool();
    CVehicle *pVehicle;
    int32 i;

    for (i = pool.GetSize(); i--;)
    {
        pVehicle = pool.GetSlot(i);
        if (pVehicle)
        {
            PossiblyRemoveVehicle(pVehicle);
            if (pVehicle->m_nVehicleFlags.bCreateRoadBlockPeds)
            {
                CVector vecCentre = FindPlayerCentreOfWorld(CWorld::PlayerInFocus);
                if (CMaths::Sqrt((pVehicle->GetPosition().x - vecCentre.x) * (pVehicle->GetPosition().x - vecCentre.x) +
                                 (pVehicle->GetPosition().y - vecCentre.y) *
                                     (pVehicle->GetPosition().y - vecCentre.y)) < 75.5f)
                {
                    if (pVehicle->IsLawEnforcementVehicle())
                    {
                        CRoadBlocks::GenerateRoadBlockPedsForCar(pVehicle, pVehicle->PedsPositionForRoadBlock,
                                                                 PEDTYPE_COP);
                    }
                    else
                    {
                        CRoadBlocks::GenerateRoadBlockPedsForCar(pVehicle, pVehicle->PedsPositionForRoadBlock,
                                                                 PEDTYPE_GANG1);
                    }

                    pVehicle->m_nVehicleFlags.bCreateRoadBlockPeds = false;
                }
            }
        }
    }
}

void CCarCtrl::RemoveCarsIfThePoolGetsFull()
{
    if ((CTimer::m_FrameCounter & 7) == 3)
    {
        CVehiclePool &pool = CPools::GetVehiclePool();

        if (pool.GetNoOfFreeSpaces() < 8)
        {
            int32 i;
            CVehicle *pVehicle;
            float NearestDist = 10000000.0f, Dist;
            CVehicle *pNearestVehicle = NULL;

            for (i = pool.GetSize(); i--;)
            {
                pVehicle = pool.GetSlot(i);
                if (pVehicle)
                {
                    if (!IsThisVehicleInteresting(pVehicle) && !pVehicle->m_nVehicleFlags.bIsLocked &&
                        pVehicle->CanBeDeleted() && !CCranes::IsThisCarBeingTargettedByAnyCrane(pVehicle))
                    {
                        Dist = (TheCamera.GetPosition() - pVehicle->GetPosition()).Magnitude();
                        if (Dist < NearestDist)
                        {
                            NearestDist = Dist;
                            pNearestVehicle = pVehicle;
                        }
                    }
                }
            }

            if (pNearestVehicle)
            {
                CWorld::Remove(pNearestVehicle);
                delete pNearestVehicle;
            }
        }
    }
}

// Removes a car the player no longer needs: one that has faded out, one beyond the removal range (wide while it
// could be seen, 45 m otherwise; an interesting car is only frozen, one on screen fades out first), a simple car
// lying on its side, a stuck plane or heli, a car stuck in traffic for 5 seconds out of sight, and a wreck a minute
// after it blew up. Cars in a hideout garage stay.
void CCarCtrl::PossiblyRemoveVehicle(CVehicle *pVehicle)
{
    CVector Player, TempVec;
    float VehicleBoxDeleteSize;
    float DiffX, DiffY, Dist;

    if (pVehicle->m_nNumGettingIn)
    {
        return;
    }

    if (pVehicle->m_nVehicleFlags.bPartOfConvoy && pVehicle->AutoPilot.pTargetEntity)
    {
        return;
    }

    if (!pVehicle->m_nVehicleFlags.bIsLocked && pVehicle->CanBeDeleted() &&
        !CCranes::IsThisCarBeingTargettedByAnyCrane(pVehicle))
    {
        if (pVehicle->m_nVehicleFlags.bFadeOut &&
            CVisibilityPlugins::GetClumpAlpha((RpClump *)pVehicle->GetRwObject()) == 0)
        {
            CWorld::Remove(pVehicle);
            delete pVehicle;
            return;
        }

        Player = FindPlayerCentreOfWorld(CWorld::PlayerInFocus);

        DiffX = pVehicle->GetPosition().x - Player.x;
        DiffY = pVehicle->GetPosition().y - Player.y;
        Dist = CMaths::Sqrt(DiffX * DiffX + DiffY * DiffY);
        if (pVehicle->GetIsOnScreen() || TheCamera.Cams[TheCamera.ActiveCam].LookingLeft ||
            TheCamera.Cams[TheCamera.ActiveCam].LookingRight || TheCamera.Cams[TheCamera.ActiveCam].LookingBehind ||
            TheCamera.GetLookDirection() == LOOKING_BEHIND || pVehicle->GetVehicleCreatedBy() == PARKED_VEHICLE ||
            pVehicle->GetModelIndex() == MODEL_FIRETRUK /* fire truck */ ||
            pVehicle->GetModelIndex() == MODEL_AMBULAN /* ambulance */ || pVehicle->GetIsLawEnforcer() ||
            pVehicle->m_nVehicleFlags.bIsCarParkVehicle ||
            CTimer::GetTimeInMilliseconds() < pVehicle->DontUseSmallerRemovalRange ||
            pVehicle->m_nVehicleFlags.bNeverUseSmallerRemovalRange)
        {
            VehicleBoxDeleteSize = CAR_REMOVAL_DIST * TheCamera.GenerationDistMultiplier;
        }
        else
        {
            VehicleBoxDeleteSize = CAR_REMOVAL_DIST_SMALL;
        }

        if (TheCamera.GetMatrix().GetForward().z < TOPDOWN_CAMERA_FORWARD_Z)
        {
            VehicleBoxDeleteSize = CAR_REMOVAL_DIST_TOPDOWN;
        }

        VehicleBoxDeleteSize *= CMaths::Max(pVehicle->ExtendedRemovalRange, CAR_REMOVAL_DIST) / CAR_REMOVAL_DIST;

        if (Dist > VehicleBoxDeleteSize &&
            pVehicle->AutoPilot.Mission != CAutoPilot::MISSION_PLANE_ATTACK_PLAYER_POLICE)
        {
            TempVec = pVehicle->GetPosition();
            if (!CGarages::IsPointWithinHideOutGarage(TempVec))
            {
                if (IsThisVehicleInteresting(pVehicle))
                {
                    pVehicle->m_nNoOfStaticFrames = 10;
                }
                else if (pVehicle->GetIsOnScreen() == true)
                {
                    pVehicle->m_nVehicleFlags.bFadeOut = true;
                }
                else
                {
                    CWorld::Remove(pVehicle);
                    delete pVehicle;
                }
                return;
            }
        }

        if (pVehicle->GetStatus() == STATUS_SIMPLE)
        {
            if (ABS(pVehicle->GetMatrix().GetUp().z) < 0.74f)
            {
                CWorld::Remove(pVehicle);
                delete pVehicle;
                return;
            }
        }

        if (pVehicle->GetStatus() == STATUS_WRECKED || pVehicle->GetStatus() == STATUS_PHYSICS)
        {
            if (pVehicle->GetVehicleType() == VEHICLE_TYPE_HELI || pVehicle->GetVehicleType() == VEHICLE_TYPE_PLANE)
            {
                if (pVehicle->GetIsStuck())
                {
                    CWorld::Remove(pVehicle);
                    delete pVehicle;
                    CDebug::DebugLog("Removed random plane/heli that was stuck in map\n");
                    return;
                }
            }
        }
    }

    if (pVehicle->GetVehicleType() != VEHICLE_TYPE_HELI && pVehicle->GetVehicleType() != VEHICLE_TYPE_PLANE)
    {
        if (pVehicle->AutoPilot.TempAction != CAutoPilot::TEMPACT_STUCKINTRAFFIC &&
            (pVehicle->GetStatus() == STATUS_SIMPLE ||
             (pVehicle->GetStatus() == STATUS_PHYSICS &&
              (pVehicle->AutoPilot.DrivingMode == CAutoPilot::DRIVINGMODE_STOPFORCARS ||
               pVehicle->AutoPilot.DrivingMode == CAutoPilot::DRIVINGMODE_STOPFORCARS_IGNORELIGHTS))) &&
            CTimer::GetTimeInMilliseconds() - pVehicle->AutoPilot.LastTimeMoving > STOPPED_CAR_REMOVAL_TIME_MS &&
            !pVehicle->DontUseSmallerRemovalRange &&
            CTimer::GetTimeInMilliseconds() > pVehicle->DontUseSmallerRemovalRange && !pVehicle->GetIsOnScreen() &&
            (pVehicle->GetPosition() - Player).Magnitude2D() > 22.0f && !IsThisVehicleInteresting(pVehicle) &&
            !pVehicle->m_nVehicleFlags.bIsLocked && pVehicle->CanBeDeleted() &&
            !CTrafficLights::ShouldCarStopForLight(pVehicle, true) && !CTrafficLights::ShouldCarStopForBridge(pVehicle))
        {
            TempVec = pVehicle->GetPosition();
            if (!CGarages::IsPointWithinHideOutGarage(TempVec))
            {
                CWorld::Remove(pVehicle);
                delete pVehicle;
                return;
            }
        }
    }

    if (pVehicle->GetStatus() == STATUS_WRECKED && pVehicle->m_nTimeOfDeath &&
        CTimer::GetTimeInMilliseconds() > pVehicle->m_nTimeOfDeath + WRECK_REMOVAL_TIME_MS &&
        CTimer::GetTimeInMilliseconds() > pVehicle->DontUseSmallerRemovalRange && !pVehicle->GetIsOnScreen() &&
        (pVehicle->GetPosition() - Player).MagnitudeSqr() > 6.5f * 6.5f)
    {
        TempVec = pVehicle->GetPosition();
        if (!CGarages::IsPointWithinHideOutGarage(TempVec))
        {
            CWorld::Remove(pVehicle);
            delete pVehicle;
            return;
        }
    }
}

void CCarCtrl::UpdateCarOnRails(CVehicle *pVehicle)
{
    float OldDirX, OldDirY, NewDirX, NewDirY, Interp;
    CVector ThingyCoors, ThingySpeed, Result;
    float OldLaneOffset, NewLaneOffset;

    StopCarIfNodesAreInvalid(pVehicle);

    if (pVehicle->AutoPilot.bWaitForValidNodes)
    {
        return;
    }

    switch (pVehicle->AutoPilot.TempAction)
    {
    case CAutoPilot::TEMPACT_WAIT:
    case CAutoPilot::TEMPACT_BRAKE:
        pVehicle->SetMoveSpeed(CVector(0.0f, 0.0f, 0.0f));
        pVehicle->AutoPilot.ModifySpeed(0.0f);

        if (CTimer::GetTimeInMilliseconds() > pVehicle->AutoPilot.TempActionFinish)
        {
            pVehicle->AutoPilot.TempAction = CAutoPilot::TEMPACT_NONE;
            // two statements (lines 3007 and 3008, NotStuck first; arm64 keeps the order). `LastTimeMoving =
            // LastTimeNotStuck` gives the same code
            pVehicle->AutoPilot.LastTimeNotStuck = CTimer::GetTimeInMilliseconds();
            pVehicle->AutoPilot.LastTimeMoving = CTimer::GetTimeInMilliseconds();
        }
        break;
    case CAutoPilot::TEMPACT_STUCKINTRAFFIC:
        pVehicle->SetMoveSpeed(CVector(0.0f, 0.0f, 0.0f));
        pVehicle->AutoPilot.ModifySpeed(0.0f);
        break;
    default:
        SlowCarOnRailsDownForTrafficAndLights(pVehicle);

        // A double compare: InstCombine turns the two exact int-to-double conversions into a 64-bit integer compare
        // (subs/sbcs); the line table's four columns fit this spelling exactly.
        if (((double)CTimer::GetTimeInMilliseconds()) >=
            (pVehicle->AutoPilot.TimeToLeaveLink + pVehicle->AutoPilot.TimeToGetToNextLink))
        {
            PickNextNodeAccordingStrategy(pVehicle);
        }

        if (pVehicle->GetStatus() == STATUS_PHYSICS)
        {
            return;
        }

        Interp = (float)(CTimer::GetTimeInMilliseconds() - pVehicle->AutoPilot.TimeToLeaveLink) /
                 (float)pVehicle->AutoPilot.TimeToGetToNextLink;

        OldDirX = DIRB_TO_FLT(ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->DirXb) *
                  pVehicle->AutoPilot.InvertDirOldLink;
        OldDirY = DIRB_TO_FLT(ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->DirYb) *
                  pVehicle->AutoPilot.InvertDirOldLink;
        NewDirX = DIRB_TO_FLT(ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->DirXb) *
                  pVehicle->AutoPilot.InvertDirNewLink;
        NewDirY = DIRB_TO_FLT(ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->DirYb) *
                  pVehicle->AutoPilot.InvertDirNewLink;

        OldLaneOffset =
            (pVehicle->AutoPilot.OldLane + ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->OneWayLaneOffset()) *
            LANE_WIDTH;
        NewLaneOffset =
            (pVehicle->AutoPilot.NewLane + ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->OneWayLaneOffset()) *
            LANE_WIDTH;

        if (pVehicle->GetVehicleType() == VEHICLE_TYPE_BMX)
        {
            OldLaneOffset += LANE_OFFSET_IN_LANES * LANE_WIDTH;
            NewLaneOffset += LANE_OFFSET_IN_LANES * LANE_WIDTH;
        }

        {
            // the curve's end directions, each given a small wobble (-3..4 steps of 0.009 per axis) from the car's
            // random seed and the link, so cars on one road don't all drive the same line
            CVector DirVec1, DirVec2;
            DirVec1.x = ((Int32)((pVehicle->RandomSeed + pVehicle->AutoPilot.OldLink.GetIndex()) & 7) - 3) *
                        LINK_DIRECTION_JITTER;
            DirVec1.y = ((((Int32)(pVehicle->RandomSeed + pVehicle->AutoPilot.OldLink.GetIndex()) >> 3) & 7) - 3) *
                        LINK_DIRECTION_JITTER;
            DirVec2.x = ((Int32)((pVehicle->RandomSeed + pVehicle->AutoPilot.NewLink.GetIndex()) & 7) - 3) *
                        LINK_DIRECTION_JITTER;
            DirVec2.y = ((((Int32)(pVehicle->RandomSeed + pVehicle->AutoPilot.NewLink.GetIndex()) >> 3) & 7) - 3) *
                        LINK_DIRECTION_JITTER;
            DirVec1.x += OldDirX;
            DirVec1.y += OldDirY;
            DirVec2.x += NewDirX;
            DirVec2.y += NewDirY;
            DirVec1.z = DirVec2.z = 0.0f;
            DirVec1.Normalise();
            DirVec2.Normalise();

            CCurves::CalcCurvePoint(
                CVector(ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->GetCoorsX() + OldLaneOffset * OldDirY,
                        ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->GetCoorsY() - OldLaneOffset * OldDirX,
                        0.0f),
                CVector(ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->GetCoorsX() + NewLaneOffset * NewDirY,
                        ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->GetCoorsY() - NewLaneOffset * NewDirX,
                        0.0f),
                DirVec1, DirVec2, Interp, pVehicle->AutoPilot.TimeToGetToNextLink, ThingyCoors, ThingySpeed);
        }

        ThingyCoors.z = 15.0f;

        DragCarToPoint(pVehicle, &ThingyCoors);

        ThingySpeed /= 60.0f;

        if (pVehicle->AutoPilot.OldLink != pVehicle->AutoPilot.NewLink)
        {
            pVehicle->SetMoveSpeed(ThingySpeed);
        }
        break;
    }
}

float CCarCtrl::FindMaximumSpeedForThisCarInTraffic(CVehicle *pVehicle)
{
    float MinX, MinY, MaxX, MaxY, MaxSpeed;
    Int32 nLeft, nTop, nRight, nBottom;
    Int32 LoopX, LoopY;

    if (pVehicle->AutoPilot.DrivingMode == CAutoPilot::DRIVINGMODE_AVOIDCARS ||
        pVehicle->AutoPilot.DrivingMode == CAutoPilot::DRIVINGMODE_PLOUGHTHROUGH ||
        pVehicle->AutoPilot.DrivingMode == CAutoPilot::DRIVINGMODE_AVOIDCARS_OBEYLIGHTS)
    {
        return pVehicle->AutoPilot.CruiseSpeed * pVehicle->AutoPilot.SpeedMultiplier;
    }

    MinX = pVehicle->GetPosition().x - 14.0f;
    MaxX = pVehicle->GetPosition().x + 14.0f;
    MinY = pVehicle->GetPosition().y - 14.0f;
    MaxY = pVehicle->GetPosition().y + 14.0f;

    nLeft = MAX((Int32)CMaths::Floor(MinX / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET), 0);
    nTop = MAX((Int32)CMaths::Floor(MinY / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET), 0);
    nRight = MIN((Int32)CMaths::Floor(MaxX / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET), WORLD_MAX_SECTOR_X);
    nBottom = MIN((Int32)CMaths::Floor(MaxY / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET), WORLD_MAX_SECTOR_Y);

    CWorld::AdvanceCurrentScanCode();

    MaxSpeed = pVehicle->AutoPilot.CruiseSpeed * pVehicle->AutoPilot.SpeedMultiplier;
    for (LoopY = nTop; LoopY <= nBottom; LoopY++)
    {
        for (LoopX = nLeft; LoopX <= nRight; LoopX++)
        {
            CRepeatSector &rsector = CWorld::GetRepeatSector(LoopX, LoopY);

            if (pVehicle->AutoPilot.DrivingMode != CAutoPilot::DRIVINGMODE_AVOIDCARS_STOPFORPEDS_OBEYLIGHTS)
            {
                SlowCarDownForCarsSectorList(rsector.GetOverlapVehiclePtrList(), pVehicle, MinX, MinY, MaxX, MaxY,
                                             &MaxSpeed,
                                             pVehicle->AutoPilot.CruiseSpeed * pVehicle->AutoPilot.SpeedMultiplier);
            }
            SlowCarDownForPedsSectorList(rsector.GetOverlapPedPtrList(), pVehicle, MinX, MinY, MaxX, MaxY, &MaxSpeed,
                                         pVehicle->AutoPilot.CruiseSpeed * pVehicle->AutoPilot.SpeedMultiplier);
            SlowCarDownForObjectsSectorList(rsector.GetOverlapObjectPtrList(), pVehicle, MinX, MinY, MaxX, MaxY,
                                            &MaxSpeed,
                                            pVehicle->AutoPilot.CruiseSpeed * pVehicle->AutoPilot.SpeedMultiplier);
        }
    }

    pVehicle->m_nVehicleFlags.bWarnedPeds = true;

    if (pVehicle->AutoPilot.DrivingMode == CAutoPilot::DRIVINGMODE_STOPFORCARS ||
        pVehicle->AutoPilot.DrivingMode == CAutoPilot::DRIVINGMODE_STOPFORCARS_IGNORELIGHTS)
    {
        return MaxSpeed;
    }
    else
    {
        return (MaxSpeed + pVehicle->AutoPilot.CruiseSpeed * pVehicle->AutoPilot.SpeedMultiplier) * 0.5f;
    }
}

void CCarCtrl::ScanForPedDanger(CVehicle *pVehicle)
{
    float MinX, MinY, MaxX, MaxY, MaxSpeed;
    Int32 nLeft, nTop, nRight, nBottom;
    Int32 LoopX, LoopY;

    float fAvoidBlockSize = (FindPlayerVehicle(-1, false) == pVehicle) ? AVOID_BLOCK_SIZE_PLAYER : AVOID_BLOCK_SIZE;

    bool8 bSlowFlag = pVehicle->AutoPilot.SlowingDownForPed;

    MinX = pVehicle->GetPosition().x - fAvoidBlockSize;
    MaxX = pVehicle->GetPosition().x + fAvoidBlockSize;
    MinY = pVehicle->GetPosition().y - fAvoidBlockSize;
    MaxY = pVehicle->GetPosition().y + fAvoidBlockSize;

    nLeft = MAX((Int32)CMaths::Floor(MinX / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET), 0);
    nTop = MAX((Int32)CMaths::Floor(MinY / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET), 0);
    nRight = MIN((Int32)CMaths::Floor(MaxX / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET), WORLD_MAX_SECTOR_X);
    nBottom = MIN((Int32)CMaths::Floor(MaxY / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET), WORLD_MAX_SECTOR_Y);

    CWorld::AdvanceCurrentScanCode();

    MaxSpeed = pVehicle->AutoPilot.CruiseSpeed;
    for (LoopY = nTop; LoopY <= nBottom; LoopY++)
    {
        for (LoopX = nLeft; LoopX <= nRight; LoopX++)
        {
            CRepeatSector &rsector = CWorld::GetRepeatSector(LoopX, LoopY);

            SlowCarDownForPedsSectorList(rsector.GetOverlapPedPtrList(), pVehicle, MinX, MinY, MaxX, MaxY, &MaxSpeed,
                                         pVehicle->AutoPilot.CruiseSpeed);
        }
    }

    pVehicle->m_nVehicleFlags.bWarnedPeds = true;
    pVehicle->AutoPilot.SlowingDownForPed = bSlowFlag;
}

void CCarCtrl::SlowCarOnRailsDownForTrafficAndLights(CVehicle *pVehicle)
{
    float MaxSpeed;

    if ((CTimer::m_FrameCounter + pVehicle->RandomSeed) & 3)
    {
        MaxSpeed = pVehicle->AutoPilot.MaxSpeedBuffer;
    }
    else
    {
        if (CTrafficLights::ShouldCarStopForLight(pVehicle, false) || CTrafficLights::ShouldCarStopForBridge(pVehicle))
        {
            CCarAI::CarHasReasonToStop(pVehicle);
            MaxSpeed = 0.0f;
        }
        else
        {
            MaxSpeed = FindMaximumSpeedForThisCarInTraffic(pVehicle);
        }
        pVehicle->AutoPilot.MaxSpeedBuffer = MaxSpeed;
    }

    if (MaxSpeed < pVehicle->AutoPilot.ActualSpeed)
    {
        if (pVehicle->AutoPilot.ActualSpeed == 0.0f)
        {
            return;
        }
        if (pVehicle->AutoPilot.ActualSpeed < 0.1f)
        {
            pVehicle->AutoPilot.ModifySpeed(0.0f);
        }
        else
        {
            pVehicle->AutoPilot.ModifySpeed(
                MAX(pVehicle->AutoPilot.ActualSpeed - 0.7f * CTimer::GetTimeStep(), MaxSpeed));
        }
    }
    else if (MaxSpeed > pVehicle->AutoPilot.ActualSpeed)
    {
        pVehicle->AutoPilot.ModifySpeed(MIN(pVehicle->AutoPilot.ActualSpeed + 0.05f * CTimer::GetTimeStep(), MaxSpeed));
    }
}

// the player's horn makes peds this close (squared) think they might get run over (from the DWARF: carctrl.cpp:3287)
static const float PED_HORN_DISTANCE_SQR = 49.0f;

void CCarCtrl::SlowCarDownForPedsSectorList(CPtrList &list, CVehicle *pVehicle, float MinX, float MinY, float MaxX,
                                            float MaxY, float *pMaxSpeed, float OriginalMaxSpeed)
{
    float CarFrontSize, CarRightSize, DotFront, DotSide, VelFront;
    CVector Delta;

    CarRightSize = CModelInfo::GetColModel(pVehicle->GetModelIndex()).GetBoundBoxMax().x;
    VelFront = DotProduct(pVehicle->GetMatrix().GetForward(), pVehicle->m_vecMoveSpeed);

    float fBrakingMinDist = VelFront * 50.0f * 4.0f;
    float fWarnPedMinDist = CMaths::Abs(VelFront) * 50.0f;

    // Peds get out of the way (a potential-run-over event) of the player's car, aircraft, trains, physics cars and cars
    // that don't stop for peds
    bool bShouldBeAvoided =
        FindPlayerVehicle(-1, false) == pVehicle || pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_HELI ||
        pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_PLANE || pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_TRAIN ||
        (pVehicle->AutoPilot.DrivingMode != CAutoPilot::DRIVINGMODE_AVOIDCARS_STOPFORPEDS_OBEYLIGHTS &&
         pVehicle->AutoPilot.DrivingMode != CAutoPilot::DRIVINGMODE_STOPFORCARS) ||
        pVehicle->GetStatus() == STATUS_PHYSICS;

    CPtrNode *pNode = list.GetHeadPtr();

    CarFrontSize = CModelInfo::GetColModel(pVehicle->GetModelIndex()).GetBoundBoxMax().y;

    while (pNode)
    {
        CEntity *pEntity = (CEntity *)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pEntity->GetScanCode() != CWorld::GetCurrentScanCode() && pEntity->GetUsesCollision())
        {
            pEntity->SetScanCode(CWorld::GetCurrentScanCode());

            CVector centre = pEntity->GetPosition();

            if (centre.x > MinX && centre.x < MaxX && centre.y > MinY && centre.y < MaxY &&
                ABS(centre.z - pVehicle->GetPosition().z) < 6.0f)
            {
                float DistAhead = CCollision::DistAlongLine2D(pVehicle->GetPosition().x, pVehicle->GetPosition().y,
                                                              pVehicle->m_pMat->GetForward().x,
                                                              pVehicle->m_pMat->GetForward().y, centre.x, centre.y);
                float OurHeight = pVehicle->GetPosition().z + DistAhead * pVehicle->GetForward().z;

                if (ABS(centre.z - OurHeight) < 3.0f)
                {
                    Delta = centre - pVehicle->GetPosition();
                    DotFront = DotProduct(Delta, pVehicle->GetMatrix().GetForward());

                    if (pVehicle->AutoPilot.DrivingMode == CAutoPilot::DRIVINGMODE_STOPFORCARS ||
                        pVehicle->AutoPilot.DrivingMode == CAutoPilot::DRIVINGMODE_SLOWDOWNFORCARS ||
                        pVehicle->AutoPilot.DrivingMode == CAutoPilot::DRIVINGMODE_STOPFORCARS_IGNORELIGHTS ||
                        pVehicle->AutoPilot.DrivingMode == CAutoPilot::DRIVINGMODE_AVOIDCARS_STOPFORPEDS_OBEYLIGHTS)
                    {
                        if (pEntity != FindPlayerPed(-1) ||
                            CWorld::Players[CWorld::PlayerInFocus].GetLastTargetVehicle() != pVehicle)
                        {
                            if (DotFront > CarFrontSize && DotFront - CarFrontSize < fBrakingMinDist)
                            {
                                DotSide = CMaths::Abs(DotProduct(Delta, pVehicle->GetMatrix().GetRight()));
                                if (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
                                {
                                    CarRightSize *= 1.6f;
                                }
                                if (DotSide <= CarRightSize + 0.5f && DotFront - CarFrontSize < PED_SLOWDOWN_DIST)
                                {
                                    *pMaxSpeed = MIN(*pMaxSpeed, MAX(1.0f, MAX(DotFront - CarFrontSize - 1.0f, 0.0f) /
                                                                               PED_SLOWDOWN_DIST * OriginalMaxSpeed));
                                    pVehicle->AutoPilot.SlowingDownForPed = true;

                                    if (DotFront - CarFrontSize < PED_WAIT_DIST)
                                    {
                                        pVehicle->AutoPilot.TempAction = CAutoPilot::TEMPACT_WAIT;
                                        pVehicle->AutoPilot.TempActionFinish =
                                            CTimer::GetTimeInMilliseconds() + PED_TEMPACTION_TIME_MS;
                                    }
                                    if (DotFront - CarFrontSize < PED_BRAKE_DIST)
                                    {
                                        pVehicle->AutoPilot.TempAction = CAutoPilot::TEMPACT_BRAKE;
                                        pVehicle->AutoPilot.TempActionFinish =
                                            CTimer::GetTimeInMilliseconds() + PED_TEMPACTION_TIME_MS;
                                    }
                                }
                            }
                        }
                    }

                    if (pEntity->GetIsTypePed())
                    {
                        CPed *pPed = (CPed *)pEntity;

                        if (FindPlayerVehicle(-1, false) == pVehicle)
                        {
                            if (pVehicle->m_cHorn &&
                                (pPed->GetPosition() - pVehicle->GetPosition()).MagnitudeSqr() < PED_HORN_DISTANCE_SQR)
                            {
                                CEventPotentialGetRunOver new_event(pVehicle);
                                pPed->GetPedIntelligence()->AddEvent(new_event, false);
                            }
                        }

                        // the ped is on the side the car is moving towards
                        if (bShouldBeAvoided && VelFront != 0.0f &&
                            (DotFront < 0.0f ? -1 : 1) == (VelFront < 0.0f ? -1 : 1))
                        {
                            if (CMaths::Abs(DotFront) > CarFrontSize &&
                                CMaths::Abs(VelFront) > CVehiclePotentialCollisionScanner::ms_fMinAvoidSpeed &&
                                CMaths::Abs(DotFront) - CarFrontSize < fWarnPedMinDist)
                            {
                                DotSide = CMaths::Abs(DotProduct(Delta, pVehicle->GetMatrix().GetRight()));
                                if (DotSide <= CarRightSize + 0.35f)
                                {
                                    CEventPotentialGetRunOver new_event(pVehicle);
                                    pPed->GetPedIntelligence()->AddEvent(new_event, false);

                                    if (pVehicle->pDriver && pVehicle->pDriver->IsPlayer())
                                    {
                                        pPed->GetPedIntelligence()->IncrementAngerAtPlayer(2);
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}

void CCarCtrl::SlowCarDownForCarsSectorList(CPtrList &list, CVehicle *pVehicle, float MinX, float MinY, float MaxX,
                                            float MaxY, float *pMaxSpeed, float OriginalMaxSpeed)
{
    CPtrNode *pNode;

    for (pNode = list.GetHeadPtr(); pNode;)
    {
        CEntity *pEntity = (CEntity *)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pEntity == pVehicle)
        {
            continue;
        }

        if (pEntity->GetScanCode() != CWorld::GetCurrentScanCode() && pEntity->GetUsesCollision())
        {
            pEntity->SetScanCode(CWorld::GetCurrentScanCode());

            CVector centre = pEntity->GetBoundCentre();

            if (centre.x > MinX && centre.x < MaxX && centre.y > MinY && centre.y < MaxY &&
                ABS(centre.z - pVehicle->GetPosition().z) < 10.0f)
            {
                float DistAhead = CCollision::DistAlongLine2D(pVehicle->GetPosition().x, pVehicle->GetPosition().y,
                                                              pVehicle->m_pMat->GetForward().x,
                                                              pVehicle->m_pMat->GetForward().y, centre.x, centre.y);
                float OurHeight = pVehicle->GetPosition().z + DistAhead * pVehicle->GetForward().z;

                if (ABS(centre.z - OurHeight) < 3.0f)
                {
                    SlowCarDownForOtherCar(pEntity, pVehicle, pMaxSpeed, OriginalMaxSpeed);
                }
            }
        }
    }
}

void CCarCtrl::SlowCarDownForOtherCar(CEntity *pEntity, CVehicle *pVehicle, float *pMaxSpeed, float OriginalMaxSpeed)
{
    float Length, DotPr;
    float OurCarDX, OurCarDY, HisCarDX, HisCarDY;
    float CollisionT, CollisionT2;
    CVector OurFront, HisFront;

    OurFront.x = pVehicle->GetMatrix().xy;
    OurFront.y = pVehicle->GetMatrix().yy;
    Length = CMaths::Sqrt(OurFront.x * OurFront.x + OurFront.y * OurFront.y);

    if (Length != 0.0f)
    {
        OurFront.x /= Length;
        OurFront.y /= Length;
    }
    else
    {
        OurFront.x = 1.0f;
    }

    DotPr = (pEntity->GetPosition().x - pVehicle->GetPosition().x) * OurFront.x +
            (pEntity->GetPosition().y - pVehicle->GetPosition().y) * OurFront.y;

    // Only cars ahead of us matter
    if (DotPr < 0.0f)
        return;

    OurFront.z = 0.0f;
    HisCarDX = ((CPhysical *)pEntity)->m_vecMoveSpeed.x * 60.0f;
    HisCarDY = ((CPhysical *)pEntity)->m_vecMoveSpeed.y * 60.0f;

    OurCarDX = OurFront.x * OriginalMaxSpeed;
    OurCarDY = OurFront.y * OriginalMaxSpeed;

    HisFront = CVector(pEntity->GetMatrix().GetForward().x, pEntity->GetMatrix().GetForward().y, 0.0f);
    Length = CMaths::Sqrt(HisFront.x * HisFront.x + HisFront.y * HisFront.y);
    if (Length != 0.0f)
    {
        HisFront.x /= Length;
        HisFront.y /= Length;
    }
    else
    {
        HisFront.x = 1.0f;
    }

    float DeltaSpeedX = HisCarDX - OurCarDX;
    float DeltaSpeedY = HisCarDY - OurCarDY;

    CollisionT = TestCollisionBetween2MovingRects_OnlyFrontBumper((CVehicle *)pEntity, pVehicle, DeltaSpeedX,
                                                                  DeltaSpeedY, &OurFront, &HisFront);
    CollisionT2 = TestCollisionBetween2MovingRects(pVehicle, (CVehicle *)pEntity, -DeltaSpeedX, -DeltaSpeedY, &HisFront,
                                                   &OurFront);
    CollisionT = MIN(CollisionT, CollisionT2);

    if (CollisionT >= 0.0f && CollisionT < 1.5f)
    {
        pVehicle->AutoPilot.SlowingDownForCar = true;
        pVehicle->AutoPilot.pObstructingEntity = pEntity;
        REGREF(pEntity, &pVehicle->AutoPilot.pObstructingEntity);

        if (CollisionT < 1.0f / OriginalMaxSpeed)
        {
            *pMaxSpeed = 0.0f;
        }
        else if (CollisionT < 3.0f / OriginalMaxSpeed)
        {
            *pMaxSpeed = MIN(*pMaxSpeed, 1.0f);
        }
        else
        {
            CollisionT = MAX((CollisionT - 0.2f) * (1.0f / 1.3f), 0.0f);
            *pMaxSpeed = MIN(*pMaxSpeed, CollisionT * OriginalMaxSpeed);
        }
    }

    if (CollisionT >= 0.0f && CollisionT < 0.5f)
    {
        if (pEntity->GetIsTypeVehicle())
        {
            if (CTimer::GetTimeInMilliseconds() - pVehicle->AutoPilot.LastTimeMoving > STUCK_TOGETHER_TIME_MS &&
                CTimer::GetTimeInMilliseconds() - ((CVehicle *)pEntity)->AutoPilot.LastTimeMoving >
                    STUCK_TOGETHER_TIME_MS)
            {
                DotPr = pVehicle->GetMatrix().GetForward().x * pEntity->GetMatrix().GetForward().x +
                        pVehicle->GetMatrix().GetForward().y * pEntity->GetMatrix().GetForward().y;

                if (FindPlayerVehicle(-1, false) != pEntity && DotPr < -0.5f && pVehicle < pEntity)
                {
                    *pMaxSpeed = MAX(*pMaxSpeed, OriginalMaxSpeed * 0.2f);

                    if (pVehicle->GetStatus() == STATUS_SIMPLE)
                    {
                        SwitchVehicleToRealPhysics(pVehicle);
                    }
                    pVehicle->AutoPilot.DrivingMode = CAutoPilot::DRIVINGMODE_AVOIDCARS;
                    pVehicle->AutoPilot.TempActionFinish = CTimer::GetTimeInMilliseconds() + 1000;
                }
            }
        }
    }
}

// ChangeInDist holds each axis's speed across its edges and CrossVal the time each edge is crossed: the location lists
// put CrossVal wherever MinValN/MaxValN are computed and ChangeInDist in both speeds' registers. MaxValN keeps its default
// 1 unless the far edge is crossed sooner (no constant location for it in the clamp's block). The PC 1.0 build has no
// MaxValN store in the four "too late" arms (#2436); Android's code is the same without them, but its line table has
// one line more after each arm's second `if (CrossVal < 1.0f)` (3750-3765, 3775-3792, 3821-3836, 3846-3863) than that.
// The fraction of the next step (his speed relative to ours) at which his front corners first enter our box, 1 when
// they don't
float CCarCtrl::TestCollisionBetween2MovingRects(CVehicle *pHis, CVehicle *pOurs, float HisSpeedX, float HisSpeedY,
                                                 CVector *pOurFront, CVector *pHisFront)
{
    float ReturnVal = 1.0f, ChangeInDist, DistFromCentralLine;
    Int16 HisPoints;
    CVector LineStart;
    float MinVal1, MaxVal1, MinVal2, MaxVal2;
    float CrossVal, MinVal;

    float HisCarX = pHis->GetPosition().x - pOurs->GetPosition().x;
    float HisCarY = pHis->GetPosition().y - pOurs->GetPosition().y;

    float OurBBHalfLengthPos = CModelInfo::GetColModel(pOurs->GetModelIndex()).GetBoundBoxMax().y;
    float OurBBHalfWidth = CModelInfo::GetColModel(pOurs->GetModelIndex()).GetBoundBoxMax().x;
    float OurBBHalfLengthNeg = -CModelInfo::GetColModel(pOurs->GetModelIndex()).GetBoundBoxMin().y;
    float HisBBHalfLengthPos = CModelInfo::GetColModel(pHis->GetModelIndex()).GetBoundBoxMax().y;
    float HisBBHalfWidth = CModelInfo::GetColModel(pHis->GetModelIndex()).GetBoundBoxMax().x;
    float HisBBHalfLengthNeg = -CModelInfo::GetColModel(pHis->GetModelIndex()).GetBoundBoxMin().y;
    float OurCarX = pOurs->GetPosition().x;
    float OurCarY = pOurs->GetPosition().y;

    for (HisPoints = 0; HisPoints < 2; HisPoints++)
    {
        switch (HisPoints)
        {
        case 0:
            LineStart.x = HisCarX + HisBBHalfLengthPos * pHisFront->x + HisBBHalfWidth * pHisFront->y;
            LineStart.y = HisCarY + HisBBHalfLengthPos * pHisFront->y - HisBBHalfWidth * pHisFront->x;
            break;
        case 1:
            LineStart.x = HisCarX + HisBBHalfLengthPos * pHisFront->x - HisBBHalfWidth * pHisFront->y;
            LineStart.y = HisCarY + HisBBHalfLengthPos * pHisFront->y + HisBBHalfWidth * pHisFront->x;
            break;
        }

        MinVal1 = 0.0f;
        MaxVal1 = 1.0f;

        // sideways
        DistFromCentralLine = LineStart.x * pOurFront->y - LineStart.y * pOurFront->x;
        ChangeInDist = HisSpeedX * pOurFront->y - HisSpeedY * pOurFront->x;

        if (DistFromCentralLine > OurBBHalfWidth)
        {
            if (ChangeInDist < 0.0f)
            {
                CrossVal = -(DistFromCentralLine - OurBBHalfWidth) / ChangeInDist;
                if (CrossVal < 1.0f)
                {
                    MinVal1 = CrossVal;
                    CrossVal = MinVal1 - (2.0f * OurBBHalfWidth) / ChangeInDist;
                    if (CrossVal < 1.0f)
                        MaxVal1 = CrossVal;
                }
                else
                {
                    MinVal1 = 1.0f;
                }
            }
            else
            {
                MinVal1 = 1.0f;
                MaxVal1 = 1.0f;
            }
        }
        else if (DistFromCentralLine < -OurBBHalfWidth)
        {
            if (ChangeInDist > 0.0f)
            {
                CrossVal = -(DistFromCentralLine + OurBBHalfWidth) / ChangeInDist;
                if (CrossVal < 1.0f)
                {
                    MinVal1 = CrossVal;
                    CrossVal = MinVal1 + (2.0f * OurBBHalfWidth) / ChangeInDist;
                    if (CrossVal < 1.0f)
                        MaxVal1 = CrossVal;
                }
                else
                {
                    MinVal1 = 1.0f;
                }
            }
            else
            {
                MinVal1 = 1.0f;
                MaxVal1 = 1.0f;
            }
        }
        else
        {
            if (ChangeInDist > 0.0f)
            {
                CrossVal = (OurBBHalfWidth - DistFromCentralLine) / ChangeInDist;
                MaxVal1 = CrossVal;
            }
            else if (ChangeInDist < 0.0f)
            {
                CrossVal = -(DistFromCentralLine + OurBBHalfWidth) / ChangeInDist;
                MaxVal1 = CrossVal;
            }
        }

        MinVal2 = 0.0f;
        MaxVal2 = 1.0f;

        // lengthways
        DistFromCentralLine = LineStart.x * pOurFront->x + LineStart.y * pOurFront->y;
        ChangeInDist = HisSpeedX * pOurFront->x + HisSpeedY * pOurFront->y;

        if (DistFromCentralLine > OurBBHalfLengthPos)
        {
            if (ChangeInDist < 0.0f)
            {
                CrossVal = -(DistFromCentralLine - OurBBHalfLengthPos) / ChangeInDist;
                if (CrossVal < 1.0f)
                {
                    MinVal2 = CrossVal;
                    CrossVal = MinVal2 - (OurBBHalfLengthPos + OurBBHalfLengthNeg) / ChangeInDist;
                    if (CrossVal < 1.0f)
                        MaxVal2 = CrossVal;
                }
                else
                {
                    MinVal2 = 1.0f;
                }
            }
            else
            {
                MinVal2 = 1.0f;
                MaxVal2 = 1.0f;
            }
        }
        else if (DistFromCentralLine < -OurBBHalfLengthNeg)
        {
            if (ChangeInDist > 0.0f)
            {
                CrossVal = -(DistFromCentralLine + OurBBHalfLengthNeg) / ChangeInDist;
                if (CrossVal < 1.0f)
                {
                    MinVal2 = CrossVal;
                    CrossVal = MinVal2 + (OurBBHalfLengthPos + OurBBHalfLengthNeg) / ChangeInDist;
                    if (CrossVal < 1.0f)
                        MaxVal2 = CrossVal;
                }
                else
                {
                    MinVal2 = 1.0f;
                }
            }
            else
            {
                MinVal2 = 1.0f;
                MaxVal2 = 1.0f;
            }
        }
        else
        {
            if (ChangeInDist > 0.0f)
            {
                CrossVal = (OurBBHalfLengthPos - DistFromCentralLine) / ChangeInDist;
                MaxVal2 = CrossVal;
            }
            else if (ChangeInDist < 0.0f)
            {
                CrossVal = -(DistFromCentralLine + OurBBHalfLengthNeg) / ChangeInDist;
                MaxVal2 = CrossVal;
            }
        }

        MinVal = MAX(MinVal1, MinVal2);
        if (MinVal < MaxVal1 && MinVal < MaxVal2)
        {
            ReturnVal = MIN(ReturnVal, MinVal);
        }
    }

    return ReturnVal;
}

// The fraction of the next step at which one of his four corners first crosses our front bumper, 1 when none does
float CCarCtrl::TestCollisionBetween2MovingRects_OnlyFrontBumper(CVehicle *pHis, CVehicle *pOurs, float HisSpeedX,
                                                                 float HisSpeedY, CVector *pOurFront,
                                                                 CVector *pHisFront)
{
    float ReturnVal = 1.0f;
    Int16 HisPoints;
    CVector LineStart;

    float HisCarX = pHis->GetPosition().x;
    float HisCarY = pHis->GetPosition().y;

    float OurBBHalfLengthPos = CModelInfo::GetColModel(pOurs->GetModelIndex()).GetBoundBoxMax().y;
    float OurBBHalfWidth = CModelInfo::GetColModel(pOurs->GetModelIndex()).GetBoundBoxMax().x;
    float OurBBHalfLengthNeg = -CModelInfo::GetColModel(pOurs->GetModelIndex()).GetBoundBoxMin().y;
    float HisBBHalfLengthPos = CModelInfo::GetColModel(pHis->GetModelIndex()).GetBoundBoxMax().y;
    float HisBBHalfWidth = CModelInfo::GetColModel(pHis->GetModelIndex()).GetBoundBoxMax().x;
    float HisBBHalfLengthNeg = -CModelInfo::GetColModel(pHis->GetModelIndex()).GetBoundBoxMin().y;
    float OurCarX = pOurs->GetPosition().x;
    float OurCarY = pOurs->GetPosition().y;

    for (HisPoints = 0; HisPoints < 4; HisPoints++)
    {
        switch (HisPoints)
        {
        case 0:
            LineStart.x = HisCarX + HisBBHalfLengthPos * pHisFront->x + HisBBHalfWidth * pHisFront->y;
            LineStart.y = HisCarY + HisBBHalfLengthPos * pHisFront->y - HisBBHalfWidth * pHisFront->x;
            break;
        case 1:
            LineStart.x = HisCarX + HisBBHalfLengthPos * pHisFront->x - HisBBHalfWidth * pHisFront->y;
            LineStart.y = HisCarY + HisBBHalfLengthPos * pHisFront->y + HisBBHalfWidth * pHisFront->x;
            break;
        case 2:
            LineStart.x = HisCarX - HisBBHalfLengthNeg * pHisFront->x + HisBBHalfWidth * pHisFront->y;
            LineStart.y = HisCarY - HisBBHalfLengthNeg * pHisFront->y - HisBBHalfWidth * pHisFront->x;
            break;
        case 3:
            LineStart.x = HisCarX - HisBBHalfLengthNeg * pHisFront->x - HisBBHalfWidth * pHisFront->y;
            LineStart.y = HisCarY - HisBBHalfLengthNeg * pHisFront->y + HisBBHalfWidth * pHisFront->x;
            break;
        }

        CVector Bumper1, Bumper2, BumperNormal;
        Bumper1.x = OurCarX + OurBBHalfLengthPos * pOurFront->x + OurBBHalfWidth * pOurFront->y;
        Bumper1.y = OurCarY + OurBBHalfLengthPos * pOurFront->y - OurBBHalfWidth * pOurFront->x;
        Bumper2.x = OurCarX + OurBBHalfLengthPos * pOurFront->x - OurBBHalfWidth * pOurFront->y;
        Bumper2.y = OurCarY + OurBBHalfLengthPos * pOurFront->y + OurBBHalfWidth * pOurFront->x;
        BumperNormal = *pOurFront;

        CVector LineEnd = LineStart + CVector(HisSpeedX, HisSpeedY, 0.0f);

        float DotProduct1 = (LineStart.x - Bumper1.x) * BumperNormal.x + (LineStart.y - Bumper1.y) * BumperNormal.y;
        float DotProduct2 = (LineEnd.x - Bumper1.x) * BumperNormal.x + (LineEnd.y - Bumper1.y) * BumperNormal.y;

        if (DotProduct1 > 0.0f && DotProduct2 < 0.0f)
        {
            float TempDot1 = (Bumper1.x - LineStart.x) * HisSpeedY - (Bumper1.y - LineStart.y) * HisSpeedX;
            float TempDot2 = (Bumper2.x - LineStart.x) * HisSpeedY - (Bumper2.y - LineStart.y) * HisSpeedX;

            if (TempDot1 * TempDot2 < 0.0f)
            {
                float CollTime = DotProduct1 / (DotProduct1 - DotProduct2);
                ReturnVal = MIN(ReturnVal, CollTime);
            }
        }
    }

    return ReturnVal;
}

void CCarCtrl::SlowCarDownForObjectsSectorList(CPtrList &list, CVehicle *pVehicle, float MinX, float MinY, float MaxX,
                                               float MaxY, float *pMaxSpeed, float OriginalMaxSpeed)
{
    CPtrNode *pNode;

    for (pNode = list.GetHeadPtr(); pNode;)
    {
        CEntity *pEntity = (CEntity *)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pEntity->GetScanCode() != CWorld::GetCurrentScanCode())
        {
            pEntity->SetScanCode(CWorld::GetCurrentScanCode());

            if (pEntity->GetModelIndex() == MI_ROADWORKBARRIER1 || pEntity->GetModelIndex() == MI_ROADBLOCKFUCKEDCAR1 ||
                pEntity->GetModelIndex() == MI_ROADBLOCKFUCKEDCAR2)
            {
                CVector centre = pEntity->GetBoundCentre();

                if (centre.x > MinX && centre.x < MaxX && centre.y > MinY && centre.y < MaxY &&
                    CMaths::Abs(centre.z - pVehicle->GetPosition().z) < 10.0f)
                {
                    float DistAhead = CCollision::DistAlongLine2D(pVehicle->GetPosition().x, pVehicle->GetPosition().y,
                                                                  pVehicle->m_pMat->GetForward().x,
                                                                  pVehicle->m_pMat->GetForward().y, centre.x, centre.y);
                    float OurHeight = pVehicle->GetPosition().z + DistAhead * pVehicle->GetForward().z;

                    if (ABS(centre.z - OurHeight) < 3.0f)
                    {
                        SlowCarDownForObject(pEntity, pVehicle, pMaxSpeed, OriginalMaxSpeed);
                    }
                }
            }
        }
    }
}

void CCarCtrl::SlowCarDownForObject(CEntity *pEntity, CVehicle *pVehicle, float *pMaxSpeed, float OriginalMaxSpeed)
{
    CVector Diff = pEntity->GetPosition() - pVehicle->GetPosition();
    float Forward = DotProduct(Diff, pVehicle->m_pMat->GetForward());

    if (Forward > 0.0f && Forward < 20.0f)
    {
        float Side = DotProduct(Diff, pVehicle->m_pMat->GetRight());

        if (CMaths::Abs(Side) <
            pEntity->GetBoundRadius() + CModelInfo::GetColModel(pVehicle->GetModelIndex()).GetBoundBoxMax().x)
        {
            if (Forward < 7.0f)
            {
                *pMaxSpeed = 0.0f;
            }
            else
            {
                *pMaxSpeed = CMaths::Min(*pMaxSpeed, OriginalMaxSpeed * (1.0f - (Forward - 7.0f) / 13.0f));
            }
        }
    }
}

float CCarCtrl::FindAngleToWeaveThroughTraffic(CVehicle *pVehicle, CPhysical *pException, float Direction,
                                               float CarOrientation, float CheckDistMult)
{
    float MinX, MinY, MaxX, MaxY;
    Int32 nLeft, nTop, nRight, nBottom;
    Int32 LoopX, LoopY;
    float LeftAngle, RightAngle, OrientationDiff, Diff1, Diff2;
    float LeftAngleOld, RightAngleOld;
    float Speed, SpeedMult;

    Speed = CMaths::Sqrt(pVehicle->m_vecMoveSpeed.x * pVehicle->m_vecMoveSpeed.x +
                         pVehicle->m_vecMoveSpeed.y * pVehicle->m_vecMoveSpeed.y);
    SpeedMult = Speed / 0.4f + 1.0f;
    SpeedMult = MIN(SpeedMult, 2.0f);

    MinX = pVehicle->GetPosition().x - SpeedMult * 12.0f * CheckDistMult;
    MaxX = pVehicle->GetPosition().x + SpeedMult * 12.0f * CheckDistMult;
    MinY = pVehicle->GetPosition().y - SpeedMult * 12.0f * CheckDistMult;
    MaxY = pVehicle->GetPosition().y + SpeedMult * 12.0f * CheckDistMult;

    nLeft = MAX((Int32)CMaths::Floor(MinX / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET), 0);
    nTop = MAX((Int32)CMaths::Floor(MinY / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET), 0);
    nRight = MIN((Int32)CMaths::Floor(MaxX / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET), WORLD_MAX_SECTOR_X);
    nBottom = MIN((Int32)CMaths::Floor(MaxY / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET), WORLD_MAX_SECTOR_Y);

    LeftAngle = RightAngle = Direction;

    CWorld::AdvanceCurrentScanCode();

    // Each obstacle in the way pushes the free angles to the left and right of the wanted direction outwards; repeat
    // until a whole pass moves neither
    LeftAngleOld = RightAngleOld = -9999.9f;
    while (LeftAngleOld != LeftAngle || RightAngleOld != RightAngle)
    {
        LeftAngleOld = LeftAngle;
        RightAngleOld = RightAngle;

        for (LoopY = nTop; LoopY <= nBottom; LoopY++)
        {
            for (LoopX = nLeft; LoopX <= nRight; LoopX++)
            {
                CRepeatSector &rsector = CWorld::GetRepeatSector(LoopX, LoopY);
                WeaveThroughCarsSectorList(rsector.GetOverlapVehiclePtrList(), pVehicle, pException, MinX, MinY, MaxX,
                                           MaxY, &LeftAngle, &RightAngle);
                if (pVehicle->AutoPilot.DrivingMode != CAutoPilot::DRIVINGMODE_AVOIDCARS_STOPFORPEDS_OBEYLIGHTS)
                {
                    WeaveThroughPedsSectorList(rsector.GetOverlapPedPtrList(), pVehicle, pException, MinX, MinY, MaxX,
                                               MaxY, &LeftAngle, &RightAngle);
                }
                WeaveThroughObjectsSectorList(rsector.GetOverlapObjectPtrList(), pVehicle, MinX, MinY, MaxX, MaxY,
                                              &LeftAngle, &RightAngle);
                WeaveThroughCarsSectorList(rsector.GetOverlapVehiclePtrList(), pVehicle, pException, MinX, MinY, MaxX,
                                           MaxY, &LeftAngle, &RightAngle);
            }
        }
    }

    // Take whichever free angle is nearer the car's heading halfway to the wanted direction (the right one when they're
    // about as near), or that heading if both are more than 90 degrees off
    OrientationDiff = CarOrientation - Direction;
    while (OrientationDiff < -PI)
        OrientationDiff += TWOPI;
    while (OrientationDiff > PI)
        OrientationDiff -= TWOPI;
    CarOrientation = Direction + OrientationDiff * 0.5f;
    while (CarOrientation < -PI)
        CarOrientation += TWOPI;
    while (CarOrientation > PI)
        CarOrientation -= TWOPI;

    Diff1 = LeftAngle - CarOrientation;
    Diff2 = RightAngle - CarOrientation;
    while (Diff1 < -PI)
        Diff1 += TWOPI;
    while (Diff1 > PI)
        Diff1 -= TWOPI;
    Diff1 = ABS(Diff1);
    while (Diff2 < -PI)
        Diff2 += TWOPI;
    while (Diff2 > PI)
        Diff2 -= TWOPI;
    Diff2 = ABS(Diff2);

    if (Diff1 > HALFPI && Diff2 > HALFPI)
    {
        return CarOrientation;
    }

    if (ABS(Diff1 - Diff2) < 0.08f)
    {
        return RightAngle;
    }

    if (Diff1 < Diff2)
    {
        return LeftAngle;
    }
    else
    {
        return RightAngle;
    }
}

void CCarCtrl::WeaveThroughCarsSectorList(CPtrList &list, CVehicle *pVehicle, CPhysical *pException, float MinX,
                                          float MinY, float MaxX, float MaxY, float *pLeftAngle, float *pRightAngle)
{
    CPtrNode *pNode = list.GetHeadPtr();

    while (pNode)
    {
        CEntity *pEntity = (CEntity *)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pEntity->GetScanCode() != CWorld::GetCurrentScanCode() && pEntity->GetUsesCollision() &&
            pEntity != pException)
        {
            pEntity->SetScanCode(CWorld::GetCurrentScanCode());

            CVector centre = pEntity->GetBoundCentre();
            if (centre.x > MinX && centre.x < MaxX && centre.y > MinY && centre.y < MaxY &&
                ABS(pEntity->GetPosition().z - pVehicle->GetPosition().z) < 8.0f && pEntity != pVehicle)
            {
                if (!(pVehicle->m_nVehicleFlags.bPartOfConvoy && ((CVehicle *)pEntity)->m_nVehicleFlags.bPartOfConvoy))
                {
                    WeaveForOtherCar(pEntity, pVehicle, pLeftAngle, pRightAngle);
                }
            }
        }
    }
}

bool TestForThisAngle(float Angle, CVector *pLine1Start, CVector *pLine1Delta, CVector *pLine2Start,
                      CVector *pLine2Delta, CVector *pLine1Start_Other, CVector *pLine1Delta_Other,
                      CVector *pLine2Start_Other, CVector *pLine2Delta_Other, float OtherCarMoveSpeedX,
                      float OtherCarMoveSpeedY, float OurMoveSpeed, bool bSwapRound)
{
    CVector Coors1, Coors2, Coors3, Coors4;

    float OurSpeedX = CMaths::Cos(Angle) * OurMoveSpeed;
    float OurSpeedY = CMaths::Sin(Angle) * OurMoveSpeed;

    // Sweep the other car's two sides along the relative speed (100 frames ahead) and test our two sides against the
    // edges of each swept rectangle
    float SpeedX_Combined = OtherCarMoveSpeedX - OurSpeedX;
    float SpeedY_Combined = OtherCarMoveSpeedY - OurSpeedY;

    CVector DeltaVec = CVector(SpeedX_Combined, SpeedY_Combined, 0.0f) * 100.0f;

    if (bSwapRound)
    {
        CVector *pTemp;
        DeltaVec = -DeltaVec;
        pTemp = pLine1Start;
        pLine1Start = pLine1Start_Other;
        pLine1Start_Other = pTemp;
        pTemp = pLine1Delta;
        pLine1Delta = pLine1Delta_Other;
        pLine1Delta_Other = pTemp;
        pTemp = pLine2Start;
        pLine2Start = pLine2Start_Other;
        pLine2Start_Other = pTemp;
        pTemp = pLine2Delta;
        pLine2Delta = pLine2Delta_Other;
        pLine2Delta_Other = pTemp;
    }

    Coors1 = *pLine1Start_Other;
    Coors2 = *pLine1Start_Other + *pLine1Delta_Other;
    Coors3 = DeltaVec + *pLine1Start_Other;
    Coors4 = DeltaVec + Coors2;

    if (CCollision::Test2DLineAgainst2DLine(pLine1Start->x, pLine1Start->y, pLine1Delta->x, pLine1Delta->y, Coors1.x,
                                            Coors1.y, Coors2.x - Coors1.x, Coors2.y - Coors1.y) ||
        CCollision::Test2DLineAgainst2DLine(pLine1Start->x, pLine1Start->y, pLine1Delta->x, pLine1Delta->y, Coors2.x,
                                            Coors2.y, Coors3.x - Coors2.x, Coors3.y - Coors2.y) ||
        CCollision::Test2DLineAgainst2DLine(pLine1Start->x, pLine1Start->y, pLine1Delta->x, pLine1Delta->y, Coors3.x,
                                            Coors3.y, Coors4.x - Coors3.x, Coors4.y - Coors3.y) ||
        CCollision::Test2DLineAgainst2DLine(pLine1Start->x, pLine1Start->y, pLine1Delta->x, pLine1Delta->y, Coors4.x,
                                            Coors4.y, Coors1.x - Coors4.x, Coors1.y - Coors4.y) ||
        CCollision::Test2DLineAgainst2DLine(pLine2Start->x, pLine2Start->y, pLine2Delta->x, pLine2Delta->y, Coors1.x,
                                            Coors1.y, Coors2.x - Coors1.x, Coors2.y - Coors1.y) ||
        CCollision::Test2DLineAgainst2DLine(pLine2Start->x, pLine2Start->y, pLine2Delta->x, pLine2Delta->y, Coors2.x,
                                            Coors2.y, Coors3.x - Coors2.x, Coors3.y - Coors2.y) ||
        CCollision::Test2DLineAgainst2DLine(pLine2Start->x, pLine2Start->y, pLine2Delta->x, pLine2Delta->y, Coors3.x,
                                            Coors3.y, Coors4.x - Coors3.x, Coors4.y - Coors3.y) ||
        CCollision::Test2DLineAgainst2DLine(pLine2Start->x, pLine2Start->y, pLine2Delta->x, pLine2Delta->y, Coors4.x,
                                            Coors4.y, Coors1.x - Coors4.x, Coors1.y - Coors4.y))
    {
        return true;
    }

    Coors1 = *pLine2Start_Other;
    Coors2 = *pLine2Start_Other + *pLine2Delta_Other;
    Coors3 = DeltaVec + *pLine2Start_Other;
    Coors4 = DeltaVec + Coors2;

    if (CCollision::Test2DLineAgainst2DLine(pLine1Start->x, pLine1Start->y, pLine1Delta->x, pLine1Delta->y, Coors1.x,
                                            Coors1.y, Coors2.x - Coors1.x, Coors2.y - Coors1.y) ||
        CCollision::Test2DLineAgainst2DLine(pLine1Start->x, pLine1Start->y, pLine1Delta->x, pLine1Delta->y, Coors2.x,
                                            Coors2.y, Coors3.x - Coors2.x, Coors3.y - Coors2.y) ||
        CCollision::Test2DLineAgainst2DLine(pLine1Start->x, pLine1Start->y, pLine1Delta->x, pLine1Delta->y, Coors3.x,
                                            Coors3.y, Coors4.x - Coors3.x, Coors4.y - Coors3.y) ||
        CCollision::Test2DLineAgainst2DLine(pLine1Start->x, pLine1Start->y, pLine1Delta->x, pLine1Delta->y, Coors4.x,
                                            Coors4.y, Coors1.x - Coors4.x, Coors1.y - Coors4.y) ||
        CCollision::Test2DLineAgainst2DLine(pLine2Start->x, pLine2Start->y, pLine2Delta->x, pLine2Delta->y, Coors1.x,
                                            Coors1.y, Coors2.x - Coors1.x, Coors2.y - Coors1.y) ||
        CCollision::Test2DLineAgainst2DLine(pLine2Start->x, pLine2Start->y, pLine2Delta->x, pLine2Delta->y, Coors2.x,
                                            Coors2.y, Coors3.x - Coors2.x, Coors3.y - Coors2.y) ||
        CCollision::Test2DLineAgainst2DLine(pLine2Start->x, pLine2Start->y, pLine2Delta->x, pLine2Delta->y, Coors3.x,
                                            Coors3.y, Coors4.x - Coors3.x, Coors4.y - Coors3.y) ||
        CCollision::Test2DLineAgainst2DLine(pLine2Start->x, pLine2Start->y, pLine2Delta->x, pLine2Delta->y, Coors4.x,
                                            Coors4.y, Coors1.x - Coors4.x, Coors1.y - Coors4.y))
    {
        return true;
    }

    return false;
}

// The Line*/Line*_Other vectors are declared Start, Start, Delta, Delta: their stack slots follow the declaration order
// (Line1Start at the top), and the DWARF's listing (Line2Start, Line1Delta, Line1Start, Line2Delta) comes out the
// same from this order.
inline void CCarCtrl::WeaveForOtherCar(CEntity *pEntity, CVehicle *pVehicle, float *pLeftAngle, float *pRightAngle)
{
    CVehicle *pOtherCar;

    if (pVehicle->AutoPilot.Mission == CAutoPilot::MISSION_RAMPLAYER_CLOSE && FindPlayerVehicle(-1, false) == pEntity)
        return;
    if (pVehicle->AutoPilot.Mission == CAutoPilot::MISSION_RAMCAR_CLOSE && pVehicle->AutoPilot.pTargetEntity == pEntity)
        return;
    if (pVehicle->AutoPilot.Mission == CAutoPilot::MISSION_FOLLOWCAR_CLOSE &&
        (pVehicle->AutoPilot.pTargetEntity == pEntity ||
         (pEntity->GetIsTypeVehicle() && ((CVehicle *)pEntity)->m_nVehicleFlags.bPartOfConvoy)))
        return;
    if (pVehicle->AutoPilot.Mission == CAutoPilot::MISSION_KILLPED_CLOSE && pEntity->GetIsTypePed() &&
        ((CPed *)pEntity)->m_nPedFlags.bInVehicle &&
        ((CPed *)pEntity)->m_pMyVehicle == pVehicle->AutoPilot.pTargetEntity)
        return;

    pOtherCar = (CVehicle *)pEntity;

    if (pOtherCar->AutoPilot.Mission >= CAutoPilot::MISSION_PROTECTION_REAR &&
        pOtherCar->AutoPilot.Mission <= CAutoPilot::MISSION_ESCORT_FRONT &&
        pOtherCar->AutoPilot.pTargetEntity == pVehicle)
    {
        return;
    }

    float DiffX = pOtherCar->GetPosition().x - pVehicle->GetPosition().x;
    float DiffY = pOtherCar->GetPosition().y - pVehicle->GetPosition().y;

    // Only cars ahead of us matter
    if (DiffX * pVehicle->GetMatrix().xy + DiffY * pVehicle->GetMatrix().yy < 0.0f)
        return;

    // Our front or back edge (Line1) and right or left side (Line2), whichever faces the other car, and the other car's
    // edges facing us, each grown by 0.2 m
    CVector Line1Start, Line2Start, Line1Delta, Line2Delta;
    float DotProd1 = DiffX * pVehicle->GetMatrix().xy + DiffY * pVehicle->GetMatrix().yy;
    float DotProd2 = DiffX * pVehicle->GetMatrix().xx + DiffY * pVehicle->GetMatrix().yx;

    if (DotProd1 > 0.0f)
    {
        Line1Start = pVehicle->GetMatrix() *
                     CVector(CModelInfo::GetColModel(pVehicle->GetModelIndex()).GetBoundBoxMin().x - 0.2f,
                             CModelInfo::GetColModel(pVehicle->GetModelIndex()).GetBoundBoxMax().y + 0.2f, 0.0f);
    }
    else
    {
        Line1Start = pVehicle->GetMatrix() *
                     CVector(CModelInfo::GetColModel(pVehicle->GetModelIndex()).GetBoundBoxMin().x - 0.2f,
                             CModelInfo::GetColModel(pVehicle->GetModelIndex()).GetBoundBoxMin().y - 0.2f, 0.0f);
    }
    Line1Delta = Multiply3x3(pVehicle->GetMatrix(),
                             CVector(CModelInfo::GetColModel(pVehicle->GetModelIndex()).GetBoundBoxMax().x + 0.2f -
                                         CModelInfo::GetColModel(pVehicle->GetModelIndex()).GetBoundBoxMin().x - 0.2f,
                                     0.0f, 0.0f));

    if (DotProd2 > 0.0f)
    {
        Line2Start = pVehicle->GetMatrix() *
                     CVector(CModelInfo::GetColModel(pVehicle->GetModelIndex()).GetBoundBoxMax().x + 0.2f,
                             CModelInfo::GetColModel(pVehicle->GetModelIndex()).GetBoundBoxMin().y - 0.2f, 0.0f);
    }
    else
    {
        Line2Start = pVehicle->GetMatrix() *
                     CVector(CModelInfo::GetColModel(pVehicle->GetModelIndex()).GetBoundBoxMin().x - 0.2f,
                             CModelInfo::GetColModel(pVehicle->GetModelIndex()).GetBoundBoxMin().y - 0.2f, 0.0f);
    }
    Line2Delta = Multiply3x3(pVehicle->GetMatrix(),
                             CVector(0.0f,
                                     CModelInfo::GetColModel(pVehicle->GetModelIndex()).GetBoundBoxMax().y + 0.2f -
                                         CModelInfo::GetColModel(pVehicle->GetModelIndex()).GetBoundBoxMin().y - 0.2f,
                                     0.0f));

    CVector Line1Start_Other, Line2Start_Other, Line1Delta_Other, Line2Delta_Other;
    DotProd1 = DiffX * pOtherCar->GetMatrix().xy + DiffY * pOtherCar->GetMatrix().yy;
    DotProd2 = DiffX * pOtherCar->GetMatrix().xx + DiffY * pOtherCar->GetMatrix().yx;

    if (DotProd1 < 0.0f)
    {
        Line1Start_Other = pOtherCar->GetMatrix() *
                           CVector(CModelInfo::GetColModel(pOtherCar->GetModelIndex()).GetBoundBoxMin().x - 0.2f,
                                   CModelInfo::GetColModel(pOtherCar->GetModelIndex()).GetBoundBoxMax().y + 0.2f, 0.0f);
    }
    else
    {
        Line1Start_Other = pOtherCar->GetMatrix() *
                           CVector(CModelInfo::GetColModel(pOtherCar->GetModelIndex()).GetBoundBoxMin().x - 0.2f,
                                   CModelInfo::GetColModel(pOtherCar->GetModelIndex()).GetBoundBoxMin().y - 0.2f, 0.0f);
    }
    Line1Delta_Other =
        Multiply3x3(pOtherCar->GetMatrix(),
                    CVector(CModelInfo::GetColModel(pOtherCar->GetModelIndex()).GetBoundBoxMax().x + 0.2f -
                                CModelInfo::GetColModel(pOtherCar->GetModelIndex()).GetBoundBoxMin().x - 0.2f,
                            0.0f, 0.0f));

    if (DotProd2 < 0.0f)
    {
        Line2Start_Other = pOtherCar->GetMatrix() *
                           CVector(CModelInfo::GetColModel(pOtherCar->GetModelIndex()).GetBoundBoxMax().x + 0.2f,
                                   CModelInfo::GetColModel(pOtherCar->GetModelIndex()).GetBoundBoxMin().y - 0.2f, 0.0f);
    }
    else
    {
        Line2Start_Other = pOtherCar->GetMatrix() *
                           CVector(CModelInfo::GetColModel(pOtherCar->GetModelIndex()).GetBoundBoxMin().x - 0.2f,
                                   CModelInfo::GetColModel(pOtherCar->GetModelIndex()).GetBoundBoxMin().y - 0.2f, 0.0f);
    }
    Line2Delta_Other =
        Multiply3x3(pOtherCar->GetMatrix(),
                    CVector(0.0f,
                            CModelInfo::GetColModel(pOtherCar->GetModelIndex()).GetBoundBoxMax().y + 0.2f -
                                CModelInfo::GetColModel(pOtherCar->GetModelIndex()).GetBoundBoxMin().y - 0.2f,
                            0.0f));

    bool bSwapRound;
    bSwapRound = CModelInfo::GetColModel(pVehicle->GetModelIndex()).GetBoundBoxMax().x <
                 CModelInfo::GetColModel(pOtherCar->GetModelIndex()).GetBoundBoxMax().x;

    float OurMoveSpeed;
    OurMoveSpeed = CMaths::Sqrt(pVehicle->m_vecMoveSpeed.x * pVehicle->m_vecMoveSpeed.x +
                                pVehicle->m_vecMoveSpeed.y * pVehicle->m_vecMoveSpeed.y);

    // Turn each free angle outwards 6 degrees at a time (at most 8 times) until we'd miss the other car
    Int32 Tests;
    Tests = 0;
    while (Tests < AVOID_ANGLE_TESTS &&
           TestForThisAngle(*pLeftAngle, &Line1Start, &Line1Delta, &Line2Start, &Line2Delta, &Line1Start_Other,
                            &Line1Delta_Other, &Line2Start_Other, &Line2Delta_Other, pOtherCar->m_vecMoveSpeed.x,
                            pOtherCar->m_vecMoveSpeed.y, OurMoveSpeed, bSwapRound))
    {
        *pLeftAngle -= AVOID_ANGLE_STEP;
        if (*pLeftAngle < 0.0f)
            *pLeftAngle += TWOPI;
        Tests++;
    }

    Tests = 0;
    while (Tests < AVOID_ANGLE_TESTS &&
           TestForThisAngle(*pRightAngle, &Line1Start, &Line1Delta, &Line2Start, &Line2Delta, &Line1Start_Other,
                            &Line1Delta_Other, &Line2Start_Other, &Line2Delta_Other, pOtherCar->m_vecMoveSpeed.x,
                            pOtherCar->m_vecMoveSpeed.y, OurMoveSpeed, bSwapRound))
    {
        *pRightAngle += AVOID_ANGLE_STEP;
        if (*pRightAngle > TWOPI)
            *pRightAngle -= TWOPI;
        Tests++;
    }
}

void CCarCtrl::WeaveThroughPedsSectorList(CPtrList &list, CVehicle *pVehicle, CPhysical *pException, float MinX,
                                          float MinY, float MaxX, float MaxY, float *pLeftAngle, float *pRightAngle)
{
    CPtrNode *pNode = list.GetHeadPtr();

    while (pNode)
    {
        CEntity *pEntity = (CEntity *)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pEntity->GetScanCode() != CWorld::GetCurrentScanCode() && pEntity->GetUsesCollision() &&
            pEntity != pException)
        {
            pEntity->SetScanCode(CWorld::GetCurrentScanCode());

            if (pEntity->GetPosition().x > MinX && pEntity->GetPosition().x < MaxX && pEntity->GetPosition().y > MinY &&
                pEntity->GetPosition().y < MaxY && ABS(pEntity->GetPosition().z - pVehicle->GetPosition().z) < 4.0f)
            {
                if (((CPed *)pEntity)->m_pEntityStandingOn != pVehicle &&
                    ((CPed *)pEntity)->m_pAttachToEntity != pVehicle)
                {
                    WeaveForPed(pEntity, pVehicle, pLeftAngle, pRightAngle);
                }
            }
        }
    }
}

inline void CCarCtrl::WeaveForPed(CEntity *pEntity, CVehicle *pVehicle, float *pLeftAngle, float *pRightAngle)
{
    float DiffX, DiffY, Distance, Orientation;
    float BlockedRange;
    float AngleDiff;
    float ProjectedSize;

    if (pVehicle->AutoPilot.Mission == CAutoPilot::MISSION_RAMPLAYER_CLOSE && FindPlayerPed(-1) == pEntity)
        return;
    if (pVehicle->AutoPilot.Mission == CAutoPilot::MISSION_KILLPED_CLOSE &&
        pVehicle->AutoPilot.pTargetEntity == pEntity)
        return;

    DiffX = pEntity->GetPosition().x - pVehicle->GetPosition().x;
    DiffY = pEntity->GetPosition().y - pVehicle->GetPosition().y;

    Orientation = CGeneral::GetATanOfXY(DiffX, DiffY);

    Distance = CMaths::Sqrt(DiffX * DiffX + DiffY * DiffY);

    if (Distance < 1.0f)
        return;

    ProjectedSize = 0.8f;
    ProjectedSize += CModelInfo::GetColModel(pVehicle->GetModelIndex()).GetBoundBoxMax().x * 2.4f;

    // the angle (roughly, in radians) the ped blocks at this distance: push the free angles out of it
    BlockedRange = ProjectedSize / Distance;

    AngleDiff = Orientation - *pLeftAngle;
    while (AngleDiff < -PI)
        AngleDiff += TWOPI;
    while (AngleDiff > PI)
        AngleDiff -= TWOPI;
    if (ABS(AngleDiff) < BlockedRange * 0.5f)
    {
        *pLeftAngle = Orientation - BlockedRange * 0.5f;
        while (*pLeftAngle < -PI)
        {
            *pLeftAngle += TWOPI;
        }
    }

    AngleDiff = Orientation - *pRightAngle;
    while (AngleDiff < -PI)
        AngleDiff += TWOPI;
    while (AngleDiff > PI)
        AngleDiff -= TWOPI;
    if (ABS(AngleDiff) < BlockedRange * 0.5f)
    {
        *pRightAngle = Orientation + BlockedRange * 0.5f;
        while (*pRightAngle > PI)
        {
            *pRightAngle -= TWOPI;
        }
    }
}

void CCarCtrl::WeaveThroughObjectsSectorList(CPtrList &list, CVehicle *pVehicle, float MinX, float MinY, float MaxX,
                                             float MaxY, float *pLeftAngle, float *pRightAngle)
{
    CPtrNode *pNode = list.GetHeadPtr();

    while (pNode)
    {
        CEntity *pEntity = (CEntity *)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pEntity->GetScanCode() != CWorld::GetCurrentScanCode() && pEntity->GetUsesCollision())
        {
            pEntity->SetScanCode(CWorld::GetCurrentScanCode());

            if (pEntity->GetPosition().x > MinX && pEntity->GetPosition().x < MaxX && pEntity->GetPosition().y > MinY &&
                pEntity->GetPosition().y < MaxY && ABS(pEntity->GetPosition().z - pVehicle->GetPosition().z) < 8.0f &&
                pEntity->GetMatrix().GetUp().z > 0.9f)
            {
                WeaveForObject(pEntity, pVehicle, pLeftAngle, pRightAngle);
            }
        }
    }
}

inline void CCarCtrl::WeaveForObject(CEntity *pEntity, CVehicle *pVehicle, float *pLeftAngle, float *pRightAngle)
{
    float DiffX, DiffY, Distance, Orientation;
    float BlockedRange;
    float AngleDiff;
    float ProjectedSize;
    CVector CenterPoint;
    CVector CollPoint;

    // Cars only weave round traffic lights, street lights and trees: where each one's pole stands in its model
    if (pEntity->GetModelIndex() == MI_TRAFFICLIGHTS)
    {
        CenterPoint.x = 2.957f;
        CenterPoint.y = 0.147f;
    }
    else if (pEntity->GetModelIndex() == MI_SINGLESTREETLIGHTS1)
    {
        CenterPoint.x = 0.744f;
        CenterPoint.y = 0.0f;
    }
    else if (pEntity->GetModelIndex() == MI_SINGLESTREETLIGHTS2)
    {
        CenterPoint.x = 0.043f;
        CenterPoint.y = 0.0f;
    }
    else if (pEntity->GetModelIndex() == MI_SINGLESTREETLIGHTS3)
    {
        CenterPoint.x = 1.143f;
        CenterPoint.y = 0.145f;
    }
    else if (pEntity->GetModelIndex() == MI_DOUBLESTREETLIGHTS)
    {
        CenterPoint.x = 0.0f;
        CenterPoint.y = -0.048f;
    }
    else if (((CAtomicModelInfo *)CModelInfo::GetModelInfo(pEntity->GetModelIndex()))->GetIsAnyTree())
    {
        CenterPoint.x = 0.0f;
        CenterPoint.y = 0.0f;
    }
    else
    {
        return;
    }

    CollPoint = pEntity->GetPosition();
    // GetForward()/GetRight() (the members' columns, 4794:67 and :119, fit them; arm64 keeps the transform's
    // address in a register for every AllocateMatrix path)
    CollPoint.x +=
        CenterPoint.y * pEntity->GetMatrix().GetForward().x + CenterPoint.x * pEntity->GetMatrix().GetRight().x;
    CollPoint.y +=
        CenterPoint.y * pEntity->GetMatrix().GetForward().y + CenterPoint.x * pEntity->GetMatrix().GetRight().y;

    DiffX = CollPoint.x - pVehicle->GetPosition().x;
    DiffY = CollPoint.y - pVehicle->GetPosition().y;

    Orientation = CGeneral::GetATanOfXY(DiffX, DiffY);

    Distance = CMaths::Sqrt(DiffX * DiffX + DiffY * DiffY);

    ProjectedSize = 0.3f;
    ProjectedSize += CModelInfo::GetColModel(pVehicle->GetModelIndex()).GetBoundBoxMax().x * 2.4f;

    BlockedRange = ProjectedSize / Distance;

    AngleDiff = Orientation - *pLeftAngle;
    while (AngleDiff < -PI)
        AngleDiff += TWOPI;
    while (AngleDiff > PI)
        AngleDiff -= TWOPI;
    if (ABS(AngleDiff) < BlockedRange * 0.5f)
    {
        *pLeftAngle = Orientation - BlockedRange * 0.5f;
        while (*pLeftAngle < -PI)
        {
            *pLeftAngle += TWOPI;
        }
    }

    AngleDiff = Orientation - *pRightAngle;
    while (AngleDiff < -PI)
        AngleDiff += TWOPI;
    while (AngleDiff > PI)
        AngleDiff -= TWOPI;
    if (ABS(AngleDiff) < BlockedRange * 0.5f)
    {
        *pRightAngle = Orientation + BlockedRange * 0.5f;
        while (*pRightAngle > PI)
        {
            *pRightAngle -= TWOPI;
        }
    }
}

bool CCarCtrl::PickNextNodeAccordingStrategy(CVehicle *pVehicle)
{
    pVehicle->AutoPilot.SpeedFromNodes = ThePaths.FindNodePointer(pVehicle->AutoPilot.NewNode)->Speed;
    switch (ThePaths.FindNodePointer(pVehicle->AutoPilot.NewNode)->SpecialFunction)
    {
    case CPathNode::SPECIAL_DRIVE_THROUGH:
    case CPathNode::SPECIAL_DRIVE_THROUGH_WINDOW:
        pVehicle->AutoPilot.SpeedFromNodes = -1;
        break;
    }

    switch (pVehicle->AutoPilot.Mission)
    {
    case CAutoPilot::MISSION_RAMPLAYER_FARAWAY:
    case CAutoPilot::MISSION_BLOCKPLAYER_FARAWAY:
    case CAutoPilot::MISSION_APPROACHPLAYER_FARAWAY:
        return PickNextNodeToChaseCar(pVehicle, FindPlayerCoors(-1).x, FindPlayerCoors(-1).y, FindPlayerCoors(-1).z,
                                      FindPlayerVehicle(-1, false));
    case CAutoPilot::MISSION_RAMCAR_FARAWAY:
    case CAutoPilot::MISSION_BLOCKCAR_FARAWAY:
    case CAutoPilot::MISSION_FOLLOWCAR_FARAWAY:
    case CAutoPilot::MISSION_KILLPED_FARAWAY:
    case CAutoPilot::MISSION_DO_DRIVEBY_FARAWAY:
    case CAutoPilot::MISSION_ESCORT_LEFT_FARAWAY:
    case CAutoPilot::MISSION_ESCORT_RIGHT_FARAWAY:
    case CAutoPilot::MISSION_ESCORT_REAR_FARAWAY:
    case CAutoPilot::MISSION_ESCORT_FRONT_FARAWAY:
        return PickNextNodeToChaseCar(pVehicle, pVehicle->AutoPilot.pTargetEntity->GetPosition().x,
                                      pVehicle->AutoPilot.pTargetEntity->GetPosition().y,
                                      pVehicle->AutoPilot.pTargetEntity->GetPosition().z,
                                      (CVehicle *)pVehicle->AutoPilot.pTargetEntity);
    case CAutoPilot::MISSION_GOTOCOORDINATES:
    case CAutoPilot::MISSION_GOTOCOORDINATES_ACCURATE:
        return PickNextNodeToFollowPath(pVehicle);
    default:
        PickNextNodeRandomly(pVehicle);
        return false;
    }
}

// The parking cases each end with their own FindObjectsKindaColliding test; clang tail-merges the two, keeping the
// parallel case's copy, so the DWARF has a single inlined GetCoors for that call, as the original's (tools/dwcmp.py
// --inlined finds no difference).
bool CCarCtrl::IsThisAnAppropriateNode(CVehicle *pVehicle, CNodeAddress VeryOldNode, CNodeAddress OldNode,
                                       CNodeAddress CandidateNode, bool bGoingAgainstTraffic,
                                       bool bGoingDownOneWayStreet)
{
    Int16 Num;

    if (!ThePaths.IsRegionLoaded(CandidateNode))
        return false;

    if (VeryOldNode == CandidateNode)
        return false;

    CPathNode *pOldNode;
    CPathNode *pCandidateNode;

    pOldNode = ThePaths.FindNodePointer(OldNode);
    pCandidateNode = ThePaths.FindNodePointer(CandidateNode);
    if (pOldNode->WaterNode != pCandidateNode->WaterNode)
    {
        if (pVehicle->GetModelIndex() != MODEL_VORTEX)  // the hovercraft crosses between land and water
            return false;
    }

    switch (pCandidateNode->SpecialFunction)
    {
    case CPathNode::SPECIAL_PARKING_PARALLEL:
        if (pVehicle->GetVehicleCreatedBy() == MISSION_VEHICLE)
            return false;
        if (pVehicle->pDriver && pVehicle->pDriver->GetCharCreatedBy() == MISSION_CHAR)
            return false;
        if (((CVehicleModelInfo *)CModelInfo::GetModelInfo(pVehicle->GetModelIndex()))->GetVehicleList() ==
            CARRATING_BIG)
            return false;

        if (!bGoingAgainstTraffic)
        {
            if (CrossProduct(pCandidateNode->GetCoors() - pOldNode->GetCoors(),
                             pCandidateNode->GetCoors() - pVehicle->GetPosition())
                    .z < 0.0f)
                return false;
        }

        if (pVehicle->IsLawEnforcementVehicle())
            return false;
        if (((CVehicleModelInfo *)CModelInfo::GetModelInfo(pVehicle->GetModelIndex()))->GetVehicleList() ==
            CARRATING_BIG)
            return false;
        if (pVehicle->pDriver && pVehicle->pDriver->GetPedType() == PEDTYPE_CRIMINAL)
            return false;

        if (IsAnyoneParking())
            return false;

        CWorld::FindObjectsKindaColliding(pCandidateNode->GetCoors(), 5.0f, true, &Num, 2, NULL, false, true, false,
                                          false, false);
        if (Num)
            return false;
        return true;

    case CPathNode::SPECIAL_PARKING_PERPENDICULAR:
        if (pVehicle->GetVehicleCreatedBy() == MISSION_VEHICLE)
            return false;
        if (pVehicle->pDriver && pVehicle->pDriver->GetCharCreatedBy() == MISSION_CHAR)
            return false;

        if (!bGoingAgainstTraffic)
        {
            if (DotProduct(pVehicle->GetRight(), pCandidateNode->GetCoors() - pVehicle->GetPosition()) < 0.0f)
                return false;
        }

        if (pVehicle->IsLawEnforcementVehicle())
            return false;
        if (((CVehicleModelInfo *)CModelInfo::GetModelInfo(pVehicle->GetModelIndex()))->GetVehicleList() ==
            CARRATING_BIG)
            return false;
        if (pVehicle->pDriver && pVehicle->pDriver->GetPedType() == PEDTYPE_CRIMINAL)
            return false;

        if (IsAnyoneParking())
            return false;

        CWorld::FindObjectsKindaColliding(pCandidateNode->GetCoors(), 5.0f, true, &Num, 2, NULL, false, true, false,
                                          false, false);
        if (Num)
            return false;
        return true;

    case CPathNode::SPECIAL_DRIVE_THROUGH:
    case CPathNode::SPECIAL_DRIVE_THROUGH_WINDOW:
        if (bGoingAgainstTraffic)
            return false;
        if (CModelInfo::GetColModel(pVehicle->GetModelIndex()).GetBoundBoxMax().z > 1.5f ||
            CModelInfo::GetColModel(pVehicle->GetModelIndex()).GetBoundBoxMax().x > 2.0f ||
            CModelInfo::GetColModel(pVehicle->GetModelIndex()).GetBoundBoxMax().y > 4.0f)
        {
            return false;
        }
        break;

    case CPathNode::SPECIAL_DELIVERIES:
    case CPathNode::SPECIAL_DELIVERIES_UNLOAD:
        if (bGoingAgainstTraffic)
            return false;
        if (CModelInfo::GetColModel(pVehicle->GetModelIndex()).GetBoundBoxMax().z < 2.0f)
            return false;
        break;
    }

    if (pVehicle->GetVehicleCreatedBy() == MISSION_VEHICLE &&
        pVehicle->AutoPilot.Mission == CAutoPilot::MISSION_CRUISE && pCandidateNode->DontWanderHere &&
        !pOldNode->DontWanderHere)
    {
        return false;
    }

    if (pCandidateNode->OnDeadEnd && !pOldNode->OnDeadEnd)
        return false;
    return !((pCandidateNode->SwitchedOff && !pOldNode->SwitchedOff) || bGoingAgainstTraffic);
}

void CCarCtrl::PickNextNodeRandomly(CVehicle *pVehicle)
{
    Int32 Loop;
    CNodeAddress FromNode, CurrNode;
    CLinkAddress TempLink, FoundNewLink;
    Int32 Neighbours, RandomNeighbour, LanesToChooseFrom;
    float NewDirX, NewDirY, OldDirX, OldDirY;
    UInt8 AllowedDirs, PathDirection;
    bool bComingOutOfOneWayStreet, bSharpTurn, bGoingIntoOneWayStreet, GoingAgainstTraffic;
    float OldLaneOffset, NewLaneOffset;

    if (pVehicle->ForcedRandomSeed)
        CGeneral::SetRandomSeed(pVehicle->ForcedRandomSeed);

    if (!ThePaths.IsRegionLoaded(pVehicle->AutoPilot.OldNode) ||
        !ThePaths.IsRegionLoaded(pVehicle->AutoPilot.NewNode) || !ThePaths.IsRegionLoaded(pVehicle->AutoPilot.NewLink))
    {
        return;
    }

    FromNode = pVehicle->AutoPilot.OldNode;
    CurrNode = pVehicle->AutoPilot.NewNode;

    Neighbours = ThePaths.FindNodePointer(CurrNode)->NumberAdjNodes;

    // are we coming out of a one way street? and how many lanes does the link we're on have?
    bComingOutOfOneWayStreet = false;
    if (ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->Node1 == CurrNode)
    {
        if (ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->LanesFro == 0)
            bComingOutOfOneWayStreet = true;
        LanesToChooseFrom = ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->LanesTo;
    }
    else
    {
        if (ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->LanesTo == 0)
            bComingOutOfOneWayStreet = true;
        LanesToChooseFrom = ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->LanesFro;
    }

    // the directions we can go in depend on the lane we're in: the innermost lane (0) may turn left, the outermost
    // one right, and straight on is allowed on roads of up to two lanes, from a middle lane or when neither turn is
    AllowedDirs = 0;
    if (pVehicle->AutoPilot.NewLane == 0)
        AllowedDirs |= PATHDIR_LEFT;
    if (pVehicle->AutoPilot.NewLane == LanesToChooseFrom - 1)
        AllowedDirs |= PATHDIR_RIGHT;
    if (LanesToChooseFrom < 3 || AllowedDirs == 0)
        AllowedDirs |= PATHDIR_STRAIGHT;

    pVehicle->AutoPilot.VeryOldNode = pVehicle->AutoPilot.OldNode;
    pVehicle->AutoPilot.OldNode = pVehicle->AutoPilot.NewNode;

    if (ThisVehicleShouldTryNotToTurn(pVehicle))
        AllowedDirs = PATHDIR_STRAIGHT;

    InitSequence(Neighbours);

    bool bHappyWithNode = false;

    // first try: a node in an allowed direction that doesn't take us the wrong way down a one way street
    for (Loop = 0; Loop < Neighbours; Loop++)
    {
        RandomNeighbour = FindSequenceElement(Loop);
        pVehicle->AutoPilot.NewNode =
            ThePaths.pAdjacentNodes[CurrNode.GetRegion()]
                                   [ThePaths.FindNodePointer(CurrNode)->IndexAdjacentNodes + RandomNeighbour];

        if (ThePaths.IsRegionLoaded(pVehicle->AutoPilot.NewNode))
        {
            PathDirection =
                FindPathDirection(FromNode, pVehicle->AutoPilot.OldNode, pVehicle->AutoPilot.NewNode, &bSharpTurn);

            TempLink =
                ThePaths.pAdjacentLinks[CurrNode.GetRegion()]
                                       [ThePaths.FindNodePointer(CurrNode)->IndexAdjacentNodes + RandomNeighbour];

            if (ThePaths.IsRegionLoaded(TempLink))
            {
                if (pVehicle->GetStatus() != STATUS_SIMPLE || !bSharpTurn)
                {
                    bGoingIntoOneWayStreet = false;
                    GoingAgainstTraffic = false;
                    if (ThePaths.FindLinkPointer(TempLink)->Node1 == CurrNode)
                    {
                        if (ThePaths.FindLinkPointer(TempLink)->LanesFro == 0)
                            GoingAgainstTraffic = true;
                        if (ThePaths.FindLinkPointer(TempLink)->LanesTo == 0)
                            bGoingIntoOneWayStreet = true;
                    }
                    else
                    {
                        if (ThePaths.FindLinkPointer(TempLink)->LanesTo == 0)
                            GoingAgainstTraffic = true;
                        if (ThePaths.FindLinkPointer(TempLink)->LanesFro == 0)
                            bGoingIntoOneWayStreet = true;
                    }

                    if (IsThisAnAppropriateNode(pVehicle, FromNode, CurrNode, pVehicle->AutoPilot.NewNode,
                                                GoingAgainstTraffic, false) &&
                        (PathDirection & AllowedDirs) && (!bGoingIntoOneWayStreet || !bComingOutOfOneWayStreet))
                    {
                        bHappyWithNode = true;
                        FoundNewLink = TempLink;
                        break;
                    }
                }
            }
        }
    }

    if (!bHappyWithNode)
        // second try: any node that doesn't take us back or against the traffic, avoiding switched off nodes
        for (Loop = 0; Loop < Neighbours; Loop++)
        {
            RandomNeighbour = FindSequenceElement(Loop);
            pVehicle->AutoPilot.NewNode =
                ThePaths.pAdjacentNodes[CurrNode.GetRegion()]
                                       [ThePaths.FindNodePointer(CurrNode)->IndexAdjacentNodes + RandomNeighbour];

            if (ThePaths.IsRegionLoaded(pVehicle->AutoPilot.NewNode))
            {
                PathDirection =
                    FindPathDirection(FromNode, pVehicle->AutoPilot.OldNode, pVehicle->AutoPilot.NewNode, &bSharpTurn);

                TempLink =
                    ThePaths.pAdjacentLinks[CurrNode.GetRegion()]
                                           [ThePaths.FindNodePointer(CurrNode)->IndexAdjacentNodes + RandomNeighbour];

                if (ThePaths.IsRegionLoaded(TempLink))
                {
                    bGoingIntoOneWayStreet = false;
                    GoingAgainstTraffic = false;
                    if (ThePaths.FindLinkPointer(TempLink)->Node1 == CurrNode)
                    {
                        if (ThePaths.FindLinkPointer(TempLink)->LanesFro == 0)
                            GoingAgainstTraffic = true;
                        if (ThePaths.FindLinkPointer(TempLink)->LanesTo == 0)
                            bGoingIntoOneWayStreet = true;
                    }
                    else
                    {
                        if (ThePaths.FindLinkPointer(TempLink)->LanesTo == 0)
                            GoingAgainstTraffic = true;
                        if (ThePaths.FindLinkPointer(TempLink)->LanesFro == 0)
                            bGoingIntoOneWayStreet = true;
                    }

                    if (pVehicle->AutoPilot.NewNode != FromNode && !GoingAgainstTraffic &&
                        (!ThePaths.FindNodePointer(pVehicle->AutoPilot.NewNode)->SwitchedOff ||
                         ThePaths.FindNodePointer(FromNode)->SwitchedOff))
                    {
                        bHappyWithNode = true;
                        FoundNewLink = TempLink;
                        break;
                    }
                }
            }
        }

    if (!bHappyWithNode)
        // third try: any node that doesn't take us back or against the traffic
        for (Loop = 0; Loop < Neighbours; Loop++)
        {
            RandomNeighbour = FindSequenceElement(Loop);
            pVehicle->AutoPilot.NewNode =
                ThePaths.pAdjacentNodes[CurrNode.GetRegion()]
                                       [ThePaths.FindNodePointer(CurrNode)->IndexAdjacentNodes + RandomNeighbour];

            if (ThePaths.IsRegionLoaded(pVehicle->AutoPilot.NewNode))
            {
                PathDirection =
                    FindPathDirection(FromNode, pVehicle->AutoPilot.OldNode, pVehicle->AutoPilot.NewNode, &bSharpTurn);

                TempLink =
                    ThePaths.pAdjacentLinks[CurrNode.GetRegion()]
                                           [ThePaths.FindNodePointer(CurrNode)->IndexAdjacentNodes + RandomNeighbour];

                if (ThePaths.IsRegionLoaded(TempLink))
                {
                    bGoingIntoOneWayStreet = false;
                    GoingAgainstTraffic = false;
                    if (ThePaths.FindLinkPointer(TempLink)->Node1 == CurrNode)
                    {
                        if (ThePaths.FindLinkPointer(TempLink)->LanesFro == 0)
                            GoingAgainstTraffic = true;
                        if (ThePaths.FindLinkPointer(TempLink)->LanesTo == 0)
                            bGoingIntoOneWayStreet = true;
                    }
                    else
                    {
                        if (ThePaths.FindLinkPointer(TempLink)->LanesTo == 0)
                            GoingAgainstTraffic = true;
                        if (ThePaths.FindLinkPointer(TempLink)->LanesFro == 0)
                            bGoingIntoOneWayStreet = true;
                    }

                    if (pVehicle->AutoPilot.NewNode != FromNode && !GoingAgainstTraffic)
                    {
                        bHappyWithNode = true;
                        FoundNewLink = TempLink;
                        break;
                    }
                }
            }
        }

    if (!bHappyWithNode)
    {
        // nowhere to go: turn around
        pVehicle->AutoPilot.NewNode = FromNode;
        FoundNewLink = pVehicle->AutoPilot.NewLink;
    }

    // turning around (not the player's car): switch to real physics
    if (FindPlayerVehicle(-1, false) != pVehicle && pVehicle->AutoPilot.NewNode == FromNode &&
        pVehicle->GetStatus() != STATUS_PHYSICS)
    {
        SwitchVehicleToRealPhysics(pVehicle);
    }

    switch (ThePaths.FindNodePointer(pVehicle->AutoPilot.NewNode)->SpecialFunction)
    {
    case CPathNode::SPECIAL_PARKING_PARALLEL:
        SwitchVehicleToRealPhysics(pVehicle);
        pVehicle->AutoPilot.DrivingMode = CAutoPilot::DRIVINGMODE_STOPFORCARS;
        pVehicle->AutoPilot.Mission = CAutoPilot::MISSION_PARK_PARALLEL;
        break;
    case CPathNode::SPECIAL_PARKING_PERPENDICULAR:
        SwitchVehicleToRealPhysics(pVehicle);
        pVehicle->AutoPilot.DrivingMode = CAutoPilot::DRIVINGMODE_STOPFORCARS;
        pVehicle->AutoPilot.Mission = CAutoPilot::MISSION_PARK_PERPENDICULAR;
        break;
    case CPathNode::SPECIAL_DELIVERIES_UNLOAD:
        pVehicle->AutoPilot.TempAction = CAutoPilot::TEMPACT_WAIT;
        pVehicle->AutoPilot.TempActionFinish = CTimer::GetTimeInMilliseconds() + DELIVERIES_UNLOAD_WAIT_MS;
        if (pVehicle->GetStatus() == STATUS_SIMPLE)
        {
            pVehicle->AutoPilot.ModifySpeed(0.0f);
        }
        break;
    }

    if (ThePaths.FindNodePointer(pVehicle->AutoPilot.OldNode)->SpecialFunction ==
        CPathNode::SPECIAL_DRIVE_THROUGH_WINDOW)
    {
        // stop at the drive through window (not mission cars)
        if (pVehicle->GetVehicleCreatedBy() != MISSION_VEHICLE)
        {
            pVehicle->AutoPilot.TempAction = CAutoPilot::TEMPACT_WAIT;
            pVehicle->AutoPilot.TempActionFinish = CTimer::GetTimeInMilliseconds() + 4500;
            if (pVehicle->GetStatus() == STATUS_SIMPLE)
            {
                pVehicle->AutoPilot.ModifySpeed(0.0f);
            }
        }
    }

    // written out, not +=: the add takes TimeToGetToNextLink first (loaded second), as in the original
    pVehicle->AutoPilot.TimeToLeaveLink = pVehicle->AutoPilot.TimeToLeaveLink + pVehicle->AutoPilot.TimeToGetToNextLink;

    pVehicle->AutoPilot.VeryOldLink = pVehicle->AutoPilot.OldLink;
    pVehicle->AutoPilot.OldLink = pVehicle->AutoPilot.NewLink;
    pVehicle->AutoPilot.InvertDirVeryOldLink = pVehicle->AutoPilot.InvertDirOldLink;
    pVehicle->AutoPilot.InvertDirOldLink = pVehicle->AutoPilot.InvertDirNewLink;
    pVehicle->AutoPilot.OldLane = pVehicle->AutoPilot.NewLane;
    pVehicle->AutoPilot.NewLink = FoundNewLink;

    if (CurrNode < pVehicle->AutoPilot.NewNode)
    {
        pVehicle->AutoPilot.InvertDirNewLink = -1;
        if (ThePaths.IsRegionLoaded(pVehicle->AutoPilot.NewLink))
            LanesToChooseFrom = ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->LanesFro;
        else
            LanesToChooseFrom = 1;
    }
    else
    {
        pVehicle->AutoPilot.InvertDirNewLink = 1;
        if (ThePaths.IsRegionLoaded(pVehicle->AutoPilot.NewLink))
            LanesToChooseFrom = ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->LanesTo;
        else
            LanesToChooseFrom = 1;
    }

    OldDirX = DIRB_TO_FLT(ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->DirXb) *
              pVehicle->AutoPilot.InvertDirOldLink;
    OldDirY = DIRB_TO_FLT(ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->DirYb) *
              pVehicle->AutoPilot.InvertDirOldLink;
    NewDirX = DIRB_TO_FLT(ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->DirXb) *
              pVehicle->AutoPilot.InvertDirNewLink;
    NewDirY = DIRB_TO_FLT(ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->DirYb) *
              pVehicle->AutoPilot.InvertDirNewLink;

    // change lanes now and then on long links
    if ((ThePaths.FindNodePointer(pVehicle->AutoPilot.NewNode)->GetCoors().x -
         ThePaths.FindNodePointer(pVehicle->AutoPilot.OldNode)->GetCoors().x) *
                (ThePaths.FindNodePointer(pVehicle->AutoPilot.NewNode)->GetCoors().x -
                 ThePaths.FindNodePointer(pVehicle->AutoPilot.OldNode)->GetCoors().x) +
            (ThePaths.FindNodePointer(pVehicle->AutoPilot.NewNode)->GetCoors().y -
             ThePaths.FindNodePointer(pVehicle->AutoPilot.OldNode)->GetCoors().y) *
                (ThePaths.FindNodePointer(pVehicle->AutoPilot.NewNode)->GetCoors().y -
                 ThePaths.FindNodePointer(pVehicle->AutoPilot.OldNode)->GetCoors().y) >
        16.0f * 16.0f)
    {
        pVehicle->AutoPilot.LaneChangeCounter--;

        if (pVehicle->AutoPilot.LaneChangeCounter == 0)
        {
            pVehicle->AutoPilot.LaneChangeCounter = (CGeneral::GetRandomNumber() & 3) + 4;

            pVehicle->AutoPilot.NewLane += CGeneral::GetRandomTrueFalse() ? 1 : -1;
        }
    }

    pVehicle->AutoPilot.NewLane = MIN(pVehicle->AutoPilot.NewLane, LanesToChooseFrom - 1);
    pVehicle->AutoPilot.NewLane = MAX(pVehicle->AutoPilot.NewLane, 0);

    if (pVehicle->AutoPilot.bAlwaysInFastLane)
        pVehicle->AutoPilot.NewLane = 0;
    else if (pVehicle->AutoPilot.bAlwaysInSlowLane)
        pVehicle->AutoPilot.NewLane = MAX(LanesToChooseFrom - 1, 0);

    if (pVehicle->GetStatus() == STATUS_SIMPLE)
    {
        // clang-format off
        OldLaneOffset = LANE_WIDTH * (pVehicle->AutoPilot.OldLane + ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->OneWayLaneOffset());
        NewLaneOffset = LANE_WIDTH * (pVehicle->AutoPilot.NewLane + ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->OneWayLaneOffset());
        // clang-format on

        pVehicle->AutoPilot.TimeToGetToNextLink =
            (1000.0f / pVehicle->AutoPilot.ActualSpeed) *
            CCurves::CalcSpeedScaleFactor(
                CVector(ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->GetCoorsX() + OldLaneOffset * OldDirY,
                        ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->GetCoorsY() - OldLaneOffset * OldDirX,
                        0.0f),
                CVector(ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->GetCoorsX() + NewLaneOffset * NewDirY,
                        ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->GetCoorsY() - NewLaneOffset * NewDirX,
                        0.0f),
                DIRB_TO_FLT(ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->DirXb) *
                    pVehicle->AutoPilot.InvertDirOldLink,
                DIRB_TO_FLT(ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->DirYb) *
                    pVehicle->AutoPilot.InvertDirOldLink,
                DIRB_TO_FLT(ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->DirXb) *
                    pVehicle->AutoPilot.InvertDirNewLink,
                DIRB_TO_FLT(ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->DirYb) *
                    pVehicle->AutoPilot.InvertDirNewLink);

        pVehicle->AutoPilot.TimeToGetToNextLink = MAX(pVehicle->AutoPilot.TimeToGetToNextLink, 10);
    }
}

void CCarCtrl::PickNextNodeForPlayer(CVehicle *pVehicle)
{
    Int32 Loop;
    CNodeAddress FromNode, CurrNode;
    CLinkAddress TempLink, FoundNewLink;
    Int32 Neighbours, RandomNeighbour, LanesToChooseFrom;
    float NewDirX, NewDirY, OldDirX, OldDirY;
    UInt8 AllowedDirs, PathDirection;
    bool bComingOutOfOneWayStreet, bSharpTurn, bGoingIntoOneWayStreet, GoingAgainstTraffic;
    float OldLaneOffset, NewLaneOffset;

    bool bIsLoaded = ThePaths.IsRegionLoaded(pVehicle->AutoPilot.OldNode) &&
                     ThePaths.IsRegionLoaded(pVehicle->AutoPilot.NewNode) &&
                     ThePaths.IsRegionLoaded(pVehicle->AutoPilot.NewLink);
    if (!bIsLoaded)
        return;

    FromNode = pVehicle->AutoPilot.OldNode;
    CurrNode = pVehicle->AutoPilot.NewNode;

    Neighbours = ThePaths.FindNodePointer(CurrNode)->NumberAdjNodes;

    AllowedDirs = PATHDIR_STRAIGHT;

    // are we coming out of a one way street?
    bComingOutOfOneWayStreet = false;
    if (ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->Node1 == CurrNode)
    {
        if (ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->LanesFro == 0)
            bComingOutOfOneWayStreet = true;
    }
    else
    {
        if (ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->LanesTo == 0)
            bComingOutOfOneWayStreet = true;
    }

    pVehicle->AutoPilot.VeryOldNode = pVehicle->AutoPilot.OldNode;
    pVehicle->AutoPilot.OldNode = pVehicle->AutoPilot.NewNode;

    InitSequence(Neighbours);

    bool bHappyWithNode = false;

    // first try: a node in the direction the player wants that doesn't take us the wrong way down a one way street
    for (Loop = 0; Loop < Neighbours; Loop++)
    {
        RandomNeighbour = FindSequenceElement(Loop);
        pVehicle->AutoPilot.NewNode =
            ThePaths.pAdjacentNodes[CurrNode.GetRegion()]
                                   [ThePaths.FindNodePointer(CurrNode)->IndexAdjacentNodes + RandomNeighbour];

        if (ThePaths.IsRegionLoaded(pVehicle->AutoPilot.NewNode))
        {
            PathDirection =
                FindPathDirection(FromNode, pVehicle->AutoPilot.OldNode, pVehicle->AutoPilot.NewNode, &bSharpTurn);

            TempLink =
                ThePaths.pAdjacentLinks[CurrNode.GetRegion()]
                                       [ThePaths.FindNodePointer(CurrNode)->IndexAdjacentNodes + RandomNeighbour];

            if (ThePaths.IsRegionLoaded(TempLink))
            {
                if (pVehicle->GetStatus() != STATUS_SIMPLE || !bSharpTurn)
                {
                    bGoingIntoOneWayStreet = false;
                    GoingAgainstTraffic = false;
                    if (ThePaths.FindLinkPointer(TempLink)->Node1 == CurrNode)
                    {
                        if (ThePaths.FindLinkPointer(TempLink)->LanesFro == 0)
                            GoingAgainstTraffic = true;
                        if (ThePaths.FindLinkPointer(TempLink)->LanesTo == 0)
                            bGoingIntoOneWayStreet = true;
                    }
                    else
                    {
                        if (ThePaths.FindLinkPointer(TempLink)->LanesTo == 0)
                            GoingAgainstTraffic = true;
                        if (ThePaths.FindLinkPointer(TempLink)->LanesFro == 0)
                            bGoingIntoOneWayStreet = true;
                    }

                    if (IsThisAnAppropriateNode(pVehicle, FromNode, CurrNode, pVehicle->AutoPilot.NewNode,
                                                GoingAgainstTraffic, false) &&
                        (PathDirection & AllowedDirs) && (!bGoingIntoOneWayStreet || !bComingOutOfOneWayStreet))
                    {
                        bHappyWithNode = true;
                        FoundNewLink = TempLink;
                        break;
                    }
                }
            }
        }
    }

    if (!bHappyWithNode)
        // second try: any node that doesn't take us back or against the traffic, avoiding switched off nodes
        for (Loop = 0; Loop < Neighbours; Loop++)
        {
            RandomNeighbour = FindSequenceElement(Loop);
            pVehicle->AutoPilot.NewNode =
                ThePaths.pAdjacentNodes[CurrNode.GetRegion()]
                                       [ThePaths.FindNodePointer(CurrNode)->IndexAdjacentNodes + RandomNeighbour];

            if (ThePaths.IsRegionLoaded(pVehicle->AutoPilot.NewNode))
            {
                PathDirection =
                    FindPathDirection(FromNode, pVehicle->AutoPilot.OldNode, pVehicle->AutoPilot.NewNode, &bSharpTurn);

                TempLink =
                    ThePaths.pAdjacentLinks[CurrNode.GetRegion()]
                                           [ThePaths.FindNodePointer(CurrNode)->IndexAdjacentNodes + RandomNeighbour];

                if (ThePaths.IsRegionLoaded(TempLink))
                {
                    bGoingIntoOneWayStreet = false;
                    GoingAgainstTraffic = false;
                    if (ThePaths.FindLinkPointer(TempLink)->Node1 == CurrNode)
                    {
                        if (ThePaths.FindLinkPointer(TempLink)->LanesFro == 0)
                            GoingAgainstTraffic = true;
                        if (ThePaths.FindLinkPointer(TempLink)->LanesTo == 0)
                            bGoingIntoOneWayStreet = true;
                    }
                    else
                    {
                        if (ThePaths.FindLinkPointer(TempLink)->LanesTo == 0)
                            GoingAgainstTraffic = true;
                        if (ThePaths.FindLinkPointer(TempLink)->LanesFro == 0)
                            bGoingIntoOneWayStreet = true;
                    }

                    if (pVehicle->AutoPilot.NewNode != FromNode && !GoingAgainstTraffic &&
                        (!ThePaths.FindNodePointer(pVehicle->AutoPilot.NewNode)->SwitchedOff ||
                         ThePaths.FindNodePointer(FromNode)->SwitchedOff))
                    {
                        bHappyWithNode = true;
                        FoundNewLink = TempLink;
                        break;
                    }
                }
            }
        }

    if (!bHappyWithNode)
        // third try: any node that doesn't take us back or against the traffic
        for (Loop = 0; Loop < Neighbours; Loop++)
        {
            RandomNeighbour = FindSequenceElement(Loop);
            pVehicle->AutoPilot.NewNode =
                ThePaths.pAdjacentNodes[CurrNode.GetRegion()]
                                       [ThePaths.FindNodePointer(CurrNode)->IndexAdjacentNodes + RandomNeighbour];

            if (ThePaths.IsRegionLoaded(pVehicle->AutoPilot.NewNode))
            {
                PathDirection =
                    FindPathDirection(FromNode, pVehicle->AutoPilot.OldNode, pVehicle->AutoPilot.NewNode, &bSharpTurn);

                TempLink =
                    ThePaths.pAdjacentLinks[CurrNode.GetRegion()]
                                           [ThePaths.FindNodePointer(CurrNode)->IndexAdjacentNodes + RandomNeighbour];

                if (ThePaths.IsRegionLoaded(TempLink))
                {
                    bGoingIntoOneWayStreet = false;
                    GoingAgainstTraffic = false;
                    if (ThePaths.FindLinkPointer(TempLink)->Node1 == CurrNode)
                    {
                        if (ThePaths.FindLinkPointer(TempLink)->LanesFro == 0)
                            GoingAgainstTraffic = true;
                        if (ThePaths.FindLinkPointer(TempLink)->LanesTo == 0)
                            bGoingIntoOneWayStreet = true;
                    }
                    else
                    {
                        if (ThePaths.FindLinkPointer(TempLink)->LanesTo == 0)
                            GoingAgainstTraffic = true;
                        if (ThePaths.FindLinkPointer(TempLink)->LanesFro == 0)
                            bGoingIntoOneWayStreet = true;
                    }

                    if (pVehicle->AutoPilot.NewNode != FromNode && !GoingAgainstTraffic)
                    {
                        bHappyWithNode = true;
                        FoundNewLink = TempLink;
                        break;
                    }
                }
            }
        }

    if (!bHappyWithNode)
    {
        // nowhere to go: turn around
        pVehicle->AutoPilot.NewNode = FromNode;
        FoundNewLink = pVehicle->AutoPilot.NewLink;
    }

    // Written out (the loads at columns 60 and 98, the `+` at 76): the operand loads come in this order on arm64.
    pVehicle->AutoPilot.TimeToLeaveLink = pVehicle->AutoPilot.TimeToLeaveLink + pVehicle->AutoPilot.TimeToGetToNextLink;

    pVehicle->AutoPilot.VeryOldLink = pVehicle->AutoPilot.OldLink;
    pVehicle->AutoPilot.OldLink = pVehicle->AutoPilot.NewLink;
    pVehicle->AutoPilot.InvertDirVeryOldLink = pVehicle->AutoPilot.InvertDirOldLink;
    pVehicle->AutoPilot.InvertDirOldLink = pVehicle->AutoPilot.InvertDirNewLink;
    pVehicle->AutoPilot.OldLane = pVehicle->AutoPilot.NewLane;
    pVehicle->AutoPilot.NewLink = FoundNewLink;

    if (CurrNode < pVehicle->AutoPilot.NewNode)
    {
        pVehicle->AutoPilot.InvertDirNewLink = -1;
        if (ThePaths.IsRegionLoaded(pVehicle->AutoPilot.NewLink))
            LanesToChooseFrom = ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->LanesFro;
        else
            LanesToChooseFrom = 1;
    }
    else
    {
        pVehicle->AutoPilot.InvertDirNewLink = 1;
        if (ThePaths.IsRegionLoaded(pVehicle->AutoPilot.NewLink))
            LanesToChooseFrom = ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->LanesTo;
        else
            LanesToChooseFrom = 1;
    }

    OldDirX = DIRB_TO_FLT(ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->DirXb) *
              pVehicle->AutoPilot.InvertDirOldLink;
    OldDirY = DIRB_TO_FLT(ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->DirYb) *
              pVehicle->AutoPilot.InvertDirOldLink;
    NewDirX = DIRB_TO_FLT(ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->DirXb) *
              pVehicle->AutoPilot.InvertDirNewLink;
    NewDirY = DIRB_TO_FLT(ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->DirYb) *
              pVehicle->AutoPilot.InvertDirNewLink;

    // change lanes now and then on long links
    if ((ThePaths.FindNodePointer(pVehicle->AutoPilot.NewNode)->GetCoors().x -
         ThePaths.FindNodePointer(pVehicle->AutoPilot.OldNode)->GetCoors().x) *
                (ThePaths.FindNodePointer(pVehicle->AutoPilot.NewNode)->GetCoors().x -
                 ThePaths.FindNodePointer(pVehicle->AutoPilot.OldNode)->GetCoors().x) +
            (ThePaths.FindNodePointer(pVehicle->AutoPilot.NewNode)->GetCoors().y -
             ThePaths.FindNodePointer(pVehicle->AutoPilot.OldNode)->GetCoors().y) *
                (ThePaths.FindNodePointer(pVehicle->AutoPilot.NewNode)->GetCoors().y -
                 ThePaths.FindNodePointer(pVehicle->AutoPilot.OldNode)->GetCoors().y) >
        16.0f * 16.0f)
    {
        pVehicle->AutoPilot.LaneChangeCounter--;

        if (pVehicle->AutoPilot.LaneChangeCounter == 0)
        {
            pVehicle->AutoPilot.LaneChangeCounter = (CGeneral::GetRandomNumber() & 3) + 4;

            pVehicle->AutoPilot.NewLane += CGeneral::GetRandomTrueFalse() ? 1 : -1;
        }
    }

    pVehicle->AutoPilot.NewLane = MIN(pVehicle->AutoPilot.NewLane, LanesToChooseFrom - 1);
    pVehicle->AutoPilot.NewLane = MAX(pVehicle->AutoPilot.NewLane, 0);

    if (pVehicle->AutoPilot.bAlwaysInFastLane)
        pVehicle->AutoPilot.NewLane = 0;
    else if (pVehicle->AutoPilot.bAlwaysInSlowLane)
        pVehicle->AutoPilot.NewLane = MAX(LanesToChooseFrom - 1, 0);

    if (pVehicle->GetStatus() == STATUS_SIMPLE)
    {
        OldLaneOffset =
            (pVehicle->AutoPilot.OldLane + ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->OneWayLaneOffset()) *
            LANE_WIDTH;
        NewLaneOffset =
            (pVehicle->AutoPilot.NewLane + ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->OneWayLaneOffset()) *
            LANE_WIDTH;

        pVehicle->AutoPilot.TimeToGetToNextLink =
            1000.0f / pVehicle->AutoPilot.ActualSpeed *
            CCurves::CalcSpeedScaleFactor(
                CVector(ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->GetCoorsX() + OldLaneOffset * OldDirY,
                        ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->GetCoorsY() - OldLaneOffset * OldDirX,
                        0.0f),
                CVector(ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->GetCoorsX() + NewLaneOffset * NewDirY,
                        ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->GetCoorsY() - NewLaneOffset * NewDirX,
                        0.0f),
                DIRB_TO_FLT(ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->DirXb) *
                    pVehicle->AutoPilot.InvertDirOldLink,
                DIRB_TO_FLT(ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->DirYb) *
                    pVehicle->AutoPilot.InvertDirOldLink,
                DIRB_TO_FLT(ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->DirXb) *
                    pVehicle->AutoPilot.InvertDirNewLink,
                DIRB_TO_FLT(ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->DirYb) *
                    pVehicle->AutoPilot.InvertDirNewLink);

        pVehicle->AutoPilot.TimeToGetToNextLink = MAX(pVehicle->AutoPilot.TimeToGetToNextLink, 10);
    }
}

bool CCarCtrl::ThisVehicleShouldTryNotToTurn(CVehicle *pVehicle)
{
    switch (pVehicle->GetModelIndex())
    {
    case MODEL_LINERUN:
    case MODEL_DUMPER:
    case MODEL_BUS:
    case MODEL_COACH:
    case MODEL_PACKER:
    case MODEL_FLATBED:
    case MODEL_PETRO:
    case MODEL_RDTRAIN:
    case MODEL_CEMENT:
        return true;
    }
    return false;
}

UInt8 CCarCtrl::FindPathDirection(CNodeAddress OldNode, CNodeAddress CurrentNode, CNodeAddress NewNode,
                                  bool *pSharpTurn)
{
    float Length, DeltaOldY, DeltaOldX, DeltaNewY, DeltaNewX, DotProduct, CrossProduct;
    *pSharpTurn = false;

    if (OldNode.IsEmpty() || CurrentNode.IsEmpty() || NewNode.IsEmpty())
        return PATHDIR_UNKNOWN;

    if (!ThePaths.IsRegionLoaded(OldNode))
        return PATHDIR_UNKNOWN;
    if (!ThePaths.IsRegionLoaded(CurrentNode))
        return PATHDIR_UNKNOWN;
    if (!ThePaths.IsRegionLoaded(NewNode))
        return PATHDIR_UNKNOWN;

    DeltaOldX = ThePaths.FindNodePointer(CurrentNode)->GetCoors().x - ThePaths.FindNodePointer(OldNode)->GetCoors().x;
    DeltaOldY = ThePaths.FindNodePointer(CurrentNode)->GetCoors().y - ThePaths.FindNodePointer(OldNode)->GetCoors().y;

    DeltaNewX = ThePaths.FindNodePointer(NewNode)->GetCoors().x - ThePaths.FindNodePointer(CurrentNode)->GetCoors().x;
    DeltaNewY = ThePaths.FindNodePointer(NewNode)->GetCoors().y - ThePaths.FindNodePointer(CurrentNode)->GetCoors().y;

    Length = CMaths::Sqrt(DeltaOldX * DeltaOldX + DeltaOldY * DeltaOldY);
    if (Length == 0.0f)
        return PATHDIR_UNKNOWN;

    DeltaOldX /= Length;
    DeltaOldY /= Length;

    Length = CMaths::Sqrt(DeltaNewX * DeltaNewX + DeltaNewY * DeltaNewY);
    if (Length == 0.0f)
        return PATHDIR_UNKNOWN;

    DeltaNewX /= Length;
    DeltaNewY /= Length;

    CrossProduct = DeltaOldX * DeltaNewY - DeltaOldY * DeltaNewX;
    DotProduct = DeltaOldX * DeltaNewX + DeltaOldY * DeltaNewY;

    if (DotProduct > 0.4f)
        return PATHDIR_STRAIGHT;

    if (DotProduct < -0.3f)
        *pSharpTurn = true;

    if (CrossProduct > 0.0f)
        return PATHDIR_LEFT;
    else
        return PATHDIR_RIGHT;
}

// The lane-change test and the clamps are in a block of their own: the line table's columns put them one level
// deeper than the fast-lane test (the clamps' MIN/MAX at column 33, the fast lane's member at 26). The block's test
// uses LanesToChooseFrom (int-promoted at the join, which the code needs: a plain block gives a uxth there and shares
// the slow lane's LanesToChooseFrom - 1 with the MIN) and its outcome is fixed for a 3-bit field, so it folds away (#808).
// It's written as the PC 1.0 build has it, `if (LanesToChooseFrom < 0) NewLane = OldLane; else { ... }` (#2436): the
// same code and DWARF as `if (LanesToChooseFrom >= 0) { ... }` on both builds. NodeSearchDist is set to 999999.9
// first and to 50 for the default and desert regions, as on PC: the original's location list has both constants.
// TargetX and TargetY take CarX and CarY near the top and feed the orientation arm's GetATanOfXY, and the two adjacency
// loops count in ClosestNeighbour itself (`++` at column 20 of both rows), as on PC (#2669): same code on both builds.
// arm64's DWARF gives TargetX/TargetY the original's B0/B9 and B1/B8 ranges from this; armv7's original has them in
// D10/D9, which ours doesn't reproduce in any placement tried (no location; r1/r5 in the entry block).
// The next node towards the coordinates (the chased car's): the next step of a path search to them, or else the
// neighbour pointing most nearly at them. In the countryside (the default and desert weather regions) the search
// only looks for target nodes within 50 m, and gives up (true) when there's no path or it's over three times the
// straight-line distance. Also true when the new nodes turn out invalid.
bool CCarCtrl::PickNextNodeToChaseCar(CVehicle *pVehicle, float CarX, float CarY, float CarZ, CVehicle *pCarWeChase)
{
    Int16 NeighLoop;
    CNodeAddress FromNode, CurrNode, CandidateNode, ClosestCandidate;
    Int16 ClosestNeighbour, Neighbours, LanesToChooseFrom;
    float OldDirX, OldDirY, NewDirX, NewDirY;
    float ClosestOrientation, TargetOrientation, NodeOrientation, TargetX, TargetY;
    float OldLaneOffset, NewLaneOffset;
    CNodeAddress NodeList[2];
    Int16 NodesGiven;
    float Dist, NodeSearchDist;

    NodeSearchDist = 999999.9f;
    if (pVehicle->ForcedRandomSeed)
        CGeneral::SetRandomSeed(pVehicle->ForcedRandomSeed);

    FromNode = pVehicle->AutoPilot.OldNode;
    CurrNode = pVehicle->AutoPilot.NewNode;

    TargetX = CarX;
    TargetY = CarY;

    if (CWeather::WeatherRegion == WEATHERREGION_DEFAULT || CWeather::WeatherRegion == WEATHERREGION_DESERT)
        NodeSearchDist = 50.0f;

    ThePaths.DoPathSearch(PFGRAPH_CARS, ThePaths.FindNodePointer(CurrNode)->GetCoors(), CurrNode,
                          CVector(CarX, CarY, CarZ), NodeList, &NodesGiven, 2, &Dist, NodeSearchDist, NULL, 999999.9f,
                          false, EmptyNodeAddress, pVehicle->GetModelIndex() == MODEL_VORTEX, false);

    if (CWeather::WeatherRegion == WEATHERREGION_DEFAULT || CWeather::WeatherRegion == WEATHERREGION_DESERT)
    {
        if (NodesGiven == 0)
            return true;
        {
            float StraightLineDistance = (CVector(CarX, CarY, CarZ) - pVehicle->GetPosition()).Magnitude2D();
            float PathFindDist = Dist;
            if (PathFindDist > StraightLineDistance * 3.0f)
                return true;
        }
    }

    if ((NodesGiven == 1 || NodesGiven == 2) && NodeList[0] != CurrNode)
    {
        ClosestCandidate = NodeList[0];
        ClosestNeighbour = 0;
        while (ThePaths.pAdjacentNodes[CurrNode.GetRegion()][ThePaths.FindNodePointer(CurrNode)->IndexAdjacentNodes +
                                                             ClosestNeighbour] != ClosestCandidate)
        {
            ClosestNeighbour++;
        }
    }
    else if (NodesGiven == 2 && NodeList[1] != CurrNode)
    {
        ClosestCandidate = NodeList[1];
        ClosestNeighbour = 0;
        while (ThePaths.pAdjacentNodes[CurrNode.GetRegion()][ThePaths.FindNodePointer(CurrNode)->IndexAdjacentNodes +
                                                             ClosestNeighbour] != ClosestCandidate)
        {
            ClosestNeighbour++;
        }
    }
    else
    {
        TargetOrientation =
            CGeneral::GetATanOfXY(TargetX - pVehicle->GetPosition().x, TargetY - pVehicle->GetPosition().y);
        Neighbours = ThePaths.FindNodePointer(CurrNode)->NumberAdjNodes;
        ClosestNeighbour = 0;
        ClosestOrientation = 10.0f;

        for (NeighLoop = 0; NeighLoop < Neighbours; NeighLoop++)
        {
            CandidateNode = ThePaths.pAdjacentNodes[CurrNode.GetRegion()]
                                                   [ThePaths.FindNodePointer(CurrNode)->IndexAdjacentNodes + NeighLoop];
            if ((CandidateNode != FromNode || Neighbours == 1) && ThePaths.IsRegionLoaded(CandidateNode))
            {
                NodeOrientation = CGeneral::GetATanOfXY(ThePaths.FindNodePointer(CandidateNode)->GetCoors().x -
                                                            ThePaths.FindNodePointer(CurrNode)->GetCoors().x,
                                                        ThePaths.FindNodePointer(CandidateNode)->GetCoors().y -
                                                            ThePaths.FindNodePointer(CurrNode)->GetCoors().y);
                NodeOrientation -= TargetOrientation;
                while (NodeOrientation > PI)
                    NodeOrientation -= TWOPI;
                while (NodeOrientation < -PI)
                    NodeOrientation += TWOPI;
                NodeOrientation = ABS(NodeOrientation);

                if (NodeOrientation <= ClosestOrientation)
                {
                    ClosestCandidate = CandidateNode;
                    ClosestOrientation = NodeOrientation;
                    ClosestNeighbour = NeighLoop;
                }
            }
        }
    }

    pVehicle->AutoPilot.VeryOldNode = pVehicle->AutoPilot.OldNode;
    pVehicle->AutoPilot.OldNode = pVehicle->AutoPilot.NewNode;
    pVehicle->AutoPilot.NewNode = ClosestCandidate;

    // Written out (the loads at columns 60 and 98, the `+` at 76): the operand loads come in this order on arm64.
    pVehicle->AutoPilot.TimeToLeaveLink = pVehicle->AutoPilot.TimeToLeaveLink + pVehicle->AutoPilot.TimeToGetToNextLink;

    pVehicle->AutoPilot.VeryOldLink = pVehicle->AutoPilot.OldLink;
    pVehicle->AutoPilot.OldLink = pVehicle->AutoPilot.NewLink;
    pVehicle->AutoPilot.InvertDirVeryOldLink = pVehicle->AutoPilot.InvertDirOldLink;
    pVehicle->AutoPilot.InvertDirOldLink = pVehicle->AutoPilot.InvertDirNewLink;
    pVehicle->AutoPilot.OldLane = pVehicle->AutoPilot.NewLane;
    pVehicle->AutoPilot.NewLink =
        ThePaths.pAdjacentLinks[CurrNode.GetRegion()]
                               [ThePaths.FindNodePointer(CurrNode)->IndexAdjacentNodes + ClosestNeighbour];

    if (StopCarIfNodesAreInvalid(pVehicle))
        return true;

    if (CurrNode < pVehicle->AutoPilot.NewNode)
    {
        pVehicle->AutoPilot.InvertDirNewLink = -1;
        LanesToChooseFrom = ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->LanesTo;
    }
    else
    {
        pVehicle->AutoPilot.InvertDirNewLink = 1;
        LanesToChooseFrom = ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->LanesFro;
    }

    // Unused here (the DWARF lists the four with no location), but the original has them: its inlined
    // FindLinkPointer(OldLink) at line 5959, between the lane counts (5952) and the lane test (5965), sits where
    // PickNextNodeToFollowPath's (6149) does. GVN keeps that copy for the distance test, so OldLink's address comes
    // before NewLink's coordinates (arm64: `and x9, x9, #0x3ff` before `mov w14, #0xe`).
    OldDirX = DIRB_TO_FLT(ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->DirXb) *
              pVehicle->AutoPilot.InvertDirOldLink;
    OldDirY = DIRB_TO_FLT(ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->DirYb) *
              pVehicle->AutoPilot.InvertDirOldLink;
    NewDirX = DIRB_TO_FLT(ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->DirXb) *
              pVehicle->AutoPilot.InvertDirNewLink;
    NewDirY = DIRB_TO_FLT(ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->DirYb) *
              pVehicle->AutoPilot.InvertDirNewLink;

    if (LanesToChooseFrom < 0)
        pVehicle->AutoPilot.NewLane = pVehicle->AutoPilot.OldLane;
    else
    {
        if ((ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->GetCoorsX() -
             ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->GetCoorsX()) *
                    (ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->GetCoorsX() -
                     ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->GetCoorsX()) +
                (ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->GetCoorsY() -
                 ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->GetCoorsY()) *
                    (ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->GetCoorsY() -
                     ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->GetCoorsY()) >
            16.0f * 16.0f)
        {
            if (pVehicle->AutoPilot.Mission != CAutoPilot::MISSION_RAMPLAYER_FARAWAY &&
                pVehicle->AutoPilot.Mission != CAutoPilot::MISSION_BLOCKPLAYER_FARAWAY &&
                pVehicle->AutoPilot.Mission != CAutoPilot::MISSION_RAMCAR_FARAWAY &&
                pVehicle->AutoPilot.Mission != CAutoPilot::MISSION_BLOCKCAR_FARAWAY &&
                pVehicle->AutoPilot.Mission != CAutoPilot::MISSION_APPROACHPLAYER_FARAWAY &&
                pVehicle->AutoPilot.Mission != CAutoPilot::MISSION_FOLLOWCAR_FARAWAY &&
                pVehicle->AutoPilot.Mission != CAutoPilot::MISSION_KILLPED_FARAWAY &&
                pVehicle->AutoPilot.Mission != CAutoPilot::MISSION_DO_DRIVEBY_FARAWAY)
            {
                pVehicle->AutoPilot.LaneChangeCounter--;
                if (pVehicle->AutoPilot.LaneChangeCounter == 0)
                {
                    pVehicle->AutoPilot.LaneChangeCounter = (CGeneral::GetRandomNumber() & 3) + 4;
                    pVehicle->AutoPilot.NewLane += CGeneral::GetRandomTrueFalse() ? 1 : -1;
                }
            }
        }

        pVehicle->AutoPilot.NewLane = MIN(pVehicle->AutoPilot.NewLane, LanesToChooseFrom - 1);
        pVehicle->AutoPilot.NewLane = MAX(pVehicle->AutoPilot.NewLane, 0);
    }

    if (pVehicle->AutoPilot.bAlwaysInFastLane)
        pVehicle->AutoPilot.NewLane = 0;
    else if (pVehicle->AutoPilot.bAlwaysInSlowLane || pVehicle->GetVehicleType() == VEHICLE_TYPE_BMX)
        pVehicle->AutoPilot.NewLane = MAX(0, LanesToChooseFrom - 1);

    OldLaneOffset =
        (pVehicle->AutoPilot.OldLane + ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->OneWayLaneOffset()) *
        LANE_WIDTH;
    NewLaneOffset =
        (pVehicle->AutoPilot.NewLane + ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->OneWayLaneOffset()) *
        LANE_WIDTH;

    return false;
}

// The lane-change test and the clamps are in a block of their own: the line table's columns put them one level
// deeper than the fast-lane test (the clamps' MIN/MAX at column 33, the fast lane's member at 26). The block's test
// uses LanesToChooseFrom (int-promoted at the join, which the code needs: a plain block gives a uxth there and shares
// the slow lane's LanesToChooseFrom - 1 with the MIN) and is always true for a 3-bit field, so it folds away: the
// binary can't tell `>= 0` from `> -1`, `< 8` or `<= 7` (all give both builds' code; #808).
bool CCarCtrl::PickNextNodeToFollowPath(CVehicle *pVehicle)
{
    Int16 Link;
    CNodeAddress FromNode, CurrNode;
    Int16 LanesToChooseFrom;
    float NewDirY, OldDirY, NewDirX, OldDirX;
    float OldLaneOffset, NewLaneOffset;

    if (pVehicle->ForcedRandomSeed)
        CGeneral::SetRandomSeed(pVehicle->ForcedRandomSeed);

    FromNode = pVehicle->AutoPilot.OldNode;
    CurrNode = pVehicle->AutoPilot.NewNode;

    if (pVehicle->AutoPilot.NumPathNodes < 1)
    {
        ThePaths.DoPathSearch(PFGRAPH_CARS, pVehicle->GetPosition(), CurrNode, pVehicle->AutoPilot.TargetCoors,
                              pVehicle->AutoPilot.aPathNodeList, &pVehicle->AutoPilot.NumPathNodes,
                              CAutoPilot::CAR_NUM_PATHNODES_LOOKAHEAD, NULL, 999999.9f, NULL, 999999.9f,
                              pVehicle->AutoPilot.bDontGoAgainstTraffic, EmptyNodeAddress,
                              pVehicle->GetModelIndex() == MODEL_VORTEX, false);
        if (pVehicle->AutoPilot.NumPathNodes < 2)
            return true;

        if (pVehicle->AutoPilot.NewNode == pVehicle->AutoPilot.aPathNodeList[0])
            pVehicle->AutoPilot.RemoveOnePathNode();

        if (pVehicle->AutoPilot.NewNode == pVehicle->AutoPilot.aPathNodeList[0])
            pVehicle->AutoPilot.RemoveOnePathNode();

        if (pVehicle->AutoPilot.NumPathNodes < 1)
            return true;
    }

    pVehicle->AutoPilot.VeryOldNode = pVehicle->AutoPilot.OldNode;
    pVehicle->AutoPilot.OldNode = pVehicle->AutoPilot.NewNode;
    pVehicle->AutoPilot.NewNode = pVehicle->AutoPilot.aPathNodeList[0];
    pVehicle->AutoPilot.RemoveOnePathNode();

    pVehicle->AutoPilot.TimeToLeaveLink = pVehicle->AutoPilot.TimeToLeaveLink + pVehicle->AutoPilot.TimeToGetToNextLink;

    pVehicle->AutoPilot.VeryOldLink = pVehicle->AutoPilot.OldLink;
    pVehicle->AutoPilot.OldLink = pVehicle->AutoPilot.NewLink;
    pVehicle->AutoPilot.InvertDirVeryOldLink = pVehicle->AutoPilot.InvertDirOldLink;
    pVehicle->AutoPilot.InvertDirOldLink = pVehicle->AutoPilot.InvertDirNewLink;
    pVehicle->AutoPilot.OldLane = pVehicle->AutoPilot.NewLane;

    Link = 0;
    while (ThePaths.pAdjacentNodes[pVehicle->AutoPilot.OldNode.GetRegion()]
                                  [ThePaths.FindNodePointer(pVehicle->AutoPilot.OldNode)->IndexAdjacentNodes + Link] !=
           pVehicle->AutoPilot.NewNode)
    {
        Link++;
    }

    pVehicle->AutoPilot.NewLink =
        ThePaths.pAdjacentLinks[pVehicle->AutoPilot.OldNode.GetRegion()]
                               [ThePaths.FindNodePointer(pVehicle->AutoPilot.OldNode)->IndexAdjacentNodes + Link];

    if (CurrNode < pVehicle->AutoPilot.NewNode)
    {
        pVehicle->AutoPilot.InvertDirNewLink = -1;
        LanesToChooseFrom = ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->LanesFro;
    }
    else
    {
        pVehicle->AutoPilot.InvertDirNewLink = 1;
        LanesToChooseFrom = ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->LanesTo;
    }

    OldDirX = DIRB_TO_FLT(ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->DirXb) *
              pVehicle->AutoPilot.InvertDirOldLink;
    OldDirY = DIRB_TO_FLT(ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->DirYb) *
              pVehicle->AutoPilot.InvertDirOldLink;
    NewDirX = DIRB_TO_FLT(ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->DirXb) *
              pVehicle->AutoPilot.InvertDirNewLink;
    NewDirY = DIRB_TO_FLT(ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->DirYb) *
              pVehicle->AutoPilot.InvertDirNewLink;

    if (LanesToChooseFrom >= 0)
    {
        if ((ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->GetCoorsX() -
             ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->GetCoorsX()) *
                    (ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->GetCoorsX() -
                     ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->GetCoorsX()) +
                (ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->GetCoorsY() -
                 ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->GetCoorsY()) *
                    (ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->GetCoorsY() -
                     ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->GetCoorsY()) >
            16.0f * 16.0f)
        {
            if ((CGeneral::GetRandomNumber() & 0x600) == 0)
            {
                pVehicle->AutoPilot.NewLane += CGeneral::GetRandomTrueFalse() ? 1 : -1;
            }
        }

        pVehicle->AutoPilot.NewLane = MIN(pVehicle->AutoPilot.NewLane, LanesToChooseFrom - 1);
        pVehicle->AutoPilot.NewLane = MAX(pVehicle->AutoPilot.NewLane, 0);
    }

    if (pVehicle->AutoPilot.bAlwaysInFastLane)
        pVehicle->AutoPilot.NewLane = 0;
    else if (pVehicle->AutoPilot.bAlwaysInSlowLane)
        pVehicle->AutoPilot.NewLane = MAX(0, LanesToChooseFrom - 1);

    OldLaneOffset =
        (pVehicle->AutoPilot.OldLane + ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->OneWayLaneOffset()) *
        LANE_WIDTH;
    NewLaneOffset =
        (pVehicle->AutoPilot.NewLane + ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->OneWayLaneOffset()) *
        LANE_WIDTH;

    pVehicle->AutoPilot.TimeToGetToNextLink =
        1000.0f / pVehicle->AutoPilot.ActualSpeed *
        CCurves::CalcSpeedScaleFactor(
            CVector(ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->GetCoorsX() + OldDirY * OldLaneOffset,
                    ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->GetCoorsY() - OldDirX * OldLaneOffset, 0.0f),
            CVector(ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->GetCoorsX() + NewDirY * NewLaneOffset,
                    ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->GetCoorsY() - NewDirX * NewLaneOffset, 0.0f),
            DIRB_TO_FLT(ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->DirXb) *
                pVehicle->AutoPilot.InvertDirOldLink,
            DIRB_TO_FLT(ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->DirYb) *
                pVehicle->AutoPilot.InvertDirOldLink,
            DIRB_TO_FLT(ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->DirXb) *
                pVehicle->AutoPilot.InvertDirNewLink,
            DIRB_TO_FLT(ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->DirYb) *
                pVehicle->AutoPilot.InvertDirNewLink);

    pVehicle->AutoPilot.TimeToGetToNextLink = MAX(10, pVehicle->AutoPilot.TimeToGetToNextLink);

    if (ThePaths.IsRegionLoaded(pVehicle->AutoPilot.NewNode))
    {
        CPathNode *pNode = ThePaths.FindNodePointer(pVehicle->AutoPilot.NewNode);
        if (pNode->SpecialFunction == CPathNode::SPECIAL_PARKING_PERPENDICULAR)
        {
            SwitchVehicleToRealPhysics(pVehicle);
            pVehicle->AutoPilot.Mission = CAutoPilot::MISSION_PARK_PERPENDICULAR;
        }
    }

    return false;
}

// A mission car that doesn't load collision becomes a ghost (no collision, held at FindGhostRoadHeight) while the world's
// collision around it isn't loaded, and a physics car again, put back on the road, once it is
void CCarCtrl::SwitchBetweenPhysicsAndGhost(CVehicle *pVehicle)
{
    if (!pVehicle->m_nPhysicalFlags.bDontLoadCollision || pVehicle->GetVehicleCreatedBy() != MISSION_VEHICLE)
        return;

    if (pVehicle->GetVehicleType() == VEHICLE_TYPE_HELI || pVehicle->GetVehicleType() == VEHICLE_TYPE_PLANE ||
        pVehicle->GetVehicleType() == VEHICLE_TYPE_BOAT)
        return;

    switch (pVehicle->GetStatus())
    {
    case STATUS_PHYSICS:
        if (!CColStore::HasCollisionLoaded(pVehicle->GetPosition(), 0))
        {
            pVehicle->SetStatus(STATUS_GHOST);
            if (pVehicle->GetVehicleType() == VEHICLE_TYPE_CAR)
            {
                for (Int32 C = 0; C < 4; C++)
                    ((CAutomobile *)pVehicle)->Damage.SetWheelStatus(C, DT_WHEEL_INTACT);
            }
        }
        break;
    case STATUS_GHOST:
        if (CColStore::HasCollisionLoaded(pVehicle->GetPosition(), 0))
        {
            pVehicle->SetStatus(STATUS_PHYSICS);
            switch (pVehicle->GetBaseVehicleType())
            {
            case VEHICLE_TYPE_BIKE:
                ((CBike *)pVehicle)->PlaceOnRoadProperly();
                break;
            case VEHICLE_TYPE_CAR:
                ((CAutomobile *)pVehicle)->PlaceOnRoadProperly();
                break;
            }
        }
        break;
    }
}

float CCarCtrl::FindGhostRoadHeight(CVehicle *pVehicle)
{
    float OldNodeDist, NewNodeDist, NewNodeHeight, OldNodeHeight, ReqHeight;

    if (pVehicle->AutoPilot.OldNode.IsEmpty() || pVehicle->AutoPilot.NewNode.IsEmpty())
        return 0.0f;

    if (!ThePaths.IsRegionLoaded(pVehicle->AutoPilot.OldNode) || !ThePaths.IsRegionLoaded(pVehicle->AutoPilot.NewNode))
        return 0.0f;

    OldNodeHeight = ThePaths.FindNodePointer(pVehicle->AutoPilot.OldNode)->GetCoors().z;
    NewNodeHeight = ThePaths.FindNodePointer(pVehicle->AutoPilot.NewNode)->GetCoors().z;

    OldNodeDist =
        (ThePaths.FindNodePointer(pVehicle->AutoPilot.OldNode)->GetCoors() - pVehicle->GetPosition()).Magnitude2D();
    NewNodeDist =
        (ThePaths.FindNodePointer(pVehicle->AutoPilot.NewNode)->GetCoors() - pVehicle->GetPosition()).Magnitude2D();

    ReqHeight = (OldNodeHeight * NewNodeDist + NewNodeHeight * OldNodeDist) / (NewNodeDist + OldNodeDist);

    return ReqHeight;
}

void CCarCtrl::DragCarToPoint(CVehicle *pVehicle, CVector *pCoors)
{
    CVector FrontPoint, RearPoint;
    CVector VecAlongLength, ResultCoors;
    float Elevation, SinElevation, CosElevation;
    CColPoint TestColPoint;
    CEntity *TestEntity;
    CVector HighPoint, Up;
    float CarLength = (CModelInfo::GetColModel(pVehicle->GetModelIndex()).GetBoundBoxMax().y -
                       CModelInfo::GetColModel(pVehicle->GetModelIndex()).GetBoundBoxMin().y) *
                      0.95f;
    float HeightSampleRangeUp = 3.0f;
    float HeightSampleRangeDown = 3.0f;

    // A stand-in (#1184) for a use of ThisRoadObjectCouldMove that the original's DragCarToPoint has and that folds
    // away (it returns false). Only the layout shows it: ThisRoadObjectCouldMove (defined near the end of the file)
    // sits right after FindGhostRoadHeight, where clang appends a function first referenced while emitting
    // DragCarToPoint (whose own position comes from an earlier caller). The binary can't tell where or how it was
    // used: this call, none, or `if (ThisRoadObjectCouldMove(...)) return;` after FrontPoint (the line table's other
    // gap, 6369-6385) give the same code on armv7 and arm64 and the same DWARF (no inlined record is left).
    ThisRoadObjectCouldMove(pVehicle->GetModelIndex());

    if (pVehicle->AutoPilot.FramesFloating > 16)
    {
        HeightSampleRangeUp = 100.0f;
        HeightSampleRangeDown = 100.0f;
    }

    CVector OldForward = pVehicle->GetMatrix().GetForward();

    VecAlongLength = pVehicle->GetMatrix().GetForward();

    RearPoint.x = pVehicle->GetPosition().x - CarLength * VecAlongLength.x * 0.5f;
    RearPoint.y = pVehicle->GetPosition().y - CarLength * VecAlongLength.y * 0.5f;

    FrontPoint = *pCoors;

    CColLine Line;
    Line.m_vecStart = CVector(RearPoint.x, RearPoint.y, 0.0f);
    Line.m_vecEnd = Line.m_vecStart + 1.5f * CVector(VecAlongLength.x, VecAlongLength.y, 0.0f);
    CColSphere Sphere;
    Sphere.m_vecCentre = CVector(FrontPoint.x, FrontPoint.y, 0.0f);
    Sphere.m_fRadius = CarLength;
    float Ratio = 1.0f;
    CColPoint Result;

    if (CCollision::ProcessLineSphere(Line, Sphere, Result, Ratio))
    {
        RearPoint.x = Result.m_vecPosition.x;
        RearPoint.y = Result.m_vecPosition.y;
    }
    else
    {
        float Length = CMaths::Sqrt((FrontPoint.x - RearPoint.x) * (FrontPoint.x - RearPoint.x) +
                                    (FrontPoint.y - RearPoint.y) * (FrontPoint.y - RearPoint.y));

        RearPoint.x = (RearPoint.x - FrontPoint.x) * (CarLength / Length) + FrontPoint.x;
        RearPoint.y = (RearPoint.y - FrontPoint.y) * (CarLength / Length) + FrontPoint.y;
    }

    // The rear point is RearPoint from here on, and each vertical line's low end is stored in the point's z before
    // the test: the line table's columns say so (RearPoint.x = Result.m_vecPosition.x at 6397:38, FrontPoint.z =
    // TestHeight - 2.0f at 6420:29 and RearPoint.z at 6477:28, ATan's `/` at 6528:56), and only this form gives
    // arm64's code. HighPoint's x and y copy has the column of `HighPoint = FrontPoint;` (6413:12), but a struct copy
    // loads FrontPoint as floats on both builds.
    float TestHeight = CarLength * VecAlongLength.z * 0.5f + pVehicle->GetPosition().z;
    FrontPoint.z = TestHeight - HeightSampleRangeDown;
    HighPoint.x = FrontPoint.x;
    HighPoint.y = FrontPoint.y;
    HighPoint.z = TestHeight + HeightSampleRangeUp;
    pVehicle->AutoPilot.FramesFloating++;

    if (!CCollision::IsStoredPolyStillValidVerticalLine(HighPoint, FrontPoint.z, TestColPoint,
                                                        &pVehicle->StoredCollPolys[0]))
    {
        HighPoint.z = TestHeight + 1.5f;
        FrontPoint.z = TestHeight - 2.0f;
        if (CWorld::ProcessVerticalLine(HighPoint, FrontPoint.z, TestColPoint, TestEntity, true, false, false, false,
                                        false, false, &pVehicle->StoredCollPolys[0]))
        {
            FrontPoint.z = TestColPoint.m_vecPosition.z;
            pVehicle->pEntityWeAreOnForVisibilityCheck = TestEntity;
            pVehicle->m_nFlags.bTunnel = TestEntity->m_nFlags.bTunnel;
            pVehicle->m_nFlags.bTunnelTransition = TestEntity->m_nFlags.bTunnelTransition;
            pVehicle->AutoPilot.FramesFloating = 0;
        }
        else
        {
            HighPoint.z = TestHeight + HeightSampleRangeUp;
            if (CWorld::ProcessVerticalLine(HighPoint, TestHeight - HeightSampleRangeDown, TestColPoint, TestEntity,
                                            true, false, false, false, false, false, &pVehicle->StoredCollPolys[0]))
            {
                FrontPoint.z = TestColPoint.m_vecPosition.z;
                pVehicle->pEntityWeAreOnForVisibilityCheck = TestEntity;
                pVehicle->m_nFlags.bTunnel = TestEntity->m_nFlags.bTunnel;
                pVehicle->m_nFlags.bTunnelTransition = TestEntity->m_nFlags.bTunnelTransition;
                pVehicle->AutoPilot.FramesFloating = 0;
            }
            else
            {
                FrontPoint.z = pVehicle->LastFrontHeight;
            }
        }
    }
    else
    {
        FrontPoint.z = TestColPoint.m_vecPosition.z;
    }
    pVehicle->LastFrontHeight = FrontPoint.z;

    TestHeight = pVehicle->GetPosition().z - CarLength * VecAlongLength.z * 0.5f;
    RearPoint.z = TestHeight - HeightSampleRangeDown;
    HighPoint.x = RearPoint.x;
    HighPoint.y = RearPoint.y;
    HighPoint.z = TestHeight + HeightSampleRangeUp;

    if (!CCollision::IsStoredPolyStillValidVerticalLine(HighPoint, RearPoint.z, TestColPoint,
                                                        &pVehicle->StoredCollPolys[1]))
    {
        RearPoint.z = TestHeight - 2.0f;
        HighPoint.z = TestHeight + 1.5f;
        if (CWorld::ProcessVerticalLine(HighPoint, RearPoint.z, TestColPoint, TestEntity, true, false, false, false,
                                        false, false, &pVehicle->StoredCollPolys[1]))
        {
            RearPoint.z = TestColPoint.m_vecPosition.z;
            pVehicle->pEntityWeAreOnForVisibilityCheck = TestEntity;
            pVehicle->m_nFlags.bTunnel = TestEntity->m_nFlags.bTunnel;
            pVehicle->m_nFlags.bTunnelTransition = TestEntity->m_nFlags.bTunnelTransition;
            pVehicle->AutoPilot.FramesFloating = 0;
        }
        else
        {
            HighPoint.z = TestHeight + HeightSampleRangeUp;
            if (CWorld::ProcessVerticalLine(HighPoint, TestHeight - HeightSampleRangeDown, TestColPoint, TestEntity,
                                            true, false, false, false, false, false, &pVehicle->StoredCollPolys[1]))
            {
                RearPoint.z = TestColPoint.m_vecPosition.z;
                pVehicle->pEntityWeAreOnForVisibilityCheck = TestEntity;
                pVehicle->m_nFlags.bTunnel = TestEntity->m_nFlags.bTunnel;
                pVehicle->m_nFlags.bTunnelTransition = TestEntity->m_nFlags.bTunnelTransition;
                pVehicle->AutoPilot.FramesFloating = 0;
            }
            else
            {
                RearPoint.z = pVehicle->LastRearHeight;
            }
        }
    }
    else
    {
        RearPoint.z = TestColPoint.m_vecPosition.z;
    }
    pVehicle->LastRearHeight = RearPoint.z;

    Elevation = CMaths::ATan((FrontPoint.z - RearPoint.z) / CarLength);
    CosElevation = CMaths::Cos(Elevation);
    SinElevation = CMaths::Sin(Elevation);

    pVehicle->GetMatrix().GetRight().x = (FrontPoint.y - RearPoint.y) / CarLength;
    pVehicle->GetMatrix().GetRight().y = -(FrontPoint.x - RearPoint.x) / CarLength;
    pVehicle->GetMatrix().GetRight().z = 0.0f;

    pVehicle->GetMatrix().GetForward().x = -CosElevation * pVehicle->GetMatrix().GetRight().y;
    pVehicle->GetMatrix().GetForward().y = CosElevation * pVehicle->GetMatrix().GetRight().x;
    pVehicle->GetMatrix().GetForward().z = SinElevation;

    Up = CrossProduct(pVehicle->GetMatrix().GetRight(), pVehicle->GetMatrix().GetForward());
    pVehicle->GetMatrix().GetUp().x = Up.x;
    pVehicle->GetMatrix().GetUp().y = Up.y;
    pVehicle->GetMatrix().GetUp().z = Up.z;

    ResultCoors = (RearPoint + FrontPoint) * 0.5f;
    ResultCoors.z += pVehicle->GetHeightAboveRoad();

    pVehicle->UpdateLightingFromStoredPolys();

    pVehicle->SetPosition(ResultCoors);

    CVector CrossP = CrossProduct(pVehicle->GetMatrix().GetForward(), OldForward);
    float SteerAngle = CrossP.z * -10.0f;
    SteerAngle = MIN(SteerAngle, 0.5f);
    SteerAngle = MAX(SteerAngle, -0.5f);
    pVehicle->SetSteerAngle(SteerAngle);
}

// Full speed while Angle is within MaxAngle, falling linearly to MinSpeed at MinAngle and beyond
float CCarCtrl::FindSpeedMultiplier(float Angle, float MaxAngle, float MinAngle, float MinSpeed)
{
    float Result;

    while (Angle < -PI)
        Angle += TWOPI;
    while (Angle > PI)
        Angle -= TWOPI;

    Angle = ABS(Angle);
    Angle = MAX(Angle - MaxAngle, 0.0f);
    Result = 1.0f - (Angle / (MinAngle - MaxAngle)) * (1.0f - MinSpeed);
    if (Angle > MinAngle - MaxAngle)
        Result = MinSpeed;

    return Result;
}

void CCarCtrl::JoinCarWithRoadAccordingToMission(CVehicle *pVehicle)
{
    switch (pVehicle->AutoPilot.Mission)
    {
    case CAutoPilot::MISSION_NONE:
    case CAutoPilot::MISSION_CRUISE:
    case CAutoPilot::MISSION_WAITFORDELETION:
    case CAutoPilot::MISSION_EMERGENCYVEHICLE_STOP:
    case CAutoPilot::MISSION_STOP_FOREVER:
    case CAutoPilot::MISSION_FOLLOW_RECORDED_PATH:
    case CAutoPilot::MISSION_PARK_PERPENDICULAR:
    case CAutoPilot::MISSION_PARK_PARALLEL:
    case CAutoPilot::MISSION_PARK_PERPENDICULAR_2:
    case CAutoPilot::MISSION_PARK_PARALLEL_2:
        CCarCtrl::JoinCarWithRoadSystem(pVehicle);
        break;
    case CAutoPilot::MISSION_RAMPLAYER_FARAWAY:
    case CAutoPilot::MISSION_RAMPLAYER_CLOSE:
    case CAutoPilot::MISSION_BLOCKPLAYER_FARAWAY:
    case CAutoPilot::MISSION_BLOCKPLAYER_CLOSE:
    case CAutoPilot::MISSION_BLOCKPLAYER_HANDBRAKESTOP:
    case CAutoPilot::MISSION_BOAT_ATTACKPLAYER:
    case CAutoPilot::MISSION_SLOWLY_DRIVE_TOWARDS_PLAYER_1:
    case CAutoPilot::MISSION_SLOWLY_DRIVE_TOWARDS_PLAYER_2:
    case CAutoPilot::MISSION_BLOCKPLAYER_FORWARDANDBACK:
    case CAutoPilot::MISSION_APPROACHPLAYER_FARAWAY:
    case CAutoPilot::MISSION_APPROACHPLAYER_CLOSE:
    case CAutoPilot::MISSION_BOAT_CIRCLEPLAYER:
        CCarCtrl::JoinCarWithRoadSystemGotoCoors(pVehicle, FindPlayerCoors(-1), false,
                                                 pVehicle->GetVehicleType() == VEHICLE_TYPE_BOAT);
        break;
    case CAutoPilot::MISSION_GOTOCOORDINATES:
    case CAutoPilot::MISSION_GOTOCOORDINATES_STRAIGHTLINE:
    case CAutoPilot::MISSION_GOTOCOORDINATES_ACCURATE:
    case CAutoPilot::MISSION_GOTOCOORDINATES_STRAIGHTLINE_ACCURATE:
    case CAutoPilot::MISSION_GOTOCOORDINATES_ASTHECROWSWIMS:
    case CAutoPilot::MISSION_GOTOCOORDINATES_RACING:
        CCarCtrl::JoinCarWithRoadSystemGotoCoors(pVehicle, pVehicle->AutoPilot.TargetCoors, false,
                                                 pVehicle->GetVehicleType() == VEHICLE_TYPE_BOAT);
        break;
    case CAutoPilot::MISSION_RAMCAR_FARAWAY:
    case CAutoPilot::MISSION_RAMCAR_CLOSE:
    case CAutoPilot::MISSION_BLOCKCAR_FARAWAY:
    case CAutoPilot::MISSION_BLOCKCAR_CLOSE:
    case CAutoPilot::MISSION_BLOCKCAR_HANDBRAKESTOP:
    case CAutoPilot::MISSION_PROTECTION_REAR:
    case CAutoPilot::MISSION_PROTECTION_FRONT:
    case CAutoPilot::MISSION_ESCORT_LEFT:
    case CAutoPilot::MISSION_ESCORT_RIGHT:
    case CAutoPilot::MISSION_ESCORT_REAR:
    case CAutoPilot::MISSION_ESCORT_FRONT:
    case CAutoPilot::MISSION_FOLLOWCAR_FARAWAY:
    case CAutoPilot::MISSION_FOLLOWCAR_CLOSE:
    case CAutoPilot::MISSION_KILLPED_FARAWAY:
    case CAutoPilot::MISSION_KILLPED_CLOSE:
    case CAutoPilot::MISSION_DO_DRIVEBY_CLOSE:
    case CAutoPilot::MISSION_DO_DRIVEBY_FARAWAY:
    case CAutoPilot::MISSION_ESCORT_LEFT_FARAWAY:
    case CAutoPilot::MISSION_ESCORT_RIGHT_FARAWAY:
    case CAutoPilot::MISSION_ESCORT_REAR_FARAWAY:
    case CAutoPilot::MISSION_ESCORT_FRONT_FARAWAY:
        if (pVehicle->AutoPilot.pTargetEntity)
            CCarCtrl::JoinCarWithRoadSystemGotoCoors(pVehicle, pVehicle->AutoPilot.pTargetEntity->GetPosition(), false,
                                                     pVehicle->GetVehicleType() == VEHICLE_TYPE_BOAT);
        break;
    }
}

void CCarCtrl::SteerAICarWithPhysics(CVehicle *pVehicle)
{
    float SteerAngle = 0.0f, GasPedal = 0.0f, BrakePedal = 0.0f;
    bool HandBrake = false;

    if (pVehicle->AutoPilot.RecordingNumber >= 0 && !CVehicleRecording::bUseCarAI[pVehicle->AutoPilot.RecordingNumber])
        return;

    SwitchBetweenPhysicsAndGhost(pVehicle);
    pVehicle->AutoPilot.pObstructingEntity = NULL;

    // missions that need a target entity drop it when the entity is gone
    switch (pVehicle->AutoPilot.Mission)
    {
    case CAutoPilot::MISSION_RAMCAR_FARAWAY:
    case CAutoPilot::MISSION_RAMCAR_CLOSE:
    case CAutoPilot::MISSION_BLOCKCAR_FARAWAY:
    case CAutoPilot::MISSION_BLOCKCAR_CLOSE:
    case CAutoPilot::MISSION_BLOCKCAR_HANDBRAKESTOP:
    case CAutoPilot::MISSION_PROTECTION_REAR:
    case CAutoPilot::MISSION_PROTECTION_FRONT:
    case CAutoPilot::MISSION_ESCORT_LEFT:
    case CAutoPilot::MISSION_ESCORT_RIGHT:
    case CAutoPilot::MISSION_ESCORT_REAR:
    case CAutoPilot::MISSION_ESCORT_FRONT:
    case CAutoPilot::MISSION_PLANE_FOLLOW_ENTITY:
    case CAutoPilot::MISSION_FOLLOWCAR_FARAWAY:
    case CAutoPilot::MISSION_FOLLOWCAR_CLOSE:
    case CAutoPilot::MISSION_KILLPED_FARAWAY:
    case CAutoPilot::MISSION_KILLPED_CLOSE:
        if (pVehicle->AutoPilot.pTargetEntity == NULL)
            pVehicle->AutoPilot.Mission = CAutoPilot::MISSION_NONE;
        break;
    case CAutoPilot::MISSION_HELI_FOLLOW_ENTITY:
        if (pVehicle->AutoPilot.pTargetEntity == NULL)
            pVehicle->AutoPilot.Mission = CAutoPilot::MISSION_HELI_FLY_AWAY_FROM_PLAYER;
        break;
    }

    if (pVehicle->AutoPilot.bWaitForValidNodes)
    {
        // wait for the nodes around the car to be loaded
        HandBrake = false;
        SteerAngle = 0.0f;
        GasPedal = 0.0f;
        BrakePedal = 0.2f;

        if (ThePaths.AreNodesLoadedForArea(pVehicle->GetPosition().x - 270.0f, pVehicle->GetPosition().x + 270.0f,
                                           pVehicle->GetPosition().y - 270.0f, pVehicle->GetPosition().y + 270.0f))
        {
            pVehicle->AutoPilot.bWaitForValidNodes = false;

            JoinCarWithRoadAccordingToMission(pVehicle);
        }
    }
    else
    {
        if (pVehicle->AutoPilot.bCarHasToReverseFirst && pVehicle->AutoPilot.Mission != CAutoPilot::MISSION_NONE &&
            pVehicle->AutoPilot.Mission != CAutoPilot::MISSION_STOP_FOREVER)
        {
            pVehicle->AutoPilot.TempAction = CAutoPilot::TEMPACT_REVERSE_STRAIGHT;
            pVehicle->AutoPilot.TempActionFinish = CTimer::GetTimeInMilliseconds() + 2000;
            pVehicle->AutoPilot.bCarHasToReverseFirst = false;

            CNodeAddress Temp1 = pVehicle->AutoPilot.NewNode;
            CNodeAddress Temp2 = pVehicle->AutoPilot.OldNode;
            pVehicle->AutoPilot.NewNode = Temp2;
            pVehicle->AutoPilot.OldNode = Temp1;
            pVehicle->AutoPilot.VeryOldNode = Temp2;
        }

        switch (pVehicle->AutoPilot.TempAction)
        {
        case CAutoPilot::TEMPACT_WAIT:
            HandBrake = false;
            SteerAngle = GasPedal = 0.0f;
            BrakePedal = 0.2f;
            if (CTimer::GetTimeInMilliseconds() > pVehicle->AutoPilot.TempActionFinish)
            {
                pVehicle->AutoPilot.TempAction = CAutoPilot::TEMPACT_NONE;
                // Two statements (lines 6824/6825 and 6835/6836, the `=`s at columns 43 and 41): the stores in this order.
                pVehicle->AutoPilot.LastTimeNotStuck = CTimer::GetTimeInMilliseconds();
                pVehicle->AutoPilot.LastTimeMoving = CTimer::GetTimeInMilliseconds();
            }
            break;
        case CAutoPilot::TEMPACT_BRAKE:
            HandBrake = false;
            SteerAngle = GasPedal = 0.0f;
            BrakePedal = 1.0f;
            if (CTimer::GetTimeInMilliseconds() > pVehicle->AutoPilot.TempActionFinish)
            {
                pVehicle->AutoPilot.TempAction = CAutoPilot::TEMPACT_NONE;
                // Two statements (lines 6824/6825 and 6835/6836, the `=`s at columns 43 and 41): the stores in this order.
                pVehicle->AutoPilot.LastTimeNotStuck = CTimer::GetTimeInMilliseconds();
                pVehicle->AutoPilot.LastTimeMoving = CTimer::GetTimeInMilliseconds();
            }
            break;
        case CAutoPilot::TEMPACT_REVERSE:
            SteerAICarWithPhysics_OnlyMission(pVehicle, &SteerAngle, &GasPedal, &BrakePedal, &HandBrake);
            HandBrake = false;
            SteerAngle = -SteerAngle;

            // reverse, braking first if still going forwards
            if (DotProduct(pVehicle->GetMoveSpeed(), pVehicle->GetMatrix().GetForward()) > 0.04f)
            {
                GasPedal = 0.0f;
                BrakePedal = 0.5f;
            }
            else
            {
                GasPedal = -0.5f;
                BrakePedal = 0.0f;
            }
            if (CTimer::GetTimeInMilliseconds() > pVehicle->AutoPilot.TempActionFinish)
            {
                pVehicle->AutoPilot.TempAction = CAutoPilot::TEMPACT_NONE;
                pVehicle->AutoPilot.LastTimeNotStuck = CTimer::GetTimeInMilliseconds();
            }
            break;
        case CAutoPilot::TEMPACT_REVERSE_LEFT:
            GasPedal = -0.75f;
            BrakePedal = 0.0f;
            HandBrake = false;
            SteerAngle = FindMaxSteerAngle(pVehicle);
            if (CTimer::GetTimeInMilliseconds() > pVehicle->AutoPilot.TempActionFinish)
            {
                pVehicle->AutoPilot.TempAction = CAutoPilot::TEMPACT_NONE;
                pVehicle->AutoPilot.LastTimeNotStuck = CTimer::GetTimeInMilliseconds();
            }
            break;
        case CAutoPilot::TEMPACT_REVERSE_RIGHT:
            GasPedal = -0.75f;
            BrakePedal = 0.0f;
            HandBrake = false;
            SteerAngle = -FindMaxSteerAngle(pVehicle);
            if (CTimer::GetTimeInMilliseconds() > pVehicle->AutoPilot.TempActionFinish)
            {
                pVehicle->AutoPilot.TempAction = CAutoPilot::TEMPACT_NONE;
                pVehicle->AutoPilot.LastTimeNotStuck = CTimer::GetTimeInMilliseconds();
            }
            break;
        case CAutoPilot::TEMPACT_HANDBRAKETURNLEFT:
            HandBrake = true;
            SteerAngle = 1.0f;
            GasPedal = 0.0f;
            BrakePedal = 0.0f;
            if (CTimer::GetTimeInMilliseconds() > pVehicle->AutoPilot.TempActionFinish)
            {
                pVehicle->AutoPilot.TempAction = CAutoPilot::TEMPACT_NONE;
            }
            break;
        case CAutoPilot::TEMPACT_HANDBRAKETURNRIGHT:
            HandBrake = true;
            SteerAngle = -1.0f;
            GasPedal = 0.0f;
            BrakePedal = 0.0f;
            if (CTimer::GetTimeInMilliseconds() > pVehicle->AutoPilot.TempActionFinish)
            {
                pVehicle->AutoPilot.TempAction = CAutoPilot::TEMPACT_NONE;
            }
            break;
        case CAutoPilot::TEMPACT_HANDBRAKESTRAIGHT:
            HandBrake = true;
            SteerAngle = 0.0f;
            GasPedal = 0.0f;
            BrakePedal = 0.0f;
            if (CTimer::GetTimeInMilliseconds() > pVehicle->AutoPilot.TempActionFinish)
            {
                pVehicle->AutoPilot.TempAction = CAutoPilot::TEMPACT_NONE;
            }
            break;
        case CAutoPilot::TEMPACT_TURNLEFT:
            HandBrake = false;
            SteerAngle = 1.0f;
            GasPedal = 1.0f;
            BrakePedal = 0.0f;
            if (CTimer::GetTimeInMilliseconds() > pVehicle->AutoPilot.TempActionFinish)
            {
                pVehicle->AutoPilot.TempAction = CAutoPilot::TEMPACT_NONE;
            }
            break;
        case CAutoPilot::TEMPACT_TURNRIGHT:
            HandBrake = false;
            SteerAngle = -1.0f;
            GasPedal = 1.0f;
            BrakePedal = 0.0f;
            if (CTimer::GetTimeInMilliseconds() > pVehicle->AutoPilot.TempActionFinish)
            {
                pVehicle->AutoPilot.TempAction = CAutoPilot::TEMPACT_NONE;
            }
            break;
        case CAutoPilot::TEMPACT_GOFORWARD:
            HandBrake = false;
            SteerAngle = 0.0f;
            GasPedal = 0.5f;
            BrakePedal = 0.0f;
            if (CTimer::GetTimeInMilliseconds() > pVehicle->AutoPilot.TempActionFinish)
            {
                pVehicle->AutoPilot.TempAction = CAutoPilot::TEMPACT_NONE;
            }
            break;
        case CAutoPilot::TEMPACT_SWIRVELEFT:
        case CAutoPilot::TEMPACT_SWIRVERIGHT:
        case CAutoPilot::TEMPACT_SWIRVELEFT_STOP:
        case CAutoPilot::TEMPACT_SWIRVERIGHT_STOP:
            HandBrake = false;
            SteerAngle = -0.25f;
            if (pVehicle->AutoPilot.TempAction == CAutoPilot::TEMPACT_SWIRVERIGHT ||
                pVehicle->AutoPilot.TempAction == CAutoPilot::TEMPACT_SWIRVERIGHT_STOP)
                SteerAngle = 0.25f;
            GasPedal = 0.0f;
            BrakePedal = 0.001f;
            if (CTimer::GetTimeInMilliseconds() > pVehicle->AutoPilot.TempActionFinish - 1250)
            {
                SteerAngle = -SteerAngle;
            }
            if (CTimer::GetTimeInMilliseconds() > pVehicle->AutoPilot.TempActionFinish)
            {
                if (pVehicle->AutoPilot.TempAction == CAutoPilot::TEMPACT_SWIRVELEFT_STOP ||
                    pVehicle->AutoPilot.TempAction == CAutoPilot::TEMPACT_SWIRVERIGHT_STOP)
                {
                    pVehicle->AutoPilot.TempAction = CAutoPilot::TEMPACT_WAIT;
                    pVehicle->AutoPilot.TempActionFinish = CTimer::GetTimeInMilliseconds() + 4000;
                }
                else
                {
                    pVehicle->AutoPilot.TempAction = CAutoPilot::TEMPACT_NONE;
                }
            }
            break;
        case CAutoPilot::TEMPACT_HEADON_COLLISION:
            HandBrake = false;
            GasPedal = 0.0f;
            if (CTimer::GetTimeInMilliseconds() > pVehicle->AutoPilot.TempActionFinish)
                BrakePedal = 1.0f;
            else
                BrakePedal = 0.0f;

            if (pVehicle->GetSteerAngle() > 0.0f)
                SteerAngle = MIN(0.5, pVehicle->GetSteerAngle() + CTimer::GetTimeStep() * 0.05);
            else
                SteerAngle = MAX(-0.5, pVehicle->GetSteerAngle() - CTimer::GetTimeStep() * 0.05);

            if (CTimer::GetTimeInMilliseconds() > pVehicle->AutoPilot.TempActionFinish)
            {
                pVehicle->AutoPilot.TempAction = CAutoPilot::TEMPACT_NONE;
            }
            break;
        case CAutoPilot::TEMPACT_REVERSE_STRAIGHT:
            HandBrake = false;
            SteerAngle = 0.0f;

            if (DotProduct(pVehicle->GetMoveSpeed(), pVehicle->GetMatrix().GetForward()) > 0.1f)
            {
                GasPedal = 0.0f;
                BrakePedal = 0.5f;
            }
            else
            {
                GasPedal = -0.5f;
                BrakePedal = 0.0f;
            }
            if (CTimer::GetTimeInMilliseconds() > pVehicle->AutoPilot.TempActionFinish)
            {
                pVehicle->AutoPilot.TempAction = CAutoPilot::TEMPACT_NONE;
            }
            break;
        case CAutoPilot::TEMPACT_BOOST_USE_STEERING_ANGLE:
            HandBrake = false;
            SteerAngle = pVehicle->GetSteerAngle();
            GasPedal = 1.0f;
            BrakePedal = 0.0f;

            pVehicle->SetMoveSpeed(pVehicle->GetMoveSpeed() +
                                   pVehicle->GetForward() * (CTimer::GetTimeStep() * 0.012f));

            if (CTimer::GetTimeInMilliseconds() > pVehicle->AutoPilot.TempActionFinish)
            {
                pVehicle->AutoPilot.TempAction = CAutoPilot::TEMPACT_NONE;
            }
            break;
        case CAutoPilot::TEMPACT_PLANE_FLY_UP:
        case CAutoPilot::TEMPACT_PLANE_FLY_STRAIGHT:
        case CAutoPilot::TEMPACT_PLANE_SHARP_LEFT:
        case CAutoPilot::TEMPACT_PLANE_SHARP_RIGHT:
            if (CTimer::GetTimeInMilliseconds() > pVehicle->AutoPilot.TempActionFinish)
            {
                pVehicle->AutoPilot.TempAction = CAutoPilot::TEMPACT_NONE;
            }
            // fall through: the plane manoeuvres only time out here; the mission still steers
        default:
            SteerAICarWithPhysics_OnlyMission(pVehicle, &SteerAngle, &GasPedal, &BrakePedal, &HandBrake);
            break;
        }
    }

    pVehicle->SetIsHandbrakeOn(HandBrake);
    pVehicle->SetSteerAngle(SteerAngle);
    pVehicle->SetGasPedal(GasPedal);
    pVehicle->SetBrakePedal(BrakePedal);

    if (pVehicle->GetModelIndex() == MODEL_VORTEX)
    {
        ((CPlane *)pVehicle)->m_fThrottleControl = GasPedal;
        ((CPlane *)pVehicle)->m_fYawControl = SteerAngle;
    }
}

void CCarCtrl::SteerAICarWithPhysics_OnlyMission(CVehicle *pVehicle, float *pSteerAngle, float *pGasPedal,
                                                 float *pBrakePedal, bool *pHandBrake)
{
    switch (pVehicle->AutoPilot.Mission)
    {
    case CAutoPilot::MISSION_RAMPLAYER_CLOSE:
    {
        CVector RamCoors = FindPlayerCoors(-1);
        if (FindPlayerVehicle(-1, false))
        {
            float DotPr =
                DotProduct(FindPlayerVehicle(-1, false)->GetMatrix().GetForward(), pVehicle->GetMatrix().GetForward());

            // ram the player's car from the side
            if ((pVehicle->RandomSeed & 1) && DotPr > 0.5f)
            {
                float PlayerCarWidth =
                    CModelInfo::GetColModel(FindPlayerVehicle(-1, false)->GetModelIndex()).GetBoundBoxMax().x;
                float OurCarWidth = CModelInfo::GetColModel(pVehicle->GetModelIndex()).GetBoundBoxMax().x;

                if (pVehicle->RandomSeed & 2)
                {
                    // the matrix operand first (the line table's columns): the fmul then differs between the
                    // branches, so only the call and the load are hoisted above the test and arm64 fuses the
                    // rest into fmadd/fmsub
                    RamCoors.x +=
                        FindPlayerVehicle(-1, false)->GetMatrix().GetRight().x * (PlayerCarWidth + OurCarWidth - 0.2f);
                    RamCoors.y +=
                        FindPlayerVehicle(-1, false)->GetMatrix().GetRight().y * (PlayerCarWidth + OurCarWidth - 0.2f);
                }
                else
                {
                    RamCoors.x -=
                        FindPlayerVehicle(-1, false)->GetMatrix().GetRight().x * (PlayerCarWidth + OurCarWidth - 0.2f);
                    RamCoors.y -=
                        FindPlayerVehicle(-1, false)->GetMatrix().GetRight().y * (PlayerCarWidth + OurCarWidth - 0.2f);
                }

                float DistCheck =
                    (FindPlayerVehicle(-1, false)->GetMoveSpeed() - pVehicle->GetMoveSpeed()).Magnitude() * 12.0f +
                    2.0f;
                if (CMaths::Sqrt((pVehicle->GetPosition().x - RamCoors.x) * (pVehicle->GetPosition().x - RamCoors.x) +
                                 (pVehicle->GetPosition().y - RamCoors.y) * (pVehicle->GetPosition().y - RamCoors.y)) <
                        DistCheck &&
                    pVehicle->AutoPilot.TempAction == CAutoPilot::TEMPACT_NONE)
                {
                    // close enough: swerve into it
                    if (pVehicle->RandomSeed & 2)
                        pVehicle->AutoPilot.TempAction = CAutoPilot::TEMPACT_TURNLEFT;
                    else
                        pVehicle->AutoPilot.TempAction = CAutoPilot::TEMPACT_TURNRIGHT;
                    pVehicle->AutoPilot.TempActionFinish = CTimer::GetTimeInMilliseconds() + 250;
                }
            }
            else
            {
                RamCoors.x += FindPlayerVehicle(-1, false)->GetMatrix().GetRight().x * 0.00625f *
                              ((pVehicle->RandomSeed & 255) - 128);
                RamCoors.y += FindPlayerVehicle(-1, false)->GetMatrix().GetRight().y * 0.00625f *
                              ((pVehicle->RandomSeed & 255) - 128);
            }

            if (DotPr < 0.0f)
            {
                // the call first (7136:39, the product at :51)
                RamCoors.x += FindPlayerSpeed(-1).x * (DotPr * -0.02f);
                RamCoors.y += FindPlayerSpeed(-1).y * (DotPr * -0.02f);
            }

            if (pVehicle->GetIsLawEnforcer() && FindPlayerVehicle(-1, false)->GetMoveSpeed().Magnitude2D() > 0.4f)
            {
                CPed *pPassenger = FindPlayerVehicle(-1, false)->PickRandomPassenger();
                if (pPassenger)
                {
                    pPassenger->Say(CONTEXT_GLOBAL_CAR_POLICE_PURSUIT, 0, 1.0f, false, false, false);
                }
            }
        }
        SteerAICarWithPhysicsHeadingForTarget(pVehicle, FindPlayerVehicle(-1, false), RamCoors.x, RamCoors.y,
                                              pSteerAngle, pGasPedal, pBrakePedal, pHandBrake);
    }
    break;
    case CAutoPilot::MISSION_RAMCAR_CLOSE:
    case CAutoPilot::MISSION_KILLPED_CLOSE:
        SteerAICarWithPhysicsHeadingForTarget(pVehicle, (CPhysical *)pVehicle->AutoPilot.pTargetEntity,
                                              pVehicle->AutoPilot.pTargetEntity->GetPosition().x,
                                              pVehicle->AutoPilot.pTargetEntity->GetPosition().y, pSteerAngle,
                                              pGasPedal, pBrakePedal, pHandBrake);
        break;
    case CAutoPilot::MISSION_FOLLOWCAR_CLOSE:
        SteerAICarWithPhysicsHeadingForTarget(pVehicle, (CPhysical *)pVehicle->AutoPilot.pTargetEntity,
                                              pVehicle->AutoPilot.pTargetEntity->GetPosition().x,
                                              pVehicle->AutoPilot.pTargetEntity->GetPosition().y, pSteerAngle,
                                              pGasPedal, pBrakePedal, pHandBrake);
        {
            float DistToTarget =
                (pVehicle->GetPosition() - pVehicle->AutoPilot.pTargetEntity->GetPosition()).Magnitude();
            if (DistToTarget < pVehicle->AutoPilot.FollowCarDistance + 10.0f)
            {
                // match the target's speed to keep the following distance
                float HisSpeed = ((CPhysical *)pVehicle->AutoPilot.pTargetEntity)->GetMoveSpeed().Magnitude2D() * 60.0f;
                float OurSpeed = pVehicle->GetMoveSpeed().Magnitude2D() * 60.0f;
                float DistDiff = DistToTarget - pVehicle->AutoPilot.FollowCarDistance;
                float ReqSpeed, SpeedDiff;

                if (DistDiff < 0.0f)
                    ReqSpeed = HisSpeed + DistDiff * 5.0f;
                else
                    ReqSpeed = HisSpeed + DistDiff * 2.0f;

                SpeedDiff = ReqSpeed - OurSpeed;

                if (SpeedDiff < 0.0f)
                {
                    *pGasPedal = 0.0f;
                    *pBrakePedal = MIN(SpeedDiff / -10.0f, 1.0f);
                }
                else
                {
                    *pGasPedal = MIN(SpeedDiff / 20.0f, 1.0f);
                    *pBrakePedal = 0.0f;
                }
            }
        }
        break;
    case CAutoPilot::MISSION_APPROACHPLAYER_CLOSE:
    {
        float Dist = (FindPlayerCoors(-1) - pVehicle->GetPosition()).Magnitude();
        if (Dist < 10.0f)
        {
            *pSteerAngle = 0.0f;
            *pGasPedal = 0.0f;
            *pBrakePedal = 1.0f;
            *pHandBrake = false;
        }
        else
        {
            CVector Target = FindPlayerCoors(-1);
            if (FindPlayerVehicle(-1, false))
            {
                CVector Delta = pVehicle->GetPosition() - FindPlayerCoors(-1);
                // original bug: the second product uses Delta.x where Delta.y is meant
                if (Delta.x * FindPlayerVehicle(-1, false)->GetMatrix().GetForward().x +
                        Delta.x * FindPlayerVehicle(-1, false)->GetMatrix().GetForward().y >
                    0.0f)
                {
                    // we're in front of the player's car: aim for the closer side of it
                    CVector Candidate1 = FindPlayerVehicle(-1, false)->GetMatrix() * CVector(4.0f, 0.0f, 0.0f);
                    CVector Candidate2 = FindPlayerVehicle(-1, false)->GetMatrix() * CVector(-4.0f, 0.0f, 0.0f);
                    if ((pVehicle->GetPosition() - Candidate1).Magnitude() <
                        (pVehicle->GetPosition() - Candidate2).Magnitude())
                    {
                        Target = Candidate1;
                    }
                    else
                    {
                        Target = Candidate2;
                    }
                }
            }
            SteerAICarWithPhysicsHeadingForTarget(pVehicle, FindPlayerVehicle(-1, false), Target.x, Target.y,
                                                  pSteerAngle, pGasPedal, pBrakePedal, pHandBrake);
        }
    }
    break;
    case CAutoPilot::MISSION_BLOCKPLAYER_CLOSE:
        SteerAICarWithPhysicsTryingToBlockTarget(pVehicle, FindPlayerEntity(-1), FindPlayerCoors(-1).x,
                                                 FindPlayerCoors(-1).y, FindPlayerSpeed(-1).x, FindPlayerSpeed(-1).y,
                                                 pSteerAngle, pGasPedal, pBrakePedal, pHandBrake);
        break;
    case CAutoPilot::MISSION_BLOCKCAR_CLOSE:
        SteerAICarWithPhysicsTryingToBlockTarget(pVehicle, pVehicle->AutoPilot.pTargetEntity,
                                                 pVehicle->AutoPilot.pTargetEntity->GetPosition().x,
                                                 pVehicle->AutoPilot.pTargetEntity->GetPosition().y,
                                                 ((CPhysical *)pVehicle->AutoPilot.pTargetEntity)->GetMoveSpeed().x,
                                                 ((CPhysical *)pVehicle->AutoPilot.pTargetEntity)->GetMoveSpeed().y,
                                                 pSteerAngle, pGasPedal, pBrakePedal, pHandBrake);
        break;
    case CAutoPilot::MISSION_BLOCKPLAYER_HANDBRAKESTOP:
        SteerAICarWithPhysicsTryingToBlockTarget_Stop(pVehicle, FindPlayerCoors(-1).x, FindPlayerCoors(-1).y,
                                                      FindPlayerSpeed(-1).x, FindPlayerSpeed(-1).y, pSteerAngle,
                                                      pGasPedal, pBrakePedal, pHandBrake);
        break;
    case CAutoPilot::MISSION_BLOCKCAR_HANDBRAKESTOP:
        SteerAICarWithPhysicsTryingToBlockTarget_Stop(
            pVehicle, pVehicle->AutoPilot.pTargetEntity->GetPosition().x,
            pVehicle->AutoPilot.pTargetEntity->GetPosition().y,
            ((CPhysical *)pVehicle->AutoPilot.pTargetEntity)->GetMoveSpeed().x,
            ((CPhysical *)pVehicle->AutoPilot.pTargetEntity)->GetMoveSpeed().y, pSteerAngle, pGasPedal, pBrakePedal,
            pHandBrake);
        break;
    // case 0 apart from 10 and 11, and 9, 13 and 24 as three bodies: the block layout (by jump table weight) and the
    // two ldr of 9/13/24's shared block (not one ldrd) need it
    case CAutoPilot::MISSION_NONE:
        *pSteerAngle = 0.0f;
        *pGasPedal = 0.0f;
        *pHandBrake = true;
        *pBrakePedal = 0.5f;
        break;
    case CAutoPilot::MISSION_EMERGENCYVEHICLE_STOP:
    case CAutoPilot::MISSION_STOP_FOREVER:
        *pSteerAngle = 0.0f;
        *pGasPedal = 0.0f;
        *pHandBrake = true;
        *pBrakePedal = 0.5f;
        break;
    case CAutoPilot::MISSION_GOTOCOORDINATES_STRAIGHTLINE:
        SteerAICarWithPhysicsHeadingForTarget(pVehicle, NULL, pVehicle->AutoPilot.TargetCoors.x,
                                              pVehicle->AutoPilot.TargetCoors.y, pSteerAngle, pGasPedal, pBrakePedal,
                                              pHandBrake);
        break;
    case CAutoPilot::MISSION_GOTOCOORDINATES_STRAIGHTLINE_ACCURATE:
        SteerAICarWithPhysicsHeadingForTarget(pVehicle, NULL, pVehicle->AutoPilot.TargetCoors.x,
                                              pVehicle->AutoPilot.TargetCoors.y, pSteerAngle, pGasPedal, pBrakePedal,
                                              pHandBrake);
        break;
    case CAutoPilot::MISSION_SLOWLY_DRIVE_TOWARDS_PLAYER_1:
        SteerAICarWithPhysicsHeadingForTarget(pVehicle, NULL, pVehicle->AutoPilot.TargetCoors.x,
                                              pVehicle->AutoPilot.TargetCoors.y, pSteerAngle, pGasPedal, pBrakePedal,
                                              pHandBrake);
        break;
    case CAutoPilot::MISSION_CRUISE:
    case CAutoPilot::MISSION_RAMPLAYER_FARAWAY:
    case CAutoPilot::MISSION_BLOCKPLAYER_FARAWAY:
    case CAutoPilot::MISSION_GOTOCOORDINATES:
    case CAutoPilot::MISSION_GOTOCOORDINATES_ACCURATE:
    case CAutoPilot::MISSION_RAMCAR_FARAWAY:
    case CAutoPilot::MISSION_BLOCKCAR_FARAWAY:
    case CAutoPilot::MISSION_APPROACHPLAYER_FARAWAY:
    case CAutoPilot::MISSION_FOLLOWCAR_FARAWAY:
    case CAutoPilot::MISSION_KILLPED_FARAWAY:
    case CAutoPilot::MISSION_DO_DRIVEBY_FARAWAY:
    case CAutoPilot::MISSION_ESCORT_LEFT_FARAWAY:
    case CAutoPilot::MISSION_ESCORT_RIGHT_FARAWAY:
    case CAutoPilot::MISSION_ESCORT_REAR_FARAWAY:
    case CAutoPilot::MISSION_ESCORT_FRONT_FARAWAY:
        SteerAICarWithPhysicsFollowPath(pVehicle, pSteerAngle, pGasPedal, pBrakePedal, pHandBrake);
        break;
    case CAutoPilot::MISSION_GOTOCOORDINATES_RACING:
        SteerAICarWithPhysicsFollowPath_Racing(pVehicle, pSteerAngle, pGasPedal, pBrakePedal, pHandBrake);
        break;
    case CAutoPilot::MISSION_FOLLOW_RECORDED_PATH:
        SteerAICarWithPhysicsFollowPreRecordedPath(pVehicle, pSteerAngle, pGasPedal, pBrakePedal, pHandBrake);
        break;
    case CAutoPilot::MISSION_HELI_FLYTOCOORS:
        SteerAIHeliTowardsTargetCoors((CAutomobile *)pVehicle);
        break;
    case CAutoPilot::MISSION_PLANE_FLYTOCOORS:
        SteerAIPlaneTowardsTargetCoors((CAutomobile *)pVehicle);
        break;
    case CAutoPilot::MISSION_GOTOCOORDINATES_ASTHECROWSWIMS:
        SteerAIBoatWithPhysicsHeadingForTarget(pVehicle, pVehicle->AutoPilot.TargetCoors.x,
                                               pVehicle->AutoPilot.TargetCoors.y, pSteerAngle, pGasPedal, pBrakePedal);
        *pHandBrake = false;
        break;
    case CAutoPilot::MISSION_BOAT_ATTACKPLAYER:
        SteerAIBoatWithPhysicsAttackingPlayer(pVehicle, pSteerAngle, pGasPedal, pBrakePedal, pHandBrake);
        break;
    case CAutoPilot::MISSION_BOAT_CIRCLEPLAYER:
        SteerAIBoatWithPhysicsCirclingPlayer(pVehicle, pSteerAngle, pGasPedal, pBrakePedal, pHandBrake);
        break;
    case CAutoPilot::MISSION_SLOWLY_DRIVE_TOWARDS_PLAYER_2:
        SteerAICarWithPhysicsHeadingForTarget(pVehicle, NULL, FindPlayerCoors(-1).x, FindPlayerCoors(-1).y, pSteerAngle,
                                              pGasPedal, pBrakePedal, pHandBrake);
        break;
    case CAutoPilot::MISSION_BLOCKPLAYER_FORWARDANDBACK:
        SteerAICarBlockingPlayerForwardAndBack(pVehicle, pSteerAngle, pGasPedal, pBrakePedal, pHandBrake);
        break;
    case CAutoPilot::MISSION_ESCORT_REAR:
        SteerAICarTowardsPointInEscort(
            pVehicle, (CVehicle *)pVehicle->AutoPilot.pTargetEntity, 0.0f,
            -(CModelInfo::GetColModel(pVehicle->GetModelIndex()).GetBoundBoxMax().y +
              CModelInfo::GetColModel(pVehicle->AutoPilot.pTargetEntity->GetModelIndex()).GetBoundBoxMax().y + 7.0f),
            pSteerAngle, pGasPedal, pBrakePedal, pHandBrake);
        break;
    case CAutoPilot::MISSION_ESCORT_FRONT:
        SteerAICarTowardsPointInEscort(
            pVehicle, (CVehicle *)pVehicle->AutoPilot.pTargetEntity, 0.0f,
            CModelInfo::GetColModel(pVehicle->GetModelIndex()).GetBoundBoxMax().y +
                CModelInfo::GetColModel(pVehicle->AutoPilot.pTargetEntity->GetModelIndex()).GetBoundBoxMax().y + 7.0f,
            pSteerAngle, pGasPedal, pBrakePedal, pHandBrake);
        break;
    case CAutoPilot::MISSION_ESCORT_LEFT:
        SteerAICarTowardsPointInEscort(
            pVehicle, (CVehicle *)pVehicle->AutoPilot.pTargetEntity,
            -(CModelInfo::GetColModel(pVehicle->GetModelIndex()).GetBoundBoxMax().x +
              CModelInfo::GetColModel(pVehicle->AutoPilot.pTargetEntity->GetModelIndex()).GetBoundBoxMax().x + 2.0f),
            0.0f, pSteerAngle, pGasPedal, pBrakePedal, pHandBrake);
        break;
    case CAutoPilot::MISSION_ESCORT_RIGHT:
        SteerAICarTowardsPointInEscort(
            pVehicle, (CVehicle *)pVehicle->AutoPilot.pTargetEntity,
            CModelInfo::GetColModel(pVehicle->GetModelIndex()).GetBoundBoxMax().x +
                CModelInfo::GetColModel(pVehicle->AutoPilot.pTargetEntity->GetModelIndex()).GetBoundBoxMax().x + 2.0f,
            0.0f, pSteerAngle, pGasPedal, pBrakePedal, pHandBrake);
        break;
    case CAutoPilot::MISSION_PLANE_ATTACK_PLAYER:
    case CAutoPilot::MISSION_PLANE_ATTACK_PLAYER_POLICE:
        GetAIPlaneToAttackPlayer((CAutomobile *)pVehicle);
        break;
    case CAutoPilot::MISSION_PLANE_FLYINDIRECTION:
        GetAIPlaneToFlyInDirection((CAutomobile *)pVehicle);
        break;
    case CAutoPilot::MISSION_PLANE_FOLLOW_ENTITY:
        SteerAIPlaneToFollowEntity((CAutomobile *)pVehicle);
        break;
    case CAutoPilot::MISSION_PLANE_CRASH_AND_BURN:
        SteerAIPlaneToCrashAndBurn((CAutomobile *)pVehicle);
        break;
    case CAutoPilot::MISSION_HELI_CRASH_AND_BURN:
        SteerAIHeliToCrashAndBurn((CAutomobile *)pVehicle);
        break;
    case CAutoPilot::MISSION_HELI_ATTACK_PLAYER:
    case CAutoPilot::MISSION_HELI_ATTACK_PLAYER_FLY_AWAY:
        GetAIHeliToAttackPlayer((CAutomobile *)pVehicle);
        break;
    case CAutoPilot::MISSION_HELI_FLYINDIRECTION:
        GetAIHeliToFlyInDirection((CAutomobile *)pVehicle);
        break;
    case CAutoPilot::MISSION_HELI_FOLLOW_ENTITY:
    case CAutoPilot::MISSION_HELI_NEWS_BEHAVIOUR:
        SteerAIHeliToFollowEntity((CAutomobile *)pVehicle);
        break;
    case CAutoPilot::MISSION_HELI_POLICE_BEHAVIOUR:
        SteerAIHeliAsPoliceHeli((CAutomobile *)pVehicle);
        break;
    case CAutoPilot::MISSION_HELI_FLY_AWAY_FROM_PLAYER:
        SteerAIHeliFlyingAwayFromPlayer((CAutomobile *)pVehicle);
        break;
    case CAutoPilot::MISSION_PARK_PERPENDICULAR:
    case CAutoPilot::MISSION_PARK_PERPENDICULAR_2:
        SteerAICarParkPerpendicular(pVehicle, pSteerAngle, pGasPedal, pBrakePedal, pHandBrake);
        break;
    case CAutoPilot::MISSION_PARK_PARALLEL:
    case CAutoPilot::MISSION_PARK_PARALLEL_2:
        SteerAICarParkParallel(pVehicle, pSteerAngle, pGasPedal, pBrakePedal, pHandBrake);
        break;
    case CAutoPilot::MISSION_HELI_LAND:
    case CAutoPilot::MISSION_HELI_LAND_TOUCHING_DOWN:
        SteerAIHeliToLand((CAutomobile *)pVehicle);
        break;
    case CAutoPilot::MISSION_HELI_KEEP_ENTITY_IN_VIEW:
        SteerAIHeliToKeepEntityInView((CAutomobile *)pVehicle);
        break;
    case CAutoPilot::MISSION_DO_DRIVEBY_CLOSE:
        if (pVehicle->AutoPilot.pTargetEntity)
        {
            // circle the target entity
            CVector TargetCoors = pVehicle->AutoPilot.pTargetEntity->GetPosition();
            CVector Perp(TargetCoors.y - pVehicle->GetPosition().y, pVehicle->GetPosition().x - TargetCoors.x, 0.0f);
            Perp.Normalise();
            Perp *= 10.0f;
            if (pVehicle->RandomSeed & 1)
                Perp = -Perp;
            TargetCoors += Perp;
            SteerAICarWithPhysicsHeadingForTarget(pVehicle, NULL, TargetCoors.x, TargetCoors.y, pSteerAngle, pGasPedal,
                                                  pBrakePedal, pHandBrake);
        }
        break;
    case CAutoPilot::MISSION_PLANE_DOG_FIGHT_ENTITY:
        GetAIPlaneToDoDogFight((CAutomobile *)pVehicle);
        break;
    case CAutoPilot::MISSION_PLANE_DOG_FIGHT_PLAYER:
        GetAIPlaneToDoDogFightAgainstPlayer((CAutomobile *)pVehicle);
        break;
    }
}

float CCarCtrl::FindMaxSteerAngle(CVehicle *pVehicle)
{
    float Speed = pVehicle->GetMoveSpeed().Magnitude();
    float MaxForSpeed, BaseVal;

    if (Speed > MAX_STEER_SPEED)
        MaxForSpeed = MAX_STEER_ANGLE_FAST;
    else
        MaxForSpeed = 0.9f - Speed;

    BaseVal = MAX_STEER_ANGLE;
    return MIN(MaxForSpeed, BaseVal);
}

bool CCarCtrl::StopCarIfNodesAreInvalid(CVehicle *pVehicle)
{
    if (pVehicle->AutoPilot.OldLink.IsEmpty() || !ThePaths.IsRegionLoaded(pVehicle->AutoPilot.OldLink) ||
        pVehicle->AutoPilot.NewLink.IsEmpty() || !ThePaths.IsRegionLoaded(pVehicle->AutoPilot.NewLink) ||
        pVehicle->AutoPilot.OldNode.IsEmpty() || !ThePaths.IsRegionLoaded(pVehicle->AutoPilot.OldNode) ||
        pVehicle->AutoPilot.NewNode.IsEmpty() || !ThePaths.IsRegionLoaded(pVehicle->AutoPilot.NewNode))
    {
        pVehicle->AutoPilot.bWaitForValidNodes = true;
        return true;
    }
    return false;
}

// Same code as SteerPlayerWhilstCruising with the node check first. The BMX pedalling check tests the vehicle type before
// SpeedDiff (the line table has the SpeedDiff compare a line or two below the if): written the other way round the code is
// the same but SimplifyCFG keeps two branches instead of one and-ed condition, and the changed block frequencies move the
// register allocation of the whole function
void CCarCtrl::SteerAICarWithPhysicsFollowPath(CVehicle *pVehicle, float *pSteerAngle, float *pGasPedal,
                                               float *pBrakePedal, bool *pHandBrake)
{
    float TargetOrientation, CarOrientation, AngleDiff;
    float CarDirX, CarDirY, Length;
    float DistanceToLink, DistanceToNewLink, SpeedMultiplierBend;
    float OldDirX, OldDirY, NewDirX, NewDirY, dX, dY, dX2, dY2;
    float Speed, ReqSpeed, SpeedDiff;
    float SpeedMultiplier, CarToFirstNode;
    float SpeedMultiplierTraffic, OrientationOldLink, OrientationNewLink;
    CVector TargetCoors, SpeedVector;
    float OldLaneOffset, NewLaneOffset;
    float OldLinkCoorsX, OldLinkCoorsY, NewLinkCoorsX, NewLinkCoorsY;
    float DotP, MaxSteerAngle;
    CVector Target;

    if (StopCarIfNodesAreInvalid(pVehicle))
        return;

    CarDirX = pVehicle->GetMatrix().GetForward().x;
    CarDirY = pVehicle->GetMatrix().GetForward().y;
    Length = CMaths::Sqrt(CarDirX * CarDirX + CarDirY * CarDirY);
    if (Length != 0.0f)
    {
        CarDirX /= Length;
        CarDirY /= Length;
    }
    else
    {
        CarDirX = 1.0f;
    }

    OldDirX = DIRB_TO_FLT(ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->DirXb) *
              pVehicle->AutoPilot.InvertDirOldLink;
    OldDirY = DIRB_TO_FLT(ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->DirYb) *
              pVehicle->AutoPilot.InvertDirOldLink;

    NewDirX = DIRB_TO_FLT(ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->DirXb) *
              pVehicle->AutoPilot.InvertDirNewLink;
    NewDirY = DIRB_TO_FLT(ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->DirYb) *
              pVehicle->AutoPilot.InvertDirNewLink;

    OldLaneOffset =
        (pVehicle->AutoPilot.OldLane + ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->OneWayLaneOffset()) *
        LANE_WIDTH;
    NewLaneOffset =
        (pVehicle->AutoPilot.NewLane + ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->OneWayLaneOffset()) *
        LANE_WIDTH;

    if (pVehicle->GetVehicleType() == VEHICLE_TYPE_BMX)
    {
        OldLaneOffset += LANE_OFFSET_IN_LANES * LANE_WIDTH;
        NewLaneOffset += LANE_OFFSET_IN_LANES * LANE_WIDTH;
    }

    OldLinkCoorsX = ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->GetCoorsX() + OldLaneOffset * OldDirY;
    OldLinkCoorsY = ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->GetCoorsY() - OldLaneOffset * OldDirX;

    NewLinkCoorsX = ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->GetCoorsX() + NewLaneOffset * NewDirY;
    NewLinkCoorsY = ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->GetCoorsY() - NewLaneOffset * NewDirX;

    dX = pVehicle->GetPosition().x - OldLinkCoorsX;
    dY = pVehicle->GetPosition().y - OldLinkCoorsY;
    DistanceToLink = CMaths::Sqrt(dX * dX + dY * dY);

    dX2 = NewLinkCoorsX - OldLinkCoorsX;
    dY2 = NewLinkCoorsY - OldLinkCoorsY;
    DistanceToNewLink = CMaths::Sqrt(dX2 * dX2 + dY2 * dY2);

    // have we passed the old link (or are close enough to it)?
    DotP = dX2 * dX + dY2 * dY;

    if (DistanceToLink < 5.0f || (DotP > 0.0f && DistanceToLink < 8.0f) ||
        DotP / (DistanceToLink * DistanceToNewLink) > 0.7f ||
        pVehicle->AutoPilot.NewLink == pVehicle->AutoPilot.OldLink)
    {
        if (PickNextNodeAccordingStrategy(pVehicle))
        {
            // the roads give no useful path (none found, far longer than the straight line, or used up): a far-away
            // mission becomes its close version, which heads straight for the target
            switch (pVehicle->AutoPilot.Mission)
            {
            case CAutoPilot::MISSION_GOTOCOORDINATES:
                pVehicle->AutoPilot.Mission = CAutoPilot::MISSION_GOTOCOORDINATES_STRAIGHTLINE;
                SteerAICarWithPhysicsHeadingForTarget(pVehicle, NULL, pVehicle->AutoPilot.TargetCoors.x,
                                                      pVehicle->AutoPilot.TargetCoors.y, pSteerAngle, pGasPedal,
                                                      pBrakePedal, pHandBrake);
                return;
            case CAutoPilot::MISSION_GOTOCOORDINATES_ACCURATE:
                pVehicle->AutoPilot.Mission = CAutoPilot::MISSION_GOTOCOORDINATES_STRAIGHTLINE_ACCURATE;
                SteerAICarWithPhysicsHeadingForTarget(pVehicle, NULL, pVehicle->AutoPilot.TargetCoors.x,
                                                      pVehicle->AutoPilot.TargetCoors.y, pSteerAngle, pGasPedal,
                                                      pBrakePedal, pHandBrake);
                return;
            case CAutoPilot::MISSION_BLOCKPLAYER_FARAWAY:
                pVehicle->AutoPilot.Mission = CAutoPilot::MISSION_BLOCKPLAYER_CLOSE;
                TargetCoors = FindPlayerCoors(-1);
                SteerAICarWithPhysicsHeadingForTarget(pVehicle, NULL, TargetCoors.x, TargetCoors.y, pSteerAngle,
                                                      pGasPedal, pBrakePedal, pHandBrake);
                return;
            case CAutoPilot::MISSION_APPROACHPLAYER_FARAWAY:
                pVehicle->AutoPilot.Mission = CAutoPilot::MISSION_APPROACHPLAYER_CLOSE;
                TargetCoors = FindPlayerCoors(-1);
                SteerAICarWithPhysicsHeadingForTarget(pVehicle, NULL, TargetCoors.x, TargetCoors.y, pSteerAngle,
                                                      pGasPedal, pBrakePedal, pHandBrake);
                return;
            case CAutoPilot::MISSION_RAMPLAYER_FARAWAY:
                pVehicle->AutoPilot.Mission = CAutoPilot::MISSION_RAMPLAYER_CLOSE;
                TargetCoors = FindPlayerCoors(-1);
                SteerAICarWithPhysicsHeadingForTarget(pVehicle, NULL, TargetCoors.x, TargetCoors.y, pSteerAngle,
                                                      pGasPedal, pBrakePedal, pHandBrake);
                return;
            case CAutoPilot::MISSION_RAMCAR_FARAWAY:
                pVehicle->AutoPilot.Mission = CAutoPilot::MISSION_RAMCAR_CLOSE;
                SteerAICarWithPhysicsHeadingForTarget(pVehicle, NULL,
                                                      pVehicle->AutoPilot.pTargetEntity->GetPosition().x,
                                                      pVehicle->AutoPilot.pTargetEntity->GetPosition().y, pSteerAngle,
                                                      pGasPedal, pBrakePedal, pHandBrake);
                return;
            case CAutoPilot::MISSION_BLOCKCAR_FARAWAY:
                pVehicle->AutoPilot.Mission = CAutoPilot::MISSION_BLOCKCAR_CLOSE;
                SteerAICarWithPhysicsHeadingForTarget(pVehicle, NULL,
                                                      pVehicle->AutoPilot.pTargetEntity->GetPosition().x,
                                                      pVehicle->AutoPilot.pTargetEntity->GetPosition().y, pSteerAngle,
                                                      pGasPedal, pBrakePedal, pHandBrake);
                return;
            case CAutoPilot::MISSION_ESCORT_LEFT_FARAWAY:
            case CAutoPilot::MISSION_ESCORT_RIGHT_FARAWAY:
            case CAutoPilot::MISSION_ESCORT_REAR_FARAWAY:
            case CAutoPilot::MISSION_ESCORT_FRONT_FARAWAY:
                pVehicle->AutoPilot.Mission = pVehicle->AutoPilot.Mission - (CAutoPilot::MISSION_ESCORT_LEFT_FARAWAY -
                                                                             CAutoPilot::MISSION_ESCORT_LEFT);
                SteerAICarWithPhysicsHeadingForTarget(pVehicle, NULL,
                                                      pVehicle->AutoPilot.pTargetEntity->GetPosition().x,
                                                      pVehicle->AutoPilot.pTargetEntity->GetPosition().y, pSteerAngle,
                                                      pGasPedal, pBrakePedal, pHandBrake);
                return;
            }
        }

        if (!ThePaths.IsRegionLoaded(pVehicle->AutoPilot.OldLink) ||
            !ThePaths.IsRegionLoaded(pVehicle->AutoPilot.NewLink))
        {
            *pBrakePedal = 1.0f;
            *pGasPedal = 0.0f;
            *pSteerAngle = 0.0f;
            *pHandBrake = false;
            return;
        }

        OldLaneOffset =
            (pVehicle->AutoPilot.OldLane + ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->OneWayLaneOffset()) *
            LANE_WIDTH;

        dX = ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->GetCoorsX() + OldLaneOffset * OldDirY -
             pVehicle->GetPosition().x;
        dY = ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->GetCoorsY() - OldLaneOffset * OldDirX -
             pVehicle->GetPosition().y;
        DistanceToLink = CMaths::Sqrt(dX * dX + dY * dY);

        OldDirX = DIRB_TO_FLT(ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->DirXb) *
                  pVehicle->AutoPilot.InvertDirOldLink;
        OldDirY = DIRB_TO_FLT(ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->DirYb) *
                  pVehicle->AutoPilot.InvertDirOldLink;
        NewDirX = DIRB_TO_FLT(ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->DirXb) *
                  pVehicle->AutoPilot.InvertDirNewLink;
        NewDirY = DIRB_TO_FLT(ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->DirYb) *
                  pVehicle->AutoPilot.InvertDirNewLink;
    }

    // aim at a point before the link, closer as we get nearer
    OldLinkCoorsX = ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->GetCoorsX() + OldLaneOffset * OldDirY;
    OldLinkCoorsY = ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->GetCoorsY() - OldLaneOffset * OldDirX;
    Target.x = OldLinkCoorsX - OldDirX * DistanceToLink * 0.35f;
    Target.y = OldLinkCoorsY - OldDirY * DistanceToLink * 0.35f;

    if (DistanceToLink > BEND_SLOWDOWN_DIST)
    {
        Target.x = OldLinkCoorsX;
        Target.y = OldLinkCoorsY;
    }

    TargetOrientation =
        CGeneral::GetATanOfXY(Target.x - pVehicle->GetPosition().x, Target.y - pVehicle->GetPosition().y);
    CarOrientation = CGeneral::GetATanOfXY(CarDirX, CarDirY);

    if (pVehicle->AutoPilot.DrivingMode == CAutoPilot::DRIVINGMODE_AVOIDCARS ||
        pVehicle->AutoPilot.DrivingMode == CAutoPilot::DRIVINGMODE_AVOIDCARS_OBEYLIGHTS ||
        pVehicle->AutoPilot.DrivingMode == CAutoPilot::DRIVINGMODE_AVOIDCARS_STOPFORPEDS_OBEYLIGHTS)
    {
        TargetOrientation = FindAngleToWeaveThroughTraffic(pVehicle, NULL, TargetOrientation, CarOrientation, 1.0f);
    }

    AngleDiff = TargetOrientation - CarOrientation;

    while (AngleDiff < -PI)
        AngleDiff += TWOPI;
    while (AngleDiff > PI)
        AngleDiff -= TWOPI;

    MaxSteerAngle = FindMaxSteerAngle(pVehicle);
    AngleDiff = MAX(AngleDiff, -MaxSteerAngle);
    AngleDiff = MIN(AngleDiff, MaxSteerAngle);

    Speed = DotProduct(pVehicle->GetMoveSpeed(), pVehicle->GetMatrix().GetForward()) * 60.0f;

    switch (pVehicle->AutoPilot.DrivingMode)
    {
    case CAutoPilot::DRIVINGMODE_STOPFORCARS:
    case CAutoPilot::DRIVINGMODE_SLOWDOWNFORCARS:
    case CAutoPilot::DRIVINGMODE_STOPFORCARS_IGNORELIGHTS:
    case CAutoPilot::DRIVINGMODE_AVOIDCARS_STOPFORPEDS_OBEYLIGHTS:
        SpeedMultiplierTraffic = FindMaximumSpeedForThisCarInTraffic(pVehicle) / pVehicle->AutoPilot.CruiseSpeed;
        break;
    default:
        SpeedMultiplierTraffic = 1.0f;
        break;
    }

    switch (pVehicle->AutoPilot.DrivingMode)
    {
    case CAutoPilot::DRIVINGMODE_STOPFORCARS:
    case CAutoPilot::DRIVINGMODE_SLOWDOWNFORCARS:
    case CAutoPilot::DRIVINGMODE_AVOIDCARS_OBEYLIGHTS:
    case CAutoPilot::DRIVINGMODE_AVOIDCARS_STOPFORPEDS_OBEYLIGHTS:
        if (CTrafficLights::ShouldCarStopForLight(pVehicle, false))
        {
            CCarAI::CarHasReasonToStop(pVehicle);
            SpeedMultiplierTraffic = 0.0f;
        }
        break;
    }

    if (CTrafficLights::ShouldCarStopForBridge(pVehicle))
    {
        CCarAI::CarHasReasonToStop(pVehicle);
        SpeedMultiplierTraffic = 0.0f;
    }

    // slow down when the car isn't pointing at the link or the road bends
    OldLaneOffset =
        (pVehicle->AutoPilot.OldLane + ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->OneWayLaneOffset()) *
        LANE_WIDTH;

    CarToFirstNode = CGeneral::GetATanOfXY(ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->GetCoorsX() +
                                               OldLaneOffset * OldDirY - pVehicle->GetPosition().x,
                                           ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->GetCoorsY() -
                                               OldLaneOffset * OldDirX - pVehicle->GetPosition().y);

    SpeedMultiplier =
        FindSpeedMultiplier(CarToFirstNode - CarOrientation, BEND_MAX_ANGLE, BEND_MIN_ANGLE, BEND_MIN_SPEED);

    OrientationOldLink = CGeneral::GetATanOfXY(OldDirX, OldDirY);
    OrientationNewLink = CGeneral::GetATanOfXY(NewDirX, NewDirY);
    SpeedMultiplierBend = FindSpeedMultiplier(OrientationOldLink - OrientationNewLink, 0.1f, 1.2f, 0.4f);

    if (DistanceToLink > BEND_SLOWDOWN_DIST || pVehicle->AutoPilot.CruiseSpeed < 12)
        SpeedMultiplierBend = 1.0f;
    else
        // The bend's factor first (line 8145: the `-`s at columns 30, 38 and 69, the `/` at 86).
        SpeedMultiplierBend = 1.0f - (1.0f - SpeedMultiplierBend) * (1.0f - DistanceToLink / BEND_SLOWDOWN_DIST);

    SpeedMultiplier = MIN(MIN(SpeedMultiplier, SpeedMultiplierBend), SpeedMultiplierTraffic);

    ReqSpeed = SpeedMultiplier * pVehicle->AutoPilot.CruiseSpeed;

    SpeedDiff = ReqSpeed - Speed;

    *pBrakePedal = 0.0f;

    if (ReqSpeed < 0.05f && SpeedDiff < 0.03f)
    {
        *pBrakePedal = 1.0f;
        *pGasPedal = 0.0f;
    }
    else if (SpeedDiff > 0.0f)
    {
        *pGasPedal = MIN(SpeedDiff * (Speed < 2.0f ? 0.25f : 0.125f), 1.0f);

        if (pVehicle->GetVehicleType() == VEHICLE_TYPE_BMX && SpeedDiff > 3.0f)
        {
            CBmx *pBmx = (CBmx *)pVehicle;
            if (pBmx->m_fControlPedaling <= 0.0f)
                pBmx->m_fControlPedaling = 10.0f;
        }
    }
    else
    {
        *pGasPedal = 0.0f;

        *pBrakePedal = MIN(SpeedDiff / -12.0f, 0.5f);
    }

    *pSteerAngle = AngleDiff;
    *pHandBrake = false;

    // a car heading for its target coordinates that has arrived sideways turns around
    if ((pVehicle->AutoPilot.Mission == CAutoPilot::MISSION_GOTOCOORDINATES ||
         pVehicle->AutoPilot.Mission == CAutoPilot::MISSION_GOTOCOORDINATES_ACCURATE) &&
        pVehicle->AutoPilot.TempAction == CAutoPilot::TEMPACT_NONE)
    {
        float Dist = (pVehicle->GetPosition() - pVehicle->AutoPilot.TargetCoors).Magnitude();

        if (Dist < 8.0f)
        {
            // original bug: this projects the car's position, not its offset from TargetCoors, on its heading, so the
            // test depends on where on the map the car is
            float Forward = DotProduct(pVehicle->GetPosition(), pVehicle->GetMatrix().GetForward());

            if (ABS(Forward) / Dist < 0.2f)
            {
                pVehicle->AutoPilot.TempAction = CAutoPilot::TEMPACT_REVERSE;
                pVehicle->AutoPilot.TempActionFinish = CTimer::GetTimeInMilliseconds() + 2000;
            }
        }
    }
}

// The BMX pedalling check tests the vehicle type before SpeedDiff, as in SteerAICarWithPhysicsFollowPath
void CCarCtrl::SteerPlayerWhilstCruising(CVehicle *pVehicle, float *pSteerAngle, float *pGasPedal, float *pBrakePedal,
                                         bool *pHandBrake)
{
    float TargetOrientation, CarOrientation, AngleDiff;
    float CarDirX, CarDirY, Length;
    float DistanceToLink, DistanceToNewLink, SpeedMultiplierBend;
    float OldDirX, OldDirY, NewDirX, NewDirY, dX, dY, dX2, dY2;
    float Speed, ReqSpeed, SpeedDiff;
    float SpeedMultiplier, CarToFirstNode;
    float SpeedMultiplierTraffic, OrientationOldLink, OrientationNewLink;
    CVector TargetCoors, SpeedVector;
    float OldLaneOffset, NewLaneOffset;
    float OldLinkCoorsX, OldLinkCoorsY, NewLinkCoorsX, NewLinkCoorsY;
    float DotP, MaxSteerAngle;
    CVector Target;

    CarDirX = pVehicle->GetMatrix().GetForward().x;
    CarDirY = pVehicle->GetMatrix().GetForward().y;
    Length = CMaths::Sqrt(CarDirX * CarDirX + CarDirY * CarDirY);
    if (Length != 0.0f)
    {
        CarDirX /= Length;
        CarDirY /= Length;
    }
    else
    {
        CarDirX = 1.0f;
    }

    if (!ThePaths.IsRegionLoaded(pVehicle->AutoPilot.OldLink) || !ThePaths.IsRegionLoaded(pVehicle->AutoPilot.NewLink))
    {
        *pBrakePedal = 1.0f;
        *pGasPedal = 0.0f;
        *pSteerAngle = 0.0f;
        *pHandBrake = false;
        return;
    }

    OldDirX = DIRB_TO_FLT(ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->DirXb) *
              pVehicle->AutoPilot.InvertDirOldLink;
    OldDirY = DIRB_TO_FLT(ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->DirYb) *
              pVehicle->AutoPilot.InvertDirOldLink;

    NewDirX = DIRB_TO_FLT(ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->DirXb) *
              pVehicle->AutoPilot.InvertDirNewLink;
    NewDirY = DIRB_TO_FLT(ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->DirYb) *
              pVehicle->AutoPilot.InvertDirNewLink;

    OldLaneOffset =
        (pVehicle->AutoPilot.OldLane + ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->OneWayLaneOffset()) *
        LANE_WIDTH;
    NewLaneOffset =
        (pVehicle->AutoPilot.NewLane + ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->OneWayLaneOffset()) *
        LANE_WIDTH;

    if (pVehicle->GetVehicleType() == VEHICLE_TYPE_BMX)
    {
        OldLaneOffset += LANE_OFFSET_IN_LANES * LANE_WIDTH;
        NewLaneOffset += LANE_OFFSET_IN_LANES * LANE_WIDTH;
    }

    OldLinkCoorsX = ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->GetCoorsX() + OldLaneOffset * OldDirY;
    OldLinkCoorsY = ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->GetCoorsY() - OldLaneOffset * OldDirX;

    NewLinkCoorsX = ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->GetCoorsX() + NewLaneOffset * NewDirY;
    NewLinkCoorsY = ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->GetCoorsY() - NewLaneOffset * NewDirX;

    dX = pVehicle->GetPosition().x - OldLinkCoorsX;
    dY = pVehicle->GetPosition().y - OldLinkCoorsY;
    DistanceToLink = CMaths::Sqrt(dX * dX + dY * dY);

    dX2 = NewLinkCoorsX - OldLinkCoorsX;
    dY2 = NewLinkCoorsY - OldLinkCoorsY;
    DistanceToNewLink = CMaths::Sqrt(dX2 * dX2 + dY2 * dY2);

    // have we passed the old link (or are close enough to it)?
    DotP = dX2 * dX + dY2 * dY;

    if (DistanceToLink < 5.0f || (DotP > 0.0f && DistanceToLink < 8.0f) ||
        DotP / (DistanceToLink * DistanceToNewLink) > 0.7f ||
        pVehicle->AutoPilot.NewLink == pVehicle->AutoPilot.OldLink)
    {
        if (PickNextNodeAccordingStrategy(pVehicle))
        {
            // the roads give no useful path (none found, far longer than the straight line, or used up): a far-away
            // mission becomes its close version, which heads straight for the target
            switch (pVehicle->AutoPilot.Mission)
            {
            case CAutoPilot::MISSION_GOTOCOORDINATES:
                pVehicle->AutoPilot.Mission = CAutoPilot::MISSION_GOTOCOORDINATES_STRAIGHTLINE;
                SteerAICarWithPhysicsHeadingForTarget(pVehicle, NULL, pVehicle->AutoPilot.TargetCoors.x,
                                                      pVehicle->AutoPilot.TargetCoors.y, pSteerAngle, pGasPedal,
                                                      pBrakePedal, pHandBrake);
                return;
            case CAutoPilot::MISSION_GOTOCOORDINATES_ACCURATE:
                pVehicle->AutoPilot.Mission = CAutoPilot::MISSION_GOTOCOORDINATES_STRAIGHTLINE_ACCURATE;
                SteerAICarWithPhysicsHeadingForTarget(pVehicle, NULL, pVehicle->AutoPilot.TargetCoors.x,
                                                      pVehicle->AutoPilot.TargetCoors.y, pSteerAngle, pGasPedal,
                                                      pBrakePedal, pHandBrake);
                return;
            case CAutoPilot::MISSION_BLOCKPLAYER_FARAWAY:
                pVehicle->AutoPilot.Mission = CAutoPilot::MISSION_BLOCKPLAYER_CLOSE;
                TargetCoors = FindPlayerCoors(-1);
                SteerAICarWithPhysicsHeadingForTarget(pVehicle, NULL, TargetCoors.x, TargetCoors.y, pSteerAngle,
                                                      pGasPedal, pBrakePedal, pHandBrake);
                return;
            case CAutoPilot::MISSION_APPROACHPLAYER_FARAWAY:
                pVehicle->AutoPilot.Mission = CAutoPilot::MISSION_APPROACHPLAYER_CLOSE;
                TargetCoors = FindPlayerCoors(-1);
                SteerAICarWithPhysicsHeadingForTarget(pVehicle, NULL, TargetCoors.x, TargetCoors.y, pSteerAngle,
                                                      pGasPedal, pBrakePedal, pHandBrake);
                return;
            case CAutoPilot::MISSION_RAMPLAYER_FARAWAY:
                pVehicle->AutoPilot.Mission = CAutoPilot::MISSION_RAMPLAYER_CLOSE;
                TargetCoors = FindPlayerCoors(-1);
                SteerAICarWithPhysicsHeadingForTarget(pVehicle, NULL, TargetCoors.x, TargetCoors.y, pSteerAngle,
                                                      pGasPedal, pBrakePedal, pHandBrake);
                return;
            case CAutoPilot::MISSION_RAMCAR_FARAWAY:
                pVehicle->AutoPilot.Mission = CAutoPilot::MISSION_RAMCAR_CLOSE;
                SteerAICarWithPhysicsHeadingForTarget(pVehicle, NULL,
                                                      pVehicle->AutoPilot.pTargetEntity->GetPosition().x,
                                                      pVehicle->AutoPilot.pTargetEntity->GetPosition().y, pSteerAngle,
                                                      pGasPedal, pBrakePedal, pHandBrake);
                return;
            case CAutoPilot::MISSION_BLOCKCAR_FARAWAY:
                pVehicle->AutoPilot.Mission = CAutoPilot::MISSION_BLOCKCAR_CLOSE;
                SteerAICarWithPhysicsHeadingForTarget(pVehicle, NULL,
                                                      pVehicle->AutoPilot.pTargetEntity->GetPosition().x,
                                                      pVehicle->AutoPilot.pTargetEntity->GetPosition().y, pSteerAngle,
                                                      pGasPedal, pBrakePedal, pHandBrake);
                return;
            case CAutoPilot::MISSION_ESCORT_LEFT_FARAWAY:
            case CAutoPilot::MISSION_ESCORT_RIGHT_FARAWAY:
            case CAutoPilot::MISSION_ESCORT_REAR_FARAWAY:
            case CAutoPilot::MISSION_ESCORT_FRONT_FARAWAY:
                pVehicle->AutoPilot.Mission = pVehicle->AutoPilot.Mission - (CAutoPilot::MISSION_ESCORT_LEFT_FARAWAY -
                                                                             CAutoPilot::MISSION_ESCORT_LEFT);
                SteerAICarWithPhysicsHeadingForTarget(pVehicle, NULL,
                                                      pVehicle->AutoPilot.pTargetEntity->GetPosition().x,
                                                      pVehicle->AutoPilot.pTargetEntity->GetPosition().y, pSteerAngle,
                                                      pGasPedal, pBrakePedal, pHandBrake);
                return;
            }
        }

        if (!ThePaths.IsRegionLoaded(pVehicle->AutoPilot.OldLink) ||
            !ThePaths.IsRegionLoaded(pVehicle->AutoPilot.NewLink))
        {
            *pBrakePedal = 1.0f;
            *pGasPedal = 0.0f;
            *pSteerAngle = 0.0f;
            *pHandBrake = false;
            return;
        }

        OldLaneOffset =
            (pVehicle->AutoPilot.OldLane + ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->OneWayLaneOffset()) *
            LANE_WIDTH;

        dX = ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->GetCoorsX() + OldLaneOffset * OldDirY -
             pVehicle->GetPosition().x;
        dY = ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->GetCoorsY() - OldLaneOffset * OldDirX -
             pVehicle->GetPosition().y;
        DistanceToLink = CMaths::Sqrt(dX * dX + dY * dY);

        OldDirX = DIRB_TO_FLT(ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->DirXb) *
                  pVehicle->AutoPilot.InvertDirOldLink;
        OldDirY = DIRB_TO_FLT(ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->DirYb) *
                  pVehicle->AutoPilot.InvertDirOldLink;
        NewDirX = DIRB_TO_FLT(ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->DirXb) *
                  pVehicle->AutoPilot.InvertDirNewLink;
        NewDirY = DIRB_TO_FLT(ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->DirYb) *
                  pVehicle->AutoPilot.InvertDirNewLink;
    }

    // aim at a point before the link, closer as we get nearer
    OldLinkCoorsX = ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->GetCoorsX() + OldLaneOffset * OldDirY;
    OldLinkCoorsY = ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->GetCoorsY() - OldLaneOffset * OldDirX;
    Target.x = OldLinkCoorsX - OldDirX * DistanceToLink * 0.35f;
    Target.y = OldLinkCoorsY - OldDirY * DistanceToLink * 0.35f;

    if (DistanceToLink > BEND_SLOWDOWN_DIST)
    {
        Target.x = OldLinkCoorsX;
        Target.y = OldLinkCoorsY;
    }

    TargetOrientation =
        CGeneral::GetATanOfXY(Target.x - pVehicle->GetPosition().x, Target.y - pVehicle->GetPosition().y);
    CarOrientation = CGeneral::GetATanOfXY(CarDirX, CarDirY);

    if (pVehicle->AutoPilot.DrivingMode == CAutoPilot::DRIVINGMODE_AVOIDCARS ||
        pVehicle->AutoPilot.DrivingMode == CAutoPilot::DRIVINGMODE_AVOIDCARS_OBEYLIGHTS ||
        pVehicle->AutoPilot.DrivingMode == CAutoPilot::DRIVINGMODE_AVOIDCARS_STOPFORPEDS_OBEYLIGHTS)
    {
        TargetOrientation = FindAngleToWeaveThroughTraffic(pVehicle, NULL, TargetOrientation, CarOrientation, 1.0f);
    }

    AngleDiff = TargetOrientation - CarOrientation;

    while (AngleDiff < -PI)
        AngleDiff += TWOPI;
    while (AngleDiff > PI)
        AngleDiff -= TWOPI;

    MaxSteerAngle = FindMaxSteerAngle(pVehicle);
    AngleDiff = MAX(AngleDiff, -MaxSteerAngle);
    AngleDiff = MIN(AngleDiff, MaxSteerAngle);

    Speed = DotProduct(pVehicle->GetMoveSpeed(), pVehicle->GetMatrix().GetForward()) * 60.0f;

    switch (pVehicle->AutoPilot.DrivingMode)
    {
    case CAutoPilot::DRIVINGMODE_STOPFORCARS:
    case CAutoPilot::DRIVINGMODE_SLOWDOWNFORCARS:
    case CAutoPilot::DRIVINGMODE_STOPFORCARS_IGNORELIGHTS:
    case CAutoPilot::DRIVINGMODE_AVOIDCARS_STOPFORPEDS_OBEYLIGHTS:
        SpeedMultiplierTraffic = FindMaximumSpeedForThisCarInTraffic(pVehicle) / pVehicle->AutoPilot.CruiseSpeed;
        break;
    default:
        SpeedMultiplierTraffic = 1.0f;
        break;
    }

    switch (pVehicle->AutoPilot.DrivingMode)
    {
    case CAutoPilot::DRIVINGMODE_STOPFORCARS:
    case CAutoPilot::DRIVINGMODE_SLOWDOWNFORCARS:
    case CAutoPilot::DRIVINGMODE_AVOIDCARS_OBEYLIGHTS:
    case CAutoPilot::DRIVINGMODE_AVOIDCARS_STOPFORPEDS_OBEYLIGHTS:
        if (CTrafficLights::ShouldCarStopForLight(pVehicle, false))
        {
            CCarAI::CarHasReasonToStop(pVehicle);
            SpeedMultiplierTraffic = 0.0f;
        }
        break;
    }

    if (CTrafficLights::ShouldCarStopForBridge(pVehicle))
    {
        CCarAI::CarHasReasonToStop(pVehicle);
        SpeedMultiplierTraffic = 0.0f;
    }

    // slow down when the car isn't pointing at the link or the road bends
    OldLaneOffset =
        (pVehicle->AutoPilot.OldLane + ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->OneWayLaneOffset()) *
        LANE_WIDTH;

    CarToFirstNode = CGeneral::GetATanOfXY(ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->GetCoorsX() +
                                               OldLaneOffset * OldDirY - pVehicle->GetPosition().x,
                                           ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->GetCoorsY() -
                                               OldLaneOffset * OldDirX - pVehicle->GetPosition().y);

    SpeedMultiplier =
        FindSpeedMultiplier(CarToFirstNode - CarOrientation, BEND_MAX_ANGLE, BEND_MIN_ANGLE, BEND_MIN_SPEED);

    OrientationOldLink = CGeneral::GetATanOfXY(OldDirX, OldDirY);
    OrientationNewLink = CGeneral::GetATanOfXY(NewDirX, NewDirY);
    SpeedMultiplierBend = FindSpeedMultiplier(OrientationOldLink - OrientationNewLink, 0.1f, 1.2f, 0.4f);

    if (DistanceToLink > BEND_SLOWDOWN_DIST || pVehicle->AutoPilot.CruiseSpeed < 12)
        SpeedMultiplierBend = 1.0f;
    else
        // The bend's factor first (line 8145: the `-`s at columns 30, 38 and 69, the `/` at 86).
        SpeedMultiplierBend = 1.0f - (1.0f - SpeedMultiplierBend) * (1.0f - DistanceToLink / BEND_SLOWDOWN_DIST);

    SpeedMultiplier = MIN(MIN(SpeedMultiplier, SpeedMultiplierBend), SpeedMultiplierTraffic);

    ReqSpeed = SpeedMultiplier * pVehicle->AutoPilot.CruiseSpeed;

    SpeedDiff = ReqSpeed - Speed;

    *pBrakePedal = 0.0f;

    if (ReqSpeed < 0.05f && SpeedDiff < 0.03f)
    {
        *pBrakePedal = 1.0f;
        *pGasPedal = 0.0f;
    }
    else if (SpeedDiff > 0.0f)
    {
        *pGasPedal = MIN(SpeedDiff * (Speed < 2.0f ? 0.25f : 0.125f), 1.0f);

        if (pVehicle->GetVehicleType() == VEHICLE_TYPE_BMX && SpeedDiff > 3.0f)
        {
            CBmx *pBmx = (CBmx *)pVehicle;
            if (pBmx->m_fControlPedaling <= 0.0f)
                pBmx->m_fControlPedaling = 10.0f;
        }
    }
    else
    {
        *pGasPedal = 0.0f;

        *pBrakePedal = MIN(SpeedDiff / -12.0f, 0.5f);
    }

    *pSteerAngle = AngleDiff;
    *pHandBrake = false;

    // a car heading for its target coordinates that has arrived sideways turns around
    if ((pVehicle->AutoPilot.Mission == CAutoPilot::MISSION_GOTOCOORDINATES ||
         pVehicle->AutoPilot.Mission == CAutoPilot::MISSION_GOTOCOORDINATES_ACCURATE) &&
        pVehicle->AutoPilot.TempAction == CAutoPilot::TEMPACT_NONE)
    {
        float Dist = (pVehicle->GetPosition() - pVehicle->AutoPilot.TargetCoors).Magnitude();

        if (Dist < 8.0f)
        {
            // original bug: this projects the car's position, not its offset from TargetCoors, on its heading, so the
            // test depends on where on the map the car is
            float Forward = DotProduct(pVehicle->GetPosition(), pVehicle->GetMatrix().GetForward());

            if (ABS(Forward) / Dist < 0.2f)
            {
                pVehicle->AutoPilot.TempAction = CAutoPilot::TEMPACT_REVERSE;
                pVehicle->AutoPilot.TempActionFinish = CTimer::GetTimeInMilliseconds() + 2000;
            }
        }
    }
}

// The racing version of SteerAICarWithPhysicsFollowPath ignores the lanes, but it still works out the links' directions
// (OldDirX..NewDirY) as the other one does, twice, and never uses them (dead code: the DWARF lists the four locals with no
// location). The first set leaves inlined FindLinkPointer calls on lines 8281 and 8284 (three lines apart, like the other
// function's OldDirX/NewDirX) whose loads the link coordinates below reuse; the second (after the node advance, in the
// 24 lines the line table has nothing for after `if (OldNode < NewNode)`, where PickNextNodeToFollowPath recomputes them)
// leaves nothing. Both are needed: assigned twice, the four locals and the FindLinkPointer calls' coerce temporaries
// stay off mem2reg's quick path, which sets the TurnsAhead loop's phi order and with it the DealWithBend_Racing
// arguments' registers (docs/symptoms/dead-code-allocas-set-mem2reg-phi-order.md). The second set's place is a
// reconstruction.
void CCarCtrl::SteerAICarWithPhysicsFollowPath_Racing(CVehicle *pVehicle, float *pSteerAngle, float *pGasPedal,
                                                      float *pBrakePedal, bool *pHandBrake)
{
    float TargetOrientation, BendAngle, DistToBend, CarOrientation, AngleDiff;
    float CarDirX, CarDirY, Length;  // the DWARF's order: the join's phis, and which one arm64 spills, follow it
    float DistanceToLink, DistanceToNewLink, SpeedMultiplierBend;
    float dX, dY, dY2, dX2, OldDirX, OldDirY, NewDirX, NewDirY;
    float Speed, ReqSpeed, SpeedDiff;
    float SpeedMultiplier;
    float SpeedMultiplierTraffic;
    CVector InPoint, TargetCoors, SpeedVector;
    float OldLinkCoorsY, OldLinkCoorsX, NewLinkCoorsY, NewLinkCoorsX;
    float DotP, MaxSteerAngle;
    bool bDontAccellerate = false;
    bool bTurningIsUrgent = false;

    if (StopCarIfNodesAreInvalid(pVehicle))
        return;

    // speed along the car's heading
    Speed = DotProduct(pVehicle->GetMoveSpeed(), pVehicle->GetMatrix().GetForward()) * 60.0f;

    CarDirX = pVehicle->GetMatrix().GetForward().x;
    CarDirY = pVehicle->GetMatrix().GetForward().y;
    Length = CMaths::Sqrt(CarDirX * CarDirX + CarDirY * CarDirY);
    if (Length != 0.0f)
    {
        CarDirX /= Length;
        CarDirY /= Length;
    }
    else
    {
        CarDirX = 1.0f;
    }

    OldDirX = DIRB_TO_FLT(ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->DirXb) *
              pVehicle->AutoPilot.InvertDirOldLink;
    OldDirY = DIRB_TO_FLT(ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->DirYb) *
              pVehicle->AutoPilot.InvertDirOldLink;

    NewDirX = DIRB_TO_FLT(ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->DirXb) *
              pVehicle->AutoPilot.InvertDirNewLink;
    NewDirY = DIRB_TO_FLT(ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->DirYb) *
              pVehicle->AutoPilot.InvertDirNewLink;

    // racing cars drive through the middle of the links
    OldLinkCoorsX = ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->GetCoorsX();
    OldLinkCoorsY = ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->GetCoorsY();
    NewLinkCoorsX = ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->GetCoorsX();
    NewLinkCoorsY = ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->GetCoorsY();

    dX = pVehicle->GetPosition().x - OldLinkCoorsX;
    dY = pVehicle->GetPosition().y - OldLinkCoorsY;
    DistanceToLink = CMaths::Sqrt(dX * dX + dY * dY);

    dX2 = NewLinkCoorsX - OldLinkCoorsX;
    dY2 = NewLinkCoorsY - OldLinkCoorsY;
    DistanceToNewLink = CMaths::Sqrt(dX2 * dX2 + dY2 * dY2);

    // have we passed the old link (or are close enough to it)?
    DotP = dX2 * dX + dY2 * dY;

    if (DistanceToLink < 8.0f || (DotP > 0.0f && DistanceToLink < 12.0f) ||
        DotP / (DistanceToLink * DistanceToNewLink) > 0.7f ||
        pVehicle->AutoPilot.NewLink == pVehicle->AutoPilot.OldLink)
    {
        // make sure there are enough nodes on the route
        if (pVehicle->AutoPilot.NumPathNodes < 4)
        {
            ThePaths.DoPathSearch(PFGRAPH_CARS, pVehicle->GetPosition(), pVehicle->AutoPilot.NewNode,
                                  pVehicle->AutoPilot.TargetCoors, pVehicle->AutoPilot.aPathNodeList,
                                  &pVehicle->AutoPilot.NumPathNodes, CAutoPilot::CAR_NUM_PATHNODES_LOOKAHEAD, NULL,
                                  999999.9f, NULL, 999999.9f, pVehicle->AutoPilot.bDontGoAgainstTraffic,
                                  EmptyNodeAddress, pVehicle->GetModelIndex() == MODEL_VORTEX, false);

            if (pVehicle->AutoPilot.NumPathNodes > 0)
            {
                pVehicle->AutoPilot.RemoveOnePathNode();

                if (pVehicle->AutoPilot.NumPathNodes > 0 &&
                    pVehicle->AutoPilot.NewNode == pVehicle->AutoPilot.aPathNodeList[0])
                {
                    pVehicle->AutoPilot.RemoveOnePathNode();
                }
            }
            if (pVehicle->AutoPilot.NumPathNodes < 1)
            {
                pVehicle->AutoPilot.Mission = CAutoPilot::MISSION_GOTOCOORDINATES_STRAIGHTLINE;
                SteerAICarWithPhysicsHeadingForTarget(pVehicle, NULL, pVehicle->AutoPilot.TargetCoors.x,
                                                      pVehicle->AutoPilot.TargetCoors.y, pSteerAngle, pGasPedal,
                                                      pBrakePedal, pHandBrake);
                return;
            }
        }

        // move on to the next node of the route
        pVehicle->AutoPilot.VeryOldNode = pVehicle->AutoPilot.OldNode;
        pVehicle->AutoPilot.OldNode = pVehicle->AutoPilot.NewNode;
        pVehicle->AutoPilot.NewNode = pVehicle->AutoPilot.aPathNodeList[0];
        pVehicle->AutoPilot.RemoveOnePathNode();

        pVehicle->AutoPilot.VeryOldLink = pVehicle->AutoPilot.OldLink;
        pVehicle->AutoPilot.OldLink = pVehicle->AutoPilot.NewLink;
        pVehicle->AutoPilot.InvertDirVeryOldLink = pVehicle->AutoPilot.InvertDirOldLink;
        pVehicle->AutoPilot.InvertDirOldLink = pVehicle->AutoPilot.InvertDirNewLink;
        pVehicle->AutoPilot.OldLane = pVehicle->AutoPilot.NewLane;

        Int32 Link;

        // find the link between the old and the new node
        for (Link = 0;
             ThePaths
                 .pAdjacentNodes[pVehicle->AutoPilot.OldNode.GetRegion()]
                                [ThePaths.FindNodePointer(pVehicle->AutoPilot.OldNode)->IndexAdjacentNodes + Link] !=
             pVehicle->AutoPilot.NewNode;
             Link++)
            ;

        pVehicle->AutoPilot.NewLink =
            ThePaths.pAdjacentLinks[pVehicle->AutoPilot.OldNode.GetRegion()]
                                   [ThePaths.FindNodePointer(pVehicle->AutoPilot.OldNode)->IndexAdjacentNodes + Link];

        if (pVehicle->AutoPilot.OldNode < pVehicle->AutoPilot.NewNode)
        {
            pVehicle->AutoPilot.InvertDirNewLink = -1;
        }
        else
        {
            pVehicle->AutoPilot.InvertDirNewLink = 1;
        }

        OldDirX = DIRB_TO_FLT(ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->DirXb) *
                  pVehicle->AutoPilot.InvertDirOldLink;
        OldDirY = DIRB_TO_FLT(ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->DirYb) *
                  pVehicle->AutoPilot.InvertDirOldLink;
        NewDirX = DIRB_TO_FLT(ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->DirXb) *
                  pVehicle->AutoPilot.InvertDirNewLink;
        NewDirY = DIRB_TO_FLT(ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->DirYb) *
                  pVehicle->AutoPilot.InvertDirNewLink;
    }

    // the links ahead of us, to look for bends
    CLinkAddress Links[8];
    Int8 InvertDirLinks[8];
    CNodeAddress Nodes[8];

    Links[0] = pVehicle->AutoPilot.OldLink;
    InvertDirLinks[0] = pVehicle->AutoPilot.InvertDirOldLink;
    Nodes[0] = pVehicle->AutoPilot.OldNode;

    Links[1] = pVehicle->AutoPilot.NewLink;
    InvertDirLinks[1] = pVehicle->AutoPilot.InvertDirNewLink;
    Nodes[1] = pVehicle->AutoPilot.NewNode;

    for (Int32 C = 0; C < 4; C++)
    {
        if (C < pVehicle->AutoPilot.NumPathNodes)
        {
            CNodeAddress NextNode = pVehicle->AutoPilot.aPathNodeList[C];

            if (!NextNode.IsEmpty())
            {
                Nodes[C + 2] = NextNode;
                Links[C + 2] = ThePaths.FindLinkBetweenNodes(Nodes[C + 1], NextNode);
                if (Nodes[C + 1] < Nodes[C + 2])
                {
                    InvertDirLinks[C + 2] = -1;
                }
                else
                {
                    InvertDirLinks[C + 2] = 1;
                }
            }
            else
            {
                Links[C + 2].SetEmpty();
                Nodes[C + 2].SetEmpty();
            }
        }
        else
        {
            Links[C + 2].SetEmpty();
            Nodes[C + 2].SetEmpty();
        }
    }

    for (Int32 C = 6; C < 8; C++)
    {
        Links[C].SetEmpty();
        Nodes[C].SetEmpty();
    }

    SpeedMultiplierBend = 1.0f;
    CLinkAddress TurnLink;

    for (Int32 TurnsAhead = 0; TurnsAhead < 4; TurnsAhead++)
    {
        if (DealWithBend_Racing(pVehicle, Links[TurnsAhead], Links[TurnsAhead + 1], Links[TurnsAhead + 2],
                                Links[TurnsAhead + 3], InvertDirLinks[TurnsAhead], InvertDirLinks[TurnsAhead + 1],
                                InvertDirLinks[TurnsAhead + 2], InvertDirLinks[TurnsAhead + 3], Speed,
                                &TargetOrientation, &SpeedMultiplierBend, &BendAngle, &DistToBend, &InPoint))
        {
            TurnLink = Links[TurnsAhead];
            bTurningIsUrgent = true;
            break;
        }
    }

    CarOrientation = CGeneral::GetATanOfXY(CarDirX, CarDirY);

    if (TurnLink.IsEmpty())
    {
        // no bend ahead: keep pointing the way we go, clipped to the links ahead
        TargetOrientation = CarOrientation;

        for (Int32 C = 5; C >= 2; C--)
        {
            if (!Links[C].IsEmpty())
            {
                ClipTargetOrientationToLink(pVehicle, Links[C], InvertDirLinks[C], &TargetOrientation,
                                            ThePaths.FindLinkPointer(Links[C])->GetCoorsX(),
                                            ThePaths.FindLinkPointer(Links[C])->GetCoorsY());
            }
        }

        ClipTargetOrientationToLink(pVehicle, pVehicle->AutoPilot.NewLink, pVehicle->AutoPilot.InvertDirNewLink,
                                    &TargetOrientation,
                                    ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->GetCoorsX(),
                                    ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->GetCoorsY());
        float PercOldLink = FindPercDependingOnDistToLink(pVehicle, pVehicle->AutoPilot.OldLink);
        ClipTargetOrientationToLink(
            pVehicle, pVehicle->AutoPilot.OldLink, pVehicle->AutoPilot.InvertDirOldLink, &TargetOrientation,
            PercOldLink * ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->GetCoorsX() +
                (1.0f - PercOldLink) * ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->GetCoorsX(),
            PercOldLink * ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->GetCoorsY() +
                (1.0f - PercOldLink) * ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->GetCoorsY());
    }
    else
    {
        if (pVehicle->AutoPilot.OldLink != TurnLink)
        {
            ClipTargetOrientationToLink(pVehicle, pVehicle->AutoPilot.NewLink, pVehicle->AutoPilot.InvertDirNewLink,
                                        &TargetOrientation,
                                        ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->GetCoorsX(),
                                        ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->GetCoorsY());
        }
        float PercOldLink = FindPercDependingOnDistToLink(pVehicle, pVehicle->AutoPilot.OldLink);
        PercOldLink = (PercOldLink + 2.0f) / 3.0f;
        ClipTargetOrientationToLink(
            pVehicle, pVehicle->AutoPilot.OldLink, pVehicle->AutoPilot.InvertDirOldLink, &TargetOrientation,
            PercOldLink * ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->GetCoorsX() +
                (1.0f - PercOldLink) * ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->GetCoorsX(),
            PercOldLink * ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->GetCoorsY() +
                (1.0f - PercOldLink) * ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->GetCoorsY());
    }

    TargetOrientation = FindAngleToWeaveThroughTraffic(pVehicle, NULL, TargetOrientation, CarOrientation, 2.0f);

    AngleDiff = TargetOrientation - CarOrientation;

    while (AngleDiff < -PI)
        AngleDiff += TWOPI;
    while (AngleDiff > PI)
        AngleDiff -= TWOPI;

    MaxSteerAngle = FindMaxSteerAngle(pVehicle);

    if (AngleDiff < -MaxSteerAngle)
    {
        AngleDiff = -MaxSteerAngle;
        bDontAccellerate = true;
    }

    if (AngleDiff > MaxSteerAngle)
    {
        AngleDiff = MaxSteerAngle;
        bDontAccellerate = true;
    }

    SpeedMultiplierTraffic = 1.0f;

    if (CTrafficLights::ShouldCarStopForBridge(pVehicle))
    {
        CCarAI::CarHasReasonToStop(pVehicle);
        SpeedMultiplierTraffic = 0.0f;
    }

    SpeedMultiplier = MIN(SpeedMultiplierTraffic, SpeedMultiplierBend);

    ReqSpeed = SpeedMultiplier * pVehicle->AutoPilot.CruiseSpeed;

    SpeedDiff = ReqSpeed - Speed;

    *pBrakePedal = 0.0f;

    if (ReqSpeed < 0.05f && SpeedDiff < 0.03f)
    {
        *pBrakePedal = 1.0f;
        *pGasPedal = 0.0f;
    }
    else if (SpeedDiff > 0.0f)
    {
        if (bDontAccellerate && Speed > 7.0f)
        {
            *pGasPedal = 0.0f;
        }
        else
        {
            *pGasPedal = MIN(SpeedDiff * (Speed < 2.0f ? 0.25f : 0.125f), 1.0f);

            if (pVehicle->GetVehicleType() == VEHICLE_TYPE_BMX && SpeedDiff > 3.0f)
            {
                CBmx *pBmx = (CBmx *)pVehicle;
                if (pBmx->m_fControlPedaling <= 0.0f)
                    pBmx->m_fControlPedaling = 15.0f;
            }
        }
    }
    else
    {
        *pGasPedal = 0.0f;

        if (pVehicle->GetVehicleType() == VEHICLE_TYPE_BMX)
        {
            *pBrakePedal = MIN(-SpeedDiff / 15.0f, 1.0f);
        }
        else
        {
            *pBrakePedal = MIN(-SpeedDiff / 20.0f, 0.5f);
        }
    }

    *pSteerAngle = AngleDiff;
    *pHandBrake = false;
}

bool CCarCtrl::DealWithBend_Racing(CVehicle *pVehicle, CLinkAddress Link1, CLinkAddress Link2, CLinkAddress Link3,
                                   CLinkAddress Link4, Int8 InvertDirLink1, Int8 InvertDirLink2, Int8 InvertDirLink3,
                                   Int8 InvertDirLink4, float Speed, float *pTargetOrientation,
                                   float *pSpeedMultiplierBend, float *pBendAngle, float *pDistToBend,
                                   CVector *pInPoint)
{
    float SteerInForBend, MinimumTurn, MinimumTurn_WideRoad, SlowdownForBend;

    if (Link1.IsEmpty() || Link2.IsEmpty())
        return false;

    if (pVehicle->GetVehicleType() == VEHICLE_TYPE_BMX)
    {
        MinimumTurn = 0.34906584f;  // 20 degrees
        MinimumTurn_WideRoad = 0.69813168f;  // 40 degrees
        SlowdownForBend = 50.0f;
    }
    else
    {
        MinimumTurn = 0.52359879f;  // 30 degrees
        MinimumTurn_WideRoad = 1.0471976f;  // 60 degrees
        SlowdownForBend = 40.0f;
    }

    *pSpeedMultiplierBend = 1.0f;

    if (!ThePaths.IsRegionLoaded(Link1))
        return false;
    if (!ThePaths.IsRegionLoaded(Link2))
        return false;

    CCarPathLink *pLink1 = ThePaths.FindLinkPointer(Link1);
    CCarPathLink *pLink2 = ThePaths.FindLinkPointer(Link2);

    // how far away is the bend?
    float Link1X = pLink1->GetCoorsX();
    float Link1Y = pLink1->GetCoorsY();
    *pDistToBend = CMaths::Sqrt((Link1X - pVehicle->GetPosition().x) * (Link1X - pVehicle->GetPosition().x) +
                                (Link1Y - pVehicle->GetPosition().y) * (Link1Y - pVehicle->GetPosition().y));

    if (*pDistToBend > 60.0f)
        return false;

    // skip very short links
    if (!Link3.IsEmpty())
    {
        CCarPathLink *pLink3 = ThePaths.FindLinkPointer(Link3);
        if ((pLink2->GetCoorsX() - pLink3->GetCoorsX()) * (pLink2->GetCoorsX() - pLink3->GetCoorsX()) +
                (pLink2->GetCoorsY() - pLink3->GetCoorsY()) * (pLink2->GetCoorsY() - pLink3->GetCoorsY()) <
            10.0f * 10.0f)
        {
            pLink2 = pLink3;
            InvertDirLink2 = InvertDirLink3;
        }

        if (!Link4.IsEmpty())
        {
            CCarPathLink *pLink4 = ThePaths.FindLinkPointer(Link4);
            if ((pLink2->GetCoorsX() - pLink4->GetCoorsX()) * (pLink2->GetCoorsX() - pLink4->GetCoorsX()) +
                    (pLink2->GetCoorsY() - pLink4->GetCoorsY()) * (pLink2->GetCoorsY() - pLink4->GetCoorsY()) <
                10.0f * 10.0f)
            {
                pLink2 = pLink4;
                InvertDirLink2 = InvertDirLink4;
            }
        }
    }

    float Link2X = pLink2->GetCoorsX();
    float Link2Y = pLink2->GetCoorsY();

    float Dir1X = DIRB_TO_FLT(pLink1->DirXb) * InvertDirLink1;
    float Dir1Y = DIRB_TO_FLT(pLink1->DirYb) * InvertDirLink1;
    float Dir2X = DIRB_TO_FLT(pLink2->DirXb) * InvertDirLink2;
    float Dir2Y = DIRB_TO_FLT(pLink2->DirYb) * InvertDirLink2;

    // how sharp is the bend?
    float Orientation1 =
        CGeneral::GetATanOfXY(pVehicle->GetMatrix().GetForward().x, pVehicle->GetMatrix().GetForward().y);
    float Orientation2 = CGeneral::GetATanOfXY(Dir2X, Dir2Y);

    float OrientationDiff = Orientation1 - Orientation2;

    while (OrientationDiff > PI)
        OrientationDiff -= TWOPI;
    while (OrientationDiff < -PI)
        OrientationDiff += TWOPI;

    if (ABS(OrientationDiff) < MinimumTurn)
        return false;

    if (pLink2->LanesTo + pLink2->LanesFro >= 4 && pLink1->LanesTo + pLink1->LanesFro >= 4 &&
        ABS(OrientationDiff) < MinimumTurn_WideRoad)
        return false;

    *pBendAngle = OrientationDiff;

    // the outermost lanes of the first link: the one nearest the second link is where we cut the corner from
    float CandidateA_X = Link1X + Dir1Y * (pLink1->LanesTo - 1.0f + pLink1->OneWayLaneOffset()) * LANE_WIDTH;
    float CandidateA_Y = Link1Y - Dir1X * (pLink1->LanesTo - 1.0f + pLink1->OneWayLaneOffset()) * LANE_WIDTH;
    float CandidateB_X = Link1X - Dir1Y * (pLink1->LanesFro - 1.0f + pLink1->OneWayLaneOffset()) * LANE_WIDTH;
    float CandidateB_Y = Link1Y + Dir1X * (pLink1->LanesFro - 1.0f + pLink1->OneWayLaneOffset()) * LANE_WIDTH;
    float ClosestPoint1X, ClosestPoint1Y;
    float ClosestPoint2X, ClosestPoint2Y;
    float OutSidePointX, OutSidePointY;

    if ((CandidateA_X - Link2X) * (CandidateA_X - Link2X) + (CandidateA_Y - Link2Y) * (CandidateA_Y - Link2Y) <
        (CandidateB_X - Link2X) * (CandidateB_X - Link2X) + (CandidateB_Y - Link2Y) * (CandidateB_Y - Link2Y))
    {
        ClosestPoint1X = CandidateA_X;
        ClosestPoint1Y = CandidateA_Y;
        OutSidePointX = CandidateB_X;
        OutSidePointY = CandidateB_Y;
    }
    else
    {
        ClosestPoint1X = CandidateB_X;
        ClosestPoint1Y = CandidateB_Y;
        OutSidePointX = CandidateA_X;
        OutSidePointY = CandidateA_Y;
    }

    // don't swing out too far
    CVector2D Diff(OutSidePointX - ClosestPoint1X, OutSidePointY - ClosestPoint1Y);
    float DiffLength = Diff.Magnitude();
    if (DiffLength > 11.0f)
    {
        OutSidePointX = ClosestPoint1X + Diff.x * (11.0f / DiffLength);
        OutSidePointY = ClosestPoint1Y + Diff.y * (11.0f / DiffLength);
    }

    // the lane of the second link nearest the first link
    CandidateA_X = Link2X + Dir2Y * (pLink2->LanesTo - 1.0f + pLink2->OneWayLaneOffset()) * LANE_WIDTH;
    CandidateA_Y = Link2Y - Dir2X * (pLink2->LanesTo - 1.0f + pLink2->OneWayLaneOffset()) * LANE_WIDTH;
    CandidateB_X = Link2X - Dir2Y * (pLink2->LanesFro - 1.0f + pLink2->OneWayLaneOffset()) * LANE_WIDTH;
    CandidateB_Y = Link2Y + Dir2X * (pLink2->LanesFro - 1.0f + pLink2->OneWayLaneOffset()) * LANE_WIDTH;

    if ((CandidateA_X - Link1X) * (CandidateA_X - Link1X) + (CandidateA_Y - Link1Y) * (CandidateA_Y - Link1Y) <
        (CandidateB_X - Link1X) * (CandidateB_X - Link1X) + (CandidateB_Y - Link1Y) * (CandidateB_Y - Link1Y))
    {
        ClosestPoint2X = CandidateA_X;
        ClosestPoint2Y = CandidateA_Y;
    }
    else
    {
        ClosestPoint2X = CandidateB_X;
        ClosestPoint2Y = CandidateB_Y;
    }

    // where the two lanes cross is the point to aim for (the corner itself when the links are about parallel)
    // original bug: the y test lacks its `< 0.1f`, so it holds whenever the y directions differ at all
    if (ABS(Dir1X - Dir2X) < 0.1f && ABS(Dir1Y - Dir2Y))
    {
        pInPoint->x = ClosestPoint1X;
        pInPoint->y = ClosestPoint1Y;
    }
    else
    {
        FindIntersection2Lines(ClosestPoint1X, ClosestPoint1Y, Dir1X, Dir1Y, ClosestPoint2X, ClosestPoint2Y, Dir2X,
                               Dir2Y, &pInPoint->x, &pInPoint->y);
    }

    SteerInForBend = 2.0f * OrientationDiff / PI;

    if (*pDistToBend < SlowdownForBend)
    {
        *pSpeedMultiplierBend =
            1.0f - MIN(1.0f, ABS(SteerInForBend)) * 0.6f * (SlowdownForBend - *pDistToBend) / SlowdownForBend;
    }

    // the distance before the bend at which to steer for the inside point: the DWARF's SteerIn (line 8823), the
    // compare on 8824
    float SteerIn = MIN(1.0f, ABS(SteerInForBend)) * 20.0f * MAX(0.2f, MIN(1.0f, Speed / 30.0f));
    if (*pDistToBend < SteerIn)
    {
        *pTargetOrientation =
            CGeneral::GetATanOfXY(pInPoint->x - pVehicle->GetPosition().x, pInPoint->y - pVehicle->GetPosition().y);
    }
    else
    {
        *pTargetOrientation =
            CGeneral::GetATanOfXY(OutSidePointX - pVehicle->GetPosition().x, OutSidePointY - pVehicle->GetPosition().y);
    }
    return true;
}

// How much of the link's own position to aim at: 0.5 within 5 m of it, rising to 1 at 15 m
float CCarCtrl::FindPercDependingOnDistToLink(CVehicle *pVehicle, CLinkAddress Link)
{
    CCarPathLink *pLink = ThePaths.FindLinkPointer(Link);
    float Distance = CMaths::Sqrt(
        (pLink->GetCoorsX() - pVehicle->GetPosition().x) * (pLink->GetCoorsX() - pVehicle->GetPosition().x) +
        (pLink->GetCoorsY() - pVehicle->GetPosition().y) * (pLink->GetCoorsY() - pVehicle->GetPosition().y));

    if (Distance < 5.0f)
        return 0.5f;
    else if (Distance < 15.0f)
        return (Distance - 5.0f) * 0.5f / 10.0f + 0.5f;
    else
        return 1.0f;
}

// Where the line through Center1 along Dir1 crosses the one through Center2 along Dir2 (Center1 when they're parallel)
void CCarCtrl::FindIntersection2Lines(float Center1X, float Center1Y, float Dir1X, float Dir1Y, float Center2X,
                                      float Center2Y, float Dir2X, float Dir2Y, float *pResultX, float *pResultY)
{
    float Change, Dist, AlongLine;

    Dist = (Center2X - Center1X) * Dir2Y - (Center2Y - Center1Y) * Dir2X;
    Change = Dir1X * Dir2Y - Dir1Y * Dir2X;

    if (Change != 0.0f)
        AlongLine = Dist / Change;
    else
        AlongLine = 0.0f;

    *pResultX = Center1X + AlongLine * Dir1X;
    *pResultY = Center1Y + AlongLine * Dir1Y;
}

void CCarCtrl::ClipTargetOrientationToLink(CVehicle *pVehicle, CLinkAddress Link, Int8 InvertDirLink,
                                           float *pTargetOrientation, float LinkCoorsX, float LinkCoorsY)
{
    float RoadWidthLeft, RoadWidthRight;

    if (!ThePaths.IsRegionLoaded(Link))
        return;

    CCarPathLink *pLink = ThePaths.FindLinkPointer(Link);

    float Dir1X = DIRB_TO_FLT(pLink->DirXb) * InvertDirLink;
    float Dir1Y = DIRB_TO_FLT(pLink->DirYb) * InvertDirLink;

    float LinkOrientation =
        CGeneral::GetATanOfXY(LinkCoorsX - pVehicle->GetPosition().x, LinkCoorsY - pVehicle->GetPosition().y);

    if (pLink->LanesTo == 0)
    {
        RoadWidthLeft = pLink->LanesFro * 0.5f;
        RoadWidthRight = RoadWidthLeft;
    }
    else if (pLink->LanesFro == 0)
    {
        RoadWidthLeft = pLink->LanesTo * 0.5f;
        RoadWidthRight = RoadWidthLeft;
    }
    else
    {
        // original bug: InvertDirLink is 1 or -1, never 0, so the first branch is always taken whichever way the car
        // drives along the link
        if (InvertDirLink)
        {
            RoadWidthLeft = pLink->LanesFro;
            RoadWidthRight = pLink->LanesTo;
        }
        else
        {
            RoadWidthLeft = pLink->LanesTo;
            RoadWidthRight = pLink->LanesFro;
        }
        RoadWidthLeft += pLink->Width / (16.0f * LANE_WIDTH);  // the link's Width (in 16ths of a metre) in lanes
    }

    RoadWidthLeft -= 0.3f;
    RoadWidthRight -= 0.3f;

    float Point1_X = LinkCoorsX + Dir1Y * RoadWidthLeft * LANE_WIDTH;
    float Point1_Y = LinkCoorsY - Dir1X * RoadWidthLeft * LANE_WIDTH;
    float Point2_X = LinkCoorsX - Dir1Y * RoadWidthRight * LANE_WIDTH;
    float Point2_Y = LinkCoorsY + Dir1X * RoadWidthRight * LANE_WIDTH;

    float Point1Orientation =
        CGeneral::GetATanOfXY(Point1_X - pVehicle->GetPosition().x, Point1_Y - pVehicle->GetPosition().y);
    float Point2Orientation =
        CGeneral::GetATanOfXY(Point2_X - pVehicle->GetPosition().x, Point2_Y - pVehicle->GetPosition().y);

    float OldTargetOrientation = *pTargetOrientation;
    Point1Orientation -= OldTargetOrientation;
    Point2Orientation -= OldTargetOrientation;

    while (Point1Orientation > PI)
        Point1Orientation -= TWOPI;
    while (Point1Orientation < -PI)
        Point1Orientation += TWOPI;
    while (Point2Orientation > PI)
        Point2Orientation -= TWOPI;
    while (Point2Orientation < -PI)
        Point2Orientation += TWOPI;

    if (Point1Orientation < 0.0f && Point2Orientation < 0.0f)
    {
        *pTargetOrientation = MAX(Point1Orientation, Point2Orientation) + OldTargetOrientation;
    }
    else if (Point1Orientation > 0.0f && Point2Orientation > 0.0f)
    {
        *pTargetOrientation = MIN(Point1Orientation, Point2Orientation) + OldTargetOrientation;
    }

    while (*pTargetOrientation < 0.0f)
        *pTargetOrientation += TWOPI;
    while (*pTargetOrientation > TWOPI)
        *pTargetOrientation -= TWOPI;
}

void CCarCtrl::SteerAICarWithPhysicsFollowPreRecordedPath(CVehicle *pVehicle, float *pSteerAngle, float *pGasPedal,
                                                          float *pBrakePedal, bool *pHandBrake)
{
    Int32 Recording = pVehicle->AutoPilot.RecordingNumber;
    if (Recording < 0)
    {
        *pSteerAngle = *pGasPedal = *pBrakePedal = 0.0f;
        *pHandBrake = false;
        pVehicle->AutoPilot.Mission = CAutoPilot::MISSION_STOP_FOREVER;
        return;
    }

    if (CVehicleRecording::pPlaybackBuffer[Recording] == NULL)
    {
        *pSteerAngle = *pGasPedal = *pBrakePedal = 0.0f;
        *pHandBrake = false;
        pVehicle->AutoPilot.Mission = CAutoPilot::MISSION_STOP_FOREVER;
        return;
    }

    if (CVehicleRecording::bPlaybackPaused[Recording])
    {
        *pSteerAngle = *pGasPedal = 0.0f;
        *pBrakePedal = 0.5f;
        *pHandBrake = false;
        return;
    }

    CVehicleStateEachFrame *pVehState =
        (CVehicleStateEachFrame *)&CVehicleRecording::pPlaybackBuffer[Recording]
                                                                     [CVehicleRecording::PlaybackIndex[Recording]];
    float Dist =
        (pVehicle->GetPosition() - CVector(pVehState->CoorsX, pVehState->CoorsY, pVehState->CoorsZ)).Magnitude();
    float NextDist =
        (pVehicle->GetPosition() - CVector((pVehState + 1)->CoorsX, (pVehState + 1)->CoorsY, (pVehState + 1)->CoorsZ))
            .Magnitude();
    // move on through the recording past the frames within 10 m and those the next frame is closer than; the end of
    // the recording stops the car
    while (Dist < 10.0f || NextDist < Dist)
    {
        CVehicleRecording::PlaybackIndex[Recording] += sizeof(CVehicleStateEachFrame);
        if (CVehicleRecording::PlaybackIndex[Recording] >=
            CVehicleRecording::PlaybackBufferSize[Recording] - sizeof(CVehicleStateEachFrame))
        {
            CVehicleRecording::StopPlaybackWithIndex(Recording);
            pVehicle->AutoPilot.RecordingNumber = -1;
            *pSteerAngle = *pGasPedal = *pBrakePedal = 0.0f;
            *pHandBrake = false;
            pVehicle->AutoPilot.Mission = CAutoPilot::MISSION_STOP_FOREVER;
            return;
        }
        // original bug: this pVehState (the DWARF's, in the loop's block) hides the one above, which keeps the frame the
        // car started at: the steering and speed below follow that frame, not the one the loop moved on to
        CVehicleStateEachFrame *pVehState =
            (CVehicleStateEachFrame *)&CVehicleRecording::pPlaybackBuffer[Recording]
                                                                         [CVehicleRecording::PlaybackIndex[Recording]];
        Dist = (pVehicle->GetPosition() - CVector(pVehState->CoorsX, pVehState->CoorsY, pVehState->CoorsZ)).Magnitude();
        NextDist = (pVehicle->GetPosition() -
                    CVector((pVehState + 1)->CoorsX, (pVehState + 1)->CoorsY, (pVehState + 1)->CoorsZ))
                       .Magnitude();
    }

    float CarOrientation =
        CGeneral::GetATanOfXY(pVehicle->GetMatrix().GetForward().x, pVehicle->GetMatrix().GetForward().y);
    float TargetOrientation = CGeneral::GetATanOfXY(pVehState->CoorsX - pVehicle->GetPosition().x,
                                                    pVehState->CoorsY - pVehicle->GetPosition().y);

    TargetOrientation = FindAngleToWeaveThroughTraffic(pVehicle, NULL, TargetOrientation, CarOrientation, 2.0f);
    float AngleDiff = TargetOrientation - CarOrientation;

    while (AngleDiff < -PI)
        AngleDiff += TWOPI;
    while (AngleDiff > PI)
        AngleDiff -= TWOPI;

    float MaxSteerAngle = FindMaxSteerAngle(pVehicle);
    AngleDiff = MAX(AngleDiff, -MaxSteerAngle);
    AngleDiff = MIN(AngleDiff, MaxSteerAngle);

    float RecordingSpeed =
        CVehicleRecording::PlaybackSpeed[Recording] * 60.0f *
        CMaths::Sqrt(pVehState->GetSpeedX() * pVehState->GetSpeedX() + pVehState->GetSpeedY() * pVehState->GetSpeedY());

    if (CVehicleRecording::PlaybackIndex[Recording] <= 25 * sizeof(CVehicleStateEachFrame))
    {
        RecordingSpeed = MAX(RecordingSpeed, 5.0f);
    }

    float Speed = CMaths::Sqrt(pVehicle->GetMoveSpeed().x * pVehicle->GetMoveSpeed().x +
                               pVehicle->GetMoveSpeed().y * pVehicle->GetMoveSpeed().y) *
                  60.0f;

    float SpeedDiff = RecordingSpeed - Speed;

    *pBrakePedal = 0.0f;

    if (SpeedDiff > 0.0f)
    {
        if (Speed < 2.0f)
        {
            *pGasPedal = MIN(SpeedDiff * 0.25f, 1.0f);
        }
        else
        {
            *pGasPedal = MIN(SpeedDiff * 0.125f, 1.0f);
        }
    }
    else
    {
        *pGasPedal = 0.0f;
        *pBrakePedal = MIN(SpeedDiff / -20.0f, 0.5f);
    }

    *pSteerAngle = AngleDiff;
    *pHandBrake = false;
}

void CCarCtrl::SteerAICarWithPhysicsHeadingForTarget(CVehicle *pVehicle, CPhysical *pException, float TargetX,
                                                     float TargetY, float *pSteerAngle, float *pGasPedal,
                                                     float *pBrakePedal, bool *pHandBrake)
{
    float TargetOrientation, CarOrientation, AngleDiff, Speed, SpeedDiff;
    float CarDirX, CarDirY, Length, CarToTarget, SpeedMultiplier, ReqSpeed;
    float MaxSteerAngle;
    CVector SpeedVector;

    *pHandBrake = false;

    CarDirX = pVehicle->GetMatrix().GetForward().x;
    CarDirY = pVehicle->GetMatrix().GetForward().y;
    Length = CMaths::Sqrt(CarDirX * CarDirX + CarDirY * CarDirY);
    if (Length != 0.0f)
    {
        CarDirX /= Length;
        CarDirY /= Length;
    }
    else
    {
        CarDirX = 1.0f;
    }

    TargetOrientation = CGeneral::GetATanOfXY(TargetX - pVehicle->GetPosition().x, TargetY - pVehicle->GetPosition().y);
    CarOrientation = CGeneral::GetATanOfXY(CarDirX, CarDirY);

    if (pVehicle->AutoPilot.DrivingMode == CAutoPilot::DRIVINGMODE_AVOIDCARS ||
        pVehicle->AutoPilot.DrivingMode == CAutoPilot::DRIVINGMODE_AVOIDCARS_OBEYLIGHTS ||
        pVehicle->AutoPilot.DrivingMode == CAutoPilot::DRIVINGMODE_AVOIDCARS_STOPFORPEDS_OBEYLIGHTS)
    {
        TargetOrientation =
            FindAngleToWeaveThroughTraffic(pVehicle, pException, TargetOrientation, CarOrientation, 1.0f);
    }

    AngleDiff = TargetOrientation - CarOrientation;

    while (AngleDiff < -PI)
        AngleDiff += TWOPI;
    while (AngleDiff > PI)
        AngleDiff -= TWOPI;

    if (pVehicle->GetMoveSpeed().Magnitude() > 0.3f && ABS(AngleDiff) > 0.7f)
    {
        *pHandBrake = true;
    }

    MaxSteerAngle = FindMaxSteerAngle(pVehicle);
    AngleDiff = MAX(AngleDiff, -MaxSteerAngle);
    AngleDiff = MIN(AngleDiff, MaxSteerAngle);

    CarToTarget = CGeneral::GetATanOfXY(TargetX - pVehicle->GetPosition().x, TargetY - pVehicle->GetPosition().y);

    SpeedMultiplier = FindSpeedMultiplier(CarToTarget - CarOrientation, BEND_MAX_ANGLE, BEND_MIN_ANGLE, BEND_MIN_SPEED);

    ReqSpeed = SpeedMultiplier * pVehicle->AutoPilot.CruiseSpeed;

    SpeedVector = pVehicle->GetMoveSpeed();

    Speed = SpeedVector.Magnitude() * 60.0f;

    SpeedDiff = ReqSpeed - Speed;

    *pBrakePedal = 0.0f;
    if (SpeedDiff > 0.0f)
    {
        if (Speed < 25.0f)
        {
            *pGasPedal = MIN(SpeedDiff / 10.0f, 1.0f);
        }
        else
        {
            *pGasPedal = 1.0f;
        }

        if (SpeedDiff > 3.0f && pVehicle->GetVehicleType() == VEHICLE_TYPE_BMX)
        {
            CBmx *pBmx = (CBmx *)pVehicle;
            if (pBmx->m_fControlPedaling <= 0.0f)
            {
                pBmx->m_fControlPedaling = 10.0f;
            }
        }
    }
    else
    {
        *pGasPedal = 0.0f;
        *pBrakePedal = MIN(SpeedDiff / -20.0f, 0.5f);
    }

    *pSteerAngle = AngleDiff;
}

void CCarCtrl::SteerAICarWithPhysicsTryingToBlockTarget(CVehicle *pVehicle, CEntity *pTargetEntity, float TargetX,
                                                        float TargetY, float TargetVelX, float TargetVelY,
                                                        float *pSteerAngle, float *pGasPedal, float *pBrakePedal,
                                                        bool *pHandBrake)
{
    float TargetVelLength = CMaths::Sqrt(TargetVelX * TargetVelX + TargetVelY * TargetVelY);

    if (TargetVelLength > 0.13f)
    {
        TargetVelX *= 0.13f / TargetVelLength;
        TargetVelY *= 0.13f / TargetVelLength;
    }

    float RealTargetX = TargetX + TargetVelX * 60.0f;
    float RealTargetY = TargetY + TargetVelY * 60.0f;

    pVehicle->AutoPilot.DrivingMode = CAutoPilot::DRIVINGMODE_AVOIDCARS;
    SteerAICarWithPhysicsHeadingForTarget(pVehicle, NULL, RealTargetX, RealTargetY, pSteerAngle, pGasPedal, pBrakePedal,
                                          pHandBrake);

    float SqrDistToTarget = (RealTargetX - pVehicle->GetPosition().x) * (RealTargetX - pVehicle->GetPosition().x) +
                            (RealTargetY - pVehicle->GetPosition().y) * (RealTargetY - pVehicle->GetPosition().y);

    if (SqrDistToTarget < 5.0f * 5.0f)
    {
        if (pVehicle->AutoPilot.Mission == CAutoPilot::MISSION_BLOCKCAR_CLOSE)
            pVehicle->AutoPilot.Mission = CAutoPilot::MISSION_BLOCKCAR_HANDBRAKESTOP;
        else
            pVehicle->AutoPilot.Mission = CAutoPilot::MISSION_BLOCKPLAYER_HANDBRAKESTOP;
    }
}

void CCarCtrl::SteerAICarWithPhysicsTryingToBlockTarget_Stop(CVehicle *pVehicle, float TargetX, float TargetY,
                                                             float TargetVelX, float TargetVelY, float *pSteerAngle,
                                                             float *pGasPedal, float *pBrakePedal, bool *pHandBrake)
{
    float DistSqr, SqrSpeedUs, SqrSpeedPlayer;

    *pSteerAngle = 0.0f;
    *pGasPedal = 0.0f;
    *pBrakePedal = 1.0f;
    *pHandBrake = true;

    DistSqr = (pVehicle->GetPosition().x - TargetX) * (pVehicle->GetPosition().x - TargetX) +
              (pVehicle->GetPosition().y - TargetY) * (pVehicle->GetPosition().y - TargetY);
    if (DistSqr > 10.0f * 10.0f)
    {
        if (pVehicle->AutoPilot.Mission == CAutoPilot::MISSION_BLOCKCAR_HANDBRAKESTOP)
            pVehicle->AutoPilot.Mission = CAutoPilot::MISSION_BLOCKCAR_CLOSE;
        else
            pVehicle->AutoPilot.Mission = CAutoPilot::MISSION_BLOCKPLAYER_CLOSE;
    }
    else if (pVehicle->AutoPilot.Mission == CAutoPilot::MISSION_BLOCKCAR_HANDBRAKESTOP)
    {
        CTask *pActiveTask = NULL;

        if (pVehicle->pDriver)
        {
            pActiveTask = pVehicle->pDriver->GetPedIntelligence()->GetTaskManager()->GetActiveTask();
        }

        if (!(pActiveTask && pActiveTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_KILL_CRIMINAL))
        {
            SqrSpeedUs = pVehicle->GetMoveSpeed().x * pVehicle->GetMoveSpeed().x +
                         pVehicle->GetMoveSpeed().y * pVehicle->GetMoveSpeed().y;
            if (SqrSpeedUs < 0.01f * 0.01f)
            {
                SqrSpeedPlayer = TargetVelX * TargetVelX + TargetVelY * TargetVelY;
                if (SqrSpeedPlayer < 0.02f * 0.02f)
                {
                    if (pVehicle->GetIsLawEnforcer())
                    {
                        CCarAI::TellOccupantsToLeaveCar(pVehicle);
                        pVehicle->AutoPilot.CruiseSpeed = 0;
                        pVehicle->AutoPilot.Mission = CAutoPilot::MISSION_NONE;
                    }
                }
            }
        }
    }
    else
    {
        if (FindPlayerVehicle(-1, false) && FindPlayerVehicle(-1, false)->GetMoveSpeed().Magnitude() < 0.05f)
        {
            pVehicle->GetOutOfCarTimer += CTimer::GetTimeStep() * (1000.0f / 60.0f);
        }
        else
        {
            pVehicle->GetOutOfCarTimer = 0;
        }

        // The law test before DistSqr is the original's order: the DistSqr compare takes the column of the `&&` after
        // the law test (SimplifyCFG merges the two tests; the split branch keeps the `&&`'s location), and line 9351's
        // column 33 is that `&&` with the line indented three tabs (pVehicle at 4). With DistSqr first, the law test
        // merges with the one above.
        if ((FindPlayerVehicle(-1, false) == NULL || FindPlayerVehicle(-1, false)->IsUpsideDown() ||
             (FindPlayerVehicle(-1, false)->GetMoveSpeed().Magnitude() < 0.05f && pVehicle->GetOutOfCarTimer > 2500)) &&
            pVehicle->GetIsLawEnforcer() && DistSqr < 10.0f * 10.0f)
        {
            CCarAI::TellOccupantsToLeaveCar(pVehicle);
            pVehicle->AutoPilot.CruiseSpeed = 0;
            pVehicle->AutoPilot.Mission = CAutoPilot::MISSION_NONE;
        }
    }
}

// Stay in the player's way without steering: drive forward or back to where, along our heading, the player will cross
// our side line
void CCarCtrl::SteerAICarBlockingPlayerForwardAndBack(CVehicle *pCar, float *pSteerAngle, float *pGas, float *pBrake,
                                                      bool *pHandBrake)
{
    float Speed, Dist, Time, SpeedFront, OurSpeedFront, FrontVal, HitPoint;
    CVector Side, Front, PlayerSpeed;

    *pSteerAngle = 0.0f;
    *pHandBrake = false;

    PlayerSpeed = FindPlayerSpeed(-1);

    PlayerSpeed += FindPlayerEntity(-1)->GetMatrix().GetForward() * 0.1f;
    PlayerSpeed.z = 0.0f;

    Side = pCar->GetMatrix().GetRight();
    Side.z = 0.0f;
    Side.Normalise();
    Front = pCar->GetMatrix().GetForward();
    Front.z = 0.0f;
    Front.Normalise();

    Dist = DotProduct(FindPlayerCoors(-1) - pCar->GetPosition(), Side);
    Speed = DotProduct(PlayerSpeed, Side);
    if (Speed == 0.0f)
        Speed = 0.01f;
    Time = -Dist / Speed;
    if (Time < 0.0f)
    {
        *pGas = 0.0f;
        *pBrake = 0.0f;
    }
    else
    {
        HitPoint = DotProduct(FindPlayerCoors(-1) - pCar->GetPosition(), Front);
        SpeedFront = DotProduct(PlayerSpeed, Front);
        OurSpeedFront = DotProduct(pCar->GetMoveSpeed(), Front);
        HitPoint = HitPoint + Time * SpeedFront;
        FrontVal = HitPoint - Time * OurSpeedFront;

        if (FrontVal > 0.0f)
        {
            *pGas = MIN(FrontVal * 0.1f, 1.0f);
            *pBrake = 0.0f;
        }
        else if (OurSpeedFront > 0.0f)
        {
            *pGas = 0.0f;
            *pBrake = MIN(FrontVal * -0.1f, 1.0f);
            if (*pBrake > 0.95f)
                *pHandBrake = true;
        }
        else
        {
            *pGas = MAX(FrontVal * 0.1f, -1.0f);
            *pBrake = 0.0f;
        }
    }
}

void CCarCtrl::SteerAICarTowardsPointInEscort(CVehicle *pCar, CVehicle *pTargetCar, float OffsetX, float OffsetY,
                                              float *pSteerAngle, float *pGasPedal, float *pBrakePedal,
                                              bool *pHandBrake)
{
    float CarOrientation, TargetOrientation, AngleDiff, Speed, SpeedDiff;
    float CarDirX, CarDirY, Length, ReqSpeed, CarToTarget;
    float DistToTarget, PastTarget, TargetSpeed, MaxSteerAngle;
    CVector SpeedVector;
    CVector Side, PlayerSpeed, Front, TargetPoint, TargetPoint_Ahead;

    TargetPoint = pTargetCar->GetMatrix() * CVector(OffsetX, OffsetY, 0.0f);
    TargetPoint += pTargetCar->GetMoveSpeed() * 1.0f;

    *pHandBrake = false;

    CarDirX = pCar->GetMatrix().GetForward().x;
    CarDirY = pCar->GetMatrix().GetForward().y;
    Length = CMaths::Sqrt(CarDirX * CarDirX + CarDirY * CarDirY);
    if (Length != 0.0f)
    {
        CarDirX /= Length;
        CarDirY /= Length;
    }
    else
    {
        CarDirX = 1.0f;
    }

    TargetPoint_Ahead = TargetPoint + pTargetCar->GetMatrix().GetForward() * 3.0f;

    TargetOrientation =
        CGeneral::GetATanOfXY(TargetPoint_Ahead.x - pCar->GetPosition().x, TargetPoint_Ahead.y - pCar->GetPosition().y);
    CarOrientation = CGeneral::GetATanOfXY(CarDirX, CarDirY);

    TargetOrientation = FindAngleToWeaveThroughTraffic(pCar, NULL, TargetOrientation, CarOrientation, 1.0f);

    AngleDiff = TargetOrientation - CarOrientation;

    while (AngleDiff < -PI)
        AngleDiff += TWOPI;
    while (AngleDiff > PI)
        AngleDiff -= TWOPI;

    MaxSteerAngle = FindMaxSteerAngle(pCar);
    AngleDiff = MAX(AngleDiff, -MaxSteerAngle);
    AngleDiff = MIN(AngleDiff, MaxSteerAngle);

    CarToTarget = CGeneral::GetATanOfXY(TargetPoint.x - pCar->GetPosition().x, TargetPoint.y - pCar->GetPosition().y);

    PastTarget = CarDirX * (TargetPoint.x - pCar->GetPosition().x) + CarDirY * (TargetPoint.y - pCar->GetPosition().y);
    DistToTarget = CMaths::Sqrt((TargetPoint.x - pCar->GetPosition().x) * (TargetPoint.x - pCar->GetPosition().x) +
                                (TargetPoint.y - pCar->GetPosition().y) * (TargetPoint.y - pCar->GetPosition().y));

    if (PastTarget > 0.5f)
    {
        TargetSpeed = pTargetCar->GetMoveSpeed().Magnitude() * 60.0f;
        if (DistToTarget < 15.0f)
        {
            ReqSpeed = MAX(TargetSpeed + MIN(PastTarget - 0.5f - 0.1f, 4.0f), DistToTarget * 3.5f);
        }
        else
        {
            ReqSpeed = 300.0f;
        }
        ReqSpeed = MIN(ReqSpeed, TargetSpeed + 10.0f);
    }
    else
    {
        if (DistToTarget < 15.0f)
        {
            *pSteerAngle = 0.0f;
            *pGasPedal = 0.0f;
            *pBrakePedal = (PastTarget < -3.0f) ? 1.0f : 0.1f;
            return;
        }
        else
        {
            ReqSpeed = 8.0f;
        }
    }

    SpeedVector = pCar->GetMoveSpeed();
    Speed = SpeedVector.Magnitude() * 60.0f;
    SpeedDiff = ReqSpeed - Speed;

    *pBrakePedal = 0.0f;
    if (SpeedDiff > 0.0f)
    {
        if (Speed < 25.0f)
        {
            *pGasPedal = MIN(SpeedDiff / 10.0f, 1.0f);
        }
        else
        {
            *pGasPedal = 1.0f;
        }
    }
    else
    {
        *pGasPedal = 0.0f;
        *pBrakePedal = MIN(SpeedDiff / -20.0f, 0.5f);
    }

    *pSteerAngle = AngleDiff;
}

// Parallel parking in two stages: MISSION_PARK_PARALLEL drives to a point 1 unit past NewNode (along the link from
// OldNode) until the car is within 4 units of it, then MISSION_PARK_PARALLEL_2 drives to NewNode itself; within 2
// units of it the car stops for good, and everybody in it gets out.
void CCarCtrl::SteerAICarParkParallel(CVehicle *pCar, float *pSteerAngle, float *pGasPedal, float *pBrakePedal,
                                      bool *pHandBrake)
{
    float Distance;
    CVector TargetCoors;

    if (!ThePaths.IsRegionLoaded(pCar->AutoPilot.NewNode) || !ThePaths.IsRegionLoaded(pCar->AutoPilot.OldNode))
    {
        pCar->AutoPilot.Mission = CAutoPilot::MISSION_STOP_FOREVER;
        *pSteerAngle = *pGasPedal = *pBrakePedal = 0.0f;
        return;
    }

    CPathNode *pPathNodeNew = ThePaths.FindNodePointer(pCar->AutoPilot.NewNode);
    CPathNode *pPathNodeOld = ThePaths.FindNodePointer(pCar->AutoPilot.OldNode);

    if (pCar->AutoPilot.Mission == CAutoPilot::MISSION_PARK_PARALLEL)
    {
        CVector TempVec = pPathNodeNew->GetCoors() - pPathNodeOld->GetCoors();
        TempVec.Normalise();
        TargetCoors = pPathNodeNew->GetCoors() + TempVec;
    }
    else
    {
        TargetCoors = pPathNodeNew->GetCoors();
    }

    SteerAICarWithPhysicsHeadingForTarget(pCar, NULL, TargetCoors.x, TargetCoors.y, pSteerAngle, pGasPedal, pBrakePedal,
                                          pHandBrake);

    pCar->AutoPilot.CruiseSpeed = MIN(pCar->AutoPilot.CruiseSpeed, 8);

    Distance = (TargetCoors - pCar->GetPosition()).Magnitude2D();

    if (pCar->AutoPilot.Mission == CAutoPilot::MISSION_PARK_PARALLEL)
    {
        if (Distance < 4.0f)
        {
            pCar->AutoPilot.Mission = CAutoPilot::MISSION_PARK_PARALLEL_2;
        }
    }
    else
    {
        if (Distance < 2.0f)
        {
            pCar->AutoPilot.Mission = CAutoPilot::MISSION_STOP_FOREVER;
            pCar->m_nVehicleFlags.bEngineOn = false;
            pCar->m_nVehicleFlags.bLightsOn = false;
            if (pCar->pDriver)
            {
                pCar->pDriver->GetPedIntelligence()->AddTaskPrimary(new CTaskComplexLeaveAnyCar(0, true, false), false);
            }
            for (Int32 Passenger = 0; Passenger < 8; Passenger++)
            {
                if (pCar->pPassengers[Passenger])
                {
                    pCar->pPassengers[Passenger]->GetPedIntelligence()->AddTaskPrimary(
                        new CTaskComplexLeaveAnyCar(0, true, false), false);
                }
            }
        }
    }
}

// Perpendicular parking in two stages: MISSION_PARK_PERPENDICULAR drives towards OldNode until the car is within 6
// units of the line through the two nodes, then MISSION_PARK_PERPENDICULAR_2 drives to NewNode; within 2 units of
// NewNode the car stops for good (and has to reverse out when it next drives off), and everybody in it gets out.
void CCarCtrl::SteerAICarParkPerpendicular(CVehicle *pCar, float *pSteerAngle, float *pGasPedal, float *pBrakePedal,
                                           bool *pHandBrake)
{
    float Distance;

    if (!ThePaths.IsRegionLoaded(pCar->AutoPilot.NewNode) || !ThePaths.IsRegionLoaded(pCar->AutoPilot.OldNode))
    {
        pCar->AutoPilot.Mission = CAutoPilot::MISSION_STOP_FOREVER;
        *pSteerAngle = *pGasPedal = *pBrakePedal = 0.0f;
        return;
    }

    CPathNode *pPathNodeNew = ThePaths.FindNodePointer(pCar->AutoPilot.NewNode);
    CPathNode *pPathNodeOld = ThePaths.FindNodePointer(pCar->AutoPilot.OldNode);

    if (pCar->AutoPilot.Mission == CAutoPilot::MISSION_PARK_PERPENDICULAR)
    {
        CVector CoorsNew = CVector(pPathNodeNew->GetCoors().x, pPathNodeNew->GetCoors().y, 0.0f);
        CVector CoorsOld = CVector(pPathNodeOld->GetCoors().x, pPathNodeOld->GetCoors().y, 0.0f);
        CVector CoorsCar = CVector(pCar->GetPosition().x, pCar->GetPosition().y, 0.0f);

        float DistToLine = CCollision::DistToMathematicalLine(&CoorsNew, &CoorsOld, &CoorsCar);

        if (DistToLine < 6.0f)
        {
            pCar->AutoPilot.Mission = CAutoPilot::MISSION_PARK_PERPENDICULAR_2;
        }
    }

    CVector TargetCoors;
    if (pCar->AutoPilot.Mission == CAutoPilot::MISSION_PARK_PERPENDICULAR)
    {
        TargetCoors = pPathNodeOld->GetCoors();
    }
    else
    {
        TargetCoors = pPathNodeNew->GetCoors();
    }

    SteerAICarWithPhysicsHeadingForTarget(pCar, NULL, TargetCoors.x, TargetCoors.y, pSteerAngle, pGasPedal, pBrakePedal,
                                          pHandBrake);

    pCar->AutoPilot.CruiseSpeed = MIN(pCar->AutoPilot.CruiseSpeed, 8);

    Distance = (pPathNodeNew->GetCoors() - pCar->GetPosition()).Magnitude2D();

    if (Distance < 2.0f)
    {
        pCar->AutoPilot.Mission = CAutoPilot::MISSION_STOP_FOREVER;
        pCar->AutoPilot.bCarHasToReverseFirst = true;
        pCar->m_nVehicleFlags.bEngineOn = false;
        pCar->m_nVehicleFlags.bLightsOn = false;
        if (pCar->pDriver)
        {
            pCar->pDriver->GetPedIntelligence()->AddTaskPrimary(new CTaskComplexLeaveAnyCar(0, true, false), false);
        }
        for (Int32 Passenger = 0; Passenger < 8; Passenger++)
        {
            if (pCar->pPassengers[Passenger])
            {
                pCar->pPassengers[Passenger]->GetPedIntelligence()->AddTaskPrimary(
                    new CTaskComplexLeaveAnyCar(0, true, false), false);
            }
        }
    }
}

void CCarCtrl::SteerAIBoatWithPhysicsHeadingForTarget(CVehicle *pBoat, float TargetX, float TargetY, float *pSteerAngle,
                                                      float *pGas, float *pBrake)
{
    float TargetOrientation, BoatOrientation, AngleDiff;
    float BoatDirX, BoatDirY, Length, Speed, SpeedDiff, Ratio;
    CVector SpeedVector;

    BoatDirX = pBoat->GetMatrix().GetForward().x;
    BoatDirY = pBoat->GetMatrix().GetForward().y;
    Length = CMaths::Sqrt(BoatDirX * BoatDirX + BoatDirY * BoatDirY);
    if (Length != 0.0f)
    {
        BoatDirX /= Length;
        BoatDirY /= Length;
    }
    else
    {
        BoatDirX = 1.0f;
    }

    TargetOrientation = CGeneral::GetATanOfXY(TargetX - pBoat->GetPosition().x, TargetY - pBoat->GetPosition().y);
    BoatOrientation = CGeneral::GetATanOfXY(BoatDirX, BoatDirY);

    AngleDiff = TargetOrientation - BoatOrientation;

    while (AngleDiff < -PI)
        AngleDiff += TWOPI;
    while (AngleDiff > PI)
        AngleDiff -= TWOPI;

    AngleDiff = MAX(AngleDiff, -0.5f);
    AngleDiff = MIN(AngleDiff, 0.5f);

    SpeedVector = CVector(pBoat->GetMoveSpeed().x, pBoat->GetMoveSpeed().y, 0.0f);

    Speed = SpeedVector.Magnitude() * 60.0f;

    SpeedDiff = pBoat->AutoPilot.CruiseSpeed - Speed;

    // too fast: throttle back into reverse, and steer the other way, as a boat going backwards does
    if (SpeedDiff <= 0.0f)
    {
        if (SpeedDiff < -5.0f)
            *pGas = -0.2f;
        else
            *pGas = -0.1f;

        AngleDiff = -AngleDiff;
    }
    else
    {
        Ratio = SpeedDiff / pBoat->AutoPilot.CruiseSpeed;
        if (Ratio > 0.25f)
        {
            *pGas = 1.0f;
        }
        else
        {
            *pGas = 1.0f - (0.25f - Ratio) * 4.0f;
        }
    }

    *pBrake = 0.0f;
    *pSteerAngle = AngleDiff;
}

void CCarCtrl::SteerAIBoatWithPhysicsAttackingPlayer(CVehicle *pVehicle, float *pSteerAngle, float *pGas, float *pBrake,
                                                     bool *pHandBrake)
{
    float TargetDist, TargetX, TargetY, TargetOrientation, BoatOrientation, AngleDiff;
    float BoatDirX, BoatDirY, Length, ThinkAhead, Speed, SpeedDiff, Ratio;
    CVector SpeedVector;

    TargetDist = (FindPlayerCoors(-1) - pVehicle->GetPosition()).Magnitude();

    ThinkAhead = MIN(TargetDist / 20.0f, 2.0f);

    BoatDirX = pVehicle->GetMatrix().GetForward().x;
    BoatDirY = pVehicle->GetMatrix().GetForward().y;
    Length = CMaths::Sqrt(BoatDirX * BoatDirX + BoatDirY * BoatDirY);
    if (Length != 0.0f)
    {
        BoatDirX /= Length;
        BoatDirY /= Length;
    }
    else
    {
        BoatDirX = 1.0f;
    }

    TargetX = FindPlayerCoors(-1).x + ThinkAhead * FindPlayerSpeed(-1).x * 60.0f;
    TargetY = FindPlayerCoors(-1).y + ThinkAhead * FindPlayerSpeed(-1).y * 60.0f;

    TargetOrientation = CGeneral::GetATanOfXY(TargetX - pVehicle->GetPosition().x, TargetY - pVehicle->GetPosition().y);
    BoatOrientation = CGeneral::GetATanOfXY(BoatDirX, BoatDirY);

    AngleDiff = TargetOrientation - BoatOrientation;

    while (AngleDiff < -PI)
        AngleDiff += TWOPI;
    while (AngleDiff > PI)
        AngleDiff -= TWOPI;

    SpeedVector = CVector(pVehicle->GetMoveSpeed().x, pVehicle->GetMoveSpeed().y, 0.0f);

    Speed = SpeedVector.Magnitude() * 60.0f;

    SpeedDiff = pVehicle->AutoPilot.CruiseSpeed - Speed;

    if (SpeedDiff <= 0.0f)
    {
        *pGas = -0.1f;
        if (SpeedDiff < -5.0f)
            *pGas = -0.2f;
    }
    else
    {
        Ratio = SpeedDiff / pVehicle->AutoPilot.CruiseSpeed;
        if (Ratio > 0.25f)
        {
            *pGas = 1.0f;
        }
        else
        {
            *pGas = 1.0f - (0.25f - Ratio) * 4.0f;
        }
    }

    *pBrake = 0.0f;
    *pSteerAngle = AngleDiff;
    *pHandBrake = false;

    if (pVehicle->GetModelIndex() == MODEL_PREDATOR)
    {
        // original bug (most likely): no ABS on AngleDiff, so the guns also fire whenever the player is to the right
        if (TargetDist < 40.0f && AngleDiff < 0.15f)
        {
            pVehicle->FireFixedMachineGuns();
        }
    }
}

void CCarCtrl::SteerAIBoatWithPhysicsCirclingPlayer(CVehicle *pVehicle, float *pSteerAngle, float *pGas, float *pBrake,
                                                    bool *pHandBrake)
{
    float TargetOrientation, BoatOrientation, AngleDiff;
    float BoatDirX, BoatDirY, Length, Speed, SpeedDiff, Ratio;
    CVector SpeedVector;

    // head for a point beside the player, square to the line from the boat to the player: 12 m on one side or 26 m on
    // the other, by the boat's random seed
    CVector VecTo = FindPlayerCoors(-1) - pVehicle->GetPosition();
    VecTo.z = 0.0f;
    VecTo.Normalise();
    float Temp;
    Temp = VecTo.x;
    VecTo.x = VecTo.y;
    VecTo.y = -Temp;
    if (pVehicle->RandomSeed & 1)
        VecTo *= -12.0f;
    else
        VecTo *= 26.0f;

    CVector TargetCoors = FindPlayerCoors(-1) + VecTo;

    BoatDirX = pVehicle->GetMatrix().GetForward().x;
    BoatDirY = pVehicle->GetMatrix().GetForward().y;
    Length = CMaths::Sqrt(BoatDirX * BoatDirX + BoatDirY * BoatDirY);
    if (Length != 0.0f)
    {
        BoatDirX /= Length;
        BoatDirY /= Length;
    }
    else
    {
        BoatDirX = 1.0f;
    }

    TargetOrientation =
        CGeneral::GetATanOfXY(TargetCoors.x - pVehicle->GetPosition().x, TargetCoors.y - pVehicle->GetPosition().y);
    BoatOrientation = CGeneral::GetATanOfXY(BoatDirX, BoatDirY);

    AngleDiff = TargetOrientation - BoatOrientation;

    while (AngleDiff < -PI)
        AngleDiff += TWOPI;
    while (AngleDiff > PI)
        AngleDiff -= TWOPI;

    SpeedVector = CVector(pVehicle->GetMoveSpeed().x, pVehicle->GetMoveSpeed().y, 0.0f);

    Speed = SpeedVector.Magnitude() * 60.0f;

    SpeedDiff = pVehicle->AutoPilot.CruiseSpeed - Speed;

    if (SpeedDiff <= 0.0f)
    {
        *pGas = -0.1f;
        if (SpeedDiff < -5.0f)
            *pGas = -0.2f;
    }
    else
    {
        Ratio = SpeedDiff / pVehicle->AutoPilot.CruiseSpeed;
        if (Ratio > 0.25f)
        {
            *pGas = 1.0f;
        }
        else
        {
            *pGas = 1.0f - (0.25f - Ratio) * 4.0f;
        }
    }

    *pBrake = 0.0f;
    *pSteerAngle = AngleDiff;
    *pHandBrake = false;
}

bool FindHeightForVerticalAngle(CPlane *pPlane, float Angle, float Orientation, float *pResult)
{
    CColPoint colPoint;
    CEntity *pHitEntity;

    CVector Pos = 50.0f * pPlane->m_vecMoveSpeed + pPlane->GetPosition();
    CVector Forward(CMaths::Cos(Orientation), CMaths::Sin(Orientation), 0.0f);
    Forward.z = 0.0f;
    Forward.Normalise();
    CVector Dir = Forward * CMaths::Cos(Angle) + CVector(0.0f, 0.0f, 1.0f) * CMaths::Sin(Angle);
    CVector TargetPos = Pos + 200.0f * Dir;
    if (CWorld::ProcessLineOfSight(Pos, TargetPos, colPoint, pHitEntity, true, false, false, false, false, false, false,
                                   true))
    {
        *pResult = colPoint.GetPosition().z;
        return true;
    }

    return false;
}

float FindFlightHeight(CPlane *pPlane, float Orientation)
{
    float HighestHeight = 0.0f;
    float Result;

    float AnglesToTest[6] = {6.0f * PI / 180.0f,   3.0f * PI / 180.0f,   0.0f,
                             -20.0f * PI / 180.0f, -40.0f * PI / 180.0f, -60.0f * PI / 180.0f};

    for (Int32 C = 0; C < 6; C++)
    {
        if (FindHeightForVerticalAngle(pPlane, AnglesToTest[C], Orientation, &Result))
        {
            if (C == 0)
            {
                // something above even the climbing ray: no height clears it
                return 100000.0f;
            }
            HighestHeight = MAX(HighestHeight, Result);
        }
    }

    return HighestHeight;
}

void CCarCtrl::FlyAIPlaneInCertainDirection(CPlane *pPlane)
{
    UInt32 TimeThingNew = (CTimer::GetTimeInMilliseconds() + pPlane->RandomSeed) % PLANE_TERRAIN_CHECK_PERIOD_MS;
    UInt32 TimeThingOld =
        (CTimer::GetPreviousTimeInMilliseconds() + pPlane->RandomSeed) % PLANE_TERRAIN_CHECK_PERIOD_MS;
    // once a second (each plane at its own moment, from its random seed): pick a heading that clears the terrain
    if (TimeThingNew < TimeThingOld)
    {
        float PlaneOrientation, DesiredOrientation, FlightHeightFound;

        PlaneOrientation =
            CGeneral::GetATanOfXY(pPlane->GetMatrix().GetForward().x, pPlane->GetMatrix().GetForward().y);
        DesiredOrientation = pPlane->m_FlightDirection;

        switch (pPlane->AutoPilot.TempAction)
        {
        case CAutoPilot::TEMPACT_PLANE_FLY_STRAIGHT:
            DesiredOrientation = PlaneOrientation;
            break;
        case CAutoPilot::TEMPACT_PLANE_SHARP_LEFT:
            DesiredOrientation = PlaneOrientation - 2.0f;
            break;
        case CAutoPilot::TEMPACT_PLANE_SHARP_RIGHT:
            DesiredOrientation = PlaneOrientation + 2.0f;
            break;
        }

        pPlane->m_DesiredHeight = 500.0f;
        pPlane->m_FlightDirectionAvoidingTerrain = pPlane->m_FlightDirection + PI;

        float AngleDiff = PlaneOrientation - DesiredOrientation;
        while (AngleDiff > PI)
            AngleDiff -= TWOPI;
        while (AngleDiff < -PI)
            AngleDiff += TWOPI;

        if (ABS(AngleDiff) < PI / 6.0f)
        {
            AngleDiff = 0.0f;
        }
        else
        {
            AngleDiff *= 1.5f;
        }

        // headings 15 degrees apart on alternate sides of the desired one, first those towards the plane's current
        // heading (within AngleDiff), then the others: the first with the terrain below 150 m wins
        for (Int32 Pass = 0; Pass < 2; Pass++)
        {
            for (Int32 C = 1; C < 20; C++)
            {
                float OrientationOffset, OrientationToTry;

                if (C & 1)
                {
                    OrientationOffset = (PI / 12.0f) * (C / 2);
                }
                else
                {
                    OrientationOffset = -(PI / 12.0f) * (C / 2);
                }

                OrientationToTry = DesiredOrientation + OrientationOffset;

                bool bWithinAngles = false;
                if (OrientationOffset < 0.0f && OrientationOffset > AngleDiff)
                {
                    bWithinAngles = true;
                }
                else if (OrientationOffset > 0.0f && OrientationOffset < AngleDiff)
                {
                    bWithinAngles = true;
                }

                if ((Pass == 0 && bWithinAngles) || (Pass == 1 && !bWithinAngles))
                {
                    FlightHeightFound = FindFlightHeight(pPlane, OrientationToTry);
                    if (FlightHeightFound < 150.0f)
                    {
                        pPlane->m_FlightDirectionAvoidingTerrain = pPlane->m_FlightDirection + OrientationOffset * 1.1f;
                        pPlane->m_DesiredHeight =
                            MAX(FlightHeightFound + pPlane->m_MinHeightAboveTerrain, pPlane->m_LowestFlightHeight);
                        break;
                    }
                }
            }
        }
    }

    static float TAKEOFFSPEED_RCBARON = 7.0f;
    float TakeOffSpeed;
    if (pPlane->m_nVehicleFlags.bIsRCVehicle)
        TakeOffSpeed = TAKEOFFSPEED_RCBARON;
    else
        TakeOffSpeed = 32.0f;

    float Orientation = CGeneral::GetATanOfXY(pPlane->GetMatrix().GetForward().x, pPlane->GetMatrix().GetForward().y);
    float Speed = (pPlane->GetMatrix().GetForward().x * pPlane->m_vecMoveSpeed.x +
                   pPlane->GetMatrix().GetForward().y * pPlane->m_vecMoveSpeed.y) *
                  60.0f;

    bool bTakingOff = false;

    if (pPlane->m_aWheelRatios[FRONT_LEFT_WHEEL] < BILLS_EXTENSION_LIMIT ||
        pPlane->m_aWheelRatios[REAR_LEFT_WHEEL] < BILLS_EXTENSION_LIMIT ||
        pPlane->m_aWheelRatios[FRONT_RIGHT_WHEEL] < BILLS_EXTENSION_LIMIT ||
        pPlane->m_aWheelRatios[REAR_RIGHT_WHEEL] < BILLS_EXTENSION_LIMIT)
    {
        pPlane->m_OnGroundTimer = CTimer::GetTimeInMilliseconds();
    }

    if (CTimer::GetTimeInMilliseconds() - pPlane->m_OnGroundTimer > 4000)
    {
        if (pPlane->m_fLGearAngle != 1.0f)
            pPlane->SetGearUp();
    }
    else
    {
        bTakingOff = true;
    }

    float HeightDiff = 50.0f;

    if (bTakingOff)
    {
        if (Speed < TakeOffSpeed)
        {
            pPlane->m_fPitchControl = 0.0f;
        }
        else
        {
            pPlane->m_fPitchControl = 0.4f;
        }
    }
    else
    {
        CVector FutureCoors = pPlane->GetPosition() + pPlane->m_vecMoveSpeed * 100.0f;

        float CurrentTilt = asinf(pPlane->GetMatrix().GetForward().z);
        float FutureTilt = CurrentTilt + (CurrentTilt - pPlane->m_OldTilt) * (100.0f / CTimer::GetTimeStep());
        pPlane->m_OldTilt = CurrentTilt;

        HeightDiff = pPlane->m_DesiredHeight - FutureCoors.z;

        float DesiredTilt = HeightDiff / 30.0f;
        DesiredTilt = MIN(DesiredTilt, 0.4f);
        DesiredTilt = MAX(DesiredTilt, -0.4f);

        if (Speed < TakeOffSpeed)
        {
            DesiredTilt = MIN(DesiredTilt, 0.25f);
        }

        float TiltDiff = DesiredTilt - FutureTilt;
        static float Tweak2 = 0.5f;
        pPlane->m_fPitchControl = TiltDiff * Tweak2;
    }

    float OrientationDiff = pPlane->m_FlightDirectionAvoidingTerrain - Orientation;
    while (OrientationDiff < -PI)
        OrientationDiff += TWOPI;
    while (OrientationDiff > PI)
        OrientationDiff -= TWOPI;

    if (bTakingOff)
    {
        OrientationDiff = pPlane->m_TakeOffDirection - Orientation;
        // the original's rows have the multiply on the next line, at the column of a `*=` (#2528)
        float Yaw = -OrientationDiff;
        Yaw *= 10.0f;
        Yaw = MIN(1.0f, Yaw);
        Yaw = MAX(-1.0f, Yaw);
        pPlane->m_fYawControl = Yaw;
        pPlane->m_fRollControl = 0.0f;
    }
    else
    {
        // the multiply's row is two lines after the declaration, at a `*=`'s column; unconfirmed: the line between has no
        // row, the PC build's `Turn = -Turn;` fits (#2528)
        float Turn = OrientationDiff;
        Turn = -Turn;
        Turn *= 1.5f;
        Turn = MIN(0.9f, Turn);
        Turn = MAX(-0.9f, Turn);
        float DesiredRoll;

        if (pPlane->m_nVehicleFlags.bIsRCVehicle)
        {
            Turn = MIN(0.7f, Turn);
            Turn = MAX(-0.7f, Turn);
        }

        if (ABS(Turn) < 0.1f)
        {
            pPlane->m_fYawControl = Turn * 4.0f;
            DesiredRoll = 0.0f;
        }
        else
        {
            pPlane->m_fYawControl = Turn;
            DesiredRoll = -Turn;
        }

        if (Speed < TakeOffSpeed * 1.2f)
        {
            float TurnAllowed = (TakeOffSpeed * 1.2f - Speed) / (TakeOffSpeed * -0.5f) + 1.0f;
            TurnAllowed = MAX(TurnAllowed, 0.0f);
            DesiredRoll *= TurnAllowed;
        }

        float CurrentRoll = pPlane->GetRoll();
        static float Tweak = 30.0f;
        float PredictedRoll =
            CurrentRoll + (CurrentRoll - pPlane->m_fPreviousRoll) * (Tweak / CMaths::Max(1.0f, CTimer::GetTimeStep()));
        float RollChange = DesiredRoll - PredictedRoll;
        while (RollChange > PI)
            RollChange -= TWOPI;
        while (RollChange < -PI)
            RollChange += TWOPI;
        pPlane->m_fPreviousRoll = CurrentRoll;
        static float Mult = 1.0f;
        pPlane->m_fRollControl = -RollChange * Mult;
        pPlane->m_fRollControl = MIN(pPlane->m_fRollControl, 1.0f);
        pPlane->m_fRollControl = MAX(pPlane->m_fRollControl, -1.0f);

        static float Tweak3 = 0.23f;
        float OldPitchControl = pPlane->m_fPitchControl;
        pPlane->m_fPitchControl += ABS(CurrentRoll * Tweak3);
        if (OldPitchControl < 0.0f)
        {
            pPlane->m_fPitchControl = CMaths::Min(pPlane->m_fPitchControl, OldPitchControl * 0.5f);
        }
    }

    pPlane->m_fPitchControl = MIN(pPlane->m_fPitchControl, 1.0f);
    pPlane->m_fPitchControl = MAX(pPlane->m_fPitchControl, -1.0f);

    pPlane->m_fThrottleControl = pPlane->m_fScriptThrottleControl;

    if (pPlane->AutoPilot.TempAction == CAutoPilot::TEMPACT_PLANE_FLY_UP)
    {
        pPlane->m_fPitchControl = 1.0f;

        if (Speed < 20.0f)
            pPlane->AutoPilot.TempAction = CAutoPilot::TEMPACT_NONE;
    }
}

// When the target plane is within 70 m and about level with us, and we're in front of it, now and then (4 values of
// the random byte) start a manoeuvre that FlyAIPlaneInCertainDirection carries out: straight on, a sharp turn or a
// climb (only when well in front).
void CCarCtrl::TriggerDogFightMoves(CVehicle *pPlane, CVehicle *pTargetPlane)
{
    if (pPlane->AutoPilot.TempAction == CAutoPilot::TEMPACT_NONE)
    {
        CVector Diff = pPlane->GetPosition() - pTargetPlane->GetPosition();
        float Dist = Diff.Magnitude();
        if (Dist < 70.0f)
        {
            Diff.Normalise();
            float DotPr = DotProduct(Diff, pTargetPlane->GetMatrix().GetForward());

            if (ABS(pPlane->GetPosition().z - pTargetPlane->GetPosition().z) < 15.0f)
            {
                switch (CGeneral::GetRandomNumber() & 255)
                {
                case 12:
                    if (DotPr > 0.0f)
                    {
                        pPlane->AutoPilot.TempAction = CAutoPilot::TEMPACT_PLANE_FLY_STRAIGHT;
                        pPlane->AutoPilot.TempActionFinish =
                            CTimer::GetTimeInMilliseconds() + 1500 + (CGeneral::GetRandomNumber() & 1023);
                    }
                    break;
                case 13:
                    if (DotPr > 0.0f)
                    {
                        pPlane->AutoPilot.TempAction = CAutoPilot::TEMPACT_PLANE_SHARP_LEFT;
                        pPlane->AutoPilot.TempActionFinish =
                            CTimer::GetTimeInMilliseconds() + 700 + (CGeneral::GetRandomNumber() & 511);
                    }
                    break;
                case 14:
                    if (DotPr > 0.0f)
                    {
                        pPlane->AutoPilot.TempAction = CAutoPilot::TEMPACT_PLANE_SHARP_RIGHT;
                        pPlane->AutoPilot.TempActionFinish =
                            CTimer::GetTimeInMilliseconds() + 700 + (CGeneral::GetRandomNumber() & 511);
                    }
                    break;
                case 15:
                    if (DotPr > 0.7f)
                    {
                        pPlane->AutoPilot.TempAction = CAutoPilot::TEMPACT_PLANE_FLY_UP;
                        pPlane->AutoPilot.TempActionFinish =
                            CTimer::GetTimeInMilliseconds() + 3000 + (CGeneral::GetRandomNumber() & 2047);
                    }
                    break;
                }
            }
        }
    }
}

void CCarCtrl::TestWhetherToFirePlaneGuns(CVehicle *pPlane, CEntity *pTargetEntity)
{
    pPlane->m_nVehicleFlags.bFireGun = false;

    if (pPlane->m_SelectedWeapon == SELECTEDWEAPON_NONE || pPlane->m_SelectedWeapon == SELECTEDWEAPON_GUNS)
    {
        if (pTargetEntity)
        {
            CVector VecToTarget = pTargetEntity->GetPosition() - pPlane->GetPosition();

            if (VecToTarget.Magnitude() < 150.0f)
            {
                VecToTarget.Normalise();

                if (DotProduct(VecToTarget, pPlane->GetMatrix().GetForward()) > 0.8f)
                {
                    pPlane->m_nVehicleFlags.bFireGun = true;
                }
            }
        }
    }
}

void CCarCtrl::PossiblyFireHSMissile(CVehicle *pPlane, CEntity *pTargetEntity)
{
    if (pTargetEntity)
    {
        CVector VecToTarget = pTargetEntity->GetPosition() - pPlane->GetPosition();

        float Distance = VecToTarget.Magnitude();

        if (CTimer::GetTimeInMilliseconds() / 2000 != CTimer::GetPreviousTimeInMilliseconds() / 2000)
        {
            if (Distance < 160.0f && Distance > 30.0f)
            {
                VecToTarget.Normalise();

                if (DotProduct(VecToTarget, pPlane->GetMatrix().GetForward()) > 0.8f)
                {
                    CVector Origin = pPlane->GetPosition() + pPlane->GetMatrix().GetForward() * 4.0f -
                                     pPlane->GetMatrix().GetUp() * 3.0f;
                    CProjectileInfo::AddProjectile(pPlane, WEAPONTYPE_ROCKET_HS, Origin, 1.0f,
                                                   &pPlane->GetMatrix().GetForward(), pTargetEntity);
                }
            }
        }
    }
}

void CCarCtrl::SteerAIPlaneTowardsTargetCoors(CAutomobile *pVeh)
{
    CPlane *pPlane = (CPlane *)pVeh;

    pPlane->m_FlightDirection = CGeneral::GetATanOfXY(pVeh->AutoPilot.TargetCoors.x - pVeh->GetPosition().x,
                                                      pVeh->AutoPilot.TargetCoors.y - pVeh->GetPosition().y);
    FlyAIPlaneInCertainDirection(pPlane);
}

void CCarCtrl::GetAIPlaneToAttackPlayer(CAutomobile *pVeh)
{
    CPlane *pPlane = (CPlane *)pVeh;

    CVector AimForCoors = FindPlayerCoors(-1) + FindPlayerSpeed(-1) * 50.0f;

    pPlane->m_FlightDirection =
        CGeneral::GetATanOfXY(AimForCoors.x - pVeh->GetPosition().x, AimForCoors.y - pVeh->GetPosition().y);
    pPlane->m_LowestFlightHeight = AimForCoors.z;

    FlyAIPlaneInCertainDirection(pPlane);

    if (FindPlayerVehicle(-1, false) && FindPlayerVehicle(-1, false)->GetVehicleAppearance() == APR_PLANE)
    {
        TriggerDogFightMoves(pVeh, FindPlayerVehicle(-1, false));
    }

    TestWhetherToFirePlaneGuns(pVeh, FindPlayerVehicle(-1, false));
    PossiblyFireHSMissile(pVeh, FindPlayerVehicle(-1, false));
}

void CCarCtrl::GetAIPlaneToDoDogFightAgainstPlayer(CAutomobile *pVeh)
{
    if (FindPlayerVehicle(-1, false))
    {
        pVeh->AutoPilot.pTargetEntity = FindPlayerVehicle(-1, false);
    }
    else
    {
        pVeh->AutoPilot.pTargetEntity = FindPlayerPed(-1);
    }

    GetAIPlaneToDoDogFight(pVeh);
}

void CCarCtrl::GetAIPlaneToDoDogFight(CAutomobile *pVeh)
{
    CPlane *pPlane = (CPlane *)pVeh;

    CPhysical *pTargetPhys = (CPhysical *)pVeh->AutoPilot.pTargetEntity;

    CVector AimForCoors = pTargetPhys->GetPosition() + pTargetPhys->m_vecMoveSpeed * 50.0f;

    // Diversion 1: breaking off, to a random point up to 300 m from the target and 50 m above it (TargetCoors) until
    // within 50 m of it; one frame in 1024 starts one
    if (pVeh->AutoPilot.Diversion == 1)
    {
        pPlane->m_FlightDirection = CGeneral::GetATanOfXY(pVeh->AutoPilot.TargetCoors.x - pVeh->GetPosition().x,
                                                          pVeh->AutoPilot.TargetCoors.y - pVeh->GetPosition().y);
        pPlane->m_LowestFlightHeight = pVeh->AutoPilot.TargetCoors.z;
        if ((pVeh->AutoPilot.TargetCoors - pVeh->GetPosition()).Magnitude2D() < 50.0f)
        {
            pVeh->AutoPilot.Diversion = 0;
        }
    }
    else
    {
        pPlane->m_FlightDirection =
            CGeneral::GetATanOfXY(AimForCoors.x - pVeh->GetPosition().x, AimForCoors.y - pVeh->GetPosition().y);
        pPlane->m_LowestFlightHeight = AimForCoors.z;

        if ((CGeneral::GetRandomNumber() & 1023) == 500)
        {
            pVeh->AutoPilot.Diversion = 1;
            pVeh->AutoPilot.TargetCoors.x = AimForCoors.x + CGeneral::GetRandomNumberInRange(-300.0f, 300.0f);
            pVeh->AutoPilot.TargetCoors.y = AimForCoors.y + CGeneral::GetRandomNumberInRange(-300.0f, 300.0f);
            pVeh->AutoPilot.TargetCoors.z = AimForCoors.z + 50.0f;
        }
    }

    FlyAIPlaneInCertainDirection(pPlane);

    TestWhetherToFirePlaneGuns(pVeh, pTargetPhys);
    PossiblyFireHSMissile(pVeh, pTargetPhys);
}

void CCarCtrl::GetAIPlaneToFlyInDirection(CAutomobile *pVeh)
{
    CPlane *pPlane = (CPlane *)pVeh;

    FlyAIPlaneInCertainDirection(pPlane);
}

void CCarCtrl::SteerAIPlaneToFollowEntity(CAutomobile *pVeh)
{
    CPlane *pPlane = (CPlane *)pVeh;

    pPlane->m_FlightDirection =
        CGeneral::GetATanOfXY(pVeh->AutoPilot.pTargetEntity->GetPosition().x - pVeh->GetPosition().x,
                              pVeh->AutoPilot.pTargetEntity->GetPosition().y - pVeh->GetPosition().y);
    pPlane->m_LowestFlightHeight = pVeh->AutoPilot.pTargetEntity->GetPosition().z;

    FlyAIPlaneInCertainDirection(pPlane);
}

void CCarCtrl::SteerAIPlaneToCrashAndBurn(CAutomobile *pVeh)
{
    CPlane *pPlane = (CPlane *)pVeh;

    pPlane->m_fPitchControl = -0.3f;
    if (pPlane->RandomSeed & 1)
    {
        pPlane->m_fYawControl = 1.0f;
    }
    else
    {
        pPlane->m_fYawControl = -1.0f;
    }
    if (pPlane->RandomSeed & 1)
    {
        pPlane->m_fRollControl = 1.0f;
    }
    else
    {
        pPlane->m_fRollControl = -1.0f;
    }

    pPlane->m_fThrottleControl = -0.0f;
}

void CCarCtrl::SteerAIHeliToCrashAndBurn(CAutomobile *pVeh)
{
    CHeli *pHeli = (CHeli *)pVeh;

    pHeli->m_fPitchControl = -0.3f;
    if (pHeli->RandomSeed & 1)
    {
        pHeli->m_fYawControl = pHeli->m_crashAndBurnTurnSpeed;
    }
    else
    {
        pHeli->m_fYawControl = -pHeli->m_crashAndBurnTurnSpeed;
    }
    if (pHeli->RandomSeed & 1)
    {
        pHeli->m_fRollControl = 1.0f;
    }
    else
    {
        pHeli->m_fRollControl = -1.0f;
    }

    pHeli->m_fThrottleControl = -0.5f;
}

void CCarCtrl::FlyAIHeliInCertainDirection(CHeli *pHeli, float Orientation, float Distance, bool bSlowDownAtTarget)
{
    bool bNewsHeliIsClose = false;

    // a news heli hovering within reach of its target flies sideways (circles it), lower than usual
    if (pHeli->AutoPilot.Mission == CAutoPilot::MISSION_HELI_NEWS_BEHAVIOUR &&
        pHeli->AutoPilot.TargetReachedDist > Distance && pHeli->m_vecMoveSpeed.Magnitude2D() < 0.01f)
    {
        Orientation += HALFPI;
        bNewsHeliIsClose = true;
    }

    // twice a second (each heli at its own moment, from its random seed): the height to fly at, from a line down and
    // ahead of where we'll be, then a look straight ahead; with something in the way, stop flying forward and roll
    // toward the side with more room
    UInt32 TimeThingNew = (CTimer::GetTimeInMilliseconds() + pHeli->RandomSeed) % HELI_TERRAIN_CHECK_PERIOD_MS;
    UInt32 TimeThingOld = (CTimer::GetPreviousTimeInMilliseconds() + pHeli->RandomSeed) % HELI_TERRAIN_CHECK_PERIOD_MS;
    if (TimeThingNew < TimeThingOld)
    {
        CColPoint colPoint;
        CEntity *pHitEntity;

        pHeli->m_DesiredHeight = pHeli->m_LowestFlightHeight;
        CVector Pos = pHeli->GetPosition() + pHeli->m_vecMoveSpeed * 50.0f;
        CVector Forward(CMaths::Cos(Orientation), CMaths::Sin(Orientation), -1.0f);
        Forward.Normalise();
        CVector TargetPos = Pos + 60.0f * Forward;
        if (CWorld::ProcessLineOfSight(Pos, TargetPos, colPoint, pHitEntity, true, false, false, false, false, false,
                                       false, true))
        {
            if (bNewsHeliIsClose)
            {
                pHeli->m_DesiredHeight = CMaths::Max(pHeli->m_DesiredHeight,
                                                     colPoint.GetPosition().z + pHeli->m_MinHeightAboveTerrain * 0.5f);
            }
            else
            {
                pHeli->m_DesiredHeight =
                    CMaths::Max(pHeli->m_DesiredHeight, colPoint.GetPosition().z + pHeli->m_MinHeightAboveTerrain);
            }
        }

        Forward = CVector(CMaths::Cos(Orientation), CMaths::Sin(Orientation), 0.0f);
        CVector MoveVec = pHeli->m_vecMoveSpeed;
        MoveVec.z = 0.0f;

        float MSpeed = MoveVec.Magnitude();

        float ScanLength = 30.0f;
        if (pHeli->m_nVehicleFlags.bIsRCVehicle)
            ScanLength = 5.0f;
        ScanLength += MSpeed * 100.0f;

        pHeli->m_bStopFlyingForAWhile = true;
        TargetPos = Pos + ScanLength * Forward;
        if (CWorld::ProcessLineOfSight(Pos, TargetPos, colPoint, pHitEntity, true, false, false, false, false, false,
                                       false, true))
        {
            CVector HeliRight = pHeli->GetMatrix().GetRight();
            float RightDist, LeftDist;
            RightDist = LeftDist = 1000.0f;
            HeliRight.z = 0.0f;
            HeliRight.Normalise();

            Pos = pHeli->GetPosition() + 10.0f * HeliRight;
            TargetPos = Pos + ScanLength * Forward;
            if (CWorld::ProcessLineOfSight(pHeli->GetPosition(), Pos, colPoint, pHitEntity, true, false, false, false,
                                           false, false, false, true))
            {
                RightDist = 0.0f;
            }
            else if (CWorld::ProcessLineOfSight(Pos, TargetPos, colPoint, pHitEntity, true, false, false, false, false,
                                                false, false, true))
            {
                RightDist = (colPoint.GetPosition() - Pos).Magnitude();
            }

            Pos = pHeli->GetPosition() - 10.0f * HeliRight;
            TargetPos = Pos + ScanLength * Forward;
            if (CWorld::ProcessLineOfSight(pHeli->GetPosition(), Pos, colPoint, pHitEntity, true, false, false, false,
                                           false, false, false, true))
            {
                LeftDist = 0.0f;
            }
            else if (CWorld::ProcessLineOfSight(Pos, TargetPos, colPoint, pHitEntity, true, false, false, false, false,
                                                false, false, true))
            {
                LeftDist = (colPoint.GetPosition() - Pos).Magnitude();
            }

            if (LeftDist > RightDist)
            {
                pHeli->m_fRollControl = 0.5f;
            }
            else
            {
                pHeli->m_fRollControl = -0.5f;
            }
        }
        else
        {
            pHeli->m_bStopFlyingForAWhile = false;
            pHeli->m_fRollControl = 0.0f;
        }
    }

    if (pHeli->AutoPilot.Mission == CAutoPilot::MISSION_HELI_LAND_TOUCHING_DOWN)
    {
        pHeli->m_bStopFlyingForAWhile = false;
        pHeli->m_fRollControl = 0.0f;
    }

    float HeliOrientation = CGeneral::GetATanOfXY(pHeli->GetMatrix().GetForward().x, pHeli->GetMatrix().GetForward().y);
    // The DWARF has an inlined GetMoveSpeed on PredictedHeight's line (11142) whose only code is the address of
    // m_vecMoveSpeed that FutureCoors (11181) reuses. GetMoveSpeed() here (with or without FutureCoors's) folds that
    // address into the loads and costs 4 bytes, so the record stays unexplained.
    float PredictedHeight = pHeli->GetPosition().z + pHeli->m_vecMoveSpeed.z * 100.0f;
    float HeightDiff = pHeli->m_DesiredHeight - PredictedHeight;

    pHeli->m_fThrottleControl = HeightDiff / (HeightDiff > 0.0f ? 10.0f : 5.0f) + 0.0f;

    pHeli->m_fThrottleControl += ((CGeneral::GetRandomNumber() & 15) - 7) * HELI_THROTTLE_JITTER;

    float ThrottleExtra = pHeli->m_fThrottleControl - 0.5f;

    pHeli->m_fThrottleControl = CMaths::Max(-0.3f, CMaths::Min(pHeli->m_fThrottleControl, 1.0f));

    float OrientationDiff = Orientation - HeliOrientation;

    while (OrientationDiff > PI)
        OrientationDiff -= TWOPI;
    while (OrientationDiff < -PI)
        OrientationDiff += TWOPI;
    pHeli->m_fYawControl = OrientationDiff * -2.0f;
    pHeli->m_fYawControl = MAX(-1.0f, MIN(pHeli->m_fYawControl, 1.0f));

    if (Distance > 60.0f || !bSlowDownAtTarget)
    {
        pHeli->m_fPitchControl = -0.8f;
    }
    else
    {
        CVector FutureCoors = pHeli->GetPosition() + 50.0f * pHeli->m_vecMoveSpeed;
        CVector FutureDiff = FutureCoors - pHeli->AutoPilot.TargetCoors;
        FutureDiff.z = 0.0f;

        float FutureDist = FutureDiff.Magnitude();

        float Dist2 = FutureDist - pHeli->AutoPilot.TargetReachedDist;

        if (Dist2 >= 0.0f)
        {
            pHeli->m_fPitchControl = Dist2 * -0.8f / (30.0f - pHeli->AutoPilot.TargetReachedDist);
        }
    }

    if (pHeli->m_fPitchControl < 0.0f)
    {
        float AngleDiff = HeliOrientation - Orientation;
        while (AngleDiff < -PI)
            AngleDiff += TWOPI;
        while (AngleDiff > PI)
            AngleDiff -= TWOPI;
        AngleDiff = ABS(AngleDiff);
        pHeli->m_fPitchControl *= MAX(1.0f - AngleDiff / (PI * 0.15f), 0.0f);
        if (AngleDiff > HALFPI && DotProduct(pHeli->m_vecMoveSpeed, pHeli->GetMatrix().GetForward()) > 0.0f)
        {
            pHeli->m_fPitchControl = 0.3f;
        }
    }

    if (ThrottleExtra > 0.0f)
    {
        pHeli->m_fPitchControl *= 1.0f - MIN(ThrottleExtra, 1.0f);
    }

    if (pHeli->m_fPitchControl < 0.0f)
    {
        float OurCruiseSpeed = DotProduct(pHeli->m_vecMoveSpeed, pHeli->GetMatrix().GetForward()) * 60.0f;
        float CruiseSpeedDiff = pHeli->AutoPilot.CruiseSpeed - OurCruiseSpeed;
        float MaxPitch = MAX(0.0f, MIN(1.0f, CruiseSpeedDiff / 10.0f));
        pHeli->m_fPitchControl = MAX(pHeli->m_fPitchControl, -MaxPitch);

        if (pHeli->AutoPilot.SpeedCheat && pHeli->m_fPitchControl < -0.2f && !pHeli->m_bStopFlyingForAWhile)
        {
            CVector SpeedCheat = pHeli->GetMatrix().GetForward();
            SpeedCheat.z = 0.0f;
            SpeedCheat *= pHeli->AutoPilot.SpeedCheat * 0.001f * CTimer::GetTimeStep();
            pHeli->SetMoveSpeed(pHeli->GetMoveSpeed() + SpeedCheat);
        }
    }

    if (pHeli->m_bStopFlyingForAWhile)
    {
        CVector Forward = pHeli->GetMatrix().GetForward();
        Forward.z = 0.0f;
        Forward.Normalise();
        float Vel = DotProduct(Forward, pHeli->m_vecMoveSpeed);

        pHeli->m_fPitchControl = Vel * 2.0f;
    }

    pHeli->m_fPitchControl = MAX(-1.0f, MIN(pHeli->m_fPitchControl, 1.0f));
}

void CCarCtrl::FlyAIHeliToTarget_FixedOrientation(CHeli *pHeli, float Orientation, CVector Target,
                                                  bool bSlowDownAtTarget)
{
    UInt32 TimeThingNew = (CTimer::GetTimeInMilliseconds() + pHeli->RandomSeed) % HELI_TERRAIN_CHECK_PERIOD_MS;
    UInt32 TimeThingOld = (CTimer::GetPreviousTimeInMilliseconds() + pHeli->RandomSeed) % HELI_TERRAIN_CHECK_PERIOD_MS;
    if (TimeThingNew < TimeThingOld)
    {
        CColPoint colPoint;
        CEntity *pHitEntity;

        pHeli->m_DesiredHeight = pHeli->m_LowestFlightHeight;
        CVector Pos = pHeli->GetPosition() + pHeli->m_vecMoveSpeed * 50.0f;
        CVector Forward(CMaths::Cos(Orientation), CMaths::Sin(Orientation), -1.0f);
        Forward.Normalise();
        CVector TargetPos = Pos + 60.0f * Forward;
        if (CWorld::ProcessLineOfSight(Pos, TargetPos, colPoint, pHitEntity, true, false, false, false, false, false,
                                       false, true))
        {
            pHeli->m_DesiredHeight =
                MAX(pHeli->m_DesiredHeight, colPoint.GetPosition().z + pHeli->m_MinHeightAboveTerrain);
        }
    }

    float HeliOrientation = CGeneral::GetATanOfXY(pHeli->GetMatrix().GetForward().x, pHeli->GetMatrix().GetForward().y);
    float PredictedHeight = pHeli->GetPosition().z + pHeli->m_vecMoveSpeed.z * 100.0f;
    float HeightDiff = pHeli->m_DesiredHeight - PredictedHeight;

    pHeli->m_fThrottleControl = HeightDiff / (HeightDiff > 0.0f ? 10.0f : 5.0f) + 0.0f;

    pHeli->m_fThrottleControl += ((CGeneral::GetRandomNumber() & 15) - 7) * HELI_THROTTLE_JITTER;

    float ThrottleExtra = pHeli->m_fThrottleControl - 0.5f;  // unused (no location in the DWARF)

    pHeli->m_fThrottleControl = MAX(-0.3f, MIN(pHeli->m_fThrottleControl, 1.0f));

    float OrientationDiff = Orientation - HeliOrientation;

    while (OrientationDiff > PI)
        OrientationDiff -= TWOPI;
    while (OrientationDiff < -PI)
        OrientationDiff += TWOPI;
    pHeli->m_fYawControl = OrientationDiff * -0.5f;
    pHeli->m_fYawControl = MAX(-1.0f, MIN(pHeli->m_fYawControl, 1.0f));

    CVector VecToTarget = Target - pHeli->GetPosition();

    // The DWARF has MoveSpeed's z as the constant 0 and VecToTarget without a location: MoveSpeed is the flattened
    // VecToTarget (unconfirmed which of the two the dot products read; the code is the same)
    CVector MoveSpeed = VecToTarget;
    MoveSpeed.z = 0.0f;

    float ToTargetRight = DotProduct(MoveSpeed, pHeli->GetMatrix().GetRight());
    float ToTargetForward = DotProduct(MoveSpeed, pHeli->GetMatrix().GetForward());
    float SideWaysSpeed = DotProduct(pHeli->m_vecMoveSpeed, pHeli->GetMatrix().GetRight());
    float ForwardSpeed = DotProduct(pHeli->m_vecMoveSpeed, pHeli->GetMatrix().GetForward());

    ToTargetRight += SideWaysSpeed * 80.0f;
    ToTargetForward += ForwardSpeed * 80.0f;

    if (ABS(ToTargetRight) < 5.0f)
    {
        pHeli->m_fRollControl = SideWaysSpeed;
    }
    else
    {
        pHeli->m_fRollControl = ToTargetRight * -0.02;
    }
    pHeli->m_fRollControl = MAX(-0.75f, MIN(pHeli->m_fRollControl, 0.75f));

    if (ABS(ToTargetForward) < 5.0f)
    {
        pHeli->m_fPitchControl = ForwardSpeed;
    }
    else
    {
        pHeli->m_fPitchControl = ToTargetForward * -0.015;
    }
    pHeli->m_fPitchControl = MAX(-0.5f, MIN(pHeli->m_fPitchControl, 0.5f));
}

void CCarCtrl::SteerAIHeliTowardsTargetCoors(CAutomobile *pVeh)
{
    CHeli *pHeli = (CHeli *)pVeh;

    if (pVeh->HeliRequestedOrientation >= 0.0f)
    {
        FlyAIHeliToTarget_FixedOrientation(pHeli, pVeh->HeliRequestedOrientation, pVeh->AutoPilot.TargetCoors, false);
    }
    else
    {
        float FlightDirection = CGeneral::GetATanOfXY(pVeh->AutoPilot.TargetCoors.x - pVeh->GetPosition().x,
                                                      pVeh->AutoPilot.TargetCoors.y - pVeh->GetPosition().y);
        float Distance = CMaths::Sqrt((pVeh->AutoPilot.TargetCoors.x - pVeh->GetPosition().x) *
                                          (pVeh->AutoPilot.TargetCoors.x - pVeh->GetPosition().x) +
                                      (pVeh->AutoPilot.TargetCoors.y - pVeh->GetPosition().y) *
                                          (pVeh->AutoPilot.TargetCoors.y - pVeh->GetPosition().y));

        FlyAIHeliInCertainDirection(pHeli, FlightDirection, Distance, true);
    }
}

void CCarCtrl::GetAIHeliToAttackPlayer(CAutomobile *pVeh)
{
    CHeli *pHeli = (CHeli *)pVeh;

    float FlightDirection = CGeneral::GetATanOfXY(FindPlayerCoors(-1).x - pVeh->GetPosition().x,
                                                  FindPlayerCoors(-1).y - pVeh->GetPosition().y);
    float Distance =
        CMaths::Sqrt((FindPlayerCoors(-1).x - pVeh->GetPosition().x) * (FindPlayerCoors(-1).x - pVeh->GetPosition().x) +
                     (FindPlayerCoors(-1).y - pVeh->GetPosition().y) * (FindPlayerCoors(-1).y - pVeh->GetPosition().y));
    pHeli->m_LowestFlightHeight = FindPlayerCoors(-1).z;
    pVeh->AutoPilot.TargetCoors = FindPlayerCoors(-1);

    // Strafing runs: fly at (and past) the player, turn away once within 15 m and come back once 18 m away
    switch (pVeh->AutoPilot.Mission)
    {
    case CAutoPilot::MISSION_HELI_ATTACK_PLAYER:
        if (Distance < 15.0f)
        {
            pVeh->AutoPilot.Mission = CAutoPilot::MISSION_HELI_ATTACK_PLAYER_FLY_AWAY;
        }
        Distance += 50.0f;
        break;
    case CAutoPilot::MISSION_HELI_ATTACK_PLAYER_FLY_AWAY:
        if (Distance > 18.0f)
        {
            pVeh->AutoPilot.Mission = CAutoPilot::MISSION_HELI_ATTACK_PLAYER;
        }
        FlightDirection += PI;
        break;
    }

    FlyAIHeliInCertainDirection(pHeli, FlightDirection, Distance, false);

    TestWhetherToFirePlaneGuns(pVeh, FindPlayerEntity(-1));

    FireHeliRocketsAtTarget(pVeh, FindPlayerEntity(-1));
}

void CCarCtrl::GetAIHeliToFlyInDirection(CAutomobile *pVeh)
{
    CHeli *pHeli = (CHeli *)pVeh;

    FlyAIHeliInCertainDirection(pHeli, pHeli->m_FlightDirection, 1000.0f, false);
}

void CCarCtrl::SteerAIHeliToFollowEntity(CAutomobile *pVeh)
{
    CHeli *pHeli = (CHeli *)pVeh;

    pVeh->AutoPilot.TargetCoors = pVeh->AutoPilot.pTargetEntity->GetPosition();
    if (pVeh->AutoPilot.AimAheadOfTarget)
    {
        CVector Forw = pVeh->AutoPilot.pTargetEntity->GetMatrix().GetForward();
        Forw.z = 0.0f;
        pVeh->AutoPilot.TargetCoors += Forw * pVeh->AutoPilot.AimAheadOfTarget;
    }

    float FlightDirection = CGeneral::GetATanOfXY(pVeh->AutoPilot.TargetCoors.x - pVeh->GetPosition().x,
                                                  pVeh->AutoPilot.TargetCoors.y - pVeh->GetPosition().y);
    float Distance = CMaths::Sqrt((pVeh->AutoPilot.pTargetEntity->GetPosition().x - pVeh->GetPosition().x) *
                                      (pVeh->AutoPilot.pTargetEntity->GetPosition().x - pVeh->GetPosition().x) +
                                  (pVeh->AutoPilot.pTargetEntity->GetPosition().y - pVeh->GetPosition().y) *
                                      (pVeh->AutoPilot.pTargetEntity->GetPosition().y - pVeh->GetPosition().y));

    pHeli->m_LowestFlightHeight = CMaths::Max(pVeh->AutoPilot.pTargetEntity->GetPosition().z, 6.0f);
    if (Distance > 50.0f)
        pHeli->m_LowestFlightHeight = CMaths::Max(pHeli->m_LowestFlightHeight, 25.0f);

    if (pVeh->HeliRequestedOrientation >= 0.0f)
    {
        FlyAIHeliToTarget_FixedOrientation(pHeli, pVeh->HeliRequestedOrientation,
                                           pVeh->AutoPilot.pTargetEntity->GetPosition(), false);
    }
    else
    {
        FlyAIHeliInCertainDirection(pHeli, FlightDirection, Distance, true);
    }

    // The target notices the heli once it's within 25 m: a car drives off fast, a wandering ped sprints
    if (pVeh->AutoPilot.bWarnTargetEntity)
    {
        float Dist = (pVeh->GetPosition() - pVeh->AutoPilot.pTargetEntity->GetPosition()).Magnitude2D();

        if (Dist < 25.0f)
        {
            if (pVeh->AutoPilot.pTargetEntity->GetIsTypeVehicle())
            {
                CVehicle *pTargetVeh = (CVehicle *)pVeh->AutoPilot.pTargetEntity;
                if (pTargetVeh->GetStatus() == STATUS_SIMPLE || pTargetVeh->GetStatus() == STATUS_PHYSICS)
                {
                    // the line table's order (arm64 keeps it)
                    pTargetVeh->AutoPilot.Mission = CAutoPilot::MISSION_CRUISE;
                    pTargetVeh->AutoPilot.CruiseSpeed = 100;
                    pTargetVeh->AutoPilot.DrivingMode = CAutoPilot::DRIVINGMODE_AVOIDCARS;
                    pTargetVeh->SetStatus(STATUS_PHYSICS);
                }
            }
            else if (pVeh->AutoPilot.pTargetEntity->GetIsTypePed())
            {
                CPed *pPed = (CPed *)pVeh->AutoPilot.pTargetEntity;

                CTask *pTaskActive = pPed->GetPedIntelligence()->GetTaskActive();
                if (pTaskActive && pTaskActive->GetTaskType() == CTaskTypes::TASK_COMPLEX_WANDER)
                {
                    CTaskComplexWander *pTaskWander = (CTaskComplexWander *)pTaskActive;
                    pTaskWander->SetMoveState(PEDMOVE_SPRINT);
                }
            }

            pVeh->AutoPilot.bWarnTargetEntity = false;
        }
    }

    if (pVeh->AutoPilot.bLeaveAfterAWhile && CTimer::GetTimeInMilliseconds() > pVeh->m_TimeOfCreation + 50000)
    {
        pVeh->AutoPilot.bLeaveAfterAWhile = false;
        pVeh->AutoPilot.Mission = CAutoPilot::MISSION_HELI_FLY_AWAY_FROM_PLAYER;
    }

    if (pVeh->AutoPilot.Mission == CAutoPilot::MISSION_HELI_NEWS_BEHAVIOUR && pVeh->m_nHealth < 300.0f)
    {
        pVeh->AutoPilot.Mission = CAutoPilot::MISSION_HELI_FLY_AWAY_FROM_PLAYER;
    }
}

void CCarCtrl::SteerAIHeliAsPoliceHeli(CAutomobile *pVeh)
{
    CHeli *pHeli = (CHeli *)pVeh;

    float FlightDirection =
        CGeneral::GetATanOfXY(pVeh->AutoPilot.pTargetEntity->GetPosition().x - pVeh->GetPosition().x,
                              pVeh->AutoPilot.pTargetEntity->GetPosition().y - pVeh->GetPosition().y);
    float Distance = CMaths::Sqrt((pVeh->AutoPilot.pTargetEntity->GetPosition().x - pVeh->GetPosition().x) *
                                      (pVeh->AutoPilot.pTargetEntity->GetPosition().x - pVeh->GetPosition().x) +
                                  (pVeh->AutoPilot.pTargetEntity->GetPosition().y - pVeh->GetPosition().y) *
                                      (pVeh->AutoPilot.pTargetEntity->GetPosition().y - pVeh->GetPosition().y));

    pHeli->m_LowestFlightHeight = CMaths::Max(pVeh->AutoPilot.pTargetEntity->GetPosition().z, 6.0f);
    if (Distance > 50.0f)
        pHeli->m_LowestFlightHeight = CMaths::Max(pHeli->m_LowestFlightHeight, 25.0f);
    pVeh->AutoPilot.TargetCoors = pVeh->AutoPilot.pTargetEntity->GetPosition();
    FlyAIHeliInCertainDirection(pHeli, FlightDirection, Distance, true);

    if (pVeh->m_nHealth < 230.0f)
    {
        pVeh->AutoPilot.Mission = CAutoPilot::MISSION_HELI_FLY_AWAY_FROM_PLAYER;
    }
}

void CCarCtrl::SteerAIHeliFlyingAwayFromPlayer(CAutomobile *pVeh)
{
    CHeli *pHeli = (CHeli *)pVeh;

    float FlightDirection = CGeneral::GetATanOfXY(FindPlayerCoors(-1).x - pVeh->GetPosition().x,
                                                  FindPlayerCoors(-1).y - pVeh->GetPosition().y);
    FlightDirection += PI;

    FlyAIHeliInCertainDirection(pHeli, FlightDirection, 1000.0f, false);
}

void CCarCtrl::SteerAIHeliToLand(CAutomobile *pVeh)
{
    CHeli *pHeli = (CHeli *)pVeh;

    float FlightDirection = CGeneral::GetATanOfXY(pVeh->AutoPilot.TargetCoors.x - pVeh->GetPosition().x,
                                                  pVeh->AutoPilot.TargetCoors.y - pVeh->GetPosition().y);
    float Distance = CMaths::Sqrt((pVeh->AutoPilot.TargetCoors.x - pVeh->GetPosition().x) *
                                      (pVeh->AutoPilot.TargetCoors.x - pVeh->GetPosition().x) +
                                  (pVeh->AutoPilot.TargetCoors.y - pVeh->GetPosition().y) *
                                      (pVeh->AutoPilot.TargetCoors.y - pVeh->GetPosition().y));

    FlyAIHeliInCertainDirection(pHeli, FlightDirection, Distance, true);

    // hovering over the spot: come down, and cut the controls once a wheel touches the ground
    if (Distance < 10.0f && pVeh->m_vecMoveSpeed.Magnitude2D() < 0.05f)
    {
        pHeli->m_MinHeightAboveTerrain = 0.0f;
        pHeli->m_LowestFlightHeight = 0.0f;

        if (pVeh->m_aWheelRatios[FRONT_LEFT_WHEEL] < BILLS_EXTENSION_LIMIT ||
            pVeh->m_aWheelRatios[REAR_LEFT_WHEEL] < BILLS_EXTENSION_LIMIT ||
            pVeh->m_aWheelRatios[FRONT_RIGHT_WHEEL] < BILLS_EXTENSION_LIMIT ||
            pVeh->m_aWheelRatios[REAR_RIGHT_WHEEL] < BILLS_EXTENSION_LIMIT)
        {
            pHeli->m_fYawControl = 0.0f;
            pHeli->m_fPitchControl = 0.0f;
            pHeli->m_fRollControl = 0.0f;
            pHeli->m_fThrottleControl = 0.0f;
        }
    }
}

void CCarCtrl::SteerAIHeliToKeepEntityInView(CAutomobile *pVeh)
{
    CHeli *pHeli = (CHeli *)pVeh;

    float FlightDirection =
        CGeneral::GetATanOfXY(pVeh->AutoPilot.pTargetEntity->GetPosition().x - pVeh->GetPosition().x,
                              pVeh->AutoPilot.pTargetEntity->GetPosition().y - pVeh->GetPosition().y);
    float Distance = CMaths::Sqrt((pVeh->AutoPilot.pTargetEntity->GetPosition().x - pVeh->GetPosition().x) *
                                      (pVeh->AutoPilot.pTargetEntity->GetPosition().x - pVeh->GetPosition().x) +
                                  (pVeh->AutoPilot.pTargetEntity->GetPosition().y - pVeh->GetPosition().y) *
                                      (pVeh->AutoPilot.pTargetEntity->GetPosition().y - pVeh->GetPosition().y));

    if (Distance > pVeh->AutoPilot.HooverDistFromTarget * 2.0f)
    {
        SteerAIHeliToFollowEntity(pVeh);
        return;
    }

    float DesiredOrientation = FlightDirection + HALFPI;
    float HeliOrientation = CGeneral::GetATanOfXY(pVeh->GetMatrix().GetForward().x, pVeh->GetMatrix().GetForward().y);

    float OrientationDiff = DesiredOrientation - HeliOrientation;

    while (OrientationDiff > PI)
        OrientationDiff -= TWOPI;
    while (OrientationDiff < -PI)
        OrientationDiff += TWOPI;
    pHeli->m_fYawControl = -OrientationDiff;
    pHeli->m_fYawControl = MAX(-1.0f, MIN(pHeli->m_fYawControl, 1.0f));

    pHeli->m_LowestFlightHeight = pVeh->AutoPilot.pTargetEntity->GetPosition().z + 15.0f;
    pVeh->AutoPilot.TargetCoors = pVeh->AutoPilot.pTargetEntity->GetPosition();

    pHeli->m_DesiredHeight = pHeli->m_LowestFlightHeight;
    float PredictedHeight = pVeh->GetPosition().z + pVeh->m_vecMoveSpeed.z * 100.0f;
    float HeightDiff = pHeli->m_DesiredHeight - PredictedHeight;

    pHeli->m_fThrottleControl = HeightDiff / (HeightDiff > 0.0f ? 10.0f : 5.0f) + 0.3f;

    pHeli->m_fThrottleControl += ((CGeneral::GetRandomNumber() & 15) - 7) * HELI_THROTTLE_JITTER;

    float ThrottleExtra = pHeli->m_fThrottleControl - 0.5f;  // unused (no location in the DWARF)

    pHeli->m_fThrottleControl = MAX(0.0f, MIN(pHeli->m_fThrottleControl, 1.0f));

    if (Distance < pVeh->AutoPilot.HooverDistFromTarget * 0.5f)
    {
        pHeli->m_fRollControl = 0.5f;
    }
    else if (Distance > pVeh->AutoPilot.HooverDistFromTarget)
    {
        pHeli->m_fRollControl = -0.5f;
    }
    else
    {
        float SideSpeed = DotProduct(pVeh->m_vecMoveSpeed, pVeh->GetMatrix().GetRight());
        pHeli->m_fRollControl = SideSpeed;
    }

    pHeli->m_fPitchControl = 0.0f;
    if (Distance < pVeh->AutoPilot.HooverDistFromTarget * 1.5f)
    {
        float ForwardSpeed = DotProduct(pVeh->m_vecMoveSpeed, pVeh->GetMatrix().GetForward());
        pHeli->m_fPitchControl = ForwardSpeed;
    }
}

// Four times a second, a rocket from alternate sides at a target within 80 m and 7 m of the line straight ahead
void CCarCtrl::FireHeliRocketsAtTarget(CAutomobile *pVeh, CEntity *pTarget)
{
    if (pVeh->m_SelectedWeapon == SELECTEDWEAPON_NONE || pVeh->m_SelectedWeapon == SELECTEDWEAPON_MISSILES)
    {
        if (CTimer::GetTimeInMilliseconds() / 250 != CTimer::GetPreviousTimeInMilliseconds() / 250)
        {
            if ((pVeh->GetPosition() - pTarget->GetPosition()).Magnitude() < 80.0f)
            {
                CVector T = pVeh->GetPosition() + pVeh->GetMatrix().GetForward();
                if (CCollision::DistToMathematicalLine(&pVeh->GetPosition(), &T, &pTarget->GetPosition()) < 7.0f)
                {
                    bool bLeftRight = (CTimer::GetTimeInMilliseconds() / 250) & 1;

                    CVector Origin = pVeh->GetPosition() + pVeh->GetMatrix().GetForward() * 4.0f;
                    CVector Offset = pVeh->GetMatrix().GetRight() * 1.5f;
                    if (bLeftRight)
                    {
                        Offset = -Offset;
                    }
                    Origin += Offset;

                    CProjectileInfo::AddProjectile(pVeh, WEAPONTYPE_ROCKET, Origin, 1.0f,
                                                   &pVeh->GetMatrix().GetForward(), NULL);
                }
            }
        }
    }
}

void CCarCtrl::RegisterVehicleOfInterest(CVehicle *pVeh)
{
    Int16 C, OldestC;
    UInt32 OldestTime;

    for (C = 0; C < 2; C++)
    {
        if (apCarsToKeep[C] == pVeh)
        {
            aCarsToKeepTime[C] = CTimer::GetTimeInMilliseconds();
            return;
        }
    }

    for (C = 0; C < 2; C++)
    {
        if (apCarsToKeep[C] == NULL)
        {
            apCarsToKeep[C] = pVeh;
            aCarsToKeepTime[C] = CTimer::GetTimeInMilliseconds();
            return;
        }
    }

    OldestTime = 0xffffffff;
    OldestC = 0;
    for (C = 0; C < 2; C++)
    {
        if (aCarsToKeepTime[C] < OldestTime)
        {
            OldestTime = aCarsToKeepTime[C];
            OldestC = C;
        }
    }

    apCarsToKeep[OldestC] = pVeh;
    aCarsToKeepTime[OldestC] = CTimer::GetTimeInMilliseconds();
}

UInt8 CCarCtrl::IsThisVehicleInteresting(CVehicle *pVeh)
{
    Int16 C;

    for (C = 0; C < 2; C++)
    {
        if (apCarsToKeep[C] == pVeh)
            return true;
    }
    return false;
}

void CCarCtrl::RemoveFromInterestingVehicleList(CVehicle *pVeh)
{
    Int16 C;

    for (C = 0; C < 2; C++)
    {
        if (apCarsToKeep[C] == pVeh)
            apCarsToKeep[C] = NULL;
    }
}

void CCarCtrl::ClearInterestingVehicleList()
{
    Int16 C;

    for (C = 0; C < 2; C++)
    {
        apCarsToKeep[C] = NULL;
    }
}

void CCarCtrl::PruneVehiclesOfInterest()
{
    if ((CTimer::m_FrameCounter & 63) == 19)
    {
        if (FindPlayerCoors(-1).z < 950.0f)
        {
            for (Int32 C = 0; C < 2; C++)
            {
                if (apCarsToKeep[C] && CTimer::GetTimeInMilliseconds() > aCarsToKeepTime[C] + CAR_TO_KEEP_TIME_MS)
                {
                    apCarsToKeep[C] = NULL;
                }
            }
        }
    }
}

UInt8 CCarCtrl::IsThisVehicleOnRadar(CVehicle *pVeh, int32 *pColourCode)
{
    if (pVeh->GetIsLawEnforcer())
    {
        *pColourCode = 2;
    }
    else if (pVeh->m_nVehicleFlags.bIsLocked)
    {
        *pColourCode = 3;
    }
    else
    {
        *pColourCode = 1;
    }
    return true;
}

void CCarCtrl::SwitchVehicleToRealPhysics(CVehicle *pVeh)
{
    pVeh->SetStatus(STATUS_PHYSICS);

    pVeh->AutoPilot.TempAction = CAutoPilot::TEMPACT_NONE;

    pVeh->AutoPilot.LastTimeNotStuck = CTimer::GetTimeInMilliseconds() + 2000;
    pVeh->AutoPilot.LastTimeMoving = CTimer::GetTimeInMilliseconds();

    pVeh->m_nNoOfStaticFrames = 0;
}

void CCarCtrl::JoinCarWithRoadSystem(CVehicle *pVehicle)
{
    CNodeAddress ClosestNode, SecondClosestNode, CandidateNode, Buffer;
    Int16 NeighLoop, Neighbours;
    float ClosestDistance, Distance;
    float CarFrontX, CarFrontY;

    pVehicle->AutoPilot.VeryOldNode.SetEmpty();
    pVehicle->AutoPilot.OldNode.SetEmpty();
    pVehicle->AutoPilot.NewNode.SetEmpty();
    pVehicle->AutoPilot.OldLink.SetEmpty();
    pVehicle->AutoPilot.VeryOldLink.SetEmpty();
    pVehicle->AutoPilot.NewLink.SetEmpty();
    pVehicle->AutoPilot.NumPathNodes = 0;

    // Find the closest node and the one connected to it that is closest. Join the car with the road system
    // in between those two.

    ClosestNode = ThePaths.FindNodeClosestToCoorsFavourDirection(pVehicle->GetPosition(), PFGRAPH_CARS,
                                                                 pVehicle->GetMatrix().GetForward().x,
                                                                 pVehicle->GetMatrix().GetForward().y);

    if (ClosestNode.IsEmpty() || !ThePaths.IsRegionLoaded(ClosestNode))
    {
        return;
    }

    ClosestDistance = 999999.9f;
    SecondClosestNode.SetEmpty();
    Neighbours = ThePaths.FindNodePointer(ClosestNode)->NumberAdjNodes;

    for (NeighLoop = 0; NeighLoop < Neighbours; NeighLoop++)
    {
        CandidateNode = ThePaths.pAdjacentNodes[ClosestNode.GetRegion()]
                                               [ThePaths.FindNodePointer(ClosestNode)->IndexAdjacentNodes + NeighLoop];

        if (ThePaths.IsRegionLoaded(CandidateNode))
        {
            Distance = CMaths::Sqrt((ThePaths.FindNodePointer(CandidateNode)->GetCoors().x -
                                     ThePaths.FindNodePointer(ClosestNode)->GetCoors().x) *
                                        (ThePaths.FindNodePointer(CandidateNode)->GetCoors().x -
                                         ThePaths.FindNodePointer(ClosestNode)->GetCoors().x) +
                                    (ThePaths.FindNodePointer(CandidateNode)->GetCoors().y -
                                     ThePaths.FindNodePointer(ClosestNode)->GetCoors().y) *
                                        (ThePaths.FindNodePointer(CandidateNode)->GetCoors().y -
                                         ThePaths.FindNodePointer(ClosestNode)->GetCoors().y));

            if (Distance < ClosestDistance)
            {
                ClosestDistance = Distance;
                SecondClosestNode = CandidateNode;
            }
        }
    }

    if (SecondClosestNode.IsEmpty())
    {
        return;
    }

    CarFrontX = pVehicle->GetMatrix().GetForward().x;
    CarFrontY = pVehicle->GetMatrix().GetForward().y;

    if (CarFrontX == 0.0f && CarFrontY == 0.0f)
    {
        CarFrontX = 1.0f;
    }

    if ((ThePaths.FindNodePointer(ClosestNode)->GetCoors().x -
         ThePaths.FindNodePointer(SecondClosestNode)->GetCoors().x) *
                CarFrontX +
            (ThePaths.FindNodePointer(ClosestNode)->GetCoors().y -
             ThePaths.FindNodePointer(SecondClosestNode)->GetCoors().y) *
                CarFrontY <
        0.0f)
    {
        Buffer = ClosestNode;
        ClosestNode = SecondClosestNode;
        SecondClosestNode = Buffer;
    }

    pVehicle->AutoPilot.VeryOldNode.SetEmpty();
    pVehicle->AutoPilot.OldNode = SecondClosestNode;
    pVehicle->AutoPilot.NewNode = ClosestNode;

    FindLinksToGoWithTheseNodes(pVehicle);

    pVehicle->AutoPilot.OldLane = pVehicle->AutoPilot.NewLane = 0;
}

UInt8 CCarCtrl::JoinCarWithRoadSystemGotoCoors(CVehicle *pVehicle, const CVector &TargetCoors, bool bUseClosestLane,
                                               bool bBoat)
{
    pVehicle->AutoPilot.TargetCoors = TargetCoors;

    ThePaths.DoPathSearch(
        PFGRAPH_CARS, pVehicle->GetPosition(), EmptyNodeAddress, TargetCoors, pVehicle->AutoPilot.aPathNodeList,
        &pVehicle->AutoPilot.NumPathNodes, CAutoPilot::CAR_NUM_PATHNODES_LOOKAHEAD, NULL, 999999.9f, NULL, 999999.9f,
        pVehicle->AutoPilot.bDontGoAgainstTraffic, EmptyNodeAddress, pVehicle->GetModelIndex() == MODEL_VORTEX, bBoat);

    ThePaths.RemoveBadStartNode(pVehicle->GetPosition(), pVehicle->AutoPilot.aPathNodeList,
                                &pVehicle->AutoPilot.NumPathNodes);

    if (pVehicle->AutoPilot.NumPathNodes >= 2)
    {
        pVehicle->AutoPilot.VeryOldNode.SetEmpty();
        pVehicle->AutoPilot.OldNode = pVehicle->AutoPilot.aPathNodeList[0];
        pVehicle->AutoPilot.RemoveOnePathNode();
        pVehicle->AutoPilot.NewNode = pVehicle->AutoPilot.aPathNodeList[0];
        pVehicle->AutoPilot.RemoveOnePathNode();

        FindLinksToGoWithTheseNodes(pVehicle);

        pVehicle->AutoPilot.OldLane = pVehicle->AutoPilot.NewLane = 0;
        return false;
    }
    else
    {
        JoinCarWithRoadSystem(pVehicle);
        pVehicle->AutoPilot.NumPathNodes = 0;
        return true;
    }
}

void CCarCtrl::FindLinksToGoWithTheseNodes(CVehicle *pVehicle)
{
    Int32 RandomLinkIndex;
    CLinkAddress RandomLink;
    Int16 Link;

    if (pVehicle->ForcedRandomSeed)
    {
        CGeneral::SetRandomSeed(pVehicle->ForcedRandomSeed);
    }

    // Find the link between the old node and the new node
    Link = 0;
    while (Link < 12 &&
           ThePaths.pAdjacentNodes[pVehicle->AutoPilot.OldNode.GetRegion()]
                                  [ThePaths.FindNodePointer(pVehicle->AutoPilot.OldNode)->IndexAdjacentNodes + Link] !=
               pVehicle->AutoPilot.NewNode)
    {
        Link++;
    }

    pVehicle->AutoPilot.NewLink =
        ThePaths.pAdjacentLinks[pVehicle->AutoPilot.OldNode.GetRegion()]
                               [ThePaths.FindNodePointer(pVehicle->AutoPilot.OldNode)->IndexAdjacentNodes + Link];
    if (pVehicle->AutoPilot.OldNode < pVehicle->AutoPilot.NewNode)
        pVehicle->AutoPilot.InvertDirNewLink = -1;
    else
        pVehicle->AutoPilot.InvertDirNewLink = 1;

    // Now find a link to come from (the one most in line with the car)
    RandomLinkIndex = -1;

    if (ThePaths.FindNodePointer(pVehicle->AutoPilot.OldNode)->NumberAdjNodes == 1)
    {
        RandomLinkIndex = 0;
        RandomLink = ThePaths.pAdjacentLinks[pVehicle->AutoPilot.OldNode.GetRegion()]
                                            [ThePaths.FindNodePointer(pVehicle->AutoPilot.OldNode)->IndexAdjacentNodes +
                                             RandomLinkIndex];
    }
    else
    {
        float TestDist, BestDist;
        CNodeAddress TestNode;

        BestDist = 999999.9f;
        for (Int32 C = 0; C < ThePaths.FindNodePointer(pVehicle->AutoPilot.OldNode)->NumberAdjNodes; C++)
        {
            TestNode =
                ThePaths.pAdjacentNodes[pVehicle->AutoPilot.OldNode.GetRegion()]
                                       [ThePaths.FindNodePointer(pVehicle->AutoPilot.OldNode)->IndexAdjacentNodes + C];
            if (TestNode != pVehicle->AutoPilot.NewNode && ThePaths.IsRegionLoaded(TestNode))
            {
                CVector T = ThePaths.FindNodePointer(pVehicle->AutoPilot.OldNode)->GetCoors();
                CVector T2 = ThePaths.FindNodePointer(TestNode)->GetCoors();
                TestDist = CCollision::DistToLine(&T, &T2, &pVehicle->GetPosition());

                if (TestDist < BestDist)
                {
                    BestDist = TestDist;
                    RandomLinkIndex = C;
                }
            }
        }

        if (RandomLinkIndex < 0)
            RandomLinkIndex = 0;

        RandomLink = ThePaths.pAdjacentLinks[pVehicle->AutoPilot.OldNode.GetRegion()]
                                            [ThePaths.FindNodePointer(pVehicle->AutoPilot.OldNode)->IndexAdjacentNodes +
                                             RandomLinkIndex];
    }

    pVehicle->AutoPilot.OldLink = RandomLink;

    if (ThePaths.pAdjacentNodes[pVehicle->AutoPilot.OldNode.GetRegion()]
                               [ThePaths.FindNodePointer(pVehicle->AutoPilot.OldNode)->IndexAdjacentNodes +
                                RandomLinkIndex] < pVehicle->AutoPilot.OldNode)
        pVehicle->AutoPilot.InvertDirOldLink = -1;
    else
        pVehicle->AutoPilot.InvertDirOldLink = 1;
}

void CCarCtrl::GenerateEmergencyServicesCar()
{
    float SearchDist;  // set to 30.0f, unused
    CAccident *pAccident;
    CFire *pFire;

    if (!bAllowEmergencyServicesToBeCreated)
        return;

    if (CGangWars::GangWarFightingGoingOn())
        return;

    if (FindPlayerPed(-1)->GetWantedLevel() > WANTED_LEVEL3)
        return;

    if (CGame::currArea != AREA_MAIN_MAP || CTheZones::GetLevelPlayerIsIn() == LEVEL_GENERIC)
        return;

    // Don't create emergency vehicles if there are already too many cars around
    if (NumRandomCars + NumLawEnforcerCars + NumMissionCars + NumParkedCars + NumAmbulancesOnDuty +
            NumFireTrucksOnDuty >
        MaxNumberOfCarsInUse)
        return;

    if (NumAmbulancesOnDuty == 0)
    {
        // Check whether there are any accidents for an ambulance to go to
        if (GetAccidentManager()->ComputeNoOfFreeAccidents() >= 2)
        {
            SearchDist = 30.0f;
            pAccident = GetAccidentManager()->GetNearestFreeAccident(FindPlayerCoors(-1), false);

            if (pAccident)
            {
                // Make sure the ambulance and medic models are streamed in

                if (CStreaming::StreamAmbulanceAndMedic(true) == true)
                {
                    if (CTimer::GetTimeInMilliseconds() > LastTimeAmbulanceCreated + AMBULANCE_CREATION_DELAY_MS)
                    {
                        if (GenerateOneEmergencyServicesCar(CStreaming::GetDefaultAmbulanceModel(),
                                                            pAccident->m_pInjuredPed->GetPosition()))
                        {
                            LastTimeAmbulanceCreated = CTimer::GetTimeInMilliseconds();
                        }
                    }
                }
            }
        }
        else
        {
            CStreaming::StreamAmbulanceAndMedic(false);
        }
    }

    if (NumFireTrucksOnDuty == 0)
    {
        // Check whether there are any fires for a fire engine to go to
        if (gFireManager.GetNumOfNonScriptFires() >= FIRES_FOR_FIRE_TRUCK)
        {
            pFire = gFireManager.FindNearestFire(FindPlayerCoors(-1), true, true);
            if (pFire)
            {
                if (CStreaming::StreamFireEngineAndFireman(true) == true)
                {
                    if (CTimer::GetTimeInMilliseconds() > LastTimeFireTruckCreated + FIRE_TRUCK_CREATION_DELAY_MS)
                    {
                        if (GenerateOneEmergencyServicesCar(CStreaming::GetDefaultFireEngineModel(),
                                                            pFire->m_vLocation))
                        {
                            LastTimeFireTruckCreated = CTimer::GetTimeInMilliseconds();
                        }
                    }
                }
            }
        }
        else
        {
            CStreaming::StreamFireEngineAndFireman(false);
        }
    }
}

CAutomobile *CCarCtrl::GenerateOneEmergencyServicesCar(UInt32 ModelIndex, CVector TargetCoors)
{
    CEntity *TestEntity;
    CColPoint TestColPoint;
    float Fraction, Length, ClosestZ;
    CVector SetCoors, Dir, Diff, ResultSpeed, TempVec, RelSpeed, RelCoors;
    CAutomobile *pNewCar;
    CNodeAddress FromNode, ToNode;
    CPlayerInfo *pPlayer;
    CVector PlayerPos;
    Int16 Tries, Num;
    bool bFoundOne;

    PlayerPos = FindPlayerCentreOfWorld(CWorld::PlayerInFocus);

    // Try to find a suitable position for the car
    Tries = 0;
    bFoundOne = false;

    while (!bFoundOne && Tries < 5)
    {
        if (GenerateCarCreationCoors2(PlayerPos, 0.707f, 0.707f, -1.0f, true, 160.0f, 160.0f, &SetCoors, &FromNode,
                                      &ToNode, &Fraction, false, false) == true)
        {
            // Make sure we're not on water
            if (!ThePaths.FindNodePointer(FromNode)->WaterNode)
            {
                CWorld::FindObjectsKindaColliding(SetCoors, 10.0f, true, &Num, 2, NULL, false, true, true, false,
                                                  false);
                if (Num == 0)
                    bFoundOne = true;
            }
        }

        Tries++;
    }

    // original bug: a place found on the fifth try is dropped (Tries is 5 then too)
    if (Tries < 5)
    {
        pNewCar = new CAutomobile(ModelIndex, RANDOM_VEHICLE, true);

        pNewCar->SetPosition(SetCoors);

        Diff = TargetCoors - SetCoors;
        Length = CMaths::Sqrt(Diff.x * Diff.x + Diff.y * Diff.y);
        if (Length == 0.0f)
        {
            Diff.x = 1.0f;
        }
        else
        {
            Diff.x /= Length;
            Diff.y /= Length;
        }

        pNewCar->GetMatrix().GetForward().x = Diff.x;
        pNewCar->GetMatrix().GetForward().y = Diff.y;
        pNewCar->GetMatrix().GetForward().z = 0.0f;
        pNewCar->GetMatrix().GetRight().x = Diff.y;
        pNewCar->GetMatrix().GetRight().y = -Diff.x;
        pNewCar->GetMatrix().GetRight().z = 0.0f;
        pNewCar->GetMatrix().GetUp().x = 0.0f;
        pNewCar->GetMatrix().GetUp().y = 0.0f;
        pNewCar->GetMatrix().GetUp().z = 1.0f;

        // Find the height of the road at this point
        SetCoors.z = ThePaths.FindNodePointer(FromNode)->GetCoors().z * (1.0f - Fraction) +
                     Fraction * ThePaths.FindNodePointer(ToNode)->GetCoors().z;

        ClosestZ = NO_GROUND_Z;
        if (CWorld::ProcessVerticalLine(SetCoors, GROUND_PROBE_DIST, TestColPoint, TestEntity, true, false, false,
                                        false, true, false, NULL))
            ClosestZ = TestColPoint.GetPosition().z;

        if (CWorld::ProcessVerticalLine(SetCoors, -GROUND_PROBE_DIST, TestColPoint, TestEntity, true, false, false,
                                        false, true, false, NULL) == true)
        {
            if (ABS(TestColPoint.GetPosition().z - SetCoors.z) < ABS(ClosestZ - SetCoors.z))
                ClosestZ = TestColPoint.GetPosition().z;
        }

        if (ClosestZ == NO_GROUND_Z)
        {
            delete pNewCar;
            return NULL;
        }

        SetCoors.z = ClosestZ + pNewCar->GetDistanceFromCentreOfMassToBaseOfModel();
        pNewCar->SetPosition(SetCoors);
        pNewCar->SetMoveSpeed(CVector(0.0f, 0.0f, 0.0f));

        pNewCar->PlaceOnRoadProperly();

        CWorld::Add(pNewCar);

        switch (ModelIndex)
        {
        case MODEL_AMBULAN:
            pNewCar->m_nVehicleFlags.bIsAmbulanceOnDuty = true;
            NumAmbulancesOnDuty++;
            CCarAI::AddAmbulanceOccupants(pNewCar);
            pNewCar->m_nVehicleFlags.bSirenOrAlarm = true;
            break;
        case MODEL_FIRETRUK:
            pNewCar->m_nVehicleFlags.bIsFireTruckOnDuty = true;
            NumFireTrucksOnDuty++;
            CCarAI::AddFiretruckOccupants(pNewCar);
            pNewCar->m_nVehicleFlags.bSirenOrAlarm = true;
            break;
        case MODEL_ENFORCER:
        case MODEL_COPBIKE:
        case MODEL_COPCARLA:
        case MODEL_COPCARSF:
        case MODEL_COPCARVG:
        case MODEL_COPCARRU:
            CCarAI::AddPoliceCarOccupants(pNewCar, false);
            pNewCar->m_nVehicleFlags.bSirenOrAlarm = true;
            break;
        }

        return pNewCar;
    }
    return NULL;
}

bool CCarCtrl::ScriptGenerateOneEmergencyServicesCar(UInt32 ModelIndex, CVector TargetCoors)
{
    CAutomobile *pNewCar;

    if (CStreaming::HasModelLoaded(ModelIndex))
    {
        pNewCar = GenerateOneEmergencyServicesCar(ModelIndex, TargetCoors);

        if (pNewCar)
        {
            pNewCar->AutoPilot.TargetCoors = TargetCoors;
            if (JoinCarWithRoadSystemGotoCoors(pNewCar, TargetCoors, false, false))
                pNewCar->AutoPilot.Mission = CAutoPilot::MISSION_GOTOCOORDINATES_STRAIGHTLINE;
            else
                pNewCar->AutoPilot.Mission = CAutoPilot::MISSION_GOTOCOORDINATES;
            return true;
        }
    }
    return false;
}

// AddOrSub 0 counts the car in, anything else counts it out
void CCarCtrl::UpdateCarCount(CVehicle *pVeh, UInt8 AddOrSub)
{
    if (AddOrSub == 0)
    {
        switch (pVeh->GetVehicleCreatedBy())
        {
        case RANDOM_VEHICLE:
        {
            if (pVeh->GetIsLawEnforcer())
            {
                NumLawEnforcerCars++;
            }
            NumRandomCars++;
            break;
        }
        case MISSION_VEHICLE:
        {
            if (pVeh->GetIsLawEnforcer())
            {
                pVeh->m_nVehicleFlags.bIsLawEnforcer = false;
                NumLawEnforcerCars--;
            }
            NumMissionCars++;
            break;
        }
        case PARKED_VEHICLE:
        {
            NumParkedCars++;
            break;
        }
        case PERMANENT_VEHICLE:
        {
            NumPermanentVehicles++;
            break;
        }
        default:
            break;
        }
    }
    else
    {
        switch (pVeh->GetVehicleCreatedBy())
        {
        case RANDOM_VEHICLE:
        {
            if (pVeh->GetIsLawEnforcer())
            {
                NumLawEnforcerCars--;
                if (NumLawEnforcerCars < 0)
                    NumLawEnforcerCars = 0;
            }
            NumRandomCars--;
            if (NumRandomCars < 0)
                NumRandomCars = 0;
            break;
        }
        case MISSION_VEHICLE:
        {
            NumMissionCars--;
            if (NumMissionCars < 0)
                NumMissionCars = 0;
            break;
        }
        case PARKED_VEHICLE:
        {
            NumParkedCars--;
            if (NumParkedCars < 0)
                NumParkedCars = 0;
            break;
        }
        case PERMANENT_VEHICLE:
        {
            NumPermanentVehicles--;
            if (NumPermanentVehicles < 0)
                NumPermanentVehicles = 0;
            break;
        }
        }
    }
}

bool CCarCtrl::ThisRoadObjectCouldMove(UInt32 ModelIndex)
{
    return false;
}

bool CCarCtrl::MapCouldMoveInThisArea(float TestX, float TestY)
{
    return false;
}

bool CCarCtrl::BoatWithTallMast(UInt32 MI)
{
    switch (MI)
    {
    case MODEL_TROPIC:
    case MODEL_MARQUIS:
        return true;
    }
    return false;
}

void CCarCtrl::ReconsiderRoute(CVehicle *pVeh)
{
    // Only do this every now and then
    if ((CTimer::GetTimeInMilliseconds() + pVeh->RandomSeed) / 2000 ==
        (CTimer::GetPreviousTimeInMilliseconds() + pVeh->RandomSeed) / 2000)
        return;

    switch (pVeh->AutoPilot.Mission)
    {
    case CAutoPilot::MISSION_RAMPLAYER_FARAWAY:
    case CAutoPilot::MISSION_BLOCKPLAYER_FARAWAY:
    case CAutoPilot::MISSION_GOTOCOORDINATES:
    case CAutoPilot::MISSION_RAMCAR_FARAWAY:
    case CAutoPilot::MISSION_BLOCKCAR_FARAWAY:
    case CAutoPilot::MISSION_APPROACHPLAYER_FARAWAY:
    case CAutoPilot::MISSION_FOLLOWCAR_FARAWAY:
    case CAutoPilot::MISSION_KILLPED_FARAWAY:
    case CAutoPilot::MISSION_DO_DRIVEBY_FARAWAY:
    {
        CNodeAddress BestOldNode, BestNewNode;

        FindNodesThisCarIsNearestTo(pVeh, BestOldNode, BestNewNode);
        if (BestOldNode.IsEmpty())
            return;

        if ((pVeh->AutoPilot.OldNode == BestOldNode && pVeh->AutoPilot.NewNode == BestNewNode) ||
            (pVeh->AutoPilot.OldNode == BestNewNode && pVeh->AutoPilot.NewNode == BestOldNode) ||
            (pVeh->AutoPilot.VeryOldNode == BestOldNode && pVeh->AutoPilot.OldNode == BestNewNode) ||
            (pVeh->AutoPilot.VeryOldNode == BestNewNode && pVeh->AutoPilot.OldNode == BestOldNode) ||
            pVeh->AutoPilot.OldNode == BestNewNode || pVeh->AutoPilot.VeryOldNode == BestNewNode)
        {
            pVeh->AutoPilot.NumTimesWantingToChangeNodes = 0;
        }
        else
        {
            // The car seems to be on a different bit of road. Do a new path search from here.
            pVeh->AutoPilot.NumTimesWantingToChangeNodes++;

            if (pVeh->AutoPilot.NumTimesWantingToChangeNodes >= 5)
            {
                CVector TargetCoors;

                switch (pVeh->AutoPilot.Mission)
                {
                case CAutoPilot::MISSION_RAMPLAYER_FARAWAY:
                case CAutoPilot::MISSION_BLOCKPLAYER_FARAWAY:
                case CAutoPilot::MISSION_APPROACHPLAYER_FARAWAY:
                    TargetCoors = FindPlayerCoors(-1);
                    break;
                case CAutoPilot::MISSION_GOTOCOORDINATES:
                    TargetCoors = pVeh->AutoPilot.TargetCoors;
                    break;
                case CAutoPilot::MISSION_RAMCAR_FARAWAY:
                case CAutoPilot::MISSION_BLOCKCAR_FARAWAY:
                case CAutoPilot::MISSION_FOLLOWCAR_FARAWAY:
                case CAutoPilot::MISSION_KILLPED_FARAWAY:
                case CAutoPilot::MISSION_DO_DRIVEBY_FARAWAY:
                    TargetCoors = pVeh->AutoPilot.pTargetEntity->GetPosition();
                    break;
                }

                Int16 Temp;
                float Dist;

                ThePaths.DoPathSearch(PFGRAPH_CARS, pVeh->GetPosition(), BestNewNode, TargetCoors, NULL, &Temp, 0,
                                      &Dist, 999999.9f, NULL, 999999.9f, pVeh->AutoPilot.bDontGoAgainstTraffic,
                                      pVeh->AutoPilot.OldNode, pVeh->GetModelIndex() == MODEL_VORTEX, false);

                if (Dist < 90000.0f && Temp >= 2)
                {
                    pVeh->AutoPilot.OldNode = BestOldNode;
                    pVeh->AutoPilot.NewNode = BestNewNode;
                    FindLinksToGoWithTheseNodes(pVeh);

                    ThePaths.DoPathSearch(PFGRAPH_CARS, pVeh->GetPosition(), BestNewNode, TargetCoors,
                                          pVeh->AutoPilot.aPathNodeList, &pVeh->AutoPilot.NumPathNodes,
                                          CAutoPilot::CAR_NUM_PATHNODES_LOOKAHEAD, NULL, 999999.9f, NULL, 999999.9f,
                                          pVeh->AutoPilot.bDontGoAgainstTraffic, pVeh->AutoPilot.OldNode,
                                          pVeh->GetModelIndex() == MODEL_VORTEX, false);

                    pVeh->AutoPilot.RemoveOnePathNode();
                }
                pVeh->AutoPilot.NumTimesWantingToChangeNodes = 0;
            }
        }
        break;
    }
    default:
        pVeh->AutoPilot.NumTimesWantingToChangeNodes = 0;
        break;
    }
}

// The two ends of the link nearest the car (from the nodes within 150 m), heights counting three times and links that
// point away from the car's heading further away; BestOldNode stays empty when there's none
void CCarCtrl::FindNodesThisCarIsNearestTo(CVehicle *pVeh, CNodeAddress &BestOldNode, CNodeAddress &BestNewNode)
{
    float ClosestDist = 99999.9f;
    CNodeAddress BestNode1, BestNode2;

    // Find the regions we have to search
    Int32 CenterRegionX = ThePaths.FindXRegionForCoors(pVeh->GetPosition().x);
    Int32 CenterRegionY = ThePaths.FindYRegionForCoors(pVeh->GetPosition().y);

    float CoorsWithinRegionX = pVeh->GetPosition().x - ThePaths.FindXCoorsForRegion(CenterRegionX);
    float CoorsWithinRegionY = pVeh->GetPosition().y - ThePaths.FindYCoorsForRegion(CenterRegionY);

    // and the neighbouring regions when the car is within 200 m of their side (a region is 750 m across)
    Int32 RegionMinX = CenterRegionX;
    Int32 RegionMaxX = CenterRegionX;
    Int32 RegionMinY = CenterRegionY;
    Int32 RegionMaxY = CenterRegionY;

    if (CoorsWithinRegionX < 200.0f)
    {
        RegionMinX--;
    }
    if (CoorsWithinRegionY < 200.0f)
    {
        RegionMinY--;
    }
    if (CoorsWithinRegionX > 550.0f)
    {
        RegionMaxX++;
    }
    if (CoorsWithinRegionY > 550.0f)
    {
        RegionMaxY++;
    }

    if (RegionMinX < 0)
        RegionMinX = 0;
    if (RegionMinY < 0)
        RegionMinY = 0;
    if (RegionMaxX > NUM_PATH_MAP_AREA_X - 1)
        RegionMaxX = NUM_PATH_MAP_AREA_X - 1;
    if (RegionMaxY > NUM_PATH_MAP_AREA_Y - 1)
        RegionMaxY = NUM_PATH_MAP_AREA_Y - 1;

    for (Int32 RegionX = RegionMinX; RegionX <= RegionMaxX; RegionX++)
    {
        for (Int32 RegionY = RegionMinY; RegionY <= RegionMaxY; RegionY++)
        {
            Int32 Region = RegionX + RegionY * NUM_PATH_MAP_AREA_X;

            if (ThePaths.pNodes[Region])
            {
                for (Int32 Node = 0; Node < ThePaths.NumNodesCarNodes[Region]; Node++)
                {
                    CPathNode *pNode1 = &ThePaths.pNodes[Region][Node];

                    if ((pNode1->GetCoors() - pVeh->GetPosition()).Magnitude() < 150.0f)
                    {
                        Int32 NumNeighbours = pNode1->NumberAdjNodes;

                        for (Int32 Neighbour = 0; Neighbour < NumNeighbours; Neighbour++)
                        {
                            CNodeAddress Node2 =
                                ThePaths.pAdjacentNodes[Region][pNode1->IndexAdjacentNodes + Neighbour];

                            if (ThePaths.IsRegionLoaded(Node2))
                            {
                                CPathNode *pNode2 = ThePaths.FindNodePointer(Node2);

                                CVector CoorsNode1 = pNode1->GetCoors();
                                CVector CoorsNode2 = pNode2->GetCoors();
                                CVector CoorsPoint = pVeh->GetPosition();

                                CoorsNode1.z *= 3.0f;
                                CoorsNode2.z *= 3.0f;
                                CoorsPoint.z *= 3.0f;

                                float Dist = CCollision::DistToLine(&CoorsNode1, &CoorsNode2, &CoorsPoint);

                                // Take the direction of the car into account
                                CVector LineDir = pNode2->GetCoors() - pNode1->GetCoors();
                                LineDir.Normalise();
                                float DotPr = DotProduct(LineDir, pVeh->GetMatrix().GetForward());
                                Dist += (1.0f - DotPr) * 5.0f;

                                if (Dist < ClosestDist)
                                {
                                    ClosestDist = Dist;
                                    BestNode1.Set(Region, Node);
                                    BestNode2 = Node2;
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    BestOldNode = BestNode1;
    BestNewNode = BestNode2;
}

bool CCarCtrl::IsAnyoneParking()
{
    CVehiclePool &pool = CPools::GetVehiclePool();
    CVehicle *pVehicle;
    int32 i = pool.GetSize();

    while (i--)
    {
        pVehicle = pool.GetSlot(i);
        if (pVehicle)
        {
            if (pVehicle->AutoPilot.Mission == CAutoPilot::MISSION_PARK_PERPENDICULAR ||
                pVehicle->AutoPilot.Mission == CAutoPilot::MISSION_PARK_PARALLEL ||
                pVehicle->AutoPilot.Mission == CAutoPilot::MISSION_PARK_PERPENDICULAR_2 ||
                pVehicle->AutoPilot.Mission == CAutoPilot::MISSION_PARK_PARALLEL_2)
            {
                return true;
            }
        }
    }
    return false;
}

bool CCarCtrl::CreatePoliceChase(CVehicle *pLeader, Int32 CarRating, CNodeAddress FromNode)
{
    int32 CarModel;
    CVehicle *pNewCopCar;
    CVector copPos;
    float ClosestZ;
    CColPoint TestColPoint;
    CEntity *pTestEntity;
    Int16 Num;
    float boundRadius;

    // Gang cars get chased less often
    if (!(CarRating >= CARRATING_GANG1 && CarRating <= CARRATING_GANG10) && CPopCycle::m_NumGangs_Cars != 0.0f &&
        CGeneral::GetRandomNumberInRange(0, 4) != 0)
        return false;

    CarModel = ChoosePoliceCarModel(true);

    if (CarModel < 0 || !CStreaming::HasModelLoaded(CarModel))
        return false;

    pNewCopCar = GetNewVehicleDependingOnCarModel(CarModel, RANDOM_VEHICLE);

    if (!pNewCopCar)
        return false;

    copPos = ThePaths.FindNodePointer(FromNode)->GetCoors();

    // Find the height of the road at this point
    ClosestZ = NO_GROUND_Z;
    if (CWorld::ProcessVerticalLine(copPos, GROUND_PROBE_DIST, TestColPoint, pTestEntity, true, false, false, false,
                                    true, false, NULL))
    {
        ClosestZ = TestColPoint.GetPosition().z;
    }
    if (CWorld::ProcessVerticalLine(copPos, -GROUND_PROBE_DIST, TestColPoint, pTestEntity, true, false, false, false,
                                    true, false, NULL) == true)
    {
        if (ABS(TestColPoint.GetPosition().z - copPos.z) < ABS(ClosestZ - copPos.z))
            ClosestZ = TestColPoint.GetPosition().z;
    }

    if (ClosestZ > NO_GROUND_Z)
    {
        delete pNewCopCar;
        return false;
    }

    copPos.z = ClosestZ + pNewCopCar->GetHeightAboveRoad();

    boundRadius = CModelInfo::GetColModel(pNewCopCar->GetModelIndex()).GetBoundRadius();

    // Don't create the cop car where the player can see it or where it would collide with something
    if (!pLeader->GetIsOnScreen() && TheCamera.IsSphereVisible(copPos, boundRadius) == true)
        Num = 1;
    else
        CWorld::FindObjectsKindaColliding(copPos, boundRadius, true, &Num, 2, NULL, false, true, true, false, false);

    if (Num == 0)
    {
        // The leader becomes a mad driver
        pLeader->SetStatus(STATUS_PHYSICS);
        pLeader->AutoPilot.DrivingMode = CAutoPilot::DRIVINGMODE_AVOIDCARS;
        pLeader->AutoPilot.CruiseSpeed += 10;
        pLeader->m_nVehicleFlags.bMadDriver = true;

        pLeader->SetMoveSpeed(pLeader->GetForward() * pLeader->AutoPilot.CruiseSpeed * 0.02f);

        SetUpDriverAndPassengersForVehicle(pLeader, CarRating, 2, true, true, 99);

        pNewCopCar->GetMatrix() = pLeader->GetMatrix();
        pNewCopCar->SetPosition(copPos);
        pNewCopCar->SetMoveSpeed(pLeader->m_vecMoveSpeed);
        pNewCopCar->SetStatus(STATUS_PHYSICS);

        pNewCopCar->m_nVehicleFlags.bCreatedAsPoliceVehicle = true;
        pNewCopCar->ChangeLawEnforcerState(true);

        CWorld::Add(pNewCopCar);

        if (pNewCopCar->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
            ((CBike *)pNewCopCar)->PlaceOnRoadProperly();
        else
            ((CAutomobile *)pNewCopCar)->PlaceOnRoadProperly();

        CCarAI::AddPoliceCarOccupants(pNewCopCar, true);

        // The cops are after the leader and his passengers
        pLeader->pDriver->m_nPedFlags.bWantedByPolice = true;

        for (int32 i = 0; i < pLeader->m_nMaxPassengers; i++)
        {
            if (pLeader->pPassengers[i])
                pLeader->pPassengers[i]->m_nPedFlags.bWantedByPolice = true;
        }

        pNewCopCar->pDriver->GetPedIntelligence()->AddTaskDefault(
            new CTaskComplexCarDriveWander(pNewCopCar, CAutoPilot::DRIVINGMODE_STOPFORCARS, 10.0f), false);

        CEventAcquaintancePedHate eventHate(pLeader->pDriver);
        eventHate.SetResponseTaskType(CTaskTypes::TASK_COMPLEX_KILL_CRIMINAL);

        pNewCopCar->pDriver->GetPedIntelligence()->AddEvent(eventHate, false);

        pNewCopCar->ExtendedRemovalRange = 255;
        pNewCopCar->m_nVehicleFlags.bNeverUseSmallerRemovalRange = true;

        return true;
    }

    delete pNewCopCar;
    return false;
}

// `pLeader->GetMatrix()` (not `*pLeader->m_pMat`): the inline's `this` (pLeader, an argument) has no use left in its
// block, so its dbg.value dangles until the GetStatus load reads pLeader again, which emits it between the vehicle type
// test's cmp #0 and beq (no cbz); as in CreatePoliceChase's copy of the leader's matrix.
bool CCarCtrl::CreateConvoy(CVehicle *pLeader, Int32 CarRating)
{
    int32 numVehiclesInConvoy;
    int32 veh;
    CVehicle *pNewConvoyMember;
    CVector newPos;
    float ClosestZ;
    CColPoint TestColPoint;
    CEntity *pTestEntity;
    CEntity *pLastVehicleInConvoy = pLeader;
    Int16 Num;
    bool bManagedToCreateConvoy = false;

    int32 rand = CGeneral::GetRandomNumberInRange(0, 100);

    // Two or three cars follow the leader
    numVehiclesInConvoy = rand <= 50 ? 2 : 3;

    // Space the cars out by the leader's size
    float radiusOfLeader = CModelInfo::GetColModel(pLeader->GetModelIndex()).GetBoundRadius();
    pLeader->ForcedRandomSeed = pLeader->RandomSeed;

    for (veh = 0; veh < numVehiclesInConvoy; veh++)
    {
        pNewConvoyMember = GetNewVehicleDependingOnCarModel(pLeader->GetModelIndex(), RANDOM_VEHICLE);

        if (pNewConvoyMember)
        {
            newPos = pLeader->GetPosition() -
                     pLeader->m_pMat->GetForward() * (float)(veh + 1) * (radiusOfLeader * 2.0f + 2.5f);

            // Find the height of the road at this point
            ClosestZ = NO_GROUND_Z;
            if (CWorld::ProcessVerticalLine(newPos, GROUND_PROBE_DIST, TestColPoint, pTestEntity, true, false, false,
                                            false, true, false, NULL))
            {
                ClosestZ = TestColPoint.GetPosition().z;
            }
            if (CWorld::ProcessVerticalLine(newPos, -GROUND_PROBE_DIST, TestColPoint, pTestEntity, true, false, false,
                                            false, true, false, NULL) == true)
            {
                if (ABS(TestColPoint.GetPosition().z - newPos.z) < ABS(ClosestZ - newPos.z))
                    ClosestZ = TestColPoint.GetPosition().z;
            }

            // original bug: ClosestZ is never above its 1.0e9f start (GenerateOneRandomCar tests `== 1.0e9f`), so a car
            // with no ground under it isn't deleted but put 1.0e9f up
            if (ClosestZ > NO_GROUND_Z)
            {
                delete pNewConvoyMember;
            }
            else
            {
                newPos.z = ClosestZ + pNewConvoyMember->GetHeightAboveRoad();

                CWorld::FindObjectsKindaColliding(newPos, radiusOfLeader, true, &Num, 2, NULL, false, true, true, false,
                                                  false);

                if (Num == 0)
                {
                    if (!bManagedToCreateConvoy)
                    {
                        pLeader->SetStatus(STATUS_PHYSICS);
                        pLeader->AutoPilot.DrivingMode = CAutoPilot::DRIVINGMODE_AVOIDCARS;

                        // Get the leader going
                        pLeader->SetMoveSpeed(pLeader->GetForward() * pLeader->AutoPilot.CruiseSpeed * 0.02f);
                    }

                    pNewConvoyMember->GetMatrix() = pLeader->GetMatrix();
                    pNewConvoyMember->SetPosition(newPos);
                    pNewConvoyMember->SetMoveSpeed(pLeader->m_vecMoveSpeed);
                    pNewConvoyMember->SetStatus(pLeader->GetStatus());
                    pNewConvoyMember->m_nVehicleFlags.bPartOfConvoy = true;

                    CWorld::Add(pNewConvoyMember);

                    if (pNewConvoyMember->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
                        ((CBike *)pNewConvoyMember)->PlaceOnRoadProperly();
                    else if (pNewConvoyMember->GetBaseVehicleType() == VEHICLE_TYPE_CAR)
                        ((CAutomobile *)pNewConvoyMember)->PlaceOnRoadProperly();

                    SetUpDriverAndPassengersForVehicle(pNewConvoyMember, CarRating, 0, true, false, 99);

                    pNewConvoyMember->pDriver->GetPedIntelligence()->AddTaskDefault(
                        new CTaskComplexCarDriveWander(pNewConvoyMember, CAutoPilot::DRIVINGMODE_STOPFORCARS, 10.0f),
                        false);

                    // Follow the car in front
                    pNewConvoyMember->AutoPilot.CruiseSpeed = pLeader->AutoPilot.CruiseSpeed;

                    // Slightly slower than the leader so the cars don't bunch up
                    pNewConvoyMember->AutoPilot.ActualSpeed = pLeader->AutoPilot.ActualSpeed - veh;
                    if (pNewConvoyMember->AutoPilot.ActualSpeed < 0.0f)
                        pNewConvoyMember->AutoPilot.ActualSpeed = 0.0f;

                    pNewConvoyMember->AutoPilot.DrivingMode = pLeader->AutoPilot.DrivingMode;

                    pNewConvoyMember->AutoPilot.Mission = pLeader->AutoPilot.Mission;
                    pNewConvoyMember->RandomSeed = pLeader->RandomSeed;
                    pNewConvoyMember->ForcedRandomSeed = pLeader->ForcedRandomSeed;
                    pNewConvoyMember->AutoPilot.pTargetEntity = pLastVehicleInConvoy;
                    REGREF(pLastVehicleInConvoy, &pNewConvoyMember->AutoPilot.pTargetEntity);

                    pLastVehicleInConvoy = pNewConvoyMember;
                    bManagedToCreateConvoy = true;
                }
                else
                {
                    delete pNewConvoyMember;
                }
            }
        }
    }

    return bManagedToCreateConvoy;
}

bool CCarCtrl::IsPoliceVehicleInPursuit(Int32 Range)
{
    CVehiclePool &pool = CPools::GetVehiclePool();
    CVehicle *pVehicle;
    int32 i = pool.GetSize();

    while (i--)
    {
        pVehicle = pool.GetSlot(i);
        if (pVehicle && pVehicle->GetIsLawEnforcer())
        {
            switch (pVehicle->AutoPilot.Mission)
            {
            case CAutoPilot::MISSION_RAMPLAYER_FARAWAY:
            case CAutoPilot::MISSION_RAMPLAYER_CLOSE:
            case CAutoPilot::MISSION_BLOCKPLAYER_FARAWAY:
            case CAutoPilot::MISSION_BLOCKPLAYER_CLOSE:
            case CAutoPilot::MISSION_BLOCKPLAYER_HANDBRAKESTOP:
            case CAutoPilot::MISSION_BOAT_ATTACKPLAYER:
            case CAutoPilot::MISSION_HELI_ATTACK_PLAYER:
            case CAutoPilot::MISSION_BLOCKPLAYER_FORWARDANDBACK:
            case CAutoPilot::MISSION_PLANE_ATTACK_PLAYER:
            case CAutoPilot::MISSION_HELI_POLICE_BEHAVIOUR:
            case CAutoPilot::MISSION_APPROACHPLAYER_FARAWAY:
            case CAutoPilot::MISSION_APPROACHPLAYER_CLOSE:
            case CAutoPilot::MISSION_PLANE_ATTACK_PLAYER_POLICE:
            case CAutoPilot::MISSION_BOAT_CIRCLEPLAYER:
                if ((FindPlayerCoors(-1) - pVehicle->GetPosition()).Magnitude() <= Range)
                    return true;
                break;
            }
        }
    }
    return false;
}

// The cruise speed multiplier for the path node's speed (its 2-bit Speed: 0, 1 or 2, 1 the normal one; -1 for the
// drive-throughs, PickNextNodeAccordingStrategy)
float CCarCtrl::FindSpeedMultiplierWithSpeedFromNodes(Int8 SpeedFromNodes)
{
    float ReturnVal;

    switch (SpeedFromNodes)
    {
    case -1:
        ReturnVal = 0.5f;
        break;
    case 0:
        ReturnVal = 0.65f;
        break;
    case 2:
        ReturnVal = 2.3f;
        break;
    default:
        ReturnVal = 1.0f;
        break;
    }
    return ReturnVal;
}
