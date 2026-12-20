#include "explosion.h"
#include "../Audio/AEExplosionAudioEntity.h"
#include "../Audio/PC/GameAudioEvents.h"
#include "../Control/gamelogic.h"
#include "../Core/Camera.h"
#include "../Core/Crime.h"
#include "../Core/Fire.h"
#include "../Core/General.h"
#include "../Core/Haptics.h"
#include "../Core/Pad.h"
#include "../Core/Stats.h"
#include "../Core/Timer.h"
#include "../Core/World.h"
#include "../Core/player.h"
#include "../Collision/ColPoint.h"
#include "../Effects/fxManager.h"
#include "../Effects/fxSystem.h"
#include "../Maths/Maths.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Peds/Ped.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/PedType.h"
#include "../Peds/PlayerPed.h"
#include "../Renderer/Shadows.h"
#include "../Renderer/color.h"
#include "../Renderer/pointlights.h"
#include "../Vehicles/Vehicle.h"
#include "../Vehicles/WaterLevel.h"

// name ours, not the original's (unconfirmed)
#define MAX_EXPLOSIONS 16
#define EXPLOSION_TIME_MS 750  // how long an explosion lasts after its delay, by type
#define MOLOTOV_EXPLOSION_TIME_MS 3000
#define CAR_EXPLOSION_TIME_MS 4250
#define BOAT_HELI_EXPLOSION_TIME_MS 3000
#define EXPLOSION_FIRE_TIME_MS 7000.0f  // the fires an explosion starts, before a random 0.8 to 1.2 scale
#define EXPLOSION_SHADOW_TIME_MS 30000
#define EXPLOSION_PAD_SHAKE_DURATION 300  // CPad::StartShake_Distance's duration and frequency
#define EXPLOSION_PAD_SHAKE_FREQUENCY 128

CAEExplosionAudioEntity CExplosion::m_ExplosionAudioEntity;
static CExplosion gaExplosion[MAX_EXPLOSIONS];

void CExplosion::Initialise()
{
    ClearAllExplosions();
}

void CExplosion::ClearAllExplosions()
{
    for (int32 i = 0; i < MAX_EXPLOSIONS; i++)
    {
        gaExplosion[i].m_eExplosionType = EXP_TYPE_GRENADE;
        gaExplosion[i].m_vecExplosionPosition = CVector(0.0f, 0.0f, 0.0f);
        gaExplosion[i].m_fExplosionRadius = 1.0f;
        gaExplosion[i].m_fExplosionForce = 0.0f;
        gaExplosion[i].m_fExplosionPropagationRate = 0.0f;
        gaExplosion[i].m_fGroundZ = 0.0f;
        gaExplosion[i].m_pEntExplosionOwner = NULL;
        gaExplosion[i].m_pExplodingEntity = NULL;
        gaExplosion[i].m_TimeExpires = 0.0f;
        gaExplosion[i].m_cExplosionActive = 0;
        gaExplosion[i].m_ParticleTimer = 0.0f;
        gaExplosion[i].m_bMakeSound = true;
        gaExplosion[i].m_fuelTime = 0;

        // original bug: the inner `i` shadows the outer one, so each pass clears fuel jet i of explosion i (the
        // first three explosions' diagonal) instead of the three jets of this explosion
        for (int32 i = 0; i < 3; i++)
        {
            gaExplosion[i].m_fuelDir[i] = CVector(0.0f, 0.0f, 0.0f);
            gaExplosion[i].m_fuelOffsetDist[i] = 0.0f;
            gaExplosion[i].m_fuelSpeed[i] = 0.0f;
        }
    }
}

void CExplosion::Shutdown()
{
}

UInt8 CExplosion::GetExplosionActiveCounter(UInt8 i)
{
    return gaExplosion[i].m_nTriggerExplosionSfx;
}

void CExplosion::ResetExplosionActiveCounter(UInt8 i)
{
    gaExplosion[i].m_nTriggerExplosionSfx = 0;
}

Bool8 CExplosion::DoesExplosionMakeSound(UInt8 i)
{
    return gaExplosion[i].m_bMakeSound;
}

eExplosionType CExplosion::GetExplosionType(UInt8 i)
{
    return gaExplosion[i].m_eExplosionType;
}

CVector &CExplosion::GetExplosionPosition(UInt8 i)
{
    return gaExplosion[i].m_vecExplosionPosition;
}

