// Matches. DWARF only: the inlined RegisterCorona (CoronaType overload) in ProcessLightsForEntity and DoSunAndMoon
// lacks the original's `UsesTrails = const 0` entry, and SizeMult's location list has an extra const 2.0 range.

#include "Coronas.h"
#include "2DEffect.h"
#include "Draw.h"
#include "Sprite.h"
#include "pointlights.h"
#include "specialfx.h"
#ifdef SAMP_BUILD
#include "../FrontEnd/MobileSettings.h"
#endif
#include "weather.h"
#include "../Collision/ColPoint.h"
#include "../Control/bridge.h"
#include "../Control/gamelogic.h"
#include "../Core/Camera.h"
#include "../Core/Clock.h"
#include "../Core/Entity.h"
#include "../Core/Game.h"
#include "../Core/General.h"
#include "../Core/TimeCycle.h"
#include "../Core/Timer.h"
#include "../Core/World.h"
#include "../Core/dma.h"
#include "../Maths/Maths.h"
#include "../ModelInfo/BaseModelInfo.h"
#include "../ModelInfo/ModelInfo.h"
#include "../Objects/Object.h"
#include "../RwStuff/TxdStore.h"
#include "../RwStuff/setup.h"
#include "../Vehicles/Bike.h"
#include "../Vehicles/Vehicle.h"
#include "../../RWMBR/SDK/src/bacamera.h"
#include "../../RWMBR/SDK/src/pipe/p2/baim3d.h"
#include "../Core/ModelIds.h"

// defined in Pad.cpp
void LittleTest();

RwTexture *gpCoronaTexture[NUM_CORONA_TEXTURES];

float CCoronas::LightsMult = 1.0f;
float CCoronas::ScreenMult = 1.0f;
float CCoronas::SunScreenX;
float CCoronas::SunScreenY;
bool CCoronas::SunBlockedByClouds;
Int32 CCoronas::bChangeBrightnessImmediately;
UInt32 CCoronas::MoonSize = 3;
Int32 CCoronas::NumCoronas;
CRegisteredCorona CCoronas::aCoronas[MAX_NUM_CORONAS];

CFlareDefinition SunFlareDef[27] = {
    {4.0f, 8.0f, 36, 30, 24, 200, 4},    {3.0f, 11.2f, 24, 18, 15, 200, 4},        {2.0f, 8.0f, 24, 12, 12, 200, 4},
    {1.5f, 9.6f, 54, 54, 48, 200, 4},    {1.25f, 8.0f, 24, 24, 18, 200, 4},        {0.8f, 22.4f, 36, 30, 24, 200, 4},
    {0.6f, 6.4f, 24, 15, 12, 200, 4},    {0.25f, 16.0f, 36, 30, 30, 200, 4},       {0.1f, 9.6f, 18, 18, 18, 200, 4},
    {0.05f, 22.4f, 36, 30, 24, 200, 4},  {-0.03f, 4.8f, 18, 18, 18, 200, 4},       {-0.1f, 9.6f, 42, 42, 42, 200, 4},
    {-0.3f, 8.0f, 18, 6, 6, 200, 4},     {-0.4f, 96.0f, 18, 12, 9, 200, 4},        {-0.55f, 6.4f, 18, 18, 12, 200, 4},
    {-0.75f, 22.4f, 42, 24, 18, 200, 4}, {-0.9f, 8.32f, 21, 12, 18, 200, 4},       {-1.0f, 17.6f, 42, 13, 18, 200, 4},
    {-1.2f, 5.6f, 21, 12, 12, 200, 4},   {-1.35f, 14.400001f, 42, 42, 24, 200, 4}, {-1.7f, 86.88f, 21, 15, 15, 200, 4},
    {-2.0f, 8.0f, 48, 30, 30, 200, 4},   {-2.5f, 7.2000003f, 21, 15, 12, 200, 4},  {-3.0f, 22.4f, 42, 30, 24, 200, 4},
    {-6.0f, 38.4f, 42, 42, 30, 200, 4},  {-9.0f, 22.4f, 42, 30, 36, 200, 4},       {0.0f, 0.0f, 255, 255, 255, 255, 0},
};
CFlareDefinition HeadLightsFlareDef[27] = {
    {4.0f, 5.0f, 60, 60, 60, 200, 4},    {3.0f, 7.0f, 40, 40, 40, 200, 4},    {2.0f, 5.0f, 40, 40, 40, 200, 4},
    {1.5f, 6.0f, 90, 90, 90, 200, 4},    {1.25f, 5.0f, 40, 40, 40, 200, 4},   {0.8f, 14.0f, 60, 60, 60, 200, 4},
    {0.6f, 4.0f, 40, 40, 40, 200, 4},    {0.25f, 1e+01f, 60, 60, 60, 200, 4}, {0.1f, 6.0f, 30, 30, 30, 200, 4},
    {0.05f, 14.0f, 50, 50, 50, 200, 4},  {-0.03f, 3.0f, 30, 30, 30, 200, 4},  {-0.1f, 6.0f, 60, 60, 60, 200, 4},
    {-0.3f, 5.0f, 30, 30, 30, 200, 4},   {-0.4f, 6e+01f, 30, 30, 30, 200, 4}, {-0.55f, 4.0f, 40, 40, 40, 200, 4},
    {-0.75f, 14.0f, 50, 50, 50, 200, 4}, {-0.9f, 5.2f, 35, 35, 35, 200, 4},   {-1.0f, 11.0f, 55, 55, 55, 200, 4},
    {-1.2f, 3.5f, 35, 35, 35, 200, 4},   {-1.35f, 9.0f, 50, 50, 50, 200, 4},  {-1.7f, 54.3f, 35, 35, 35, 200, 4},
    {-2.0f, 5.0f, 50, 50, 50, 200, 4},   {-2.5f, 4.5f, 35, 35, 35, 200, 4},   {-3.0f, 14.0f, 50, 50, 50, 200, 4},
    {-6.0f, 24.0f, 70, 70, 70, 200, 4},  {-9.0f, 14.0f, 70, 50, 70, 200, 4},  {0.0f, 0.0f, 255, 255, 255, 255, 0},
};
static char aCoronaSpriteNames[NUM_CORONA_TEXTURES][26] = {
    "coronastar", "coronastar", "coronamoon", "coronareflect", "coronaheadlightline", "", "", "", "", "coronaringb",
};
static char aCoronaSpriteNamesm[NUM_CORONA_TEXTURES][26] = {
    "", "", "", "coronareflectm", "", "", "", "", "", "",
};

void CRegisteredCorona::Update()
{
    if (!RegisteredThisFrame)
        Intensity = 0;

    if (bIsAttachedToEntity && !pEntityAttachedTo)
    {
        Identifier = 0;
        CCoronas::NumCoronas--;
        return;
    }

    if (LOSCheck && ((CCoronas::SunBlockedByClouds && Identifier == CCoronas::SPECIALCORONA_SUNCORONA) ||
                     CWorld::GetIsLineOfSightClear(Coordinates, CVector(TheCamera.GetPosition()), true, false, false,
                                                   false, false, false, false) != true))
    {
        FadedIntensity = MAX(0.0f, FadedIntensity - CTimer::GetTimeStep() * FadeSpeed);
    }
    else if (OffScreen || (OnlyFromBelow && TheCamera.GetPosition().z > Coordinates.z))
    {
        FadedIntensity = MAX(0.0f, FadedIntensity - CTimer::GetTimeStep() * FadeSpeed);
    }
    else
    {
        if (Intensity > FadedIntensity)
        {
            FadedIntensity = MIN((float)Intensity, FadedIntensity + CTimer::GetTimeStep() * FadeSpeed);
            if (CCoronas::bChangeBrightnessImmediately)
                FadedIntensity = Intensity;
        }
        else if (Intensity < FadedIntensity)
        {
            FadedIntensity = MAX((float)Intensity, FadedIntensity - CTimer::GetTimeStep() * FadeSpeed);
            if (CCoronas::bChangeBrightnessImmediately)
                FadedIntensity = Intensity;
        }

        if (Identifier == CCoronas::SPECIALCORONA_SUNCORONA)
            CCoronas::ScreenMult = MAX(CCoronas::ScreenMult - CTimer::GetTimeStep() * 0.06f, 0.6f);
    }

    if (FadedIntensity == 0 && !JustCreated)
    {
        Identifier = 0;
        CCoronas::NumCoronas--;
    }

    JustCreated = false;
    RegisteredThisFrame = false;
}

