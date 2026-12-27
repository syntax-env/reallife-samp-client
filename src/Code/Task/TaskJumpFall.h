// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../Core/Endianness.h"
#include "../Core/dma.h"
#include "../Core/Timer.h"
#include "../Maths/Vector.h"
#include "../Animation/AnimManagerData.h"
#include "../Animation/AnimBlendAssociation.h"
#include "Task.h"
#include "TaskTimer.h"
#include "TaskTypes.h"
#include "../Peds/Ped.h"
#include "../SaveLoad/GenericGameStorage.h"

class CAccident;
class CColModel;
class CPtrList;
class CAnimBlendAssociation;
class CAnimBlendHierarchy;
class CAnimBlock;
class CEntity;
class CObject;
class CPed;
class CTaskUtilityLineUpPedWithCar;
class CVehicle;
class CEvent;
class CPlayerPed;
class CTask;
class FxSystem_c;
struct RpClump;

// savegame_overlay.cpp
void ClassSerializeError(int expected, int actual);
int GettPoolPedRef(CPed *ped);
int GettPoolVehicleRef(CVehicle *vehicle);
int GettPoolObjRef(CObject *object);
CPed *GetPoolPed(int slot);
CVehicle *GetPoolVehicle(int slot);
CObject *GetPoolObj(int slot);

class CTaskSimpleGetUp : public CTaskSimple
{
    bool m_bHasPedGotUp;
    bool m_bIsFinished;
    CAnimBlendAssociation *m_pAnim;
public:
    CTaskSimpleGetUp();
    virtual ~CTaskSimpleGetUp();  // vtable 0
    virtual CTask *Clone() const { return new CTaskSimpleGetUp(); }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_GET_UP; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual bool ProcessPed(CPed *pPed);  // vtable 9
    bool HasPedGotUp() const { return m_bHasPedGotUp; }
    CAnimBlendAssociation *GetAnim() { return m_pAnim; }
    static void FinishAnimGetUpCB(CAnimBlendAssociation *pAnim, void *pData);
    virtual void Serialize()
    {
        {
            int taskType = GetTaskType();
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&taskType, 4);
        }
        if (GetTaskType() == CTaskTypes::TASK_SIMPLE_GET_UP)
        {
        }
        else
            ClassSerializeError(CTaskTypes::TASK_SIMPLE_GET_UP, GetTaskType());
    }  // vtable 8
    static CTask *CreateTask()
    {
        CTask *task = new CTaskSimpleGetUp();
        return task;
    }
private:
    bool StartAnim(CPed *pPed);
};

class CTaskComplexGetUpAndStandStill : public CTaskComplex
{
public:
    CTaskComplexGetUpAndStandStill();
    virtual ~CTaskComplexGetUpAndStandStill();  // vtable 0
    virtual CTask *Clone() const { return new CTaskComplexGetUpAndStandStill(); }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_GET_UP_AND_STAND_STILL; }  // vtable 5
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
    virtual void Serialize()
    {
        {
            int taskType = GetTaskType();
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&taskType, 4);
        }
        if (GetTaskType() == CTaskTypes::TASK_COMPLEX_GET_UP_AND_STAND_STILL)
        {
        }
        else
            ClassSerializeError(CTaskTypes::TASK_COMPLEX_GET_UP_AND_STAND_STILL, GetTaskType());
    }  // vtable 8
    static CTask *CreateTask()
    {
        CTask *task = new CTaskComplexGetUpAndStandStill();
        return task;
    }
private:
    CTask *CreateSubTask(const int iSubTaskType);
};

class CTaskSimpleFall : public CTaskSimple
{
public:
    static const float ms_fFallingLoopStart;
    static const float ms_fFallingLoopEnd;
private:
    bool m_bIsFinished;
    AnimationId m_animID;
    AssocGroupId m_animGroup;
    CAnimBlendAssociation *m_pAnim;
    uint32 m_nPauseLength;
    uint32 m_nPauseCountdown;
public:
    CTaskSimpleFall(const AnimationId, const AssocGroupId, uint32);
    virtual ~CTaskSimpleFall();  // vtable 0
    virtual CTask *Clone() const { return new CTaskSimpleFall(m_animID, m_animGroup, m_nPauseLength); }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_FALL; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual bool ProcessPed(CPed *pPed);  // vtable 9
    CAnimBlendAssociation *GetAnim() { return m_pAnim; }
    bool GetIsFinished() { return m_bIsFinished; }
    static void FinishAnimFallCB(CAnimBlendAssociation *pAnim, void *pData);
    void SetDownTime(const int nPauseLength)
    {
        m_nPauseLength = nPauseLength;
        m_nPauseCountdown = nPauseLength;
    }
private:
    bool StartAnim(CPed *pPed);
    void ProcessFall(CPed *pPed);
};

