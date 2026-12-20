#pragma once

#include "../Core/dma.h"

class CLines
{
public:
    static void RenderLineNoClipping(float StartX, float StartY, float StartZ, float EndX, float EndY, float EndZ,
                                     UInt32 Colour1, UInt32 Colour2);
    static void RenderLineWithClipping(float StartX, float StartY, float StartZ, float EndX, float EndY, float EndZ,
                                       UInt32 Colour1, UInt32 Colour2);
    static void ImmediateLine2D(Int32 StartX, Int32 StartY, Int32 EndX, Int32 EndY, UInt8 Red1, UInt8 Green1,
                                UInt8 Blue1, UInt8 Alpha1, UInt8 Red2, UInt8 Green2, UInt8 Blue2, UInt8 Alpha2);
};
