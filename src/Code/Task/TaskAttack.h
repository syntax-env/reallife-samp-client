#pragma once

#include "../Animation/AnimManagerData.h"
#include "../Audio/AEBasicDefinitions.h"
#include "../Core/Endianness.h"
#include "../Core/dma.h"
#include "../Core/Entity.h"
#include "../Maths/Vector.h"
#include "../Maths/Vector2D.h"
#include "../Peds/Ped.h"
#include "../SaveLoad/GenericGameStorage.h"
#include "../ModelInfo/PedModelInfo.h"
#include "Task.h"
#include "TaskTimer.h"
#include "TaskTypes.h"
#include "../Weapons/WeaponInfo.h"

class CAnimBlendAssociation;
class CColModel;
class CColSphere;
class CCollisionData;
class CEntity;
class CEvent;
class CObject;
class CPed;
class CPlayerPed;
class CTask;
class CVector;
class CVector2D;
class CVehicle;
class CWeaponInfo;

void ClassSerializeError(int expected, int actual);
int GettPoolPedRef(CPed *ped);
int GettPoolVehicleRef(CVehicle *vehicle);
int GettPoolObjRef(CObject *object);
CPed *GetPoolPed(int slot);
CVehicle *GetPoolVehicle(int slot);
CObject *GetPoolObj(int slot);

typedef struct
{
    AssocGroupId nAnimGroup;
    float fGroupRange;
    float aFireTime[5];
    float aComboTime[5];
    float aRadius[5];
    float aGroundLoopStart;
    float aBlockLoopStart;
    float aBlockLoopEnd;
    uint8 aHitLevel[5];
    uint8 aDamage[5];
    tAudioEvent aHitSound[5];
    tAudioEvent aAltHitSound[5];
    uint16 nFlags;
} tMeleeComboSet;

// tMeleeComboSet::nFlags, read as hex from melee.dat (names ours, not the original's (unconfirmed)): the set's
// attacks and anims, and two per-move masks (shifted left by the move)
#define MCOMBO_FLAG_ATTACK_2 0x1  // the set has a second attack
#define MCOMBO_FLAG_ATTACK_3 0x2  // and a third
#define MCOMBO_FLAG_GROUND_ATTACK 0x4
#define MCOMBO_FLAG_MOVING_ATTACK 0x8
#define MCOMBO_FLAG_HIT_FALL 0x10  // << the move: that attack knocks the target down
#define MCOMBO_FLAG_BLOCK 0x200  // the set has its own block anim (else UNARMED_1's)
#define MCOMBO_FLAG_IDLE 0x400  // and its own idle
#define MCOMBO_FLAG_NO_HIT_FALL 0x1000  // << the move (MATTACK_1-3)

enum eMeleeCombo
{
    MCOMBO_IDLE,
    MCOMBO_MOVE,
    MCOMBO_BLOCK,
    MCOMBO_END,
    MCOMBO_UNARMED_1,
    MCOMBO_UNARMED_2,
    MCOMBO_UNARMED_3,
    MCOMBO_UNARMED_4,
    MCOMBO_BBALLBAT,
    MCOMBO_KNIFE,
    MCOMBO_GOLFCLUB,
    MCOMBO_SWORD,
    MCOMBO_CHAINSAW,
    MCOMBO_DILDO,
    MCOMBO_FLOWERS,
    MCOMBO_KICK_STD,
    MCOMBO_PISTOL_WHIP,
    MCOMBO_NUM,
};

enum eMeleeCommand
{
    MCOMMAND_IDLE,
    MCOMMAND_END_SLOW,
    MCOMMAND_BLOCK,
    MCOMMAND_MOVE_FWD,
    MCOMMAND_MOVE_LEFT,
    MCOMMAND_MOVE_BACK,
    MCOMMAND_MOVE_RIGHT,
    MCOMMAND_SHUFFLE_FWD,
    MCOMMAND_SHUFFLE_LEFT,
    MCOMMAND_SHUFFLE_BACK,
    MCOMMAND_SHUFFLE_RIGHT,
    MCOMMAND_ATTACK_1,
    MCOMMAND_ATTACK_2,
    MCOMMAND_ATTACK_3,
    MCOMMAND_ATTACK_4,
    MCOMMAND_END_QUICK,
    MCOMMAND_END_RUNAWAY,
    MCOMMAND_END_SPRINTAWAY,
    MCOMMAND_END_DUCK,
    MCOMMAND_STEALTH_KILL,
};

enum eMeleeAttacks
{
    MATTACK_1,
    MATTACK_2,
    MATTACK_3,
    MATTACK_GROUND,
    MATTACK_MOVING,
};

enum eMeleeHitLevel
{
    MHIT_LEVEL_HIGH,
    MHIT_LEVEL_LOW,
    MHIT_LEVEL_GROUND,
    MHIT_LEVEL_BEHIND,
    MHIT_LEVEL_HIGH_LONG,
    MHIT_LEVEL_LOW_LONG,
    MHIT_LEVEL_GROUND_LONG,
    MHIT_LEVEL_NUM,
};

