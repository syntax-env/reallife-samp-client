// Every function matches. CTaskSimpleClimb::ScanToGrabSectorList has no gotos: the line table's column-7 branches
// (3278, 3288, 3289, 3294, 3299) are `&&`s starting the continuation lines of one `if` (3277-3300) whose else (at
// seven tabs) holds the 3363 switch; SimplifyCFG turns its `!=` chains into switches and folds them into the else's
// switch (cases 16, 4, 10, 0, 1, 6, 12, 18 go straight to the restore or the return). The restores are written
// `GetIsTypeVehicle() && nNoOfSpheres > -1` (3267/3371/3379: the && at column 39/40/37), nNumCols starts at 0 (its
// location list) and the edge test's matrix takes the col point's position (a GOT load of m_aTempColPts, not
// vecTargetPos).
// CTaskSimpleClimb::ProcessPed's vehicle test after the abort is `m_pClimbEnt && m_pClimbEnt->GetIsTypeVehicle()`
// (2498): the redundant null test makes jump threading split the block before GVN, so the type load's address is a
// phi GVN can't translate and the original's reload stays. Its offsets switch follows the original's two pointer
// tables in .data.rel.ro (hanging while grabbing or pulling up, at the edge while standing up or vaulting).
// CTaskSimpleJetPack::ProcessThrust: `vecPreThrustSpeed = pPed->GetMoveSpeed()`, line 4024 as
// `(pPed->GetMoveSpeed() - m_vecOldSpeed) + (pPed->GetMoveSpeed() - vecPreThrustSpeed)` (m_vecOldSpeed at column 50)
// and `m_vecOldSpeed = pPed->GetMoveSpeed()` (so the late copy reads through GetMoveSpeed's GEP, rematerialised at
// Physical.h:169), `fThrustLimit = 1.0f` then an if (its location list starts at 1.0), and the fChange clamps test
// `GetWasStanding()` (a getter call at the first InstCombine keeps the || chain's polarity, giving the original's
// `it ne; vmovne`).
// CTaskSimpleInAir::ProcessPed matched from the line table's columns: vecStart and vecEnd are built from
// `pPed->GetMatrix().tx/ty/tz` (1081:47 and 1082:89 are the `tx`/`tz` members after `= CVector(`), the jump branch's
// GetAssociation fallback and the BlendAnimation test are sibling ifs (1111, 1114 at three tabs, so a fading glide
// anim is blended again), the last branch is `else { if(!m_pAnim) ...; if(...) ... }` (1136, 1139), the ground test is
// `if(!bHitGround) {abseil test} else {landing test}` (1186-1209), `if(pParent==NULL || ...)` (1251:20) and `else
// if(m_fEdgeHeading < -1000.0f && pParent)` (1259:38: a `!pParent` there gets CSE'd with the 1251 test into a flag),
// and the climb-grab force is `0.008f * 0.35f` (the pool word 0x3b378035; a 0.0028f literal is one ulp lower).
// ProcessThrust's drag is `dragDv = 1.0f - ...Magnitude()` (4056) and `SetMoveSpeed(v * CMaths::Pow(dragDv, ts))`
// (4057: the DWARF's Pow inline line).
// CTaskSimpleJetPack::ProcessControlInput matched from the line table and the DWARF's inlines: vec2DStickVector is
// divided by 128 with `v = v / 128.0f` at the start of the keyboard and the plain branches (3780, 3820), the camera
// front is flipped with `*= -1.0f`, the second keyboard block is `if (GetBrake) -1; else if (GetAccelerate ||
// y != 0) 1; else 0` and its strafe decay is an if after the hover block (3866, not an else), the ABS tests are the
// macro (`cmp #0; rsblt`, not abs's `cmp #-1; rsble`) nested in a `Fwd != 0 || !standing` test (3909-3913), and the
// blend ratio is raised with `+= maxAccel` or set (3933, 3935).
// CTaskSimpleClimb::ProcessPed's logic from the line table: the finished test (2627) only runs when the position
// changed this frame (`bDoThePositionChange &&`, the original's `cmp r10, #1` before it), the anim switch's cases are
// in line order (pull-up/stand-up, vault-over, idle, grab, default), the grab case calls StartAnim in both branches,
// fDiff is reused for the move speed's magnitude (its location list), the finished block sets bWasStanding in both
// branches and uses SetMoveSpeed in the else (2643), the end uses SetOrientation (2746).
// CTaskSimpleFall::ProcessFall matched: the speed-up test is an else-if of the 0.8 test (line 456, column 11), which
// has no return and tests `!pFallingAnim` first (its && at column 20, 0.8f first in the product at column 70).
// CTaskComplexInAirAndLand::CreateNextSubTask matched with the move blend ratio test before `pPad` in the condition
// (the other spellings swap the compare's registers) and m_fFallVel read directly (898: the load's column, no inline).
// CTaskComplexStuckInAir::ControlSubTask matched with the stand-still case's logic from the line table's columns
// (`if(` without a space: the IsPedStuckInAir test at 4415 is the then-branch, the player-pad block at 4420 inside
// it, and SetIsStanding/bIsInTheAir/the anim blend-out loop (4441-4450) after the pad block, so they run whenever the
// ped is stuck, not only on a jump; GetRwObject for the clump).
// CTaskSimpleJump::StartLaunchAnim matched with the RUN and WALK fallbacks as two ifs at function depth (2022, 2024:
// the second if's branch is at column 5); Launch with fJumpUpForce initialised to the ped force and raised in an if
// (2078-2079), and the ground-physical arm written `-fMinJumpSpeed * Sin(...) + ground.x` so both arms start with
// the sinf call that SimplifyCFG hoists above the m_pGroundPhysical test.
// CTaskComplexFallToDeath::CalcFall matched with the DWARF's block locals: testpt1/testpt2 and bClearAtChestHeight
// (lines 1793-1799), then testpt3/testpt4 and bClearAtShinHeight (1807-1816) in a nested block, `testpt4 +=` on its
// own line (1810).
// Shapes read off the DWARF (locals' decl lines, inlined call lines, line table): CTaskSimpleFall::ProcessPed tests
// m_bIsFinished first and returns from its block; CTaskSimpleLand::ProcessPed clears m_pAnim only when it played the
// move anims; CTaskSimpleJetPack's constructor zeroes the thrust and leg fields in its body with chained assignments.
// Unconfirmed: in CTaskSimpleClimb::StartAnim the two change flags are stored in one order in the grab/pull-up cases
// and the other in the rest (the stores have no line; either split matches, a uniform order doesn't).
// CTaskComplexFallToDeath::CreateFirstSubTask's knocked-back test is the range check its `&&` column gives (an
// original bug, see there).
// fHorz and fVert in CTaskSimpleClimb::ProcessPed aren't DWARF locals (the original reads two pointer tables).
// The CreateTask functions are header inlines emitted elsewhere. The functions are defined in the DWARF's line order
// (CTaskComplexFallAndStayDown::CreateNextSubTask calls CreateSubTask, which moves it up in .text).
#include "TaskJumpFall.h"
#include "TaskBasic.h"
#include "TaskCollisionResponse.h"
#include "TaskFlee.h"
#include "../Animation/AnimBlendAssociation.h"
#include "../Animation/AnimBlendClumpData.h"
#include "../Animation/AnimManager.h"
#include "../Animation/RpAnimBlend.h"
#include "../Audio/PC/GameAudioEvents.h"
#include "../Audio/PC/GlobalSpeechContexts.h"
#include "../Clothes/clothes.h"
#include "../Core/player.h"
#include "../Collision/ColModel.h"
#include "../Collision/ColPoint.h"
#include "../Collision/Collision.h"
#include "../Core/Camera.h"
#include "../Core/General.h"
#include "../Core/Pad.h"
#include "../Core/Stats.h"
#include "../Core/Timer.h"
#include "../Task/TaskManager.h"
#include "../Weapons/Weapon.h"
#include "TaskPlayer.h"
#include "../FrontEnd/HID.h"
#include "../Core/PtrList.h"
#include "../Core/Sector.h"
#include "../ModelInfo/ClumpModelInfo.h"
#include "../Effects/fxManager.h"
#include "../../RWMBR/SDK/include/mbr/rtquat.h"
#include "../Peds/PedIK.h"
#include "../Renderer/Streaming.h"
#include "../Control/pickups.h"
#include "../../RWMBR/SDK/plugin/hanim/rphanim.h"
#include "../Renderer/Shadows.h"
#include "../Core/localisation.h"
#include "../Core/SurfaceTable.h"
#include "../Control/gamelogic.h"
#include "../Control/cheat.h"
#include "../Core/World.h"
#include "../Core/Game.h"
#include "../Effects/fxSystem.h"
#include "../FrontEnd/WidgetHelpText.h"
#include "../RwStuff/VisibilityPlugins.h"
#include "../RwStuff/handy.h"
#include "../Event/EventGroup.h"
#include "../Event/EventTypes.h"
#include "../Event/Events.h"
#include "../Maths/Maths.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/PedModelInfo.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Peds/Ped.h"
#include "../Peds/PedGroup.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/PlayerPed.h"
#include "../Peds/pedplacement.h"
#include "../Vehicles/Vehicle.h"
#include "../Weapons/WeaponInfo.h"
#include "../Core/ModelIds.h"

// names ours, not the original's (unconfirmed)
#define FALL_DOWN_TIME_FOREVER 99999999  // a CTaskSimpleFall that waits on the ground until it's aborted
#define FALL_PLAYER_PAUSE_MAX_MS 500  // how long a controllable player stays down after a fall
#define COLLAPSE_NOISE_RANGE 60.0f  // the quiet sound event the player makes collapsing after a fall,
#define COLLAPSE_NOISE_RANGE_BALACLAVA 75.0f  // wearing a balaclava,
#define LAND_NOISE_RANGE 55.0f  // landing on their feet
#define LAND_NOISE_RANGE_BALACLAVA 70.0f  // and the same wearing a balaclava
#define CLIMB_HEADING_NO_ROOM (-9999.9f)  // a grab heading saying there's no room to stand up at the edge,
#define CLIMB_HEADING_NO_ROOM_BELOW (-1000.0f)  // as headings below this tell CTaskSimpleInAir
#define CLIMB_GET_TO_POS_TIMEOUT_MS 1000  // a climb that can't reach its hold in this long is given up,
#define CLIMB_IDLE_GET_TO_POS_TIMEOUT_MS 500  // and sooner while hanging idle
#define VAULT_FALL_UNKNOWN 20  // m_nFallAfterVault (tenths of a metre) when no ground is found below
#define VAULT_DROP_MIN_FALL 8  // a fall after the vault longer than this drops instead of standing

#define DEGTORAD(x) ((x) * PI / 180.0f)
#define RADTODEG(x) ((x) * 180.0f / PI)

bool IsVehiclePointerValid(CVehicle *pVeh);

static CColPoint aTempPedColPts[32];

CTaskSimpleGetUp::CTaskSimpleGetUp()
    : CTaskSimple(),
      m_bHasPedGotUp(false),
      m_bIsFinished(false),
      m_pAnim(NULL)
{
}

CTaskSimpleGetUp::~CTaskSimpleGetUp()
{
    if (m_pAnim)
        m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
}

bool CTaskSimpleGetUp::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    switch (iPriority)
    {
    case ABORT_PRIORITY_IMMEDIATE:
        if (m_pAnim)
            m_pAnim->SetBlendDelta(-1000.0f);
        pPed->m_nPedFlags.bStuckUnderCar = false;
        return true;
    case ABORT_PRIORITY_URGENT:
    {
        bool bInvalidDamage = false;
        bool bKillDamage = false;
        if (pEvent && pEvent->GetEventType() == CEventTypes::EVENT_DAMAGE)
        {
            if (((const CEventDamage *)pEvent)->HasKilledPed() && ((const CEventDamage *)pEvent)->m_bWitnessedFirstHand)
                bKillDamage = true;
            else if (CTimer::GetTimeInMilliseconds() - ((const CEventDamage *)pEvent)->GetDamageTime() >
                     3.0f * CTimer::GetTimeElapsedInMilliseconds())
                bInvalidDamage = true;
        }
        else if (pEvent && pEvent->GetEventPriority() < E_PRIORITY_IN_AIR)
            return false;

        if (!bInvalidDamage && m_pAnim)
        {
            m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
            m_pAnim = NULL;
            m_bHasPedGotUp = true;
            m_bIsFinished = true;
            pPed->m_nPedFlags.bStuckUnderCar = false;
            return true;
        }
        if (m_bHasPedGotUp)
        {
            pPed->m_nPedFlags.bStuckUnderCar = false;
            return true;
        }
        else if (bKillDamage)
        {
            pPed->m_nPedFlags.bStuckUnderCar = false;
            return true;
        }
        return false;
    }
    }
    return false;
}

bool CTaskSimpleGetUp::ProcessPed(CPed *pPed)
{
    pPed->m_ik.SetFlag(PEDIK_SLOPE_PITCH);
    if (m_bIsFinished)
        return true;

    if (!m_pAnim)
        StartAnim(pPed);

    if (m_pAnim)
        pPed->m_nPedFlags.bStuckUnderCar = false;

    if (!m_pAnim || m_pAnim->GetCurrentTime() < m_pAnim->GetTotalTime() * 0.75f)
        pPed->m_nPedFlags.bFallenDown = true;
    return false;
}

bool CTaskSimpleGetUp::StartAnim(CPed *pPed)
{
    CVehicle *pOffendingVehicle = (CVehicle *)CPedPlacement::IsPositionClearOfCars(pPed);

    bool bStuckUnderCar = false;
    if (pOffendingVehicle && pOffendingVehicle->GetBaseVehicleType() != VEHICLE_TYPE_BIKE &&
        pOffendingVehicle->GetVehicleType() != VEHICLE_TYPE_QUADBIKE && pOffendingVehicle != pPed->m_pAttachToEntity &&
        pOffendingVehicle != pPed->m_pGroundPhysical)
        bStuckUnderCar = true;
    else if (pPed->m_pNOCollisionVehicle && pPed->m_pNOCollisionVehicle->GetIsTypeVehicle() &&
             ((CVehicle *)pPed->m_pNOCollisionVehicle)->GetBaseVehicleType() != VEHICLE_TYPE_BIKE &&
             ((CVehicle *)pPed->m_pNOCollisionVehicle)->GetVehicleType() != VEHICLE_TYPE_QUADBIKE &&
             IsVehiclePointerValid((CVehicle *)pPed->m_pNOCollisionVehicle))
    {
        if (((CTimer::m_FrameCounter + pPed->RandomSeed + 5) & 7) == 0)
        {
            if (CCollision::ProcessColModels(pPed->GetMatrix(), CModelInfo::GetColModel(pPed->m_nModelIndex),
                                             pPed->m_pNOCollisionVehicle->GetMatrix(),
                                             CModelInfo::GetColModel(pPed->m_pNOCollisionVehicle->GetModelIndex()),
                                             aTempPedColPts, NULL, NULL, false) > 0)
                bStuckUnderCar = true;
        }
        else
            bStuckUnderCar = true;
    }

    if (bStuckUnderCar)
    {
        pPed->m_nPedFlags.bStuckUnderCar = true;
        float fDamage = 0.0f;
        if (!pPed->IsPlayer())
        {
            if (CPad::GetPad(0)->DisablePlayerControls)
                fDamage = 1000.0f;
        }
        else
            fDamage = CTimer::GetTimeStep();
        if (fDamage > 0.0f)
        {
            CPedDamageResponseCalculator damageResponseCalculator(pOffendingVehicle, fDamage, WEAPONTYPE_RUNOVERBYCAR,
                                                                  PED_SPHERE_CHEST, false);
            CEventDamage event(pOffendingVehicle, CTimer::GetTimeInMilliseconds(), WEAPONTYPE_RUNOVERBYCAR,
                               PED_SPHERE_CHEST, 0, false, pPed->m_nPedFlags.bInVehicle);
            if (event.AffectsPed(pPed))
                damageResponseCalculator.ComputeDamageResponse(pPed, event.GetDamageResponseData(), true);
            else
                event.GetDamageResponseData().SetDamageCalculated();
            pPed->GetPedIntelligence()->AddEvent(event, false);
        }
        return false;
    }
    else
    {
        // Line 218's store is two tabs in (column 31), in an else block: the anim branch below then starts a block of
        // its own, so the first SimplifyCFG sinks the two BlendAnimation calls (the clump load after the select on
        // arm64) instead of hoisting the load.
        pPed->m_pNOCollisionVehicle = NULL;
    }

    CAnimBlendAssociation *pFallAnim =
        RpAnimBlendClumpGetFirstAssociation((RpClump *)pPed->m_pRwObject, ABA_FLAG_USER4);
    if (pFallAnim)
        m_pAnim =
            CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_GET_UP_FRONT, 1000.0f);
    else
        m_pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_GET_UP, 1000.0f);
    m_pAnim->SetFinishCallback(FinishAnimGetUpCB, this);
    pPed->SetPedState(PED_IDLE);
    return true;
}

void CTaskSimpleGetUp::FinishAnimGetUpCB(CAnimBlendAssociation *pAnim, void *pData)
{
    CTaskSimpleGetUp *p = (CTaskSimpleGetUp *)pData;
    p->m_bIsFinished = true;
    p->m_pAnim->SetBlendDelta(-1000.0f);
    p->m_pAnim = NULL;
    p->m_bHasPedGotUp = true;
}

CTaskComplexGetUpAndStandStill::CTaskComplexGetUpAndStandStill()
    : CTaskComplex()
{
}

CTaskComplexGetUpAndStandStill::~CTaskComplexGetUpAndStandStill()
{
}

CTask *CTaskComplexGetUpAndStandStill::CreateSubTask(const int iSubTaskType)
{
    CTask *pSubTask = NULL;
    switch (iSubTaskType)
    {
    case CTaskTypes::TASK_SIMPLE_GET_UP:
        pSubTask = new CTaskSimpleGetUp();
        break;
    case CTaskTypes::TASK_SIMPLE_STAND_STILL:
        pSubTask = new CTaskSimpleStandStill(0, false, false, 8.0f);
        break;
    case CTaskTypes::TASK_FINISHED:
        pSubTask = NULL;
        break;
    }
    return pSubTask;
}

CTask *CTaskComplexGetUpAndStandStill::CreateNextSubTask(CPed *pPed)
{
    CTask *pNextSubTask = NULL;
    switch (m_pSubTask->GetTaskType())
    {
    case CTaskTypes::TASK_SIMPLE_GET_UP:
    {
        CTaskSimpleGetUp *p = (CTaskSimpleGetUp *)m_pSubTask;
        if (p->HasPedGotUp())
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_STAND_STILL);
        else
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED);
        break;
    }
    case CTaskTypes::TASK_SIMPLE_STAND_STILL:
        pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED);
        break;
    }
    return pNextSubTask;
}

CTask *CTaskComplexGetUpAndStandStill::CreateFirstSubTask(CPed *pPed)
{
    return CreateSubTask(CTaskTypes::TASK_SIMPLE_GET_UP);
}

CTask *CTaskComplexGetUpAndStandStill::ControlSubTask(CPed *pPed)
{
    return m_pSubTask;
}

const float CTaskSimpleFall::ms_fFallingLoopStart = 0.0f;
const float CTaskSimpleFall::ms_fFallingLoopEnd = 0.667f;

CTaskSimpleFall::CTaskSimpleFall(const AnimationId animID, const AssocGroupId animGroup, uint32 nPauseLength)
    : CTaskSimple(),
      m_bIsFinished(false),
      m_animID(animID),
      m_animGroup(animGroup),
      m_pAnim(NULL),
      m_nPauseLength(nPauseLength),
      m_nPauseCountdown(nPauseLength)
{
}

CTaskSimpleFall::~CTaskSimpleFall()
{
    if (m_pAnim)
        m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
}

bool CTaskSimpleFall::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    CAnimBlendAssociation *pFallingAnim =
        RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_STD_FALL_ONFRONT);
    if (!pFallingAnim)
        pFallingAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_STD_FALL_ONBACK);

    if (iPriority == ABORT_PRIORITY_IMMEDIATE)
    {
        CAnimBlendAssociation *pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPed->GetRwObject(), m_animID);
        if (pAnim)
            pAnim->SetBlendDelta(-1000.0f);
        if (pFallingAnim)
            pFallingAnim->SetBlendDelta(-1000.0f);

        m_bIsFinished = true;
        m_nPauseCountdown = 0;
        return true;
    }
    else if (iPriority == ABORT_PRIORITY_URGENT && pEvent &&
             ((pEvent->GetEventType() == CEventTypes::EVENT_DAMAGE && pPed->m_nHealth < 1.0f) ||
              pEvent->GetEventType() == CEventTypes::EVENT_IN_WATER ||
              pEvent->GetEventPriority() == E_PRIORITY_SCRIPT_COMMAND_SP ||
              pEvent->GetEventType() == CEventTypes::EVENT_STUCK_IN_AIR))
    {
        float fBlendOutDelta = -2.0f;
        if (pEvent->GetEventType() == CEventTypes::EVENT_IN_WATER ||
            pEvent->GetEventType() == CEventTypes::EVENT_STUCK_IN_AIR)
            fBlendOutDelta = -8.0f;

        if (pFallingAnim)
            pFallingAnim->SetBlendDelta(fBlendOutDelta);

        if (m_pAnim)
        {
            m_pAnim->SetBlendDelta(fBlendOutDelta);
            m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
        }
        m_pAnim = NULL;
        m_bIsFinished = true;
        m_nPauseCountdown = 0;
        return true;
    }
    return false;
}