void CCoronas::Update()
{
    Int32 Index;
    static Int32 LastCamLook = 0;
    Int32 CamLook;

    ScreenMult = MIN(ScreenMult + CTimer::GetTimeStep() * 0.03f, 1.0f);

    CamLook = 0;
    if (TheCamera.Cams[TheCamera.ActiveCam].LookingLeft)
        CamLook |= 1;
    if (TheCamera.Cams[TheCamera.ActiveCam].LookingRight)
        CamLook |= 2;
    if (TheCamera.Cams[TheCamera.ActiveCam].LookingBehind)
        CamLook |= 4;
    if (TheCamera.GetLookDirection() == LOOKING_BEHIND)
        CamLook |= 8;

    if (CamLook == LastCamLook)
        bChangeBrightnessImmediately = MAX(bChangeBrightnessImmediately - 1, 0);
    else
        bChangeBrightnessImmediately = 3;

    LastCamLook = CamLook;

    for (Index = 0; Index < MAX_NUM_CORONAS; Index++)
    {
        if (aCoronas[Index].Identifier)
            aCoronas[Index].Update();
    }
}

void CCoronas::Render()
{
    Int16 Index, Intensity16;
    RwV3d ShinyDudeScreen;
    float ScaleX, ScaleY;
    RwReal RecipZ;
    float Intensity;
    RwRaster *frameBuffer;
    Int32 ScreenWidth, ScreenHeight;
    Int32 HalfScreenWidth, HalfScreenHeight;
    bool bCurrentZTest;

    frameBuffer = RwCameraGetRaster(Scene.camera);
    ScreenWidth = RwRasterGetWidth(frameBuffer);
    ScreenHeight = RwRasterGetHeight(frameBuffer);
    HalfScreenWidth = ScreenWidth / 2;
    HalfScreenHeight = ScreenHeight / 2;

    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDONE);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDONE);
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
    bCurrentZTest = true;

    for (Index = 0; Index < MAX_NUM_CORONAS; Index++)
    {
        if (aCoronas[Index].Identifier && (aCoronas[Index].FadedIntensity || aCoronas[Index].Intensity))
        {
            CVector coronaCoords;
            if (aCoronas[Index].pEntityAttachedTo)
            {
                if (aCoronas[Index].pEntityAttachedTo->GetIsTypeVehicle() &&
                    ((CVehicle *)aCoronas[Index].pEntityAttachedTo)->GetVehicleType() == VEHICLE_TYPE_BIKE)
                {
                    coronaCoords =
                        ((CBike *)aCoronas[Index].pEntityAttachedTo)->m_LeanMatrix * aCoronas[Index].Coordinates;
                }
                else
                {
                    coronaCoords = aCoronas[Index].pEntityAttachedTo->GetMatrix() * aCoronas[Index].Coordinates;
                }
            }
            else
            {
                coronaCoords = aCoronas[Index].Coordinates;
            }

            if (CSprite::CalcScreenCoors(coronaCoords, &ShinyDudeScreen, &ScaleX, &ScaleY, true, true))
            {
                aCoronas[Index].OffScreen = false;

                if (ShinyDudeScreen.x < 0.0f || ShinyDudeScreen.y < 0.0f || ShinyDudeScreen.x > ScreenWidth ||
                    ShinyDudeScreen.y > ScreenHeight)
                {
                    aCoronas[Index].OffScreen = true;
                }

                if (aCoronas[Index].FadedIntensity)
                {
                    if (ShinyDudeScreen.z < aCoronas[Index].Range)
                    {
                        RecipZ = 1.0f / ShinyDudeScreen.z;

                        if (ShinyDudeScreen.z < aCoronas[Index].Range * 0.5f)
                        {
                            Intensity = 1.0f;
                        }
                        else
                        {
                            Intensity = 1.0f - (ShinyDudeScreen.z - aCoronas[Index].Range * 0.5f) /
                                                   (aCoronas[Index].Range * 0.5f);
                        }

                        Intensity16 = Intensity * aCoronas[Index].FadedIntensity;

                        if (aCoronas[Index].LOSCheck)
                        {
                            if (bCurrentZTest)
                            {
                                RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)FALSE);
                                bCurrentZTest = false;
                            }
                        }
                        else
                        {
                            if (!bCurrentZTest)
                            {
                                RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
                                bCurrentZTest = true;
                            }
                        }

                        if (aCoronas[Index].pTex)
                        {
                            float FogEffect = CWeather::Foggyness * MIN(ShinyDudeScreen.z, 40.0f) / 40.0f + 1.0f;

                            if (aCoronas[Index].Identifier == SPECIALCORONA_SUNCORE)
                                ShinyDudeScreen.z = RwCameraGetFarClipPlane(Scene.camera) * 0.95f;

                            RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
                            RwRenderStateSet(rwRENDERSTATETEXTURERASTER, RwTextureGetRaster(aCoronas[Index].pTex));

                            CVector Coordinates = coronaCoords;
                            CVector PullBack = Coordinates - TheCamera.GetPosition();
                            PullBack.Normalise();
                            Coordinates -= PullBack * aCoronas[Index].PullTowardsCam;

                            const bool8 bUseClipper = true;

                            if (CSprite::CalcScreenCoors(Coordinates, &ShinyDudeScreen, &ScaleX, &ScaleY, true, true))
                            {
                                CSprite::RenderOneXLUSprite_Rotate_Aspect(
                                    ShinyDudeScreen.x, ShinyDudeScreen.y, ShinyDudeScreen.z,
                                    aCoronas[Index].Size * ScaleX, aCoronas[Index].Size * ScaleY * FogEffect,
                                    aCoronas[Index].Red / FogEffect, aCoronas[Index].Green / FogEffect,
                                    aCoronas[Index].Blue / FogEffect, Intensity16, RecipZ * 20.0f, 0.0f, 255);
                            }
                        }

                        if (aCoronas[Index].FlareType)
                        {
                            CFlareDefinition *pFlareDef;

                            switch (aCoronas[Index].FlareType)
                            {
                            case FLARETYPE_SUN:
                                pFlareDef = SunFlareDef;
                                break;
                            case FLARETYPE_HEADLIGHTS:
                                pFlareDef = HeadLightsFlareDef;
                                break;
                            default:
                                pFlareDef = NULL;
                                break;
                            }

                            RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)FALSE);
                            float Mult = aCoronas[Index].FadedIntensity * CGeneral::GetRandomNumberInRange(0.7f, 1.0f) /
                                         65536.0f;
                            RwRenderStateSet(rwRENDERSTATETEXTURERASTER,
                                             RwTextureGetRaster(gpCoronaTexture[CORONATYPE_SHINYSTAR]));

                            while (pFlareDef->Sprite)
                            {
                                RwRGBA TempCol;
                                TempCol.red = aCoronas[Index].Red * pFlareDef->RedMult * Mult;
                                TempCol.green = aCoronas[Index].Green * pFlareDef->GreenMult * Mult;
                                TempCol.blue = aCoronas[Index].Blue * pFlareDef->BlueMult * Mult;
                                TempCol.alpha = 255;

                                CColPoint colPoint;
                                CEntity *pHitEntity;

                                if (!CWorld::ProcessLineOfSight(coronaCoords, TheCamera.GetPosition(), colPoint,
                                                                pHitEntity, false, true, true, false, false, false,
                                                                false, true))
                                {
                                    CSprite::RenderBufferedOneXLUSprite2D(
                                        pFlareDef->Position * (ShinyDudeScreen.x - HalfScreenWidth) + HalfScreenWidth,
                                        pFlareDef->Position * (ShinyDudeScreen.y - HalfScreenHeight) + HalfScreenHeight,
                                        pFlareDef->Size * 4.0f, pFlareDef->Size * 4.0f, TempCol, 255, 255);
                                }

                                pFlareDef++;
                            }

                            RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);

                            if (aCoronas[Index].FlareType == FLARETYPE_HEADLIGHTS &&
                                CWeather::HeadLightsSpectrum != 0.0f && CGame::currArea == AREA_MAIN_MAP)
                            {
                                pFlareDef = HeadLightsFlareDef;
                                while (pFlareDef->Sprite)
                                {
                                    RwRGBA TempCol;
                                    TempCol.red = CWeather::HeadLightsSpectrum *
                                                  (aCoronas[Index].Red * pFlareDef->RedMult) / 256.0f;
                                    TempCol.green = 0;
                                    TempCol.blue = 0;
                                    TempCol.alpha = 255;

                                    CSprite::RenderBufferedOneXLUSprite2D(
                                        (pFlareDef->Position + 0.05f) * (ShinyDudeScreen.x - HalfScreenWidth) +
                                            HalfScreenWidth,
                                        (pFlareDef->Position + 0.05f) * (ShinyDudeScreen.y - HalfScreenHeight) +
                                            HalfScreenHeight,
                                        pFlareDef->Size, pFlareDef->Size, TempCol,
                                        (pFlareDef->IntensityMult * Intensity16) >> 8, 255);

                                    TempCol.red = 0;
                                    TempCol.green = 0;
                                    TempCol.blue = CWeather::HeadLightsSpectrum *
                                                   (aCoronas[Index].Blue * pFlareDef->BlueMult) / 256.0f;
                                    TempCol.alpha = 255;

                                    CSprite::RenderBufferedOneXLUSprite2D(
                                        (pFlareDef->Position - 0.05f) * (ShinyDudeScreen.x - HalfScreenWidth) +
                                            HalfScreenWidth,
                                        (pFlareDef->Position - 0.05f) * (ShinyDudeScreen.y - HalfScreenHeight) +
                                            HalfScreenHeight,
                                        pFlareDef->Size, pFlareDef->Size, TempCol,
                                        (pFlareDef->IntensityMult * Intensity16) >> 8, 255);

                                    pFlareDef++;
                                }
                            }
                        }
                    }
                }
            }
            else
            {
                aCoronas[Index].OffScreen = true;
            }
        }
    }

    CSprite::FlushSpriteBuffer();
}

