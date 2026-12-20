#include "Fire.h"
#include "Camera.h"
#include "Crime.h"
#include "General.h"
#include "Pools.h"
#include "Timer.h"
#include "World.h"
#include "player.h"
#include "../Control/gamelogic.h"
#include "../Control/script.h"
#include "../Effects/fx.h"
#include "../Effects/fxManager.h"
#include "../Effects/fxSystem.h"
#include "../Effects/fxUtils.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Objects/CutsceneObject.h"
#include "../Objects/Object.h"
#include "../Peds/Ped.h"
#include "../Peds/PlayerPed.h"
#include "../Renderer/Shadows.h"
#include "../Renderer/pointlights.h"
#include "../Vehicles/Automobile.h"
#include "../Vehicles/Heli.h"
#include "../Vehicles/Planes.h"
#include "../Vehicles/Vehicle.h"
#include "../Vehicles/WaterLevel.h"
#include <string.h>
#include "ModelIds.h"

// names ours, not the original's (unconfirmed)
#define FIRE_DEFAULT_GENERATIONS 100  // how many times a new fire may spread
#define FIRE_UNLIMITED_GENERATIONS 999999  // m_nMaxGenerationsAllowed's default
#define FIRE_DEFAULT_REMOVAL_DIST 60  // a fire this far from the camera burns out
#define FIRE_GROWTH_RATE 0.002f  // strength gained per time step
#define FIRE_MAX_STRENGTH 3.0f
#define FIRE_STRENGTH_LEVEL_TIME 7000  // ms each strength level burns for
#define FIRE_FADE_TIME 3500.0f  // ms over which the last of a fire's effect fades
#define FIRE_MAX_ACTIVE_TO_SPREAD 25  // a fire only spreads while fewer than this many burn
#define FIRE_MERGE_DIST 3.5f  // two weak fires closer than this merge
#define FIRE_PLAYER_BURN_TIME 2333  // ms the player burns for
#define FIRE_VEHICLE_BURN_TIME 3000  // ms a vehicle burns for, plus up to a second
#define RIOT_FIRE_INTERVAL 500  // ms between the riots' random smoke and fires
#define RIOT_FIRE_BURN_TIME 30000  // ms a riot fire burns for

CFireManager gFireManager;

CFire::CFire()
{
    Initialise();
}

void CFire::Initialise()
{
    m_bActive = false;
    m_bCreatedByScript = false;
    m_bMakesNoise = true;
    m_bBeingExtinguished = false;
    ScriptReferenceIndex = 1;
    m_vLocation = CVector(0.0f, 0.0f, 0.0f);
    m_pEntityOnFire = NULL;
    m_pEntityStartedFire = NULL;
    m_nTimeToBurn = 0;
    m_Strength = 1.0f;
    m_bFirstGeneration = true;
    m_fxSysPtr = NULL;
    m_nNumGenerationsAllowed = FIRE_DEFAULT_GENERATIONS;
    m_RemovalDist = FIRE_DEFAULT_REMOVAL_DIST;
}

CFire::~CFire()
{
}

CFireManager::CFireManager()
{
    Init();
}

CFireManager::~CFireManager()
{
}

void CFireManager::Init()
{
    for (int32 FireNum = 0; FireNum < MAX_FIRES; FireNum++)
        m_Fires[FireNum].Initialise();

    m_nMaxGenerationsAllowed = FIRE_UNLIMITED_GENERATIONS;
}

void CFireManager::Shutdown()
{
    for (int32 FireNum = 0; FireNum < MAX_FIRES; FireNum++)
    {
        m_Fires[FireNum].m_bCreatedByScript = false;
        m_Fires[FireNum].Extinguish();
    }
}

CFire *CFireManager::GetNextFreeFire(Bool8 bCanOverwriteAnExistingFire)
{
    int32 i;

    for (i = 0; i < MAX_FIRES; i++)
    {
        if (!m_Fires[i].m_bActive && !m_Fires[i].m_bCreatedByScript)
            return &m_Fires[i];
    }

    if (bCanOverwriteAnExistingFire)
    {
        for (i = 0; i < MAX_FIRES; i++)
        {
            if (!m_Fires[i].m_bCreatedByScript || !m_Fires[i].m_bFirstGeneration)
            {
                m_Fires[i].m_bCreatedByScript = false;
                m_Fires[i].Extinguish();
                return &m_Fires[i];
            }
        }
    }

    return NULL;
}

UInt16 CFireManager::GetNumOfNonScriptFires()
{
    UInt16 loop;
    UInt16 TotalNonScriptFires = 0;

    for (loop = 0; loop < MAX_FIRES; loop++)
    {
        if (m_Fires[loop].m_bActive && !m_Fires[loop].m_bCreatedByScript)
            TotalNonScriptFires++;
    }

    return TotalNonScriptFires;
}