class CTaskSimpleFight : public CTaskSimple
{
    friend class CTaskSimpleUseGun;  // its ProcessPed strikes with a temporary fight task

public:
    static tMeleeComboSet m_aComboData[MCOMBO_NUM - MCOMBO_UNARMED_1];
    static CVector m_aHitOffset[MHIT_LEVEL_NUM];
    static CColModel m_sStrikeColModel;
    static CCollisionData m_sStrikeColData;
    static CColSphere m_sStrikeSpheres[1];
private:
    bool m_bIsFinished;
    bool m_bIsInControl;
    bool m_bAnimsReferenced;
    AssocGroupId m_nRequiredAnimGroup;
    uint16 m_nIdlePeriod;
    uint16 m_nIdleCounter;
    int8 m_nContinueStrike;
    int8 m_nChainCounter;
    CEntity *m_pTargetEntity;
    CAnimBlendAssociation *m_pAnim;
    CAnimBlendAssociation *m_pIdleAnim;
public:
    int8 m_nComboSet;
    int8 m_nCurrentMove;
    int8 m_nNextCommand;
    int8 m_nLastCommand;
    CTaskSimpleFight(CEntity *, int, uint32);
    virtual ~CTaskSimpleFight();  // vtable 0
    static void Shutdown()
    {
        m_sStrikeColData.m_pSphereArray = NULL;
        m_sStrikeColModel.m_pColData = NULL;
    }
    virtual CTask *Clone() const
    {
        return new CTaskSimpleFight(m_pTargetEntity, m_nLastCommand, m_nIdlePeriod);
    }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_FIGHT; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual bool ProcessPed(CPed *pPed);  // vtable 9
    bool ControlFight(CEntity *pTargetEntity, int8 nCommand);
    CEntity *GetTargetEntity() const;
    int8 GetCurrentCombo() const { return m_nComboSet; }
    int8 GetCurrentMove() const { return m_nCurrentMove; }
    int8 GetCurrentCommand() const { return m_nLastCommand; }
    float GetAttackRange() const
    {
        return m_aComboData[m_nComboSet - MCOMBO_UNARMED_1 < 0 ? 0 : m_nComboSet - MCOMBO_UNARMED_1].fGroupRange;
    }
    // GetAnimGroup and GetHitFallFlagSet: bodies from their inlined copies (CEventDamage::ComputeDeathAnim)
    AssocGroupId GetAnimGroup()
    {
        return m_aComboData[m_nComboSet - MCOMBO_UNARMED_1 < 0 ? 0 : m_nComboSet - MCOMBO_UNARMED_1].nAnimGroup;
    }
    bool GetHitFallFlagSet()
    {
        return (m_aComboData[m_nComboSet - MCOMBO_UNARMED_1 < 0 ? 0 : m_nComboSet - MCOMBO_UNARMED_1].nFlags &
                (MCOMBO_FLAG_HIT_FALL << m_nCurrentMove))
                   ? true
                   : false;
    }
    // the body is from its inlined copy (CEventDamage::ComputeDamageAnim)
    bool GetNoHitFallFlagSet()
    {
        return m_nCurrentMove < MATTACK_GROUND &&
               (m_aComboData[m_nComboSet - MCOMBO_UNARMED_1 < 0 ? 0 : m_nComboSet - MCOMBO_UNARMED_1].nFlags &
                (MCOMBO_FLAG_NO_HIT_FALL << m_nCurrentMove)) != 0;
    }
    tMeleeComboSet &GetMeleeComboData();
    float GetStrikeDamage(CPed *pPed);
    float GetRange() const;
    bool GetIsFinished() const;
    bool BeHitWhileBlocking(CPed *pPed, CPed *pAttacker, int8 nAttackCombo, int8 nAttackMove);
    static float GetBaseAttackRange();
    static eMeleeCombo GetComboType(char *pComboName);
private:
    void StartAnim(CPed *pPed, int nNewMove);
    int8 GetAvailableComboSet(CPed *pPed, int8 nNextCommand);
    void SetPlayerMoveAnim(CPlayerPed *pPlayerPed);
    CPed *FightHitPed(CPed *pPed, CPed *pHitPed, CVector &vecHitPoint, CVector &vecDelta, int16 nColPieceType);
    void FightHitObj(CPed *pPed, CObject *pHitObj, CVector &vecHitPoint, CVector &vecDelta, int16 nColPieceType,
                     UInt8 nColSurfaceType);
    uint8 FightStrike(CPed *pPed, CVector &vec);
    int16 ChooseAttackPlayer(CPed *pPed);
    int16 ChooseAttackAI(CPed *pPed);
    bool FindTargetOnGround(CPed *pPed);
public:
    static void FinishMeleeAnimCB(CAnimBlendAssociation *pAnim, void *pData);
    static void LoadMeleeData();
    static uint8 GetHitLevel(const char *pString);
    static Int16 GetHitSound(const int32 nHitSound);
    void FightSetUpCol(float fRadius);
    void FightHitCar(CPed *pPed, CVehicle *pHitCar, CVector &vecHitPoint, CVector &vecDelta, int16 nColPieceType,
                     UInt8 nColSurfaceType);
};

class CTaskSimpleFightingControl : public CTaskSimple
{
    bool m_bIsFinished;
    int16 m_nComboSet;
    CEntity *m_pTargetEntity;
    float m_fAttackAngle;
    float m_fAttackRange;
    float m_fAttackFreq;
    uint32 m_nNextAttackTime;
    uint32 m_nBlockCounter;
    static uint32 DEFAULT_FIGHT_ATTACK_PERIOD;
public:
    CTaskSimpleFightingControl(CEntity *, float, float);
    virtual ~CTaskSimpleFightingControl();  // vtable 0
    virtual CTask *Clone() const  // vtable 2
    {
        return new CTaskSimpleFightingControl(m_pTargetEntity, m_fAttackAngle, m_fAttackRange);
    }
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_FIGHT_CTRL; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual bool ProcessPed(CPed *pPed);  // vtable 9
    void SetAttackOffset(float fAngle, float fRange)
    {
        m_fAttackAngle = fAngle;
        m_fAttackRange = fRange;
    }
    int16 CalcMoveCommand(CPed *pPed);
};

enum eGunCommand
{
    GCOMMAND_NONE,
    GCOMMAND_AIM,
    GCOMMAND_FIRE,
    GCOMMAND_FIREBURST,
    GCOMMAND_RELOAD,
    GCOMMAND_PISTOLWHIP,
    GCOMMAND_END_LEISURE,
    GCOMMAND_END_NOW,
};