void CCoronas::RenderReflections()
{
    Int16 ReflBrightness;
    RwV3d ShinyDudeScreenR;
    float ScaleRX, ScaleRY;
    float HeightAboveRoad, Intensity;
    CColPoint TestColPoint;
    CEntity *TestEntity;
    float RangeDist;

#ifdef SAMP_BUILD
    bool ultraWet = (MobileSettings::Get(MS_Visuals) == 3);
    float wetFactor = ultraWet ? MAX(CWeather::WetRoads, 0.85f) : CWeather::WetRoads;
    if (wetFactor <= 0.0f)
#else
    if (CWeather::WetRoads <= 0.0f)
#endif
    {
        for (int32 Index = 0; Index < MAX_NUM_CORONAS; Index++)
        {
            aCoronas[Index].bHasValidHeightAboveGround = false;
        }
        return;
    }

    CSprite::InitSpriteBuffer();

    RwRenderStateSet(rwRENDERSTATEFOGENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDONE);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDONE);
    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, RwTextureGetRaster(gpCoronaTexture[CORONATYPE_REFLECTION]));

    for (int32 Index = 0; Index < MAX_NUM_CORONAS; Index++)
    {
        if (aCoronas[Index].Identifier && (aCoronas[Index].FadedIntensity || aCoronas[Index].Intensity))
        {
            if (aCoronas[Index].ReflectionType)
            {
                CVector Coordinates;
                if (aCoronas[Index].pEntityAttachedTo)
                {
                    Coordinates = aCoronas[Index].pEntityAttachedTo->GetMatrix() * aCoronas[Index].Coordinates;
                }
                else
                {
                    Coordinates = aCoronas[Index].Coordinates;
                }

                if (aCoronas[Index].bHasValidHeightAboveGround)
                {
                    if (((CTimer::m_FrameCounter + Index) & 15) == 0)
                    {
                        if (CWorld::ProcessVerticalLine(Coordinates, -1000.0f, TestColPoint, TestEntity, true, false,
                                                        false, false, true, false, NULL))
                        {
                            aCoronas[Index].HeightAboveGround = Coordinates.z - TestColPoint.GetPosition().z;
                        }
                    }
                }
                else
                {
                    if (CWorld::ProcessVerticalLine(Coordinates, -1000.0f, TestColPoint, TestEntity, true, false, false,
                                                    false, true, false, NULL))
                    {
                        aCoronas[Index].HeightAboveGround = Coordinates.z - TestColPoint.GetPosition().z;
                        aCoronas[Index].bHasValidHeightAboveGround = true;
                    }
                }

                if (aCoronas[Index].bHasValidHeightAboveGround)
                {
                    HeightAboveRoad = aCoronas[Index].HeightAboveGround;

                    if (HeightAboveRoad < 20.0f)
                    {
                        if (TheCamera.GetPosition().z >= Coordinates.z - HeightAboveRoad)
                        {
                            CVector TempVec = Coordinates;
                            TempVec.z -= 2.0f * HeightAboveRoad;

                            if (CSprite::CalcScreenCoors(TempVec, &ShinyDudeScreenR, &ScaleRX, &ScaleRY, true, true) ==
                                true)
                            {
                                RangeDist = MIN(aCoronas[Index].Range * 0.75f, 55.0f);
                                if (ShinyDudeScreenR.z < RangeDist)
                                {
                                    if (ShinyDudeScreenR.z < RangeDist * 0.5f)
                                    {
                                        Intensity = 1.0f;
                                    }
                                    else
                                    {
                                        Intensity = 1.0f - (ShinyDudeScreenR.z - RangeDist * 0.5f) / (RangeDist * 0.5f);
                                        Intensity = MIN(Intensity, 1.0f);
                                        Intensity = MAX(Intensity, 0.0f);
                                    }

#ifdef SAMP_BUILD
                                    Intensity *= wetFactor;

                                    ReflBrightness =
                                        Intensity * (ultraWet ? 250.0f : 230.0f) * (20.0f - HeightAboveRoad) / 20.0f;

                                    CSprite::RenderBufferedOneXLUSprite(
                                        ShinyDudeScreenR.x, ShinyDudeScreenR.y, RwIm2DGetNearScreenZ(),
                                        aCoronas[Index].Size * ScaleRX * 0.75f,
                                        aCoronas[Index].Size * (ultraWet ? 2.35f : 2.0f) * ScaleRY,
                                        (aCoronas[Index].Red * ReflBrightness) >> 8,
                                        (aCoronas[Index].Green * ReflBrightness) >> 8,
                                        (aCoronas[Index].Blue * ReflBrightness) >> 8, 128,
                                        1.0f / RwCameraGetNearClipPlane(Scene.camera), 255);
#else
                                    Intensity *= CWeather::WetRoads;

                                    ReflBrightness = Intensity * 230.0f * (20.0f - HeightAboveRoad) / 20.0f;

                                    CSprite::RenderBufferedOneXLUSprite(
                                        ShinyDudeScreenR.x, ShinyDudeScreenR.y, RwIm2DGetNearScreenZ(),
                                        aCoronas[Index].Size * ScaleRX * 0.75f, aCoronas[Index].Size * 2.0f * ScaleRY,
                                        (aCoronas[Index].Red * ReflBrightness) >> 8,
                                        (aCoronas[Index].Green * ReflBrightness) >> 8,
                                        (aCoronas[Index].Blue * ReflBrightness) >> 8, 128,
                                        1.0f / RwCameraGetNearClipPlane(Scene.camera), 255);
#endif
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    CSprite::FlushSpriteBuffer();

    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
}

void CCoronas::RenderOutGeometryBufferForReflections()
{
    if (TempBufferIndicesStored)
    {
        LittleTest();

        if (RwIm3DTransform(TempVertexBuffer.m_3d, TempBufferVerticesStored, NULL, rwIM3D_VERTEXUV))
        {
            RwIm3DRenderIndexedPrimitive(rwPRIMTYPETRILIST, TempBufferRenderIndexList, TempBufferIndicesStored);
            RwIm3DEnd();
        }

        TempBufferVerticesStored = 0;
        TempBufferIndicesStored = 0;
    }
}

float FadeVectorLocation(CVector Location, float Range)
{
    float Dist = (TheCamera.GetPosition() - Location).Magnitude2D();

    if (Dist >= Range + 100.0f)
        return 1.0f;

    if (Dist <= Range)
        return 0.0f;

    return (Dist - Range) / 100.0f;
}

void CCoronas::RenderSunReflection()
{
    if (CTimeCycle::m_VectorToSun[CTimeCycle::m_CurrentStoredValue].z > -0.05f)
    {
        CVector CamFront, CamRight;
        float Distance, SideDistance;
        UInt8 Red, Green, Blue;
        float Strength = (0.3f - ABS(CTimeCycle::m_VectorToSun[CTimeCycle::m_CurrentStoredValue].z - 0.25f)) * 3.333f;
        Int32 Segment;

        Strength *= 1.0f - CWeather::CloudCoverage;
        Strength *= 1.0f - CWeather::Foggyness;
        Strength *= 1.0f - CWeather::Wind;

        if (Strength > 0.0f)
        {
            Strength *= FadeVectorLocation(CVector(611.0f, 875.0f, 0.0f), 250.0f);
            Strength *= FadeVectorLocation(CVector(-929.0f, 2364.0f, 0.0f), 250.0f);
            Strength *= FadeVectorLocation(CVector(-1034.0f, 2640.0f, 0.0f), 250.0f);
            Strength *= FadeVectorLocation(CVector(2372.0f, -1854.0f, 0.0f), 350.0f);
            Strength *= FadeVectorLocation(CVector(-1633.0f, 106.0f, 0.0f), 250.0f);

            Strength *= 0.25f;
            Red = Strength * (CTimeCycle::GetSunCoronaRed() + CTimeCycle::GetSunCoreRed());
            Green = Strength * (CTimeCycle::GetSunCoronaGreen() + CTimeCycle::GetSunCoreGreen());
            Blue = Strength * (CTimeCycle::GetSunCoronaBlue() + CTimeCycle::GetSunCoreBlue());

            int average = (Red + Green + Blue) / 3;
            Red = (Red + average) / 2;
            Green = (Red + average) / 2;
            Blue = (Red + average) / 2;

            CVector SunOffset = CTimeCycle::m_VectorToSun[CTimeCycle::m_CurrentStoredValue];
            SunOffset *= 40.0f;
            SunOffset += TheCamera.GetPosition();
            SunOffset.z = CWeather::Wind * 0.5f + 0.1f;

            CamFront = CTimeCycle::m_VectorToSun[CTimeCycle::m_CurrentStoredValue];
            CamFront.z = 0.0f;
            CamFront.Normalise();

            // The first quad goes through the counters too, as the loop's do (these stores' columns are the loop's, less
            // one tab). The two zeros leave nothing, but they keep the `+= 4` below's value unknown until GVN, so on
            // arm64 IndVars widens the loop's counter fully. Their lines and order aren't known: no rows, same bytes.
            TempBufferVerticesStored = 0;
            TempBufferIndicesStored = 0;

            TempBufferRenderIndexList[TempBufferIndicesStored + 0] = TempBufferVerticesStored + 2;
            TempBufferRenderIndexList[TempBufferIndicesStored + 1] = TempBufferVerticesStored + 1;
            TempBufferRenderIndexList[TempBufferIndicesStored + 2] = TempBufferVerticesStored + 0;
            TempBufferRenderIndexList[TempBufferIndicesStored + 3] = TempBufferVerticesStored + 2;
            TempBufferRenderIndexList[TempBufferIndicesStored + 4] = TempBufferVerticesStored + 3;
            TempBufferRenderIndexList[TempBufferIndicesStored + 5] = TempBufferVerticesStored + 1;

            RwIm3DVertexSetRGBA(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 0], Red, Green, Blue, 255);
            RwIm3DVertexSetPos(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 0], SunOffset.x + 30.0f * CamFront.y,
                               SunOffset.y - 30.0f * CamFront.x, SunOffset.z);
            RwIm3DVertexSetRGBA(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 1], Red, Green, Blue, 255);
            RwIm3DVertexSetPos(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 1], SunOffset.x - 30.0f * CamFront.y,
                               SunOffset.y + 30.0f * CamFront.x, SunOffset.z);
            RwIm3DVertexSetRGBA(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 2], Red, Green, Blue, 255);
            RwIm3DVertexSetPos(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 2],
                               SunOffset.x + 60.0f * CamFront.x + 30.0f * CamFront.y,
                               SunOffset.y + 60.0f * CamFront.y - 30.0f * CamFront.x, SunOffset.z);
            RwIm3DVertexSetRGBA(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 3], Red, Green, Blue, 255);
            RwIm3DVertexSetPos(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 3],
                               SunOffset.x + 60.0f * CamFront.x - 30.0f * CamFront.y,
                               SunOffset.y + 60.0f * CamFront.y + 30.0f * CamFront.x, SunOffset.z);

            RwIm3DVertexSetU(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 0], 0.0f);
            RwIm3DVertexSetV(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 0], 1.0f);
            RwIm3DVertexSetU(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 1], 1.0f);
            RwIm3DVertexSetV(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 1], 1.0f);
            RwIm3DVertexSetU(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 2], 0.0f);
            RwIm3DVertexSetV(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 2], 0.5f);
            RwIm3DVertexSetU(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 3], 1.0f);
            RwIm3DVertexSetV(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 3], 0.5f);

            TempBufferIndicesStored += 6;
            TempBufferVerticesStored += 4;

            for (Segment = 0; Segment < 20; Segment++)
            {
                Distance = 60 + Segment * 72;
                // The original's first operand is 11 characters long (the add is at column 32, the expression starts at
                // 20): a macro for 30, maybe. 970 * Segment, the constant first: with Segment * 970, Segment's use list
                // has the two multiplies in the other order, LSR expands its IVs in that order and the 970 and 900
                // increments are scheduled the other way round.
                SideDistance = 30 + 970 * Segment / 20;
                SideDistance +=
                    10.0f * CMaths::Sin(((CTimer::GetTimeInMilliseconds() + Segment * 900) & 2047) * (TWOPI / 2048.0f));

                TempBufferRenderIndexList[TempBufferIndicesStored + 0] = TempBufferVerticesStored + 0;
                TempBufferRenderIndexList[TempBufferIndicesStored + 1] = TempBufferVerticesStored - 1;
                TempBufferRenderIndexList[TempBufferIndicesStored + 2] = TempBufferVerticesStored - 2;
                TempBufferRenderIndexList[TempBufferIndicesStored + 3] = TempBufferVerticesStored + 0;
                TempBufferRenderIndexList[TempBufferIndicesStored + 4] = TempBufferVerticesStored + 1;
                TempBufferRenderIndexList[TempBufferIndicesStored + 5] = TempBufferVerticesStored - 1;

                RwIm3DVertexSetRGBA(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 0], Red, Green, Blue, 255);
                RwIm3DVertexSetPos(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 0],
                                   SunOffset.x + Distance * CamFront.x + SideDistance * CamFront.y,
                                   SunOffset.y + Distance * CamFront.y - SideDistance * CamFront.x, SunOffset.z);
                RwIm3DVertexSetRGBA(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 1], Red, Green, Blue, 255);
                RwIm3DVertexSetPos(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 1],
                                   SunOffset.x + Distance * CamFront.x - SideDistance * CamFront.y,
                                   SunOffset.y + Distance * CamFront.y + SideDistance * CamFront.x, SunOffset.z);

                RwIm3DVertexSetU(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 0], 0.0f);
                RwIm3DVertexSetV(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 0], 0.5f);
                RwIm3DVertexSetU(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 1], 1.0f);
                RwIm3DVertexSetV(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 1], 0.5f);
                TempBufferIndicesStored += 6;
                TempBufferVerticesStored += 2;
            }

            RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)FALSE);
            RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
            RwRenderStateSet(rwRENDERSTATEFOGENABLE, (void *)FALSE);
            RwRenderStateSet(rwRENDERSTATEFOGTYPE, (void *)rwFOGTYPELINEAR);
            RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDONE);
            RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDONE);
            RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);
            RwRenderStateSet(rwRENDERSTATETEXTURERASTER, RwTextureGetRaster(gpCoronaTexture[CORONATYPE_HEADLIGHTLINE]));

            if (RwIm3DTransform(TempVertexBuffer.m_3d, TempBufferVerticesStored, NULL, rwIM3D_VERTEXUV))
            {
                RwIm3DRenderIndexedPrimitive(rwPRIMTYPETRILIST, TempBufferRenderIndexList, TempBufferIndicesStored);
                RwIm3DEnd();
            }

            RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)TRUE);
            RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
            RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
            RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
            RwRenderStateSet(rwRENDERSTATEFOGENABLE, (void *)FALSE);
            RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)FALSE);

            TempBufferIndicesStored = 0;
            TempBufferVerticesStored = 0;
        }
    }
}

