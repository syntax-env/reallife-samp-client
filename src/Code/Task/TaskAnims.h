#pragma once

#include "../Animation/AnimManagerData.h"
#include "../Core/Endianness.h"
#include "../Core/dma.h"
#include "../Maths/Vector.h"
#include "Task.h"
#include "TaskTimer.h"
#include "TaskTypes.h"
#include "../Animation/AnimBlendAssociation.h"
#include "../Animation/AnimManager.h"
#include "../SaveLoad/GenericGameStorage.h"

class CAnimBlendAssociation;
class CAnimBlendHierarchy;
#include <string.h>

class CAnimNameDescriptor;
class CEvent;
class CHandObject;
class CPed;
class CTask;

// not in the DWARF (the original's declaration isn't known): the tasks' Serialize calls it on a type mismatch
void ClassSerializeError(int expected, int actual);

class CAnimNameDescriptor
{
public:
    // clang-format off
    // Clear() on its own line: the DWARF's inlined Clear is two lines below the constructor's
    CAnimNameDescriptor()
    {
        Clear();
    }
    // clang-format on
    CAnimNameDescriptor(const char *pAnimName, const char *pGroupName)
    {
        strcpy(m_animName, pAnimName);
        strcpy(m_animGroupName, pGroupName);
    }
    CAnimNameDescriptor(const CAnimNameDescriptor &src) { From(src); }
    // inline: the original has no out-of-line copy and script10.cpp's users call none
    ~CAnimNameDescriptor() {}
    CAnimNameDescriptor &operator=(const CAnimNameDescriptor &src)
    {
        // through From, as the DWARF's inlined copies have it (TaskGoTo.cpp's CPatrolRoute users)
        From(src);
        return *this;
    }
    bool operator==(const CAnimNameDescriptor &src) const
    {
        return strcmp(m_animName, src.m_animName) == 0 && strcmp(m_animGroupName, src.m_animGroupName) == 0;
    }
    bool operator!=(const CAnimNameDescriptor &src) const { return !(*this == src); }
    void Clear()
    {
        // strcpy with "": the line table puts each store at a call's column, its buffer 7 columns on
        // (memset(x, 0, 1) would fit too; unconfirmed)
        strcpy(m_animName, "");
        strcpy(m_animGroupName, "");
    }
    bool IsEmpty() const { return m_animName[0] == 0; }
    const char *GetName() const { return m_animName; }
    const char *GetGroupName() const { return m_animGroupName; }
private:
    // the members after the methods, as the original's DWARF declares them
    char m_animName[24];
    char m_animGroupName[16];
    void From(const CAnimNameDescriptor &src)
    {
        strcpy(m_animName, src.m_animName);
        strcpy(m_animGroupName, src.m_animGroupName);
    }
};

class CDefaultAnimCallback
{
public:
    CDefaultAnimCallback();
    ~CDefaultAnimCallback();
    // inline (TaskAnims.h:95); the original keeps this unit's copy
    static void DefaultAnimCB(CAnimBlendAssociation *pAnim, void *pData) {}
};

class CTaskSimpleAnim : public CTaskSimple
{
protected:
    CAnimBlendAssociation *m_pAnim;
    uint8 m_bIsFinished : 1;
    uint8 m_bDontInterrupt : 1;
    uint8 m_bHoldLastFrame : 1;
    uint8 m_bDontBlendOut : 1;
    uint8 m_bRunInSequence : 1;
    uint8 m_bOffsetAtEnd : 1;
    uint8 m_bOffsetAvailable : 1;
public:
    CTaskSimpleAnim(const bool);
    virtual ~CTaskSimpleAnim();  // vtable 0
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    static void FinishRunAnimCB(CAnimBlendAssociation *pAnim, void *pData);
};

class CTaskSimpleRunAnim : public CTaskSimpleAnim
{
protected:
    AssocGroupId m_animGroup;
    AnimationId m_animID;
    float m_fBlendDelta;
    uint16 m_iTaskType;
public:
    CTaskSimpleRunAnim(const AssocGroupId, const AnimationId, const float, const bool);
    CTaskSimpleRunAnim(const AssocGroupId, const AnimationId, const float, const int, const char *, const bool);
    virtual CTask *Clone() const
    {
        return new CTaskSimpleRunAnim(m_animGroup, m_animID, m_fBlendDelta, m_bHoldLastFrame);
    }  // vtable 2
    virtual int GetTaskType() const { return m_iTaskType; }  // vtable 5
    virtual bool ProcessPed(CPed *pPed);  // vtable 9
protected:
    void StartAnim(CPed *pPed);
};

