#include "TaskGoTo.h"
#include "TaskBasic.h"
#include "TaskCar.h"
#include "TaskManager.h"
#include "TaskAnims.h"
#include "../Audio/PC/GlobalSpeechContexts.h"
#include "../Control/Route.h"
#include "../Control/pathfind.h"
#include "../Core/General.h"
#include "../Core/Timer.h"
#include "../Core/World.h"
#include "../Event/Events.h"
#include "../Event/EventGroup.h"
#include "../Maths/Maths.h"
#include "../ModelInfo/ModelInfo.h"
#include "../Peds/Ped.h"
#include "../Peds/PedIntelligence.h"
#include "../Vehicles/Vehicle.h"
#include "../Animation/AnimManager.h"
#include "../Animation/AnimBlendAssocGroup.h"
#include "../Core/Pad.h"
#include "../Core/SurfaceTable.h"
#include "../Peds/PlayerPed.h"
#include "../Ragdoll/IKChain.h"
#include "../Weapons/WeaponInfo.h"
#include "../Core/player.h"
#include "TaskSecondary.h"
#include "TaskAttack.h"
#include "../Peds/pedplacement.h"
#include "../EventHandler/EventHandler.h"
#include "../Event/EventTypes.h"
#include "TaskGangs.h"
#include "TaskCollisionResponse.h"
#include "../Peds/PedGeometryAnalyser.h"
#include "../Interiors/InteriorManager.h"
#include "../Interiors/Interior.h"
#include "../Collision/ColModel.h"
#include "../Collision/ColSphere.h"
#include "../Peds/PedGroup.h"
#include "../Control/gamelogic.h"
#include "../Core/Wanted.h"
#include "../Peds/PedType.h"
#include "../Peds/copped.h"
#include "../Renderer/Streaming.h"
#include "TaskCarUtils.h"
#include "TaskPolice.h"
#include <float.h>
#include "../Peds/PedAttractor.h"
#include "../Renderer/2DEffect.h"
#include "TaskCarAccessories.h"
#include "TaskSeekEntity.h"
#include "../Animation/RpAnimBlend.h"
#include "../Control/entryexits.h"
#include "../Objects/Object.h"

// names ours, not the original's (unconfirmed)
#define TARGET_SIDE_LOWER_X 1  // m_TargetSideFlags: the sides of the target the ped has been on
#define TARGET_SIDE_HIGHER_X 2
#define TARGET_SIDE_LOWER_Y 4
#define TARGET_SIDE_HIGHER_Y 8
#define TARGET_SIDE_ALL 15  // all four: it has gone round the target
#define GOTO_LOOK_AT_MIN_DIST_SQR 9.0f  // a walking ped looks ahead at targets farther than this,
#define GOTO_LOOK_AT_HEIGHT 0.61f  // at about head height above its feet,
#define GOTO_LOOK_AT_TIME_MS 5000  // for this long
#define SPRINT_DISTANCE_NEVER 100000000.0f  // SelectMoveState's sprint distance for a ped that only runs
#define SPRINT_DISTANCE_SPRINTING 10.0f  // and for one sprinting
#define GOTO_SHOOTING_GUN_CONTROL_TIME_MS 600000
#define WANDER_NUM_DIRECTIONS 8  // a wander direction is an eighth of a turn
#define EXPENSIVE_CAR_VALUE 40000  // a car worth more than this (its handling's nMonetaryValue)
#define PUNTER_CAR_VALUE_ALWAYS 50000  // a punter's car worth this or more always gets solicited

const float CTaskSimpleGoTo::ms_fTargetRadius = 0.5f;

// the cosine of 22.5 degrees: a target further off the ped's heading than that makes it look (SetUpIK). Through
// CMaths::Cos, not static: the line's column (63:30) and the initializers' order (this one first, so eagerly emitted)
const float g_PedIkDiffDot = CMaths::Cos(PI / 8.0f);

// The DWARF's file-scope constant (TaskGoTo.cpp:65): a vehicle slower than this (0.125 squared) counts as stopped
const float g_VehicleAtRestSqr = 0.015625f;

CTaskSimpleGoTo::CTaskSimpleGoTo(const int iMoveState, const CVector &vTarget, const float fTargetRadius)
    : CTaskSimple(),
      m_iMoveState(iMoveState),
      m_vTarget(vTarget),
      m_fTargetRadius(fTargetRadius)
{
    m_TargetSideFlags = 0;
    m_bDoingIK = false;
    m_bNewTarget = false;
}

CTaskSimpleGoTo::~CTaskSimpleGoTo()
{
}

bool CTaskSimpleGoTo::HasCircledTarget(CPed *pPed)
{
    CVector pos = pPed->GetPosition();
    // m_TargetSideFlags records which sides of the target the ped has been on (1: smaller x, 2: larger x, 4: smaller
    // y, 8: larger y); all four means it has gone round the target
    if (pPed->m_nPedFlags.bIgnoreHeightCheckOnGotoPointTask || CMaths::Abs(pos.z - m_vTarget.z) < 2.0f)
    {
        if (pos.x < m_vTarget.x)
            m_TargetSideFlags |= TARGET_SIDE_LOWER_X;
        else if (pos.x > m_vTarget.x)
            m_TargetSideFlags |= TARGET_SIDE_HIGHER_X;
        if (pos.y < m_vTarget.y)
            m_TargetSideFlags |= TARGET_SIDE_LOWER_Y;
        else if (pos.y > m_vTarget.y)
            m_TargetSideFlags |= TARGET_SIDE_HIGHER_Y;
        if (m_TargetSideFlags == TARGET_SIDE_ALL)
            return true;
    }
    return false;
}

void CTaskSimpleGoTo::SetUpIK(CPed *pPed)
{
    CPad *pPad = CPad::GetPad(0);
    if (!pPed->GetIsOnScreen() || m_bDoingIK || g_ikChainMan.GetLookAtEntity(pPed) ||
        pPed->GetPedIntelligence()->GetTaskSecondaryIK())
        return;
    if (FindPlayerPed(-1) == pPed && !pPad->DisablePlayerControls)
        return;
    if (m_pParent && (m_pParent->GetTaskType() == CTaskTypes::TASK_COMPLEX_AVOID_OTHER_PED_WHILE_WANDERING ||
                      m_pParent->GetTaskType() == CTaskTypes::TASK_COMPLEX_AVOID_ENTITY))
        return;
    CVector vecToTarget = m_vTarget - pPed->GetPosition();
    float distToTargetSqr = vecToTarget.MagnitudeSqr();
    if (distToTargetSqr > GOTO_LOOK_AT_MIN_DIST_SQR)
    {
        vecToTarget.Normalise();
        CMatrix &mat = pPed->GetMatrix();
        float dot = DotProduct(vecToTarget, mat.GetForward());
        if (dot < g_PedIkDiffDot)
        {
            // look 2 units past the target, at the ped's head height
            CVector lookAtPos = m_vTarget;
            lookAtPos.z = pPed->GetPosition().z;
            lookAtPos += vecToTarget * 2.0f;
            lookAtPos.z += GOTO_LOOK_AT_HEIGHT;
            RwV3d offsetPos = lookAtPos;
            g_ikChainMan.LookAt("TaskGoTo", pPed, NULL, GOTO_LOOK_AT_TIME_MS, -1, &offsetPos, false, IK_LOOK_AT_SPEED,
                                IK_LOOK_AT_BLEND_TIME, IK_LOOK_AT_PRIORITY, false);
            m_bDoingIK = true;
        }
    }
}

void CTaskSimpleGoTo::QuitIK(CPed *pPed)
{
    if (m_bDoingIK && g_ikChainMan.IsLooking(pPed))
        g_ikChainMan.AbortLookAt(pPed, 250);
}

CTaskSimpleGoToPoint::CTaskSimpleGoToPoint(const int iMoveState, const CVector &vTarget, const float fTargetRadius,
                                           const bool bSlowSmoothlyApproachTarget, const bool bMustOverShootTarget)
    : CTaskSimpleGoTo(iMoveState, vTarget, fTargetRadius)
{
    m_bSlowSmoothlyApproachTarget = bSlowSmoothlyApproachTarget;
    m_bAborting = false;
    m_bSuccessful = false;
    m_bMustOverShootTarget = bMustOverShootTarget;
    m_bDontCompleteThisFrame = false;
}

CTaskSimpleGoToPoint::~CTaskSimpleGoToPoint()
{
}

bool CTaskSimpleGoToPoint::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    QuitIK(pPed);
    if (iPriority == ABORT_PRIORITY_URGENT || iPriority == ABORT_PRIORITY_IMMEDIATE)
    {
        if (iPriority == ABORT_PRIORITY_IMMEDIATE)
        {
            CTaskSimpleStandStill task(0, false, false, 8.0f);
            task.ProcessPed(pPed);
        }
        return true;
    }
    m_bAborting = true;
    return false;
}

// From the DWARF: vDir is declared before vDiff's FromSubtract (291, 292) and set per component; dz (293) is the
// CMaths::Abs of the height difference (Abs is inlined at 293, its argument's vTarget.z at column 51); the heading goes
// through SetDesiredHeading (inlined at 422)
bool CTaskSimpleGoToPoint::ProcessPed(CPed *pPed)
{
    pPed->m_ik.SetFlag(PEDIK_SLOPE_PITCH);
    if (HasCircledTarget(pPed) && !m_bDontCompleteThisFrame)
    {
        m_bSuccessful = true;
        QuitIK(pPed);
        return true;
    }
    if (pPed->m_nPedFlags.bHasJustLeftCar)
    {
        pPed->GetPedIntelligence()->GetEventScanner()->ScanForEventsNow(
            *pPed, CEventScanner::VEHICLE_POTENTIAL_COLLISION_SCAN);
        pPed->m_nPedFlags.bHasJustLeftCar = false;
    }
    else if (pPed->m_nPedFlags.bHasJustSoughtCover)
    {
        pPed->GetPedIntelligence()->GetEventScanner()->ScanForEventsNow(
            *pPed, CEventScanner::BUILDING_POTENTIAL_COLLISION_SCAN);
        pPed->m_nPedFlags.bHasJustSoughtCover = false;
    }
    else
    {
        const CVector &vPedPos = pPed->GetPosition();
        const CVector &vTarget = m_vTarget;
        CVector vDiff;
        CVector2D vDir;
        vDiff.FromSubtract(vTarget, vPedPos);
        const float dz = CMaths::Abs(vPedPos.z - vTarget.z);
        vDir.x = vDiff.x;
        vDir.y = vDiff.y;
        const float fDistSqr = vDir.MagnitudeSqr();
        vDir.Normalise();
        if (pPed->GetPedIntelligence()->GetTaskDuck(false))
        {
            float fSpeed = 1.1f;
            if (m_iMoveState == PEDMOVE_WALK)
                fSpeed = 0.75f;
            pPed->GetPedIntelligence()->GetTaskDuck(false)->ControlDuckMove(CVector2D(0.0f, -fSpeed));
        }
        else
        {
            pPed->SetMoveState((eMoveState)m_iMoveState);
            if (pPed->IsPlayer() == true)
            {
                if (!CPad::GetPad(0)->DisablePlayerControls)
                {
                    bool bCanSprint = true;
                    if (CWeaponInfo::GetWeaponInfo(pPed->GetWeapon()->GetWeaponType(), WEAPONSKILL_STD)
                            ->IsWeaponFlagSet(WEAPONINFO_HEAVY) ||
                        (pPed->GetPedIntelligence()->GetTaskHold(false) &&
                         pPed->GetPedIntelligence()->GetTaskHold(false)->GetIsAnimPlaying()))
                        bCanSprint = false;
                    else
                    {
                        // no sprinting where it's barred, on a no-sprint surface, or with a motion group whose sprint
                        // is just its run
                        CAnimBlendAssocGroup *pAssocGroup = CAnimManager::GetAnimBlendAssoc(pPed->m_motionAnimGroup);
                        if (pPed->GetPlayerData()->m_bPlayerSprintDisabled ||
                            g_surfaceInfos.CantSprintOn(pPed->m_LastMaterialToHaveBeenStandingOn) ||
                            pAssocGroup->GetAnimation(ANIM_STD_RUN)->GetAnimHierarchy() ==
                                pAssocGroup->GetAnimation(ANIM_STD_RUNFAST)->GetAnimHierarchy())
                            bCanSprint = false;
                    }
                    if (bCanSprint && ((CPlayerPed *)pPed)->ControlButtonSprint(SPRINT_ON_FOOT) >= 1.0f)
                        pPed->SetMoveState(PEDMOVE_SPRINT);
                    else if (pPed->GetMoveState() == PEDMOVE_SPRINT)
                        pPed->SetMoveState(PEDMOVE_RUN);
                    if (m_bSlowSmoothlyApproachTarget)
                        ((CPlayerPed *)pPed)->SetPlayerMoveBlendRatio(&m_vTarget);
                    else
                        ((CPlayerPed *)pPed)->SetPlayerMoveBlendRatio(NULL);
                }
                else
                    ((CPlayerPed *)pPed)->SetPlayerMoveBlendRatio(NULL);
                ((CPlayerPed *)pPed)->SetRealMoveAnim();
            }
            else
                pPed->SetMoveAnim();
        }
        const bool bInRange = fDistSqr < m_fTargetRadius * m_fTargetRadius;
        CVector vDiffLast;
        vDiffLast.FromSubtract(vTarget, m_vLastPedPos);
        m_vLastPedPos = vPedPos;
        const bool bHasOverShotTarget = vDiff.x * vDiffLast.x + vDiff.y * vDiffLast.y < 0.0f;
        if (bInRange && !m_bDontCompleteThisFrame &&
            (pPed->m_nPedFlags.bIgnoreHeightCheckOnGotoPointTask || dz < 2.0f) &&
            (bHasOverShotTarget || !m_bMustOverShootTarget))
        {
            m_bSuccessful = true;
            QuitIK(pPed);
            return true;
        }
        if (!m_bMustOverShootTarget)
        {
            CVector projDiff;
            projDiff.FromAdd(vPedPos, pPed->m_vecMoveSpeed * CTimer::GetTimeStep());
            projDiff.FromSubtract(vTarget, projDiff);
            float d1 = vDiff.x * projDiff.x + vDiff.y * projDiff.y;
            if (!m_bDontCompleteThisFrame && d1 <= 0.0f)
            {
                m_bSuccessful = true;
                QuitIK(pPed);
                return true;
            }
        }
        if (m_bAborting)
        {
            QuitIK(pPed);
            return true;
        }
        float fDesiredHeading = CGeneral::GetRadianAngleBetweenPoints(vDir.x, vDir.y, 0.0f, 0.0f);
        fDesiredHeading = CGeneral::LimitRadianAngle(fDesiredHeading);
        pPed->SetDesiredHeading(fDesiredHeading);
    }
    if (m_bNewTarget)
    {
        QuitIK(pPed);
        m_bNewTarget = false;
    }
    SetUpIK(pPed);
    m_bDontCompleteThisFrame = false;
    return false;
}

const float CTaskSimpleAchieveHeading::ms_fHeadingChangeRateFrac = 0.5f;
const float CTaskSimpleAchieveHeading::ms_fHeadingTolerance = 0.2f;

CTaskSimpleAchieveHeading::CTaskSimpleAchieveHeading(const float fDesiredHeading, const float fHeadingChangeRateFrac,
                                                     const float fHeadingTolerance)
    : CTaskSimple(),
      m_bDoingIK(false)
{
    SetHeading(fDesiredHeading, fHeadingChangeRateFrac, fHeadingTolerance, true);
}

CTaskSimpleAchieveHeading::~CTaskSimpleAchieveHeading()
{
}

void CTaskSimpleAchieveHeading::QuitIK(CPed *pPed)
{
    if (m_bDoingIK && g_ikChainMan.IsLooking(pPed))
        g_ikChainMan.AbortLookAt(pPed, 250);
}

bool CTaskSimpleAchieveHeading::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    QuitIK(pPed);
    if (iPriority == ABORT_PRIORITY_IMMEDIATE)
    {
        pPed->SetDesiredHeading(pPed->GetCurrentHeading());
        pPed->RestoreHeadingRate();
        return true;
    }
    m_fHeadingTolerance = TWOPI;
    pPed->SetDesiredHeading(pPed->GetCurrentHeading());
    return false;
}

void CTaskSimpleAchieveHeading::SetUpIK(CPed *pPed)
{
    CPad *pPad = CPad::GetPad(0);
    if (FindPlayerPed(-1) == pPed && !pPad->DisablePlayerControls)
        return;
    if (!pPed->GetIsOnScreen() || m_bDoingIK || g_ikChainMan.GetLookAtEntity(pPed) ||
        pPed->GetPedIntelligence()->GetTaskSecondaryIK())
        return;
    if (m_pParent && (m_pParent->GetTaskType() == CTaskTypes::TASK_COMPLEX_AVOID_OTHER_PED_WHILE_WANDERING ||
                      m_pParent->GetTaskType() == CTaskTypes::TASK_COMPLEX_AVOID_ENTITY))
        return;
    // look 2 units ahead along the heading to achieve, at head height
    CVector lookAtPos(pPed->GetPosition().x + 2.0f * CMaths::Sin(m_fDesiredHeading),
                      pPed->GetPosition().y + 2.0f * CMaths::Cos(m_fDesiredHeading),
                      pPed->GetPosition().z + GOTO_LOOK_AT_HEIGHT);
    RwV3d offsetPos = lookAtPos;
    g_ikChainMan.LookAt("TaskAchvHeading", pPed, NULL, GOTO_LOOK_AT_TIME_MS, -1, &offsetPos, false, IK_LOOK_AT_SPEED,
                        IK_LOOK_AT_BLEND_TIME, IK_LOOK_AT_PRIORITY, false);
    m_bDoingIK = true;
}

bool CTaskSimpleAchieveHeading::ProcessPed(CPed *pPed)
{
    if (pPed->m_nPedFlags.bInVehicle)
        return true;
    pPed->RestoreHeadingRate();
    pPed->SetHeadingChangeRate(pPed->GetHeadingChangeRate() * m_fHeadingChangeRateFrac);
    pPed->SetMoveState(PEDMOVE_STILL);
    pPed->SetMoveAnim();
    pPed->SetDesiredHeading(m_fDesiredHeading);
    float fDiff = CMaths::Abs(CGeneral::LimitRadianAngle(CMaths::Abs(m_fDesiredHeading - pPed->GetCurrentHeading())));
    if (fDiff < m_fHeadingTolerance)
    {
        pPed->SetDesiredHeading(pPed->GetCurrentHeading());
        pPed->RestoreHeadingRate();
        QuitIK(pPed);
        return true;
    }
    SetUpIK(pPed);
    return false;
}

const float CTaskComplexGoToPointAndStandStill::ms_fTargetRadius = 0.5f;
const float CTaskComplexGoToPointAndStandStill::ms_fSlowDownDistance = 2.0f;

CTaskComplexGoToPointAndStandStill::CTaskComplexGoToPointAndStandStill(const int iMoveState, const CVector &vTarget,
                                                                       const float fTargetRadius,
                                                                       const float fSlowDownDistance,
                                                                       const bool bMustOverShootTarget,
                                                                       const bool bStopExactly)
    : CTaskComplex(),
      m_iMoveState(iMoveState)
{
    m_bMustOverShootTarget = bMustOverShootTarget;
    m_bStopExactly = bStopExactly;
    m_bTrackingEntity = false;
    m_bWasSuccessful = false;
    SetTarget(vTarget, fTargetRadius, fSlowDownDistance, false);
    if (m_bStopExactly)
    {
        m_bMustOverShootTarget = false;
        if (m_iMoveState >= PEDMOVE_JOG)
            m_fTargetRadius = m_fTargetRadius < 1.0f ? 1.0f : m_fTargetRadius;
        else
            m_fTargetRadius = m_fTargetRadius < 0.5f ? 0.5f : m_fTargetRadius;
        m_fSlowDownDistance = 0.0f;
    }
}

CTaskComplexGoToPointAndStandStill::~CTaskComplexGoToPointAndStandStill()
{
}

CTask *CTaskComplexGoToPointAndStandStill::CreateNextSubTask(CPed *pPed)
{
    CTask *p = NULL;
    switch (m_pSubTask->GetTaskType())
    {
    case CTaskTypes::TASK_COMPLEX_LEAVE_CAR:
        p = CreateSubTask(
            !pPed->m_nPedFlags.bInVehicle ? CTaskTypes::TASK_SIMPLE_GO_TO_POINT : CTaskTypes::TASK_FINISHED, pPed);
        break;
    case CTaskTypes::TASK_SIMPLE_STAND_STILL:
        p = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
        break;
    case CTaskTypes::TASK_SIMPLE_GO_TO_POINT:
        m_bWasSuccessful = ((CTaskSimpleGoToPoint *)m_pSubTask)->WasTaskSuccessful();
        p = CreateSubTask(CTaskTypes::TASK_SIMPLE_STAND_STILL, pPed);
        break;
    }
    return p;
}

void CTaskComplexGoToPointAndStandStill::SelectMoveState(CTaskSimpleGoToPoint *pGoToPoint, CPed *pPed,
                                                         float fRunDistance, float fSprintDistance) const
{
    CVector vDiff = pPed->GetPosition() - pGoToPoint->GetTarget();
    vDiff.z = 0.0f;
    float fDistSqr = vDiff.MagnitudeSqr();
    if (fDistSqr < fRunDistance * fRunDistance)
        pGoToPoint->SetMoveState(PEDMOVE_WALK);
    else if (fDistSqr < fSprintDistance * fSprintDistance)
        pGoToPoint->SetMoveState(PEDMOVE_RUN);
    else
        pGoToPoint->SetMoveState(PEDMOVE_SPRINT);
}

CTask *CTaskComplexGoToPointAndStandStill::CreateFirstSubTask(CPed *pPed)
{
    m_bNewTarget = false;
    return CreateSubTask(
        !pPed->m_nPedFlags.bInVehicle ? CTaskTypes::TASK_SIMPLE_GO_TO_POINT : CTaskTypes::TASK_COMPLEX_LEAVE_CAR, pPed);
}

CTask *CTaskComplexGoToPointAndStandStill::CreateSubTask(int iSubTaskType, CPed *pPed) const
{
    CTask *pSubTask = NULL;
    switch (iSubTaskType)
    {
    case CTaskTypes::TASK_COMPLEX_LEAVE_CAR:
        pSubTask = new CTaskComplexLeaveCar(pPed->m_pMyVehicle, 0, 0, true, false);
        break;
    case CTaskTypes::TASK_SIMPLE_GO_TO_POINT:
        pSubTask = new CTaskSimpleGoToPoint(m_iMoveState, m_vTarget, m_fTargetRadius, false, m_bMustOverShootTarget);
        {
            CTaskSimpleGoToPoint *p = (CTaskSimpleGoToPoint *)pSubTask;
            if (m_bTrackingEntity)
                p->SetDontCompleteThisFrame();
            if (m_iMoveState == PEDMOVE_RUN)
                SelectMoveState(p, pPed, m_fSlowDownDistance, SPRINT_DISTANCE_NEVER);
            else if (m_iMoveState == PEDMOVE_SPRINT)
                SelectMoveState(p, pPed, m_fSlowDownDistance, SPRINT_DISTANCE_SPRINTING);
        }
        break;
    case CTaskTypes::TASK_SIMPLE_STAND_STILL:
        if (m_bStopExactly && m_pSubTask && m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_GO_TO_POINT)
        {
            // stopping exactly on the target: fDist becomes the stand-still's blend delta, from the distance still
            // ahead and the animation's forward speed (8 when not moving forward, at most 16)
            float fDist = DotProduct(m_vTarget - pPed->GetPosition(), pPed->m_pMat->GetForward());
            if (pPed->m_extractedVelocity.y < 0.01f)
                fDist = 8.0f;
            else
            {
                if (fDist > 0.01f)
                {
                    fDist = fDist / (pPed->m_extractedVelocity.y * 0.5f);
                    fDist = 50.0f / ((fDist - 1.0f) * CTimer::GetTimeStep());
                    if (fDist > 16.0f)
                        fDist = 16.0f;
                }
                else
                    fDist = 16.0f;
            }
            pSubTask = new CTaskSimpleStandStill(2000, false, true, fDist);
        }
        else
            pSubTask = new CTaskSimpleStandStill(1, false, false, 8.0f);
        break;
    case CTaskTypes::TASK_SIMPLE_PAUSE:
        pSubTask = new CTaskSimplePause(1);
        break;
    }
    return pSubTask;
}

