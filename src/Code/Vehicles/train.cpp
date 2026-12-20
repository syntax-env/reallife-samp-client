// All 53 of the unit's functions match. Notes from the DWARF and the line table: ProcessControl's passenger test
// sits in the non-engine branch (line 1124's columns fit `if(` three tabs deep) and tests m_nModelIndex before
// bMissionTrain (the only order that gives the original's separate bit test); CurrentDist is reloaded before the front
// loop (the original's 1254 test uses the recomputed length); GetLightingFromCollision returns from inside its hit
// branch (the inlined copies then PRE the day/night balance load as the original does).
#include "train.h"
#include "handlingMgr.h"
#include "Heli.h"
#include "Planes.h"
#include "../Audio/PC/GameAudioEvents.h"
#include "../Renderer/HierarchyIds.h"
#include "../Collision/ColPoint.h"
#include "../Collision/ColTriangle.h"
#include "../Core/Debug.h"
#include "../Core/General.h"
#include "../Core/Timer.h"
#include "../Core/World.h"
#include "../Core/fileMgr.h"
#include "../Maths/Maths.h"
#include "../ModelInfo/ClumpModelInfo.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Core/ModelIndices.h"
#include "../Core/Pools.h"
#include "../Core/Stats.h"
#include "../Core/player.h"
#include "../Core/zones.h"
#include "../Control/gamelogic.h"
#include "../Pipes/MBR/CustomBuildingDNPipeline.h"
#include "../Renderer/Streaming.h"
#include "../Renderer/weather.h"
#include "../Renderer/zonecull.h"
#include "../Core/Camera.h"
#include "../Core/Pad.h"
#include "../Control/carctrl.h"
#include "Floater.h"
#include "../Event/EventGroup.h"
#include "../Event/Events.h"
#include "../Peds/Ped.h"
#include "../Peds/PlayerPed.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/population.h"
#include "../Task/TaskBasic.h"
#include "../Task/TaskCar.h"
#include "../Task/TaskCarUtils.h"
#include "../Task/TaskSeekEntity.h"
#include "../Peds/PedGroup.h"
#include "../Peds/PedType.h"
#include "../Peds/copped.h"
#include "../Task/TaskTypes.h"
#include <stdio.h>
#include <string.h>
#include "../Core/ModelIds.h"

// names ours, not the original's (unconfirmed)
#define NUM_TRAIN_STATIONS 6
#define TRACK_NODE_DEFAULT_LIGHTING 72  // a track node's lighting when no ground is found under it
#define TRACK_FILE_BUFFER_SIZE 46384  // the buffer a track file is read into
#define STATION_STOP_PASSENGERS_MS 20000  // a train with passenger carriages keeps its doors open this long,
#define STATION_STOP_MS 10000  // one without this long,
#define STATION_DOORS_CLOSE_MS 8000  // then closes them over this long
#define STATION_MOVE_OFF_MS 12000  // and moves off this long after they started closing
#define STATION_SLOW_DOWN_DIST 500.0f  // a train this close to a station slows down for it
#define TRAIN_NO_SPEED_LIMIT 100000.0f  // the speed limit away from stations
#define PLAYER_NEAR_STATION_DIST 60.0f  // trains are created more often with the player this close to a station,
#define PLAYER_NEAR_STATION_CHECK_MS 3000  // which is checked this often
#define TRAIN_CREATE_CHECK_MS 950  // otherwise a new train is looked for this often

// defined first: the DWARF lists its definition before every other global of the unit, and its .data comes
// before the vtable's .data.rel.ro
CVector CTrain::aStationCoors[6] = {
    CVector(1741.0f, -1954.0f, 15.0f), CVector(1297.0f, -1898.0f, 3.0f), CVector(-1945.0f, 128.0f, 29.0f),
    CVector(1434.0f, 2632.0f, 13.0f),  CVector(2783.0f, 1758.0f, 12.0f), CVector(2865.0f, 1281.0f, 12.0f),
};

bool CTrain::bHelpToSetStations;
bool CTrain::bDisableRandomTrains;
Int32 CTrain::GenTrain_Status;
Int32 CTrain::GenTrain_GenerationNode;
bool CTrain::GenTrain_Direction;
UInt32 CTrain::GenTrain_TrainConfig;
Int32 CTrain::GenTrain_Track;

Int32 NumTrackNodes[TTYPE_NUMBEROFTHEM];
CTrainNode *pTrackNodes[TTYPE_NUMBEROFTHEM];
float StationDist[NUM_TRAIN_STATIONS];
static float TotalLengthOfTrack[TTYPE_NUMBEROFTHEM];

extern "C" bool8 gbModelViewer;  // defined in Frontend.cpp

void TrainHitStuff(CPtrList &list, CEntity *pException);

uint8 CTrainNode::GetLightingFromCollision()
{
    if (bLightingHasBeenCalculated)
        return lighting;

    CVector TestCoors;
    CColPoint TestColPoint;
    CEntity *TestEntity;
    bool ReturnValue = false;

    TestCoors.x = CoorX / TRACK_COORD_SCALE;
    TestCoors.y = CoorY / TRACK_COORD_SCALE;
    TestCoors.z = CoorZ / TRACK_COORD_SCALE + 1.0f;
    ReturnValue = CWorld::ProcessVerticalLine(TestCoors, -1000.0f, TestColPoint, TestEntity, true, false, false, false,
                                              false, false, NULL);
    if (ReturnValue)
    {
        lighting = TestColPoint.GetLightingB();
        bLightingHasBeenCalculated = true;
        return lighting;
    }
    return TRACK_NODE_DEFAULT_LIGHTING;
}

CTrain::CTrain(int nModelIndex, UInt8 CreatedBy)
    : CVehicle(CreatedBy)
{
    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(nModelIndex);

    m_baseVehicleType = VEHICLE_TYPE_TRAIN;
    m_vehicleType = VEHICLE_TYPE_TRAIN;

    int32 nHandlingIndex = pModelInfo->GetHandlingId();

    pHandling = mod_HandlingManager.GetPointer(nHandlingIndex);

    hFlagsLocal = pHandling->hFlags;

    SetModelIndex(nModelIndex);

    if (GetModelIndex() == MODEL_STREAKC)
    {
        Door[FRONT_LEFT_DOOR].Init(1.25f, 0.25f, DOOR_DIRN_NEG_Y, DOOR_AXIS_Z, DOOR_FLAG_LATCHES);
        Door[FRONT_RIGHT_DOOR].Init(1.25f, 0.25f, DOOR_DIRN_NEG_Y, DOOR_AXIS_Z, DOOR_FLAG_LATCHES);
    }
    else
    {
        Door[FRONT_LEFT_DOOR].Init(-PI * 0.4f, 0.0f, DOOR_DIRN_NEG_Y, DOOR_AXIS_Z, DOOR_FLAG_LATCHES);
        Door[FRONT_RIGHT_DOOR].Init(PI * 0.4f, 0.0f, DOOR_DIRN_NEG_Y, DOOR_AXIS_Z, DOOR_FLAG_LATCHES);
    }

    m_nTrainFlags.bDoorsReady = true;
    m_nTrainFlags.bAtStation = false;
    m_nTrainFlags.bPassengersCanBoard = false;
    m_nTrainFlags.bMissionTrain = false;
    m_nTrainFlags.bStopForStations = true;
    m_nTrainFlags.bDerailed = false;
    m_nTrainFlags.bIsForcedToSlowDown = true;
    m_nTrainFlags.bHasPassengerCarriages = false;

    m_PassengersMode = EReadyToDisembark;
    m_NumPassengersOnTrain = CGeneral::GetRandomNumber() & 3;
    m_NumPassengersToBoard = (CGeneral::GetRandomNumber() & 3) + 1;
    m_pRandomPedForTrain = NULL;

    m_nMaxPassengers = 5;
    m_nDoorTimer = CTimer::GetTimeInMilliseconds();
    DoorState = DOORS_CLOSED;
    TrainType = TTYPE_MAIN;
    PositionOnTrack = 0.0f;
    LinearSpeed = 0.0f;
    SetUsesCollision(true);
    m_StopAtStationTimer = 0;
    m_nPhysicalFlags.bDontProcessCollisionOurSelves = true;

    pModelInfo->ChooseVehicleColour(m_colour1, m_colour2, m_colour3, m_colour4, 1);

    m_fMass = pHandling->fMass;
    m_fTurnMass = pHandling->fTurnMass;
    m_vecCOM = pHandling->CentreOfMass;
    m_fElasticity = 0.05f;
    m_fBuoyancyConstant = pHandling->fBuoyancyConstant;

    if (pHandling->fDragCoeff > 0.01f)
        m_fAirResistance = pHandling->fDragCoeff * 0.5f / GAME_AIR_RESISTANCE_MASS;
    else
        m_fAirResistance = pHandling->fDragCoeff;

    m_nPhysicalFlags.bInfiniteMass = true;
    m_nPhysicalFlags.bInfiniteMassFixed = false;

    m_nFlags.bTunnelTransition = true;

    // chained (the columns of lines 208 and 212), and SetStatus between them (its inlined call is on 210): arm64's
    // store order
    pLinkedToBackward = pLinkedToForward = NULL;

    SetStatus(STATUS_TRAIN_MOVING);

    AutoPilot.CruiseSpeed = AutoPilot.ActualSpeed = 0;

    m_VehicleAudioEntity.Initialise(this);
}

CTrain::~CTrain()
{
    m_VehicleAudioEntity.Terminate();
}

void CTrain::SetModelIndex(uint32 index)
{
    CVehicle::SetModelIndex(index);

    // unused: the original's DWARF lists it without a location
    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(index);

    for (int32 i = 0; i < 17; i++)
        m_aTrainNodes[i] = NULL;
    CClumpModelInfo::FillFrameArray((RpClump *)m_pRwObject, m_aTrainNodes);
}

bool CTrain::IsInTunnel()
{
    // declared in this order, not the DWARF's listing order (docs/decompiling.md §4.11)
    CColPoint TestColPoint;
    CEntity *TestEntity;

    return CWorld::ProcessVerticalLine(GetPosition(), GetPosition().z + 100.0f, TestColPoint, TestEntity, true, false,
                                       false, false, false, false, NULL);
}

void CTrain::PreRender()
{
    CVehicle::PreRender();

    if (m_nTrainFlags.bEngine)
    {
        if (GetModelIndex() == MODEL_TRAM)
            DoVehicleLights(GetMatrix(), 5);
        else
            DoVehicleLights(GetMatrix(), 37);
    }
    else if (m_nTrainFlags.bCaboose)
        DoVehicleLights(GetMatrix(), 21);
}

void CTrain::Render()
{
    CVehicle::Render();
}