class CTaskSimpleRunNamedAnim : public CTaskSimpleAnim
{
protected:
    char m_animName[24];
    char m_animGroupName[16];
    float m_fBlendDelta;
    CAnimBlendHierarchy *m_pAnimHierarchy;
    int m_iTime;
    CTaskTimer m_timer;
    CVector m_offsetAtEnd;
    int32 m_flags;
    int16 m_animID;
public:
    // explicit (unlike its siblings): its vtable and inline virtuals come first in TaskAnims.o, as in the original
    virtual ~CTaskSimpleRunNamedAnim() {}
    CTaskSimpleRunNamedAnim(const char *, const char *, const int32, const float, const int, const bool, const bool,
                            const bool, const bool);
    virtual CTask *Clone() const
    {
        return new CTaskSimpleRunNamedAnim(m_animName, m_animGroupName, m_flags, m_fBlendDelta, m_iTime,
                                           m_bDontInterrupt, m_bRunInSequence, m_bOffsetAtEnd, m_bHoldLastFrame);
    }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_NAMED_ANIM; }  // vtable 5
    virtual bool ProcessPed(CPed *pPed);  // vtable 9
    bool GetIsDontInterrupt() { return m_bDontInterrupt; }
    float GetBlendDelta();
    virtual void Serialize()
    {
        {
            int taskType = GetTaskType();
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&taskType, 4);
        }
        if (CTaskTypes::TASK_SIMPLE_NAMED_ANIM == GetTaskType())
        {
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(m_animName, 24);
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(m_animGroupName, 16);
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_flags, 4);
            {
                float tmp = m_fBlendDelta;
                if (UseDataFence)
                    AddDataFence();
                CGenericGameStorage::SaveDataToWorkBuffer(&tmp, 4);
            }
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_iTime, 4);
        }
        else
            ClassSerializeError(CTaskTypes::TASK_SIMPLE_NAMED_ANIM, GetTaskType());
    }  // vtable 8
    static CTask *CreateTask()
    {
        if (UseDataFence)
            ReadDataFence();
        char m_animName[24];
        CGenericGameStorage::LoadDataFromWorkBuffer(m_animName, sizeof(m_animName));
        if (UseDataFence)
            ReadDataFence();
        char m_animGroupName[16];
        CGenericGameStorage::LoadDataFromWorkBuffer(m_animGroupName, sizeof(m_animGroupName));
        if (UseDataFence)
            ReadDataFence();
        int m_flags;
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_flags, sizeof(m_flags));
        if (UseDataFence)
            ReadDataFence();
        float m_fBlendDelta;
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_fBlendDelta, sizeof(m_fBlendDelta));
        if (UseDataFence)
            ReadDataFence();
        int m_iTime;
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_iTime, sizeof(m_iTime));
        CAnimBlock *pAnimBlock = CAnimManager::GetAnimationBlock(m_animGroupName);
        if (pAnimBlock && pAnimBlock->m_loaded)
        {
            // the saved m_iTime isn't used: the task is recreated with no time limit (-1)
            CTask *task = new CTaskSimpleRunNamedAnim(m_animName, m_animGroupName, m_flags, m_fBlendDelta, -1, false,
                                                      false, false, false);
            return task;
        }
        return NULL;
    }
protected:
    void StartAnim(CPed *pPed);
    void OffsetPedPosition(CPed *pPed);
    static void FinishRunAnimMovePedCB(CAnimBlendAssociation *pAnim, void *pData);
    CTaskSimpleRunNamedAnim()
        : CTaskSimpleAnim(false)
    {
    }
};

class CTaskSimpleRunTimedAnim : public CTaskSimpleAnim
{
protected:
    AssocGroupId m_animGroup;
    AnimationId m_animID;
    float m_fBlendDelta;
    float m_fBlendOutDelta;
    int m_iDuration;
    CTaskTimer m_timer;
    uint16 m_iTaskType;
public:
    CTaskSimpleRunTimedAnim(const AssocGroupId, const AnimationId, const float, const float, const int, const bool);
    CTaskSimpleRunTimedAnim(const AssocGroupId, const AnimationId, const float, const float, const int, const int,
                            const char *, const bool);
    virtual CTask *Clone() const
    {
        return new CTaskSimpleRunTimedAnim(m_animGroup, m_animID, m_fBlendDelta, m_fBlendOutDelta, m_iDuration,
                                           m_bHoldLastFrame);
    }  // vtable 2
    virtual int GetTaskType() const { return m_iTaskType; }  // vtable 5
    virtual bool ProcessPed(CPed *pPed);  // vtable 9
    virtual void Serialize()
    {
        {
            int taskType = GetTaskType();
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&taskType, 4);
        }
        if (m_iTaskType == GetTaskType())
        {
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_animGroup, 4);
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_animID, 4);
            {
                float tmp = m_fBlendDelta;
                if (UseDataFence)
                    AddDataFence();
                CGenericGameStorage::SaveDataToWorkBuffer(&tmp, 4);
            }
            {
                float tmp = m_fBlendOutDelta;
                if (UseDataFence)
                    AddDataFence();
                CGenericGameStorage::SaveDataToWorkBuffer(&tmp, 4);
            }
        }
        else
            ClassSerializeError(m_iTaskType, GetTaskType());
    }  // vtable 8
    static CTask *CreateTask();
