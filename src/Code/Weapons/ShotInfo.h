#pragma once

#include "../Core/dma.h"
#include "../Maths/Vector.h"
#include "WeaponInfo.h"

#define SHOT_RAND_TABLE_SIZE 20  // name ours, not the original's (unconfirmed)

class CEntity;

class CShotInfo
{
public:
    eWeaponType m_eShotType;
    CVector m_vecShotPosition;
    CVector m_vecShotVelocity;
    float m_fShotRadius;
    CEntity *m_pEntShotOwner;
    float m_fTimeExpires;
    bool m_bShotActive;
    bool m_bSprayPaintDone;
    static float ms_afRandTable[SHOT_RAND_TABLE_SIZE];
    static void Initialise();
    static void Shutdown();
    static bool AddShot(CEntity *pEntShotOwner, eWeaponType eShotType, CVector vecInitialPosition,
                        CVector vecTargetPosition);
    static void Update();
    static Bool8 GetPositionOfPossibleFlame(UInt8 ShotIndex, CVector &vecFlamePosition);
};
