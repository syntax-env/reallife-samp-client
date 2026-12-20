#pragma once

#include "../Core/Endianness.h"
#include "../Audio/PC/GlobalSpeechContexts.h"
#include "../Core/dma.h"
#include "../Maths/Vector.h"
#include "../Maths/Vector2D.h"
#include "../Core/Entity.h"
#include "../Peds/Ped.h"
#include "Task.h"
#include "TaskTimer.h"
#include "../Control/Route.h"
#include "../SaveLoad/GenericGameStorage.h"
#include "TaskCar.h"
#include "TaskTypes.h"
#include "TaskGoTo.h"
#include "../Core/General.h"
#include "../Maths/matrix.h"
#include "../Peds/PlayerPed.h"
#include "../Peds/pedplacement.h"
#include "../Vehicles/Vehicle.h"
#include "../ModelInfo/VehicleModelInfo.h"

class CEntity;
class CEntitySeekPosCalculator;
class CEntitySeekPosCalculatorFixedPos;
class CEntitySeekPosCalculatorRadiusAngleOffset;
class CEntitySeekPosCalculatorStandard;
class CEntitySeekPosCalculatorXYOffset;
class CEvent;
class CFollowLeaderOffSets;
class CPed;
class CPedGroup;
class CPedGroups;
class CPointRoute;
class CTask;
class CVector;
class CVector2D;

class CObject;
class CVehicle;
class CTaskSimpleStandStill;
class CTaskSimpleTired;
class CTaskComplexSequence;

// TaskBasic.h includes Events.h, which includes this header, so TaskBasic.h's classes may still be incomplete here:
// CTaskComplexSeekEntity's bodies name them through this dependent type, looked up when the template is instantiated
// (not in the original, which had no such cycle; it changes no code). CPedGroups goes through it too, so this header
// needn't include PedGroup.h (SArray.h's <new> breaks dwarf2h.py --check-src); instantiating units include it.
template <typename T, typename U>
struct TSeekEntityLate
{
    typedef U Type;
};

// savegame_overlay.cpp
void ClassSerializeError(int expected, int actual);
int GettPoolPedRef(CPed *ped);
int GettPoolVehicleRef(CVehicle *vehicle);
int GettPoolObjRef(CObject *object);
CPed *GetPoolPed(int slot);
CVehicle *GetPoolVehicle(int slot);
CObject *GetPoolObj(int slot);

// the seek position calculators' types, as their GetSeekType()s return them (Serialize saves it)
enum
{
    eCEntitySeekPosCalculator,
    eCEntitySeekPosCalculatorStandard,
    eCEntitySeekPosCalculatorRadiusAngleOffset,
    eCEntitySeekPosCalculatorXYOffset,
    eCEntitySeekPosCalculatorEntitySurface,
    eCEntitySeekPosCalculatorVehicleId,
    eCEntitySeekPosCalculatorDriving,
    eCEntitySeekPosCalculatorFixedPos,
};

class CEntitySeekPosCalculator
{
public:
    CEntitySeekPosCalculator() {}
    ~CEntitySeekPosCalculator() {}
    virtual void ComputeEntitySeekPos(const CPed &ped, const CEntity &entity, CVector &vSeekPos) const {}  // vtable 0
    static int GetSeekType() { return eCEntitySeekPosCalculator; }
};

class CEntitySeekPosCalculatorStandard : public CEntitySeekPosCalculator
{
public:
    CEntitySeekPosCalculatorStandard() {}
    ~CEntitySeekPosCalculatorStandard() {}
    virtual void ComputeEntitySeekPos(const CPed &ped, const CEntity &entity, CVector &vSeekPos) const
    {
        vSeekPos = entity.GetPosition();
    }  // vtable 0
    static int GetSeekType() { return eCEntitySeekPosCalculatorStandard; }
};

class CEntitySeekPosCalculatorRadiusAngleOffset : public CEntitySeekPosCalculator
{
    float m_fRadius;
    float m_fAngle;
public:
    // inline: CTaskComplexSeekCoverUntilTargetDead::CreateFirstSubTask inlines both constructors
    CEntitySeekPosCalculatorRadiusAngleOffset()
        : m_fRadius(0.0f),
          m_fAngle(0.0f)
    {
    }
    CEntitySeekPosCalculatorRadiusAngleOffset(const float fRadius, const float fAngle)
        : m_fRadius(fRadius),
          m_fAngle(fAngle)
    {
    }
    ~CEntitySeekPosCalculatorRadiusAngleOffset() {}
    virtual void ComputeEntitySeekPos(const CPed &ped, const CEntity &entity, CVector &vSeekPos) const;  // vtable 0
    static int GetSeekType() { return eCEntitySeekPosCalculatorRadiusAngleOffset; }
};

class CEntitySeekPosCalculatorXYOffset : public CEntitySeekPosCalculator
{
    CVector m_vOffset;
public:
    CEntitySeekPosCalculatorXYOffset()
        : m_vOffset(0.0f, 0.0f, 0.0f)
    {
    }
    CEntitySeekPosCalculatorXYOffset(const CVector &vOffset)
        : m_vOffset(vOffset)
    {
    }
    ~CEntitySeekPosCalculatorXYOffset() {}
    void SetOffset(CVector offset) { m_vOffset = offset; }
    virtual void ComputeEntitySeekPos(const CPed &ped, const CEntity &entity, CVector &vSeekPos) const;  // vtable 0
    static int GetSeekType() { return eCEntitySeekPosCalculatorXYOffset; }
};