protected:
    void StartAnim(CPed *pPed);
};

class CTaskSimpleRunAnimLoopedMiddle : public CTaskSimpleAnim
{
protected:
    AssocGroupId m_animGroup;
    AnimationId m_animID;
    int32 m_flags;
    char m_animName[24];
    char m_animGroupName[16];
    CAnimBlendHierarchy *m_pAnimHierarchy;
    float m_fBlendDelta;
    float m_loopStartRatio;
    float m_loopEndRatio;
    float m_loopStartTime;
    float m_loopEndTime;
    int32 m_loopTime;
    CTaskTimer m_timer;
    uint16 m_iTaskType;
public:
    CTaskSimpleRunAnimLoopedMiddle(const AssocGroupId, const AnimationId, const float, float, float, int32, const bool);
    CTaskSimpleRunAnimLoopedMiddle(const char *, const char *, const int32, const float, float, float, int32,
                                   const bool);
    virtual CTask *Clone() const
    {
        if (m_pAnimHierarchy)
            return new CTaskSimpleRunAnimLoopedMiddle(m_animName, m_animGroupName, m_flags, m_fBlendDelta,
                                                      m_loopStartRatio, m_loopEndRatio, m_loopTime, m_bHoldLastFrame);
        else
            return new CTaskSimpleRunAnimLoopedMiddle(m_animGroup, m_animID, m_fBlendDelta, m_loopStartRatio,
                                                      m_loopEndRatio, m_loopTime, m_bHoldLastFrame);
    }  // vtable 2
    virtual int GetTaskType() const { return m_iTaskType; }  // vtable 5
    virtual bool ProcessPed(CPed *pPed);  // vtable 9
protected:
    void StartAnim(CPed *pPed);
};

class CTaskSimpleHitFromFront : public CTaskSimpleRunAnim
{
public:
    // inline: CTaskComplexHit(ByGun)Response::CreateFirstSubTask inlines it
    CTaskSimpleHitFromFront()
        : CTaskSimpleRunAnim(ANIM_STD_PED, ANIM_STD_HIT_FRONT, 4.0f, CTaskTypes::TASK_SIMPLE_HIT_FRONT, "HitFromFront",
                             false)
    {
    }
    virtual CTask *Clone() const { return new CTaskSimpleHitFromFront(); }  // vtable 2
    virtual bool IsInterruptable(const CPed *) const { return false; }  // vtable 11
    virtual void Serialize()
    {
        {
            int taskType = GetTaskType();
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&taskType, 4);
        }
        if (GetTaskType() == CTaskTypes::TASK_SIMPLE_HIT_FRONT)
        {
        }
        else
            ClassSerializeError(CTaskTypes::TASK_SIMPLE_HIT_FRONT, GetTaskType());
    }  // vtable 8
    static CTask *CreateTask()
    {
        CTask *task = new CTaskSimpleHitFromFront();
        return task;
    }
};

class CTaskSimpleHitFromBack : public CTaskSimpleRunAnim
{
public:
    // inline: CTaskComplexHit(ByGun)Response::CreateFirstSubTask inlines it
    CTaskSimpleHitFromBack()
        : CTaskSimpleRunAnim(ANIM_STD_PED, ANIM_STD_HIT_BACK, 4.0f, CTaskTypes::TASK_SIMPLE_HIT_BACK, "HitFromBack",
                             false)
    {
    }
    virtual CTask *Clone() const { return new CTaskSimpleHitFromBack(); }  // vtable 2
    virtual bool IsInterruptable(const CPed *) const { return false; }  // vtable 11
    virtual void Serialize()
    {
        {
            int taskType = GetTaskType();
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&taskType, 4);
        }
        if (GetTaskType() == CTaskTypes::TASK_SIMPLE_HIT_BACK)
        {
        }
        else
            ClassSerializeError(CTaskTypes::TASK_SIMPLE_HIT_BACK, GetTaskType());
    }  // vtable 8
    static CTask *CreateTask()
    {
        CTask *task = new CTaskSimpleHitFromBack();
        return task;
    }
};

