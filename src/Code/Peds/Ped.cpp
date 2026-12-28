// Code/Peds/Ped.cpp (chunk #154), in the original's function order (definitions follow the original's DWARF lines,
// and the order the functions are first referenced in matches its .text order).
#include "Ped.h"
#include "PedGroup.h"
#include "PedIntelligence.h"
#include "PlayerPed.h"
#include "PedType.h"
#include "pedplacement.h"
#include "PopCycle.h"
#include "copped.h"
#include "population.h"
#include "../Animation/AnimManager.h"
#include "../Animation/AnimBlendAssociation.h"
#include "../Animation/AnimBlendClumpData.h"
#include "../Animation/RpAnimBlend.h"
#include "../Audio/PC/GlobalSpeechContexts.h"
#include "../Collision/ColPoint.h"
#include "../Collision/Collision.h"
#include "../Collision/ColTriangle.h"
#include "../Collision/TempColModels.h"
#include "../Task/TaskAttack.h"
#include "../Control/cheat.h"
#include "../Control/conversations.h"
#include "../Control/script.h"
#include "../Core/Camera.h"
#include "../Core/Fire.h"
#include "../Core/General.h"
#include "../Effects/fxManager.h"
#include "../Core/Pad.h"
#include "../Core/Pools.h"
#include "../Core/Stats.h"
#include "../Core/SurfaceTable.h"
#include "../Core/player.h"
#include "../Core/World.h"
#include "../FrontEnd/Radar.h"
#include "../ModelInfo/ModelInfo.h"
#include "../Objects/Object.h"
#include "../Objects/ObjectData.h"
#include "../ModelInfo/PedModelInfo.h"
#include "../Renderer/PostEffects.h"
#include "../Renderer/Streaming.h"
#include "../Renderer/specialfx.h"
#include "../RwStuff/VisibilityPlugins.h"
#include "../RwStuff/handy.h"
#include "../Event/Events.h"
#ifdef SAMP_BUILD
#include "../../../port/samp/samp_engine_hooks.h"
#endif
#include "../Task/TaskAnims.h"
#include "../Task/TaskBasic.h"
#include "../Task/TaskJumpFall.h"
#include "../Task/TaskSecondary.h"
#include "../Task/TaskCarUtils.h"
#include "../Task/cover.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Vehicles/Automobile.h"
#include "../Vehicles/Bike.h"
#include "../Vehicles/Bmx.h"
#include "../Vehicles/handlingMgr.h"
#include "../Vehicles/Vehicle.h"
#include "../Weapons/WeaponInfo.h"
#include "../Core/TimeCycle.h"
#include "../Effects/fx.h"
#include "../Audio/AudioEngine.h"
#include "../Task/TaskPlayer.h"
#include "../Vehicles/Floater.h"
#include "../Vehicles/WaterLevel.h"
#include "../Task/TaskPlayer.h"
#include "../Task/TaskCar.h"
#include "../Core/TimeCycle.h"
#include "../Renderer/Shadows.h"
#include "../Renderer/RealTimeShadow.h"
#include "../Renderer/windmodifiers.h"
#include "../Renderer/zonecull.h"
#include "../Core/KeyGen.h"
#include "../Clothes/clothes.h"
#include "../Effects/fx.h"
#include "../Effects/fxSystem.h"
#include "../Effects/fxUtils.h"
#include "../Renderer/weather.h"
#include "../Core/Game.h"
#include "../ModelInfo/ClumpModelInfo.h"
#include "../Collision/ColModel.h"
#include "../FrontEnd/MobileSettings.h"
#include "../Core/Haptics.h"
#include "../Core/localisation.h"
#include "../Audio/PC/GameAudioEvents.h"
#include "../Renderer/color.h"
#include "../Vehicles/WaterLevel.h"
#include "../Core/ModelIds.h"

// Name ours, not the original's (unconfirmed): m_fHitHeadHeight with no head collision recorded
#define PED_NO_HIT_HEAD_HEIGHT 99999.99f

// names ours, not the original's (unconfirmed)
#define PED_RICH_CHANCE 3  // percent chance a ped carries PED_RICH_MONEY
#define PED_RICH_MONEY 400
#define INTERIOR_MIN_Z 950.0f  // the player this high up is in an interior
#define PED_FADE_OUT_STEP 8  // a fading ped's alpha falls this much a frame
#define PED_FADE_IN_STEP 16  // and rises this much otherwise
#define PLAYER_WETTING_WATER_COVER 50  // the player gets wetter while this much under water,
#define PLAYER_WETNESS_MAX 100  // up to this
#define PED_BLEEDING_DRAW_DIST_SQR 2500.0f  // a bleeding ped drips within this of the camera
#define PLAYER_LOOK_AGAIN_DELAY 2000  // ms after the player stops looking before it may look at something again
#define PED_LOOK_AGAIN_DELAY 4000  // and other peds
#define PED_BUOYANCY 1.1f  // ProcessBuoyancy's buoyancy constant
#define PED_DEAD_BUOYANCY 1.8f  // that of a dying or dead ped

#define DEGTORAD(x) ((x) * PI / 180.0f)

int32 CPed::nCloseBlockedLosWaitTime = 1500;
int32 CPed::nFarBlockedLosWaitTime = 3000;
uint16 CPed::m_sGunFlashBlendStart = 10000;
uint16 CPed::m_sGunFlashBlendOutRate = 10;

static CVector vecVehicleSeatPosOffset(0.0f, 0.0f, -0.5f);
static CColPoint aTempPedColPts[32];

extern "C" bool8 g_bUsingAnimViewer;  // Core/Main.cpp

CVector vecTestTemp(-1.0f, -1.0f, -1.0f);

float fTempBikeY = 0.7f;
float fTempBikeZ = 0.65f;

CVector aStdBonePosisions[303] = {
    CVector(0.0f, 0.0f, 0.0f),   CVector(0.0f, 0.0f, 0.0f),   CVector(0.0f, 0.0f, 0.0f),   CVector(0.0f, 0.0f, 0.4f),
    CVector(0.0f, 0.0f, 0.6f),   CVector(0.0f, 0.0f, 0.7f),   CVector(0.0f, 0.0f, 0.8f),   CVector(0.0f, 0.0f, 0.8f),
    CVector(0.0f, 0.0f, 0.7f),   CVector(0.1f, 0.0f, 0.6f),   CVector(0.2f, 0.0f, 0.6f),   CVector(0.2f, 0.0f, 0.4f),
    CVector(0.2f, 0.0f, 0.0f),   CVector(0.2f, 0.0f, 0.0f),   CVector(0.2f, 0.0f, 0.0f),   CVector(-0.1f, 0.0f, 0.6f),
    CVector(-0.2f, 0.0f, 0.6f),  CVector(-0.2f, 0.0f, 0.4f),  CVector(-0.2f, 0.0f, 0.0f),  CVector(-0.2f, 0.0f, 0.0f),
    CVector(-0.2f, 0.0f, 0.0f),  CVector(-0.1f, 0.0f, -0.3f), CVector(-0.1f, 0.0f, -0.5f), CVector(-0.1f, 0.0f, -0.9f),
    CVector(-0.1f, 0.0f, -0.9f), CVector(0.1f, 0.0f, -0.3f),  CVector(0.1f, 0.0f, -0.5f),  CVector(0.1f, 0.0f, -0.9f),
    CVector(0.1f, 0.0f, -0.9f),  CVector(0.0f, 0.0f, 0.2f),   CVector(0.1f, 0.0f, 0.5f),   CVector(-0.1f, 0.0f, 0.5f),
};

CPed::CPed(uint32 pedType)
    : m_extractedVelocity(0.0f, 0.0f),
      m_acquaintances(),
      m_ik(this),
      m_nHealth(100.0f),
      m_nMaxHealth(100.0f),
      m_nArmour(0.0f),
      m_nPedType(pedType)
{
    SetTypePed();
    m_nPhysicalFlags.bPedPhysics = true;
    SetUsesCollisionRecords(true);

    CharCreatedBy = RANDOM_CHAR;
    m_pMyVehicle = NULL;
    m_nAntiSpazTimer = 0;
    m_nUnconsciousTimer = m_nLookTimer = m_nAttackTimer = m_nTimeOfDeath = 0;
    m_vecCurrentVelocity = CVector2D(0.0f, 0.0f);
    m_fCurrentHeading = 0.0f;
    m_fHeadingChangeRate = 15.0f;
    m_fHeadingChangeRateAccel = 0.1f;
    m_fDesiredHeading = 0.0f;
    m_pGroundPhysical = NULL;
    m_vecGroundOffset = CVector(0.0f, 0.0f, 0.0f);
    m_vecGroundNormal = CVector(0.0f, 0.0f, 1.0f);
    m_nShootRate = 40;
    m_pAccident = NULL;
    m_pNOCollisionVehicle = NULL;
    m_nPedState = PED_IDLE;
    m_eMoveState = PEDMOVE_STILL;
    m_eMoveStateAnim = PEDMOVE_NONE;
    m_pFire = NULL;
    FireDamageMultiplier = 1.0f;
    m_pEntLockOnTarget = NULL;
    m_pEntMagnetizeTarget = NULL;
    m_pEntLookEntity = NULL;
    m_fLookHeading = 0.0f;
    m_pEntityStandingOn = NULL;
    m_fHitHeadHeight = PED_NO_HIT_HEAD_HEIGHT;
    m_fMass = 70.0f;
    m_fTurnMass = 100.0f;
    m_fAirResistance = 0.4f / m_fMass;
    m_fElasticity = 0.05f;
    m_nLimbRemoveIndex = -1;

    m_nPedFlags.bIsStanding = false;
    m_nPedFlags.bWasStanding = false;
    m_nPedFlags.bIsLooking = false;
    m_nPedFlags.bIsRestoringLook = false;
    m_nPedFlags.bIsAimingGun = false;
    m_nPedFlags.bIsRestoringGun = false;
    m_nPedFlags.bCanPointGunAtTarget = false;
    m_nPedFlags.bIsTalking = false;
    m_nPedFlags.bInVehicle = false;
    m_nPedFlags.bIsInTheAir = false;
    m_nPedFlags.bIsLanding = false;
    m_nPedFlags.bHitSomethingLastFrame = false;
    m_nPedFlags.bIsNearCar = false;
    m_nPedFlags.bRenderPedInCar = true;
    m_nPedFlags.bUpdateAnimHeading = false;
    m_nPedFlags.bRemoveHead = false;
    m_nPedFlags.bFiringWeapon = false;
    m_nPedFlags.bHasACamera = (CGeneral::GetRandomNumber() & 3) == 0;
    m_nPedFlags.bPedIsBleeding = false;
    m_nPedFlags.bStopAndShoot = false;
    m_nPedFlags.bIsPedDieAnimPlaying = false;
    m_nPedFlags.bStayInSamePlace = false;
    m_nPedFlags.bKindaStayInSamePlace = false;
    m_nPedFlags.bBeingChasedByPolice = false;
    m_nPedFlags.bNotAllowedToDuck = false;
    m_nPedFlags.bCrouchWhenShooting = false;
    m_nPedFlags.bIsDucking = false;
    m_nPedFlags.bGetUpAnimStarted = false;
    m_nPedFlags.bDoBloodyFootprints = false;
    m_nPedFlags.bDontDragMeOutCar = false;
    m_nPedFlags.bStillOnValidPoly = false;
    m_nPedFlags.bAllowMedicsToReviveMe = true;
    m_nPedFlags.bResetWalkAnims = false;
    m_nPedFlags.bOnBoat = false;
    m_nPedFlags.bBusJacked = false;
    m_nPedFlags.bFadeOut = false;
    m_nPedFlags.bKnockedUpIntoAir = false;
    m_nPedFlags.bHitSteepSlope = false;
    m_nPedFlags.bCullExtraFarAway = false;
    m_nPedFlags.bTryingToReachDryLand = false;
    m_nPedFlags.bCollidedWithMyVehicle = false;
    m_nPedFlags.bRichFromMugging = false;
    m_nPedFlags.bChrisCriminal = false;
    m_nPedFlags.bShakeFist = false;
    m_nPedFlags.bNoCriticalHits = false;
    m_nPedFlags.bHasAlreadyBeenRecorded = false;
    m_nPedFlags.bUpdateMatricesRequired = false;
    m_nPedFlags.bFleeWhenStanding = false;
    m_nPedFlags.bMiamiViceCop = false;
    m_nPedFlags.bMoneyHasBeenGivenByScript = false;
    m_nPedFlags.bHasBeenPhotographed = false;
    m_nPedFlags.bIsDrowning = false;
    m_nPedFlags.bDrownsInWater = true;
    m_nPedFlags.bHeadStuckInCollision = false;
    m_nPedFlags.bDeadPedInFrontOfCar = false;
    m_nPedFlags.bStayInCarOnJack = false;
    m_nPedFlags.bDontFight = false;
    m_nPedFlags.bDoomAim = true;
    m_nPedFlags.bCanBeShotInVehicle = true;
    m_nPedFlags.bPushedAlongByCar = false;
    m_nPedFlags.bNeverEverTargetThisPed = false;
    m_nPedFlags.bThisPedIsATargetPriority = false;
    m_nPedFlags.bCrouchWhenScared = false;
    m_nPedFlags.bKnockedOffBike = false;
    m_nPedFlags.bDonePositionOutOfCollision = false;
    m_nPedFlags.bDontRender = false;
    m_nPedFlags.bHasBeenAddedToPopulation = false;
    m_nPedFlags.bHasJustLeftCar = false;
    m_nPedFlags.bIsInDisguise = false;
    m_nPedFlags.bDoesntListenToPlayerGroupCommands = false;
    m_nPedFlags.bIsBeingArrested = false;
    m_nPedFlags.bHasJustSoughtCover = false;
    m_nPedFlags.bKilledByStealth = false;
    m_nPedFlags.bDoesntDropWeaponsWhenDead = false;
    m_nPedFlags.bCalledPreRender = false;
    m_nPedFlags.bBloodPuddleCreated = false;
    m_nPedFlags.bPartOfAttackWave = false;
    m_nPedFlags.bClearRadarBlipOnDeath = false;
    m_nPedFlags.bNeverLeavesGroup = false;
    m_nPedFlags.bTestForBlockedPositions = false;
    m_nPedFlags.bRightArmBlocked = false;
    m_nPedFlags.bLeftArmBlocked = false;
    m_nPedFlags.bDuckRightArmBlocked = false;
    m_nPedFlags.bMidriffBlockedForJump = false;
    m_nPedFlags.bFallenDown = false;
    m_nPedFlags.bUseAttractorInstantly = false;
    m_nPedFlags.bDontAcceptIKLookAts = false;
    m_nPedFlags.bHasAScriptBrain = false;
    m_nPedFlags.bWaitingForScriptBrainToLoad = false;
    m_nPedFlags.bHasGroupDriveTask = false;
    m_nPedFlags.bCanExitCar = true;
    m_nPedFlags.CantBeKnockedOffBike = KNOCKOFFBIKE_DEFAULT;
    m_nPedFlags.bIsCached = false;
    m_nPedFlags.bPushOtherPeds = false;
    m_nPedFlags.bHasBulletProofVest = false;
    m_nPedFlags.bUsingMobilePhone = false;
    m_nPedFlags.bUpperBodyDamageAnimsOnly = false;
    m_nPedFlags.bStuckUnderCar = false;
    m_nPedFlags.bKeepTasksAfterCleanUp = false;
    m_nPedFlags.bIgnoreHeightCheckOnGotoPointTask = false;
    m_nPedFlags.bForceDieInCar = false;
    m_nPedFlags.bCheckColAboveHead = false;
    m_nPedFlags.bIgnoreWeaponRange = false;
    m_nPedFlags.bDruggedUp = false;
    m_nPedFlags.bWantedByPolice = false;
    m_nPedFlags.bSignalAfterKill = true;
    m_nPedFlags.bCanClimbOntoBoat = false;
    m_nPedFlags.bPedHitWallLastFrame = false;
    m_nPedFlags.bIgnoreHeightDifferenceFollowingNodes = false;
    m_nPedFlags.bMoveAnimSpeedHasBeenSetByTask = false;
    m_nPedFlags.bGetOutUpsideDownCar = true;
    m_nPedFlags.bJustGotOffTrain = false;
    m_nPedFlags.bDeathPickupsPersist = false;
    m_nPedFlags.bTestForShotInVehicle = false;

    m_PedWeaponAudioEntity.Initialise(this);
    m_PedAudioEntity.Initialise(this);

    m_acquaintances = CPedType::GetPedTypeAcquaintances(GetPedType());

    m_nCurrentWeapon = WEAPONSLOT_TYPE_UNARMED;
    m_eStoredWeapon = WEAPONTYPE_UNIDENTIFIED;
    m_eDelayedWeapon = WEAPONTYPE_UNIDENTIFIED;

    for (int loop = 0; loop < PED_NUM_WEAPON_SLOTS; loop++)
    {
        m_WeaponSlots[loop].m_eWeaponType = WEAPONTYPE_UNARMED;
        m_WeaponSlots[loop].m_eState = WEAPONSTATE_READY;
        m_WeaponSlots[loop].m_nAmmoInClip = 0;
        m_WeaponSlots[loop].m_nAmmoTotal = 0;
        m_WeaponSlots[loop].m_nTimer = 0;
    }

    m_nWeaponSkill = WEAPONSKILL_STD;
    m_nExtraMeleeCombo = MCOMBO_UNARMED_1;
    m_nExtraMeleeComboFlags = 0;

    GiveWeapon(WEAPONTYPE_UNARMED, 0, false);

    SetShootingAccuracy(60);

    LastDamagedWeaponType = -1;
    pLastDamageEntity = NULL;
    LastDamagedTime = 0;
    m_pAttachToEntity = NULL;
    m_nOriginalWeaponAmmo = 0;

    m_storedCollPoly.bValidPolyStored = false;
    m_distTravelledSinceLastHeightCheck = 0.0f;

    WeaponModelInHand = -1;
    m_MoneyCarried = 0;

    BleedingFrames = 0;

    DontUseSmallerRemovalRange = 0;

    m_pMyAccidentVehicle = NULL;

    m_pWeaponClump = NULL;
    m_pWeaponFlashFrame = NULL;
    m_pGogglesClump = NULL;
    m_pbGogglesEffect = NULL;
    m_nGunFlashBlendAmount = 0;
    m_nGunFlashBlendOutRate = 0;
    m_nGunFlashBlendAmount2 = 0;
    m_nGunFlashBlendOutRate2 = 0;

    m_pCoverPoint = NULL;
    m_pLastEntryExit = NULL;

    LastTalkSfx = -1;

    m_pPedIntelligence = new CPedIntelligence(this);
    m_pPlayerData = NULL;

    if (!IsPlayer())
        GetPedIntelligence()->AddTaskSecondaryFacialComplex(new CTaskComplexFacial);

    GetPedIntelligence()->AddTaskDefault(new CTaskSimpleStandStill(0, true, false, 8.0f), false);
    m_wobble = 0.0f;

    fRemoveRangeMultiplier = 1.0f;
    StreamedScriptBrainToLoad = -1;

    CPopulation::UpdatePedCount(this, false);

    m_nPedFlags.bHasBeenRendered = false;
    m_nPedFlags.bIsDyingStuck = false;

    if (CCheat::IsCheatActive(CCheat::EVERYBODYATTACKSPLAYER_CHEAT) && !IsPlayer())
    {
        m_acquaintances.SetAsAcquaintance(ACQUAINTANCE_TYPE_PED_HATE, CPedType::GetPedFlag(PEDTYPE_PLAYER1));
        CEventAcquaintancePedHate event(FindPlayerPed(-1));
        event.SetResponseTaskType(CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT);
        GetPedIntelligence()->AddEvent(event, false);
    }
}

CPed::~CPed()
{
    if (m_nPedFlags.bWaitingForScriptBrainToLoad)
    {
        CStreaming::SetMissionDoesntRequireScript(
            CTheScripts::ScriptsForBrains.ScriptBrainArray[StreamedScriptBrainToLoad].StreamedScriptIndex);
        m_nPedFlags.bWaitingForScriptBrainToLoad = false;
        CTheScripts::RemoveFromWaitingForScriptBrainArray(this, StreamedScriptBrainToLoad);
        StreamedScriptBrainToLoad = -1;
    }

    CWorld::Remove(this);

    CRadar::ClearBlipForEntity(BLIPTYPE_CHAR, CPools::GetPedPool().GetIndex(this));

    CConversations::RemoveConversationForPed(this);

    TIDYREF(m_pMyVehicle, (CEntity **)&m_pMyVehicle);
    m_pMyVehicle = NULL;

    if (m_pFire)
        m_pFire->Extinguish();

    ReleaseCoverPoint();

    ClearWeapons();

    // unconfirmed: the original's lines 532-537 left no code, and UpdateStatLeavingVehicle (empty, defined at line
    // 9001) comes right after ClearWeapons in the original's function order, so this destructor refers to it here
    // (whether under a condition isn't known)
    UpdateStatLeavingVehicle();

    if (m_nPedFlags.bMiamiViceCop)
        CPopulation::NumMiamiViceCops--;

    CPopulation::UpdatePedCount(this, true);

    m_PedSpeechAudioEntity.Terminate();
    m_PedWeaponAudioEntity.Terminate();
    m_PedAudioEntity.Terminate();

    if (m_pPedIntelligence)
        delete m_pPedIntelligence;

    if (m_pEntLookEntity)
        m_pEntLookEntity->CleanUpOldReference(&m_pEntLookEntity);
}

void *CPed::operator new(size_t nSize)
{
    return CPools::GetPedPool().New();
}

void *CPed::operator new(size_t nSize, int32 index)
{
    return CPools::GetPedPool().New(index);
}

void CPed::operator delete(void *pVoid)
{
    CPools::GetPedPool().Delete((CPed *)pVoid);
}

void CPed::operator delete(void *pVoid, int32 index)
{
    CPools::GetPedPool().Delete((CPed *)pVoid);
}

void CPed::Initialise()
{
    CPedType::Initialise();
    CCarEnterExit::SetAnimOffsetForEnterOrExitVehicle();
}

void CPed::SetCharCreatedBy(const UInt8 a)
{
    CharCreatedBy = a;
    SetPedDefaultDecisionMaker();
    if (CharCreatedBy == MISSION_CHAR)
    {
        GetPedIntelligence()->SetSeeingRange(CPedIntelligence::ms_fSenseRangeOfMissionPeds);
        GetPedIntelligence()->SetHearingRange(CPedIntelligence::ms_fSenseRangeOfMissionPeds);
        if (!IsPlayer())
            GetPedIntelligence()->SetInformRespectedFriends(0.0f, 0);
    }
}

void CPed::SetModelIndex(uint32 index)
{
    m_nFlags.bIsVisible = true;

    CEntity::SetModelIndex(index);

    RpAnimBlendClumpInit((RpClump *)m_pRwObject);

    RpAnimBlendClumpFillFrameArray((RpClump *)m_pRwObject, m_aPedFrames);

    CPedModelInfo *pModelInfo = (CPedModelInfo *)CModelInfo::GetModelInfo(m_nModelIndex);
    SetPedStats(pModelInfo->GetDefaultPedStats());
    m_fHeadingChangeRate = m_pPedStats->m_fMaxHeadingChange;

    SetPedDefaultDecisionMaker();

    if (CPopCycle::IsPedInGroup(GetModelIndex(), POPCYCLE_GROUP_BUSINESS) ||
        CPopCycle::IsPedInGroup(GetModelIndex(), POPCYCLE_GROUP_CASUAL_RICH))
        m_MoneyCarried = CGeneral::GetRandomNumber() % 50 + 20;
    else
        m_MoneyCarried = CGeneral::GetRandomNumber() % 25;

    if (CGeneral::GetRandomNumberInRange(0, 100) < PED_RICH_CHANCE)
        m_MoneyCarried = PED_RICH_MONEY;

    m_motionAnimGroup = pModelInfo->GetMotionAnimGroup();
    CAnimManager::AddAnimation((RpClump *)m_pRwObject, m_motionAnimGroup, ANIM_STD_IDLE);

    if (!CanUseTorsoWhenLooking())
        m_ik.SetFlag(PEDIK_TORSO_USED);

    (*RPANIMBLENDCLUMPDATA(m_pRwObject))->SetVelocityPtr(&m_extractedVelocity.x);

    if (pModelInfo->GetHitColModel() == NULL)
        pModelInfo->CreateHitColModelSkinned((RpClump *)m_pRwObject);

    UpdateRpHAnim();
}

void CPed::SetPedStats(ePedStats nIndex)
{
    m_pPedStats = CPedStats::GetPedStatInfo(nIndex);
}

void CPed::SetPedDefaultDecisionMaker()
{
    // the DWARF records an inlined GetPedIntelligence only for the last call
    if (IsPlayer())
        m_pPedIntelligence->SetPedDecisionMakerType(CDecisionMakerTypes::PLAYER_DECISION_MAKER);
    else if (CharCreatedBy != MISSION_CHAR)  // the line table: the stats' decision maker (line 696) before -1 (700)
        m_pPedIntelligence->SetPedDecisionMakerType(m_pPedStats->m_iDefaultDecisionMaker);
    else
        GetPedIntelligence()->SetPedDecisionMakerType(CDecisionMakerTypes::DEFAULT_DECISION_MAKER);
}

void CPed::Update()
{
}

void CPed::DeleteRwObject()
{
    CEntity::DeleteRwObject();
}

bool CPed::CanSeeEntity(CEntity *pEntity, float viewAngle)
{
    float fViewAngle, fHeadingAngle, AngleDiff;

    fViewAngle = CGeneral::GetAngleBetweenPoints(pEntity->GetPosition().x, pEntity->GetPosition().y, GetPosition().x,
                                                 GetPosition().y) *
                 PI / 180.0f;
    if (fViewAngle > TWOPI)
    {
        fViewAngle -= TWOPI;
    }
    else if (fViewAngle < 0.0f)
    {
        fViewAngle += TWOPI;
    }

    fHeadingAngle = m_fCurrentHeading;
    if (fHeadingAngle > TWOPI)
    {
        fHeadingAngle -= TWOPI;
    }
    else if (fHeadingAngle < 0.0f)
    {
        fHeadingAngle += TWOPI;
    }

    AngleDiff = fabsf(fViewAngle - fHeadingAngle);

    return AngleDiff < viewAngle || AngleDiff > TWOPI - viewAngle;
}