CTask *CTaskComplexGoToPointAndStandStill::ControlSubTask(CPed *pPed)
{
    if (m_bNewTarget)
    {
        if (m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL) == true)
            return CreateFirstSubTask(pPed);
    }
    else if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_GO_TO_POINT)
    {
        CTaskSimpleGoToPoint *p = (CTaskSimpleGoToPoint *)m_pSubTask;
        if (m_iMoveState == PEDMOVE_RUN)
            SelectMoveState(p, pPed, m_fSlowDownDistance, SPRINT_DISTANCE_NEVER);
        else if (m_iMoveState == PEDMOVE_SPRINT)
            SelectMoveState(p, pPed, m_fSlowDownDistance, SPRINT_DISTANCE_SPRINTING);
    }
    return m_pSubTask;
}

const int CTaskComplexGoToPointAndStandStillTimed::ms_iTime = 20000;

CTaskComplexGoToPointAndStandStillTimed::CTaskComplexGoToPointAndStandStillTimed(const int iMoveState,
                                                                                 const CVector &vTarget,
                                                                                 const float fTargetRadius,
                                                                                 const float fSlowDownDistance,
                                                                                 const int iTime)
    : CTaskComplexGoToPointAndStandStill(iMoveState, vTarget, fTargetRadius, fSlowDownDistance, false, false),
      m_iTime(iTime)
{
}

CTaskComplexGoToPointAndStandStillTimed::~CTaskComplexGoToPointAndStandStillTimed()
{
}

bool CTaskComplexGoToPointAndStandStillTimed::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    const bool b = m_pSubTask->MakeAbortable(pPed, iPriority, pEvent);
    if (b && iPriority == ABORT_PRIORITY_URGENT && (!pEvent || !CEventHandler::IsTemporaryEvent(*pEvent)))
        m_timer.Stop();
    return b;
}

CTask *CTaskComplexGoToPointAndStandStillTimed::CreateFirstSubTask(CPed *pPed)
{
    if (m_iTime >= 0)
        m_timer.Set(CTimer::GetTimeInMilliseconds(), m_iTime);
    return CTaskComplexGoToPointAndStandStill::CreateFirstSubTask(pPed);
}

CTask *CTaskComplexGoToPointAndStandStillTimed::ControlSubTask(CPed *pPed)
{
    if (m_timer.IsOutOfTime() && m_pSubTask->GetTaskType() != CTaskTypes::TASK_SIMPLE_STAND_STILL &&
        CPedPlacement::FindZCoorForPed(&m_vTarget) == true)
        pPed->SetPosition(m_vTarget);
    return CTaskComplexGoToPointAndStandStill::ControlSubTask(pPed);
}

void CTaskComplexGoToPointAndStandStillTimed::StopTimer(const CEvent *pEvent)
{
    if (!CEventHandler::IsTemporaryEvent(*pEvent))
        m_timer.Stop();
}

bool CTaskComplexGoToPointUntilCollisionAndStandStill::MakeAbortable(CPed *pPed, const int iPriority,
                                                                     const CEvent *pEvent)
{
    if (pEvent)
    {
        switch (pEvent->GetEventType())
        {
        case CEventTypes::EVENT_VEHICLE_COLLISION:
        case CEventTypes::EVENT_OBJECT_COLLISION:
        case CEventTypes::EVENT_BUILDING_COLLISION:
        case CEventTypes::EVENT_POTENTIAL_WALK_INTO_BUILDING:
            // a collision only softens the walk (the subtask is asked to stop at leisure); the task carries on
            CTaskComplex::MakeAbortable(pPed, ABORT_PRIORITY_LEISURE, pEvent);
            return false;
        default:
            return CTaskComplex::MakeAbortable(pPed, iPriority, pEvent);
        }
    }
    return CTaskComplex::MakeAbortable(pPed, iPriority, pEvent);
}

const float CTaskComplexGoToPointAiming::ms_fTargetRadius = 0.5f;
const float CTaskComplexGoToPointAiming::ms_fSlowDownDistance = 4.0f;

CTaskComplexGoToPointAiming::CTaskComplexGoToPointAiming(const int iMoveState, const CVector &vMovePos,
                                                         CEntity *pAimEntity, CVector vecAimPos,
                                                         const float fTargetRadius, const float fSlowDownDistance)
    : CTaskComplex(),
      m_iMoveState(iMoveState),
      m_pAimEntity(pAimEntity),
      m_vecAimPos(vecAimPos)
{
    if (m_pAimEntity)
        REGREF(m_pAimEntity, &m_pAimEntity);
    SetTarget(vMovePos, fTargetRadius, fSlowDownDistance, false);
}

CTaskComplexGoToPointAiming::~CTaskComplexGoToPointAiming()
{
    if (m_pAimEntity)
        m_pAimEntity->CleanUpOldReference(&m_pAimEntity);
}

CTask *CTaskComplexGoToPointAiming::CreateNextSubTask(CPed *pPed)
{
    // both cases fold to NULL; the call places CreateSubTask right after this function, as in the original
    CTask *pNextSubTask = NULL;
    switch (m_pSubTask->GetTaskType())
    {
    case CTaskTypes::TASK_SIMPLE_GUN_CTRL:
    case CTaskTypes::TASK_COMPLEX_GO_TO_POINT_AND_STAND_STILL:
        pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED);
        break;
    }
    return pNextSubTask;
}

CTask *CTaskComplexGoToPointAiming::CreateFirstSubTask(CPed *pPed)
{
    CTask *pNewTask;
    m_bNewTarget = false;
    CWeaponInfo *pWeaponInfo = CWeaponInfo::GetWeaponInfo(pPed->GetWeapon()->GetWeaponType(), pPed->GetWeaponSkill());
    if (pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_AIMWITHARM))
    {
        if (!pPed->GetPedIntelligence()->GetTaskSecondaryAttack())
        {
            if (GetTaskType() == CTaskTypes::TASK_COMPLEX_GO_TO_POINT_SHOOTING)
                pPed->GetPedIntelligence()->AddTaskSecondaryAttack(
                    new CTaskSimpleUseGun(m_pAimEntity, m_vecAimPos, GCOMMAND_FIREBURST, 3, false));
            else
                pPed->GetPedIntelligence()->AddTaskSecondaryAttack(
                    new CTaskSimpleUseGun(m_pAimEntity, m_vecAimPos, GCOMMAND_AIM, 1, false));
        }
        else
            pPed->GetPedIntelligence()->GetTaskSecondaryAttack()->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL);
        pNewTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_GO_TO_POINT_AND_STAND_STILL);
    }
    else if (pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_CANAIM) &&
             (pWeaponInfo->GetWeaponFireType() == FIRETYPE_INSTANT_HIT ||
              pWeaponInfo->GetWeaponFireType() == FIRETYPE_AREA_EFFECT))
        pNewTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_GUN_CTRL);
    else
        pNewTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_GO_TO_POINT_AND_STAND_STILL);
    return pNewTask;
}

CTask *CTaskComplexGoToPointAiming::CreateSubTask(int iSubTaskType) const
{
    CTask *pSubTask = NULL;
    switch (iSubTaskType)
    {
    case CTaskTypes::TASK_COMPLEX_GO_TO_POINT_AND_STAND_STILL:
        pSubTask = new CTaskComplexGoToPointAndStandStill(m_iMoveState, m_vecMovePos, m_fMoveTargetRadius,
                                                          m_fSlowDownDistance, false, false);
        break;
    case CTaskTypes::TASK_SIMPLE_GUN_CTRL:
        if (GetTaskType() == CTaskTypes::TASK_COMPLEX_GO_TO_POINT_SHOOTING)
            pSubTask = new CTaskSimpleGunControl(m_pAimEntity, &m_vecAimPos, NULL, FTASK_FIRE_RANDOM_BURSTS, 1,
                                                 GOTO_SHOOTING_GUN_CONTROL_TIME_MS);
        else
            pSubTask = new CTaskSimpleGunControl(m_pAimEntity, &m_vecAimPos, NULL, FTASK_AIM, 1,
                                                 GOTO_SHOOTING_GUN_CONTROL_TIME_MS);
        break;
    }
    return pSubTask;
}

CTask *CTaskComplexGoToPointAiming::ControlSubTask(CPed *pPed)
{
    CTask *pReturnTask = m_pSubTask;
    CWeaponInfo *pWeaponInfo = CWeaponInfo::GetWeaponInfo(pPed->GetWeapon()->GetWeaponType(), pPed->GetWeaponSkill());
    if (m_bNewTarget)
        return CreateFirstSubTask(pPed);
    switch (m_pSubTask->GetTaskType())
    {
    case CTaskTypes::TASK_COMPLEX_GO_TO_POINT_AND_STAND_STILL:
        ((CTaskComplexGoToPointAndStandStill *)m_pSubTask)->SetTarget(m_vecMovePos);
        if (pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_AIMWITHARM))
        {
            if (!pPed->GetPedIntelligence()->GetTaskSecondaryAttack())
                pPed->GetPedIntelligence()->AddTaskSecondaryAttack(
                    new CTaskSimpleUseGun(m_pAimEntity, m_vecAimPos, GCOMMAND_AIM, 1, false));
            else if (pPed->GetPedIntelligence()->GetTaskUseGun())
            {
                if (GetTaskType() == CTaskTypes::TASK_COMPLEX_GO_TO_POINT_SHOOTING &&
                    (CGeneral::GetRandomNumber() & 0x3f) == 0)
                    ((CTaskSimpleUseGun *)pPed->GetPedIntelligence()->GetTaskSecondaryAttack())
                        ->ControlGun(pPed, m_pAimEntity, GCOMMAND_FIRE);
                else
                    ((CTaskSimpleUseGun *)pPed->GetPedIntelligence()->GetTaskSecondaryAttack())
                        ->ControlGun(pPed, m_pAimEntity, GCOMMAND_AIM);
            }
            else
                pPed->GetPedIntelligence()->GetTaskSecondaryAttack()->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL);
        }
        break;
    case CTaskTypes::TASK_SIMPLE_GUN_CTRL:
        if (pPed->GetPedIntelligence()->GetTaskUseGun())
        {
            CVector vecToTarget = m_vecMovePos - pPed->GetPosition();
            CVector2D vecGunStrafe;
            vecGunStrafe.x = DotProduct(vecToTarget, pPed->m_pMat->GetRight());
            vecGunStrafe.y = -DotProduct(vecToTarget, pPed->m_pMat->GetForward());
            float fStrafeRange = vecGunStrafe.MagnitudeSqr();
            if (fStrafeRange > m_fMoveTargetRadius * m_fMoveTargetRadius)
                vecGunStrafe /= CMaths::Sqrt(fStrafeRange);
            else
                vecGunStrafe = CVector2D(0.0f, 0.0f);
            ((CTaskSimpleUseGun *)pPed->GetPedIntelligence()->GetTaskSecondaryAttack())->ControlGunMove(&vecGunStrafe);
        }
        break;
    }
    return pReturnTask;
}

CTaskComplexGoToPointShooting::CTaskComplexGoToPointShooting(const int iMoveState, const CVector &vecMovePos,
                                                             CEntity *pAimEntity, CVector vecAimPos,
                                                             const float fTargetRadius, const float fSlowDownDistance)
    : CTaskComplexGoToPointAiming(iMoveState, vecMovePos, pAimEntity, vecAimPos, fTargetRadius, fSlowDownDistance)
{
}

CTaskComplexGoToPointAndStandStillAndAchieveHeading::CTaskComplexGoToPointAndStandStillAndAchieveHeading(
    const int iMoveState, const CVector &vTarget, const float fDesiredHeading, const float fTargetRadius,
    const float fHeadingChangeRateFrac, const float fHeadingTolerance)
    : CTaskComplex(),
      m_iMoveState(iMoveState)
{
    SetTargetAndHeading(vTarget, fTargetRadius, fDesiredHeading, fHeadingChangeRateFrac, fHeadingTolerance, true);
}

CTaskComplexGoToPointAndStandStillAndAchieveHeading::~CTaskComplexGoToPointAndStandStillAndAchieveHeading()
{
}

CTask *CTaskComplexGoToPointAndStandStillAndAchieveHeading::CreateNextSubTask(CPed *pPed)
{
    CTask *p = NULL;
    switch (m_pSubTask->GetTaskType())
    {
    case CTaskTypes::TASK_SIMPLE_GO_TO_POINT:
        p = CreateSubTask(CTaskTypes::TASK_SIMPLE_STAND_STILL);
        break;
    case CTaskTypes::TASK_SIMPLE_STAND_STILL:
        p = CreateSubTask(CTaskTypes::TASK_SIMPLE_ACHIEVE_HEADING);
        break;
    case CTaskTypes::TASK_SIMPLE_ACHIEVE_HEADING:
        p = CreateSubTask(CTaskTypes::TASK_FINISHED);
        break;
    }
    return p;
}

CTask *CTaskComplexGoToPointAndStandStillAndAchieveHeading::CreateFirstSubTask(CPed *pPed)
{
    m_bNewTarget = false;
    return CreateSubTask(CTaskTypes::TASK_SIMPLE_GO_TO_POINT);
}

CTask *CTaskComplexGoToPointAndStandStillAndAchieveHeading::CreateSubTask(int iSubTaskType)
{
    CTask *pSubTask = NULL;
    switch (iSubTaskType)
    {
    case CTaskTypes::TASK_SIMPLE_GO_TO_POINT:
        pSubTask = new CTaskSimpleGoToPoint(m_iMoveState, m_vTarget, m_fTargetRadius, false, false);
        break;
    case CTaskTypes::TASK_SIMPLE_STAND_STILL:
        pSubTask = new CTaskSimpleStandStill(0, false, false, 8.0f);
        break;
    case CTaskTypes::TASK_SIMPLE_ACHIEVE_HEADING:
        pSubTask = new CTaskSimpleAchieveHeading(m_fDesiredHeading, m_fHeadingChangeRateFrac, m_fHeadingTolerance);
        break;
    }
    return pSubTask;
}

CTask *CTaskComplexGoToPointAndStandStillAndAchieveHeading::ControlSubTask(CPed *pPed)
{
    if (m_bNewTarget)
        return CreateFirstSubTask(pPed);
    if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_GO_TO_POINT)
    {
        CTaskSimpleGoToPoint *p = (CTaskSimpleGoToPoint *)m_pSubTask;
        p->SetMoveState(m_iMoveState);
    }
    return m_pSubTask;
}

const float CTaskComplexFollowPointRoute::ms_fTargetRadius = 0.5f;
const float CTaskComplexFollowPointRoute::ms_fSlowDownDistance = 5.0f;
CPointRoute CTaskComplexFollowPointRoute::ms_pointRoute;

CTaskComplexFollowPointRoute::CTaskComplexFollowPointRoute(const int iMoveState, const CPointRoute &route,
                                                           const int iMode, const float fTargetRadius,
                                                           const float fSlowDownDistance,
                                                           const bool bMustOvershootTarget, const bool bUseBlending,
                                                           const bool bStandStillAfterMove)
    : m_iMode(iMode),
      m_iMoveState(iMoveState)
{
    m_bMustOvershootTarget = bMustOvershootTarget;
    m_bStandStillAfterMove = bStandStillAfterMove;
    m_bUseBlending = bUseBlending;
    if (m_bUseBlending)
    {
        m_bSlowingDown = false;
        m_bSpeedingUp = false;
        m_SpeedDecreaseDistance = 0.0f;
        m_SpeedIncreaseDistance = 0.0f;
        m_SpeedDecreaseAmt = 0.0f;
        m_SpeedIncreaseAmt = 0.0f;
    }
    m_pRoute = new CPointRoute;
    SetRoute(route, fTargetRadius, fSlowDownDistance, true);
}

CTaskComplexFollowPointRoute::~CTaskComplexFollowPointRoute()
{
    if (m_pRoute)
        delete m_pRoute;
}

bool CTaskComplexFollowPointRoute::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    if (pEvent && m_iProgress + 1 < m_pRoute->GetSize())
    {
        const CVehicle *pVehicle = NULL;
        CTaskSimpleGoTo *gotoTask = NULL;
        switch (pEvent->GetEventType())
        {
        case CEventTypes::EVENT_POTENTIAL_WALK_INTO_VEHICLE:
            pVehicle = ((const CEventPotentialWalkIntoVehicle *)pEvent)->GetThreatVehicle();
            break;
        case CEventTypes::EVENT_VEHICLE_COLLISION:
            pVehicle = ((const CEventVehicleCollision *)pEvent)->GetVehicle();
            break;
        }
        switch (m_pSubTask->GetTaskType())
        {
        case CTaskTypes::TASK_SIMPLE_GO_TO_POINT_FINE:
        case CTaskTypes::TASK_SIMPLE_GO_TO_POINT:
            gotoTask = (CTaskSimpleGoTo *)m_pSubTask;
            break;
        }
        // a stopped vehicle in the way of the point being walked to: widen the point's radius to the ped's distance
        // from the vehicle, so the point counts as reached and the route goes on to the next
        if (pVehicle && gotoTask && pVehicle->m_vecMoveSpeed.MagnitudeSqr() < g_VehicleAtRestSqr &&
            CPedGeometryAnalyser::IsEntityBlockingTarget((CEntity *)pVehicle, gotoTask->GetTarget(),
                                                         gotoTask->GetTargetRadius()))
            gotoTask->SetTargetRadius((pPed->GetPosition() - pVehicle->GetPosition()).Magnitude2D());
    }
    if (iPriority == ABORT_PRIORITY_LEISURE)
        m_pRoute->Clear();
    return m_pSubTask->MakeAbortable(pPed, iPriority, pEvent);
}

void CTaskComplexFollowPointRoute::SetRoute(const CPointRoute &route, const float fTargetRadius,
                                            const float fSlowDownDistance, const bool bForce)
{
    if (bForce || *m_pRoute != route || m_fTargetRadius != fTargetRadius || m_fSlowDownDistance != fSlowDownDistance)
    {
        *m_pRoute = route;
        m_fTargetRadius = fTargetRadius;
        m_fSlowDownDistance = fSlowDownDistance;
        m_iProgress = 0;
        m_iRouteTraversals = 0;
        m_bNewRoute = true;
        if (m_bUseBlending)
        {
            m_SpeedDecreaseDistance = 0.0f;
            m_SpeedIncreaseDistance = 0.0f;
            m_SpeedDecreaseAmt = 0.0f;
            m_SpeedIncreaseAmt = 0.0f;
            m_bSlowingDown = false;
            m_bSpeedingUp = true;
        }
    }
}

int CTaskComplexFollowPointRoute::GetSubTaskType()
{
    int iSubTaskType = CTaskTypes::TASK_NONE;
    if (m_pRoute->GetSize() == 0)
        iSubTaskType = CTaskTypes::TASK_FINISHED;
    else if (m_iProgress + 1 < m_pRoute->GetSize())
        iSubTaskType = CTaskTypes::TASK_SIMPLE_GO_TO_POINT;
    else if (m_iProgress + 1 == m_pRoute->GetSize())
    {
        if (m_bStandStillAfterMove)
            iSubTaskType = CTaskTypes::TASK_COMPLEX_GO_TO_POINT_AND_STAND_STILL;
        else
            iSubTaskType = CTaskTypes::TASK_SIMPLE_GO_TO_POINT;
    }
    else if (m_iProgress == m_pRoute->GetSize())
    {
        m_iRouteTraversals++;
        switch (m_iMode)
        {
        case TICKET_SINGLE:
            if (m_bUseBlending)
            {
                m_bWillSlowDown = false;
                m_bSlowingDown = false;
                m_bSpeedingUp = false;
            }
            iSubTaskType = CTaskTypes::TASK_FINISHED;
            break;
        case TICKET_RETURN:
            if (m_iRouteTraversals == 1)
            {
                m_pRoute->Reverse();
                m_iProgress = 0;
                iSubTaskType = GetSubTaskType();
            }
            else
                iSubTaskType = CTaskTypes::TASK_FINISHED;
            break;
        case TICKET_SEASON:
            m_pRoute->Reverse();
            m_iProgress = 0;
            iSubTaskType = GetSubTaskType();
            break;
        case TICKET_LOOP:
            m_iProgress = 0;
            iSubTaskType = GetSubTaskType();
            break;
        }
    }
    return iSubTaskType;
}

CTask *CTaskComplexFollowPointRoute::CreateSubTask(const int iTaskType, CPed *pPed)
{
    CTask *p = NULL;
    switch (iTaskType)
    {
    case CTaskTypes::TASK_COMPLEX_LEAVE_CAR:
        p = new CTaskComplexLeaveCar(pPed->m_pMyVehicle, 0, 0, true, false);
        break;
    case CTaskTypes::TASK_SIMPLE_GO_TO_POINT:
        p = new CTaskSimpleGoToPoint(m_iMoveState, m_pRoute->Get(m_iProgress), CTaskSimpleGoTo::ms_fTargetRadius, false,
                                     m_bMustOvershootTarget);
        break;
    case CTaskTypes::TASK_SIMPLE_GO_TO_POINT_FINE:
        p = new CTaskSimpleGoToPointFine(CTaskSimpleGoToPointFine::BaseRatio((eMoveState)m_iMoveState),
                                         m_pRoute->Get(m_iProgress), 0.5f, NULL);
        if (m_bSlowingDown && m_pSubTask && m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_GO_TO_POINT)
            ((CTaskSimpleGoTo *)p)->SetTargetSideFlags(((CTaskSimpleGoTo *)m_pSubTask)->GetTargetSideFlags());
        break;
    case CTaskTypes::TASK_COMPLEX_GO_TO_POINT_AND_STAND_STILL:
    {
        float fSlowDownDistance = m_fSlowDownDistance;
        switch (m_iMode)
        {
        case TICKET_RETURN:
            if (m_iRouteTraversals == 0)
                fSlowDownDistance = 0.0f;
            break;
        case TICKET_SEASON:
            fSlowDownDistance = 0.0f;
            break;
        case TICKET_LOOP:
            fSlowDownDistance = 0.0f;
            break;
        }
        bool bStopExactly = false;
        if (GetParent() && GetParent()->GetTaskType() == CTaskTypes::TASK_COMPLEX_WALK_ROUND_CAR)
        {
            if (((CTaskComplexWalkRoundCar *)GetParent())->GoingForDoor())
                bStopExactly = true;
        }
        p = new CTaskComplexGoToPointAndStandStill(m_iMoveState, m_pRoute->Get(m_iProgress), m_fTargetRadius,
                                                   fSlowDownDistance, false, bStopExactly);
        break;
    }
    case CTaskTypes::TASK_NONE:
        p = new CTaskSimpleNone();
        break;
    case CTaskTypes::TASK_SIMPLE_STAND_STILL:
        p = new CTaskSimpleStandStill(CTaskSimpleStandStill::ms_iStandStillTime, false, false, 8.0f);
        break;
    }
    return p;
}