void CTrain::ReadAndInterpretTrackFile(char *pFileName, CTrainNode **ppTrackNodes, Int32 *pNumTrackNodes,
                                       float *pTotalLengthOfTrack, Int32 TrackType)
{
    Int32 nFileSize;
    Int32 Node, NumStations;
    float RunningLength, Length;
    Int32 C;
    int32 fpos, pos;
    // Unused, but the DWARF lists them (lines 359-360)
    CVector TempVec, VectorToNext, VectorPerp, FirstVector;
    CColPoint TestColPoint;
    bool bFreshFile, bProcessed;
    UInt8 *pFileBuffer;

    bFreshFile = false;
    bProcessed = false;
    NumStations = 0;
    if (*ppTrackNodes == NULL)
    {
        bFreshFile = true;
        pFileBuffer = new UInt8[TRACK_FILE_BUFFER_SIZE];
        CFileMgr::LoadFile(pFileName, pFileBuffer, TRACK_FILE_BUFFER_SIZE, "rb");

        fpos = 0;
        pos = 0;
        while (pFileBuffer[fpos] != '\n')
            gString[pos++] = pFileBuffer[fpos++];
        gString[pos] = 0;
        fpos++;

        if (!strcmp("processed", gString))
        {
            pos = 0;
            while (pFileBuffer[fpos] != '\n')
                gString[pos++] = pFileBuffer[fpos++];
            gString[pos] = 0;
            fpos++;
        }

        sscanf(gString, "%d", pNumTrackNodes);
        *ppTrackNodes = new CTrainNode[*pNumTrackNodes];

        for (Node = 0; Node < *pNumTrackNodes; Node++)
        {
            pos = 0;
            while (pFileBuffer[fpos] != '\n')
                gString[pos++] = pFileBuffer[fpos++];
#ifdef SAMP_BUILD
            gString[pos] = 0;
#endif
            fpos++;

            float X = 0.0f, Y = 0.0f, Z = 0.0f;
            Int32 Station = 0;
            sscanf(gString, "%f %f %f %d", &X, &Y, &Z, &Station);
            (*ppTrackNodes)[Node].SetCoorsX(X);
            (*ppTrackNodes)[Node].SetCoorsY(Y);
            (*ppTrackNodes)[Node].SetCoorsZ(Z);
#ifdef SAMP_BUILD
            if (TrackType == TTYPE_MAIN && Station && NumStations < NUM_TRAIN_STATIONS)
#else
            if (TrackType == TTYPE_MAIN && Station)
#endif
            {
                aStationCoors[NumStations++] = CVector(X, Y, Z);
            }
        }
        delete[] pFileBuffer;
    }

    RunningLength = 0.0f;
    for (C = 0; C < *pNumTrackNodes; C++)
    {
        (*ppTrackNodes)[C].SetLengthFromStart(RunningLength);
        Length =
            CMaths::Sqrt(((*ppTrackNodes)[C].GetCoorsX() - (*ppTrackNodes)[(C + 1) % *pNumTrackNodes].GetCoorsX()) *
                             ((*ppTrackNodes)[C].GetCoorsX() - (*ppTrackNodes)[(C + 1) % *pNumTrackNodes].GetCoorsX()) +
                         ((*ppTrackNodes)[C].GetCoorsY() - (*ppTrackNodes)[(C + 1) % *pNumTrackNodes].GetCoorsY()) *
                             ((*ppTrackNodes)[C].GetCoorsY() - (*ppTrackNodes)[(C + 1) % *pNumTrackNodes].GetCoorsY()));
        RunningLength += Length;
    }
    *pTotalLengthOfTrack = RunningLength;
}

void CTrain::InitTrains()
{
    bDisableRandomTrains = false;
    GenTrain_Status = TGEN_NOTRAINPENDING;

    if (pTrackNodes[TTYPE_MAIN] == NULL)
        ReadAndInterpretTrackFile("data\\paths\\tracks.dat", &pTrackNodes[TTYPE_MAIN], &NumTrackNodes[TTYPE_MAIN],
                                  &TotalLengthOfTrack[TTYPE_MAIN], TTYPE_MAIN);
    if (pTrackNodes[TTYPE_SF] == NULL)
        ReadAndInterpretTrackFile("data\\paths\\tracks3.dat", &pTrackNodes[TTYPE_SF], &NumTrackNodes[TTYPE_SF],
                                  &TotalLengthOfTrack[TTYPE_SF], TTYPE_SF);
    if (pTrackNodes[TTYPE_DOCKS] == NULL)
        ReadAndInterpretTrackFile("data\\paths\\tracks2.dat", &pTrackNodes[TTYPE_DOCKS], &NumTrackNodes[TTYPE_DOCKS],
                                  &TotalLengthOfTrack[TTYPE_DOCKS], TTYPE_DOCKS);
    if (pTrackNodes[TTYPE_PARRALLEL_STRETCH] == NULL)
        ReadAndInterpretTrackFile("data\\paths\\tracks4.dat", &pTrackNodes[TTYPE_PARRALLEL_STRETCH],
                                  &NumTrackNodes[TTYPE_PARRALLEL_STRETCH], &TotalLengthOfTrack[TTYPE_PARRALLEL_STRETCH],
                                  TTYPE_PARRALLEL_STRETCH);

    for (Int32 St = 0; St < NUM_TRAIN_STATIONS; St++)
    {
        Int32 Temp;
        Int32 StationNode = FindClosestTrackNode(aStationCoors[St], &Temp);
        StationDist[St] = pTrackNodes[TTYPE_MAIN][StationNode].GetLengthFromStart();
    }
}

void CTrain::Shutdown()
{
    for (Int32 C = 0; C < TTYPE_NUMBEROFTHEM; C++)
    {
        delete[] pTrackNodes[C];
        pTrackNodes[C] = NULL;
    }
}

void CTrain::UpdateTrains()
{
}

void ProcessTrainAnnouncements()
{
}

void PlayAnnouncement(UInt8 Event, UInt8 iStation)
{
}

Int32 CTrain::FindClosestTrackNode(CVector Coors, Int32 *pTrackType)
{
    Int32 TestNode, ClosestNode;
    float ClosestDist = 99999.9f, Dist;

    for (Int32 TrackType = 0; TrackType < TTYPE_NUMBEROFTHEM; TrackType++)
    {
        for (TestNode = 0; TestNode < NumTrackNodes[TrackType]; TestNode++)
        {
            Dist = (Coors - CVector(pTrackNodes[TrackType][TestNode].GetCoorsX(),
                                    pTrackNodes[TrackType][TestNode].GetCoorsY(),
                                    pTrackNodes[TrackType][TestNode].GetCoorsZ()))
                       .Magnitude();
            if (Dist < ClosestDist)
            {
                ClosestNode = TestNode;
                *pTrackType = TrackType;
                ClosestDist = Dist;
            }
        }
    }
    return ClosestNode;
}