void CCoronas::Init()
{
    UInt16 CoronaNum, C;

    CTxdStore::PushCurrentTxd();
    CTxdStore::SetCurrentTxd(CTxdStore::FindTxdSlot("particle"), NULL);

    for (CoronaNum = 0; CoronaNum < NUM_CORONA_TEXTURES; CoronaNum++)
    {
        if (gpCoronaTexture[CoronaNum] == NULL)
        {
            if (aCoronaSpriteNames[CoronaNum][0])
                gpCoronaTexture[CoronaNum] =
                    RwTextureRead(aCoronaSpriteNames[CoronaNum], aCoronaSpriteNamesm[CoronaNum]);
        }
    }

    CTxdStore::PopCurrentTxd();

    for (C = 0; C < MAX_NUM_CORONAS; C++)
        aCoronas[C].Identifier = 0;

    NumCoronas = 0;
}

void CCoronas::Shutdown()
{
    for (int32 i = 0; i < NUM_CORONA_TEXTURES; i++)
    {
        if (gpCoronaTexture[i])
        {
            RwTextureDestroy(gpCoronaTexture[i]);
            gpCoronaTexture[i] = NULL;
        }
    }
}

void CCoronas::RegisterCorona(u_native ID, CEntity *pAttachedToEntity, UInt8 R, UInt8 G, UInt8 B, UInt8 Intensity,
                              const CVector &Coors, float Size, float Range, UInt8 CoronaType, UInt8 FlareType,
                              UInt8 ReflType, UInt8 LOSCheck, UInt8 UsesTrails, float fNormalAngle, bool bNeonFade,
                              float ArgPullTowardsCam, bool bFullBrightAtStart, float FadeSpeed, bool bOnlyFromBelow,
                              bool bWhiteCore)
{
    RegisterCorona(ID, pAttachedToEntity, R, G, B, Intensity, Coors, Size, Range, gpCoronaTexture[CoronaType],
                   FlareType, ReflType, LOSCheck, TRAIL_OFF, fNormalAngle, bNeonFade, ArgPullTowardsCam,
                   bFullBrightAtStart, FadeSpeed, bOnlyFromBelow, bWhiteCore);
}