CTask *CTaskComplexFollowPointRoute::CreateNextSubTask(CPed *pPed)
{
    if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_FINISHED)
        return NULL;
    if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_LEAVE_CAR)
    {
        if (pPed->m_nPedFlags.bInVehicle)
            return NULL;
        return CreateFirstSubTask(pPed);
    }
    if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_NONE ||
        m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_STAND_STILL)
        return NULL;
    if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_GO_TO_POINT && m_iProgress + 1 == m_pRoute->GetSize() &&
        !m_bStandStillAfterMove)
        return NULL;
    else
    {
        m_iProgress++;
        int iSubTaskType = GetSubTaskType();
        if (m_bUseBlending)
            iSubTaskType = CalcGoToTaskType(pPed, iSubTaskType);
        return CreateSubTask(iSubTaskType, pPed);
    }
}

int CTaskComplexFollowPointRoute::CalcGoToTaskType(CPed *pPed, int iSubTaskType)
{
    m_bWillSlowDown = false;
    m_SpeedIncreaseAmt = m_SpeedDecreaseAmt;
    if (m_iMoveState >= PEDMOVE_JOG)
    {
        int index = m_iProgress;
        if (index >= m_pRoute->GetSize())
            index = m_pRoute->GetSize() - 1;
        if (index < 0)
            return iSubTaskType;
        CVector vec_to_current;
        vec_to_current = m_pRoute->Get(index) - GetLastWaypoint(pPed);
        vec_to_current.z = 0.0f;
        vec_to_current.Normalise();
        CVector vec_to_next = GetNextWaypoint(pPed) - m_pRoute->Get(index);
        vec_to_next.z = 0.0f;
        vec_to_next.Normalise();
        float dot = DotProduct(vec_to_current, vec_to_next);
        if (dot < 0.707f)
        {
            float amt = (dot + 1.0f) / -1.707f + 1.0f;
            if (amt < 0.0f)
                amt = 0.0f;
            else if (amt > 1.0f)
                amt = 1.0f;
            if (m_iMoveState == PEDMOVE_SPRINT)
            {
                amt *= 3.0f;
                m_SpeedDecreaseDistance = 5.0f;
                m_SpeedIncreaseDistance = 5.0f;
            }
            else
            {
                amt *= 1.5f;
                m_SpeedDecreaseDistance = 4.0f;
                m_SpeedIncreaseDistance = 4.0f;
            }
            m_SpeedDecreaseAmt = amt;
            m_bWillSlowDown = true;
        }
        else
            m_bWillSlowDown = false;
    }
    if (m_bSlowingDown && (iSubTaskType == CTaskTypes::TASK_COMPLEX_GO_TO_POINT_AND_STAND_STILL ||
                           iSubTaskType == CTaskTypes::TASK_SIMPLE_GO_TO_POINT))
    {
        m_bSlowingDown = false;
        m_bSpeedingUp = true;
        iSubTaskType = CTaskTypes::TASK_SIMPLE_GO_TO_POINT_FINE;
    }
    else
    {
        m_bSlowingDown = false;
        m_bSpeedingUp = false;
    }
    return iSubTaskType;
}

// i0 is i % N as i1 is (i + 1) % N: indvars' remainder elimination replaces i % N by i after the loop's rotation, which
// reattaches the Get(i0) GEPs to the counter as its newest uses (LSR then picks the original's base and registers);
// i1's compare and select have no line in the original, as remainder elimination leaves them. The second loop's
// FLT_MAX is reloaded: the reset sits before the `if`, which is the line after the first loop in the original.
CTask *CTaskComplexFollowPointRoute::CreateFirstSubTask(CPed *pPed)
{
    m_bNewRoute = false;
    if (m_bUseBlending)
    {
        m_SpeedDecreaseDistance = 0.0f;
        m_SpeedIncreaseDistance = 0.0f;
        m_SpeedDecreaseAmt = 0.0f;
        m_SpeedIncreaseAmt = 0.0f;
    }
    if (m_pRoute->GetSize() == 0)
        return CreateSubTask(CTaskTypes::TASK_NONE, pPed);
    else if (pPed->m_nPedFlags.bInVehicle)
        return CreateSubTask(CTaskTypes::TASK_COMPLEX_LEAVE_CAR, pPed);
    else
    {
        // a route walked more than once: join it at the nearest segment (or else the nearest point) rather than at
        // its start
        if (m_iMode != TICKET_SINGLE)
        {
            int iBestProgress = -1;
            float fMinDist = FLT_MAX;
            int i;
            const CVector &vPos = pPed->GetPosition();
            const int N = m_pRoute->GetSize();
            for (i = 0; i < N; i++)
            {
                const int i0 = i % N;
                const int i1 = (i + 1) % N;
                const CVector &v0 = m_pRoute->Get(i0);
                const CVector &v1 = m_pRoute->Get(i1);
                CVector w;
                w.FromSubtract(v1, v0);
                const float l = w.Magnitude();
                w.Normalise();
                CVector vDiff;
                vDiff.FromSubtract(vPos, v0);
                const float t = DotProduct(vDiff, w);
                if (t > 0.0f && t < l)
                {
                    CVector p = w;
                    p *= t;
                    p += v0;
                    vDiff.FromSubtract(vPos, p);
                    const float f2 = vDiff.MagnitudeSqr();
                    if (f2 < fMinDist * fMinDist)
                    {
                        fMinDist = f2;
                        iBestProgress = i1;
                    }
                }
            }
            fMinDist = FLT_MAX;
            if (iBestProgress == -1)
            {
                for (i = 0; i < N; i++)
                {
                    CVector vDiff;
                    vDiff.FromSubtract(vPos, m_pRoute->Get(i));
                    const float f2 = vDiff.MagnitudeSqr();
                    if (f2 < fMinDist * fMinDist)
                    {
                        fMinDist = f2;
                        iBestProgress = i;
                    }
                }
            }
            m_iProgress = iBestProgress;
        }
        int iSubTaskType = GetSubTaskType();
        if (m_bUseBlending)
            iSubTaskType = CalcGoToTaskType(pPed, iSubTaskType);
        return CreateSubTask(iSubTaskType, pPed);
    }
}

float CTaskComplexFollowPointRoute::CalcBlendRatio(CPed *ped, bool slowing)
{
    float sd2, d2, s, m, a;
    if (slowing)
    {
        d2 = (m_pRoute->Get(m_iProgress) - ped->GetPosition()).MagnitudeSqr();
        sd2 = m_SpeedDecreaseDistance * m_SpeedDecreaseDistance;
    }
    else
    {
        d2 = (ped->GetPosition() - GetLastWaypoint(ped)).MagnitudeSqr();
        sd2 = m_SpeedIncreaseDistance * m_SpeedIncreaseDistance;
    }
    if (d2 >= sd2)
        return -1.0f;
    s = d2 / sd2;
    if (s < 0.0f)
        s = 0.0f;
    else if (s > 1.0f)
        s = 1.0f;
    m = (CMaths::Cos(s * PI) * 0.5f + 0.5f) * (slowing ? m_SpeedDecreaseAmt : m_SpeedIncreaseAmt);
    a = CTaskSimpleGoToPointFine::BaseRatio((eMoveState)m_iMoveState);
    return CMaths::Max(CTaskSimpleGoToPointFine::BaseRatio(PEDMOVE_WALK), a - m);
}

CVector CTaskComplexFollowPointRoute::GetLastWaypoint(CPed *ped)
{
    if (m_pRoute->GetSize() == 1)
        return m_pRoute->Get(0);
    switch (m_iMode)
    {
    case TICKET_SINGLE:
    case TICKET_RETURN:
    case TICKET_SEASON:
    case TICKET_LOOP:
        if (m_iProgress != 0)
            return m_pRoute->Get(m_iProgress - 1);
        if (m_iRouteTraversals > 0)
            return m_pRoute->Get(m_pRoute->GetSize() - 1);
        return ped->GetPosition();
    }
    return CVector(0.0f, 0.0f, 0.0f);
}

CVector CTaskComplexFollowPointRoute::GetNextWaypoint(CPed *ped)
{
    if (m_pRoute->GetSize() == 1)
        return m_pRoute->Get(0);
    switch (m_iMode)
    {
    case TICKET_SINGLE:
    case TICKET_RETURN:
    case TICKET_SEASON:
        if (m_iProgress + 1 < m_pRoute->GetSize())
            return m_pRoute->Get(m_iProgress + 1);
        return m_pRoute->Get(m_iProgress - 1);
    case TICKET_LOOP:
        if (m_iProgress + 1 == m_pRoute->GetSize())
            return m_pRoute->Get(0);
        return m_pRoute->Get(m_iProgress + 1);
    }
    return CVector(0.0f, 0.0f, 0.0f);
}

CTask *CTaskComplexFollowPointRoute::ControlSubTask(CPed *pPed)
{
    if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_LEAVE_CAR)
        return m_pSubTask;
    if (pPed->GetPedIntelligence()->GetStaticCounter() > CPedIntelligence::ms_iStaticCounterStuckCount ||
        m_pRoute->GetSize() < 1)
        return NULL;
    if (m_bNewRoute)
        return CreateFirstSubTask(pPed);
    if (m_bUseBlending && m_pSubTask->GetTaskType() == CTaskTypes::TASK_NONE)
    {
        m_bWillSlowDown = false;
        m_bSlowingDown = false;
        m_bSpeedingUp = false;
        return m_pSubTask;
    }
    if (m_bUseBlending)
    {
        // the blend ratio: one local for the three cases (the DWARF's r)
        float r;
        if (m_bSlowingDown && m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_GO_TO_POINT_FINE)
        {
            r = CalcBlendRatio(pPed, true);
            if (r < 0.0f)
                r = CTaskSimpleGoToPointFine::BaseRatio((eMoveState)m_iMoveState);
            ((CTaskSimpleGoToPointFine *)m_pSubTask)->SetMoveRatio(r);
        }
        else if (m_bSpeedingUp && m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_GO_TO_POINT_FINE)
        {
            r = CalcBlendRatio(pPed, false);
            if (r < 0.0f)
            {
                m_bSpeedingUp = false;
                ((CTaskSimpleGoToPointFine *)m_pSubTask)
                    ->SetMoveRatio(CTaskSimpleGoToPointFine::BaseRatio((eMoveState)m_iMoveState));
                CTask *gtp = CreateSubTask(CTaskTypes::TASK_SIMPLE_GO_TO_POINT, pPed);
                return gtp;
            }
            ((CTaskSimpleGoToPointFine *)m_pSubTask)->SetMoveRatio(r);
        }
        if (m_bWillSlowDown && !m_bSlowingDown)
        {
            r = CalcBlendRatio(pPed, true);
            if (r >= 0.0f)
            {
                m_bWillSlowDown = false;
                m_bSlowingDown = true;
                m_bSpeedingUp = false;
                if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_GO_TO_POINT_FINE)
                    ((CTaskSimpleGoToPointFine *)m_pSubTask)->SetMoveRatio(r);
                else
                {
                    CTaskSimpleGoToPoint *gtp = (CTaskSimpleGoToPoint *)m_pSubTask;
                    CTask *gtpf = CreateSubTask(CTaskTypes::TASK_SIMPLE_GO_TO_POINT_FINE, pPed);
                    ((CTaskSimpleGoToPointFine *)gtpf)->SetMoveRatio(r);
                    return gtpf;
                }
            }
        }
    }
    return m_pSubTask;
}

const float CTaskComplexFollowNodeRoute::ms_fTargetRadius = 0.5f;
const float CTaskComplexFollowNodeRoute::ms_fSlowDownDistance = 3.0f;
const float CTaskComplexFollowNodeRoute::ms_fFollowNodeThresholdHeightChange = 2.0f;
const int CTaskComplexFollowNodeRoute::ms_iDefaultTime = 50000;

CTaskComplexFollowNodeRoute::CTaskComplexFollowNodeRoute(const int iMoveState, const CVector &vTarget,
                                                         const float fTargetRadius, const float fSlowDownDistance,
                                                         const float fFollowNodeThresholdHeightChange,
                                                         const bool bKeepNodesHeadingAwayFromTarget, const int iTime,
                                                         const bool bUseBlending)
    : m_vTarget(vTarget),
      m_iMoveState(iMoveState),
      m_fTargetRadius(fTargetRadius),
      m_fSlowDownDistance(fSlowDownDistance),
      m_fFollowNodeThresholdHeightChange(fFollowNodeThresholdHeightChange),
      m_iProgress(0),
      m_iTime(iTime)
{
    m_bKeepNodesHeadingAwayFromTarget = bKeepNodesHeadingAwayFromTarget;
    m_bUseBlending = bUseBlending;
    if (m_bUseBlending)
    {
        m_bSlowingDown = false;
        m_bSpeedingUp = false;
        m_SpeedDecreaseDistance = 0.0f;
        m_SpeedIncreaseDistance = 0.0f;
        m_SpeedDecreaseAmt = 0.0f;
        m_SpeedIncreaseAmt = 0.0f;
    }
    m_pPointRoute = new CPointRoute;
    m_pNodeRoute = new CNodeRoute;
    m_CurrentNode.SetEmpty();
    m_startNode = EmptyNodeAddress;
}

CTaskComplexFollowNodeRoute::~CTaskComplexFollowNodeRoute()
{
    if (m_pPointRoute)
        delete m_pPointRoute;
    if (m_pNodeRoute)
        delete m_pNodeRoute;
}

void CTaskComplexFollowNodeRoute::StopTimer(const CEvent *pEvent)
{
    if (!CEventHandler::IsTemporaryEvent(*pEvent))
        m_timer.Stop();
}

bool CTaskComplexFollowNodeRoute::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    if (pEvent && m_iProgress + 1 != m_pPointRoute->GetSize())
    {
        const CVehicle *pVehicle = NULL;
        CTaskSimpleGoTo *gotoTask = NULL;
        switch (pEvent->GetEventType())
        {
        case CEventTypes::EVENT_POTENTIAL_WALK_INTO_VEHICLE:
            pVehicle = ((const CEventPotentialWalkIntoVehicle *)pEvent)->GetThreatVehicle();
            break;
        case CEventTypes::EVENT_VEHICLE_COLLISION:
            pVehicle = ((const CEventVehicleCollision *)pEvent)->GetVehicle();
            break;
        }
        switch (m_pSubTask->GetTaskType())
        {
        case CTaskTypes::TASK_SIMPLE_GO_TO_POINT_FINE:
        case CTaskTypes::TASK_SIMPLE_GO_TO_POINT:
            gotoTask = (CTaskSimpleGoTo *)m_pSubTask;
            break;
        }
        // a stopped vehicle in the way of the point being walked to: widen the point's radius to the ped's distance
        // from the vehicle, so the point counts as reached and the route goes on to the next
        if (pVehicle && gotoTask && pVehicle->m_vecMoveSpeed.MagnitudeSqr() < g_VehicleAtRestSqr &&
            CPedGeometryAnalyser::IsEntityBlockingTarget((CEntity *)pVehicle, gotoTask->GetTarget(),
                                                         gotoTask->GetTargetRadius()))
            gotoTask->SetTargetRadius((pPed->GetPosition() - pVehicle->GetPosition()).Magnitude2D());
    }
    return m_pSubTask->MakeAbortable(pPed, iPriority, pEvent);
}

void CTaskComplexFollowNodeRoute::SetTarget(const CPed *pPed, const CVector &vTarget, const float fTargetRadius,
                                            const float fSlowDownDistance, const float fFollowNodeThresholdHeightChange,
                                            const bool bForce)
{
    if (bForce || m_vTarget != vTarget || m_fTargetRadius != fTargetRadius ||
        m_fSlowDownDistance != fSlowDownDistance ||
        m_fFollowNodeThresholdHeightChange != fFollowNodeThresholdHeightChange)
    {
        m_vTarget = vTarget;
        m_fTargetRadius = fTargetRadius;
        m_fSlowDownDistance = fSlowDownDistance;
        m_fFollowNodeThresholdHeightChange = fFollowNodeThresholdHeightChange;
        if (m_bUseBlending)
        {
            m_SpeedDecreaseDistance = 0.0f;
            m_SpeedIncreaseDistance = 0.0f;
            m_SpeedDecreaseAmt = 0.0f;
            m_SpeedIncreaseAmt = 0.0f;
            m_bSlowingDown = false;
            m_bSpeedingUp = true;
        }
        ComputePathNodes(pPed);
        ComputeRoute();
        m_bNewTarget = true;
    }
}

int CTaskComplexFollowNodeRoute::GetRouteSize()
{
    return m_pPointRoute ? m_pPointRoute->GetSize() : 0;
}

int CTaskComplexFollowNodeRoute::CalcGoToTaskType(CPed *pPed, int iSubTaskType)
{
    if (iSubTaskType != CTaskTypes::TASK_SIMPLE_GO_TO_POINT)
        return iSubTaskType;
    m_bWillSlowDown = false;
    m_SpeedIncreaseAmt = m_SpeedDecreaseAmt;
    if (m_iMoveState >= PEDMOVE_JOG)
    {
        int index = m_iProgress;
        if (index >= m_pPointRoute->GetSize())
            index = m_pPointRoute->GetSize() - 1;
        if (index < 0)
            return iSubTaskType;
        CVector vec_to_current;
        vec_to_current = m_pPointRoute->Get(index) - GetLastWaypoint(pPed);
        vec_to_current.z = 0.0f;
        vec_to_current.Normalise();
        CVector vec_to_next = GetNextWaypoint(pPed) - m_pPointRoute->Get(index);
        vec_to_next.z = 0.0f;
        vec_to_next.Normalise();
        float dot = DotProduct(vec_to_current, vec_to_next);
        if (dot < 0.707f)
        {
            float amt = (dot + 1.0f) / -1.707f + 1.0f;
            if (amt < 0.0f)
                amt = 0.0f;
            else if (amt > 1.0f)
                amt = 1.0f;
            if (m_iMoveState == PEDMOVE_SPRINT)
            {
                amt *= 3.0f;
                m_SpeedDecreaseDistance = 5.0f;
                m_SpeedIncreaseDistance = 5.0f;
            }
            else
            {
                amt *= 1.5f;
                m_SpeedDecreaseDistance = 4.0f;
                m_SpeedIncreaseDistance = 4.0f;
            }
            m_SpeedDecreaseAmt = amt;
            m_bWillSlowDown = true;
        }
        else
            m_bWillSlowDown = false;
    }
    if (m_bSlowingDown)
    {
        m_bSlowingDown = false;
        m_bSpeedingUp = true;
        iSubTaskType = CTaskTypes::TASK_SIMPLE_GO_TO_POINT_FINE;
    }
    else
    {
        m_bSlowingDown = false;
        m_bSpeedingUp = false;
    }
    return iSubTaskType;
}

int CTaskComplexFollowNodeRoute::GetSubTaskType(const int iProgress, const bool bLastRoutePointIsTarget,
                                                const CPointRoute &route)
{
    int iSubTaskType = CTaskTypes::TASK_NONE;
    if (bLastRoutePointIsTarget)
    {
        if (iProgress == route.GetSize())
            iSubTaskType = CTaskTypes::TASK_FINISHED;
        else if (iProgress + 1 == route.GetSize())
            iSubTaskType = CTaskTypes::TASK_COMPLEX_GO_TO_POINT_AND_STAND_STILL;
        else
            iSubTaskType = CTaskTypes::TASK_SIMPLE_GO_TO_POINT;
    }
    else
        iSubTaskType = CTaskTypes::TASK_SIMPLE_GO_TO_POINT;
    return iSubTaskType;
}

CTask *CTaskComplexFollowNodeRoute::CreateSubTask(const int iSubTaskType, CPed *pPed) const
{
    CTask *pSubTask = NULL;
    switch (iSubTaskType)
    {
    case CTaskTypes::TASK_SIMPLE_GO_TO_POINT:
        pSubTask = new CTaskSimpleGoToPoint(m_iMoveState, m_pPointRoute->Get(m_iProgress),
                                            CTaskSimpleGoTo::ms_fTargetRadius, false, false);
        break;
    case CTaskTypes::TASK_COMPLEX_LEAVE_CAR:
        pSubTask = new CTaskComplexLeaveCar(pPed->m_pMyVehicle, 0, 0, true, false);
        break;
    case CTaskTypes::TASK_SIMPLE_GO_TO_POINT_FINE:
        pSubTask = new CTaskSimpleGoToPointFine(CTaskSimpleGoToPointFine::BaseRatio((eMoveState)m_iMoveState),
                                                m_pPointRoute->Get(m_iProgress), 0.5f, NULL);
        break;
    case CTaskTypes::TASK_COMPLEX_GO_TO_POINT_AND_STAND_STILL:
        pSubTask = new CTaskComplexGoToPointAndStandStill(m_iMoveState, m_pPointRoute->Get(m_iProgress),
                                                          m_fTargetRadius, m_fSlowDownDistance, false, false);
        break;
    case CTaskTypes::TASK_SIMPLE_STAND_STILL:
        pSubTask = new CTaskSimpleStandStill(0, false, false, 8.0f);
        pPed->Teleport(m_vTarget, false);
        break;
    }
    return pSubTask;
}

CTask *CTaskComplexFollowNodeRoute::CreateFirstSubTask(CPed *pPed)
{
    if (m_iTime >= 0)
        m_timer.Set(CTimer::GetTimeInMilliseconds(), m_iTime);
    if (m_bUseBlending)
    {
        m_SpeedDecreaseDistance = 0.0f;
        m_SpeedIncreaseDistance = 0.0f;
        m_SpeedDecreaseAmt = 0.0f;
        m_SpeedIncreaseAmt = 0.0f;
    }
    if (pPed->m_nPedFlags.bInVehicle)
        return CreateSubTask(CTaskTypes::TASK_COMPLEX_LEAVE_CAR, pPed);
    else
    {
        SetTarget(pPed, m_vTarget, m_fTargetRadius, m_fSlowDownDistance, m_fFollowNodeThresholdHeightChange, true);
        m_bNewTarget = false;
        int iSubTask = GetSubTaskType(m_iProgress, m_bLastRoutePointIsTarget, *m_pPointRoute);
        if (m_bUseBlending)
            iSubTask = CalcGoToTaskType(pPed, iSubTask);
        return CreateSubTask(iSubTask, pPed);
    }
}

CTask *CTaskComplexFollowNodeRoute::CreateNextSubTask(CPed *pPed)
{
    CTask *pSubTask = NULL;
    if (m_timer.IsSet() && m_timer.IsOutOfTime() && m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_STAND_STILL)
        pPed->Teleport(m_vTarget, false);
    else if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_LEAVE_CAR)
    {
        if (!pPed->m_nPedFlags.bInVehicle)
            pSubTask = CreateFirstSubTask(pPed);
    }
    else if (m_bLastRoutePointIsTarget)
    {
        switch (m_pSubTask->GetTaskType())
        {
        case CTaskTypes::TASK_SIMPLE_GO_TO_POINT_FINE:
        case CTaskTypes::TASK_SIMPLE_GO_TO_POINT:
        {
            m_iProgress++;
            if (m_iProgress < m_pNodeRoute->GetSize())
                m_CurrentNode = m_pNodeRoute->Get(m_iProgress);
            int iSubTaskType = GetSubTaskType(m_iProgress, m_bLastRoutePointIsTarget, *m_pPointRoute);
            if (m_bUseBlending)
                iSubTaskType = CalcGoToTaskType(pPed, iSubTaskType);
            pSubTask = CreateSubTask(iSubTaskType, pPed);
            break;
        }
        case CTaskTypes::TASK_COMPLEX_GO_TO_POINT_AND_STAND_STILL:
        {
            m_iProgress++;
            int iSubTaskType = GetSubTaskType(m_iProgress, m_bLastRoutePointIsTarget, *m_pPointRoute);
            if (m_bUseBlending)
                iSubTaskType = CalcGoToTaskType(pPed, iSubTaskType);
            pSubTask = CreateSubTask(iSubTaskType, pPed);
            break;
        }
        }
    }
    else if (m_iProgress + 1 == m_pPointRoute->GetSize())
    {
        SetTarget(pPed, m_vTarget, m_fTargetRadius, m_fSlowDownDistance, m_fFollowNodeThresholdHeightChange, true);
        pSubTask = CreateFirstSubTask(pPed);
    }
    else
    {
        m_iProgress++;
        m_CurrentNode = m_pNodeRoute->Get(m_iProgress);
        int iSubTaskType = CTaskTypes::TASK_SIMPLE_GO_TO_POINT;
        if (m_bUseBlending)
            iSubTaskType = CalcGoToTaskType(pPed, iSubTaskType);
        pSubTask = CreateSubTask(iSubTaskType, pPed);
    }
    return pSubTask;
}

