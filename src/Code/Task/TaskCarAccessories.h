// The whole header from the DWARF (TaskCarAccessories.cpp, chunk #168). The constructors the DWARF has private are
// public here: the car tasks in TaskCar.cpp and CCarEnterExit construct them (the DWARF never records friends).
#pragma once

#include "../Core/Endianness.h"
#include "../Core/dma.h"
#include "../Maths/Vector.h"
#include "../Animation/AnimManagerData.h"
#include "../Animation/AnimBlendAssociation.h"
#include "../SaveLoad/GenericGameStorage.h"
#include "TaskTimer.h"
#include "TaskTypes.h"
#include "Task.h"

class CAccident;
class CAnimBlendAssociation;
class CAnimBlendHierarchy;
class CAnimBlock;
class CEntity;
class CEvent;
class CPed;
class CPointRoute;
class CTaskSimpleCarWaitForDoorNotToBeInUse;
class CTaskSimpleGoToPoint;
class CTaskUtilityLineUpPedWithCar;
class CVehicle;

void ClassSerializeError(int expected, int actual);
int GettPoolVehicleRef(CVehicle *vehicle);
CVehicle *GetPoolVehicle(int slot);

class CTaskComplexGoToCarDoorAndStandStill : public CTaskComplex
{
public:
    static const float ms_fTargetRadius;
    static const float ms_fSlowDownDistance;
    static const float ms_fMaxSeekDistance;
    static const int ms_iMaxSeekTime;
    static const float ms_fSmallDistSq;
private:
    CVehicle *m_pTargetVehicle;
    int m_iMoveState;
    bool m_bIsDriver;
    float m_fTargetRadius;
    float m_fSlowDownDistance;
    float m_fMaxSeekDistance;
    int m_iMaxSeekTime;
    CTaskTimer m_timer;
    int m_iTargetDoor;
    CVector m_vTarget;
    int m_iTargetSeat;
    bool m_bTryingToEnterInWater;
    bool m_bAchievedTargetDoor;
    CPointRoute *m_RouteToDoor;
public:
    CTaskComplexGoToCarDoorAndStandStill(CVehicle *pTargetVehicle, const int iMoveState, const bool bIsDriver,
                                         const int iTargetSeat, const float fTargetRadius,
                                         const float fSlowDownDistance, const float fMaxSeekDistance,
                                         const int iMaxSeekTime);
    virtual ~CTaskComplexGoToCarDoorAndStandStill();  // vtable 0
    virtual CTask *Clone() const  // vtable 2
    {
        return new CTaskComplexGoToCarDoorAndStandStill(m_pTargetVehicle, m_iMoveState, m_bIsDriver, m_iTargetSeat,
                                                        m_fTargetRadius, m_fSlowDownDistance, m_fMaxSeekDistance,
                                                        m_iMaxSeekTime);
    }
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_GO_TO_CAR_DOOR_AND_STAND_STILL; }  // vtable 5
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    int GetTargetDoor() const { return m_iTargetDoor; }
    void SetTargetDoor(int iTargetDoor) { m_iTargetDoor = iTargetDoor; }
    void SetTargetDoorPos(CVector &vecTarget) { m_vTarget = vecTarget; }
    void SetTargetSeat(int);
    const CVector &GetTargetDoorPos() const { return m_vTarget; }
    bool HasAchievedDoor() const { return m_bAchievedTargetDoor; }
    void SetTryingToEnterInWater() { m_bTryingToEnterInWater = true; }
    virtual void Serialize()  // vtable 8
    {
        {
            int taskType = GetTaskType();
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&taskType, 4);
        }
        if (GetTaskType() == CTaskTypes::TASK_COMPLEX_GO_TO_CAR_DOOR_AND_STAND_STILL)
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
            CGenericGameStorage::SaveDataToWorkBuffer(&m_iMoveState, 4);
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_bIsDriver, 1);
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_iTargetSeat, 4);
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_fTargetRadius, 4);
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_fSlowDownDistance, 4);
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_iMaxSeekTime, 4);
        }
        else
            ClassSerializeError(CTaskTypes::TASK_COMPLEX_GO_TO_CAR_DOOR_AND_STAND_STILL, GetTaskType());
    }
    static CTask *CreateTask()
    {
        int cslot;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&cslot, 4);
        CVehicle *m_pTargetVehicle = GetPoolVehicle(cslot);
        int m_iMoveState;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_iMoveState, 4);
        bool m_bIsDriver;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_bIsDriver, 1);
        int m_iTargetSeat;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_iTargetSeat, 4);
        float m_fTargetRadius;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_fTargetRadius, 4);
        float m_fSlowDownDistance;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_fSlowDownDistance, 4);
        int m_iMaxSeekTime;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_iMaxSeekTime, 4);
        // the original passes the saved seek time as the max seek distance and the default seek time
        CTask *task = new CTaskComplexGoToCarDoorAndStandStill(m_pTargetVehicle, m_iMoveState, m_bIsDriver,
                                                               m_iTargetSeat, m_fTargetRadius, m_fSlowDownDistance,
                                                               m_iMaxSeekTime, ms_iMaxSeekTime);
        return task;
    }
