#pragma once

#include "../Core/dma.h"
#include "../Maths/Vector.h"
#include "../SaveLoad/GenericGameStorage.h"
#include "Task.h"
#include "TaskTimer.h"
#include "TaskTypes.h"

class CFire;
class CPed;
class CTask;
class CVector;

// savegame_overlay.cpp
void ClassSerializeError(int expected, int actual);
int GettPoolPedRef(CPed *ped);
class CObject;
class CVehicle;
CPed *GetPoolPed(int slot);
CVehicle *GetPoolVehicle(int slot);
CObject *GetPoolObj(int slot);

class CTaskComplexInvestigateDeadPed : public CTaskComplex
{
public:
    static const int ms_iMaxSeekTime;
    static const int ms_iMinLookTime;
    static const int ms_iMaxLookTime;
private:
    CPed *m_pDeadPed;
    CTaskTimer m_timer;
    CVector m_vTargetPos;
    float m_fTargetHeading;
    CVector m_vStartPos;
    int m_iLookTime;
public:
    CTaskComplexInvestigateDeadPed(CPed *pDeadPed);
    virtual ~CTaskComplexInvestigateDeadPed();
    virtual CTask *Clone() const { return new CTaskComplexInvestigateDeadPed(m_pDeadPed); }
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_INVESTIGATE_DEAD_PED; }
    virtual CTask *CreateNextSubTask(CPed *pPed);
    virtual CTask *CreateFirstSubTask(CPed *pPed);
    virtual CTask *ControlSubTask(CPed *pPed);
    virtual void Serialize()
    {
        {
            int taskType = GetTaskType();
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&taskType, 4);
        }
        if (GetTaskType() == CTaskTypes::TASK_COMPLEX_INVESTIGATE_DEAD_PED)
        {
            if (m_pDeadPed)
            {
                int slot = GettPoolPedRef(m_pDeadPed);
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
            ClassSerializeError(CTaskTypes::TASK_COMPLEX_INVESTIGATE_DEAD_PED, GetTaskType());
    }
    static CTask *CreateTask()
    {
        CPed *m_pDeadPed;
        {
            int pslot;
            if (UseDataFence)
                ReadDataFence();
            CGenericGameStorage::LoadDataFromWorkBuffer(&pslot, sizeof(pslot));
            m_pDeadPed = GetPoolPed(pslot);
        }
        CTask *task = new CTaskComplexInvestigateDeadPed(m_pDeadPed);
        return task;
    }
private:
    CTask *CreateSubTask(const int iSubTaskType, CPed *pPed);
    void ComputeTargetPos(CPed *pPed, CVector &vTargetPos);
};

class CTaskComplexReactToGunAimedAt : public CTaskComplex
{
    CPed *m_pAggressorPed;
    CTaskTimer m_timer;
public:
    CTaskComplexReactToGunAimedAt(CPed *pAggressorPed);
    virtual ~CTaskComplexReactToGunAimedAt();
    virtual CTask *Clone() const { return new CTaskComplexReactToGunAimedAt(m_pAggressorPed); }
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_REACT_TO_GUN_AIMED_AT; }
    virtual CTask *CreateNextSubTask(CPed *pPed);
    virtual CTask *CreateFirstSubTask(CPed *pPed);
    virtual CTask *ControlSubTask(CPed *pPed);
    virtual void Serialize()
    {
        {
            int taskType = GetTaskType();
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&taskType, 4);
        }
        if (GetTaskType() == CTaskTypes::TASK_COMPLEX_REACT_TO_GUN_AIMED_AT)
        {
            if (m_pAggressorPed)
            {
                int slot = GettPoolPedRef(m_pAggressorPed);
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
            ClassSerializeError(CTaskTypes::TASK_COMPLEX_REACT_TO_GUN_AIMED_AT, GetTaskType());
    }
    static CTask *CreateTask()
    {
        CPed *m_pAggressorPed;
        {
            int pslot;
            if (UseDataFence)
                ReadDataFence();
            CGenericGameStorage::LoadDataFromWorkBuffer(&pslot, sizeof(pslot));
            m_pAggressorPed = GetPoolPed(pslot);
        }
        CTask *task = new CTaskComplexReactToGunAimedAt(m_pAggressorPed);
        return task;
    }
private:
    CTask *CreateSubTask(const int iSubTaskType, CPed *pPed);
};

