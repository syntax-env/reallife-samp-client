#include "TimeCycle.h"
#include "Camera.h"
#include "Clock.h"
#include "Timer.h"
#include "player.h"
#include "../Maths/Maths.h"
#include "../Renderer/PostEffects.h"
#include "../Renderer/weather.h"
#include "../Vehicles/Vehicle.h"
#include "../FrontEnd/MobileSettings.h"
#include "../../RWMBR/SDK/rq/RenderQueue.h"
#include "../Renderer/Coronas.h"
#include "../Renderer/Shadows.h"
#include "../Renderer/zonecull.h"
#include "../Animation/CutsceneMgr.h"

extern float gfLaRiotsLightMult;

CColourSet CTimeCycle::m_CurrentColours;
uint8 CTimeCycle::m_nAmbientRed[TC_NUM_TIME_SAMPLES][TC_NUM_WEATHER_TYPES];
uint8 CTimeCycle::m_nAmbientGreen[TC_NUM_TIME_SAMPLES][TC_NUM_WEATHER_TYPES];
uint8 CTimeCycle::m_nAmbientBlue[TC_NUM_TIME_SAMPLES][TC_NUM_WEATHER_TYPES];
uint8 CTimeCycle::m_nAmbientRed_Obj[TC_NUM_TIME_SAMPLES][TC_NUM_WEATHER_TYPES];
uint8 CTimeCycle::m_nAmbientGreen_Obj[TC_NUM_TIME_SAMPLES][TC_NUM_WEATHER_TYPES];
uint8 CTimeCycle::m_nAmbientBlue_Obj[TC_NUM_TIME_SAMPLES][TC_NUM_WEATHER_TYPES];
uint8 CTimeCycle::m_nSkyTopRed[TC_NUM_TIME_SAMPLES][TC_NUM_WEATHER_TYPES];
uint8 CTimeCycle::m_nSkyTopGreen[TC_NUM_TIME_SAMPLES][TC_NUM_WEATHER_TYPES];
uint8 CTimeCycle::m_nSkyTopBlue[TC_NUM_TIME_SAMPLES][TC_NUM_WEATHER_TYPES];
uint8 CTimeCycle::m_nSkyBottomRed[TC_NUM_TIME_SAMPLES][TC_NUM_WEATHER_TYPES];
uint8 CTimeCycle::m_nSkyBottomGreen[TC_NUM_TIME_SAMPLES][TC_NUM_WEATHER_TYPES];
uint8 CTimeCycle::m_nSkyBottomBlue[TC_NUM_TIME_SAMPLES][TC_NUM_WEATHER_TYPES];
uint8 CTimeCycle::m_nSunCoreRed[TC_NUM_TIME_SAMPLES][TC_NUM_WEATHER_TYPES];
uint8 CTimeCycle::m_nSunCoreGreen[TC_NUM_TIME_SAMPLES][TC_NUM_WEATHER_TYPES];
uint8 CTimeCycle::m_nSunCoreBlue[TC_NUM_TIME_SAMPLES][TC_NUM_WEATHER_TYPES];
uint8 CTimeCycle::m_nSunCoronaRed[TC_NUM_TIME_SAMPLES][TC_NUM_WEATHER_TYPES];
uint8 CTimeCycle::m_nSunCoronaGreen[TC_NUM_TIME_SAMPLES][TC_NUM_WEATHER_TYPES];
uint8 CTimeCycle::m_nSunCoronaBlue[TC_NUM_TIME_SAMPLES][TC_NUM_WEATHER_TYPES];
Int8 CTimeCycle::m_fSunSize[TC_NUM_TIME_SAMPLES][TC_NUM_WEATHER_TYPES];
Int8 CTimeCycle::m_fSpriteSize[TC_NUM_TIME_SAMPLES][TC_NUM_WEATHER_TYPES];
Int8 CTimeCycle::m_fSpriteBrightness[TC_NUM_TIME_SAMPLES][TC_NUM_WEATHER_TYPES];
UInt8 CTimeCycle::m_nShadowStrength[TC_NUM_TIME_SAMPLES][TC_NUM_WEATHER_TYPES];
UInt8 CTimeCycle::m_nLightShadowStrength[TC_NUM_TIME_SAMPLES][TC_NUM_WEATHER_TYPES];
UInt8 CTimeCycle::m_nPoleShadowStrength[TC_NUM_TIME_SAMPLES][TC_NUM_WEATHER_TYPES];
Int16 CTimeCycle::m_fFarClip[TC_NUM_TIME_SAMPLES][TC_NUM_WEATHER_TYPES];
Int16 CTimeCycle::m_fFogStart[TC_NUM_TIME_SAMPLES][TC_NUM_WEATHER_TYPES];
UInt8 CTimeCycle::m_fLightsOnGroundBrightness[TC_NUM_TIME_SAMPLES][TC_NUM_WEATHER_TYPES];
uint8 CTimeCycle::m_nLowCloudsRed[TC_NUM_TIME_SAMPLES][TC_NUM_WEATHER_TYPES];
uint8 CTimeCycle::m_nLowCloudsGreen[TC_NUM_TIME_SAMPLES][TC_NUM_WEATHER_TYPES];
uint8 CTimeCycle::m_nLowCloudsBlue[TC_NUM_TIME_SAMPLES][TC_NUM_WEATHER_TYPES];
uint8 CTimeCycle::m_nFluffyCloudsBottomRed[TC_NUM_TIME_SAMPLES][TC_NUM_WEATHER_TYPES];
uint8 CTimeCycle::m_nFluffyCloudsBottomGreen[TC_NUM_TIME_SAMPLES][TC_NUM_WEATHER_TYPES];
uint8 CTimeCycle::m_nFluffyCloudsBottomBlue[TC_NUM_TIME_SAMPLES][TC_NUM_WEATHER_TYPES];
UInt8 CTimeCycle::m_fWaterRed[TC_NUM_TIME_SAMPLES][TC_NUM_WEATHER_TYPES];
UInt8 CTimeCycle::m_fWaterGreen[TC_NUM_TIME_SAMPLES][TC_NUM_WEATHER_TYPES];
UInt8 CTimeCycle::m_fWaterBlue[TC_NUM_TIME_SAMPLES][TC_NUM_WEATHER_TYPES];
UInt8 CTimeCycle::m_fWaterAlpha[TC_NUM_TIME_SAMPLES][TC_NUM_WEATHER_TYPES];
UInt8 CTimeCycle::m_fPostFx1Red[TC_NUM_TIME_SAMPLES][TC_NUM_WEATHER_TYPES];
UInt8 CTimeCycle::m_fPostFx1Green[TC_NUM_TIME_SAMPLES][TC_NUM_WEATHER_TYPES];
UInt8 CTimeCycle::m_fPostFx1Blue[TC_NUM_TIME_SAMPLES][TC_NUM_WEATHER_TYPES];
UInt8 CTimeCycle::m_fPostFx1Alpha[TC_NUM_TIME_SAMPLES][TC_NUM_WEATHER_TYPES];
UInt8 CTimeCycle::m_fPostFx2Red[TC_NUM_TIME_SAMPLES][TC_NUM_WEATHER_TYPES];
UInt8 CTimeCycle::m_fPostFx2Green[TC_NUM_TIME_SAMPLES][TC_NUM_WEATHER_TYPES];
UInt8 CTimeCycle::m_fPostFx2Blue[TC_NUM_TIME_SAMPLES][TC_NUM_WEATHER_TYPES];
UInt8 CTimeCycle::m_fPostFx2Alpha[TC_NUM_TIME_SAMPLES][TC_NUM_WEATHER_TYPES];
UInt8 CTimeCycle::m_fCloudAlpha[TC_NUM_TIME_SAMPLES][TC_NUM_WEATHER_TYPES];
UInt8 CTimeCycle::m_nHighLightMinIntensity[TC_NUM_TIME_SAMPLES][TC_NUM_WEATHER_TYPES];
UInt8 CTimeCycle::m_nWaterFogAlpha[TC_NUM_TIME_SAMPLES][TC_NUM_WEATHER_TYPES];
UInt8 CTimeCycle::m_nDirectionalMult[TC_NUM_TIME_SAMPLES][TC_NUM_WEATHER_TYPES];
CTimeCycleBox CTimeCycle::m_aBoxes[TC_MAX_BOXES];
Int32 CTimeCycle::m_NumBoxes;
RQVector CTimeCycle::m_vRedGrade[TC_NUM_TIME_SAMPLES][TC_NUM_WEATHER_TYPES];
RQVector CTimeCycle::m_vGreenGrade[TC_NUM_TIME_SAMPLES][TC_NUM_WEATHER_TYPES];
RQVector CTimeCycle::m_vBlueGrade[TC_NUM_TIME_SAMPLES][TC_NUM_WEATHER_TYPES];
UInt32 CTimeCycle::m_CurrentStoredValue;
CVector CTimeCycle::m_VectorToSun[TC_NUM_STORED_VALUES];
float CTimeCycle::m_fShadowFrontX[TC_NUM_STORED_VALUES];
float CTimeCycle::m_fShadowFrontY[TC_NUM_STORED_VALUES];
float CTimeCycle::m_fShadowSideX[TC_NUM_STORED_VALUES];
float CTimeCycle::m_fShadowSideY[TC_NUM_STORED_VALUES];
float CTimeCycle::m_fShadowDisplacementX[TC_NUM_STORED_VALUES];
float CTimeCycle::m_fShadowDisplacementY[TC_NUM_STORED_VALUES];
Int32 CTimeCycle::m_FogReduction;
Int32 CTimeCycle::m_ExtraColour;
Int32 CTimeCycle::m_ExtraColourWeatherType;
bool32 CTimeCycle::m_bExtraColourOn;
float CTimeCycle::m_ExtraColourInter;
CRGBA CTimeCycle::m_BelowHorizonGrey(70, 70, 70, 255);
CVector CTimeCycle::m_vecDirnLightToSun;
float CTimeCycle::m_BrightnessAddedToAmbientRed;
float CTimeCycle::m_BrightnessAddedToAmbientGreen;
float CTimeCycle::m_BrightnessAddedToAmbientBlue;

