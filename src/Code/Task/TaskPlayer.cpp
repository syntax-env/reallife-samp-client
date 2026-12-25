#include "TaskPlayer.h"
#include "TaskAttack.h"
#include "TaskManager.h"
#include "TaskJumpFall.h"
#include "TaskSecondary.h"
#include "TaskBasic.h"
#include "../Animation/AnimBlendAssociation.h"
#include "../Animation/AnimManager.h"
#include "../Animation/RpAnimBlend.h"
#include "../Audio/PC/GameAudioEvents.h"
#include "../Audio/PC/GlobalSpeechContexts.h"
#include "../Control/gamelogic.h"
#include "../Control/script.h"
#include "../Core/Crime.h"
#include "../Core/localisation.h"
#include "../Core/ropes.h"
#include "../Ragdoll/IKChain.h"
#include "../Core/Camera.h"
#include "../Core/Game.h"
#include "../Core/General.h"
#include "../Core/SurfaceTable.h"
#include "../FrontEnd/HID.h"
#include "../FrontEnd/MobileSettings.h"
#include "../Animation/AnimBlendAssocGroup.h"
#include "../Core/Pad.h"
#include "../Core/Stats.h"
#include "../Core/World.h"
#include "../Renderer/Streaming.h"
#include "../Vehicles/WaterLevel.h"
#include "../Weapons/Weapon.h"
#include "../Core/Timer.h"
#include "../Effects/fxManager.h"
#include "../Effects/fx.h"
#include "../Effects/fxSystem.h"
#include "../Effects/fxUtils.h"
#include "../RwStuff/handy.h"
#include "../../RWMBR/SDK/plugin/hanim/rphanim.h"
#include "../Event/EventGroup.h"
#include "../Event/EventTypes.h"
#include "../Event/Events.h"
#include "../Peds/Ped.h"
#include "../Peds/PedGroup.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/PlayerPed.h"
#include "../Core/player.h"
#include "../Weapons/WeaponEffects.h"
#include "../Weapons/WeaponInfo.h"

// names ours, not the original's (unconfirmed)
#define PLAYER_AIMED_WEAPON_ACCURACY 95  // the player's shooting accuracy with a weapon that can aim (100 without)
#define PLAYER_IDLE_ANIMS_AFTER_MS 10000  // no input for this long starts the player's idle anims,
#define PLAYER_IDLE_ANIM_INTERVAL_MS 20000  // one at most this often
#define PLAYER_SINGING_AFTER_MS 1200000  // game time after which an idle anim can come with singing
#define SWIM_PARTICLE_INTERVAL_MS 100  // the swimmer's wake and bubbles are added at most this often
#define SWIM_AI_BUBBLE_CHANCE 5  // percent chance of a bubble for a swimmer that isn't the player
#define SWIM_MAX_DIVE_ANGLE_DEG 80.0f  // the steepest dive angle, either way
#define SWIM_MIN_Z (-69.0f)  // the lowest a swimmer goes

float CTaskSimplePlayerOnFoot::FIGHTER_HEADING_CHANGE_RATE = -0.05f;
float CTaskSimplePlayerOnFoot::DUCK_HEADING_CHANGE_RATE = 0.05f;
float CTaskSimplePlayerOnFoot::SPRINT_THRESHOLD = 5.0f;
float CTaskSimplePlayerOnFoot::SPRINT_MAX = 11.0f;
float CTaskSimplePlayerOnFoot::SPRINT_TAPADD = 4.0f;
float CTaskSimplePlayerOnFoot::SPRINT_HOLDSUB = 0.7f;
float CTaskSimplePlayerOnFoot::SPRINT_RELEASESUB = 0.2f;

CTaskSimplePlayerOnFoot::CTaskSimplePlayerOnFoot()
    : CTaskSimple(),
      m_nPlayerIdlesAnimBlock(CAnimManager::GetAnimationBlockIndex("playidles")),
      m_fControlSprint(0.0f)
{
    m_nLastFrameProcessed = CTimer::m_FrameCounter;
    m_nFightIdleMoveCount = 0;
    m_lastLookAtEntity = NULL;
}

CTaskSimplePlayerOnFoot::~CTaskSimplePlayerOnFoot()
{
}

bool CTaskSimplePlayerOnFoot::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    bool bReturn;
    if (iPriority == ABORT_PRIORITY_IMMEDIATE)
    {
        pPed->GetPlayerData()->m_moveBlendRatio = 0.0f;
        CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, pPed->m_motionAnimGroup, ANIM_STD_IDLE, 1000.0f);
    }
    else if (iPriority == ABORT_PRIORITY_URGENT)
    {
        if (pPed->GetPedIntelligence()->GetTaskSecondaryAttack())
        {
            if (pEvent && pEvent->GetEventPriority() < E_PRIORITY_IN_AIR)
                return false;
            if (pEvent && pEvent->GetEventType() == CEventTypes::EVENT_DAMAGE)
            {
                if (pPed->GetPedIntelligence()->GetTaskSecondaryAttack()->GetTaskType() ==
                        CTaskTypes::TASK_SIMPLE_THROW ||
                    ((CEventDamage *)pEvent)->GetFallDown())
                    pPed->GetPedIntelligence()->GetTaskSecondaryAttack()->MakeAbortable(pPed, ABORT_PRIORITY_URGENT,
                                                                                        pEvent);
            }
            else if (pPed->GetPedIntelligence()->GetTaskSecondaryAttack())
            {
                bReturn = pPed->GetPedIntelligence()->GetTaskSecondaryAttack()->MakeAbortable(
                    pPed, ABORT_PRIORITY_URGENT, pEvent);
                if (bReturn != true)
                    return false;
            }
        }
    }
    else
        return false;

    if (pPed->GetWeaponLockOnTarget() || pPed->GetPlayerData()->m_bFreeAiming || TheCamera.Using1stPersonWeaponMode())
    {
        if (pEvent && (pEvent->GetEventType() == CEventTypes::EVENT_DAMAGE ||
                       pEvent->GetEventType() == CEventTypes::EVENT_IN_WATER))
        {
            CEventDamage *pDamageEvent = (CEventDamage *)pEvent;
            if (pEvent->GetEventType() == CEventTypes::EVENT_DAMAGE &&
                !(pDamageEvent->HasKilledPed() && pDamageEvent->m_bWitnessedFirstHand))
            {
                if (pPed->m_pAttachToEntity)
                    return true;
                if (!pDamageEvent->GetFallDown() && (pDamageEvent->GetWeaponUsed() < WEAPONTYPE_ARMOUR ||
                                                     pDamageEvent->GetWeaponUsed() == WEAPONTYPE_UZI_DRIVEBY))
                    return true;
            }
            TheCamera.ClearPlayerWeaponMode();
            CWeaponEffects::ClearCrossHair(pPed->GetPedType());
            pPed->SetWeaponLockOnTarget(NULL);
        }
    }
    return true;
}

void CheckForTargetToPutHandsUp(CPlayerPed *pPlayerPed, CPed *pTargetPed)
{
    if (CWeaponInfo::GetWeaponInfo(pPlayerPed->GetWeapon()->GetWeaponType(), WEAPONSKILL_STD)->GetWeaponFireType() ==
            FIRETYPE_INSTANT_HIT &&
        pTargetPed && pTargetPed->GetPedIntelligence()->IsInSeeingRange(pPlayerPed->GetPosition()) == true)
    {
        CTask *task = pTargetPed->GetPedIntelligence()->GetTaskEventResponse();
        if (!task || task->GetTaskType() != CTaskTypes::TASK_COMPLEX_REACT_TO_GUN_AIMED_AT)
        {
            if (pPlayerPed->GetWeapon()->GetWeaponType() != WEAPONTYPE_PISTOL_SILENCED)
                pPlayerPed->Say(CONTEXT_GLOBAL_PULL_GUN, 0, 1.0f, 0, 0, 0);
            CPedGroup *pPedGroup = CPedGroups::GetPedsGroup(pTargetPed);
            if (pPedGroup)
            {
                if (!CPedGroups::AreInSameGroup(pTargetPed, pPlayerPed))
                {
                    CEventGroupEvent groupEvent(pTargetPed, new CEventGunAimedAt(pPlayerPed));
                    pPedGroup->GetGroupIntelligence()->AddEvent(groupEvent);
                }
            }
            else
            {
                CEventGunAimedAt event(pPlayerPed);
                pTargetPed->GetPedIntelligence()->AddEvent(event, false);
            }
        }
    }
}

