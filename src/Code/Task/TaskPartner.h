#pragma once

#include "../Core/Endianness.h"
#include "../Core/dma.h"
#include "../Maths/Vector.h"
#include "../SaveLoad/GenericGameStorage.h"
#include "Task.h"
#include "TaskTimer.h"
#include "TaskTypes.h"

class CEvent;
class CPed;
class CTask;
class CVector;

// savegame_overlay.cpp
void ClassSerializeError(int expected, int actual);
int GettPoolPedRef(CPed *ped);
CPed *GetPoolPed(int slot);

class CTaskComplexPartner : public CTaskComplex
{
    friend class CTaskComplexPartnerChat;
public:
    enum
    {
        PT_DRUG_DEAL,
        PT_GREET_A,
        PT_GREET_B,
        PT_GREET_C,
        PT_GREET_D,
        PT_GREET_E,
        PT_GREET_F,
        PT_CHAT,
        PT_SHOVE,
    } PartnerType_e;
    enum
    {
        PS_NOT_READY,
        PS_WAITING_TO_SYNC,
        PS_WAITING_FOR_TARGET_PT,
        PS_GOING_TO_TARGET,
        PS_AT_TARGET,
        PS_FINE_TUNING,
        PS_DOING_PARTNER_SEQ,
    } PartnerState_e;
protected:
    char m_idString[32];
    int32 m_taskType;
    CPed *m_pPartner;
    float m_meetDist;
    CVector m_targetPos;
    CVector m_targetPosOther;
    bool8 m_isLeader;
    int8 m_state;
    int8 m_firstToTarget;
    int8 m_numLoops;
    bool8 m_abortTask;
    bool8 m_fineTune;
    char m_animString[16];
    bool8 m_animsReferenced;
    int16 m_timeout;
public:
    CTaskComplexPartner(char *idString, CPed *pPartner, bool8 isLeader, float meetDist, bool8 fineTune, int32 numLoops,
                        CVector targetPos);
    virtual ~CTaskComplexPartner();
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_PARTNER; }
    virtual CTask *CreateNextSubTask(CPed *pPed);
    virtual CTask *CreateFirstSubTask(CPed *pPed);
    virtual CTask *ControlSubTask(CPed *pPed);
    virtual void StreamRequiredAnims();
    virtual void RemoveStreamedAnims();
private:
    void CalcTargetPositions(CPed *pPed, CVector *target1, CVector *target2);
    bool8 IsPartnerStillValid(CPed *pPed);
    int32 GetPartnerState();
    virtual CTask *GetPartnerSequence() = 0;
    void SetTargetPos(CVector *targetPos);
    void SetFirstToTargetFlag(bool8 val);
};

class CTaskComplexPartnerDeal : public CTaskComplexPartner
{
public:
    CTaskComplexPartnerDeal(char *idString, CPed *pPartner, bool8 isLeader, float meetDist, CVector targetPos);
    virtual ~CTaskComplexPartnerDeal();
    virtual CTask *Clone() const
    {
        return new CTaskComplexPartnerDeal((char *)m_idString, m_pPartner, m_isLeader, m_meetDist, m_targetPos);
    }
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_PARTNER_DEAL; }
    virtual CTask *CreateFirstSubTask(CPed *pPed);
    virtual void StreamRequiredAnims();
private:
    virtual CTask *GetPartnerSequence();
};

class CTaskComplexPartnerGreet : public CTaskComplexPartner
{
    int32 m_subType;
public:
    CTaskComplexPartnerGreet(char *idString, CPed *pPartner, bool8 isLeader, float meetDist, int32 subType,
                             CVector targetPos);
    virtual ~CTaskComplexPartnerGreet();
    virtual CTask *Clone() const
    {
        return new CTaskComplexPartnerGreet((char *)m_idString, m_pPartner, m_isLeader, m_meetDist, m_subType,
                                            m_targetPos);
    }
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_PARTNER_GREET; }
    virtual CTask *CreateFirstSubTask(CPed *pPed);
    virtual void StreamRequiredAnims();
