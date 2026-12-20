#pragma once

#include "../Core/Endianness.h"
#include "../Core/dma.h"
#include "../Core/Accident.h"
#include "../Maths/Vector.h"
#include "../SaveLoad/GenericGameStorage.h"
#include "../Animation/AnimManagerData.h"
#include "../Animation/AnimBlendAssociation.h"
#include "Task.h"
#include "TaskTimer.h"
#include "TaskTypes.h"

class CAccident;
class CAnimBlendAssociation;
class CAnimBlendHierarchy;
class CAnimBlock;
class CEntity;
class CEvent;
class CFire;
class CPed;
class CTaskUtilityLineUpPedWithCar;
class CHeli;
class CVehicle;

// savegame_overlay.cpp
CVehicle *GetPoolVehicle(int slot);
CPed *GetPoolPed(int slot);
void ClassSerializeError(int expected, int actual);
int GettPoolPedRef(CPed *ped);
int GettPoolVehicleRef(CVehicle *vehicle);

class CTaskSimpleGiveCPR : public CTaskSimple
{
    friend class CTaskComplexTreatAccident;

    uint8 m_bFirstTime : 1;
    uint8 m_bIsFinished : 1;
    CAccident *m_pAccident;
    CAnimBlendAssociation *m_pAnim;
    float m_nMedicInitialHealth;
public:
    virtual ~CTaskSimpleGiveCPR();  // vtable 0
    virtual CTask *Clone() const { return new CTaskSimpleGiveCPR(m_pAccident); }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_GIVE_CPR; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual bool ProcessPed(CPed *pPed);  // vtable 9
    static void FinishGiveCPRAnimCB(CAnimBlendAssociation *pAnim, void *pData);
    virtual void Serialize()  // vtable 8
    {
        {
            int taskType = GetTaskType();
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&taskType, 4);
        }
        if (GetTaskType() == CTaskTypes::TASK_SIMPLE_GIVE_CPR)
        {
            if (m_pAccident->m_pInjuredPed)
            {
                int slot = GettPoolPedRef(m_pAccident->m_pInjuredPed);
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
            ClassSerializeError(CTaskTypes::TASK_SIMPLE_GIVE_CPR, GetTaskType());
    }
    static CTask *CreateTask()
    {
        CPed *m_pInjuredPed;
        {
            int pslot;
            if (UseDataFence)
                ReadDataFence();
            CGenericGameStorage::LoadDataFromWorkBuffer(&pslot, sizeof(pslot));
            m_pInjuredPed = GetPoolPed(pslot);
        }
        CTask *task = new CTaskSimpleGiveCPR(new CAccident(m_pInjuredPed));
        return task;
    }
private:
    CTaskSimpleGiveCPR(CAccident *);
    void StartAnim(CPed *pPed);
    void ReviveDeadPed(CPed *pPed) const;
};

class CTaskComplexTreatAccident : public CTaskComplex
{
    friend class CTaskComplexMedicTreatInjuredPed;

    CAccident *m_pAccident;
public:
    virtual ~CTaskComplexTreatAccident();  // vtable 0
    virtual CTask *Clone() const { return new CTaskComplexTreatAccident(m_pAccident); }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_TREAT_ACCIDENT; }  // vtable 5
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
        if (GetTaskType() == CTaskTypes::TASK_COMPLEX_TREAT_ACCIDENT)
        {
            if (m_pAccident->m_pInjuredPed)
            {
                int slot = GettPoolPedRef(m_pAccident->m_pInjuredPed);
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
            ClassSerializeError(CTaskTypes::TASK_COMPLEX_TREAT_ACCIDENT, GetTaskType());
    }
    static CTask *CreateTask()
    {
        CPed *m_pInjuredPed;
        {
            int pslot;
            if (UseDataFence)
                ReadDataFence();
            CGenericGameStorage::LoadDataFromWorkBuffer(&pslot, sizeof(pslot));
            m_pInjuredPed = GetPoolPed(pslot);
        }
        CTask *task = new CTaskComplexTreatAccident(new CAccident(m_pInjuredPed));
        return task;
    }
private:
    CTaskComplexTreatAccident(CAccident *);
    CTask *CreateSubTask(const int iSubTaskType, const CPed *pPed);
    float ComputeHeading(const CPed &ped) const;
};

class CTaskComplexMedicTreatInjuredPed : public CTaskComplex
{
public:
    static const float ms_fDriveDist;
    static const float ms_fInjuredPedTargetRadius;
    static const float ms_fMaxTreatmentRadius;
private:
    CVehicle *m_pAmbulance;
    CPed *m_pColleague;
    bool m_bIsDriver;
    CAccident *m_pAccident;
    CVector m_vTarget;
    bool m_bLeftAmbulance;
public:
    CTaskComplexMedicTreatInjuredPed(CVehicle *, CPed *, const bool);
    virtual ~CTaskComplexMedicTreatInjuredPed();  // vtable 0
    virtual CTask *Clone() const  // vtable 2
    {
        return new CTaskComplexMedicTreatInjuredPed(m_pAmbulance, m_pColleague, m_bIsDriver);
    }
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_MEDIC_TREAT_INJURED_PED; }  // vtable 5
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
        if (GetTaskType() == CTaskTypes::TASK_COMPLEX_MEDIC_TREAT_INJURED_PED)
        {
            if (m_pAmbulance)
            {
                int slot = GettPoolVehicleRef(m_pAmbulance);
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
            if (m_pColleague)
            {
                int slot = GettPoolPedRef(m_pColleague);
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
            CGenericGameStorage::SaveDataToWorkBuffer(&m_bIsDriver, 1);
        }
        else
            ClassSerializeError(CTaskTypes::TASK_COMPLEX_MEDIC_TREAT_INJURED_PED, GetTaskType());
    }
    static CTask *CreateTask()
    {
        // the DWARF has cslot at function scope and pslot in a block of its own
        int cslot;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&cslot, sizeof(cslot));
        CVehicle *m_pAmbulance = GetPoolVehicle(cslot);
        CPed *m_pColleague;
        {
            int pslot;
            if (UseDataFence)
                ReadDataFence();
            CGenericGameStorage::LoadDataFromWorkBuffer(&pslot, sizeof(pslot));
            m_pColleague = GetPoolPed(pslot);
        }
        bool m_bIsDriver;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_bIsDriver, sizeof(m_bIsDriver));
        CTask *task = new CTaskComplexMedicTreatInjuredPed(m_pAmbulance, m_pColleague, m_bIsDriver);
        return task;
    }