// The aiming condition's `(fire type != MELEE || WeaponType == KNIFE)` (line 603) is in the original's order, though
// the code tests the weapon type first: the early SimplifyCFG merges the knife test into the fire-type branch (an
// `or i1`: the knife block has no load), Reassociate puts the knife compare first, and instruction selection splits it
// back into two branches, the second without a debug location (the original's fire-type compare has no row of its
// own, and the knife compare sits at the `||` column). Written the other way round the two stay separate branches with
// their own heuristic probabilities, the targeting blocks' frequencies come out about 4% higher, and block placement
// puts the else-else after line 712 and line 626's `IsLockOnMode()` false path before the blocks the original lays
// out first.
// Unconfirmed: the stealth kill's nAttackCombo value (-1: jump threading removed the test at line 380, leaving only the
// sign extension the CTaskSimpleFight constructor shares), and the look-at condition's grouping (line 854: one line,
// with columns that fit `currTarget && (A) || (B)`, which keeps a NULL-target path the original doesn't have;
// `currTarget && (A || B)` gives the original's code).
void CTaskSimplePlayerOnFoot::ProcessPlayerWeapon(CPlayerPed *pPlayerPed)
{
    if (CTheScripts::bDrawCrossHair == SCRIPT_CROSSHAIR_CAMERA)
        return;

    CPad *pPad = pPlayerPed->GetPadFromPlayer();
    CWeaponInfo *pWeaponInfo =
        CWeaponInfo::GetWeaponInfo(pPlayerPed->GetWeapon()->GetWeaponType(), pPlayerPed->GetWeaponSkill());
    eWeaponType WeaponType = pPlayerPed->GetWeapon()->GetWeaponType();

    CPed *pTargetPed = NULL;
    if (pPlayerPed->GetWeaponLockOnTarget() && pPlayerPed->GetWeaponLockOnTarget()->GetIsTypePed())
        pTargetPed = (CPed *)pPlayerPed->GetWeaponLockOnTarget();
    if (pPlayerPed->GetMagnetizeTarget() && pPlayerPed->GetMagnetizeTarget()->GetIsTypePed())
        pTargetPed = (CPed *)pPlayerPed->GetMagnetizeTarget();

    CVehicle *pTargetVehicle = NULL;
    if (pPlayerPed->GetWeaponLockOnTarget() && pPlayerPed->GetWeaponLockOnTarget()->GetIsTypeVehicle())
        pTargetVehicle = (CVehicle *)pPlayerPed->GetWeaponLockOnTarget();
    if (pPlayerPed->GetMagnetizeTarget() && pPlayerPed->GetMagnetizeTarget()->GetIsTypeVehicle())
        pTargetVehicle = (CVehicle *)pPlayerPed->GetMagnetizeTarget();

    if (pPlayerPed->GetPlayerData()->m_bHaveTargetSelected && !pPlayerPed->m_pEntLockOnTarget)
    {
        TheCamera.ClearPlayerWeaponMode();
        CWeaponEffects::ClearCrossHair(pPlayerPed->GetPedType());
    }

    if (pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_CANAIM))
        pPlayerPed->SetShootingAccuracy(PLAYER_AIMED_WEAPON_ACCURACY);
    else
        pPlayerPed->SetShootingAccuracy(100);

    if (pPad->WeaponJustDown(pPlayerPed, true, false) == true &&
        (pTargetPed || (CHID::GetInputType() == HID_INPUT_TYPE_KEYBOARD && pPlayerPed->m_pMouseLockOnRecruitPed)))
        pPlayerPed->PlayerHasJustAttackedSomeone();

    if (!pPlayerPed->m_pFire &&
        (pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_FIRSTPERSON) || WeaponType == WEAPONTYPE_COUNTRYRIFLE))
    {
        if (!TheCamera.Using1stPersonWeaponMode() &&
            (pPad->GetEnterTargeting() ||
             (pPad->GetTarget(false) == true && m_nLastFrameProcessed < CTimer::m_FrameCounter - 1)))
        {
            switch (WeaponType)
            {
            case WEAPONTYPE_ROCKETLAUNCHER:
                TheCamera.SetNewPlayerWeaponMode(CCam::MODE_ROCKETLAUNCHER, 0, 0);
                break;
            case WEAPONTYPE_ROCKETLAUNCHER_HS:
            {
                CPlayerPedData *pPlayerPedData = pPlayerPed->GetPlayerData();
                pPlayerPedData->m_FireHSMissilePressedTime = CTimer::GetTimeInMilliseconds();
                pPlayerPedData->m_LastHSMissileTarget = NULL;
                TheCamera.SetNewPlayerWeaponMode(CCam::MODE_ROCKETLAUNCHER_HS, 0, 0);
                break;
            }
            case WEAPONTYPE_SNIPERRIFLE:
                TheCamera.SetNewPlayerWeaponMode(CCam::MODE_SNIPER, 0, 0);
                break;
            case WEAPONTYPE_CAMERA:
                TheCamera.SetNewPlayerWeaponMode(CCam::MODE_CAMERA, 0, 0);
                break;
            default:
                TheCamera.SetNewPlayerWeaponMode(CCam::MODE_M16_1STPERSON, 0, 0);
                break;
            }
            pPlayerPed->SetPedState(PED_SNIPER_MODE);
            return;
        }
        else if (!TheCamera.Using1stPersonWeaponMode() && pPad->WeaponUsesTargetingButton() == true)
        {
            if (pPlayerPed->GetPedIntelligence()->GetTaskUseGun())
                pPlayerPed->GetPedIntelligence()->GetTaskUseGun()->PlayerPassiveControlGun();
            pPlayerPed->GetPlayerData()->m_bHaveTargetSelected = false;
            return;
        }
    }
    else if (WeaponType == WEAPONTYPE_ROCKETLAUNCHER_HS && !pPad->GetTarget(false))
    {
        CPlayerPedData *pPlayerPedData = pPlayerPed->GetPlayerData();
        pPlayerPedData->m_FireHSMissilePressedTime = 0;
        pPlayerPedData->m_LastHSMissileTarget = NULL;
    }

    if (pWeaponInfo->GetWeaponFireType() == FIRETYPE_MELEE)
    {
        int8 nAttackCombo = 0;
        CAnimBlendAssociation *pStealthReadyAnim = NULL;

        if (pTargetPed || pPad->GetTarget(false) || pPlayerPed->GetPedIntelligence()->GetTaskSecondaryAttack())
        {
#ifndef SAMP_BUILD
            if (!pTargetPed && CHID::GetInputType() == HID_INPUT_TYPE_KEYBOARD && pPlayerPed->m_pMouseLockOnRecruitPed)
                pTargetPed = pPlayerPed->m_pMouseLockOnRecruitPed;

            if (pTargetPed && pPlayerPed->GetPlayerData()->m_moveBlendRatio < 1.9f &&
                pPlayerPed->GetMoveState() != PEDMOVE_SPRINT &&
                !pPlayerPed->GetPedIntelligence()->GetTaskSecondaryAttack() && pWeaponInfo->GetStealthAnimGroup() &&
                CAnimManager::GetAnimBlendAssoc(pWeaponInfo->GetStealthAnimGroup())->GetAnimBlock() &&
                CAnimManager::GetAnimBlendAssoc(pWeaponInfo->GetStealthAnimGroup())->GetAnimBlock()->m_loaded &&
                pPlayerPed->GetPedIntelligence()->TestForStealthKill(pTargetPed, false) == true)
            {
                if (pPlayerPed->m_nPedFlags.bIsDucking)
                {
                    if (pPlayerPed->GetPedIntelligence()->GetTaskDuck(true) &&
                        pPlayerPed->GetPedIntelligence()->GetTaskDuck(true)->StopAimGun())
                        pStealthReadyAnim = RpAnimBlendClumpGetFirstAssociation((RpClump *)pPlayerPed->GetRwObject());
                    else
                        pStealthReadyAnim =
                            CAnimManager::BlendAnimation((RpClump *)pPlayerPed->m_pRwObject,
                                                         pWeaponInfo->GetStealthAnimGroup(), ANIM_STEALTH_READY, 8.0f);
                }
            }
            else
            {
                pStealthReadyAnim =
                    RpAnimBlendClumpGetAssociation((RpClump *)pPlayerPed->m_pRwObject, ANIM_STEALTH_READY);
                if (pStealthReadyAnim)
                    pStealthReadyAnim->SetBlendAmount(-2.0f);
            }
#endif

            int8 nButtonPress = pPad->MeleeAttackJustDown();
#ifdef SAMP_BUILD
            // Disable GTA:SA's single-player stealth-kill lock (causes SA-MP freeze/desync);
            // FiveM-style 2-hit lunge-stab combat is handled cleanly in port/samp/.
            if (nButtonPress == 1)
            {
                nAttackCombo = MCOMMAND_ATTACK_1;
            }
#else
            if (nButtonPress && pStealthReadyAnim && pStealthReadyAnim->GetBlendAmount() > 0.5f && pTargetPed &&
                pPlayerPed->GetPedIntelligence()->TestForStealthKill(pTargetPed, true))
            {
                nAttackCombo = -1;
            }
            else if (nButtonPress == 1)
            {
                nAttackCombo = MCOMMAND_ATTACK_1;
            }
#endif
            else if (nButtonPress == 2)
            {
                nAttackCombo = MCOMMAND_ATTACK_2;
            }
            else if (pPad->GetBlock())
            {
                nAttackCombo = MCOMMAND_BLOCK;
            }
            else if (pPad->GetMeleeAttack() && WeaponType == WEAPONTYPE_CHAINSAW &&
                     pPlayerPed->GetPedIntelligence()->GetTaskSecondaryAttack())
            {
                nAttackCombo = MCOMMAND_ATTACK_1;
            }

            if (nAttackCombo == MCOMMAND_ATTACK_2 &&
                CWeaponInfo::GetWeaponInfo(pPlayerPed->GetWeapon()->GetWeaponType(), WEAPONSKILL_STD)
                    ->IsWeaponFlagSet(WEAPONINFO_HEAVY))
                nAttackCombo = MCOMMAND_ATTACK_1;
        }
        else
        {
            bool bCarryingItem =
                pPlayerPed->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_SIMPLE_HOLD_ENTITY) != NULL;
            if (!TheCamera.Using1stPersonWeaponMode() && !bCarryingItem && !CRopes::IsPlayerControllingACrane() &&
                pPad->MeleeAttackJustDown())
                nAttackCombo =
                    CHID::IsPressed(HID_MAPPING_ENTER_AND_EXIT_TARGETING, NULL) ? MCOMMAND_ATTACK_2 : MCOMMAND_ATTACK_1;

            if (pPad->GetBlock())
                nAttackCombo = MCOMMAND_BLOCK;

            pStealthReadyAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPlayerPed->m_pRwObject, ANIM_STEALTH_READY);
            if (pStealthReadyAnim)
                pStealthReadyAnim->SetBlendAmount(-2.0f);
        }

        if (nAttackCombo)
        {
            // The value is unconfirmed: jump threading removed this test (line 380 keeps only the sign extension the
            // CTaskSimpleFight constructor's argument shares), and the stealth path's DBG_VALUE went with it
            if (nAttackCombo == -1)
            {
                CTask *pTaskKill = new CTaskSimpleStealthKill(true, pTargetPed, pWeaponInfo->GetStealthAnimGroup());
                pPlayerPed->GetPedIntelligence()->AddTaskPrimary(pTaskKill, false);

                CPed *pHitPed = pTargetPed;
                CPedDamageResponseCalculator damageResponseCalculator(
                    pPlayerPed, 0.0f, pPlayerPed->GetWeapon()->GetWeaponType(), PED_SPHERE_CHEST, false);
                CEventDamage event(pPlayerPed, CTimer::GetTimeInMilliseconds(),
                                   pPlayerPed->GetWeapon()->GetWeaponType(), PED_SPHERE_CHEST, 0, false,
                                   pHitPed->m_nPedFlags.bInVehicle);
                if (event.AffectsPed(pHitPed) == true)
                {
                    damageResponseCalculator.ComputeDamageResponse(pHitPed, event.GetDamageResponseData(), false);
                    pHitPed->GetPedIntelligence()->AddEvent(event, false);
                    CCrime::ReportCrime(CRIME_STAB_PED, pHitPed, pPlayerPed);
                    pPlayerPed->m_PedWeaponAudioEntity.AddAudioEvent(AUDIO_EVENT_WEAPON_STEALTH_KILL);
                }
                pPlayerPed->ClearWeaponTarget();
            }
            else if (!pPlayerPed->GetPedIntelligence()->GetTaskSecondaryAttack())
                pPlayerPed->GetPedIntelligence()->AddTaskSecondaryAttack(
                    new CTaskSimpleFight(pPlayerPed->GetWeaponLockOnTarget(), nAttackCombo, 2000));
            else if (pPlayerPed->GetPedIntelligence()->GetTaskFighting())
                ((CTaskSimpleFight *)pPlayerPed->GetPedIntelligence()->GetTaskSecondaryAttack())
                    ->ControlFight(pPlayerPed->GetWeaponLockOnTarget(), nAttackCombo);
        }
        else
        {
            if (pPlayerPed->GetPedIntelligence()->GetTaskFighting())
            {
                CTaskSimpleFight *pFightTask =
                    (CTaskSimpleFight *)pPlayerPed->GetPedIntelligence()->GetTaskSecondaryAttack();
                if (pPlayerPed->GetMoveState() == PEDMOVE_STILL && pPad->GetSprint(0) == true)
                    pFightTask->ControlFight(pPlayerPed->GetWeaponLockOnTarget(), MCOMMAND_END_QUICK);
                else if (pPlayerPed->GetPlayerData()->m_nChosenWeapon != pPlayerPed->m_nCurrentWeapon)
                    pFightTask->ControlFight(pPlayerPed->GetWeaponLockOnTarget(), MCOMMAND_END_SLOW);
                else
                    pFightTask->ControlFight(pPlayerPed->GetWeaponLockOnTarget(), MCOMMAND_IDLE);
            }
        }
    }
    else if (pWeaponInfo->GetWeaponFireType() == FIRETYPE_USE)
    {
        if (pPad->WeaponJustDown(pPlayerPed, false, true) == true)
        {
            switch (pPlayerPed->GetWeapon()->GetWeaponType())
            {
            case WEAPONTYPE_DETONATOR:
                pPlayerPed->GetWeapon()->Fire(pPlayerPed, &pPlayerPed->GetPosition(), &pPlayerPed->GetPosition(), NULL,
                                              NULL, NULL);
                break;
            case WEAPONTYPE_NIGHTVISION:
            case WEAPONTYPE_INFRARED:
                if (!pPlayerPed->GetPedIntelligence()->GetTaskPrimary())
                {
                    pPlayerPed->GetPedIntelligence()->AddTaskPrimary(new CTaskComplexUseGoggles(), false);
                    pPlayerPed->GetPlayerData()->m_bDontAllowWeaponChange = true;
                }
                break;
            default:
                break;
            }
        }
    }
    else if (pPlayerPed->GetMoveState() != PEDMOVE_SPRINT &&
             pPlayerPed->GetPlayerData()->m_nChosenWeapon == pPlayerPed->m_nCurrentWeapon &&
             pPad->GetWeapon(pPlayerPed, true))
    {
        switch (pWeaponInfo->GetWeaponFireType())
        {
        case FIRETYPE_INSTANT_HIT:
        case FIRETYPE_AREA_EFFECT:
        {
            int8 nCommand = GCOMMAND_FIRE;
            if (CTaskSimpleUseGun::RequirePistolWhip(pPlayerPed, pPlayerPed->GetWeaponLockOnTarget()))
                nCommand = GCOMMAND_PISTOLWHIP;
            else if (pPlayerPed->GetWeapon()->GetWeaponState() == WEAPONSTATE_RELOADING)
            {
                if (!pPad->GetTarget(false) && !pPlayerPed->GetWeaponLockOnTarget() &&
                    !pPlayerPed->GetPlayerData()->m_bFreeAiming)
                    break;
                nCommand = GCOMMAND_AIM;
            }

            if (!pPlayerPed->GetPedIntelligence()->GetTaskSecondaryAttack())
            {
                pPlayerPed->GetPedIntelligence()->AddTaskSecondaryAttack(new CTaskSimpleUseGun(
                    pPlayerPed->GetWeaponLockOnTarget(), CVector(0.0f, 0.0f, 0.0f), nCommand, 1, false));
                pPlayerPed->GetPlayerData()->m_fAttackButtonCounter = 0.0f;
            }
            else if (pPlayerPed->GetPedIntelligence()->GetTaskSecondaryAttack()->GetTaskType() !=
                     CTaskTypes::TASK_SIMPLE_USE_GUN)
                pPlayerPed->GetPedIntelligence()->GetTaskSecondaryAttack()->MakeAbortable(pPlayerPed,
                                                                                          ABORT_PRIORITY_URGENT, NULL);
            else if (pPlayerPed->GetPedIntelligence()->GetTaskUseGun())
                ((CTaskSimpleUseGun *)pPlayerPed->GetPedIntelligence()->GetTaskSecondaryAttack())
                    ->ControlGun(pPlayerPed, pPlayerPed->GetWeaponLockOnTarget(), nCommand);

            if (!pPad->GetTarget(false) && pPlayerPed->GetWeapon()->GetWeaponType() == WEAPONTYPE_EXTINGUISHER)
                pPlayerPed->GetPlayerData()->m_fLookPitch = -CWeapon::ms_fExtinguisherAimAngle;
            break;
        }
        case FIRETYPE_PROJECTILE:
            if (pPlayerPed->GetWeapon()->GetWeaponType() == WEAPONTYPE_ROCKETLAUNCHER ||
                pPlayerPed->GetWeapon()->GetWeaponType() == WEAPONTYPE_ROCKETLAUNCHER_HS)
            {
                int8 nCommand = GCOMMAND_FIRE;
                if (pPlayerPed->GetWeapon()->GetWeaponState() == WEAPONSTATE_RELOADING)
                    nCommand = GCOMMAND_AIM;
                if (!pPlayerPed->GetPedIntelligence()->GetTaskSecondaryAttack())
                    pPlayerPed->GetPedIntelligence()->AddTaskSecondaryAttack(new CTaskSimpleUseGun(
                        pPlayerPed->GetWeaponLockOnTarget(), CVector(0.0f, 0.0f, 0.0f), nCommand, 1, false));
                else if (pPlayerPed->GetPedIntelligence()->GetTaskSecondaryAttack()->GetTaskType() !=
                         CTaskTypes::TASK_SIMPLE_USE_GUN)
                    pPlayerPed->GetPedIntelligence()->GetTaskSecondaryAttack()->MakeAbortable(
                        pPlayerPed, ABORT_PRIORITY_URGENT, NULL);
                else if (pPlayerPed->GetPedIntelligence()->GetTaskUseGun())
                    ((CTaskSimpleUseGun *)pPlayerPed->GetPedIntelligence()->GetTaskSecondaryAttack())
                        ->ControlGun(pPlayerPed, pPlayerPed->GetWeaponLockOnTarget(), nCommand);
            }
            else if (!pPlayerPed->GetPedIntelligence()->GetTaskSecondaryAttack() &&
                     pPad->WeaponJustDown(pPlayerPed, true, true) == true)
                pPlayerPed->GetPedIntelligence()->AddTaskSecondaryAttack(
                    new CTaskSimpleThrowProjectile(NULL, CVector(0.0f, 0.0f, 0.0f)));
            else if (pPlayerPed->GetPedIntelligence()->GetTaskSecondaryAttack() &&
                     pPlayerPed->GetPedIntelligence()->GetTaskSecondaryAttack()->GetTaskType() !=
                         CTaskTypes::TASK_SIMPLE_THROW)
                pPlayerPed->GetPedIntelligence()->GetTaskSecondaryAttack()->MakeAbortable(pPlayerPed,
                                                                                          ABORT_PRIORITY_URGENT, NULL);
            else if (pPlayerPed->GetPedIntelligence()->GetTaskThrow())
                ((CTaskSimpleThrowProjectile *)pPlayerPed->GetPedIntelligence()->GetTaskSecondaryAttack())
                    ->ControlThrow(!pPad->WeaponJustDown(pPlayerPed, true, true), NULL, NULL);
            break;
        case FIRETYPE_CAMERA:
            if (TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_CAMERA &&
                CTimer::GetTimeInMilliseconds() > pPlayerPed->GetWeapon()->m_nTimer)
            {
                CVector offset(0.0f, 0.0f, 0.6f);
                offset = pPlayerPed->GetMatrix() * offset;
                pPlayerPed->GetWeapon()->Fire(pPlayerPed, &offset, NULL, NULL, NULL, NULL);
            }
            break;
        default:
            break;
        }
    }
    else if (pPlayerPed->GetPedIntelligence()->GetTaskThrow())
        ((CTaskSimpleThrowProjectile *)pPlayerPed->GetPedIntelligence()->GetTaskSecondaryAttack())
            ->ControlThrow(true, NULL, NULL);

    if (pPlayerPed->GetWeapon()->GetWeaponState() == WEAPONSTATE_RELOADING &&
        pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_RELOAD))
    {
        CAnimBlendAssociation *pReloadAnim;
        if (pPlayerPed->GetPedIntelligence()->GetTaskUseGun())
            ((CTaskSimpleUseGun *)pPlayerPed->GetPedIntelligence()->GetTaskSecondaryAttack())
                ->ControlGun(pPlayerPed, pPlayerPed->GetWeaponLockOnTarget(), GCOMMAND_RELOAD);
        else if (pPlayerPed->m_nPedFlags.bIsDucking)
        {
            static bool FORCE_CROUCH_RELOAD_ANIMS = true;
            if (pWeaponInfo->GetCrouchReloadAnim() && pPlayerPed->GetPedIntelligence()->GetTaskDuck(true) &&
                !pPlayerPed->GetPedIntelligence()->GetTaskDuck(true)->StopAimGun())
            {
                pReloadAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPlayerPed->m_pRwObject,
                                                             pWeaponInfo->GetCrouchReloadAnim());
                if (!pReloadAnim)
                    CAnimManager::BlendAnimation((RpClump *)pPlayerPed->m_pRwObject, pWeaponInfo->m_animGroup,
                                                 pWeaponInfo->GetCrouchReloadAnim(), 4.0f);
            }
        }
        else
        {
            pReloadAnim =
                RpAnimBlendClumpGetAssociation((RpClump *)pPlayerPed->m_pRwObject, pWeaponInfo->GetReloadAnim());
            if (!pReloadAnim)
                CAnimManager::BlendAnimation((RpClump *)pPlayerPed->m_pRwObject, pWeaponInfo->m_animGroup,
                                             pWeaponInfo->GetReloadAnim(), 4.0f);
        }
    }

    if (!pPlayerPed->GetWeaponLockOnTarget() && CHID::IsPressed(HID_MAPPING_ENTER_AND_EXIT_TARGETING, NULL) == true)
        pPlayerPed->HandleMeleeTargeting();

    if ((!pPlayerPed->m_pFire ||
         (!pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_FIRSTPERSON) && WeaponType != WEAPONTYPE_COUNTRYRIFLE)) &&
        pPlayerPed->GetPlayerData()->m_nChosenWeapon == pPlayerPed->m_nCurrentWeapon &&
        pPlayerPed->GetMoveState() != PEDMOVE_SPRINT && pWeaponInfo->GetWeaponFireType() != FIRETYPE_PROJECTILE &&
        WeaponType != WEAPONTYPE_DETONATOR && WeaponType != WEAPONTYPE_NIGHTVISION &&
        WeaponType != WEAPONTYPE_INFRARED && !TheCamera.Using1stPersonWeaponMode() &&
        (TheCamera.IsTargetingActive(pPlayerPed) ||
         ((pWeaponInfo->GetWeaponFireType() != FIRETYPE_MELEE || WeaponType == WEAPONTYPE_KNIFE) &&
          pPad->GetEnterTargeting())))
    {
        CheckForTargetToPutHandsUp(pPlayerPed, pTargetPed);

        if ((pTargetPed && pPlayerPed->DoesTargetHaveToBeBroken(pTargetPed, pPlayerPed->GetWeapon())) ||
            (pTargetVehicle && pPlayerPed->DoesTargetHaveToBeBroken(pTargetVehicle, pPlayerPed->GetWeapon())) ||
            (!pPlayerPed->m_nPedFlags.bCanPointGunAtTarget &&
             !CWeaponInfo::GetWeaponInfo(pPlayerPed->GetWeapon()->GetWeaponType(), pPlayerPed->GetWeaponSkill())
                  ->IsWeaponFlagSet(WEAPONINFO_CANAIM)))
        {
            pPlayerPed->ClearWeaponTarget();
            pPlayerPed->FindWeaponLockOnTarget();
        }

        if (WeaponType != WEAPONTYPE_COUNTRYRIFLE && WeaponType != WEAPONTYPE_FLAMETHROWER &&
            WeaponType != WEAPONTYPE_MINIGUN)
        {
            if ((MobileSettings::IsLockOnMode() || CHID::GetInputType() == HID_INPUT_TYPE_JOYPAD) && !pTargetPed &&
                !pTargetVehicle)
                pPlayerPed->FindWeaponLockOnTarget();
        }

        if (pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_CANAIM) && !pPlayerPed->GetPlayerData()->m_bFreeAiming)
        {
            if (!pTargetVehicle && !pTargetPed && WeaponType != WEAPONTYPE_COUNTRYRIFLE &&
                WeaponType != WEAPONTYPE_FLAMETHROWER)
            {
                int nTargeting = pPad->GetEnterTargeting();
                if (nTargeting == true || m_nLastFrameProcessed < CTimer::m_FrameCounter - 1)
                {
                    pPlayerPed->FindWeaponLockOnTarget();
                    pPlayerPed->GetPlayerData()->m_bFreeAiming = true;
                }
            }
            else
            {
                if (CMaths::Abs(pPad->AimWeaponLeftRight(pPlayerPed, NULL)) <= 100.0f ||
                    CGameLogic::IsCoopGameGoingOn() == true)
                {
                    if (pTargetVehicle == NULL && pTargetPed == NULL)
                    {
                        pPlayerPed->ClearWeaponTarget();
                        pPlayerPed->FindWeaponLockOnTarget();
                    }
                    else if (pTargetPed &&
                             (pPlayerPed->PedCanBeTargettedVehicleWise(pTargetPed) != true ||
                              (!CLocalisation::KickingWhenDown() &&
                               (pTargetPed->GetPedState() == PED_DIE || pTargetPed->GetPedState() == PED_DEAD)) ||
                              ((pTargetPed->GetPedState() == PED_DIE || pTargetPed->GetPedState() == PED_DEAD) &&
                               CTimer::GetTimeInMilliseconds() - pTargetPed->m_nTimeOfDeath > 300)))
                    {
                        pPlayerPed->ClearWeaponTarget();
                        pPlayerPed->FindWeaponLockOnTarget();
                    }
                }
                if (pPlayerPed->GetWeaponLockOnTarget())
                {
                    if (pPad->ShiftTargetLeftJustDown() == true)
                        pPlayerPed->FindNextWeaponLockOnTarget(pPlayerPed->GetWeaponLockOnTarget(), true);
                    if (pPad->ShiftTargetRightJustDown() == true)
                        pPlayerPed->FindNextWeaponLockOnTarget(pPlayerPed->GetWeaponLockOnTarget(), false);
                }
            }
        }
        else if (pPlayerPed->GetPlayerData()->m_bFreeAiming && pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_CANAIM) &&
                 CHID::GetInputType() != HID_INPUT_TYPE_KEYBOARD &&
                 (pPad->ShiftTargetLeftJustDown() || pPad->ShiftTargetRightJustDown() == true))
        {
            if (pPlayerPed->GetWeaponLockOnTarget())
            {
                if (pPad->ShiftTargetLeftJustDown() == true)
                    pPlayerPed->FindNextWeaponLockOnTarget(pPlayerPed->GetWeaponLockOnTarget(), true);
                if (pPad->ShiftTargetRightJustDown() == true)
                    pPlayerPed->FindNextWeaponLockOnTarget(pPlayerPed->GetWeaponLockOnTarget(), false);
            }
            else
                pPlayerPed->FindNextWeaponLockOnTarget(NULL, pPad->ShiftTargetLeftJustDown());
        }
        else if (!pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_ONLYFREEAIM) || pPlayerPed->GetWeaponLockOnTarget() ||
                 pPlayerPed->GetPlayerData()->m_bFreeAiming)
        {
            if (CHID::GetInputType() == HID_INPUT_TYPE_KEYBOARD && pPlayerPed->GetPlayerData()->m_bFreeAiming)
                pPlayerPed->Compute3rdPersonMouseTarget(pWeaponInfo->GetWeaponFireType() != FIRETYPE_MELEE);
        }
        else
            pPlayerPed->GetPlayerData()->m_bFreeAiming = true;

        if (!pPlayerPed->GetWeaponLockOnTarget() && (pWeaponInfo->GetWeaponFireType() == FIRETYPE_MELEE ||
                                                     pWeaponInfo->GetWeaponFireType() == FIRETYPE_PROJECTILE ||
                                                     pWeaponInfo->GetWeaponFireType() == FIRETYPE_USE))
            goto LOOK_AT;

        if (pPlayerPed->GetWeaponLockOnTarget() &&
            (pWeaponInfo->GetWeaponFireType() != FIRETYPE_MELEE || pPlayerPed->m_nPedFlags.bIsDucking))
            pPlayerPed->GetPlayerData()->m_bFreeAiming = false;

        TheCamera.SetNewPlayerWeaponMode(CCam::MODE_AIMWEAPON, 0, 0);
        if (pPlayerPed->GetWeaponLockOnTarget())
            TheCamera.UpdateAimingCoors(pPlayerPed->GetWeaponLockOnTarget()->GetPosition());
        else
        {
            CVector vecTarget = pPlayerPed->GetMatrix().GetForward();
            vecTarget.z += CMaths::Sin(pPlayerPed->GetPlayerData()->m_fLookPitch);
            vecTarget *= 5.0f;
            vecTarget += pPlayerPed->GetPosition();
            TheCamera.UpdateAimingCoors(vecTarget);
        }

        if (!pPlayerPed->GetPedIntelligence()->GetTaskSecondaryAttack())
            pPlayerPed->GetPedIntelligence()->AddTaskSecondaryAttack(new CTaskSimpleUseGun(
                pPlayerPed->GetWeaponLockOnTarget(), CVector(0.0f, 0.0f, 0.0f), GCOMMAND_AIM, 1, false));
        else if (pPlayerPed->GetPedIntelligence()->GetTaskUseGun())
            ((CTaskSimpleUseGun *)pPlayerPed->GetPedIntelligence()->GetTaskSecondaryAttack())
                ->ControlGun(pPlayerPed, pPlayerPed->GetWeaponLockOnTarget(), GCOMMAND_AIM);
    }
    else if (pPlayerPed->GetPlayerData()->m_nChosenWeapon == pPlayerPed->m_nCurrentWeapon &&
             pPlayerPed->GetMoveState() != PEDMOVE_SPRINT && TheCamera.Using1stPersonWeaponMode() == true &&
             (TheCamera.IsTargetingActive() || pPlayerPed->m_pAttachToEntity))
    {
        if (!pPlayerPed->GetPedIntelligence()->GetTaskSecondaryAttack())
            pPlayerPed->GetPedIntelligence()->AddTaskSecondaryAttack(new CTaskSimpleUseGun(
                pPlayerPed->GetWeaponLockOnTarget(), CVector(0.0f, 0.0f, 0.0f), GCOMMAND_AIM, 1, false));
        else if (pPlayerPed->GetPedIntelligence()->GetTaskUseGun())
            ((CTaskSimpleUseGun *)pPlayerPed->GetPedIntelligence()->GetTaskSecondaryAttack())
                ->ControlGun(pPlayerPed, pPlayerPed->GetWeaponLockOnTarget(), GCOMMAND_AIM);
    }
    else
    {
        if ((pPlayerPed->GetWeaponLockOnTarget() || pPlayerPed->GetPlayerData()->m_bFreeAiming) &&
            pPlayerPed->GetPedIntelligence()->GetTaskFighting())
        {
            if (pPlayerPed->GetPlayerData()->m_vecFightMovement.y < -0.5f)
                pPlayerPed->GetPedIntelligence()->GetTaskFighting()->ControlFight(NULL, MCOMMAND_END_RUNAWAY);
            else
                pPlayerPed->GetPedIntelligence()->GetTaskFighting()->ControlFight(NULL, MCOMMAND_END_QUICK);
        }

        if (pPlayerPed->GetPedIntelligence()->GetTaskUseGun())
        {
            if (!pPad->GetWeapon(pPlayerPed, false) && (pPad->GetPedWalkUpDown() > PAD_WALK_STICK_THRESHOLD ||
                                                        pPad->GetPedWalkUpDown() < -PAD_WALK_STICK_THRESHOLD ||
                                                        pPad->GetPedWalkLeftRight() > PAD_WALK_STICK_THRESHOLD ||
                                                        pPad->GetPedWalkLeftRight() < -PAD_WALK_STICK_THRESHOLD))
                pPlayerPed->GetPedIntelligence()->GetTaskUseGun()->ControlGun(
                    pPlayerPed, pPlayerPed->GetWeaponLockOnTarget(), GCOMMAND_END_NOW);
            else
                pPlayerPed->GetPedIntelligence()->GetTaskUseGun()->PlayerPassiveControlGun();

            if (!pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_AIMWITHARM) &&
                TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_FOLLOWPED)
                pPlayerPed->m_fDesiredHeading = CMaths::ATan2(-TheCamera.Cams[TheCamera.ActiveCam].Front.x,
                                                              TheCamera.Cams[TheCamera.ActiveCam].Front.y);

            if (pPlayerPed->GetWeaponLockOnTarget() || pPlayerPed->GetPlayerData()->m_bFreeAiming)
                pPlayerPed->GetPedIntelligence()->GetTaskUseGun()->AbortIK(pPlayerPed);
        }

        if (pPlayerPed->GetWeaponLockOnTarget())
            pPlayerPed->ClearWeaponTarget();
        pPlayerPed->Clear3rdPersonMouseTarget();
        pPlayerPed->GetPlayerData()->m_bFreeAiming = false;
    }