// From the line table: every test is `if(!CheckCollision() && CWorld::GetIsLineOfSightClear(...))` (CheckCollision at
// column 7 or 8, `&&` at 24/25), with `bDone = true` (and `break` in the loop) as the body; the vehicle's speeds are
// reset when `GetBaseVehicleType() != BIKE || bUseNodes` (1189:60). The bike's other door is a separate
// `if(!bDone && pTestVehicle->GetBaseVehicleType()==VEHICLE_TYPE_BIKE && (nDoor==CAR_DOOR_LF || nDoor==CAR_DOOR_LR))`
// at two tabs (its second `&&` at 1041:70, the `||` at 93: the `==`s are written without spaces), not an `else if`:
// the read of bDone is what keeps the bike block's join (and its `cmp; movne #1` at the closing brace, 1055:3) apart
// from the on-its-side tail.
bool CPed::PositionPedOutOfCollision(int nDoor, CVehicle *pVehicle, bool bUseNodes)
{
    CVehicle *pTestVehicle;

    if (pVehicle)
        pTestVehicle = pVehicle;
    else
        pTestVehicle = m_pMyVehicle;

    if (pTestVehicle == NULL)
        return false;
    if (m_nPedFlags.bDonePositionOutOfCollision)
        return true;

    bool bDone = false;
    CColModel &ColModel = pTestVehicle->GetColModel();
    CVector vecCarPosition = pTestVehicle->GetPosition();
    CVector vecOrigPedPos = GetPosition();
    CVector vecTestPedPos = vecOrigPedPos;
    CVector vecZero(0.0f, 0.0f, 0.0f);
    bool bUsesCollision = GetUsesCollision();

    CWorld::pIgnoreEntity = pTestVehicle;
    SetUsesCollision(false);
    m_nPhysicalFlags.bForceHitReturnFalse = true;
    m_vecMoveSpeed = vecZero;

    if (pTestVehicle->IsOnItsSide() && pTestVehicle->GetBaseVehicleType() != VEHICLE_TYPE_BIKE)
    {
        vecTestPedPos = vecCarPosition;
        vecTestPedPos.z += ColModel.GetBoundBox().m_vecMax.x + 1.0f;
        SetPosition(vecTestPedPos);
        if (!CheckCollision() &&
            CWorld::GetIsLineOfSightClear(vecCarPosition, vecTestPedPos, true, false, false, true, false, false, false))
            bDone = true;
    }
    else if (nDoor != 0)
    {
        vecTestPedPos = CCarEnterExit::GetPositionToOpenCarDoor(*pTestVehicle, nDoor);
        SetPosition(vecTestPedPos);
        if (!CheckCollision() &&
            CWorld::GetIsLineOfSightClear(vecCarPosition, vecTestPedPos, true, false, false, true, false, false, false))
            bDone = true;

        if (!bDone && pTestVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE &&
            (nDoor == CAR_DOOR_LF || nDoor == CAR_DOOR_LR))
        {
            int nOtherDoor = CAR_DOOR_RF;
            if (nDoor == CAR_DOOR_LR)
                nOtherDoor = CAR_DOOR_RR;

            vecTestPedPos = CCarEnterExit::GetPositionToOpenCarDoor(*pTestVehicle, nOtherDoor);
            SetPosition(vecTestPedPos);
            if (!CheckCollision() && CWorld::GetIsLineOfSightClear(vecCarPosition, vecTestPedPos, true, false, false,
                                                                   true, false, false, false))
                bDone = true;
        }
    }

    float fCarWidth = ColModel.GetBoundBox().m_vecMin.x - 0.355f;
    float fUpDiff = CMaths::Max(ColModel.GetBoundBox().m_vecMax.z, -ColModel.GetBoundBox().m_vecMin.z);
    fCarWidth += fUpDiff * CMaths::Abs(pTestVehicle->GetMatrix().GetRight().z);

    if (nDoor == CAR_DOOR_RF || nDoor == CAR_DOOR_RR)
        fCarWidth = ColModel.GetBoundBox().m_vecMax.x + 0.355f;

    if (!bDone)
    {
        float fCurrentSide = DotProduct(vecOrigPedPos - vecCarPosition, pTestVehicle->GetMatrix().GetRight());
        vecTestPedPos = vecOrigPedPos + (fCarWidth - fCurrentSide) * pTestVehicle->GetMatrix().GetRight();
        SetPosition(vecTestPedPos);
        if (!CheckCollision() &&
            CWorld::GetIsLineOfSightClear(vecCarPosition, vecTestPedPos, true, false, false, true, false, false, false))
            bDone = true;
    }

    if (!bDone)
    {
        float fStartY = ColModel.GetBoundBox().m_vecMin.y;
        float fAddY = (ColModel.GetBoundBox().m_vecMax.y - fStartY) / 3.0f;
        for (int i = 0; i < 4; i++)
        {
            vecTestPedPos = vecCarPosition + fCarWidth * pTestVehicle->GetMatrix().GetRight() +
                            (fStartY + i * fAddY) * pTestVehicle->GetMatrix().GetForward();
            SetPosition(vecTestPedPos);
            if (!CheckCollision() && CWorld::GetIsLineOfSightClear(vecCarPosition, vecTestPedPos, true, false, false,
                                                                   true, false, false, false))
            {
                bDone = true;
                break;
            }
        }
    }

    if (!bDone)
    {
        vecTestPedPos =
            vecCarPosition + (ColModel.GetBoundBox().m_vecMin.y - 0.355f) * pTestVehicle->GetMatrix().GetForward();
        SetPosition(vecTestPedPos);
        if (!CheckCollision() &&
            CWorld::GetIsLineOfSightClear(vecCarPosition, vecTestPedPos, true, false, false, true, false, false, false))
            bDone = true;
    }

    if (!bDone)
    {
        vecTestPedPos =
            vecCarPosition + (ColModel.GetBoundBox().m_vecMax.y + 0.355f) * pTestVehicle->GetMatrix().GetForward();
        SetPosition(vecTestPedPos);
        if (!CheckCollision() &&
            CWorld::GetIsLineOfSightClear(vecCarPosition, vecTestPedPos, true, false, false, true, false, false, false))
            bDone = true;
    }

    if (!bDone)
    {
        vecTestPedPos = vecCarPosition - fCarWidth * pTestVehicle->GetMatrix().GetRight() +
                        ColModel.GetBoundBox().m_vecMin.y * pTestVehicle->GetMatrix().GetForward();
        SetPosition(vecTestPedPos);
        if (!CheckCollision() &&
            CWorld::GetIsLineOfSightClear(vecCarPosition, vecTestPedPos, true, false, false, true, false, false, false))
            bDone = true;
    }

    if (!bDone)
    {
        vecTestPedPos = vecCarPosition - fCarWidth * pTestVehicle->GetMatrix().GetRight() +
                        ColModel.GetBoundBox().m_vecMax.y * pTestVehicle->GetMatrix().GetForward();
        SetPosition(vecTestPedPos);
        if (!CheckCollision() &&
            CWorld::GetIsLineOfSightClear(vecCarPosition, vecTestPedPos, true, false, false, true, false, false, false))
            bDone = true;
    }

    if (!bDone && pTestVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR)
    {
        vecTestPedPos = vecCarPosition + ColModel.GetBoundBox().m_vecMax.z * pTestVehicle->GetMatrix().GetUp();
        vecTestPedPos.z += 1.0f;
        SetPosition(vecTestPedPos);
        if (!CheckCollision() &&
            CWorld::GetIsLineOfSightClear(vecCarPosition, vecTestPedPos, true, false, false, true, false, false, false))
            bDone = true;
    }

    CWorld::pIgnoreEntity = NULL;
    SetUsesCollision(bUsesCollision);
    m_nPhysicalFlags.bForceHitReturnFalse = false;

    if (bDone)
    {
        m_nPedFlags.bDonePositionOutOfCollision = true;
        m_vecMoveSpeed = vecZero;
        m_vecTurnSpeed = vecZero;

        if (pTestVehicle->GetBaseVehicleType() != VEHICLE_TYPE_BIKE || bUseNodes)
        {
            pTestVehicle->m_vecMoveSpeed = vecZero;
            pTestVehicle->m_vecTurnSpeed = vecZero;
            pTestVehicle->m_vecMoveSpeed.z = -0.05f;
        }
    }
    else if (bUseNodes)
    {
        CNodeAddress ResultPedNode = ThePaths.FindNodeClosestToCoors(
            vecCarPosition, 1 /* ped nodes */, PF_UNLIMITED_DIST, false, false, false, false, false);
        CNodeAddress ResultCarNode = ThePaths.FindNodeClosestToCoors(
            vecCarPosition, 0 /* car nodes */, PF_UNLIMITED_DIST, false, false, false, false, false);
        bool bNearestCoors = false;

        if (!ResultPedNode.IsEmpty())
        {
            vecTestPedPos = ThePaths.FindNodePointer(ResultPedNode)->GetCoors();
            bNearestCoors = true;
        }

        if (!ResultCarNode.IsEmpty())
        {
            if ((ThePaths.FindNodePointer(ResultCarNode)->GetCoors() - vecCarPosition).Magnitude2D() <
                (vecTestPedPos - vecCarPosition).Magnitude2D())
                vecTestPedPos = ThePaths.FindNodePointer(ResultCarNode)->GetCoors();
            bNearestCoors = true;
        }

        if (bNearestCoors)
        {
            CPedPlacement::FindZCoorForPed(&vecTestPedPos);
            SetPosition(vecTestPedPos);
            SetHeading(pTestVehicle->GetHeading());

            m_nPedFlags.bDonePositionOutOfCollision = true;
            m_vecMoveSpeed = vecZero;
            m_vecTurnSpeed = vecZero;
            pTestVehicle->m_vecTurnSpeed = vecZero;
            pTestVehicle->m_vecMoveSpeed = CVector(0.0f, 0.0f, 0.02f);
            bDone = true;
        }
    }

    return bDone;
}

// From the DWARF: fAmount is `= const 0.5`, nSteps `= const 15`, pCar starts at 0 (R9), line 1379 is
// `vecOldPosition = GetPosition();`, the (int) casts at 1405:23/1415:26. The best positions are uninitialised (the
// original never sets vecBestPositionCar.z, and one zero register fills every spilled undefined component); the non-car
// test (1403) and the car test (1413) are at five tabs with their bodies at six, under `if(pCar == NULL)`/`else`; the
// tail is `if(bFound || bFoundCar)` (1429:12) with its body at two tabs. vecDiff is dead, on line 1392: arm64 keeps
// that inlined operator-'s vector.h:114 loads of vecPosition (armv7's by-value copy reloads it, so its DWARF has no
// trace). It's the only reader of vecOldPosition, which is why the y load carries 1379:17 although 1381:34 is the `-`
// after `GetPosition().y`. The 999s are assignments, not initialisers: the DIEs list fBestDistance* before nSteps
// (DBG_VALUEs for constants come out in reverse), and bFoundCar is set last (its location changes after
// fBestDistanceCar's).
bool CPed::PositionAnyPedOutOfCollision()
{
    CVector vecPosition, vecOldPosition, vecDiff;
    CVector vecBestPosition, vecBestPositionCar;
    int fBestDistance, fBestDistanceCar;
    float fAmount = 0.5f, fDistance;
    bool bFound = false;
    bool bFoundCar = false;
    int nSteps = 15;
    CEntity *pCar = NULL;

    fBestDistance = 999;
    fBestDistanceCar = 999;

    vecOldPosition = GetPosition();

    vecPosition.y = GetPosition().y - 3.5f;
    vecPosition.z = GetPosition().z;

    for (int y = 0; y < nSteps; y++)
    {
        vecPosition.x = GetPosition().x - 3.5f;

        for (int x = 0; x < nSteps; x++)
        {
            CPedPlacement::FindZCoorForPed(&vecPosition);

            vecDiff = vecPosition - vecOldPosition;

            if (!CWorld::TestSphereAgainstWorld(vecPosition, 0.6f, this, true, false, false, true, false, false))
            {
                fDistance = (vecPosition - GetPosition()).MagnitudeSqr();
                pCar = CWorld::TestSphereAgainstWorld(vecPosition, 0.6f, this, false, true, false, false, false, false);
                if (pCar == NULL)
                {
                    if (fDistance < fBestDistance)
                    {
                        fBestDistance = (int)fDistance;
                        vecBestPosition = vecPosition;
                        bFound = true;
                    }
                }
                else
                {
                    if (fDistance < fBestDistanceCar)
                    {
                        fBestDistanceCar = (int)fDistance;
                        vecBestPositionCar = vecPosition;
                        bFoundCar = true;
                    }
                }
            }

            vecPosition.x += fAmount;
        }

        vecPosition.y += fAmount;
    }

    if (bFound || bFoundCar)
    {
        if (bFound)
            SetPosition(vecBestPosition);
        else
        {
            CVector bBoxVMax = pCar->GetColModel().GetBoundBox().m_vecMax;
            vecBestPositionCar.z += bBoxVMax.z;
            SetPosition(vecBestPositionCar);
        }
        return true;
    }
    return false;
}

// The line table's columns give the enclosing if (line 1468:
// `if(bForTargetingPurposes || (fDotProduct >= 0.0f) && vec2DTargetEntity.Magnitude() < 40.0f)`) and each arm's
// call un-negated (lines 1487 and 1497, column 7: `\t\t\tif(CWorld::ProcessLineOfSight(`): a hit returns false from
// the arm and the scope ends with `return true`, so each call branches straight to the return with a 0 the original
// keeps in r4 (branch folding merges the two calls after register allocation).
bool CPed::OurPedCanSeeThisEntity(CEntity *pEntity, bool bForTargetingPurposes)
{
    float fDotProduct;
    CVector2D vec2DTargetEntity;
    CVector vecMyPos, vecTargetPos;

    vec2DTargetEntity.x = pEntity->GetPosition().x - GetPosition().x;
    vec2DTargetEntity.y = pEntity->GetPosition().y - GetPosition().y;

    fDotProduct = vec2DTargetEntity.x * m_pMat->GetForward().x + vec2DTargetEntity.y * m_pMat->GetForward().y;

    if (bForTargetingPurposes || (fDotProduct >= 0.0f) && vec2DTargetEntity.Magnitude() < 40.0f)
    {
        CColPoint colPoint;
        CEntity *pHitEntity;

        vecMyPos = GetPosition();
        vecMyPos.z += 1.0f;

        vecTargetPos = pEntity->GetPosition();
        if (pEntity->GetType() == ENTITY_TYPE_PED)
        {
            vecTargetPos.z += 1.0f;
        }

        if (bForTargetingPurposes == true)
        {
            if (CWorld::ProcessLineOfSight(vecMyPos, vecTargetPos, colPoint, pHitEntity, true, false, false, true,
                                           false, false, false, true))
                return false;
        }
        else
        {
            if (CWorld::ProcessLineOfSight(vecMyPos, vecTargetPos, colPoint, pHitEntity, true, false, false, false,
                                           false, false, false, false))
                return false;
        }

        return true;
    }

    return false;
}

void CPed::SortPeds(CPed **apPeds, int32 nStartIndex, int32 nEndIndex)
{
    if (nStartIndex < nEndIndex)
    {
        int32 i = nStartIndex;
        int32 j = nEndIndex;

        float fDistance = (GetPosition() - apPeds[(nStartIndex + nEndIndex) / 2]->GetPosition()).Magnitude();

        do
        {
            while ((GetPosition() - apPeds[i]->GetPosition()).Magnitude() < fDistance)
                i++;

            while (fDistance < (GetPosition() - apPeds[j]->GetPosition()).Magnitude())
                j--;

            if (i <= j)
            {
                CPed *pTempPed = apPeds[i];
                apPeds[i] = apPeds[j];
                apPeds[j] = pTempPed;
                i++;
                j--;
            }
        } while (i <= j);

        SortPeds(apPeds, nStartIndex, j);
        SortPeds(apPeds, i, nEndIndex);
    }
}

void CPed::SetMoveState(eMoveState MoveState)
{
    m_eMoveState = MoveState;
}

void CPed::SetMoveAnim()
{
    CAnimBlendAssociation *pAnim = NULL;

    if (m_nPedState == PED_DIE || m_nPedState == PED_DEAD)
        return;

    if (m_nPedFlags.bIsDucking || m_pAttachToEntity)
        return;

    if (m_eMoveStateAnim == m_eMoveState)
    {
        if (m_eMoveState >= PEDMOVE_WALK && (m_ik.GetSlopeAngle() > 0.01f || m_ik.GetSlopeAngle() < -0.01f))
        {
            AnimationId nAnim = ANIM_STD_WALK;
            if (m_eMoveState == PEDMOVE_RUN)
                nAnim = ANIM_STD_RUN;
            else if (m_eMoveState == PEDMOVE_SPRINT)
                nAnim = ANIM_STD_RUNFAST;

            pAnim = RpAnimBlendClumpGetAssociation((RpClump *)m_pRwObject, nAnim);
            if (pAnim && !m_nPedFlags.bMoveAnimSpeedHasBeenSetByTask)
                SetMoveAnimSpeed(pAnim);
        }
        return;
    }

    if (m_eMoveState == PEDMOVE_NONE)
    {
        m_eMoveStateAnim = PEDMOVE_NONE;
        return;
    }

    AssocGroupId MotionAnimGroup = m_motionAnimGroup;

    m_eMoveStateAnim = m_eMoveState;

    if (m_eMoveState == PEDMOVE_WALK || m_eMoveState == PEDMOVE_RUN || m_eMoveState == PEDMOVE_SPRINT)
    {
        CAnimBlendAssociation *pTempAnim =
            RpAnimBlendClumpGetFirstAssociation((RpClump *)m_pRwObject, ABA_FLAG_ISPARTIAL);
        while (pTempAnim)
        {
            // the DWARF's one inlined IsFlagSet has flag = const 8; SetBlendDelta is line 1736, SetFlag 1737
            if (!pTempAnim->IsFlagSet(ABA_FLAG_ISFINISHAUTOREMOVE) && !pTempAnim->IsFlagSet(ABA_FLAG_USER3))
            {
                pTempAnim->SetBlendDelta(-2.0f);
                pTempAnim->SetFlag(ABA_FLAG_ISBLENDAUTOREMOVE);
            }
            pTempAnim = RpAnimBlendGetNextAssociation(pTempAnim, ABA_FLAG_ISPARTIAL);
        }

        ClearAimFlag();
        ClearLookFlag();
    }

    switch (m_eMoveState)
    {
    case PEDMOVE_STILL:
        pAnim = CAnimManager::BlendAnimation((RpClump *)m_pRwObject, MotionAnimGroup, ANIM_STD_IDLE, 4.0f);
        break;
    case PEDMOVE_TURN_L:
        pAnim = CAnimManager::BlendAnimation((RpClump *)m_pRwObject, ANIM_STD_PED, ANIM_STD_TURN_L, 16.0f);
        break;
    case PEDMOVE_TURN_R:
        pAnim = CAnimManager::BlendAnimation((RpClump *)m_pRwObject, ANIM_STD_PED, ANIM_STD_TURN_R, 16.0f);
        break;
    case PEDMOVE_WALK:
        pAnim = CAnimManager::BlendAnimation((RpClump *)m_pRwObject, MotionAnimGroup, ANIM_STD_WALK, 1.0f);
        break;
    case PEDMOVE_RUN:
        if (m_nPedState == PED_FLEE_ENTITY)
            pAnim = CAnimManager::BlendAnimation((RpClump *)m_pRwObject, MotionAnimGroup, ANIM_STD_RUN, 3.0f);
        else
            pAnim = CAnimManager::BlendAnimation((RpClump *)m_pRwObject, MotionAnimGroup, ANIM_STD_RUN, 1.0f);
        break;
    case PEDMOVE_SPRINT:
        if (CPedGroups::IsInPlayersGroup(this) == true &&
            CPedGroups::GetPedsGroup(this)->GetGroupMembership()->GetLeader() &&
            CPedGroups::GetPedsGroup(this)->GetGroupMembership()->GetLeader()->GetMoveState() >= PEDMOVE_RUN)
            pAnim = CAnimManager::BlendAnimation((RpClump *)m_pRwObject, ANIM_PLAYER_PED, ANIM_STD_RUNFAST, 1.0f);
        else
            pAnim = CAnimManager::BlendAnimation((RpClump *)m_pRwObject, MotionAnimGroup, ANIM_STD_RUNFAST, 1.0f);
        break;
    default:
        break;
    }

    if (pAnim && !m_nPedFlags.bMoveAnimSpeedHasBeenSetByTask)
        SetMoveAnimSpeed(pAnim);
}

void CPed::SetMoveAnimSpeed(CAnimBlendAssociation *pAnim)
{
    // no slope local in the DWARF: each SetSpeed clamps the slope itself, through macros (the clamp's instructions
    // share column 26 of lines 1800 and 1804); each branch then folds the clamp into its own constants
    if (CharCreatedBy == MISSION_CHAR)
    {
        pAnim->SetSpeed(1.0f + MAX(-0.3f, MIN(0.3f, m_ik.GetSlopeAngle())));
    }
    else
    {
        pAnim->SetSpeed(1.2f + MAX(-0.3f, MIN(0.3f, m_ik.GetSlopeAngle())) - 0.4f * RandomSeed / 65535.0f);
    }
}

void CPed::StopNonPartialAnims()
{
    CAnimBlendAssociation *pAnim = RpAnimBlendClumpGetFirstAssociation((RpClump *)m_pRwObject);
    while (pAnim)
    {
        if (!pAnim->IsFlagSet(ABA_FLAG_ISPARTIAL))
            pAnim->ClearFlag(ABA_FLAG_ISPLAYING);
        pAnim = RpAnimBlendGetNextAssociation(pAnim);
    }
}

void CPed::RestartNonPartialAnims()
{
    CAnimBlendAssociation *pAnim = RpAnimBlendClumpGetFirstAssociation((RpClump *)m_pRwObject);
    while (pAnim)
    {
        if (!pAnim->IsFlagSet(ABA_FLAG_ISPARTIAL))
            pAnim->SetFlag(ABA_FLAG_ISPLAYING);
        pAnim = RpAnimBlendGetNextAssociation(pAnim);
    }
}

bool CPed::CanUseTorsoWhenLooking()
{
    if (m_nPedState == PED_DRIVING || m_nPedState == PED_DRAGGED_FROM_CAR || m_nPedFlags.bIsDucking)
        return false;
    return true;
}

void CPed::SetLookFlag(float fLookHeading, bool isPersistant, bool bOverride)
{
    if (m_nLookTimer < CTimer::GetTimeInMilliseconds() || bOverride == true)
    {
        m_nPedFlags.bIsLooking = true;
        m_nPedFlags.bIsRestoringLook = false;
        m_fLookHeading = fLookHeading;
        TIDYREF(m_pEntLookEntity, &m_pEntLookEntity);
        m_pEntLookEntity = NULL;
        m_nLookTimer = 0;

        if (CanUseTorsoWhenLooking())
            m_ik.ClearFlag(PEDIK_TORSO_USED);
    }
}

void CPed::SetLookFlag(CEntity *pLookEntity, bool bIsPersistant, bool bOverride)
{
    if (m_nLookTimer < CTimer::GetTimeInMilliseconds() || bOverride == true)
    {
        m_nPedFlags.bIsLooking = true;
        m_nPedFlags.bIsRestoringLook = false;
        TIDYREF(m_pEntLookEntity, &m_pEntLookEntity);
        m_pEntLookEntity = pLookEntity;
        REGREF(m_pEntLookEntity, &m_pEntLookEntity);
        m_fLookHeading = 999999.0f;
        m_nLookTimer = 0;

        if (CanUseTorsoWhenLooking())
            m_ik.ClearFlag(PEDIK_TORSO_USED);
    }
}

void CPed::ClearLookFlag()
{
    if (m_nPedFlags.bIsLooking)
    {
        m_nPedFlags.bIsLooking = false;
        m_nPedFlags.bIsRestoringLook = true;
        m_nPedFlags.bShakeFist = false;

        if (CanUseTorsoWhenLooking())
            m_ik.ClearFlag(PEDIK_TORSO_USED);

        if (IsPlayer())
            m_nLookTimer = CTimer::GetTimeInMilliseconds() + PLAYER_LOOK_AGAIN_DELAY;
        else
            m_nLookTimer = CTimer::GetTimeInMilliseconds() + PED_LOOK_AGAIN_DELAY;

        if (m_nPedState == PED_LOOK_ENTITY || m_nPedState == PED_LOOK_HEADING)
            ClearLook();
    }
}

void CPed::SetAimFlag(float fLookHeading)
{
    m_nPedFlags.bIsAimingGun = true;
    m_nPedFlags.bIsRestoringGun = false;
    m_fLookHeading = fLookHeading;
    m_nLookTimer = 0;
    TIDYREF(m_pEntLookEntity, &m_pEntLookEntity);
    m_pEntLookEntity = NULL;

    if (m_nPedFlags.bIsDucking)
        m_ik.ClearFlag(PEDIK_USE_ARM);

    if (CWeaponInfo::GetWeaponInfo(GetWeapon()->GetWeaponType(), GetWeaponSkill())
            ->IsWeaponFlagSet(WEAPONINFO_AIMWITHARM))
        m_ik.SetFlag(PEDIK_USE_ARM);
    else
        m_ik.ClearFlag(PEDIK_USE_ARM);
}

void CPed::SetAimFlag(CEntity *pLookEntity)
{
    m_nPedFlags.bIsAimingGun = true;
    m_nPedFlags.bIsRestoringGun = false;
    TIDYREF(m_pEntLookEntity, &m_pEntLookEntity);
    m_pEntLookEntity = pLookEntity;
    REGREF(m_pEntLookEntity, &m_pEntLookEntity);
    m_nLookTimer = 0;
}

void CPed::ClearAimFlag()
{
    if (m_nPedFlags.bIsAimingGun)
    {
        m_nPedFlags.bIsAimingGun = false;
        m_nPedFlags.bIsRestoringGun = true;
        m_ik.ClearFlag(PEDIK_USE_ARM);
        m_nLookTimer = 0;
    }

    if (GetPlayerData())
        GetPlayerData()->m_fLookPitch = 0.0f;
}

bool CPed::CanWeRunAndFireWithWeapon()
{
    if (CWeaponInfo::GetWeaponInfo(GetWeapon()->GetWeaponType(), GetWeaponSkill())
            ->IsWeaponFlagSet(WEAPONINFO_AIMWITHARM))
        return true;

    return false;
}

// m_fDesiredHeading is read into fBestHeading before the first LimitRadianAngle call (the original loads it there and
// keeps it in r5; the load carries the second call's column, 2179:18, as a float argument's load does, and
// fBestHeading has no location before that call, so there's no extra local), and the walking branch's roll ends with an
// unconditional `m_ik.SetSlopeRollAngle(0.0f)` (line 2331, at the branch's level: the scaled roll's store branches to
// the zero store, shared with 2321's). From
// the DWARF: the turn-rate clamps are an add then an `if` on the next line (lines 2207/2208, the vmin at 2208:7; no
// inlined Min/Max), the slope clamps are macros (no inlined Clamp; vmax then vmin), the slope test reads
// m_eMoveState (no inlined GetMoveState at 2290), and the turn test's IsPlayer is tested first (2231). From the
// columns: DEGTORAD (2169: the load, multiply and divide at 23, the time step's multiply at 54), line 2231's
// `(GetMoveState()==PEDMOVE_STILL ||` (the || at 52, tested first) and 2232's `&& bTurningAFAP && ...==NULL`
// (bTurningAFAP's location list: const 0 from its declaration, const 1 in the first two branches), 2240's
// `GetMoveState()==PEDMOVE_TURN_L ||` (|| at 42; `m_eMoveState == ` puts both at the same columns, the inlined
// GetMoveState at 2231 and 2240 decides); the slope block's else at three tabs (2307:
// `if(m_ik.GetSlopeAngle()!=0.f || m_ik.GetSlopeRollAngle()!=0.f)` gives 27/33/60), fRate `= const 0` at 2287, and
// `m_ik.GetSlopeAngle() * fRate` (the multiply at 2311:44).
// the DWARF's tweak values, declared before CalculateNewVelocity (lines 2149-2156). PED_SLOPE_PITCH_RATE_SLOW and
// PED_SLOPE_RETURN_RATE are both 0.9f: which of the two 0.9f rates below spells which is unconfirmed (the CU's DWARF
// only says both are used). Which 0.1f the heading code spells as which is unconfirmed beyond the rate's step and its
// floor
static TweakFloat PED_SLOPE_PITCH_RATE = 0.75f;
static TweakFloat PED_SLOPE_PITCH_RATE_SLOW = 0.9f;
static TweakFloat PED_SLOPE_RETURN_RATE = 0.9f;
static TweakFloat PED_HEADING_RATE_ACCEL_MIN = 0.1f;
static TweakFloat PED_HEADING_RATE_ACCEL_ADD = 0.1f;

