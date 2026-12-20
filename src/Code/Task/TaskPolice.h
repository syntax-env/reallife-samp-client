#pragma once

#include "../Core/Endianness.h"
#include "../Core/dma.h"
#include "Task.h"
#include "TaskGoTo.h"
#include "TaskTimer.h"
#include "TaskTypes.h"

class CAnimBlendAssociation;
class CCopPed;
class CEvent;
class CPed;
class CPlayerPed;
class CTask;
class CVehicle;

class CTaskSimpleArrestPed : public CTaskSimple
{
    CPed *m_pArrestedPed;
    bool m_bIsFinished;
    CAnimBlendAssociation *m_pAnim;
public:
    CTaskSimpleArrestPed(CPed *pPed);
    virtual ~CTaskSimpleArrestPed();  // vtable 0
    virtual CTask *Clone() const { return new CTaskSimpleArrestPed(m_pArrestedPed); }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_ARREST_PED; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual bool ProcessPed(CPed *pPed);  // vtable 9
    static void FinishAnimArrestPedCB(CAnimBlendAssociation *pAnim, void *pData);
    const CPed *GetTargetPed() const { return m_pArrestedPed; }
private:
    void StartAnim(CPed *pPed);
};

class CTaskComplexArrestPed : public CTaskComplex
{
public:
    static const float ms_fArrestRange;
    static const float ms_fArrestAssistRange;
private:
    bool m_bNewTarget;
    CPed *m_pTargetPed;
    float m_fDistanceToTarget;
    float m_fAttackRange;
    float m_fArriveRange;
    const CVehicle *m_pVehicleAttemptedWithLockedDoor;
public:
    CTaskComplexArrestPed(CPed *pTargetPed);
    virtual ~CTaskComplexArrestPed();  // vtable 0
    virtual CTask *Clone() const { return new CTaskComplexArrestPed(m_pTargetPed); }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_ARREST_PED; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
    CPed *GetTargetPed() { return m_pTargetPed; }
private:
    CTask *CreateSubTask(const int iSubTaskType, CPed *pPed);
};

class CTaskComplexPolicePursuit : public CTaskComplex
{
    uint8 m_bRoadBlockCop : 1;
    uint8 m_bPlayerInCullZone : 1;
    uint8 m_bCouldJoinPursuit : 1;
    CPed *m_pCopPed;
    CPlayerPed *m_pClosestPlayer;
public:
    CTaskComplexPolicePursuit();
    virtual ~CTaskComplexPolicePursuit();  // vtable 0
    virtual CTask *Clone() const { return new CTaskComplexPolicePursuit(); }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_POLICE_PURSUIT; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
    bool CouldJoinPursuit() { return m_bCouldJoinPursuit; }
private:
    bool SetPursuit(CPed *pPed);
    void ClearPursuit(CPed *pPed);
    bool PersistPursuit(CPed *pPed);
    void SetWeapon(CPed *pPed);
    CTask *CreateSubTask(const int iSubTaskType, CPed *pPed) const;
};

class CTaskComplexBeCop : public CTaskComplexWanderCop
{
public:
    // inline: setpieces.cpp's copies are at taskpolice.h:138-139
    CTaskComplexBeCop(const int iMoveState, const int iDir, CTask *pTask)
        : CTaskComplexWanderCop(iMoveState, iDir)
    {
        m_pTaskToPerform = pTask;
    }
    // inline: setpieces.o has weak copies of these and the vtable
    virtual ~CTaskComplexBeCop() {}  // vtable 0
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_BE_COP; }  // vtable 5
    virtual CTask *Clone() const
    {
        CTask *pClone = NULL;
        if (m_pTaskToPerform)
            pClone = m_pTaskToPerform->Clone();
        return new CTaskComplexBeCop(m_iMoveState, m_iDir, pClone);
    }  // vtable 2
};

class CTaskComplexKillCriminal : public CTaskComplex
{
    CPed *m_pCriminal;
    CCopPed *m_pCopPed;
    float m_timeToGetOutOfCar;
    bool m_bRandomise;
    bool m_bIAmFinished;
    bool m_bCantGetInCar;
    Int8 m_origDrivingMode;
    Int8 m_origMission;
    UInt8 m_origCruiseSpeed;
    bool m_bSetUp;
public:
    CTaskComplexKillCriminal(CPed *pCriminal, bool bRandomise);
    virtual ~CTaskComplexKillCriminal();  // vtable 0
    virtual CTask *Clone() const { return new CTaskComplexKillCriminal(m_pCriminal, false); }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_KILL_CRIMINAL; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
    CPed *GetCriminal() { return m_pCriminal; }
    bool AddCriminalToKill(CPed *);
private:
    CTask *CreateSubTask(const int iSubTaskType, CPed *pPed, bool bForce) const;
    CPed *FindNextCriminalToKill(CPed *pPed, bool bAny);
    bool ChangeTarget(CPed *pPed);
};

class CTaskComplexCopInCar : public CTaskComplex
{
    CVehicle *m_pCopVehicle;
    CPed *m_pColleague;
    CPed *m_pTargetPed;
    CTaskTimer m_DriverGetOutTimer;
    CTaskTimer m_NextPursuitAttemptTimer;
    uint8 m_bIsDriver : 1;
    uint8 m_bArrivedAtDestination : 1;
    uint8 m_bFirstTimeStoppedVehicle : 1;
    uint8 m_bTargetInVehicleAtDriveMissionStart : 1;
public:
    CTaskComplexCopInCar(CVehicle *pCopVehicle, CPed *pColleague, CPed *pTargetPed, bool bIsDriver);
    virtual ~CTaskComplexCopInCar();  // vtable 0
    virtual CTask *Clone() const
    {
        return new CTaskComplexCopInCar(m_pCopVehicle, m_pColleague, m_pTargetPed, m_bIsDriver);
    }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_COP_IN_CAR; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
    CPed *GetTargetPed();
    CVehicle *GetCopVehicle();
    void SetArrivedAtDestination() { m_bArrivedAtDestination = true; }
private:
    CTask *CreateSubTask(const int iSubTaskType, CPed *pPed) const;
};
