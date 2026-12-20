#pragma once

#include "../Core/dma.h"
#include "../Core/Entity.h"
#include "../Maths/Vector.h"
#include "../SaveLoad/GenericGameStorage.h"
#include "Task.h"
#include "TaskGoTo.h"
#include "TaskTimer.h"
#include "TaskTypes.h"

// savegame_overlay.cpp
void ClassSerializeError(int expected, int actual);
int GettPoolPedRef(CPed *ped);
CPed *GetPoolPed(int slot);
CVehicle *GetPoolVehicle(int slot);
CObject *GetPoolObj(int slot);
int GettPoolVehicleRef(CVehicle *vehicle);
int GettPoolObjRef(CObject *object);

class CEntity;
class CEvent;
class CObject;
class CPed;
class CTask;
class CVector;
class CVehicle;

class CTaskComplexWanderFlee : public CTaskComplexWander
{
public:
    CTaskComplexWanderFlee(const int iMoveState, const UINT8 iDir);
    virtual ~CTaskComplexWanderFlee();  // vtable 0
    virtual CTask *Clone() const { return new CTaskComplexWanderFlee(m_iMoveState, m_iDir); }  // vtable 2
    virtual int GetWanderType() const { return WANDER_TYPE_FLEE; }  // vtable 13
    virtual void ScanForStuff(CPed *pPed) {}  // vtable 14
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
};

class CTaskComplexFleePoint : public CTaskComplex
{
public:
    static const float ms_fSafeDistance;
    static const int ms_iFleeTime;
    static const float ms_fThetaRange;
    static const float ms_fMinDist;
    static const float ms_fMaxDist;
    static const int ms_iRecoveryTime;
private:
    CVector m_vFleePos;
    CVector m_vTargetPoint;
    int m_iFleeTime;
    CTaskTimer m_timer;
    float m_fSafeDistance;
    bool m_bScream;
    bool m_bNewFleePoint;
public:
    CTaskComplexFleePoint(const CVector &vFleePos, const bool bScream, const float fSafeDistance, const int iFleeTime);
    virtual ~CTaskComplexFleePoint();  // vtable 0
    virtual CTask *Clone() const
    {
        return new CTaskComplexFleePoint(m_vFleePos, m_bScream, m_fSafeDistance, m_iFleeTime);
    }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_FLEE_POINT; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
    void SetFleePosition(const CVector &vFleePos, const float fSafeDistance, const bool bScream);
private:
    void ComputeTargetPoint(const CPed *pPed);
    CTask *CreateSubTask(const int iSubTaskType);
};

class CTaskComplexFleeEntity : public CTaskComplex
{
public:
    static const float ms_fSafeDistance;
    static const int ms_iFleeTime;
    static const int ms_iEntityPosCheckPeriod;
    static const float ms_fEntityPosChangeThreshold;
private:
    CEntity *m_pFleeEntity;
    CVector m_vFleePos;
    int m_iFleeTime;
    CTaskTimer m_timer;
    float m_fSafeDistance;
    bool m_bScream;
    int m_iEntityPosCheckPeriod;
    float m_fEntityPosChangeThreshold;
public:
    CTaskComplexFleeEntity(CEntity *pFleeEntity, const bool bScream, const float fSafeDistance, const int iFleeTime,
                           const int iEntityPosCheckPeriod, const float fEntityPosChangeThreshold);
    virtual ~CTaskComplexFleeEntity();  // vtable 0
    virtual CTask *Clone() const
    {
        return new CTaskComplexFleeEntity(m_pFleeEntity, m_bScream, m_fSafeDistance, m_iFleeTime,
                                          m_iEntityPosCheckPeriod, m_fEntityPosChangeThreshold);
    }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_FLEE_ENTITY; }  // vtable 5
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
    const CEntity *GetFleeEntity() const { return m_pFleeEntity; }
private:
    CTask *CreateSubTask(const int iSubTaskType);
};