class CTaskSimpleHitFromBehind : public CTaskSimpleRunAnim
{
public:
    CTaskSimpleHitFromBehind()
        : CTaskSimpleRunAnim(ANIM_STD_PED, ANIM_STD_HIT_BEHIND, 4.0f, CTaskTypes::TASK_SIMPLE_HIT_BEHIND,
                             "HitFromBehind", false)
    {
    }
    virtual CTask *Clone() const { return new CTaskSimpleHitFromBehind(); }  // vtable 2
    virtual bool IsInterruptable(const CPed *) const { return false; }  // vtable 11
    virtual void Serialize()
    {
        {
            int taskType = GetTaskType();
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&taskType, 4);
        }
        if (GetTaskType() == CTaskTypes::TASK_SIMPLE_HIT_BEHIND)
        {
        }
        else
            ClassSerializeError(CTaskTypes::TASK_SIMPLE_HIT_BEHIND, GetTaskType());
    }  // vtable 8
    static CTask *CreateTask()
    {
        CTask *task = new CTaskSimpleHitFromBehind();
        return task;
    }
};

class CTaskSimpleHitFromLeft : public CTaskSimpleRunAnim
{
public:
    // inline: CTaskComplexHit(ByGun)Response::CreateFirstSubTask inlines it
    CTaskSimpleHitFromLeft()
        : CTaskSimpleRunAnim(ANIM_STD_PED, ANIM_STD_HIT_LEFT, 4.0f, CTaskTypes::TASK_SIMPLE_HIT_LEFT, "HitFromLeft",
                             false)
    {
    }
    virtual CTask *Clone() const { return new CTaskSimpleHitFromLeft(); }  // vtable 2
    virtual bool IsInterruptable(const CPed *) const { return false; }  // vtable 11
    virtual void Serialize()
    {
        {
            int taskType = GetTaskType();
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&taskType, 4);
        }
        if (GetTaskType() == CTaskTypes::TASK_SIMPLE_HIT_LEFT)
        {
        }
        else
            ClassSerializeError(CTaskTypes::TASK_SIMPLE_HIT_LEFT, GetTaskType());
    }  // vtable 8
    static CTask *CreateTask()
    {
        CTask *task = new CTaskSimpleHitFromLeft();
        return task;
    }
};

class CTaskSimpleHitFromRight : public CTaskSimpleRunAnim
{
public:
    // inline: CTaskComplexHit(ByGun)Response::CreateFirstSubTask inlines it
    CTaskSimpleHitFromRight()
        : CTaskSimpleRunAnim(ANIM_STD_PED, ANIM_STD_HIT_RIGHT, 4.0f, CTaskTypes::TASK_SIMPLE_HIT_RIGHT, "HitFromRight",
                             false)
    {
    }
    virtual CTask *Clone() const { return new CTaskSimpleHitFromRight(); }  // vtable 2
    virtual bool IsInterruptable(const CPed *) const { return false; }  // vtable 11
    virtual void Serialize()
    {
        {
            int taskType = GetTaskType();
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&taskType, 4);
        }
        if (GetTaskType() == CTaskTypes::TASK_SIMPLE_HIT_RIGHT)
        {
        }
        else
            ClassSerializeError(CTaskTypes::TASK_SIMPLE_HIT_RIGHT, GetTaskType());
    }  // vtable 8
    static CTask *CreateTask()
    {
        CTask *task = new CTaskSimpleHitFromRight();
        return task;
    }
};

class CTaskSimpleHitByGunFromFront : public CTaskSimpleRunAnim
{
public:
    // inline: CTaskComplexHit(ByGun)Response::CreateFirstSubTask inlines it
    CTaskSimpleHitByGunFromFront()
        : CTaskSimpleRunAnim(ANIM_STD_PED, ANIM_STD_HITBYGUN_FRONT, 4.0f, CTaskTypes::TASK_SIMPLE_HIT_BY_GUN_FRONT,
                             "HitByGunFromFront", false)
    {
    }
    virtual CTask *Clone() const { return new CTaskSimpleHitByGunFromFront(); }  // vtable 2
    virtual bool IsInterruptable(const CPed *) const { return false; }  // vtable 11
    virtual void Serialize()
    {
        {
            int taskType = GetTaskType();
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&taskType, 4);
        }
        if (GetTaskType() == CTaskTypes::TASK_SIMPLE_HIT_BY_GUN_FRONT)
        {
        }
        else
            ClassSerializeError(CTaskTypes::TASK_SIMPLE_HIT_BY_GUN_FRONT, GetTaskType());
    }  // vtable 8
    static CTask *CreateTask()
    {
        CTask *task = new CTaskSimpleHitByGunFromFront();
        return task;
    }
};

class CTaskSimpleHitByGunFromRear : public CTaskSimpleRunAnim
{
public:
    // inline: CTaskComplexHit(ByGun)Response::CreateFirstSubTask inlines it
    CTaskSimpleHitByGunFromRear()
        : CTaskSimpleRunAnim(ANIM_STD_PED, ANIM_STD_HITBYGUN_BACK, 4.0f, CTaskTypes::TASK_SIMPLE_HIT_BY_GUN_BACK,
                             "HitByGunFromRear", false)
    {
    }
    virtual CTask *Clone() const { return new CTaskSimpleHitByGunFromRear(); }  // vtable 2
    virtual bool IsInterruptable(const CPed *) const { return false; }  // vtable 11
    virtual void Serialize()
    {
        {
            int taskType = GetTaskType();
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&taskType, 4);
        }
        if (GetTaskType() == CTaskTypes::TASK_SIMPLE_HIT_BY_GUN_BACK)
        {
        }
        else
            ClassSerializeError(CTaskTypes::TASK_SIMPLE_HIT_BY_GUN_BACK, GetTaskType());
    }  // vtable 8
    static CTask *CreateTask()
    {
        CTask *task = new CTaskSimpleHitByGunFromRear();
        return task;
    }
};