bool CExplosion::AddExplosion(CEntity *pExplodingEntity, CEntity *pEntExplosionOwner, eExplosionType ExplosionType,
                              CVector vecExplosionPosition, uint32 ActivationDelay, bool8 bMakeSound, float fCamShake,
                              bool8 noDamage)
{
    bool bExplosionFumbled = false;
    bool bFoundGround;
    float WaterZ;

    const CRGBA dummyColor(0, 0, 0, 0);
    const CRGBA explosionColor(160, 160, 160, 255);

    if (pEntExplosionOwner == FindPlayerPed(-1))
    {
        CWorld::Players[CWorld::PlayerInFocus].HavocCaused += 5;
        CWorld::Players[CWorld::PlayerInFocus].CurrentChaseValue += 7.0f;
    }

    // original bug: tests the slot before the bound, so a full table reads gaExplosion[16]
    int32 I = 0;
    while (gaExplosion[I].m_cExplosionActive && I < MAX_EXPLOSIONS)
    {
        I++;
    }

    if (I == MAX_EXPLOSIONS)
        return false;

    CExplosion *pExplosion = &gaExplosion[I];

    pExplosion->m_eExplosionType = ExplosionType;
    pExplosion->m_vecExplosionPosition = vecExplosionPosition;
    pExplosion->m_fExplosionRadius = 1.0f;
    pExplosion->m_fExplosionForce = 0.0f;
    pExplosion->m_fGroundZ = 0.0f;
    pExplosion->m_DamagePercentage = 1.0f;

    TIDYREF(pExplosion->m_pEntExplosionOwner, &pExplosion->m_pEntExplosionOwner);
    pExplosion->m_pEntExplosionOwner = pEntExplosionOwner;
    if (pEntExplosionOwner)
        REGREF(pEntExplosionOwner, &pExplosion->m_pEntExplosionOwner);

    TIDYREF(pExplosion->m_pExplodingEntity, &pExplosion->m_pExplodingEntity);
    pExplosion->m_pExplodingEntity = pExplodingEntity;
    if (pExplodingEntity)
        REGREF(pExplodingEntity, &pExplosion->m_pExplodingEntity);

    pExplosion->m_cExplosionActive = 1;
    pExplosion->m_nTriggerExplosionSfx = true;

    pExplosion->m_bMakeSound = bMakeSound;

    pExplosion->m_fuelTime = 0;
    for (int32 i = 0; i < 3; i++)
    {
        if (i == 0 || CGeneral::GetRandomTrueFalse())
        {
            pExplosion->m_fuelDir[i].x = CGeneral::GetRandomNumberInRange(-1.0f, 1.0f);
            pExplosion->m_fuelDir[i].y = CGeneral::GetRandomNumberInRange(-1.0f, 1.0f);
            pExplosion->m_fuelDir[i].z = CGeneral::GetRandomNumberInRange(0.2f, 1.0f);
            pExplosion->m_fuelOffsetDist[i] = CGeneral::GetRandomNumberInRange(0.5f, 2.0f);
            pExplosion->m_fuelSpeed[i] = CGeneral::GetRandomNumberInRange(20.0f, 30.0f);
        }
        else
            pExplosion->m_fuelOffsetDist[i] = 0.0f;
    }

    if (ActivationDelay)
        pExplosion->m_ActivationTime = CTimer::GetTimeInMilliseconds() + ActivationDelay;
    else
        pExplosion->m_ActivationTime = 0;

    switch (ExplosionType)
    {
    case EXP_TYPE_GRENADE:
    {
        if (noDamage)
        {
            pExplosion->m_fExplosionRadius = 0.0f;
            pExplosion->m_fExplosionForce = 0.0f;
        }
        else
        {
            pExplosion->m_fExplosionRadius = 9.0f;
            pExplosion->m_fExplosionForce = 300.0f;
        }
        pExplosion->m_TimeExpires = CTimer::GetTimeInMilliseconds() + ActivationDelay + EXPLOSION_TIME_MS;
        pExplosion->m_fExplosionPropagationRate = 0.5f;

        FxSystem_c *fxSysPtr = NULL;
        if (pExplodingEntity)
        {
            RwMatrix *pParentMat = pExplodingEntity->GetRwMatrix();
            if (pParentMat)
            {
                CVector fxOffset = vecExplosionPosition - pExplodingEntity->GetPosition();
                fxSysPtr = g_fxMan.CreateFxSystem("explosion_small", &fxOffset, pParentMat, false);
            }
        }
        else
            fxSysPtr = g_fxMan.CreateFxSystem("explosion_small", &vecExplosionPosition, NULL, false);

        if (fxSysPtr)
        {
            if (pExplosion->m_bMakeSound)
                m_ExplosionAudioEntity.AddAudioEvent(AUDIO_EVENT_EXPLOSION, pExplosion->m_vecExplosionPosition, 0.0f);
            fxSysPtr->PlayAndKill();
        }
        break;
    }
    case EXP_TYPE_MOLOTOV:
    {
        if (noDamage)
        {
            pExplosion->m_fExplosionRadius = 0.0f;
            pExplosion->m_fExplosionForce = 0.0f;
        }
        else
        {
            pExplosion->m_fExplosionRadius = 6.0f;
            pExplosion->m_fExplosionForce = 0.0f;
        }
        pExplosion->m_TimeExpires = CTimer::GetTimeInMilliseconds() + ActivationDelay + MOLOTOV_EXPLOSION_TIME_MS;
        pExplosion->m_fExplosionPropagationRate = 0.5f;

        float TempZ = CWorld::FindGroundZFor3DCoord(vecExplosionPosition.x, vecExplosionPosition.y,
                                                    vecExplosionPosition.z + 3.0f, &bFoundGround, NULL);
        if (bFoundGround)
            vecExplosionPosition.z = TempZ;

        if (CWaterLevel::GetWaterLevelNoWaves(vecExplosionPosition.x, vecExplosionPosition.y, vecExplosionPosition.z,
                                              &WaterZ, NULL, NULL) == true &&
            vecExplosionPosition.z < WaterZ)
            bExplosionFumbled = true;
        else
        {
            FxSystem_c *fxSysPtr = NULL;
            if (pExplodingEntity)
            {
                RwMatrix *pParentMat = pExplodingEntity->GetRwMatrix();
                if (pParentMat)
                {
                    CVector fxOffset = vecExplosionPosition - pExplodingEntity->GetPosition();
                    fxSysPtr = g_fxMan.CreateFxSystem("explosion_molotov", &fxOffset, pParentMat, false);
                }
            }
            else
                fxSysPtr = g_fxMan.CreateFxSystem("explosion_molotov", &vecExplosionPosition, NULL, false);

            if (fxSysPtr)
            {
                if (pExplosion->m_bMakeSound)
                    m_ExplosionAudioEntity.AddAudioEvent(AUDIO_EVENT_EXPLOSION, pExplosion->m_vecExplosionPosition,
                                                         -36.0f);
                fxSysPtr->PlayAndKill();
            }
        }
        break;
    }
    case EXP_TYPE_ROCKET:
    case EXP_TYPE_ROCKET_WEAK:
    {
        if (noDamage)
        {
            pExplosion->m_fExplosionRadius = 0.0f;
            pExplosion->m_fExplosionForce = 0.0f;
        }
        else
        {
            pExplosion->m_fExplosionRadius = 10.0f;
            pExplosion->m_fExplosionForce = 300.0f;
        }
        pExplosion->m_TimeExpires = CTimer::GetTimeInMilliseconds() + ActivationDelay + EXPLOSION_TIME_MS;
        pExplosion->m_fExplosionPropagationRate = 0.5f;

        if (ExplosionType == EXP_TYPE_ROCKET_WEAK)
        {
            pExplosion->m_fExplosionForce = 200.0f;
            pExplosion->m_DamagePercentage = 0.2f;
        }

        FxSystem_c *fxSysPtr = NULL;
        if (pExplodingEntity)
        {
            RwMatrix *pParentMat = pExplodingEntity->GetRwMatrix();
            if (pParentMat)
            {
                CVector fxOffset = vecExplosionPosition - pExplodingEntity->GetPosition();
                fxSysPtr = g_fxMan.CreateFxSystem("explosion_small", &fxOffset, pParentMat, false);
            }
        }
        else
            fxSysPtr = g_fxMan.CreateFxSystem("explosion_small", &vecExplosionPosition, NULL, false);

        if (fxSysPtr)
        {
            if (pExplosion->m_bMakeSound)
                m_ExplosionAudioEntity.AddAudioEvent(AUDIO_EVENT_EXPLOSION, pExplosion->m_vecExplosionPosition, 0.0f);
            fxSysPtr->PlayAndKill();
        }
        break;
    }
    case EXP_TYPE_CAR:
    case EXP_TYPE_CAR_QUICK:
    {
        if (noDamage)
        {
            pExplosion->m_fExplosionRadius = 0.0f;
            pExplosion->m_fExplosionForce = 0.0f;
        }
        else
        {
            pExplosion->m_fExplosionRadius = 9.0f;
            pExplosion->m_fExplosionForce = 300.0f;
        }
        pExplosion->m_TimeExpires = CTimer::GetTimeInMilliseconds() + ActivationDelay + CAR_EXPLOSION_TIME_MS;
        pExplosion->m_fExplosionPropagationRate = 0.5f;
        pExplosion->m_ParticleTimer = (int32)CTimer::GetTimeInMilliseconds();

        if (pExplosion->m_pExplodingEntity)
            CCrime::ReportCrime(CRIME_CAUSE_EXPLOSION, pExplosion->m_pExplodingEntity, NULL);

        if (pExplosion->m_pExplodingEntity)
        {
            CVehicle *pVehicle = (CVehicle *)pExplosion->m_pExplodingEntity;
            CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(pVehicle->GetModelIndex());
            CVector engineOffset = pModelInfo->GetPosnOnVehicle(VEHICLE_ENGINE_POSN);

            FxSystem_c *fxSysPtr;
            RwMatrix *pParentMat = pExplodingEntity->GetRwMatrix();
            if (pParentMat)
            {
                fxSysPtr = g_fxMan.CreateFxSystem("explosion_medium", &engineOffset, pParentMat, false);
                if (fxSysPtr)
                {
                    if (pExplosion->m_bMakeSound)
                        m_ExplosionAudioEntity.AddAudioEvent(AUDIO_EVENT_EXPLOSION, pExplosion->m_vecExplosionPosition,
                                                             0.0f);
                    fxSysPtr->PlayAndKill();
                }
            }
        }
        break;
    }
    case EXP_TYPE_BOAT:
    case EXP_TYPE_HELI:
    {
        if (noDamage)
        {
            pExplosion->m_fExplosionRadius = 0.0f;
            pExplosion->m_fExplosionForce = 0.0f;
        }
        else
        {
            pExplosion->m_fExplosionRadius = 25.0f;
            pExplosion->m_fExplosionForce = 600.0f;
        }
        pExplosion->m_TimeExpires = CTimer::GetTimeInMilliseconds() + ActivationDelay + BOAT_HELI_EXPLOSION_TIME_MS;
        pExplosion->m_fExplosionPropagationRate = 0.5f;
        pExplosion->m_ParticleTimer = (int32)CTimer::GetTimeInMilliseconds();

        FxSystem_c *fxSysPtr = NULL;
        if (pExplodingEntity)
        {
            RwMatrix *pParentMat = pExplodingEntity->GetRwMatrix();
            if (pParentMat)
            {
                CVector fxOffset = vecExplosionPosition - pExplodingEntity->GetPosition();
                fxSysPtr = g_fxMan.CreateFxSystem("explosion_large", &fxOffset, pParentMat, false);
            }
        }
        else
            fxSysPtr = g_fxMan.CreateFxSystem("explosion_large", &vecExplosionPosition, NULL, false);

        if (fxSysPtr)
        {
            if (pExplosion->m_bMakeSound)
                m_ExplosionAudioEntity.AddAudioEvent(AUDIO_EVENT_EXPLOSION, pExplosion->m_vecExplosionPosition, 0.0f);
            fxSysPtr->PlayAndKill();
        }
        break;
    }
    case EXP_TYPE_MINE:
    {
        if (noDamage)
        {
            pExplosion->m_fExplosionRadius = 0.0f;
            pExplosion->m_fExplosionForce = 0.0f;
        }
        else
        {
            pExplosion->m_fExplosionRadius = 10.0f;
            pExplosion->m_fExplosionForce = 150.0f;
        }
        pExplosion->m_TimeExpires = CTimer::GetTimeInMilliseconds() + ActivationDelay + EXPLOSION_TIME_MS;
        pExplosion->m_fExplosionPropagationRate = 0.5f;

        CVector Temp = vecExplosionPosition;
        CWorld::FindGroundZFor3DCoord(Temp.x, Temp.y, Temp.z + 4.0f, NULL, NULL);

        if (pExplosion->m_bMakeSound)
            m_ExplosionAudioEntity.AddAudioEvent(AUDIO_EVENT_EXPLOSION, pExplosion->m_vecExplosionPosition, 0.0f);
        break;
    }
    case EXP_TYPE_OBJECT:
    {
        if (noDamage)
        {
            pExplosion->m_fExplosionRadius = 0.0f;
            pExplosion->m_fExplosionForce = 0.0f;
        }
        else
        {
            pExplosion->m_fExplosionRadius = 10.0f;
            pExplosion->m_fExplosionForce = 150.0f;
        }
        pExplosion->m_TimeExpires = CTimer::GetTimeInMilliseconds() + ActivationDelay + EXPLOSION_TIME_MS;
        pExplosion->m_fExplosionPropagationRate = 0.5f;

        if (pExplosion->m_bMakeSound)
            m_ExplosionAudioEntity.AddAudioEvent(AUDIO_EVENT_EXPLOSION, pExplosion->m_vecExplosionPosition, 0.0f);
        break;
    }
    case EXP_TYPE_TANK_GRENADE:
    {
        if (noDamage)
        {
            pExplosion->m_fExplosionRadius = 0.0f;
            pExplosion->m_fExplosionForce = 0.0f;
        }
        else
        {
            pExplosion->m_fExplosionRadius = 10.0f;
            pExplosion->m_fExplosionForce = 150.0f;
        }
        pExplosion->m_TimeExpires = CTimer::GetTimeInMilliseconds() + ActivationDelay + EXPLOSION_TIME_MS;
        pExplosion->m_fExplosionPropagationRate = 0.5f;

        FxSystem_c *fxSysPtr = NULL;
        if (pExplodingEntity)
        {
            RwMatrix *pParentMat = pExplodingEntity->GetRwMatrix();
            if (pParentMat)
            {
                CVector fxOffset = vecExplosionPosition - pExplodingEntity->GetPosition();
                fxSysPtr = g_fxMan.CreateFxSystem("explosion_large", &fxOffset, pParentMat, false);
            }
        }
        else
            fxSysPtr = g_fxMan.CreateFxSystem("explosion_large", &vecExplosionPosition, NULL, false);

        if (fxSysPtr)
        {
            if (pExplosion->m_bMakeSound)
                m_ExplosionAudioEntity.AddAudioEvent(AUDIO_EVENT_EXPLOSION, pExplosion->m_vecExplosionPosition, 0.0f);
            fxSysPtr->PlayAndKill();
        }
        break;
    }
    case EXP_TYPE_SMALL:
    {
        if (noDamage)
        {
            pExplosion->m_fExplosionRadius = 0.0f;
            pExplosion->m_fExplosionForce = 0.0f;
        }
        else
        {
            pExplosion->m_fExplosionRadius = 3.0f;
            pExplosion->m_fExplosionForce = 90.0f;
        }
        pExplosion->m_TimeExpires = CTimer::GetTimeInMilliseconds() + ActivationDelay + EXPLOSION_TIME_MS;
        pExplosion->m_fExplosionPropagationRate = 0.5f;

        FxSystem_c *fxSysPtr = NULL;
        if (pExplodingEntity)
        {
            RwMatrix *pParentMat = pExplodingEntity->GetRwMatrix();
            if (pParentMat)
            {
                CVector fxOffset = vecExplosionPosition - pExplodingEntity->GetPosition();
                fxSysPtr = g_fxMan.CreateFxSystem("explosion_small", &fxOffset, pParentMat, false);
            }
        }
        else
            fxSysPtr = g_fxMan.CreateFxSystem("explosion_small", &vecExplosionPosition, NULL, false);

        if (fxSysPtr)
        {
            if (pExplosion->m_bMakeSound)
                m_ExplosionAudioEntity.AddAudioEvent(AUDIO_EVENT_EXPLOSION, pExplosion->m_vecExplosionPosition, 0.0f);
            fxSysPtr->PlayAndKill();
        }
        break;
    }
    case EXP_TYPE_TINY:
    {
        if (noDamage)
        {
            pExplosion->m_fExplosionRadius = 0.0f;
            pExplosion->m_fExplosionForce = 0.0f;
        }
        else
        {
            pExplosion->m_fExplosionRadius = 3.0f;
            pExplosion->m_fExplosionForce = 90.0f;
        }
        pExplosion->m_TimeExpires = CTimer::GetTimeInMilliseconds() + ActivationDelay + EXPLOSION_TIME_MS;
        pExplosion->m_fExplosionPropagationRate = 0.5f;

        FxSystem_c *fxSysPtr = NULL;
        if (pExplodingEntity)
        {
            RwMatrix *pParentMat = pExplodingEntity->GetRwMatrix();
            if (pParentMat)
            {
                CVector fxOffset = vecExplosionPosition - pExplodingEntity->GetPosition();
                fxSysPtr = g_fxMan.CreateFxSystem("explosion_tiny", &fxOffset, pParentMat, false);
            }
        }
        else
            fxSysPtr = g_fxMan.CreateFxSystem("explosion_tiny", &vecExplosionPosition, NULL, false);

        if (fxSysPtr)
        {
            if (pExplosion->m_bMakeSound)
                m_ExplosionAudioEntity.AddAudioEvent(AUDIO_EVENT_EXPLOSION, pExplosion->m_vecExplosionPosition, 0.0f);
            fxSysPtr->PlayAndKill();
        }
        break;
    }
    default:
        break;
    }

    if (pExplodingEntity)
        g_InterestingEvents.Add(CInterestingEvents::EExplosion, pExplodingEntity);

    if (!bExplosionFumbled)
    {
        Int32 NumFiresToBeCreated = 0;
        switch (ExplosionType)
        {
        case EXP_TYPE_MOLOTOV:
            NumFiresToBeCreated = (CGeneral::GetRandomNumber() + 2) & 3;
            break;
        case EXP_TYPE_ROCKET:
        case EXP_TYPE_ROCKET_WEAK:
        case EXP_TYPE_OBJECT:
            NumFiresToBeCreated = (CGeneral::GetRandomNumber() + 1) & 3;
            break;
        default:
            break;
        }

        if (NumFiresToBeCreated)
        {
            for (int32 i = 0; i < NumFiresToBeCreated; i++)
            {
                CVector pos;
                if (i == 0)
                    pos = pExplosion->m_vecExplosionPosition;
                else
                {
                    pos = pExplosion->m_vecExplosionPosition;
                    pos.x += CGeneral::GetRandomNumberInRange(-4.0f, 4.0f);
                    pos.y += CGeneral::GetRandomNumberInRange(-4.0f, 4.0f);
                }

                pos.z = CWorld::FindGroundZFor3DCoord(pos.x, pos.y, pos.z + 3.0f, &bFoundGround, NULL);

                float dist = CMaths::Abs(pos.z - pExplosion->m_vecExplosionPosition.z);

                if (bFoundGround && dist < 10.0f)
                    gFireManager.StartFire(pos, 0.8f, i != 0, pExplosion->m_pEntExplosionOwner,
                                           CGeneral::GetRandomNumberInRange(0.8f, 1.2f) * EXPLOSION_FIRE_TIME_MS, 3,
                                           true);
            }

            if (pEntExplosionOwner && pEntExplosionOwner->GetIsTypePed() &&
                ((CPed *)pEntExplosionOwner)->GetPedType() == PEDTYPE_PLAYER1)
                CStats::IncrementStat(FIRES_STARTED, 1.0f);
        }

        {
            CVector TempCoors = vecExplosionPosition;
            TempCoors.z += 5.0f;
            CShadows::AddPermanentShadow(SHAD_TYPE_DARK, gpShadowHeliTex, &TempCoors, 8.0f, 0.0f, 0.0f, -8.0f, 200, 0,
                                         0, 0, 10.0f, EXPLOSION_SHADOW_TIME_MS, 1.0f);

            if (pExplosion->m_fExplosionForce != 0.0f && !pExplosion->m_ActivationTime)
                CWorld::TriggerExplosion(vecExplosionPosition, pExplosion->m_fExplosionRadius,
                                         pExplosion->m_fExplosionForce, pExplodingEntity, pEntExplosionOwner,
                                         ExplosionType == EXP_TYPE_ROCKET || ExplosionType == EXP_TYPE_CAR_QUICK ||
                                             ExplosionType == EXP_TYPE_MINE || ExplosionType == EXP_TYPE_OBJECT ||
                                             ExplosionType == EXP_TYPE_TANK_GRENADE,
                                         pExplosion->m_DamagePercentage);

            if (ExplosionType == EXP_TYPE_MOLOTOV)
            {
                if (fCamShake == -1.0f)
                    fCamShake = 0.2f;
                TheCamera.CamShake(fCamShake, vecExplosionPosition.x, vecExplosionPosition.y, vecExplosionPosition.z);
            }
            else
            {
                if (fCamShake == -1.0f)
                    fCamShake = 0.6f;
                TheCamera.CamShake(fCamShake, vecExplosionPosition.x, vecExplosionPosition.y, vecExplosionPosition.z);
                CPad::GetPad(0)->StartShake_Distance(EXPLOSION_PAD_SHAKE_DURATION, EXPLOSION_PAD_SHAKE_FREQUENCY,
                                                     vecExplosionPosition.x, vecExplosionPosition.y,
                                                     vecExplosionPosition.z);
                if (CGameLogic::IsCoopGameGoingOn() == true)
                    CPad::GetPad(1)->StartShake_Distance(EXPLOSION_PAD_SHAKE_DURATION, EXPLOSION_PAD_SHAKE_FREQUENCY,
                                                         vecExplosionPosition.x, vecExplosionPosition.y,
                                                         vecExplosionPosition.z);
            }

            CHaptics::PlayEffect(1, HAPTIC_EFFECT_EXPLOSION);
        }
    }
    else
        pExplosion->m_cExplosionActive = 0;

    return !bExplosionFumbled;
}

