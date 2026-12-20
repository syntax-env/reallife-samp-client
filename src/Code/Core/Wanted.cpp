#include "Wanted.h"
#include "Game.h"
#include "Pools.h"
#include "Stats.h"
#include "Timer.h"
#include "player.h"
#include "../Audio/PC/GameAudioEvents.h"
#include "../Control/cheat.h"
#include "../Control/darkel.h"
#include "../Control/gamelogic.h"
#include "../Control/gangwars.h"
#include "../Maths/Maths.h"
#include "../Peds/PedType.h"
#include "../Peds/PlayerPed.h"
#include "../Peds/copped.h"
#include "../Renderer/weather.h"
#include "../Vehicles/Heli.h"
#include "../Vehicles/Planes.h"
#include "../Vehicles/Vehicle.h"
#include "ModelIds.h"

// names ours, not the original's (unconfirmed): wanted points (m_nWantedLevel) and timers
#define WANTED_POINTS_DEFAULT_MAX 9200  // nMaximumWantedLevel's starting value
#define WANTED_POINTS_LEVEL1 50  // the points each star starts at
#define WANTED_POINTS_LEVEL2 180
#define WANTED_POINTS_LEVEL3 550
#define WANTED_POINTS_LEVEL4 1200
#define WANTED_POINTS_LEVEL5 2400
#define WANTED_POINTS_LEVEL6 4600
#define WANTED_PAROLE_TIME 20000  // ms after clearing the wanted level that the old one can come back
#define WANTED_DECREASE_INTERVAL 1000  // ms between drops in the points (and chase time ticks)
#define WANTED_POLICE_PRESENCE_RADIUS 18.0f  // no police within this range lets the points drop
#define WANTED_CRIME_REPORT_DELAY 500  // ms after a crime is queued it gets reported
#define WANTED_CRIME_FORGET_TIME 10000  // ms after a crime is queued it leaves the queue

eWantedLevel CWanted::MaximumWantedLevel = WANTED_LEVEL6;
int32 CWanted::nMaximumWantedLevel = WANTED_POINTS_DEFAULT_MAX;
bool CWanted::bUseNewsHeliInAdditionToPolice;

// statements in the order of the line table's lines and columns (both builds): lines 61-69 the counters (62:29 is
// m_nWantedLevelBeforeParole's =, 66:19 m_nCopsInPursuit's, 69:23 m_nChanceOnRoadBlock's), 70-75 the bitfields,
// 76 m_fMultiplier, 77 m_bTimeCounting, 78 m_bStoredPoliceBackOff, 80-81 the levels, m_nCopsBeatingSuspect before
// the loop at 84 (its line is unconfirmed: arm64's merged store hides it)
void CWanted::Initialise()
{
    m_nWantedLevel = 0;
    m_nWantedLevelBeforeParole = 0;
    m_LastTimeWantedDecreased = 0;
    m_LastTimeWantedLevelChanged = 0;
    m_TimeOfParole = 0;
    m_nCopsInPursuit = 0;
    m_nMaxCopsInPursuit = 0;
    m_nMaxCopCarsInPursuit = 0;
    m_nChanceOnRoadBlock = 0;
    m_PoliceBackOff = false;
    m_PoliceBackOffGarage = false;
    m_EverybodyBackOff = false;
    m_swatRequired = false;
    m_fbiRequired = false;
    m_armyRequired = false;
    m_fMultiplier = 1.0f;
    m_bTimeCounting = false;
    m_bStoredPoliceBackOff = false;

    m_WantedLevel = WANTED_CLEAN;
    m_WantedLevelBeforeParole = WANTED_CLEAN;
    m_nCopsBeatingSuspect = 0;

    for (int i = 0; i < MAX_COPS_IN_PURSUIT; i++)
    {
        m_pCopsInPursuit[i] = NULL;
    }

    ClearQdCrimes();
}

void CWanted::InitialiseStaticVariables()
{
    MaximumWantedLevel = WANTED_LEVEL6;
    nMaximumWantedLevel = WANTED_POINTS_DEFAULT_MAX;
    bUseNewsHeliInAdditionToPolice = false;
}

