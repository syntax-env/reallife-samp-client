#include "lights.h"
#include "../Core/Game.h"
#include "../Core/TimeCycle.h"
#include "../Core/Timer.h"
#include "../Maths/Maths.h"
#include "../Maths/Vector.h"
#include "../Renderer/Coronas.h"
#include "../Renderer/PostEffects.h"
#include "../Renderer/weather.h"
#include "../../RWMBR/SDK/src/baframe.h"
#include "../../RWMBR/SDK/src/plcore/bamatrix.h"

// names ours, not the original's (unconfirmed)
// What the frame's directional light and the peds', cars' and objects' ambient light are scaled by
#define LIGHTS_FRAME_BRIGHTNESS_MULT 1.5f
// The day's directional colour: the sky top colour moved by these fractions towards these values (red, then green
// and blue)
#define LIGHTS_DAY_TARGET_RED 0.33f
#define LIGHTS_DAY_TARGET_GREEN_BLUE 0.23f
#define LIGHTS_DAY_BLEND_RED 0.65f
#define LIGHTS_DAY_BLEND_GREEN_BLUE 0.75f
// The timer bit the flashing colours follow: on for 256 ms, off for the next 256
#define LIGHTS_FLASH_PERIOD_BIT 256
// What the flashing colours use while dim: SetFlashyColours' multiplier, SetFlashyColours_Mild's bright ambient and
// its multiplier
#define LIGHTS_FLASH_DIM_MULT 0.75f
#define LIGHTS_FLASH_MILD_AMBIENT 0.65f
#define LIGHTS_FLASH_MILD_DIM_MULT 0.9f
// SetBrightMarkerColours' ambient light
#define LIGHTS_BRIGHT_MARKER_AMBIENT 0.6f
// The least ambient light anywhere but the main map
#define LIGHTS_INTERIOR_MIN_AMBIENT 0.2f

RwBool Lighting;
RpLight *pAmbient;
RpLight *pDirect;
RpLight *pExtraDirectionals[3];
int32 NumExtraDirLightsInWorld;
RwRGBAReal AmbientLightColourForFrame;
RwRGBAReal AmbientLightColourForFrame_PedsCarsAndObjects;
RwRGBAReal DirectionalLightColourForFrame;
RwRGBAReal DirectionalLightColourFromDay;
RwRGBAReal FullLight = {1.0f, 1.0f, 1.0f, 1.0f};

static RwRGBAReal AmbientLightColour;
static RwRGBAReal DirectionalLightColour;

