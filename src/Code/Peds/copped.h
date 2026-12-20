#pragma once

#include "../Core/dma.h"
#include "Ped.h"

class CCopPed;
class CPed;

enum eCopType
{
    COPTYPE_NORMAL,
    COPTYPE_MOTORCYCLE,
    COPTYPE_SWAT,
    COPTYPE_HELI_SWAT,
    COPTYPE_FBI,
    COPTYPE_ARMY,
    COPTYPE_MIAMIVICE,
    COPTYPE_RURAL,
};

class CCopPed : public CPed
{
public:
    bool m_bRoadBlockCop;
    bool m_bRemoveIfNonVisible;
    eCopType m_CopType;
    Int32 m_nStuckCounter;
protected:
    CCopPed *m_pPartner;
    CPed *m_aCriminalsImAfter[5];
    bool m_bIAmDriver;
public:
    CCopPed(eCopType);
    virtual ~CCopPed();  // vtable 0
    virtual void ProcessControl();  // vtable 11
    void SetIAmDriver(bool b) { m_bIAmDriver = b; }
    bool IAmDriver() { return m_bIAmDriver; }
    void SetPartner(CCopPed *pPed);
    CCopPed *GetPartner() { return m_pPartner; }
    int32 AddCriminalToKill(CPed *pCriminal);
    void RemoveCriminalToKill(CPed *pCriminal, int32 i);
    CPed *GetCriminalToKill(int32 i) { return m_aCriminalsImAfter[i]; }
    void ClearCriminalsToKill();
};
