#pragma once

#include "../Control/Route.h"
#include "../Control/pathfind.h"
#include "../Core/Endianness.h"
#include "../Core/dma.h"
#include "../Maths/Vector.h"
#include "../Peds/Ped.h"
#include "Task.h"
#include "TaskAnims.h"
#include "TaskTimer.h"
#include "TaskTypes.h"
#include "../Core/Entity.h"
#include "../SaveLoad/GenericGameStorage.h"

class CColSphere;
class CEntity;
class CEntryExit;
class CEvent;
class CNodeAddress;
class CNodeRoute;
class CObject;
class CPatrolRoute;
class CPed;
class CPedAttractor;
class CPointRoute;
class CTask;
class CTaskComplexWander;
class CTaskSimpleGoToPoint;
class CVector;
class CVehicle;

// savegame_overlay.cpp
void ClassSerializeError(int expected, int actual);
CPed *GetPoolPed(int slot);
CVehicle *GetPoolVehicle(int slot);
CObject *GetPoolObj(int slot);
int GettPoolPedRef(CPed *ped);
int GettPoolVehicleRef(CVehicle *vehicle);
int GettPoolObjRef(CObject *object);

class CTaskSimpleGoTo : public CTaskSimple
{
    // CEventPotentialWalkIntoVehicle::AffectsPed reads m_vTarget without an inline getter (guessed)
    friend class CEventPotentialWalkIntoVehicle;
public:
    static const float ms_fTargetRadius;
protected:
    int m_iMoveState;
    CVector m_vTarget;
    float m_fTargetRadius;
    uint8 m_TargetSideFlags : 4;
    uint8 m_bDoingIK : 1;
    uint8 m_bNewTarget : 1;
public:
    CTaskSimpleGoTo(const int, const CVector &, const float);
    virtual ~CTaskSimpleGoTo();  // vtable 0
    void SetTarget(const CVector &vTarget, const float fTargetRadius, const bool bForce)
    {
        if (bForce || m_vTarget != vTarget || m_fTargetRadius != fTargetRadius)
        {
            m_vTarget = vTarget;
            m_fTargetRadius = fTargetRadius;
            m_TargetSideFlags = 0;
            m_bNewTarget = true;
        }
    }
    void SetTargetRadius(float r) { m_fTargetRadius = r; }
    void SetMoveState(const int iMoveState) { m_iMoveState = iMoveState; }
    const CVector &GetTarget() const { return m_vTarget; }
    float GetTargetRadius() const { return m_fTargetRadius; }
    int GetMoveState() const { return m_iMoveState; }
    uint8 GetTargetSideFlags() { return m_TargetSideFlags; }
    void SetTargetSideFlags(uint8 sf) { m_TargetSideFlags = sf; }
protected:
    bool HasCircledTarget(CPed *pPed);
    void SetUpIK(CPed *pPed);
    void QuitIK(CPed *pPed);
};

class CTaskSimpleGoToPoint : public CTaskSimpleGoTo
{
    uint8 m_bSlowSmoothlyApproachTarget : 1;
    uint8 m_bAborting : 1;
    uint8 m_bSuccessful : 1;
    uint8 m_bMustOverShootTarget : 1;
    uint8 m_bDontCompleteThisFrame : 1;
    CVector m_vLastPedPos;
public:
    CTaskSimpleGoToPoint(const int, const CVector &, const float, const bool, const bool);
    virtual ~CTaskSimpleGoToPoint();  // vtable 0
    virtual CTask *Clone() const
    {
        return new CTaskSimpleGoToPoint(m_iMoveState, m_vTarget, m_fTargetRadius, m_bSlowSmoothlyApproachTarget,
                                        m_bMustOverShootTarget);
    }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_GO_TO_POINT; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual bool ProcessPed(CPed *pPed);  // vtable 9
    bool WasTaskSuccessful() { return m_bSuccessful; }
    void SetMustOverShootTarget(const bool);
    bool GetMustOverShootTarget();
    void SetDontCompleteThisFrame() { m_bDontCompleteThisFrame = true; }
};

class CTaskSimpleAchieveHeading : public CTaskSimple
{
public:
    static const float ms_fHeadingChangeRateFrac;
    static const float ms_fHeadingTolerance;
private:
    float m_fDesiredHeading;
    float m_fHeadingChangeRateFrac;
    float m_fHeadingTolerance;
    uint8 m_bDoingIK : 1;
public:
    CTaskSimpleAchieveHeading(const float, const float, const float);
    virtual ~CTaskSimpleAchieveHeading();  // vtable 0
    virtual CTask *Clone() const
    {
        return new CTaskSimpleAchieveHeading(m_fDesiredHeading, m_fHeadingChangeRateFrac, m_fHeadingTolerance);
    }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_ACHIEVE_HEADING; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual bool ProcessPed(CPed *pPed);  // vtable 9
    void SetHeading(const float fDesiredHeading, const float fHeadingChangeRateFrac, const float fHeadingTolerance,
                    const bool bForce)
    {
        if (bForce || m_fDesiredHeading != fDesiredHeading || m_fHeadingChangeRateFrac != fHeadingChangeRateFrac ||
            m_fHeadingTolerance != fHeadingTolerance)
        {
            m_fDesiredHeading = fDesiredHeading;
            m_fHeadingChangeRateFrac = fHeadingChangeRateFrac;
            m_fHeadingTolerance = fHeadingTolerance;
        }
    }
    virtual void Serialize()
    {
        {
            int taskType = GetTaskType();
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&taskType, 4);
        }
        if (GetTaskType() == CTaskTypes::TASK_SIMPLE_ACHIEVE_HEADING)
        {
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_fDesiredHeading, 4);
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_fHeadingChangeRateFrac, 4);
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_fHeadingTolerance, 4);
        }
        else
            ClassSerializeError(CTaskTypes::TASK_SIMPLE_ACHIEVE_HEADING, GetTaskType());
    }  // vtable 8
    static CTask *CreateTask()
    {
        float m_fDesiredHeading;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_fDesiredHeading, sizeof(m_fDesiredHeading));
        float m_fHeadingChangeRateFrac;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_fHeadingChangeRateFrac, sizeof(m_fHeadingChangeRateFrac));
        float m_fHeadingTolerance;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_fHeadingTolerance, sizeof(m_fHeadingTolerance));
        CTask *task = new CTaskSimpleAchieveHeading(m_fDesiredHeading, m_fHeadingChangeRateFrac, m_fHeadingTolerance);
        return task;
    }
private:
    void SetUpIK(CPed *pPed);
    void QuitIK(CPed *pPed);
};

