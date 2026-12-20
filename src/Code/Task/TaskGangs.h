#pragma once

#include "../Animation/AnimManagerData.h"
#include "../Core/Endianness.h"
#include "../Core/dma.h"
#include "../Maths/Vector.h"
#include "../Peds/Ped.h"
#include "../SaveLoad/GenericGameStorage.h"
#include "Task.h"
#include "TaskGoTo.h"
#include "TaskTimer.h"
#include "TaskTypes.h"

// savegame_overlay.cpp
CPed *GetPoolPed(int slot);

// savegame_overlay.cpp
void ClassSerializeError(int expected, int actual);
int GettPoolPedRef(CPed *ped);

class CAnimBlendAssociation;
class CEntity;
class CEvent;
class CPed;
class CPedGroup;
class CTask;
class CVehicle;

class CTaskComplexGangLeader : public CTaskComplex
{
    CPedGroup *m_pPedGroup;
    CTaskTimer m_wanderTimer;
    CTaskTimer m_scanTimer;
    CTaskTimer m_exhaleTimer;
    bool8 m_animsReferenced;
public:
    CTaskComplexGangLeader(CPedGroup *);
    virtual ~CTaskComplexGangLeader();  // vtable 0
    virtual CTask *Clone() const { return new CTaskComplexGangLeader(m_pPedGroup); }
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_GANG_LEADER; }
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
    virtual void ScanForStuff(CPed *pPed);  // vtable 13
    static AnimationId GetRandomGangAmbientAnim(CPed *pPed, CEntity *objectBeingHeld);
    static AnimationId GetDrinkAnim(CPed *pPed);
    static AnimationId GetSmokeAnim(CPed *pPed);
    static bool8 ShouldLoadGangAnims();
    static void DoGangAbuseSpeech(CPed *pPed1, CPed *pPed2);
    static void DoGangAttackSpeech(CPed *pPed1, CPed *pPed2);
    static CPed *TryToPassObject(CPed *pPed, CPedGroup *pPedGroup);
};

class CTaskComplexGangFollower : public CTaskComplex
{
public:
    static const float ms_fDistFromLeaderCanStop;
    static const float ms_fDistFromLeaderCanStopSqr;
    static const float ms_fTargetSlowDownDist;
    static const float ms_fTargetSlowDownDistSqr;
    static const float ms_fLeaderIsMovingDeltaDistSqr;
    static const int ms_iMaxStaticCounter;
    static uint32 ms_nUseClimbing;
private:
    CPedGroup *m_pPedGroup;
    CPed *m_pLeader;
    CVector m_leaderInitialPos;
    CVector m_offsetPos;
    CVector m_initialOffsetPos;
    float m_targetRadius;
    uint8 m_groupMembershipIndex;
    uint8 m_animsReferenced : 1;
    uint8 m_leaveGroup : 1;
    uint8 m_followLeader : 1;
    uint8 m_inPlayersGroup : 1;
    uint8 m_usingStandingStillOffsets : 1;
    CTaskTimer m_exhaleTimer;
public:
    CTaskComplexGangFollower(CPedGroup *, CPed *, uint8, CVector, float);
    virtual ~CTaskComplexGangFollower();  // vtable 0
    virtual CTask *Clone() const;  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_GANG_FOLLOWER; }
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
    CPed *GetLeader() { return m_pLeader; }
    void SetFollowLeader(bool8 val);
    CVector GetOffset();
    void SetOffset(CVector offset) { m_offsetPos = offset; }
    void CalculateOffsetPosition(CVector &outVec);
};

class CTaskSimpleGoToPointFine : public CTaskSimpleGoTo
{
    float m_moveBlendRatio;
public:
    CTaskSimpleGoToPointFine(float, CVector, float, CEntity *);
    virtual ~CTaskSimpleGoToPointFine();  // vtable 0
    virtual CTask *Clone() const
    {
        return new CTaskSimpleGoToPointFine(m_moveBlendRatio, m_vTarget, m_fTargetRadius, NULL);
    }
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_GO_TO_POINT_FINE; }
    void Finish(CPed *pPed);
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual bool ProcessPed(CPed *pPed);  // vtable 9
    void SetTargetPos(CVector targetPos);
    void SetMoveRatio(float moveRatio);
    static float BaseRatio(eMoveState movestate);
private:
    void SetBlendedMoveAnim(CPed *pPed);
};

class CTaskComplexTrackEntity : public CTaskComplex
{
    CEntity *m_pEntity;
    CVector m_offsetPos;
    bool8 m_useSprint;
    int32 m_giveUpTime;
    float m_nodeRouteDist;
    float m_giveUpDist;
    bool8 m_localOffset;
    CTaskTimer m_timer;
    float m_moveBlendRatio;
    float m_targetBlendRatio;
    CVector m_targetPos;
    float m_distToTargetSq;
    bool8 m_entityStopped;
public:
    CTaskComplexTrackEntity(CEntity *, CVector, bool8, int32, float, float, bool8);
    virtual ~CTaskComplexTrackEntity();  // vtable 0
    virtual CTask *Clone() const;  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_TRACK_ENTITY; }
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
    float GetDistToTargetSq();
    void SetOffsetPos(CVector offsetPos);