private:
    CTask *CreateSubTask(const int iSubTaskType, CPed *pPed) const;
    bool IsVehicleInRange(const CPed &ped) const;
    void ComputeRouteToDoor(const CPed &ped);
};

class CTaskSimpleCarAlign : public CTaskSimple
{
public:
    static const float ms_fMinHeightForJump;
private:
    bool m_bIsFinished;
    CAnimBlendAssociation *m_pAnim;
    CVehicle *m_pTargetVehicle;
    CVector m_vTargetDoorPos;
    int m_iTargetDoor;
    CTaskUtilityLineUpPedWithCar *m_pUtility;
public:
    CTaskSimpleCarAlign(CVehicle *pTargetVehicle, const CVector &vTargetDoorPos, const int iTargetDoor,
                        CTaskUtilityLineUpPedWithCar *pUtility);
    virtual ~CTaskSimpleCarAlign();  // vtable 0
    virtual CTask *Clone() const  // vtable 2
    {
        return new CTaskSimpleCarAlign(m_pTargetVehicle, m_vTargetDoorPos, m_iTargetDoor, m_pUtility);
    }
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_CAR_ALIGN; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual bool ProcessPed(CPed *pPed);  // vtable 9
    virtual bool SetPedPosition(CPed *pPed);  // vtable 10
    static void FinishAnimCarAlignCB(CAnimBlendAssociation *pAnim, void *pData);
private:
    void SetUpAnim(const CPed *);
    void StartAnim(const CPed *pPed);
    void FixHeading(CPed *pPed);
};

class CTaskSimpleCarOpenDoorFromOutside : public CTaskSimple
{
    bool m_bIsFinished;
    CAnimBlendAssociation *m_pAnim;
    CVehicle *m_pTargetVehicle;
    int m_iTargetDoor;
    bool m_bQuitAfterOpeningDoor;
    bool m_bHasSetCanPlayerExitCarFlag;
    CTaskUtilityLineUpPedWithCar *m_pUtility;
    float m_fDoorStartRatio;
public:
    CTaskSimpleCarOpenDoorFromOutside(CVehicle *pTargetVehicle, const int iTargetDoor,
                                      CTaskUtilityLineUpPedWithCar *pUtility, const bool bQuitAfterOpeningDoor);
    virtual ~CTaskSimpleCarOpenDoorFromOutside();  // vtable 0
    virtual CTask *Clone() const  // vtable 2
    {
        return new CTaskSimpleCarOpenDoorFromOutside(m_pTargetVehicle, m_iTargetDoor, m_pUtility,
                                                     m_bQuitAfterOpeningDoor);
    }
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_CAR_OPEN_DOOR_FROM_OUTSIDE; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual bool ProcessPed(CPed *pPed);  // vtable 9
    virtual bool SetPedPosition(CPed *pPed);  // vtable 10
    static void FinishAnimCarOpenDoorFromOutsideCB(CAnimBlendAssociation *pAnim, void *pData);
private:
    void ComputeAnimID(int &animGroup, int &animID) const;
    void StartAnim(const CPed *pPed);
};

class CTaskSimpleCarOpenLockedDoorFromOutside : public CTaskSimple
{
    bool m_bIsFinished;
    CAnimBlendAssociation *m_pAnim;
    CVehicle *m_pTargetVehicle;
    int m_iTargetDoor;
    CTaskUtilityLineUpPedWithCar *m_pUtility;
public:
    CTaskSimpleCarOpenLockedDoorFromOutside(CVehicle *pTargetVehicle, const int iTargetDoor,
                                            CTaskUtilityLineUpPedWithCar *pUtility);
    virtual ~CTaskSimpleCarOpenLockedDoorFromOutside();  // vtable 0
    virtual CTask *Clone() const  // vtable 2
    {
        return new CTaskSimpleCarOpenLockedDoorFromOutside(m_pTargetVehicle, m_iTargetDoor, m_pUtility);
    }
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_CAR_OPEN_LOCKED_DOOR_FROM_OUTSIDE; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual bool ProcessPed(CPed *pPed);  // vtable 9
    virtual bool SetPedPosition(CPed *pPed);  // vtable 10
    static void FinishAnimCarOpenLockedDoorFromOutsideCB(CAnimBlendAssociation *pAnim, void *pData);
private:
    void StartAnim(const CPed *pPed);
};

class CTaskSimplePickUpBike : public CTaskSimple
{
    bool m_bIsFinished;
    CAnimBlendAssociation *m_pAnim;
    CVehicle *m_pTargetVehicle;
    int m_iTargetDoor;
    CTaskUtilityLineUpPedWithCar *m_pUtility;
public:
    CTaskSimplePickUpBike(CVehicle *pTargetVehicle, const int iTargetDoor, CTaskUtilityLineUpPedWithCar *pUtility);
    virtual ~CTaskSimplePickUpBike();  // vtable 0
    virtual CTask *Clone() const { return new CTaskSimplePickUpBike(m_pTargetVehicle, m_iTargetDoor, m_pUtility); }
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_BIKE_PICK_UP; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual bool ProcessPed(CPed *pPed);  // vtable 9
    virtual bool SetPedPosition(CPed *pPed);  // vtable 10
    static void FinishAnimPickUpBikeCB(CAnimBlendAssociation *pAnim, void *pData);
private:
    void StartAnim(const CPed *pPed);
};