class CEntitySeekPosCalculatorEntitySurface : public CEntitySeekPosCalculator
{
public:
    CEntitySeekPosCalculatorEntitySurface() {}
    ~CEntitySeekPosCalculatorEntitySurface() {}
    virtual void ComputeEntitySeekPos(const CPed &ped, const CEntity &entity, CVector &vSeekPos) const;  // vtable 0
    static int GetSeekType() { return eCEntitySeekPosCalculatorEntitySurface; }
};

class CEntitySeekPosCalculatorVehicleId : public CEntitySeekPosCalculator
{
    int32 m_posId;
public:
    CEntitySeekPosCalculatorVehicleId()
        : m_posId(0)
    {
    }
    CEntitySeekPosCalculatorVehicleId(int32);
    ~CEntitySeekPosCalculatorVehicleId() {}
    virtual void ComputeEntitySeekPos(const CPed &ped, const CEntity &entity, CVector &vSeekPos) const;  // vtable 0
    static int GetSeekType() { return eCEntitySeekPosCalculatorVehicleId; }
};

class CEntitySeekPosCalculatorDriving : public CEntitySeekPosCalculator
{
    CVector m_vOffset;
public:
    CEntitySeekPosCalculatorDriving()
        : m_vOffset(0.0f, 0.0f, 0.0f)
    {
    }
    ~CEntitySeekPosCalculatorDriving() {}
    virtual void ComputeEntitySeekPos(const CPed &ped, const CEntity &entity, CVector &vSeekPos) const;  // vtable 0
    static int GetSeekType() { return eCEntitySeekPosCalculatorDriving; }
};

class CEntitySeekPosCalculatorFixedPos : public CEntitySeekPosCalculator
{
    CVector m_vecPos;
public:
    CEntitySeekPosCalculatorFixedPos()
        : m_vecPos(0.0f, 0.0f, 0.0f)
    {
    }
    CEntitySeekPosCalculatorFixedPos(const CVector &vecPos)
        : m_vecPos(vecPos)
    {
    }
    ~CEntitySeekPosCalculatorFixedPos() {}
    virtual void ComputeEntitySeekPos(const CPed &ped, const CEntity &entity, CVector &vSeekPos) const;  // vtable 0
    static int GetSeekType() { return eCEntitySeekPosCalculatorFixedPos; }
};

template <typename T>
class CTaskComplexSeekEntity : public CTaskComplex
{
public:
    static const int ms_iMaxSeekTime;
    static const int ms_iPeriod;
    static const float ms_fTargetRadius;
    static const float ms_fSlowDownDistance;
    static const float ms_fFollowNodeThresholdHeightChange;
    static const float ms_fGoToPointDistance;
    CTaskComplexSeekEntity(CEntity *pEntity, const int iMaxSeekTime, const int iPeriod, const float fTargetRadius,
                           const float fSlowDownDistance, const float fFollowNodeThresholdHeightChange,
                           const bool8 bPlayTiredAnim, const bool8 bFaceEntityWhenDone = true)
        : m_pEntity(pEntity),
          m_iMaxSeekTime(iMaxSeekTime),
          m_iPeriod(iPeriod),
          m_fTargetRadius(fTargetRadius),
          m_fSlowDownDistance(fSlowDownDistance),
          m_fGoToPointDistance(0.0f),
          m_fFollowNodeThresholdHeightChange(fFollowNodeThresholdHeightChange),
          m_bPlayTiredAnim(bPlayTiredAnim),
          m_bFaceEntityWhenDone(bFaceEntityWhenDone),
          m_bAchievedSeekEntity(false),
          m_bTrackingEntity(false)
    {
        m_iMoveState = PEDMOVE_RUN;
        if (m_pEntity)
        {
            REGREF(m_pEntity, &m_pEntity);
        }
    }
    virtual ~CTaskComplexSeekEntity();
    virtual CTask *Clone() const;  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_SEEK_ENTITY; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
    CEntity *GetSeekEntity() const { return m_pEntity; }
    void SetEntitySeekPosCalculator(const T &seekPosCalculator) { m_entitySeekPosCalculator = seekPosCalculator; }
    T *GetEntitySeekPosCalculator() { return &m_entitySeekPosCalculator; }
    void SetTargetRadius(const float fTargetRadius)
    {
        if (fTargetRadius != m_fTargetRadius)
        {
            m_fTargetRadius = fTargetRadius;
            m_scanTimer.Set(CTimer::GetTimeInMilliseconds(), 0);
        }
    }
    void SetMoveState(const int iMoveState) { m_iMoveState = iMoveState; }
    bool AchievedSeekEntity() const { return m_bAchievedSeekEntity; }
    float GetSlowDownDistance() { return m_fSlowDownDistance; }
    void SetTrackingEntity(bool b) { m_bTrackingEntity = b; }
    void SetMaximumMoveState(int m) { m_iMoveState = m; }
    void SetGoToPointDistance(float d) { m_fGoToPointDistance = d; }
    virtual void Serialize()
    {
        {
            int seektype = T::GetSeekType();
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&seektype, 4);
        }
        {
            int taskType = GetTaskType();
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&taskType, 4);
        }
        if (GetTaskType() == CTaskTypes::TASK_COMPLEX_SEEK_ENTITY)
        {
            if (m_pEntity)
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
                else if (m_pEntity->GetIsTypeObject())
                {
                    int slot = GettPoolObjRef((CObject *)m_pEntity);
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
            ClassSerializeError(CTaskTypes::TASK_COMPLEX_SEEK_ENTITY, GetTaskType());
    }  // vtable 8
    static CTask *CreateTask()
    {
        int entType;
        CEntity *m_pEntity = NULL;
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
            m_pEntity = (CEntity *)GetPoolPed(slot);
            break;
        }
        case ENTITY_TYPE_VEHICLE:
        {
            int slot;
            if (UseDataFence)
                ReadDataFence();
            CGenericGameStorage::LoadDataFromWorkBuffer(&slot, 4);
            m_pEntity = (CEntity *)GetPoolVehicle(slot);
            break;
        }
        case ENTITY_TYPE_OBJECT:
        {
            int slot;
            if (UseDataFence)
                ReadDataFence();
            CGenericGameStorage::LoadDataFromWorkBuffer(&slot, 4);
            m_pEntity = (CEntity *)GetPoolObj(slot);
            break;
        }
        }
        CTask *task = new CTaskComplexSeekEntity<T>(m_pEntity, 50000, 1000, 1.0f, 2.0f, 2.0f, true, true);
        return task;
    }