class CTaskSimpleHitByGunFromLeft : public CTaskSimpleRunAnim
{
public:
    // inline: CTaskComplexHit(ByGun)Response::CreateFirstSubTask inlines it
    CTaskSimpleHitByGunFromLeft()
        : CTaskSimpleRunAnim(ANIM_STD_PED, ANIM_STD_HITBYGUN_LEFT, 4.0f, CTaskTypes::TASK_SIMPLE_HIT_BY_GUN_LEFT,
                             "HitByGunFromLeft", false)
    {
    }
    virtual CTask *Clone() const { return new CTaskSimpleHitByGunFromLeft(); }  // vtable 2
    virtual bool IsInterruptable(const CPed *) const { return false; }  // vtable 11
    virtual void Serialize()
    {
        {
            int taskType = GetTaskType();
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&taskType, 4);
        }
        if (GetTaskType() == CTaskTypes::TASK_SIMPLE_HIT_BY_GUN_LEFT)
        {
        }
        else
            ClassSerializeError(CTaskTypes::TASK_SIMPLE_HIT_BY_GUN_LEFT, GetTaskType());
    }  // vtable 8
    static CTask *CreateTask()
    {
        CTask *task = new CTaskSimpleHitByGunFromLeft();
        return task;
    }
};

class CTaskSimpleHitByGunFromRight : public CTaskSimpleRunAnim
{
public:
    // inline: CTaskComplexHit(ByGun)Response::CreateFirstSubTask inlines it
    CTaskSimpleHitByGunFromRight()
        : CTaskSimpleRunAnim(ANIM_STD_PED, ANIM_STD_HITBYGUN_RIGHT, 4.0f, CTaskTypes::TASK_SIMPLE_HIT_BY_GUN_RIGHT,
                             "HitByGunFromRight", false)
    {
    }
    virtual CTask *Clone() const { return new CTaskSimpleHitByGunFromRight(); }  // vtable 2
    virtual bool IsInterruptable(const CPed *) const { return false; }  // vtable 11
    virtual void Serialize()
    {
        {
            int taskType = GetTaskType();
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&taskType, 4);
        }
        if (GetTaskType() == CTaskTypes::TASK_SIMPLE_HIT_BY_GUN_RIGHT)
        {
        }
        else
            ClassSerializeError(CTaskTypes::TASK_SIMPLE_HIT_BY_GUN_RIGHT, GetTaskType());
    }  // vtable 8
    static CTask *CreateTask()
    {
        CTask *task = new CTaskSimpleHitByGunFromRight();
        return task;
    }
};

class CTaskSimpleHitWall : public CTaskSimpleRunAnim
{
public:
    CTaskSimpleHitWall()
        : CTaskSimpleRunAnim(ANIM_STD_PED, ANIM_STD_HIT_WALL, 4.0f, CTaskTypes::TASK_SIMPLE_HIT_WALL, "HitWall", false)
    {
    }
    virtual CTask *Clone() const { return new CTaskSimpleHitWall(); }  // vtable 2
    virtual bool IsInterruptable(const CPed *) const { return false; }  // vtable 11
    virtual void Serialize()
    {
        {
            int taskType = GetTaskType();
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&taskType, 4);
        }
        if (GetTaskType() == CTaskTypes::TASK_SIMPLE_HIT_WALL)
        {
        }
        else
            ClassSerializeError(CTaskTypes::TASK_SIMPLE_HIT_WALL, GetTaskType());
    }  // vtable 8
    static CTask *CreateTask()
    {
        CTask *task = new CTaskSimpleHitWall();
        return task;
    }
};

class CTaskSimpleCower : public CTaskSimpleRunAnim
{
public:
    CTaskSimpleCower()
        : CTaskSimpleRunAnim(ANIM_STD_PED, ANIM_STD_HANDSCOWER, 4.0f, CTaskTypes::TASK_SIMPLE_COWER, "Cower", false)
    {
    }
    virtual CTask *Clone() const { return new CTaskSimpleCower(); }  // vtable 2
    virtual bool IsInterruptable(const CPed *) const { return false; }  // vtable 11
    virtual void Serialize()
    {
        {
            int taskType = GetTaskType();
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&taskType, 4);
        }
        if (GetTaskType() == CTaskTypes::TASK_SIMPLE_COWER)
        {
        }
        else
            ClassSerializeError(CTaskTypes::TASK_SIMPLE_COWER, GetTaskType());
    }  // vtable 8
    static CTask *CreateTask()
    {
        CTask *task = new CTaskSimpleCower();
        return task;
    }
};

