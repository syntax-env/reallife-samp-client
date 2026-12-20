#include "carai.h"
#include "autopilot.h"
#include "carctrl.h"
#include "record.h"
#include "trafficlights.h"
#include "../Core/General.h"
#include "../Core/Pools.h"
#include "../Core/Timer.h"
#include "../Core/Wanted.h"
#include "../Core/player.h"
#include "../Event/Events.h"
#include "../Maths/Maths.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/PlayerPed.h"
#include "../Peds/PopCycle.h"
#include "../Peds/copped.h"
#include "../Renderer/zonecull.h"
#include "../Task/TaskAttack.h"
#include "../Task/TaskBasic.h"
#include "../Task/TaskCar.h"
#include "../Task/TaskCarAccessories.h"
#include "../Task/TaskEmergencyServices.h"
#include "../Task/TaskPolice.h"
#include "../Task/TaskTypes.h"
#include "../Vehicles/Heli.h"
#include "../Vehicles/Planes.h"
#include "../Vehicles/Vehicle.h"
#include "../Core/ModelIds.h"

// names ours, not the original's (unconfirmed):
#define STRAIGHT_LINE_DIST_MARGIN 5.0f  // added to AISwitchToStraightLineDistance before going back to the paths
#define HEAD_ON_RAM_DIST 40.0f  // a car heading at the player rams closer than this
#define PLAYER_CAR_STOPPED_SPEED 0.05f  // the player's car counts as stopped below this speed
#define COPS_GET_OUT_TIME_MS 2500  // cops get out after the player's car has been stopped this long...
#define COPS_GET_OUT_DIST 10.0f  // ...within this distance
#define COLLISION_NOT_STUCK_TIME_MS 500  // a car isn't stuck while it collided this recently
#define STUCK_SPEED 0.012f  // a car slower than this may be stuck...
#define STUCK_TIME_MS 1000  // ...for this long
#define STUCK_TIME_STOPFORCARS_MS 20000  // (plus up to 7.5 s from the RandomSeed) for a car that stops for cars
#define REVERSE_RETRY_TIME_MS 10000  // stuck again this soon after reversing tries the next way out
#define STOPPED_TOO_LONG_MS 30000  // a cruising car not moving this long switches to avoiding cars and reverses

const float CCarAI::ms_fAchievePointRadius = 3.0f;
const float CCarAI::ms_fAccurateAchievePointRadius = 1.0f;

float CCarAI::FindSwitchDistanceClose(CVehicle *pVehicle)
{
    return pVehicle->AutoPilot.AISwitchToStraightLineDistance;
}

float CCarAI::FindSwitchDistanceFar(CVehicle *pVehicle)
{
    if (pVehicle->GetIsLawEnforcer())
        return 50.0f;

    return pVehicle->AutoPilot.AISwitchToStraightLineDistance + STRAIGHT_LINE_DIST_MARGIN;
}

bool CCarAI::EntitiesGoHeadOn(CEntity *pEnt1, CEntity *pEnt2)
{
    CVector Diff = pEnt1->GetPosition() - pEnt2->GetPosition();
    Diff.Normalise();

    if (DotProduct(Diff, pEnt1->GetForward()) > -0.8f)
        return false;

    return DotProduct(Diff, pEnt2->GetForward()) >= 0.8f;
}

void CCarAI::BackToCruisingIfNoWantedLevel(CVehicle *pVehicle)
{
    if (pVehicle->GetIsLawEnforcer())
    {
        if (FindPlayerWanted(-1)->m_EverybodyBackOff ||
            (pVehicle->GetIsLawEnforcer() && (FindPlayerPed(-1)->GetWantedLevel() == WANTED_CLEAN ||
                                              FindPlayerWanted(-1)->PoliceBackOff() || CCullZones::NoPolice())))
        {
            CCarCtrl::JoinCarWithRoadSystem(pVehicle);
            pVehicle->AutoPilot.DrivingMode = CAutoPilot::DRIVINGMODE_STOPFORCARS;
            pVehicle->AutoPilot.Mission = CAutoPilot::MISSION_CRUISE;
            pVehicle->m_nVehicleFlags.bSirenOrAlarm = false;
            if (CCullZones::NoPolice())
                pVehicle->AutoPilot.Mission = CAutoPilot::MISSION_NONE;
        }
    }
}

