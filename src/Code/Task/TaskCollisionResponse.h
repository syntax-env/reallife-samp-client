#pragma once

#include "../Core/Endianness.h"
#include "../Maths/Vector.h"
#include "Task.h"
#include "TaskTimer.h"
#include "TaskTypes.h"
#include "../Core/Entity.h"
#include "../SaveLoad/GenericGameStorage.h"

class CObject;
class CPed;
class CVehicle;

// savegame_overlay.cpp
void ClassSerializeError(int expected, int actual);
int GettPoolPedRef(CPed *ped);
int GettPoolVehicleRef(CVehicle *vehicle);
int GettPoolObjRef(CObject *object);
CPed *GetPoolPed(int slot);
CVehicle *GetPoolVehicle(int slot);
CObject *GetPoolObj(int slot);

class CAnimBlendAssociation;
class CEntity;
class CEvent;
class CPed;
class CPointRoute;
class CTask;
class CVector;
class CVehicle;

class CTaskSimpleHitHead : public CTaskSimple
{
    bool m_bIsFinished;
    CAnimBlendAssociation *m_pAnim;
public:
    CTaskSimpleHitHead();
    virtual ~CTaskSimpleHitHead();  // vtable 0
    virtual CTask *Clone() const { return new CTaskSimpleHitHead(); }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_HIT_HEAD; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual bool ProcessPed(CPed *pPed);  // vtable 9
    static void FinishAnimHitHeadCB(CAnimBlendAssociation *pAnim, void *pData);
    virtual void Serialize()  // vtable 8
    {
        {
            int taskType = GetTaskType();
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&taskType, 4);
        }
        if (GetTaskType() == CTaskTypes::TASK_SIMPLE_HIT_HEAD)
        {
        }
        else
            ClassSerializeError(CTaskTypes::TASK_SIMPLE_HIT_HEAD, GetTaskType());
    }
    static CTask *CreateTask()
    {
        CTask *task = new CTaskSimpleHitHead();
        return task;
    }
private:
    void StartAnim(CPed *pPed);
};

class CTaskSimpleEvasiveStep : public CTaskSimple
{
    // not in the DWARF (friends never are): CTaskComplexEvasiveStep creates it through its private constructor
    friend class CTaskComplexEvasiveStep;

    CEntity *m_pTargetEntity;
    bool m_bIsFinished;
    CAnimBlendAssociation *m_pAnim;
public:
    virtual ~CTaskSimpleEvasiveStep();  // vtable 0
    virtual CTask *Clone() const { return new CTaskSimpleEvasiveStep(m_pTargetEntity); }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_EVASIVE_STEP; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual bool ProcessPed(CPed *pPed);  // vtable 9
    static void FinishAnimEvasiveStepCB(CAnimBlendAssociation *pAnim, void *pData);
    virtual void Serialize()  // vtable 8
    {
        {
            int taskType = GetTaskType();
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&taskType, 4);
        }
        if (GetTaskType() == CTaskTypes::TASK_SIMPLE_EVASIVE_STEP)
        {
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
            ClassSerializeError(CTaskTypes::TASK_SIMPLE_EVASIVE_STEP, GetTaskType());
    }
    static CTask *CreateTask()
    {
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
        CTask *task = new CTaskSimpleEvasiveStep(m_pTargetEntity);
        return task;
    }
private:
    CTaskSimpleEvasiveStep(CEntity *);
    void StartAnim(CPed *pPed);
    void SetPlayerPadJolt() const;
};

