#include "Draw.h"

// defined in ANDMain.cpp
unsigned int OS_ScreenGetWidth();
unsigned int OS_ScreenGetHeight();

float CDraw::ms_fNearClipZ;
float CDraw::ms_fFarClipZ;
float CDraw::ms_fLODDistance;
float CDraw::ms_fFOV = 45.0f;
float CDraw::ms_fAspectRatio;
int32 CDraw::Drawn;
int32 CDraw::NotDrawn;
UInt8 CDraw::FadeRed;
UInt8 CDraw::FadeGreen;
UInt8 CDraw::FadeBlue;
UInt8 CDraw::FadeValue;

extern "C" int32 gnNumSimple;
extern "C" int32 gnNumMLO;
int32 gnNumSimple;
int32 gnNumMLO;

void CDraw::SetFOV(float fFOV, bool isCinematic)
{
    fFOV += (ms_fAspectRatio - DEFAULT_ASPECTRATIO) * 11.0f / 0.44444f;

    ms_fFOV = fFOV;
}

float CDraw::CalculateAspectRatio()
{
    ms_fAspectRatio = 0.0f;

    ms_fAspectRatio = (float)OS_ScreenGetWidth() / (float)OS_ScreenGetHeight();

    return ms_fAspectRatio;
}