protected:
    CEntity *m_pEntity;
    int m_iMaxSeekTime;
    int m_iPeriod;
    float m_fTargetRadius;
    float m_fSlowDownDistance;
    float m_fGoToPointDistance;
    float m_fFollowNodeThresholdHeightChange;
    CTaskTimer m_scanTimer;
    CTaskTimer m_seekTimer;
    T m_entitySeekPosCalculator;
    int m_iMoveState;
    uint8 m_bPlayTiredAnim : 1;
    uint8 m_bFaceEntityWhenDone : 1;
    uint8 m_bAchievedSeekEntity : 1;
    uint8 m_bTrackingEntity : 1;
    CTask *CreateSubTask(const int iSubTaskType, CPed *pPed) const;
    CVector ComputeSeekPos(const CPed *pPed) const;
};

template <typename T>
CTaskComplexSeekEntity<T>::~CTaskComplexSeekEntity()
{
    TIDYREF(m_pEntity, &m_pEntity);
}

template <typename T>
CTask *CTaskComplexSeekEntity<T>::Clone() const
{
    // the DWARF types p as a CTask * and the line table's columns fit a cast on each line
    CTask *p = new CTaskComplexSeekEntity<T>(m_pEntity, m_iMaxSeekTime, m_iPeriod, m_fTargetRadius, m_fSlowDownDistance,
                                             m_fFollowNodeThresholdHeightChange, m_bPlayTiredAnim);
    ((CTaskComplexSeekEntity<T> *)p)->m_entitySeekPosCalculator = m_entitySeekPosCalculator;
    ((CTaskComplexSeekEntity<T> *)p)->m_iMoveState = m_iMoveState;
    ((CTaskComplexSeekEntity<T> *)p)->SetTrackingEntity(m_bTrackingEntity);
    ((CTaskComplexSeekEntity<T> *)p)->SetGoToPointDistance(m_fGoToPointDistance);
    ((CTaskComplexSeekEntity<T> *)p)->SetMaximumMoveState(m_iMoveState);
    return p;
}

template <typename T>
bool CTaskComplexSeekEntity<T>::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    if (iPriority == ABORT_PRIORITY_LEISURE)
    {
        m_iMaxSeekTime = -1;
        m_seekTimer.Set(CTimer::GetTimeInMilliseconds(), m_iMaxSeekTime);
    }
    bool bAbort = m_pSubTask->MakeAbortable(pPed, iPriority, pEvent);
    if (bAbort == true)
    {
        m_scanTimer.Set(CTimer::GetTimeInMilliseconds(), 0);
    }
    return bAbort;
}

// The TIRED case's `CreateSubTask(TASK_FINISHED, pPed)` (NULL, inlined away) and the case list's order (STAND_STILL
// before TIRED, which the two empty labels give: SimplifyCFG's removeCase moves the last cases into their slots) are
// what keeps the original's `cmp #0; beq` in the STAND_STILL test: instruction selection visits TIRED just before that
// test, and the inline's dbg.value for pPed, left dangling there, is resolved by the test's load and emitted before
// its branch (docs/symptoms/cbz-blocked-by-a-dangling-dbg-value.md). The DWARF agrees: pNextSubTask's NULL range sits
// in the TIRED block and the STAND_STILL inline's pSubTask NULL range in the LEAVE_CAR block, as in the original. The
// empty labels' values are unconfirmed (any value the switch doesn't handle gives the same code).
template <typename T>
CTask *CTaskComplexSeekEntity<T>::CreateNextSubTask(CPed *pPed)
{
    CTask *pNextSubTask = NULL;
    if (m_pEntity)
    {
        switch (m_pSubTask->GetTaskType())
        {
        case CTaskTypes::TASK_COMPLEX_LEAVE_CAR:
            if (!pPed->m_nPedFlags.bInVehicle)
            {
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_DRIVE_TIMED, pPed);
            }
            break;
        case CTaskTypes::TASK_COMPLEX_FOLLOW_NODE_ROUTE:
        case CTaskTypes::TASK_COMPLEX_GO_TO_POINT_AND_STAND_STILL:
        {
            CVector vDiff;
            vDiff.FromSubtract(pPed->GetPosition(), ComputeSeekPos(pPed));
            vDiff.z = 0.0f;
            const float fDistSqr = vDiff.MagnitudeSqr();
            if (fDistSqr > m_fTargetRadius * m_fTargetRadius)
            {
                if (m_fGoToPointDistance != 0.0f)
                {
                    if (fDistSqr > m_fGoToPointDistance * m_fGoToPointDistance)
                        pNextSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_FOLLOW_NODE_ROUTE, pPed);
                    else
                        pNextSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_GO_TO_POINT_AND_STAND_STILL, pPed);
                }
                else
                    pNextSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_FOLLOW_NODE_ROUTE, pPed);
            }
            else
            {
                m_bAchievedSeekEntity = true;
                pNextSubTask = CreateSubTask(!m_bFaceEntityWhenDone ? CTaskTypes::TASK_FINISHED
                                                                    : CTaskTypes::TASK_COMPLEX_TURN_TO_FACE_ENTITY,
                                             pPed);
            }
            break;
        }
        case CTaskTypes::TASK_COMPLEX_TURN_TO_FACE_ENTITY:
        case CTaskTypes::TASK_COMPLEX_SEQUENCE:
            break;
        case CTaskTypes::TASK_SIMPLE_TIRED:
        {
            typename TSeekEntityLate<T, CTaskSimpleStandStill>::Type standStill(-1, false, false, 8.0f);
            standStill.ProcessPed(pPed);
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
            break;
        }
        case CTaskTypes::TASK_SIMPLE_STAND_STILL:
            if (pPed->m_pAttachToEntity)
            {
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_STAND_STILL, pPed);
            }
            else
            {
                pNextSubTask = CreateFirstSubTask(pPed);
            }
            break;
        case CTaskTypes::TASK_SIMPLE_CAR_DRIVE_TIMED:
            pNextSubTask = CreateFirstSubTask(pPed);
            break;
        }
    }
    return pNextSubTask;
}