class CTaskComplexEvasiveStep : public CTaskComplex
{
    CVector m_vMoveDir;
    CEntity *m_pTargetEntity;
public:
    CTaskComplexEvasiveStep(CEntity *, const CVector &);
    virtual ~CTaskComplexEvasiveStep();  // vtable 0
    virtual CTask *Clone() const { return new CTaskComplexEvasiveStep(m_pTargetEntity, m_vMoveDir); }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_EVASIVE_STEP; }  // vtable 5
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
        if (GetTaskType() == CTaskTypes::TASK_COMPLEX_EVASIVE_STEP)
        {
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
            CGenericGameStorage::SaveDataToWorkBuffer(&m_vMoveDir, 12);
        }
        else
            ClassSerializeError(CTaskTypes::TASK_COMPLEX_EVASIVE_STEP, GetTaskType());
    }
    static CTask *CreateTask()
    {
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
        CVector m_vMoveDir;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_vMoveDir, sizeof(m_vMoveDir));
        CTask *task = new CTaskComplexEvasiveStep(m_pTargetEntity, m_vMoveDir);
        return task;
    }
private:
    CTask *CreateSubTask(const int iSubTaskType) const;
    float ComputeTargetHeading() const;
};

class CTaskSimpleEvasiveDive : public CTaskSimple
{
    // not in the DWARF (friends never are): CTaskComplexEvasiveDiveAndGetUp creates it through its private constructor
    friend class CTaskComplexEvasiveDiveAndGetUp;

    CVehicle *m_pTargetVehicle;
    bool m_bIsFinished;
    CAnimBlendAssociation *m_pAnim;
public:
    virtual ~CTaskSimpleEvasiveDive();  // vtable 0
    virtual CTask *Clone() const { return new CTaskSimpleEvasiveDive(m_pTargetVehicle); }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_EVASIVE_DIVE; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual bool ProcessPed(CPed *pPed);  // vtable 9
    static void FinishAnimEvasiveDiveCB(CAnimBlendAssociation *pAnim, void *pData);
    virtual void Serialize()  // vtable 8
    {
        {
            int taskType = GetTaskType();
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&taskType, 4);
        }
        if (GetTaskType() == CTaskTypes::TASK_SIMPLE_EVASIVE_DIVE)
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
            ClassSerializeError(CTaskTypes::TASK_SIMPLE_EVASIVE_DIVE, GetTaskType());
    }
    static CTask *CreateTask()
    {
        int cslot;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&cslot, 4);
        CVehicle *m_pTargetVehicle = GetPoolVehicle(cslot);
        CTask *task = new CTaskSimpleEvasiveDive(m_pTargetVehicle);
        return task;
    }
private:
    CTaskSimpleEvasiveDive(CVehicle *);
    void StartAnim(CPed *pPed);
};

class CTaskComplexEvasiveDiveAndGetUp : public CTaskComplex
{
protected:
    CVehicle *m_pTargetVehicle;
    int m_iUnconsciousTime;
    CVector m_vDiveDir;
    bool m_bAchieveHeadingFirst;
public:
    CTaskComplexEvasiveDiveAndGetUp(CVehicle *, const int, const CVector &, bool);
    virtual ~CTaskComplexEvasiveDiveAndGetUp();  // vtable 0
    virtual CTask *Clone() const
    {
        return new CTaskComplexEvasiveDiveAndGetUp(m_pTargetVehicle, m_iUnconsciousTime, m_vDiveDir,
                                                   m_bAchieveHeadingFirst);
    }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_EVASIVE_DIVE_AND_GET_UP; }  // vtable 5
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
        if (GetTaskType() == CTaskTypes::TASK_COMPLEX_EVASIVE_DIVE_AND_GET_UP)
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
            CGenericGameStorage::SaveDataToWorkBuffer(&m_iUnconsciousTime, 4);
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_vDiveDir, 12);
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_bAchieveHeadingFirst, 1);
        }
        else
            ClassSerializeError(CTaskTypes::TASK_COMPLEX_EVASIVE_DIVE_AND_GET_UP, GetTaskType());
    }
    static CTask *CreateTask()
    {
        int cslot;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&cslot, 4);
        CVehicle *m_pTargetVehicle = GetPoolVehicle(cslot);
        int m_iUnconsciousTime;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_iUnconsciousTime, 4);
        CVector m_vDiveDir;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_vDiveDir, sizeof(m_vDiveDir));
        bool m_bAchieveHeadingFirst;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_bAchieveHeadingFirst, 1);
        CTask *task = new CTaskComplexEvasiveDiveAndGetUp(m_pTargetVehicle, m_iUnconsciousTime, m_vDiveDir,
                                                          m_bAchieveHeadingFirst);
        return task;
    }