class CTaskComplexGoToPointAiming : public CTaskComplex
{
public:
    static const float ms_fTargetRadius;
    static const float ms_fSlowDownDistance;
protected:
    int m_iMoveState;
    CEntity *m_pAimEntity;
    CVector m_vecAimPos;
    CVector m_vecMovePos;
    float m_fMoveTargetRadius;
    float m_fSlowDownDistance;
    uint8 m_bNewTarget : 1;
public:
    CTaskComplexGoToPointAiming(const int, const CVector &, CEntity *, CVector, const float, const float);
    virtual ~CTaskComplexGoToPointAiming();  // vtable 0
    virtual CTask *Clone() const
    {
        return new CTaskComplexGoToPointAiming(m_iMoveState, m_vecMovePos, m_pAimEntity, m_vecAimPos,
                                               m_fMoveTargetRadius, m_fSlowDownDistance);
    }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_GO_TO_POINT_AIMING; }  // vtable 5
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
    void SetTarget(const CVector &vTarget, const float fTargetRadius, const float fSlowDownDistance, const bool bForce)
    {
        if (bForce || m_vecMovePos != vTarget || m_fMoveTargetRadius != fTargetRadius ||
            m_fSlowDownDistance != fSlowDownDistance)
        {
            m_vecMovePos = vTarget;
            m_fMoveTargetRadius = fTargetRadius;
            m_fSlowDownDistance = fSlowDownDistance;
            m_bNewTarget = true;
        }
    }
    void SetMoveState(const int);
    int GetMoveState() const;
    virtual void Serialize()
    {
        {
            int taskType = GetTaskType();
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&taskType, 4);
        }
        if (GetTaskType() == CTaskTypes::TASK_COMPLEX_GO_TO_POINT_AIMING)
        {
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_iMoveState, 4);
            if (m_pAimEntity)
            {
                {
                    int entType = m_pAimEntity->GetType();
                    if (UseDataFence)
                        AddDataFence();
                    CGenericGameStorage::SaveDataToWorkBuffer(&entType, 4);
                }
                if (m_pAimEntity->GetIsTypePed())
                {
                    int slot = GettPoolPedRef((CPed *)m_pAimEntity);
                    if (UseDataFence)
                        AddDataFence();
                    CGenericGameStorage::SaveDataToWorkBuffer(&slot, 4);
                }
                else if (m_pAimEntity->GetIsTypeVehicle())
                {
                    int slot = GettPoolVehicleRef((CVehicle *)m_pAimEntity);
                    if (UseDataFence)
                        AddDataFence();
                    CGenericGameStorage::SaveDataToWorkBuffer(&slot, 4);
                }
                else if (m_pAimEntity->GetIsTypeObject())
                {
                    int slot = GettPoolObjRef((CObject *)m_pAimEntity);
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
            CGenericGameStorage::SaveDataToWorkBuffer(&m_vecAimPos, sizeof(CVector));
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_vecMovePos, sizeof(CVector));
        }
        else
            ClassSerializeError(CTaskTypes::TASK_COMPLEX_GO_TO_POINT_AIMING, GetTaskType());
    }  // vtable 8
    static CTask *CreateTask()
    {
        int m_iMoveState;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_iMoveState, sizeof(m_iMoveState));
        CEntity *m_pAimEntity = NULL;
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
            m_pAimEntity = GetPoolPed(slot);
            break;
        }
        case ENTITY_TYPE_VEHICLE:
        {
            int slot;
            if (UseDataFence)
                ReadDataFence();
            CGenericGameStorage::LoadDataFromWorkBuffer(&slot, sizeof(slot));
            m_pAimEntity = (CEntity *)GetPoolVehicle(slot);
            break;
        }
        case ENTITY_TYPE_OBJECT:
        {
            int slot;
            if (UseDataFence)
                ReadDataFence();
            CGenericGameStorage::LoadDataFromWorkBuffer(&slot, sizeof(slot));
            m_pAimEntity = (CEntity *)GetPoolObj(slot);
            break;
        }
        }
        CVector m_vecAimPos;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_vecAimPos, sizeof(m_vecAimPos));
        CVector m_vecMovePos;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_vecMovePos, sizeof(m_vecMovePos));
        CTask *task = new CTaskComplexGoToPointAiming(m_iMoveState, m_vecMovePos, m_pAimEntity, m_vecAimPos,
                                                      CTaskComplexGoToPointAiming::ms_fTargetRadius,
                                                      CTaskComplexGoToPointAiming::ms_fSlowDownDistance);
        return task;
    }
private:
    CTask *CreateSubTask(const int iSubTaskType) const;
};

class CTaskComplexGoToPointShooting : public CTaskComplexGoToPointAiming
{
public:
    CTaskComplexGoToPointShooting(const int, const CVector &, CEntity *, CVector, const float, const float);
    virtual ~CTaskComplexGoToPointShooting() {}  // vtable 0
    virtual CTask *Clone() const
    {
        return new CTaskComplexGoToPointShooting(m_iMoveState, m_vecMovePos, m_pAimEntity, m_vecAimPos,
                                                 m_fMoveTargetRadius, m_fSlowDownDistance);
    }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_GO_TO_POINT_SHOOTING; }  // vtable 5
    virtual void Serialize()
    {
        {
            int taskType = GetTaskType();
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&taskType, 4);
        }
        if (GetTaskType() == CTaskTypes::TASK_COMPLEX_GO_TO_POINT_SHOOTING)
        {
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_iMoveState, 4);
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_vecMovePos, sizeof(CVector));
            if (m_pAimEntity)
            {
                {
                    int entType = m_pAimEntity->GetType();
                    if (UseDataFence)
                        AddDataFence();
                    CGenericGameStorage::SaveDataToWorkBuffer(&entType, 4);
                }
                if (m_pAimEntity->GetIsTypePed())
                {
                    int slot = GettPoolPedRef((CPed *)m_pAimEntity);
                    if (UseDataFence)
                        AddDataFence();
                    CGenericGameStorage::SaveDataToWorkBuffer(&slot, 4);
                }
                else if (m_pAimEntity->GetIsTypeVehicle())
                {
                    int slot = GettPoolVehicleRef((CVehicle *)m_pAimEntity);
                    if (UseDataFence)
                        AddDataFence();
                    CGenericGameStorage::SaveDataToWorkBuffer(&slot, 4);
                }
                else if (m_pAimEntity->GetIsTypeObject())
                {
                    int slot = GettPoolObjRef((CObject *)m_pAimEntity);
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
            CGenericGameStorage::SaveDataToWorkBuffer(&m_vecAimPos, sizeof(CVector));
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_fMoveTargetRadius, 4);
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_fSlowDownDistance, 4);
        }
        else
            ClassSerializeError(CTaskTypes::TASK_COMPLEX_GO_TO_POINT_SHOOTING, GetTaskType());
    }  // vtable 8
    static CTask *CreateTask()
    {
        int m_iMoveState;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_iMoveState, sizeof(m_iMoveState));
        CVector m_vecMovePos;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_vecMovePos, sizeof(m_vecMovePos));
        CEntity *m_pAimEntity = NULL;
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
            m_pAimEntity = GetPoolPed(slot);
            break;
        }
        case ENTITY_TYPE_VEHICLE:
        {
            int slot;
            if (UseDataFence)
                ReadDataFence();
            CGenericGameStorage::LoadDataFromWorkBuffer(&slot, sizeof(slot));
            m_pAimEntity = (CEntity *)GetPoolVehicle(slot);
            break;
        }
        case ENTITY_TYPE_OBJECT:
        {
            int slot;
            if (UseDataFence)
                ReadDataFence();
            CGenericGameStorage::LoadDataFromWorkBuffer(&slot, sizeof(slot));
            m_pAimEntity = (CEntity *)GetPoolObj(slot);
            break;
        }
        }
        CVector m_vecAimPos;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_vecAimPos, sizeof(m_vecAimPos));
        float m_fMoveTargetRadius;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_fMoveTargetRadius, sizeof(m_fMoveTargetRadius));
        float m_fSlowDownDistance;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_fSlowDownDistance, sizeof(m_fSlowDownDistance));
        CTask *task = new CTaskComplexGoToPointShooting(m_iMoveState, m_vecMovePos, m_pAimEntity, m_vecAimPos,
                                                        m_fMoveTargetRadius, m_fSlowDownDistance);
        return task;
    }
};

