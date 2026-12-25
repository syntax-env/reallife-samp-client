#include "PlayerPed.h"
#ifdef SAMP_BUILD
#include "samp_engine_hooks.h"
#endif
#include <float.h>
#include <string.h>
#include "PedGroup.h"
#include "PedIntelligence.h"
#include "../Animation/AnimManager.h"
#include "../Animation/RpAnimBlend.h"
#include "../Audio/PC/GameAudioEvents.h"
#include "../Audio/PC/GlobalSpeechContexts.h"
#include "../Core/Camera.h"
#include "../Core/Pad.h"
#include "../Core/Stats.h"
#include "../Core/Timer.h"
#include "../Core/World.h"
#include "../Core/player.h"
#include "../Control/gamelogic.h"
#include "../Core/Fire.h"
#include "../Renderer/mblur.h"
#include "../Task/TaskPlayer.h"
#include "../Task/TaskSecondary.h"
#include "../Task/TaskTypes.h"
#include "../Event/EventTypes.h"
#include "../Vehicles/Vehicle.h"
#include "../Audio/AudioEngine.h"
#include "../Renderer/font.h"
#include "../Renderer/sprite2d.h"
#include "../skeleton/skeleton.h"
#include "../Control/darkel.h"
#include "../FrontEnd/MobileSettings.h"
#include "../Objects/CutsceneObject.h"
#include "../Vehicles/Heli.h"
#include "../Vehicles/Planes.h"
#include "../../RWMBR/SDK/src/pipe/p2/baim3d.h"
#include "../../RWMBR/SDK/src/plcore/baimmedi.h"
#include "../Audio/AEPedSpeechAudioEntity.h"
#include "../FrontEnd/Radar.h"
#include "../Task/TaskBasic.h"

extern "C" UInt8 gaGangColoursR[10];
extern "C" UInt8 gaGangColoursG[10];
extern "C" UInt8 gaGangColoursB[10];
#include "../RwStuff/VisibilityPlugins.h"
#include "../ModelInfo/WeaponModelInfo.h"
#include "../ModelInfo/PedModelInfo.h"
#include "../ModelInfo/ModelInfo.h"
#include "../Clothes/clothes.h"
#include "../Task/TaskAttack.h"
#include "../Renderer/Streaming.h"
#include "../Control/carctrl.h"
#include "../Task/TaskFlee.h"
#include "../Renderer/Sprite.h"
#include "../Core/Pools.h"
#include "copped.h"
#include "../Collision/Collision.h"
#include "../Control/cheat.h"
#include "../Weapons/Weapon.h"
#include "../Core/General.h"
#include "../Event/Events.h"
#include "../Control/tag.h"
#include "../Objects/Object.h"
#include "../FrontEnd/HID.h"
#include "../Collision/ColPoint.h"
#include "../Weapons/WeaponEffects.h"
#include "../Animation/AnimBlendAssociation.h"
#include "../Vehicles/WaterLevel.h"
#include "../Control/entryexits.h"
#include "../Core/ropes.h"
#include "../FrontEnd/TouchInterface.h"
#include "../FrontEnd/Frontend.h"

// Names ours, not the original's (unconfirmed)
// ProcessControl: the player says "keep up" when the nearest group member is between these distances
#define GROUP_KEEP_UP_MIN_DIST 20.0f
#define GROUP_KEEP_UP_MAX_DIST 100.0f
// HandleTapToTarget's score: a target's distance from the player (its score falls to 0 at TAP_TARGET_SCORE_RANGE)
// weighs TAP_TARGET_DIST_WEIGHT, the tap's distance from it on screen (0 at TAP_TARGET_TOUCH_RANGE screen widths)
// TAP_TARGET_TOUCH_WEIGHT
#define TAP_TARGET_SCORE_RANGE 20.0f
#define TAP_TARGET_TOUCH_RANGE 0.04f
#define TAP_TARGET_DIST_WEIGHT 0.35f
#define TAP_TARGET_TOUCH_WEIGHT 0.65f
// FindPedToAttack: a ped further than this from the player counts as off the aim line by TARGET_FAR_DIST_PENALTY of
// each metre past it
#define TARGET_FAR_DIST 20.0f
#define TARGET_FAR_DIST_PENALTY 0.2f

// the minigun's barrel spin (CPlayerPedData::m_fGunSpinSpeed), per time step
static TweakFloat CHAINGUN_SPINUP_RATE = 0.025f;
static TweakFloat CHAINGUN_SPINDOWN_RATE = 0.003f;
static TweakFloat CHAINGUN_SPIN_MAXSPEED = 0.45f;

float TargetAngleCone = 90.0f;
float WiderTargetAngleCone = 140.0f;
float ConeShift = 3.0f;

bool CPlayerPed::bDebugPlayerInvincible;
bool CPlayerPed::bDebugTargetting;
bool CPlayerPed::bDebugTapToTarget;
bool CPlayerPed::bSwipeTargetHeads;
bool CPlayerPed::bHasDisplayedPlayerQuitEnterCarHelpText;

CPlayerPed::CPlayerPed(int32 nPlayerInfoIndex, bool bForReplay)
    : CPed(PEDTYPE_PLAYER1)
{
    m_pPlayerData = &CWorld::Players[nPlayerInfoIndex].PlayerPedData;

    m_pPlayerData->AllocateData();

    SetModelIndex(0);
    SetInitialState(bForReplay);

    SetWeaponLockOnTarget(NULL);

    SetPedState(PED_IDLE);

    // makes sure the idle anims are in memory
    CAnimManager::GetAnimationBlockIndex("playidles");

    if (!bForReplay)
    {
        GetPlayerData()->m_PlayerGroup = CPedGroups::AddGroup();
        CPedGroups::ms_groups[GetPlayerData()->m_PlayerGroup].GetGroupIntelligence()->SetDefaultTaskAllocatorType(
            CPedGroupDefaultTaskAllocatorTypes::DEFAULT_TASK_ALLOCATOR_RANDOM);
        CPedGroups::ms_groups[GetPlayerData()->m_PlayerGroup].SetGroupCreatedBy(CPedGroup::MISSION_GROUP);
        CPedGroups::ms_groups[GetPlayerData()->m_PlayerGroup].GetGroupMembership()->SetLeader(this);
        CPedGroups::ms_groups[GetPlayerData()->m_PlayerGroup].Process();
        GetPlayerData()->m_GroupStuffDisabled = false;
        GetPlayerData()->m_GroupAlwaysFollow = false;
        GetPlayerData()->m_GroupNeverFollow = false;
    }

    m_nMaxHealth = CStats::GetFatAndMuscleModifier(STAT_MODIFIER_MAX_HEALTH);
    m_nHealth = m_nMaxHealth;
    m_nExtraMeleeCombo = 15;
    m_nExtraMeleeComboFlags = 15;

    m_pMouseLockOnRecruitPed = NULL;
    m_iMouseLockOnRecruitTimer = 0;

    m_PedSpeechAudioEntity.Initialise(this);
    GetPedIntelligence()->SetInformRespectedFriends(30.0f, 2);
}

CPlayerPed::~CPlayerPed()
{
    if (GetPlayerData()->m_MeleeWeaponAnimReferenced)
    {
        CAnimBlock *pAnimBlock =
            CAnimManager::GetAnimBlendAssoc(GetPlayerData()->m_MeleeWeaponAnimReferenced)->GetAnimBlock();
        int32 blockIndex = pAnimBlock - CAnimManager::ms_aAnimBlocks;
        CAnimManager::RemoveAnimBlockRef(blockIndex);
        GetPlayerData()->m_MeleeWeaponAnimReferenced = ANIM_STD_PED;
    }
    if (GetPlayerData()->m_MeleeWeaponAnimReferencedExtra)
    {
        CAnimBlock *pAnimBlock =
            CAnimManager::GetAnimBlendAssoc(GetPlayerData()->m_MeleeWeaponAnimReferencedExtra)->GetAnimBlock();
        int32 blockIndex = pAnimBlock - CAnimManager::ms_aAnimBlocks;
        CAnimManager::RemoveAnimBlockRef(blockIndex);
        GetPlayerData()->m_MeleeWeaponAnimReferencedExtra = ANIM_STD_PED;
    }
    CPedGroups::RemoveGroup(GetPlayerData()->m_PlayerGroup);
}

void CPlayerPed::SetupPlayerPed(int32 nPlayerNum)
{
    CWorld::Players[nPlayerNum].pPed = new CPlayerPed(nPlayerNum, false);

    if (nPlayerNum == 1)
        CWorld::Players[nPlayerNum].pPed->SetPedType(PEDTYPE_PLAYER2);

    CWorld::Players[nPlayerNum].pPed->SetOrientation(0.0f, 0.0f, 0.0f);

    CWorld::Add(CWorld::Players[nPlayerNum].pPed);
    CWorld::Players[nPlayerNum].pPed->SetShootingAccuracy(100);
    CWorld::Players[nPlayerNum].PlayerState = CPlayerInfo::PLAYERSTATE_PLAYING;
}

void CPlayerPed::RemovePlayerPed(int32 nPlayerNum)
{
    CPed *pPed = CWorld::Players[nPlayerNum].pPed;

    if (pPed == NULL)
        return;

    if (pPed->m_pMyVehicle && pPed->m_pMyVehicle->pDriver == pPed)
    {
        pPed->m_pMyVehicle->SetStatus(STATUS_PHYSICS);
        pPed->m_pMyVehicle->SetGasPedal(0.0f);
        pPed->m_pMyVehicle->SetBrakePedal(0.1f);
    }

    CWorld::Remove(CWorld::Players[nPlayerNum].pPed);
    delete CWorld::Players[nPlayerNum].pPed;
    CWorld::Players[nPlayerNum].pPed = NULL;
}

void CPlayerPed::DeactivatePlayerPed(int32 nPlayerNum)
{
    CWorld::Remove(CWorld::Players[nPlayerNum].pPed);
}

void CPlayerPed::ReactivatePlayerPed(int32 nPlayerNum)
{
    CWorld::Add(CWorld::Players[nPlayerNum].pPed);
}

void CPlayerPed::SetInitialState(bool bReplay)
{
    CMBlur::ClearDrunkBlur();
    CTimer::SetTimeScale(1.0f);

    SetUsesCollision(true);
    m_nPhysicalFlags.bDoGravity = true;

    ClearAimFlag();
    ClearLookFlag();

    m_nPedFlags.bRenderPedInCar = true;

    if (m_pFire)
        m_pFire->Extinguish();

    SetPedState(PED_IDLE);
    SetMoveState(PEDMOVE_STILL);

    m_nPedFlags.bIsDucking = false;
    m_nPedFlags.bDontRender = false;
    m_nPedFlags.bIsBeingArrested = false;
    m_nPedFlags.bCanExitCar = true;

    GetPedIntelligence()->FlushIntelligence();

    RpAnimBlendClumpRemoveAllAssociations((RpClump *)m_pRwObject);

    GetPedIntelligence()->AddTaskDefault(new CTaskSimplePlayerOnFoot(), false);

    m_motionAnimGroup = ANIM_PLAYER_PED;
    m_nPedFlags.bIsPedDieAnimPlaying = false;
    if (GetPlayerData())
        GetPlayerData()->m_bAdrenaline = false;
    SetRealMoveAnim();
    m_pPedStats->m_nTemper = 50;

    if (m_pAttachToEntity && !m_nFlags.bUsesCollision)
        m_nFlags.bUsesCollision = true;
    m_pAttachToEntity = NULL;
    m_nOriginalWeaponAmmo = 0;

    m_pPedIntelligence->AddTaskSecondaryFacialComplex(new CTaskComplexFacial());

    if (!bReplay)
        TellGroupToStartFollowingPlayer(true, false, true);

    if (GetPlayerData())
        GetPlayerData()->SetInitialState();
}

CPad *CPlayerPed::GetPadFromPlayer()
{
    switch (m_nPedType)
    {
    case PEDTYPE_PLAYER1:
        return CPad::GetPad(0);
    case PEDTYPE_PLAYER2:
        return CPad::GetPad(1);
    default:
        return NULL;
    }
}

Bool8 CPlayerPed::CanPlayerStartMission()
{
    if (CGameLogic::GameState == CGameLogic::GAMESTATE_PLAYING && !CGameLogic::IsCoopGameGoingOn())
    {
        if (IsPedInControl() || GetPedState() == PED_DRIVING)
        {
            if (GetPedIntelligence()->GetNonTempTaskEventResponse() == NULL &&
                (GetPedIntelligence()->GetTaskPrimary() == NULL ||
                 GetPedIntelligence()->GetTaskPrimary()->GetTaskType() == CTaskTypes::TASK_SIMPLE_CAR_DRIVE) &&
                GetPedIntelligence()->GetTaskSecondaryAttack() == NULL && IsAlive() == true)
            {
                return GetPedIntelligence()->GetEventOfType(CEventTypes::EVENT_SCRIPT_COMMAND) == NULL;
            }
        }
    }
    return false;
}

