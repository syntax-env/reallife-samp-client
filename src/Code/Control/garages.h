#pragma once

#include "../Audio/AEDoorAudioEntity.h"
#include "../Core/Endianness.h"
#include "../Core/dma.h"

class CAutomobile;
class CEntity;
class CGarage;
class CObject;
class CPed;
class CPtrList;
class CStoredCar;
class CVector;
class CVehicle;

// CStoredCar::Bits: the stored car's proofs and upgrades. Names ours, not the original's (unconfirmed): the DWARF has
// no enum for them, so the original wrote numbers or #defines
#define STOREDCAR_BULLETPROOF 1
#define STOREDCAR_FIREPROOF 2
#define STOREDCAR_EXPLOSIONPROOF 4
#define STOREDCAR_COLLISIONPROOF 8
#define STOREDCAR_MELEEPROOF 16
#define STOREDCAR_UPGRADED_STEREO 32
#define STOREDCAR_HYDRAULICS 64
#define STOREDCAR_NOS 128

// names ours, not the original's (unconfirmed)
#define MAX_NUM_GARAGES 50  // aGarages' size
#define NUM_SAFE_HOUSES 20  // aCarsInSafeHouse's rows
#define MAX_CARS_IN_SAFE_HOUSE 4  // and the cars each keeps
#define NUM_STORED_CAR_MODS 15  // CStoredCar::CarMods' size

class CStoredCar
{
public:
    float CoorX;
    float CoorY;
    float CoorZ;
    UInt32 FlagsLocal;
    UInt16 Bits;
    UInt16 ModelIndex;
    int16 CarMods[NUM_STORED_CAR_MODS];
    UInt8 Colour1;
    UInt8 Colour2;
    UInt8 Colour3;
    UInt8 Colour4;
    UInt8 RadioStation;
    Int8 Comp1;
    Int8 Comp2;
    Int8 BombOnBoard;
    int8 PaintJob;
    int8 m_nNitroBoosts;
    Int8 iFrontX;
    Int8 iFrontY;
    Int8 iFrontZ;
    void StoreCar(CVehicle *pCar);
    CVehicle *RestoreCar();
};

struct CGarageFlags
{
    UInt8 bClosingEmpty : 1;
    UInt8 bDeActivated : 1;
    UInt8 bResprayHappened : 1;
    UInt8 bRotatyDoor : 1;
    UInt8 bInvertRotation : 1;
    UInt8 bLeaveCameraAlone : 1;
    UInt8 bShouldDoorsHaveCollision : 1;
    UInt8 bFreeResprays : 1;
};

// Packed to 4 bytes: the arm64 DWARF has m_DoorAudioEntity at 84 and a 244-byte CGarage (no change on armv7)
#pragma pack(push, 4)
class CGarage
{
public:
    enum
    {
        GARAGE_NONE,
        GARAGE_MISSION,
        GARAGE_BOMBSHOP1,
        GARAGE_BOMBSHOP2,
        GARAGE_BOMBSHOP3,
        GARAGE_RESPRAY,
        GARAGE_COLLECTORSITEMS,
        GARAGE_COLLECTSPECIFICCARS,
        GARAGE_COLLECTCARS_1,
        GARAGE_COLLECTCARS_2,
        GARAGE_COLLECTCARS_3,
        GARAGE_FORCARTOCOMEOUTOF,
        GARAGE_60SECONDS,
        GARAGE_CRUSHER,
        GARAGE_MISSION_KEEPCAR,
        GARAGE_FOR_SCRIPT_TO_OPEN,
        GARAGE_HIDEOUT_ONE,
        GARAGE_HIDEOUT_TWO,
        GARAGE_HIDEOUT_THREE,
        GARAGE_FOR_SCRIPT_TO_OPEN_AND_CLOSE,
        GARAGE_KEEPS_OPENING_FOR_SPECIFIC_CAR,
        GARAGE_MISSION_KEEPCAR_REMAINCLOSED,
        GARAGE_COLLECTCARS_4,
        GARAGE_FOR_SCRIPT_TO_OPEN_CLOSE_FOR_SPECIFIED_CAR,
        GARAGE_HIDEOUT_FOUR,
        GARAGE_HIDEOUT_FIVE,
        GARAGE_HIDEOUT_SIX,
        GARAGE_HIDEOUT_SEVEN,
        GARAGE_HIDEOUT_EIGHT,
        GARAGE_HIDEOUT_NINE,
        GARAGE_HIDEOUT_TEN,
        GARAGE_HIDEOUT_ELEVEN,
        GARAGE_HIDEOUT_TWELVE,
        GARAGE_POLICE_IMPOUND_LA,
        GARAGE_POLICE_IMPOUND_SF,
        GARAGE_POLICE_IMPOUND_LV,
        GARAGE_OPEN_FOR_LOW_RIDERS,
        GARAGE_OPEN_FOR_STREET_RACERS,
        GARAGE_OPEN_FOR_NORMAL_CARS,
        GARAGE_HIDEOUT_THIRTEEN,
        GARAGE_HIDEOUT_FOURTEEN,
        GARAGE_HIDEOUT_FIFTEEN,
        GARAGE_HIDEOUT_SIXTEEN,
        GARAGE_CLOSE_WHEN_EMPTY,
        GARAGE_HIDEOUT_SEVENTEEN,
        GARAGE_HIDEOUT_EIGHTEEN
    };

