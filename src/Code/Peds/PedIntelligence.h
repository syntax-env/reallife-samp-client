#pragma once

#include <stddef.h>
#include "../Core/Endianness.h"
#include "../Core/SArray.h"
#include "../Core/Timer.h"
#include "../Core/dma.h"
#include "../Event/EventGroup.h"
#include "../EventHandler/EventHandler.h"
#include "../Maths/Maths.h"
#include "../Maths/Vector.h"
#include "../Task/TaskManager.h"
#include "../Task/TaskTimer.h"
#include "../Task/TaskTypes.h"

class C2dEffect;
class CCollisionEventScanner;
class CDecision;
class CDecisionMaker;
class CDecisionMakerTypes;
class CDecisionSimple;
class CEntity;
class CEvent;
class CEventGroup;
class CEventScanner;
class CMentalState;
class CObject;
class CPed;
class CPedGroup;
class CPtrList;
class CTask;
class CTaskManager;
class CTaskSimpleClimb;
class CTaskSimpleDuck;
class CTaskSimpleFight;
class CTaskSimpleHoldEntity;
class CTaskSimpleInAir;
class CTaskSimpleJetPack;
class CTaskSimpleSwim;
class CTaskSimpleThrowProjectile;
class CTaskSimpleUseGun;
class CTaskTimer;
class CTickCounter;
class CVector;
class CVehicle;
class CVehicleThreats;
struct TInterestingEvent;

class CPedStuckChecker
{
    CVector m_vecPreviousPos;
    uint16 m_nStuckCounter;
    uint16 m_nStuck;
public:
    CPedStuckChecker();
    bool TestPedStuck(CPed *pPed, CEventGroup *pEventGroup);
    uint16 IsPedStuck() { return m_nStuck; }
    void ClearPedStuck()
    {
        m_nStuckCounter = 0;
        m_nStuck = 0;
    }
    // m_nStuck's values (the DWARF's anonymous enum, PedIntelligence.h:62)
    enum
    {
        PED_NOT_STUCK,
        PED_STUCK_STAND_FOR_JUMP,
        PED_STUCK_JUMP_FALLOFF_SIDE,
    };
};

class CEntityScanner
{
    friend class CPedIntelligence;
public:
    // ScanForEntitiesInRange's iScanType: which sector list it scans (the DWARF's anonymous enum, PedIntelligence.h:87)
    enum
    {
        VEHICLE_SCAN,
        PED_SCAN,
        OBJECT_SCAN,
    };
    enum
    {
        MAX_NUM_ENTITIES = 16
    };
    static const int ms_iScanPeriod;
protected:
    CTickCounter m_timer;
    CEntity *m_entities[MAX_NUM_ENTITIES];
    CEntity *m_pClosestEntity;
public:
    CEntityScanner();
    ~CEntityScanner();
    CEntity **GetEntitiesInRange() { return m_entities; }
    CTickCounter *GetTimer() { return &m_timer; }
protected:
    virtual void ScanForEntitiesInRange(const int iScanType, const CPed &ped);  // vtable 0
    CEntity *GetClosestEntity() const { return m_pClosestEntity; }
public:
    void Clear();
};

class CVehicleScanner : public CEntityScanner
{
public:
    static const float ms_fRadius;
    CVehicleScanner() {}
    ~CVehicleScanner() {}
    void ScanForVehiclesInRange(const CPed &ped);
    CVehicle *GetClosestVehicleInRange() const;
};

class CPedScanner : public CEntityScanner
{
public:
    CPedScanner() {}
    ~CPedScanner() {}
    void ScanForPedsInRange(const CPed &ped);
    CPed *GetClosestPedInRange() const;
};

class CObjectScanner : public CEntityScanner
{
public:
    CObjectScanner() {}
    ~CObjectScanner() {}
    void ScanForObjectsInRange(const CPed &ped);
    CObject *GetClosestObjectInRange() const;
};

class CAttractorScanner
{
    friend class CPedIntelligence;
public:
    static const int ms_iScanPeriod;
    static const int ms_iScanLatency;
private:
    bool m_bActivated;
    CTaskTimer m_timer;
    C2dEffect *m_pPreviousEffect;
    CEntity *m_pPreviousEntity;
    CEntity *m_entities[10];
    C2dEffect *m_effects[10];
    float m_minDistanceSquared[10];
public:
    CAttractorScanner();
    ~CAttractorScanner();
    void ScanForAttractorsInRange(const CPed &ped);
    void Activate();
    void DeActivate();
    bool IsActivated() const;
    void Pause(int32);
    void Clear();
    void SetEffectInUse(C2dEffect *pEffect) { m_pPreviousEffect = pEffect; }
    C2dEffect *GetEffectInUse() const { return m_pPreviousEffect; }
    static bool GetClosestAttractorOfType(const CVector &pos, const float radius, const Int32 ModelIndexToFind,
                                          const int32 queueType, const char *pTriggeredScriptName,
                                          const bool bMustBeFree, const C2dEffect *pEffectToNeglect,
                                          C2dEffect *&pClosestEffect, CEntity *&pClosestEntity);
    CTaskTimer *GetTimer() { return &m_timer; }
private:
    void ScanForAttractorsInPtrList(CPtrList &ptrList, const CPed &ped);
    void AddEffect(C2dEffect *pEffect, CEntity *pEntity, const CPed &ped);
    void GetNearestAttractorInRange(C2dEffect *&pEffect, CEntity *&pEntity) const;
    static CPed *GetNearestPedNotUsingAttractor(const C2dEffect &effect);
};