class CTaskComplexSmartFleePoint : public CTaskComplex
{
public:
    static const float ms_fSafeDistance;
    static const int ms_iFleeTime;
    static const int ms_iRecoveryTime;
private:
    CVector m_vStartPos;
    CVector m_vFleePos;
    bool m_bScream;
    int m_iFleeTime;
    float m_fSafeDistance;
    int m_iMoveState;
    CTaskTimer m_timer;
    UINT8 m_iFleeDir;
    bool m_bNewFleePoint;
public:
    CTaskComplexSmartFleePoint(const CVector &vFleePos, const bool bScream, const float fSafeDistance,
                               const int iFleeTime);
    virtual ~CTaskComplexSmartFleePoint();  // vtable 0
    virtual CTask *Clone() const
    {
        return new CTaskComplexSmartFleePoint(m_vFleePos, m_bScream, m_fSafeDistance, m_iFleeTime);
    }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_SMART_FLEE_POINT; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
    void SetFleePosition(const CVector &vFleePos, const float fSafeDistance, const bool bScream);
    void SetMoveState(const int iMoveState) { m_iMoveState = iMoveState; }
private:
    CTask *CreateSubTask(const int iSubTaskType, CPed *pPed);
    UINT8 ComputeFleeDir(CPed *pPed) const;
    void SetDefaultTaskWanderDir(CPed *pPed) const;
};

class CTaskComplexSmartFleeEntity : public CTaskComplex
{
public:
    static const float ms_fSafeDistance;
    static const int ms_iFleeTime;
    static const int ms_iEntityPosCheckPeriod;
    static const float ms_fEntityPosChangeThreshold;
protected:
    CEntity *m_pFleeEntity;
    CVector m_vFleePos;
    int m_iFleeTime;
    float m_fSafeDistance;
    bool m_bScream;
    int m_iEntityPosCheckPeriod;
    float m_fEntityPosChangeThreshold;
    int m_iMoveState;
private:
    CTaskTimer m_timer;
public:
    CTaskComplexSmartFleeEntity(CEntity *pFleeEntity, const bool bScream, const float fSafeDistance,
                                const int iFleeTime, const int iEntityPosCheckPeriod,
                                const float fEntityPosChangeThreshold);
    virtual ~CTaskComplexSmartFleeEntity();  // vtable 0
    virtual CTask *Clone() const  // vtable 2
    {
        CTaskComplexSmartFleeEntity *p =
            new CTaskComplexSmartFleeEntity(m_pFleeEntity, m_bScream, m_fSafeDistance, m_iFleeTime,
                                            m_iEntityPosCheckPeriod, m_fEntityPosChangeThreshold);
        p->m_iMoveState = m_iMoveState;
        return p;
    }
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_SMART_FLEE_ENTITY; }  // vtable 5
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
    const CEntity *GetFleeEntity() const { return m_pFleeEntity; }
    void SetMoveState(const int iMoveState) { m_iMoveState = iMoveState; }
    virtual void Serialize()  // vtable 8
    {
        {
            int taskType = GetTaskType();
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&taskType, 4);
        }
        if (GetTaskType() == CTaskTypes::TASK_COMPLEX_SMART_FLEE_ENTITY)
        {
            if (m_pFleeEntity)
            {
                {
                    int entType = m_pFleeEntity->GetType();
                    if (UseDataFence)
                        AddDataFence();
                    CGenericGameStorage::SaveDataToWorkBuffer(&entType, 4);
                }
                switch (m_pFleeEntity->GetType())
                {
                case ENTITY_TYPE_PED:
                {
                    int slot = GettPoolPedRef((CPed *)m_pFleeEntity);
                    if (UseDataFence)
                        AddDataFence();
                    CGenericGameStorage::SaveDataToWorkBuffer(&slot, 4);
                    break;
                }
                case ENTITY_TYPE_VEHICLE:
                {
                    int slot = GettPoolVehicleRef((CVehicle *)m_pFleeEntity);
                    if (UseDataFence)
                        AddDataFence();
                    CGenericGameStorage::SaveDataToWorkBuffer(&slot, 4);
                    break;
                }
                case ENTITY_TYPE_OBJECT:
                {
                    int slot = GettPoolObjRef((CObject *)m_pFleeEntity);
                    if (UseDataFence)
                        AddDataFence();
                    CGenericGameStorage::SaveDataToWorkBuffer(&slot, 4);
                    break;
                }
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
            ClassSerializeError(CTaskTypes::TASK_COMPLEX_SMART_FLEE_ENTITY, GetTaskType());
    }
    static CTask *CreateTask()
    {
        CEntity *m_pFleeEntity = NULL;
        int entType;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&entType, sizeof(entType));
        switch (entType)
        {
        case ENTITY_TYPE_PED:
        {
            int slot;
            if (UseDataFence)
                ReadDataFence();
            CGenericGameStorage::LoadDataFromWorkBuffer(&slot, sizeof(slot));
            m_pFleeEntity = GetPoolPed(slot);
            break;
        }
        case ENTITY_TYPE_VEHICLE:
        {
            int slot;
            if (UseDataFence)
                ReadDataFence();
            CGenericGameStorage::LoadDataFromWorkBuffer(&slot, sizeof(slot));
            m_pFleeEntity = (CEntity *)GetPoolVehicle(slot);
            break;
        }
        case ENTITY_TYPE_OBJECT:
        {
            int slot;
            if (UseDataFence)
                ReadDataFence();
            CGenericGameStorage::LoadDataFromWorkBuffer(&slot, sizeof(slot));
            m_pFleeEntity = (CEntity *)GetPoolObj(slot);
            break;
        }
        }
        CTask *task = new CTaskComplexSmartFleeEntity(m_pFleeEntity, false, ms_fSafeDistance, ms_iFleeTime,
                                                      ms_iEntityPosCheckPeriod, ms_fEntityPosChangeThreshold);
        return task;
    }
protected:
    CTask *CreateSubTask(const int iSubTaskType);
};

