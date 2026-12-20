#include "fx.h"
#include "fxManager.h"
#include "fxSystem.h"
#include "fxUtils.h"
#include "../Core/Camera.h"
#include "../Core/General.h"
#include "../Core/Timer.h"
#include "../Core/localisation.h"
#include "../Core/player.h"
#include "../Core/SurfaceTable.h"
#include "../Maths/Maths.h"
#include "../Peds/PlayerPed.h"
#include "../Renderer/Shadows.h"
#include "../Vehicles/Vehicle.h"
#include "../Renderer/weather.h"
#include <stdlib.h>

// the camera distances that cull or thin out effects; names ours, not the original's (unconfirmed)
#define FX_MAX_DIST 25.0f  // no effect beyond this
#define FX_QUARTER_RATE_DIST 20.0f  // vehicle effects every fourth frame beyond this
#define FX_HALF_RATE_DIST 8.0f  // and every other frame beyond this, or off the player's vehicle
#define FX_SPARKS_MAX_DIST 150.0f  // sparks and bullet impacts beyond this are dropped
#define FX_SPARKS_HALF_RATE_DIST 15.0f  // sparks every other frame beyond this

Fx_c g_fx;

RwV3d g_windDir = {1.0f, 0.0f, 0.0f};
float g_windStrength = 1.0f;

Fx_c::Fx_c()
{
}

Fx_c::~Fx_c()
{
}

bool8 Fx_c::Init()
{
    g_fxMan.Init();
    g_fxMan.LoadFxProject("models\\effects.fxp");

    g_fxMan.SetWindData(&CWeather::WindDir, &CWeather::Wind);

    InitStaticSystems();
    InitEntitySystems();

    m_randomizer = 0;

    return true;
}

void Fx_c::Exit()
{
    ExitEntitySystems();
    ExitStaticSystems();

    g_fxMan.Exit();
}

void Fx_c::Update(RwCamera *camPtr, float deltaTime)
{
    g_fxMan.Update(camPtr, deltaTime);
}

void Fx_c::Render(RwCamera *camPtr, bool8 doHeatHaze)
{
    g_fxMan.Render(camPtr, doHeatHaze);
}

void Fx_c::Reset()
{
    g_fxMan.DestroyAllFxSystems();
    InitStaticSystems();
}

void Fx_c::InitStaticSystems()
{
    RwV3d posOrigin = {0.0f, 0.0f, 0.0f};

    m_fxSysBlood = g_fxMan.CreateFxSystem("prt_blood", &posOrigin, NULL, true);
    m_fxSysBoatSplash = g_fxMan.CreateFxSystem("prt_boatsplash", &posOrigin, NULL, true);
    m_fxSysBubble = g_fxMan.CreateFxSystem("prt_bubble", &posOrigin, NULL, true);
    m_fxSysDebris = g_fxMan.CreateFxSystem("prt_cardebris", &posOrigin, NULL, true);
    m_fxSysSmoke = g_fxMan.CreateFxSystem("prt_collisionsmoke", &posOrigin, NULL, true);
    m_fxSysGunshell = g_fxMan.CreateFxSystem("prt_gunshell", &posOrigin, NULL, true);
    m_fxSysSand = g_fxMan.CreateFxSystem("prt_sand", &posOrigin, NULL, true);
    m_fxSysSand2 = g_fxMan.CreateFxSystem("prt_sand2", &posOrigin, NULL, true);
    m_fxSysSmokeHuge = g_fxMan.CreateFxSystem("prt_smoke_huge", &posOrigin, NULL, true);
    m_fxSysSmoke2 = g_fxMan.CreateFxSystem("prt_smokeII_3_expand", &posOrigin, NULL, true);
    m_fxSysSpark = g_fxMan.CreateFxSystem("prt_spark", &posOrigin, NULL, true);
    m_fxSysSpark2 = g_fxMan.CreateFxSystem("prt_spark_2", &posOrigin, NULL, true);
    m_fxSysSplash = g_fxMan.CreateFxSystem("prt_splash", &posOrigin, NULL, true);
    m_fxSysWake = g_fxMan.CreateFxSystem("prt_wake", &posOrigin, NULL, true);
    m_fxSysWaterSplash = g_fxMan.CreateFxSystem("prt_watersplash", &posOrigin, NULL, true);

    m_fxSysWheelDirt = g_fxMan.CreateFxSystem("prt_wheeldirt", &posOrigin, NULL, true);
    m_fxSysGlass = g_fxMan.CreateFxSystem("prt_glass", &posOrigin, NULL, true);
}

void Fx_c::ExitStaticSystems()
{
    g_fxMan.DestroyFxSystem(m_fxSysBlood);
    g_fxMan.DestroyFxSystem(m_fxSysBoatSplash);
    g_fxMan.DestroyFxSystem(m_fxSysBubble);
    g_fxMan.DestroyFxSystem(m_fxSysDebris);
    g_fxMan.DestroyFxSystem(m_fxSysSmoke);
    g_fxMan.DestroyFxSystem(m_fxSysGunshell);
    g_fxMan.DestroyFxSystem(m_fxSysSand);
    g_fxMan.DestroyFxSystem(m_fxSysSand2);
    g_fxMan.DestroyFxSystem(m_fxSysSmokeHuge);
    g_fxMan.DestroyFxSystem(m_fxSysSmoke2);
    g_fxMan.DestroyFxSystem(m_fxSysSpark);
    g_fxMan.DestroyFxSystem(m_fxSysSpark2);
    g_fxMan.DestroyFxSystem(m_fxSysSplash);
    g_fxMan.DestroyFxSystem(m_fxSysWake);
    g_fxMan.DestroyFxSystem(m_fxSysWaterSplash);

    g_fxMan.DestroyFxSystem(m_fxSysWheelDirt);
    g_fxMan.DestroyFxSystem(m_fxSysGlass);
}

