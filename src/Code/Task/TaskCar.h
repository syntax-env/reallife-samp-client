#pragma once

#include "../Animation/AnimManagerData.h"
#include "../Control/Route.h"
#include "../Control/autopilot.h"
#include "../Core/Endianness.h"
#include "../Core/Entity.h"
#include "../Core/dma.h"
#include "../Maths/Vector.h"
#include "../SaveLoad/GenericGameStorage.h"
#include "Task.h"
#include "TaskTimer.h"
#include "TaskTypes.h"

class CAnimBlendAssociation;
class CEntity;
class CEvent;
class CObject;
class CPed;
class CPointRoute;
class CTask;
class CTaskUtilityLineUpPedWithCar;
class CVector;
class CVehicle;

// savegame_overlay.cpp
void ClassSerializeError(int expected, int actual);
int GettPoolPedRef(CPed *ped);
int GettPoolVehicleRef(CVehicle *vehicle);
int GettPoolObjRef(CObject *object);
CPed *GetPoolPed(int slot);
CVehicle *GetPoolVehicle(int slot);
CObject *GetPoolObj(int slot);

class CTaskComplexEnterCar : public CTaskComplex
{
protected:
    CVehicle *m_pTargetVehicle;
    uint8 m_bAsDriver : 1;
    uint8 m_bQuitAfterOpeningDoor : 1;
    uint8 m_bQuitAfterDraggingPedOut : 1;
    uint8 m_bCarryOnAfterFallingOff : 1;
    int m_iTargetDoor;
    int m_iTargetDoorOppositeToFlag;
    int m_iTargetSeat;
    int m_iDraggedPedDownTime;
    int m_iMoveState;
    uint8 m_nNumGettingInSet;
    uint8 m_nCamMovementChoice;
private:
    CVector m_vTargetDoorPos;
    CTaskUtilityLineUpPedWithCar *m_pTaskUtilityLineUpPedWithCar;
    bool m_bIsAborting;
    CPed *m_pDraggedPed;
    uint8 m_nDoorFlagsSet;
    float m_fCruiseSpeed;
    int m_iEnterCarStartTime;
public:
    CTaskComplexEnterCar(CVehicle *, const bool, const bool, const bool, const bool);
    virtual ~CTaskComplexEnterCar();  // vtable 0
    void SetMoveState(const int iMoveState) { m_iMoveState = iMoveState; }
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual CTask *CreateNextSubTask_AfterSimpleCarAlign(CPed *pPed);  // vtable 13
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
    CVehicle *GetTargetVehicle() const { return m_pTargetVehicle; }
    CVector GetTargetPos();
    int GetTargetDoor() const;
    int GetEnterCarStartTime() const { return m_iEnterCarStartTime; }
    void GetCameraStickModifier(CPed *pPed, float fCamDist, float &fAlpha, float &fBeta, float &fStickAlpha,
                                float &fStickBeta);
    CVehicle *GetCameraAvoidVehicle();
protected:
    CTask *CreateSubTask(const int iSubTaskType, CPed *pPed);
private:
    int ComputeTargetDoorOppositeToFlag();
    void SetVehicleFlags(CPed *pPed);
    void PrepareVehicleForPedEnter(CPed *pPed);
    void PreparePedForVehicleEnter(CPed *pPed);
    void CreateTaskUtilityLineUpPedWithCar(CPed *pPed);
};

class CTaskComplexEnterCarAsDriver : public CTaskComplexEnterCar
{
public:
    CTaskComplexEnterCarAsDriver(CVehicle *);
    virtual ~CTaskComplexEnterCarAsDriver();  // vtable 0
    virtual CTask *Clone() const  // vtable 2
    {
        CTaskComplexEnterCarAsDriver *p = new CTaskComplexEnterCarAsDriver(m_pTargetVehicle);
        p->m_iMoveState = m_iMoveState;
        return p;
    }
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER; }  // vtable 5
    virtual void Serialize()  // vtable 8
    {
        {
            int taskType = GetTaskType();
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&taskType, 4);
        }
        if (GetTaskType() == CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER)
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
        }
        else
            ClassSerializeError(CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER, GetTaskType());
    }
    static CTask *CreateTask()
    {
        int cslot;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&cslot, 4);
        CVehicle *m_pTargetVehicle = GetPoolVehicle(cslot);
        CTask *task = new CTaskComplexEnterCarAsDriver(m_pTargetVehicle);
        return task;
    }
};

class CTaskComplexEnterCarAsPassenger : public CTaskComplexEnterCar
{
public:
    CTaskComplexEnterCarAsPassenger(CVehicle *, const int, const bool);
    virtual ~CTaskComplexEnterCarAsPassenger();  // vtable 0
    virtual CTask *Clone() const  // vtable 2
    {
        CTaskComplexEnterCarAsPassenger *p =
            new CTaskComplexEnterCarAsPassenger(m_pTargetVehicle, m_iTargetSeat, m_bCarryOnAfterFallingOff);
        p->m_iMoveState = m_iMoveState;
        return p;
    }
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER; }  // vtable 5
    virtual void Serialize()  // vtable 8
    {
        {
            int taskType = GetTaskType();
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&taskType, 4);
        }
        if (GetTaskType() == CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER)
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
            CGenericGameStorage::SaveDataToWorkBuffer(&m_iTargetSeat, 4);
            {
                uint8 fall = m_bCarryOnAfterFallingOff;
                if (UseDataFence)
                    AddDataFence();
                CGenericGameStorage::SaveDataToWorkBuffer(&fall, 1);
            }
        }
        else
            ClassSerializeError(CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER, GetTaskType());
    }
    static CTask *CreateTask()
    {
        int cslot;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&cslot, 4);
        CVehicle *m_pTargetVehicle = GetPoolVehicle(cslot);
        int m_iTargetSeat;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_iTargetSeat, 4);
        uint8 m_bCarryOnAfterFallingOff;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_bCarryOnAfterFallingOff, 1);
        CTask *task = new CTaskComplexEnterCarAsPassenger(m_pTargetVehicle, m_iTargetSeat, m_bCarryOnAfterFallingOff);
        return task;
    }
};

class CTaskComplexOpenDriverDoor : public CTaskComplexEnterCar
{
public:
    CTaskComplexOpenDriverDoor(CVehicle *);
    virtual ~CTaskComplexOpenDriverDoor();  // vtable 0
    virtual CTask *Clone() const  // vtable 2
    {
        CTaskComplexOpenDriverDoor *p = new CTaskComplexOpenDriverDoor(m_pTargetVehicle);
        p->m_iMoveState = m_iMoveState;
        return p;
    }
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_CAR_OPEN_DRIVER_DOOR; }  // vtable 5
    // unconfirmed: the code only shows the bit tested (bit 1 of the enter-car flags, m_bQuitAfterOpeningDoor)
    bool AchievedOpenDriverDoor() const { return m_bQuitAfterOpeningDoor; }
    virtual void Serialize()  // vtable 8
    {
        {
            int taskType = GetTaskType();
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&taskType, 4);
        }
        if (GetTaskType() == CTaskTypes::TASK_COMPLEX_CAR_OPEN_DRIVER_DOOR)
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
        }
        else
            ClassSerializeError(CTaskTypes::TASK_COMPLEX_CAR_OPEN_DRIVER_DOOR, GetTaskType());
    }
    static CTask *CreateTask()
    {
        int cslot;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&cslot, 4);
        CVehicle *m_pTargetVehicle = GetPoolVehicle(cslot);
        CTask *task = new CTaskComplexOpenDriverDoor(m_pTargetVehicle);
        return task;
    }
};

