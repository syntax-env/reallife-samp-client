#include "BulletInfo.h"
#include "Weapon.h"
#include "../Animation/AnimBlendAssociation.h"
#include "../Animation/AnimManager.h"
#include "../Animation/RpAnimBlend.h"
#include "../Audio/AudioEngine.h"
#include "../Collision/ColPoint.h"
#include "../Collision/ColTriangle.h"
#include "../Core/Camera.h"
#include "../Core/Crime.h"
#include "../Core/Fire.h"
#include "../Core/Timer.h"
#include "../Core/World.h"
#include "../Core/localisation.h"
#include "../Core/player.h"
#include "../Effects/fx.h"
#include "../Maths/Maths.h"
#include "../Maths/Vector2D.h"
#include "../Objects/Object.h"
#include "../Objects/ObjectData.h"
#include "../Peds/Ped.h"
#include "../Peds/PedType.h"
#include "../Renderer/glass.h"
#include "../Vehicles/Heli.h"
#include "../Vehicles/Vehicle.h"

// name ours, not the original's (unconfirmed)
#define MAX_BULLETS 8
#define BULLET_LIFETIME_MS 1000
#define BULLET_WORLD_LIMIT 3000.0f  // a bullet past this on x or y is removed

static CBulletInfo gaBulletInfo[MAX_BULLETS];
char *pTempStrings[7] = {"Head", "Chest", "MidSection", "UArmL", "UArmR", "LegL", "LegR"};
CVector PlayerSniperBulletStart;
CVector PlayerSniperBulletEnd;

void CBulletInfo::Initialise()
{
    int32 i;
    for (i = 0; i < MAX_BULLETS; i++)
    {
        gaBulletInfo[i].m_bBulletActive = false;
        gaBulletInfo[i].m_eBulletType = WEAPONTYPE_PISTOL;
        gaBulletInfo[i].m_fTimeExpires = 0.0f;
        gaBulletInfo[i].m_pEntBulletOwner = NULL;
    }
}

void CBulletInfo::Shutdown()
{
}

bool CBulletInfo::AddBullet(CEntity *pEntBulletOwner, eWeaponType BulletType, CVector vecInitialPosition,
                            CVector vecInitialVelocity)
{
    int32 i = 0;

    // original bug: tests the slot before the bound, so a full table reads gaBulletInfo[8]
    while (gaBulletInfo[i].m_bBulletActive && i < MAX_BULLETS)
    {
        i++;
    }

    if (i == MAX_BULLETS)
        return false;

    gaBulletInfo[i].m_pEntBulletOwner = pEntBulletOwner;
    gaBulletInfo[i].m_eBulletType = BulletType;
    gaBulletInfo[i].m_nBulletDamage = CWeaponInfo::GetWeaponInfo(BulletType, WEAPONSKILL_STD)->GetWeaponDamage();
    gaBulletInfo[i].m_vecPosition = vecInitialPosition;
    gaBulletInfo[i].m_vecVelocity = vecInitialVelocity;
    // a bullet lives for a second (a time in milliseconds, kept as a float)
    gaBulletInfo[i].m_fTimeExpires = (int32)(CTimer::GetTimeInMilliseconds() + BULLET_LIFETIME_MS);
    gaBulletInfo[i].m_bBulletActive = true;

    return true;
}