class CTaskSimpleUseGun : public CTaskSimple
{
public:
    static float WEAPON_RE_AIM_RATE;
private:
    bool m_bIsFinished;
    bool m_bIsInControl;
    bool m_bMoveControl;
    bool m_bFiredGun;
    bool m_bBlockedLOS;
    uint8 m_nFireGunThisFrame;
    bool8 m_bSkipAim;
    int8 m_nNextCommand;
    int8 m_nLastCommand;
    CVector2D m_vecMoveCommand;
    CEntity *m_pTargetEntity;
    CVector m_vecCoords;
    CAnimBlendAssociation *m_pAnim;
    CWeaponInfo *m_pWeaponInfo;
    int16 m_nBurstLength;
    int16 m_nBurstShots;
    uint8 m_nCountDownFrames;
    bool8 m_armIkInUse;
    bool8 m_lookIkInUse;
    bool8 m_bAimImmediate;
public:
    CTaskSimpleUseGun(CEntity *, CVector, int8, int16, bool8);
    virtual ~CTaskSimpleUseGun();  // vtable 0
    void Reset(CPed *pPed, CEntity *pTargetEntity, CVector vecTarget, int8 nCommand, int16 nBurstLength);
    virtual CTask *Clone() const  // vtable 2
    {
        return new CTaskSimpleUseGun(m_pTargetEntity, m_vecCoords, m_nLastCommand, m_nBurstLength, m_bAimImmediate);
    }
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_USE_GUN; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual bool ProcessPed(CPed *pPed);  // vtable 9
    bool ControlGun(CPed *pPed, CEntity *pTargetEntity, int8 nCommand);
    bool PlayerPassiveControlGun();
    bool ControlGunMove(CVector2D *pMoveVec);
    void SetBurstLength(int16 nBurstLength) { m_nBurstLength = nBurstLength; }
    virtual bool SetPedPosition(CPed *pPed);  // vtable 10
    CEntity *GetTargetEntity() const;
    CWeaponInfo *GetWeaponInfo() { return m_pWeaponInfo; }
    int8 GetCurrentCommand() const { return m_nLastCommand; }
    bool GetDoneFiring() const
    {
        return m_bFiredGun && m_nLastCommand != GCOMMAND_FIRE && m_nLastCommand != GCOMMAND_FIREBURST;
    }
    bool GetIsFiring() const { return m_nLastCommand == GCOMMAND_FIRE || m_nLastCommand == GCOMMAND_FIREBURST; }
    bool GetIsAiming() const;
    // the body is from its inlined copies (CPlayerPed::ProcessWeaponSwitch)
    bool GetIsReloading() const { return m_nLastCommand == GCOMMAND_RELOAD && m_pAnim; }
    bool GetIsFinished() const { return m_bIsFinished; }
    bool GetSkipAim() const { return m_bSkipAim; }
    bool IsLineOfSightBlocked() { return m_bBlockedLOS; }
    void SetLineOfSightBlocked(bool);
    void StartCountDown(uint8 nNumIdleFrames, bool bMax);
    void ClearAnim(CPed *pPed);
    // inline: the original has no out-of-line copy (CPlayerPed::ProcessControl inlines it)
    CAnimBlendAssociation *GetAnim() { return m_pAnim; }
    static bool RequirePistolWhip(CPed *pPed, CEntity *pTargetEnt);
    void AbortIK(CPed *pPed);
    static void FinishGunAnimCB(CAnimBlendAssociation *pAnim, void *pData);
    virtual void Serialize()  // vtable 8
    {
        {
            int taskType = GetTaskType();
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&taskType, 4);
        }
        // the type check returns early (the target and the rest are saved at the function's scope, as in
        // CTaskSimpleGunControl::Serialize)
        if (CTaskTypes::TASK_SIMPLE_USE_GUN != GetTaskType())
        {
            ClassSerializeError(CTaskTypes::TASK_SIMPLE_USE_GUN, GetTaskType());
            return;
        }
        if (m_pTargetEntity)
        {
            {
                int entType = m_pTargetEntity->GetType();
                if (UseDataFence)
                    AddDataFence();
                CGenericGameStorage::SaveDataToWorkBuffer(&entType, 4);
            }
            if (m_pTargetEntity->GetIsTypePed())
            {
                int slot = GettPoolPedRef((CPed *)m_pTargetEntity);
                if (UseDataFence)
                    AddDataFence();
                CGenericGameStorage::SaveDataToWorkBuffer(&slot, 4);
            }
            else if (m_pTargetEntity->GetIsTypeVehicle())
            {
                int slot = GettPoolVehicleRef((CVehicle *)m_pTargetEntity);
                if (UseDataFence)
                    AddDataFence();
                CGenericGameStorage::SaveDataToWorkBuffer(&slot, 4);
            }
            else if (m_pTargetEntity->GetIsTypeObject())
            {
                int slot = GettPoolObjRef((CObject *)m_pTargetEntity);
                if (UseDataFence)
                    AddDataFence();
                CGenericGameStorage::SaveDataToWorkBuffer(&slot, 4);
            }
        }
        else
        {
            int entType = ENTITY_TYPE_NOTHING;
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&entType, 4);
        }
        if (UseDataFence)
            AddDataFence();
        CGenericGameStorage::SaveDataToWorkBuffer(&m_vecCoords, sizeof(CVector));
        {
            // original bug: saves the float's first byte (0 for every command), not the command
            float tmp = m_nNextCommand;
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&tmp, 1);
        }
        if (UseDataFence)
            AddDataFence();
        CGenericGameStorage::SaveDataToWorkBuffer(&m_nBurstLength, 2);
        if (UseDataFence)
            AddDataFence();
        CGenericGameStorage::SaveDataToWorkBuffer(&m_bAimImmediate, 1);
    }
    static CTask *CreateTask()
    {
        int entType;
        CEntity *pTargetEntity = NULL;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&entType, 4);
        switch (entType)
        {
        case ENTITY_TYPE_PED:
        {
            int slot;
            if (UseDataFence)
                ReadDataFence();
            CGenericGameStorage::LoadDataFromWorkBuffer(&slot, 4);
            pTargetEntity = (CEntity *)GetPoolPed(slot);
            break;
        }
        case ENTITY_TYPE_VEHICLE:
        {
            int slot;
            if (UseDataFence)
                ReadDataFence();
            CGenericGameStorage::LoadDataFromWorkBuffer(&slot, 4);
            pTargetEntity = (CEntity *)GetPoolVehicle(slot);
            break;
        }
        case ENTITY_TYPE_OBJECT:
        {
            int slot;
            if (UseDataFence)
                ReadDataFence();
            CGenericGameStorage::LoadDataFromWorkBuffer(&slot, 4);
            pTargetEntity = (CEntity *)GetPoolObj(slot);
            break;
        }
        }
        CVector m_vecCoords;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_vecCoords, sizeof(m_vecCoords));
        int8 m_nNextCommand;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_nNextCommand, 1);
        int16 m_nBurstLength;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_nBurstLength, 2);
        bool8 m_bAimImmediate;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_bAimImmediate, 1);
        CTask *task =
            new CTaskSimpleUseGun(pTargetEntity, m_vecCoords, m_nNextCommand, m_nBurstLength, m_bAimImmediate);
        return task;
    }
private:
    void StartAnim(CPed *pPed);
    void SetMoveAnim(CPed *pPed);
    void RemoveStanceAnims(CPed *pPed, float fBlendDelta);
    void FireGun(CPed *pPed, bool bLHand);
    void AimGun(CPed *pPed);
};

enum eFiringTasks
{
    FTASK_AIM,
    FTASK_FIRE_1_BURST,
    FTASK_FIRE_1_THEN_AIM,
    FTASK_FIRE_RANDOM_BURSTS,
    FTASK_FIRE_CLIP,
    FTASK_FIRE_CONTINUOUS,
    FTASK_END,
};