CTask *CTaskComplexFollowNodeRoute::ControlSubTask(CPed *pPed)
{
    if (m_bNewTarget && m_pSubTask->GetTaskType() != CTaskTypes::TASK_COMPLEX_LEAVE_CAR)
        return CreateFirstSubTask(pPed);
    if (m_timer.IsOutOfTime() && m_pSubTask->GetTaskType() != CTaskTypes::TASK_SIMPLE_STAND_STILL)
    {
        // out of time: stop and put the ped at the target
        if (m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL))
            return CreateSubTask(CTaskTypes::TASK_SIMPLE_STAND_STILL, pPed);
        return m_pSubTask;
    }
    if (m_bUseBlending)
    {
        // the blend ratio: one local for the three cases (the DWARF's r)
        float r;
        if (m_bSlowingDown && m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_GO_TO_POINT_FINE)
        {
            r = CalcBlendRatio(pPed, true);
            if (r < 0.0f)
                r = CTaskSimpleGoToPointFine::BaseRatio((eMoveState)m_iMoveState);
            ((CTaskSimpleGoToPointFine *)m_pSubTask)->SetMoveRatio(r);
        }
        else if (m_bSpeedingUp && m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_GO_TO_POINT_FINE)
        {
            r = CalcBlendRatio(pPed, false);
            if (r < 0.0f)
            {
                m_bSpeedingUp = false;
                ((CTaskSimpleGoToPointFine *)m_pSubTask)
                    ->SetMoveRatio(CTaskSimpleGoToPointFine::BaseRatio((eMoveState)m_iMoveState));
                CTask *gtp = CreateSubTask(CTaskTypes::TASK_SIMPLE_GO_TO_POINT, pPed);
                return gtp;
            }
            ((CTaskSimpleGoToPointFine *)m_pSubTask)->SetMoveRatio(r);
        }
        if (m_bWillSlowDown && !m_bSlowingDown &&
            m_pSubTask->GetTaskType() != CTaskTypes::TASK_COMPLEX_GO_TO_POINT_AND_STAND_STILL)
        {
            r = CalcBlendRatio(pPed, true);
            if (r >= 0.0f)
            {
                m_bWillSlowDown = false;
                m_bSlowingDown = true;
                m_bSpeedingUp = false;
                if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_GO_TO_POINT_FINE)
                    ((CTaskSimpleGoToPointFine *)m_pSubTask)->SetMoveRatio(r);
                else
                {
                    CTaskSimpleGoToPoint *gtp = (CTaskSimpleGoToPoint *)m_pSubTask;
                    CTask *gtpf = CreateSubTask(CTaskTypes::TASK_SIMPLE_GO_TO_POINT_FINE, pPed);
                    ((CTaskSimpleGoToPointFine *)gtpf)->SetMoveRatio(r);
                    return gtpf;
                }
            }
        }
    }
    return m_pSubTask;
}

float CTaskComplexFollowNodeRoute::CalcBlendRatio(CPed *ped, bool slowing)
{
    float sd2, d2, s, m, a;
    if (slowing)
    {
        d2 = (m_pPointRoute->Get(m_iProgress) - ped->GetPosition()).MagnitudeSqr();
        sd2 = m_SpeedDecreaseDistance * m_SpeedDecreaseDistance;
    }
    else
    {
        d2 = (ped->GetPosition() - GetLastWaypoint(ped)).MagnitudeSqr();
        sd2 = m_SpeedIncreaseDistance * m_SpeedIncreaseDistance;
    }
    if (d2 >= sd2)
        return -1.0f;
    s = d2 / sd2;
    if (s < 0.0f)
        s = 0.0f;
    else if (s > 1.0f)
        s = 1.0f;
    m = (CMaths::Cos(s * PI) * 0.5f + 0.5f) * (slowing ? m_SpeedDecreaseAmt : m_SpeedIncreaseAmt);
    a = CTaskSimpleGoToPointFine::BaseRatio((eMoveState)m_iMoveState);
    return CMaths::Max(CTaskSimpleGoToPointFine::BaseRatio(PEDMOVE_WALK) + 0.75f, a - m);
}

CVector CTaskComplexFollowNodeRoute::GetLastWaypoint(CPed *ped)
{
    if (m_pPointRoute->GetSize() == 1)
        return m_pPointRoute->Get(0);
    if (m_iProgress == 0)
        return ped->GetPosition();
    return m_pPointRoute->Get(m_iProgress - 1);
}

CVector CTaskComplexFollowNodeRoute::GetNextWaypoint(CPed *ped)
{
    if (m_pPointRoute->GetSize() == 1)
        return m_pPointRoute->Get(0);
    if (m_iProgress + 1 >= m_pPointRoute->GetSize())
        return m_pPointRoute->Get(m_iProgress - 1);
    return m_pPointRoute->Get(m_iProgress + 1);
}

bool CTaskComplexFollowNodeRoute::CanGoStraightThere(const CPed &ped, const CVector &vStart, const CVector &vTarget,
                                                     const float fFollowNodeThresholdDistance) const
{
    CVector vDiff;
    vDiff.FromSubtract(vStart, vTarget);
    const float fDist = vDiff.Magnitude();
    if (fDist > fFollowNodeThresholdDistance)
        return false;
    if (ped.m_nPedFlags.bIgnoreHeightDifferenceFollowingNodes)
        return true;
    return CPedGeometryAnalyser::IsWanderPathClear(vStart, vTarget, m_fFollowNodeThresholdHeightChange, 4) ==
           CPedGeometryAnalyser::WANDER_PATH_CLEAR;
}

// Matches with CPathNode::GetCoors(CVector &) written as one assignment from a temporary CVector (pathfind.h).
// In the original the node loop's vPos.z += 1.0f and CanGoStraightThere run even when the node is empty or its
// region isn't loaded (vPos is then uninitialised), and the first test is one condition (dz, size and flag), not
// nested ifs: the line table has both.
void CTaskComplexFollowNodeRoute::ComputePathNodes(const CPed *pPed)
{
    int i;
    m_pNodeRoute->Clear();
    bool bFoundGround = false;
    const float fGroundHeight =
        CWorld::FindGroundZFor3DCoord(m_vTarget.x, m_vTarget.y, m_vTarget.z + 1.0f, &bFoundGround, NULL);
    if (bFoundGround)
        m_vTarget.z = fGroundHeight + 1.0f;
    if (!CanGoStraightThere(*pPed, pPed->GetPosition(), m_vTarget,
                            pPed->GetPedIntelligence()->GetFollowNodeThresholdDistance()))
    {
        ThePaths.ComputeRoute(PFGRAPH_PEDS, pPed->GetPosition(), m_vTarget, m_startNode, *m_pNodeRoute);
        m_startNode = EmptyNodeAddress;
    }
    const float dz = CMaths::Abs(pPed->GetPosition().z - m_vTarget.z);
    // drop the node route when its first node is further from the target than the ped is (by 3 units on one level,
    // 50 across a height change): walking straight there is shorter
    if (dz < m_fFollowNodeThresholdHeightChange && m_pNodeRoute->GetSize() > 0 && !m_bKeepNodesHeadingAwayFromTarget)
    {
        const CNodeAddress &Node = m_pNodeRoute->Get(0);
        CVector vPos;
        if (!Node.IsEmpty() && ThePaths.IsRegionLoaded(Node))
        {
            ThePaths.FindNodePointer(Node)->GetCoors(vPos);
            CVector v1;
            v1.FromSubtract(m_vTarget, vPos);
            v1.z = 0.0f;
            CVector v2;
            v2.FromSubtract(m_vTarget, pPed->GetPosition());
            v2.z = 0.0f;
            const float f1 = v1.Magnitude();
            const float f2 = v2.Magnitude();
            if (f1 > f2 + 3.0f)
                m_pNodeRoute->SetSize(0);
        }
    }
    else if (m_pNodeRoute->GetSize() > 0 && !m_bKeepNodesHeadingAwayFromTarget)
    {
        const CNodeAddress &Node = m_pNodeRoute->Get(0);
        CVector vPos;
        if (!Node.IsEmpty() && ThePaths.IsRegionLoaded(Node))
        {
            ThePaths.FindNodePointer(Node)->GetCoors(vPos);
            CVector v1;
            v1.FromSubtract(m_vTarget, vPos);
            v1.z = 0.0f;
            CVector v2;
            v2.FromSubtract(m_vTarget, pPed->GetPosition());
            v2.z = 0.0f;
            const float f1 = v1.Magnitude();
            const float f2 = v2.Magnitude();
            if (f1 > f2 + 50.0f)
                m_pNodeRoute->SetSize(0);
        }
    }
    // outside: cut the route at the first node from which the target can be walked to straight; inside an interior
    // group: route through the interior's door when the first node is in another interior
    if (!g_interiorMan.GetPedsInteriorGroup((CPed *)pPed))
    {
        for (i = 0; i < m_pNodeRoute->GetSize(); i++)
        {
            CNodeAddress Node = m_pNodeRoute->Get(i);
            CVector vPos;
            if (!Node.IsEmpty() && ThePaths.IsRegionLoaded(Node))
                ThePaths.FindNodePointer(Node)->GetCoors(vPos);
            // original bug: an empty node or one in an unloaded region leaves vPos uninitialised, and it's used anyway
            vPos.z += 1.0f;
            if (CanGoStraightThere(*pPed, vPos, m_vTarget,
                                   pPed->GetPedIntelligence()->GetFollowNodeThresholdDistance()))
            {
                m_pNodeRoute->SetSize(i + 1);
                break;
            }
        }
    }
    else if (m_pNodeRoute->GetSize() != 0)
    {
        const CNodeAddress &Node = m_pNodeRoute->Get(0);
        if (!Node.IsEmpty() && ThePaths.IsRegionLoaded(Node))
        {
            Interior_c *pInterior1 = g_interiorMan.GetPedsInterior((CPed *)pPed);
            CVector vPos;
            ThePaths.FindNodePointer(Node)->GetCoors(vPos);
            vPos.z += 1.0f;
            Interior_c *pInterior2 = g_interiorMan.GetVectorsInterior(&vPos);
            if (pInterior1 && pInterior1 != pInterior2)
            {
                if (!ThePaths.These2NodesAreAdjacent(Node, pInterior1->m_doorAddr))
                {
                    m_pNodeRoute->Clear();
                    ThePaths.ComputeRoute(PFGRAPH_PEDS, pPed->GetPosition(), m_vTarget, pInterior1->m_doorAddr,
                                          *m_pNodeRoute);
                }
            }
            else if (!pInterior1 && pInterior2)
            {
                if (!ThePaths.These2NodesAreAdjacent(Node, pInterior2->m_doorAddr))
                {
                    m_pNodeRoute->Clear();
                    ThePaths.ComputeRoute(PFGRAPH_PEDS, m_vTarget, pPed->GetPosition(), pInterior2->m_doorAddr,
                                          *m_pNodeRoute);
                    m_pNodeRoute->Reverse();
                }
            }
        }
    }
    m_iProgress = 0;
    const int N = m_pNodeRoute->GetSize();
    if (m_CurrentNode.IsEmpty())
        m_iProgress = 0;
    else
    {
        for (i = 0; i < N; i++)
        {
            if (m_CurrentNode == m_pNodeRoute->Get(i))
            {
                m_iProgress = i;
                break;
            }
        }
    }
    if (m_pNodeRoute->GetSize() > 0)
        m_CurrentNode = m_pNodeRoute->Get(m_iProgress);
}

void CTaskComplexFollowNodeRoute::ComputeRoute()
{
    int i;
    m_pPointRoute->Clear();
    const int N = m_pNodeRoute->GetSize();
    for (i = 0; i < N; i++)
    {
        const CNodeAddress p = m_pNodeRoute->Get(i);
        CVector v;
        if (ThePaths.IsRegionLoaded(p))
        {
            ThePaths.FindNodePointer(p)->GetCoors(v);
            m_pPointRoute->Add(v);
        }
    }
    m_bLastRoutePointIsTarget = m_pPointRoute->Add(m_vTarget);
}

const float CTaskComplexWander::ms_fTargetRadius = 0.5f;
const int CTaskComplexWander::ms_iTrafficLightWaitTime = 2000;
const int CTaskComplexWander::ms_iCrossRoadLookTime = 2000;
const float CTaskComplexWander::ms_fBlockedNodeDistance = 3.0f;

CTaskComplexWander *CTaskComplexWander::GetWanderTaskByPedType(const CPed &ped)
{
    CTaskComplexWander *pTaskWander;
    switch (ped.GetPedType())
    {
    case PEDTYPE_COP:
        pTaskWander =
            new CTaskComplexWanderCop(PEDMOVE_WALK, CGeneral::GetRandomNumberInRange(0, WANDER_NUM_DIRECTIONS));
        break;
    case PEDTYPE_MEDIC:
        pTaskWander =
            new CTaskComplexWanderMedic(PEDMOVE_WALK, CGeneral::GetRandomNumberInRange(0, WANDER_NUM_DIRECTIONS));
        break;
    case PEDTYPE_CRIMINAL:
        pTaskWander =
            new CTaskComplexWanderCriminal(PEDMOVE_WALK, CGeneral::GetRandomNumberInRange(0, WANDER_NUM_DIRECTIONS));
        break;
    case PEDTYPE_PROSTITUTE:
        pTaskWander = new CTaskComplexWanderProstitute(
            PEDMOVE_WALK, CGeneral::GetRandomNumberInRange(0, WANDER_NUM_DIRECTIONS), true);
        break;
    default:
        pTaskWander =
            new CTaskComplexWanderStandard(PEDMOVE_WALK, CGeneral::GetRandomNumberInRange(0, WANDER_NUM_DIRECTIONS));
        break;
    }
    return pTaskWander;
}

CTaskComplexWander *CTaskComplexWander::GetWanderTaskByPedType(const int32 pedType)
{
    CTaskComplexWander *pTaskWander;
    switch (pedType)
    {
    case PEDTYPE_COP:
        pTaskWander =
            new CTaskComplexWanderCop(PEDMOVE_WALK, CGeneral::GetRandomNumberInRange(0, WANDER_NUM_DIRECTIONS));
        break;
    case PEDTYPE_MEDIC:
        pTaskWander =
            new CTaskComplexWanderMedic(PEDMOVE_WALK, CGeneral::GetRandomNumberInRange(0, WANDER_NUM_DIRECTIONS));
        break;
    case PEDTYPE_CRIMINAL:
        pTaskWander =
            new CTaskComplexWanderCriminal(PEDMOVE_WALK, CGeneral::GetRandomNumberInRange(0, WANDER_NUM_DIRECTIONS));
        break;
    case PEDTYPE_PROSTITUTE:
        pTaskWander = new CTaskComplexWanderProstitute(
            PEDMOVE_WALK, CGeneral::GetRandomNumberInRange(0, WANDER_NUM_DIRECTIONS), true);
        break;
    default:
        pTaskWander =
            new CTaskComplexWanderStandard(PEDMOVE_WALK, CGeneral::GetRandomNumberInRange(0, WANDER_NUM_DIRECTIONS));
        break;
    }
    return pTaskWander;
}

CTaskComplexWander::CTaskComplexWander(const int iMoveState, const UINT8 iDir, const bool bWanderSensibly,
                                       float fTargetRadius)
    : CTaskComplex(),
      m_iMoveState(iMoveState),
      m_iDir(iDir),
      m_targetRadius(fTargetRadius),
      m_lastUpdateDirFrameCount(0)
{
    m_bWanderSensibly = bWanderSensibly;
    m_bNewDir = false;
    m_bNewNodes = false;
    m_bAllNodesBlocked = false;
}

CTaskComplexWander::~CTaskComplexWander()
{
}

void CTaskComplexWander::SetDir(const int iDir)
{
    if (m_iDir != iDir)
    {
        m_iDir = iDir;
        m_bNewDir = true;
    }
}

void CTaskComplexWander::ContinueFrom(const CTaskComplexWander &taskWander)
{
    if (m_LastNode != taskWander.m_LastNode || m_NextNode != taskWander.m_NextNode)
    {
        m_LastNode = taskWander.m_LastNode;
        m_NextNode = taskWander.m_NextNode;
        m_iDir = taskWander.m_iDir;
        m_bNewNodes = true;
    }
}

CTask *CTaskComplexWander::CreateFirstSubTask(CPed *pPed)
{
    if (pPed->m_nPedFlags.bInVehicle)
        return CreateSubTask(pPed, CTaskTypes::TASK_COMPLEX_LEAVE_CAR);
    UpdateDir(pPed);
    UpdatePathNodes(pPed, m_iDir, m_LastNode, m_NextNode, m_iDir);
    return CreateSubTask(pPed, CTaskTypes::TASK_SIMPLE_GO_TO_POINT);
}

// The sequence branch returns its task: with `pSubTask = pTaskSeq;` it joins the else-if chain's four arms, the first
// SimplifyCFG (before inlining) can't sink their CreateSubTask calls into one, and each is inlined. The chain's
// conditions are else-ifs at the sequence test's depth (columns 22 and 40 of 3123 and 3127)
CTask *CTaskComplexWander::CreateNextSubTask(CPed *pPed)
{
    CTask *pSubTask = NULL;
    switch (m_pSubTask->GetTaskType())
    {
    case CTaskTypes::TASK_COMPLEX_LEAVE_CAR:
        if (pPed->m_nPedFlags.bInVehicle)
            pSubTask = CreateSubTask(pPed, CTaskTypes::TASK_SIMPLE_CAR_DRIVE_TIMED);
        else
            pSubTask = CreateFirstSubTask(pPed);
        break;
    case CTaskTypes::TASK_SIMPLE_CAR_DRIVE_TIMED:
        pSubTask = CreateFirstSubTask(pPed);
        break;
    case CTaskTypes::TASK_COMPLEX_SEQUENCE:
    case CTaskTypes::TASK_SIMPLE_GO_TO_POINT:
        if (m_bAllNodesBlocked)
        {
            m_bAllNodesBlocked = false;
            pSubTask = CreateSubTask(pPed, CTaskTypes::TASK_SIMPLE_SCRATCH_HEAD);
        }
        else
        {
            UpdateDir(pPed);
            CNodeAddress lastNode = m_LastNode;
            UpdatePathNodes(pPed, m_iDir, m_LastNode, m_NextNode, m_iDir);
            if (m_NextNode == lastNode)
            {
                // a dead end (the way on is back where it came from): stop, look at the road, scratch the head and
                // walk back
                CTaskComplexSequence *pTaskSeq = new CTaskComplexSequence();
                pTaskSeq->AddTask(new CTaskSimpleStandStill(500, false, false, 8.0f));
                pTaskSeq->AddTask(new CTaskSimpleRunAnim(pPed->m_motionAnimGroup, ANIM_STD_ROADCROSS, 4.0f, false));
                pTaskSeq->AddTask(new CTaskSimpleScratchHead());
                CVector vTargetPos;
                ComputeTargetPos(pPed, vTargetPos, m_NextNode);
                CTask *pTaskGoTo = new CTaskSimpleGoToPoint(m_iMoveState, vTargetPos, m_targetRadius, false, false);
                pTaskSeq->AddTask(pTaskGoTo);
                return pTaskSeq;
            }
            else if (!ValidNodes())
            {
                pSubTask = CreateSubTask(pPed, CTaskTypes::TASK_SIMPLE_SCRATCH_HEAD);
            }
            else if (m_bWanderSensibly && ThePaths.TestForPedTrafficLight(m_LastNode, m_NextNode))
            {
                pSubTask = CreateSubTask(pPed, CTaskTypes::TASK_COMPLEX_OBSERVE_TRAFFIC_LIGHTS_AND_ACHIEVE_HEADING);
            }
            else if (m_bWanderSensibly && ThePaths.TestCrossesRoad(m_LastNode, m_NextNode))
            {
                pSubTask = CreateSubTask(pPed, CTaskTypes::TASK_COMPLEX_CROSS_ROAD_LOOK_AND_ACHIEVE_HEADING);
            }
            else
            {
                pSubTask = CreateSubTask(pPed, CTaskTypes::TASK_SIMPLE_GO_TO_POINT);
            }
        }
        break;
    case CTaskTypes::TASK_SIMPLE_SCRATCH_HEAD:
        // try the next of the eight directions
        m_iDir++;
        UpdatePathNodes(pPed, m_iDir, m_LastNode, m_NextNode, m_iDir);
        if (ValidNodes())
            pSubTask = CreateSubTask(pPed, CTaskTypes::TASK_SIMPLE_GO_TO_POINT);
        else
            pSubTask = CreateSubTask(pPed, CTaskTypes::TASK_SIMPLE_SCRATCH_HEAD);
        break;
    case CTaskTypes::TASK_COMPLEX_OBSERVE_TRAFFIC_LIGHTS_AND_ACHIEVE_HEADING:
        pSubTask = CreateSubTask(pPed, CTaskTypes::TASK_SIMPLE_GO_TO_POINT);
        break;
    case CTaskTypes::TASK_COMPLEX_CROSS_ROAD_LOOK_AND_ACHIEVE_HEADING:
        pSubTask = CreateSubTask(pPed, CTaskTypes::TASK_SIMPLE_GO_TO_POINT);
        break;
    }
    return pSubTask;
}

CTask *CTaskComplexWander::CreateSubTask(const CPed *pPed, const int iSubTaskType)
{
    CTask *pSubTask = NULL;
    switch (iSubTaskType)
    {
    case CTaskTypes::TASK_COMPLEX_LEAVE_CAR:
        pSubTask = new CTaskComplexLeaveCar(pPed->m_pMyVehicle, 0, 0, true, false);
        break;
    case CTaskTypes::TASK_SIMPLE_CAR_DRIVE_TIMED:
        pSubTask = new CTaskSimpleCarDriveTimed(pPed->m_pMyVehicle, 2000);
        break;
    case CTaskTypes::TASK_SIMPLE_GO_TO_POINT:
    {
        CVector vTargetPos;
        ComputeTargetPos(pPed, vTargetPos, m_NextNode);
        pSubTask = new CTaskSimpleGoToPoint(m_iMoveState, vTargetPos, m_targetRadius, false, false);
        break;
    }
    case CTaskTypes::TASK_COMPLEX_OBSERVE_TRAFFIC_LIGHTS_AND_ACHIEVE_HEADING:
        pSubTask =
            new CTaskComplexObserveTrafficLightsAndAchieveHeading(ms_iTrafficLightWaitTime, ComputeTargetHeading(pPed));
        break;
    case CTaskTypes::TASK_COMPLEX_CROSS_ROAD_LOOK_AND_ACHIEVE_HEADING:
        pSubTask = new CTaskComplexCrossRoadLookAndAchieveHeading(ms_iCrossRoadLookTime, ComputeTargetHeading(pPed));
        break;
    case CTaskTypes::TASK_SIMPLE_SCRATCH_HEAD:
        pSubTask = new CTaskSimpleScratchHead();
        break;
    }
    return pSubTask;
}

