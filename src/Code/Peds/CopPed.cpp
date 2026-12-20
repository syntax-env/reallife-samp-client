#include "copped.h"
#include "PedIntelligence.h"
#include "../Audio/PC/GlobalSpeechContexts.h"
#include "../Renderer/Streaming.h"
#include "../Collision/ColPoint.h"
#include "../Core/Camera.h"
#include "../Core/Timer.h"
#include "../Core/Wanted.h"
#include "../Core/World.h"
#include "../Core/player.h"
#include "../Vehicles/Vehicle.h"
#include "../Core/ModelIds.h"

float fShootingRange[4] = {30.0f, 35.0f, 40.0f, 40.0f};

// ped model ids: not in the DWARF (defines?); 283 is the rural cop, 284 the bike cop, 285 SWAT, 286 FBI, 287 army
CCopPed::CCopPed(eCopType CopType)
    : CPed(PEDTYPE_COP)
{
    m_CopType = CopType;
    switch (CopType)
    {
    case COPTYPE_NORMAL:
        SetModelIndex(CStreaming::GetDefaultCopModel());
        GiveWeapon(WEAPONTYPE_NIGHTSTICK, 1000, true);
        GiveDelayedWeapon(WEAPONTYPE_PISTOL, 1000);
        m_nCurrentWeapon = 0;
        m_nArmour = 0.0f;
        m_nShootRate = 30;
        SetShootingAccuracy(60);
        break;
    case COPTYPE_MOTORCYCLE:
        SetModelIndex(MODEL_LAPDM1);
        GiveWeapon(WEAPONTYPE_NIGHTSTICK, 1000, true);
        GiveDelayedWeapon(WEAPONTYPE_PISTOL, 1000);
        m_nCurrentWeapon = 0;
        m_nArmour = 0.0f;
        m_nShootRate = 30;
        SetShootingAccuracy(60);
        break;
    case COPTYPE_SWAT:
    case COPTYPE_HELI_SWAT:
        SetModelIndex(MODEL_SWAT);
        GiveDelayedWeapon(WEAPONTYPE_MICRO_UZI, 1000);
        SetCurrentWeapon(WEAPONTYPE_MICRO_UZI);
        m_nArmour = 50.0f;
        m_nShootRate = 70;
        SetShootingAccuracy(68);
        break;
    case COPTYPE_FBI:
        SetModelIndex(MODEL_FBI);
        GiveDelayedWeapon(WEAPONTYPE_MP5, 1000);
        SetCurrentWeapon(WEAPONTYPE_MP5);
        m_nArmour = 100.0f;
        m_nShootRate = 60;
        SetShootingAccuracy(76);
        break;
    case COPTYPE_ARMY:
        SetModelIndex(MODEL_ARMY);
        GiveDelayedWeapon(WEAPONTYPE_M4, 1000);
        SetCurrentWeapon(WEAPONTYPE_M4);
        m_nArmour = 100.0f;
        m_nShootRate = 80;
        SetShootingAccuracy(84);
        break;
    case COPTYPE_RURAL:
        SetModelIndex(MODEL_CSHER);
        GiveWeapon(WEAPONTYPE_NIGHTSTICK, 1000, true);
        GiveDelayedWeapon(WEAPONTYPE_PISTOL, 1000);
        m_nCurrentWeapon = 0;
        m_nArmour = 0.0f;
        m_nShootRate = 30;
        SetShootingAccuracy(60);
        break;
    case COPTYPE_MIAMIVICE:
    default:
        SetModelIndex(CopType);
        GiveWeapon(WEAPONTYPE_NIGHTSTICK, 1000, true);
        GiveDelayedWeapon(WEAPONTYPE_PISTOL, 1000);
        m_nCurrentWeapon = 0;
        m_nArmour = 0.0f;
        m_nShootRate = 30;
        SetShootingAccuracy(60);
        break;
    }
    m_bRoadBlockCop = false;
    m_nAttackTimer = 0;
    m_bRemoveIfNonVisible = false;
    m_nStuckCounter = 0;
    SetWeaponLockOnTarget(NULL);
    m_PedSpeechAudioEntity.Initialise(this);
    GetPedIntelligence()->SetInformRespectedFriends(60.0f, 8);
    for (int i = 0; i < 5; i++)
        m_aCriminalsImAfter[i] = NULL;
    m_pPartner = NULL;
    m_bIAmDriver = false;
}

CCopPed::~CCopPed()
{
    if (FindPlayerPed(-1))
        FindPlayerWanted(-1)->RemovePursuitCop(this);
    TIDYREF(m_pPartner, (CEntity **)&m_pPartner);
    ClearCriminalsToKill();
}