private:
    // not in the DWARF (friends never are): the derived dive task calls the private CreateSubTask
    friend class CTaskComplexDiveFromAttachedEntityAndGetUp;
    CTask *CreateSubTask(const int iSubTaskType) const;
    float ComputeTargetHeading() const;
};

class CTaskComplexHitPedWithCar : public CTaskComplex
{
public:
    static const float ms_iDownTime;
    static const float ms_fMinDamageImpulse;
    static const float ms_fMinDieImpulse;
    static const float ms_fMinPlayerDamageImpulse;
    static const float ms_fMinPlayerDieImpulse;
    static const float ms_fMinVertDamageImpulse;
private:
    CVehicle *m_pVehicle;
    float m_fImpulseMagnitude;
    int m_iPedHitSide;
    int m_iDownTime;
    CVector m_vMoveDir;
public:
    CTaskComplexHitPedWithCar(CVehicle *, const float);
    virtual ~CTaskComplexHitPedWithCar();  // vtable 0
    virtual CTask *Clone() const { return new CTaskComplexHitPedWithCar(m_pVehicle, m_fImpulseMagnitude); }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_HIT_PED_WITH_CAR; }  // vtable 5
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
    CVehicle *GetVehicle() const;
    static CVector ComputeEvasiveStepMoveDir(const CPed &ped, CVehicle *pVehicle);
    virtual void Serialize()  // vtable 8
    {
        {
            int taskType = GetTaskType();
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&taskType, 4);
        }
        if (GetTaskType() == CTaskTypes::TASK_COMPLEX_HIT_PED_WITH_CAR)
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
            CGenericGameStorage::SaveDataToWorkBuffer(&m_fImpulseMagnitude, 4);
        }
        else
            ClassSerializeError(CTaskTypes::TASK_COMPLEX_HIT_PED_WITH_CAR, GetTaskType());
    }
    static CTask *CreateTask()
    {
        int cslot;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&cslot, 4);
        CVehicle *m_pVehicle = GetPoolVehicle(cslot);
        float m_fImpulseMagnitude;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_fImpulseMagnitude, 4);
        CTask *task = new CTaskComplexHitPedWithCar(m_pVehicle, m_fImpulseMagnitude);
        return task;
    }
private:
    CTask *CreateSubTask(const int iSubTaskType);
    bool HitKillsPed(CPed *pPed) const;
    bool HitHurtsPed(CPed *pPed) const;
};

class CTaskSimpleKillPedWithCar : public CTaskSimple
{
    // not in the DWARF (friends never are): CTaskComplexHitPedWithCar creates it through its private constructor
    friend class CTaskComplexHitPedWithCar;

public:
    static const float ms_fDamage;
private:
    CVehicle *m_pVehicle;
    float m_fImpulseMagnitude;
public:
    virtual ~CTaskSimpleKillPedWithCar();  // vtable 0
    virtual CTask *Clone() const { return new CTaskSimpleKillPedWithCar(m_pVehicle, m_fImpulseMagnitude); }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_KILL_PED_WITH_CAR; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent) { return false; }  // vtable 7
    virtual bool ProcessPed(CPed *pPed);  // vtable 9
    virtual void Serialize()  // vtable 8
    {
        {
            int taskType = GetTaskType();
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&taskType, 4);
        }
        if (GetTaskType() == CTaskTypes::TASK_SIMPLE_KILL_PED_WITH_CAR)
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
            CGenericGameStorage::SaveDataToWorkBuffer(&m_fImpulseMagnitude, 4);
        }
        else
            ClassSerializeError(CTaskTypes::TASK_SIMPLE_KILL_PED_WITH_CAR, GetTaskType());
    }
    static CTask *CreateTask()
    {
        int cslot;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&cslot, 4);
        CVehicle *m_pVehicle = GetPoolVehicle(cslot);
        float m_fImpulseMagnitude;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_fImpulseMagnitude, 4);
        CTask *task = new CTaskSimpleKillPedWithCar(m_pVehicle, m_fImpulseMagnitude);
        return task;
    }