void CTrain::ProcessControl()
{
    float CurrentDist, NextDist, SegmentLength;
    UInt16 NextNode, TempCurrentNode;
    float Inter, PositionOnTrackFront, RearZ, RearY, RearX, FrontX, FrontY, FrontZ;
    CVector TempUp, TempFront, TempRight, OldPosition;
    float fOldHeading;
    float TotalLengthOfTrack_T;
    CTrainNode *pTrackNodes_T;
    Int16 NumTrackNodes_T;

    m_nVehicleFlags.bWarnedPeds = false;
    m_VehicleAudioEntity.Service();

    if (gbModelViewer)
        return;

    OldPosition = GetPosition();
    fOldHeading = GetHeading();
    TotalLengthOfTrack_T = TotalLengthOfTrack[TrainType];
    pTrackNodes_T = pTrackNodes[TrainType];
    NumTrackNodes_T = NumTrackNodes[TrainType];

    if (!m_nTrainFlags.bDerailed)
    {
        if (m_nTrainFlags.bEngine)
        {
            CPad *pPad = CPad::GetPad(0);
            if (pDriver && pDriver->IsPlayer())
                pPad = ((CPlayerPed *)pDriver)->GetPadFromPlayer();

            Int32 NumWagons = FindNumCarriagesPulled() + 3;

            if (!m_nTrainFlags.bDirection)
                LinearSpeed = -LinearSpeed;

            if (GetStatus() == STATUS_PLAYER)
            {
                if (ABS(LinearSpeed) < 0.001f)
                {
                    Brake = 0.0f;
                    Gas = pPad->GetAccelerate() - pPad->GetBrake();
                }
                else if (LinearSpeed > 0.0f)
                {
                    Brake = pPad->GetBrake();
                    Gas = pPad->GetAccelerate();
                }
                else
                {
                    Gas = -pPad->GetBrake();
                    Brake = pPad->GetAccelerate();
                }
            }
            else
            {
                float DesiredSpeed = AutoPilot.CruiseSpeed;
                int iStopAtStationDuration =
                    m_nTrainFlags.bHasPassengerCarriages ? STATION_STOP_PASSENGERS_MS : STATION_STOP_MS;

                // A stop at a station: the doors stay open for iStopAtStationDuration, close over the next 8 s, and
                // the train stands 4 s more before it moves off; otherwise it slows down for the next station.
                if (CTimer::GetTimeInMilliseconds() - m_StopAtStationTimer < (UInt32)iStopAtStationDuration)
                {
                    DesiredSpeed = 0.0f;
                    if (!m_nTrainFlags.bAtStation)
                    {
                        CTrain *train = this;
                        while (train)
                        {
                            train->m_nTrainFlags.bAtStation = true;
                            train->m_nTrainFlags.bPassengersCanBoard = true;
                            train->m_PassengersMode = EReadyToDisembark;
                            train = train->pLinkedToBackward;
                        }
                    }
                }
                else if (CTimer::GetTimeInMilliseconds() - m_StopAtStationTimer <
                         (UInt32)iStopAtStationDuration + STATION_DOORS_CLOSE_MS)
                {
                    DesiredSpeed = 0.0f;
                    if (m_nTrainFlags.bAtStation)
                    {
                        CTrain *train = this;
                        while (train)
                        {
                            train->m_nTrainFlags.bPassengersCanBoard = false;
                            train->m_PassengersMode = EFinishedBoarding;
                            train = train->pLinkedToBackward;
                        }
                    }
                }
                else if (CTimer::GetTimeInMilliseconds() - m_StopAtStationTimer <
                         (UInt32)iStopAtStationDuration + STATION_MOVE_OFF_MS)
                {
                    if (m_nTrainFlags.bAtStation)
                    {
                        CTrain *train = this;
                        while (train)
                        {
                            train->m_nTrainFlags.bAtStation = false;
                            train->m_PassengersMode = EFinishedBoarding;
                            train = train->pLinkedToBackward;
                        }
                    }
                }
                else if (m_nTrainFlags.bStopForStations)
                {
                    float SlowDownSpeed;
                    if (FindMaximumSpeedToStopAtStations(&SlowDownSpeed))
                    {
                        m_StopAtStationTimer = CTimer::GetTimeInMilliseconds();
                        DesiredSpeed = 0.0f;
                    }
                    else
                    {
                        DesiredSpeed = MIN(SlowDownSpeed, DesiredSpeed);
                    }
                }

                float SpeedDiff = DesiredSpeed / 50.0f - LinearSpeed;
                if (SpeedDiff > 0.0f)
                {
                    Gas = MIN(SpeedDiff * 30.0f, 1.0f);
                    Gas *= 255.0f;
                    Brake = 0.0f;
                }
                else
                {
                    Gas = 0.0f;
                    Brake = MIN(SpeedDiff * -30.0f, 1.0f);
                    Brake *= 255.0f;
                }
            }

            if (m_nTrainFlags.bIsForcedToSlowDown)
            {
                CVector VecToBarrier;
                if (CGameLogic::CalcDistanceToForbiddenTrainCrossing(GetPosition(), m_vecMoveSpeed, true,
                                                                     &VecToBarrier) < 230.0f)
                {
                    if (DotProduct(VecToBarrier, GetForward()) > 0.0f)
                        Gas = CMaths::Min(0.0f, Gas);
                    else
                        Gas = CMaths::Max(0.0f, Gas);

                    if (CGameLogic::CalcDistanceToForbiddenTrainCrossing(GetPosition(), m_vecMoveSpeed, false,
                                                                         &VecToBarrier) < 230.0f)
                        Brake = 512.0f;
                }
            }

            // Gas and Brake run 0-255 (512 for a forced stop at a crossing), scaled by 1/256
            LinearSpeed += Gas * 0.00390625f * CTimer::GetTimeStep() * 0.002f / NumWagons;
            if (Brake != 0.0f)
            {
                float AbsSpeed = ABS(LinearSpeed);
                float BrakingThisFrame = Brake * 0.00390625f * CTimer::GetTimeStep() * 0.006f / NumWagons;
                if (AbsSpeed < BrakingThisFrame)
                    LinearSpeed = 0.0f;
                else
                    LinearSpeed += LinearSpeed < 0.0f ? BrakingThisFrame : -BrakingThisFrame;
            }
            LinearSpeed *= CMaths::Pow(0.99975f, CTimer::GetTimeStep());

            if (!m_nTrainFlags.bDirection)
                LinearSpeed = -LinearSpeed;

            PositionOnTrack += LinearSpeed * CTimer::GetTimeStep();

            if (GetStatus() == STATUS_PLAYER)
            {
                // static, as the DWARF has it: no location, at the function's scope; its 1.0 is the PC build's data
                // (Android's code has the constants folded) (#2532)
                static float DerailSpeed = 1.0f;
                if (ABS(LinearSpeed) > DerailSpeed * 0.95f)
                {
                    CPad::GetPad(0)->StartShake(300, 70, 0);
                    TheCamera.CamShake(0.1f, GetPosition().x, GetPosition().y, GetPosition().z);
                }
                if (ABS(LinearSpeed) > DerailSpeed)
                {
                    Int32 OldNode = CurrentNode - 1;
                    if (OldNode < 0)
                        OldNode = NumTrackNodes_T;
                    Int32 VeryOldNode = OldNode - 1;
                    if (VeryOldNode < 0)
                        VeryOldNode = NumTrackNodes_T;
                    CVector Vector1 = pTrackNodes_T[CurrentNode].GetCoors() - pTrackNodes_T[OldNode].GetCoors();
                    CVector Vector2 = pTrackNodes_T[OldNode].GetCoors() - pTrackNodes_T[VeryOldNode].GetCoors();
                    Vector1.Normalise();
                    Vector2.Normalise();
                    float DotPr = DotProduct(Vector1, Vector2);
                    static float BendyLimit = 0.996f;
                    if (DotPr < BendyLimit)
                    {
                        CTrain *pNextOne = this;
                        bool bInTunnel = false;
                        while (pNextOne && !bInTunnel)
                        {
                            bInTunnel = pNextOne->IsInTunnel();
                            pNextOne = pNextOne->pLinkedToBackward;
                        }

                        if (!bInTunnel)
                        {
                            CTrain *pNextOne = this;
                            while (pNextOne)
                            {
                                pNextOne->m_nTrainFlags.bDerailed = true;
                                pNextOne->m_nPhysicalFlags.bDontProcessCollisionOurSelves = false;
                                pNextOne->m_nPhysicalFlags.bInfiniteMass = false;
                                pNextOne->SetIsStatic(false);
                                pNextOne = pNextOne->pLinkedToBackward;
                            }
                            CPhysical::ProcessControl();
                        }
                    }
                }
            }
        }
        else
        {
            if (pLinkedToForward)
            {
                LinearSpeed = pLinkedToForward->LinearSpeed;
                PositionOnTrack = pLinkedToForward->PositionOnTrack + OffsetFromLeader;
            }
            else
            {
                LinearSpeed *= CMaths::Pow(0.99f, CTimer::GetTimeStep());
                PositionOnTrack += LinearSpeed * CTimer::GetTimeStep();
            }

            if (m_nTrainFlags.bDoorsReady && m_nTrainFlags.bAtStation && !m_nTrainFlags.bEngine &&
                m_nModelIndex == MODEL_STREAKC && !m_nTrainFlags.bMissionTrain)
            {
                if (m_PassengersMode == EReadyToDisembark)
                {
                    CPlayerPed *pPlayerPed = FindPlayerPed(-1);
                    if (pPlayerPed->m_pMyVehicle == this)
                        m_NumPassengersOnTrain = 0;
                    else
                        m_NumPassengersOnTrain = (CGeneral::GetRandomNumber() & 3) + 1;
                    m_PassengersMode = EDisembarking;
                }
                if (m_PassengersMode == EDisembarking)
                {
                    RemoveRandomPassenger();
                    if (m_NumPassengersOnTrain == 0)
                        m_PassengersMode = EReadyToBoard;
                }
                if (m_PassengersMode == EReadyToBoard)
                {
                    CPlayerPed *pPlayerPed = FindPlayerPed(-1);
                    if (pPlayerPed->m_pMyVehicle == this)
                        m_NumPassengersToBoard = 0;
                    else
                        m_NumPassengersToBoard = (CGeneral::GetRandomNumber() & 3) + 1;
                    m_PassengersMode = EBoarding;
                }
                if (m_PassengersMode == EBoarding)
                {
                    if (m_nTrainFlags.bPassengersCanBoard)
                    {
                        AddNearbyPedAsRandomPassenger();
                        if (m_NumPassengersOnTrain == m_NumPassengersToBoard)
                            m_PassengersMode = EFinishedBoarding;
                    }
                }
            }
        }

        while (PositionOnTrack < 0.0f)
            PositionOnTrack += TotalLengthOfTrack_T;
        while (PositionOnTrack >= TotalLengthOfTrack_T)
            PositionOnTrack -= TotalLengthOfTrack_T;

        CurrentDist = pTrackNodes_T[CurrentNode].GetLengthFromStart();
        NextNode = CurrentNode + 1;
        if (NextNode < NumTrackNodes_T)
            NextDist = pTrackNodes_T[NextNode].GetLengthFromStart();
        else
        {
            NextNode = 0;
            NextDist = TotalLengthOfTrack_T;
        }
        while (PositionOnTrack < CurrentDist || PositionOnTrack > NextDist)
        {
            if (PositionOnTrack < CurrentDist)
            {
                CurrentNode = (CurrentNode - 1) % NumTrackNodes_T;
                m_VehicleAudioEntity.AddAudioEvent(AUDIO_EVENT_TRAIN_CLACK, 0.0f);
            }
            else
            {
                CurrentNode = (CurrentNode + 1) % NumTrackNodes_T;
                m_VehicleAudioEntity.AddAudioEvent(AUDIO_EVENT_TRAIN_CLACK, 0.0f);
            }
            CurrentDist = pTrackNodes_T[CurrentNode].GetLengthFromStart();
            NextNode = CurrentNode + 1;
            if (NextNode < NumTrackNodes_T)
                NextDist = pTrackNodes_T[NextNode].GetLengthFromStart();
            else
            {
                NextNode = 0;
                NextDist = TotalLengthOfTrack_T;
            }
        }

        SegmentLength = pTrackNodes_T[NextNode].GetLengthFromStart() - pTrackNodes_T[CurrentNode].GetLengthFromStart();
        if (SegmentLength < 0.0f)
            SegmentLength += TotalLengthOfTrack_T;
        Inter = (PositionOnTrack - pTrackNodes_T[CurrentNode].GetLengthFromStart()) / SegmentLength;
        RearX = pTrackNodes_T[NextNode].GetCoorsX() * Inter + pTrackNodes_T[CurrentNode].GetCoorsX() * (1.0f - Inter);
        RearY = pTrackNodes_T[NextNode].GetCoorsY() * Inter + pTrackNodes_T[CurrentNode].GetCoorsY() * (1.0f - Inter);
        RearZ = pTrackNodes_T[NextNode].GetCoorsZ() * Inter + pTrackNodes_T[CurrentNode].GetCoorsZ() * (1.0f - Inter);

        float WagonLength = CModelInfo::GetColModel(GetModelIndex()).GetBoundBox().m_vecMax.y -
                            CModelInfo::GetColModel(GetModelIndex()).GetBoundBox().m_vecMin.y;
        PositionOnTrackFront = PositionOnTrack + WagonLength;
        if (PositionOnTrackFront > TotalLengthOfTrack_T)
            PositionOnTrackFront -= TotalLengthOfTrack_T;

        TempCurrentNode = CurrentNode;
        CurrentDist = pTrackNodes_T[TempCurrentNode].GetLengthFromStart();
        NextNode = TempCurrentNode + 1;
        if (NextNode < NumTrackNodes_T)
            NextDist = pTrackNodes_T[NextNode].GetLengthFromStart();
        else
        {
            NextNode = 0;
            NextDist = TotalLengthOfTrack_T;
        }
        while (PositionOnTrackFront > NextDist || PositionOnTrackFront < CurrentDist)
        {
            TempCurrentNode = (TempCurrentNode + 1) % NumTrackNodes_T;
            CurrentDist = pTrackNodes_T[TempCurrentNode].GetLengthFromStart();
            NextNode = TempCurrentNode + 1;
            if (NextNode < NumTrackNodes_T)
                NextDist = pTrackNodes_T[NextNode].GetLengthFromStart();
            else
            {
                NextNode = 0;
                NextDist = TotalLengthOfTrack_T;
            }
        }

        SegmentLength =
            pTrackNodes_T[NextNode].GetLengthFromStart() - pTrackNodes_T[TempCurrentNode].GetLengthFromStart();
        if (SegmentLength < 0.0f)
            SegmentLength += TotalLengthOfTrack_T;
        Inter = (PositionOnTrackFront - pTrackNodes_T[TempCurrentNode].GetLengthFromStart()) / SegmentLength;
        FrontX =
            pTrackNodes_T[NextNode].GetCoorsX() * Inter + pTrackNodes_T[TempCurrentNode].GetCoorsX() * (1.0f - Inter);
        FrontY =
            pTrackNodes_T[NextNode].GetCoorsY() * Inter + pTrackNodes_T[TempCurrentNode].GetCoorsY() * (1.0f - Inter);
        FrontZ =
            pTrackNodes_T[NextNode].GetCoorsZ() * Inter + pTrackNodes_T[TempCurrentNode].GetCoorsZ() * (1.0f - Inter);

        GetMatrix().tx = (RearX + FrontX) * 0.5f;
        GetMatrix().ty = (RearY + FrontY) * 0.5f;
        GetMatrix().tz = (RearZ + FrontZ) * 0.5f;

        float WheelHeight = -CModelInfo::GetColModel(GetModelIndex()).GetBoundBox().m_vecMin.z;
        WheelHeight += pHandling->fSuspensionLowerLimit;
        GetMatrix().tz += WheelHeight;

        TempFront = CVector(FrontX - RearX, FrontY - RearY, FrontZ - RearZ);
        TempFront.Normalise();
        if (!m_nTrainFlags.bDirection)
            TempFront = -TempFront;
        TempUp = CVector(0.0f, 0.0f, 1.0f);
        TempRight = CrossProduct(TempFront, TempUp);
        TempRight.Normalise();
        TempUp = CrossProduct(TempRight, TempFront);

        GetMatrix().xx = TempRight.x;
        GetMatrix().yx = TempRight.y;
        GetMatrix().zx = TempRight.z;
        GetMatrix().xz = TempUp.x;
        GetMatrix().yz = TempUp.y;
        GetMatrix().zz = TempUp.z;
        GetMatrix().xy = TempFront.x;
        GetMatrix().yy = TempFront.y;
        GetMatrix().zy = TempFront.z;

        float light1 = CColTriangle::CalculateLighting(pTrackNodes_T[TempCurrentNode].GetLightingFromCollision(), 0.5f);
        float light2 = CColTriangle::CalculateLighting(pTrackNodes_T[NextNode].GetLightingFromCollision(), 0.5f);
        m_lightingFromCollision = light1 + (light2 - light1) * Inter;

        SetMoveSpeed((GetPosition() - OldPosition) / CTimer::GetTimeStep());
        float fHeadingDiff = GetHeading() - fOldHeading;
        if (fHeadingDiff > PI)
            fHeadingDiff -= TWOPI;
        else if (fHeadingDiff < -PI)
            fHeadingDiff += TWOPI;
        SetTurnSpeed(0.0f, 0.0f, fHeadingDiff / CTimer::GetTimeStep());

        if (m_nTrainFlags.bDerailed)
        {
            SetMoveSpeed(-1.0f * m_vecMoveSpeed);
            SetTurnSpeed(-1.0f * m_vecTurnSpeed);
            this->ApplyMoveSpeed();
            SetMoveSpeed(-1.0f * m_vecMoveSpeed);
            SetTurnSpeed(-1.0f * m_vecTurnSpeed);
            CPhysical::ProcessControl();
        }
        else
        {
            m_vecMoveSpeed.x = CMaths::Max(m_vecMoveSpeed.x, -2.0f);
            m_vecMoveSpeed.x = CMaths::Min(m_vecMoveSpeed.x, 2.0f);
            m_vecMoveSpeed.y = CMaths::Max(m_vecMoveSpeed.y, -2.0f);
            m_vecMoveSpeed.y = CMaths::Min(m_vecMoveSpeed.y, 2.0f);
            m_vecMoveSpeed.z = CMaths::Max(m_vecMoveSpeed.z, -2.0f);
            m_vecMoveSpeed.z = CMaths::Min(m_vecMoveSpeed.z, 2.0f);
            m_vecTurnSpeed.x = 0.0f;
            m_vecTurnSpeed.y = 0.0f;
            m_vecTurnSpeed.z = CMaths::Max(m_vecTurnSpeed.z, -0.1f);
            m_vecTurnSpeed.z = CMaths::Min(m_vecTurnSpeed.z, 0.1f);
        }
    }
    else
    {
        bool bSkipPhysics = false;
        if (!GetIsStuck())
        {
            float fMoveSpeedLimit, fTurnSpeedLimit, fDistanceLimit;
            if (GetStatus() == STATUS_PLAYER)
            {
                fMoveSpeedLimit = 0.003f;
                fTurnSpeedLimit = 0.003f * 0.3f;  // one ulp above 0.0009f, as in CAutomobile::ProcessControl
                fDistanceLimit = 0.005f;
            }
            else
            {
                fMoveSpeedLimit = 0.006f;
                fTurnSpeedLimit = 0.0015f;
                fDistanceLimit = 0.015f;
            }

            m_vecAverageMoveSpeed = (m_vecAverageMoveSpeed + m_vecMoveSpeed) / 2.0f;
            m_vecAverageTurnSpeed = (m_vecAverageTurnSpeed + m_vecTurnSpeed) / 2.0f;
            if ((m_vecAverageMoveSpeed.MagnitudeSqr()) <= CMaths::Sqr(fMoveSpeedLimit * CTimer::GetTimeStep()) &&
                (m_vecAverageTurnSpeed.MagnitudeSqr()) <= CMaths::Sqr(fTurnSpeedLimit * CTimer::GetTimeStep()) &&
                GetDistanceTravelled() < fDistanceLimit &&
                !(GetDamageImpulseMagnitude() > 0.0f && GetDamageEntity() && GetDamageEntity()->GetIsTypePed()))
            {
                m_nNoOfStaticFrames++;
                if (m_nNoOfStaticFrames > 10)
                {
                    if (!CCarCtrl::MapCouldMoveInThisArea(GetPosition().x, GetPosition().y))
                    {
                        if (m_nNoOfStaticFrames > 10)
                            m_nNoOfStaticFrames = 10;
                        m_vecMoveSpeed = CVector(0.0f, 0.0f, 0.0f);
                        m_vecTurnSpeed = CVector(0.0f, 0.0f, 0.0f);
                        bSkipPhysics = true;
                    }
                }
            }
            else
                m_nNoOfStaticFrames = 0;
        }

        if (bSkipPhysics)
            CPhysical::SkipPhysics();
        else
        {
            CPhysical::ProcessControl();

            CVector CentreOfBuoyancy;
            CVector BuoyancyForce;
            if (mod_Buoyancy.ProcessBuoyancy(this, m_fBuoyancyConstant, &CentreOfBuoyancy, &BuoyancyForce))
            {
                float fBuoyancyFraction, fPow;

                m_nPhysicalFlags.bForceFullWaterCheck = true;
                fBuoyancyFraction = BuoyancyForce.z / (m_fMass * -0.008f * MAX(CTimer::GetTimeStep(), 0.01f));
                fPow = CMaths::Pow(1.0f + 0.05f * fBuoyancyFraction, CTimer::GetTimeStep());
                m_vecMoveSpeed *= fPow;
                m_vecTurnSpeed *= fPow;

                ApplyMoveForce(BuoyancyForce);
                ApplyTurnForce(BuoyancyForce, CentreOfBuoyancy);
            }
        }
        return;
    }

    UpdateRwMatrix();
    UpdateRwFrame();
    RemoveAndAdd();
    SetIsStuck(false);
    SetIsInSafePosition(true);
    SetWasPostponed(false);
    m_fTrueDistanceTravelled = (OldPosition - GetPosition()).Magnitude();

    if (m_nTrainFlags.bEngine || m_nTrainFlags.bCaboose)
    {
        CVector vecFrontPos =
            GetPosition() +
            GetMatrix().GetForward() * CModelInfo::GetModelInfo(m_nModelIndex)->GetColModel().GetBoundBox().m_vecMax.y;
        vecFrontPos += m_vecMoveSpeed * CTimer::GetTimeStep();
        MarkSurroundingEntitiesForCollisionWithTrain(vecFrontPos, 3.0f, this, false);
    }

    if (!m_nVehicleFlags.bWarnedPeds)
        CCarCtrl::ScanForPedDanger(this);
}