void SetLightsWithTimeOfDayColour(RpWorld *world)
{
    RwMatrix Matrix;
    CVector OtherVec1, OtherVec2;

    pDirect->isMainLight = TRUE;

    if (pAmbient)
    {
        AmbientLightColourForFrame.red = CMaths::MultNorm(CTimeCycle::GetAmbientRed(), CCoronas::LightsMult);
        AmbientLightColourForFrame.green = CMaths::MultNorm(CTimeCycle::GetAmbientGreen(), CCoronas::LightsMult);
        AmbientLightColourForFrame.blue = CMaths::MultNorm(CTimeCycle::GetAmbientBlue(), CCoronas::LightsMult);

        AmbientLightColourForFrame_PedsCarsAndObjects.red =
            CMaths::MultNorm(CTimeCycle::GetAmbientRed_Obj(), CCoronas::LightsMult) * LIGHTS_FRAME_BRIGHTNESS_MULT;
        AmbientLightColourForFrame_PedsCarsAndObjects.green =
            CMaths::MultNorm(CTimeCycle::GetAmbientGreen_Obj(), CCoronas::LightsMult) * LIGHTS_FRAME_BRIGHTNESS_MULT;
        AmbientLightColourForFrame_PedsCarsAndObjects.blue =
            CMaths::MultNorm(CTimeCycle::GetAmbientBlue_Obj(), CCoronas::LightsMult) * LIGHTS_FRAME_BRIGHTNESS_MULT;

        if (CWeather::LightningFlash)
        {
            // chained: arm64 stores blue, green, red (green and blue merged into one store at offset 4); the original's
            // lines 108-110 (and 111-113) are each `=` of one assignment over three lines (columns 36, 38, 37)
            AmbientLightColourForFrame.red = AmbientLightColourForFrame.green = AmbientLightColourForFrame.blue = 1.0f;
            AmbientLightColourForFrame_PedsCarsAndObjects.red = AmbientLightColourForFrame_PedsCarsAndObjects.green =
                AmbientLightColourForFrame_PedsCarsAndObjects.blue = 1.0f;
        }

        RpLightSetColor(pAmbient, &AmbientLightColourForFrame);
    }

    if (pDirect)
    {
        // MultNorm's operands: the timecycle value first (the LightsMult load at column 98, the `* 1.5f` at 120)
        DirectionalLightColourForFrame.red =
            CMaths::MultNorm(CTimeCycle::GetDirectionalRed(), CCoronas::LightsMult) * LIGHTS_FRAME_BRIGHTNESS_MULT;
        DirectionalLightColourForFrame.green =
            CMaths::MultNorm(CTimeCycle::GetDirectionalGreen(), CCoronas::LightsMult) * LIGHTS_FRAME_BRIGHTNESS_MULT;
        DirectionalLightColourForFrame.blue =
            CMaths::MultNorm(CTimeCycle::GetDirectionalBlue(), CCoronas::LightsMult) * LIGHTS_FRAME_BRIGHTNESS_MULT;

        DirectionalLightColourFromDay.red =
            CTimeCycle::GetSkyTopRed() / 255.0f +
            (LIGHTS_DAY_TARGET_RED - CTimeCycle::GetSkyTopRed() / 255.0f) * LIGHTS_DAY_BLEND_RED;
        DirectionalLightColourFromDay.green =
            CTimeCycle::GetSkyTopGreen() / 255.0f +
            (LIGHTS_DAY_TARGET_GREEN_BLUE - CTimeCycle::GetSkyTopGreen() / 255.0f) * LIGHTS_DAY_BLEND_GREEN_BLUE;
        DirectionalLightColourFromDay.blue =
            CTimeCycle::GetSkyTopBlue() / 255.0f +
            (LIGHTS_DAY_TARGET_GREEN_BLUE - CTimeCycle::GetSkyTopBlue() / 255.0f) * LIGHTS_DAY_BLEND_GREEN_BLUE;

        RpLightSetColor(pDirect, &DirectionalLightColourForFrame);

        CVector vecToSun = CTimeCycle::m_vecDirnLightToSun;

        OtherVec1 = CVector(0.0f, 0.0f, 1.0f);
        OtherVec2 = CrossProduct(OtherVec1, vecToSun);
        OtherVec2.Normalise();
        OtherVec1 = CrossProduct(OtherVec2, vecToSun);

        RwMatrixGetAt(&Matrix)->x = -vecToSun.x;
        RwMatrixGetAt(&Matrix)->y = -vecToSun.y;
        RwMatrixGetAt(&Matrix)->z = -vecToSun.z;
        RwMatrixGetRight(&Matrix)->x = OtherVec1.x;
        RwMatrixGetRight(&Matrix)->y = OtherVec1.y;
        RwMatrixGetRight(&Matrix)->z = OtherVec1.z;
        RwMatrixGetUp(&Matrix)->x = OtherVec2.x;
        RwMatrixGetUp(&Matrix)->y = OtherVec2.y;
        RwMatrixGetUp(&Matrix)->z = OtherVec2.z;
        RwFrameTransform(RpLightGetFrame(pDirect), &Matrix, rwCOMBINEREPLACE);
    }
}

void LightsEnable(RwBool enable)
{
}