void CPed::CalculateNewVelocity()
{
    if (IsPedInControl())
    {
        float fBestHeading, fHeadingDiff;
        float fMaxHeadingChange;
        bool bReverseDir = false;  // unused

        fBestHeading = m_fDesiredHeading;

        fMaxHeadingChange = DEGTORAD(m_fHeadingChangeRate) * CTimer::GetTimeStep();
        m_fCurrentHeading = CGeneral::LimitRadianAngle(m_fCurrentHeading);
        fBestHeading = CGeneral::LimitRadianAngle(fBestHeading);

        if (m_fCurrentHeading + PI < fBestHeading)
            fBestHeading -= TWOPI;
        else if (m_fCurrentHeading - PI > fBestHeading)
            fBestHeading += TWOPI;

        fHeadingDiff = fBestHeading - m_fCurrentHeading;

        if (IsPlayer())
            m_fHeadingChangeRateAccel = 1.0f;
        else if (fHeadingDiff >= 0.0f && m_fHeadingChangeRateAccel < 0.0f)
            m_fHeadingChangeRateAccel = 0.1f;
        else if (fHeadingDiff < 0.0f && m_fHeadingChangeRateAccel > 0.0f)
            m_fHeadingChangeRateAccel = -0.1f;

        bool bTurningAFAP = false;
        if (fHeadingDiff > fMaxHeadingChange * CMaths::Abs(m_fHeadingChangeRateAccel))
        {
            m_fCurrentHeading += fMaxHeadingChange * CMaths::Abs(m_fHeadingChangeRateAccel);
            m_fHeadingChangeRateAccel += PED_HEADING_RATE_ACCEL_ADD * CTimer::GetTimeStep();
            if (m_fHeadingChangeRateAccel > 1.0f)
                m_fHeadingChangeRateAccel = 1.0f;
            bTurningAFAP = true;
        }
        else if (fHeadingDiff < -fMaxHeadingChange * CMaths::Abs(m_fHeadingChangeRateAccel))
        {
            m_fCurrentHeading -= fMaxHeadingChange * CMaths::Abs(m_fHeadingChangeRateAccel);
            m_fHeadingChangeRateAccel -= PED_HEADING_RATE_ACCEL_ADD * CTimer::GetTimeStep();
            if (m_fHeadingChangeRateAccel < -1.0f)
                m_fHeadingChangeRateAccel = -1.0f;
            bTurningAFAP = true;
        }
        else if (CMaths::Abs(fHeadingDiff) > 0.1f * fMaxHeadingChange && !IsPlayer())
        {
            m_fCurrentHeading += fHeadingDiff * 0.5f;
            m_fHeadingChangeRateAccel *= 0.5f;
        }
        else
        {
            m_fCurrentHeading += fHeadingDiff;
            m_fHeadingChangeRateAccel =
                CMaths::Max(PED_HEADING_RATE_ACCEL_MIN, CMaths::Abs(fHeadingDiff) / fMaxHeadingChange);
        }

        if (!IsPlayer() && (GetMoveState() == PEDMOVE_STILL || GetMoveState() == PEDMOVE_NONE) && bTurningAFAP &&
            GetPedIntelligence()->GetTaskUseGun() == NULL && GetPedIntelligence()->GetTaskFighting() == NULL)
        {
            if (fHeadingDiff > 0.0f)
                SetMoveState(PEDMOVE_TURN_L);
            else
                SetMoveState(PEDMOVE_TURN_R);
        }
        else if (GetMoveState() == PEDMOVE_TURN_L || GetMoveState() == PEDMOVE_TURN_R)
        {
            SetMoveState(PEDMOVE_STILL);
        }

        m_ik.SetBodyRollAngle(0.0f);
    }

    float fGroundNormalFwd = DotProduct(m_vecGroundNormal, GetMatrix().GetForward());
    float fGroundNormalRight = DotProduct(m_vecGroundNormal, GetMatrix().GetRight());

    if (m_ik.IsFlagSet(PEDIK_SLOPE_PITCH))
    {
        float fRate = 0.0f;

        if (GetPedState() == PED_DIE || m_nPedFlags.bFallenDown ||
            (m_eMoveState >= PEDMOVE_WALK && !g_surfaceInfos.IsStairs(m_LastMaterialToHaveBeenStandingOn) &&
             !m_nPedFlags.bPedHitWallLastFrame))
        {
            if (GetPedState() == PED_DIE || m_nPedFlags.bFallenDown)
                m_ik.SetSlopeRollAngle(CMaths::ASin(MIN(MAX(fGroundNormalRight, -1.0f), 1.0f)));
            else
                m_ik.SetSlopeRollAngle(0.0f);

            {
                float fAngle = CMaths::ASin(MIN(MAX(fGroundNormalFwd, -1.0f), 1.0f));
                m_ik.SetSlopeAngle(fAngle * 0.25f + m_ik.GetSlopeAngle() * PED_SLOPE_PITCH_RATE);
            }
        }
        else
        {
            if (m_ik.GetSlopeAngle() != 0.0f || m_ik.GetSlopeRollAngle() != 0.0f)
            {
                // two steps: the DWARF's fRate holds 0.9f before the Pow's result
                fRate = PED_SLOPE_RETURN_RATE;
                fRate = CMaths::Pow(fRate, CTimer::GetTimeStep());
            }

            if (CMaths::Abs(m_ik.GetSlopeAngle()) > 0.01f)
                m_ik.SetSlopeAngle(m_ik.GetSlopeAngle() * fRate);
            else
                m_ik.SetSlopeAngle(0.0f);

            if (CMaths::Abs(m_ik.GetSlopeRollAngle()) > 0.02f)
                m_ik.SetSlopeRollAngle(m_ik.GetSlopeRollAngle() * fRate);
            else
                m_ik.SetSlopeRollAngle(0.0f);
        }
    }
    else if (GetMoveState() >= PEDMOVE_WALK && !IsPlayer())
    {
        if (CMaths::Abs(m_ik.GetSlopeRollAngle()) > 0.02f)
        {
            float fRate = CMaths::Pow(PED_SLOPE_PITCH_RATE_SLOW, CTimer::GetTimeStep());
            m_ik.SetSlopeRollAngle(m_ik.GetSlopeRollAngle() * fRate);
        }
        // no else in the original: the scaled roll is overwritten at once (line 2331, right after the block's brace)
        m_ik.SetSlopeRollAngle(0.0f);
    }

    fGroundNormalFwd = CMaths::Sqrt(CMaths::Max(0.0f, 1.0f - fGroundNormalFwd * fGroundNormalFwd));
    fGroundNormalRight = CMaths::Sqrt(CMaths::Max(0.0f, 1.0f - fGroundNormalRight * fGroundNormalRight));

    m_vecCurrentVelocity = CVector2D(0.0f, 0.0f);
    m_vecCurrentVelocity += fGroundNormalFwd * m_extractedVelocity.y * GetMatrix().GetForward();
    m_vecCurrentVelocity += fGroundNormalRight * m_extractedVelocity.x * GetMatrix().GetRight();

    if (CTimer::GetTimeStep() < 0.01f && !CTimer::bSlowMotionActive)
        m_vecCurrentVelocity *= 0.01f;
    else
        m_vecCurrentVelocity /= CTimer::GetTimeStep();
}

float CPed::WorkOutHeadingForMovingFirstPerson(float CurrentHeading)
{
    bool WalkingForwards = false;  // unused
    bool WalkingBackWards = false;  // unused

    if (!IsPlayer() || !GetPlayerData())
        return 0.0f;

    CPlayerPed *pPlayerPed = (CPlayerPed *)this;

    float fStickX, fStickY;
    fStickX = CPad::GetPad(0)->GetPedWalkLeftRight();
    fStickY = CPad::GetPad(0)->GetPedWalkUpDown();

    if (fStickY == 0.0f)
    {
        if (fStickX > 0.0f)
            GetPlayerData()->m_fFPSMoveHeading = -HALFPI;
        else if (fStickX < 0.0f)
            GetPlayerData()->m_fFPSMoveHeading = HALFPI;
    }
    else
    {
        GetPlayerData()->m_fFPSMoveHeading = CGeneral::GetRadianAngleBetweenPoints(0.0f, 0.0f, -fStickX, fStickY);
    }

    return CGeneral::LimitRadianAngle(GetPlayerData()->m_fFPSMoveHeading + CurrentHeading);
}

static TweakFloat PED_MAXFALLINGSPEEDCHANGE = 0.01f;