#define TC_MAP_HALF_WIDTH 3000.0f  // the map's edges: name ours, not the original's (unconfirmed)

static const uint8 aTimeSamples[9] = {0, 5, 6, 7, 12, 19, 20, 22, 24};

CColourSet::CColourSet(Int32 Time, Int32 Weather)
{
    m_fAmbientRed = CTimeCycle::m_nAmbientRed[Time][Weather];
    m_fAmbientGreen = CTimeCycle::m_nAmbientGreen[Time][Weather];
    m_fAmbientBlue = CTimeCycle::m_nAmbientBlue[Time][Weather];

    m_fAmbientRed_Obj = CTimeCycle::m_nAmbientRed_Obj[Time][Weather];
    m_fAmbientGreen_Obj = CTimeCycle::m_nAmbientGreen_Obj[Time][Weather];
    m_fAmbientBlue_Obj = CTimeCycle::m_nAmbientBlue_Obj[Time][Weather];

    m_nSkyTopRed = CTimeCycle::m_nSkyTopRed[Time][Weather];
    m_nSkyTopGreen = CTimeCycle::m_nSkyTopGreen[Time][Weather];
    m_nSkyTopBlue = CTimeCycle::m_nSkyTopBlue[Time][Weather];

    m_nSkyBottomRed = CTimeCycle::m_nSkyBottomRed[Time][Weather];
    m_nSkyBottomGreen = CTimeCycle::m_nSkyBottomGreen[Time][Weather];
    m_nSkyBottomBlue = CTimeCycle::m_nSkyBottomBlue[Time][Weather];

    m_nSunCoreRed = CTimeCycle::m_nSunCoreRed[Time][Weather];
    m_nSunCoreGreen = CTimeCycle::m_nSunCoreGreen[Time][Weather];
    m_nSunCoreBlue = CTimeCycle::m_nSunCoreBlue[Time][Weather];

    m_nSunCoronaRed = CTimeCycle::m_nSunCoronaRed[Time][Weather];
    m_nSunCoronaGreen = CTimeCycle::m_nSunCoronaGreen[Time][Weather];
    m_nSunCoronaBlue = CTimeCycle::m_nSunCoronaBlue[Time][Weather];

    m_fSunSize = CTimeCycle::m_fSunSize[Time][Weather];
    m_fSpriteSize = CTimeCycle::m_fSpriteSize[Time][Weather];
    m_fSpriteBrightness = CTimeCycle::m_fSpriteBrightness[Time][Weather];
    m_nShadowStrength = CTimeCycle::m_nShadowStrength[Time][Weather];
    m_nLightShadowStrength = CTimeCycle::m_nLightShadowStrength[Time][Weather];
    m_nPoleShadowStrength = CTimeCycle::m_nPoleShadowStrength[Time][Weather];

    m_fFarClip = CTimeCycle::m_fFarClip[Time][Weather];
    m_fFogStart = CTimeCycle::m_fFogStart[Time][Weather];

    m_fLightsOnGroundBrightness = CTimeCycle::m_fLightsOnGroundBrightness[Time][Weather];

    m_nLowCloudsRed = CTimeCycle::m_nLowCloudsRed[Time][Weather];
    m_nLowCloudsGreen = CTimeCycle::m_nLowCloudsGreen[Time][Weather];
    m_nLowCloudsBlue = CTimeCycle::m_nLowCloudsBlue[Time][Weather];

    m_nFluffyCloudsBottomRed = CTimeCycle::m_nFluffyCloudsBottomRed[Time][Weather];
    m_nFluffyCloudsBottomGreen = CTimeCycle::m_nFluffyCloudsBottomGreen[Time][Weather];
    m_nFluffyCloudsBottomBlue = CTimeCycle::m_nFluffyCloudsBottomBlue[Time][Weather];

    m_fWaterRed = CTimeCycle::m_fWaterRed[Time][Weather];
    m_fWaterGreen = CTimeCycle::m_fWaterGreen[Time][Weather];
    m_fWaterBlue = CTimeCycle::m_fWaterBlue[Time][Weather];
    m_fWaterAlpha = CTimeCycle::m_fWaterAlpha[Time][Weather];

    m_fPostFx1Red = CTimeCycle::m_fPostFx1Red[Time][Weather];
    m_fPostFx1Green = CTimeCycle::m_fPostFx1Green[Time][Weather];
    m_fPostFx1Blue = CTimeCycle::m_fPostFx1Blue[Time][Weather];
    m_fPostFx1Alpha = CTimeCycle::m_fPostFx1Alpha[Time][Weather];

    m_fPostFx2Red = CTimeCycle::m_fPostFx2Red[Time][Weather];
    m_fPostFx2Green = CTimeCycle::m_fPostFx2Green[Time][Weather];
    m_fPostFx2Blue = CTimeCycle::m_fPostFx2Blue[Time][Weather];
    m_fPostFx2Alpha = CTimeCycle::m_fPostFx2Alpha[Time][Weather];

    m_fCloudAlpha = CTimeCycle::m_fCloudAlpha[Time][Weather];
    m_nHighLightMinIntensity = CTimeCycle::m_nHighLightMinIntensity[Time][Weather];
    m_nWaterFogAlpha = CTimeCycle::m_nWaterFogAlpha[Time][Weather];

    m_fDirectionalLightMultiplier = CTimeCycle::m_nDirectionalMult[Time][Weather] / 100.0f;
    m_fLODMultiplier = 1.0f;

    m_vRedGrade = CTimeCycle::m_vRedGrade[Time][Weather];
    m_vBlueGrade = CTimeCycle::m_vBlueGrade[Time][Weather];
    m_vGreenGrade = CTimeCycle::m_vGreenGrade[Time][Weather];
}