class CPedPotentialCollisionScanner
{
public:
    static const float ms_fPedAvoidDistance;
    CPedPotentialCollisionScanner() {}
    ~CPedPotentialCollisionScanner() {}
    void ScanForPedPotentialCollisionEvents(const CPed &ped, CPed *pClosestPed) const;
};

class CVehiclePotentialCollisionScanner
{
    friend class CPedIntelligence;
public:
    static const float ms_fVehiclePotentialRunOverDistance;
    static const float ms_fVehicleThreatMultiplier;
    static const float ms_fMinAvoidSpeed;
    static const float ms_fMinAvoidScaredSpeed;
    static const float ms_fSlowDiveDist;
    static const float ms_fFastDiveDist;
    static const float ms_fVehicleAvoidDistance;
    static const float ms_fMinIntersectionLength;
    static const int ms_iPeriod;
private:
    CTaskTimer m_timer;
public:
    CVehiclePotentialCollisionScanner() {}
    ~CVehiclePotentialCollisionScanner() {}
    void ScanForVehiclePotentialCollisionEvents(const CPed &ped, CEntity **ppNearbyVehicles, const int iMaxNumVehicles);
    void ResetTimer()
    {
        if (m_timer.IsSet())
            m_timer.Set(CTimer::GetTimeInMilliseconds(), -1);
    }
    CTaskTimer *GetTimer() { return &m_timer; }
};

class CBuildingPotentialCollisionScanner
{
public:
    static const float ms_fLookAheadDistanceWalking;
    static const float ms_fLookAheadDistanceRunning;
    static const float ms_fNormalZThreshold;
    static const int ms_iPeriod;
private:
    CTaskTimer m_timer;
public:
    CBuildingPotentialCollisionScanner();
    ~CBuildingPotentialCollisionScanner() {}
    void SetTimer(const int);
    void ScanForBuildingPotentialCollisionEvents(const CPed &ped);
    CTaskTimer *GetTimer();
};

class CObjectPotentialCollisionScanner
{
    friend class CPedIntelligence;
public:
    static const float ms_fObjectAvoidDistance;
    static const float ms_fMinIntersectionLength;
    static const int ms_iPeriod;
private:
    CTaskTimer m_timer;
public:
    CObjectPotentialCollisionScanner() {}
    ~CObjectPotentialCollisionScanner() {}
    void ScanForObjectPotentialCollisionEvents(const CPed &ped);
    CTaskTimer *GetTimer() { return &m_timer; }
};

class CPedAcquaintanceScanner
{
    friend class CPedIntelligence;
public:
    static int ms_iAcquaintanceScanPeriod;
    static int ms_iAcquaintanceLatencyPeriodDefinite;
    static int ms_iAcquaintanceLatencyPeriodMaybe;
    static float ms_fThresholdDotProduct;
protected:
    CTaskTimer m_timer;
    bool m_bActivatedEverywhere;
    bool m_bActivatedInVehicle;
    bool m_bActivatedDuringScriptCommands;
public:
    CPedAcquaintanceScanner(const bool bActivatedEverywhere, const bool bActivatedInVehicle,
                            const bool bActivatedDuringScriptCommands)
    {
        m_bActivatedEverywhere = bActivatedEverywhere;
        m_bActivatedInVehicle = bActivatedInVehicle;
        m_bActivatedDuringScriptCommands = bActivatedDuringScriptCommands;
    }
    ~CPedAcquaintanceScanner() {}
    void SetActivationState(const bool bActivatedEverywhere, const bool bActivatedInVehicle,
                            const bool bActivatedDuringScriptCommands)
    {
        m_bActivatedEverywhere = bActivatedEverywhere;
        m_bActivatedInVehicle = bActivatedInVehicle;
        m_bActivatedDuringScriptCommands = bActivatedDuringScriptCommands;
    }
    void ScanForPedAcquaintanceEvents(CPed &ped, CEntity **ppNearbyPeds, const int iMaxNumPeds);
    void FindClosestAcquaintance(CPed &ped, const int iAcquaintanceScanTypeExclusive, CEntity **ppNearbyPeds,
                                 const int iMaxNumPeds, CPed *&pAcquaintancePed, int &iAcquaintancePedScanType);
    void SetTimer(int32 msTime);
    CTaskTimer *GetTimer() { return &m_timer; }
protected:
    int ScanAcquaintanceTypes(const CPed &ped, const int iAcquaintanceScanTypeExclusive, const int iAddedType,
                              CPed *pOtherPed, CPed *&pAcquaintancePed, int &iAcquaintancePedScanType);
    bool AddAcquaintanceEvent(const CPed &ped, const int iAcquaintanceType, CPed *pAcquaintancePed);
    bool IsScanPermitted(const CPed &ped) const;
private:
    static bool CanJoinLARiot(const CPed &ped, const CPed &otherPed);
};

class CSexyPedScanner
{
    friend class CPedIntelligence;
public:
    static const int32 ms_fSexyPedRange;
    static const int32 ms_iScanPeriod;
    static const int32 ms_iSexyPedLatencyPeriod;
private:
    CTaskTimer m_timer;
public:
    CSexyPedScanner() {}
    ~CSexyPedScanner() {}
    void ScanForSexyPedEvents(const CPed &ped, CEntity **ppNearbyPeds, const int iMaxNumPeds);
    CTaskTimer *GetTimer() { return &m_timer; }
private:
    bool IsScanPermitted(const CPed &ped) const;
};

class CVehicleThreats
{
    int m_threats[4];
public:
    CVehicleThreats();
    ~CVehicleThreats() {}
    void Add(const int);
    bool IsThreat(const CVehicle &) const;
    void ClearThreats();
};