void CWanted::Reset()
{
    Initialise();
    ResetPolicePursuit();
}

void CWanted::Update()
{
    if (m_WantedLevel >= WANTED_LEVEL5)
    {
        if (!m_bTimeCounting)
        {
            current_chase_time = 0;
            current_chase_time_counter = CTimer::GetTimeInMilliseconds();
            m_bTimeCounting = true;
        }

        if (CTimer::GetTimeInMilliseconds() - current_chase_time_counter > WANTED_DECREASE_INTERVAL)
        {
            current_chase_time++;
            current_chase_time_counter = CTimer::GetTimeInMilliseconds();
        }
    }
    else if (m_bTimeCounting)
    {
        CStats::SetNewRecordStat(LONGEST_CHASE_TIME, current_chase_time);
        CStats::SetStatValue(LAST_CHASE_TIME, current_chase_time);
        m_bTimeCounting = false;
    }

    if (CTimer::GetTimeInMilliseconds() > m_TimeOfParole + WANTED_PAROLE_TIME)
    {
        m_nWantedLevelBeforeParole = 0;
        m_WantedLevelBeforeParole = WANTED_CLEAN;
    }

    // once a second: the wanted points drop (twice as fast in the countryside) while no police are within 18 units and
    // the player isn't in a police vehicle, a plane or a helicopter (outside the countryside only at one star or less),
    // and the pursuing cops are counted and packed to the front of the list
    if (CTimer::GetTimeInMilliseconds() - m_LastTimeWantedDecreased > WANTED_DECREASE_INTERVAL)
    {
        bool bInCountrySide =
            CWeather::WeatherRegion == WEATHERREGION_DEFAULT || CWeather::WeatherRegion == WEATHERREGION_DESERT;

        if ((GetWantedLevel() <= WANTED_LEVEL1 || (bInCountrySide && CGame::currArea == AREA_MAIN_MAP)) &&
            (FindPlayerVehicle(-1, false) == NULL ||
             (!FindPlayerVehicle(-1, false)->IsLawEnforcementVehicle() &&
              FindPlayerVehicle(-1, false)->GetVehicleType() != VEHICLE_TYPE_PLANE &&
              FindPlayerVehicle(-1, false)->GetVehicleType() != VEHICLE_TYPE_HELI)))
        {
            if (WorkOutPolicePresence(FindPlayerCoors(-1), WANTED_POLICE_PRESENCE_RADIUS) == 0)
            {
                m_LastTimeWantedDecreased = CTimer::GetTimeInMilliseconds();
                if (bInCountrySide)
                    m_nWantedLevel -= 2;
                else
                    m_nWantedLevel -= 1;

                if (m_nWantedLevel < 0)
                    m_nWantedLevel = 0;

                UpdateWantedLevel();

                CGameLogic::SetPlayerWantedLevelForForbiddenTerritories(true);
            }
        }
        else
        {
            m_LastTimeWantedDecreased = CTimer::GetTimeInMilliseconds();
        }

        UpdateCrimesQ();

        uint8 i;
        uint8 nTotal = 0;
        uint8 bEmptySlot = false;
        uint8 bHoleInList = false;

        for (i = 0; i < MAX_COPS_IN_PURSUIT; i++)
        {
            if (m_pCopsInPursuit[i])
            {
                nTotal++;
                if (bEmptySlot)
                    bHoleInList = true;
            }
            else
            {
                bEmptySlot = true;
            }
        }

        if (nTotal != m_nCopsInPursuit)
        {
            m_nCopsInPursuit = nTotal;
        }

        if (bHoleInList == true)
        {
            for (i = 0; i < MAX_COPS_IN_PURSUIT; i++)
            {
                if (m_pCopsInPursuit[i] == NULL)
                {
                    uint8 j;
                    for (j = i; j < MAX_COPS_IN_PURSUIT; j++)
                    {
                        if (m_pCopsInPursuit[j])
                        {
                            m_pCopsInPursuit[i] = m_pCopsInPursuit[j];
                            m_pCopsInPursuit[j] = NULL;
                            bHoleInList = false;
                            break;
                        }
                    }

                    if (bHoleInList)
                        break;
                }
            }
        }
    }

    if (m_bStoredPoliceBackOff != PoliceBackOff())
    {
        UpdateWantedLevel();
        m_bStoredPoliceBackOff = PoliceBackOff();
    }
}