class CTaskComplexFallAndGetUp : public CTaskComplex
{
    AnimationId m_animID;
    AssocGroupId m_animGroup;
    int m_iDownTime;
public:
    CTaskComplexFallAndGetUp(const AnimationId, const AssocGroupId, const int);
    CTaskComplexFallAndGetUp(const int, const int);
    virtual ~CTaskComplexFallAndGetUp();  // vtable 0
    virtual CTask *Clone() const
    {
        return new CTaskComplexFallAndGetUp(m_animID, m_animGroup, m_iDownTime);
    }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_FALL_AND_GET_UP; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
    void SetDownTime(const int iDownTime);
    bool IsFalling() const;
    virtual void Serialize()
    {
        {
            int taskType = GetTaskType();
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&taskType, 4);
        }
        if (GetTaskType() == CTaskTypes::TASK_COMPLEX_FALL_AND_GET_UP)
        {
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_animID, 4);
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_animGroup, 4);
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_iDownTime, 4);
        }
        else
            ClassSerializeError(CTaskTypes::TASK_COMPLEX_FALL_AND_GET_UP, GetTaskType());
    }  // vtable 8
    static CTask *CreateTask()
    {
        AnimationId m_animID;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_animID, 4);
        AssocGroupId m_animGroup;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_animGroup, 4);
        int m_iDownTime;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_iDownTime, 4);
        CTask *task = new CTaskComplexFallAndGetUp(m_animID, m_animGroup, m_iDownTime);
        return task;
    }
private:
    CTask *CreateSubTask(const int iSubTaskType);
};

class CTaskComplexFallAndStayDown : public CTaskComplex
{
    AnimationId m_animID;
    AssocGroupId m_animGroup;
public:
    CTaskComplexFallAndStayDown(const AnimationId, const AssocGroupId);
    CTaskComplexFallAndStayDown(const int);
    virtual ~CTaskComplexFallAndStayDown();  // vtable 0
    virtual CTask *Clone() const { return new CTaskComplexFallAndStayDown(m_animID, m_animGroup); }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_FALL_AND_STAY_DOWN; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
    virtual void Serialize()
    {
        {
            int taskType = GetTaskType();
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&taskType, 4);
        }
        if (GetTaskType() == CTaskTypes::TASK_COMPLEX_FALL_AND_STAY_DOWN)
        {
            {
                AnimationId animid = m_animID;
                if (UseDataFence)
                    AddDataFence();
                CGenericGameStorage::SaveDataToWorkBuffer(&animid, 4);
            }
            {
                AssocGroupId animgroup = m_animGroup;
                if (UseDataFence)
                    AddDataFence();
                CGenericGameStorage::SaveDataToWorkBuffer(&animgroup, 4);
            }
        }
        else
            ClassSerializeError(CTaskTypes::TASK_COMPLEX_FALL_AND_STAY_DOWN, GetTaskType());
    }  // vtable 8
    static CTask *CreateTask()
    {
        AnimationId m_animID;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_animID, 4);
        AssocGroupId m_animGroup;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_animGroup, 4);
        CTask *task = new CTaskComplexFallAndStayDown(m_animID, m_animGroup);
        return task;
    }
private:
    CTask *CreateSubTask(const int iSubTaskType);
};

class CTaskComplexInAirAndLand : public CTaskComplex
{
    uint8 m_bIsJumping;
    uint8 m_bIsFallingToDeath;
    uint8 m_bDisableClimb;
public:
    CTaskComplexInAirAndLand(bool, bool);
    virtual ~CTaskComplexInAirAndLand();  // vtable 0
    virtual CTask *Clone() const
    {
        return new CTaskComplexInAirAndLand(m_bIsJumping, m_bIsFallingToDeath);
    }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_IN_AIR_AND_LAND; }  // vtable 5
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
    void DisableClimb() { m_bDisableClimb = true; }
    bool IsClimbDisabled() { return m_bDisableClimb; }
    virtual void Serialize()
    {
        {
            int taskType = GetTaskType();
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&taskType, 4);
        }
        if (GetTaskType() == CTaskTypes::TASK_COMPLEX_IN_AIR_AND_LAND)
        {
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_bIsJumping, 1);
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_bIsFallingToDeath, 1);
        }
        else
            ClassSerializeError(CTaskTypes::TASK_COMPLEX_IN_AIR_AND_LAND, GetTaskType());
    }  // vtable 8
    static CTask *CreateTask()
    {
        uint8 m_bIsJumping;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_bIsJumping, 1);
        uint8 m_bIsFallingToDeath;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_bIsFallingToDeath, 1);
        CTask *task = new CTaskComplexInAirAndLand(m_bIsJumping, m_bIsFallingToDeath);
        return task;
    }
};

