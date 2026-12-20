#pragma once

#include "../Core/dma.h"
#include "../Maths/Vector.h"

struct CStoredCollPoly
{
    CVector V1;
    CVector V2;
    CVector V3;
    bool bValidPolyStored;
    uint32 lighting;
};
