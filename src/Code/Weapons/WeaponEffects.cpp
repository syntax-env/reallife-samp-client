#include "Code/Weapons/WeaponEffects.h"
#include "Code/Core/Timer.h"
#include "Code/RwStuff/TxdStore.h"
#include "RWMBR/SDK/src/batextur.h"
#include "Code/Core/Camera.h"
#include "Code/Core/World.h"
#include "Code/Core/player.h"
#include "Code/Control/gamelogic.h"
#include "Code/Peds/PlayerPed.h"
#include "Code/Vehicles/Vehicle.h"
#include "Code/Weapons/WeaponInfo.h"
#include "Code/Renderer/Sprite.h"
#include "Code/Maths/Vector2D.h"
#include "Code/skeleton/skeleton.h"
#include "RWMBR/SDK/src/plcore/baimmedi.h"

#define CROSSHAIR_CLEAR_DELAY_MS 400  // name ours, not the original's (unconfirmed)

CWeaponEffects gCrossHair[2];
RwTexture *gpCrossHairTex;
RwTexture *gpCrossHairTexFlight[2];

CWeaponEffects::CWeaponEffects()
{
}

CWeaponEffects::~CWeaponEffects()
{
}

void CWeaponEffects::Init()
{
    for (Int32 C = 0; C < 2; C++)
    {
        gCrossHair[C].m_bRender = false;
        gCrossHair[C].m_vecTargetPos = CVector(0.0f, 0.0f, 0.0f);
        gCrossHair[C].m_red = 255;
        gCrossHair[C].m_green = 0;
        gCrossHair[C].m_blue = 0;
        gCrossHair[C].m_alpha = 127;
        gCrossHair[C].m_fScale = 1.0f;
        gCrossHair[C].m_fRotate = 0.0f;
        gCrossHair[C].clearTargetTimer = 0;
        gCrossHair[C].m_type = TARGET_STANDARD;
        gCrossHair[C].m_bLockedOn = 0.0f;
    }
    CTxdStore::PushCurrentTxd();
    CTxdStore::SetCurrentTxd(CTxdStore::FindTxdSlot("particle"), NULL);
    gpCrossHairTex = RwTextureRead("target256", "target256m");
    gpCrossHairTexFlight[0] = RwTextureRead("lockon", "lockonA");
    gpCrossHairTexFlight[1] = RwTextureRead("lockonFire", "lockonFireA");
    CTxdStore::PopCurrentTxd();
}

void CWeaponEffects::Shutdown()
{
    RwTextureDestroy(gpCrossHairTexFlight[1]);
    gpCrossHairTexFlight[1] = NULL;
    RwTextureDestroy(gpCrossHairTexFlight[0]);
    gpCrossHairTexFlight[0] = NULL;
    RwTextureDestroy(gpCrossHairTex);
    gpCrossHairTex = NULL;
}

bool8 CWeaponEffects::IsLockedOn(Int32 Index)
{
    return gCrossHair[Index].m_bLockedOn;
}

// Show player Index's crosshair on vecTargetPos. clearTargetTimer is -1 while a target is marked, the time to hide it
// after ClearCrossHair (a 400 ms fade-out), and 0 once hidden
void CWeaponEffects::MarkTarget(Int32 Index, CVector vecTargetPos, uint8 red, uint8 green, uint8 blue, uint8 alpha,
                                float fScale, uint8 type)
{
    gCrossHair[Index].m_bRender = true;
    gCrossHair[Index].m_vecTargetPos = vecTargetPos;
    gCrossHair[Index].m_red = red;
    gCrossHair[Index].m_green = green;
    gCrossHair[Index].m_blue = blue;
    gCrossHair[Index].m_alpha = alpha;
    gCrossHair[Index].m_fScale = fScale;
    gCrossHair[Index].clearTargetTimer = -1;
    gCrossHair[Index].m_type = type;
}

void CWeaponEffects::ClearCrossHair(Int32 Index)
{
    gCrossHair[Index].clearTargetTimer = CTimer::GetTimeInMilliseconds() + CROSSHAIR_CLEAR_DELAY_MS;
}

void CWeaponEffects::ClearCrossHairs()
{
    for (Int32 C = 0; C < 2; C++)
        gCrossHair[C].m_bRender = false;
}

void CWeaponEffects::ClearCrossHairImmediately(Int32 Index)
{
    gCrossHair[Index].clearTargetTimer = CTimer::GetTimeInMilliseconds() - 100;
    gCrossHair[Index].m_bRender = false;
}