void CExplosion::Update()
{
    const CRGBA dummyColor(0, 0, 0, 0);

    for (int32 I = 0; I < MAX_EXPLOSIONS; I++)
    {
        CExplosion *pExplosion = &gaExplosion[I];

        if (!pExplosion->m_cExplosionActive)
            continue;

        if (pExplosion->m_ActivationTime)
        {
            if (CTimer::GetTimeInMilliseconds() > pExplosion->m_ActivationTime)
            {
                pExplosion->m_ActivationTime = 0;
                if (pExplosion->m_fExplosionForce != 0.0f)
                    CWorld::TriggerExplosion(pExplosion->m_vecExplosionPosition, pExplosion->m_fExplosionRadius,
                                             pExplosion->m_fExplosionForce, pExplosion->m_pExplodingEntity,
                                             pExplosion->m_pEntExplosionOwner,
                                             pExplosion->m_eExplosionType == EXP_TYPE_ROCKET ||
                                                 pExplosion->m_eExplosionType == EXP_TYPE_CAR_QUICK ||
                                                 pExplosion->m_eExplosionType == EXP_TYPE_MINE ||
                                                 pExplosion->m_eExplosionType == EXP_TYPE_OBJECT ||
                                                 pExplosion->m_eExplosionType == EXP_TYPE_TANK_GRENADE,
                                             pExplosion->m_DamagePercentage);
            }
            continue;
        }

        pExplosion->m_fExplosionRadius += pExplosion->m_fExplosionPropagationRate * CTimer::GetTimeStep();

        float fRad;
        CVector Temp = pExplosion->m_vecExplosionPosition;
        int32 nTimeLeft = pExplosion->m_TimeExpires - CTimer::GetTimeInMilliseconds();

        switch (pExplosion->m_eExplosionType)
        {
        case EXP_TYPE_CAR:
        case EXP_TYPE_CAR_QUICK:
        case EXP_TYPE_BOAT:
            if (pExplosion->m_pExplodingEntity && (CGeneral::GetRandomNumber() & 31) == 0)
            {
                CVector RandomOffset(CGeneral::GetRandomNumberInRange(-0.5f, 0.5f),
                                     CGeneral::GetRandomNumberInRange(-0.5f, 0.5f), 0.0f);
                RandomOffset.Normalise();
                RandomOffset *= CGeneral::GetRandomNumberInRange(1.0f, 2.0f);
                RandomOffset += pExplosion->m_pExplodingEntity->GetPosition();
                RandomOffset.z += 2.0f;
                CCreepingFire::TryToStartFireAtCoors(RandomOffset, 0, true, false, 10.0f);
            }
            if (CTimer::m_FrameCounter & 1)
                CPointLights::AddLight(CPointLights::PLTYPE_POINTLIGHT, Temp, CVector(0.0f, 0.0f, 0.0f), 15.0f, 1.0f,
                                       0.7f, 0.5f, CPointLights::FOGEFF_OFF, true, NULL);
            break;
        case EXP_TYPE_GRENADE:
        case EXP_TYPE_ROCKET:
        case EXP_TYPE_ROCKET_WEAK:
        case EXP_TYPE_HELI:
        case EXP_TYPE_MINE:
        case EXP_TYPE_OBJECT:
        {
            uint8 nIntensity = 255;  // unused: the DWARF's constant (255), in this case's block

            if (CTimer::m_FrameCounter & 1)
                CPointLights::AddLight(CPointLights::PLTYPE_POINTLIGHT, Temp, CVector(0.0f, 0.0f, 0.0f), 20.0f, 1.0f,
                                       1.0f, 0.5f, CPointLights::FOGEFF_OFF, true, NULL);
            if (pExplosion->m_eExplosionType == EXP_TYPE_HELI && CGeneral::GetRandomNumberInRange(0, 100) < 5 &&
                pExplosion->m_pExplodingEntity)
                AddExplosion(pExplosion->m_pExplodingEntity, pExplosion->m_pEntExplosionOwner, EXP_TYPE_ROCKET,
                             pExplosion->m_pExplodingEntity->GetPosition(), 0, true, -1.0f, false);
            break;
        }
        case EXP_TYPE_MOLOTOV:
        {
            const CVector center;
            CWorld::SetPedsOnFire(Temp.x, Temp.y, Temp.z, 6.0f, pExplosion->m_pEntExplosionOwner);
            CWorld::SetCarsOnFire(Temp.x, Temp.y, Temp.z, 6.0f, pExplosion->m_pEntExplosionOwner);
            CWorld::SetWorldOnFire(Temp.x, Temp.y, Temp.z, 0.1f, pExplosion->m_pEntExplosionOwner);

            // m_cExplosionActive counts the explosion's updates: 1 is its first
            if (pExplosion->m_cExplosionActive == 1)
            {
                CColPoint TestColPoint;
                CEntity *TestEntity;
                CVector PartCoors = pExplosion->m_vecExplosionPosition;
                PartCoors.z += 5.0f;
                if (CWorld::ProcessVerticalLine(PartCoors, -1000.0f, TestColPoint, TestEntity, true, false, false,
                                                false, true, false, NULL))
                    pExplosion->m_fGroundZ = TestColPoint.GetPosition().z;
                else
                    pExplosion->m_fGroundZ = pExplosion->m_vecExplosionPosition.z;
            }
            break;
        }
        default:
            break;
        }

        if (nTimeLeft > 0)
            pExplosion->m_cExplosionActive++;
        else
            pExplosion->m_cExplosionActive = 0;

        pExplosion->m_fuelTime += CTimer::GetTimeElapsedInMilliseconds();

        // vehicle explosions throw up to three jets of burning fuel for their first 200 ms (AddExplosion picks them)
        if ((pExplosion->m_eExplosionType == EXP_TYPE_CAR || pExplosion->m_eExplosionType == EXP_TYPE_CAR_QUICK ||
             pExplosion->m_eExplosionType == EXP_TYPE_BOAT || pExplosion->m_eExplosionType == EXP_TYPE_HELI) &&
            pExplosion->m_fuelTime <= 200)
        {
            for (int32 i = 0; i < 3; i++)
            {
                if (pExplosion->m_fuelOffsetDist[i] > 0.0f)
                {
                    float fuelDist = pExplosion->m_fuelOffsetDist[i] +
                                     pExplosion->m_fuelSpeed[i] * (pExplosion->m_fuelTime * 0.001f);
                    CVector pos = pExplosion->m_vecExplosionPosition;
                    pos += pExplosion->m_fuelDir[i] * fuelDist;
                    FxSystem_c *pFxSys = g_fxMan.CreateFxSystem("explosion_fuel_car", &pos, NULL, false);
                    if (pFxSys)
                        pFxSys->PlayAndKill();
                }
            }
        }
    }
}