float CTrain::GetDooorAngleOpenRatio(uint32 iDoorIndex) const
{
    float f;

    switch (iDoorIndex)
    {
    case CAR_DOOR_LF:
        f = GetDooorAngleOpenRatio(FRONT_LEFT_DOOR);
        break;
    case CAR_DOOR_RF:
        f = GetDooorAngleOpenRatio(FRONT_RIGHT_DOOR);
        break;
    case CAR_DOOR_LR:
        f = GetDooorAngleOpenRatio(REAR_LEFT_DOOR);
        break;
    case CAR_DOOR_RR:
        f = GetDooorAngleOpenRatio(REAR_RIGHT_DOOR);
        break;
    default:
        f = 0.0f;
        break;
    }
    return f;
}

float CTrain::GetDooorAngleOpenRatio(const eDoors DoorId) const
{
    return Door[DoorId].GetAngleOpenRatio();
}

void CTrain::OpenDoor(CPed *pPed, int32 index, eDoors DoorID, float timeRatio, bool bPlaySoundSample)
{
    if (DoorID != FRONT_LEFT_DOOR && DoorID != FRONT_RIGHT_DOOR)
        return;

    if (m_aTrainNodes[DoorID == FRONT_LEFT_DOOR ? TRAIN_DOORLHS : TRAIN_DOORRHS] == NULL)
        return;

    CMatrix matrix(RwFrameGetMatrix(m_aTrainNodes[DoorID == FRONT_LEFT_DOOR ? TRAIN_DOORLHS : TRAIN_DOORRHS]), false);
    CVector posn = matrix.GetTranslate();
    float orien[3] = {0.0f, 0.0f, 0.0f};
    bool bClosedAtStart = Door[DoorID].IsClosed();

    if (bClosedAtStart)
    {
        RwFrameForAllObjects(m_aTrainNodes[DoorID == FRONT_LEFT_DOOR ? TRAIN_DOORLHS : TRAIN_DOORRHS],
                             CVehicleModelInfo::ClearAtomicFlagCB, (void *)VEHICLE_ATOMIC_DONTCULL);
        Door[DoorID].Open(timeRatio);
        if (Door[DoorID].RetDoorAngle() != Door[DoorID].RetAngleWhenClosed())
        {
            RwFrameForAllObjects(m_aTrainNodes[DoorID == FRONT_LEFT_DOOR ? TRAIN_DOORLHS : TRAIN_DOORRHS],
                                 CVehicleModelInfo::SetAtomicFlagCB, (void *)VEHICLE_ATOMIC_DONTCULL);
            if (pPed)
            {
                CEventSoundQuiet eventFootstepNoise(pPed, 60.0f, -1, CVector(0.0f, 0.0f, 0.0f));
                GetEventGlobalGroup()->Add(eventFootstepNoise, false);
            }
        }
    }
    else
    {
        Door[DoorID].Open(timeRatio);
        if (pPed && timeRatio == 0.0f)
        {
            CEventSoundQuiet eventFootstepNoise(pPed, 120.0f, -1, CVector(0.0f, 0.0f, 0.0f));
            GetEventGlobalGroup()->Add(eventFootstepNoise, false);
        }
    }

    if (GetModelIndex() != MODEL_STREAKC)
    {
        orien[Door[DoorID].m_nAxis] = Door[DoorID].RetDoorAngle();
        matrix.SetRotate(orien[0], orien[1], orien[2]);
        matrix.Translate(posn);
        matrix.UpdateRW();
    }
    else
    {
        // this model's doors slide: the door's angles are its positions along y
        posn.y = Door[DoorID].RetAngleWhenClosed() +
                 timeRatio * (Door[DoorID].RetAngleWhenOpen() - Door[DoorID].RetAngleWhenClosed());
        matrix.SetTranslate(posn);
        matrix.UpdateRW();
    }
}