// The stars from the wanted points (m_nWantedLevel): 50, 180, 550, 1200, 2400 and 4600 points for one to six, each with
// how many cops and cop cars may chase and the chance of road blocks. SetWantedLevel sets the points 20 above a level's
// threshold, SetMaximumWantedLevel caps them about halfway to the next one.
void CWanted::UpdateWantedLevel()
{
    eWantedLevel OldWantedLevel = m_WantedLevel;

    if (m_nWantedLevel > nMaximumWantedLevel)
    {
        m_nWantedLevel = nMaximumWantedLevel;
    }

    if (m_nWantedLevel >= WANTED_POINTS_LEVEL6)
    {
        CStats::IncrementStat(WANTED_STARS_ATTAINED, WANTED_LEVEL6 - OldWantedLevel);
        m_WantedLevel = WANTED_LEVEL6;
        m_nMaxCopCarsInPursuit = 3;
        m_nMaxCopsInPursuit = 10;
        m_nChanceOnRoadBlock = 30;
    }
    else if (m_nWantedLevel >= WANTED_POINTS_LEVEL5)
    {
        CStats::IncrementStat(WANTED_STARS_ATTAINED, WANTED_LEVEL5 - OldWantedLevel);
        m_WantedLevel = WANTED_LEVEL5;
        m_nMaxCopCarsInPursuit = 3;
        m_nMaxCopsInPursuit = 8;
        m_nChanceOnRoadBlock = 24;
    }
    else if (m_nWantedLevel >= WANTED_POINTS_LEVEL4)
    {
        CStats::IncrementStat(WANTED_STARS_ATTAINED, WANTED_LEVEL4 - OldWantedLevel);
        m_WantedLevel = WANTED_LEVEL4;
        m_nMaxCopCarsInPursuit = 2;
        m_nMaxCopsInPursuit = 6;
        m_nChanceOnRoadBlock = 18;
    }
    else if (m_nWantedLevel >= WANTED_POINTS_LEVEL3)
    {
        CStats::IncrementStat(WANTED_STARS_ATTAINED, WANTED_LEVEL3 - OldWantedLevel);
        m_WantedLevel = WANTED_LEVEL3;
        m_nMaxCopCarsInPursuit = 2;
        m_nMaxCopsInPursuit = 4;
        m_nChanceOnRoadBlock = 12;
    }
    else if (m_nWantedLevel >= WANTED_POINTS_LEVEL2)
    {
        CStats::IncrementStat(WANTED_STARS_ATTAINED, WANTED_LEVEL2 - OldWantedLevel);
        m_WantedLevel = WANTED_LEVEL2;
        m_nMaxCopCarsInPursuit = 2;
        m_nMaxCopsInPursuit = 3;
        m_nChanceOnRoadBlock = 0;
    }
    else if (m_nWantedLevel >= WANTED_POINTS_LEVEL1)
    {
        CStats::IncrementStat(WANTED_STARS_ATTAINED, WANTED_LEVEL1 - OldWantedLevel);
        m_WantedLevel = WANTED_LEVEL1;
        m_nMaxCopCarsInPursuit = 1;
        m_nMaxCopsInPursuit = 1;
        m_nChanceOnRoadBlock = 0;
    }
    else
    {
        if (OldWantedLevel == WANTED_LEVEL1)
            CStats::IncrementStat(WANTED_STARS_EVADED, 1.0f);
        m_WantedLevel = WANTED_CLEAN;
        m_nMaxCopCarsInPursuit = 0;
        m_nMaxCopsInPursuit = 0;
        m_nChanceOnRoadBlock = 0;
    }

    if (OldWantedLevel != m_WantedLevel)
    {
        m_LastTimeWantedLevelChanged = CTimer::GetTimeInMilliseconds();
    }

    if (PoliceBackOff())
    {
        m_nMaxCopsInPursuit = 0;
        m_nMaxCopCarsInPursuit = 0;
        m_nChanceOnRoadBlock = 0;
    }
}