class CTaskSimpleCarCloseDoorFromInside : public CTaskSimple
{
    bool m_bIsFinished;
    CAnimBlendAssociation *m_pAnim;
    CVehicle *m_pTargetVehicle;
    int m_iTargetDoor;
    CTaskUtilityLineUpPedWithCar *m_pUtility;
public:
    CTaskSimpleCarCloseDoorFromInside(CVehicle *pTargetVehicle, const int iTargetDoor,
                                      CTaskUtilityLineUpPedWithCar *pUtility);
    virtual ~CTaskSimpleCarCloseDoorFromInside();  // vtable 0
    virtual CTask *Clone() const  // vtable 2
    {
        return new CTaskSimpleCarCloseDoorFromInside(m_pTargetVehicle, m_iTargetDoor, m_pUtility);
    }
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_CAR_CLOSE_DOOR_FROM_INSIDE; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual bool ProcessPed(CPed *pPed);  // vtable 9
    virtual bool SetPedPosition(CPed *pPed);  // vtable 10
    static void FinishAnimCarCloseDoorFromInsideCB(CAnimBlendAssociation *pAnim, void *pData);
private:
    void ComputeAnimID(int &animGroupId, int &animId) const;
    void StartAnim(const CPed *pPed);
};

class CTaskSimpleCarCloseDoorFromOutside : public CTaskSimple
{
    bool m_bIsFinished;
    CAnimBlendAssociation *m_pAnim;
    CVehicle *m_pTargetVehicle;
    int m_iTargetDoor;
    CTaskUtilityLineUpPedWithCar *m_pUtility;
public:
    CTaskSimpleCarCloseDoorFromOutside(CVehicle *pTargetVehicle, const int iTargetDoor,
                                       CTaskUtilityLineUpPedWithCar *pUtility);
    virtual ~CTaskSimpleCarCloseDoorFromOutside();  // vtable 0
    virtual CTask *Clone() const  // vtable 2
    {
        return new CTaskSimpleCarCloseDoorFromOutside(m_pTargetVehicle, m_iTargetDoor, m_pUtility);
    }
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_CAR_CLOSE_DOOR_FROM_OUTSIDE; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual bool ProcessPed(CPed *pPed);  // vtable 9
    virtual bool SetPedPosition(CPed *pPed);  // vtable 10
    static void FinishAnimCarCloseDoorFromOutsideCB(CAnimBlendAssociation *pAnim, void *pData);
private:
    void StartAnim(const CPed *pPed);
    void ComputeAnimID(int &animGroupId, int &animId);
};

class CTaskSimpleCarGetIn : public CTaskSimple
{
    bool m_bIsFinished;
    CAnimBlendAssociation *m_pAnim;
    CAnimBlendAssocationCallback m_cb;
    CTask *m_pCallbackTask;
    CVehicle *m_pTargetVehicle;
    int m_iTargetDoor;
    CTaskUtilityLineUpPedWithCar *m_pUtility;
public:
    CTaskSimpleCarGetIn(CVehicle *pTargetVehicle, const int iTargetDoor, CTaskUtilityLineUpPedWithCar *pUtility);
    virtual ~CTaskSimpleCarGetIn();  // vtable 0
    virtual CTask *Clone() const { return new CTaskSimpleCarGetIn(m_pTargetVehicle, m_iTargetDoor, m_pUtility); }
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_CAR_GET_IN; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual bool ProcessPed(CPed *pPed);  // vtable 9
    virtual bool SetPedPosition(CPed *pPed);  // vtable 10
    CVehicle *GetTargetVehicle();
    float GetPositionInAnim();
    static void FinishAnimCarGetInCB(CAnimBlendAssociation *pAnim, void *pData);
private:
    void StartAnim(const CPed *pPed);
};

class CTaskSimpleCarShuffle : public CTaskSimple
{
    bool m_bIsFinished;
    CAnimBlendAssociation *m_pAnim;
    CVehicle *m_pTargetVehicle;
    int m_iTargetDoor;
    CTaskUtilityLineUpPedWithCar *m_pUtility;
public:
    CTaskSimpleCarShuffle(CVehicle *pTargetVehicle, const int iTargetDoor, CTaskUtilityLineUpPedWithCar *pUtility);
    virtual ~CTaskSimpleCarShuffle();  // vtable 0
    virtual CTask *Clone() const { return new CTaskSimpleCarShuffle(m_pTargetVehicle, m_iTargetDoor, m_pUtility); }
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_CAR_SHUFFLE; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual bool ProcessPed(CPed *pPed);  // vtable 9
    virtual bool SetPedPosition(CPed *pPed);  // vtable 10
    static void FinishAnimCarShuffleCB(CAnimBlendAssociation *pAnim, void *pData);
private:
    void StartAnim(const CPed *pPed);
};