void CTrain::FindCoorsFromPositionOnTrack(float Position, Int32 Track, CVector *pCoors)
{
    for (Int32 Node = 0; Node < NumTrackNodes[Track]; Node++)
    {
        Int32 NextNode = (Node + 1) % NumTrackNodes[Track];
        float Dist1 = Position - pTrackNodes[Track][Node].GetLengthFromStart();
        float Dist2 = pTrackNodes[Track][NextNode].GetLengthFromStart() - Position;
        if (Dist1 >= 0.0f && Dist2 >= 0.0f)
        {
            *pCoors = (pTrackNodes[Track][Node].GetCoors() * Dist2 + pTrackNodes[Track][NextNode].GetCoors() * Dist1) /
                      (Dist1 + Dist2);
            return;
        }
    }
}

void MarkSurroundingEntitiesForCollisionWithTrain(CVector CenterPoint, float Size, CEntity *pException,
                                                  bool bOnlyVehicles)
{
    float MinX, MaxX, MinY, MaxY;
    Int32 nTop, nRight, nBottom, nLeft;
    Int32 LoopY, LoopX;

    MinX = CenterPoint.x - Size;
    MaxX = CenterPoint.x + Size;
    MinY = CenterPoint.y - Size;
    MaxY = CenterPoint.y + Size;

    nLeft = MAX((Int32)CMaths::Floor(MinX / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET), 0);
    nTop = MAX((Int32)CMaths::Floor(MinY / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET), 0);
    nRight = MIN((Int32)CMaths::Floor(MaxX / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET), WORLD_MAX_SECTOR_X);
    nBottom = MIN((Int32)CMaths::Floor(MaxY / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET), WORLD_MAX_SECTOR_Y);

    CWorld::AdvanceCurrentScanCode();

    for (LoopY = nTop; LoopY <= nBottom; LoopY++)
    {
        for (LoopX = nLeft; LoopX <= nRight; LoopX++)
        {
            CRepeatSector &sector = CWorld::GetRepeatSector(LoopX, LoopY);
            TrainHitStuff(sector.GetOverlapVehiclePtrList(), pException);
            if (!bOnlyVehicles)
            {
                TrainHitStuff(sector.GetOverlapPedPtrList(), pException);
                TrainHitStuff(sector.GetOverlapObjectPtrList(), pException);
            }
        }
    }
}

bool CTrain::FindMaximumSpeedToStopAtStations(float *pMaxSpeed)
{
    float MinDistToStation, DistToStation;

    *pMaxSpeed = 50.0f;
    if (TrainType != TTYPE_MAIN)
        return false;

    MinDistToStation = 10000.0f;
    for (Int32 Station = 0; Station < NUM_TRAIN_STATIONS; Station++)
    {
        DistToStation = StationDist[Station] - PositionOnTrack;
        if (m_nTrainFlags.bDirection)
        {
            DistToStation += 40.0f;
        }
        else
        {
            DistToStation -= 40.0f;
        }
        while (DistToStation > TotalLengthOfTrack[0] * 0.5f)
            DistToStation -= TotalLengthOfTrack[0];
        while (DistToStation < -TotalLengthOfTrack[0] * 0.5f)
            DistToStation += TotalLengthOfTrack[0];

        if (m_nTrainFlags.bDirection)
        {
            if (DistToStation > 0.0f)
                MinDistToStation = MIN(DistToStation, MinDistToStation);
        }
        else
        {
            if (DistToStation < 0.0f)
                MinDistToStation = MIN(-DistToStation, MinDistToStation);
        }
    }

    if (MinDistToStation < STATION_SLOW_DOWN_DIST)
        *pMaxSpeed = (1.0f - (STATION_SLOW_DOWN_DIST - MinDistToStation) / STATION_SLOW_DOWN_DIST) * 50.0f;
    else
        *pMaxSpeed = TRAIN_NO_SPEED_LIMIT;

    return MinDistToStation < 5.0f;
}

Int32 CTrain::FindNumCarriagesPulled()
{
    Int32 Number = 0;
    CTrain *pTrain = this;

    while (pTrain->pLinkedToBackward)
    {
        Number++;
        pTrain = pTrain->pLinkedToBackward;
    }
    return Number;
}

void TrainHitStuff(CPtrList &list, CEntity *pException)
{
    CPtrNode *pNode;
    CPhysical *pPhysical;

    pNode = list.GetHeadPtr();
    while (pNode)
    {
        pPhysical = (CPhysical *)pNode->GetPtr();
        pNode = pNode->GetNextPtr();
        if (pPhysical != pException)
        {
            pPhysical->m_nPhysicalFlags.bTrainForceCol = true;
            if (pPhysical->GetIsTypeObject() && pPhysical->GetIsStatic() &&
                (pPhysical->GetModelIndex() == MI_OBJECTFORMAGNOCRANE1 ||
                 pPhysical->GetModelIndex() == MI_OBJECTFORMAGNOCRANE2 ||
                 pPhysical->GetModelIndex() == MI_OBJECTFORMAGNOCRANE3))
            {
                pPhysical->SetIsStatic(false);
                pPhysical->AddToMovingList();
                pPhysical->m_nNoOfStaticFrames = 0;
            }
        }
    }
}

void CTrain::OpenTrainDoor(float timeRatio)
{
}

void CTrain::AddPassenger(CPed *pPed)
{
}

void CTrain::RemovePassenger(CPed *pPed)
{
}

void CTrain::RemoveRandomPassenger()
{
    CPlayerPed *pPlayerPed = FindPlayerPed(-1);

    if (pPlayerPed->m_pMyVehicle == this)
        return;

    CTask *pTaskPlayer = pPlayerPed->GetPedIntelligence()->GetTaskPrimary();
    if (pTaskPlayer && (pTaskPlayer->GetTaskType() == CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER ||
                        pTaskPlayer->GetTaskType() == CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER))
    {
        CTaskComplexEnterCar *pTaskEnterCar = (CTaskComplexEnterCar *)pTaskPlayer;
        if (pTaskEnterCar->GetTargetVehicle() == this)
            return;
    }

    int iSide = FindSideStationIsOn();
    CPlayerPed *player = FindPlayerPed(-1);
    if (player->m_nPedFlags.bInVehicle && player->m_pMyVehicle == this)
    {
        if (iSide)
        {
            if (pDriver == player)
                return;
        }
        else if (pDriver != player)
            return;
    }

    if (m_NumPassengersOnTrain == 0)
        return;

    if (m_pRandomPedForTrain)
    {
        if (m_pRandomPedForTrain->m_nPedFlags.bInVehicle)
            return;
        m_pRandomPedForTrain->CleanUpOldReference((CEntity **)&m_pRandomPedForTrain);
        m_pRandomPedForTrain = NULL;
    }

    int iCarRating = CGeneral::GetRandomNumberInRange(0, 12);
    if (iCarRating == 12)
        iCarRating = 11;
    if ((CGeneral::GetRandomNumber() & 0xFFFF) < 100)
        iCarRating = 25;

    CPed *pPed = CPopulation::AddPedInCar(this, iSide == 0, iCarRating, 0, false, false);
    if (pPed == NULL)
        return;

    pPed->m_nPedFlags.bJustGotOffTrain = true;
    m_pRandomPedForTrain = pPed;
    m_NumPassengersOnTrain--;
    REGREF(pPed, (CEntity **)&m_pRandomPedForTrain);

    CTaskComplexLeaveCarAndWander *pTaskLeaveCarAndWander = new CTaskComplexLeaveCarAndWander(this, 0, 0, true);
    CPedIntelligence *pPedAI = pPed->GetPedIntelligence();
    pPedAI->AddTaskPrimary(pTaskLeaveCarAndWander, false);
}

// The DWARF's file-scope constant (train.cpp:2053): peds farther than 25 m don't board
const float fMaxBoardingDistanceSqr = 625.0f;

void CTrain::AddNearbyPedAsRandomPassenger()