void CPed::UpdatePosition()
{
    CVector2D vecChange;

    if (!GetIsStanding())
    {
        if (GetPedIntelligence()->GetTaskSwim() || GetPedIntelligence()->GetTaskJetPack() ||
            (GetPedIntelligence()->GetTaskPrimary() &&
             GetPedIntelligence()->GetTaskPrimary()->GetTaskType() == CTaskTypes::TASK_COMPLEX_USE_SWAT_ROPE))
        {
            SetHeading(m_fCurrentHeading);
        }
        return;
    }

    if (m_pAttachToEntity)
        return;

    SetHeading(m_fCurrentHeading);

    if (m_pGroundPhysical)
    {
        CVector vecGroundVelocity;

        if (!IsPlayer() && m_pGroundPhysical->GetIsTypeVehicle() &&
            ((CVehicle *)m_pGroundPhysical)->GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
        {
            CVector vecBoatOffset = GetPosition();
            vecBoatOffset.z += -1.0f;
            vecBoatOffset -= m_pGroundPhysical->GetPosition();

            vecGroundVelocity =
                CrossProduct(m_pGroundPhysical->m_vecTurnSpeed, vecBoatOffset) + m_pGroundPhysical->m_vecMoveSpeed;
            // the DWARF has an inlined operator+= on this line (2517), no -=
            vecGroundVelocity +=
                -m_pGroundPhysical->m_vecTurnSpeed.MagnitudeSqr() * vecBoatOffset * CTimer::GetTimeStep();

            m_vecMoveSpeed.z = vecGroundVelocity.z;
        }
        else
        {
            vecGroundVelocity = m_pGroundPhysical->GetSpeed(m_vecGroundOffset);
        }

        vecChange.x = vecGroundVelocity.x + m_vecCurrentVelocity.x - m_vecMoveSpeed.x;
        vecChange.y = vecGroundVelocity.y + m_vecCurrentVelocity.y - m_vecMoveSpeed.y;

        m_fCurrentHeading += m_pGroundPhysical->m_vecTurnSpeed.z * CTimer::GetTimeStep();
        m_fDesiredHeading += m_pGroundPhysical->m_vecTurnSpeed.z * CTimer::GetTimeStep();
    }
    else if (g_surfaceInfos.IsSteepSlope(m_LastMaterialToHaveBeenStandingOn) &&
             (m_vecGroundNormal.x != 0.0f || m_vecGroundNormal.y != 0.0f))
    {
        CVector2D vecPush(m_vecGroundNormal.x, m_vecGroundNormal.y);
        vecPush.Normalise();

        m_vecMoveSpeed.x = 0.0f;
        m_vecMoveSpeed.y = 0.0f;
        m_vecMoveSpeed.z = -0.001f;

        vecChange.x = vecPush.x * 0.02f + m_vecCurrentVelocity.x;
        vecChange.y = vecPush.y * 0.02f + m_vecCurrentVelocity.y;

        float fStopMove = DotProduct(vecChange, vecPush);
        if (fStopMove < 0.0f)
        {
            vecChange.x -= fStopMove * vecPush.x;
            vecChange.y -= fStopMove * vecPush.y;
        }
    }
    else
    {
        vecChange.x = m_vecCurrentVelocity.x - m_vecMoveSpeed.x;
        vecChange.y = m_vecCurrentVelocity.y - m_vecMoveSpeed.y;
    }

    float fChangeMagnitude;
    float fMaxChangeMagnitude;

    if (m_pGroundPhysical && !m_pGroundPhysical->m_pAttachToEntity &&
        !(m_pGroundPhysical->m_nPhysicalFlags.bInfiniteMass && !m_pGroundPhysical->m_nPhysicalFlags.bInfiniteMassFixed))
    {
        fChangeMagnitude = vecChange.Magnitude();

        // no default before the test: with the two `else` branches below, the original's lines put the
        // `else if (m_nPedFlags.bFallenDown ...)` at 2594, and the constant cases share one multiply by the time step
        if (m_pGroundPhysical->GetIsTypeVehicle())
        {
            if (m_nPedState == PED_DIE)
            {
                fMaxChangeMagnitude = 0.002f * CTimer::GetTimeStep();
            }
            // lines 2580/2581: the bike test, then `&& ... MagnitudeSqr() > 0.2f*0.2f` (the compare at 2581:56; 0.2f*0.2f
            // and the 0.0002 below are float products: 0x3d23d70b and 0x3951b718, not 0.04f or 0.0002f; which product
            // gives the second is unconfirmed)
            else if (((CVehicle *)m_pGroundPhysical)->GetBaseVehicleType() == VEHICLE_TYPE_BIKE &&
                     m_pGroundPhysical->m_vecMoveSpeed.MagnitudeSqr() > 0.2f * 0.2f)
                fMaxChangeMagnitude = 0.1f * 0.002f * CTimer::GetTimeStep();
            else if (((CVehicle *)m_pGroundPhysical)->GetBaseVehicleType() != VEHICLE_TYPE_CAR)
                fMaxChangeMagnitude = fChangeMagnitude;
            else
                fMaxChangeMagnitude = PED_MAXFALLINGSPEEDCHANGE * CTimer::GetTimeStep();
        }
        else
            fMaxChangeMagnitude = PED_MAXFALLINGSPEEDCHANGE * CTimer::GetTimeStep();

        if (fChangeMagnitude > fMaxChangeMagnitude)
            vecChange *= fMaxChangeMagnitude / fChangeMagnitude;
    }
    else if (m_nPedFlags.bFallenDown && !m_pGroundPhysical)
    {
        fChangeMagnitude = vecChange.Magnitude();
        fMaxChangeMagnitude = PED_MAXFALLINGSPEEDCHANGE * CTimer::GetTimeStep();

        if (fChangeMagnitude > fMaxChangeMagnitude)
            vecChange *= fMaxChangeMagnitude / fChangeMagnitude;
    }

    m_vecMoveSpeed.x += vecChange.x;
    m_vecMoveSpeed.y += vecChange.y;
}

void CPed::CalculateNewOrientation()
{
    if (!IsPedInControl())
        return;

    SetOrientation(0.0f, 0.0f, m_fCurrentHeading);
}

void CPed::ClearAll()
{
    if (!IsPedInControl() && m_nPedState != PED_DEAD)
        return;

    SetPedState(PED_NONE);
    m_eMoveState = PEDMOVE_NONE;
    m_nPedFlags.bKnockedUpIntoAir = false;
    m_nPedFlags.bKnockedOffBike = false;
    m_nPedFlags.bRenderPedInCar = true;
    m_pNOCollisionVehicle = NULL;
}

void CPed::ProcessBuoyancy()
{
    float fBuoyancyConstant;
    CVector CentreOfBuoyancy;
    CVector BuoyancyForce;

    static uint32 nGenerateRaindrops = 0;

    static uint32 nGenerateWaterCircles = 0;

    if (m_nPedFlags.bInVehicle)
        return;

    fBuoyancyConstant = PED_BUOYANCY;
    if (m_nPedState == PED_DIE || GetPedState() == PED_DEAD)
        fBuoyancyConstant = PED_DEAD_BUOYANCY;

    if (mod_Buoyancy.ProcessBuoyancy(this, m_fMass * 0.008f * fBuoyancyConstant, &CentreOfBuoyancy, &BuoyancyForce))
    {
        if (GetIsStanding() && m_pEntityStandingOn && m_pEntityStandingOn->GetIsTypeVehicle() &&
            ((CVehicle *)m_pEntityStandingOn)->GetBaseVehicleType() == VEHICLE_TYPE_BOAT &&
            !((CVehicle *)m_pEntityStandingOn)->m_nPhysicalFlags.bRenderScorched)
        {
            m_nPhysicalFlags.bIsInWater = false;
            if (GetPedIntelligence()->GetTaskSwim())
                ((CTaskSimpleSwim *)GetPedIntelligence()->GetTaskActiveSimplest())
                    ->AddToStopTimer(CTimer::GetTimeStep());
            return;
        }

        if (GetPlayerData())
        {
            CVector vecStart = GetPosition();
            float fEndZ = vecStart.z - 3.0f;
            CColPoint colPt;
            CEntity *pEntity;

            if (CWorld::ProcessVerticalLine(vecStart, fEndZ, colPt, pEntity, false, true, false, false, false, false,
                                            NULL))
            {
                if (pEntity->GetIsTypeVehicle() && ((CVehicle *)pEntity)->GetBaseVehicleType() == VEHICLE_TYPE_BOAT &&
                    !((CVehicle *)pEntity)->m_nPhysicalFlags.bRenderScorched && pEntity->GetMatrix().GetUp().z > 0.0f)
                {
                    m_nPhysicalFlags.bIsInWater = false;
                    return;
                }
            }
        }

        const float COLOR_SCALE = 0.5f;
        uint8 Red = (int32)((CTimeCycle::GetAmbientRed() + CTimeCycle::GetDirectionalRed() * COLOR_SCALE) * 127.5f);
        uint8 Green =
            (int32)((CTimeCycle::GetAmbientGreen() + CTimeCycle::GetDirectionalGreen() * COLOR_SCALE) * 127.5f);
        uint8 Blue = (int32)((CTimeCycle::GetAmbientBlue() + CTimeCycle::GetDirectionalBlue() * COLOR_SCALE) * 127.5f);
        uint8 Alpha = CGeneral::GetRandomNumberInRange(48, 96);
        const CRGBA dummyColor(Red, Green, Blue, Alpha);

        if (!m_nPhysicalFlags.bForceFullWaterCheck && m_vecMoveSpeed.z < -0.01f)
        {
            float waterLevel;
            CVector splashPos = GetPosition() + m_vecMoveSpeed * CTimer::GetTimeStep() * 4.0f;

            if (CWaterLevel::GetWaterLevel(splashPos.x, splashPos.y, splashPos.z, &waterLevel, true, NULL))
            {
                splashPos.z = waterLevel;
                g_fx.TriggerWaterSplash(splashPos);

                AudioEngine.ReportWaterSplash(this, -100.0f, true);
            }
        }

        m_nPhysicalFlags.bForceFullWaterCheck = true;
        m_nPhysicalFlags.bIsInWater = true;

        ApplyMoveForce(BuoyancyForce);

        float fPow = 0.0f;
        if (BuoyancyForce.z / m_fMass > 0.008f * CTimer::GetTimeStep() ||
            mod_Buoyancy.GetWaterLevel() > GetPosition().z + 0.6f)
        {
            bool bIsSwimming = false;

            if (IsPlayer())
            {
                if (GetPedIntelligence()->GetTaskSwim())
                {
                    ((CTaskSimpleSwim *)GetPedIntelligence()->GetTaskActiveSimplest())->SetStopTimer(0.0f);
                    bIsSwimming = true;
                }
                else if (GetPedIntelligence()->GetTaskActiveSimplest() &&
                         GetPedIntelligence()->GetTaskActiveSimplest()->GetTaskType() == CTaskTypes::TASK_SIMPLE_CLIMB)
                {
                    bIsSwimming = true;
                }
                else
                {
                    CEventInWater event(BuoyancyForce.z / (m_fMass * 0.008f * CTimer::GetTimeStep()));
                    GetPedIntelligence()->AddEvent(event, false);
                }

                SetIsStanding(false);
                m_nPedFlags.bIsDrowning = true;
            }
            else
            {
                SetIsStanding(false);
                m_nPedFlags.bIsDrowning = true;

                CEventInWater event(0.75f);
                GetPedIntelligence()->AddEvent(event, false);
            }

            if (!bIsSwimming)
            {
                fPow = CMaths::Pow(0.9f, CTimer::GetTimeStep());
                m_vecMoveSpeed.x *= fPow;
                m_vecMoveSpeed.y *= fPow;
                if (m_vecMoveSpeed.z < 0.0f)
                    m_vecMoveSpeed.z *= fPow;
            }
        }
        else if (GetIsStanding() && GetPedIntelligence()->GetTaskSwim())
            ((CTaskSimpleSwim *)GetPedIntelligence()->GetTaskActiveSimplest())->AddToStopTimer(CTimer::GetTimeStep());
        else if (GetPlayerData())
        {
            CVector vecMouthPos(0.0f, 0.0f, 0.1f);
            GetTransformedBonePosition(vecMouthPos, BONETAG_HEAD, false);
            if (vecMouthPos.z < mod_Buoyancy.GetWaterLevel())
                ((CPlayerPed *)this)->HandlePlayerBreath(true, 1.0f);
        }
    }
    else
    {
        m_nPhysicalFlags.bForceFullWaterCheck = false;
        if (GetPedIntelligence()->GetTaskSwim())
            ((CTaskSimpleSwim *)GetPedIntelligence()->GetTaskActiveSimplest())->SetStopTimer(1000.0f);
    }
}

void CPed::GetTransformedBonePosition(RwV3d &posn, uint32 boneTag, bool bCalledFromCamera)
{
    RpHAnimHierarchy *pHierarchy;
    int32 bone;
    RwMatrix *pMatrix;

    if (bCalledFromCamera)
    {
        if (!m_nPedFlags.bCalledPreRender)
        {
            UpdateRpHAnim();
            m_nPedFlags.bCalledPreRender = true;
        }
    }
    else if (!m_nPedFlags.bCalledPreRender)
    {
        *(CVector *)&posn = GetMatrix() * aStdBonePosisions[boneTag];
        return;
    }

    pHierarchy = GetAnimHierarchyFromSkinClump((RpClump *)m_pRwObject);

    bone = RpHAnimIDGetIndex(pHierarchy, boneTag);

    pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[bone];

    RwV3dTransformPoints(&posn, &posn, 1, pMatrix);
}

void CPed::ProcessControl()
{
    m_PedAudioEntity.Service();

    if (IsPlayer())
    {
        CWeapon *pWeapon = GetWeapon();
        if (pWeapon->GetWeaponType() == WEAPONTYPE_MOLOTOV)
        {
            if (!m_nPedFlags.bDontRender && m_nFlags.bIsVisible &&
                (!m_nPhysicalFlags.bIsInWater || !GetPedIntelligence()->GetTaskSwim()) && m_pWeaponClump)
            {
                if (pWeapon->m_pWeaponFxSys == NULL)
                {
                    RpHAnimHierarchy *pHierarchy = GetAnimHierarchyFromSkinClump((RpClump *)GetRwObject());
                    int32 boneId = RpHAnimIDGetIndex(pHierarchy, BONETAG_R_HAND);
                    RwMatrix *pPedHandMat = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[boneId];

                    CVector offsetPos(0.0f, 0.0f, 0.0f);

                    pWeapon->m_pWeaponFxSys = g_fxMan.CreateFxSystem("molotov_flame", &offsetPos, pPedHandMat, false);

                    if (pWeapon->m_pWeaponFxSys)
                    {
                        pWeapon->m_pWeaponFxSys->SetLocalParticles(true);
                        pWeapon->m_pWeaponFxSys->CopyParentMatrix();
                        pWeapon->m_pWeaponFxSys->Play();
                    }
                }
            }
            else if (pWeapon->m_pWeaponFxSys)
            {
                g_fxMan.DestroyFxSystem(pWeapon->m_pWeaponFxSys);
                pWeapon->m_pWeaponFxSys = NULL;
            }
        }
    }

    if (m_nPedFlags.bPartOfAttackWave && (CGame::currArea != AREA_MAIN_MAP || FindPlayerCoors(-1).z > INTERIOR_MIN_Z))
        return;

    if (((CTimer::m_FrameCounter + RandomSeed) % 32) == 0)
        PruneReferences();

    int32 alpha = CVisibilityPlugins::GetClumpAlpha((RpClump *)GetRwObject());

    if (m_nPedFlags.bFadeOut)
    {
        alpha -= PED_FADE_OUT_STEP;
        if (alpha < 0)
            alpha = 0;
    }
    else if (alpha < 255)
    {
        alpha += PED_FADE_IN_STEP;
        if (alpha > 255)
            alpha = 255;
    }

    CVisibilityPlugins::SetClumpAlpha((RpClump *)GetRwObject(), alpha);

    if (m_nPedFlags.bKnockedOffBike)
    {
        if ((GetIsStanding() || m_nPedFlags.bIsDrowning) && !m_pGroundPhysical && !m_nPedFlags.bHeadStuckInCollision &&
            m_fHitHeadHeight == PED_NO_HIT_HEAD_HEIGHT && m_vecMoveSpeed.MagnitudeSqr() < 0.01f)
        {
            if (m_pMyVehicle)
            {
                if (!CCollision::ProcessColModels(
                        GetMatrix(), CModelInfo::GetColModel(GetModelIndex()), m_pMyVehicle->GetMatrix(),
                        CModelInfo::GetColModel(m_pMyVehicle->GetModelIndex()), aTempPedColPts, NULL, NULL, false))
                {
                    m_nPedFlags.bKnockedOffBike = false;
                    m_pNOCollisionVehicle = NULL;
                }
            }
            else
                m_nPedFlags.bKnockedOffBike = false;
        }
    }

    if (m_nPedFlags.bHeadStuckInCollision && m_nPedFlags.bCheckColAboveHead &&
        m_fHitHeadHeight > GetPosition().z + 1.5f)
        m_nPedFlags.bHeadStuckInCollision = false;

    m_nPhysicalFlags.bIsInWater = false;
    m_nPedFlags.bWasStanding = false;
    m_nPedFlags.bFiringWeapon = false;
    m_nPedFlags.bIsDrowning = false;
    m_nPedFlags.bDonePositionOutOfCollision = false;
    m_nPedFlags.bPushOtherPeds = false;
    m_nPedFlags.bCheckColAboveHead = false;
    m_nPedFlags.bPedHitWallLastFrame = false;
    m_nPedFlags.bTestForShotInVehicle = false;

    m_fHitHeadHeight = PED_NO_HIT_HEAD_HEIGHT;

    if (m_nGunFlashBlendAmount > 0)
    {
        if (m_nGunFlashBlendAmount > m_nGunFlashBlendOutRate * CTimer::GetTimeElapsedInMilliseconds())
            m_nGunFlashBlendAmount -= m_nGunFlashBlendOutRate * CTimer::GetTimeElapsedInMilliseconds();
        else
            m_nGunFlashBlendAmount = 0;
    }

    if (m_nGunFlashBlendAmount2 > 0)
    {
        if (m_nGunFlashBlendAmount2 > m_nGunFlashBlendOutRate2 * CTimer::GetTimeElapsedInMilliseconds())
            m_nGunFlashBlendAmount2 -= m_nGunFlashBlendOutRate2 * CTimer::GetTimeElapsedInMilliseconds();
        else
            m_nGunFlashBlendAmount2 = 0;
    }

    if (!m_nPedFlags.bIsStanding)
    {
        m_nPedFlags.bIsDrowning = false;
        m_nPedFlags.bHeadStuckInCollision = false;
    }

    if (GetCharCreatedBy() == MISSION_CHAR && FindPlayerPed(-1) != this &&
        CPedGroups::ms_groups[FindPlayerPed(-1)->GetPlayerData()->m_PlayerGroup].GetGroupMembership()->IsMember(this))
        m_nPedFlags.bCheckColAboveHead = false;

    ProcessBuoyancy();

    if (GetPlayerData())
    {
        if (m_nPhysicalFlags.bIsInWater && GetPlayerData()->m_waterCoverPerc > PLAYER_WETTING_WATER_COVER)
        {
            if (GetPlayerData()->m_wetness < PLAYER_WETNESS_MAX)
                GetPlayerData()->m_wetness++;
        }
        else
        {
            if (GetPlayerData()->m_wetness > 0)
                GetPlayerData()->m_wetness--;
        }
    }

    if (GetIsStanding() && !CWorld::bForceProcessControl && m_pGroundPhysical)
    {
        if (m_pGroundPhysical->GetIsInSafePosition() ||
            (m_pGroundPhysical->GetIsTypeVehicle() &&
             ((CVehicle *)m_pGroundPhysical)->GetVehicleType() == VEHICLE_TYPE_TRAIN))
        {
            SetWasPostponed(true);
            return;
        }
    }

    GetPedIntelligence()->ProcessFirst();

    if (!GetIsStanding() && m_vecMoveSpeed.z > 0.25f)
    {
        if (GetPlayerData())
            m_vecMoveSpeed.z = 0.25f;
        else
            m_vecMoveSpeed = m_vecMoveSpeed * CMaths::Pow(0.95f, CTimer::GetTimeStep());
    }

    if (!IsPlayer() && GetIsStanding() && m_vecMoveSpeed.x == 0.0f && m_vecMoveSpeed.y == 0.0f &&
        m_vecMoveSpeed.z == 0.0f && (GetMoveState() == PEDMOVE_NONE || GetMoveState() == PEDMOVE_STILL) &&
        m_extractedVelocity.x == 0.0f && m_extractedVelocity.y == 0.0f && GetPedState() != PED_JUMP &&
        !m_nPedFlags.bIsInTheAir && m_pGroundPhysical == NULL)
    {
        CPhysical::SkipPhysics();
    }
    else
        CPhysical::ProcessControl();

    RequestDelayedWeapon();

    PlayFootSteps();

    m_nPedFlags.bTestForBlockedPositions = false;
    m_nPedFlags.bFallenDown = false;

    GetPedIntelligence()->Process();

    if (m_nPedState != PED_DEAD)
        CalculateNewVelocity();

    UpdatePosition();

    SetMoveAnim();

    m_nPedFlags.bRightArmBlocked = false;
    m_nPedFlags.bLeftArmBlocked = false;
    m_nPedFlags.bDuckRightArmBlocked = false;
    m_nPedFlags.bMidriffBlockedForJump = false;

    if ((m_nPedFlags.bPedIsBleeding || BleedingFrames) && CLocalisation::Blood() && !m_nPedFlags.bInVehicle)
    {
        if (BleedingFrames)
            BleedingFrames--;

        if (EVERY_N_FRAMES(4) && (GetPosition() - TheCamera.GetPosition()).MagnitudeSqr() < PED_BLEEDING_DRAW_DIST_SQR)
        {
            CVector vecTemp;
            float fSize = (CGeneral::GetRandomNumber() & 127) * 0.0015f + 0.15f;
            vecTemp.x = GetMatrix().tx + ((CGeneral::GetRandomNumber() & 127) - 64) * 0.007f;
            vecTemp.y = GetMatrix().ty + ((CGeneral::GetRandomNumber() & 127) - 64) * 0.007f;
            vecTemp.z = GetMatrix().tz + 1.0f;
            CShadows::AddPermanentShadow(SHAD_TYPE_DARK, gpBloodPoolTex, &vecTemp, fSize, 0.0f, 0.0f, -fSize, 255, 200,
                                         0, 0, 4.0f, (CGeneral::GetRandomNumber() & 4095) + 2000, 1.0f);
        }
    }

    if (m_nPedFlags.bInVehicle)
    {
        if (m_pMyVehicle == NULL)
        {
            m_nPedFlags.bInVehicle = false;
        }
        else
        {
            CPopulation::UpdatePedCount(this, 1);
        }
    }
    else
        CPopulation::UpdatePedCount(this, 0);

    if (((CTimer::m_FrameCounter + RandomSeed) % 16384) == 0)
    {
        if (m_nPedFlags.bDruggedUp)
            Say(CONTEXT_GLOBAL_DRUGGED_CHAT, 0, 1.0f, false, false, false);
    }

    if (GetWeapon()->GetWeaponType() == WEAPONTYPE_CHAINSAW && GetPedState() != PED_ATTACK && !m_nPedFlags.bInVehicle &&
        !GetPedIntelligence()->GetTaskSwim())
        m_PedWeaponAudioEntity.AddAudioEvent(AUDIO_EVENT_WEAPON_CHAINSAW_IDLE);

    m_PedWeaponAudioEntity.Service();

    // The arm64 original has no code for this block (lines 3440-3452 have rows in armv7's line table only, and its
    // FindPlayerPed call is gone too, which only leaving the block out of the build does): a per-architecture
    // conditional, the original's macro unconfirmed
#if !defined(__aarch64__) && !defined(__x86_64__)
    if (FindPlayerPed(-1) == this && GetPedState() != PED_ATTACK)
    {
        if (GetWeapon()->GetWeaponType() == WEAPONTYPE_CHAINSAW ||
            GetWeapon()->GetWeaponType() == WEAPONTYPE_FLAMETHROWER ||
            GetWeapon()->GetWeaponType() == WEAPONTYPE_MINIGUN)
            CHaptics::StopContinuousEffect();
    }
#endif
}

// The bounding-box setters follow the DWARF's inlined-call lines and fHitGround starts at const 0. From the line table:
// `bGetAllCollisions = false` then `if(GetIsStuck() && (...)) bGetAllCollisions = true;` (DWARF const 0 then const 1,
// the `&&` at 3739:18); the player's lighting blend is `fChangeRate*CalculateLighting(...) + (1.0f - fChangeRate)*
// m_lightingFromCollision` (3767: `*` at 43, `+` at 109, `-` at 117, `*` at 131); the fall-damage else-if tests
// `!GetWasStanding()` before pAnim (3905: its first `&&` at 30, 17 columns after the condition's start; with pAnim
// first, block frequencies round the other way and three layout ties in the blocked-position loop and the GetIsStuck
// test flip, 12 bytes); the hit-head block is `if(GetIsStanding() && m_fHitHeadHeight < GetPosition().z + fTopOfCol)`
// inside the 3930 block (`&&` at 3934:25, `.z` at 61, `+` at 63) with `GetMatrix().tz = m_fHitHeadHeight - fTopOfCol;`
// (3936: `=` at 22, `-` at 41, no inlined call); fHitGround and the landing code are in the `aLegLineRatios[0] < 1.0f`
// block itself (the DWARF's scope holding fHitGround also holds bDownwardCollision's; 3865's `if(` at three tabs); the
// blocked-position tests are `piece==X && flag` chains at three tabs (`&&` at 3961:60, 3963:65, 3965:60, 3967:65)
// whose flags drop a fallen ped (bUseBlockedPoints, const 1 in the DWARF, so the fallen path is threaded to the
// removal); the removal is `if(i < nNoOfCollisions - 1)` (the `-` at 3970:27) with the decrement after it; line 4050
// writes the normal's x through GetNormal(). PLAYER_LIGHTING_CHANGE_RATE is a `static float` (DWARF: type float, no
// location, at function scope), mag2d starts at const 0, GetNormal() is inlined at 3985. The landing test assigns
// `(fHitGround = vecLandSpeed.Magnitude2D())` (3865's `>` at 71; fHitGround's location list is s17 from that compare
// to 3877's subtraction) and 3877/3878 put the multipliers first (`*` at 44 and 51, ahead of the `-`). Unconfirmed:
// 3905 puts the `*` at 84, 18 columns right of `else if(!GetWasStanding() && pAnim && vecLandSpeed.z < -0.016f*`:
// text that leaves no code (a folded term, a macro), not found.
// landing faster than these (horizontally, vertically) hurts, by the speed over the threshold times the multipliers;
// below FALL_HURT_SPEED_DIE it kills
static TweakFloat FALL_HURT_SPEED_H = 0.33f;
static TweakFloat FALL_HURT_SPEED_V = -0.25f;
static TweakFloat FALL_HURT_MULT_H = 100.0f;
static TweakFloat FALL_HURT_MULT_V = 400.0f;
static TweakFloat FALL_HURT_SPEED_DIE = -0.6f;

int32 CPed::ProcessEntityCollision(CEntity *pEntity, CColPoint *aColPoints)
{
    float aLegLineRatios[2] = {1.0f, 1.0f};
    CColPoint aLegColPoints[2];
    CVector vecHitHead_LegNormal(0.0f, 0.0f, 1.0f);
    bool bProcessingBoat = false;
    bool bDoLegLine = false;
    float fGroundColLineOffset = 0.15f * CTimer::GetTimeStep();
    float fTopOfCol = 0.94f;
    CColModel *pPedCol = &CModelInfo::GetColModel(m_nModelIndex);
    CCollisionData *pColData = pPedCol->GetCollisionData();

    float fOriginalHeading = -1001.0f;
    if (m_nPedFlags.bTestForBlockedPositions && GetUsesCollision())
    {
        if (IsPlayer() && TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_AIMWEAPON &&
            GetPedIntelligence()->GetTaskUseGun() && GetPedIntelligence()->GetTaskUseGun()->GetWeaponInfo() &&
            (GetPedIntelligence()->GetTaskUseGun()->GetWeaponInfo()->m_nFlags & WEAPONINFO_AIMWITHARM))
        {
            fOriginalHeading = GetHeading();
            SetHeading(CMaths::ATan2(-TheCamera.Cams[TheCamera.ActiveCam].Front.x,
                                     TheCamera.Cams[TheCamera.ActiveCam].Front.y));
        }
        pPedCol = &CTempColModels::ms_colModelPed2;
        pColData = pPedCol->GetCollisionData();
    }

    if (!GetUsesCollision() && !m_nPhysicalFlags.bForceHitReturnFalse)
        return 0;

    if (pEntity->GetIsTypeVehicle() && ((CVehicle *)pEntity)->GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
        bProcessingBoat = true;

    if (!m_nPhysicalFlags.bSkipLineCol && !m_nPhysicalFlags.bHalfSpeedCollision &&
        !m_nPhysicalFlags.bForceHitReturnFalse && !m_pAttachToEntity && !pEntity->GetIsTypePed())
    {
        if (!m_nFlags.bCollisionProcessed)
            SetCollisionProcessed(true);

        pColData->m_pLineArray[0].m_vecStart.z = 0.0f;
        pColData->m_pLineArray[0].m_vecEnd.z = -1.0f;

        if (GetWasStanding())
            pColData->m_pLineArray[0].m_vecEnd.z -= fGroundColLineOffset;

        fTopOfCol = pColData->m_pSphereArray[2].m_vecCentre.z + pColData->m_pSphereArray[2].m_fRadius;
        if (m_nPedFlags.bCheckColAboveHead)
        {
            float fDistGroundToCol =
                pColData->m_pSphereArray[0].m_vecCentre.z - pColData->m_pSphereArray[0].m_fRadius + 1.0f;

            pColData->m_pLineArray[1].m_vecStart.z = fTopOfCol;
            pColData->m_pLineArray[1].m_vecStart.z -= fDistGroundToCol;
            pColData->m_pLineArray[1].m_vecEnd.z = fTopOfCol;
            pColData->m_pLineArray[1].m_vecEnd.z += fDistGroundToCol;
        }

        if (m_nPedFlags.bCheckColAboveHead)
        {
            pColData->m_nNoOfLines = 2;
            bDoLegLine = true;
            pPedCol->SetBoundRadius(pColData->m_pLineArray[1].m_vecEnd.z);
            pPedCol->SetBoundBoxMaxZ(pColData->m_pLineArray[1].m_vecEnd.z);
            pPedCol->SetBoundBoxMinZ(pColData->m_pLineArray[0].m_vecEnd.z);
        }
        else
        {
            pColData->m_nNoOfLines = 1;
            bDoLegLine = true;
            pPedCol->SetBoundRadius(CMaths::Abs(pColData->m_pLineArray[0].m_vecEnd.z));
            pPedCol->SetBoundBoxMaxZ(0.95f);
            pPedCol->SetBoundBoxMinZ(pColData->m_pLineArray[0].m_vecEnd.z);
        }
    }
    else
    {
        pColData->m_nNoOfLines = 0;
        pPedCol->SetBoundRadius(1.0f);
        pPedCol->SetBoundBoxMaxZ(0.95f);
        pPedCol->SetBoundBoxMinZ(-1.0f);
    }

    bool bGetAllCollisions = false;
    if (GetIsStuck() && (pEntity->GetIsTypeBuilding() || ((CPhysical *)pEntity)->m_nPhysicalFlags.bInfiniteMass))
        bGetAllCollisions = true;

    int32 nNoOfCollisions =
        CCollision::ProcessColModels(GetMatrix(), *pPedCol, pEntity->GetMatrix(), pEntity->GetColModel(), aColPoints,
                                     aLegColPoints, aLegLineRatios, bGetAllCollisions);
    float fOldZPos = GetMatrix().GetTranslate().z;

    if (bDoLegLine)
    {
        pColData->m_nNoOfLines = 0;
        pPedCol->SetBoundRadius(1.0f);
        pPedCol->SetBoundBoxMinZ(-1.0f);
        pPedCol->SetBoundBoxMaxZ(0.95f);

        if (aLegLineRatios[0] < 1.0f)
        {
            if (!GetIsStanding() || GetMatrix().GetTranslate().z < aLegColPoints[0].m_vecPosition.z + 1.0f ||
                (bProcessingBoat && GetMatrix().GetTranslate().z < aLegColPoints[0].m_vecPosition.z + 3.0f))
            {
                bool bDownwardCollision = false;
                for (int c = 0; c < nNoOfCollisions; c++)
                {
                    if (aColPoints[c].m_vecNormal.z < -0.867f)
                        bDownwardCollision = true;
                }

                if (IsPlayer())
                {
                    static float PLAYER_LIGHTING_CHANGE_RATE = 0.1f;
                    float fChangeRate = PLAYER_LIGHTING_CHANGE_RATE * CTimer::GetTimeStep();
                    m_lightingFromCollision =
                        fChangeRate * CColTriangle::CalculateLighting(aLegColPoints[0].m_dataB.m_lighting, 0.5f) +
                        (1.0f - fChangeRate) * m_lightingFromCollision;
                }
                else
                    m_lightingFromCollision =
                        CColTriangle::CalculateLighting(aLegColPoints[0].m_dataB.m_lighting, 0.5f);

                if (!GetIsStanding() && (pEntity->GetIsTypeVehicle() || pEntity->GetIsTypeObject()))
                {
                    m_pGroundPhysical = (CPhysical *)pEntity;
                    REGREF(m_pGroundPhysical, (CEntity **)&m_pGroundPhysical);
                    m_vecGroundOffset = aLegColPoints[0].m_vecPosition - pEntity->GetPosition();
                    m_pEntityStandingOn = pEntity;
                    REGREF(m_pEntityStandingOn, &m_pEntityStandingOn);

                    if (pEntity->GetIsTypeVehicle() && ((CVehicle *)pEntity)->GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
                        m_nPedFlags.bOnBoat = true;
                    else
                        m_nPedFlags.bOnBoat = false;

                    if (pEntity->GetIsTypeVehicle())
                        m_lightingFromCollision = m_pGroundPhysical->m_lightingFromCollision;
                }
                else
                {
                    m_pEntityStandingOn = pEntity;
                    REGREF(m_pEntityStandingOn, &m_pEntityStandingOn);
                    m_nPedFlags.bTryingToReachDryLand = false;
                    m_nPedFlags.bOnBoat = false;
                }

                if (m_nPedFlags.bCheckColAboveHead && aLegLineRatios[1] < 1.0f)
                {
                    if (aLegColPoints[1].m_vecPosition.z < m_fHitHeadHeight &&
                        (!pEntity->GetIsPhysical() || ((CPhysical *)pEntity)->m_nPhysicalFlags.bInfiniteMassFixed))
                        m_fHitHeadHeight = aLegColPoints[1].m_vecPosition.z;
                }

                if ((!m_nPedFlags.bHeadStuckInCollision ||
                     aLegColPoints[0].m_vecPosition.z + 1.0f < GetMatrix().GetTranslate().z ||
                     (pEntity->GetIsTypeBuilding() &&
                      DotProduct(aLegColPoints[0].m_vecNormal, m_vecMoveSpeed) > 0.0f)) &&
                    !bDownwardCollision)
                {
                    if (m_fHitHeadHeight < PED_NO_HIT_HEAD_HEIGHT)
                    {
                        float fOldZ = GetMatrix().GetTranslate().z;
                        if (fTopOfCol + (aLegColPoints[0].m_vecPosition.z + 1.0f) > m_fHitHeadHeight)
                        {
                            vecHitHead_LegNormal = aLegColPoints[0].m_vecNormal;
                            GetMatrix().GetTranslate().z =
                                CMaths::Min(m_fHitHeadHeight - fTopOfCol, aLegColPoints[0].m_vecPosition.z + 1.0f);
                        }
                        else
                            GetMatrix().GetTranslate().z = aLegColPoints[0].m_vecPosition.z + 1.0f;
                    }
                    else
                    {
                        GetMatrix().GetTranslate().z = aLegColPoints[0].m_vecPosition.z + 1.0f;
                        if (m_nPedFlags.bHeadStuckInCollision)
                            m_nPedFlags.bHeadStuckInCollision = false;
                    }
                }
                else if (m_nPedFlags.bHeadStuckInCollision)
                {
                    if (!pEntity->GetIsTypeVehicle())
                        vecHitHead_LegNormal = aLegColPoints[0].m_vecNormal;
                }

                m_LastMaterialToHaveBeenStandingOn = aLegColPoints[0].GetSurfaceTypeB();
                m_vecGroundNormal = aLegColPoints[0].m_vecNormal;

                if (g_surfaceInfos.IsSteepSlope(m_LastMaterialToHaveBeenStandingOn))
                    m_nPedFlags.bHitSteepSlope = true;
            }

            float fHitGround = 0.0f, fHurtSpdHorz = FALL_HURT_SPEED_H, fHurtSpdVert = FALL_HURT_SPEED_V;
            if (GetPedState() == PED_IDLE)
            {
                fHurtSpdHorz = 0.66f;
                fHurtSpdVert = -0.375f;
            }

            CAnimBlendAssociation *pAnim = RpAnimBlendClumpGetAssociation((RpClump *)m_pRwObject, ANIM_STD_FALL);

            CVector vecLandSpeed = m_vecMoveSpeed;
            if (pEntity->GetIsPhysical())
                vecLandSpeed -= ((CPhysical *)pEntity)->m_vecMoveSpeed;

            // clang-format off
            if (!GetWasStanding() && ((fHitGround = vecLandSpeed.Magnitude2D()) > fHurtSpdHorz && !m_nPedFlags.bPushedAlongByCar || vecLandSpeed.z < fHurtSpdVert) &&
                m_pNOCollisionVehicle != pEntity && m_pMyVehicle != pEntity)
            // clang-format on
            {
                float fHorzThreshHold = 0.25f;
                float fVertThreshHold = -0.25f;
                if (g_surfaceInfos.IsSoftLanding(aLegColPoints[0].GetSurfaceTypeB()))
                {
                    fHorzThreshHold = 0.375f;
                    fVertThreshHold = -0.375f;
                }

                float fHitGroundHorz = FALL_HURT_MULT_H * CMaths::Max(0.0f, fHitGround - fHorzThreshHold);
                fHitGround = fHitGroundHorz + FALL_HURT_MULT_V * CMaths::Max(0.0f, fVertThreshHold - vecLandSpeed.z);

                if (vecLandSpeed.z < FALL_HURT_SPEED_DIE)
                    fHitGround = 500.0f;

                uint8 dir = 2;
                if (vecLandSpeed.x > 0.01f || vecLandSpeed.x < -0.01f || vecLandSpeed.y > 0.01f ||
                    vecLandSpeed.y < -0.01f)
                    dir = GetLocalDirection(-1.0f * vecLandSpeed);

                CEventDamage event(pEntity, CTimer::GetTimeInMilliseconds(), WEAPONTYPE_FALL, PED_SPHERE_CHEST, dir,
                                   false, false);
                if (event.AffectsPed(this))
                {
                    CPedDamageResponseCalculator damageResponseCalculator(pEntity, fHitGround, WEAPONTYPE_FALL,
                                                                          PED_SPHERE_CHEST, false);
                    damageResponseCalculator.ComputeDamageResponse(this, event.GetDamageResponseData(), true);
                    GetPedIntelligence()->AddEvent(event, false);
                }
            }
            else if (!GetWasStanding() && pAnim && vecLandSpeed.z < -0.016f * CTimer::GetTimeStep() &&
                     m_pMyVehicle != pEntity)
            {
                CEventDamage event(pEntity, CTimer::GetTimeInMilliseconds(), WEAPONTYPE_FALL, PED_SPHERE_CHEST, 2,
                                   false, false);
                if (event.AffectsPed(this))
                {
                    CPedDamageResponseCalculator damageResponseCalculator(pEntity, 15.0f, WEAPONTYPE_FALL,
                                                                          PED_SPHERE_CHEST, false);
                    damageResponseCalculator.ComputeDamageResponse(this, event.GetDamageResponseData(), true);
                    GetPedIntelligence()->AddEvent(event, false);
                }
            }

            m_vecMoveSpeed.z = 0.0f;
            SetIsStanding(true);

            if (GetMatrix().GetTranslate().z > fOldZPos + 0.1f && pColData->m_nNoOfLines == 0 && IsPlayer())
                nNoOfCollisions = CCollision::ProcessColModels(GetMatrix(), *pPedCol, pEntity->GetMatrix(),
                                                               pEntity->GetColModel(), aColPoints, NULL, NULL, false);
        }
        else
        {
            if (m_nPedFlags.bCheckColAboveHead && aLegLineRatios[1] < 1.0f)
            {
                if (aLegColPoints[1].m_vecPosition.z < m_fHitHeadHeight &&
                    (!pEntity->GetIsPhysical() || ((CPhysical *)pEntity)->m_nPhysicalFlags.bInfiniteMassFixed))
                {
                    m_fHitHeadHeight = aLegColPoints[1].m_vecPosition.z;

                    if (GetIsStanding() && m_fHitHeadHeight < GetPosition().z + fTopOfCol)
                        GetMatrix().tz = m_fHitHeadHeight - fTopOfCol;
                }
            }
            m_nPedFlags.bOnBoat = false;
        }
    }

    for (int i = 0; i < nNoOfCollisions; i++)
    {
        if (m_nPedFlags.bTestForBlockedPositions && GetUsesCollision() &&
            aColPoints[i].GetPieceTypeA() >= PED_SPHERE_CHEST)
        {
            bool bUseBlockedPoints = true;
            bool bUseUpperPoints = true;
            bool bUseLowerPoints = true;
            if (pEntity->GetIsTypePed())
            {
                bUseLowerPoints = false;
                if (((CPed *)pEntity)->m_nPedFlags.bFallenDown)
                    bUseBlockedPoints = false;
                else if (((CPed *)pEntity)->m_nPedFlags.bIsDucking)
                    bUseUpperPoints = false;
            }

            if (aColPoints[i].GetPieceTypeA() == PED_SPHERE_UPPERARM_R && bUseUpperPoints && bUseBlockedPoints)
                m_nPedFlags.bRightArmBlocked = true;
            else if (aColPoints[i].GetPieceTypeA() == PED_SPHERE_UPPERARM_L && bUseUpperPoints && bUseBlockedPoints)
                m_nPedFlags.bLeftArmBlocked = true;
            else if (aColPoints[i].GetPieceTypeA() == PED_SPHERE_LEG_R && bUseBlockedPoints)
                m_nPedFlags.bDuckRightArmBlocked = true;
            else if (aColPoints[i].GetPieceTypeA() == PED_SPHERE_MIDSECTION && bUseLowerPoints && bUseBlockedPoints)
                m_nPedFlags.bMidriffBlockedForJump = true;

            if (i < nNoOfCollisions - 1)
            {
                for (int j = i; j < nNoOfCollisions - 1; j++)
                    aColPoints[j] = aColPoints[j + 1];
                i--;
            }
            nNoOfCollisions--;
        }
        else if (pEntity->GetIsTypeVehicle() && ((CVehicle *)pEntity)->GetVehicleType() == VEHICLE_TYPE_TRAIN &&
                 ((CPhysical *)pEntity)->m_nPhysicalFlags.bInfiniteMass)
        {
            if (aColPoints[i].GetNormal().z < 0.0f)
            {
                aColPoints[i].m_vecNormal.z = 0.0f;
                aColPoints[i].GetNormal().Normalise();
            }
        }
    }

    if (fOriginalHeading > -1000.0f)
        SetHeading(fOriginalHeading);

    if ((pEntity->GetIsTypeBuilding() || pEntity->GetIsStatic()) && GetWasStanding())
    {
        for (int32 i = 0; i < nNoOfCollisions; i++)
        {
            CVector vecNormal = aColPoints[i].m_vecNormal;
            float mag2d = 0.0f;
            if (vecNormal.z < -0.99f && aColPoints[i].GetPieceTypeA() == PED_COL_SPHERE_HEAD && IsPlayer())
            {
                mag2d = CMaths::Sqrt(m_vecMoveSpeed.x * m_vecMoveSpeed.x + m_vecMoveSpeed.y * m_vecMoveSpeed.y);
                if (mag2d < 0.001f)
                    mag2d = 0.001f;
                vecNormal.x = -m_vecMoveSpeed.x / mag2d;
                vecNormal.y = -m_vecMoveSpeed.y / mag2d;

                GetMatrix().GetTranslate().z -= 0.05f;
                m_nPedFlags.bHeadStuckInCollision = true;
                m_nPedFlags.bHitSteepSlope = true;
            }
            else
            {
                mag2d = CMaths::Sqrt(vecNormal.x * vecNormal.x + vecNormal.y * vecNormal.y);
                if (mag2d != 0.0f)
                {
                    vecNormal.x /= mag2d;
                    vecNormal.y /= mag2d;
                }
            }

            vecNormal.Normalise();
            aColPoints[i].SetNormal(vecNormal);

            if (g_surfaceInfos.IsSteepSlope(aColPoints[i].GetSurfaceTypeB()))
                m_nPedFlags.bHitSteepSlope = true;
        }
    }

    if (vecHitHead_LegNormal.z < 1.0f)
    {
        aColPoints[nNoOfCollisions].GetNormal().x = vecHitHead_LegNormal.x;
        aColPoints[nNoOfCollisions].m_vecNormal.y = vecHitHead_LegNormal.y;
        aColPoints[nNoOfCollisions].m_vecNormal.z = 0.0f;
        aColPoints[nNoOfCollisions].GetNormal().Normalise();

        aColPoints[nNoOfCollisions].m_vecPosition = GetPosition() - 0.35f * aColPoints[nNoOfCollisions].m_vecNormal;
        nNoOfCollisions++;
        m_nPedFlags.bHitSteepSlope = true;
    }

    if (nNoOfCollisions > 0 || aLegLineRatios[0] < 1.0f)
    {
        AddCollisionRecord(pEntity);
        if (!pEntity->GetIsTypeBuilding())
            ((CPhysical *)pEntity)->AddCollisionRecord(this);

        if (nNoOfCollisions > 0 && (pEntity->GetIsTypeBuilding() || pEntity->GetIsStatic()))
            SetHasHitWall(true);
    }

    return nNoOfCollisions;
}

int32 CPed::GetLocalDirection(const CVector2D &dir)
{
    float theta, angle;
    int32 quadrant;

    theta = CMaths::ATan2(-dir.x, dir.y);

    angle = theta - m_fCurrentHeading;

    angle += PI / 4.0f;

    while (angle < 0.0f)
        angle += TWOPI;

    quadrant = angle / HALFPI;

    while (quadrant > 3)
        quadrant -= 4;

    return quadrant;
}

static void particleProduceFootSplash(CPed *ThePed, const CVector &Position, float Size, int32 ParticleCount)
{
    if (ThePed->GetIsOnScreen() == true)
    {
        CVector vec = Position - TheCamera.GetPosition();
        vec.z = 0.0f;
        if (vec.MagnitudeSqr() > 10.0f * 10.0f)
            return;

        const float SPLASH_RADIUS = 0.1f;

        FxPrtMult_c fxMults(1.0f, 1.0f, 1.0f, 0.1f, 0.15f, 0.0f, 0.15f);

        for (int32 i = 0; i < ParticleCount; i++)
        {
            CVector pos = Position;
            pos.x += CGeneral::GetRandomNumberInRange(-SPLASH_RADIUS, SPLASH_RADIUS);
            pos.y += CGeneral::GetRandomNumberInRange(-SPLASH_RADIUS, SPLASH_RADIUS);

            RwV3d zeroVec = {0.0f, 0.0f, 0.0f};
            CVector speed = ThePed->GetMatrix().GetForward() * 1.5f;

            g_fx.m_fxSysSplash->AddParticle((RwV3d *)&pos, &zeroVec, 0.0f, &fxMults, -1.0f, 1.2f, 0.6f, false);
            g_fx.m_fxSysSplash->AddParticle((RwV3d *)&pos, (RwV3d *)&speed, 0.0f, &fxMults, -1.0f, 1.2f, 0.6f, false);
        }
    }
}

static void particleProduceFootDust(CPed *ThePed, const CVector &Position, float Size, int32 ParticleCount)
{
    if (ThePed->GetIsOnScreen() == true)
    {
        CVector vec = Position - TheCamera.GetPosition();
        vec.z = 0.0f;
        if (vec.MagnitudeSqr() > 10.0f * 10.0f)
            return;

        const float FOOTDUST_VAR_POS = 0.1f;
        const float FOOTDUST_VAR_SPEED = 0.15f;

        FxPrtMult_c fxMults(1.0f, 1.0f, 1.0f, 0.1f, 0.15f, 0.0f, 0.15f);

        if (g_surfaceInfos.ProducesFootDust(ThePed->m_LastMaterialToHaveBeenStandingOn))
        {
            for (int32 i = 0; i < ParticleCount; i++)
            {
                CVector pos = Position;
                pos.x += CGeneral::GetRandomNumberInRange(-FOOTDUST_VAR_POS, FOOTDUST_VAR_POS);
                pos.y += CGeneral::GetRandomNumberInRange(-FOOTDUST_VAR_POS, FOOTDUST_VAR_POS);

                CVector speed;
                speed.x = CGeneral::GetRandomNumberInRange(-FOOTDUST_VAR_SPEED, FOOTDUST_VAR_SPEED);
                speed.y = CGeneral::GetRandomNumberInRange(-FOOTDUST_VAR_SPEED, FOOTDUST_VAR_SPEED);
                speed.z = 0.0f;

                if (!g_bUsingAnimViewer)
                {
                    g_fx.m_fxSysSmoke2->AddParticle((RwV3d *)&pos, (RwV3d *)&speed, 0.0f, &fxMults, -1.0f, 1.2f, 0.6f,
                                                    false);
                }
            }
        }
    }
}

void CPed::DoFootLanded(bool left, bool8 doWobble)
{
    if (!m_nPedFlags.bCalledPreRender || m_nFlags.bDontUpdateHierarchy)
        return;

    CVector vec;

    if (left)
        GetBonePosition((RwV3d &)vec, BONETAG_L_FOOT, false);
    else
        GetBonePosition((RwV3d &)vec, BONETAG_R_FOOT, false);

    {
        const CVector vecFwd = GetMatrix().GetForward();
        const CVector vecRgt = GetMatrix().GetRight();
        vec.z -= 0.1f;
        vec += 0.2f * vecFwd;

        if (m_nPedFlags.bDoBloodyFootprints && CLocalisation::Blood())
        {
            CShadows::AddPermanentShadow(SHAD_TYPE_DARK, gpBloodPoolTex, &vec, vecFwd.x * 0.26f, vecFwd.y * 0.26f,
                                         vecRgt.x * 0.14f, vecRgt.y * 0.14f, 255, 200, 0, 0, 4.0f, 3000, 1.0f);
            if (m_nTimeOfDeath > 20)
                m_nTimeOfDeath -= 20;
            else
            {
                m_nTimeOfDeath = 0;
                m_nPedFlags.bDoBloodyFootprints = false;
            }
        }

        if (g_surfaceInfos.LeavesFootsteps(m_LastMaterialToHaveBeenStandingOn) &&
            (TheCamera.GetPosition() - GetPosition()).Magnitude2D() < 10.0f)
        {
            CShadows::AddPermanentShadow(SHAD_TYPE_DARK, gpShadowPedTex, &vec, vecFwd.x * -0.26f, vecFwd.y * -0.26f,
                                         vecRgt.x * -0.1f, vecRgt.y * -0.1f, 120, 250, 250, 50, 4.0f,
                                         IsPlayer() ? 5000 : 2000, 1.0f);
        }

        if (CWeather::Rain > 0.1f && !CCullZones::CamNoRain() && !CCullZones::PlayerNoRain() &&
            CGame::currArea == AREA_MAIN_MAP)
        {
            particleProduceFootSplash(this, vec, 0.0f, 4);
        }

        particleProduceFootDust(this, vec, 0.0f, 4);
    }

    if (doWobble)
    {
        m_wobble = TWOPI;
        m_wobbleSpeed =
            (m_vecCurrentVelocity.x * m_vecCurrentVelocity.x + m_vecCurrentVelocity.y * m_vecCurrentVelocity.y) *
                20.0f +
            0.4f;
    }

    if (m_nPhysicalFlags.bIsInWater)
    {
        CVector pedPos = GetPosition();
        float waterHeight;
        bool bWaterFound = CWaterLevel::GetWaterLevel(pedPos.x, pedPos.y, pedPos.z + 1.5f, &waterHeight, true, NULL);
        CVector ripplePos = pedPos + m_vecMoveSpeed * CTimer::GetTimeStep() * 2.0f;
        ripplePos.z = waterHeight;

        if (pedPos.z - 0.4f > waterHeight)
        {
            g_fx.TriggerFootSplash(ripplePos);

            m_PedAudioEntity.AddAudioEvent(AUDIO_EVENT_PED_FOOTSTEP_LEFT, 0.0f, 1.0f, NULL, SURFACE_TYPE_WATER_SHALLOW,
                                           0, 0);
        }
    }
    else if (g_surfaceInfos.IsShallowWater(m_LastMaterialToHaveBeenStandingOn))
    {
        CVector footPos = vec;
        static float yOffset = -0.2f;
        static float zOffset = 0.3f;
        footPos.z += zOffset;
        footPos += GetForward() * yOffset;
        g_fx.TriggerFootSplash(footPos);

        m_PedAudioEntity.AddAudioEvent(AUDIO_EVENT_PED_FOOTSTEP_LEFT, 0.0f, 1.0f, NULL, SURFACE_TYPE_WATER_SHALLOW, 0,
                                       0);
    }
}

// The original defines PlayFootSteps right after DoFootLanded (DWARF lines 4649 and 4761): on arm64 the FDE of
// CEventSoundQuiet's destructor, first referenced here, then sits where the original's does.
void CPed::PlayFootSteps()
{
    CAnimBlendAssociation *pAnim = RpAnimBlendClumpGetFirstAssociation((RpClump *)m_pRwObject);
#ifdef SAMP_BUILD
    if (!pAnim)
        return;
#endif
    CAnimBlendAssociation *pWalk = NULL;
    CAnimBlendAssociation *pSkid = NULL;
    float partialBlend = 0.0f;
    float walkcycleBlend = 0.0f;

    bool8 doWobble = false;
    int32 animId = pAnim->GetAnimId();
    if (animId == ANIM_STD_WALK || animId == ANIM_STD_RUN || animId == ANIM_STD_RUNFAST)
        doWobble = true;

    bool bThisPedIsSkater = (m_pPedStats == CPedStats::GetPedStatInfo(PEDSTAT_SKATER));

    if (m_nPedFlags.bDoBloodyFootprints && m_nTimeOfDeath > 0 && m_nTimeOfDeath < 300)
    {
        if (--m_nTimeOfDeath == 0)
            m_nPedFlags.bDoBloodyFootprints = false;
    }

    if (!m_nPedFlags.bIsStanding)
        return;

    while (pAnim)
    {
        // the user flags: USER1 marks a walk cycle, USER3 an animation not counted as a partial
        if (pAnim->IsFlagSet(ABA_FLAG_USER1))
        {
            pWalk = pAnim;
            walkcycleBlend += pAnim->GetBlendAmount();
        }
        else if (!pAnim->IsFlagSet(ABA_FLAG_USER3) && pAnim->GetAnimId() != ANIM_MELEE_IDLE &&
                 (pAnim->IsFlagSet(ABA_FLAG_ISPARTIAL) || !m_nPedFlags.bIsDucking))
        {
            partialBlend += pAnim->GetBlendAmount();
        }

        pAnim = RpAnimBlendGetNextAssociation(pAnim);
    }

    if (walkcycleBlend > 0.5f && pWalk != NULL && partialBlend < 1.0f)
    {
        float leftFootLanded = pWalk->GetTotalTime() * (1.0f / 15.0f);
        float rightFootLanded = pWalk->GetTotalTime() * 0.5f + leftFootLanded;

        if (m_nPedFlags.bIsDucking)
        {
            leftFootLanded += 0.2f;
            rightFootLanded += 0.2f;
        }

        float rightFootDown;

        if (bThisPedIsSkater)
        {
            CVector vec;
            const CRGBA colSand(170, 165, 140, 255);
            float leftFootDown = 0.0f;
            // unused: the DWARF lists them (lines 4880 and 4881, static locals at the function's scope, LLVM 5's
            // place for a block's statics) with no location and no value
            static float fWalkLeft;
            static float fWalkRight;

            if (pWalk->GetAnimId() == ANIM_STD_WALK)
                rightFootDown = 8.0f / 15.0f;
            else
                rightFootDown = 5.0f / 15.0f;

            float fVolume = 1.0f;
            switch (g_surfaceInfos.GetAdhesionGroup(m_LastMaterialToHaveBeenStandingOn))
            {
            case ADHESION_GROUP_LOOSE:
                fVolume = 0.5f;
                if (CGeneral::GetRandomNumber() & 127)
                    m_extractedVelocity *= 0.5f;
                break;
            case ADHESION_GROUP_SAND:
                fVolume = 0.0f;
                if (CGeneral::GetRandomNumber() & 63)
                    m_extractedVelocity *= 0.2f;
                break;
            case ADHESION_GROUP_WET:
                fVolume = 0.0f;
                m_extractedVelocity *= 0.3f;
                break;
            }

            if (fVolume > 0.0f)
            {
                if (pWalk->GetCurrentTime() > leftFootDown &&
                    pWalk->GetCurrentTime() - pWalk->GetTimeStep() <= leftFootDown)
                {
                    if (m_PedAudioEntity.IsInitialised())
                    {
                        float fFrequencyScaling = 1.0f;
                        if (pWalk->GetAnimId() == ANIM_STD_WALK)
                            fFrequencyScaling = 0.75f;
                        m_PedAudioEntity.AddAudioEvent(AUDIO_EVENT_PED_SKATE_LEFT, 20.0f * CMaths::Log10(fVolume),
                                                       fFrequencyScaling, NULL, 0, 0, 0);
                    }
                }
                else if (pWalk->GetCurrentTime() > rightFootDown &&
                         pWalk->GetCurrentTime() - pWalk->GetTimeStep() <= rightFootDown)
                {
                    if (m_PedAudioEntity.IsInitialised())
                    {
                        float fFrequencyScaling = 1.0f;
                        if (pWalk->GetAnimId() == ANIM_STD_WALK)
                            fFrequencyScaling = 0.75f;
                        m_PedAudioEntity.AddAudioEvent(AUDIO_EVENT_PED_SKATE_RIGHT, 20.0f * CMaths::Log10(fVolume),
                                                       fFrequencyScaling, NULL, 0, 0, 0);
                    }
                }
            }
        }
        else
        {
            if (pWalk->GetCurrentTime() >= leftFootLanded &&
                pWalk->GetCurrentTime() - pWalk->GetTimeStep() < leftFootLanded)
            {
                if (IsPlayer() && GetPlayerData())
                {
                    float vol = 0.0f;
                    bool bDoingRobbery = false;
                    if (GetPlayerData()->m_pClothes->GetIsWearingBalaclava())
                        bDoingRobbery = true;

                    switch (m_eMoveState)
                    {
                    case PEDMOVE_SPRINT:
                        vol = 65.0f;
                        if (!bDoingRobbery)
                            vol = 55.0f;
                        break;
                    case PEDMOVE_JOG:
                    case PEDMOVE_RUN:
                        if (GetPlayerData()->m_moveBlendRatio < 2.0f)
                        {
                            if (bDoingRobbery && GetPlayerData()->m_moveBlendRatio > 1.1f)
                                vol = (GetPlayerData()->m_moveBlendRatio - 1.0f) * 20.0f + 30.0f;
                            else if (GetPlayerData()->m_moveBlendRatio > 1.5f)
                                vol = (GetPlayerData()->m_moveBlendRatio - 1.0f) * 15.0f + 30.0f;
                        }
                        else
                            vol = bDoingRobbery ? 55.0f : 45.0f;
                        break;
                    }

                    if (vol > 0.0f)
                    {
                        CEventSoundQuiet eventFootstepNoise(this, vol, -1, CVector(0.0f, 0.0f, 0.0f));
                        GetEventGlobalGroup()->Add(eventFootstepNoise, false);
                    }
                }

                float fVolumeOffsetdB, fRelativeFrequency = 1.0f;
                if (m_nPedFlags.bIsDucking)
                {
                    fVolumeOffsetdB = -18.0f;
                    fRelativeFrequency = 0.8f;
                }
                else
                {
                    switch (m_eMoveState)
                    {
                    case PEDMOVE_RUN:
                        fVolumeOffsetdB = -6.0f;
                        fRelativeFrequency = 1.1f;
                        break;
                    case PEDMOVE_SPRINT:
                        fVolumeOffsetdB = 0.0f;
                        fRelativeFrequency = 1.2f;
                        break;
                    default:
                        fVolumeOffsetdB = -12.0f;
                        fRelativeFrequency = 0.9f;
                        break;
                    }

                    if (m_motionAnimGroup == ANIM_PLAYER_SNEAK_PED)
                    {
                        fVolumeOffsetdB -= 6.0f;
                        fRelativeFrequency -= 0.1f;
                    }
                }

                if (m_PedAudioEntity.IsInitialised())
                    m_PedAudioEntity.AddAudioEvent(AUDIO_EVENT_PED_FOOTSTEP_LEFT, fVolumeOffsetdB, fRelativeFrequency,
                                                   NULL, 0, 0, 0);

                DoFootLanded(true, doWobble);
            }
            else if (pWalk->GetCurrentTime() >= rightFootLanded &&
                     pWalk->GetCurrentTime() - pWalk->GetTimeStep() < rightFootLanded)
            {
                float fVolumeOffsetdB, fRelativeFrequency = 1.0f;
                if (m_nPedFlags.bIsDucking)
                {
                    fVolumeOffsetdB = -18.0f;
                    fRelativeFrequency = 0.8f;
                }
                else
                {
                    switch (m_eMoveState)
                    {
                    case PEDMOVE_RUN:
                        fVolumeOffsetdB = -6.0f;
                        fRelativeFrequency = 1.1f;
                        break;
                    case PEDMOVE_SPRINT:
                        fVolumeOffsetdB = 0.0f;
                        fRelativeFrequency = 1.2f;
                        break;
                    default:
                        fVolumeOffsetdB = -12.0f;
                        fRelativeFrequency = 0.9f;
                        break;
                    }

                    if (m_motionAnimGroup == ANIM_PLAYER_SNEAK_PED)
                    {
                        fVolumeOffsetdB -= 6.0f;
                        fRelativeFrequency -= 0.1f;
                    }
                }

                if (m_PedAudioEntity.IsInitialised())
                    m_PedAudioEntity.AddAudioEvent(AUDIO_EVENT_PED_FOOTSTEP_RIGHT, fVolumeOffsetdB, fRelativeFrequency,
                                                   NULL, 0, 0, 0);

                DoFootLanded(false, doWobble);
            }
        }
    }

    if (m_nPedFlags.bIsLanding)
    {
        CTask *taskPtr = GetPedIntelligence()->GetTaskActiveSimplest();
        if (taskPtr->GetTaskType() == CTaskTypes::TASK_SIMPLE_LAND)
        {
            if (((CTaskSimpleLand *)taskPtr)->RightFootLanded())
                DoFootLanded(false, true);
            else if (((CTaskSimpleLand *)taskPtr)->LeftFootLanded())
                DoFootLanded(true, true);
        }
    }
}

bool CPed::IsPedInControl()
{
    if (m_nPedFlags.bIsInTheAir || m_nPedFlags.bIsLanding)
        return false;

    if (!IsAlive() || m_nPedState == PED_ARRESTED)
        return false;

    return true;
}

bool CPed::IsPedShootable()
{
    return m_nPedState <= PED_STATES_CAN_SHOOT;
}

bool CPed::UseGroundColModel()
{
    return m_nPedState == PED_FALL || m_nPedState == PED_EVADE_DIVE || m_nPedState == PED_DIE ||
           m_nPedState == PED_DEAD;
}

bool CPed::CanSetPedState()
{
    return m_nPedState != PED_DIE && m_nPedState != PED_DEAD && m_nPedState != PED_ARRESTED &&
           m_nPedState != PED_ENTER_CAR && m_nPedState != PED_CARJACK && m_nPedState != PED_STEAL_CAR;
}

bool CPed::CanBeArrested()
{
    return m_nPedState != PED_DIE && m_nPedState != PED_DEAD && m_nPedState != PED_ARRESTED &&
           m_nPedState != PED_ENTER_CAR && m_nPedState != PED_EXIT_CAR;
}

bool CPed::CanStrafeOrMouseControl()
{
    return m_nPedState == PED_NONE || m_nPedState == PED_IDLE || m_nPedState == PED_FLEE_POSITION ||
           m_nPedState == PED_FLEE_ENTITY || m_nPedState == PED_ATTACK || m_nPedState == PED_FIGHT ||
           m_nPedState == PED_AIMGUN || m_nPedState == PED_ANSWER_MOBILE || m_nPedState == PED_JUMP;
}

RwObject *SetAtomicVisibilityCB(RwObject *pObject, void *data)
{
    if (CVisibilityPlugins::GetAtomicId((RpAtomic *)pObject) == (int32)(u_native)data)
        RpAtomicSetFlags((RpAtomic *)pObject, rpATOMICRENDER);
    else
        RpAtomicSetFlags((RpAtomic *)pObject, 0);

    return pObject;
}

Bool8 CPed::CanBeDeleted()
{
    if (m_nPedFlags.bInVehicle)
        return false;

    if (CPedGroups::ms_groups[FindPlayerPed(-1)->GetPlayerData()->m_PlayerGroup].GetGroupMembership()->IsFollower(this))
        return false;

    switch (CharCreatedBy)
    {
    case RANDOM_CHAR:
        return true;
    case MISSION_CHAR:
        return false;
    case REPLAY_CHAR:
        return false;
    default:
        return true;
    }
}

Bool8 CPed::CanBeDeletedEvenInVehicle()
{
    switch (CharCreatedBy)
    {
    case RANDOM_CHAR:
        return true;
    case MISSION_CHAR:
        return false;
    case REPLAY_CHAR:
        return false;
    default:
        return true;
    }
}

void CPed::AddWeaponModel(int32 weaponId)
{
    if (weaponId == -1)
        return;

    if (GetWeapon()->m_bDontPlaceInHand)
        return;

    CBaseModelInfo *pModelInfo = CModelInfo::GetModelInfo(weaponId);

    if (m_pWeaponClump)
        RemoveWeaponModel(-1);

    m_pWeaponClump = (RpClump *)pModelInfo->CreateInstance();

    if (m_pWeaponClump)
        m_pWeaponFlashFrame = CClumpModelInfo::GetFrameFromName(m_pWeaponClump, "gunflash");
    else
        m_pWeaponFlashFrame = NULL;

    pModelInfo->AddRef();

    WeaponModelInHand = weaponId;

    if (IsPlayer())
    {
        CWeapon *pWeapon = GetWeapon();
        // The type test comes first and the effect's test is
        // a nested `if` (line 6260's `&&` at column 52, after `GetWeaponType()==WEAPONTYPE_MOLOTOV` written without
        // spaces; line 6262's `if (` three tabs deep): SimplifyCFG folds the cheap model test into the type test's
        // block, and the split `and` keeps the two `this + slot * 32` apart on arm64 (MachineCSE doesn't reuse a cheap
        // value from a block that isn't an immediate predecessor).
        if (pWeapon->GetWeaponType() == WEAPONTYPE_MOLOTOV && weaponId == MODEL_MOLOTOV)
        {
            if (pWeapon->m_pWeaponFxSys == NULL)
            {
                RpHAnimHierarchy *pHierarchy = GetAnimHierarchyFromSkinClump((RpClump *)GetRwObject());
                int32 boneId = RpHAnimIDGetIndex(pHierarchy, BONETAG_R_HAND);
                RwMatrix *pPedHandMat = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[boneId];

                CVector offsetPos(0.0f, 0.0f, 0.0f);

                pWeapon->m_pWeaponFxSys = g_fxMan.CreateFxSystem("molotov_flame", &offsetPos, pPedHandMat, false);

                if (pWeapon->m_pWeaponFxSys)
                {
                    pWeapon->m_pWeaponFxSys->SetLocalParticles(true);
                    pWeapon->m_pWeaponFxSys->CopyParentMatrix();
                    pWeapon->m_pWeaponFxSys->Play();
                }
            }
        }
    }
}

void CPed::RemoveWeaponModel(int32 weaponId)
{
    if (IsPlayer())
    {
        CWeapon *pWeapon = GetWeapon();
        if (pWeapon->m_pWeaponFxSys)
        {
            g_fxMan.DestroyFxSystem(pWeapon->m_pWeaponFxSys);
            pWeapon->m_pWeaponFxSys = NULL;
        }
    }

    if (m_pWeaponClump)
    {
        if (weaponId == -1 ||
            CVisibilityPlugins::GetClumpModelInfo(m_pWeaponClump) == CModelInfo::GetModelInfo(weaponId))
        {
            CClumpModelInfo *pModelInfo = CVisibilityPlugins::GetClumpModelInfo(m_pWeaponClump);
            pModelInfo->RemoveRef();

            if (IsClumpSkinned(m_pWeaponClump))
                RpClumpForAllAtomics(m_pWeaponClump, AtomicRemoveAnimFromSkinCB, NULL);

            RpClumpDestroy(m_pWeaponClump);
            m_pWeaponClump = NULL;
            m_pWeaponFlashFrame = NULL;
        }
    }

    WeaponModelInHand = -1;
    m_nGunFlashBlendAmount = 0;
    m_nGunFlashBlendAmount2 = 0;
}

void CPed::AddGogglesModel(int32 weaponId, bool *pbEffectFlag)
{
    if (weaponId == -1)
        return;

    CBaseModelInfo *pModelInfo = CModelInfo::GetModelInfo(weaponId);

    if (m_pGogglesClump)
        RemoveGogglesModel();

    m_pGogglesClump = (RpClump *)pModelInfo->CreateInstance();
    pModelInfo->AddRef();

    m_pbGogglesEffect = pbEffectFlag;
    *pbEffectFlag = true;
}

void CPed::RemoveGogglesModel()
{
    if (m_pGogglesClump)
    {
        CClumpModelInfo *pModelInfo = CVisibilityPlugins::GetClumpModelInfo(m_pGogglesClump);
        pModelInfo->RemoveRef();

        if (IsClumpSkinned(m_pGogglesClump))
            RpClumpForAllAtomics(m_pGogglesClump, AtomicRemoveAnimFromSkinCB, NULL);

        RpClumpDestroy(m_pGogglesClump);
        m_pGogglesClump = NULL;

        if (m_pbGogglesEffect)
        {
            *m_pbGogglesEffect = false;
            m_pbGogglesEffect = NULL;
        }
    }
}

void CPed::PutOnGoggles()
{
    CWeapon *pWeapon;
    CWeaponInfo *pWepInfo = CWeaponInfo::GetWeaponInfo(WEAPONTYPE_INFRARED, 1);
    int32 modelId;

    pWeapon = &m_WeaponSlots[pWepInfo->m_nWeaponSlot];

    if (pWeapon->GetWeaponType() == WEAPONTYPE_NIGHTVISION || pWeapon->GetWeaponType() == WEAPONTYPE_INFRARED)
    {
        modelId = CWeaponInfo::GetWeaponInfo(pWeapon->GetWeaponType(), 1)->GetModelId();

        if (pWeapon->GetWeaponType() == WEAPONTYPE_INFRARED)
            AddGogglesModel(modelId, &CPostEffects::m_bInfraredVision);
        else
            AddGogglesModel(modelId, &CPostEffects::m_bNightVision);

        pWeapon->m_bDontPlaceInHand = true;

        if (pWeapon == GetWeapon())
            RemoveWeaponModel(modelId);
    }
}

void CPed::TakeOffGoggles()
{
    CWeapon *pWeapon;
    CWeaponInfo *pWepInfo = CWeaponInfo::GetWeaponInfo(WEAPONTYPE_INFRARED, 1);
    int32 modelId;

    pWeapon = &m_WeaponSlots[pWepInfo->m_nWeaponSlot];

    if (pWeapon->GetWeaponType() == WEAPONTYPE_NIGHTVISION || pWeapon->GetWeaponType() == WEAPONTYPE_INFRARED)
    {
        modelId = CWeaponInfo::GetWeaponInfo(pWeapon->GetWeaponType(), 1)->GetModelId();

        RemoveGogglesModel();

        pWeapon->m_bDontPlaceInHand = false;

        if (pWeapon == GetWeapon())
            AddWeaponModel(modelId);
    }
}

void CPed::RequestDelayedWeapon()
{
    if (m_eDelayedWeapon == WEAPONTYPE_UNIDENTIFIED)
        return;

    int32 id = CWeaponInfo::GetWeaponInfo(m_eDelayedWeapon, 1)->GetModelId();
    int32 id2 = CWeaponInfo::GetWeaponInfo(m_eDelayedWeapon, 1)->GetModelId2();

    if (id != -1)
        CStreaming::RequestModel(id, STREAMING_KEEP_IN_MEMORY);
    if (id2 != -1)
        CStreaming::RequestModel(id2, STREAMING_KEEP_IN_MEMORY);

    if ((id == -1 || CStreaming::HasModelLoaded(id)) && (id2 == -1 || CStreaming::HasModelLoaded(id2)))
    {
        GiveWeapon(m_eDelayedWeapon, m_delayedAmmo, false);
        m_eDelayedWeapon = WEAPONTYPE_UNIDENTIFIED;
    }
}

void CPed::GiveDelayedWeapon(eWeaponType weaponType, UInt32 ammo)
{
    if (!IsPlayer())
    {
        CTaskSimpleHoldEntity *pTask = GetPedIntelligence()->GetTaskHold(false);

        if (pTask && pTask->GetEntityBeingHeld() && pTask->GetBoneId() == PED_HANDR)
        {
            DropEntityThatThisPedIsHolding(true);
        }
    }

    if (m_eDelayedWeapon == WEAPONTYPE_UNIDENTIFIED)
    {
        m_eDelayedWeapon = weaponType;
        m_delayedAmmo = ammo;
        RequestDelayedWeapon();
    }
}

int32 CPed::GiveWeapon(eWeaponType weaponType, UInt32 ammoQuantity, bool GenerateOldWeaponPickup)
{
    int32 nSlot = GetWeaponSlot(weaponType);

    if (nSlot == -1)
        return 0;

    if (m_WeaponSlots[nSlot].m_eWeaponType == weaponType)
    {
        // a gift (flowers, a cane...) the ped already holds isn't topped up
        if (nSlot == WEAPONSLOT_TYPE_GIFT)
            return WEAPONSLOT_TYPE_GIFT;

        m_WeaponSlots[nSlot].m_nAmmoTotal += ammoQuantity;
        m_WeaponSlots[nSlot].m_nAmmoTotal = MIN(m_WeaponSlots[nSlot].m_nAmmoTotal, 99999);
        m_WeaponSlots[nSlot].Reload(this);

        if (m_WeaponSlots[nSlot].m_eState == WEAPONSTATE_OUT_OF_AMMO && m_WeaponSlots[nSlot].m_nAmmoTotal > 0)
            m_WeaponSlots[nSlot].m_eState = WEAPONSTATE_READY;
    }
    else
    {
        if (m_WeaponSlots[nSlot].m_eWeaponType != WEAPONTYPE_UNARMED)
        {
            if (CWeapon::WeaponGroupSharesAmmo(nSlot))
                ammoQuantity += m_WeaponSlots[nSlot].m_nAmmoTotal;

            RemoveWeaponModel(CWeaponInfo::GetWeaponInfo(m_WeaponSlots[nSlot].m_eWeaponType, 1)->GetModelId());

            if (GetWeaponSlot(weaponType) == GetWeaponSlot(WEAPONTYPE_INFRARED))
                RemoveGogglesModel();

            m_WeaponSlots[nSlot].Shutdown();
        }

        m_WeaponSlots[nSlot].Initialise(weaponType, ammoQuantity, this);

        if (nSlot == m_nCurrentWeapon && !m_nPedFlags.bInVehicle)
            AddWeaponModel(CWeaponInfo::GetWeaponInfo(GetWeapon()->GetWeaponType(), 1)->GetModelId());
    }

    if (m_WeaponSlots[nSlot].m_eState != WEAPONSTATE_OUT_OF_AMMO)
        m_WeaponSlots[nSlot].m_eState = WEAPONSTATE_READY;

    return nSlot;
}

int32 CPed::GetWeaponSlot(eWeaponType weaponType)
{
    return CWeaponInfo::GetWeaponInfo(weaponType, 1)->m_nWeaponSlot;
}

void CPed::SetCurrentWeapon(int weaponSlot)
{
    if (weaponSlot == -1)
        return;

    if (GetWeapon()->m_eWeaponType == WEAPONTYPE_UNARMED && m_nCurrentWeapon != WEAPONSLOT_TYPE_UNARMED)
        RemoveWeaponModel(CWeaponInfo::GetWeaponInfo(WEAPONTYPE_UNARMED, 1)->GetModelId());

    if (m_WeaponSlots[m_nCurrentWeapon].m_eWeaponType != WEAPONTYPE_UNARMED)
        RemoveWeaponModel(CWeaponInfo::GetWeaponInfo(m_WeaponSlots[m_nCurrentWeapon].m_eWeaponType, 1)->GetModelId());

    m_nCurrentWeapon = weaponSlot;

    if (GetPlayerData())
        GetPlayerData()->m_nChosenWeapon = weaponSlot;

    if (m_WeaponSlots[weaponSlot].m_eWeaponType != WEAPONTYPE_UNARMED)
        AddWeaponModel(CWeaponInfo::GetWeaponInfo(GetWeapon()->GetWeaponType(), 1)->GetModelId());
}

void CPed::SetCurrentWeapon(eWeaponType weaponType)
{
    int weaponSlot = GetWeaponSlot(weaponType);
    SetCurrentWeapon(weaponSlot);
}

void CPed::GrantAmmo(eWeaponType weaponType, UInt32 ammoQuantity)
{
    int32 slot = GetWeaponSlot(weaponType);

    if (slot != -1)
    {
        m_WeaponSlots[slot].m_nAmmoTotal += ammoQuantity;
        if (m_WeaponSlots[slot].m_nAmmoTotal > 99999)
            m_WeaponSlots[slot].m_nAmmoTotal = 99999;

        if (m_WeaponSlots[slot].m_eState == WEAPONSTATE_OUT_OF_AMMO && m_WeaponSlots[slot].m_nAmmoTotal > 0)
            m_WeaponSlots[slot].m_eState = WEAPONSTATE_READY;
    }
}

void CPed::SetAmmo(eWeaponType weaponType, UInt32 ammoQuantity)
{
    int32 slot = GetWeaponSlot(weaponType);

    if (slot != -1)
    {
        m_WeaponSlots[slot].m_nAmmoTotal = ammoQuantity;
        m_WeaponSlots[slot].m_nAmmoTotal = MIN(m_WeaponSlots[slot].m_nAmmoTotal, 99999);

        m_WeaponSlots[slot].m_nAmmoInClip = MIN(m_WeaponSlots[slot].m_nAmmoTotal, m_WeaponSlots[slot].m_nAmmoInClip);

        if (m_WeaponSlots[slot].m_eState == WEAPONSTATE_OUT_OF_AMMO && m_WeaponSlots[slot].m_nAmmoTotal > 0)
            m_WeaponSlots[slot].m_eState = WEAPONSTATE_READY;
    }
}

void CPed::ClearWeapon(eWeaponType weaponType)
{
    int32 slot = GetWeaponSlot(weaponType);

    if (slot != -1)
    {
        if (m_WeaponSlots[slot].GetWeaponType() == weaponType)
        {
            if (slot == m_nCurrentWeapon)
                SetCurrentWeapon(WEAPONTYPE_UNARMED);

            m_WeaponSlots[slot].Shutdown();

            if (weaponType == WEAPONTYPE_NIGHTVISION || weaponType == WEAPONTYPE_INFRARED)
                RemoveGogglesModel();
        }
    }
}

void CPed::ClearWeapons()
{
    Int16 i = 0;

    RemoveWeaponModel(-1);
    RemoveGogglesModel();

    for (i = 0; i < PED_NUM_WEAPON_SLOTS; i++)
        m_WeaponSlots[i].Shutdown();

    SetCurrentWeapon(WEAPONTYPE_UNARMED);
}

bool CPed::DoWeHaveWeaponAvailable(eWeaponType weaponType)
{
    int32 slot = GetWeaponSlot(weaponType);

    if (slot != -1 && m_WeaponSlots[slot].GetWeaponType() == weaponType)
        return true;

    return false;
}

// nVehicleType: 1 from the jet pack (CTaskSimpleJetPack), 0 from cars and the scripts
void CPed::RemoveWeaponWhenEnteringVehicle(int32 nVehicleType)
{
    if (GetPlayerData())
        GetPlayerData()->m_bInVehicleDontAllowWeaponChange = true;

    if (m_eStoredWeapon != WEAPONTYPE_UNIDENTIFIED)
        return;

    // The DWARF's first value is 55 (WEAPONTYPE_UNIDENTIFIED), not -1
    int32 nDoDrivebySlot = WEAPONTYPE_UNIDENTIFIED;

    if (IsPlayer())
    {
        CPlayerInfo *pPlayer = ((CPlayerPed *)this)->GetPlayerInfoForThisPlayerPed();

        if (pPlayer->bCanDoDriveBy)
        {
            if ((m_WeaponSlots[WEAPONSLOT_TYPE_SMG].m_eWeaponType == WEAPONTYPE_MICRO_UZI ||
                 m_WeaponSlots[WEAPONSLOT_TYPE_SMG].m_eWeaponType == WEAPONTYPE_TEC9 ||
                 (nVehicleType != 1 && m_WeaponSlots[WEAPONSLOT_TYPE_SMG].m_eWeaponType == WEAPONTYPE_MP5)) &&
                m_WeaponSlots[WEAPONSLOT_TYPE_SMG].m_nAmmoTotal > 0)
            {
                nDoDrivebySlot = WEAPONSLOT_TYPE_SMG;
            }
            else if (nVehicleType == 1)
            {
                // original bug: a sawn-off in the shotgun slot picks the handgun slot
                if (m_WeaponSlots[WEAPONSLOT_TYPE_SHOTGUN].m_eWeaponType == WEAPONTYPE_SAWNOFF_SHOTGUN &&
                    m_WeaponSlots[WEAPONSLOT_TYPE_SHOTGUN].m_nAmmoTotal > 0)
                    nDoDrivebySlot = WEAPONSLOT_TYPE_HANDGUN;
                else if (m_WeaponSlots[WEAPONSLOT_TYPE_HANDGUN].m_eWeaponType == WEAPONTYPE_PISTOL &&
                         m_WeaponSlots[WEAPONSLOT_TYPE_HANDGUN].m_nAmmoTotal > 0)
                    nDoDrivebySlot = WEAPONSLOT_TYPE_HANDGUN;
            }
        }
    }

    if (nDoDrivebySlot != WEAPONTYPE_UNIDENTIFIED)
    {
        if (m_eStoredWeapon == WEAPONTYPE_UNIDENTIFIED)
            m_eStoredWeapon = GetWeapon()->GetWeaponType();

        SetCurrentWeapon(m_WeaponSlots[nDoDrivebySlot].m_eWeaponType);
    }
    else
    {
        RemoveWeaponModel(CWeaponInfo::GetWeaponInfo(GetWeapon()->GetWeaponType(), 1)->GetModelId());
    }
}

void CPed::ReplaceWeaponWhenExitingVehicle()
{
    if (GetPlayerData())
        GetPlayerData()->m_bInVehicleDontAllowWeaponChange = false;

    if (IsPlayer() && m_eStoredWeapon != WEAPONTYPE_UNIDENTIFIED)
    {
        SetCurrentWeapon(m_eStoredWeapon);
        m_eStoredWeapon = WEAPONTYPE_UNIDENTIFIED;
    }
    else
    {
        AddWeaponModel(CWeaponInfo::GetWeaponInfo(GetWeapon()->GetWeaponType(), 1)->GetModelId());
    }
}

void CPed::RemoveWeaponForScriptedCutscene()
{
    m_eStoredWeapon = GetWeapon()->GetWeaponType();
    SetCurrentWeapon(WEAPONSLOT_TYPE_UNARMED);
}

void CPed::ReplaceWeaponForScriptedCutscene()
{
    if (m_eStoredWeapon != WEAPONTYPE_UNIDENTIFIED)
    {
        SetCurrentWeapon(m_eStoredWeapon);
        m_eStoredWeapon = WEAPONTYPE_UNIDENTIFIED;
    }
}

bool CPed::DoGunFlash(int32 nDuration, bool bLHand)
{
    if (!m_pWeaponClump || !m_pWeaponFlashFrame)
        return false;

    if (bLHand)
    {
        m_nGunFlashBlendAmount2 = m_sGunFlashBlendStart;
        m_nGunFlashBlendOutRate2 = m_sGunFlashBlendStart / nDuration;
    }
    else
    {
        m_nGunFlashBlendAmount = m_sGunFlashBlendStart;
        m_nGunFlashBlendOutRate = m_sGunFlashBlendStart / nDuration;
    }

    {
        float fAngle = CGeneral::GetRandomNumberInRange(-360.0f, 360.0f);
        RwMatrix *pFlashMatrix = RwFrameGetMatrix(m_pWeaponFlashFrame);
        RwV3d vPos;

        RwMatrixRotate(pFlashMatrix, &CPedIK::XaxisIK, fAngle, rwCOMBINEPRECONCAT);
    }

    return true;
}

void CPed::SetGunFlashAlpha(bool bLHand)
{
    int16 nBlend = bLHand ? m_nGunFlashBlendAmount2 : m_nGunFlashBlendAmount;

    if (m_pWeaponFlashFrame && (m_nGunFlashBlendAmount > -1 || m_nGunFlashBlendAmount2 > -1))
    {
        RpAtomic *pFlashAtomic = (RpAtomic *)GetFirstObject(m_pWeaponFlashFrame);
        if (pFlashAtomic)
        {
            static int32 FLASH_BLEND_MULT = 350;
            int32 nAlpha = CMaths::Min(255.0f, nBlend * FLASH_BLEND_MULT / m_sGunFlashBlendStart);

            if (nBlend < 1)
                nAlpha = 0;

            CVehicle::SetComponentAtomicAlpha(pFlashAtomic, nAlpha);

            RpAtomicSetFlags(pFlashAtomic, rpATOMICRENDER);
        }

        if (!bLHand && m_nGunFlashBlendAmount == 0)
            m_nGunFlashBlendAmount = -1;
        else if (bLHand && m_nGunFlashBlendAmount2 == 0)
            m_nGunFlashBlendAmount2 = -1;
    }
}

void CPed::ResetGunFlashAlpha()
{
    if (m_pWeaponFlashFrame)
    {
        RpAtomic *pFlashAtomic = (RpAtomic *)GetFirstObject(m_pWeaponFlashFrame);
        if (pFlashAtomic)
        {
            RpAtomicSetFlags(pFlashAtomic, 0);
            CVehicle::SetComponentAtomicAlpha(pFlashAtomic, 0);
        }
    }
}

int8 CPed::GetWeaponSkill()
{
    return GetWeaponSkill(GetWeapon()->GetWeaponType());
}

int8 CPed::GetWeaponSkill(eWeaponType weaponType)
{
    if (weaponType >= WEAPONTYPE_PISTOL && weaponType <= WEAPONTYPE_TEC9)
    {
        if (IsPlayer())
        {
            int32 nWeaponStatIndex = CWeaponInfo::GetSkillStatIndex(weaponType);

            if (CStats::GetStatValue(nWeaponStatIndex) >=
                CWeaponInfo::GetRequiredSkillStat(weaponType, WEAPONSKILL_PRO))
                return WEAPONSKILL_PRO;
            else if (CStats::GetStatValue(nWeaponStatIndex) >=
                     CWeaponInfo::GetRequiredSkillStat(weaponType, WEAPONSKILL_STD))
                return WEAPONSKILL_STD;
            else
                return WEAPONSKILL_POOR;
        }
        else if (weaponType == WEAPONTYPE_PISTOL && m_nPedType == PEDTYPE_COP)
        {
            return WEAPONSKILL_SPECIAL;
        }
        else
        {
            return m_nWeaponSkill;
        }
    }

    return WEAPONSKILL_STD;
}

void CPed::SetWeaponSkill(eWeaponType weaponType, int8 weaponSkill)
{
    if (!IsPlayer())
        m_nWeaponSkill = weaponSkill;
}

const float BIKE_RIDING_SKILL_LIMIT = 1000.0f;

float CPed::GetBikeRidingSkill()
{
    float fBikeSkill = 0.0f;
    if (GetPlayerData())
        fBikeSkill = CMaths::Min(1.0f, CStats::GetStatValue(BIKE_SKILL) / BIKE_RIDING_SKILL_LIMIT);
    else if (CharCreatedBy == MISSION_CHAR)
        fBikeSkill = 1.0f;
    return fBikeSkill;
}

void CPed::ShoulderBoneRotation(RpClump *pClump)
{
    RpHAnimHierarchy *pHierarchy = GetAnimHierarchyFromSkinClump(pClump);
    RwMatrix *pMatrix;
    int32 nBone;
    const int32 rotationOrder = 21;
    bool bPlayerShoulderRotation;
    float rx, ry, rz;
    RwMatrix *pMatrix2;

    nBone = RpHAnimIDGetIndex(pHierarchy, BONETAG_L_BREAST);
    pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[nBone];
    nBone = RpHAnimIDGetIndex(pHierarchy, BONETAG_L_UPPERARM);
    pMatrix2 = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[nBone];
    *pMatrix = *pMatrix2;

    CMatrix mat(pMatrix, false);

    nBone = RpHAnimIDGetIndex(pHierarchy, BONETAG_L_CLAVICLE);
    pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[nBone];
    CMatrix pedMat(pMatrix, false);
    CMatrix invPedMat(Invert(pedMat));

    mat = invPedMat * mat;
    mat.ConvertToEulerAngles(rx, ry, rz, rotationOrder);

    rx *= 0.5f;

    mat.ConvertFromEulerAngles(rx, ry, rz, rotationOrder);
    mat = pedMat * mat;
    mat.UpdateRW();

    nBone = RpHAnimIDGetIndex(pHierarchy, BONETAG_R_BREAST);
    pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[nBone];
    nBone = RpHAnimIDGetIndex(pHierarchy, BONETAG_R_UPPERARM);
    pMatrix2 = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[nBone];
    *pMatrix = *pMatrix2;

    mat.Attach(pMatrix, false);

    nBone = RpHAnimIDGetIndex(pHierarchy, BONETAG_R_CLAVICLE);
    pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[nBone];
    pedMat.Attach(pMatrix, false);
    invPedMat = Invert(pedMat);

    mat = invPedMat * mat;
    mat.ConvertToEulerAngles(rx, ry, rz, rotationOrder);

    rx *= 0.5f;

    mat.ConvertFromEulerAngles(rx, ry, rz, rotationOrder);
    mat = pedMat * mat;
    mat.UpdateRW();
}

void CPed::PreRender()
{
    if (!DoesRenderAndPreRenderThroughVehicle())
        PreRenderAfterTest();
}

// The neck-blood test (7592) is `m_nPedFlags.bRemoveHead && m_nLimbRemoveIndex==X && GetPedState()!=PED_DEAD &&
// !m_nPedFlags.bIsDyingStuck && (CTimer::m_FrameCounter & 4)` (the columns: `&&` at 30, 62, 89 and 119, the load at 33,
// CTimer at 123; the 23 characters between the second and third `&&` are `GetPedState()!=PED_DEAD`, the 26 after the
// third `!m_nPedFlags.bIsDyingStuck`). Reassociate puts the bIsDyingStuck bit test before the state compare in both;
// with the state test before it in the source the limb test stays first and the chain is laid out inline.
// From the DWARF and the columns: the area code is part of shouldUseRealTimeShadow (GetAreaCode inlined at 7199, the
// `&&` at 7199:109), realTimeShadowFailed is only ever set to const 1 (`if (m_pRealTimeShadow == NULL)`), 7278 is
// `!shouldUseRealTimeShadow || realTimeShadowFailed` (|| at 33), the fallback tests `!m_nPedFlags.bInVehicle ||
// leavingCar` (7281: 22/33) and 7224 `(MobileSettings::Get(MS_Shadows) == 2 && leavingCar)` (&& at 75; the setting is
// then loaded once before the branch, as the original does).
void CPed::PreRenderAfterTest()
{
    if (GetPedIntelligence()->GetTaskSwim())
    {
        GetPedIntelligence()->GetTaskSwim()->ApplyRollAndPitch(this);
        m_ik.ClearFlag(PEDIK_SLOPE_PITCH);
    }
    else if (GetPedIntelligence()->GetTaskJetPack())
    {
        GetPedIntelligence()->GetTaskJetPack()->ApplyRollAndPitch(this);
        m_ik.ClearFlag(PEDIK_SLOPE_PITCH);
    }

    if (GetPedIntelligence()->GetTaskInAir())
    {
        GetPedIntelligence()->GetTaskInAir()->ApplyRollAndPitch(this);
        m_ik.ClearFlag(PEDIK_SLOPE_PITCH);
    }
    else if (m_ik.IsFlagSet(PEDIK_SLOPE_PITCH) || (!IsPlayer() && m_ik.GetSlopeAngle() != 0.0f))
    {
        m_ik.PitchForSlope();
    }

    m_nPedFlags.bCalledPreRender = true;

    UpdateRpHAnim();

    if (!CTimer::bSkipProcessThisFrame)
    {
        if (m_pWeaponClump && GetPlayerData() && GetWeapon()->GetWeaponType() == WEAPONTYPE_MINIGUN)
        {
            RwFrame *pBarrelFrame = CClumpModelInfo::GetFrameFromName(m_pWeaponClump, "minigun2");
            if (pBarrelFrame)
            {
                float fAddAngle = GetPlayerData()->m_fGunSpinSpeed * CTimer::GetTimeStep() * 180.0f / 3.1415927f;
                RwMatrixRotate(RwFrameGetMatrix(pBarrelFrame), &CPedIK::XaxisIK, fAddAngle, rwCOMBINEPRECONCAT);
            }
        }
    }

    if (m_nFlags.bIsVisible)
    {
        if (CTimeCycle::GetShadowStrength() != 0 || CPostEffects::IsVisionFXActive())
        {
            bool8 enteringCar = false;
            bool8 leavingCar = false;
            CTaskComplexEnterCarAsDriver *pTaskEnterCar = NULL;

            if (m_nPedFlags.bInVehicle)
            {
                CTaskComplexLeaveCar *pTaskLeaveCar =
                    (CTaskComplexLeaveCar *)GetPedIntelligence()->FindTaskActiveByType(
                        CTaskTypes::TASK_COMPLEX_LEAVE_CAR);
                if (pTaskLeaveCar)
                    leavingCar = true;
                else
                {
                    CTaskComplexDragPedFromCar *pTaskDragPedFromCar =
                        (CTaskComplexDragPedFromCar *)GetPedIntelligence()->FindTaskActiveByType(
                            CTaskTypes::TASK_COMPLEX_DRAG_PED_FROM_CAR);
                    if (pTaskDragPedFromCar)
                        leavingCar = true;
                }
            }
            else
            {
                pTaskEnterCar = (CTaskComplexEnterCarAsDriver *)GetPedIntelligence()->FindTaskActiveByType(
                    CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER);
                if (pTaskEnterCar)
                    enteringCar = true;
            }

            bool8 shouldUseRealTimeShadow =
                (MobileSettings::Get(MS_Shadows) == MS_SHADOWS_HIGH || GetPedType() == PEDTYPE_PLAYER1) &&
                GetAreaCode() == AREA_MAIN_MAP;
            bool8 realTimeShadowFailed = false;

            if (shouldUseRealTimeShadow)
            {
                CVector shadowPos;
                GetBonePosition(shadowPos, BONETAG_ROOT, false);

                float distSqr = (shadowPos.x - TheCamera.GetPosition().x) * (shadowPos.x - TheCamera.GetPosition().x) +
                                (shadowPos.y - TheCamera.GetPosition().y) * (shadowPos.y - TheCamera.GetPosition().y);

                if (distSqr <= MAX_DISTANCE_PED_SHADOWS_SQR)
                {
                    bool8 shadowAllowed;

                    if (!m_nPhysicalFlags.bIsInWater)
                    {
                        if (!m_nPedFlags.bInVehicle ||
                            (MobileSettings::Get(MS_Shadows) == MS_SHADOWS_HIGH && leavingCar))
                            shadowAllowed = true;
                        else
                        {
                            shadowAllowed = false;
                            if (m_pMyVehicle && (m_pMyVehicle->GetVehicleType() == VEHICLE_TYPE_QUADBIKE ||
                                                 m_pMyVehicle->GetVehicleType() == VEHICLE_TYPE_BIKE ||
                                                 m_pMyVehicle->GetVehicleType() == VEHICLE_TYPE_BMX))
                                shadowAllowed = true;
                        }

                        if (enteringCar && MobileSettings::Get(MS_Shadows) != MS_SHADOWS_HIGH)
                        {
                            shadowAllowed = false;
                            CVehicle *pTargetVehicle = pTaskEnterCar->GetTargetVehicle();
                            if (pTargetVehicle && (pTargetVehicle->GetVehicleType() == VEHICLE_TYPE_QUADBIKE ||
                                                   pTargetVehicle->GetVehicleType() == VEHICLE_TYPE_BIKE ||
                                                   pTargetVehicle->GetVehicleType() == VEHICLE_TYPE_BMX))
                                shadowAllowed = true;
                        }

                        CVector vecTorsoPos;
                        GetBonePosition(vecTorsoPos, BONETAG_SPINE1, false);
                        if (MobileSettings::Get(MS_Shadows) != MS_SHADOWS_HIGH &&
                            (!IsAlive() || vecTorsoPos.z < GetPosition().z - 0.2f))
                        {
                            shadowAllowed = m_nPedFlags.bIsDucking;
                        }

                        if (shadowAllowed)
                        {
                            g_realTimeShadowMan.DoShadowThisFrame(this);
                            if (m_pRealTimeShadow == NULL)
                                realTimeShadowFailed = true;
                        }
                    }
                }
            }

            if (!shouldUseRealTimeShadow || realTimeShadowFailed)
            {
                if (!m_nPedFlags.bInVehicle || leavingCar)
                {
                    CShadows::StoreShadowForPedObject(
                        this, CTimeCycle::m_fShadowDisplacementX[CTimeCycle::m_CurrentStoredValue],
                        CTimeCycle::m_fShadowDisplacementY[CTimeCycle::m_CurrentStoredValue],
                        CTimeCycle::m_fShadowFrontX[CTimeCycle::m_CurrentStoredValue],
                        CTimeCycle::m_fShadowFrontY[CTimeCycle::m_CurrentStoredValue],
                        CTimeCycle::m_fShadowSideX[CTimeCycle::m_CurrentStoredValue],
                        CTimeCycle::m_fShadowSideY[CTimeCycle::m_CurrentStoredValue]);
                }
            }
        }
    }

    // model 0: the player's (CJ's) skinned model
    if (GetModelIndex() == 0)
    {
        ShoulderBoneRotation((RpClump *)m_pRwObject);
        m_nFlags.bDontUpdateHierarchy = true;
    }

    RpHAnimHierarchy *pHierarchy = GetAnimHierarchyFromSkinClump((RpClump *)m_pRwObject);
    RwMatrix *pMatrix;
    int32 nBone;

    // declared in this order: the clothes test's stores and the `||` test then put bOnBike in r9 first, as the original
    // (the DWARF lists the two in the other order either way)
    bool bWindyDay = false, bOnBike = false;
    float fWindMod = 1.0f;
    if (IsPlayer() && CWindModifiers::FindWindModifier(GetPosition(), &fWindMod, &fWindMod) &&
        !CCullZones::PlayerNoRain())
        bWindyDay = true;

    if (m_nPedState == PED_DRIVING && m_pMyVehicle &&
        (m_pMyVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE ||
         (m_pMyVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR && m_pMyVehicle->IsOpenTopCar())))
        bOnBike = true;

    // a vest or bare torso doesn't flap in the wind
    if (GetPlayerData() && (GetPlayerData()->m_pClothes->GetModel(CLOTHES_SHIRT) == CKeyGen::GetUppercaseKey("vest") ||
                            GetPlayerData()->m_pClothes->GetModel(CLOTHES_SHIRT) == CKeyGen::GetUppercaseKey("torso")))
    {
        bOnBike = false;
        bWindyDay = false;
    }

    if (bOnBike || bWindyDay)
    {
        float fForwardSpeed = 0.0f;
        if (bOnBike)
            fForwardSpeed = DotProduct(m_pMyVehicle->m_vecMoveSpeed, m_pMyVehicle->GetMatrix().GetForward());

        if (bWindyDay && CMaths::Abs(fWindMod - 1.0f) > fForwardSpeed)
            fForwardSpeed = CMaths::Abs(fWindMod - 1.0f);

        RwV3d vecScale;
        vecScale.x = CGeneral::GetRandomNumberInRange(1.0f - fForwardSpeed * 0.2f, 1.0f + fForwardSpeed * 0.2f);
        vecScale.y = CGeneral::GetRandomNumberInRange(1.0f - fForwardSpeed * 0.2f, 1.0f + fForwardSpeed * 0.2f);
        vecScale.z = CGeneral::GetRandomNumberInRange(1.0f - fForwardSpeed * 0.2f, 1.0f + fForwardSpeed * 0.2f);

        nBone = RpHAnimIDGetIndex(pHierarchy, BONETAG_NECK);
        pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[nBone];
        RwMatrixScale(pMatrix, &vecScale, rwCOMBINEPRECONCAT);

        vecScale.x = CGeneral::GetRandomNumberInRange(1.0f - fForwardSpeed * 0.1f, 1.0f + fForwardSpeed * 0.1f);
        vecScale.y = CGeneral::GetRandomNumberInRange(1.0f - fForwardSpeed * 0.1f, 1.0f + fForwardSpeed * 0.1f);
        vecScale.z = CGeneral::GetRandomNumberInRange(1.0f - fForwardSpeed * 0.1f, 1.0f + fForwardSpeed * 0.1f);
        nBone = RpHAnimIDGetIndex(pHierarchy, BONETAG_L_CLAVICLE);
        pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[nBone];
        RwMatrixScale(pMatrix, &vecScale, rwCOMBINEPRECONCAT);

        nBone = RpHAnimIDGetIndex(pHierarchy, BONETAG_R_CLAVICLE);
        pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[nBone];
        RwMatrixScale(pMatrix, &vecScale, rwCOMBINEPRECONCAT);

        if (bOnBike || !GetPedIntelligence()->GetTaskJetPack())
        {
            nBone = RpHAnimIDGetIndex(pHierarchy, BONETAG_SPINE1);
            pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[nBone];
            RwMatrixScale(pMatrix, &vecScale, rwCOMBINEPRECONCAT);
        }

        vecScale.x = CGeneral::GetRandomNumberInRange(1.0f - fForwardSpeed * 0.2f, 1.0f + fForwardSpeed * 0.2f);
        vecScale.y = CGeneral::GetRandomNumberInRange(1.0f - fForwardSpeed * 0.2f, 1.0f + fForwardSpeed * 0.2f);
        vecScale.z = CGeneral::GetRandomNumberInRange(1.0f - fForwardSpeed * 0.2f, 1.0f + fForwardSpeed * 0.2f);
        nBone = RpHAnimIDGetIndex(pHierarchy, BONETAG_L_UPPERARM);
        pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[nBone];
        RwMatrixScale(pMatrix, &vecScale, rwCOMBINEPRECONCAT);

        nBone = RpHAnimIDGetIndex(pHierarchy, BONETAG_R_UPPERARM);
        pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[nBone];
        RwMatrixScale(pMatrix, &vecScale, rwCOMBINEPRECONCAT);
    }

    // 2: the head (m_nLimbRemoveIndex)
    if (m_nPedFlags.bRemoveHead && m_nLimbRemoveIndex == 2)
    {
        nBone = RpHAnimIDGetIndex(pHierarchy, BONETAG_HEAD);
        pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[nBone];
        {
            CVector vZero(0.0f, 0.0f, 0.0f);
            RwMatrixScale(pMatrix, &vZero, rwCOMBINEPRECONCAT);
            nBone = RpHAnimIDGetIndex(pHierarchy, BONETAG_JAW);
            pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[nBone];
            RwMatrixScale(pMatrix, &vZero, rwCOMBINEPRECONCAT);
            nBone = RpHAnimIDGetIndex(pHierarchy, BONETAG_L_BROW);
            pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[nBone];
            RwMatrixScale(pMatrix, &vZero, rwCOMBINEPRECONCAT);
            nBone = RpHAnimIDGetIndex(pHierarchy, BONETAG_R_BROW);
            pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[nBone];
            RwMatrixScale(pMatrix, &vZero, rwCOMBINEPRECONCAT);
        }
    }

    RwV3d axis = {0.0f, 0.0f, 1.0f};
    float angleWobble = 0.0f;
    float wobbleDepth;

    if (m_wobble > 0.0f)
    {
        angleWobble = CMaths::Sin(m_wobble) * -5.0f;
        m_wobble -= m_wobbleSpeed * CTimer::GetTimeStep();

        if (!IsPlayer())
        {
            nBone = RpHAnimIDGetIndex(pHierarchy, BONETAG_L_BREAST);
            pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[nBone];
            RwMatrixRotate(pMatrix, &axis, angleWobble, rwCOMBINEPRECONCAT);

            nBone = RpHAnimIDGetIndex(pHierarchy, BONETAG_R_BREAST);
            pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[nBone];
            RwMatrixRotate(pMatrix, &axis, angleWobble, rwCOMBINEPRECONCAT);
        }

        nBone = RpHAnimIDGetIndex(pHierarchy, BONETAG_BELLY);
        pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[nBone];
        RwMatrixRotate(pMatrix, &axis, angleWobble, rwCOMBINEPRECONCAT);
    }

    if (CWeather::Earthquake > 0.0f)
    {
        float EQuake = CGeneral::GetRandomNumberInRange(-CWeather::Earthquake, CWeather::Earthquake);
        EQuake *= 0.0025f;

        nBone = RpHAnimIDGetIndex(pHierarchy, BONETAG_L_CALF);
        pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[nBone];
        RwMatrixRotate(pMatrix, &axis, EQuake, rwCOMBINEPOSTCONCAT);

        nBone = RpHAnimIDGetIndex(pHierarchy, BONETAG_R_CALF);
        pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[nBone];
        RwMatrixRotate(pMatrix, &axis, EQuake, rwCOMBINEPOSTCONCAT);

        nBone = RpHAnimIDGetIndex(pHierarchy, BONETAG_L_FOREARM);
        pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[nBone];
        RwMatrixRotate(pMatrix, &axis, EQuake, rwCOMBINEPOSTCONCAT);

        nBone = RpHAnimIDGetIndex(pHierarchy, BONETAG_R_FOREARM);
        pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[nBone];
        RwMatrixRotate(pMatrix, &axis, EQuake, rwCOMBINEPOSTCONCAT);

        nBone = RpHAnimIDGetIndex(pHierarchy, BONETAG_L_UPPERARM);
        pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[nBone];
        RwMatrixRotate(pMatrix, &axis, EQuake, rwCOMBINEPOSTCONCAT);

        nBone = RpHAnimIDGetIndex(pHierarchy, BONETAG_R_UPPERARM);
        pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[nBone];
        RwMatrixRotate(pMatrix, &axis, EQuake, rwCOMBINEPOSTCONCAT);

        nBone = RpHAnimIDGetIndex(pHierarchy, BONETAG_L_FOOT);
        pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[nBone];
        RwMatrixRotate(pMatrix, &axis, EQuake, rwCOMBINEPOSTCONCAT);

        nBone = RpHAnimIDGetIndex(pHierarchy, BONETAG_R_FOOT);
        pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[nBone];
        RwMatrixRotate(pMatrix, &axis, EQuake, rwCOMBINEPOSTCONCAT);

        nBone = RpHAnimIDGetIndex(pHierarchy, BONETAG_L_HAND);
        pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[nBone];
        RwMatrixRotate(pMatrix, &axis, EQuake, rwCOMBINEPOSTCONCAT);

        nBone = RpHAnimIDGetIndex(pHierarchy, BONETAG_R_HAND);
        pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[nBone];
        RwMatrixRotate(pMatrix, &axis, EQuake, rwCOMBINEPOSTCONCAT);

        nBone = RpHAnimIDGetIndex(pHierarchy, BONETAG_HEAD);
        pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[nBone];
        RwMatrixRotate(pMatrix, &axis, EQuake, rwCOMBINEPOSTCONCAT);
    }

    // bleed from the neck every fourth frame once the head is off
    if (m_nPedFlags.bRemoveHead && m_nLimbRemoveIndex == 2 && GetPedState() != PED_DEAD && !m_nPedFlags.bIsDyingStuck &&
        (CTimer::m_FrameCounter & 4))
    {
        RpHAnimHierarchy *pHierarchy = GetAnimHierarchyFromSkinClump((RpClump *)m_pRwObject);
        int32 nBone = RpHAnimIDGetIndex(pHierarchy, BONETAG_HEAD);
        RwMatrix *pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[nBone];

        CVector pos(*RwMatrixGetPos(pMatrix));
        CVector vel = 0.6f * GetMatrix().GetUp();

        g_fx.AddBlood(pos, vel, 16, m_lightingFromCollision);
    }

    if (CWeather::Rain > 0.3f && TheCamera.SoundDistUp > 15.0f && !m_nPedFlags.bInVehicle && CGame::currArea == 0 &&
        GetPosition().z < 900.0f && !CCullZones::CamNoRain())
    {
        const float CAM_DISTANCE_NOT_VISIBLE = 25.0f;
        const float CAM_DISTANCE_NOT_VISIBLE_SNIPER = 50.0f;

        float fCamDistance = (TheCamera.GetPosition() - GetPosition()).Magnitude();

        bool32 bVisibleForCamera = FALSE;

        if (fCamDistance < CAM_DISTANCE_NOT_VISIBLE)
        {
            CPedModelInfo *pModelInfo = (CPedModelInfo *)CModelInfo::GetModelInfo(GetModelIndex());
            pModelInfo->AnimatePedColModelSkinnedWorld((RpClump *)m_pRwObject);
            CColModel *pColModel = pModelInfo->GetHitColModel();

            bool32 bDisplaySplashes = TRUE;

            CVector playerSpeed = FindPlayerSpeed(-1);

            // columns 7653:9/28/37 and 7654:6: `if ((ABS(playerSpeed.x) > 0.05f) ||` (no inlined CMaths::Abs)
            if ((ABS(playerSpeed.x) > 0.05f) || (ABS(playerSpeed.y) > 0.05f))
                bDisplaySplashes = FALSE;
            else if (m_nPedState == PED_FALL || m_nPedState == PED_DIE || m_nPedState == PED_DEAD ||
                     m_nPedState == PED_ATTACK || m_nPedState == PED_FIGHT)
                bDisplaySplashes = FALSE;
            else if (!IsPedHeadAbovePos(0.3f))
                bDisplaySplashes = FALSE;
            // 10: no animation id names in the DWARF
            else if (RpAnimBlendClumpGetAssociation((RpClump *)m_pRwObject, 10))
                bDisplaySplashes = FALSE;

            CCollisionData *pColData = pColModel->GetCollisionData();
            int32 numSpheres = pColData->m_nNoOfSpheres;

            if (bDisplaySplashes)
            {
                for (int32 i = 0; i < numSpheres; i++)
                {
                    CColSphere *sphere = &pColData->m_pSphereArray[i];

                    if (sphere->m_data.m_nPieceType != PED_SPHERE_UPPERARM_L &&
                        sphere->m_data.m_nPieceType != PED_SPHERE_UPPERARM_R &&
                        sphere->m_data.m_nPieceType != PED_SPHERE_HEAD)
                        continue;

                    const float SPREAD_RADIUS = 0.08f;

                    FxPrtMult_c fxMults(1.0f, 1.0f, 1.0f, 0.35f, 0.01f, 0.0f, 0.03f);

                    CVector pos = sphere->m_vecCentre;
                    pos.x += CGeneral::GetRandomNumberInRange(-SPREAD_RADIUS, SPREAD_RADIUS);
                    pos.y += CGeneral::GetRandomNumberInRange(-SPREAD_RADIUS, SPREAD_RADIUS);
                    pos.z += sphere->m_fRadius * 0.75f;

                    RwV3d vel = {playerSpeed.x * 50.0f, playerSpeed.y * 50.0f, playerSpeed.z * 50.0f};

                    g_fx.m_fxSysSplash->AddParticle(&pos, &vel, 0.0f, &fxMults, -1.0f, 1.2f, 0.6f, 0);
                }
            }
        }
    }

    if (GetPlayerData() && GetPlayerData()->m_wetness > 0 && GetPlayerData()->m_waterCoverPerc < 30)
    {
        FxPrtMult_c fxMultsDrip(1.0f, 1.0f, 1.0f, 0.2f, 0.15f, 0.0f, 0.1f);

        CVector pos = GetPosition();
        pos.x += CGeneral::GetRandomNumberInRange(-0.3f, 0.3f);
        pos.y += CGeneral::GetRandomNumberInRange(-0.3f, 0.3f);
        pos.z += CGeneral::GetRandomNumberInRange(-0.8f, 0.2f);

        CVector vel(0.0f, 0.0f, 0.0f);

        fxMultsDrip.m_alpha *= GetPlayerData()->m_wetness / 100.0f;

        g_fx.m_fxSysWaterSplash->AddParticle(&pos, &vel, 0.0f, &fxMultsDrip, -1.0f, 1.2f, 0.6f, 0);
    }

    if (m_nPedFlags.bInVehicle && m_pMyVehicle)
        m_lightingFromCollision = m_pMyVehicle->m_lightingFromCollision;
}

// The weapon test is `if(m_pWeaponClump && bRenderWeapon == TRUE` (7853: the final branch at the condition's start,
// 5, and the bRenderWeapon compare at 20, the `&&`'s column: SimplifyCFG folds the two into an `and` that codegen
// splits back, compare first, so the i1 phi isn't threaded), then `\t&& (!m_nPhysicalFlags.bIsInWater || ...)` (7854:
// `||` at 35) and `\t&& !GetPedIntelligence()->GetTaskHold(false))` (7855: the `&&` at 2). The goggles' offset is
// transformed by pNodeMatrix, the bone's matrix (the original passes r3, the node matrix, to RwV3dTransformPoints;
// the frame's matrix is only the copy's destination and the position's).
void CPed::Render()
{
    if (CMirrors::TypeOfMirror == CMirrors::MIRTYPE_SPHEREMAP)
        return;

    UInt32 alphaTestRef = 1;
    if (IsPlayer())
    {
        RwRenderStateGet(rwRENDERSTATEALPHATESTFUNCTIONREF, &alphaTestRef);
        RwRenderStateSet(rwRENDERSTATEALPHATESTFUNCTIONREF, (void *)1);
    }

    // original bug: these early returns leave the player's alpha test reference at 1 (it's restored at the end only)
    if (m_nPedFlags.bDontRender)
        return;

    if (!m_nFlags.bIsVisible && (!CMirrors::bRenderingReflection || CMirrors::TypeOfMirror == CMirrors::MIRTYPE_FLOOR))
        return;

    if (m_nPedFlags.bInVehicle && m_pMyVehicle &&
        !GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_LEAVE_CAR) &&
        !GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_CAR_SLOW_BE_DRAGGED_OUT_AND_STAND_UP))
    {
        if (!m_nPedFlags.bRenderPedInCar)
            return;

        if (m_pMyVehicle->GetBaseVehicleType() != VEHICLE_TYPE_BIKE &&
            m_pMyVehicle->GetVehicleType() != VEHICLE_TYPE_QUADBIKE && !IsPlayer())
        {
            float distToCameraSqr = (TheCamera.GetPosition() - GetPosition()).MagnitudeSqr();
            if (m_pMyVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
            {
                if (distToCameraSqr > (40.0f * GetDriverViewMult() * TheCamera.LODDistMultiplier) *
                                          (40.0f * GetDriverViewMult() * TheCamera.LODDistMultiplier))
                    return;
            }
            else if (distToCameraSqr > (25.0f * GetDriverViewMult() * TheCamera.LODDistMultiplier) *
                                           (25.0f * GetDriverViewMult() * TheCamera.LODDistMultiplier))
            {
                return;
            }
        }
    }

    if (CPostEffects::IsVisionFXActive() == true)
    {
        CPostEffects::InfraredVisionStoreAndSetLightsForHeatObjects(this);
        CPostEffects::NightVisionSetLights();
#ifdef SAMP_BUILD
        if (!SampHook_OnRenderPed(this))
#endif
        CEntity::Render();
        CPostEffects::InfraredVisionRestoreLightsForHeatObjects();
    }
    else
    {
#ifdef SAMP_BUILD
        if (!SampHook_OnRenderPed(this))
#endif
        CEntity::Render();
    }

    // the DWARF's location list: const 1, then const 0 (an assignment of FALSE); line 7847's compare at column 40:
    // `\t\tif (GetPlayerData()->m_bRenderWeapon == FALSE)`
    bool8 bRenderWeapon = true;
    if (GetPlayerData())
    {
        if (GetPlayerData()->m_bRenderWeapon == false)
            bRenderWeapon = false;
    }

    if (m_pWeaponClump && bRenderWeapon == true &&
        (!m_nPhysicalFlags.bIsInWater || !GetPedIntelligence()->GetTaskSwim()) &&
        !GetPedIntelligence()->GetTaskHold(false))
    {
        CVisibilityPlugins::AddWeaponPedForPC(this);

        if (m_nGunFlashBlendAmount > 0 || m_nGunFlashBlendAmount2 > 0)
            ResetGunFlashAlpha();
    }

    if (m_pGogglesClump)
    {
        RpHAnimHierarchy *pHierarchy = GetAnimHierarchyFromSkinClump((RpClump *)m_pRwObject);

        RwMatrix *pNodeMatrix =
            &RpHAnimHierarchyGetMatrixArray(pHierarchy)[RpHAnimIDGetIndex(pHierarchy, BONETAG_HEAD)];

        RwFrame *pGogglesFrame = RpClumpGetFrame(m_pGogglesClump);
        RwMatrix *pGogglesMatrix = RwFrameGetMatrix(pGogglesFrame);

        *pGogglesMatrix = *pNodeMatrix;

        CVector vec(0.0f, 0.084f, 0.0f);

        RwV3dTransformPoints((RwV3d *)&vec, (RwV3d *)&vec, 1, pNodeMatrix);

        pGogglesMatrix->pos = *(RwV3d *)&vec;

        RwFrameUpdateObjects(pGogglesFrame);

        RpClumpRender(m_pGogglesClump);
    }

    if (GetPedIntelligence()->GetTaskJetPack())
        GetPedIntelligence()->GetTaskJetPack()->RenderJetPack(this);

    m_nPedFlags.bHasBeenRendered = true;

    if (IsPlayer())
        RwRenderStateSet(rwRENDERSTATEALPHATESTFUNCTIONREF, (void *)alphaTestRef);
}

void CPed::SpecialEntityPreCollisionStuff(CPhysical *pPhysical, bool bDoingShift, bool &bSkipTestEntirely,
                                          bool &bSkipCol, bool &bForceBuildingCol, bool &bForceSoftCol)
{
    if (pPhysical->GetIsTypeVehicle() && m_nPedFlags.bKnockedOffBike && m_pMyVehicle == pPhysical)
    {
        bSkipTestEntirely = true;
    }
    else if (m_pNOCollisionVehicle == pPhysical || pPhysical->m_pNOCollisionVehicle == this)
    {
        bSkipCol = true;
        if (!m_nPedFlags.bKnockedUpIntoAir || m_nPedFlags.bKnockedOffBike)
            m_nPhysicalFlags.bSkipLineCol = true;
    }
    else if (m_pAttachToEntity == pPhysical || pPhysical->m_pAttachToEntity == this)
    {
        bSkipTestEntirely = true;
    }
    else if (m_pAttachToEntity && pPhysical->m_pAttachToEntity)
    {
        bSkipTestEntirely = true;
    }
    else if (pPhysical->m_nPhysicalFlags.bDoorPhysics)
    {
        if (pPhysical->m_nPhysicalFlags.bInfiniteMass || pPhysical->m_nPhysicalFlags.bDoorHitEndStop)
            bForceBuildingCol = true;
        else if (bDoingShift)
            bSkipTestEntirely = true;
        else if (GetIsStuck() || pPhysical->GetIsStuck())
            bForceSoftCol = true;

        m_nPhysicalFlags.bSkipLineCol = true;
    }
    else if (pPhysical->m_nPhysicalFlags.bHangingPhysics || pPhysical->m_nPhysicalFlags.bPoolBallPhysics)
    {
        if (bDoingShift)
            bSkipCol = true;
        else if (GetIsStuck() || pPhysical->GetIsStuck())
            bForceSoftCol = true;

        m_nPhysicalFlags.bSkipLineCol = true;
    }
    else if (pPhysical->GetIsTypeObject())
    {
        CObject *pObject = (CObject *)pPhysical;

        if (pObject->m_nObjectFlags.bLampPostCollision && pObject->GetMatrix().GetUp().z < 0.66f)
        {
            bSkipCol = true;
            m_nPhysicalFlags.bSkipLineCol = true;
        }
        else if (pObject->GetModelIndex() == MODEL_GRENADE &&
                 pObject->GetMatrix().GetTranslate().z < GetMatrix().GetTranslate().z)
        {
            bSkipCol = true;
            m_nPhysicalFlags.bSkipLineCol = true;
        }
        else if ((pObject->m_pObjectInfo->m_fUprootLimit > 0.0f || pPhysical->m_nPhysicalFlags.bInfiniteMass) &&
                 CMaths::Abs(pPhysical->m_vecMoveSpeed.x) < 0.001f &&
                 CMaths::Abs(pPhysical->m_vecMoveSpeed.y) < 0.001f && CMaths::Abs(pPhysical->m_vecMoveSpeed.z) < 0.001f)
        {
            bForceBuildingCol = true;
        }
        else if (pPhysical->GetIsStuck())
        {
            bForceBuildingCol = true;
        }
    }
    else if (pPhysical->GetModelIndex() == MODEL_RCBANDIT || pPhysical->GetModelIndex() == MODEL_RCCAM ||
             pPhysical->GetModelIndex() == MODEL_RCTIGER)
    {
        bSkipCol = true;
        m_nPhysicalFlags.bSkipLineCol = true;
    }
    else if (pPhysical->GetIsStuck())
    {
        bForceBuildingCol = true;
    }

    if (IsPlayer() && GetPedIntelligence()->GetTaskClimb())
        m_nPhysicalFlags.bSkipLineCol = true;
}

uint8 CPed::SpecialEntityCalcCollisionSteps(bool &bDoPreCheckAtFullSpeed, bool &bDoPreCheckAtHalfSpeed)
{
    uint8 nNumChecks = 1;

    // the line table: one `return nNumChecks;` (line 8145, every ret's line; nNumChecks is `= const 1` in the DWARF)
    // and the condition's first leaf at column 5, so the test is written the other way round, not negated with `!(`.
    // Columns: `if(m_pAttachToEntity==NULL && (GetPlayerData() || ...` (the `&&` at 29, the inner first leaf at 49)
    if (m_pAttachToEntity == NULL &&
        (GetPlayerData() ||
         m_vecMoveSpeed.MagnitudeSqr() * CTimer::GetTimeStep() * CTimer::GetTimeStep() >= 0.3f * 0.3f))
    {
        float fStepDist = m_vecMoveSpeed.Magnitude() * CTimer::GetTimeStep();

        // lines 8134 and 8136: each statement's arithmetic shares one column, a macro's
        if (GetPlayerData())
        {
            if (m_pGroundPhysical)
                nNumChecks = MAX(4.0f, CMaths::Ceil(2.0f * fStepDist / 0.3f));
            else
                nNumChecks = MAX(2.0f, CMaths::Ceil(fStepDist / 0.3f));
        }
        else
            nNumChecks = (uint8)CMaths::Ceil((1.5f * fStepDist) / 0.3f);  // columns 42 and 53

        // a second test (line 8141, two tabs; the store at 8142 at three): jump threading removes it, and threading
        // copies the nNumChecks conversion into the non-player path, which then keeps its own
        if (!GetPlayerData())
            m_fElasticity *= 2.0f;
    }

    return nNumChecks;
}

void CPed::SetIdle()
{
    switch (m_nPedState)
    {
    case PED_IDLE:
    case PED_FLEE_ENTITY:
    case PED_MUG:
        return;
    case PED_AIMGUN:
        SetPedState(PED_IDLE);
        break;
    default:
        break;
    }

    SetMoveState(PEDMOVE_STILL);
}

void CPed::SetLook(float fLookHeading)
{
    if (IsPedInControl())
    {
        SetPedState(PED_LOOK_HEADING);
        SetLookFlag(fLookHeading, false, false);
    }
}

void CPed::SetLook(CEntity *pLookEntity)
{
    if (IsPedInControl())
    {
        SetPedState(PED_LOOK_ENTITY);
        SetLookFlag(pLookEntity, false, false);
    }
}

void CPed::SetLookTimer(uint32 nTime)
{
    if (CTimer::GetTimeInMilliseconds() > m_nLookTimer)
        m_nLookTimer = CTimer::GetTimeInMilliseconds() + nTime;
}

void CPed::ClearLook()
{
    ClearLookFlag();
}

void CPed::Look()
{
    TurnBody();
}

bool CPed::TurnBody()
{
    float fDesiredHeading, fCurrentHeadingDegrees;
    bool rt = true;

    if (m_pEntLookEntity)
    {
        m_fLookHeading = CGeneral::GetRadianAngleBetweenPoints(
            m_pEntLookEntity->GetPosition().x, m_pEntLookEntity->GetPosition().y, GetPosition().x, GetPosition().y);
    }

    fDesiredHeading = CGeneral::LimitRadianAngle(m_fLookHeading);
    fCurrentHeadingDegrees = m_fCurrentHeading;

    if (fCurrentHeadingDegrees + PI < fDesiredHeading)
    {
        fDesiredHeading -= TWOPI;
    }
    else if (fCurrentHeadingDegrees - PI > fDesiredHeading)
    {
        fDesiredHeading += TWOPI;
    }

    float fHeadingChange = fCurrentHeadingDegrees - fDesiredHeading;
    m_fDesiredHeading = fDesiredHeading;

    if (fabsf(fHeadingChange) > 0.05f)
    {
        fCurrentHeadingDegrees += fHeadingChange / -5.0f;
        rt = false;
    }

    m_fCurrentHeading = fCurrentHeadingDegrees;
    m_fLookHeading = fDesiredHeading;

    return rt;
}

void CPed::Teleport(CVector NewCoors, Bool8 bClearOrientation)
{
    // two flushes (merged; the line table has the task test on its own line, 19 lines below the player test, at
    // depth 2): the player test isn't folded into a pedtype range check
    if (IsPlayer())
    {
        GetPedIntelligence()->FlushImmediately(true);
    }
    else
    {
        if (GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_LEAVE_CAR))
            GetPedIntelligence()->FlushImmediately(true);
    }

    CWorld::Remove(this);
    SetPosition(NewCoors);
    SetIsStanding(false);
    TIDYREF(m_pDamageEntity, &m_pDamageEntity);
    m_pDamageEntity = NULL;
    CWorld::Add(this);

    SetMoveSpeed(0.0f, 0.0f, 0.0f);
    SetTurnSpeed(0.0f, 0.0f, 0.0f);
}

bool CPed::IsPlayer() const
{
    if (GetPedType() == PEDTYPE_PLAYER1 || GetPedType() == PEDTYPE_PLAYER2)
        return true;
    return false;
}

// defined in Entity.cpp and Vehicle.cpp; which headers declare them isn't in the DWARF
bool IsEntityPointerValid(CEntity *pEntity);
bool IsVehiclePointerValid(CVehicle *pVeh);

bool IsPedPointerValid(CPed *pPed)
{
    if (!IsPedPointerValid_NotInWorld(pPed))
        return false;

    if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle)
        return IsEntityPointerValid(pPed->m_pMyVehicle);

    return pPed->m_listEntryInfo.GetHeadPtr() || pPed == FindPlayerPed(-1);
}