void CWanted::RegisterCrime(eCrimeType CrimeType, const CVector &Pos, u_native IDKey, bool bPoliceDontReallyCare)
{
    AddCrimeToQ(CrimeType, IDKey, Pos, false, bPoliceDontReallyCare);
}

void CWanted::RegisterCrime_Immediately(eCrimeType CrimeType, const CVector &Pos, u_native IDKey,
                                        bool bPoliceDontReallyCare)
{
    if (!AddCrimeToQ(CrimeType, IDKey, Pos, true, bPoliceDontReallyCare))
    {
        ReportCrimeNow(CrimeType, Pos, bPoliceDontReallyCare);
    }
}

void CWanted::SetWantedLevel(Int32 NewLev)
{
    if (CCheat::IsCheatActive(CCheat::NOTWANTED_CHEAT))
        return;

    if (NewLev > MaximumWantedLevel)
        NewLev = MaximumWantedLevel;
    ClearQdCrimes();

    switch (NewLev)
    {
    case WANTED_CLEAN:
        m_nWantedLevel = 0;
        break;
    case WANTED_LEVEL1:
        m_nWantedLevel = 70;
        break;
    case WANTED_LEVEL2:
        m_nWantedLevel = 200;
        break;
    case WANTED_LEVEL3:
        m_nWantedLevel = 570;
        break;
    case WANTED_LEVEL4:
        m_nWantedLevel = 1220;
        break;
    case WANTED_LEVEL5:
        m_nWantedLevel = 2420;
        break;
    case WANTED_LEVEL6:
        m_nWantedLevel = 4620;
        break;
    }

    UpdateWantedLevel();
}

void CWanted::CheatWantedLevel(Int32 NewLev)
{
    if (NewLev > MaximumWantedLevel)
        SetMaximumWantedLevel(NewLev);
    SetWantedLevel(NewLev);
    UpdateWantedLevel();
}

void CWanted::SetWantedLevelNoDrop(Int32 NewLev)
{
    if (m_WantedLevel < m_WantedLevelBeforeParole)
        SetWantedLevel(m_WantedLevelBeforeParole);

    if (NewLev > m_WantedLevel)
        SetWantedLevel(NewLev);
}

void CWanted::ClearWantedLevelAndGoOnParole()
{
    CStats::IncrementStat(WANTED_STARS_EVADED, m_WantedLevel);

    // parole: for the next 20 seconds (Update) new crimes bring the wanted level straight back to what it was
    m_nWantedLevelBeforeParole = FindPlayerWanted(-1)->m_nWantedLevel;
    m_WantedLevelBeforeParole = FindPlayerWanted(-1)->m_WantedLevel;
    m_TimeOfParole = CTimer::GetTimeInMilliseconds();
    m_nWantedLevel = 0;
    m_WantedLevel = WANTED_CLEAN;
}

void CWanted::SetMaximumWantedLevel(Int32 NewMaxLev)
{
    switch (NewMaxLev)
    {
    case WANTED_CLEAN:
        MaximumWantedLevel = WANTED_CLEAN;
        nMaximumWantedLevel = 0;
        break;
    case WANTED_LEVEL1:
        MaximumWantedLevel = WANTED_LEVEL1;
        nMaximumWantedLevel = 115;
        break;
    case WANTED_LEVEL2:
        MaximumWantedLevel = WANTED_LEVEL2;
        nMaximumWantedLevel = 365;
        break;
    case WANTED_LEVEL3:
        MaximumWantedLevel = WANTED_LEVEL3;
        nMaximumWantedLevel = 875;
        break;
    case WANTED_LEVEL4:
        MaximumWantedLevel = WANTED_LEVEL4;
        nMaximumWantedLevel = 1800;
        break;
    case WANTED_LEVEL5:
        MaximumWantedLevel = WANTED_LEVEL5;
        nMaximumWantedLevel = 3500;
        break;
    case WANTED_LEVEL6:
        MaximumWantedLevel = WANTED_LEVEL6;
        nMaximumWantedLevel = 6900;
        break;
    }
}