{
    CPlayerPed *pPlayerPed = FindPlayerPed(-1);

    if (pPlayerPed->m_pMyVehicle == this)
        return;

    CTask *pTaskPlayer = pPlayerPed->GetPedIntelligence()->GetTaskPrimary();
    if (pTaskPlayer && (pTaskPlayer->GetTaskType() == CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER ||
                        pTaskPlayer->GetTaskType() == CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER))
    {
        CTaskComplexEnterCar *pTaskEnterCar = (CTaskComplexEnterCar *)pTaskPlayer;
        if (pTaskEnterCar->GetTargetVehicle() == this)
            return;
    }

    if (m_NumPassengersOnTrain == m_NumPassengersToBoard)
        return;

    int iSide = FindSideStationIsOn();

    if (m_pRandomPedForTrain)
    {
        if ((m_pRandomPedForTrain->m_nPedFlags.bInVehicle && m_pRandomPedForTrain->m_nPedFlags.bJustGotOffTrain) ||
            (!m_pRandomPedForTrain->m_nPedFlags.bInVehicle && !m_pRandomPedForTrain->m_nPedFlags.bJustGotOffTrain))
            return;
        if (m_pRandomPedForTrain->GetPedIntelligence()->FindTaskByType(CTaskTypes::TASK_COMPLEX_LEAVE_CAR_AND_WANDER))
            return;

        m_pRandomPedForTrain->CleanUpOldReference((CEntity **)&m_pRandomPedForTrain);
        if (m_pRandomPedForTrain->m_nPedFlags.bInVehicle && !m_pRandomPedForTrain->m_nPedFlags.bJustGotOffTrain &&
            m_pRandomPedForTrain->m_pMyVehicle == this)
            CPopulation::RemovePed(m_pRandomPedForTrain);
        m_pRandomPedForTrain = NULL;
    }

    float fRightPlaneDist = DotProduct(GetPosition(), GetMatrix().GetRight());

    CPed *pClosestFreePed = NULL;
    float fClosestDistSqr = 999999.0f;
    CVector vDiff;
    CPedPool &pool = CPools::GetPedPool();
    int32 k = pool.GetSize();

    while (k--)
    {
        CPed *pPed = pool.GetSlot(k);
        if (pPed && pPed->GetCharCreatedBy() == RANDOM_CHAR && !CPedGroups::GetPedsGroup(pPed) &&
            !pPed->GetPlayerData() && pPed->GetPedType() != PEDTYPE_COP && !pPed->m_nPedFlags.bInVehicle &&
            !pPed->m_nPedFlags.bJustGotOffTrain && pPed->GetPedState() != PED_DIE && pPed->GetPedState() != PED_DEAD &&
            pPed->GetPedState() != PED_DIE_BY_STEALTH)
        {
            CTaskComplexEnterCarAsPassenger *pTask =
                (CTaskComplexEnterCarAsPassenger *)pPed->GetPedIntelligence()->FindTaskByType(
                    CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER);
            if (pTask)
                continue;

            vDiff = pPed->GetPosition() - GetPosition();
            vDiff.z = 0.0f;
            float fDistSqr = vDiff.MagnitudeSqr();
            if (fDistSqr > fMaxBoardingDistanceSqr)
                continue;

            float fPedDist = DotProduct(pPed->GetPosition(), GetMatrix().GetRight()) - fRightPlaneDist;
            if ((iSide == 0 && fPedDist > 0) || (iSide != 0 && fPedDist < 0))
                continue;

            if (fDistSqr < fClosestDistSqr)
            {
                fClosestDistSqr = fDistSqr;
                pClosestFreePed = pPed;
            }
        }
    }

    if (pClosestFreePed)
    {
        CVector vWorldDoorPos, vLocalDoorPos;
        int iDoor = 0;
        bool ret = CCarEnterExit::GetNearestCarDoor(*pClosestFreePed, *this, vWorldDoorPos, iDoor);
        CMatrix mInvTrainMat;
        Invert(GetMatrix(), mInvTrainMat);
        vLocalDoorPos = mInvTrainMat * vWorldDoorPos;
        if (iSide == 0)
            vLocalDoorPos -= GetMatrix().GetRight();
        else
            vLocalDoorPos += GetMatrix().GetRight();

        TTaskComplexSeekEntityXYOffset *pTaskSeekEntity =
            new TTaskComplexSeekEntityXYOffset(this, 50000, 1000, 1.0f, 2.0f, 2.0f, true, true);
        CEntitySeekPosCalculatorXYOffset seekPosCalculator(vLocalDoorPos);
        pTaskSeekEntity->SetEntitySeekPosCalculator(seekPosCalculator);
        pTaskSeekEntity->SetMaximumMoveState(PEDMOVE_SPRINT);

        CTaskComplexSequence *pTaskSequence = new CTaskComplexSequence();
        pTaskSequence->AddTask(pTaskSeekEntity);
        if (iSide == 0)
        {
            CTaskComplexEnterCarAsDriver *pTaskEnterCar = new CTaskComplexEnterCarAsDriver(this);
            pTaskSequence->AddTask(pTaskEnterCar);
        }
        else
        {
            CTaskComplexEnterCarAsPassenger *pTaskEnterCar = new CTaskComplexEnterCarAsPassenger(this, 0, false);
            pTaskSequence->AddTask(pTaskEnterCar);
        }

        CPedIntelligence *pPedAI = pClosestFreePed->GetPedIntelligence();
        pPedAI->AddTaskPrimary(pTaskSequence, false);

        m_pRandomPedForTrain = pClosestFreePed;
        m_NumPassengersOnTrain++;
        REGREF(pClosestFreePed, (CEntity **)&m_pRandomPedForTrain);
    }
}

void CTrain::DisableRandomTrains(bool bDisable)
{
    bDisableRandomTrains = bDisable;
}

// Each configuration's model indices, engine first, zero-terminated: the random trains on the main track take
// configurations 0-7 in turn, San Fierro's tram tracks 8 or 9; MODEL_STREAK is the passenger engine (with
// MODEL_STREAKC's carriages), MODEL_FREIGHT the freight one (MODEL_FREIFLAT's).
static Int32 TrainConfigs[16][16] = {
    {MODEL_FREIGHT, MODEL_FREIFLAT, MODEL_FREIFLAT, MODEL_FREIFLAT, MODEL_FREIFLAT},
    {MODEL_STREAK, MODEL_STREAKC, MODEL_STREAKC},
    {MODEL_STREAK, MODEL_STREAKC, MODEL_STREAKC},
    {MODEL_FREIGHT, MODEL_FREIFLAT, MODEL_FREIFLAT, MODEL_FREIFLAT},
    {MODEL_STREAK, MODEL_STREAKC, MODEL_STREAKC},
    {MODEL_STREAK, MODEL_STREAKC, MODEL_STREAKC, MODEL_STREAKC},
    {MODEL_FREIGHT, MODEL_FREIFLAT, MODEL_FREIFLAT},
    {MODEL_STREAK, MODEL_STREAKC, MODEL_STREAKC},
    {MODEL_TRAM, MODEL_TRAM},
    {MODEL_TRAM},
    {MODEL_FREIGHT, MODEL_FREIFLAT},
    {MODEL_STREAK, MODEL_STREAKC, MODEL_STREAKC},
    {MODEL_FREIGHT, MODEL_FREIFLAT, MODEL_FREIFLAT, MODEL_FREIFLAT, MODEL_FREIGHT},
    {MODEL_FREIGHT, MODEL_FREIFLAT, MODEL_FREIFLAT, MODEL_FREIFLAT, MODEL_FREIFLAT, MODEL_FREIFLAT},
    {MODEL_TRAM},
    {MODEL_STREAK},
};

void CTrain::CreateMissionTrain(CVector StartCoors, bool bDirection, UInt32 TrainConfig, CTrain **ppEngine,
                                CTrain **ppLastCarriage, Int32 Node, Int32 TrackType, bool bIsMissionTrain)
{
    Int32 CarriageIndex = 0, *pTrainConfig;
    CTrain *pTrainsToBeAdded[16];
    UInt32 NumTrainsToBeAdded = 0;

    if (Node < 0)
        Node = FindClosestTrackNode(StartCoors, &TrackType);
    float TrackDist = pTrackNodes[TrackType][Node].GetLengthFromStart();

    CTrain *pNewTrain, *pPreviousTrain = NULL;
    while (TrainConfigs[TrainConfig][CarriageIndex])
    {
        pNewTrain = new CTrain(TrainConfigs[TrainConfig][CarriageIndex], PERMANENT_VEHICLE);
        pNewTrain->GetMatrix().SetTranslate(0.0f, 0.0f, 0.0f);

        pNewTrain->SetStatus(STATUS_ABANDONED);
        pNewTrain->m_nVehicleFlags.bIsLocked = true;
        pNewTrain->CurrentNode = Node;
        pNewTrain->PositionOnTrack = TrackDist;
        pNewTrain->m_nTrainFlags.bMissionTrain = bIsMissionTrain;
        pNewTrain->m_nTrainFlags.bDirection = bDirection;
        pNewTrain->TrainType = TrackType;
        if (bIsMissionTrain)
            pNewTrain->m_nTrainFlags.bStopForStations = false;

        if (bIsMissionTrain && !pPreviousTrain)
        {
            pNewTrain->SetPosition(StartCoors);
            pNewTrain->FindPositionOnTrackFromCoors();
        }

        if (!pPreviousTrain)
            pNewTrain->OffsetFromLeader = 0.0f;
        else
        {
            if (bDirection == true)
            {
                float Offset = CModelInfo::GetColModel(pNewTrain->GetModelIndex()).GetBoundBoxMax().y -
                               CModelInfo::GetColModel(pNewTrain->GetModelIndex()).GetBoundBoxMin().y;
                pNewTrain->OffsetFromLeader = -Offset;
                TrackDist -= Offset;
            }
            else
            {
                float Offset = CModelInfo::GetColModel(pPreviousTrain->GetModelIndex()).GetBoundBoxMax().y -
                               CModelInfo::GetColModel(pPreviousTrain->GetModelIndex()).GetBoundBoxMin().y;
                pNewTrain->OffsetFromLeader = Offset;
                TrackDist += Offset;
            }
        }

        pTrainsToBeAdded[NumTrainsToBeAdded++] = pNewTrain;

        if (pPreviousTrain == NULL)
        {
            pNewTrain->m_nTrainFlags.bEngine = true;
            if (ppEngine)
                *ppEngine = pNewTrain;
        }
        else
        {
            pNewTrain->m_nTrainFlags.bEngine = false;
            pNewTrain->m_nVehicleFlags.bHasBeenOwnedByPlayer = true;
            pPreviousTrain->m_nTrainFlags.bCaboose = false;
        }
        pNewTrain->m_nTrainFlags.bCaboose = true;
        if (ppLastCarriage)
            *ppLastCarriage = pNewTrain;

        pNewTrain->pLinkedToForward = pPreviousTrain;
        if (pPreviousTrain)
            REGREF(pPreviousTrain, (CEntity **)&pNewTrain->pLinkedToForward);
        pNewTrain->pLinkedToBackward = NULL;

        if (pPreviousTrain)
        {
            pPreviousTrain->pLinkedToBackward = pNewTrain;
            REGREF(pNewTrain, (CEntity **)&pPreviousTrain->pLinkedToBackward);
        }

        pNewTrain->ProcessControl();
        pPreviousTrain = pNewTrain;
        CarriageIndex++;
    }

    for (Int32 C = NumTrainsToBeAdded - 1; C >= 0; C--)
    {
        CWorld::Remove(pTrainsToBeAdded[C]);
        CWorld::Add(pTrainsToBeAdded[C]);
    }

    if ((*ppEngine)->GetModelIndex() != MODEL_TRAM)
    {
        CPopulation::AddPedInCar(*ppEngine, true, -1, 0, false, false);
        if (*ppEngine && (*ppEngine)->pDriver)
            (*ppEngine)->pDriver->GetPedIntelligence()->SetPedDecisionMakerType(
                CDecisionMakerTypes::DECISION_MAKER_PED_EMPTY);
    }

    bool bPassenger = false;
    CTrain *pHead = *ppEngine;
    while (pHead)
    {
        if (pHead->GetModelIndex() == MODEL_STREAK)
        {
            bPassenger = true;
            break;
        }
        pHead = pHead->pLinkedToBackward;
    }
    for (pHead = *ppEngine; pHead; pHead = pHead->pLinkedToBackward)
        pHead->m_nTrainFlags.bHasPassengerCarriages = bPassenger;
}