class CTaskComplexGoToPointAndStandStill : public CTaskComplex
{
public:
    static const float ms_fTargetRadius;
    static const float ms_fSlowDownDistance;
protected:
    int m_iMoveState;
    CVector m_vTarget;
    float m_fTargetRadius;
    float m_fSlowDownDistance;
    uint8 m_bMustOverShootTarget : 1;
    uint8 m_bStopExactly : 1;
    uint8 m_bNewTarget : 1;
    uint8 m_bTrackingEntity : 1;
    uint8 m_bWasSuccessful : 1;
public:
    CTaskComplexGoToPointAndStandStill(const int, const CVector &, const float, const float, const bool, const bool);
    virtual ~CTaskComplexGoToPointAndStandStill();  // vtable 0
    virtual CTask *Clone() const
    {
        return new CTaskComplexGoToPointAndStandStill(m_iMoveState, m_vTarget, m_fTargetRadius, m_fSlowDownDistance,
                                                      m_bMustOverShootTarget, m_bStopExactly);
    }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_GO_TO_POINT_AND_STAND_STILL; }  // vtable 5
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
    void SetTarget(const CVector &vTarget, const float fTargetRadius = ms_fTargetRadius,
                   const float fSlowDownDistance = ms_fSlowDownDistance, const bool bForce = false)
    {
        if (bForce || m_vTarget != vTarget || m_fSlowDownDistance != fSlowDownDistance)
        {
            m_vTarget = vTarget;
            m_fTargetRadius = fTargetRadius;
            m_fSlowDownDistance = fSlowDownDistance;
            m_bNewTarget = true;
        }
    }
    const CVector &GetTarget() const { return m_vTarget; }
    void SetMoveState(const int iMoveState) { m_iMoveState = iMoveState; }
    int GetMoveState() const { return m_iMoveState; }
    void SetMustOverShootTarget(const bool);
    bool GetMustOverShootTarget();
    void SetTrackingEntity(bool b) { m_bTrackingEntity = b; }
    void SelectMoveState(CTaskSimpleGoToPoint *pGoToPoint, CPed *pPed, float fRunDistance, float fSprintDistance) const;
    bool WasTaskSuccessful() { return m_bWasSuccessful; }
    virtual void Serialize()
    {
        {
            int taskType = GetTaskType();
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&taskType, 4);
        }
        if (GetTaskType() == CTaskTypes::TASK_COMPLEX_GO_TO_POINT_AND_STAND_STILL)
        {
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_iMoveState, 4);
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_vTarget, sizeof(CVector));
            {
                float tmp = m_fTargetRadius;
                if (UseDataFence)
                    AddDataFence();
                CGenericGameStorage::SaveDataToWorkBuffer(&tmp, 4);
            }
            {
                float tmp = m_fSlowDownDistance;
                if (UseDataFence)
                    AddDataFence();
                CGenericGameStorage::SaveDataToWorkBuffer(&tmp, 4);
            }
        }
        else
            ClassSerializeError(CTaskTypes::TASK_COMPLEX_GO_TO_POINT_AND_STAND_STILL, GetTaskType());
    }  // vtable 8
    static CTask *CreateTask()
    {
        int m_iMoveState;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_iMoveState, sizeof(m_iMoveState));
        CVector m_vTarget;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_vTarget, sizeof(m_vTarget));
        float m_fTargetRadius;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_fTargetRadius, sizeof(m_fTargetRadius));
        float m_fSlowDownDistance;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_fSlowDownDistance, sizeof(m_fSlowDownDistance));
        CTask *task = new CTaskComplexGoToPointAndStandStill(m_iMoveState, m_vTarget, m_fTargetRadius,
                                                             m_fSlowDownDistance, false, false);
        return task;
    }
protected:
    CTask *CreateSubTask(const int iSubTaskType, CPed *pPed) const;
};

class CTaskComplexGoToPointAndStandStillTimed : public CTaskComplexGoToPointAndStandStill
{
public:
    static const int ms_iTime;
private:
    int m_iTime;
    CTaskTimer m_timer;
public:
    CTaskComplexGoToPointAndStandStillTimed(const int, const CVector &, const float, const float, const int);
    virtual ~CTaskComplexGoToPointAndStandStillTimed();  // vtable 0
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual CTask *Clone() const
    {
        return new CTaskComplexGoToPointAndStandStillTimed(m_iMoveState, m_vTarget, m_fTargetRadius,
                                                           m_fSlowDownDistance, m_iTime);
    }  // vtable 2
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
    virtual void StopTimer(const CEvent *pEvent);  // vtable 6
};

class CTaskComplexGoToPointUntilCollisionAndStandStill : public CTaskComplexGoToPointAndStandStill
{
public:
    CTaskComplexGoToPointUntilCollisionAndStandStill(const int iMoveState, const CVector &vTarget,
                                                     const float fTargetRadius, const float fSlowDownDistance)
        : CTaskComplexGoToPointAndStandStill(iMoveState, vTarget, fTargetRadius, fSlowDownDistance, false, false)
    {
    }
    virtual ~CTaskComplexGoToPointUntilCollisionAndStandStill() {}  // vtable 0
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual CTask *Clone() const
    {
        return new CTaskComplexGoToPointUntilCollisionAndStandStill(m_iMoveState, m_vTarget, m_fTargetRadius,
                                                                    m_fSlowDownDistance);
    }  // vtable 2
};

class CTaskComplexGoToPointAndStandStillAndAchieveHeading : public CTaskComplex
{
    int m_iMoveState;
    CVector m_vTarget;
    float m_fTargetRadius;
    float m_fDesiredHeading;
    float m_fHeadingChangeRateFrac;
    float m_fHeadingTolerance;
    uint8 m_bNewTarget : 1;
public:
    CTaskComplexGoToPointAndStandStillAndAchieveHeading(const int, const CVector &, const float, const float,
                                                        const float, const float);
    virtual ~CTaskComplexGoToPointAndStandStillAndAchieveHeading();  // vtable 0
    virtual CTask *Clone() const
    {
        return new CTaskComplexGoToPointAndStandStillAndAchieveHeading(
            m_iMoveState, m_vTarget, m_fDesiredHeading, m_fTargetRadius, m_fHeadingChangeRateFrac, m_fHeadingTolerance);
    }  // vtable 2
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_COMPLEX_GO_TO_POINT_AND_STAND_STILL_AND_ACHIEVE_HEADING;
    }  // vtable 5
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
    void SetTargetAndHeading(const CVector &vTarget, const float fTargetRadius, const float fDesiredHeading,
                             const float fHeadingChangeRateFrac, const float fHeadingTolerance, const bool bForce)
    {
        if (bForce || m_vTarget != vTarget || m_fTargetRadius != fTargetRadius ||
            m_fDesiredHeading != fDesiredHeading || m_fHeadingChangeRateFrac != fHeadingChangeRateFrac ||
            m_fHeadingTolerance != fHeadingTolerance)
        {
            m_vTarget = vTarget;
            m_fTargetRadius = fTargetRadius;
            m_fDesiredHeading = fDesiredHeading;
            m_fHeadingChangeRateFrac = fHeadingChangeRateFrac;
            m_fHeadingTolerance = fHeadingTolerance;
            m_bNewTarget = true;
        }
    }
    void SetMoveState(const int);
    virtual void Serialize()
    {
        {
            int taskType = GetTaskType();
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&taskType, 4);
        }
        if (GetTaskType() == CTaskTypes::TASK_COMPLEX_GO_TO_POINT_AND_STAND_STILL_AND_ACHIEVE_HEADING)
        {
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_iMoveState, 4);
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_vTarget, sizeof(CVector));
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_fDesiredHeading, 4);
        }
        else
            ClassSerializeError(CTaskTypes::TASK_COMPLEX_GO_TO_POINT_AND_STAND_STILL_AND_ACHIEVE_HEADING,
                                GetTaskType());
    }  // vtable 8
    static CTask *CreateTask()
    {
        int m_iMoveState;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_iMoveState, sizeof(m_iMoveState));
        CVector m_vTarget;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_vTarget, sizeof(m_vTarget));
        float m_fDesiredHeading;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_fDesiredHeading, sizeof(m_fDesiredHeading));
        CTask *task = new CTaskComplexGoToPointAndStandStillAndAchieveHeading(
            m_iMoveState, m_vTarget, m_fDesiredHeading, CTaskSimpleGoTo::ms_fTargetRadius,
            CTaskSimpleAchieveHeading::ms_fHeadingChangeRateFrac, CTaskSimpleAchieveHeading::ms_fHeadingTolerance);
        return task;
    }
private:
    CTask *CreateSubTask(const int iSubTaskType);
};