class CTaskComplexOpenPassengerDoor : public CTaskComplexEnterCar
{
public:
    CTaskComplexOpenPassengerDoor(CVehicle *, const int);
    virtual ~CTaskComplexOpenPassengerDoor();  // vtable 0
    virtual CTask *Clone() const  // vtable 2
    {
        CTaskComplexOpenPassengerDoor *p = new CTaskComplexOpenPassengerDoor(m_pTargetVehicle, m_iTargetSeat);
        p->m_iMoveState = m_iMoveState;
        return p;
    }
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_CAR_OPEN_PASSENGER_DOOR; }  // vtable 5
    bool AchievedOpenPassengerDoor() const { return m_bQuitAfterOpeningDoor; }
    virtual void Serialize()  // vtable 8
    {
        {
            int taskType = GetTaskType();
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&taskType, 4);
        }
        if (GetTaskType() == CTaskTypes::TASK_COMPLEX_CAR_OPEN_PASSENGER_DOOR)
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
            CGenericGameStorage::SaveDataToWorkBuffer(&m_iTargetSeat, 4);
        }
        else
            ClassSerializeError(CTaskTypes::TASK_COMPLEX_CAR_OPEN_PASSENGER_DOOR, GetTaskType());
    }
    static CTask *CreateTask()
    {
        int cslot;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&cslot, 4);
        CVehicle *m_pTargetVehicle = GetPoolVehicle(cslot);
        int m_iTargetSeat;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_iTargetSeat, 4);
        CTask *task = new CTaskComplexOpenPassengerDoor(m_pTargetVehicle, m_iTargetSeat);
        return task;
    }
};

class CTaskComplexDragPedFromCar : public CTaskComplexEnterCar
{
    CPed *m_pTargetPed;
public:
    CTaskComplexDragPedFromCar(CPed *, const int);
    virtual ~CTaskComplexDragPedFromCar();  // vtable 0
    virtual CTask *Clone() const
    {
        return new CTaskComplexDragPedFromCar(m_pTargetPed, m_iDraggedPedDownTime);
    }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_DRAG_PED_FROM_CAR; }  // vtable 5
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
    CPed *GetTargetPed();
    bool AchievedDragPedFromCar() const { return m_bQuitAfterDraggingPedOut; }
    virtual void Serialize()  // vtable 8
    {
        {
            int taskType = GetTaskType();
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&taskType, 4);
        }
        if (GetTaskType() == CTaskTypes::TASK_COMPLEX_DRAG_PED_FROM_CAR)
        {
            if (m_pTargetPed)
            {
                int slot = GettPoolPedRef(m_pTargetPed);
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
            CGenericGameStorage::SaveDataToWorkBuffer(&m_iDraggedPedDownTime, 4);
        }
        else
            ClassSerializeError(CTaskTypes::TASK_COMPLEX_DRAG_PED_FROM_CAR, GetTaskType());
    }
    static CTask *CreateTask()
    {
        CPed *m_pTargetPed;
        {
            int pslot;
            if (UseDataFence)
                ReadDataFence();
            CGenericGameStorage::LoadDataFromWorkBuffer(&pslot, 4);
            m_pTargetPed = GetPoolPed(pslot);
        }
        int m_iDraggedPedDownTime;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_iDraggedPedDownTime, 4);
        CTask *task = new CTaskComplexDragPedFromCar(m_pTargetPed, m_iDraggedPedDownTime);
        return task;
    }
};

class CTaskComplexEnterCarAsDriverTimed : public CTaskComplex
{
public:
    static const int ms_iTime;
private:
    CVehicle *m_pTargetVehicle;
    int m_iTime;
    int m_iMoveState;
    CTaskTimer m_timer;
public:
    CTaskComplexEnterCarAsDriverTimed(CVehicle *, const int);
    virtual ~CTaskComplexEnterCarAsDriverTimed();  // vtable 0
    void SetMoveState(const int iMoveState) { m_iMoveState = iMoveState; }
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual CTask *Clone() const  // vtable 2
    {
        CTaskComplexEnterCarAsDriverTimed *p = new CTaskComplexEnterCarAsDriverTimed(m_pTargetVehicle, m_iTime);
        p->m_iMoveState = m_iMoveState;
        return p;
    }
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER_TIMED; }  // vtable 5
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
    virtual void StopTimer(const CEvent *pEvent);  // vtable 6
    CVehicle *GetVehicle();
    virtual void Serialize()  // vtable 8
    {
        {
            int taskType = GetTaskType();
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&taskType, 4);
        }
        if (GetTaskType() != CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER_TIMED)
        {
            ClassSerializeError(CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER_TIMED, GetTaskType());
            return;
        }
        int slot = GettPoolVehicleRef(m_pTargetVehicle);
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
        CVehicle *veh = GetPoolVehicle(slot);
        CTask *task = new CTaskComplexEnterCarAsDriverTimed(veh, ms_iTime);
        return task;
    }
};

class CTaskComplexEnterCarAsPassengerTimed : public CTaskComplex
{
public:
    static const int ms_iTime;
private:
    CVehicle *m_pTargetVehicle;
    int m_iTime;
    int m_iTargetSeat;
    bool m_bCarryOnAfterFallingOff;
    int m_iMoveState;
    CTaskTimer m_timer;
public:
    CTaskComplexEnterCarAsPassengerTimed(CVehicle *, const int, const int, const bool);
    virtual ~CTaskComplexEnterCarAsPassengerTimed();  // vtable 0
    void SetMoveState(const int iMoveState) { m_iMoveState = iMoveState; }
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual CTask *Clone() const  // vtable 2
    {
        CTaskComplexEnterCarAsPassengerTimed *p = new CTaskComplexEnterCarAsPassengerTimed(
            m_pTargetVehicle, m_iTargetSeat, m_iTime, m_bCarryOnAfterFallingOff);
        p->m_iMoveState = m_iMoveState;
        return p;
    }
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER_TIMED; }  // vtable 5
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
    virtual void StopTimer(const CEvent *pEvent);  // vtable 6
    CVehicle *GetTargetVehicle() const;
    virtual void Serialize()  // vtable 8
    {
        {
            int taskType = GetTaskType();
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&taskType, 4);
        }
        if (GetTaskType() == CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER_TIMED)
        {
            int slot = GettPoolVehicleRef(m_pTargetVehicle);
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&slot, 4);
        }
        else
            ClassSerializeError(CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER_TIMED, GetTaskType());
    }
    static CTask *CreateTask()
    {
        int slot;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&slot, 4);
        CVehicle *veh = GetPoolVehicle(slot);
        CTask *task = new CTaskComplexEnterCarAsPassengerTimed(veh, 0, ms_iTime, false);
        return task;
    }
};

class CTaskComplexEnterCarAsPassengerWait : public CTaskComplex
{
    CVehicle *m_pTargetVehicle;
    CPed *m_pWaitForPed;
    int m_iEnterCarFails;
    bool m_bForceFrontSeat;
    int m_iMoveState;
    bool m_bPlayedSample;
public:
    CTaskComplexEnterCarAsPassengerWait(CVehicle *, CPed *, const bool, const int);
    virtual ~CTaskComplexEnterCarAsPassengerWait();  // vtable 0
    virtual CTask *Clone() const  // vtable 2
    {
        return new CTaskComplexEnterCarAsPassengerWait(m_pTargetVehicle, m_pWaitForPed, m_bForceFrontSeat,
                                                       m_iMoveState);
    }
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER_WAIT; }  // vtable 5
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
    // the body is from its inlined copy (CGroupEventHandler::ComputeResponsLeaderQuitEnteringCar)
    CVehicle *GetTargetVehicle() const { return m_pTargetVehicle; }
    virtual void Serialize()  // vtable 8
    {
        {
            int taskType = GetTaskType();
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&taskType, 4);
        }
        if (GetTaskType() == CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER_WAIT)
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
            if (m_pWaitForPed)
            {
                int slot = GettPoolPedRef(m_pWaitForPed);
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
            CGenericGameStorage::SaveDataToWorkBuffer(&m_bForceFrontSeat, 1);
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_iMoveState, 4);
        }
        else
            ClassSerializeError(CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER_WAIT, GetTaskType());
    }
    static CTask *CreateTask()
    {
        int cslot;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&cslot, 4);
        CVehicle *m_pTargetVehicle = GetPoolVehicle(cslot);
        CPed *m_pWaitForPed;
        {
            int pslot;
            if (UseDataFence)
                ReadDataFence();
            CGenericGameStorage::LoadDataFromWorkBuffer(&pslot, 4);
            m_pWaitForPed = GetPoolPed(pslot);
        }
        bool m_bForceFrontSeat;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_bForceFrontSeat, 1);
        int m_iMoveState;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_iMoveState, 4);
        CTask *task =
            new CTaskComplexEnterCarAsPassengerWait(m_pTargetVehicle, m_pWaitForPed, m_bForceFrontSeat, m_iMoveState);
        return task;
    }