void CTrain::RemoveMissionTrains()
{
    CVehiclePool &VehiclePool = CPools::GetVehiclePool();
    CVehicle *pVeh;

    Int32 i = VehiclePool.GetSize();
    while (i--)
    {
        pVeh = VehiclePool.GetSlot(i);
        if (pVeh && pVeh->GetBaseVehicleType() == VEHICLE_TYPE_TRAIN && pVeh != FindPlayerVehicle(-1, false) &&
            ((CTrain *)pVeh)->m_nTrainFlags.bMissionTrain)
        {
            CWorld::Remove(pVeh);
            delete pVeh;
        }
    }
}

void CTrain::RemoveOneMissionTrain(CTrain *pEngine)
{
    CTrain *pThisCar, *pNextCar;

    if (pEngine == NULL)
        return;

    pThisCar = pEngine;
    while (pThisCar)
    {
        pNextCar = pThisCar->pLinkedToBackward;
        CWorld::Remove(pThisCar);
        delete pThisCar;
        pThisCar = pNextCar;
    }
}

void CTrain::RemoveAllTrains()
{
    CVehiclePool &VehiclePool = CPools::GetVehiclePool();
    CVehicle *pVeh;

    Int32 i = VehiclePool.GetSize();
    while (i--)
    {
        pVeh = VehiclePool.GetSlot(i);
        if (pVeh && pVeh->GetBaseVehicleType() == VEHICLE_TYPE_TRAIN)
        {
            bool bPartOfPlayerTrain = false;
            CTrain *pTrain;

            for (pTrain = (CTrain *)pVeh; pTrain; pTrain = pTrain->pLinkedToForward)
                if (pTrain == FindPlayerVehicle(-1, false))
                    bPartOfPlayerTrain = true;
            for (pTrain = (CTrain *)pVeh; pTrain; pTrain = pTrain->pLinkedToBackward)
                if (pTrain == FindPlayerVehicle(-1, false))
                    bPartOfPlayerTrain = true;

            if (!bPartOfPlayerTrain)
            {
                CWorld::Remove(pVeh);
                delete pVeh;
            }
        }
    }
}

void CTrain::ReleaseMissionTrains()
{
    CVehiclePool &VehiclePool = CPools::GetVehiclePool();
    CVehicle *pVeh;
    CTrain *pTrain;

    Int32 i = VehiclePool.GetSize();
    while (i--)
    {
        pVeh = VehiclePool.GetSlot(i);
        if (pVeh && pVeh->GetBaseVehicleType() == VEHICLE_TYPE_TRAIN)
        {
            pTrain = (CTrain *)pVeh;
            if (pTrain != FindPlayerVehicle(-1, false))
                pTrain->m_nTrainFlags.bMissionTrain = false;
        }
    }
}

void CTrain::ReleaseOneMissionTrain(CTrain *pEngine)
{
    if (pEngine == NULL)
        return;

    while (pEngine)
    {
        pEngine->m_nTrainFlags.bMissionTrain = false;
        pEngine = pEngine->pLinkedToBackward;
    }
}

void CTrain::SetTrainSpeed(CTrain *pTrain, float NewSpeed)
{
    pTrain->LinearSpeed = NewSpeed / 50.0f;
    if (!pTrain->m_nTrainFlags.bDirection)
        pTrain->LinearSpeed = -pTrain->LinearSpeed;
}

void CTrain::SetTrainCruiseSpeed(CTrain *pTrain, float NewSpeed)
{
    pTrain->AutoPilot.CruiseSpeed = (UInt8)NewSpeed;
}

CTrain *CTrain::FindCaboose(CTrain *pEngine)
{
    CTrain *pTrain = pEngine;

    while (pTrain->pLinkedToBackward)
        pTrain = pTrain->pLinkedToBackward;
    return pTrain;
}

CTrain *CTrain::FindEngine(CTrain *pEngine)
{
    CTrain *pTrain = pEngine;

    while (pTrain->pLinkedToForward)
        pTrain = pTrain->pLinkedToForward;
    return pTrain;
}

CTrain *CTrain::FindCarriage(CTrain *pEngine, UInt8 CarriageNumber)
{
    CTrain *pTrain = pEngine;
    UInt8 CurrentCarriageNumber = 0;

    while (CurrentCarriageNumber < CarriageNumber)
    {
        pTrain = pTrain->pLinkedToBackward;
        if (pTrain == NULL)
            return NULL;
        CurrentCarriageNumber++;
    }
    return pTrain;
}

void CTrain::DoTrainGenerationAndRemoval()
{
    float CamFromTrackToCreateTrain, Dist;
    Int32 SearchFreq;
    static bool bPlayerNearStation;

    if (CTimer::GetTimeInMilliseconds() / PLAYER_NEAR_STATION_CHECK_MS !=
        CTimer::GetPreviousTimeInMilliseconds() / PLAYER_NEAR_STATION_CHECK_MS)
    {
        float Dist;
        bPlayerNearStation = false;
        for (Int32 S = 0; S < NUM_TRAIN_STATIONS; S++)
        {
            Dist = (aStationCoors[S] - FindPlayerCoors(-1)).Magnitude2D();
            if (Dist < PLAYER_NEAR_STATION_DIST)
                bPlayerNearStation = true;
        }
    }

    CamFromTrackToCreateTrain = 70.0f;
    SearchFreq = TRAIN_CREATE_CHECK_MS;
    if (bPlayerNearStation)
    {
        CamFromTrackToCreateTrain = 100.0f;
        SearchFreq = 1;
    }

    if (CTimer::GetTimeInMilliseconds() / SearchFreq != CTimer::GetPreviousTimeInMilliseconds() / SearchFreq)
    {
        bool bAllFarAway;
        bool bTrainPresent = false;
        CVehiclePool &VehPool = CPools::GetVehiclePool();
        CVehicle *pVehicle;
        int32 i = VehPool.GetSize();
        while (i--)
        {
            pVehicle = VehPool.GetSlot(i);
            if (pVehicle && pVehicle->GetVehicleType() == VEHICLE_TYPE_TRAIN &&
                ((CTrain *)pVehicle)->m_nTrainFlags.bEngine && !((CTrain *)pVehicle)->m_nTrainFlags.bMissionTrain)
            {
                bAllFarAway = true;
                CTrain *pTrain;
                for (pTrain = (CTrain *)pVehicle; pTrain; pTrain = pTrain->pLinkedToBackward)
                {
                    float Dist = (TheCamera.GetPosition() - pTrain->GetPosition()).Magnitude2D();
                    bAllFarAway &= pTrain != FindPlayerVehicle(-1, false) && Dist >= 220.0f;
                }
                if (bAllFarAway)
                {
                    CTrain *pTrain = (CTrain *)pVehicle;
                    while (pTrain)
                    {
                        CTrain *pNextWagon = pTrain->pLinkedToBackward;
                        CWorld::Remove(pTrain);
                        delete pTrain;
                        pTrain = pNextWagon;
                    }
                }
                bTrainPresent = true;
            }
        }

        if (bDisableRandomTrains)
            return;

        switch (GenTrain_Status)
        {
        case TGEN_NOTRAINPENDING:
            if (!bTrainPresent)
            {
                CVector Center = TheCamera.GetPosition();

                {
                    GenTrain_Track = TTYPE_MAIN;
                    GenTrain_GenerationNode = CGeneral::GetRandomNumber() % NumTrackNodes[GenTrain_Track];
                    CVector TrackCoors(pTrackNodes[GenTrain_Track][GenTrain_GenerationNode].GetCoorsX(),
                                       pTrackNodes[GenTrain_Track][GenTrain_GenerationNode].GetCoorsY(),
                                       pTrackNodes[GenTrain_Track][GenTrain_GenerationNode].GetCoorsZ());
                    Dist = (TrackCoors - Center).Magnitude2D();
                    if (Dist < CamFromTrackToCreateTrain)
                    {
                        // not where the train would appear out of a tunnel in view: the track's node in a tunnel while the
                        // player is outside any (and not well below the track)
                        if ((FindPlayerCoors(-1).z < TrackCoors.z + 6.0f) ||
                            (CCullZones::FindTunnelAttributesForCoors(FindPlayerCoors(-1)) &
                             (ATTRZONE_TUNNEL | ATTRZONE_TUNNELTRANSITION)) ||
                            !(CCullZones::FindTunnelAttributesForCoors(TrackCoors) & ATTRZONE_TUNNEL))
                        {
                            GenTrain_Direction = CGeneral::GetRandomNumber() & 1;
                            Int32 PreviousNode;
                            while (Dist < 170.0f)
                            {
                                PreviousNode = GenTrain_GenerationNode;
                                if (GenTrain_Direction)
                                {
                                    GenTrain_GenerationNode--;
                                    if (GenTrain_GenerationNode < 0)
                                        GenTrain_GenerationNode += NumTrackNodes[GenTrain_Track];
                                }
                                else
                                {
                                    GenTrain_GenerationNode++;
                                    GenTrain_GenerationNode = GenTrain_GenerationNode % NumTrackNodes[GenTrain_Track];
                                }
                                Dist = (CVector(pTrackNodes[GenTrain_Track][GenTrain_GenerationNode].GetCoorsX(),
                                                pTrackNodes[GenTrain_Track][GenTrain_GenerationNode].GetCoorsY(),
                                                pTrackNodes[GenTrain_Track][GenTrain_GenerationNode].GetCoorsZ()) -
                                        Center)
                                           .Magnitude2D();
                            }
                            GenTrain_Status = TGEN_TRAINPENDING;
                            static Int32 DeterministicTrainConfig;
                            DeterministicTrainConfig++;
                            DeterministicTrainConfig = DeterministicTrainConfig % 8;
                            GenTrain_TrainConfig = DeterministicTrainConfig;

                            if (Dist > 220.0f)
                            {
                                GenTrain_GenerationNode = PreviousNode;
                            }
                        }
                    }
                }

                if (GenTrain_Status == TGEN_NOTRAINPENDING && CWeather::WeatherRegion == WEATHERREGION_SF)
                {
                    GenTrain_Track = TTYPE_SF;
                    GenTrain_GenerationNode = CGeneral::GetRandomNumber() % NumTrackNodes[GenTrain_Track];
                    Dist = (CVector(pTrackNodes[GenTrain_Track][GenTrain_GenerationNode].GetCoorsX(),
                                    pTrackNodes[GenTrain_Track][GenTrain_GenerationNode].GetCoorsY(),
                                    pTrackNodes[GenTrain_Track][GenTrain_GenerationNode].GetCoorsZ()) -
                            Center)
                               .Magnitude2D();
                    if (Dist < CamFromTrackToCreateTrain)
                    {
                        GenTrain_Direction = CGeneral::GetRandomNumber() & 1;
                        while (Dist < 170.0f)
                        {
                            if (GenTrain_Direction)
                            {
                                GenTrain_GenerationNode--;
                                if (GenTrain_GenerationNode < 0)
                                    GenTrain_GenerationNode += NumTrackNodes[GenTrain_Track];
                            }
                            else
                            {
                                GenTrain_GenerationNode++;
                                GenTrain_GenerationNode = GenTrain_GenerationNode % NumTrackNodes[GenTrain_Track];
                            }
                            Dist = (CVector(pTrackNodes[GenTrain_Track][GenTrain_GenerationNode].GetCoorsX(),
                                            pTrackNodes[GenTrain_Track][GenTrain_GenerationNode].GetCoorsY(),
                                            pTrackNodes[GenTrain_Track][GenTrain_GenerationNode].GetCoorsZ()) -
                                    Center)
                                       .Magnitude2D();
                        }
                        if (Dist < 220.0f)
                        {
                            GenTrain_Status = TGEN_TRAINPENDING;
                            GenTrain_TrainConfig = 8 + CGeneral::GetRandomNumber() % 2;
                        }
                    }
                }
            }
            break;
        case TGEN_TRAINPENDING:
            Int32 *pCarriages = &TrainConfigs[GenTrain_TrainConfig][0];
            bool bAllInMem = true;
            while (*pCarriages)
            {
                if (!CStreaming::HasModelLoaded(*pCarriages))
                {
                    CStreaming::RequestModel(*pCarriages, STRFLAG_FORCE_LOAD);
                    bAllInMem = false;
                }
                pCarriages++;
            }
            if (bAllInMem)
            {
                CVector Center = TheCamera.GetPosition();
                if ((CVector(pTrackNodes[GenTrain_Track][GenTrain_GenerationNode].GetCoorsX(),
                             pTrackNodes[GenTrain_Track][GenTrain_GenerationNode].GetCoorsY(),
                             pTrackNodes[GenTrain_Track][GenTrain_GenerationNode].GetCoorsZ()) -
                     Center)
                        .Magnitude2D() > 60.0f)
                {
                    CTrain *pEngine;
                    CreateMissionTrain(CVector(0.0f, 0.0f, 0.0f), GenTrain_Direction, GenTrain_TrainConfig, &pEngine,
                                       NULL, GenTrain_GenerationNode, GenTrain_Track, false);
                    Int32 NewSpeed;
                    if (GenTrain_Track == TTYPE_MAIN)
                    {
                        NewSpeed = CGeneral::GetRandomNumber() % 30 + 15;
                        if ((CVector(pTrackNodes[GenTrain_Track][GenTrain_GenerationNode].GetCoorsX(),
                                     pTrackNodes[GenTrain_Track][GenTrain_GenerationNode].GetCoorsY(),
                                     pTrackNodes[GenTrain_Track][GenTrain_GenerationNode].GetCoorsZ()) -
                             CVector(2222.0f, -1750.0f, 0.0f))
                                .Magnitude2D() < 300.0f)
                            NewSpeed /= 2;
                    }
                    else
                        NewSpeed = CGeneral::GetRandomNumber() % 7 + 7;
                    float MaxSpeed;
                    pEngine->FindMaximumSpeedToStopAtStations(&MaxSpeed);
                    SetTrainSpeed(pEngine, MIN((float)NewSpeed, MaxSpeed));
                    SetTrainCruiseSpeed(pEngine, NewSpeed);
                }

                Int32 *pCarriages = &TrainConfigs[GenTrain_TrainConfig][0];
                while (*pCarriages)
                {
                    CStreaming::SetModelIsDeletable(*pCarriages);
                    CStreaming::SetModelTxdIsDeletable(*pCarriages);
                    pCarriages++;
                }
                GenTrain_Status = TGEN_NOTRAINPENDING;
            }
            break;
        }
    }
}