bool CTaskSimpleFall::ProcessPed(CPed *pPed)
{
    pPed->m_ik.SetFlag(PEDIK_SLOPE_PITCH);
    pPed->m_nPedFlags.bFallenDown = true;
    if (m_bIsFinished && (pPed->m_nPedFlags.bIsStanding || pPed->m_nPedFlags.bIsDrowning))
    {
        if (m_nPauseCountdown > CTimer::GetTimeElapsedInMilliseconds())
            m_nPauseCountdown -= CTimer::GetTimeElapsedInMilliseconds();
        else
        {
            m_nPauseCountdown = 0;
            return true;
        }

        if (m_nPauseCountdown > FALL_PLAYER_PAUSE_MAX_MS && pPed->IsPlayer() && !pPed->m_nPedFlags.bIsBeingArrested &&
            pPed->GetPedState() != PED_ARRESTED && ((CPlayerPed *)pPed)->GetPadFromPlayer() &&
            !((CPlayerPed *)pPed)->GetPadFromPlayer()->DisablePlayerControls)
            m_nPauseCountdown = FALL_PLAYER_PAUSE_MAX_MS - CTimer::GetTimeElapsedInMilliseconds();
        return false;
    }

    if (!m_pAnim && !m_bIsFinished)
        StartAnim(pPed);

    ProcessFall(pPed);
    return false;
}

void CTaskSimpleFall::ProcessFall(CPed *pPed)
{
    if (pPed->IsPlayer() && (pPed->m_nPedFlags.bKnockedUpIntoAir || pPed->m_nPedFlags.bKnockedOffBike) &&
        !pPed->GetIsStanding())
    {
        CAnimBlendAssociation *pFallAnim, *pFallingAnim;
        pFallAnim = RpAnimBlendClumpGetFirstAssociation((RpClump *)pPed->m_pRwObject, ABA_FLAG_ISPARTIAL);
        if (pFallAnim &&
            (pFallAnim->GetAnimId() == ANIM_STD_FALL_ONBACK || pFallAnim->GetAnimId() == ANIM_STD_FALL_ONFRONT))
            pFallingAnim = pFallAnim;
        else
            pFallingAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_STD_FALL_ONBACK);
        if (!pFallingAnim)
            pFallingAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_STD_FALL_ONFRONT);

        // The line table: `!pFallingAnim` first (its && at column 20), 0.8f first in the product (column 70), and the
        // speed-up test an else-if of this one (line 456, column 11), with no return in this block
        if (!pFallingAnim && pFallAnim && pFallAnim->GetCurrentTime() > 0.8f * pFallAnim->GetTotalTime())
        {
            if (pFallAnim->IsFlagSet(ABA_FLAG_USER4))
                CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_FALL_ONFRONT, 8.0f);
            else
                CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_FALL_ONBACK, 8.0f);
        }
        else if (pFallingAnim && pFallingAnim->GetBlendAmount() > 0.3f && pFallingAnim->GetBlendDelta() >= 0.0f &&
                 pFallingAnim->GetCurrentTime() > ms_fFallingLoopEnd &&
                 pFallingAnim->GetCurrentTime() - pFallingAnim->GetTimeStep() <= ms_fFallingLoopEnd)
        {
            // loop the falling anim's tumble until the ped lands
            pFallingAnim->SetCurrentTime(ms_fFallingLoopStart);
            pFallingAnim->SetFlag(ABA_FLAG_ISPLAYING);
        }
    }
    // Line 464: the knocked flags first (columns 11, 47 and 50 are `((pPed`, `||` and its second operand), then the
    // standing getters, which keeps the two standing tests as separate branches on arm64 (not `(flags & 3) == 1`)
    else if ((pPed->m_nPedFlags.bKnockedUpIntoAir || pPed->m_nPedFlags.bKnockedOffBike) && pPed->GetIsStanding() &&
             !pPed->GetWasStanding())
    {
        CAnimBlendAssociation *pAnim;
        if ((pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_STD_FALL_ONBACK)) ||
            (pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_STD_FALL_ONFRONT)))
        {
            pPed->m_nPedFlags.bKnockedUpIntoAir = false;
            pAnim->SetSpeed(3.0f);
        }
        else
        {
            pAnim = RpAnimBlendClumpGetFirstAssociation((RpClump *)pPed->m_pRwObject, ABA_FLAG_ISPARTIAL);
            if (pAnim && !pAnim->IsFlagSet(ABA_FLAG_ISPLAYING))
                pPed->m_nPedFlags.bKnockedUpIntoAir = false;
        }
    }
}

bool CTaskSimpleFall::StartAnim(CPed *pPed)
{
    if (pPed->m_pAttachToEntity)
        return false;

    if (m_animID == ANIM_STD_NUM)
    {
        m_pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_STD_BIKE_FALLOFF);
        if (!m_pAnim)
            m_pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_STD_BIKE_FALLBACK);

        if (m_pAnim)
            m_pAnim->SetFinishCallback(FinishAnimFallCB, this);
    }
    else
    {
        m_pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, m_animID);
        if (m_pAnim)
        {
            m_pAnim->SetCurrentTime(0.0f);
            m_pAnim->SetBlendAmount(0.0f);
            m_pAnim->SetBlendDelta(8.0f);
            m_pAnim->SetFlag(ABA_FLAG_ISPLAYING | ABA_FLAG_ISBLENDAUTOREMOVE);
            m_pAnim->ClearFlag(ABA_FLAG_ISFINISHAUTOREMOVE);
            m_pAnim->SetFinishCallback(FinishAnimFallCB, this);
        }
        else
        {
            m_pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, m_animGroup, m_animID, 8.0f);
            m_pAnim->SetFlag(ABA_FLAG_ISBLENDAUTOREMOVE);
            m_pAnim->ClearFlag(ABA_FLAG_ISFINISHAUTOREMOVE);
            m_pAnim->SetFinishCallback(FinishAnimFallCB, this);

            if (m_animID == ANIM_STD_BIKE_FALLBACK)
                m_pAnim->SetCurrentTime(0.4f);
        }
    }
    return true;
}

void CTaskSimpleFall::FinishAnimFallCB(CAnimBlendAssociation *pAnim, void *pData)
{
    CTaskSimpleFall *p = (CTaskSimpleFall *)pData;
    p->m_pAnim = NULL;
    p->m_bIsFinished = true;
}

CTaskComplexFallAndGetUp::CTaskComplexFallAndGetUp(const AnimationId animID, const AssocGroupId animGroup,
                                                   const int iDownTime)
    : CTaskComplex(),
      m_animID(animID),
      m_animGroup(animGroup),
      m_iDownTime(iDownTime)
{
}

CTaskComplexFallAndGetUp::CTaskComplexFallAndGetUp(const int iDir, const int iDownTime)
    : CTaskComplex(),
      m_iDownTime(iDownTime)
{
    switch (iDir)
    {
    case 0:
        m_animID = ANIM_STD_HIGHIMPACT_FRONT;
        break;
    case 1:
        m_animID = ANIM_STD_HIGHIMPACT_LEFT;
        break;
    case 2:
        m_animID = ANIM_STD_HIGHIMPACT_BACK;
        break;
    case 3:
        m_animID = ANIM_STD_HIGHIMPACT_RIGHT;
        break;
    }
    m_animGroup = ANIM_STD_PED;
}

CTaskComplexFallAndGetUp::~CTaskComplexFallAndGetUp()
{
}

void CTaskComplexFallAndGetUp::SetDownTime(const int iDownTime)
{
    m_iDownTime = iDownTime;

    if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_FALL)
    {
        CTaskSimpleFall *pTaskFall = (CTaskSimpleFall *)m_pSubTask;
        pTaskFall->SetDownTime(m_iDownTime);
    }
}

bool CTaskComplexFallAndGetUp::IsFalling() const
{
    return m_pSubTask && m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_FALL;
}

bool CTaskComplexFallAndGetUp::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    if (iPriority == ABORT_PRIORITY_IMMEDIATE)
        return m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_IMMEDIATE, pEvent);

    if (pPed->GetPedState() == PED_ARRESTED || pPed->m_nPedFlags.bIsBeingArrested)
        return false;

    if (iPriority == ABORT_PRIORITY_URGENT)
        return m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, pEvent);
    else if (m_pSubTask->GetTaskType() != CTaskTypes::TASK_SIMPLE_FALL)
    {
        m_iDownTime = 0;
        m_pSubTask->MakeAbortable(pPed, iPriority, pEvent);
    }
    return false;
}

CTask *CTaskComplexFallAndGetUp::CreateNextSubTask(CPed *pPed)
{
    CTask *pNextSubTask = NULL;
    switch (m_pSubTask->GetTaskType())
    {
    case CTaskTypes::TASK_SIMPLE_FALL:
        pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_GET_UP);
        break;
    case CTaskTypes::TASK_SIMPLE_GET_UP:
        pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED);
        break;
    }
    return pNextSubTask;
}

CTask *CTaskComplexFallAndGetUp::CreateFirstSubTask(CPed *pPed)
{
    return new CTaskSimpleFall(m_animID, m_animGroup, m_iDownTime);
}

CTask *CTaskComplexFallAndGetUp::ControlSubTask(CPed *pPed)
{
    return m_pSubTask;
}

CTask *CTaskComplexFallAndGetUp::CreateSubTask(const int iSubTaskType)
{
    CTask *pSubTask = NULL;
    switch (iSubTaskType)
    {
    case CTaskTypes::TASK_SIMPLE_FALL:
        pSubTask = new CTaskSimpleFall(m_animID, m_animGroup, m_iDownTime);
        break;
    case CTaskTypes::TASK_SIMPLE_GET_UP:
        pSubTask = new CTaskSimpleGetUp();
        break;
    case CTaskTypes::TASK_FINISHED:
        pSubTask = NULL;
        break;
    }
    return pSubTask;
}

CTaskComplexFallAndStayDown::CTaskComplexFallAndStayDown(const AnimationId animID, const AssocGroupId animGroup)
    : CTaskComplex(),
      m_animID(animID),
      m_animGroup(animGroup)
{
}

CTaskComplexFallAndStayDown::CTaskComplexFallAndStayDown(const int iDir)
    : CTaskComplex()
{
    switch (iDir)
    {
    case 0:
        m_animID = ANIM_STD_HIGHIMPACT_FRONT;
        break;
    case 1:
        m_animID = ANIM_STD_HIGHIMPACT_LEFT;
        break;
    case 2:
        m_animID = ANIM_STD_HIGHIMPACT_BACK;
        break;
    case 3:
        m_animID = ANIM_STD_HIGHIMPACT_RIGHT;
        break;
    }
    m_animGroup = ANIM_STD_PED;
}

CTaskComplexFallAndStayDown::~CTaskComplexFallAndStayDown()
{
}

bool CTaskComplexFallAndStayDown::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    switch (iPriority)
    {
    case ABORT_PRIORITY_IMMEDIATE:
        return m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_IMMEDIATE, pEvent);
    case ABORT_PRIORITY_URGENT:
    {
        bool bAbort = false;
        if (m_pSubTask->GetTaskType() != CTaskTypes::TASK_SIMPLE_FALL)
            bAbort = m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, pEvent);
        return bAbort;
    }
    default:
        if (m_pSubTask->GetTaskType() != CTaskTypes::TASK_SIMPLE_FALL)
            m_pSubTask->MakeAbortable(pPed, iPriority, pEvent);
        return false;
    }
}

CTask *CTaskComplexFallAndStayDown::CreateNextSubTask(CPed *pPed)
{
    CTask *pNextSubTask = NULL;
    switch (m_pSubTask->GetTaskType())
    {
    case CTaskTypes::TASK_SIMPLE_FALL:
        // a direct call: the original emits CreateSubTask before CreateFirstSubTask
        pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED);
        break;
    }
    return pNextSubTask;
}

CTask *CTaskComplexFallAndStayDown::CreateFirstSubTask(CPed *pPed)
{
    return new CTaskSimpleFall(m_animID, m_animGroup, FALL_DOWN_TIME_FOREVER);
}

CTask *CTaskComplexFallAndStayDown::ControlSubTask(CPed *pPed)
{
    return m_pSubTask;
}

CTask *CTaskComplexFallAndStayDown::CreateSubTask(const int iSubTaskType)
{
    CTask *pSubTask = NULL;
    switch (iSubTaskType)
    {
    case CTaskTypes::TASK_SIMPLE_FALL:
        pSubTask = new CTaskSimpleFall(m_animID, m_animGroup, FALL_DOWN_TIME_FOREVER);
        break;
    }
    return pSubTask;
}

CTaskComplexInAirAndLand::CTaskComplexInAirAndLand(bool bIsJumping, bool bIsFallingToDeath)
    : CTaskComplex(),
      m_bIsJumping(bIsJumping),
      m_bIsFallingToDeath(bIsFallingToDeath),
      m_bDisableClimb(false)
{
}

CTaskComplexInAirAndLand::~CTaskComplexInAirAndLand()
{
}

CTask *CTaskComplexInAirAndLand::CreateFirstSubTask(CPed *pPed)
{
    return new CTaskSimpleInAir(m_bIsJumping, m_bIsFallingToDeath, false);
}

CTask *CTaskComplexInAirAndLand::CreateNextSubTask(CPed *pPed)
{
    CTask *pNextSubTask = NULL;
    switch (m_pSubTask->GetTaskType())
    {
    case CTaskTypes::TASK_SIMPLE_IN_AIR:
        if (m_bIsFallingToDeath)
        {
            CAnimBlendAssociation *anim = ((CTaskSimpleInAir *)m_pSubTask)->m_pAnim;
            if (anim)
            {
                anim->SetBlendDelta(-8.0f);
                anim->SetFlag(ABA_FLAG_ISBLENDAUTOREMOVE);
                anim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
                ((CTaskSimpleInAir *)m_pSubTask)->m_pAnim = NULL;
            }

            if (pPed->m_vecMoveSpeed.z < -0.1f)
                pNextSubTask = new CTaskSimpleLand(ANIM_STD_HIGHIMPACT_BACK);
            else
                pNextSubTask = new CTaskSimpleLand((AnimationId)-1);
        }
        else if (((CTaskSimpleInAir *)m_pSubTask)->m_pAnim &&
                 ((CTaskSimpleInAir *)m_pSubTask)->m_pAnim->GetAnimId() == ANIM_STD_FALL)
        {
            if (((CTaskSimpleInAir *)m_pSubTask)->m_fFallVel < -0.4f)
                pNextSubTask = new CTaskSimpleFall(ANIM_STD_HIGHIMPACT_BACK, ANIM_STD_PED, 700);
            else
                pNextSubTask = new CTaskSimpleLand(ANIM_STD_FALL_COLLAPSE);

            pPed->m_PedAudioEntity.AddAudioEvent(AUDIO_EVENT_PED_COLLAPSE_AFTER_FALL, 0.0f, 1.0f, NULL, 0, 0, 0);

            if (pPed->GetPlayerData())
            {
                float vol = COLLAPSE_NOISE_RANGE;
                if (pPed->GetPlayerData()->m_pClothes->GetIsWearingBalaclava())
                    vol = COLLAPSE_NOISE_RANGE_BALACLAVA;
                CEventSoundQuiet eventFootstepNoise(pPed, vol, -1, CVector(0.0f, 0.0f, 0.0f));
                GetEventGlobalGroup()->Add(eventFootstepNoise, false);
            }
        }
        else
        {
            if (pPed->IsPlayer())
            {
                CPad *pPad = ((CPlayerPed *)pPed)->GetPadFromPlayer();
                if (((CTaskSimpleInAir *)m_pSubTask)->m_pAnim &&
                    ((CTaskSimpleInAir *)m_pSubTask)->m_pAnim->GetAnimId() == ANIM_STD_IDLE_HBHB)
                    pNextSubTask = new CTaskSimpleLand(ANIM_STD_IDLE_TIRED);
                else if (pPed->GetPlayerData()->m_moveBlendRatio > 1.5f && pPad &&
                         (pPad->GetPedWalkLeftRight() || pPad->GetPedWalkUpDown()))
                    pNextSubTask = new CTaskSimpleLand(ANIM_STD_JUMP_LAND);
                else
                    pNextSubTask = new CTaskSimpleLand(ANIM_STD_FALL_LAND);
            }
            else
                pNextSubTask = new CTaskSimpleLand(ANIM_STD_FALL_LAND);

            pPed->m_PedAudioEntity.AddAudioEvent(AUDIO_EVENT_PED_LAND_ON_FEET_AFTER_FALL, 0.0f, 1.0f, NULL, 0, 0, 0);

            if (pPed->GetPlayerData())
            {
                float vol = LAND_NOISE_RANGE;
                if (pPed->GetPlayerData()->m_pClothes->GetIsWearingBalaclava())
                    vol = LAND_NOISE_RANGE_BALACLAVA;
                CEventSoundQuiet eventFootstepNoise(pPed, vol, -1, CVector(0.0f, 0.0f, 0.0f));
                GetEventGlobalGroup()->Add(eventFootstepNoise, false);
            }
        }
        break;
    case CTaskTypes::TASK_SIMPLE_FALL:
        pNextSubTask = new CTaskSimpleGetUp();
        break;
    }
    return pNextSubTask;
}

CTask *CTaskComplexInAirAndLand::ControlSubTask(CPed *pPed)
{
    CTask *pNewSubtask = m_pSubTask;

    if (!m_bIsFallingToDeath && pNewSubtask && pNewSubtask->GetTaskType() == CTaskTypes::TASK_SIMPLE_IN_AIR)
    {
        CTaskSimpleInAir *pTaskInAir = (CTaskSimpleInAir *)m_pSubTask;
        if (!m_bDisableClimb && pTaskInAir->HasPedFoundEdge())
        {
            // an edge below the stretch-grab height is pulled up onto straight away
            uint8 nHeight = CLIMB_GRAB;
            if (pTaskInAir->m_vecEdge.z - pPed->GetPosition().z < CTaskSimpleClimb::ms_fMinForStretchGrab - 0.3f)
                nHeight = CLIMB_PULLUP;

            pNewSubtask =
                new CTaskSimpleClimb(pTaskInAir->HasPedFoundEdge(), pTaskInAir->m_vecEdge, pTaskInAir->m_fEdgeHeading,
                                     pTaskInAir->m_nEdgeSurfaceType, nHeight, false);
        }
    }
    return pNewSubtask;
}

int CTaskSimpleInAir::ms_iNumStuckFallingFramesBeforeQuitting = 10;
float CTaskSimpleInAir::ms_fMaxStuckVelocity = -0.05f;

CTaskSimpleInAir::CTaskSimpleInAir(bool bIsJumping, bool bIsFallingToDeath, bool bTumbleWhilstFalling)
    : CTaskSimple(),
      m_pAnim(NULL),
      m_fFallVel(0.0f),
      m_bIsJumping(bIsJumping),
      m_bIsFallingToDeath(bIsFallingToDeath),
      m_bTumbleWhilstFalling(bTumbleWhilstFalling),
      m_iNumStuckFrames(0),
      m_pClimbEnt(NULL)
{
    m_FallScreamTimer.Set(CTimer::GetTimeInMilliseconds(), 500);
}

CTaskSimpleInAir::~CTaskSimpleInAir()
{
    if (m_pAnim)
        m_pAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);

    if (m_pClimbEnt)
        m_pClimbEnt->CleanUpOldReference(&m_pClimbEnt);
}

bool CTaskSimpleInAir::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    bool bAbort = false;
    switch (iPriority)
    {
    case ABORT_PRIORITY_IMMEDIATE:
        bAbort = true;
        break;
    case ABORT_PRIORITY_URGENT:
        if (pPed->m_nPedFlags.bIsDrowning)
            bAbort = true;
        else if (pEvent && ((pEvent->GetEventType() == CEventTypes::EVENT_SCRIPT_COMMAND &&
                             pEvent->GetEventPriority() == E_PRIORITY_SCRIPT_COMMAND_SP) ||
                            pEvent->GetEventType() == CEventTypes::EVENT_STUCK_IN_AIR))
            bAbort = true;
        break;
    }

    if (bAbort)
    {
        if (m_pAnim)
        {
            m_pAnim->SetBlendDelta(-8.0f);
            m_pAnim->SetFlag(ABA_FLAG_ISBLENDAUTOREMOVE);
            m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
            m_pAnim = NULL;
        }
        pPed->m_nPedFlags.bIsInTheAir = false;
    }
    return bAbort;
}

static TweakFloat IN_AIR_PUSH_FRAC = 0.5f;
static TweakFloat IN_AIR_FALLTODEATH_ANIMSTART_VEL = 0.0f;
static TweakFloat IN_AIR_PRETEND_GRAB_UP_FORCE = 0.35f;