class CTaskComplexWaitForBackup : public CTaskComplex
{
public:
    static const int ms_iTimer;
private:
    const float m_fWaitDistance;
    CPed *m_pAggressorPed;
    CPed *m_pBackupPed;
    CTaskTimer m_timer;
public:
    CTaskComplexWaitForBackup(CPed *pAggressorPed, CPed *pBackupPed, const float fWaitDistance);
    virtual ~CTaskComplexWaitForBackup();
    virtual CTask *Clone() const
    {
        return new CTaskComplexWaitForBackup(m_pAggressorPed, m_pBackupPed, m_fWaitDistance);
    }
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_WAIT_FOR_BACKUP; }
    virtual CTask *CreateNextSubTask(CPed *pPed);
    virtual CTask *CreateFirstSubTask(CPed *pPed);
    virtual CTask *ControlSubTask(CPed *pPed);
    virtual void Serialize()
    {
        {
            int taskType = GetTaskType();
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&taskType, 4);
        }
        if (GetTaskType() == CTaskTypes::TASK_COMPLEX_WAIT_FOR_BACKUP)
        {
            if (m_pAggressorPed)
            {
                int slot = GettPoolPedRef(m_pAggressorPed);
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
            if (m_pBackupPed)
            {
                int slot = GettPoolPedRef(m_pBackupPed);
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
            {
                float dist = m_fWaitDistance;
                if (UseDataFence)
                    AddDataFence();
                CGenericGameStorage::SaveDataToWorkBuffer(&dist, 4);
            }
        }
        else
            ClassSerializeError(CTaskTypes::TASK_COMPLEX_WAIT_FOR_BACKUP, GetTaskType());
    }
    static CTask *CreateTask()
    {
        CPed *m_pAggressorPed;
        {
            int pslot;
            if (UseDataFence)
                ReadDataFence();
            CGenericGameStorage::LoadDataFromWorkBuffer(&pslot, sizeof(pslot));
            m_pAggressorPed = GetPoolPed(pslot);
        }
        CPed *m_pBackupPed;
        {
            int pslot;
            if (UseDataFence)
                ReadDataFence();
            CGenericGameStorage::LoadDataFromWorkBuffer(&pslot, sizeof(pslot));
            m_pBackupPed = GetPoolPed(pslot);
        }
        float m_fWaitDistance;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_fWaitDistance, sizeof(m_fWaitDistance));
        CTask *task = new CTaskComplexWaitForBackup(m_pAggressorPed, m_pBackupPed, m_fWaitDistance);
        return task;
    }
private:
    CTask *CreateSubTask(const int iSubTaskType, CPed *pPed);
};

class CTaskComplexExtinguishFires : public CTaskComplex
{
    CFire *m_pFire;
public:
    CTaskComplexExtinguishFires();
    virtual ~CTaskComplexExtinguishFires();
    virtual CTask *Clone() const { return new CTaskComplexExtinguishFires(); }
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_EXTINGUISH_FIRES; }
    virtual CTask *CreateNextSubTask(CPed *pPed);
    virtual CTask *CreateFirstSubTask(CPed *pPed);
    virtual CTask *ControlSubTask(CPed *pPed);
    virtual void Serialize()
    {
        {
            int taskType = GetTaskType();
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&taskType, 4);
        }
        if (GetTaskType() == CTaskTypes::TASK_COMPLEX_EXTINGUISH_FIRES)
        {
        }
        else
            ClassSerializeError(CTaskTypes::TASK_COMPLEX_EXTINGUISH_FIRES, GetTaskType());
    }
    static CTask *CreateTask()
    {
        CTask *task = new CTaskComplexExtinguishFires();
        return task;
    }
private:
    CFire *GetNearestFire(CPed *pPed) const;
};