CTask *CTaskComplexWander::ControlSubTask(CPed *pPed)
{
    if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_LEAVE_CAR ||
        m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_CAR_DRIVE_TIMED)
        return m_pSubTask;
    CTask *pReturnTask = m_pSubTask;
    if (m_bNewDir && pReturnTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_GO_TO_POINT)
    {
        m_bNewDir = false;
        m_NextNode.SetEmpty();
        m_LastNode.SetEmpty();
        return CreateFirstSubTask(pPed);
    }
    if (m_bNewNodes && m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_GO_TO_POINT)
    {
        m_bNewNodes = false;
        CVector vTargetPos;
        ComputeTargetPos(pPed, vTargetPos, m_NextNode);
        CTaskSimpleGoToPoint *pTaskSimpleGoToPoint = (CTaskSimpleGoToPoint *)m_pSubTask;
        pTaskSimpleGoToPoint->SetTarget(vTargetPos, CTaskSimpleGoTo::ms_fTargetRadius, false);
        pReturnTask = m_pSubTask;
    }
    else
    {
        ScanForBlockedNodes(pPed);
        ScanForStuff(pPed);
    }
    if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_GO_TO_POINT)
    {
        CTaskSimpleGoToPoint *pTaskSimpleGoToPoint = (CTaskSimpleGoToPoint *)m_pSubTask;
        pTaskSimpleGoToPoint->SetMoveState(m_iMoveState);
        if (m_iMoveState <= PEDMOVE_WALK)
            pPed->Say(CONTEXT_GLOBAL_CHAT, 0, 0.1f, false, false, false);
    }
    if (pPed->GetPedIntelligence()->GetStaticCounter() > CPedIntelligence::ms_iStaticCounterStuckCount &&
        m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL))
        pReturnTask = CreateSubTask(pPed, CTaskTypes::TASK_SIMPLE_SCRATCH_HEAD);
    return pReturnTask;
}

void CTaskComplexWander::ScanForBlockedNodes(CPed *pPed)
{
    if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_GO_TO_POINT && !m_NextNode.IsEmpty() &&
        ScanForBlockedNode(pPed, m_NextNode))
    {
        // the next node is blocked: stop, and when the node after it is blocked too (or leads back), scratch the head
        // (CreateNextSubTask)
        m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_LEISURE, NULL);
        CNodeAddress lastNode = m_LastNode;
        CNodeAddress nextNode = m_NextNode;
        uint8 iDir = m_iDir;
        UpdatePathNodes(pPed, m_iDir, lastNode, nextNode, iDir);
        if (ScanForBlockedNode(pPed, nextNode) || nextNode == m_LastNode)
            m_bAllNodesBlocked = true;
    }
}

bool CTaskComplexWander::ScanForBlockedNode(CPed *pPed, const CNodeAddress &nextNode) const
{
    CVector vTarget;
    ComputeTargetPos(pPed, vTarget, nextNode);
    CVector vDiff;
    vDiff.FromSubtract(vTarget, pPed->GetPosition());
    vDiff.z = 0.0f;
    if (vDiff.MagnitudeSqr() > ms_fBlockedNodeDistance * ms_fBlockedNodeDistance)
        return false;
    if (ScanForBlockedNode(vTarget, pPed->GetPedIntelligence()->GetClosestPedInRange()) ||
        ScanForBlockedNode(vTarget, pPed->GetPedIntelligence()->GetClosestVehicleInRange()))
        return true;
    return false;
}

bool CTaskComplexWander::ScanForBlockedNode(const CVector &vTarget, const CEntity *pBlockEntity) const
{
    if (!pBlockEntity)
        return false;
    const float fBoundRadius = CModelInfo::GetColModel(pBlockEntity->GetModelIndex()).GetBoundRadius() + 1.0f;
    CVector vDiff;
    vDiff.FromSubtract(vTarget, pBlockEntity->GetPosition());
    vDiff.z = 0.0f;
    return vDiff.MagnitudeSqr() < fBoundRadius * fBoundRadius;
}

float CTaskComplexWander::ComputeTargetHeading(const CPed *pPed) const
{
    CVector vTargetPos;
    ComputeTargetPos(pPed, vTargetPos, m_NextNode);
    CVector w;
    w.FromSubtract(vTargetPos, pPed->GetPosition());
    float fTargetHeading = CGeneral::GetRadianAngleBetweenPoints(w.x, w.y, 0.0f, 0.0f);
    fTargetHeading = CGeneral::LimitRadianAngle(fTargetHeading);
    return fTargetHeading;
}

void CTaskComplexWander::UpdateDir(const CPed *pPed)
{
    uint8 iDir = m_iDir;
    if (!m_NextNode.IsEmpty() && ThePaths.IsRegionLoaded(m_NextNode))
    {
        CPathNode *pNextNode = ThePaths.FindNodePointer(m_NextNode);
        if (pNextNode->NumberAdjNodes >= 3 && CTimer::m_FrameCounter != m_lastUpdateDirFrameCount && m_bWanderSensibly)
        {
            m_lastUpdateDirFrameCount = CTimer::m_FrameCounter;
            // at a junction, sometimes turn: a 10% chance each of turning left or right (directions are eighths, so
            // +6 and +2 are a quarter turn either way)
            UINT8 iRand = (CTimer::m_FrameCounter * 3 + pPed->RandomSeed) % 100;
            if (iRand > 90)
                iDir = (iDir + 6) % WANDER_NUM_DIRECTIONS;
            else if (iRand > 80)
                iDir = (iDir + 2) % WANDER_NUM_DIRECTIONS;
        }
    }
    // take the turn only if the way it leads is less than a right angle off the current direction
    if (iDir != m_iDir)
    {
        uint8 iNewDir;
        CNodeAddress lastNode = m_LastNode;
        CNodeAddress nextNode = m_NextNode;
        UpdatePathNodes(pPed, iDir, lastNode, nextNode, iNewDir);
        const uint8 iMax = (iNewDir > m_iDir) ? iNewDir : m_iDir;
        const uint8 iMin = (iMax == m_iDir) ? iNewDir : m_iDir;
        const uint8 iDiff = (WANDER_NUM_DIRECTIONS - iMin + iMax) % WANDER_NUM_DIRECTIONS;
        if (iDiff < 4)
            m_iDir = iDir;
    }
}

void CTaskComplexWander::UpdatePathNodes(const CPed *pPed, const uint8 iDir, CNodeAddress &lastNode,
                                         CNodeAddress &nextNode, uint8 &iNewDir)
{
    lastNode = nextNode;
    nextNode.SetEmpty();
    ThePaths.FindNextNodeWandering(PFGRAPH_PEDS, pPed->GetPosition(), &lastNode, &nextNode, iDir, &iNewDir);
}

bool CTaskComplexWander::ValidNodes() const
{
    if (m_NextNode.IsEmpty() || m_LastNode.IsEmpty())
        return false;
    return m_NextNode != m_LastNode;
}

void CTaskComplexWander::ComputeTargetPos(const CPed *pPed, CVector &vTargetPos, const CNodeAddress &nextNode) const
{
    vTargetPos = ThePaths.TakeWidthIntoAccountForWandering(nextNode, pPed->RandomSeed);
    vTargetPos.z += 1.0f;
}

CTaskComplexWanderGang::CTaskComplexWanderGang(const int iMoveState, const UINT8 iDir, int32 minWanderTime,
                                               const bool bWanderSensibly, float fTargetRadius)
    : CTaskComplexWander(iMoveState, iDir, bWanderSensibly, fTargetRadius),
      m_minWanderTime(minWanderTime)
{
    m_timer.Set(CTimer::GetTimeInMilliseconds(), m_minWanderTime);
}

bool8 CTaskComplexWanderGang::CanJoinGang()
{
    return m_timer.IsOutOfTime();
}

float CTaskComplexWanderGang::GetDistanceSqToNode(CPed *pPed)
{
    CVector vecNext, vecLast;
    float distSqNext, distSqLast;
    if (!m_NextNode.IsEmpty() && ThePaths.IsRegionLoaded(m_NextNode))
    {
        vecNext = ThePaths.pNodes[m_NextNode.GetRegion()][m_NextNode.GetIndex()].GetCoors();
        distSqNext = (vecNext - pPed->GetPosition()).MagnitudeSqr();
    }
    else
        distSqNext = 999999.0f;
    if (!m_LastNode.IsEmpty() && ThePaths.IsRegionLoaded(m_LastNode))
    {
        vecLast = ThePaths.pNodes[m_LastNode.GetRegion()][m_LastNode.GetIndex()].GetCoors();
        distSqLast = (vecLast - pPed->GetPosition()).MagnitudeSqr();
    }
    else
        distSqLast = 999999.0f;
    return MIN(distSqLast, distSqNext);
}

const float CTaskComplexAvoidOtherPedWhileWandering::ms_fPedAvoidRadius = 1.05f;
const int CTaskComplexAvoidOtherPedWhileWandering::ms_iPeriod = 200;

CTaskComplexAvoidOtherPedWhileWandering::CTaskComplexAvoidOtherPedWhileWandering(CPed *pOtherPed,
                                                                                 const CVector &vTarget,
                                                                                 const int iMoveState)
    : CTaskComplex(),
      m_pOtherPed(pOtherPed),
      m_vTarget(vTarget),
      m_vDetourTarget(vTarget),
      m_iMoveState(iMoveState)
{
    m_bDoingIK = false;
    m_bWantsToQuit = false;
    m_bMovingTarget = false;
    if (m_pOtherPed)
        REGREF(m_pOtherPed, (CEntity **)&m_pOtherPed);
}

CTaskComplexAvoidOtherPedWhileWandering::~CTaskComplexAvoidOtherPedWhileWandering()
{
    if (m_pOtherPed)
        m_pOtherPed->CleanUpOldReference((CEntity **)&m_pOtherPed);
}

void CTaskComplexAvoidOtherPedWhileWandering::QuitIK(CPed *pPed)
{
    if (m_bDoingIK)
    {
        if (g_ikChainMan.IsLooking(pPed))
            g_ikChainMan.AbortLookAt(pPed);
    }
}

bool CTaskComplexAvoidOtherPedWhileWandering::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    if (m_pSubTask->MakeAbortable(pPed, iPriority, pEvent))
    {
        QuitIK(pPed);
        pPed->m_nPedFlags.bIgnoreHeightCheckOnGotoPointTask = false;
        return true;
    }
    return false;
}

CTask *CTaskComplexAvoidOtherPedWhileWandering::CreateNextSubTask(CPed *pPed)
{
    if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_STAND_STILL)
        return CreateFirstSubTask(pPed);
    QuitIK(pPed);
    pPed->m_nPedFlags.bIgnoreHeightCheckOnGotoPointTask = false;
    return NULL;
}

CTask *CTaskComplexAvoidOtherPedWhileWandering::CreateFirstSubTask(CPed *pPed)
{
    if (!m_pOtherPed)
    {
        pPed->m_nPedFlags.bIgnoreHeightCheckOnGotoPointTask = false;
        return NULL;
    }
    m_vStartPoint = pPed->GetPosition();
    bool must_avoid = ComputeDetourTarget(*pPed);
    if (!must_avoid)
    {
        QuitIK(pPed);
        pPed->m_nPedFlags.bIgnoreHeightCheckOnGotoPointTask = false;
        return NULL;
    }
    pPed->m_nPedFlags.bIgnoreHeightCheckOnGotoPointTask = true;
    CTask *p = new CTaskSimpleGoToPoint(m_iMoveState, m_vDetourTarget, CTaskSimpleGoTo::ms_fTargetRadius, false, false);
    m_DontQuitYetTimer.Set(CTimer::GetTimeInMilliseconds(), 2000);
    return p;
}

bool CTaskComplexAvoidOtherPedWhileWandering::NearbyPedsInSphere(const CPed &ped, const CColSphere &sphere,
                                                                 CPed **nearbyPeds, CPed **accountedPeds)
{
    int i;
    bool bNearbyPedInSphere = false;
    for (i = 0; i < CEntityScanner::MAX_NUM_ENTITIES; i++)
    {
        CPed *pPed = nearbyPeds[i];
        if (pPed)
        {
            CColSphere otherSphere;
            otherSphere.Set(ms_fPedAvoidRadius, pPed->GetPosition(), 0, 0, 255);
            if (sphere.IntersectSphere(otherSphere))
            {
                for (int j = 0; j < CEntityScanner::MAX_NUM_ENTITIES; j++)
                {
                    if (!accountedPeds[j])
                    {
                        nearbyPeds[i] = NULL;
                        accountedPeds[j] = pPed;
                        bNearbyPedInSphere = true;
                        break;
                    }
                }
            }
        }
    }
    return bNearbyPedInSphere;
}

// a sphere at the accounted peds' centre that holds them all, each with its avoid radius
void CTaskComplexAvoidOtherPedWhileWandering::ComputeSphere(CColSphere &sphere, CPed **accountedPeds)
{
    CVector vCentre(0.0f, 0.0f, 0.0f);
    int iNoOfAccountedPeds = 0;
    int i;
    for (i = 0; i < CEntityScanner::MAX_NUM_ENTITIES; i++)
    {
        if (accountedPeds[i])
        {
            vCentre += accountedPeds[i]->GetPosition();
            iNoOfAccountedPeds++;
        }
    }
    vCentre *= 1.0f / iNoOfAccountedPeds;
    float fMaxRadius2 = 0.0f;
    for (i = 0; i < CEntityScanner::MAX_NUM_ENTITIES; i++)
    {
        if (accountedPeds[i])
        {
            CVector vDiff;
            vDiff.FromSubtract(accountedPeds[i]->GetPosition(), vCentre);
            vDiff.z = 0.0f;
            const float f2 = vDiff.MagnitudeSqr();
            if (f2 > fMaxRadius2)
                fMaxRadius2 = f2;
        }
    }
    float fMaxRadius = CMaths::Sqrt(fMaxRadius2);
    sphere.Set(fMaxRadius + ms_fPedAvoidRadius, vCentre, 0, 0, 255);
}

void CTaskComplexAvoidOtherPedWhileWandering::ComputeAvoidSphere(const CPed &ped, CColSphere &sphere)
{
    CEntity **ppNearbyPeds = ped.GetPedIntelligence()->GetNearbyPeds();
    CPed *nearbyPeds[CEntityScanner::MAX_NUM_ENTITIES];
    CPed *accountedPeds[CEntityScanner::MAX_NUM_ENTITIES];
    sphere.Set(ms_fPedAvoidRadius, m_pOtherPed->GetPosition(), 0, 0, 255);
    int i;
    for (i = 0; i < CEntityScanner::MAX_NUM_ENTITIES; i++)
    {
        CPed *pPed = (CPed *)ppNearbyPeds[i];
        if (pPed != m_pOtherPed && !CPedGroups::AreInSameGroup(&ped, pPed))
            nearbyPeds[i] = (CPed *)ppNearbyPeds[i];
        else
            nearbyPeds[i] = NULL;
        accountedPeds[i] = NULL;
    }
    // start with a sphere round the other ped and grow it over every nearby ped (outside the ped's own group) it
    // touches, until it takes in no more
    accountedPeds[0] = m_pOtherPed;
    while (NearbyPedsInSphere(ped, sphere, nearbyPeds, accountedPeds))
        ComputeSphere(sphere, accountedPeds);
}

bool CTaskComplexAvoidOtherPedWhileWandering::ComputeDetourTarget(const CPed &ped, CColSphere &sphere)
{
    CVector vStart = m_vStartPoint;
    CVector vTarget = m_vTarget;
    vStart.z = ped.GetPosition().z;
    vTarget.z = ped.GetPosition().z;
    sphere.m_vecCentre.z = ped.GetPosition().z;
    bool must_avoid =
        CPedGeometryAnalyser::ComputeRouteRoundSphere(ped, sphere, vStart, vTarget, m_vNewTarget, m_vDetourTarget);
    return must_avoid;
}

bool CTaskComplexAvoidOtherPedWhileWandering::ComputeDetourTarget(const CPed &ped)
{
    CColSphere sphere;
    ComputeAvoidSphere(ped, sphere);
    bool must_avoid = ComputeDetourTarget(ped, sphere);
    return must_avoid;
}

void CTaskComplexAvoidOtherPedWhileWandering::SetUpIK(CPed *pPed)
{
    CPad *pPad = CPad::GetPad(0);
    if (FindPlayerPed(-1) == pPed && !pPad->DisablePlayerControls)
        return;
    if (!pPed->GetIsOnScreen() || m_bDoingIK || g_ikChainMan.GetLookAtEntity(pPed) ||
        pPed->GetPedIntelligence()->GetTaskSecondaryIK())
        return;
    if (m_pParent && (m_pParent->GetTaskType() == CTaskTypes::TASK_COMPLEX_AVOID_OTHER_PED_WHILE_WANDERING ||
                      m_pParent->GetTaskType() == CTaskTypes::TASK_COMPLEX_AVOID_ENTITY))
        return;
    CVector vecToTarget = m_vTarget - pPed->GetPosition();
    float distToTargetSqr = vecToTarget.MagnitudeSqr();
    if (distToTargetSqr > GOTO_LOOK_AT_MIN_DIST_SQR)
    {
        vecToTarget.Normalise();
        CMatrix &mat = pPed->GetMatrix();
        float dot = DotProduct(vecToTarget, mat.GetForward());
        if (dot < g_PedIkDiffDot)
        {
            // look 2 units past the target, at the ped's head height
            CVector lookAtPos = m_vTarget;
            lookAtPos.z = pPed->GetPosition().z;
            lookAtPos += vecToTarget * 2.0f;
            lookAtPos.z += GOTO_LOOK_AT_HEIGHT;
            RwV3d offsetPos = lookAtPos;
            g_ikChainMan.LookAt("TaskAvoidOthPed", pPed, NULL, GOTO_LOOK_AT_TIME_MS, -1, &offsetPos, false,
                                IK_LOOK_AT_SPEED, IK_LOOK_AT_BLEND_TIME, IK_LOOK_AT_PRIORITY, false);
            m_bDoingIK = true;
        }
    }
}

CTask *CTaskComplexAvoidOtherPedWhileWandering::ControlSubTask(CPed *pPed)
{
    if (!m_pOtherPed)
    {
        QuitIK(pPed);
        pPed->m_nPedFlags.bIgnoreHeightCheckOnGotoPointTask = false;
        return NULL;
    }
    if (m_bWantsToQuit && m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL))
    {
        pPed->m_nPedFlags.bIgnoreHeightCheckOnGotoPointTask = false;
        return NULL;
    }
    if (!m_Timer.IsSet())
        m_Timer.Set(CTimer::GetTimeInMilliseconds(), ms_iPeriod);
    SetUpIK(pPed);
    if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_STAND_STILL)
        return m_pSubTask;
    if (pPed->GetPedIntelligence()->GetStaticCounter() > CPedIntelligence::ms_iStaticCounterStuckCount)
    {
        QuitIK(pPed);
        return new CTaskSimpleStandStill(CGeneral::GetRandomNumberInRange(0, 2000) + 500, false, false, 8.0f);
    }
    const float zDiff = CMaths::Abs(pPed->GetPosition().z - m_pOtherPed->GetPosition().z);
    if (zDiff > 3.0f)
    {
        QuitIK(pPed);
        pPed->m_nPedFlags.bIgnoreHeightCheckOnGotoPointTask = false;
        return NULL;
    }
    CVector vDiff;
    vDiff.FromSubtract(pPed->GetPosition(), m_pOtherPed->GetPosition());
    vDiff.z = 0.0f;
    const float fDiffSqr = vDiff.MagnitudeSqr();
    const CTask *pOtherPedTaskActiveSimplest = m_pOtherPed->GetPedIntelligence()->GetTaskActiveSimplest();
    if (pOtherPedTaskActiveSimplest && m_DontQuitYetTimer.IsOutOfTime() &&
        CTask::IsGoToTask(pOtherPedTaskActiveSimplest))
    {
        const float fDot = DotProduct(pPed->GetMatrix().GetForward(), m_pOtherPed->GetMatrix().GetForward());
        if (fDot >= 0.923f)
        {
            CVector vPedVel = pPed->m_vecMoveSpeed * 50.0f;
            CVector vOtherPedVel = m_pOtherPed->m_vecMoveSpeed * 50.0f;
            vPedVel.z = 0.0f;
            vOtherPedVel.z = 0.0f;
            static const float fSmallVelAmountSqr = 0.5f * 0.5f;
            static const float fTooCloseToQuitDistSqr = 1.0f;
            const float fPedVelSqr = vPedVel.MagnitudeSqr();
            const float fOtherPedVelSqr = vOtherPedVel.MagnitudeSqr();
            if (fDiffSqr > fTooCloseToQuitDistSqr && fOtherPedVelSqr + fSmallVelAmountSqr >= fPedVelSqr)
            {
                QuitIK(pPed);
                pPed->m_nPedFlags.bIgnoreHeightCheckOnGotoPointTask = false;
                return NULL;
            }
        }
    }
    static const float fMinAvoidDistAndABit =
        CPedPotentialCollisionScanner::ms_fPedAvoidDistance * CPedPotentialCollisionScanner::ms_fPedAvoidDistance +
        1.0f;
    if (fDiffSqr > fMinAvoidDistAndABit)
    {
        QuitIK(pPed);
        pPed->m_nPedFlags.bIgnoreHeightCheckOnGotoPointTask = false;
        return NULL;
    }
    if (m_Timer.IsOutOfTime())
    {
        m_Timer.Set(CTimer::GetTimeInMilliseconds(), ms_iPeriod);
        if (m_bMovingTarget)
        {
            CTaskComplexGangFollower *pTaskGangFollower =
                (CTaskComplexGangFollower *)pPed->GetPedIntelligence()->FindTaskByType(
                    CTaskTypes::TASK_COMPLEX_GANG_FOLLOWER);
            if (pTaskGangFollower)
            {
                CPed *pLeader = pTaskGangFollower->GetLeader();
                if (pLeader)
                {
                    CVector vOffset;
                    pTaskGangFollower->CalculateOffsetPosition(vOffset);
                    m_vTarget = pLeader->GetPosition() + vOffset;
                }
            }
        }
        bool must_avoid = ComputeDetourTarget(*pPed);
        if (must_avoid)
        {
            ((CTaskSimpleGoToPoint *)m_pSubTask)->SetTarget(m_vDetourTarget, CTaskSimpleGoTo::ms_fTargetRadius, false);
            return m_pSubTask;
        }
        QuitIK(pPed);
        pPed->m_nPedFlags.bIgnoreHeightCheckOnGotoPointTask = false;
        return NULL;
    }
    return m_pSubTask;
}

const float CTaskComplexAvoidEntity::ms_fEntityAvoidRadius = 0.7f;
const int CTaskComplexAvoidEntity::ms_iPeriod = 500;

CTaskComplexAvoidEntity::CTaskComplexAvoidEntity(const int iMoveState, CEntity *pEntity, const CVector &vTarget)
    : CTaskComplex(),
      m_pEntity(pEntity),
      m_iMoveState(iMoveState),
      m_vTarget(vTarget),
      m_vDetourTarget(vTarget)
{
    m_bDoingIK = false;
    if (m_pEntity)
        REGREF(m_pEntity, &m_pEntity);
}

CTaskComplexAvoidEntity::~CTaskComplexAvoidEntity()
{
    if (m_pEntity)
        m_pEntity->CleanUpOldReference(&m_pEntity);
}