void CFireManager::Update()
{
    CVector vecLocation;

    for (int32 i = 0; i < MAX_FIRES; i++)
    {
        if (m_Fires[i].m_bActive)
            m_Fires[i].ProcessFire();
    }

    if (CGameLogic::LaRiotsActiveHere())
    {
        if (CTimer::GetTimeInMilliseconds() / RIOT_FIRE_INTERVAL !=
            CTimer::GetPreviousTimeInMilliseconds() / RIOT_FIRE_INTERVAL)
        {
            float Angle = CGeneral::GetRandomNumberInRange(0.0f, TWOPI);
            float distAway = CGeneral::GetRandomNumberInRange(35.0f, 60.0f);
            CVector Coors(CMaths::Sin(Angle) * distAway, CMaths::Cos(Angle) * distAway, 10.0f);
            Coors += TheCamera.GetPosition();

            bool bGroundFound;
            CEntity *pEnt;
            Coors.z = CWorld::FindGroundZFor3DCoord(Coors.x, Coors.y, Coors.z, &bGroundFound, &pEnt);

            CVector camToPt = Coors - TheCamera.GetPosition();
            camToPt.Normalise();
            float dot = DotProduct(camToPt, TheCamera.GetForward());

            if (pEnt && pEnt->m_nFlags.bDontCastShadowsOn)
            {
                if (bGroundFound && Coors.z > 0.5f)
                {
                    if (dot > 0.2 || CGeneral::GetRandomTrueFalse())
                    {
                        FxSystem_c *pFxSys = g_fxMan.CreateFxSystem("riot_smoke", &Coors, NULL, true);
                        if (pFxSys)
                            pFxSys->PlayAndKill();
                    }
                    else
                    {
                        // the DWARF's range is 0.5-2.5 (the inlined call's constant min and max); the compiled call
                        // never stores the size argument, so either range gives these bytes
                        StartFire(Coors, CGeneral::GetRandomNumberInRange(0.5f, 2.5f), false, NULL, RIOT_FIRE_BURN_TIME,
                                  5, false);
                    }
                }
            }
        }
    }

    bool bFireUsed[MAX_FIRES];
    Int32 FiresLeft = 0;

    for (Int32 C = 0; C < MAX_FIRES; C++)
    {
        bFireUsed[C] = false;
        if (m_Fires[C].m_bActive)
            FiresLeft++;
    }

    while (FiresLeft > 0)
    {
        CVector GroupCenter;
        Int32 TotalWeight;
        Int32 BiggestFire = -1;
        float BiggestStrength = -1.0f;

        for (Int32 C = 0; C < MAX_FIRES; C++)
        {
            if (!bFireUsed[C] && m_Fires[C].m_bActive && m_Fires[C].m_Strength > BiggestStrength)
            {
                BiggestStrength = m_Fires[C].m_Strength;
                BiggestFire = C;
            }
        }

        // GroupCenter is never read (it keeps no location). Zeroed through a CVector temporary, not copied from
        // m_Fires[BiggestFire] (which reorders the loops' phis); summing the weighted positions into it on the blank
        // line 359 (between Weight and TotalWeight) gives the same code.
        GroupCenter = CVector(0.0f, 0.0f, 0.0f);
        TotalWeight = 0;
        float TotalStrength = 0.0f;

        for (Int32 C = 0; C < MAX_FIRES; C++)
        {
            if (!bFireUsed[C] && m_Fires[C].m_bActive &&
                (m_Fires[C].m_vLocation - m_Fires[BiggestFire].m_vLocation).Magnitude2D() < 6.0f)
            {
                TotalStrength += m_Fires[C].m_Strength;
                Int32 Weight = CMaths::Ceil(m_Fires[C].m_Strength);
                TotalWeight += Weight;
                bFireUsed[C] = true;
                FiresLeft--;
            }
        }

        if (TotalWeight != 0 && TotalStrength > 4.0f)
        {
            // Unused (the colours are computed in the call). The DWARF has them at function scope with no location, as a
            // function-local static's debug info is: no allocas, so the loops' phis keep the original's order.
            static UInt8 R2;
            static UInt8 G2;
            static UInt8 B2;
            float Size = MIN(TotalStrength - 6.0f + 3.0f, 7.0f);
            float Random = CGeneral::GetRandomNumberInRange(0.6f, 1.0f);
            CVector TempCoors = m_Fires[BiggestFire].m_vLocation;
            TempCoors.z += 5.0f;
            CShadows::StoreStaticShadow((u_native)&m_Fires[BiggestFire], SHAD_TYPE_ADDITIVE, gpShadowExplosionTex,
                                        &TempCoors, Size * 1.2f, 0.0f, 0.0f, Size * -1.2f, 0, 64 * Random, 50 * Random,
                                        32 * Random, 10.0f, 1.0f, 40.0f, false, 0.0f);
        }
    }
}

CFire *CFireManager::FindNearestFire(const CVector &vSearchPosition, const bool bRequireUnattendedFire,
                                     const bool bRequireNonScriptFire)
{
    float fMinDistSquared = FLT_MAX;
    CFire *pNearestFire = NULL;
    int i;

    for (i = 0; i < MAX_FIRES; i++)
    {
        CFire &fire = m_Fires[i];

        if (fire.m_bActive && (!bRequireNonScriptFire || !fire.m_bCreatedByScript))
        {
            if (!bRequireUnattendedFire || !fire.m_bBeingExtinguished)
            {
                if (fire.m_pEntityOnFire && fire.m_pEntityOnFire->GetType() == ENTITY_TYPE_PED)
                    continue;

                CVector vDiff;
                vDiff.FromSubtract(fire.m_vLocation, vSearchPosition);
                vDiff.z = 0.0f;

                const float fDistSquared = vDiff.MagnitudeSqr();
                if (fDistSquared < fMinDistSquared)
                {
                    fMinDistSquared = fDistSquared;
                    pNearestFire = &fire;
                }
            }
        }
    }

    return pNearestFire;
}