private:
    CTaskSimpleKillPedWithCar(CVehicle *, const float);
    void SetPlayerPadJolt() const;
    void DamageCarBonnet(const CPed *pPed) const;
};

class CTaskSimpleHurtPedWithCar : public CTaskSimple
{
    // not in the DWARF (friends never are): CTaskComplexHitPedWithCar creates it through its private constructor
    friend class CTaskComplexHitPedWithCar;

public:
    static const float ms_fDamage;
private:
    CVehicle *m_pVehicle;
    float m_fImpulseMagnitude;
    bool m_bWillKillPed;
public:
    virtual ~CTaskSimpleHurtPedWithCar();  // vtable 0
    virtual CTask *Clone() const { return new CTaskSimpleHurtPedWithCar(m_pVehicle, m_fImpulseMagnitude); }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_HURT_PED_WITH_CAR; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent) { return false; }  // vtable 7
    virtual bool ProcessPed(CPed *pPed);  // vtable 9
    bool WillKillPed() const { return m_bWillKillPed; }
    virtual void Serialize()  // vtable 8
    {
        {
            int taskType = GetTaskType();
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&taskType, 4);
        }
        if (GetTaskType() == CTaskTypes::TASK_SIMPLE_HURT_PED_WITH_CAR)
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
            CGenericGameStorage::SaveDataToWorkBuffer(&m_fImpulseMagnitude, 4);
        }
        else
            ClassSerializeError(CTaskTypes::TASK_SIMPLE_HURT_PED_WITH_CAR, GetTaskType());
    }
    static CTask *CreateTask()
    {
        int cslot;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&cslot, 4);
        CVehicle *m_pVehicle = GetPoolVehicle(cslot);
        float m_fImpulseMagnitude;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_fImpulseMagnitude, 4);
        CTask *task = new CTaskSimpleHurtPedWithCar(m_pVehicle, m_fImpulseMagnitude);
        return task;
    }
private:
    CTaskSimpleHurtPedWithCar(CVehicle *, const float);
};

class CTaskComplexWalkRoundCar : public CTaskComplex
{
public:
    static const int ms_iWalkRoundTimeRunning;
    static const int ms_iWalkRoundTimeWalking;
    static const float ms_fVehiclePosChangedThresholdSq;
    static const float ms_fVehicleDotAngleChangedThreshold;
private:
    int8 m_iMoveState;
    uint8 m_bGoingForDoor : 1;
    uint8 m_bNewVehicle : 1;
    int8 m_iDirectionGoingRoundCar : 4;
    int8 m_iForceThisDirectionRoundCar : 4;
    CVector m_vTargetPos;
    CVehicle *m_pVehicle;
    CPointRoute *m_pPointRoute;
    CTaskTimer m_timer;
    CVector m_VehiclePos;
    CVector m_VehicleForwardsVec;
    CVector m_VehicleRightVec;
    int m_iEnterCarStartTime;
public:
    CTaskComplexWalkRoundCar(const int, const CVector &, const CVehicle *, const bool, const int);
    virtual ~CTaskComplexWalkRoundCar();  // vtable 0
    virtual CTask *Clone() const
    {
        return new CTaskComplexWalkRoundCar(m_iMoveState, m_vTargetPos, m_pVehicle, m_bGoingForDoor,
                                            m_iForceThisDirectionRoundCar);
    }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_WALK_ROUND_CAR; }  // vtable 5
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
    const CVehicle *GetVehicle() const;
    void SetNewVehicle(CVehicle *vehicle, const int iForceThisDirectionRoundCar);
    const bool GoingForDoor() const;
    const int GetDirectionGoingRoundCar();
    virtual void Serialize()  // vtable 8
    {
        {
            int taskType = GetTaskType();
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&taskType, 4);
        }
        // the type check returns early (the slot is saved at the function's scope, its lines say)
        if (GetTaskType() != CTaskTypes::TASK_COMPLEX_WALK_ROUND_CAR)
        {
            ClassSerializeError(CTaskTypes::TASK_COMPLEX_WALK_ROUND_CAR, GetTaskType());
            return;
        }
        int slot = GettPoolVehicleRef(m_pVehicle);
        if (UseDataFence)
            AddDataFence();
        CGenericGameStorage::SaveDataToWorkBuffer(&slot, 4);
        if (UseDataFence)
            AddDataFence();
        CGenericGameStorage::SaveDataToWorkBuffer(&m_iMoveState, 1);
        if (UseDataFence)
            AddDataFence();
        CGenericGameStorage::SaveDataToWorkBuffer(&m_vTargetPos, 12);
        {
            int bGoingForDoor = m_bGoingForDoor;
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&bGoingForDoor, 4);
        }
    }
    static CTask *CreateTask()
    {
        int slot;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&slot, 4);
        CVehicle *veh = GetPoolVehicle(slot);
        int8 iMoveState;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&iMoveState, 1);
        CVector m_vTargetPos;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_vTargetPos, sizeof(m_vTargetPos));
        int m_bGoingForDoor;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_bGoingForDoor, 4);
        CTask *task = new CTaskComplexWalkRoundCar(iMoveState, m_vTargetPos, veh, m_bGoingForDoor, 0);
        return task;
    }