private:
    CTask *CreateSubTask(const int iSubTaskType, CPed *pPed) const;
};

class CTaskComplexLeaveCarAsPassengerWait : public CTaskComplex
{
    CVehicle *m_pTargetVehicle;
public:
    CTaskComplexLeaveCarAsPassengerWait(CVehicle *);
    virtual ~CTaskComplexLeaveCarAsPassengerWait();  // vtable 0
    virtual CTask *Clone() const { return new CTaskComplexLeaveCarAsPassengerWait(m_pTargetVehicle); }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_LEAVE_CAR_AS_PASSENGER_WAIT; }  // vtable 5
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
    CVehicle *GetTargetVehicle() const;
    virtual void Serialize()  // vtable 8
    {
        {
            int taskType = GetTaskType();
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&taskType, 4);
        }
        if (GetTaskType() == CTaskTypes::TASK_COMPLEX_LEAVE_CAR_AS_PASSENGER_WAIT)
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
        }
        else
            ClassSerializeError(CTaskTypes::TASK_COMPLEX_LEAVE_CAR_AS_PASSENGER_WAIT, GetTaskType());
    }
    static CTask *CreateTask()
    {
        int cslot;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&cslot, 4);
        CVehicle *m_pTargetVehicle = GetPoolVehicle(cslot);
        CTask *task = new CTaskComplexLeaveCarAsPassengerWait(m_pTargetVehicle);
        return task;
    }
private:
    CTask *CreateSubTask(const int iTaskType, CPed *pPed) const;
    CPed *GetNextPassengerToLeave() const;
    void SetPedInZerothPassengerSeat(CPed *pPed) const;
};

class CTaskComplexEnterBoatAsDriver : public CTaskComplex
{
    friend class CTaskComplexEnterCar;
    CVehicle *m_pTargetVehicle;
public:
    virtual ~CTaskComplexEnterBoatAsDriver();  // vtable 0
    virtual CTask *Clone() const { return new CTaskComplexEnterBoatAsDriver(m_pTargetVehicle); }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_ENTER_BOAT_AS_DRIVER; }  // vtable 5
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
    CVehicle *GetTargetVehicle() const { return m_pTargetVehicle; }
    virtual void Serialize()  // vtable 8
    {
        {
            int taskType = GetTaskType();
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&taskType, 4);
        }
        if (GetTaskType() == CTaskTypes::TASK_COMPLEX_ENTER_BOAT_AS_DRIVER)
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
        }
        else
            ClassSerializeError(CTaskTypes::TASK_COMPLEX_ENTER_BOAT_AS_DRIVER, GetTaskType());
    }
    static CTask *CreateTask()
    {
        int cslot;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&cslot, 4);
        CVehicle *m_pTargetVehicle = GetPoolVehicle(cslot);
        CTask *task = new CTaskComplexEnterBoatAsDriver(m_pTargetVehicle);
        return task;
    }
    CTaskComplexEnterBoatAsDriver(CVehicle *);
private:
    CTask *CreateSubTask(const int iSubTaskType) const;
};

class CTaskComplexStealCar : public CTaskComplex
{
public:
    static const int ms_iStealCarTime;
private:
    CVehicle *m_pTargetVehicle;
    CTaskTimer m_timer;
    CPed *m_pOriginalDriver;
public:
    CTaskComplexStealCar(CVehicle *);
    virtual ~CTaskComplexStealCar();  // vtable 0
    virtual CTask *Clone() const { return new CTaskComplexStealCar(m_pTargetVehicle); }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_STEAL_CAR; }  // vtable 5
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
    CVehicle *GetTargetVehicle() const { return m_pTargetVehicle; }
    virtual void Serialize()  // vtable 8
    {
        {
            int taskType = GetTaskType();
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&taskType, 4);
        }
        if (GetTaskType() == CTaskTypes::TASK_COMPLEX_STEAL_CAR)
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
        }
        else
            ClassSerializeError(CTaskTypes::TASK_COMPLEX_STEAL_CAR, GetTaskType());
    }
    static CTask *CreateTask()
    {
        int cslot;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&cslot, 4);
        CVehicle *m_pTargetVehicle = GetPoolVehicle(cslot);
        CTask *task = new CTaskComplexStealCar(m_pTargetVehicle);
        return task;
    }
private:
    CTask *CreateSubTask(const int iSubTaskType, CPed *pPed);
};

class CTaskComplexLeaveCar : public CTaskComplex
{
protected:
    CVehicle *m_pTargetVehicle;
    int m_iTargetDoor;
    int m_iDelayTime;
    bool m_bSensibleLeaveCar;
    bool m_bForceGetOut;
    bool m_bDie;
    CTaskUtilityLineUpPedWithCar *m_pTaskUtilityLineUpPedWithCar;
private:
    uint8 m_nDoorFlagsSet;
    uint8 m_nNumGettingInSet;
    AnimationId m_dieAnim;
    float m_fDieAnimBlendDelta;
    float m_fDieAnimSpeed;
    uint8 m_bIsInAir;
public:
    CTaskComplexLeaveCar(CVehicle *, const int, const int, const bool, const bool);
    virtual ~CTaskComplexLeaveCar();  // vtable 0
    virtual CTask *Clone() const
    {
        return new CTaskComplexLeaveCar(m_pTargetVehicle, m_iTargetDoor, m_iDelayTime, m_bSensibleLeaveCar,
                                        m_bForceGetOut);
    }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_LEAVE_CAR; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
    virtual void Serialize()  // vtable 8
    {
        {
            int taskType = GetTaskType();
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&taskType, 4);
        }
        if (GetTaskType() != CTaskTypes::TASK_COMPLEX_LEAVE_CAR)
        {
            ClassSerializeError(CTaskTypes::TASK_COMPLEX_LEAVE_CAR, GetTaskType());
            return;
        }
        int slot = GettPoolVehicleRef(m_pTargetVehicle);
        if (UseDataFence)
            AddDataFence();
        CGenericGameStorage::SaveDataToWorkBuffer(&slot, 4);
        if (UseDataFence)
            AddDataFence();
        CGenericGameStorage::SaveDataToWorkBuffer(&m_iTargetDoor, 4);
        if (UseDataFence)
            AddDataFence();
        CGenericGameStorage::SaveDataToWorkBuffer(&m_iDelayTime, 4);
        if (UseDataFence)
            AddDataFence();
        CGenericGameStorage::SaveDataToWorkBuffer(&m_bSensibleLeaveCar, 1);
        if (UseDataFence)
            AddDataFence();
        CGenericGameStorage::SaveDataToWorkBuffer(&m_bForceGetOut, 1);
    }
    static CTask *CreateTask()
    {
        int slot;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&slot, 4);
        CVehicle *veh = GetPoolVehicle(slot);
        int m_iTargetDoor;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_iTargetDoor, 4);
        int m_iDelayTime;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_iDelayTime, 4);
        bool m_bSensibleLeaveCar;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_bSensibleLeaveCar, 1);
        bool m_bForceGetOut;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_bForceGetOut, 1);
        CTask *task = new CTaskComplexLeaveCar(veh, m_iTargetDoor, m_iDelayTime, m_bSensibleLeaveCar, m_bForceGetOut);
        return task;
    }
