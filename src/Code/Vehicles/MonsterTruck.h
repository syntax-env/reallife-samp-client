// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../Core/Endianness.h"
#include "../Core/dma.h"
#include "Automobile.h"
class CColModel;
class CColPoint;
class CEntity;

class CMonsterTruck : public CAutomobile
{
public:
    float m_aBigTyreCompression[4];
    float m_fWheelRadius;
    static float DUMPER_COL_ANGLEMULT;
    CMonsterTruck(int, UInt8);
    virtual ~CMonsterTruck();  // vtable 0
    virtual void SetupSuspensionLines();  // vtable 49
    virtual void ResetSuspension();  // vtable 68
    virtual void ProcessControl();  // vtable 11
    virtual void ProcessControlCollisionCheck(bool bDoMovement);  // vtable 24
    virtual void ProcessSuspension();  // vtable 71
    virtual void PreRender();  // vtable 18
    virtual bool SetUpWheelColModel(CColModel *pColModel) { return false; }  // vtable 44
    virtual bool BurstTyre(uint8 nWheelPieceType, bool bApplyForce) { return false; }  // vtable 45
    void ExtendSuspension();

protected:
    virtual int32 ProcessEntityCollision(CEntity *pEntity, CColPoint *aColPoints);  // vtable 23
};
