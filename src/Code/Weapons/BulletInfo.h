#pragma once

#include "../Core/dma.h"
#include "../Maths/Vector.h"
#include "WeaponInfo.h"

class CEntity;

class CBulletInfo
{
public:
    eWeaponType m_eBulletType;
    CEntity *m_pEntBulletOwner;
    float m_fTimeExpires;
    bool m_bBulletActive;
    CVector m_vecPosition;
    CVector m_vecVelocity;
    Int16 m_nBulletDamage;
    static void Initialise();
    static void Shutdown();
    static bool AddBullet(CEntity *pEntBulletOwner, eWeaponType BulletType, CVector vecInitialPosition,
                          CVector vecInitialVelocity);
    static void Update();
};
