#pragma once

#include "../Core/dma.h"
#include "../Maths/Vector.h"

// Names ours, not the original's (unconfirmed); defines, as windmodifiers.cpp's unit has no enum for them in the DWARF
#define NUM_WINDMODIFIERS 16
#define WINDMODIFIER_HELI 1  // a helicopter's rotor wash (CHeli); CWindModifier::HELI where the original spells it

class CWindModifier
{
public:
    // the modifier's Type (the DWARF's, WindModifiers.h:22, in Heli.cpp's unit)
    enum
    {
        EMPTY,
        HELI,
    };

    CVector Coors;  // 0x0
    Int32 Type;  // 0xc
    float Multiplier;  // 0x10
};

class CWindModifiers
{
public:
    static Int32 Number;
    static CWindModifier Array[NUM_WINDMODIFIERS];

    static void Update() { Number = 0; }
    static void RegisterOne(CVector Coors, Int32 Type, float Multiplier);
    static bool FindWindModifier(CVector Coors, float *pX, float *pY);
};