template <typename T>
CTask *CTaskComplexSeekEntity<T>::CreateFirstSubTask(CPed *pPed)
{
    CTask *pFirstSubTask;
    m_scanTimer.Set(CTimer::GetTimeInMilliseconds(), m_iPeriod);
    if (m_iMaxSeekTime != -1)
        m_seekTimer.Set(CTimer::GetTimeInMilliseconds(), m_iMaxSeekTime);
    if (m_pEntity == NULL)
    {
        pFirstSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_TIRED, pPed);
    }
    else if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle)
    {
        pFirstSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_LEAVE_CAR, pPed);
    }
    else
    {
        CVector vSeekPos = ComputeSeekPos(pPed);
        CVector vecDiff;
        vecDiff.FromSubtract(pPed->GetPosition(), vSeekPos);
        vecDiff.z = 0.0f;
        const float f2 = vecDiff.MagnitudeSqr();
        if (f2 < m_fTargetRadius * m_fTargetRadius)
        {
            m_bAchievedSeekEntity = true;
            pPed->SetMoveState(PEDMOVE_STILL);
            pFirstSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_SEQUENCE, pPed);
        }
        else if (m_fGoToPointDistance != 0.0f)
        {
            if (f2 > m_fGoToPointDistance * m_fGoToPointDistance)
                pFirstSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_FOLLOW_NODE_ROUTE, pPed);
            else
                pFirstSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_GO_TO_POINT_AND_STAND_STILL, pPed);
        }
        else
            pFirstSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_FOLLOW_NODE_ROUTE, pPed);
    }
    return pFirstSubTask;
}

