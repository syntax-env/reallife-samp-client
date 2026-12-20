#include "mblur.h"
#include "color.h"
#include "../Core/Timer.h"
#include "../Maths/Maths.h"

bool CMBlur::BlurOn = true;
RwRaster *CMBlur::pFrontBuffer;
float CMBlur::Drunkness;
bool CMBlur::ms_bJustInitialised;
int32 CMBlur::pBufVertCount;

static CRGBA drunkColor(128, 128, 128, 255);

CMBlur::CMBlur()
{
    pFrontBuffer = NULL;
}

CMBlur::~CMBlur()
{
    MotionBlurClose();
}

// The Android build compiles motion blur out: these keep their signatures and do nothing
void CMBlur::CreateImmediateModeData(RwCamera *camera, RwRect *rect)
{
}

void CMBlur::CreateImmediateModeData(RwCamera *camera, RwRect *rect, RwIm2DVertex *vertex, RwRGBA col, float du,
                                     float dv, float dU, float dV, float ZValue, RwBool Mask)
{
}

void CMBlur::OverlayRender(RwCamera *camera, RwRaster *ras, RwRGBA col, int Type, int ExtraAlpha)
{
}

void CMBlur::OverlayRenderFx(RwCamera *camera, RwRaster *ras)
{
}

void CMBlur::MotionBlurRender(RwCamera *camera, RwUInt32 m_BlurRed, RwUInt32 m_BlurGreen, RwUInt32 m_BlurBlue,
                              RwUInt32 alpha, int BlurType, RwUInt32 AddAlpha)
{
}

// MotionBlurOpen's rect is unused, as in the original (its DWARF lists it)
RwBool CMBlur::MotionBlurOpen(RwCamera *camera)
{
    RwRect rect;

    return TRUE;
}

RwBool CMBlur::MotionBlurClose()
{
    return TRUE;
}

// value is clamped to [0, 1]
void CMBlur::SetDrunkBlur(float value)
{
    value = MIN(value, 1.0f);
    value = MAX(value, 0.0f);

    Drunkness = value;
}

void CMBlur::ClearDrunkBlur()
{
    CTimer::SetTimeScale(1.0f);
    Drunkness = 0.0f;
}