bool CTrain::IsRoomForPedToLeaveCar(uint32 nDoor, CVector *pvecCarJackOffset)
{
    return true;
}

void CTrain::FindPositionOnTrackFromCoors()
{
    Int32 TrackNode, OtherTrackNode;
    CVector Coors1, Coors2, TrainCoors, PointOnLine;
    float Length, DistAlongSegment;

    for (TrackNode = 0; TrackNode < NumTrackNodes[TrainType]; TrackNode++)
    {
        OtherTrackNode = (TrackNode + 1) % NumTrackNodes[TrainType];
        Coors1.x = pTrackNodes[TrainType][TrackNode].GetCoorsX();
        Coors1.y = pTrackNodes[TrainType][TrackNode].GetCoorsY();
        Coors1.z = 0.0f;
        Coors2.x = pTrackNodes[TrainType][OtherTrackNode].GetCoorsX();
        Coors2.y = pTrackNodes[TrainType][OtherTrackNode].GetCoorsY();
        Coors2.z = 0.0f;
        TrainCoors = GetPosition();
        TrainCoors.z = 0.0f;

        Length = (Coors1 - Coors2).Magnitude();
        DistAlongSegment = DotProduct(TrainCoors - Coors1, Coors2 - Coors1) / (Length * Length);
        if (DistAlongSegment > 0.001f && DistAlongSegment < 1.001f)
        {
            PointOnLine = Coors1 + (Coors2 - Coors1) * DistAlongSegment;
            if ((PointOnLine - TrainCoors).Magnitude() < 3.0f)
            {
                PositionOnTrack = pTrackNodes[TrainType][TrackNode].GetLengthFromStart() +
                                  (pTrackNodes[TrainType][OtherTrackNode].GetLengthFromStart() -
                                   pTrackNodes[TrainType][TrackNode].GetLengthFromStart()) *
                                      DistAlongSegment;
                float WagonLength = CModelInfo::GetColModel(GetModelIndex()).GetBoundBox().m_vecMax.y -
                                    CModelInfo::GetColModel(GetModelIndex()).GetBoundBox().m_vecMin.y;
                PositionOnTrack += WagonLength * -0.5f;
                if (PositionOnTrack < 0.0f)
                    PositionOnTrack += TotalLengthOfTrack[TrainType];

                LinearSpeed = m_vecMoveSpeed.Magnitude();
                bool bDir = (DotProduct(m_vecMoveSpeed, Coors2 - Coors1) > 0.0f);
                if (m_nTrainFlags.bDirection == bDir)
                    LinearSpeed = -LinearSpeed;
                return;
            }

            float light1 =
                CColTriangle::CalculateLighting(pTrackNodes[TrainType][TrackNode].GetLightingFromCollision(), 0.5f);
            float light2 = CColTriangle::CalculateLighting(
                pTrackNodes[TrainType][OtherTrackNode].GetLightingFromCollision(), 0.5f);
            m_lightingFromCollision = light1 + (light2 - light1) * DistAlongSegment;
        }
    }
}

CTrain *CTrain::FindNearestTrain(CVector Coors, bool bOnlyEngine)
{
    CVehiclePool &VehiclePool = CPools::GetVehiclePool();
    CVehicle *pResult = NULL, *pVeh;
    float NearestDist = 10000000.0f;

    Int32 i = VehiclePool.GetSize();
    while (i--)
    {
        pVeh = VehiclePool.GetSlot(i);
        if (pVeh && pVeh->GetBaseVehicleType() == VEHICLE_TYPE_TRAIN)
        {
            float Dist = (pVeh->GetPosition() - Coors).Magnitude2D();
            if (Dist < NearestDist && (!bOnlyEngine || ((CTrain *)pVeh)->m_nTrainFlags.bEngine))
            {
                NearestDist = Dist;
                pResult = pVeh;
            }
        }
    }
    return (CTrain *)pResult;
}

void CTrain::SetNewTrainPosition(CTrain *pEngine, CVector NewCoors)
{
    pEngine->SetPosition(NewCoors);
    pEngine->FindPositionOnTrackFromCoors();
}

void CTrain::Teleport(CVector NewCoors, Bool8 bClearOrientation)
{
    CWorld::Remove(this);

    SetPosition(NewCoors);
    if (bClearOrientation)
        SetOrientation(0.0f, 0.0f, 0.0f);

    SetMoveSpeed(0.0f, 0.0f, 0.0f);
    m_vecTurnSpeed = CVector(0.0f, 0.0f, 0.0f);

    CWorld::Add(this);
}

bool CTrain::FindSideStationIsOn()
{
    return m_nTrainFlags.bDirection;
}

bool CTrain::IsNextStationAllowed(CTrain *pTrain)
{
    float PosOnTrack;
    Int32 Station;
    eLevelName Level;
    CTrain *pEngine;

    pEngine = FindEngine(pTrain);
    PosOnTrack = pEngine->PositionOnTrack;
    FindNextStationPositionInDirection(pEngine->m_nTrainFlags.bDirection, PosOnTrack, &PosOnTrack, &Station);
    Level = CTheZones::GetLevelFromPosition(&aStationCoors[Station]);
    return Level <= CStats::GetStatValue(CITIES_PASSED) + 1.0f;
}

void CTrain::SkipToNextAllowedStation(CTrain *pTrain)
{
    CTrain *pEngine = FindEngine(pTrain);

    float PosOnTrack = pEngine->PositionOnTrack;
    Int32 Station;
    while (true)
    {
        FindNextStationPositionInDirection(pEngine->m_nTrainFlags.bDirection, PosOnTrack, &PosOnTrack, &Station);
        eLevelName Level = CTheZones::GetLevelFromPosition(&aStationCoors[Station]);
        // the level converted before the call (arm64's scvtf right after GetLevelFromPosition), as in IsNextStationAllowed
        if (Level <= CStats::GetStatValue(CITIES_PASSED) + 1.0f)
        {
            if (pEngine->m_nTrainFlags.bDirection)
            {
                pEngine->PositionOnTrack = PosOnTrack - 20.0f;
                pEngine->LinearSpeed = 0.1f;
            }
            else
            {
                pEngine->PositionOnTrack = PosOnTrack + 20.0f;
                pEngine->LinearSpeed = -0.1f;
            }

            CStreaming::LoadScene(aStationCoors[Station]);
            CStreaming::LoadAllRequestedModels(false);
            {
                float Distance = (aStationCoors[Station] - pEngine->GetPosition()).Magnitude2D();
                CGameLogic::PassTime((UInt32)(Distance / 20.0f + 23.0f));
            }
            return;
        }
    }
}

void CTrain::FindNextStationPositionInDirection(bool bDir, float PosOnTrack, float *pResultPosOnTrack, Int32 *pStation)
{
    Int32 Station;

    for (Station = 0; Station < NUM_TRAIN_STATIONS; Station++)
    {
        if (StationDist[Station] > PosOnTrack)
            break;
    }
    if (Station > 5)
        Station = 0;

    if (!bDir)
    {
        Station--;
        if (Station < 0)
            Station += NUM_TRAIN_STATIONS;
    }

    if (CMaths::Abs(PosOnTrack - StationDist[Station]) < 100.0f)
    {
        if (bDir)
            Station++;
        else
            Station--;
        if (Station < 0)
            Station += NUM_TRAIN_STATIONS;
        if (Station > 5)
            Station = 0;
    }

    *pStation = Station;
    *pResultPosOnTrack = StationDist[Station];
}