class CTaskSimpleInAir : public CTaskSimple
{
    // not in the DWARF (friends never are): CTaskComplexInAirAndLand::CreateNextSubTask reads m_pAnim
    friend class CTaskComplexInAirAndLand;
public:
    static int ms_iNumStuckFallingFramesBeforeQuitting;
    static float ms_fMaxStuckVelocity;
    CVector m_vecEdge;
    float m_fEdgeHeading;
    uint8 m_nEdgeSurfaceType;
private:
    CAnimBlendAssociation *m_pAnim;
    float m_fFallVel;
    uint8 m_bIsJumping : 1;
    uint8 m_bIsFallingToDeath : 1;
    uint8 m_bTumbleWhilstFalling : 1;
    int m_iNumStuckFrames;
    CTaskTimer m_FallScreamTimer;
    CEntity *m_pClimbEnt;
public:
    CTaskSimpleInAir(bool, bool, bool);
    virtual ~CTaskSimpleInAir();  // vtable 0
    virtual CTask *Clone() const
    {
        return new CTaskSimpleInAir(m_bIsJumping, m_bIsFallingToDeath, m_bTumbleWhilstFalling);
    }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_IN_AIR; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual bool ProcessPed(CPed *pPed);  // vtable 9
    CEntity *HasPedFoundEdge() const { return m_pClimbEnt; }
    float GetFallVelocity() { return m_fFallVel; }
    static void DeleteInAirAnimCB(CAnimBlendAssociation *pAnim, void *pData);
    void ApplyRollAndPitch(CPed *pPed);
    virtual void Serialize()
    {
        {
            int taskType = GetTaskType();
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&taskType, 4);
        }
        if (GetTaskType() == CTaskTypes::TASK_SIMPLE_IN_AIR)
        {
            {
                uint8 bjump = m_bIsJumping;
                if (UseDataFence)
                    AddDataFence();
                CGenericGameStorage::SaveDataToWorkBuffer(&bjump, 1);
            }
            {
                uint8 bfall = m_bIsFallingToDeath;
                if (UseDataFence)
                    AddDataFence();
                CGenericGameStorage::SaveDataToWorkBuffer(&bfall, 1);
            }
            {
                uint8 btumble = m_bTumbleWhilstFalling;
                if (UseDataFence)
                    AddDataFence();
                CGenericGameStorage::SaveDataToWorkBuffer(&btumble, 1);
            }
        }
        else
            ClassSerializeError(CTaskTypes::TASK_SIMPLE_IN_AIR, GetTaskType());
    }  // vtable 8
    static CTask *CreateTask()
    {
        uint8 m_bIsJumping;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_bIsJumping, 1);
        uint8 m_bIsFallingToDeath;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_bIsFallingToDeath, 1);
        uint8 m_bTumbleWhilstFalling;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_bTumbleWhilstFalling, 1);
        CTask *task = new CTaskSimpleInAir(m_bIsJumping, m_bIsFallingToDeath, m_bTumbleWhilstFalling);
        return task;
    }
};