class CVehicleThreatScanner
{
public:
    CVehicleThreatScanner();
    ~CVehicleThreatScanner() {}
    void ScanForVehicleThreatEvents(const CPed &ped, const CVehicleThreats &vehicleThreats, CEntity **ppNearbyVehicles,
                                    const int iMaxNumVehicles, CEventGroup *pEventGroup) const;
};

class CNearbyFireScanner
{
    friend class CPedIntelligence;
public:
    static const int ms_iLatencyPeriod;
    static const float ms_fNearbyFireRange;
    static const float ms_fPotentialWalkIntoFireRange;
private:
    CTaskTimer m_timer;
public:
    CNearbyFireScanner() {}
    ~CNearbyFireScanner() {}
    void ScanForNearbyFires(const CPed &ped);
    CTaskTimer *GetTimer() { return &m_timer; }
};

class CMentalState
{
public:
    enum
    {
        ANGER_LOW = 3,
        ANGER_HIGH = 6,
    };
    enum
    {
        HEALTH_LOW = 50,
        HEALTH_REALLY_LOW = 10,
        CAR_HEALTH_LOW = 600,
        CAR_HEALTH_REALLY_LOW = 300,
    };
    enum
    {
        ANGER_RECOVERY_TIME = 3000,
    };
private:
    uint8 m_iAngerAtPlayer;
    uint8 m_iLastAngerAtPlayer;
    CTaskTimer m_angerTimer;
    uint16 m_iHealth;
    uint16 m_iLastHealth;
    uint16 m_iCarHealth;
    uint16 m_iLastCarHealth;
    uint8 m_bInCarLastTime;
public:
    CMentalState();
    ~CMentalState() {}
    void IncrementAnger(const int iAnger)
    {
        if (m_angerTimer.IsSet() && m_angerTimer.IsOutOfTime())
        {
            m_angerTimer.Set(CTimer::GetTimeInMilliseconds(), ANGER_RECOVERY_TIME);
            m_iAngerAtPlayer += iAnger;
        }
    }
    void Process(const CPed &ped);
};

class CCollisionEventScanner
{
public:
    bool m_bAlreadyHitByCar;
    static const float ms_fMinVelToDamagePedSqr;
    static const float ms_fTrailerMinVelToDamagePedSqr;
    CCollisionEventScanner() { m_bAlreadyHitByCar = false; }
    ~CCollisionEventScanner() {}
    void ScanForCollisionEvents(CPed &ped, CEventGroup *pEventGroup);
    void SetHitByCar() { m_bAlreadyHitByCar = true; }
};

class CEventScanner
{
    friend class CPedIntelligence;
public:
    // ScanForEventsNow's iScanType: which scanner to run at once (the DWARF's anonymous enum, PedIntelligence.h:844)
    enum
    {
        VEHICLE_POTENTIAL_COLLISION_SCAN,
        BUILDING_POTENTIAL_COLLISION_SCAN,
        OBJECT_POTENTIAL_COLLISION_SCAN,
        PED_POTENTIAL_COLLISION_SCAN,
        ATTRACTOR_SCAN,
        PED_ACQUAINTANCE_SCAN,
        SEXY_PED_SCAN,
    };
    static uint32 m_sDeadPedWalkingTimer;

private:
    int32 m_startTime;
    CVehiclePotentialCollisionScanner m_vehicleCollisionScanner;
    CObjectPotentialCollisionScanner m_objectCollisionScanner;
    CAttractorScanner m_attractorScanner;
    CPedAcquaintanceScanner m_acquaintanceScanner;
    CSexyPedScanner m_sexyPedScanner;
    CNearbyFireScanner m_fireScanner;
public:
    CEventScanner();
    ~CEventScanner();
    void ScanForEvents(CPed &ped);
    void ScanForEventsNow(const CPed &ped, const int iScanType);
    void Clear();
};

class CDecision
{
    friend class CDecisionMaker;
public:
    // the responses one decision chooses among (the DWARF's anonymous enum, PedIntelligence.h:894)
    enum
    {
        MAX_NUM_CHOICES = 6
    };
private:
    CTaskTypes::eTaskType m_tasks[MAX_NUM_CHOICES];
    uint8 m_probs[MAX_NUM_CHOICES][4];  // per event source (CEventSource's EVENT_SOURCE_*)
    bool m_bools[MAX_NUM_CHOICES][2];  // whether the response applies on foot, in a vehicle
public:
    CDecision();
    CDecision(const CDecision &);
    CDecision &operator=(const CDecision &src)
    {
        From(src);
        return *this;
    }
    void Set(int *pTasks, float (*probs)[4], int (*bools)[2], float (*facialProbs)[6]);
    void Add(const int iTaskType, float *pProbs, int *pBools);
    void SetDefault();
    bool HasResponse() const;
private:
    void From(const CDecision &src);
    void MakeDecision(const int iEventSourceType, const bool bInVehicle, const int iTaskTypeToReject1,
                      const int iTaskTypeToReject2, const int iTaskTypeToReject3, const int iTaskTypeToSeek,
                      int16 &iTask, int16 &iFacialTask) const;
};

class CDecisionSimple
{
    CTaskTypes::eTaskType m_tasks[6];
    float m_probs[6];
    int m_iSize;
public:
    CDecisionSimple()
    {
        for (int i = 0; i < 6; i++)
        {
            m_tasks[i] = CTaskTypes::TASK_NONE;
            m_probs[i] = 0;
        }
    }
    CDecisionSimple(const CDecisionSimple &);
    ~CDecisionSimple() {}
    CDecisionSimple &operator=(const CDecisionSimple &);
    void Set(int *pTasks, uint8 *pProbs, const int iSize);
    void SetDefault();
    void MakeDecision(const int iTaskTypeToSeek, int16 &iTaskType, int &index) const;
private:
    void From(const CDecisionSimple &);
};