RpWorld *LightsDestroy(RpWorld *world)
{
    Int16 ExtraDirNum;

    if (world)
    {
        if (pAmbient)
        {
            RpWorldRemoveLight(world, pAmbient);
            RpLightDestroy(pAmbient);
            pAmbient = NULL;
        }

        if (pDirect)
        {
            RpWorldRemoveLight(world, pDirect);
            RwFrameDestroy(RpLightGetFrame(pDirect));
            RpLightDestroy(pDirect);
            pDirect = NULL;
        }

        for (ExtraDirNum = 0; ExtraDirNum < 3; ExtraDirNum++)
        {
            if (pExtraDirectionals[ExtraDirNum])
            {
                RpWorldRemoveLight(world, pExtraDirectionals[ExtraDirNum]);
                RwFrameDestroy(RpLightGetFrame(pExtraDirectionals[ExtraDirNum]));
                RpLightDestroy(pExtraDirectionals[ExtraDirNum]);
                pExtraDirectionals[ExtraDirNum] = NULL;
            }
        }
    }

    return world;
}

void WorldReplaceNormalLightsWithScorched(RpWorld *world, float Darkness)
{
    RwRGBAReal color;

    color.red = Darkness;
    color.green = Darkness;
    color.blue = Darkness;
    RpLightSetColor(pAmbient, &color);
    RpLightSetFlags(pDirect, 0);
}

void WorldReplaceScorchedLightsWithNormal(RpWorld *world)
{
    RpLightSetColor(pAmbient, &AmbientLightColourForFrame);
    RpLightSetFlags(pDirect, rpLIGHTLIGHTATOMICS);
}

float LightStrengths[3];

void AddAnExtraDirectionalLight(RpWorld *world, float DirX, float DirY, float DirZ, float R, float G, float B)
{
    RwRGBAReal color;
    CVector OtherVec1, OtherVec2;
    RwFrame *pFrame;
    RwMatrix *pMatrix;
    float OurStrength, LowestStrength;
    Int32 SlotToBeAdded = -1;
    Int32 C;
    Int32 NumExtraDirectionalsWeCanHave;

    OurStrength = CMaths::Max(CMaths::Max(R, G), B);

    NumExtraDirectionalsWeCanHave = 2;
    if (CGame::currArea != AREA_MAIN_MAP)
        NumExtraDirectionalsWeCanHave = 3;

    SlotToBeAdded = NumExtraDirLightsInWorld;

    if (NumExtraDirLightsInWorld >= NumExtraDirectionalsWeCanHave)
    {
        SlotToBeAdded = -1;
        LowestStrength = OurStrength;

        for (C = 0; C < NumExtraDirectionalsWeCanHave; C++)
        {
            if (LightStrengths[C] < LowestStrength)
            {
                LowestStrength = LightStrengths[C];
                SlotToBeAdded = C;
            }
        }
    }

    if (SlotToBeAdded >= 0)
    {
        color.red = R;
        color.green = G;
        color.blue = B;
        RpLightSetColor(pExtraDirectionals[SlotToBeAdded], &color);

        pFrame = RpLightGetFrame(pExtraDirectionals[SlotToBeAdded]);
        pMatrix = RwFrameGetMatrix(pFrame);

        RwMatrixGetAt(pMatrix)->x = -DirX;
        RwMatrixGetAt(pMatrix)->y = -DirY;
        RwMatrixGetAt(pMatrix)->z = -DirZ;

        RwMatrixUpdate(pMatrix);
        RwFrameUpdateObjects(pFrame);

        RpLightSetFlags(pExtraDirectionals[SlotToBeAdded], rpLIGHTLIGHTATOMICS);

        LightStrengths[SlotToBeAdded] = OurStrength;

        NumExtraDirLightsInWorld = MIN(NumExtraDirLightsInWorld + 1, NumExtraDirectionalsWeCanHave);
    }
}

void RemoveExtraDirectionalLights(RpWorld *world)
{
    Int32 C;

    for (C = 0; C < 3; C++)
        RpLightSetFlags(pExtraDirectionals[C], 0);

    NumExtraDirLightsInWorld = 0;
}