private:
    virtual CTask *GetPartnerSequence();
};

class CTaskComplexPartnerChat : public CTaskComplexPartner
{
    friend class CTaskComplexPartner;
protected:
    bool8 m_useAudio;
    bool8 m_defaultToNonAudio;
    bool8 m_chatStarted;
public:
    CTaskComplexPartnerChat(char *idString, CPed *pPartner, bool8 isLeader, float meetDist, int32 numLoops,
                            bool8 useAudio, bool8 defaultToNonAudio, CVector targetPos);
    virtual ~CTaskComplexPartnerChat();
    virtual CTask *Clone() const
    {
        return new CTaskComplexPartnerChat((char *)m_idString, m_pPartner, m_isLeader, m_meetDist, m_numLoops,
                                           m_useAudio, m_defaultToNonAudio, m_targetPos);
    }
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_PARTNER_CHAT; }
    virtual void Serialize()
    {
        {
            int taskType = GetTaskType();
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&taskType, 4);
        }
        if (GetTaskType() == CTaskTypes::TASK_COMPLEX_PARTNER_CHAT)
        {
            {
                int slot = GettPoolPedRef(m_pPartner);
                if (UseDataFence)
                    AddDataFence();
                CGenericGameStorage::SaveDataToWorkBuffer(&slot, 4);
            }
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(m_idString, 32);
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_isLeader, 1);
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_meetDist, 4);
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_numLoops, 1);
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_useAudio, 1);
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_defaultToNonAudio, 1);
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_targetPos, 12);
        }
        else
            ClassSerializeError(CTaskTypes::TASK_COMPLEX_PARTNER_CHAT, GetTaskType());
    }
    static CTask *CreateTask()
    {
        if (UseDataFence)
            ReadDataFence();
        int slot;
        CGenericGameStorage::LoadDataFromWorkBuffer(&slot, sizeof(slot));
        CPed *pPartner = GetPoolPed(slot);
        if (UseDataFence)
            ReadDataFence();
        char idString[32];
        CGenericGameStorage::LoadDataFromWorkBuffer(idString, sizeof(idString));
        if (UseDataFence)
            ReadDataFence();
        bool8 isLeader;
        CGenericGameStorage::LoadDataFromWorkBuffer(&isLeader, sizeof(isLeader));
        if (UseDataFence)
            ReadDataFence();
        float meetDist;
        CGenericGameStorage::LoadDataFromWorkBuffer(&meetDist, sizeof(meetDist));
        if (UseDataFence)
            ReadDataFence();
        int8 numLoops;
        CGenericGameStorage::LoadDataFromWorkBuffer(&numLoops, sizeof(numLoops));
        if (UseDataFence)
            ReadDataFence();
        int8 useAudio;
        CGenericGameStorage::LoadDataFromWorkBuffer(&useAudio, sizeof(useAudio));
        if (UseDataFence)
            ReadDataFence();
        int8 defaultToNonAudio;
        CGenericGameStorage::LoadDataFromWorkBuffer(&defaultToNonAudio, sizeof(defaultToNonAudio));
        if (UseDataFence)
            ReadDataFence();
        CVector targetPos;
        CGenericGameStorage::LoadDataFromWorkBuffer(&targetPos, sizeof(targetPos));
        CTask *task = new CTaskComplexPartnerChat(idString, pPartner, isLeader, meetDist, numLoops, useAudio,
                                                  defaultToNonAudio, targetPos);
        return task;
    }
private:
    virtual CTask *GetPartnerSequence();
};

class CTaskComplexChat : public CTaskComplex
{
    bool8 m_isChatter;
    CPed *m_pPartner;
    int32 m_stage;
    Int16 m_GlobalSpeechContext;
    bool8 m_taskFinished;
    int32 m_timeout;
public:
    CTaskComplexChat(bool8 isChatter, CPed *pPartner, int32 stage, Int16 globalSpeechContext);
    virtual ~CTaskComplexChat();
    virtual CTask *Clone() const;
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_CHAT; }
    virtual CTask *CreateNextSubTask(CPed *pPed);
    virtual CTask *CreateFirstSubTask(CPed *pPed);
    virtual CTask *ControlSubTask(CPed *pPed);
};