CFire *CFireManager::StartFire(CVector vecLocation, float fFireSize, bool8 bExtinguishEnabled,
                               CEntity *pStartedFireEntity, UInt32 ArgBurnTime, Int8 NumGenerationsAllowed,
                               Bool8 bReportFire)
{
    float WaterZ;

    if (CWaterLevel::GetWaterLevelNoWaves(vecLocation.x, vecLocation.y, vecLocation.z, &WaterZ, NULL, NULL) == true)
    {
        if (WaterZ > vecLocation.z)
            return NULL;
    }

    CFire *pNewFire = GetNextFreeFire(false);
    if (pNewFire == NULL)
        return NULL;

    pNewFire->m_bActive = true;
    pNewFire->m_bCreatedByScript = false;
    pNewFire->m_bMakesNoise = true;
    pNewFire->m_bFirstGeneration = true;
    pNewFire->m_vLocation = vecLocation;
    pNewFire->m_nTimeToBurn =
        CTimer::GetTimeInMilliseconds() + ArgBurnTime * CGeneral::GetRandomNumberInRange(1.0f, 1.3f);
    TIDYREF(pNewFire->m_pEntityOnFire, &pNewFire->m_pEntityOnFire);
    pNewFire->m_pEntityOnFire = NULL;
    pNewFire->m_bBeingExtinguished = false;
    TIDYREF(pNewFire->m_pEntityStartedFire, &pNewFire->m_pEntityStartedFire);
    pNewFire->m_pEntityStartedFire = pStartedFireEntity;
    pNewFire->m_nNumGenerationsAllowed = NumGenerationsAllowed < gFireManager.m_nMaxGenerationsAllowed
                                             ? NumGenerationsAllowed
                                             : gFireManager.m_nMaxGenerationsAllowed;
    pNewFire->m_Strength = 1.0f;

    if (pStartedFireEntity)
        REGREF(pStartedFireEntity, &pNewFire->m_pEntityStartedFire);

    pNewFire->CreateFxSysForStrength(&pNewFire->m_vLocation, NULL);

    return pNewFire;
}

CFire *CFireManager::StartFire(CEntity *pBurningEntity, CEntity *pStartedFireEntity, float fFireSize,
                               bool8 bExtinguishEnabled, UInt32 ArgBurnTime, Int8 NumGenerationsAllowed)
{
    CFire *pNewFire;
    CPed *pBurningPed;
    CVehicle *pBurningVehicle;
    CObject *pBurningObject;

    if (pBurningEntity->GetIsTypePed())
    {
        pBurningPed = (CPed *)pBurningEntity;
        if (pBurningPed->m_pFire)
            return NULL;
        if (pBurningPed->IsPedInControl() != true)
            return NULL;
        if (pBurningPed->m_nPhysicalFlags.bNotDamagedByFlames)
            return NULL;
    }
    else if (pBurningEntity->GetIsTypeVehicle())
    {
        pBurningVehicle = (CVehicle *)pBurningEntity;
        if (pBurningVehicle->m_pFire)
            return NULL;
        if (pBurningVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR &&
            ((CAutomobile *)pBurningVehicle)->Damage.GetEngineStatus() >= 225)
            return NULL;
        if (pBurningVehicle->m_nPhysicalFlags.bNotDamagedByFlames)
            return NULL;
    }
    else if (pBurningEntity->GetIsTypeObject())
    {
        pBurningObject = (CObject *)pBurningEntity;
        if (pBurningObject->m_pFire)
            return NULL;
    }

    pNewFire = GetNextFreeFire(false);
    if (pNewFire)
    {
        if (pBurningEntity->GetIsTypePed())
        {
            pBurningPed = (CPed *)pBurningEntity;
            pBurningPed->m_pFire = pNewFire;
            if (pBurningPed == FindPlayerPed(-1))
            {
            }

            if (pStartedFireEntity)
            {
                if (pBurningPed->m_nPedType == PEDTYPE_COP)
                    CCrime::ReportCrime(CRIME_COP_SET_ON_FIRE, pBurningPed, (CPed *)pStartedFireEntity);
                else
                    CCrime::ReportCrime(CRIME_PED_SET_ON_FIRE, pBurningPed, (CPed *)pStartedFireEntity);
            }
        }
        else if (pBurningEntity->GetIsTypeVehicle())
        {
            CVehicle *pVehicle = (CVehicle *)pBurningEntity;
            pVehicle->m_pFire = pNewFire;
            if (pStartedFireEntity)
                CCrime::ReportCrime(CRIME_CAR_SET_ON_FIRE, pVehicle, (CPed *)pStartedFireEntity);
        }
        else if (pBurningEntity->GetIsTypeObject())
        {
            CObject *pObject = (CObject *)pBurningEntity;
            pObject->m_pFire = pNewFire;
        }

        CVector vecLocation = pBurningEntity->GetPosition();
        pNewFire->m_bActive = true;
        pNewFire->m_bCreatedByScript = false;
        pNewFire->m_bBeingExtinguished = false;
        pNewFire->m_bFirstGeneration = true;
        pNewFire->m_vLocation = vecLocation;
        pNewFire->m_Strength = 1.0f;

        if (pBurningEntity->GetIsTypePed() && ((CPed *)pBurningEntity)->IsPlayer())
            pNewFire->m_nTimeToBurn = CTimer::GetTimeInMilliseconds() + FIRE_PLAYER_BURN_TIME;
        else if (pBurningEntity->GetType() == ENTITY_TYPE_VEHICLE)
            pNewFire->m_nTimeToBurn =
                CTimer::GetTimeInMilliseconds() + CGeneral::GetRandomNumberInRange(0, 1000) + FIRE_VEHICLE_BURN_TIME;
        else
            pNewFire->m_nTimeToBurn =
                CTimer::GetTimeInMilliseconds() + ArgBurnTime + CGeneral::GetRandomNumberInRange(0, 1000);

        TIDYREF(pNewFire->m_pEntityOnFire, &pNewFire->m_pEntityOnFire);
        pNewFire->m_pEntityOnFire = pBurningEntity;
        REGREF(pBurningEntity, &pNewFire->m_pEntityOnFire);

        TIDYREF(pNewFire->m_pEntityStartedFire, &pNewFire->m_pEntityStartedFire);
        pNewFire->m_pEntityStartedFire = pStartedFireEntity;
        if (pStartedFireEntity)
            REGREF(pStartedFireEntity, &pNewFire->m_pEntityStartedFire);

        pNewFire->m_bMakesNoise = true;
        pNewFire->m_nNumGenerationsAllowed = NumGenerationsAllowed < gFireManager.m_nMaxGenerationsAllowed
                                                 ? NumGenerationsAllowed
                                                 : gFireManager.m_nMaxGenerationsAllowed;

        pNewFire->CreateFxSysForStrength(&pNewFire->m_vLocation, NULL);

        // the DWARF declares posFire here (line 716, no location), with no code left after it
        CVector posFire;
    }

    return pNewFire;
}