void SetAmbientAndDirectionalColours(float Mult)
{
    AmbientLightColour.red = CMaths::MultNorm(AmbientLightColourForFrame.red, Mult);
    AmbientLightColour.green = CMaths::MultNorm(AmbientLightColourForFrame.green, Mult);
    AmbientLightColour.blue = CMaths::MultNorm(AmbientLightColourForFrame.blue, Mult);
    DirectionalLightColour.red = CMaths::MultNorm(DirectionalLightColourForFrame.red, Mult);
    DirectionalLightColour.green = CMaths::MultNorm(DirectionalLightColourForFrame.green, Mult);
    DirectionalLightColour.blue = CMaths::MultNorm(DirectionalLightColourForFrame.blue, Mult);

    RpLightSetColor(pAmbient, &AmbientLightColour);
    RpLightSetColor(pDirect, &DirectionalLightColour);
}

// flashes: bright for 256 ms, normal for the next 256
void SetFlashyColours(float Mult)
{
    if (CTimer::GetTimeInMilliseconds() & LIGHTS_FLASH_PERIOD_BIT)
    {
        AmbientLightColour.red = 1.0f;
        AmbientLightColour.green = 1.0f;
        AmbientLightColour.blue = 1.0f;
        DirectionalLightColour.red = DirectionalLightColourForFrame.red;
        DirectionalLightColour.green = DirectionalLightColourForFrame.green;
        DirectionalLightColour.blue = DirectionalLightColourForFrame.blue;

        RpLightSetColor(pAmbient, &AmbientLightColour);
        RpLightSetColor(pDirect, &DirectionalLightColour);
    }
    else
    {
        SetAmbientAndDirectionalColours(Mult * LIGHTS_FLASH_DIM_MULT);
    }
}

void SetFlashyColours_Mild(float Mult)
{
    if (CTimer::GetTimeInMilliseconds() & LIGHTS_FLASH_PERIOD_BIT)
    {
        AmbientLightColour.red = LIGHTS_FLASH_MILD_AMBIENT;
        AmbientLightColour.green = LIGHTS_FLASH_MILD_AMBIENT;
        AmbientLightColour.blue = LIGHTS_FLASH_MILD_AMBIENT;
        DirectionalLightColour.red = DirectionalLightColourForFrame.red;
        DirectionalLightColour.green = DirectionalLightColourForFrame.green;
        DirectionalLightColour.blue = DirectionalLightColourForFrame.blue;

        RpLightSetColor(pAmbient, &AmbientLightColour);
        RpLightSetColor(pDirect, &DirectionalLightColour);
    }
    else
    {
        SetAmbientAndDirectionalColours(Mult * LIGHTS_FLASH_MILD_DIM_MULT);
    }
}

void SetBrightMarkerColours(float Mult)
{
    AmbientLightColour.red = LIGHTS_BRIGHT_MARKER_AMBIENT;
    AmbientLightColour.green = LIGHTS_BRIGHT_MARKER_AMBIENT;
    AmbientLightColour.blue = LIGHTS_BRIGHT_MARKER_AMBIENT;

    DirectionalLightColour.red = 1.0f;
    DirectionalLightColour.green = 1.0f;
    DirectionalLightColour.blue = 1.0f;

    RpLightSetColor(pAmbient, &AmbientLightColour);
    RpLightSetColor(pDirect, &DirectionalLightColour);
}

void ReSetAmbientAndDirectionalColours()
{
    RpLightSetColor(pAmbient, &AmbientLightColourForFrame);
    RpLightSetColor(pDirect, &DirectionalLightColourForFrame);
}

void DeActivateDirectional()
{
    RpLightSetFlags(pDirect, 0);
}

void ActivateDirectional()
{
    RpLightSetFlags(pDirect, rpLIGHTLIGHTATOMICS);
}

UInt8 IndicateR[7] = {0, 255, 0, 0, 255, 255, 0};
UInt8 IndicateG[7] = {0, 0, 255, 0, 255, 0, 255};
UInt8 IndicateB[7] = {0, 0, 0, 255, 0, 255, 255};