bool CWanted::AreMiamiViceRequired()
{
    return m_WantedLevel >= WANTED_LEVEL3;
}

bool CWanted::AreSwatRequired()
{
    return m_WantedLevel == WANTED_LEVEL4 || m_swatRequired;
}

bool CWanted::AreFbiRequired()
{
    return m_WantedLevel == WANTED_LEVEL5 || m_fbiRequired;
}

bool CWanted::AreArmyRequired()
{
    return m_WantedLevel == WANTED_LEVEL6 || m_armyRequired;
}

Int32 CWanted::NumOfHelisRequired()
{
    if (PoliceBackOff())
        return 0;

    switch (m_WantedLevel)
    {
    case WANTED_CLEAN:
    case WANTED_LEVEL1:
    case WANTED_LEVEL2:
        return 0;
    case WANTED_LEVEL3:
        return 1;
    case WANTED_LEVEL4:
    case WANTED_LEVEL5:
    case WANTED_LEVEL6:
        return 2;
    }
    return 0;
}

void CWanted::ResetPolicePursuit()
{
}

Int32 CWanted::WorkOutPolicePresence(CVector Coors, float Radius)
{
    Int32 ReturnVal = 0;
    CPedPool &pool = CPools::GetPedPool();
    CPed *pPed;
    int32 i = pool.GetSize();

    while (i--)
    {
        pPed = pool.GetSlot(i);
        if (pPed)
        {
            if (pPed->GetPedType() == PEDTYPE_COP && pPed->IsAlive() == true)
            {
                if ((Coors - pPed->GetPosition()).Magnitude() < Radius)
                {
                    ReturnVal++;
                }
            }
        }
    }

    CVehiclePool &Vpool = CPools::GetVehiclePool();
    CVehicle *pVehicle;
    i = Vpool.GetSize();

    while (i--)
    {
        pVehicle = Vpool.GetSlot(i);
        if (pVehicle)
        {
            if ((pVehicle->GetIsLawEnforcer() || pVehicle->GetModelIndex() == MODEL_POLMAV /* the police Maverick */) &&
                pVehicle != FindPlayerVehicle(-1, false) && pVehicle->GetStatus() != STATUS_ABANDONED &&
                pVehicle->GetStatus() != STATUS_WRECKED)
            {
                if ((Coors - pVehicle->GetPosition()).Magnitude() < Radius)
                {
                    ReturnVal++;
                }
            }
        }
    }

    return ReturnVal;
}

void CWanted::ClearQdCrimes()
{
    Int32 C;

    for (C = 0; C < MAX_CRIMES_QD; C++)
    {
        CrimesBeingQd[C].CrimeType = CRIME_NONE;
    }
}

bool CWanted::AddCrimeToQ(eCrimeType ArgCrimeType, u_native ArgCrimeID, const CVector &Coors, bool bArgAlreadyReported,
                          bool bArgPoliceDontReallyCare)
{
    Int32 C;

    for (C = 0; C < MAX_CRIMES_QD; C++)
    {
        if (CrimesBeingQd[C].CrimeType == ArgCrimeType && CrimesBeingQd[C].CrimeID == ArgCrimeID)
        {
            if (CrimesBeingQd[C].bAlreadyReported)
                return true;

            if (bArgAlreadyReported)
                CrimesBeingQd[C].bAlreadyReported = bArgAlreadyReported;
            return false;
        }
    }

    C = 0;
    while (C < MAX_CRIMES_QD && CrimesBeingQd[C].CrimeType != CRIME_NONE)
        C++;

    if (C < MAX_CRIMES_QD)
    {
        CrimesBeingQd[C].CrimeType = ArgCrimeType;
        CrimesBeingQd[C].CrimeID = ArgCrimeID;
        CrimesBeingQd[C].Coors = Coors;
        CrimesBeingQd[C].TimeOfQing = CTimer::GetTimeInMilliseconds();
        CrimesBeingQd[C].bAlreadyReported = bArgAlreadyReported;
        CrimesBeingQd[C].bPoliceDontReallyCare = bArgPoliceDontReallyCare;
    }

    return false;
}