void CPlayerPed::ProcessControl()
{
    CPad *playerPad = CPad::GetPad(0);
    int lastInstanceIndex = CHID::GetInstanceIndex();

    CHID::SetInstanceIndex(CWorld::Players[1].pPed == this);

    playerPad = CPad::GetPad(0);

    CWeapon::StaticUpdate();

    if (GetPlayerData()->m_nCarDangerCounter)
        GetPlayerData()->m_nCarDangerCounter--;

    if (GetPlayerData()->m_nCarDangerCounter == 0)
        GetPlayerData()->m_pDangerCar = NULL;

    if (bDebugPlayerInvincible && FindPlayerVehicle(-1, false))
        FindPlayerVehicle(-1, false)->m_nVehicleFlags.bCanBeDamaged = false;

    if (GetPlayerData()->m_bFadeDrunkenness)
    {
        if (GetPlayerData()->m_nDrunkenness <= 1)
        {
            GetPlayerData()->m_nDrunkenness = 0;
            CMBlur::ClearDrunkBlur();
            GetPlayerData()->m_bFadeDrunkenness = false;
        }
        else
            GetPlayerData()->m_nDrunkenness -= 1;
    }

    if (GetPlayerData()->m_nDrunkenness)
        CMBlur::SetDrunkBlur(GetPlayerData()->m_nDrunkenness / 255.0f);

    if (GetPlayerData()->m_bRequireHandleBreath)
        HandlePlayerBreath(false, 1.0f);
    GetPlayerData()->m_bRequireHandleBreath = true;

    CPed::ProcessControl();

    m_nPedFlags.bCheckColAboveHead = true;

    if (GetWasPostponed())
    {
        CHID::SetInstanceIndex(lastInstanceIndex);
        return;
    }

    CPad *pPad = GetPadFromPlayer();

    GetPlayerWanted()->Update();

    PruneReferences();

    if (GetWeapon()->GetWeaponType() == WEAPONTYPE_MINIGUN)
    {
        CWeaponInfo *pWeaponInfo = CWeaponInfo::GetWeaponInfo(WEAPONTYPE_MINIGUN, WEAPONSKILL_STD);
        CAnimBlendAssociation *pAnim;
        if (GetPedIntelligence()->GetTaskUseGun() &&
            (pAnim = GetPedIntelligence()->GetTaskUseGun()->GetAnim()) != NULL &&
            pAnim->GetCurrentTime() - pAnim->GetTimeStep() < pWeaponInfo->m_animLoopEnd)
        {
            // spin the barrel up while the firing anim plays
            if (GetPlayerData()->m_fGunSpinSpeed < CHAINGUN_SPIN_MAXSPEED)
            {
                GetPlayerData()->m_fGunSpinSpeed += CTimer::GetTimeStep() * CHAINGUN_SPINUP_RATE;
                if (GetPlayerData()->m_fGunSpinSpeed > CHAINGUN_SPIN_MAXSPEED)
                    GetPlayerData()->m_fGunSpinSpeed = CHAINGUN_SPIN_MAXSPEED;
            }

            if (pPad->GetWeapon(this, true) && GetWeapon()->m_nAmmoTotal > 0 &&
                pAnim->GetCurrentTime() >= pWeaponInfo->m_animLoopStart)
            {
                // the minigun firing loop
                m_PedWeaponAudioEntity.AddAudioEvent(AUDIO_EVENT_WEAPON_FIRE_MINIGUN_AMMO);
            }
            else
            {
                // the minigun spinning without firing
                m_PedWeaponAudioEntity.AddAudioEvent(AUDIO_EVENT_WEAPON_FIRE_MINIGUN_NO_AMMO);
            }
        }
        else if (GetPlayerData()->m_fGunSpinSpeed > 0.0f)
        {
            // and down again once it stops
            GetPlayerData()->m_fGunSpinSpeed += CTimer::GetTimeStep() * -CHAINGUN_SPINDOWN_RATE;
            if (GetPlayerData()->m_fGunSpinSpeed < 0.0f)
                GetPlayerData()->m_fGunSpinSpeed = 0.0f;
        }
    }

    if (GetWeaponLockOnTarget())
    {
        Clear3rdPersonMouseTarget();

        CVector vecDrawTargetPos(0.0f, 0.0f, 0.0f);
        float targetHealth = 1.0f;
        if (GetWeaponLockOnTarget()->GetIsTypePed())
        {
            CWeaponInfo *pWeaponInfo = CWeaponInfo::GetWeaponInfo(GetWeapon()->GetWeaponType(), GetWeaponSkill());
            CPed *pTargetPed = (CPed *)GetWeaponLockOnTarget();

            targetHealth = pTargetPed->m_nHealth / pTargetPed->m_nMaxHealth;
            float fTargetHeadRange = pWeaponInfo->GetTargetHeadRange();

            if ((pTargetPed->IsAlive() &&
                 CWeaponInfo::GetWeaponInfo(GetWeapon()->GetWeaponType(), WEAPONSKILL_STD)->GetWeaponFireType() ==
                     FIRETYPE_INSTANT_HIT &&
                 (pTargetPed->GetPosition() - GetPosition()).MagnitudeSqr() < fTargetHeadRange * fTargetHeadRange) ||
                bSwipeTargetHeads)
            {
                GetPlayerData()->m_nTargetBone = BONETAG_HEAD;
                GetPlayerData()->m_vecTargetBoneOffset.x = 0.05f;
            }
            else
            {
                GetPlayerData()->m_nTargetBone = BONETAG_SPINE1;  // the upper torso
                GetPlayerData()->m_vecTargetBoneOffset.x = 0.2f;
            }

            vecDrawTargetPos = GetPlayerData()->m_vecTargetBoneOffset;
            pTargetPed->GetTransformedBonePosition(vecDrawTargetPos, GetPlayerData()->m_nTargetBone, false);

            if (targetHealth > 0.0f && !pTargetPed->m_nPedFlags.bInVehicle &&
                pTargetPed->GetMoveState() != PEDMOVE_STILL)
                vecDrawTargetPos += pTargetPed->m_vecMoveSpeed * CTimer::GetTimeStep();
            else if (pTargetPed->m_nPedFlags.bInVehicle && pTargetPed->m_pMyVehicle)
                vecDrawTargetPos +=
                    (pTargetPed->m_pMyVehicle->m_vecMoveSpeed + pTargetPed->m_pMyVehicle->m_vecTurnSpeed) *
                    CTimer::GetTimeStep();
        }
        else if (GetWeaponLockOnTarget()->GetIsTypeVehicle())
        {
            CVehicle *pTargetVehicle = (CVehicle *)GetWeaponLockOnTarget();
            targetHealth = pTargetVehicle->m_nHealth / 1000.0f;
            if (pTargetVehicle == CVehicle::GetTappedGasTankVehicle())
                vecDrawTargetPos = pTargetVehicle->GetGasTankPosition();
            else
                vecDrawTargetPos =
                    pTargetVehicle->GetPosition() +
                    (pTargetVehicle->m_vecMoveSpeed + pTargetVehicle->m_vecTurnSpeed) * CTimer::GetTimeStep();
        }
        else if (GetWeaponLockOnTarget()->GetIsTypeObject())
        {
            CObject *pTargetObj = (CObject *)GetWeaponLockOnTarget();
            targetHealth = pTargetObj->m_fHealth / 1000.0f;
            vecDrawTargetPos = pTargetObj->GetPosition() + pTargetObj->m_vecMoveSpeed * CTimer::GetTimeStep();
        }
        else
        {
            vecDrawTargetPos = GetWeaponLockOnTarget()->GetPosition();
        }

        uint8 Red, Green, Blue;
        if (targetHealth > 0.0f)
        {
            targetHealth = CMaths::Min(targetHealth, 1.0f);
            Red = targetHealth * 0.0f + (1.0f - targetHealth) * 255.0f;
            Green = targetHealth * 255.0f + (1.0f - targetHealth) * 0.0f;
            Blue = targetHealth * 0.0f + (1.0f - targetHealth) * 0.0f;
        }
        else
        {
            Red = 0;
            Green = 0;
            Blue = 0;
        }

        const float dist = (vecDrawTargetPos - GetPosition()).Magnitude() / -50.0f + 1.0f;

        CWeaponEffects::MarkTarget(GetPedType(), vecDrawTargetPos, Red, Green, Blue, 255, dist, 0);
    }

    // The STILL label (SimplifyCFG drops a case that goes to the default and moves the last case into its slot) and
    // SPRINT before RUN give the original's case order, which sets the order of the copies' GOT entries in the
    // literal pool. The lines fit it: default's call 4 lines after the switch, RUN's 3 later, NONE's test 2 later.
    switch (GetMoveState())
    {
    case PEDMOVE_STILL:
    default:
        HandleSprintEnergy(false, 1.0f);
        break;
    case PEDMOVE_SPRINT:
        break;
    case PEDMOVE_RUN:
        HandleSprintEnergy(false, 0.3f);
        break;
    case PEDMOVE_NONE:
        if (m_nPedFlags.bInVehicle && m_pMyVehicle && m_pMyVehicle->GetVehicleType() != VEHICLE_TYPE_BMX)
            HandleSprintEnergy(false, 1.0f);
        break;
    }

    GetWeapon()->Update(this);

    if (GetPedState() == PED_DEAD)
    {
        ClearWeaponTarget();
        CHID::SetInstanceIndex(lastInstanceIndex);
        return;
    }
    if (GetPedState() == PED_DIE)
    {
        ClearWeaponTarget();
        CHID::SetInstanceIndex(lastInstanceIndex);
        return;
    }

    // One block from here to the end of vec2DMoveSpeed's if/else: the DWARF's scope for vec2DMoveSpeed (line 992)
    // starts at line 917's test and encloses WepType's and fCamHeading's
    {
        // `pPad &&` in each test, as the columns of lines 917 and 944 show
        if (pPad && pPad->WeaponJustDown(this, true, false) == true)
        {
            eWeaponType WepType = GetWeapon()->GetWeaponType();

            if ((TheCamera.Using1stPersonWeaponMode() != true || GetWeapon()->m_eState == WEAPONSTATE_OUT_OF_AMMO) &&
                !GetPedIntelligence()->GetTaskSwim())
            {
                if (WepType == WEAPONTYPE_SNIPERRIFLE)
                {
                    AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_FIRE_FAIL_SNIPERRIFFLE, 0.0f, 1.0f);
                }
                else if (WepType == WEAPONTYPE_ROCKETLAUNCHER || WepType == WEAPONTYPE_ROCKETLAUNCHER_HS)
                {
                    AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_FIRE_FAIL_ROCKET, 0.0f, 1.0f);
                }
            }
        }

        if (pPad && IsPedShootable() == true && GetPedState() != PED_ANSWER_MOBILE &&
            CWorld::Players[CWorld::FindPlayerSlotWithPedPointer(this)].pRemoteVehicle == NULL)
            ProcessWeaponSwitch(pPad);

        ProcessAnimGroups();

        if (pPad && TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_FOLLOWPED &&
            TheCamera.Cams[TheCamera.ActiveCam].DirectionWasLooking == LOOKING_BEHIND)
        {
            m_nLookTimer = 0;
            float fCamHeading = CMaths::ATan2(-TheCamera.Cams[TheCamera.ActiveCam].Front.x,
                                              TheCamera.Cams[TheCamera.ActiveCam].Front.y);
            fCamHeading = CGeneral::LimitRadianAngle(fCamHeading);

            float fAbsDiff = CMaths::Abs(fCamHeading - m_fCurrentHeading);

            if (GetPedState() == PED_ATTACK)
                ClearLookFlag();
            else if (fAbsDiff <= (PI / 6.0f) || fAbsDiff >= (PI * 11.0f / 6.0f))
                ClearLookFlag();
            else
            {
                if (fAbsDiff > (PI * 5.0f / 6.0f) && fAbsDiff < (PI * 7.0f / 6.0f))
                {
                    float fLimitAngle1 = CGeneral::LimitRadianAngle(m_fCurrentHeading - (PI * 5.0f / 6.0f));
                    float fLimitAngle2 = CGeneral::LimitRadianAngle(m_fCurrentHeading + (PI * 5.0f / 6.0f));

                    // An `||` (column 69 is the flag with no `!`), with the original's lines: the select is on the
                    // line after the Abs compare. As `!= && !` the block frequencies tied the ClearLookFlag layout.
                    if (m_fLookHeading == 999999.0f || m_nPedFlags.bIsDucking)
                        fCamHeading = fLimitAngle1;
                    else if (CMaths::Abs(fLimitAngle1 - m_fLookHeading) < CMaths::Abs(fLimitAngle2 - m_fLookHeading))
                        fCamHeading = fLimitAngle1;
                    else
                        fCamHeading = fLimitAngle2;
                }

                SetLookFlag(fCamHeading, true, false);
                SetLookTimer(CTimer::GetTimeElapsedInMilliseconds() * 5.0f);
            }
        }

        if (GetMoveState() == PEDMOVE_SPRINT && m_nPedFlags.bIsLooking)
        {
            ClearLookFlag();
            SetLookTimer(250);
        }

        CVector2D vec2DMoveSpeed = CVector2D::ConvertTo2D(m_vecMoveSpeed);
        if (vec2DMoveSpeed.Magnitude() < 0.1f)
        {
            if (GetPlayerData()->m_nStandStillTimer == 0)
                GetPlayerData()->m_nStandStillTimer = CTimer::GetTimeInMilliseconds() + 500;
            else if (CTimer::GetTimeInMilliseconds() > (UInt32)GetPlayerData()->m_nStandStillTimer)
                GetPlayerData()->m_bStoppedMoving = true;
        }
        else
        {
            GetPlayerData()->m_nStandStillTimer = 0;
            GetPlayerData()->m_bStoppedMoving = false;
        }
    }

    if (GetPlayerData()->m_bDontAllowWeaponChange && IsPlayer() == true)
    {
        if (!playerPad->GetTarget(false))
            GetPlayerData()->m_bDontAllowWeaponChange = false;
    }

    if (GetPedState() != PED_SNIPER_MODE && GetWeapon()->m_eState == WEAPONSTATE_FIRING)
        GetPlayerData()->m_LastTimeFiring = CTimer::GetTimeInMilliseconds();

    ProcessGroupBehaviour(pPad);

    if (m_nPedFlags.bInVehicle)
        CCarCtrl::RegisterVehicleOfInterest(m_pMyVehicle);

    if (!m_nFlags.bIsVisible)
        UpdateRpHAnim();

    if (m_nPedFlags.bInVehicle)
    {
        if (playerPad->DPadDownJustDown())
            GetPlayerData()->m_playersGangActive = false;
        else if (playerPad->DPadUpJustDown())
            GetPlayerData()->m_playersGangActive = true;
    }

    if (m_nPhysicalFlags.bIsInWater)
    {
        CVector pedPos = GetPosition();
        if (CWaterLevel::GetWaterLevel(pedPos.x, pedPos.y, pedPos.z + 1.5f, &GetPlayerData()->m_waterHeight, true,
                                       NULL) == true)
        {
            float playerHeightMin = pedPos.z + GetColModel().GetBoundBoxMin().z;
            float playerHeightMax = pedPos.z + GetColModel().GetBoundBoxMax().z;

            if (GetPlayerData()->m_waterHeight >= playerHeightMax)
                GetPlayerData()->m_waterCoverPerc = 100;
            else if (GetPlayerData()->m_waterHeight > playerHeightMin)
                GetPlayerData()->m_waterCoverPerc =
                    (GetPlayerData()->m_waterHeight - playerHeightMin) / (playerHeightMax - playerHeightMin) * 100.0f;
            else
                GetPlayerData()->m_waterCoverPerc = 0;
        }
        else
            m_nPhysicalFlags.bIsInWater = false;
    }
    else
        GetPlayerData()->m_waterCoverPerc = 0;

    if (EVERY_N_FRAMES(128) && FindPlayerVehicle(-1, false) == NULL &&
        CPedGroups::ms_groups[GetPlayerData()->m_PlayerGroup].m_followLeader)
    {
        Int32 NumMembers =
            CPedGroups::ms_groups[GetPlayerData()->m_PlayerGroup].GetGroupMembership()->CountMembersExcludingLeader();

        if (NumMembers > 0 &&
            CPedGroups::ms_groups[GetPlayerData()->m_PlayerGroup].FindDistanceToNearestMember(NULL) >
                GROUP_KEEP_UP_MIN_DIST &&
            CPedGroups::ms_groups[GetPlayerData()->m_PlayerGroup].FindDistanceToNearestMember(NULL) <
                GROUP_KEEP_UP_MAX_DIST &&
            CGame::currArea == AREA_MAIN_MAP)
        {
            if (NumMembers == 1)
                Say(CONTEXT_GLOBAL_ORDER_KEEP_UP_ONE, 0, 1.0f, false, false, false);
            else
                Say(CONTEXT_GLOBAL_ORDER_KEEP_UP_MANY, 0, 1.0f, false, false, false);

            for (Int32 M = 0; M < CPedGroupMembership::LEADER; M++)
            {
                CPed *pPed = CPedGroups::ms_groups[GetPlayerData()->m_PlayerGroup].GetGroupMembership()->GetMember(M);
                if (pPed && CGeneral::GetRandomNumberInRange(0.0f, 1.0f) < 0.5f)
                    pPed->Say(CONTEXT_GLOBAL_FOLLOW_REPLY, CGeneral::GetRandomNumberInRange(3000, 4500), 1.0f, false,
                              false, false);
            }
        }
    }

    if (IsHidden() && !CEntryExitManager::WeAreInInteriorTransition())
        Say(CONTEXT_GLOBAL_BREATHING, 0, 1.0f, false, false, false);

    if (FindPlayerPed(-1) && FindPlayerPed(-1)->GetPedIntelligence()->GetUsingParachute())
    {
        CHID::SetInstanceIndex(lastInstanceIndex);
        return;
    }

    if ((MobileSettings::IsLockOnMode() || CHID::GetInputType() == HID_INPUT_TYPE_JOYPAD) &&
        !CPad::WeaponUsesTargetingButton() && !TheCamera.Using1stPersonWeaponMode() && GetPedState() != PED_DRIVING &&
        !GetPedIntelligence()->GetTaskHold(false) && !GetPedIntelligence()->GetTaskSwim() &&
        !CRopes::IsPlayerControllingACrane() &&
        CWeaponInfo::GetWeaponInfo(GetWeapon()->GetWeaponType(), WEAPONSKILL_STD)->GetWeaponFireType() !=
            FIRETYPE_MELEE)
    {
        if (CTouchInterface::IsReleased(CTouchInterface::WIDGET_ATTACK, NULL, -1) == true)
        {
            GetPlayerData()->m_bFreeAiming = false;
            SetWeaponLockOnTarget(NULL);
            CWeaponEffects::ClearCrossHair(GetPedType());
        }
    }

    CHID::SetInstanceIndex(lastInstanceIndex);
}

bool CPlayerPed::IsHidden() const
{
    if (m_nPedFlags.bInVehicle)
        return false;
    return GetLightingTotal() <= 0.05f;
}

void CPlayerPed::ReApplyMoveAnims()
{
    AnimationId moveAnims[] = {ANIM_STD_WALK, ANIM_STD_RUN, ANIM_STD_RUNFAST, ANIM_STD_IDLE, ANIM_STD_STARTWALK};
    // declared ahead of the loop, as the DWARF has them (function scope, listed before i)
    CAnimBlendAssociation *pAnim;
    CAnimBlendStaticAssociation *pNeededAnim;

    // swap each move anim that is playing for the current motion group's version, carrying its blend over
    for (int32 i = 0; i < 5; i++)
    {
        pAnim = RpAnimBlendClumpGetAssociation((RpClump *)m_pRwObject, moveAnims[i]);
        if (pAnim)
        {
            pNeededAnim = CAnimManager::GetAnimAssociation(m_motionAnimGroup, moveAnims[i]);
            if (pAnim->GetAnimHashKey() != pNeededAnim->GetAnimHashKey())
            {
                CAnimBlendAssociation *pNewAnim =
                    CAnimManager::AddAnimation((RpClump *)m_pRwObject, m_motionAnimGroup, moveAnims[i]);
                pNewAnim->SetBlendDelta(pAnim->GetBlendDelta());
                pNewAnim->SetBlendAmount(pAnim->GetBlendAmount());
                pAnim->SetBlendDelta(-1000.0f);
                pAnim->SetFlag(ABA_FLAG_ISBLENDAUTOREMOVE);
            }
        }
    }
}