LOOK_AT:
    // The original stores the pointer's lowest bit (an integer cast to the 1-bit field), not a != NULL test
    pPlayerPed->GetPlayerData()->m_bHaveTargetSelected = (uint32)(u_native)pPlayerPed->GetWeaponLockOnTarget();

    CEntity *currTarget = pPlayerPed->GetWeaponLockOnTarget();
    bool8 targetOnGround = false;
    if (currTarget && currTarget->GetIsTypePed())
        targetOnGround =
            ((CPed *)currTarget)->m_nPedFlags.bFallenDown || ((CPed *)currTarget)->GetPedState() == PED_DEAD;

    bool8 abortIK = false;
    // One condition on one line in the original (its columns); abortIK is declared but has no other trace
    if (currTarget && ((pWeaponInfo->GetWeaponFireType() == FIRETYPE_MELEE &&
                        (!pPlayerPed->GetPedIntelligence()->GetTaskFighting() || targetOnGround)) ||
                       (!pPlayerPed->m_nPedFlags.bIsDucking && pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_AIMWITHARM))))
    {
        CVector playerToTarget = currTarget->GetPosition() - pPlayerPed->GetPosition();
        float dotProd = DotProduct(playerToTarget, pPlayerPed->GetForward());
        if (dotProd > 0.0f)
        {
            if (!g_ikChainMan.IsLooking(pPlayerPed) || g_ikChainMan.GetLookAtEntity(pPlayerPed) != currTarget)
            {
                int32 boneTag = -1;
                if (currTarget->GetIsTypePed())
                    boneTag = BONETAG_HEAD;
                g_ikChainMan.LookAt("ProcPlyrWeapon", pPlayerPed, currTarget, IK_LOOK_AT_FOREVER, boneTag, NULL, false,
                                    IK_LOOK_AT_SPEED, IK_LOOK_AT_BLEND_TIME, IK_LOOK_AT_PRIORITY, false);
            }
            m_lastLookAtEntity = currTarget;
            return;
        }
    }

    if (m_lastLookAtEntity && g_ikChainMan.IsLooking(pPlayerPed) &&
        g_ikChainMan.GetLookAtEntity(pPlayerPed) == m_lastLookAtEntity)
        g_ikChainMan.AbortLookAt(pPlayerPed, 250);
    m_lastLookAtEntity = currTarget;
}

void CTaskSimplePlayerOnFoot::PlayIdleAnimations(CPlayerPed *pPlayerPed)
{
#ifdef SAMP_BUILD
    (void)pPlayerPed;
    return;
#endif
    CAnimBlendAssociation *pAnim;
    CPad *pPad = pPlayerPed->GetPadFromPlayer();

    if (CWorld::Players[0].pPed && CWorld::Players[1].pPed)
        return;

    if (TheCamera.m_WideScreenOn || pPlayerPed->m_nPedFlags.bIsDucking || pPlayerPed->m_nPedFlags.bUsingMobilePhone ||
        pPlayerPed->GetPedIntelligence()->GetTaskHold(false) || pPad->IsDisabled() ||
        pPlayerPed->GetMoveState() > PEDMOVE_STILL ||
        (pPlayerPed->m_motionAnimGroup != ANIM_PLAYER_PED && pPlayerPed->m_motionAnimGroup != ANIM_PLAYER_FAT_PED &&
         pPlayerPed->m_motionAnimGroup != ANIM_PLAYER_MUSCLE_PED))
        pPad->SetInputOccured();

    static const int32 aIdleAnims[4][2] = {{ANIM_PLAYER_IDLE1, ANIM_PLAYER_IDLES_PED},
                                           {ANIM_PLAYER_IDLE2, ANIM_PLAYER_IDLES_PED},
                                           {ANIM_PLAYER_IDLE3, ANIM_PLAYER_IDLES_PED},
                                           {ANIM_PLAYER_IDLE4, ANIM_PLAYER_IDLES_PED}};
    static int32 timeLastIdlePlayed = 0;
    static int32 lastIdlePlayed = -1;
    CAnimBlock *pAnimBlock = &CAnimManager::ms_aAnimBlocks[m_nPlayerIdlesAnimBlock];
    bool bFoundAnim;
    int32 howLongAgo = pPad->InputHowLongAgo();

    if (howLongAgo > PLAYER_IDLE_ANIMS_AFTER_MS)
    {
        CStreaming::RequestAnimations(m_nPlayerIdlesAnimBlock, STRFLAG_DONTDELETE);
        if (pAnimBlock->m_loaded)
        {
            bFoundAnim = false;
            for (pAnim = RpAnimBlendClumpGetFirstAssociation((RpClump *)pPlayerPed->GetRwObject()); pAnim;
                 pAnim = RpAnimBlendGetNextAssociation(pAnim))
            {
                CAnimBlendHierarchy *pHier = pAnim->GetAnimHierarchy();
                int32 index = pHier - CAnimManager::ms_aAnimations;
                if (index >= pAnimBlock->m_animIndex && index < pAnimBlock->m_animIndex + pAnimBlock->m_numAnims)
                {
                    bFoundAnim = true;
                    break;
                }
            }
            if (!bFoundAnim && !pPlayerPed->m_nPedFlags.bIsLooking && !pPlayerPed->m_nPedFlags.bIsRestoringLook &&
                howLongAgo - timeLastIdlePlayed > PLAYER_IDLE_ANIM_INTERVAL_MS)
            {
                int32 anim;
                do
                {
                    anim = CGeneral::GetRandomNumberInRange(0, 4);
                } while (anim == lastIdlePlayed);
                pAnim = CAnimManager::BlendAnimation((RpClump *)pPlayerPed->GetRwObject(),
                                                     (AssocGroupId)aIdleAnims[anim][1],
                                                     (AnimationId)aIdleAnims[anim][0], 8.0f);
                pAnim->SetFlag(ABA_FLAG_USER2);
                timeLastIdlePlayed = howLongAgo;
                lastIdlePlayed = anim;
                if (CStats::GetStatValue(PASSED_STRAP3) != 0.0f &&
                    CTimer::GetTimeInMilliseconds() > PLAYER_SINGING_AFTER_MS)
                    pPlayerPed->Say(CONTEXT_GLOBAL_SINGING, 0, 0.2f, 0, 0, 0);
            }
        }
    }
    else
    {
        if (pAnimBlock->m_loaded)
        {
            CStreaming::SetAnimationsAreDeletable(m_nPlayerIdlesAnimBlock);
            for (pAnim = RpAnimBlendClumpGetFirstAssociation((RpClump *)pPlayerPed->GetRwObject()); pAnim;
                 pAnim = RpAnimBlendGetNextAssociation(pAnim))
            {
                if (pAnim->IsFlagSet(ABA_FLAG_USER2))
                    pAnim->SetBlendDelta(-8.0f);
            }
        }
        timeLastIdlePlayed = 0;
    }
}

float FIGHTER_STICK_BACKWARD_LIMIT = 0.75f;
float FIGHTER_STICK_TURNONSPOT_LIMIT = 0.4f;

// a fight ends when the locked-on target is further than this (squared) or after this long without moving
const float FIGHTER_LOCKON_BREAKFIGHT_DISTSQR = 16.0f;
const float FIGHTER_NOLOCK_BREAKFIGHT_COUNTER = 2000.0f;