private:
    float ComputeRoute(const CPed *pPed);
    float ComputeRouteRoundSmallCar(const CPed *pPed);
    float ComputeRouteRoundBigCar(const CPed *pPed);
    CTask *CreateRouteTask(CPed *pPed);
};

class CTaskComplexWalkRoundBuildingAttempt : public CTaskComplex
{
public:
    static const int ms_iMaxAttempts;
    static const float ms_SmallMovedEpsSqr;
    static const float ms_LargeMovedEpsSqr;
private:
    CPointRoute *m_pRoute;
    CPointRoute *m_pCrapRoute;
protected:
    CVector m_vTarget;
    CVector m_vPos;
    CVector m_vNormal;
    CEntity *m_TargetEntity;
    CVector m_OffsetVector;
    int8 m_iMoveState;
    uint8 m_bIsHeadOnCollision : 1;
    uint8 m_bRouteComplete : 1;
    uint8 m_bTrackingEntity : 1;
    uint8 m_bCrapRouteComplete : 1;
    uint8 m_bGivingUp : 1;
    uint8 m_bRouteTaskHasBeenSet : 1;
private:
    int8 m_iAttempts;
public:
    CTaskComplexWalkRoundBuildingAttempt(const int, const CVector &, const CVector &, const CVector &, const bool);
    CTaskComplexWalkRoundBuildingAttempt(const int, CEntity *, const CVector &, const CVector &, const CVector &,
                                         const bool);
    virtual ~CTaskComplexWalkRoundBuildingAttempt();  // vtable 0
    virtual CTask *Clone() const
    {
        return new CTaskComplexWalkRoundBuildingAttempt(m_iMoveState, m_vTarget, m_vPos, m_vNormal,
                                                        m_bIsHeadOnCollision);
    }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_WALK_ROUND_BUILDING_ATTEMPT; }  // vtable 5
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
        // the type check returns early (the slot is saved at the function's scope, its lines say)
        if (GetTaskType() != CTaskTypes::TASK_COMPLEX_WALK_ROUND_BUILDING_ATTEMPT)
        {
            ClassSerializeError(CTaskTypes::TASK_COMPLEX_WALK_ROUND_BUILDING_ATTEMPT, GetTaskType());
            return;
        }
        int slot = -1;
        if (m_TargetEntity && m_TargetEntity->GetIsTypePed())
            slot = GettPoolPedRef((CPed *)m_TargetEntity);
        if (UseDataFence)
            AddDataFence();
        CGenericGameStorage::SaveDataToWorkBuffer(&slot, 4);
        if (UseDataFence)
            AddDataFence();
        CGenericGameStorage::SaveDataToWorkBuffer(&m_iMoveState, 1);
        if (UseDataFence)
            AddDataFence();
        CGenericGameStorage::SaveDataToWorkBuffer(&m_vTarget, 12);
        if (UseDataFence)
            AddDataFence();
        CGenericGameStorage::SaveDataToWorkBuffer(&m_vPos, 12);
        if (UseDataFence)
            AddDataFence();
        CGenericGameStorage::SaveDataToWorkBuffer(&m_vNormal, 12);
        if (UseDataFence)
            AddDataFence();
        CGenericGameStorage::SaveDataToWorkBuffer(&m_OffsetVector, 12);
        {
            uint8 mcol = m_bIsHeadOnCollision;
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&mcol, 1);
        }
    }
    static CTask *CreateTask()
    {
        int slot;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&slot, 4);
        CPed *ped = GetPoolPed(slot);
        int8 iMoveState;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&iMoveState, 1);
        CVector m_vTarget;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_vTarget, sizeof(m_vTarget));
        CVector m_vPos;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_vPos, sizeof(m_vPos));
        CVector m_vNormal;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_vNormal, sizeof(m_vNormal));
        CVector m_OffsetVector;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_OffsetVector, sizeof(m_OffsetVector));
        uint8 headcol;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&headcol, 1);
        if (ped)
        {
            CTask *task = new CTaskComplexWalkRoundBuildingAttempt(iMoveState, (CEntity *)ped, m_OffsetVector, m_vPos,
                                                                   m_vNormal, headcol);
            return task;
        }
        else
        {
            CTask *task = new CTaskComplexWalkRoundBuildingAttempt(iMoveState, m_vTarget, m_vPos, m_vNormal, headcol);
            return task;
        }
    }