class CTaskSimpleCarWaitToSlowDown : public CTaskSimple
{
    CVehicle *m_pTargetVehicle;
    int m_iTargetDoor;
    int m_iSlowType;
public:
    CTaskSimpleCarWaitToSlowDown(CVehicle *pTargetVehicle, const int iSlowType);
    // m_iSlowType's values (the DWARF's anonymous enum, TaskCarAccessories.h:513)
    enum
    {
        SLOW_ENOUGH_TO_STEP_OR_JUMP,
        SLOW_ENOUGH_TO_STEP,
        DONT_WAIT,
    };
    virtual ~CTaskSimpleCarWaitToSlowDown();  // vtable 0
    virtual CTask *Clone() const { return new CTaskSimpleCarWaitToSlowDown(m_pTargetVehicle, m_iSlowType); }
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_CAR_WAIT_TO_SLOW_DOWN; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual bool SetPedPosition(CPed *pPed);  // vtable 10
    virtual bool ProcessPed(CPed *pPed);  // vtable 9
};

class CTaskSimpleCarWaitForDoorNotToBeInUse : public CTaskSimple
{
    // not in the DWARF (friends never are): ComputeTarget reads m_iTargetDoor without an inline getter
    friend class CTaskSimpleCarGoToPointNearDoorUntilDoorNotInUse;

    CVehicle *m_pTargetVehicle;
    int m_iTargetDoor;
    int m_iTargetDoorOpposite;
public:
    CTaskSimpleCarWaitForDoorNotToBeInUse(CVehicle *pTargetVehicle, const int iTargetDoor,
                                          const int iTargetDoorOpposite);
    virtual ~CTaskSimpleCarWaitForDoorNotToBeInUse();  // vtable 0
    virtual CTask *Clone() const  // vtable 2
    {
        return new CTaskSimpleCarWaitForDoorNotToBeInUse(m_pTargetVehicle, m_iTargetDoor, m_iTargetDoorOpposite);
    }
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_CAR_WAIT_FOR_DOOR_NOT_TO_BE_IN_USE; }
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent) { return true; }  // vtable 7
    virtual bool SetPedPosition(CPed *pPed);  // vtable 10
    virtual bool ProcessPed(CPed *pPed);  // vtable 9
    static void CheckDoorsFreeOfPeds(const CVehicle &vehicle, const int iTargetDoor, bool &bQuit, bool &bWait);
    static bool IsValidTargetDoor(const int iTargetDoor);
    CVehicle *GetTargetVehicle() const { return m_pTargetVehicle; }
    int GetTargetDoor() const;
};

class CTaskSimpleCarGoToPointNearDoorUntilDoorNotInUse : public CTaskSimple
{
    CTaskSimpleGoToPoint *m_pTaskGoToPoint;
    CTaskSimpleCarWaitForDoorNotToBeInUse *m_pTaskWaitForDoor;
public:
    CTaskSimpleCarGoToPointNearDoorUntilDoorNotInUse(CVehicle *pTargetVehicle, const int iTargetDoor,
                                                     const CVector &vTarget, const int iMoveState);
    virtual ~CTaskSimpleCarGoToPointNearDoorUntilDoorNotInUse();  // vtable 0
    virtual CTask *Clone() const;  // vtable 2
    virtual int GetTaskType() const  // vtable 5
    {
        return CTaskTypes::TASK_SIMPLE_GO_TO_POINT_NEAR_CAR_DOOR_UNTIL_DOOR_NOT_IN_USE;
    }
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent) { return true; }  // vtable 7
    virtual bool ProcessPed(CPed *pPed);  // vtable 9
private:
    void ComputeTarget(CVector &vTarget) const;
};

class CTaskSimpleCarSetPedInAsPassenger : public CTaskSimple
{
    bool m_bIsFinished;
    CAnimBlendAssociation *m_pAnim;
    CVehicle *m_pTargetVehicle;
    int m_iTargetDoor;
    CTaskUtilityLineUpPedWithCar *m_pUtility;
    bool m_bWarpingInToCar;
    uint8 m_nDoorFlagsToClear;
    uint8 m_nNumGettingInToClear;
public:
    // the DWARF has the constructor private; CCarEnterExit::SetPedInCarDirect constructs one
    CTaskSimpleCarSetPedInAsPassenger(CVehicle *pTargetVehicle, const int iTargetDoor,
                                      CTaskUtilityLineUpPedWithCar *pUtility);
    virtual ~CTaskSimpleCarSetPedInAsPassenger();  // vtable 0
    virtual CTask *Clone() const  // vtable 2
    {
        CTaskSimpleCarSetPedInAsPassenger *p =
            new CTaskSimpleCarSetPedInAsPassenger(m_pTargetVehicle, m_iTargetDoor, m_pUtility);
        p->m_bWarpingInToCar = m_bWarpingInToCar;
        p->m_nDoorFlagsToClear = m_nDoorFlagsToClear;
        p->m_nNumGettingInToClear = m_nNumGettingInToClear;
        return p;
    }
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_CAR_SET_PED_IN_AS_PASSENGER; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent) { return false; }  // vtable 7
    virtual bool ProcessPed(CPed *pPed);  // vtable 9
    void SetIsWarpingPedIntoCar() { m_bWarpingInToCar = true; }
    void SetDoorFlagsToClear(const uint8);
    void SetNumGettingInToClear(const uint8);
