#include "ShotInfo.h"
#include "Weapon.h"
#include "../Audio/AudioEngine.h"
#include "../Audio/PC/GameAudioEvents.h"
#include "../Core/Fire.h"
#include "../Core/General.h"
#include "../Core/Timer.h"
#include "../Core/World.h"
#include "../Core/player.h"
#include "../Maths/Maths.h"
#include "../Maths/Vector2D.h"
#include "../Peds/Ped.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/PlayerPed.h"

// name ours, not the original's (unconfirmed)
#define MAX_SHOTS 100

static CShotInfo gaShotInfo[MAX_SHOTS];
float CShotInfo::ms_afRandTable[SHOT_RAND_TABLE_SIZE];

void CShotInfo::Initialise()
{
    int32 i;

    for (i = 0; i < MAX_SHOTS; i++)
    {
        gaShotInfo[i].m_bShotActive = false;
        gaShotInfo[i].m_bSprayPaintDone = false;
        gaShotInfo[i].m_eShotType = WEAPONTYPE_PISTOL;
        gaShotInfo[i].m_vecShotPosition = CVector(0.0f, 0.0f, 0.0f);
        gaShotInfo[i].m_vecShotVelocity = CVector(0.0f, 0.0f, 0.0f);
        gaShotInfo[i].m_fShotRadius = 1.0f;
        gaShotInfo[i].m_pEntShotOwner = NULL;
        gaShotInfo[i].m_fTimeExpires = 0.0f;
    }

    // the spread table: 20 steps of 0.005 from -0.05
    float fRandValue = -0.05f;
    for (i = 0; i < SHOT_RAND_TABLE_SIZE; i++)
    {
        ms_afRandTable[i] = fRandValue;
        fRandValue += 0.005f;
    }
}

void CShotInfo::Shutdown()
{
}

bool CShotInfo::AddShot(CEntity *pEntShotOwner, eWeaponType eShotType, CVector vecInitialPosition,
                        CVector vecTargetPosition)
{
    int32 i = 0;
    int32 nRandTableIndex;
    CWeaponInfo *pWeaponInfo = CWeaponInfo::GetWeaponInfo(eShotType, WEAPONSKILL_STD);

    // original bug: tests the slot before the bound, so a full table reads gaShotInfo[100]
    while (gaShotInfo[i].m_bShotActive && i < MAX_SHOTS)
    {
        i++;
    }

    if (i == MAX_SHOTS)
        return false;

    gaShotInfo[i].m_bShotActive = true;
    gaShotInfo[i].m_bSprayPaintDone = false;
    gaShotInfo[i].m_eShotType = eShotType;
    gaShotInfo[i].m_vecShotPosition = vecInitialPosition;

    gaShotInfo[i].m_vecShotVelocity = vecTargetPosition - vecInitialPosition;

    gaShotInfo[i].m_fShotRadius = pWeaponInfo->GetWeaponRadius();

    if (pWeaponInfo->GetWeaponSpread() != 0.0f)
    {
        nRandTableIndex = CGeneral::GetRandomNumber() % SHOT_RAND_TABLE_SIZE;
        gaShotInfo[i].m_vecShotVelocity.x += ms_afRandTable[nRandTableIndex] * pWeaponInfo->GetWeaponSpread();
        nRandTableIndex = CGeneral::GetRandomNumber() % SHOT_RAND_TABLE_SIZE;
        gaShotInfo[i].m_vecShotVelocity.y += ms_afRandTable[nRandTableIndex] * pWeaponInfo->GetWeaponSpread();
        nRandTableIndex = CGeneral::GetRandomNumber() % SHOT_RAND_TABLE_SIZE;
        gaShotInfo[i].m_vecShotVelocity.z += ms_afRandTable[nRandTableIndex];
    }

    gaShotInfo[i].m_vecShotVelocity.Normalise();

    if (pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_RANDSPEED))
    {
        nRandTableIndex = CGeneral::GetRandomNumber() % SHOT_RAND_TABLE_SIZE;
        gaShotInfo[i].m_vecShotVelocity *= pWeaponInfo->GetWeaponSpeed() + ms_afRandTable[nRandTableIndex];
    }
    else
        gaShotInfo[i].m_vecShotVelocity *= pWeaponInfo->GetWeaponSpeed();

    gaShotInfo[i].m_pEntShotOwner = pEntShotOwner;
    gaShotInfo[i].m_fTimeExpires = (int32)(pWeaponInfo->GetWeaponLifeSpan() + CTimer::GetTimeInMilliseconds());

    return true;
}