void Fx_c::AddBlood(CVector &pos, CVector &dir, int32 num, float lightMult)
{
    if (!CLocalisation::Blood())
    {
        return;
    }

    CVector vec = TheCamera.GetPosition() - pos;
    if (vec.MagnitudeSqr() > FX_MAX_DIST * FX_MAX_DIST)
    {
        return;
    }

    FxPrtMult_c fxMults(0.5f, 0.0f, 0.0f, 1.0f, 0.8f, 0.0f, 0.8f);

    for (int32 j = 0; j < num; j++)
    {
        fxMults.m_size = 0.7f + (rand() % 10000) * 0.0001f * (1.0f - 0.7f);

        CVector vel = 1.5f * dir;
        vel.x += -1.0f + (rand() % 10000) * 0.0001f * (1.0f - -1.0f);
        vel.y += -1.0f + (rand() % 10000) * 0.0001f * (1.0f - -1.0f);
        vel.z += -1.0f + (rand() % 10000) * 0.0001f * (1.0f - -1.0f);

        g_fx.m_fxSysBlood->AddParticle(&pos, &vel, 0.0f, &fxMults, -1.0f, lightMult, 0.6f, false);
    }

    CVector vecTemp = pos + 0.5f * dir;
    vecTemp.x += -0.1f + (rand() % 10000) * 0.0001f * (0.1f - -0.1f);
    vecTemp.y += -0.1f + (rand() % 10000) * 0.0001f * (0.1f - -0.1f);
    vecTemp.z += 1.0f;

    m_randomizer++;

    if ((m_randomizer & 7) == 5)
    {
        CShadows::AddPermanentShadow(SHAD_TYPE_DARK, gpBloodPoolTex, &vecTemp, 0.1f, 0.0f, 0.0f, -0.1f, 255, 200, 0, 0,
                                     4.0f, 2000 + (CGeneral::GetRandomNumber() & 4095), 1.0f);
    }
    else if ((m_randomizer & 7) == 2)
    {
        CShadows::AddPermanentShadow(SHAD_TYPE_DARK, gpBloodPoolTex, &vecTemp, 0.2f, 0.0f, 0.0f, -0.2f, 255, 200, 0, 0,
                                     4.0f, 8000 + (CGeneral::GetRandomNumber() & 4095), 1.0f);
    }
}

void Fx_c::AddWood(CVector &pos, CVector &dir, int32 num, float lightMult)
{
    CVector vec = TheCamera.GetPosition() - pos;
    if (vec.MagnitudeSqr() > FX_MAX_DIST * FX_MAX_DIST)
    {
        return;
    }

    FxPrtMult_c fxMults(0.5f, 0.25f, 0.0f, 1.0f, 0.3f, 0.0f, 1.0f);

    for (int32 j = 0; j < num; j++)
    {
        fxMults.m_red = 0.13f + (rand() % 10000) * 0.0001f * (0.25f - 0.13f);
        fxMults.m_green = 0.12f + (rand() % 10000) * 0.0001f * (0.15f - 0.12f);
        fxMults.m_blue = 0.04f + (rand() % 10000) * 0.0001f * (0.07f - 0.04f);

        fxMults.m_size = 0.7f + (rand() % 10000) * 0.0001f * (1.0f - 0.7f);

        CVector vel = 4.0f * dir;
        vel.x += -2.0f + (rand() % 10000) * 0.0001f * (2.0f - -2.0f);
        vel.y += -2.0f + (rand() % 10000) * 0.0001f * (2.0f - -2.0f);
        vel.z += -2.0f + (rand() % 10000) * 0.0001f * (2.0f - -2.0f);

        g_fx.m_fxSysBlood->AddParticle(&pos, &vel, 0.0f, &fxMults, -1.0f, lightMult, 0.6f, false);
    }
}

void Fx_c::AddSparks(CVector &pos, CVector &dir, float speed, int32 num, CVector vecMoveSpeed, bool8 useGravity,
                     float sparkSpread, float lifeMult)
{
    CVector vec = TheCamera.GetPosition() - pos;
    float magSqr = vec.MagnitudeSqr();
    if (magSqr > FX_SPARKS_MAX_DIST * FX_SPARKS_MAX_DIST)
    {
        return;
    }

    if (magSqr > FX_SPARKS_HALF_RATE_DIST * FX_SPARKS_HALF_RATE_DIST && (CTimer::m_FrameCounter & 1))
    {
        return;
    }

    FxPrtMult_c fxMults(1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0.0f, lifeMult * 0.8f);

    CVector moveVec = vecMoveSpeed * CTimer::GetTimeStep();
    float vehSpeed;

    for (int32 j = 0; j < num; j++)
    {
        float d = 1.0f - (float)j / (float)num;

        CVector sparkDir = dir;
        sparkDir.x += CGeneral::GetRandomNumberInRange(-sparkSpread, sparkSpread);
        sparkDir.y += CGeneral::GetRandomNumberInRange(-sparkSpread, sparkSpread);
        sparkDir.z += CGeneral::GetRandomNumberInRange(-sparkSpread, sparkSpread);

        CVector vel = sparkDir * speed;

        CVector pos2 = pos - moveVec * d;

        if (useGravity)
        {
            g_fx.m_fxSysSpark->AddParticle(&pos2, &vel, d * 0.05f, &fxMults, -1.0f, 1.2f, 0.6f, false);
        }
        else
        {
            g_fx.m_fxSysSpark2->AddParticle(&pos2, &vel, d * 0.05f, &fxMults, -1.0f, 1.2f, 0.6f, false);
        }
    }
}

