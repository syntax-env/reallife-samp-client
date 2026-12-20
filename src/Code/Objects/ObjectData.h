// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../Core/dma.h"
#include "../../RWMBR/SDK/src/plcore/batypes.h"

class FxSystemBP_c;

class CObjectInfo
{
public:
    float m_fMass;
    float m_fTurnMass;
    float m_fAirResistance;
    float m_fElasticity;
    float m_fBuoyancyConstant;
    float m_fUprootLimit;
    float m_fCollisionDamageMultiplier;
    uint8 m_nCollisionDamageEffect;
    uint8 m_nCollisionSpecial;
    uint8 m_CamAvoidThis;
    bool8 m_causesExplosion;
    uint8 m_fxMode;
    RwV3d m_fxOffset;
    FxSystemBP_c *m_pFxSysBP;
    float m_smashMult;
    float m_breakVelX;
    float m_breakVelY;
    float m_breakVelZ;
    float m_breakVelRand;
    int32 m_gunBreakMode;
    bool8 m_produceSparks;
};

class CObject;

class CObjectData
{
public:
    static CObjectInfo ms_aObjectInfo[160];
    static void Initialise(char *pFilename, bool bReload);
    static void SetObjectData(int32 nModelIndex, CObject &obj);
};