private:
    CTask *CreateSubTask(const int iSubTaskType, CPed *pPed) const;
    void ComputeRoute(const CPed &ped);
    void ComputeMoveDir(const CPed &ped, CVector &vMoveDir) const;
    void AddNormalToMoveDir(CVector &vMoveDir) const;
    void ComputeCrapRoute(const CPed &ped);
};

class CTaskComplexWalkRoundObject : public CTaskComplex
{
public:
    static const int ms_iWalkRoundTimeWalking;
    static const int ms_iWalkRoundTimeRunning;
    static const float ms_fObjectPosChangedThresholdSq;
    static const float ms_fObjectDotAngleChangedThreshold;
private:
    int m_iMoveState;
    CVector m_vTargetPos;
    CEntity *m_pObject;
    CPointRoute *m_pPointRoute;
    CTaskTimer m_timer;
    CVector m_ObjectPos;
    CVector m_ObjectForwardsVec;
    CVector m_ObjectRightVec;
public:
    CTaskComplexWalkRoundObject(const int, const CVector &, CEntity *);
    virtual ~CTaskComplexWalkRoundObject();  // vtable 0
    virtual CTask *Clone() const
    {
        return new CTaskComplexWalkRoundObject(m_iMoveState, m_vTargetPos, m_pObject);
    }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_WALK_ROUND_OBJECT; }  // vtable 5
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
    const CEntity *GetObject() const { return m_pObject; }
    virtual void Serialize()  // vtable 8
    {
        {
            int taskType = GetTaskType();
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&taskType, 4);
        }
        if (GetTaskType() == CTaskTypes::TASK_COMPLEX_WALK_ROUND_OBJECT)
        {
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_iMoveState, 4);
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_vTargetPos, 12);
            if (m_pObject)
            {
                {
                    int entType = m_pObject->GetType();
                    if (UseDataFence)
                        AddDataFence();
                    CGenericGameStorage::SaveDataToWorkBuffer(&entType, 4);
                }
                if (m_pObject->GetIsTypePed())
                {
                    int slot = GettPoolPedRef((CPed *)m_pObject);
                    if (UseDataFence)
                        AddDataFence();
                    CGenericGameStorage::SaveDataToWorkBuffer(&slot, 4);
                }
                else if (m_pObject->GetIsTypeVehicle())
                {
                    int slot = GettPoolVehicleRef((CVehicle *)m_pObject);
                    if (UseDataFence)
                        AddDataFence();
                    CGenericGameStorage::SaveDataToWorkBuffer(&slot, 4);
                }
                else if (m_pObject->GetIsTypeObject())
                {
                    int slot = GettPoolObjRef((CObject *)m_pObject);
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
            ClassSerializeError(CTaskTypes::TASK_COMPLEX_WALK_ROUND_OBJECT, GetTaskType());
    }
    static CTask *CreateTask()
    {
        int m_iMoveState;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_iMoveState, 4);
        CVector m_vTargetPos;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_vTargetPos, sizeof(m_vTargetPos));
        int entType;
        CEntity *m_pObject = NULL;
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
            m_pObject = (CEntity *)GetPoolPed(slot);
            break;
        }
        case ENTITY_TYPE_VEHICLE:
        {
            int slot;
            if (UseDataFence)
                ReadDataFence();
            CGenericGameStorage::LoadDataFromWorkBuffer(&slot, 4);
            m_pObject = (CEntity *)GetPoolVehicle(slot);
            break;
        }
        case ENTITY_TYPE_OBJECT:
        {
            int slot;
            if (UseDataFence)
                ReadDataFence();
            CGenericGameStorage::LoadDataFromWorkBuffer(&slot, 4);
            m_pObject = (CEntity *)GetPoolObj(slot);
            break;
        }
        }
        CTask *task = new CTaskComplexWalkRoundObject(m_iMoveState, m_vTargetPos, m_pObject);
        return task;
    }