void Fx_c::AddTyreBurst(CVector &pos, CVector &dir)
{
    CVector vec = TheCamera.GetPosition() - pos;
    if (vec.MagnitudeSqr() > FX_MAX_DIST * FX_MAX_DIST)
    {
        return;
    }

    FxPrtMult_c fxMults(1.0f, 1.0f, 1.0f, 0.4f, 0.12f, 0.0f, 0.1f);

    for (int32 j = 0; j < 4; j++)
    {
        g_fx.m_fxSysSmoke2->AddParticle(&pos, &dir, j * 0.05f, &fxMults, -1.0f, 1.2f, 0.6f, false);
    }
}

void Fx_c::AddBulletImpact(CVector &pos, CVector &dir, int32 surfaceId, int32 num, float lightMult)
{
    int32 bulletFx = g_surfaceInfos.GetBulletFx(surfaceId);

    CVector vec = TheCamera.GetPosition() - pos;
    float magSqr = vec.MagnitudeSqr();

    if (bulletFx == BULLETFX_NONE || magSqr > FX_SPARKS_MAX_DIST * FX_SPARKS_MAX_DIST)
    {
        return;
    }

    switch (bulletFx)
    {
    case BULLETFX_SPARKS:
    {
        CVector vecMoveSpeed(0.0f, 0.0f, 0.0f);
        float sparkSpeed = 3.0f;
        AddSparks(pos, dir, sparkSpeed, num, vecMoveSpeed, true, 0.4f, 1.0f);

        FxPrtMult_c fxMultsSmoke(1.0f, 1.0f, 1.0f, 0.15f, 0.4f, 0.0f, 0.075f);

        int32 numLoops = 2;
        if (num >= 8)
        {
            fxMultsSmoke.m_alpha *= 2.0f;
            numLoops = 1;
        }

        for (int32 i = 0; i < numLoops; i++)
        {
            g_fx.m_fxSysSmoke2->AddParticle(&pos, &dir, 0.0f + i * 0.05f, &fxMultsSmoke, -1.0f, lightMult, 0.6f, false);
        }
        break;
    }
    case BULLETFX_SAND:
    case BULLETFX_DUST:
    {
        FxPrtMult_c fxMultsDust(0.81f, 0.67f, 0.57f, 0.15f, 0.4f, 0.0f, 0.3f);

        if (bulletFx == BULLETFX_DUST)
        {
            fxMultsDust.m_red = fxMultsDust.m_green = fxMultsDust.m_blue = 0.6f;
        }

        int32 numLoops = 4;
        if (num >= 8)
        {
            fxMultsDust.m_alpha *= 2.0f;
            numLoops = 2;
        }

        for (int32 i = 0; i < numLoops; i++)
        {
            CVector speed = dir * 0.3f;
            g_fx.m_fxSysSand->AddParticle(&pos, &speed, 0.0f + i * 0.05f, &fxMultsDust, -1.0f, lightMult, 0.6f, false);
        }
        break;
    }
    case BULLETFX_WOOD:
        AddWood(pos, dir, num * 0.5f, 1.0f);
        break;
    }
}

void Fx_c::AddPunchImpact(CVector &pos, CVector &dir, int32 num)
{
    CVector vec = TheCamera.GetPosition() - pos;
    if (vec.MagnitudeSqr() > FX_MAX_DIST * FX_MAX_DIST)
    {
        return;
    }

    FxPrtMult_c fxMults(1.0f, 1.0f, 1.0f, 0.4f, 0.1f, 0.0f, 0.1f);

    g_fx.m_fxSysSmoke2->AddParticle(&pos, &dir, 0.0f, &fxMults, -1.0f, 1.2f, 0.6f, false);
    g_fx.m_fxSysSmoke2->AddParticle(&pos, &dir, 0.05f, &fxMults, -1.0f, 1.2f, 0.6f, false);
}