void CTaskSimplePlayerOnFoot::PlayerControlFighter(CPlayerPed *pPlayerPed)
{
    CTaskSimpleFight *pFightTask = pPlayerPed->GetPedIntelligence()->GetTaskFighting();
    if (pFightTask == NULL)
        return;

    bool bForceEndFight =
        CWeaponInfo::GetWeaponInfo(pPlayerPed->GetWeapon()->GetWeaponType(), WEAPONSKILL_STD)->GetWeaponFireType() !=
        FIRETYPE_MELEE;
    float fStickX, fStickY, fStickAngle;
    float moveBlendRatio, diff;
    CPad *pPad = pPlayerPed->GetPadFromPlayer();
    fStickX = pPad->GetPedWalkLeftRight();
    fStickY = pPad->GetPedWalkUpDown();
    CVector2D vec2dStickVector(fStickX, fStickY);
    vec2dStickVector /= 128.0f;
    float maxAccel = CTimer::GetTimeStep() * 0.07f;
    uint32 nBreakOutCommand = 0;

    if (CGameLogic::IsPlayerUse2PlayerControls(pPlayerPed) == true)
    {
        moveBlendRatio = vec2dStickVector.Magnitude();
        if (moveBlendRatio > 0.0f)
        {
            float fStickAngle =
                CGeneral::GetRadianAngleBetweenPoints(0.0f, 0.0f, -vec2dStickVector.x, vec2dStickVector.y) -
                TheCamera.Orientation;
            fStickAngle = CGeneral::LimitRadianAngle(fStickAngle);
            CVector vecDesiredDirection(-CMaths::Sin(fStickAngle), CMaths::Cos(fStickAngle), 0.0f);
            if (CGameLogic::IsPlayerAllowedToGoInThisDirection(pPlayerPed, vecDesiredDirection, 0.0f) == true)
            {
                vec2dStickVector.x =
                    moveBlendRatio * DotProduct(vecDesiredDirection, pPlayerPed->GetMatrix().GetRight());
                vec2dStickVector.y =
                    -(moveBlendRatio * DotProduct(vecDesiredDirection, pPlayerPed->GetMatrix().GetForward()));
            }
            else
                vec2dStickVector = CVector2D(0.0f, 0.0f);
        }
    }
    else if (pPlayerPed->GetWeaponLockOnTarget() ||
             (CHID::GetInputType() == HID_INPUT_TYPE_KEYBOARD && pPad->GetTarget(false) == true))
    {
        moveBlendRatio = vec2dStickVector.Magnitude();
        if (moveBlendRatio > 0.0f)
        {
            moveBlendRatio = MIN(moveBlendRatio, 1.0f);
            float fStickAngle =
                CGeneral::GetRadianAngleBetweenPoints(0.0f, 0.0f, -vec2dStickVector.x, vec2dStickVector.y) -
                TheCamera.Orientation;
            fStickAngle = CGeneral::LimitRadianAngle(fStickAngle);
            CVector vecDesiredDirection(-CMaths::Sin(fStickAngle), CMaths::Cos(fStickAngle), 0.0f);
            vec2dStickVector.x = moveBlendRatio * DotProduct(vecDesiredDirection, pPlayerPed->GetMatrix().GetRight());
            vec2dStickVector.y =
                -(moveBlendRatio * DotProduct(vecDesiredDirection, pPlayerPed->GetMatrix().GetForward()));
        }
    }

    if (pPlayerPed->GetWeaponLockOnTarget() ||
        (CHID::GetInputType() == HID_INPUT_TYPE_KEYBOARD && pPad->GetTarget(false) == true))
    {
        diff = vec2dStickVector.y - pPlayerPed->GetPlayerData()->m_vecFightMovement.y;
        if (CMaths::Abs(diff) > maxAccel)
            pPlayerPed->GetPlayerData()->m_vecFightMovement.y += diff > 0.0f ? maxAccel : -maxAccel;
        else
            pPlayerPed->GetPlayerData()->m_vecFightMovement.y = vec2dStickVector.y;
        diff = vec2dStickVector.x - pPlayerPed->GetPlayerData()->m_vecFightMovement.x;
        if (CMaths::Abs(diff) > maxAccel)
            pPlayerPed->GetPlayerData()->m_vecFightMovement.x += diff > 0.0f ? maxAccel : -maxAccel;
        else
            pPlayerPed->GetPlayerData()->m_vecFightMovement.x = vec2dStickVector.x;

        if ((pPlayerPed->GetWeaponLockOnTarget() &&
             (pPlayerPed->GetWeaponLockOnTarget()->GetPosition() - pPlayerPed->GetPosition()).MagnitudeSqr() >
                 FIGHTER_LOCKON_BREAKFIGHT_DISTSQR &&
             pFightTask->GetCurrentCommand() < MCOMMAND_ATTACK_1) ||
            pPad->GetSprint(0) == true || bForceEndFight)
        {
            if (pPad->GetSprint(0))
                nBreakOutCommand = MCOMMAND_END_SPRINTAWAY;
            else if (vec2dStickVector.y < -0.5f)
                nBreakOutCommand = MCOMMAND_END_RUNAWAY;
            else if (!pPad->GetBlock())
                nBreakOutCommand = MCOMMAND_END_QUICK;
        }
    }
    else
    {
        fStickAngle = CGeneral::GetRadianAngleBetweenPoints(0.0f, 0.0f, -fStickX, fStickY);
        moveBlendRatio = vec2dStickVector.Magnitude();
        if (moveBlendRatio > 1.0f)
            moveBlendRatio = 1.0f;
        if (moveBlendRatio == 0.0f)
        {
            pPlayerPed->GetPlayerData()->m_vecFightMovement.x = 0.0f;
            pPlayerPed->GetPlayerData()->m_vecFightMovement.y = 0.0f;
        }
        else if (vec2dStickVector.y <= 0.0f)
        {
            diff = -moveBlendRatio - pPlayerPed->GetPlayerData()->m_vecFightMovement.y;
            if (CMaths::Abs(diff) > maxAccel)
                pPlayerPed->GetPlayerData()->m_vecFightMovement.y += diff > 0.0f ? maxAccel : -maxAccel;
            else
                pPlayerPed->GetPlayerData()->m_vecFightMovement.y = -moveBlendRatio;
            pPlayerPed->GetPlayerData()->m_vecFightMovement.x = 0.0f;
            pPlayerPed->m_fDesiredHeading = CGeneral::LimitRadianAngle(fStickAngle - TheCamera.Orientation);
        }

        if (vec2dStickVector.y <= 0.0f && !pPlayerPed->GetWeaponLockOnTarget() &&
            pFightTask->GetCurrentCommand() <= MCOMMAND_SHUFFLE_RIGHT)
            m_nFightIdleMoveCount += CTimer::GetTimeElapsedInMilliseconds();
        else
            m_nFightIdleMoveCount = 0;

        if (pPad->GetSprint(0) || pPad->GetDuck() || bForceEndFight || vec2dStickVector.y > 0.0f ||
            m_nFightIdleMoveCount >= FIGHTER_NOLOCK_BREAKFIGHT_COUNTER)
        {
            pPad->GetSprint(0);  // result unused: the original calls it here too
            nBreakOutCommand = moveBlendRatio > 0.5f ? MCOMMAND_END_RUNAWAY : MCOMMAND_END_QUICK;
            if (CTaskSimpleDuck::CanPedDuck(pPlayerPed) == true && pPad->DuckJustDown(pPlayerPed) == true)
            {
                pPlayerPed->GetPedIntelligence()->SetTaskDuckSecondary(0);
                nBreakOutCommand = MCOMMAND_END_DUCK;
            }
        }
    }

    if (nBreakOutCommand)
        pFightTask->ControlFight(NULL, nBreakOutCommand);
    else if (pPlayerPed->GetPlayerData()->m_vecFightMovement.y != 0.0f &&
             CMaths::Abs(pPlayerPed->GetPlayerData()->m_vecFightMovement.y) >
                 CMaths::Abs(pPlayerPed->GetPlayerData()->m_vecFightMovement.x))
    {
        if (pPlayerPed->GetPlayerData()->m_vecFightMovement.y < 0.0f)
            pFightTask->ControlFight(NULL, MCOMMAND_MOVE_FWD);
        else
            pFightTask->ControlFight(NULL, MCOMMAND_MOVE_BACK);
    }
    else if (pPlayerPed->GetPlayerData()->m_vecFightMovement.x != 0.0f)
    {
        if (pPlayerPed->GetPlayerData()->m_vecFightMovement.x > 0.0f)
            pFightTask->ControlFight(NULL, MCOMMAND_MOVE_RIGHT);
        else
            pFightTask->ControlFight(NULL, MCOMMAND_MOVE_LEFT);
    }
}

void CTaskSimplePlayerOnFoot::PlayerControlZeldaWeapon(CPlayerPed *pPlayerPed)
{
    CTaskSimpleUseGun *pGunTask = pPlayerPed->GetPedIntelligence()->GetTaskUseGun();
    if (pGunTask == NULL)
        return;
    if (pPlayerPed->m_pAttachToEntity)
        return;

    CPad *pPad = pPlayerPed->GetPadFromPlayer();
    CVector2D vec2dStickVector(0.0f, 0.0f);
    if (pGunTask->GetWeaponInfo()->IsWeaponFlagSet(WEAPONINFO_FIRSTPERSON) &&
        !CGameLogic::IsPlayerUse2PlayerControls(pPlayerPed))
    {
        if (TheCamera.Using1stPersonWeaponMode())
            vec2dStickVector = CVector2D(0.0f, 0.0f);
    }
    else
        vec2dStickVector = CVector2D(pPad->GetPedWalkLeftRight(), pPad->GetPedWalkUpDown());
    vec2dStickVector /= 128.0f;

    if (CGameLogic::IsPlayerUse2PlayerControls(pPlayerPed) == true)
    {
        float moveBlendRatio = vec2dStickVector.Magnitude();
        if (moveBlendRatio > 0.0f)
        {
            float fStickAngle =
                CGeneral::GetRadianAngleBetweenPoints(0.0f, 0.0f, -vec2dStickVector.x, vec2dStickVector.y) -
                TheCamera.Orientation;
            fStickAngle = CGeneral::LimitRadianAngle(fStickAngle);
            CVector vecDesiredDirection(-CMaths::Sin(fStickAngle), CMaths::Cos(fStickAngle), 0.0f);
            if (pPlayerPed->GetWeaponLockOnTarget())
            {
                if (!CGameLogic::IsPlayerAllowedToGoInThisDirection(pPlayerPed, vecDesiredDirection, 0.0f))
                    moveBlendRatio = 0.0f;
                vec2dStickVector.x =
                    moveBlendRatio * DotProduct(vecDesiredDirection, pPlayerPed->GetMatrix().GetRight());
                vec2dStickVector.y =
                    -(moveBlendRatio * DotProduct(vecDesiredDirection, pPlayerPed->GetMatrix().GetForward()));
            }
            else
            {
                pPlayerPed->m_fDesiredHeading = fStickAngle;
                if (!CGameLogic::IsPlayerAllowedToGoInThisDirection(pPlayerPed, vecDesiredDirection, 0.0f))
                    moveBlendRatio = 0.0f;
                vec2dStickVector.x = 0.0f;
                vec2dStickVector.y = -moveBlendRatio;
            }
        }
        if (pPlayerPed->GetWeaponLockOnTarget())
        {
            CVector vecToTarget = pPlayerPed->GetWeaponLockOnTarget()->GetPosition() - pPlayerPed->GetPosition();
            pPlayerPed->m_fDesiredHeading = CMaths::ATan2(-vecToTarget.x, vecToTarget.y);
        }
    }

    float fTempMag = vec2dStickVector.Magnitude();
    if (fTempMag > 1.0f)
        vec2dStickVector /= fTempMag;
    pGunTask->ControlGunMove(&vec2dStickVector);

    if (CTaskSimpleDuck::CanPedDuck(pPlayerPed) == true && pPad->DuckJustDown(pPlayerPed) == true)
        pPlayerPed->GetPedIntelligence()->SetTaskDuckSecondary(0);
}

void CTaskSimplePlayerOnFoot::PlayerControlDucked(CPlayerPed *pPlayerPed)
{
    CTaskSimpleDuck *pDuckTask = (CTaskSimpleDuck *)pPlayerPed->GetPedIntelligence()->GetTaskSecondaryDuck();
    if (pDuckTask == NULL)
        return;

    CPad *pPad = pPlayerPed->GetPadFromPlayer();
    CVector2D vec2dStickVector = CVector2D(pPad->GetPedWalkLeftRight(), pPad->GetPedWalkUpDown());
    vec2dStickVector /= 128.0f;
    float moveBlendRatio = vec2dStickVector.Magnitude();
    if (pPlayerPed->m_pAttachToEntity)
        moveBlendRatio = 0.0f;
    else if (moveBlendRatio > 1.0f)
        moveBlendRatio = 1.0f;

    if (pDuckTask->GetIsFinished() || pDuckTask->GetIsAborting())
        return;

    if (pPad->DuckJustDown(pPlayerPed) || pPad->JumpJustDown() ||
        pPad->ExitVehicleJustDown(false, NULL, true, CVector(0.0f, 0.0f, 0.0f)) == true ||
        !CTaskSimpleDuck::CanPedDuck(pPlayerPed))
    {
        CAnimBlendAssociation *pAnim;
        pPlayerPed->GetPedIntelligence()->ClearTaskDuckSecondary();
        static float TEST_PLAYER_BLEND_RUN_FROM_DUCK_SPEED = 1.5f;
        if (pPlayerPed->GetPedIntelligence()->GetTaskUseGun() &&
            !pPlayerPed->GetPedIntelligence()->GetTaskUseGun()->GetWeaponInfo()->IsWeaponFlagSet(WEAPONINFO_AIMWITHARM))
        {
            if (moveBlendRatio > 0.5f)
            {
                pAnim = CAnimManager::BlendAnimation((RpClump *)pPlayerPed->m_pRwObject, ANIM_STD_PED,
                                                     ANIM_STD_WEAPON_FWD, 4.0f);
                pAnim->SetFlag(ABA_FLAG_ISPLAYING);
                pPlayerPed->GetPlayerData()->m_moveBlendRatio = 1.0f;
                CVector2D vecTempGunMove(1.0f, 0.0f);
                pPlayerPed->GetPedIntelligence()->GetTaskUseGun()->ControlGunMove(&vecTempGunMove);
            }
        }
        else
        {
            if (pPad->GetSprint(0) == true && moveBlendRatio > 0.5f)
            {
                pAnim = CAnimManager::BlendAnimation((RpClump *)pPlayerPed->m_pRwObject, pPlayerPed->m_motionAnimGroup,
                                                     ANIM_STD_RUN, 4.0f);
                pAnim->SetFlag(ABA_FLAG_ISPLAYING);
                pPlayerPed->GetPlayerData()->m_moveBlendRatio = TEST_PLAYER_BLEND_RUN_FROM_DUCK_SPEED;
                pPlayerPed->m_eMoveStateAnim = PEDMOVE_RUN;
                pPlayerPed->SetMoveState(PEDMOVE_RUN);
            }
            else if (moveBlendRatio > 0.5f)
            {
                pAnim = CAnimManager::BlendAnimation((RpClump *)pPlayerPed->m_pRwObject, pPlayerPed->m_motionAnimGroup,
                                                     ANIM_STD_WALK, 4.0f);
                pAnim->SetFlag(ABA_FLAG_ISPLAYING);
                pPlayerPed->GetPlayerData()->m_moveBlendRatio = TEST_PLAYER_BLEND_RUN_FROM_DUCK_SPEED;
                pPlayerPed->m_eMoveStateAnim = PEDMOVE_WALK;
                pPlayerPed->SetMoveState(PEDMOVE_WALK);
            }
        }
    }
    else if ((pPlayerPed->GetWeaponLockOnTarget() || pPad->GetTarget(false) ||
              pPlayerPed->GetPlayerData()->m_bFreeAiming || pPad->GetSprint(0) == true) &&
             !pPlayerPed->GetWeapon()->IsTypeMelee())
    {
        if (CGameLogic::IsPlayerUse2PlayerControls(pPlayerPed) == true)
        {
            float fStickAngle =
                CGeneral::GetRadianAngleBetweenPoints(0.0f, 0.0f, -vec2dStickVector.x, vec2dStickVector.y) -
                TheCamera.Orientation;
            fStickAngle = CGeneral::LimitRadianAngle(fStickAngle);
            CVector vecDesiredDirection(-CMaths::Sin(fStickAngle), CMaths::Cos(fStickAngle), 0.0f);
            if (!CGameLogic::IsPlayerAllowedToGoInThisDirection(pPlayerPed, vecDesiredDirection, 0.0f))
                moveBlendRatio = 0.0f;
            vec2dStickVector.x = moveBlendRatio * DotProduct(vecDesiredDirection, pPlayerPed->GetMatrix().GetRight());
            vec2dStickVector.y =
                -(moveBlendRatio * DotProduct(vecDesiredDirection, pPlayerPed->GetMatrix().GetForward()));
            if (pPlayerPed->GetWeaponLockOnTarget())
            {
                CVector vecToTarget = pPlayerPed->GetWeaponLockOnTarget()->GetPosition() - pPlayerPed->GetPosition();
                pPlayerPed->m_fDesiredHeading = CMaths::ATan2(-vecToTarget.x, vecToTarget.y);
            }
            else
                pPlayerPed->m_fDesiredHeading = fStickAngle;
        }
        pDuckTask->ControlDuckMove(vec2dStickVector);
        pPlayerPed->GetPlayerData()->m_moveBlendRatio = 0.0f;
    }
    else
    {
        if (moveBlendRatio > 0.0f)
        {
            float fStickAngle =
                CGeneral::GetRadianAngleBetweenPoints(0.0f, 0.0f, -vec2dStickVector.x, vec2dStickVector.y) -
                TheCamera.Orientation;
            fStickAngle = CGeneral::LimitRadianAngle(fStickAngle);
            pPlayerPed->m_fDesiredHeading = fStickAngle;
            if (!CGameLogic::IsPlayerAllowedToGoInThisDirection(
                    pPlayerPed, CVector(-CMaths::Sin(fStickAngle), CMaths::Cos(fStickAngle), 0.0f), 0.0f))
                moveBlendRatio = 0.0f;
        }
        pPlayerPed->GetPlayerData()->m_moveBlendRatio = moveBlendRatio;
        pDuckTask->ControlDuckMove(CVector2D(0.0f, -moveBlendRatio));
    }
}