    enum
    {
        GSTATE_CLOSED,
        GSTATE_OPEN,
        GSTATE_CLOSING,
        GSTATE_OPENING,
        GSTATE_OPENEDWAITINGTOBEREACTIVATED,
        GSTATE_MISSIONCOMPLETED,
        GSTATE_CRUSHING
    };

    float BaseX, BaseY, BaseZ;
    float Delta1X, Delta1Y;
    float Delta2X, Delta2Y;
    float CeilingZ;

    float Delta1Length, Delta2Length;

    float MinX, MaxX, MinY, MaxY;

    float Openness;

    UInt32 TimeOfNextEvent;

    CAutomobile *pCarToCollect;

    char Name[8];

    UInt8 Type;
    UInt8 State;
    CGarageFlags Flags;

    UInt8 OriginalType;

    CAEDoorAudioEntity m_DoorAudioEntity;

    void Update(Int32 MyIndex);
    bool RightModTypeForThisGarage(CVehicle *pVeh);
    void InitDoorsAtStart();
    bool SlideDoorOpen();
    bool SlideDoorClosed();
    bool IsStaticPlayerCarEntirelyInside();
    bool IsEntityEntirelyInside3D(CEntity *pEntity, float Margin);
    bool IsEntityEntirelyOutside(CEntity *pEntity, float Margin);
    bool IsGarageEmpty();
    bool IsPlayerOutsideGarage(float Margin);
    bool IsPlayerEntirelyInsideGarage();
    bool IsEntityTouching3D(CEntity *pEntity);
    bool EntityHasASphereWayOutsideGarage(CEntity *pEntity, float Margin);
    bool IsAnyOtherCarTouchingGarage(CVehicle *pException);
    void ThrowCarsNearDoorOutOfGarage(CVehicle *pException);
    bool IsAnyOtherPedTouchingGarage(CPed *pException);
    bool IsAnyCarBlockingDoor();
    Int32 CountCarsWithCenterPointWithinGarage(CEntity *pException);
    void RemoveCarsBlockingDoorNotInside();
    bool IsNonPlayerCarTouchingGarage();
    static void BuildRotatedDoorMatrix(CEntity *pDoor, float RotationAmount);
    void UpdateCrusherAngle();
    void UpdateCrusherShake(float, float);
    Int32 FindMaxNumStoredCarsForGarage();
    void OpenThisGarage();
    void CloseThisGarage();
    float CalcDistToGarageRectangleSquared(float X, float Y);
    void FindDoorsEntities();
    void FindDoorsEntitiesSectorList(CPtrList &, bool);
    void StoreAndRemoveCarsForThisHideOut(CStoredCar *aStoredCars, Int32 MaxNumStored);
    void StoreAndRemoveCarsForThisImpoundingGarage(CStoredCar *aStoredCars, Int32 MaxNumStored);
    bool RestoreCarsForThisHideOut(CStoredCar *aStoredCars);
    bool RestoreCarsForThisImpoundingGarage(CStoredCar *aStoredCars);
    void NeatlyLineUpStoredCars(CStoredCar *aStoredCars);
    void TidyUpGarage();
    void TidyUpGarageClose();
    void PlayerArrestedOrDied();
    void CenterCarInGarage(CVehicle *pVehicle);
    bool IsPointInsideGarage(CVector Point);
    bool IsPointInsideGarage(CVector Point, float Margin);
    void FindDoorsWithGarage(CObject **ppDoor1, CObject **ppDoor2);