void Fx_c::AddDebris(CVector &pos, RwRGBA &col, float sizeScale, int32 num)
{
    CVector vec = TheCamera.GetPosition() - pos;
    if (vec.MagnitudeSqr() > FX_MAX_DIST * FX_MAX_DIST)
    {
        return;
    }

    static int32 debrisId = 0;

    FxPrtMult_c fxMults;
    fxMults.m_red = col.red / 255.0f;
    fxMults.m_green = col.green / 255.0f;
    fxMults.m_blue = col.blue / 255.0f;
    fxMults.m_alpha = col.alpha / 255.0f;
    fxMults.m_size = sizeScale;
    fxMults.m_rot = 0.5f + (rand() % 10000) * 0.0001f * (1.0f - 0.5f);
    fxMults.m_life = 0.2f;

    for (int32 i = 0; i < num; i++)
    {
        CVector vel;
        vel.x = CGeneral::GetRandomNumberInRange(-0.25f, 0.25f) * 20.0f;
        vel.y = CGeneral::GetRandomNumberInRange(-0.25f, 0.25f) * 20.0f;
        vel.z = CGeneral::GetRandomNumberInRange(0.1f, 0.25f) * 20.0f;

        g_fx.m_fxSysDebris->EnablePrim(0, false);
        g_fx.m_fxSysDebris->EnablePrim(1, false);
        g_fx.m_fxSysDebris->EnablePrim(2, false);
        g_fx.m_fxSysDebris->EnablePrim(3, false);
        g_fx.m_fxSysDebris->EnablePrim(debrisId, true);

        g_fx.m_fxSysDebris->AddParticle(&pos, &vel, 0.0f, &fxMults, -1.0f, 1.2f, 0.6f, false);

        debrisId = (debrisId + 1) & 3;
    }
}

void Fx_c::AddGlass(CVector &pos, RwRGBA &col, float sizeScale, int32 num)
{
    CVector vec = TheCamera.GetPosition() - pos;
    if (vec.MagnitudeSqr() > FX_MAX_DIST * FX_MAX_DIST)
    {
        return;
    }

    FxPrtMult_c fxMults;
    fxMults.m_red = col.red / 255.0f;
    fxMults.m_green = col.green / 255.0f;
    fxMults.m_blue = col.blue / 255.0f;
    fxMults.m_alpha = col.alpha / 255.0f;
    fxMults.m_size = sizeScale;
    fxMults.m_rot = 0.5f + (rand() % 10000) * 0.0001f * (1.0f - 0.5f);
    fxMults.m_life = 0.2f;

    for (int32 i = 0; i < num; i++)
    {
        CVector vel;
        vel.x = CGeneral::GetRandomNumberInRange(-0.25f, 0.25f) * 20.0f;
        vel.y = CGeneral::GetRandomNumberInRange(-0.25f, 0.25f) * 20.0f;
        vel.z = CGeneral::GetRandomNumberInRange(0.1f, 0.25f) * 20.0f;

        g_fx.m_fxSysGlass->AddParticle(&pos, &vel, 0.0f, &fxMults, -1.0f, 1.2f, 0.6f, false);
    }
}

void Fx_c::AddWheelSpray(CVehicle *pVeh, CVector pos, bool8 bWheelsSpinning, bool8 bInWater, float lightMult)
{
    CVehicle *pPlayerVehicle = FindPlayerVehicle(-1, false);

    CVector vec = TheCamera.GetPosition() - pos;
    float distSqr = vec.MagnitudeSqr();

    if (distSqr <= FX_MAX_DIST * FX_MAX_DIST)
    {
        if (distSqr > FX_QUARTER_RATE_DIST * FX_QUARTER_RATE_DIST)
        {
            if ((CTimer::m_FrameCounter + pVeh->GetModelIndex()) & 3)
            {
                return;
            }
        }
        else if (pPlayerVehicle == NULL || distSqr > FX_HALF_RATE_DIST * FX_HALF_RATE_DIST)
        {
            if ((CTimer::m_FrameCounter + pVeh->GetModelIndex()) & 1)
            {
                return;
            }
        }

        float fSpeed = CMaths::Abs(pVeh->m_vecMoveSpeed.Magnitude());

        if (bWheelsSpinning || fSpeed > 0.01f)
        {
            FxPrtMult_c fxMults(1.0f, 1.0f, 1.0f, 0.05f, 0.0f, 1.0f, 0.0f);

            float absGasPedal;
            float ratio;

            if (bWheelsSpinning)
            {
                ratio = 1.0f;
            }
            else
            {
                ratio = pVeh->m_vecMoveSpeed.Magnitude() * 2.0f > 1.0f ? 1.0f : pVeh->m_vecMoveSpeed.Magnitude() * 2.0f;
            }

            fxMults.m_alpha = bInWater ? 0.2f : 0.15f;
            fxMults.m_alpha += fxMults.m_alpha * ratio;

            fxMults.m_life = 0.08f;
            fxMults.m_size = 0.2f + ratio * 0.2f;

            float variance = 10.0f + ratio * 10.0f;
            RwV3d vel = pVeh->m_vecMoveSpeed * CGeneral::GetRandomNumberInRange(30.0f - variance, 30.0f + variance);

            float particlesPerMeter = 1.0f;
            CVector moveVec = pVeh->m_vecMoveSpeed * CTimer::GetTimeStep();
            float vehSpeed = moveVec.Magnitude();
            int32 numParticles = vehSpeed * particlesPerMeter;
            numParticles = numParticles > 1 ? numParticles : 1;

            for (int32 i = 0; i < numParticles; i++)
            {
                RwV3d pos2 = pos - pVeh->m_vecMoveSpeed / (float)numParticles * (float)i * CTimer::GetTimeStep() +
                             CVector(0.0f, 0.0f, 0.25f);
                RwV3d vel2 = vel;

                vel2.z += ratio * CGeneral::GetRandomNumberInRange(1.0f, 2.0f);

                g_fx.m_fxSysBoatSplash->AddParticle(&pos2, &vel2, 0.0f, &fxMults, -1.0f, lightMult, 0.6f, false);
            }
        }
    }
}