void CTaskSimplePlayerOnFoot::PlayerControlZelda(CPlayerPed *pPlayerPed, const bool bMoveOnly)
{
    pPlayerPed->GetPlayerData()->m_vecFightMovement = CVector2D(0.0f, 0.0f);
    CPad *pPad = pPlayerPed->GetPadFromPlayer();
    float moveBlendRatio;
    float fStickX;
    float fStickY;
    if (pPlayerPed->m_pAttachToEntity)
    {
        fStickX = 0.0f;
        fStickY = 0.0f;
        moveBlendRatio = 0.0f;
    }
    else
    {
        fStickX = pPad->GetPedWalkLeftRight();
        fStickY = pPad->GetPedWalkUpDown();
        CVector2D vec2DStickVector(fStickX, fStickY);
        moveBlendRatio = vec2DStickVector.Magnitude() / 60.0f;
    }
    if (pPad->GetPedWalk() && moveBlendRatio > 1.0f)
        moveBlendRatio = 1.0f;

    if (moveBlendRatio > 0.0f)
    {
        float fStickAngle =
            CGeneral::GetRadianAngleBetweenPoints(0.0f, 0.0f, -fStickX, fStickY) - TheCamera.Orientation;
        fStickAngle = CGeneral::LimitRadianAngle(fStickAngle);
        pPlayerPed->m_fDesiredHeading = fStickAngle;
        if (CGameLogic::IsPlayerAllowedToGoInThisDirection(
                pPlayerPed, CVector(-CMaths::Sin(fStickAngle), CMaths::Cos(fStickAngle), 0.0f), 0.0f) == true)
        {
            float maxAccel = 0.07f * CTimer::GetTimeStep();
            if (moveBlendRatio - pPlayerPed->GetPlayerData()->m_moveBlendRatio > maxAccel)
                pPlayerPed->GetPlayerData()->m_moveBlendRatio += maxAccel;
            else if (moveBlendRatio - pPlayerPed->GetPlayerData()->m_moveBlendRatio < -maxAccel)
                pPlayerPed->GetPlayerData()->m_moveBlendRatio -= maxAccel;
            else
                pPlayerPed->GetPlayerData()->m_moveBlendRatio = moveBlendRatio;
        }
        else
            pPlayerPed->GetPlayerData()->m_moveBlendRatio = 0.0f;
    }
    else
        pPlayerPed->GetPlayerData()->m_moveBlendRatio = 0.0f;

    if (!CWeaponInfo::GetWeaponInfo(pPlayerPed->GetWeapon()->GetWeaponType(), WEAPONSKILL_STD)
             ->IsWeaponFlagSet(WEAPONINFO_HEAVY) &&
        !(pPlayerPed->m_pGroundPhysical && pPlayerPed->m_pGroundPhysical->m_nPhysicalFlags.bInfiniteMass &&
          !pPlayerPed->m_pGroundPhysical->m_nPhysicalFlags.bInfiniteMassFixed) &&
        !(pPlayerPed->GetPedIntelligence()->GetTaskHold(false) &&
          pPlayerPed->GetPedIntelligence()->GetTaskHold(false)->GetIsAnimPlaying()))
    {
        CAnimBlendAssocGroup *pAssocGroup = CAnimManager::GetAnimBlendAssoc(pPlayerPed->m_motionAnimGroup);
        if (!pPlayerPed->GetPlayerData()->m_bPlayerSprintDisabled &&
            !g_surfaceInfos.CantSprintOn(pPlayerPed->m_LastMaterialToHaveBeenStandingOn) &&
            pAssocGroup->GetAnimation(ANIM_STD_RUN)->GetAnimHierarchy() !=
                pAssocGroup->GetAnimation(ANIM_STD_RUNFAST)->GetAnimHierarchy())
        {
            if (pPlayerPed->ControlButtonSprint(SPRINT_ON_FOOT) >= 1.0f)
                pPlayerPed->SetMoveState(PEDMOVE_SPRINT);
        }
        else if (pPad->GetSprint(0) == true)
            pPlayerPed->SetMoveState(PEDMOVE_RUN);
    }

    pPlayerPed->SetRealMoveAnim();
    // The DWARF's names, both unused: leftovers of a skating move. 11 and 12 aren't skate anims in this AnimationId list
    // (ANIM_STD_IDLE_BIGGUN, ANIM_STD_CHAT), so they stay numbers
    CAnimBlendAssociation *pSkateLeft = RpAnimBlendClumpGetAssociation((RpClump *)pPlayerPed->GetRwObject(), 11);
    CAnimBlendAssociation *pSkateRight = RpAnimBlendClumpGetAssociation((RpClump *)pPlayerPed->GetRwObject(), 12);

    if (CTaskSimpleDuck::CanPedDuck(pPlayerPed) && !bMoveOnly && pPad->DuckJustDown(pPlayerPed) == true)
        pPlayerPed->GetPedIntelligence()->SetTaskDuckSecondary(0);

    if (!bMoveOnly && !pPlayerPed->m_nPedFlags.bIsInTheAir &&
        !CWeaponInfo::GetWeaponInfo(pPlayerPed->GetWeapon()->GetWeaponType(), WEAPONSKILL_STD)
             ->IsWeaponFlagSet(WEAPONINFO_HEAVY) &&
        pPad->JumpJustDown() == true && !pPad->GetTarget(false) && !pPlayerPed->m_pAttachToEntity)
    {
        if (!(TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_SNIPER ||
              TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_ROCKETLAUNCHER ||
              TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_M16_1STPERSON ||
              TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_HELICANNON_1STPERSON ||
              TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_CAMERA ||
              TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_ROCKETLAUNCHER_HS))
        {
            pPlayerPed->ClearWeaponTarget();
            if (pPlayerPed->GetPedIntelligence()->GetTaskActive() &&
                pPlayerPed->GetPedIntelligence()->GetTaskActive()->GetTaskType() != CTaskTypes::TASK_COMPLEX_JUMP)
                pPlayerPed->GetPedIntelligence()->AddTaskPrimary(new CTaskComplexJump(0), false);
        }
    }

    bool bUsingPhone = false;
    CTask *pTaskPrimary =
        pPlayerPed->GetPedIntelligence()->FindTaskPrimaryByType(CTaskTypes::TASK_COMPLEX_USE_MOBILE_PHONE);
    if (pTaskPrimary && pTaskPrimary->GetTaskType() == CTaskTypes::TASK_COMPLEX_USE_MOBILE_PHONE)
        bUsingPhone = true;

    if (CGame::currArea == AREA_MAIN_MAP && pPad->GetSprint(0) == true && !bUsingPhone &&
        MobileSettings::Get(MS_AutoClimb))
    {
        m_pClimbEnt = CTaskSimpleClimb::TestForClimb(pPlayerPed, m_vecEdge, m_fEdgeHeading, m_nEdgeSurfaceType, true);
        if (m_pClimbEnt)
        {
            float fPlayerHeading = pPlayerPed->GetHeading();
            if (fPlayerHeading > m_fEdgeHeading - 0.75f && fPlayerHeading < m_fEdgeHeading + 0.75f)
                pPlayerPed->GetPedIntelligence()->AddTaskPrimary(new CTaskComplexJump(0), false);
        }
    }

    PlayIdleAnimations(pPlayerPed);
    pPlayerPed->m_ik.SetFlag(PEDIK_SLOPE_PITCH);
}

bool CTaskSimplePlayerOnFoot::ProcessPed(CPed *pPed)
{
    CPlayerPed *pPlayerPed = (CPlayerPed *)pPed;
    if (pPlayerPed->GetPadFromPlayer())
    {
        bool bWasMoving = pPlayerPed->GetMoveState() >= PEDMOVE_WALK;
        if (pPlayerPed->GetWeapon()->GetWeaponType() == WEAPONTYPE_CHAINSAW &&
            pPlayerPed->GetPedIntelligence()->GetTaskFighting() &&
            pPlayerPed->GetPedIntelligence()->GetTaskFighting()->GetCurrentMove() == MATTACK_MOVING)
            bWasMoving = true;

        pPlayerPed->SetMoveState(PEDMOVE_STILL);

        if (pPlayerPed->m_nPedFlags.bIsDucking)
            PlayerControlDucked(pPlayerPed);
        else if (pPlayerPed->GetPedIntelligence()->GetTaskFighting() && !bWasMoving)
            PlayerControlFighter(pPlayerPed);
        else if (pPlayerPed->GetPedIntelligence()->GetTaskUseGun() &&
                 pPlayerPed->GetPedIntelligence()->GetTaskUseGun()->GetWeaponInfo() &&
                 !pPlayerPed->GetPedIntelligence()->GetTaskUseGun()->GetWeaponInfo()->IsWeaponFlagSet(
                     WEAPONINFO_AIMWITHARM))
            PlayerControlZeldaWeapon(pPlayerPed);
        else
            PlayerControlZelda(pPlayerPed, false);

        ProcessPlayerWeapon(pPlayerPed);
    }
    m_nLastFrameProcessed = CTimer::m_FrameCounter;
    return false;
}

float CTaskSimpleSwim::SWIM_BREAST_FORCE = 0.1f;
float CTaskSimpleSwim::SWIM_CRAWL_FORCE = 0.3f;
float CTaskSimpleSwim::SWIM_STOP_TIME = 15.0f;
float CTaskSimpleSwim::SWIM_DIVE_UNDER_ANGLE = -35.0f;
float CTaskSimpleSwim::SWIM_CRAWL_THRESHOLD = 5.0f;
float CTaskSimpleSwim::SWIM_CRAWL_TAPADD = 4.0f;
float CTaskSimpleSwim::SWIM_CRAWL_HOLDSUB = 0.7f;
float CTaskSimpleSwim::SWIM_CRAWL_RELEASESUB = 0.2f;
float CTaskSimpleSwim::SWIM_UWATER_THRESHOLD = 1.0f;
float CTaskSimpleSwim::SWIM_UWATER_TAPADD = 4.0f;
float CTaskSimpleSwim::SWIM_UWATER_HOLDSUB = 0.5f;
float CTaskSimpleSwim::SWIM_UWATER_RELEASESUB = 0.5f;

CTaskSimpleSwim::CTaskSimpleSwim(const CVector *pTargetPos, CPed *pTargetPed)
    : CTaskSimple(),
      m_bAddedIdleAnim(false),
      m_bAnimsReferenced(false),
      m_fControlSpeed(-1.0f),
      m_vecTargetPos(0.0f, 0.0f, 0.0f),
      m_pTargetPed(pTargetPed),
      m_fDiveAngle(0.0f),
      m_fRollAngle(0.0f),
      m_fPitchTorso(0.0f),
      m_fRollTorso(0.0f),
      m_fDiveSurfaceSpeed(0.0f),
      m_nLastParticleTime(0),
      m_pClimbEnt(NULL),
      m_fStopTimer(0.0f),
      m_nSwimTimer(0)
{
    m_nSwimState = SWIM_IDLE;
    m_nSwimAnim = ANIM_STD_NUM;
    if (pTargetPos)
        m_vecTargetPos = *pTargetPos;
    if (m_pTargetPed)
        REGREF(m_pTargetPed, (CEntity **)&m_pTargetPed);
    m_pFxSys = NULL;
    m_playedDiveSplash = false;
    fDistanceOffset = 0.0f;
}

CTaskSimpleSwim::~CTaskSimpleSwim()
{
    if (m_bAnimsReferenced)
    {
        CAnimBlock *pAnimBlock = CAnimManager::GetAnimBlendAssoc(ANIM_SWIM_PED)->GetAnimBlock();
        int32 blockIndex = pAnimBlock - CAnimManager::ms_aAnimBlocks;
        CAnimManager::RemoveAnimBlockRef(blockIndex);
    }
    TIDYREF(m_pClimbEnt, &m_pClimbEnt);
    if (m_pTargetPed)
        m_pTargetPed->CleanUpOldReference((CEntity **)&m_pTargetPed);
}

bool CTaskSimpleSwim::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    if (iPriority == ABORT_PRIORITY_IMMEDIATE)
    {
        CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, pPed->m_motionAnimGroup, ANIM_STD_IDLE, 1000.0f);
        pPed->SetMoveState(PEDMOVE_STILL);
        pPed->m_eMoveStateAnim = PEDMOVE_STILL;
        if (m_nSwimAnim != ANIM_STD_NUM)
        {
            CAnimBlendAssociation *pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, m_nSwimAnim);
            if (pAnim)
                pAnim->SetBlendDelta(-1000.0f);
        }
        pPed->RestoreHeadingRate();
    }
    else if (pEvent)
    {
        if (pEvent->GetEventPriority() > E_PRIORITY_KNOCK_OFF_BIKE ||
            (pEvent->GetEventType() == CEventTypes::EVENT_DAMAGE && ((CEventDamage *)pEvent)->HasKilledPed() &&
             ((CEventDamage *)pEvent)->m_bWitnessedFirstHand))
        {
            DestroyFxSystem();
            return true;
        }
        return false;
    }
    else
        return false;
    DestroyFxSystem();
    return true;
}

static TweakFloat SWIM_AI_TARGET_RANGE = 1.0f;
static TweakFloat SWIM_PLAYER_TARGET_RANGE = 0.5f;

bool CTaskSimpleSwim::ProcessPed(CPed *pPed)
{
    if (m_pClimbEnt)
    {
        CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, pPed->m_motionAnimGroup, ANIM_STD_IDLE, 8.0f);
        pPed->SetMoveState(PEDMOVE_STILL);
        pPed->m_eMoveStateAnim = PEDMOVE_STILL;
        DestroyFxSystem();
        return true;
    }

    if (m_fStopTimer > SWIM_STOP_TIME || pPed->m_nPedFlags.bInVehicle)
    {
        CAnimBlendAssociation *pAnim = NULL;
        if (m_nSwimAnim != ANIM_STD_NUM)
            pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, m_nSwimAnim);
        pPed->m_eMoveStateAnim = PEDMOVE_STILL;
        pPed->SetMoveState(PEDMOVE_STILL);
        AnimationId nAddAnimId = ANIM_STD_IDLE;
        if (pAnim)
        {
            if (pAnim->GetAnimId() == ANIM_STD_CLIMB_GRAB)
                pAnim->SetFlag(ABA_FLAG_ISFINISHAUTOREMOVE);
            else
                pAnim->SetBlendDelta(-4.0f);

            if (m_nSwimAnim == ANIM_SWIM_BREAST)
            {
                pPed->m_eMoveStateAnim = PEDMOVE_WALK;
                pPed->SetMoveState(PEDMOVE_WALK);
                nAddAnimId = ANIM_STD_WALK;
            }
            else if (m_nSwimAnim == ANIM_SWIM_CRAWL)
            {
                pPed->m_eMoveStateAnim = PEDMOVE_RUN;
                pPed->SetMoveState(PEDMOVE_RUN);
                nAddAnimId = ANIM_STD_RUN;
            }
        }
        CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, pPed->m_motionAnimGroup, nAddAnimId, 4.0f);
        pPed->RestoreHeadingRate();
        DestroyFxSystem();
        return true;
    }

    pPed->m_nPedFlags.bIsInTheAir = false;

    if (pPed->IsPlayer() == true)
    {
        if (m_nSwimTimer && m_nSwimState != SWIM_UNDERWATER)
        {
            ProcessControlAI(pPed);
            if (m_nSwimTimer > CTimer::GetTimeElapsedInMilliseconds())
                m_nSwimTimer -= CTimer::GetTimeElapsedInMilliseconds();
            else
                m_nSwimTimer = 0;
            pPed->GetPlayerData()->m_moveBlendRatio = (m_vecTargetPos - pPed->GetPosition()).Magnitude2D();
            if (pPed->GetPlayerData()->m_moveBlendRatio < 0.5f)
            {
                pPed->GetPlayerData()->m_moveBlendRatio = 0.0f;
                CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, pPed->m_motionAnimGroup, ANIM_STD_IDLE,
                                             4.0f);
                pPed->RestoreHeadingRate();
                DestroyFxSystem();
                return true;
            }
            if (pPed->GetPlayerData()->m_moveBlendRatio > 1.0f)
                pPed->GetPlayerData()->m_moveBlendRatio = 1.0f;
        }
        else
        {
            ProcessControlInput((CPlayerPed *)pPed);
            m_nSwimTimer = 0;
        }

        bool bUnderWater = false;
        float fUseBreathRate = 1.0f;
        if (m_nSwimState == SWIM_UNDERWATER)
        {
            bUnderWater = true;
            CAnimBlendAssociation *pAnim =
                RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_SWIM_UWATER);
            if (pAnim)
                fUseBreathRate = 1.0f + pAnim->GetSpeed() * pAnim->GetBlendAmount();
        }
        ((CPlayerPed *)pPed)->HandlePlayerBreath(bUnderWater, fUseBreathRate);

        if (m_bAddedIdleAnim && m_nSwimState != SWIM_UNDERWATER &&
            pPed->GetPlayerData()->m_fBreath < CStats::GetFatAndMuscleModifier(STAT_MODIFIER_BREATH_UNDERWATER) * 0.5f)
            pPed->Say(CONTEXT_GLOBAL_PAIN_CJ_SWIM_GASP, 0, 1.0f, 0, 0, 0);

        pPed->SetMoveState(PEDMOVE_NONE);
    }
    else
    {
        ProcessControlAI(pPed);
        if (m_nSwimState == SWIM_UNDERWATER)
        {
            CPedDamageResponseCalculator damageResponseCalculator(NULL, CTimer::GetTimeStep(), WEAPONTYPE_DROWNING,
                                                                  PED_SPHERE_CHEST, false);
            CEventDamage event(NULL, CTimer::GetTimeInMilliseconds(), WEAPONTYPE_DROWNING, PED_SPHERE_CHEST, 0, false,
                               pPed->m_nPedFlags.bInVehicle);
            if (event.AffectsPed(pPed) == true)
                damageResponseCalculator.ComputeDamageResponse(pPed, event.GetDamageResponseData(), true);
            else
                event.GetDamageResponseData().SetDamageCalculated();
            pPed->GetPedIntelligence()->AddEvent(event, false);
        }
    }

    ProcessSwimAnims(pPed);
    ProcessSwimmingResistance(pPed);
    ProcessEffects(pPed);
    return false;
}