class CTaskSimpleHailTaxi : public CTaskSimpleRunAnim
{
public:
    CTaskSimpleHailTaxi()
        : CTaskSimpleRunAnim(ANIM_STD_PED, ANIM_STD_HAILTAXI, 4.0f, CTaskTypes::TASK_SIMPLE_HAIL_TAXI, "HailTaxi",
                             false)
    {
    }
    virtual CTask *Clone() const { return new CTaskSimpleHailTaxi(); }  // vtable 2
    virtual bool IsInterruptable(const CPed *) const { return false; }  // vtable 11
    virtual void Serialize()
    {
        {
            int taskType = GetTaskType();
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&taskType, 4);
        }
        if (GetTaskType() == CTaskTypes::TASK_SIMPLE_HAIL_TAXI)
        {
        }
        else
            ClassSerializeError(CTaskTypes::TASK_SIMPLE_HAIL_TAXI, GetTaskType());
    }  // vtable 8
    static CTask *CreateTask()
    {
        CTask *task = new CTaskSimpleHailTaxi();
        return task;
    }
};

class CTaskSimpleScratchHead : public CTaskSimpleRunAnim
{
public:
    CTaskSimpleScratchHead()
        : CTaskSimpleRunAnim(ANIM_STD_PED, ANIM_STD_XPRESS_SCRATCH, 4.0f, CTaskTypes::TASK_SIMPLE_SCRATCH_HEAD,
                             "ScratchHead", false)
    {
    }
    virtual CTask *Clone() const { return new CTaskSimpleScratchHead(); }  // vtable 2
    virtual bool IsInterruptable(const CPed *) const { return false; }  // vtable 11
    virtual void Serialize()
    {
        {
            int taskType = GetTaskType();
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&taskType, 4);
        }
        if (GetTaskType() == CTaskTypes::TASK_SIMPLE_SCRATCH_HEAD)
        {
        }
        else
            ClassSerializeError(CTaskTypes::TASK_SIMPLE_SCRATCH_HEAD, GetTaskType());
    }  // vtable 8
    static CTask *CreateTask()
    {
        CTask *task = new CTaskSimpleScratchHead();
        return task;
    }
};

class CTaskSimpleUseAtm : public CTaskSimpleRunAnim
{
public:
    CTaskSimpleUseAtm()
        : CTaskSimpleRunAnim(ANIM_STD_PED, ANIM_STD_ATM, 4.0f, CTaskTypes::TASK_SIMPLE_USE_ATM, "UseAtm", false)
    {
    }
    virtual CTask *Clone() const { return new CTaskSimpleUseAtm(); }  // vtable 2
    virtual bool IsInterruptable(const CPed *) const { return false; }  // vtable 11
    virtual void Serialize()
    {
        {
            int taskType = GetTaskType();
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&taskType, 4);
        }
        if (GetTaskType() == CTaskTypes::TASK_SIMPLE_USE_ATM)
        {
        }
        else
            ClassSerializeError(CTaskTypes::TASK_SIMPLE_USE_ATM, GetTaskType());
    }  // vtable 8
    static CTask *CreateTask()
    {
        CTask *task = new CTaskSimpleUseAtm();
        return task;
    }
};

class CTaskSimpleAbseil : public CTaskSimpleRunAnim
{
public:
    CTaskSimpleAbseil()
        : CTaskSimpleRunAnim(ANIM_STD_PED, ANIM_STD_ABSEIL, 4.0f, CTaskTypes::TASK_SIMPLE_ABSEIL, "Abseil", false)
    {
    }
    virtual CTask *Clone() const { return new CTaskSimpleAbseil(); }  // vtable 2
    virtual bool IsInterruptable(const CPed *) const { return false; }  // vtable 11
    virtual void Serialize()
    {
        {
            int taskType = GetTaskType();
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&taskType, 4);
        }
        if (GetTaskType() == CTaskTypes::TASK_SIMPLE_ABSEIL)
        {
        }
        else
            ClassSerializeError(CTaskTypes::TASK_SIMPLE_ABSEIL, GetTaskType());
    }  // vtable 8
    static CTask *CreateTask()
    {
        CTask *task = new CTaskSimpleAbseil();
        return task;
    }
};