private:
    float ComputeRoute(CPed *pPed);
    CTask *CreateRouteTask(const CPed *pPed) const;
    CTask *CreateSubTask(const int iSubTaskType, const CPed *pPed) const;
};

class CTaskComplexMoveBackAndJump : public CTaskComplex
{
public:
    CTaskComplexMoveBackAndJump();
    virtual ~CTaskComplexMoveBackAndJump();  // vtable 0
    virtual CTask *Clone() const { return new CTaskComplexMoveBackAndJump(); }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_MOVE_BACK_AND_JUMP; }  // vtable 5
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
        if (GetTaskType() == CTaskTypes::TASK_COMPLEX_MOVE_BACK_AND_JUMP)
        {
        }
        else
            ClassSerializeError(CTaskTypes::TASK_COMPLEX_MOVE_BACK_AND_JUMP, GetTaskType());
    }
    static CTask *CreateTask()
    {
        CTask *task = new CTaskComplexMoveBackAndJump();
        return task;
    }
private:
    CTask *CreateSubTask(const int iSubTaskType) const;
};

class CTaskComplexEvasiveCower : public CTaskComplex
{
    CVector m_vMoveDir;
    CEntity *m_pTargetEntity;
public:
    CTaskComplexEvasiveCower(CEntity *, const CVector &);
    virtual ~CTaskComplexEvasiveCower();  // vtable 0
    virtual CTask *Clone() const { return new CTaskComplexEvasiveCower(m_pTargetEntity, m_vMoveDir); }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_EVASIVE_COWER; }  // vtable 5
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
        if (GetTaskType() == CTaskTypes::TASK_COMPLEX_EVASIVE_COWER)
        {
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
            CGenericGameStorage::SaveDataToWorkBuffer(&m_vMoveDir, 12);
        }
        else
            ClassSerializeError(CTaskTypes::TASK_COMPLEX_EVASIVE_COWER, GetTaskType());
    }
    static CTask *CreateTask()
    {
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
        CVector m_vMoveDir;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_vMoveDir, sizeof(m_vMoveDir));
        CTask *task = new CTaskComplexEvasiveCower(m_pTargetEntity, m_vMoveDir);
        return task;
    }
