#include "setpieces.h"
#include "carai.h"
#include "../Collision/ColPoint.h"
#include "../Core/Timer.h"
#include "../Core/World.h"
#include "../Maths/Maths.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/PlayerPed.h"
#include "../Peds/copped.h"
#include "../Renderer/Streaming.h"
#include "../Task/TaskGoTo.h"
#include "../Task/TaskPolice.h"
#include "../Vehicles/Automobile.h"

// names ours, not the original's (unconfirmed)
#define SETPIECE_REACTIVATION_TIME 40000  // ms before a set piece can go off again
#define SETPIECE_ALLEY_CRUISE_SPEED 24  // the cop cars driving at a player on foot
#define SETPIECE_ALLEY_KEEP_TIME 25000  // ms those cars use the normal removal range
#define SETPIECE_SIDE_CRUISE_SPEED 16  // the cop cars coming out from the side
#define SETPIECE_SIDE_ACTION_TIME 100  // ms of their first temporary action
#define SETPIECE_KEEP_TIME 10000  // ms the other cars and cops use the normal removal range
#define SETPIECE_GROUND_TEST_HEIGHT 1000.0f  // where the ground test starts above the generation point
#define SETPIECE_COP_HEIGHT_ABOVE_GROUND 0.9f  // a cop is placed this far above the ground

Int32 CSetPieces::NumSetPieces;
bool CSetPieces::bDebug;
CSetPiece CSetPieces::aSetPieces[NUM_SETPIECES];

void CSetPieces::Init()
{
    NumSetPieces = 0;
    bDebug = false;
}

void CSetPieces::AddOne(UInt8 Type, CVector2D ActivationAreaMin, CVector2D ActivationAreaMax,
                        CVector2D GenerationCoors1, CVector2D HelperPoint1, CVector2D GenerationCoors2,
                        CVector2D HelperPoint2)
{
    if (NumSetPieces < NUM_SETPIECES)
    {
        aSetPieces[NumSetPieces].Type = Type;
        aSetPieces[NumSetPieces].SetActivationAreaMin(CVector2D(CMaths::Min(ActivationAreaMin.x, ActivationAreaMax.x),
                                                                CMaths::Min(ActivationAreaMin.y, ActivationAreaMax.y)));
        aSetPieces[NumSetPieces].SetActivationAreaMax(CVector2D(CMaths::Max(ActivationAreaMin.x, ActivationAreaMax.x),
                                                                CMaths::Max(ActivationAreaMin.y, ActivationAreaMax.y)));
        aSetPieces[NumSetPieces].SetGenerationCoors1(GenerationCoors1);
        aSetPieces[NumSetPieces].SetHelperPoint1(HelperPoint1);
        aSetPieces[NumSetPieces].SetGenerationCoors2(GenerationCoors2);
        aSetPieces[NumSetPieces].SetHelperPoint2(HelperPoint2);
        NumSetPieces++;
    }
}

void CSetPieces::Update()
{
    // an eighth of the set pieces each frame
    Int32 Batch = CTimer::m_FrameCounter % 8;
    Int32 C;

    for (C = Batch * NumSetPieces / 8; C < (Batch + 1) * NumSetPieces / 8; C++)
    {
        aSetPieces[C].Update();
    }
}