private:
    void StartAnim(const CPed *);
};

class CTaskSimpleCarSetPedInAsDriver : public CTaskSimple
{
    bool m_bIsFinished;
    CAnimBlendAssociation *m_pAnim;
    CVehicle *m_pTargetVehicle;
    CTaskUtilityLineUpPedWithCar *m_pUtility;
    bool m_bWarpingInToCar;
    uint8 m_nDoorFlagsToClear;
    uint8 m_nNumGettingInToClear;
public:
    // the DWARF has the constructor private; CCarEnterExit::SetPedInCarDirect constructs one
    CTaskSimpleCarSetPedInAsDriver(CVehicle *pTargetVehicle, CTaskUtilityLineUpPedWithCar *pUtility);
    virtual ~CTaskSimpleCarSetPedInAsDriver();  // vtable 0
    virtual CTask *Clone() const  // vtable 2
    {
        CTaskSimpleCarSetPedInAsDriver *p = new CTaskSimpleCarSetPedInAsDriver(m_pTargetVehicle, m_pUtility);
        p->m_bWarpingInToCar = m_bWarpingInToCar;
        p->m_nDoorFlagsToClear = m_nDoorFlagsToClear;
        p->m_nNumGettingInToClear = m_nNumGettingInToClear;
        return p;
    }
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_CAR_SET_PED_IN_AS_DRIVER; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent) { return false; }  // vtable 7
    void SetIsWarpingPedIntoCar() { m_bWarpingInToCar = true; }
    void SetDoorFlagsToClear(const uint8);
    void SetNumGettingInToClear(const uint8);
    virtual bool ProcessPed(CPed *pPed);  // vtable 9
private:
    void StartAnim(const CPed *);
};

class CTaskSimpleCarGetOut : public CTaskSimple
{
    bool m_bIsFinished;
    bool m_bHasDoorToOpen;
    CAnimBlendAssociation *m_pAnim;
    bool m_bIsUpsideDown;
    CVehicle *m_pTargetVehicle;
    int m_iTargetDoor;
    CTaskUtilityLineUpPedWithCar *m_pUtility;
public:
    CTaskSimpleCarGetOut(CVehicle *pTargetVehicle, const int iTargetDoor, CTaskUtilityLineUpPedWithCar *pUtility);
    virtual ~CTaskSimpleCarGetOut();  // vtable 0
    virtual CTask *Clone() const { return new CTaskSimpleCarGetOut(m_pTargetVehicle, m_iTargetDoor, m_pUtility); }
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_CAR_GET_OUT; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual bool ProcessPed(CPed *pPed);  // vtable 9
    virtual bool SetPedPosition(CPed *pPed);  // vtable 10
    static void FinishAnimCarGetOutCB(CAnimBlendAssociation *pAnim, void *pData);
private:
    void StartAnim(const CPed *pPed);
    void ComputeAnimID(int &animGroupId, int &animId);
};

class CTaskSimpleCarJumpOut : public CTaskSimple
{
    bool m_bIsFinished;
    CAnimBlendAssociation *m_pAnim;
    CVehicle *m_pTargetVehicle;
    float m_fStartCarSpeed;
    int m_iTargetDoor;
    uint8 m_nDoorFlagsToClear;
    uint8 m_nNumGettingInToClear;
    CTaskUtilityLineUpPedWithCar *m_pUtility;
public:
    CTaskSimpleCarJumpOut(CVehicle *pTargetVehicle, const int iTargetDoor, CTaskUtilityLineUpPedWithCar *pUtility);
    virtual ~CTaskSimpleCarJumpOut();  // vtable 0
    virtual CTask *Clone() const { return new CTaskSimpleCarJumpOut(m_pTargetVehicle, m_iTargetDoor, m_pUtility); }
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_CAR_JUMP_OUT; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual bool ProcessPed(CPed *pPed);  // vtable 9
    virtual bool SetPedPosition(CPed *pPed);  // vtable 10
    void SetDoorFlagsToClear(const uint8);
    void SetNumGettingInToClear(const uint8);
    static void FinishAnimCarJumpOutCB(CAnimBlendAssociation *pAnim, void *pData);
private:
    void StartAnim(const CPed *pPed);
    void ComputeAnimID(int &animGroupId, int &animId);
};