protected:
    CTask *CreateSubTask(const int iSubTaskType, CPed *pPed);
    void ComputeTargetDoor(CPed *pPed);
    void CreateTaskUtilityLineUpPedWithCar(CPed *pPed);
    void PrepareVehicleForPedExit(CPed *pPed);
    void PreparePedForVehicleExit(CPed *pPed);
};

class CTaskComplexLeaveCarAndDie : public CTaskComplexLeaveCar
{
public:
    // inline: CTaskComplexDieInCar::CreateSubTask inlines it
    CTaskComplexLeaveCarAndDie(CVehicle *pTargetVehicle, const int iTargetDoor, const int iDelayTime)
        : CTaskComplexLeaveCar(pTargetVehicle, iTargetDoor, iDelayTime, false, true)
    {
        m_bDie = true;
    }
    virtual ~CTaskComplexLeaveCarAndDie() {}  // vtable 0
    virtual CTask *Clone() const
    {
        return new CTaskComplexLeaveCarAndDie(m_pTargetVehicle, m_iTargetDoor, m_iDelayTime);
    }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_LEAVE_CAR_AND_DIE; }  // vtable 5
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual void Serialize()  // vtable 8
    {
        {
            int taskType = GetTaskType();
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&taskType, 4);
        }
        if (GetTaskType() == CTaskTypes::TASK_COMPLEX_LEAVE_CAR_AND_DIE)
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
            CGenericGameStorage::SaveDataToWorkBuffer(&m_iTargetDoor, 4);
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_iDelayTime, 4);
        }
        else
            ClassSerializeError(CTaskTypes::TASK_COMPLEX_LEAVE_CAR_AND_DIE, GetTaskType());
    }
    static CTask *CreateTask()
    {
        int cslot;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&cslot, 4);
        CVehicle *m_pTargetVehicle = GetPoolVehicle(cslot);
        int m_iTargetDoor;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_iTargetDoor, 4);
        int m_iDelayTime;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_iDelayTime, 4);
        CTask *task = new CTaskComplexLeaveCarAndDie(m_pTargetVehicle, m_iTargetDoor, m_iDelayTime);
        return task;
    }
};

class CTaskComplexLeaveBoat : public CTaskComplex
{
    CVehicle *m_pTargetVehicle;
    int m_iDelayTime;
public:
    virtual ~CTaskComplexLeaveBoat();  // vtable 0
    virtual CTask *Clone() const { return new CTaskComplexLeaveBoat(m_pTargetVehicle, m_iDelayTime); }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_LEAVE_BOAT; }  // vtable 5
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
    virtual void Serialize()  // vtable 8
    {
        {
            int taskType = GetTaskType();
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&taskType, 4);
        }
        if (GetTaskType() == CTaskTypes::TASK_COMPLEX_LEAVE_BOAT)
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
            CGenericGameStorage::SaveDataToWorkBuffer(&m_iDelayTime, 4);
        }
        else
            ClassSerializeError(CTaskTypes::TASK_COMPLEX_LEAVE_BOAT, GetTaskType());
    }
    static CTask *CreateTask()
    {
        int cslot;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&cslot, 4);
        CVehicle *m_pTargetVehicle = GetPoolVehicle(cslot);
        int m_iDelayTime;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_iDelayTime, 4);
        CTask *task = new CTaskComplexLeaveBoat(m_pTargetVehicle, m_iDelayTime);
        return task;
    }
    // private in the DWARF; CTaskComplexLeaveCar::CreateSubTask constructs it
    CTaskComplexLeaveBoat(CVehicle *, const int);
private:
    CTask *CreateSubTask(const int iSubTaskType) const;
};

class CTaskComplexLeaveAnyCar : public CTaskComplex
{
    int m_iDelayTime;
    bool m_bSensibleLeaveCar;
    bool m_bForcePedOut;
public:
    CTaskComplexLeaveAnyCar(const int iDelayTime, const bool bLeaveSensibly, const bool bForcePedOut)
        : m_iDelayTime(iDelayTime),
          m_bSensibleLeaveCar(bLeaveSensibly),
          m_bForcePedOut(bForcePedOut)
    {
    }
    virtual ~CTaskComplexLeaveAnyCar() {}  // vtable 0
    virtual CTask *Clone() const
    {
        return new CTaskComplexLeaveAnyCar(m_iDelayTime, m_bSensibleLeaveCar, m_bForcePedOut);
    }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_LEAVE_ANY_CAR; }  // vtable 5
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
    virtual void Serialize()  // vtable 8
    {
        {
            int taskType = GetTaskType();
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&taskType, 4);
        }
        if (GetTaskType() == CTaskTypes::TASK_COMPLEX_LEAVE_ANY_CAR)
        {
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_iDelayTime, 4);
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_bSensibleLeaveCar, 1);
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_bForcePedOut, 1);
        }
        else
            ClassSerializeError(CTaskTypes::TASK_COMPLEX_LEAVE_ANY_CAR, GetTaskType());
    }
    static CTask *CreateTask()
    {
        int m_iDelayTime;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_iDelayTime, 4);
        bool m_bSensibleLeaveCar;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_bSensibleLeaveCar, 1);
        bool m_bForcePedOut;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_bForcePedOut, 1);
        CTask *task = new CTaskComplexLeaveAnyCar(m_iDelayTime, m_bSensibleLeaveCar, m_bForcePedOut);
        return task;
    }
};

class CTaskComplexLeaveCarAndWander : public CTaskComplex
{
    CVehicle *m_pTargetVehicle;
    int m_iTargetDoor;
    int m_iDelayTime;
    bool m_bSensibleLeaveCar;
public:
    CTaskComplexLeaveCarAndWander(CVehicle *, const int, const int, const bool);
    virtual ~CTaskComplexLeaveCarAndWander();  // vtable 0
    virtual CTask *Clone() const
    {
        return new CTaskComplexLeaveCarAndWander(m_pTargetVehicle, m_iTargetDoor, m_iDelayTime, m_bSensibleLeaveCar);
    }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_LEAVE_CAR_AND_WANDER; }  // vtable 5
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
    virtual void Serialize()  // vtable 8
    {
        {
            int taskType = GetTaskType();
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&taskType, 4);
        }
        if (GetTaskType() == CTaskTypes::TASK_COMPLEX_LEAVE_CAR_AND_WANDER)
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
            CGenericGameStorage::SaveDataToWorkBuffer(&m_iTargetDoor, 4);
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_iDelayTime, 4);
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_bSensibleLeaveCar, 1);
        }
        else
            ClassSerializeError(CTaskTypes::TASK_COMPLEX_LEAVE_CAR_AND_WANDER, GetTaskType());
    }
    static CTask *CreateTask()
    {
        int cslot;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&cslot, 4);
        CVehicle *m_pTargetVehicle = GetPoolVehicle(cslot);
        int m_iTargetDoor;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_iTargetDoor, 4);
        int m_iDelayTime;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_iDelayTime, 4);
        bool m_bSensibleLeaveCar;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_bSensibleLeaveCar, 1);
        CTask *task =
            new CTaskComplexLeaveCarAndWander(m_pTargetVehicle, m_iTargetDoor, m_iDelayTime, m_bSensibleLeaveCar);
        return task;
    }
private:
    CTask *CreateSubTask(const int iSubTaskType) const;
};

