// Hand-written from the reference header (tools/dwarf2h.py); inline bodies added as needed.
#pragma once

#include "../Core/dma.h"

class CAutomobile;
class CEntity;
class CHeli;
class CLinkAddress;
class CNodeAddress;
class CPhysical;
class CPlane;
class CPtrList;
class CSector;
class CVector;
class CVehicle;

// FindPathDirection's results, the bits PickNextNodeRandomly and PickNextNodeForPlayer test against the turns a
// car's lane allows. Names ours, not the original's (unconfirmed): the DWARF has no names for them.
#define PATHDIR_UNKNOWN 0  // a node missing, not loaded, or a zero-length link
#define PATHDIR_STRAIGHT 1  // straight on (the links' directions within about 66 degrees)
#define PATHDIR_RIGHT 2
#define PATHDIR_LEFT 4

// The width of a lane in metres: a car's lane offset from the link's centre line is its lane (from the middle of the road)
// times this. Name ours, not the original's (unconfirmed).
#define LANE_WIDTH 5.4f

// A random car's rating (ChooseModel's out-parameter, passed on to its occupants' CPopulation::AddPedInCar): what kind
// of car it is and so who drives it. Names ours, not the original's (unconfirmed): the DWARF has no enum for them.
// 0 to 11 are the ratings vehicles.ide gives the car models (the strings CFileLoader turns into
// CVehicleModelInfo::GetVehicleList()'s values); 13 to 23 are the cops' and the gangs' ped types plus 7 (AddPedInCar).
#define CARRATING_NORMAL 0
#define CARRATING_POORFAMILY 1
#define CARRATING_RICHFAMILY 2
#define CARRATING_EXECUTIVE 3
#define CARRATING_WORKER 4
#define CARRATING_BIG 5
#define CARRATING_TAXI 6
#define CARRATING_MOPED 7
#define CARRATING_MOTORBIKE 8
#define CARRATING_LEISUREBOAT 9
#define CARRATING_WORKERBOAT 10
#define CARRATING_BICYCLE 11
#define CARRATING_COPS 13
#define CARRATING_GANG1 14  // the ten gangs' cars: CARRATING_GANG1 + gang
#define CARRATING_GANG10 23
#define CARRATING_POLICEBOAT 24  // a cop car made on water
#define CARRATING_DEALERS 25