bool IsPedPointerValid_NotInWorld(CPed *pPed)
{
    return CPools::GetPedPool().IsValidPtr(pPed);
}

bool CPed::IsPointerValid()
{
    int32 Index;

    // GetIndex gives the handle (slot << 8 | reference); 140: the ped pool's size (no name in the DWARF)
    Index = CPools::GetPedPool().GetIndex(this) >> 8;

    if (Index < 0 || Index >= 140)
        return false;

    if (m_listEntryInfo.GetHeadPtr() == NULL && this != FindPlayerPed(-1))
        return false;

    return true;
}

void CPed::SetPedPositionInCar()
{
    CVector vecLocalSeatPosition;
    CVector vecFinalPosition;
    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(m_pMyVehicle->GetModelIndex());
    bool bFoundOldAnim = false;  // unused

    CMatrix Matrix(m_pMyVehicle->GetMatrix());
    CMatrix Matrix2;

    if (m_pMyVehicle->pDriver == this)
    {
        vecLocalSeatPosition = pModelInfo->GetFrontSeatPosn();
        if (m_pMyVehicle->GetBaseVehicleType() != VEHICLE_TYPE_BOAT &&
            m_pMyVehicle->GetBaseVehicleType() != VEHICLE_TYPE_BIKE)
            vecLocalSeatPosition.x = -vecLocalSeatPosition.x;

        if (m_pMyVehicle->GetVehicleType() == VEHICLE_TYPE_BMX)
            vecLocalSeatPosition.z += CMaths::Abs(((CBmx *)m_pMyVehicle)->m_fControlJump) * -0.001f;
    }
    else if (m_pMyVehicle->pPassengers[0] == this)
    {
        if (m_pMyVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE ||
            m_pMyVehicle->GetVehicleType() == VEHICLE_TYPE_QUADBIKE)
            vecLocalSeatPosition = pModelInfo->GetBackSeatPosn();
        else
            vecLocalSeatPosition = pModelInfo->GetFrontSeatPosn();
    }
    else if (m_pMyVehicle->pPassengers[1] == this)
    {
        vecLocalSeatPosition = pModelInfo->GetBackSeatPosn();
        vecLocalSeatPosition.x = -vecLocalSeatPosition.x;
    }
    else if (m_pMyVehicle->pPassengers[2] == this)
    {
        vecLocalSeatPosition = pModelInfo->GetBackSeatPosn();
    }
    else
    {
        vecLocalSeatPosition = pModelInfo->GetFrontSeatPosn();
    }

    if (m_pMyVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
    {
        ((CBike *)m_pMyVehicle)->CalculateLeanMatrix();
        Matrix = ((CBike *)m_pMyVehicle)->m_LeanMatrix;
    }
    // car node 1 (no names in the DWARF)
    else if (m_pMyVehicle->GetModelIndex() == MODEL_COMBINE)
    {
        float fChassisZPos = 0.0f;
        if (((CAutomobile *)m_pMyVehicle)->m_aCarNodes[1])
        {
            Matrix2.Attach(RwFrameGetMatrix(((CAutomobile *)m_pMyVehicle)->m_aCarNodes[1]), false);
            fChassisZPos = Matrix2.GetTranslate().z;
            Matrix2.Detach();
        }

        Matrix2.SetTranslate(0.0f, 0.0f, -fChassisZPos);
        Matrix2.RotateY(((CAutomobile *)m_pMyVehicle)->GunOrientation);
        Matrix2.Translate(0.0f, 0.0f, fChassisZPos);
        Matrix *= Matrix2;
    }

    vecFinalPosition = Multiply3x3(Matrix, vecLocalSeatPosition);
    Matrix.GetTranslate().x += vecFinalPosition.x;
    Matrix.GetTranslate().y += vecFinalPosition.y;
    Matrix.GetTranslate().z += vecFinalPosition.z;
    Matrix2.SetUnity();

    // handling anim group 13 (no names in the DWARF) seats its rear passengers sideways, facing out to either side
    if (m_pMyVehicle->pHandling->AnimGroup == 13)
    {
        if (m_pMyVehicle->pPassengers[1] == this)
        {
            m_fCurrentHeading = m_pMyVehicle->GetHeading() - HALFPI;
            Matrix2.SetTranslate(0.0f, 0.0f, 0.0f);
            Matrix2.RotateZ(-HALFPI);
            Matrix2.Translate(0.0f, 0.6f, 0.0f);
            Matrix *= Matrix2;
        }
        else if (m_pMyVehicle->pPassengers[2] == this)
        {
            m_fCurrentHeading = m_pMyVehicle->GetHeading() + HALFPI;
            Matrix2.SetTranslate(0.0f, 0.0f, 0.0f);
            Matrix2.RotateZ(HALFPI);
            Matrix *= Matrix2;
        }
        else
        {
            m_fCurrentHeading = m_pMyVehicle->GetHeading();
        }
    }
    else
    {
        m_fCurrentHeading = m_pMyVehicle->GetHeading();
    }

    m_fDesiredHeading = m_fCurrentHeading;
    SetMatrix(Matrix);
}

void RemoveAnimsFromAnimationBlock(RpClump *pClump, const char *pAnimBlock)
{
    CAnimBlock *pBlock = CAnimManager::GetAnimationBlock(pAnimBlock);

    CAnimBlendAssociation *pAnim = RpAnimBlendClumpGetFirstAssociation(pClump);
    while (pAnim)
    {
        CAnimBlendHierarchy *pHier = pAnim->GetAnimHierarchy();
        int32 index = pHier - CAnimManager::ms_aAnimations;
        if (index >= pBlock->m_animIndex && index < pBlock->m_animIndex + pBlock->m_numAnims)
            pAnim->SetBlendDelta(-1000.0f);
        pAnim = RpAnimBlendGetNextAssociation(pAnim);
    }
}

void PlayRandomAnimationsFromAnimBlock(CPed *pPed, AssocGroupId grpId, uint32 animId, int32 numAnims)
{
}

void CPed::RestoreHeadingRate()
{
    m_fHeadingChangeRate = m_pPedStats->m_fMaxHeadingChange;
}

void CPed::RestoreHeadingRateCB(CAnimBlendAssociation *pAnim, void *pData)
{
    ((CPed *)pData)->m_fHeadingChangeRate = ((CPed *)pData)->m_pPedStats->m_fMaxHeadingChange;
}

void CPed::FlagToDestroyWhenNextProcessed()
{
    m_nFlags.bRemoveFromWorld = true;

    if (m_nPedFlags.bInVehicle && m_pMyVehicle)
    {
        if (m_pMyVehicle->pDriver == this)
        {
            CleanUpOldReference((CEntity **)&m_pMyVehicle->pDriver);
            m_pMyVehicle->pDriver = NULL;

            if (IsPlayer() && m_pMyVehicle->GetStatus() != STATUS_WRECKED)
                m_pMyVehicle->SetStatus(STATUS_ABANDONED);
        }
        else
        {
            m_pMyVehicle->RemovePassenger(this);
        }

        m_nPedFlags.bInVehicle = false;

        if (IsVehiclePointerValid(m_pMyVehicle) == true)
        {
            if (m_pMyVehicle)
                m_pMyVehicle->CleanUpOldReference((CEntity **)&m_pMyVehicle);
        }
        m_pMyVehicle = NULL;

        if (CharCreatedBy == MISSION_CHAR)
            SetPedState(PED_DEAD);
        else
            SetPedState(PED_NONE);
    }
}

void CPed::SetRadioStation()
{
    CPedModelInfo *pModelInfo = (CPedModelInfo *)CModelInfo::GetModelInfo(GetModelIndex());

    if (!IsPlayer() && m_pMyVehicle && m_pMyVehicle->pDriver == this)
    {
        if (CGeneral::GetRandomTrueFalse())
            m_pMyVehicle->m_VehicleAudioEntity.m_VehicleAudioSetting.RadioStation = pModelInfo->GetFirstRadioStation();
        else
            m_pMyVehicle->m_VehicleAudioEntity.m_VehicleAudioSetting.RadioStation = pModelInfo->GetSecondRadioStation();
    }
}

CEntity *CPed::AttachPedToEntity(CEntity *pEnt, CVector vecPos, uint16 nHeading, float fHeadingLimit,
                                 eWeaponType nWeaponType)
{
    if (!pEnt)
        return NULL;

    if (m_nPedFlags.bInVehicle)
        return NULL;

    m_pAttachToEntity = pEnt;
    REGREF(m_pAttachToEntity, &m_pAttachToEntity);

    m_vecAttachOffset = vecPos;
    m_nAttachLookDirn = nHeading;
    m_fAttachHeadingLimit = fHeadingLimit;

    if (IsPlayer())
        m_nFlags.bUsesCollision = false;
    else if (pEnt->GetIsTypeVehicle())
        m_pNOCollisionVehicle = pEnt;

    if (m_eStoredWeapon == WEAPONTYPE_UNIDENTIFIED)
    {
        m_eStoredWeapon = GetWeapon()->GetWeaponType();
        m_nOriginalWeaponAmmo = GetWeapon()->GetWeaponAmmoTotal();

        if (CTheScripts::pActiveScripts && strcmp(CTheScripts::pActiveScripts->ScriptName, "heist5") == 0)
        {
            m_eStoredWeapon = WEAPONTYPE_MINIGUN;
            m_nOriginalWeaponAmmo = 400;
        }
    }

    if (IsPlayer())
    {
        if (nWeaponType != WEAPONTYPE_UNARMED)
            GiveWeapon(nWeaponType, 30000, false);
        GetPlayerData()->m_nChosenWeapon = nWeaponType;
        ((CPlayerPed *)this)->MakeChangesForNewWeapon(nWeaponType);

        if (nWeaponType == WEAPONTYPE_CAMERA)
        {
            TheCamera.SetNewPlayerWeaponMode(CCam::MODE_CAMERA, 0, 0);
        }
        else if (pEnt->GetModelIndex() == MODEL_POOLCUE &&
                 !CWeaponInfo::GetWeaponInfo(nWeaponType, 1)->IsWeaponFlagSet(WEAPONINFO_FIRSTPERSON))
        {
            TheCamera.SetNewPlayerWeaponMode(CCam::MODE_AIMWEAPON_ATTACHED, 0, 0);
            GetPlayerData()->m_bFreeAiming = true;
        }
        else
        {
            TheCamera.SetNewPlayerWeaponMode(CCam::MODE_HELICANNON_1STPERSON, 0, 0);
        }

        SetPedState(PED_SNIPER_MODE);
    }
    else
    {
        GiveWeapon(nWeaponType, 30000, false);
        SetCurrentWeapon(nWeaponType);
    }

    PositionAttachedPed();

    return pEnt;
}

CEntity *CPed::AttachPedToBike(CEntity *pEnt, CVector vecPos, uint16 nHeading, float fHeadingLimit,
                               float fVerticalLimit, eWeaponType nWeaponType)
{
    if (!AttachPedToEntity(pEnt, vecPos, nHeading, fHeadingLimit, nWeaponType))
        return NULL;

    m_fAttachVerticalLimit = fVerticalLimit;

    return pEnt;
}

void CPed::DettachPedFromEntity()
{
    CEntity *pTempEnt = m_pAttachToEntity;
    m_pAttachToEntity = NULL;

    if (GetPedState() == PED_DEAD)
    {
        return;
    }
    else if (GetPedState() == PED_DIE)
    {
        m_pNOCollisionVehicle = pTempEnt;
        ApplyMoveForce(-4.0f * pTempEnt->GetMatrix().GetForward() + CVector(0.0f, 0.0f, 4.0f));
        SetIsStanding(false);
    }
    else
    {
        CAnimManager::BlendAnimation((RpClump *)m_pRwObject, m_motionAnimGroup, ANIM_STD_IDLE, 1000.0f);

        m_nFlags.bUsesCollision = true;

        if (m_eStoredWeapon != WEAPONTYPE_UNIDENTIFIED)
        {
            GetWeapon()->SetWeaponAmmoInClip(0);
            GetWeapon()->SetWeaponAmmoTotal(0);
            SetCurrentWeapon(m_eStoredWeapon);
            GetWeapon()->SetWeaponAmmoTotal(m_nOriginalWeaponAmmo);
            m_eStoredWeapon = WEAPONTYPE_UNIDENTIFIED;
        }

        if (IsPlayer())
            ((CPlayerPed *)this)->ClearWeaponTarget();
    }
}

void CPed::PositionAttachedPed()
{
    if (!m_pAttachToEntity)
        return;

    CMatrix newMatrix, Matrix2;
    CVector vecAttachOffset;

    // 21: a car node (no names in the DWARF)
    if (m_pAttachToEntity->GetModelIndex() == MODEL_FIRELA && ((CAutomobile *)m_pAttachToEntity)->m_aCarNodes[21] &&
        m_vecAttachOffset.z < -900.0f)
    {
        newMatrix.Attach(RwFrameGetLTM(((CAutomobile *)m_pAttachToEntity)->m_aCarNodes[21]), false);
        newMatrix.Detach();
        vecAttachOffset = m_vecAttachOffset;
        vecAttachOffset.z += 1000.0f;
    }
    else
    {
        newMatrix = m_pAttachToEntity->GetMatrix();
        vecAttachOffset = m_vecAttachOffset;
    }

    CVector vecFinalPosition = Multiply3x3(newMatrix, vecAttachOffset) + newMatrix.GetTranslate();
    newMatrix.tx = vecFinalPosition.x;
    newMatrix.ty = vecFinalPosition.y;
    newMatrix.tz = vecFinalPosition.z;

    float fEntHeading = CMaths::ATan2(-newMatrix.GetForward().x, newMatrix.GetForward().y);

    if (!IsPlayer())
    {
        float fAttachedHeading = fEntHeading;
        switch (m_nAttachLookDirn)
        {
        case 0:  // the line table leaves room for it (cases at 8904, 8907, 8910); it orders the literal pool
            break;
        case 1:
            fAttachedHeading += HALFPI;
            break;
        case 2:
            fAttachedHeading += PI;
            break;
        case 3:
            fAttachedHeading += -HALFPI;
            break;
        }

        fAttachedHeading = CGeneral::LimitRadianAngle(fAttachedHeading);
        m_fCurrentHeading = CGeneral::LimitRadianAngle(m_fCurrentHeading);

        float fHeadingDiff = m_fCurrentHeading - fAttachedHeading;

        if (fHeadingDiff > PI)
            fHeadingDiff -= TWOPI;
        else if (fHeadingDiff < -PI)
            fHeadingDiff += TWOPI;

        if (fHeadingDiff > m_fAttachHeadingLimit)
            m_fCurrentHeading = fAttachedHeading + m_fAttachHeadingLimit;
        else if (fHeadingDiff < -m_fAttachHeadingLimit)
            m_fCurrentHeading = fAttachedHeading - m_fAttachHeadingLimit;

        m_fCurrentHeading = CGeneral::LimitRadianAngle(m_fCurrentHeading);
    }

    Matrix2.SetRotateZ(m_fCurrentHeading - fEntHeading);
    newMatrix *= Matrix2;

    SetMatrix(newMatrix);

    if (m_pAttachToEntity->GetIsTypeVehicle() || m_pAttachToEntity->GetIsTypeObject())
    {
        m_vecMoveSpeed = ((CPhysical *)m_pAttachToEntity)->m_vecMoveSpeed;
        m_vecTurnSpeed = ((CPhysical *)m_pAttachToEntity)->m_vecTurnSpeed;
    }

    m_pGroundPhysical = NULL;
    SetIsStanding(true);
}

void CPed::Undress(char *ModelFilename)
{
    int32 modelId = GetModelIndex();

    DeleteRwObject();

    if (IsPlayer())
        modelId = 0;

    CStreaming::RequestSpecialModel(modelId, ModelFilename, STREAMING_MISSION_REQUIRED | STREAMING_KEEP_IN_MEMORY);

    CWorld::Remove(this);
}

void CPed::Dress()
{
    int32 modelId;

    modelId = m_nModelIndex;
    m_nModelIndex = -1;
    SetModelIndex(modelId);

    if (m_nPedState != PED_DRIVING)
        SetPedState(PED_IDLE);

    CWorld::Add(this);

    RestoreHeadingRate();
}

bool CPed::IsAlive() const
{
    return m_nPedState != PED_DIE && m_nPedState != PED_DEAD;
}

void CPed::UpdateStatEnteringVehicle()
{
}

void CPed::UpdateStatLeavingVehicle()
{
}

void CPed::GetBonePosition(RwV3d &posn, uint32 boneTag, bool bCalledFromCamera)
{
    RpHAnimHierarchy *pHierarchy;
    int32 bone;
    RwMatrix *pMatrix;

    if (bCalledFromCamera)
    {
        if (!m_nPedFlags.bCalledPreRender)
        {
            UpdateRpHAnim();
            m_nPedFlags.bCalledPreRender = true;
        }
    }
    else if (!m_nPedFlags.bCalledPreRender)
    {
        *(CVector *)&posn = GetMatrix() * aStdBonePosisions[boneTag];
        return;
    }

    pHierarchy = GetAnimHierarchyFromSkinClump((RpClump *)m_pRwObject);
    if (pHierarchy == NULL)
    {
        *(CVector *)&posn = GetPosition();
        return;
    }

    bone = RpHAnimIDGetIndex(pHierarchy, boneTag);

    pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[bone];

    posn = *RwMatrixGetPos(pMatrix);
}

void CPed::ReleaseCoverPoint()
{
    if (m_pCoverPoint)
    {
        m_pCoverPoint->ReleaseCoverPointForPed(this);
        m_pCoverPoint = NULL;
    }
}

CTaskSimpleHoldEntity *CPed::GetHoldingTask()
{
    CTaskSimpleHoldEntity *pTask =
        (CTaskSimpleHoldEntity *)GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_SIMPLE_HOLD_ENTITY);
    if (pTask == NULL)
    {
        pTask =
            (CTaskSimpleHoldEntity *)GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_SIMPLE_PICKUP_ENTITY);
        if (pTask == NULL)
            pTask = (CTaskSimpleHoldEntity *)GetPedIntelligence()->FindTaskActiveByType(
                CTaskTypes::TASK_SIMPLE_PUTDOWN_ENTITY);
    }
    return pTask;
}

