#pragma once

#include "../Core/Endianness.h"
#include "../Core/dma.h"
#include "ClumpModelInfo.h"
#include "../../RWMBR/SDK/world/baclump.h"

class CWeaponModelInfo : public CClumpModelInfo
{
    int32 m_weaponInfo;
public:
    CWeaponModelInfo() {}
    virtual void Init();  // vtable 7
    virtual uint8 GetModelType() { return MI_TYPE_WEAPON; }  // vtable 5
    virtual void SetClump(RpClump *pClump);  // vtable 17
    void SetWeaponInfo(int weapon) { m_weaponInfo = weapon; }
    int GetWeaponInfo() { return m_weaponInfo; }
};