void CWeaponEffects::ClearAllCrosshairs()
{
    for (Int32 C = 0; C < 2; C++)
        ClearCrossHairImmediately(C);
}

void CWeaponEffects::Render()
{
    if (TheCamera.m_WideScreenOn)
        return;

    RwV3d ScreenCoords;
    CVector2D triPts[3], centre;
    float ScaleX, ScaleY;
    static CEntity *pEntityTargetted;
    static UInt32 TimeEntityFound;
    static float increment[2];
    static bool increFlag[2] = {true, true};

    for (Int32 C = 0; C < 2; C++)
    {
        if (gCrossHair[C].clearTargetTimer && gCrossHair[C].clearTargetTimer < CTimer::GetTimeInMilliseconds())
        {
            gCrossHair[C].m_bRender = false;
            gCrossHair[C].clearTargetTimer = 0;
            increment[C] = 0.0f;
        }
        if (gCrossHair[C].clearTargetTimer != (uint32)-1)
            increment[C] = 0.0f;
        if (!CWorld::Players[C].pPed)
            gCrossHair[C].m_bRender = false;
        if (gCrossHair[C].m_bRender)
        {
            // The flight lock-on: a spinning marker closes in on the target box and m_bLockedOn is set once
            // it reaches the centre
            if (gCrossHair[C].m_type == TARGET_FLIGHT)
            {
                CVector targetPos3d = gCrossHair[C].m_vecTargetPos;
                if (CSprite::CalcScreenCoors(targetPos3d, &ScreenCoords, &ScaleX, &ScaleY, true, true) == true)
                {
                    float Mult = 20.0f / ScaleY;
                    if (Mult > 1.0f)
                    {
                        ScaleX *= Mult;
                        ScaleY *= Mult;
                    }
                    Int32 TimeAlreadyTriggered;  // unused: the DWARF lists it with no location
                    float SizeMult = 1.8f;
                    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)false);
                    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)false);
                    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)true);
                    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
                    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
                    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, RwTextureGetRaster(gpCrossHairTexFlight[0]));
                    Int32 i;
                    float faBorderMult[2] = {0.95f, 1.05f};
                    for (i = 0; i < 2; i++)
                    {
                        CSprite::RenderOneXLUSprite_Rotate_Aspect(
                            ScreenCoords.x, ScreenCoords.y, ScreenCoords.z,
                            SizeMult * CMaths::Min(28.0f, ScaleX) * faBorderMult[i],
                            SizeMult * CMaths::Min(20.0f, ScaleY) * faBorderMult[i], 0, 0, 0, 255, 0.01f, 0.0f, 255);
                    }
                    CSprite::RenderOneXLUSprite_Rotate_Aspect(
                        ScreenCoords.x, ScreenCoords.y, ScreenCoords.z, SizeMult * CMaths::Min(28.0f, ScaleX),
                        SizeMult * CMaths::Min(20.0f, ScaleY), gCrossHair[C].m_red, gCrossHair[C].m_green,
                        gCrossHair[C].m_blue, 255, 0.01f, 0.0f, gCrossHair[C].m_alpha);

                    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, RwTextureGetRaster(gpCrossHairTexFlight[1]));
                    static float newx, newy;
                    float rotate = (CTimer::GetTimeInMilliseconds() % 1024) * (TWOPI / 1024.0f);
                    gCrossHair[C].m_fRadius -= rotate * 20.0f;
                    if (gCrossHair[C].m_fRadius < 0.0f)
                        gCrossHair[C].m_fRadius = 0.0f;
                    gCrossHair[C].m_bLockedOn = gCrossHair[C].m_fRadius == 0.0f;
                    newx = CMaths::Sin(rotate) * gCrossHair[C].m_fRadius;
                    newy = CMaths::Cos(rotate) * gCrossHair[C].m_fRadius;
                    SizeMult = 0.8f;
                    for (i = 0; i < 2; i++)
                    {
                        CSprite::RenderOneXLUSprite_Rotate_Aspect(
                            ScreenCoords.x - newx, ScreenCoords.y - newy, ScreenCoords.z,
                            SizeMult * CMaths::Min(28.0f, ScaleX) * faBorderMult[i],
                            SizeMult * CMaths::Min(20.0f, ScaleY) * faBorderMult[i], 0, 0, 0, 255, 0.01f, rotate, 255);
                    }
                    CSprite::RenderOneXLUSprite_Rotate_Aspect(
                        ScreenCoords.x - newx, ScreenCoords.y - newy, ScreenCoords.z,
                        SizeMult * CMaths::Min(28.0f, ScaleX), SizeMult * CMaths::Min(20.0f, ScaleY),
                        gCrossHair[C].m_red, gCrossHair[C].m_green, gCrossHair[C].m_blue, gCrossHair[C].m_alpha, 0.01f,
                        rotate, 255);
                }
                RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)true);
                RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)true);
            }
            else
            {
                float m_fSpread = 1.0f;  // unused: the DWARF keeps it as a constant
                RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)false);
                RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)false);
                RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)true);
                RwRenderStateSet(rwRENDERSTATETEXTURERASTER, NULL);
                CSprite::CalcScreenCoors(gCrossHair[C].m_vecTargetPos, &ScreenCoords, &ScaleX, &ScaleY,
                                         !CGameLogic::IsCoopGameGoingOn(), !CGameLogic::IsCoopGameGoingOn());
                // the three-triangle crosshair; with the target off screen in a co-op game, an arrow at the screen's
                // edge points from the player towards it instead
                if (ScreenCoords.x > RsGlobal.screenWidth || ScreenCoords.x < 0.0f ||
                    ScreenCoords.y > RsGlobal.screenHeight || ScreenCoords.y < 0.0f)
                {
                    if (CGameLogic::IsCoopGameGoingOn())
                    {
                        static float TEST_EXTRA_TRI_SIZE = 1.5f;
                        CVector vecCamOffset = gCrossHair[C].m_vecTargetPos - TheCamera.GetMatrix().GetTranslate();
                        float fOffsetRight = DotProduct(vecCamOffset, TheCamera.GetMatrix().GetRight());
                        float fOffsetUp = DotProduct(vecCamOffset, TheCamera.GetMatrix().GetUp());
                        float fRadialAngle = CMaths::ATan2(fOffsetUp, fOffsetRight);
                        float fTempCamSin = CMaths::Sin(fRadialAngle);
                        float fTempCamCos = CMaths::Cos(fRadialAngle);
                        vecCamOffset = gCrossHair[C].m_vecTargetPos - CWorld::Players[C].pPed->GetPosition();
                        fOffsetRight = DotProduct(vecCamOffset, TheCamera.GetMatrix().GetRight());
                        fOffsetUp = DotProduct(vecCamOffset, TheCamera.GetMatrix().GetUp());
                        fRadialAngle = CMaths::ATan2(fOffsetUp, fOffsetRight);
                        float fTempPedSin = CMaths::Sin(fRadialAngle);
                        float fTempPedCos = CMaths::Cos(fRadialAngle);
                        triPts[2].x = (1.0f - fTempCamCos) * (RsGlobal.screenWidth * 0.5f);
                        triPts[2].y = (1.0f - fTempCamSin) * (RsGlobal.screenHeight * 0.5f);
                        triPts[0].x = triPts[2].x + fTempPedCos * 15.0f + fTempPedSin * 7.5f;
                        triPts[0].y = triPts[2].y + fTempPedSin * 15.0f - fTempPedCos * 7.5f;
                        triPts[1].x = triPts[2].x + fTempPedCos * 15.0f - fTempPedSin * 7.5f;
                        triPts[1].y = triPts[2].y + fTempPedSin * 15.0f + fTempPedCos * 7.5f;
                        CSprite::RenderOneXLUSprite_Triangle(triPts[2].x, triPts[2].y, triPts[0].x, triPts[0].y,
                                                             triPts[1].x, triPts[1].y, 2.5f, 0, 0, 0, 255, 1.0f, 255);
                        triPts[2].x = triPts[2].x + fTempPedCos * 1.5;
                        triPts[2].y += fTempPedSin * TEST_EXTRA_TRI_SIZE;
                        triPts[0].x = triPts[2].x + (fTempPedCos * 15.0f + fTempPedSin * 7.5f) * 0.8f;
                        triPts[0].y = triPts[2].y + (fTempPedSin * 15.0f - fTempPedCos * 7.5f) * 0.8f;
                        triPts[1].x = triPts[2].x + (fTempPedCos * 15.0f - fTempPedSin * 7.5f) * 0.8f;
                        triPts[1].y = triPts[2].y + (fTempPedSin * 15.0f + fTempPedCos * 7.5f) * 0.8f;
                        CSprite::RenderOneXLUSprite_Triangle(
                            triPts[2].x, triPts[2].y, triPts[0].x, triPts[0].y, triPts[1].x, triPts[1].y, 2.5f,
                            gCrossHair[C].m_red, gCrossHair[C].m_green, gCrossHair[C].m_blue, 255, 1.0f, 255);
                    }
                }
                else
                {
                    gCrossHair[C].m_fScale = CMaths::Min(gCrossHair[C].m_fScale, 1.2f);
                    gCrossHair[C].m_fScale = CMaths::Max(gCrossHair[C].m_fScale, 0.3f);
                    float fInnerRadius = gCrossHair[C].m_fScale * 5.0f;
                    float fOuterRadius = gCrossHair[C].m_fScale * 25.0f;
                    if (ScreenCoords.z < 2.5f)
                        ScreenCoords.z = 2.5f;
                    float fTargetSizeMult = CWorld::Players[C].pPed->GetWeaponRadiusOnScreen();
                    if (fTargetSizeMult > 0.0f)
                    {
                        static float TARGET_AIM_RADIUS_MULT = 30.0f;
                        fInnerRadius = fTargetSizeMult * TARGET_AIM_RADIUS_MULT;
                        fOuterRadius = fInnerRadius + gCrossHair[C].m_fScale * 20.0f;
                    }
                    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDZERO);
                    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDZERO);
                    for (Int32 i = 0; i < 3; i++)
                    {
                        triPts[0].x = (fInnerRadius + increment[C]) *
                                      CMaths::Sin(i * 120.0f * PI / 180.0f + gCrossHair[C].m_fRotate);
                        triPts[0].y = (fInnerRadius + increment[C]) *
                                      CMaths::Cos(i * 120.0f * PI / 180.0f + gCrossHair[C].m_fRotate);
                        triPts[1].x = (fOuterRadius + increment[C]) *
                                      CMaths::Sin((i * 120.0f + 15.0f) * PI / 180.0f + gCrossHair[C].m_fRotate);
                        triPts[1].y = (fOuterRadius + increment[C]) *
                                      CMaths::Cos((i * 120.0f + 15.0f) * PI / 180.0f + gCrossHair[C].m_fRotate);
                        triPts[2].x = (fOuterRadius + increment[C]) *
                                      CMaths::Sin((i * 120.0f - 15.0f) * PI / 180.0f + gCrossHair[C].m_fRotate);
                        triPts[2].y = (fOuterRadius + increment[C]) *
                                      CMaths::Cos((i * 120.0f - 15.0f) * PI / 180.0f + gCrossHair[C].m_fRotate);
                        triPts[0].x = ScreenCoords.x - triPts[0].x;
                        triPts[0].y = ScreenCoords.y - triPts[0].y;
                        triPts[1].x = ScreenCoords.x - triPts[1].x;
                        triPts[1].y = ScreenCoords.y - triPts[1].y;
                        triPts[2].x = ScreenCoords.x - triPts[2].x;
                        triPts[2].y = ScreenCoords.y - triPts[2].y;
                        CSprite::RenderOneXLUSprite_Triangle(triPts[0].x, triPts[0].y, triPts[1].x, triPts[1].y,
                                                             triPts[2].x, triPts[2].y, ScreenCoords.z, 0, 0, 0, 255,
                                                             1.0f, gCrossHair[C].m_alpha);
                        centre.x = (triPts[0].x + triPts[1].x + triPts[2].x) / 3.0f;
                        centre.y = (triPts[0].y + triPts[1].y + triPts[2].y) / 3.0f;
                        triPts[0].x = centre.x + (triPts[0].x - centre.x) * 0.75f;
                        triPts[0].y = centre.y + (triPts[0].y - centre.y) * 0.75f;
                        triPts[1].x = centre.x + (triPts[1].x - centre.x) * 0.75f;
                        triPts[1].y = centre.y + (triPts[1].y - centre.y) * 0.75f;
                        triPts[2].x = centre.x + (triPts[2].x - centre.x) * 0.75f;
                        triPts[2].y = centre.y + (triPts[2].y - centre.y) * 0.75f;
                        RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
                        RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
                        RwRenderStateSet(rwRENDERSTATECULLMODE, (void *)rwCULLMODECULLNONE);
                        CSprite::RenderOneXLUSprite_Triangle(triPts[0].x, triPts[0].y, triPts[1].x, triPts[1].y,
                                                             triPts[2].x, triPts[2].y, ScreenCoords.z,
                                                             gCrossHair[C].m_red, gCrossHair[C].m_green,
                                                             gCrossHair[C].m_blue, 255, 1.0f, gCrossHair[C].m_alpha);
                    }
                    // fading out (a clear time is set): spin faster, fly apart and shrink; otherwise turn slowly
                    if (gCrossHair[C].clearTargetTimer != 0 && gCrossHair[C].clearTargetTimer != (uint32)-1)
                    {
                        gCrossHair[C].m_fRotate += 0.75f;
                        increment[C] += 2.0f;
                        gCrossHair[C].m_fScale *= 0.9f;
                    }
                    else
                        gCrossHair[C].m_fRotate += 0.05f;
                    if (gCrossHair[C].m_fRotate > TWOPI)
                        gCrossHair[C].m_fRotate = 0.0f;
                    if (gCrossHair[C].clearTargetTimer == 0)
                    {
                        if (increFlag[C])
                        {
                            increment[C] += gCrossHair[C].m_fScale * 2.0f;
                            if (increment[C] > gCrossHair[C].m_fScale * 20.0f)
                                increFlag[C] = false;
                        }
                        else
                        {
                            increment[C] -= 2.0f;
                            if (increment[C] < 0.0f)
                                increFlag[C] = true;
                        }
                    }
                }
                RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)false);
                RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)true);
                RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)true);
            }
        }
    }
    if (TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_TWOPLAYER_IN_CAR_AND_SHOOTING)
    {
        RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)false);
        RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)false);
        RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)true);
        RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
        RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
        RwRenderStateSet(rwRENDERSTATETEXTURERASTER, RwTextureGetRaster(gpCrossHairTex));
        // the crosshair of the player shooting from the passenger seat, and a lock-on box that shrinks and brightens
        // on the nearest target
        CPed *p2ndPed = CWorld::Players[1].pPed;
        if (CWorld::Players[0].pPed->m_pMyVehicle &&
            CWorld::Players[0].pPed->m_pMyVehicle->pDriver != CWorld::Players[0].pPed)
            p2ndPed = CWorld::Players[0].pPed;
        // original bug: p2ndPed is dereferenced here before the NULL check below
        if (p2ndPed->GetWeapon()->GetWeaponAmmoTotal())
        {
            CSprite::RenderOneXLUSprite_Rotate_Aspect(
                (TheCamera.Cams[TheCamera.ActiveCam].X_Targetting + 1.0f) * RsGlobal.screenWidth * 0.5f,
                (TheCamera.Cams[TheCamera.ActiveCam].Y_Targetting + 1.0f) * RsGlobal.screenHeight * 0.5f, 100.0f, 20.0f,
                20.0f, 255, 128, 0, 128, 0.01f, (CTimer::GetTimeInMilliseconds() % 1024) * (TWOPI / 1024.0f), 255);
        }
        CEntity *pLockOnTarget = NULL;
        if (p2ndPed)
        {
            CWeaponInfo *pWeaponInfo =
                CWeaponInfo::GetWeaponInfo(p2ndPed->GetWeapon()->GetWeaponType(), p2ndPed->GetWeaponSkill());
            pLockOnTarget = CWeapon::FindNearestTargetEntityWithScreenCoors(
                TheCamera.Cams[TheCamera.ActiveCam].X_Targetting, TheCamera.Cams[TheCamera.ActiveCam].Y_Targetting,
                2.0f * pWeaponInfo->GetWeaponRange(), p2ndPed->GetPosition(), NULL, NULL);
        }
        if (pLockOnTarget != pEntityTargetted)
        {
            pEntityTargetted = pLockOnTarget;
            TimeEntityFound = CTimer::GetTimeInMilliseconds();
        }
        if (p2ndPed->GetWeapon()->GetWeaponAmmoTotal() != 0 && pLockOnTarget)
        {
            if (CSprite::CalcScreenCoors(pLockOnTarget->GetPosition(), &ScreenCoords, &ScaleX, &ScaleY, true, true) ==
                true)
            {
                float Mult = 20.0f / ScaleY;
                if (Mult > 1.0f)
                {
                    ScaleX *= Mult;
                    ScaleY *= Mult;
                }
                Int32 TimeAlreadyTriggered = CTimer::GetTimeInMilliseconds() - TimeEntityFound;
                float SizeMult = MAX(3.0f - TimeAlreadyTriggered / 512.0f, 1.0f);
                Int32 Alpha = MIN(255, 70 + TimeAlreadyTriggered / 4);
                CSprite::RenderOneXLUSprite_Rotate_Aspect(
                    ScreenCoords.x, ScreenCoords.y, ScreenCoords.z, SizeMult * ScaleX, SizeMult * ScaleY, Alpha, 0, 0,
                    Alpha, 0.01f, (CTimer::GetTimeInMilliseconds() % 1024) * (TWOPI / 1024.0f), 255);
            }
        }
        RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)true);
        RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)true);
    }
    for (Int32 C = 0; C < 2; C++)
        CWorld::Players[C].CrossHair.Render(C);
}
