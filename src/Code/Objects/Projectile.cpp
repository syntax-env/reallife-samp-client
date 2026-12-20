#include "Projectile.h"

CProjectile::CProjectile(int32 nModelIndex)
{
    // the members themselves, not CPhysical's setters: the original inlines none (the line table's columns are the
    // assignments')
    m_fMass = 1.0f;
    m_fTurnMass = 1.0f;
    m_fAirResistance = 0.99999f;
    m_fElasticity = 0.75f;
    // 0.0008f is one bit off: the original's constant is a product or quotient (0.8f / 1000.0f and the like)
    m_fBuoyancyConstant = 0.8f / 1000.0f;

    m_nFlags.bTunnelTransition = true;

    SetIsStatic(false);
    SetIgnoresExplosions(true);

    SetModelIndex(nModelIndex);

    // the same value as CHandObject's
    ObjectCreatedBy = GAME_OBJECT;
}

CProjectile::~CProjectile()
{
}