void CBulletInfo::Update()
{
    bool bHit;
    CColPoint colPoint;
    CEntity *pHitEntity = NULL;
    CVector vecStartCoord, vecEndCoord;
    CPed *pHitPed;

    for (int32 i = 0; i < MAX_BULLETS; i++)
    {
        CBulletInfo *pBullet = &gaBulletInfo[i];

        if (pBullet->m_pEntBulletOwner && pBullet->m_pEntBulletOwner->GetType() == ENTITY_TYPE_PED &&
            !((CPed *)pBullet->m_pEntBulletOwner)->IsPointerValid())
            pBullet->m_pEntBulletOwner = NULL;

        if (!pBullet->m_bBulletActive)
            continue;

        // an expired bullet still travels this one last step
        if (CTimer::GetTimeInMilliseconds() > pBullet->m_fTimeExpires)
            pBullet->m_bBulletActive = false;

        vecStartCoord = pBullet->m_vecPosition;
        vecEndCoord = pBullet->m_vecPosition + pBullet->m_vecVelocity * (CTimer::GetTimeStep() * 0.5f);

        if (vecEndCoord.x <= -BULLET_WORLD_LIMIT || vecEndCoord.x >= BULLET_WORLD_LIMIT ||
            vecEndCoord.y <= -BULLET_WORLD_LIMIT || vecEndCoord.y >= BULLET_WORLD_LIMIT)
        {
            pBullet->m_bBulletActive = false;
            continue;
        }

        CWorld::bIncludeDeadPeds = true;
        CWorld::bIncludeCarTyres = true;
        CWorld::bIncludeBikers = true;
        CWorld::pIgnoreEntity = pBullet->m_pEntBulletOwner;
        bHit = CWorld::ProcessLineOfSight(vecStartCoord, vecEndCoord, colPoint, pHitEntity, true, true, true, true,
                                          true, false, false, true);
        if (bHit)
        {
            CWeapon::CheckForShootingVehicleOccupant(&pHitEntity, &colPoint, pBullet->m_eBulletType, vecStartCoord,
                                                     vecEndCoord);

            if (pHitEntity->GetIsTypePed())
            {
                pHitPed = (CPed *)pHitEntity;

                if (pHitPed->GetPedState() != PED_DIE && pHitPed->GetPedState() != PED_DEAD &&
                    pHitPed != pBullet->m_pEntBulletOwner)
                {
                    CVector2D vec2DHit = pHitPed->GetPosition() - colPoint.GetPosition();
                    uint8 nDirn = pHitPed->GetLocalDirection(vec2DHit);

                    CWeapon::GenerateDamageEvent(pHitPed, pBullet->m_pEntBulletOwner, pBullet->m_eBulletType,
                                                 pBullet->m_nBulletDamage, (ePedPieceTypes)colPoint.GetPieceTypeB(),
                                                 nDirn);

                    if (pHitPed->m_nPedType == PEDTYPE_COP)
                        CCrime::ReportCrime(CRIME_SHOOT_COP, pHitEntity, (CPed *)pBullet->m_pEntBulletOwner);
                    else
                        CCrime::ReportCrime(CRIME_SHOOT_PED, pHitEntity, (CPed *)pBullet->m_pEntBulletOwner);

                    vecEndCoord = colPoint.GetPosition();
                }

                if (CLocalisation::Blood())
                {
                    g_fx.AddBlood(colPoint.GetPosition(), colPoint.GetNormal(), 8, pHitPed->m_lightingFromCollision);

                    if (pHitPed->GetPedState() == PED_DEAD)
                    {
                        CAnimBlendAssociation *pNewAnim;
                        if (RpAnimBlendClumpGetFirstAssociation((RpClump *)pHitPed->m_pRwObject, ABA_FLAG_USER4))
                            pNewAnim = CAnimManager::BlendAnimation((RpClump *)pHitPed->m_pRwObject, ANIM_STD_PED,
                                                                    ANIM_STD_HIT_FLOOR_FRONT, 8.0f);
                        else
                            pNewAnim = CAnimManager::BlendAnimation((RpClump *)pHitPed->m_pRwObject, ANIM_STD_PED,
                                                                    ANIM_STD_HIT_FLOOR, 8.0f);

                        if (pNewAnim)
                        {
                            pNewAnim->SetCurrentTime(0.0f);
                            pNewAnim->SetFlag(ABA_FLAG_ISPLAYING);
                            pNewAnim->ClearFlag(ABA_FLAG_ISFINISHAUTOREMOVE);
                        }
                    }

                    vecEndCoord = colPoint.GetPosition();
                }
            }
            else if (pHitEntity->GetIsTypeVehicle())
            {
                // a ped doesn't damage the vehicle it's attached to (standing on it)
                if (!(pBullet->m_pEntBulletOwner && pBullet->m_pEntBulletOwner->GetIsTypePed() &&
                      ((CPed *)pBullet->m_pEntBulletOwner)->m_pAttachToEntity == pHitEntity))
                {
                    if (colPoint.GetPieceTypeB() >= COLPOINT_PIECETYPE_FRONTLEFTWHEEL &&
                        colPoint.GetPieceTypeB() <= COLPOINT_PIECETYPE_REARRIGHTWHEEL)
                    {
                        ((CVehicle *)pHitEntity)->BurstTyre(colPoint.GetPieceTypeB(), true);
                        g_fx.AddTyreBurst(colPoint.GetPosition(), colPoint.GetNormal());
                    }
                    else
                    {
                        ((CVehicle *)pHitEntity)
                            ->InflictDamage(pBullet->m_pEntBulletOwner, pBullet->m_eBulletType,
                                            pBullet->m_nBulletDamage, colPoint.GetPosition());

                        if (pBullet->m_eBulletType == WEAPONTYPE_FLAMETHROWER)
                            gFireManager.StartFire(pHitEntity, pBullet->m_pEntBulletOwner, 0.8f, 1, FLAME_FIRE_TIME_MS,
                                                   100);
                        else if (TheCamera.IsSphereVisible(colPoint.GetPosition(), 1.0f))
                        {
                            float lightMult = CColTriangle::CalculateLighting(colPoint.GetLightingB(), 0.5f);
                            g_fx.AddBulletImpact(colPoint.GetPosition(), colPoint.GetNormal(),
                                                 colPoint.GetSurfaceTypeB(), 8, lightMult);
                        }
                    }
                }
            }
            else
            {
                if (TheCamera.IsSphereVisible(colPoint.GetPosition(), 1.0f))
                {
                    float lightMult = CColTriangle::CalculateLighting(colPoint.GetLightingB(), 0.5f);
                    g_fx.AddBulletImpact(colPoint.GetPosition(), colPoint.GetNormal(), colPoint.GetSurfaceTypeB(), 8,
                                         lightMult);
                }

                if (!(pBullet->m_pEntBulletOwner && pBullet->m_pEntBulletOwner->GetIsTypePed() &&
                      ((CPed *)pBullet->m_pEntBulletOwner)->m_pAttachToEntity == pHitEntity))
                {
                    if (pHitEntity->GetIsTypeObject())
                    {
                        CObject *pObj = (CObject *)pHitEntity;

                        if (pObj->m_nCollisionDamageEffect >= D_EFFECT_BREAKABLE)
                        {
                            if (pObj->m_pObjectInfo->m_gunBreakMode == 1)
                                pObj->ObjectDamage(151.0f, &colPoint.GetPosition(), &colPoint.GetNormal(),
                                                   pBullet->m_pEntBulletOwner, pBullet->m_eBulletType);
                            else if (pObj->m_pObjectInfo->m_gunBreakMode == 2)
                                pObj->ObjectDamage(pObj->m_pObjectInfo->m_smashMult * 151.0f, &colPoint.GetPosition(),
                                                   &colPoint.GetNormal(), pBullet->m_pEntBulletOwner,
                                                   pBullet->m_eBulletType);

                            // original bug (probably): no `else` as in CWeapon::DoBulletImpact, so an object that
                            // breaks by gun break mode 1 or 2 takes this damage too
                            pObj->ObjectDamage(50.0f, &colPoint.GetPosition(), &colPoint.GetNormal(),
                                               pBullet->m_pEntBulletOwner, pBullet->m_eBulletType);
                        }
                        else if (!pObj->m_nPhysicalFlags.bInfiniteMass &&
                                 pObj->m_pObjectInfo->m_fCollisionDamageMultiplier < 99.9f)
                        {
                            if (pObj->GetIsStatic() && pObj->m_pObjectInfo->m_fUprootLimit <= 0.0f)
                            {
                                pObj->SetIsStatic(false);
                                pObj->AddToMovingList();
                            }

                            if (!pObj->GetIsStatic())
                                pObj->ApplyMoveForce(-7.5f * colPoint.GetNormal());

                            pObj->ObjectDamage(50.0f, &colPoint.GetPosition(), &colPoint.GetNormal(),
                                               pBullet->m_pEntBulletOwner, pBullet->m_eBulletType);
                        }
                        else
                            pObj->ObjectDamage(50.0f, &colPoint.GetPosition(), &colPoint.GetNormal(),
                                               pBullet->m_pEntBulletOwner, pBullet->m_eBulletType);
                    }
                    else if (pHitEntity->GetIsTypeBuilding())
                    {
                        if (pBullet->m_pEntBulletOwner && pBullet->m_pEntBulletOwner->GetIsTypePed())
                        {
                            if (((CPed *)pBullet->m_pEntBulletOwner)->GetPlayerData())
                                ((CPed *)pBullet->m_pEntBulletOwner)->GetPlayerData()->m_nModelIndexOfLastBuildingShot =
                                    pHitEntity->GetModelIndex();
                        }
                    }
                }
            }

            if (pBullet->m_eBulletType == WEAPONTYPE_SNIPERRIFLE)
            {
                CVector vBulletPath = vecEndCoord - vecStartCoord;
                vBulletPath.Normalise();
                float fDotP = DotProduct(vBulletPath, colPoint.GetNormal());

                if (fDotP < 0.0f)
                {
                    float fAngleOfIncidence = CMaths::ASin(-fDotP) * 180.0f / PI;
                    AudioEngine.ReportBulletHit(pHitEntity, colPoint.GetSurfaceTypeB(), colPoint.GetPosition(),
                                                fAngleOfIncidence);
                }
            }

            CGlass::WasGlassHitByBullet(pHitEntity, colPoint.GetPosition());
        }

        CWorld::bIncludeDeadPeds = false;
        CWorld::bIncludeCarTyres = false;
        CWorld::bIncludeBikers = false;
        CWorld::pIgnoreEntity = NULL;

        if (pBullet->m_eBulletType == WEAPONTYPE_SNIPERRIFLE)
        {
            PlayerSniperBulletStart = pBullet->m_vecPosition;
            PlayerSniperBulletEnd = vecEndCoord;
            CHeli::TestSniperCollision(&PlayerSniperBulletStart, &PlayerSniperBulletEnd);
        }

        pBullet->m_vecPosition = vecEndCoord;

        if (pHitEntity)
            pBullet->m_bBulletActive = false;
    }
}