void CCarAI::UpdateCarAI(CVehicle *pVehicle)
{
    float Distance, Vel;
    float dX1, dY1, dX2, dY2, Length1, Length2;
    float DeltaX, DeltaY, Length;

    if (pVehicle->AutoPilot.RecordingNumber >= 0 && !CVehicleRecording::bUseCarAI[pVehicle->AutoPilot.RecordingNumber])
        return;

    if (pVehicle->GetVehicleType() == VEHICLE_TYPE_HELI)
        return;

    if (pVehicle->AutoPilot.Mission == CAutoPilot::MISSION_PLANE_ATTACK_PLAYER_POLICE)
    {
        if (FindPlayerPed(-1)->GetWantedLevel() < WANTED_LEVEL3 || !FindPlayerVehicle(-1, false))
        {
            pVehicle->AutoPilot.Mission = CAutoPilot::MISSION_PLANE_FLYTOCOORS;
            pVehicle->AutoPilot.TargetCoors = CVector(-6000.0f, 10000.0f, 500.0f);
        }
    }

    if (pVehicle->GetIsLawEnforcer())
    {
        if (pVehicle->AutoPilot.Mission == CAutoPilot::MISSION_RAMPLAYER_FARAWAY ||
            pVehicle->AutoPilot.Mission == CAutoPilot::MISSION_RAMPLAYER_CLOSE ||
            pVehicle->AutoPilot.Mission == CAutoPilot::MISSION_BLOCKPLAYER_FARAWAY ||
            pVehicle->AutoPilot.Mission == CAutoPilot::MISSION_BLOCKPLAYER_CLOSE ||
            pVehicle->AutoPilot.Mission == CAutoPilot::MISSION_APPROACHPLAYER_FARAWAY ||
            pVehicle->AutoPilot.Mission == CAutoPilot::MISSION_APPROACHPLAYER_CLOSE ||
            pVehicle->AutoPilot.Mission == CAutoPilot::MISSION_KILLPED_FARAWAY ||
            pVehicle->AutoPilot.Mission == CAutoPilot::MISSION_KILLPED_CLOSE)
        {
            pVehicle->AutoPilot.CruiseSpeed = FindPoliceCarSpeedForWantedLevel(pVehicle);
        }
    }

    switch (pVehicle->GetStatus())
    {
    case STATUS_SIMPLE:
    case STATUS_PHYSICS:
    case STATUS_GHOST:
        switch (pVehicle->AutoPilot.Mission)
        {
        case CAutoPilot::MISSION_RAMPLAYER_FARAWAY:
            Distance = CMaths::Sqrt((FindPlayerCoors(-1).x - pVehicle->GetPosition().x) *
                                        (FindPlayerCoors(-1).x - pVehicle->GetPosition().x) +
                                    (FindPlayerCoors(-1).y - pVehicle->GetPosition().y) *
                                        (FindPlayerCoors(-1).y - pVehicle->GetPosition().y));
            if (Distance < FindSwitchDistanceClose(pVehicle) ||
                (EntitiesGoHeadOn(FindPlayerEntity(-1), pVehicle) && Distance < HEAD_ON_RAM_DIST))
            {
                pVehicle->AutoPilot.Mission = CAutoPilot::MISSION_RAMPLAYER_CLOSE;
                if (pVehicle->UsesSiren())
                    pVehicle->m_nVehicleFlags.bSirenOrAlarm = true;
            }
            BackToCruisingIfNoWantedLevel(pVehicle);
            break;
        case CAutoPilot::MISSION_RAMPLAYER_CLOSE:
            Distance = CMaths::Sqrt((FindPlayerCoors(-1).x - pVehicle->GetPosition().x) *
                                        (FindPlayerCoors(-1).x - pVehicle->GetPosition().x) +
                                    (FindPlayerCoors(-1).y - pVehicle->GetPosition().y) *
                                        (FindPlayerCoors(-1).y - pVehicle->GetPosition().y));
            if (Distance > FindSwitchDistanceFar(pVehicle))
            {
                if (!CCarCtrl::JoinCarWithRoadSystemGotoCoors(pVehicle, FindPlayerCoors(-1), true, false))
                {
                    pVehicle->AutoPilot.Mission = CAutoPilot::MISSION_RAMPLAYER_FARAWAY;
                    pVehicle->m_nVehicleFlags.bSirenOrAlarm = false;
                    pVehicle->m_cHorn = 0;
                }
            }
            else
            {
                if (FindPlayerVehicle(-1, false) && pVehicle->GetHasCollidedWith(FindPlayerVehicle(-1, false)))
                {
                    if (pVehicle->AutoPilot.TempAction != CAutoPilot::TEMPACT_TURNLEFT &&
                        pVehicle->AutoPilot.TempAction != CAutoPilot::TEMPACT_TURNRIGHT)
                    {
                        if (FindPlayerVehicle(-1, false)->GetMoveSpeed().Magnitude() < PLAYER_CAR_STOPPED_SPEED)
                        {
                            pVehicle->AutoPilot.TempAction = CAutoPilot::TEMPACT_REVERSE;
                            pVehicle->AutoPilot.TempActionFinish = CTimer::GetTimeInMilliseconds() + 800;
                        }
                        else
                        {
                            pVehicle->AutoPilot.TempAction = CAutoPilot::TEMPACT_REVERSE;
                            pVehicle->AutoPilot.TempActionFinish = CTimer::GetTimeInMilliseconds() + 50;
                        }
                    }
                }

                if (FindPlayerVehicle(-1, false) &&
                    FindPlayerVehicle(-1, false)->GetMoveSpeed().Magnitude() < PLAYER_CAR_STOPPED_SPEED)
                    pVehicle->GetOutOfCarTimer += CTimer::GetTimeStep() * (1000.0f / 60.0f);
                else
                    pVehicle->GetOutOfCarTimer = 0;

                if (!FindPlayerVehicle(-1, false) || FindPlayerVehicle(-1, false)->IsUpsideDown() ||
                    (FindPlayerVehicle(-1, false)->GetMoveSpeed().Magnitude() < PLAYER_CAR_STOPPED_SPEED &&
                     pVehicle->GetOutOfCarTimer > COPS_GET_OUT_TIME_MS))
                {
                    if (pVehicle->GetIsLawEnforcer() &&
                        (pVehicle->GetModelIndex() != MODEL_RHINO || pVehicle->RandomSeed > 10000) &&
                        Distance < COPS_GET_OUT_DIST)
                    {
                        TellOccupantsToLeaveCar(pVehicle);
                        pVehicle->AutoPilot.CruiseSpeed = 0;
                        pVehicle->AutoPilot.Mission = CAutoPilot::MISSION_NONE;
                        if (FindPlayerPed(-1)->GetWantedLevel() <= WANTED_LEVEL1)
                            pVehicle->m_nVehicleFlags.bSirenOrAlarm = false;
                    }
                }
            }
            if (pVehicle->GetIsLawEnforcer())
            {
                MellowOutChaseSpeed(pVehicle);
                BackToCruisingIfNoWantedLevel(pVehicle);
            }
            break;
        case CAutoPilot::MISSION_BLOCKPLAYER_FARAWAY:
            Distance = CMaths::Sqrt((FindPlayerCoors(-1).x - pVehicle->GetPosition().x) *
                                        (FindPlayerCoors(-1).x - pVehicle->GetPosition().x) +
                                    (FindPlayerCoors(-1).y - pVehicle->GetPosition().y) *
                                        (FindPlayerCoors(-1).y - pVehicle->GetPosition().y));
            if (Distance < FindSwitchDistanceClose(pVehicle) ||
                (EntitiesGoHeadOn(FindPlayerEntity(-1), pVehicle) && Distance < HEAD_ON_RAM_DIST))
            {
                pVehicle->AutoPilot.Mission = CAutoPilot::MISSION_BLOCKPLAYER_CLOSE;
                if (pVehicle->UsesSiren())
                    pVehicle->m_nVehicleFlags.bSirenOrAlarm = true;
            }
            BackToCruisingIfNoWantedLevel(pVehicle);
            break;
        case CAutoPilot::MISSION_BLOCKPLAYER_CLOSE:
            Distance = CMaths::Sqrt((FindPlayerCoors(-1).x - pVehicle->GetPosition().x) *
                                        (FindPlayerCoors(-1).x - pVehicle->GetPosition().x) +
                                    (FindPlayerCoors(-1).y - pVehicle->GetPosition().y) *
                                        (FindPlayerCoors(-1).y - pVehicle->GetPosition().y));
            if (Distance > FindSwitchDistanceFar(pVehicle))
            {
                if (!CCarCtrl::JoinCarWithRoadSystemGotoCoors(pVehicle, FindPlayerCoors(-1), true, false))
                {
                    pVehicle->AutoPilot.Mission = CAutoPilot::MISSION_BLOCKPLAYER_FARAWAY;
                    pVehicle->m_nVehicleFlags.bSirenOrAlarm = false;
                    pVehicle->m_cHorn = 0;
                }
            }
            else
            {
                if (FindPlayerVehicle(-1, false) && FindPlayerVehicle(-1, false)->GetMoveSpeed().Magnitude() < 0.04f)
                    pVehicle->GetOutOfCarTimer += CTimer::GetTimeStep() * (1000.0f / 60.0f);
                else
                    pVehicle->GetOutOfCarTimer = 0;

                if (!FindPlayerVehicle(-1, false) || FindPlayerVehicle(-1, false)->IsUpsideDown() ||
                    (FindPlayerVehicle(-1, false)->GetMoveSpeed().Magnitude() < 0.04f &&
                     pVehicle->GetOutOfCarTimer > COPS_GET_OUT_TIME_MS))
                {
                    if (pVehicle->GetIsLawEnforcer() &&
                        (pVehicle->GetModelIndex() != MODEL_RHINO || pVehicle->RandomSeed > 10000) &&
                        Distance < COPS_GET_OUT_DIST)
                    {
                        TellOccupantsToLeaveCar(pVehicle);
                        pVehicle->AutoPilot.CruiseSpeed = 0;
                        pVehicle->AutoPilot.Mission = CAutoPilot::MISSION_NONE;
                        if (FindPlayerPed(-1)->GetWantedLevel() <= WANTED_LEVEL1)
                            pVehicle->m_nVehicleFlags.bSirenOrAlarm = false;
                    }
                }
            }
            if (pVehicle->GetIsLawEnforcer())
            {
                MellowOutChaseSpeed(pVehicle);
                BackToCruisingIfNoWantedLevel(pVehicle);
            }
            break;
        case CAutoPilot::MISSION_GOTOCOORDINATES:
            Distance = CMaths::Sqrt((pVehicle->AutoPilot.TargetCoors.x - pVehicle->GetPosition().x) *
                                        (pVehicle->AutoPilot.TargetCoors.x - pVehicle->GetPosition().x) +
                                    (pVehicle->AutoPilot.TargetCoors.y - pVehicle->GetPosition().y) *
                                        (pVehicle->AutoPilot.TargetCoors.y - pVehicle->GetPosition().y));
            if (Distance < pVehicle->AutoPilot.AISwitchToStraightLineDistance)
                pVehicle->AutoPilot.Mission = CAutoPilot::MISSION_GOTOCOORDINATES_STRAIGHTLINE;
            break;
        case CAutoPilot::MISSION_GOTOCOORDINATES_ACCURATE:
            Distance = CMaths::Sqrt((pVehicle->AutoPilot.TargetCoors.x - pVehicle->GetPosition().x) *
                                        (pVehicle->AutoPilot.TargetCoors.x - pVehicle->GetPosition().x) +
                                    (pVehicle->AutoPilot.TargetCoors.y - pVehicle->GetPosition().y) *
                                        (pVehicle->AutoPilot.TargetCoors.y - pVehicle->GetPosition().y));
            if (Distance < pVehicle->AutoPilot.AISwitchToStraightLineDistance)
                pVehicle->AutoPilot.Mission = CAutoPilot::MISSION_GOTOCOORDINATES_STRAIGHTLINE_ACCURATE;
            break;
        case CAutoPilot::MISSION_GOTOCOORDINATES_STRAIGHTLINE:
            Distance = CMaths::Sqrt((pVehicle->AutoPilot.TargetCoors.x - pVehicle->GetPosition().x) *
                                        (pVehicle->AutoPilot.TargetCoors.x - pVehicle->GetPosition().x) +
                                    (pVehicle->AutoPilot.TargetCoors.y - pVehicle->GetPosition().y) *
                                        (pVehicle->AutoPilot.TargetCoors.y - pVehicle->GetPosition().y));
            if (Distance < ms_fAchievePointRadius)
            {
                pVehicle->AutoPilot.Mission = CAutoPilot::MISSION_NONE;
                pVehicle->AutoPilot.TempAction = CAutoPilot::TEMPACT_NONE;
            }
            else if (Distance > pVehicle->AutoPilot.AISwitchToStraightLineDistance + STRAIGHT_LINE_DIST_MARGIN &&
                     EVERY_N_FRAMES(8))
            {
                pVehicle->AutoPilot.TempAction = CAutoPilot::TEMPACT_NONE;
                if (CCarCtrl::JoinCarWithRoadSystemGotoCoors(pVehicle, pVehicle->AutoPilot.TargetCoors, true, false))
                    pVehicle->AutoPilot.Mission = CAutoPilot::MISSION_GOTOCOORDINATES_STRAIGHTLINE;
                else
                    pVehicle->AutoPilot.Mission = CAutoPilot::MISSION_GOTOCOORDINATES;
            }
            break;
        case CAutoPilot::MISSION_GOTOCOORDINATES_STRAIGHTLINE_ACCURATE:
            Distance = CMaths::Sqrt((pVehicle->AutoPilot.TargetCoors.x - pVehicle->GetPosition().x) *
                                        (pVehicle->AutoPilot.TargetCoors.x - pVehicle->GetPosition().x) +
                                    (pVehicle->AutoPilot.TargetCoors.y - pVehicle->GetPosition().y) *
                                        (pVehicle->AutoPilot.TargetCoors.y - pVehicle->GetPosition().y));
            if (Distance < ms_fAccurateAchievePointRadius)
            {
                pVehicle->AutoPilot.Mission = CAutoPilot::MISSION_NONE;
                pVehicle->AutoPilot.TempAction = CAutoPilot::TEMPACT_NONE;
                if (pVehicle->m_nVehicleFlags.bParking)
                {
                    TellOccupantsToLeaveCar(pVehicle);
                    pVehicle->m_nVehicleFlags.bParking = false;
                }
            }
            else if (Distance > pVehicle->AutoPilot.AISwitchToStraightLineDistance + STRAIGHT_LINE_DIST_MARGIN &&
                     EVERY_N_FRAMES(8))
            {
                pVehicle->AutoPilot.TempAction = CAutoPilot::TEMPACT_NONE;
                if (CCarCtrl::JoinCarWithRoadSystemGotoCoors(pVehicle, pVehicle->AutoPilot.TargetCoors, true, false))
                    pVehicle->AutoPilot.Mission = CAutoPilot::MISSION_GOTOCOORDINATES_STRAIGHTLINE_ACCURATE;
                else
                    pVehicle->AutoPilot.Mission = CAutoPilot::MISSION_GOTOCOORDINATES_ACCURATE;
            }
            break;
        case CAutoPilot::MISSION_RAMCAR_FARAWAY:
            if (pVehicle->AutoPilot.pTargetEntity)
            {
                Distance =
                    CMaths::Sqrt((pVehicle->AutoPilot.pTargetEntity->GetPosition().x - pVehicle->GetPosition().x) *
                                     (pVehicle->AutoPilot.pTargetEntity->GetPosition().x - pVehicle->GetPosition().x) +
                                 (pVehicle->AutoPilot.pTargetEntity->GetPosition().y - pVehicle->GetPosition().y) *
                                     (pVehicle->AutoPilot.pTargetEntity->GetPosition().y - pVehicle->GetPosition().y));
                if (Distance < FindSwitchDistanceClose(pVehicle))
                    pVehicle->AutoPilot.Mission = CAutoPilot::MISSION_RAMCAR_CLOSE;
            }
            else
            {
                pVehicle->AutoPilot.Mission = CAutoPilot::MISSION_NONE;
            }
            break;
        case CAutoPilot::MISSION_RAMCAR_CLOSE:
            if (pVehicle->AutoPilot.pTargetEntity)
            {
                if (pVehicle->AutoPilot.pTargetEntity == FindPlayerVehicle(-1, false))
                    BackToCruisingIfNoWantedLevel(pVehicle);
                Distance =
                    CMaths::Sqrt((pVehicle->AutoPilot.pTargetEntity->GetPosition().x - pVehicle->GetPosition().x) *
                                     (pVehicle->AutoPilot.pTargetEntity->GetPosition().x - pVehicle->GetPosition().x) +
                                 (pVehicle->AutoPilot.pTargetEntity->GetPosition().y - pVehicle->GetPosition().y) *
                                     (pVehicle->AutoPilot.pTargetEntity->GetPosition().y - pVehicle->GetPosition().y));
                if (Distance > FindSwitchDistanceFar(pVehicle))
                {
                    pVehicle->AutoPilot.Mission = CAutoPilot::MISSION_RAMCAR_FARAWAY;
                    CCarCtrl::JoinCarWithRoadSystem(pVehicle);
                }
                else if (pVehicle->GetHasCollidedWith(pVehicle->AutoPilot.pTargetEntity))
                {
                    if (pVehicle->GetMoveSpeed().Magnitude() < 0.04f)
                    {
                        pVehicle->AutoPilot.TempAction = CAutoPilot::TEMPACT_REVERSE;
                        pVehicle->AutoPilot.TempActionFinish = CTimer::GetTimeInMilliseconds() + 800;
                    }
                }
            }
            else
            {
                pVehicle->AutoPilot.Mission = CAutoPilot::MISSION_CRUISE;
            }
            break;
        case CAutoPilot::MISSION_BLOCKCAR_FARAWAY:
            if (!pVehicle->AutoPilot.pTargetEntity)
            {
                pVehicle->AutoPilot.Mission = CAutoPilot::MISSION_NONE;
                break;
            }
            Distance =
                CMaths::Sqrt((pVehicle->AutoPilot.pTargetEntity->GetPosition().x - pVehicle->GetPosition().x) *
                                 (pVehicle->AutoPilot.pTargetEntity->GetPosition().x - pVehicle->GetPosition().x) +
                             (pVehicle->AutoPilot.pTargetEntity->GetPosition().y - pVehicle->GetPosition().y) *
                                 (pVehicle->AutoPilot.pTargetEntity->GetPosition().y - pVehicle->GetPosition().y));
            if (Distance < FindSwitchDistanceClose(pVehicle))
            {
                pVehicle->AutoPilot.Mission = CAutoPilot::MISSION_BLOCKCAR_CLOSE;
                if (pVehicle->UsesSiren())
                    pVehicle->m_nVehicleFlags.bSirenOrAlarm = true;
            }
            break;
        case CAutoPilot::MISSION_BLOCKCAR_CLOSE:
            if (!pVehicle->AutoPilot.pTargetEntity)
            {
                pVehicle->AutoPilot.Mission = CAutoPilot::MISSION_NONE;
                break;
            }
            Distance =
                CMaths::Sqrt((pVehicle->AutoPilot.pTargetEntity->GetPosition().x - pVehicle->GetPosition().x) *
                                 (pVehicle->AutoPilot.pTargetEntity->GetPosition().x - pVehicle->GetPosition().x) +
                             (pVehicle->AutoPilot.pTargetEntity->GetPosition().y - pVehicle->GetPosition().y) *
                                 (pVehicle->AutoPilot.pTargetEntity->GetPosition().y - pVehicle->GetPosition().y));
            if (Distance > FindSwitchDistanceFar(pVehicle))
            {
                pVehicle->AutoPilot.Mission = CAutoPilot::MISSION_BLOCKCAR_FARAWAY;
                pVehicle->m_nVehicleFlags.bSirenOrAlarm = false;
                pVehicle->m_cHorn = 0;
                CCarCtrl::JoinCarWithRoadSystem(pVehicle);
            }
            break;
        case CAutoPilot::MISSION_FOLLOWCAR_FARAWAY:
            if (pVehicle->AutoPilot.pTargetEntity)
            {
                Distance =
                    CMaths::Sqrt((pVehicle->AutoPilot.pTargetEntity->GetPosition().x - pVehicle->GetPosition().x) *
                                     (pVehicle->AutoPilot.pTargetEntity->GetPosition().x - pVehicle->GetPosition().x) +
                                 (pVehicle->AutoPilot.pTargetEntity->GetPosition().y - pVehicle->GetPosition().y) *
                                     (pVehicle->AutoPilot.pTargetEntity->GetPosition().y - pVehicle->GetPosition().y));
                if (Distance < FindSwitchDistanceClose(pVehicle))
                    pVehicle->AutoPilot.Mission = CAutoPilot::MISSION_FOLLOWCAR_CLOSE;
            }
            else
            {
                pVehicle->AutoPilot.Mission = CAutoPilot::MISSION_NONE;
            }
            break;
        case CAutoPilot::MISSION_FOLLOWCAR_CLOSE:
            if (!pVehicle->AutoPilot.pTargetEntity)
            {
                pVehicle->AutoPilot.Mission = CAutoPilot::MISSION_NONE;
                break;
            }
            Distance =
                CMaths::Sqrt((pVehicle->AutoPilot.pTargetEntity->GetPosition().x - pVehicle->GetPosition().x) *
                                 (pVehicle->AutoPilot.pTargetEntity->GetPosition().x - pVehicle->GetPosition().x) +
                             (pVehicle->AutoPilot.pTargetEntity->GetPosition().y - pVehicle->GetPosition().y) *
                                 (pVehicle->AutoPilot.pTargetEntity->GetPosition().y - pVehicle->GetPosition().y));
            if (Distance > FindSwitchDistanceFar(pVehicle))
            {
                pVehicle->AutoPilot.Mission = CAutoPilot::MISSION_FOLLOWCAR_FARAWAY;
                CCarCtrl::JoinCarWithRoadSystem(pVehicle);
            }
            break;
        case CAutoPilot::MISSION_SLOWLY_DRIVE_TOWARDS_PLAYER_1:
            Distance = CMaths::Sqrt((pVehicle->AutoPilot.TargetCoors.x - pVehicle->GetPosition().x) *
                                        (pVehicle->AutoPilot.TargetCoors.x - pVehicle->GetPosition().x) +
                                    (pVehicle->AutoPilot.TargetCoors.y - pVehicle->GetPosition().y) *
                                        (pVehicle->AutoPilot.TargetCoors.y - pVehicle->GetPosition().y));
            if (Distance < 1.5f)
                pVehicle->AutoPilot.Mission = CAutoPilot::MISSION_SLOWLY_DRIVE_TOWARDS_PLAYER_2;
            BackToCruisingIfNoWantedLevel(pVehicle);
            break;
        case CAutoPilot::MISSION_SLOWLY_DRIVE_TOWARDS_PLAYER_2:
            Distance = CMaths::Sqrt((FindPlayerCoors(-1).x - pVehicle->GetPosition().x) *
                                        (FindPlayerCoors(-1).x - pVehicle->GetPosition().x) +
                                    (FindPlayerCoors(-1).y - pVehicle->GetPosition().y) *
                                        (FindPlayerCoors(-1).y - pVehicle->GetPosition().y));
            if (Distance < 13.0f)
            {
                TellOccupantsToLeaveCar(pVehicle);
                pVehicle->AutoPilot.CruiseSpeed = 0;
                pVehicle->AutoPilot.Mission = CAutoPilot::MISSION_STOP_FOREVER;
            }
            if (Distance > 70.0f || FindPlayerWanted(-1)->m_EverybodyBackOff ||
                (pVehicle->GetIsLawEnforcer() && (FindPlayerPed(-1)->GetWantedLevel() == WANTED_CLEAN ||
                                                  FindPlayerWanted(-1)->PoliceBackOff() || CCullZones::NoPolice())))
            {
                TellOccupantsToLeaveCar(pVehicle);
                pVehicle->AutoPilot.CruiseSpeed = 0;
                pVehicle->AutoPilot.Mission = CAutoPilot::MISSION_STOP_FOREVER;
            }
            break;
        case CAutoPilot::MISSION_BLOCKPLAYER_FORWARDANDBACK:
            DeltaX = FindPlayerCoors(-1).x - pVehicle->GetPosition().x;
            DeltaY = FindPlayerCoors(-1).y - pVehicle->GetPosition().y;

            Length = MAX(CMaths::Sqrt(DeltaX * DeltaX + DeltaY * DeltaY), 0.001f);
            DeltaX /= Length;
            DeltaY /= Length;

            if (!FindPlayerVehicle(-1, false) ||
                DeltaX * FindPlayerSpeed(-1).x + DeltaY * FindPlayerSpeed(-1).y > 0.05f)
            {
                pVehicle->AutoPilot.Mission = CAutoPilot::MISSION_BLOCKPLAYER_CLOSE;
            }
            BackToCruisingIfNoWantedLevel(pVehicle);
            break;
        case CAutoPilot::MISSION_BOAT_ATTACKPLAYER:
            if (pVehicle->GetIsLawEnforcer())
            {
                if (!FindPlayerVehicle(-1, false))
                    pVehicle->AutoPilot.Mission = CAutoPilot::MISSION_BOAT_CIRCLEPLAYER;
                MellowOutChaseSpeedBoat(pVehicle);
                BackToCruisingIfNoWantedLevel(pVehicle);
            }
            break;
        case CAutoPilot::MISSION_BOAT_CIRCLEPLAYER:
            if (pVehicle->GetIsLawEnforcer())
            {
                if (FindPlayerVehicle(-1, false))
                    pVehicle->AutoPilot.Mission = CAutoPilot::MISSION_BOAT_ATTACKPLAYER;
                pVehicle->AutoPilot.CruiseSpeed = 10;
                BackToCruisingIfNoWantedLevel(pVehicle);
            }
            break;
        case CAutoPilot::MISSION_KILLPED_FARAWAY:
            if (pVehicle->AutoPilot.pTargetEntity)
            {
                Distance =
                    CMaths::Sqrt((pVehicle->AutoPilot.pTargetEntity->GetPosition().x - pVehicle->GetPosition().x) *
                                     (pVehicle->AutoPilot.pTargetEntity->GetPosition().x - pVehicle->GetPosition().x) +
                                 (pVehicle->AutoPilot.pTargetEntity->GetPosition().y - pVehicle->GetPosition().y) *
                                     (pVehicle->AutoPilot.pTargetEntity->GetPosition().y - pVehicle->GetPosition().y));
                if (Distance < FindSwitchDistanceClose(pVehicle))
                    pVehicle->AutoPilot.Mission = CAutoPilot::MISSION_KILLPED_CLOSE;
            }
            else
            {
                pVehicle->AutoPilot.Mission = CAutoPilot::MISSION_NONE;
            }
            break;
        case CAutoPilot::MISSION_KILLPED_CLOSE:
            if (!pVehicle->AutoPilot.pTargetEntity)
            {
                pVehicle->AutoPilot.Mission = CAutoPilot::MISSION_NONE;
                break;
            }
            Distance =
                CMaths::Sqrt((pVehicle->AutoPilot.pTargetEntity->GetPosition().x - pVehicle->GetPosition().x) *
                                 (pVehicle->AutoPilot.pTargetEntity->GetPosition().x - pVehicle->GetPosition().x) +
                             (pVehicle->AutoPilot.pTargetEntity->GetPosition().y - pVehicle->GetPosition().y) *
                                 (pVehicle->AutoPilot.pTargetEntity->GetPosition().y - pVehicle->GetPosition().y));
            if (Distance > FindSwitchDistanceFar(pVehicle))
            {
                pVehicle->AutoPilot.Mission = CAutoPilot::MISSION_KILLPED_FARAWAY;
                CCarCtrl::JoinCarWithRoadSystem(pVehicle);
            }
            break;
        case CAutoPilot::MISSION_APPROACHPLAYER_FARAWAY:
            Distance = CMaths::Sqrt((FindPlayerCoors(-1).x - pVehicle->GetPosition().x) *
                                        (FindPlayerCoors(-1).x - pVehicle->GetPosition().x) +
                                    (FindPlayerCoors(-1).y - pVehicle->GetPosition().y) *
                                        (FindPlayerCoors(-1).y - pVehicle->GetPosition().y));
            if (Distance < FindSwitchDistanceClose(pVehicle))
            {
                pVehicle->AutoPilot.Mission = CAutoPilot::MISSION_APPROACHPLAYER_CLOSE;
                if (pVehicle->UsesSiren())
                    pVehicle->m_nVehicleFlags.bSirenOrAlarm = true;
            }
            BackToCruisingIfNoWantedLevel(pVehicle);
            break;
        case CAutoPilot::MISSION_APPROACHPLAYER_CLOSE:
        {
            Distance = CMaths::Sqrt((FindPlayerCoors(-1).x - pVehicle->GetPosition().x) *
                                        (FindPlayerCoors(-1).x - pVehicle->GetPosition().x) +
                                    (FindPlayerCoors(-1).y - pVehicle->GetPosition().y) *
                                        (FindPlayerCoors(-1).y - pVehicle->GetPosition().y));
            if (Distance > FindSwitchDistanceFar(pVehicle))
            {
                if (!CCarCtrl::JoinCarWithRoadSystemGotoCoors(pVehicle, FindPlayerCoors(-1), true, false))
                {
                    pVehicle->AutoPilot.Mission = CAutoPilot::MISSION_APPROACHPLAYER_FARAWAY;
                    pVehicle->m_nVehicleFlags.bSirenOrAlarm = false;
                    pVehicle->m_cHorn = 0;
                }
            }
            else
            {
                if (FindPlayerVehicle(-1, false) &&
                    FindPlayerVehicle(-1, false)->GetMoveSpeed().Magnitude() < PLAYER_CAR_STOPPED_SPEED)
                    pVehicle->GetOutOfCarTimer += CTimer::GetTimeElapsedInMilliseconds();
                else
                    pVehicle->GetOutOfCarTimer = 0;

                float fStaticTimeToGetOut = 2500.0f;
                if (pVehicle->GetModelIndex() == MODEL_COPBIKE)
                    fStaticTimeToGetOut = 20000.0f;

                // the original's & between two bools, not && (&& is 16 bytes longer on both builds): no side
                // effects, so it means the same
                if ((!FindPlayerVehicle(-1, false) || FindPlayerVehicle(-1, false)->IsUpsideDown() ||
                     pVehicle->GetOutOfCarTimer > fStaticTimeToGetOut) &&
                    (Distance < COPS_GET_OUT_DIST & pVehicle->GetIsLawEnforcer()))
                {
                    TellOccupantsToLeaveCar(pVehicle);
                    pVehicle->AutoPilot.CruiseSpeed = 0;
                    pVehicle->AutoPilot.Mission = CAutoPilot::MISSION_NONE;
                    if (FindPlayerPed(-1)->GetWantedLevel() <= WANTED_LEVEL1)
                        pVehicle->m_nVehicleFlags.bSirenOrAlarm = false;
                }
                else if (pVehicle->GetModelIndex() == MODEL_COPBIKE)
                {
                    if (pVehicle->pDriver)
                    {
                        bool bAddNewTask = true;
                        CTask *pTaskPrimary = pVehicle->pDriver->GetPedIntelligence()->GetTaskPrimary();
                        if (pTaskPrimary)
                        {
                            if (pTaskPrimary->GetTaskType() == CTaskTypes::TASK_COMPLEX_SEQUENCE)
                            {
                                CTaskComplexSequence *pTaskSeq = (CTaskComplexSequence *)pTaskPrimary;
                                if (pTaskSeq->Contains(CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER) ||
                                    pTaskSeq->Contains(CTaskTypes::TASK_SIMPLE_GANG_DRIVEBY))
                                    bAddNewTask = false;
                            }
                        }
                        if (bAddNewTask)
                        {
                            CTaskComplexSequence *pTaskSeq = new CTaskComplexSequence();
                            pTaskSeq->AddTask(new CTaskComplexEnterCarAsDriver(pVehicle));
                            pTaskSeq->AddTask(new CTaskSimpleGangDriveBy(FindPlayerPed(-1), NULL, 50.0f, 50,
                                                                         DRIVEBY_AI_ALL_DIRN, false));
                            CEventScriptCommand eventScriptCommand(CTaskManager::TASK_PRIORITY_PRIMARY, pTaskSeq,
                                                                   false);
                            pVehicle->pDriver->GetPedIntelligence()->AddEvent(eventScriptCommand, false);
                            pVehicle->pDriver->SetCurrentWeapon(WEAPONTYPE_PISTOL);
                        }
                    }
                }
            }
            if (pVehicle->GetIsLawEnforcer())
                MellowOutChaseSpeed(pVehicle);
            BackToCruisingIfNoWantedLevel(pVehicle);
            break;
        }
        case CAutoPilot::MISSION_DO_DRIVEBY_FARAWAY:
            if (pVehicle->AutoPilot.pTargetEntity)
            {
                Distance =
                    CMaths::Sqrt((pVehicle->AutoPilot.pTargetEntity->GetPosition().x - pVehicle->GetPosition().x) *
                                     (pVehicle->AutoPilot.pTargetEntity->GetPosition().x - pVehicle->GetPosition().x) +
                                 (pVehicle->AutoPilot.pTargetEntity->GetPosition().y - pVehicle->GetPosition().y) *
                                     (pVehicle->AutoPilot.pTargetEntity->GetPosition().y - pVehicle->GetPosition().y));
                if (Distance < FindSwitchDistanceClose(pVehicle))
                    pVehicle->AutoPilot.Mission = CAutoPilot::MISSION_DO_DRIVEBY_CLOSE;
            }
            else
            {
                pVehicle->AutoPilot.Mission = CAutoPilot::MISSION_NONE;
            }
            break;
        case CAutoPilot::MISSION_DO_DRIVEBY_CLOSE:
            if (!pVehicle->AutoPilot.pTargetEntity)
            {
                pVehicle->AutoPilot.Mission = CAutoPilot::MISSION_NONE;
                break;
            }
            Distance =
                CMaths::Sqrt((pVehicle->AutoPilot.pTargetEntity->GetPosition().x - pVehicle->GetPosition().x) *
                                 (pVehicle->AutoPilot.pTargetEntity->GetPosition().x - pVehicle->GetPosition().x) +
                             (pVehicle->AutoPilot.pTargetEntity->GetPosition().y - pVehicle->GetPosition().y) *
                                 (pVehicle->AutoPilot.pTargetEntity->GetPosition().y - pVehicle->GetPosition().y));
            if (Distance > FindSwitchDistanceFar(pVehicle))
            {
                pVehicle->AutoPilot.Mission = CAutoPilot::MISSION_DO_DRIVEBY_FARAWAY;
                CCarCtrl::JoinCarWithRoadSystem(pVehicle);
            }
            break;
        case CAutoPilot::MISSION_EMERGENCYVEHICLE_STOP:
        case CAutoPilot::MISSION_PROTECTION_REAR:
        case CAutoPilot::MISSION_PROTECTION_FRONT:
            break;
        case CAutoPilot::MISSION_ESCORT_LEFT_FARAWAY:
        case CAutoPilot::MISSION_ESCORT_RIGHT_FARAWAY:
        case CAutoPilot::MISSION_ESCORT_REAR_FARAWAY:
        case CAutoPilot::MISSION_ESCORT_FRONT_FARAWAY:
            Distance = CMaths::Sqrt((FindPlayerCoors(-1).x - pVehicle->GetPosition().x) *
                                        (FindPlayerCoors(-1).x - pVehicle->GetPosition().x) +
                                    (FindPlayerCoors(-1).y - pVehicle->GetPosition().y) *
                                        (FindPlayerCoors(-1).y - pVehicle->GetPosition().y));
            // the four _FARAWAY escorts follow the four close ones in the same order
            if (Distance < FindSwitchDistanceClose(pVehicle))
                pVehicle->AutoPilot.Mission -=
                    CAutoPilot::MISSION_ESCORT_LEFT_FARAWAY - CAutoPilot::MISSION_ESCORT_LEFT;
            break;
        case CAutoPilot::MISSION_ESCORT_LEFT:
        case CAutoPilot::MISSION_ESCORT_RIGHT:
        case CAutoPilot::MISSION_ESCORT_REAR:
        case CAutoPilot::MISSION_ESCORT_FRONT:
            if (pVehicle->AutoPilot.AISwitchToStraightLineDistance < 240)
            {
                Distance = CMaths::Sqrt((FindPlayerCoors(-1).x - pVehicle->GetPosition().x) *
                                            (FindPlayerCoors(-1).x - pVehicle->GetPosition().x) +
                                        (FindPlayerCoors(-1).y - pVehicle->GetPosition().y) *
                                            (FindPlayerCoors(-1).y - pVehicle->GetPosition().y));
                if (Distance > FindSwitchDistanceFar(pVehicle))
                {
                    if (!CCarCtrl::JoinCarWithRoadSystemGotoCoors(pVehicle, FindPlayerCoors(-1), true, false))
                        pVehicle->AutoPilot.Mission +=
                            CAutoPilot::MISSION_ESCORT_LEFT_FARAWAY - CAutoPilot::MISSION_ESCORT_LEFT;
                }
            }
            break;
        default:
            if (pVehicle->GetIsLawEnforcer() && FindPlayerPed(-1)->GetWantedLevel() > WANTED_CLEAN &&
                !CCullZones::NoPolice())
            {
                if (ABS(FindPlayerCoors(-1).x - pVehicle->GetPosition().x) > 10.0f ||
                    ABS(FindPlayerCoors(-1).y - pVehicle->GetPosition().y) > 10.0f)
                {
                    pVehicle->AutoPilot.CruiseSpeed = FindPoliceCarSpeedForWantedLevel(pVehicle);
                    if (pVehicle->GetStatus() != STATUS_GHOST)
                        pVehicle->SetStatus(STATUS_PHYSICS);
                    if (pVehicle->GetVehicleAppearance() == APR_BOAT)
                        pVehicle->AutoPilot.Mission = FindPoliceBoatMissionForWantedLevel();
                    else if (pVehicle->GetVehicleAppearance() == APR_BIKE)
                        pVehicle->AutoPilot.Mission = FindPoliceBikeMissionForWantedLevel();
                    else
                        pVehicle->AutoPilot.Mission = FindPoliceCarMissionForWantedLevel();
                    pVehicle->AutoPilot.TempAction = CAutoPilot::TEMPACT_NONE;
                    pVehicle->AutoPilot.DrivingMode = CAutoPilot::DRIVINGMODE_AVOIDCARS;
                }
                else if (pVehicle->AutoPilot.Mission == CAutoPilot::MISSION_CRUISE)
                {
                    if (pVehicle->GetStatus() != STATUS_GHOST)
                        pVehicle->SetStatus(STATUS_PHYSICS);
                    TellOccupantsToLeaveCar(pVehicle);
                    pVehicle->AutoPilot.CruiseSpeed = 0;
                    pVehicle->AutoPilot.Mission = CAutoPilot::MISSION_NONE;
                    if (FindPlayerPed(-1)->GetWantedLevel() <= WANTED_LEVEL1)
                        pVehicle->m_nVehicleFlags.bSirenOrAlarm = false;
                }
            }
            break;
        }
        break;
    case STATUS_ABANDONED:
    case STATUS_WRECKED:
        pVehicle->AutoPilot.Mission = CAutoPilot::MISSION_NONE;
        pVehicle->AutoPilot.CruiseSpeed = 0;
        break;
    }

    if (pVehicle->GetIsLawEnforcer() && FindPlayerPed(-1)->GetWantedLevel() >= WANTED_LEVEL1 &&
        CCullZones::PoliceAbandonCars())
    {
        TellOccupantsToLeaveCar(pVehicle);
        pVehicle->AutoPilot.CruiseSpeed = 0;
        pVehicle->AutoPilot.Mission = CAutoPilot::MISSION_NONE;
    }

    Vel = pVehicle->GetMoveSpeed().x * pVehicle->GetMoveSpeed().x +
          pVehicle->GetMoveSpeed().y * pVehicle->GetMoveSpeed().y;

    if (Vel > 0.05f * 0.05f)
        pVehicle->AutoPilot.LastTimeNotStuck = pVehicle->AutoPilot.LastTimeMoving = CTimer::GetTimeInMilliseconds();

    if (pVehicle->AutoPilot.TempAction == CAutoPilot::TEMPACT_NONE &&
        pVehicle->AutoPilot.Mission != CAutoPilot::MISSION_NONE &&
        pVehicle->AutoPilot.Mission != CAutoPilot::MISSION_BLOCKPLAYER_HANDBRAKESTOP &&
        pVehicle->AutoPilot.Mission != CAutoPilot::MISSION_STOP_FOREVER && pVehicle->AutoPilot.CruiseSpeed != 0 &&
        pVehicle->AutoPilot.Mission != CAutoPilot::MISSION_PROTECTION_REAR &&
        pVehicle->AutoPilot.Mission != CAutoPilot::MISSION_PROTECTION_FRONT &&
        pVehicle->AutoPilot.Mission != CAutoPilot::MISSION_ESCORT_LEFT &&
        pVehicle->AutoPilot.Mission != CAutoPilot::MISSION_ESCORT_RIGHT &&
        pVehicle->AutoPilot.Mission != CAutoPilot::MISSION_ESCORT_REAR &&
        pVehicle->AutoPilot.Mission != CAutoPilot::MISSION_ESCORT_FRONT &&
        pVehicle->AutoPilot.Mission != CAutoPilot::MISSION_FOLLOWCAR_CLOSE)
    {
        if (CTimer::GetTimeInMilliseconds() - pVehicle->m_LastCollisionTime > COLLISION_NOT_STUCK_TIME_MS)
            pVehicle->AutoPilot.LastTimeNotStuck = CTimer::GetTimeInMilliseconds();

        if (Vel < STUCK_SPEED * STUCK_SPEED)
        {
            Int32 StuckDur = STUCK_TIME_MS;
            if (pVehicle->AutoPilot.DrivingMode == CAutoPilot::DRIVINGMODE_STOPFORCARS ||
                pVehicle->AutoPilot.DrivingMode == CAutoPilot::DRIVINGMODE_STOPFORCARS_IGNORELIGHTS)
                StuckDur = (pVehicle->RandomSeed & 15) * 500 + STUCK_TIME_STOPFORCARS_MS;

            if ((Int32)(CTimer::GetTimeInMilliseconds() - pVehicle->AutoPilot.LastTimeNotStuck) > StuckDur)
            {
                if (CTimer::GetTimeInMilliseconds() <
                    pVehicle->AutoPilot.LastTimeWeStartedTempActReverse + REVERSE_RETRY_TIME_MS)
                    pVehicle->AutoPilot.WhatToTryForReverse = (pVehicle->AutoPilot.WhatToTryForReverse + 1) & 3;
                else
                    pVehicle->AutoPilot.WhatToTryForReverse = 0;

                pVehicle->AutoPilot.LastTimeWeStartedTempActReverse = CTimer::GetTimeInMilliseconds();

                if ((pVehicle->AutoPilot.Mission == CAutoPilot::MISSION_NONE ||
                     pVehicle->AutoPilot.Mission == CAutoPilot::MISSION_CRUISE) &&
                    pVehicle->GetVehicleCreatedBy() != MISSION_VEHICLE && !pVehicle->m_nVehicleFlags.bMadDriver)
                {
                    pVehicle->AutoPilot.TempActionFinish = CTimer::GetTimeInMilliseconds() + 700;
                    pVehicle->AutoPilot.TempAction = CAutoPilot::TEMPACT_REVERSE;
                }
                else
                {
                    switch (pVehicle->AutoPilot.WhatToTryForReverse & 3)
                    {
                    case 1:
                        pVehicle->AutoPilot.TempActionFinish = CTimer::GetTimeInMilliseconds() + 4000;
                        pVehicle->AutoPilot.TempAction = CAutoPilot::TEMPACT_REVERSE;
                        break;
                    default:
                        pVehicle->AutoPilot.TempActionFinish = CTimer::GetTimeInMilliseconds() + 1500;
                        pVehicle->AutoPilot.TempAction = CAutoPilot::TEMPACT_REVERSE;
                        break;
                    case 2:
                        pVehicle->AutoPilot.TempActionFinish = CTimer::GetTimeInMilliseconds() + 2500;
                        pVehicle->AutoPilot.TempAction = CAutoPilot::TEMPACT_REVERSE_LEFT;
                        break;
                    case 3:
                        pVehicle->AutoPilot.TempActionFinish = CTimer::GetTimeInMilliseconds() + 2500;
                        pVehicle->AutoPilot.TempAction = CAutoPilot::TEMPACT_REVERSE_RIGHT;
                        break;
                    }
                }
                pVehicle->AutoPilot.LastTimeNotStuck = CTimer::GetTimeInMilliseconds();

                if (pVehicle->GetVehicleCreatedBy() == RANDOM_VEHICLE)
                {
                    switch (pVehicle->AutoPilot.DrivingMode)
                    {
                    case CAutoPilot::DRIVINGMODE_STOPFORCARS:
                    case CAutoPilot::DRIVINGMODE_SLOWDOWNFORCARS:
                    case CAutoPilot::DRIVINGMODE_STOPFORCARS_IGNORELIGHTS:
                    case CAutoPilot::DRIVINGMODE_AVOIDCARS_STOPFORPEDS_OBEYLIGHTS:
                        pVehicle->AutoPilot.DrivingMode = CAutoPilot::DRIVINGMODE_AVOIDCARS;
                        break;
                    }
                }

                if (pVehicle->GetStatus() == STATUS_SIMPLE)
                    pVehicle->SetStatus(STATUS_PHYSICS);

                pVehicle->PlayCarHorn();
            }
        }
    }

    if (!(pVehicle->RandomSeed & 7) &&
        CTimer::GetTimeInMilliseconds() - pVehicle->AutoPilot.LastTimeMoving > STOPPED_TOO_LONG_MS &&
        CTimer::GetPreviousTimeInMilliseconds() - pVehicle->AutoPilot.LastTimeMoving <= STOPPED_TOO_LONG_MS)
    {
        if (pVehicle->AutoPilot.Mission == CAutoPilot::MISSION_CRUISE)
        {
            if (!CTrafficLights::ShouldCarStopForBridge(pVehicle))
            {
                CCarCtrl::SwitchVehicleToRealPhysics(pVehicle);
                pVehicle->AutoPilot.DrivingMode = CAutoPilot::DRIVINGMODE_AVOIDCARS;
                pVehicle->AutoPilot.TempAction = CAutoPilot::TEMPACT_REVERSE;
                pVehicle->AutoPilot.TempActionFinish = CTimer::GetTimeInMilliseconds() + 400;
            }
        }
    }

    if (pVehicle->GetIsLawEnforcer() && (pVehicle->AutoPilot.Mission == CAutoPilot::MISSION_RAMPLAYER_FARAWAY ||
                                         pVehicle->AutoPilot.Mission == CAutoPilot::MISSION_RAMPLAYER_CLOSE))
    {
        if (FindPlayerVehicle(-1, false) && FindPlayerVehicle(-1, false)->GetVehicleAppearance() == APR_BIKE)
            pVehicle->AutoPilot.Mission = CAutoPilot::MISSION_BLOCKPLAYER_FARAWAY;
    }

    if (pVehicle->GetMatrix().GetUp().z < -0.7f)
    {
        pVehicle->AutoPilot.TempAction = CAutoPilot::TEMPACT_WAIT;
        pVehicle->AutoPilot.TempActionFinish = CTimer::GetTimeInMilliseconds() + 1000;
    }
    else if (pVehicle->AutoPilot.TempAction == CAutoPilot::TEMPACT_NONE ||
             pVehicle->AutoPilot.TempAction == CAutoPilot::TEMPACT_BOOST_USE_STEERING_ANGLE)
    {
        switch (pVehicle->AutoPilot.Mission)
        {
        case CAutoPilot::MISSION_RAMPLAYER_FARAWAY:
        case CAutoPilot::MISSION_RAMPLAYER_CLOSE:
        case CAutoPilot::MISSION_BLOCKPLAYER_FARAWAY:
        case CAutoPilot::MISSION_BLOCKPLAYER_CLOSE:
        case CAutoPilot::MISSION_APPROACHPLAYER_FARAWAY:
        case CAutoPilot::MISSION_APPROACHPLAYER_CLOSE:
            if (FindPlayerVehicle(-1, false))
            {
                CVector FrontPlayer = FindPlayerVehicle(-1, false)->GetMatrix().GetForward();
                FrontPlayer.z = 0.0f;
                FrontPlayer.Normalise();
                CVector FrontCar = pVehicle->GetForward();
                FrontCar.z = 0.0f;
                FrontCar.Normalise();

                if (FindPlayerSpeed(-1).Magnitude() > pVehicle->GetMoveSpeed().Magnitude() &&
                    FindPlayerSpeed(-1).Magnitude() > 0.1f &&
                    FindPlayerVehicle(-1, false)->GetMatrix().GetForward().x * pVehicle->GetMatrix().GetForward().x +
                            FindPlayerVehicle(-1, false)->GetMatrix().GetForward().y *
                                pVehicle->GetMatrix().GetForward().y >
                        0.0f)
                {
                    dX1 = pVehicle->GetPosition().x - FindPlayerCoors(-1).x;
                    dY1 = pVehicle->GetPosition().y - FindPlayerCoors(-1).y;
                    Length1 = CMaths::Sqrt(dX1 * dX1 + dY1 * dY1);
                    dX2 = FindPlayerSpeed(-1).x;
                    dY2 = FindPlayerSpeed(-1).y;
                    Length2 = CMaths::Sqrt(dX2 * dX2 + dY2 * dY2);

                    if (dX1 * dX2 + dY1 * dY2 > Length1 * 0.5f * Length2)
                    {
                        if ((FindPlayerCoors(-1) - pVehicle->GetPosition()).Magnitude() > 12.0f)
                        {
                            pVehicle->AutoPilot.TempAction = CAutoPilot::TEMPACT_WAIT;
                            pVehicle->AutoPilot.TempActionFinish = CTimer::GetTimeInMilliseconds() + 250;
                        }

                        if ((FindPlayerCoors(-1) - pVehicle->GetPosition()).Magnitude() < 20.0f &&
                            DotProduct(FrontPlayer, FrontCar) > 0.8f && FindPlayerSpeed(-1).Magnitude() > 0.6f &&
                            pVehicle->GetMoveSpeed().Magnitude() < FindPlayerSpeed(-1).Magnitude() - 0.2f)
                        {
                            pVehicle->AutoPilot.TempAction = CAutoPilot::TEMPACT_BOOST_USE_STEERING_ANGLE;
                            pVehicle->AutoPilot.TempActionFinish = CTimer::GetTimeInMilliseconds() + 250;

                            CVector TargetCoors = FindPlayerCoors(-1) + FindPlayerSpeed(-1) * 120.0f;
                            float TargetOrientation = CGeneral::GetATanOfXY(TargetCoors.x - pVehicle->GetPosition().x,
                                                                            TargetCoors.y - pVehicle->GetPosition().y);
                            float CarOrientation = CGeneral::GetATanOfXY(pVehicle->GetMatrix().GetForward().x,
                                                                         pVehicle->GetMatrix().GetForward().y);
                            float AngleDiff = TargetOrientation - CarOrientation;

                            while (AngleDiff < -PI)
                                AngleDiff += TWOPI;
                            while (AngleDiff > PI)
                                AngleDiff -= TWOPI;

                            float MaxSteerAngle = CCarCtrl::FindMaxSteerAngle(pVehicle);
                            AngleDiff = MAX(AngleDiff, -MaxSteerAngle);
                            AngleDiff = MIN(AngleDiff, MaxSteerAngle);
                            pVehicle->SetSteerAngle(AngleDiff);
                        }
                    }
                }

                if (DotProduct(FrontPlayer, FrontCar) < -0.8f && FindPlayerSpeed(-1).Magnitude() > 0.3f &&
                    (FindPlayerCoors(-1) - pVehicle->GetPosition()).Magnitude() < 45.0f)
                {
                    float Side = DotProduct(FindPlayerCoors(-1) - pVehicle->GetPosition(), pVehicle->GetRight());

                    if (pVehicle->GetMoveSpeed().Magnitude() > 0.5f)
                    {
                        if (CMaths::Abs(Side) < 15.0f)
                        {
                            if (Side < 0.0f)
                                pVehicle->AutoPilot.TempAction = CAutoPilot::TEMPACT_HANDBRAKETURNLEFT;
                            else
                                pVehicle->AutoPilot.TempAction = CAutoPilot::TEMPACT_HANDBRAKETURNRIGHT;
                        }
                        pVehicle->AutoPilot.TempActionFinish = CTimer::GetTimeInMilliseconds() + 2000;
                    }
                }
            }
            break;
        }
    }

    if (pVehicle->m_nVehicleFlags.bSirenOrAlarm)
    {
        if (((CGeneral::GetRandomNumber() ^ pVehicle->RandomSeed) & 255) == 173)
            pVehicle->m_cHorn = 45;
    }

    float DesiredMultiplier = 1.0f, MaxChange;
    if (pVehicle->AutoPilot.Mission == CAutoPilot::MISSION_CRUISE)
        DesiredMultiplier = CCarCtrl::FindSpeedMultiplierWithSpeedFromNodes(pVehicle->AutoPilot.SpeedFromNodes);

    MaxChange = CTimer::GetTimeStep() * 0.01f;
    if (ABS(pVehicle->AutoPilot.SpeedMultiplier - DesiredMultiplier) < MaxChange)
        pVehicle->AutoPilot.SpeedMultiplier = DesiredMultiplier;
    else if (pVehicle->AutoPilot.SpeedMultiplier > DesiredMultiplier)
        pVehicle->AutoPilot.SpeedMultiplier -= MaxChange;
    else
        pVehicle->AutoPilot.SpeedMultiplier += MaxChange;

    if (pVehicle->GetIsLawEnforcer() && FindPlayerPed(-1)->GetWantedLevel() >= WANTED_LEVEL1)
    {
        bool bOnWater = false, bOnLand = false;

        if (FindPlayerVehicle(-1, false))
        {
            if (FindPlayerVehicle(-1, false)->GetVehicleAppearance() == APR_CAR ||
                FindPlayerVehicle(-1, false)->GetVehicleAppearance() == APR_BIKE)
                bOnLand = true;
            if (FindPlayerVehicle(-1, false)->GetVehicleAppearance() == APR_BOAT)
                bOnWater = true;
        }
        else
        {
            if (FindPlayerPed(-1)->GetPedIntelligence()->GetTaskSwim())
                bOnWater = true;
            else
                bOnLand = true;
        }

        if (bOnLand)
        {
            if (pVehicle->GetVehicleAppearance() == APR_BOAT)
            {
                pVehicle->AutoPilot.TempAction = CAutoPilot::TEMPACT_WAIT;
                pVehicle->AutoPilot.TempActionFinish = CTimer::GetTimeInMilliseconds() + 1000;
            }
        }
        else if (bOnWater)
        {
            if (pVehicle->GetVehicleAppearance() == APR_CAR || pVehicle->GetVehicleAppearance() == APR_BIKE)
            {
                pVehicle->AutoPilot.TempAction = CAutoPilot::TEMPACT_WAIT;
                pVehicle->AutoPilot.TempActionFinish = CTimer::GetTimeInMilliseconds() + 1000;
            }
        }
    }

    if ((CTimer::m_FrameCounter & 15) == 14 && pVehicle->GetIsLawEnforcer() &&
        (pVehicle->GetStatus() == STATUS_SIMPLE || pVehicle->GetStatus() == STATUS_PHYSICS) &&
        pVehicle->AutoPilot.Mission == CAutoPilot::MISSION_CRUISE && pVehicle->GetVehicleType() == VEHICLE_TYPE_CAR &&
        CPopCycle::m_bCurrentZoneIsGangArea)
    {
        Int32 GangMembers = 0;
        CPedPool &pool = CPools::GetPedPool();
        CPed *pPed;
        int32 i;

        for (i = pool.GetSize(); i--;)
        {
            if ((pPed = pool.GetSlot(i)) != NULL)
            {
                if (pPed->GetPedType() >= PEDTYPE_GANG1 && pPed->GetPedType() <= PEDTYPE_DEALER)
                {
                    if ((pVehicle->GetPosition() - pPed->GetPosition()).Magnitude() < 10.0f)
                        GangMembers++;
                }
            }
        }
        pVehicle->AutoPilot.CruiseSpeed = MAX(10 - GangMembers, 1);
    }
}