inline float InterpColorFloat(float val1, float mult1, float val2, float mult2)
{
    float color = CMaths::MultNorm(val1, mult1) + CMaths::MultNorm(val2, mult2);
    return color;
}

inline float InterpValFloat(float val1, float mult1, float val2, float mult2)
{
    const float f = CMaths::MultNorm(val1, mult1) + CMaths::MultNorm(val2, mult2);
    return f;
}

inline int InterpValInt(int32 val1, float mult1, int32 val2, float mult2)
{
    float f = CMaths::MultNorm(val1, mult1) + CMaths::MultNorm(val2, mult2);
    return f;
}

inline int InterpColorInt(int32 val1, float mult1, int32 val2, float mult2)
{
    float color = CMaths::MultNorm(val1, mult1) + CMaths::MultNorm(val2, mult2);
    return color;
}

void CColourSet::Interpolate(CColourSet *pSet1, CColourSet *pSet2, float Mult1, float Mult2, bool bSkipSky)
{
    if (!bSkipSky)
    {
        m_nSkyTopRed = InterpValInt(pSet1->m_nSkyTopRed, Mult1, pSet2->m_nSkyTopRed, Mult2);
        m_nSkyTopGreen = InterpValInt(pSet1->m_nSkyTopGreen, Mult1, pSet2->m_nSkyTopGreen, Mult2);
        m_nSkyTopBlue = InterpValInt(pSet1->m_nSkyTopBlue, Mult1, pSet2->m_nSkyTopBlue, Mult2);

        m_nSkyBottomRed = InterpValInt(pSet1->m_nSkyBottomRed, Mult1, pSet2->m_nSkyBottomRed, Mult2);
        m_nSkyBottomGreen = InterpValInt(pSet1->m_nSkyBottomGreen, Mult1, pSet2->m_nSkyBottomGreen, Mult2);
        m_nSkyBottomBlue = InterpValInt(pSet1->m_nSkyBottomBlue, Mult1, pSet2->m_nSkyBottomBlue, Mult2);

        m_nSunCoreRed = InterpValInt(pSet1->m_nSunCoreRed, Mult1, pSet2->m_nSunCoreRed, Mult2);
        m_nSunCoreGreen = InterpValInt(pSet1->m_nSunCoreGreen, Mult1, pSet2->m_nSunCoreGreen, Mult2);
        m_nSunCoreBlue = InterpValInt(pSet1->m_nSunCoreBlue, Mult1, pSet2->m_nSunCoreBlue, Mult2);

        m_nSunCoronaRed = InterpValInt(pSet1->m_nSunCoronaRed, Mult1, pSet2->m_nSunCoronaRed, Mult2);
        m_nSunCoronaGreen = InterpValInt(pSet1->m_nSunCoronaGreen, Mult1, pSet2->m_nSunCoronaGreen, Mult2);
        m_nSunCoronaBlue = InterpValInt(pSet1->m_nSunCoronaBlue, Mult1, pSet2->m_nSunCoronaBlue, Mult2);

        m_fSunSize = InterpValFloat(pSet1->m_fSunSize, Mult1, pSet2->m_fSunSize, Mult2);

        m_nLowCloudsRed = InterpValInt(pSet1->m_nLowCloudsRed, Mult1, pSet2->m_nLowCloudsRed, Mult2);
        m_nLowCloudsGreen = InterpValInt(pSet1->m_nLowCloudsGreen, Mult1, pSet2->m_nLowCloudsGreen, Mult2);
        m_nLowCloudsBlue = InterpValInt(pSet1->m_nLowCloudsBlue, Mult1, pSet2->m_nLowCloudsBlue, Mult2);

        m_nFluffyCloudsBottomRed =
            InterpValInt(pSet1->m_nFluffyCloudsBottomRed, Mult1, pSet2->m_nFluffyCloudsBottomRed, Mult2);
        m_nFluffyCloudsBottomGreen =
            InterpValInt(pSet1->m_nFluffyCloudsBottomGreen, Mult1, pSet2->m_nFluffyCloudsBottomGreen, Mult2);
        m_nFluffyCloudsBottomBlue =
            InterpValInt(pSet1->m_nFluffyCloudsBottomBlue, Mult1, pSet2->m_nFluffyCloudsBottomBlue, Mult2);
    }

    m_fAmbientRed = InterpColorFloat(pSet1->m_fAmbientRed, Mult1, pSet2->m_fAmbientRed, Mult2);
    m_fAmbientGreen = InterpColorFloat(pSet1->m_fAmbientGreen, Mult1, pSet2->m_fAmbientGreen, Mult2);
    m_fAmbientBlue = InterpColorFloat(pSet1->m_fAmbientBlue, Mult1, pSet2->m_fAmbientBlue, Mult2);

    m_fAmbientRed_Obj = InterpColorFloat(pSet1->m_fAmbientRed_Obj, Mult1, pSet2->m_fAmbientRed_Obj, Mult2);
    m_fAmbientGreen_Obj = InterpColorFloat(pSet1->m_fAmbientGreen_Obj, Mult1, pSet2->m_fAmbientGreen_Obj, Mult2);
    m_fAmbientBlue_Obj = InterpColorFloat(pSet1->m_fAmbientBlue_Obj, Mult1, pSet2->m_fAmbientBlue_Obj, Mult2);

    m_fSpriteSize = InterpValFloat(pSet1->m_fSpriteSize, Mult1, pSet2->m_fSpriteSize, Mult2);
    m_fSpriteBrightness = InterpValFloat(pSet1->m_fSpriteBrightness, Mult1, pSet2->m_fSpriteBrightness, Mult2);

    m_nShadowStrength = InterpValInt(pSet1->m_nShadowStrength, Mult1, pSet2->m_nShadowStrength, Mult2);
    m_nLightShadowStrength = InterpValInt(pSet1->m_nLightShadowStrength, Mult1, pSet2->m_nLightShadowStrength, Mult2);
    m_nPoleShadowStrength = InterpValInt(pSet1->m_nPoleShadowStrength, Mult1, pSet2->m_nPoleShadowStrength, Mult2);

    m_fFarClip = InterpValFloat(pSet1->m_fFarClip, Mult1, pSet2->m_fFarClip, Mult2);

    float maxClip;
    const bool inPlane =
        FindPlayerVehicle(-1, false) && (FindPlayerVehicle(-1, false)->GetVehicleType() == VEHICLE_TYPE_PLANE ||
                                         FindPlayerVehicle(-1, false)->GetVehicleType() == VEHICLE_TYPE_HELI);
    if (RQHasCap(RQC_ATC) || RQHasCap(RQC_PVR) || RQHasCap(RQC_SlowGPU))
    {
        if (MobileSettings::Get(MS_Visuals) > 1 || inPlane)
        {
            if (MobileSettings::Get(MS_Visuals) < 3)
                maxClip = 625.0f;
            else
                maxClip = 800.0f;
        }
        else
            maxClip = 450.0f;
    }
    else
    {
        if (MobileSettings::Get(MS_Visuals) > 0 || inPlane)
        {
            if (MobileSettings::Get(MS_Visuals) < 2)
                maxClip = 625.0f;
            else if (MobileSettings::Get(MS_Visuals) == 2)
                maxClip = 700.0f;
            else
                maxClip = 800.0f;
        }
        else
            maxClip = 450.0f;
    }

    m_fFarClip = m_fFarClip > maxClip ? maxClip : m_fFarClip;

    m_fFogStart = InterpValFloat(pSet1->m_fFogStart, Mult1, pSet2->m_fFogStart, Mult2);

    m_fPostFx1Red = InterpColorFloat(pSet1->m_fPostFx1Red, Mult1, pSet2->m_fPostFx1Red, Mult2);
    m_fPostFx1Green = InterpColorFloat(pSet1->m_fPostFx1Green, Mult1, pSet2->m_fPostFx1Green, Mult2);
    m_fPostFx1Blue = InterpColorFloat(pSet1->m_fPostFx1Blue, Mult1, pSet2->m_fPostFx1Blue, Mult2);
    m_fPostFx1Alpha = InterpColorFloat(pSet1->m_fPostFx1Alpha, Mult1, pSet2->m_fPostFx1Alpha, Mult2);

    m_fPostFx2Red = InterpColorFloat(pSet1->m_fPostFx2Red, Mult1, pSet2->m_fPostFx2Red, Mult2);
    m_fPostFx2Green = InterpColorFloat(pSet1->m_fPostFx2Green, Mult1, pSet2->m_fPostFx2Green, Mult2);
    m_fPostFx2Blue = InterpColorFloat(pSet1->m_fPostFx2Blue, Mult1, pSet2->m_fPostFx2Blue, Mult2);
    m_fPostFx2Alpha = InterpColorFloat(pSet1->m_fPostFx2Alpha, Mult1, pSet2->m_fPostFx2Alpha, Mult2);

    m_fLightsOnGroundBrightness =
        InterpValFloat(pSet1->m_fLightsOnGroundBrightness, Mult1, pSet2->m_fLightsOnGroundBrightness, Mult2);
    m_fCloudAlpha = InterpColorFloat(pSet1->m_fCloudAlpha, Mult1, pSet2->m_fCloudAlpha, Mult2);
    m_nHighLightMinIntensity =
        InterpValInt(pSet1->m_nHighLightMinIntensity, Mult1, pSet2->m_nHighLightMinIntensity, Mult2);
    m_nWaterFogAlpha = InterpColorInt(pSet1->m_nWaterFogAlpha, Mult1, pSet2->m_nWaterFogAlpha, Mult2);

    m_fDirectionalLightMultiplier =
        InterpValFloat(pSet1->m_fDirectionalLightMultiplier, Mult1, pSet2->m_fDirectionalLightMultiplier, Mult2);
    m_fLODMultiplier = InterpValFloat(pSet1->m_fLODMultiplier, Mult1, pSet2->m_fLODMultiplier, Mult2);

    m_fWaterRed = InterpColorFloat(pSet1->m_fWaterRed, Mult1, pSet2->m_fWaterRed, Mult2);
    m_fWaterGreen = InterpColorFloat(pSet1->m_fWaterGreen, Mult1, pSet2->m_fWaterGreen, Mult2);
    m_fWaterBlue = InterpColorFloat(pSet1->m_fWaterBlue, Mult1, pSet2->m_fWaterBlue, Mult2);
    m_fWaterAlpha = InterpColorFloat(pSet1->m_fWaterAlpha, Mult1, pSet2->m_fWaterAlpha, Mult2);

    m_vRedGrade = pSet1->m_vRedGrade * Mult1 + pSet2->m_vRedGrade * Mult2;
    m_vGreenGrade = pSet1->m_vGreenGrade * Mult1 + pSet2->m_vGreenGrade * Mult2;
    m_vBlueGrade = pSet1->m_vBlueGrade * Mult1 + pSet2->m_vBlueGrade * Mult2;
}