class CTaskSimpleCarForcePedOut : public CTaskSimple
{
    CVehicle *m_pTargetVehicle;
    int m_iTargetDoor;
public:
    CTaskSimpleCarForcePedOut(CVehicle *pTargetVehicle, const int iTargetDoor);
    virtual ~CTaskSimpleCarForcePedOut();  // vtable 0
    virtual CTask *Clone() const { return new CTaskSimpleCarForcePedOut(m_pTargetVehicle, m_iTargetDoor); }
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_CAR_FORCE_PED_OUT; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent) { return false; }  // vtable 7
    virtual bool ProcessPed(CPed *pPed);  // vtable 9
};

class CTaskSimpleCarSetPedOut : public CTaskSimple
{
    CVehicle *m_pTargetVehicle;
    int m_iTargetDoor;
    bool m_bSwitchOffEngine;
    bool m_bWarpingOutOfCar;
    bool m_bFallingOutOfCar;
    bool m_bKnockedOffBike;
    uint8 m_nDoorFlagsToClear;
    uint8 m_nNumGettingInToClear;
public:
    virtual ~CTaskSimpleCarSetPedOut();  // vtable 0
    virtual CTask *Clone() const  // vtable 2
    {
        CTaskSimpleCarSetPedOut *p = new CTaskSimpleCarSetPedOut(m_pTargetVehicle, m_iTargetDoor, m_bSwitchOffEngine);
        p->m_bWarpingOutOfCar = m_bWarpingOutOfCar;
        p->m_bFallingOutOfCar = m_bFallingOutOfCar;
        p->m_bKnockedOffBike = m_bKnockedOffBike;
        p->m_nDoorFlagsToClear = m_nDoorFlagsToClear;
        p->m_nNumGettingInToClear = m_nNumGettingInToClear;
        return p;
    }
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_CAR_SET_PED_OUT; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent) { return false; }  // vtable 7
    virtual bool ProcessPed(CPed *pPed);  // vtable 9
    // the body is from its inlined copy (CPedGroup::Teleport)
    void SetIsWarpingPedOutOfCar() { m_bWarpingOutOfCar = true; }
    void SetIsFallingOutOfCar() { m_bFallingOutOfCar = true; }
    // the body is from its inlined copy (CEventKnockOffBike::SetPedOutCar)
    void SetKnockedOffBike()
    {
        m_bKnockedOffBike = true;
        m_bSwitchOffEngine = false;
    }
    void SetDoorFlagsToClear(const uint8 nDoorFlagsToClear) { m_nDoorFlagsToClear = nDoorFlagsToClear; }
    void SetNumGettingInToClear(const uint8 nNumGettingInToClear) { m_nNumGettingInToClear = nNumGettingInToClear; }
    CTaskSimpleCarSetPedOut(CVehicle *pTargetVehicle, const int iTargetDoor, const bool bSwitchOffEngine);
    static void PositionPedOutOfCollision(CPed *pPed, CVehicle *pVehicle, int nDoor);
};

class CTaskSimpleCarSlowDragPedOut : public CTaskSimple
{
    bool m_bIsFinished;
    CAnimBlendAssociation *m_pAnim;
    CVehicle *m_pTargetVehicle;
    int m_iTargetDoor;
    CTaskUtilityLineUpPedWithCar *m_pUtility;
    bool m_bQuitAfterDraggingPedOut;
public:
    CTaskSimpleCarSlowDragPedOut(CVehicle *pTargetVehicle, const int iTargetDoor,
                                 CTaskUtilityLineUpPedWithCar *pUtility, const bool bQuitAfterDraggingPedOut);
    virtual ~CTaskSimpleCarSlowDragPedOut();  // vtable 0
    virtual CTask *Clone() const  // vtable 2
    {
        return new CTaskSimpleCarSlowDragPedOut(m_pTargetVehicle, m_iTargetDoor, m_pUtility,
                                                m_bQuitAfterDraggingPedOut);
    }
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_CAR_SLOW_DRAG_PED_OUT; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual bool ProcessPed(CPed *pPed);  // vtable 9
    virtual bool SetPedPosition(CPed *pPed);  // vtable 10
    static void FinishAnimCarSlowDragPedOutCB(CAnimBlendAssociation *pAnim, void *pData);
private:
    void ComputeAnimID(int &animGroup, int &animID) const;
    void StartAnim(const CPed *pPed);
};

class CTaskSimpleCarSlowBeDraggedOut : public CTaskSimple
{
    bool m_bIsFinished;
    CAnimBlendAssociation *m_pAnim;
    CVehicle *m_pTargetVehicle;
    int m_iTargetDoor;
    bool m_bDraggedBySelf;
    bool m_bFrontAnim;
    CTaskUtilityLineUpPedWithCar *m_pUtility;
public:
    CTaskSimpleCarSlowBeDraggedOut(CVehicle *pTargetVehicle, const int iTargetDoor,
                                   CTaskUtilityLineUpPedWithCar *pUtility, const bool bDraggedBySelf);
    virtual ~CTaskSimpleCarSlowBeDraggedOut();  // vtable 0
    virtual CTask *Clone() const  // vtable 2
    {
        return new CTaskSimpleCarSlowBeDraggedOut(m_pTargetVehicle, m_iTargetDoor, m_pUtility, false);
    }
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_CAR_SLOW_BE_DRAGGED_OUT; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual bool ProcessPed(CPed *pPed);  // vtable 9
    virtual bool SetPedPosition(CPed *pPed);  // vtable 10
    static void FinishAnimCarSlowBeDraggedOutCB(CAnimBlendAssociation *pAnim, void *pData);
    static void DeleteAnimCarSlowBeDraggedOutCB(CAnimBlendAssociation *, void *);
private:
    void ComputeAnimID(int &animGroup, int &animID) const;
    void StartAnim(const CPed *pPed);
};