class CDecisionMaker
{
    friend class CDecisionMakerTypes;
public:
    // one decision per event the decision makers respond to (m_eventIndices' values; the DWARF's anonymous enum,
    // PedIntelligence.h:1008)
    enum
    {
        MAX_NUM_DECISIONS = 41
    };
private:
    CDecision m_decisions[MAX_NUM_DECISIONS];
public:
    CDecisionMaker() { SetDefault(); }
    CDecisionMaker(const CDecisionMaker &);
    CDecisionMaker &operator=(const CDecisionMaker &src);
    void ClearDecisions();
    void AddDecision(const int index, const CDecision &decision);
    void FlushDecision(const int index);
    void AddEventResponse(const int index, const int iTaskType, float *pProbs, int *pBools);
    void SetDefault();
    bool HasResponse(const int index) const;
private:
    void From(const CDecisionMaker &src);
    void MakeDecision(const int index, const int iEventSourceType, const bool bInVehicle, const int iTaskTypeToReject1,
                      const int iTaskTypeToReject2, const int iTaskTypeToReject3, const int iTaskTypeToSeek,
                      int16 &iTask, int16 &iFacialTask) const;
};

class CDecisionMakerTypes
{
public:
    enum
    {
        DECISION_MAKER_PED_GROUPMEMBER,
        DECISION_MAKER_PED_COP,
        DECISION_MAKER_PED_RANDOM1,
        DECISION_MAKER_PED_RANDOM2,
        DECISION_MAKER_PED_RANDOM3,
        DECISION_MAKER_PED_FIREMAN,
        DECISION_MAKER_PED_EMPTY,
        DECISION_MAKER_PED_INDOORS,
        DECISION_MAKER_GROUP_RANDOM_AGGRESSIVE,
        DECISION_MAKER_GROUP_RANDOM_PASSIVE,
        DECISION_MAKER_MISSION0,
        DECISION_MAKER_MISSION1,
        DECISION_MAKER_MISSION2,
        DECISION_MAKER_MISSION3,
        DECISION_MAKER_MISSION4,
        DECISION_MAKER_MISSION5,
        DECISION_MAKER_MISSION6,
        DECISION_MAKER_MISSION7,
        DECISION_MAKER_MISSION8,
        DECISION_MAKER_MISSION9,
        MAX_NUM_DECISION_MAKER_TYPES
    };
    enum
    {
        DEFAULT_DECISION_MAKER = -1,
        PLAYER_DECISION_MAKER = -2
    };
    int m_iNoOfDecisionMakers;
    CDecisionMaker m_decisionMakers[MAX_NUM_DECISION_MAKER_TYPES];
    static bool m_bIsActive[MAX_NUM_DECISION_MAKER_TYPES];
    static UInt16 ScriptReferenceIndex[MAX_NUM_DECISION_MAKER_TYPES];
    static uint8 m_types[MAX_NUM_DECISION_MAKER_TYPES];

private:
    int m_eventIndices[96];
    CDecisionMaker m_defaultRandomPedDecisionMaker;
    CDecisionMaker m_defaultMissionPedDecisionMaker;
    CDecisionMaker m_defaultPlayerPedDecisionMaker;
    CDecisionMaker m_defaultRandomPedGroupDecisionMaker;
    CDecisionMaker m_defaultMissionPedGroupDecisionMaker;
    static CDecisionMakerTypes *m_pPedDecisionTypes;
public:
    static CDecisionMakerTypes *GetDecisionMakerTypes()
    {
        if (!m_pPedDecisionTypes)
            m_pPedDecisionTypes = new CDecisionMakerTypes;
        return m_pPedDecisionTypes;
    }
    ~CDecisionMakerTypes();
    void Init();
    void Flush();
    int AddDecisionMaker(const CDecisionMaker &decisionMaker, const uint8 iType, const Bool8 bDecisionMakerForMission,
                         int indexToReplace);
    void RemoveDecisionMaker(const int iDecisionMakerIndex);
    int CopyDecisionMaker(const int index, const int iType, const Bool8 bDecisionMakerForMission);
    void FlushDecisionMakerEventResponse(const int iDecisionMakerIndex, const int iEventType);
    void AddEventResponse(const int iDecisionMakerIndex, const int iEventType, const int iTaskType, float *pProbs,
                          int *pBools);
    void SetDefaultRandomPedDecisionMaker(const CDecisionMaker &decisionMaker);
    void SetDefaultMissionPedDecisionMaker(const CDecisionMaker &decisionMaker);
    void SetDefaultPlayerPedDecisionMaker(const CDecisionMaker &decisionMaker);
    void SetDefaultRandomPedGroupDecisionMaker(const CDecisionMaker &decisionMaker);
    void SetDefaultMissionPedGroupDecisionMaker(const CDecisionMaker &decisionMaker);
    void MakeDecision(const CPed &ped, const int iEventType, const int iEventSourceType, const bool bInVehicle,
                      const int iTaskToAvoid1, const int iTaskToAvoid2, const int iTaskToAvoid3, const int iTaskToSeek,
                      const bool bUseInGroupDecisionMaker, int16 &iTaskType, int16 &iFacialTaskType) const;
    int MakeDecision(const CPedGroup &pedGroup, const int iEventType, const int iEventSourceType, const bool bInVehicle,
                     const int iTaskToAvoid1, const int iTaskToAvoid2, const int iTaskToAvoid3,
                     const int iTaskToSeek) const;
    bool HasResponse(const CPed &ped, const int *pEventTypes, const int iNoOfEventTypes) const;
    void LoadEventIndices();
    int GetEventIndex(const int iEventType) const;
    static void Save();
    static void Load();
private:
    CDecisionMakerTypes()
        : m_iNoOfDecisionMakers(0)
    {
        for (int i = 0; i < MAX_NUM_DECISION_MAKER_TYPES; i++)
        {
            ScriptReferenceIndex[i] = 1;
            m_bIsActive[i] = false;
            m_types[i] = 0;
        }
    }
    void LoadEventIndices(int *pMap, const char *pName);
};