void CTimeCycle::Update()
{
    CalcColoursForPoint(TheCamera.GetPosition(), &m_CurrentColours);
}

void CTimeCycle::CalcColoursForPoint(CVector Coors, CColourSet *pResult)
{
    float TimeInt, TimeInt2, WInt, WInt2;
    float BoxStrength, BoxStrengthLOD, BoxStrengthFarClip[2];
    CTimeCycleBox *currentTCB, *currentTCBLOD, *currentTCBFarClip[2];
    int16 extraWeather = 0;
    int32 extraSample;

    FindTimeCycleBox(Coors, &currentTCBLOD, &BoxStrengthLOD, true, false, NULL);
    FindTimeCycleBox(Coors, &currentTCBFarClip[0], &BoxStrengthFarClip[0], false, true, NULL);
    if (currentTCBFarClip[0])
    {
        FindTimeCycleBox(Coors, &currentTCBFarClip[1], &BoxStrengthFarClip[1], false, true, currentTCBFarClip[0]);
        if (currentTCBFarClip[1])
        {
            if (currentTCBFarClip[0]->m_bBox.m_vecMax.x - currentTCBFarClip[0]->m_bBox.m_vecMin.x <
                currentTCBFarClip[1]->m_bBox.m_vecMax.x - currentTCBFarClip[1]->m_bBox.m_vecMin.x)
            {
                CTimeCycleBox *pTemp = currentTCBFarClip[0];
                currentTCBFarClip[0] = currentTCBFarClip[1];
                currentTCBFarClip[1] = pTemp;
                float Temp = BoxStrengthFarClip[0];
                BoxStrengthFarClip[0] = BoxStrengthFarClip[1];
                BoxStrengthFarClip[1] = Temp;
            }
        }
    }
    else
        currentTCBFarClip[1] = NULL;

    FindTimeCycleBox(Coors, &currentTCB, &BoxStrength, false, false, NULL);

    float TimeFloat = CMaths::Min(CClock::GetGameClockHours() + CClock::GetGameClockMinutes() / 60.0f +
                                      CClock::GetGameClockSeconds() / 3600.0f,
                                  23.999f);

    int32 nSample1, nSample2;
    for (nSample1 = 0; TimeFloat >= aTimeSamples[nSample1 + 1]; nSample1++)
        ;

    nSample2 = (nSample1 + 1) % TC_NUM_TIME_SAMPLES;

    TimeInt2 = (TimeFloat - aTimeSamples[nSample1]) / (aTimeSamples[nSample1 + 1] - aTimeSamples[nSample1]);
    TimeInt = 1.0f - TimeInt2;

    WInt = CWeather::InterpolationValue;

    // a box's extra colour: timecyc.dat's two extra-colour weathers hold eight each, one per time sample
    if (currentTCB)
    {
        if (currentTCB->m_index < TC_NUM_TIME_SAMPLES)
            extraWeather = WEATHER_EXTRACOLOURS_1;
        else
            extraWeather = WEATHER_EXTRACOLOURS_2;
        extraSample = currentTCB->m_index % TC_NUM_TIME_SAMPLES;
    }

    WInt2 = 1.0f - WInt;

    CColourSet OldWeather, NewWeather;
    CColourSet OldWeatherOldTime(nSample1, CWeather::OldWeatherType);
    CColourSet OldWeatherNewTime(nSample2, CWeather::OldWeatherType);
    CColourSet NewWeatherOldTime(nSample1, CWeather::NewWeatherType);
    CColourSet NewWeatherNewTime(nSample2, CWeather::NewWeatherType);

    float SmogReduction = CMaths::Min(CMaths::Max((TheCamera.GetPosition().z - 20.0f) / 200.0f, 0.0f), 1.0f);
    if (SmogReduction > 0.0f)
    {
        float SmogReduction2 = 1.0f - SmogReduction;
        switch (CWeather::OldWeatherType)
        {
        case WEATHER_EXTRASUNNY_SMOG_LA:
        {
            CColourSet Temp1(nSample1, WEATHER_EXTRASUNNY_LA);
            OldWeatherOldTime.Interpolate(&OldWeatherOldTime, &Temp1, SmogReduction2, SmogReduction, false);
            CColourSet Temp2(nSample2, WEATHER_EXTRASUNNY_LA);
            OldWeatherNewTime.Interpolate(&OldWeatherNewTime, &Temp2, SmogReduction2, SmogReduction, false);
            break;
        }
        case WEATHER_SUNNY_SMOG_LA:
        {
            CColourSet Temp3(nSample1, WEATHER_SUNNY_LA);
            OldWeatherOldTime.Interpolate(&OldWeatherOldTime, &Temp3, SmogReduction2, SmogReduction, false);
            CColourSet Temp4(nSample2, WEATHER_SUNNY_LA);
            OldWeatherNewTime.Interpolate(&OldWeatherNewTime, &Temp4, SmogReduction2, SmogReduction, false);
            break;
        }
        }

        switch (CWeather::NewWeatherType)
        {
        case WEATHER_EXTRASUNNY_SMOG_LA:
        {
            CColourSet Temp5(nSample1, WEATHER_EXTRASUNNY_LA);
            NewWeatherOldTime.Interpolate(&NewWeatherOldTime, &Temp5, SmogReduction2, SmogReduction, false);
            CColourSet Temp6(nSample2, WEATHER_EXTRASUNNY_LA);
            NewWeatherNewTime.Interpolate(&NewWeatherNewTime, &Temp6, SmogReduction2, SmogReduction, false);
            break;
        }
        case WEATHER_SUNNY_SMOG_LA:
        {
            CColourSet Temp7(nSample1, WEATHER_SUNNY_LA);
            NewWeatherOldTime.Interpolate(&NewWeatherOldTime, &Temp7, SmogReduction2, SmogReduction, false);
            CColourSet Temp8(nSample2, WEATHER_SUNNY_LA);
            NewWeatherNewTime.Interpolate(&NewWeatherNewTime, &Temp8, SmogReduction2, SmogReduction, false);
            break;
        }
        }
    }

    OldWeather.Interpolate(&OldWeatherOldTime, &OldWeatherNewTime, TimeInt, TimeInt2, false);
    NewWeather.Interpolate(&NewWeatherOldTime, &NewWeatherNewTime, TimeInt, TimeInt2, false);
    pResult->Interpolate(&OldWeather, &NewWeather, WInt2, WInt, false);

    const float SkyLightsMult = (1.0f / CCoronas::LightsMult + 3.0f) * 0.25f;
    pResult->m_nSkyTopRed = SkyLightsMult * pResult->m_nSkyTopRed;
    pResult->m_nSkyTopGreen = SkyLightsMult * pResult->m_nSkyTopGreen;
    pResult->m_nSkyTopBlue = SkyLightsMult * pResult->m_nSkyTopBlue;
    pResult->m_nSkyBottomRed = SkyLightsMult * pResult->m_nSkyBottomRed;
    pResult->m_nSkyBottomGreen = SkyLightsMult * pResult->m_nSkyBottomGreen;
    pResult->m_nSkyBottomBlue = SkyLightsMult * pResult->m_nSkyBottomBlue;
    pResult->m_nSkyTopRed = MIN(pResult->m_nSkyTopRed, 255);
    pResult->m_nSkyTopGreen = MIN(pResult->m_nSkyTopGreen, 255);
    pResult->m_nSkyTopBlue = MIN(pResult->m_nSkyTopBlue, 255);
    pResult->m_nSkyBottomRed = MIN(pResult->m_nSkyBottomRed, 255);
    pResult->m_nSkyBottomGreen = MIN(pResult->m_nSkyBottomGreen, 255);
    pResult->m_nSkyBottomBlue = MIN(pResult->m_nSkyBottomBlue, 255);

    if (m_FogReduction)
        pResult->m_fFarClip = CMaths::Max(pResult->m_fFarClip, m_FogReduction * 10.15625f);

    m_CurrentStoredValue = (m_CurrentStoredValue + 1) & 15;
    {
        const float Angle = CClock::GetMinutesSinceMidnight() * (6.2831855f / 1440.0f);
        m_VectorToSun[m_CurrentStoredValue] = CVector(0.7f + CMaths::Sin(Angle), -0.7f, 0.2f - CMaths::Cos(Angle));
    }
    m_VectorToSun[m_CurrentStoredValue].Normalise();

    if (currentTCB && currentTCB->m_index >= 0)
    {
        float Inter = currentTCB->m_percentage * BoxStrength;
        float InterOld = 1.0f - Inter;

        // each group's first channel interpolates the table's value first and the others the result's: the
        // original's vadd operand order (table + result for red, result + table for green and blue)
        if (m_nSkyTopRed[extraSample][extraWeather] != 255)
        {
            pResult->m_nSkyTopRed =
                InterpColorInt(m_nSkyTopRed[extraSample][extraWeather], Inter, pResult->m_nSkyTopRed, InterOld);
            pResult->m_nSkyTopGreen =
                InterpColorInt(pResult->m_nSkyTopGreen, InterOld, m_nSkyTopGreen[extraSample][extraWeather], Inter);
            pResult->m_nSkyTopBlue =
                InterpColorInt(pResult->m_nSkyTopBlue, InterOld, m_nSkyTopBlue[extraSample][extraWeather], Inter);
        }
        if (m_nSkyBottomRed[extraSample][extraWeather] != 255)
        {
            pResult->m_nSkyBottomRed =
                InterpColorInt(m_nSkyBottomRed[extraSample][extraWeather], Inter, pResult->m_nSkyBottomRed, InterOld);
            pResult->m_nSkyBottomGreen = InterpColorInt(pResult->m_nSkyBottomGreen, InterOld,
                                                        m_nSkyBottomGreen[extraSample][extraWeather], Inter);
            pResult->m_nSkyBottomBlue =
                InterpColorInt(pResult->m_nSkyBottomBlue, InterOld, m_nSkyBottomBlue[extraSample][extraWeather], Inter);
        }
        if (m_fWaterRed[extraSample][extraWeather] != 255)
        {
            pResult->m_fWaterRed =
                InterpColorFloat(m_fWaterRed[extraSample][extraWeather], Inter, pResult->m_fWaterRed, InterOld);
            pResult->m_fWaterGreen =
                InterpColorFloat(pResult->m_fWaterGreen, InterOld, m_fWaterGreen[extraSample][extraWeather], Inter);
            pResult->m_fWaterBlue =
                InterpColorFloat(pResult->m_fWaterBlue, InterOld, m_fWaterBlue[extraSample][extraWeather], Inter);
            pResult->m_fWaterAlpha =
                InterpColorFloat(pResult->m_fWaterAlpha, InterOld, m_fWaterAlpha[extraSample][extraWeather], Inter);
        }
        if (m_nAmbientRed[extraSample][extraWeather] != 255)
        {
            pResult->m_fAmbientRed =
                InterpColorFloat(m_nAmbientRed[extraSample][extraWeather], Inter, pResult->m_fAmbientRed, InterOld);
            pResult->m_fAmbientGreen =
                InterpColorFloat(pResult->m_fAmbientGreen, InterOld, m_nAmbientGreen[extraSample][extraWeather], Inter);
            pResult->m_fAmbientBlue =
                InterpColorFloat(pResult->m_fAmbientBlue, InterOld, m_nAmbientBlue[extraSample][extraWeather], Inter);
        }
        if (m_nAmbientRed_Obj[extraSample][extraWeather] != 255)
        {
            pResult->m_fAmbientRed_Obj = InterpColorFloat(m_nAmbientRed_Obj[extraSample][extraWeather], Inter,
                                                          pResult->m_fAmbientRed_Obj, InterOld);
            pResult->m_fAmbientGreen_Obj = InterpColorFloat(pResult->m_fAmbientGreen_Obj, InterOld,
                                                            m_nAmbientGreen_Obj[extraSample][extraWeather], Inter);
            pResult->m_fAmbientBlue_Obj = InterpColorFloat(pResult->m_fAmbientBlue_Obj, InterOld,
                                                           m_nAmbientBlue_Obj[extraSample][extraWeather], Inter);
        }
        if (m_fFarClip[extraSample][extraWeather] != -1)
        {
            pResult->m_fFarClip = InterpValFloat(pResult->m_fFarClip > m_fFarClip[extraSample][extraWeather]
                                                     ? m_fFarClip[extraSample][extraWeather]
                                                     : pResult->m_fFarClip,
                                                 Inter, pResult->m_fFarClip, InterOld);
        }
        if (m_fFogStart[extraSample][extraWeather] != -1)
        {
            pResult->m_fFogStart =
                InterpValFloat(m_fFogStart[extraSample][extraWeather], Inter, pResult->m_fFogStart, InterOld);
        }
        if (m_fPostFx1Red[extraSample][extraWeather] != 255)
        {
            pResult->m_fPostFx1Red =
                InterpColorFloat(m_fPostFx1Red[extraSample][extraWeather], Inter, pResult->m_fPostFx1Red, InterOld);
            pResult->m_fPostFx1Green =
                InterpColorFloat(pResult->m_fPostFx1Green, InterOld, m_fPostFx1Green[extraSample][extraWeather], Inter);
            pResult->m_fPostFx1Blue =
                InterpColorFloat(pResult->m_fPostFx1Blue, InterOld, m_fPostFx1Blue[extraSample][extraWeather], Inter);
            pResult->m_fPostFx1Alpha =
                InterpColorFloat(pResult->m_fPostFx1Alpha, InterOld, m_fPostFx1Alpha[extraSample][extraWeather], Inter);
        }
        if (m_fPostFx2Red[extraSample][extraWeather] != 255)
        {
            pResult->m_fPostFx2Red =
                InterpColorFloat(m_fPostFx2Red[extraSample][extraWeather], Inter, pResult->m_fPostFx2Red, InterOld);
            pResult->m_fPostFx2Green =
                InterpColorFloat(pResult->m_fPostFx2Green, InterOld, m_fPostFx2Green[extraSample][extraWeather], Inter);
            pResult->m_fPostFx2Blue =
                InterpColorFloat(pResult->m_fPostFx2Blue, InterOld, m_fPostFx2Blue[extraSample][extraWeather], Inter);
            pResult->m_fPostFx2Alpha =
                InterpColorFloat(pResult->m_fPostFx2Alpha, InterOld, m_fPostFx2Alpha[extraSample][extraWeather], Inter);
        }
        pResult->m_vRedGrade = pResult->m_vRedGrade * InterOld + m_vRedGrade[extraSample][extraWeather] * Inter;
        pResult->m_vGreenGrade = pResult->m_vGreenGrade * InterOld + m_vGreenGrade[extraSample][extraWeather] * Inter;
        pResult->m_vBlueGrade = pResult->m_vBlueGrade * InterOld + m_vBlueGrade[extraSample][extraWeather] * Inter;
    }

    if (currentTCBLOD)
        pResult->m_fLODMultiplier = InterpValFloat(pResult->m_fLODMultiplier, 1.0f - BoxStrengthLOD,
                                                   currentTCBLOD->m_lodMult / 32.0f, BoxStrengthLOD);

    for (Int32 Box = 0; Box < 2; Box++)
    {
        if (currentTCBFarClip[Box])
            pResult->m_fFarClip = InterpValFloat(pResult->m_fFarClip, 1.0f - BoxStrengthFarClip[Box],
                                                 pResult->m_fFarClip > currentTCBFarClip[Box]->m_farClip
                                                     ? currentTCBFarClip[Box]->m_farClip
                                                     : pResult->m_fFarClip,
                                                 BoxStrengthFarClip[Box]);
    }

    if (m_bExtraColourOn)
    {
        m_ExtraColourInter = MIN(1.0f, m_ExtraColourInter + CTimer::GetTimeStep() / 120.0f);
    }
    else
    {
        m_ExtraColourInter = MAX(0.0f, m_ExtraColourInter - CTimer::GetTimeStep() / 120.0f);
    }

    if (m_ExtraColourInter > 0.0f)
    {
        const float Inter = 1.0f - m_ExtraColourInter;
        CColourSet Temp(m_ExtraColour, m_ExtraColourWeatherType);
        pResult->Interpolate(pResult, &Temp, Inter, m_ExtraColourInter,
                             !(m_nSkyTopRed[m_ExtraColour][m_ExtraColourWeatherType] ||
                               m_nSkyTopGreen[m_ExtraColour][m_ExtraColourWeatherType] ||
                               m_nSkyTopBlue[m_ExtraColour][m_ExtraColourWeatherType]));
    }

    if (CWeather::UnderWaterness > 0.0f)
    {
        CColourSet UnderWater1(nSample1, WEATHER_UNDERWATER);
        CColourSet UnderWater2(nSample2, WEATHER_UNDERWATER);
        CColourSet UnderWater;
        UnderWater.Interpolate(&UnderWater1, &UnderWater2, TimeInt, TimeInt2, false);
        const float DarknessMult = 1.0f;
        UnderWater.m_nSkyTopRed *= DarknessMult;
        UnderWater.m_nSkyTopGreen *= DarknessMult;
        UnderWater.m_nSkyTopBlue *= DarknessMult;
        UnderWater.m_nSkyBottomRed *= DarknessMult;
        UnderWater.m_nSkyBottomGreen *= DarknessMult;
        UnderWater.m_nSkyBottomBlue *= DarknessMult;
        UnderWater.m_fAmbientRed *= DarknessMult;
        UnderWater.m_fAmbientGreen *= DarknessMult;
        UnderWater.m_fAmbientBlue *= DarknessMult;
        UnderWater.m_fAmbientRed_Obj *= DarknessMult;
        UnderWater.m_fAmbientGreen_Obj *= DarknessMult;
        UnderWater.m_fAmbientBlue_Obj *= DarknessMult;
        pResult->Interpolate(pResult, &UnderWater, 1.0f - CWeather::UnderWaterness, CWeather::UnderWaterness, false);
    }

    static Int32 TUNNEL_EXTRA_COLOUR = 9;
    if (CWeather::InTunnelness > 0.0f)
    {
        const float Inter = 1.0f - CWeather::InTunnelness;
        Int32 ExtraColour = TUNNEL_EXTRA_COLOUR % TC_NUM_TIME_SAMPLES;
        Int32 ExtraColourWeather = TUNNEL_EXTRA_COLOUR / TC_NUM_TIME_SAMPLES + WEATHER_EXTRACOLOURS_1;
        CColourSet Temp(ExtraColour, ExtraColourWeather);
        pResult->Interpolate(pResult, &Temp, Inter, CWeather::InTunnelness,
                             !(m_nSkyTopRed[ExtraColour][ExtraColourWeather] ||
                               m_nSkyTopGreen[ExtraColour][ExtraColourWeather] ||
                               m_nSkyTopBlue[ExtraColour][ExtraColourWeather]));
    }

    pResult->m_fAmbientRed = (Int32)pResult->m_fAmbientRed;
    pResult->m_fAmbientGreen = (Int32)pResult->m_fAmbientGreen;
    pResult->m_fAmbientBlue = (Int32)pResult->m_fAmbientBlue;
    pResult->m_fAmbientRed_Obj = (Int32)pResult->m_fAmbientRed_Obj;
    pResult->m_fAmbientGreen_Obj = (Int32)pResult->m_fAmbientGreen_Obj;
    pResult->m_fAmbientBlue_Obj = (Int32)pResult->m_fAmbientBlue_Obj;

    const float inv255 = 1.0f / 255.0f;
    pResult->m_fAmbientRed *= inv255;
    pResult->m_fAmbientGreen *= inv255;
    pResult->m_fAmbientBlue *= inv255;
    pResult->m_fAmbientRed_Obj *= inv255;
    pResult->m_fAmbientGreen_Obj *= inv255;
    pResult->m_fAmbientBlue_Obj *= inv255;

    CShadows::CalcPedShadowValues(m_VectorToSun[m_CurrentStoredValue], &m_fShadowFrontX[m_CurrentStoredValue],
                                  &m_fShadowFrontY[m_CurrentStoredValue], &m_fShadowSideX[m_CurrentStoredValue],
                                  &m_fShadowSideY[m_CurrentStoredValue], &m_fShadowDisplacementX[m_CurrentStoredValue],
                                  &m_fShadowDisplacementY[m_CurrentStoredValue]);

    if (TheCamera.m_cameraMatrix.GetForward().z < -0.9f ||
        (!CWeather::bScriptsForceRain &&
         (CCullZones::PlayerNoRain() || CCullZones::CamNoRain() || CCutsceneMgr::IsCutsceneRunning())))
    {
        m_FogReduction = MIN(m_FogReduction + 1, 64);
    }
    else
    {
        m_FogReduction = MAX(m_FogReduction - 1, 0);
    }

    const float CamZ = TheCamera.GetPosition().z;
    if (CamZ >= 200.0f)
    {
        if (CamZ > 500.0f)
            pResult->m_fFarClip = CMaths::Min(pResult->m_fFarClip, 1000.0f);
        else if (pResult->m_fFarClip > 1000.0f)
        {
            const float Interp = (CamZ - 200.0f) / 300.0f;
            pResult->m_fFarClip = Interp * 1000.0f + (1.0f - Interp) * pResult->m_fFarClip;
        }
    }

    static uint8 GreyValuesDuringDay[8] = {30, 30, 30, 50, 60, 60, 50, 35};
    const uint8 bhg = InterpValInt(GreyValuesDuringDay[nSample1], TimeInt, GreyValuesDuringDay[nSample2], TimeInt2);
    // seeded with bhg and read back: red converts bhg as a signed int (vcvt.f32.s32), green and blue as an unsigned
    // one (vcvt.f32.u32, sharing one product), which only comes out when their values go through memory
    m_BelowHorizonGrey.red = bhg;
    m_BelowHorizonGrey.green = bhg;
    m_BelowHorizonGrey.blue = bhg;
    m_BelowHorizonGrey.red =
        InterpValInt(m_BelowHorizonGrey.red, 1.0f - CWeather::UnderWaterness, GetFogRed(), CWeather::UnderWaterness);
    m_BelowHorizonGrey.green = InterpValInt(m_BelowHorizonGrey.green, 1.0f - CWeather::UnderWaterness, GetFogGreen(),
                                            CWeather::UnderWaterness);
    m_BelowHorizonGrey.blue =
        InterpValInt(m_BelowHorizonGrey.blue, 1.0f - CWeather::UnderWaterness, GetFogBlue(), CWeather::UnderWaterness);

    pResult->m_fAmbientRed_BeforeBrightness = pResult->m_fAmbientRed;
    pResult->m_fAmbientGreen_BeforeBrightness = pResult->m_fAmbientGreen;
    pResult->m_fAmbientBlue_BeforeBrightness = pResult->m_fAmbientBlue;

    float AmbientMult = 1.0f;
    int brightnessSetting = MobileSettings::Get(MS_Brightness);
    if (brightnessSetting < 60)
    {
        AmbientMult = brightnessSetting / 60.0f * 0.8f + 0.2f;
        pResult->m_fAmbientRed *= AmbientMult;
        pResult->m_fAmbientGreen *= AmbientMult;
        pResult->m_fAmbientBlue *= AmbientMult;
    }
    else
    {
        AmbientMult = (brightnessSetting - 60.0f) * 2.0f / 40.0f + 1.0f;
        float HighestColour =
            CMaths::Max(CMaths::Max(pResult->m_fAmbientRed, pResult->m_fAmbientGreen), pResult->m_fAmbientBlue);
        float ToAdd = HighestColour * AmbientMult - HighestColour;
        pResult->m_fAmbientRed += ToAdd;
        pResult->m_fAmbientGreen += ToAdd;
        pResult->m_fAmbientBlue += ToAdd;
    }

    if (AmbientMult > 1.0f)
    {
        float MinAmbientVal = (AmbientMult - 1.0f) * 0.12f * 0.5f;
        float MaxColour =
            CMaths::Max(CMaths::Max(pResult->m_fAmbientRed, pResult->m_fAmbientGreen), pResult->m_fAmbientBlue);
        float OldAmbientRed = pResult->m_fAmbientRed;
        float OldAmbientGreen = pResult->m_fAmbientGreen;
        float OldAmbientBlue = pResult->m_fAmbientBlue;
        if (MaxColour == 0.0f)
        {
            pResult->m_fAmbientRed = pResult->m_fAmbientGreen = pResult->m_fAmbientBlue = 0.001f;
            MaxColour = 0.001f;
        }
        if (MinAmbientVal > MaxColour)
        {
            float Mult = MinAmbientVal / MaxColour;
            pResult->m_fAmbientRed *= Mult;
            pResult->m_fAmbientGreen *= Mult;
            pResult->m_fAmbientBlue *= Mult;
        }
        m_BrightnessAddedToAmbientRed = pResult->m_fAmbientRed - OldAmbientRed;
        m_BrightnessAddedToAmbientGreen = pResult->m_fAmbientGreen - OldAmbientGreen;
        m_BrightnessAddedToAmbientBlue = pResult->m_fAmbientBlue - OldAmbientBlue;
    }

    float DistToMap = 0.0f;
    if (Coors.x < -TC_MAP_HALF_WIDTH)
        DistToMap += -TC_MAP_HALF_WIDTH - Coors.x;
    else if (Coors.x > TC_MAP_HALF_WIDTH)
        DistToMap += Coors.x - TC_MAP_HALF_WIDTH;
    if (Coors.y < -TC_MAP_HALF_WIDTH)
        DistToMap += -TC_MAP_HALF_WIDTH - Coors.y;
    else if (Coors.y > TC_MAP_HALF_WIDTH)
        DistToMap += Coors.y - TC_MAP_HALF_WIDTH;

    if (DistToMap >= 1000.0f)
        pResult->m_fLODMultiplier *= 2.0f;
    else if (DistToMap >= 0.0f)
        pResult->m_fLODMultiplier *= DistToMap / 1000.0f + 1.0f;

    SetConstantParametersForPostFX();
}