private:
    void CalcTargetPos(CPed *pPed);
    void CalcMoveRatio(CPed *pPed);
};

class CTaskGangHassleVehicle : public CTaskComplex
{
public:
    enum
    {
        HVS_TRACKING_VEHICLE,
        HVS_ALIGNING_TO_VEHICLE,
        HVS_HASSLING_VEHICLE,
        HVS_ATTACKING_DRIVER,
    } PartnerType_e;
private:
    CVehicle *m_pVehicle;
    int32 m_posId;
    bool8 m_beAggressive;
    float m_targetRadius;
    float m_bbOffset;
    CVector m_entityOffset;
    bool8 m_animsReferenced;
    int8 m_state;
    CPed *m_pDriver;
    CTaskTimer m_timer;
public:
    CTaskGangHassleVehicle(CVehicle *, int32, bool8, float, float);
    virtual ~CTaskGangHassleVehicle();  // vtable 0
    virtual CTask *Clone() const;  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_GANG_HASSLE_VEHICLE; }
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
    void CalcTargetOffset();
    float GetTargetHeading(CPed *pPed);
};

class CTaskGangHasslePed : public CTaskComplex
{
    CPed *m_pPed;
    int32 m_hassleType;
    int32 m_hassleTimeMin;
    int32 m_hassleTimeMax;
    bool8 m_animsReferenced;
    CTaskTimer m_timer;
public:
    CTaskGangHasslePed(CPed *, int32, int32, int32);
    virtual ~CTaskGangHasslePed();  // vtable 0
    virtual CTask *Clone() const
    {
        return new CTaskGangHasslePed(m_pPed, m_hassleType, m_hassleTimeMin, m_hassleTimeMax);
    }
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_GANG_HASSLE_PED; }
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
};

class CTaskComplexStareAtPed : public CTaskComplex
{
    CPedGroup *m_pPedGroup;
    CPed *m_pPed;
    int32 m_timeout;
    CTaskTimer m_timer;
    bool8 m_lookInitialised;
    bool8 m_animsReferenced;
public:
    CTaskComplexStareAtPed(CPedGroup *, CPed *, int32);
    virtual ~CTaskComplexStareAtPed();  // vtable 0
    virtual CTask *Clone() const;  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_STARE_AT_PED; }
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
};

class CTaskSimpleDoHandSignal : public CTaskSimple
{
    bool8 m_initialised;
public:
    CTaskSimpleDoHandSignal();
    virtual ~CTaskSimpleDoHandSignal();  // vtable 0
    virtual CTask *Clone() const;  // vtable 2
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_DO_HAND_SIGNAL; }
    virtual bool ProcessPed(CPed *pPed);  // vtable 9
};

class CTaskComplexSignalAtPed : public CTaskComplex
{
    CPed *m_pPed;
    int32 m_initialPause;
    bool8 m_playAnimAtEnd;
    bool8 m_animsReferenced;
public:
    CTaskComplexSignalAtPed(CPed *, int32, bool8);
    virtual ~CTaskComplexSignalAtPed();  // vtable 0
    virtual CTask *Clone() const { return new CTaskComplexSignalAtPed(m_pPed, m_initialPause, m_playAnimAtEnd); }
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_SIGNAL_AT_PED; }
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
};

class CTaskGoToVehicleAndLean : public CTaskComplex
{
    CVehicle *m_pVehicle;
    int32 m_time;
    bool8 m_animsReferenced;
    bool8 m_onRHS;
    CVector m_targetPos;
public:
    CTaskGoToVehicleAndLean(CVehicle *, int32);
    virtual ~CTaskGoToVehicleAndLean();  // vtable 0
    virtual CTask *Clone() const { return new CTaskGoToVehicleAndLean(m_pVehicle, m_time); }
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_GOTO_VEHICLE_AND_LEAN; }
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
    CVector CalcTargetPos(CPed *pPed);
    void DoTidyUp(CPed *pPed);
};

class CTaskLeanOnVehicle : public CTaskSimple
{
    CEntity *m_pEntity;
    int32 m_duration;
    bool8 m_doInstantly;
    CAnimBlendAssociation *m_pAnim;
    AnimationId m_prevAnimId;
    CTaskTimer m_taskTimer;
    bool8 m_taskFinished;
    bool8 m_taskAborting;
    bool8 m_taskAborted;
public:
    CTaskLeanOnVehicle(CEntity *, int32, bool8);
    virtual ~CTaskLeanOnVehicle();  // vtable 0
    virtual CTask *Clone() const;  // vtable 2
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_LEAN_ON_VEHICLE; }
    virtual bool ProcessPed(CPed *pPed);  // vtable 9