class CTaskComplexFollowPointRoute : public CTaskComplex
{
public:
    // m_iMode's values (the DWARF's anonymous enum, TaskGoTo.h:629): follow the route once, there and back once,
    // there and back for ever, or round in a loop
    enum
    {
        TICKET_SINGLE,
        TICKET_RETURN,
        TICKET_SEASON,
        TICKET_LOOP,
    };
    static const float ms_fTargetRadius;
    static const float ms_fSlowDownDistance;
    static CPointRoute ms_pointRoute;
private:
    int m_iMode;
    int m_iRouteTraversals;
    int m_iMoveState;
    float m_fTargetRadius;
    float m_fSlowDownDistance;
    CPointRoute *m_pRoute;
    int m_iProgress;
    uint32 m_bMustOvershootTarget : 1;
    uint32 m_bNewRoute : 1;
    uint32 m_bStandStillAfterMove : 1;
    uint32 m_bUseBlending : 1;
    uint32 m_bWillSlowDown : 1;
    uint32 m_bSlowingDown : 1;
    uint32 m_bSpeedingUp : 1;
    float m_SpeedDecreaseDistance;
    float m_SpeedIncreaseDistance;
    float m_SpeedDecreaseAmt;
    float m_SpeedIncreaseAmt;
public:
    CTaskComplexFollowPointRoute(const int, const CPointRoute &, const int, const float, const float, const bool,
                                 const bool, const bool);
    virtual ~CTaskComplexFollowPointRoute();  // vtable 0
    virtual CTask *Clone() const
    {
        return new CTaskComplexFollowPointRoute(m_iMoveState, *m_pRoute, m_iMode, m_fTargetRadius, m_fSlowDownDistance,
                                                m_bMustOvershootTarget, m_bUseBlending, m_bStandStillAfterMove);
    }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_FOLLOW_POINT_ROUTE; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
    void SetRoute(const CPointRoute &route, const float fTargetRadius, const float fSlowDownDistance,
                  const bool bForce);
    virtual void Serialize()  // vtable 8
    {
        {
            int taskType = GetTaskType();
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&taskType, 4);
        }
        if (CTaskTypes::TASK_COMPLEX_FOLLOW_POINT_ROUTE == GetTaskType())
        {
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_iMoveState, 4);
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(m_pRoute, sizeof(CPointRoute));
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_iMode, 4);
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_fTargetRadius, 4);
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_fSlowDownDistance, 4);
            {
                bool bMustOvershootTarget = m_bMustOvershootTarget;
                if (UseDataFence)
                    AddDataFence();
                CGenericGameStorage::SaveDataToWorkBuffer(&bMustOvershootTarget, 1);
            }
            {
                bool bUseBlending = m_bUseBlending;
                if (UseDataFence)
                    AddDataFence();
                CGenericGameStorage::SaveDataToWorkBuffer(&bUseBlending, 1);
            }
            {
                bool bStandStillAfterMove = m_bStandStillAfterMove;
                if (UseDataFence)
                    AddDataFence();
                CGenericGameStorage::SaveDataToWorkBuffer(&bStandStillAfterMove, 1);
            }
        }
        else
            ClassSerializeError(CTaskTypes::TASK_COMPLEX_FOLLOW_POINT_ROUTE, GetTaskType());
    }
    static CTask *CreateTask()
    {
        int iMoveState;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&iMoveState, sizeof(iMoveState));
        if (UseDataFence)
            ReadDataFence();
        CPointRoute pRoute;
        CGenericGameStorage::LoadDataFromWorkBuffer(&pRoute, sizeof(pRoute));
        int m_iMode;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_iMode, sizeof(m_iMode));
        float m_fTargetRadius;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_fTargetRadius, sizeof(m_fTargetRadius));
        float m_fSlowDownDistance;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_fSlowDownDistance, sizeof(m_fSlowDownDistance));
        bool m_bMustOvershootTarget;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_bMustOvershootTarget, sizeof(m_bMustOvershootTarget));
        bool m_bUseBlending;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_bUseBlending, sizeof(m_bUseBlending));
        bool m_bStandStillAfterMove;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_bStandStillAfterMove, sizeof(m_bStandStillAfterMove));
        CTask *task =
            new CTaskComplexFollowPointRoute(iMoveState, pRoute, m_iMode, m_fTargetRadius, m_fSlowDownDistance,
                                             m_bMustOvershootTarget, m_bUseBlending, m_bStandStillAfterMove);
        return task;
    }
private:
    int GetSubTaskType();
    CTask *CreateSubTask(const int iTaskType, CPed *pPed);
    int CalcGoToTaskType(CPed *pPed, int iSubTaskType);
    float CalcBlendRatio(CPed *ped, bool slowing);
    CVector GetLastWaypoint(CPed *ped);
    CVector GetNextWaypoint(CPed *ped);
};

class CTaskComplexFollowNodeRoute : public CTaskComplex
{
public:
    static const float ms_fTargetRadius;
    static const float ms_fSlowDownDistance;
    static const float ms_fFollowNodeThresholdHeightChange;
    static const int ms_iDefaultTime;
protected:
    CVector m_vTarget;
    int m_iMoveState;
    float m_fTargetRadius;
    float m_fSlowDownDistance;
    float m_fFollowNodeThresholdHeightChange;
    CNodeAddress m_startNode;
    CNodeRoute *m_pNodeRoute;
    CPointRoute *m_pPointRoute;
    CNodeAddress m_CurrentNode;
    int m_iProgress;
    int m_iTime;
    CTaskTimer m_timer;
    uint32 m_bKeepNodesHeadingAwayFromTarget : 1;
    uint32 m_bLastRoutePointIsTarget : 1;
    uint32 m_bNewTarget : 1;
    uint32 m_bUseBlending : 1;
    uint32 m_bWillSlowDown : 1;
    uint32 m_bSlowingDown : 1;
    uint32 m_bSpeedingUp : 1;
    float m_SpeedDecreaseDistance;
    float m_SpeedIncreaseDistance;
    float m_SpeedDecreaseAmt;
    float m_SpeedIncreaseAmt;
public:
    CTaskComplexFollowNodeRoute(const int, const CVector &, const float, const float, const float, const bool,
                                const int, const bool);
    virtual ~CTaskComplexFollowNodeRoute();  // vtable 0
    virtual CTask *Clone() const
    {
        CTaskComplexFollowNodeRoute *p = new CTaskComplexFollowNodeRoute(
            m_iMoveState, m_vTarget, m_fTargetRadius, m_fSlowDownDistance, m_fFollowNodeThresholdHeightChange,
            m_bKeepNodesHeadingAwayFromTarget, m_iTime, m_bUseBlending);
        p->SetStartNode(m_startNode);
        return p;
    }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_FOLLOW_NODE_ROUTE; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
    virtual void StopTimer(const CEvent *pEvent);  // vtable 6
    int GetProgress();
    int GetRouteSize();
    void SetTarget(const CPed *pPed, const CVector &vTarget, const float fTargetRadius, const float fSlowDownDistance,
                   const float fFollowNodeThresholdHeightChange, const bool bForce);
    void SetStartNode(const CNodeAddress &startNode) { m_startNode = startNode; }
    virtual void Serialize()  // vtable 8
    {
        {
            int taskType = GetTaskType();
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&taskType, 4);
        }
        if (CTaskTypes::TASK_COMPLEX_FOLLOW_NODE_ROUTE == GetTaskType())
        {
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_iMoveState, 4);
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_vTarget, 12);
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_fTargetRadius, 4);
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_fSlowDownDistance, 4);
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_fFollowNodeThresholdHeightChange, 4);
            {
                uint32 keep = m_bKeepNodesHeadingAwayFromTarget;
                if (UseDataFence)
                    AddDataFence();
                CGenericGameStorage::SaveDataToWorkBuffer(&keep, 4);
            }
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_iTime, 4);
            {
                int blend = m_bUseBlending;
                if (UseDataFence)
                    AddDataFence();
                CGenericGameStorage::SaveDataToWorkBuffer(&blend, 4);
            }
        }
        else
            ClassSerializeError(CTaskTypes::TASK_COMPLEX_FOLLOW_NODE_ROUTE, GetTaskType());
    }
    static CTask *CreateTask()
    {
        int m_iMoveState;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_iMoveState, sizeof(m_iMoveState));
        CVector m_vTarget;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_vTarget, sizeof(m_vTarget));
        float m_fTargetRadius;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_fTargetRadius, sizeof(m_fTargetRadius));
        float m_fSlowDownDistance;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_fSlowDownDistance, sizeof(m_fSlowDownDistance));
        float m_fFollowNodeThresholdHeightChange;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_fFollowNodeThresholdHeightChange,
                                                    sizeof(m_fFollowNodeThresholdHeightChange));
        uint32 m_bKeepNodesHeadingAwayFromTarget;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_bKeepNodesHeadingAwayFromTarget,
                                                    sizeof(m_bKeepNodesHeadingAwayFromTarget));
        int m_iTime;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_iTime, sizeof(m_iTime));
        int blend;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&blend, sizeof(blend));
        CTask *task = new CTaskComplexFollowNodeRoute(m_iMoveState, m_vTarget, m_fTargetRadius, m_fSlowDownDistance,
                                                      m_fFollowNodeThresholdHeightChange,
                                                      m_bKeepNodesHeadingAwayFromTarget, m_iTime, blend);
        return task;
    }