void CTaskSimpleSwim::ProcessControlAI(CPed *pPed)
{
    m_nSwimState = SWIM_IDLE;
    if (m_pTargetPed)
    {
        CVector vecDirn = m_pTargetPed->GetPosition() - pPed->GetPosition();
        vecDirn.Normalise();
        // follow 1.5, 2, 2.5 or 3 m short of the target ped, picked once
        if (fDistanceOffset == 0.0f)
            fDistanceOffset = (CGeneral::GetRandomNumber() & 3) * 0.5f + 1.5f;
        m_vecTargetPos = m_pTargetPed->GetPosition() - fDistanceOffset * vecDirn;
    }

    bool bFollowingPlayer = false;
    if (m_vecTargetPos.x != 0.0f || m_vecTargetPos.y != 0.0f || m_vecTargetPos.z != 0.0f)
    {
        pPed->m_fDesiredHeading =
            CMaths::ATan2(-(m_vecTargetPos - pPed->GetPosition()).x, (m_vecTargetPos - pPed->GetPosition()).y);
        float fTargetRange = pPed->IsPlayer() ? SWIM_PLAYER_TARGET_RANGE : SWIM_AI_TARGET_RANGE;
        if ((m_vecTargetPos - pPed->GetPosition()).Magnitude2D() > fTargetRange)
        {
            m_nSwimState = SWIM_BREAST;
            if (m_pTargetPed && CPedGroups::GetPedsGroup(pPed) &&
                CPedGroups::GetPedsGroup(pPed)->GetGroupMembership()->GetLeader() == m_pTargetPed)
            {
                if (m_pTargetPed->GetPedIntelligence()->GetTaskSwim() &&
                    m_pTargetPed->GetPedIntelligence()->GetTaskSwim()->m_nSwimState == SWIM_CRAWL &&
                    (m_vecTargetPos - pPed->GetPosition()).Magnitude2D() > 5.0f)
                    m_nSwimState = SWIM_CRAWL;
                bFollowingPlayer = true;
            }
            else if (m_fControlSpeed > 1.0f && (m_vecTargetPos - pPed->GetPosition()).Magnitude2D() > 2.0f)
                m_nSwimState = SWIM_CRAWL;
        }
    }

    // look for an edge to climb out on one frame in 128, staggered by each ped's random seed
    if (m_pTargetPed && m_pTargetPed->GetIsStanding() && !m_pTargetPed->m_nPhysicalFlags.bIsInWater)
    {
        if (((CTimer::m_FrameCounter + pPed->RandomSeed + 124) & 127) == 0 &&
            CTaskSimpleClimb::TestForClimb(pPed, m_vecEdge, m_fEdgeHeading, m_nEdgeSurfaceType, true))
            m_nSwimState = SWIM_JUMP;
    }
    // original bug: m_pTargetPed can be NULL here (the test above fails on it too), unless bCanClimbOntoBoat is only
    // ever set with a target ped
    else if (pPed->m_nPedFlags.bCanClimbOntoBoat && !m_pTargetPed->m_nPhysicalFlags.bIsInWater &&
             (m_vecTargetPos - pPed->GetPosition()).Magnitude2D() < 1.0f)
    {
        if (((CTimer::m_FrameCounter + pPed->RandomSeed + 124) & 127) == 0 &&
            CTaskSimpleClimb::TestForClimb(pPed, m_vecEdge, m_fEdgeHeading, m_nEdgeSurfaceType, true))
            m_nSwimState = SWIM_JUMP;
    }

    m_fPitchTorso = 0.0f;
    m_fRollTorso = 0.0f;
    // declared at function scope, between the stores and the test (the DWARF's scope and lines)
    static float SWIM_AI_PED_MOVESPEED_MULT = 0.5f;
    if (!bFollowingPlayer && !pPed->IsPlayer() && m_fControlSpeed < 0.0f)
        pPed->m_extractedVelocity *= SWIM_AI_PED_MOVESPEED_MULT;
}

// the DWARF's tweak values, declared before ProcessControlInput in this order; SURFACE_DIVE_ANGLE_MULT (1.0f) and
// SWIM_PITCHROLL_SCALE_MAX (0.5f) are there too, their uses unconfirmed (a multiply by 1 folds away; `m_fRollAngle *
// 2.0f` may be a divide by the scale)
static TweakFloat SWIM_HEADING_RATE = -0.03f;
static TweakFloat SWIM_HEADING_RATE_2PLAYER = 0.08f;
static TweakFloat SWIM_PITCH_RATE = 0.02f;
static TweakFloat SWIM_ROLL_RATE = 0.04f;
static TweakFloat SWIM_TORSO_ROLL_RATE = 0.08f;
static TweakFloat SWIM_TORSO_PITCH_RATE = -0.08f;
static TweakFloat SURFACE_ROLL_RATE = 0.04f;
static TweakFloat SURFACE_TORSO_ROLL_RATE = 0.08f;
static TweakFloat SURFACE_TORSO_PITCH_RATE = 0.04f;
static TweakFloat SWIM_ROLL_RETURN_RATE = 0.95f;
static TweakFloat SWIM_TORSO_RETURN_RATE = 0.92f;
static TweakFloat SWIM_TRANSITION_RETURN_RATE = 0.95f;
static TweakFloat SWIM_DIVE_GO_VERT = 0.001f;

void CTaskSimpleSwim::ProcessControlInput(CPlayerPed *pPlayerPed)
{
    if (!m_bAddedIdleAnim || !m_bAnimsReferenced)
    {
        pPlayerPed->GetPlayerData()->m_moveBlendRatio = 0.0f;
        return;
    }

    CPad *pPad = pPlayerPed->GetPadFromPlayer();
    CVector2D vec2DStickVector = CVector2D(pPad->GetPedWalkLeftRight(), pPad->GetPedWalkUpDown()) / 128.0f;
    float moveBlendRatio = vec2DStickVector.Magnitude();

    if (m_nSwimState < SWIM_DIVE)
    {
        if (pPad->SwimJumpJustDown() == true)
            m_nSwimState = SWIM_JUMP;
        else if (pPad->DiveJustDown() == true)
        {
            m_nSwimState = SWIM_DIVE;
            pPlayerPed->GetPlayerData()->m_moveBlendRatio = 0.0f;
        }
    }

    switch (m_nSwimState)
    {
    // An empty case before DIVE: lines 1959-1963 hold no code, and SimplifyCFG's removal of a case that goes to the
    // default moves the last case group (IDLE/BREAST/CRAWL) into its slot, which puts the UNDERWATER code before it in
    // instruction selection's order: the literal pool's order. Which state it names is unconfirmed (JUMP or
    // JUST_ENTERED_WATER give the same code).
    case SWIM_JUMP:
        break;
    case SWIM_DIVE:
        if (m_fDiveSurfaceSpeed > 0.0f)
            m_fDiveSurfaceSpeed = 0.0f;
        break;
    case SWIM_UNDERWATER:
        if (CHID::GetInputType() == HID_INPUT_TYPE_KEYBOARD)
        {
            CVector vecCamFront = TheCamera.Cams[TheCamera.ActiveCam].Front;
            if (TheCamera.GetLookDirection() != LOOKING_FORWARD)
            {
                vecCamFront *= -1.0f;
                vecCamFront.z = 0.0f;
            }

            pPlayerPed->m_fDesiredHeading = CMaths::ATan2(-vecCamFront.x, vecCamFront.y);

            vec2DStickVector.x = -(pPlayerPed->m_fDesiredHeading - pPlayerPed->m_fCurrentHeading);
            if (vec2DStickVector.x > PI)
                vec2DStickVector.x -= TWOPI;
            else if (vec2DStickVector.x < -PI)
                vec2DStickVector.x += TWOPI;

            vec2DStickVector.x = CMaths::Min(1.0f, CMaths::Max(-1.0f, vec2DStickVector.x * 10.0f));

            m_fRollAngle += SWIM_ROLL_RATE * vec2DStickVector.x * CTimer::GetTimeStep();

            m_fRollTorso += SWIM_TORSO_ROLL_RATE * vec2DStickVector.x * CTimer::GetTimeStep();

            float fCameraDiveAngle = CMaths::ASin(vecCamFront.z);
            vec2DStickVector.y = fCameraDiveAngle - m_fDiveAngle;

            vec2DStickVector.y = CMaths::Min(1.0f, CMaths::Max(-1.0f, vec2DStickVector.y * 10.0f));

            if (m_fDiveSurfaceSpeed == 0.0f || vec2DStickVector.y < 0.0f)
                m_fDiveAngle += SWIM_PITCH_RATE * vec2DStickVector.y * CTimer::GetTimeStep();

            float fTorsoPitchAdd = vec2DStickVector.y;

            fTorsoPitchAdd += vec2DStickVector.x * -0.08f * MAX(-1.0f, MIN(1.0f, m_fRollAngle * 2.0f));
            m_fPitchTorso += MAX(MIN(fTorsoPitchAdd, 1.0f), -1.0f) * SWIM_TORSO_PITCH_RATE * CTimer::GetTimeStep();
        }
        else if (moveBlendRatio > 0.0f)
        {
            vec2DStickVector /= moveBlendRatio;

            pPlayerPed->m_fDesiredHeading += SWIM_HEADING_RATE * vec2DStickVector.x * CTimer::GetTimeStep();
            if (pPlayerPed->m_fDesiredHeading > PI)
                pPlayerPed->m_fDesiredHeading -= TWOPI;
            else if (pPlayerPed->m_fDesiredHeading < -PI)
                pPlayerPed->m_fDesiredHeading += TWOPI;

            m_fRollAngle += SWIM_ROLL_RATE * vec2DStickVector.x * CTimer::GetTimeStep();

            m_fRollTorso += SWIM_TORSO_ROLL_RATE * vec2DStickVector.x * CTimer::GetTimeStep();

            if (MobileSettings::Get(MS_InvertLook) && (m_fDiveSurfaceSpeed == 0.0f || vec2DStickVector.y > 0.0f))
                m_fDiveAngle += SWIM_PITCH_RATE * vec2DStickVector.y * CTimer::GetTimeStep();
            else if (!MobileSettings::Get(MS_InvertLook) && (m_fDiveSurfaceSpeed == 0.0f || vec2DStickVector.y < 0.0f))
                m_fDiveAngle += -SWIM_PITCH_RATE * vec2DStickVector.y * CTimer::GetTimeStep();

            float fTorsoPitchAdd = vec2DStickVector.y;

            fTorsoPitchAdd += vec2DStickVector.x * -0.08f * MAX(-1.0f, MIN(1.0f, m_fRollAngle * 2.0f));
            m_fPitchTorso +=
                CMaths::Max(CMaths::Min(fTorsoPitchAdd, 1.0f), -1.0f) * SWIM_TORSO_PITCH_RATE * CTimer::GetTimeStep();
        }

        m_fDiveAngle += CTimer::GetTimeStep() * SWIM_DIVE_GO_VERT;

        m_fDiveAngle =
            MAX(-SWIM_MAX_DIVE_ANGLE_DEG * PI / 180.0f, MIN(SWIM_MAX_DIVE_ANGLE_DEG * PI / 180.0f, m_fDiveAngle));

        if (pPlayerPed->GetPlayerData()->m_fSprintEnergy <= 0.0f)
            pPlayerPed->GetPlayerData()->m_fSprintEnergy = 0.1f;

        pPlayerPed->ControlButtonSprint(SPRINT_UNDER_WATER);
        break;
    case SWIM_IDLE:
    case SWIM_BREAST:
    case SWIM_CRAWL:
        // no braces: b2PlayerControls is in the switch body's scope (the DWARF's block encloses the other cases),
        // legal as this is the last case group
        bool b2PlayerControls = false;
        if (CGameLogic::IsPlayerUse2PlayerControls(pPlayerPed) == true)
        {
            b2PlayerControls = true;
            if (moveBlendRatio > 0.0f)
            {
                float fStickAngle =
                    CGeneral::GetRadianAngleBetweenPoints(0.0f, 0.0f, -vec2DStickVector.x, vec2DStickVector.y);
                fStickAngle = fStickAngle - TheCamera.Orientation;
                fStickAngle = CGeneral::LimitRadianAngle(fStickAngle);
                CVector vecDesiredDirection(-CMaths::Sin(fStickAngle), CMaths::Cos(fStickAngle), 0.0f);

                if (fStickAngle > pPlayerPed->m_fCurrentHeading + PI)
                    fStickAngle -= TWOPI;
                else if (fStickAngle < pPlayerPed->m_fCurrentHeading - PI)
                    fStickAngle += TWOPI;

                fStickAngle -= pPlayerPed->m_fCurrentHeading;
                if (fStickAngle > 1.0f)
                    fStickAngle = 1.0f;
                else if (fStickAngle < -1.0f)
                    fStickAngle = -1.0f;

                pPlayerPed->m_fDesiredHeading =
                    pPlayerPed->m_fCurrentHeading + fStickAngle * SWIM_HEADING_RATE_2PLAYER * CTimer::GetTimeStep();
                if (pPlayerPed->m_fDesiredHeading > PI)
                    pPlayerPed->m_fDesiredHeading -= TWOPI;
                else if (pPlayerPed->m_fDesiredHeading < -PI)
                    pPlayerPed->m_fDesiredHeading += TWOPI;

                if (CGameLogic::IsPlayerAllowedToGoInThisDirection(pPlayerPed, vecDesiredDirection, 0.0f) == true)
                {
                    vec2DStickVector.x =
                        moveBlendRatio * DotProduct(vecDesiredDirection, pPlayerPed->GetMatrix().GetRight());
                    vec2DStickVector.y =
                        -moveBlendRatio * DotProduct(vecDesiredDirection, pPlayerPed->GetMatrix().GetForward());
                }
                else
                {
                    vec2DStickVector.x = 0.0f;
                    vec2DStickVector.y = 0.0f;
                    moveBlendRatio = 0.0f;
                }
            }
        }

        if (CHID::GetInputType() == HID_INPUT_TYPE_KEYBOARD)
        {
            pPlayerPed->m_fDesiredHeading = CMaths::ATan2(-TheCamera.Cams[TheCamera.ActiveCam].Front.x,
                                                          TheCamera.Cams[TheCamera.ActiveCam].Front.y);
            if (TheCamera.GetLookDirection() != LOOKING_FORWARD)
            {
                pPlayerPed->m_fDesiredHeading += PI;
                if (pPlayerPed->m_fDesiredHeading > PI)
                    pPlayerPed->m_fDesiredHeading -= TWOPI;
            }

            moveBlendRatio = -vec2DStickVector.y;

            float maxAccel = 0.07f * CTimer::GetTimeStep();
            if (moveBlendRatio - pPlayerPed->GetPlayerData()->m_moveBlendRatio > maxAccel)
                moveBlendRatio = pPlayerPed->GetPlayerData()->m_moveBlendRatio + maxAccel;
            pPlayerPed->GetPlayerData()->m_moveBlendRatio = moveBlendRatio;

            vec2DStickVector.x = -(pPlayerPed->m_fDesiredHeading - pPlayerPed->m_fCurrentHeading);
            if (vec2DStickVector.x > PI)
                vec2DStickVector.x -= TWOPI;
            else if (vec2DStickVector.x < -PI)
                vec2DStickVector.x += TWOPI;

            vec2DStickVector.x = CMaths::Min(1.0f, CMaths::Max(-1.0f, vec2DStickVector.x * 10.0f));
        }
        else if (moveBlendRatio > 0.0f)
        {
            if (!b2PlayerControls)
            {
                pPlayerPed->m_fDesiredHeading += SWIM_HEADING_RATE * vec2DStickVector.x * CTimer::GetTimeStep();
                if (pPlayerPed->m_fDesiredHeading > PI)
                    pPlayerPed->m_fDesiredHeading -= TWOPI;
                else if (pPlayerPed->m_fDesiredHeading < -PI)
                    pPlayerPed->m_fDesiredHeading += TWOPI;

                if (m_nSwimState == SWIM_IDLE)
                    moveBlendRatio = -vec2DStickVector.y;
                else if (vec2DStickVector.y > 0.0f)
                    moveBlendRatio -= vec2DStickVector.y;

                if (moveBlendRatio < 0.0f)
                    moveBlendRatio = 0.0f;
            }

            float maxAccel = 0.07f * CTimer::GetTimeStep();
            if (moveBlendRatio - pPlayerPed->GetPlayerData()->m_moveBlendRatio > maxAccel)
                moveBlendRatio = pPlayerPed->GetPlayerData()->m_moveBlendRatio + maxAccel;
            pPlayerPed->GetPlayerData()->m_moveBlendRatio = moveBlendRatio;
        }
        else
        {
            if (pPlayerPed->GetPlayerData()->m_moveBlendRatio > 0.0f)
                pPlayerPed->GetPlayerData()->m_moveBlendRatio =
                    MAX(pPlayerPed->GetPlayerData()->m_moveBlendRatio - 0.05f * CTimer::GetTimeStep(), 0.0f);
        }

        m_fRollTorso += vec2DStickVector.x * SURFACE_TORSO_ROLL_RATE * CTimer::GetTimeStep();
        if (m_nSwimState == SWIM_BREAST)
        {
            m_fPitchTorso =
                CMaths::Abs(vec2DStickVector.x) * SURFACE_TORSO_PITCH_RATE * CTimer::GetTimeStep() + m_fPitchTorso;
        }
        else if (m_nSwimState == SWIM_CRAWL)
        {
            m_fRollAngle = vec2DStickVector.x * SURFACE_ROLL_RATE * CTimer::GetTimeStep() + m_fRollAngle;

            float fWaterZ1 = 0.0f, fWaterZ2 = 0.0f;
            CVector vec1 = pPlayerPed->GetPosition() + pPlayerPed->GetMatrix().GetForward();
            CVector vec2 = pPlayerPed->GetPosition() - pPlayerPed->GetMatrix().GetForward();
            if (CWaterLevel::GetWaterLevel(vec1.x, vec1.y, vec1.z, &fWaterZ1, true, NULL) == true &&
                CWaterLevel::GetWaterLevel(vec2.x, vec2.y, vec2.z, &fWaterZ2, true, NULL) == true)
                m_fDiveAngle = CMaths::ATan2(fWaterZ1 - fWaterZ2, 2.0f);
        }

        if (pPlayerPed->ControlButtonSprint(SPRINT_ON_WATER) >= 1.0f)
            m_nSwimState = SWIM_CRAWL;
        else if (pPlayerPed->GetPlayerData()->m_moveBlendRatio > 0.5f)
            m_nSwimState = SWIM_BREAST;
        else
            m_nSwimState = SWIM_IDLE;
        break;
    }

    float fReturnRate = 0.95f;

    if (m_fRollAngle > 0.01f || m_fRollAngle < -0.01f)
        m_fRollAngle *= CMaths::Pow(SWIM_ROLL_RETURN_RATE, CTimer::GetTimeStep());
    else
        m_fRollAngle = 0.0f;

    if (m_nSwimState != SWIM_UNDERWATER && m_nSwimState != SWIM_CRAWL)
    {
        if (m_fDiveAngle > 0.01f || m_fDiveAngle < -0.01f)
            m_fDiveAngle *= CMaths::Pow(0.95f, CTimer::GetTimeStep());
        else
            m_fDiveAngle = 0.0f;
    }

    // fReturnRate's location list is const 0.95 from here to the Pow (the else's assignment keeps the dive clamp's
    // first InstCombine from folding its compare: one more block reachable from it, see
    // docs/symptoms/clamp-compare-folded-when-few-blocks-follow.md)
    if (m_nSwimState != SWIM_JUMP && m_nSwimState != SWIM_DIVE)
        fReturnRate = SWIM_TORSO_RETURN_RATE;
    else
        fReturnRate = SWIM_TRANSITION_RETURN_RATE;

    if (m_fRollTorso > 0.01f || m_fRollTorso < -0.01f || m_fPitchTorso > 0.01f || m_fPitchTorso < -0.01f)
    {
        fReturnRate = CMaths::Pow(fReturnRate, CTimer::GetTimeStep());
        m_fRollTorso *= fReturnRate;
        m_fPitchTorso *= fReturnRate;
    }
    else
    {
        m_fRollTorso = 0.0f;
        m_fPitchTorso = 0.0f;
    }

    if (m_nSwimState == SWIM_BREAST)
        pPlayerPed->HandleSprintEnergy(false, 0.5f);
    else if (m_nSwimState != SWIM_CRAWL)
        pPlayerPed->HandleSprintEnergy(false, 1.0f);
}

