// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../Core/dma.h"
#include "../Maths/Vector.h"
#include "WeaponInfo.h"

#define MAX_PROJECTILES 32  // name ours, not the original's (unconfirmed)

class CEntity;
class CObject;
class CProjectile;
class FxSystem_c;

class CProjectileInfo
{
public:
    eWeaponType m_eProjectileType;
    CEntity *m_pEntProjectileOwner;
    CEntity *m_pTargetEntity;
    UInt32 m_fTimeExpires;
    bool m_bProjectileActive;
    CVector OldCoors;
    FxSystem_c *m_fxSystem;
    static CProjectile *ms_apProjectile[MAX_PROJECTILES];
    static void Initialise();
    static void Shutdown();
    static CProjectileInfo *GetProjectileInfo(int32 i);
    void RemoveFXSystem(bool8 instantly);
    static bool AddProjectile(CEntity *pEntProjOwner, eWeaponType ProjType, CVector vecInitialPosition,
                              float ThrowForce, CVector *pFireDirn, CEntity *pTargetEntity);
    static void RemoveProjectile(CProjectileInfo *pProjInfo, CProjectile *pProj);
    static void RemoveNotAdd(CEntity *pProjOwner, eWeaponType ProjType, CVector vecPosn);
    static void Update();
    static bool IsProjectileInRange(float MinX, float MaxX, float MinY, float MaxY, float MinZ, float MaxZ,
                                    bool bRemoveThem);
    static void RemoveDetonatorProjectiles();
    static void RemoveAllProjectiles();
    static bool RemoveIfThisIsAProjectile(CObject *pObject);
};

extern CProjectileInfo gaProjectileInfo[MAX_PROJECTILES];