void CCarAI::CarHasReasonToStop(CVehicle *pVehicle)
{
    pVehicle->AutoPilot.LastTimeNotStuck = CTimer::GetTimeInMilliseconds();
}

float CCarAI::GetCarToGoToCoors(CVehicle *pVehicle, CVector *pTargetCoors, const int iDrivingStyle,
                                const bool bSetCruiseSpeed)
{
    switch (pVehicle->AutoPilot.Mission)
    {
    case CAutoPilot::MISSION_PARK_PERPENDICULAR:
    case CAutoPilot::MISSION_PARK_PARALLEL:
    case CAutoPilot::MISSION_PARK_PERPENDICULAR_2:
    case CAutoPilot::MISSION_PARK_PARALLEL_2:
        break;
    default:
        if ((pVehicle->AutoPilot.Mission != CAutoPilot::MISSION_GOTOCOORDINATES &&
             pVehicle->AutoPilot.Mission != CAutoPilot::MISSION_GOTOCOORDINATES_STRAIGHTLINE) ||
            ABS(pTargetCoors->x - pVehicle->AutoPilot.TargetCoors.x) > 5.0f ||
            ABS(pTargetCoors->y - pVehicle->AutoPilot.TargetCoors.y) > 5.0f)
        {
            pVehicle->AutoPilot.DrivingMode = iDrivingStyle;
            pVehicle->AutoPilot.TempAction = CAutoPilot::TEMPACT_NONE;
            if (bSetCruiseSpeed)
                pVehicle->AutoPilot.CruiseSpeed = 20;
            pVehicle->AutoPilot.LastTimeNotStuck = CTimer::GetTimeInMilliseconds();
            if (pVehicle->GetStatus() != STATUS_GHOST)
                pVehicle->SetStatus(STATUS_PHYSICS);
            pVehicle->AutoPilot.Mission =
                CCarCtrl::JoinCarWithRoadSystemGotoCoors(pVehicle, *pTargetCoors, false, false)
                    ? CAutoPilot::MISSION_GOTOCOORDINATES_STRAIGHTLINE
                    : CAutoPilot::MISSION_GOTOCOORDINATES;
        }
        break;
    }
    return CMaths::Sqrt((pVehicle->GetPosition().x - pTargetCoors->x) * (pVehicle->GetPosition().x - pTargetCoors->x) +
                        (pVehicle->GetPosition().y - pTargetCoors->y) * (pVehicle->GetPosition().y - pTargetCoors->y));
}