bool CFireManager::PlentyFiresAvailable()
{
    Int32 FreeFires = 0;

    for (Int32 C = 0; C < MAX_FIRES; C++)
    {
        if (!m_Fires[C].m_bActive)
        {
            FreeFires++;
            if (FreeFires > 5)
                return true;
        }
    }

    return false;
}

void CFire::ProcessFire()
{
    CVector ShadowCoors;
    float OldStrength = m_Strength;

    m_Strength = m_Strength + CTimer::GetTimeStep() * FIRE_GROWTH_RATE < FIRE_MAX_STRENGTH
                     ? m_Strength + CTimer::GetTimeStep() * FIRE_GROWTH_RATE
                     : FIRE_MAX_STRENGTH;

    if ((Int32)OldStrength != (Int32)m_Strength)
        m_Strength = OldStrength;

    if (m_pEntityOnFire)
    {
        m_vLocation = m_pEntityOnFire->GetPosition();

        switch (m_pEntityOnFire->GetType())
        {
        case ENTITY_TYPE_PED:
        {
            CPed *pPed = (CPed *)m_pEntityOnFire;

            if (pPed->m_pFire != this)
            {
                Extinguish();
                return;
            }

            if (pPed->GetPedState() == PED_DIE || pPed->GetPedState() == PED_DEAD)
                m_vLocation.z -= 1.0f;

            if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle)
            {
                if (pPed->m_pMyVehicle->GetModelIndex() != MODEL_FIRETRUK &&
                    pPed->m_pMyVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR)
                    pPed->m_pMyVehicle->m_nHealth = 75.0f;
            }
            else if (!pPed->IsPlayer() && !pPed->IsAlive())
            {
                pPed->m_nPhysicalFlags.bRenderScorched = true;
            }
            break;
        }
        case ENTITY_TYPE_VEHICLE:
        {
            // no local here: the DWARF's only pVehicle is the vehicle loop's below
            if (((CVehicle *)m_pEntityOnFire)->m_pFire != this)
            {
                Extinguish();
                return;
            }

            if (!m_bCreatedByScript)
                ((CVehicle *)m_pEntityOnFire)
                    ->InflictDamage(m_pEntityStartedFire, WEAPONTYPE_FLAMETHROWER, CTimer::GetTimeStep() * 1.2f,
                                    CVector(0.0f, 0.0f, 0.0f));

            if (((CVehicle *)m_pEntityOnFire)->GetBaseVehicleType() == VEHICLE_TYPE_CAR)
            {
                CVector offsetVec = ((CVehicleModelInfo *)CModelInfo::GetModelInfo(m_pEntityOnFire->GetModelIndex()))
                                        ->GetPosnOnVehicle(VEHICLE_HEADLIGHTS_POSN);
                offsetVec.z += 0.15f;
                m_vLocation = m_pEntityOnFire->GetMatrix() * offsetVec;
            }
            break;
        }
        }

        if (m_fxSysPtr)
        {
            CVector pos = m_vLocation + ((CPhysical *)m_pEntityOnFire)->m_vecMoveSpeed * (CTimer::GetTimeStep() * 2.0f);
            m_fxSysPtr->SetOffsetPos(&pos);
        }
    }

    if (m_pEntityOnFire == NULL || m_pEntityOnFire->GetType() != ENTITY_TYPE_VEHICLE)
    {
        if (!FindPlayerVehicle(-1, false) && !FindPlayerPed(-1)->m_pFire &&
            !FindPlayerPed(-1)->m_nPhysicalFlags.bNotDamagedByFlames && !FindPlayerPed(-1)->m_pAttachToEntity)
        {
            CVector Diff = FindPlayerPed(-1)->GetPosition() - m_vLocation;
            if (Diff.MagnitudeSqr() < 1.2f)
            {
                FindPlayerPed(-1)->DoStuffToGoOnFire();
                gFireManager.StartFire(FindPlayerPed(-1), m_pEntityStartedFire, 0.8f, false, 7000, 100);
            }
        }
    }

    if ((CGeneral::GetRandomNumber() & 31) == 0)
    {
        CVehiclePool &VehPool = CPools::GetVehiclePool();
        CVehicle *pVehicle;

        int32 i = VehPool.GetSize();
        while (i--)
        {
            pVehicle = VehPool.GetSlot(i);
            if (pVehicle && !pVehicle->m_pFire && pVehicle->GetModelIndex() != MODEL_FIRETRUK)
            {
                if ((pVehicle->GetPosition() - m_vLocation).Magnitude() < 2.0f)
                {
                    if (pVehicle->GetVehicleType() == VEHICLE_TYPE_BMX)
                    {
                        FindPlayerPed(-1)->DoStuffToGoOnFire();
                        gFireManager.StartFire(FindPlayerPed(-1), m_pEntityStartedFire, 0.8f, false, 7000, 100);
                        pVehicle->BurstTyre(pVehicle->FindTyreNearestPoint(m_vLocation.x, m_vLocation.y) +
                                                COLPOINT_PIECETYPE_FRONTLEFTWHEEL,
                                            false);
                    }
                    else
                        gFireManager.StartFire(pVehicle, m_pEntityStartedFire, 0.8f, false, 7000, 0);
                }
            }
        }
    }

    if ((CGeneral::GetRandomNumber() & 3) == 0)
    {
        CObjectPool &ObjPool = CPools::GetObjectPool();
        CObject *pObject;

        int32 i = ObjPool.GetSize();
        while (i--)
        {
            pObject = ObjPool.GetSlot(i);
            if (pObject && (pObject->GetPosition() - m_vLocation).Magnitude() < 3.0f)
                pObject->ObjectFireDamage(CTimer::GetTimeStep() * 24.0f, m_pEntityStartedFire);
        }
    }

    if (m_nNumGenerationsAllowed > 0 && (CGeneral::GetRandomNumber() & 127) == 0)
    {
        int32 numFiresActive = 0;
        for (int32 i = 0; i < MAX_FIRES; i++)
        {
            if (gFireManager.m_Fires[i].m_bActive)
                numFiresActive++;
        }

        if (numFiresActive < FIRE_MAX_ACTIVE_TO_SPREAD)
        {
            CVector RandomOffset(CGeneral::GetRandomNumberInRange(-1.0f, 1.0f),
                                 CGeneral::GetRandomNumberInRange(-1.0f, 1.0f), 0.0f);
            RandomOffset.Normalise();
            RandomOffset *= CGeneral::GetRandomNumberInRange(2.0f, 3.0f);
            RandomOffset += m_vLocation;
            RandomOffset.z += 2.0f;

            CCreepingFire::TryToStartFireAtCoors(RandomOffset, m_nNumGenerationsAllowed - 1, false, m_bCreatedByScript,
                                                 10.0f);
        }
    }

    if (m_Strength <= 2.0f && m_nNumGenerationsAllowed && (CGeneral::GetRandomNumber() & 15) == 0)
    {
        Int32 RandomFire = CGeneral::GetRandomNumberInRange(0, MAX_FIRES);

        if (&gFireManager.m_Fires[RandomFire] != this && gFireManager.m_Fires[RandomFire].m_bActive &&
            !gFireManager.m_Fires[RandomFire].m_bCreatedByScript && gFireManager.m_Fires[RandomFire].m_Strength <= 1.0f)
        {
            if ((m_vLocation - gFireManager.m_Fires[RandomFire].m_vLocation).Magnitude() < FIRE_MERGE_DIST)
            {
                m_vLocation = 0.7f * m_vLocation + 0.3f * gFireManager.m_Fires[RandomFire].m_vLocation;
                m_Strength += 1.0f;
                m_nTimeToBurn = m_nTimeToBurn > CTimer::GetTimeInMilliseconds() + FIRE_STRENGTH_LEVEL_TIME
                                    ? m_nTimeToBurn
                                    : CTimer::GetTimeInMilliseconds() + FIRE_STRENGTH_LEVEL_TIME;
                CreateFxSysForStrength(&m_vLocation, NULL);
                m_nNumGenerationsAllowed =
                    m_nNumGenerationsAllowed < gFireManager.m_Fires[RandomFire].m_nNumGenerationsAllowed
                        ? m_nNumGenerationsAllowed
                        : gFireManager.m_Fires[RandomFire].m_nNumGenerationsAllowed;
                gFireManager.m_Fires[RandomFire].Extinguish();
            }
        }
    }

    if (m_fxSysPtr)
    {
        float fireLevel =
            m_Strength - (Int32)m_Strength < (m_nTimeToBurn - CTimer::GetTimeInMilliseconds()) / FIRE_FADE_TIME
                ? m_Strength - (Int32)m_Strength
                : (m_nTimeToBurn - CTimer::GetTimeInMilliseconds()) / FIRE_FADE_TIME;
        m_fxSysPtr->SetConstTime(true, fireLevel);
    }

    if ((CTimer::GetTimeInMilliseconds() < m_nTimeToBurn &&
         (TheCamera.GetPosition() - m_vLocation).Magnitude2D() < m_RemovalDist) ||
        m_bCreatedByScript)
    {
        int16 Brightness = (CGeneral::GetRandomNumber() & 15) + 64;

        // The original's line 1028 loads m_vLocation.z at column 15 (the `=` of this copy at depth 2), and the DWARF
        // lists ShadowCoors with no location: the shadow these coordinates were for is gone. arm64 keeps that z load
        // ahead of the AddLight copy's x and y. The z offset is unconfirmed (any constant gives the same code).
        ShadowCoors = m_vLocation;
        ShadowCoors.z += 0.5f;

        CPointLights::AddLight(CPointLights::PLTYPE_POINTLIGHT, m_vLocation, CVector(0.0f, 0.0f, 0.0f), 8.0f,
                               Brightness / 512.0f, Brightness / 512.0f, 0.0f, CPointLights::FOGEFF_OFF, false, NULL);
    }
    else
    {
        if (m_Strength <= 1.0f)
            Extinguish();
        else
        {
            m_Strength -= 1.0f;
            m_nTimeToBurn = CTimer::GetTimeInMilliseconds() + FIRE_STRENGTH_LEVEL_TIME;
            CreateFxSysForStrength(&m_vLocation, NULL);
        }
    }
}