bool CTaskSimpleInAir::ProcessPed(CPed *pPed)
{
    CVector vecStart = CVector(pPed->GetMatrix().tx, pPed->GetMatrix().ty, pPed->GetMatrix().tz);
    CVector vecEnd = CVector(pPed->GetMatrix().tx, pPed->GetMatrix().ty, pPed->GetMatrix().tz - 4.0f);
    CColPoint colPt;
    CEntity *pEntity;

    if (m_FallScreamTimer.IsSet() && m_FallScreamTimer.IsOutOfTime() && pPed->GetPedState() != PED_ABSEIL_FROM_HELI &&
        pPed->m_vecMoveSpeed.z * 50.0f <= -20.0f)
    {
        if (pPed->IsPlayer())
            pPed->Say(CONTEXT_GLOBAL_PAIN_CJ_HIGH_FALL, 0, 1.0f, false, false, false);
        else
            pPed->Say(CONTEXT_GLOBAL_PAIN_ON_FIRE, 0, 1.0f, false, false, false);
        m_FallScreamTimer.Unset();
    }

    if (!m_pAnim)
    {
        pPed->m_nPedFlags.bIsInTheAir = true;

        if (m_bIsJumping)
        {
            m_pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_STD_JUMP_GLIDE);
            if (!m_pAnim)
                m_pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_STD_CLIMB_GRAB);
            if (!m_pAnim || (m_pAnim->GetBlendAmount() < 1.0f && m_pAnim->GetBlendDelta() <= 0.0f))
                CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_JUMP_GLIDE, 4.0f);
        }
        else if (m_bIsFallingToDeath)
        {
            if (pPed->m_vecMoveSpeed.z <= IN_AIR_FALLTODEATH_ANIMSTART_VEL)
            {
                m_pAnim =
                    CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_FALL_GLIDE, 4.0f);
                m_pAnim->SetDeleteCallback(DeleteInAirAnimCB, this);
                m_pAnim->SetBlendDelta(0.5f);
                m_pAnim->SetBlendAmount(1.0f);
            }
        }
        else
        {
            if (!m_pAnim)
                m_pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_STD_CLIMB_GRAB);
            if (!m_pAnim || (m_pAnim->GetBlendAmount() < 1.0f && m_pAnim->GetBlendDelta() <= 0.0f))
                m_pAnim =
                    CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_FALL_GLIDE, 4.0f);
        }

        if (m_pAnim)
            m_pAnim->SetDeleteCallback(DeleteInAirAnimCB, this);
    }

    if (m_pAnim && m_pAnim->GetAnimId() == ANIM_STD_CLIMB_GRAB && !pPed->GetIsStanding() &&
        m_pAnim->GetCurrentTime() < m_pAnim->GetTotalTime() &&
        (m_pAnim->GetBlendAmount() >= 1.0f || m_pAnim->GetBlendDelta() > 0.0f))
    {
        // 0.008f * 0.35f rounds to the original's pool word (0x3b378035); a 0.0028f literal is one ulp lower. How the
        // 0.008f (gravity's acceleration per step) was spelled is unknown (the line's columns put a 50-character
        // expression before `*pPed->m_fMass`).
        pPed->ApplyMoveForce(0.0f, 0.0f, 0.008f * IN_AIR_PRETEND_GRAB_UP_FORCE * pPed->m_fMass * CTimer::GetTimeStep());
    }
    else if ((pPed->m_vecMoveSpeed.z <= 0.0f ||
              (pPed->m_vecMoveSpeed.x == 0.0f && pPed->m_vecMoveSpeed.y == 0.0f && pPed->m_vecMoveSpeed.z == 0.0f)) &&
             (m_bIsFallingToDeath || (pPed->GetPedState() != PED_DIE && pPed->GetPedState() != PED_DEAD)))
    {
        if (pPed->m_vecMoveSpeed.z < m_fFallVel)
            m_fFallVel = pPed->m_vecMoveSpeed.z;

        bool bHitGround = true;
        if (!pPed->GetIsStanding())
            bHitGround = CWorld::ProcessVerticalLine(vecStart, vecEnd.z, colPt, pEntity, true, true, false, true, false,
                                                     false, NULL);

        if (m_bIsFallingToDeath)
        {
            if (pPed->m_vecMoveSpeed.z <= 0.0f && pPed->m_vecMoveSpeed.z > ms_fMaxStuckVelocity)
            {
                m_iNumStuckFrames++;
                if (m_iNumStuckFrames > ms_iNumStuckFallingFramesBeforeQuitting)
                {
                    pPed->SetIsStanding(true);
                    bHitGround = true;
                }
            }
            else
                m_iNumStuckFrames = 0;
        }

        if (!bHitGround)
        {
            if (pPed->GetPedState() != PED_ABSEIL_FROM_HELI)
            {
                if (pPed->m_vecMoveSpeed.z < -0.1f && m_pAnim && m_pAnim->GetAnimId() != ANIM_STD_FALL)
                {
                    m_pAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
                    m_pAnim =
                        CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_FALL, 4.0f);
                    m_pAnim->SetDeleteCallback(DeleteInAirAnimCB, this);
                }
            }
        }
        else
        {
            if (pPed->GetMatrix().GetTranslate().z - colPt.GetPosition().z < 1.3f || pPed->GetIsStanding() ||
                pPed->m_pAttachToEntity)
            {
                if (m_pAnim && m_bIsFallingToDeath)
                {
                    m_pAnim->SetBlendDelta(-1000.0f);
                    m_pAnim->SetFlag(ABA_FLAG_ISBLENDAUTOREMOVE);
                    m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
                    m_pAnim = NULL;
                }

                pPed->m_nPedFlags.bIsInTheAir = false;
                return true;
            }
        }
    }
    else if (!m_bIsFallingToDeath && GetParent() && GetParent()->GetParent() &&
             GetParent()->GetParent()->GetTaskType() == CTaskTypes::TASK_COMPLEX_JUMP)
    {
        // A jump that stalls (against a wall, say) is pushed forward up to half the minimum jump speed, for at most a
        // second (m_iNumStuckFrames counts milliseconds here). The minimum speed is IN_AIR_PUSH_FRAC *
        // ms_fMinJumpSpeed: its 50 characters fill line 1235 up to the `-` at column 68, and fFwdSpeed's location
        // list holds the force from 1235 on (it's reused for it)
        float fFwdSpeed = DotProduct(pPed->m_vecMoveSpeed, pPed->GetMatrix().GetForward());
        if (fFwdSpeed < IN_AIR_PUSH_FRAC * CTaskSimpleJump::ms_fMinJumpSpeed && m_iNumStuckFrames < 1000)
        {
            fFwdSpeed = (IN_AIR_PUSH_FRAC * CTaskSimpleJump::ms_fMinJumpSpeed - fFwdSpeed) * pPed->m_fMass;
            pPed->ApplyMoveForce(pPed->GetMatrix().GetForward() * fFwdSpeed);
            m_iNumStuckFrames += CTimer::GetTimeElapsedInMilliseconds();
        }
    }

    if (m_bIsJumping && !m_pClimbEnt && pPed->GetPedState() != PED_DIE && pPed->GetPedState() != PED_DEAD &&
        pPed->IsPlayer() && CGame::currArea == AREA_MAIN_MAP && pPed->m_vecMoveSpeed.z > -0.2f &&
        pPed->m_vecMoveSpeed.Magnitude2D() > 0.05f)
    {
        CTaskComplexInAirAndLand *pParent = NULL;
        if (GetParent() && GetParent()->GetTaskType() == CTaskTypes::TASK_COMPLEX_IN_AIR_AND_LAND)
            pParent = (CTaskComplexInAirAndLand *)GetParent();

        if (pParent == NULL || !pParent->IsClimbDisabled())
        {
            m_pClimbEnt = CTaskSimpleClimb::TestForClimb(pPed, m_vecEdge, m_fEdgeHeading, m_nEdgeSurfaceType, false);
            if (m_pClimbEnt)
                REGREF(m_pClimbEnt, &m_pClimbEnt);
            else if (m_fEdgeHeading < CLIMB_HEADING_NO_ROOM_BELOW && pParent)
                pParent->DisableClimb();
        }
    }
    return false;
}

void CTaskSimpleInAir::DeleteInAirAnimCB(CAnimBlendAssociation *pAnim, void *pData)
{
    if (pAnim && pData)
    {
        if (((CTaskSimpleInAir *)pData)->m_pAnim == pAnim)
            ((CTaskSimpleInAir *)pData)->m_pAnim = NULL;
    }
}

void CTaskSimpleInAir::ApplyRollAndPitch(CPed *pPed)
{
}

CTaskSimpleLand::CTaskSimpleLand(const AnimationId animID)
    : CTaskSimple(),
      m_pAnim(NULL),
      m_animID(animID),
      m_bIsFinished(false),
      m_bFirstTime(true)
{
    m_bDontPlayAnim = (animID == -1);
}

CTaskSimpleLand::~CTaskSimpleLand()
{
    if (m_pAnim)
        m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
}

bool CTaskSimpleLand::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    if (iPriority == ABORT_PRIORITY_IMMEDIATE)
    {
        if (m_pAnim)
        {
            m_pAnim->SetBlendDelta(-1000.0f);
            m_pAnim->SetFlag(ABA_FLAG_ISBLENDAUTOREMOVE);
            m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
            m_pAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
            m_pAnim = NULL;
        }

        pPed->m_nPedFlags.bIsLanding = false;
        return true;
    }
    return false;
}

bool CTaskSimpleLand::ProcessPed(CPed *pPed)
{
    if (m_bIsFinished)
    {
        pPed->m_nPedFlags.bIsLanding = false;

        if (!m_bDontPlayAnim)
        {
            AnimationId moveAnims[3] = {ANIM_STD_WALK, ANIM_STD_RUN, ANIM_STD_RUNFAST};
            for (int32 i = 0; i < 3; i++)
            {
                m_pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, moveAnims[i]);
                if (m_pAnim)
                    m_pAnim->SetCurrentTime(0.0f);
            }

            m_pAnim = NULL;
        }
        return true;
    }

    // Line 1387: the m_pAnim test first (its load at column 5, the && at 19: `m_pAnim==NULL`)
    if (m_pAnim == NULL && !m_bDontPlayAnim)
    {
        m_pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED, m_animID, 100.0f);
        m_pAnim->SetFinishCallback(FinishAnimLandCB, this);
    }

    if (m_bFirstTime)
    {
        if (pPed->GetMatrix().GetUp().z != 1.0f || pPed->m_vecTurnSpeed.x != 0.0f || pPed->m_vecTurnSpeed.y != 0.0f ||
            pPed->m_vecTurnSpeed.z != 0.0f)
        {
            pPed->SetTurnSpeed(0.0f, 0.0f, 0.0f);
            pPed->SetHeading(pPed->GetCurrentHeading());
        }

        pPed->m_nPedFlags.bIsLanding = true;

        if (pPed->IsPlayer())
        {
            CPad *pPad = ((CPlayerPed *)pPed)->GetPadFromPlayer();
            if (pPed->GetMoveState() == PEDMOVE_SPRINT && pPad->GetSprint(SPRINT_ON_FOOT))
                m_pAnim->SetSpeed(2.0f);

            if (m_animID != ANIM_STD_IDLE_TIRED)
                m_pAnim->SetSpeed(m_pAnim->GetSpeed() * CStats::GetFatAndMuscleModifier(STAT_MODIFIER_JUMP_SPEED));
        }

        m_bFirstTime = false;

        if (m_bDontPlayAnim)
            m_bIsFinished = true;
    }
    return false;
}

void CTaskSimpleLand::FinishAnimLandCB(CAnimBlendAssociation *pAnim, void *pData)
{
    if (pData)
    {
        ((CTaskSimpleLand *)pData)->m_bIsFinished = true;
        ((CTaskSimpleLand *)pData)->m_pAnim = NULL;
    }

    if (pAnim && (pAnim->GetAnimId() == ANIM_STD_JUMP_LAND || pAnim->GetAnimId() == ANIM_STD_IDLE_TIRED))
        pAnim->SetBlendDelta(-100.0f);
}

bool8 CTaskSimpleLand::RightFootLanded()
{
    const float landingTime = 0.1f;
    if (!m_pAnim)
        return false;

    return m_pAnim->GetCurrentTime() >= landingTime && m_pAnim->GetCurrentTime() - m_pAnim->GetTimeStep() < landingTime;
}

bool8 CTaskSimpleLand::LeftFootLanded()
{
    const float landingTime = 0.2f;
    if (!m_pAnim)
        return false;

    return m_pAnim->GetCurrentTime() >= landingTime && m_pAnim->GetCurrentTime() - m_pAnim->GetTimeStep() < landingTime;
}

float CTaskComplexFallToDeath::ms_NearEdgeDist = 1.5f;
float CTaskComplexFallToDeath::ms_FallVerticalDistance = 4.0f;
float CTaskComplexFallToDeath::ms_PedChestHeightOffset = 0.375f;
float CTaskComplexFallToDeath::ms_PedShinHeightOffset = 0.5f;
float CTaskComplexFallToDeath::ms_NoRailingVerticalForce = 4.5f;
float CTaskComplexFallToDeath::ms_OverRailingVerticalForce = 9.0f;
float CTaskComplexFallToDeath::ms_LateralForceMagnitude = 6.0f;

CTaskComplexFallToDeath::CTaskComplexFallToDeath(const int iNudgeDir, const CVector &vecNudge, bool bFallingOverRailing,
                                                 bool bTumbleWhilstFalling)
    : CTaskComplex(),
      m_NudgeVec(vecNudge),
      m_KnockedBackAnimID((AnimationId)-1),
      m_DeathAnimID((AnimationId)-1),
      m_NudgeDir(iNudgeDir),
      m_bReadyToDie(false),
      m_bDying(false),
      m_bLandedWithImpact(false),
      m_bFallingOverRailing(bFallingOverRailing),
      m_bTumbleWhilstFalling(bTumbleWhilstFalling)
{
}

CTaskComplexFallToDeath::~CTaskComplexFallToDeath()
{
}

bool CTaskComplexFallToDeath::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    if (iPriority != ABORT_PRIORITY_IMMEDIATE)
        return false;

    if (m_KnockedBackAnimID != -1)
    {
        CAnimBlendAssociation *pKnockedBackAnim =
            RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, m_KnockedBackAnimID);
        if (pKnockedBackAnim)
            pKnockedBackAnim->SetBlendDelta(-1000.0f);
    }

    if (m_DeathAnimID != -1)
    {
        CAnimBlendAssociation *pDeathAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, m_DeathAnimID);
        if (pDeathAnim)
            pDeathAnim->SetBlendDelta(-1000.0f);
    }
    return true;
}

CTask *CTaskComplexFallToDeath::CreateFirstSubTask(CPed *pPed)
{
    CVector linear_force = m_NudgeVec;

    linear_force.x *= ms_LateralForceMagnitude;
    linear_force.y *= ms_LateralForceMagnitude;
    linear_force.z = m_bFallingOverRailing ? ms_OverRailingVerticalForce : ms_NoRailingVerticalForce;

    pPed->SetIsStanding(false);
    pPed->ApplyMoveForce(linear_force);

    // the direction CalcFall chose for the fall (0 forward, 1 left, 2 back, 3 right, relative to the ped); the
    // high-impact anim is the one for a hit from the opposite side
    switch (m_NudgeDir)
    {
    case 0:
        m_KnockedBackAnimID = ANIM_STD_HIGHIMPACT_BACK;
        break;
    case 1:
        m_KnockedBackAnimID = ANIM_STD_HIGHIMPACT_RIGHT;
        break;
    case 2:
        m_KnockedBackAnimID = ANIM_STD_HIGHIMPACT_FRONT;
        break;
    case 3:
        m_KnockedBackAnimID = ANIM_STD_HIGHIMPACT_LEFT;
        break;
    }

    // original bug: this tests the anim ID against the nudge directions' range (0..3), but the switch sets it to an
    // ANIM_STD_HIGHIMPACT_* ID (24..27) or leaves it -1, so the knocked-back anim is never blended (the compiler drops
    // the call from the switch's paths). The range check is the original's (the line table puts the compare at its
    // `&&`'s column)
    if (m_KnockedBackAnimID >= 0 && m_KnockedBackAnimID <= 3)
    {
        CAnimBlendAssociation *pKnockedBackAnim =
            CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED, m_KnockedBackAnimID, 1000.0f);
    }

    return new CTaskSimpleInAir(false, true, false);
}

CTask *CTaskComplexFallToDeath::CreateNextSubTask(CPed *pPed)
{
    CTask *pNextSubTask = NULL;
    switch (m_pSubTask->GetTaskType())
    {
    case CTaskTypes::TASK_SIMPLE_IN_AIR:
        if (ABS(pPed->m_vecMoveSpeed.z) < 0.1f)
        {
            pNextSubTask = new CTaskSimpleLand((AnimationId)-1);
            m_bLandedWithImpact = false;
        }
        else
        {
            pNextSubTask = new CTaskSimpleLand(ANIM_STD_HIGHIMPACT_FRONT);
            m_bLandedWithImpact = true;
        }
        break;
    case CTaskTypes::TASK_SIMPLE_LAND:
        // the original tests for dying first (the line table has this branch's code before the in-air one)
        if (m_bReadyToDie || ABS(pPed->m_vecMoveSpeed.z) < 0.01f ||
            (pPed->m_pEntityStandingOn && pPed->m_pEntityStandingOn->GetType() != ENTITY_TYPE_BUILDING))
        {
            if (!m_bLandedWithImpact)
            {
                if (m_KnockedBackAnimID != -1)
                {
                    CAnimBlendAssociation *pKnockedBackAnim =
                        RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, m_KnockedBackAnimID);
                    if (pKnockedBackAnim)
                        pKnockedBackAnim->SetBlendDelta(-1000.0f);
                }
                m_DeathAnimID = ANIM_STD_HIGHIMPACT_FRONT;
                CAnimBlendAssociation *pDeathAnim =
                    CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED, m_DeathAnimID, 8.0f);
            }
            pPed->GetPedIntelligence()->ClearTasks(false, true);
            pNextSubTask = new CTaskSimpleDead(CTimer::GetTimeInMilliseconds(), false);
        }
        else
        {
            m_bReadyToDie = true;
            pNextSubTask = new CTaskSimpleInAir(false, true, false);
        }
        break;
    }
    return pNextSubTask;
}

CTask *CTaskComplexFallToDeath::ControlSubTask(CPed *pPed)
{
    CTask *pNewSubtask = m_pSubTask;

    if (pPed->m_nPhysicalFlags.bIsInWater && !m_bDying)
    {
        m_bDying = true;
        pPed->m_nPedFlags.bIsDrowning = true;
        pNewSubtask =
            new CTaskComplexDie(WEAPONTYPE_DROWNING, ANIM_STD_PED, ANIM_STD_DROWN, 4.0f, 1.0f, false, false, 0, false);
    }
    else if (m_bReadyToDie && !m_bDying && m_pSubTask->GetTaskType() != CTaskTypes::TASK_SIMPLE_DEAD &&
             ABS(pPed->m_vecMoveSpeed.z) < 0.01f)
    {
        m_bDying = true;
        m_bLandedWithImpact = true;

        if (m_KnockedBackAnimID != -1)
        {
            CAnimBlendAssociation *pKnockedBackAnim =
                RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, m_KnockedBackAnimID);
            if (pKnockedBackAnim)
                pKnockedBackAnim->SetBlendDelta(-1000.0f);
        }

        if (m_DeathAnimID != -1)
        {
            CAnimBlendAssociation *pDeathAnim =
                RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, m_DeathAnimID);
            if (pDeathAnim)
                pDeathAnim->SetBlendDelta(-1000.0f);
        }

        pNewSubtask = new CTaskSimpleLand(ANIM_STD_HIGHIMPACT_FRONT);
    }
    return pNewSubtask;
}

bool CTaskComplexFallToDeath::CalcFall(CPed *pPed, int &iFallDir, bool &bOverRailing)
{
    if (pPed->m_nPedFlags.bInVehicle || pPed->m_nPhysicalFlags.bIsInWater)
        return false;

    static const bool s_bAlwaysFallToDeath = false;
    CMatrix &mat = pPed->GetMatrix();
    CVector vFallNudgeVec;

    int iNumChecks = 2;
    int iFallDirections[4] = {0, 1, 2, 3};
    int iNumShuffles = 8;
    for (int r = 0; r < iNumShuffles; r++)
    {
        int i1 = CGeneral::GetRandomNumber() & 3;
        int i2 = CGeneral::GetRandomNumber() & 3;
        int tmp = iFallDirections[i1];
        iFallDirections[i1] = iFallDirections[i2];
        iFallDirections[i2] = tmp;
    }

    for (int i = 0; i < iNumChecks; i++)
    {
        iFallDir = iFallDirections[i];

        switch (iFallDir)
        {
        case 0:
            vFallNudgeVec = mat.GetForward();
            break;
        case 1:
            vFallNudgeVec = mat.GetRight() * -1.0f;
            break;
        case 2:
            vFallNudgeVec = mat.GetForward() * -1.0f;
            break;
        case 3:
            vFallNudgeVec = mat.GetRight();
            break;
        }

        CColPoint cp;
        CEntity *ent;
        CVector testpt0 =
            pPed->GetPosition() + CVector(0.0f, 0.0f, ms_PedChestHeightOffset) + vFallNudgeVec * ms_NearEdgeDist;
        bool bNearEdge =
            CWorld::GetIsLineOfSightClear(testpt0, CVector(testpt0.x, testpt0.y, testpt0.z - ms_FallVerticalDistance),
                                          true, true, false, true, false, false, false);

        if (bNearEdge)
        {
            CVector testpt1 = testpt0 + vFallNudgeVec * 0.7f;
            CVector testpt2 = pPed->GetPosition() + CVector(0.0f, 0.0f, ms_PedChestHeightOffset);
            bool bClearAtChestHeight =
                CWorld::GetIsLineOfSightClear(testpt1, testpt2, true, true, false, true, false, false, false);
            if (bClearAtChestHeight)
            {
                CVector testpt3 = pPed->GetPosition() - CVector(0.0f, 0.0f, ms_PedShinHeightOffset);
                CVector testpt4 =
                    pPed->GetPosition() - CVector(0.0f, 0.0f, ms_PedShinHeightOffset) + vFallNudgeVec * ms_NearEdgeDist;
                testpt4 += vFallNudgeVec * 0.7f;
                bool bClearAtShinHeight =
                    CWorld::GetIsLineOfSightClear(testpt3, testpt4, true, true, false, true, false, false, false);
                if (bClearAtShinHeight)
                    bOverRailing = false;
                else
                    bOverRailing = true;
                return true;
            }
        }
    }
    return false;
}