void CPlayerPed::SetRealMoveAnim()
{
    CAnimBlendAssociation *pWalk = RpAnimBlendClumpGetAssociation((RpClump *)m_pRwObject, ANIM_STD_WALK);
    CAnimBlendAssociation *pRun = RpAnimBlendClumpGetAssociation((RpClump *)m_pRwObject, ANIM_STD_RUN);
    CAnimBlendAssociation *pSprint = RpAnimBlendClumpGetAssociation((RpClump *)m_pRwObject, ANIM_STD_RUNFAST);
    CAnimBlendAssociation *pStartWalk = RpAnimBlendClumpGetAssociation((RpClump *)m_pRwObject, ANIM_STD_STARTWALK);
    CAnimBlendAssociation *pIdle = RpAnimBlendClumpGetAssociation((RpClump *)m_pRwObject, ANIM_STD_IDLE);
    CAnimBlendAssociation *pRunStop1 = RpAnimBlendClumpGetAssociation((RpClump *)m_pRwObject, ANIM_STD_RUNSTOP1);
    CAnimBlendAssociation *pRunStop2 = RpAnimBlendClumpGetAssociation((RpClump *)m_pRwObject, ANIM_STD_RUNSTOP2);
    CAnimBlendAssociation *pLeft = RpAnimBlendClumpGetAssociation((RpClump *)m_pRwObject, ANIM_STD_TURN_L);
    CAnimBlendAssociation *pRight = RpAnimBlendClumpGetAssociation((RpClump *)m_pRwObject, ANIM_STD_TURN_R);

    CAnimBlendAssociation *pIdleTired = RpAnimBlendClumpGetAssociation((RpClump *)m_pRwObject, ANIM_STD_IDLE_TIRED);

    if (m_nPedFlags.bResetWalkAnims)
    {
        if (pWalk)
            pWalk->SetCurrentTime(0.0f);
        if (pRun)
            pRun->SetCurrentTime(0.0f);
        if (pSprint)
            pSprint->SetCurrentTime(0.0f);
        m_nPedFlags.bResetWalkAnims = false;
    }

    if ((pRunStop1 && pRunStop1->IsFlagSet(ABA_FLAG_ISPLAYING)) ||
        (pRunStop2 && pRunStop2->IsFlagSet(ABA_FLAG_ISPLAYING)))
    {
        SetMoveState(PEDMOVE_RUN);
        if (pRunStop1 && !pRunStop1->IsFlagSet(ABA_FLAG_ISPLAYING) &&
            pRunStop1->GetCurrentTime() < pRunStop1->GetTotalTime())
            pRunStop1->SetFlag(ABA_FLAG_ISPLAYING);
    }
    else if ((pRunStop1 && pRunStop1->GetBlendDelta() >= 0.0f) || (pRunStop2 && pRunStop2->GetBlendDelta() >= 0.0f))
    {
        if (pRunStop1)
        {
            pRunStop1->SetFlag(ABA_FLAG_ISBLENDAUTOREMOVE);
            pRunStop1->SetBlendAmount(1.0f);
            pRunStop1->SetBlendDelta(-8.0f);
        }
        else
        {
            pRunStop2->SetFlag(ABA_FLAG_ISBLENDAUTOREMOVE);
            pRunStop2->SetBlendAmount(1.0f);
            pRunStop2->SetBlendDelta(-8.0f);
        }
        RestoreHeadingRate();

        if (pIdle == NULL)
            pIdle = CAnimManager::BlendAnimation((RpClump *)m_pRwObject, m_motionAnimGroup, ANIM_STD_IDLE, 8.0f);
        pIdle->SetBlendAmount(0.0f);
        pIdle->SetBlendDelta(8.0f);
    }
    else if (GetPlayerData()->m_moveBlendRatio == 0.0f && pSprint == NULL)
    {
        if (GetPadFromPlayer()->GetForceCameraBehindPlayer() && GetPadFromPlayer()->AimWeaponLeftRight(NULL, NULL) &&
            TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_FOLLOWPED)
        {
            // a never-written function-scope static: the DWARF lists it ahead of the parameters, with no location
            static float PLAYER_TURN_ON_SPOT_ANIM_SPEED_MULT = 1.0f / 128.0f;
            if (GetPadFromPlayer()->AimWeaponLeftRight(NULL, NULL) < 0.0f)
            {
                // The amount test is `&&`'s first operand: the delta compare is the `< 0.0f` one's, so it is free to
                // speculate, SimplifyCFG folds it in front as an `and` and CodeGenPrepare splits it back (#1042).
                if (pLeft == NULL || pLeft->GetBlendDelta() < 0.0f ||
                    (pLeft->GetBlendAmount() < 1.0f && pLeft->GetBlendDelta() <= 0.0f))
                    pLeft = CAnimManager::BlendAnimation((RpClump *)m_pRwObject, ANIM_STD_PED, ANIM_STD_TURN_L, 16.0f);
                pLeft->SetSpeed(fabsf(GetPadFromPlayer()->AimWeaponLeftRight(NULL, NULL)) *
                                PLAYER_TURN_ON_SPOT_ANIM_SPEED_MULT);
            }
            else
            {
                if (pRight == NULL || pRight->GetBlendDelta() < 0.0f ||
                    (pRight->GetBlendAmount() < 1.0f && pRight->GetBlendDelta() <= 0.0f))
                    pRight = CAnimManager::BlendAnimation((RpClump *)m_pRwObject, ANIM_STD_PED, ANIM_STD_TURN_R, 16.0f);
                pRight->SetSpeed(fabsf(GetPadFromPlayer()->AimWeaponLeftRight(NULL, NULL)) *
                                 PLAYER_TURN_ON_SPOT_ANIM_SPEED_MULT);
            }

            if (pIdle && pIdle->GetBlendAmount() <= 0.01f)
                delete pIdle;
        }
        else if (pIdle == NULL)
            CAnimManager::BlendAnimation((RpClump *)m_pRwObject, m_motionAnimGroup, ANIM_STD_IDLE, 4.0f);

        if (GetPlayerData()->m_fSprintEnergy < 0.0f && !GetPedIntelligence()->GetTaskFighting() &&
            !GetPedIntelligence()->GetTaskUseGun() && !GetPedIntelligence()->GetTaskDuck(true) &&
            !GetPedIntelligence()->GetTaskThrow() && !GetPedIntelligence()->GetTaskJetPack() &&
            !CWorld::TestSphereAgainstWorld(GetPosition(), 0.5f, NULL, true, false, false, false, false, false))
        {
            if (pIdleTired == NULL)
            {
                if (CClothes::GetDefaultPlayerMotionGroup() == ANIM_PLAYER_FAT_PED)
                    pIdleTired = CAnimManager::BlendAnimation((RpClump *)m_pRwObject, ANIM_PLAYER_FAT_TIRED_PED,
                                                              ANIM_STD_IDLE_TIRED, 4.0f);
                else
                    pIdleTired =
                        CAnimManager::BlendAnimation((RpClump *)m_pRwObject, ANIM_STD_PED, ANIM_STD_IDLE_TIRED, 4.0f);
                pIdleTired->SetFlag(ABA_FLAG_ISPLAYING);
            }
        }
        else if (pIdleTired && pIdleTired->GetBlendAmount() > 0.0f && pIdleTired->GetBlendDelta() >= 0.0f)
        {
            pIdleTired->ClearFlag(ABA_FLAG_ISPLAYING);
            pIdleTired->SetBlendDelta(-2.0f);
        }

        SetMoveState(PEDMOVE_STILL);
    }
    else
    {
        if (pIdle)
        {
            if (!pStartWalk)
            {
                pStartWalk = CAnimManager::AddAnimation((RpClump *)m_pRwObject, m_motionAnimGroup, ANIM_STD_STARTWALK);
            }
            else
            {
                pStartWalk->SetBlendAmount(1.0f);
                pStartWalk->SetBlendDelta(0.0f);
            }
            if (pWalk)
                pWalk->SetCurrentTime(0.0f);
            if (pRun)
                pRun->SetCurrentTime(0.0f);
            delete pIdle;
            if (pIdleTired)
                pIdleTired->SetBlendDelta(-4.0f);
            if (pSprint)
            {
                delete pSprint;
                pSprint = NULL;
            }
            SetMoveState(PEDMOVE_WALK);
        }

        if (pRunStop1)
        {
            delete pRunStop1;
            RestoreHeadingRate();
        }
        if (pRunStop2)
        {
            delete pRunStop2;
            RestoreHeadingRate();
        }
        if (pLeft)
            delete pLeft;
        if (pRight)
            delete pRight;

        if (pWalk == NULL)
        {
            pWalk = CAnimManager::AddAnimation((RpClump *)m_pRwObject, m_motionAnimGroup, ANIM_STD_WALK);
            pWalk->SetBlendAmount(0.0f);
        }
        if (pRun == NULL)
        {
            pRun = CAnimManager::AddAnimation((RpClump *)m_pRwObject, m_motionAnimGroup, ANIM_STD_RUN);
            pRun->SetBlendAmount(0.0f);
        }

        if (pStartWalk && (!pStartWalk->IsFlagSet(ABA_FLAG_ISPLAYING) ||
                           pStartWalk->GetCurrentTime() + pStartWalk->GetTimeStep() >= pStartWalk->GetTotalTime()))
        {
            delete pStartWalk;
            pWalk->SetFlag(ABA_FLAG_ISPLAYING);
            pRun->SetFlag(ABA_FLAG_ISPLAYING);
            pStartWalk = NULL;
        }

        if (GetMoveState() == PEDMOVE_SPRINT)
        {
            if (pStartWalk)
                SetMoveState(PEDMOVE_STILL);
        }

        if (pSprint && (GetMoveState() != PEDMOVE_SPRINT || GetPlayerData()->m_moveBlendRatio < 0.4f))
        {
            if (pSprint->GetBlendAmount() == 0.0f)
            {
                pSprint->SetBlendDelta(-1000.0f);
                pSprint->SetFlag(ABA_FLAG_ISBLENDAUTOREMOVE);
            }
            else if (pSprint->GetBlendDelta() < 0.0f && pSprint->GetBlendAmount() < 0.8f)
            {
                if (GetPlayerData()->m_moveBlendRatio < 1.0f)
                {
                    pSprint->SetBlendDelta(-8.0f);
                    pRun->SetBlendDelta(8.0f);
                }
            }
            else if (GetPlayerData()->m_moveBlendRatio < 0.4f)
            {
                if (pSprint->GetCurrentTime() / pSprint->GetTotalTime() < 0.5f)
                {
                    pRunStop1 = CAnimManager::AddAnimation((RpClump *)m_pRwObject, ANIM_STD_PED, ANIM_STD_RUNSTOP1);
                    pRunStop1->SetBlendAmount(1.0f);
                    pRunStop1->SetDeleteCallback(RestoreHeadingRateCB, this);
                }
                else
                {
                    pRunStop2 = CAnimManager::AddAnimation((RpClump *)m_pRwObject, ANIM_STD_PED, ANIM_STD_RUNSTOP2);
                    pRunStop2->SetBlendAmount(1.0f);
                    pRunStop2->SetDeleteCallback(RestoreHeadingRateCB, this);
                }
                SetHeadingRate(0.0f);
                pSprint->SetFlag(ABA_FLAG_ISBLENDAUTOREMOVE);
                pSprint->SetBlendDelta(-1000.0f);
                pWalk->ClearFlag(ABA_FLAG_ISPLAYING);
                pRun->ClearFlag(ABA_FLAG_ISPLAYING);
                pWalk->SetBlendAmount(0.0f);
                pRun->SetBlendAmount(0.0f);
                pWalk->SetBlendDelta(0.0f);
                pRun->SetBlendDelta(0.0f);
            }
            else if (pSprint->GetBlendDelta() >= 0.0f)
            {
                pSprint->SetFlag(ABA_FLAG_ISBLENDAUTOREMOVE);
                pSprint->SetBlendDelta(-1.0f);
                pRun->SetBlendDelta(1.0f);
            }

            if (GetPlayerData()->m_moveBlendRatio > 1.0f)
                SetMoveState(PEDMOVE_RUN);
            else
                SetMoveState(PEDMOVE_WALK);
        }
        else if (pStartWalk)
        {
            pWalk->ClearFlag(ABA_FLAG_ISPLAYING);
            pRun->ClearFlag(ABA_FLAG_ISPLAYING);
            pWalk->SetBlendAmount(0.0f);
            pRun->SetBlendAmount(0.0f);
        }
        else if (GetMoveState() == PEDMOVE_SPRINT)
        {
            if (!pSprint)
            {
                if (pRun->GetBlendAmount() < 1.0f)
                {
                    if (pWalk->GetBlendAmount() == 0.0f && pRun->GetBlendAmount() == 0.0f)
                        pWalk->SetBlendAmount(1.0f);

                    if (pRun->GetBlendDelta() <= 0.0f)
                        pRun =
                            CAnimManager::BlendAnimation((RpClump *)m_pRwObject, m_motionAnimGroup, ANIM_STD_RUN, 4.0f);

                    GetPlayerData()->m_moveBlendRatio = 1.0f + pRun->GetBlendDelta();
                }
                else
                {
                    pSprint =
                        CAnimManager::BlendAnimation((RpClump *)m_pRwObject, m_motionAnimGroup, ANIM_STD_RUNFAST, 2.0f);
                }
            }
            else if (pSprint->GetBlendDelta() < 0.0f)
            {
                pSprint->SetBlendDelta(2.0f);
                pRun->SetBlendDelta(-2.0f);
            }

            if (pSprint)
                CStats::UpdateStatsWhenSprinting();
        }
        else if (GetPlayerData()->m_moveBlendRatio < 1.0f)
        {
            pWalk->SetBlendAmount(1.0f);
            pRun->SetBlendAmount(0.0f);
            pWalk->SetBlendDelta(0.0f);
            pRun->SetBlendDelta(0.0f);
            SetMoveState(PEDMOVE_WALK);
        }
        else if (GetPlayerData()->m_moveBlendRatio < 2.0f)
        {
            pWalk->SetBlendAmount(2.0f - GetPlayerData()->m_moveBlendRatio);
            pRun->SetBlendAmount(GetPlayerData()->m_moveBlendRatio - 1.0f);
            pWalk->SetBlendDelta(0.0f);
            pRun->SetBlendDelta(0.0f);
            SetMoveState(PEDMOVE_RUN);
        }
        else
        {
            pWalk->SetBlendAmount(0.0f);
            pRun->SetBlendAmount(1.0f);
            pWalk->SetBlendDelta(0.0f);
            pRun->SetBlendDelta(0.0f);
            SetMoveState(PEDMOVE_RUN);
            CStats::UpdateStatsWhenRunning();
        }
    }

    if (GetPlayerData()->m_bAdrenaline)
    {
        if (CTimer::GetTimeInMilliseconds() > GetPlayerData()->m_AdrenalineEndTime &&
            !CCheat::IsCheatActive(CCheat::ADRENALINE_CHEAT))
        {
            GetPlayerData()->m_bAdrenaline = false;
            CTimer::ms_fTimeScale = 1.0f;
            if (pStartWalk)
                pStartWalk->SetSpeed(1.0f);
            if (pWalk)
                pWalk->SetSpeed(1.0f);
            if (pRun)
                pRun->SetSpeed(1.0f);
            if (pSprint)
                pSprint->SetSpeed(1.0f);
        }
        else
        {
            CTimer::ms_fTimeScale = 1.0f / 3.0f;
            if (pStartWalk)
                pStartWalk->SetSpeed(2.0f);
            if (pWalk)
                pWalk->SetSpeed(2.0f);
            if (pRun)
                pRun->SetSpeed(2.0f);
            if (pSprint)
                pSprint->SetSpeed(2.0f);
        }
    }

    if (pSprint)
    {
        if (TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_FIXED)
            pSprint->SetSpeed(0.7f);
        else
            pSprint->SetSpeed(CMaths::Max(1.0f, GetButtonSprintResults(SPRINT_ON_FOOT)));
    }
}

bool CPlayerPed::DoesPlayerWantNewWeapon(eWeaponType newWeapon, bool bInCar)
{
    CPad *pPad = GetPadFromPlayer();
    int32 slot = CWeaponInfo::GetWeaponInfo(newWeapon, WEAPONSKILL_STD)->m_nWeaponSlot;
    eWeaponType playersWeapon = m_WeaponSlots[slot].m_eWeaponType;

    if (playersWeapon == newWeapon || playersWeapon == WEAPONTYPE_UNARMED)
        return true;
    if (bInCar)
        return false;

    // tests the flag twice, the second time negated (lines 1754-1756, an && on each); dead as written
    if (GetPedIntelligence()->GetTaskJetPack() && slot == m_nCurrentWeapon &&
        CWeaponInfo::GetWeaponInfo(playersWeapon, GetWeaponSkill(playersWeapon))->m_nFlags & WEAPONINFO_AIMWITHARM &&
        !(CWeaponInfo::GetWeaponInfo(playersWeapon, GetWeaponSkill(playersWeapon))->m_nFlags & WEAPONINFO_AIMWITHARM))
        return false;

    if ((GetPedState() == PED_AIMGUN || GetPedState() == PED_ATTACK) && slot == m_nCurrentWeapon)
        return false;

    return true;
}

int nTestPlayerWeaponAccuracy = 95;
float fTestPlayerWeaponReAimRate = 0.94f;

void CPlayerPed::ProcessPlayerWeapon(CPad *pPad)
{
}

void CPlayerPed::ProcessWeaponSwitch(CPad *pPad)
{
    if (!CDarkel::FrenzyOnGoing() && m_pAttachToEntity == NULL)
    {
#ifdef SAMP_BUILD
        if (!GetPlayerData()->m_bInVehicleDontAllowWeaponChange &&
            !GetPedIntelligence()->GetTaskJetPack())
#else
        if (GetWeaponLockOnTarget() == NULL && !GetPlayerData()->m_bFreeAiming &&
            !GetPlayerData()->m_bDontAllowWeaponChange && !GetPlayerData()->m_bInVehicleDontAllowWeaponChange &&
            !GetPedIntelligence()->GetTaskJetPack())
#endif
        {
            if (pPad->CycleWeaponRightJustDown() == true)
            {
                if (TheCamera.PlayerWeaponMode.Mode != CCam::MODE_SNIPER &&
                    TheCamera.PlayerWeaponMode.Mode != CCam::MODE_ROCKETLAUNCHER &&
                    TheCamera.PlayerWeaponMode.Mode != CCam::MODE_M16_1STPERSON &&
                    TheCamera.PlayerWeaponMode.Mode != CCam::MODE_SNIPER_RUNABOUT &&
                    TheCamera.PlayerWeaponMode.Mode != CCam::MODE_ROCKETLAUNCHER_RUNABOUT &&
                    TheCamera.PlayerWeaponMode.Mode != CCam::MODE_M16_1STPERSON_RUNABOUT &&
                    TheCamera.PlayerWeaponMode.Mode != CCam::MODE_CAMERA &&
                    TheCamera.PlayerWeaponMode.Mode != CCam::MODE_ROCKETLAUNCHER_HS &&
                    TheCamera.PlayerWeaponMode.Mode != CCam::MODE_ROCKETLAUNCHER_RUNABOUT_HS)
                {
                    GetPlayerData()->m_nChosenWeapon = m_nCurrentWeapon + 1;
                    while (true)
                    {
                        Int16 camMode = TheCamera.Cams[TheCamera.ActiveCam].Mode;
                        if (camMode == CCam::MODE_TWOPLAYER || camMode == CCam::MODE_TWOPLAYER_IN_CAR_AND_SHOOTING ||
                            camMode == CCam::MODE_TWOPLAYER_SEPARATE_CARS ||
                            camMode == CCam::MODE_TWOPLAYER_SEPARATE_CARS_TOPDOWN)
                        {
                            eWeaponType wpType = m_WeaponSlots[GetPlayerData()->m_nChosenWeapon].m_eWeaponType;
                            if (wpType == WEAPONTYPE_COUNTRYRIFLE || wpType == WEAPONTYPE_SNIPERRIFLE)
                            {
                                GetPlayerData()->m_nChosenWeapon++;
                                wpType = m_WeaponSlots[GetPlayerData()->m_nChosenWeapon].m_eWeaponType;
                            }
                            if (wpType == WEAPONTYPE_ROCKET || wpType == WEAPONTYPE_ROCKET_HS ||
                                wpType == WEAPONTYPE_ROCKETLAUNCHER || wpType == WEAPONTYPE_ROCKETLAUNCHER_HS)
                                GetPlayerData()->m_nChosenWeapon++;
                        }

                        // past the last slot: back to the fists
                        if (GetPlayerData()->m_nChosenWeapon > WEAPONSLOP_TYPE_DETONATOR)
                        {
                            GetPlayerData()->m_nChosenWeapon = WEAPONSLOT_TYPE_UNARMED;
                            break;
                        }

                        if (m_WeaponSlots[GetPlayerData()->m_nChosenWeapon].m_eWeaponType != WEAPONTYPE_UNARMED &&
                            m_WeaponSlots[GetPlayerData()->m_nChosenWeapon].HasWeaponAmmoToBeUsed() == true &&
                            (CGameLogic::IsCoopGameGoingOn() != true ||
                             m_WeaponSlots[GetPlayerData()->m_nChosenWeapon].CanBeUsedFor2Player()))
                            break;

                        GetPlayerData()->m_nChosenWeapon++;
                    }
                    FindPlayerPed(-1)->ClearWeaponTarget();
                    FindPlayerPed(-1)->GetPlayerData()->m_bFreeAiming = false;
#ifdef SAMP_BUILD
                    GetPlayerData()->m_bDontAllowWeaponChange = false;
#endif
                }
            }
            else if (pPad->CycleWeaponLeftJustDown() == true)
            {
                if (TheCamera.PlayerWeaponMode.Mode != CCam::MODE_SNIPER &&
                    TheCamera.PlayerWeaponMode.Mode != CCam::MODE_ROCKETLAUNCHER &&
                    TheCamera.PlayerWeaponMode.Mode != CCam::MODE_M16_1STPERSON &&
                    TheCamera.PlayerWeaponMode.Mode != CCam::MODE_CAMERA &&
                    TheCamera.PlayerWeaponMode.Mode != CCam::MODE_ROCKETLAUNCHER_HS)
                {
                    GetPlayerData()->m_nChosenWeapon = m_nCurrentWeapon - 1;
                    while (true)
                    {
                        Int16 camMode = TheCamera.Cams[TheCamera.ActiveCam].Mode;
                        if (camMode == CCam::MODE_TWOPLAYER || camMode == CCam::MODE_TWOPLAYER_IN_CAR_AND_SHOOTING ||
                            camMode == CCam::MODE_TWOPLAYER_SEPARATE_CARS ||
                            camMode == CCam::MODE_TWOPLAYER_SEPARATE_CARS_TOPDOWN)
                        {
                            eWeaponType wpType = m_WeaponSlots[GetPlayerData()->m_nChosenWeapon].m_eWeaponType;
                            if (wpType == WEAPONTYPE_COUNTRYRIFLE || wpType == WEAPONTYPE_SNIPERRIFLE)
                            {
                                GetPlayerData()->m_nChosenWeapon++;
                                wpType = m_WeaponSlots[GetPlayerData()->m_nChosenWeapon].m_eWeaponType;
                            }
                            if (wpType == WEAPONTYPE_ROCKET || wpType == WEAPONTYPE_ROCKET_HS ||
                                wpType == WEAPONTYPE_ROCKETLAUNCHER || wpType == WEAPONTYPE_ROCKETLAUNCHER_HS)
                                GetPlayerData()->m_nChosenWeapon--;
                        }

                        if (GetPlayerData()->m_nChosenWeapon < WEAPONSLOT_TYPE_UNARMED)
                            GetPlayerData()->m_nChosenWeapon = WEAPONSLOP_TYPE_DETONATOR;

                        if (GetPlayerData()->m_nChosenWeapon == WEAPONSLOT_TYPE_UNARMED)
                            break;

                        if (m_WeaponSlots[GetPlayerData()->m_nChosenWeapon].m_eWeaponType != WEAPONTYPE_UNARMED &&
                            m_WeaponSlots[GetPlayerData()->m_nChosenWeapon].HasWeaponAmmoToBeUsed() == true &&
                            (CGameLogic::IsCoopGameGoingOn() != true ||
                             m_WeaponSlots[GetPlayerData()->m_nChosenWeapon].CanBeUsedFor2Player()))
                            break;

                        GetPlayerData()->m_nChosenWeapon--;
                    }
                    FindPlayerPed(-1)->ClearWeaponTarget();
                    FindPlayerPed(-1)->GetPlayerData()->m_bFreeAiming = false;
#ifdef SAMP_BUILD
                    GetPlayerData()->m_bDontAllowWeaponChange = false;
#endif
                }
            }
        }

        if (CWeaponInfo::GetWeaponInfo(GetWeapon()->GetWeaponType(), WEAPONSKILL_STD)->GetWeaponFireType() !=
                FIRETYPE_MELEE &&
            GetWeapon()->m_nAmmoTotal <= 0 &&
            !(pPad->GetWeapon(this, true) && GetWeapon()->GetWeaponType() == WEAPONTYPE_MINIGUN))
        {
            if (TheCamera.PlayerWeaponMode.Mode == CCam::MODE_SNIPER ||
                TheCamera.PlayerWeaponMode.Mode == CCam::MODE_ROCKETLAUNCHER ||
                TheCamera.PlayerWeaponMode.Mode == CCam::MODE_M16_1STPERSON ||
                TheCamera.PlayerWeaponMode.Mode == CCam::MODE_ROCKETLAUNCHER_HS)
                return;

            // out of ammo: pick another weapon, the slots below tried first
            if (GetWeapon()->GetWeaponType() == WEAPONTYPE_DETONATOR &&
                m_WeaponSlots[WEAPONSLOT_TYPE_THROWN].m_eWeaponType == WEAPONTYPE_REMOTE_SATCHEL_CHARGE)
            {
                GetPlayerData()->m_nChosenWeapon = WEAPONSLOT_TYPE_MELEE;
            }
            else if (GetPedIntelligence()->GetTaskJetPack())
            {
                if (m_WeaponSlots[WEAPONSLOT_TYPE_HANDGUN].m_eWeaponType != WEAPONTYPE_UNARMED &&
                    m_WeaponSlots[WEAPONSLOT_TYPE_HANDGUN].m_nAmmoTotal > 0)
                    GetPlayerData()->m_nChosenWeapon = WEAPONSLOT_TYPE_HANDGUN;
                else
                    return;
            }
            else if (m_WeaponSlots[WEAPONSLOT_TYPE_RIFLE].m_eWeaponType != WEAPONTYPE_UNARMED)
            {
                GetPlayerData()->m_nChosenWeapon = WEAPONSLOT_TYPE_RIFLE;
            }
            else if (m_WeaponSlots[WEAPONSLOT_TYPE_SMG].m_eWeaponType != WEAPONTYPE_UNARMED)
            {
                GetPlayerData()->m_nChosenWeapon = WEAPONSLOT_TYPE_SMG;
            }
            else if (m_WeaponSlots[WEAPONSLOT_TYPE_SHOTGUN].m_eWeaponType != WEAPONTYPE_UNARMED)
            {
                GetPlayerData()->m_nChosenWeapon = WEAPONSLOT_TYPE_SHOTGUN;
            }
            else
            {
                GetPlayerData()->m_nChosenWeapon = m_nCurrentWeapon - 1;
            }

            while (true)
            {
                if (GetPlayerData()->m_nChosenWeapon < 0)
                {
                    GetPlayerData()->m_nChosenWeapon = 0;
                    break;
                }
                // original bug: a bat never sits in the rifle slot, and the test below compares the slot with weapon
                // types (always true, slots stop at 12); both presumably meant to skip melee and thrown weapons
                if (GetPlayerData()->m_nChosenWeapon == WEAPONSLOT_TYPE_RIFLE &&
                    m_WeaponSlots[GetPlayerData()->m_nChosenWeapon].m_eWeaponType == WEAPONTYPE_BASEBALLBAT)
                    break;
                if (m_WeaponSlots[GetPlayerData()->m_nChosenWeapon].m_nAmmoTotal > 0 &&
                    (GetPlayerData()->m_nChosenWeapon < WEAPONTYPE_GRENADE ||
                     GetPlayerData()->m_nChosenWeapon > WEAPONTYPE_MOLOTOV))
                    break;
                GetPlayerData()->m_nChosenWeapon--;
            }
        }
    }

    if (GetPlayerData()->m_nChosenWeapon != m_nCurrentWeapon &&
        (GetPedIntelligence()->GetTaskUseGun() == NULL || !GetPedIntelligence()->GetTaskUseGun()->GetIsReloading()))
    {
        RemoveWeaponAnims(m_nCurrentWeapon, -1000.0f);
        MakeChangesForNewWeapon(GetPlayerData()->m_nChosenWeapon);
    }
}