class CTaskComplexLeaveCarAndFlee : public CTaskComplex
{
    CVehicle *m_pTargetVehicle;
    int m_iTargetDoor;
    CVector m_vFleePoint;
    int m_iDelayTime;
    bool m_bWaitUntilCarHasSlowedDown;
public:
    CTaskComplexLeaveCarAndFlee(CVehicle *, const CVector &, const int, const int, bool);
    virtual ~CTaskComplexLeaveCarAndFlee();  // vtable 0
    virtual CTask *Clone() const
    {
        return new CTaskComplexLeaveCarAndFlee(m_pTargetVehicle, m_vFleePoint, m_iTargetDoor, m_iDelayTime, false);
    }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_LEAVE_CAR_AND_FLEE; }  // vtable 5
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
    virtual void Serialize()  // vtable 8
    {
        {
            int taskType = GetTaskType();
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&taskType, 4);
        }
        if (GetTaskType() == CTaskTypes::TASK_COMPLEX_LEAVE_CAR_AND_FLEE)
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
            CGenericGameStorage::SaveDataToWorkBuffer(&m_vFleePoint, 12);
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_iTargetDoor, 4);
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_iDelayTime, 4);
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_bWaitUntilCarHasSlowedDown, 1);
        }
        else
            ClassSerializeError(CTaskTypes::TASK_COMPLEX_LEAVE_CAR_AND_FLEE, GetTaskType());
    }
    static CTask *CreateTask()
    {
        int cslot;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&cslot, 4);
        CVehicle *m_pTargetVehicle = GetPoolVehicle(cslot);
        CVector m_vFleePoint;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_vFleePoint, sizeof(m_vFleePoint));
        int m_iTargetDoor;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_iTargetDoor, 4);
        int m_iDelayTime;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_iDelayTime, 4);
        bool m_bWaitUntilCarHasSlowedDown;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_bWaitUntilCarHasSlowedDown, 1);
        CTask *task = new CTaskComplexLeaveCarAndFlee(m_pTargetVehicle, m_vFleePoint, m_iTargetDoor, m_iDelayTime,
                                                      m_bWaitUntilCarHasSlowedDown);
        return task;
    }
private:
    CTask *CreateSubTask(const int iSubTaskType) const;
};

class CTaskComplexScreamInCarThenLeave : public CTaskComplex
{
    CVehicle *m_pTargetVehicle;
    int m_iTargetDoor;
    CTaskTimer m_timer;
public:
    CTaskComplexScreamInCarThenLeave(CVehicle *, const int);
    virtual ~CTaskComplexScreamInCarThenLeave();  // vtable 0
    virtual CTask *Clone() const
    {
        return new CTaskComplexScreamInCarThenLeave(m_pTargetVehicle, m_iTargetDoor);
    }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_SCREAM_IN_CAR_THEN_LEAVE; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
    virtual void Serialize()  // vtable 8
    {
        {
            int taskType = GetTaskType();
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&taskType, 4);
        }
        if (GetTaskType() == CTaskTypes::TASK_COMPLEX_SCREAM_IN_CAR_THEN_LEAVE)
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
            CGenericGameStorage::SaveDataToWorkBuffer(&m_iTargetDoor, 4);
        }
        else
            ClassSerializeError(CTaskTypes::TASK_COMPLEX_SCREAM_IN_CAR_THEN_LEAVE, GetTaskType());
    }
    static CTask *CreateTask()
    {
        int cslot;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&cslot, 4);
        CVehicle *m_pTargetVehicle = GetPoolVehicle(cslot);
        int m_iTargetDoor;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_iTargetDoor, 4);
        CTask *task = new CTaskComplexScreamInCarThenLeave(m_pTargetVehicle, m_iTargetDoor);
        return task;
    }
private:
    CTask *CreateSubTask(const int iSubTaskType, CPed *pPed);
};

class CTaskSimpleCarDrive : public CTaskSimple
{
public:
    CVehicle *m_pTargetVehicle;
    CAnimBlendAssociation *m_pAnimCloseDoor;
    CTaskUtilityLineUpPedWithCar *m_pUtility;
    CTaskTimer m_passengerTimer;
private:
    int32 m_bopStartTime;
    int32 m_currBopTime;
    int32 m_bopPhase;
    float m_currBop;
    int32 m_currBopSide;
    int32 m_headBopStartTime;
    int32 m_headBopType;
    float m_currHeadBop;
    float m_headBopDepth;
    float m_headBopBlend;
    int32 m_armBopStartTime;
    uint32 m_nUpsideDownCounter;
    CTaskTimer m_broadcastStolenCarTimer;
    uint8 m_isHeadBopActive : 1;
    uint8 m_isArmBopActive : 1;
    uint8 m_bDriveAnyCar : 1;
    uint8 m_bFirstTime : 1;
    uint8 m_bAddedPassengerAnim : 1;
    uint8 m_bSetGettingInFlag : 1;
public:
    CTaskSimpleCarDrive(CVehicle *, CTaskUtilityLineUpPedWithCar *, const bool);
    virtual ~CTaskSimpleCarDrive();  // vtable 0
    virtual CTask *Clone() const  // vtable 2
    {
        CTaskSimpleCarDrive *p = new CTaskSimpleCarDrive(m_pTargetVehicle, NULL, false);
        p->m_bDriveAnyCar = m_bDriveAnyCar;
        return p;
    }
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_CAR_DRIVE; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual bool ProcessPed(CPed *pPed);  // vtable 9
    virtual bool SetPedPosition(CPed *pPed);  // vtable 10
    CVehicle *GetVehicle() const;
    void TriggerIK(CPed *pPed);
    void AbortIK(CPed *pPed);
    virtual void Serialize()  // vtable 8
    {
        {
            int taskType = GetTaskType();
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&taskType, 4);
        }
        if (GetTaskType() != CTaskTypes::TASK_SIMPLE_CAR_DRIVE)
        {
            ClassSerializeError(CTaskTypes::TASK_SIMPLE_CAR_DRIVE, GetTaskType());
            return;
        }
        int slot = GettPoolVehicleRef(m_pTargetVehicle);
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
        CVehicle *veh = GetPoolVehicle(slot);
        CTask *task = new CTaskSimpleCarDrive(veh, NULL, false);
        return task;
    }
    void StartAnimDoorCloseRolling(const CPed *pPed);
    static void FinishAnimCloseDoorRollingCB(CAnimBlendAssociation *pAnim, void *pData);
private:
    void ProcessBopping(CPed *pPed, bool8 active);
    void GetPedsBopInfo(CPed *pPed, int32 *startTime, int32 *bopPhase);
    bool8 IsBopping();
    void StartBopping(CPed *pPed);
    void StopBopping();
    void UpdateBopping();
    void ProcessHeadBopping(CPed *pPed, bool8 active, float distSqr);
    void ProcessArmBopping(CPed *pPed, bool8 active, float distSqr);
};