class CTaskSimpleHandsUp : public CTaskSimpleRunTimedAnim
{
public:
    CTaskSimpleHandsUp(const int iDuration)
        : CTaskSimpleRunTimedAnim(ANIM_STD_PED, ANIM_STD_HANDSUP, 4.0f, -4.0f, iDuration,
                                  CTaskTypes::TASK_SIMPLE_HANDS_UP, "HandsUp", false)
    {
    }
    virtual CTask *Clone() const { return new CTaskSimpleHandsUp(m_iDuration); }  // vtable 2
    virtual bool IsInterruptable(const CPed *) const { return false; }  // vtable 11
    virtual void Serialize()
    {
        {
            int taskType = GetTaskType();
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&taskType, 4);
        }
        if (GetTaskType() == CTaskTypes::TASK_SIMPLE_HANDS_UP)
        {
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_iDuration, 4);
        }
        else
            ClassSerializeError(CTaskTypes::TASK_SIMPLE_HANDS_UP, GetTaskType());
    }  // vtable 8
    static CTask *CreateTask()
    {
        int m_iDuration;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_iDuration, sizeof(m_iDuration));
        CTask *task = new CTaskSimpleHandsUp(m_iDuration);
        return task;
    }
};

class CTaskSimpleChat : public CTaskSimpleRunTimedAnim
{
public:
    CTaskSimpleChat(const int iDuration)
        : CTaskSimpleRunTimedAnim(ANIM_STD_PED, ANIM_STD_CHAT, 4.0f, -4.0f, iDuration, CTaskTypes::TASK_SIMPLE_CHAT,
                                  "Chat", false)
    {
    }
    virtual CTask *Clone() const { return new CTaskSimpleChat(m_iDuration); }  // vtable 2
    virtual bool IsInterruptable(const CPed *) const { return false; }  // vtable 11
    virtual void Serialize()
    {
        {
            int taskType = GetTaskType();
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&taskType, 4);
        }
        if (GetTaskType() == CTaskTypes::TASK_SIMPLE_CHAT)
        {
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_iDuration, 4);
        }
        else
            ClassSerializeError(CTaskTypes::TASK_SIMPLE_CHAT, GetTaskType());
    }  // vtable 8
    static CTask *CreateTask()
    {
        int m_iDuration;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_iDuration, sizeof(m_iDuration));
        CTask *task = new CTaskSimpleChat(m_iDuration);
        return task;
    }
};

class CTaskSimpleHailTaxiAndPause : public CTaskSimpleRunTimedAnim
{
public:
    CTaskSimpleHailTaxiAndPause(const int iDuration)
        : CTaskSimpleRunTimedAnim(ANIM_STD_PED, ANIM_STD_HAILTAXI, 4.0f, -4.0f, iDuration,
                                  CTaskTypes::TASK_SIMPLE_HAIL_TAXI_PAUSE, "HailTaxiAndPause", false)
    {
    }
    virtual CTask *Clone() const { return new CTaskSimpleHailTaxiAndPause(m_iDuration); }  // vtable 2
    virtual bool IsInterruptable(const CPed *) const { return false; }  // vtable 11
    virtual void Serialize()
    {
        {
            int taskType = GetTaskType();
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&taskType, 4);
        }
        if (GetTaskType() == CTaskTypes::TASK_SIMPLE_HAIL_TAXI_PAUSE)
        {
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_iDuration, 4);
        }
        else
            ClassSerializeError(CTaskTypes::TASK_SIMPLE_HAIL_TAXI_PAUSE, GetTaskType());
    }  // vtable 8
    static CTask *CreateTask()
    {
        int m_iDuration;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_iDuration, sizeof(m_iDuration));
        CTask *task = new CTaskSimpleHailTaxiAndPause(m_iDuration);
        return task;
    }
};

class CTaskSimpleLookAbout : public CTaskSimpleRunTimedAnim
{
public:
    CTaskSimpleLookAbout(const int iDuration)
        : CTaskSimpleRunTimedAnim(ANIM_STD_PED, ANIM_STD_IDLE_HBHB, 4.0f, -4.0f, iDuration,
                                  CTaskTypes::TASK_SIMPLE_LOOK_ABOUT, "LookAbout", false)
    {
    }
    virtual CTask *Clone() const { return new CTaskSimpleLookAbout(m_iDuration); }  // vtable 2
    virtual bool IsInterruptable(const CPed *) const { return false; }  // vtable 11
    virtual void Serialize()
    {
        {
            int taskType = GetTaskType();
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&taskType, 4);
        }
        if (GetTaskType() == CTaskTypes::TASK_SIMPLE_LOOK_ABOUT)
        {
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_iDuration, 4);
        }
        else
            ClassSerializeError(CTaskTypes::TASK_SIMPLE_LOOK_ABOUT, GetTaskType());
    }  // vtable 8
    static CTask *CreateTask()
    {
        int m_iDuration;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_iDuration, sizeof(m_iDuration));
        CTask *task = new CTaskSimpleLookAbout(m_iDuration);
        return task;
    }
};