void CSetPiece::Update()
{
    if (LastActivationTime == 0 || CTimer::GetTimeInMilliseconds() > LastActivationTime + SETPIECE_REACTIVATION_TIME)
    {
        CAutomobile *pCar1, *pCar2;
        CCopPed *pCopPed1, *pCopPed2;
        CVector PlayerCoors = FindPlayerCoors(-1);
        float HeightZ;

        if (PlayerCoors.x >= GetActivationAreaMinX() && PlayerCoors.x <= GetActivationAreaMaxX() &&
            PlayerCoors.y >= GetActivationAreaMinY() && PlayerCoors.y <= GetActivationAreaMaxY())
        {
            switch (Type)
            {
            case SP_TWOCOPCARSINALLEY:
            case SP_TWOFASTCOPCARSINALLEY:
                if (FindPlayerPed(-1)->GetWantedLevel() < 1)
                    return;
                if (FindPlayerVehicle(-1, false))
                    return;

                pCar1 = TryToGenerateCopCar(GetGenerationCoors1(), GetHelperPoint1());
                if (!pCar1)
                    return;
                pCar2 = TryToGenerateCopCar(GetGenerationCoors2(), GetHelperPoint2());
                if (!pCar2)
                {
                    CWorld::Remove(pCar1);
                    delete pCar1;
                    return;
                }

                pCar1->AutoPilot.CruiseSpeed = 4;
                pCar1->SetStatus(STATUS_PHYSICS);
                if (Type == SP_TWOFASTCOPCARSINALLEY)
                    pCar1->AutoPilot.CruiseSpeed = SETPIECE_ALLEY_CRUISE_SPEED;
                else
                    pCar1->AutoPilot.CruiseSpeed = 4;
                pCar1->AutoPilot.ActualSpeed = pCar1->AutoPilot.CruiseSpeed;
                pCar1->AutoPilot.DrivingMode = CAutoPilot::DRIVINGMODE_SLOWDOWNFORCARS;
                pCar1->AutoPilot.Mission = CAutoPilot::MISSION_SLOWLY_DRIVE_TOWARDS_PLAYER_1;
                pCar1->AutoPilot.TargetCoors = CVector(GetHelperPoint1X(), GetHelperPoint1Y(), 0.0f);
                pCar1->DontUseSmallerRemovalRange = CTimer::GetTimeInMilliseconds() + SETPIECE_ALLEY_KEEP_TIME;
                CCarAI::AddPoliceCarOccupants(pCar1, false);

                pCar2->AutoPilot.CruiseSpeed = 4;
                pCar2->SetStatus(STATUS_PHYSICS);
                if (Type == SP_TWOFASTCOPCARSINALLEY)
                    pCar2->AutoPilot.CruiseSpeed = SETPIECE_ALLEY_CRUISE_SPEED;
                else
                    pCar2->AutoPilot.CruiseSpeed = 4;
                pCar2->AutoPilot.ActualSpeed = pCar2->AutoPilot.CruiseSpeed;
                pCar2->AutoPilot.DrivingMode = CAutoPilot::DRIVINGMODE_SLOWDOWNFORCARS;
                pCar2->AutoPilot.Mission = CAutoPilot::MISSION_SLOWLY_DRIVE_TOWARDS_PLAYER_1;
                pCar2->AutoPilot.TargetCoors = CVector(GetHelperPoint2X(), GetHelperPoint2Y(), 0.0f);
                pCar2->DontUseSmallerRemovalRange = CTimer::GetTimeInMilliseconds() + SETPIECE_ALLEY_KEEP_TIME;
                CCarAI::AddPoliceCarOccupants(pCar2, false);

                LastActivationTime = CTimer::GetTimeInMilliseconds();
                break;
            case SP_CARBLOCKINGPLAYERFROMSIDE:
                if (FindPlayerPed(-1)->GetWantedLevel() < 2)
                    return;
                if (!FindPlayerVehicle(-1, false))
                    return;

                if ((FindPlayerCoors(-1).x - GetGenerationCoors1X()) * FindPlayerSpeed(-1).x +
                        (FindPlayerCoors(-1).y - GetGenerationCoors1Y()) * FindPlayerSpeed(-1).y <
                    0.0f)
                {
                    pCar1 = TryToGenerateCopCar(GetGenerationCoors1(), GetHelperPoint1());
                    if (!pCar1)
                        return;

                    pCar1->SetStatus(STATUS_PHYSICS);
                    pCar1->AutoPilot.CruiseSpeed = SETPIECE_SIDE_CRUISE_SPEED;
                    pCar1->AutoPilot.DrivingMode = CAutoPilot::DRIVINGMODE_PLOUGHTHROUGH;
                    pCar1->AutoPilot.Mission = CAutoPilot::MISSION_BLOCKPLAYER_FORWARDANDBACK;
                    pCar1->AutoPilot.TempAction = CAutoPilot::TEMPACT_GOFORWARD;
                    pCar1->AutoPilot.TempActionFinish = CTimer::GetTimeInMilliseconds() + SETPIECE_SIDE_ACTION_TIME;
                    pCar1->DontUseSmallerRemovalRange = CTimer::GetTimeInMilliseconds() + SETPIECE_KEEP_TIME;
                    pCar1->m_vecMoveSpeed = pCar1->GetMatrix().GetForward() * (2.0f / 3.0f);
                    CCarAI::AddPoliceCarOccupants(pCar1, false);

                    LastActivationTime = CTimer::GetTimeInMilliseconds();
                }
                break;
            case SP_CARRAMMINGPLAYERFROMSIDE:
                if (FindPlayerPed(-1)->GetWantedLevel() < 2)
                    return;
                if (!FindPlayerVehicle(-1, false))
                    return;

                if ((FindPlayerCoors(-1).x - GetGenerationCoors1X()) * FindPlayerSpeed(-1).x +
                        (FindPlayerCoors(-1).y - GetGenerationCoors1Y()) * FindPlayerSpeed(-1).y <
                    0.0f)
                {
                    pCar1 = TryToGenerateCopCar(GetGenerationCoors1(), GetHelperPoint1());
                    if (!pCar1)
                        return;

                    pCar1->SetStatus(STATUS_PHYSICS);
                    pCar1->AutoPilot.CruiseSpeed = SETPIECE_SIDE_CRUISE_SPEED;
                    pCar1->AutoPilot.DrivingMode = CAutoPilot::DRIVINGMODE_AVOIDCARS;
                    pCar1->AutoPilot.Mission = CAutoPilot::MISSION_RAMPLAYER_CLOSE;
                    pCar1->AutoPilot.TempAction = CAutoPilot::TEMPACT_GOFORWARD;
                    pCar1->AutoPilot.TempActionFinish = CTimer::GetTimeInMilliseconds() + SETPIECE_SIDE_ACTION_TIME;
                    pCar1->DontUseSmallerRemovalRange = CTimer::GetTimeInMilliseconds() + SETPIECE_KEEP_TIME;
                    pCar1->m_vecMoveSpeed = pCar1->GetMatrix().GetForward() * (2.0f / 3.0f);
                    CCarAI::AddPoliceCarOccupants(pCar1, false);

                    LastActivationTime = CTimer::GetTimeInMilliseconds();
                }
                break;
            case SP_CREATECOPPERONFOOT:
            {
                if (FindPlayerPed(-1)->GetWantedLevel() < 1)
                    return;
                if (FindPlayerVehicle(-1, false))
                    return;

                pCopPed1 = TryToGenerateCopPed(GetGenerationCoors1());
                if (!pCopPed1)
                    return;

                HeightZ = CWorld::FindGroundZForCoord(GetHelperPoint1X(), GetHelperPoint1Y());
                pCopPed1->DontUseSmallerRemovalRange = CTimer::GetTimeInMilliseconds() + SETPIECE_KEEP_TIME;
                pCopPed1->m_nPedFlags.bCullExtraFarAway = true;

                CTask *pTask = new CTaskComplexGoToPointAndStandStill(
                    PEDMOVE_RUN, CVector(GetHelperPoint1X(), GetHelperPoint1Y(), HeightZ),
                    CTaskComplexGoToPointAndStandStill::ms_fTargetRadius,
                    CTaskComplexGoToPointAndStandStill::ms_fSlowDownDistance, false, false);
                pCopPed1->GetPedIntelligence()->AddTaskPrimary(new CTaskComplexBeCop(PEDMOVE_WALK, 0, pTask), false);

                LastActivationTime = CTimer::GetTimeInMilliseconds();
                break;
            }
            case SP_CREATETWOCOPPERSONFOOT:
            {
                if (FindPlayerPed(-1)->GetWantedLevel() < 1)
                    return;
                if (FindPlayerVehicle(-1, false))
                    return;

                pCopPed1 = TryToGenerateCopPed(GetGenerationCoors1());
                if (!pCopPed1)
                    return;

                HeightZ = CWorld::FindGroundZForCoord(GetHelperPoint1X(), GetHelperPoint1Y());
                pCopPed1->DontUseSmallerRemovalRange = CTimer::GetTimeInMilliseconds() + SETPIECE_KEEP_TIME;
                pCopPed1->m_nPedFlags.bCullExtraFarAway = true;

                CTask *pTask = new CTaskComplexGoToPointAndStandStill(
                    PEDMOVE_RUN, CVector(GetHelperPoint1X(), GetHelperPoint1Y(), HeightZ),
                    CTaskComplexGoToPointAndStandStill::ms_fTargetRadius,
                    CTaskComplexGoToPointAndStandStill::ms_fSlowDownDistance, false, false);
                pCopPed1->GetPedIntelligence()->AddTaskPrimary(new CTaskComplexBeCop(PEDMOVE_WALK, 0, pTask), false);

                pCopPed2 = TryToGenerateCopPed(GetGenerationCoors2());
                if (pCopPed2)
                {
                    HeightZ = CWorld::FindGroundZForCoord(GetHelperPoint2X(), GetHelperPoint2Y());
                    pCopPed2->DontUseSmallerRemovalRange = CTimer::GetTimeInMilliseconds() + SETPIECE_KEEP_TIME;
                    pCopPed2->m_nPedFlags.bCullExtraFarAway = true;

                    // original bug (probably): the second cop runs to HelperPoint1, at the ground height of
                    // HelperPoint2
                    CTask *pTask = new CTaskComplexGoToPointAndStandStill(
                        PEDMOVE_RUN, CVector(GetHelperPoint1X(), GetHelperPoint1Y(), HeightZ),
                        CTaskComplexGoToPointAndStandStill::ms_fTargetRadius,
                        CTaskComplexGoToPointAndStandStill::ms_fSlowDownDistance, false, false);
                    pCopPed2->GetPedIntelligence()->AddTaskPrimary(new CTaskComplexBeCop(PEDMOVE_WALK, 0, pTask),
                                                                   false);
                }
                else
                {
                    CWorld::Remove(pCopPed1);
                    delete pCopPed1;
                    return;
                }

                LastActivationTime = CTimer::GetTimeInMilliseconds();
                break;
            }
            case SP_TWOCARSBLOCKINGPLAYERFROMSIDE:
                if (FindPlayerPed(-1)->GetWantedLevel() < 2)
                    return;
                if (!FindPlayerVehicle(-1, false))
                    return;

                if ((FindPlayerCoors(-1).x - GetGenerationCoors1X()) * FindPlayerSpeed(-1).x +
                        (FindPlayerCoors(-1).y - GetGenerationCoors1Y()) * FindPlayerSpeed(-1).y <
                    0.0f)
                {
                    pCar1 = TryToGenerateCopCar(GetGenerationCoors1(), GetHelperPoint1());
                    if (pCar1)
                    {
                        pCar1->SetStatus(STATUS_PHYSICS);
                        pCar1->AutoPilot.CruiseSpeed = SETPIECE_SIDE_CRUISE_SPEED;
                        pCar1->AutoPilot.DrivingMode = CAutoPilot::DRIVINGMODE_PLOUGHTHROUGH;
                        pCar1->AutoPilot.Mission = CAutoPilot::MISSION_BLOCKPLAYER_FORWARDANDBACK;
                        pCar1->AutoPilot.TempAction = CAutoPilot::TEMPACT_GOFORWARD;
                        pCar1->AutoPilot.TempActionFinish = CTimer::GetTimeInMilliseconds() + SETPIECE_SIDE_ACTION_TIME;
                        pCar1->DontUseSmallerRemovalRange = CTimer::GetTimeInMilliseconds() + SETPIECE_KEEP_TIME;
                        pCar1->m_vecMoveSpeed = pCar1->GetMatrix().GetForward() * (2.0f / 3.0f);
                        CCarAI::AddPoliceCarOccupants(pCar1, false);

                        LastActivationTime = CTimer::GetTimeInMilliseconds();
                    }
                }

                if ((FindPlayerCoors(-1).x - GetGenerationCoors2X()) * FindPlayerSpeed(-1).x +
                        (FindPlayerCoors(-1).y - GetGenerationCoors2Y()) * FindPlayerSpeed(-1).y <
                    0.0f)
                {
                    pCar2 = TryToGenerateCopCar(GetGenerationCoors2(), GetHelperPoint2());
                    if (!pCar2)
                        return;

                    pCar2->SetStatus(STATUS_PHYSICS);
                    pCar2->AutoPilot.CruiseSpeed = SETPIECE_SIDE_CRUISE_SPEED;
                    pCar2->AutoPilot.DrivingMode = CAutoPilot::DRIVINGMODE_PLOUGHTHROUGH;
                    pCar2->AutoPilot.Mission = CAutoPilot::MISSION_BLOCKPLAYER_FORWARDANDBACK;
                    pCar2->AutoPilot.TempAction = CAutoPilot::TEMPACT_GOFORWARD;
                    pCar2->AutoPilot.TempActionFinish = CTimer::GetTimeInMilliseconds() + SETPIECE_SIDE_ACTION_TIME;
                    pCar2->DontUseSmallerRemovalRange = CTimer::GetTimeInMilliseconds() + SETPIECE_KEEP_TIME;
                    pCar2->m_vecMoveSpeed = pCar2->GetMatrix().GetForward() * (2.0f / 3.0f);
                    CCarAI::AddPoliceCarOccupants(pCar2, false);

                    LastActivationTime = CTimer::GetTimeInMilliseconds();
                }
                break;
            case SP_TWOCARSRAMMINGPLAYERFROMSIDE:
                if (FindPlayerPed(-1)->GetWantedLevel() < 2)
                    return;
                if (!FindPlayerVehicle(-1, false))
                    return;

                if ((FindPlayerCoors(-1).x - GetGenerationCoors1X()) * FindPlayerSpeed(-1).x +
                        (FindPlayerCoors(-1).y - GetGenerationCoors1Y()) * FindPlayerSpeed(-1).y <
                    0.0f)
                {
                    pCar1 = TryToGenerateCopCar(GetGenerationCoors1(), GetHelperPoint1());
                    if (pCar1)
                    {
                        pCar1->SetStatus(STATUS_PHYSICS);
                        pCar1->AutoPilot.CruiseSpeed = SETPIECE_SIDE_CRUISE_SPEED;
                        pCar1->AutoPilot.DrivingMode = CAutoPilot::DRIVINGMODE_AVOIDCARS;
                        pCar1->AutoPilot.Mission = CAutoPilot::MISSION_RAMPLAYER_CLOSE;
                        pCar1->AutoPilot.TempAction = CAutoPilot::TEMPACT_GOFORWARD;
                        pCar1->AutoPilot.TempActionFinish = CTimer::GetTimeInMilliseconds() + SETPIECE_SIDE_ACTION_TIME;
                        pCar1->DontUseSmallerRemovalRange = CTimer::GetTimeInMilliseconds() + SETPIECE_KEEP_TIME;
                        pCar1->m_vecMoveSpeed = pCar1->GetMatrix().GetForward() * (2.0f / 3.0f);
                        CCarAI::AddPoliceCarOccupants(pCar1, false);

                        LastActivationTime = CTimer::GetTimeInMilliseconds();
                    }
                }

                if ((FindPlayerCoors(-1).x - GetGenerationCoors2X()) * FindPlayerSpeed(-1).x +
                        (FindPlayerCoors(-1).y - GetGenerationCoors2Y()) * FindPlayerSpeed(-1).y <
                    0.0f)
                {
                    pCar2 = TryToGenerateCopCar(GetGenerationCoors2(), GetHelperPoint2());
                    if (!pCar2)
                        return;

                    pCar2->SetStatus(STATUS_PHYSICS);
                    pCar2->AutoPilot.CruiseSpeed = SETPIECE_SIDE_CRUISE_SPEED;
                    pCar2->AutoPilot.DrivingMode = CAutoPilot::DRIVINGMODE_AVOIDCARS;
                    pCar2->AutoPilot.Mission = CAutoPilot::MISSION_RAMPLAYER_CLOSE;
                    pCar2->AutoPilot.TempAction = CAutoPilot::TEMPACT_GOFORWARD;
                    pCar2->AutoPilot.TempActionFinish = CTimer::GetTimeInMilliseconds() + SETPIECE_SIDE_ACTION_TIME;
                    pCar2->DontUseSmallerRemovalRange = CTimer::GetTimeInMilliseconds() + SETPIECE_KEEP_TIME;
                    pCar2->m_vecMoveSpeed = pCar2->GetMatrix().GetForward() * (2.0f / 3.0f);
                    CCarAI::AddPoliceCarOccupants(pCar2, false);

                    LastActivationTime = CTimer::GetTimeInMilliseconds();
                }
                break;
            }
        }
    }
}