const float CTaskSimpleJump::ms_fMinJumpSpeed = 0.1f;
const float CTaskSimpleJump::ms_fRunJumpSpeed = 0.17f;
const float CTaskSimpleJump::ms_fSprintJumpSpeed = 0.22f;
const float CTaskSimpleJump::ms_fPedJumpForce = 4.5f;
const float CTaskSimpleJump::ms_fPlayerPedJumpForce = 8.5f;

CTaskSimpleJump::CTaskSimpleJump(const bool bForceEdgeSearch)
    : CTaskSimple(),
      m_pClimbEnt(NULL),
      m_bIsFinished(false),
      m_bHasHitHead(false),
      m_bFacingWall(false),
      m_bHasPedJumped(false),
      m_bForceEdgeSearch(bForceEdgeSearch),
      m_bUsePlayerLaunchForce(false),
      m_pAnim(NULL)
{
}

CTaskSimpleJump::~CTaskSimpleJump()
{
    if (m_pAnim)
        m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);

    if (m_pClimbEnt)
        m_pClimbEnt->CleanUpOldReference(&m_pClimbEnt);
}

bool CTaskSimpleJump::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    if (m_pAnim)
    {
        m_pAnim->SetFlag(ABA_FLAG_ISBLENDAUTOREMOVE);
        m_pAnim->SetBlendDelta(-4.0f);
    }

    if (iPriority == ABORT_PRIORITY_IMMEDIATE)
        return true;
    return false;
}

bool CTaskSimpleJump::ProcessPed(CPed *pPed)
{
    if (m_bIsFinished)
    {
        if ((pPed->IsPlayer() || m_bForceEdgeSearch) && CGame::currArea == AREA_MAIN_MAP)
            m_pClimbEnt = CTaskSimpleClimb::TestForClimb(pPed, m_vecEdge, m_fEdgeHeading, m_nEdgeSurfaceType, true);

        if (!m_pClimbEnt)
            HasPedHitHead(pPed);

        if (m_bHasHitHead)
        {
            if (pPed->IsPlayer())
            {
                CEventSoundQuiet eventFootstepNoise(pPed, 45.0f, -1, CVector(0.0f, 0.0f, 0.0f));
                GetEventGlobalGroup()->Add(eventFootstepNoise, false);
            }
        }
        else
            Launch(pPed);
        return true;
    }

    if (!m_pAnim)
    {
        if (StartLaunchAnim(pPed))
        {
            m_bHasPedJumped = true;
            return m_bIsFinished;
        }
        else
        {
            m_bHasPedJumped = false;
            return true;
        }
    }
    return false;
}

bool CTaskSimpleJump::HasPedHitHead(CPed *pPed)
{
    if (pPed->GetIsStuck() || pPed->GetPedIntelligence()->GetCurrentEventType() == CEventTypes::EVENT_STUCK_IN_AIR)
        return false;

    CEntity *pHitHead = NULL;
    CColModel &colModel = CModelInfo::GetColModel(pPed->m_nModelIndex);
    CCollisionData *pColData = colModel.GetCollisionData();

    CVector vecTemp = pPed->GetPosition() + 0.25f * pPed->GetMatrix().GetForward();
    vecTemp.z += pColData->m_pSphereArray[2].m_vecCentre.z + 0.25f;
    m_bFacingWall = CWorld::TestSphereAgainstWorld(vecTemp, 0.25f, NULL, true, true, false, true, false, false) != NULL;

    vecTemp = pPed->GetPosition();
    CVector vecTestPos(0.0f, 0.0f, 0.75f);
    vecTestPos = pPed->GetMatrix() * vecTestPos;
    pPed->SetPosition(vecTestPos);

    // test 0.75 higher with the ped's spheres shrunk (0.35 is their radius again afterwards)
    for (int i = 0; i < pColData->m_nNoOfSpheres; i++)
        pColData->m_pSphereArray[i].m_fRadius = 0.3f;

    if (pPed->TestCollision(false))
        m_bHasHitHead = true;

    pPed->SetPosition(vecTemp);

    for (int i = 0; i < pColData->m_nNoOfSpheres; i++)
        pColData->m_pSphereArray[i].m_fRadius = 0.35f;

    return m_bHasHitHead;
}

bool CTaskSimpleJump::StartLaunchAnim(CPed *pPed)
{
    m_pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_STD_JUMP_LAUNCH);
    if (m_pAnim)
        return false;

    m_pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_STD_JUMP_LAUNCH_R);
    if (m_pAnim)
        return false;

    if (g_surfaceInfos.IsSteepSlope(pPed->m_LastMaterialToHaveBeenStandingOn))
    {
        if (DotProduct(pPed->GetMatrix().GetForward(), pPed->m_vecGroundNormal) < 0.0f)
        {
            pPed->m_ik.SetFlag(PEDIK_SLOPE_PITCH);
            return false;
        }
    }
    else if (pPed->IsPlayer() &&
             !CGameLogic::IsPlayerAllowedToGoInThisDirection((CPlayerPed *)pPed, pPed->GetMatrix().GetForward(), 5.0f))
    {
        pPed->m_ik.SetFlag(PEDIK_SLOPE_PITCH);
        return false;
    }

    CAnimBlendAssociation *pMoveAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_STD_RUNFAST);
    if (!pMoveAnim || pMoveAnim->GetBlendAmount() < 0.3f)
        pMoveAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_STD_RUN);
    if (!pMoveAnim || pMoveAnim->GetBlendAmount() < 0.3f)
        pMoveAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_STD_WALK);

    float fAnimTime = 0.0f;
    if (pMoveAnim && pMoveAnim->GetBlendAmount() > 0.3f)
    {
        fAnimTime = pMoveAnim->GetCurrentTime() / pMoveAnim->GetTotalTime();
        fAnimTime += 0.367f;
        if (fAnimTime > 1.0f)
            fAnimTime -= 1.0f;
    }

    m_pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED,
                                           fAnimTime < 0.5f ? ANIM_STD_JUMP_LAUNCH : ANIM_STD_JUMP_LAUNCH_R, 8.0f);

    if (pPed->GetPlayerData())
        m_pAnim->SetSpeed(CStats::GetFatAndMuscleModifier(STAT_MODIFIER_JUMP_SPEED));

    m_pAnim->SetFinishCallback(FinishAnimLaunchCB, this);

    pPed->m_fDesiredHeading = pPed->m_fCurrentHeading;
    return true;
}

void CTaskSimpleJump::Launch(CPed *pPed)
{
    CAnimBlendAssociation *pRunAnim;
    float fMinJumpSpeed = ms_fMinJumpSpeed;
    if ((pRunAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_STD_RUNFAST)))
        fMinJumpSpeed = ms_fRunJumpSpeed + (ms_fSprintJumpSpeed - ms_fRunJumpSpeed) * pRunAnim->GetBlendAmount();
    else if ((pRunAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_STD_RUN)))
        fMinJumpSpeed = ms_fMinJumpSpeed + (ms_fRunJumpSpeed - ms_fMinJumpSpeed) * pRunAnim->GetBlendAmount();

    float fJumpUpForce = ms_fPedJumpForce;
    if (pPed->IsPlayer() || m_bUsePlayerLaunchForce)
        fJumpUpForce = ms_fPlayerPedJumpForce;

    if (pPed->GetPlayerData())
    {
        fMinJumpSpeed *= CStats::GetFatAndMuscleModifier(STAT_MODIFIER_JUMP_SPEED);
        fJumpUpForce *= CStats::GetFatAndMuscleModifier(STAT_MODIFIER_JUMP_SPEED);
    }

    if (CCheat::IsCheatActive(CCheat::HIGHJUMP_CHEAT) && pPed->IsPlayer())
        fJumpUpForce *= 10.0f;

    pPed->ApplyMoveForce(0.0f, 0.0f, fJumpUpForce);

    if (m_bFacingWall)
    {
        pPed->m_vecMoveSpeed.x = 0.0f;
        pPed->m_vecMoveSpeed.y = 0.0f;
    }
    else if ((pPed->m_vecMoveSpeed.x * pPed->m_vecMoveSpeed.x + pPed->m_vecMoveSpeed.y * pPed->m_vecMoveSpeed.y <
                  fMinJumpSpeed * fMinJumpSpeed ||
              pPed->m_pGroundPhysical) &&
             !m_pClimbEnt)
    {
        if (pPed->m_pGroundPhysical)
        {
            pPed->m_vecMoveSpeed.x =
                -fMinJumpSpeed * CMaths::Sin(pPed->m_fCurrentHeading) + pPed->m_pGroundPhysical->m_vecMoveSpeed.x;
            pPed->m_vecMoveSpeed.y =
                fMinJumpSpeed * CMaths::Cos(pPed->m_fCurrentHeading) + pPed->m_pGroundPhysical->m_vecMoveSpeed.y;
        }
        else
        {
            pPed->m_vecMoveSpeed.x = -fMinJumpSpeed * CMaths::Sin(pPed->m_fCurrentHeading);
            pPed->m_vecMoveSpeed.y = fMinJumpSpeed * CMaths::Cos(pPed->m_fCurrentHeading);
        }
    }

    pPed->SetIsStanding(false);
    pPed->m_nPedFlags.bIsInTheAir = true;

    if (!m_pClimbEnt)
    {
        if (m_bFacingWall)
        {
            CAnimBlendAssociation *pAnim =
                CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_CLIMB_GRAB, 8.0f);
            pAnim->SetFlag(ABA_FLAG_ISFINISHAUTOREMOVE);
        }
        else
            CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_JUMP_GLIDE, 8.0f);
    }

    if (pPed->m_nPedFlags.bDoBloodyFootprints && CLocalisation::Blood())
    {
        CVector vec(0.0f, 0.0f, 0.0f);
        RpHAnimHierarchy *pHierarchy = GetAnimHierarchyFromSkinClump((RpClump *)pPed->m_pRwObject);
        int32 bone = RpHAnimIDGetIndex(pHierarchy, pPed->m_aPedFrames[PED_FOOTL]->boneTag);
        RwMatrix *pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[bone];
        RwV3dTransformPoints(&vec, &vec, 1, pMatrix);

        const CVector vecFwd = pPed->GetMatrix().GetForward();
        const CVector vecRgt = pPed->GetMatrix().GetRight();
        vec.z += -0.1f;
        vec += 0.2f * vecFwd;
        CShadows::AddPermanentShadow(SHAD_TYPE_DARK, gpBloodPoolTex, &vec, vecFwd.x * 0.26f, vecFwd.y * 0.26f,
                                     vecRgt.x * 0.14f, vecRgt.y * 0.14f, 255, 255, 0, 0, 4.0f, 3000, 1.0f);

        vec = CVector(0.0f, 0.0f, 0.0f);
        pHierarchy = GetAnimHierarchyFromSkinClump((RpClump *)pPed->m_pRwObject);
        bone = RpHAnimIDGetIndex(pHierarchy, pPed->m_aPedFrames[PED_FOOTR]->boneTag);
        pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[bone];
        RwV3dTransformPoints(&vec, &vec, 1, pMatrix);

        vec.z += -0.1f;
        vec += 0.2f * vecFwd;
        CShadows::AddPermanentShadow(SHAD_TYPE_DARK, gpBloodPoolTex, &vec, vecFwd.x * 0.26f, vecFwd.y * 0.26f,
                                     vecRgt.x * 0.14f, vecRgt.y * 0.14f, 255, 255, 0, 0, 4.0f, 3000, 1.0f);

        // m_nTimeOfDeath counts the bloody footprints left (as in CPed's own footprints): 20 a step, 40 for both feet
        if (pPed->m_nTimeOfDeath > 40)
            pPed->m_nTimeOfDeath -= 40;
        else
        {
            pPed->m_nTimeOfDeath = 0;
            pPed->m_nPedFlags.bDoBloodyFootprints = false;
        }
    }
}

void CTaskSimpleJump::FinishAnimLaunchCB(CAnimBlendAssociation *pAnim, void *pData)
{
    CTaskSimpleJump *p = (CTaskSimpleJump *)pData;
    p->m_pAnim = NULL;
    p->m_bIsFinished = true;
}

CTaskComplexJump::CTaskComplexJump(int32 nForceClimb)
    : CTaskComplex(),
      m_nForceClimb(nForceClimb),
      m_bUsePlayerLaunchForce(false)
{
}

CTaskComplexJump::~CTaskComplexJump()
{
}

bool CTaskComplexJump::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    if (iPriority == ABORT_PRIORITY_URGENT && pEvent)
    {
        if (pEvent->GetEventType() == CEventTypes::EVENT_DAMAGE)
        {
            CEventDamage *pEventDamage = (CEventDamage *)pEvent;
            if (pEventDamage->GetWeaponUsed() == WEAPONTYPE_FALL && pEventDamage->HasKilledPed() &&
                pEventDamage->m_bWitnessedFirstHand)
            {
                pPed->m_nPedFlags.bIsInTheAir = false;
                pPed->m_nPedFlags.bIsLanding = false;
                return true;
            }
        }
        else if (pEvent->GetEventType() == CEventTypes::EVENT_DEATH)
        {
            pPed->m_nPedFlags.bIsInTheAir = false;
            pPed->m_nPedFlags.bIsLanding = false;
            return true;
        }
    }

    bool bResult = m_pSubTask->MakeAbortable(pPed, iPriority, pEvent);
    if (bResult)
    {
        pPed->m_nPedFlags.bIsInTheAir = false;
        pPed->m_nPedFlags.bIsLanding = false;
    }
    return bResult;
}

CTask *CTaskComplexJump::CreateNextSubTask(CPed *pPed)
{
    CTask *pNextSubTask = NULL;
    switch (m_pSubTask->GetTaskType())
    {
    case CTaskTypes::TASK_SIMPLE_JUMP:
    {
        CTaskSimpleJump *pTaskSimpleJump = (CTaskSimpleJump *)m_pSubTask;
        if (!pTaskSimpleJump->HasPedJumped())
        {
            pPed->m_nPedFlags.bIsLanding = false;
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
        }
        else if (pTaskSimpleJump->HasPedHitHead())
        {
            pPed->m_nPedFlags.bIsLanding = true;
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_HIT_HEAD, pPed);
        }
        else if (pTaskSimpleJump->HasPedFoundEdge() && m_nForceClimb != CLIMB_DISABLE)
        {
            pPed->m_nPedFlags.bIsInTheAir = true;
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CLIMB, pPed);
        }
        else
        {
            pPed->m_nPedFlags.bIsInTheAir = true;
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_IN_AIR_AND_LAND, pPed);
        }
        break;
    }
    case CTaskTypes::TASK_COMPLEX_IN_AIR_AND_LAND:
    case CTaskTypes::TASK_SIMPLE_HIT_HEAD:
        pPed->m_nPedFlags.bIsLanding = false;
        pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
        break;
    case CTaskTypes::TASK_SIMPLE_CLIMB:
        if (pPed->m_nPedFlags.bIsInTheAir)
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_IN_AIR_AND_LAND, pPed);
        else
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
        break;
    }
    return pNextSubTask;
}

CTask *CTaskComplexJump::CreateFirstSubTask(CPed *pPed)
{
    return CreateSubTask(CTaskTypes::TASK_SIMPLE_JUMP, pPed);
}

CTask *CTaskComplexJump::ControlSubTask(CPed *pPed)
{
    return m_pSubTask;
}

CTask *CTaskComplexJump::CreateSubTask(const int iSubTaskType, CPed *pPed)
{
    CTask *pSubTask = NULL;
    switch (iSubTaskType)
    {
    case CTaskTypes::TASK_SIMPLE_JUMP:
        pSubTask = new CTaskSimpleJump(m_nForceClimb == CLIMB_FORCE);
        if (m_bUsePlayerLaunchForce || CPedGroups::IsInPlayersGroup(pPed))
            ((CTaskSimpleJump *)pSubTask)->SetUsePlayerLaunchForce(true);
        break;
    case CTaskTypes::TASK_COMPLEX_IN_AIR_AND_LAND:
    {
        pSubTask = new CTaskComplexInAirAndLand(true, false);
        if (m_pSubTask && m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_CLIMB &&
            ((CTaskSimpleClimb *)m_pSubTask)->WasInvalidClimb())
            ((CTaskComplexInAirAndLand *)pSubTask)->DisableClimb();
        break;
    }
    case CTaskTypes::TASK_SIMPLE_HIT_HEAD:
        pSubTask = new CTaskSimpleHitHead();
        break;
    case CTaskTypes::TASK_SIMPLE_CLIMB:
        if (m_pSubTask && m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_JUMP)
        {
            CTaskSimpleJump *pTaskJump = (CTaskSimpleJump *)m_pSubTask;
            uint8 nHeight = CLIMB_GRAB;
            if (pTaskJump->m_vecEdge.z - pPed->GetPosition().z < CTaskSimpleClimb::ms_fMinForStretchGrab)
                nHeight = CLIMB_PULLUP;
            bool bForceClimb = m_nForceClimb == CLIMB_FORCE;
            pSubTask =
                new CTaskSimpleClimb(pTaskJump->HasPedFoundEdge(), pTaskJump->m_vecEdge, pTaskJump->m_fEdgeHeading,
                                     pTaskJump->m_nEdgeSurfaceType, nHeight, bForceClimb);
        }
        else
            pSubTask = new CTaskComplexInAirAndLand(true, false);
        break;
    case CTaskTypes::TASK_FINISHED:
        pPed->m_nPedFlags.bIsInTheAir = false;
        pSubTask = NULL;
        break;
    }
    return pSubTask;
}

CColModel CTaskSimpleClimb::ms_ClimbColModel;
CColModel CTaskSimpleClimb::ms_StandupColModel;
CColModel CTaskSimpleClimb::ms_VaultColModel;
CColModel CTaskSimpleClimb::ms_FindEdgeColModel;

float CTaskSimpleClimb::ms_fHangingOffsetHorz = -0.4f;
float CTaskSimpleClimb::ms_fHangingOffsetVert = -1.1f;
float CTaskSimpleClimb::ms_fAtEdgeOffsetHorz = -0.4f;
float CTaskSimpleClimb::ms_fAtEdgeOffsetVert = 0.0f;
float CTaskSimpleClimb::ms_fStandUpOffsetHorz = 0.15f;
float CTaskSimpleClimb::ms_fStandUpOffsetVert = 1.0f;
float CTaskSimpleClimb::ms_fVaultOffsetHorz = 0.5f;
float CTaskSimpleClimb::ms_fVaultOffsetVert = 0.0f;
// defined after the offsets (the DWARF's order), first used in CTaskSimpleInAir::ProcessPed: it starts .data
float CTaskSimpleClimb::ms_fMinForStretchGrab = 1.4f;

CTaskSimpleClimb::CTaskSimpleClimb(CEntity *pClimbEnt, const CVector &vecTarget, float fHeading, uint8 nSurfaceType,
                                   int8 nHeight, const bool bForceClimb)
    : CTaskSimple(),
      m_bIsFinished(false),
      m_bChangeAnimation(false),
      m_bChangePosition(false),
      m_bInvalidClimb(false),
      m_pClimbEnt(pClimbEnt),
      m_pAnim(NULL)
{
    CWidgetHelpText::ConditionSatisfied(CWidgetHelpText::CONDITION_FLAG_CLIMB);

    if (m_pClimbEnt)
        REGREF(m_pClimbEnt, &m_pClimbEnt);

    m_vecHandholdPos = vecTarget;
    m_fHandholdHeading = fHeading;
    m_nSurfaceType = nSurfaceType;

    m_nHeightForAnim = nHeight;

    m_bForceClimb = bForceClimb;

    m_nHeightForPos = CLIMB_NOT_READY;
    m_nFallAfterVault = -1;
    m_nGetToPosCounter = 0;
}

CTaskSimpleClimb::~CTaskSimpleClimb()
{
    TIDYREF(m_pClimbEnt, &m_pClimbEnt);

    if (m_pAnim)
    {
        m_pAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
        m_pAnim = NULL;
    }
}

void CTaskSimpleClimb::Shutdown()
{
    ms_ClimbColModel.RemoveCollisionVolumes();
    ms_StandupColModel.RemoveCollisionVolumes();
    ms_VaultColModel.RemoveCollisionVolumes();
    ms_FindEdgeColModel.RemoveCollisionVolumes();
}

bool CTaskSimpleClimb::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    if (pEvent && pEvent->GetEventPriority() <= E_PRIORITY_KNOCK_OFF_BIKE && pPed->m_nHealth > 0.0f)
        return false;

    if (m_pAnim)
    {
        m_pAnim->SetBlendDelta(-4.0f);
        m_pAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
        m_pAnim = NULL;
    }

    pPed->SetMoveSpeed(0.0f, 0.0f, -0.05f);
    m_bIsFinished = true;
    return true;
}