float CTimeCycle::FindFarClipForCoors(CVector Coors)
{
    CColourSet Temp;
    bool bExtraCol = m_bExtraColourOn;
    m_bExtraColourOn = false;
    float fExtraColourInter = m_ExtraColourInter;
    m_ExtraColourInter = 0.0f;
    CalcColoursForPoint(Coors, &Temp);
    m_bExtraColourOn = bExtraCol;
    m_ExtraColourInter = fExtraColourInter;
    return Temp.m_fFarClip;
}

void CTimeCycle::StartExtraColour(Int32 ExtraColour, bool bFade)
{
    m_ExtraColour = ExtraColour % TC_NUM_TIME_SAMPLES;
    m_ExtraColourWeatherType = ExtraColour / TC_NUM_TIME_SAMPLES + WEATHER_EXTRACOLOURS_1;
    m_bExtraColourOn = true;
    m_ExtraColourInter = bFade ? 0.0f : 1.0f;
}

void CTimeCycle::StopExtraColour(bool bFade)
{
    m_bExtraColourOn = false;
    if (!bFade)
        m_ExtraColourInter = 0.0f;
}

void CTimeCycle::AddOne(CBox &bBox, Int16 farClip, Int32 index, float percentage, float range, float LODMult)
{
    // the LOD multiplier last: arm64's line table has the box, far clip, index, percentage and range at 1442-1446 and
    // the multiplier from 1449 on (how its lines 1449-1458 are laid out is unconfirmed)
    m_aBoxes[m_NumBoxes].m_bBox = bBox;
    m_aBoxes[m_NumBoxes].m_farClip = farClip;
    m_aBoxes[m_NumBoxes].m_index = index;
    m_aBoxes[m_NumBoxes].m_percentage = percentage * 0.01f;
    m_aBoxes[m_NumBoxes].m_range = range;
    m_aBoxes[m_NumBoxes].m_lodMult = LODMult * 32.0f;
    if (LODMult > 4.0f)
        m_aBoxes[m_NumBoxes].m_lodMult = 128;
    m_NumBoxes++;
}