void CFire::CreateFxSysForStrength(RwV3d *vecPosition, RwMatrix *parentMat)
{
    if (m_fxSysPtr)
    {
        m_fxSysPtr->Kill();
        m_fxSysPtr = NULL;
    }

    // three calls in the original (lines 1068-1078), merged into one by the compiler
    if (m_Strength <= 1.0f)
    {
        m_fxSysPtr = g_fxMan.CreateFxSystem((char *)"fire", vecPosition, parentMat, true);
    }
    else if (m_Strength <= 2.0f)
    {
        m_fxSysPtr = g_fxMan.CreateFxSystem((char *)"fire_med", vecPosition, parentMat, true);
    }
    else
    {
        m_fxSysPtr = g_fxMan.CreateFxSystem((char *)"fire_large", vecPosition, parentMat, true);
    }

    if (m_fxSysPtr)
        m_fxSysPtr->Play();
}

void CFire::Extinguish()
{
    if (m_bActive)
    {
        m_nTimeToBurn = 0;
        m_bActive = false;
        m_bBeingExtinguished = false;
        m_bFirstGeneration = true;

        if (m_fxSysPtr)
        {
            m_fxSysPtr->Kill();
            m_fxSysPtr = NULL;
        }

        if (m_pEntityOnFire)
        {
            switch (m_pEntityOnFire->GetType())
            {
            case ENTITY_TYPE_PED:
            {
                CPed *pPed = (CPed *)m_pEntityOnFire;
                pPed->m_pFire = NULL;
                break;
            }
            case ENTITY_TYPE_VEHICLE:
            {
                CVehicle *pVehicle = (CVehicle *)m_pEntityOnFire;
                pVehicle->m_pFire = NULL;
                break;
            }
            }

            TIDYREF(m_pEntityOnFire, &m_pEntityOnFire);
            m_pEntityOnFire = NULL;
        }
    }
}