float CCarAI::GetCarToGoToCoorsStraightLine(CVehicle *pVehicle, CVector *pTargetCoors, const int iDrivingStyle,
                                            const bool bSetCruiseSpeed)
{
    if (pVehicle->AutoPilot.Mission == CAutoPilot::MISSION_GOTOCOORDINATES_STRAIGHTLINE)
    {
        if (ABS(pTargetCoors->x - pVehicle->AutoPilot.TargetCoors.x) > 2.0f ||
            ABS(pTargetCoors->y - pVehicle->AutoPilot.TargetCoors.y) > 2.0f)
            pVehicle->AutoPilot.TargetCoors = *pTargetCoors;
    }
    else
    {
        pVehicle->AutoPilot.DrivingMode = iDrivingStyle;
        pVehicle->AutoPilot.TempAction = CAutoPilot::TEMPACT_NONE;
        if (bSetCruiseSpeed)
            pVehicle->AutoPilot.CruiseSpeed = 20;
        pVehicle->AutoPilot.LastTimeNotStuck = CTimer::GetTimeInMilliseconds();
        if (pVehicle->GetStatus() != STATUS_GHOST)
            pVehicle->SetStatus(STATUS_PHYSICS);
        pVehicle->AutoPilot.TargetCoors = *pTargetCoors;
        pVehicle->AutoPilot.Mission = CAutoPilot::MISSION_GOTOCOORDINATES_STRAIGHTLINE;
    }
    return CMaths::Sqrt((pVehicle->GetPosition().x - pTargetCoors->x) * (pVehicle->GetPosition().x - pTargetCoors->x) +
                        (pVehicle->GetPosition().y - pTargetCoors->y) * (pVehicle->GetPosition().y - pTargetCoors->y));
}