protected:
    int CalcGoToTaskType(CPed *pPed, int iSubTaskType);
    float CalcBlendRatio(CPed *ped, bool slowing);
    CVector GetLastWaypoint(CPed *ped);
    CVector GetNextWaypoint(CPed *ped);
    void ComputePathNodes(const CPed *pPed);
    void ComputeRoute();
    bool CanGoStraightThere(const CPed &ped, const CVector &vStart, const CVector &vTarget,
                            const float fFollowNodeThresholdDistance) const;
    static int GetSubTaskType(const int iProgress, const bool bLastRoutePointIsTarget, const CPointRoute &route);
    CTask *CreateSubTask(const int iSubTaskType, CPed *pPed) const;
};

class CTaskComplexWander : public CTaskComplex
{
public:
    // GetWanderType's values (the DWARF's anonymous enum, TaskGoTo.h:898)
    enum
    {
        WANDER_TYPE_STANDARD,
        WANDER_TYPE_COP,
        WANDER_TYPE_MEDIC,
        WANDER_TYPE_CRIMINAL,
        WANDER_TYPE_GANG,
        WANDER_TYPE_SHOP,
        WANDER_TYPE_FLEE,
        WANDER_TYPE_PROSTITUTE,
    };
    static const float ms_fTargetRadius;
    static const int ms_iTrafficLightWaitTime;
    static const int ms_iCrossRoadLookTime;
    static const float ms_fBlockedNodeDistance;
protected:
    int m_iMoveState;
    UINT8 m_iDir;
    float m_targetRadius;
    CNodeAddress m_LastNode;
    CNodeAddress m_NextNode;
    int m_lastUpdateDirFrameCount;
    uint8 m_bWanderSensibly : 1;
private:
    uint8 m_bNewDir : 1;
    uint8 m_bNewNodes : 1;
    uint8 m_bAllNodesBlocked : 1;
public:
    static CTaskComplexWander *GetWanderTaskByPedType(const CPed &ped);
    static CTaskComplexWander *GetWanderTaskByPedType(const int32 pedType);
    CTaskComplexWander(const int, const UINT8, const bool, float);
    virtual ~CTaskComplexWander();  // vtable 0
    virtual CTask *Clone() const = 0;  // vtable 2
    virtual int GetWanderType() const = 0;  // vtable 13
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_WANDER; }  // vtable 5
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
    void SetDir(const int iDir);
    void ContinueFrom(const CTaskComplexWander &taskWander);
    virtual void ScanForStuff(CPed *) = 0;  // vtable 14
    void SetMoveState(const int iMoveState) { m_iMoveState = iMoveState; }
protected:
    virtual void UpdateDir(const CPed *pPed);  // vtable 15
    virtual void UpdatePathNodes(const CPed *pPed, const uint8 iDir, CNodeAddress &lastNode, CNodeAddress &nextNode,
                                 uint8 &iNewDir);  // vtable 16
    void ComputeTargetPos(const CPed *pPed, CVector &vTargetPos, const CNodeAddress &nextNode) const;
private:
    bool ValidNodes() const;
    float ComputeTargetHeading(const CPed *pPed) const;
    void ScanForBlockedNodes(CPed *pPed);
    bool ScanForBlockedNode(CPed *pPed, const CNodeAddress &nextNode) const;
    bool ScanForBlockedNode(const CVector &vTarget, const CEntity *pBlockEntity) const;
    CTask *CreateSubTask(const CPed *pPed, const int iSubTaskType);
};

class CTaskComplexAvoidOtherPedWhileWandering : public CTaskComplex
{
public:
    static const float ms_fPedAvoidRadius;
    static const int ms_iPeriod;
private:
    CPed *m_pOtherPed;
    CVector m_vStartPoint;
    CVector m_vTarget;
    CVector m_vDetourTarget;
    CVector m_vNewTarget;
    CTaskTimer m_Timer;
    CTaskTimer m_DontQuitYetTimer;
    int m_iMoveState;
    uint8 m_bDoingIK : 1;
    uint8 m_bWantsToQuit : 1;
    uint8 m_bMovingTarget : 1;
public:
    CTaskComplexAvoidOtherPedWhileWandering(CPed *, const CVector &, const int);
    virtual ~CTaskComplexAvoidOtherPedWhileWandering();  // vtable 0
    virtual CTask *Clone() const
    {
        // the DWARF's p is a CTask *
        CTask *p = new CTaskComplexAvoidOtherPedWhileWandering(m_pOtherPed, m_vTarget, m_iMoveState);
        if (m_bMovingTarget)
            ((CTaskComplexAvoidOtherPedWhileWandering *)p)->SetMovingTarget();
        return p;
    }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_AVOID_OTHER_PED_WHILE_WANDERING; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
    CPed *GetOtherPed() const { return m_pOtherPed; }
    void SetMovingTarget() { m_bMovingTarget = true; }
    void SetQuitFlag() { m_bWantsToQuit = true; }
    virtual void Serialize()
    {
        {
            int taskType = GetTaskType();
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&taskType, 4);
        }
        // a guard that returns (the DWARF has slot at function scope, so the saves aren't in an if's block)
        if (GetTaskType() != CTaskTypes::TASK_COMPLEX_AVOID_OTHER_PED_WHILE_WANDERING)
        {
            ClassSerializeError(CTaskTypes::TASK_COMPLEX_AVOID_OTHER_PED_WHILE_WANDERING, GetTaskType());
            return;
        }
        int slot = GettPoolPedRef(m_pOtherPed);
        if (UseDataFence)
            AddDataFence();
        CGenericGameStorage::SaveDataToWorkBuffer(&slot, 4);
        if (UseDataFence)
            AddDataFence();
        CGenericGameStorage::SaveDataToWorkBuffer(&m_iMoveState, 4);
        if (UseDataFence)
            AddDataFence();
        CGenericGameStorage::SaveDataToWorkBuffer(&m_vTarget, 12);
    }  // vtable 8
    static CTask *CreateTask()
    {
        int slot;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&slot, sizeof(slot));
        CPed *m_pOtherPed = GetPoolPed(slot);
        int m_iMoveState;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_iMoveState, sizeof(m_iMoveState));
        CVector m_vTarget;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_vTarget, sizeof(m_vTarget));
        CTask *task = new CTaskComplexAvoidOtherPedWhileWandering(m_pOtherPed, m_vTarget, m_iMoveState);
        return task;
    }
private:
    void ComputeAvoidSphere(const CPed &ped, CColSphere &sphere);
    bool ComputeDetourTarget(const CPed &ped);
    bool ComputeDetourTarget(const CPed &ped, CColSphere &sphere);
    bool NearbyPedsInSphere(const CPed &ped, const CColSphere &sphere, CPed **nearbyPeds, CPed **accountedPeds);
    void ComputeSphere(CColSphere &sphere, CPed **accountedPeds);
    void SetUpIK(CPed *pPed);
    void QuitIK(CPed *pPed);
};