CAutomobile *CSetPiece::TryToGenerateCopCar(CVector2D Coors, CVector2D DirectionPoint)
{
    CVector PlaceCoors, Front;
    CColPoint TestColPoint;
    CEntity *TestEntity;
    CAutomobile *pCar;

    Int32 MI = CStreaming::GetDefaultCopCarModel(true);

    if (MI < 0)
        return NULL;

    pCar = new CAutomobile(MI, RANDOM_VEHICLE, true);

    PlaceCoors = CVector(Coors.x, Coors.y, SETPIECE_GROUND_TEST_HEIGHT);
    if (CWorld::ProcessVerticalLine(PlaceCoors, -1000.0f, TestColPoint, TestEntity, true, false, false, false, true,
                                    false, NULL))
    {
        PlaceCoors.z = TestColPoint.GetPosition().z + pCar->GetHeightAboveRoad();
    }

    Front = CVector(DirectionPoint.x - Coors.x, DirectionPoint.y - Coors.y, 0.0f);
    Front.Normalise();

    pCar->GetMatrix().xy = Front.x;
    pCar->GetMatrix().yy = Front.y;
    pCar->GetMatrix().zy = 0.0f;
    pCar->GetMatrix().xx = Front.y;
    pCar->GetMatrix().yx = -Front.x;
    pCar->GetMatrix().zx = 0.0f;
    pCar->GetMatrix().xz = 0.0f;
    pCar->GetMatrix().yz = 0.0f;
    pCar->GetMatrix().zz = 1.0f;
    pCar->GetMatrix().tx = PlaceCoors.x;
    pCar->GetMatrix().ty = PlaceCoors.y;
    pCar->GetMatrix().tz = PlaceCoors.z;

    Int16 Num;
    CWorld::FindObjectsKindaColliding(PlaceCoors, pCar->GetBoundRadius(), false, &Num, 16, NULL, false, true, true,
                                      false, false);
    if (Num == 0)
    {
        pCar->ChangeLawEnforcerState(true);
        CWorld::Add(pCar);
        return pCar;
    }

    delete pCar;
    return NULL;
}

CCopPed *CSetPiece::TryToGenerateCopPed(CVector2D Coors)
{
    CVector PlaceCoors;
    CColPoint TestColPoint;
    CEntity *TestEntity;
    CCopPed *pCopPed = NULL;

    PlaceCoors = CVector(Coors.x, Coors.y, SETPIECE_GROUND_TEST_HEIGHT);
    if (CWorld::ProcessVerticalLine(PlaceCoors, -1000.0f, TestColPoint, TestEntity, true, false, false, false, true,
                                    false, NULL))
    {
        PlaceCoors.z = TestColPoint.GetPosition().z + SETPIECE_COP_HEIGHT_ABOVE_GROUND;
    }

    Int16 Num;
    CWorld::FindObjectsKindaColliding(PlaceCoors, 0.6f, false, &Num, 16, NULL, false, true, true, false, false);
    if (Num == 0)
    {
        pCopPed = new CCopPed(COPTYPE_NORMAL);
        pCopPed->GetMatrix().tx = PlaceCoors.x;
        pCopPed->GetMatrix().ty = PlaceCoors.y;
        pCopPed->GetMatrix().tz = PlaceCoors.z;
        CWorld::Add(pCopPed);
    }

    return pCopPed;
}
