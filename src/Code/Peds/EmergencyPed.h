#pragma once

#include "../Core/dma.h"
#include "Ped.h"

class CPed;

class CEmergencyPed : public CPed
{
public:
    CEmergencyPed(uint32, uint32);
    // the destructor is implicit (only a COMDAT D0 in the original)
    virtual void ProcessControl();  // vtable 11
    bool InRange(CPed *pInjuredPed);
};