class CTaskComplexAvoidEntity : public CTaskComplex
{
public:
    static const float ms_fEntityAvoidRadius;
    static const int ms_iPeriod;
private:
    CEntity *m_pEntity;
    int m_iMoveState;
    CVector m_vStartPoint;
    CVector m_vTarget;
    CVector m_vDetourTarget;
    CVector m_vNewTarget;
    CTaskTimer m_Timer;
    uint8 m_bDoingIK : 1;
public:
    CTaskComplexAvoidEntity(const int, CEntity *, const CVector &);
    virtual ~CTaskComplexAvoidEntity();  // vtable 0
    virtual CTask *Clone() const
    {
        return new CTaskComplexAvoidEntity(m_iMoveState, m_pEntity, m_vTarget);
    }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_AVOID_ENTITY; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
    CEntity *GetEntity() const { return m_pEntity; }
private:
    void ComputeAvoidSphere(const CPed &ped, CColSphere &sphere);
    bool ComputeDetourTarget(const CPed &ped);
    bool ComputeDetourTarget(const CPed &ped, const CColSphere &sphere);
    bool NearbyEntitiesInSphere(const CPed &ped, const CColSphere &sphere, CEntity **nearbyEntities,
                                CEntity **accountedEntities);
    void ComputeSphere(CColSphere &sphere, CEntity **accountedEntities);
    void SetUpIK(CPed *pPed);
    void QuitIK(CPed *pPed);
};

class CTaskComplexWanderStandard : public CTaskComplexWander
{
public:
    static const int ms_iScanPeriod;
    static const float ms_fChatRange;
    static const float ms_fSexyVehicleRange;
    static const int ms_iScanFreeTime;
private:
    CTaskTimer m_timer;
    int m_iMinNextScanTime;
public:
    CTaskComplexWanderStandard(const int iMoveState, const UINT8 iDir, const bool bWanderSensibly = true)
        : CTaskComplexWander(iMoveState, iDir, bWanderSensibly, ms_fTargetRadius),
          m_iMinNextScanTime(0)
    {
    }
    virtual ~CTaskComplexWanderStandard() {}  // vtable 0
    virtual CTask *Clone() const
    {
        return new CTaskComplexWanderStandard(m_iMoveState, m_iDir, m_bWanderSensibly);
    }  // vtable 2
    virtual int GetWanderType() const { return WANDER_TYPE_STANDARD; }  // vtable 13
    virtual void ScanForStuff(CPed *pPed);  // vtable 14
    void SetNextScanTime(int32 time);
private:
    void ScanForEffects(CPed *pPed);
    bool LookForChatPartners(CPed *pPed);
    bool LookForSexyCars(CPed *pPed);
    bool LookForGangMembers(CPed *pPed);
    bool WillChat(const CPed &ped, const CPed &otherPed) const;
    void SetNextMinScanTime(CPed *pPed);
};

class CTaskComplexWanderCop : public CTaskComplexWander
{
public:
    static const int ms_iScanPeriod;
    static const float ms_fCriminalRange;
    static const float ms_fHasslePedRange;
    static const float ms_fCrimeDetectionRange;
    static const int ms_iCriminalScanFreeTime;
    static const int ms_iHasslePedFreeTime;
protected:
    CTask *m_pTaskToPerform;
private:
    CTaskTimer m_timer;
    int m_iMinNextCriminalScanTime;
    int m_iMinNextCrimeScanTime;
    CPed *m_pLastPed;
    CTaskTimer m_pursuitWaitTimer;
public:
    CTaskComplexWanderCop(const int iMoveState, const UINT8 iDir)
        : CTaskComplexWander(iMoveState, iDir, true, ms_fTargetRadius),
          m_pTaskToPerform(NULL),
          m_iMinNextCriminalScanTime(0),
          m_iMinNextCrimeScanTime(0),
          m_pLastPed(NULL)
    {
    }
    // inline: setpieces.o has a weak copy (its D2)
    virtual ~CTaskComplexWanderCop()
    {
        if (m_pTaskToPerform)
            delete m_pTaskToPerform;
    }  // vtable 0
    virtual CTask *Clone() const { return new CTaskComplexWanderCop(m_iMoveState, m_iDir); }  // vtable 2
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
    virtual int GetWanderType() const { return WANDER_TYPE_COP; }  // vtable 13
    virtual void ScanForStuff(CPed *pPed);  // vtable 14
private:
    void LookForCarAlarms(CPed *pPed);
    void LookForStolenCopCars(CPed *pPed);
    bool LookForCriminals(CPed *pPed);
    bool ShouldPursuePlayer(CPed *pPed) const;
};

class CTaskComplexWanderCriminal : public CTaskComplexWander
{
public:
    static const int ms_iScanPeriod;
    static const int ms_iStealCarScanFreeTime;
private:
    CTaskTimer m_timer;
    int m_iMinNextStealCarScanTime;
public:
    CTaskComplexWanderCriminal(const int iMoveState, const UINT8 iDir, const bool bWanderSensibly = true)
        : CTaskComplexWander(iMoveState, iDir, bWanderSensibly, ms_fTargetRadius),
          m_iMinNextStealCarScanTime(0)
    {
    }
    virtual ~CTaskComplexWanderCriminal() {}  // vtable 0
    virtual CTask *Clone() const
    {
        return new CTaskComplexWanderCriminal(m_iMoveState, m_iDir, m_bWanderSensibly);
    }  // vtable 2
    virtual int GetWanderType() const { return WANDER_TYPE_CRIMINAL; }  // vtable 13
    virtual void ScanForStuff(CPed *pPed);  // vtable 14
private:
    void LookForCarsToSteal(CPed *pPed);
};

class CTaskComplexWanderMedic : public CTaskComplexWander
{
public:
    CTaskComplexWanderMedic(const int iMoveState, const UINT8 iDir, const bool bWanderSensibly = true)
        : CTaskComplexWander(iMoveState, iDir, bWanderSensibly, ms_fTargetRadius)
    {
    }
    virtual ~CTaskComplexWanderMedic() {}  // vtable 0
    virtual CTask *Clone() const  // vtable 2
    {
        return new CTaskComplexWanderMedic(m_iMoveState, m_iDir, m_bWanderSensibly);
    }
    virtual int GetWanderType() const { return WANDER_TYPE_MEDIC; }  // vtable 13
    virtual void ScanForStuff(CPed *pPed) {}  // vtable 14
};

class CTaskComplexWanderProstitute : public CTaskComplexWanderStandard
{
public:
    static const uint32 ms_iPunterScanFreq;
private:
    uint32 m_iTimeToNextScanForPunters;
public:
    CTaskComplexWanderProstitute(const int, const UINT8, const bool);
    virtual ~CTaskComplexWanderProstitute() {}  // vtable 0
    virtual CTask *Clone() const
    {
        return new CTaskComplexWanderProstitute(m_iMoveState, m_iDir, m_bWanderSensibly);
    }  // vtable 2
    virtual int GetWanderType() const { return WANDER_TYPE_PROSTITUTE; }  // vtable 13
    virtual void ScanForStuff(CPed *pPed);  // vtable 14
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
};

class CTaskComplexWanderGang : public CTaskComplexWander
{
public:
    CTaskTimer m_timer;
    int32 m_minWanderTime;
    CTaskComplexWanderGang(const int, const UINT8, int32, const bool = true, float = ms_fTargetRadius);
    virtual ~CTaskComplexWanderGang() {}  // vtable 0
    virtual CTask *Clone() const
    {
        return new CTaskComplexWanderGang(m_iMoveState, m_iDir, m_minWanderTime, m_bWanderSensibly);
    }  // vtable 2
    virtual int GetWanderType() const { return WANDER_TYPE_GANG; }  // vtable 13
    virtual void ScanForStuff(CPed *pPed) {}  // vtable 14
    bool8 CanJoinGang();
    float GetDistanceSqToNode(CPed *pPed);
};