void CTaskSimpleClimb::StartSpeech(CPed *pPed) const
{
    if (pPed->IsPlayer())
    {
        switch (m_nHeightForAnim)
        {
        case CLIMB_PULLUP:
            pPed->Say(CONTEXT_GLOBAL_PAIN_CJ_STRAIN, 0, 1.0f, false, false, false);
            break;
        case CLIMB_STANDUP:
            pPed->Say(CONTEXT_GLOBAL_PAIN_CJ_STRAIN_EXHALE, 0, 1.0f, false, false, false);
            break;
        }
    }
}

bool CTaskSimpleClimb::ProcessPed(CPed *pPed)
{
    if (m_bIsFinished)
    {
        if (pPed->m_pNOCollisionVehicle == m_pClimbEnt)
            pPed->m_pNOCollisionVehicle = NULL;
        return true;
    }
    else if (m_pClimbEnt == NULL ||
             (m_pClimbEnt->GetIsTypeObject() && !m_pClimbEnt->GetIsStatic() &&
              !((CPhysical *)m_pClimbEnt)->m_nPhysicalFlags.bInfiniteMass) ||
             (m_pClimbEnt->GetIsTypeVehicle() && ((CVehicle *)m_pClimbEnt)->GetVehicleType() == VEHICLE_TYPE_TRAIN &&
              ((CPhysical *)m_pClimbEnt)->m_vecMoveSpeed.Magnitude() > 0.1f))
    {
        MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL);
        return true;
    }
    else if (m_pClimbEnt && m_pClimbEnt->GetIsTypeVehicle())
    {
        pPed->m_pNOCollisionVehicle = m_pClimbEnt;
    }

    if (m_pAnim == NULL || m_bChangeAnimation)
    {
        StartAnim(pPed);
        StartSpeech(pPed);
    }

    float fTempHoldHeading = m_fHandholdHeading;
    CVector vecTempHoldPos = m_vecHandholdPos;
    if (m_pClimbEnt->GetIsPhysical())
    {
        vecTempHoldPos = m_pClimbEnt->GetMatrix() * vecTempHoldPos;
        fTempHoldHeading += m_pClimbEnt->GetHeading();
    }

    bool bDoThePositionChange = false;
    if (m_bChangePosition && m_pAnim && m_pAnim->GetBlendAmount() == 1.0f)
    {
        m_bChangePosition = false;
        m_nHeightForPos = m_nHeightForAnim;
        bDoThePositionChange = true;
    }

    if (m_nHeightForPos >= CLIMB_GRAB)
    {
        // The offsets go through vecDiff: the DWARF has no other locals for them (vecDiff is declared on the line
        // before the switch, 2532); which components the original used is unconfirmed
        CVector vecDiff;
        switch (m_nHeightForPos)
        {
        // the original's lookup tables (.data.rel.ro): hanging while grabbing and pulling up, at the edge while
        // standing up or vaulting, the stand-up and vault offsets once finished
        case CLIMB_GRAB:
        case CLIMB_PULLUP:
            vecDiff.x = ms_fHangingOffsetHorz;
            vecDiff.z = ms_fHangingOffsetVert;
            break;
        case CLIMB_STANDUP:
        case CLIMB_VAULT:
            vecDiff.x = ms_fAtEdgeOffsetHorz;
            vecDiff.z = ms_fAtEdgeOffsetVert;
            break;
        case CLIMB_FINISHED:
            vecDiff.x = ms_fStandUpOffsetHorz;
            vecDiff.z = ms_fStandUpOffsetVert;
            break;
        case CLIMB_FINISHED_V:
            vecDiff.x = ms_fVaultOffsetHorz;
            vecDiff.z = ms_fVaultOffsetVert;
            break;
        }

        CVector vecTargetPos = vecTempHoldPos;
        vecTargetPos.x -= CMaths::Sin(fTempHoldHeading) * vecDiff.x;
        vecTargetPos.y += CMaths::Cos(fTempHoldHeading) * vecDiff.x;
        vecTargetPos.z += vecDiff.z;

        vecDiff = vecTargetPos - pPed->GetPosition();
        float fDiff = vecDiff.MagnitudeSqr();

        CVector vecSpeedOfHandHold(0.0f, 0.0f, 0.0f);
        if (!m_pClimbEnt->GetIsStatic() && m_pClimbEnt->GetIsPhysical())
            vecSpeedOfHandHold = ((CPhysical *)m_pClimbEnt)->GetSpeed(vecTargetPos - m_pClimbEnt->GetPosition());

        if (bDoThePositionChange)
        {
            pPed->SetPosition(vecTargetPos);
            pPed->m_vecMoveSpeed = vecSpeedOfHandHold;
        }
        else if (fDiff < 0.1f)
        {
            pPed->SetIsStanding(false);
            pPed->m_vecMoveSpeed = vecDiff / CTimer::GetTimeStep();
            pPed->m_vecMoveSpeed += vecSpeedOfHandHold;

            if (!m_pAnim->IsFlagSet(ABA_FLAG_ISPLAYING) && m_nHeightForAnim == CLIMB_STANDUP)
            {
                if (TestForVault(pPed, vecTempHoldPos, fTempHoldHeading))
                {
                    m_nHeightForAnim = CLIMB_VAULT;
                    m_bChangeAnimation = true;
                }
                else
                    m_pAnim->SetFlag(ABA_FLAG_ISPLAYING);
            }
        }
        else
        {
            pPed->SetIsStanding(false);
            pPed->m_vecMoveSpeed = 0.25f * vecDiff / CTimer::GetTimeStep();
            if ((fDiff = pPed->m_vecMoveSpeed.Magnitude()) > 0.2f)
                pPed->m_vecMoveSpeed *= (0.2f / fDiff);
            pPed->m_vecMoveSpeed += vecSpeedOfHandHold;

            if (!m_pAnim->IsFlagSet(ABA_FLAG_ISPLAYING) || m_pAnim->GetAnimId() == ANIM_STD_CLIMB_IDLE)
            {
                m_nGetToPosCounter += CTimer::GetTimeElapsedInMilliseconds();
                if (m_nGetToPosCounter > CLIMB_GET_TO_POS_TIMEOUT_MS ||
                    (m_pAnim->GetAnimId() == ANIM_STD_CLIMB_IDLE &&
                     m_nGetToPosCounter > CLIMB_IDLE_GET_TO_POS_TIMEOUT_MS))
                {
                    m_bInvalidClimb = true;
                    MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL);
                    pPed->ApplyMoveForce(-0.1f * pPed->m_fMass * pPed->GetMatrix().GetForward());
                }
            }
        }
    }

    if (bDoThePositionChange && (m_nHeightForPos == CLIMB_FINISHED || m_nHeightForPos == CLIMB_FINISHED_V))
    {
        m_bIsFinished = true;
        pPed->m_nPedFlags.bIsInTheAir = false;
        pPed->m_nPedFlags.bIsLanding = false;

        static float CLIMB_VAULT_FALL_SPEED_Y = 0.02f;
        static float CLIMB_VAULT_FALL_SPEED_Z = -0.05f;
        if (m_nHeightForPos == CLIMB_FINISHED_V)
        {
            pPed->m_vecMoveSpeed = CLIMB_VAULT_FALL_SPEED_Y * pPed->GetMatrix().GetForward() +
                                   CVector(0.0f, 0.0f, CLIMB_VAULT_FALL_SPEED_Z);
            pPed->SetIsStanding(false);
            pPed->SetWasStanding(true);
        }
        else
        {
            pPed->SetMoveSpeed(0.05f * pPed->GetMatrix().GetForward() + CVector(0.0f, 0.0f, -0.01f));
            pPed->SetIsStanding(true);
            pPed->SetWasStanding(true);
        }

        if (pPed->IsPlayer())
        {
            CEventSoundQuiet eventFootstepNoise(pPed, 50.0f, -1, CVector(0.0f, 0.0f, 0.0f));
            GetEventGlobalGroup()->Add(eventFootstepNoise, false);
        }

        if (m_pAnim)
            m_pAnim->SetBlendDelta(-8.0f);

        if (pPed->m_pNOCollisionVehicle == m_pClimbEnt)
            pPed->m_pNOCollisionVehicle = NULL;
        return true;
    }

    CPad *pPad = NULL;
    if (pPed->IsPlayer())
        pPad = ((CPlayerPed *)pPed)->GetPadFromPlayer();

    if (m_pAnim && m_pAnim->GetBlendAmount() == 1.0f)
    {
        switch (m_pAnim->GetAnimId())
        {
        case ANIM_STD_CLIMB_PULLUP:
        case ANIM_STD_CLIMB_STANDUP:
            if (m_pAnim->GetCurrentTime() == m_pAnim->GetTotalTime())
            {
                m_bChangeAnimation = true;
                m_nHeightForAnim++;
            }
            break;
        case ANIM_STD_CLIMB_VAULTOVER:
            if (m_pAnim->GetCurrentTime() + m_pAnim->GetTimeStep() >= m_pAnim->GetTotalTime())
            {
                m_bChangeAnimation = true;
                m_nHeightForAnim++;
            }
            break;
        case ANIM_STD_CLIMB_IDLE:
            if (m_bForceClimb || (pPad && (pPad->GetJump() || pPad->GetAutoClimb())))
            {
                m_bChangeAnimation = true;
                m_nHeightForAnim++;
            }
            break;
        case ANIM_STD_CLIMB_GRAB:
            if (m_pAnim->GetCurrentTime() + m_pAnim->GetTimeStep() >= m_pAnim->GetTotalTime())
            {
                if (m_bForceClimb || (pPad && (pPad->GetJump() || pPad->GetAutoClimb())))
                {
                    m_nHeightForAnim++;
                    m_bChangeAnimation = true;
                    StartAnim(pPed);
                }
                else
                    StartAnim(pPed);
            }
            break;
        default:
            if (m_pAnim->GetCurrentTime() == m_pAnim->GetTotalTime() &&
                ((pPad && pPad->JumpJustDown()) || m_bForceClimb))
            {
                m_bChangeAnimation = true;
                m_nHeightForAnim++;
            }
            break;
        }
    }

    if (pPad && pPad->GetAbortClimb())
        MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL);
    else if ((m_nHeightForPos == CLIMB_VAULT || m_nHeightForPos == CLIMB_STANDUP) && m_pAnim &&
             m_pAnim->IsFlagSet(ABA_FLAG_ISPLAYING))
    {
        if (!TestForStandUp(pPed, vecTempHoldPos, fTempHoldHeading))
            MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL);
    }
    else if (m_nHeightForAnim == CLIMB_STANDUP && m_nHeightForPos <= CLIMB_PULLUP)
    {
        if (TestForVault(pPed, vecTempHoldPos, fTempHoldHeading))
            m_nHeightForAnim = CLIMB_VAULT;
    }

    pPed->m_fDesiredHeading = fTempHoldHeading;
    pPed->m_fCurrentHeading = fTempHoldHeading;
    pPed->SetOrientation(0.0f, 0.0f, fTempHoldHeading);
    return false;
}

void CTaskSimpleClimb::StartAnim(CPed *pPed)
{
    switch (m_nHeightForAnim)
    {
    case CLIMB_GRAB:
        if (m_pAnim)
        {
            m_pAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
            m_pAnim =
                CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_CLIMB_IDLE, 4.0f);
        }
        else
            m_pAnim =
                CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_CLIMB_GRAB, 8.0f);
        m_nHeightForPos = CLIMB_GRAB;
        m_bChangePosition = false;
        m_bChangeAnimation = false;
        break;
    case CLIMB_PULLUP:
        // pulling up straight from the jump (no grab first): start standing up at once
        if (m_nHeightForPos == CLIMB_NOT_READY)
        {
            m_nHeightForAnim = CLIMB_STANDUP;
            m_nHeightForPos = CLIMB_STANDUP;
            m_pAnim =
                CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_CLIMB_STANDUP, 4.0f);
            m_pAnim->ClearFlag(ABA_FLAG_ISPLAYING);
        }
        else
        {
            if (m_pAnim)
                m_pAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
            m_pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_CLIMB_PULLUP,
                                                   1000.0f);
            m_nHeightForPos = CLIMB_PULLUP;
        }
        m_bChangePosition = false;
        m_bChangeAnimation = false;
        break;
    case CLIMB_STANDUP:
        if (m_pAnim)
            m_pAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
        m_pAnim =
            CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_CLIMB_STANDUP, 1000.0f);
        m_bChangeAnimation = false;
        m_bChangePosition = true;
        break;
    case CLIMB_VAULT:
    {
        if (m_pAnim)
            m_pAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
        if (m_pAnim && m_pAnim->GetAnimId() == ANIM_STD_CLIMB_STANDUP)
            m_pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_CLIMB_VAULTOVER,
                                                   16.0f);
        else
            m_pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_CLIMB_VAULTOVER,
                                                   1000.0f);
        m_bChangeAnimation = false;
        m_bChangePosition = true;
        break;
    }
    case CLIMB_FINISHED:
    case CLIMB_FINISHED_V:
        CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, pPed->m_motionAnimGroup, ANIM_STD_IDLE, 1000.0f);
        pPed->SetMoveState(PEDMOVE_STILL);
        pPed->SetMoveAnim();
        if (pPed->GetPlayerData())
            pPed->GetPlayerData()->m_moveBlendRatio = 0.0f;

        if (m_pAnim)
            m_pAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);

        m_pAnim = CAnimManager::BlendAnimation(
            (RpClump *)pPed->m_pRwObject, ANIM_STD_PED,
            m_nHeightForAnim == CLIMB_FINISHED_V ? ANIM_STD_CLIMB_VAULTFINISH : ANIM_STD_CLIMB_STANDFINISH, 1000.0f);
        m_bChangeAnimation = false;
        m_bChangePosition = true;
        break;
    }

    if (m_pAnim)
    {
        m_pAnim->SetDeleteCallback(DeleteAnimClimbCB, this);

        if (pPed->GetPlayerData() && m_pAnim->IsFlagSet(ABA_FLAG_ISPLAYING))
        {
            switch (m_pAnim->GetAnimId())
            {
            case ANIM_STD_CLIMB_PULLUP:
            case ANIM_STD_CLIMB_STANDUP:
            case ANIM_STD_CLIMB_VAULTOVER:
                m_pAnim->SetSpeed(CStats::GetFatAndMuscleModifier(STAT_MODIFIER_CLIMB_SPEED));
                break;
            }
        }
    }
}

void CTaskSimpleClimb::DeleteAnimClimbCB(CAnimBlendAssociation *pAnim, void *pData)
{
    CTaskSimpleClimb *pTask = (CTaskSimpleClimb *)pData;
    pTask->m_pAnim = NULL;
}

void CTaskSimpleClimb::GetCameraTargetPos(CPed *pPed, CVector &vecTarget)
{
    vecTarget = pPed->GetPosition();

    if (m_pAnim)
    {
        float fAnimProgress = m_pAnim->GetCurrentTime() / m_pAnim->GetTotalTime();
        CVector vecDiff;

        switch (m_pAnim->GetAnimId())
        {
        case ANIM_STD_CLIMB_PULLUP:
            vecDiff.x = fAnimProgress * ms_fAtEdgeOffsetHorz;
            vecDiff.z = fAnimProgress * ms_fAtEdgeOffsetVert;

            vecDiff.x += (1.0f - fAnimProgress) * ms_fHangingOffsetHorz;
            vecDiff.z += (1.0f - fAnimProgress) * ms_fHangingOffsetVert;
            break;
        case ANIM_STD_CLIMB_STANDUP:
            vecDiff.x = fAnimProgress * ms_fStandUpOffsetHorz;
            vecDiff.z = fAnimProgress * ms_fStandUpOffsetVert;

            vecDiff.x += (1.0f - fAnimProgress) * ms_fAtEdgeOffsetHorz;
            vecDiff.z += (1.0f - fAnimProgress) * ms_fAtEdgeOffsetVert;
            break;
        case ANIM_STD_CLIMB_VAULTOVER:
            vecDiff.x = fAnimProgress * ms_fVaultOffsetHorz;
            vecDiff.z = fAnimProgress * ms_fVaultOffsetVert;

            vecDiff.x += (1.0f - fAnimProgress) * ms_fAtEdgeOffsetHorz;
            vecDiff.z += (1.0f - fAnimProgress) * ms_fAtEdgeOffsetVert;
            break;
        case ANIM_STD_CLIMB_STANDFINISH:
            vecDiff.x = ms_fStandUpOffsetHorz;
            vecDiff.z = ms_fStandUpOffsetVert;
            break;
        case ANIM_STD_FALL_GLIDE:
        case ANIM_STD_CLIMB_VAULTFINISH:
            vecDiff.x = ms_fVaultOffsetHorz;
            vecDiff.z = ms_fVaultOffsetVert;
            break;
        default:
            return;
        }

        float fTempHoldHeading = m_fHandholdHeading;
        CVector vecTempHoldPos = m_vecHandholdPos;
        if (m_pClimbEnt->GetIsPhysical())
        {
            vecTempHoldPos = m_pClimbEnt->GetMatrix() * vecTempHoldPos;
            fTempHoldHeading += m_pClimbEnt->GetHeading();
        }

        vecTarget = vecTempHoldPos;
        vecTarget.x -= vecDiff.x * CMaths::Sin(fTempHoldHeading);
        vecTarget.y += vecDiff.x * CMaths::Cos(fTempHoldHeading);
        vecTarget.z += vecDiff.z;
    }
}

static TweakFloat CLIMB_VAULT_STAND_DESIRED_ALPHA = -0.1f;
static TweakFloat CLIMB_VAULT_DROP_DESIRED_ALPHA = -0.6f;
static TweakFloat CLIMB_VAULT_DROP_STICK_X_RATE = -0.05f;
static TweakFloat CLIMB_VAULT_DROP_STICK_X_CAP = -0.05f;
static TweakFloat CLIMB_HOLD_IDLE_BETA_RATE = 0.02f;

void CTaskSimpleClimb::GetCameraStickModifier(CPed *pPed, float &fAlpha, float &fBeta, float &fStickAlpha,
                                              float &fStickBeta)
{
    if (m_pAnim && m_pAnim->GetAnimId() == ANIM_STD_CLIMB_VAULTOVER)
    {
        if (m_nFallAfterVault < 0)
        {
            float fTempHoldHeading = m_fHandholdHeading;
            CVector vecTargetPos = m_vecHandholdPos;
            if (m_pClimbEnt->GetIsPhysical())
            {
                vecTargetPos = m_pClimbEnt->GetMatrix() * vecTargetPos;
                fTempHoldHeading += m_pClimbEnt->GetHeading();
            }

            vecTargetPos.x -= CMaths::Sin(fTempHoldHeading) * ms_fVaultOffsetHorz;
            vecTargetPos.y += CMaths::Cos(fTempHoldHeading) * ms_fVaultOffsetHorz;
            vecTargetPos.z += ms_fVaultOffsetVert;

            CColPoint colPointStand;
            CEntity *pStandEnt = NULL;
            if (CWorld::ProcessVerticalLine(vecTargetPos, vecTargetPos.z - 3.0f, colPointStand, pStandEnt, true, true,
                                            false, true, false, false, NULL))
                m_nFallAfterVault = CMaths::Max(0.0f, vecTargetPos.z - colPointStand.GetPosition().z - 1.0f) * 10.0f;
            else
                m_nFallAfterVault = VAULT_FALL_UNKNOWN;
        }

        float fAlphaTarget = CLIMB_VAULT_STAND_DESIRED_ALPHA;
        if (m_nFallAfterVault > VAULT_DROP_MIN_FALL)
            fAlphaTarget = CLIMB_VAULT_DROP_DESIRED_ALPHA;

        if (fAlpha > fAlphaTarget)
            fStickAlpha =
                CMaths::Max(CLIMB_VAULT_DROP_STICK_X_CAP, (fAlpha - fAlphaTarget) * CLIMB_VAULT_DROP_STICK_X_RATE);
    }
    else if (m_pAnim && m_pAnim->GetAnimId() == ANIM_STD_CLIMB_IDLE)
    {
        float fPedBeta = pPed->GetHeading() - HALFPI;
        if (fPedBeta > fBeta + PI)
            fPedBeta -= TWOPI;
        else if (fPedBeta < fBeta - PI)
            fPedBeta += TWOPI;

        if (fPedBeta > fBeta + HALFPI + 0.2f)
            fStickBeta = CLIMB_HOLD_IDLE_BETA_RATE;
        else if (fPedBeta > fBeta + HALFPI && fStickBeta < 0.0f)
            fStickBeta = 0.0f;
        else if (fPedBeta < fBeta - HALFPI - 0.2f)
            fStickBeta = -CLIMB_HOLD_IDLE_BETA_RATE;
        else if (fPedBeta < fBeta - HALFPI && fStickBeta > 0.0f)
            fStickBeta = 0.0f;
    }
}