void CFireManager::ExtinguishPoint(CVector Coors, float Radius)
{
    for (int32 FireIndex = 0; FireIndex < MAX_FIRES; FireIndex++)
    {
        if (m_Fires[FireIndex].m_bActive)
        {
            const float DistSqr =
                (Coors.x - m_Fires[FireIndex].m_vLocation.x) * (Coors.x - m_Fires[FireIndex].m_vLocation.x) +
                (Coors.y - m_Fires[FireIndex].m_vLocation.y) * (Coors.y - m_Fires[FireIndex].m_vLocation.y) +
                (Coors.z - m_Fires[FireIndex].m_vLocation.z) * (Coors.z - m_Fires[FireIndex].m_vLocation.z);

            if (DistSqr < Radius * Radius)
            {
                m_Fires[FireIndex].m_bCreatedByScript = false;
                m_Fires[FireIndex].Extinguish();
            }
        }
    }
}

bool CFireManager::ExtinguishPointWithWater(CVector Coors, float Radius, float fStrength)
{
    bool8 foundFireToExtinguish = false;

    for (int32 FireIndex = 0; FireIndex < MAX_FIRES; FireIndex++)
    {
        if (m_Fires[FireIndex].m_bActive)
        {
            const float DistSqr =
                (Coors.x - m_Fires[FireIndex].m_vLocation.x) * (Coors.x - m_Fires[FireIndex].m_vLocation.x) +
                (Coors.y - m_Fires[FireIndex].m_vLocation.y) * (Coors.y - m_Fires[FireIndex].m_vLocation.y) +
                (Coors.z - m_Fires[FireIndex].m_vLocation.z) * (Coors.z - m_Fires[FireIndex].m_vLocation.z);

            if (DistSqr < Radius * Radius)
            {
                float OldStrength = m_Fires[FireIndex].m_Strength;

                float fWaterPower = fStrength / 50.0f * CTimer::GetTimeStep();

                if (CTheScripts::pActiveScripts && (!strcmp(CTheScripts::pActiveScripts->ScriptName, "firetru") ||
                                                    !strcmp(CTheScripts::pActiveScripts->pNext->ScriptName, "firetru")))
                    fWaterPower *= 24.0f;

                m_Fires[FireIndex].m_Strength = OldStrength - fWaterPower;

                if (EVERY_N_FRAMES(4))
                {
                    RwV3d pos = m_Fires[FireIndex].m_vLocation;
                    pos.x += ((CGeneral::GetRandomNumber() & 255) - 128) * 0.01f;
                    pos.y += ((CGeneral::GetRandomNumber() & 255) - 128) * 0.01f;
                    pos.z += (CGeneral::GetRandomNumber() & 255) * 0.005f;

                    RwV3d vel1 = {0.0f, 0.0f, 0.8f};
                    RwV3d vel2 = {0.0f, 0.0f, 1.4f};

                    FxPrtMult_c fxMults(1.0f, 1.0f, 1.0f, 0.6f, 0.75f, 0.0f, 0.4f);

                    g_fx.m_fxSysSmoke2->AddParticle(&pos, &vel1, 0.0f, &fxMults, -1.0f, 1.2f, 0.6f, false);
                    g_fx.m_fxSysSmoke2->AddParticle(&pos, &vel2, 0.0f, &fxMults, -1.0f, 1.2f, 0.6f, false);

                    m_Fires[FireIndex].m_bBeingExtinguished = true;
                }

                if (m_Fires[FireIndex].m_Strength < 0.0f)
                    m_Fires[FireIndex].Extinguish();
                else if ((Int32)OldStrength != (Int32)m_Fires[FireIndex].m_Strength)
                    m_Fires[FireIndex].CreateFxSysForStrength(&m_Fires[FireIndex].m_vLocation, NULL);

                foundFireToExtinguish = true;
            }
        }
    }

    return foundFireToExtinguish;
}