void CCoronas::RegisterCorona(u_native ID, CEntity *pAttachedToEntity, UInt8 R, UInt8 G, UInt8 B, UInt8 Intensity,
                              const CVector &Coors, float Size, float Range, RwTexture *pCoronaTex, UInt8 FlareType,
                              UInt8 ReflType, UInt8 LOSCheck, UInt8 UsesTrails, float fNormalAngle, bool bNeonFade,
                              float ArgPullTowardsCam, bool bFullBrightAtStart, float FadeSpeed, bool bOnlyFromBelow,
                              bool bWhiteCore)
{
    UInt16 Index;
    CVector coronaPos;

    if (pAttachedToEntity)
        coronaPos = pAttachedToEntity->GetMatrix() * Coors;
    else
        coronaPos = Coors;

    if ((TheCamera.GetPosition().x - coronaPos.x) * (TheCamera.GetPosition().x - coronaPos.x) +
            (TheCamera.GetPosition().y - coronaPos.y) * (TheCamera.GetPosition().y - coronaPos.y) >
        Range * Range)
        return;

    if (bNeonFade == true)
    {
        float Dist = (TheCamera.GetPosition() - coronaPos).Magnitude();

        if (Dist < 35.0f)
            return;

        if (Dist < 50.0f)
            Intensity = (Dist - 35.0f) / 15.0f * Intensity;
    }

    Index = 0;
    while (Index < MAX_NUM_CORONAS && aCoronas[Index].Identifier != ID)
        Index++;

    if (Index == MAX_NUM_CORONAS)
    {
        if (Intensity == 0)
            return;

        Index = 0;
        while (Index < MAX_NUM_CORONAS && aCoronas[Index].Identifier)
            Index++;

        if (Index == MAX_NUM_CORONAS)
            return;

        if (bFullBrightAtStart)
            aCoronas[Index].FadedIntensity = 255;
        else
            aCoronas[Index].FadedIntensity = 0;
        aCoronas[Index].OffScreen = true;
        aCoronas[Index].JustCreated = true;
        aCoronas[Index].bHasValidHeightAboveGround = false;
        aCoronas[Index].Identifier = ID;
        NumCoronas++;
    }
    else if (aCoronas[Index].FadedIntensity == 0 && Intensity == 0)
    {
        aCoronas[Index].Identifier = 0;
        NumCoronas--;
        return;
    }

    aCoronas[Index].Red = R;
    aCoronas[Index].Green = G;
    aCoronas[Index].Blue = B;
    aCoronas[Index].Intensity = Intensity;
    aCoronas[Index].Coordinates = Coors;
    aCoronas[Index].Size = Size;
    aCoronas[Index].NormalAngle = fNormalAngle;
    aCoronas[Index].RegisteredThisFrame = true;
    aCoronas[Index].Range = Range;
    aCoronas[Index].pTex = pCoronaTex;
    aCoronas[Index].FlareType = FlareType;
    aCoronas[Index].ReflectionType = ReflType;
    aCoronas[Index].LOSCheck = LOSCheck;
    aCoronas[Index].NeonFade = bNeonFade;
    aCoronas[Index].PullTowardsCam = ArgPullTowardsCam;
    aCoronas[Index].FadeSpeed = FadeSpeed;
    aCoronas[Index].OnlyFromBelow = bOnlyFromBelow;
    aCoronas[Index].WhiteCore = bWhiteCore;

    if (pAttachedToEntity)
    {
        aCoronas[Index].bIsAttachedToEntity = true;
        aCoronas[Index].pEntityAttachedTo = pAttachedToEntity;
        REGREF(pAttachedToEntity, &aCoronas[Index].pEntityAttachedTo);
    }
    else
    {
        aCoronas[Index].bIsAttachedToEntity = false;
        aCoronas[Index].pEntityAttachedTo = NULL;
    }
}