class CCarCtrl
{
public:
    static float CarDensityMultiplier;
    static int32 NumRandomCars;
    static int32 NumLawEnforcerCars;
    static int32 NumMissionCars;
    static int32 NumParkedCars;
    static int32 NumPermanentVehicles;
    static int32 NumAmbulancesOnDuty;
    static int32 NumFireTrucksOnDuty;
    static UInt32 LastTimeAmbulanceCreated;
    static UInt32 LastTimeFireTruckCreated;
    static UInt32 LastTimeLawEnforcerCreated;
    static float TimeNextMadDriverChaseCreated;
    static UInt8 CountDownToCarsAtStart;
    static bool bCarsGeneratedAroundCamera;
    static Int32 MaxNumberOfCarsInUse;
    static Int32 MiamiViceCycle;
    static UInt32 LastTimeMiamiViceGenerated;
    static bool bAllowEmergencyServicesToBeCreated;
    static bool bCarIsBeingCreated;
    static void GenerateRandomCars();
    static void GenerateOneRandomCar();
    static void SetUpDriverAndPassengersForVehicle(CVehicle *pNewVehicle, Int32 CarRating, Int32 MinPassengers,
                                                   bool bMustBeMale, bool bCriminal, Int32 MaxPassengers);
    static CVehicle *CreateCarForScript(Int32 ModelIndex, CVector vecPosition, Bool8 bAddToMissionCleanup);
    static void SetCoordsOfScriptCar(CVehicle *pVehicle, float NewX, float NewY, float NewZ, Bool8 bClearCarOrientation,
                                     Bool8 bAddOffset);
    static int32 ChooseModel(Int32 *CarRating);
    static void RemoveDistantCars();
    static void RemoveCarsIfThePoolGetsFull();
    static void RemoveDistantCarsSector(CSector &);
    static void RemoveDistantCarsSectorList(CPtrList &);
    static void PossiblyRemoveVehicle(CVehicle *pVehicle);
    static Int32 CountCarsOfType(Int32);
    static void UpdateCarOnRails(CVehicle *pVehicle);
    static float FindMaximumSpeedForThisCarInTraffic(CVehicle *pVehicle);
    static void ScanForPedDanger(CVehicle *pVehicle);
    static void SlowCarOnRailsDownForTrafficAndLights(CVehicle *pVehicle);
    static void SlowCarDownForPedsSectorList(CPtrList &list, CVehicle *pVehicle, float MinX, float MinY, float MaxX,
                                             float MaxY, float *pMaxSpeed, float OriginalMaxSpeed);
    static void SlowCarDownForCarsSectorList(CPtrList &list, CVehicle *pVehicle, float MinX, float MinY, float MaxX,
                                             float MaxY, float *pMaxSpeed, float OriginalMaxSpeed);
    static void SlowCarDownForOtherCar(CEntity *pEntity, CVehicle *pVehicle, float *pMaxSpeed, float OriginalMaxSpeed);
    static float TestCollisionBetween2MovingRects(CVehicle *pHis, CVehicle *pOurs, float HisSpeedX, float HisSpeedY,
                                                  CVector *pOurFront, CVector *pHisFront);
    static float TestCollisionBetween2MovingRects_OnlyFrontBumper(CVehicle *pHis, CVehicle *pOurs, float HisSpeedX,
                                                                  float HisSpeedY, CVector *pOurFront,
                                                                  CVector *pHisFront);
    static void SlowCarDownForObjectsSectorList(CPtrList &list, CVehicle *pVehicle, float MinX, float MinY, float MaxX,
                                                float MaxY, float *pMaxSpeed, float OriginalMaxSpeed);
    static void SlowCarDownForObject(CEntity *pEntity, CVehicle *pVehicle, float *pMaxSpeed, float OriginalMaxSpeed);
    static float FindAngleToWeaveThroughTraffic(CVehicle *pVehicle, CPhysical *pException, float Direction,
                                                float CarOrientation, float CheckDistMult);
    static void WeaveThroughCarsSectorList(CPtrList &list, CVehicle *pVehicle, CPhysical *pException, float MinX,
                                           float MinY, float MaxX, float MaxY, float *pLeftAngle, float *pRightAngle);
    static void WeaveForOtherCar(CEntity *pEntity, CVehicle *pVehicle, float *pLeftAngle, float *pRightAngle);
    static void WeaveThroughPedsSectorList(CPtrList &list, CVehicle *pVehicle, CPhysical *pException, float MinX,
                                           float MinY, float MaxX, float MaxY, float *pLeftAngle, float *pRightAngle);
    static void WeaveForPed(CEntity *pEntity, CVehicle *pVehicle, float *pLeftAngle, float *pRightAngle);
    static void WeaveThroughObjectsSectorList(CPtrList &list, CVehicle *pVehicle, float MinX, float MinY, float MaxX,
                                              float MaxY, float *pLeftAngle, float *pRightAngle);
    static void WeaveForObject(CEntity *pEntity, CVehicle *pVehicle, float *pLeftAngle, float *pRightAngle);
    static bool PickNextNodeAccordingStrategy(CVehicle *pVehicle);
    static bool IsThisAnAppropriateNode(CVehicle *pVehicle, CNodeAddress VeryOldNode, CNodeAddress OldNode,
                                        CNodeAddress CandidateNode, bool bGoingAgainstTraffic,
                                        bool bGoingDownOneWayStreet);
    static void PickNextNodeForPlayer(CVehicle *pVehicle);
    static void PickNextNodeRandomly(CVehicle *pVehicle);
    static bool ThisVehicleShouldTryNotToTurn(CVehicle *pVehicle);
    static UInt8 FindPathDirection(CNodeAddress OldNode, CNodeAddress CurrentNode, CNodeAddress NewNode,
                                   bool *pSharpTurn);
    static bool PickNextNodeToChaseCar(CVehicle *pVehicle, float CarX, float CarY, float CarZ, CVehicle *pCarWeChase);
    static bool PickNextNodeToFollowPath(CVehicle *pVehicle);
    static void Init();
    static void ReInit();
    static void SwitchBetweenPhysicsAndGhost(CVehicle *pVehicle);
    static float FindGhostRoadHeight(CVehicle *pVehicle);
    static void DragCarToPoint(CVehicle *pVehicle, CVector *pCoors);
    static float FindSpeedMultiplier(float Angle, float MaxAngle, float MinAngle, float MinSpeed);
    static void JoinCarWithRoadAccordingToMission(CVehicle *pVehicle);
    static void SteerAICarWithPhysics(CVehicle *pVehicle);
    static void SteerAICarWithPhysics_OnlyMission(CVehicle *pVehicle, float *pSteerAngle, float *pGasPedal,
                                                  float *pBrakePedal, bool *pHandBrake);
    static float FindMaxSteerAngle(CVehicle *pVehicle);
    static bool StopCarIfNodesAreInvalid(CVehicle *pVehicle);
    static void SteerAICarWithPhysicsFollowPath(CVehicle *pVehicle, float *pSteerAngle, float *pGasPedal,
                                                float *pBrakePedal, bool *pHandBrake);
    static void SteerPlayerWhilstCruising(CVehicle *pVehicle, float *pSteerAngle, float *pGasPedal, float *pBrakePedal,
                                          bool *pHandBrake);
    static void SteerAICarWithPhysicsFollowPath_Racing(CVehicle *pVehicle, float *pSteerAngle, float *pGasPedal,
                                                       float *pBrakePedal, bool *pHandBrake);
    static bool DealWithBend_Racing(CVehicle *pVehicle, CLinkAddress Link1, CLinkAddress Link2, CLinkAddress Link3,
                                    CLinkAddress Link4, Int8 InvertDirLink1, Int8 InvertDirLink2, Int8 InvertDirLink3,
                                    Int8 InvertDirLink4, float Speed, float *pTargetOrientation,
                                    float *pSpeedMultiplierBend, float *pBendAngle, float *pDistToBend,
                                    CVector *pInPoint);
    static float FindPercDependingOnDistToLink(CVehicle *pVehicle, CLinkAddress Link);
    static void FindIntersection2Lines(float Center1X, float Center1Y, float Dir1X, float Dir1Y, float Center2X,
                                       float Center2Y, float Dir2X, float Dir2Y, float *pResultX, float *pResultY);
    static void ClipTargetOrientationToLink(CVehicle *pVehicle, CLinkAddress Link, Int8 InvertDirLink,
                                            float *pTargetOrientation, float LinkCoorsX, float LinkCoorsY);
    static void SteerAICarWithPhysicsFollowPreRecordedPath(CVehicle *pVehicle, float *pSteerAngle, float *pGasPedal,
                                                           float *pBrakePedal, bool *pHandBrake);
    static void SteerAICarWithPhysicsHeadingForTarget(CVehicle *pVehicle, CPhysical *pException, float TargetX,
                                                      float TargetY, float *pSteerAngle, float *pGasPedal,
                                                      float *pBrakePedal, bool *pHandBrake);
    static void SteerAICarWithPhysicsTryingToBlockTarget(CVehicle *pVehicle, CEntity *pTargetEntity, float TargetX,
                                                         float TargetY, float TargetVelX, float TargetVelY,
                                                         float *pSteerAngle, float *pGasPedal, float *pBrakePedal,
                                                         bool *pHandBrake);
    static void SteerAICarWithPhysicsTryingToBlockTarget_Stop(CVehicle *pVehicle, float TargetX, float TargetY,
                                                              float TargetVelX, float TargetVelY, float *pSteerAngle,
                                                              float *pGasPedal, float *pBrakePedal, bool *pHandBrake);
    static void SteerAICarBlockingPlayerForwardAndBack(CVehicle *pCar, float *pSteerAngle, float *pGas, float *pBrake,
                                                       bool *pHandBrake);
    static void SteerAICarTowardsPointInEscort(CVehicle *pCar, CVehicle *pTargetCar, float OffsetX, float OffsetY,
                                               float *pSteerAngle, float *pGasPedal, float *pBrakePedal,
                                               bool *pHandBrake);
    static void SteerAICarTowardsPointInEscort_HoldOffPlayer(CVehicle *, CVehicle *, float, bool, float *, float *,
                                                             float *, bool *);
    static void SteerAICarParkParallel(CVehicle *pCar, float *pSteerAngle, float *pGasPedal, float *pBrakePedal,
                                       bool *pHandBrake);
    static void SteerAICarParkPerpendicular(CVehicle *pCar, float *pSteerAngle, float *pGasPedal, float *pBrakePedal,
                                            bool *pHandBrake);
    static void SteerAIBoatWithPhysicsHeadingForTarget(CVehicle *pBoat, float TargetX, float TargetY,
                                                       float *pSteerAngle, float *pGas, float *pBrake);
    static void SteerAIBoatWithPhysicsAttackingPlayer(CVehicle *pVehicle, float *pSteerAngle, float *pGas,
                                                      float *pBrake, bool *pHandBrake);
    static void SteerAIBoatWithPhysicsCirclingPlayer(CVehicle *pVehicle, float *pSteerAngle, float *pGas, float *pBrake,
                                                     bool *pHandBrake);
    static void FlyAIPlaneInCertainDirection(CPlane *pPlane);
    static void TriggerDogFightMoves(CVehicle *pPlane, CVehicle *pTargetPlane);
    static void TestWhetherToFirePlaneGuns(CVehicle *pPlane, CEntity *pTargetEntity);
    static void PossiblyFireHSMissile(CVehicle *pPlane, CEntity *pTargetEntity);
    static void SteerAIPlaneTowardsTargetCoors(CAutomobile *pVeh);
    static void GetAIPlaneToAttackPlayer(CAutomobile *pVeh);
    static void GetAIPlaneToDoDogFightAgainstPlayer(CAutomobile *pVeh);
    static void GetAIPlaneToDoDogFight(CAutomobile *pVeh);
    static void GetAIPlaneToFlyInDirection(CAutomobile *pVeh);
    static void SteerAIPlaneToFollowEntity(CAutomobile *pVeh);
    static void SteerAIPlaneToCrashAndBurn(CAutomobile *pVeh);
    static void SteerAIHeliToCrashAndBurn(CAutomobile *pVeh);
    static void FlyAIHeliInCertainDirection(CHeli *pHeli, float Orientation, float Distance, bool bSlowDownAtTarget);
    static void FlyAIHeliToTarget_FixedOrientation(CHeli *pHeli, float Orientation, CVector Target,
                                                   bool bSlowDownAtTarget);
    static void SteerAIHeliTowardsTargetCoors(CAutomobile *pVeh);
    static void GetAIHeliToAttackPlayer(CAutomobile *pVeh);
    static void GetAIHeliToFlyInDirection(CAutomobile *pVeh);
    static void SteerAIHeliToFollowEntity(CAutomobile *pVeh);
    static void SteerAIHeliAsPoliceHeli(CAutomobile *pVeh);
    static void SteerAIHeliFlyingAwayFromPlayer(CAutomobile *pVeh);
    static void SteerAIHeliToLand(CAutomobile *pVeh);
    static void SteerAIHeliToKeepEntityInView(CAutomobile *pVeh);
    static void FireHeliRocketsAtTarget(CAutomobile *pVeh, CEntity *pTarget);
    static void RegisterVehicleOfInterest(CVehicle *pVeh);
    static UInt8 IsThisVehicleInteresting(CVehicle *pVeh);
    static void RemoveFromInterestingVehicleList(CVehicle *pVeh);
    static void ClearInterestingVehicleList();
    static void PruneVehiclesOfInterest();
    static UInt8 IsThisVehicleOnRadar(CVehicle *pVeh, int32 *pColourCode);
    static void SwitchVehicleToRealPhysics(CVehicle *pVeh);
    static void JoinCarWithRoadSystem(CVehicle *pVehicle);
    static UInt8 JoinCarWithRoadSystemGotoCoors(CVehicle *pVehicle, const CVector &TargetCoors, bool bUseClosestLane,
                                                bool bBoat);
    static void FindLinksToGoWithTheseNodes(CVehicle *pVehicle);
    static int32 ChooseCarModelToLoad(int32 CarGroup);
    static int32 ChooseBoatModel();
    static int32 ChoosePoliceCarModel(Bool bNoBikes);
    static int32 ChooseGangCarModel(int32 gang);
    static int32 ChooseBoatGroup();
    static void GenerateEmergencyServicesCar();
    static CAutomobile *GenerateOneEmergencyServicesCar(UInt32 ModelIndex, CVector TargetCoors);
    static bool ScriptGenerateOneEmergencyServicesCar(UInt32 ModelIndex, CVector TargetCoors);
    static void UpdateCarCount(CVehicle *pVeh, UInt8 AddOrSub);
    static bool ThisRoadObjectCouldMove(UInt32 ModelIndex);
    static bool MapCouldMoveInThisArea(float TestX, float TestY);
    static bool BoatWithTallMast(UInt32 MI);
    static CVehicle *GetNewVehicleDependingOnCarModel(Int32 CarModel, UInt8 CreatedBy);
    static void InitSequence(Int32 NumElements);
    static Int32 FindSequenceElement(Int32 Element);
    static bool GenerateCarCreationCoors2(CVector Center, float DirectionX, float DirectionY, float RequiredDotProduct,
                                          bool bRequiredInside, float CreationDistOnScreen, float CreationDistOffScreen,
                                          CVector *pResult, CNodeAddress *pFromNode, CNodeAddress *pToNode,
                                          float *pFraction, bool bIgnoreSwitchedOff, bool bNoWater);
    static void ReconsiderRoute(CVehicle *pVeh);
    static void FindNodesThisCarIsNearestTo(CVehicle *pVeh, CNodeAddress &BestOldNode, CNodeAddress &BestNewNode);
    static bool IsAnyoneParking();
    static bool CreatePoliceChase(CVehicle *pLeader, Int32 CarRating, CNodeAddress FromNode);
    static bool CreateConvoy(CVehicle *pLeader, Int32 CarRating);
    static bool IsPoliceVehicleInPursuit(Int32 Range);
    static float FindSpeedMultiplierWithSpeedFromNodes(Int8 SpeedFromNodes);
};