void CCopPed::ProcessControl()
{
    if (FindPlayerWanted(-1)->GetWantedLevel() &&
        GetPedIntelligence()->GetPedDecisionMakerType() == CDecisionMakerTypes::DECISION_MAKER_PED_INDOORS)
        GetPedIntelligence()->SetPedDecisionMakerType(CDecisionMakerTypes::DECISION_MAKER_PED_COP);
    CPed::ProcessControl();
    if (GetWasPostponed())
        return;
    if (GetPedState() == PED_DEAD)
        return;
    GetWeapon()->Update(this);
    if (GetPedState() == PED_DIE)
        return;
    if (GetWeaponLockOnTarget())
        Say(CONTEXT_GLOBAL_TARGET, 0, 1.0f, false, false, false);
    // A cop flagged to go when unseen is removed once off screen, or (checked every 32 frames) once something blocks
    // the camera's line of sight to it
    if (m_bRemoveIfNonVisible)
    {
        bool bRemove = false;
        if (!GetIsOnScreen())
            FlagToDestroyWhenNextProcessed();
        else
        {
            if ((CTimer::m_FrameCounter + RandomSeed) % 32 == 17)
            {
                CColPoint cColPoint;
                CEntity *pHitEntity = NULL;
                CWorld::ProcessLineOfSight(*TheCamera.GetGameCamPosition(), GetPosition() + CVector(0.0f, 0.0f, 0.7f),
                                           cColPoint, pHitEntity, true, false, false, false, false, false, false,
                                           false);
                if (pHitEntity)
                    bRemove = true;
            }
            if (bRemove)
                FlagToDestroyWhenNextProcessed();
        }
    }
}

void CCopPed::SetPartner(CCopPed *pPed)
{
    TIDYREF(m_pPartner, (CEntity **)&m_pPartner);
    m_pPartner = pPed;
    if (m_pPartner)
        REGREF(m_pPartner, (CEntity **)&m_pPartner);
}

// Add a ped to the (up to 5) criminals this cop and its partner hunt, and return its slot, or -1. Players, cops,
// medics, firemen, ped types after PEDTYPE_SPECIAL and mission chars aren't taken; dead criminals are dropped first
int32 CCopPed::AddCriminalToKill(CPed *pCriminal)
{
    int32 index = -1;
    int32 i;
    if (!pCriminal || pCriminal->IsPlayer() || pCriminal->GetPedType() == PEDTYPE_COP ||
        pCriminal->GetPedType() == PEDTYPE_MEDIC || pCriminal->GetPedType() == PEDTYPE_FIRE ||
        pCriminal->GetPedType() > PEDTYPE_SPECIAL || pCriminal->GetCharCreatedBy() == MISSION_CHAR)
        return -1;
    for (i = 0; i < 5; i++)
    {
        if (m_aCriminalsImAfter[i] && m_aCriminalsImAfter[i]->m_nHealth <= 0.0f)
        {
            m_aCriminalsImAfter[i]->CleanUpOldReference((CEntity **)&m_aCriminalsImAfter[i]);
            m_aCriminalsImAfter[i] = NULL;
        }
    }
    // a dead criminal skips the search, so index stays -1 and nothing is stored
    if (pCriminal->m_nHealth > 0.0f)
    {
        for (i = 0; i < 5; i++)
        {
            if (!m_aCriminalsImAfter[i] && index == -1)
                index = i;
            else if (m_aCriminalsImAfter[i] == pCriminal)
                return i;
        }
    }
    if (index != -1)
    {
        m_aCriminalsImAfter[index] = pCriminal;
        REGREF(pCriminal, (CEntity **)&m_aCriminalsImAfter[index]);
        // The line table's order (620, 623, 624, 625): the two flags share one bitfield word pair, so the first flag's
        // line keeps the loads and the second's the stores; the columns (42 and 44, the `=`) say bWantedByPolice comes
        // first.
        // Keep the criminal (and its car) in the world while it's chased: no smaller removal range for 5 minutes
        pCriminal->m_nPedFlags.bWantedByPolice = true;
        pCriminal->DontUseSmallerRemovalRange = CTimer::GetTimeInMilliseconds() + 300000;
        pCriminal->m_nPedFlags.bCullExtraFarAway = true;
        pCriminal->fRemoveRangeMultiplier = 0.3f;
        if (pCriminal->m_pMyVehicle)
        {
            pCriminal->m_pMyVehicle->ExtendedRemovalRange = 255;
            pCriminal->m_pMyVehicle->m_nVehicleFlags.bNeverUseSmallerRemovalRange = true;
        }
        if (m_pPartner)
            m_pPartner->AddCriminalToKill(pCriminal);
    }
    return index;
}

void CCopPed::RemoveCriminalToKill(CPed *pCriminal, int32 i)
{
    if (m_aCriminalsImAfter[i])
    {
        m_aCriminalsImAfter[i]->CleanUpOldReference((CEntity **)&m_aCriminalsImAfter[i]);
        m_aCriminalsImAfter[i] = NULL;
    }
}

// Drop every criminal, putting their removal ranges back to normal
void CCopPed::ClearCriminalsToKill()
{
    for (int32 i = 0; i < 5; i++)
    {
        if (m_aCriminalsImAfter[i])
        {
            m_aCriminalsImAfter[i]->DontUseSmallerRemovalRange = CTimer::GetTimeInMilliseconds();
            m_aCriminalsImAfter[i]->m_nPedFlags.bCullExtraFarAway = false;
            m_aCriminalsImAfter[i]->fRemoveRangeMultiplier = 1.0f;
            TIDYREF(m_aCriminalsImAfter[i], (CEntity **)&m_aCriminalsImAfter[i]);
            m_aCriminalsImAfter[i] = NULL;
        }
    }
}