CEntity *CTaskSimpleClimb::TestForClimb(CPed *pPed, CVector &vecTargetPos, float &fGrabHeading, uint8 &nSurfaceType,
                                        bool bLaunch)
{
    CEntity *pGrabEnt = ScanToGrab(pPed, vecTargetPos, fGrabHeading, nSurfaceType, bLaunch, false, false, NULL);
    if (pGrabEnt)
    {
        float fTemp;
        CVector vecTemp;
        uint8 nTemp;

        CVector vecTempHoldPos = vecTargetPos;
        float fTempHoldHeading = fGrabHeading;
        if (pGrabEnt->GetIsPhysical())
        {
            vecTempHoldPos = pGrabEnt->GetMatrix() * vecTempHoldPos;
            fTempHoldHeading += pGrabEnt->GetHeading();
        }

        vecTempHoldPos.x -= CMaths::Sin(fTempHoldHeading) * ms_fAtEdgeOffsetHorz;
        vecTempHoldPos.y += CMaths::Cos(fTempHoldHeading) * ms_fAtEdgeOffsetHorz;
        vecTempHoldPos.z += ms_fAtEdgeOffsetVert;

        if (ScanToGrab(pPed, vecTemp, fTemp, nTemp, false, true, false, &vecTempHoldPos))
        {
            // no room to stand up at the edge: a heading below -1000 tells CTaskSimpleInAir to stop trying to climb
            fGrabHeading = CLIMB_HEADING_NO_ROOM;
            return NULL;
        }
    }
    return pGrabEnt;
}

bool CTaskSimpleClimb::TestForVault(CPed *pPed, CVector &vecHoldPos, float fHoldHeading)
{
    float fTemp;
    CVector vecTemp;
    uint8 nTemp;

    CVector vecTargetPos = vecHoldPos;
    vecTargetPos.x -= CMaths::Sin(fHoldHeading) * ms_fAtEdgeOffsetHorz;
    vecTargetPos.y += CMaths::Cos(fHoldHeading) * ms_fAtEdgeOffsetHorz;
    vecTargetPos.z += ms_fAtEdgeOffsetVert;

    if (!m_pClimbEnt->GetIsTypeVehicle() && !ScanToGrab(pPed, vecTemp, fTemp, nTemp, false, false, true, &vecTargetPos))
        return true;
    return false;
}

bool CTaskSimpleClimb::TestForStandUp(CPed *pPed, CVector &vecHoldPos, float fHoldHeading)
{
    float fTemp;
    CVector vecTemp;
    uint8 nTemp;

    CVector vecTargetPos = vecHoldPos;
    vecTargetPos.x -= CMaths::Sin(fHoldHeading) * ms_fAtEdgeOffsetHorz;
    vecTargetPos.y += CMaths::Cos(fHoldHeading) * ms_fAtEdgeOffsetHorz;
    vecTargetPos.z += ms_fAtEdgeOffsetVert;

    if (ScanToGrab(pPed, vecTemp, fTemp, nTemp, false, true, false, &vecTargetPos))
        return false;
    return true;
}

CEntity *CTaskSimpleClimb::ScanToGrab(CPed *pPed, CVector &vecTargetPos, float &fGrabHeading, uint8 &nSurfaceType,
                                      bool bLaunch, bool bTestStandup, bool bTestDropOtherSide, CVector *pAbsPos)
{
    if (!ms_ClimbColModel.m_pColData)
        CreateColModel();

    CVector vecOrigPos = pPed->GetPosition();
    if (pAbsPos)
        pPed->SetPosition(*pAbsPos);

    vecTargetPos = pPed->GetPosition();
    vecTargetPos += 10.0f * pPed->GetMatrix().GetForward();

    CEntity *pColEnt = NULL;
    CVector vecColCentre = pPed->GetMatrix() * ms_ClimbColModel.GetBoundSphere().m_vecCentre;

    // the sectors (50 units square, the map centred on sector 60, 60) the climb col model's bounding sphere covers
    int32 nLeft = CMaths::Floor((vecColCentre.x - ms_ClimbColModel.GetBoundSphere().m_fRadius) / WORLD_SECTOR_SIZE +
                                WORLD_SECTOR_OFFSET);
    int32 nBottom = CMaths::Floor((vecColCentre.y - ms_ClimbColModel.GetBoundSphere().m_fRadius) / WORLD_SECTOR_SIZE +
                                  WORLD_SECTOR_OFFSET);
    int32 nRight = CMaths::Floor((vecColCentre.x + ms_ClimbColModel.GetBoundSphere().m_fRadius) / WORLD_SECTOR_SIZE +
                                 WORLD_SECTOR_OFFSET);
    int32 nTop = CMaths::Floor((ms_ClimbColModel.GetBoundSphere().m_fRadius + vecColCentre.y) / WORLD_SECTOR_SIZE +
                               WORLD_SECTOR_OFFSET);

    CWorld::AdvanceCurrentScanCode();

    for (int32 y = nBottom; y <= nTop; y++)
    {
        for (int32 x = nLeft; x <= nRight; x++)
        {
            CSector &sector = CWorld::GetSector(x, y);
            CRepeatSector &rsector = CWorld::GetRepeatSector(x, y);

            CEntity *pTempEnt =
                ScanToGrabSectorList(sector.GetOverlapBuildingPtrList(), pPed, vecTargetPos, fGrabHeading, nSurfaceType,
                                     bLaunch, bTestStandup, bTestDropOtherSide);
            CEntity *pTempObj =
                ScanToGrabSectorList(rsector.GetOverlapObjectPtrList(), pPed, vecTargetPos, fGrabHeading, nSurfaceType,
                                     bLaunch, bTestStandup, bTestDropOtherSide);
            if (!pTempObj)
                pTempObj = ScanToGrabSectorList(rsector.GetOverlapVehiclePtrList(), pPed, vecTargetPos, fGrabHeading,
                                                nSurfaceType, bLaunch, bTestStandup, bTestDropOtherSide);

            if (pTempEnt == (CEntity *)1 || pTempObj == (CEntity *)1)
                return NULL;

            if (pTempObj)
                pTempEnt = pTempObj;

            if (pTempEnt)
            {
                if (bTestStandup || bTestDropOtherSide)
                {
                    if (pAbsPos)
                        pPed->SetPosition(vecOrigPos);
                    return pTempEnt;
                }
                pColEnt = pTempEnt;
            }
        }
    }

    if (pAbsPos)
        pPed->SetPosition(vecOrigPos);

    if (pColEnt && pColEnt->GetIsPhysical())
    {
        vecTargetPos = Invert(pColEnt->GetMatrix()) * vecTargetPos;
        fGrabHeading -= pColEnt->GetHeading();
    }
    return pColEnt;
}

CEntity *CTaskSimpleClimb::ScanToGrabSectorList(CPtrList &list, CPed *pPed, CVector &vecTargetPos, float &fGrabHeading,
                                                uint8 &nSurfaceType, bool bLaunch, bool bTestStandup,
                                                bool bTestDropOtherSide)
{
    static CMatrix matTestForEdge;
    CEntity *pFoundEntity = NULL;
    CVector vecCoords, vecDiff, vecNormal;
    float fRadius, fDistance;
    int32 nNumCols = 0;
    bool bSwimming = pPed->GetPedIntelligence()->GetTaskSwim() != NULL;

    int32 nFatPed = 0;
    if (pPed->GetPlayerData() && !pPed->GetPedIntelligence()->GetTaskSwim())
        nFatPed = CStats::GetFatAndMuscleModifier(STAT_MODIFIER_CLIMB_HEIGHT);

    CColModel *pUseColModel = &ms_ClimbColModel;
    if (bTestStandup)
        pUseColModel = &ms_StandupColModel;
    else if (bTestDropOtherSide)
        pUseColModel = &ms_VaultColModel;

    CCollisionData *pUseColData = pUseColModel->GetCollisionData();

    vecCoords = pPed->GetMatrix() * pUseColModel->GetBoundSphere().m_vecCentre;
    fRadius = pUseColModel->GetBoundSphere().m_fRadius;

    CPtrNode *pNode = list.GetHeadPtr();
    while (pNode)
    {
        CEntity *pEntity = (CEntity *)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pEntity->GetScanCode() != CWorld::GetCurrentScanCode())
        {
            pEntity->SetScanCode(CWorld::GetCurrentScanCode());

            if (pEntity->GetUsesCollision() &&
                (pEntity->GetIsTypeBuilding() ||
                 (pEntity->GetIsTypeObject() &&
                  (pEntity->GetIsStatic() || ((CPhysical *)pEntity)->m_nPhysicalFlags.bInfiniteMass) &&
                  !((CPhysical *)pEntity)->m_nPhysicalFlags.bHangingPhysics) ||
                 (pEntity->GetIsTypeVehicle() &&
                  (bTestStandup || bTestDropOtherSide ||
                   (bSwimming && ((CVehicle *)pEntity)->GetVehicleType() == VEHICLE_TYPE_BOAT) ||
                   (((CVehicle *)pEntity)->GetVehicleType() == VEHICLE_TYPE_TRAIN &&
                    ((CPhysical *)pEntity)->m_vecMoveSpeed.Magnitude() < 0.1f)))))
            {
                vecDiff = vecCoords - pEntity->GetBoundCentre();
                fDistance = vecDiff.Magnitude();

                if (fDistance < fRadius + pEntity->GetBoundRadius())
                {
                    int16 nNoOfSpheres = -1;
                    if (pEntity->GetIsTypeVehicle() && ((CVehicle *)pEntity)->GetVehicleType() == VEHICLE_TYPE_BOAT)
                    {
                        nNoOfSpheres = pEntity->GetColModel().GetCollisionData()->m_nNoOfSpheres;
                        pEntity->GetColModel().GetCollisionData()->m_nNoOfSpheres = 0;
                    }

                    nNumCols =
                        CCollision::ProcessColModels(pPed->GetMatrix(), *pUseColModel, pEntity->GetMatrix(),
                                                     pEntity->GetColModel(), CWorld::m_aTempColPts, NULL, NULL, false);
                    if (nNumCols > 0)
                    {
                        if (bTestStandup || bTestDropOtherSide)
                        {
                            if (pEntity->GetIsTypeVehicle() && nNoOfSpheres > -1)
                                pEntity->GetColModel().GetCollisionData()->m_nNoOfSpheres = nNoOfSpheres;
                            return pEntity;
                        }

                        // the piece types are the climb col model's sphere indices (CreateColModel): 0..3 straight up
                        // above the ped, then columns of six (4..9, 10..15, 16..21) further forward, each top to bottom
                        float fChangeInForwardPos = DotProduct(CWorld::m_aTempColPts[0].GetPosition() - vecTargetPos,
                                                               pPed->GetMatrix().GetForward());
                        if (CWorld::m_aTempColPts[0].GetPieceTypeA() != 0 &&
                            CWorld::m_aTempColPts[0].GetPieceTypeA() != 1 &&
                            CWorld::m_aTempColPts[0].GetPieceTypeA() != 2 &&
                            CWorld::m_aTempColPts[0].GetPieceTypeA() != 3 &&
                            ((CWorld::m_aTempColPts[0].GetPosition().z > vecTargetPos.z) ||
                             fChangeInForwardPos < 0.0f) &&
                            g_surfaceInfos.CanClimb(CWorld::m_aTempColPts[0].GetSurfaceTypeB()) &&
                            CWorld::m_aTempColPts[0].GetPieceTypeA() != 16 &&
                            CWorld::m_aTempColPts[0].GetPieceTypeA() != 4 &&
                            CWorld::m_aTempColPts[0].GetPieceTypeA() != 10 &&
                            ((bLaunch && nFatPed < 1) || (CWorld::m_aTempColPts[0].GetPieceTypeA() != 5 &&
                                                          CWorld::m_aTempColPts[0].GetPieceTypeA() != 11 &&
                                                          CWorld::m_aTempColPts[0].GetPieceTypeA() != 17)) &&
                            (nFatPed < 1 || (nFatPed == 1 && bLaunch) ||
                             (CWorld::m_aTempColPts[0].GetPieceTypeA() != 6 &&
                              CWorld::m_aTempColPts[0].GetPieceTypeA() != 12 &&
                              CWorld::m_aTempColPts[0].GetPieceTypeA() != 18)))
                        {
                            vecNormal = CWorld::m_aTempColPts[0].GetNormal();
                            if (vecNormal.x > 0.05f || vecNormal.x < -0.05f || vecNormal.y > 0.05f ||
                                vecNormal.y < -0.05f)
                            {
                                vecDiff = CWorld::m_aTempColPts[0].GetPosition() - pPed->GetPosition();
                                vecDiff.z = 0.0f;
                                if (DotProduct(vecNormal, vecDiff) < 0.0f)
                                    vecNormal *= -1.0f;

                                if (DotProduct(vecNormal, pPed->GetMatrix().GetForward()) > 0.3f)
                                {
                                    vecTargetPos = CWorld::m_aTempColPts[0].GetPosition();
                                    fGrabHeading = CMaths::ATan2(-vecNormal.x, vecNormal.y);
                                    nSurfaceType = CWorld::m_aTempColPts[0].GetSurfaceTypeB();
                                    pFoundEntity = pEntity;
                                }
                            }
                            else
                            {
                                vecTargetPos = CWorld::m_aTempColPts[0].GetPosition();
                                fGrabHeading = pPed->m_fCurrentHeading;
                                nSurfaceType = CWorld::m_aTempColPts[0].GetSurfaceTypeB();
                                pFoundEntity = pEntity;
                            }

                            matTestForEdge = pPed->GetMatrix();
                            matTestForEdge.SetTranslateOnly(CWorld::m_aTempColPts[0].GetPosition());
                            nNumCols = CCollision::ProcessColModels(matTestForEdge, ms_FindEdgeColModel,
                                                                    pEntity->GetMatrix(), pEntity->GetColModel(),
                                                                    CWorld::m_aTempColPts, NULL, NULL, false);
                            if (nNumCols > 0)
                            {
                                vecNormal = CWorld::m_aTempColPts[0].GetNormal();
                                if (vecNormal.x > 0.05f || vecNormal.x < -0.05f || vecNormal.y > 0.05f ||
                                    vecNormal.y < -0.05f)
                                {
                                    vecDiff = CWorld::m_aTempColPts[0].GetPosition() - pPed->GetPosition();
                                    vecDiff.z = 0.0f;
                                    if (DotProduct(vecNormal, vecDiff) < 0.0f)
                                        vecNormal *= -1.0f;

                                    if (DotProduct(vecNormal, pPed->GetMatrix().GetForward()) > 0.3f)
                                    {
                                        vecTargetPos = CWorld::m_aTempColPts[0].GetPosition();
                                        fGrabHeading = CMaths::ATan2(-vecNormal.x, vecNormal.y);
                                        nSurfaceType = CWorld::m_aTempColPts[0].GetSurfaceTypeB();
                                        pFoundEntity = pEntity;
                                    }
                                }
                                else
                                {
                                    vecTargetPos = CWorld::m_aTempColPts[0].GetPosition();
                                    nSurfaceType = CWorld::m_aTempColPts[0].GetSurfaceTypeB();
                                }
                            }
                        }
                        else
                        {
                            switch (CWorld::m_aTempColPts[0].GetPieceTypeA())
                            {
                            case 0:
                            case 1:
                            case 2:
                            case 3:
                            case 4:
                            case 10:
                                if (pEntity->GetIsTypeVehicle() && nNoOfSpheres > -1)
                                    pEntity->GetColModel().GetCollisionData()->m_nNoOfSpheres = nNoOfSpheres;
                                return (CEntity *)1;  // something is in the way: a sentinel, not an entity
                            }
                        }
                    }
                    if (pEntity->GetIsTypeVehicle() && nNoOfSpheres > -1)
                        pEntity->GetColModel().GetCollisionData()->m_nNoOfSpheres = nNoOfSpheres;
                }
            }
        }
    }
    return pFoundEntity;
}

bool CTaskSimpleClimb::CreateColModel()
{
    CCollisionData *pColData;

    ms_ClimbColModel.AllocateData(22, 0, 0, 0, 0, false);
    pColData = ms_ClimbColModel.GetCollisionData();
    pColData->m_pSphereArray[0].Set(0.4f, CVector(0.0f, -0.06f, 1.2f), 0, 0, 255);
    pColData->m_pSphereArray[1].Set(0.4f, CVector(0.0f, -0.06f, 1.7f), 1, 1, 255);
    pColData->m_pSphereArray[2].Set(0.4f, CVector(0.0f, -0.06f, 2.2f), 2, 2, 255);
    pColData->m_pSphereArray[3].Set(0.4f, CVector(0.0f, -0.06f, 2.5f), 3, 3, 255);
    pColData->m_pSphereArray[4].Set(0.4f, CVector(0.0f, 0.5f, 2.9f), 4, 4, 255);
    pColData->m_pSphereArray[5].Set(0.4f, CVector(0.0f, 0.5f, 2.4f), 5, 5, 255);
    pColData->m_pSphereArray[6].Set(0.4f, CVector(0.0f, 0.5f, 1.9f), 6, 6, 255);
    pColData->m_pSphereArray[7].Set(0.4f, CVector(0.0f, 0.5f, 1.4f), 7, 7, 255);
    pColData->m_pSphereArray[8].Set(0.4f, CVector(0.0f, 0.5f, 0.9f), 8, 8, 255);
    pColData->m_pSphereArray[9].Set(0.4f, CVector(0.0f, 0.5f, 0.4f), 9, 9, 255);
    pColData->m_pSphereArray[10].Set(0.4f, CVector(0.0f, 1.0f, 2.9f), 10, 10, 255);
    pColData->m_pSphereArray[11].Set(0.4f, CVector(0.0f, 1.0f, 2.4f), 11, 11, 255);
    pColData->m_pSphereArray[12].Set(0.4f, CVector(0.0f, 1.0f, 1.9f), 12, 12, 255);
    pColData->m_pSphereArray[13].Set(0.4f, CVector(0.0f, 1.0f, 1.4f), 13, 13, 255);
    pColData->m_pSphereArray[14].Set(0.4f, CVector(0.0f, 1.0f, 0.9f), 14, 14, 255);
    pColData->m_pSphereArray[15].Set(0.4f, CVector(0.0f, 1.0f, 0.4f), 15, 15, 255);
    pColData->m_pSphereArray[16].Set(0.4f, CVector(0.0f, 1.5f, 2.9f), 16, 16, 255);
    pColData->m_pSphereArray[17].Set(0.4f, CVector(0.0f, 1.5f, 2.4f), 17, 17, 255);
    pColData->m_pSphereArray[18].Set(0.4f, CVector(0.0f, 1.5f, 1.9f), 18, 18, 255);
    pColData->m_pSphereArray[19].Set(0.4f, CVector(0.0f, 1.5f, 1.4f), 19, 19, 255);
    pColData->m_pSphereArray[20].Set(0.4f, CVector(0.0f, 1.5f, 0.9f), 20, 20, 255);
    pColData->m_pSphereArray[21].Set(0.4f, CVector(0.0f, 1.5f, 0.4f), 21, 21, 255);
    ms_ClimbColModel.GetBoundSphere().Set(2.02f, CVector(0.0f, 0.75f, 1.65f));
    ms_ClimbColModel.GetBoundBox().Set(CVector(-0.4f, -0.46f, 0.0f), CVector(0.4f, 1.9f, 3.3f));
    ms_ClimbColModel.m_level = 0;

    ms_StandupColModel.AllocateData(7, 0, 0, 0, 0, false);
    pColData = ms_StandupColModel.GetCollisionData();
    pColData->m_pSphereArray[0].Set(0.35f, CVector(0.0f, 0.6f, 1.75f), 0, 0, 255);
    pColData->m_pSphereArray[1].Set(0.35f, CVector(0.0f, 0.6f, 1.3f), 1, 1, 255);
    pColData->m_pSphereArray[2].Set(0.35f, CVector(0.0f, 0.6f, 0.85f), 2, 2, 255);
    pColData->m_pSphereArray[3].Set(0.35f, CVector(0.0f, 0.3f, 0.65f), 3, 3, 255);
    pColData->m_pSphereArray[4].Set(0.35f, CVector(0.0f, 0.0f, 0.5f), 4, 4, 255);
    pColData->m_pSphereArray[5].Set(0.35f, CVector(0.0f, 0.0f, 0.1f), 5, 5, 255);
    pColData->m_pSphereArray[6].Set(0.35f, CVector(0.0f, 0.0f, -0.3f), 6, 6, 255);
    ms_StandupColModel.GetBoundSphere().Set(1.5f, CVector(0.0f, 0.3f, 0.7f));
    ms_StandupColModel.GetBoundBox().Set(CVector(-0.35f, -0.35f, -0.65f), CVector(0.35f, 0.95f, 2.1f));
    ms_StandupColModel.m_level = 0;

    ms_VaultColModel.AllocateData(6, 0, 0, 0, 0, false);
    pColData = ms_VaultColModel.GetCollisionData();
    pColData->m_pSphereArray[0].Set(0.3f, CVector(0.0f, 1.1f, -0.2f), 0, 0, 255);
    pColData->m_pSphereArray[1].Set(0.3f, CVector(0.0f, 1.1f, 0.2f), 1, 1, 255);
    pColData->m_pSphereArray[2].Set(0.3f, CVector(0.0f, 1.1f, 0.6f), 2, 2, 255);
    pColData->m_pSphereArray[3].Set(0.3f, CVector(0.0f, 0.7f, 0.6f), 3, 3, 255);
    pColData->m_pSphereArray[4].Set(0.3f, CVector(0.0f, 0.35f, 0.6f), 4, 4, 255);
    pColData->m_pSphereArray[5].Set(0.3f, CVector(0.0f, 0.0f, 0.6f), 5, 5, 255);
    ms_VaultColModel.GetBoundSphere().Set(1.15f, CVector(0.0f, 0.5f, 0.1f));
    ms_VaultColModel.GetBoundBox().Set(CVector(-0.35f, -0.35f, -0.6f), CVector(0.35f, 1.3f, 0.85f));
    ms_VaultColModel.m_level = 0;

    ms_FindEdgeColModel.AllocateData(16, 0, 0, 0, 0, false);
    pColData = ms_FindEdgeColModel.GetCollisionData();
    pColData->m_pSphereArray[0].Set(0.3f, CVector(0.0f, -0.5f, 0.5f), 0, 0, 255);
    pColData->m_pSphereArray[1].Set(0.3f, CVector(0.0f, -0.5f, 0.3f), 1, 1, 255);
    pColData->m_pSphereArray[2].Set(0.3f, CVector(0.0f, -0.5f, 0.1f), 2, 2, 255);
    pColData->m_pSphereArray[3].Set(0.3f, CVector(0.0f, -0.5f, -0.1f), 3, 3, 255);
    pColData->m_pSphereArray[4].Set(0.3f, CVector(0.0f, -0.3f, 0.5f), 4, 4, 255);
    pColData->m_pSphereArray[5].Set(0.3f, CVector(0.0f, -0.3f, 0.3f), 5, 5, 255);
    pColData->m_pSphereArray[6].Set(0.3f, CVector(0.0f, -0.3f, 0.1f), 6, 6, 255);
    pColData->m_pSphereArray[7].Set(0.3f, CVector(0.0f, -0.3f, -0.1f), 7, 7, 255);
    pColData->m_pSphereArray[8].Set(0.3f, CVector(0.0f, -0.1f, 0.5f), 8, 8, 255);
    pColData->m_pSphereArray[9].Set(0.3f, CVector(0.0f, -0.1f, 0.3f), 9, 9, 255);
    pColData->m_pSphereArray[10].Set(0.3f, CVector(0.0f, -0.1f, 0.1f), 10, 10, 255);
    pColData->m_pSphereArray[11].Set(0.3f, CVector(0.0f, -0.1f, -0.1f), 11, 11, 255);
    pColData->m_pSphereArray[12].Set(0.3f, CVector(0.0f, 0.1f, 0.5f), 12, 12, 255);
    pColData->m_pSphereArray[13].Set(0.3f, CVector(0.0f, 0.1f, 0.3f), 13, 13, 255);
    pColData->m_pSphereArray[14].Set(0.3f, CVector(0.0f, 0.1f, 0.1f), 14, 14, 255);
    pColData->m_pSphereArray[15].Set(0.3f, CVector(0.0f, 0.1f, -0.1f), 15, 15, 255);
    ms_FindEdgeColModel.GetBoundSphere().Set(0.9f, CVector(0.0f, -0.2f, 0.2f));
    ms_FindEdgeColModel.GetBoundBox().Set(CVector(-0.3f, -0.8f, -0.4f), CVector(0.3f, 0.4f, 0.8f));
    ms_FindEdgeColModel.m_level = 0;
    return true;
}