class CTaskSimpleGunControl : public CTaskSimple
{
    bool m_bIsFinished;
    CEntity *m_pTargetEntity;
    CVector m_vecTargetPos;
    CVector m_vecMoveTarget;
    int32 m_nDuration;
    int16 m_nBurstLength;
    int8 m_nFiringTask;
    float m_fAttackFreq;
    uint32 m_nNextAttackTime;
    bool m_bFirstTime;
    bool m_bBlockedLOS;
    bool8 m_bAimImmediate;
    static uint32 DEFAULT_GUN_ATTACK_PERIOD;
public:
    CTaskSimpleGunControl(CEntity *, const CVector *, const CVector *, int8, int16, int32);
    virtual ~CTaskSimpleGunControl();  // vtable 0
    virtual CTask *Clone() const  // vtable 2
    {
        CTaskSimpleGunControl *p = new CTaskSimpleGunControl(m_pTargetEntity, &m_vecTargetPos, &m_vecMoveTarget,
                                                             m_nFiringTask, m_nBurstLength, m_nDuration);
        p->m_bAimImmediate = m_bAimImmediate;
        return p;
    }
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_GUN_CTRL; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual bool ProcessPed(CPed *pPed);  // vtable 9
    void SetAimImmediate(const bool b) { m_bAimImmediate = b; }
    int8 GetFiringTask();
    bool IsLineOfSightBlocked() { return m_bBlockedLOS; }
    void ChangeFiringTask(int8 nFiringTask, CEntity *pTargetEntity, CVector *pTargetPos, CVector *pMoveTarget);
    virtual void Serialize()  // vtable 8
    {
        {
            int taskType = GetTaskType();
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&taskType, 4);
        }
        // the type check returns early (the target and positions are saved at the function's scope, its lines say)
        if (CTaskTypes::TASK_SIMPLE_GUN_CTRL != GetTaskType())
        {
            ClassSerializeError(CTaskTypes::TASK_SIMPLE_GUN_CTRL, GetTaskType());
            return;
        }
        if (!m_pTargetEntity)
        {
            int entType = ENTITY_TYPE_NOTHING;
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&entType, 4);
        }
        else
        {
            {
                int entType = m_pTargetEntity->GetType();
                if (UseDataFence)
                    AddDataFence();
                CGenericGameStorage::SaveDataToWorkBuffer(&entType, 4);
            }
            if (m_pTargetEntity->GetIsTypePed())
            {
                int slot = GettPoolPedRef((CPed *)m_pTargetEntity);
                if (UseDataFence)
                    AddDataFence();
                CGenericGameStorage::SaveDataToWorkBuffer(&slot, 4);
            }
            else if (m_pTargetEntity->GetIsTypeVehicle())
            {
                int slot = GettPoolVehicleRef((CVehicle *)m_pTargetEntity);
                if (UseDataFence)
                    AddDataFence();
                CGenericGameStorage::SaveDataToWorkBuffer(&slot, 4);
            }
        }
        if (UseDataFence)
            AddDataFence();
        CGenericGameStorage::SaveDataToWorkBuffer(&m_vecTargetPos, sizeof(CVector));
        if (UseDataFence)
            AddDataFence();
        CGenericGameStorage::SaveDataToWorkBuffer(&m_vecMoveTarget, sizeof(CVector));
    }
    static CTask *CreateTask()
    {
        int entType;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&entType, 4);
        CEntity *pTargetEntity = NULL;
        switch (entType)
        {
        case ENTITY_TYPE_PED:
        {
            int slot;
            if (UseDataFence)
                ReadDataFence();
            CGenericGameStorage::LoadDataFromWorkBuffer(&slot, 4);
            pTargetEntity = (CEntity *)GetPoolPed(slot);
            break;
        }
        case ENTITY_TYPE_VEHICLE:
        {
            int slot;
            if (UseDataFence)
                ReadDataFence();
            CGenericGameStorage::LoadDataFromWorkBuffer(&slot, 4);
            pTargetEntity = (CEntity *)GetPoolVehicle(slot);
            break;
        }
        }
        CVector pTargetPos;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&pTargetPos, sizeof(pTargetPos));
        CVector pMoveTarget;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&pMoveTarget, sizeof(pMoveTarget));
        CTask *task = new CTaskSimpleGunControl(pTargetEntity, &pTargetPos, &pMoveTarget, 1, 1, -1);
        return task;
    }
};

class CTaskSimpleThrowProjectile : public CTaskSimple
{
    bool m_bIsFinished;
    bool m_bStartThrowFinished;
    bool m_bButtonReleased;
    CAnimBlendAssociation *m_pAnim;
    CEntity *m_pTargetEntity;
    CVector m_vecTargetPos;
    int32 m_nButtonCounter;
public:
    CTaskSimpleThrowProjectile(CEntity *, CVector);
    virtual ~CTaskSimpleThrowProjectile();  // vtable 0
    virtual CTask *Clone() const
    {
        return new CTaskSimpleThrowProjectile(m_pTargetEntity, m_vecTargetPos);
    }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_THROW; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual bool ProcessPed(CPed *pPed);  // vtable 9
    bool ControlThrow(bool bButtonReleased, CEntity *pEntity, CVector *pVecCoords);
    static void FinishAnimThrowProjectileCB(CAnimBlendAssociation *pAnim, void *pData);
private:
    void StartAnim(CPed *pPed);
};

class CTaskSimpleThrowControl : public CTaskSimple
{
    bool m_bIsFinished;
    bool m_bStartedThrowTask;
    CEntity *m_pTargetEntity;
    CVector m_vecTargetPos;
public:
    CTaskSimpleThrowControl(CEntity *, const CVector *);
    virtual ~CTaskSimpleThrowControl();  // vtable 0
    virtual CTask *Clone() const { return new CTaskSimpleThrowControl(m_pTargetEntity, &m_vecTargetPos); }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_THROW_CTRL; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual bool ProcessPed(CPed *pPed);  // vtable 9
};

class CTaskSimpleBeKickedOnGround : public CTaskSimple
{
    bool m_bIsFinished;
    CAnimBlendAssociation *m_pAnim;
public:
    CTaskSimpleBeKickedOnGround();
    virtual ~CTaskSimpleBeKickedOnGround();  // vtable 0
    virtual CTask *Clone() const { return new CTaskSimpleBeKickedOnGround(); }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_BE_KICKED_ON_GROUND; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual bool ProcessPed(CPed *pPed);  // vtable 9
    static void FinishAnimBeKickedOnGroundCB(CAnimBlendAssociation *pAnim, void *pData);
private:
    void StartAnim(CPed *pPed);
};

class CTaskSimpleBeHitWhileMoving : public CTaskSimple
{
    bool m_bIsFinished;
    int m_nHitLevel;
    int m_nDirn;
    CAnimBlendAssociation *m_pAnim;
public:
    CTaskSimpleBeHitWhileMoving(int, int);
    virtual ~CTaskSimpleBeHitWhileMoving();  // vtable 0
    virtual CTask *Clone() const { return new CTaskSimpleBeHitWhileMoving(m_nHitLevel, m_nDirn); }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_BE_HIT_WHILE_MOVING; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual bool ProcessPed(CPed *pPed);  // vtable 9
    static void FinishAnimBeHitWhileMovingCB(CAnimBlendAssociation *pAnim, void *pData);
private:
    void StartAnim(CPed *pPed);
};