class CTaskComplexPartnerShove : public CTaskComplexPartner
{
public:
    CTaskComplexPartnerShove(char *idString, CPed *pPartner, bool8 isLeader, float meetDist, int32 numLoops,
                             CVector targetPos);
    virtual ~CTaskComplexPartnerShove();
    virtual CTask *Clone() const
    {
        return new CTaskComplexPartnerShove((char *)m_idString, m_pPartner, m_isLeader, m_meetDist, m_numLoops,
                                            m_targetPos);
    }
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_PARTNER_SHOVE; }
private:
    virtual CTask *GetPartnerSequence();
};

class CTaskComplexWalkAlongsidePed : public CTaskComplex
{
public:
    static const float ms_fTargetSlowDownDist;
private:
    CPed *m_pTargetPed;
    float m_giveUpDist;
    CVector m_Offset;
public:
    CTaskComplexWalkAlongsidePed(CPed *pTargetPed, float giveUpDist);
    virtual ~CTaskComplexWalkAlongsidePed();
    virtual CTask *Clone() const { return new CTaskComplexWalkAlongsidePed(m_pTargetPed, m_giveUpDist); }
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_WALK_ALONGSIDE_PED; }
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);
    virtual CTask *CreateNextSubTask(CPed *pPed);
    virtual CTask *CreateFirstSubTask(CPed *pPed);
    virtual CTask *ControlSubTask(CPed *pPed);
    CVector GetTargetOffset() { return m_Offset; }
    void SetTargetOffset(CVector offset) { m_Offset = offset; }
private:
    void SetPartnerAnimSpeed();
    CTask *CreateSubTask(const int iSubTaskType, CPed *pPed) const;
};

class CTaskComplexWaitForPed : public CTaskComplex
{
    CPed *m_pPed;
    float m_targetDist;
    int32 m_timeout;
    bool8 m_lookAtPed;
    CTaskTimer m_timer;
    int32 m_frameCounter;
public:
    CTaskComplexWaitForPed(CPed *pPed, float targetDist, int32 timeout, bool8 lookAtPed);
    virtual ~CTaskComplexWaitForPed();
    virtual CTask *Clone() const { return new CTaskComplexWaitForPed(m_pPed, m_targetDist, m_timeout, m_lookAtPed); }
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_WAIT_FOR_PED; }
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);
    virtual CTask *CreateNextSubTask(CPed *pPed);
    virtual CTask *CreateFirstSubTask(CPed *pPed);
    virtual CTask *ControlSubTask(CPed *pPed);
};

class CTaskComplexBeInCouple : public CTaskComplex
{
public:
    enum
    {
        SIDE_NONE,
        SIDE_RIGHT,
        SIDE_LEFT,
    } PartnerType_e;
private:
    CPed *m_pPed;
    bool8 m_isLeader;
    bool8 m_holdHands;
    bool8 m_lookAtEachOther;
    float m_giveUpDist;
    uint8 m_prevSide;
public:
    CTaskComplexBeInCouple(CPed *pPed, bool8 isLeader, bool8 holdHands, bool8 lookAtEachOther, float giveUpDist);
    virtual ~CTaskComplexBeInCouple();
    virtual CTask *Clone() const
    {
        return new CTaskComplexBeInCouple(m_pPed, m_isLeader, m_holdHands, m_lookAtEachOther, m_giveUpDist);
    }
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_BE_IN_COUPLE; }
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);
    virtual CTask *CreateNextSubTask(CPed *pPed);
    virtual CTask *CreateFirstSubTask(CPed *pPed);
    virtual CTask *ControlSubTask(CPed *pPed);
    int32 GetPartnerSide(CPed *pPed);
private:
    void AbortArmIK(CPed *pPed);
};