class CTaskComplexFleeShooting : public CTaskComplexSmartFleeEntity
{
public:
    static const int ms_iShootTime;
    static const int ms_iShootRecoverTime;
private:
    int m_iShootTime;
    int m_iShootRecoverTime;
    CTaskTimer m_gunTimer;
public:
    CTaskComplexFleeShooting(CEntity *pFleeEntity, const bool bScream, const float fSafeDistance, const int iFleeTime,
                             const int iShootTime, const int iShootRecoverTime, const int iEntityPosCheckPeriod,
                             const float fEntityPosChangeThreshold);
    virtual ~CTaskComplexFleeShooting();  // vtable 0
    virtual CTask *Clone() const  // vtable 2
    {
        return new CTaskComplexFleeShooting(m_pFleeEntity, m_bScream, m_fSafeDistance, m_iFleeTime, m_iShootTime,
                                            m_iShootRecoverTime, m_iEntityPosCheckPeriod, m_fEntityPosChangeThreshold);
    }
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_FLEE_SHOOTING; }  // vtable 5
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
};

class CTaskComplexFleeAnyMeans : public CTaskComplexSmartFleeEntity
{
public:
    static const int ms_iShootTime;
    static const int ms_iShootRecoverTime;
    static const float ms_fStealCarDist;
private:
    bool m_bAttackWhileFleeing;
    int m_iShootTime;
    int m_iShootRecoverTime;
    float m_fStealCarDist;
    CVehicle *m_pStealVehicle;
public:
    CTaskComplexFleeAnyMeans(
        CEntity *pFleeEntity, const bool bAttackWhileFleeing, const float fSafeDistance, const int iFleeTime,
        const int iShootTime, const int iShootRecoverTime, const float fStealCarDist, const int iEntityPosCheckPeriod,
        const float fEntityPosChangeThreshold = CTaskComplexSmartFleeEntity::ms_fEntityPosChangeThreshold);
    virtual ~CTaskComplexFleeAnyMeans();  // vtable 0
    virtual CTask *Clone() const  // vtable 2
    {
        return new CTaskComplexFleeAnyMeans(m_pFleeEntity, m_bAttackWhileFleeing, m_fSafeDistance, m_iFleeTime,
                                            m_iShootTime, m_iShootRecoverTime, m_fStealCarDist, m_iEntityPosCheckPeriod,
                                            m_fEntityPosChangeThreshold);
    }
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_FLEE_ANY_MEANS; }  // vtable 5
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
        if (GetTaskType() == CTaskTypes::TASK_COMPLEX_FLEE_ANY_MEANS)
        {
            if (m_pFleeEntity)
            {
                {
                    int entType = m_pFleeEntity->GetType();
                    if (UseDataFence)
                        AddDataFence();
                    CGenericGameStorage::SaveDataToWorkBuffer(&entType, 4);
                }
                switch (m_pFleeEntity->GetType())
                {
                case ENTITY_TYPE_PED:
                {
                    int slot = GettPoolPedRef((CPed *)m_pFleeEntity);
                    if (UseDataFence)
                        AddDataFence();
                    CGenericGameStorage::SaveDataToWorkBuffer(&slot, 4);
                    break;
                }
                case ENTITY_TYPE_VEHICLE:
                {
                    int slot = GettPoolVehicleRef((CVehicle *)m_pFleeEntity);
                    if (UseDataFence)
                        AddDataFence();
                    CGenericGameStorage::SaveDataToWorkBuffer(&slot, 4);
                    break;
                }
                case ENTITY_TYPE_OBJECT:
                {
                    int slot = GettPoolObjRef((CObject *)m_pFleeEntity);
                    if (UseDataFence)
                        AddDataFence();
                    CGenericGameStorage::SaveDataToWorkBuffer(&slot, 4);
                    break;
                }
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
            CGenericGameStorage::SaveDataToWorkBuffer(&m_bAttackWhileFleeing, 1);
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_fSafeDistance, 4);
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_iFleeTime, 4);
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_iShootTime, 4);
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_iShootRecoverTime, 4);
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_fStealCarDist, 4);
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_iEntityPosCheckPeriod, 4);
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_fEntityPosChangeThreshold, 4);
        }
        else
            ClassSerializeError(CTaskTypes::TASK_COMPLEX_FLEE_ANY_MEANS, GetTaskType());
    }
    static CTask *CreateTask()
    {
        CEntity *m_pFleeEntity = NULL;
        int entType;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&entType, sizeof(entType));
        switch (entType)
        {
        case ENTITY_TYPE_PED:
        {
            int slot;
            if (UseDataFence)
                ReadDataFence();
            CGenericGameStorage::LoadDataFromWorkBuffer(&slot, sizeof(slot));
            m_pFleeEntity = GetPoolPed(slot);
            break;
        }
        case ENTITY_TYPE_VEHICLE:
        {
            int slot;
            if (UseDataFence)
                ReadDataFence();
            CGenericGameStorage::LoadDataFromWorkBuffer(&slot, sizeof(slot));
            m_pFleeEntity = (CEntity *)GetPoolVehicle(slot);
            break;
        }
        case ENTITY_TYPE_OBJECT:
        {
            int slot;
            if (UseDataFence)
                ReadDataFence();
            CGenericGameStorage::LoadDataFromWorkBuffer(&slot, sizeof(slot));
            m_pFleeEntity = (CEntity *)GetPoolObj(slot);
            break;
        }
        }
        bool m_bAttackWhileFleeing;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_bAttackWhileFleeing, sizeof(m_bAttackWhileFleeing));
        float m_fSafeDistance;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_fSafeDistance, sizeof(m_fSafeDistance));
        int m_iFleeTime;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_iFleeTime, sizeof(m_iFleeTime));
        int m_iShootTime;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_iShootTime, sizeof(m_iShootTime));
        int m_iShootRecoverTime;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_iShootRecoverTime, sizeof(m_iShootRecoverTime));
        float m_fStealCarDist;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_fStealCarDist, sizeof(m_fStealCarDist));
        int m_iEntityPosCheckPeriod;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_iEntityPosCheckPeriod, sizeof(m_iEntityPosCheckPeriod));
        float m_fEntityPosChangeThreshold;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_fEntityPosChangeThreshold, sizeof(m_fEntityPosChangeThreshold));
        CTask *task = new CTaskComplexFleeAnyMeans(
            m_pFleeEntity, m_fSafeDistance, m_iFleeTime, m_iShootTime, m_iShootRecoverTime, m_fStealCarDist,
            m_iEntityPosCheckPeriod,
            m_fEntityPosChangeThreshold);  // sic: m_bAttackWhileFleeing is left out, every argument shifts by one
        return task;
    }
private:
    CTask *CreateSubTask(const int iSubTaskType, CPed *pPed) const;
};
