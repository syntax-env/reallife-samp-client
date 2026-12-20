// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../Core/dma.h"

class FxPrtMult_c
{
public:
    float m_red;
    float m_green;
    float m_blue;
    float m_alpha;
    float m_size;
    float m_rot;
    float m_life;
    FxPrtMult_c();
    FxPrtMult_c(float, float, float, float, float, float, float);
    void SetUp(float red, float green, float blue, float alpha, float size, float rot, float life);
};