// Each branch of the boat test casts and checks its own pVehicleStandingOn (the DWARF's one copy is the else-if's,
// line 574, two lines after its condition; the first branch's was tail-merged away). With a single `if
// (pBoatStandingOn)` check after both branches, InstCombine's optimizeBitCastFromPhi gave the call's CEntity * its own
// phi chain (the incoming loads have one use each), a second register in the call's block: one GPR fewer live across
// the AttachPedToEntity argument stores, so the DAG scheduler put the heading's vcvt (VTOUIZS, which has unmodeled side
// effects) before them and the four stores paired into two strd (2026-10-31 journal). The final m_pEntity test's
// `cmp #0; beq` comes from the m_pEntity == NULL branch's `CreateSubTask(TASK_FINISHED, pPed)` (NULL, inlined away;
// its `this` dbg.value dangles into that test, as in CreateNextSubTask's TIRED case). The m_bPlayTiredAnim branch's
// else and the in-water `pBoatStandingOn = NULL` are the PC 1.0 build's forms (#2416, #2420; same code and DWARF here
// either way): the original's line table has the in-water test at 559 and the boat test at 563, the three lines between
// them those of `pBoatStandingOn = NULL;`, `else` and `{`.
template <typename T>
CTask *CTaskComplexSeekEntity<T>::ControlSubTask(CPed *pPed)
{
    CTask *pReturnTask = m_pSubTask;
    if (m_pEntity && m_pEntity->GetIsTypePed())
    {
        CVehicle *pBoatStandingOn = NULL;
        CPed *pTargetPed = (CPed *)m_pEntity;
        if (TSeekEntityLate<T, CPedGroups>::Type::AreInSameGroup(pPed, pTargetPed) == true)
        {
            if (pTargetPed->m_nPhysicalFlags.bIsInWater)
                pBoatStandingOn = NULL;
            else
            {
                if (pTargetPed->m_pGroundPhysical && pTargetPed->m_pGroundPhysical->GetIsTypeVehicle() &&
                    (pPed->m_pGroundPhysical == pTargetPed->m_pGroundPhysical ||
                     pPed->m_pEntityStandingOn == pTargetPed->m_pGroundPhysical))
                {
                    CVehicle *pVehicleStandingOn = (CVehicle *)pTargetPed->m_pGroundPhysical;

                    if (pVehicleStandingOn->GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
                    {
                        pBoatStandingOn = pVehicleStandingOn;
                    }
                }
                else if (pTargetPed->m_pEntityStandingOn && pTargetPed->m_pEntityStandingOn->GetIsTypeVehicle() &&
                         (pPed->m_pGroundPhysical == pTargetPed->m_pEntityStandingOn ||
                          pPed->m_pEntityStandingOn == pTargetPed->m_pEntityStandingOn))
                {
                    CVehicle *pVehicleStandingOn = (CVehicle *)pTargetPed->m_pEntityStandingOn;

                    if (pVehicleStandingOn->GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
                    {
                        pBoatStandingOn = pVehicleStandingOn;
                    }
                }
            }
            if (pPed->m_pAttachToEntity && pBoatStandingOn == NULL)
            {
                pPed->DettachPedFromEntity();
            }
            else if (pBoatStandingOn && pPed->m_pAttachToEntity == NULL &&
                     m_pSubTask->GetTaskType() != CTaskTypes::TASK_SIMPLE_STAND_STILL &&
                     m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL) == true)
            {
                CVector v1;
                v1.FromSubtract(pBoatStandingOn->GetPosition(), pPed->GetPosition());
                CVector v1Norm = v1;
                v1Norm.Normalise();
                v1 -= v1Norm * 0.25f;
                v1.FromSubtract(pBoatStandingOn->GetPosition(), v1);
                CVector v2 = v1;
                if (CPedPlacement::FindZCoorForPed(&v2) == true)
                {
                    v1 = v2;
                }
                v1.FromSubtract(v1, pBoatStandingOn->GetPosition());
                CMatrix matInverse;
                Invert(pBoatStandingOn->GetMatrix(), matInverse);
                CVector vPos;
                vPos.FromMultiply3X3(matInverse, v1);
                float fDesiredHeading = CGeneral::GetRadianAngleBetweenPoints(v1Norm.x, v1Norm.y, 0.0f, 0.0f);
                fDesiredHeading = CGeneral::LimitRadianAngle(fDesiredHeading);
                pPed->AttachPedToEntity(pBoatStandingOn, vPos, fDesiredHeading, 0.2f,
                                        pPed->GetWeapon()->GetWeaponType());
                return CreateSubTask(CTaskTypes::TASK_SIMPLE_STAND_STILL, pPed);
            }
        }
    }

    if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_FOLLOW_NODE_ROUTE ||
        m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_GO_TO_POINT_AND_STAND_STILL)
    {
        if (m_pEntity == NULL)
        {
            if (m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL))
                pReturnTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
        }
        else if (m_seekTimer.IsSet() && m_seekTimer.IsOutOfTime())
        {
            if (m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL) == true)
            {
                if (m_bPlayTiredAnim)
                    pReturnTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_TIRED, pPed);
                else
                    pReturnTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
            }
        }
        else if (m_scanTimer.IsOutOfTime())
        {
            m_scanTimer.Set(CTimer::GetTimeInMilliseconds(), m_iPeriod);
            CVector vSeekPos = ComputeSeekPos(pPed);
            CVector vecDiff;
            vecDiff.FromSubtract(pPed->GetPosition(), vSeekPos);
            vecDiff.z = 0.0f;
            const float f2 = vecDiff.MagnitudeSqr();
            if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_FOLLOW_NODE_ROUTE)
            {
                if (m_fGoToPointDistance != 0.0f && f2 < (m_fGoToPointDistance - 1.0f) * (m_fGoToPointDistance - 1.0f))
                {
                    if (m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL) == true)
                        return CreateSubTask(CTaskTypes::TASK_COMPLEX_GO_TO_POINT_AND_STAND_STILL, pPed);
                }
                else
                {
                    CTaskComplexFollowNodeRoute *p = (CTaskComplexFollowNodeRoute *)m_pSubTask;
                    p->SetTarget(pPed, vSeekPos, m_fTargetRadius, m_fSlowDownDistance,
                                 m_fFollowNodeThresholdHeightChange, false);
                }
            }
            else if (!((CTaskComplexGoToPointAndStandStill *)m_pSubTask)->WasTaskSuccessful())
            {
                if (m_fGoToPointDistance != 0.0f && f2 > (m_fGoToPointDistance + 1.0f) * (m_fGoToPointDistance + 1.0f))
                {
                    if (m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL) == true)
                        return CreateSubTask(CTaskTypes::TASK_COMPLEX_FOLLOW_NODE_ROUTE, pPed);
                }
                else
                {
                    CTaskComplexGoToPointAndStandStill *p = (CTaskComplexGoToPointAndStandStill *)m_pSubTask;
                    p->SetTarget(vSeekPos, m_fTargetRadius, m_fSlowDownDistance);
                }
            }
            pReturnTask = m_pSubTask;
        }
    }

    if (m_pEntity && m_pEntity->GetIsTypePed() && ((CPed *)m_pEntity)->IsPlayer() == true &&
        TSeekEntityLate<T, CPedGroups>::Type::ms_groups[FindPlayerPed(-1)->GetPlayerData()->m_PlayerGroup]
                .GetGroupMembership()
                ->IsMember(pPed) == true &&
        (pPed->GetMoveState() == PEDMOVE_JOG || pPed->GetMoveState() == PEDMOVE_RUN ||
         pPed->GetMoveState() == PEDMOVE_SPRINT) &&
        ((CTimer::m_FrameCounter + pPed->RandomSeed) & 0x3FFF) == 0)
    {
        pPed->Say(CONTEXT_GLOBAL_FOLLOW_CONSTANT, 0, 1.0f, false, false, false);
    }
    return pReturnTask;
}