// inline (pedintelligence.h lines 906-1188 in the DWARF), from their inlined copies
// (CDecisionMakerTypesFileLoader::LoadDefaultDecisionMaker)
inline CDecisionMaker &CDecisionMaker::operator=(const CDecisionMaker &src)
{
    From(src);
    return *this;
}

inline void CDecisionMaker::MakeDecision(const int index, const int iEventSourceType, const bool bInVehicle,
                                         const int iTaskTypeToReject1, const int iTaskTypeToReject2,
                                         const int iTaskTypeToReject3, const int iTaskTypeToSeek, int16 &iTask,
                                         int16 &iFacialTask) const
{
    const CDecision &decision = m_decisions[index];
    decision.MakeDecision(iEventSourceType, bInVehicle, iTaskTypeToReject1, iTaskTypeToReject2, iTaskTypeToReject3,
                          iTaskTypeToSeek, iTask, iFacialTask);
}

inline void CDecisionMaker::AddDecision(const int index, const CDecision &decision)
{
    m_decisions[index] = decision;
}

inline void CDecisionMaker::FlushDecision(const int index)
{
    m_decisions[index].SetDefault();
}

inline void CDecisionMaker::AddEventResponse(const int index, const int iTaskType, float *pProbs, int *pBools)
{
    m_decisions[index].Add(iTaskType, pProbs, pBools);
}

inline bool CDecisionMaker::HasResponse(const int index) const
{
    const CDecision &decision = m_decisions[index];
    return decision.HasResponse();
}

inline void CDecisionMaker::SetDefault()
{
    for (int i = 0; i < MAX_NUM_DECISIONS; i++)
    {
        m_decisions[i].SetDefault();
    }
}

inline void CDecisionMaker::From(const CDecisionMaker &src)
{
    for (int i = 0; i < MAX_NUM_DECISIONS; i++)
    {
        m_decisions[i] = src.m_decisions[i];
    }
}

inline void CDecisionMakerTypes::SetDefaultRandomPedDecisionMaker(const CDecisionMaker &decisionMaker)
{
    m_defaultRandomPedDecisionMaker = decisionMaker;
}

inline void CDecisionMakerTypes::SetDefaultMissionPedDecisionMaker(const CDecisionMaker &decisionMaker)
{
    m_defaultMissionPedDecisionMaker = decisionMaker;
}

inline void CDecisionMakerTypes::SetDefaultPlayerPedDecisionMaker(const CDecisionMaker &decisionMaker)
{
    m_defaultPlayerPedDecisionMaker = decisionMaker;
}

inline void CDecisionMakerTypes::SetDefaultRandomPedGroupDecisionMaker(const CDecisionMaker &decisionMaker)
{
    m_defaultRandomPedGroupDecisionMaker = decisionMaker;
}

inline void CDecisionMakerTypes::SetDefaultMissionPedGroupDecisionMaker(const CDecisionMaker &decisionMaker)
{
    m_defaultMissionPedGroupDecisionMaker = decisionMaker;
}

inline int CDecisionMakerTypes::GetEventIndex(const int iEventType) const
{
    return m_eventIndices[iEventType];
}

class CDecisionMakerTypesFileLoader
{
public:
    static char *ms_ped_DM_Names[];
    static char *ms_grp_DM_Names[];
    CDecisionMakerTypesFileLoader();
    ~CDecisionMakerTypesFileLoader();
    static void LoadDefaultDecisionMaker();
    static int LoadDecisionMaker(const char *pFileName, const uint8 iType, const Bool8 bDecisionMakerForMission,
                                 int indexToReplace);
    static bool LoadDecisionMaker(const char *pFileName, CDecisionMaker &decisionMaker);
    static void UnloadDecisionMaker(const int iDecisionMakerIndex);
    static void ReStart();
    static void GetPedDMName(const int index, char *pName);
    static void GetGrpDMName(const int index, char *pName);
};

