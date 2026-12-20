// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../Animation/AnimManagerData.h"
#include "../Core/Endianness.h"
#include "../Core/dma.h"
#include "../Maths/Vector.h"
#include "Task.h"
#include "TaskTypes.h"
#include "../SaveLoad/GenericGameStorage.h"
#include "../../RWMBR/SDK/src/plcore/bamatrix.h"

class CEntity;
class CEvent;
class CPed;
class CPlayerPed;
class CTask;
class CVector;
class FxSystem_c;

CPed *GetPoolPed(int slot);

// savegame_overlay.cpp
void ClassSerializeError(int expected, int actual);
int GettPoolPedRef(CPed *ped);

class CTaskSimplePlayerOnFoot : public CTaskSimple
{
public:
    CVector m_vecEdge;
    float m_fEdgeHeading;
    uint8 m_nEdgeSurfaceType;
    CEntity *m_pClimbEnt;
    int32 m_nPlayerIdlesAnimBlock;
    uint32 m_nLastFrameProcessed;
    uint32 m_nFightIdleMoveCount;
    float m_fControlSprint;
    CEntity *m_lastLookAtEntity;
    static float FIGHTER_HEADING_CHANGE_RATE;
    static float DUCK_HEADING_CHANGE_RATE;
    static float SPRINT_THRESHOLD;
    static float SPRINT_MAX;
    static float SPRINT_TAPADD;
    static float SPRINT_HOLDSUB;
    static float SPRINT_RELEASESUB;
    CTaskSimplePlayerOnFoot();
    virtual ~CTaskSimplePlayerOnFoot();  // vtable 0
    virtual CTask *Clone() const { return new CTaskSimplePlayerOnFoot(); }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_PLAYER_ON_FOOT; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual bool ProcessPed(CPed *pPed);  // vtable 9
    void ProcessPlayerWeapon(CPlayerPed *pPlayerPed);
    virtual void Serialize()  // vtable 8
    {
        {
            int taskType = GetTaskType();
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&taskType, 4);
        }
        if (GetTaskType() == CTaskTypes::TASK_SIMPLE_PLAYER_ON_FOOT)
        {
        }
        else
            ClassSerializeError(CTaskTypes::TASK_SIMPLE_PLAYER_ON_FOOT, GetTaskType());
    }
    static CTask *CreateTask();
    // public: CTaskComplexUseGoggles::ControlSubTask calls it
    void PlayerControlZelda(CPlayerPed *pPlayerPed, const bool bMoveOnly);
private:
    void PlayIdleAnimations(CPlayerPed *pPlayerPed);
    void PlayerControlZeldaWeapon(CPlayerPed *pPlayerPed);
    void PlayerControlFighter(CPlayerPed *pPlayerPed);
    void PlayerControlDucked(CPlayerPed *pPlayerPed);
};

enum eSwimStates
{
    SWIM_IDLE,
    SWIM_BREAST,
    SWIM_CRAWL,
    SWIM_DIVE,
    SWIM_UNDERWATER,
    SWIM_JUMP,
    SWIM_JUST_ENTERED_WATER,
};

class CTaskSimpleSwim : public CTaskSimple
{
public:
    bool m_bAddedIdleAnim;
    bool m_bAnimsReferenced;
    int16 m_nSwimState;
    AnimationId m_nSwimAnim;
    float m_fControlSpeed;
    CVector m_vecTargetPos;
    CPed *m_pTargetPed;
    float m_fDiveAngle;
    float m_fRollAngle;
    float m_fPitchTorso;
    float m_fRollTorso;
    float m_fDiveSurfaceSpeed;
    int m_nLastParticleTime;
    CEntity *m_pClimbEnt;
    CVector m_vecEdge;
    float m_fEdgeHeading;
    uint8 m_nEdgeSurfaceType;
    float fDistanceOffset;
    static float SWIM_BREAST_FORCE;
    static float SWIM_CRAWL_FORCE;
    static float SWIM_STOP_TIME;
    static float SWIM_DIVE_UNDER_ANGLE;
    static float SWIM_CRAWL_THRESHOLD;
    static float SWIM_CRAWL_TAPADD;
    static float SWIM_CRAWL_HOLDSUB;
    static float SWIM_CRAWL_RELEASESUB;
    static float SWIM_UWATER_THRESHOLD;
    static float SWIM_UWATER_TAPADD;
    static float SWIM_UWATER_HOLDSUB;
    static float SWIM_UWATER_RELEASESUB;
private:
    float m_fStopTimer;
    uint32 m_nSwimTimer;
    FxSystem_c *m_pFxSys;
    bool8 m_playedDiveSplash;
public:
    CTaskSimpleSwim(const CVector *, CPed *);
    virtual ~CTaskSimpleSwim();
    virtual CTask *Clone() const { return new CTaskSimpleSwim(&m_vecTargetPos, m_pTargetPed); }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_SWIM; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual bool ProcessPed(CPed *pPed);  // vtable 9
    float GetStopTimer() const;
    void SetStopTimer(float fTime) { m_fStopTimer = fTime; }
    float AddToStopTimer(float fTime) { return m_fStopTimer += fTime; }
    void SetTargetPos(CVector &vecTarget) { m_vecTargetPos = vecTarget; }
    void SetSwimSpeed(float fSpeed) { m_fControlSpeed = fSpeed; }
    void SetPlayerSwimToTarget(CVector &vecTarget, uint32 nTime)
    {
        m_vecTargetPos = vecTarget;
        m_nSwimTimer = nTime;
    }
    void ApplyRollAndPitch(CPed *pPed);
    virtual void Serialize()  // vtable 8
    {
        {
            int taskType = GetTaskType();
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&taskType, 4);
        }
        if (GetTaskType() == CTaskTypes::TASK_SIMPLE_SWIM)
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
            CGenericGameStorage::SaveDataToWorkBuffer(&m_vecTargetPos, 12);
        }
        else
            ClassSerializeError(CTaskTypes::TASK_SIMPLE_SWIM, GetTaskType());
    }
    static CTask *CreateTask()
    {
        CPed *m_pTargetPed;
        {
            int pslot;
            if (UseDataFence)
                ReadDataFence();
            CGenericGameStorage::LoadDataFromWorkBuffer(&pslot, sizeof(pslot));
            m_pTargetPed = GetPoolPed(pslot);
        }
        CVector m_vecTargetPos;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_vecTargetPos, sizeof(m_vecTargetPos));
        CTask *task = new CTaskSimpleSwim(&m_vecTargetPos, m_pTargetPed);
        return task;
    }
private:
    void ProcessControlInput(CPlayerPed *pPlayerPed);
    void ProcessControlAI(CPed *pPed);
    void ProcessSwimAnims(CPed *pPed);
    void ProcessSwimmingResistance(CPed *pPed);
    void ProcessEffects(CPed *pPed);
    void CreateFxSystem(CPed *pPed, RwMatrix *pMat);
    void DestroyFxSystem();
};