void CCoronas::UpdateCoronaCoors(UInt32 ID, const CVector &Coors, float Range, float fNormalAngle)
{
    UInt16 Index;

    if ((TheCamera.GetPosition().x - Coors.x) * (TheCamera.GetPosition().x - Coors.x) +
            (TheCamera.GetPosition().y - Coors.y) * (TheCamera.GetPosition().y - Coors.y) >
        Range * Range)
        return;

    Index = 0;
    while (Index < MAX_NUM_CORONAS && aCoronas[Index].Identifier != ID)
        Index++;

    if (Index != MAX_NUM_CORONAS)
    {
        aCoronas[Index].Coordinates = Coors;
        aCoronas[Index].NormalAngle = fNormalAngle;
    }
}

void CCoronas::DoSunAndMoon()
{
    float ScaleX, ScaleY;
    RwV3d DudeOnScreen;

    CVector SunOffset = CTimeCycle::m_VectorToSun[CTimeCycle::m_CurrentStoredValue];
    SunOffset *= CDraw::GetFarClipZ() * 0.95f;
    SunOffset += TheCamera.GetPosition();

    if (CGame::CanSeeOutSideFromCurrArea() == true)
    {
        if (CTimeCycle::m_VectorToSun[CTimeCycle::m_CurrentStoredValue].z > -0.1f)
        {
            RegisterCorona(SPECIALCORONA_SUNCORE, NULL, CTimeCycle::GetSunCoreRed(), CTimeCycle::GetSunCoreGreen(),
                           CTimeCycle::GetSunCoreBlue(), 255, SunOffset, CTimeCycle::GetSunSize() / 10.0f * 27.335f,
                           999999.88f, CORONATYPE_SHINYSTAR, FLARETYPE_NONE, CORREFL_NONE, LOSCHECK_OFF, TRAIL_OFF,
                           0.0f, false, 1.5f, false, 15.0f, false, false);

            if (CTimeCycle::m_VectorToSun[CTimeCycle::m_CurrentStoredValue].z > 0.0f && !CGame::currArea)
            {
                RegisterCorona(SPECIALCORONA_SUNCORONA, NULL, CTimeCycle::GetSunCoronaRed(),
                               CTimeCycle::GetSunCoronaGreen(), CTimeCycle::GetSunCoronaBlue(), 255, SunOffset,
                               CTimeCycle::GetSunSize() / 10.0f * 60.0f, 999999.88f, CORONATYPE_SHINYSTAR,
                               FLARETYPE_SUN, CORREFL_NONE, LOSCHECK_ON, TRAIL_OFF, 0.0f, false, 1.5f, false, 15.0f,
                               false, false);
            }
        }

        if (CSprite::CalcScreenCoors(SunOffset, &DudeOnScreen, &ScaleX, &ScaleY, true, true) == true)
        {
            SunScreenX = DudeOnScreen.x;
            SunScreenY = DudeOnScreen.y;
        }
        else
        {
            SunScreenX = SunScreenY = 1000000.0f;
        }
    }
}

// defined here (2258 in the DWARF): after the sprite-name statics in .data
UInt16 RandomWindowVals[64] = {
    2984,  38394, 49320, 292,   10295, 29434, 40292, 65304, 55555, 30249, 59303, 10234, 13405, 24949, 52045, 49624,
    22984, 34394, 320,   10292, 20295, 39434, 20292, 63304, 46555, 20249, 9303,  50234, 28405, 14949, 59045, 62624,
    12984, 34394, 55320, 12292, 14295, 39434, 30292, 55304, 15555, 60249, 51303, 19234, 19405, 44949, 52045, 59624,
    42984, 64394, 50320, 30292, 295,   19434, 54292, 43304, 56555, 60249, 39303, 10234, 39405, 19949, 19045, 32624,
};

float GetDayNightBalance()
{
    float fBDN = 0.0f;
    const float minutes = CClock::GetMinutesSinceMidnight();

    if (minutes < 360.0f)
    {
        fBDN = 1.0f;
    }
    else if (minutes < 420.0f)
    {
        fBDN = (420.0f - minutes) / 60.0f;
    }
    else if (minutes < 1200.0f)
    {
        fBDN = 0.0f;
    }
    else if (minutes < 1260.0f)
    {
        fBDN = (1260.0f - minutes) / -60.0f + 1.0f;
    }
    else
    {
        fBDN = 1.0f;
    }

    return fBDN;
}