float CTaskSimpleJetPack::THRUST_NOMINAL = 0.8f;
float CTaskSimpleJetPack::THRUST_FULL = 0.6f;
float CTaskSimpleJetPack::THRUST_STRAFE = 0.3f;
float CTaskSimpleJetPack::THRUST_STOP = 0.5f;
float CTaskSimpleJetPack::THRUST_MAX_ANGLE = DEGTORAD(75.0f);
float CTaskSimpleJetPack::THRUST_MOVE_DAMPING = 0.02f;
float CTaskSimpleJetPack::JETPACK_TURN_RATE = -0.05f;
float CTaskSimpleJetPack::JETPACK_ANGLE_RATE = 0.9f;
float CTaskSimpleJetPack::LEG_SWING_MAX_ANGLE = DEGTORAD(45.0f);
float CTaskSimpleJetPack::LEG_SWING_DELTA_V_MULT = -0.2f;
float CTaskSimpleJetPack::LEG_SWING_GRAVITY_MULT = 0.01f;
float CTaskSimpleJetPack::LEG_SWING_DAMP_FRAC = 0.98f;
RwV3d JETPACK_POS_OFFSET = {0.1f, 0.08f, 0.0f};
RwV3d JETPACK_ROT_AXIS = {0.0f, 1.0f, 0.0f};

CTaskSimpleJetPack::CTaskSimpleJetPack(const CVector *pVecTargetPos, float fCruiseHeight, int32 nHoverTime,
                                       CEntity *pTargetEnt)
    : CTaskSimple(),
      m_bIsFinished(false),
      m_bAddedIdleAnim(false),
      m_bAnimsReferenced(false),
      m_bAttackButtonPressed(false),
      m_bSwitchedWeapons(false),
      m_vecOldSpeed(0.0f, 0.0f, 0.0f),
      m_fOldHeading(0.0f),
      m_pJetPackClump(NULL),
      m_pAnim(NULL),
      m_vecTargetPos(0.0f, 0.0f, 0.0f),
      m_fCruiseHeight(fCruiseHeight),
      m_nHoverTime(nHoverTime),
      m_nStartHover(0),
      m_pTargetEnt(pTargetEnt)
{
    m_nThrustStop = m_nThrustFwd = 0;
    m_fThrustStrafe = m_fThrustAngle = m_fLegSwingFwd = m_fLegSwingSide = m_fLegTwist = m_fLegSwingFwdSpeed =
        m_fLegSwingSideSpeed = m_fLegTwistSpeed = 0.0f;

    if (m_pTargetEnt)
        REGREF(m_pTargetEnt, &m_pTargetEnt);

    if (pVecTargetPos)
        m_vecTargetPos = *pVecTargetPos;

    m_pFxSysL = m_pFxSysR = NULL;
}

CTaskSimpleJetPack::~CTaskSimpleJetPack()
{
    if (m_pJetPackClump)
    {
        CClumpModelInfo *pModelInfo = CVisibilityPlugins::GetClumpModelInfo(m_pJetPackClump);
        pModelInfo->RemoveRef();
        if (IsClumpSkinned(m_pJetPackClump))
            RpClumpForAllAtomics(m_pJetPackClump, AtomicRemoveAnimFromSkinCB, NULL);
        RpClumpDestroy(m_pJetPackClump);
        m_pJetPackClump = NULL;
    }
    StopJetPackEffect();

    if (m_pTargetEnt)
        m_pTargetEnt->CleanUpOldReference(&m_pTargetEnt);
}

bool CTaskSimpleJetPack::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    if (pEvent)
    {
        if (pEvent->GetEventType() == CEventTypes::EVENT_DAMAGE &&
            (pPed->m_nHealth > 0.0f || (!pPed->GetIsStanding() && !pPed->m_nPhysicalFlags.bIsInWater)))
            return false;

        if (pPed->IsPlayer() && pEvent->GetEventType() == CEventTypes::EVENT_ON_FIRE)
            return true;

        if (pEvent->GetEventPriority() < E_PRIORITY_STUCK_IN_AIR)
            return false;
    }

    if (m_bSwitchedWeapons && pPed->IsPlayer())
    {
        pPed->ReplaceWeaponWhenExitingVehicle();
        m_bSwitchedWeapons = false;
    }

    m_bIsFinished = true;
    StopJetPackEffect();

    pPed->m_PedAudioEntity.TurnOffJetPack();
    return true;
}

bool CTaskSimpleJetPack::ProcessPed(CPed *pPed)
{
    if (m_bIsFinished)
    {
        if (m_bSwitchedWeapons && pPed->IsPlayer())
            pPed->ReplaceWeaponWhenExitingVehicle();
        StopJetPackEffect();
        return true;
    }

    if (!m_bSwitchedWeapons)
    {
        if (pPed->IsPlayer())
            pPed->RemoveWeaponWhenEnteringVehicle(1);
        m_bSwitchedWeapons = true;
    }

    pPed->m_nPedFlags.bCheckColAboveHead = true;

    if (ProcessAnims(pPed))
    {
        if (pPed->m_nHealth < 1.0f)
        {
            m_nThrustStop = 0;
            m_nThrustFwd = 0;
            m_fThrustAngle = 0.0f;
            m_fThrustStrafe += (CGeneral::GetRandomNumber() & 1) ? 1.0f : -1.0f;
            if (m_fThrustStrafe > 3.0f)
                m_fThrustStrafe = 3.0f;
            else if (m_fThrustStrafe < -3.0f)
                m_fThrustStrafe = -3.0f;

            pPed->m_fDesiredHeading += JETPACK_TURN_RATE *
                                       CMaths::Sin(CTimer::GetTimeInMilliseconds() * HALFPI / 1000.0f) *
                                       CGeneral::GetRandomNumberInRange(0.0f, 1.0f) * CTimer::GetTimeStep();

            if (pPed->GetPlayerData())
                pPed->GetPlayerData()->m_moveBlendRatio = 0.0f;
        }
        else if (pPed->IsPlayer())
            ProcessControlInput((CPlayerPed *)pPed);
        else
            ProcessControlAI(pPed);

        ProcessThrust(pPed);

        if (m_nThrustFwd > 0 || CMaths::Abs(m_fThrustStrafe) > 0.1f)
            pPed->SetIsStanding(false);
    }
    return false;
}

bool CTaskSimpleJetPack::ProcessAnims(CPed *pPed)
{
    if (CStreaming::HasModelLoaded(MODEL_JETPACK))
    {
        if (!m_pJetPackClump)
        {
            CBaseModelInfo *pModelInfo = CModelInfo::GetModelInfo(MODEL_JETPACK);
            m_pJetPackClump = (RpClump *)pModelInfo->CreateInstance();
            pModelInfo->AddRef();
        }
    }
    else
        CStreaming::RequestModel(MODEL_JETPACK, STRFLAG_FORCE_LOAD);

    if (m_pJetPackClump)
    {
        if (pPed->GetIsStanding())
        {
            if (pPed->IsPlayer())
                ((CPlayerPed *)pPed)->SetRealMoveAnim();
        }
        else
        {
            CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, pPed->m_motionAnimGroup, ANIM_STD_IDLE, 4.0f);
            pPed->SetMoveState(PEDMOVE_STILL);
        }
        return true;
    }
    return false;
}

void CTaskSimpleJetPack::ProcessControlInput(CPlayerPed *pPlayerPed)
{
    CPad *pPad = pPlayerPed->GetPadFromPlayer();
    CWeaponInfo *pWeaponInfo =
        CWeaponInfo::GetWeaponInfo(pPlayerPed->GetWeapon()->GetWeaponType(), pPlayerPed->GetWeaponSkill());

    if (pWeaponInfo->GetWeaponFireType() == FIRETYPE_INSTANT_HIT && (pWeaponInfo->m_nFlags & WEAPONINFO_AIMWITHARM) &&
        pPlayerPed->GetPedIntelligence()->GetTaskDefault() &&
        pPlayerPed->GetPedIntelligence()->GetTaskDefault()->GetTaskType() == CTaskTypes::TASK_SIMPLE_PLAYER_ON_FOOT)
        ((CTaskSimplePlayerOnFoot *)pPlayerPed->GetPedIntelligence()->GetTaskDefault())
            ->ProcessPlayerWeapon(pPlayerPed);

    CVector2D vec2DStickVector = CVector2D(pPad->GetPedWalkLeftRight(), pPad->GetPedWalkUpDown());
    float moveBlendRatio = vec2DStickVector.Magnitude() / 60.0f;

    if (CHID::GetInputType() == HID_INPUT_TYPE_KEYBOARD && !pPlayerPed->GetIsStanding())
    {
        vec2DStickVector = vec2DStickVector / 128.0f;

        CVector vecCamFront = TheCamera.Cams[TheCamera.ActiveCam].Front;
        if (TheCamera.GetLookDirection() != LOOKING_FORWARD)
            vecCamFront *= -1.0f;

        pPlayerPed->m_fDesiredHeading = CMaths::ATan2(-vecCamFront.x, vecCamFront.y);

        float fAngleRate = CMaths::Pow(JETPACK_ANGLE_RATE, CTimer::GetTimeStep());
        m_fThrustAngle = fAngleRate * m_fThrustAngle + (1.0f - fAngleRate) * vec2DStickVector.y * THRUST_MAX_ANGLE;

        if (vec2DStickVector.x < 0.0f)
            m_fThrustStrafe = CMaths::Max(-1.0f, m_fThrustStrafe - 0.1f * CTimer::GetTimeStep());
        else if (vec2DStickVector.x > 0.0f)
            m_fThrustStrafe = CMaths::Min(1.0f, m_fThrustStrafe + 0.1f * CTimer::GetTimeStep());
        else if (m_fThrustStrafe > 0.0f)
            m_fThrustStrafe = CMaths::Max(0.0f, m_fThrustStrafe - 0.05f * CTimer::GetTimeStep());
        else if (m_fThrustStrafe < 0.0f)
            m_fThrustStrafe = CMaths::Min(0.0f, m_fThrustStrafe + 0.05f * CTimer::GetTimeStep());
    }
    else if (pPlayerPed->GetWeaponLockOnTarget() || pPlayerPed->GetIsStanding() || pPad->GetTarget(false))
    {
        if (moveBlendRatio > 0.0f)
        {
            float fStickAngle =
                CGeneral::GetRadianAngleBetweenPoints(0.0f, 0.0f, -vec2DStickVector.x, vec2DStickVector.y);
            fStickAngle = fStickAngle - TheCamera.Orientation;
            fStickAngle = CGeneral::LimitRadianAngle(fStickAngle);

            pPlayerPed->m_fDesiredHeading = fStickAngle;
            m_fThrustAngle = -0.75f * THRUST_MAX_ANGLE * moveBlendRatio * 0.46875f;
        }
        else
        {
            pPlayerPed->GetPlayerData()->m_moveBlendRatio = 0.0f;
        }
    }
    else
    {
        vec2DStickVector = vec2DStickVector / 128.0f;

        if (vec2DStickVector.x != 0.0f)
        {
            pPlayerPed->m_fDesiredHeading += JETPACK_TURN_RATE * vec2DStickVector.x * CTimer::GetTimeStep();
            if (pPlayerPed->m_fDesiredHeading > PI)
                pPlayerPed->m_fDesiredHeading -= TWOPI;
            else if (pPlayerPed->m_fDesiredHeading < -PI)
                pPlayerPed->m_fDesiredHeading += TWOPI;
        }

        float fAngleRate = CMaths::Pow(JETPACK_ANGLE_RATE, CTimer::GetTimeStep());
        m_fThrustAngle = fAngleRate * m_fThrustAngle + (1.0f - fAngleRate) * vec2DStickVector.y * THRUST_MAX_ANGLE;
    }

    if (pPlayerPed->GetWeaponLockOnTarget() && !pPlayerPed->GetIsStanding())
    {
        CVector vecDelta = pPlayerPed->GetPosition() - pPlayerPed->GetWeaponLockOnTarget()->GetPosition();
        float fRangeLimit = 3.0f + 0.2f * CMaths::Abs(vecDelta.z);
        float fRange2D = vecDelta.Magnitude2D();
        if (fRange2D < fRangeLimit)
        {
            vecDelta.z = 0.0f;
            vecDelta /= CMaths::Max(0.1f, fRange2D);
            vecDelta *= 3.0f * (1.0f - fRange2D / fRangeLimit);
            pPlayerPed->ApplyMoveForce(vecDelta * 0.008f * THRUST_FULL * pPlayerPed->m_fMass * CTimer::GetTimeStep());
        }
    }

    if (CHID::GetInputType() == HID_INPUT_TYPE_KEYBOARD && !pPlayerPed->GetIsStanding())
    {
        m_nThrustStop = 0;
        if (pPad->GetBrake())
            m_nThrustFwd = -1;
        else if (pPad->GetAccelerate() || vec2DStickVector.y != 0.0f)
            m_nThrustFwd = 1;
        else
            m_nThrustFwd = 0;

        // Both hover blocks store m_nThrustStop before m_fThrustStrafe (arm64 keeps the order; both blocks are tail
        // merged, so they must agree). Where m_nThrustFwd goes is unconfirmed: either place matches both builds
        if (pPad->GetJetpackHover())
        {
            m_nThrustStop = 1;
            m_nThrustFwd = 0;
            m_fThrustStrafe = 0.0f;
        }

        // Not an else: the line table has this if at the hover if's depth (line 3866, column 6); after the hover
        // block's stores it tests 0 and does nothing
        if (m_fThrustStrafe > 0.0f)
            m_fThrustStrafe = CMaths::Max(0.0f, m_fThrustStrafe - 0.05f * CTimer::GetTimeStep());
        else if (m_fThrustStrafe < 0.0f)
            m_fThrustStrafe = CMaths::Min(0.0f, m_fThrustStrafe + 0.05f * CTimer::GetTimeStep());
    }
    else if (pPad->GetJetpackHover())
    {
        m_nThrustStop = 1;
        m_nThrustFwd = 0;
        m_fThrustStrafe = 0.0f;
    }
    else
    {
        m_nThrustFwd = 0;
        m_nThrustStop = 0;
    }

    if (pPad->GetAccelerate())
        m_nThrustFwd = 1;

    if (pPad->GetBrake())
        m_nThrustFwd = -1;

    int nLookUpDown = pPad->GetPedWalkUpDown();
    int nLookLeftRight = pPad->GetPedWalkLeftRight();

    if (CHID::GetInputType() == HID_INPUT_TYPE_KEYBOARD)
    {
        if (CHID::IsPressed(HID_MAPPING_FLIGHT_ASCEND, NULL))
            m_nThrustFwd = 1;
        if (CHID::IsPressed(HID_MAPPING_FLIGHT_DESCEND, NULL))
            m_nThrustFwd = -1;
        if (CHID::IsPressed(HID_MAPPING_FLIGHT_ASCEND, NULL) && CHID::IsPressed(HID_MAPPING_FLIGHT_DESCEND, NULL))
            m_nThrustFwd = 0;
    }

    // The line table puts the ABS tests a tab deeper than this if (lines 3910-3913, columns 6, 11 and 17): the
    // original nests them, with the else (a second `nLookLeftRight = 0`, merged with the first) after them
    if (m_nThrustFwd != 0 || !pPlayerPed->GetIsStanding())
    {
        if (ABS(nLookUpDown) > 64)
            nLookLeftRight = 0;
        else if (ABS(nLookLeftRight) > 64)
            m_nThrustFwd = 0;
    }
    else
        nLookLeftRight = 0;

    if ((pPad->GetLookLeft(true) || nLookLeftRight < 0) && !pPad->GetTarget(false))
        m_fThrustStrafe = CMaths::Max(-1.0f, m_fThrustStrafe - 0.1f * CTimer::GetTimeStep());
    else if ((pPad->GetLookRight(true) || nLookLeftRight > 0) && !pPad->GetTarget(false))
        m_fThrustStrafe = CMaths::Min(1.0f, m_fThrustStrafe + 0.1f * CTimer::GetTimeStep());
    else if (m_fThrustStrafe > 0.0f)
        m_fThrustStrafe = CMaths::Max(0.0f, m_fThrustStrafe - 0.05f * CTimer::GetTimeStep());
    else if (m_fThrustStrafe < 0.0f)
        m_fThrustStrafe = CMaths::Min(0.0f, m_fThrustStrafe + 0.05f * CTimer::GetTimeStep());

    if (moveBlendRatio > 0.0f)
    {
        float maxAccel = 0.07f * CTimer::GetTimeStep();
        if (moveBlendRatio - pPlayerPed->GetPlayerData()->m_moveBlendRatio > maxAccel)
            pPlayerPed->GetPlayerData()->m_moveBlendRatio += maxAccel;
        else
            pPlayerPed->GetPlayerData()->m_moveBlendRatio = moveBlendRatio;
    }
    else
        pPlayerPed->GetPlayerData()->m_moveBlendRatio = 0.0f;
}

void CTaskSimpleJetPack::DropJetPack(CPed *pPed)
{
#ifndef SAMP_BUILD
    if (!m_bIsFinished)
    {
        CVector vecPickUpPos;
        CPickups::CreatePickupCoorsCloseToCoors(pPed->GetPosition().x, pPed->GetPosition().y, pPed->GetPosition().z,
                                                &vecPickUpPos.x, &vecPickUpPos.y, &vecPickUpPos.z);
        CPickups::GenerateNewOne(vecPickUpPos, MODEL_JETPACK, CPickup::PICKUP_ONCE_TIMEOUT_SLOW, 0, 0, true, NULL);
    }
#endif

    MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL);
    m_nThrustStop = 0;
    m_nThrustFwd = 0;
    m_fThrustStrafe = 0.0f;
}

void CTaskSimpleJetPack::ProcessControlAI(CPed *pPed)
{
}

static TweakFloat JETPACK_HEIGHT_LIMIT_ABOVE_GROUND = 100.0f;
static TweakFloat JETPACK_LIMIT_Z_VEC = 0.75f;