void CWanted::UpdateCrimesQ()
{
    for (Int32 C = 0; C < MAX_CRIMES_QD; C++)
    {
        if (CrimesBeingQd[C].CrimeType != CRIME_NONE)
        {
            if (CTimer::GetTimeInMilliseconds() > CrimesBeingQd[C].TimeOfQing + WANTED_CRIME_REPORT_DELAY)
            {
                if (!CrimesBeingQd[C].bAlreadyReported)
                {
                    ReportCrimeNow(CrimesBeingQd[C].CrimeType, CrimesBeingQd[C].Coors,
                                   CrimesBeingQd[C].bPoliceDontReallyCare);
                    CrimesBeingQd[C].bAlreadyReported = true;
                }
            }

            if (CTimer::GetTimeInMilliseconds() > CrimesBeingQd[C].TimeOfQing + WANTED_CRIME_FORGET_TIME)
            {
                CrimesBeingQd[C].CrimeType = CRIME_NONE;
            }
        }
    }
}

void CWanted::ReportCrimeNow(eCrimeType CrimeType, const CVector &Coors, bool bPoliceDontReallyCare)
{
    float Multiplier;
    eWantedLevel OldWantedLevel = m_WantedLevel;

    if (CCheat::IsCheatActive(CCheat::NOTWANTED_CHEAT))
        return;

    // the Max in each branch: arm64's line table has the multiplication at column 48 of the Max line (804), which is
    // `\t\tMultiplier = CMaths::Max(0.0f, m_fMultiplier * 0.3f);`, and loads m_fMultiplier after the Darkel test
    if (CDarkel::Status == CDarkel::DARKSTAT_FRENZYONGOING)
        Multiplier = CMaths::Max(0.0f, m_fMultiplier * 0.3f);
    else
        Multiplier = CMaths::Max(0.0f, m_fMultiplier);
    if (CGangWars::GangWarFightingGoingOn())
        Multiplier = 0.0f;

    if (bPoliceDontReallyCare)
        Multiplier *= 0.333f;

    // the gang war test again (a no-op the second time)
    if (CGangWars::GangWarFightingGoingOn())
        Multiplier = 0.0f;

    switch (CrimeType)
    {
    case CRIME_HIT_PED:
        m_nWantedLevel += Multiplier * 5.0f;
        break;
    case CRIME_HIT_COP:
        m_nWantedLevel += Multiplier * 45.0f;
        break;
    case CRIME_SHOOT_PED:
        m_nWantedLevel += Multiplier * 30.0f;
        break;
    case CRIME_SHOOT_COP:
        m_nWantedLevel += Multiplier * 80.0f;
        break;
    case CRIME_STEAL_CAR:
        m_nWantedLevel += Multiplier * 15.0f;
        break;
    case CRIME_RUN_REDLIGHT:
        m_nWantedLevel += Multiplier * 10.0f;
        break;
    case CRIME_RECKLESS_DRIVING:
        m_nWantedLevel += Multiplier * 5.0f;
        break;
    case CRIME_SPEEDING:
        m_nWantedLevel += Multiplier * 5.0f;
        break;
    case CRIME_RUNOVER_PED:
        m_nWantedLevel += Multiplier * 18.0f;
        break;
    case CRIME_RUNOVER_COP:
        m_nWantedLevel += Multiplier * 80.0f;
        break;
    case CRIME_DESTROY_HELI:
        m_nWantedLevel += Multiplier * 400.0f;
        break;
    case CRIME_PED_SET_ON_FIRE:
        m_nWantedLevel += Multiplier * 20.0f;
        break;
    case CRIME_COP_SET_ON_FIRE:
        m_nWantedLevel += Multiplier * 80.0f;
        break;
    case CRIME_CAR_SET_ON_FIRE:
        m_nWantedLevel += Multiplier * 20.0f;
        break;
    case CRIME_DESTROY_PLANE:
        m_nWantedLevel += Multiplier * 400.0f;
        break;
    case CRIME_CAUSE_EXPLOSION:
        m_nWantedLevel += Multiplier * 25.0f;
        break;
    case CRIME_STAB_PED:
        m_nWantedLevel += Multiplier * 35.0f;
        break;
    case CRIME_STAB_COP:
        m_nWantedLevel += Multiplier * 100.0f;
        break;
    case CRIME_DESTROY_VEHICLE:
        m_nWantedLevel += Multiplier * 70.0f;
        break;
    case CRIME_DAMAGE_TO_PROPERTY:
        m_nWantedLevel += Multiplier * 2.0f;
        break;
    case CRIME_TARGET_COP:
        m_nWantedLevel += Multiplier * 2.0f;
        break;
    default:
        break;
    }

    m_nWantedLevel = m_nWantedLevel > m_nWantedLevelBeforeParole ? m_nWantedLevel : m_nWantedLevelBeforeParole;

    UpdateWantedLevel();

    if (m_WantedLevel > OldWantedLevel)
    {
        m_PoliceScannerAudioEntity.AddAudioEvent(AUDIO_EVENT_CRIME_COMMITTED, CrimeType, Coors);
    }
}

