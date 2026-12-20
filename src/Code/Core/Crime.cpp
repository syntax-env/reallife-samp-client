#include "Crime.h"
#include "localisation.h"
#include "player.h"
#include "Wanted.h"
#include "World.h"
#include "../Peds/PedType.h"
#include "../Peds/PlayerPed.h"
#include "../Text/messages.h"
#include "../Text/text.h"

// Only players commit crimes. Hitting a ped the police are chasing while not wanted earns the GOODBOY reward instead.
// Otherwise a crime the police see (within FindImmediateDetectionRange; shootings and burnings always in the German
// game) counts at once and gives at least one star; others are registered without the star.
// Attacking a cop sets a minimum wanted level as well
void CCrime::ReportCrime(eCrimeType CrimeType, CEntity *pVictim, CPed *pCommitedby)
{
    bool bPoliceDontCare = false;
    CPlayerPed *pPlayerPed = (CPlayerPed *)pCommitedby;
    if (!pCommitedby)
        return;
    if (pCommitedby->GetPedType() != PEDTYPE_PLAYER1 && pCommitedby->GetPedType() != PEDTYPE_PLAYER2)
        return;
    if (pVictim && pVictim->GetIsTypePed())
    {
        Int32 PedType = ((CPed *)pVictim)->GetPedType();
        bPoliceDontCare = CPedType::PoliceDontCareAboutCrimesAgainstPedType(PedType);
    }
    if (CrimeType == CRIME_NONE)
        return;
    if (CrimeType == CRIME_HIT_PED && pVictim->GetIsTypePed() && IsPedPointerValid((CPed *)pVictim) &&
        ((CPlayerPed *)pCommitedby)->GetWantedLevel() == 0 && ((CPed *)pVictim)->m_nPedFlags.bBeingChasedByPolice)
    {
        CPed *pVictimPed = (CPed *)pVictim;
        if (pVictimPed->GetPedState() != PED_DIE && pVictimPed->GetPedState() != PED_DEAD)
        {
            CMessages::AddBigMessage(TheText.Get("GOODBOY"), 5000, 0);
            CWorld::Players[CWorld::PlayerInFocus].Score += 50;
        }
        return;
    }
    {
        CVector Temp = pPlayerPed->GetPosition();
        if (FindPlayerPed(-1)->GetPlayerData()->m_Wanted->m_fMultiplier >= 0.0f)
        {
            if (CWanted::WorkOutPolicePresence(pPlayerPed->GetPosition(), FindImmediateDetectionRange(CrimeType)) ||
                ((CrimeType == CRIME_SHOOT_PED || CrimeType == CRIME_SHOOT_COP || CrimeType == CRIME_PED_SET_ON_FIRE ||
                  CrimeType == CRIME_COP_SET_ON_FIRE) &&
                 CLocalisation::GermanGame()))
            {
                FindPlayerPed(-1)->GetPlayerData()->m_Wanted->RegisterCrime_Immediately(
                    CrimeType, Temp, (u_native)pVictim, bPoliceDontCare);
                FindPlayerPed(-1)->GetPlayerData()->m_Wanted->SetWantedLevelNoDrop(1);
            }
            else
                FindPlayerPed(-1)->GetPlayerData()->m_Wanted->RegisterCrime(CrimeType, Temp, (u_native)pVictim,
                                                                            bPoliceDontCare);
        }
    }
    switch (CrimeType)
    {
    case CRIME_HIT_COP:
        FindPlayerPed(-1)->SetWantedLevelNoDrop(1);
        break;
    case CRIME_SHOOT_COP:
    case CRIME_STAB_COP:
        FindPlayerPed(-1)->SetWantedLevelNoDrop(2);
        break;
    default:
        break;
    }
}

float CCrime::FindImmediateDetectionRange(eCrimeType CrimeType)
{
    switch (CrimeType)
    {
    case CRIME_DESTROY_HELI:
    case CRIME_DESTROY_PLANE:
    case CRIME_CAUSE_EXPLOSION:
        return 60.0f;
    case CRIME_DESTROY_VEHICLE:
        return 30.0f;
    default:
        return 14.0f;
    }
}
