#pragma once

#include "../Collision/ColPoint.h"
#include "../Core/dma.h"
#include "Automobile.h"

class CColPoint;
class CEntity;
class CVector;
class CVehicle;

class CTrailer : public CAutomobile
{
public:
    CColPoint m_aSupportColPoints[2];
    float m_aSupportRatios[2];
    float m_fSupportStartZ;
    float m_fSupportExtension;
    float m_fSupportMinRatio;
    static float m_fTrailerSuspensionForce;
    static float m_fTrailerDampingForce;
    CTrailer(int, UInt8);
    virtual ~CTrailer();  // vtable 0
    virtual void SetupSuspensionLines();  // vtable 49
    virtual void ProcessControl();  // vtable 11
    virtual bool ProcessAI(uint32 &nProcContFlags);  // vtable 67
    virtual void ProcessSuspension();  // vtable 71
    virtual void PreRender();  // vtable 18
    virtual void ResetSuspension();  // vtable 68
    virtual bool GetTowHitchPos(CVector &vecResult, bool bGenericPosOk, CVehicle *pVeh);  // vtable 60
    virtual bool GetTowBarPos(CVector &vecResult, bool bGenericPosOk, CVehicle *pVeh);  // vtable 61
    virtual bool SetTowLink(CVehicle *pTractor, bool bWarpPosition);  // vtable 62
    virtual bool BreakTowLink();  // vtable 63
    void ScanForTowLink();
    bool NoSupportRequired() { return m_fSupportExtension == -1000.0f; }
protected:
    virtual int32 ProcessEntityCollision(CEntity *pEntity, CColPoint *aColPoints);  // vtable 23
};