void CTaskComplexAvoidEntity::SetUpIK(CPed *pPed)
{
    CPad *pPad = CPad::GetPad(0);
    if (FindPlayerPed(-1) == pPed && !pPad->DisablePlayerControls)
        return;
    if (!pPed->GetIsOnScreen() || m_bDoingIK || g_ikChainMan.GetLookAtEntity(pPed) ||
        pPed->GetPedIntelligence()->GetTaskSecondaryIK())
        return;
    if (m_pParent && (m_pParent->GetTaskType() == CTaskTypes::TASK_COMPLEX_AVOID_OTHER_PED_WHILE_WANDERING ||
                      m_pParent->GetTaskType() == CTaskTypes::TASK_COMPLEX_AVOID_ENTITY))
        return;
    CVector vecToTarget = m_vTarget - pPed->GetPosition();
    float distToTargetSqr = vecToTarget.MagnitudeSqr();
    if (distToTargetSqr > GOTO_LOOK_AT_MIN_DIST_SQR)
    {
        vecToTarget.Normalise();
        CMatrix &mat = pPed->GetMatrix();
        float dot = DotProduct(vecToTarget, mat.GetForward());
        if (dot < g_PedIkDiffDot)
        {
            // look 2 units past the target, at the ped's head height
            CVector lookAtPos = m_vTarget;
            lookAtPos.z = pPed->GetPosition().z;
            lookAtPos += vecToTarget * 2.0f;
            lookAtPos.z += GOTO_LOOK_AT_HEIGHT;
            RwV3d offsetPos = lookAtPos;
            g_ikChainMan.LookAt("TaskAvoidEntity", pPed, NULL, GOTO_LOOK_AT_TIME_MS, -1, &offsetPos, false,
                                IK_LOOK_AT_SPEED, IK_LOOK_AT_BLEND_TIME, IK_LOOK_AT_PRIORITY, false);
            m_bDoingIK = true;
        }
    }
}

void CTaskComplexAvoidEntity::QuitIK(CPed *pPed)
{
    if (m_bDoingIK)
    {
        if (g_ikChainMan.IsLooking(pPed))
            g_ikChainMan.AbortLookAt(pPed);
    }
}

bool CTaskComplexAvoidEntity::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    QuitIK(pPed);
    return true;
}

CTask *CTaskComplexAvoidEntity::CreateNextSubTask(CPed *pPed)
{
    QuitIK(pPed);
    return NULL;
}

CTask *CTaskComplexAvoidEntity::CreateFirstSubTask(CPed *pPed)
{
    m_vStartPoint = pPed->GetPosition();
    bool must_avoid = ComputeDetourTarget(*pPed);
    if (!must_avoid)
    {
        QuitIK(pPed);
        return NULL;
    }
    CTask *p = new CTaskSimpleGoToPoint(m_iMoveState, m_vDetourTarget, CTaskSimpleGoTo::ms_fTargetRadius, false, false);
    return p;
}

bool CTaskComplexAvoidEntity::NearbyEntitiesInSphere(const CPed &ped, const CColSphere &sphere,
                                                     CEntity **nearbyEntities, CEntity **accountedEntities)
{
    // the original's body (lines 4199-4229) leaves no code: only its result, always false
    bool bNearbyEntityInSphere = false;
    return bNearbyEntityInSphere;
}

void CTaskComplexAvoidEntity::ComputeSphere(CColSphere &sphere, CEntity **accountedEntities)
{
    CVector vCentre(0.0f, 0.0f, 0.0f);
    int iNoOfAccountedEntities = 0;
    int i;
    for (i = 0; i < CEntityScanner::MAX_NUM_ENTITIES; i++)
    {
        if (accountedEntities[i])
        {
            vCentre += accountedEntities[i]->GetPosition();
            iNoOfAccountedEntities++;
        }
    }
    vCentre *= 1.0f / iNoOfAccountedEntities;
    vCentre.z = 0.0f;
    float fMaxRadius2 = 0.0f;
    for (i = 0; i < CEntityScanner::MAX_NUM_ENTITIES; i++)
    {
        if (accountedEntities[i])
        {
            CVector vDiff;
            CVector entity_pos = accountedEntities[i]->GetPosition();
            entity_pos.z = 0.0f;
            vDiff.FromSubtract(entity_pos, vCentre);
            const float r2 = accountedEntities[i]->GetBoundRadius() * accountedEntities[i]->GetBoundRadius();
            const float f2 = vDiff.MagnitudeSqr() + r2;
            if (f2 > fMaxRadius2)
                fMaxRadius2 = f2;
        }
    }
    float fMaxRadius = CMaths::Sqrt(fMaxRadius2);
    sphere.Set(fMaxRadius + ms_fEntityAvoidRadius, vCentre, 0, 0, 255);
}

void CTaskComplexAvoidEntity::ComputeAvoidSphere(const CPed &ped, CColSphere &sphere)
{
    CEntity *accountedEntities[CEntityScanner::MAX_NUM_ENTITIES];
    accountedEntities[0] = m_pEntity;
    int i;
    for (i = 1; i < CEntityScanner::MAX_NUM_ENTITIES; i++)
        accountedEntities[i] = NULL;
    ComputeSphere(sphere, accountedEntities);
    sphere.m_vecCentre.z = ped.GetPosition().z;
}

bool CTaskComplexAvoidEntity::ComputeDetourTarget(const CPed &ped, const CColSphere &sphere)
{
    bool must_avoid = CPedGeometryAnalyser::ComputeRouteRoundSphere(ped, sphere, m_vStartPoint, m_vTarget, m_vNewTarget,
                                                                    m_vDetourTarget);
    return must_avoid;
}

bool CTaskComplexAvoidEntity::ComputeDetourTarget(const CPed &ped)
{
    CColSphere sphere;
    ComputeAvoidSphere(ped, sphere);
    bool must_avoid = ComputeDetourTarget(ped, sphere);
    return must_avoid;
}

CTask *CTaskComplexAvoidEntity::ControlSubTask(CPed *pPed)
{
    if (!m_pEntity)
    {
        QuitIK(pPed);
        return NULL;
    }
    SetUpIK(pPed);
    if (pPed->GetPedIntelligence()->GetStaticCounter() > CPedIntelligence::ms_iStaticCounterStuckCount)
    {
        QuitIK(pPed);
        return NULL;
    }
    CVector vDiff;
    vDiff.FromSubtract(pPed->GetPosition(), m_pEntity->GetPosition());
    if (vDiff.MagnitudeSqr() > 2.0f * CObjectPotentialCollisionScanner::ms_fObjectAvoidDistance * 2.0f *
                                   CObjectPotentialCollisionScanner::ms_fObjectAvoidDistance)
    {
        QuitIK(pPed);
        return NULL;
    }
    return m_pSubTask;
}

const int CTaskComplexWanderStandard::ms_iScanPeriod = 50;
const float CTaskComplexWanderStandard::ms_fChatRange = 10.0f;
const float CTaskComplexWanderStandard::ms_fSexyVehicleRange = 5.0f;
const int CTaskComplexWanderStandard::ms_iScanFreeTime = 100000;

void CTaskComplexWanderStandard::ScanForStuff(CPed *pPed)
{
    if (!m_timer.IsSet())
        m_timer.Set(CTimer::GetTimeInMilliseconds(), ms_iScanPeriod);
    if (CTimer::GetTimeInMilliseconds() >= (uint32)m_iMinNextScanTime && m_timer.IsOutOfTime())
    {
        m_timer.AddTime(ms_iScanPeriod);
        if (!LookForGangMembers(pPed) && !LookForChatPartners(pPed))
            LookForSexyCars(pPed);
    }
}

void CTaskComplexWanderStandard::ScanForEffects(CPed *pPed)
{
}

// A while loop, not a for: the loop compare's column (the `<` 7 columns after the loop keyword) fits `while(i<N)`.
// With a for, for.inc and the loop exit's 0 come right before the return block, so the control-flow optimiser
// tail-merges IsVeryBusy's sunk 0 into the exit's (the block falling through into the return); with the while the
// return-true cleanup precedes the return, the 0 blocks stay apart and IsVeryBusy's is hoisted above its compare.
bool CTaskComplexWanderStandard::LookForChatPartners(CPed *pPed)
{
    if (!g_surfaceInfos.IsPavement(pPed->m_LastMaterialToHaveBeenStandingOn))
        return false;
    if (m_iMoveState > PEDMOVE_WALK)
        return false;
    CVehicle *pVehicle = CWorld::Players[CWorld::PlayerInFocus].pPed->m_pMyVehicle;
    if ((CWorld::Players[CWorld::PlayerInFocus].pPed->m_nPedFlags.bInVehicle && pVehicle &&
         pVehicle->GetMoveSpeed().MagnitudeSqr() > 0.2f * 0.2f) ||
        CStreaming::IsVeryBusy() || CGameLogic::LaRiotsActiveHere())
        return false;

    const CVector &vPedPos = pPed->GetPosition();
    CEntity **ppEntitiesInRange = pPed->GetPedIntelligence()->GetNearbyPeds();
    const int N = 16;
    int i = 0;
    while (i < N)
    {
        CEntity *pEntity = ppEntitiesInRange[i];
        if (pEntity)
        {
            CPed *pOtherPed = (CPed *)pEntity;
            if (g_surfaceInfos.IsPavement(pOtherPed->m_LastMaterialToHaveBeenStandingOn) &&
                pOtherPed->GetPedIntelligence()->GetTaskActive() &&
                pOtherPed->GetPedIntelligence()->GetTaskActive()->GetTaskType() == GetTaskType() &&
                !pPed->GetPedIntelligence()->FindTaskByType(CTaskTypes::TASK_COMPLEX_PARTNER_CHAT) &&
                !pOtherPed->GetPedIntelligence()->FindTaskByType(CTaskTypes::TASK_COMPLEX_PARTNER_CHAT) &&
                !pPed->GetPedIntelligence()->GetEventOfType(CEventTypes::EVENT_CHAT_PARTNER) &&
                !pOtherPed->GetPedIntelligence()->GetEventOfType(CEventTypes::EVENT_CHAT_PARTNER) &&
                !pPed->GetPedIntelligence()->FindTaskByType(CTaskTypes::TASK_COMPLEX_BE_IN_COUPLE) &&
                !pOtherPed->GetPedIntelligence()->FindTaskByType(CTaskTypes::TASK_COMPLEX_BE_IN_COUPLE) &&
                WillChat(*pPed, *pOtherPed))
            {
                const CVector &vOtherPedPos = pOtherPed->GetPosition();
                CVector vDiff;
                vDiff.FromSubtract(vOtherPedPos, vPedPos);
                if (vDiff.MagnitudeSqr() < ms_fChatRange * ms_fChatRange &&
                    DotProduct(vDiff, pPed->GetMatrix().GetForward()) > 0.0f &&
                    DotProduct(vDiff, pOtherPed->GetMatrix().GetForward()) < 0.0f &&
                    CWorld::GetIsLineOfSightClear(vPedPos, vOtherPedPos, true, false, false, true, false, false, false))
                {
                    CEventChatPartner event(true, pOtherPed);
                    pPed->GetPedIntelligence()->AddEvent(event, false);
                    CEventChatPartner eventOther(false, pPed);
                    pOtherPed->GetPedIntelligence()->AddEvent(eventOther, false);
                    SetNextMinScanTime(pPed);
                    SetNextMinScanTime(pOtherPed);
                    return true;
                }
            }
        }
        i++;
    }
    return false;
}

// a gang (a group with members besides its leader) within 5 units of the node the ped walks to, on the ped's side of
// it: the ped dislikes them and walks away
bool CTaskComplexWanderStandard::LookForGangMembers(CPed *pPed)
{
    if (CPedGroups::GetPedsGroup(pPed))
        return false;
    CVector vTargetPos;
    ComputeTargetPos(pPed, vTargetPos, m_NextNode);
    const CVector &vPedPos = pPed->GetPosition();
    CEntity **ppEntitiesInRange = pPed->GetPedIntelligence()->GetNearbyPeds();
    const int N = 16;
    int i;
    for (i = 0; i < N; i++)
    {
        CEntity *pEntity = ppEntitiesInRange[i];
        if (pEntity)
        {
            CPed *pOtherPed = (CPed *)pEntity;
            CVector v1;
            v1.FromSubtract(vPedPos, vTargetPos);
            CVector v2;
            v2.FromSubtract(pOtherPed->GetPosition(), vTargetPos);
            if (DotProduct(v1, v2) > 0.0f)
            {
                const float f2 = v2.MagnitudeSqr();
                if (f2 < 5.0f * 5.0f)
                {
                    CPedGroup *pOtherPedGroup = CPedGroups::GetPedsGroup(pOtherPed);
                    if (pOtherPedGroup && pOtherPedGroup->GetGroupMembership()->CountMembersExcludingLeader() >= 1)
                    {
                        CEventAcquaintancePedDislike event(pOtherPed);
                        event.SetResponseTaskType(CTaskTypes::TASK_SMART_FLEE_ENTITY_WALKING);
                        pPed->GetPedIntelligence()->AddEvent(event, false);
                        SetNextMinScanTime(pPed);
                        return true;
                    }
                }
            }
        }
    }
    return false;
}

bool CTaskComplexWanderStandard::WillChat(const CPed &ped, const CPed &otherPed) const
{
    if (ped.GetPedType() == PEDTYPE_CRIMINAL || otherPed.GetPedType() == PEDTYPE_CRIMINAL)
        return false;
    if (ped.GetPedType() == PEDTYPE_COP || otherPed.GetPedType() == PEDTYPE_COP)
        return false;

    if (ped.IsPlayer() || otherPed.IsPlayer())
        return false;
    if (CPedType::IsGangType(ped.GetPedType()) || CPedType::IsGangType(otherPed.GetPedType()))
        return false;
    return CPedIntelligence::AreFriends(ped, otherPed);
}

void CTaskComplexWanderStandard::SetNextMinScanTime(CPed *pPed)
{
    CTask *pTaskActive = pPed->GetPedIntelligence()->GetTaskActive();
    if (pTaskActive && pTaskActive->GetTaskType() == GetTaskType())
    {
        CTaskComplexWander *pTaskWander = (CTaskComplexWander *)pTaskActive;
        if (pTaskWander->GetWanderType() == GetWanderType())
        {
            CTaskComplexWanderStandard *p = (CTaskComplexWanderStandard *)pPed->GetPedIntelligence()->GetTaskActive();
            p->m_iMinNextScanTime = CTimer::GetTimeInMilliseconds() + ms_iScanFreeTime;
        }
    }
}

bool CTaskComplexWanderStandard::LookForSexyCars(CPed *pPed)
{
    const CVector &vPedPos = pPed->GetPosition();
    CEntity **ppEntitiesInRange = pPed->GetPedIntelligence()->GetNearbyVehicles();
    const int N = 16;
    int i;
    for (i = 0; i < N; i++)
    {
        CEntity *pEntity = ppEntitiesInRange[i];
        if (pEntity && pPed->m_pMyVehicle != pEntity)
        {
            CVehicle *pVehicle = (CVehicle *)pEntity;
            // an expensive car in good shape
            if (pVehicle->pHandling->nMonetaryValue > EXPENSIVE_CAR_VALUE && pVehicle->m_nHealth > 500.0f)
            {
                CVector vDiff;
                const CVector &vVehiclePos = pVehicle->GetPosition();
                vDiff.FromSubtract(vVehiclePos, vPedPos);
                if (vDiff.MagnitudeSqr() < ms_fSexyVehicleRange * ms_fSexyVehicleRange &&
                    DotProduct(vDiff, pPed->GetMatrix().GetForward()) > 0.0f &&
                    CWorld::GetIsLineOfSightClear(vPedPos, vVehiclePos, true, false, false, true, false, false, false))
                {
                    CEventSexyVehicle event(pVehicle);
                    pPed->GetPedIntelligence()->AddEvent(event, false);
                    SetNextMinScanTime(pPed);
                    return true;
                }
            }
        }
    }
    return false;
}

void CTaskComplexWanderStandard::SetNextScanTime(int32 time)
{
    m_iMinNextScanTime = time;
}

const int CTaskComplexWanderCop::ms_iScanPeriod = 50;
const float CTaskComplexWanderCop::ms_fCriminalRange = 30.0f;
const float CTaskComplexWanderCop::ms_fHasslePedRange = 10.0f;
const float CTaskComplexWanderCop::ms_fCrimeDetectionRange = 20.0f;
const int CTaskComplexWanderCop::ms_iCriminalScanFreeTime = 30000;
const int CTaskComplexWanderCop::ms_iHasslePedFreeTime = 30000;

bool CTaskComplexWanderCop::ShouldPursuePlayer(CPed *pPed) const
{
    if (FindPlayerWanted(-1)->m_WantedLevel > 0 &&
        !(m_pSubTask && m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_POLICE_PURSUIT))
        return FindPlayerWanted(-1)->CanCopJoinPursuit((CCopPed *)pPed);
    return false;
}

// the original's line table: the not-a-cop test first, then an else-if chain (the conditions at column 10)
CTask *CTaskComplexWanderCop::CreateFirstSubTask(CPed *pPed)
{
    if (pPed->GetPedType() != PEDTYPE_COP)
        return CTaskComplexWander::CreateFirstSubTask(pPed);
    else if (((CCopPed *)pPed)->m_bRoadBlockCop)
        return new CTaskSimpleStandStill(100000, true, false, 8.0f);
    else if (ShouldPursuePlayer(pPed))
        return new CTaskComplexPolicePursuit;
    else if (m_pTaskToPerform)
        return m_pTaskToPerform->Clone();
    else
        return CTaskComplexWander::CreateFirstSubTask(pPed);
}

CTask *CTaskComplexWanderCop::CreateNextSubTask(CPed *pPed)
{
    if (pPed->GetPedType() == PEDTYPE_COP)
    {
        if (((CCopPed *)pPed)->m_bRoadBlockCop)
            return NULL;
        if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_POLICE_PURSUIT)
        {
            m_pursuitWaitTimer.Set(CTimer::GetTimeInMilliseconds(), 3000);
            if (m_pTaskToPerform)
                return m_pTaskToPerform->Clone();
            return CTaskComplexWander::CreateFirstSubTask(pPed);
        }
        if (m_pTaskToPerform)
        {
            if (m_pSubTask->GetTaskType() == m_pTaskToPerform->GetTaskType())
                return NULL;
            if (m_pTaskToPerform)
                return m_pTaskToPerform->Clone();
        }
    }
    return CTaskComplexWander::CreateNextSubTask(pPed);
}

CTask *CTaskComplexWanderCop::ControlSubTask(CPed *pPed)
{
    CTask *pReturnTask = m_pSubTask;
    if (pPed->GetPedType() == PEDTYPE_COP)
    {
        if (ShouldPursuePlayer(pPed))
        {
            if (!m_pursuitWaitTimer.IsSet() || m_pursuitWaitTimer.IsOutOfTime())
            {
                if (m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL))
                    pReturnTask = new CTaskComplexPolicePursuit;
            }
            return pReturnTask;
        }
        if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_POLICE_PURSUIT)
            return m_pSubTask;
        if (m_pTaskToPerform)
            return pReturnTask;
    }
    return CTaskComplexWander::ControlSubTask(pPed);
}

void CTaskComplexWanderCop::ScanForStuff(CPed *pPed)
{
    if (!m_timer.IsSet())
        m_timer.Set(CTimer::GetTimeInMilliseconds(), ms_iScanPeriod);
    if (m_pSubTask->GetTaskType() != CTaskTypes::TASK_COMPLEX_POLICE_PURSUIT && m_timer.IsOutOfTime())
    {
        m_timer.AddTime(ms_iScanPeriod);
        if (CTimer::GetTimeInMilliseconds() >= (uint32)m_iMinNextCrimeScanTime)
        {
            LookForCarAlarms(pPed);
            LookForStolenCopCars(pPed);
        }
        if (CTimer::GetTimeInMilliseconds() >= (uint32)m_iMinNextCriminalScanTime)
            LookForCriminals(pPed);
    }
}

void CTaskComplexWanderCop::LookForCarAlarms(CPed *pPed)
{
    if (FindPlayerVehicle(-1, false) && FindPlayerVehicle(-1, false)->GetBaseVehicleType() == VEHICLE_TYPE_CAR &&
        FindPlayerVehicle(-1, false)->IsAlarmActivated())
    {
        CVector vDiff;
        vDiff.FromSubtract(FindPlayerVehicle(-1, false)->GetPosition(), pPed->GetPosition());
        if (vDiff.MagnitudeSqr() < ms_fCrimeDetectionRange * ms_fCrimeDetectionRange)
            FindPlayerPed(-1)->SetWantedLevelNoDrop(1);
    }
}

void CTaskComplexWanderCop::LookForStolenCopCars(CPed *pPed)
{
    if (FindPlayerPed(-1)->GetWantedLevel() == 0 && FindPlayerPed(-1)->m_pMyVehicle &&
        FindPlayerPed(-1)->m_pMyVehicle->GetIsLawEnforcer())
        FindPlayerPed(-1)->SetWantedLevelNoDrop(1);
}

bool CTaskComplexWanderCop::LookForCriminals(CPed *pPed)
{
    const CVector &vPedPos = pPed->GetPosition();
    CEntity **ppEntitiesInRange = pPed->GetPedIntelligence()->GetNearbyPeds();
    const int N = 16;
    int i;
    for (i = 0; i < N; i++)
    {
        CEntity *pEntity = ppEntitiesInRange[i];
        if (pEntity)
        {
            CPed *pOtherPed = (CPed *)pEntity;
            if ((pOtherPed->GetPedType() == PEDTYPE_CRIMINAL || CPedType::IsGangType(pOtherPed->GetPedType())) &&
                pOtherPed != m_pLastPed && pOtherPed->GetPedIntelligence()->GetTaskActive() &&
                pOtherPed->GetPedIntelligence()->GetTaskActive()->GetTaskType() == GetTaskType())
            {
                CVector vDiff;
                const CVector &vOtherPedPos = pOtherPed->GetPosition();
                vDiff.FromSubtract(vOtherPedPos, vPedPos);
                if (vDiff.MagnitudeSqr() < ms_fHasslePedRange * ms_fHasslePedRange &&
                    DotProduct(vDiff, pPed->GetMatrix().GetForward()) > 0.0f &&
                    CWorld::GetIsLineOfSightClear(vPedPos, vOtherPedPos, true, false, false, true, false, false, false))
                {
                    CEventPedToChase event(pOtherPed);
                    pPed->GetPedIntelligence()->AddEvent(event, false);
                    CEventPedToFlee eventOther(pPed);
                    pOtherPed->GetPedIntelligence()->AddEvent(eventOther, false);
                    m_iMinNextCriminalScanTime = CTimer::GetTimeInMilliseconds() + ms_iHasslePedFreeTime;
                    m_pLastPed = pOtherPed;
                    return true;
                }
            }
        }
    }
    return false;
}

const int CTaskComplexWanderCriminal::ms_iScanPeriod = 50;
const int CTaskComplexWanderCriminal::ms_iStealCarScanFreeTime = 30000;

void CTaskComplexWanderCriminal::ScanForStuff(CPed *pPed)
{
    if (!m_timer.IsSet())
    {
        m_timer.Set(CTimer::GetTimeInMilliseconds(), ms_iScanPeriod);
        m_iMinNextStealCarScanTime =
            CTimer::GetTimeInMilliseconds() + CGeneral::GetRandomNumberInRange(0, ms_iStealCarScanFreeTime);
    }
    if (m_timer.IsOutOfTime())
    {
        m_timer.AddTime(ms_iScanPeriod);
        if (CTimer::GetTimeInMilliseconds() >= (uint32)m_iMinNextStealCarScanTime)
            LookForCarsToSteal(pPed);
    }
}