class CTaskSimpleCarDriveTimed : public CTaskSimpleCarDrive
{
    int m_iTime;
    CTaskTimer m_timer;
public:
    CTaskSimpleCarDriveTimed(CVehicle *pTargetVehicle, const int iTime)
        : CTaskSimpleCarDrive(pTargetVehicle, NULL, false),
          m_iTime(iTime)
    {
    }
    // every virtual is inline (weak copies in each user, script10.o's kept): TaskCar.o's discarded copy of the
    // destructor is why CTaskSimpleCarDrive's D1/D2 come last in TaskCar.o (clang moves the base destructor to the
    // derived one's place when it replaces it)
    virtual ~CTaskSimpleCarDriveTimed() {}  // vtable 0
    virtual CTask *Clone() const { return new CTaskSimpleCarDriveTimed(m_pTargetVehicle, m_iTime); }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_CAR_DRIVE_TIMED; }  // vtable 5
    virtual bool ProcessPed(CPed *pPed)  // vtable 9
    {
        if (!m_timer.IsSet())
            m_timer.Set(CTimer::GetTimeInMilliseconds(), m_iTime);
        if (m_timer.IsOutOfTime())
            return true;
        return CTaskSimpleCarDrive::ProcessPed(pPed);
    }
    virtual void Serialize()  // vtable 8
    {
        {
            int taskType = GetTaskType();
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&taskType, 4);
        }
        if (GetTaskType() == CTaskTypes::TASK_SIMPLE_CAR_DRIVE_TIMED)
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
            CGenericGameStorage::SaveDataToWorkBuffer(&m_iTime, 4);
        }
        else
            ClassSerializeError(CTaskTypes::TASK_SIMPLE_CAR_DRIVE_TIMED, GetTaskType());
    }
    static CTask *CreateTask()
    {
        int cslot;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&cslot, 4);
        CVehicle *m_pTargetVehicle = GetPoolVehicle(cslot);
        int m_iTime;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_iTime, 4);
        CTask *task = new CTaskSimpleCarDriveTimed(m_pTargetVehicle, m_iTime);
        return task;
    }
};

class CTaskComplexCarDrive : public CTaskComplex
{
protected:
    CVehicle *m_pVehicle;
    float m_fCruiseSpeed;
    int m_iDesiredCarModel;
    int m_iDrivingStyle;
    bool m_bAsDriver;
    // mutable: the const SetUpCar saves the car's settings in them
    mutable Int8 m_origDrivingMode;
    mutable Int8 m_origMission;
    mutable UInt8 m_origCruiseSpeed;
    mutable bool m_bIsCarSetUp;
public:
    CTaskComplexCarDrive(CVehicle *);
    virtual ~CTaskComplexCarDrive();  // vtable 0
    virtual CTask *Clone() const  // vtable 2
    {
        CTaskComplexCarDrive *p =
            new CTaskComplexCarDrive(m_pVehicle, m_fCruiseSpeed, m_iDesiredCarModel, m_iDrivingStyle);
        p->m_bAsDriver = m_bAsDriver;
        return p;
    }
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_CAR_DRIVE; }  // vtable 5
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
    void SetAsDriver(const bool b) { m_bAsDriver = b; }
    virtual void Serialize()  // vtable 8
    {
        {
            int taskType = GetTaskType();
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&taskType, 4);
        }
        if (GetTaskType() == CTaskTypes::TASK_COMPLEX_CAR_DRIVE)
        {
            if (m_pVehicle)
            {
                int slot = GettPoolVehicleRef(m_pVehicle);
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
            CGenericGameStorage::SaveDataToWorkBuffer(&m_fCruiseSpeed, 4);
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_iDesiredCarModel, 4);
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_iDrivingStyle, 4);
        }
        else
            ClassSerializeError(CTaskTypes::TASK_COMPLEX_CAR_DRIVE, GetTaskType());
    }  // vtable 8
    static CTask *CreateTask()
    {
        int cslot;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&cslot, 4);
        CVehicle *m_pVehicle = GetPoolVehicle(cslot);
        float m_fCruiseSpeed;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_fCruiseSpeed, 4);
        int m_iDesiredCarModel;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_iDesiredCarModel, 4);
        int m_iDrivingStyle;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_iDrivingStyle, 4);
        CTask *task = new CTaskComplexCarDrive(m_pVehicle, m_fCruiseSpeed, m_iDesiredCarModel, m_iDrivingStyle);
        return task;
    }
protected:
    CTaskComplexCarDrive(CVehicle *, const float, const int, const int);
    CTask *CreateSubTask(const int iSubTaskType, CPed *pPed) const;
    virtual void SetUpCar() const;  // vtable 13
    virtual CTask *CreateSubTaskCannotGetInCar(CPed *pPed) const;  // vtable 14
    virtual CTask *Drive(CPed *pPed);  // vtable 15
};

class CTaskComplexCarDriveWander : public CTaskComplexCarDrive
{
public:
    CTaskComplexCarDriveWander(CVehicle *, const int, const float);
    virtual ~CTaskComplexCarDriveWander();  // vtable 0
    virtual CTask *Clone() const  // vtable 2
    {
        return new CTaskComplexCarDriveWander(m_pVehicle, m_iDrivingStyle, m_fCruiseSpeed);
    }
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_CAR_DRIVE_WANDER; }  // vtable 5
    virtual CTask *CreateSubTaskCannotGetInCar(CPed *pPed) const;  // vtable 14
    virtual void Serialize()  // vtable 8
    {
        {
            int taskType = GetTaskType();
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&taskType, 4);
        }
        if (GetTaskType() != CTaskTypes::TASK_COMPLEX_CAR_DRIVE_WANDER)
        {
            ClassSerializeError(CTaskTypes::TASK_COMPLEX_CAR_DRIVE_WANDER, GetTaskType());
            return;
        }
        int slot = GettPoolVehicleRef(m_pVehicle);
        if (UseDataFence)
            AddDataFence();
        CGenericGameStorage::SaveDataToWorkBuffer(&slot, 4);
        if (UseDataFence)
            AddDataFence();
        CGenericGameStorage::SaveDataToWorkBuffer(&m_iDrivingStyle, 4);
        if (UseDataFence)
            AddDataFence();
        CGenericGameStorage::SaveDataToWorkBuffer(&m_fCruiseSpeed, 4);
    }  // vtable 8
    static CTask *CreateTask()
    {
        int slot;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&slot, 4);
        CVehicle *veh = GetPoolVehicle(slot);
        int m_iDrivingStyle;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_iDrivingStyle, 4);
        float m_fCruiseSpeed;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_fCruiseSpeed, 4);
        // the original passes the driving style as the cruise speed too
        CTask *task = new CTaskComplexCarDriveWander(veh, m_iDrivingStyle, m_iDrivingStyle);
        return task;
    }
private:
    virtual void SetUpCar() const;  // vtable 13
};

class CTaskComplexCarDriveMission : public CTaskComplexCarDrive
{
protected:
    CEntity *m_pTargetEntity;
    int m_iMission;
public:
    CTaskComplexCarDriveMission(CVehicle *, CEntity *, const int, const int, const float);
    virtual ~CTaskComplexCarDriveMission();  // vtable 0
    virtual CTask *Clone() const  // vtable 2
    {
        return new CTaskComplexCarDriveMission(m_pVehicle, m_pTargetEntity, m_iMission, m_iDrivingStyle,
                                               m_fCruiseSpeed);
    }
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_CAR_DRIVE_MISSION; }  // vtable 5
    virtual void Serialize()  // vtable 8
    {
        {
            int taskType = GetTaskType();
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&taskType, 4);
        }
        if (GetTaskType() != CTaskTypes::TASK_COMPLEX_CAR_DRIVE_MISSION)
        {
            ClassSerializeError(CTaskTypes::TASK_COMPLEX_CAR_DRIVE_MISSION, GetTaskType());
            return;
        }
        int slot = GettPoolVehicleRef(m_pVehicle);
        if (UseDataFence)
            AddDataFence();
        CGenericGameStorage::SaveDataToWorkBuffer(&slot, 4);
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
        CGenericGameStorage::SaveDataToWorkBuffer(&m_iMission, 4);
    }  // vtable 8
    static CTask *CreateTask()
    {
        int slot;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&slot, 4);
        CVehicle *veh = GetPoolVehicle(slot);
        int entType;
        CEntity *m_pTargetEntity = NULL;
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
            m_pTargetEntity = (CEntity *)GetPoolPed(slot);
            break;
        }
        case ENTITY_TYPE_VEHICLE:
        {
            int slot;
            if (UseDataFence)
                ReadDataFence();
            CGenericGameStorage::LoadDataFromWorkBuffer(&slot, 4);
            m_pTargetEntity = (CEntity *)GetPoolVehicle(slot);
            break;
        }
        case ENTITY_TYPE_OBJECT:
        {
            int slot;
            if (UseDataFence)
                ReadDataFence();
            CGenericGameStorage::LoadDataFromWorkBuffer(&slot, 4);
            m_pTargetEntity = (CEntity *)GetPoolObj(slot);
            break;
        }
        }
        int m_iMission;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_iMission, 4);
        CTask *task = new CTaskComplexCarDriveMission(veh, m_pTargetEntity, m_iMission, 0, 10.0f);
        return task;
    }