class CTaskSimpleJump : public CTaskSimple
{
public:
    static const float ms_fMinJumpSpeed;
    static const float ms_fRunJumpSpeed;
    static const float ms_fSprintJumpSpeed;
    static const float ms_fPedJumpForce;
    static const float ms_fPlayerPedJumpForce;
    CVector m_vecEdge;
    float m_fEdgeHeading;
    uint8 m_nEdgeSurfaceType;
    CEntity *m_pClimbEnt;
private:
    bool m_bIsFinished;
    bool m_bHasHitHead;
    bool m_bFacingWall;
    bool m_bHasPedJumped;
    bool m_bForceEdgeSearch;
    bool m_bUsePlayerLaunchForce;
    CAnimBlendAssociation *m_pAnim;
public:
    CTaskSimpleJump(const bool);
    virtual ~CTaskSimpleJump();  // vtable 0
    virtual CTask *Clone() const
    {
        CTaskSimpleJump *p = new CTaskSimpleJump(m_bForceEdgeSearch);
        p->m_bUsePlayerLaunchForce = m_bUsePlayerLaunchForce;
        return p;
    }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_JUMP; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    void SetUsePlayerLaunchForce(const bool b) { m_bUsePlayerLaunchForce = b; }
    virtual bool ProcessPed(CPed *pPed);  // vtable 9
    static void FinishAnimLaunchCB(CAnimBlendAssociation *pAnim, void *pData);
    bool HasPedJumped() const { return m_bHasPedJumped; }
    bool HasPedHitHead() const { return m_bHasHitHead; }
    CEntity *HasPedFoundEdge() const { return m_pClimbEnt; }
    virtual void Serialize()
    {
        {
            int taskType = GetTaskType();
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&taskType, 4);
        }
        if (GetTaskType() == CTaskTypes::TASK_SIMPLE_JUMP)
        {
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_bForceEdgeSearch, 1);
        }
        else
            ClassSerializeError(CTaskTypes::TASK_SIMPLE_JUMP, GetTaskType());
    }  // vtable 8
    static CTask *CreateTask()
    {
        bool m_bForceEdgeSearch;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_bForceEdgeSearch, sizeof(m_bForceEdgeSearch));
        CTask *task = new CTaskSimpleJump(m_bForceEdgeSearch);
        return task;
    }
private:
    bool StartLaunchAnim(CPed *pPed);
    void Launch(CPed *pPed);
    bool HasPedHitHead(CPed *pPed);
};

class CTaskSimpleLand : public CTaskSimple
{
    CAnimBlendAssociation *m_pAnim;
    AnimationId m_animID;
    uint8 m_bIsFinished : 1;
    uint8 m_bDontPlayAnim : 1;
    uint8 m_bFirstTime : 1;
public:
    CTaskSimpleLand(const AnimationId);
    virtual ~CTaskSimpleLand();  // vtable 0
    virtual CTask *Clone() const { return new CTaskSimpleLand(m_animID); }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_LAND; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual bool ProcessPed(CPed *pPed);  // vtable 9
    static void FinishAnimLandCB(CAnimBlendAssociation *pAnim, void *pData);
    bool8 LeftFootLanded();
    bool8 RightFootLanded();
    virtual void Serialize()
    {
        {
            int taskType = GetTaskType();
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&taskType, 4);
        }
        if (GetTaskType() == CTaskTypes::TASK_SIMPLE_LAND)
        {
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_animID, 4);
        }
        else
            ClassSerializeError(CTaskTypes::TASK_SIMPLE_LAND, GetTaskType());
    }  // vtable 8
    static CTask *CreateTask()
    {
        AnimationId m_animID;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_animID, sizeof(m_animID));
        CTask *task = new CTaskSimpleLand(m_animID);
        return task;
    }
};

