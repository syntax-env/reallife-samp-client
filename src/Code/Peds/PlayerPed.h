#pragma once

#include "../Core/dma.h"
#include "Ped.h"
#include "../Weapons/WeaponInfo.h"
#include "../Core/Wanted.h"

class CEntity;
class CEventDamage;
class CPad;
class CPed;
class CPlayerInfo;
class CVector;
class CWeapon;

enum eSprintType
{
    SPRINT_ON_FOOT,
    SPRINT_ON_BMX,
    SPRINT_ON_WATER,
    SPRINT_UNDER_WATER,
};

class CPlayerPed : public CPed
{
public:
    static bool bDebugPlayerInfo;
    static bool bDebugPlayerInvincible;
    static bool bDebugTargetting;
    static bool bDebugTapToTarget;
    static bool bSwipeTargetHeads;
    static bool bHasDisplayedPlayerQuitEnterCarHelpText;
    CPed *m_pMouseLockOnRecruitPed;
    int m_iMouseLockOnRecruitTimer;
    CPlayerPed(int32, bool);
    virtual ~CPlayerPed();  // vtable 0
    static void SetupPlayerPed(int32 nPlayerNum);
    static void RemovePlayerPed(int32 nPlayerNum);
    static void DeactivatePlayerPed(int32 nPlayerNum);
    static void ReactivatePlayerPed(int32 nPlayerNum);
    void SetInitialState(bool bReplay);
    virtual void ProcessControl();  // vtable 11
    virtual void SetMoveAnim() {}  // vtable 24
    void ReApplyMoveAnims();
    void SetRealMoveAnim();
    void ResetSprintEnergy();
    bool HandleSprintEnergy(bool bSprint, float fRate);
    float ControlButtonSprint(eSprintType nSprintType);
    float GetButtonSprintResults(eSprintType nSprintType);
    void ResetPlayerBreath();
    void HandlePlayerBreath(bool bUnderwater, float fRate);
    void PlayerControlRocketLauncher(CPad *);
    void PlayIdleAnimations(CPad *);
    void ProcessPlayerWeapon(CPad *pPad);
    void ProcessWeaponSwitch(CPad *pPad);
    void PickWeaponAllowedFor2Player();
    void MakeChangesForNewWeapon(int weaponSlot);
    void MakeChangesForNewWeapon(eWeaponType NewWeaponType);
    bool DoesPlayerWantNewWeapon(eWeaponType newWeapon, bool bInCar);
    void ProcessAnimGroups();
    bool FindWeaponLockOnTarget();
    CEntity *FindSprayableBuilding();
    void RotatePlayerToTrackTarget();
    bool MovementDisabledBecauseOfTargeting();
    bool FindNextWeaponLockOnTarget(CEntity *pOldTarget, bool bDirection);
    float FindTargetPriority(CEntity *pTarget);
    void HandleTapToTarget(float fTapX, float fTapY, bool bDebug);
    void HandleMeleeTargeting();
    void EvaluateTarget(CEntity *pTarget, CEntity **ppOldTarget, float *pOldTargetValue, float fWeaponRange,
                        float fLookOrientation, bool bTargetMustBeOnScreen);
    void EvaluateNeighbouringTarget(CEntity *pTarget, CEntity **ppOldTarget, float *pOldTargetValue, float fWeaponRange,
                                    float OrientationToTarget, bool bDirection);
    void UpdateCameraWeaponModes(CPad *pPad);
    void ClearWeaponTarget();
    void Compute3rdPersonMouseTarget(bool bUseCrosshair);
    void Clear3rdPersonMouseTarget();
    void DrawTriangleForMouseRecruitPed() const;
    float GetWeaponRadiusOnScreen();
    void Busted();
    void SetWantedLevel(Int32 NewLevel);
    void CheatWantedLevel(Int32 NewLevel);
    void SetWantedLevelNoDrop(Int32 NewLevel);
    // the body is from its inlined copies (CCrime::ReportCrime)
    Int32 GetWantedLevel() { return GetPlayerWanted()->GetWantedLevel(); }
    void DebugMarkVisiblePeds();
    bool DoesTargetHaveToBeBroken(CEntity *pTargetEnt, CWeapon *pWeapon);
    bool CanIKReachThisTarget(CVector Target, CWeapon *pWeapon, bool bTestYaw);
    void KeepAreaAroundPlayerClear();
    // the body is from its inlined copies (CPlayerInfo::MakePlayerSafe)
    void SetPlayerCanBeDamaged(Bool8 DmgeFlag) { m_pPlayerData->bCanBeDamaged = DmgeFlag; }
    CPlayerInfo *GetPlayerInfoForThisPlayerPed();
    void DoStuffToGoOnFire();
    void AnnoyPlayerPed(bool bUsingVees);
    void ClearAdrenaline();
    void SetNearbyPedsToInteractWithPlayer();
    // the body is from its inlined copy (CTaskComplexWaitForBus::CreateNextSubTask)
    void CollectBusFare() { m_pPlayerData->m_busFaresCollected += 5; }
    UInt32 GetCollectedBusFare();
    void ResetCollectedBusFare();
    void SetPlayerMoveBlendRatio(CVector *pvecTarget);
    CPad *GetPadFromPlayer();
    Bool8 CanPlayerStartMission();
    void SetDisablePlayerSprint(bool8 bSprintFlag) { m_pPlayerData->m_bPlayerSprintDisabled = bSprintFlag; }
    CPed *FindPedToAttack();
    void ProcessGroupBehaviour(CPad *pPad);
    void ForceGroupToAlwaysFollow(bool bOn);
    void ForceGroupToNeverFollow(bool bOn);
    void DisbandPlayerGroup();
    void MakeThisPedJoinOurGroup(CPed *pCandidate);
    void PlayerHasJustAttackedSomeone();
    void PlayerWantsToAttack();
    void MakeGroupRespondToPlayerTakingDamage(const CEventDamage &eventDamage);
    static bool PedCanBeTargettedVehicleWise(CPed *pPed);
    void TellGroupToStartFollowingPlayer(bool bFollow, bool bPlaySound, bool bChangeFollowEvenWhenEmpty);
    void MakePlayerGroupDisappear();
    void MakePlayerGroupReappear();
    virtual bool Save();  // vtable 25
    virtual bool Load();  // vtable 26
    void DisplayTargettingDebug();
    bool IsHidden() const;
};
