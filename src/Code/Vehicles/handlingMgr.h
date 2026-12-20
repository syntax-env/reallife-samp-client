#pragma once

#include "../Core/Endianness.h"
#include "../Core/dma.h"
#include "../Maths/Vector.h"
#include "Transmission.h"

// handlingMgr.h:27-44 in the DWARF (Automobile.cpp and handlingMgr.cpp use them)
static const uint8 MAX_KEYWORD_LENGTH = 14;  // a handling.cfg vehicle name's size (VehicleNames' rows)
static const float GAME_ACCELERATION_CONST = 0.0004f;  // handling.cfg's accelerations to game units
static const float G_fGravity = 0.0039999997f;
static const float GAME_VELOCITY_CONST = 0.00555556f;
static const float GAME_AIR_RESISTANCE_MASS = 1000.0f;
static const uint8 nNumWheels = 4;

typedef enum
{
    VT_LANDSTAL,
    VT_BRAVURA,
    VT_BUFFALO,
    VT_LINERUN,
    VT_PEREN,
    VT_SENTINEL,
    VT_DUMPER,
    VT_FIRETRUK,
    VT_TRASH,
    VT_STRETCH,
    VT_MANANA,
    VT_INFERNUS,
    VT_VOODOO,
    VT_PONY,
    VT_MULE,
    VT_CHEETAH,
    VT_AMBULAN,
    VT_MOONBEAM,
    VT_ESPERANT,
    VT_TAXI,
    VT_WASHINGTON,
    VT_BOBCAT,
    VT_MRWHOOP,
    VT_BFINJECT,
    VT_PREMIER,
    VT_ENFORCER,
    VT_SECURICA,
    VT_BANSHEE,
    VT_BUS,
    VT_RHINO,
    VT_BARRACKS,
    VT_HOTKNIFE,
    VT_ARTICT1,
    VT_PREVION,
    VT_COACH,
    VT_CABBIE,
    VT_STALLION,
    VT_RUMPO,
    VT_RCBANDIT,
    VT_ROMERO,
    VT_PACKER,
    VT_MONSTER,
    VT_ADMIRAL,
    VT_TRAM,
    VT_AIRTRAIN,
    VT_ARTICT2,
    VT_TURISMO,
    VT_FLATBED,
    VT_YANKEE,
    VT_GOLFCART,
    VT_SOLAIR,
    VT_TOPFUN,
    VT_GLENDALE,
    VT_OCEANIC,
    VT_PATRIOT,
    VT_HERMES,
    VT_SABRE,
    VT_ZR350,
    VT_WALTON,
    VT_REGINA,
    VT_COMET,
    VT_BURRITO,
    VT_CAMPER,
    VT_BAGGAGE,
    VT_DOZER,
    VT_RANCHER,
    VT_FBIRANCHER,
    VT_VIRGO,
    VT_GREENWOOD,
    VT_HOTRING,
    VT_SANDKING,
    VT_BLISTAC,
    VT_BOXVILLE,
    VT_BENSON,
    VT_MESA,
    VT_BLOODRA,
    VT_BLOODRB,
    VT_SUPERGT,
    VT_ELEGANT,
    VT_JOURNEY,
    VT_PETROL,
    VT_RDTRAIN,
    VT_NEBULA,
    VT_MAJESTIC,
    VT_BUCCANEE,
    VT_CEMENT,
    VT_TOWTRUCK,
    VT_FORTUNE,
    VT_CADRONA,
    VT_FBITRUCK,
    VT_WILLARD,
    VT_FORKLIFT,
    VT_TRACTOR,
    VT_COMBINE,
    VT_FELTZER,
    VT_REMINGTON,
    VT_SLAMVAN,
    VT_BLADE,
    VT_FREIGHT,
    VT_STREAK,
    VT_VINCENT,
    VT_BULLET,
    VT_CLOVER,
    VT_SADLER,
    VT_RANGER,
    VT_HUSTLER,
    VT_INTRUDER,
    VT_PRIMO,
    VT_TAMPA,
    VT_SUNRISE,
    VT_MERIT,
    VT_UTILITY,
    VT_YOSEMITE,
    VT_WINDSOR,
    VT_MONSTER_A,
    VT_MONSTER_B,
    VT_URANUS,
    VT_JESTER,
    VT_SULTAN,
    VT_STRATUM,
    VT_ELEGY,
    VT_TIGER,
    VT_FLASH,
    VT_TAHOMA,
    VT_SAVANNA,
    VT_BANDITO,
    VT_FREIFLAT,
    VT_STREAKC,
    VT_KART,
    VT_MOWER,
    VT_DUNE,
    VT_SWEEPER,
    VT_BROADWAY,
    VT_TORNADO,
    VT_DFT30,
    VT_HUNTLEY,
    VT_STAFFORD,
    VT_NEWSVAN,
    VT_TUG,
    VT_PETROTR,
    VT_EMPEROR,
    VT_FLOAT,
    VT_EUROS,
    VT_HOTDOG,
    VT_CLUB,
    VT_ARTICT3,
    VT_RCCAM,
    VT_POLICE_SF,
    VT_POLICE_LS,
    VT_POLICE_VG,
    VT_POLRANGER,
    VT_PICADOR,
    VT_SWATVAN,
    VT_ALPHA,
    VT_PHEONIX,
    VT_BAGBOXA,
    VT_BAGBOXB,
    VT_TUGSTAIR,
    VT_BOXBURG,
    VT_FARMTR1,
    VT_UTILTR1,
    VT_ROLLER,
    VT_BIKE,
    VT_MOPED,
    VT_DIRTBIKE,
    VT_FCR900,
    VT_NRG500,
    VT_HPV1000,
    VT_BF400,
    VT_WAYFARER,
    VT_QUADBIKE,
    VT_BMX,
    VT_CHOPPERBIKE,
    VT_MTB,
    VT_FREEWAY,
    VT_PREDATOR,
    VT_SPEEDER,
    VT_REEFER,
    VT_RIO,
    VT_SQUALO,
    VT_TROPIC,
    VT_COASTGUARD,
    VT_DINGHY,
    VT_MARQUIS,
    VT_CUPBOAT,
    VT_LAUNCH,
    VT_SEAPLANE,
    VT_VORTEX,
    VT_RUSTLER,
    VT_BEAGLE,
    VT_CROPDUST,
    VT_STUNT,
    VT_SHAMAL,
    VT_HYDRA,
    VT_NEVADA,
    VT_AT400,
    VT_ANDROM,
    VT_DODO,
    VT_SPARROW,
    VT_SEASPARROW,
    VT_MAVERICK,
    VT_COASTMAV,
    VT_POLICEMAV,
    VT_HUNTER,
    VT_LEVIATHN,
    VT_CARGOBOB,
    VT_RAINDANC,
    VT_RCBARON,
    VT_RCGOBLIN,
    VT_RCRAIDER,
    VT_MAX,
} tVehicleType;