class CTaskComplexFallToDeath : public CTaskComplex
{
public:
    static float ms_NearEdgeDist;
    static float ms_FallVerticalDistance;
    static float ms_PedChestHeightOffset;
    static float ms_PedShinHeightOffset;
    static float ms_NoRailingVerticalForce;
    static float ms_OverRailingVerticalForce;
    static float ms_LateralForceMagnitude;
private:
    CVector m_NudgeVec;
    AnimationId m_KnockedBackAnimID;
    AnimationId m_DeathAnimID;
    uint8 m_NudgeDir;
    uint8 m_bReadyToDie : 1;
    uint8 m_bDying : 1;
    uint8 m_bLandedWithImpact : 1;
    uint8 m_bFallingOverRailing : 1;
    uint8 m_bTumbleWhilstFalling : 1;
public:
    CTaskComplexFallToDeath(const int, const CVector &, bool, bool);
    virtual ~CTaskComplexFallToDeath();  // vtable 0
    static bool CalcFall(CPed *pPed, int &iFallDir, bool &bOverRailing);
    virtual CTask *Clone() const
    {
        return new CTaskComplexFallToDeath(m_NudgeDir, m_NudgeVec, m_bFallingOverRailing, m_bTumbleWhilstFalling);
    }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_FALL_TO_DEATH; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
    virtual void Serialize()
    {
        {
            int taskType = GetTaskType();
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&taskType, 4);
        }
        if (GetTaskType() == CTaskTypes::TASK_COMPLEX_FALL_TO_DEATH)
        {
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_NudgeDir, 1);
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_NudgeVec, sizeof(CVector));
            {
                uint8 bfall = m_bFallingOverRailing;
                if (UseDataFence)
                    AddDataFence();
                CGenericGameStorage::SaveDataToWorkBuffer(&bfall, 1);
            }
            {
                uint8 btumb = m_bTumbleWhilstFalling;
                if (UseDataFence)
                    AddDataFence();
                CGenericGameStorage::SaveDataToWorkBuffer(&btumb, 1);
            }
        }
        else
            ClassSerializeError(CTaskTypes::TASK_COMPLEX_FALL_TO_DEATH, GetTaskType());
    }  // vtable 8
    static CTask *CreateTask()
    {
        uint8 m_NudgeDir;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_NudgeDir, 1);
        CVector m_NudgeVec;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_NudgeVec, sizeof(m_NudgeVec));
        uint8 m_bFallingOverRailing;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_bFallingOverRailing, 1);
        uint8 m_bTumbleWhilstFalling;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_bTumbleWhilstFalling, 1);
        CTask *task =
            new CTaskComplexFallToDeath(m_NudgeDir, m_NudgeVec, m_bFallingOverRailing, m_bTumbleWhilstFalling);
        return task;
    }
private:
    CTask *CreateSubTask(const int);
};

class CTaskSimpleJetPack : public CTaskSimple
{
    bool8 m_bIsFinished;
    bool8 m_bAddedIdleAnim;
    bool8 m_bAnimsReferenced;
    bool8 m_bAttackButtonPressed;
    bool8 m_bSwitchedWeapons;
    int8 m_nThrustStop;
    int8 m_nThrustFwd;
    float m_fThrustStrafe;
    float m_fThrustAngle;
    float m_fLegSwingFwd;
    float m_fLegSwingSide;
    float m_fLegTwist;
    float m_fLegSwingFwdSpeed;
    float m_fLegSwingSideSpeed;
    float m_fLegTwistSpeed;
    CVector m_vecOldSpeed;
    float m_fOldHeading;
    RpClump *m_pJetPackClump;
    CAnimBlendAssociation *m_pAnim;
    CVector m_vecTargetPos;
    float m_fCruiseHeight;
    int32 m_nHoverTime;
    uint32 m_nStartHover;
    CEntity *m_pTargetEnt;
    FxSystem_c *m_pFxSysL;
    FxSystem_c *m_pFxSysR;
    float m_fxKeyTime;
    static float THRUST_NOMINAL;
    static float THRUST_FULL;
    static float THRUST_STRAFE;
    static float THRUST_STOP;
    static float THRUST_MAX_ANGLE;
    static float THRUST_MOVE_DAMPING;
    static float JETPACK_TURN_RATE;
    static float JETPACK_ANGLE_RATE;
    static float LEG_SWING_MAX_ANGLE;
    static float LEG_SWING_DELTA_V_MULT;
    static float LEG_SWING_GRAVITY_MULT;
    static float LEG_SWING_DAMP_FRAC;
public:
    CTaskSimpleJetPack(const CVector *, float, int32, CEntity *);
    virtual ~CTaskSimpleJetPack();  // vtable 0
    virtual CTask *Clone() const
    {
        return new CTaskSimpleJetPack(&m_vecTargetPos, m_fCruiseHeight, m_nHoverTime, m_pTargetEnt);
    }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_JETPACK; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual bool ProcessPed(CPed *pPed);  // vtable 9
    static void DeleteAnimJetPackCB(CAnimBlendAssociation *, void *);
    void ApplyRollAndPitch(CPed *pPed);
    void RenderJetPack(CPed *pPed);
    int8 GetThrust() { return m_nThrustFwd; }
    void DropJetPack(CPed *pPed);
#ifdef SAMP_BUILD
    void SetRemoteThrust(int8 fwd, float angle, float strafe)
    {
        m_nThrustFwd = fwd;
        m_fThrustAngle = angle;
        m_fThrustStrafe = strafe;
    }
#endif
    virtual void Serialize()
    {
        {
            int taskType = GetTaskType();
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&taskType, 4);
        }
        if (GetTaskType() == CTaskTypes::TASK_SIMPLE_JETPACK)
        {
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_vecTargetPos, sizeof(CVector));
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_fCruiseHeight, 4);
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_nHoverTime, 4);
            if (m_pTargetEnt)
            {
                {
                    int entType = m_pTargetEnt->GetType();
                    if (UseDataFence)
                        AddDataFence();
                    CGenericGameStorage::SaveDataToWorkBuffer(&entType, 4);
                }
                if (m_pTargetEnt->GetIsTypePed())
                {
                    int slot = GettPoolPedRef((CPed *)m_pTargetEnt);
                    if (UseDataFence)
                        AddDataFence();
                    CGenericGameStorage::SaveDataToWorkBuffer(&slot, 4);
                }
                else if (m_pTargetEnt->GetIsTypeVehicle())
                {
                    int slot = GettPoolVehicleRef((CVehicle *)m_pTargetEnt);
                    if (UseDataFence)
                        AddDataFence();
                    CGenericGameStorage::SaveDataToWorkBuffer(&slot, 4);
                }
                else if (m_pTargetEnt->GetIsTypeObject())
                {
                    int slot = GettPoolObjRef((CObject *)m_pTargetEnt);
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
        }
        else
            ClassSerializeError(CTaskTypes::TASK_SIMPLE_JETPACK, GetTaskType());
    }  // vtable 8
    static CTask *CreateTask()
    {
        CVector pVecTargetPos;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&pVecTargetPos, sizeof(pVecTargetPos));
        float fCruiseHeight;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&fCruiseHeight, 4);
        int nHoverTime;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&nHoverTime, 4);
        int entType;
        CEntity *pTargetEnt = NULL;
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
            pTargetEnt = (CEntity *)GetPoolPed(slot);
            break;
        }
        case ENTITY_TYPE_VEHICLE:
        {
            int slot;
            if (UseDataFence)
                ReadDataFence();
            CGenericGameStorage::LoadDataFromWorkBuffer(&slot, 4);
            pTargetEnt = (CEntity *)GetPoolVehicle(slot);
            break;
        }
        case ENTITY_TYPE_OBJECT:
        {
            int slot;
            if (UseDataFence)
                ReadDataFence();
            CGenericGameStorage::LoadDataFromWorkBuffer(&slot, 4);
            pTargetEnt = (CEntity *)GetPoolObj(slot);
            break;
        }
        }
        CTask *task = new CTaskSimpleJetPack(&pVecTargetPos, fCruiseHeight, nHoverTime, pTargetEnt);
        return task;
    }