bool CWanted::CanCopJoinPursuit(CCopPed *pCopPed) const
{
    if (PoliceBackOff())
        return false;

    // a dry run on copies of the list and count: the static CanCopJoinPursuit displaces cops from what it's given
    CCopPed *pCopsInPursuit[MAX_COPS_IN_PURSUIT];
    int i;
    for (i = 0; i < MAX_COPS_IN_PURSUIT; i++)
    {
        pCopsInPursuit[i] = m_pCopsInPursuit[i];
    }
    uint8 nCopsInPursuit = m_nCopsInPursuit;
    const uint8 nMaxCopsInPursuit = m_nMaxCopsInPursuit;
    return CanCopJoinPursuit(pCopPed, nMaxCopsInPursuit, pCopsInPursuit, nCopsInPursuit);
}

bool CWanted::CanCopJoinPursuit(CCopPed *pCopPed, const uint8 nMaxCopsInPursuit, CCopPed **ppCopsInPursuit,
                                uint8 &nCopsInPursuit)
{
    if (nMaxCopsInPursuit == 0)
        return false;

    if (nCopsInPursuit >= nMaxCopsInPursuit)
    {
        CCopPed *pCopToBeDisplaced = ComputePursuitCopToDisplace(pCopPed, ppCopsInPursuit);
        if (pCopToBeDisplaced == NULL)
            return false;
        RemovePursuitCop(pCopToBeDisplaced, ppCopsInPursuit, nCopsInPursuit);
        return CanCopJoinPursuit(pCopPed, nMaxCopsInPursuit, ppCopsInPursuit, nCopsInPursuit);
    }

    return true;
}

bool CWanted::IsClosestCop(CPed *pPed, const int iClosest) const
{
    CCopPed *pCopsInPursuit[MAX_COPS_IN_PURSUIT];
    int i;
    int N = 0;
    for (i = 0; i < MAX_COPS_IN_PURSUIT; i++)
    {
        if (m_pCopsInPursuit[i])
        {
            pCopsInPursuit[N] = m_pCopsInPursuit[i];
            N++;
        }
    }

    // the iClosest cops nearest the player, nearest first (a partial selection sort)
    CCopPed *pOrderedCops[MAX_COPS_IN_PURSUIT];
    float fDist2[MAX_COPS_IN_PURSUIT];
    for (i = 0; i < MAX_COPS_IN_PURSUIT; i++)
    {
        pOrderedCops[i] = NULL;
        fDist2[i] = FLT_MAX;
    }

    const CVector &vPlayerPos = FindPlayerPed(-1)->GetPosition();
    for (i = 0; i < N; i++)
    {
        CVector vDiff;
        vDiff.FromSubtract(vPlayerPos, pCopsInPursuit[i]->GetPosition());
        fDist2[i] = vDiff.MagnitudeSqr();
    }

    int j;
    for (j = 0; j < iClosest; j++)
    {
        float f2 = FLT_MAX;
        int index = -1;
        for (i = 0; i < N; i++)
        {
            if (fDist2[i] < f2)
            {
                f2 = fDist2[i];
                index = i;
            }
        }

        if (index != -1)
        {
            pOrderedCops[j] = pCopsInPursuit[index];
            pCopsInPursuit[index] = NULL;
            fDist2[index] = FLT_MAX;
        }
    }

    bool b = false;
    for (i = 0; i < iClosest; i++)
    {
        if (pOrderedCops[i] == pPed)
        {
            b = true;
            break;
        }
    }
    return b;
}