typedef enum
{
    WS_ROLLING,
    WS_SPINNING,
    WS_SKIDDING,
    WS_LOCKED,
} tWheelState;

// cHandlingDataMgr::m_aResistanceTable's indices (the DWARF's anonymous enum, handlingMgr.h:328)
enum
{
    RT_AIR,
    RT_WATER,
    RT_ROLLING,
    RT_MAX,
};

enum VehModelFlags
{
    MF_IS_VAN = 1,
    MF_IS_BUS,
    MF_IS_LOW = 4,
    MF_IS_BIG = 8,
    MF_REVERSE_BONNET = 16,
    MF_HANGING_BOOT = 32,
    MF_TAILGATE_BOOT = 64,
    MF_NOSWING_BOOT = 128,
    MF_NO_DOORS = 256,
    MF_TANDEM_SEATING = 512,
    MF_SIT_IN_BOAT = 1024,
    MF_CONVERTIBLE = 2048,
    MF_NO_EXHAUST = 4096,
    MF_DOUBLE_EXHAUST = 8192,
    MF_NO_1STPERSON_LOOKBEHIND = 16384,
    MF_FORCE_DOORS_CHECK = 32768,
    MF_AXLE_F_NOTILT = 65536,
    MF_AXLE_F_SOLID = 131072,
    MF_AXLE_F_MCPHERSON = 262144,
    MF_AXLE_F_REVERSETILT = 524288,
    MF_AXLE_R_NOTILT = 1048576,
    MF_AXLE_R_SOLID = 2097152,
    MF_AXLE_R_MCPHERSON = 4194304,
    MF_AXLE_R_REVERSETILT = 8388608,
    MF_IS_BIKE = 16777216,
    MF_IS_HELI = 33554432,
    MF_IS_PLANE = 67108864,
    MF_IS_BOAT = 134217728,
    MF_NO_PANEL_BOUNCING = 268435456,
    MF_DOUBLE_REAR_WHEELS = 536870912,
    MF_FORCE_GRND_CLEARANCE = 1073741824,
    MF_IS_HATCHBACK = -2147483648,
};

enum VehHandlingFlags
{
    HF_1GEAR_BOOST = 1,
    HF_2GEAR_BOOST,
    HF_NPC_ANTI_ROLL = 4,
    HF_NPC_NEUTRAL_HANDLING = 8,
    HF_NO_HANDBRAKE = 16,
    HF_STEER_REARWHEELS = 32,
    HF_HANDBRAKE_REARWHEELSTEER = 64,
    HF_ALT_STEERING_OPTION = 128,
    HF_WHEEL_F_NARROW_X2 = 256,
    HF_WHEEL_F_NARROW = 512,
    HF_WHEEL_F_WIDE = 1024,
    HF_WHEEL_F_WIDE_X2 = 2048,
    HF_WHEEL_R_NARROW_X2 = 4096,
    HF_WHEEL_R_NARROW = 8192,
    HF_WHEEL_R_WIDE = 16384,
    HF_WHEEL_R_WIDE_X2 = 32768,
    HF_HYDRAULICS_GEOMETRY = 65536,
    HF_HYDRAULICS_INSTALLED = 131072,
    HF_HYDRAULICS_NOT_AVAILABLE = 262144,
    HF_NOS_INSTALLED = 524288,
    HF_OFFROAD_ABILITIES = 1048576,
    HF_OFFROAD_ABILITIES_X2 = 2097152,
    HF_HALOGEN_LIGHTS = 4194304,
    HF_PROCESS_REARWHEEL_1ST = 8388608,
    HF_USE_TOPSPEED_LIMIT = 16777216,
    HF_LOW_RIDER = 33554432,
    HF_STREET_RACER = 67108864,
    HF_SWINGING_CHASSIS = 268435456,
    HF_LAST_AVAILABLE_FLAG = -2147483648,
};