void CTimeCycle::FindTimeCycleBox(CVector vec, CTimeCycleBox **ppCurrentTCB, float *pBoxStrength, bool bLOD,
                                  bool bFarClip, CTimeCycleBox *pAlreadyFoundBox)
{
    *ppCurrentTCB = NULL;
    *pBoxStrength = 0.0f;

    for (Int32 i = 0; i < m_NumBoxes; i++)
    {
        CTimeCycleBox *pTestTCBox = &m_aBoxes[i];

        // the original tests the box's address (cmp r0, #0 at the top of the loop)
        if (pTestTCBox == NULL)
            continue;
        if (bLOD && pTestTCBox->m_lodMult == 32)
            continue;
        if (bFarClip && pTestTCBox->m_farClip == 0)
            continue;
        if (pTestTCBox == pAlreadyFoundBox)
            continue;

        float range = pTestTCBox->m_range;
        if (vec.x < pTestTCBox->m_bBox.m_vecMin.x - range || vec.y < pTestTCBox->m_bBox.m_vecMin.y - range ||
            vec.z < pTestTCBox->m_bBox.m_vecMin.z - range / 3.0f || vec.x > pTestTCBox->m_bBox.m_vecMax.x + range ||
            vec.y > pTestTCBox->m_bBox.m_vecMax.y + range || vec.z > pTestTCBox->m_bBox.m_vecMax.z + range / 3.0f)
            continue;

        float DistX, DistY, DistZ;
        if (vec.x > pTestTCBox->m_bBox.m_vecMax.x)
            DistX = vec.x - pTestTCBox->m_bBox.m_vecMax.x;
        else if (vec.x < pTestTCBox->m_bBox.m_vecMin.x)
            DistX = pTestTCBox->m_bBox.m_vecMin.x - vec.x;
        else
            DistX = 0.0f;
        if (vec.y > pTestTCBox->m_bBox.m_vecMax.y)
            DistY = vec.y - pTestTCBox->m_bBox.m_vecMax.y;
        else if (vec.y < pTestTCBox->m_bBox.m_vecMin.y)
            DistY = pTestTCBox->m_bBox.m_vecMin.y - vec.y;
        else
            DistY = 0.0f;
        if (vec.z > pTestTCBox->m_bBox.m_vecMax.z)
            DistZ = vec.z - pTestTCBox->m_bBox.m_vecMax.z;
        else if (vec.z < pTestTCBox->m_bBox.m_vecMin.z)
            DistZ = pTestTCBox->m_bBox.m_vecMin.z - vec.z;
        else
            DistZ = 0.0f;
        DistZ *= 3.0f;

        float Distance = CMaths::Sqrt(DistX * DistX + DistY * DistY + DistZ * DistZ);
        if (Distance <= 0.0f)
        {
            *ppCurrentTCB = pTestTCBox;
            *pBoxStrength = 1.0f;
        }
        else
        {
            float Strength = 1.0f - Distance / range;
            if (Strength > *pBoxStrength)
            {
                *ppCurrentTCB = pTestTCBox;
                *pBoxStrength = Strength;
            }
        }
    }
}