void CTaskSimpleJetPack::ProcessThrust(CPed *pPed)
{
    CVector vecPreThrustSpeed = pPed->GetMoveSpeed();
#ifdef SAMP_BUILD
    // Remote SA-MP peds have their position and velocity driven by synced packets;
    // skip local thrust physics so we don't fight interpolation, while keeping leg swing and audio.
    if (pPed->IsPlayer())
#endif
    if (m_nThrustStop)
    {
        pPed->ApplyMoveForce(pPed->GetMatrix().GetUp() * 0.008f * pPed->m_fMass * CTimer::GetTimeStep());

        float fSpeed = pPed->m_vecMoveSpeed.MagnitudeSqr();
        float fForce = THRUST_STOP * 0.008f * CTimer::GetTimeStep();
        if (fForce * fForce > fSpeed)
            fForce *= 0.75f;

        if (fForce * fForce > fSpeed)
            pPed->SetMoveSpeed(0.0f, 0.0f, 0.0f);
        else
        {
            // brake against the motion. The minus is on the speed: line 3987's columns leave no room for it
            // (m_fMass at column 46 is `pPed->ApplyMoveForce(vecDirn*fForce*pPed->m_fMass` at three tabs)
            CVector vecDirn = -pPed->m_vecMoveSpeed / CMaths::Sqrt(fSpeed);
            pPed->ApplyMoveForce(vecDirn * fForce * pPed->m_fMass);
        }
    }
    else
    {
        float fHoverForce = THRUST_NOMINAL;
        if (m_nThrustFwd < 0)
            fHoverForce *= 0.5f;

        pPed->ApplyMoveForce(pPed->GetMatrix().GetUp() * 0.008f * fHoverForce * pPed->m_fMass * CTimer::GetTimeStep());

        if (m_nThrustFwd > 0)
        {
            CVector vecForce = -CMaths::Sin(m_fThrustAngle) * pPed->GetMatrix().GetForward() +
                               CMaths::Cos(m_fThrustAngle) * pPed->GetMatrix().GetUp();
            if (vecForce.z > JETPACK_LIMIT_Z_VEC)
                vecForce.z = JETPACK_LIMIT_Z_VEC;

            float fThrustLimit = 1.0f;
            if (pPed->GetPosition().z > TheCamera.CalculateGroundHeight(2) + JETPACK_HEIGHT_LIMIT_ABOVE_GROUND)
                fThrustLimit = CMaths::Max(0.0f, (pPed->GetPosition().z - (TheCamera.CalculateGroundHeight(2) +
                                                                           JETPACK_HEIGHT_LIMIT_ABOVE_GROUND)) /
                                                         -20.0f +
                                                     1.0f);

            pPed->ApplyMoveForce(vecForce * 0.008f * fThrustLimit * THRUST_FULL * pPed->m_fMass *
                                 CTimer::GetTimeStep());
        }

        if (m_fThrustStrafe != 0.0f)
            pPed->ApplyMoveForce(pPed->GetMatrix().GetRight() * m_fThrustStrafe * 0.008f * THRUST_STRAFE *
                                 pPed->m_fMass * CTimer::GetTimeStep());
    }

    CVector vecSpeedDelta = (pPed->GetMoveSpeed() - m_vecOldSpeed) + (pPed->GetMoveSpeed() - vecPreThrustSpeed);
    float fDampMult = CMaths::Pow(LEG_SWING_DAMP_FRAC, CTimer::GetTimeStep());

    float fChange = DotProduct(vecSpeedDelta, pPed->GetMatrix().GetForward());
    if (pPed->GetIsStanding() || pPed->GetWasStanding())
        fChange = 0.0f;

    m_fLegSwingFwdSpeed -= LEG_SWING_DELTA_V_MULT * fChange;
    m_fLegSwingFwdSpeed -= CMaths::Sin(m_fLegSwingFwd) * LEG_SWING_GRAVITY_MULT * CTimer::GetTimeStep();
    m_fLegSwingFwdSpeed *= fDampMult;

    m_fLegSwingFwd += CTimer::GetTimeStep() * m_fLegSwingFwdSpeed;
    if (m_fLegSwingFwd > LEG_SWING_MAX_ANGLE)
        m_fLegSwingFwd = LEG_SWING_MAX_ANGLE;
    else if (m_fLegSwingFwd < -LEG_SWING_MAX_ANGLE)
        m_fLegSwingFwd = -LEG_SWING_MAX_ANGLE;

    fChange = DotProduct(vecSpeedDelta, pPed->GetMatrix().GetRight());
    if (pPed->GetIsStanding() || pPed->GetWasStanding())
        fChange = 0.0f;

    m_fLegSwingSideSpeed -= LEG_SWING_DELTA_V_MULT * fChange;
    m_fLegSwingSideSpeed -= CMaths::Sin(m_fLegSwingSide) * LEG_SWING_GRAVITY_MULT * CTimer::GetTimeStep();
    m_fLegSwingSideSpeed *= fDampMult;

    m_fLegSwingSide += CTimer::GetTimeStep() * m_fLegSwingSideSpeed;
    if (m_fLegSwingSide > LEG_SWING_MAX_ANGLE)
        m_fLegSwingSide = LEG_SWING_MAX_ANGLE;
    else if (m_fLegSwingSide < -LEG_SWING_MAX_ANGLE)
        m_fLegSwingSide = -LEG_SWING_MAX_ANGLE;

    m_fLegTwist *= fDampMult;

#ifdef SAMP_BUILD
    if (pPed->IsPlayer())
#endif
    {
        float dragDv = 1.0f - THRUST_MOVE_DAMPING * pPed->m_vecMoveSpeed.Magnitude();
        pPed->SetMoveSpeed(pPed->m_vecMoveSpeed * CMaths::Pow(dragDv, CTimer::GetTimeStep()));
    }

    m_vecOldSpeed = pPed->GetMoveSpeed();

    if (!m_bIsFinished)
    {
        pPed->m_PedAudioEntity.TurnOnJetPack();
        pPed->m_PedAudioEntity.UpdateJetPack(m_nThrustFwd, m_fThrustAngle);
    }
}

void CTaskSimpleJetPack::ApplyRollAndPitch(CPed *pPed)
{
    if (!pPed->GetIsStanding() && !pPed->m_nPedFlags.bWasStanding)
    {
        RpHAnimBlendInterpFrame *iFrame = pPed->m_aPedFrames[PED_UPPERLEGL]->pStdKeyFrame;
        RtQuatRotate(&iFrame->q, &CPedIK::ZaxisIK, RADTODEG(m_fLegSwingFwd), rwCOMBINEPOSTCONCAT);
        RtQuatRotate(&iFrame->q, &CPedIK::YaxisIK, RADTODEG(m_fLegSwingSide), rwCOMBINEPOSTCONCAT);
        iFrame = pPed->m_aPedFrames[PED_UPPERLEGR]->pStdKeyFrame;
        RtQuatRotate(&iFrame->q, &CPedIK::ZaxisIK, RADTODEG(m_fLegSwingFwd), rwCOMBINEPOSTCONCAT);
        RtQuatRotate(&iFrame->q, &CPedIK::YaxisIK, RADTODEG(m_fLegSwingSide), rwCOMBINEPOSTCONCAT);

        pPed->m_nPedFlags.bUpdateMatricesRequired = true;
    }
}

void CTaskSimpleJetPack::RenderJetPack(CPed *pPed)
{
    if (m_pJetPackClump && !m_bIsFinished)
    {
        RpHAnimHierarchy *pHierarchy = GetAnimHierarchyFromSkinClump((RpClump *)pPed->m_pRwObject);
        // the jetpack hangs off the upper spine: the matrix array is indexed with the bone's tag (BONETAG_SPINE1 is 3,
        // its index too), the CU's only use of the BONETAG enum (unconfirmed)
        RwMatrix *pNodeMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[BONETAG_SPINE1];
        RwFrame *pJetPackFrame = RpClumpGetFrame(m_pJetPackClump);
        RwMatrix *pJetPackMatrix = RwFrameGetMatrix(pJetPackFrame);

        *pJetPackMatrix = *pNodeMatrix;

        RwMatrixTranslate(pJetPackMatrix, &JETPACK_POS_OFFSET, rwCOMBINEPRECONCAT);
        RwMatrixRotate(pJetPackMatrix, &JETPACK_ROT_AXIS, 90.0f, rwCOMBINEPRECONCAT);

        float fHeadingRotate = pPed->m_fDesiredHeading;
        if (fHeadingRotate > m_fOldHeading + PI)
            fHeadingRotate -= TWOPI;
        else if (fHeadingRotate < m_fOldHeading - PI)
            fHeadingRotate += TWOPI;

        static float JETPACK_STATIC_NOZZLE_HEADING_LIMIT = 0.2f;
        static float JETPACK_STATIC_NOZZLE_HEADING_MULT = 10.0f;
        static float JETPACK_STATIC_NOZZLE_ROTATE_PERIOD = 500.0f;

        fHeadingRotate -= m_fOldHeading;
        if (fHeadingRotate > JETPACK_STATIC_NOZZLE_HEADING_LIMIT)
            fHeadingRotate = JETPACK_STATIC_NOZZLE_HEADING_LIMIT;
        else if (fHeadingRotate < -JETPACK_STATIC_NOZZLE_HEADING_LIMIT)
            fHeadingRotate = -JETPACK_STATIC_NOZZLE_HEADING_LIMIT;
        fHeadingRotate = RADTODEG(fHeadingRotate) * JETPACK_STATIC_NOZZLE_HEADING_MULT;

        RwV3d pos;
        float fXRot, fYRot;
        RwMatrix *pNozzleMatrix;

        RwFrame *pNozzleFrame = CClumpModelInfo::GetFrameFromName(m_pJetPackClump, "jetball1");
        if (pNozzleFrame)
        {
            pNozzleMatrix = RwFrameGetMatrix(pNozzleFrame);
            pos = *RwMatrixGetPos(pNozzleMatrix);
            if (m_nThrustStop)
            {
                fXRot = CMaths::Sin(CTimer::GetTimeInMilliseconds() / (JETPACK_STATIC_NOZZLE_ROTATE_PERIOD / TWOPI)) *
                        45.0f;
                fYRot = CMaths::Cos(CTimer::GetTimeInMilliseconds() / (JETPACK_STATIC_NOZZLE_ROTATE_PERIOD / TWOPI)) *
                        45.0f;
            }
            else
            {
                fXRot = CMaths::Max(-90.0f, CMaths::Min(90.0f, RADTODEG(m_fThrustAngle) + fHeadingRotate));
                fYRot = CMaths::Max(0.0f, 45.0f * m_fThrustStrafe);
            }
            RwMatrixRotate(pNozzleMatrix, &CPedIK::XaxisIK, fXRot, rwCOMBINEREPLACE);
            RwMatrixRotate(pNozzleMatrix, &CPedIK::YaxisIK, fYRot, rwCOMBINEPRECONCAT);
            *RwMatrixGetPos(pNozzleMatrix) = pos;
        }

        pNozzleFrame = CClumpModelInfo::GetFrameFromName(m_pJetPackClump, "jetball2");
        if (pNozzleFrame)
        {
            pNozzleMatrix = RwFrameGetMatrix(pNozzleFrame);
            pos = *RwMatrixGetPos(pNozzleMatrix);
            if (m_nThrustStop)
            {
                fXRot = CMaths::Sin(CTimer::GetTimeInMilliseconds() / (JETPACK_STATIC_NOZZLE_ROTATE_PERIOD / TWOPI)) *
                        -45.0f;
                fYRot = CMaths::Cos(CTimer::GetTimeInMilliseconds() / (JETPACK_STATIC_NOZZLE_ROTATE_PERIOD / TWOPI)) *
                        45.0f;
            }
            else
            {
                fXRot = CMaths::Max(-90.0f, CMaths::Min(90.0f, RADTODEG(m_fThrustAngle) - fHeadingRotate));
                fYRot = CMaths::Min(0.0f, 45.0f * m_fThrustStrafe);
            }
            RwMatrixRotate(pNozzleMatrix, &CPedIK::XaxisIK, fXRot, rwCOMBINEREPLACE);
            RwMatrixRotate(pNozzleMatrix, &CPedIK::YaxisIK, fYRot, rwCOMBINEPRECONCAT);
            *RwMatrixGetPos(pNozzleMatrix) = pos;
        }

        RwFrameUpdateObjects(pJetPackFrame);

        RpClumpRender(m_pJetPackClump);

        DoJetPackEffect(pPed);
    }
    else
        StopJetPackEffect();

    m_fOldHeading = pPed->m_fCurrentHeading;
}

void CTaskSimpleJetPack::DoJetPackEffect(CPed *pPed)
{
    RwMatrix *pParentMat = pPed->GetRwMatrix();
    if (pParentMat)
    {
        if (!m_pFxSysL)
        {
            CVector offset(0.0f, 0.0f, 0.0f);
            m_pFxSysL = g_fxMan.CreateFxSystem("jetpack", &offset, pParentMat, false);
            if (m_pFxSysL)
            {
                m_pFxSysL->Play();
                m_pFxSysL->SetLocalParticles(true);
                m_pFxSysL->CopyParentMatrix();
                m_fxKeyTime = 0.0f;
            }
        }

        if (!m_pFxSysR)
        {
            CVector offset(0.0f, 0.0f, 0.0f);
            m_pFxSysR = g_fxMan.CreateFxSystem("jetpack", &offset, pParentMat, false);
            if (m_pFxSysR)
            {
                m_pFxSysR->Play();
                m_pFxSysR->SetLocalParticles(true);
                m_pFxSysR->CopyParentMatrix();
                m_fxKeyTime = 0.0f;
            }
        }
    }

    static CVector offset(0.0f, 0.0f, -0.15f);

    if (m_pFxSysL)
    {
        RwFrame *pNozzleFrame = CClumpModelInfo::GetFrameFromName(m_pJetPackClump, "jetball1");
        RwMatrix *pNozzleMatrix = RwFrameGetLTM(pNozzleFrame);
        m_pFxSysL->SetMatrix(pNozzleMatrix);
        m_pFxSysL->SetOffsetPos(&offset);
    }

    if (m_pFxSysR)
    {
        RwFrame *pNozzleFrame = CClumpModelInfo::GetFrameFromName(m_pJetPackClump, "jetball2");
        RwMatrix *pNozzleMatrix = RwFrameGetLTM(pNozzleFrame);
        m_pFxSysR->SetMatrix(pNozzleMatrix);
        m_pFxSysR->SetOffsetPos(&offset);
    }

    // the effect's key time (its flame size) eases toward 1 while thrusting, toward 0 otherwise
    int32 targetTime = GetThrust() || m_fThrustStrafe != 0.0f;

    if (m_fxKeyTime < targetTime)
    {
        m_fxKeyTime += 0.1f;
        if (m_fxKeyTime > 1.0f)
            m_fxKeyTime = 1.0f;
    }
    else if (m_fxKeyTime > targetTime)
    {
        m_fxKeyTime -= 0.1f;
        if (m_fxKeyTime < 0.0f)
            m_fxKeyTime = 0.0f;
    }

    if (m_pFxSysL)
        m_pFxSysL->SetConstTime(true, m_fxKeyTime);

    if (m_pFxSysR)
        m_pFxSysR->SetConstTime(true, m_fxKeyTime);
}

void CTaskSimpleJetPack::StopJetPackEffect()
{
    if (m_pFxSysL)
    {
        m_pFxSysL->Kill();
        m_pFxSysL = NULL;
    }
    if (m_pFxSysR)
    {
        m_pFxSysR->Kill();
        m_pFxSysR = NULL;
    }
}

CTaskComplexStuckInAir::CTaskComplexStuckInAir()
    : CTaskComplex()
{
}

CTaskComplexStuckInAir::~CTaskComplexStuckInAir()
{
}

CTask *CTaskComplexStuckInAir::CreateSubTask(const int iSubTaskType, CPed *pPed)
{
    CTask *pSubTask = NULL;
    switch (iSubTaskType)
    {
    case CTaskTypes::TASK_SIMPLE_STAND_STILL:
        pPed->SetIsStanding(true);
        pSubTask = new CTaskSimpleStandStill(5000, false, false, 8.0f);
        break;
    case CTaskTypes::TASK_COMPLEX_FALL_AND_GET_UP:
        pPed->GetPedIntelligence()->ClearPedStuckInAir();
        pSubTask = new CTaskComplexFallAndGetUp(ANIM_STD_HIGHIMPACT_BACK, ANIM_STD_PED, 1000);
        break;
    case CTaskTypes::TASK_COMPLEX_JUMP:
        pPed->SetIsStanding(true);
        pPed->GetPedIntelligence()->ClearPedStuckInAir();
        pSubTask = new CTaskComplexJump(CTaskComplexJump::CLIMB_DISABLE);
        break;
    case CTaskTypes::TASK_COMPLEX_FLEE_POINT:
    {
        pPed->SetIsStanding(true);
        CVector vecFleePos = pPed->GetPosition() - 0.5f * pPed->GetMatrix().GetForward();
        if (CGeneral::GetRandomNumber() & 1)
            vecFleePos += 0.5f * pPed->GetMatrix().GetRight();
        else
            vecFleePos -= 0.5f * pPed->GetMatrix().GetRight();
        pSubTask = new CTaskComplexFleePoint(vecFleePos, false, 5.0f, 10000);
        break;
    }
    }
    return pSubTask;
}

// the cases in the original's order (the line table): stand still, jump, then the fall and the flee
CTask *CTaskComplexStuckInAir::CreateNextSubTask(CPed *pPed)
{
    CTask *pNextSubTask = NULL;
    switch (m_pSubTask->GetTaskType())
    {
    case CTaskTypes::TASK_SIMPLE_STAND_STILL:
        if (pPed->GetPedIntelligence()->IsPedStuckInAir())
        {
            if (pPed->GetPlayerData())
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_STAND_STILL, pPed);
            else
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_JUMP, pPed);
        }
        else
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
        break;
    case CTaskTypes::TASK_COMPLEX_JUMP:
        if (pPed->GetPedIntelligence()->IsPedStuckInAir())
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_STAND_STILL, pPed);
        else if (pPed->GetPlayerData())
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
        else
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_FLEE_POINT, pPed);
        break;
    case CTaskTypes::TASK_COMPLEX_FALL_AND_GET_UP:
    case CTaskTypes::TASK_COMPLEX_FLEE_POINT:
        if (pPed->GetPedIntelligence()->IsPedStuckInAir())
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_STAND_STILL, pPed);
        else
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
        break;
    }
    return pNextSubTask;
}

CTask *CTaskComplexStuckInAir::CreateFirstSubTask(CPed *pPed)
{
    if (pPed->GetPedIntelligence()->IsPedStuckInAir() == CPedStuckChecker::PED_STUCK_JUMP_FALLOFF_SIDE)
        return CreateSubTask(CTaskTypes::TASK_COMPLEX_FALL_AND_GET_UP, pPed);
    return CreateSubTask(CTaskTypes::TASK_SIMPLE_STAND_STILL, pPed);
}

CTask *CTaskComplexStuckInAir::ControlSubTask(CPed *pPed)
{
    CTask *pNewSubTask = m_pSubTask;
    switch (m_pSubTask->GetTaskType())
    {
    case CTaskTypes::TASK_SIMPLE_STAND_STILL:
        if (pPed->GetPedIntelligence()->IsPedStuckInAir())
        {
            if (pPed->GetPlayerData())
            {
                CPad *pPad = ((CPlayerPed *)pPed)->GetPadFromPlayer();
                float fStickX = pPad->GetPedWalkLeftRight();
                float fStickY = pPad->GetPedWalkUpDown();
                if (fStickX != 0.0f || fStickY != 0.0f)
                {
                    float fNewHeading = CGeneral::GetRadianAngleBetweenPoints(0.0f, 0.0f, -fStickX, fStickY);
                    fNewHeading -= TheCamera.Orientation;
                    fNewHeading = CGeneral::LimitRadianAngle(fNewHeading);
                    pPed->m_fDesiredHeading = fNewHeading;
                }

                if (pPad->JumpJustDown())
                {
                    pNewSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_JUMP, pPed);
                }
            }

            pPed->SetIsStanding(true);
            pPed->m_nPedFlags.bIsInTheAir = false;

            // blend out the jump and fall anims (ANIM_STD_JUMP_LAUNCH to ANIM_STD_FALL_GLIDE)
            CAnimBlendAssociation *pAnim;
            for (int i = ANIM_STD_JUMP_LAUNCH; i <= ANIM_STD_FALL_GLIDE; i++)
            {
                pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPed->GetRwObject(), i);
                if (pAnim && pAnim->GetBlendAmount() > 0.0f && pAnim->GetBlendDelta() >= 0.0f)
                    pAnim->SetBlendDelta(-8.0f);
            }
        }
        else
            pNewSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
        break;
    case CTaskTypes::TASK_COMPLEX_FALL_AND_GET_UP:
        if (m_pSubTask->GetSubTask() && m_pSubTask->GetSubTask()->GetTaskType() == CTaskTypes::TASK_SIMPLE_FALL &&
            ((CTaskSimpleFall *)m_pSubTask->GetSubTask())->GetIsFinished())
        {
            if (pPed->GetPedIntelligence()->IsPedStuckInAir())
                pPed->SetIsStanding(true);
        }
        break;
    case CTaskTypes::TASK_COMPLEX_JUMP:
        if (pPed->GetPedIntelligence()->IsPedStuckInAir() && m_pSubTask->GetSubTask() &&
            (m_pSubTask->GetSubTask()->GetTaskType() == CTaskTypes::TASK_SIMPLE_IN_AIR ||
             (m_pSubTask->GetSubTask()->GetSubTask() &&
              m_pSubTask->GetSubTask()->GetSubTask()->GetTaskType() == CTaskTypes::TASK_SIMPLE_IN_AIR)))
            pNewSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_STAND_STILL, pPed);
        break;
    case CTaskTypes::TASK_COMPLEX_FLEE_POINT:
        if (pPed->GetPedIntelligence()->IsPedStuckInAir())
            pNewSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_STAND_STILL, pPed);
        break;
    }

    if (pNewSubTask != m_pSubTask)
        m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL);
    return pNewSubTask;
}