float CCarAI::GetCarToGoToCoorsAccurate(CVehicle *pVehicle, CVector *pTargetCoors, const int iDrivingStyle,
                                        const bool bSetCruiseSpeed)
{
    if (pVehicle->AutoPilot.Mission == CAutoPilot::MISSION_GOTOCOORDINATES_ACCURATE ||
        pVehicle->AutoPilot.Mission == CAutoPilot::MISSION_GOTOCOORDINATES_STRAIGHTLINE_ACCURATE)
    {
        if (ABS(pTargetCoors->x - pVehicle->AutoPilot.TargetCoors.x) > 2.0f ||
            ABS(pTargetCoors->y - pVehicle->AutoPilot.TargetCoors.y) > 2.0f)
            pVehicle->AutoPilot.TargetCoors = *pTargetCoors;
    }
    else
    {
        pVehicle->AutoPilot.DrivingMode = iDrivingStyle;
        pVehicle->AutoPilot.TempAction = CAutoPilot::TEMPACT_NONE;
        if (bSetCruiseSpeed)
            pVehicle->AutoPilot.CruiseSpeed = 20;
        pVehicle->AutoPilot.LastTimeNotStuck = CTimer::GetTimeInMilliseconds();
        if (pVehicle->GetStatus() != STATUS_GHOST)
            pVehicle->SetStatus(STATUS_PHYSICS);
        pVehicle->AutoPilot.Mission = CCarCtrl::JoinCarWithRoadSystemGotoCoors(pVehicle, *pTargetCoors, false, false)
                                          ? CAutoPilot::MISSION_GOTOCOORDINATES_STRAIGHTLINE_ACCURATE
                                          : CAutoPilot::MISSION_GOTOCOORDINATES_ACCURATE;
    }
    return CMaths::Sqrt((pVehicle->GetPosition().x - pTargetCoors->x) * (pVehicle->GetPosition().x - pTargetCoors->x) +
                        (pVehicle->GetPosition().y - pTargetCoors->y) * (pVehicle->GetPosition().y - pTargetCoors->y));
}