class CTaskComplexGoToAttractor : public CTaskComplex
{
    CPedAttractor *m_pAttractor;
    CVector m_vAttractPos;
    float m_fAttractHeading;
    float m_fAttractTime;
    int m_iSlot;
    int m_iMoveState;
public:
    CTaskComplexGoToAttractor(CPedAttractor *, const CVector &, const float, const float, const int, const int);
    virtual ~CTaskComplexGoToAttractor();  // vtable 0
    virtual CTask *Clone() const
    {
        return new CTaskComplexGoToAttractor(m_pAttractor, m_vAttractPos, m_fAttractHeading, m_fAttractTime, m_iSlot,
                                             m_iMoveState);
    }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_GO_TO_ATTRACTOR; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
    const CVector &GetAttractPos() const { return m_vAttractPos; }
};

class CTaskComplexGoToPointAnyMeans : public CTaskComplex
{
public:
    static const float ms_fTargetRadius;
    static const float ms_fOnFootDistance;
private:
    CVector m_vTarget;
    int m_iMoveState;
    float m_fTargetRadius;
    CVehicle *m_pTargetVehicle;
    int m_iDesiredCarModel;
    CTaskTimer m_forceMakeCarTimer;
public:
    CTaskComplexGoToPointAnyMeans(const int, const CVector &, const float, const int);
    CTaskComplexGoToPointAnyMeans(const int, const CVector &, CVehicle *, const float, const int);
    virtual ~CTaskComplexGoToPointAnyMeans();  // vtable 0
    virtual CTask *Clone() const
    {
        return new CTaskComplexGoToPointAnyMeans(m_iMoveState, m_vTarget, m_pTargetVehicle, m_fTargetRadius,
                                                 m_iDesiredCarModel);
    }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_GO_TO_POINT_ANY_MEANS; }  // vtable 5
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
    void SetTarget(const CVector &);
    virtual void Serialize()
    {
        {
            int taskType = GetTaskType();
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&taskType, 4);
        }
        // a guard that returns (the DWARF has slot at function scope, so the saves aren't in an if's block)
        if (GetTaskType() != CTaskTypes::TASK_COMPLEX_GO_TO_POINT_ANY_MEANS)
        {
            ClassSerializeError(CTaskTypes::TASK_COMPLEX_GO_TO_POINT_ANY_MEANS, GetTaskType());
            return;
        }
        if (UseDataFence)
            AddDataFence();
        CGenericGameStorage::SaveDataToWorkBuffer(&m_vTarget, 12);
        if (UseDataFence)
            AddDataFence();
        CGenericGameStorage::SaveDataToWorkBuffer(&m_iMoveState, 4);
        if (UseDataFence)
            AddDataFence();
        CGenericGameStorage::SaveDataToWorkBuffer(&m_fTargetRadius, 4);
        int slot = GettPoolVehicleRef(m_pTargetVehicle);
        if (UseDataFence)
            AddDataFence();
        CGenericGameStorage::SaveDataToWorkBuffer(&slot, 4);
        if (UseDataFence)
            AddDataFence();
        CGenericGameStorage::SaveDataToWorkBuffer(&m_iDesiredCarModel, 4);
    }  // vtable 8
    static CTask *CreateTask()
    {
        CVector m_vTarget;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_vTarget, sizeof(m_vTarget));
        int m_iMoveState;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_iMoveState, sizeof(m_iMoveState));
        float m_fTargetRadius;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_fTargetRadius, sizeof(m_fTargetRadius));
        int slot;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&slot, sizeof(slot));
        CVehicle *veh = GetPoolVehicle(slot);
        int m_iDesiredCarModel;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_iDesiredCarModel, sizeof(m_iDesiredCarModel));
        if (veh)
        {
            CTask *task =
                new CTaskComplexGoToPointAnyMeans(m_iMoveState, m_vTarget, veh, m_fTargetRadius, m_iDesiredCarModel);
            return task;
        }
        else
        {
            CTask *task =
                new CTaskComplexGoToPointAnyMeans(m_iMoveState, m_vTarget, m_fTargetRadius, m_iDesiredCarModel);
            return task;
        }
    }
private:
    CTask *CreateSubTask(const int iTaskType, CPed *pPed) const;
};

class CTaskComplexTurnToFaceEntityOrCoord : public CTaskComplex
{
    CEntity *m_pEntity;
    bool m_bFacingEntity;
    CVector m_vTarget;
    float m_fHeadingChangeRateFrac;
    float m_fHeadingTolerance;
public:
    CTaskComplexTurnToFaceEntityOrCoord(CEntity *, const float, const float);
    CTaskComplexTurnToFaceEntityOrCoord(const CVector &, const float, const float);
    virtual ~CTaskComplexTurnToFaceEntityOrCoord();  // vtable 0
    virtual CTask *Clone() const
    {
        if (m_bFacingEntity)
            return new CTaskComplexTurnToFaceEntityOrCoord(m_pEntity, m_fHeadingChangeRateFrac, m_fHeadingTolerance);
        return new CTaskComplexTurnToFaceEntityOrCoord(m_vTarget, m_fHeadingChangeRateFrac, m_fHeadingTolerance);
    }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_TURN_TO_FACE_ENTITY; }  // vtable 5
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
        if (GetTaskType() == CTaskTypes::TASK_COMPLEX_TURN_TO_FACE_ENTITY)
        {
            if (!m_pEntity)
            {
                int entType = ENTITY_TYPE_NOTHING;
                if (UseDataFence)
                    AddDataFence();
                CGenericGameStorage::SaveDataToWorkBuffer(&entType, 4);
            }
            else
            {
                {
                    int entType = m_pEntity->GetType();
                    if (UseDataFence)
                        AddDataFence();
                    CGenericGameStorage::SaveDataToWorkBuffer(&entType, 4);
                }
                if (m_pEntity->GetIsTypePed())
                {
                    int slot = GettPoolPedRef((CPed *)m_pEntity);
                    if (UseDataFence)
                        AddDataFence();
                    CGenericGameStorage::SaveDataToWorkBuffer(&slot, 4);
                }
                else if (m_pEntity->GetIsTypeVehicle())
                {
                    int slot = GettPoolVehicleRef((CVehicle *)m_pEntity);
                    if (UseDataFence)
                        AddDataFence();
                    CGenericGameStorage::SaveDataToWorkBuffer(&slot, 4);
                }
            }
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_bFacingEntity, 1);
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_vTarget, 12);
        }
        else
            ClassSerializeError(CTaskTypes::TASK_COMPLEX_TURN_TO_FACE_ENTITY, GetTaskType());
    }  // vtable 8
    static CTask *CreateTask()
    {
        int entType;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&entType, sizeof(entType));
        CEntity *m_pEntity = NULL;
        switch (entType)
        {
        case ENTITY_TYPE_PED:
        {
            int slot;
            if (UseDataFence)
                ReadDataFence();
            CGenericGameStorage::LoadDataFromWorkBuffer(&slot, sizeof(slot));
            m_pEntity = GetPoolPed(slot);
            break;
        }
        case ENTITY_TYPE_VEHICLE:
        {
            int slot;
            if (UseDataFence)
                ReadDataFence();
            CGenericGameStorage::LoadDataFromWorkBuffer(&slot, sizeof(slot));
            m_pEntity = (CEntity *)GetPoolVehicle(slot);
            break;
        }
        }
        bool m_bFacingEntity;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_bFacingEntity, sizeof(m_bFacingEntity));
        CVector m_vTarget;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_vTarget, sizeof(m_vTarget));
        if (m_pEntity)
        {
            CTask *task =
                new CTaskComplexTurnToFaceEntityOrCoord(m_pEntity, CTaskSimpleAchieveHeading::ms_fHeadingChangeRateFrac,
                                                        CTaskSimpleAchieveHeading::ms_fHeadingTolerance);
            return task;
        }
        else
        {
            CTask *task =
                new CTaskComplexTurnToFaceEntityOrCoord(m_vTarget, CTaskSimpleAchieveHeading::ms_fHeadingChangeRateFrac,
                                                        CTaskSimpleAchieveHeading::ms_fHeadingTolerance);
            return task;
        }
    }