template <typename T>
CTask *CTaskComplexSeekEntity<T>::CreateSubTask(const int iSubTaskType, CPed *pPed) const
{
    typedef typename TSeekEntityLate<T, CTaskSimpleStandStill>::Type TStandStill;
    typedef typename TSeekEntityLate<T, CTaskSimpleTired>::Type TTired;
    typedef typename TSeekEntityLate<T, CTaskComplexSequence>::Type TSequence;
    CTask *pSubTask = NULL;
    switch (iSubTaskType)
    {
    case CTaskTypes::TASK_COMPLEX_LEAVE_CAR:
        pSubTask = new CTaskComplexLeaveCar(pPed->m_pMyVehicle, 0, 0, true, false);
        break;
    case CTaskTypes::TASK_COMPLEX_FOLLOW_NODE_ROUTE:
        pSubTask =
            new CTaskComplexFollowNodeRoute(m_iMoveState, ComputeSeekPos(pPed), m_fTargetRadius, m_fSlowDownDistance,
                                            m_fFollowNodeThresholdHeightChange, false, -1, true);
        break;
    case CTaskTypes::TASK_COMPLEX_GO_TO_POINT_AND_STAND_STILL:
        pSubTask = new CTaskComplexGoToPointAndStandStill(m_iMoveState, ComputeSeekPos(pPed), m_fTargetRadius,
                                                          m_fSlowDownDistance, false, false);
        ((CTaskComplexGoToPointAndStandStill *)pSubTask)->SetTrackingEntity(m_bTrackingEntity);
        break;
    case CTaskTypes::TASK_COMPLEX_TURN_TO_FACE_ENTITY:
        pSubTask =
            new CTaskComplexTurnToFaceEntityOrCoord(m_pEntity, CTaskSimpleAchieveHeading::ms_fHeadingChangeRateFrac,
                                                    CTaskSimpleAchieveHeading::ms_fHeadingTolerance);
        break;
    case CTaskTypes::TASK_SIMPLE_STAND_STILL:
        pSubTask = new TStandStill(2000, false, false, 8.0f);
        break;
    case CTaskTypes::TASK_COMPLEX_SEQUENCE:
        pSubTask = new TSequence();
        if (m_bFaceEntityWhenDone)
        {
            ((TSequence *)pSubTask)
                ->AddTask(new CTaskComplexTurnToFaceEntityOrCoord(m_pEntity,
                                                                  CTaskSimpleAchieveHeading::ms_fHeadingChangeRateFrac,
                                                                  CTaskSimpleAchieveHeading::ms_fHeadingTolerance));
        }
        ((TSequence *)pSubTask)->AddTask(new TStandStill(100, false, false, 8.0f));
        break;
    case CTaskTypes::TASK_SIMPLE_TIRED:
        pSubTask = new TTired(1000);
        break;
    case CTaskTypes::TASK_SIMPLE_CAR_DRIVE_TIMED:
        pSubTask = new CTaskSimpleCarDriveTimed(pPed->m_pMyVehicle, 2000);
        break;
    }
    return pSubTask;
}

template <typename T>
CVector CTaskComplexSeekEntity<T>::ComputeSeekPos(const CPed *pPed) const
{
    CVector vSeekPos;
    m_entitySeekPosCalculator.ComputeEntitySeekPos(*pPed, *m_pEntity, vSeekPos);
    return vSeekPos;
}

typedef class CTaskComplexSeekEntity<CEntitySeekPosCalculator> TTaskComplexSeekEntityBase;

typedef class CTaskComplexSeekEntity<CEntitySeekPosCalculatorStandard> TTaskComplexSeekEntityStandard;

typedef class CTaskComplexSeekEntity<CEntitySeekPosCalculatorXYOffset> TTaskComplexSeekEntityXYOffset;

typedef class CTaskComplexSeekEntity<CEntitySeekPosCalculatorRadiusAngleOffset> TTaskComplexSeekEntityRadiusAngleOffset;

typedef class CTaskComplexSeekEntity<CEntitySeekPosCalculatorFixedPos> TTaskComplexSeekEntityFixedPos;

class CFollowLeaderOffSets
{
public:
    // From the DWARF: an anonymous enum in the original's CFollowLeaderOffSets (TaskSeekEntity.h line 829)
    enum
    {
        LEFT_FRONT,
        CENTRE_FRONT,
        RIGHT_FRONT,
        LEFT_CENTRE,
        RIGHT_CENTRE,
        LEFT_REAR,
        CENTRE_REAR,
        RIGHT_REAR,
        MAX_NUM_OFFSETS,
    };
private:
    CVector2D m_offsets[MAX_NUM_OFFSETS];
    CVector2D m_movingOffsets[MAX_NUM_OFFSETS];
    float m_fScale;
public:
    const CVector2D &GetOffSet(const int x, const int y) const
    {
        int index = LEFT_FRONT;
        switch (x)
        {
        case -1:
            switch (y)
            {
            case -1:
                index = LEFT_REAR;
                break;
            case 0:
                index = LEFT_CENTRE;
                break;
            case 1:
                index = LEFT_FRONT;
                break;
            default:
                index = LEFT_FRONT;
                break;
            }
            break;
        case 0:
            switch (y)
            {
            case -1:
                index = CENTRE_REAR;
                break;
            case 1:
                index = CENTRE_FRONT;
                break;
            default:
                index = LEFT_FRONT;
                break;
            }
            break;
        case 1:
            switch (y)
            {
            case -1:
                index = RIGHT_REAR;
                break;
            case 0:
                index = RIGHT_CENTRE;
                break;
            case 1:
                index = RIGHT_FRONT;
                break;
            default:
                index = LEFT_FRONT;
                break;
            }
            break;
        default:
            index = LEFT_FRONT;
            break;
        }
        return GetOffSet(index);
    }
    const CVector2D &GetOffSet(const int i) const { return m_offsets[i]; }
    const CVector2D &GetMovingOffSet(const int i) const { return m_movingOffsets[i]; }
    float GetScale() const { return m_fScale; }
private:
    // the static initialiser registers no destructor, so it's trivial
    friend class CTaskComplexFollowLeaderInFormation;
    CFollowLeaderOffSets();
    ~CFollowLeaderOffSets() = default;
};