void CPlayerPed::PickWeaponAllowedFor2Player()
{
    if (!m_WeaponSlots[GetPlayerData()->m_nChosenWeapon].CanBeUsedFor2Player())
        GetPlayerData()->m_nChosenWeapon = 0;
}

void CPlayerPed::UpdateCameraWeaponModes(CPad *pPad)
{
    switch (GetWeapon()->GetWeaponType())
    {
    case WEAPONTYPE_ROCKETLAUNCHER:
        TheCamera.SetNewPlayerWeaponMode(CCam::MODE_ROCKETLAUNCHER, 0, 0);
        break;
    case WEAPONTYPE_ROCKETLAUNCHER_HS:
        TheCamera.SetNewPlayerWeaponMode(CCam::MODE_ROCKETLAUNCHER_HS, 0, 0);
        break;
    case WEAPONTYPE_SNIPERRIFLE:
        TheCamera.SetNewPlayerWeaponMode(CCam::MODE_SNIPER, 0, 0);
        break;
    case WEAPONTYPE_M4:
        TheCamera.SetNewPlayerWeaponMode(CCam::MODE_M16_1STPERSON, 0, 0);
        break;
    case WEAPONTYPE_CAMERA:
        TheCamera.SetNewPlayerWeaponMode(CCam::MODE_CAMERA, 0, 0);
        break;
    default:
        TheCamera.ClearPlayerWeaponMode();
        break;
    }
}

void CPlayerPed::MakeChangesForNewWeapon(int weaponSlot)
{
    if (weaponSlot != -1)
        MakeChangesForNewWeapon(m_WeaponSlots[weaponSlot].m_eWeaponType);
}

void CPlayerPed::MakeChangesForNewWeapon(eWeaponType NewWeaponType)
{
    CWeapon *pCurrWeapon = GetWeapon();
    pCurrWeapon->StopWeaponEffect();

#ifdef SAMP_BUILD
    // Abort any active melee fight task so switching Katana/Knife -> Gun mid-swing never blocks gun aiming.
    if (GetPedIntelligence())
    {
        if (CTask *pFight = GetPedIntelligence()->GetTaskFighting())
            pFight->MakeAbortable(this, CTask::ABORT_PRIORITY_IMMEDIATE, NULL);
    }
#endif

    if (GetPedState() == PED_SNIPER_MODE)
        TheCamera.ClearPlayerWeaponMode();

    SetCurrentWeapon(NewWeaponType);
    GetPlayerData()->m_nChosenWeapon = m_nCurrentWeapon;
    GetPlayerData()->m_fAttackButtonCounter = 0.0f;

    CWeaponInfo *pWeaponInfo = CWeaponInfo::GetWeaponInfo(GetWeapon()->GetWeaponType(), GetWeaponSkill());
    GetWeapon()->m_nAmmoInClip = MIN(GetWeapon()->m_nAmmoTotal, (int32)pWeaponInfo->m_nAmmo);

    if (!pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_CANAIM))
        ClearWeaponTarget();

    if (!(pWeaponInfo->m_nFlags & WEAPONINFO_ONLYFREEAIM))
        GetPlayerData()->m_bFreeAiming = false;

    CAnimBlendAssociation *pAnim = RpAnimBlendClumpGetAssociation((RpClump *)m_pRwObject, ANIM_WEAPON_ATTACK);
    if (pAnim)
    {
        pAnim->SetFlag(ABA_FLAG_ISPLAYING);
        pAnim->SetFlag(ABA_FLAG_ISFINISHAUTOREMOVE);
    }

    TheCamera.ClearPlayerWeaponMode();
}

void CPlayerPed::ClearWeaponTarget()
{
    if (GetPedType() == PEDTYPE_PLAYER1 || GetPedType() == PEDTYPE_PLAYER2)
    {
        SetWeaponLockOnTarget(NULL);
        TheCamera.ClearPlayerWeaponMode();
        CWeaponEffects::ClearCrossHair(GetPedType());
    }
}

float CPlayerPed::GetWeaponRadiusOnScreen()
{
    eWeaponType weaponType = GetWeapon()->GetWeaponType();
    CWeaponInfo *pWeaponInfo = CWeaponInfo::GetWeaponInfo(weaponType, GetWeaponSkill());
    float fScopeSizeMult = 0.5f / pWeaponInfo->GetAccuracy();

    if (pWeaponInfo->GetWeaponFireType() == FIRETYPE_MELEE)
        return 0.0f;

    if (weaponType == WEAPONTYPE_SHOTGUN || weaponType == WEAPONTYPE_SAWNOFF_SHOTGUN ||
        weaponType == WEAPONTYPE_SPAS12_SHOTGUN)
    {
        static float SCOPE_SHOTGUN_MULT = 1.0f;  // these three are function-scope statics, as in the DWARF
        fScopeSizeMult *= SCOPE_SHOTGUN_MULT;
    }
    else
    {
        static float SCOPE_RANGE_BASE = 15.0f;
        static float SCOPE_BUTTON_COUNTER_MULT = 0.5f;
        fScopeSizeMult *= MIN(SCOPE_RANGE_BASE / pWeaponInfo->GetWeaponRange(), 1.0f);
        fScopeSizeMult *= 1.0f + SCOPE_BUTTON_COUNTER_MULT * GetPlayerData()->m_fAttackButtonCounter;
        if (m_nPedFlags.bIsDucking)
            fScopeSizeMult *= 0.5f;
    }

    return MAX(fScopeSizeMult, 0.2f);
}

bool CPlayerPed::PedCanBeTargettedVehicleWise(CPed *pPed)
{
    return true;
}

bool LOSBlockedBetweenPeds(CEntity *pPed1, CEntity *pPed2)
{
    CVector VecPos1(0.0f, 0.0f, 0.0f);
    CVector VecPos2(0.0f, 0.0f, 0.0f);

    if (pPed1->GetType() == ENTITY_TYPE_PED)
    {
        ((CPed *)pPed1)->GetBonePosition(VecPos1, BONETAG_NECK, false);
        if (((CPed *)pPed1)->m_nPedFlags.bIsDucking)
            VecPos1.z += 0.35f;
    }
    else
    {
        VecPos1 = pPed1->GetPosition();
    }

    if (pPed2->GetType() == ENTITY_TYPE_PED)
        ((CPed *)pPed2)->GetBonePosition(VecPos2, BONETAG_NECK, false);
    else
        VecPos2 = pPed2->GetPosition();

    CColPoint colPoint;
    CEntity *pHitEntity = NULL;
    bool bResult = CWorld::ProcessLineOfSight(VecPos1, VecPos2, colPoint, pHitEntity, true, false, false, true, false,
                                              false, false, true);
    return bResult && pHitEntity != pPed2;
}

void CPlayerPed::ProcessAnimGroups()
{
    AssocGroupId nGroupChoice = ANIM_PLAYER_PED;
    AssocGroupId requiredMotionGroup = m_motionAnimGroup;
    bool bMotionHasFatAnims = true;

    if ((GetPlayerData()->m_fFPSMoveHeading <= -(50.0f * PI / 180.0f) ||
         GetPlayerData()->m_fFPSMoveHeading >= 50.0f * PI / 180.0f) &&
        TheCamera.Cams[TheCamera.ActiveCam].Using3rdPersonMouseCam() == true && CanStrafeOrMouseControl())
    {
        nGroupChoice = requiredMotionGroup;
    }
    else
    {
        int32 weaponType = WEAPONTYPE_UNARMED;
        if (m_pWeaponClump)
        {
            CClumpModelInfo *pModelInfo = CVisibilityPlugins::GetClumpModelInfo(m_pWeaponClump);
            if (pModelInfo && pModelInfo->GetModelType() == MI_TYPE_WEAPON)
                weaponType = ((CWeaponModelInfo *)pModelInfo)->GetWeaponInfo();
        }

        if (weaponType == WEAPONTYPE_ROCKETLAUNCHER || weaponType == WEAPONTYPE_ROCKETLAUNCHER_HS)
        {
            nGroupChoice = ANIM_PLAYER_ROCKET_PED;
        }
        else if (GetPedIntelligence()->GetTaskJetPack())
        {
            requiredMotionGroup = ANIM_PLAYER_JETPACK_PED;
            bMotionHasFatAnims = false;
        }
        else if (weaponType == WEAPONTYPE_BASEBALLBAT || weaponType == WEAPONTYPE_SHOVEL ||
                 weaponType == WEAPONTYPE_POOL_CUE)
        {
            nGroupChoice = ANIM_PLAYER_BBBAT_PED;
        }
        else if (weaponType == WEAPONTYPE_SHOTGUN || weaponType == WEAPONTYPE_SPAS12_SHOTGUN ||
                 weaponType == WEAPONTYPE_AK47 || weaponType == WEAPONTYPE_M4 ||
                 weaponType == WEAPONTYPE_COUNTRYRIFLE || weaponType == WEAPONTYPE_SNIPERRIFLE)
        {
            nGroupChoice = ANIM_PLAYER_2ARMED_PED;
        }
        else if (weaponType == WEAPONTYPE_CHAINSAW || weaponType == WEAPONTYPE_FLAMETHROWER ||
                 weaponType == WEAPONTYPE_MINIGUN)
        {
            nGroupChoice = ANIM_PLAYER_CHAINSAW_PED;
        }
        else if (GetPlayerData()->m_pClothes->GetIsWearingBalaclava())
        {
            requiredMotionGroup = ANIM_PLAYER_SNEAK_PED;
            bMotionHasFatAnims = false;
        }
    }

    if (bMotionHasFatAnims)
    {
        bool bUsePedModelAnimGroup = (GetPedType() == PEDTYPE_PLAYER2);
#ifdef SAMP_BUILD
        if (!SampHook_UseCJWalk())
            bUsePedModelAnimGroup = true;
#endif
        CPedModelInfo *pPedMI = (CPedModelInfo *)CModelInfo::GetModelInfo(GetModelIndex());
        if (nGroupChoice == ANIM_PLAYER_PED && bUsePedModelAnimGroup && pPedMI &&
            pPedMI->GetMotionAnimGroup() != ANIM_PLAYER_PED)
        {
            requiredMotionGroup = pPedMI->GetMotionAnimGroup();
        }
        else
        {
            int32 motionGroup = CClothes::GetDefaultPlayerMotionGroup();
            requiredMotionGroup = (AssocGroupId)(motionGroup + nGroupChoice - ANIM_PLAYER_PED);
        }
    }

    if (m_motionAnimGroup != requiredMotionGroup)
    {
        m_motionAnimGroup = requiredMotionGroup;
        ReApplyMoveAnims();
    }

    CWeaponInfo *pWeaponInfo = CWeaponInfo::GetWeaponInfo(GetWeapon()->GetWeaponType(), GetWeaponSkill());
    bool bRemoveStdMeleeCombo = false;
    bool bRemoveExtraMeleeCombo = false;
    AssocGroupId nAnimGrp = ANIM_STD_PED;

    if (pWeaponInfo->GetWeaponFireType() == FIRETYPE_MELEE && !m_nPedFlags.bInVehicle)
    {
        if (pWeaponInfo->GetMeleeCombo() != MCOMBO_UNARMED_1)
        {
            nAnimGrp = CTaskSimpleFight::m_aComboData[pWeaponInfo->GetMeleeCombo() - MCOMBO_UNARMED_1].nAnimGroup;
            if (nAnimGrp != GetPlayerData()->m_MeleeWeaponAnimReferenced)
            {
                if (GetPlayerData()->m_MeleeWeaponAnimReferenced != ANIM_STD_PED)
                    bRemoveStdMeleeCombo = true;

                CAnimBlock *pAnimBlock = CAnimManager::GetAnimBlendAssoc(nAnimGrp)->GetAnimBlock();
                if (pAnimBlock == NULL)
                    pAnimBlock = CAnimManager::GetAnimationBlock(CAnimManager::GetAnimBlockName(nAnimGrp));

                int32 blockIndex = pAnimBlock - CAnimManager::ms_aAnimBlocks;
                if (pAnimBlock->m_loaded != true)
                    CStreaming::RequestAnimations(blockIndex, STREAMING_KEEP_IN_MEMORY);
                else if (GetPlayerData()->m_MeleeWeaponAnimReferenced == ANIM_STD_PED)
                {
                    CAnimManager::AddAnimBlockRef(blockIndex);
                    GetPlayerData()->m_MeleeWeaponAnimReferenced = nAnimGrp;
                }
            }
        }
        else if (GetPlayerData()->m_MeleeWeaponAnimReferenced != ANIM_STD_PED)
            bRemoveStdMeleeCombo = true;

        if (m_nExtraMeleeCombo != MCOMBO_UNARMED_1)
        {
            nAnimGrp = CTaskSimpleFight::m_aComboData[m_nExtraMeleeCombo - MCOMBO_UNARMED_1].nAnimGroup;
            if (nAnimGrp != GetPlayerData()->m_MeleeWeaponAnimReferencedExtra)
            {
                if (GetPlayerData()->m_MeleeWeaponAnimReferencedExtra != ANIM_STD_PED)
                    bRemoveExtraMeleeCombo = true;

                CAnimBlock *pAnimBlock = CAnimManager::GetAnimBlendAssoc(nAnimGrp)->GetAnimBlock();
                if (pAnimBlock == NULL)
                    pAnimBlock = CAnimManager::GetAnimationBlock(CAnimManager::GetAnimBlockName(nAnimGrp));

                int32 blockIndex = pAnimBlock - CAnimManager::ms_aAnimBlocks;
                if (pAnimBlock->m_loaded != true)
                    CStreaming::RequestAnimations(blockIndex, STREAMING_KEEP_IN_MEMORY);
                else if (GetPlayerData()->m_MeleeWeaponAnimReferencedExtra == ANIM_STD_PED)
                {
                    CAnimManager::AddAnimBlockRef(blockIndex);
                    GetPlayerData()->m_MeleeWeaponAnimReferencedExtra = nAnimGrp;
                }
            }
        }
        else if (GetPlayerData()->m_MeleeWeaponAnimReferencedExtra != ANIM_STD_PED)
            bRemoveExtraMeleeCombo = true;
    }
    else
    {
        bRemoveStdMeleeCombo = true;
        bRemoveExtraMeleeCombo = true;
    }

    if (bRemoveStdMeleeCombo && GetPlayerData()->m_MeleeWeaponAnimReferenced)
    {
        CAnimBlock *pAnimBlock =
            CAnimManager::GetAnimBlendAssoc(GetPlayerData()->m_MeleeWeaponAnimReferenced)->GetAnimBlock();
        int32 blockIndex = pAnimBlock - CAnimManager::ms_aAnimBlocks;
        CAnimManager::RemoveAnimBlockRef(blockIndex);
        GetPlayerData()->m_MeleeWeaponAnimReferenced = ANIM_STD_PED;
    }

    if (bRemoveExtraMeleeCombo && GetPlayerData()->m_MeleeWeaponAnimReferencedExtra)
    {
        CAnimBlock *pAnimBlock =
            CAnimManager::GetAnimBlendAssoc(GetPlayerData()->m_MeleeWeaponAnimReferencedExtra)->GetAnimBlock();
        int32 blockIndex = pAnimBlock - CAnimManager::ms_aAnimBlocks;
        CAnimManager::RemoveAnimBlockRef(blockIndex);
        GetPlayerData()->m_MeleeWeaponAnimReferencedExtra = ANIM_STD_PED;
    }
}

CEntity *CPlayerPed::FindSprayableBuilding()
{
    float fRange = 8.0f;
    CVector vecSearchPos = GetPosition() + fRange * GetMatrix().GetForward();
    int16 nNumBuildings = 0;
    CEntity *ppResults[16] = {NULL};

    CWorld::FindObjectsInRange(vecSearchPos, fRange, false, &nNumBuildings, 15, ppResults, true, false, false, false,
                               false);

    CEntity *pFoundEntity = NULL;
    float fBestAngle = TWOPI;

    CWeaponInfo *pWeaponInfo = CWeaponInfo::GetWeaponInfo(GetWeapon()->GetWeaponType(), GetWeaponSkill());
    float fWeaponRange = pWeaponInfo->GetTargetRange();

    for (int32 i = 0; i < nNumBuildings; i++)
    {
        if (CTagManager::IsTag(ppResults[i]) == true && CTagManager::GetAlpha(ppResults[i]) != 255)
        {
            CVector vecTargetOffset = ppResults[i]->GetPosition() - GetPosition();
            if (vecTargetOffset.MagnitudeSqr() < fWeaponRange * fWeaponRange)
            {
                float fTestAngle = CMaths::ATan2(-vecTargetOffset.x, vecTargetOffset.y) - GetHeading();
                if (fTestAngle < -PI)
                    fTestAngle += TWOPI;
                else if (fTestAngle > PI)
                    fTestAngle -= TWOPI;

                if (fTestAngle < fBestAngle)
                {
                    fBestAngle = fTestAngle;
                    pFoundEntity = ppResults[i];
                }
            }
        }
    }

    if (pFoundEntity == NULL || LOSBlockedBetweenPeds(this, pFoundEntity) == true)
        pFoundEntity = NULL;

    return pFoundEntity;
}