private:
    float ComputeTargetHeading(CPed *pPed) const;
};

class CTaskComplexFollowPatrolRoute : public CTaskComplex
{
public:
    static const float ms_fTargetRadius;
    static const float ms_fSlowDownDistance;
    static CPatrolRoute ms_patrolRoute;
private:
    int16 m_iMode;
    int16 m_iRouteTraversals;
    int16 m_iMoveState;
    int16 m_iProgress;
    float m_fTargetRadius;
    float m_fSlowDownDistance;
    CPatrolRoute *m_pRoute;
    uint32 m_bNewRoute : 1;
    uint32 m_bIsAborting : 1;
    CVector m_PedPositionWhenAborted;
public:
    CTaskComplexFollowPatrolRoute(const int, const CPatrolRoute &, const int, const float, const float);
    virtual ~CTaskComplexFollowPatrolRoute();  // vtable 0
    virtual CTask *Clone() const
    {
        return new CTaskComplexFollowPatrolRoute(m_iMoveState, *m_pRoute, m_iMode, m_fTargetRadius,
                                                 m_fSlowDownDistance);
    }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_FOLLOW_PATROL_ROUTE; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
    void SetRoute(const CPatrolRoute &route, const float fTargetRadius, const float fSlowDownDistance,
                  const bool bForce);
    virtual void Serialize()
    {
        {
            int taskType = GetTaskType();
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&taskType, 4);
        }
        if (CTaskTypes::TASK_COMPLEX_FOLLOW_PATROL_ROUTE == GetTaskType())
        {
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_iMoveState, 2);
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(m_pRoute, sizeof(CPatrolRoute));
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_iMode, 2);
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_fTargetRadius, 4);
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_fSlowDownDistance, 4);
        }
        else
            ClassSerializeError(CTaskTypes::TASK_COMPLEX_FOLLOW_PATROL_ROUTE, GetTaskType());
    }  // vtable 8
    static CTask *CreateTask()
    {
        int16 m_iMoveState;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_iMoveState, sizeof(m_iMoveState));
        if (UseDataFence)
            ReadDataFence();
        CPatrolRoute m_pRoute;
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_pRoute, sizeof(m_pRoute));
        int16 m_iMode;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_iMode, sizeof(m_iMode));
        float m_fTargetRadius;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_fTargetRadius, sizeof(m_fTargetRadius));
        float m_fSlowDownDistance;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_fSlowDownDistance, sizeof(m_fSlowDownDistance));
        CTask *task =
            new CTaskComplexFollowPatrolRoute(m_iMoveState, m_pRoute, m_iMode, m_fTargetRadius, m_fSlowDownDistance);
        return task;
    }
private:
    int GetSubTaskType();
    CTask *CreateSubTask(const int iTaskType);
};

class CTaskComplexGotoDoorAndOpen : public CTaskComplex
{
    CObject *m_pDoor;
    CVector m_target1;
    CVector m_target2;
    CTaskTimer m_timer;
    uint8 m_bDoor : 1;
    uint8 m_bOpenedDoor : 1;
    uint8 m_bDoorWasLocked : 1;
    uint8 m_bPlayerControlDisabled : 1;
public:
    CTaskComplexGotoDoorAndOpen(CObject *);
    CTaskComplexGotoDoorAndOpen(const CVector &, const CVector &);
    virtual ~CTaskComplexGotoDoorAndOpen();  // vtable 0
    virtual CTask *Clone() const;  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_GOTO_DOOR_AND_OPEN; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
private:
    CTask *CreateSubTask(const int);
};

class CTaskComplexUseEntryExit : public CTaskComplex
{
    CEntryExit *m_pEE;
    CEntryExit *m_pSpawnEE;
    uint8 m_bUsingEntryExit : 1;
public:
    CTaskComplexUseEntryExit(CEntryExit *pEE)
        : m_pEE(pEE),
          m_pSpawnEE(NULL),
          m_bUsingEntryExit(false)
    {
    }
    virtual ~CTaskComplexUseEntryExit() {}  // vtable 0
    virtual CTask *Clone() const { return new CTaskComplexUseEntryExit(m_pEE); }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_USE_ENTRYEXIT; }  // vtable 5
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
private:
    void UseEntryExit(CPed *pPed);
};

class CTaskSimpleSlideToCoord : public CTaskSimpleRunNamedAnim
{
public:
    static const float ms_fPosAccuracy;
    static const float ms_fHeadingAccuracy;
private:
    CVector m_vPos;
    float m_fHeading;
    float m_fSpeed;
    uint8 m_bFirstTime : 1;
    uint8 m_bRunningAnim : 1;
    int m_iTimer;
public:
    CTaskSimpleSlideToCoord(const CVector &, const float, const float);
    CTaskSimpleSlideToCoord(const CVector &, const float, const float, const char *, const char *, const int32,
                            const float, const bool, const int);
    virtual ~CTaskSimpleSlideToCoord();  // vtable 0
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual CTask *Clone() const
    {
        if (m_bRunningAnim)
            return new CTaskSimpleSlideToCoord(m_vPos, m_fHeading, m_fSpeed, m_animName, m_animGroupName, m_flags,
                                               m_fBlendDelta, m_bRunInSequence, m_iTime);
        else
            return new CTaskSimpleSlideToCoord(m_vPos, m_fHeading, m_fSpeed);
    }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_SLIDE_TO_COORD; }  // vtable 5
    virtual bool ProcessPed(CPed *pPed);  // vtable 9
};

class CTaskComplexInvestigateDisturbance : public CTaskComplex
{
    CVector m_vTargetPos;
    CEntity *m_pSourceEntity;
public:
    CTaskComplexInvestigateDisturbance(const CVector &, CEntity *);
    virtual ~CTaskComplexInvestigateDisturbance();  // vtable 0
    virtual CTask *Clone() const
    {
        return new CTaskComplexInvestigateDisturbance(m_vTargetPos, m_pSourceEntity);
    }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_INVESTIGATE_DISTURBANCE; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
};

class CTaskComplexFollowNodeRouteShooting : public CTaskComplexFollowNodeRoute
{
public:
    static int ms_iShootTime;
    static int ms_iShootRecoverTime;
private:
    CPed *m_pTargetPed;
    CTaskTimer m_gunTimer;
public:
    CTaskComplexFollowNodeRouteShooting(const int iMoveState, const CVector &vTarget, CPed *pTargetPed,
                                        const float fTargetRadius, const float fSlowDownDistance,
                                        const float fFollowNodeThresholdHeightChange,
                                        const bool bKeepNodesHeadingAwayFromTarget, const int iTime)
        : CTaskComplexFollowNodeRoute(iMoveState, vTarget, fTargetRadius, fSlowDownDistance,
                                      fFollowNodeThresholdHeightChange, bKeepNodesHeadingAwayFromTarget, iTime, true),
          m_pTargetPed(pTargetPed)
    {
        if (m_pTargetPed)
            REGREF(m_pTargetPed, (CEntity **)&m_pTargetPed);
        if (m_iMoveState > PEDMOVE_RUN)
            m_iMoveState = PEDMOVE_RUN;
    }
    virtual ~CTaskComplexFollowNodeRouteShooting()
    {
        if (m_pTargetPed)
            m_pTargetPed->CleanUpOldReference((CEntity **)&m_pTargetPed);
    }  // vtable 0
    virtual CTask *Clone() const
    {
        CTaskComplexFollowNodeRouteShooting *p = new CTaskComplexFollowNodeRouteShooting(
            m_iMoveState, m_vTarget, m_pTargetPed, m_fTargetRadius, m_fSlowDownDistance,
            m_fFollowNodeThresholdHeightChange, m_bKeepNodesHeadingAwayFromTarget, m_iTime);
        p->SetStartNode(m_startNode);
        return p;
    }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_FOLLOW_NODE_ROUTE_SHOOTING; }  // vtable 5
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
};
