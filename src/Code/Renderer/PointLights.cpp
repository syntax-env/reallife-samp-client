#include "pointlights.h"
#include "Sprite.h"
#include "clouds.h"
#include "weather.h"
#include "../Animation/CutsceneMgr.h"
#include "../Collision/ColPoint.h"
#include "../Core/Camera.h"
#include "../Core/Timer.h"
#include "../Core/World.h"
#include "../Maths/Maths.h"
#include "../RwStuff/lights.h"
#include "../RwStuff/setup.h"
#include "../../RWMBR/SDK/src/plcore/baimmedi.h"

Int32 CPointLights::NumLights;
CRegisteredPointLight CPointLights::aLights[NUM_POINTLIGHTS];
CVector CPointLights::aCachedMapReads[NUM_CACHED_MAP_READS];
float CPointLights::aCachedMapReadResults[NUM_CACHED_MAP_READS];
Int32 CPointLights::NextCachedValue;

static const float FogSizes[8] = {1.3f, 2.0f, 1.7f, 2.0f, 1.4f, 2.1f, 1.5f, 2.3f};

void CPointLights::Init()
{
    Int32 C;

    for (C = 0; C < NUM_CACHED_MAP_READS; C++)
    {
        aCachedMapReads[C] = CVector(0.0f, 0.0f, 0.0f);
        aCachedMapReadResults[C] = 0.0f;
    }
    NextCachedValue = 0;
}

void CPointLights::AddLight(UInt8 Type, CVector Coors, CVector Dir, float Range, float Red, float Green, float Blue,
                            UInt8 FogEffect, bool bCastsShadowFromPlayerCarAndPed, CEntity *pArgCastingEntity)
{
    float DiffX, DiffY, Distance, Mult;

    DiffX = Coors.x - TheCamera.GetPosition().x;
    if (DiffX < Range + 15.0f && DiffX > -(Range + 15.0f))
    {
        DiffY = Coors.y - TheCamera.GetPosition().y;
        if (DiffY < Range + 15.0f && DiffY > -(Range + 15.0f))
        {
            if (NumLights < NUM_POINTLIGHTS)
            {
                Distance = CMaths::Sqrt(DiffX * DiffX + DiffY * DiffY +
                                        (Coors.z - TheCamera.GetPosition().z) * (Coors.z - TheCamera.GetPosition().z));
                if (Distance < Range + 15.0f)
                {
                    aLights[NumLights].Type = Type;
                    aLights[NumLights].FogEffect = FogEffect;
                    aLights[NumLights].Coors = Coors;
                    aLights[NumLights].Dir = Dir;
                    aLights[NumLights].Range = Range;
                    aLights[NumLights].bCastsShadowFromPlayerCarAndPed = bCastsShadowFromPlayerCarAndPed;
                    aLights[NumLights].pCastingEntity = pArgCastingEntity;

                    if (Distance < (Range + 15.0f) * 0.75f)
                    {
                        aLights[NumLights].Red = Red;
                        aLights[NumLights].Green = Green;
                        aLights[NumLights].Blue = Blue;
                    }
                    else
                    {
                        Mult = 1.0f - (Distance / (Range + 15.0f) - 0.75f) * 4.0f;
                        aLights[NumLights].Red = Mult * Red;
                        aLights[NumLights].Green = Mult * Green;
                        aLights[NumLights].Blue = Mult * Blue;
                    }
                    NumLights++;
                }
            }
        }
    }
}

