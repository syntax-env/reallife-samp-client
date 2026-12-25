// TaskAttack.cpp (chunk #165): builds from src/; every function matches.
// - KillPedOnFootArmed::ControlSubTask's switch has an empty case (its label can't be told from the binaries) that
//   fixes the literal pool's order (#1122).
// - AE_DOUBLE_HIT_DELAYS_MS has two users (FightHitPed, CTaskSimpleFight::ProcessPed): with only one, clang promotes
//   the table into that function's literal pool (adr) and FightHitPed stops matching.
// - Globals are defined where the compile unit's variable DIEs put them (their .data order); the header's
//   COLMISSION* statics come first in .bss.
// - `inline` on a CreateSubTask the DWARF calls inline breaks the tail calls (COMDAT, b.w): leave it off.
#include "TaskAttack.h"
#include "../Animation/AnimBlendAssocGroup.h"
#include "../Animation/AnimBlendClumpData.h"
#include "../Animation/AnimBlendAssociation.h"
#include "../Animation/AnimManager.h"
#include "../Animation/RpAnimBlend.h"
#include "../Audio/AudioEngine.h"
#include "../Audio/PC/GameAudioEvents.h"
#include "../Audio/PC/GlobalSpeechContexts.h"
#include "../Core/General.h"
#include "../Core/localisation.h"
#include "../Core/player.h"
#include "../Core/Wanted.h"
#include "../Renderer/specialfx.h"
#include "../Core/Timer.h"
#include "../Event/EventGroup.h"
#include "../Event/Events.h"
#include "../ModelInfo/ModelInfo.h"
#include "../Peds/Ped.h"
#include "../Peds/PedGroup.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/PlayerPed.h"
#include "../Ragdoll/IKChain.h"
#include "../RwStuff/handy.h"
#include "../Vehicles/Vehicle.h"
#include "../Weapons/Weapon.h"
#include "../Weapons/WeaponInfo.h"
#include "TaskAnims.h"
#include "TaskBasic.h"
#include "TaskCar.h"
#include "TaskGoTo.h"
#include "TaskJumpFall.h"
#include "TaskManager.h"
#include "TaskSeekEntity.h"
#include "../Core/Stats.h"
#include "../Collision/ColModel.h"
#include "../Renderer/Streaming.h"
#include "../Effects/fx.h"
#include "../Objects/Object.h"
#include "../Objects/ObjectData.h"
#include "../Peds/PedGeometryAnalyser.h"
#include "../Core/Crime.h"
#include "../../RWMBR/SDK/plugin/hanim/rphanim.h"
#include "../Core/Pad.h"
#include "../Core/Haptics.h"
#include "../FrontEnd/HID.h"
#include "../Renderer/glass.h"
#include "../Collision/Collision.h"
#include "../ModelInfo/PedModelInfo.h"
#include "TaskSecondary.h"
#include "TaskGangs.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "TaskCarUtils.h"
#include "../Renderer/zonecull.h"
#include "../Peds/copped.h"
#include "../Peds/PedType.h"
#include "../Core/World.h"
#include "../Vehicles/Bike.h"
#include "../Core/Game.h"
#include "../Core/LoadMonitor.h"
#include "cover.h"
#include "../Core/Camera.h"
#include "../Control/gamelogic.h"

// names ours, not the original's (unconfirmed)
#define FIGHT_IDLE_PERIOD_MAX 60000  // CTaskSimpleFight's idle period is capped at a minute
#define FIGHT_HIT_NOISE_RANGE 55.0f  // the quiet sound event a melee hit makes
#define FIGHT_SWING_NOISE_RANGE 40.0f  // and the player's missed swing
#define MELEE_BLOOD_COUNT_WEAPON 16  // blood particles from a hit with a weapon combo
#define MELEE_BLOOD_COUNT_UNARMED 8  // and from the other combos
#define CHAINSAW_SPARK_COUNT 32  // sparks from a chainsaw hitting a car
#define FIGHT_MAX_CLOSE_OBJECTS 16  // objects the player's strike looks for
#define FIGHT_CLOSE_OBJECT_RANGE 5.0f
#define THROW_BUTTON_HOLD_MAX_MS 533  // how long holding the throw button counts
#define LAST_SEEN_POS_NONE_Z (-9999.9f)  // CTaskComplexKillPedOnFootStealth hasn't seen its target
#define STEALTH_TARGET_LOST_TIMEOUT_MS 5000

static const UInt32 AE_DOUBLE_HIT_DELAYS_MS[3] = {300, 400, 500};

tMeleeComboSet CTaskSimpleFight::m_aComboData[MCOMBO_NUM - MCOMBO_UNARMED_1];
CVector CTaskSimpleFight::m_aHitOffset[MHIT_LEVEL_NUM];
CColModel CTaskSimpleFight::m_sStrikeColModel;
CCollisionData CTaskSimpleFight::m_sStrikeColData;
CColSphere CTaskSimpleFight::m_sStrikeSpheres[1];

CTaskSimpleFight::CTaskSimpleFight(CEntity *pTargetEntity, int nCommand, uint32 nIdlePeriod)
    : CTaskSimple(),
      m_bIsFinished(false),
      m_bIsInControl(true),
      m_bAnimsReferenced(false),
      m_nRequiredAnimGroup(ANIM_MELEE_UNARMED_1),
      m_nIdleCounter(0),
      m_nContinueStrike(0),
      m_nChainCounter(0),
      m_pTargetEntity(pTargetEntity),
      m_pAnim(NULL),
      m_pIdleAnim(NULL),
      m_nComboSet(-1),
      m_nCurrentMove(-1),
      m_nNextCommand(nCommand),
      m_nLastCommand(MCOMMAND_IDLE)
{
    if (m_pTargetEntity)
        REGREF(m_pTargetEntity, &m_pTargetEntity);
    m_nIdlePeriod = nIdlePeriod < FIGHT_IDLE_PERIOD_MAX ? nIdlePeriod : FIGHT_IDLE_PERIOD_MAX;
}

CTaskSimpleFight::~CTaskSimpleFight()
{
    TIDYREF(m_pTargetEntity, &m_pTargetEntity);
    if (m_pAnim)
        m_pAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
    if (m_pIdleAnim)
        m_pIdleAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
    if (m_bAnimsReferenced && m_nRequiredAnimGroup != ANIM_MELEE_UNARMED_1)
    {
        CAnimBlock *pAnimBlock = CAnimManager::GetAnimBlendAssoc(m_nRequiredAnimGroup)->GetAnimBlock();
        int32 blockIndex = pAnimBlock - CAnimManager::ms_aAnimBlocks;
        CAnimManager::RemoveAnimBlockRef(blockIndex);
        m_bAnimsReferenced = false;
    }
}

bool CTaskSimpleFight::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    if (iPriority == ABORT_PRIORITY_URGENT || iPriority == ABORT_PRIORITY_IMMEDIATE)
    {
        if (pEvent && (pEvent->GetEventPriority() < E_PRIORITY_INTERIOR_LEAVE ||
                       pEvent->GetEventPriority() == E_PRIORITY_PED_COLLISION_WITH_PED))
            return false;
        if (m_pAnim)
        {
            if (iPriority == ABORT_PRIORITY_IMMEDIATE)
                m_pAnim->SetBlendDelta(-1000.0f);
            m_pAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
            m_pAnim = NULL;
        }
        if (m_pIdleAnim)
        {
            m_pIdleAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
            if (m_pIdleAnim->GetBlendAmount() > 0.0f && m_pIdleAnim->GetBlendDelta() >= 0.0f)
            {
                if (iPriority == ABORT_PRIORITY_IMMEDIATE)
                    CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, pPed->m_motionAnimGroup, ANIM_STD_IDLE,
                                                 1000.0f);
                else
                    CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, pPed->m_motionAnimGroup, ANIM_STD_IDLE,
                                                 16.0f);
            }
            m_pIdleAnim = NULL;
        }
        if (pPed && pPed->IsPlayer())
        {
            pPed->GetPlayerData()->m_vecFightMovement = CVector2D(0.0f, 0.0f);
            SetPlayerMoveAnim((CPlayerPed *)pPed);
        }
        m_bIsFinished = true;
        return true;
    }
    m_nNextCommand = MCOMMAND_END_SLOW;
    return false;
}

// The m_pAnim == NULL arm comes first (its calls are on lines 329-345, FightStrike's on 439: that sets the unit's
// function order).
bool CTaskSimpleFight::ProcessPed(CPed *pPed)
{
    if (m_bIsFinished)
    {
        if (m_pIdleAnim)
        {
            m_pIdleAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
            if (m_pIdleAnim->GetBlendAmount() > 0.0f && m_pIdleAnim->GetBlendDelta() >= 0.0f)
                CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, pPed->m_motionAnimGroup, ANIM_STD_IDLE,
                                             8.0f);
            m_pIdleAnim = NULL;
        }
        return true;
    }

    if (m_nComboSet == MCOMBO_IDLE || !m_bIsInControl)
        m_nIdleCounter += CTimer::GetTimeElapsedInMilliseconds();
    else
        m_nIdleCounter = 0;

    if (!m_bIsInControl &&
        (m_nNextCommand < MCOMMAND_END_SLOW || (m_pAnim && m_pAnim->GetAnimId() == ANIM_STD_FIGHT_2IDLE)))
        return false;

    if (m_pIdleAnim == NULL && (m_nLastCommand == MCOMMAND_END_SLOW || m_nLastCommand == MCOMMAND_END_QUICK ||
                                m_nLastCommand == MCOMMAND_END_RUNAWAY || m_nLastCommand == MCOMMAND_END_SPRINTAWAY))
    {
        m_bIsFinished = true;
    }
    else if (m_pIdleAnim == NULL && m_pAnim == NULL && (pPed->GetMoveState() < PEDMOVE_JOG || !pPed->IsPlayer()))
    {
        m_nComboSet = GetAvailableComboSet(pPed, MCOMMAND_IDLE);
        m_pIdleAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject,
                                                   m_aComboData[m_nComboSet - MCOMBO_UNARMED_1].nAnimGroup,
                                                   ANIM_MELEE_IDLE, 4.0f);
        m_pIdleAnim->SetDeleteCallback(FinishMeleeAnimCB, this);
        pPed->SetMoveState(PEDMOVE_STILL);
        pPed->m_eMoveStateAnim = PEDMOVE_STILL;
        m_nComboSet = MCOMBO_IDLE;
        m_nLastCommand = MCOMMAND_IDLE;
    }

    if (m_nRequiredAnimGroup != ANIM_MELEE_UNARMED_1 && !m_bAnimsReferenced)
        GetAvailableComboSet(pPed, -1);

    if (m_pAnim == NULL)
    {
        if (pPed->IsPlayer() && m_nIdleCounter > m_nIdlePeriod && m_nNextCommand == MCOMMAND_IDLE &&
            m_nComboSet == MCOMBO_IDLE)
            m_nNextCommand = MCOMMAND_END_SLOW;

        if ((m_nNextCommand != MCOMMAND_IDLE || m_nComboSet != MCOMBO_IDLE) && m_nLastCommand != MCOMMAND_END_RUNAWAY)
        {
            m_nComboSet = GetAvailableComboSet(pPed, m_nNextCommand);
            if (pPed->IsPlayer())
            {
                if (m_nNextCommand >= MCOMMAND_MOVE_FWD && m_nNextCommand <= MCOMMAND_MOVE_RIGHT)
                    SetPlayerMoveAnim((CPlayerPed *)pPed);
                else
                    StartAnim(pPed, ChooseAttackPlayer(pPed));
            }
            else
                StartAnim(pPed, ChooseAttackAI(pPed));
        }
    }
    else
    {
        if (pPed->GetWeapon()->GetWeaponType() == WEAPONTYPE_CHAINSAW)
            pPed->m_PedWeaponAudioEntity.AddAudioEvent(AUDIO_EVENT_WEAPON_CHAINSAW_ACTIVE);
        if (pPed == FindPlayerPed(-1) && pPed->GetWeapon()->GetWeaponType() == WEAPONTYPE_CHAINSAW)
            CHaptics::StartContinuousEffect(2, HAPTIC_EFFECT_CHAINSAW);

        if (m_nComboSet <= MCOMBO_END)
        {
            static float SHUFFLE_SIDE_END_TIME = 0.4f;
            if ((m_nLastCommand == MCOMMAND_SHUFFLE_LEFT || m_nLastCommand == MCOMMAND_SHUFFLE_RIGHT) &&
                m_pAnim->GetCurrentTime() / m_pAnim->GetTotalTime() > SHUFFLE_SIDE_END_TIME &&
                m_pAnim->GetBlendDelta() > -4.0f)
                m_pAnim->SetBlendDelta(-4.0f);
            else if (m_nLastCommand == MCOMMAND_MOVE_FWD)
            {
                if (m_nNextCommand == MCOMMAND_MOVE_FWD)
                    m_nNextCommand = MCOMMAND_IDLE;
                else if (m_pAnim->GetBlendDelta() > -4.0f)
                    m_pAnim->SetBlendDelta(-4.0f);
            }
        }
        else if (m_nLastCommand == MCOMMAND_BLOCK)
        {
            tMeleeComboSet &currentCombo = m_aComboData[m_nComboSet - MCOMBO_UNARMED_1];
            if (m_nNextCommand == MCOMMAND_BLOCK && m_pAnim->IsFlagSet(ABA_FLAG_ISPLAYING))
            {
                if ((m_pAnim->GetCurrentTime() < currentCombo.aBlockLoopStart &&
                     m_pAnim->GetCurrentTime() + m_pAnim->GetTimeStep() >= currentCombo.aBlockLoopStart) ||
                    (m_pAnim->GetCurrentTime() < currentCombo.aBlockLoopEnd &&
                     m_pAnim->GetCurrentTime() + m_pAnim->GetTimeStep() >= currentCombo.aBlockLoopEnd))
                {
                    m_pAnim->ClearFlag(ABA_FLAG_ISPLAYING);
                    m_pAnim->SetCurrentTime(currentCombo.aBlockLoopStart);
                }
            }
            else if (m_nNextCommand != MCOMMAND_BLOCK)
            {
                if (!m_pAnim->IsFlagSet(ABA_FLAG_ISPLAYING))
                {
                    if (m_pAnim->GetBlendAmount() > 0.0f && m_pAnim->GetBlendDelta() >= 0.0f)
                        m_pAnim->SetBlendDelta(-4.0f);
                }

                if (m_nNextCommand >= MCOMMAND_ATTACK_1)
                {
                    m_pAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
                    m_pAnim = NULL;
                }
            }

            if (m_nNextCommand == MCOMMAND_BLOCK)
                m_nNextCommand = MCOMMAND_IDLE;
        }
        else if (m_pAnim->GetBlendAmount() > 0.9f && m_pAnim->GetBlendDelta() >= 0.0f)
        {
            tMeleeComboSet &currentCombo = m_aComboData[m_nComboSet - MCOMBO_UNARMED_1];
            if (m_pAnim->GetCurrentTime() > currentCombo.aFireTime[m_nCurrentMove] &&
                m_pAnim->GetCurrentTime() - m_pAnim->GetTimeStep() < currentCombo.aFireTime[m_nCurrentMove])
            {
                pPed->m_PedAudioEntity.AddAudioEvent(AUDIO_EVENT_PED_SWING, 0.0f, 1.0f, NULL, 0,
                                                     currentCombo.aHitSound[m_nCurrentMove], 0);
                if (m_nComboSet == MCOMBO_UNARMED_2 && m_nCurrentMove >= MATTACK_1 && m_nCurrentMove <= MATTACK_3)
                    pPed->m_PedAudioEntity.AddAudioEvent(AUDIO_EVENT_PED_SWING, 0.0f, 1.0f, NULL, 0,
                                                         currentCombo.aHitSound[m_nCurrentMove],
                                                         AE_DOUBLE_HIT_DELAYS_MS[m_nCurrentMove]);

                if (m_nNextCommand >= MCOMMAND_ATTACK_1 && m_nNextCommand <= MCOMMAND_ATTACK_4)
                    m_nNextCommand = MCOMMAND_IDLE;

                // MHIT_LEVEL_NUM: a move that doesn't strike
                if (currentCombo.aHitLevel[m_nCurrentMove] != MHIT_LEVEL_NUM)
                {
                    CVector vec = pPed->GetMatrix() * m_aHitOffset[currentCombo.aHitLevel[m_nCurrentMove]];
                    if (m_nCurrentMove == MATTACK_MOVING)
                        vec += pPed->m_vecMoveSpeed * CTimer::GetTimeStep();
                    FightStrike(pPed, vec);
                }
            }
            else if (m_pAnim->GetCurrentTime() >= currentCombo.aComboTime[m_nCurrentMove] &&
                     m_nNextCommand >= MCOMMAND_ATTACK_1 && m_nNextCommand <= MCOMMAND_ATTACK_4)
            {
                if (m_nCurrentMove == MATTACK_1 || m_nCurrentMove == MATTACK_2)
                {
#ifdef SAMP_BUILD
                    m_nNextCommand = MCOMMAND_IDLE;
#endif
                    m_nComboSet = GetAvailableComboSet(pPed, m_nNextCommand);
                    if (pPed->IsPlayer())
                        StartAnim(pPed, ChooseAttackPlayer(pPed));
                    else
                        StartAnim(pPed, m_nCurrentMove + 1);
                }
                else if (m_nCurrentMove == MATTACK_GROUND)
                {
                    if (pPed->IsPlayer() && ChooseAttackPlayer(pPed) == MATTACK_GROUND)
                        StartAnim(pPed, MATTACK_GROUND);
                }
                else if (m_nCurrentMove == MATTACK_MOVING)
                {
                    // The original compares the m_nComboSet loaded at line 361 (still in r0 here) with 12, and line
                    // 463's columns fit `m_nComboSet==MCOMBO_CHAINSAW` exactly: that use is what keeps m_nComboSet
                    // live through the attack path and gives it its register first
                    if (m_nComboSet == MCOMBO_CHAINSAW && pPed->IsPlayer())
                        m_pAnim->SetCurrentTime(currentCombo.aFireTime[m_nCurrentMove] - 0.01f);
                    else
                    {
#ifdef SAMP_BUILD
                        // Prevent Katana/melee moving-attack (sword_part) from restarting StartAnim every frame
                        // when spamming LMB at high FPS: only chain into a different move or after 85% completion.
                        int16 nNextMove = pPed->IsPlayer() ? ChooseAttackPlayer(pPed) : (m_nCurrentMove + 1);
                        if (nNextMove == MATTACK_MOVING &&
                            m_pAnim->GetCurrentTime() < m_pAnim->GetTotalTime() * 0.85f)
                        {
                            m_nNextCommand = MCOMMAND_IDLE;
                        }
                        else
                        {
                            m_nComboSet = GetAvailableComboSet(pPed, m_nNextCommand);
                            m_nNextCommand = MCOMMAND_IDLE;
                            StartAnim(pPed, nNextMove);
                        }
#else
                        m_nComboSet = GetAvailableComboSet(pPed, m_nNextCommand);
                        if (pPed->IsPlayer())
                            StartAnim(pPed, ChooseAttackPlayer(pPed));
                        else
                            StartAnim(pPed, m_nCurrentMove + 1);
#endif
                    }
                }
            }
        }
    }

    if (m_pTargetEntity)
    {
        CVector vecDir = m_pTargetEntity->GetPosition() - pPed->GetPosition();
        pPed->m_fDesiredHeading = CMaths::ATan2(-vecDir.x, vecDir.y);
    }
    else if (pPed->IsPlayer() && CHID::GetInputType() == HID_INPUT_TYPE_KEYBOARD &&
             ((CPlayerPed *)pPed)->GetPadFromPlayer()->GetTarget(false) == true)
    {
        CVector vecCamFwd = TheCamera.Cams[0].Front;
        pPed->m_fDesiredHeading = CMaths::ATan2(-vecCamFwd.x, vecCamFwd.y);
    }

    m_bIsInControl = false;
    return false;
}

bool CTaskSimpleFight::ControlFight(CEntity *pTargetEntity, int8 nCommand)
{
    m_bIsInControl = true;
    if (m_pTargetEntity != pTargetEntity)
    {
        TIDYREF(m_pTargetEntity, &m_pTargetEntity);
        m_pTargetEntity = pTargetEntity;
        if (m_pTargetEntity)
            REGREF(m_pTargetEntity, &m_pTargetEntity);
    }
    if (m_nNextCommand < nCommand)
        m_nNextCommand = nCommand;
    return true;
}

float CTaskSimpleFight::GetRange() const
{
    return GetAttackRange();
}

// The line table fits an `if` chain, not a switch: line 542's `||` at column 37, line 543's load at 7 (`if(` at depth
// 3), 547 an `else if(` with `nAttackCombo==MCOMBO_KNIFE &&` at 38, 552 an `else if(` at depth 2 whose last term
// (column 11) is the move test. SimplifyCFG builds the switch on the i8 value, so LVI threads the KNIFE edge past
// line 543's first term into 547's range test (the tbb's separate KNIFE entry).
bool CTaskSimpleFight::BeHitWhileBlocking(CPed *pPed, CPed *pAttacker, int8 nAttackCombo, int8 nAttackMove)
{
    if (m_nLastCommand == MCOMMAND_BLOCK && m_pAnim && !m_pAnim->IsFlagSet(ABA_FLAG_ISPLAYING) &&
        m_pAnim->GetCurrentTime() < m_pAnim->GetTotalTime())
    {
        bool bBreakBlock = false;
        if (DotProduct(pAttacker->GetPosition() - pPed->GetPosition(), pPed->m_pMat->GetForward()) < 0.3f)
            bBreakBlock = true;
        if (nAttackCombo == MCOMBO_BBALLBAT || nAttackCombo == MCOMBO_KNIFE || nAttackCombo == MCOMBO_GOLFCLUB ||
            nAttackCombo == MCOMBO_SWORD || nAttackCombo == MCOMBO_CHAINSAW)
        {
            if (nAttackCombo != MCOMBO_KNIFE &&
                (m_nComboSet == MCOMBO_KNIFE || m_nComboSet < MCOMBO_BBALLBAT || m_nComboSet > MCOMBO_CHAINSAW))
                bBreakBlock = true;
            else if (nAttackCombo == MCOMBO_KNIFE && (m_nComboSet < MCOMBO_BBALLBAT || m_nComboSet > MCOMBO_CHAINSAW))
                bBreakBlock = true;
        }
        else if (nAttackCombo == MCOMBO_UNARMED_4 && nAttackMove == MATTACK_2)
            bBreakBlock = true;
        if (!bBreakBlock)
        {
            m_pAnim->SetFlag(ABA_FLAG_ISPLAYING);
            return true;
        }
    }
    return false;
}

float CTaskSimpleFight::GetStrikeDamage(CPed *pPed)
{
    float fStrikeDamage = m_aComboData[m_nComboSet - MCOMBO_UNARMED_1].aDamage[m_nCurrentMove];
    if (pPed->IsPlayer())
    {
        if (pPed->GetPlayerData()->m_bAdrenaline)
            fStrikeDamage = 50.0f;
        else
            fStrikeDamage *= CStats::GetFatAndMuscleModifier(STAT_MODIFIER_FIGHT_DAMAGE);
    }
    else
    {
        switch (pPed->GetWeapon()->GetWeaponType())
        {
        case WEAPONTYPE_BRASSKNUCKLE:
            fStrikeDamage *= 1.5f;
            break;
        case WEAPONTYPE_UNARMED:
            fStrikeDamage *= pPed->m_pPedStats->m_fAttackMult;
            break;
        }
    }
    return fStrikeDamage;
}

void CTaskSimpleFight::StartAnim(CPed *pPed, int nNewMove)
{
    if (nNewMove < 0)
    {
        m_nNextCommand = MCOMMAND_IDLE;
        return;
    }

    if (m_pAnim)
    {
        m_pAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
        m_pAnim = NULL;
    }

    switch (m_nNextCommand)
    {
    case MCOMMAND_ATTACK_1:
    case MCOMMAND_ATTACK_2:
    case MCOMMAND_ATTACK_3:
    case MCOMMAND_ATTACK_4:
        m_nCurrentMove = nNewMove;
        m_nContinueStrike = 1;
        m_pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject,
                                               m_aComboData[m_nComboSet - MCOMBO_UNARMED_1].nAnimGroup,
                                               (AnimationId)(ANIM_MELEE_ATTACK_1 + m_nCurrentMove), 8.0f);
#ifdef SAMP_BUILD
        if (m_pAnim && m_nCurrentMove != MATTACK_GROUND && m_pAnim->GetCurrentTime() > 0.05f)
            m_pAnim->Start(0.0f);
#endif
        m_pAnim->SetFinishCallback(FinishMeleeAnimCB, this);
        if (m_nCurrentMove == MATTACK_GROUND && m_pAnim->GetCurrentTime() != 0.0f)
            m_pAnim->SetCurrentTime(m_aComboData[m_nComboSet - MCOMBO_UNARMED_1].aGroundLoopStart);
        if (pPed->GetPlayerData())
        {
            m_pAnim->SetSpeed(CStats::GetFatAndMuscleModifier(STAT_MODIFIER_FIGHT_SPEED));
            if (m_nCurrentMove <= MATTACK_GROUND)
                pPed->SetMoveState(PEDMOVE_STILL);
        }
        break;
    case MCOMMAND_IDLE:
        m_nComboSet = MCOMBO_IDLE;
        m_nCurrentMove = 0;
        m_nContinueStrike = 0;
        if (pPed->GetMoveState() < PEDMOVE_WALK || !pPed->IsPlayer())
        {
            m_nComboSet = GetAvailableComboSet(pPed, MCOMMAND_IDLE);
            if (m_pIdleAnim == NULL)
            {
                m_pIdleAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject,
                                                           m_aComboData[m_nComboSet - MCOMBO_UNARMED_1].nAnimGroup,
                                                           ANIM_MELEE_IDLE, 8.0f);
                m_pIdleAnim->SetDeleteCallback(FinishMeleeAnimCB, this);
            }
            else if (m_pIdleAnim->GetBlendAmount() < 1.0f && m_pIdleAnim->GetBlendDelta() <= 0.0f)
            {
                m_pIdleAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject,
                                                           m_aComboData[m_nComboSet - MCOMBO_UNARMED_1].nAnimGroup,
                                                           ANIM_MELEE_IDLE, 8.0f);
            }
            if (pPed->IsPlayer())
            {
                pPed->GetPlayerData()->m_vecFightMovement = CVector2D(0.0f, 0.0f);
                SetPlayerMoveAnim((CPlayerPed *)pPed);
            }
            m_nComboSet = MCOMBO_IDLE;
        }
        else
            m_bIsFinished = true;
        break;
    case MCOMMAND_MOVE_FWD:
    case MCOMMAND_MOVE_LEFT:
    case MCOMMAND_MOVE_BACK:
    case MCOMMAND_MOVE_RIGHT:
    case MCOMMAND_SHUFFLE_FWD:
    case MCOMMAND_SHUFFLE_LEFT:
    case MCOMMAND_SHUFFLE_BACK:
    case MCOMMAND_SHUFFLE_RIGHT:
        if (!pPed->IsPlayer())
        {
            m_nContinueStrike = 0;
            m_nComboSet = MCOMBO_MOVE;
            // m_nCurrentMove indexes the step anims here: 0 forward, 1 left, 2 back, 3 right (ANIM_STD_MELEE_FWD + n).
            // A right shuffle gets 2, the back step (original bug, probably: right would be 3)
            if (m_nNextCommand == MCOMMAND_SHUFFLE_FWD)
            {
                m_nCurrentMove = 0;
                m_pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED,
                                                       ANIM_STD_FIGHT_SHUFFLE_F, 8.0f);
            }
            else if (m_nNextCommand == MCOMMAND_SHUFFLE_BACK)
            {
                m_nCurrentMove = 2;
                m_pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED,
                                                       ANIM_STD_FIGHT_SHUFFLE_B, 8.0f);
            }
            else
            {
                if (m_nNextCommand == MCOMMAND_SHUFFLE_LEFT)
                    m_nCurrentMove = 1;
                else if (m_nNextCommand == MCOMMAND_SHUFFLE_RIGHT)
                    m_nCurrentMove = 2;
                else
                    m_nCurrentMove = m_nNextCommand - MCOMMAND_MOVE_FWD;
                m_pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED,
                                                       (AnimationId)(ANIM_STD_MELEE_FWD + m_nCurrentMove), 8.0f);
            }
            if (m_nNextCommand == MCOMMAND_MOVE_FWD)
            {
                m_pAnim->SetDeleteCallback(FinishMeleeAnimCB, this);
                m_pAnim->SetFlag(ABA_FLAG_ISBLENDAUTOREMOVE);
            }
            else
            {
                m_pAnim->ClearFlag(ABA_FLAG_ISLOOPED);
                m_pAnim->ClearFlag(ABA_FLAG_ISSYNCRONISED);
                m_pAnim->SetFlag(ABA_FLAG_ISFINISHAUTOREMOVE);
                m_pAnim->SetFinishCallback(FinishMeleeAnimCB, this);
            }
        }
        break;
    case MCOMMAND_BLOCK:
        m_nCurrentMove = 0;
        m_nContinueStrike = 0;
        if (!(m_aComboData[m_nComboSet - MCOMBO_UNARMED_1].nFlags & MCOMBO_FLAG_BLOCK))
            m_nComboSet = MCOMBO_UNARMED_1;
        m_pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject,
                                               m_aComboData[m_nComboSet - MCOMBO_UNARMED_1].nAnimGroup,
                                               ANIM_MELEE_BLOCK, 8.0f);
        m_pAnim->SetFinishCallback(FinishMeleeAnimCB, this);
        break;
    case MCOMMAND_END_SLOW:
    case MCOMMAND_END_QUICK:
    case MCOMMAND_END_RUNAWAY:
    case MCOMMAND_END_SPRINTAWAY:
    case MCOMMAND_END_DUCK:
    {
        int8 nStoredCommand = m_nNextCommand;
        if (pPed->GetPlayerData())
        {
            pPed->GetPlayerData()->m_vecFightMovement = CVector2D(0.0f, 0.0f);
            SetPlayerMoveAnim((CPlayerPed *)pPed);
            if (nStoredCommand == MCOMMAND_END_SPRINTAWAY)
                pPed->GetPlayerData()->m_moveBlendRatio = 2.0f;
            else if (nStoredCommand == MCOMMAND_END_RUNAWAY)
                pPed->GetPlayerData()->m_moveBlendRatio = 1.0f;
        }
        else
        {
            if (nStoredCommand == MCOMMAND_END_SPRINTAWAY)
                pPed->SetMoveState(PEDMOVE_RUN);
            else if (nStoredCommand == MCOMMAND_END_RUNAWAY)
                pPed->SetMoveState(PEDMOVE_WALK);
            else
                pPed->SetMoveState(PEDMOVE_STILL);
            pPed->m_eMoveStateAnim = pPed->GetMoveState();
        }
        if (nStoredCommand == MCOMMAND_END_SPRINTAWAY)
            CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, pPed->m_motionAnimGroup, ANIM_STD_RUN, 8.0f);
        else if (nStoredCommand == MCOMMAND_END_RUNAWAY)
            CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, pPed->m_motionAnimGroup, ANIM_STD_WALK, 8.0f);
        else if (nStoredCommand == MCOMMAND_END_QUICK)
            CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, pPed->m_motionAnimGroup, ANIM_STD_IDLE, 4.0f);
        else if (nStoredCommand == MCOMMAND_END_DUCK && pPed->m_nPedFlags.bIsDucking &&
                 pPed->GetPedIntelligence()->GetTaskDuck(true))
            CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_WEAPON_CROUCH, 4.0f);
        else
            CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, pPed->m_motionAnimGroup, ANIM_STD_IDLE, 2.0f);
        if (m_pIdleAnim)
            m_pIdleAnim->ClearFlag(ABA_FLAG_ISPLAYING);
        else
            m_bIsFinished = true;
        m_nNextCommand = MCOMMAND_END_RUNAWAY;
        break;
    }
    }
    m_nLastCommand = m_nNextCommand;
    m_nNextCommand = MCOMMAND_IDLE;
}

// Line 824's inner test is `nNextCommand == MCOMMAND_BLOCK || nNextCommand == MCOMMAND_IDLE` (BLOCK first): in the
// other order (mechanism not traced) the not-IDLE/BLOCK edge isn't jump-threaded past line
// 827's IDLE test (an ite, 4 bytes long)
int8 CTaskSimpleFight::GetAvailableComboSet(CPed *pPed, int8 nNextCommand)
{
    int32 blockIndex;
    CAnimBlock *pAnimBlock;
    if (nNextCommand < MCOMMAND_IDLE)
    {
        if (m_nRequiredAnimGroup != ANIM_MELEE_UNARMED_1 && !m_bAnimsReferenced)
        {
            pAnimBlock = CAnimManager::GetAnimBlendAssoc(m_nRequiredAnimGroup)->GetAnimBlock();
            if (pAnimBlock == NULL)
                pAnimBlock = CAnimManager::GetAnimationBlock(CAnimManager::GetAnimBlockName(m_nRequiredAnimGroup));
            blockIndex = pAnimBlock - CAnimManager::ms_aAnimBlocks;
            if (pAnimBlock->m_loaded)
            {
                CAnimManager::AddAnimBlockRef(blockIndex);
                m_bAnimsReferenced = true;
            }
        }
        return MCOMBO_IDLE;
    }
    if (nNextCommand != MCOMMAND_IDLE && nNextCommand != MCOMMAND_BLOCK &&
        (nNextCommand < MCOMMAND_ATTACK_1 || nNextCommand > MCOMMAND_ATTACK_4))
        return MCOMBO_IDLE;

    CWeaponInfo *pWeaponInfo = CWeaponInfo::GetWeaponInfo(pPed->GetWeapon()->GetWeaponType(), WEAPONSKILL_STD);
    int8 nComboSet = pWeaponInfo->GetMeleeCombo();
    if (nNextCommand == MCOMMAND_ATTACK_2)
        nComboSet = pPed->m_nExtraMeleeCombo;
    if (nNextCommand != MCOMMAND_ATTACK_2 && nComboSet == MCOMBO_UNARMED_1 &&
        (nNextCommand == MCOMMAND_BLOCK || nNextCommand == MCOMMAND_IDLE))
        nComboSet = pPed->m_nExtraMeleeCombo;
    if (nNextCommand == MCOMMAND_IDLE && !(m_aComboData[nComboSet - MCOMBO_UNARMED_1].nFlags & MCOMBO_FLAG_IDLE))
        return MCOMBO_UNARMED_1;
    if (m_aComboData[nComboSet - MCOMBO_UNARMED_1].nAnimGroup != ANIM_MELEE_UNARMED_1)
    {
        if (m_aComboData[nComboSet - MCOMBO_UNARMED_1].nAnimGroup != m_nRequiredAnimGroup)
        {
            if (m_bAnimsReferenced)
            {
                CAnimManager::RemoveAnimBlockRef(CAnimManager::GetAnimBlendAssoc(m_nRequiredAnimGroup)->GetAnimBlock() -
                                                 CAnimManager::ms_aAnimBlocks);
                m_bAnimsReferenced = false;
            }
            m_nRequiredAnimGroup = m_aComboData[nComboSet - MCOMBO_UNARMED_1].nAnimGroup;
        }
        else if (m_bAnimsReferenced)
            return nComboSet;
        pAnimBlock = CAnimManager::GetAnimBlendAssoc(m_nRequiredAnimGroup)->GetAnimBlock();
        if (pAnimBlock == NULL)
            pAnimBlock = CAnimManager::GetAnimationBlock(CAnimManager::GetAnimBlockName(m_nRequiredAnimGroup));
        blockIndex = pAnimBlock - CAnimManager::ms_aAnimBlocks;
        if (pAnimBlock->m_loaded)
        {
            CAnimManager::AddAnimBlockRef(blockIndex);
            m_bAnimsReferenced = true;
        }
        else
        {
            CStreaming::RequestAnimations(blockIndex, STREAMING_KEEP_IN_MEMORY);
            if (m_nNextCommand >= MCOMMAND_ATTACK_1 && m_nNextCommand <= MCOMMAND_ATTACK_4)
                m_nNextCommand = MCOMMAND_ATTACK_1;
            nComboSet = MCOMBO_UNARMED_1;
        }
    }
    return nComboSet;
}

void CTaskSimpleFight::SetPlayerMoveAnim(CPlayerPed *pPlayerPed)
{
    CAnimBlendAssociation *pAnimFwd =
        RpAnimBlendClumpGetAssociation((RpClump *)pPlayerPed->m_pRwObject, ANIM_STD_MELEE_FWD);
    CAnimBlendAssociation *pAnimLeft =
        RpAnimBlendClumpGetAssociation((RpClump *)pPlayerPed->m_pRwObject, ANIM_STD_MELEE_LEFT);
    CAnimBlendAssociation *pAnimBack =
        RpAnimBlendClumpGetAssociation((RpClump *)pPlayerPed->m_pRwObject, ANIM_STD_MELEE_BACK);
    CAnimBlendAssociation *pAnimRight =
        RpAnimBlendClumpGetAssociation((RpClump *)pPlayerPed->m_pRwObject, ANIM_STD_MELEE_RIGHT);
    if ((m_nNextCommand == MCOMMAND_IDLE && m_nComboSet == MCOMBO_IDLE) ||
        pPlayerPed->GetPlayerData()->m_vecFightMovement.Magnitude() < 0.1f)
    {
        if (pAnimFwd)
            pAnimFwd->SetBlendDelta(-8.0f);
        if (pAnimLeft)
            pAnimLeft->SetBlendDelta(-8.0f);
        if (pAnimBack)
            pAnimBack->SetBlendDelta(-8.0f);
        if (pAnimRight)
            pAnimRight->SetBlendDelta(-8.0f);
        m_nComboSet = MCOMBO_IDLE;
        m_nLastCommand = m_nNextCommand = MCOMMAND_IDLE;
        return;
    }
    float fBlendLength = CMaths::Abs(pPlayerPed->GetPlayerData()->m_vecFightMovement.x) +
                         CMaths::Abs(pPlayerPed->GetPlayerData()->m_vecFightMovement.y);
    float fBlendX = pPlayerPed->GetPlayerData()->m_vecFightMovement.x / fBlendLength;
    float fBlendY = pPlayerPed->GetPlayerData()->m_vecFightMovement.y / fBlendLength;
    if (fBlendX > 0.0f)
    {
        if (pAnimLeft)
            pAnimLeft->SetBlendAmount(0.0f);
        if (pAnimRight == NULL)
            pAnimRight =
                CAnimManager::AddAnimation((RpClump *)pPlayerPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_MELEE_RIGHT);
        pAnimRight->SetBlendAmount(fBlendX);
    }
    else if (fBlendX < 0.0f)
    {
        if (pAnimRight)
            pAnimRight->SetBlendAmount(0.0f);
        if (pAnimLeft == NULL)
            pAnimLeft =
                CAnimManager::AddAnimation((RpClump *)pPlayerPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_MELEE_LEFT);
        pAnimLeft->SetBlendAmount(-fBlendX);
    }
    if (fBlendY < 0.0f)
    {
        if (pAnimBack)
            pAnimBack->SetBlendAmount(0.0f);
        if (pAnimFwd == NULL)
            pAnimFwd = CAnimManager::AddAnimation((RpClump *)pPlayerPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_MELEE_FWD);
        pAnimFwd->SetBlendAmount(-fBlendY);
    }
    else if (fBlendY > 0.0f)
    {
        if (pAnimFwd)
            pAnimFwd->SetBlendAmount(0.0f);
        if (pAnimBack == NULL)
            pAnimBack =
                CAnimManager::AddAnimation((RpClump *)pPlayerPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_MELEE_BACK);
        pAnimBack->SetBlendAmount(fBlendY);
    }
    m_nComboSet = MCOMBO_MOVE;
    m_nLastCommand = m_nNextCommand;
    m_nNextCommand = MCOMMAND_IDLE;
}

CPed *CTaskSimpleFight::FightHitPed(CPed *pPed, CPed *pHitPed, CVector &vecHitPoint, CVector &vecDelta,
                                    int16 nColPieceType)
{
    if (pHitPed->IsPlayer() &&
        pHitPed->GetPedIntelligence()->GetTaskActive()->GetTaskType() == CTaskTypes::TASK_SIMPLE_GET_UP)
        return NULL;

    if (pHitPed->GetPedIntelligence()->GetTaskFighting() &&
        pHitPed->GetPedIntelligence()->GetTaskFighting()->BeHitWhileBlocking(pHitPed, pPed, m_nComboSet,
                                                                             m_nCurrentMove) == true)
    {
        tMeleeComboSet &currentCombo = m_aComboData[m_nComboSet - MCOMBO_UNARMED_1];
        pPed->m_PedAudioEntity.AddAudioEvent(currentCombo.aAltHitSound[m_nCurrentMove], -9.0f, 1.0f, pHitPed, 0, 0, 0);
        if (m_nComboSet == MCOMBO_UNARMED_2 && m_nCurrentMove >= MATTACK_1 && m_nCurrentMove <= MATTACK_3)
            pPed->m_PedAudioEntity.AddAudioEvent(currentCombo.aAltHitSound[m_nCurrentMove], -9.0f, 1.0f, pHitPed, 0, 0,
                                                 AE_DOUBLE_HIT_DELAYS_MS[m_nCurrentMove]);
        return NULL;
    }

    CWeaponInfo *pWeaponInfo = CWeaponInfo::GetWeaponInfo(pPed->GetWeapon()->GetWeaponType(), WEAPONSKILL_STD);
    tMeleeComboSet &currentCombo = m_aComboData[m_nComboSet - MCOMBO_UNARMED_1];
    int32 nStrikeDamage = GetStrikeDamage(pPed);
    // Inferred: the DWARF's vecStrikePos (line 982) has no location, but the callers store vecDelta before the call,
    // so dead argument elimination saw a use of it; `vecHitPoint + vecDelta` (the sphere's centre) matches FightStrike
    CVector vecStrikePos = vecHitPoint + vecDelta;
    m_nContinueStrike = -1;

    int nDirn = CPedGeometryAnalyser::ComputePedShotSide(*pHitPed, pPed->GetPosition());
    bool bHitPed = CWeapon::GenerateDamageEvent(pHitPed, pPed, pPed->GetWeapon()->GetWeaponType(), nStrikeDamage,
                                                (ePedPieceTypes)nColPieceType, nDirn);

    if (pPed == FindPlayerPed(-1) && bHitPed)
    {
        int eWeaponType = FindPlayerPed(-1)->GetWeapon()->GetWeaponType();
        switch (eWeaponType)
        {
        case WEAPONTYPE_UNARMED:
            CHaptics::PlayEffect(2, HAPTIC_EFFECT_PUNCH);
            break;
        // the other melee weapons (not the chainsaw)
        case WEAPONTYPE_BRASSKNUCKLE:
        case WEAPONTYPE_GOLFCLUB:
        case WEAPONTYPE_NIGHTSTICK:
        case WEAPONTYPE_KNIFE:
        case WEAPONTYPE_BASEBALLBAT:
        case WEAPONTYPE_SHOVEL:
        case WEAPONTYPE_POOL_CUE:
        case WEAPONTYPE_KATANA:
        case WEAPONTYPE_DILDO1:
        case WEAPONTYPE_DILDO2:
        case WEAPONTYPE_VIBE1:
        case WEAPONTYPE_VIBE2:
        case WEAPONTYPE_FLOWERS:
        case WEAPONTYPE_CANE:
            CHaptics::PlayEffect(2, HAPTIC_EFFECT_MELEE_WEAPON_HIT);
            break;
        }
    }

    if (pPed->GetWeapon()->GetWeaponType() == WEAPONTYPE_CHAINSAW)
        pPed->m_PedWeaponAudioEntity.AddAudioEvent(AUDIO_EVENT_WEAPON_CHAINSAW_CUTTING);

    // nDirn: the side hit, 0 the front (then 1 left, 2 back, 3 right)
    if (nDirn == 0)
    {
        if (m_nComboSet == MCOMBO_UNARMED_2 && m_nCurrentMove >= MATTACK_1 && m_nCurrentMove <= MATTACK_3)
        {
            pPed->m_PedAudioEntity.AddAudioEvent(currentCombo.aHitSound[m_nCurrentMove], 0.0f, 1.0f, pHitPed, 0, 0, 0);
            pPed->m_PedAudioEntity.AddAudioEvent(currentCombo.aHitSound[m_nCurrentMove], 0.0f, 1.0f, pHitPed, 0, 0,
                                                 AE_DOUBLE_HIT_DELAYS_MS[m_nCurrentMove]);
        }
        else if (m_nComboSet == MCOMBO_UNARMED_4 && m_nCurrentMove == MATTACK_2)
        {
            pPed->m_PedAudioEntity.AddAudioEvent(currentCombo.aHitSound[m_nCurrentMove], 0.0f, 1.0f, pHitPed, 0, 0,
                                                 AE_DOUBLE_HIT_DELAYS_MS[m_nCurrentMove]);
            pPed->m_PedAudioEntity.AddAudioEvent(currentCombo.aHitSound[m_nCurrentMove], 0.0f, 1.0f, pHitPed, 0, 0,
                                                 AE_DOUBLE_HIT_DELAYS_MS[m_nCurrentMove] * 2.8f);
        }
        else
            pPed->m_PedAudioEntity.AddAudioEvent(currentCombo.aHitSound[m_nCurrentMove], 0.0f, 1.0f, pHitPed, 0, 0, 0);
    }
    else
    {
        pPed->m_PedAudioEntity.AddAudioEvent(currentCombo.aAltHitSound[m_nCurrentMove], 0.0f, 1.0f, pHitPed, 0, 0, 0);
        if (m_nComboSet == MCOMBO_UNARMED_2 && m_nCurrentMove >= MATTACK_1 && m_nCurrentMove <= MATTACK_3)
            pPed->m_PedAudioEntity.AddAudioEvent(currentCombo.aAltHitSound[m_nCurrentMove], 0.0f, 1.0f, pHitPed, 0, 0,
                                                 AE_DOUBLE_HIT_DELAYS_MS[m_nCurrentMove]);
    }

    if (pPed->IsPlayer())
        pPed->Say(CONTEXT_GLOBAL_FIGHT, 0, 1.0f, 0, 0, 0);

    CEventSoundQuiet eventNoise(pPed, FIGHT_HIT_NOISE_RANGE, -1, CVector(0.0f, 0.0f, 0.0f));
    GetEventGlobalGroup()->Add(eventNoise, false);

    int32 bloodChance;
    if (m_nComboSet == MCOMBO_BBALLBAT || m_nComboSet == MCOMBO_KNIFE || m_nComboSet == MCOMBO_GOLFCLUB ||
        m_nComboSet == MCOMBO_SWORD || m_nComboSet == MCOMBO_CHAINSAW)
        bloodChance = 100;
    else if (m_nComboSet == MCOMBO_UNARMED_1 && m_nCurrentMove == MATTACK_MOVING)
        bloodChance = -1;
    else
        bloodChance = 100.0f - pHitPed->GetHealth();

    if (CGeneral::GetRandomNumberInRange(0, 100) < bloodChance)
    {
        CVector bloodPos = vecHitPoint;
        CVector bloodDir = pPed->GetPosition() - pHitPed->GetPosition();
        bloodDir.Normalise();
        if (!pHitPed->IsAlive())
        {
            bloodDir.x = 0.0f;
            bloodDir.y = 0.0f;
            bloodDir.z = 2.0f;
        }
        int32 numBlood;
        if (m_nComboSet >= MCOMBO_BBALLBAT && m_nComboSet <= MCOMBO_CHAINSAW)
        {
            numBlood = MELEE_BLOOD_COUNT_WEAPON;
            if (pHitPed->IsAlive())
                bloodDir *= 1.5f;
        }
        else
            numBlood = MELEE_BLOOD_COUNT_UNARMED;
        g_fx.AddBlood(bloodPos, bloodDir, numBlood, pHitPed->m_lightingFromCollision);
    }

    return bHitPed ? pHitPed : NULL;
}

void CTaskSimpleFight::FightHitCar(CPed *pPed, CVehicle *pHitCar, CVector &vecHitPoint, CVector &vecDelta,
                                   int16 nColPieceType, UInt8 nColSurfaceType)
{
    float HealthBefore = pHitCar->m_nHealth, HealthAfter;
    float fStrikeDamage = GetStrikeDamage(pPed);
    eWeaponType weaponType = pPed->GetWeapon()->GetWeaponType();
    if (weaponType == WEAPONTYPE_CHAINSAW)
    {
        CVector vecMoveSpeed(0.0f, 0.0f, 0.0f);
        RpHAnimHierarchy *pHierarchy = GetAnimHierarchyFromSkinClump((RpClump *)pPed->m_pRwObject);
        // bone 24: the right hand
        RwMatrix *boneMat = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[RpHAnimIDGetIndex(pHierarchy, BONETAG_R_HAND)];
        CVector sparkDir(*RwMatrixGetAt(boneMat));
        float sparkSpeed = 5.0f;
        g_fx.AddSparks(vecHitPoint, sparkDir, sparkSpeed, CHAINSAW_SPARK_COUNT, vecMoveSpeed, true, 0.3f, 1.0f);
        pHitCar->VehicleDamage(.00075f * pHitCar->pHandling->fMass * fStrikeDamage, nColPieceType, pPed, &vecHitPoint,
                               &vecDelta, WEAPONTYPE_CHAINSAW);
    }
    else
        pHitCar->VehicleDamage(.01f * pHitCar->pHandling->fMass * fStrikeDamage, nColPieceType, pPed, &vecHitPoint,
                               &vecDelta, weaponType);
    CCrime::ReportCrime(CRIME_DAMAGE_TO_PROPERTY, pHitCar, pPed);
    if (pHitCar->pDriver)
    {
        CEventVehicleDamageWeapon eventVehicleDamage(pHitCar, pPed, WEAPONTYPE_BASEBALLBAT);
        pHitCar->pDriver->GetPedIntelligence()->AddEvent(eventVehicleDamage, false);
    }
    int i;
    for (i = 0; i < pHitCar->m_nMaxPassengers; i++)
    {
        CPed *pPassenger = pHitCar->pPassengers[i];
        if (pPassenger)
        {
            CEventVehicleDamageWeapon eventVehicleDamage(pHitCar, pPed, WEAPONTYPE_BASEBALLBAT);
            pPassenger->GetPedIntelligence()->AddEvent(eventVehicleDamage, false);
        }
    }
    HealthAfter = pHitCar->m_nHealth;
    if (HealthAfter < HealthBefore)
    {
        pHitCar->LastDamagedWeaponType = weaponType;
        if (pPed)
        {
            pHitCar->pLastDamageEntity = pPed;
            REGREF(pPed, &pHitCar->pLastDamageEntity);
        }
    }
    if (pPed)
    {
        if (pPed->GetWeapon()->GetWeaponType() == WEAPONTYPE_CHAINSAW)
            pPed->m_PedWeaponAudioEntity.AddAudioEvent(AUDIO_EVENT_WEAPON_CHAINSAW_CUTTING);
        tMeleeComboSet &currentCombo = m_aComboData[m_nComboSet - MCOMBO_UNARMED_1];
        pPed->m_PedAudioEntity.AddAudioEvent(currentCombo.aHitSound[m_nCurrentMove], 0.0f, 1.0f, pHitCar,
                                             nColSurfaceType, 0, 0);
    }
    g_fx.AddPunchImpact(vecHitPoint, vecDelta, 4);
}

// The ObjectDamage call has no line (the original's `blx` is a line-0 row with a location-list label): three copies,
// one per branch of the `>= 200` / `else if` (line 1240) / `else` chain, that BranchFolding tail-merges, merging
// their locations. Its GetWeapon() is then in another block than the chainsaw test's, so `pPed + 0x5a4` isn't
// shared. The chainsaw test is at depth 2 (column 6) inside currentCombo's lexical block. fShootForce's
// `= -0.5f; if (...) = -0.1f` follows its location list
void CTaskSimpleFight::FightHitObj(CPed *pPed, CObject *pHitObj, CVector &vecHitPoint, CVector &vecDelta,
                                   int16 nColPieceType, UInt8 nColSurfaceType)
{
    CVector vecNormal = vecDelta;
    float fStrikeDamage = GetStrikeDamage(pPed);
    if (pHitObj->m_nCollisionDamageEffect >= D_EFFECT_BREAKABLE)
    {
        pHitObj->ObjectDamage(fStrikeDamage * 10.0f, &vecHitPoint, &vecNormal, pPed,
                              pPed->GetWeapon()->GetWeaponType());
    }
    else if (!pHitObj->m_nPhysicalFlags.bInfiniteMass && pHitObj->m_pObjectInfo->m_fCollisionDamageMultiplier < 99.9f)
    {
        if (pHitObj->GetIsStatic() && pHitObj->m_pObjectInfo->m_fUprootLimit <= 0.0f)
        {
            pHitObj->SetIsStatic(false);
            pHitObj->AddToMovingList();
        }
        if (!pHitObj->GetIsStatic())
        {
            float fShootForce = -0.5f;
            if (pHitObj->m_nPhysicalFlags.bPoolBallPhysics)
                fShootForce = -0.1f;
            pHitObj->ApplyForce(fShootForce * vecNormal, vecHitPoint - pHitObj->GetPosition(), true);
        }
        pHitObj->ObjectDamage(fStrikeDamage * 10.0f, &vecHitPoint, &vecNormal, pPed,
                              pPed->GetWeapon()->GetWeaponType());
    }
    else
    {
        pHitObj->ObjectDamage(fStrikeDamage * 10.0f, &vecHitPoint, &vecNormal, pPed,
                              pPed->GetWeapon()->GetWeaponType());
    }
    {
        if (pPed->GetWeapon()->GetWeaponType() == WEAPONTYPE_CHAINSAW)
            pPed->m_PedWeaponAudioEntity.AddAudioEvent(AUDIO_EVENT_WEAPON_CHAINSAW_CUTTING);
        tMeleeComboSet &currentCombo = m_aComboData[m_nComboSet - MCOMBO_UNARMED_1];
        pPed->m_PedAudioEntity.AddAudioEvent(currentCombo.aHitSound[m_nCurrentMove], 0.0f, 1.0f, pHitObj,
                                             nColSurfaceType, 0, 0);
    }
    g_fx.AddPunchImpact(vecHitPoint, vecNormal, 4);
}

uint8 CTaskSimpleFight::FightStrike(CPed *pPed, CVector &vec)
{
    CVector vecDelta;
    CVector vecPed2HitPed, vecTemp;
    float fTempDist;
    uint8 nHit = false;
    uint8 nColPieceType = 0;
    uint8 nSwingMissed = true;
    float fSphereDist = 0.0f, fBoundCentreDist = 0.0f;
    CWeaponInfo *pWeaponInfo = CWeaponInfo::GetWeaponInfo(pPed->GetWeapon()->GetWeaponType(), WEAPONSKILL_STD);
    tMeleeComboSet &currentCombo = m_aComboData[m_nComboSet - MCOMBO_UNARMED_1];

    CMatrix matTestPoint;

    if (pPed == FindPlayerPed(-1) && pPed->GetWeapon()->GetWeaponType() != WEAPONTYPE_UNARMED)
        CGlass::BreakGlassPhysically(vec, currentCombo.aRadius[m_nCurrentMove]);

    CEntity **ppClosePeds = pPed->GetPedIntelligence()->GetNearbyPeds();
    CEntity **ppCloseCars = pPed->GetPedIntelligence()->GetNearbyVehicles();
    CEntity *ppCloseObjects[FIGHT_MAX_CLOSE_OBJECTS];
    int16 nNumObj = 0;
    CPed *pConnectWithPed = NULL;
    if (pPed->IsPlayer())
        CWorld::FindObjectsInRange(vec, FIGHT_CLOSE_OBJECT_RANGE, true, &nNumObj, FIGHT_MAX_CLOSE_OBJECTS,
                                   ppCloseObjects, false, false, false, true, false);

    FightSetUpCol(currentCombo.aRadius[m_nCurrentMove]);
    CMatrix matTestStrike(pPed->GetMatrix());
    matTestStrike.SetTranslateOnly(vec);

    for (int i = 0; i < 2 * CEntityScanner::MAX_NUM_ENTITIES + nNumObj; i++)
    {
        CEntity *pCloseEntity;
        CPed *pHitPed = NULL;
        CVehicle *pHitCar = NULL;
        CObject *pHitObj = NULL;
        if (i < CEntityScanner::MAX_NUM_ENTITIES)
        {
            pCloseEntity = ppClosePeds[i];
            pHitPed = (CPed *)pCloseEntity;
        }
        else if (i < 2 * CEntityScanner::MAX_NUM_ENTITIES)
        {
            pCloseEntity = ppCloseCars[i - CEntityScanner::MAX_NUM_ENTITIES];
            pHitCar = (CVehicle *)pCloseEntity;
        }
        else
        {
            pCloseEntity = ppCloseObjects[i - 2 * CEntityScanner::MAX_NUM_ENTITIES];
            pHitObj = (CObject *)pCloseEntity;
        }

        if (pCloseEntity == NULL)
            continue;

        fSphereDist = currentCombo.aRadius[m_nCurrentMove] + pCloseEntity->GetBoundRadius();
        if (pHitPed && currentCombo.aHitLevel[m_nCurrentMove] > MHIT_LEVEL_BEHIND)  // the long-range levels
            fSphereDist += currentCombo.aRadius[m_nCurrentMove] * 0.5f;

        if ((pHitPed && (pHitPed->GetUsesCollision() || pHitPed->IsAlive() == false ||
                         (pHitPed->m_nPedFlags.bInVehicle && pHitPed->m_pMyVehicle &&
                          pHitPed->m_pMyVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE))) ||
            (pHitCar && pHitCar->GetBaseVehicleType() == VEHICLE_TYPE_CAR) || (pHitObj && pHitObj->GetUsesCollision()))
        {
            if (pHitPed)
                fBoundCentreDist = (pCloseEntity->GetBoundCentre() - vec).Magnitude2DSqr();
            else
                fBoundCentreDist = (pCloseEntity->GetBoundCentre() - vec).MagnitudeSqr();

            if (fBoundCentreDist < fSphereDist * fSphereDist)
            {
                if (pHitPed)
                {
                    int nCountLoops = 0;
                    CColModel *pColModel = ((CPedModelInfo *)CModelInfo::GetModelInfo(pHitPed->m_nModelIndex))
                                               ->AnimatePedColModelSkinnedWorld((RpClump *)pHitPed->m_pRwObject);
                    CCollisionData *pColData = pColModel->GetCollisionData();
                    nHit = false;
                    while (nCountLoops < 2)
                    {
                        for (int j = 0; j < pColData->m_nNoOfSpheres; j++)
                        {
                            vecDelta = pColData->m_pSphereArray[j].m_vecCentre - vec;
                            fTempDist = vecDelta.MagnitudeSqr();
                            fSphereDist = pColData->m_pSphereArray[j].m_fRadius + currentCombo.aRadius[m_nCurrentMove];
                            fSphereDist *= fSphereDist;
                            if (fTempDist < fSphereDist)
                            {
                                nColPieceType = PED_SPHERE_CHEST;
                                CPed *pTempPed = FightHitPed(pPed, pHitPed, vec, vecDelta, nColPieceType);
                                if (pTempPed)
                                    pConnectWithPed = pTempPed;
                                nSwingMissed = false;
                                nHit = true;
                                break;
                            }
                        }
                        if (!nHit && currentCombo.aHitLevel[m_nCurrentMove] > MHIT_LEVEL_BEHIND)
                        {
                            vec += pPed->GetMatrix().GetForward() * 1.5f * currentCombo.aRadius[m_nCurrentMove];
                            nCountLoops++;
                        }
                        else
                            nCountLoops = 10;
                    }
                }
                else
                {
                    int32 nNumCols = CCollision::ProcessColModels(
                        matTestStrike, m_sStrikeColModel, pCloseEntity->GetMatrix(), pCloseEntity->GetColModel(),
                        CWorld::m_aTempColPts, NULL, NULL, false);
                    if (nNumCols > 0)
                    {
                        if (pHitCar)
                            FightHitCar(pPed, pHitCar, CWorld::m_aTempColPts[0].GetPosition(),
                                        CWorld::m_aTempColPts[0].GetNormal(), CWorld::m_aTempColPts[0].GetPieceTypeB(),
                                        CWorld::m_aTempColPts[0].GetSurfaceTypeB());
                        else if (pHitObj)
                            FightHitObj(pPed, pHitObj, CWorld::m_aTempColPts[0].GetPosition(),
                                        CWorld::m_aTempColPts[0].GetNormal(), nColPieceType,
                                        CWorld::m_aTempColPts[0].GetSurfaceTypeB());
                    }
                }
            }
        }
    }

    if (nSwingMissed)
    {
        if (pPed->IsPlayer())
        {
            CEventSoundQuiet eventNoise(pPed, FIGHT_SWING_NOISE_RANGE, -1, CVector(0.0f, 0.0f, 0.0f));
            GetEventGlobalGroup()->Add(eventNoise, false);
        }
    }

    if (m_nComboSet == MCOMBO_UNARMED_4 && m_nCurrentMove == MATTACK_2 && m_pAnim)
    {
        CAnimBlendAssociation *pBeKneedAnim = NULL;
        if (pConnectWithPed)
            pBeKneedAnim = RpAnimBlendClumpGetAssociation((RpClump *)pConnectWithPed->m_pRwObject, ANIM_MELEE_HIT_2);
        if (pBeKneedAnim == NULL)
        {
            m_pAnim->SetBlendDelta(-4.0f);
            m_pAnim->ClearFlag(ABA_FLAG_ISPLAYING);
            m_pAnim->SetFlag(ABA_FLAG_ISBLENDAUTOREMOVE);
        }
    }

    pPed->m_vecWeaponPrevPos = vec;
    return false;
}

void CTaskSimpleFight::FightSetUpCol(float fRadius)
{
    if (m_sStrikeColModel.m_pColData == NULL)
    {
        m_sStrikeColModel.m_pColData = &m_sStrikeColData;
        m_sStrikeColData.m_pSphereArray = m_sStrikeSpheres;
        m_sStrikeColData.m_nNoOfSpheres = 1;
    }
    m_sStrikeColData.m_pSphereArray[0].Set(fRadius, CVector(0.0f, 0.0f, 0.0f), 0, 0, 255);
    m_sStrikeColModel.SetBoundRadius(fRadius);
    m_sStrikeColModel.SetBoundOffset(CVector(0.0f, 0.0f, 0.0f));
    m_sStrikeColModel.SetBoundBoxMin(CVector(-fRadius, -fRadius, -fRadius));
    m_sStrikeColModel.SetBoundBoxMax(CVector(fRadius, fRadius, fRadius));
}

int CHAIN_COUNT_LIMIT = 2;

int16 CTaskSimpleFight::ChooseAttackPlayer(CPed *pPed)
{
    int16 nChosenMove;
    bool bLookForTarget = true;
    // The DWARF's constant 1 for bLookForTarget: this then block holds only the false's dbg.value after SROA, and
    // SimplifyCFG deletes it as empty (#1072); the ground-target path returns early instead of clearing the flag.
    if (m_pTargetEntity)
        bLookForTarget = false;
    if (m_nNextCommand < MCOMMAND_ATTACK_1 || m_nNextCommand > MCOMMAND_ATTACK_4 || m_nComboSet < MCOMBO_UNARMED_1)
        nChosenMove = MATTACK_2;
    else
        nChosenMove = -1;

    uint8 nCurrentComboFlags =
        m_nComboSet >= MCOMBO_UNARMED_1 ? m_aComboData[m_nComboSet - MCOMBO_UNARMED_1].nFlags : 0;
    if (m_nComboSet >= MCOMBO_UNARMED_2 && m_nComboSet <= MCOMBO_UNARMED_4)
        nCurrentComboFlags &= pPed->m_nExtraMeleeComboFlags;
    // (Line 1532's columns, 32, 66, 91 and 111, are those of the ternary above with its `>=` test first)

    if (nChosenMove == -1)
    {
        nChosenMove = -1;
        if (m_pAnim && m_nCurrentMove != MATTACK_GROUND && m_nCurrentMove != MATTACK_MOVING)
        {
            pPed->SetMoveState(PEDMOVE_STILL);
            int16 nMaxMove = 0;
            if (nCurrentComboFlags & MCOMBO_FLAG_ATTACK_3)
                nMaxMove = MATTACK_3;
            else if (nCurrentComboFlags & MCOMBO_FLAG_ATTACK_2)
                nMaxMove = MATTACK_2;
            // Lines 1554-1564: the `||` test's columns (12, 30, 45, 48, 66: `>` CHAIN_COUNT_LIMIT) and the next-move
            // block before the chain block (1558: m_nCurrentMove at column 19; 1559: the test at 8, nMaxMove at 22,
            // i.e. `nChosenMove > nMaxMove`); arm64 makes it one csinc
            if (FindTargetOnGround(pPed))
                nChosenMove = -1;
            else if (m_nNextCommand == m_nLastCommand || m_nChainCounter > CHAIN_COUNT_LIMIT)
            {
                nChosenMove = m_nCurrentMove + 1;
                if (nChosenMove > nMaxMove)
                    nChosenMove = -1;
            }
            else
            {
                m_nChainCounter++;
                int nSumStuff = m_nNextCommand - m_nLastCommand + m_nCurrentMove;
                if (nSumStuff & 1)
                    nChosenMove = MATTACK_1;
                else if (nSumStuff & 2)
                    nChosenMove = MATTACK_2;
                else
                    nChosenMove = MATTACK_3;
                if (nChosenMove > nMaxMove)
                    nChosenMove = MATTACK_1;
            }
        }
        else
        {
            if (pPed->GetMoveState() >= PEDMOVE_JOG)
            {
                nChosenMove = MATTACK_MOVING;
                if (!(nCurrentComboFlags & MCOMBO_FLAG_MOVING_ATTACK))
                    m_nComboSet = MCOMBO_UNARMED_1;
            }
            else if (FindTargetOnGround(pPed) == true)
            {
                if (m_pAnim && m_nNextCommand != m_nLastCommand)
                    nChosenMove = -1;
                else
                {
                    if (nCurrentComboFlags & MCOMBO_FLAG_GROUND_ATTACK)
                    {
                        if (m_pTargetEntity && m_pTargetEntity->GetIsTypePed() &&
                            ((CPed *)m_pTargetEntity)->m_nPedFlags.bIsDucking)
                            m_nComboSet = MCOMBO_UNARMED_1;
                        nChosenMove = MATTACK_GROUND;
                    }
                    else
                    {
                        m_nComboSet = MCOMBO_UNARMED_1;
                        nChosenMove = MATTACK_GROUND;
                    }
                }
                return nChosenMove;
            }
            else
            {
                nChosenMove = MATTACK_1;
                m_nChainCounter = 0;
            }
        }
    }

    // Function-scope statics: the DWARF gives both (plain `float`) no location on either architecture, as GlobalOpt
    // folds a never-written static away; a local would get a constant one. HEADING's initializer is unconfirmed.
    static float PLAYER_MELEE_SNAP_DISTANCE = 2.0f;
    static float PLAYER_MELEE_SNAP_HEADING;
    if (bLookForTarget)
    {
        float fBestHeading = -1000.0f, fHeading;
        float fBestHeadingDiff = 1000.0f, fHeadingDiff;
        CEntity **ppClosePeds = pPed->GetPedIntelligence()->GetNearbyPeds();
        for (int32 i = 0; i < CEntityScanner::MAX_NUM_ENTITIES; i++)
        {
            if (ppClosePeds[i] && ((CPed *)ppClosePeds[i])->IsAlive() == true &&
                (ppClosePeds[i]->GetPosition() - pPed->GetPosition()).MagnitudeSqr() <
                    PLAYER_MELEE_SNAP_DISTANCE * PLAYER_MELEE_SNAP_DISTANCE)
            {
                // Two CVector temporaries (the subtraction's inlined copy leaves no code of its own): on arm64
                // operator- returns them in registers and the first SROA promotes them with the scalars, which puts
                // fBestHeadingDiff's loop phis before fBestHeading's as in the original (tools/m2rorder.py's "phis
                // after SROA"); armv7 returns them through memory and keeps its order
                fHeading = CMaths::ATan2(-(ppClosePeds[i]->GetPosition() - pPed->GetPosition()).x,
                                         (ppClosePeds[i]->GetPosition() - pPed->GetPosition()).y);
                fHeadingDiff = fHeading - pPed->GetCurrentHeading();
                if (fHeadingDiff > PI)
                    fHeadingDiff -= TWOPI;
                else if (fHeadingDiff < -PI)
                    fHeadingDiff += TWOPI;
                if (CMaths::Abs(fHeadingDiff) < fBestHeadingDiff)
                {
                    fBestHeading = fHeading;
                    fBestHeadingDiff = CMaths::Abs(fHeadingDiff);
                }
            }
        }
        if (fBestHeading > -10.0f)
            pPed->m_fDesiredHeading = fBestHeading;
    }
    return nChosenMove;
}

// The inner test's body repeats the final `fRandAttack > 0.5f` test (lines 1669-1677 have no rows of their own; the
// final test's code is at line 0, the two copies sunk into one). The copy keeps the flags' zext used on both sides of
// line 1661, so GVN's PRE moves it up, and only the late SimplifyCFG merges the `& 2` test into the rand() block,
// after Reassociate: fRandAttack's test stays first.
// nCurrentComboFlags is one statement (line 1653, no location in the DWARF: a ternary, not `= 0` and an `if`)
int16 CTaskSimpleFight::ChooseAttackAI(CPed *pPed)
{
    uint8 nCurrentComboFlags =
        m_nComboSet >= MCOMBO_UNARMED_1 ? m_aComboData[m_nComboSet - MCOMBO_UNARMED_1].nFlags : 0;
    if (m_nComboSet >= MCOMBO_UNARMED_2 && m_nComboSet <= MCOMBO_UNARMED_4)
        nCurrentComboFlags &= pPed->m_nExtraMeleeComboFlags;
    float fRandAttack = CGeneral::GetRandomNumberInRange(0.0f, 1.0f);
    if (fRandAttack > 0.8f && (nCurrentComboFlags & MCOMBO_FLAG_ATTACK_3))
    {
        // an attack 3 that knocks down isn't used on a wanted player with health left
        if ((nCurrentComboFlags & (MCOMBO_FLAG_HIT_FALL << MATTACK_3)) && m_pTargetEntity &&
            m_pTargetEntity->GetIsTypePed() && ((CPed *)m_pTargetEntity)->GetPlayerData() &&
            ((CPlayerPed *)m_pTargetEntity)->GetWantedLevel() > 0 && ((CPed *)m_pTargetEntity)->m_nHealth > 20.0f)
        {
            if (fRandAttack > 0.5f && (nCurrentComboFlags & MCOMBO_FLAG_ATTACK_2))
                return MATTACK_2;
            return MATTACK_1;
        }
        else
            return MATTACK_3;
    }
    else if ((nCurrentComboFlags & MCOMBO_FLAG_GROUND_ATTACK) && FindTargetOnGround(pPed))
        return MATTACK_GROUND;
    if (fRandAttack > 0.5f && (nCurrentComboFlags & MCOMBO_FLAG_ATTACK_2))
        return MATTACK_2;
    return MATTACK_1;
}

bool CTaskSimpleFight::FindTargetOnGround(CPed *pPed)
{
#ifdef SAMP_BUILD
    // Disable singleplayer ground-stomp targeting so melee PvP combos never break near corpses or crouched players.
    (void)pPed;
    return false;
#endif
    if (!CLocalisation::KickingWhenDown())
        return false;

    CVector vecTorsoPos(0.0f, 0.0f, 0.0f);
    float fGroundRangeFwd =
        m_aHitOffset[MHIT_LEVEL_GROUND].y + m_aComboData[m_nComboSet - MCOMBO_UNARMED_1].aRadius[MATTACK_GROUND];
    float fGroundRangeSide = fGroundRangeFwd + 0.2f;
    fGroundRangeFwd += 0.4f;

    if (m_pTargetEntity)
    {
        if (m_pTargetEntity->GetIsTypePed())
        {
            ((CPed *)m_pTargetEntity)->GetBonePosition((RwV3d &)vecTorsoPos, BONETAG_SPINE1, false);

            bool bPedOnGround = false;
            if (((CPed *)m_pTargetEntity)->IsAlive() == false || vecTorsoPos.z < pPed->GetPosition().z - 0.2f)
                bPedOnGround = true;
            else if (((CPed *)m_pTargetEntity)->m_nPedFlags.bIsDucking)
            {
                bPedOnGround = true;
                fGroundRangeFwd -= 0.4f;
            }

            if (bPedOnGround)
            {
                CTask *pTaskSimplest = ((CPed *)m_pTargetEntity)->GetPedIntelligence()->GetTaskActiveSimplest();
                if (pTaskSimplest && pTaskSimplest->GetTaskType() == CTaskTypes::TASK_SIMPLE_FALL &&
                    ((CTaskSimpleFall *)pTaskSimplest)->GetAnim() &&
                    ((CTaskSimpleFall *)pTaskSimplest)->GetAnim()->GetCurrentTime() <
                        ((CTaskSimpleFall *)pTaskSimplest)->GetAnim()->GetTotalTime())
                    return false;

                if (CMaths::Abs(DotProduct(m_pTargetEntity->GetPosition() - pPed->GetPosition(),
                                           m_pTargetEntity->GetMatrix().GetForward())) < fGroundRangeFwd &&
                    CMaths::Abs(DotProduct(m_pTargetEntity->GetPosition() - pPed->GetPosition(),
                                           m_pTargetEntity->GetMatrix().GetRight())) < fGroundRangeSide)
                    return true;
            }
        }
        else if (m_pTargetEntity == pPed->m_pGroundPhysical)
            return true;
    }

    if (m_pTargetEntity == NULL && pPed->IsPlayer())
    {
        bool8 bDeadPed = false;
        bool8 bLivePed = false;
        float fHeading;
        float fHeadingDiff;
        CVector vecDelta;
        CPed *pTestPed;
        CPed *pStoredPed = NULL;
        float fStoredHeading = 0.0f;
        float fStoredHeadingDiff = PI;
        CEntity **ppClosePeds = pPed->GetPedIntelligence()->GetNearbyPeds();
        for (int32 i = 0; i < CEntityScanner::MAX_NUM_ENTITIES; i++)
        {
            pTestPed = (CPed *)ppClosePeds[i];
            if (pTestPed == NULL)
                continue;

            pTestPed->GetBonePosition((RwV3d &)vecTorsoPos, BONETAG_SPINE1, false);
            if (pTestPed->GetPedState() == PED_DEAD || vecTorsoPos.z < pPed->GetPosition().z - 0.2f)
            {
                vecDelta = pTestPed->GetPosition() - pPed->GetPosition();
                if (CMaths::Abs(DotProduct(vecDelta, pTestPed->m_pMat->GetForward())) < fGroundRangeFwd &&
                    CMaths::Abs(DotProduct(vecDelta, pTestPed->m_pMat->GetRight())) < fGroundRangeSide)
                {
                    fHeading = CMaths::ATan2(-vecDelta.x, vecDelta.y);
                    fHeadingDiff = fHeading - pPed->GetCurrentHeading();
                    if (fHeadingDiff < -PI)
                        fHeadingDiff += TWOPI;
                    else if (fHeadingDiff > PI)
                        fHeadingDiff -= TWOPI;
                    fHeadingDiff = ABS(fHeadingDiff);

                    if (fHeadingDiff < PI / 3.0f)
                    {
                        if (pStoredPed == NULL || (pStoredPed->m_nHealth > 0.0f ? fHeadingDiff < fStoredHeadingDiff
                                                                                : (fHeadingDiff < fStoredHeadingDiff ||
                                                                                   pTestPed->m_nHealth > 0.0f)))
                        {
                            pStoredPed = pTestPed;
                            fStoredHeading = fHeading;
                            fStoredHeadingDiff = fHeadingDiff;
                        }
                    }
                }
            }
        }

        if (pStoredPed)
        {
            pPed->SetDesiredHeading(fStoredHeading);
            return true;
        }
        if (pPed->m_pGroundPhysical && pPed->m_pGroundPhysical->GetIsTypeVehicle() &&
            ((CVehicle *)pPed->m_pGroundPhysical)->GetBaseVehicleType() == VEHICLE_TYPE_CAR)
            return true;
    }
    return false;
}

void CTaskSimpleFight::FinishMeleeAnimCB(CAnimBlendAssociation *pAnim, void *pData)
{
    CTaskSimpleFight *pFightTask = (CTaskSimpleFight *)pData;
    if (pFightTask->m_pAnim == pAnim)
        pFightTask->m_pAnim = NULL;
    else if (pFightTask->m_pIdleAnim == pAnim)
        pFightTask->m_pIdleAnim = NULL;
    if (pAnim->GetAnimId() == ANIM_STD_FIGHT_2IDLE)
        pFightTask->m_bIsFinished = true;
    if (pFightTask->m_pIdleAnim == NULL &&
        (pFightTask->m_nLastCommand == MCOMMAND_END_SLOW || pFightTask->m_nLastCommand == MCOMMAND_END_QUICK ||
         pFightTask->m_nLastCommand == MCOMMAND_END_RUNAWAY || pFightTask->m_nLastCommand == MCOMMAND_END_SPRINTAWAY))
        pFightTask->m_bIsFinished = true;
}

eMeleeCombo CTaskSimpleFight::GetComboType(char *pComboName)
{
    if (!strcmp(pComboName, "UNARMED"))
        return MCOMBO_UNARMED_1;
    if (!strcmp(pComboName, "BBALLBAT"))
        return MCOMBO_BBALLBAT;
    if (!strcmp(pComboName, "KNIFE"))
        return MCOMBO_KNIFE;
    if (!strcmp(pComboName, "GOLFCLUB"))
        return MCOMBO_GOLFCLUB;
    if (!strcmp(pComboName, "SWORD"))
        return MCOMBO_SWORD;
    if (!strcmp(pComboName, "CHAINSAW"))
        return MCOMBO_CHAINSAW;
    if (!strcmp(pComboName, "DILDO"))
        return MCOMBO_DILDO;
    if (!strcmp(pComboName, "FLOWERS"))
        return MCOMBO_FLOWERS;
    return MCOMBO_UNARMED_1;
}

uint32 CTaskSimpleFightingControl::DEFAULT_FIGHT_ATTACK_PERIOD = 2000;

float FIGHT_CONTROL_TIME_TO_IDLE = 60000.0f;
float FIGHT_CONTROL_BLOCK_CHANCE = 2.0f;
int FIGHT_CONTROL_BLOCK_MINTIME = 500;
int FIGHT_CONTROL_BLOCK_MAXTIME = 2000;

CTaskSimpleFightingControl::CTaskSimpleFightingControl(CEntity *pTargetEntity, float fAngle, float fRange)
    : CTaskSimple(),
      m_bIsFinished(false),
      m_nComboSet(0),
      m_pTargetEntity(pTargetEntity)
{
    if (m_pTargetEntity)
        REGREF(m_pTargetEntity, &m_pTargetEntity);
    m_fAttackAngle = fAngle;
    m_fAttackRange = fRange;
    m_fAttackFreq = 1.0f;
    m_nNextAttackTime = 0;
    m_nBlockCounter = 0;
}

CTaskSimpleFightingControl::~CTaskSimpleFightingControl()
{
    if (m_pTargetEntity)
        m_pTargetEntity->CleanUpOldReference(&m_pTargetEntity);
}

bool CTaskSimpleFightingControl::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    if (iPriority == ABORT_PRIORITY_LEISURE)
        return false;
    if (iPriority == ABORT_PRIORITY_IMMEDIATE)
        return true;
    if (iPriority == ABORT_PRIORITY_URGENT && pEvent)
    {
        if (pEvent->GetEventPriority() < E_PRIORITY_PED_LIKE)
            return false;
        else if (pEvent->GetEventType() == CEventTypes::EVENT_PED_COLLISION_WITH_PED ||
                 pEvent->GetEventType() == CEventTypes::EVENT_PED_COLLISION_WITH_PLAYER ||
                 pEvent->GetEventType() == CEventTypes::EVENT_PLAYER_COLLISION_WITH_PED)
            return false;
        // one body per collision type (#2470), which clang merges: the tests are on TaskAttack.cpp:1914, 1930 and
        // 1946, and only the first body's locals (1919-1924) are left in the DWARF. fDot is the negated product:
        // then, as in the original, it has no location and the merged compare no line row of its own
        else if (pEvent->GetEventType() == CEventTypes::EVENT_VEHICLE_COLLISION)
        {
            if (m_pTargetEntity == NULL)
                return true;
            CEventVehicleCollision *pEventVeh = (CEventVehicleCollision *)pEvent;
            const CVector &vNorm = pEventVeh->GetNormal();
            CVector vDiff;
            vDiff.FromSubtract(m_pTargetEntity->GetPosition(), pPed->GetPosition());
            vDiff.Normalise();
            const float fDot = -DotProduct(vNorm, vDiff);
            if (fDot < 0.707f)
                return false;
        }
        else if (pEvent->GetEventType() == CEventTypes::EVENT_OBJECT_COLLISION)
        {
            if (m_pTargetEntity == NULL)
                return true;
            CEventObjectCollision *pEventObj = (CEventObjectCollision *)pEvent;
            const CVector &vNorm = pEventObj->GetNormal();
            CVector vDiff;
            vDiff.FromSubtract(m_pTargetEntity->GetPosition(), pPed->GetPosition());
            vDiff.Normalise();
            const float fDot = -DotProduct(vNorm, vDiff);
            if (fDot < 0.707f)
                return false;
        }
        else if (pEvent->GetEventType() == CEventTypes::EVENT_BUILDING_COLLISION)
        {
            if (m_pTargetEntity == NULL)
                return true;
            CEventBuildingCollision *pEventBuilding = (CEventBuildingCollision *)pEvent;
            const CVector &vNorm = pEventBuilding->GetNormal();
            CVector vDiff;
            vDiff.FromSubtract(m_pTargetEntity->GetPosition(), pPed->GetPosition());
            vDiff.Normalise();
            const float fDot = -DotProduct(vNorm, vDiff);
            if (fDot < 0.707f)
                return false;
        }
    }
    if (pPed->GetPedIntelligence()->GetTaskFighting())
        return pPed->GetPedIntelligence()->GetTaskSecondaryAttack()->MakeAbortable(pPed, iPriority, pEvent);
    return true;
}

bool CTaskSimpleFightingControl::ProcessPed(CPed *pPed)
{
    if (m_pTargetEntity == NULL)
        return true;
    CTaskSimpleFight *pTaskFight;
    eMeleeCommand nCommand = MCOMMAND_IDLE;
    if (m_bIsFinished)
        return true;
    float fShootRate = pPed->m_nShootRate;
    if (pPed->GetCharCreatedBy() != MISSION_CHAR && pPed->GetPedType() != PEDTYPE_COP && fShootRate == 40.0f)
        fShootRate = pPed->m_pPedStats->m_nStatFlags;  // the stat type's flags word, read as a rate
    pPed->GiveWeaponAtStartOfFight();
    if (pPed->GetPedIntelligence()->GetTaskSecondaryAttack() == NULL)
    {
        pPed->GetPedIntelligence()->AddTaskSecondaryAttack(
            new CTaskSimpleFight(m_pTargetEntity, MCOMMAND_IDLE, FIGHT_CONTROL_TIME_TO_IDLE));
        m_nNextAttackTime = 0;
    }
    else if (pPed->GetPedIntelligence()->GetTaskSecondaryAttack()->GetTaskType() != CTaskTypes::TASK_SIMPLE_FIGHT)
    {
        pPed->GetPedIntelligence()->GetTaskSecondaryAttack()->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL);
        return false;
    }
    else if (m_nNextAttackTime <= CTimer::GetTimeInMilliseconds())
    {
        m_nNextAttackTime = 0;
        nCommand = MCOMMAND_ATTACK_1;
        if (pPed->m_nExtraMeleeCombo != MCOMBO_UNARMED_1 && pPed->GetWeapon()->GetWeaponType() == WEAPONTYPE_UNARMED)
            nCommand = MCOMMAND_ATTACK_2;
    }
    else if (m_pTargetEntity->GetIsTypePed() && m_nBlockCounter == 0 &&
             CGeneral::GetRandomNumberInRange(0.0f, 100.0f) < fShootRate * FIGHT_CONTROL_BLOCK_CHANCE / 40.0f)
    {
        m_nBlockCounter =
            CGeneral::GetRandomNumberInRange((int32)FIGHT_CONTROL_BLOCK_MINTIME, (int32)FIGHT_CONTROL_BLOCK_MAXTIME);
        nCommand = MCOMMAND_BLOCK;
    }
    else if (m_nBlockCounter)
    {
        if (m_nBlockCounter > CTimer::GetTimeElapsedInMilliseconds())
            m_nBlockCounter -= CTimer::GetTimeElapsedInMilliseconds();
        else
            m_nBlockCounter = 0;
        nCommand = MCOMMAND_BLOCK;
    }
    pTaskFight = (CTaskSimpleFight *)pPed->GetPedIntelligence()->GetTaskSecondaryAttack();
    m_fAttackRange = pTaskFight->GetRange();
    if (m_nNextAttackTime == 0)
    {
        // a random 0.25-1.25 of the default period, shorter the higher the ped's shoot rate and attack frequency
        float fAttackTimeMult =
            CGeneral::GetRandomNumberInRange(0.25f, 1.25f) / (fShootRate * m_fAttackFreq / 40.0f * 0.7f + 0.3f);
        m_nNextAttackTime = (uint32)(fAttackTimeMult * DEFAULT_FIGHT_ATTACK_PERIOD) + CTimer::GetTimeInMilliseconds();
    }
    if (pTaskFight)
    {
        if (pTaskFight->GetCurrentCombo() <= MCOMBO_MOVE)
        {
            int16 nMoveCommand = CalcMoveCommand(pPed);
            if (nMoveCommand > -1)
                nCommand = (eMeleeCommand)nMoveCommand;
        }
        pTaskFight->ControlFight(m_pTargetEntity, nCommand);
    }
    return false;
}

// The DWARF has no result local: each branch returns its command
float FIGHTING_MAX_HEADING_DIFF = PI / 12.0f;

int16 CTaskSimpleFightingControl::CalcMoveCommand(CPed *pPed)
{
    if (m_pTargetEntity == NULL)
        return -1;
    CVector vecDiff = m_pTargetEntity->GetPosition() - pPed->GetPosition();
    float fRangeDiff = vecDiff.Magnitude();
    float fAngleDiff = CMaths::ATan2(-vecDiff.x, vecDiff.y) - pPed->GetCurrentHeading();
    if (fAngleDiff > PI)
        fAngleDiff -= 2.0f * PI;
    else if (fAngleDiff < -PI)
        fAngleDiff += 2.0f * PI;
    float fHeadingDiff = CMaths::Abs(fAngleDiff);
    if (fHeadingDiff > FIGHTING_MAX_HEADING_DIFF)
    {
        m_nNextAttackTime += CTimer::GetTimeElapsedInMilliseconds();
        return MCOMMAND_IDLE;
    }
    else if (m_pTargetEntity->GetIsTypePed())
    {
        bool bNecessaryMoveFwd = (CGeneral::GetRandomNumber() & 15) == 0;
        if (fRangeDiff - m_fAttackRange > 0.1f)
            return MCOMMAND_MOVE_FWD;
        else if (fRangeDiff - m_fAttackRange > -0.1f)
        {
            if (bNecessaryMoveFwd)
                return MCOMMAND_SHUFFLE_FWD;
        }
        else if (fRangeDiff < 0.8f)
        {
            if (bNecessaryMoveFwd)
                return MCOMMAND_SHUFFLE_BACK;
        }
        else if ((CGeneral::GetRandomNumber() & 63) == 0)
            return MCOMMAND_SHUFFLE_LEFT;
        else if ((CGeneral::GetRandomNumber() & 63) == 0)
            return MCOMMAND_SHUFFLE_RIGHT;
    }
    else if (m_pTargetEntity->GetIsTypeVehicle())
    {
        CVector normals[4];
        float dists[4];
        CPedGeometryAnalyser::ComputeEntityBoundingBoxPlanes(m_pTargetEntity->GetPosition().z, *m_pTargetEntity,
                                                             normals, dists);
        int iSide = CPedGeometryAnalyser::ComputeEntityHitSide(pPed->GetPosition(), *m_pTargetEntity);
        float fDist = DotProduct(pPed->GetPosition(), normals[iSide]) + dists[iSide];
        if (fDist > 0.7f)
            return MCOMMAND_MOVE_FWD;
    }
    else
    {
        if (fRangeDiff - m_fAttackRange > 0.3f)
            return MCOMMAND_MOVE_FWD;
    }
    return -1;
}

float CTaskSimpleUseGun::WEAPON_RE_AIM_RATE = 0.96f;

CTaskSimpleUseGun::CTaskSimpleUseGun(CEntity *pTargetEntity, CVector vecTarget, int8 nCommand, int16 nBurstLength,
                                     bool8 bAimImmediate)
    : CTaskSimple()
{
    m_bIsFinished = false;
    m_bIsInControl = true;
    m_bMoveControl = false;
    m_bFiredGun = false;
    m_bBlockedLOS = false;
    m_nFireGunThisFrame = 0;
    m_bSkipAim = false;
    m_nNextCommand = nCommand;
    m_nLastCommand = -1;
    m_vecMoveCommand = CVector2D(0.0f, 0.0f);
    m_pTargetEntity = pTargetEntity;
    if (m_pTargetEntity)
        REGREF(m_pTargetEntity, &m_pTargetEntity);
    m_vecCoords = vecTarget;
    m_pAnim = NULL;
    m_pWeaponInfo = NULL;
    m_nBurstLength = nBurstLength;
    m_nBurstShots = 0;
    m_nCountDownFrames = 0xff;
    m_armIkInUse = false;
    m_lookIkInUse = false;
    m_bAimImmediate = bAimImmediate;
}

CTaskSimpleUseGun::~CTaskSimpleUseGun()
{
    TIDYREF(m_pTargetEntity, &m_pTargetEntity);
    if (m_pAnim)
        m_pAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
}

void CTaskSimpleUseGun::Reset(CPed *pPed, CEntity *pTargetEntity, CVector vecTarget, int8 nCommand, int16 nBurstLength)
{
    m_vecCoords = vecTarget;
    m_nBurstLength = nBurstLength;
    m_nBurstShots = 0;
    m_nCountDownFrames = 0xff;
    m_bBlockedLOS = false;
    AbortIK(pPed);
    m_armIkInUse = false;
    m_lookIkInUse = false;
    if (m_pTargetEntity != pTargetEntity)
    {
        TIDYREF(m_pTargetEntity, &m_pTargetEntity);
        m_pTargetEntity = pTargetEntity;
        if (m_pTargetEntity)
            REGREF(m_pTargetEntity, &m_pTargetEntity);
    }
}

void CTaskSimpleUseGun::AbortIK(CPed *pPed)
{
    if (m_armIkInUse)
    {
        if (g_ikChainMan.IsArmPointing(0, pPed))
            g_ikChainMan.AbortPointArm(0, pPed, 250);
        if (g_ikChainMan.IsArmPointing(1, pPed))
            g_ikChainMan.AbortPointArm(1, pPed, 250);
        m_armIkInUse = false;
    }
    if (m_lookIkInUse)
    {
        if (g_ikChainMan.IsLooking(pPed))
            g_ikChainMan.AbortLookAt(pPed, 250);
        m_lookIkInUse = false;
    }
    pPed->m_ik.ClearFlag(PEDIK_EVERYTHING_USED);
}

bool CTaskSimpleUseGun::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    if (iPriority == ABORT_PRIORITY_URGENT || iPriority == ABORT_PRIORITY_IMMEDIATE)
    {
        RemoveStanceAnims(pPed, 0.0f);
        if (iPriority == ABORT_PRIORITY_IMMEDIATE)
            CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, pPed->m_motionAnimGroup, ANIM_STD_IDLE, 1000.0f);
        if (m_pAnim)
        {
            if (iPriority == ABORT_PRIORITY_IMMEDIATE)
                m_pAnim->SetBlendDelta(-1000.0f);
            m_pAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
            m_pAnim = NULL;
        }
        m_bIsFinished = true;
        AbortIK(pPed);
        if (pPed->GetPlayerData())
            pPed->GetPlayerData()->m_fAttackButtonCounter = 0.0f;
        return true;
    }
    m_nNextCommand = GCOMMAND_END_LEISURE;
    return false;
}

#define DEGTORAD(x) ((x) * PI / 180.0f)

// the arc (relative to the ped's heading) a pistol can aim at; a dead target narrows it on both sides
static TweakFloat PISTOL_AIM_LEFT_LIMIT = DEGTORAD(115.0f);
static TweakFloat PISTOL_AIM_RIGHT_LIMIT = -DEGTORAD(130.0f);
static TweakFloat PISTOL_AIM_DEAD_TARGET = DEGTORAD(40.0f);

bool CTaskSimpleUseGun::ProcessPed(CPed *pPed)
{
    if (m_lookIkInUse)
    {
        if (!g_ikChainMan.IsLooking(pPed))
            m_lookIkInUse = false;
    }
    if (m_armIkInUse)
    {
        if (!g_ikChainMan.IsArmPointing(0, pPed))
            m_armIkInUse = false;
    }

    m_nFireGunThisFrame = 0;

    if (m_pWeaponInfo == NULL)
    {
        if (pPed->GetPlayerData() && pPed->GetPlayerData()->m_nChosenWeapon != pPed->m_nCurrentWeapon)
            return false;
        m_pWeaponInfo = CWeaponInfo::GetWeaponInfo(pPed->GetWeapon()->GetWeaponType(), pPed->GetWeaponSkill());
        if (m_pWeaponInfo->GetWeaponFireType() == FIRETYPE_MELEE || (m_pWeaponInfo->m_nFlags & WEAPONINFO_THROW))
        {
            m_bIsFinished = true;
            m_pWeaponInfo = NULL;
            AbortIK(pPed);
            if (pPed->GetPlayerData())
                pPed->GetPlayerData()->m_fAttackButtonCounter = 0.0f;
            return true;
        }
        m_vecMoveCommand = CVector2D(0.0f, 0.0f);
    }
    else if (m_pWeaponInfo != CWeaponInfo::GetWeaponInfo(pPed->GetWeapon()->GetWeaponType(), pPed->GetWeaponSkill()))
        MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL);

    // 0x4: WEAPONINFO_FIRSTPERSON in re3's naming (unconfirmed)
    if (!(m_pWeaponInfo->m_nFlags & WEAPONINFO_FIRSTPERSON) || !pPed->GetPlayerData())
        pPed->m_nPedFlags.bTestForBlockedPositions = true;

    if (m_bIsFinished)
    {
        RemoveStanceAnims(pPed, 0.0f);
        AbortIK(pPed);
        if (pPed->GetPlayerData())
            pPed->GetPlayerData()->m_fAttackButtonCounter = 0.0f;
        return true;
    }

    if (pPed->GetPlayerData() && pPed->GetPlayerData()->m_fAttackButtonCounter > 0.0f)
        pPed->GetPlayerData()->m_fAttackButtonCounter *= CMaths::Pow(WEAPON_RE_AIM_RATE, CTimer::GetTimeStep());

    if (m_bIsInControl)
    {
        m_nCountDownFrames = 0xff;
    }
    else
    {
        m_bFiredGun = false;
        m_vecMoveCommand = CVector2D(0.0f, 0.0f);
        if (m_nCountDownFrames-- == 0)
        {
            m_bIsFinished = true;
            RemoveStanceAnims(pPed, 0.0f);
            AbortIK(pPed);
            if (pPed->GetPlayerData())
                pPed->GetPlayerData()->m_fAttackButtonCounter = 0.0f;
            return true;
        }
        return false;
    }

    bool bPositionBlocked = false;

    if ((pPed->m_nPedFlags.bIsDucking && pPed->m_nPedFlags.bDuckRightArmBlocked) ||
        (!pPed->m_nPedFlags.bIsDucking && pPed->m_nPedFlags.bRightArmBlocked &&
         !(m_pWeaponInfo->m_nFlags & WEAPONINFO_AIMWITHARM)))
    {
        // Set, then cleared for the pistol whip, as the PC 1.0 build has it (#2436): the original's location list is
        // const 0, then const 1, which this gives and a single conditional set (const 0 only) doesn't. PC starts the
        // flag from the blocked test itself, which leaves it no location here
        bPositionBlocked = true;
        if (m_nLastCommand == GCOMMAND_PISTOLWHIP || (m_nNextCommand == GCOMMAND_PISTOLWHIP && m_pAnim == NULL))
            bPositionBlocked = false;
    }
    else if (m_nNextCommand == GCOMMAND_PISTOLWHIP && m_nLastCommand <= GCOMMAND_FIREBURST)
    {
        if (m_pAnim)
            m_pAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
        m_pAnim = NULL;
        AbortIK(pPed);
    }

    if (bPositionBlocked == true &&
        (m_pAnim != NULL || (m_nNextCommand >= GCOMMAND_AIM && m_nNextCommand <= GCOMMAND_FIREBURST)))
    {
        if (m_pAnim)
        {
            m_pAnim->SetBlendDelta(-4.0f);
            m_pAnim->ClearFlag(ABA_FLAG_ISPLAYING);
            m_pAnim->SetFlag(ABA_FLAG_ISBLENDAUTOREMOVE);
        }
        AbortIK(pPed);
        m_bBlockedLOS = true;
        if (m_nLastCommand == GCOMMAND_FIREBURST)
            m_nLastCommand = GCOMMAND_AIM;
    }
    else if (m_pAnim == NULL)
    {
        StartAnim(pPed);
        if (m_pAnim == NULL)
            AbortIK(pPed);
    }
    else
    {
        // Reload first, as in the original (#1129): SimplifyCFG turns the == RELOAD / == PISTOLWHIP tests into a
        // switch that keeps the first if's location, and its lowering compares 5 first; so the pistol-whip compare
        // carries the reload if's line (2441, three lines before the reload anim test), the 4 compare line 0, here too.
        if (m_nLastCommand == GCOMMAND_RELOAD)
        {
            if (m_pAnim->GetAnimId() != ANIM_WEAPON_RELOAD && m_pAnim->GetAnimId() != ANIM_WEAPON_RELOAD_CROUCH &&
                m_pAnim->GetBlendDelta() >= 0.0f)
                m_pAnim->SetBlendDelta(-4.0f);
        }
        else if (m_nLastCommand == GCOMMAND_PISTOLWHIP)
        {
            tMeleeComboSet &currentCombo = CTaskSimpleFight::m_aComboData[MCOMBO_PISTOL_WHIP - MCOMBO_UNARMED_1];
            int32 nAttack = pPed->m_nPedFlags.bIsDucking;

            if (m_pAnim->GetBlendAmount() > 0.9f && m_pAnim->GetBlendDelta() >= 0.0f &&
                m_pAnim->GetCurrentTime() > currentCombo.aFireTime[nAttack] &&
                m_pAnim->GetCurrentTime() - m_pAnim->GetTimeStep() < currentCombo.aFireTime[nAttack])
            {
                CVector vec = pPed->GetMatrix() * CTaskSimpleFight::m_aHitOffset[currentCombo.aHitLevel[nAttack]];

                CTaskSimpleFight tempFightTask(m_pTargetEntity, MCOMMAND_ATTACK_1, 20000);
                tempFightTask.m_nComboSet = MCOMBO_PISTOL_WHIP;
                tempFightTask.m_nCurrentMove = nAttack;
                tempFightTask.m_nLastCommand = MCOMMAND_ATTACK_1;
                tempFightTask.m_pAnim = m_pAnim;
                tempFightTask.FightStrike(pPed, vec);

                tempFightTask.m_pAnim = NULL;
            }

            CVector vecDir;
            if (m_pTargetEntity)
            {
                vecDir = m_pTargetEntity->GetPosition() - pPed->GetPosition();
                pPed->m_fDesiredHeading = CMaths::ATan2(-vecDir.x, vecDir.y);
            }
        }
        else if (m_nLastCommand >= GCOMMAND_AIM && m_nLastCommand <= GCOMMAND_FIREBURST &&
                 m_pAnim->GetBlendDelta() >= 0.0f)
        {
            float fLoopStart = m_pWeaponInfo->GetAnimLoopStart(pPed->m_nPedFlags.bIsDucking);
            float fLoopEnd = m_pWeaponInfo->GetAnimLoopEnd(pPed->m_nPedFlags.bIsDucking);
            float fLoopFire = m_pWeaponInfo->GetAnimFireTime(pPed->m_nPedFlags.bIsDucking) + 0.01f;
            float fLoopFire2 = fLoopFire + 0.5f * (fLoopEnd - fLoopStart);

            if (m_nLastCommand == GCOMMAND_FIRE || m_nLastCommand == GCOMMAND_FIREBURST)
            {
                if (m_pAnim->GetBlendAmount() < 0.99f || pPed->GetWeapon()->GetWeaponState() == WEAPONSTATE_RELOADING)
                {
                    if (m_pAnim->IsFlagSet(ABA_FLAG_ISPLAYING) && m_pAnim->GetCurrentTime() >= fLoopStart &&
                        m_pAnim->GetCurrentTime() - m_pAnim->GetTimeStep() < fLoopStart)
                    {
                        m_pAnim->ClearFlag(ABA_FLAG_ISPLAYING);
                        m_pAnim->SetCurrentTime(fLoopStart);
                    }
                }
                else if (!m_pAnim->IsFlagSet(ABA_FLAG_ISPLAYING) && m_pAnim->GetCurrentTime() == fLoopStart)
                    m_pAnim->SetFlag(ABA_FLAG_ISPLAYING);
            }

            if (m_pWeaponInfo->m_nFlags & WEAPONINFO_CONTINUOUSFIRE)
            {
                if ((m_nLastCommand == GCOMMAND_FIRE || m_nLastCommand == GCOMMAND_FIREBURST) &&
                    m_pAnim->GetCurrentTime() > fLoopStart && m_pAnim->GetCurrentTime() < fLoopEnd &&
                    m_pAnim->IsFlagSet(ABA_FLAG_ISPLAYING))
                {
                    if (!m_bFiredGun || (m_nLastCommand == GCOMMAND_FIREBURST && m_nBurstShots > 0) ||
                        m_nNextCommand == GCOMMAND_FIRE || m_nNextCommand == GCOMMAND_FIREBURST)
                    {
                        m_nFireGunThisFrame |= 1;
                        m_bFiredGun = true;

                        if (m_nNextCommand > m_nLastCommand)
                            m_nLastCommand = m_nNextCommand;

                        m_nNextCommand = GCOMMAND_NONE;

                        if (m_nLastCommand == GCOMMAND_FIREBURST && m_nBurstShots > 0)
                            m_nBurstShots -= 1;
                        else
                            m_nBurstShots = 0;
                    }
                    else
                    {
                        m_pAnim->ClearFlag(ABA_FLAG_ISPLAYING);
                        m_pAnim->SetBlendDelta(-4.0f);
                    }
                }
            }
            else if (m_pAnim->IsFlagSet(ABA_FLAG_ISPLAYING) &&
                     (m_nLastCommand == GCOMMAND_FIRE || m_nLastCommand == GCOMMAND_FIREBURST))
            {
                if (m_pAnim->GetCurrentTime() > fLoopFire &&
                    m_pAnim->GetCurrentTime() - m_pAnim->GetTimeStep() <= fLoopFire)
                {
                    m_nFireGunThisFrame |= 1;
                    m_bFiredGun = true;
                    if (m_nBurstShots > 0)
                        m_nBurstShots -= 1;
                }

                if ((m_pWeaponInfo->m_nFlags & WEAPONINFO_TWIN_PISTOL) && !pPed->m_nPedFlags.bLeftArmBlocked &&
                    m_pAnim->GetCurrentTime() > fLoopFire2 &&
                    m_pAnim->GetCurrentTime() - m_pAnim->GetTimeStep() <= fLoopFire2)
                {
                    m_nFireGunThisFrame |= 2;
                    m_bFiredGun = true;
                    if (m_nBurstShots > 0)
                        m_nBurstShots -= 1;
                }
            }

            if (!m_pAnim->IsFlagSet(ABA_FLAG_ISPLAYING) &&
                (m_nLastCommand != GCOMMAND_AIM || m_nNextCommand >= GCOMMAND_FIRE) &&
                !(m_pAnim->GetCurrentTime() >= m_pAnim->GetTotalTime() && m_pAnim->GetBlendDelta() < 0.0f))
            {
                if (m_nLastCommand > GCOMMAND_RELOAD || m_nNextCommand > GCOMMAND_RELOAD)
                {
                    // 0x40000: not named in the header
                    if (!(m_pWeaponInfo->m_nFlags & 0x40000))
                        m_pAnim->SetBlendDelta(-4.0f);
                    else
                    {
                        m_pAnim->SetFlag(ABA_FLAG_ISPLAYING);
                        if (m_pAnim->GetCurrentTime() <= fLoopStart)
                            m_pAnim->SetCurrentTime(fLoopEnd);
                    }
                }
                else if (m_pAnim->GetBlendAmount() > 0.0f && m_pAnim->GetBlendDelta() >= 0.0f &&
                         pPed->GetWeapon()->GetWeaponState() != WEAPONSTATE_RELOADING)
                    m_pAnim->SetFlag(ABA_FLAG_ISPLAYING);

                if (m_nNextCommand == GCOMMAND_FIRE || m_nNextCommand == GCOMMAND_FIREBURST)
                {
                    m_nLastCommand = m_nNextCommand;
                    m_nNextCommand = GCOMMAND_NONE;
                    if (m_nLastCommand == GCOMMAND_FIREBURST)
                        m_nBurstShots = m_nBurstLength;
                }
                else if (m_nLastCommand == GCOMMAND_AIM && m_nNextCommand != GCOMMAND_AIM)
                    m_nLastCommand = GCOMMAND_NONE;
            }
            else if (m_nLastCommand == GCOMMAND_AIM && m_pAnim->IsFlagSet(ABA_FLAG_ISPLAYING) &&
                     ((m_pAnim->GetCurrentTime() >= fLoopStart &&
                       m_pAnim->GetCurrentTime() - m_pAnim->GetTimeStep() < fLoopStart) ||
                      m_pAnim->GetCurrentTime() + m_pAnim->GetTimeStep() >= fLoopStart))
            {
                m_pAnim->ClearFlag(ABA_FLAG_ISPLAYING);
                m_pAnim->SetCurrentTime(fLoopStart);
            }

            if (m_pAnim->GetCurrentTime() > fLoopEnd && m_pAnim->GetCurrentTime() - m_pAnim->GetTimeStep() <= fLoopEnd)
            {
                if (m_nNextCommand == GCOMMAND_FIRE || m_nNextCommand == GCOMMAND_FIREBURST ||
                    (m_nLastCommand == GCOMMAND_FIREBURST && m_nBurstShots > 0 && m_nNextCommand != GCOMMAND_RELOAD))
                {
                    m_pAnim->SetCurrentTime(fLoopStart);
                    if (pPed->GetWeapon()->GetWeaponState() == WEAPONSTATE_RELOADING)
                        m_pAnim->ClearFlag(ABA_FLAG_ISPLAYING);
                    else
                        m_pAnim->SetFlag(ABA_FLAG_ISPLAYING);

                    if (m_nNextCommand == GCOMMAND_FIRE || m_nNextCommand == GCOMMAND_FIREBURST)
                    {
                        if (m_nNextCommand > m_nLastCommand)
                            m_nLastCommand = m_nNextCommand;
                        if (m_nNextCommand == GCOMMAND_FIREBURST && m_nBurstShots == 0)
                            m_nBurstShots = m_nBurstLength;
                        m_nNextCommand = GCOMMAND_NONE;
                    }
                }
                else if (m_nNextCommand == GCOMMAND_AIM)
                {
                    m_pAnim->SetCurrentTime(fLoopStart);
                    m_pAnim->ClearFlag(ABA_FLAG_ISPLAYING);
                    m_nLastCommand = GCOMMAND_AIM;
                    m_nNextCommand = GCOMMAND_NONE;
                }
            }

            if (m_pAnim->GetCurrentTime() > m_pWeaponInfo->m_animBreakoutTime && m_nNextCommand == GCOMMAND_END_NOW)
            {
                m_bIsFinished = true;
                if (!m_pAnim->IsFlagSet(ABA_FLAG_USER3))
                    m_pAnim->SetBlendDelta(-4.0f);
                else
                    m_pAnim->SetBlendDelta(-1.0f);
            }
        }
        else if (m_nLastCommand == GCOMMAND_NONE && m_pAnim->GetBlendAmount() > 0.0f &&
                 m_pAnim->GetBlendDelta() >= 0.0f)
            m_pAnim->SetBlendDelta(-4.0f);

        bool targetDead = false;
        m_bSkipAim = false;
        if (pPed->m_ik.IsFlagSet(PEDIK_USE_ARM))
        {
            CVector vecTempTarget, vecTempStart;
            if (m_pTargetEntity)
            {
                if (m_pTargetEntity->GetIsTypePed())
                {
                    ((CPed *)m_pTargetEntity)->GetBonePosition((RwV3d &)vecTempTarget, BONETAG_SPINE1, false);
                    if (((CPed *)m_pTargetEntity)->m_nHealth <= 0.0f)
                        targetDead = true;
                }
                else
                    vecTempTarget = m_pTargetEntity->GetPosition();
            }
            else if (pPed->IsPlayer() == true && TheCamera.Cams[0].Mode == CCam::MODE_AIMWEAPON)
                TheCamera.Find3rdPersonCamTargetVector(20.0f, pPed->GetPosition() + CVector(0.0f, 0.0f, 0.7f),
                                                       vecTempStart, vecTempTarget);
            else
                vecTempTarget = m_vecCoords;

            if (vecTempTarget.x != 0.0f || vecTempTarget.y != 0.0f)
            {
                vecTempTarget -= pPed->GetPosition();
                vecTempTarget.Normalise();

                float fTargetHeading = CMaths::ATan2(-vecTempTarget.x, vecTempTarget.y);
                fTargetHeading -= pPed->GetCurrentHeading();
                if (fTargetHeading > PI)
                    fTargetHeading -= TWOPI;
                else if (fTargetHeading < -PI)
                    fTargetHeading += TWOPI;

                // too far round to the left or right (a dead target narrows the arc): don't aim
                if (fTargetHeading > PISTOL_AIM_LEFT_LIMIT - targetDead * PISTOL_AIM_DEAD_TARGET ||
                    fTargetHeading < PISTOL_AIM_RIGHT_LIMIT + targetDead * PISTOL_AIM_DEAD_TARGET)
                    m_bSkipAim = true;

                float dotProd = DotProduct(pPed->GetUp(), vecTempTarget);
                if (targetDead && dotProd < -0.8f)
                    m_bSkipAim = true;
            }

            if (!pPed->m_nPedFlags.bIsDucking && pPed->m_nPedFlags.bRightArmBlocked)
                m_bSkipAim = true;
        }

        if (m_nLastCommand != GCOMMAND_NONE && m_nLastCommand <= GCOMMAND_FIREBURST && !m_bSkipAim)
            AimGun(pPed);
        else
            AbortIK(pPed);
    }

    if (!(m_pWeaponInfo->m_nFlags & WEAPONINFO_AIMWITHARM) || pPed->m_nPedFlags.bIsDucking || m_bMoveControl)
        SetMoveAnim(pPed);

    if (m_nNextCommand <= GCOMMAND_PISTOLWHIP &&
        !(m_nNextCommand == GCOMMAND_RELOAD &&
          (m_nLastCommand == GCOMMAND_FIRE || m_nLastCommand == GCOMMAND_FIREBURST)))
        m_nNextCommand = GCOMMAND_NONE;

    m_bIsInControl = false;
    return false;
}

bool CTaskSimpleUseGun::ControlGun(CPed *pPed, CEntity *pTargetEntity, int8 nCommand)
{
    m_bIsInControl = true;
    if (m_pTargetEntity != pTargetEntity)
    {
        TIDYREF(m_pTargetEntity, &m_pTargetEntity);
        m_pTargetEntity = pTargetEntity;
        if (m_pTargetEntity)
            REGREF(m_pTargetEntity, &m_pTargetEntity);
        AbortIK(pPed);
        m_armIkInUse = false;
        m_lookIkInUse = false;
    }
    if (m_nNextCommand < nCommand)
        m_nNextCommand = nCommand;
    return true;
}

bool CTaskSimpleUseGun::PlayerPassiveControlGun()
{
    m_bIsInControl = true;
    if (m_nLastCommand <= GCOMMAND_AIM && m_nNextCommand <= GCOMMAND_AIM)
    {
        m_nNextCommand = GCOMMAND_END_LEISURE;
        return true;
    }
    return false;
}

bool CTaskSimpleUseGun::ControlGunMove(CVector2D *pMoveVec)
{
    float maxAccel = 0.07f * CTimer::GetTimeStep();
    float diff = pMoveVec->y - m_vecMoveCommand.y;
    if (diff > maxAccel)
        m_vecMoveCommand.y += maxAccel;
    else if (diff < -maxAccel)
        m_vecMoveCommand.y -= maxAccel;
    else
        m_vecMoveCommand.y = pMoveVec->y;
    diff = pMoveVec->x - m_vecMoveCommand.x;
    if (diff > maxAccel)
        m_vecMoveCommand.x += maxAccel;
    else if (diff < -maxAccel)
        m_vecMoveCommand.x -= maxAccel;
    else
        m_vecMoveCommand.x = pMoveVec->x;
    m_bMoveControl = true;
    return true;
}

bool CTaskSimpleUseGun::SetPedPosition(CPed *pPed)
{
    if (m_pWeaponInfo == CWeaponInfo::GetWeaponInfo(pPed->GetWeapon()->GetWeaponType(), pPed->GetWeaponSkill()))
    {
        if (m_nFireGunThisFrame & 1)
            FireGun(pPed, false);
        if (m_nFireGunThisFrame & 2)
            FireGun(pPed, true);
        m_nFireGunThisFrame = 0;
    }
    return false;
}

void CTaskSimpleUseGun::StartCountDown(uint8 nNumIdleFrames, bool bMax)
{
    if (bMax == true)
        nNumIdleFrames = m_nCountDownFrames < nNumIdleFrames ? m_nCountDownFrames : nNumIdleFrames;
    m_nCountDownFrames = nNumIdleFrames;
    m_bFiredGun = false;
}

void CTaskSimpleUseGun::ClearAnim(CPed *pPed)
{
    if (m_pAnim && m_pAnim->GetBlendAmount() > 0.0f && m_pAnim->GetBlendDelta() >= 0.0f)
        m_pAnim->SetBlendDelta(-8.0f);
    if (m_pAnim)
        m_pAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
    m_pAnim = NULL;
    if (m_nLastCommand <= GCOMMAND_PISTOLWHIP)
        m_nLastCommand = GCOMMAND_NONE;
    AbortIK(pPed);
}

float USE_GUN_REQ_PISTOL_WHIP_RANGE = 1.0f;
float USE_GUN_REQ_PISTOL_WHIP_ANGLE_TAN = 0.5773f;

bool CTaskSimpleUseGun::RequirePistolWhip(CPed *pPed, CEntity *pTargetEnt)
{
    CPed *pTestPed = NULL;
    CEntity **ppClosePeds = pPed->GetPedIntelligence()->GetNearbyPeds();
    int i = 0;
    if (pTargetEnt && pTargetEnt->GetIsTypePed())
    {
        // only the given target: one pass of the loop
        pTestPed = (CPed *)pTargetEnt;
        i = CEntityScanner::MAX_NUM_ENTITIES - 1;
    }

    CTaskSimpleUseGun *pTaskUseGun = pPed->GetPedIntelligence()->GetTaskUseGun();
    if (pTaskUseGun && pTaskUseGun->GetCurrentCommand() == GCOMMAND_PISTOLWHIP)
        return false;

    for (; i < CEntityScanner::MAX_NUM_ENTITIES; i++)
    {
        if (pTestPed == NULL)
            pTestPed = (CPed *)ppClosePeds[i];
        if (pTestPed)
        {
            CVector vecHeadPos;
            pTestPed->GetBonePosition(vecHeadPos, BONETAG_HEAD, false);
            if (pTestPed->IsAlive() == true && vecHeadPos.z > pPed->GetPosition().z &&
                vecHeadPos.z < pPed->GetPosition().z + 1.5f &&
                (!pTestPed->m_nPedFlags.bFallenDown ||
                 pPed->GetPedIntelligence()->GetTaskActiveSimplest()->GetTaskType() == CTaskTypes::TASK_SIMPLE_GET_UP))
            {
                // the target must be in front (fFwd) and within the whip's range and angle
                float fFwd = DotProduct(pTestPed->GetPosition() - pPed->GetPosition(), pPed->m_pMat->GetForward());
                if (fFwd > 0.0f &&
                    (pTestPed->GetPosition() - pPed->GetPosition()).Magnitude2D() < USE_GUN_REQ_PISTOL_WHIP_RANGE)
                {
                    float fRight = DotProduct(pTestPed->GetPosition() - pPed->GetPosition(), pPed->m_pMat->GetRight());
                    if (CMaths::Abs(fRight) / fFwd < USE_GUN_REQ_PISTOL_WHIP_ANGLE_TAN)
                        return true;
                }
            }
        }
        pTestPed = NULL;
    }
    return false;
}

void CTaskSimpleUseGun::StartAnim(CPed *pPed)
{
    CTaskSimpleDuck *pDuck = NULL;
    if (pPed->m_nPedFlags.bIsDucking)
        pDuck = pPed->GetPedIntelligence()->GetTaskDuck(true);

    if (m_pAnim)
    {
        if (m_nNextCommand == GCOMMAND_END_NOW && m_pAnim->GetBlendDelta() > -8.0f &&
            m_pAnim->GetBlendAmount() > 0.0f && m_nLastCommand <= GCOMMAND_FIREBURST)
            m_pAnim->SetBlendDelta(-8.0f);
        m_pAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
        m_pAnim = NULL;
    }

    switch (m_nNextCommand)
    {
    case GCOMMAND_AIM:
    case GCOMMAND_FIRE:
    case GCOMMAND_FIREBURST:
        if (m_nNextCommand == GCOMMAND_AIM)
        {
            if (((m_vecMoveCommand.x != 0.0f || m_vecMoveCommand.y != 0.0f) &&
                 !m_pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_MOVEFIRE)) ||
                (pDuck && pDuck->StopAimGun()))
            {
                if (m_nLastCommand == GCOMMAND_FIRE || m_nLastCommand == GCOMMAND_FIREBURST)
                    m_nLastCommand = GCOMMAND_AIM;
                return;
            }
        }
        else
        {
            if (pDuck && pDuck->StopFireGun())
                return;
            if (m_nNextCommand == GCOMMAND_FIREBURST)
                m_nBurstShots = m_nBurstLength;
        }
        if (pPed->m_nPedFlags.bIsDucking && m_pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_CROUCHFIRE))
            m_pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, m_pWeaponInfo->GetAnimGroup(),
                                                   ANIM_WEAPON_ATTACK_CROUCH, 8.0f);
        else
            m_pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, m_pWeaponInfo->GetAnimGroup(),
                                                   ANIM_WEAPON_ATTACK, 8.0f);
        if (m_nLastCommand == GCOMMAND_RELOAD && m_pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_RELOAD2START))
        {
            m_pAnim->SetCurrentTime(m_pWeaponInfo->GetAnimLoopStart(pPed->m_nPedFlags.bIsDucking));
            m_pAnim->ClearFlag(ABA_FLAG_ISPLAYING);
        }
        m_pAnim->SetFinishCallback(FinishGunAnimCB, this);
        break;
    case GCOMMAND_RELOAD:
        if (pDuck && pDuck->StopFireGun())
            return;
        if (m_nLastCommand != GCOMMAND_RELOAD)
            m_nBurstShots = m_pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_TWIN_PISTOL) ? 2 : 1;
        if (m_nBurstShots > 0)
        {
            if (pPed->m_nPedFlags.bIsDucking && m_pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_CROUCHFIRE))
                m_pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, m_pWeaponInfo->GetAnimGroup(),
                                                       ANIM_WEAPON_RELOAD_CROUCH, 8.0f);
            else
                m_pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, m_pWeaponInfo->GetAnimGroup(),
                                                       ANIM_WEAPON_RELOAD, 8.0f);
            m_pAnim->Start(0.0f);
            m_pAnim->SetFinishCallback(FinishGunAnimCB, this);
            m_nBurstShots--;
        }
        else
            m_nNextCommand = GCOMMAND_NONE;
        break;
    case GCOMMAND_PISTOLWHIP:
    {
        if (pDuck && pDuck->StopAimGun())
            return;
        tMeleeComboSet &currentCombo = CTaskSimpleFight::m_aComboData[MCOMBO_PISTOL_WHIP - MCOMBO_UNARMED_1];
        AnimationId animId = (AnimationId)(ANIM_MELEE_ATTACK_1 + pPed->m_nPedFlags.bIsDucking);
        m_pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, currentCombo.nAnimGroup, animId, 8.0f);
        m_pAnim->SetFinishCallback(FinishGunAnimCB, this);
    }
    break;
    // Two copies, tail-merged by the branch folder after block placement (the original's RemoveStanceAnims call
    // has line 0, and the AIM case's lines start right after the switch)
    case GCOMMAND_NONE:
        RemoveStanceAnims(pPed, 0.0f);
        m_bIsFinished = true;
        break;
    case GCOMMAND_END_LEISURE:
    case GCOMMAND_END_NOW:
        RemoveStanceAnims(pPed, 0.0f);
        m_bIsFinished = true;
        break;
    }
    m_nLastCommand = m_nNextCommand;
    m_nNextCommand = GCOMMAND_NONE;
}

void CTaskSimpleUseGun::SetMoveAnim(CPed *pPed)
{
    float fMoveLength, fRealMoveLength;
    CAnimBlendAssociation *pAnimStance =
        RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_STD_WEAPON_STANCE);
    CAnimBlendAssociation *pAnimFwd = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_STD_WEAPON_FWD);
    CAnimBlendAssociation *pAnimLeft =
        RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_STD_WEAPON_LEFT);
    CAnimBlendAssociation *pAnimBack =
        RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_STD_WEAPON_BACK);
    CAnimBlendAssociation *pAnimRight =
        RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_STD_WEAPON_RIGHT);

    if (pPed->m_nPedFlags.bIsDucking)
    {
        CTaskSimpleDuck *pDuck = pPed->GetPedIntelligence()->GetTaskDuck(true);
        if (pDuck && m_nLastCommand >= GCOMMAND_FIRE && m_nLastCommand <= GCOMMAND_RELOAD)
            pDuck->ForceStopMove();
        m_vecMoveCommand = CVector2D(0.0f, 0.0f);
        m_bMoveControl = false;
        return;
    }
    if (m_bMoveControl && (m_nLastCommand != GCOMMAND_FIRE || m_pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_MOVEFIRE)))
    {
        fMoveLength = CMaths::Abs(m_vecMoveCommand.x) + CMaths::Abs(m_vecMoveCommand.y);
        fRealMoveLength = m_vecMoveCommand.Magnitude();
    }
    else
    {
        fMoveLength = 0.0f;
        fRealMoveLength = 0.0f;
    }

    float fBlendAmountForMovement = 1.0f;
    if (fMoveLength < 0.1f)
    {
        if (m_pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_AIMWITHARM))
        {
            pPed->SetMoveState(PEDMOVE_STILL);
            if ((pPed->GetPedType() >= PEDTYPE_GANG1 && pPed->GetPedType() <= PEDTYPE_GANG9) ||
                pPed->GetPedType() == PEDTYPE_COP)
                pAnimStance = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED,
                                                           ANIM_STD_GANG_WEAPON_IDLE, 4.0f);
            else
                pAnimStance = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, pPed->m_motionAnimGroup,
                                                           ANIM_STD_IDLE, 8.0f);
        }
        else
            pAnimStance =
                CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_WEAPON_STANCE, 8.0f);

        if (pAnimFwd)
            pAnimFwd->ClearFlag(ABA_FLAG_ISPLAYING);
        if (pAnimLeft)
            pAnimLeft->ClearFlag(ABA_FLAG_ISPLAYING);
        if (pAnimBack)
            pAnimBack->ClearFlag(ABA_FLAG_ISPLAYING);
        if (pAnimRight)
            pAnimRight->ClearFlag(ABA_FLAG_ISPLAYING);

        if (pAnimStance && pAnimStance->GetBlendAmount() > 0.95f)
        {
            if (pAnimFwd)
                pAnimFwd->SetCurrentTime(0.0f);
            if (pAnimLeft)
                pAnimLeft->SetCurrentTime(0.0f);
            if (pAnimBack)
                pAnimBack->SetCurrentTime(0.0f);
            if (pAnimRight)
                pAnimRight->SetCurrentTime(0.0f);
        }
        m_vecMoveCommand = CVector2D(0.0f, 0.0f);
        m_bMoveControl = false;
        return;
    }
    else if (m_pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_AIMWITHARM))
    {
        // pAnimFwd holds whichever move anim is blended in (its location list and the line table's columns)
        if (m_vecMoveCommand.x > 0.75f)
            pAnimFwd =
                CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_WEAPON_RIGHT, 8.0f);
        else if (m_vecMoveCommand.x < -0.75f)
            pAnimFwd =
                CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_WEAPON_LEFT, 8.0f);
        else if (m_vecMoveCommand.y > 0.0f)
            pAnimFwd =
                CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_WEAPON_BACK, 8.0f);
        else
            pAnimFwd =
                CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_WEAPON_FWD, 8.0f);
        pAnimFwd->SetFlag(ABA_FLAG_ISPLAYING);
        pPed->SetMoveState(PEDMOVE_NONE);
        return;
    }
    if (pAnimStance)
    {
        if (pAnimStance->GetBlendDelta() >= 0.0f)
        {
            pAnimStance->SetBlendDelta(0.0f);
            pAnimStance->SetBlendAmount(
                CMaths::Max(0.0f, pAnimStance->GetBlendAmount() + -8.0f * CTimer::GetTimeStep() / 50.0f));
        }
        fBlendAmountForMovement =
            1.0f - MAX(0.0f, MIN(1.0f, pAnimStance->GetBlendAmount() +
                                           pAnimStance->GetBlendDelta() * CTimer::GetTimeStep() / 50.0f));
    }

    float fBlendX = fBlendAmountForMovement * m_vecMoveCommand.x / fMoveLength;
    float fBlendY = fBlendAmountForMovement * m_vecMoveCommand.y / fMoveLength;

    if (fBlendX > 0.0f)
    {
        if (pAnimLeft)
        {
            pAnimLeft->SetBlendAmount(0.0f);
            pAnimLeft->SetBlendDelta(0.0f);
        }
        if (pAnimRight == NULL)
            pAnimRight = CAnimManager::AddAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_WEAPON_RIGHT);
        pAnimRight->SetBlendAmount(fBlendX);
        pAnimRight->SetBlendDelta(0.0f);
        pAnimRight->SetSpeed(fRealMoveLength * m_pWeaponInfo->GetMoveSpeed());
        pAnimRight->SetFlag(ABA_FLAG_ISPLAYING);
    }
    else if (fBlendX < 0.0f)
    {
        if (pAnimRight)
        {
            pAnimRight->SetBlendAmount(0.0f);
            pAnimRight->SetBlendDelta(0.0f);
        }
        if (pAnimLeft == NULL)
            pAnimLeft = CAnimManager::AddAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_WEAPON_LEFT);
        pAnimLeft->SetBlendAmount(-fBlendX);
        pAnimLeft->SetBlendDelta(0.0f);
        pAnimLeft->SetSpeed(fRealMoveLength * m_pWeaponInfo->GetMoveSpeed());
        pAnimLeft->SetFlag(ABA_FLAG_ISPLAYING);
    }

    if (fBlendY < 0.0f)
    {
        if (pAnimBack)
        {
            pAnimBack->SetBlendAmount(0.0f);
            pAnimBack->SetBlendDelta(0.0f);
        }
        if (pAnimFwd == NULL)
            pAnimFwd = CAnimManager::AddAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_WEAPON_FWD);
        pAnimFwd->SetBlendAmount(-fBlendY);
        pAnimFwd->SetBlendDelta(0.0f);
        pAnimFwd->SetSpeed(fRealMoveLength * m_pWeaponInfo->GetMoveSpeed());
        pAnimFwd->SetFlag(ABA_FLAG_ISPLAYING);
    }
    else if (fBlendY > 0.0f)
    {
        if (pAnimFwd)
        {
            pAnimFwd->SetBlendAmount(0.0f);
            pAnimFwd->SetBlendDelta(0.0f);
        }
        if (pAnimBack == NULL)
            pAnimBack = CAnimManager::AddAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_WEAPON_BACK);
        pAnimBack->SetBlendAmount(fBlendY);
        pAnimBack->SetBlendDelta(0.0f);
        pAnimBack->SetSpeed(fRealMoveLength * m_pWeaponInfo->GetMoveSpeed());
        pAnimBack->SetFlag(ABA_FLAG_ISPLAYING);
    }

    if (m_nLastCommand == GCOMMAND_AIM && m_pAnim && m_pAnim->GetBlendAmount() > 0.0f &&
        m_pAnim->GetBlendDelta() >= 0.0f && !m_pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_MOVEAIM))
        m_pAnim->SetBlendDelta(-4.0f);
    m_bMoveControl = false;
}

void CTaskSimpleUseGun::RemoveStanceAnims(CPed *pPed, float fBlendDelta)
{
    if (m_pAnim && !m_pAnim->IsFlagSet(ABA_FLAG_ISPLAYING) && m_pAnim->GetCurrentTime() < m_pAnim->GetTotalTime())
    {
        if (m_pWeaponInfo && m_pWeaponInfo->m_animLoopStart == m_pAnim->GetCurrentTime())
            m_pAnim->SetCurrentTime(m_pWeaponInfo->m_animLoopEnd);
        m_pAnim->SetFlag(ABA_FLAG_ISPLAYING);
    }

    CAnimBlendAssociation *pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_STD_WEAPON_STANCE);
    bool bFoundAnim = false;
    if (pAnim)
    {
        pAnim->SetFlag(ABA_FLAG_ISBLENDAUTOREMOVE);
        bFoundAnim = true;
    }
    pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_STD_WEAPON_FWD);
    if (pAnim)
    {
        pAnim->SetFlag(ABA_FLAG_ISBLENDAUTOREMOVE);
        bFoundAnim = true;
    }
    pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_STD_WEAPON_LEFT);
    if (pAnim)
    {
        pAnim->SetFlag(ABA_FLAG_ISBLENDAUTOREMOVE);
        bFoundAnim = true;
    }
    pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_STD_WEAPON_BACK);
    if (pAnim)
    {
        pAnim->SetFlag(ABA_FLAG_ISBLENDAUTOREMOVE);
        bFoundAnim = true;
    }
    pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_STD_WEAPON_RIGHT);
    if (pAnim)
    {
        pAnim->SetFlag(ABA_FLAG_ISBLENDAUTOREMOVE);
        bFoundAnim = true;
    }
    pPed->SetMoveState(PEDMOVE_STILL);
    pPed->m_eMoveStateAnim = PEDMOVE_STILL;

    if (bFoundAnim)
    {
        CPad *pPad;
        if (pPed->IsPlayer() && (pPad = ((CPlayerPed *)pPed)->GetPadFromPlayer()) &&
            (pPad->GetPedWalkUpDown() > PAD_WALK_STICK_THRESHOLD ||
             pPad->GetPedWalkUpDown() < -PAD_WALK_STICK_THRESHOLD ||
             pPad->GetPedWalkLeftRight() > PAD_WALK_STICK_THRESHOLD ||
             pPad->GetPedWalkLeftRight() < -PAD_WALK_STICK_THRESHOLD))
        {
            CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, pPed->m_motionAnimGroup, ANIM_STD_WALK, 8.0f)
                ->SetFlag(ABA_FLAG_ISPLAYING);
            pPed->SetMoveState(PEDMOVE_WALK);
            pPed->m_eMoveStateAnim = PEDMOVE_WALK;
            if (pPed->GetPlayerData())
                pPed->GetPlayerData()->m_moveBlendRatio = 1.0f;
        }
        else
        {
            CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, pPed->m_motionAnimGroup, ANIM_STD_IDLE, 8.0f)
                ->SetFlag(ABA_FLAG_ISPLAYING);
            if (m_nNextCommand == GCOMMAND_END_LEISURE && pPed->m_motionAnimGroup != ANIM_PLAYER_ROCKET_PED &&
                pPed->m_motionAnimGroup != ANIM_PLAYER_FAT_ROCKET_PED &&
                pPed->m_motionAnimGroup != ANIM_PLAYER_MUSCLE_ROCKET_PED)
                CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_WEAPON_2IDLE, 8.0f);
        }
    }
}

static TweakFloat FIRE_GUN_TWEAK_SHOTPOS_Z = 0.15f;

void CTaskSimpleUseGun::FireGun(CPed *pPed, bool bLHand)
{
    CVector vecShotPos(0.0f, 0.0f, 0.0f);
    CVector vecBarrelPos = m_pWeaponInfo->GetWeaponFireOffset();
    if (!pPed->m_nPedFlags.bCalledPreRender)
    {
        vecShotPos = pPed->GetPosition();
        vecShotPos.z += 0.7f;
        vecBarrelPos = vecShotPos;
        if (pPed->m_ik.IsFlagSet(PEDIK_USE_ARM))
            pPed->m_ik.SetFlag(PEDIK_GUN_REACHED_TARGET);
    }
    else
    {
        if (bLHand)
        {
            pPed->GetBonePosition(vecShotPos, BONETAG_L_HAND, false);
            vecShotPos.z += vecBarrelPos.z + FIRE_GUN_TWEAK_SHOTPOS_Z;
            pPed->GetTransformedBonePosition(vecBarrelPos, BONETAG_L_HAND, false);

            if (pPed->m_ik.IsFlagSet(PEDIK_USE_ARM))
            {
                if (g_ikChainMan.IsFacingTarget(pPed, 2))
                    pPed->m_ik.SetFlag(PEDIK_GUN_REACHED_TARGET);
                else
                    pPed->m_ik.ClearFlag(PEDIK_GUN_REACHED_TARGET);
            }
        }
        else
        {
            pPed->GetBonePosition(vecShotPos, BONETAG_R_HAND, false);
            vecShotPos.z += vecBarrelPos.z + FIRE_GUN_TWEAK_SHOTPOS_Z;
            pPed->GetTransformedBonePosition(vecBarrelPos, BONETAG_R_HAND, false);

            if (pPed->m_ik.IsFlagSet(PEDIK_USE_ARM))
            {
                if (g_ikChainMan.IsFacingTarget(pPed, 1))
                    pPed->m_ik.SetFlag(PEDIK_GUN_REACHED_TARGET);
                else
                    pPed->m_ik.ClearFlag(PEDIK_GUN_REACHED_TARGET);
            }
        }
    }

    if (m_vecCoords.x != 0.0f && m_vecCoords.y != 0.0f)
        pPed->GetWeapon()->Fire(pPed, &vecShotPos, &vecBarrelPos, m_pTargetEntity, &m_vecCoords, NULL);
    else
        pPed->GetWeapon()->Fire(pPed, &vecShotPos, &vecBarrelPos, m_pTargetEntity, NULL, NULL);

    if (pPed->GetWeapon()->GetWeaponState() != WEAPONSTATE_FIRING)
        return;
    static uint16 nDuration = 250;
    pPed->DoGunFlash(nDuration, bLHand);
}

float ARM_IK_AIM_RATE = 0.5f;
int32 ARM_IK_AIM_BLEND_TIME = 250;

void CTaskSimpleUseGun::AimGun(CPed *pPed)
{
    float armIKAimRate = ARM_IK_AIM_RATE;
    int32 armIKBlendTime = ARM_IK_AIM_BLEND_TIME;
    if (m_bAimImmediate)
    {
        armIKAimRate = 1.0f;
        armIKBlendTime = 0;
        m_bAimImmediate = false;
    }
    if (pPed->m_nPedFlags.bIsDucking || !(m_pWeaponInfo->m_nFlags & WEAPONINFO_AIMWITHARM))
    {
        if (!pPed->m_ik.IsFlagSet(PEDIK_EVERYTHING_USED))
            AbortIK(pPed);
        pPed->m_ik.ClearFlag(PEDIK_USE_ARM);
        pPed->m_ik.SetFlag(PEDIK_EVERYTHING_USED);
    }
    else
    {
        pPed->m_ik.SetFlag(PEDIK_USE_ARM);
        pPed->m_ik.ClearFlag(PEDIK_EVERYTHING_USED);
    }
    if (m_pTargetEntity)
    {
        CVector posn = m_pTargetEntity->GetPosition();
        if (m_pTargetEntity->GetIsTypePed())
        {
            if (pPed->GetPlayerData())
            {
                posn = pPed->GetPlayerData()->m_vecTargetBoneOffset;
                ((CPed *)m_pTargetEntity)
                    ->GetTransformedBonePosition(posn, pPed->GetPlayerData()->m_nTargetBone, false);
            }
            else
                ((CPed *)m_pTargetEntity)->GetBonePosition(posn, BONETAG_SPINE1, false);
        }
        else if (m_pTargetEntity->GetIsTypeVehicle())
        {
            if (m_pTargetEntity == CVehicle::GetTappedGasTankVehicle())
                posn = ((CVehicle *)m_pTargetEntity)->GetGasTankPosition();
        }
        if (!pPed->IsPlayer())
            pPed->Say(CONTEXT_GLOBAL_TARGET, 0, 1.0f, false, false, false);
        if (pPed->m_ik.IsFlagSet(PEDIK_USE_ARM))
        {
            if (!m_armIkInUse || !m_lookIkInUse)
            {
                int32 offsetBoneTag = -1;
                if (m_pTargetEntity->GetIsTypePed())
                {
                    if (pPed->IsPlayer() == true)
                        offsetBoneTag = pPed->GetPlayerData()->m_nTargetBone;
                    else
                        offsetBoneTag = BONETAG_SPINE1;
                }
                if (!m_lookIkInUse && m_pAnim->GetBlendAmount() > 0.98f)
                {
                    g_ikChainMan.LookAt("TaskUseGun", pPed, m_pTargetEntity, IK_LOOK_AT_FOREVER, offsetBoneTag, NULL,
                                        true, 0.25f, 250, 3, false);
                    m_lookIkInUse = true;
                }
                if (!m_armIkInUse)
                {
                    g_ikChainMan.PointArm("CTaskSimpleUseGun", 0, pPed, m_pTargetEntity, offsetBoneTag, NULL,
                                          armIKAimRate, armIKBlendTime, 100.0f);
                    if ((m_pWeaponInfo->m_nFlags & WEAPONINFO_TWIN_PISTOL) && !pPed->m_nPedFlags.bLeftArmBlocked)
                        g_ikChainMan.PointArm("CTaskSimpleUseGun", 1, pPed, m_pTargetEntity, offsetBoneTag, NULL,
                                              armIKAimRate, armIKBlendTime, 100.0f);
                    m_armIkInUse = true;
                }
            }
            pPed->m_ik.RotateTorsoForArm(posn);
        }
        else
            pPed->m_ik.PointGunAtPosition(posn, m_pAnim->GetBlendAmount());
    }
    else if (pPed->m_ik.IsFlagSet(PEDIK_USE_ARM))
    {
        if (pPed->GetPlayerData() && pPed->GetPlayerData()->m_bFreeAiming && m_vecCoords.x == 0.0f &&
            m_vecCoords.y == 0.0f &&
            (TheCamera.Cams[0].Mode == CCam::MODE_AIMWEAPON_ATTACHED || TheCamera.Cams[0].Mode == CCam::MODE_AIMWEAPON))
        {
            CVector vecStart, vecTarget;
            TheCamera.Find3rdPersonCamTargetVector(20.0f, pPed->GetPosition() + CVector(0.0f, 0.0f, 0.7f), vecStart,
                                                   vecTarget);
            RwV3d offset;
            if (m_pAnim->GetBlendAmount() > 0.98f)
            {
                g_ikChainMan.LookAt("TaskUseGun", pPed, NULL, IK_LOOK_AT_FOREVER, -1, &vecTarget, true, 0.25f, 250, 3,
                                    false);
                m_lookIkInUse = true;
            }
            g_ikChainMan.PointArm("CTaskSimpleUseGun", 0, pPed, NULL, -1, &vecTarget, armIKAimRate, armIKBlendTime,
                                  100.0f);
            if ((m_pWeaponInfo->m_nFlags & WEAPONINFO_TWIN_PISTOL) && !pPed->m_nPedFlags.bLeftArmBlocked)
                g_ikChainMan.PointArm("CTaskSimpleUseGun", 1, pPed, NULL, -1, &vecTarget, armIKAimRate, armIKBlendTime,
                                      100.0f);
            m_armIkInUse = true;
            pPed->m_ik.RotateTorsoForArm(vecTarget);
        }
        else if (!m_armIkInUse || !m_lookIkInUse)
        {
            if (m_vecCoords.x != 0.0f && m_vecCoords.y != 0.0f)
            {
                if (m_pAnim->GetBlendAmount() > 0.98f)
                    g_ikChainMan.LookAt("TaskUseGun", pPed, NULL, IK_LOOK_AT_FOREVER, -1, &m_vecCoords, true, 0.25f,
                                        250, 3, false);
                g_ikChainMan.PointArm("CTaskSimpleUseGun", 0, pPed, NULL, -1, &m_vecCoords, armIKAimRate,
                                      armIKBlendTime, 100.0f);
                if ((m_pWeaponInfo->m_nFlags & WEAPONINFO_TWIN_PISTOL) && !pPed->m_nPedFlags.bLeftArmBlocked)
                    g_ikChainMan.PointArm("CTaskSimpleUseGun", 1, pPed, NULL, -1, &m_vecCoords, armIKAimRate,
                                          armIKBlendTime, 100.0f);
            }
            else
            {
                RwV3d offset = {0.0f, 2.0f, 0.0f};
                if (m_pAnim->GetBlendAmount() > 0.98f && !m_lookIkInUse)
                {
                    g_ikChainMan.LookAt("TaskUseGun", pPed, pPed, IK_LOOK_AT_FOREVER, BONETAG_R_UPPERARM, &offset, true,
                                        0.25f, 250, 3, false);
                    m_lookIkInUse = true;
                }
                g_ikChainMan.PointArm("CTaskSimpleUseGun", 0, pPed, pPed, BONETAG_R_UPPERARM, &offset, armIKAimRate,
                                      armIKBlendTime, 100.0f);
                if ((m_pWeaponInfo->m_nFlags & WEAPONINFO_TWIN_PISTOL) && !pPed->m_nPedFlags.bLeftArmBlocked)
                    g_ikChainMan.PointArm("CTaskSimpleUseGun", 1, pPed, pPed, BONETAG_R_UPPERARM, &offset, armIKAimRate,
                                          armIKBlendTime, 100.0f);
            }
            m_armIkInUse = true;
        }
    }
    else if (m_vecCoords.x != 0.0f && m_vecCoords.y != 0.0f)
        pPed->m_ik.PointGunAtPosition(m_vecCoords, m_pAnim->GetBlendAmount());
    else if (pPed->IsPlayer() == true)
        pPed->m_ik.PointGunInDirection(pPed->m_fCurrentHeading, pPed->GetPlayerData()->m_fLookPitch, false,
                                       m_pAnim->GetBlendAmount());
    else
        pPed->m_ik.PointGunInDirection(pPed->m_fLookHeading, 0.0f, false, m_pAnim->GetBlendAmount());
    if ((m_pWeaponInfo->m_nFlags & WEAPONINFO_TWIN_PISTOL) && pPed->m_nPedFlags.bLeftArmBlocked &&
        g_ikChainMan.IsArmPointing(1, pPed))
        g_ikChainMan.AbortPointArm(1, pPed, 250);
}

void CTaskSimpleUseGun::FinishGunAnimCB(CAnimBlendAssociation *pAnim, void *pData)
{
    CTaskSimpleUseGun *pFightTask = (CTaskSimpleUseGun *)pData;
    if (pFightTask->m_nBurstShots > 0 &&
        (pAnim->GetAnimId() == ANIM_WEAPON_RELOAD || pAnim->GetAnimId() == ANIM_WEAPON_RELOAD_CROUCH) &&
        pFightTask->m_nLastCommand == GCOMMAND_RELOAD)
    {
        if (pFightTask->m_nNextCommand <= GCOMMAND_PISTOLWHIP)
            pFightTask->m_nNextCommand = GCOMMAND_RELOAD;
    }
    if (pFightTask->m_pAnim == pAnim)
        pFightTask->m_pAnim = NULL;
}

uint32 CTaskSimpleGunControl::DEFAULT_GUN_ATTACK_PERIOD = 2000;

CTaskSimpleGunControl::CTaskSimpleGunControl(CEntity *pTargetEntity, const CVector *pTargetPos,
                                             const CVector *pMoveTarget, int8 nFiringTask, int16 nBurstLength,
                                             int32 nDuration)
    : CTaskSimple(),
      m_pTargetEntity(NULL),
      m_vecTargetPos(0.0f, 0.0f, 0.0f),
      m_vecMoveTarget(0.0f, 0.0f, 0.0f)
{
    m_bIsFinished = false;
    m_pTargetEntity = pTargetEntity;
    if (m_pTargetEntity)
        REGREF(m_pTargetEntity, &m_pTargetEntity);
    if (pTargetPos)
        m_vecTargetPos = *pTargetPos;
    if (pMoveTarget)
        m_vecMoveTarget = *pMoveTarget;
    m_nFiringTask = nFiringTask;
    m_nBurstLength = nBurstLength;
    m_fAttackFreq = 1.0f;
    m_nNextAttackTime = 0;
    m_nDuration = nDuration;
    m_bFirstTime = true;
    m_bBlockedLOS = false;
}

CTaskSimpleGunControl::~CTaskSimpleGunControl()
{
    if (m_pTargetEntity)
        m_pTargetEntity->CleanUpOldReference(&m_pTargetEntity);
}

bool CTaskSimpleGunControl::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    if (iPriority == ABORT_PRIORITY_URGENT && pEvent &&
        (pEvent->GetEventPriority() < E_PRIORITY_PED_LIKE ||
         (pEvent->GetEventType() >= CEventTypes::EVENT_VEHICLE_COLLISION &&
          pEvent->GetEventType() <= CEventTypes::EVENT_BUILDING_COLLISION)))
        return false;
    if (pPed->GetPedIntelligence()->GetTaskUseGun())
    {
        uint8 nFrames = 10;
        if (iPriority == ABORT_PRIORITY_URGENT)
            nFrames = 2;
        ((CTaskSimpleUseGun *)pPed->GetPedIntelligence()->GetTaskSecondaryAttack())->StartCountDown(nFrames, false);
    }
    if (pPed->m_nPedFlags.bIsDucking && pPed->GetPedIntelligence()->GetTaskDuck(true))
        pPed->GetPedIntelligence()->GetTaskDuck(true)->ForceStopMove();
    return true;
}

bool CTaskSimpleGunControl::ProcessPed(CPed *pPed)
{
    CTaskSimpleUseGun *pTaskUseGun;
    if (m_bIsFinished)
    {
        if (pTaskUseGun = pPed->GetPedIntelligence()->GetTaskUseGun())
            pTaskUseGun->StartCountDown(4, true);
        if (pPed->m_nPedFlags.bIsDucking && pPed->GetPedIntelligence()->GetTaskDuck(true))
            pPed->GetPedIntelligence()->GetTaskDuck(true)->ForceStopMove();
        return true;
    }
    pPed->SetMoveState(PEDMOVE_STILL);
    int16 nCommand = GCOMMAND_NONE;
    bool bMonitorFiring = false;
    if (m_nFiringTask < FTASK_END)
    {
        if (pPed->GetPedIntelligence()->GetTaskSecondaryAttack() == NULL)
        {
            pPed->GetPedIntelligence()->AddTaskSecondaryAttack(
                new CTaskSimpleUseGun(m_pTargetEntity, m_vecTargetPos, GCOMMAND_AIM, m_nBurstLength, m_bAimImmediate));
            m_nNextAttackTime = 0;
            m_bFirstTime = false;
            m_bAimImmediate = false;
        }
        else if (pPed->GetPedIntelligence()->GetTaskSecondaryAttack()->GetTaskType() != CTaskTypes::TASK_SIMPLE_USE_GUN)
        {
            pPed->GetPedIntelligence()->GetTaskSecondaryAttack()->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL);
            return false;
        }
        else if (m_bFirstTime)
        {
            m_nNextAttackTime = 0;
            m_bFirstTime = false;
            CTaskSimpleUseGun *pTaskUseGun = (CTaskSimpleUseGun *)pPed->GetPedIntelligence()->GetTaskSecondaryAttack();
            pTaskUseGun->Reset(pPed, m_pTargetEntity, m_vecTargetPos, GCOMMAND_AIM, m_nBurstLength);
        }
    }
    pTaskUseGun = pPed->GetPedIntelligence()->GetTaskUseGun();
    if ((pPed->GetPedType() >= PEDTYPE_GANG1 && pPed->GetPedType() <= PEDTYPE_GANG9) ||
        (pPed->GetPedType() == PEDTYPE_COP && pPed->GetMoveState() == PEDMOVE_STILL &&
         pPed->m_eMoveStateAnim == PEDMOVE_STILL && pTaskUseGun && pTaskUseGun->GetWeaponInfo() &&
         (pTaskUseGun->GetWeaponInfo()->m_nFlags & WEAPONINFO_AIMWITHARM)))
    {
        CAnimBlendAssociation *pSpecialIdle =
            RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_STD_GANG_WEAPON_IDLE);
        if (pSpecialIdle == NULL || (pSpecialIdle->GetBlendAmount() < 1.0f && pSpecialIdle->GetBlendDelta() <= 0.0f))
            CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_GANG_WEAPON_IDLE, 4.0f);
    }
    if (pTaskUseGun)
        m_bBlockedLOS = pTaskUseGun->IsLineOfSightBlocked();
    CWeaponInfo *pWeaponInfo = NULL;
    if (pTaskUseGun)
        pWeaponInfo = pTaskUseGun->GetWeaponInfo();
    if (pWeaponInfo == NULL)
        pWeaponInfo = CWeaponInfo::GetWeaponInfo(pPed->GetWeapon()->GetWeaponType(), pPed->GetWeaponSkill());
    if (pPed->GetWeapon()->GetWeaponState() == WEAPONSTATE_RELOADING && (pWeaponInfo->m_nFlags & WEAPONINFO_RELOAD))
        nCommand = GCOMMAND_RELOAD;
    else
    {
        switch (m_nFiringTask)
        {
        case FTASK_AIM:
            nCommand = GCOMMAND_AIM;
            break;
        case FTASK_FIRE_1_BURST:
        case FTASK_FIRE_1_THEN_AIM:
            if (m_nNextAttackTime == 0)
                nCommand = GCOMMAND_FIREBURST;
            else
            {
                nCommand = GCOMMAND_AIM;
                if (m_nFiringTask == FTASK_FIRE_1_BURST)
                    bMonitorFiring = true;
            }
            break;
        case FTASK_FIRE_RANDOM_BURSTS:
            if (CTimer::GetTimeInMilliseconds() >= m_nNextAttackTime)
            {
                m_nNextAttackTime = 0xffffffff;  // a burst is on: the next one is timed once it ends
                m_nBurstLength = pWeaponInfo->GetWeaponAmmo();
                if (m_nBurstLength > 1 && pPed->m_nShootRate < 100)
                {
                    m_nBurstLength = MIN(m_nBurstLength, pPed->m_nShootRate * 4 / 30);
                    m_nBurstLength = MAX(1, m_nBurstLength - CGeneral::GetRandomNumberInRange(0, 2));
                }
                if (pTaskUseGun)
                    pTaskUseGun->SetBurstLength(m_nBurstLength);
                nCommand = GCOMMAND_FIREBURST;
            }
            else
            {
                if (m_nNextAttackTime == 0xffffffff && pTaskUseGun &&
                    pTaskUseGun->GetCurrentCommand() != GCOMMAND_FIREBURST)
                    m_nNextAttackTime = 0;
                nCommand = GCOMMAND_AIM;
            }
            break;
        case FTASK_FIRE_CLIP:
            if (pTaskUseGun && pTaskUseGun->GetCurrentCommand() == GCOMMAND_RELOAD)
            {
                m_nFiringTask = FTASK_END;
                nCommand = GCOMMAND_END_LEISURE;
            }
            else
                nCommand = GCOMMAND_FIREBURST;
            break;
        case FTASK_FIRE_CONTINUOUS:
            nCommand = GCOMMAND_FIREBURST;
            break;
        case FTASK_END:
            nCommand = GCOMMAND_END_LEISURE;
            bMonitorFiring = true;
            break;
        }
    }
    if (m_nDuration >= 0)
        m_nDuration = MAX(0, m_nDuration - (int32)CTimer::GetTimeElapsedInMilliseconds());
    if (bMonitorFiring || m_nDuration == 0)
    {
        if (pTaskUseGun == NULL)
            m_bIsFinished = true;
        else if (m_nFiringTask == FTASK_END && pTaskUseGun->GetIsFinished())
            m_bIsFinished = true;
        else if (pTaskUseGun->GetDoneFiring())
        {
            pTaskUseGun->StartCountDown(2, false);
            m_bIsFinished = true;
        }
        if (m_bIsFinished)
        {
            if (pPed->m_nPedFlags.bIsDucking && pPed->GetPedIntelligence()->GetTaskDuck(true))
                pPed->GetPedIntelligence()->GetTaskDuck(true)->ForceStopMove();
            return true;
        }
        if (m_nDuration == 0 && pTaskUseGun)
        {
            m_nFiringTask = FTASK_END;
            pTaskUseGun->ControlGun(pPed, m_pTargetEntity, GCOMMAND_END_LEISURE);
        }
    }
    if (m_nNextAttackTime == 0)
    {
        m_nNextAttackTime = DEFAULT_GUN_ATTACK_PERIOD;
        if (pWeaponInfo->GetWeaponFireType() == FIRETYPE_PROJECTILE)
            m_nNextAttackTime *= 2;
        m_nNextAttackTime = m_nNextAttackTime * CGeneral::GetRandomNumberInRange(0.75f, 1.25f) /
                            (m_fAttackFreq * pPed->m_nShootRate / 25.0f);
        m_nNextAttackTime += CTimer::GetTimeInMilliseconds();
    }
    bool bMoveBackBecauseOfBlockedPoint = false;
    if (nCommand == GCOMMAND_FIREBURST && CTaskSimpleUseGun::RequirePistolWhip(pPed, m_pTargetEntity))
        nCommand = GCOMMAND_PISTOLWHIP;
    else if ((pPed->m_nPedFlags.bIsDucking && pPed->m_nPedFlags.bDuckRightArmBlocked) ||
             (!pPed->m_nPedFlags.bIsDucking && pPed->m_nPedFlags.bRightArmBlocked))
    {
        nCommand = GCOMMAND_AIM;
        bMoveBackBecauseOfBlockedPoint = true;
    }
    if (pTaskUseGun)
        pTaskUseGun->ControlGun(pPed, m_pTargetEntity, nCommand);
    if (m_pTargetEntity || m_vecTargetPos.x != 0.0f || m_vecTargetPos.y != 0.0f)
    {
        CVector vecDir;
        if (m_pTargetEntity)
            vecDir = m_pTargetEntity->GetPosition() - pPed->GetPosition();
        else
            vecDir = m_vecTargetPos - pPed->GetPosition();
        pPed->m_fDesiredHeading = CMaths::ATan2(-vecDir.x, vecDir.y);
        float fDistSqr = vecDir.MagnitudeSqr();
        if (pTaskUseGun &&
            ((fDistSqr < 6.0f && (pTaskUseGun->GetCurrentCommand() != GCOMMAND_FIREBURST ||
                                  pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_MOVEFIRE))) ||
             bMoveBackBecauseOfBlockedPoint) &&
            !pPed->m_nPedFlags.bStayInSamePlace)
        {
            CVector2D vecMove(0.0f, 1.0f);
            pTaskUseGun->ControlGunMove(&vecMove);
        }
        else if (m_pTargetEntity && !pPed->m_nPedFlags.bIgnoreWeaponRange &&
                 fDistSqr > pWeaponInfo->GetWeaponRange() * pWeaponInfo->GetWeaponRange())
            m_nDuration = 0;
    }
    return false;
}

void CTaskSimpleGunControl::ChangeFiringTask(int8 nFiringTask, CEntity *pTargetEntity, CVector *pTargetPos,
                                             CVector *pMoveTarget)
{
    if (m_nFiringTask != nFiringTask)
    {
        m_nFiringTask = nFiringTask;
        m_nNextAttackTime = 0;
    }
    if (pTargetEntity)
    {
        if (m_pTargetEntity && m_pTargetEntity != pTargetEntity)
            m_pTargetEntity->CleanUpOldReference(&m_pTargetEntity);
        m_pTargetEntity = pTargetEntity;
        REGREF(m_pTargetEntity, &m_pTargetEntity);
    }
    if (pTargetPos)
        m_vecTargetPos = *pTargetPos;
    if (pMoveTarget)
        m_vecMoveTarget = *pMoveTarget;
}

CTaskSimpleThrowProjectile::CTaskSimpleThrowProjectile(CEntity *pTargetEntity, CVector vecTargetPos)
    : CTaskSimple(),
      m_bIsFinished(false),
      m_bStartThrowFinished(false),
      m_bButtonReleased(false),
      m_pAnim(NULL),
      m_pTargetEntity(pTargetEntity),
      m_vecTargetPos(vecTargetPos)
{
    if (m_pTargetEntity)
        REGREF(m_pTargetEntity, &m_pTargetEntity);
    m_nButtonCounter = CTimer::GetTimeInMilliseconds();
}

CTaskSimpleThrowProjectile::~CTaskSimpleThrowProjectile()
{
    if (m_pAnim)
    {
        m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
        m_pAnim = NULL;
    }
    if (m_pTargetEntity)
        m_pTargetEntity->CleanUpOldReference(&m_pTargetEntity);
}

bool CTaskSimpleThrowProjectile::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    if (iPriority == ABORT_PRIORITY_IMMEDIATE)
    {
        if (m_pAnim)
        {
            m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
            m_pAnim->SetBlendDelta(-1000.0f);
            m_pAnim = NULL;
        }
        return true;
    }
    if (pEvent && pEvent->GetEventType() == CEventTypes::EVENT_DAMAGE)
    {
        if ((((CEventDamage *)pEvent)->HasKilledPed() && ((CEventDamage *)pEvent)->m_bWitnessedFirstHand) ||
            ((CEventDamage *)pEvent)->GetFallDown())
        {
            if (m_pAnim)
            {
                m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
                m_pAnim->SetBlendDelta(-4.0f);
                m_pAnim = NULL;
            }
            m_bIsFinished = true;
        }
    }
    return true;
}

bool CTaskSimpleThrowProjectile::ProcessPed(CPed *pPed)
{
    CWeaponInfo *pWeaponInfo = CWeaponInfo::GetWeaponInfo(pPed->GetWeapon()->GetWeaponType(), WEAPONSKILL_STD);
    if (m_bIsFinished)
        return true;

    if (!pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_THROW))
        return true;

    if (m_pAnim)
    {
        if (m_pAnim->GetAnimId() == ANIM_WEAPON_THROW_LO || m_pAnim->GetAnimId() == ANIM_WEAPON_THROW_HI)
        {
            float fFireTime = pWeaponInfo->GetAnimFireTime(m_pAnim->GetAnimId() == ANIM_WEAPON_THROW_HI);
            if (m_pAnim->GetCurrentTime() > fFireTime &&
                m_pAnim->GetCurrentTime() - m_pAnim->GetTimeStep() <= fFireTime &&
                m_pAnim->IsFlagSet(ABA_FLAG_ISPLAYING))
            {
                if (pPed->IsPlayer())
                {
                    if (!m_bButtonReleased)
                        m_nButtonCounter = CTimer::GetTimeInMilliseconds() - m_nButtonCounter;
                    if (m_nButtonCounter > THROW_BUTTON_HOLD_MAX_MS)
                        m_nButtonCounter = THROW_BUTTON_HOLD_MAX_MS;
                    pPed->GetPlayerData()->m_fAttackButtonCounter = m_nButtonCounter * 50.0f / 1000.0f;
                }

                if (m_pTargetEntity)
                    m_vecTargetPos = m_pTargetEntity->GetPosition();

                CVector vec = pWeaponInfo->GetWeaponFireOffset();
                RpHAnimHierarchy *pHierarchy = GetAnimHierarchyFromSkinClump((RpClump *)pPed->m_pRwObject);
                int32 nBone = RpHAnimIDGetIndex(pHierarchy, pPed->m_aPedFrames[PED_HANDR]->boneTag);
                RwMatrix *pMatrix = RpHAnimHierarchyGetMatrixArray(pHierarchy) + nBone;
                RwV3dTransformPoints(&vec, &vec, 1, pMatrix);

                if (m_vecTargetPos != CVector(0.0f, 0.0f, 0.0f))
                    pPed->GetWeapon()->Fire(pPed, &vec, &vec, NULL, &m_vecTargetPos, NULL);
                else
                    pPed->GetWeapon()->Fire(pPed, &vec, &vec, NULL, NULL, NULL);
            }
        }
    }
    else
        StartAnim(pPed);
    return false;
}

bool CTaskSimpleThrowProjectile::ControlThrow(bool bButtonReleased, CEntity *pEntity, CVector *pVecCoords)
{
    if (m_bIsFinished)
        return true;
    if (bButtonReleased && !m_bButtonReleased)
    {
        m_nButtonCounter = CTimer::GetTimeInMilliseconds() - m_nButtonCounter;
        m_bButtonReleased = true;
    }
    if (pEntity && m_pTargetEntity != pEntity)
    {
        TIDYREF(m_pTargetEntity, &m_pTargetEntity);
        m_pTargetEntity = pEntity;
        REGREF(m_pTargetEntity, &m_pTargetEntity);
    }
    if (pVecCoords)
        m_vecTargetPos = *pVecCoords;
    return false;
}

void CTaskSimpleThrowProjectile::StartAnim(CPed *pPed)
{
    CWeaponInfo *pWeaponInfo = CWeaponInfo::GetWeaponInfo(pPed->GetWeapon()->GetWeaponType(), WEAPONSKILL_STD);

    if (!m_bStartThrowFinished)
        m_pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, pWeaponInfo->GetAnimGroup(),
                                               ANIM_WEAPON_THROW_START, 16.0f);
    else if ((m_pTargetEntity && (m_pTargetEntity->GetPosition() - pPed->GetPosition()).MagnitudeSqr() > 100.0f) ||
             (m_vecTargetPos != CVector(0.0f, 0.0f, 0.0f) &&
              (m_vecTargetPos - pPed->GetPosition()).MagnitudeSqr() > 100.0f) ||
             (!m_bButtonReleased && pPed->GetWeapon()->GetWeaponType() != WEAPONTYPE_REMOTE_SATCHEL_CHARGE))
        m_pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, pWeaponInfo->GetAnimGroup(),
                                               ANIM_WEAPON_THROW_HI, 1000.0f);
    else
        m_pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, pWeaponInfo->GetAnimGroup(),
                                               ANIM_WEAPON_THROW_LO, 1000.0f);

    m_pAnim->SetFinishCallback(FinishAnimThrowProjectileCB, this);
}

void CTaskSimpleThrowProjectile::FinishAnimThrowProjectileCB(CAnimBlendAssociation *pAnim, void *pData)
{
    CTaskSimpleThrowProjectile *pTask = (CTaskSimpleThrowProjectile *)pData;
    if (!pTask->m_bStartThrowFinished)
        pTask->m_bStartThrowFinished = true;
    else
        pTask->m_bIsFinished = true;
    pTask->m_pAnim = NULL;
}

CTaskSimpleThrowControl::CTaskSimpleThrowControl(CEntity *pTargetEntity, const CVector *pTargetPos)
    : CTaskSimple(),
      m_pTargetEntity(pTargetEntity),
      m_vecTargetPos(0.0f, 0.0f, 0.0f)
{
    m_bIsFinished = false;
    m_bStartedThrowTask = false;

    if (m_pTargetEntity)
        REGREF(m_pTargetEntity, &m_pTargetEntity);
    if (pTargetPos)
        m_vecTargetPos = *pTargetPos;
}

CTaskSimpleThrowControl::~CTaskSimpleThrowControl()
{
    if (m_pTargetEntity)
        m_pTargetEntity->CleanUpOldReference(&m_pTargetEntity);
}

bool CTaskSimpleThrowControl::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    if (pPed->GetPedIntelligence()->GetTaskThrow())
        return pPed->GetPedIntelligence()->GetTaskSecondaryAttack()->MakeAbortable(pPed, iPriority, pEvent);
    return true;
}

bool CTaskSimpleThrowControl::ProcessPed(CPed *pPed)
{
    if (m_bIsFinished)
        return true;

    pPed->SetMoveState(PEDMOVE_STILL);

    if (pPed->GetPedIntelligence()->GetTaskSecondaryAttack() == NULL)
    {
        if (m_bStartedThrowTask)
            return true;

        pPed->GetPedIntelligence()->AddTaskSecondaryAttack(
            new CTaskSimpleThrowProjectile(m_pTargetEntity, m_vecTargetPos));
        m_bStartedThrowTask = true;
    }
    else if (pPed->GetPedIntelligence()->GetTaskSecondaryAttack()->GetTaskType() != CTaskTypes::TASK_SIMPLE_THROW)
    {
        pPed->GetPedIntelligence()->GetTaskSecondaryAttack()->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL);
        return false;
    }

    CTaskSimpleThrowProjectile *pTaskThrow = pPed->GetPedIntelligence()->GetTaskThrow();
    CVector *pVecTarget = NULL;
    if (m_vecTargetPos != CVector(0.0f, 0.0f, 0.0f))
        pVecTarget = &m_vecTargetPos;

    CVector vecDir;
    if (m_pTargetEntity || pVecTarget)
    {
        if (m_pTargetEntity)
            vecDir = m_pTargetEntity->GetPosition() - pPed->GetPosition();
        else
            vecDir = m_vecTargetPos - pPed->GetPosition();
        pPed->m_fDesiredHeading = CMaths::ATan2(-vecDir.x, vecDir.y);
    }

    if (m_bStartedThrowTask)
        return pTaskThrow->ControlThrow(false, NULL, pVecTarget);
    return false;
}

CTaskSimpleBeKickedOnGround::CTaskSimpleBeKickedOnGround()
    : CTaskSimple(),
      m_bIsFinished(false),
      m_pAnim(NULL)
{
}

CTaskSimpleBeKickedOnGround::~CTaskSimpleBeKickedOnGround()
{
    if (m_pAnim)
    {
        m_pAnim->SetBlendDelta(-4.0f);
        m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
    }
}

bool CTaskSimpleBeKickedOnGround::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    if (iPriority == ABORT_PRIORITY_URGENT || iPriority == ABORT_PRIORITY_IMMEDIATE)
    {
        if (m_pAnim)
        {
            m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
            m_pAnim = NULL;
        }
        return true;
    }
    if (m_pAnim)
    {
        m_pAnim->SetFlag(ABA_FLAG_ISBLENDAUTOREMOVE);
        m_pAnim->SetBlendDelta(-4.0f);
    }
    return false;
}

void CTaskSimpleBeKickedOnGround::FinishAnimBeKickedOnGroundCB(CAnimBlendAssociation *pAnim, void *pData)
{
    CTaskSimpleBeKickedOnGround *pTask = (CTaskSimpleBeKickedOnGround *)pData;
    pTask->m_pAnim = NULL;
    pTask->m_bIsFinished = true;
}

void CTaskSimpleBeKickedOnGround::StartAnim(CPed *pPed)
{
    int iCurrentAnimId;
    if (CLocalisation::KickingWhenDown())
    {
        iCurrentAnimId = RpAnimBlendClumpGetFirstAssociation((RpClump *)pPed->m_pRwObject, ABA_FLAG_USER4) == NULL
                             ? ANIM_STD_HIT_FLOOR
                             : ANIM_STD_HIT_FLOOR_FRONT;
        m_pAnim =
            CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED, (AnimationId)iCurrentAnimId, 8.0f);
        m_pAnim->SetCurrentTime(0.0f);
        m_pAnim->SetFlag(ABA_FLAG_ISPLAYING);
        m_pAnim->ClearFlag(ABA_FLAG_ISFINISHAUTOREMOVE);
        // the head's position is computed and not used
        if (CLocalisation::KickingWhenDown())
        {
            CVector vec(0.0f, 0.0f, 0.0f);
            RpHAnimHierarchy *pHierarchy = GetAnimHierarchyFromSkinClump((RpClump *)pPed->m_pRwObject);
            int32 nBone = RpHAnimIDGetIndex(pHierarchy, pPed->m_aPedFrames[PED_HEAD]->boneTag);
            RwMatrix *pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[nBone];
            RwV3dTransformPoints(&vec, &vec, 1, pMatrix);
        }
        m_pAnim->SetFinishCallback(FinishAnimBeKickedOnGroundCB, this);
    }
    else
        m_bIsFinished = true;
}

bool CTaskSimpleBeKickedOnGround::ProcessPed(CPed *pPed)
{
    if (m_bIsFinished)
        return true;
    if (m_pAnim)
        return false;
    StartAnim(pPed);
    return false;
}

CTaskSimpleBeHitWhileMoving::CTaskSimpleBeHitWhileMoving(int nHitLevel, int nDir)
    : CTaskSimple(),
      m_bIsFinished(false),
      m_nHitLevel(nHitLevel),
      m_nDirn(nDir),
      m_pAnim(NULL)
{
}

CTaskSimpleBeHitWhileMoving::~CTaskSimpleBeHitWhileMoving()
{
    if (m_pAnim)
    {
        m_pAnim->SetBlendDelta(-4.0f);
        m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
    }
}

bool CTaskSimpleBeHitWhileMoving::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    if (iPriority == ABORT_PRIORITY_URGENT || iPriority == ABORT_PRIORITY_IMMEDIATE)
    {
        if (m_pAnim)
        {
            m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
            m_pAnim = NULL;
        }
        return true;
    }
    if (m_pAnim)
    {
        m_pAnim->SetFlag(ABA_FLAG_ISBLENDAUTOREMOVE);
        m_pAnim->SetBlendDelta(-4.0f);
    }
    return false;
}

void CTaskSimpleBeHitWhileMoving::FinishAnimBeHitWhileMovingCB(CAnimBlendAssociation *pAnim, void *pData)
{
    CTaskSimpleBeHitWhileMoving *pTask = (CTaskSimpleBeHitWhileMoving *)pData;
    pTask->m_pAnim = NULL;
    pTask->m_bIsFinished = true;
}

void CTaskSimpleBeHitWhileMoving::StartAnim(CPed *pPed)
{
    AnimationId nAnim;
    int iCurrentAnimId;
    if ((m_nHitLevel == MHIT_LEVEL_HIGH_LONG || m_nHitLevel == MHIT_LEVEL_GROUND) &&
        ((!pPed->IsPlayer() && (CGeneral::GetRandomNumber() & 1)) || (CGeneral::GetRandomNumber() & 7) == 0))
    {
        bool bFall = true;
        switch (m_nDirn)
        {
        case 1:
            nAnim = ANIM_STD_HIGHIMPACT_LEFT;
            break;
        case 2:
            if (CGeneral::GetRandomNumber() & 1)
            {
                nAnim = ANIM_STD_HIT_BACK;
                bFall = false;
            }
            else
                nAnim = ANIM_STD_HIGHIMPACT_BACK;
            break;
        case 3:
            nAnim = ANIM_STD_HIGHIMPACT_RIGHT;
            break;
        default:
            if (m_nHitLevel == MHIT_LEVEL_GROUND)
                nAnim = ANIM_STD_KO_SHOT_STOMACH;
            else if (CGeneral::GetRandomNumber() & 1)
            {
                nAnim = ANIM_STD_HIT_WALK;
                bFall = false;
            }
            else if (CGeneral::GetRandomNumber() & 1)
            {
                nAnim = ANIM_STD_HIT_FRONT;
                bFall = false;
            }
            else
                nAnim = ANIM_STD_KO_SHOT_FACE;
            break;
        }
        if (bFall)
        {
            if (pPed->m_pAttachToEntity == NULL)
            {
                pPed->ClearLookFlag();
                pPed->ClearAimFlag();
                CAnimBlendAssociation *pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, nAnim);
                if (pAnim)
                {
                    pAnim->SetCurrentTime(0.0f);
                    pAnim->SetBlendAmount(0.0f);
                    pAnim->SetBlendDelta(8.0f);
                    pAnim->SetFlag(ABA_FLAG_ISPLAYING);
                }
                else
                    m_pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED, nAnim, 8.0f);
                if (pPed->IsPlayer() == true && pAnim)
                {
                    if (pAnim->GetAnimId() == ANIM_STD_ROLLOUT_LHS || pAnim->GetAnimId() == ANIM_STD_ROLLOUT_RHS)
                        pPed->m_nUnconsciousTimer = CTimer::GetTimeInMilliseconds() + pAnim->GetTotalTime() * 1000.0f -
                                                    pAnim->GetCurrentTime() * 1000.0f + 100.0f;
                    else
                        pPed->m_nUnconsciousTimer =
                            CTimer::GetTimeInMilliseconds() + pAnim->GetTotalTime() * 1000.0f + 500.0f;
                }
                else if (pAnim)
                    pPed->m_nUnconsciousTimer = CTimer::GetTimeInMilliseconds() + pAnim->GetTotalTime() * 1000.0f +
                                                500.0f + (pPed->RandomSeed + CTimer::m_FrameCounter) % 1000;
                else
                    pPed->m_nUnconsciousTimer =
                        CTimer::GetTimeInMilliseconds() + (pPed->RandomSeed + CTimer::m_FrameCounter) % 1000 + 1000;
            }
        }
        else
        {
            m_pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, nAnim);
            if (m_pAnim == NULL || m_pAnim->GetBlendDelta() < 0.0f)
                m_pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED, nAnim, 8.0f);
            m_pAnim->SetCurrentTime(0.0f);
            m_pAnim->SetFlag(ABA_FLAG_ISPLAYING);
            m_pAnim->SetFlag(ABA_FLAG_ISFINISHAUTOREMOVE);
        }
    }
    else if (!pPed->IsPlayer() && (CGeneral::GetRandomNumber() & 1) == 0)
    {
        // nTime is never used, so only the rand() call is left (the DWARF gives the range)
        uint32 nTime = CGeneral::GetRandomNumberInRange(1000, 3000);
    }
    else
    {
        switch (m_nDirn)
        {
        case 1:
            iCurrentAnimId = ANIM_STD_HITBYGUN_LEFT;
            break;
        case 2:
            iCurrentAnimId = ANIM_STD_HITBYGUN_BACK;
            break;
        case 3:
            iCurrentAnimId = ANIM_STD_HITBYGUN_RIGHT;
            break;
        default:
            iCurrentAnimId = ANIM_STD_HITBYGUN_FRONT;
            break;
        }
        m_pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, iCurrentAnimId);
        if (m_pAnim == NULL || m_pAnim->GetBlendDelta() < 0.0f)
            m_pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED,
                                                   (AnimationId)iCurrentAnimId, 8.0f);
        m_pAnim->SetCurrentTime(0.0f);
        m_pAnim->SetFlag(ABA_FLAG_ISPLAYING);
        m_pAnim->SetFlag(ABA_FLAG_ISFINISHAUTOREMOVE);
    }
    m_pAnim->SetFinishCallback(FinishAnimBeHitWhileMovingCB, this);
}

bool CTaskSimpleBeHitWhileMoving::ProcessPed(CPed *pPed)
{
    if (m_bIsFinished)
        return true;
    if (m_pAnim)
        return false;
    StartAnim(pPed);
    return false;
}

CTaskSimpleChoking::CTaskSimpleChoking(CPed *pAttacker, bool8 isTeargas)
    : CTaskSimple(),
      m_pAttacker(pAttacker),
      m_pAnim(NULL),
      m_bIsTeargas(isTeargas),
      m_bIsFinished(false)
{
    if (m_pAttacker)
        REGREF(m_pAttacker, (CEntity **)&m_pAttacker);
    m_nTimeRemaining = CGeneral::GetRandomNumberInRange(1000, 2000);
    m_nTimeStarted = CTimer::GetTimeInMilliseconds();
}

CTaskSimpleChoking::~CTaskSimpleChoking()
{
    if (m_pAnim)
    {
        m_pAnim->SetBlendDelta(-4.0f);
        m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
    }
    if (m_pAttacker)
        m_pAttacker->CleanUpOldReference((CEntity **)&m_pAttacker);
}

bool CTaskSimpleChoking::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    if (iPriority == ABORT_PRIORITY_URGENT || iPriority == ABORT_PRIORITY_IMMEDIATE)
    {
        if (pEvent && pEvent->GetEventPriority() < E_PRIORITY_BUILDING_COLLISION)
            return false;
        if (m_pAnim)
        {
            m_pAnim->SetBlendDelta(-4.0f);
            m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
            m_pAnim = NULL;
        }
        m_bIsFinished = true;
        return true;
    }
    if (m_pAnim)
    {
        m_pAnim->SetFlag(ABA_FLAG_ISBLENDAUTOREMOVE);
        m_pAnim->SetBlendDelta(-4.0f);
        m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
        m_pAnim = NULL;
    }
    return true;
}

void CTaskSimpleChoking::DeleteAnimChokeCB(CAnimBlendAssociation *pAnim, void *pData)
{
    CTaskSimpleChoking *pTask = (CTaskSimpleChoking *)pData;
    pTask->m_pAnim = NULL;
    pTask->m_bIsFinished = true;
}

bool CTaskSimpleChoking::ProcessPed(CPed *pPed)
{
    if (m_bIsFinished)
        return true;
    if (m_pAttacker && !pPed->IsPlayer() && !m_bIsTeargas)
    {
        CVector vecDir = m_pAttacker->GetPosition() - pPed->GetPosition();
        if (DotProduct(vecDir, pPed->GetMatrix().GetForward()) > 0.0f)
            pPed->m_fDesiredHeading = CMaths::ATan2(-vecDir.x, vecDir.y);
    }
    m_nTimeRemaining = m_nTimeRemaining > CTimer::GetTimeElapsedInMilliseconds()
                           ? m_nTimeRemaining - CTimer::GetTimeElapsedInMilliseconds()
                           : 0;
    if (m_pAnim == NULL)
    {
        m_pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_CHOKING_GAS, 4.0f);
        m_pAnim->SetFinishCallback(DeleteAnimChokeCB, this);
        m_pAnim->SetSpeed(CGeneral::GetRandomNumberInRange(0.75f, 1.0f));
    }
    else if (m_nTimeRemaining == 0)
    {
        if (m_pAnim->GetAnimId() == ANIM_STD_CHOKING_GAS)
        {
            m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
            m_pAnim =
                CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_IDLE_TIRED, 4.0f);
            m_pAnim->SetFinishCallback(DeleteAnimChokeCB, this);
            m_nTimeRemaining = CTimer::GetTimeInMilliseconds() - m_nTimeStarted;
            m_nTimeRemaining = m_nTimeRemaining < CGeneral::GetRandomNumberInRange(8000, 12000)
                                   ? m_nTimeRemaining
                                   : CGeneral::GetRandomNumberInRange(8000, 12000);
        }
        else
        {
            m_pAnim->SetBlendDelta(-4.0f);
            m_pAnim->SetFlag(ABA_FLAG_ISBLENDAUTOREMOVE);
        }
    }
    pPed->Say(CONTEXT_GLOBAL_PAIN_COUGH, 0, 1.0f, false, false, false);
    return false;
}

void CTaskSimpleChoking::UpdateChoke(CPed *pPed, CPed *pAttacker, bool8 isTeargas)
{
    m_bIsTeargas = isTeargas;
    if (m_pAttacker != pAttacker)
    {
        TIDYREF(m_pAttacker, (CEntity **)&m_pAttacker);
        m_pAttacker = pAttacker;
        if (m_pAttacker)
            REGREF(m_pAttacker, (CEntity **)&m_pAttacker);
    }
    if (m_bIsFinished)
        m_bIsFinished = false;
    if (m_pAnim && m_pAnim->GetAnimId() != ANIM_STD_CHOKING_GAS)
    {
        m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
        m_pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_CHOKING_GAS, 4.0f);
        m_pAnim->SetFinishCallback(DeleteAnimChokeCB, this);
        m_pAnim->SetSpeed(CGeneral::GetRandomNumberInRange(0.8f, 1.1f));
        m_nTimeStarted = CTimer::GetTimeInMilliseconds() - m_nTimeRemaining;
    }
    m_nTimeRemaining = CGeneral::GetRandomNumberInRange(1000, 2000);
}

CTaskSimpleBeHit::CTaskSimpleBeHit(CPed *pAttacker, const ePedPieceTypes eHitZone, const int nDir, const int nHitPower)
    : CTaskSimple(),
      m_pAttacker(pAttacker),
      m_bIsFinished(false),
      m_bAnimAdded(false),
      m_nAnimId(ANIM_STD_NUM),
      m_nAnimGroup(ANIM_STD_PED),
      m_eHitZone(eHitZone),
      m_nHitPower(nHitPower),
      m_nDirn(nDir),
      m_pAnim(NULL)
{
    if (m_pAttacker)
        REGREF(m_pAttacker, (CEntity **)&m_pAttacker);
}

CTaskSimpleBeHit::~CTaskSimpleBeHit()
{
    if (m_pAnim)
    {
        m_pAnim->SetBlendDelta(-4.0f);
        m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
    }
    if (m_pAttacker)
        m_pAttacker->CleanUpOldReference((CEntity **)&m_pAttacker);
}

bool CTaskSimpleBeHit::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    if (iPriority == ABORT_PRIORITY_URGENT || iPriority == ABORT_PRIORITY_IMMEDIATE)
    {
        if (pEvent && pEvent->GetEventPriority() < E_PRIORITY_IN_WATER)
            return false;
        if (m_pAnim)
        {
            m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
            m_pAnim = NULL;
        }
        m_bIsFinished = true;
        return true;
    }
    if (m_pAnim && !m_pAnim->IsFlagSet(ABA_FLAG_ISPLAYING))
    {
        m_pAnim->SetFlag(ABA_FLAG_ISBLENDAUTOREMOVE);
        m_pAnim->SetBlendDelta(-4.0f);
    }
    return false;
}

void CTaskSimpleBeHit::FinishAnimBeHitCB(CAnimBlendAssociation *pAnim, void *pData)
{
    CTaskSimpleBeHit *pTask = (CTaskSimpleBeHit *)pData;
    pTask->m_pAnim = NULL;
    pTask->m_bIsFinished = true;
}

void CTaskSimpleBeHit::StartAnim(CPed *pPed)
{
    CTaskSimpleFight *pTaskFight;
    if (m_nAnimId == ANIM_STD_NUM)
    {
        if (m_nDirn == 0 && m_pAttacker &&
            (pTaskFight = m_pAttacker->GetPedIntelligence()->GetTaskFighting()) != NULL &&
            pTaskFight->GetCurrentCombo() >= MCOMBO_UNARMED_1 && pTaskFight->GetCurrentMove() <= MATTACK_3)
        {
            tMeleeComboSet &MeleeData =
                CTaskSimpleFight::m_aComboData[pTaskFight->GetCurrentCombo() - MCOMBO_UNARMED_1];
            m_nAnimId = (AnimationId)(ANIM_MELEE_HIT_1 + pTaskFight->GetCurrentMove());
            m_nAnimGroup = MeleeData.nAnimGroup;
        }
        else if (m_eHitZone == PED_SPHERE_CHEST)
            m_nAnimId = ANIM_STD_HIT_FRONT;
        else if (m_nDirn == 1)
            m_nAnimId = ANIM_STD_HIT_LEFT;
        else if (m_nDirn == 2)
            m_nAnimId = ANIM_STD_HIT_BACK;
        else if (m_nDirn == 3)
            m_nAnimId = ANIM_STD_HIT_RIGHT;
        else if (m_nHitPower > 5)
            m_nAnimId = ANIM_STD_HIT_WALK;
        else
            m_nAnimId = ANIM_STD_HIT_FRONT;
    }
    if (m_bAnimAdded)
    {
        m_pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, m_nAnimId);
        if (m_pAnim == NULL)
        {
            m_bIsFinished = true;
            return;
        }
    }
    else
    {
        m_pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, m_nAnimGroup, m_nAnimId, 8.0f);
        m_pAnim->SetCurrentTime(0.0f);
        m_bAnimAdded = true;
    }
    m_pAnim->SetFinishCallback(FinishAnimBeHitCB, this);
}

bool CTaskSimpleBeHit::ProcessPed(CPed *pPed)
{
    if (m_bIsFinished)
        return true;
    if (m_nDirn == 0 && m_pAttacker && !pPed->IsPlayer())
    {
        CVector vecDir = m_pAttacker->GetPosition() - pPed->GetPosition();
        pPed->m_fDesiredHeading = CMaths::ATan2(-vecDir.x, vecDir.y);
    }
    if (m_pAnim == NULL)
    {
        if (m_pAttacker && m_pAttacker->IsPlayer() && pPed->GetPedType() == PEDTYPE_GANG2)
        {
            pPed->DisablePedSpeech(1);
            pPed->EnablePedSpeech();
            if (pPed->Say(CONTEXT_GLOBAL_ATTACK_BY_PLAYER_LIKE, 1000, 1.0f, false, false, false) < 0)
                pPed->Say(CONTEXT_GLOBAL_PAIN_LOW, 0, 1.0f, false, false, false);
        }
        else
            pPed->Say(CONTEXT_GLOBAL_PAIN_LOW, 0, 1.0f, false, false, false);
        StartAnim(pPed);
    }
    return false;
}

CTaskComplexReactToAttack::CTaskComplexReactToAttack(const eWeaponType eWeaponUsed, CEntity *pInflictor, float fDamage,
                                                     const int iPedHitDir, const ePedPieceTypes eHitZone)
    : CTaskComplex(),
      m_bNewTarget(false),
      m_bHasAborted(false),
      m_eWeaponUsed(eWeaponUsed),
      m_pInflictor(pInflictor),
      m_fDamage(fDamage),
      m_iPedHitDir(iPedHitDir),
      m_eHitZone(eHitZone)
{
    if (m_pInflictor)
        REGREF(m_pInflictor, &m_pInflictor);
}

CTaskComplexReactToAttack::~CTaskComplexReactToAttack()
{
    if (m_pInflictor)
        m_pInflictor->CleanUpOldReference(&m_pInflictor);
}

bool CTaskComplexReactToAttack::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    if (m_bHasAborted)
        return true;
    if (iPriority == ABORT_PRIORITY_URGENT || iPriority == ABORT_PRIORITY_IMMEDIATE)
    {
        m_bHasAborted = m_pSubTask->MakeAbortable(pPed, iPriority, pEvent);
        return m_bHasAborted;
    }
    return false;
}

CTask *CTaskComplexReactToAttack::CreateNextSubTask(CPed *pPed)
{
    if (m_bHasAborted)
        return NULL;
    CTask *p = NULL;
    switch (m_pSubTask->GetTaskType())
    {
    case CTaskTypes::TASK_SIMPLE_BE_HIT:
    case CTaskTypes::TASK_COMPLEX_FALL_AND_GET_UP:
    case CTaskTypes::TASK_NONE:
        p = CreateSubTask(CTaskTypes::TASK_FINISHED);
        break;
    default:
        break;
    }
    return p;
}

CTask *CTaskComplexReactToAttack::CreateFirstSubTask(CPed *pPed)
{
    m_bNewTarget = false;
    CTask *pFirstSubTask = NULL;

    if (pPed->IsPlayer() && m_eWeaponUsed >= WEAPONTYPE_DILDO1)
    {
        CPad *pPad = CPad::GetPad(0);
        if (pPad->DisablePlayerControls == 0 &&
            (pPad->GetTarget(false) || pPad->GetLeftStickX() || pPad->GetLeftStickY() || pPad->GetDPadUp() ||
             pPad->GetDPadDown() || pPad->GetDPadLeft() || pPad->GetDPadRight()))
            return CreateSubTask(CTaskTypes::TASK_NONE);
    }

    if (m_eHitZone == PED_SPHERE_CHEST)
    {
        if (pPed->m_nPedFlags.bCanBeShotInVehicle &&
            (m_eWeaponUsed == WEAPONTYPE_SHOTGUN || m_eWeaponUsed == WEAPONTYPE_SPAS12_SHOTGUN ||
             (m_eWeaponUsed == WEAPONTYPE_DESERT_EAGLE && !pPed->IsPlayer())))
        {
            CVector2D vec2DPedDist;
            vec2DPedDist.x = m_pInflictor->GetPosition().x - pPed->GetPosition().x;
            vec2DPedDist.y = m_pInflictor->GetPosition().y - pPed->GetPosition().y;
            vec2DPedDist.Normalise();
            pPed->SetIsStanding(false);
            pPed->ApplyMoveForce(CVector(-5.0f * vec2DPedDist.x, -5.0f * vec2DPedDist.y, 5.0f));
            pFirstSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_FALL_AND_GET_UP);
        }
        else if (m_eWeaponUsed <= WEAPONTYPE_KATANA && pPed->m_nHealth < 30.0f)
            pFirstSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_FALL_AND_GET_UP);
        else
            pFirstSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_BE_HIT);
    }
    else
        pFirstSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_BE_HIT);

    return pFirstSubTask;
}

CTask *CTaskComplexReactToAttack::CreateSubTask(int iSubTaskType)
{
    CTask *pSubTask;
    switch (iSubTaskType)
    {
    case CTaskTypes::TASK_COMPLEX_FALL_AND_GET_UP:
        if (m_iPedHitDir == 2)
            pSubTask = new CTaskComplexFallAndGetUp(ANIM_STD_HIGHIMPACT_BACK, ANIM_STD_PED, 1000);
        else
            pSubTask = new CTaskComplexFallAndGetUp(ANIM_STD_KO_SHOT_STOMACH, ANIM_STD_PED, 1000);
        break;
    case CTaskTypes::TASK_SIMPLE_BE_HIT:
        if (m_pInflictor && m_pInflictor->GetIsTypePed())
            pSubTask = new CTaskSimpleBeHit((CPed *)m_pInflictor, m_eHitZone, m_iPedHitDir, (int)m_fDamage);
        else
            pSubTask = new CTaskSimpleBeHit(NULL, m_eHitZone, m_iPedHitDir, (int)m_fDamage);
        break;
    case CTaskTypes::TASK_NONE:
        pSubTask = new CTaskSimpleNone();
        break;
    default:
        pSubTask = NULL;
        break;
    }
    return pSubTask;
}

CTask *CTaskComplexReactToAttack::ControlSubTask(CPed *pPed)
{
    if (m_bNewTarget)
        return CreateFirstSubTask(pPed);
    m_pSubTask->GetTaskType();
    return m_pSubTask;
}

CTaskComplexKillPedOnFoot::CTaskComplexKillPedOnFoot(CPed *pTargetPed, int32 nDuration, uint32 nDuckingConditions,
                                                     uint32 nTimeToDuck, uint32 nPercentageDuckChance,
                                                     Int32 nCompetence)
    : CTaskComplex(),
      m_pTargetPed(pTargetPed),
      m_nDuration(nDuration),
      m_nDuckingConditions(nDuckingConditions),
      m_nTimeToDuck(nTimeToDuck),
      m_nPercentageDuckChance(nPercentageDuckChance),
      m_nCompetence(nCompetence),
      m_bRoomToDragPedOutOfCar(true),
      m_bAimImmediate(false),
      m_bWaitForPlayerToBeSafe(false),
      m_bWaitingForPlayerToBeSafe(false)
{
    if (m_pTargetPed)
        REGREF(m_pTargetPed, (CEntity **)&m_pTargetPed);
    m_nStartTime = CTimer::GetTimeInMilliseconds();
    m_bTargetKilled = false;
}

CTaskComplexKillPedOnFoot::~CTaskComplexKillPedOnFoot()
{
    if (m_pTargetPed)
        m_pTargetPed->CleanUpOldReference((CEntity **)&m_pTargetPed);
}

bool CTaskComplexKillPedOnFoot::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    AbortIK(pPed);
    if (m_pSubTask)
        return m_pSubTask->MakeAbortable(pPed, iPriority, pEvent);
    return true;
}

void CTaskComplexKillPedOnFoot::AbortIK(CPed *pPed)
{
    pPed->m_nPedFlags.bDontAcceptIKLookAts = false;
}

const uint32 CTaskComplexKillPedOnFoot::ms_iCheckRoomToLeaveCarFreq = 2000;

CTask *CTaskComplexKillPedOnFoot::CreateNextSubTask(CPed *pPed)
{
    CTask *p = NULL;
    if (m_pTargetPed == NULL)
        return CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
    switch (m_pSubTask->GetTaskType())
    {
    case CTaskTypes::TASK_SIMPLE_CAR_DRIVE_TIMED:
        return CreateSubTask(CTaskTypes::TASK_COMPLEX_LEAVE_CAR, pPed);
    case CTaskTypes::TASK_COMPLEX_LEAVE_CAR:
    {
        CPlayerPed *pPlayerPed;
        float fDistanceToTarget;
        if (m_pTargetPed->IsPlayer() == true)
            pPlayerPed = (CPlayerPed *)m_pTargetPed;
        else
            pPlayerPed = NULL;
        if (pPed->m_nPedFlags.bInVehicle)
            return CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_DRIVE_TIMED, pPed);
        fDistanceToTarget = (m_pTargetPed->GetPosition() - pPed->GetPosition()).Magnitude();
        if (m_pTargetPed && (CCullZones::NoPolice() || (m_pTargetPed->m_pGroundPhysical != NULL) &&
                                                           m_pTargetPed->m_pGroundPhysical != pPed->m_pGroundPhysical &&
                                                           fDistanceToTarget < 5.0f))
        {
            // an inner if, as in CreateFirstSubTask (#2461): the original's line table puts its last branch at
            // TaskAttack.cpp:5224:11, the pPlayerPed line, one column in from the outer condition (5221:10), and
            // GiveWeapon one level deeper (5228:15); the gang test comes first (the || at 5225:50)
            if (pPlayerPed && pPlayerPed->GetPlayerData()->m_bStoppedMoving &&
                (CPedType::IsGangType(pPed->GetPedType()) || pPed->GetPedType() == PEDTYPE_COP) &&
                pPed->GetCharCreatedBy() != MISSION_CHAR)
            {
                pPed->GiveWeapon(WEAPONTYPE_PISTOL, 1000, true);
                pPed->SetCurrentWeapon(WEAPONTYPE_PISTOL);
                pPed->SetMoveState(PEDMOVE_STILL);
            }
        }
        return CreateSubTask(pPed->m_WeaponSlots[pPed->m_nCurrentWeapon].IsTypeMelee()
                                 ? CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT_MELEE
                                 : CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT_ARMED,
                             pPed);
    }
    case CTaskTypes::TASK_COMPLEX_DESTROY_CAR:
        return CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
    case CTaskTypes::TASK_COMPLEX_DRAG_PED_FROM_CAR:
    {
        CTaskComplexDragPedFromCar *pTaskDrag = (CTaskComplexDragPedFromCar *)m_pSubTask;
        if (pTaskDrag->AchievedDragPedFromCar())
            return CreateSubTask(CTaskTypes::TASK_COMPLEX_DESTROY_CAR, pPed);
        return CreateSubTask(pPed->GetWeapon()->IsTypeMelee() ? CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT_MELEE
                                                              : CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT_ARMED,
                             pPed);
    }
    case CTaskTypes::TASK_SIMPLE_PAUSE:
        if (pPed->GetPedType() == PEDTYPE_COP && ((CCopPed *)pPed)->m_bRoadBlockCop)
        {
            if (FindPlayerWanted(-1)->m_nChanceOnRoadBlock == 0)
                return CreateSubTask(CTaskTypes::TASK_SIMPLE_PAUSE, pPed);
            return CreateSubTask(CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT_ARMED, pPed);
        }
        if (m_bWaitForPlayerToBeSafe && m_bWaitingForPlayerToBeSafe && !FindPlayerWanted(-1)->m_EverybodyBackOff)
        {
            m_bWaitingForPlayerToBeSafe = false;
            return CreateFirstSubTask(pPed);
        }
        return CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
    case CTaskTypes::TASK_NONE:
        return CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
    case CTaskTypes::TASK_SIMPLE_STAND_STILL:
        return CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
    case CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT_MELEE:
    case CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT_ARMED:
        return CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
    }
    return p;
}

CTask *CTaskComplexKillPedOnFoot::CreateFirstSubTask(CPed *pPed)
{
    CTask *pFirstSubTask;
    m_bNewTarget = false;
    m_bRoomToDragPedOutOfCar = true;
    if (m_pTargetPed == NULL)
    {
        AbortIK(pPed);
        return NULL;
    }
    if (m_pTargetPed->m_nHealth <= 0.0f)
        m_bTargetKilled = true;
    CPlayerPed *pPlayerPed;
    float fDistanceToTarget = (m_pTargetPed->GetPosition() - pPed->GetPosition()).Magnitude();
    pPlayerPed = m_pTargetPed->IsPlayer() == true ? (CPlayerPed *)m_pTargetPed : NULL;
    if (pPed->m_pMyVehicle && pPed->m_nPedFlags.bInVehicle)
        pFirstSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_LEAVE_CAR, pPed);
    else
    {
        if (pPlayerPed && (CCullZones::NoPolice() || (m_pTargetPed->m_pGroundPhysical != NULL) &&
                                                         m_pTargetPed->m_pGroundPhysical != pPed->m_pGroundPhysical &&
                                                         fDistanceToTarget < 5.0f))
        {
            // an inner if (#2461): the original's line table puts its last branch at TaskAttack.cpp:5354:7, where
            // pPlayerPed is tested again, and GiveWeapon one level deeper (5358:11); the gang test comes first (the ||
            // at 5355:46)
            if (pPlayerPed && pPlayerPed->GetPlayerData()->m_bStoppedMoving &&
                (CPedType::IsGangType(pPed->GetPedType()) || pPed->GetPedType() == PEDTYPE_COP) &&
                pPed->GetCharCreatedBy() != MISSION_CHAR)
            {
                pPed->GiveWeapon(WEAPONTYPE_PISTOL, 1000, true);
                pPed->SetCurrentWeapon(WEAPONTYPE_PISTOL);
                pPed->SetMoveState(PEDMOVE_STILL);
            }
        }
        if (m_pTargetPed->m_nPedFlags.bInVehicle && m_pTargetPed->m_pMyVehicle &&
            (m_pTargetPed->m_pMyVehicle->IsDriver(m_pTargetPed) ||
             m_pTargetPed->m_pMyVehicle->IsPassenger(m_pTargetPed) == true))
        {
            CVector2D vec2DCarSpeed = CVector2D::ConvertTo2D(m_pTargetPed->m_pMyVehicle->m_vecMoveSpeed);
            m_bRoomToDragPedOutOfCar = true;
            // shoot the vehicle unless the ped can be dragged out (the room check is stored as it's made)
            if (m_pTargetPed->m_pMyVehicle->GetVehicleType() == VEHICLE_TYPE_HELI ||
                m_pTargetPed->m_pMyVehicle->GetVehicleType() == VEHICLE_TYPE_PLANE ||
                pPed->m_nPedFlags.bStayInSamePlace || vec2DCarSpeed.Magnitude() > 0.1f ||
                !m_pTargetPed->m_pMyVehicle->CanPedOpenLocks(pPed) ||
                (m_pTargetPed->m_pMyVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE &&
                 pPed->m_WeaponSlots[pPed->m_nCurrentWeapon].IsTypeMelee() != true) ||
                m_pTargetPed->m_pMyVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BOAT ||
                (m_bRoomToDragPedOutOfCar = CCarEnterExit::IsRoomForPedToLeaveCar(
                     *m_pTargetPed->m_pMyVehicle,
                     CCarEnterExit::ComputeTargetDoorToExit(*m_pTargetPed->m_pMyVehicle, *m_pTargetPed), NULL)) != true)
                pFirstSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_DESTROY_CAR, pPed);
            else if (!m_pTargetPed->m_nPedFlags.bDontDragMeOutCar)
                pFirstSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_DRAG_PED_FROM_CAR, pPed);
            else
                pFirstSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_DESTROY_CAR, pPed);
        }
        else if (pPed->m_WeaponSlots[pPed->m_nCurrentWeapon].IsTypeMelee() == true)
            pFirstSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT_MELEE, pPed);
        else
            pFirstSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT_ARMED, pPed);
    }
    pPed->DropEntityThatThisPedIsHolding(true);
    return pFirstSubTask;
}

CTask *CTaskComplexKillPedOnFoot::CreateSubTask(int iSubTaskType, CPed *pPed)
{
    CTask *pSubTask = NULL;
    switch (iSubTaskType)
    {
    case CTaskTypes::TASK_SIMPLE_STAND_STILL:
        pSubTask = new CTaskSimpleStandStill(0, false, false, 8.0f);
        break;
    case CTaskTypes::TASK_COMPLEX_DRAG_PED_FROM_CAR:
        pSubTask = new CTaskComplexDragPedFromCar(m_pTargetPed, 0);
        m_RoomToLeaveCarTimer.Set(CTimer::GetTimeInMilliseconds(), ms_iCheckRoomToLeaveCarFreq);
        break;
    case CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT_MELEE:
        pSubTask = new CTaskComplexKillPedOnFootMelee(m_pTargetPed);
        m_RoomToLeaveCarTimer.Set(CTimer::GetTimeInMilliseconds(), ms_iCheckRoomToLeaveCarFreq);
        break;
    case CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT_ARMED:
        pSubTask = new CTaskComplexKillPedOnFootArmed(m_pTargetPed, m_nDuckingConditions, m_nTimeToDuck,
                                                      m_nPercentageDuckChance, m_nCompetence);
        // the aim-immediately request is passed on once
        ((CTaskComplexKillPedOnFootArmed *)pSubTask)->SetAimImmediate(m_bAimImmediate);
        m_bAimImmediate = false;
        m_RoomToLeaveCarTimer.Set(CTimer::GetTimeInMilliseconds(), ms_iCheckRoomToLeaveCarFreq);
        break;
    case CTaskTypes::TASK_FINISHED:
        AbortIK(pPed);
        pSubTask = NULL;
        break;
    case CTaskTypes::TASK_COMPLEX_DESTROY_CAR:
        pSubTask = new CTaskComplexDestroyCar(m_pTargetPed->m_pMyVehicle, 0, 0, 0);
        break;
    case CTaskTypes::TASK_SIMPLE_CAR_DRIVE_TIMED:
        pSubTask = new CTaskSimpleCarDriveTimed(pPed->m_pMyVehicle, 2000);
        break;
    case CTaskTypes::TASK_COMPLEX_SIGNAL_AT_PED:
    {
        if (m_pTargetPed == FindPlayerPed(0))
            pPed->Say(CONTEXT_GLOBAL_PLAYER_WASTED, 0, 1.0f, false, false, false);
        else if (CPedGroups::GetPedsGroup(m_pTargetPed) == NULL ||
                 CPedGroups::GetPedsGroup(m_pTargetPed)->GetGroupMembership()->GetLeader() != FindPlayerPed(0))
            pPed->Say(CONTEXT_GLOBAL_ENEMY_GANG_WASTED, 0, 1.0f, false, false, false);
        int32 time = CGeneral::GetRandomNumberInRange(0, 1500);
        pSubTask = new CTaskComplexSignalAtPed(m_pTargetPed, time, true);
        break;
    }
    case CTaskTypes::TASK_SIMPLE_PAUSE:
    {
        CTaskSimpleStandStill task(0, false, false, 8.0f);
        task.ProcessPed(pPed);
        if (m_bWaitForPlayerToBeSafe && m_bWaitingForPlayerToBeSafe)
            pSubTask = new CTaskSimplePause(10000);
        else
            pSubTask = new CTaskSimplePause(2000);
        break;
    }
    case CTaskTypes::TASK_COMPLEX_LEAVE_CAR:
        pSubTask = new CTaskComplexLeaveCar(pPed->m_pMyVehicle, 0, 0, true, true);
        break;
    case CTaskTypes::TASK_NONE:
        pSubTask = new CTaskSimpleNone();
        break;
    }
    return pSubTask;
}

CTask *CTaskComplexKillPedOnFoot::ControlSubTask(CPed *pPed)
{
    int32 newTaskType = CTaskTypes::TASK_NONE;
    CTask *pNewSubTask;
    pPed->m_nPedFlags.bDontAcceptIKLookAts = true;
    if (m_pTargetPed == NULL)
        newTaskType = CTaskTypes::TASK_FINISHED;
    else if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_PAUSE)
    {
        if (m_bWaitForPlayerToBeSafe && m_bWaitingForPlayerToBeSafe && !FindPlayerWanted(-1)->m_EverybodyBackOff)
        {
            CTaskSimplePause *pTaskPause = (CTaskSimplePause *)m_pSubTask;
            pTaskPause->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL);
        }
        return m_pSubTask;
    }
    else
    {
        if (m_nDuration > 0 && CTimer::GetTimeInMilliseconds() > m_nStartTime + m_nDuration)
        {
            if (m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL) == true)
                return CreateSubTask(CTaskTypes::TASK_SIMPLE_STAND_STILL, pPed);
        }
        else if (m_bNewTarget)
        {
            if (m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL) == true)
                return CreateFirstSubTask(pPed);
        }
        else
        {
            if (!m_bTargetKilled)
            {
                if (m_pTargetPed->m_nHealth <= 0.0f)
                {
                    if (m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL) == true)
                    {
                        m_bTargetKilled = true;
                        if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_SIGNAL_AT_PED)
                            return m_pSubTask;
                        if (pPed->GetPedType() == PEDTYPE_COP && !m_pTargetPed->IsPlayer())
                            pPed->Say(CONTEXT_GLOBAL_ARREST_CRIM, 0, 1.0f, false, false, false);
                        if (pPed->m_nPedFlags.bSignalAfterKill)
                            return CreateSubTask(CTaskTypes::TASK_COMPLEX_SIGNAL_AT_PED, pPed);
                        return CreateSubTask(CTaskTypes::TASK_NONE, pPed);
                    }
                }
                else if (m_pTargetPed->IsPlayer() == true &&
                         (m_pTargetPed->GetPlayerWanted()->m_EverybodyBackOff ||
                          (pPed->GetPedType() == PEDTYPE_COP && ((CCopPed *)pPed)->m_bRoadBlockCop &&
                           FindPlayerWanted(-1)->m_nChanceOnRoadBlock == 0)) &&
                         m_pSubTask->GetTaskType() != CTaskTypes::TASK_SIMPLE_PAUSE)
                {
                    if (m_bWaitForPlayerToBeSafe)
                    {
                        newTaskType = CTaskTypes::TASK_SIMPLE_PAUSE;
                        if (m_pTargetPed->GetPlayerWanted()->m_EverybodyBackOff)
                            m_bWaitingForPlayerToBeSafe = true;
                    }
                    else
                        newTaskType = CTaskTypes::TASK_SIMPLE_PAUSE;
                }
            }
            // the switch only picks a new subtask when the target isn't making everybody back off (that sets a pause)
            if (newTaskType == CTaskTypes::TASK_NONE)
            {
                switch (m_pSubTask->GetTaskType())
                {
                case CTaskTypes::TASK_COMPLEX_DRAG_PED_FROM_CAR:
                    if (m_pTargetPed->m_nPedFlags.bInVehicle && m_pTargetPed->m_pMyVehicle &&
                        (m_pTargetPed->m_pMyVehicle->IsDriver(m_pTargetPed) ||
                         m_pTargetPed->m_pMyVehicle->IsPassenger(m_pTargetPed) == true))
                    {
                        CVector2D vec2DCarSpeed = CVector2D::ConvertTo2D(m_pTargetPed->m_pMyVehicle->m_vecMoveSpeed);
                        if (vec2DCarSpeed.Magnitude() > 0.1f)
                            newTaskType = CTaskTypes::TASK_COMPLEX_DESTROY_CAR;
                        else if (m_RoomToLeaveCarTimer.IsOutOfTime() && m_pTargetPed->m_pMyVehicle &&
                                 (m_pTargetPed->m_pMyVehicle->IsPassenger(m_pTargetPed) ||
                                  m_pTargetPed->m_pMyVehicle->IsDriver(m_pTargetPed) == true))
                        {
                            m_bRoomToDragPedOutOfCar = CCarEnterExit::IsRoomForPedToLeaveCar(
                                *m_pTargetPed->m_pMyVehicle,
                                CCarEnterExit::ComputeTargetDoorToExit(*m_pTargetPed->m_pMyVehicle, *m_pTargetPed),
                                NULL);
                            if (!m_bRoomToDragPedOutOfCar)
                            {
                                newTaskType = CTaskTypes::TASK_COMPLEX_DESTROY_CAR;
                            }
                            m_RoomToLeaveCarTimer.Set(CTimer::GetTimeInMilliseconds(), ms_iCheckRoomToLeaveCarFreq);
                        }
                    }
                    break;
                case CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT_MELEE:
                    ((CTaskComplexKillPedOnFootMelee *)m_pSubTask)->SetShotFiredByPlayerFlag(m_bShotFiredByPlayerFlag);
                    if (pPed->GetWeapon()->IsTypeMelee() == true)
                    {
                        if (m_pTargetPed->m_nPedFlags.bInVehicle &&
                            (m_pTargetPed->m_pMyVehicle->GetVehicleType() == VEHICLE_TYPE_HELI ||
                             m_pTargetPed->m_pMyVehicle->GetVehicleType() == VEHICLE_TYPE_PLANE))
                            newTaskType = CTaskTypes::TASK_COMPLEX_DESTROY_CAR;
                        else if (m_pTargetPed->m_nPedFlags.bInVehicle && m_pTargetPed->m_pMyVehicle &&
                                 m_pTargetPed->m_pMyVehicle->GetBaseVehicleType() != VEHICLE_TYPE_BOAT &&
                                 !pPed->m_nPedFlags.bStayInSamePlace &&
                                 m_pTargetPed->m_pMyVehicle->CanPedOpenLocks(pPed))
                        {
                            m_bRoomToDragPedOutOfCar = CCarEnterExit::IsRoomForPedToLeaveCar(
                                *m_pTargetPed->m_pMyVehicle,
                                CCarEnterExit::ComputeTargetDoorToExit(*m_pTargetPed->m_pMyVehicle, *m_pTargetPed),
                                NULL);
                            newTaskType = m_bRoomToDragPedOutOfCar ? CTaskTypes::TASK_COMPLEX_DRAG_PED_FROM_CAR
                                                                   : CTaskTypes::TASK_COMPLEX_DESTROY_CAR;
                        }
                    }
                    else
                        newTaskType = CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT_ARMED;
                    break;
                case CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT_ARMED:
                    ((CTaskComplexKillPedOnFootArmed *)m_pSubTask)->SetShotFiredByPlayerFlag(m_bShotFiredByPlayerFlag);
                    if (pPed->GetWeapon()->IsTypeMelee() == true && pPed->IsPlayer() != true)
                        newTaskType = CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT_MELEE;
                    else if (pPed->GetWeapon()->GetWeaponAmmoTotal() == 0 && !pPed->IsPlayer())
                    {
                        int i;
                        for (i = 0; i < PED_NUM_WEAPON_SLOTS; i++)  // every weapon slot (CPed::m_WeaponSlots)
                        {
                            if (pPed->m_WeaponSlots[i].m_nAmmoTotal > 0)
                            {
                                pPed->SetCurrentWeapon(i);
                                break;
                            }
                        }
                        if (i == PED_NUM_WEAPON_SLOTS)
                        {
                            pPed->SetCurrentWeapon(WEAPONTYPE_UNARMED);
                            newTaskType = CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT_MELEE;
                        }
                    }
                    if (m_pTargetPed->m_nPedFlags.bInVehicle && m_pTargetPed->m_pMyVehicle &&
                        (m_pTargetPed->m_pMyVehicle->IsDriver(m_pTargetPed) ||
                         m_pTargetPed->m_pMyVehicle->IsPassenger(m_pTargetPed) == true))
                    {
                        CVector2D vec2DCarSpeed = CVector2D::ConvertTo2D(m_pTargetPed->m_pMyVehicle->m_vecMoveSpeed);
                        if (m_pTargetPed->m_pMyVehicle->GetVehicleType() == VEHICLE_TYPE_HELI ||
                            m_pTargetPed->m_pMyVehicle->GetVehicleType() == VEHICLE_TYPE_PLANE)
                            newTaskType = CTaskTypes::TASK_COMPLEX_DESTROY_CAR;
                        else
                        {
                            if (m_pTargetPed->m_pMyVehicle->GetBaseVehicleType() != VEHICLE_TYPE_BOAT &&
                                m_pTargetPed->m_pMyVehicle->GetBaseVehicleType() != VEHICLE_TYPE_BIKE &&
                                !pPed->m_nPedFlags.bStayInSamePlace && vec2DCarSpeed.Magnitude() <= 0.1f &&
                                m_pTargetPed->m_pMyVehicle->CanPedOpenLocks(pPed))
                            {
                                m_bRoomToDragPedOutOfCar = CCarEnterExit::IsRoomForPedToLeaveCar(
                                    *m_pTargetPed->m_pMyVehicle,
                                    CCarEnterExit::ComputeTargetDoorToExit(*m_pTargetPed->m_pMyVehicle, *m_pTargetPed),
                                    NULL);
                                newTaskType = m_bRoomToDragPedOutOfCar ? CTaskTypes::TASK_COMPLEX_DRAG_PED_FROM_CAR
                                                                       : CTaskTypes::TASK_COMPLEX_DESTROY_CAR;
                            }
                        }
                    }
                    break;
                case CTaskTypes::TASK_COMPLEX_DESTROY_CAR:
                    if (!m_pTargetPed->m_nPedFlags.bInVehicle)
                        newTaskType = pPed->m_WeaponSlots[pPed->m_nCurrentWeapon].IsTypeMelee()
                                          ? CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT_MELEE
                                          : CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT_ARMED;
                    else if (m_pTargetPed->m_pMyVehicle &&
                             CCarEnterExit::IsVehicleHealthy(*m_pTargetPed->m_pMyVehicle) != true)
                        newTaskType = CTaskTypes::TASK_COMPLEX_SIGNAL_AT_PED;
                    else if (!m_pTargetPed->m_nPedFlags.bDontDragMeOutCar)
                    {
                        CVector2D vec2DCarSpeed = CVector2D::ConvertTo2D(m_pTargetPed->m_pMyVehicle->m_vecMoveSpeed);
                        if (m_pTargetPed->m_pMyVehicle->GetVehicleType() != VEHICLE_TYPE_HELI &&
                            m_pTargetPed->m_pMyVehicle->GetVehicleType() != VEHICLE_TYPE_PLANE &&
                            m_pTargetPed->m_pMyVehicle->GetBaseVehicleType() != VEHICLE_TYPE_BOAT &&
                            m_pTargetPed->m_pMyVehicle->GetBaseVehicleType() != VEHICLE_TYPE_BIKE)
                        {
                            if (!pPed->m_nPedFlags.bStayInSamePlace && vec2DCarSpeed.Magnitude() <= 0.1f &&
                                m_pTargetPed->m_pMyVehicle->CanPedOpenLocks(pPed))
                            {
                                if (m_bRoomToDragPedOutOfCar)
                                    newTaskType = CTaskTypes::TASK_COMPLEX_DRAG_PED_FROM_CAR;
                                else if (m_RoomToLeaveCarTimer.IsOutOfTime())
                                {
                                    m_bRoomToDragPedOutOfCar = CCarEnterExit::IsRoomForPedToLeaveCar(
                                        *m_pTargetPed->m_pMyVehicle,
                                        CCarEnterExit::ComputeTargetDoorToExit(*m_pTargetPed->m_pMyVehicle,
                                                                               *m_pTargetPed),
                                        NULL);
                                    if (m_bRoomToDragPedOutOfCar)
                                    {
                                        newTaskType = CTaskTypes::TASK_COMPLEX_DRAG_PED_FROM_CAR;
                                    }
                                    m_RoomToLeaveCarTimer.Set(CTimer::GetTimeInMilliseconds(),
                                                              ms_iCheckRoomToLeaveCarFreq);
                                }
                            }
                        }
                    }
                    break;
                }
            }
            SetShotFiredByPlayerFlag(false);
        }
    }
    if (m_pTargetPed && m_pTargetPed->m_pEntityStandingOn && pPed->m_pEntityStandingOn &&
        m_pTargetPed->m_pEntityStandingOn->GetAreaCode() != pPed->m_pEntityStandingOn->GetAreaCode())
    {
        CEventAreaCodes event(m_pTargetPed);
        pPed->GetPedIntelligence()->AddEvent(event, false);
    }
    if (newTaskType != CTaskTypes::TASK_NONE && m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL) == true)
    {
        pNewSubTask = CreateSubTask(newTaskType, pPed);
        return pNewSubTask;
    }
    if (m_pTargetPed)
        CTaskComplexGangLeader::DoGangAttackSpeech(pPed, m_pTargetPed);
    return m_pSubTask;
}

CTaskComplexKillPedOnFootStealth::CTaskComplexKillPedOnFootStealth(CPed *pTargetPed)
    : CTaskComplexKillPedOnFoot(pTargetPed, -1, 0, 0, 0, 1),
      m_vecLastPositionSeen(0.0f, 0.0f, LAST_SEEN_POS_NONE_Z),
      m_iCantSeePedStartTime(-1)
{
    if (pTargetPed)
        m_vecLastPositionSeen = pTargetPed->GetPosition();
}

CTaskComplexKillPedOnFootStealth::~CTaskComplexKillPedOnFootStealth()
{
}

CTask *CTaskComplexKillPedOnFootStealth::CreateNextSubTask(CPed *pPed)
{
    if (m_pSubTask &&
        (m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_SEQUENCE ||
         m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_INVESTIGATE_DISTURBANCE) &&
        m_iCantSeePedStartTime == -1)
        return CTaskComplexKillPedOnFoot::CreateFirstSubTask(pPed);
    if (m_pTargetPed == NULL || m_pTargetPed->m_nHealth < 1.0f)
        return CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
    return CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
}

CTask *CTaskComplexKillPedOnFootStealth::CreateFirstSubTask(CPed *pPed)
{
    pPed->Say(CONTEXT_GLOBAL_STEALTH_DEF_SIGHTING, 0, 1.0f, false, false, false);
    return CTaskComplexKillPedOnFoot::CreateFirstSubTask(pPed);
}

CTask *CTaskComplexKillPedOnFootStealth::ControlSubTask(CPed *pPed)
{
    if (m_pTargetPed == NULL)
        return CTaskComplexKillPedOnFoot::ControlSubTask(pPed);
    const bool bLineOfSight = CPedGeometryAnalyser::CanPedTargetPed(*pPed, *m_pTargetPed, true);
    if (m_iCantSeePedStartTime == -1)
    {
        if (bLineOfSight == true)
        {
            m_iCantSeePedStartTime = -1;
            m_vecLastPositionSeen = m_pTargetPed->GetPosition();
        }
        else
            m_iCantSeePedStartTime = CTimer::GetTimeInMilliseconds();
    }
    else if (bLineOfSight == true)
    {
        CVector vDiff;
        vDiff.FromSubtract(m_pTargetPed->GetPosition(), pPed->GetPosition());
        vDiff.Normalise();
        const CVector &vForward = pPed->GetMatrix().GetForward();
        const float fDot = DotProduct(vForward, vDiff);
        if (pPed->GetPedIntelligence()->CanSeeEntityWithLights(m_pTargetPed, true) > 0.0f &&
            fDot > CPedAcquaintanceScanner::ms_fThresholdDotProduct)
        {
            m_iCantSeePedStartTime = -1;
            m_vecLastPositionSeen = m_pTargetPed->GetPosition();
        }
    }
    int iTimeLapsed;
    if (m_iCantSeePedStartTime != -1)
    {
        iTimeLapsed = CTimer::GetTimeInMilliseconds() - m_iCantSeePedStartTime;
        if (iTimeLapsed > STEALTH_TARGET_LOST_TIMEOUT_MS)
        {
            pPed->Say(CONTEXT_GLOBAL_STEALTH_NOTHING_THERE, 0, 1.0f, false, false, false);
            if (m_vecLastPositionSeen.z > LAST_SEEN_POS_NONE_Z && m_pSubTask &&
                m_pSubTask->GetTaskType() != CTaskTypes::TASK_COMPLEX_INVESTIGATE_DISTURBANCE &&
                m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL) == true)
            {
                CTaskComplexInvestigateDisturbance *p =
                    new CTaskComplexInvestigateDisturbance(m_vecLastPositionSeen, m_pTargetPed);
                return p;
            }
            if (m_vecLastPositionSeen.z <= LAST_SEEN_POS_NONE_Z && m_pSubTask &&
                m_pSubTask->GetTaskType() != CTaskTypes::TASK_COMPLEX_SEQUENCE &&
                m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL) == true)
            {
                CTaskComplexSequence *p = new CTaskComplexSequence();
                p->AddTask(new CTaskSimpleStandStill(1000, false, false, 8.0f));
                p->AddTask(new CTaskSimpleRunAnim(pPed->m_motionAnimGroup, ANIM_STD_ROADCROSS, 4.0f, false));
                p->AddTask(new CTaskSimpleScratchHead());
                return p;
            }
        }
    }
    else if (m_pSubTask &&
             (m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_INVESTIGATE_DISTURBANCE ||
              m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_SEQUENCE) &&
             m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL) == true)
        return CTaskComplexKillPedOnFoot::CreateFirstSubTask(pPed);
    return m_pSubTask;
}

CTaskComplexKillPedOnFootMelee::CTaskComplexKillPedOnFootMelee(CPed *pTargetPed)
    : CTaskComplex(),
      m_pTargetPed(pTargetPed),
      m_vecTargetPos(0.0f, 0.0f, 0.0f),
      m_fArriveRange(0.0f),
      m_fAttackRange(0.0f),
      m_fAttackAngle(0.0f),
      m_nAttackPointIndex(-1),
      m_nLastAttackTime(0),
      m_bShotFiredByPlayerFlag(false),
      m_bNewTarget(false),
      m_pauseTimer(-1)
{
    if (m_pTargetPed)
        REGREF(m_pTargetPed, (CEntity **)&m_pTargetPed);
}

CTaskComplexKillPedOnFootMelee::~CTaskComplexKillPedOnFootMelee()
{
    if (m_pTargetPed)
        m_pTargetPed->CleanUpOldReference((CEntity **)&m_pTargetPed);
}

bool CTaskComplexKillPedOnFootMelee::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    return m_pSubTask->MakeAbortable(pPed, iPriority, pEvent);
}

CTask *CTaskComplexKillPedOnFootMelee::CreateNextSubTask(CPed *pPed)
{
    if (m_pTargetPed == NULL)
        return NULL;
    CTask *pNewTask = NULL;
    switch (m_pSubTask->GetTaskType())
    {
    case CTaskTypes::TASK_SIMPLE_FIGHT_CTRL:
        if (!pPed->m_nPedFlags.bStayInSamePlace)
        {
            CalculateSearchPositionAndRanges(pPed);
            if ((m_vecTargetPos - pPed->GetPosition()).MagnitudeSqr() > m_fArriveRange * m_fArriveRange)
                pNewTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_SEEK_ENTITY, pPed);
            else
                pNewTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_PAUSE, pPed);
        }
        else
            pNewTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_PAUSE, pPed);
        break;
    case CTaskTypes::TASK_SIMPLE_PAUSE:
        CalculateSearchPositionAndRanges(pPed);
        if ((m_vecTargetPos - pPed->GetPosition()).MagnitudeSqr() > m_fArriveRange * m_fArriveRange)
        {
            if (!pPed->m_nPedFlags.bStayInSamePlace)
                pNewTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_SEEK_ENTITY, pPed);
            else if (m_pauseTimer != -1 && CTimer::GetTimeInMilliseconds() - m_pauseTimer > 3000)
                pNewTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);  // paused 3 s: finish
            else
                pNewTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_PAUSE, pPed);
        }
        else
            pNewTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_FIGHT_CTRL, pPed);
        break;
    case CTaskTypes::TASK_COMPLEX_SEEK_ENTITY:
        pNewTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_FIGHT_CTRL, pPed);
        break;
    case CTaskTypes::TASK_COMPLEX_SEQUENCE:
    case CTaskTypes::TASK_SIMPLE_STAND_STILL:
        if (m_pTargetPed->m_nPhysicalFlags.bIsInWater)
            pNewTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_STAND_STILL, pPed);
        else
            pNewTask = CreateFirstSubTask(pPed);
        break;
    }
    return pNewTask;
}

void CTaskComplexKillPedOnFootMelee::CalculateSearchPositionAndRanges(CPed *pPed)
{
    m_fAttackRange = 8.0f;
    if (pPed->GetPedIntelligence()->GetTaskFighting())
        m_fArriveRange = ((CTaskSimpleFight *)pPed->GetPedIntelligence()->GetTaskSecondaryAttack())->GetRange();
    else
        m_fArriveRange = CTaskSimpleFight::m_aComboData[MCOMBO_UNARMED_1 - MCOMBO_UNARMED_1].fGroupRange;
    if (m_pTargetPed)
        m_vecTargetPos = m_pTargetPed->GetPosition();
}

CTask *CTaskComplexKillPedOnFootMelee::CreateFirstSubTask(CPed *pPed)
{
    CTask *pFirstSubTask;
    CPlayerPed *pPlayerPed;
    g_InterestingEvents.Add(CInterestingEvents::EFistFight, pPed);
    m_bNewTarget = false;
    CWeaponInfo *pWeaponInfo = CWeaponInfo::GetWeaponInfo(pPed->GetWeapon()->GetWeaponType(), WEAPONSKILL_STD);
    if (m_pTargetPed == NULL)
        return NULL;
    CalculateSearchPositionAndRanges(pPed);
    if ((m_vecTargetPos - pPed->GetPosition()).MagnitudeSqr() > m_fArriveRange * m_fArriveRange)
        pFirstSubTask = CreateSubTask(!pPed->m_nPedFlags.bStayInSamePlace ? CTaskTypes::TASK_COMPLEX_SEEK_ENTITY
                                                                          : CTaskTypes::TASK_SIMPLE_PAUSE,
                                      pPed);
    else
        pFirstSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_FIGHT_CTRL, pPed);
    return pFirstSubTask;
}

CTask *CTaskComplexKillPedOnFootMelee::CreateSubTask(int iSubTaskType, CPed *pPed)
{
    CTask *pSubTask = NULL;
    switch (iSubTaskType)
    {
    case CTaskTypes::TASK_SIMPLE_FIGHT_CTRL:
        m_pauseTimer = -1;
        pSubTask = new CTaskSimpleFightingControl(m_pTargetPed, m_fAttackAngle, m_fAttackRange);
        break;
    case CTaskTypes::TASK_SIMPLE_PAUSE:
    {
        CTaskSimpleStandStill task(0, false, false, 8.0f);
        task.ProcessPed(pPed);
    }
        if (m_pauseTimer == -1)
            m_pauseTimer = CTimer::GetTimeInMilliseconds();
        pSubTask = new CTaskSimplePause(100);
        break;
    case CTaskTypes::TASK_COMPLEX_SEEK_ENTITY:
        m_pauseTimer = -1;
        pSubTask = new CTaskComplexSeekEntity<CEntitySeekPosCalculatorStandard>(m_pTargetPed, 50000, 1000, 1.0f, 2.0f,
                                                                                2.0f, true, true);
        break;
    case CTaskTypes::TASK_COMPLEX_SEQUENCE:
        // face the target and shake a fist at it
        m_pauseTimer = -1;
        pSubTask = new CTaskComplexSequence();
        ((CTaskComplexSequence *)pSubTask)
            ->AddTask(new CTaskComplexTurnToFaceEntityOrCoord(m_pTargetPed,
                                                              CTaskSimpleAchieveHeading::ms_fHeadingChangeRateFrac,
                                                              CTaskSimpleAchieveHeading::ms_fHeadingTolerance));
        ((CTaskComplexSequence *)pSubTask)->AddTask(new CTaskSimpleShakeFist());
        break;
    case CTaskTypes::TASK_SIMPLE_STAND_STILL:
        m_pauseTimer = -1;
        pSubTask = new CTaskSimpleStandStill(2000, false, false, 8.0f);
        break;
    case CTaskTypes::TASK_FINISHED:
        m_pauseTimer = -1;
        pSubTask = NULL;
        break;
    default:
        pSubTask = NULL;
        break;
    }
    return pSubTask;
}

CTask *CTaskComplexKillPedOnFootMelee::ControlSubTask(CPed *pPed)
{
    CTask *pNewSubtask = m_pSubTask;
    pPed->Say(CONTEXT_GLOBAL_FIGHT, 0, 1.0f, false, false, false);
    if (m_bNewTarget)
        return CreateFirstSubTask(pPed);
    if (m_pTargetPed == NULL || m_pTargetPed->m_nHealth <= 0.0f)
        return NULL;
    switch (m_pSubTask->GetTaskType())
    {
    case CTaskTypes::TASK_SIMPLE_FIGHT_CTRL:
        if (m_pTargetPed->m_nPhysicalFlags.bIsInWater)
        {
            if (m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL) == true)
                pNewSubtask = CreateSubTask(CTaskTypes::TASK_COMPLEX_SEQUENCE, pPed);
        }
        else
        {
            CalculateSearchPositionAndRanges(pPed);
            if ((m_vecTargetPos - pPed->GetPosition()).MagnitudeSqr() > m_fAttackRange * m_fAttackRange &&
                m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL) == true)
            {
                if (!pPed->m_nPedFlags.bStayInSamePlace)
                    pNewSubtask = CreateSubTask(CTaskTypes::TASK_COMPLEX_SEEK_ENTITY, pPed);
                else
                    pNewSubtask = CreateSubTask(CTaskTypes::TASK_SIMPLE_PAUSE, pPed);
            }
        }
        break;
    case CTaskTypes::TASK_COMPLEX_SEEK_ENTITY:
    case CTaskTypes::TASK_SIMPLE_PAUSE:
        if (m_pTargetPed->m_nPhysicalFlags.bIsInWater)
        {
            if (m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL) == true)
                pNewSubtask = CreateSubTask(CTaskTypes::TASK_COMPLEX_SEQUENCE, pPed);
        }
        else
        {
            CalculateSearchPositionAndRanges(pPed);
            if ((m_vecTargetPos - pPed->GetPosition()).MagnitudeSqr() < m_fArriveRange * m_fArriveRange &&
                m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL) == true)
                pNewSubtask = CreateSubTask(CTaskTypes::TASK_SIMPLE_FIGHT_CTRL, pPed);
        }
        break;
    case CTaskTypes::TASK_COMPLEX_SEQUENCE:
    case CTaskTypes::TASK_SIMPLE_STAND_STILL:
        if (!m_pTargetPed->m_nPhysicalFlags.bIsInWater &&
            m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL) == true)
            pNewSubtask = CreateSubTask(CTaskTypes::TASK_SIMPLE_FIGHT_CTRL, pPed);
        break;
    }
    return pNewSubtask;
}

CTaskComplexKillPedOnFootArmed::CTaskComplexKillPedOnFootArmed(CPed *pTargetPed, uint32 nDuckingConditions,
                                                               uint32 nTimeToDuck, uint32 nPercentageDuckChance,
                                                               Int32 nCompetence)
    : CTaskComplex(),
      m_pTargetPed(pTargetPed),
      m_nShootTimer(0),
      m_nLastAttackTime(0),
      m_nTimeOfLastRoll(0),
      m_nDuckingConditions(nDuckingConditions),
      m_nTimeToDuck(nTimeToDuck),
      m_nPercentageDuckChance(nPercentageDuckChance),
      m_nDuckTimer(0),
      m_nStrafeTimer(0),
      m_nCompetence(nCompetence),
      m_bStrafeBack(false),
      m_bShotFiredByPlayerFlag(false),
      m_bNewTarget(false),
      m_bAimImmediate(false),
      m_vecLosBlockedOurPos(0.0f, 0.0f, -9999.0f),
      m_vecLosBlockedTargetPos(0.0f, 0.0f, -9999.0f),
      m_nLosBlockedTime(0),
      m_nLosClearTime(0),
      m_iNeedToMoveInCloserTime(0)
{
    if (m_pTargetPed)
        REGREF(m_pTargetPed, (CEntity **)&m_pTargetPed);
}

CTaskComplexKillPedOnFootArmed::~CTaskComplexKillPedOnFootArmed()
{
    if (m_pTargetPed)
        m_pTargetPed->CleanUpOldReference((CEntity **)&m_pTargetPed);
}

bool CTaskComplexKillPedOnFootArmed::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    if (iPriority == ABORT_PRIORITY_URGENT && pEvent && pEvent->GetEventType() == CEventTypes::EVENT_GUN_AIMED_AT &&
        ((const CEventGunAimedAt *)pEvent)->GetAggressorPed() == m_pTargetPed)
        return false;
    if (iPriority == ABORT_PRIORITY_URGENT || iPriority == ABORT_PRIORITY_IMMEDIATE)
        return m_pSubTask->MakeAbortable(pPed, iPriority, pEvent);
    return false;
}

CTask *CTaskComplexKillPedOnFootArmed::CreateFirstSubTask(CPed *pPed)
{
    CTask *pFirstSubTask = NULL;
    m_bNewTarget = false;
    CWeaponInfo *pWeaponInfo = CWeaponInfo::GetWeaponInfo(pPed->GetWeapon()->GetWeaponType(), pPed->GetWeaponSkill());
    if (m_pTargetPed == NULL)
        return pFirstSubTask;
    CVector vecToTarget = m_pTargetPed->GetPosition() - pPed->GetPosition();
    float CurrentDist = vecToTarget.Magnitude();
    bool bPlayerHasRangeWeapon = !m_pTargetPed->GetWeapon()->IsTypeMelee();
    float WeaponRange = pWeaponInfo->GetTargetRange();  // unused (no location in the DWARF)
    if (!pPed->m_nPedFlags.bStayInSamePlace && (CGeneral::GetRandomNumber() & 1) &&
        m_nCompetence > CTaskComplexKillPedOnFoot::COMPETENCE_CRAP &&
        (CurrentDist > 30.0f || (CurrentDist > 6.0f && bPlayerHasRangeWeapon)))
    {
        pPed->ReleaseCoverPoint();
        pPed->m_pCoverPoint = CCover::FindAndReserveCoverPoint(pPed, m_pTargetPed->GetPosition(), false);
        if (pPed->m_pCoverPoint)
        {
            CVector CoverCoors;
            bool isCover =
                CCover::FindCoordinatesCoverPoint(pPed->m_pCoverPoint, pPed, m_pTargetPed->GetPosition(), CoverCoors);
            CoverCoors.z += 1.0f;
            if (isCover == true && CWorld::GetIsLineOfSightClear(CoverCoors, pPed->GetPosition(), true, true, false,
                                                                 false, false, false, false))
            {
                pPed->GetPedIntelligence()->SetTaskDuckSecondary(6000);
                pFirstSubTask = new CTaskSimpleGoToPoint(PEDMOVE_RUN, CoverCoors, 0.5f, true, false);
                if (pFirstSubTask)
                    return pFirstSubTask;
            }
            else
                pPed->ReleaseCoverPoint();
        }
    }
    // within half the weapon's range
    if (vecToTarget.MagnitudeSqr() <= pWeaponInfo->GetTargetRange() * (pWeaponInfo->GetTargetRange() * 0.25f) &&
        LineOfSightClearForAttack(pPed))
        pFirstSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_GUN_CTRL, pPed);
    else if (pPed->m_nPedFlags.bStayInSamePlace || pPed->m_nPedFlags.bKindaStayInSamePlace)
    {
        if (!LineOfSightClearForAttack(pPed) && !(pWeaponInfo->m_nFlags & WEAPONINFO_THROW))
            pFirstSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_GUN_CTRL, pPed);
        else
            pFirstSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_PAUSE, pPed);
    }
    else
        pFirstSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_SEEK_ENTITY, pPed);
    return pFirstSubTask;
}

CTask *CTaskComplexKillPedOnFootArmed::CreateNextSubTask(CPed *pPed)
{
    if (m_pTargetPed == NULL)
        return NULL;
    CTask *p = NULL;
    bool bPlayerHasRangeWeapon = !m_pTargetPed->GetWeapon()->IsTypeMelee();
    CWeaponInfo *pWeaponInfo = CWeaponInfo::GetWeaponInfo(pPed->GetWeapon()->GetWeaponType(), pPed->GetWeaponSkill());
    float WeaponRange = pWeaponInfo->GetTargetRange();
    float CurrentDist = (m_pTargetPed->GetPosition() - pPed->GetPosition()).Magnitude();
    bool bLOSBlocked = false;
    bool bNeedToMoveInCloser = false;
    switch (m_pSubTask->GetTaskType())
    {
    case CTaskTypes::TASK_COMPLEX_GO_TO_POINT_SHOOTING:
    case CTaskTypes::TASK_SIMPLE_GUN_CTRL:
    case CTaskTypes::TASK_SIMPLE_THROW_CTRL:
        if (!pPed->m_nPedFlags.bStayInSamePlace)
        {
            float SeekDist;
            if (CurrentDist < 3.0f)
                p = CreateSubTask(CTaskTypes::TASK_SIMPLE_GUN_CTRL, pPed);
            else if (CurrentDist > MIN(WeaponRange * 0.8f, 23.0f))
            {
                if (!pPed->m_nPedFlags.bKindaStayInSamePlace)
                {
                    SeekDist = MIN(WeaponRange * 0.6f, 20.0f);
                    p = new CTaskComplexSeekEntity<CEntitySeekPosCalculatorStandard>(m_pTargetPed, 50000, 1000,
                                                                                     SeekDist, 2.0f, 2.0f, true, true);
                }
            }
            else
            {
                if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_GUN_CTRL &&
                    ((CTaskSimpleGunControl *)m_pSubTask)->IsLineOfSightBlocked() &&
                    !pPed->m_nPedFlags.bStayInSamePlace && !pPed->m_nPedFlags.bKindaStayInSamePlace)
                {
                    pPed->Say(CONTEXT_GLOBAL_MOVE_IN, 0, 1.0f, false, false, false);
                    p = new CTaskComplexSeekEntity<CEntitySeekPosCalculatorStandard>(m_pTargetPed, 50000, 1000, 2.0f,
                                                                                     2.0f, 2.0f, true, true);
                }
                else if (bPlayerHasRangeWeapon)
                {
                    if (pPed->m_pCoverPoint && CCover::DoesCoverPointStillProvideCover(
                                                   pPed->m_pCoverPoint, m_pTargetPed->GetPosition()) == true)
                    {
                        CVector CoverCoors;
                        if (CCover::FindCoordinatesCoverPoint(pPed->m_pCoverPoint, pPed, m_pTargetPed->GetPosition(),
                                                              CoverCoors) == true)
                        {
                            if ((pPed->GetPosition() - CoverCoors).Magnitude2D() < 0.75f)
                            {
                                if (pPed->m_pCoverPoint->m_Usage == CCoverPoint::COVUSE_LOWCOVER)
                                {
                                    if (CurrentDist < 12.0f && !pPed->m_nPedFlags.bNotAllowedToDuck)
                                    {
                                        if ((CGeneral::GetRandomNumber() & 3) == 0 &&
                                            pPed->GetPedIntelligence()->GetTaskSecondaryDuck() == NULL)
                                        {
                                            pPed->Say(CONTEXT_GLOBAL_DUCK, 0, 1.0f, false, false, false);
                                            p = new CTaskSimpleDuck(DUCK_STANDALONE, 2500, -1);
                                        }
                                    }
                                }
                                else if ((CGeneral::GetRandomNumber() & 1) == 0)
                                {
                                    if (!(pWeaponInfo->m_nFlags & WEAPONINFO_THROW))
                                    {
                                        p = new CTaskSimpleGunControl(m_pTargetPed, NULL, NULL,
                                                                      FTASK_FIRE_RANDOM_BURSTS, 5, -1);
                                        ((CTaskSimpleGunControl *)p)->SetAimImmediate(m_bAimImmediate);
                                        m_bAimImmediate = false;
                                        m_nShootTimer = CTimer::GetTimeInMilliseconds() + 5000;
                                        m_nLastAttackTime = CTimer::GetTimeInMilliseconds();
                                        m_nStrafeTimer = CTimer::GetTimeInMilliseconds() + 2500;
                                        m_StrafeDirection = STRAFEDIR_RIGHT;
                                        m_bStrafeBack = true;
                                        if (pPed->m_pCoverPoint->m_Usage == CCoverPoint::COVUSE_WALLTOLEFT)
                                            m_StrafeDirection = STRAFEDIR_LEFT;
                                        pPed->GetPedIntelligence()->ClearTaskDuckSecondary();
                                    }
                                }
                            }
                            if (p == NULL)
                                pPed->ReleaseCoverPoint();
                        }
                    }
                }
                if (p == NULL && m_nCompetence > CTaskComplexKillPedOnFoot::COMPETENCE_CRAP && CurrentDist > 6.0f &&
                    bPlayerHasRangeWeapon)
                {
                    if (CGeneral::GetRandomNumber() & 1)
                    {
                        pPed->ReleaseCoverPoint();
                        pPed->m_pCoverPoint = CCover::FindAndReserveCoverPoint(
                            pPed, m_pTargetPed->GetPosition(),
                            m_nCompetence == CTaskComplexKillPedOnFoot::COMPETENCE_GOOD);
                        if (pPed->m_pCoverPoint)
                        {
                            CVector CoverCoors;
                            bool isCover = CCover::FindCoordinatesCoverPoint(pPed->m_pCoverPoint, pPed,
                                                                             m_pTargetPed->GetPosition(), CoverCoors);
                            CoverCoors.z += 1.0f;
                            if (isCover == true &&
                                (CoverCoors - m_pTargetPed->GetPosition()).Magnitude2D() < WeaponRange * 0.75f &&
                                CWorld::GetIsLineOfSightClear(CoverCoors, pPed->GetPosition(), true, true, false, false,
                                                              false, false, false) == true)
                            {
                                if (CPedGroups::GetPedsGroup(pPed))
                                    pPed->Say(CONTEXT_GLOBAL_COVER_ME, 0, 1.0f, false, false, false);
                                pPed->GetPedIntelligence()->SetTaskDuckSecondary(6000);
                                p = new CTaskSimpleGoToPoint(PEDMOVE_RUN, CoverCoors, 0.5f, true, false);
                            }
                            else
                                pPed->ReleaseCoverPoint();
                        }
                    }
                }
                if (p == NULL)
                {
                    if (CurrentDist > 10.0f)
                    {
                        switch (CGeneral::GetRandomNumber() & 3)
                        {
                        case 0:
                            if (!pPed->m_nPedFlags.bKindaStayInSamePlace)
                            {
                                SeekDist = CurrentDist - 4.0f;
                                pPed->Say(CONTEXT_GLOBAL_MOVE_IN, 0, 1.0f, false, false, false);
                                p = new CTaskComplexSeekEntity<CEntitySeekPosCalculatorStandard>(
                                    m_pTargetPed, 50000, 1000, SeekDist, 2.0f, 2.0f, true, true);
                            }
                            break;
                        case 1:
                            if (!pPed->m_nPedFlags.bKindaStayInSamePlace)
                            {
                                m_StrafeDirection = STRAFEDIR_FORWARD;
                                m_nStrafeTimer = CTimer::GetTimeInMilliseconds() + 2000;
                                m_bStrafeBack = false;
                            }
                            break;
                        }
                    }
                    if (CurrentDist > 5.0f && (CGeneral::GetRandomNumber() & 3) == 0)
                    {
                        m_StrafeDirection = STRAFEDIR_LEFT;
                        if (CGeneral::GetRandomNumber() & 1)
                            m_StrafeDirection = STRAFEDIR_RIGHT;
                        CVector VecStart = pPed->GetPosition();
                        CVector VecEnd = pPed->GetMatrix().GetRight() * 2.5f;
                        if (m_StrafeDirection == STRAFEDIR_RIGHT)
                        {
                            VecEnd = VecStart + VecEnd;
                            if (!CWorld::GetIsLineOfSightClear(VecStart, VecEnd, true, true, false, true, false, false,
                                                               false))
                                m_StrafeDirection = STRAFEDIR_LEFT;
                        }
                        else
                        {
                            VecEnd = VecStart - VecEnd;
                            if (!CWorld::GetIsLineOfSightClear(VecStart, VecEnd, true, true, false, true, false, false,
                                                               false))
                                m_StrafeDirection = STRAFEDIR_RIGHT;
                        }
                        m_nStrafeTimer = CTimer::GetTimeInMilliseconds() + 2000;
                        m_bStrafeBack = false;
                    }
                    if (p == NULL)
                    {
                        if (LineOfSightClearForAttack(pPed) == true)
                            p = CreateSubTask(CTaskTypes::TASK_SIMPLE_GUN_CTRL, pPed);
                        else if ((CGeneral::GetRandomNumber() & 3) == 0)
                        {
                            m_StrafeDirection = CGeneral::GetRandomTrueFalse();  // STRAFEDIR_LEFT or _RIGHT
                            m_nStrafeTimer = CTimer::GetTimeInMilliseconds() + 2000;
                            m_bStrafeBack = false;
                        }
                    }
                }
            }
        }
        if (p == NULL)
        {
            p = CreateSubTask(CTaskTypes::TASK_SIMPLE_PAUSE, pPed);
            m_nLastAttackTime = CTimer::GetTimeInMilliseconds();
        }
        if ((CGeneral::GetRandomNumber() & 1) && m_nCompetence > CTaskComplexKillPedOnFoot::COMPETENCE_CRAP &&
            !pPed->m_nPedFlags.bNotAllowedToDuck &&
            !(pPed->m_pCoverPoint && (pPed->m_pCoverPoint->m_Usage == CCoverPoint::COVUSE_WALLTOLEFT ||
                                      pPed->m_pCoverPoint->m_Usage == CCoverPoint::COVUSE_WALLTORIGHT)))
            pPed->GetPedIntelligence()->SetTaskDuckSecondary(6000);
        break;
    case CTaskTypes::TASK_SIMPLE_PAUSE:
    case CTaskTypes::TASK_SIMPLE_STAND_STILL:
        if (!pPed->m_nPedFlags.bStayInSamePlace && !pPed->m_nPedFlags.bKindaStayInSamePlace)
        {
            pPed->Say(CONTEXT_GLOBAL_MOVE_IN, 0, 1.0f, false, false, false);
            p = CreateSubTask(CTaskTypes::TASK_COMPLEX_SEEK_ENTITY, pPed);
            bNeedToMoveInCloser = true;
        }
        else
        {
            CWeaponInfo *pWeaponInfo =
                CWeaponInfo::GetWeaponInfo(pPed->GetWeapon()->GetWeaponType(), pPed->GetWeaponSkill());
            CVector vecToTarget = m_pTargetPed->GetPosition() - pPed->GetPosition();
            if (vecToTarget.MagnitudeSqr() < pWeaponInfo->GetTargetRange() * pWeaponInfo->GetTargetRange() &&
                LineOfSightClearForAttack(pPed))
                p = CreateSubTask(CTaskTypes::TASK_SIMPLE_GUN_CTRL, pPed);
            else
                p = CreateSubTask(CTaskTypes::TASK_SIMPLE_PAUSE, pPed);
        }
        break;
    case CTaskTypes::TASK_COMPLEX_GO_TO_POINT_AND_STAND_STILL:
    case CTaskTypes::TASK_COMPLEX_SEEK_ENTITY:
        if (LineOfSightClearForAttack(pPed) == true)
            p = CreateSubTask(CTaskTypes::TASK_SIMPLE_GUN_CTRL, pPed);
        else
        {
            p = CreateSubTask(CTaskTypes::TASK_SIMPLE_PAUSE, pPed);
            bNeedToMoveInCloser = true;
        }
        break;
    case CTaskTypes::TASK_SIMPLE_DUCK:
        if (LineOfSightClearForAttack(pPed))
            p = CreateSubTask(CTaskTypes::TASK_SIMPLE_GUN_CTRL, pPed);
        else
            p = CreateSubTask(CTaskTypes::TASK_SIMPLE_PAUSE, pPed);
        pPed->m_nPedFlags.bIsDucking = false;
        break;
    case CTaskTypes::TASK_SIMPLE_GO_TO_POINT:
        if (LineOfSightClearForAttack(pPed) == true)
            p = CreateSubTask(CTaskTypes::TASK_SIMPLE_GUN_CTRL, pPed);
        else
            p = CreateSubTask(CTaskTypes::TASK_SIMPLE_PAUSE, pPed);
        break;
    }
    if (bNeedToMoveInCloser)
    {
        if (m_iNeedToMoveInCloserTime == 0)
            m_iNeedToMoveInCloserTime = CTimer::GetTimeInMilliseconds();
    }
    else
        m_iNeedToMoveInCloserTime = 0;
    return p;
}

// Whether pPed is within 2 m of the line from its player leader to his lock-on target, on the target's side of the
// leader and within 10 m of him
bool CTaskComplexKillPedOnFootArmed::IsPedInLeaderFiringLine(CPed *pPed) const
{
    CPedGroup *pPedGroup = CPedGroups::GetPedsGroup(pPed);
    if (pPedGroup == NULL)
        return false;
    CPed *pLeader = pPedGroup->GetGroupMembership()->GetLeader();
    if (pLeader && pLeader->IsPlayer() == true && pLeader->GetWeaponLockOnTarget() &&
        !pLeader->GetWeapon()->IsTypeMelee())
    {
        const CVector &v = pLeader->GetPosition();
        CVector w;
        w.FromSubtract(pLeader->GetWeaponLockOnTarget()->GetPosition(), v);
        w.z = 0.0f;
        w.Normalise();
        CVector pv;
        pv.FromSubtract(pPed->GetPosition(), v);
        const float t = DotProduct(pv, w);
        CVector vPos = w;
        vPos *= t;
        vPos += v;
        w.FromSubtract(vPos, pPed->GetPosition());
        w.z = 0.0f;
        const float f2 = w.MagnitudeSqr();
        if (f2 < 4.0f)
        {
            CVector w1;
            w1.FromSubtract(pLeader->GetWeaponLockOnTarget()->GetPosition(), v);
            CVector w2;
            w2.FromSubtract(pPed->GetPosition(), v);
            if (DotProduct(w1, w2) > 0.0f)
            {
                CVector w3;
                w3.FromSubtract(pPed->GetPosition(), pLeader->GetPosition());
                const float f3 = w3.MagnitudeSqr();
                if (f3 < 100.0f)
                    return true;
            }
        }
    }
    return false;
}

// The seek case's three GUN_CTRL creations are an else-if chain that stores pNewSubtask, as the PC 1.0 build has it
// (#2436): the original's line table starts the second and third tests five columns after the first (7368:11, 7372:16,
// 7376:16: `else ` before each `if`); three `return CreateSubTask(...)` give the same code and DWARF.
CTask *CTaskComplexKillPedOnFootArmed::ControlSubTask(CPed *pPed)
{
    CTask *pNewSubtask = m_pSubTask;
    CWeaponInfo *pWeaponInfo = CWeaponInfo::GetWeaponInfo(pPed->GetWeapon()->GetWeaponType(), pPed->GetWeaponSkill());
    if (m_bNewTarget)
        return CreateFirstSubTask(pPed);
    if (m_pTargetPed == NULL || m_pTargetPed->m_nHealth <= 0.0f)
        return NULL;
    {
        if ((m_nDuckingConditions & CTaskComplexKillPedOnFoot::DUCK_RANDOMLY) &&
            CTimer::GetTimeInMilliseconds() > m_nDuckTimer + m_nTimeToDuck + 2000 && !pPed->m_nPedFlags.bIsDucking)
        {
            if ((m_pTargetPed->GetPosition() - pPed->GetPosition()).MagnitudeSqr() < 400.0f &&
                CGeneral::GetRandomNumberInRange(0, 100) < m_nPercentageDuckChance)
                pPed->GetPedIntelligence()->SetTaskDuckSecondary(m_nTimeToDuck);
            m_nDuckTimer = CTimer::GetTimeInMilliseconds();
        }
        else if ((m_nDuckingConditions & CTaskComplexKillPedOnFoot::DUCK_WHEN_PLAYER_SHOOTING) &&
                 m_bShotFiredByPlayerFlag)
        {
            if (CGeneral::GetRandomNumberInRange(0, 100) < m_nPercentageDuckChance)
            {
                if (pPed->GetPedIntelligence()->GetTaskDuck(true))
                    pPed->GetPedIntelligence()->GetTaskDuck(true)->SetDuckTimer(m_nTimeToDuck);
                else
                    pPed->GetPedIntelligence()->SetTaskDuckSecondary(m_nTimeToDuck);
            }
        }
        CTaskSimpleDuck *pDuckTask = pPed->GetPedIntelligence()->GetTaskDuck(true);
        if (pDuckTask)
            pDuckTask->PassiveControlDuck();
        if (pNewSubtask != m_pSubTask)
            return pNewSubtask;
        switch (pNewSubtask->GetTaskType())
        {
        // An empty case before the seek-entity case (#1122) puts line 7359's CTimer word third in the literal pool
        // (SimplifyCFG drops it and moves the last case into its slot, so ISel's reverse post-order visits the
        // seek-entity case first); the line table has room for it (7340-7348). Its label is undecidable: any value gives
        // the same bytes and DWARF on armv7, and arm64 (no literal pool) matches with or without the empty case.
        case CTaskTypes::TASK_SIMPLE_PAUSE:
            break;
        case CTaskTypes::TASK_COMPLEX_SEEK_ENTITY:
        {
            bool bStopAndAttack = false;
            bool bInLeaderFiringLine = false;
            if (!pPed->m_nPedFlags.bStayInSamePlace &&
                (m_pTargetPed->GetPosition() - pPed->GetPosition()).Magnitude() < pWeaponInfo->GetTargetRange() * 0.5f)
            {
                if (DotProduct(m_pTargetPed->m_vecMoveSpeed, pPed->GetMatrix().GetForward()) < 0.0f)
                    bStopAndAttack = true;
                else if (CTimer::GetTimeInMilliseconds() - m_nLastAttackTime > 2000)
                    bStopAndAttack = true;
            }
            if (IsPedInLeaderFiringLine(pPed) == true)
                pNewSubtask = CreateSubTask(CTaskTypes::TASK_SIMPLE_GUN_CTRL, pPed);
            else if ((bStopAndAttack || pPed->m_nPedFlags.bStayInSamePlace) && LineOfSightClearForAttack(pPed) == true)
                pNewSubtask = CreateSubTask(CTaskTypes::TASK_SIMPLE_GUN_CTRL, pPed);
            else if (m_pTargetPed->m_nPhysicalFlags.bIsInWater && LineOfSightClearForAttack(pPed) == true)
                pNewSubtask = CreateSubTask(CTaskTypes::TASK_SIMPLE_GUN_CTRL, pPed);
            else if (CPedGroups::GetPedsGroup(pPed))
                pPed->Say(CONTEXT_GLOBAL_COVER_ME, 0, 1.0f, false, false, false);
            break;
        }
        case CTaskTypes::TASK_SIMPLE_GUN_CTRL:
        {
            float fRange2Target = (m_pTargetPed->GetPosition() - pPed->GetPosition()).Magnitude();
            if (fRange2Target > pWeaponInfo->GetTargetRange() ||
                (fRange2Target > pWeaponInfo->GetTargetRange() * 0.5f && !pPed->m_nPedFlags.bStayInSamePlace &&
                 CTimer::GetTimeInMilliseconds() > m_nLastAttackTime + 2500) ||
                (fRange2Target > 4.0f && !pPed->m_nPedFlags.bStayInSamePlace &&
                 CTimer::GetTimeInMilliseconds() > m_nShootTimer))
                ((CTaskSimpleGunControl *)m_pSubTask)->ChangeFiringTask(FTASK_END, NULL, NULL, NULL);
            else if (!LineOfSightClearForAttack(pPed))
                ((CTaskSimpleGunControl *)m_pSubTask)->ChangeFiringTask(FTASK_END, NULL, NULL, NULL);
            CTaskSimpleUseGun *pGunTask = pPed->GetPedIntelligence()->GetTaskUseGun();
            if (pGunTask)
            {
                if (CPedGroups::GetPedsGroup(pPed))
                    pPed->Say(CONTEXT_GLOBAL_SURROUNDED, 0, 1.0f, false, false, false);
                CVector2D MoveDir(0.0f, 0.0f);
                if (!m_pTargetPed->m_nPhysicalFlags.bIsInWater)
                {
                    if (CTimer::GetTimeInMilliseconds() < m_nStrafeTimer && !pPed->m_nPedFlags.bStayInSamePlace)
                    {
                        switch (m_StrafeDirection)
                        {
                        case STRAFEDIR_LEFT:
                            MoveDir.x = -1.0f;
                            break;
                        case STRAFEDIR_RIGHT:
                            MoveDir.x = 1.0f;
                            break;
                        case STRAFEDIR_FORWARD:
                            MoveDir.y = -1.0f;
                            break;
                        case STRAFEDIR_BACK:
                            MoveDir.y = 1.0f;
                            break;
                        }
                    }
                    else if (fRange2Target < 4.0f && !pPed->m_nPedFlags.bStayInSamePlace)
                        MoveDir.y = 1.0f;
                    else if (m_bStrafeBack)
                    {
                        switch (m_StrafeDirection)
                        {
                        case STRAFEDIR_LEFT:
                            m_StrafeDirection = STRAFEDIR_RIGHT;
                            break;
                        case STRAFEDIR_RIGHT:
                            m_StrafeDirection = STRAFEDIR_LEFT;
                            break;
                        case STRAFEDIR_FORWARD:
                            m_StrafeDirection = STRAFEDIR_BACK;
                            break;
                        case STRAFEDIR_BACK:
                            m_StrafeDirection = STRAFEDIR_FORWARD;
                            break;
                        }
                        m_bStrafeBack = false;
                        m_nStrafeTimer = CTimer::GetTimeInMilliseconds() + 2500;
                    }
                }
                if (pDuckTask)
                {
                    if (m_StrafeDirection == STRAFEDIR_LEFT || m_StrafeDirection == STRAFEDIR_RIGHT)
                    {
                        if (CTimer::GetTimeInMilliseconds() > m_nTimeOfLastRoll + 3000)
                        {
                            pDuckTask->ControlDuckMove(MoveDir);
                            m_nTimeOfLastRoll = CTimer::GetTimeInMilliseconds();
                        }
                        else
                            pDuckTask->ControlDuckMove(CVector2D(0.0f, 0.0f));
                    }
                    else
                        pDuckTask->ControlDuckMove(MoveDir);
                }
                else
                    pGunTask->ControlGunMove(&MoveDir);
            }
            break;
        }
        }
    }
    return pNewSubtask;
}

CTask *CTaskComplexKillPedOnFootArmed::CreateSubTask(int iSubTaskType, CPed *pPed)
{
    CWeaponInfo *pWeaponInfo = CWeaponInfo::GetWeaponInfo(pPed->GetWeapon()->GetWeaponType(), pPed->GetWeaponSkill());
    CTask *pSubTask = NULL;
    switch (iSubTaskType)
    {
    case CTaskTypes::TASK_SIMPLE_GUN_CTRL:
        if (pWeaponInfo->m_nFlags & WEAPONINFO_THROW)
            pSubTask = new CTaskSimpleThrowControl(m_pTargetPed, NULL);
        else
        {
            uint8 nTask = LineOfSightClearForAttack(pPed) ? FTASK_FIRE_RANDOM_BURSTS : FTASK_AIM;
            pSubTask = new CTaskSimpleGunControl(m_pTargetPed, NULL, NULL, nTask, 5, -1);
            ((CTaskSimpleGunControl *)pSubTask)->SetAimImmediate(m_bAimImmediate);
            m_bAimImmediate = false;
            m_nShootTimer = CTimer::GetTimeInMilliseconds() + CGeneral::GetRandomNumberInRange(4000, 8000);
            if (CPedGroups::GetPedsGroup(pPed))
                pPed->Say(CONTEXT_GLOBAL_SURROUNDED, 0, 1.0f, false, false, false);
        }
        m_nLastAttackTime = CTimer::GetTimeInMilliseconds();
        m_nLosBlockedTime = 0;
        break;
    case CTaskTypes::TASK_SIMPLE_STAND_STILL:
        pSubTask = new CTaskSimpleStandStill(CTaskSimpleStandStill::ms_iStandStillTime, false, false, 8.0f);
        break;
    case CTaskTypes::TASK_SIMPLE_PAUSE:
    {
        {
            CTaskSimpleStandStill taskStandStill(0, false, false, 8.0f);
            taskStandStill.ProcessPed(pPed);
        }
        pSubTask = new CTaskSimplePause(100);
        break;
    }
    case CTaskTypes::TASK_SIMPLE_DUCK:
        pSubTask = new CTaskSimpleDuck(DUCK_STANDALONE, m_nTimeToDuck, -1);
        break;
    case CTaskTypes::TASK_COMPLEX_SEEK_ENTITY:
    {
        const float fMaxRadius = 6.0f;
        const float fMinRadius = 1.0f;
        const float fMinTime = 3000.0f;
        const float fMaxTime = 8000.0f;
        float fTimeLapsed = 0.0f;
        if (m_iNeedToMoveInCloserTime)
            fTimeLapsed = CTimer::GetTimeInMilliseconds() - m_iNeedToMoveInCloserTime;
        float fRadius;
        CVector vTargetPos = m_pTargetPed->GetPosition();
        if (fTimeLapsed < fMinTime)
            pSubTask = new CTaskComplexSeekEntity<CEntitySeekPosCalculatorStandard>(m_pTargetPed, 50000, 1000,
                                                                                    fMaxRadius, 2.0f, 2.0f, true, true);
        else if (fTimeLapsed > fMaxTime)
        {
            CVector vDir;
            vDir.FromSubtract(m_pTargetPed->GetPosition(), pPed->GetPosition());
            vDir.z = 0.0f;
            vDir.Normalise();
            CVector vNorm(-vDir.y, vDir.x, 0.0f);
            vNorm *= 1.5f;
            CVector v1;
            v1.FromAdd(m_pTargetPed->GetPosition(), vNorm);
            CVector v2;
            v2.FromSubtract(m_pTargetPed->GetPosition(), vNorm);
            if (CWorld::GetIsLineOfSightClear(m_pTargetPed->GetPosition(), v1, true, true, false, false, true, false,
                                              false) == true)
                pSubTask = new CTaskComplexGoToPointAndStandStill(
                    PEDMOVE_RUN, v1, CTaskComplexGoToPointAndStandStill::ms_fTargetRadius,
                    CTaskComplexGoToPointAndStandStill::ms_fSlowDownDistance, false, false);
            else if (CWorld::GetIsLineOfSightClear(m_pTargetPed->GetPosition(), v2, true, true, false, false, true,
                                                   false, false) == true)
                pSubTask = new CTaskComplexGoToPointAndStandStill(
                    PEDMOVE_RUN, v2, CTaskComplexGoToPointAndStandStill::ms_fTargetRadius,
                    CTaskComplexGoToPointAndStandStill::ms_fSlowDownDistance, false, false);
            else
                pSubTask = new CTaskComplexSeekEntity<CEntitySeekPosCalculatorStandard>(
                    m_pTargetPed, 50000, 1000, fMinRadius, 2.0f, 2.0f, true, true);
        }
        else
        {
            fRadius = (fTimeLapsed - fMinTime) * (fMinRadius - fMaxRadius) / (fMaxTime - fMinTime) + fMaxRadius;
            pSubTask = new CTaskComplexSeekEntity<CEntitySeekPosCalculatorStandard>(m_pTargetPed, 50000, 1000, fRadius,
                                                                                    2.0f, 2.0f, true, true);
        }
        if (m_pTargetPed && m_pTargetPed->IsPlayer() == true)
        {
            if (pPed->GetPedType() == PEDTYPE_COP)
            {
                if (FindPlayerWanted(-1)->m_nCopsInPursuit >= 2)
                {
                    if (pPed->Say(CONTEXT_GLOBAL_CHASE_FOOT, 0, 1.0f, false, false, false) > -1)
                        m_pTargetPed->Say(CONTEXT_GLOBAL_CHASED, 3500, 1.0f, false, false, false);
                }
                else
                {
                    if (pPed->Say(CONTEXT_GLOBAL_SOLO, 0, 1.0f, false, false, false) > -1)
                        m_pTargetPed->Say(CONTEXT_GLOBAL_CHASED, 3500, 1.0f, false, false, false);
                }
            }
            else if (CPedGroups::GetPedsGroup(pPed))
                pPed->Say(CONTEXT_GLOBAL_CHASE_FOOT, 0, 1.0f, false, false, false);
        }
        break;
    }
    }
    return pSubTask;
}

bool CTaskComplexKillPedOnFootArmed::LineOfSightClearForAttack(CPed *pPed)
{
    CWeaponInfo *pWeaponInfo = CWeaponInfo::GetWeaponInfo(pPed->GetWeapon()->GetWeaponType(), pPed->GetWeaponSkill());
    // in an interior, or after the player in an interior or as a mission ped: trust a result for 5 s, not 10, and
    // look again after a smaller move on a slow device
    uint32 nTimePeriod = 10000;
    float fMoveDistSqr = 9.0f;
    if (pPed->GetAreaCode() != AREA_MAIN_MAP ||
        (m_pTargetPed && m_pTargetPed->IsPlayer() == true &&
         (CGame::currArea != AREA_MAIN_MAP || pPed->GetCharCreatedBy() == MISSION_CHAR)))
    {
        if (g_LoadMonitor.GetProcLevel() < eProcLevelHigh)
            fMoveDistSqr = 4.0f;
        nTimePeriod = 5000;
    }
    if (CTimer::GetTimeInMilliseconds() - m_nLosClearTime < nTimePeriod)
        return true;
    if (CTimer::GetTimeInMilliseconds() - m_nLosBlockedTime <= nTimePeriod &&
        (m_pTargetPed == NULL ||
         (m_pTargetPed->GetPosition() - m_vecLosBlockedTargetPos).MagnitudeSqr() <= fMoveDistSqr) &&
        (pPed->GetPosition() - m_vecLosBlockedOurPos).MagnitudeSqr() <= fMoveDistSqr)
        return false;
    {
        CVector vecGunPos(0.1f, 0.0f, 0.0f);
        if (!pPed->m_nPedFlags.bIsDucking)
            pPed->GetTransformedBonePosition(vecGunPos, BONETAG_HEAD, false);
        else
            vecGunPos = pPed->GetPosition() + CVector(0.0f, 0.0f, 0.25f);
        CVector vecTargetPos(0.1f, 0.0f, 0.0f);
        m_pTargetPed->GetTransformedBonePosition(vecTargetPos, BONETAG_HEAD, false);
        bool bColl;
        bool bTargetPedInVehicle = m_pTargetPed && m_pTargetPed->m_nPedFlags.bInVehicle && m_pTargetPed->m_pMyVehicle;
        if (bTargetPedInVehicle)
        {
            bColl = m_pTargetPed->m_pMyVehicle->GetUsesCollision();
            m_pTargetPed->m_pMyVehicle->SetUsesCollision(false);
        }
        bool bRet;
        if (CWorld::GetIsLineOfSightClear(vecGunPos, vecTargetPos, true, true, false, true, false, true, false) == true)
        {
            m_nLosClearTime = CTimer::GetTimeInMilliseconds();
            m_nLosBlockedTime = 0;
            bRet = true;
        }
        else
        {
            bRet = false;
            m_nLosClearTime = 0;
            m_nLosBlockedTime = CTimer::GetTimeInMilliseconds();
            m_vecLosBlockedTargetPos = m_pTargetPed->GetPosition();
            m_vecLosBlockedOurPos = pPed->GetPosition();
        }
        if (bTargetPedInVehicle == true)
            m_pTargetPed->m_pMyVehicle->SetUsesCollision(bColl);
        return bRet;
    }
}

// ---- CTaskSimpleGangDriveBy (TaskAttack.cpp:7764)

float CTaskSimpleGangDriveBy::ANIM_LOOP_START = 0.2667f;
float CTaskSimpleGangDriveBy::ANIM_LOOP_END = 0.4333f;
float CTaskSimpleGangDriveBy::ANIM_LOOP_FIRE = 0.3f;

CTaskSimpleGangDriveBy::CTaskSimpleGangDriveBy(CEntity *pTargetEntity, const CVector *pVecTarget, float fAbortRange,
                                               int8 nFrequencyPercentage, int8 nDrivebyStyle, bool bSeatRHS)
    : CTaskSimple(),
      m_bIsFinished(false),
      m_bAnimsReferenced(false),
      m_bSeatRHS(bSeatRHS),
      m_bInRangeToShoot(false),
      m_bInWeaponRange(false),
      m_bReachedAbortRange(false),
      m_bFromScriptCommand(false),
      m_fAbortRange(fAbortRange),
      m_nFrequencyPercentage(nFrequencyPercentage),
      m_nDrivebyStyle(nDrivebyStyle),
      m_pTargetEntity(pTargetEntity),
      m_vecCoords(0.0f, 0.0f, 0.0f)
{
    m_nNextCommand = GCOMMAND_AIM;
    m_nLastCommand = GCOMMAND_NONE;
    m_nBurstShots = -1;
    m_nFakeShootDirn = -1;
    m_nAttackTimer = -1;
    m_nLOSCheckTime = 0;
    m_nLOSBlocked = true;
    m_pAnim = NULL;
    m_nRequiredAnim = ANIM_STD_NUM;  // none chosen yet
    m_nRequiredAnimGroup = ANIM_STD_PED;  // chosen from the vehicle by ProcessPed
    m_pWeaponInfo = NULL;
    if (m_pTargetEntity)
        REGREF(m_pTargetEntity, &m_pTargetEntity);
    if (pVecTarget)
        m_vecCoords = *pVecTarget;
}

CTaskSimpleGangDriveBy::~CTaskSimpleGangDriveBy()
{
    if (m_bAnimsReferenced)
    {
        CAnimBlock *pAnimBlock = CAnimManager::GetAnimBlendAssoc(m_nRequiredAnimGroup)->GetAnimBlock();
        int32 blockIndex = pAnimBlock - CAnimManager::ms_aAnimBlocks;
        CAnimManager::RemoveAnimBlockRef(blockIndex);
    }
    if (m_pAnim)
        m_pAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
    if (m_pTargetEntity)
        m_pTargetEntity->CleanUpOldReference(&m_pTargetEntity);
}

bool CTaskSimpleGangDriveBy::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    if (iPriority == ABORT_PRIORITY_URGENT || iPriority == ABORT_PRIORITY_IMMEDIATE)
    {
        // only a damage event that killed the ped, seen first hand, stops the drive-by
        if (pEvent && pEvent->GetEventType() == CEventTypes::EVENT_DAMAGE &&
            (!((const CEventDamage *)pEvent)->HasKilledPed() || !((const CEventDamage *)pEvent)->m_bWitnessedFirstHand))
            return false;
        m_nNextCommand = GCOMMAND_END_NOW;
        if (ManageAnim(pPed) == true)
        {
            m_nLastCommand = m_nNextCommand;
            if (iPriority == ABORT_PRIORITY_IMMEDIATE)
                m_pAnim->SetBlendDelta(-1000.0f);
            else if (!m_pAnim->IsFlagSet(ABA_FLAG_ISPLAYING))
                m_pAnim->SetFlag(ABA_FLAG_ISPLAYING);
        }
        if (pPed->GetPlayerData())
            pPed->GetPlayerData()->m_bFreeAiming = true;
        if (pPed->IsPlayer() == true)
            ((CPlayerPed *)pPed)->GetPlayerInfoForThisPlayerPed()->bCanDoDriveBy = true;
        if (m_pAnim)
        {
            if (!m_pAnim->IsFlagSet(ABA_FLAG_ISPLAYING) &&
                (m_pAnim->GetBlendDelta() > 0.0f ||
                 (m_pAnim->GetBlendAmount() > 0.0f && m_pAnim->GetBlendDelta() >= 0.0f)))
                m_pAnim->SetBlendDelta(-8.0f);
            m_pAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
            m_pAnim = NULL;
        }
        m_bIsFinished = true;
        return true;
    }
    m_nNextCommand = GCOMMAND_END_LEISURE;
    return false;
}

// GetHealth() is the field (no inlined call in the DWARF), nGroup isn't a local and nDoor starts at 0 (its location
// list), with no byte change.
bool CTaskSimpleGangDriveBy::ProcessPed(CPed *pPed)
{
    CWeaponInfo *pWeaponInfo = CWeaponInfo::GetWeaponInfo(pPed->GetWeapon()->GetWeaponType(), pPed->GetWeaponSkill());
    if (pWeaponInfo && pWeaponInfo->GetWeaponFireType() != FIRETYPE_INSTANT_HIT)
        return true;
    if (pPed->m_pMyVehicle && pPed->m_pMyVehicle->CanPedLeanOut(pPed) != true)
        return true;
    if (m_bIsFinished)
        return true;
    if (m_nLOSCheckTime == 0)
        m_nLOSCheckTime = CTimer::GetTimeInMilliseconds() + CGeneral::GetRandomNumberInRange(0, 1000);
    if (m_pWeaponInfo == NULL)
        m_pWeaponInfo = CWeaponInfo::GetWeaponInfo(pPed->GetWeapon()->GetWeaponType(), pPed->GetWeaponSkill());
    if (!pPed->m_nPedFlags.bInVehicle || !pPed->m_pMyVehicle || pPed->m_nHealth < 1.0f)
    {
        MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL);
        return true;
    }
    if (!pPed->IsPlayer())
        pPed->m_nPedFlags.bTestForShotInVehicle = true;
    if (m_nRequiredAnimGroup == ANIM_STD_PED)
    {
        if (pPed->m_pMyVehicle->GetVehicleType() == VEHICLE_TYPE_QUADBIKE)
        {
            m_nRequiredAnimGroup = ANIM_QUAD_DRIVEBY;
            m_bSeatRHS = false;
        }
        else if (pPed->m_pMyVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
        {
            if (((CBike *)pPed->m_pMyVehicle)->RideAnimData.m_animGroup == ANIM_BIKE_PED &&
                pPed->m_pMyVehicle->pDriver == pPed)
                m_nRequiredAnimGroup = ANIM_COP_DRIVEBY;
            else
                m_nRequiredAnimGroup = ANIM_BIKE_DRIVEBY;
            m_bSeatRHS = false;
        }
        else
        {
            if (pPed->m_pMyVehicle->GetVehicleType() == VEHICLE_TYPE_CAR)
            {
                // open the window by the passenger's seat (the driver doesn't drive-by here)
                uint8 nDoor = 0;
                if (pPed->m_pMyVehicle->pPassengers[0] == pPed)
                {
                    nDoor = CAR_DOOR_RF;
                    m_bSeatRHS = true;
                }
                else if (pPed->m_pMyVehicle->pPassengers[1] == pPed)
                {
                    nDoor = CAR_DOOR_LR;
                    m_bSeatRHS = false;
                }
                else if (pPed->m_pMyVehicle->pPassengers[2] == pPed)
                {
                    nDoor = CAR_DOOR_RR;
                    m_bSeatRHS = true;
                }
                if (nDoor != CAR_NULL)
                    pPed->m_pMyVehicle->SetWindowOpenFlag(nDoor);
            }
            m_nRequiredAnimGroup = ANIM_GANG_DRIVEBY;
        }
        if (!pPed->IsPlayer() && pPed->m_pWeaponClump == NULL)
            pPed->AddWeaponModel(
                CWeaponInfo::GetWeaponInfo(pPed->GetWeapon()->GetWeaponType(), WEAPONSKILL_STD)->GetModelId());
    }
    if (pPed->IsPlayer() == true)
        PlayerTarget(pPed);
    else
        LookForTarget(pPed);
    if (m_nRequiredAnimGroup == ANIM_COP_DRIVEBY && pPed->m_pMyVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
        ((CBike *)pPed->m_pMyVehicle)->m_nFixLeftHand = true;
    if (ManageAnim(pPed) == true)
    {
        if (m_pAnim->IsFlagSet(ABA_FLAG_ISPLAYING) && m_pAnim->GetCurrentTime() > ANIM_LOOP_FIRE &&
            m_pAnim->GetCurrentTime() - m_pAnim->GetTimeStep() <= ANIM_LOOP_FIRE &&
            (m_nLastCommand == GCOMMAND_FIRE || m_nLastCommand == GCOMMAND_FIREBURST))
            FireGun(pPed);
        if (!m_pAnim->IsFlagSet(ABA_FLAG_ISPLAYING) && m_nAttackTimer <= 0 &&
            (m_nNextCommand == GCOMMAND_FIRE || m_nNextCommand == GCOMMAND_FIREBURST) &&
            (m_pAnim->GetCurrentTime() < m_pAnim->GetTotalTime() || m_pAnim->GetBlendDelta() >= 0.0f))
        {
            m_pAnim->SetFlag(ABA_FLAG_ISPLAYING);
            m_nBurstShots = CGeneral::GetRandomNumberInRange(1, (int32)(m_pWeaponInfo->GetWeaponAmmo() * 0.5f));
            m_nLastCommand = m_nNextCommand;
            m_nNextCommand = GCOMMAND_NONE;
        }
        else if (!m_pAnim->IsFlagSet(ABA_FLAG_ISPLAYING) && m_nNextCommand == GCOMMAND_END_NOW)
        {
            m_pAnim->SetFlag(ABA_FLAG_ISPLAYING);
            m_nLastCommand = m_nNextCommand;
            m_nNextCommand = GCOMMAND_END_NOW;
        }
        else if (!m_pAnim->IsFlagSet(ABA_FLAG_ISPLAYING) && m_pAnim->GetAnimId() != m_nRequiredAnim)
            m_pAnim->SetFlag(ABA_FLAG_ISPLAYING);
        else if (m_nLastCommand == GCOMMAND_AIM && m_pAnim->IsFlagSet(ABA_FLAG_ISPLAYING) &&
                 m_pAnim->GetAnimId() == m_nRequiredAnim && m_pAnim->GetCurrentTime() > ANIM_LOOP_START &&
                 m_pAnim->GetCurrentTime() - m_pAnim->GetTimeStep() <= ANIM_LOOP_START)
        {
            m_pAnim->ClearFlag(ABA_FLAG_ISPLAYING);
            m_pAnim->SetCurrentTime(ANIM_LOOP_START);
        }
        if (m_pAnim->GetAnimId() == m_nRequiredAnim && m_pAnim->GetCurrentTime() > ANIM_LOOP_END &&
            m_pAnim->GetCurrentTime() - m_pAnim->GetTimeStep() <= ANIM_LOOP_END)
        {
            if (pPed->GetWeapon()->GetWeaponState() == WEAPONSTATE_RELOADING && m_nNextCommand <= GCOMMAND_FIRE)
            {
                m_nNextCommand = GCOMMAND_FIRE;
                m_nAttackTimer = 2000;
            }
            else if ((m_nNextCommand == GCOMMAND_FIRE || m_nNextCommand == GCOMMAND_FIREBURST ||
                      (m_nLastCommand == GCOMMAND_FIREBURST && m_nBurstShots > 0)) &&
                     m_bInRangeToShoot)
            {
                m_pAnim->SetCurrentTime(ANIM_LOOP_START);
                m_pAnim->SetFlag(ABA_FLAG_ISPLAYING);
                if (m_nNextCommand > m_nLastCommand)
                    m_nLastCommand = m_nNextCommand;
                m_nNextCommand = GCOMMAND_NONE;
                if (m_nLastCommand == GCOMMAND_FIREBURST)
                    m_nBurstShots -= 1;
                else
                    m_nBurstShots = 0;
            }
            else if (m_nNextCommand == GCOMMAND_AIM)
            {
                m_pAnim->SetCurrentTime(ANIM_LOOP_START);
                m_pAnim->ClearFlag(ABA_FLAG_ISPLAYING);
                m_nNextCommand = GCOMMAND_NONE;
                m_nLastCommand = GCOMMAND_AIM;
                m_nAttackTimer = -1;
            }
        }
    }
    if (m_nLastCommand != GCOMMAND_NONE && m_nLastCommand <= GCOMMAND_FIREBURST && m_pAnim &&
        (m_pAnim->GetBlendAmount() > 0.5f ||
         (m_pAnim->GetBlendDelta() > 0.0f && !m_pAnim->IsFlagSet(ABA_FLAG_ISPLAYING))))
        AimGun(pPed);
    if (m_nAttackTimer < 0)
        m_nAttackTimer = CGeneral::GetRandomNumberInRange(200, (100 - m_nFrequencyPercentage) * 100);
    else
        m_nAttackTimer -= CTimer::GetTimeElapsedInMilliseconds();
    if (pPed->IsPlayer() == true)
    {
        if (m_nNextCommand <= GCOMMAND_FIREBURST)
        {
            m_nAttackTimer = 0;
            CPad *pPad = ((CPlayerPed *)pPed)->GetPadFromPlayer();
            if (pPad->GetWeapon(pPed, true))
                m_nNextCommand = GCOMMAND_FIRE;
            else
                m_nNextCommand = GCOMMAND_AIM;
        }
    }
    else if (m_nNextCommand == GCOMMAND_NONE)
    {
        // GCOMMAND_NONE comes first: case GCOMMAND_AIM's test is line 8105, seven lines after the switch (line 8098)
        switch (m_nLastCommand)
        {
        case GCOMMAND_NONE:
            if (m_bInWeaponRange)
                m_nNextCommand = GCOMMAND_AIM;
            break;
        case GCOMMAND_AIM:
            if (m_nFrequencyPercentage == 0 && m_bInWeaponRange)
                m_nNextCommand = GCOMMAND_AIM;
            else if (m_bInRangeToShoot)
                m_nNextCommand = GCOMMAND_FIREBURST;
            else if (m_nAttackTimer <= 0)
                m_nAttackTimer = 2 * CTimer::GetTimeElapsedInMilliseconds();
            break;
        case GCOMMAND_END_LEISURE:
        case GCOMMAND_END_NOW:
            m_nNextCommand = GCOMMAND_END_NOW;
            break;
        // Three copies of the same body (GCOMMAND_NONE, the fire/reload cases, default), as in the original (#728):
        // their shared block has line 0 (tail-merged copies); GCOMMAND_NONE's copy is its own (lines 8100-8103, the
        // AIM case's test at 8105); with one copy for FIRE..PISTOLWHIP and default (a default alone, or the labels
        // stacked on it) the function is 1704 bytes, with NONE stacked on them 1720; three copies give the original's
        // 1708. GCOMMAND_PISTOLWHIP (5) has no label and goes to default: the switch has 8 successors, so the AIM case
        // gets 1/8, which scales the integer block frequencies (the rarest block is that case's timer store) so that
        // the AimGun call is laid out after the blend test. With all of FIRE..PISTOLWHIP labelled (9 successors) the
        // two edges into AimGun tie and it follows the flag test; 6 successors (one of them labelled) also works, 7
        // doesn't. Which value is unlabelled isn't in the binary
        case GCOMMAND_FIRE:
        case GCOMMAND_FIREBURST:
        case GCOMMAND_RELOAD:
            if (m_bInWeaponRange)
                m_nNextCommand = GCOMMAND_AIM;
            break;
        default:
            if (m_bInWeaponRange)
                m_nNextCommand = GCOMMAND_AIM;
            break;
        }
    }
    if (m_nLastCommand != GCOMMAND_RELOAD && m_pAnim == NULL &&
        (m_nLastCommand == GCOMMAND_END_NOW || m_nNextCommand == GCOMMAND_END_NOW))
        m_bIsFinished = true;
    if (pPed->IsPlayer() == true)
        pPed->GetWeapon()->Update(pPed);
    const float fSpeedSqr = pPed->m_pMyVehicle->m_vecMoveSpeed.x * pPed->m_pMyVehicle->m_vecMoveSpeed.x +
                            pPed->m_pMyVehicle->m_vecMoveSpeed.y * pPed->m_pMyVehicle->m_vecMoveSpeed.y;
    if (fSpeedSqr > 0.5f)
        pPed->Say(CONTEXT_GLOBAL_CAR_DRIVEBY_TOO_FAST, 0, 1.0f, false, false, false);
    else if (fSpeedSqr < 0.01f)
        pPed->Say(CONTEXT_GLOBAL_CAR_DRIVEBY_BURN_RUBBER, 0, 1.0f, false, false, false);
    return false;
}

// The abort-range tests, the three side styles falling through to one side test and the side tests as two ifs are the
// PC 1.0 build's forms (#2436), and Android's line table has them too: line 8201's rows are the `!`, the member and
// the `&&` (5, 6, 27) and 8204 starts after `else if(` (10); the side test is a row of its own at the start of its
// first condition (8289:12, 8305:12), where `||` puts the row at the operator and three complete cases leave the
// tail-merged test none. The code is the same either way.
void CTaskSimpleGangDriveBy::LookForTarget(CPed *pPed)
{
    float GANG_DRIVEBY_RANGE = m_pWeaponInfo->GetWeaponRange();
    CVector vecDelta;
    if (m_pTargetEntity)
        vecDelta = m_pTargetEntity->GetMatrix() * m_vecCoords - pPed->GetPosition();
    else
        vecDelta = m_vecCoords - pPed->GetPosition();
    float fRangeToTarget = vecDelta.Magnitude();
    float fAngleToTarget = CMaths::ATan2(-vecDelta.x, vecDelta.y) - pPed->m_pMyVehicle->GetHeading();
    if (fAngleToTarget > PI)
        fAngleToTarget -= TWOPI;
    else if (fAngleToTarget < -PI)
        fAngleToTarget += TWOPI;
    m_bInRangeToShoot = false;
    m_bInWeaponRange = fRangeToTarget < GANG_DRIVEBY_RANGE;
    if (!m_bReachedAbortRange && fRangeToTarget < m_fAbortRange)
        m_bReachedAbortRange = true;
    else if (m_bReachedAbortRange && fRangeToTarget > m_fAbortRange)
    {
        m_nNextCommand = GCOMMAND_END_NOW;
        return;
    }
    if (m_pTargetEntity)
    {
        if (m_pTargetEntity->GetIsTypePed())
        {
            if (((CPed *)m_pTargetEntity)->GetHealth() <= 0.0f)
            {
                m_nNextCommand = GCOMMAND_END_NOW;
                return;
            }
        }
        else if (m_pTargetEntity->GetIsTypeVehicle())
        {
            if (((CVehicle *)m_pTargetEntity)->m_nHealth <= 0.0f)
            {
                m_nNextCommand = GCOMMAND_END_NOW;
                return;
            }
        }
    }
    CVector vecTempTarget = vecDelta + pPed->GetPosition();
    if (!LineOfSightClearForAttack(pPed, vecTempTarget))
    {
        m_bInRangeToShoot = false;
        return;
    }
    int8 nChooseSide = -1;
    int8 nChooseLR = 0;  // -1 the target is on the left, 1 on the right
    int8 nChooseFB = 0;  // -1 in front, 1 behind
    if (m_nDrivebyStyle != DRIVEBY_FIXED_LHS && m_nDrivebyStyle != DRIVEBY_FIXED_RHS &&
        m_nDrivebyStyle != DRIVEBY_FIXED_FWD && m_nDrivebyStyle != DRIVEBY_FIXED_BAK)
    {
        float fAngle = fAngleToTarget + PI / 4.0f;
        if (fAngle < 0.0f)
            fAngle += TWOPI;
        nChooseSide = (int32)(fAngle / HALFPI);
        if (fAngleToTarget > PI / 12.0f && fAngleToTarget < 11.0f * (PI / 12.0f))
            nChooseLR = -1;
        else if (fAngleToTarget < -(PI / 12.0f) && fAngleToTarget > -11.0f * (PI / 12.0f))
            nChooseLR = 1;
        if (fAngleToTarget < 5.0f * (PI / 12.0f) && fAngleToTarget > -5.0f * (PI / 12.0f))
            nChooseFB = -1;
        // original bug: no angle is both, so nChooseFB is never 1 (behind)
        else if (fAngleToTarget > 7.0f * (PI / 12.0f) && fAngleToTarget < -7.0f * (PI / 12.0f))
            nChooseFB = 1;
    }
    // fire directions (and nChooseSide's quarters): 0 forward, 1 left, 2 back, 3 right
    int8 nChosenFireDirection = -1;
    switch (m_nDrivebyStyle)
    {
    case DRIVEBY_FIXED_LHS:
        nChosenFireDirection = 1;
        break;
    case DRIVEBY_FIXED_RHS:
        nChosenFireDirection = 3;
        break;
    case DRIVEBY_START_FROM_LHS:
        if (m_nRequiredAnim == ANIM_STD_NUM)
        {
            nChosenFireDirection = 1;
            break;
        }
        // falls through: with an anim already chosen, the three side styles share the side test below
    case DRIVEBY_START_FROM_RHS:
        if (m_nRequiredAnim == ANIM_STD_NUM)
        {
            nChosenFireDirection = 3;
            break;
        }
        // falls through
    case DRIVEBY_AI_SIDE:
        if (m_nRequiredAnim == ANIM_STD_NUM)
        {
            if (nChooseLR == -1)
                nChosenFireDirection = 1;
            else if (nChooseLR == 1)
                nChosenFireDirection = 3;
        }
        else if (nChooseSide == 1)
            nChosenFireDirection = nChooseSide;
        else if (nChooseSide == 3)
            nChosenFireDirection = nChooseSide;
        break;
    case DRIVEBY_FIXED_FWD:
        nChosenFireDirection = 0;
        break;
    case DRIVEBY_FIXED_BAK:
        nChosenFireDirection = 2;
        break;
    case DRIVEBY_AI_FWD_BAK:
        if (m_nRequiredAnim == ANIM_STD_NUM)
        {
            if (nChooseFB == -1)
                nChosenFireDirection = 0;
            else if (nChooseFB == 1)
                nChosenFireDirection = 2;
        }
        else if (nChooseSide == 0)
            nChosenFireDirection = nChooseSide;
        else if (nChooseSide == 2)
            nChosenFireDirection = nChooseSide;
        break;
    case DRIVEBY_AI_ALL_DIRN:
        nChosenFireDirection = nChooseSide;
        break;
    }
    switch (nChosenFireDirection)
    {
    case 0:
        if (m_bSeatRHS)
            m_nRequiredAnim = ANIM_GANGDB_FWD_RHS;
        else
            m_nRequiredAnim = ANIM_GANGDB_FWD_LHS;
        if (fRangeToTarget < GANG_DRIVEBY_RANGE && fAngleToTarget >= -PI / 4.0f && fAngleToTarget <= PI / 4.0f)
            m_bInRangeToShoot = true;
        break;
    case 1:
        if (m_bSeatRHS)
            m_nRequiredAnim = ANIM_GANGDB_ROOF_RHS;
        else
            m_nRequiredAnim = ANIM_GANGDB_WINDOW_LHS;
        if (fRangeToTarget < GANG_DRIVEBY_RANGE && fAngleToTarget >= PI / 4.0f && fAngleToTarget <= 3.0f * PI / 4.0f)
            m_bInRangeToShoot = true;
        break;
    case 2:
        if (m_bSeatRHS)
            m_nRequiredAnim = ANIM_GANGDB_BAK_RHS;
        else
            m_nRequiredAnim = ANIM_GANGDB_BAK_LHS;
        if (fRangeToTarget < GANG_DRIVEBY_RANGE &&
            (fAngleToTarget >= -3.0f * PI / 4.0f || fAngleToTarget <= 3.0f * PI / 4.0f))
            m_bInRangeToShoot = true;
        break;
    case 3:
        if (m_bSeatRHS)
            m_nRequiredAnim = ANIM_GANGDB_WINDOW_RHS;
        else
            m_nRequiredAnim = ANIM_GANGDB_ROOF_LHS;
        if (fRangeToTarget < GANG_DRIVEBY_RANGE && fAngleToTarget >= -3.0f * PI / 4.0f && fAngleToTarget <= -PI / 4.0f)
            m_bInRangeToShoot = true;
        break;
    }
}

void CTaskSimpleGangDriveBy::PlayerTarget(CPed *pPed)
{
    if (TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_AIMWEAPON_FROMCAR ||
        TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_TWOPLAYER_IN_CAR_AND_SHOOTING)
    {
        m_bInRangeToShoot = true;
        m_bInWeaponRange = true;
        int8 nChosenFireDirection = -1;
        CVector vecFront = TheCamera.Cams[TheCamera.ActiveCam].Front;
        if (TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_TWOPLAYER_IN_CAR_AND_SHOOTING)
            TheCamera.Cams[TheCamera.ActiveCam].Get_TwoPlayer_AimVector(vecFront);
        float fCameraAngle = CMaths::ATan2(-vecFront.x, vecFront.y);
        float fAngle = fCameraAngle - pPed->m_pMyVehicle->GetHeading();
        if (fAngle > PI)
            fAngle -= TWOPI;
        else if (fAngle < -PI)
            fAngle += TWOPI;
        fAngle += PI / 4.0f;
        if (fAngle < 0.0f)
            fAngle += TWOPI;
        nChosenFireDirection = (int32)(fAngle / HALFPI);
        switch (nChosenFireDirection)
        {
        case 0:
            m_nRequiredAnim = m_bSeatRHS ? ANIM_GANGDB_FWD_RHS : ANIM_GANGDB_FWD_LHS;
            break;
        case 1:
            m_nRequiredAnim = m_bSeatRHS ? ANIM_GANGDB_ROOF_RHS : ANIM_GANGDB_WINDOW_LHS;
            break;
        case 2:
            m_nRequiredAnim = m_bSeatRHS ? ANIM_GANGDB_BAK_RHS : ANIM_GANGDB_BAK_LHS;
            break;
        case 3:
            m_nRequiredAnim = m_bSeatRHS ? ANIM_GANGDB_WINDOW_RHS : ANIM_GANGDB_ROOF_LHS;
            break;
        }
    }
    else
    {
        m_bInRangeToShoot = false;
        m_bInWeaponRange = true;
    }
    if (!CGameLogic::IsCoopGameGoingOn())
        TheCamera.SetNewPlayerWeaponMode(CCam::MODE_AIMWEAPON_FROMCAR, 0, 0);
    if (pPed->GetPlayerData())
        pPed->GetPlayerData()->m_bFreeAiming = true;
    if (pPed->IsPlayer() == true)
        ((CPlayerPed *)pPed)->GetPlayerInfoForThisPlayerPed()->bCanDoDriveBy = false;
}

bool CTaskSimpleGangDriveBy::ManageAnim(CPed *pPed)
{
    CAnimBlock *pAnimBlock = CAnimManager::GetAnimBlendAssoc(m_nRequiredAnimGroup)->GetAnimBlock();
    if (pAnimBlock == NULL)
        pAnimBlock = CAnimManager::GetAnimationBlock(CAnimManager::GetAnimBlockName(m_nRequiredAnimGroup));
    int32 blockIndex = pAnimBlock - CAnimManager::ms_aAnimBlocks;
    if (pAnimBlock->m_loaded != true)
    {
        CStreaming::RequestAnimations(blockIndex, STREAMING_KEEP_IN_MEMORY);
        return false;
    }
    if (!m_bAnimsReferenced)
    {
        CAnimManager::AddAnimBlockRef(blockIndex);
        m_bAnimsReferenced = true;
    }
    if (m_nRequiredAnim != ANIM_STD_NUM || m_pAnim)
    {
        if (m_pAnim == NULL || (m_pAnim->GetAnimId() != m_nRequiredAnim &&
                                (m_nNextCommand == GCOMMAND_AIM || m_nNextCommand == GCOMMAND_FIRE ||
                                 m_nNextCommand == GCOMMAND_FIREBURST) &&
                                m_nLastCommand < GCOMMAND_RELOAD))
        {
            bool bStraightToStart = false;
            if (m_pAnim)
            {
                m_pAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
                m_pAnim->ClearFlag(ABA_FLAG_ISPLAYING);
                bStraightToStart = true;
            }
            else if (m_nAttackTimer > 0 || !m_bInWeaponRange)
                return false;
            m_pAnim =
                CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, m_nRequiredAnimGroup, m_nRequiredAnim, 4.0f);
            m_pAnim->SetDeleteCallback(FinishAnimGangDriveByCB, this);
            if (m_nNextCommand == GCOMMAND_FIREBURST && m_nBurstShots < 2)
                m_nBurstShots = CGeneral::GetRandomNumberInRange(2, m_pWeaponInfo->m_nAmmo);
            if (bStraightToStart == true)
            {
                m_pAnim->SetCurrentTime(ANIM_LOOP_START);
                m_pAnim->ClearFlag(ABA_FLAG_ISPLAYING);
                m_nNextCommand = GCOMMAND_NONE;
                m_nLastCommand = GCOMMAND_AIM;
                if (!pPed->IsPlayer())
                    m_nAttackTimer = 100;
            }
            else
            {
                m_nLastCommand = m_nNextCommand;
                m_nNextCommand = GCOMMAND_NONE;
            }
        }
    }
    // Line 8501 (free between the block's brace and the test on 8502): the no-anim path returns at once, so its edge
    // gets a return block of its own that AArch64RedundantCopyElimination empties (`cbnz x0` then `b` to the epilogue)
    else
        return false;
    if (m_pAnim && m_pAnim->GetBlendAmount() > 0.9f && m_pAnim->GetBlendDelta() >= 0.0f)
        return true;
    return false;
}

void CTaskSimpleGangDriveBy::FireGun(CPed *pPed)
{
    CVector vec = m_pWeaponInfo->GetWeaponFireOffset();
    RpHAnimHierarchy *pHierarchy = GetAnimHierarchyFromSkinClump((RpClump *)pPed->m_pRwObject);
    int32 nBone = RpHAnimIDGetIndex(pHierarchy, pPed->m_aPedFrames[PED_HANDR]->boneTag);
    RwMatrix *pMatrix = RpHAnimHierarchyGetMatrixArray(pHierarchy) + nBone;
    RwV3dTransformPoints((RwV3d *)&vec, (RwV3d *)&vec, 1, pMatrix);
    CColModel &colModel = CModelInfo::GetColModel(pPed->m_pMyVehicle->GetModelIndex());
    float fOffset, fSideFrac;
    CVector vecShot, vecOffset;
    vecOffset = vec - pPed->m_pMyVehicle->GetPosition();
    if (pPed->IsPlayer() == true)
    {
        float fRange = 20.0f;
        if (TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_AIMWEAPON_FROMCAR ||
            TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_TWOPLAYER_IN_CAR_AND_SHOOTING)
        {
            if (TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_TWOPLAYER_IN_CAR_AND_SHOOTING)
                fRange += (pPed->GetPosition() - TheCamera.Cams[TheCamera.ActiveCam].Source).Magnitude();
        }
        else
            return;
        CVector vecStart;
        TheCamera.Find3rdPersonCamTargetVector(fRange, vec, vecStart, vecShot);
        vecShot -= vec;
        pPed->GetPlayerData()->m_fAttackButtonCounter = 0.0f;
    }
    else if (m_pTargetEntity)
        vecShot = m_pTargetEntity->GetMatrix() * m_vecCoords - vec;
    else
        vecShot = m_vecCoords - vec;
    vecShot.Normalise();
    if ((m_pAnim && (m_pAnim->GetAnimId() == ANIM_GANGDB_WINDOW_LHS || m_pAnim->GetAnimId() == ANIM_GANGDB_ROOF_RHS)) ||
        m_nFakeShootDirn == 1)
    {
        // Lines 8557-8560 (arm64): fOffset's dot product first (m_pMyVehicle at column 41, the DWARF's inlined
        // DotProduct of the branch code on 8557), the box minus it on its own line (`.x` at column 39), then fSideFrac
        // with vecShot as v1 (its loads at DotProduct's v1 columns), and the division in the branch. fSideFrac is the
        // negated dot product, tested with `>` (line 8560's `>` at column 16 as on 8574, and the DWARF's local order):
        // InstCombine turns the test into `< -0.1f` and sinks the negation into the branch after line 8558's code,
        // which puts the negated value in the original's register on arm64
        fOffset = DotProduct(vecOffset, pPed->m_pMyVehicle->GetMatrix().GetRight());
        fOffset = colModel.GetBoundBoxMin().x - fOffset - 0.2f;
        fSideFrac = -DotProduct(vecShot, pPed->m_pMyVehicle->GetMatrix().GetRight());
        if (fSideFrac > 0.1f)
        {
            fOffset = fOffset / fSideFrac;
            vecOffset = vec + fOffset * vecShot;
        }
        else
            vecOffset = vec;
    }
    else if ((m_pAnim &&
              (m_pAnim->GetAnimId() == ANIM_GANGDB_ROOF_LHS || m_pAnim->GetAnimId() == ANIM_GANGDB_WINDOW_RHS)) ||
             m_nFakeShootDirn == 3)
    {
        fOffset = DotProduct(vecOffset, pPed->m_pMyVehicle->GetMatrix().GetRight());
        fOffset = colModel.GetBoundBoxMax().x - fOffset + 0.2f;
        fSideFrac = DotProduct(vecShot, pPed->m_pMyVehicle->GetMatrix().GetRight());
        if (fSideFrac > 0.1f)
        {
            fOffset = fOffset / fSideFrac;
            vecOffset = vec + fOffset * vecShot;
        }
        else
            vecOffset = vec;
    }
    else if ((m_pAnim &&
              (m_pAnim->GetAnimId() == ANIM_GANGDB_BAK_LHS || m_pAnim->GetAnimId() == ANIM_GANGDB_BAK_RHS)) ||
             m_nFakeShootDirn == 2)
    {
        fOffset = DotProduct(vecOffset, pPed->m_pMyVehicle->GetMatrix().GetForward());
        fOffset = colModel.GetBoundBoxMin().y - fOffset - 0.2f;
        fSideFrac = -DotProduct(vecShot, pPed->m_pMyVehicle->GetMatrix().GetForward());
        if (fSideFrac > 0.1f)
        {
            fOffset = fOffset / fSideFrac;
            vecOffset = vec + fOffset * vecShot;
        }
        else
            vecOffset = vec;
    }
    else
    {
        fOffset = DotProduct(vecOffset, pPed->m_pMyVehicle->GetMatrix().GetForward());
        fOffset = colModel.GetBoundBoxMax().y - fOffset + 0.2f;
        fSideFrac = DotProduct(vecShot, pPed->m_pMyVehicle->GetMatrix().GetForward());
        if (fSideFrac > 0.1f)
        {
            fOffset = fOffset / fSideFrac;
            vecOffset = vec + fOffset * vecShot;
        }
        else
            vecOffset = vec;
    }
    pPed->m_ik.SetFlag(PEDIK_GUN_REACHED_TARGET);
    if (m_vecCoords.x != 0.0f || m_vecCoords.y != 0.0f || m_vecCoords.z != 0.0f)
    {
        CVector tempTargetPos = m_vecCoords;
        if (m_pTargetEntity)
            tempTargetPos = m_pTargetEntity->GetMatrix() * tempTargetPos;
        pPed->GetWeapon()->Fire(pPed, &vec, &vec, m_pTargetEntity, &tempTargetPos, &vecOffset);
    }
    else
        pPed->GetWeapon()->Fire(pPed, &vec, &vec, m_pTargetEntity, NULL, &vecOffset);
    static uint16 nDuration = 250;
    pPed->DoGunFlash(nDuration, false);
}

void CTaskSimpleGangDriveBy::AimGun(CPed *pPed)
{
    pPed->m_ik.ClearFlag(PEDIK_USE_ARM);
    CVector vecAimAt(0.0f, 0.0f, 0.0f);
    if (pPed->IsPlayer() == true)
    {
        if (TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_TWOPLAYER_IN_CAR_AND_SHOOTING ||
            TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_AIMWEAPON_FROMCAR)
        {
            float fRange = 20.0f;
            if (TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_TWOPLAYER_IN_CAR_AND_SHOOTING)
                fRange += (pPed->GetPosition() - TheCamera.Cams[TheCamera.ActiveCam].Source).Magnitude();
            CVector vecStart;
            TheCamera.Find3rdPersonCamTargetVector(fRange, pPed->GetPosition() + CVector(0.0f, 0.0f, 0.7f), vecStart,
                                                   vecAimAt);
        }
        else
            return;
    }
    else if (m_pTargetEntity)
    {
        if (m_vecCoords.x != 0.0f || m_vecCoords.y != 0.0f || m_vecCoords.z != 0.0f)
            vecAimAt = m_pTargetEntity->GetMatrix() * m_vecCoords;
        else if (m_pTargetEntity->GetIsTypePed())
            ((CPed *)m_pTargetEntity)->GetBonePosition(vecAimAt, BONETAG_SPINE1, false);
        else
            vecAimAt = m_pTargetEntity->GetPosition();
    }
    else if (m_vecCoords.x != 0.0f || m_vecCoords.y != 0.0f || m_vecCoords.z != 0.0f)
        vecAimAt = m_vecCoords;
    CVector vecAimFrom(0.0f, 0.0f, 0.0f);
    pPed->GetBonePosition(vecAimFrom, BONETAG_R_UPPERARM, false);
    vecAimFrom.x = pPed->GetPosition().x;
    vecAimFrom.y = pPed->GetPosition().y;
    float desiredYaw = CGeneral::GetRadianAngleBetweenPoints(vecAimAt.x, vecAimAt.y, vecAimFrom.x, vecAimFrom.y);
    float desiredPitch = 0.0f;
    if (pPed->m_pMyVehicle && pPed->m_pMyVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
    {
        float xD = vecAimFrom.x - vecAimAt.x;
        float yD = vecAimFrom.y - vecAimAt.y;
        float xyMag = CMaths::Sqrt(xD * xD + yD * yD);
        desiredPitch = CGeneral::GetRadianAngleBetweenPoints(vecAimAt.z, xyMag, vecAimFrom.z, 0.0f);
        float fSideAngle = desiredYaw - pPed->m_pMyVehicle->GetHeading();
        fSideAngle = CMaths::Sin(fSideAngle);

        desiredPitch += fSideAngle * ((CBike *)pPed->m_pMyVehicle)->RideAnimData.m_fLeanAngle;
        // clang-format off
        fSideAngle = desiredYaw - pPed->m_pMyVehicle->GetHeading();
        fSideAngle = CMaths::Cos(fSideAngle);
        desiredPitch += fSideAngle * CMaths::ASin(MIN(1.0f, MAX(-1.0f, pPed->m_pMyVehicle->GetMatrix().GetForward().z)));
        // clang-format on
    }
    bool bApplyPitchToRoll = false;
    switch (m_pAnim->GetAnimId())
    {
    case ANIM_GANGDB_WINDOW_LHS:
    case ANIM_GANGDB_ROOF_RHS:
        desiredYaw -= HALFPI;
        desiredPitch = -desiredPitch;
        bApplyPitchToRoll = true;
        break;
    case ANIM_GANGDB_ROOF_LHS:
    case ANIM_GANGDB_WINDOW_RHS:
        desiredYaw += HALFPI;
        bApplyPitchToRoll = true;
        break;
    case ANIM_GANGDB_BAK_LHS:
    case ANIM_GANGDB_BAK_RHS:
        desiredYaw -= PI;
        desiredPitch = -desiredPitch;
        break;
    }
    pPed->m_ik.PointGunInDirection(desiredYaw, desiredPitch, bApplyPitchToRoll, -1.0f);
}

static TweakUInt32 GANG_DRIVEBY_LOS_CHECK_TIME = 2000;

bool CTaskSimpleGangDriveBy::LineOfSightClearForAttack(CPed *pPed, CVector &vecTarget)
{
    if (CTimer::GetTimeInMilliseconds() > m_nLOSCheckTime)
    {
        m_nLOSBlocked = false;
        if (m_pTargetEntity)
        {
            CVector vecGunPos = pPed->GetPosition() + CVector(0.0f, 0.0f, 0.5f);
            CWorld::pIgnoreEntity = m_pTargetEntity;
            if (!CWorld::GetIsLineOfSightClear(vecGunPos, vecTarget, true, false, false, false, false, true, false))
                m_nLOSBlocked = true;
            CWorld::pIgnoreEntity = NULL;
        }
        m_nLOSCheckTime =
            CTimer::GetTimeInMilliseconds() + GANG_DRIVEBY_LOS_CHECK_TIME + CGeneral::GetRandomNumberInRange(-250, 250);
    }
    return !m_nLOSBlocked;
}

void CTaskSimpleGangDriveBy::FinishAnimGangDriveByCB(CAnimBlendAssociation *pAnim, void *pData)
{
    CTaskSimpleGangDriveBy *pTaskDriveBy = (CTaskSimpleGangDriveBy *)pData;
    if (pTaskDriveBy->m_pAnim == pAnim)
        pTaskDriveBy->m_pAnim = NULL;
}

CTaskComplexDestroyCar::CTaskComplexDestroyCar(CVehicle *pTargetVehicle, uint32 nDuckingConditions, uint32 nTimeToDuck,
                                               uint32 nPercentageDuckChance)
    : CTaskComplex(),
      m_pTargetVehicle(pTargetVehicle),
      m_nDuckingConditions(nDuckingConditions),
      m_nTimeToDuck(nTimeToDuck),
      m_nPercentageDuckChance(nPercentageDuckChance)
{
    if (m_pTargetVehicle)
        REGREF(m_pTargetVehicle, (CEntity **)&m_pTargetVehicle);
}

bool CTaskComplexDestroyCar::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    if (iPriority == ABORT_PRIORITY_URGENT || iPriority == ABORT_PRIORITY_IMMEDIATE)
        return m_pSubTask->MakeAbortable(pPed, iPriority, pEvent);
    return false;
}

CTaskComplexDestroyCar::~CTaskComplexDestroyCar()
{
    if (m_pTargetVehicle)
        m_pTargetVehicle->CleanUpOldReference((CEntity **)&m_pTargetVehicle);
}

CTask *CTaskComplexDestroyCar::CreateNextSubTask(CPed *pPed)
{
    CTask *p = NULL;
    switch (m_pSubTask->GetTaskType())
    {
    case CTaskTypes::TASK_COMPLEX_DRAG_PED_FROM_CAR:
        p = CreateSubTask(pPed->GetWeapon()->IsTypeMelee() ? CTaskTypes::TASK_COMPLEX_DESTROY_CAR_MELEE
                                                           : CTaskTypes::TASK_COMPLEX_DESTROY_CAR_ARMED,
                          NULL);
        break;
    case CTaskTypes::TASK_COMPLEX_LEAVE_CAR:
        p = CreateSubTask(pPed->m_WeaponSlots[pPed->m_nCurrentWeapon].IsTypeMelee()
                              ? CTaskTypes::TASK_COMPLEX_DESTROY_CAR_MELEE
                              : CTaskTypes::TASK_COMPLEX_DESTROY_CAR_ARMED,
                          NULL);
        break;
    case CTaskTypes::TASK_COMPLEX_FALL_AND_GET_UP:
        p = CreateSubTask(CTaskTypes::TASK_FINISHED, NULL);
        break;
    case CTaskTypes::TASK_COMPLEX_DESTROY_CAR_MELEE:
    case CTaskTypes::TASK_COMPLEX_DESTROY_CAR_ARMED:
    case CTaskTypes::TASK_SIMPLE_BE_HIT:
        p = CreateSubTask(CTaskTypes::TASK_FINISHED, NULL);
        break;
    }
    return p;
}

// The MELEE/ARMED calls pass NULL (their inlined pPed is abstract only, as in CreateNextSubTask): with two operands to
// merge, SimplifyCFG doesn't sink the three calls into one, and each is inlined with its constant type
CTask *CTaskComplexDestroyCar::CreateFirstSubTask(CPed *pPed)
{
    CTask *pFirstSubTask;
    float fDistanceToTarget;
    m_bNewTarget = false;
    if (m_pTargetVehicle == NULL)
        return NULL;
    if (pPed->m_pMyVehicle && pPed->m_nPedFlags.bInVehicle)
    {
        pFirstSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_LEAVE_CAR, pPed);
    }
    else
    {
        if (pPed->m_WeaponSlots[pPed->m_nCurrentWeapon].IsTypeMelee() == true)
        {
            pFirstSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_DESTROY_CAR_MELEE, NULL);
        }
        else
        {
            pFirstSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_DESTROY_CAR_ARMED, NULL);
        }
    }
    return pFirstSubTask;
}

CTask *CTaskComplexDestroyCar::CreateSubTask(int iSubTaskType, CPed *pPed)
{
    CTask *pSubTask = NULL;
    switch (iSubTaskType)
    {
    case CTaskTypes::TASK_COMPLEX_LEAVE_CAR:
        pSubTask = new CTaskComplexLeaveCar(pPed->m_pMyVehicle, 0, 0, true, false);
        break;
    case CTaskTypes::TASK_COMPLEX_DESTROY_CAR_MELEE:
        pSubTask = new CTaskComplexDestroyCarMelee(m_pTargetVehicle);
        break;
    case CTaskTypes::TASK_COMPLEX_DESTROY_CAR_ARMED:
        pSubTask = new CTaskComplexDestroyCarArmed(m_pTargetVehicle, m_nDuckingConditions, m_nTimeToDuck,
                                                   m_nPercentageDuckChance);
        break;
    default:
        pSubTask = NULL;
        break;
    }
    return pSubTask;
}

CTask *CTaskComplexDestroyCar::ControlSubTask(CPed *pPed)
{
    CTask *pNewSubTask;
    if (m_pTargetVehicle == NULL || m_pTargetVehicle->m_nHealth <= 0.0f)
        return NULL;
    CTaskTypes::eTaskType newTaskType = CTaskTypes::TASK_NONE;
    if (m_bNewTarget)
        return CreateFirstSubTask(pPed);
    switch (m_pSubTask->GetTaskType())
    {
    case CTaskTypes::TASK_COMPLEX_DESTROY_CAR_MELEE:
        if (!pPed->GetWeapon()->IsTypeMelee())
            newTaskType = CTaskTypes::TASK_COMPLEX_DESTROY_CAR_ARMED;
        break;
    case CTaskTypes::TASK_COMPLEX_DESTROY_CAR_ARMED:
        if (pPed->GetWeapon()->GetWeaponAmmoTotal() == 0 && !pPed->IsPlayer())
        {
            int i;
            for (i = 0; i < PED_NUM_WEAPON_SLOTS; i++)  // every weapon slot (CPed::m_WeaponSlots)
            {
                if (pPed->m_WeaponSlots[i].m_nAmmoTotal > 0)
                {
                    pPed->SetCurrentWeapon(i);
                    break;
                }
            }
            if (i == PED_NUM_WEAPON_SLOTS)
            {
                pPed->SetCurrentWeapon(WEAPONSLOT_TYPE_UNARMED);
                newTaskType = CTaskTypes::TASK_COMPLEX_DESTROY_CAR_MELEE;
            }
        }
        break;
    }
    if (newTaskType != CTaskTypes::TASK_NONE && m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL) == true)
    {
        pNewSubTask = CreateSubTask(newTaskType, pPed);
        return pNewSubTask;
    }
    return m_pSubTask;
}

CTaskComplexDestroyCarMelee::CTaskComplexDestroyCarMelee(CVehicle *pTargetVehicle)
    : CTaskComplex(),
      m_bAbortAtLeisure(false),
      m_bNewTarget(false),
      m_pTargetVehicle(pTargetVehicle),
      m_vecTargetPos(0.0f, 0.0f, 0.0f),
      m_fAttackRange(0.0f),
      m_fArriveRange(0.0f),
      m_nLastAttackTime(0),
      m_pauseTimer(-1)
{
    if (m_pTargetVehicle)
        REGREF(m_pTargetVehicle, (CEntity **)&m_pTargetVehicle);
}

CTaskComplexDestroyCarMelee::~CTaskComplexDestroyCarMelee()
{
    if (m_pTargetVehicle)
        m_pTargetVehicle->CleanUpOldReference((CEntity **)&m_pTargetVehicle);
}

bool CTaskComplexDestroyCarMelee::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    switch (iPriority)
    {
    case ABORT_PRIORITY_IMMEDIATE:
        return m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_IMMEDIATE, pEvent);
    case ABORT_PRIORITY_URGENT:
        // don't stop for the target car bumping into the ped, unless it's moving slowly towards it
        if (pEvent && pEvent->GetEventType() == CEventTypes::EVENT_VEHICLE_COLLISION)
        {
            CEventVehicleCollision *pEventVehCol = (CEventVehicleCollision *)pEvent;
            if (m_pTargetVehicle && pEventVehCol->GetVehicle() == m_pTargetVehicle)
            {
                static const float minSpeed = 0.15f;
                CVector moveSpeed = m_pTargetVehicle->m_vecMoveSpeed;
                float m2 = moveSpeed.MagnitudeSqr();
                if (m2 == 0.0f)
                    return false;
                if (m2 < minSpeed * minSpeed)
                {
                    moveSpeed.Normalise();
                    CVector vDiff = pPed->GetPosition() - m_pTargetVehicle->GetPosition();
                    if (DotProduct(moveSpeed, vDiff) > 0.0f)
                        return false;
                }
            }
        }
        // nor for walking into it
        if (pEvent && pEvent->GetEventType() == CEventTypes::EVENT_POTENTIAL_WALK_INTO_VEHICLE)
        {
            CEventPotentialWalkIntoVehicle *pEventPotVehCol = (CEventPotentialWalkIntoVehicle *)pEvent;
            if (m_pTargetVehicle && pEventPotVehCol->GetThreatVehicle() == m_pTargetVehicle)
                return false;
        }
        return m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, pEvent);
    default:
        m_bAbortAtLeisure = true;
        return false;
    }
}

CTask *CTaskComplexDestroyCarMelee::CreateFirstSubTask(CPed *pPed)
{
    CTask *pFirstSubTask;
    m_bNewTarget = false;
    CWeaponInfo *pWeaponInfo = CWeaponInfo::GetWeaponInfo(pPed->GetWeapon()->GetWeaponType(), WEAPONSKILL_STD);
    CalculateSearchPositionAndRanges(pPed);
    if ((m_pTargetVehicle->GetPosition() - pPed->GetPosition()).MagnitudeSqr() > m_fAttackRange * m_fAttackRange)
        pFirstSubTask = CreateSubTask(!pPed->m_nPedFlags.bStayInSamePlace ? CTaskTypes::TASK_COMPLEX_SEEK_ENTITY
                                                                          : CTaskTypes::TASK_SIMPLE_PAUSE,
                                      pPed);
    else
    {
        pPed->m_fDesiredHeading = CGeneral::GetRadianAngleBetweenPoints(m_vecTargetPos.x, m_vecTargetPos.y,
                                                                        pPed->GetPosition().x, pPed->GetPosition().y);
        pFirstSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_FIGHT_CTRL, pPed);
    }
    return pFirstSubTask;
}

CTask *CTaskComplexDestroyCarMelee::CreateNextSubTask(CPed *pPed)
{
    CTask *p = NULL;
    if (m_bAbortAtLeisure)
        return NULL;
    switch (m_pSubTask->GetTaskType())
    {
    case CTaskTypes::TASK_SIMPLE_PAUSE:
    case CTaskTypes::TASK_SIMPLE_FIGHT_CTRL:
        if (!pPed->m_nPedFlags.bStayInSamePlace)
        {
            CalculateSearchPositionAndRanges(pPed);
            p = CreateSubTask(CTaskTypes::TASK_COMPLEX_SEEK_ENTITY, pPed);
        }
        else if (m_pauseTimer != -1 && CTimer::GetTimeInMilliseconds() - m_pauseTimer > 3000)
            p = CreateSubTask(CTaskTypes::TASK_FINISHED, NULL);  // paused 3 s: finish
        else
            p = CreateSubTask(CTaskTypes::TASK_SIMPLE_PAUSE, pPed);
        break;
    case CTaskTypes::TASK_COMPLEX_GO_TO_POINT_AND_STAND_STILL:
        CalculateSearchPositionAndRanges(pPed);
        if ((m_pTargetVehicle->GetPosition() - pPed->GetPosition()).MagnitudeSqr() < m_fAttackRange * m_fAttackRange)
            p = CreateSubTask(CTaskTypes::TASK_SIMPLE_FIGHT_CTRL, pPed);
        else if (!pPed->m_nPedFlags.bStayInSamePlace)
            p = CreateSubTask(CTaskTypes::TASK_COMPLEX_SEEK_ENTITY, pPed);
        else
            p = CreateSubTask(CTaskTypes::TASK_SIMPLE_PAUSE, pPed);
        break;
    case CTaskTypes::TASK_COMPLEX_SEEK_ENTITY:
        p = CreateSubTask(CTaskTypes::TASK_SIMPLE_FIGHT_CTRL, pPed);
        break;
    }
    return p;
}

CTask *CTaskComplexDestroyCarMelee::ControlSubTask(CPed *pPed)
{
    if (m_bNewTarget)
        return CreateFirstSubTask(pPed);
    if (m_pTargetVehicle->m_nHealth <= 0.0f)
        return NULL;
    CTask *pNewSubtask = m_pSubTask;
    switch (m_pSubTask->GetTaskType())
    {
    case CTaskTypes::TASK_SIMPLE_FIGHT_CTRL:
        CalculateSearchPositionAndRanges(pPed);
        if ((m_pTargetVehicle->GetPosition() - pPed->GetPosition()).Magnitude() > m_fAttackRange + 0.6f)
            pNewSubtask = CreateSubTask(CTaskTypes::TASK_COMPLEX_SEEK_ENTITY, pPed);
        else
            ((CTaskSimpleFightingControl *)m_pSubTask)->SetAttackOffset(m_fAttackAngle, m_fAttackRange);
        break;
    case CTaskTypes::TASK_COMPLEX_GO_TO_POINT_AND_STAND_STILL:
    case CTaskTypes::TASK_COMPLEX_SEEK_ENTITY:
        CalculateSearchPositionAndRanges(pPed);
        if ((m_pTargetVehicle->GetPosition() - pPed->GetPosition()).MagnitudeSqr() < m_fAttackRange * m_fAttackRange)
            pNewSubtask = CreateSubTask(CTaskTypes::TASK_SIMPLE_FIGHT_CTRL, pPed);
        break;
    }
    return pNewSubtask;
}

void CTaskComplexDestroyCarMelee::CalculateSearchPositionAndRanges(CPed *pPed)
{
    m_vecTargetPos = m_pTargetVehicle->GetPosition();
    CVector vecToTarget = pPed->GetPosition() - m_vecTargetPos;
    m_fAttackRange = CModelInfo::GetColModel(m_pTargetVehicle->GetModelIndex()).GetBoundRadius() + 0.35f;
    m_fArriveRange = m_fAttackRange;
    m_fAttackAngle = CMaths::ATan2(vecToTarget.x, -vecToTarget.y);
}

CTask *CTaskComplexDestroyCarMelee::CreateSubTask(int iSubTaskType, CPed *pPed)
{
    CTask *pSubTask = NULL;
    switch (iSubTaskType)
    {
    case CTaskTypes::TASK_SIMPLE_FIGHT_CTRL:
        m_pauseTimer = -1;
        pSubTask = new CTaskSimpleFightingControl(m_pTargetVehicle, m_fAttackAngle, m_fAttackRange);
        break;
    case CTaskTypes::TASK_SIMPLE_PAUSE:
    {
        {
            CTaskSimpleStandStill task(0, false, false, 8.0f);
            task.ProcessPed(pPed);
        }
        if (m_pauseTimer == -1)
            m_pauseTimer = CTimer::GetTimeInMilliseconds();
        pSubTask = new CTaskSimplePause(100);
        break;
    }
    case CTaskTypes::TASK_COMPLEX_GO_TO_POINT_AND_STAND_STILL:
        m_pauseTimer = -1;
        pSubTask = new CTaskComplexGoToPointAndStandStill(PEDMOVE_RUN, m_vecTargetPos, 0.25f, 0.5f, false, false);
        break;
    case CTaskTypes::TASK_COMPLEX_SEEK_ENTITY:
        m_pauseTimer = -1;
        pSubTask = new CTaskComplexSeekEntity<CEntitySeekPosCalculatorStandard>(m_pTargetVehicle, 50000, 1000, 1.0f,
                                                                                2.0f, 2.0f, true, true);
        break;
    case CTaskTypes::TASK_FINISHED:
        m_pauseTimer = -1;
        pSubTask = NULL;
        break;
    default:
        pSubTask = NULL;
        break;
    }
    return pSubTask;
}

CTaskComplexDestroyCarArmed::CTaskComplexDestroyCarArmed(CVehicle *pTargetVehicle, uint32 nDuckingConditions,
                                                         uint32 nTimeToDuck, uint32 nPercentageDuckChance)
    : CTaskComplex(),
      m_pTargetVehicle(pTargetVehicle),
      m_vecAttackerPos(0.0f, 0.0f, 0.0f),
      m_vecTargetPos(0.0f, 0.0f, 0.0f),
      m_vecToTarget(0.0f, 0.0f, 0.0f),
      m_fAttackRange(0.0f),
      m_nShootTimer(0),
      m_fArriveRange(0.0f),
      m_nLastAttackTime(0),
      m_fDistanceToTarget(0.0f),
      m_fDistanceToAttackPoint(0.0f),
      m_bUsingAttackPoint(false),
      m_nAttackPointIndex(-1),
      m_nDuckingConditions(nDuckingConditions),
      m_nTimeToDuck(nTimeToDuck),
      m_nPercentageDuckChance(nPercentageDuckChance)
{
    if (m_pTargetVehicle)
        REGREF(m_pTargetVehicle, (CEntity **)&m_pTargetVehicle);
}

CTaskComplexDestroyCarArmed::~CTaskComplexDestroyCarArmed()
{
    if (m_pTargetVehicle)
        m_pTargetVehicle->CleanUpOldReference((CEntity **)&m_pTargetVehicle);
}

bool CTaskComplexDestroyCarArmed::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    if (iPriority == ABORT_PRIORITY_URGENT || iPriority == ABORT_PRIORITY_IMMEDIATE)
        return m_pSubTask->MakeAbortable(pPed, iPriority, pEvent);
    return false;
}

CTask *CTaskComplexDestroyCarArmed::CreateNextSubTask(CPed *pPed)
{
    CTask *p = NULL;
    if (m_pTargetVehicle == NULL)
        return NULL;
    switch (m_pSubTask->GetTaskType())
    {
    case CTaskTypes::TASK_SIMPLE_GUN_CTRL:
    case CTaskTypes::TASK_SIMPLE_THROW_CTRL:
        if (!pPed->m_nPedFlags.bStayInSamePlace)
        {
            CalculateSearchPositionAndRanges(pPed);
            return CreateSubTask(CTaskTypes::TASK_COMPLEX_SEEK_ENTITY, pPed);
        }
        return CreateSubTask(CTaskTypes::TASK_SIMPLE_PAUSE, pPed);
    case CTaskTypes::TASK_SIMPLE_PAUSE:
        if (!pPed->m_nPedFlags.bStayInSamePlace)
        {
            CalculateSearchPositionAndRanges(pPed);
            return CreateSubTask(CTaskTypes::TASK_COMPLEX_SEEK_ENTITY, pPed);
        }
        else
        {
            CWeaponInfo *pWeaponInfo =
                CWeaponInfo::GetWeaponInfo(pPed->GetWeapon()->GetWeaponType(), pPed->GetWeaponSkill());
            // staying put: shoot when the car is in range, else keep waiting
            CVector vecToTarget = m_pTargetVehicle->GetPosition() - pPed->GetPosition();
            p = CreateSubTask(vecToTarget.MagnitudeSqr() < pWeaponInfo->GetTargetRange() * pWeaponInfo->GetTargetRange()
                                  ? CTaskTypes::TASK_SIMPLE_GUN_CTRL
                                  : CTaskTypes::TASK_SIMPLE_PAUSE,
                              pPed);
        }
        break;
    case CTaskTypes::TASK_COMPLEX_GO_TO_POINT_AND_STAND_STILL:
    case CTaskTypes::TASK_COMPLEX_SEEK_ENTITY:
        return CreateSubTask(CTaskTypes::TASK_SIMPLE_GUN_CTRL, pPed);
    }
    return p;
}

void CTaskComplexDestroyCarArmed::CalculateSearchPositionAndRanges(CPed *pPed)
{
    m_vecAttackerPos = pPed->GetPosition();
    m_vecTargetPos = m_pTargetVehicle->GetPosition();
    m_vecToTarget = m_vecTargetPos - m_vecAttackerPos;
    m_fDistanceToTarget = m_vecToTarget.Magnitude();
    CWeaponInfo *pWeaponInfo = CWeaponInfo::GetWeaponInfo(pPed->GetWeapon()->GetWeaponType(), pPed->GetWeaponSkill());
    m_fAttackRange = pWeaponInfo->GetWeaponRange() * 0.5f;
    m_fArriveRange = MAX(m_fAttackRange * 0.9f, 0.8f);
    m_fAttackRange *= 1.1f;
}

CTask *CTaskComplexDestroyCarArmed::CreateFirstSubTask(CPed *pPed)
{
    CTask *pFirstSubTask;
    CPlayerPed *pPlayerPed;
    if (m_pTargetVehicle == NULL)
        return NULL;
    m_bNewTarget = false;
    CWeaponInfo *pWeaponInfo = CWeaponInfo::GetWeaponInfo(pPed->GetWeapon()->GetWeaponType(), pPed->GetWeaponSkill());
    CalculateSearchPositionAndRanges(pPed);
    if (m_fDistanceToTarget > m_fArriveRange)
    {
        if (pPed->m_nPedFlags.bStayInSamePlace)
            pFirstSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_PAUSE, pPed);
        else
            pFirstSubTask = CreateSubTask(!m_bUsingAttackPoint ? CTaskTypes::TASK_COMPLEX_SEEK_ENTITY
                                                               : CTaskTypes::TASK_COMPLEX_GO_TO_POINT_AND_STAND_STILL,
                                          pPed);
    }
    else
    {
        pPed->m_fDesiredHeading = CGeneral::GetRadianAngleBetweenPoints(m_vecTargetPos.x, m_vecTargetPos.y,
                                                                        m_vecAttackerPos.x, m_vecAttackerPos.y);
        pFirstSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_GUN_CTRL, pPed);
    }
    return pFirstSubTask;
}

CTask *CTaskComplexDestroyCarArmed::CreateSubTask(int iSubTaskType, CPed *pPed)
{
    CTask *pSubTask = NULL;
    switch (iSubTaskType)
    {
    case CTaskTypes::TASK_SIMPLE_GUN_CTRL:
    {
        CWeaponInfo *pWeaponInfo =
            CWeaponInfo::GetWeaponInfo(pPed->GetWeapon()->GetWeaponType(), pPed->GetWeaponSkill());
        if (pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_THROW))
            pSubTask = new CTaskSimpleThrowControl(m_pTargetVehicle, NULL);
        else
            pSubTask = new CTaskSimpleGunControl(m_pTargetVehicle, NULL, NULL, FTASK_FIRE_RANDOM_BURSTS, 5, 5000);
        break;
    }
    case CTaskTypes::TASK_SIMPLE_PAUSE:
        pSubTask = new CTaskSimplePause(100);
        break;
    case CTaskTypes::TASK_COMPLEX_GO_TO_POINT_AND_STAND_STILL:
        pSubTask = new CTaskComplexGoToPointAndStandStill(
            PEDMOVE_RUN, m_vecTargetPos, CTaskComplexGoToPointAndStandStill::ms_fTargetRadius,
            CTaskComplexGoToPointAndStandStill::ms_fSlowDownDistance, false, false);
        break;
    case CTaskTypes::TASK_COMPLEX_SEEK_ENTITY:
        pSubTask = new CTaskComplexSeekEntity<CEntitySeekPosCalculatorStandard>(m_pTargetVehicle, 50000, 1000, 1.0f,
                                                                                2.0f, 2.0f, true, true);
        break;
    default:
        pSubTask = NULL;
        break;
    }
    return pSubTask;
}

CTask *CTaskComplexDestroyCarArmed::ControlSubTask(CPed *pPed)
{
    if (m_pTargetVehicle == NULL)
        return NULL;
    if (m_bNewTarget)
        return CreateFirstSubTask(pPed);
    if (m_pTargetVehicle->m_nHealth <= 0.0f)
        return NULL;
    CTask *pNewSubtask = m_pSubTask;
    switch (m_pSubTask->GetTaskType())
    {
    case CTaskTypes::TASK_COMPLEX_GO_TO_POINT_AND_STAND_STILL:
        CalculateSearchPositionAndRanges(pPed);
        if (m_fDistanceToTarget < m_fDistanceToAttackPoint || m_fDistanceToTarget < m_fAttackRange ||
            pPed->m_nPedFlags.bStayInSamePlace)
        {
            pPed->SetMoveState(PEDMOVE_STILL);
            pNewSubtask = CreateSubTask(CTaskTypes::TASK_SIMPLE_GUN_CTRL, pPed);
        }
        break;
    case CTaskTypes::TASK_COMPLEX_SEEK_ENTITY:
        CalculateSearchPositionAndRanges(pPed);
        if (m_fDistanceToTarget < m_fAttackRange || pPed->m_nPedFlags.bStayInSamePlace)
        {
            pPed->SetMoveState(PEDMOVE_STILL);
            pNewSubtask = CreateSubTask(CTaskTypes::TASK_SIMPLE_GUN_CTRL, pPed);
        }
        break;
    }
    return pNewSubtask;
}

CTaskComplexRoadRage::CTaskComplexRoadRage(CPed *pTargetPed)
    : CTaskComplex(),
      m_pTargetPed(pTargetPed)
{
    if (m_pTargetPed)
        REGREF(m_pTargetPed, (CEntity **)&m_pTargetPed);
}

CTaskComplexRoadRage::~CTaskComplexRoadRage()
{
    if (m_pTargetPed)
        m_pTargetPed->CleanUpOldReference((CEntity **)&m_pTargetPed);
}

bool CTaskComplexRoadRage::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    return m_pSubTask->MakeAbortable(pPed, iPriority, pEvent);
}

CTask *CTaskComplexRoadRage::CreateFirstSubTask(CPed *pPed)
{
    CTask *pFirstSubTask = NULL;
    if (m_pTargetPed && pPed->m_pMyVehicle && pPed->m_nPedFlags.bInVehicle && m_pTargetPed->GetPedType() != PEDTYPE_COP)
    {
        if (pPed->m_nPedType >= PEDTYPE_GANG1 && pPed->m_nPedType <= PEDTYPE_GANG10)
        {
            pPed->GiveDelayedWeapon(WEAPONTYPE_PISTOL, 2000);
            pPed->SetCurrentWeapon(WEAPONTYPE_PISTOL);
        }
        else
        {
            int32 rand = CGeneral::GetRandomNumberInRange(0, 100);
            if (rand < 50)
            {
                eWeaponType weaponType;
                rand = CGeneral::GetRandomNumberInRange(0, 100);
                if (rand < 34)
                    weaponType = WEAPONTYPE_BASEBALLBAT;
                else if (rand < 67)
                    weaponType = WEAPONTYPE_GOLFCLUB;
                else
                    weaponType = WEAPONTYPE_SHOVEL;
                pPed->GiveDelayedWeapon(weaponType, 1);
                pPed->SetCurrentWeapon(weaponType);
            }
        }
        g_InterestingEvents.Add(CInterestingEvents::ERoadRage, pPed);
        pFirstSubTask = CreateSubTask(!m_pTargetPed->m_nPedFlags.bInVehicle ? CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT
                                                                            : CTaskTypes::TASK_COMPLEX_LEAVE_CAR,
                                      pPed);
    }
    return pFirstSubTask;
}

CTask *CTaskComplexRoadRage::CreateNextSubTask(CPed *pPed)
{
    CTask *pNewSubTask = NULL;
    if (m_pTargetPed == NULL)
        return NULL;
    switch (m_pSubTask->GetTaskType())
    {
    case CTaskTypes::TASK_COMPLEX_DESTROY_CAR:
    case CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT:
        pNewSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
        break;
    case CTaskTypes::TASK_SIMPLE_SHAKE_FIST:
        pNewSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_SEEK_ENTITY, pPed);
        break;
    case CTaskTypes::TASK_COMPLEX_SEEK_ENTITY:
        if (m_pTargetPed->m_nPedFlags.bInVehicle && m_pTargetPed->m_pMyVehicle &&
            pPed->GetWeapon()->m_eWeaponType != WEAPONTYPE_UNARMED)
            pNewSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_DESTROY_CAR, pPed);
        else
            pNewSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT, pPed);
        break;
    case CTaskTypes::TASK_COMPLEX_TURN_TO_FACE_ENTITY:
        pNewSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_SHAKE_FIST, pPed);
        break;
    case CTaskTypes::TASK_COMPLEX_LEAVE_CAR:
        if (pPed->m_nPedFlags.bInVehicle)
            pNewSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
        else
            pNewSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_TURN_TO_FACE_ENTITY, pPed);
        break;
    case CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER:
        if (pPed->m_pMyVehicle)
        {
            pPed->m_pMyVehicle->AutoPilot.Mission = CAutoPilot::MISSION_CRUISE;
            pPed->m_pMyVehicle->AutoPilot.CruiseSpeed = 10;
        }
        pNewSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
        break;
    }
    return pNewSubTask;
}

CTask *CTaskComplexRoadRage::ControlSubTask(CPed *pPed)
{
    CTask *pNewSubTask = m_pSubTask;
    if (m_pTargetPed == NULL)
    {
        m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_LEISURE, NULL);
        return pNewSubTask;
    }
    switch (m_pSubTask->GetTaskType())
    {
    case CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT:
        // too far from the target on foot: go back to the car
        if (pPed->m_pMyVehicle)
        {
            CVector targetDir = m_pTargetPed->GetPosition() - pPed->GetPosition();
            float targetDist = targetDir.MagnitudeSqr();
            if (targetDist > 20.0f * 20.0f)
                pNewSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER, pPed);
        }
        break;
    case CTaskTypes::TASK_COMPLEX_DESTROY_CAR:
        if (!m_pTargetPed->m_nPedFlags.bInVehicle)
            pNewSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT, pPed);
        else if (pPed->m_pMyVehicle)
        {
            CVector targetDir = m_pTargetPed->GetPosition() - pPed->GetPosition();
            float targetDist = targetDir.MagnitudeSqr();
            if (targetDist > 20.0f * 20.0f)
                pNewSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER, pPed);
        }
        break;
    }
    return pNewSubTask;
}

CTask *CTaskComplexRoadRage::CreateSubTask(int iSubTaskType, CPed *pPed) const
{
    CTask *pSubTask = NULL;
    if (m_pTargetPed == NULL)
        return NULL;
    switch (iSubTaskType)
    {
    case CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT:
        pSubTask = new CTaskComplexKillPedOnFoot(m_pTargetPed, -1, CTaskComplexKillPedOnFoot::NO_DUCKING, 0, 0,
                                                 CTaskComplexKillPedOnFoot::COMPETENCE_AVERAGE);
        break;
    case CTaskTypes::TASK_SIMPLE_SHAKE_FIST:
        pSubTask = new CTaskSimpleShakeFist();
        break;
    case CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER:
        pSubTask = new CTaskComplexEnterCarAsDriver(pPed->m_pMyVehicle);
        break;
    case CTaskTypes::TASK_COMPLEX_TURN_TO_FACE_ENTITY:
        pSubTask =
            new CTaskComplexTurnToFaceEntityOrCoord(m_pTargetPed, CTaskSimpleAchieveHeading::ms_fHeadingChangeRateFrac,
                                                    CTaskSimpleAchieveHeading::ms_fHeadingTolerance);
        break;
    case CTaskTypes::TASK_COMPLEX_SEEK_ENTITY:
        if (m_pTargetPed->m_pMyVehicle)
        {
            float inflictorRadius =
                CModelInfo::GetColModel(m_pTargetPed->m_pMyVehicle->GetModelIndex()).GetBoundRadius();
            pSubTask = new CTaskComplexSeekEntity<CEntitySeekPosCalculatorStandard>(
                m_pTargetPed->m_pMyVehicle, 20000, 1000, inflictorRadius + 1.0f, 2.0f, 2.0f, true, true);
        }
        else
            pSubTask = new CTaskComplexKillPedOnFoot(m_pTargetPed, -1, CTaskComplexKillPedOnFoot::NO_DUCKING, 0, 0,
                                                     CTaskComplexKillPedOnFoot::COMPETENCE_AVERAGE);
        break;
    case CTaskTypes::TASK_COMPLEX_DESTROY_CAR:
        if (m_pTargetPed->m_pMyVehicle)
            pSubTask = new CTaskComplexDestroyCar(m_pTargetPed->m_pMyVehicle, 0, 0, 0);
        else
            pSubTask = new CTaskComplexKillPedOnFoot(m_pTargetPed, -1, CTaskComplexKillPedOnFoot::NO_DUCKING, 0, 0,
                                                     CTaskComplexKillPedOnFoot::COMPETENCE_AVERAGE);
        break;
    case CTaskTypes::TASK_COMPLEX_LEAVE_CAR:
        pSubTask = new CTaskComplexLeaveCar(pPed->m_pMyVehicle, 0, 0, true, false);
        break;
    }
    return pSubTask;
}

CTaskComplexKillAllThreats::CTaskComplexKillAllThreats(const uint32 nDuckingConditions, const uint32 nTimeToDuck,
                                                       const uint32 nPercentageDuckChance)
    : CTaskComplex(),
      m_nDuckingConditions(nDuckingConditions),
      m_nTimeToDuck(nTimeToDuck),
      m_nPercentageDuckChance(nPercentageDuckChance)
{
}

CTaskComplexKillAllThreats::~CTaskComplexKillAllThreats()
{
}

CTask *CTaskComplexKillAllThreats::CreateNextSubTask(CPed *pPed)
{
    CTask *pNextSubTask = NULL;
    if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT)
    {
        CPed *pThreatPed = GetNextThreatPed(*pPed);
        if (pThreatPed)
            pNextSubTask =
                new CTaskComplexKillPedOnFoot(pThreatPed, -1, m_nDuckingConditions, m_nTimeToDuck,
                                              m_nPercentageDuckChance, CTaskComplexKillPedOnFoot::COMPETENCE_AVERAGE);
    }
    return pNextSubTask;
}

CTask *CTaskComplexKillAllThreats::CreateFirstSubTask(CPed *pPed)
{
    CPed *pThreatPed = GetNextThreatPed(*pPed);
    if (pThreatPed)
        return new CTaskComplexKillPedOnFoot(pThreatPed, -1, m_nDuckingConditions, m_nTimeToDuck,
                                             m_nPercentageDuckChance, CTaskComplexKillPedOnFoot::COMPETENCE_AVERAGE);
    return new CTaskSimpleStandStill(0, false, false, 8.0f);
}

CPed *CTaskComplexKillAllThreats::GetNextThreatPed(CPed &ped) const
{
    CPedIntelligence *pPedIntelligence = ped.GetPedIntelligence();
    CEntity **ppNearbyPeds = pPedIntelligence->GetNearbyPeds();
    const int iMaxNumPeds = 16;
    CPed *pThreatPed = NULL;
    int iThreatPedAcquaintanceType;
    CPedAcquaintanceScanner scanner(true, false, false);
    scanner.FindClosestAcquaintance(ped, ACQUAINTANCE_TYPE_PED_HATE, ppNearbyPeds, iMaxNumPeds, pThreatPed,
                                    iThreatPedAcquaintanceType);
    return pThreatPed;
}

CTask *CTaskComplexKillAllThreats::ControlSubTask(CPed *pPed)
{
    return m_pSubTask;
}

CTaskComplexKillPedGroupOnFoot::CTaskComplexKillPedGroupOnFoot(const int iGroupID, CPed *pCurrentPed)
    : CTaskComplex(),
      m_iGroupID(iGroupID),
      m_pCurrentPed(pCurrentPed)
{
    if (m_pCurrentPed)
        REGREF(m_pCurrentPed, (CEntity **)&m_pCurrentPed);
}

CTaskComplexKillPedGroupOnFoot::~CTaskComplexKillPedGroupOnFoot()
{
    if (m_pCurrentPed)
        m_pCurrentPed->CleanUpOldReference((CEntity **)&m_pCurrentPed);
}

CTask *CTaskComplexKillPedGroupOnFoot::CreateNextSubTask(CPed *pPed)
{
    if (m_pCurrentPed)
    {
        m_pCurrentPed->CleanUpOldReference((CEntity **)&m_pCurrentPed);
        m_pCurrentPed = NULL;
    }
    CTask *pNextSubTask = NULL;
    switch (m_pSubTask->GetTaskType())
    {
    case CTaskTypes::TASK_NONE:
    case CTaskTypes::TASK_SIMPLE_LOOK_ABOUT:
        pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
        break;
    case CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT:
        // the target died: go for the group's next nearest living member, or look about when none is left
        m_pCurrentPed = ComputeNearestLivingGroupPed(*pPed, false);
        if (m_pCurrentPed)
        {
            REGREF(m_pCurrentPed, (CEntity **)&m_pCurrentPed);
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT, pPed);
        }
        else
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_LOOK_ABOUT, pPed);
        break;
    }
    return pNextSubTask;
}

CTask *CTaskComplexKillPedGroupOnFoot::CreateFirstSubTask(CPed *pPed)
{
    if (m_pCurrentPed)
        return CreateSubTask(CPedGroups::AreInSameGroup(pPed, m_pCurrentPed)
                                 ? CTaskTypes::TASK_NONE
                                 : CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT,
                             pPed);
    m_pCurrentPed = ComputeNearestLivingGroupPed(*pPed, false);
    if (m_pCurrentPed)
    {
        REGREF(m_pCurrentPed, (CEntity **)&m_pCurrentPed);
        return CreateSubTask(CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT, pPed);
    }
    return CreateSubTask(CTaskTypes::TASK_NONE, pPed);
}

CTask *CTaskComplexKillPedGroupOnFoot::ControlSubTask(CPed *pPed)
{
    return m_pSubTask;
}

CTask *CTaskComplexKillPedGroupOnFoot::CreateSubTask(const int iSubTaskType, CPed *pPed) const
{
    CTask *pSubTask = NULL;
    switch (iSubTaskType)
    {
    case CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT:
        pSubTask = new CTaskComplexKillPedOnFoot(m_pCurrentPed, -1, CTaskComplexKillPedOnFoot::NO_DUCKING, 0, 0,
                                                 CTaskComplexKillPedOnFoot::COMPETENCE_AVERAGE);
        break;
    case CTaskTypes::TASK_SIMPLE_LOOK_ABOUT:
        pSubTask = new CTaskSimpleLookAbout(CGeneral::GetRandomNumberInRange(3000, 4000));
        break;
    case CTaskTypes::TASK_NONE:
        pSubTask = new CTaskSimpleNone();
        break;
    }
    return pSubTask;
}

CPed *CTaskComplexKillPedGroupOnFoot::ComputeNearestLivingGroupPed(const CPed &ped, const bool bFlag) const
{
    CPedGroup &group = CPedGroups::ms_groups[m_iGroupID];
    const CPedGroupMembership &membership = *group.GetGroupMembership();
    CEntity *pLeaderTargetEntity = NULL;
    if (!bFlag)
    {
        CPedGroup *pPedGroup = CPedGroups::GetPedsGroup(&ped);
        if (pPedGroup)
        {
            CPed *pLeader = pPedGroup->GetGroupMembership()->GetLeader();
            if (pLeader && pLeader != &ped)
            {
                pLeaderTargetEntity = pLeader->GetWeaponLockOnTarget();
                if (pLeaderTargetEntity == NULL || !pLeaderTargetEntity->GetIsTypePed())
                    pLeaderTargetEntity = ComputeNearestLivingGroupPed(*pLeader, true);
            }
        }
    }
    CPed *pNearestLiving = NULL;
    float fMinDist2 = FLT_MAX;
    int i;
    for (i = 0; i < CPedGroupMembership::MAX_NUM_MEMBERS; i++)
    {
        CPed *pMember = membership.GetMember(i);
        if (pMember && pLeaderTargetEntity != pMember && pMember->IsAlive() == true && pMember->m_nHealth > 0.0f &&
            pMember != &ped && !CPedGroups::AreInSameGroup(pMember, &ped))
        {
            CVector vDiff;
            vDiff.FromSubtract(pMember->GetPosition(), ped.GetPosition());
            const float fDist2 = vDiff.MagnitudeSqr();
            if (fDist2 < fMinDist2)
            {
                bool bCanPursue = true;
                if (pMember->IsPlayer() && pMember->GetPlayerWanted()->m_nCopsInPursuit)
                    bCanPursue = ped.GetPedType() == PEDTYPE_COP || ped.GetCharCreatedBy() != RANDOM_CHAR;
                if (bCanPursue)
                {
                    fMinDist2 = fDist2;
                    pNearestLiving = pMember;
                }
            }
        }
    }
    if (pNearestLiving)
        pLeaderTargetEntity = pNearestLiving;
    return (CPed *)pLeaderTargetEntity;
}

CTaskSimpleStealthKill::CTaskSimpleStealthKill(bool bAttacker, CPed *pOtherPed, AssocGroupId nAnimGroup)
    : CTaskSimple(),
      m_bAttacker(bAttacker),
      m_pOtherPed(pOtherPed),
      m_nAnimGroup(nAnimGroup),
      m_bIsFinished(false),
      m_bAnimAdded(false),
      m_pAnim(NULL),
      m_nWaitForAnimCounter(0)
{
    if (m_pOtherPed)
        REGREF(m_pOtherPed, (CEntity **)&m_pOtherPed);
}

CTaskSimpleStealthKill::~CTaskSimpleStealthKill()
{
    TIDYREF(m_pOtherPed, (CEntity **)&m_pOtherPed);
    if (m_pAnim)
        m_pAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
}

bool CTaskSimpleStealthKill::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    if (iPriority == ABORT_PRIORITY_IMMEDIATE)
    {
        if (m_pAnim)
        {
            m_pAnim->SetBlendDelta(-1000.0f);
            m_pAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
            m_pAnim = NULL;
        }
        m_bIsFinished = true;
        return true;
    }
    else if (iPriority == ABORT_PRIORITY_URGENT && !m_bAttacker && m_pAnim &&
             m_pAnim->GetAnimId() == ANIM_STEALTH_HIT_PART2 && pEvent &&
             pEvent->GetEventType() == CEventTypes::EVENT_DAMAGE &&
             ((CEventDamage *)pEvent)->GetInflictor() == m_pOtherPed)
    {
        m_bIsFinished = true;
        m_pAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
        m_pAnim = NULL;
        return true;
    }
    return false;
}

static TweakFloat STEALTH_KILL_RANGE_OFFSET = 1.0f;
static TweakFloat STEALTH_KILL_RANGE_ERROR = 0.02f;
static TweakFloat STEALTH_KILL_RANGE_MOVERATE = 0.05f;

bool CTaskSimpleStealthKill::ProcessPed(CPed *pPed)
{
    if (m_bIsFinished || m_pOtherPed == NULL)
        return true;
    if (m_pAnim == NULL)
    {
        if (!m_bAttacker)
            pPed->SetPedState(PED_DIE_BY_STEALTH);
        ManageAnim(pPed);
    }
    if (m_pAnim || !m_bAnimAdded)
    {
        pPed->m_ik.SetFlag(PEDIK_SLOPE_PITCH);
        CVector vecDelta = m_pOtherPed->GetPosition() - pPed->GetPosition();
        if (m_bAttacker)
        {
            // the attacker closes in to STEALTH_KILL_RANGE_OFFSET from the victim
            float fDist = vecDelta.Magnitude() - STEALTH_KILL_RANGE_OFFSET;
            if (CMaths::Abs(fDist) > STEALTH_KILL_RANGE_ERROR)
            {
                fDist = MIN(fDist, CTimer::GetTimeStep() * STEALTH_KILL_RANGE_MOVERATE);
                pPed->m_extractedVelocity.x = 0.0f;
                pPed->m_extractedVelocity.y = fDist;
            }
        }
        else
        {
            if (m_pAnim && m_pAnim->GetAnimId() != ANIM_STEALTH_HIT_PART1)
                return false;
            vecDelta *= -1.0f;
        }
        pPed->m_fDesiredHeading = CMaths::ATan2(-vecDelta.x, vecDelta.y);
    }
    return false;
}

void CTaskSimpleStealthKill::ManageAnim(CPed *pPed)
{
    CAnimBlock *pAnimBlock = CAnimManager::GetAnimBlendAssoc(m_nAnimGroup)->GetAnimBlock();
    if (pAnimBlock == NULL || !pAnimBlock->m_loaded)
    {
        m_nWaitForAnimCounter += CTimer::GetTimeElapsedInMilliseconds();
        if (m_nWaitForAnimCounter > 10000)  // give up after 10 s without the anim block
            m_bIsFinished = true;
        return;
    }
    if (m_bAttacker)
        m_pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, m_nAnimGroup, ANIM_STEALTH_ATTACK, 8.0f);
    else if (m_bAnimAdded)
    {
        m_pAnim =
            CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, m_nAnimGroup, ANIM_STEALTH_HIT_PART2, 8.0f);
        CPedDamageResponseCalculator damageResponseCalculator(
            m_pOtherPed, CPedDamageResponseCalculator::ms_fStealthKillDamage, m_pOtherPed->GetWeapon()->GetWeaponType(),
            PED_SPHERE_CHEST, false);
        CEventDamage event(m_pOtherPed, CTimer::GetTimeInMilliseconds(), m_pOtherPed->GetWeapon()->GetWeaponType(),
                           PED_SPHERE_CHEST, 0, false, pPed->m_nPedFlags.bInVehicle);
        if (event.AffectsPed(pPed) == true)
        {
            damageResponseCalculator.ComputeDamageResponse(pPed, event.GetDamageResponseData(), true);
            event.SetAnimInfo(m_nAnimGroup, ANIM_STEALTH_HIT_PART2, 8.0f, 1.0f);
            event.SetAnimAdded();
            pPed->GetPedIntelligence()->AddEvent(event, false);
        }
    }
    else
        m_pAnim =
            CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, m_nAnimGroup, ANIM_STEALTH_HIT_PART1, 8.0f);
    m_pAnim->SetFinishCallback(FinishAnimStealthKillCB, this);
    m_bAnimAdded = true;
}

void CTaskSimpleStealthKill::FinishAnimStealthKillCB(CAnimBlendAssociation *pAnim, void *pData)
{
    CTaskSimpleStealthKill *pTask = (CTaskSimpleStealthKill *)pData;
    if (pAnim->GetAnimId() == ANIM_STEALTH_ATTACK || pAnim->GetAnimId() == ANIM_STEALTH_HIT_PART2)
        pTask->m_bIsFinished = true;
    pTask->m_pAnim = NULL;
}

CTaskComplexKillPedFromBoat::CTaskComplexKillPedFromBoat(CPed *pTargetPed)
    : CTaskComplex(),
      m_pTargetPed(pTargetPed)
{
    if (m_pTargetPed)
        REGREF(m_pTargetPed, (CEntity **)&m_pTargetPed);
}

CTaskComplexKillPedFromBoat::~CTaskComplexKillPedFromBoat()
{
    if (m_pTargetPed)
        m_pTargetPed->CleanUpOldReference((CEntity **)&m_pTargetPed);
}

CTask *CTaskComplexKillPedFromBoat::CreateNextSubTask(CPed *pPed)
{
    return new CTaskSimpleStandStill(0, true, false, 8.0f);
}

CTask *CTaskComplexKillPedFromBoat::CreateFirstSubTask(CPed *pPed)
{
    pPed->m_nPedFlags.bStayInSamePlace = true;
    return new CTaskSimpleStandStill(0, true, false, 8.0f);
}

CTask *CTaskComplexKillPedFromBoat::ControlSubTask(CPed *pPed)
{
    CTask *pReturnTask = m_pSubTask;
    switch (pReturnTask->GetTaskType())
    {
    case CTaskTypes::TASK_SIMPLE_STAND_STILL:
        if (pPed->GetPedType() == PEDTYPE_COP && m_pTargetPed && m_pTargetPed->IsPlayer() == true &&
            FindPlayerWanted(-1)->m_WantedLevel != WANTED_CLEAN &&
            m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL) == true)
            pReturnTask = new CTaskComplexKillPedOnFoot(m_pTargetPed, -1, CTaskComplexKillPedOnFoot::NO_DUCKING, 0, 0,
                                                        CTaskComplexKillPedOnFoot::COMPETENCE_AVERAGE);
        break;
    case CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT:
        if (pPed->GetPedType() == PEDTYPE_COP && m_pTargetPed && m_pTargetPed->IsPlayer() == true)
        {
            if (m_pTargetPed->m_nPedFlags.bInVehicle && m_pTargetPed->m_pMyVehicle)
            {
                if (m_pTargetPed->m_pMyVehicle->m_VehicleAudioEntity.m_VehicleAudioSetting.VehicleAudioType == AE_BOAT)
                    AudioEngine.SayPedless(AUDIO_EVENT_SPEECH_PED, CONTEXT_GLOBAL_POLICE_BOAT, pPed, 0, 1.0f, false,
                                           false, false);
            }
            else if (m_pTargetPed->m_nPhysicalFlags.bIsInWater)
                AudioEngine.SayPedless(AUDIO_EVENT_SPEECH_PED, CONTEXT_GLOBAL_POLICE_OVERBOARD, pPed, 0, 1.0f, false,
                                       false, false);
        }
        if (pPed->GetPedType() == PEDTYPE_COP && m_pTargetPed && m_pTargetPed->IsPlayer() == true &&
            FindPlayerWanted(-1)->m_WantedLevel == WANTED_CLEAN &&
            m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL) == true)
            pReturnTask = new CTaskSimpleStandStill(0, true, false, 8.0f);
        break;
    }
    return pReturnTask;
}

bool CTaskSimpleSetCharIgnoreWeaponRangeFlag::ProcessPed(CPed *pPed)
{
    pPed->m_nPedFlags.bIgnoreWeaponRange = m_bIgnoreRange;
    return true;
}

CTaskComplexSeekCoverUntilTargetDead::CTaskComplexSeekCoverUntilTargetDead(const int iGroupId)
    : CTaskComplex(),
      m_iGroupId(iGroupId),
      m_pTargetPed(NULL),
      m_pCoverPed(NULL)
{
}

CTaskComplexSeekCoverUntilTargetDead::CTaskComplexSeekCoverUntilTargetDead(CPed *pTargetPed)
    : CTaskComplex(),
      m_iGroupId(-1),
      m_pTargetPed(pTargetPed),
      m_pCoverPed(NULL)
{
    if (m_pTargetPed)
        REGREF(m_pTargetPed, (CEntity **)&m_pTargetPed);
}

CTaskComplexSeekCoverUntilTargetDead::~CTaskComplexSeekCoverUntilTargetDead()
{
    TIDYREF(m_pTargetPed, (CEntity **)&m_pTargetPed);
    if (m_pCoverPed)
        m_pCoverPed->CleanUpOldReference((CEntity **)&m_pCoverPed);
}

CTask *CTaskComplexSeekCoverUntilTargetDead::CreateNextSubTask(CPed *pPed)
{
    if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_STAND_STILL)
        return NULL;
    return CreateFirstSubTask(pPed);
}

// The condition tests m_pCoverPed first (line 10518's columns: the cover load at the condition's start, the target
// test at the `&&`): SimplifyCFG speculates the cheap target test into the first block (an `or` of both), and
// SelectionDAGBuilder splits the `or` back into two branches with the target test first, so the cover load lands in
// the second one with the shared NULL.
CTask *CTaskComplexSeekCoverUntilTargetDead::CreateFirstSubTask(CPed *pPed)
{
    TIDYREF(m_pTargetPed, (CEntity **)&m_pTargetPed);
    TIDYREF(m_pCoverPed, (CEntity **)&m_pCoverPed);
    m_pCoverPed = GetCoverPed(pPed);
    m_pTargetPed = GetTargetPed();
    if (m_pCoverPed && m_pTargetPed)
    {
        REGREF(m_pTargetPed, (CEntity **)&m_pTargetPed);
        REGREF(m_pCoverPed, (CEntity **)&m_pCoverPed);
        CTaskComplexSequence *pTaskSeq = new CTaskComplexSequence();
        TTaskComplexSeekEntityRadiusAngleOffset *p =
            new TTaskComplexSeekEntityRadiusAngleOffset(m_pCoverPed, 50000, 1000, 1.0f, 2.0f, 2.0f, true, true);
        CEntitySeekPosCalculatorRadiusAngleOffset r(1.5f, PI);
        p->SetEntitySeekPosCalculator(r);
        pTaskSeq->AddTask(p);
        pTaskSeq->AddTask(new CTaskComplexTurnToFaceEntityOrCoord(m_pTargetPed,
                                                                  CTaskSimpleAchieveHeading::ms_fHeadingChangeRateFrac,
                                                                  CTaskSimpleAchieveHeading::ms_fHeadingTolerance));
        pTaskSeq->AddTask(new CTaskSimpleStandStill(2000, false, false, 8.0f));
        return pTaskSeq;
    }
    return NULL;
}

CPed *CTaskComplexSeekCoverUntilTargetDead::GetTargetPed() const
{
    // with a group: its leader if alive, else its first living follower; without one, the target ped if alive
    CPed *pTargetPed = NULL;
    if (m_iGroupId >= 0)
    {
        CPed *p = CPedGroups::ms_groups[m_iGroupId].GetGroupMembership()->GetLeader();
        if (p && p->IsAlive())
            pTargetPed = p;
        else
        {
            for (int i = 0; i < CPedGroupMembership::LEADER; i++)
            {
                CPed *pMember = CPedGroups::ms_groups[m_iGroupId].GetGroupMembership()->GetMember(i);
                if (pMember && pMember->IsAlive())
                {
                    pTargetPed = pMember;
                    break;
                }
            }
        }
    }
    else if (m_pTargetPed && m_pTargetPed->IsAlive() == true)
        pTargetPed = m_pTargetPed;
    return pTargetPed;
}

CPed *CTaskComplexSeekCoverUntilTargetDead::GetCoverPed(CPed *pPed) const
{
    float fClosest2 = FLT_MAX;
    CPed *pCoverPed = NULL;
    CPedGroup *pPedGroup = CPedGroups::GetPedsGroup(pPed);
    if (pPedGroup)
    {
        for (int i = 0; i < CPedGroupMembership::MAX_NUM_MEMBERS; i++)
        {
            CPed *pMember = pPedGroup->GetGroupMembership()->GetMember(i);
            if (pMember && pMember != pPed && !pMember->GetWeapon()->IsTypeMelee() && pMember->IsAlive() == true)
            {
                CVector vDiff;
                vDiff.FromSubtract(pPed->GetPosition(), pMember->GetPosition());
                const float f2 = vDiff.MagnitudeSqr();
                if (f2 < fClosest2)
                {
                    fClosest2 = f2;
                    pCoverPed = pMember;
                }
            }
        }
    }
    return pCoverPed;
}

CTask *CTaskComplexSeekCoverUntilTargetDead::ControlSubTask(CPed *pPed)
{
    if (m_pTargetPed == NULL || !m_pTargetPed->IsAlive())
    {
        TIDYREF(m_pTargetPed, (CEntity **)&m_pTargetPed);
        m_pTargetPed = GetTargetPed();
        if (m_pTargetPed)
            REGREF(m_pTargetPed, (CEntity **)&m_pTargetPed);
        if (m_pTargetPed == NULL)
        {
            if (m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL) == true)
                return new CTaskSimpleStandStill(-1, false, false, 8.0f);
        }
    }
    if (m_pCoverPed == NULL || m_pCoverPed->IsAlive() != true)
    {
        TIDYREF(m_pCoverPed, (CEntity **)&m_pCoverPed);
        // original bug: the new cover ped is the target (GetTargetPed), not GetCoverPed(pPed)
        m_pCoverPed = GetTargetPed();
        if (m_pCoverPed)
            REGREF(m_pCoverPed, (CEntity **)&m_pCoverPed);
        if (m_pCoverPed == NULL)
        {
            if (m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL) == true)
                return new CTaskSimpleStandStill(-1, false, false, 8.0f);
        }
        else if (m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL) == true)
        {
            CTaskComplexSequence *pTaskSeq = new CTaskComplexSequence();
            TTaskComplexSeekEntityRadiusAngleOffset *p =
                new TTaskComplexSeekEntityRadiusAngleOffset(m_pCoverPed, 50000, 1000, 1.0f, 2.0f, 2.0f, true, true);
            CEntitySeekPosCalculatorRadiusAngleOffset r(1.5f, PI);
            p->SetEntitySeekPosCalculator(r);
            pTaskSeq->AddTask(p);
            pTaskSeq->AddTask(new CTaskComplexTurnToFaceEntityOrCoord(
                m_pTargetPed, CTaskSimpleAchieveHeading::ms_fHeadingChangeRateFrac,
                CTaskSimpleAchieveHeading::ms_fHeadingTolerance));
            pTaskSeq->AddTask(new CTaskSimpleStandStill(2000, false, false, 8.0f));
            return pTaskSeq;
        }
    }
    return m_pSubTask;
}
