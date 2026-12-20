#pragma once

#include "../Core/Endianness.h"
#include "../Core/dma.h"
#include "DamageMgr.h"
#include "Vehicle.h"
#include "door.h"
#include "../../RWMBR/SDK/src/baframe.h"

class CPed;
class CTrain;
class CTrainNode;
class CVector;

// The track files InitTrains reads, one per track
enum
{
    TTYPE_MAIN,
    TTYPE_SF,
    TTYPE_DOCKS,
    TTYPE_PARRALLEL_STRETCH,
    TTYPE_NUMBEROFTHEM,
};

// CTrainNode keeps its coordinates and length along the track as fixed point, in these steps a unit (names ours,
// not the original's (unconfirmed))
#define TRACK_COORD_SCALE 8.0f
#define TRACK_LENGTH_SCALE 3.0f

class CTrainNode
{
    Int16 CoorX;
    Int16 CoorY;
    Int16 CoorZ;
    UInt16 LengthFromStart;
    uint8 lighting;
    bool bLightingHasBeenCalculated;

public:
    CTrainNode() { bLightingHasBeenCalculated = false; }
    void SetCoorsX(float Coor) { CoorX = (Int16)(Coor * TRACK_COORD_SCALE); }
    void SetCoorsY(float Coor) { CoorY = (Int16)(Coor * TRACK_COORD_SCALE); }
    void SetCoorsZ(float Coor) { CoorZ = (Int16)(Coor * TRACK_COORD_SCALE); }
    float GetCoorsX() { return CoorX / TRACK_COORD_SCALE; }
    float GetCoorsY() { return CoorY / TRACK_COORD_SCALE; }
    float GetCoorsZ() { return CoorZ / TRACK_COORD_SCALE; }
    CVector GetCoors() { return CVector(GetCoorsX(), GetCoorsY(), GetCoorsZ()); }
    void SetLengthFromStart(float Length) { LengthFromStart = (UInt16)(Length * TRACK_LENGTH_SCALE); }
    float GetLengthFromStart() { return LengthFromStart / TRACK_LENGTH_SCALE; }
    uint8 GetLightingFromCollision();
};

class CTrain : public CVehicle
{
public:
    // DoorState
    enum
    {
        DOORS_CLOSED,
        DOORS_OPENING,
        DOORS_OPEN,
        DOORS_CLOSING,
    };
    // m_PassengersMode, the steps of a stop at a station
    enum
    {
        EReadyToDisembark,
        EDisembarking,
        EReadyToBoard,
        EBoarding,
        EFinishedBoarding,
    };
    // GenTrain_Status
    enum
    {
        TGEN_NOTRAINPENDING,
        TGEN_TRAINPENDING,
    };