class CTaskSimpleChoking : public CTaskSimple
{
    CPed *m_pAttacker;
    CAnimBlendAssociation *m_pAnim;
    uint32 m_nTimeRemaining;
    uint32 m_nTimeStarted;
    bool8 m_bIsTeargas;
    bool m_bIsFinished;
public:
    CTaskSimpleChoking(CPed *, bool8);
    virtual ~CTaskSimpleChoking();  // vtable 0
    virtual CTask *Clone() const { return new CTaskSimpleChoking(m_pAttacker, m_bIsTeargas); }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_CHOKING; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual bool ProcessPed(CPed *pPed);  // vtable 9
    void UpdateChoke(CPed *pPed, CPed *pAttacker, bool8 isTeargas);
    static void DeleteAnimChokeCB(CAnimBlendAssociation *pAnim, void *pData);
    virtual void Serialize()  // vtable 8
    {
        {
            int taskType = GetTaskType();
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&taskType, 4);
        }
        if (GetTaskType() == CTaskTypes::TASK_SIMPLE_CHOKING)
        {
            if (m_pAttacker)
            {
                int slot = GettPoolPedRef(m_pAttacker);
                if (UseDataFence)
                    AddDataFence();
                CGenericGameStorage::SaveDataToWorkBuffer(&slot, 4);
            }
            else
            {
                int slot = -1;
                if (UseDataFence)
                    AddDataFence();
                CGenericGameStorage::SaveDataToWorkBuffer(&slot, 4);
            }
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_bIsTeargas, 1);
        }
        else
            ClassSerializeError(CTaskTypes::TASK_SIMPLE_CHOKING, GetTaskType());
    }
    static CTask *CreateTask()
    {
        CPed *m_pAttacker;
        {
            int pslot;
            if (UseDataFence)
                ReadDataFence();
            CGenericGameStorage::LoadDataFromWorkBuffer(&pslot, 4);
            m_pAttacker = GetPoolPed(pslot);
        }
        bool8 m_bIsTeargas;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_bIsTeargas, 1);
        CTask *task = new CTaskSimpleChoking(m_pAttacker, m_bIsTeargas);
        return task;
    }
};

class CTaskSimpleBeHit : public CTaskSimple
{
    CPed *m_pAttacker;
    bool m_bIsFinished;
    bool m_bAnimAdded;
    AnimationId m_nAnimId;
    AssocGroupId m_nAnimGroup;
    const ePedPieceTypes m_eHitZone;
    int m_nHitPower;
    int m_nDirn;
    CAnimBlendAssociation *m_pAnim;
public:
    CTaskSimpleBeHit(CPed *, const ePedPieceTypes, const int, const int);
    virtual ~CTaskSimpleBeHit();  // vtable 0
    virtual CTask *Clone() const  // vtable 2
    {
        CTaskSimpleBeHit *pTask = new CTaskSimpleBeHit(m_pAttacker, m_eHitZone, m_nDirn, m_nHitPower);
        pTask->AnimAdded(m_nAnimId, m_nAnimGroup, m_bAnimAdded);
        return pTask;
    }
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_BE_HIT; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual bool ProcessPed(CPed *pPed);  // vtable 9
    void AnimAdded(AnimationId nAnimId, AssocGroupId nAnimGroup, bool bAnimAdded)
    {
        m_nAnimId = nAnimId;
        m_nAnimGroup = nAnimGroup;
        m_bAnimAdded = bAnimAdded;
    }
    static void FinishAnimBeHitCB(CAnimBlendAssociation *pAnim, void *pData);
private:
    void StartAnim(CPed *pPed);
};

class CTaskComplexReactToAttack : public CTaskComplex
{
    bool m_bNewTarget;
    bool m_bHasAborted;
    const eWeaponType m_eWeaponUsed;
    CEntity *m_pInflictor;
    float m_fDamage;
    const int m_iPedHitDir;
    const ePedPieceTypes m_eHitZone;
public:
    CTaskComplexReactToAttack(const eWeaponType, CEntity *, float, const int, const ePedPieceTypes);
    virtual ~CTaskComplexReactToAttack();  // vtable 0
    virtual CTask *Clone() const  // vtable 2
    {
        return new CTaskComplexReactToAttack(m_eWeaponUsed, m_pInflictor, m_fDamage, m_iPedHitDir, m_eHitZone);
    }
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_REACT_TO_ATTACK; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
    void ContinueFightAttack(uint8);
private:
    CTask *CreateSubTask(const int iSubTaskType);
};

class CTaskComplexKillPedOnFoot : public CTaskComplex
{
public:
    // m_nDuckingConditions' bits (the DWARF's anonymous enum, TaskAttack.h:779)
    enum
    {
        NO_DUCKING = 0,
        DUCK_WHEN_PLAYER_SHOOTING = 1,
        DUCK_WHEN_I_SHOOT = 2,
        DUCK_RANDOMLY = 4,
    };
    // m_nCompetence's values (the DWARF's anonymous enum, TaskAttack.h:787)
    enum
    {
        COMPETENCE_CRAP,
        COMPETENCE_AVERAGE,
        COMPETENCE_GOOD,
    };
    static const uint32 ms_iCheckRoomToLeaveCarFreq;
protected:
    uint8 m_bShotFiredByPlayerFlag : 1;
    uint8 m_bNewTarget : 1;
    uint8 m_bRoomToDragPedOutOfCar : 1;
    uint8 m_bTargetKilled : 1;
    uint8 m_bAimImmediate : 1;
    uint8 m_bWaitForPlayerToBeSafe : 1;
    uint8 m_bWaitingForPlayerToBeSafe : 1;
    CPed *m_pTargetPed;
    uint32 m_nDuckingConditions;
    uint32 m_nTimeToDuck;
    uint32 m_nPercentageDuckChance;
    int8 m_nCompetence;
    uint32 m_nStartTime;
    int32 m_nDuration;
    CTaskTimer m_RoomToLeaveCarTimer;
public:
    CTaskComplexKillPedOnFoot(CPed *, int32, uint32, uint32, uint32, int32);
    virtual ~CTaskComplexKillPedOnFoot();  // vtable 0
    virtual CTask *Clone() const  // vtable 2
    {
        // the original copies the flags directly (no SetAimImmediate/SetWaitForPlayerToBeSafe in its DWARF)
        CTaskComplexKillPedOnFoot *p = new CTaskComplexKillPedOnFoot(
            m_pTargetPed, m_nDuration, m_nDuckingConditions, m_nTimeToDuck, m_nPercentageDuckChance, m_nCompetence);
        p->m_bAimImmediate = m_bAimImmediate;
        p->m_bWaitForPlayerToBeSafe = m_bWaitForPlayerToBeSafe;
        return p;
    }
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
    CPed *GetTargetPed() { return m_pTargetPed; }
    void SetShotFiredByPlayerFlag(bool bValue) { m_bShotFiredByPlayerFlag = bValue; }
    void SetAimImmediate(const bool b) { m_bAimImmediate = b; }
    void SetWaitForPlayerToBeSafe(const bool b) { m_bWaitForPlayerToBeSafe = b; }
    void AbortIK(CPed *pPed);
    virtual void Serialize()  // vtable 8
    {
        {
            int taskType = GetTaskType();
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&taskType, 4);
        }
        // the type check returns early: slot is at the function's scope in the DWARF
        if (GetTaskType() != CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT)
        {
            ClassSerializeError(CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT, GetTaskType());
            return;
        }
        int slot = GettPoolPedRef(m_pTargetPed);
        if (UseDataFence)
            AddDataFence();
        CGenericGameStorage::SaveDataToWorkBuffer(&slot, 4);
    }
    static CTask *CreateTask()
    {
        int slot;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&slot, 4);
        CPed *ped = GetPoolPed(slot);
        CTask *task = new CTaskComplexKillPedOnFoot(ped, -1, 0, 0, 0, 1);
        return task;
    }
