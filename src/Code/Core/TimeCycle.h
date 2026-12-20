// Partial: from the DWARF; declarations are added as decompiled units need them.
#pragma once

#include "../Collision/ColBox.h"
#include "Endianness.h"
#include "dma.h"
#include "../Renderer/color.h"
#include "../../RWMBR/SDK/rq/RQVector.h"

// names ours, not the original's (unconfirmed):
#define TC_NUM_TIME_SAMPLES 8  // the colour tables' times of day (aTimeSamples)
#define TC_NUM_WEATHER_TYPES 23  // the colour tables' weathers, the extra colours' included
#define TC_MAX_BOXES 32  // m_aBoxes
#define TC_NUM_STORED_VALUES 16  // m_VectorToSun and the shadow vectors, a ring of the last values

class CBox;
class CColourSet;
class CRGBA;
class CTimeCycleBox;
class CVector;
class RQVector;

class CTimeCycleBox
{
public:
    CBox m_bBox;
    Int16 m_farClip;
    UInt8 m_lodMult;
    Int32 m_index;
    float m_percentage;
    float m_range;
};

class CColourSet
{
public:
    float m_fAmbientRed;
    float m_fAmbientGreen;
    float m_fAmbientBlue;
    float m_fAmbientRed_Obj;
    float m_fAmbientGreen_Obj;
    float m_fAmbientBlue_Obj;
    float m_fAmbientRed_BeforeBrightness;
    float m_fAmbientGreen_BeforeBrightness;
    float m_fAmbientBlue_BeforeBrightness;
    uint16 m_nSkyTopRed;
    uint16 m_nSkyTopGreen;
    uint16 m_nSkyTopBlue;
    uint16 m_nSkyBottomRed;
    uint16 m_nSkyBottomGreen;
    uint16 m_nSkyBottomBlue;
    uint16 m_nSunCoreRed;
    uint16 m_nSunCoreGreen;
    uint16 m_nSunCoreBlue;
    uint16 m_nSunCoronaRed;
    uint16 m_nSunCoronaGreen;
    uint16 m_nSunCoronaBlue;
    float m_fSunSize;
    float m_fSpriteSize;
    float m_fSpriteBrightness;
    Int16 m_nShadowStrength;
    Int16 m_nLightShadowStrength;
    Int16 m_nPoleShadowStrength;
    float m_fFarClip;
    float m_fFogStart;
    float m_fLightsOnGroundBrightness;
    uint16 m_nLowCloudsRed;
    uint16 m_nLowCloudsGreen;
    uint16 m_nLowCloudsBlue;
    uint16 m_nFluffyCloudsBottomRed;
    uint16 m_nFluffyCloudsBottomGreen;
    uint16 m_nFluffyCloudsBottomBlue;
    float m_fWaterRed;
    float m_fWaterGreen;
    float m_fWaterBlue;
    float m_fWaterAlpha;
    float m_fPostFx1Red;
    float m_fPostFx1Green;
    float m_fPostFx1Blue;
    float m_fPostFx1Alpha;
    float m_fPostFx2Red;
    float m_fPostFx2Green;
    float m_fPostFx2Blue;
    float m_fPostFx2Alpha;
    float m_fCloudAlpha;
    int32 m_nHighLightMinIntensity;
    uint16 m_nWaterFogAlpha;
    float m_fDirectionalLightMultiplier;
    float m_fLODMultiplier;
    RQVector m_vRedGrade;
    RQVector m_vGreenGrade;
    RQVector m_vBlueGrade;
    CColourSet() {}
    CColourSet(Int32 Time, Int32 Weather);
    void Interpolate(CColourSet *pSet1, CColourSet *pSet2, float Mult1, float Mult2, bool bSkipSky);
};