float CCarAI::GetCarToGoToCoorsRacing(CVehicle *pVehicle, CVector *pTargetCoors, const int iDrivingStyle,
                                      const bool bSetCruiseSpeed)
{
    if (pVehicle->AutoPilot.Mission == CAutoPilot::MISSION_GOTOCOORDINATES_RACING ||
        pVehicle->AutoPilot.Mission == CAutoPilot::MISSION_GOTOCOORDINATES_STRAIGHTLINE)
    {
        if (ABS(pTargetCoors->x - pVehicle->AutoPilot.TargetCoors.x) > 2.0f ||
            ABS(pTargetCoors->y - pVehicle->AutoPilot.TargetCoors.y) > 2.0f)
            pVehicle->AutoPilot.TargetCoors = *pTargetCoors;
    }
    else
    {
        pVehicle->AutoPilot.DrivingMode = iDrivingStyle;
        pVehicle->AutoPilot.TempAction = CAutoPilot::TEMPACT_NONE;
        if (bSetCruiseSpeed)
            pVehicle->AutoPilot.CruiseSpeed = 20;
        pVehicle->AutoPilot.LastTimeNotStuck = CTimer::GetTimeInMilliseconds();
        if (pVehicle->GetStatus() != STATUS_GHOST)
            pVehicle->SetStatus(STATUS_PHYSICS);
        pVehicle->AutoPilot.TargetCoors = *pTargetCoors;
        pVehicle->AutoPilot.Mission = CAutoPilot::MISSION_GOTOCOORDINATES_RACING;
        CCarCtrl::JoinCarWithRoadSystemGotoCoors(pVehicle, *pTargetCoors, false, false);
    }
    return CMaths::Sqrt((pVehicle->GetPosition().x - pTargetCoors->x) * (pVehicle->GetPosition().x - pTargetCoors->x) +
                        (pVehicle->GetPosition().y - pTargetCoors->y) * (pVehicle->GetPosition().y - pTargetCoors->y));
}