protected:
    CTask *CreateSubTask(const int iSubTaskType, CPed *pPed);
};

class CTaskComplexKillPedOnFootStealth : public CTaskComplexKillPedOnFoot
{
    CVector m_vecLastPositionSeen;
    int m_iCantSeePedStartTime;
public:
    CTaskComplexKillPedOnFootStealth(CPed *);
    virtual ~CTaskComplexKillPedOnFootStealth();  // vtable 0
    virtual CTask *Clone() const { return new CTaskComplexKillPedOnFootStealth(m_pTargetPed); }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT_STEALTH; }  // vtable 5
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
};

class CTaskComplexKillPedOnFootMelee : public CTaskComplex
{
    CPed *m_pTargetPed;
    CVector m_vecTargetPos;
    float m_fArriveRange;
    float m_fAttackRange;
    float m_fAttackAngle;
    int m_nAttackPointIndex;
    uint32 m_nLastAttackTime;
    bool m_bShotFiredByPlayerFlag;
    bool m_bNewTarget;
    int32 m_pauseTimer;
public:
    CTaskComplexKillPedOnFootMelee(CPed *);
    virtual ~CTaskComplexKillPedOnFootMelee();  // vtable 0
    virtual CTask *Clone() const { return new CTaskComplexKillPedOnFootMelee(m_pTargetPed); }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT_MELEE; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
    void CalculateSearchPositionAndRanges(CPed *pPed);
    void SetShotFiredByPlayerFlag(bool bValue) { m_bShotFiredByPlayerFlag = bValue; }
private:
    CTask *CreateSubTask(const int iSubTaskType, CPed *pPed);
};

class CTaskComplexKillPedOnFootArmed : public CTaskComplex
{
    CPed *m_pTargetPed;
    uint32 m_nShootTimer;
    uint32 m_nLastAttackTime;
    uint32 m_nTimeOfLastRoll;
    uint32 m_nDuckingConditions;
    uint32 m_nTimeToDuck;
    uint32 m_nPercentageDuckChance;
    uint32 m_nDuckTimer;
    uint32 m_nStrafeTimer;
    int8 m_nCompetence;
    uint8 m_StrafeDirection;
    bool m_bStrafeBack;
    bool m_bShotFiredByPlayerFlag;
    bool m_bNewTarget;
    bool8 m_bAimImmediate;
    CVector m_vecLosBlockedOurPos;
    CVector m_vecLosBlockedTargetPos;
    uint32 m_nLosBlockedTime;
    uint32 m_nLosClearTime;
    int32 m_iNeedToMoveInCloserTime;
public:
    // m_StrafeDirection's values (the DWARF's anonymous enum, TaskAttack.h:984)
    enum
    {
        STRAFEDIR_LEFT,
        STRAFEDIR_RIGHT,
        STRAFEDIR_FORWARD,
        STRAFEDIR_BACK,
    };
    CTaskComplexKillPedOnFootArmed(CPed *, uint32, uint32, uint32, int32);
    virtual ~CTaskComplexKillPedOnFootArmed();  // vtable 0
    virtual CTask *Clone() const  // vtable 2
    {
        CTaskComplexKillPedOnFootArmed *p = new CTaskComplexKillPedOnFootArmed(
            m_pTargetPed, m_nDuckingConditions, m_nTimeToDuck, m_nPercentageDuckChance, m_nCompetence);
        p->m_bAimImmediate = m_bAimImmediate;
        return p;
    }
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT_ARMED; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
    void SetAimImmediate(const bool b) { m_bAimImmediate = b; }
    void SetShotFiredByPlayerFlag(bool bValue) { m_bShotFiredByPlayerFlag = bValue; }
    bool LineOfSightClearForAttack(CPed *pPed);
private:
    CTask *CreateSubTask(const int iSubTaskType, CPed *pPed);
    bool IsPedInLeaderFiringLine(CPed *pPed) const;
};

class CTaskComplexDestroyCar : public CTaskComplex
{
    bool m_bNewTarget;
    CVehicle *m_pTargetVehicle;
    uint32 m_nDuckingConditions;
    uint32 m_nTimeToDuck;
    uint32 m_nPercentageDuckChance;
public:
    CTaskComplexDestroyCar(CVehicle *, uint32, uint32, uint32);
    virtual ~CTaskComplexDestroyCar();  // vtable 0
    virtual CTask *Clone() const  // vtable 2
    {
        return new CTaskComplexDestroyCar(m_pTargetVehicle, m_nDuckingConditions, m_nTimeToDuck,
                                          m_nPercentageDuckChance);
    }
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_DESTROY_CAR; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
    CVehicle *GetTargetVehicle() { return m_pTargetVehicle; }
    virtual void Serialize()  // vtable 8
    {
        {
            int taskType = GetTaskType();
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&taskType, 4);
        }
        if (GetTaskType() == CTaskTypes::TASK_COMPLEX_DESTROY_CAR)
        {
            if (m_pTargetVehicle)
            {
                int slot = GettPoolVehicleRef(m_pTargetVehicle);
                if (UseDataFence)
                    AddDataFence();
                CGenericGameStorage::SaveDataToWorkBuffer(&slot, 4);
            }
            else
            {
                int slot = -1;
                if (UseDataFence)
                    AddDataFence();
                CGenericGameStorage::SaveDataToWorkBuffer(&slot, 4);
            }
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_nDuckingConditions, 4);
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_nTimeToDuck, 4);
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_nPercentageDuckChance, 4);
        }
        else
            ClassSerializeError(CTaskTypes::TASK_COMPLEX_DESTROY_CAR, GetTaskType());
    }
    static CTask *CreateTask()
    {
        int cslot;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&cslot, 4);
        CVehicle *m_pTargetVehicle = GetPoolVehicle(cslot);
        uint32 m_nDuckingConditions;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_nDuckingConditions, 4);
        uint32 m_nTimeToDuck;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_nTimeToDuck, 4);
        uint32 m_nPercentageDuckChance;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_nPercentageDuckChance, 4);
        CTask *task =
            new CTaskComplexDestroyCar(m_pTargetVehicle, m_nDuckingConditions, m_nTimeToDuck, m_nPercentageDuckChance);
        return task;
    }
private:
    CTask *CreateSubTask(const int iSubTaskType, CPed *pPed);
};

class CTaskComplexDestroyCarMelee : public CTaskComplex
{
    bool m_bAbortAtLeisure;
    bool m_bNewTarget;
    CVehicle *m_pTargetVehicle;
    CVector m_vecTargetPos;
    float m_fAttackRange;
    float m_fAttackAngle;
    float m_fArriveRange;
    uint32 m_nLastAttackTime;
    int32 m_pauseTimer;
public:
    CTaskComplexDestroyCarMelee(CVehicle *);
    virtual ~CTaskComplexDestroyCarMelee();  // vtable 0
    virtual CTask *Clone() const { return new CTaskComplexDestroyCarMelee(m_pTargetVehicle); }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_DESTROY_CAR_MELEE; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
    void CalculateSearchPositionAndRanges(CPed *pPed);
    CVehicle *GetVehicle() { return m_pTargetVehicle; }
private:
    CTask *CreateSubTask(const int iSubTaskType, CPed *pPed);
};