protected:
    virtual void SetUpCar() const;  // vtable 13
};

class CTaskComplexCarDriveMissionFleeScene : public CTaskComplexCarDriveMission
{
public:
    // the mission (1) and driving style (2): no names in the DWARF
    CTaskComplexCarDriveMissionFleeScene(CVehicle *pVehicle)
        : CTaskComplexCarDriveMission(pVehicle, NULL, CAutoPilot::MISSION_CRUISE, CAutoPilot::DRIVINGMODE_AVOIDCARS,
                                      40.0f)
    {
    }
    // every virtual is inline (weak copies in each user, EventHandler.o's kept): TaskCar.o's discarded copy of the
    // destructor is why CTaskComplexCarDriveMission's D1/D2 come last in TaskCar.o
    virtual ~CTaskComplexCarDriveMissionFleeScene() {}  // vtable 0
    virtual CTask *Clone() const { return new CTaskComplexCarDriveMissionFleeScene(m_pVehicle); }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_CAR_DRIVE_MISSION_FLEE_SCENE; }  // vtable 5
    virtual void Serialize()  // vtable 8
    {
        {
            int taskType = GetTaskType();
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&taskType, 4);
        }
        if (GetTaskType() == CTaskTypes::TASK_COMPLEX_CAR_DRIVE_MISSION_FLEE_SCENE)
        {
            if (m_pVehicle)
            {
                int slot = GettPoolVehicleRef(m_pVehicle);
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
            ClassSerializeError(CTaskTypes::TASK_COMPLEX_CAR_DRIVE_MISSION_FLEE_SCENE, GetTaskType());
    }
    static CTask *CreateTask()
    {
        int cslot;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&cslot, 4);
        CVehicle *m_pVehicle = GetPoolVehicle(cslot);
        CTask *task = new CTaskComplexCarDriveMissionFleeScene(m_pVehicle);
        return task;
    }
};

class CTaskComplexCarDriveMissionKillPed : public CTaskComplexCarDriveMission
{
public:
    // the mission (54) and driving style (3): no names in the DWARF
    CTaskComplexCarDriveMissionKillPed(CVehicle *pVehicle, CEntity *pTargetPed)
        : CTaskComplexCarDriveMission(pVehicle, pTargetPed, CAutoPilot::MISSION_KILLPED_FARAWAY,
                                      CAutoPilot::DRIVINGMODE_PLOUGHTHROUGH, 40.0f)

    {
    }
    virtual ~CTaskComplexCarDriveMissionKillPed() {}  // vtable 0
    virtual CTask *Clone() const
    {
        return new CTaskComplexCarDriveMissionKillPed(m_pVehicle, m_pTargetEntity);
    }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_CAR_DRIVE_MISSION_KILL_PED; }  // vtable 5
    virtual void Serialize()  // vtable 8
    {
        {
            int taskType = GetTaskType();
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&taskType, 4);
        }
        if (GetTaskType() == CTaskTypes::TASK_COMPLEX_CAR_DRIVE_MISSION_KILL_PED)
        {
            if (m_pVehicle)
            {
                int slot = GettPoolVehicleRef(m_pVehicle);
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
        }
        else
            ClassSerializeError(CTaskTypes::TASK_COMPLEX_CAR_DRIVE_MISSION_KILL_PED, GetTaskType());
    }
    static CTask *CreateTask()
    {
        int cslot;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&cslot, 4);
        CVehicle *m_pVehicle = GetPoolVehicle(cslot);
        int entType;
        CEntity *m_pTargetEntity = NULL;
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
            m_pTargetEntity = (CEntity *)GetPoolPed(slot);
            break;
        }
        case ENTITY_TYPE_VEHICLE:
        {
            int slot;
            if (UseDataFence)
                ReadDataFence();
            CGenericGameStorage::LoadDataFromWorkBuffer(&slot, 4);
            m_pTargetEntity = (CEntity *)GetPoolVehicle(slot);
            break;
        }
        case ENTITY_TYPE_OBJECT:
        {
            int slot;
            if (UseDataFence)
                ReadDataFence();
            CGenericGameStorage::LoadDataFromWorkBuffer(&slot, 4);
            m_pTargetEntity = (CEntity *)GetPoolObj(slot);
            break;
        }
        }
        CTask *task = new CTaskComplexCarDriveMissionKillPed(m_pVehicle, m_pTargetEntity);
        return task;
    }
};

class CTaskComplexDriveToPoint : public CTaskComplexCarDrive
{
public:
    // m_iMode's values (the DWARF's anonymous enum, TaskCar.h:1677)
    enum
    {
        MODE_NORMAL,
        MODE_ACCURATE,
        MODE_STRAIGHTLINE,
        MODE_RACING,
    };

    static const float ms_fSlowDownDistance;
    static const float ms_fBlockedTargetDistance;
private:
    CVector m_vTarget;
    int m_iMode;
    float m_fTargetRadius;
    bool m_bAchievedTarget;
public:
    CTaskComplexDriveToPoint(CVehicle *, const CVector &, const float, const int, const int, const float, const int);
    virtual ~CTaskComplexDriveToPoint();  // vtable 0
    virtual CTask *Clone() const  // vtable 2
    {
        return new CTaskComplexDriveToPoint(m_pVehicle, m_vTarget, m_fCruiseSpeed, m_iMode, m_iDesiredCarModel,
                                            m_fTargetRadius, m_iDrivingStyle);
    }
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_CAR_DRIVE_TO_POINT; }  // vtable 5
    bool HasAchievedTarget() const;
    void SetTarget(const CVector &vNewTarget) { m_vTarget = vNewTarget; }
    virtual void Serialize()  // vtable 8
    {
        {
            int taskType = GetTaskType();
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&taskType, 4);
        }
        if (GetTaskType() != CTaskTypes::TASK_COMPLEX_CAR_DRIVE_TO_POINT)
        {
            ClassSerializeError(CTaskTypes::TASK_COMPLEX_CAR_DRIVE_TO_POINT, GetTaskType());
            return;
        }
        int slot = GettPoolVehicleRef(m_pVehicle);
        if (UseDataFence)
            AddDataFence();
        CGenericGameStorage::SaveDataToWorkBuffer(&slot, 4);
        if (UseDataFence)
            AddDataFence();
        CGenericGameStorage::SaveDataToWorkBuffer(&m_vTarget, 12);
        {
            float tmp = m_fCruiseSpeed;
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&tmp, 4);
        }
        if (UseDataFence)
            AddDataFence();
        CGenericGameStorage::SaveDataToWorkBuffer(&m_iMode, 4);
        if (UseDataFence)
            AddDataFence();
        CGenericGameStorage::SaveDataToWorkBuffer(&m_iDesiredCarModel, 4);
        {
            float tmp = m_fTargetRadius;
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&tmp, 4);
        }
        if (UseDataFence)
            AddDataFence();
        CGenericGameStorage::SaveDataToWorkBuffer(&m_iDrivingStyle, 4);
    }  // vtable 8
    static CTask *CreateTask()
    {
        int slot;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&slot, 4);
        CVector m_vTarget;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_vTarget, sizeof(m_vTarget));
        float fCruiseSpeed;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&fCruiseSpeed, 4);
        int iMode;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&iMode, 4);
        int m_iDesiredCarModel;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_iDesiredCarModel, 4);
        float fTargetRadius;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&fTargetRadius, 4);
        int iDrivingStyle;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&iDrivingStyle, 4);
        CVehicle *veh = GetPoolVehicle(slot);
        CTask *task = new CTaskComplexDriveToPoint(veh, m_vTarget, fCruiseSpeed, iMode, m_iDesiredCarModel,
                                                   fTargetRadius, iDrivingStyle);
        return task;
    }
