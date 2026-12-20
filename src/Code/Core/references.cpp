#include "references.h"
#include "Entity.h"
#include "player.h"
#include "Pools.h"
#include "../Objects/CutsceneObject.h"
#include "../Peds/copped.h"
#include "../Peds/PedGroup.h"
#include "../Peds/PlayerPed.h"
#include "../Vehicles/Heli.h"
#include "../Vehicles/Planes.h"

CReference *CReferences::pEmptyList;
CReference CReferences::aRefs[3000];

void CReferences::Init()
{
    Int16 C;

    pEmptyList = &aRefs[0];

    for (C = 0; C < 3000; C++)
    {
        aRefs[C].pNext = &aRefs[C] + 1;
        aRefs[C].ppReferenceAddress = NULL;
    }

    aRefs[3000 - 1].pNext = NULL;
}

Int32 CReferences::ListSize(CReference *pListHead)
{
    CReference *pRef = pListHead;
    Int32 Size = 0;

    while (pRef)
    {
        pRef = pRef->pNext;
        Size++;
    }

    return Size;
}

void CEntity::RegisterReference(CEntity **ppAddress)
{
    if (GetIsTypeBuilding() && !m_nFlags.bIsTempBuilding && !m_nFlags.bIsProcObject && !m_iplIndex)
        return;

    CReference *pRef, *pNewRef;

    pRef = pReferences;
    while (pRef)
    {
        if (pRef->ppReferenceAddress == (void **)ppAddress)
            return;
        pRef = pRef->pNext;
    }

    CEntity *pEntity;

    if (!CReferences::pEmptyList)
    {
        {
            CPedPool &pedPool = CPools::GetPedPool();
            int32 i = pedPool.GetSize();
            while (i--)
            {
                pEntity = pedPool.GetSlot(i);
                if (pEntity)
                {
                    pEntity->PruneReferences();
                    if (CReferences::pEmptyList)
                        break;
                }
            }
        }

        if (!CReferences::pEmptyList)
        {
            CVehiclePool &vehiclePool = CPools::GetVehiclePool();
            int32 i = vehiclePool.GetSize();
            while (i--)
            {
                pEntity = vehiclePool.GetSlot(i);
                if (pEntity)
                {
                    pEntity->PruneReferences();
                    if (CReferences::pEmptyList)
                        break;
                }
            }
        }

        if (!CReferences::pEmptyList)
        {
            CObjectPool &objectPool = CPools::GetObjectPool();
            int32 i = objectPool.GetSize();
            while (i--)
            {
                pEntity = objectPool.GetSlot(i);
                if (pEntity)
                {
                    pEntity->PruneReferences();
                    if (CReferences::pEmptyList)
                        break;
                }
            }
        }
    }

    if (CReferences::pEmptyList)
    {
        pNewRef = CReferences::pEmptyList;
        CReferences::pEmptyList = pNewRef->pNext;
        pNewRef->pNext = pReferences;
        pReferences = pNewRef;
        pNewRef->ppReferenceAddress = (void **)ppAddress;
    }
}

void CEntity::CleanUpOldReference(CEntity **ppAddress)
{
    if (pReferences)
    {
        CReference *pRef, **ppOldRef;

        ppOldRef = &pReferences;
        pRef = pReferences;
        while (pRef)
        {
            if (pRef->ppReferenceAddress == (void **)ppAddress)
            {
                *ppOldRef = pRef->pNext;
                pRef->pNext = CReferences::pEmptyList;
                CReferences::pEmptyList = pRef;
                pRef->ppReferenceAddress = NULL;
                return;
            }
            ppOldRef = &pRef->pNext;
            pRef = pRef->pNext;
        }
    }
}

void CEntity::ResolveReferences()
{
    CReference *pRef, *pLastRef;

    for (pRef = pReferences; pRef; pRef = pRef->pNext)
    {
        if (*pRef->ppReferenceAddress == this)
            *pRef->ppReferenceAddress = NULL;
    }

    pRef = pReferences;
    if (pRef)
    {
        while (pRef)
        {
            pLastRef = pRef;
            pRef->ppReferenceAddress = NULL;
            pRef = pRef->pNext;
        }
        pLastRef->pNext = CReferences::pEmptyList;
        CReferences::pEmptyList = pReferences;
        pReferences = NULL;
    }
}

void CEntity::PruneReferences()
{
    CReference *pRef, **ppRef, *pNextRef;
    int count = 0;

    ppRef = &pReferences;
    pRef = pReferences;
    while (pRef)
    {
        if (*pRef->ppReferenceAddress == this)
        {
            ppRef = &pRef->pNext;
            pRef = pRef->pNext;
        }
        else
        {
            pNextRef = pRef->pNext;
            *ppRef = pNextRef;
            pRef->pNext = CReferences::pEmptyList;
            CReferences::pEmptyList = pRef;
            pRef->ppReferenceAddress = NULL;
            pRef = pNextRef;
            count++;
        }
    }
}

void CheckReferences(CEntity *entity)
{
    CReference *pRef, *pNextRef, **ppRef;

    pRef = entity->pReferences;
    int count = 0;
    while (pRef)
    {
        count++;
        pRef = pRef->pNext;
    }
}

void CReferences::RemoveReferencesToPlayer()
{
    if (FindPlayerVehicle(-1, false))
        FindPlayerVehicle(-1, false)->ResolveReferences();

    if (FindPlayerPed(-1))
    {
        FindPlayerPed(-1)->ResolveReferences();
        CPedGroups::ms_groups[FindPlayerPed(-1)->GetPlayerData()->m_PlayerGroup].GetGroupMembership()->SetLeader(
            FindPlayerPed(-1));
        CPedGroups::ms_groups[FindPlayerPed(-1)->GetPlayerData()->m_PlayerGroup].Process();
    }
}

void CReferences::PruneAllReferencesInWorld()
{
    CPedPool &PedPool = CPools::GetPedPool();
    CPed *pPed;
    int32 i = PedPool.GetSize();
    while (i--)
    {
        pPed = PedPool.GetSlot(i);
        if (pPed)
            pPed->PruneReferences();
    }

    CVehiclePool &VehiclePool = CPools::GetVehiclePool();
    CVehicle *pVeh;
    i = VehiclePool.GetSize();
    while (i--)
    {
        pVeh = VehiclePool.GetSlot(i);
        if (pVeh)
            pVeh->PruneReferences();
    }

    CObjectPool &ObjectPool = CPools::GetObjectPool();
    CObject *pObj;
    i = ObjectPool.GetSize();
    while (i--)
    {
        pObj = ObjectPool.GetSlot(i);
        if (pObj)
            pObj->PruneReferences();
    }
}