bool CPlayerPed::FindWeaponLockOnTarget()
{
#ifdef SAMP_BUILD
    return false;
#endif
    if (MobileSettings::IsFreeAimMode() == true && !UseFreeAimMagnetize() &&
        CHID::GetInputType() != HID_INPUT_TYPE_JOYPAD)
        return false;

    CWeaponInfo *pWeaponInfo = CWeaponInfo::GetWeaponInfo(GetWeapon()->GetWeaponType(), GetWeaponSkill());

    CEntity *target = UseFreeAimMagnetize() ? m_pEntMagnetizeTarget : m_pEntLockOnTarget;
    if (target)
    {
        CVector2D vec2DPedDistance(target->GetPosition().x - GetPosition().x,
                                   target->GetPosition().y - GetPosition().y);
        float fPedDistance = vec2DPedDistance.Magnitude();
        bool bGuyIsDead = false;
        if (target->GetIsTypePed() &&
            (((CPed *)target)->GetPedState() == PED_DIE || ((CPed *)target)->GetPedState() == PED_DEAD))
            bGuyIsDead = true;

        if (fPedDistance > pWeaponInfo->GetTargetRange() * CWeapon::TargetWeaponRangeMultiplier(target, this) ||
            bGuyIsDead)
        {
            SetWeaponLockOnTarget(NULL);
            return FindWeaponLockOnTarget();
        }
        return true;
    }

    if (GetWeapon()->GetWeaponType() == WEAPONTYPE_SPRAYCAN)
    {
        CEntity *pFoundEntity = FindSprayableBuilding();
        if (pFoundEntity == NULL)
            return false;
        SetWeaponLockOnTarget(pFoundEntity);
        GetPlayerData()->m_bDontAllowWeaponChange = true;
        return true;
    }

    float fOrientationOfCamera =
        CGeneral::GetATanOfXY(TheCamera.m_cameraMatrix.GetForward().x, TheCamera.m_cameraMatrix.GetForward().y);
    float fOrientationOfPlayer = CGeneral::GetATanOfXY(GetMatrix().GetForward().x, GetMatrix().GetForward().y);
    fOrientationOfCamera = CGeneral::LimitRadianAngle(fOrientationOfCamera);
    fOrientationOfPlayer = CGeneral::LimitRadianAngle(fOrientationOfPlayer);

    CEntity *pTargetEntity = NULL;
    float fTargetValue = 0.0f;

    CPedPool &pool = CPools::GetPedPool();
    int32 nPoolSize = pool.GetSize();
    while (nPoolSize--)
    {
        CPed *pPed = pool.GetSlot(nPoolSize);
        if (pPed && pPed != this && pPed->GetPedState() != PED_DIE && pPed->GetPedState() != PED_DEAD &&
            !pPed->m_nPedFlags.bNeverEverTargetThisPed && !CPedGroups::AreInSameGroup(pPed, this) &&
            CanIKReachThisTarget(pPed->GetPosition(), GetWeapon(), false) &&
            ((pPed->GetPedType() != PEDTYPE_PLAYER1 && pPed->GetPedType() != PEDTYPE_PLAYER2) ||
             !CGameLogic::bPlayersCannotTargetEachother))
        {
            float fWeaponRange = pWeaponInfo->GetTargetRange() * CWeapon::TargetWeaponRangeMultiplier(pPed, this);
            if (GetWeapon()->GetWeaponType() == WEAPONTYPE_EXTINGUISHER)
                fWeaponRange = 5.0f;

            EvaluateTarget(pPed, &pTargetEntity, &fTargetValue, fWeaponRange, fOrientationOfCamera, true);
            EvaluateTarget(pPed, &pTargetEntity, &fTargetValue, fWeaponRange, fOrientationOfPlayer, false);
        }
    }

    CObjectPool &object_pool = CPools::GetObjectPool();
    CObject *pObject;
    nPoolSize = object_pool.GetSize();
    while (nPoolSize--)
    {
        pObject = object_pool.GetSlot(nPoolSize);
        if (pObject && pObject->CanBeTargetted() && !pObject->m_nObjectFlags.bHasExploded && pObject->GetRwObject() &&
            CanIKReachThisTarget(pObject->GetPosition(), GetWeapon(), false))
        {
            float fWeaponRange = pWeaponInfo->GetTargetRange() * CWeapon::TargetWeaponRangeMultiplier(pObject, this);
            EvaluateTarget(pObject, &pTargetEntity, &fTargetValue, fWeaponRange, fOrientationOfCamera, true);
            EvaluateTarget(pObject, &pTargetEntity, &fTargetValue, fWeaponRange, fOrientationOfPlayer, false);
        }
    }

    if (CGameLogic::IsCoopGameGoingOn() == true)
    {
        CVehiclePool &vehicle_pool = CPools::GetVehiclePool();
        CVehicle *pVehicle;
        nPoolSize = vehicle_pool.GetSize();
        while (nPoolSize--)
        {
            pVehicle = vehicle_pool.GetSlot(nPoolSize);
            if (pVehicle && !pVehicle->m_nPhysicalFlags.bRenderScorched &&
                pVehicle->GetVehicleType() != VEHICLE_TYPE_BMX &&
                CanIKReachThisTarget(pVehicle->GetPosition(), GetWeapon(), false))
            {
                float fWeaponRange =
                    pWeaponInfo->GetTargetRange() * CWeapon::TargetWeaponRangeMultiplier(pVehicle, this);
                EvaluateTarget(pVehicle, &pTargetEntity, &fTargetValue, fWeaponRange, fOrientationOfCamera, true);
                EvaluateTarget(pVehicle, &pTargetEntity, &fTargetValue, fWeaponRange, fOrientationOfPlayer, false);
            }
        }
    }

    if (pTargetEntity)
    {
        GetPlayerData()->m_bDontAllowWeaponChange = true;
        SetWeaponLockOnTarget(pTargetEntity);
    }
    return pTargetEntity != NULL;
}

void CPlayerPed::DisplayTargettingDebug()
{
    CFont::SetFontStyle(FO_FONT_STYLE_STANDARD);
    CFont::SetBackground(false, false);
    CFont::SetScale(HUD_MULT_Y);
    CFont::SetOrientation(FO_CENTRE);
    CFont::SetCentreSize(SCALE_HUD_X(640.0f));
    CFont::SetProportional(true);
    CFont::SetColor(CRGBA(255, 255, 255, 255));
    CFont::SetDropColor(CRGBA(0, 0, 0, 255));
    CFont::SetEdge(0);

    CVector vecPedHead(0.0f, 0.0f, 0.0f);
    CVector vecPedFeet(0.0f, 0.0f, 0.0f);
    GetHeadAndFootPositions(vecPedHead, vecPedFeet, true);

    CVector vecScreenCoorsHead(0.0f, 0.0f, 0.0f);
    CVector vecScreenCoorsFeet(0.0f, 0.0f, 0.0f);
    if (CSprite::CalcScreenCoors(vecPedHead, &vecScreenCoorsHead, NULL, NULL, true, true) == true &&
        CSprite::CalcScreenCoors(vecPedFeet, &vecScreenCoorsFeet, NULL, NULL, true, true) == true)
    {
        GxtChar String[256];
        AsciiToGxtChar(GetPedStateString(), String);
        CFont::PrintString((vecScreenCoorsHead.x + vecScreenCoorsFeet.x) * 0.5f, vecScreenCoorsHead.y, String);
    }

    CWeaponInfo *pWeaponInfo = CWeaponInfo::GetWeaponInfo(GetWeapon()->GetWeaponType(), GetWeaponSkill());
    float fOrientationOfCamera =
        CGeneral::GetATanOfXY(TheCamera.m_cameraMatrix.GetForward().x, TheCamera.m_cameraMatrix.GetForward().y);
    float fOrientationOfPlayer = CGeneral::GetATanOfXY(GetMatrix().GetForward().x, GetMatrix().GetForward().y);
    fOrientationOfCamera = CGeneral::LimitRadianAngle(fOrientationOfCamera);
    fOrientationOfPlayer = CGeneral::LimitRadianAngle(fOrientationOfPlayer);

    CPedPool &pool = CPools::GetPedPool();
    int32 nPoolSize = pool.GetSize();
    while (nPoolSize--)
    {
        CPed *pPed = pool.GetSlot(nPoolSize);
        if (pPed && pPed != this && pPed->GetPedState() != PED_DIE && pPed->GetPedState() != PED_DEAD &&
            !pPed->m_nPedFlags.bNeverEverTargetThisPed && !CPedGroups::AreInSameGroup(pPed, this) &&
            CanIKReachThisTarget(pPed->GetPosition(), GetWeapon(), false) &&
            ((pPed->GetPedType() != PEDTYPE_PLAYER1 && pPed->GetPedType() != PEDTYPE_PLAYER2) ||
             !CGameLogic::bPlayersCannotTargetEachother))
        {
            pPed->GetHeadAndFootPositions(vecPedHead, vecPedFeet, true);
            if (CSprite::CalcScreenCoors(vecPedHead, &vecScreenCoorsHead, NULL, NULL, true, true) == true &&
                CSprite::CalcScreenCoors(vecPedFeet, &vecScreenCoorsFeet, NULL, NULL, true, true) == true)
            {
                vecScreenCoorsHead.x = CMaths::Min(CMaths::Max(vecScreenCoorsHead.x, 0.0f), SCREEN_WIDTH);
                vecScreenCoorsHead.y = CMaths::Min(CMaths::Max(vecScreenCoorsHead.y, 0.0f), SCREEN_HEIGHT);
                vecScreenCoorsFeet.x = CMaths::Min(CMaths::Max(vecScreenCoorsFeet.x, 0.0f), SCREEN_WIDTH);
                vecScreenCoorsFeet.y = CMaths::Min(CMaths::Max(vecScreenCoorsFeet.y, 0.0f), SCREEN_HEIGHT);

                float fWeaponRange = pWeaponInfo->GetTargetRange() * CWeapon::TargetWeaponRangeMultiplier(pPed, this);
                float fPedDistance = (pPed->GetPosition() - GetPosition()).Magnitude();
                if (fPedDistance < fWeaponRange)
                {
                    GxtChar String[256];
                    AsciiToGxtChar(pPed->GetPedStateString(), String);
                    CFont::SetScale(SCALE_HUD_Y(0.7f));

                    float fTargetValues[2] = {0.0f, 0.0f};
                    for (int ndx = 0; ndx < 2; ndx++)
                    {
                        float fOrientationToPed = CGeneral::GetATanOfXY(pPed->GetPosition().x - GetPosition().x,
                                                                        pPed->GetPosition().y - GetPosition().y);
                        fOrientationToPed = CGeneral::LimitRadianAngle(fOrientationToPed);
                        float fOrientationDiff =
                            ABS(fOrientationToPed - (ndx == 0 ? fOrientationOfCamera : fOrientationOfPlayer));
                        float fTestTargetValue = CMaths::Max(1.0f - fOrientationDiff * (PI / 4.0f), 0.0f);
                        if (fPedDistance > 1.0f)
                            fTestTargetValue = 1.0f / CMaths::Sqrt(CMaths::Sqrt(fPedDistance)) * fTestTargetValue;
                        fTargetValues[ndx] = fTestTargetValue;
                        CSprite2d::DrawBarChart(
                            vecScreenCoorsHead.x,
                            vecScreenCoorsHead.y + (vecScreenCoorsFeet.y - vecScreenCoorsHead.y) * 0.1f * ndx,
                            vecScreenCoorsFeet.x - vecScreenCoorsHead.x,
                            (vecScreenCoorsFeet.y - vecScreenCoorsHead.y) * 0.1f, fTestTargetValue * 100.0f, 0, false,
                            false, ndx ? CRGBA(0, 255, 0, 255) : CRGBA(255, 0, 0, 255), CRGBA(0, 0, 0, 0));
                    }

                    CSprite2d::DrawBarChart(
                        vecScreenCoorsHead.x,
                        vecScreenCoorsHead.y + (vecScreenCoorsFeet.y - vecScreenCoorsHead.y) * 0.2f - 1.0f,
                        vecScreenCoorsFeet.x - vecScreenCoorsHead.x,
                        (vecScreenCoorsFeet.y - vecScreenCoorsHead.y) * 0.1f, FindTargetPriority(pPed) * 100.0f, 0,
                        false, false, CRGBA(0, 0, 255, 255), CRGBA(0, 0, 0, 0));

                    if (LOSBlockedBetweenPeds(this, pPed))
                    {
                        CSprite2d::DrawBarChart(vecScreenCoorsHead.x,
                                                vecScreenCoorsHead.y +
                                                    (vecScreenCoorsFeet.y - vecScreenCoorsHead.y) * 0.3f - 1.0f,
                                                vecScreenCoorsFeet.x - vecScreenCoorsHead.x,
                                                (vecScreenCoorsFeet.y - vecScreenCoorsHead.y) * 0.1f, 100.0f, 0, false,
                                                false, CRGBA(255, 0, 0, 255), CRGBA(0, 0, 0, 0));
                    }
                    else
                    {
                        float fBestValue = MAX(fTargetValues[0], fTargetValues[1]);
                        CSprite2d::DrawBarChart(vecScreenCoorsHead.x,
                                                vecScreenCoorsHead.y +
                                                    (vecScreenCoorsFeet.y - vecScreenCoorsHead.y) * 0.3f - 1.0f,
                                                vecScreenCoorsFeet.x - vecScreenCoorsHead.x,
                                                (vecScreenCoorsFeet.y - vecScreenCoorsHead.y) * 0.1f,
                                                fBestValue * FindTargetPriority(pPed) * 300.0f, 0, false, false,
                                                CRGBA(255, 255, 255, 255), CRGBA(0, 0, 0, 0));
                    }
                }
            }
        }
    }
}

void CPlayerPed::RotatePlayerToTrackTarget()
{
}

bool CPlayerPed::MovementDisabledBecauseOfTargeting()
{
    return false;
}

bool CPlayerPed::FindNextWeaponLockOnTarget(CEntity *pOldTarget, bool bDirection)
{
#ifdef SAMP_BUILD
    (void)pOldTarget;
    (void)bDirection;
    return false;
#endif
    float fWeaponRange;
    float TargetValue;
    CEntity *pTargetEntity;
    CVector2D vec2DPedDistance;
    float OrientationOfPed;
    float OrientationToTarget;

    fWeaponRange = CWeaponInfo::GetWeaponInfo(GetWeapon()->GetWeaponType(), GetWeaponSkill())->GetTargetRange();
    pTargetEntity = NULL;
    TargetValue = -10000.0f;
    OrientationOfPed = CGeneral::GetATanOfXY(GetMatrix().GetForward().x, GetMatrix().GetForward().y);

    if (pOldTarget)
    {
        OrientationToTarget = CGeneral::GetATanOfXY(pOldTarget->GetPosition().x - TheCamera.GetPosition().x,
                                                    pOldTarget->GetPosition().y - TheCamera.GetPosition().y);
    }
    else
    {
        OrientationToTarget =
            CGeneral::GetATanOfXY(TheCamera.m_cameraMatrix.GetForward().x, TheCamera.m_cameraMatrix.GetForward().y);
    }

    CPedPool &pool = CPools::GetPedPool();
    CPed *pPed = NULL;
    int32 i = pool.GetSize();
    while (i--)
    {
        pPed = pool.GetSlot(i);
        if (pPed && pPed != this && pPed != pOldTarget && pPed->GetPedState() != PED_DIE &&
            pPed->GetPedState() != PED_DEAD && !pPed->m_nPedFlags.bNeverEverTargetThisPed &&
            !CPedGroups::AreInSameGroup(pPed, this) &&
            ((pPed->GetPedType() != PEDTYPE_PLAYER1 && pPed->GetPedType() != PEDTYPE_PLAYER2) ||
             !CGameLogic::bPlayersCannotTargetEachother) &&
            !LOSBlockedBetweenPeds(this, pPed) && CanIKReachThisTarget(pPed->GetPosition(), GetWeapon(), false))
        {
            EvaluateNeighbouringTarget(pPed, &pTargetEntity, &TargetValue,
                                       fWeaponRange * CWeapon::TargetWeaponRangeMultiplier(pPed, this),
                                       OrientationToTarget, bDirection);
        }
    }

    CObjectPool &object_pool = CPools::GetObjectPool();
    CObject *pObj;
    int32 j = object_pool.GetSize();
    while (j--)
    {
        pObj = object_pool.GetSlot(j);
        if (pObj && pObj->CanBeTargetted() && !pObj->m_nObjectFlags.bHasExploded && pObj->GetRwObject() &&
            CanIKReachThisTarget(pObj->GetPosition(), GetWeapon(), false))
        {
            // the original multiplies by the range multiplier of the last ped of the loop above
            EvaluateNeighbouringTarget(pObj, &pTargetEntity, &TargetValue,
                                       fWeaponRange * CWeapon::TargetWeaponRangeMultiplier(pPed, this),
                                       OrientationToTarget, bDirection);
        }
    }

    if (CGameLogic::IsCoopGameGoingOn() == true)
    {
        CVehiclePool &vehicle_pool = CPools::GetVehiclePool();
        CVehicle *pVeh;
        int32 j = vehicle_pool.GetSize();
        while (j--)
        {
            pVeh = vehicle_pool.GetSlot(j);
            if (pVeh && !pVeh->m_nPhysicalFlags.bRenderScorched && pVeh->GetVehicleType() != VEHICLE_TYPE_BMX &&
                CanIKReachThisTarget(pVeh->GetPosition(), GetWeapon(), false))
            {
                EvaluateNeighbouringTarget(pVeh, &pTargetEntity, &TargetValue,
                                           fWeaponRange * CWeapon::TargetWeaponRangeMultiplier(pPed, this),
                                           OrientationToTarget, bDirection);
            }
        }
    }

    if (pTargetEntity == NULL)
        return false;

    if (pTargetEntity->GetIsTypePed())
    {
        CPed *pPed = (CPed *)pTargetEntity;
        if (CWeaponInfo::GetWeaponInfo(GetWeapon()->GetWeaponType(), WEAPONSKILL_STD)->GetWeaponFireType() !=
            FIRETYPE_MELEE)
        {
            CPedGroup *pPedGroup = CPedGroups::GetPedsGroup(pPed);
            if (pPedGroup)
            {
                if (!CPedGroups::AreInSameGroup(pPed, this))
                {
                    CEventGroupEvent groupEvent(pPed, new CEventGunAimedAt(this));
                    pPedGroup->GetGroupIntelligence()->AddEvent(groupEvent);
                }
            }
            else
            {
                CEventGunAimedAt event(this);
                pPed->GetPedIntelligence()->AddEvent(event, false);
            }
        }
    }

    SetWeaponLockOnTarget(pTargetEntity);
    GetPlayerData()->m_bDontAllowWeaponChange = true;
    return true;
}

float CPlayerPed::FindTargetPriority(CEntity *pTarget)
{
    float fPriority = 0.1f;

    switch (pTarget->GetType())
    {
    case ENTITY_TYPE_PED:
    {
        CPed *pPed = (CPed *)pTarget;
        if (pPed->GetCharCreatedBy() == MISSION_CHAR)
            fPriority = 0.25f;
        if (pPed->GetPedType() == PEDTYPE_GANG2)
            fPriority = 0.06f;
        if (pPed->m_nPedFlags.bInVehicle)
        {
            if (pPed->m_pMyVehicle && pPed->m_pMyVehicle->GetVehicleType() == VEHICLE_TYPE_TRAIN)
                fPriority = 0.01f;
            else
                fPriority = 0.03f;
        }
        if (CPedGroups::AreInSameGroup(this, pPed))
            fPriority = 0.0f;
        if (pPed->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT) ||
            pPed->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_ARREST_PED))
            fPriority = 0.8f;
        if (pPed->m_nPedFlags.bThisPedIsATargetPriority)
            fPriority = 1.0f;
        break;
    }
    case ENTITY_TYPE_VEHICLE:
        fPriority = 0.03f;
        break;
    case ENTITY_TYPE_OBJECT:
    {
        CObject *pObject = (CObject *)pTarget;
        if (pObject->ObjectCreatedBy != MISSION_OBJECT && pObject->ObjectCreatedBy != MISSION_BRAIN_OBJECT)
            fPriority = 0.03f;
        break;
    }
    }
    return fPriority;
}

bool GetTouchDistance(bool bDebug, float fTapX, float fTapY, float fMinTouchDistance, CVector ScreenCoorsHead,
                      CVector ScreenCoorsFeet, float *pfDistanceOut)
{
    ScreenCoorsHead.x -= fMinTouchDistance * 0.5f;
    ScreenCoorsHead.y -= fMinTouchDistance * 0.5f;
    ScreenCoorsFeet.x += fMinTouchDistance * 0.5f;
    ScreenCoorsFeet.y += fMinTouchDistance * 0.5f;

    if (ScreenCoorsHead.x < fTapX && ScreenCoorsHead.y < fTapY && ScreenCoorsFeet.x > fTapX &&
        ScreenCoorsFeet.y > fTapY)
    {
        if (pfDistanceOut)
        {
            CVector vecMidpoint = (ScreenCoorsHead + ScreenCoorsFeet) / 2.0f;
            *pfDistanceOut = (vecMidpoint - CVector(fTapX, fTapY, 0.0f)).Magnitude();
            return true;
        }
    }
    return false;
}