Int32 CFireManager::StartScriptFire(const CVector &Coors, CEntity *pEntity, float fFireSize, bool8 bExtinguishEnabled,
                                    Int8 NumGenerationsAllowed, Int32 Strength)
{
    CFire *pNewFire;
    CPed *pBurningPed;
    CVehicle *pBurningVehicle;
    Int32 FireIndex, UniqueID;

    if (pEntity)
    {
        if (pEntity->GetIsTypePed())
        {
            pBurningPed = (CPed *)pEntity;
            if (pBurningPed->m_pFire)
            {
                pBurningPed->m_pFire->m_bCreatedByScript = false;
                pBurningPed->m_pFire->Extinguish();
            }
        }
        else if (pEntity->GetIsTypeVehicle())
        {
            pBurningVehicle = (CVehicle *)pEntity;
            if (pBurningVehicle->m_pFire)
            {
                pBurningVehicle->m_pFire->m_bCreatedByScript = false;
                pBurningVehicle->m_pFire->Extinguish();
            }

            if (pBurningVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR)
            {
                if (((CAutomobile *)pBurningVehicle)->Damage.GetEngineStatus() >= 225)
                    ((CAutomobile *)pBurningVehicle)->Damage.SetEngineStatus(215);
            }
        }
    }

    pNewFire = GetNextFreeFire(true);
    if (pNewFire == NULL)
        return -1;

    pNewFire->m_bActive = true;
    pNewFire->m_bCreatedByScript = true;
    pNewFire->m_bMakesNoise = true;
    pNewFire->m_vLocation = Coors;
    pNewFire->m_bBeingExtinguished = false;
    pNewFire->m_bFirstGeneration = true;
    pNewFire->m_nNumGenerationsAllowed = NumGenerationsAllowed < gFireManager.m_nMaxGenerationsAllowed
                                             ? NumGenerationsAllowed
                                             : gFireManager.m_nMaxGenerationsAllowed;

    TIDYREF(pNewFire->m_pEntityOnFire, &pNewFire->m_pEntityOnFire);
    pNewFire->m_pEntityOnFire = pEntity;
    if (pEntity)
        REGREF(pEntity, &pNewFire->m_pEntityOnFire);

    TIDYREF(pNewFire->m_pEntityStartedFire, &pNewFire->m_pEntityStartedFire);
    pNewFire->m_pEntityStartedFire = NULL;

    pNewFire->m_Strength = Strength;

    if (pEntity)
    {
        CVector posFire;
        posFire.x = posFire.y = posFire.z = 0.0f;

        if (pEntity->GetIsTypePed())
        {
            ((CPed *)pEntity)->m_pFire = pNewFire;
            posFire = pEntity->GetPosition();
            pNewFire->CreateFxSysForStrength(&posFire, NULL);
        }
        else if (pEntity->GetIsTypeVehicle())
        {
            ((CVehicle *)pEntity)->m_pFire = pNewFire;
            posFire = pEntity->GetPosition();
            pNewFire->CreateFxSysForStrength(&posFire, NULL);
        }
    }
    else
        pNewFire->CreateFxSysForStrength((RwV3d *)&Coors, NULL);

    FireIndex = pNewFire - m_Fires;
    UniqueID = CTheScripts::GetNewUniqueScriptThingIndex(FireIndex, 5);

    return UniqueID;
}

bool8 CFireManager::IsScriptFireExtinguished(Int16 FireNum)
{
    return !m_Fires[FireNum].m_bActive;
}

void CFireManager::RemoveScriptFire(Int16 FireNum)
{
    if (m_Fires[FireNum].m_bCreatedByScript)
    {
        m_Fires[FireNum].m_bCreatedByScript = false;
        m_Fires[FireNum].Extinguish();
    }
}

