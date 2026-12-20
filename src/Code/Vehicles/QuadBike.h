#pragma once

#include "../Core/Endianness.h"
#include "../Core/dma.h"
#include "Automobile.h"
#include "Vehicle.h"
#include "handlingMgr.h"

class CPed;
class CRideAnimData;

class CQuadBike : public CAutomobile
{
public:
    tBikeHandlingData *pBikeHandling;
    CRideAnimData RideAnimData;
    float m_fSwingArmLength;
    float m_fForkYOffset;
    float m_fForkZOffset;
    float m_fSteerAngleTan;
    UInt8 bWheelieForCamera : 1;
    CQuadBike(int, UInt8);
    virtual ~CQuadBike();  // vtable 0
    virtual void SetupSuspensionLines();  // vtable 49
    virtual void ResetSuspension();  // vtable 68
    virtual void ProcessControl();  // vtable 11
    virtual bool ProcessAI(uint32 &nProcContFlags);  // vtable 67
    virtual void ProcessControlInputs(uint8 CtrlNum);  // vtable 25
    virtual void ProcessSuspension();  // vtable 71
    virtual void ProcessDrivingAnims(CPed *pPed, bool8 playRadioAnim);  // vtable 47
    virtual CRideAnimData *GetRideAnimData() { return &RideAnimData; }  // vtable 48
    virtual void PreRender();  // vtable 18
    virtual void Fix();  // vtable 51
    virtual void SetupDamageAfterLoad();  // vtable 52
};