typedef struct
{
    tVehicleType nVehicleID;
    float fMass;
    float fOneOverMass;
    float fTurnMass;
    float fDragCoeff;
    CVector CentreOfMass;
    uint8 nPercentSubmerged;
    float fBuoyancyConstant;
    float fTractionMultiplier;
    cTransmission Transmission;
    float fBrakeDeceleration;
    float fBrakeBias;
    bool bABS;
    float fSteeringLock;
    float fTractionLoss;
    float fTractionBias;
    float fSuspensionForce;
    float fSuspensionDamping;
    float fSuspensionHighSpdComDamp;
    float fSuspensionUpperLimit;
    float fSuspensionLowerLimit;
    float fSuspensionBias;
    float fSuspensionAntiDive;
    float fCollisionDamageMultiplier;
    uint32 mFlags;
    uint32 hFlags;
    float fSeatOffsetDist;
    uint32 nMonetaryValue;
    UInt8 HeadLightType;
    UInt8 RearLightType;
    UInt8 AnimGroup;
} tHandlingData;

typedef struct
{
    tVehicleType nVehicleID;
    float fLeanFwdCOMMult;
    float fLeanFwdForceMult;
    float fLeanBakCOMMult;
    float fLeanBakForceMult;
    float fMaxBankAngle;
    float fFullAnimAngle;
    float fDesLeanReturnFrac;
    float fSpeedSteerFrac;
    float fSlippySpeedSteerMult;
    float fNoRiderCOMz;
    float fWheelieBalancePoint;
    float fStoppieBalancePoint;
    float fWheelieSteerMult;
    float fRearBalanceMult;
    float fFrontBalanceMult;
} tBikeHandlingData;

typedef struct
{
    tVehicleType nVehicleID;
    float fThrust;
    float fThrustFallOff;
    float fYawMult;
    float fYawStabilise;
    float fSideSlipMult;
    float fRollMult;
    float fRollStabilise;
    float fPitchMult;
    float fPitchStabilise;
    float fFormLiftMult;
    float fAttackLiftMult;
    float fGearUpResMult;
    float fGearDownLiftMult;
    float fWindMult;
    float fMoveRes;
    CVector vecTurnRes;
    CVector vecSpeedRes;
} tFlyingHandlingData;

typedef struct
{
    tVehicleType nVehicleID;
    float fThrustOffsetY;
    float fThrustOffsetZ;
    float fThrustAppOffsetZ;
    float fAquaplaneForce;
    float fAquaplaneLimit;
    float fAquaplaneOffsetY;
    float fWaveAudioMult;
    float Look_L_R_CamHeight;
    CVector vecMoveResistance;
    CVector vecTurnResistance;
} tBoatHandlingData;

#define FIRST_BIKE_HANDLING 162  // the bikes' handling ids follow the cars' (from GetBikePointer's code)

class cHandlingDataMgr
{
public:
    float m_fCoefficientOfRestitution;
    float m_fWheelFriction;
    float m_aResistanceTable[RT_MAX];
    tHandlingData m_aHandlingData[210];
    tBikeHandlingData m_aBikeHandlingData[13];
    tFlyingHandlingData m_aFlyingHandlingData[24];
    tBoatHandlingData m_aBoatHandlingData[12];
private:
    int FindExactWord(char *szLine, char *szArray, int nWidth, int nMaxCount);
    void LoadHandlingData();
    void ConvertDataToWorldUnits(tHandlingData *pHand);
    void ConvertDataToGameUnits(tHandlingData *pHand);
public:
    cHandlingDataMgr();
    void Initialise();
    tHandlingData *GetPointer(uint8 vehicle) { return &m_aHandlingData[vehicle]; }
    tBikeHandlingData *GetBikePointer(uint8 bike) { return &m_aBikeHandlingData[bike - FIRST_BIKE_HANDLING]; }
    void ConvertBikeDataToWorldUnits(tBikeHandlingData *pBikeHand);
    void ConvertBikeDataToGameUnits(tBikeHandlingData *pBikeHand);
    tFlyingHandlingData *GetFlyingPointer(uint8 plane);
    tBoatHandlingData *GetBoatPointer(uint8 boat);
    bool IsFrontWheelDrive(uint8 vehicle) { return GetPointer(vehicle)->Transmission.m_nDriveType != 'R'; }
    bool IsRearWheelDrive(uint8 vehicle) { return GetPointer(vehicle)->Transmission.m_nDriveType != 'F'; }
    int32 GetHandlingId(const char *pName);
};

// defined in handlingMgr.cpp
extern "C" cHandlingDataMgr mod_HandlingManager;