    void SetState(UInt8 NewState) { State = NewState; }

    UInt8 GetState() { return State; }
};
#pragma pack(pop)

class CGarages
{
public:
    static CGarage aGarages[MAX_NUM_GARAGES];
    static UInt32 NumGarages;
    static UInt32 MessageStartTime;
    static UInt32 MessageEndTime;
    static char MessageIDString[8];
    static Int32 MessageNumberInString;
    static Int32 MessageNumberInString2;
    static bool PlayerInGarage;
    static bool BombsAreFree;
    static bool RespraysAreFree;
    static bool NoResprays;
    static Int32 CarsCollected;
    static Int32 BankVansCollected;
    static Int32 PoliceCarsCollected;
    static UInt32 CarTypesCollected[4];
    static Int32 CrushedCarId;
    static bool bCamShouldBeOutside;
    static UInt32 LastTimeHelpMessage;
    static Int32 LastGaragePlayerWasIn;
    static bool bDebugDisplayGarages;
    static CStoredCar aCarsInSafeHouse[NUM_SAFE_HOUSES][MAX_CARS_IN_SAFE_HOUSE];

    static void Init();
    static void Shutdown();
    static void Init_AfterRestart();
    static void Update();
    static Int16 AddOne(float BaseX, float BaseY, float BaseZ, float Point1X, float Point1Y, float Point2X,
                        float Point2Y, float CeilingZ, UInt8 Type, UInt32 ModelIndexToBeCollected, char *pName,
                        UInt32 FlagsFromMax);
    static Int16 FindGarageIndex(char *pName);
    static void ChangeGarageType(Int16 NumGarage, UInt8 NewType, UInt32 ModelIndexToBeCollected);
    static void PrintMessages();
    static bool IsCarSprayable(CVehicle *pCar);
    static void TriggerMessage(char *pMessageID, Int16 NumberInString, UInt16 Duration, Int16 NumberInString2);
    static void SetTargetCarForMissionGarage(Int16 NumGarage, CAutomobile *pCar);
    static bool HasCarBeenDroppedOffYet(Int16 NumGarage);
    static void DeActivateGarage(Int16 NumGarage);
    static void ActivateGarage(Int16 NumGarage);
    static Int32 QueryCarsCollected(Int16);
    static bool HasImportExportGarageCollectedThisCar(Int16, Int32);
    static bool IsGarageOpen(Int16 NumGarage);
    static bool IsGarageClosed(Int16 NumGarage);
    static bool HasThisCarBeenCollected(Int16, Int32);
    static bool HasResprayHappened(Int16 NumGarage);
    static bool IsThisCarWithinGarageArea(Int16 NumGarage, CEntity *pEntity);
    static bool HasCarBeenCrushed(Int32);
    static bool IsPointInAGarageCameraZone(CVector Coors);
    static bool CameraShouldBeOutside();
    static void GivePlayerDetonator();
    static float FindDoorHeightForMI(UInt32 MI);
    static void PlayerArrestedOrDied();
    static bool IsModelIndexADoor(Int32 MI);
    static void CloseHideOutGaragesBeforeSave();
    static Int32 CountCarsInHideoutGarage(UInt8 Type);
    static void StopCarFromBlowingUp(CAutomobile *pCar);
    static bool IsPointWithinHideOutGarage(CVector &Point);
    static bool IsPointWithinAnyGarage(CVector &Point);
    static Int32 FindSafeHouseIndexForGarageType(Int32 GarageType);
    static Int32 FindGarageForObject(CObject *pObject);
    static void StoreCarInNearestImpoundingGarage(CVehicle *pVeh);
    static bool Save();
    static bool Load();
    static void AllRespraysCloseOrOpen(bool bOpen);
};

class CSaveGarage
{
public:
    UInt8 Type;
    UInt8 State;
    CGarageFlags Flags;
    float BaseX;
    float BaseY;
    float BaseZ;
    float Delta1X;
    float Delta1Y;
    float Delta2X;
    float Delta2Y;
    float CeilingZ;
    float Delta1Length;
    float Delta2Length;
    float MinX;
    float MaxX;
    float MinY;
    float MaxY;
    float Openness;
    UInt32 TimeOfNextEvent;
    char Name[8];
    UInt8 OriginalType;
    void CopyGarageIntoSaveGarage(CGarage *pGarage);
    void CopyGarageOutOfSaveGarage(CGarage *pGarage);
};