bool CExplosion::TestForExplosionInArea(Int32 TestExplosionType, float MinX, float MaxX, float MinY, float MaxY,
                                        float MinZ, float MaxZ)
{
    for (int32 i = 0; i < MAX_EXPLOSIONS; i++)
    {
        if (gaExplosion[i].m_cExplosionActive)
        {
            if (TestExplosionType == -1 || TestExplosionType == gaExplosion[i].m_eExplosionType)
            {
                if (gaExplosion[i].m_vecExplosionPosition.x >= MinX && gaExplosion[i].m_vecExplosionPosition.x <= MaxX)
                {
                    if (gaExplosion[i].m_vecExplosionPosition.y >= MinY &&
                        gaExplosion[i].m_vecExplosionPosition.y <= MaxY)
                    {
                        if (gaExplosion[i].m_vecExplosionPosition.z >= MinZ &&
                            gaExplosion[i].m_vecExplosionPosition.z <= MaxZ)
                            return true;
                    }
                }
            }
        }
    }
    return false;
}

void CExplosion::RemoveAllExplosionsInArea(CVector Centre, float Radius)
{
    int32 i;
    float DistSqr;

    for (i = 0; i < MAX_EXPLOSIONS; i++)
    {
        if (gaExplosion[i].m_cExplosionActive)
        {
            DistSqr = (Centre.x - gaExplosion[i].m_vecExplosionPosition.x) *
                          (Centre.x - gaExplosion[i].m_vecExplosionPosition.x) +
                      (Centre.y - gaExplosion[i].m_vecExplosionPosition.y) *
                          (Centre.y - gaExplosion[i].m_vecExplosionPosition.y) +
                      (Centre.z - gaExplosion[i].m_vecExplosionPosition.z) *
                          (Centre.z - gaExplosion[i].m_vecExplosionPosition.z);

            if (DistSqr < Radius * Radius)
                gaExplosion[i].m_cExplosionActive = 0;
        }
    }
}