float CCarAI::GetCarToParkAtCoors(CVehicle *pVehicle, CVector *pTargetCoors)
{
    GetCarToGoToCoors(pVehicle, pTargetCoors, CAutoPilot::DRIVINGMODE_STOPFORCARS, true);
    pVehicle->m_nVehicleFlags.bParking = true;
    pVehicle->AutoPilot.CruiseSpeed = 10;
    return CMaths::Sqrt((pVehicle->GetPosition().x - pTargetCoors->x) * (pVehicle->GetPosition().x - pTargetCoors->x) +
                        (pVehicle->GetPosition().y - pTargetCoors->y) * (pVehicle->GetPosition().y - pTargetCoors->y));
}

void CCarAI::AddPoliceCarOccupants(CVehicle *pVehicle, bool bAlwaysCreatePassenger)
{
    CPed *pPolice;

    if (pVehicle->m_nVehicleFlags.bOccupantsHaveBeenGenerated)
        return;
    pVehicle->m_nVehicleFlags.bOccupantsHaveBeenGenerated = true;

    switch (pVehicle->GetModelIndex())
    {
    case MODEL_COPCARLA:
    case MODEL_COPCARSF:
    case MODEL_COPCARVG:
    case MODEL_COPCARRU:
    case MODEL_BARRACKS:
        pPolice = pVehicle->SetUpDriver(-1, false, false);

        if (FindPlayerPed(-1)->GetWantedLevel() >= WANTED_LEVEL2)
        {
            CPed *pPolice2 = pVehicle->SetupPassenger(0, -1, false, false);

            if (FindPlayerPed(-1)->GetWantedLevel() >= WANTED_LEVEL3)
            {
                if (CGeneral::GetRandomNumberInRange(0.0f, 1.0f) < 0.25f)
                    pPolice->GiveDelayedWeapon(WEAPONTYPE_SHOTGUN, 1000);
                else if (CGeneral::GetRandomNumberInRange(0.0f, 1.0f) < 0.25f)
                    pPolice2->GiveDelayedWeapon(WEAPONTYPE_SHOTGUN, 1000);
            }

            pPolice->GetPedIntelligence()->ClearTasks(true, true);
            pPolice->GetPedIntelligence()->AddTaskPrimary(
                new CTaskComplexCopInCar(pVehicle, pPolice2, FindPlayerPed(-1), true), true);
            pPolice2->GetPedIntelligence()->ClearTasks(true, true);
            pPolice2->GetPedIntelligence()->AddTaskPrimary(
                new CTaskComplexCopInCar(pVehicle, pPolice, FindPlayerPed(-1), false), true);
        }
        else if (bAlwaysCreatePassenger || CGeneral::GetRandomNumberInRange(0, 100) < 50)
        {
            pVehicle->SetupPassenger(0, -1, false, false);
        }
        break;
    case MODEL_COPBIKE:
    case MODEL_RHINO:
        pVehicle->SetUpDriver(-1, false, false);
        break;
    case MODEL_ENFORCER:
    case MODEL_FBIRANCH:
        pVehicle->SetUpDriver(-1, false, false);
        pVehicle->SetupPassenger(0, -1, false, false);
        pVehicle->SetupPassenger(1, -1, false, false);
        pVehicle->SetupPassenger(2, -1, false, false);
        break;
    case MODEL_PREDATOR:
        if (FindPlayerPed(-1)->GetWantedLevel() >= WANTED_LEVEL2)
        {
            pPolice = pVehicle->SetUpDriver(-1, false, false);
            CTaskSimpleCarSetPedOut task(pVehicle, CAR_DOOR_LF, true);
            task.ProcessPed(pPolice);
            pPolice->AttachPedToEntity(pVehicle, CVector(0.0f, 3.0f, 2.0f), 0, TWOPI, WEAPONTYPE_PISTOL);
            pPolice->m_nPedFlags.bStayInSamePlace = true;
            pPolice->GetPedIntelligence()->AddTaskPrimary(new CTaskComplexKillPedFromBoat(FindPlayerPed(-1)), false);
        }
        pVehicle->SetUpDriver(-1, false, false);
        break;
    }
}

void CCarAI::AddAmbulanceOccupants(CVehicle *pVehicle)
{
    CPed *pDriver = pVehicle->SetUpDriver(-1, false, false);
    CPed *pPassenger = pVehicle->SetupPassenger(1, -1, false, false);
    pDriver->GetPedIntelligence()->AddTaskDefault(new CTaskSimpleCarDrive(pVehicle, NULL, false), false);
    pDriver->GetPedIntelligence()->AddTaskPrimary(new CTaskComplexMedicTreatInjuredPed(pVehicle, pPassenger, true),
                                                  false);
    pPassenger->GetPedIntelligence()->AddTaskDefault(new CTaskSimpleCarDrive(pVehicle, NULL, false), false);
    pPassenger->GetPedIntelligence()->AddTaskPrimary(new CTaskComplexMedicTreatInjuredPed(pVehicle, pDriver, false),
                                                     false);
}

void CCarAI::AddFiretruckOccupants(CVehicle *pVehicle)
{
    CPed *pDriver = pVehicle->SetUpDriver(-1, false, false);
    CPed *pPassenger = pVehicle->SetupPassenger(0, -1, false, false);
    pDriver->GetPedIntelligence()->AddTaskDefault(new CTaskSimpleCarDrive(pVehicle, NULL, false), false);
    pDriver->GetPedIntelligence()->AddTaskPrimary(new CTaskComplexDriveFireTruck(pVehicle, pPassenger, true), false);
    pPassenger->GetPedIntelligence()->AddTaskDefault(new CTaskSimpleCarDrive(pVehicle, NULL, false), false);
    pPassenger->GetPedIntelligence()->AddTaskPrimary(new CTaskComplexDriveFireTruck(pVehicle, pDriver, false), false);
}

void CCarAI::TellOccupantsToLeaveCar(CVehicle *pVehicle)
{
    if (pVehicle->pDriver)
    {
        CTaskComplexCopInCar *pCopInCarTask =
            (CTaskComplexCopInCar *)pVehicle->pDriver->GetPedIntelligence()->FindTaskByType(
                CTaskTypes::TASK_COMPLEX_COP_IN_CAR);
        if (pCopInCarTask)
            pCopInCarTask->SetArrivedAtDestination();
        else
            pVehicle->pDriver->GetPedIntelligence()->AddTaskPrimary(
                new CTaskComplexLeaveCar(pVehicle, 0, 0, true, false), false);
    }

    int iTime = 100;
    for (int i = 0; i < pVehicle->m_nMaxPassengers; i++)
    {
        if (pVehicle->pPassengers[i])
        {
            CTaskComplexCopInCar *pCopInCarTask =
                (CTaskComplexCopInCar *)pVehicle->pPassengers[i]->GetPedIntelligence()->FindTaskByType(
                    CTaskTypes::TASK_COMPLEX_COP_IN_CAR);
            if (pCopInCarTask)
                pCopInCarTask->SetArrivedAtDestination();
            else
            {
                pVehicle->pPassengers[i]->GetPedIntelligence()->AddTaskPrimary(
                    new CTaskComplexLeaveCar(pVehicle, 0, 0, true, false), false);
                iTime += CGeneral::GetRandomNumberInRange(200, 400);
            }
        }
    }
}

void CCarAI::TellCarToRamOtherCar(CVehicle *pOurVehicle, CVehicle *pTargetVehicle)
{
    pOurVehicle->AutoPilot.pTargetEntity = pTargetVehicle;
    REGREF(pTargetVehicle, &pOurVehicle->AutoPilot.pTargetEntity);

    CCarCtrl::JoinCarWithRoadSystem(pOurVehicle);
    pOurVehicle->AutoPilot.Mission = CAutoPilot::MISSION_RAMCAR_FARAWAY;

    pOurVehicle->SetEngineOn(true);
    pOurVehicle->AutoPilot.CruiseSpeed = MAX(6, pOurVehicle->AutoPilot.CruiseSpeed);
}

void CCarAI::TellCarToBlockOtherCar(CVehicle *pOurVehicle, CVehicle *pTargetVehicle)
{
    pOurVehicle->AutoPilot.pTargetEntity = pTargetVehicle;
    REGREF(pTargetVehicle, &pOurVehicle->AutoPilot.pTargetEntity);

    CCarCtrl::JoinCarWithRoadSystem(pOurVehicle);
    pOurVehicle->AutoPilot.Mission = CAutoPilot::MISSION_BLOCKCAR_FARAWAY;

    pOurVehicle->SetEngineOn(true);
    pOurVehicle->AutoPilot.CruiseSpeed = MAX(6, pOurVehicle->AutoPilot.CruiseSpeed);
}

void CCarAI::TellCarToFollowOtherCar(CVehicle *pOurVehicle, CVehicle *pTargetVehicle, float FollowDistance)
{
    pOurVehicle->AutoPilot.pTargetEntity = pTargetVehicle;
    REGREF(pTargetVehicle, &pOurVehicle->AutoPilot.pTargetEntity);

    CCarCtrl::JoinCarWithRoadSystem(pOurVehicle);
    pOurVehicle->AutoPilot.Mission = CAutoPilot::MISSION_FOLLOWCAR_FARAWAY;

    pOurVehicle->SetEngineOn(true);
    pOurVehicle->AutoPilot.CruiseSpeed = MAX(6, pOurVehicle->AutoPilot.CruiseSpeed);
    pOurVehicle->AutoPilot.FollowCarDistance = FollowDistance;
}

Int8 CCarAI::FindPoliceCarMissionForWantedLevel()
{
    switch (FindPlayerWanted(-1)->m_WantedLevel)
    {
    case WANTED_LEVEL2:
        if ((CGeneral::GetRandomNumber() & 3) == 3)
            return CAutoPilot::MISSION_RAMPLAYER_FARAWAY;
        return CAutoPilot::MISSION_BLOCKPLAYER_FARAWAY;
    case WANTED_LEVEL3:
        if ((CGeneral::GetRandomNumber() & 3) < 2)
            return CAutoPilot::MISSION_BLOCKPLAYER_FARAWAY;
        return CAutoPilot::MISSION_RAMPLAYER_FARAWAY;
    case WANTED_LEVEL4:
    case WANTED_LEVEL5:
    case WANTED_LEVEL6:
        if (CGeneral::GetRandomNumber() & 3)
            return CAutoPilot::MISSION_RAMPLAYER_FARAWAY;
        return CAutoPilot::MISSION_BLOCKPLAYER_FARAWAY;
    default:
        return CAutoPilot::MISSION_BLOCKPLAYER_FARAWAY;
    }
}

