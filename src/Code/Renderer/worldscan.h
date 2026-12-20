// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../Core/dma.h"
#include "../../RWMBR/SDK/src/plcore/batypes.h"

class CWorldScan
{
public:
    static void ScanWorld(RwV2d *Points, Int32 NumPoints, void (*HitFunc)(Int32, Int32));
    static void SetExtraRectangleToScan(float MinX, float MaxX, float MinY, float MaxY);
};
