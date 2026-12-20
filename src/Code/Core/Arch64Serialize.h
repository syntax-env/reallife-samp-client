// Partial: declarations are added as decompiled units need them.
#pragma once

#include "Endianness.h"
#include "dma.h"
#include "../Maths/Vector.h"
#include "../Maths/matrix.h"
#include "../Control/pathfind.h"

typedef struct
{
    UInt32 nColour;
    int32 PoolIndex;
    CVector position;
    UInt16 ReferenceIndex;
    float fBlipMarkerScale;
    int16 nBlipScale;
    fakePtr pEntryExit;
    Int8 nBlipSprite;
    UInt8 bBright : 1;
    UInt8 bTrackingBlip : 1;
    UInt8 bShortRange : 1;
    UInt8 bFriendly : 1;
    UInt8 bBlipRemain : 1;
    UInt8 bBlipFade : 1;
    UInt8 nCoordBlipAppearance : 2;
    UInt8 nBlipDisplayFlag : 2;
    UInt8 BlipType : 4;
} sRadarTraceSerialize;

// CPickup as saved (arm64 DWARF, Arch64Serialize.h:1080): the object pointer stored as a plain 32-bit value
class CPickupSerialize
{
public:
    float CurrentValue;
    fakePtr pObject;
    Int32 MonetaryValue;
    UInt32 RegenerationTime;
    Int16 CoorsX, CoorsY, CoorsZ;
    UInt16 MoneyPerDay;
    UInt16 MI;
    UInt16 ReferenceIndex;
    UInt8 Type;
    UInt8 State : 1;
    UInt8 bNoAmmo : 1;
    UInt8 bHelpMessageDisplayed : 1;
    UInt8 bIsPickupNearby : 1;
    UInt8 TextIndex : 3;
};

// CRunningScript as saved (arm64 DWARF, Arch64Serialize.h:1356): the pointers stored as plain 32-bit values
class CRunningScriptSerialize
{
public:
    fakePtr pNext, pPrevious;
    Char ScriptName[8];
    fakePtr BaseAddressOfThisScript;
    fakePtr PCPointer;
    fakePtr PCStack[8];
    UInt16 StackDepth;
    Int32 Locals[42];
    Bool8 bActive;
    Bool8 CmpFlag;
    Bool8 IsThisAMissionScript;
    Bool8 bIsThisAStreamedScript;
    Bool8 bIsThisAMiniGameScript;
    Int8 ScriptBrainType;
    UInt32 ActivateTime;
    UInt16 AndOrState;
    Bool8 NotForLatestExpression;
    Bool8 DeatharrestCheckEnabled;
    Bool8 DoneDeatharrest;
    Int32 EndOfScriptedCutscenePC;
    Bool8 ThisMustBeTheOnlyMissionRunning;
};

// CIPLFileBinaryHeader as stored in a binary IPL file (arm64 DWARF, Arch64Serialize.h:1326): the offsets stored as
// plain 32-bit values
struct CIPLFileBinaryHeaderSerialize
{
    int16 iNumObjectInstance;
    int16 iNumMultiBuilding;
    int16 iNumZone;
    int16 iNumCullZone;
    int16 iNumOcclusionVolume;
    int16 iNumEntryExit;
    int16 iNumGarage;
    int16 iNumPickup;
    int16 iNumCarGenerator;
    int16 iNumStuntJump;
    int16 iNumTimeCyclesMod;
    int16 iNumPath;

    fakePtr pObjectInstances;
    fakePtr pMultiBuildings;
    fakePtr pZones;
    fakePtr pCullZones;
    fakePtr pOcclusionVolumes;
    fakePtr pEntryExits;
    fakePtr pGarages;
    fakePtr pPickups;
    fakePtr pCarGenerators;
    fakePtr pStuntJumps;
    fakePtr pTimeCyclesMods;
    fakePtr pPaths;
};

// CPathNode as stored in a nodes*.dat file (arm64 DWARF, Arch64Serialize.h:1291): the list pointers stored as plain
// 32-bit values
struct CPathNodeSerialize
{
    fakePtr pNext, pPrevious;
    Int16 CoorsX, CoorsY, CoorsZ;
    Int16 DistanceToTarget;
    Int16 IndexAdjacentNodes;
    CNodeAddress Address;
    UInt8 Width;
    UInt8 Group;
    UInt8 NumberAdjNodes : 4;
    UInt8 OnDeadEnd : 1;
    UInt8 SwitchedOff : 1;
    UInt8 RoadBlock : 1;
    UInt8 WaterNode : 1;
    UInt8 SwitchedOffOriginal : 1;
    UInt8 AlreadyFound : 1;
    UInt8 DontWanderHere : 1;
    UInt8 InteriorNode : 1;
    UInt8 Speed : 2;
    UInt8 Dummy : 2;
    UInt8 Density : 4;
    UInt8 SpecialFunction : 4;
};

// BreakInfo_t as stored in a breakable geometry's plugin data (arm64 DWARF, Arch64Serialize.h:1287): the array
// pointers stored as plain 32-bit values
typedef struct
{
    uint32 version;
    uint16 numVerts;
    fakePtr verts;
    fakePtr texCoords;
    fakePtr preLitCols;
    uint16 numTris;
    fakePtr vtxIndices;
    fakePtr groupId;
    uint16 numGroups;
    fakePtr pTexture;
    fakePtr texNames;
    fakePtr texMaskNames;
    fakePtr matCols;
} BreakInfo_tSerialize;