private:
    void ProcessControlInput(CPlayerPed *pPlayerPed);
    void ProcessControlAI(CPed *pPed);
    bool ProcessAnims(CPed *pPed);
    void ProcessThrust(CPed *pPed);
    void DoJetPackEffect(CPed *pPed);
    void StopJetPackEffect();
};

class CTaskComplexJump : public CTaskComplex
{
    int32 m_nForceClimb;
    bool m_bUsePlayerLaunchForce;
public:
    // m_nForceClimb's values (the DWARF's anonymous enum, TaskJumpFall.h:597): no climbing, climb if an edge is found,
    // always try to climb
    enum
    {
        CLIMB_DISABLE = -1,
        CLIMB_OK,
        CLIMB_FORCE,
    };

    CTaskComplexJump(int32);
    virtual ~CTaskComplexJump();  // vtable 0
    virtual CTask *Clone() const
    {
        CTaskComplexJump *p = new CTaskComplexJump(m_nForceClimb);
        p->m_bUsePlayerLaunchForce = m_bUsePlayerLaunchForce;
        return p;
    }  // vtable 2
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_JUMP; }  // vtable 5
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
    void SetUsePlayerLaunchForce(const bool b) { m_bUsePlayerLaunchForce = b; }
    virtual void Serialize()
    {
        {
            int taskType = GetTaskType();
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&taskType, 4);
        }
        if (GetTaskType() == CTaskTypes::TASK_COMPLEX_JUMP)
        {
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_nForceClimb, 4);
        }
        else
            ClassSerializeError(CTaskTypes::TASK_COMPLEX_JUMP, GetTaskType());
    }  // vtable 8
    static CTask *CreateTask()
    {
        int32 m_nForceClimb;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_nForceClimb, sizeof(m_nForceClimb));
        CTask *task = new CTaskComplexJump(m_nForceClimb);
        return task;
    }
private:
    CTask *CreateSubTask(const int iSubTaskType, CPed *pPed);
};