float CPointLights::GenerateLightsAffectingObject(const CVector *pCoors, float *pPointLightsTotal, CEntity *pEntity)
{
    float Range, DeltaX, DeltaY, DeltaZ, Distance, Multiplier;
    float LightMult, DistScaled, RDistance, DirX, DirY, DirZ, DotPr;
    Int16 Light;

    LightMult = 1.0f;

    for (Light = 0; Light < NumLights; Light++)
    {
        if (aLights[Light].Type != PLTYPE_ONLYFOGEFFECT_ALWAYS && aLights[Light].Type != PLTYPE_ONLYFOGEFFECT)
        {
            Range = aLights[Light].Range;
            DeltaX = aLights[Light].Coors.x - pCoors->x;
            if (DeltaX > -Range && DeltaX < Range)
            {
                DeltaY = aLights[Light].Coors.y - pCoors->y;
                if (DeltaY > -Range && DeltaY < Range)
                {
                    DeltaZ = aLights[Light].Coors.z - pCoors->z;
                    if (DeltaZ > -Range && DeltaZ < Range)
                    {
                        Distance = CMaths::Sqrt(DeltaX * DeltaX + DeltaY * DeltaY + DeltaZ * DeltaZ);
                        if (Distance < Range)
                        {
                            if (aLights[Light].Type == PLTYPE_ANTILIGHT)
                            {
                                LightMult = CMaths::MultNorm(LightMult, Distance / Range);
                            }
                            else
                            {
                                DistScaled = Distance / Range;
                                Multiplier = 1.0f - DistScaled;

                                if (pPointLightsTotal)
                                {
                                    const float inv3 = 1.0f / 3.0f;
                                    *pPointLightsTotal += Multiplier * aLights[Light].Red * inv3;
                                    *pPointLightsTotal += Multiplier * aLights[Light].Green * inv3;
                                    *pPointLightsTotal += Multiplier * aLights[Light].Blue * inv3;
                                }

                                Multiplier = Multiplier * Multiplier;

                                if (Distance != 0.0f)
                                {
                                    RDistance = 1.0f / Distance;
                                    DirX = CMaths::MultNorm(DeltaX, RDistance);
                                    DirY = CMaths::MultNorm(DeltaY, RDistance);
                                    DirZ = CMaths::MultNorm(DeltaZ, RDistance);

                                    if (aLights[Light].Type == PLTYPE_DIRECTIONAL &&
                                        aLights[Light].pCastingEntity != pEntity)
                                    {
                                        DotPr = CMaths::MultNorm(DirX, aLights[Light].Dir.x) +
                                                CMaths::MultNorm(DirY, aLights[Light].Dir.y) +
                                                CMaths::MultNorm(DirZ, aLights[Light].Dir.z);
                                        Multiplier = CMaths::MultNorm(
                                            Multiplier, CMaths::Max(0.0f, CMaths::MultNorm(-0.5f - DotPr, 2.0f)));
                                    }

                                    if (Multiplier > 0.0f)
                                    {
                                        AddAnExtraDirectionalLight(Scene.world, DirX, DirY, DirZ,
                                                                   CMaths::MultNorm(aLights[Light].Red, Multiplier),
                                                                   CMaths::MultNorm(aLights[Light].Green, Multiplier),
                                                                   CMaths::MultNorm(aLights[Light].Blue, Multiplier));
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    return LightMult;
}

float CPointLights::GetLightMultiplier(const CVector *pCoors)
{
    float DeltaX, DeltaY, DeltaZ;
    float Range, Multiplier;
    float Distance, DistScaled;
    float lightMult = 1.0f;
    float lightTotal = 0.0f;
    Int16 Light;

    for (Light = 0; Light < NumLights; Light++)
    {
        if (aLights[Light].Type != PLTYPE_ONLYFOGEFFECT_ALWAYS && aLights[Light].Type != PLTYPE_ONLYFOGEFFECT)
        {
            Range = aLights[Light].Range;
            DeltaX = aLights[Light].Coors.x - pCoors->x;
            if (DeltaX > -Range && DeltaX < Range)
            {
                DeltaY = aLights[Light].Coors.y - pCoors->y;
                if (DeltaY > -Range && DeltaY < Range)
                {
                    DeltaZ = aLights[Light].Coors.z - pCoors->z;
                    if (DeltaZ > -Range && DeltaZ < Range)
                    {
                        Distance = CMaths::Sqrt(DeltaX * DeltaX + DeltaY * DeltaY + DeltaZ * DeltaZ);
                        if (Distance < Range)
                        {
                            DistScaled = Distance / Range;
                            if (aLights[Light].Type == PLTYPE_ANTILIGHT)
                            {
                                lightMult = CMaths::MultNorm(lightMult, DistScaled);
                            }
                            else
                            {
                                Multiplier = 1.0f - DistScaled;

                                const float inv3 = 1.0f / 3.0f;
                                lightTotal += Multiplier * aLights[Light].Red * inv3;
                                lightTotal += Multiplier * aLights[Light].Green * inv3;
                                lightTotal += Multiplier * aLights[Light].Blue * inv3;
                            }
                        }
                    }
                }
            }
        }
    }

    return lightTotal + lightMult;
}

void CPointLights::RemoveLightsAffectingObject()
{
    RemoveExtraDirectionalLights(Scene.world);
}

void CPointLights::RenderFogEffect()
{
    // The DWARF declares these at function scope (lines 367-378), so they're early in mem2reg's list: the first SROA
    // then processes EFFECTSIZERADIUS before OurFoggyness, and OurFoggyness's phi comes first (arm64's select order).
    // Declared in the inner scopes, they pull OurFoggyness ahead of EFFECTSIZERADIUS (#1961).
    CVector EndPoint, ScreenCoors;
    float MinX, MaxX, MinY, MaxY;
    float RelX, RelY, Dot, RelZ, I, Dist;
    float LengthRelSqr, LengthSideSqr, LengthRel;
    float CamDist;
    float OurFoggyness;
    CColPoint TestColPoint;
    CEntity *TestEntity;

    uint32 decreaseFogTexBanding = 0;  // unused here (the DWARF's const 0)
    float EFFECTSIZERADIUS;

    if (CCutsceneMgr::IsCutsceneRunning())
        return;

    RwRenderStateSet(rwRENDERSTATEFOGENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDONE);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDONE);
    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, RwTextureGetRaster(gpCloudTex[0]));

    CSprite::InitSpriteBuffer();

    for (int32 Light = 0; Light < NumLights; Light++)
    {
        if (aLights[Light].FogEffect == FOGEFF_ON || aLights[Light].FogEffect == FOGEFF_ALWAYS)
        {
            if (aLights[Light].FogEffect == FOGEFF_ON)
            {
                OurFoggyness = CWeather::Foggyness;
                EFFECTSIZERADIUS = 9.0f;
            }
            else
            {
                OurFoggyness = 0.4f;
                EFFECTSIZERADIUS = 3.0f;
            }

            if (OurFoggyness != 0.0f)
            {
                switch (aLights[Light].Type)
                {
                case PLTYPE_DIRECTIONAL:
                {
                    EndPoint = aLights[Light].Coors + aLights[Light].Dir * 12.0f;

                    if (EndPoint.x < aLights[Light].Coors.x)
                    {
                        MinX = EndPoint.x;
                        MaxX = aLights[Light].Coors.x;
                    }
                    else
                    {
                        MinX = aLights[Light].Coors.x;
                        MaxX = EndPoint.x;
                    }
                    if (EndPoint.y < aLights[Light].Coors.y)
                    {
                        MinY = EndPoint.y;
                        MaxY = aLights[Light].Coors.y;
                    }
                    else
                    {
                        MinY = aLights[Light].Coors.y;
                        MaxY = EndPoint.y;
                    }

                    MinX -= 5.0f;
                    MaxX += 5.0f;
                    MinY -= 5.0f;
                    MaxY += 5.0f;

                    for (int32 LoopX = (Int32)MinX / 4 * 4; LoopX <= (Int32)MaxX + 4; LoopX += 4)
                    {
                        for (int32 LoopY = (Int32)MinY / 4 * 4; LoopY <= (Int32)MaxY + 4; LoopY += 4)
                        {
                            if ((LoopX ^ LoopY) & 4)
                            {
                                Int16 RandomKey = ((LoopX ^ LoopY) >> 3) & 7;

                                RelX = LoopX - aLights[Light].Coors.x;
                                RelY = LoopY - aLights[Light].Coors.y;
                                Dot = RelX * aLights[Light].Dir.x + RelY * aLights[Light].Dir.y;
                                if (Dot > 0.0f && Dot < 12.0f)
                                {
                                    LengthRelSqr = RelX * RelX + RelY * RelY;
                                    LengthSideSqr = LengthRelSqr - Dot * Dot;

                                    if (LengthSideSqr < 25.0f)
                                    {
                                        CVector WorldCoors(LoopX, LoopY, aLights[Light].Coors.z + 10.0f);
                                        if (CWorld::ProcessVerticalLine(WorldCoors, WorldCoors.z - 20.0f, TestColPoint,
                                                                        TestEntity, true, false, false, false, true,
                                                                        false, NULL))
                                        {
                                            WorldCoors.z = TestColPoint.GetPosition().z + 1.3f;

                                            RelX = LoopX - aLights[Light].Coors.x;
                                            RelY = LoopY - aLights[Light].Coors.y;
                                            RelZ = WorldCoors.z - aLights[Light].Coors.z;
                                            Dot = RelX * aLights[Light].Dir.x + RelY * aLights[Light].Dir.y +
                                                  RelZ * aLights[Light].Dir.z;
                                            if (Dot > 0.0f && Dot < 12.0f)
                                            {
                                                LengthRelSqr = RelX * RelX + RelY * RelY + RelZ * RelZ;
                                                LengthSideSqr = LengthRelSqr - Dot * Dot;

                                                if (LengthSideSqr < 25.0f)
                                                {
                                                    LengthRel = CMaths::Sqrt(LengthRelSqr);
                                                    I = OurFoggyness * 50.0f * Dot / LengthRel;
                                                    I *= 1.0f - (Dot / 12.0f) * (Dot / 12.0f);
                                                    I *= 1.0f - (CMaths::Sqrt(LengthSideSqr) / 5.0f) *
                                                                    (CMaths::Sqrt(LengthSideSqr) / 5.0f);

                                                    // Declared here, as the DWARF's scope for them (line 524) says: their lifetime
                                                    // markers decide where the light pointers are reloaded.
                                                    float ScaleX, ScaleY;
                                                    if (CSprite::CalcScreenCoors(CVector(LoopX, LoopY, WorldCoors.z),
                                                                                 &ScreenCoors, &ScaleX, &ScaleY, true,
                                                                                 true))
                                                    {
                                                        const float RecipZ = 1.0f / ScreenCoors.z;
                                                        CSprite::RenderBufferedOneXLUSprite_Rotate_Aspect(
                                                            ScreenCoors.x, ScreenCoors.y, ScreenCoors.z,
                                                            FogSizes[RandomKey] * ScaleX, FogSizes[RandomKey] * ScaleY,
                                                            I * aLights[Light].Red, I * aLights[Light].Green,
                                                            I * aLights[Light].Blue, I, RecipZ,
                                                            (CTimer::GetTimeInMilliseconds() & 8191) * (6.28 / 8192.0),
                                                            255);
                                                    }
                                                }
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                    break;
                }
                case PLTYPE_POINTLIGHT:
                case PLTYPE_ONLYFOGEFFECT_ALWAYS:
                case PLTYPE_ONLYFOGEFFECT:
                {
                    float ZVal;
                    if (ProcessVerticalLineUsingCache(aLights[Light].Coors, &ZVal))
                    {
                        MinX = aLights[Light].Coors.x - EFFECTSIZERADIUS;
                        MaxX = EFFECTSIZERADIUS + aLights[Light].Coors.x;
                        MinY = aLights[Light].Coors.y - EFFECTSIZERADIUS;
                        MaxY = EFFECTSIZERADIUS + aLights[Light].Coors.y;

                        for (int32 LoopX = (Int32)MinX / 2 * 2; LoopX <= (Int32)MaxX + 2; LoopX += 2)
                        {
                            for (int32 LoopY = (Int32)MinY / 2 * 2; LoopY <= (Int32)MaxY + 2; LoopY += 2)
                            {
                                if (((LoopX / 2) ^ (LoopY / 2)) & 1)
                                {
                                    Int16 RandomKey = (((LoopX / 2) ^ (LoopY / 2)) >> 1) & 7;

                                    Dist = CMaths::Sqrt(
                                        (LoopX - aLights[Light].Coors.x) * (LoopX - aLights[Light].Coors.x) +
                                        (LoopY - aLights[Light].Coors.y) * (LoopY - aLights[Light].Coors.y));
                                    if (Dist < EFFECTSIZERADIUS)
                                    {
                                        CamDist = CMaths::Sqrt(
                                            (LoopX - TheCamera.GetPosition().x) * (LoopX - TheCamera.GetPosition().x) +
                                            (LoopY - TheCamera.GetPosition().y) * (LoopY - TheCamera.GetPosition().y));
                                        if (CamDist < 15.0f)
                                        {
                                            // I holds the camera fade first (the DWARF has no other local for it)
                                            if (CamDist < 7.5f)
                                            {
                                                I = 1.0f;
                                            }
                                            else
                                            {
                                                I = 1.0f - (CamDist - 7.5f) / 7.5f;
                                            }

                                            I = OurFoggyness * 37.0f *
                                                (1.0f - (Dist / EFFECTSIZERADIUS) * (Dist / EFFECTSIZERADIUS)) * I;

                                            float ScaleX, ScaleY;
                                            if (CSprite::CalcScreenCoors(CVector(LoopX, LoopY, ZVal + 1.6f),
                                                                         &ScreenCoors, &ScaleX, &ScaleY, true, true))
                                            {
                                                const float RecipZ = 1.0f / ScreenCoors.z;
                                                CSprite::RenderBufferedOneXLUSprite_Rotate_Aspect(
                                                    ScreenCoors.x, ScreenCoors.y, ScreenCoors.z,
                                                    FogSizes[RandomKey] * ScaleX, FogSizes[RandomKey] * ScaleY * 0.7f,
                                                    I * aLights[Light].Red, I * aLights[Light].Green,
                                                    I * aLights[Light].Blue, I, RecipZ,
                                                    ((CTimer::GetTimeInMilliseconds() + RandomKey * 2300) & 32767) *
                                                        (6.28 / 32768.0),
                                                    255);
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                    break;
                }
                }
            }
        }
    }

    CSprite::FlushSpriteBuffer();
}

bool CPointLights::ProcessVerticalLineUsingCache(CVector Coors, float *pResult)
{
    for (int32 C = 0; C < NUM_CACHED_MAP_READS; C++)
    {
        if (aCachedMapReads[C] == Coors)
        {
            *pResult = aCachedMapReadResults[C];
            return true;
        }
    }

    CColPoint TestColPoint;
    CEntity *TestEntity;

    if (CWorld::ProcessVerticalLine(Coors, Coors.z - 20.0f, TestColPoint, TestEntity, true, false, false, false, true,
                                    false, NULL))
    {
        aCachedMapReads[NextCachedValue] = Coors;
        aCachedMapReadResults[NextCachedValue] = TestColPoint.GetPosition().z;
        NextCachedValue = (NextCachedValue + 1) % NUM_CACHED_MAP_READS;
        *pResult = TestColPoint.GetPosition().z;
        return true;
    }

    return false;
}
