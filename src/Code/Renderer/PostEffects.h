#pragma once

#include "../Core/dma.h"
#include "color.h"
#include "../../RWMBR/SDK/driver/mbr/drvmodel.h"
#include "../../RWMBR/SDK/os/mbr/ostypes.h"
#include "../../RWMBR/SDK/src/baraster.h"
#include "../../RWMBR/SDK/src/batextur.h"
#include "../../RWMBR/SDK/src/plcore/bacolor.h"
#include "../../RWMBR/SDK/src/plcore/baimmedi.h"
#include "../../RWMBR/SDK/src/plcore/batypes.h"

class CPed;
class CRGBA;

class CPostEffects
{
public:
    static void Initialise();
    static void Close();
    static void SetupBackBufferVertex();
    static void EffectsOff() { ScriptResetForEffects(); }
    static void ScriptResetForEffects();
    static void ScriptNightVisionSwitch(bool n);
    static void ScriptInfraredVisionSwitch(bool n);
    static void ScriptHeatHazeFXSwitch(bool n);
    static void ScriptDarknessFilterSwitch(bool n, Int32 alpha);
    static void ScriptCCTVSwitch(bool n);
    static bool ShouldSeamRemoverBeUsed();
    static void SeamRemoverBegin();
    static void SeamRemoverEnd();
    static void ResetRwRenderState();
    static void Render();
    static void MobileRender();
    static void MotionBlur(int32, float, RwTexture *, RwReal);
    static void ColourFilter(RwRGBA col1, RwRGBA col2);
    static void NightVision(RwRGBA colour);
    static void NightVisionSetLights();
    static void InfraredVision(RwRGBA colour, RwRGBA colourMain);
    static void InfraredVisionSetLightsForHeatObjects();
    static void InfraredVisionStoreAndSetLightsForHeatObjects(CPed *pPed);
    static void InfraredVisionRestoreLightsForHeatObjects();
    static void InfraredVisionSetLightsForDefaultObjects();
    static void HeatHazeFXInit();
    static void HeatHazeFX(float fIntensity, bool bAlphaMaskMode);
    static void Radiosity(Int32 intensityLimit, Int32 filterPasses, Int32 renderPasses, Int32 intensity);
    static void DarknessFilter(Int32 alpha);
    static void CCTV();
    static void Fog();
    static void SpeedFX(float speed);
    static void SpeedFXUserFlag(bool);
    static void SpeedFXDisableForThisFrame() { m_bSpeedFXUserFlagCurrentFrame = false; }
    static void SpeedFXManualSpeedForThisFrame(float fSpeed)
    {
        fSpeed = fSpeed < 0.0f ? 0.0f : fSpeed;

        m_fSpeedFXManualSpeedCurrentFrame = fSpeed;
    }
    static float GetWaterFXStartUnderWaterness() { return m_fWaterFXStartUnderWaterness; }
    static void FilterFX_StoreAndSetDayNightBalance();
    static void FilterFX_RestoreDayNightBalance();
    static bool IsVisionFXActive();
    static void SetFilterMainColour(RwRaster *pRaster, RwRGBA colour);
    static void FilterFX_SetConstantParametersForTimeCycle();
    static void Grain(int32 strengthMask, bool update);
    static void DepthOfFieldWithZFog(RwRGBA);
    static void OutofFocus(int32, RwTexture *, RwReal, RwInt32);
    static void HighlightGlow(int32, int32, int32, int32, bool);
    static void HeatHaze(bool);
    static void FlashBang(int32);
    static void SmokeyFilter(int32);
    static void UnderWaterRipple(RwRGBA col, float xoffset, float yoffset, int32 strength, float speed, float freq);
    static void UnderWaterRippleFadeToFX();
    static void SetGrayScaleCLUTRaster256(RwTexture *, int32, bool);
    static void RainDropFilter();
    static uint32 GetRasterInfo(RwRaster *, int32 &, int32 &);
    static uint32 GetZBufferRasterInfo(int32 &);
    static void InitDMAPkt();
    static void SetUpVideoModeForEngine();
    static void Update();
    static void DoScreenModeDependentInitializations();
    static void ImmediateModeFilterStuffInitialize();
    static void ImmediateModeRenderStatesStore();
    static void ImmediateModeRenderStatesSet();
    static void ImmediateModeRenderStatesReStore();
    static void DrawQuad(RwReal xPos, RwReal yPos, RwReal xSize, RwReal ySize, RwUInt8 r, RwUInt8 g, RwUInt8 b,
                         RwUInt8 a, RwRaster *pRaster);
    static void DrawQuadSetUVs(RwReal u1, RwReal v1, RwReal u2, RwReal v2, RwReal u3, RwReal v3, RwReal u4, RwReal v4);
    static void DrawQuadSetPixelUVs(RwReal u1, RwReal v1, RwReal u2, RwReal v2, RwReal u3, RwReal v3, RwReal u4,
                                    RwReal v4);
    static void DrawQuadSetDefaultUVs();
    static void Save();
    static void Load();
    struct imf
    {
        RwReal screenZ;
        RwReal recipCameraZ;
        RwRaster *pRasterDrawBuffer;
        Int32 sizeDrawBufferX;
        Int32 sizeDrawBufferY;
        RwReal fFrontBufferU1;
        RwReal fFrontBufferV1;
        RwReal fFrontBufferU2;
        RwReal fFrontBufferV2;
        RwIm2DVertex triangle[3];
        RwReal uMinTri;
        RwReal uMaxTri;
        RwReal vMinTri;
        RwReal vMaxTri;
        RwIm2DVertex quad[6];
        RwBlendFunction blendSrc;
        RwBlendFunction blendDst;
        RwBool bFog;
        RwCullMode cullMode;
        RwBool bZTest;
        RwBool bZWrite;
        RwShadeMode shadeMode;
        RwBool bVertexAlpha;
        RwTextureAddressMode textureAddress;
        RwTextureFilterMode textureFilter;
    };
    static CPostEffects::imf ms_imf;
    static float m_colour1Multiplier;
    static float m_colour2Multiplier;
    static float m_extraMultiplier;
    static bool m_SavePhotoInGallery;
    static float SCREEN_EXTRA_MULT_CHANGE_RATE;
    static float SCREEN_EXTRA_MULT_BASE_CAP;
    static float SCREEN_EXTRA_MULT_BASE_MULT;
    static int32 m_colourLeftUOffset;
    static int32 m_colourRightUOffset;
    static int32 m_colourTopVOffset;
    static int32 m_colourBottomVOffset;
    static bool m_bSeamRemover;
    static bool m_bSeamRemoverSeamSearchMode;
    static bool m_bSeamRemoverDebugMode;
    static Int32 m_SeamRemoverMode;
    static Int32 m_SeamRemoverShiftTopLeft;
    static Int32 m_SeamRemoverShiftBottomRight;
    static bool m_smokeyEnable;
    static int32 m_smokeyStrength;
    static int32 m_smokeyDistance;
    static bool m_waterEnable;
    static float m_VisionFXDayNightBalance;
    static bool m_bHeatHazeFX;
    static bool m_bHeatHazeMaskModeTest;
    static Int32 m_HeatHazeFXHourOfDayStart;
    static Int32 m_HeatHazeFXHourOfDayEnd;
    static float m_fHeatHazeFXFadeSpeed;
    static float m_fHeatHazeFXInsideBuildingFadeSpeed;
    static Int32 m_HeatHazeFXType;
    static Int32 m_HeatHazeFXTypeLast;
    static Int32 m_HeatHazeFXIntensity;
    static Int32 m_HeatHazeFXRandomShift;
    static Int32 m_HeatHazeFXSpeedMin;
    static Int32 m_HeatHazeFXSpeedMax;
    static Int32 m_HeatHazeFXScanSizeX;
    static Int32 m_HeatHazeFXScanSizeY;
    static Int32 m_HeatHazeFXRenderSizeX;
    static Int32 m_HeatHazeFXRenderSizeY;
    static bool m_bDarknessFilter;
    static Int32 m_DarknessFilterAlpha;
    static Int32 m_DarknessFilterAlphaDefault;
    static Int32 m_DarknessFilterRadiosityIntensityLimit;
    static bool m_bCCTV;
    static CRGBA m_CCTVcol;
    static bool m_bFog;
    static bool m_bSpeedFX;
    static bool m_bSpeedFXTestMode;
    static Int32 m_SpeedFXAlpha;
    static bool m_bSpeedFXUserFlag;
    static bool m_bSpeedFXUserFlagCurrentFrame;
    static float m_fSpeedFXManualSpeedCurrentFrame;
    static bool m_bInCutscene;
    static bool m_bNightVision;
    static Int32 m_NightVisionGrainStrength;
    static CRGBA m_NightVisionMainCol;
    static float m_fNightVisionSwitchOnFXTime;
    static float m_fNightVisionSwitchOnFXCount;
    static float m_fInfraredVisionSwitchOnFXCount;
    static bool m_bInfraredVision;
    static Int32 m_InfraredVisionGrainStrength;
    static float m_fInfraredVisionFilterRadius;
    static RwRGBAReal m_fInfraredVisionHeatObjectCol;
    static CRGBA m_InfraredVisionCol;
    static CRGBA m_InfraredVisionMainCol;
    static bool m_bRadiosity;
    static bool m_bRadiosityLinearFilter;
    static bool m_bRadiosityStripCopyMode;
    static Int32 m_RadiosityPixelsX;
    static Int32 m_RadiosityPixelsY;
    static Int32 m_RadiosityFilterPasses;
    static Int32 m_RadiosityRenderPasses;
    static Int32 m_RadiosityIntensityLimit;
    static Int32 m_RadiosityIntensity;
    static Int32 m_RadiosityFilterUCorrection;
    static Int32 m_RadiosityFilterVCorrection;
    static bool m_bRadiosityDebug;
    static bool m_bRadiosityBypassTimeCycleIntensityLimit;
    static bool m_bDisableAllPostEffect;
    static bool m_bSavePhotoFromScript;

private:
    friend class CPostEffectsSaveStructure;
    static void SetDMAPkt(RwUInt128 *);
    static RwUInt128 *m_pDmaPkt;
    static bool m_bGrainEnable;
    static int32 m_grainStrength;
    static bool m_bHilightEnable;
    static int32 m_hilightStrength;
    static int32 m_hilightScale;
    static int32 m_hilightOffset;
    static bool m_hilightMblur;
    static int32 m_waterStrength;
    static float m_xoffset;
    static float m_yoffset;
    static float m_waterSpeed;
    static float m_waterFreq;
    static CRGBA m_waterCol;
    static bool m_bWaterDepthDarkness;
    static float m_fWaterFullDarknessDepth;
    static float m_fWaterFXStartUnderWaterness;
    static bool m_bRainEnable;
    static RwRaster *pRasterFrontBuffer;
    static bool m_bColorEnable;
    static int32 m_defScreenXPosn;
    static int32 m_defScreenYPosn;

public:
    static RwRaster *RasterCreatePostEffects(RwRect rect);
};