void Fx_c::AddWheelGrass(CVehicle *pVeh, CVector pos, bool8 bWheelsSpinning, float lightMult)
{
    if (pVeh->pDriver != FindPlayerPed(0) && pVeh->pDriver != FindPlayerPed(1))
    {
        return;
    }

    CVehicle *pPlayerVehicle = FindPlayerVehicle(-1, false);

    CVector vec = TheCamera.GetPosition() - pos;
    float distSqr = vec.MagnitudeSqr();

    if (distSqr <= FX_MAX_DIST * FX_MAX_DIST)
    {
        if (distSqr > FX_QUARTER_RATE_DIST * FX_QUARTER_RATE_DIST)
        {
            if ((CTimer::m_FrameCounter + pVeh->GetModelIndex()) & 3)
            {
                return;
            }
        }
        else if (pPlayerVehicle == NULL || distSqr > FX_HALF_RATE_DIST * FX_HALF_RATE_DIST)
        {
            if ((CTimer::m_FrameCounter + pVeh->GetModelIndex()) & 1)
            {
                return;
            }
        }

        FxPrtMult_c fxMults(0.03f, 0.09f, 0.03f, 1.0f, 0.0f, 0.0f, 0.05f);

        for (int32 i = 0; i < 3; i++)
        {
            fxMults.m_size = CGeneral::GetRandomNumberInRange(0.03f, 0.06f);

            RwV3d vel;
            vel.x = CGeneral::GetRandomNumberInRange(0.0f, pVeh->m_vecMoveSpeed.x * -1.5f);
            vel.y = CGeneral::GetRandomNumberInRange(0.0f, pVeh->m_vecMoveSpeed.y * -1.5f);
            vel.z = CGeneral::GetRandomNumberInRange(2.0f, 3.5f);

            RwV3d pos2 = pos;
            pos2.x += CGeneral::GetRandomNumberInRange(-0.2f, 0.2f);
            pos2.y += CGeneral::GetRandomNumberInRange(-0.2f, 0.2f);

            g_fx.m_fxSysWheelDirt->AddParticle(&pos2, &vel, 0.0f, &fxMults, -1.0f, lightMult, 0.6f, false);
        }
    }
}

void Fx_c::AddWheelGravel(CVehicle *pVeh, CVector pos, bool8 bWheelsSpinning, float lightMult)
{
    if (pVeh->pDriver != FindPlayerPed(0) && pVeh->pDriver != FindPlayerPed(1))
    {
        return;
    }

    CVehicle *pPlayerVehicle = FindPlayerVehicle(-1, false);

    CVector vec = TheCamera.GetPosition() - pos;
    float distSqr = vec.MagnitudeSqr();

    if (distSqr <= FX_MAX_DIST * FX_MAX_DIST)
    {
        if (distSqr > FX_QUARTER_RATE_DIST * FX_QUARTER_RATE_DIST)
        {
            if ((CTimer::m_FrameCounter + pVeh->GetModelIndex()) & 3)
            {
                return;
            }
        }
        else if (pPlayerVehicle == NULL || distSqr > FX_HALF_RATE_DIST * FX_HALF_RATE_DIST)
        {
            if ((CTimer::m_FrameCounter + pVeh->GetModelIndex()) & 1)
            {
                return;
            }
        }

        FxPrtMult_c fxMults(0.25f, 0.25f, 0.25f, 1.0f, 0.0f, 0.0f, 0.05f);

        for (int32 i = 0; i < 3; i++)
        {
            fxMults.m_size = CGeneral::GetRandomNumberInRange(0.03f, 0.06f);

            RwV3d vel;
            vel.x = CGeneral::GetRandomNumberInRange(0.0f, pVeh->m_vecMoveSpeed.x * -1.5f);
            vel.y = CGeneral::GetRandomNumberInRange(0.0f, pVeh->m_vecMoveSpeed.y * -1.5f);
            vel.z = CGeneral::GetRandomNumberInRange(2.0f, 3.5f);

            RwV3d pos2 = pos;
            pos2.x += CGeneral::GetRandomNumberInRange(-0.2f, 0.2f);
            pos2.y += CGeneral::GetRandomNumberInRange(-0.2f, 0.2f);

            g_fx.m_fxSysWheelDirt->AddParticle(&pos2, &vel, 0.0f, &fxMults, -1.0f, lightMult, 0.6f, false);
        }
    }
}