class CTaskComplexFollowLeaderInFormation : public CTaskComplex
{
public:
    static const CFollowLeaderOffSets ms_offsets;
    static const float ms_fMaxDistanceToLeader;
protected:
    CPedGroup *m_pPedGroup;
    CPed *m_pLeader;
    CVector m_vOffset;
    int m_iMoveState;
    float m_fMaxDistanceToLeader;
public:
    CTaskComplexFollowLeaderInFormation(CPedGroup *, CPed *, const int, const int, const float);
    CTaskComplexFollowLeaderInFormation(CPedGroup *, CPed *, const CVector &, const float);
    virtual ~CTaskComplexFollowLeaderInFormation();  // vtable 0
    virtual CTask *Clone() const
    {
        return new CTaskComplexFollowLeaderInFormation(m_pPedGroup, m_pLeader, m_vOffset, m_fMaxDistanceToLeader);
    }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_FOLLOW_LEADER_IN_FORMATION; }  // vtable 5
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
    const CPed *GetLeader() const { return m_pLeader; }
protected:
    CTask *CreateSubTask(const int iSubTaskType, const CPed *pPed);
};

template <typename T>
class CTaskComplexSeekEntityAnyMeans : public CTaskComplex
{
public:
    static const int ms_iPeriod;
    static const float ms_fTargetRadius;
    CTaskComplexSeekEntityAnyMeans(CEntity *pEntity, const int iPeriod = ms_iPeriod,
                                   const float fTargetRadius = ms_fTargetRadius);
    virtual ~CTaskComplexSeekEntityAnyMeans();  // vtable 0
    virtual CTask *Clone() const;  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_SEEK_ENTITY_ANY_MEANS; }  // vtable 5
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
    void SetEntitySeekPosCalculator(const T &entitySeekPosCalculator)
    {
        m_entitySeekPosCalculator = entitySeekPosCalculator;
    }
private:
    CEntity *m_pEntity;
    int m_iPeriod;
    float m_fTargetRadius;
    CTaskTimer m_scanTimer;
    T m_entitySeekPosCalculator;
    void ComputeSeekPos(const CPed *pPed, CVector &vSeekPos);
};

template <typename T>
const int CTaskComplexSeekEntityAnyMeans<T>::ms_iPeriod = 1000;
template <typename T>
const float CTaskComplexSeekEntityAnyMeans<T>::ms_fTargetRadius = 8.0f;

template <typename T>
CTaskComplexSeekEntityAnyMeans<T>::CTaskComplexSeekEntityAnyMeans(CEntity *pEntity, const int iPeriod,
                                                                  const float fTargetRadius)
    : m_pEntity(pEntity),
      m_iPeriod(iPeriod),
      m_fTargetRadius(fTargetRadius)
{
    if (m_pEntity)
    {
        REGREF(m_pEntity, &m_pEntity);
    }
}

template <typename T>
CTaskComplexSeekEntityAnyMeans<T>::~CTaskComplexSeekEntityAnyMeans()
{
    TIDYREF(m_pEntity, &m_pEntity);
}

template <typename T>
CTask *CTaskComplexSeekEntityAnyMeans<T>::Clone() const
{
    CTask *p = new CTaskComplexSeekEntityAnyMeans<T>(m_pEntity);
    ((CTaskComplexSeekEntityAnyMeans<T> *)p)->m_entitySeekPosCalculator = m_entitySeekPosCalculator;
    return p;
}

template <typename T>
CTask *CTaskComplexSeekEntityAnyMeans<T>::CreateNextSubTask(CPed *pPed)
{
    return NULL;
}

template <typename T>
CTask *CTaskComplexSeekEntityAnyMeans<T>::CreateFirstSubTask(CPed *pPed)
{
    CVector vTarget;
    ComputeSeekPos(pPed, vTarget);
    CVehicle *pTargetVehicle = NULL;
    const float fCruiseSpeed = 30.0f;
    const int iMode = 0;
    const int iDesiredCarModel = -1;
    const float fTargetRadius = m_fTargetRadius;
    m_scanTimer.Set(CTimer::GetTimeInMilliseconds(), m_iPeriod);
    return new CTaskComplexDriveToPoint(pTargetVehicle, vTarget, fCruiseSpeed, iMode, iDesiredCarModel, fTargetRadius,
                                        0);
}

