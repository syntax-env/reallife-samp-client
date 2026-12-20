#pragma once

#include "../Animation/AnimManagerData.h"
#include "../Core/dma.h"
#include "Task.h"
#include "TaskGoTo.h"
#include "TaskTimer.h"
#include "TaskTypes.h"

class CAnimBlendAssociation;
class CEvent;
class CPed;
class CTask;
class InteriorGroup_c;
struct InteriorInfo_t;
class Interior_c;

class CTaskInteriorBeInHouse : public CTaskComplex
{
    InteriorGroup_c *m_pInteriorGroup;
    Interior_c *m_pCurrInterior;
    InteriorInfo_t *m_pCurrInteriorInfo;
public:
    CTaskInteriorBeInHouse(InteriorGroup_c *pInteriorGroup);
    virtual ~CTaskInteriorBeInHouse();  // vtable 0
    virtual CTask *Clone() const;  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_INTERIOR_BE_IN_HOUSE; }  // vtable 5
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
private:
    void GetInfoForPedToUse(CPed *pPed, int32 *pTime);
};

class CTaskInteriorBeInOffice : public CTaskComplex
{
    InteriorGroup_c *m_pInteriorGroup;
    Interior_c *m_pCurrInterior;
    InteriorInfo_t *m_pCurrInteriorInfo;
public:
    CTaskInteriorBeInOffice(InteriorGroup_c *pInteriorGroup);
    virtual ~CTaskInteriorBeInOffice();  // vtable 0
    virtual CTask *Clone() const;  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_INTERIOR_BE_IN_OFFICE; }  // vtable 5
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
private:
    void GetInfoForPedToUse(int32 *pTime);
};

class CTaskInteriorBeInShop : public CTaskComplexWander
{
    InteriorGroup_c *m_pInteriorGroup;
    InteriorInfo_t *m_currInteriorInfo;
    bool8 m_scanForStuff;
public:
    CTaskInteriorBeInShop(InteriorGroup_c *pInteriorGroup);
    virtual ~CTaskInteriorBeInShop();  // vtable 0
    virtual CTask *Clone() const;  // vtable 2
    virtual int GetWanderType() const { return WANDER_TYPE_SHOP; }  // vtable 13
    virtual int GetTaskType() const { return CTaskTypes::TASK_INTERIOR_BE_IN_SHOP; }  // vtable 5
    virtual void ScanForStuff(CPed *pPed);  // vtable 14
};

class CTaskInteriorShopKeeper : public CTaskComplex
{
public:
    bool8 m_startServeAnim;
private:
    InteriorGroup_c *m_pInteriorGroup;
    bool8 m_isSetup;
    InteriorInfo_t *m_pInteriorInfo;
    Interior_c *m_pInterior;
public:
    CTaskInteriorShopKeeper(InteriorGroup_c *pInteriorGroup, bool8 isSetup);
    virtual ~CTaskInteriorShopKeeper();  // vtable 0
    virtual CTask *Clone() const;  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_INTERIOR_SHOPKEEPER; }  // vtable 5
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
};

class CTaskInteriorGoToInfo : public CTaskComplex
{
    InteriorInfo_t *m_pInteriorInfo;
    Interior_c *m_pInterior;
    bool8 m_doInstantly;
public:
    CTaskInteriorGoToInfo(InteriorInfo_t *pInteriorInfo, Interior_c *pInterior, bool8 doInstantly);
    virtual ~CTaskInteriorGoToInfo();  // vtable 0
    virtual CTask *Clone() const;  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_INTERIOR_GOTO_INFO; }  // vtable 5
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
};

class CTaskInteriorUseInfo : public CTaskComplex
{
    InteriorInfo_t *m_pInteriorInfo;
    Interior_c *m_pInterior;
    int32 m_duration;
    bool8 m_doInstantly;
public:
    CTaskInteriorUseInfo(InteriorInfo_t *pInteriorInfo, Interior_c *pInterior, int32 duration, bool8 doInstantly);
    virtual ~CTaskInteriorUseInfo();  // vtable 0
    virtual CTask *Clone() const;  // vtable 2
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual int GetTaskType() const { return CTaskTypes::TASK_INTERIOR_USE_INFO; }  // vtable 5
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
};

class CTaskInteriorSitInChair : public CTaskSimple
{
    int32 m_duration;
    InteriorInfo_t *m_pInteriorInfo;
    bool8 m_doInstantly;
    CAnimBlendAssociation *m_pAnim;
    AnimationId m_prevAnimId;
    CTaskTimer m_taskTimer;
    bool8 m_updatePedPos;
    bool8 m_taskFinished;
    bool8 m_taskAborting;
public:
    CTaskInteriorSitInChair(int32 duration, InteriorInfo_t *pInteriorInfo, bool8 doInstantly);
    virtual ~CTaskInteriorSitInChair();  // vtable 0
    virtual CTask *Clone() const;  // vtable 2
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual int GetTaskType() const { return CTaskTypes::TASK_INTERIOR_SIT_ON_CHAIR; }  // vtable 5
    virtual bool ProcessPed(CPed *pPed);  // vtable 9
private:
    static void FinishAnimCB(CAnimBlendAssociation *pAnim, void *pData);
};

class CTaskInteriorLieInBed : public CTaskSimple
{
    int32 m_duration;
    InteriorInfo_t *m_pInteriorInfo;
    bool8 m_rightHandSide;
    bool8 m_doInstantly;
    CAnimBlendAssociation *m_pAnim;
    AnimationId m_prevAnimId;
    CTaskTimer m_taskTimer;
    bool8 m_updatePedPos;
    bool8 m_taskFinished;
    bool8 m_taskAborting;
    int32 m_animOffset;
public:
    CTaskInteriorLieInBed(int32 duration, InteriorInfo_t *pInteriorInfo, bool8 rightHandSide, bool8 doInstantly);
    virtual ~CTaskInteriorLieInBed();  // vtable 0
    virtual CTask *Clone() const;  // vtable 2
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual int GetTaskType() const { return CTaskTypes::TASK_INTERIOR_LIE_IN_BED; }  // vtable 5
    virtual bool ProcessPed(CPed *pPed);  // vtable 9
private:
    static void FinishAnimCB(CAnimBlendAssociation *pAnim, void *pData);
};

class CTaskInteriorSitAtDesk : public CTaskSimple
{
    int32 m_duration;
    InteriorInfo_t *m_pInteriorInfo;
    bool8 m_doInstantly;
    CAnimBlendAssociation *m_pAnim;
    AnimationId m_prevAnimId;
    CTaskTimer m_taskTimer;
    CTaskTimer m_animTimer;
    bool8 m_updatePedPos;
    bool8 m_taskFinished;
    bool8 m_taskAborting;
public:
    CTaskInteriorSitAtDesk(int32 duration, InteriorInfo_t *pInteriorInfo, bool8 doInstantly);
    virtual ~CTaskInteriorSitAtDesk();  // vtable 0
    virtual CTask *Clone() const;  // vtable 2
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual int GetTaskType() const { return CTaskTypes::TASK_INTERIOR_SIT_AT_DESK; }  // vtable 5
    virtual bool ProcessPed(CPed *pPed);  // vtable 9
private:
    void StartRandomLoopAnim(CPed *pPed, float blendSpeed);
    void StartRandomOneOffAnim(CPed *pPed);
    static void FinishAnimCB(CAnimBlendAssociation *pAnim, void *pData);
};