class CPostEffectsSaveStructure
{
public:
    float m_colour1Multiplier;
    float m_colour2Multiplier;
    float m_extraMultiplier;
    float SCREEN_EXTRA_MULT_CHANGE_RATE;
    float SCREEN_EXTRA_MULT_BASE_CAP;
    float SCREEN_EXTRA_MULT_BASE_MULT;
    int32 m_colourLeftUOffset;
    int32 m_colourRightUOffset;
    int32 m_colourTopVOffset;
    int32 m_colourBottomVOffset;
    bool m_bSeamRemover;
    bool m_bSeamRemoverSeamSearchMode;
    bool m_bSeamRemoverDebugMode;
    Int32 m_SeamRemoverMode;
    Int32 m_SeamRemoverShiftTopLeft;
    Int32 m_SeamRemoverShiftBottomRight;
    bool m_smokeyEnable;
    int32 m_smokeyStrength;
    int32 m_smokeyDistance;
    bool m_waterEnable;
    float m_VisionFXDayNightBalance;
    bool m_bHeatHazeFX;
    bool m_bHeatHazeMaskModeTest;
    Int32 m_HeatHazeFXHourOfDayStart;
    Int32 m_HeatHazeFXHourOfDayEnd;
    float m_fHeatHazeFXFadeSpeed;
    float m_fHeatHazeFXInsideBuildingFadeSpeed;
    Int32 m_HeatHazeFXType;
    Int32 m_HeatHazeFXTypeLast;
    Int32 m_HeatHazeFXIntensity;
    Int32 m_HeatHazeFXRandomShift;
    Int32 m_HeatHazeFXSpeedMin;
    Int32 m_HeatHazeFXSpeedMax;
    Int32 m_HeatHazeFXScanSizeX;
    Int32 m_HeatHazeFXScanSizeY;
    Int32 m_HeatHazeFXRenderSizeX;
    Int32 m_HeatHazeFXRenderSizeY;
    bool m_bDarknessFilter;
    Int32 m_DarknessFilterAlpha;
    Int32 m_DarknessFilterAlphaDefault;
    Int32 m_DarknessFilterRadiosityIntensityLimit;
    bool m_bCCTV;
    CRGBA m_CCTVcol;
    bool m_bFog;
    bool m_bSpeedFX;
    bool m_bSpeedFXTestMode;
    Int32 m_SpeedFXAlpha;
    bool m_bSpeedFXUserFlag;
    bool m_bSpeedFXUserFlagCurrentFrame;
    float m_fSpeedFXManualSpeedCurrentFrame;
    bool m_bInCutscene;
    bool m_bNightVision;
    Int32 m_NightVisionGrainStrength;
    CRGBA m_NightVisionMainCol;
    float m_fNightVisionSwitchOnFXTime;
    float m_fNightVisionSwitchOnFXCount;
    float m_fInfraredVisionSwitchOnFXCount;
    bool m_bInfraredVision;
    Int32 m_InfraredVisionGrainStrength;
    float m_fInfraredVisionFilterRadius;
    RwRGBAReal m_fInfraredVisionHeatObjectCol;
    CRGBA m_InfraredVisionCol;
    CRGBA m_InfraredVisionMainCol;
    bool m_bRadiosity;
    bool m_bRadiosityLinearFilter;
    bool m_bRadiosityStripCopyMode;
    Int32 m_RadiosityPixelsX;
    Int32 m_RadiosityPixelsY;
    Int32 m_RadiosityFilterPasses;
    Int32 m_RadiosityRenderPasses;
    Int32 m_RadiosityIntensityLimit;
    Int32 m_RadiosityIntensity;
    Int32 m_RadiosityFilterUCorrection;
    Int32 m_RadiosityFilterVCorrection;
    bool m_bRadiosityDebug;
    bool m_bRadiosityBypassTimeCycleIntensityLimit;
    bool m_bDisableAllPostEffect;
    bool m_bSavePhotoFromScript;
    bool m_bGrainEnable;
    int32 m_grainStrength;
    bool m_bHilightEnable;
    int32 m_hilightStrength;
    int32 m_hilightScale;
    int32 m_hilightOffset;
    bool m_hilightMblur;
    int32 m_waterStrength;
    float m_xoffset;
    float m_yoffset;
    float m_waterSpeed;
    float m_waterFreq;
    CRGBA m_waterCol;
    bool m_bWaterDepthDarkness;
    float m_fWaterFullDarknessDepth;
    float m_fWaterFXStartUnderWaterness;
    bool m_bRainEnable;
    bool m_bColorEnable;
    int32 m_defScreenXPosn;
    int32 m_defScreenYPosn;
    void CopyValues(bool isExtract);
};