void Fx_c::AddWheelMud(CVehicle *pVeh, CVector pos, bool8 bWheelsSpinning, float lightMult)
{
    if (pVeh->pDriver != FindPlayerPed(0) && pVeh->pDriver != FindPlayerPed(1))
    {
        return;
    }

    CVehicle *pPlayerVehicle = FindPlayerVehicle(-1, false);

    CVector vec = TheCamera.GetPosition() - pos;
    float distSqr = vec.MagnitudeSqr();

    if (distSqr <= FX_MAX_DIST * FX_MAX_DIST)
    {
        if (distSqr > FX_QUARTER_RATE_DIST * FX_QUARTER_RATE_DIST)
        {
            if ((CTimer::m_FrameCounter + pVeh->GetModelIndex()) & 3)
            {
                return;
            }
        }
        else if (pPlayerVehicle == NULL || distSqr > FX_HALF_RATE_DIST * FX_HALF_RATE_DIST)
        {
            if ((CTimer::m_FrameCounter + pVeh->GetModelIndex()) & 1)
            {
                return;
            }
        }

        FxPrtMult_c fxMults(0.25f, 0.12f, 0.06f, 1.0f, 0.0f, 0.0f, 0.05f);

        for (int32 i = 0; i < 3; i++)
        {
            fxMults.m_size = CGeneral::GetRandomNumberInRange(0.03f, 0.06f);

            RwV3d vel;
            vel.x = CGeneral::GetRandomNumberInRange(0.0f, pVeh->m_vecMoveSpeed.x * -1.5f);
            vel.y = CGeneral::GetRandomNumberInRange(0.0f, pVeh->m_vecMoveSpeed.y * -1.5f);
            vel.z = CGeneral::GetRandomNumberInRange(2.0f, 3.5f);

            RwV3d pos2 = pos;
            pos2.x += CGeneral::GetRandomNumberInRange(-0.2f, 0.2f);
            pos2.y += CGeneral::GetRandomNumberInRange(-0.2f, 0.2f);

            g_fx.m_fxSysWheelDirt->AddParticle(&pos2, &vel, 0.0f, &fxMults, -1.0f, lightMult, 0.6f, false);
        }
    }
}

void Fx_c::AddWheelSand(CVehicle *pVeh, CVector pos, bool8 bWheelsSpinning, float lightMult)
{
    CVehicle *pPlayerVehicle = FindPlayerVehicle(-1, false);

    CVector vec = TheCamera.GetPosition() - pos;
    float distSqr = vec.MagnitudeSqr();

    if (distSqr <= FX_MAX_DIST * FX_MAX_DIST)
    {
        if (GetFxQuality() >= FX_QUALITY_MEDIUM)
        {
            if ((CTimer::m_FrameCounter + pVeh->GetModelIndex()) & 1)
            {
                return;
            }

            if (distSqr > FX_HALF_RATE_DIST * FX_HALF_RATE_DIST || pPlayerVehicle == NULL)
            {
                if ((CTimer::m_FrameCounter + pVeh->GetModelIndex()) & 3)
                {
                    return;
                }
            }
        }
        else if (GetFxQuality() == FX_QUALITY_LOW)
        {
            if ((CTimer::m_FrameCounter + pVeh->GetModelIndex()) & 3)
            {
                return;
            }

            if (distSqr > FX_HALF_RATE_DIST * FX_HALF_RATE_DIST || pPlayerVehicle == NULL)
            {
                if ((CTimer::m_FrameCounter + pVeh->GetModelIndex()) & 7)
                {
                    return;
                }
            }
        }

        FxPrtMult_c fxMults(0.81f, 0.67f, 0.57f, 0.5f, 1.0f, 0.0f, 0.0f);

        float absGasPedal = CMaths::Abs(pVeh->m_fGasPedal);
        float ratio;

        if (bWheelsSpinning)
        {
            ratio = 1.0f;
        }
        else
        {
            ratio = pVeh->m_vecMoveSpeed.Magnitude() * 2.0f > 1.0f ? 1.0f : pVeh->m_vecMoveSpeed.Magnitude() * 2.0f;
        }

        fxMults.m_life = 0.1f + ratio * 0.1f;
        fxMults.m_size = 0.1f + ratio * 0.9f;

        float particlesPerMeter = 2.0f;
        switch (pVeh->GetVehicleType())
        {
        case VEHICLE_TYPE_QUADBIKE:
        case VEHICLE_TYPE_BIKE:
            fxMults.m_size *= 0.5f;
            break;
        case VEHICLE_TYPE_BMX:
            fxMults.m_size *= 0.25f;
            break;
        default:
            particlesPerMeter = 1.5f;
            fxMults.m_size *= 0.7f;
            break;
        }

        CVector moveVec = pVeh->m_vecMoveSpeed * CTimer::GetTimeStep();
        float vehSpeed = moveVec.Magnitude();
        int32 numParticles = particlesPerMeter * vehSpeed;
        numParticles = numParticles > 1 ? numParticles : 1;

        for (int32 i = 0; i < numParticles; i++)
        {
            RwV3d vel;
            vel.x = CGeneral::GetRandomNumberInRange(0.0f, absGasPedal * pVeh->m_vecMoveSpeed.x * -40.0f);
            vel.y = CGeneral::GetRandomNumberInRange(0.0f, absGasPedal * pVeh->m_vecMoveSpeed.y * -40.0f);
            vel.z = CGeneral::GetRandomNumberInRange(0.2f, ratio + 0.8f);

            CVector pos2 = pos - moveVec * (1.0f - (float)i / (float)numParticles);

            g_fx.m_fxSysSand->AddParticle(&pos2, &vel, 0.0f, &fxMults, -1.0f, lightMult, 0.7f, false);
        }
    }
}

