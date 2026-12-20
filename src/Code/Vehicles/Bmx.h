// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../Core/Endianness.h"
#include "../Core/dma.h"
#include "Bike.h"
class CAnimBlendAssociation;
class CColModel;
class CEntity;
class CPed;

class CBmx : public CBike
{
public:
    float m_fControlJump;
    float m_fControlPedaling;
    float m_fSprintLeanAngle;
    float m_fCrankAngle;
    float m_fPedalAngleL;
    float m_fPedalAngleR;
    float m_fMidWheelDistY;
    float m_fMidWheelFracY;
    bool m_bIsFreewheeling;
    CBmx(int, UInt8);
    virtual ~CBmx();  // vtable 0
    virtual void ProcessControl();  // vtable 11
    virtual bool ProcessAI(uint32 &nProcContFlags);  // vtable 67
    virtual void ProcessDrivingAnims(CPed *pPed, bool8 playRadioAnim);  // vtable 47
    void ProcessBunnyHop();
    static void LaunchBunnyHopCB(CAnimBlendAssociation *pAnim, void *pData);
    void GetFrameOffset(float &fZOffset, float &fAngleOffset);
    virtual void PreRender();  // vtable 18
    virtual float FindWheelWidth(bool bRear) { return 0.07f; }  // vtable 64
    virtual bool SetUpWheelColModel(CColModel *pColModel) { return false; }  // vtable 44
    virtual bool BurstTyre(uint8 nWheelPieceType, bool bApplyForce) { return false; }  // vtable 45
    virtual void BlowUpCar(CEntity *pCulprit, Bool8 bInACutscene) {}  // vtable 42
};