void CTaskSimpleSwim::ApplyRollAndPitch(CPed *pPed)
{
    LimbOrientation torso;
    torso.yaw = m_fRollTorso;
    torso.pitch = m_fPitchTorso;
    pPed->m_ik.RotateTorso(pPed->m_aPedFrames[PED_TORSO], torso, false);

    CMatrix bodyMat(pPed->GetRwMatrix(), false);
    CMatrix rotMat;
    rotMat.SetTranslate(0.0f, 0.0f, 0.0f);
    rotMat.RotateY(m_fRollAngle);
    rotMat.RotateX(m_fDiveAngle);
    bodyMat *= rotMat;
    bodyMat.UpdateRW();
    pPed->UpdateRwFrame();
}

void CTaskSimpleSwim::CreateFxSystem(CPed *pPed, RwMatrix *pMat)
{
    CVector offset(0.0f, 0.0f, 0.0f);
    m_pFxSys = g_fxMan.CreateFxSystem("water_ripples", &offset, pMat, false);
    if (m_pFxSys)
    {
        m_pFxSys->CopyParentMatrix();
        m_pFxSys->Play();
    }
}

void CTaskSimpleSwim::DestroyFxSystem()
{
    if (m_pFxSys)
    {
        m_pFxSys->Kill();
        m_pFxSys = NULL;
    }
}

void CTaskSimpleSwim::ProcessEffects(CPed *pPed)
{
    CVector ripplePos = pPed->GetPosition() + 0.4f * pPed->GetForward();
    if (pPed->GetPlayerData())
        ripplePos.z = pPed->GetPlayerData()->m_waterHeight;
    else
        ripplePos.z += 0.5f;

    if (m_nSwimState != SWIM_IDLE)
        DestroyFxSystem();
    else
    {
        RwMatrix *pMat = RwMatrixCreate();
        pMat->pos.x = ripplePos.x;
        pMat->pos.y = ripplePos.y;
        pMat->pos.z = ripplePos.z;
        RwMatrixUpdate(pMat);
        if (m_pFxSys == NULL)
            CreateFxSystem(pPed, pMat);
        if (m_pFxSys)
        {
            m_pFxSys->SetMatrix(pMat);
            m_pFxSys->SetLocalParticles(true);
        }
        RwMatrixDestroy(pMat);
    }

    if (m_nSwimState == SWIM_DIVE)
    {
        if (!m_playedDiveSplash)
        {
            CVector splashPos = ripplePos;
            g_fx.TriggerWaterSplash(splashPos);
            m_playedDiveSplash = true;
            pPed->m_PedAudioEntity.AddAudioEvent(AUDIO_EVENT_PED_SWIM_DIVE_SPLASH, 0.0f, 1.0f, NULL, 0, 0, 0);
        }
    }
    else
    {
        m_playedDiveSplash = false;
        if (m_nSwimState == SWIM_BREAST || m_nSwimState == SWIM_CRAWL)
        {
            if (CTimer::GetTimeInMilliseconds() - m_nLastParticleTime > SWIM_PARTICLE_INTERVAL_MS)
            {
                m_nLastParticleTime = CTimer::GetTimeInMilliseconds();
                CVector forward = pPed->GetMatrix().GetForward();
                float angle = CGeneral::LimitAngle(CGeneral::GetAngleBetweenPoints(forward.x, forward.y, 0.0f, 0.0f));
                angle = angle + 180.0f;
                FxPrtMult_c fxMults(1.0f, 1.0f, 1.0f, 0.2f, 0.4f, 0.0f, 0.5f);
                CVector vel(0.0f, 0.0f, 0.0f);
                g_fx.m_fxSysWake->AddParticle(&ripplePos, &vel, 0.0f, &fxMults, angle, 1.2f, 0.6f, false);
            }
            pPed->m_PedAudioEntity.AddAudioEvent(AUDIO_EVENT_PED_SWIM_WAKE, 0.0f, 1.0f, NULL, 0, 0, 0);

            if (m_nSwimState == SWIM_CRAWL)
            {
                RpHAnimHierarchy *pHierarchy = GetAnimHierarchyFromSkinClump((RpClump *)pPed->GetRwObject());
                int32 boneId = RpHAnimIDGetIndex(pHierarchy, BONETAG_R_HAND);
                RwV3d *pRHandPos = RwMatrixGetPos(&RpHAnimHierarchyGetMatrixArray(pHierarchy)[boneId]);
                boneId = RpHAnimIDGetIndex(pHierarchy, BONETAG_L_HAND);
                RwV3d *pLHandPos = RwMatrixGetPos(&RpHAnimHierarchyGetMatrixArray(pHierarchy)[boneId]);
                boneId = RpHAnimIDGetIndex(pHierarchy, BONETAG_R_FOOT);
                RwV3d *pRFootPos = RwMatrixGetPos(&RpHAnimHierarchyGetMatrixArray(pHierarchy)[boneId]);
                boneId = RpHAnimIDGetIndex(pHierarchy, BONETAG_L_FOOT);
                RwV3d *pLFootPos = RwMatrixGetPos(&RpHAnimHierarchyGetMatrixArray(pHierarchy)[boneId]);

                float pedZ = pPed->GetPosition().z;
                if (CMaths::Abs(pRHandPos->z - pedZ) < 0.05f)
                {
                    FxSystem_c *fxSysPtr = g_fxMan.CreateFxSystem("water_swim", pRHandPos, NULL, false);
                    if (fxSysPtr)
                    {
                        fxSysPtr->PlayAndKill();

                        pPed->m_PedAudioEntity.AddAudioEvent(AUDIO_EVENT_PED_SWIM_STROKE_SPLASH, 0.0f, 1.0f, NULL, 0, 0,
                                                             0);
                    }
                }
                if (CMaths::Abs(pLHandPos->z - pedZ) < 0.05f)
                {
                    FxSystem_c *fxSysPtr = g_fxMan.CreateFxSystem("water_swim", pLHandPos, NULL, false);
                    if (fxSysPtr)
                    {
                        fxSysPtr->PlayAndKill();

                        pPed->m_PedAudioEntity.AddAudioEvent(AUDIO_EVENT_PED_SWIM_STROKE_SPLASH, 0.0f, 1.0f, NULL, 0, 0,
                                                             0);
                    }
                }
                if (CMaths::Abs(pRFootPos->z - pedZ) < 0.05f)
                {
                    FxSystem_c *fxSysPtr = g_fxMan.CreateFxSystem("water_swim", pRFootPos, NULL, false);
                    if (fxSysPtr)
                    {
                        fxSysPtr->PlayAndKill();

                        pPed->m_PedAudioEntity.AddAudioEvent(AUDIO_EVENT_PED_SWIM_STROKE_SPLASH, 0.0f, 1.0f, NULL, 0, 0,
                                                             0);
                    }
                }
                if (CMaths::Abs(pLFootPos->z - pedZ) < 0.05f)
                {
                    FxSystem_c *fxSysPtr = g_fxMan.CreateFxSystem("water_swim", pLFootPos, NULL, false);
                    if (fxSysPtr)
                    {
                        fxSysPtr->PlayAndKill();

                        pPed->m_PedAudioEntity.AddAudioEvent(AUDIO_EVENT_PED_SWIM_STROKE_SPLASH, 0.0f, 1.0f, NULL, 0, 0,
                                                             0);
                    }
                }
            }
        }
        else if (m_nSwimState == SWIM_UNDERWATER)
        {
            if (CTimer::GetTimeInMilliseconds() - m_nLastParticleTime > SWIM_PARTICLE_INTERVAL_MS)
            {
                m_nLastParticleTime = CTimer::GetTimeInMilliseconds();
                int32 chance;
                if (pPed->IsPlayer() == true)
                {
                    float fBreathRatio = pPed->GetPlayerData()->m_fBreath /
                                         CStats::GetFatAndMuscleModifier(STAT_MODIFIER_BREATH_UNDERWATER);
                    chance = (100.0f - fBreathRatio * 100.0f) / 3.0f;
                }
                else
                    chance = SWIM_AI_BUBBLE_CHANCE;
                if (CGeneral::GetRandomNumberInRange(0, 100) < chance)
                {
                    RpHAnimHierarchy *pHierarchy = GetAnimHierarchyFromSkinClump((RpClump *)pPed->m_pRwObject);
                    // node 3 of the skin hierarchy: the head (headPos), by index, not through RpHAnimIDGetIndex
                    RwMatrix *pNodeMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[3];
                    CVector headPos(*RwMatrixGetPos(pNodeMatrix));
                    static FxPrtMult_c fxMults(1.0f, 1.0f, 1.0f, 0.25f, 0.3f, 0.0f, 0.5f);
                    CVector vel(0.0f, 0.0f, 2.0f);
                    g_fx.m_fxSysBubble->AddParticle(&headPos, &vel, 0.0f, &fxMults, -1.0f, 1.2f, 0.6f, false);
                }
            }
        }
    }
}

static TweakFloat SWIM_JUMP_LAUNCH_FORCE = 8.0f;
static TweakFloat SWIM_JUMP_TIME_TO_ADD_GRAB_ANIM = 0.25f;