template <typename T>
CTask *CTaskComplexSeekEntityAnyMeans<T>::ControlSubTask(CPed *pPed)
{
    if (m_pEntity == NULL)
    {
        return new CTaskComplexLeaveAnyCar(0, true, false);
    }

    if (m_scanTimer.IsOutOfTime())
    {
        m_scanTimer.Set(CTimer::GetTimeInMilliseconds(), m_iPeriod);
        CTaskComplexDriveToPoint *p = (CTaskComplexDriveToPoint *)m_pSubTask;
        CVector vTarget;
        ComputeSeekPos(pPed, vTarget);
        p->SetTarget(vTarget);
    }

    return m_pSubTask;
}

template <typename T>
void CTaskComplexSeekEntityAnyMeans<T>::ComputeSeekPos(const CPed *pPed, CVector &vSeekPos)
{
    m_entitySeekPosCalculator.ComputeEntitySeekPos(*pPed, *m_pEntity, vSeekPos);
}

typedef class CTaskComplexSeekEntityAnyMeans<CEntitySeekPosCalculatorXYOffset> TTaskComplexSeekEntityAnyMeansXYOffset;

class CTaskComplexFollowLeaderAnyMeans : public CTaskComplex
{
    CPedGroup *m_pPedGroup;
    CPed *m_pLeader;
    CVector m_vOffset;
    bool m_bUseAnyMeans;
public:
    CTaskComplexFollowLeaderAnyMeans(CPedGroup *, CPed *, const CVector &);
    virtual ~CTaskComplexFollowLeaderAnyMeans();  // vtable 0
    virtual CTask *Clone() const
    {
        return new CTaskComplexFollowLeaderAnyMeans(m_pPedGroup, m_pLeader, m_vOffset);
    }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_FOLLOW_LEADER_ANY_MEANS; }  // vtable 5
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
private:
    CTask *CreateSubTask(const int iSubTaskType, const CPed *pPed) const;
};

class CTaskComplexSeekEntityAiming : public CTaskComplex
{
    CEntity *m_pTargetEntity;
    float m_fSeekRadius;
    float m_fAimRadius;
public:
    CTaskComplexSeekEntityAiming(CEntity *pTargetEntity, const float fSeekRadius, const float fAimRadius);
    virtual ~CTaskComplexSeekEntityAiming();  // vtable 0
    virtual CTask *Clone() const
    {
        return new CTaskComplexSeekEntityAiming(m_pTargetEntity, m_fSeekRadius, m_fAimRadius);
    }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_SEEK_ENTITY_AIMING; }  // vtable 5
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
        if (GetTaskType() == CTaskTypes::TASK_COMPLEX_SEEK_ENTITY_AIMING)
        {
            if (m_pTargetEntity)
            {
                {
                    int entType = m_pTargetEntity->GetType();
                    if (UseDataFence)
                        AddDataFence();
                    CGenericGameStorage::SaveDataToWorkBuffer(&entType, 4);
                }
                switch (m_pTargetEntity->GetType())
                {
                case ENTITY_TYPE_PED:
                {
                    int slot = GettPoolPedRef((CPed *)m_pTargetEntity);
                    if (UseDataFence)
                        AddDataFence();
                    CGenericGameStorage::SaveDataToWorkBuffer(&slot, 4);
                    break;
                }
                case ENTITY_TYPE_VEHICLE:
                {
                    int slot = GettPoolVehicleRef((CVehicle *)m_pTargetEntity);
                    if (UseDataFence)
                        AddDataFence();
                    CGenericGameStorage::SaveDataToWorkBuffer(&slot, 4);
                    break;
                }
                case ENTITY_TYPE_OBJECT:
                {
                    int slot = GettPoolObjRef((CObject *)m_pTargetEntity);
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
            CGenericGameStorage::SaveDataToWorkBuffer(&m_fSeekRadius, 4);
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_fAimRadius, 4);
        }
        else
            ClassSerializeError(CTaskTypes::TASK_COMPLEX_SEEK_ENTITY_AIMING, GetTaskType());
    }  // vtable 8
    static CTask *CreateTask()
    {
        int entType;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&entType, 4);
        CEntity *m_pTargetEntity = NULL;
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
        float m_fSeekRadius;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_fSeekRadius, 4);
        float m_fAimRadius;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_fAimRadius, 4);
        CTask *task = new CTaskComplexSeekEntityAiming(m_pTargetEntity, m_fSeekRadius, m_fAimRadius);
        return task;
    }
};

class CTaskComplexFollowPedFootsteps : public CTaskComplex
{
public:
    static const float ms_fKeepWithinRadius;
    static const float ms_fTooCloseRadius;
    static const float ms_fGotoPointRadius;
    static const float ms_fRunToKeepUpRadius;
    static const uint32 ms_iMsecsInterval;
    static const uint32 ms_iLosFreq;
    static const float ms_fSeekEntityRadius;
private:
    CPed *m_pTargetPed;
    uint32 m_LastTime;
    uint32 m_LastLosTime;
    CPointRoute *m_PointRoute;
    int16 m_MoveState;
    uint16 m_bLastLosClear : 1;
public:
    CTaskComplexFollowPedFootsteps(CPed *pTargetPed);
    virtual ~CTaskComplexFollowPedFootsteps();  // vtable 0
    virtual CTask *Clone() const { return new CTaskComplexFollowPedFootsteps(m_pTargetPed); }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_FOLLOW_PED_FOOTSTEPS; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *CreateSubTask(const int iTaskType, const CPed *pPed);  // vtable 13
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
    CPed *GetTargetPed() const { return m_pTargetPed; }
};