void CTaskComplexWanderCriminal::LookForCarsToSteal(CPed *pPed)
{
    const CVector &vPedPos = pPed->GetPosition();
    CEntity **ppEntitiesInRange = pPed->GetPedIntelligence()->GetNearbyVehicles();
    const int N = 16;
    int i = 0;
    CVehicle *pClosestVehicle = NULL;
    float fMaxDistanceSquared = FLT_MAX;
    while (i < N)
    {
        CEntity *pEntity = ppEntitiesInRange[i];
        i++;
        if (pEntity)
        {
            CVehicle *pVehicle = (CVehicle *)pEntity;
            if (CCarEnterExit::IsVehicleStealable(*pVehicle, *pPed))
            {
                CVector vDiff;
                vDiff.FromSubtract(pPed->GetPosition(), pVehicle->GetPosition());
                const float fDistanceSquared = vDiff.MagnitudeSqr();
                if (fDistanceSquared < fMaxDistanceSquared)
                {
                    fMaxDistanceSquared = fDistanceSquared;
                    pClosestVehicle = pVehicle;
                }
            }
        }
    }
    if (pClosestVehicle)
    {
        m_iMinNextStealCarScanTime = CTimer::GetTimeInMilliseconds() + ms_iStealCarScanFreeTime;
        if (CGeneral::GetRandomNumberInRange(0.0f, 1.0f) < 0.2f)
        {
            CEventVehicleToSteal event(pClosestVehicle);
            pPed->GetPedIntelligence()->AddEvent(event, false);
        }
    }
}

const uint32 CTaskComplexWanderProstitute::ms_iPunterScanFreq = 2000;

CTaskComplexWanderProstitute::CTaskComplexWanderProstitute(const int iMoveState, const UINT8 iDir,
                                                           const bool bWanderSensibly)
    : CTaskComplexWanderStandard(iMoveState, iDir, bWanderSensibly),
      m_iTimeToNextScanForPunters(0)
{
}

CTask *CTaskComplexWanderProstitute::CreateFirstSubTask(CPed *pPed)
{
    return CTaskComplexWander::CreateFirstSubTask(pPed);
}

void CTaskComplexWanderProstitute::ScanForStuff(CPed *pPed)
{
    CTaskComplexWanderStandard::ScanForStuff(pPed);
    if (CTimer::GetTimeInMilliseconds() > m_iTimeToNextScanForPunters)
    {
        m_iTimeToNextScanForPunters = CTimer::GetTimeInMilliseconds() + ms_iPunterScanFreq;
        CPedIntelligence *pPedAI = pPed->GetPedIntelligence();
        int i;
        CEntity *pEntity;
        CPed *pNearbyPed;
        // no punters while a cop is about
        for (i = 0; i < CEntityScanner::MAX_NUM_ENTITIES; i++)
        {
            pEntity = pPedAI->GetNearbyPeds()[i];
            pNearbyPed = (CPed *)pEntity;
            if (pNearbyPed && pNearbyPed->GetPedType() == PEDTYPE_COP)
                return;
        }
        for (i = 0; i < CEntityScanner::MAX_NUM_ENTITIES; i++)
        {
            pEntity = pPedAI->GetNearbyPeds()[i];
            pNearbyPed = (CPed *)pEntity;
            if (pNearbyPed && pNearbyPed->GetPlayerData() && pNearbyPed->m_pMyVehicle &&
                pNearbyPed->GetPlayerData()->m_pLastProstituteShagged != pPed)
            {
                // the dearer the punter's car, the likelier (a sure thing from 50000 up)
                int32 iRand = CGeneral::GetRandomNumberInRange(0, PUNTER_CAR_VALUE_ALWAYS);
                if (pNearbyPed->m_pMyVehicle->pHandling->nMonetaryValue > (uint32)iRand)
                {
                    float fVelSqr = (pNearbyPed->m_pMyVehicle->GetMoveSpeed() * 50.0f).MagnitudeSqr();
                    if (fVelSqr < CTaskComplexProstituteSolicit::ms_fMaxSolicitSpeedSqr &&
                        CTaskComplexProstituteSolicit::IsTaskValid(pPed, pNearbyPed))
                    {
                        CEventAcquaintancePedRespect event(pNearbyPed);
                        event.SetResponseTaskType(CTaskTypes::TASK_COMPLEX_PROSTITUTE_SOLICIT);
                        pPedAI->AddEvent(event, false);
                    }
                }
            }
        }
    }
}

CTaskComplexGoToAttractor::CTaskComplexGoToAttractor(CPedAttractor *pAttractor, const CVector &vAttractPos,
                                                     const float fAttractHeading, const float fAttractTime,
                                                     const int iSlot, const int iMoveState)
    : CTaskComplex(),
      m_pAttractor(pAttractor),
      m_vAttractPos(vAttractPos),
      m_fAttractHeading(fAttractHeading),
      m_fAttractTime(fAttractTime),
      m_iSlot(iSlot),
      m_iMoveState(iMoveState)
{
}

CTaskComplexGoToAttractor::~CTaskComplexGoToAttractor()
{
}

bool CTaskComplexGoToAttractor::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    const bool b = m_pSubTask->MakeAbortable(pPed, iPriority, pEvent);
    return b;
}

CTask *CTaskComplexGoToAttractor::CreateNextSubTask(CPed *pPed)
{
    GetPedAttractorManager()->BroadcastArrival(pPed, m_pAttractor);
    if (pPed->m_nPedFlags.bUseAttractorInstantly)
    {
        if (m_pAttractor->GetHeadOfQueue() != pPed)
            pPed->m_nPedFlags.bUseAttractorInstantly = false;
    }
    return NULL;
}

// CTaskSimpleSlideToCoord's constructor (defined later in this file) is inlined here
CTask *CTaskComplexGoToAttractor::CreateFirstSubTask(CPed *pPed)
{
    // peds run to a shelter (it's raining)
    eMoveState moveState = (eMoveState)m_iMoveState;
    if (m_pAttractor->GetType() == QT_SHELTER)
        moveState = PEDMOVE_RUN;
    if (pPed->m_nPedFlags.bUseAttractorInstantly)
    {
        CPedPlacement::FindZCoorForPed(&m_vAttractPos);
        pPed->SetPosition(m_vAttractPos);
        pPed->SetDesiredHeading(m_fAttractHeading);
        pPed->SetCurrentHeading(m_fAttractHeading);
        return new CTaskSimpleStandStill(0, false, false, 8.0f);
    }
    CTaskComplexSequence *pSeq = new CTaskComplexSequence;
    pSeq->AddTask(new CTaskComplexGoToPointAndStandStill(
        moveState, m_vAttractPos, CTaskComplexGoToPointAndStandStill::ms_fTargetRadius,
        CTaskComplexGoToPointAndStandStill::ms_fSlowDownDistance, false, false));
    pSeq->AddTask(new CTaskSimpleSlideToCoord(m_vAttractPos, m_fAttractHeading, 0.5f));
    return pSeq;
}

CTask *CTaskComplexGoToAttractor::ControlSubTask(CPed *pPed)
{
    return m_pSubTask;
}

const float CTaskComplexGoToPointAnyMeans::ms_fTargetRadius = 0.5f;
const float CTaskComplexGoToPointAnyMeans::ms_fOnFootDistance = 50.0f;

CTaskComplexGoToPointAnyMeans::CTaskComplexGoToPointAnyMeans(const int iMoveState, const CVector &vTarget,
                                                             const float fTargetRadius, const int iDesiredCarModel)
    : CTaskComplex(),
      m_vTarget(vTarget),
      m_iMoveState(iMoveState),
      m_fTargetRadius(fTargetRadius),
      m_pTargetVehicle(NULL),
      m_iDesiredCarModel(iDesiredCarModel),
      m_forceMakeCarTimer()
{
}

CTaskComplexGoToPointAnyMeans::CTaskComplexGoToPointAnyMeans(const int iMoveState, const CVector &vTarget,
                                                             CVehicle *pTargetVehicle, const float fTargetRadius,
                                                             const int iDesiredCarModel)
    : CTaskComplex(),
      m_vTarget(vTarget),
      m_iMoveState(iMoveState),
      m_fTargetRadius(fTargetRadius),
      m_pTargetVehicle(pTargetVehicle),
      m_iDesiredCarModel(iDesiredCarModel),
      m_forceMakeCarTimer()
{
    if (m_pTargetVehicle)
        REGREF(m_pTargetVehicle, (CEntity **)&m_pTargetVehicle);
}

CTaskComplexGoToPointAnyMeans::~CTaskComplexGoToPointAnyMeans()
{
    if (m_pTargetVehicle)
        m_pTargetVehicle->CleanUpOldReference((CEntity **)&m_pTargetVehicle);
}

// The case order is the one that matches (52 of the 720 orders do): FOLLOW_NODE_ROUTE first, as the line table has
// one simple case before ENTER_CAR's test (5409), and its block apart from GO_TO_POINT_AND_STAND_STILL's, so the first
// branch folding (which merges a whole-block tail only into its layout neighbour or the fall-through into the call)
// leaves them apart and the if-converter finds no triangle at the 0x387/0x38a compares; the rest follow the task
// chain (enter, drive, leave, go to point) with CREATE_CAR last. The sunk call is CREATE_CAR's first one (the
// original's 5430), so the original has more lines (comments?) round that case than this layout.
CTask *CTaskComplexGoToPointAnyMeans::CreateNextSubTask(CPed *pPed)
{
    CTask *pNextSubTask = NULL;
    switch (m_pSubTask->GetTaskType())
    {
    case CTaskTypes::TASK_COMPLEX_FOLLOW_NODE_ROUTE:
        pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
        break;
    case CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER:
        if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle)
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_CAR_DRIVE_TO_POINT, pPed);
        else
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_FOLLOW_NODE_ROUTE, pPed);
        break;
    case CTaskTypes::TASK_COMPLEX_CAR_DRIVE_TO_POINT:
        pNextSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_LEAVE_CAR, pPed);
        break;
    case CTaskTypes::TASK_COMPLEX_LEAVE_CAR:
        pNextSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_GO_TO_POINT_AND_STAND_STILL, pPed);
        break;
    case CTaskTypes::TASK_COMPLEX_GO_TO_POINT_AND_STAND_STILL:
        pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
        break;
    case CTaskTypes::TASK_SIMPLE_CREATE_CAR_AND_GET_IN:
        if (pPed->m_nPedFlags.bInVehicle)
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_CAR_DRIVE_TO_POINT, pPed);
        else
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_FOLLOW_NODE_ROUTE, pPed);
        break;
    }
    return pNextSubTask;
}

// a target vehicle: drive it there (getting in first); else drive the car the ped is driving, or walk
CTask *CTaskComplexGoToPointAnyMeans::CreateFirstSubTask(CPed *pPed)
{
    if (m_pTargetVehicle)
    {
        if (pPed->m_pMyVehicle)
        {
            if (pPed->m_nPedFlags.bInVehicle)
                return CreateSubTask(CTaskTypes::TASK_COMPLEX_CAR_DRIVE_TO_POINT, pPed);
            else
                return CreateSubTask(CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER, pPed);
        }
        else
            return CreateSubTask(CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER, pPed);
    }
    else if (pPed->m_pMyVehicle && pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle->IsDriver(pPed))
        return CreateSubTask(CTaskTypes::TASK_COMPLEX_CAR_DRIVE_TO_POINT, pPed);
    else
        return CreateSubTask(CTaskTypes::TASK_COMPLEX_FOLLOW_NODE_ROUTE, pPed);
}

CTask *CTaskComplexGoToPointAnyMeans::ControlSubTask(CPed *pPed)
{
    CTask *pReturnTask = m_pSubTask;
    if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_FOLLOW_NODE_ROUTE)
    {
        // a ped told to use a car model gets one made for it after 3 seconds on foot
        if (m_iDesiredCarModel != -1 && !m_forceMakeCarTimer.IsSet())
            m_forceMakeCarTimer.Set(CTimer::GetTimeInMilliseconds(), 3000);
        if (m_forceMakeCarTimer.IsOutOfTime())
        {
            pReturnTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CREATE_CAR_AND_GET_IN, pPed);
            m_forceMakeCarTimer.Set(CTimer::GetTimeInMilliseconds(), 3000);
        }
        else
        {
            // too far to walk: steal the nearest car
            CVector vDiff;
            vDiff.FromSubtract(pPed->GetPosition(), m_vTarget);
            const float fDistSqr = vDiff.MagnitudeSqr();
            if (fDistSqr > ms_fOnFootDistance * ms_fOnFootDistance)
            {
                CVehicle *pNearestVehicle = pPed->GetPedIntelligence()->GetClosestVehicleInRange();
                if (pNearestVehicle && pNearestVehicle != m_pTargetVehicle &&
                    CCarEnterExit::IsVehicleStealable(*pNearestVehicle, *pPed))
                {
                    m_pTargetVehicle = pNearestVehicle;
                    pReturnTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER, pPed);
                    REGREF(m_pTargetVehicle, (CEntity **)&m_pTargetVehicle);
                }
            }
        }
    }
    return pReturnTask;
}

// Inlines CTaskComplexFollowNodeRoute's and CTaskComplexGoToPointAndStandStill's constructors (defined in this file)
CTask *CTaskComplexGoToPointAnyMeans::CreateSubTask(const int iTaskType, CPed *pPed) const
{
    CTask *pSubTask = NULL;
    switch (iTaskType)
    {
    case CTaskTypes::TASK_COMPLEX_CAR_DRIVE_TO_POINT:
        pSubTask = new CTaskComplexDriveToPoint(m_pTargetVehicle, m_vTarget, -1.0f, 0, -1, -1.0f, 0);
        break;
    case CTaskTypes::TASK_COMPLEX_FOLLOW_NODE_ROUTE:
        pSubTask = new CTaskComplexFollowNodeRoute(
            m_iMoveState, m_vTarget, m_fTargetRadius, CTaskComplexFollowNodeRoute::ms_fSlowDownDistance,
            CTaskComplexFollowNodeRoute::ms_fFollowNodeThresholdHeightChange, false, -1, true);
        break;
    case CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER:
        pSubTask = new CTaskComplexEnterCarAsDriver(m_pTargetVehicle);
        break;
    case CTaskTypes::TASK_COMPLEX_LEAVE_CAR:
        pSubTask = new CTaskComplexLeaveCar(pPed->m_pMyVehicle, 0, 0, true, false);
        break;
    case CTaskTypes::TASK_SIMPLE_CREATE_CAR_AND_GET_IN:
        pSubTask = new CTaskSimpleCreateCarAndGetIn(pPed->GetPosition(), m_iDesiredCarModel);
        break;
    case CTaskTypes::TASK_COMPLEX_GO_TO_POINT_AND_STAND_STILL:
        pSubTask = new CTaskComplexGoToPointAndStandStill(m_iMoveState, m_vTarget, m_fTargetRadius,
                                                          CTaskComplexGoToPointAndStandStill::ms_fSlowDownDistance,
                                                          false, false);
        break;
    }
    return pSubTask;
}

CTaskComplexTurnToFaceEntityOrCoord::CTaskComplexTurnToFaceEntityOrCoord(CEntity *pEntity,
                                                                         const float fHeadingChangeRateFrac,
                                                                         const float fHeadingTolerance)
    : CTaskComplex(),
      m_pEntity(pEntity),
      m_bFacingEntity(true)
{
    if (m_pEntity)
        REGREF(m_pEntity, &m_pEntity);
    m_fHeadingChangeRateFrac = fHeadingChangeRateFrac;
    m_fHeadingTolerance = fHeadingTolerance;
}

CTaskComplexTurnToFaceEntityOrCoord::CTaskComplexTurnToFaceEntityOrCoord(const CVector &vTarget,
                                                                         const float fHeadingChangeRateFrac,
                                                                         const float fHeadingTolerance)
    : CTaskComplex(),
      m_pEntity(NULL),
      m_bFacingEntity(false),
      m_vTarget(vTarget),
      m_fHeadingChangeRateFrac(fHeadingChangeRateFrac),
      m_fHeadingTolerance(fHeadingTolerance)
{
}

CTaskComplexTurnToFaceEntityOrCoord::~CTaskComplexTurnToFaceEntityOrCoord()
{
    if (m_pEntity)
        m_pEntity->CleanUpOldReference(&m_pEntity);
}

CTask *CTaskComplexTurnToFaceEntityOrCoord::CreateNextSubTask(CPed *pPed)
{
    return NULL;
}

CTask *CTaskComplexTurnToFaceEntityOrCoord::CreateFirstSubTask(CPed *pPed)
{
    if (m_bFacingEntity && !m_pEntity)
        return NULL;
    const float fTargetHeading = ComputeTargetHeading(pPed);
    return new CTaskSimpleAchieveHeading(fTargetHeading, m_fHeadingChangeRateFrac, m_fHeadingTolerance);
}

CTask *CTaskComplexTurnToFaceEntityOrCoord::ControlSubTask(CPed *pPed)
{
    if (m_bFacingEntity)
    {
        if (m_pEntity)
        {
            const float fTargetHeading = ComputeTargetHeading(pPed);
            ((CTaskSimpleAchieveHeading *)m_pSubTask)
                ->SetHeading(fTargetHeading, m_fHeadingChangeRateFrac, m_fHeadingTolerance, false);
        }
        else
        {
            // the entity is gone: stop turning
            ((CTaskSimpleAchieveHeading *)m_pSubTask)
                ->SetHeading(pPed->GetCurrentHeading(), m_fHeadingChangeRateFrac, m_fHeadingTolerance, false);
        }
    }
    return m_pSubTask;
}

float CTaskComplexTurnToFaceEntityOrCoord::ComputeTargetHeading(CPed *pPed) const
{
    CVector vTarget;
    if (m_bFacingEntity)
        vTarget = m_pEntity->GetPosition();
    else
        vTarget = m_vTarget;

    CVector vDir;
    vDir.FromSubtract(vTarget, pPed->GetPosition());
    vDir.Normalise();
    const float fTargetHeading = CGeneral::GetRadianAngleBetweenPoints(vDir.x, vDir.y, 0.0f, 0.0f);
    return fTargetHeading;
}

const float CTaskComplexFollowPatrolRoute::ms_fTargetRadius = 0.5f;
const float CTaskComplexFollowPatrolRoute::ms_fSlowDownDistance = 5.0f;
CPatrolRoute CTaskComplexFollowPatrolRoute::ms_patrolRoute;

CTaskComplexFollowPatrolRoute::CTaskComplexFollowPatrolRoute(const int iMoveState, const CPatrolRoute &route,
                                                             const int iMode, const float fTargetRadius,
                                                             const float fSlowDownDistance)
    : m_iMode(iMode),
      m_iMoveState(iMoveState),
      m_bIsAborting(false)
{
    m_pRoute = new CPatrolRoute;
    SetRoute(route, fTargetRadius, fSlowDownDistance, true);
}

CTaskComplexFollowPatrolRoute::~CTaskComplexFollowPatrolRoute()
{
    if (m_pRoute)
        delete m_pRoute;
}

bool CTaskComplexFollowPatrolRoute::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    if (ABORT_PRIORITY_LEISURE == iPriority)
        m_pRoute->Clear();

    m_PedPositionWhenAborted = pPed->GetPosition();

    m_bIsAborting = m_pSubTask->MakeAbortable(pPed, iPriority, pEvent);
    return m_bIsAborting;
}

void CTaskComplexFollowPatrolRoute::SetRoute(const CPatrolRoute &route, const float fTargetRadius,
                                             const float fSlowDownDistance, const bool bForce)
{
    if (bForce || *m_pRoute != route || m_fTargetRadius != fTargetRadius || m_fSlowDownDistance != fSlowDownDistance)
    {
        *m_pRoute = route;
        m_fTargetRadius = fTargetRadius;
        m_fSlowDownDistance = fSlowDownDistance;
        m_iProgress = 0;
        m_iRouteTraversals = 0;
        m_bNewRoute = true;
    }
}

int CTaskComplexFollowPatrolRoute::GetSubTaskType()
{
    int iSubTaskType = CTaskTypes::TASK_NONE;
    if (0 == m_pRoute->GetSize())
    {
        iSubTaskType = CTaskTypes::TASK_FINISHED;
    }
    else if (m_iProgress + 1 < m_pRoute->GetSize())
    {
        iSubTaskType = CTaskTypes::TASK_SIMPLE_GO_TO_POINT;
    }
    else if (m_iProgress + 1 == m_pRoute->GetSize())
    {
        iSubTaskType = CTaskTypes::TASK_COMPLEX_GO_TO_POINT_AND_STAND_STILL;
    }
    else if (m_iProgress == m_pRoute->GetSize())
    {
        m_iRouteTraversals++;
        // m_iMode: CTaskComplexFollowPointRoute's TICKET_* modes (the same four behaviours as its GetSubTaskType)
        switch (m_iMode)
        {
        case CTaskComplexFollowPointRoute::TICKET_SINGLE:
            iSubTaskType = CTaskTypes::TASK_FINISHED;
            break;
        case CTaskComplexFollowPointRoute::TICKET_RETURN:
            if (1 == m_iRouteTraversals)
            {
                m_pRoute->Reverse();
                m_iProgress = 0;
                iSubTaskType = GetSubTaskType();
            }
            else
            {
                iSubTaskType = CTaskTypes::TASK_FINISHED;
            }
            break;
        case CTaskComplexFollowPointRoute::TICKET_SEASON:
            m_pRoute->Reverse();
            m_iProgress = 0;
            iSubTaskType = GetSubTaskType();
            break;
        case CTaskComplexFollowPointRoute::TICKET_LOOP:
            m_iProgress = 0;
            iSubTaskType = GetSubTaskType();
            break;
        }
    }
    return iSubTaskType;
}

CTask *CTaskComplexFollowPatrolRoute::CreateSubTask(const int iTaskType)
{
    CTask *p = NULL;
    switch (iTaskType)
    {
    case CTaskTypes::TASK_SIMPLE_NAMED_ANIM:
    {
        const CAnimNameDescriptor &d = m_pRoute->GetAnim(m_iProgress);
        Int32 flags = ABA_FLAG_ISFINISHAUTOREMOVE | ABA_FLAG_ISPARTIAL | ABA_FLAG_CANEXTRACTVELOCITY;
        p = new CTaskSimpleRunNamedAnim(d.GetName(), d.GetGroupName(), flags, 4.0f, -1, false, false, false, false);
        break;
    }
    case CTaskTypes::TASK_SIMPLE_GO_TO_POINT:
        p = new CTaskSimpleGoToPoint(m_iMoveState, m_pRoute->Get(m_iProgress), m_fTargetRadius, false, false);
        break;
    case CTaskTypes::TASK_COMPLEX_GO_TO_POINT_AND_STAND_STILL:
    {
        // no slowing down at the last point when the route goes on from it (back, or round again)
        float fSlowDownDistance = m_fSlowDownDistance;
        switch (m_iMode)
        {
        case CTaskComplexFollowPointRoute::TICKET_SINGLE:
            break;
        case CTaskComplexFollowPointRoute::TICKET_RETURN:
            if (0 == m_iRouteTraversals)
                fSlowDownDistance = 0.0f;
            break;
        case CTaskComplexFollowPointRoute::TICKET_SEASON:
            fSlowDownDistance = 0.0f;
            break;
        case CTaskComplexFollowPointRoute::TICKET_LOOP:
            fSlowDownDistance = 0.0f;
            break;
        }
        p = new CTaskComplexGoToPointAndStandStill(m_iMoveState, m_pRoute->Get(m_iProgress), m_fTargetRadius,
                                                   fSlowDownDistance, false, false);
        break;
    }
    case CTaskTypes::TASK_COMPLEX_FOLLOW_NODE_ROUTE:
        if (m_pRoute->GetSize() != 0)
        {
            if (m_iProgress == m_pRoute->GetSize())
                m_iProgress--;
            CVector pos = m_pRoute->Get(m_iProgress);
            p = new CTaskComplexFollowNodeRoute(m_iMoveState, pos, 0.5f, 3.0f, 2.0f, false, -1, true);
        }
        else
            p = NULL;
        break;
    case CTaskTypes::TASK_NONE:
        p = new CTaskSimpleNone();
        break;
    case CTaskTypes::TASK_FINISHED:
        p = NULL;
        break;
    }
    return p;
}

