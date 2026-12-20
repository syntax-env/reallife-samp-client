#pragma once

#include "../Audio/AEPoliceScannerAudioEntity.h"
#include "Crime.h"
#include "Endianness.h"
#include "dma.h"
#include "../Maths/Vector.h"
#include "../../OSWrapper/arch64define.h"

class CCopPed;
class CPed;
class CVector;

enum eWantedLevel
{
    WANTED_CLEAN,
    WANTED_LEVEL1,
    WANTED_LEVEL2,
    WANTED_LEVEL3,
    WANTED_LEVEL4,
    WANTED_LEVEL5,
    WANTED_LEVEL6,
};

// the sizes of CWanted's crime queue and pursuit list (names ours, not the original's (unconfirmed))
#define MAX_CRIMES_QD 16
#define MAX_COPS_IN_PURSUIT 10

class CCrimeBeingQd
{
public:
    eCrimeType CrimeType;
    u_native CrimeID;
    UInt32 TimeOfQing;
    CVector Coors;
    bool bAlreadyReported;
    bool bPoliceDontReallyCare;
};

class CWanted
{
public:
    int32 m_nWantedLevel;
    int32 m_nWantedLevelBeforeParole;
    uint32 m_LastTimeWantedDecreased;
    uint32 m_LastTimeWantedLevelChanged;
    UInt32 m_TimeOfParole;
    float m_fMultiplier;
    uint8 m_nCopsInPursuit;
    uint8 m_nMaxCopsInPursuit;
    uint8 m_nMaxCopCarsInPursuit;
    uint8 m_nCopsBeatingSuspect;
    uint16 m_nChanceOnRoadBlock;
    uint8 m_PoliceBackOff : 1;
    uint8 m_PoliceBackOffGarage : 1;
    uint8 m_EverybodyBackOff : 1;
    uint8 m_swatRequired : 1;
    uint8 m_fbiRequired : 1;
    uint8 m_armyRequired : 1;
    uint32 current_chase_time;
    uint32 current_chase_time_counter;
    bool8 m_bTimeCounting;
    eWantedLevel m_WantedLevel;
    eWantedLevel m_WantedLevelBeforeParole;
    static eWantedLevel MaximumWantedLevel;
    static int32 nMaximumWantedLevel;
    static bool bUseNewsHeliInAdditionToPolice;
    CCrimeBeingQd CrimesBeingQd[MAX_CRIMES_QD];
    CCopPed *m_pCopsInPursuit[MAX_COPS_IN_PURSUIT];
    CAEPoliceScannerAudioEntity m_PoliceScannerAudioEntity;
private:
    bool m_bStoredPoliceBackOff;
public:
    void Initialise();
    static void InitialiseStaticVariables();
    void Reset();
    void Update();
    void UpdateWantedLevel();
    void RegisterCrime(eCrimeType CrimeType, const CVector &Pos, u_native IDKey, bool bPoliceDontReallyCare);
    void RegisterCrime_Immediately(eCrimeType CrimeType, const CVector &Pos, u_native IDKey,
                                   bool bPoliceDontReallyCare);
    void SetWantedLevel(Int32 NewLev);
    void CheatWantedLevel(Int32 NewLev);
    void SetWantedLevelNoDrop(Int32 NewLev);
    void ClearWantedLevelAndGoOnParole();
    static void SetMaximumWantedLevel(Int32 NewMaxLev);
    eWantedLevel GetWantedLevel() { return m_WantedLevel; }
    void SetSwatRequired(bool);
    void SetFbiRequired(bool);
    void SetArmyRequired(bool);
    bool AreMiamiViceRequired();
    bool AreSwatRequired();
    bool AreFbiRequired();
    bool AreArmyRequired();
    Int32 NumOfHelisRequired();
    void ResetPolicePursuit();
    bool PoliceBackOff() const { return m_PoliceBackOff || m_PoliceBackOffGarage || m_EverybodyBackOff; }
    void ClearQdCrimes();
    bool AddCrimeToQ(eCrimeType ArgCrimeType, u_native ArgCrimeID, const CVector &Coors, bool bArgAlreadyReported,
                     bool bArgPoliceDontReallyCare);
    void UpdateCrimesQ();
    void ReportCrimeNow(eCrimeType CrimeType, const CVector &Coors, bool bPoliceDontReallyCare);
    bool CanCopJoinPursuit(CCopPed *pCopPed) const;
    bool SetPursuitCop(CCopPed *pCopPed);
    void RemovePursuitCop(CCopPed *pCopPed);
    bool IsInPursuit(CCopPed *pCopPed);
    void RemoveExcessPursuitCops();
    static Int32 WorkOutPolicePresence(CVector Coors, float Radius);
    static void UpdateEachFrame();
    bool IsClosestCop(CPed *pPed, const int iClosest) const;
private:
    static bool CanCopJoinPursuit(CCopPed *pCopPed, const uint8 nMaxCopsInPursuit, CCopPed **ppCopsInPursuit,
                                  uint8 &nCopsInPursuit);
    static CCopPed *ComputePursuitCopToDisplace(CCopPed *pCopPed, CCopPed **ppCopsInPursuit);
    static void RemovePursuitCop(CCopPed *pCopPed, CCopPed **ppCopsInPursuit, uint8 &nCopsInPursuit);
};
