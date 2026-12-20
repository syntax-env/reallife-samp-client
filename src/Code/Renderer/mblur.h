// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../Core/dma.h"
#include "../../RWMBR/SDK/driver/mbr/drvmodel.h"
#include "../../RWMBR/SDK/src/bacamera.h"
#include "../../RWMBR/SDK/src/baraster.h"
#include "../../RWMBR/SDK/src/plcore/bacolor.h"
#include "../../RWMBR/SDK/src/plcore/batypes.h"

typedef enum
{
    MB_FX_WATERDROP_1,
    MB_FX_WATERDROP_2,
    MB_FX_BLOODDROP_1,
    MB_FX_BLOODDROP_2,
    MB_FX_HEATHAZE,
    MB_FX_WATER_HYDRANT_1,
    MB_FX_WATER_HYDRANT_2,
    MB_FX_WATER_HYDRANT_3,
    MB_FX_MAXNUM,
} FxType;

// Initialise, AddRenderFx, CheckWithinHudArea and PosInside are declared as the original's class lists them (its
// DWARF; the parameter names are ours); this build has no code for them
class CMBlur
{
public:
    static bool BlurOn;
    static float Drunkness;
    static bool ms_bJustInitialised;
    static int32 pBufVertCount;
    static RwRaster *pFrontBuffer;
    CMBlur();
    ~CMBlur();
    static void Initialise();
    static void MotionBlurRender(RwCamera *camera, RwUInt32 m_BlurRed, RwUInt32 m_BlurGreen, RwUInt32 m_BlurBlue,
                                 RwUInt32 alpha, int BlurType, RwUInt32 AddAlpha);
    static RwBool MotionBlurOpen(RwCamera *camera);
    static RwBool MotionBlurClose();
    static RwBool AddRenderFx(RwCamera *camera, RwRect *rect, float z, FxType type);
    static void OverlayRenderFx(RwCamera *camera, RwRaster *ras);
    static void SetDrunkBlur(float value);
    static void ClearDrunkBlur();
private:
    static void OverlayRender(RwCamera *camera, RwRaster *ras, RwRGBA col, int Type, int ExtraAlpha);
    static void CreateImmediateModeData(RwCamera *camera, RwRect *rect);
    static void CreateImmediateModeData(RwCamera *camera, RwRect *rect, RwIm2DVertex *vertex, RwRGBA col, float du,
                                        float dv, float dU, float dV, float ZValue, RwBool Mask);
    static RwBool CheckWithinHudArea(RwRect *rect);
    static RwBool PosInside(RwRect *rect, float x1, float y1, float x2, float y2);
};