private:
    CTask *CreateSubTask(const int iSubTaskType) const;
    float ComputeTargetHeading() const;
};

class CTaskComplexDiveFromAttachedEntityAndGetUp : public CTaskComplexEvasiveDiveAndGetUp
{
public:
    CTaskComplexDiveFromAttachedEntityAndGetUp(const int iUnconsciousTime)
        : CTaskComplexEvasiveDiveAndGetUp(NULL, iUnconsciousTime, CVector(0.0f, 0.0f, 0.0f), true)
    {
    }
    virtual ~CTaskComplexDiveFromAttachedEntityAndGetUp() {}  // vtable 0
    virtual CTask *Clone() const
    {
        return new CTaskComplexDiveFromAttachedEntityAndGetUp(m_iUnconsciousTime);
    }  // vtable 2
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_COMPLEX_DIVE_FROM_ATTACHED_ENTITY_AND_GET_UP;
    }  // vtable 5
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
        if (GetTaskType() == CTaskTypes::TASK_COMPLEX_DIVE_FROM_ATTACHED_ENTITY_AND_GET_UP)
        {
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_iUnconsciousTime, 4);
        }
        else
            ClassSerializeError(CTaskTypes::TASK_COMPLEX_DIVE_FROM_ATTACHED_ENTITY_AND_GET_UP, GetTaskType());
    }
    static CTask *CreateTask()
    {
        int m_iUnconsciousTime;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_iUnconsciousTime, sizeof(m_iUnconsciousTime));
        CTask *task = new CTaskComplexDiveFromAttachedEntityAndGetUp(m_iUnconsciousTime);
        return task;
    }
};

class CTaskComplexWalkRoundFire : public CTaskComplex
{
public:
    static const float ms_fFireRadius;
private:
    const int m_iMoveState;
    CVector m_vFirePos;
    float m_fFireRadius;
    CVector m_vTarget;
    CVector m_vStartPos;
public:
    CTaskComplexWalkRoundFire(const int, const CVector &, const float, const CVector &);
    virtual ~CTaskComplexWalkRoundFire();  // vtable 0
    virtual CTask *Clone() const
    {
        return new CTaskComplexWalkRoundFire(m_iMoveState, m_vFirePos, m_fFireRadius, m_vTarget);
    }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_WALK_ROUND_FIRE; }  // vtable 5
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
        if (GetTaskType() == CTaskTypes::TASK_COMPLEX_WALK_ROUND_FIRE)
        {
            {
                int ms = m_iMoveState;
                if (UseDataFence)
                    AddDataFence();
                CGenericGameStorage::SaveDataToWorkBuffer(&ms, 4);
            }
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_vFirePos, 12);
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_fFireRadius, 4);
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_vTarget, 12);
        }
        else
            ClassSerializeError(CTaskTypes::TASK_COMPLEX_WALK_ROUND_FIRE, GetTaskType());
    }
    static CTask *CreateTask()
    {
        int m_iMoveState;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_iMoveState, 4);
        CVector m_vFirePos;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_vFirePos, sizeof(m_vFirePos));
        float m_fFireRadius;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_fFireRadius, 4);
        CVector m_vTarget;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_vTarget, sizeof(m_vTarget));
        CTask *task = new CTaskComplexWalkRoundFire(m_iMoveState, m_vFirePos, m_fFireRadius, m_vTarget);
        return task;
    }
private:
    void ComputeDetourTarget(const CPed &ped, CVector &vDetourTarget);
};

inline CVehicle *CTaskComplexHitPedWithCar::GetVehicle() const
{
    return m_pVehicle;
}

inline const CVehicle *CTaskComplexWalkRoundCar::GetVehicle() const
{
    return m_pVehicle;
}

inline const int CTaskComplexWalkRoundCar::GetDirectionGoingRoundCar()
{
    return m_iDirectionGoingRoundCar;
}