CEntity *CPed::GetEntityThatThisPedIsHolding()
{
    CTask *pTask;
    CEntity *pEntityBeingHeld = NULL;

    pTask = GetHoldingTask();
    if (pTask)
    {
        pEntityBeingHeld = ((CTaskSimpleHoldEntity *)pTask)->GetEntityBeingHeld();
    }
    else
    {
        pTask = GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_GO_PICKUP_ENTITY);
        if (pTask)
            pEntityBeingHeld = ((CTaskComplexGoPickUpEntity *)pTask)->GetEntityBeingHeld();
    }

    return pEntityBeingHeld;
}

void CPed::DropEntityThatThisPedIsHolding(bool8 deleteObj)
{
    CTaskSimpleHoldEntity *pTaskHold = GetHoldingTask();
    CEntity *pEntityBeingHeld;

    if (pTaskHold)
    {
        pEntityBeingHeld = pTaskHold->GetEntityBeingHeld();
        pTaskHold->DropEntity(this, true);

        if (deleteObj && pEntityBeingHeld)
        {
            if (!(pEntityBeingHeld->GetIsTypeObject() &&
                  ((CObject *)pEntityBeingHeld)->ObjectCreatedBy == MISSION_OBJECT))
            {
                pEntityBeingHeld->DeleteRwObject();
                CWorld::Remove(pEntityBeingHeld);
                delete pEntityBeingHeld;
            }
        }
    }
}