class CTaskSimpleCarSetPedSlowDraggedOut : public CTaskSimple
{
    CVehicle *m_pTargetVehicle;
    int m_iTargetDoor;
public:
    CTaskSimpleCarSetPedSlowDraggedOut(CVehicle *pTargetVehicle, const int iTargetDoor);
    virtual ~CTaskSimpleCarSetPedSlowDraggedOut();  // vtable 0
    virtual CTask *Clone() const { return new CTaskSimpleCarSetPedSlowDraggedOut(m_pTargetVehicle, m_iTargetDoor); }
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_CAR_SET_PED_SLOW_DRAGGED_OUT; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent) { return false; }  // vtable 7
    virtual bool ProcessPed(CPed *pPed);  // vtable 9
};

class CTaskComplexCarSlowBeDraggedOut : public CTaskComplex
{
    CVehicle *m_pTargetVehicle;
    int m_iTargetDoor;
    bool m_bDraggedBySelf;
    CTaskUtilityLineUpPedWithCar *m_pTaskUtilityLineUpPedWithCar;
public:
    CTaskComplexCarSlowBeDraggedOut(CVehicle *pTargetVehicle, const int iTargetDoor, const bool bDraggedBySelf);
    virtual ~CTaskComplexCarSlowBeDraggedOut();  // vtable 0
    virtual CTask *Clone() const  // vtable 2
    {
        return new CTaskComplexCarSlowBeDraggedOut(m_pTargetVehicle, m_iTargetDoor, m_bDraggedBySelf);
    }
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_CAR_SLOW_BE_DRAGGED_OUT; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
private:
    CTask *CreateSubTask(const int iSubTaskType);
    uint32 ComputeVehicleGetOutFlag();
    void CreateTaskUtilityLineUpPedWithCar(CPed *pPed);
    void PrepareVehicleForPedExit(CPed *pPed);
    void PreparePedForVehicleExit(CPed *pPed);
};

class CTaskComplexCarSlowBeDraggedOutAndStandUp : public CTaskComplex
{
    CVehicle *m_pTargetVehicle;
    int m_iTargetDoor;
public:
    CTaskComplexCarSlowBeDraggedOutAndStandUp(CVehicle *pTargetVehicle, const int iTargetDoor);
    virtual ~CTaskComplexCarSlowBeDraggedOutAndStandUp();  // vtable 0
    virtual CTask *Clone() const  // vtable 2
    {
        return new CTaskComplexCarSlowBeDraggedOutAndStandUp(m_pTargetVehicle, m_iTargetDoor);
    }
    virtual int GetTaskType() const  // vtable 5
    {
        return CTaskTypes::TASK_COMPLEX_CAR_SLOW_BE_DRAGGED_OUT_AND_STAND_UP;
    }
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
private:
    CTask *CreateSubTask(const int iSubTaskType, CPed *pPed);
};

class CTaskSimpleBikeJacked : public CTaskSimple
{
    bool m_bIsFinished;
    CAnimBlendAssociation *m_pAnim;
    AnimationId m_nFinishAnim;
    CVehicle *m_pTargetVehicle;
    int m_iTargetDoor;
    int m_iDownTime;
    CPed *m_pDraggingPed;
    bool m_bWasDriver;
    CTaskUtilityLineUpPedWithCar *m_pUtility;
public:
    CTaskSimpleBikeJacked(CVehicle *pTargetVehicle, const int iTargetDoor, const int iDownTime, CPed *pDraggingPed,
                          const bool bWasDriver);
    virtual ~CTaskSimpleBikeJacked();  // vtable 0
    virtual CTask *Clone() const  // vtable 2
    {
        return new CTaskSimpleBikeJacked(m_pTargetVehicle, m_iTargetDoor, m_iDownTime, m_pDraggingPed, m_bWasDriver);
    }
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_BIKE_JACKED; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual bool ProcessPed(CPed *pPed);  // vtable 9
    virtual bool SetPedPosition(CPed *pPed);  // vtable 10
    static void FinishAnimBikeHitCB(CAnimBlendAssociation *pAnim, void *pData);
};