class CTimeCycle
{
public:
    static uint8 m_nAmbientRed[TC_NUM_TIME_SAMPLES][TC_NUM_WEATHER_TYPES];
    static uint8 m_nAmbientGreen[TC_NUM_TIME_SAMPLES][TC_NUM_WEATHER_TYPES];
    static uint8 m_nAmbientBlue[TC_NUM_TIME_SAMPLES][TC_NUM_WEATHER_TYPES];
    static uint8 m_nAmbientRed_Obj[TC_NUM_TIME_SAMPLES][TC_NUM_WEATHER_TYPES];
    static uint8 m_nAmbientGreen_Obj[TC_NUM_TIME_SAMPLES][TC_NUM_WEATHER_TYPES];
    static uint8 m_nAmbientBlue_Obj[TC_NUM_TIME_SAMPLES][TC_NUM_WEATHER_TYPES];
    static uint8 m_nSkyTopRed[TC_NUM_TIME_SAMPLES][TC_NUM_WEATHER_TYPES];
    static uint8 m_nSkyTopGreen[TC_NUM_TIME_SAMPLES][TC_NUM_WEATHER_TYPES];
    static uint8 m_nSkyTopBlue[TC_NUM_TIME_SAMPLES][TC_NUM_WEATHER_TYPES];
    static uint8 m_nSkyBottomRed[TC_NUM_TIME_SAMPLES][TC_NUM_WEATHER_TYPES];
    static uint8 m_nSkyBottomGreen[TC_NUM_TIME_SAMPLES][TC_NUM_WEATHER_TYPES];
    static uint8 m_nSkyBottomBlue[TC_NUM_TIME_SAMPLES][TC_NUM_WEATHER_TYPES];
    static uint8 m_nSunCoreRed[TC_NUM_TIME_SAMPLES][TC_NUM_WEATHER_TYPES];
    static uint8 m_nSunCoreGreen[TC_NUM_TIME_SAMPLES][TC_NUM_WEATHER_TYPES];
    static uint8 m_nSunCoreBlue[TC_NUM_TIME_SAMPLES][TC_NUM_WEATHER_TYPES];
    static uint8 m_nSunCoronaRed[TC_NUM_TIME_SAMPLES][TC_NUM_WEATHER_TYPES];
    static uint8 m_nSunCoronaGreen[TC_NUM_TIME_SAMPLES][TC_NUM_WEATHER_TYPES];
    static uint8 m_nSunCoronaBlue[TC_NUM_TIME_SAMPLES][TC_NUM_WEATHER_TYPES];
    static Int8 m_fSunSize[TC_NUM_TIME_SAMPLES][TC_NUM_WEATHER_TYPES];
    static Int8 m_fSpriteSize[TC_NUM_TIME_SAMPLES][TC_NUM_WEATHER_TYPES];
    static Int8 m_fSpriteBrightness[TC_NUM_TIME_SAMPLES][TC_NUM_WEATHER_TYPES];
    static UInt8 m_nShadowStrength[TC_NUM_TIME_SAMPLES][TC_NUM_WEATHER_TYPES];
    static UInt8 m_nLightShadowStrength[TC_NUM_TIME_SAMPLES][TC_NUM_WEATHER_TYPES];
    static UInt8 m_nPoleShadowStrength[TC_NUM_TIME_SAMPLES][TC_NUM_WEATHER_TYPES];
    static Int16 m_fFarClip[TC_NUM_TIME_SAMPLES][TC_NUM_WEATHER_TYPES];
    static Int16 m_fFogStart[TC_NUM_TIME_SAMPLES][TC_NUM_WEATHER_TYPES];
    static UInt8 m_fLightsOnGroundBrightness[TC_NUM_TIME_SAMPLES][TC_NUM_WEATHER_TYPES];
    static uint8 m_nLowCloudsRed[TC_NUM_TIME_SAMPLES][TC_NUM_WEATHER_TYPES];
    static uint8 m_nLowCloudsGreen[TC_NUM_TIME_SAMPLES][TC_NUM_WEATHER_TYPES];
    static uint8 m_nLowCloudsBlue[TC_NUM_TIME_SAMPLES][TC_NUM_WEATHER_TYPES];
    static uint8 m_nFluffyCloudsBottomRed[TC_NUM_TIME_SAMPLES][TC_NUM_WEATHER_TYPES];
    static uint8 m_nFluffyCloudsBottomGreen[TC_NUM_TIME_SAMPLES][TC_NUM_WEATHER_TYPES];
    static uint8 m_nFluffyCloudsBottomBlue[TC_NUM_TIME_SAMPLES][TC_NUM_WEATHER_TYPES];
    static UInt8 m_fWaterRed[TC_NUM_TIME_SAMPLES][TC_NUM_WEATHER_TYPES];
    static UInt8 m_fWaterGreen[TC_NUM_TIME_SAMPLES][TC_NUM_WEATHER_TYPES];
    static UInt8 m_fWaterBlue[TC_NUM_TIME_SAMPLES][TC_NUM_WEATHER_TYPES];
    static UInt8 m_fWaterAlpha[TC_NUM_TIME_SAMPLES][TC_NUM_WEATHER_TYPES];
    static UInt8 m_fPostFx1Red[TC_NUM_TIME_SAMPLES][TC_NUM_WEATHER_TYPES];
    static UInt8 m_fPostFx1Green[TC_NUM_TIME_SAMPLES][TC_NUM_WEATHER_TYPES];
    static UInt8 m_fPostFx1Blue[TC_NUM_TIME_SAMPLES][TC_NUM_WEATHER_TYPES];
    static UInt8 m_fPostFx1Alpha[TC_NUM_TIME_SAMPLES][TC_NUM_WEATHER_TYPES];
    static UInt8 m_fPostFx2Red[TC_NUM_TIME_SAMPLES][TC_NUM_WEATHER_TYPES];
    static UInt8 m_fPostFx2Green[TC_NUM_TIME_SAMPLES][TC_NUM_WEATHER_TYPES];
    static UInt8 m_fPostFx2Blue[TC_NUM_TIME_SAMPLES][TC_NUM_WEATHER_TYPES];
    static UInt8 m_fPostFx2Alpha[TC_NUM_TIME_SAMPLES][TC_NUM_WEATHER_TYPES];
    static UInt8 m_fCloudAlpha[TC_NUM_TIME_SAMPLES][TC_NUM_WEATHER_TYPES];
    static UInt8 m_nHighLightMinIntensity[TC_NUM_TIME_SAMPLES][TC_NUM_WEATHER_TYPES];
    static UInt8 m_nWaterFogAlpha[TC_NUM_TIME_SAMPLES][TC_NUM_WEATHER_TYPES];
    static UInt8 m_nDirectionalMult[TC_NUM_TIME_SAMPLES][TC_NUM_WEATHER_TYPES];
    static RQVector m_vRedGrade[TC_NUM_TIME_SAMPLES][TC_NUM_WEATHER_TYPES];
    static RQVector m_vGreenGrade[TC_NUM_TIME_SAMPLES][TC_NUM_WEATHER_TYPES];
    static RQVector m_vBlueGrade[TC_NUM_TIME_SAMPLES][TC_NUM_WEATHER_TYPES];
    static CColourSet m_CurrentColours;
    static CTimeCycleBox m_aBoxes[TC_MAX_BOXES];
    static Int32 m_NumBoxes;
    static UInt32 m_CurrentStoredValue;
    static CVector m_VectorToSun[TC_NUM_STORED_VALUES];
    static float m_fShadowFrontX[TC_NUM_STORED_VALUES];
    static float m_fShadowFrontY[TC_NUM_STORED_VALUES];
    static float m_fShadowSideX[TC_NUM_STORED_VALUES];
    static float m_fShadowSideY[TC_NUM_STORED_VALUES];
    static float m_fShadowDisplacementX[TC_NUM_STORED_VALUES];
    static float m_fShadowDisplacementY[TC_NUM_STORED_VALUES];
    static Int32 m_FogReduction;
    static Int32 m_ExtraColour;
    static Int32 m_ExtraColourWeatherType;
    static bool32 m_bExtraColourOn;
    static float m_ExtraColourInter;
    static CRGBA m_BelowHorizonGrey;
    static float m_BrightnessAddedToAmbientRed;
    static float m_BrightnessAddedToAmbientGreen;
    static float m_BrightnessAddedToAmbientBlue;
    static CVector m_vecDirnLightToSun;
    static RQVector GetRedGrade() { return m_CurrentColours.m_vRedGrade; }
    static RQVector GetGreenGrade() { return m_CurrentColours.m_vGreenGrade; }
    static RQVector GetBlueGrade() { return m_CurrentColours.m_vBlueGrade; }
    static void Initialise(bool bPalFile);
    static void Update();
    static void CalcColoursForPoint(CVector Coors, CColourSet *pResult);
    static float FindFarClipForCoors(CVector Coors);
    static void Shutdown();
    static float GetAmbientRed();
    static float GetAmbientGreen();
    static float GetAmbientBlue();
    static float GetAmbientRed_Obj();
    static float GetAmbientGreen_Obj();
    static float GetAmbientBlue_Obj();
    static float GetDirectionalRed() { return m_CurrentColours.m_fDirectionalLightMultiplier * 255.0f / 256.0f; }
    static float GetDirectionalGreen() { return m_CurrentColours.m_fDirectionalLightMultiplier * 255.0f / 256.0f; }
    static float GetDirectionalBlue() { return m_CurrentColours.m_fDirectionalLightMultiplier * 255.0f / 256.0f; }
    static float GetAmbientRed_BeforeBrightness();
    static float GetAmbientGreen_BeforeBrightness();
    static float GetAmbientBlue_BeforeBrightness();
    static uint16 GetSkyTopRed() { return m_CurrentColours.m_nSkyTopRed; }
    static uint16 GetSkyTopGreen() { return m_CurrentColours.m_nSkyTopGreen; }
    static uint16 GetSkyTopBlue() { return m_CurrentColours.m_nSkyTopBlue; }
    static uint16 GetSkyBottomRed() { return m_CurrentColours.m_nSkyBottomRed; }
    static uint16 GetSkyBottomGreen() { return m_CurrentColours.m_nSkyBottomGreen; }
    static uint16 GetSkyBottomBlue() { return m_CurrentColours.m_nSkyBottomBlue; }
    static uint16 GetFogRed() { return m_CurrentColours.m_nSkyBottomRed; }
    static uint16 GetFogGreen() { return m_CurrentColours.m_nSkyBottomGreen; }
    static uint16 GetFogBlue() { return m_CurrentColours.m_nSkyBottomBlue; }
    static uint16 GetSunCoreRed() { return m_CurrentColours.m_nSunCoreRed; }
    static uint16 GetSunCoreGreen() { return m_CurrentColours.m_nSunCoreGreen; }
    static uint16 GetSunCoreBlue() { return m_CurrentColours.m_nSunCoreBlue; }
    static uint16 GetSunCoronaRed() { return m_CurrentColours.m_nSunCoronaRed; }
    static uint16 GetSunCoronaGreen() { return m_CurrentColours.m_nSunCoronaGreen; }
    static uint16 GetSunCoronaBlue() { return m_CurrentColours.m_nSunCoronaBlue; }
    static float GetSunSize() { return m_CurrentColours.m_fSunSize; }
    static float GetSpriteSize() { return m_CurrentColours.m_fSpriteSize / 10.0f; }
    static float GetSpriteBrightness() { return m_CurrentColours.m_fSpriteBrightness / 10.0f; }
    static Int16 GetShadowStrength() { return m_CurrentColours.m_nShadowStrength; }
    static Int16 GetLightShadowStrength() { return m_CurrentColours.m_nLightShadowStrength; }
    static Int16 GetPoleShadowStrength() { return m_CurrentColours.m_nPoleShadowStrength; }
    static float GetFarClip() { return m_CurrentColours.m_fFarClip; }
    static float GetFogStart() { return m_CurrentColours.m_fFogStart; }
    static float GetLightsOnGroundBrightness() { return m_CurrentColours.m_fLightsOnGroundBrightness / 10.0f; }
    static uint16 GetLowCloudsRed() { return m_CurrentColours.m_nLowCloudsRed; }
    static uint16 GetLowCloudsGreen() { return m_CurrentColours.m_nLowCloudsGreen; }
    static uint16 GetLowCloudsBlue() { return m_CurrentColours.m_nLowCloudsBlue; }
    static uint16 GetFluffyCloudsBottomRed() { return m_CurrentColours.m_nFluffyCloudsBottomRed; }
    static uint16 GetFluffyCloudsBottomGreen() { return m_CurrentColours.m_nFluffyCloudsBottomGreen; }
    static uint16 GetFluffyCloudsBottomBlue() { return m_CurrentColours.m_nFluffyCloudsBottomBlue; }
    static float GetWaterRed() { return m_CurrentColours.m_fWaterRed; }
    static float GetWaterGreen() { return m_CurrentColours.m_fWaterGreen; }
    static float GetWaterBlue() { return m_CurrentColours.m_fWaterBlue; }
    static float GetWaterAlpha() { return m_CurrentColours.m_fWaterAlpha; }
    static float GetPostFx1Red() { return m_CurrentColours.m_fPostFx1Red; }
    static float GetPostFx1Green() { return m_CurrentColours.m_fPostFx1Green; }
    static float GetPostFx1Blue() { return m_CurrentColours.m_fPostFx1Blue; }
    static float GetPostFx1Alpha() { return m_CurrentColours.m_fPostFx1Alpha; }
    static float GetPostFx2Red() { return m_CurrentColours.m_fPostFx2Red; }
    static float GetPostFx2Green() { return m_CurrentColours.m_fPostFx2Green; }
    static float GetPostFx2Blue() { return m_CurrentColours.m_fPostFx2Blue; }
    static float GetPostFx2Alpha() { return m_CurrentColours.m_fPostFx2Alpha; }
    static float GetCloudAlpha() { return m_CurrentColours.m_fCloudAlpha; }
    static int32 GetHighLightMinIntensity() { return m_CurrentColours.m_nHighLightMinIntensity; }
    // the body is from CWeather::Update's inlined copy (TimeCycle.h:373)
    static uint16 GetWaterFogIntensityPercent() { return m_CurrentColours.m_nWaterFogAlpha; }
    static float GetLODMultiplier() { return m_CurrentColours.m_fLODMultiplier; }
    static UInt8 GetBelowHorizonGreyRed() { return m_BelowHorizonGrey.red; }
    static UInt8 GetBelowHorizonGreyGreen() { return m_BelowHorizonGrey.green; }
    static UInt8 GetBelowHorizonGreyBlue() { return m_BelowHorizonGrey.blue; }
    static void SetFogRed(uint16 Fog) { m_CurrentColours.m_nSkyBottomRed = Fog; }
    static void SetFogGreen(uint16 Fog) { m_CurrentColours.m_nSkyBottomGreen = Fog; }
    static void SetFogBlue(uint16 Fog) { m_CurrentColours.m_nSkyBottomBlue = Fog; }
    static void StartExtraColour(Int32 ExtraColour, bool bFade);
    static void StopExtraColour(bool bFade);
    static void AddOne(CBox &bBox, Int16 farClip, Int32 index, float percentage, float range, float LODMult);
    static void FindTimeCycleBox(CVector vec, CTimeCycleBox **ppCurrentTCB, float *pBoxStrength, bool bLOD,
                                 bool bFarClip, CTimeCycleBox *pAlreadyFoundBox);
    static void InitForRestart();
    static void SetConstantParametersForPostFX();
};