bool8 CPed::CanThrowEntityThatThisPedIsHolding()
{
    CTaskSimpleHoldEntity *pTask = GetHoldingTask();

    if (pTask)
        return pTask->CanThrowEntity();

    return false;
}

CEntity *CPed::GiveObjectToPedToHold(int32 modelIndex, bool8 dropCurrentObj)
{
    CTaskSimpleHoldEntity *pTask =
        (CTaskSimpleHoldEntity *)GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_SIMPLE_HOLD_ENTITY);
    bool8 giveObject = false;

    if (GetEntityThatThisPedIsHolding() && dropCurrentObj)
    {
        DropEntityThatThisPedIsHolding(true);
        giveObject = true;
    }
    else if (!pTask)
    {
        giveObject = true;
    }

    if (giveObject)
    {
        CEntity *pEntity = new CObject(modelIndex, false);
        pEntity->SetPosition(GetPosition());
        CWorld::Add(pEntity);

        CVector offset(0.0f, 0.0f, 0.0f);
        GetPedIntelligence()->AddTaskSecondary(
            new CTaskSimpleHoldEntity(pEntity, &offset, PED_HANDR, 16, ANIM_STD_NUM, ANIM_STD_PED, true),
            CTaskManager::TASK_SECONDARY_PARTIAL_ANIM);

        return pEntity;
    }

    return NULL;
}

