#include "ObjectData.h"
#include "Object.h"
#include "../ModelInfo/ModelInfo.h"
#include "../Collision/ColModel.h"

CObjectInfo CObjectData::ms_aObjectInfo[160];

void CObjectData::SetObjectData(int32 nModelIndex, CObject &obj)
{
    if (CModelInfo::GetModelInfo(nModelIndex)->IsDynamic())
    {
        CObjectInfo &info = ms_aObjectInfo[CModelInfo::GetModelInfo(nModelIndex)->GetDynamicIndex()];
        obj.m_pObjectInfo = &info;

        obj.SetMass(info.m_fMass);
        obj.SetTurnMass(info.m_fTurnMass);
        obj.SetAirResistance(info.m_fAirResistance);
        obj.SetElasticity(info.m_fElasticity);
        obj.SetBuoyancyConstant(info.m_fBuoyancyConstant);
        obj.SetDamageEffect(info.m_nCollisionDamageEffect);

        if (info.m_fMass >= 99998.0f)
        {
            obj.m_nPhysicalFlags.bInfiniteMass = true;
            obj.m_nPhysicalFlags.bInfiniteMassFixed = true;
            obj.m_nPhysicalFlags.bDoGravity = false;

            if (info.m_nCollisionDamageEffect == D_EFFECT_NONE)
                obj.SetIgnoresExplosions(true);
        }

        switch (info.m_nCollisionSpecial)
        {
        case OB_COL_SWINGDOOR:
            obj.m_nPhysicalFlags.bDoorPhysics = true;
            obj.m_nObjectFlags.bWasDoorLocked = false;
            obj.m_nObjectFlags.bDoorOpenedEnough = false;
            break;
        case OB_COL_LOCKDOOR:
            obj.m_nPhysicalFlags.bDoorPhysics = true;
            obj.m_nPhysicalFlags.bInfiniteMass = true;
            obj.m_nPhysicalFlags.bInfiniteMassFixed = true;
            obj.m_nObjectFlags.bWasDoorLocked = true;
            obj.m_nObjectFlags.bDoorOpenedEnough = false;
            break;
        case OB_COL_HANGING:
            obj.m_nPhysicalFlags.bHangingPhysics = true;
            obj.SetCentreOfMass(0.0f, 0.0f, CModelInfo::GetColModel(nModelIndex).GetBoundBoxMin().z * 0.8f);
            break;
        case OB_COL_POOLBALL:
            obj.m_nPhysicalFlags.bPoolBallPhysics = true;
            obj.m_nPhysicalFlags.bDoGravity = false;
            break;
        }
    }
    else
    {
        obj.m_pObjectInfo = &ms_aObjectInfo[0];
        obj.m_fMass = 99999.0f;  // not SetMass: the original inlines no SetMass here (its DWARF)
        obj.SetTurnMass(99999.0f);
        obj.m_nPhysicalFlags.bInfiniteMass = true;
        obj.m_nPhysicalFlags.bInfiniteMassFixed = true;
        obj.m_nPhysicalFlags.bDoGravity = false;
        obj.SetIgnoresExplosions(true);
    }
}