    UInt16 CurrentNode;
    float LinearSpeed;
    float PositionOnTrack;
    float OffsetFromLeader;
    float Gas;
    float Brake;
    struct CTrainFlags
    {
        UInt8 bDoorsReady : 1;
        UInt8 bAtStation : 1;
        UInt8 bPassengersCanBoard : 1;
        UInt8 bEngine : 1;
        UInt8 bCaboose : 1;
        UInt8 bMissionTrain : 1;
        UInt8 bDirection : 1;
        UInt8 bStopForStations : 1;
        UInt8 bDerailed : 1;
        UInt8 bIsForcedToSlowDown : 1;
        UInt8 bHasPassengerCarriages : 1;
    };
    CTrain::CTrainFlags m_nTrainFlags;
    UInt32 m_StopAtStationTimer;
    UInt8 TrainType;
    uint32 m_nDoorTimer;
    Int16 DoorState;
    uint8 m_PassengersMode;
    uint8 m_NumPassengersOnTrain : 4;
    uint8 m_NumPassengersToBoard : 4;
    CPed *m_pRandomPedForTrain;
    CTrain *pLinkedToForward;
    CTrain *pLinkedToBackward;
    CDoor Door[6];
    RwFrame *m_aTrainNodes[17];
    static CVector aStationCoors[6];
    static bool bHelpToSetStations;
    static bool bDisableRandomTrains;
    static Int32 GenTrain_Status;
    static Int32 GenTrain_GenerationNode;
    static bool GenTrain_Direction;
    static UInt32 GenTrain_TrainConfig;
    static Int32 GenTrain_Track;
    void AddPassenger(CPed *pPed);
    void RemovePassenger(CPed *pPed);
    void RemoveRandomPassenger();
    void AddNearbyPedAsRandomPassenger();
    CTrain(int, UInt8);
    virtual ~CTrain();  // vtable 0
    virtual void ProcessControl();  // vtable 11
    virtual void PreRender();  // vtable 18
    virtual void Render();  // vtable 19
    virtual void SetModelIndex(uint32 index);  // vtable 6
    bool IsInTunnel();
    static void ReadAndInterpretTrackFile(char *pFileName, CTrainNode **ppTrackNodes, Int32 *pNumTrackNodes,
                                          float *pTotalLengthOfTrack, Int32 TrackType);
    static void InitTrains();
    static void Shutdown();
    static void UpdateTrains();
    static void DisableRandomTrains(bool bDisable);
    static void CreateMissionTrain(CVector StartCoors, bool bDirection, UInt32 TrainConfig, CTrain **ppEngine,
                                   CTrain **ppLastCarriage, Int32 Node, Int32 TrackType, bool bIsMissionTrain);
    static void RemoveMissionTrains();
    static void ReleaseMissionTrains();
    static void ReleaseOneMissionTrain(CTrain *pEngine);
    static void RemoveOneMissionTrain(CTrain *pEngine);
    static void RemoveAllTrains();
    static void SetTrainSpeed(CTrain *pTrain, float NewSpeed);
    static void SetTrainCruiseSpeed(CTrain *pTrain, float NewSpeed);
    static CTrain *FindCaboose(CTrain *pEngine);
    static CTrain *FindEngine(CTrain *pEngine);
    static CTrain *FindCarriage(CTrain *pEngine, UInt8 CarriageNumber);
    static void FindCoorsFromPositionOnTrack(float Position, Int32 Track, CVector *pCoors);
    static Int32 FindClosestTrackNode(CVector Coors, Int32 *pTrackType);
    static CTrain *FindNearestTrain(CVector Coors, bool bOnlyEngine);
    static void SetNewTrainPosition(CTrain *pEngine, CVector NewCoors);
    static bool IsNextStationAllowed(CTrain *pTrain);
    static void SkipToNextAllowedStation(CTrain *pTrain);
    static void FindNextStationPositionInDirection(bool bDir, float PosOnTrack, float *pResultPosOnTrack,
                                                   Int32 *pStation);
    void OpenTrainDoor(float timeRatio);
    CVector GetNearestDoor(CVector);
    bool FindMaximumSpeedToStopAtStations(float *pMaxSpeed);
    Int32 FindNumCarriagesPulled();
    void FindPositionOnTrackFromCoors();
    virtual void Teleport(CVector NewCoors, Bool8 bClearOrientation);  // vtable 15
    bool FindSideStationIsOn();
    static void DoTrainGenerationAndRemoval();
    virtual bool IsRoomForPedToLeaveCar(uint32 nDoor, CVector *pvecCarJackOffset);  // vtable 46
    virtual void OpenDoor(CPed *pPed, int32 index, eDoors DoorID, float timeRatio,
                          bool bPlaySoundSample);  // vtable 28
    virtual float GetDooorAngleOpenRatio(const eDoors DoorId) const;  // vtable 30
    virtual float GetDooorAngleOpenRatio(uint32 iDoorIndex) const;  // vtable 35
};

void MarkSurroundingEntitiesForCollisionWithTrain(CVector CenterPoint, float Size, CEntity *pException,
                                                  bool bOnlyVehicles);