private:
    CTask *CreateSubTask(const int iSubTaskType);
    void GetNearestAccident(const CVector &vPos);
    void GetNearestAccidentExceptThisOne(const CVector &vPos, CAccident *exclude);
    CTask *CreateDealWithNextAccidentTask(CPed *pMedicPed, CAccident *exclude);
    void CalcTargetPosWithOffset(CPed *pMedicPed, CPed *pInjuredPed);
};

class CTaskComplexPresentIDToCop : public CTaskComplex
{
    CPed *m_pHassleCop;
public:
    CTaskComplexPresentIDToCop(CPed *);
    virtual ~CTaskComplexPresentIDToCop();  // vtable 0
    virtual CTask *Clone() const { return new CTaskComplexPresentIDToCop(m_pHassleCop); }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_PRESENT_ID_TO_COP; }  // vtable 5
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
    CPed *GetHassleCop() const;
private:
    CTask *CreateSubTask(const int iSubTaskType, const CPed *pPed) const;
    float ComputeTargetHeading(const CPed &ped) const;
};

class CTaskComplexDriveFireTruck : public CTaskComplex
{
    CVehicle *m_pVehicle;
    bool m_bIsDriver;
    CPed *m_pColleague;
    CFire *m_pNearestFire;
public:
    CTaskComplexDriveFireTruck(CVehicle *, CPed *, const bool);
    virtual ~CTaskComplexDriveFireTruck();  // vtable 0
    virtual CTask *Clone() const  // vtable 2
    {
        return new CTaskComplexDriveFireTruck(m_pVehicle, m_pColleague, m_bIsDriver);
    }
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_DRIVE_FIRE_TRUCK; }  // vtable 5
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
private:
    CTask *CreateSubTask(const int iSubTaskType, CPed *pPed) const;
};

class CTaskComplexUseSwatRope : public CTaskComplex
{
public:
    static const float ms_fJumpHeight;
    static const float ms_fRopeSpeed;
    static const float ms_fAbseilSpeed;
    static const float ms_fAbseilTurnSpeed;
private:
    int m_iRopeID;
    float m_fPositionAlongRope;
    uint8 m_bAbseilingFromHeli : 1;
    CHeli *m_pHeli;
public:
    CTaskComplexUseSwatRope(const int);
    CTaskComplexUseSwatRope(const int, CHeli *);
    virtual ~CTaskComplexUseSwatRope();  // vtable 0
    virtual CTask *Clone() const  // vtable 2
    {
        if (m_bAbseilingFromHeli)
            return new CTaskComplexUseSwatRope(m_iRopeID, m_pHeli);
        else
            return new CTaskComplexUseSwatRope(m_iRopeID);
    }
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_USE_SWAT_ROPE; }  // vtable 5
    virtual bool IsInterruptable(const CPed *pPed) const { return false; }  // vtable 13
    virtual bool AbortUrgently(CPed *pPed) { return false; }  // vtable 14
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
private:
    CTask *CreateSubTask(const int iSubTaskType, CPed *pPed) const;
};

class CTaskComplexUseWaterCannon : public CTaskComplex
{
    CFire *m_pFire;
public:
    CTaskComplexUseWaterCannon(CFire *);
    virtual ~CTaskComplexUseWaterCannon();  // vtable 0
    virtual CTask *Clone() const { return new CTaskComplexUseWaterCannon(m_pFire); }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_USE_WATER_CANNON; }  // vtable 5
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
private:
    bool ExtinguishFire(CPed *pPed);
};

class CTaskComplexExtinguishFireOnFoot : public CTaskComplex
{
    CVector m_vFirePos;
public:
    CTaskComplexExtinguishFireOnFoot(const CVector &);
    virtual ~CTaskComplexExtinguishFireOnFoot();  // vtable 0
    virtual CTask *Clone() const { return new CTaskComplexExtinguishFireOnFoot(m_vFirePos); }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_EXTINGUISH_FIRE_ON_FOOT; }  // vtable 5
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
        if (GetTaskType() == CTaskTypes::TASK_COMPLEX_EXTINGUISH_FIRE_ON_FOOT)
        {
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&m_vFirePos, sizeof(CVector));
        }
        else
            ClassSerializeError(CTaskTypes::TASK_COMPLEX_EXTINGUISH_FIRE_ON_FOOT, GetTaskType());
    }
    static CTask *CreateTask()
    {
        CVector m_vFirePos;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_vFirePos, sizeof(m_vFirePos));
        CTask *task = new CTaskComplexExtinguishFireOnFoot(m_vFirePos);
        return task;
    }
private:
    CFire *FindNearestFire(CPed *pPed);
};
