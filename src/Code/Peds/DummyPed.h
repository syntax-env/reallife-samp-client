// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../Core/Dummy.h"
#include "../Core/dma.h"
#include "PedType.h"

class CDummyPed : public CDummy
{
public:
    ePedType m_nPedType;
    uint32 m_nPedOccupation;
    CDummyPed();
    virtual ~CDummyPed();  // vtable 0
    void SetPedType(ePedType);
    ePedType GetPedType();
    void SetPedOccupation(uint32);
    uint32 GetPedOccupation();
};