class CTaskComplexDestroyCarArmed : public CTaskComplex
{
    bool m_bNewTarget;
    CVehicle *m_pTargetVehicle;
    CVector m_vecAttackerPos;
    CVector m_vecTargetPos;
    CVector m_vecToTarget;
    float m_fAttackRange;
    int32 m_nShootTimer;
    float m_fArriveRange;
    uint32 m_nLastAttackTime;
    float m_fDistanceToTarget;
    float m_fDistanceToAttackPoint;
    bool m_bUsingAttackPoint;
    int m_nAttackPointIndex;
    uint32 m_nDuckingConditions;
    uint32 m_nTimeToDuck;
    uint32 m_nPercentageDuckChance;
public:
    CTaskComplexDestroyCarArmed(CVehicle *, uint32, uint32, uint32);
    virtual ~CTaskComplexDestroyCarArmed();  // vtable 0
    virtual CTask *Clone() const  // vtable 2
    {
        return new CTaskComplexDestroyCarArmed(m_pTargetVehicle, m_nDuckingConditions, m_nTimeToDuck,
                                               m_nPercentageDuckChance);
    }
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_DESTROY_CAR_ARMED; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
    void CalculateSearchPositionAndRanges(CPed *pPed);
private:
    CTask *CreateSubTask(const int iSubTaskType, CPed *pPed);
};

class CTaskComplexRoadRage : public CTaskComplex
{
    CPed *m_pTargetPed;
public:
    CTaskComplexRoadRage(CPed *);
    virtual ~CTaskComplexRoadRage();  // vtable 0
    virtual CTask *Clone() const { return new CTaskComplexRoadRage(m_pTargetPed); }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_ROAD_RAGE; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
    void CalculateSearchPositionAndRanges(CPed *);
private:
    CTask *CreateSubTask(const int iSubTaskType, CPed *pPed) const;
};

enum eDrivebyStyle
{
    DRIVEBY_FIXED_LHS,
    DRIVEBY_FIXED_RHS,
    DRIVEBY_START_FROM_LHS,
    DRIVEBY_START_FROM_RHS,
    DRIVEBY_AI_SIDE,
    DRIVEBY_FIXED_FWD,
    DRIVEBY_FIXED_BAK,
    DRIVEBY_AI_FWD_BAK,
    DRIVEBY_AI_ALL_DIRN,
};

class CTaskSimpleGangDriveBy : public CTaskSimple
{
    bool m_bIsFinished;
    bool m_bAnimsReferenced;
    bool m_bSeatRHS;
    bool m_bInRangeToShoot;
    bool m_bInWeaponRange;
    bool m_bReachedAbortRange;
    bool m_bFromScriptCommand;
    int8 m_nNextCommand;
    int8 m_nLastCommand;
    int8 m_nBurstShots;
    int8 m_nDrivebyStyle;
    int8 m_nFrequencyPercentage;
    int8 m_nFakeShootDirn;
    int16 m_nAttackTimer;
    uint32 m_nLOSCheckTime;
    bool m_nLOSBlocked;
    float m_fAbortRange;
    AnimationId m_nRequiredAnim;
    AssocGroupId m_nRequiredAnimGroup;
    CAnimBlendAssociation *m_pAnim;
    CWeaponInfo *m_pWeaponInfo;
    CEntity *m_pTargetEntity;
    CVector m_vecCoords;
    static float ANIM_LOOP_START;
    static float ANIM_LOOP_END;
    static float ANIM_LOOP_FIRE;
public:
    CTaskSimpleGangDriveBy(CEntity *, const CVector *, float, int8, int8, bool);
    virtual ~CTaskSimpleGangDriveBy();  // vtable 0
    virtual CTask *Clone() const  // vtable 2
    {
        CTaskSimpleGangDriveBy *p = new CTaskSimpleGangDriveBy(m_pTargetEntity, &m_vecCoords, m_fAbortRange,
                                                               m_nFrequencyPercentage, m_nDrivebyStyle, m_bSeatRHS);
        p->m_bFromScriptCommand = m_bFromScriptCommand;
        return p;
    }
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_GANG_DRIVEBY; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    int8 GetCurrentCommand() const;
    virtual bool ProcessPed(CPed *pPed);  // vtable 9
    static void FinishAnimGangDriveByCB(CAnimBlendAssociation *pAnim, void *pData);
    const CEntity *GetTargetEntity() const { return m_pTargetEntity; }
    void SetFromScriptCommand(const bool b) { m_bFromScriptCommand = b; }
    void SetUpForCameraFire(CWeaponInfo *pWeaponInfo, int8 nShootDirn)
    {
        m_pWeaponInfo = pWeaponInfo;
        m_nFakeShootDirn = nShootDirn;
    }
    void FireGun(CPed *pPed);
#ifdef SAMP_BUILD
    void SetTargetCoords(const CVector &coords) { m_vecCoords = coords; }
#endif
    virtual void Serialize()  // vtable 8
    {
        {
            int taskType = GetTaskType();
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&taskType, 4);
        }
        if (GetTaskType() == CTaskTypes::TASK_SIMPLE_GANG_DRIVEBY)
        {
            if (m_pTargetEntity == NULL)
            {
                int entType = ENTITY_TYPE_NOTHING;
                if (UseDataFence)
                    AddDataFence();
                CGenericGameStorage::SaveDataToWorkBuffer(&entType, 4);
            }
            else
            {
                {
                    int entType = m_pTargetEntity->GetType();
                    if (UseDataFence)
                        AddDataFence();
                    CGenericGameStorage::SaveDataToWorkBuffer(&entType, 4);
                }
                if (m_pTargetEntity->GetIsTypePed())
                {
                    int slot = GettPoolPedRef((CPed *)m_pTargetEntity);
                    if (UseDataFence)
                        AddDataFence();
                    CGenericGameStorage::SaveDataToWorkBuffer(&slot, 4);
                }
                else if (m_pTargetEntity->GetIsTypeVehicle())
                {
                    int slot = GettPoolVehicleRef((CVehicle *)m_pTargetEntity);
                    if (UseDataFence)
                        AddDataFence();
                    CGenericGameStorage::SaveDataToWorkBuffer(&slot, 4);
                }
            }
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_vecCoords, 12);
            {
                float tmp = m_fAbortRange;
                if (UseDataFence)
                    AddDataFence();
                CGenericGameStorage::SaveDataToWorkBuffer(&tmp, 4);
            }
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_nFrequencyPercentage, 1);
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_nDrivebyStyle, 1);
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_bSeatRHS, 1);
        }
        else
            ClassSerializeError(CTaskTypes::TASK_SIMPLE_GANG_DRIVEBY, GetTaskType());
    }
    static CTask *CreateTask()
    {
        int entType;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&entType, 4);
        CEntity *pTargetEntity = NULL;
        switch (entType)
        {
        case ENTITY_TYPE_PED:
        {
            int slot;
            if (UseDataFence)
                ReadDataFence();
            CGenericGameStorage::LoadDataFromWorkBuffer(&slot, 4);
            pTargetEntity = (CEntity *)GetPoolPed(slot);
            break;
        }
        case ENTITY_TYPE_VEHICLE:
        {
            int slot;
            if (UseDataFence)
                ReadDataFence();
            CGenericGameStorage::LoadDataFromWorkBuffer(&slot, 4);
            pTargetEntity = (CEntity *)GetPoolVehicle(slot);
            break;
        }
        }
        CVector m_vecCoords;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_vecCoords, sizeof(m_vecCoords));
        float m_fAbortRange;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_fAbortRange, 4);
        int8 m_nFrequencyPercentage;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_nFrequencyPercentage, 1);
        int8 m_nDrivebyStyle;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_nDrivebyStyle, 1);
        bool m_bSeatRHS;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_bSeatRHS, 1);
        CTask *task = new CTaskSimpleGangDriveBy(pTargetEntity, &m_vecCoords, m_fAbortRange, m_nFrequencyPercentage,
                                                 m_nDrivebyStyle, m_bSeatRHS);
        return task;
    }