class CTaskSimpleDetonate : public CTaskSimpleRunTimedAnim
{
public:
    CTaskSimpleDetonate(const int iDuration)
        : CTaskSimpleRunTimedAnim(ANIM_STD_PED, ANIM_STD_DETONATE, 4.0f, -4.0f, iDuration,
                                  CTaskTypes::TASK_SIMPLE_DETONATE, "Detonate", false)
    {
    }
    virtual CTask *Clone() const { return new CTaskSimpleDetonate(m_iDuration); }  // vtable 2
    virtual bool IsInterruptable(const CPed *) const { return false; }  // vtable 11
    virtual void Serialize()
    {
        {
            int taskType = GetTaskType();
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&taskType, 4);
        }
        if (GetTaskType() == CTaskTypes::TASK_SIMPLE_DETONATE)
        {
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_iDuration, 4);
        }
        else
            ClassSerializeError(CTaskTypes::TASK_SIMPLE_DETONATE, GetTaskType());
    }  // vtable 8
    static CTask *CreateTask()
    {
        int m_iDuration;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_iDuration, sizeof(m_iDuration));
        CTask *task = new CTaskSimpleDetonate(m_iDuration);
        return task;
    }
};

class CTaskSimplePlayHandSignalAnim : public CTaskSimpleAnim
{
    AnimationId m_animId;
    float m_fBlendDelta;
    bool m_useFatHands;
    CHandObject *m_pLeftHand;
    CHandObject *m_pRightHand;
public:
    CTaskSimplePlayHandSignalAnim(const AnimationId, const float, bool8, const bool);
    virtual ~CTaskSimplePlayHandSignalAnim();  // vtable 0
    virtual CTask *Clone() const
    {
        return new CTaskSimplePlayHandSignalAnim(m_animId, m_fBlendDelta, m_useFatHands, m_bHoldLastFrame);
    }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_HANDSIGNAL_ANIM; }  // vtable 5
    virtual bool ProcessPed(CPed *pPed);  // vtable 9
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual void Serialize()
    {
        {
            int taskType = GetTaskType();
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&taskType, 4);
        }
        if (CTaskTypes::TASK_SIMPLE_HANDSIGNAL_ANIM == GetTaskType())
        {
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_animId, 4);
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_fBlendDelta, 4);
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_useFatHands, 1);
            {
                int8 bhold = m_bHoldLastFrame;
                if (UseDataFence)
                    AddDataFence();
                CGenericGameStorage::SaveDataToWorkBuffer(&bhold, 1);
            }
        }
        else
            ClassSerializeError(CTaskTypes::TASK_SIMPLE_HANDSIGNAL_ANIM, GetTaskType());
    }  // vtable 8
    static CTask *CreateTask()
    {
        AnimationId m_animId;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_animId, sizeof(m_animId));
        float m_fBlendDelta;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_fBlendDelta, sizeof(m_fBlendDelta));
        bool m_useFatHands;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_useFatHands, sizeof(m_useFatHands));
        int8 m_bHoldLastFrame;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_bHoldLastFrame, sizeof(m_bHoldLastFrame));
        CTask *task = new CTaskSimplePlayHandSignalAnim(m_animId, m_fBlendDelta, m_useFatHands, m_bHoldLastFrame);
        return task;
    }
private:
    void StartAnim(CPed *pPed);
};

class CTaskComplexPlayHandSignalAnim : public CTaskComplex
{
    AnimationId m_animId;
    float m_fBlendDelta;
    uint8 m_referencedLeft : 1;
    uint8 m_referencedRight : 1;
    uint8 m_referencedAnims : 1;
    uint8 m_useFatHands : 1;
    static int32 ms_animBlock;
public:
    CTaskComplexPlayHandSignalAnim(const AnimationId, const float);
    virtual ~CTaskComplexPlayHandSignalAnim();  // vtable 0
    virtual CTask *Clone() const { return new CTaskComplexPlayHandSignalAnim(m_animId, m_fBlendDelta); }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_HANDSIGNAL_ANIM; }  // vtable 5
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
        if (CTaskTypes::TASK_COMPLEX_HANDSIGNAL_ANIM == GetTaskType())
        {
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_animId, 4);
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_fBlendDelta, 4);
        }
        else
            ClassSerializeError(CTaskTypes::TASK_COMPLEX_HANDSIGNAL_ANIM, GetTaskType());
    }  // vtable 8
    static CTask *CreateTask()
    {
        AnimationId m_animId;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_animId, sizeof(m_animId));
        float m_fBlendDelta;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_fBlendDelta, sizeof(m_fBlendDelta));
        CTask *task = new CTaskComplexPlayHandSignalAnim(m_animId, m_fBlendDelta);
        return task;
    }
private:
    CTask *CreateSubTask(const int iSubTaskType);
    AnimationId GetAnimIdForPed(CPed *pPed);
    bool8 UseFatHands(CPed *pPed);
};