void CFireManager::RemoveAllScriptFires()
{
    for (int32 FireNum = 0; FireNum < MAX_FIRES; FireNum++)
    {
        if (m_Fires[FireNum].m_bCreatedByScript)
        {
            m_Fires[FireNum].m_bCreatedByScript = false;
            m_Fires[FireNum].Extinguish();
        }
    }
}

void CFireManager::ClearAllScriptFireFlags()
{
    for (int32 FireNum = 0; FireNum < MAX_FIRES; FireNum++)
        m_Fires[FireNum].m_bCreatedByScript = false;
}

void CFireManager::SetScriptFireAudio(Int16 FireNum, bool bAudioFlag)
{
    if (bAudioFlag)
        m_Fires[FireNum].m_bMakesNoise = true;
    else
        m_Fires[FireNum].m_bMakesNoise = false;
}

CVector &CFireManager::GetScriptFireCoords(Int16 FireNum)
{
    return m_Fires[FireNum].m_vLocation;
}

int32 CFireManager::GetNumFiresInRange(CVector *pos, float range)
{
    // the locals and inlined calls are the arm64 DWARF's (vecNewFire from two ConvertTo2D calls, lines 1539-1540)
    int numFiresInRange = 0;

    for (int32 i = 0; i < MAX_FIRES; i++)
    {
        if (m_Fires[i].m_bActive && !m_Fires[i].m_bCreatedByScript)
        {
            CVector2D vecNewFire = CVector2D::ConvertTo2D(m_Fires[i].m_vLocation) - CVector2D::ConvertTo2D(*pos);

            if (vecNewFire.Magnitude() <= range)
                numFiresInRange++;
        }
    }

    return numFiresInRange;
}

int32 CFireManager::GetNumFiresInArea(float MinX, float MinY, float MinZ, float MaxX, float MaxY, float MaxZ)
{
    int numFiresInRange = 0;

    for (int32 i = 0; i < MAX_FIRES; i++)
    {
        if (m_Fires[i].m_bActive && !m_Fires[i].m_bCreatedByScript)
        {
            if (m_Fires[i].m_vLocation.x >= MinX && m_Fires[i].m_vLocation.x <= MaxX)
            {
                if (m_Fires[i].m_vLocation.y >= MinY && m_Fires[i].m_vLocation.y <= MaxY)
                {
                    if (m_Fires[i].m_vLocation.z >= MinZ && m_Fires[i].m_vLocation.z <= MaxZ)
                        numFiresInRange++;
                }
            }
        }
    }

    return numFiresInRange;
}

UInt8 CCreepingFire::m_aFireStatus[CRFIRE_GRIDSIZE][CRFIRE_GRIDSIZE];

void CCreepingFire::SetReadyToBurn()
{
    Int32 i, ii;

    for (i = 0; i < CRFIRE_GRIDSIZE; i++)
    {
        for (ii = 0; ii < CRFIRE_GRIDSIZE; ii++)
            m_aFireStatus[i][ii] = CRFRSTAT_READY;
    }
}

void CCreepingFire::Update()
{
    Int32 X, Y;

    // one cell a frame
    X = CTimer::m_FrameCounter & (CRFIRE_GRIDSIZE - 1);
    Y = (CTimer::m_FrameCounter >> 5) & (CRFIRE_GRIDSIZE - 1);

    // a burnt cell cools down one step a visit (the grid is swept every 1024 frames) until it can burn again
    switch (m_aFireStatus[X][Y])
    {
    case CRFRSTAT_BURNT1:
        m_aFireStatus[X][Y] = CRFRSTAT_READY;
        break;
    case CRFRSTAT_BURNT2:
        m_aFireStatus[X][Y] = CRFRSTAT_BURNT1;
        break;
    case CRFRSTAT_BURNT3:
        m_aFireStatus[X][Y] = CRFRSTAT_BURNT2;
        break;
    }
}

bool CCreepingFire::TryToStartFireAtCoors(CVector NewFireCoors, Int8 NewNumGenerationsAllowed, bool bIgnoreMaterial,
                                          bool bCreatedByScript, float MaxDownDist)
{
    bool bSuccess = false;

    Int32 X = (Int32)NewFireCoors.x & (CRFIRE_GRIDSIZE - 1);
    Int32 Y = (Int32)NewFireCoors.y & (CRFIRE_GRIDSIZE - 1);

    if (m_aFireStatus[X][Y] == CRFRSTAT_READY && gFireManager.PlentyFiresAvailable())
    {
        CColPoint TestColPoint;
        CEntity *TestEntity;
        CVector TestCoors = NewFireCoors;

        if (CWorld::ProcessVerticalLine(TestCoors, NewFireCoors.z - MaxDownDist, TestColPoint, TestEntity, true, false,
                                        false, false, false, false, NULL))
        {
            m_aFireStatus[X][Y] = CRFRSTAT_BURNT3;

            TestCoors.z = TestColPoint.GetPosition().z;

            CFire *pFire = gFireManager.StartFire(TestCoors, 0.8f, false, NULL, 20000, NewNumGenerationsAllowed, false);
            if (pFire)
            {
                pFire->m_bFirstGeneration = false;
                pFire->m_bCreatedByScript = bCreatedByScript;
                bSuccess = true;
            }
        }
    }

    return bSuccess;
}