void SetAmbientColoursToIndicateRoadGroup(Int32 Number)
{
    AmbientLightColour.red = IndicateR[Number % 7] / 255.0f;
    AmbientLightColour.green = IndicateG[Number % 7] / 255.0f;
    AmbientLightColour.blue = IndicateB[Number % 7] / 255.0f;

    RpLightSetColor(pAmbient, &AmbientLightColour);
}

void SetFullAmbient()
{
    RpLightSetColor(pAmbient, &FullLight);
}

void SetAmbientColours()
{
    RpLightSetColor(pAmbient, &AmbientLightColourForFrame);
}

void SetAmbientColours(RwRGBAReal *pRgba)
{
    RpLightSetColor(pAmbient, pRgba);
}

void SetDirectionalColours(RwRGBAReal *pRgba)
{
    RpLightSetColor(pDirect, pRgba);
}

void SetLightColoursForPedsCarsAndObjects(float Mult)
{
    AmbientLightColour.red = CMaths::MultNorm(AmbientLightColourForFrame_PedsCarsAndObjects.red, Mult);
    AmbientLightColour.green = CMaths::MultNorm(AmbientLightColourForFrame_PedsCarsAndObjects.green, Mult);
    AmbientLightColour.blue = CMaths::MultNorm(AmbientLightColourForFrame_PedsCarsAndObjects.blue, Mult);

    DirectionalLightColour.red = CMaths::MultNorm(DirectionalLightColourForFrame.red, Mult);
    DirectionalLightColour.green = CMaths::MultNorm(DirectionalLightColourForFrame.green, Mult);
    DirectionalLightColour.blue = CMaths::MultNorm(DirectionalLightColourForFrame.blue, Mult);

    AmbientLightColour.red = CTimeCycle::m_BrightnessAddedToAmbientRed + AmbientLightColour.red;
    AmbientLightColour.green = CTimeCycle::m_BrightnessAddedToAmbientGreen + AmbientLightColour.green;
    AmbientLightColour.blue = CTimeCycle::m_BrightnessAddedToAmbientBlue + AmbientLightColour.blue;

    if (CGame::currArea != AREA_MAIN_MAP)
    {
        AmbientLightColour.red = MAX(AmbientLightColour.red, LIGHTS_INTERIOR_MIN_AMBIENT);
        AmbientLightColour.green = MAX(AmbientLightColour.green, LIGHTS_INTERIOR_MIN_AMBIENT);
        AmbientLightColour.blue = MAX(AmbientLightColour.blue, LIGHTS_INTERIOR_MIN_AMBIENT);
    }

    RpLightSetColor(pAmbient, &AmbientLightColour);
    RpLightSetColor(pDirect, &DirectionalLightColour);
}

void SetLightsForInfraredVisionHeatObjects()
{
    RpLightSetColor(pAmbient, &CPostEffects::m_fInfraredVisionHeatObjectCol);
    RpLightSetColor(pDirect, &CPostEffects::m_fInfraredVisionHeatObjectCol);
}

static RwRGBAReal originalAmbientColour;
static RwRGBAReal originalDirectionalColour;

void StoreAndSetLightsForInfraredVisionHeatObjects()
{
    originalAmbientColour = AmbientLightColour;
    originalDirectionalColour = DirectionalLightColour;

    SetLightsForInfraredVisionHeatObjects();
}

void RestoreLightsForInfraredVisionHeatObjects()
{
    RpLightSetColor(pAmbient, &originalAmbientColour);
    RpLightSetColor(pDirect, &originalDirectionalColour);
}

void SetLightsForInfraredVisionDefaultObjects()
{
    RwRGBAReal InfraredVisionFXColorDefault = {0.0f, 0.0f, 1.0f, 1.0f};

    RpLightSetColor(pAmbient, &InfraredVisionFXColorDefault);
    RpLightSetColor(pDirect, &InfraredVisionFXColorDefault);
}

void SetLightsForNightVision()
{
    RwRGBAReal NightVisionFXColor = {0.0f, 1.0f, 0.0f, 1.0f};

    RpLightSetColor(pAmbient, &NightVisionFXColor);
    RpLightSetColor(pDirect, &NightVisionFXColor);
}