CCopPed *CWanted::ComputePursuitCopToDisplace(CCopPed *pCopPed, CCopPed **ppCopsInPursuit)
{
    CCopPed *pFurthestCop = NULL;
    float fDist2 = 1.0f;

    if (pCopPed)
    {
        CVector vDiff;
        vDiff.FromSubtract(FindPlayerPed(-1)->GetPosition(), pCopPed->GetPosition());
        fDist2 = vDiff.MagnitudeSqr();
    }

    if (fDist2 < 1.0f)
        fDist2 = 1.0f;

    int i;
    for (i = 0; i < MAX_COPS_IN_PURSUIT; i++)
    {
        if (ppCopsInPursuit[i])
        {
            if (!ppCopsInPursuit[i]->IsAlive())
            {
                pFurthestCop = ppCopsInPursuit[i];
                break;
            }

            CVector vDiff;
            vDiff.FromSubtract(FindPlayerPed(-1)->GetPosition(), ppCopsInPursuit[i]->GetPosition());
            const float f2 = vDiff.MagnitudeSqr();
            if (f2 > fDist2)
            {
                fDist2 = f2;
                pFurthestCop = ppCopsInPursuit[i];
            }
        }
    }

    return pFurthestCop;
}

bool CWanted::SetPursuitCop(CCopPed *pCopPed)
{
    if (CanCopJoinPursuit(pCopPed) == true)
    {
        while (m_nCopsInPursuit >= m_nMaxCopsInPursuit)
        {
            CCopPed *pCopToBeDisplaced = ComputePursuitCopToDisplace(pCopPed, m_pCopsInPursuit);
            RemovePursuitCop(pCopToBeDisplaced, m_pCopsInPursuit, m_nCopsInPursuit);
        }

        int i;
        for (i = 0; i < MAX_COPS_IN_PURSUIT; i++)
        {
            if (m_pCopsInPursuit[i] == NULL)
            {
                m_nCopsInPursuit++;
                m_pCopsInPursuit[i] = pCopPed;
                break;
            }
        }

        return true;
    }

    return false;
}

void CWanted::RemovePursuitCop(CCopPed *pCopPed)
{
    RemovePursuitCop(pCopPed, m_pCopsInPursuit, m_nCopsInPursuit);
}

void CWanted::RemovePursuitCop(CCopPed *pCopPed, CCopPed **ppCopsInPursuit, uint8 &nCopsInPursuit)
{
    int i;
    for (i = 0; i < MAX_COPS_IN_PURSUIT; i++)
    {
        CCopPed *p = ppCopsInPursuit[i];
        if (p == pCopPed)
        {
            ppCopsInPursuit[i] = NULL;
            nCopsInPursuit--;
            break;
        }
    }
}

bool CWanted::IsInPursuit(CCopPed *pCopPed)
{
    int i;
    for (i = 0; i < MAX_COPS_IN_PURSUIT; i++)
    {
        CCopPed *p = m_pCopsInPursuit[i];
        if (p == pCopPed)
            return true;
    }
    return false;
}

void CWanted::RemoveExcessPursuitCops()
{
    while (m_nCopsInPursuit > m_nMaxCopsInPursuit)
    {
        CCopPed *pCopToBeDisplaced = ComputePursuitCopToDisplace(NULL, m_pCopsInPursuit);
        RemovePursuitCop(pCopToBeDisplaced, m_pCopsInPursuit, m_nCopsInPursuit);
    }
}

void CWanted::UpdateEachFrame()
{
    if (FindPlayerWanted(-1)->NumOfHelisRequired() == 0)
    {
        bUseNewsHeliInAdditionToPolice = true;
    }
}