void CEntity::ProcessLightsForEntity()
{
    Int32 C;
    bool ApplyLight;
    bool ApplyOnVersion;
    bool ApplyOffVersion;
    bool UpdateCoors;
    UInt32 WindowIndex = 0;
    float TimeFade = GetDayNightBalance();
    float LightFade;

    if (m_nFlags.bRenderDamaged || !m_nFlags.bIsVisible)
        return;

    if (!GetIsTypeVehicle() && m_pMat && m_pMat->GetUp().z < 0.96f)
        return;
    if (GetIsTypeVehicle() && ((CVehicle *)this)->m_nPhysicalFlags.bRenderScorched)
        return;

    CBaseModelInfo *pBaseModel;

    pBaseModel = CModelInfo::GetModelInfo(GetModelIndex());

    for (C = 0; C < pBaseModel->GetNum2dEffects(); C++)
    {
        CVector Pos;
        C2dEffect *pEffect = pBaseModel->Get2dEffect(C);
        // initialised here, not in the light case: the original's const 1.0 location starts at the m_type switch
        float ColourMult = 1.0f;

        static UInt16 RandomSeedRandomiser[8] = {0, 27034, 43861, 52326, 64495, 38437, 21930, 39117};

        UInt16 LocalRandomSeed = RandomSeed;
        LocalRandomSeed ^= RandomSeedRandomiser[C & 7];

        switch (pEffect->m_type)
        {
        case ET_LIGHT:

            TransformIntoWorldSpace(Pos, pEffect->m_posn);

            ApplyOnVersion = false;
            ApplyOffVersion = false;
            ApplyLight = false;
            UpdateCoors = false;
            LightFade = 1.0f;

            if ((pEffect->attr.l.m_flags & 0x20) != 0 && (pEffect->attr.l.m_flags & 0x40) != 0)
            {
                ApplyLight = true;
            }
            else if ((pEffect->attr.l.m_flags & 0x20) != 0 && TimeFade < 1.0f)
            {
                ApplyLight = true;
                LightFade = 1.0f - TimeFade;
            }
            // no `!= 0`: the bool conversion carries the condition's first column (2385:14); its `&&` is 7 columns later
            // than this spelling gives (unconfirmed what's longer)
            else if ((pEffect->attr.l.m_flags & 0x40) && TimeFade > 0.0f)
            {
                ApplyLight = true;
                LightFade = TimeFade;
            }

            if (pEffect->attr.l.m_flashiness == FL_RANDOM_OVERRIDE_IF_WET)
            {
                if (CWeather::WetRoads > 0.5f)
                {
                    ApplyLight = true;
                }
            }

            if (ApplyLight)
            {
                switch (pEffect->attr.l.m_flashiness)
                {
                case FL_CONSTANT:
                    ApplyOnVersion = true;
                    break;
                case FL_RANDOM:
                case FL_RANDOM_OVERRIDE_IF_WET:
                    if ((CTimer::GetTimeInMilliseconds() ^ LocalRandomSeed) & 0x60)
                    {
                        ApplyOnVersion = true;
                    }
                    else
                    {
                        ApplyOffVersion = true;
                    }

                    if ((CTimer::GetTimeInMilliseconds() >> 11 ^ LocalRandomSeed) & 3)
                        ApplyOnVersion = true;
                    break;
                case FL_ONCE_SECOND:
                    if ((CTimer::GetTimeInMilliseconds() + C * 128) & 512)
                    {
                        ApplyOnVersion = true;
                    }
                    else
                    {
                        UpdateCoors = true;
                    }
                    break;
                case FL_TWICE_SECOND:
                    if ((CTimer::GetTimeInMilliseconds() + C * 256) & 1024)
                    {
                        ApplyOnVersion = true;
                    }
                    else
                    {
                        UpdateCoors = true;
                    }
                    break;
                case FL_FIVE_SECOND:
                    if ((CTimer::GetTimeInMilliseconds() + C * 512) & 2048)
                    {
                        ApplyOnVersion = true;
                    }
                    else
                    {
                        UpdateCoors = true;
                    }
                    break;
                case FL_RANDOM_FLASHINESS:
                    if ((LocalRandomSeed & 0xff) <= 16)
                    {
                        if ((CTimer::GetTimeInMilliseconds() ^ (LocalRandomSeed << 3)) & 0x60)
                        {
                            ApplyOnVersion = true;
                        }
                        else
                        {
                            ApplyOffVersion = true;
                        }

                        if ((CTimer::GetTimeInMilliseconds() >> 11 ^ LocalRandomSeed) & 3)
                            ApplyOnVersion = true;
                    }
                    else
                    {
                        ApplyOnVersion = true;
                    }
                    break;
                // no code, but the original lists it here: SimplifyCFG drops it (it goes where the default does) and
                // moves the last case (FL_CYCLE_3) into its slot, so the cycle block comes before the bridge's in
                // ISel's block order, which orders the literal pool
                case FL_OFF:
                    break;
                case FL_RED_LIGHTS_FOR_BRIDGE:
                    if (GetIsTypeObject())
                    {
                        CObject *pObj = (CObject *)this;
                        if (pObj->m_nObjectFlags.bTrainNearby)
                        {
                            // two tests (the call on 2491, the eor/and on the second test's condition column at
                            // 2496, then 2502 for `C >= 4`): the toggle keeps the merge's bool phi from being
                            // narrowed, so the original normalises it (`cmp r0, #0; movne r0, #1`) before the `and`
                            if ((CTimer::GetTimeInMilliseconds() >> 10) & 1)
                            {
                                ApplyOnVersion = true;
                            }

                            if (C & 1)
                            {
                                ApplyOnVersion = !ApplyOnVersion;
                            }
                        }
                    }
                    if (C >= 4)
                        ApplyOnVersion = false;
                    break;
                case FL_ALARM:
                    if (CBridge::ShouldLightsBeFlashing() == true)
                    {
                        if ((CTimer::GetTimeInMilliseconds() & 511) < 60)
                        {
                            ApplyOnVersion = true;
                        }
                    }
                    break;
                case FL_ON_WHEN_RAINING:
                    if (CWeather::Rain > 0.0001f)
                    {
                        ColourMult = CWeather::Rain;
                        ApplyOnVersion = true;
                    }
                    break;
                case FL_CYCLE_1:
                case FL_CYCLE_2:
                case FL_CYCLE_3:
                    // two statements: the call is inlined at the declaration's line and TimeInCycle's location list
                    // starts with the time alone (r2)
                    Int32 TimeInCycle = CTimer::GetTimeInMilliseconds();
                    TimeInCycle += (pEffect->attr.l.m_flashiness - FL_CYCLE_1) * 3333;
                    TimeInCycle += GetPosition().x * 20.0f;
                    TimeInCycle += GetPosition().y * 10.0f;
                    TimeInCycle = TimeInCycle % 10000;
                    Int32 Zone = TimeInCycle * 9 / 10000;
                    float ValueWithinZone = (TimeInCycle - Zone * 1111) / 1111.0f;
                    ApplyOnVersion = true;
                    switch (Zone)
                    {
                    case 0:
                        ColourMult = ValueWithinZone;
                        break;
                    case 1:
                    case 2:
                        ColourMult = 1.0f;
                        break;
                    case 3:
                        ColourMult = 1.0f - ValueWithinZone;
                        break;
                    default:
                        ApplyOnVersion = false;
                        break;
                    }
                    break;
                }
            }

            if (CGameLogic::LaRiotsActiveHere() && ApplyOnVersion && !GetIsTypeVehicle())
            {
                switch (LocalRandomSeed & 3)
                {
                case 0:
                    ApplyOnVersion = false;
                    ApplyOffVersion = true;
                    break;
                case 1:
                    if ((CTimer::GetTimeInMilliseconds() ^ (LocalRandomSeed << 3)) & 0x60)
                    {
                        ApplyOnVersion = false;
                        ApplyOffVersion = true;
                    }
                    break;
                }
            }

            // The original reads m_flags on this line (its load is the one the directional test below reuses) and
            // WindowIndex stays 0 in the DWARF: a test whose body only sets the unused WindowIndex. Which flag it
            // tests and what it stores aren't in the binary (unconfirmed).
            if (pEffect->attr.l.m_flags & 0x8)
                WindowIndex = C;

            if (ApplyOnVersion && (pEffect->attr.l.m_flags & 0x800))
            {
                CVector Dir(pEffect->attr.l.m_lightDirX, pEffect->attr.l.m_lightDirY, pEffect->attr.l.m_lightDirZ);
                CVector DirR = Multiply3x3(GetMatrix(), Dir);

                if (DotProduct(TheCamera.GetPosition() - Pos, DirR) < 0.0f)
                {
                    ApplyOnVersion = false;
                    UpdateCoors = true;
                }
            }

            if (ApplyOnVersion)
            {
                if (pEffect->attr.l.m_flags & 0x80)
                    ColourMult *= 1.0f - (CGeneral::GetRandomNumber() & 31) * 0.012f;

                if (pEffect->attr.l.m_flags & 0x200)
                {
                    if ((CTimer::m_FrameCounter + LocalRandomSeed) & 3)
                        ColourMult = 0.0f;
                }

                if (pEffect->attr.l.m_flags & 0x1000)
                {
                    Int32 F = (CTimer::m_FrameCounter + LocalRandomSeed) & 63;
                    if (F)
                    {
                        if (F == 1)
                            ColourMult *= 0.5f;
                        else
                            ColourMult = 0.0f;
                    }
                }

                float SizeMult = 1.0f;
                if (GetModelIndex() == MODEL_RCBARON)
                {
                    ColourMult *= 1.9f;
                    SizeMult = 2.0f;
                }

                ColourMult *= CTimeCycle::GetSpriteBrightness();

                // not attached to the entity (the original passes 0 in r1 in both calls): Pos is already in world space
                // (UInt32)C in the IDs: on arm64 the original widens C to 64 bits but keeps the loop's compare at 32 (`cmp
                // w21, w8`), which IndVarSimplify does when C's first 64-bit extension is a zero extension (a signed one
                // widens the compare too). That the cast is spelled this way is unconfirmed.
                CCoronas::RegisterCorona(
                    (u_native)this + (UInt32)C, NULL, ColourMult * pEffect->attr.l.m_colour.red,
                    ColourMult * pEffect->attr.l.m_colour.green, ColourMult * pEffect->attr.l.m_colour.blue,
                    LightFade * 255.0f, Pos, SizeMult * pEffect->attr.l.m_coronaSize, pEffect->attr.l.m_lodDistance,
                    pEffect->attr.l.m_pCoronaTex, pEffect->attr.l.m_lensFlareType, pEffect->attr.l.m_reflectionType,
                    pEffect->attr.l.m_flags & 1, CCoronas::TRAIL_OFF, 0.0f, (pEffect->attr.l.m_flags & 0x10) != 0, 0.8f,
                    false, 15.0f, (pEffect->attr.l.m_flags & 0x100) != 0, (pEffect->attr.l.m_flags & 0x400) != 0);
            }
            else if (ApplyOffVersion)
            {
                CCoronas::RegisterCorona(
                    (u_native)this + (UInt32)C, NULL, 0, 0, 0, 255, Pos, pEffect->attr.l.m_coronaSize,
                    pEffect->attr.l.m_lodDistance, pEffect->attr.l.m_pCoronaTex, pEffect->attr.l.m_lensFlareType,
                    pEffect->attr.l.m_reflectionType, pEffect->attr.l.m_flags & 1, CCoronas::TRAIL_OFF, 0.0f,
                    (pEffect->attr.l.m_flags & 0x10) != 0, 1.5f, false, 15.0f, false, false);
            }
            else if (UpdateCoors)
            {
                CCoronas::UpdateCoronaCoors((u_native)this + (UInt32)C, Pos, pEffect->attr.l.m_lodDistance, 0.0f);
            }

            {
                bool bFogEffectDone = false;

                // m_size first: the address stays live in r5 into the `m_size == 0.0f` test below (0xbd2), which keeps
                // `this` out of r5 (r9 in the original) and sp+0xe0 rematerialised
                if (pEffect->attr.l.m_size != 0.0f && ApplyOnVersion)
                {
                    if (pEffect->attr.l.m_colour.red || pEffect->attr.l.m_colour.green || pEffect->attr.l.m_colour.blue)
                    {
                        float ColourMultL = LightFade * ColourMult / 256.0f;
                        CPointLights::AddLight(CPointLights::PLTYPE_POINTLIGHT, Pos, CVector(0.0f, 0.0f, 0.0f),
                                               pEffect->attr.l.m_size, ColourMultL * pEffect->attr.l.m_colour.red,
                                               ColourMultL * pEffect->attr.l.m_colour.green,
                                               ColourMultL * pEffect->attr.l.m_colour.blue,
                                               (pEffect->attr.l.m_flags >> 1) & 3, true, NULL);
                        bFogEffectDone = true;
                    }
                    else
                    {
                        CPointLights::AddLight(CPointLights::PLTYPE_ANTILIGHT, Pos, CVector(0.0f, 0.0f, 0.0f),
                                               pEffect->attr.l.m_size, 0.0f, 0.0f, 0.0f, 0, true, NULL);
                    }
                }

                if (!bFogEffectDone)
                {
                    if (pEffect->attr.l.m_flags & 4)
                    {
                        CPointLights::AddLight(CPointLights::PLTYPE_ONLYFOGEFFECT_ALWAYS, Pos,
                                               CVector(0.0f, 0.0f, 0.0f), 0.0f, pEffect->attr.l.m_colour.red / 256.0f,
                                               pEffect->attr.l.m_colour.green / 256.0f,
                                               pEffect->attr.l.m_colour.blue / 256.0f, 2, true, NULL);
                    }
                    else if ((pEffect->attr.l.m_flags & 2) && ApplyOnVersion && pEffect->attr.l.m_size == 0.0f)
                    {
                        CPointLights::AddLight(CPointLights::PLTYPE_ONLYFOGEFFECT, Pos, CVector(0.0f, 0.0f, 0.0f), 0.0f,
                                               pEffect->attr.l.m_colour.red / 256.0f,
                                               pEffect->attr.l.m_colour.green / 256.0f,
                                               pEffect->attr.l.m_colour.blue / 256.0f, 1, true, NULL);
                    }
                }
            }
            break;

        case ET_SUNGLARE:
            if (CWeather::SunGlare >= 0.0f)
            {
                TransformIntoWorldSpace(Pos, pEffect->m_posn);

                CVector OutVec = Pos - GetPosition();
                OutVec.Normalise();

                CVector ToCamVector = TheCamera.GetPosition() - Pos;
                float DistToPoint = ToCamVector.Magnitude();
                ToCamVector *= (2.0f / DistToPoint);
                OutVec += ToCamVector;
                OutVec.Normalise();

                float DotP = -DotProduct(OutVec, CTimeCycle::m_VectorToSun[CTimeCycle::m_CurrentStoredValue]);
                if (DotP > 0.0f)
                {
                    DotP = CMaths::Sqrt(DotP);

                    DotP *= CWeather::SunGlare;

                    Pos += ToCamVector;
                    UInt8 ColourR = DotP * (510 + CTimeCycle::GetSunCoreRed()) / 3.0f;
                    UInt8 ColourG = DotP * (510 + CTimeCycle::GetSunCoreGreen()) / 3.0f;
                    UInt8 ColourB = DotP * (510 + CTimeCycle::GetSunCoreBlue()) / 3.0f;

                    // one line in the original: the size's `*`s at columns 117 and 124, `0.5f` between them
                    CCoronas::RegisterCorona((u_native)this + (UInt32)C + 33, NULL, ColourR, ColourG, ColourB, 255, Pos,
                                             CWeather::SunGlare * 0.5f * CMaths::Sqrt(DistToPoint), 120.0f,
                                             CCoronas::CORONATYPE_SHINYSTAR, CCoronas::FLARETYPE_NONE,
                                             CCoronas::CORREFL_NONE, CCoronas::LOSCHECK_OFF, CCoronas::TRAIL_OFF, 0.0f,
                                             false, 1.5f, false, 15.0f, false, false);
                }
            }
            break;
        }
    }
}