void CTimeCycle::Shutdown()
{
}

void CTimeCycle::InitForRestart()
{
    m_bExtraColourOn = false;
    m_ExtraColourInter = 0.0f;
}

void CTimeCycle::SetConstantParametersForPostFX()
{
    if (CPostEffects::IsVisionFXActive() == true)
    {
        if (CPostEffects::m_bNightVision)
        {
            m_CurrentColours.m_nShadowStrength = 0;
            m_CurrentColours.m_nLightShadowStrength = 0;
            m_CurrentColours.m_nPoleShadowStrength = 0;
            m_CurrentColours.m_fAmbientRed = 0.0f;
            m_CurrentColours.m_fAmbientGreen = 0.4f;
            m_CurrentColours.m_fAmbientBlue = 0.0f;
            m_CurrentColours.m_fAmbientRed_Obj = 0.0f;
            m_CurrentColours.m_fAmbientGreen_Obj = 0.4f;
            m_CurrentColours.m_fAmbientBlue_Obj = 0.0f;
            m_CurrentColours.m_nSkyTopRed = 0;
            m_CurrentColours.m_nSkyTopGreen = 128;
            m_CurrentColours.m_nSkyTopBlue = 0;
            m_CurrentColours.m_nSkyBottomRed = 0;
            m_CurrentColours.m_nSkyBottomGreen = 128;
            m_CurrentColours.m_nSkyBottomBlue = 0;
        }
        if (CPostEffects::m_bInfraredVision)
        {
            m_CurrentColours.m_nShadowStrength = 0;
            m_CurrentColours.m_nLightShadowStrength = 0;
            m_CurrentColours.m_nPoleShadowStrength = 0;
            m_CurrentColours.m_fLightsOnGroundBrightness = 0.0f;
            m_CurrentColours.m_nHighLightMinIntensity = 0;
            m_CurrentColours.m_nWaterFogAlpha = 0;
            m_CurrentColours.m_fAmbientRed = 0.0f;
            m_CurrentColours.m_fAmbientGreen = 0.0f;
            m_CurrentColours.m_fAmbientBlue = 1.0f;
            m_CurrentColours.m_fAmbientRed_Obj = 0.0f;
            m_CurrentColours.m_fAmbientGreen_Obj = 0.0f;
            m_CurrentColours.m_fAmbientBlue_Obj = 1.0f;
            m_CurrentColours.m_nSkyTopRed = 0;
            m_CurrentColours.m_nSkyTopGreen = 0;
            m_CurrentColours.m_nSkyTopBlue = 128;
            m_CurrentColours.m_nSkyBottomRed = 0;
            m_CurrentColours.m_nSkyBottomGreen = 0;
            m_CurrentColours.m_nSkyBottomBlue = 128;
        }
    }
}