Int8 CCarAI::FindPoliceBikeMissionForWantedLevel()
{
    return CAutoPilot::MISSION_APPROACHPLAYER_FARAWAY;
}

Int8 CCarAI::FindPoliceBoatMissionForWantedLevel()
{
    switch (FindPlayerWanted(-1)->m_WantedLevel)
    {
    default:
        if (FindPlayerVehicle(-1, false))
            return CAutoPilot::MISSION_BLOCKPLAYER_FARAWAY;
        return CAutoPilot::MISSION_BOAT_CIRCLEPLAYER;
    case WANTED_LEVEL2:
    case WANTED_LEVEL3:
    case WANTED_LEVEL4:
    case WANTED_LEVEL5:
    case WANTED_LEVEL6:
        if (FindPlayerVehicle(-1, false))
            return CAutoPilot::MISSION_BOAT_ATTACKPLAYER;
        return CAutoPilot::MISSION_BOAT_CIRCLEPLAYER;
    }
}

Int32 CCarAI::FindPoliceCarSpeedForWantedLevel(CVehicle *pVehicle)
{
    switch (FindPlayerWanted(-1)->m_WantedLevel)
    {
    case WANTED_CLEAN:
        return CGeneral::GetRandomNumberInRange(12.0f, 16.0f);
    case WANTED_LEVEL1:
        return 25;
    case WANTED_LEVEL2:
        return 34;
    case WANTED_LEVEL3:
        return pVehicle->pHandling->Transmission.m_fMaxFlatVelocity * 60.0f * 0.9f;
    case WANTED_LEVEL4:
        return pVehicle->pHandling->Transmission.m_fMaxFlatVelocity * 60.0f * 1.2f;
    case WANTED_LEVEL5:
        return pVehicle->pHandling->Transmission.m_fMaxFlatVelocity * 60.0f * 1.25f;
    case WANTED_LEVEL6:
        return pVehicle->pHandling->Transmission.m_fMaxFlatVelocity * 60.0f * 1.3f;
    }
    return 0;
}

void CCarAI::MellowOutChaseSpeed(CVehicle *pVehicle)
{
    float Distance;

    if (FindPlayerWanted(-1)->m_WantedLevel == WANTED_LEVEL1)
    {
        Distance = (pVehicle->GetPosition() - FindPlayerCoors(-1)).Magnitude();
        if (FindPlayerVehicle(-1, false))
        {
            if (Distance < 10.0f)
                pVehicle->AutoPilot.CruiseSpeed = 15;
            else if (Distance < 20.0f)
                pVehicle->AutoPilot.CruiseSpeed = 22;
            else
                pVehicle->AutoPilot.CruiseSpeed = 25;
        }
        else
        {
            if (Distance < 20.0f)
                pVehicle->AutoPilot.CruiseSpeed = 5;
            else if (Distance < 40.0f)
                pVehicle->AutoPilot.CruiseSpeed = 13;
            else
                pVehicle->AutoPilot.CruiseSpeed = 25;
        }
    }
    else if (FindPlayerWanted(-1)->m_WantedLevel == WANTED_LEVEL2)
    {
        Distance = (pVehicle->GetPosition() - FindPlayerCoors(-1)).Magnitude();
        if (FindPlayerVehicle(-1, false))
        {
            if (Distance < 10.0f)
                pVehicle->AutoPilot.CruiseSpeed = 27;
            else if (Distance < 20.0f)
                pVehicle->AutoPilot.CruiseSpeed = 30;
            else
                pVehicle->AutoPilot.CruiseSpeed = 34;
        }
        else
        {
            if (Distance < 20.0f)
                pVehicle->AutoPilot.CruiseSpeed = 5;
            else if (Distance < 40.0f)
                pVehicle->AutoPilot.CruiseSpeed = 18;
            else
                pVehicle->AutoPilot.CruiseSpeed = 34;
        }
    }

    if (!FindPlayerVehicle(-1, false) && FindPlayerPed(-1)->m_vecMoveSpeed.Magnitude() < 0.07f &&
        (FindPlayerCoors(-1) - pVehicle->GetPosition()).Magnitude() < 30.0f)
        pVehicle->AutoPilot.CruiseSpeed = MIN(pVehicle->AutoPilot.CruiseSpeed, 10);
}

void CCarAI::MellowOutChaseSpeedBoat(CVehicle *pVehicle)
{
    switch (FindPlayerWanted(-1)->m_WantedLevel)
    {
    case WANTED_CLEAN:
        pVehicle->AutoPilot.CruiseSpeed = 8;
        break;
    case WANTED_LEVEL1:
        pVehicle->AutoPilot.CruiseSpeed = 10;
        break;
    case WANTED_LEVEL2:
        pVehicle->AutoPilot.CruiseSpeed = 15;
        break;
    case WANTED_LEVEL3:
        pVehicle->AutoPilot.CruiseSpeed = 20;
        break;
    case WANTED_LEVEL4:
        pVehicle->AutoPilot.CruiseSpeed = 25;
        break;
    case WANTED_LEVEL5:
        pVehicle->AutoPilot.CruiseSpeed = 30;
        break;
    case WANTED_LEVEL6:
        pVehicle->AutoPilot.CruiseSpeed = 40;
        break;
    }
}

void CCarAI::MakeWayForCarWithSiren(CVehicle *pVehicleWithSiren)
{
    CVehiclePool &VehiclePool = CPools::GetVehiclePool();
    CVehicle *pVehicle;
    Int32 i;
    float Distance, SirenCarSpeed, DotProd, DotProd2;
    float SirenCarForwardX, SirenCarForwardY;
    float DeltaX, DeltaY, CarSpeedX, CarSpeedY, CarSpeed;

    SirenCarSpeed = CMaths::Sqrt(pVehicleWithSiren->m_vecMoveSpeed.x * pVehicleWithSiren->m_vecMoveSpeed.x +
                                 pVehicleWithSiren->m_vecMoveSpeed.y * pVehicleWithSiren->m_vecMoveSpeed.y);

    if (SirenCarSpeed < 0.1f)
        return;

    SirenCarForwardX = pVehicleWithSiren->m_vecMoveSpeed.x / SirenCarSpeed;
    SirenCarForwardY = pVehicleWithSiren->m_vecMoveSpeed.y / SirenCarSpeed;

    i = VehiclePool.GetSize();
    while (i--)
    {
        pVehicle = VehiclePool.GetSlot(i);
        if (pVehicle &&
            (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR ||
             pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE) &&
            (pVehicle->GetStatus() == STATUS_SIMPLE || pVehicle->GetStatus() == STATUS_PHYSICS) &&
            pVehicle->GetVehicleCreatedBy() == RANDOM_VEHICLE && !pVehicle->GetIsLawEnforcer() &&
            (!pVehicle->pDriver || pVehicle->pDriver->GetCharCreatedBy() == RANDOM_CHAR) &&
            pVehicle != pVehicleWithSiren && !pVehicle->m_nVehicleFlags.bIsAmbulanceOnDuty &&
            !pVehicle->m_nVehicleFlags.bIsFireTruckOnDuty && !pVehicle->m_nVehicleFlags.bMadDriver &&
            // not a "big" vehicle (the list CFileLoader::LoadVehicleObject gives that class)
            ((CVehicleModelInfo *)CModelInfo::GetModelInfo(pVehicle->GetModelIndex()))->GetVehicleList() != 5)
        {
            if (ABS(pVehicleWithSiren->GetPosition().z - pVehicle->GetPosition().z) < 5.0f)
            {
                DeltaX = pVehicle->GetPosition().x - pVehicleWithSiren->GetPosition().x;
                DeltaY = pVehicle->GetPosition().y - pVehicleWithSiren->GetPosition().y;

                Distance = CMaths::Sqrt(DeltaX * DeltaX + DeltaY * DeltaY);

                if (Distance < SirenCarSpeed * 45.0f + 40.0f)
                {
                    CarSpeedX = pVehicle->m_vecMoveSpeed.x;
                    CarSpeedY = pVehicle->m_vecMoveSpeed.y;
                    CarSpeed = CMaths::Sqrt(CarSpeedX * CarSpeedX + CarSpeedY * CarSpeedY);

                    if (CarSpeed > 0.05f)
                    {
                        DotProd = (SirenCarForwardX * DeltaX + SirenCarForwardY * DeltaY) / Distance;
                        if (DotProd > 0.8f)
                        {
                            DotProd2 = SirenCarForwardX * pVehicle->m_pMat->GetForward().x +
                                       SirenCarForwardY * pVehicle->m_pMat->GetForward().y;
                            if (DotProd2 > 0.7f || DotProd2 < -0.9f)
                            {
                                if (pVehicle->AutoPilot.TempAction != CAutoPilot::TEMPACT_SWIRVELEFT_STOP &&
                                    pVehicle->AutoPilot.TempAction != CAutoPilot::TEMPACT_SWIRVERIGHT_STOP)
                                {
                                    DotProd = SirenCarForwardY * DeltaX - SirenCarForwardX * DeltaY;
                                    if (DotProd > 0.0f)
                                        pVehicle->AutoPilot.TempAction = CAutoPilot::TEMPACT_SWIRVELEFT_STOP;
                                    else
                                        pVehicle->AutoPilot.TempAction = CAutoPilot::TEMPACT_SWIRVERIGHT_STOP;

                                    if (DotProd2 < 0.0f)
                                    {
                                        if (DotProd > 0.0f)
                                            pVehicle->AutoPilot.TempAction = CAutoPilot::TEMPACT_SWIRVERIGHT_STOP;
                                        else
                                            pVehicle->AutoPilot.TempAction = CAutoPilot::TEMPACT_SWIRVELEFT_STOP;
                                    }

                                    if (pVehicle->AutoPilot.TempAction == CAutoPilot::TEMPACT_SWIRVERIGHT_STOP)
                                        pVehicle->AutoPilot.TempAction = CAutoPilot::TEMPACT_WAIT;

                                    pVehicle->AutoPilot.TempActionFinish = CTimer::GetTimeInMilliseconds() + 2500;
                                }
                                if (pVehicle->GetStatus() != STATUS_GHOST)
                                    pVehicle->SetStatus(STATUS_PHYSICS);
                            }
                            else if (DeltaX * CarSpeedX + DeltaY * CarSpeedY < 0.0f)
                            {
                                if (pVehicle->AutoPilot.TempAction != CAutoPilot::TEMPACT_WAIT &&
                                    pVehicle->AutoPilot.TempAction != CAutoPilot::TEMPACT_BRAKE)
                                {
                                    pVehicle->AutoPilot.TempAction = CAutoPilot::TEMPACT_WAIT;
                                    pVehicle->AutoPilot.TempActionFinish = CTimer::GetTimeInMilliseconds() + 4000;
                                }
                            }
                        }
                        else if (DeltaX * CarSpeedX + DeltaY * CarSpeedY < 0.0f)
                        {
                            if (pVehicle->AutoPilot.TempAction != CAutoPilot::TEMPACT_WAIT &&
                                pVehicle->AutoPilot.TempAction != CAutoPilot::TEMPACT_BRAKE)
                            {
                                pVehicle->AutoPilot.TempAction = CAutoPilot::TEMPACT_WAIT;
                                pVehicle->AutoPilot.TempActionFinish = CTimer::GetTimeInMilliseconds() + 2000;
                            }
                        }
                    }
                }
            }
        }
    }
}