class CPedIntelligence
{
public:
    static const float ms_fSenseRange;
    static const float ms_fSenseRangeOfMissionPeds;
    static const float ms_fSenseRangeOfGangPeds;
    static const float ms_fFollowNodeThresholdDistance;
    static int ms_iDesiredMoveState;
    static const int ms_iStaticCounterStuckCount;
    friend class CPed;
    // the script commands read m_iHighestPriorityEventType (private in the DWARF)
    friend class CRunningScript;
    friend class CDecisionMakerTypes;
    // HandleEvents reads m_taskManager (private in the DWARF) with no inlined GetTaskManager
    friend class CEventHandler;

private:
    CPed *m_pPed;
    CTaskManager m_taskManager;
    CEventHandler m_eventHandler;
    CEventGroup m_eventGroup;
    int m_iDecisionMakerType;
    int m_iDecisionMakerTypeInGroup;
    float m_fHearingRange;
    float m_fSeeingRange;
    int m_iMaxNumFriendsToInform;
    float m_fMaxInformFriendDistance;
    float m_fFollowNodeThresholdDistance;
    int8 m_iNextEventResponseSequence;
    uint8 m_iHighestPriorityEventType;
    uint8 m_iHighestPriorityEventPriority;
    CVehicleScanner m_vehicleScanner;
    CPedScanner m_pedScanner;
    CMentalState m_mentalState;
    CEventScanner m_eventScanner;
    CCollisionEventScanner m_collisionEventScanner;
    CPedStuckChecker m_stuckChecker;
    int m_iStaticCounter;
    uint32 m_iNumFramesWithoutCollision;
    CVector m_vPedPositionAtFirstCollision;
    static const uint32 ms_iNumCollisionFramesTolerance;
    static const float ms_iStaticCountColPosToleranceSqr;
    CEntity *m_pInterestingEntities[3];
public:
    CPedIntelligence(CPed *);
    ~CPedIntelligence();
    void SetPedDecisionMakerType(const int iType);
    int GetPedDecisionMakerType() const { return m_iDecisionMakerType; }
    void SetPedDecisionMakerTypeInGroup(const int iType);
    int GetPedDecisionMakerTypeInGroup() const;
    void RestorePedDecisionMakerType();
    CTaskManager *GetTaskManager() { return &m_taskManager; }
    void AddTaskPhysResponse(CTask *pTask, const bool bForce);
    void AddTaskEventResponseTemp(CTask *pTask, const bool bForce);
    void AddTaskEventResponseNonTemp(CTask *pTask, const bool bForce);
    void AddTaskPrimary(CTask *pTask, const bool bForce)
    {
        m_taskManager.SetTask(pTask, CTaskManager::TASK_PRIORITY_PRIMARY, bForce);
    }
    void AddTaskDefault(CTask *pTask, const bool bForce)
    {
        m_taskManager.SetTask(pTask, CTaskManager::TASK_PRIORITY_DEFAULT, bForce);
    }
    void AddTaskPrimaryMaybeInGroup(CTask *pTask, const bool bAcceptWhenDead);
    void ClearTaskEventResponse() { m_taskManager.ClearTaskEventResponse(); }
    void AddTaskSecondaryDuck(CTask *pTask)
    {
        m_taskManager.SetTaskSecondary(pTask, CTaskManager::TASK_SECONDARY_DUCK);
    }
    void AddTaskSecondarySay(CTask *pTask) { m_taskManager.SetTaskSecondary(pTask, CTaskManager::TASK_SECONDARY_SAY); }
    void AddTaskSecondaryAttack(CTask *pTask)
    {
        m_taskManager.SetTaskSecondary(pTask, CTaskManager::TASK_SECONDARY_ATTACK);
    }
    void AddTaskSecondaryFacialComplex(CTask *pTask)
    {
        m_taskManager.SetTaskSecondary(pTask, CTaskManager::TASK_SECONDARY_FACIAL_COMPLEX);
    }
    void AddTaskSecondaryPartialAnim(CTask *pTask)
    {
        m_taskManager.SetTaskSecondary(pTask, CTaskManager::TASK_SECONDARY_PARTIAL_ANIM);
    }
    void AddTaskSecondaryIK(CTask *pTask) { m_taskManager.SetTaskSecondary(pTask, CTaskManager::TASK_SECONDARY_IK); }
    void AddTaskSecondary(CTask *pTask, const int iType) { m_taskManager.SetTaskSecondary(pTask, iType); }
    CTask *GetTaskPhysResponse() const { return m_taskManager.GetTask(CTaskManager::TASK_PRIORITY_PHYSICAL_RESPONSE); }
    // the DWARF's copy has a local `p` and three GetTask calls (CPedScriptedTaskRecord::Process,
    // CPedGroup::Teleport)
    CTask *GetTaskEventResponse() const
    {
        CTask *p = m_taskManager.GetTask(CTaskManager::TASK_PRIORITY_PHYSICAL_RESPONSE);
        if (p == NULL)
            p = m_taskManager.GetTask(CTaskManager::TASK_PRIORITY_EVENT_RESPONSE_TEMP);
        if (p == NULL)
            p = m_taskManager.GetTask(CTaskManager::TASK_PRIORITY_EVENT_RESPONSE_NONTEMP);
        return p;
    }
    CTask *GetTempTaskEventResponse() const;
    // the body is from its inlined copies (CEventHandler::HandleEvents, CPlayerPed::CanPlayerStartMission)
    CTask *GetNonTempTaskEventResponse() const
    {
        CTask *p = m_taskManager.GetTask(CTaskManager::TASK_PRIORITY_PHYSICAL_RESPONSE);
        if (p == NULL)
            p = m_taskManager.GetTask(CTaskManager::TASK_PRIORITY_EVENT_RESPONSE_NONTEMP);
        return p;
    }
    CTask *GetTaskPrimary() const { return m_taskManager.GetTask(CTaskManager::TASK_PRIORITY_PRIMARY); }
    CTask *GetTaskDefault() const { return m_taskManager.GetTask(CTaskManager::TASK_PRIORITY_DEFAULT); }
    CTask *GetTaskSecondaryDuck() const { return m_taskManager.GetTaskSecondary(CTaskManager::TASK_SECONDARY_DUCK); }
    CTask *GetTaskSecondarySay() const { return m_taskManager.GetTaskSecondary(CTaskManager::TASK_SECONDARY_SAY); }
    CTask *GetTaskSecondaryAttack() const
    {
        return m_taskManager.GetTaskSecondary(CTaskManager::TASK_SECONDARY_ATTACK);
    }
    CTask *GetTaskSecondaryFacialComplex() const
    {
        return m_taskManager.GetTaskSecondary(CTaskManager::TASK_SECONDARY_FACIAL_COMPLEX);
    }
    CTask *GetTaskSecondaryPartialAnim() const
    {
        return m_taskManager.GetTaskSecondary(CTaskManager::TASK_SECONDARY_PARTIAL_ANIM);
    }
    CTask *GetTaskSecondaryIK() const { return m_taskManager.GetTaskSecondary(CTaskManager::TASK_SECONDARY_IK); }
    CTask *GetTaskSecondary(const int iType) const { return m_taskManager.GetTaskSecondary(iType); }
    CTask *GetTaskActive() const { return m_taskManager.GetActiveTask(); }
    CTask *GetTaskActiveSimplest() const { return m_taskManager.GetSimplestActiveTask(); }
    CTask *GetTaskPrimarySimplest() const;
    CTask *GetTaskDefaultSimplest() const;
    CTask *FindTaskActiveByType(const int iType) const { return m_taskManager.FindActiveTaskByType(iType); }
    CTask *FindTaskEventResponseByType(const int iType) const
    {
        CTask *p = m_taskManager.FindTaskByType(CTaskManager::TASK_PRIORITY_EVENT_RESPONSE_TEMP, iType);
        if (!p)
            p = m_taskManager.FindTaskByType(CTaskManager::TASK_PRIORITY_EVENT_RESPONSE_NONTEMP, iType);
        return p;
    }
    CTask *FindTaskPrimaryByType(const int iType) const
    {
        return m_taskManager.FindTaskByType(CTaskManager::TASK_PRIORITY_PRIMARY, iType);
    }
    CTask *FindTaskDefaultByType(const int iType) const
    {
        return m_taskManager.FindTaskByType(CTaskManager::TASK_PRIORITY_DEFAULT, iType);
    }
    CTask *FindTaskByType(const int iType) const;
    bool HasTaskSecondary(const CTask *pTask) const { return m_taskManager.HasTaskSecondary(pTask); }
    CTaskSimpleFight *GetTaskFighting() const;
    CTaskSimpleUseGun *GetTaskUseGun() const;
    CTaskSimpleThrowProjectile *GetTaskThrow() const;
    CTaskSimpleHoldEntity *GetTaskHold(const bool bOnlyReturnSecondaryTask) const;
    CTaskSimpleSwim *GetTaskSwim() const;
    CTaskSimpleDuck *GetTaskDuck(bool bSecondaryVersionOnly) const;
    CTaskSimpleJetPack *GetTaskJetPack() const;
    CTaskSimpleInAir *GetTaskInAir() const;
    CTaskSimpleClimb *GetTaskClimb() const;
    bool GetUsingParachute() const;
    int GetMoveStateFromGoToTask() const;
    void SetTaskDuckSecondary(uint16 nTime);
    void ClearTaskDuckSecondary();
    void ClearTasks(const bool bClearMainTask, const bool bClearSecondaryTask);
    void FlushImmediately(const bool bRestartDefaultTasks);
    CEvent *AddEvent(CEvent &rEvent, const bool bForcePersistence)
    {
        return m_eventGroup.Add(rEvent, bForcePersistence);
    }
    void RemoveEvent(CEvent *pEvent) { m_eventGroup.Remove(pEvent); }
    bool HasEventOfType(const CEvent *pEvent) const { return m_eventGroup.HasEventOfType(pEvent); }
    CEvent *GetEventOfType(const int iEventType) const { return m_eventGroup.GetEventOfType(iEventType); }
    bool HasEvent(const CEvent *pEvent) const { return m_eventGroup.HasEvent(pEvent); }
    void TickEvents() { m_eventGroup.TickEvents(); }
    void RemoveInvalidEvents(bool bEverythingButScriptEvents)
    {
        m_eventGroup.RemoveInvalidEvents(bEverythingButScriptEvents);
    }
    void ReorganiseEvents() { m_eventGroup.Reorganise(); }
    CEvent *GetHighestPriorityEvent() const { return m_eventGroup.GetHighestPriorityEvent(); }
    int GetCurrentEventType() const { return m_eventHandler.GetCurrentEventType(); }
    CEvent *GetCurrentEvent() const { return m_eventHandler.GetCurrentEvent(); }
    int GetNumEventsInQueue() const { return m_eventGroup.GetNumEventsInQueue(); }
    static bool AreFriends(const CPed &ped1, const CPed &ped2);
    bool IsFriendlyWith(const CPed &otherPed) const;
    bool IsThreatenedBy(const CPed &otherPed) const;
    bool Respects(const CPed &otherPed) const;
    CVehicle *IsInACarOrEnteringOne();
    void ResetStaticCounter();
    int GetStaticCounter() const { return m_iStaticCounter; }
    CMentalState &GetMentalState() { return m_mentalState; }
    void IncrementAngerAtPlayer(const int iAnger) { m_mentalState.IncrementAnger(iAnger); }
    CEntity **GetNearbyPeds() { return m_pedScanner.GetEntitiesInRange(); }
    int GetMaxNumPedsInRange() const { return CEntityScanner::MAX_NUM_ENTITIES; }
    CPed *GetClosestPedInRange() const { return m_pedScanner.GetClosestPedInRange(); }
    CEntity **GetNearbyVehicles() { return m_vehicleScanner.GetEntitiesInRange(); }
    int GetMaxNumVehiclesInRange() const;
    CVehicle *GetClosestVehicleInRange() const { return m_vehicleScanner.GetClosestVehicleInRange(); }
    bool IsRespondingToEvent(const int iEventType) const;
    CCollisionEventScanner *GetCollisionScanner();
    CEventScanner *GetEventScanner() { return &m_eventScanner; }
    void ActivateEffectScanner();
    void DeActivateEffectScanner();
    C2dEffect *GetEffectInUse() const;
    void SetEffectInUse(C2dEffect *pEffect);
    bool IsAttractorScannerActivated() const;
    void PauseEffectScanner(int32);
    void SetPedThreatScannerActivationState(const bool bActivatedEverywhere, const bool bActivatedInVehicle,
                                            const bool bActivatedDuringScriptCommands)
    {
        m_eventScanner.m_acquaintanceScanner.SetActivationState(bActivatedEverywhere, bActivatedInVehicle,
                                                                bActivatedDuringScriptCommands);
    }
    void SetHearingRange(const float fRange);
    void SetSeeingRange(const float fRange);
    bool IsInHearingRange(const CVector &vTarget) const;
    bool IsInSeeingRange(const CVector &vTarget) const;
    bool IsInSeeingRange(CEntity *entity) const;
    float GetSenseRange() const { return MAX(m_fHearingRange, m_fSeeingRange); }  // no CMaths::Max in its copies
    float CanSeeEntityWithLights(const CEntity *pTargetEnt, bool bHasSeenEnt) const;
    void SetInformRespectedFriends(const float f, const int N)
    {
        m_fMaxInformFriendDistance = f;
        m_iMaxNumFriendsToInform = N;
    }
    int GetMaxNumRespectedFriendsToInform() const { return m_iMaxNumFriendsToInform; }
    float GetMaxInformRespectedFriendDistance() const { return m_fMaxInformFriendDistance; }
    bool FindRespectedFriendInInformRange();
    void ProcessFirst();
    void Process();
    void ProcessAfterProcCol();
    void ProcessAfterPreRender();
    void ProcessEventHandler();
    void SetFollowNodeThresholdDistance(const float f) { m_fFollowNodeThresholdDistance = f; }
    float GetFollowNodeThresholdDistance() const { return m_fFollowNodeThresholdDistance; }
    void SetNextEventResponseSequence(const int);
    int GetNextEventResponseSequence() const { return m_iNextEventResponseSequence; }
    bool IsPedGoingSomewhereOnFoot() const;
    void FlushIntelligence();
    int CountTasks(SArray<CTask *> &) const;
    int CountEvents() const;
    bool TestForStealthKill(CPed *pTargetPed, bool bAboutToDoKill);
    void RecordEventForScript(const int iEventType, const int iEventPriority);
    uint8 GetRecordedEventForScript() const;
    void StopTimers(const CEvent *pEvent) { m_taskManager.StopTimers(pEvent); }
    bool8 HasInterestingEntites();
    bool8 IsInterestingEntity(CEntity *pEntity);
    void LookAtInterestingEntities();
    void AddInterestingEntity(CEntity *pEntity);
    bool8 RemoveInterestingEntity(CEntity *pEntity);
    void RemoveAllInterestingEntities();
    static void SortAndStaggerAllPedsEventScannerTimers();
    uint16 IsPedStuckInAir() { return m_stuckChecker.IsPedStuck(); }
    void ClearPedStuckInAir() { m_stuckChecker.ClearPedStuck(); }
    bool IsPedGoingForCarDoor();
    static void *operator new(size_t nSize);
    static void *operator new(size_t nSize, int32 index);
    static void operator delete(void *pVoid);
    static void operator delete(void *pVoid, int32 index);
    void Save();
    void Load();
private:
    void ProcessStaticCounter();
};

