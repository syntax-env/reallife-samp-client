#pragma once

#include <stddef.h>
#include "../../Core/dma.h"
#include "../TaskTimer.h"

class CPed;
class CPedGroup;
class CPedGroupIntelligence;
class CTaskAllocator;

class CTaskAllocatorTypes
{
public:
    CTaskAllocatorTypes();
    ~CTaskAllocatorTypes();
    enum eTaskAllocatorType
    {
        NONE,
        ATTACK,
        RETREAT,
        COVER_SEEK,
        KILL_ON_FOOT,
        KILL_ON_FOOT_USING_COVER,
        PLAYER_COMMAND_ATTACK,
        PLAYER_COMMAND_RETREAT,
        ADVANCE_IN_FORMATION,
        KILL_THREATS_BASIC,
        KILL_THREATS_BASIC_RANDOM_GROUP,
        KILL_THREATS_DRIVEBY,
    };
};

class CTaskAllocator
{
public:
    CTaskAllocator() {}
    virtual ~CTaskAllocator() {}
    static void *operator new(size_t nSize);
    static void operator delete(void *pVoid);
    virtual void AllocateTasks(CPedGroupIntelligence *) = 0;
    virtual CTaskAllocator *ProcessGroup(CPedGroupIntelligence *pGroupIntelligence) { return NULL; }
    virtual bool IsFinished(CPedGroupIntelligence *pGroupIntelligence);
    virtual void Abort() {}
    virtual int GetType() const = 0;
};

class CTaskAllocatorKillOnFoot : public CTaskAllocator
{
protected:
    CPed *m_pTarget;
    int m_GroupTargetID;
public:
    CTaskAllocatorKillOnFoot(CPed *, int);
    virtual ~CTaskAllocatorKillOnFoot();
    virtual void AllocateTasks(CPedGroupIntelligence *pGroupIntelligence);
    virtual int GetType() const { return CTaskAllocatorTypes::KILL_ON_FOOT; }
};

class CTaskAllocatorAttack : public CTaskAllocator
{
protected:
    CPed *m_pTarget;
    Int32 m_GroupTargetID;
    CPed *m_pOriginator;
    CTaskTimer m_NextUpdateTimer;
public:
    CTaskAllocatorAttack(CPed *, int, CPed *);
    virtual ~CTaskAllocatorAttack();
    virtual void AllocateTasks(CPedGroupIntelligence *pGroupIntelligence);
    virtual int GetType() const { return CTaskAllocatorTypes::ATTACK; }
    CPed *GetTarget() { return m_pTarget; }
    virtual CTaskAllocator *ProcessGroup(CPedGroupIntelligence *pGroupIntelligence);
private:
    Bool TargetIsArmed();
};

class CTaskAllocatorRetreat : public CTaskAllocator
{
public:
    CTaskAllocatorRetreat() {}
    virtual ~CTaskAllocatorRetreat() {}
    virtual void AllocateTasks(CPedGroupIntelligence *pGroupIntelligence);
    virtual int GetType() const { return CTaskAllocatorTypes::RETREAT; }
};

class CTaskAllocatorPlayerCommandAttack : public CTaskAllocatorAttack
{
public:
    Int32 m_PedTypeToAttack;
    CTaskAllocatorPlayerCommandAttack(CPed *, Int32, Int32);
    virtual ~CTaskAllocatorPlayerCommandAttack() {}
    virtual void AllocateTasks(CPedGroupIntelligence *pGroupIntelligence);
    virtual int GetType() const { return CTaskAllocatorTypes::PLAYER_COMMAND_ATTACK; }
    virtual CTaskAllocator *ProcessGroup(CPedGroupIntelligence *pGroupIntelligence);
    Int32 GetPedTypeToAttack() { return m_PedTypeToAttack; }
};

class CTaskAllocatorPlayerCommandRetreat : public CTaskAllocatorRetreat
{
public:
    CTaskAllocatorPlayerCommandRetreat() {}
    virtual ~CTaskAllocatorPlayerCommandRetreat() {}
    virtual void AllocateTasks(CPedGroupIntelligence *pGroupIntelligence);
    virtual int GetType() const { return CTaskAllocatorTypes::PLAYER_COMMAND_RETREAT; }
};

class CTaskAllocatorKillThreatsBasic : public CTaskAllocator
{
protected:
    CPed *m_pThreatPed;
    CTaskTimer m_timer;
public:
    CTaskAllocatorKillThreatsBasic(CPed *);
    virtual ~CTaskAllocatorKillThreatsBasic();
    virtual void AllocateTasks(CPedGroupIntelligence *pGroupIntelligence);
    virtual CTaskAllocator *ProcessGroup(CPedGroupIntelligence *pGroupIntelligence);
    virtual int GetType() const { return CTaskAllocatorTypes::KILL_THREATS_BASIC; }
    static void ComputeClosestPeds(CPedGroup &group, CPedGroup &otherGroup, CPed **ppClosestPeds);
};

class CTaskAllocatorKillThreatsBasicRandomGroup : public CTaskAllocatorKillThreatsBasic
{
public:
    CTaskAllocatorKillThreatsBasicRandomGroup(CPed *pThreatPed)
        : CTaskAllocatorKillThreatsBasic(pThreatPed)
    {
    }
    virtual ~CTaskAllocatorKillThreatsBasicRandomGroup() {}
    virtual void AllocateTasks(CPedGroupIntelligence *pGroupIntelligence);
    virtual int GetType() const { return CTaskAllocatorTypes::KILL_THREATS_BASIC_RANDOM_GROUP; }
};

class CTaskAllocatorKillThreatsDriveby : public CTaskAllocator
{
    CPed *m_pThreatPed;
    CTaskTimer m_timer;
public:
    CTaskAllocatorKillThreatsDriveby(CPed *);
    virtual ~CTaskAllocatorKillThreatsDriveby();
    virtual void AllocateTasks(CPedGroupIntelligence *pGroupIntelligence);
    virtual CTaskAllocator *ProcessGroup(CPedGroupIntelligence *pGroupIntelligence);
    virtual int GetType() const { return CTaskAllocatorTypes::KILL_THREATS_DRIVEBY; }
private:
    static void ComputeClosestPeds(CPedGroup &, CPedGroup &, CPed **);
};