void Fx_c::AddWheelDust(CVehicle *pVeh, CVector pos, bool8 bWheelsSpinning, float lightMult)
{
    CVehicle *pPlayerVehicle = FindPlayerVehicle(-1, false);

    CVector vec = TheCamera.GetPosition() - pos;
    float distSqr = vec.MagnitudeSqr();

    if (distSqr <= FX_MAX_DIST * FX_MAX_DIST)
    {
        if (GetFxQuality() >= FX_QUALITY_MEDIUM)
        {
            if ((CTimer::m_FrameCounter + pVeh->GetModelIndex()) & 1)
            {
                return;
            }

            if (distSqr > FX_HALF_RATE_DIST * FX_HALF_RATE_DIST || pPlayerVehicle == NULL)
            {
                if ((CTimer::m_FrameCounter + pVeh->GetModelIndex()) & 3)
                {
                    return;
                }
            }
        }
        else if (GetFxQuality() == FX_QUALITY_LOW)
        {
            if ((CTimer::m_FrameCounter + pVeh->GetModelIndex()) & 3)
            {
                return;
            }

            if (distSqr > FX_HALF_RATE_DIST * FX_HALF_RATE_DIST || pPlayerVehicle == NULL)
            {
                if ((CTimer::m_FrameCounter + pVeh->GetModelIndex()) & 7)
                {
                    return;
                }
            }
        }

        FxPrtMult_c fxMults(0.51f, 0.44f, 0.31f, 0.5f, 1.0f, 0.0f, 0.0f);

        float absGasPedal = CMaths::Abs(pVeh->m_fGasPedal);
        float ratio;

        if (bWheelsSpinning)
        {
            ratio = 1.0f;
        }
        else
        {
            ratio = pVeh->m_vecMoveSpeed.Magnitude() * 2.0f > 1.0f ? 1.0f : pVeh->m_vecMoveSpeed.Magnitude() * 2.0f;
        }

        fxMults.m_life = 0.1f + ratio * 0.05f;
        fxMults.m_size = 0.1f + ratio * 0.9f;

        float particlesPerMeter = 2.0f;
        switch (pVeh->GetVehicleType())
        {
        case VEHICLE_TYPE_QUADBIKE:
        case VEHICLE_TYPE_BIKE:
            fxMults.m_size *= 0.5f;
            break;
        case VEHICLE_TYPE_BMX:
            fxMults.m_size *= 0.25f;
            break;
        default:
            particlesPerMeter = 1.5f;
            fxMults.m_size *= 0.7f;
            break;
        }

        CVector moveVec = pVeh->m_vecMoveSpeed * CTimer::GetTimeStep();
        float vehSpeed = moveVec.Magnitude();
        int32 numParticles = particlesPerMeter * vehSpeed;
        numParticles = numParticles > 1 ? numParticles : 1;

        for (int32 i = 0; i < numParticles; i++)
        {
            RwV3d vel;
            vel.x = CGeneral::GetRandomNumberInRange(0.0f, absGasPedal * pVeh->m_vecMoveSpeed.x * -40.0f);
            vel.y = CGeneral::GetRandomNumberInRange(0.0f, absGasPedal * pVeh->m_vecMoveSpeed.y * -40.0f);
            vel.z = CGeneral::GetRandomNumberInRange(0.2f, ratio + 0.8f);

            CVector pos2 = pos - moveVec * (1.0f - (float)i / (float)numParticles);

            g_fx.m_fxSysSand->AddParticle(&pos2, &vel, 0.0f, &fxMults, -1.0f, lightMult, 0.7f, false);
        }
    }
}

void Fx_c::TriggerWaterHydrant(CVector &pos)
{
    CVector vec = TheCamera.GetPosition() - pos;
    if (vec.MagnitudeSqr() > FX_MAX_DIST * FX_MAX_DIST)
    {
        return;
    }

    FxSystem_c *fxSysPtr = g_fxMan.CreateFxSystem("water_hydrant", &pos, NULL, false);
    if (fxSysPtr)
    {
        fxSysPtr->PlayAndKill();
    }
}

void Fx_c::TriggerGunshot(CEntity *pEntity, CVector &pos, CVector &dir, bool bDoFlash)
{
    CVector vec = TheCamera.GetPosition() - pos;
    if (vec.MagnitudeSqr() > FX_MAX_DIST * FX_MAX_DIST)
    {
        return;
    }

    RwV3d offset;
    RwMatrix *pMatrix;
    RwMatrix *pAimMat = NULL;

    if (pEntity)
    {
        offset = pos - pEntity->GetPosition();
        offset = Multiply3x3(CVector(offset), pEntity->GetMatrix());
        pMatrix = pEntity->GetRwMatrix();
    }
    else
    {
        pAimMat = g_fxMan.FxRwMatrixCreate();
        CreateMatFromVec(pAimMat, &pos, &dir);
        pMatrix = pAimMat;
        offset.x = offset.y = offset.z = 0.0f;
    }

    FxSystem_c *fxSysPtr;

    if (pMatrix)
    {
        if (bDoFlash)
        {
            fxSysPtr = g_fxMan.CreateFxSystem("gunflash", &offset, pMatrix, false);
            if (fxSysPtr)
            {
                if (pEntity == NULL)
                {
                    fxSysPtr->CopyParentMatrix();
                }

                fxSysPtr->PlayAndKill();
            }
        }

        fxSysPtr = g_fxMan.CreateFxSystem("gunsmoke", &offset, pMatrix, false);
        if (fxSysPtr)
        {
            if (pEntity == NULL)
            {
                fxSysPtr->CopyParentMatrix();
            }

            fxSysPtr->PlayAndKill();
        }

        if (pAimMat)
        {
            g_fxMan.FxRwMatrixDestroy(pAimMat);
        }
    }
}