void CTaskSimpleSwim::ProcessSwimAnims(CPed *pPed)
{
    CAnimBlendAssociation *pIdle = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_STD_IDLE_SWIM);
    if (!m_bAddedIdleAnim)
    {
        if (pIdle == NULL)
            pIdle = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_IDLE_SWIM, 8.0f);
        if (pIdle && pIdle->GetBlendAmount() >= 1.0f)
            m_bAddedIdleAnim = true;
        RpAnimBlendClumpSetBlendDeltas((RpClump *)pPed->m_pRwObject, ABA_FLAG_ISPARTIAL, -8.0f);
        if (pPed->GetWeapon()->m_pWeaponFxSys)
        {
            pPed->GetWeapon()->m_pWeaponFxSys->Kill();
            pPed->GetWeapon()->m_pWeaponFxSys = NULL;
        }
        float fWaterZPos = 0.0f;
        if (pPed->IsPlayer() == true && m_nSwimState == SWIM_IDLE &&
            CWaterLevel::GetWaterLevel(pPed->GetPosition().x, pPed->GetPosition().y, pPed->GetPosition().z, &fWaterZPos,
                                       true, NULL) == true)
        {
            if (pPed->GetPosition().z < fWaterZPos - 2.0f)
                m_nSwimState = SWIM_UNDERWATER;
        }
    }
    else if (pIdle && pIdle->GetBlendAmount() < 1.0f && pIdle->GetBlendDelta() <= 0.0f)
        CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_IDLE_SWIM, 8.0f);

    if (!m_bAnimsReferenced)
    {
        CAnimBlock *pAnimBlock = CAnimManager::GetAnimBlendAssoc(ANIM_SWIM_PED)->GetAnimBlock();
        if (pAnimBlock == NULL)
            pAnimBlock = CAnimManager::GetAnimationBlock(CAnimManager::GetAnimBlockName(ANIM_SWIM_PED));
        int32 blockIndex = pAnimBlock - CAnimManager::ms_aAnimBlocks;
        if (pAnimBlock->m_loaded != true)
            CStreaming::RequestAnimations(blockIndex, STRFLAG_FORCE_LOAD);
        else
        {
            CAnimManager::AddAnimBlockRef(blockIndex);
            m_bAnimsReferenced = true;
        }
    }

    if (!m_bAddedIdleAnim || !m_bAnimsReferenced)
        return;

    CAnimBlendAssociation *pAnim;
    switch (m_nSwimState)
    {
    case SWIM_JUMP:
        if (m_nSwimAnim == ANIM_SWIM_JUMP)
        {
            pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_SWIM_JUMP);
            if (pAnim == NULL)
                m_nSwimState = SWIM_IDLE;
            else if (pAnim->GetCurrentTime() + pAnim->GetTimeStep() >=
                     pAnim->GetTotalTime() * SWIM_JUMP_TIME_TO_ADD_GRAB_ANIM)
            {
                pAnim =
                    CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_CLIMB_GRAB, 8.0f);
                pAnim->SetFlag(ABA_FLAG_ISFINISHAUTOREMOVE);
                m_nSwimAnim = ANIM_STD_CLIMB_GRAB;
            }
        }
        else if (m_nSwimAnim == ANIM_STD_CLIMB_GRAB)
        {
            pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_STD_CLIMB_GRAB);
            if (pAnim == NULL)
                m_nSwimState = SWIM_IDLE;
            else
            {
                float fWaterZPos = 0.0f;
                if (CWaterLevel::GetWaterLevel(pPed->GetPosition().x, pPed->GetPosition().y, pPed->GetPosition().z,
                                               &fWaterZPos, true, NULL) == true &&
                    fWaterZPos > pPed->GetPosition().z + 0.5f)
                    m_nSwimState = SWIM_IDLE;
            }
        }
        else
        {
            CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_SWIM_PED, ANIM_SWIM_JUMP, 8.0f);
            m_nSwimAnim = ANIM_SWIM_JUMP;
            pPed->m_vecMoveSpeed.z = SWIM_JUMP_LAUNCH_FORCE / pPed->m_fMass;
            m_pClimbEnt = CTaskSimpleClimb::TestForClimb(pPed, m_vecEdge, m_fEdgeHeading, m_nEdgeSurfaceType, true);
            if (m_pClimbEnt)
                REGREF(m_pClimbEnt, &m_pClimbEnt);
        }
        break;
    case SWIM_DIVE:
        if (m_nSwimAnim != ANIM_SWIM_DIVE)
        {
            CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_SWIM_PED, ANIM_SWIM_DIVE, 8.0f);
            m_nSwimAnim = ANIM_SWIM_DIVE;
        }
        else
        {
            pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_SWIM_DIVE);
            if (pAnim)
            {
                if (pAnim->GetCurrentTime() == pAnim->GetTotalTime())
                    m_nSwimState = SWIM_UNDERWATER;
            }
            else
                m_nSwimState = SWIM_IDLE;
        }
        break;
    case SWIM_UNDERWATER:
        if ((m_nSwimAnim == ANIM_SWIM_UWATER || m_nSwimAnim == ANIM_SWIM_UWATER_IDLE) && m_fDiveSurfaceSpeed >= 0.0f)
        {
            if (pPed->GetPlayerData() && ((CPlayerPed *)pPed)->GetButtonSprintResults(SPRINT_UNDER_WATER) >= 1.0f)
            {
                pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_SWIM_UWATER);
                if (pAnim == NULL || pAnim->GetBlendDelta() < 0.0f || pAnim->GetBlendAmount() == 0.0f)
                    pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_SWIM_PED, ANIM_SWIM_UWATER,
                                                         4.0f);
                if (pAnim->GetCurrentTime() == pAnim->GetTotalTime())
                {
                    pAnim->Start(0.0f);
                    pAnim->SetSpeed(
                        CMaths::Max(0.7f, ((CPlayerPed *)pPed)->GetButtonSprintResults(SPRINT_UNDER_WATER)));
                }
                m_nSwimAnim = ANIM_SWIM_UWATER;
            }
            else
            {
                pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_SWIM_UWATER_IDLE);
                if (pAnim == NULL || pAnim->GetBlendDelta() < 0.0f || pAnim->GetBlendAmount() == 0.0f)
                    CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_SWIM_PED, ANIM_SWIM_UWATER_IDLE,
                                                 4.0f);
                m_nSwimAnim = ANIM_SWIM_UWATER_IDLE;
            }
        }
        else
        {
            pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_SWIM_UWATER);
            if (pAnim == NULL)
            {
                CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_SWIM_PED, ANIM_SWIM_UWATER, 1000.0f);
                if (m_nSwimAnim == ANIM_STD_NUM || m_nSwimAnim == ANIM_STD_IDLE_SWIM)
                    m_fDiveSurfaceSpeed = -2.0f;
                else
                    m_fDiveSurfaceSpeed = -1.0f;
                m_nSwimAnim = ANIM_SWIM_UWATER;
            }
            else if (m_fDiveSurfaceSpeed < 0.0f && pAnim->GetBlendAmount() >= 0.99f)
            {
                if (m_fDiveSurfaceSpeed > -2.0f)
                    m_fDiveAngle = SWIM_DIVE_UNDER_ANGLE * PI / 180.0f;
                else
                    m_fDiveAngle = SWIM_MAX_DIVE_ANGLE_DEG * PI / 180.0f;
                m_fDiveSurfaceSpeed = 0.0f;
            }
        }
        break;
    case SWIM_BREAST:
        if (m_nSwimAnim != ANIM_SWIM_BREAST)
        {
            CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_SWIM_PED, ANIM_SWIM_BREAST, 2.0f);
            m_nSwimAnim = ANIM_SWIM_BREAST;
        }
        else
        {
            pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_SWIM_BREAST);
            if (pAnim == NULL)
                m_nSwimState = SWIM_IDLE;
            else if (pPed->IsPlayer() == true)
                pAnim->SetSpeed(pPed->GetPlayerData()->m_moveBlendRatio);
            else if (m_fControlSpeed > 0.0f && m_fControlSpeed <= 1.0f)
                pAnim->SetSpeed(m_fControlSpeed);
        }
        break;
    case SWIM_CRAWL:
        if (m_nSwimAnim != ANIM_SWIM_CRAWL)
        {
            CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_SWIM_PED, ANIM_SWIM_CRAWL, 2.0f);
            m_nSwimAnim = ANIM_SWIM_CRAWL;
        }
        else
        {
            pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_SWIM_CRAWL);
            if (pAnim == NULL)
                m_nSwimState = SWIM_IDLE;
            else if (pPed->GetPlayerData())
                pAnim->SetSpeed(CMaths::Max(1.0f, ((CPlayerPed *)pPed)->GetButtonSprintResults(SPRINT_ON_WATER)));
            else if (m_fControlSpeed > 1.0f)
                pAnim->SetSpeed(CMaths::Min(1.5f, m_fControlSpeed - 1.0f));
        }
        break;
    case SWIM_IDLE:
        if (m_nSwimAnim != ANIM_STD_IDLE_SWIM)
        {
            if ((pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_SWIM_BREAST)))
                pAnim->SetBlendDelta(-1.0f);
            if ((pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_SWIM_CRAWL)))
                pAnim->SetBlendDelta(-1.0f);
            if ((pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_SWIM_DIVE)))
                pAnim->SetBlendDelta(-4.0f);
            if ((pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_SWIM_UWATER)))
                pAnim->SetBlendDelta(-2.0f);
            if ((pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_SWIM_UWATER_IDLE)))
                pAnim->SetBlendDelta(-2.0f);
            if ((pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_SWIM_JUMP)))
                pAnim->SetBlendDelta(-4.0f);
            if ((pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_STD_CLIMB_GRAB)))
                pAnim->SetBlendDelta(-4.0f);
            m_nSwimAnim = ANIM_STD_IDLE_SWIM;
        }
        break;
    }

    if (pPed->GetPlayerData() && (pPed->GetPlayerData()->m_moveBlendRatio > 0.5f || m_nSwimState == SWIM_UNDERWATER))
        CStats::UpdateStatsWhenSwimming(m_nSwimState == SWIM_UNDERWATER, m_nSwimState == SWIM_CRAWL);
}

// The DWARF lists these TweakFloats (lines 2603-2614) with the swim tuning values; only the heights are used here so far.
static TweakFloat SWIM_IDLE_HEIGHT_BELOW_WATER = 0.55f;
static TweakFloat SWIM_BREAST_HEIGHT_BELOW_WATER = 0.4f;
static TweakFloat SWIM_CRAWL_HEIGHT_BELOW_WATER = 0.2f;

static TweakFloat SWIM_UWATER_FLOAT_UP = 0.0075f;
static TweakFloat SWIM_BUOYANCY_BOB_SPEED_LIMIT = 0.1f;
static TweakFloat SWIM_BUOYANCY_BOB_RATE = 0.02f;
static TweakFloat SWIM_IN_AIR_PRETEND_GRAB_UP_FORCE = 0.3f;
static TweakFloat SWIM_SURFACE_ROT_MULT = 0.002f;
static TweakFloat SWIM_SURFACE_ROT_CAP = 0.05f;
static TweakFloat SWIM_SURFACE_UWATER_HEIGHT = 0.65f;

void CTaskSimpleSwim::ProcessSwimmingResistance(CPed *pPed)
{
    float fTimeStep = CMaths::Max(CTimer::GetTimeStep(), 0.001f);
    CVector vecNewSpeed(0.0f, 0.0f, 0.0f);
    float fHeightBelowWater;
    CAnimBlendAssociation *pAnim;

    switch (m_nSwimState)
    {
    case SWIM_IDLE:
    case SWIM_BREAST:
    case SWIM_CRAWL:
    {
        CAnimBlendAssociation *pBreast = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_SWIM_BREAST);
        CAnimBlendAssociation *pCrawl = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_SWIM_CRAWL);
        float fIdleBlend = 1.0f;
        fHeightBelowWater = 0.0f;
        if (pBreast)
        {
            fHeightBelowWater = pBreast->GetBlendAmount() * SWIM_BREAST_HEIGHT_BELOW_WATER;
            fIdleBlend -= pBreast->GetBlendAmount();
        }
        if (pCrawl)
        {
            fHeightBelowWater += pCrawl->GetBlendAmount() * SWIM_CRAWL_HEIGHT_BELOW_WATER;
            fIdleBlend -= pCrawl->GetBlendAmount();
        }
        fHeightBelowWater += MAX(fIdleBlend, 0.0f) * SWIM_IDLE_HEIGHT_BELOW_WATER;
        vecNewSpeed += pPed->GetMatrix().GetRight() * pPed->m_extractedVelocity.x / fTimeStep;
        vecNewSpeed += pPed->GetMatrix().GetForward() * pPed->m_extractedVelocity.y / fTimeStep;
        break;
    }
    case SWIM_JUMP:
        pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_STD_CLIMB_GRAB);
        if (pAnim == NULL)
            pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_SWIM_JUMP);
        if (pAnim && pAnim->GetCurrentTime() < pAnim->GetTotalTime() &&
            (pAnim->GetBlendAmount() >= 1.0f || pAnim->GetBlendDelta() > 0.0f))
            pPed->ApplyMoveForce(0.0f, 0.0f,
                                 0.008f * SWIM_IN_AIR_PRETEND_GRAB_UP_FORCE * pPed->m_fMass * CTimer::GetTimeStep());
        return;
    case SWIM_DIVE:
        fHeightBelowWater = -1.0f;
        vecNewSpeed += pPed->GetMatrix().GetRight() * pPed->m_extractedVelocity.x / fTimeStep;
        vecNewSpeed += pPed->GetMatrix().GetForward() * pPed->m_extractedVelocity.y / fTimeStep;
        pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_SWIM_DIVE);
        if (pAnim)
            vecNewSpeed.z = pAnim->GetCurrentTime() * -0.1f / pAnim->GetTotalTime();
        break;
    case SWIM_UNDERWATER:
        fHeightBelowWater = -1.0f;
        vecNewSpeed += pPed->GetMatrix().GetRight() * pPed->m_extractedVelocity.x / fTimeStep;
        vecNewSpeed +=
            CMaths::Cos(m_fDiveAngle) * pPed->GetMatrix().GetForward() * pPed->m_extractedVelocity.y / fTimeStep;
        vecNewSpeed.z += pPed->m_extractedVelocity.y * CMaths::Sin(m_fDiveAngle) / fTimeStep;
        vecNewSpeed.z += SWIM_UWATER_FLOAT_UP;
        break;
    default:
        fHeightBelowWater = -1.0f;
        break;
    }

    pPed->m_vecMoveSpeed = vecNewSpeed;
    CVector vecNewPos = pPed->GetPosition() + pPed->m_vecMoveSpeed * CTimer::GetTimeStep();
    float fWaterZPos = 0.0f;
    if (CWaterLevel::GetWaterLevel(vecNewPos.x, vecNewPos.y, pPed->GetPosition().z, &fWaterZPos, true, NULL) == true)
    {
        if (m_nSwimState == SWIM_UNDERWATER && m_fDiveSurfaceSpeed >= 0.0f)
        {
            if (fWaterZPos < pPed->GetPosition().z + SWIM_SURFACE_UWATER_HEIGHT && m_fDiveAngle > PI / 4.0f)
            {
                m_nSwimState = SWIM_IDLE;
                m_fDiveSurfaceSpeed = 0.0f;
            }
            else if (m_fDiveAngle < 0.0f)
            {
                float fFootPos = pPed->GetPosition().z - CMaths::Sin(m_fDiveAngle);
                if (fWaterZPos < fFootPos + SWIM_SURFACE_UWATER_HEIGHT)
                {
                    m_fDiveSurfaceSpeed += CTimer::GetTimeStep() * SWIM_SURFACE_ROT_MULT;
                    if (m_fDiveSurfaceSpeed > SWIM_SURFACE_ROT_CAP)
                        m_fDiveSurfaceSpeed = SWIM_SURFACE_ROT_CAP;
                }
                else if (m_fDiveSurfaceSpeed > 0.001f)
                    m_fDiveSurfaceSpeed *= 0.95f;
                else
                    m_fDiveSurfaceSpeed = 0.0f;
                m_fDiveAngle += m_fDiveSurfaceSpeed * CTimer::GetTimeStep();
            }
            else if (fWaterZPos < pPed->GetPosition().z + SWIM_SURFACE_UWATER_HEIGHT)
            {
                if (m_fDiveSurfaceSpeed > 0.025f)
                    m_fDiveSurfaceSpeed *= 0.95f;
                if (m_fDiveSurfaceSpeed < 0.025f)
                    m_fDiveSurfaceSpeed =
                        CMaths::Min(0.025f, m_fDiveSurfaceSpeed + CTimer::GetTimeStep() * SWIM_SURFACE_ROT_MULT);
                m_fDiveAngle += m_fDiveSurfaceSpeed * CTimer::GetTimeStep();
                fHeightBelowWater = m_fDiveAngle / (PI / 4.0f) * 0.75f *
                                        (SWIM_IDLE_HEIGHT_BELOW_WATER - SWIM_CRAWL_HEIGHT_BELOW_WATER) +
                                    SWIM_CRAWL_HEIGHT_BELOW_WATER;
            }
            else if (m_fDiveSurfaceSpeed > 0.001f)
                m_fDiveSurfaceSpeed *= 0.95f;
            else
                m_fDiveSurfaceSpeed = 0.0f;
        }

        if (fHeightBelowWater > 0.0f)
        {
            fWaterZPos -= fHeightBelowWater + pPed->GetPosition().z;
            float fReqZSpeed = fWaterZPos / CTimer::GetTimeStep();
            fReqZSpeed = CMaths::Max(-SWIM_BUOYANCY_BOB_SPEED_LIMIT * CTimer::GetTimeStep(),
                                     CMaths::Min(SWIM_BUOYANCY_BOB_SPEED_LIMIT * CTimer::GetTimeStep(), fReqZSpeed));
            fReqZSpeed -= pPed->m_vecMoveSpeed.z;
            fReqZSpeed = CMaths::Max(-SWIM_BUOYANCY_BOB_RATE * CTimer::GetTimeStep(),
                                     CMaths::Min(SWIM_BUOYANCY_BOB_RATE * CTimer::GetTimeStep(), fReqZSpeed));
            pPed->m_vecMoveSpeed.z += fReqZSpeed;
        }
    }

    if (pPed->GetPosition().z < SWIM_MIN_Z)
    {
        pPed->GetPosition().z = SWIM_MIN_Z;
        pPed->m_vecMoveSpeed.z = CMaths::Max(0.0f, pPed->m_vecMoveSpeed.z);
    }
}