float CTimeCycle::GetAmbientRed()
{
    return m_CurrentColours.m_fAmbientRed * gfLaRiotsLightMult;
}
float CTimeCycle::GetAmbientGreen()
{
    return m_CurrentColours.m_fAmbientGreen * gfLaRiotsLightMult;
}
float CTimeCycle::GetAmbientBlue()
{
    return m_CurrentColours.m_fAmbientBlue * gfLaRiotsLightMult;
}

float CTimeCycle::GetAmbientRed_Obj()
{
    return m_CurrentColours.m_fAmbientRed_Obj;
}
float CTimeCycle::GetAmbientGreen_Obj()
{
    return m_CurrentColours.m_fAmbientGreen_Obj;
}
float CTimeCycle::GetAmbientBlue_Obj()
{
    return m_CurrentColours.m_fAmbientBlue_Obj;
}

float CTimeCycle::GetAmbientRed_BeforeBrightness()
{
    return m_CurrentColours.m_fAmbientRed_BeforeBrightness * gfLaRiotsLightMult;
}
float CTimeCycle::GetAmbientGreen_BeforeBrightness()
{
    return m_CurrentColours.m_fAmbientGreen_BeforeBrightness * gfLaRiotsLightMult;
}
float CTimeCycle::GetAmbientBlue_BeforeBrightness()
{
    return m_CurrentColours.m_fAmbientBlue_BeforeBrightness * gfLaRiotsLightMult;
}