private:
    static void FinishAnimCB(CAnimBlendAssociation *pAnim, void *pData);
};

class CTaskComplexPassObject : public CTaskComplex
{
    CPed *m_pPed;
    bool8 m_isPasser;
    CVector m_targetPos;
    CTaskTimer m_timer;
    CEntity *m_pEntity;
public:
    CTaskComplexPassObject(CPed *, bool8);
    virtual ~CTaskComplexPassObject();  // vtable 0
    virtual CTask *Clone() const { return new CTaskComplexPassObject(m_pPed, m_isPasser); }
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_PASS_OBJECT; }
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
    void AbortIK(CPed *pPed);
};

class CTaskComplexGangJoinRespond : public CTaskComplex
{
    bool8 m_response;
    bool8 m_animsReferenced;
    int32 m_attempts;
public:
    CTaskComplexGangJoinRespond(bool8);
    virtual ~CTaskComplexGangJoinRespond();  // vtable 0
    virtual CTask *Clone() const { return new CTaskComplexGangJoinRespond(m_response); }
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_GANG_JOIN_RESPOND; }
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
        if (GetTaskType() == CTaskTypes::TASK_COMPLEX_GANG_JOIN_RESPOND)
        {
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_response, 1);
        }
        else
            ClassSerializeError(CTaskTypes::TASK_COMPLEX_GANG_JOIN_RESPOND, GetTaskType());
    }
    static CTask *CreateTask()
    {
        bool8 m_response;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_response, sizeof(m_response));
        CTask *task = new CTaskComplexGangJoinRespond(m_response);
        return task;
    }
};

class CTaskComplexProstituteSolicit : public CTaskComplex
{
public:
    static const float ms_fMaxSolicitDistanceSqr;
    static const int ms_iGiveUpTime;
    static const float ms_fMaxSolicitSpeedSqr;
    static const float ms_fSlowEnoughSpeedForSexSqr;
    static const float ms_fMinSecludedDistForSexSqr;
    static const float ms_fTooCloseDistForSexSqr;
    static const int ms_iScanForPedsFreq;
    static const float ms_fGiveUpDistanceSqr;
    static const int ms_iChargePerSec;
    static const int ms_iHealthPerSec;
    static const int ms_iShagFreqSlow;
    static const int ms_iShagFreqMid;
    static const int ms_iShagFreqFast;
private:
    CPed *m_pPunterPed;
    CVector m_InitialVehiclePos;
    uint32 m_iLastTimeCarMoving;
    uint32 m_iNextTimeToScanForPeds;
    uint32 m_iSecondsCounter;
    int16 m_iShaggingFreq;
    int16 m_iShagTimeLeft;
    uint16 m_bWaitingToStopInSecludedSpot : 1;
    uint16 m_bHavingSex : 1;
    uint16 m_bHadEnough : 1;
    uint16 m_bPedsNearby : 1;
    uint16 m_bPedsReallyNear : 1;
    uint16 m_bCopNearby : 1;
    uint16 m_bFirstTime : 1;
    uint16 m_bWaitAfterEnteringCar : 1;
    uint16 m_bSexCamModeEnabled : 1;
    uint16 m_bDoSexAudio : 1;
    uint16 m_bAgreedToSex : 1;
    uint16 m_bNoMoreHealth : 1;
    uint16 m_bHavePrintedSecludedMessage : 1;
public:
    CTaskComplexProstituteSolicit(CPed *);
    virtual ~CTaskComplexProstituteSolicit();  // vtable 0
    virtual CTask *Clone() const { return new CTaskComplexProstituteSolicit(m_pPunterPed); }
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_PROSTITUTE_SOLICIT; }
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
    static bool IsTaskValid(CPed *pProzzyPed, CPed *pPunterPed);
    static void GetRidOfPlayerProstitute();
    bool IsInSexCamMode() { return m_bSexCamModeEnabled; }
    virtual void Serialize()
    {
        {
            int taskType = GetTaskType();
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&taskType, 4);
        }
        if (GetTaskType() == CTaskTypes::TASK_COMPLEX_PROSTITUTE_SOLICIT)
        {
            if (m_pPunterPed)
            {
                int slot = GettPoolPedRef(m_pPunterPed);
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
        }
        else
            ClassSerializeError(CTaskTypes::TASK_COMPLEX_PROSTITUTE_SOLICIT, GetTaskType());
    }
    static CTask *CreateTask()
    {
        CPed *m_pPunterPed;
        {
            int pslot;
            if (UseDataFence)
                ReadDataFence();
            CGenericGameStorage::LoadDataFromWorkBuffer(&pslot, sizeof(pslot));
            m_pPunterPed = GetPoolPed(pslot);
        }
        CTask *task = new CTaskComplexProstituteSolicit(m_pPunterPed);
        return task;
    }
private:
    CTask *CreateSubTask(const int iSubTaskType, CPed *pPed);
    void SetHadEnough()
    {
        m_iShagTimeLeft = 0;
        m_bHadEnough = true;
    }
};