void Fx_c::TriggerTankFire(CVector &pos, CVector &dir)
{
    CVector vec = TheCamera.GetPosition() - pos;
    if (vec.MagnitudeSqr() > FX_MAX_DIST * FX_MAX_DIST)
    {
        return;
    }

    RwMatrix *pAimMat = g_fxMan.FxRwMatrixCreate();
    CreateMatFromVec(pAimMat, &pos, &dir);

    RwV3d offset = {0.0f, 0.0f, 0.0f};

    FxSystem_c *fxSysPtr = g_fxMan.CreateFxSystem("tank_fire", &offset, pAimMat, false);
    if (fxSysPtr)
    {
        fxSysPtr->CopyParentMatrix();
        fxSysPtr->PlayAndKill();
    }

    g_fxMan.FxRwMatrixDestroy(pAimMat);
}

void Fx_c::TriggerWaterSplash(CVector &pos)
{
    CVector vec = TheCamera.GetPosition() - pos;
    if (vec.MagnitudeSqr() > FX_MAX_DIST * FX_MAX_DIST)
    {
        return;
    }

    FxSystem_c *fxSysPtr = g_fxMan.CreateFxSystem("water_splash_big", &pos, NULL, false);
    if (fxSysPtr)
    {
        fxSysPtr->PlayAndKill();
    }
}

void Fx_c::TriggerBulletSplash(CVector &pos)
{
    CVector vec = TheCamera.GetPosition() - pos;
    if (vec.MagnitudeSqr() > FX_MAX_DIST * FX_MAX_DIST)
    {
        return;
    }

    FxSystem_c *fxSysPtr = g_fxMan.CreateFxSystem("water_splash", &pos, NULL, false);
    if (fxSysPtr)
    {
        fxSysPtr->PlayAndKill();
    }
}

void Fx_c::TriggerFootSplash(CVector &pos)
{
    CVector vec = TheCamera.GetPosition() - pos;
    if (vec.MagnitudeSqr() > FX_MAX_DIST * FX_MAX_DIST)
    {
        return;
    }

    FxSystem_c *fxSysPtr = g_fxMan.CreateFxSystem("water_splsh_sml", &pos, NULL, false);
    if (fxSysPtr)
    {
        fxSysPtr->PlayAndKill();
    }
}

void Fx_c::CreateMatFromVec(RwMatrix *resMat, CVector *pos, CVector *dir)
{
    RwV3d randVec;
    randVec.x = 0.0f;
    randVec.y = 0.0f;
    randVec.z = -1.0f;
    if (*dir == randVec)
    {
        randVec.x = 0.0f;
        randVec.y = 1.0f;
        randVec.z = 0.0f;
    }

    RwMatrixSetIdentityMacro(resMat);
    resMat->pos = *pos;
    resMat->up.x = dir->x;
    resMat->up.y = dir->y;
    resMat->up.z = dir->z;
    RwV3dNormalize(RwMatrixGetUp(resMat), RwMatrixGetUp(resMat));
    RwV3dCrossProduct(RwMatrixGetRight(resMat), &randVec, RwMatrixGetUp(resMat));
    RwV3dCrossProduct(RwMatrixGetAt(resMat), RwMatrixGetRight(resMat), RwMatrixGetUp(resMat));
    RwMatrixUpdate(resMat);
}

void Fx_c::SetFxQuality(FxQuality_e fxQuality)
{
    m_fxQuality = fxQuality;
}

FxQuality_e Fx_c::GetFxQuality()
{
    return m_fxQuality;
}

void Fx_c::InitEntitySystems()
{
}

void Fx_c::ExitEntitySystems()
{
    FxEntitySystem_c *fxEntityPtr = (FxEntitySystem_c *)m_entityFxList.GetHead();
    while (fxEntityPtr)
    {
        FxEntitySystem_c *fxEntityPtrNext = (FxEntitySystem_c *)m_entityFxList.GetNext(fxEntityPtr);

        m_entityFxList.RemoveItem(fxEntityPtr);

        g_fxMan.DestroyFxSystem(fxEntityPtr->pFxSys);
        delete fxEntityPtr;

        fxEntityPtr = fxEntityPtrNext;
    }
}

void Fx_c::CreateEntityFx(CEntity *pEntity, char *bpName, RwV3d *offsetPos, RwMatrix *parentMat)
{
    FxSystem_c *fxSysPtr = g_fxMan.CreateFxSystem(bpName, offsetPos, parentMat, true);

    if (fxSysPtr)
    {
        FxEntitySystem_c *fxEntitySysPtr = new FxEntitySystem_c;

        fxEntitySysPtr->pFxSys = fxSysPtr;
        fxEntitySysPtr->pEntity = pEntity;

        m_entityFxList.AddItem(fxEntitySysPtr);

        fxEntitySysPtr->pFxSys->Play();
    }
}

void Fx_c::DestroyEntityFx(CEntity *pEntity)
{
    FxEntitySystem_c *fxEntityPtr = (FxEntitySystem_c *)m_entityFxList.GetHead();
    while (fxEntityPtr)
    {
        FxEntitySystem_c *fxEntityPtrNext = (FxEntitySystem_c *)m_entityFxList.GetNext(fxEntityPtr);

        if (fxEntityPtr->pEntity == pEntity)
        {
            m_entityFxList.RemoveItem(fxEntityPtr);

            fxEntityPtr->pFxSys->Kill();
            delete fxEntityPtr;
        }

        fxEntityPtr = fxEntityPtrNext;
    }
}