void CPed::GiveWeaponAtStartOfFight()
{
    // the DWARF records no inlined SetCurrentWeapon(eWeaponType) here: the calls read the slot from the weapon info
    if (GetCharCreatedBy() == MISSION_CHAR)
        return;

    if (GetWeapon()->GetWeaponType() != WEAPONTYPE_UNARMED)
        return;

    switch (GetPedType())
    {
    case PEDTYPE_DEALER:
    case PEDTYPE_CRIMINAL:
    case PEDTYPE_PROSTITUTE:
        if ((RandomSeed & 1023) < 200)
        {
            if (m_eDelayedWeapon == WEAPONTYPE_UNIDENTIFIED)
            {
                GiveDelayedWeapon(WEAPONTYPE_KNIFE, 50);
                SetCurrentWeapon(CWeaponInfo::GetWeaponInfo(WEAPONTYPE_KNIFE, 1)->m_nWeaponSlot);
            }
        }
        if ((RandomSeed & 1023) < 400)
        {
            if (m_eDelayedWeapon == WEAPONTYPE_UNIDENTIFIED)
            {
                GiveDelayedWeapon(WEAPONTYPE_PISTOL, 50);
                SetCurrentWeapon(CWeaponInfo::GetWeaponInfo(WEAPONTYPE_PISTOL, 1)->m_nWeaponSlot);
            }
        }
        break;
    case PEDTYPE_GANG1:
    case PEDTYPE_GANG2:
    case PEDTYPE_GANG3:
    case PEDTYPE_GANG4:
    case PEDTYPE_GANG5:
    case PEDTYPE_GANG6:
    case PEDTYPE_GANG7:
    case PEDTYPE_GANG8:
    case PEDTYPE_GANG9:
    case PEDTYPE_GANG10:
        if ((RandomSeed & 1023) < 400)
        {
            if (m_eDelayedWeapon == WEAPONTYPE_UNIDENTIFIED)
            {
                GiveDelayedWeapon(WEAPONTYPE_PISTOL, 50);
                SetCurrentWeapon(CWeaponInfo::GetWeaponInfo(WEAPONTYPE_PISTOL, 1)->m_nWeaponSlot);
            }
        }
        break;
    default:
        break;
    }
}

void CPed::GiveWeaponWhenJoiningGang()
{
    // the DWARF records no inlined SetCurrentWeapon(eWeaponType) here: the calls read the slot from the weapon info
    if (GetWeapon()->GetWeaponType() == WEAPONTYPE_UNARMED && m_eDelayedWeapon == WEAPONTYPE_UNIDENTIFIED)
    {
        if (CCheat::IsCheatActive(CCheat::RECRUITME_AK47_CHEAT))
        {
            GiveDelayedWeapon(WEAPONTYPE_AK47, 200);
            SetCurrentWeapon(CWeaponInfo::GetWeaponInfo(WEAPONTYPE_AK47, 1)->m_nWeaponSlot);
        }
        else if (CCheat::IsCheatActive(CCheat::RECRUITME_ROCKET_CHEAT))
        {
            GiveDelayedWeapon(WEAPONTYPE_ROCKETLAUNCHER, 200);
            SetCurrentWeapon(CWeaponInfo::GetWeaponInfo(WEAPONTYPE_ROCKETLAUNCHER, 1)->m_nWeaponSlot);
        }
        else
        {
            GiveDelayedWeapon(WEAPONTYPE_PISTOL, 200);
            SetCurrentWeapon(CWeaponInfo::GetWeaponInfo(WEAPONTYPE_PISTOL, 1)->m_nWeaponSlot);
        }
    }
}

bool8 CPed::IsPlayingHandSignal()
{
    CTaskComplexPlayHandSignalAnim *pTask =
        (CTaskComplexPlayHandSignalAnim *)GetPedIntelligence()->FindTaskActiveByType(
            CTaskTypes::TASK_COMPLEX_HANDSIGNAL_ANIM);
    if (pTask)
        return true;

    return false;
}

void CPed::StopPlayingHandSignal()
{
    CTaskComplexPlayHandSignalAnim *pTask =
        (CTaskComplexPlayHandSignalAnim *)GetPedIntelligence()->FindTaskActiveByType(
            CTaskTypes::TASK_COMPLEX_HANDSIGNAL_ANIM);
    if (pTask)
        pTask->MakeAbortable(this, CTask::ABORT_PRIORITY_URGENT, NULL);
}

void CPed::SetPedState(const ePedState pedState)
{
    if (pedState == PED_DEAD || pedState == PED_DIE)
    {
        ReleaseCoverPoint();

        if (m_nPedFlags.bClearRadarBlipOnDeath)
            CRadar::ClearBlipForEntity(BLIPTYPE_CHAR, CPools::GetPedPool().GetIndex(this));
    }

    m_nPedState = pedState;
}

float CPed::GetWalkAnimSpeed()
{
    CAnimBlendStaticAssociation *pAnim = CAnimManager::GetAnimAssociation(m_motionAnimGroup, ANIM_STD_WALK);
    CAnimBlendHierarchy *pAnimBlendHierarchy = pAnim->GetAnimHierarchy();
    CAnimBlendSequence *pAnimBlendSequence = pAnimBlendHierarchy->GetAnimSequence(0);
    CAnimBlendKeyFrame *pKF;

    CAnimManager::UncompressAnimation(pAnimBlendHierarchy);

    if (pAnimBlendSequence->GetNumKeyFrames() > 0)
    {
        float dist, time;

        pKF = &pAnimBlendSequence->GetKeyFrame(pAnimBlendSequence->GetNumKeyFrames() - 1);
        dist = pKF->m_vecTranslation.y;

        pKF = (CAnimBlendKeyFrame *)pAnimBlendSequence->m_pKeyFrames;
        dist -= pKF->m_vecTranslation.y;

        time = pAnimBlendHierarchy->GetTotalTime();

        return dist / time;
    }

    return 0.0f;
}

bool CPed::UseFreeAimMagnetize()
{
    return false;
}

void CPed::SetWeaponLockOnTarget(CEntity *pEntLockOnTarget)
{
    CPlayerPed::bSwipeTargetHeads = m_pEntLockOnTarget && rand() % 10 == 0;

    TIDYREF(m_pEntLockOnTarget, &m_pEntLockOnTarget);
    m_pEntLockOnTarget = NULL;

    TIDYREF(m_pEntMagnetizeTarget, &m_pEntMagnetizeTarget);
    m_pEntMagnetizeTarget = NULL;

    if (pEntLockOnTarget == NULL || GetPedIntelligence()->IsInACarOrEnteringOne())
        return;

#ifdef SAMP_BUILD
    // Never engage singleplayer aimlock / lock-on targeting on the local player in SA-MP
    if (IsPlayer())
        return;
#endif

    m_pEntLockOnTarget = pEntLockOnTarget;
    REGREF(m_pEntLockOnTarget, &m_pEntLockOnTarget);
}

void CPed::GetHeadAndFootPositions(CVector &vecPedHead, CVector &vecPedFeet, bool bOffset)
{
    RpHAnimHierarchy *pHierarchy = GetAnimHierarchyFromSkinClump((RpClump *)m_pRwObject);

    int32 nHeadBoneID = RpHAnimIDGetIndex(pHierarchy, m_aPedFrames[PED_HEAD]->boneTag);
    RwMatrix *pMatHead = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[nHeadBoneID];
    vecPedHead = pMatHead->pos;

    int32 nLeftFootBoneID = RpHAnimIDGetIndex(pHierarchy, m_aPedFrames[PED_FOOTL]->boneTag);
    RwMatrix *pMatLeftFoot = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[nLeftFootBoneID];
    int32 nRightFootBoneID = RpHAnimIDGetIndex(pHierarchy, m_aPedFrames[PED_FOOTR]->boneTag);
    RwMatrix *pMatRightFoot = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[nRightFootBoneID];

    vecPedFeet = CVector((RwMatrixGetPos(pMatLeftFoot)->x + RwMatrixGetPos(pMatRightFoot)->x) * 0.5f,
                         (RwMatrixGetPos(pMatLeftFoot)->y + RwMatrixGetPos(pMatRightFoot)->y) * 0.5f,
                         (RwMatrixGetPos(pMatLeftFoot)->z + RwMatrixGetPos(pMatRightFoot)->z) * 0.5f);

    if (bOffset)
    {
        // The offsets receive the transformed vectors and the temporaries hold the constants: the DWARF puts
        // vecOffsetHead at sp+0x28 (the first call's output, which is added to vecPedHead) and its inlined
        // constructor (line 9488) stores the zeros there; tempVectorHead's (9491) stores 0.5, 0, 0.2 at sp+0x10
        CVector vecOffsetHead(0.0f, 0.0f, 0.0f);
        CVector vecOffsetFeet(0.0f, 0.0f, 0.0f);

        CVector tempVectorHead(0.5f, 0.0f, 0.2f);
        CVector tempVectorFeet(-0.5f, 0.0f, -0.2f);

        RwV3dTransformVectors((RwV3d *)&vecOffsetHead, (RwV3d *)&tempVectorHead, 1,
                              (RwMatrix *)&TheCamera.m_cameraMatrix);
        RwV3dTransformVectors((RwV3d *)&vecOffsetFeet, (RwV3d *)&tempVectorFeet, 1,
                              (RwMatrix *)&TheCamera.m_cameraMatrix);

        vecPedHead += vecOffsetHead;
        vecPedFeet += vecOffsetFeet;
    }
}

const char *CPed::GetPedStateString()
{
    switch (m_nPedState)
    {
    case PED_NONE:
        return "PED_NONE";
    case PED_IDLE:
        return "PED_IDLE";
    case PED_LOOK_ENTITY:
        return "PED_LOOK_ENTITY";
    case PED_LOOK_HEADING:
        return "PED_LOOK_HEADING";
    case PED_WANDER_RANGE:
        return "PED_WANDER_RANGE";
    case PED_WANDER_PATH:
        return "PED_WANDER_PATH";
    case PED_SEEK_POSITION:
        return "PED_SEEK_POSITION";
    case PED_SEEK_ENTITY:
        return "PED_SEEK_ENTITY";
    case PED_FLEE_POSITION:
        return "PED_FLEE_POSITION";
    case PED_FLEE_ENTITY:
        return "PED_FLEE_ENTITY";
    case PED_PURSUE:
        return "PED_PURSUE";
    case PED_FOLLOW_PATH:
        return "PED_FOLLOW_PATH";
    case PED_SNIPER_MODE:
        return "PED_SNIPER_MODE";
    case PED_ROCKETLAUNCHER_MODE:
        return "PED_ROCKETLAUNCHER_MODE";
    case PED_DUMMY:
        return "PED_DUMMY";
    case PED_PAUSE:
        return "PED_PAUSE";
    case PED_ATTACK:
        return "PED_ATTACK";
    case PED_FIGHT:
        return "PED_FIGHT";
    case PED_FACE_PHONE:
        return "PED_FACE_PHONE";
    case PED_MAKE_PHONECALL:
        return "PED_MAKE_PHONECALL";
    case PED_CHAT:
        return "PED_CHAT";
    case PED_MUG:
        return "PED_MUG";
    case PED_AIMGUN:
        return "PED_AIMGUN";
    case PED_AI_CONTROL:
        return "PED_AI_CONTROL";
    case PED_SEEK_CAR:
        return "PED_SEEK_CAR";
    case PED_SEEK_BOAT_POSITION:
        return "PED_SEEK_BOAT_POSITION:";
    case PED_FOLLOW_ROUTE:
        return "PED_FOLLOW_ROUTE";
    case PED_CPR:
        return "PED_CPR";
    case PED_SOLICIT:
        return "PED_SOLICIT";
    case PED_BUY_ICE_CREAM:
        return "PED_BUY_ICE_CREAM";
    case PED_INVESTIGATE_EVENT:
        return "PED_INVESTIGATE_EVENT";
    case PED_EVADE_STEP:
        return "PED_EVADE_STEP";
    case PED_ON_FIRE:
        return "PED_ON_FIRE";
    case PED_SUNBATHE:
        return "PED_SUNBATHE";
    case PED_FLASH:
        return "PED_FLASH";
    case PED_JOG:
        return "PED_JOG";
    case PED_ANSWER_MOBILE:
        return "PED_ANSWER_MOBILE";
    case PED_HANG_OUT:
        return "PED_HANG_OUT";
    case PED_STATES_NO_AI:
        return "PED_STATES_NO_AI";
    case PED_ABSEIL_FROM_HELI:
        return "PED_ABSEIL_FROM_HELI";
    case PED_SIT:
        return "PED_SIT";
    case PED_JUMP:
        return "PED_JUMP";
    case PED_FALL:
        return "PED_FALL";
    case PED_GETUP:
        return "PED_GETUP";
    case PED_STAGGER:
        return "PED_STAGGER";
    case PED_EVADE_DIVE:
        return "PED_EVADE_DIVE";
    case PED_STATES_CAN_SHOOT:
        return "PED_STATES_CAN_SHOOT";
    case PED_ENTER_TRAIN:
        return "PED_ENTER_TRAIN";
    case PED_EXIT_TRAIN:
        return "PED_EXIT_TRAIN";
    case PED_ARREST_PLAYER:
        return "PED_ARREST_PLAYER";
    case PED_DRIVING:
        return "PED_DRIVING";
    case PED_PASSENGER:
        return "PED_PASSENGER";
    case PED_TAXI_PASSENGER:
        return "PED_TAXI_PASSENGER";
    case PED_OPEN_DOOR:
        return "PED_OPEN_DOOR";
    case PED_DIE:
        return "PED_DIE";
    case PED_DEAD:
        return "PED_DEAD";
    case PED_DIE_BY_STEALTH:
        return "PED_DIE_BY_STEALTH";
    case PED_CARJACK:
        return "PED_CARJACK";
    case PED_DRAGGED_FROM_CAR:
        return "PED_DRAGGED_FROM_CAR";
    case PED_ENTER_CAR:
        return "PED_ENTER_CAR";
    case PED_STEAL_CAR:
        return "PED_STEAL_CAR";
    case PED_EXIT_CAR:
        return "PED_EXIT_CAR";
    case PED_HANDS_UP:
        return "PED_HANDS_UP";
    case PED_ARRESTED:
        return "PED_ARRESTED";
    case PED_DEPLOY_STINGER:
        return "PED_DEPLOY_STINGER";
    default:
        return "UNKNOWN STATE";
    }
}