struct TInterestingEvent
{
    uint32 m_eType;
    uint32 m_iStartTime;
    CEntity *m_pEntity;
};

class CInterestingEvents
{
    TInterestingEvent m_Events[8];
    uint8 m_EventPriorities[29];
    uint16 m_EventDurations[29];
    uint32 m_NextTimeToAcceptEvents[29];
    uint8 m_bIsActive : 1;
    uint8 m_bIgnoreEventsBehindPlayer : 1;
    uint8 m_bWaitForEventDurationToComplete : 1;
    uint8 m_bUseTimeDelayBeforeAddingSimilarEvent : 1;
    uint32 m_iCurrentFrameCounter;
    uint32 m_iLastScanTime;
    static const uint32 ms_iScanFrequency;
    float m_fEventRadius;
    CVector m_ScanOrigin;
    CVector m_ViewVec;
    int8 m_iLookingAtEvent;
public:
    CInterestingEvents();
    ~CInterestingEvents();
    void ScanForNearbyEntities();
    const TInterestingEvent *GetInterestingEvent();
    void InvalidateEvent(const TInterestingEvent *pInvalidEvent);
    void InvalidateNonVisibleEvents();
    bool IsActive() { return m_bIsActive; }
    void SetActive(bool b) { m_bIsActive = b; }
    bool GetIgnoreEventsBehindPlayer();
    void SetIgnoreEventsBehindPlayer(bool);
    float GetEventRadius();
    void SetEventRadius(float);
    enum EType
    {
        ENone,
        EPedsChatting,
        EPedSunbathing,
        EPedUsingAttractor,
        EProzzyNearby,
        ECopNearby,
        ECriminalNearby,
        EGangMemberNearby,
        ESexyCar,
        ESexyPed,
        EPlaneFlyby,
        EPedRevived,
        EEmergencyServicesArrived,
        EPanickedPed,
        EMadDriver,
        EPedRunOver,
        EPedKnockedOffBike,
        ECarCrash,
        ERoadRage,
        EFistFight,
        ECarJacking,
        EHelicopterOverhead,
        EGunshotFired,
        EGangAttackingPed,
        EGangFight,
        ECopKillingCriminal,
        ESwatTeamAbseiling,
        EExplosion,
        EPedGotKilled,
        ENumCategories,
    };
    void Add(CInterestingEvents::EType eType, CEntity *pEntity);
};

extern CInterestingEvents g_InterestingEvents;