CTask *CTaskComplexFollowPatrolRoute::CreateNextSubTask(CPed *pPed)
{
    if (CTaskTypes::TASK_COMPLEX_FOLLOW_NODE_ROUTE == m_pSubTask->GetTaskType())
    {
        const int iSubTaskType = GetSubTaskType();
        return CreateSubTask(iSubTaskType);
    }
    else if (CTaskTypes::TASK_NONE == m_pSubTask->GetTaskType())
    {
        return CreateSubTask(CTaskTypes::TASK_FINISHED);
    }
    else if (CTaskTypes::TASK_SIMPLE_NAMED_ANIM == m_pSubTask->GetTaskType() ||
             m_pRoute->GetAnim(m_iProgress).IsEmpty())
    {
        m_iProgress++;
        const int iSubTaskType = GetSubTaskType();
        return CreateSubTask(iSubTaskType);
    }
    else
    {
        const int iSubTaskType = CTaskTypes::TASK_SIMPLE_NAMED_ANIM;
        return CreateSubTask(iSubTaskType);
    }
}

// i0 is i % N (as in CTaskComplexFollowPointRoute::CreateFirstSubTask): indvars replaces it by i after the first
// loop's rotation, so Get(i0)'s y and z GEPs become the counter's newest uses, which the register choice round the
// loop depends on (with i0 = i, rotation reverses the counter's uses and leaves i + 1 newest). The DWARF's block
// round the locals (6400-6467) and the `for` at column 3 put everything after the empty-route test in an else.
CTask *CTaskComplexFollowPatrolRoute::CreateFirstSubTask(CPed *pPed)
{
    m_bNewRoute = false;

    if (0 == m_pRoute->GetSize())
        return CreateSubTask(CTaskTypes::TASK_NONE);
    else
    {
        int iBestProgress = -1;
        float fMinDist = FLT_MAX;
        int i;
        const CVector &vPos = pPed->GetPosition();
        const int N = m_pRoute->GetSize();
        for (i = 0; i < N; i++)
        {
            const int i0 = i % N;
            const int i1 = (i + 1) % N;
            const CVector &v0 = m_pRoute->Get(i0);
            const CVector &v1 = m_pRoute->Get(i1);
            CVector w;
            w.FromSubtract(v1, v0);
            const float l = w.Magnitude();
            w.Normalise();
            CVector vDiff;
            vDiff.FromSubtract(vPos, v0);
            const float t = DotProduct(vDiff, w);
            if (t > 0.0f && t < l)
            {
                CVector p = w;
                p *= t;
                p += v0;
                vDiff.FromSubtract(vPos, p);
                const float f2 = vDiff.MagnitudeSqr();
                if (f2 < fMinDist * fMinDist)
                {
                    fMinDist = f2;
                    iBestProgress = i1;
                }
            }
        }

        if (-1 == iBestProgress)
        {
            fMinDist = FLT_MAX;
            for (i = 0; i < N; i++)
            {
                CVector vDiff;
                vDiff.FromSubtract(vPos, m_pRoute->Get(i));
                const float f2 = vDiff.MagnitudeSqr();
                if (f2 < fMinDist * fMinDist)
                {
                    fMinDist = f2;
                    iBestProgress = i;
                }
            }
        }

        m_iProgress = iBestProgress;

        if (m_bIsAborting)
        {
            m_bIsAborting = false;
            return CreateSubTask(CTaskTypes::TASK_COMPLEX_FOLLOW_NODE_ROUTE);
        }
        else
        {
            // the original clears the flag before the test: the store was hoisted from both branches (it carries the
            // test's line)
            m_bIsAborting = false;
            const int iSubTaskType = GetSubTaskType();
            return CreateSubTask(iSubTaskType);
        }
    }
}

CTask *CTaskComplexFollowPatrolRoute::ControlSubTask(CPed *pPed)
{
    if (m_bNewRoute || m_bIsAborting)
    {
        m_iProgress = 0;
        return CreateFirstSubTask(pPed);
    }
    return m_pSubTask;
}

CTaskComplexGotoDoorAndOpen::CTaskComplexGotoDoorAndOpen(CObject *pDoor)
    : m_pDoor(pDoor),
      m_bDoor(true),
      m_bOpenedDoor(false),
      m_bDoorWasLocked(false),
      m_bPlayerControlDisabled(false)
{
    if (m_pDoor)
        REGREF(m_pDoor, (CEntity **)&m_pDoor);
}

CTaskComplexGotoDoorAndOpen::CTaskComplexGotoDoorAndOpen(const CVector &target1, const CVector &target2)
    : m_pDoor(NULL),
      m_target1(target1),
      m_target2(target2),
      m_bDoor(false),
      m_bOpenedDoor(false),
      m_bPlayerControlDisabled(false)
{
}

CTaskComplexGotoDoorAndOpen::~CTaskComplexGotoDoorAndOpen()
{
    if (m_pDoor)
        m_pDoor->CleanUpOldReference((CEntity **)&m_pDoor);
}

bool CTaskComplexGotoDoorAndOpen::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    if (ABORT_PRIORITY_IMMEDIATE == iPriority)
        return m_pSubTask->MakeAbortable(pPed, iPriority, pEvent);
    return false;
}

CTask *CTaskComplexGotoDoorAndOpen::Clone() const
{
    if (m_bDoor)
        return new CTaskComplexGotoDoorAndOpen(m_pDoor);
    else
        return new CTaskComplexGotoDoorAndOpen(m_target1, m_target2);
}

CTask *CTaskComplexGotoDoorAndOpen::CreateFirstSubTask(CPed *pPed)
{
    if (pPed->IsPlayer())
    {
        CPad::GetPad(0)->DisableControlsPedCode();
        m_bPlayerControlDisabled = true;
    }

    CEventAreaCodes event(pPed);
    GetEventGlobalGroup()->Add(event, false);

    m_timer.Set(CTimer::GetTimeInMilliseconds(), 1000);

    if (m_pDoor)
    {
        CVector posn = m_pDoor->GetPosition();
        CVector right = m_pDoor->GetMatrix().GetRight();
        CVector forward = m_pDoor->GetMatrix().GetForward();
        bool bGoingIn = DotProduct(forward, posn - pPed->GetPosition()) > 0.0f;
        CVector vec = posn;
        vec += right * 0.75f;
        if (bGoingIn)
        {
            m_target1 = vec + forward * -0.5f;
            m_target2 = vec + forward * 2.0f;
        }
        else
        {
            m_target1 = vec - forward * -0.5f;
            m_target2 = vec - forward * 2.0f;
        }

        if (m_pDoor->m_nPhysicalFlags.bInfiniteMassFixed)
        {
            m_bDoorWasLocked = true;
            m_pDoor->m_nPhysicalFlags.bInfiniteMassFixed = false;
            m_pDoor->m_nPhysicalFlags.bInfiniteMass = false;
        }

        CAnimBlendAssociation *pSprint = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_STD_RUNFAST);
        if (pSprint)
            CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, pPed->m_motionAnimGroup, ANIM_STD_WALK, 1000.0f);

        CTask *p = new CTaskSimpleGoToPoint(PEDMOVE_WALK, m_target1, 0.35f, false, false);
        return p;
    }
    else if (!m_bDoor)
    {
        m_bOpenedDoor = true;
        CTask *p = new CTaskSimpleGoToPoint(PEDMOVE_WALK, m_target2, 0.5f, false, false);
        return p;
    }
    return NULL;
}

CTask *CTaskComplexGotoDoorAndOpen::CreateNextSubTask(CPed *pPed)
{
    CTask *pTask = NULL;
    if (CTaskTypes::TASK_SIMPLE_GO_TO_POINT == m_pSubTask->GetTaskType())
    {
        if (m_bOpenedDoor)
        {
            // through the door: done (the player's controls stay off for this frame)
            if (pPed->IsPlayer())
                CPad::GetPad(0)->DisableControlsPedCode();
        }
        else
        {
            // at the door: push it open (the open-door animation as a partial one) and walk through
            if (!pPed->GetPedIntelligence()->GetTaskSecondaryPartialAnim())
                pPed->GetPedIntelligence()->AddTaskSecondaryPartialAnim(
                    new CTaskSimpleRunAnim(ANIM_STD_PED, ANIM_STD_OPENDOOR, 8.0f, false));
            pTask = new CTaskSimpleGoToPoint(PEDMOVE_WALK, m_target2, 0.2f, false, false);
            m_bOpenedDoor = true;
        }
    }
    return pTask;
}

CTask *CTaskComplexGotoDoorAndOpen::ControlSubTask(CPed *pPed)
{
    if (m_timer.IsOutOfTime() || (!m_pDoor && m_bDoor))
    {
        if (m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL))
        {
            if (pPed->IsPlayer())
                CPad::GetPad(0)->DisableControlsPedCode();
            return NULL;
        }
    }
    return m_pSubTask;
}

CTask *CTaskComplexUseEntryExit::CreateFirstSubTask(CPed *pPed)
{
    CVector eeCentre;
    m_pEE->rect.GetCentre(eeCentre.x, eeCentre.y);
    eeCentre.z = m_pEE->pz;
    CTask *p = new CTaskSimpleGoToPoint(PEDMOVE_RUN, eeCentre, 0.5f, false, false);
    return p;
}

CTask *CTaskComplexUseEntryExit::CreateNextSubTask(CPed *pPed)
{
    if (!m_bUsingEntryExit)
    {
        m_bUsingEntryExit = true;
        m_pSpawnEE = m_pEE->pLink ? m_pEE->pLink : m_pEE;
        CEntity *pDoor = CEntryExitManager::FindNearestDoor(*m_pEE, 10.0f);
        if (pDoor)
            return new CTaskComplexGotoDoorAndOpen((CObject *)pDoor);
        UseEntryExit(pPed);
    }
    else
    {
        // UseEntryExit is called in both branches in the original too (#724): the two calls are inlined separately and
        // the Control Flow Optimizer (BranchFolding) tail-merges the copies, leaving this one (the DWARF's single
        // inlined copy is at line 6758, eleven lines below the return, at function scope). One call after the if
        // can't give the original's code: GVN's PRE turns the inlined body's loads of this+0xc and this+0x10 into
        // phis and the function comes out 252 bytes (236)
        UseEntryExit(pPed);
    }
    return NULL;
}

CTask *CTaskComplexUseEntryExit::ControlSubTask(CPed *pPed)
{
    return m_pSubTask;
}

bool CTaskComplexUseEntryExit::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    if (ABORT_PRIORITY_IMMEDIATE == iPriority)
        return m_pSubTask->MakeAbortable(pPed, iPriority, pEvent);
    return false;
}

void CTaskComplexUseEntryExit::UseEntryExit(CPed *pPed)
{
    CVector spawn(m_pSpawnEE->spawnx, m_pSpawnEE->spawny, m_pSpawnEE->spawnz);
    pPed->SetAreaCode(m_pSpawnEE->areacode);
    pPed->m_pLastEntryExit = m_pEE;
    pPed->Teleport(spawn, false);
    pPed->m_fDesiredHeading = pPed->m_fCurrentHeading = m_pSpawnEE->spawnrot * PI / 180.0f;
    CWorld::Remove(pPed);
    pPed->m_nFlags.bIsStaticWaitingForCollision = true;
    CWorld::Add(pPed);
}

const float CTaskSimpleSlideToCoord::ms_fPosAccuracy = 0.05f;
const float CTaskSimpleSlideToCoord::ms_fHeadingAccuracy = 0.1f;

CTaskSimpleSlideToCoord::CTaskSimpleSlideToCoord(const CVector &vPos, const float fHeading, const float fSpeed)
    : m_vPos(vPos),
      m_fHeading(fHeading),
      m_fSpeed(fSpeed),
      m_bFirstTime(true),
      m_bRunningAnim(false)
{
}

CTaskSimpleSlideToCoord::CTaskSimpleSlideToCoord(const CVector &vPos, const float fHeading, const float fSpeed,
                                                 const char *pAnimName, const char *pAnimGroupName, const int32 flags,
                                                 const float fBlendDelta, const bool bRunInSequence, const int iTime)
    : CTaskSimpleRunNamedAnim(pAnimName, pAnimGroupName, flags, fBlendDelta, iTime, false, bRunInSequence, false,
                              false),
      m_vPos(vPos),
      m_fHeading(fHeading),
      m_fSpeed(fSpeed),
      m_bFirstTime(true),
      m_bRunningAnim(true),
      m_iTimer(-1)
{
}

CTaskSimpleSlideToCoord::~CTaskSimpleSlideToCoord()
{
}

bool CTaskSimpleSlideToCoord::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    // the DWARF's b (a constant false: the call is a tail call, so its result never lands in b)
    bool b = false;
    if (m_bRunningAnim)
    {
        b = CTaskSimpleAnim::MakeAbortable(pPed, iPriority, pEvent);
        return b;
    }
    // no animation running: the slide can stop at once
    return true;
}

// The slide moves the ped through its extracted velocity (in the ped's own frame) towards m_vPos while it turns to
// m_fHeading; it gives up 2 seconds after starting without an animation, or half a second after the animation ends
bool CTaskSimpleSlideToCoord::ProcessPed(CPed *pPed)
{
    bool bFinishedAnim = true;
    if (m_bRunningAnim)
        bFinishedAnim = CTaskSimpleRunNamedAnim::ProcessPed(pPed);

    if (m_iTimer == -1)
    {
        if (!m_bRunningAnim)
            m_iTimer = CTimer::GetTimeInMilliseconds() + 2000;
        else if (bFinishedAnim)
            m_iTimer = CTimer::GetTimeInMilliseconds() + 500;
    }

    if (m_bFirstTime)
    {
        CTaskSimpleStandStill taskStandStill(CTaskSimpleStandStill::ms_iStandStillTime, false, false, 8.0f);
        taskStandStill.ProcessPed(pPed);
        if (pPed->IsPlayer())
            pPed->GetPedIntelligence()->GetTaskDefault()->MakeAbortable(pPed, ABORT_PRIORITY_IMMEDIATE, NULL);
        pPed->SetDesiredHeading(m_fHeading);
        m_bFirstTime = false;
    }

    CVector vDiff;
    vDiff.FromSubtract(pPed->GetPosition(), m_vPos);
    vDiff.z = 0.0f;
    const float f2 = vDiff.MagnitudeSqr();
    if (f2 < ms_fPosAccuracy * ms_fPosAccuracy)
    {
        pPed->m_extractedVelocity.x = 0.0f;
        pPed->m_extractedVelocity.y = 0.0f;
    }
    else
    {
        CVector w;
        w.FromSubtract(m_vPos, pPed->GetPosition());
        w *= m_fSpeed;
        const float wy = DotProduct(w, pPed->GetMatrix().GetForward());
        const float wx = DotProduct(w, pPed->GetMatrix().GetRight());
        pPed->m_extractedVelocity.x = wx;
        pPed->m_extractedVelocity.y = wy;
    }

    if ((UInt32)m_iTimer < CTimer::GetTimeInMilliseconds())
        return true;

    if (f2 < ms_fPosAccuracy * ms_fPosAccuracy && bFinishedAnim)
    {
        float fHeadingDiff = pPed->GetCurrentHeading() - pPed->GetDesireadHeading();
        fHeadingDiff = CGeneral::LimitRadianAngle(fHeadingDiff);
        if (CMaths::Abs(fHeadingDiff) < ms_fHeadingAccuracy)
            return true;
    }

    return false;
}

CTaskComplexInvestigateDisturbance::CTaskComplexInvestigateDisturbance(const CVector &vTargetPos,
                                                                       CEntity *pSourceEntity)
    : m_vTargetPos(vTargetPos),
      m_pSourceEntity(pSourceEntity)
{
    if (m_pSourceEntity)
        REGREF(m_pSourceEntity, &m_pSourceEntity);
}

CTaskComplexInvestigateDisturbance::~CTaskComplexInvestigateDisturbance()
{
    if (m_pSourceEntity)
        m_pSourceEntity->CleanUpOldReference(&m_pSourceEntity);
}

bool CTaskComplexInvestigateDisturbance::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    if (m_pSubTask)
        return m_pSubTask->MakeAbortable(pPed, iPriority, pEvent);
    return true;
}

// turn to face the disturbance, go to it (seeking the entity that made it, if any), look round, scratch the head
CTask *CTaskComplexInvestigateDisturbance::CreateNextSubTask(CPed *pPed)
{
    CTask *p = NULL;
    switch (m_pSubTask->GetTaskType())
    {
    case CTaskTypes::TASK_COMPLEX_GO_TO_POINT_AND_STAND_STILL:
    case CTaskTypes::TASK_COMPLEX_SEEK_ENTITY:
        p = new CTaskSimpleRunAnim(pPed->m_motionAnimGroup, ANIM_STD_ROADCROSS, 4.0f, false);
        break;
    case CTaskTypes::TASK_SIMPLE_ANIM:
        pPed->Say(CONTEXT_GLOBAL_STEALTH_NOTHING_THERE, 0, 1.0f, false, false, false);
        p = new CTaskSimpleScratchHead();
        break;
    case CTaskTypes::TASK_SIMPLE_SCRATCH_HEAD:
        p = NULL;
        break;
    case CTaskTypes::TASK_COMPLEX_TURN_TO_FACE_ENTITY:
        if (m_pSourceEntity)
        {
            p = new CTaskComplexSeekEntity<CEntitySeekPosCalculatorFixedPos>(m_pSourceEntity, 50000, 1000, 0.5f, 2.0f,
                                                                             2.0f, true, true);
            CEntitySeekPosCalculatorFixedPos seekPosCalculator(m_vTargetPos);
            ((CTaskComplexSeekEntity<CEntitySeekPosCalculatorFixedPos> *)p)
                ->SetEntitySeekPosCalculator(seekPosCalculator);
        }
        else
        {
            p = new CTaskComplexGoToPointAndStandStill(PEDMOVE_WALK, m_vTargetPos, 0.5f, 2.0f, false, false);
        }
        break;
    default:
        p = NULL;
        break;
    }
    return p;
}

CTask *CTaskComplexInvestigateDisturbance::CreateFirstSubTask(CPed *pPed)
{
    CEvent *pCurrentEvent = pPed->GetPedIntelligence()->GetCurrentEvent();
    if (pCurrentEvent)
    {
        if (pCurrentEvent->GetEventType() == CEventTypes::EVENT_SOUND_QUIET)
        {
            if (CGeneral::GetRandomNumberInRange(0.0f, 1.0f) < 0.2f)
                pPed->Say(CONTEXT_GLOBAL_STEALTH_ALERT_GENERIC, 0, 1.0f, false, false, false);
            else
                pPed->Say(CONTEXT_GLOBAL_STEALTH_ALERT_SOUND, 0, 1.0f, false, false, false);
        }
        else if (pCurrentEvent->GetEventType() == CEventTypes::EVENT_ACQUAINTANCE_PED_HATE_BADLY_LIT)
        {
            if (CGeneral::GetRandomNumberInRange(0.0f, 1.0f) < 0.2f)
                pPed->Say(CONTEXT_GLOBAL_STEALTH_ALERT_GENERIC, 0, 1.0f, false, false, false);
            else
                pPed->Say(CONTEXT_GLOBAL_STEALTH_ALERT_SIGHT, 0, 1.0f, false, false, false);
        }
    }

    CVector vecToTarget = m_vTargetPos - pPed->GetPosition();
    vecToTarget.Normalise();
    // more than 45 degrees off the ped's heading: look at it; else crouch for 5 seconds
    if (DotProduct(vecToTarget, pPed->GetMatrix().GetForward()) < 0.707f)
        g_ikChainMan.LookAt("TaskInvDisturb", pPed, NULL, 5000, -1, (RwV3d *)&m_vTargetPos, false, IK_LOOK_AT_SPEED,
                            IK_LOOK_AT_BLEND_TIME, IK_LOOK_AT_PRIORITY, false);
    else
        pPed->GetPedIntelligence()->SetTaskDuckSecondary(5000);

    CTask *pSubTask;
    if (m_pSourceEntity)
        pSubTask = new CTaskComplexTurnToFaceEntityOrCoord(m_pSourceEntity, 3.0f, 0.2f);
    else
        pSubTask = new CTaskComplexTurnToFaceEntityOrCoord(m_vTargetPos, 3.0f, 0.2f);
    return pSubTask;
}

CTask *CTaskComplexInvestigateDisturbance::ControlSubTask(CPed *pPed)
{
    return m_pSubTask;
}

// CTaskComplexFollowNodeRouteShooting (the original's lines 7079-7110) comes last in the unit

int CTaskComplexFollowNodeRouteShooting::ms_iShootTime = 6000;
int CTaskComplexFollowNodeRouteShooting::ms_iShootRecoverTime = 1500;

CTask *CTaskComplexFollowNodeRouteShooting::CreateNextSubTask(CPed *pPed)
{
    CTask *pNextSubTask = CTaskComplexFollowNodeRoute::CreateNextSubTask(pPed);
    if (!pNextSubTask)
    {
        // the route is done: stop shooting
        CTask *p = pPed->GetPedIntelligence()->GetTaskSecondaryAttack();
        if (p && p->GetTaskType() == CTaskTypes::TASK_SIMPLE_USE_GUN)
        {
            CTaskSimpleUseGun *pTaskUseGun = (CTaskSimpleUseGun *)p;
            pTaskUseGun->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL);
        }
    }
    return pNextSubTask;
}

CTask *CTaskComplexFollowNodeRouteShooting::CreateFirstSubTask(CPed *pPed)
{
    m_gunTimer.Set(CTimer::GetTimeInMilliseconds(), -1);
    return CTaskComplexFollowNodeRoute::CreateFirstSubTask(pPed);
}

CTask *CTaskComplexFollowNodeRouteShooting::ControlSubTask(CPed *pPed)
{
    if (m_pTargetPed)
    {
        // shoot at the target in bursts: fire for ms_iShootTime, then rest for ms_iShootRecoverTime
        CTask *p = pPed->GetPedIntelligence()->GetTaskSecondaryAttack();
        if (!p)
        {
            if (m_gunTimer.IsOutOfTime())
            {
                CWeaponInfo *pWeaponInfo =
                    CWeaponInfo::GetWeaponInfo(pPed->GetWeapon()->GetWeaponType(), pPed->GetWeaponSkill());
                if (pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_AIMWITHARM))
                {
                    m_gunTimer.Set(CTimer::GetTimeInMilliseconds(), ms_iShootTime);
                    pPed->GetPedIntelligence()->AddTaskSecondaryAttack(
                        new CTaskSimpleUseGun(m_pTargetPed, CVector(0.0f, 0.0f, 0.0f), GCOMMAND_FIREBURST, 3, false));
                }
            }
        }
        else if (p->GetTaskType() == CTaskTypes::TASK_SIMPLE_USE_GUN)
        {
            CTaskSimpleUseGun *pTaskUseGun = (CTaskSimpleUseGun *)p;
            if (m_gunTimer.IsOutOfTime())
            {
                if (pTaskUseGun->GetCurrentCommand() == GCOMMAND_FIREBURST)
                {
                    m_gunTimer.Set(CTimer::GetTimeInMilliseconds(), ms_iShootRecoverTime);
                    pTaskUseGun->ControlGun(pPed, m_pTargetPed, GCOMMAND_END_LEISURE);
                }
            }
            else
                pTaskUseGun->ControlGun(pPed, m_pTargetPed, GCOMMAND_FIREBURST);
        }
    }
    return CTaskComplexFollowNodeRoute::ControlSubTask(pPed);
}