class CTaskComplexClimb : public CTaskComplexJump
{
public:
    // 1 is CLIMB_FORCE, written as a number: the name would put the enum in script10's DWARF, which lacks it
    CTaskComplexClimb()
        : CTaskComplexJump(1)
    {
    }
    // inline virtuals: the original emits the vtable and these with script10.o (no key function)
    virtual ~CTaskComplexClimb() {}  // vtable 0
    virtual CTask *Clone() const { return new CTaskComplexClimb(); }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_CLIMB; }  // vtable 5
    virtual void Serialize()
    {
        {
            int taskType = GetTaskType();
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&taskType, 4);
        }
        if (GetTaskType() == CTaskTypes::TASK_COMPLEX_CLIMB)
        {
        }
        else
            ClassSerializeError(CTaskTypes::TASK_COMPLEX_CLIMB, GetTaskType());
    }  // vtable 8
    static CTask *CreateTask();
};

enum eClimbHeights
{
    CLIMB_NOT_READY,
    CLIMB_GRAB,
    CLIMB_PULLUP,
    CLIMB_STANDUP,
    CLIMB_FINISHED,
    CLIMB_VAULT,
    CLIMB_FINISHED_V,
};

class CTaskSimpleClimb : public CTaskSimple
{
public:
    static float ms_fMinForStretchGrab;
private:
    bool m_bIsFinished;
    bool m_bChangeAnimation;
    bool m_bChangePosition;
    bool m_bForceClimb;
    bool m_bInvalidClimb;
    int8 m_nHeightForAnim;
    int8 m_nHeightForPos;
    uint8 m_nSurfaceType;
    int8 m_nFallAfterVault;
    float m_fHandholdHeading;
    CVector m_vecHandholdPos;
    CEntity *m_pClimbEnt;
    int16 m_nGetToPosCounter;
    CAnimBlendAssociation *m_pAnim;
    static float ms_fHangingOffsetHorz;
    static float ms_fHangingOffsetVert;
    static float ms_fAtEdgeOffsetHorz;
    static float ms_fAtEdgeOffsetVert;
    static float ms_fStandUpOffsetHorz;
    static float ms_fStandUpOffsetVert;
    static float ms_fVaultOffsetHorz;
    static float ms_fVaultOffsetVert;
    static CColModel ms_ClimbColModel;
    static CColModel ms_StandupColModel;
    static CColModel ms_VaultColModel;
    static CColModel ms_FindEdgeColModel;
public:
    CTaskSimpleClimb(CEntity *, const CVector &, float, uint8, int8, const bool);
    virtual ~CTaskSimpleClimb();  // vtable 0
    static void Shutdown();
    virtual CTask *Clone() const
    {
        return new CTaskSimpleClimb(m_pClimbEnt, m_vecHandholdPos, m_fHandholdHeading, m_nSurfaceType, m_nHeightForAnim,
                                    m_bForceClimb);
    }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_CLIMB; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual bool ProcessPed(CPed *pPed);  // vtable 9
    static void DeleteAnimClimbCB(CAnimBlendAssociation *pAnim, void *pData);
    void GetCameraTargetPos(CPed *pPed, CVector &vecTarget);
    void GetCameraStickModifier(CPed *pPed, float &fAlpha, float &fBeta, float &fStickAlpha, float &fStickBeta);
    bool GetSkipLegCollision()
    {
        return m_nHeightForPos == CLIMB_GRAB || m_nHeightForPos == CLIMB_PULLUP || m_nHeightForPos == CLIMB_STANDUP ||
               m_nHeightForPos == CLIMB_VAULT;
    }
    static CEntity *TestForClimb(CPed *pPed, CVector &vecTargetPos, float &fGrabHeading, uint8 &nSurfaceType,
                                 bool bLaunch);
    bool TestForVault(CPed *pPed, CVector &vecHoldPos, float fHoldHeading);
    bool TestForStandUp(CPed *pPed, CVector &vecHoldPos, float fHoldHeading);
    bool WasInvalidClimb() { return m_bInvalidClimb; }
    static CEntity *ScanToGrab(CPed *pPed, CVector &vecTargetPos, float &fGrabHeading, uint8 &nSurfaceType,
                               bool bLaunch, bool bTestStandup, bool bTestDropOtherSide, CVector *pAbsPos);
    static CEntity *ScanToGrabSectorList(CPtrList &list, CPed *pPed, CVector &vecTargetPos, float &fGrabHeading,
                                         uint8 &nSurfaceType, bool bLaunch, bool bTestStandup, bool bTestDropOtherSide);
    static bool CreateColModel();
    virtual void Serialize()
    {
        {
            int taskType = GetTaskType();
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&taskType, 4);
        }
        // the original compares with the pause task's type (TASK_SIMPLE_PAUSE), so a climb always fails
        if (GetTaskType() == CTaskTypes::TASK_SIMPLE_PAUSE)
        {
            if (m_pClimbEnt)
            {
                {
                    int entType = m_pClimbEnt->GetType();
                    if (UseDataFence)
                        AddDataFence();
                    CGenericGameStorage::SaveDataToWorkBuffer(&entType, 4);
                }
                if (m_pClimbEnt->GetIsTypePed())
                {
                    int slot = GettPoolPedRef((CPed *)m_pClimbEnt);
                    if (UseDataFence)
                        AddDataFence();
                    CGenericGameStorage::SaveDataToWorkBuffer(&slot, 4);
                }
                else if (m_pClimbEnt->GetIsTypeVehicle())
                {
                    int slot = GettPoolVehicleRef((CVehicle *)m_pClimbEnt);
                    if (UseDataFence)
                        AddDataFence();
                    CGenericGameStorage::SaveDataToWorkBuffer(&slot, 4);
                }
                else if (m_pClimbEnt->GetIsTypeObject())
                {
                    int slot = GettPoolObjRef((CObject *)m_pClimbEnt);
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
            CGenericGameStorage::SaveDataToWorkBuffer(&m_vecHandholdPos, sizeof(CVector));
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_fHandholdHeading, 4);
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_nSurfaceType, 1);
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_nHeightForAnim, 1);
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_bForceClimb, 1);
        }
        else
            ClassSerializeError(CTaskTypes::TASK_SIMPLE_PAUSE, GetTaskType());
    }  // vtable 8
    static CTask *CreateTask()
    {
        int entType;
        CEntity *m_pClimbEnt = NULL;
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
            m_pClimbEnt = (CEntity *)GetPoolPed(slot);
            break;
        }
        case ENTITY_TYPE_VEHICLE:
        {
            int slot;
            if (UseDataFence)
                ReadDataFence();
            CGenericGameStorage::LoadDataFromWorkBuffer(&slot, 4);
            m_pClimbEnt = (CEntity *)GetPoolVehicle(slot);
            break;
        }
        case ENTITY_TYPE_OBJECT:
        {
            int slot;
            if (UseDataFence)
                ReadDataFence();
            CGenericGameStorage::LoadDataFromWorkBuffer(&slot, 4);
            m_pClimbEnt = (CEntity *)GetPoolObj(slot);
            break;
        }
        }
        CVector m_vecHandholdPos;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_vecHandholdPos, sizeof(m_vecHandholdPos));
        float m_fHandholdHeading;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_fHandholdHeading, 4);
        uint8 m_nSurfaceType;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_nSurfaceType, 1);
        int8 m_nHeightForAnim;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_nHeightForAnim, 1);
        bool m_bForceClimb;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_bForceClimb, 1);
        CTask *task = new CTaskSimpleClimb(m_pClimbEnt, m_vecHandholdPos, m_fHandholdHeading, m_nSurfaceType,
                                           m_nHeightForAnim, m_bForceClimb);
        return task;
    }
private:
    void StartAnim(CPed *pPed);
    void StartSpeech(CPed *pPed) const;
};

class CTaskComplexStuckInAir : public CTaskComplex
{
public:
    CTaskComplexStuckInAir();
    virtual ~CTaskComplexStuckInAir();  // vtable 0
    virtual CTask *Clone() const { return new CTaskComplexStuckInAir(); }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_STUCK_IN_AIR; }  // vtable 5
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
    virtual void Serialize()
    {
        {
            int taskType = GetTaskType();
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&taskType, 4);
        }
        if (GetTaskType() == CTaskTypes::TASK_COMPLEX_STUCK_IN_AIR)
        {
        }
        else
            ClassSerializeError(CTaskTypes::TASK_COMPLEX_STUCK_IN_AIR, GetTaskType());
    }  // vtable 8
    static CTask *CreateTask()
    {
        CTask *task = new CTaskComplexStuckInAir();
        return task;
    }
private:
    CTask *CreateSubTask(const int iSubTaskType, CPed *pPed);
};