class CTaskSimpleCarFallOut : public CTaskSimple
{
    bool m_bIsFinished;
    CAnimBlendAssociation *m_pAnim;
    CVehicle *m_pTargetVehicle;
    int m_iTargetDoor;
    CTaskUtilityLineUpPedWithCar *m_pUtility;
public:
    CTaskSimpleCarFallOut(CVehicle *pTargetVehicle, const int iTargetDoor, CTaskUtilityLineUpPedWithCar *pUtility);
    virtual ~CTaskSimpleCarFallOut();  // vtable 0
    virtual CTask *Clone() const { return new CTaskSimpleCarFallOut(m_pTargetVehicle, m_iTargetDoor, m_pUtility); }
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_CAR_FALL_OUT; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual bool ProcessPed(CPed *pPed);  // vtable 9
    virtual bool SetPedPosition(CPed *pPed);  // vtable 10
    static void FinishAnimFallOutCB(CAnimBlendAssociation *pAnim, void *pData);
private:
    void ComputeAnimID(int &animGroup, int &animID) const;
    void StartAnim(const CPed *pPed);
};

class CTaskSimpleSetPedAsAutoDriver : public CTaskSimple
{
    CVehicle *m_pTargetVehicle;
public:
    CTaskSimpleSetPedAsAutoDriver(CVehicle *pTargetVehicle);
    virtual ~CTaskSimpleSetPedAsAutoDriver();  // vtable 0
    virtual CTask *Clone() const { return new CTaskSimpleSetPedAsAutoDriver(m_pTargetVehicle); }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_SET_PED_AS_AUTO_DRIVER; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent) { return false; }  // vtable 7
    virtual bool ProcessPed(CPed *pPed);  // vtable 9
};

class CTaskComplexGoToBoatSteeringWheel : public CTaskComplex
{
    CVector m_vTargetPos;
    CVehicle *m_pTargetVehicle;
    bool m_bAchievedPoint;
    int m_iStartTime;
public:
    CTaskComplexGoToBoatSteeringWheel(CVehicle *pTargetVehicle);
    virtual ~CTaskComplexGoToBoatSteeringWheel();  // vtable 0
    virtual CTask *Clone() const { return new CTaskComplexGoToBoatSteeringWheel(m_pTargetVehicle); }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_GO_TO_BOAT_STEERING_WHEEL; }  // vtable 5
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
    bool GetAchievedSteeringWheel() const { return m_bAchievedPoint; }
private:
    CTask *CreateSubTask(const int iSubTaskType);
    void ComputeTargetPos();
};

class CTaskComplexGetOnBoatSeat : public CTaskComplex
{
    CVehicle *m_pTargetVehicle;
public:
    CTaskComplexGetOnBoatSeat(CVehicle *pTargetVehicle);
    virtual ~CTaskComplexGetOnBoatSeat();  // vtable 0
    virtual CTask *Clone() const { return new CTaskComplexGetOnBoatSeat(m_pTargetVehicle); }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_GET_ON_BOAT_SEAT; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
};

class CTaskSimpleCreateCarAndGetIn : public CTaskSimple
{
    CVector m_vPedPos;
    int m_iDesiredCarModel;
    CVehicle *m_pVehicle;
    CVector m_vPos;
    CTaskTimer m_timer;
public:
    CTaskSimpleCreateCarAndGetIn(const CVector &vPedPos, const int iDesiredCarModel);
    virtual ~CTaskSimpleCreateCarAndGetIn();  // vtable 0
    virtual CTask *Clone() const { return new CTaskSimpleCreateCarAndGetIn(m_vPedPos, m_iDesiredCarModel); }
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_CREATE_CAR_AND_GET_IN; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent) { return true; }  // vtable 7
    virtual bool ProcessPed(CPed *pPed);  // vtable 9
};

class CTaskSimpleWaitUntilPedIsOutCar : public CTaskSimple
{
    CPed *m_pTargetPed;
    bool m_bFirstTime;
    CVector m_vDir;
public:
    CTaskSimpleWaitUntilPedIsOutCar(CPed *pTargetPed, const CVector &vDir);
    virtual ~CTaskSimpleWaitUntilPedIsOutCar();  // vtable 0
    virtual CTask *Clone() const { return new CTaskSimpleWaitUntilPedIsOutCar(m_pTargetPed, m_vDir); }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_WAIT_UNTIL_PED_OUT_CAR; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent) { return true; }  // vtable 7
    virtual bool ProcessPed(CPed *pPed);  // vtable 9
};

class CTaskSimpleWaitUntilPedIsInCar : public CTaskSimple
{
    CPed *m_pTargetPed;
    bool m_bIsWalkingToDoor;
public:
    CTaskSimpleWaitUntilPedIsInCar(CPed *pTargetPed);
    virtual ~CTaskSimpleWaitUntilPedIsInCar();  // vtable 0
    virtual CTask *Clone() const { return new CTaskSimpleWaitUntilPedIsInCar(m_pTargetPed); }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_WAIT_UNTIL_PED_IN_CAR; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent) { return true; }  // vtable 7
    virtual bool ProcessPed(CPed *pPed);  // vtable 9
private:
    CTask *CreateSubTask(const int) const;
};