void CShotInfo::Update()
{
    CWeaponInfo *pWeaponInfo;
    CShotInfo *pShotInfo;
    int32 i, nNumNearbyPeds;

    for (i = 0; i < MAX_SHOTS; i++)
    {
        pShotInfo = &gaShotInfo[i];

        if (pShotInfo->m_pEntShotOwner && pShotInfo->m_pEntShotOwner->GetType() == ENTITY_TYPE_PED &&
            !((CPed *)pShotInfo->m_pEntShotOwner)->IsPointerValid())
            pShotInfo->m_pEntShotOwner = NULL;

        if (!pShotInfo->m_bShotActive)
            continue;

        pWeaponInfo = CWeaponInfo::GetWeaponInfo(pShotInfo->m_eShotType, WEAPONSKILL_STD);
        int32 nFlags = pWeaponInfo->GetWeaponFlags();

        if (pShotInfo->m_fTimeExpires < CTimer::GetTimeInMilliseconds())
            pShotInfo->m_bShotActive = false;

        if (nFlags & WEAPONINFO_SLOWSDOWN)
            pShotInfo->m_vecShotVelocity *= CMaths::Pow(0.96f, CTimer::ms_fTimeStep);

        if (nFlags & WEAPONINFO_EXPANDS)
            pShotInfo->m_fShotRadius += CTimer::ms_fTimeStep * 0.075f;

        pShotInfo->m_vecShotPosition += pShotInfo->m_vecShotVelocity * CTimer::ms_fTimeStep;

        if (pShotInfo->m_pEntShotOwner)
        {
            float fRadSqr;
            CPed *pThisPed;
            CVector vecPedPos;

            fRadSqr = pShotInfo->m_fShotRadius;
            if (fRadSqr < 1.0f)
                fRadSqr = 1.0f;

            CEntity **ppNearbyPeds = ((CPed *)pShotInfo->m_pEntShotOwner)->GetPedIntelligence()->GetNearbyPeds();

            // original bug: reads the slot before counting down, so it reads one past the scanner's last entity
            // (ppNearbyPeds[MAX_NUM_ENTITIES]) and never the first
            nNumNearbyPeds = CEntityScanner::MAX_NUM_ENTITIES;
            while (nNumNearbyPeds > 0)
            {
                pThisPed = (CPed *)ppNearbyPeds[nNumNearbyPeds];
                nNumNearbyPeds--;

                if (!pThisPed || !pThisPed->IsPointerValid() || pThisPed->m_nPedFlags.bInVehicle)
                    continue;

                vecPedPos = pThisPed->GetPosition() - pShotInfo->m_vecShotPosition;

                if (!pThisPed->m_nPhysicalFlags.bNotDamagedByFlames && pThisPed->IsPedInControl() == true &&
                    vecPedPos.MagnitudeSqr() < fRadSqr)
                {
                    // a spray (paint or extinguisher) hits one ped once; anything else (flames) sets every ped in
                    // reach on fire
                    if (pShotInfo->m_eShotType == WEAPONTYPE_SPRAYCAN ||
                        pShotInfo->m_eShotType == WEAPONTYPE_EXTINGUISHER)
                    {
                        if (!pShotInfo->m_bSprayPaintDone)
                        {
                            CVector2D vec2dPedDist =
                                pShotInfo->m_pEntShotOwner->GetPosition() - pThisPed->GetPosition();
                            int32 dir = pThisPed->GetLocalDirection(vec2dPedDist);
                            CWeapon::GenerateDamageEvent(pThisPed, pShotInfo->m_pEntShotOwner, pShotInfo->m_eShotType,
                                                         pWeaponInfo->m_nDamage, PED_SPHERE_CHEST, dir);
                            pShotInfo->m_bSprayPaintDone = true;
                        }
                    }
                    else
                        gFireManager.StartFire(pThisPed, pShotInfo->m_pEntShotOwner, 0.8f, 1, FLAME_FIRE_TIME_MS, 100);
                }
            }
        }

        switch (pShotInfo->m_eShotType)
        {
        case WEAPONTYPE_SPRAYCAN:
            if (!pShotInfo->m_bSprayPaintDone)
            {
                CVector vecHitNormal;
                if (int SprayResult = CWorld::SprayPaintWorld(pShotInfo->m_vecShotPosition, vecHitNormal,
                                                              pShotInfo->m_fShotRadius * 1.5f, true))
                {
                    pShotInfo->m_bSprayPaintDone = true;
                    float fVelTowardTag = DotProduct(pShotInfo->m_vecShotVelocity, vecHitNormal);
                    pShotInfo->m_vecShotVelocity -= fVelTowardTag * vecHitNormal;
                    pShotInfo->m_vecShotVelocity *= 2.0f;
                    // 2: a tag was finished this frame
                    if (SprayResult == 2 && pShotInfo->m_pEntShotOwner == FindPlayerPed(-1))
                        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_PART_MISSION_COMPLETE, 0.0f, 1.0f);
                }
            }
            break;
        case WEAPONTYPE_EXTINGUISHER:
            if (!pShotInfo->m_bSprayPaintDone &&
                gFireManager.ExtinguishPointWithWater(pShotInfo->m_vecShotPosition, pShotInfo->m_fShotRadius, 2.0f) ==
                    true)
                pShotInfo->m_bSprayPaintDone = true;
            break;
        default:
            if (((CTimer::m_FrameCounter + i) & 3) == 0)
                CWorld::SetCarsOnFire(pShotInfo->m_vecShotPosition.x, pShotInfo->m_vecShotPosition.y,
                                      pShotInfo->m_vecShotPosition.z, 4.0f, pShotInfo->m_pEntShotOwner);
            CWorld::SetWorldOnFire(pShotInfo->m_vecShotPosition.x, pShotInfo->m_vecShotPosition.y,
                                   pShotInfo->m_vecShotPosition.z, 0.1f, pShotInfo->m_pEntShotOwner);
            break;
        }
    }
}

Bool8 CShotInfo::GetPositionOfPossibleFlame(UInt8 ShotIndex, CVector &vecFlamePosition)
{
    vecFlamePosition = CVector(0.0f, 0.0f, 0.0f);

    // two ifs (the line table: lines 337 and 339) and no result local (the DWARF has none)
    if (gaShotInfo[ShotIndex].m_bShotActive)
    {
        if (gaShotInfo[ShotIndex].m_eShotType == WEAPONTYPE_FLAMETHROWER)
        {
            vecFlamePosition = gaShotInfo[ShotIndex].m_vecShotPosition;
            return true;
        }
    }

    return false;
}