void CPlayerPed::HandleTapToTarget(float fTapX, float fTapY, bool bDebug)
{
#ifdef SAMP_BUILD
    (void)fTapX;
    (void)fTapY;
    (void)bDebug;
    return;
#endif
    float fMinTouchDistancePed = RsGlobal.screenWidth * 0.05f;
    float fMinTouchDistanceCar = RsGlobal.screenHeight * 0.125f;
    float fBestScore = 0.0f;
    CEntity *pTargetEntity = NULL;
    eFireType FireType =
        CWeaponInfo::GetWeaponInfo(GetWeapon()->GetWeaponType(), GetWeaponSkill())->GetWeaponFireType();
    CPedPool &PedPool = CPools::GetPedPool();
    int32 nPoolSize = PedPool.GetSize();
    bool bTargetHead = false;
    float fTargetRange =
        CWeaponInfo::GetWeaponInfo(GetWeapon()->GetWeaponType(), GetWeaponSkill(GetWeapon()->GetWeaponType()))
            ->GetTargetRange();

    for (int ndx = 0; ndx < nPoolSize; ndx++)
    {
        CPed *pPed = PedPool.GetSlot(ndx);
        if (pPed == NULL || pPed == this || pPed->m_nPedFlags.bNeverEverTargetThisPed ||
            pPed->GetPedState() == PED_DIE || pPed->GetPedState() == PED_DEAD)
            continue;

        if (pPed->GetPedState() == PED_DRIVING || pPed->GetPedState() == PED_PASSENGER)
        {
            if (pPed->m_pMyVehicle == NULL || (pPed->m_pMyVehicle->GetVehicleType() != VEHICLE_TYPE_BIKE &&
                                               pPed->m_pMyVehicle->GetVehicleType() != VEHICLE_TYPE_BMX))
                continue;
        }

        eFireType FireType =
            CWeaponInfo::GetWeaponInfo(GetWeapon()->GetWeaponType(), GetWeaponSkill())->GetWeaponFireType();
        if (pPed->GetPedType() != PEDTYPE_GANG2 && FireType == FIRETYPE_MELEE &&
            GetWeapon()->GetWeaponType() != WEAPONTYPE_KATANA && GetWeapon()->GetWeaponType() != WEAPONTYPE_KNIFE)
            continue;

        CVector2D vecPedToPlayer(pPed->GetPosition().x - GetPosition().x, pPed->GetPosition().y - GetPosition().y);
        float fDistancePedToPlayer = vecPedToPlayer.Magnitude();
        if (fDistancePedToPlayer > fTargetRange)
            continue;

        CVector vecPedHead(0.0f, 0.0f, 0.0f);
        CVector vecPedFeet(0.0f, 0.0f, 0.0f);
        pPed->GetHeadAndFootPositions(vecPedHead, vecPedFeet, true);

        CVector vecScreenCoorsHead(0.0f, 0.0f, 0.0f);
        CVector vecScreenCoorsFeet(0.0f, 0.0f, 0.0f);
        if (CSprite::CalcScreenCoors(vecPedHead, &vecScreenCoorsHead, NULL, NULL, true, true) == true &&
            CSprite::CalcScreenCoors(vecPedFeet, &vecScreenCoorsFeet, NULL, NULL, true, true) == true)
        {
            float fMinTouchDistance = pPed->GetPedState() == PED_DRIVING ? fMinTouchDistanceCar : fMinTouchDistancePed;
            float fTouchDistance;
            if (GetTouchDistance(bDebug, fTapX, fTapY, fMinTouchDistance, vecScreenCoorsHead, vecScreenCoorsFeet,
                                 &fTouchDistance))
            {
                float fDistanceScore = 1.0f - CMaths::Min(fDistancePedToPlayer / TAP_TARGET_SCORE_RANGE, 1.0f);
                float fTouchScore =
                    1.0f - CMaths::Min(fTouchDistance / (RsGlobal.screenWidth * TAP_TARGET_TOUCH_RANGE), 1.0f);
                float fTotalScore = fDistanceScore * TAP_TARGET_DIST_WEIGHT + fTouchScore * TAP_TARGET_TOUCH_WEIGHT;
                if (fTotalScore >= fBestScore)
                {
                    fBestScore = fTotalScore;
                    pTargetEntity = pPed;
                    float fPct = (fTapY - vecScreenCoorsFeet.y) / (vecScreenCoorsHead.y - vecScreenCoorsFeet.y);
                    if (fPct > 0.66f)
                        bTargetHead = true;
                }
            }
        }
    }

    if (FireType != FIRETYPE_MELEE || GetWeapon()->GetWeaponType() == WEAPONTYPE_KATANA)
    {
        CObjectPool &ObjectPool = CPools::GetObjectPool();
        nPoolSize = ObjectPool.GetSize();

        for (int ndx = 0; ndx < nPoolSize; ndx++)
        {
            CObject *pObject = ObjectPool.GetSlot(ndx);
            if (pObject && pObject->CanBeTargetted() && !pObject->m_nObjectFlags.bHasExploded &&
                pObject->GetRwObject() && CanIKReachThisTarget(pObject->GetPosition(), GetWeapon(), false))
            {
                CVector2D vecObjectToPlayer(pObject->GetPosition().x - GetPosition().x,
                                            pObject->GetPosition().y - GetPosition().y);
                float fDistanceObjectToPlayer = vecObjectToPlayer.Magnitude();
                if (fDistanceObjectToPlayer <= fTargetRange)
                {
                    CVector vecScreenCoordsMiddle(0.0f, 0.0f, 0.0f);
                    if (CSprite::CalcScreenCoors(pObject->GetPosition(), &vecScreenCoordsMiddle, NULL, NULL, true,
                                                 true) == true)
                    {
                        float fTouchDistance;
                        if (GetTouchDistance(bDebug, fTapX, fTapY, RsGlobal.screenHeight * 0.125f,
                                             vecScreenCoordsMiddle, vecScreenCoordsMiddle, &fTouchDistance))
                        {
                            float fDistanceScore =
                                1.0f - CMaths::Min(fDistanceObjectToPlayer / TAP_TARGET_SCORE_RANGE, 1.0f);
                            float fTouchScore =
                                1.0f -
                                CMaths::Min(fTouchDistance / (RsGlobal.screenWidth * TAP_TARGET_TOUCH_RANGE), 1.0f);
                            float fTotalScore =
                                fDistanceScore * TAP_TARGET_DIST_WEIGHT + fTouchScore * TAP_TARGET_TOUCH_WEIGHT;
                            if (fTotalScore >= fBestScore)
                            {
                                fBestScore = fTotalScore;
                                pTargetEntity = pObject;
                            }
                        }
                    }
                }
            }
        }
    }

    if (FireType != FIRETYPE_MELEE)
    {
        CVehiclePool &VehiclePool = CPools::GetVehiclePool();
        nPoolSize = VehiclePool.GetSize();

        for (int ndx = 0; ndx < nPoolSize; ndx++)
        {
            CVehicle *pVehicle = VehiclePool.GetSlot(ndx);
            if (pVehicle)
            {
                CVector vecGasTank = pVehicle->GetGasTankPosition();
                if (vecGasTank != pVehicle->GetPosition() && pVehicle->m_nVehicleFlags.bCanBeDamaged &&
                    pVehicle->m_nHealth > 0.0f && CanIKReachThisTarget(vecGasTank, GetWeapon(), false))
                {
                    CVector2D vecVehicleToPlayer(vecGasTank.x - GetPosition().x, vecGasTank.y - GetPosition().y);
                    float fDistanceVehicleToPlayer = vecVehicleToPlayer.Magnitude();
                    if (fDistanceVehicleToPlayer <= fTargetRange)
                    {
                        CVector vecScreenCoordsMiddle(0.0f, 0.0f, 0.0f);
                        if (CSprite::CalcScreenCoors(vecGasTank, &vecScreenCoordsMiddle, NULL, NULL, true, true) ==
                            true)
                        {
                            float fTouchDistance;
                            if (GetTouchDistance(bDebug, fTapX, fTapY, RsGlobal.screenHeight * 0.04f,
                                                 vecScreenCoordsMiddle, vecScreenCoordsMiddle, &fTouchDistance))
                            {
                                float fDistanceScore =
                                    1.0f - CMaths::Min(fDistanceVehicleToPlayer / TAP_TARGET_SCORE_RANGE, 1.0f);
                                float fTouchScore =
                                    1.0f -
                                    CMaths::Min(fTouchDistance / (RsGlobal.screenWidth * TAP_TARGET_TOUCH_RANGE), 1.0f);
                                float fTotalScore =
                                    fDistanceScore * TAP_TARGET_DIST_WEIGHT + fTouchScore * TAP_TARGET_TOUCH_WEIGHT;
                                if (fTotalScore >= fBestScore)
                                {
                                    fBestScore = fTotalScore;
                                    pTargetEntity = pVehicle;
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    if (GetWeapon()->GetWeaponType() == WEAPONTYPE_SPRAYCAN)
    {
        CEntity *pFoundEntity = FindSprayableBuilding();
        if (pFoundEntity)
            pTargetEntity = pFoundEntity;
    }

    if (!bDebug)
    {
        CVehicle::SetTappedGasTankVehicle(pTargetEntity && pTargetEntity->GetIsTypeVehicle() ? pTargetEntity : NULL);
        if (pTargetEntity && pTargetEntity != GetWeaponLockOnTarget())
        {
            GetPlayerData()->m_bDontAllowWeaponChange = true;
            SetWeaponLockOnTarget(pTargetEntity);
            AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_TIMER_COUNT, 0.0f, 1.0f);
            bSwipeTargetHeads = bTargetHead;
        }
        else
        {
            ClearWeaponTarget();
        }
    }
}

void CPlayerPed::HandleMeleeTargeting()
{
#ifdef SAMP_BUILD
    return;
#endif
    if (CPad::GetPad(0)->DisablePlayerControls)
        return;

    bool bCarryingItem = GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_SIMPLE_HOLD_ENTITY) != NULL;
    if (bCarryingItem)
        return;

    eWeaponType weaponType = GetWeapon()->GetWeaponType();
    CWeaponInfo *pWeaponInfo = CWeaponInfo::GetWeaponInfo(weaponType, GetWeaponSkill());
    eFireType Type = pWeaponInfo->GetWeaponFireType();

    if (weaponType != WEAPONTYPE_UNARMED)
    {
        if (weaponType == WEAPONTYPE_ROCKETLAUNCHER || weaponType == WEAPONTYPE_CAMERA || Type == FIRETYPE_INSTANT_HIT)
            return;
    }

    if (CPad::GetPad(0)->GetBlock())
        return;

    CPedPool &PedPool = CPools::GetPedPool();
    int32 nPoolSize = PedPool.GetSize();
    CEntity *pTargetEntity = NULL;
    float fClosestTarget = FLT_MAX;
    float fTargetRange = 10.0f;

    for (int ndx = 0; ndx < nPoolSize; ndx++)
    {
        CPed *pPed = PedPool.GetSlot(ndx);
        if (pPed && pPed != this && !pPed->m_nPedFlags.bNeverEverTargetThisPed && pPed->GetPedState() != PED_DRIVING &&
            pPed->GetPedState() != PED_PASSENGER && pPed->GetPedState() != PED_DIE && pPed->GetPedState() != PED_DEAD)
        {
            CVector2D vecPedToPlayer(pPed->GetPosition().x - GetPosition().x, pPed->GetPosition().y - GetPosition().y);
            float fDistancePedToPlayer = vecPedToPlayer.Magnitude();
            if (fDistancePedToPlayer <= fTargetRange && fDistancePedToPlayer < fClosestTarget)
            {
                fClosestTarget = fDistancePedToPlayer;
                pTargetEntity = pPed;
            }
        }
    }

    if (pTargetEntity && pTargetEntity != GetWeaponLockOnTarget() && pTargetEntity != GetMagnetizeTarget())
    {
        GetPlayerData()->m_bDontAllowWeaponChange = true;
        SetWeaponLockOnTarget(pTargetEntity);
    }
}

void CPlayerPed::EvaluateTarget(CEntity *pTarget, CEntity **ppOldTarget, float *pOldTargetValue, float fWeaponRange,
                                float fLookOrientation, bool bTargetMustBeOnScreen)
{
    float fPedDistance = (pTarget->GetPosition() - GetPosition()).Magnitude();
    if (fPedDistance <= fWeaponRange)
    {
        CVector ScreenCoords(0.0f, 0.0f, 0.0f);
        if (bTargetMustBeOnScreen == false ||
            CSprite::CalcScreenCoors(pTarget->GetPosition(), &ScreenCoords, NULL, NULL, true, true) == true)
        {
            if (!DoesTargetHaveToBeBroken(pTarget, GetWeapon()))
            {
                float fOrientationToPed = CGeneral::GetATanOfXY(pTarget->GetPosition().x - GetPosition().x,
                                                                pTarget->GetPosition().y - GetPosition().y);
                fOrientationToPed = CGeneral::LimitRadianAngle(fOrientationToPed);

                float fOrientationDiff = ABS(fOrientationToPed - fLookOrientation);
                float fTestTargetValue = CMaths::Max(1.0f - fOrientationDiff * (PI / 4.0f), 0.0f);

                if (fPedDistance > 1.0f)
                    fTestTargetValue = 1.0f / CMaths::Sqrt(CMaths::Sqrt(fPedDistance)) * fTestTargetValue;

                fTestTargetValue = fTestTargetValue * FindTargetPriority(pTarget);

                if (fTestTargetValue > *pOldTargetValue)
                {
                    if (!LOSBlockedBetweenPeds(this, pTarget))
                    {
                        *ppOldTarget = pTarget;
                        *pOldTargetValue = fTestTargetValue;
                    }
                }
            }
        }
    }
}

void CPlayerPed::EvaluateNeighbouringTarget(CEntity *pTarget, CEntity **ppOldTarget, float *pOldTargetValue,
                                            float fWeaponRange, float OrientationToTarget, bool bDirection)
{
    float fPedDistance, TestTargetValue;
    float OrientationToPed, OrientationDiff;

    fPedDistance = (pTarget->GetPosition() - GetPosition()).Magnitude();
    if (fPedDistance > fWeaponRange)
        return;
    if (DoesTargetHaveToBeBroken(pTarget, GetWeapon()))
        return;

    OrientationToPed = CGeneral::GetATanOfXY(pTarget->GetPosition().x - TheCamera.GetPosition().x,
                                             pTarget->GetPosition().y - TheCamera.GetPosition().y);
    OrientationDiff = OrientationToPed - OrientationToTarget;
    while (OrientationDiff > PI)
        OrientationDiff -= TWOPI;
    while (OrientationDiff < -PI)
        OrientationDiff += TWOPI;

    if (ABS(OrientationDiff) < 50.0f * PI / 180.0f)
    {
        if (bDirection == true)
        {
            if (OrientationDiff > 0.0f)
                TestTargetValue = -CMaths::Abs(OrientationDiff);
            else
                TestTargetValue = -100000.0f;
        }
        else
        {
            if (OrientationDiff < 0.0f)
                TestTargetValue = -CMaths::Abs(OrientationDiff);
            else
                TestTargetValue = -100000.0f;
        }

        if (TestTargetValue > *pOldTargetValue)
        {
            *ppOldTarget = pTarget;
            *pOldTargetValue = TestTargetValue;
        }
    }
}

void CPlayerPed::Clear3rdPersonMouseTarget()
{
    if (m_pMouseLockOnRecruitPed)
    {
        m_pMouseLockOnRecruitPed->CleanUpOldReference((CEntity **)&m_pMouseLockOnRecruitPed);
        m_pMouseLockOnRecruitPed = NULL;
    }
}

void CPlayerPed::Compute3rdPersonMouseTarget(bool bUseCrosshair)
{
    CPed *pTarget = NULL;

    if (CHID::GetInputType() == HID_INPUT_TYPE_KEYBOARD)
    {
        const float fRange =
            CWeaponInfo::GetWeaponInfo(GetWeapon()->GetWeaponType(), GetWeaponSkill())->GetTargetRange();
        CVector vecGunMuzzle = GetPosition();
        CVector vecSource;
        CVector vecTarget;

        if (bUseCrosshair == true)
        {
            TheCamera.Find3rdPersonCamTargetVector(fRange, vecGunMuzzle, vecSource, vecTarget);
        }
        else
        {
            vecSource = TheCamera.Cams[TheCamera.ActiveCam].Source;
            vecTarget = TheCamera.Cams[TheCamera.ActiveCam].Front;

            CVector vecSourceOffset = vecSource - vecGunMuzzle;
            if (DotProduct(vecSourceOffset, vecTarget) < 0.0f)
                vecSource -= vecTarget * DotProduct(vecSourceOffset, vecTarget);

            vecTarget *= fRange;
            vecTarget += vecSource;
        }

        {
            CColPoint colPoint;
            CEntity *pHitEntity = NULL;
            CWorld::pIgnoreEntity = this;
            CWorld::bIncludeBikers = true;
            if (CWorld::ProcessLineOfSight(vecSource, vecTarget, colPoint, pHitEntity, false, false, true, false, false,
                                           false, false, false) == true)
            {
                CPed *pHitPed = (CPed *)pHitEntity;
                if (pHitEntity != this && pHitPed->IsAlive())
                    pTarget = pHitPed;
            }
            CWorld::ResetLineTestOptions();
        }
    }

    if (pTarget)
    {
        if (pTarget != m_pMouseLockOnRecruitPed)
        {
            TIDYREF(m_pMouseLockOnRecruitPed, (CEntity **)&m_pMouseLockOnRecruitPed);
            m_pMouseLockOnRecruitPed = pTarget;
            REGREF(pTarget, (CEntity **)&m_pMouseLockOnRecruitPed);
        }
        m_iMouseLockOnRecruitTimer = CTimer::GetTimeInMilliseconds() + 1000;

        if (CWeaponInfo::GetWeaponInfo(GetWeapon()->GetWeaponType(), WEAPONSKILL_STD)->GetWeaponFireType() !=
                FIRETYPE_MELEE &&
            (CWeaponInfo::GetWeaponInfo(GetWeapon()->GetWeaponType(), GetWeaponSkill())->m_nFlags &
             WEAPONINFO_CANAIM) &&
            pTarget->GetPedIntelligence()->IsInSeeingRange(GetPosition()) == true)
        {
            CTask *task = pTarget->GetPedIntelligence()->GetTaskEventResponse();
            if (task == NULL || task->GetTaskType() != CTaskTypes::TASK_COMPLEX_REACT_TO_GUN_AIMED_AT)
            {
                if (GetWeapon()->GetWeaponType() != WEAPONTYPE_PISTOL_SILENCED)
                    Say(CONTEXT_GLOBAL_PULL_GUN, 0, 1.0f, false, false, false);

                CPedGroup *pPedGroup = CPedGroups::GetPedsGroup(pTarget);
                if (pPedGroup)
                {
                    if (!CPedGroups::AreInSameGroup(pTarget, this))
                    {
                        CEventGroupEvent groupEvent(pTarget, new CEventGunAimedAt(this));
                        pPedGroup->GetGroupIntelligence()->AddEvent(groupEvent);
                    }
                }
                else
                {
                    CEventGunAimedAt event(this);
                    pTarget->GetPedIntelligence()->AddEvent(event, false);
                }
            }
        }
    }
    else if (m_pMouseLockOnRecruitPed && m_iMouseLockOnRecruitTimer < CTimer::GetTimeInMilliseconds())
    {
        m_pMouseLockOnRecruitPed = NULL;
    }
}

void CPlayerPed::DrawTriangleForMouseRecruitPed() const
{
    if (m_pMouseLockOnRecruitPed == NULL)
        return;

    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, NULL);
    RwRenderStateSet(rwRENDERSTATEALPHATESTFUNCTION, (void *)rwALPHATESTFUNCTIONALWAYS);

    UInt8 Red = 0, Green = 0, Blue = 0;
    float targetHealth = m_pMouseLockOnRecruitPed->m_nHealth / m_pMouseLockOnRecruitPed->m_nMaxHealth;
    targetHealth = MIN(targetHealth, 1.0f);
    if (targetHealth > 0.0f)
    {
        Red = targetHealth * 0.0f + (1.0f - targetHealth) * 255.0f;
        Green = targetHealth * 255.0f + (1.0f - targetHealth) * 0.0f;
        Blue = targetHealth * 0.0f + (1.0f - targetHealth) * 0.0f;
    }
    UInt8 Alpha = 255;

    const float minScale = 0.175f;
    const float maxScale = 1.0f;
    const float distance = (m_pMouseLockOnRecruitPed->GetPosition() - GetPosition()).Magnitude();
    const float minDistance = 10.0f;
    const float beta = 0.02f;
    const float scale =
        CMaths::Min(1.0f, CMaths::Max(distance - minDistance, 0.0f) * beta) * (maxScale - minScale) + minScale;

    CVector right = TheCamera.GetRight();
    right *= scale;
    CVector up(0.0f, 0.0f, 1.0f);
    up *= scale;

    // pos is set in both branches: clang hoists the two copies above the test, and the else branch's inlined
    // GetPosition leaves no code, so the DWARF only lists the first (line 3733)
    CVector pos;
    CVector pos0, pos1, pos2;
    if (m_pMouseLockOnRecruitPed->GetPedType() == PEDTYPE_GANG1)
    {
        pos = m_pMouseLockOnRecruitPed->GetPosition() + CVector(0.0f, 0.0f, 1.0f);
        pos0 = pos;
        pos1 = pos - right;
        pos1 += up;
        pos2 = pos + right;
        pos2 += up;
    }
    else
    {
        pos = m_pMouseLockOnRecruitPed->GetPosition() + CVector(0.0f, 0.0f, 1.0f);
        pos0 = pos + up;
        pos1 = pos + right;
        pos2 = pos - right;
    }

    CVector ptToCam = TheCamera.GetPosition() - pos0;
    ptToCam.Normalise();
    pos0 += ptToCam;
    ptToCam = TheCamera.GetPosition() - pos1;
    ptToCam.Normalise();
    pos1 += ptToCam;
    ptToCam = TheCamera.GetPosition() - pos2;
    ptToCam.Normalise();
    pos2 += ptToCam;

    RwIm3DVertexSetPos(&TempVertexBuffer.m_3d[0], pos0.x, pos0.y, pos0.z);
    RwIm3DVertexSetRGBA(&TempVertexBuffer.m_3d[0], Red, Green, Blue, Alpha);
    RwIm3DVertexSetPos(&TempVertexBuffer.m_3d[1], pos1.x, pos1.y, pos1.z);
    RwIm3DVertexSetRGBA(&TempVertexBuffer.m_3d[1], Red, Green, Blue, 0);
    RwIm3DVertexSetPos(&TempVertexBuffer.m_3d[2], pos2.x, pos2.y, pos2.z);
    RwIm3DVertexSetRGBA(&TempVertexBuffer.m_3d[2], Red, Green, Blue, 0);

    TempBufferRenderIndexList[0] = 0;
    TempBufferRenderIndexList[1] = 1;
    TempBufferRenderIndexList[2] = 2;

    if (RwIm3DTransform(TempVertexBuffer.m_3d, 3, NULL, rwIM3D_VERTEXXYZ | rwIM3D_VERTEXRGBA))
    {
        RwIm3DRenderIndexedPrimitive(rwPRIMTYPETRILIST, TempBufferRenderIndexList, 3);
        RwIm3DEnd();
    }

    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, NULL);
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEALPHATESTFUNCTION, (void *)rwALPHATESTFUNCTIONGREATER);
}

void CPlayerPed::Busted()
{
    GetPlayerWanted()->m_nWantedLevel = 0;
}

void CPlayerPed::SetWantedLevel(Int32 NewLevel)
{
    GetPlayerWanted()->SetWantedLevel(NewLevel);
}

void CPlayerPed::SetWantedLevelNoDrop(Int32 NewLevel)
{
    GetPlayerWanted()->SetWantedLevelNoDrop(NewLevel);
}

void CPlayerPed::CheatWantedLevel(Int32 NewLevel)
{
    GetPlayerWanted()->CheatWantedLevel(NewLevel);
}

bool CPlayerPed::DoesTargetHaveToBeBroken(CEntity *pTargetEnt, CWeapon *pWeapon)
{
    if (!pTargetEnt->m_nFlags.bIsVisible)
        return true;

    float fRangeMult = CWeapon::TargetWeaponRangeMultiplier(pTargetEnt, this);
    float fLength = (pTargetEnt->GetPosition() - GetPosition()).Magnitude();
    if (fLength >
        fRangeMult * CWeaponInfo::GetWeaponInfo(pWeapon->GetWeaponType(), GetWeaponSkill(pWeapon->GetWeaponType()))
                         ->GetTargetRange())
        return true;

    if (pWeapon->GetWeaponType() == WEAPONTYPE_SPRAYCAN && pTargetEnt->GetIsTypeBuilding() &&
        CTagManager::IsTag(pTargetEnt) == true && CTagManager::GetAlpha(pTargetEnt) == 255)
        return true;

    if (!CanIKReachThisTarget(pTargetEnt->GetPosition(), pWeapon, false))
        return true;

    return false;
}

bool CPlayerPed::CanIKReachThisTarget(CVector Target, CWeapon *pWeapon, bool bTestYaw)
{
    if (!(CWeaponInfo::GetWeaponInfo(pWeapon->GetWeaponType(), GetWeaponSkill(pWeapon->GetWeaponType()))->m_nFlags &
          WEAPONINFO_AIMWITHARM))
    {
        float FlatDist =
            CMaths::Sqrt((Target.x - GetMatrix().GetTranslate().x) * (Target.x - GetMatrix().GetTranslate().x) +
                         (Target.y - GetMatrix().GetTranslate().y) * (Target.y - GetMatrix().GetTranslate().y));
        if (GetMatrix().GetTranslate().z - Target.z > FlatDist)
            return false;
    }
    return true;
}

void CPlayerPed::KeepAreaAroundPlayerClear()
{
    CEntity **ppNearbyPeds = GetPedIntelligence()->GetNearbyPeds();
    const int N = CEntityScanner::MAX_NUM_ENTITIES;
    int i;

    for (i = 0; i < N; i++)
    {
        CEntity *pNearbyEntity = ppNearbyPeds[i];
        if (pNearbyEntity)
        {
            CPed *pNearbyPed = (CPed *)pNearbyEntity;
            if (pNearbyPed->GetCharCreatedBy() == RANDOM_CHAR && !pNearbyPed->m_nPedFlags.bInVehicle &&
                pNearbyPed->IsAlive() == true && !CPedGroups::ms_groups[0].GetGroupMembership()->IsMember(pNearbyPed))
            {
                if (pNearbyPed->GetIsOnScreen() == true && !pNearbyPed->m_nPedFlags.bKeepTasksAfterCleanUp)
                {
                    bool bHasAddedEvent = false;

                    {
                        CTask *pTask = pNearbyPed->GetPedIntelligence()->FindTaskByType(
                            CTaskTypes::TASK_COMPLEX_SMART_FLEE_ENTITY);
                        if (pTask)
                        {
                            CTaskComplexSmartFleeEntity *pTaskFlee = (CTaskComplexSmartFleeEntity *)pTask;
                            if (pTaskFlee->GetFleeEntity() == this)
                                bHasAddedEvent = true;
                        }
                    }

                    if (!bHasAddedEvent)
                    {
                        CEvent *pEvent =
                            pNearbyPed->GetPedIntelligence()->GetEventOfType(CEventTypes::EVENT_SCRIPT_COMMAND);
                        if (pEvent)
                        {
                            CEventScriptCommand *pEventScriptCommand = (CEventScriptCommand *)pEvent;
                            if (pEventScriptCommand->GetTask() && pEventScriptCommand->GetTask()->GetTaskType() ==
                                                                      CTaskTypes::TASK_COMPLEX_SMART_FLEE_ENTITY)
                                bHasAddedEvent = true;
                        }
                    }

                    if (!bHasAddedEvent)
                    {
                        const float fSafeDistance = 1000.0f;
                        const int iFleeTime = 100000;
                        CTaskComplexSmartFleeEntity *pTask =
                            new CTaskComplexSmartFleeEntity(this, false, fSafeDistance, iFleeTime,
                                                            CTaskComplexSmartFleeEntity::ms_iEntityPosCheckPeriod,
                                                            CTaskComplexSmartFleeEntity::ms_fEntityPosChangeThreshold);
                        pTask->SetMoveState(PEDMOVE_WALK);
                        CEventScriptCommand event(CTaskManager::TASK_PRIORITY_PRIMARY, pTask, false);
                        pNearbyPed->GetPedIntelligence()->AddEvent(event, false);
                    }
                }
                else
                {
                    pNearbyPed->FlagToDestroyWhenNextProcessed();
                }
            }
        }
    }

    CEntity *ppResults[8];
    CVehicle *pVehicle;
    int16 Num;
    CVector vecDistance, vecPosition;

    if (m_nPedFlags.bInVehicle && m_pMyVehicle)
        vecPosition = m_pMyVehicle->GetPosition();
    else
        vecPosition = GetPosition();

    // the original copies the position into a temporary
    CWorld::FindObjectsInRange(CVector(GetPosition()), 15.0f, true, &Num, 6, ppResults, false, true, false, false,
                               false);

    for (i = 0; i < Num; i++)
    {
        pVehicle = (CVehicle *)ppResults[i];
        if (pVehicle->GetVehicleCreatedBy() != MISSION_VEHICLE && pVehicle->GetStatus() != STATUS_PLAYER &&
            pVehicle->GetStatus() != STATUS_PLAYER_DISABLED)
        {
            vecDistance = pVehicle->GetPosition() - vecPosition;
            if (vecDistance.MagnitudeSqr() > 25.0f)
            {
                // far enough away: let it wait
                pVehicle->AutoPilot.TempAction = CAutoPilot::TEMPACT_WAIT;
                pVehicle->AutoPilot.TempActionFinish = CTimer::GetTimeInMilliseconds() + 5000;
            }
            // Each product reads the forward vector first (line 4051: the `.y` load at column 43, its `*` at 45,
            // the `-` at 62), which sets the registers on arm64.
            else if ((pVehicle->GetMatrix().GetForward().x * (vecPosition.x - pVehicle->GetPosition().x)) +
                         (pVehicle->GetMatrix().GetForward().y * (vecPosition.y - pVehicle->GetPosition().y)) >
                     0.0f)
            {
                // close and facing the player: back off
                pVehicle->AutoPilot.TempAction = CAutoPilot::TEMPACT_REVERSE;
                pVehicle->AutoPilot.TempActionFinish = CTimer::GetTimeInMilliseconds() + 2000;
            }
            else
            {
                // close with the player behind it: drive on
                pVehicle->AutoPilot.TempAction = CAutoPilot::TEMPACT_GOFORWARD;
                pVehicle->AutoPilot.TempActionFinish = CTimer::GetTimeInMilliseconds() + 2000;
            }
            CCarCtrl::PossiblyRemoveVehicle(pVehicle);
        }
    }
}

CPlayerInfo *CPlayerPed::GetPlayerInfoForThisPlayerPed()
{
    Int32 Loop;  // at function scope in the DWARF
    for (Loop = 0; Loop < 2; Loop++)
    {
        if (CWorld::Players[Loop].pPed == this)
            return &CWorld::Players[Loop];
    }
    return NULL;
}

void CPlayerPed::DoStuffToGoOnFire()
{
    if (GetPedState() == PED_SNIPER_MODE)
        TheCamera.ClearPlayerWeaponMode();
}

void CPlayerPed::AnnoyPlayerPed(bool bUsingVees)
{
    if (m_pPedStats->m_nTemper < 52)
        m_pPedStats->m_nTemper++;
    else if (bUsingVees && m_pPedStats->m_nTemper < 55)
        m_pPedStats->m_nTemper++;
    else if (bUsingVees == true)
        m_pPedStats->m_nTemper = 46;
}

void CPlayerPed::ClearAdrenaline()
{
    if (GetPlayerData()->m_bAdrenaline && GetPlayerData()->m_AdrenalineEndTime != 0)
    {
        GetPlayerData()->m_AdrenalineEndTime = 0;
        CTimer::SetTimeScale(1.0f);
    }
}

void CPlayerPed::SetPlayerMoveBlendRatio(CVector *pvecTarget)
{
    if (pvecTarget)
    {
        CVector2D vec2DDiff(pvecTarget->x - GetPosition().x, pvecTarget->y - GetPosition().y);
        GetPlayerData()->m_moveBlendRatio = vec2DDiff.Magnitude() * 2.0f;
        if (GetPlayerData()->m_moveBlendRatio > 2.0f)
            GetPlayerData()->m_moveBlendRatio = 2.0f;
    }
    else
    {
        switch (GetMoveState())
        {
        case PEDMOVE_WALK:
            GetPlayerData()->m_moveBlendRatio = 1.0f;
            break;
        case PEDMOVE_RUN:
            GetPlayerData()->m_moveBlendRatio = 1.8f;
            break;
        case PEDMOVE_SPRINT:
            GetPlayerData()->m_moveBlendRatio = 2.5f;
            break;
        default:
            GetPlayerData()->m_moveBlendRatio = 0.0f;
            break;
        }
    }
    SetRealMoveAnim();
}

CPed *CPlayerPed::FindPedToAttack()
{
    CPedPool &pool = CPools::GetPedPool();
    CPed *pTargetPed = NULL;
    float TargetDist = 99999.9f;
    int32 i = pool.GetSize();
    CVector CoorsPoint;
    CVector Point1 = FindPlayerCoors(-1);
    CVector Point2 = Point1 + TheCamera.m_cameraMatrix.GetForward() * 100.0f;
    Point2.z = 0.0f;
    Point1.z = 0.0f;

    while (i--)
    {
        CPed *pPed = pool.GetSlot(i);
        if (pPed && !pPed->IsPlayer() && pPed->IsAlive() == true &&
            !CPedGroups::ms_groups[GetPlayerData()->m_PlayerGroup].GetGroupMembership()->IsMember(pPed) &&
            pPed->GetPedType() != PEDTYPE_GANG2)
        {
            CoorsPoint = pPed->GetPosition();
            CoorsPoint.z = 0.0f;

            float Dist = CCollision::DistToLine(&Point1, &Point2, &CoorsPoint);
            float RealDist = (CoorsPoint - Point1).Magnitude2D();
            if (RealDist > TARGET_FAR_DIST)
                Dist += (RealDist - TARGET_FAR_DIST) * TARGET_FAR_DIST_PENALTY;

            if (pPed->GetPedType() >= PEDTYPE_GANG1 && pPed->GetPedType() <= PEDTYPE_GANG10)
                Dist = MAX(Dist * 0.5f - 2.0f, 0.0f);

            if (Dist < TargetDist)
            {
                TargetDist = Dist;
                pTargetPed = pPed;
            }
        }
    }
    return pTargetPed;
}

void CPlayerPed::ProcessGroupBehaviour(CPad *pPad)
{
#ifdef SAMP_BUILD
    (void)pPad;
    return;
#endif
    CEntity *pTargetEnt = GetWeaponLockOnTarget();
    if (pTargetEnt == NULL)
        pTargetEnt = GetMagnetizeTarget();
    if (CHID::GetInputType() == HID_INPUT_TYPE_KEYBOARD && pTargetEnt == NULL)
        pTargetEnt = m_pMouseLockOnRecruitPed;

    bool bIsMember = false;
    bool bHasGangMember = false;
    Int32 NumInGroup =
        CPedGroups::ms_groups[GetPlayerData()->m_PlayerGroup].GetGroupMembership()->CountMembersExcludingLeader();

    if (!FindPlayerVehicle(-1, false))
    {
        for (int nCurMember = 0; nCurMember < NumInGroup; nCurMember++)
        {
            CPed *pPed =
                CPedGroups::ms_groups[GetPlayerData()->m_PlayerGroup].GetGroupMembership()->GetMember(nCurMember);
            // the cast gives the original's operand order (cmp pPed, pTargetEnt); the columns say pPed comes first
            if (pPed && pPed == (CPed *)pTargetEnt)
                bIsMember = true;
            if (pPed && pPed->GetPedType() == PEDTYPE_GANG2)
                bHasGangMember = true;
        }
    }

    if (FindPlayerVehicle(-1, false) == NULL)
    {
        if (pTargetEnt == NULL && NumInGroup > 0 && pPad->GetGroupControlForward(bHasGangMember, true) == true)
        {
            GetPlayerData()->m_DPadUpPressedInMilliseconds += CTimer::GetTimeElapsedInMillisecondsNonClipped();
            if (GetPlayerData()->m_DPadUpPressedInMilliseconds == 1200 && !GetPlayerData()->m_GroupStuffDisabled)
                DisbandPlayerGroup();
        }
        else
        {
            if (pTargetEnt && pTargetEnt->GetIsTypePed() &&
                (((CPed *)pTargetEnt)->GetPedType() == PEDTYPE_GANG2 || CCheat::IsRecruitCheatActive()))
            {
                if (!bIsMember && pPad->GetGroupControlForward(true, false) == true &&
                    !GetPlayerData()->m_GroupStuffDisabled)
                    MakeThisPedJoinOurGroup((CPed *)pTargetEnt);
            }
            else if (pTargetEnt == NULL && NumInGroup > 0)
            {
                if (pPad->GroupControlForwardJustDown(bHasGangMember) == true)
                    TellGroupToStartFollowingPlayer(true, true, false);
            }
            GetPlayerData()->m_DPadUpPressedInMilliseconds = 0;
        }
    }

    if (GetPlayerData()->m_GroupStuffDisabled)
        return;

    if (FindPlayerVehicle(-1, false) == NULL)
    {
        if (pTargetEnt == NULL && NumInGroup > 0 && pPad->GetGroupControlBack(bHasGangMember, true) == true)
        {
            GetPlayerData()->m_DPadDownPressedInMilliseconds += CTimer::GetTimeElapsedInMillisecondsNonClipped();
            if (GetPlayerData()->m_DPadDownPressedInMilliseconds >= 1200)
                DisbandPlayerGroup();
        }
        else
        {
            if (pTargetEnt && pTargetEnt->GetIsTypePed() && ((CPed *)pTargetEnt)->GetPedType() == PEDTYPE_GANG2)
            {
                if (!bIsMember && pPad->GetGroupControlBack(true, false) == true)
                    ClearWeaponTarget();
            }
            else if (pTargetEnt == NULL && NumInGroup > 0)
            {
                if (pPad->GroupControlBackJustDown(bHasGangMember) == true)
                    TellGroupToStartFollowingPlayer(false, true, false);
            }
            GetPlayerData()->m_DPadDownPressedInMilliseconds = 0;
        }
    }

    if ((CTimer::m_FrameCounter & 31) == 6)
    {
        CPedPool &pool = CPools::GetPedPool();
        CPed *pPed;
        int32 i;

        for (i = pool.GetSize(); i--;)
        {
            if ((pPed = pool.GetSlot(i)) != NULL && pPed->GetPedType() == PEDTYPE_GANG2)
            {
                if (FindPlayerPed(-1)->GetWantedLevel() > 0)
                    pPed->m_acquaintances.SetAsAcquaintance(ACQUAINTANCE_TYPE_PED_HATE,
                                                            CPedType::GetPedFlag(PEDTYPE_COP));
                else
                    pPed->m_acquaintances.ClearAsAcquaintance(ACQUAINTANCE_TYPE_PED_HATE,
                                                              CPedType::GetPedFlag(PEDTYPE_COP));
            }
        }
    }
}

void CPlayerPed::ForceGroupToAlwaysFollow(bool bOn)
{
    if (bOn == true)
    {
        GetPlayerData()->m_GroupAlwaysFollow = true;
        TellGroupToStartFollowingPlayer(true, false, true);
    }
    else
    {
        GetPlayerData()->m_GroupAlwaysFollow = false;
    }
}

void CPlayerPed::ForceGroupToNeverFollow(bool bOn)
{
    if (bOn == true)
    {
        GetPlayerData()->m_GroupNeverFollow = true;
        TellGroupToStartFollowingPlayer(false, false, true);
    }
    else
    {
        GetPlayerData()->m_GroupNeverFollow = false;
    }
}

void CPlayerPed::DisbandPlayerGroup()
{
    Int32 NumMembers =
        CPedGroups::ms_groups[GetPlayerData()->m_PlayerGroup].GetGroupMembership()->CountMembersExcludingLeader();

    if (NumMembers > 0)
    {
        if (NumMembers == 1)
            Say(CONTEXT_GLOBAL_ORDER_DISBAND_ONE, 0, 1.0f, false, false, false);
        else
            Say(CONTEXT_GLOBAL_ORDER_DISBAND_MANY, 0, 1.0f, false, false, false);
    }

    CPedGroups::ms_groups[GetPlayerData()->m_PlayerGroup].GetGroupMembership()->RemoveAllFollowers(true);
}

void CPlayerPed::MakeThisPedJoinOurGroup(CPed *pCandidate)
{
    if (pCandidate->m_nPedFlags.bDruggedUp)
    {
        Say(CONTEXT_GLOBAL_DRUGGED_IGNORE, 0, 1.0f, false, false, false);
        return;
    }

    CTask *pActiveTask = pCandidate->GetPedIntelligence()->GetTaskManager()->FindActiveTaskByType(
        CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT);
    if (pActiveTask)
        return;

    if ((pCandidate->GetPedType() == PEDTYPE_GANG2 || CCheat::IsRecruitCheatActive()) &&
        !CPedGroups::ms_groups[GetPlayerData()->m_PlayerGroup].GetGroupMembership()->IsMember(pCandidate))
    {
        CAEPedSpeechAudioEntity::SetCJMood(-1, 10000, 1, -1, -1);
        Say(CONTEXT_GLOBAL_JOIN_ME_ASK, 0, 1.0f, true, false, false);

        Int32 NumThatCanJoin = CStats::FindMaxNumberOfGroupMembers();
        NumThatCanJoin = MIN(NumThatCanJoin, GetPlayerData()->m_nScriptLimitToGangSize);
        // no recruiting between passing the first city and passing the third (the story away from Los Santos)
        if (CStats::GetStatValue(CITIES_PASSED) == 1.0f || CStats::GetStatValue(CITIES_PASSED) == 2.0f)
            NumThatCanJoin = 0;

        // The member count is compared with NumThatCanJoin twice in the original too (#609). The columns say so: the
        // first < NumThatCanJoin test is at line 5115's && (col 128, the && after "< NumThatCanJoin"; an &&'s left
        // side carries the operator's column), the second count is on line 5116 one column left of 5115's (no
        // opening parenthesis) and its compare carries the condition's start (5114:7, the second parenthesis), as
        // the last test of an if does. The < LEADER test is at line 5114's || (col 179), 26 columns right of where a
        // plain 7 puts it: `CPedGroupMembership::LEADER` is 26 characters longer (the recruit cheat fills every
        // follower slot)
        if ((CCheat::IsRecruitCheatActive() &&
             CPedGroups::ms_groups[GetPlayerData()->m_PlayerGroup].GetGroupMembership()->CountMembersExcludingLeader() <
                 CPedGroupMembership::LEADER) ||
            (CPedGroups::ms_groups[GetPlayerData()->m_PlayerGroup].GetGroupMembership()->CountMembersExcludingLeader() <
                 NumThatCanJoin &&
             CPedGroups::ms_groups[GetPlayerData()->m_PlayerGroup].GetGroupMembership()->CountMembersExcludingLeader() <
                 NumThatCanJoin))
        {
            CPedGroup *pCandidatesGroup = CPedGroups::GetPedsGroup(pCandidate);
            if (pCandidatesGroup)
                pCandidatesGroup->GetGroupMembership()->RemoveMember(pCandidate);

            CEventScriptCommand event(
                CTaskManager::TASK_PRIORITY_PRIMARY,
                new CTaskComplexBeInGroup(FindPlayerPed(-1)->GetPlayerData()->m_PlayerGroup, false), false);
            pCandidate->GetPedIntelligence()->AddEvent(event, false);

            CPedGroups::ms_groups[GetPlayerData()->m_PlayerGroup].GetGroupMembership()->AddFollower(pCandidate);
            CPedGroups::ms_groups[GetPlayerData()->m_PlayerGroup].Process();

            pCandidate->GiveWeaponWhenJoiningGang();

            CEventNewGangMember *pNewGangMemberEvent = new CEventNewGangMember(pCandidate);
            CEventGroupEvent groupEvent(this, pNewGangMemberEvent);
            CPedGroups::ms_groups[GetPlayerData()->m_PlayerGroup].GetGroupIntelligence()->AddEvent(groupEvent);

            pCandidate->m_nPedFlags.bDrownsInWater = false;

            CStats::IncrementStat(NUMBER_GANG_MEMBERS_RECRUITED, 1.0f);
            CStats::DisplayScriptStatUpdateMessage(true, GANG_MEMBER_COUNT, 1.0f);

            UInt32 Colour = (gaGangColoursR[1] << 24) | (gaGangColoursG[1] << 16) | (gaGangColoursB[1] << 8) | 255;
            Int32 Blip = CRadar::SetEntityBlip(BLIPTYPE_CHAR, CPools::GetPedPool().GetIndex(pCandidate), Colour,
                                               BLIPDISPLAY_BLIPONLY, (Char *)"CODEPLR");
            CRadar::ChangeBlipScale(Blip, 2);
            CRadar::ChangeBlipColour(Blip, Colour);
            CRadar::SetBlipFriendly(Blip, true);
            pCandidate->m_nPedFlags.bClearRadarBlipOnDeath = true;

            CPedGroups::ms_groups[GetPlayerData()->m_PlayerGroup].GetGroupMembership()->SetMaxSeparation(
                CPedGroupMembership::ms_fPlayerGroupMaxSeparation);

            pCandidate->Say(CONTEXT_GLOBAL_JOIN_GANG_YES, 2500, 1.0f, true, false, false);
        }
        else
        {
            pCandidate->Say(CONTEXT_GLOBAL_JOIN_GANG_NO, 2500, 1.0f, true, false, false);
            CEventDontJoinPlayerGroup event(this);
            pCandidate->GetPedIntelligence()->AddEvent(event, false);
        }
    }
}

void CPlayerPed::PlayerHasJustAttackedSomeone()
{
    PlayerWantsToAttack();
}

void CPlayerPed::PlayerWantsToAttack()
{
    if (CPedGroups::ms_groups[GetPlayerData()->m_PlayerGroup].GetGroupMembership()->CountMembersExcludingLeader() > 0 &&
        CPedGroups::ms_groups[GetPlayerData()->m_PlayerGroup].m_followLeader)
    {
        CEntity *pTargetEnt;
        CPed *pTargetPed;
        CPedGroupIntelligence *pGroupIntelligence =
            CPedGroups::ms_groups[GetPlayerData()->m_PlayerGroup].GetGroupIntelligence();

        pGroupIntelligence->ReportAllBarScriptTasksFinished();

        pTargetEnt = GetWeaponLockOnTarget();
        if (CHID::GetInputType() == HID_INPUT_TYPE_KEYBOARD && pTargetEnt == NULL)
            pTargetEnt = m_pMouseLockOnRecruitPed;

        if (pTargetEnt)
        {
            if (!pTargetEnt->GetIsTypePed())
            {
                if (CTagManager::IsTag(pTargetEnt))
                    return;
                if (pTargetEnt->GetIsTypeObject() && ((CObject *)pTargetEnt)->CanBeTargetted())
                    return;
                pTargetPed = FindPedToAttack();
            }
            else
            {
                pTargetPed = (CPed *)pTargetEnt;
            }
        }
        else
        {
            pTargetPed = FindPedToAttack();
        }

        if (pTargetPed)
            CPedGroups::ms_groups[GetPlayerData()->m_PlayerGroup].PlayerGaveCommand_Attack(this, pTargetPed);
    }
}

void CPlayerPed::MakeGroupRespondToPlayerTakingDamage(const CEventDamage &eventDamage)
{
    CPed *pCulprit = (CPed *)eventDamage.GetInflictor();
    if (pCulprit &&
        CPedGroups::ms_groups[GetPlayerData()->m_PlayerGroup].GetGroupMembership()->CountMembersExcludingLeader() > 0 &&
        CPedGroups::ms_groups[GetPlayerData()->m_PlayerGroup].m_followLeader)
    {
        CPedGroupIntelligence *pGroupIntelligence =
            CPedGroups::ms_groups[GetPlayerData()->m_PlayerGroup].GetGroupIntelligence();
        CEventGroupEvent groupEvent(this, eventDamage.Clone());
        pGroupIntelligence->AddEvent(groupEvent);
    }
}

void CPlayerPed::TellGroupToStartFollowingPlayer(bool bFollow, bool bPlaySound, bool bChangeFollowEvenWhenEmpty)
{
    if (GetPlayerData()->m_GroupAlwaysFollow && bFollow != true)
        return;
    if (GetPlayerData()->m_GroupNeverFollow && bFollow)
        return;

    if (!bChangeFollowEvenWhenEmpty &&
        CPedGroups::ms_groups[GetPlayerData()->m_PlayerGroup].GetGroupMembership()->CountMembersExcludingLeader() == 0)
        return;

    CPedGroups::ms_groups[GetPlayerData()->m_PlayerGroup].m_followLeader = bFollow;
    CPedGroups::ms_groups[GetPlayerData()->m_PlayerGroup].GetGroupIntelligence()->SetDefaultTaskAllocatorType(
        CPedGroupDefaultTaskAllocatorTypes::DEFAULT_TASK_ALLOCATOR_RANDOM);

    if (bFollow == true)
    {
        CEventPlayerCommandToGroupAttack event(NULL);
        event.ComputeResponseTaskType(&CPedGroups::ms_groups[GetPlayerData()->m_PlayerGroup]);
        if (event.WillRespond() == true)
        {
            CEventPlayerCommandToGroupGather *pEvent = new CEventPlayerCommandToGroupGather(NULL);
            pEvent->SetResponseTaskType(event.GetResponseTaskType());
            CEventGroupEvent eventGroupEvent(this, pEvent);
            CPedGroups::ms_groups[GetPlayerData()->m_PlayerGroup].GetGroupIntelligence()->AddEvent(eventGroupEvent);
        }
    }

    if (bPlaySound == true)
    {
        Int32 NumInGroup =
            CPedGroups::ms_groups[GetPlayerData()->m_PlayerGroup].GetGroupMembership()->CountMembersExcludingLeader();
        if (NumInGroup > 0)
        {
            float FurthestDistance =
                CPedGroups::ms_groups[GetPlayerData()->m_PlayerGroup].FindDistanceToFurthestMember();
            if (bFollow == true)
            {
                if (NumInGroup == 1)
                {
                    if (FurthestDistance < 3.0f)
                        Say(CONTEXT_GLOBAL_ORDER_FOLLOW_VNEAR_ONE, 0, 1.0f, false, false, false);
                    else if (FurthestDistance < 10.0f)
                        Say(CONTEXT_GLOBAL_ORDER_FOLLOW_NEAR_ONE, 0, 1.0f, false, false, false);
                    else
                        Say(CONTEXT_GLOBAL_ORDER_FOLLOW_FAR_ONE, 0, 1.0f, false, false, false);
                }
                else
                {
                    if (FurthestDistance < 3.0f)
                        Say(CONTEXT_GLOBAL_ORDER_FOLLOW_VNEAR_MANY, 0, 1.0f, false, false, false);
                    else if (FurthestDistance < 10.0f)
                        Say(CONTEXT_GLOBAL_ORDER_FOLLOW_NEAR_MANY, 0, 1.0f, false, false, false);
                    else
                        Say(CONTEXT_GLOBAL_ORDER_FOLLOW_FAR_MANY, 0, 1.0f, false, false, false);
                }
            }
            else
            {
                if (NumInGroup == 1)
                    Say(CONTEXT_GLOBAL_ORDER_WAIT_ONE, 0, 1.0f, false, false, false);
                else
                    Say(CONTEXT_GLOBAL_ORDER_WAIT_MANY, 0, 1.0f, false, false, false);
            }
        }
    }
}

bool abTempNeverLeavesGroup[CPedGroupMembership::MAX_NUM_MEMBERS];

void CPlayerPed::MakePlayerGroupDisappear()
{
    for (Int32 Member = 0; Member < CPedGroupMembership::LEADER; Member++)
    {
        CPed *pPed = CPedGroups::ms_groups[GetPlayerData()->m_PlayerGroup].GetGroupMembership()->GetMember(Member);
        if (pPed && pPed->GetCharCreatedBy() != MISSION_CHAR)
        {
            pPed->m_nFlags.bIsVisible = false;
            pPed->SetUsesCollision(false);
            abTempNeverLeavesGroup[Member] = pPed->m_nPedFlags.bNeverLeavesGroup;
            pPed->m_nPedFlags.bNeverLeavesGroup = true;
        }
    }
}

void CPlayerPed::MakePlayerGroupReappear()
{
    for (Int32 Member = 0; Member < CPedGroupMembership::LEADER; Member++)
    {
        CPed *pPed = CPedGroups::ms_groups[GetPlayerData()->m_PlayerGroup].GetGroupMembership()->GetMember(Member);
        if (pPed && pPed->GetCharCreatedBy() != MISSION_CHAR)
        {
            pPed->m_nFlags.bIsVisible = true;
            if (!pPed->m_nPedFlags.bInVehicle)
                pPed->SetUsesCollision(true);
            pPed->m_nPedFlags.bNeverLeavesGroup = abTempNeverLeavesGroup[Member];
        }
    }
}

void CPlayerPed::ResetSprintEnergy()
{
    GetPlayerData()->m_fSprintEnergy = CStats::GetFatAndMuscleModifier(STAT_MODIFIER_SPRINT_ENERGY);
}

bool CPlayerPed::HandleSprintEnergy(bool bSprint, float fRate)
{
    float ts = CTimer::GetTimeStep() * fRate;
    if (bSprint == true)
    {
        if (CWorld::Players[CWorld::PlayerInFocus].DoesNotGetTired || GetPlayerData()->m_bAdrenaline || fRate == 0.0f)
            return true;

        if (GetPlayerData()->m_fSprintEnergy > -150.0f)
        {
            GetPlayerData()->m_fSprintEnergy = CMaths::Max(-150.0f, GetPlayerData()->m_fSprintEnergy - ts);
            return true;
        }
        else
            return false;
    }
    else if (GetPlayerData()->m_fSprintEnergy < CStats::GetFatAndMuscleModifier(STAT_MODIFIER_SPRINT_ENERGY))
    {
        GetPlayerData()->m_fSprintEnergy += CTimer::GetTimeStep() * fRate * 0.5f;
    }
    return false;
}

float PLAYER_SPRINT_TAPADD = 4.0f;
float PLAYER_SPRINT_HOLDSUB = 0.7f;
float PLAYER_SPRINT_RELEASESUB = 0.2f;
float PLAYER_SPRINT_THRESHOLD = 5.0f;

struct SprintControlData
{
    float fTapAdd;
    float fHoldSub;
    float fReleaseSub;
    float fThreshhold;
    float fMaxLimit;

    float fEnergyRateStd;
    float fEnergyRateBashing;

    float fResultMult;
};

SprintControlData PLAYER_SPRINT_SET[4] = {
    {4.0f, 0.7f, 0.2f, 5.0f, 10.0f, 1.0f, 0.5f, 0.3f},
    {4.0f, 0.7f, 0.2f, 5.0f, 10.0f, 0.0f, 0.4f, 1.0f},
    {4.0f, 0.7f, 0.2f, 5.0f, 10.0f, 1.0f, 0.3f, 0.3f},
    {4.0f, 0.7f, 0.2f, 5.0f, 10.0f, 0.0f, 0.0f, 1.0f},
};

float CPlayerPed::ControlButtonSprint(eSprintType nSprintType)
{
    if (GetPlayerData() == NULL)
        return 0.0f;

    CPad *pPad = GetPadFromPlayer();
    bool bCanSprint = true;

    if (GetPlayerData()->m_bPlayerSprintDisabled ||
        (GetPlayerData()->m_fSprintControlCounter <= 0.0f && GetPlayerData()->m_fSprintEnergy <= 0.0f))
        bCanSprint = false;

    if (bCanSprint && pPad->SprintJustDown() == true)
    {
        GetPlayerData()->m_fSprintControlCounter =
            CMaths::Min(PLAYER_SPRINT_SET[nSprintType].fMaxLimit,
                        GetPlayerData()->m_fSprintControlCounter + PLAYER_SPRINT_SET[nSprintType].fTapAdd);
    }
    else if (bCanSprint && pPad->GetSprint(nSprintType) == true)
    {
        GetPlayerData()->m_fSprintControlCounter =
            CMaths::Max(1.0f, GetPlayerData()->m_fSprintControlCounter -
                                  PLAYER_SPRINT_SET[nSprintType].fHoldSub * CTimer::GetTimeStep());
    }
    else if (GetPlayerData()->m_fSprintControlCounter > 0.0f)
    {
        GetPlayerData()->m_fSprintControlCounter =
            CMaths::Max(GetPlayerData()->m_fSprintControlCounter -
                            PLAYER_SPRINT_SET[nSprintType].fReleaseSub * CTimer::GetTimeStep(),
                        0.0f);
    }

    float fSprintMult = 0.0f;
    float fUseEnergyMult = 1.0f;

    if (GetPlayerData()->m_fSprintControlCounter > PLAYER_SPRINT_SET[nSprintType].fThreshhold)
    {
        fSprintMult = GetPlayerData()->m_fSprintControlCounter / PLAYER_SPRINT_SET[nSprintType].fThreshhold;
        fUseEnergyMult = PLAYER_SPRINT_SET[nSprintType].fEnergyRateBashing;
    }
    else if (GetPlayerData()->m_fSprintControlCounter > 0.0f && bCanSprint)
    {
        fSprintMult = 1.0f;
        fUseEnergyMult = PLAYER_SPRINT_SET[nSprintType].fEnergyRateStd;
    }

    if (FindPlayerVehicle(-1, false) || pPad->GetPedWalkLeftRight() || pPad->GetPedWalkUpDown())
    {
        if (fSprintMult > 0.0f)
        {
            if (HandleSprintEnergy(true, fUseEnergyMult))
                return 1.0f + CMaths::Max(0.0f, fSprintMult - 1.0f) * PLAYER_SPRINT_SET[nSprintType].fResultMult;
            GetPlayerData()->m_fSprintControlCounter = 0.0f;
        }
    }
    return 0.0f;
}

float CPlayerPed::GetButtonSprintResults(eSprintType nSprintType)
{
    if (GetPlayerData()->m_fSprintControlCounter > PLAYER_SPRINT_THRESHOLD)
        return 1.0f + PLAYER_SPRINT_SET[nSprintType].fResultMult *
                          CMaths::Max(0.0f, GetPlayerData()->m_fSprintControlCounter / PLAYER_SPRINT_THRESHOLD - 1.0f);
    else if (GetPlayerData()->m_fSprintControlCounter > 0.0f)
        return 1.0f;
    return 0.0f;
}

void CPlayerPed::ResetPlayerBreath()
{
    GetPlayerData()->m_fBreath = CStats::GetFatAndMuscleModifier(STAT_MODIFIER_BREATH_UNDERWATER);
    GetPlayerData()->m_bRequireHandleBreath = false;
}

void CPlayerPed::HandlePlayerBreath(bool bUnderwater, float fRate)
{
    if (bUnderwater == true && !CCheat::IsCheatActive(CCheat::SCUBA_CHEAT))
    {
        float ts = CTimer::GetTimeStep() * fRate;
        if (GetPlayerData()->m_fBreath > 0.0f && m_nPedFlags.bDrownsInWater)
            GetPlayerData()->m_fBreath = CMaths::Max(0.0f, GetPlayerData()->m_fBreath - ts);
        else
            CWeapon::GenerateDamageEvent(this, this, WEAPONTYPE_DROWNING, (int32)(ts * 3.0f), PED_SPHERE_CHEST, 0);
    }
    else if (IsAlive() == true)
    {
        if (GetPlayerData()->m_fBreath < CStats::GetFatAndMuscleModifier(STAT_MODIFIER_BREATH_UNDERWATER))
            GetPlayerData()->m_fBreath += 2.0f * fRate * CTimer::GetTimeStep();
    }
    GetPlayerData()->m_bRequireHandleBreath = false;
}