private:
    void LookForTarget(CPed *pPed);
    void PlayerTarget(CPed *pPed);
    bool ManageAnim(CPed *pPed);
    void AimGun(CPed *pPed);
    bool LineOfSightClearForAttack(CPed *pPed, CVector &vecTarget);
};

class CTaskComplexKillAllThreats : public CTaskComplex
{
    uint32 m_nDuckingConditions;
    uint32 m_nTimeToDuck;
    uint32 m_nPercentageDuckChance;
public:
    CTaskComplexKillAllThreats(const uint32, const uint32, const uint32);
    virtual ~CTaskComplexKillAllThreats();  // vtable 0
    virtual CTask *Clone() const  // vtable 2
    {
        return new CTaskComplexKillAllThreats(m_nDuckingConditions, m_nTimeToDuck, m_nPercentageDuckChance);
    }
    virtual int GetTaskType() const { return CTaskTypes::TASK_KILL_ALL_THREATS; }  // vtable 5
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
private:
    CPed *GetNextThreatPed(CPed &ped) const;
};

class CTaskComplexKillPedGroupOnFoot : public CTaskComplex
{
    int m_iGroupID;
    CPed *m_pCurrentPed;
public:
    CTaskComplexKillPedGroupOnFoot(const int, CPed *);
    virtual ~CTaskComplexKillPedGroupOnFoot();  // vtable 0
    virtual CTask *Clone() const { return new CTaskComplexKillPedGroupOnFoot(m_iGroupID, m_pCurrentPed); }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_KILL_PED_GROUP_ON_FOOT; }  // vtable 5
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
private:
    CTask *CreateSubTask(const int iSubTaskType, CPed *pPed) const;
    CPed *ComputeNearestLivingGroupPed(const CPed &ped, const bool bFlag) const;
};

class CTaskSimpleStealthKill : public CTaskSimple
{
    bool m_bAttacker;
    CPed *m_pOtherPed;
    AssocGroupId m_nAnimGroup;
    bool m_bIsFinished;
    bool m_bAnimAdded;
    CAnimBlendAssociation *m_pAnim;
    uint32 m_nWaitForAnimCounter;
public:
    CTaskSimpleStealthKill(bool, CPed *, AssocGroupId);
    virtual ~CTaskSimpleStealthKill();  // vtable 0
    virtual CTask *Clone() const
    {
        return new CTaskSimpleStealthKill(m_bAttacker, m_pOtherPed, m_nAnimGroup);
    }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_STEALTH_KILL; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual bool ProcessPed(CPed *pPed);  // vtable 9
    static void FinishAnimStealthKillCB(CAnimBlendAssociation *pAnim, void *pData);
    const bool GetIsAttacker() const { return m_bAttacker; }
    const CPed *GetOtherPed() const;
    const AssocGroupId GetAnimGroup() const { return m_nAnimGroup; }
    CAnimBlendAssociation *GetCurrentAnim() const;
private:
    void ManageAnim(CPed *pPed);
};

class CTaskComplexKillPedFromBoat : public CTaskComplex
{
    CPed *m_pTargetPed;
public:
    CTaskComplexKillPedFromBoat(CPed *);
    virtual ~CTaskComplexKillPedFromBoat();  // vtable 0
    virtual CTask *Clone() const { return new CTaskComplexKillPedFromBoat(m_pTargetPed); }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_KILL_PED_FROM_BOAT; }  // vtable 5
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
};

class CTaskSimpleSetCharIgnoreWeaponRangeFlag : public CTaskSimple
{
    Bool8 m_bIgnoreRange;
public:
    CTaskSimpleSetCharIgnoreWeaponRangeFlag(const Bool8 bIgnoreRange)
        : CTaskSimple(),
          m_bIgnoreRange(bIgnoreRange)
    {
    }
    virtual ~CTaskSimpleSetCharIgnoreWeaponRangeFlag() {}  // vtable 0
    virtual CTask *Clone() const { return new CTaskSimpleSetCharIgnoreWeaponRangeFlag(m_bIgnoreRange); }  // vtable 2
    virtual int GetTaskType() const  // vtable 5
    {
        return CTaskTypes::TASK_SIMPLE_SET_CHAR_IGNORE_WEAPON_RANGE_FLAG;
    }
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent) { return false; }  // vtable 7
    virtual bool ProcessPed(CPed *pPed);  // vtable 9
};

class CTaskComplexSeekCoverUntilTargetDead : public CTaskComplex
{
    int m_iGroupId;
    CPed *m_pTargetPed;
    CPed *m_pCoverPed;
public:
    CTaskComplexSeekCoverUntilTargetDead(const int);
    CTaskComplexSeekCoverUntilTargetDead(CPed *);
    virtual ~CTaskComplexSeekCoverUntilTargetDead();  // vtable 0
    virtual CTask *Clone() const  // vtable 2
    {
        if (m_iGroupId >= 0)
            return new CTaskComplexSeekCoverUntilTargetDead(m_iGroupId);
        return new CTaskComplexSeekCoverUntilTargetDead(m_pTargetPed);
    }
    virtual int GetTaskType() const { return CTaskTypes::TASK_SEEK_COVER_UNTIL_TARGET_DEAD; }  // vtable 5
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
private:
    CPed *GetTargetPed() const;
    CPed *GetCoverPed(CPed *pPed) const;
    void SetPedCoverPoint(CPed *, CPed *, CVector &) const;
};