private:
    virtual void SetUpCar() const;  // vtable 13
    virtual CTask *CreateSubTaskCannotGetInCar(CPed *pPed) const;  // vtable 14
    virtual CTask *Drive(CPed *pPed);  // vtable 15
    bool IsTargetBlocked(CPed *pPed) const;
    bool IsTargetBlocked(CPed *pPed, CEntity **ppEntities, const int N) const;
};

class CTaskComplexDrivePointRoute : public CTaskComplex
{
    CVehicle *m_pVehicle;
    CPointRoute *m_pRoute;
    float m_fCruiseSpeed;
    int m_iMode;
    int m_iDesiredCarModel;
    float m_fTargetRadius;
    int m_iDrivingStyle;
    int m_iProgress;
public:
    CTaskComplexDrivePointRoute(CVehicle *, const CPointRoute &, const float, const int, const int, const float,
                                const int);
    virtual ~CTaskComplexDrivePointRoute();  // vtable 0
    virtual CTask *Clone() const  // vtable 2
    {
        return new CTaskComplexDrivePointRoute(m_pVehicle, *m_pRoute, m_fCruiseSpeed, m_iMode, m_iDesiredCarModel,
                                               m_fTargetRadius, m_iDrivingStyle);
    }
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_CAR_DRIVE_POINT_ROUTE; }  // vtable 5
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
    virtual void Serialize()  // vtable 8
    {
        {
            int taskType = GetTaskType();
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&taskType, 4);
        }
        if (GetTaskType() == CTaskTypes::TASK_COMPLEX_CAR_DRIVE_POINT_ROUTE)
        {
            if (m_pVehicle)
            {
                int slot = GettPoolVehicleRef(m_pVehicle);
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
            CGenericGameStorage::SaveDataToWorkBuffer(m_pRoute, 100);
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_fCruiseSpeed, 4);
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_iMode, 4);
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_iDesiredCarModel, 4);
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_fTargetRadius, 4);
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_iDrivingStyle, 4);
        }
        else
            ClassSerializeError(CTaskTypes::TASK_COMPLEX_CAR_DRIVE_POINT_ROUTE, GetTaskType());
    }  // vtable 8
    static CTask *CreateTask()
    {
        int cslot;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&cslot, 4);
        CVehicle *m_pVehicle = GetPoolVehicle(cslot);
        if (UseDataFence)
            ReadDataFence();
        CPointRoute pRoute;
        CGenericGameStorage::LoadDataFromWorkBuffer(&pRoute, sizeof(pRoute));
        float m_fCruiseSpeed;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_fCruiseSpeed, 4);
        int m_iMode;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_iMode, 4);
        int m_iDesiredCarModel;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_iDesiredCarModel, 4);
        float m_fTargetRadius;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_fTargetRadius, 4);
        int m_iDrivingStyle;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_iDrivingStyle, 4);
        CTask *task = new CTaskComplexDrivePointRoute(m_pVehicle, pRoute, m_fCruiseSpeed, m_iMode, m_iDesiredCarModel,
                                                      m_fTargetRadius, m_iDrivingStyle);
        return task;
    }
};

class CTaskComplexEnterAnyCarAsDriver : public CTaskComplex
{
public:
    CTaskComplexEnterAnyCarAsDriver();
    virtual ~CTaskComplexEnterAnyCarAsDriver();  // vtable 0
    virtual CTask *Clone() const { return new CTaskComplexEnterAnyCarAsDriver(); }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_ENTER_ANY_CAR_AS_DRIVER; }  // vtable 5
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
    virtual void Serialize()  // vtable 8
    {
        {
            int taskType = GetTaskType();
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&taskType, 4);
        }
        if (GetTaskType() != CTaskTypes::TASK_COMPLEX_ENTER_ANY_CAR_AS_DRIVER)
            ClassSerializeError(CTaskTypes::TASK_COMPLEX_ENTER_ANY_CAR_AS_DRIVER, GetTaskType());
    }
    static CTask *CreateTask()
    {
        CTask *task = new CTaskComplexEnterAnyCarAsDriver();
        return task;
    }
};

class CTaskComplexShuffleSeats : public CTaskComplex
{
    CVehicle *m_pTargetVehicle;
    int m_iStartDoor;
    int m_iDestinationDoor;
    CVector m_vTargetDoorPos;
    CTaskUtilityLineUpPedWithCar *m_pTaskUtilityLineUpPedWithCar;
    bool m_bIsAborting;
public:
    CTaskComplexShuffleSeats(CVehicle *);
    virtual ~CTaskComplexShuffleSeats();  // vtable 0
    virtual CTask *Clone() const { return new CTaskComplexShuffleSeats(m_pTargetVehicle); }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_SHUFFLE_SEATS; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
    virtual void Serialize()  // vtable 8
    {
        {
            int taskType = GetTaskType();
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&taskType, 4);
        }
        if (GetTaskType() == CTaskTypes::TASK_COMPLEX_SHUFFLE_SEATS)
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
        }
        else
            ClassSerializeError(CTaskTypes::TASK_COMPLEX_SHUFFLE_SEATS, GetTaskType());
    }  // vtable 8
    static CTask *CreateTask()
    {
        int cslot;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&cslot, 4);
        CVehicle *m_pTargetVehicle = GetPoolVehicle(cslot);
        CTask *task = new CTaskComplexShuffleSeats(m_pTargetVehicle);
        return task;
    }
private:
    CTask *CreateSubTask(const int iSubTaskType, CPed *pPed);
    void CreateTaskUtilityLineUpPedWithCar(CPed *pPed);
};

class CTaskSimpleCarSetTempAction : public CTaskSimpleCarDrive
{
    int m_iAction;
    int m_iTime;
public:
    CTaskSimpleCarSetTempAction(CVehicle *, const int, const int);
    virtual ~CTaskSimpleCarSetTempAction();  // vtable 0
    virtual CTask *Clone() const  // vtable 2
    {
        return new CTaskSimpleCarSetTempAction(m_pTargetVehicle, m_iAction, m_iTime);
    }
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_CAR_SET_TEMP_ACTION; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual bool ProcessPed(CPed *pPed);  // vtable 9
    virtual void Serialize()  // vtable 8
    {
        {
            int taskType = GetTaskType();
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&taskType, 4);
        }
        if (GetTaskType() != CTaskTypes::TASK_SIMPLE_CAR_SET_TEMP_ACTION)
        {
            ClassSerializeError(CTaskTypes::TASK_SIMPLE_CAR_SET_TEMP_ACTION, GetTaskType());
            return;
        }
        int slot = GettPoolVehicleRef(m_pTargetVehicle);
        if (UseDataFence)
            AddDataFence();
        CGenericGameStorage::SaveDataToWorkBuffer(&slot, 4);
        if (UseDataFence)
            AddDataFence();
        CGenericGameStorage::SaveDataToWorkBuffer(&m_iAction, 4);
        if (UseDataFence)
            AddDataFence();
        CGenericGameStorage::SaveDataToWorkBuffer(&m_iTime, 4);
    }  // vtable 8
    static CTask *CreateTask()
    {
        int slot;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&slot, 4);
        CVehicle *veh = GetPoolVehicle(slot);
        int m_iAction;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_iAction, 4);
        int m_iTime;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_iTime, 4);
        CTask *task = new CTaskSimpleCarSetTempAction(veh, m_iAction, m_iTime);
        return task;
    }
};
