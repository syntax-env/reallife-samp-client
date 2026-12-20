#pragma once

#include <stddef.h>
#include "../Maths/Vector.h"
#include "../Core/dma.h"
#include "../../RWMBR/SDK/src/plcore/bastream.h"

class CCarPathLink;
class CLinkAddress;
class CMatrix;
class CNodeAddress;
class CNodeRoute;
class CPathInfoForObject;
class CPathNode;
class CTempNode;
class CTempPathNode;
class CVector;

// Types used here whose definition isn't in the DWARF: CPathInfoForObject, CTempNode, CTempPathNode

struct CNodesSwitchedOnOrOff
{
    float MinX;
    float MaxX;
    float MinY;
    float MaxY;
    float MinZ;
    float MaxZ;
    bool bOff;
    bool bCars;
};

// The path map's regions: 8 x 8 regions of 750 m over the 6000 m square map (from -3000, -3000), indexed X + Y * 8,
// then 8 slots for interiors' node lists (regions 64-71). Names ours, not the original's (unconfirmed): the DWARF
// has no names for them.
#define NUM_PATH_MAP_AREA_X 8
#define NUM_PATH_MAP_AREA_Y 8
#define NUM_PATH_MAP_AREAS (NUM_PATH_MAP_AREA_X * NUM_PATH_MAP_AREA_Y)
#define NUM_PATH_INTERIOR_AREAS 8
// A region's side, and the half-width of the square the regions cover (names ours, not the original's (unconfirmed))
#define PATH_MAP_AREA_SIZE 750.0f
#define PATH_MAP_HALF_WIDTH 3000.0f

// DoPathSearch's hash table of open nodes, by distance to the target modulo its size. Name ours, not the
// original's (unconfirmed).
#define PF_HASH_TABLE_SIZE 512

// A node's DistanceToTarget while no path search has reached it (the nodes the search reaches are reset to it after).
// Name ours, not the original's (unconfirmed).
#define PF_DISTANCE_UNREACHED 0x7ffe

// The areas SwitchRoadsOffInArea remembers, to switch the nodes of regions loaded later. Name ours, not the
// original's (unconfirmed).
#define MAX_NUM_NODE_SWITCHES 64

// A node given dynamic links (AddDynamicLinkBetween2Nodes) has its adjacent nodes moved to a block of spare slots
// past its region's list; each list has room for CPathFind::MAX_NUM_DYNAMIC_LINKS such blocks. Names ours, not the
// original's (unconfirmed).
#define PF_DYNAMIC_LINK_BLOCK_SIZE 12
#define PF_NUM_SPARE_ADJ_NODES (CPathFind::MAX_NUM_DYNAMIC_LINKS * PF_DYNAMIC_LINK_BLOCK_SIZE)

// The two node graphs a search can use (the GraphType parameters): each region keeps its car nodes first, then its ped
// nodes. Names ours, not the original's (unconfirmed): the DWARF has no names for them.
#define PFGRAPH_CARS 0
#define PFGRAPH_PEDS 1

#define EMPTY_NODE_REGION 0xffff
#define EMPTY_LINK_ADDRESS 0xffff

// names ours, not the original's (unconfirmed):
#define PF_UNLIMITED_DIST 999999.9f  // a search distance that limits nothing
#define PF_NO_PATH_DIST 100000.0f  // DoPathSearch's distance when there's no path
#define PF_NO_INTERIOR 0xffffffff  // a free InteriorID slot

class CNodeAddress
{
    UInt16 Region;
    UInt16 Index;
public:
    CNodeAddress() { SetEmpty(); }
    UInt32 GetRegion() const { return Region; }
    UInt32 GetIndex() const { return Index; }
    void Set(UInt32 ArgRegion, UInt32 ArgIndex)
    {
        Region = ArgRegion;
        Index = ArgIndex;
    }
    void SetEmpty() { Region = EMPTY_NODE_REGION; }
    bool IsEmpty() const { return Region == EMPTY_NODE_REGION; }
    bool IsInterior();
    bool operator==(const CNodeAddress &Other) const { return Region == Other.Region && Index == Other.Index; }
    bool operator!=(const CNodeAddress &Other) const { return Region != Other.Region || Index != Other.Index; }
    bool operator<(const CNodeAddress &Other) const
    {
        if (Region < Other.Region)
            return true;
        if (Region == Other.Region)
            return Index < Other.Index;
        return false;
    }
    bool operator<=(const CNodeAddress &) const;
    bool operator>(const CNodeAddress &) const;
    bool operator>=(const CNodeAddress &) const;
};

class CLinkAddress
{
    UInt16 Address;
public:
    CLinkAddress() { SetEmpty(); }
    UInt32 GetRegion() const { return Address >> 10; }
    UInt32 GetIndex() const { return Address & 0x3ff; }
    void Set(UInt32, UInt32);
    void SetEmpty() { Address = EMPTY_LINK_ADDRESS; }
    bool IsEmpty() const { return Address == EMPTY_LINK_ADDRESS; }
    bool operator==(const CLinkAddress &Other) { return Address == Other.Address; }
    bool operator!=(const CLinkAddress &Other) { return Address != Other.Address; }
};

class CPathNode
{
public:
    // SpecialFunction's values (the DWARF's anonymous enum, pathfind.h:310)
    enum
    {
        SPECIAL_NONE,
        SPECIAL_PARKING_PARALLEL,
        SPECIAL_PARKING_PERPENDICULAR,
        SPECIAL_VALET,
        SPECIAL_NIGHTCLUB,
        SPECIAL_DELIVERIES,
        SPECIAL_VALET_UNLOAD,
        SPECIAL_NIGHTCLUB_UNLOAD,
        SPECIAL_DRIVE_THROUGH,
        SPECIAL_DRIVE_THROUGH_WINDOW,
        SPECIAL_DELIVERIES_UNLOAD
    };

private:
    CPathNode *pNext;
    CPathNode *pPrevious;
public:
    Int16 CoorsX;
    Int16 CoorsY;
    Int16 CoorsZ;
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
    CPathNode();
    CPathNode *GetPrevious() { return pPrevious; }
    CPathNode *GetNext() { return pNext; }
    void SetPrevious(CPathNode *pPtr) { pPrevious = pPtr; }
    void SetNext(CPathNode *pPtr) { pNext = pPtr; }
    void SetCoors(float X, float Y, float Z)
    {
        CoorsX = X * 8.0f;
        CoorsY = Y * 8.0f;
        CoorsZ = Z * 8.0f;
    }
    void SetCoors(CVector);
    float GetCoorsX() { return CoorsX / 8.0f; }
    float GetCoorsY() { return CoorsY / 8.0f; }
    float GetCoorsZ() { return CoorsZ / 8.0f; }
    CVector GetCoors() { return CVector(CoorsX / 8.0f, CoorsY / 8.0f, CoorsZ / 8.0f); }
    void GetCoors(CVector &v) const { v = CVector(CoorsX / 8.0f, CoorsY / 8.0f, CoorsZ / 8.0f); }
};

// A link's direction byte (hundredths) as a float. A macro: libGTASA's rows put the whole `->DirXb * 0.01f` (a
// FindLinkPointer call in it included) on the expression's first column, and the distance from there to the next
// operator gives an 11-character name with the member as its argument, in carctrl.cpp, autopilot.cpp and
// trafficlights.cpp alike (#2577). Name ours, not the original's (unconfirmed); the PC repository uses the placeholder
// UNK_MACRO_422760.
#define DIRB_TO_FLT(d) ((d) * 0.01f)

class CCarPathLink
{
public:
    Int16 CoorsX;
    Int16 CoorsY;
    CNodeAddress Node1;
    Int8 DirXb;
    Int8 DirYb;
    UInt8 Width;
    UInt8 LanesTo : 3;
    UInt8 LanesFro : 3;
    UInt8 TrafficLightsNode1HasMoreNeighbours : 1;
    UInt8 Dummy1 : 1;
    UInt8 TrafficLightsCycle : 2;
    UInt8 BridgeLights : 1;
    float OneWayLaneOffset();
    void SetCoorsX(float);
    void SetCoorsY(float);
    float GetCoorsX() { return CoorsX / 8.0f; }
    float GetCoorsY() { return CoorsY / 8.0f; }
    CVector GetCoors() { return CVector(GetCoorsX(), GetCoorsY(), 0.0f); }
};

class CPathFind
{
public:
    // From the DWARF: anonymous enums in the original's CPathFind (pathfind.h lines 390, 394 and 421)
    enum
    {
        PF_MAXNUMNODES_INSEARCH = 5000,
    };
    // pAdjacentNodesFlags' bits
    enum
    {
        ANFLAG_CROSSESROAD = 1,
        ANFLAG_TRAFFICLIGHT,
    };
    UInt8 ColourGroups[2];
    CPathNode *apHashTable[PF_HASH_TABLE_SIZE];  // DoPathSearch's open nodes, by distance to the target
    CPathNode *pNodes[NUM_PATH_MAP_AREAS + NUM_PATH_INTERIOR_AREAS];
    CCarPathLink *pLinks[NUM_PATH_MAP_AREAS + NUM_PATH_INTERIOR_AREAS];
    CNodeAddress *pAdjacentNodes[NUM_PATH_MAP_AREAS + NUM_PATH_INTERIOR_AREAS];
    UInt8 *pAdjacentNodesDist[NUM_PATH_MAP_AREAS + NUM_PATH_INTERIOR_AREAS];
    UInt8 *pAdjacentNodesFlags[NUM_PATH_MAP_AREAS + NUM_PATH_INTERIOR_AREAS];
    CLinkAddress *pAdjacentLinks[NUM_PATH_MAP_AREAS + NUM_PATH_INTERIOR_AREAS];
    CTempPathNode *pTNodes[NUM_PATH_MAP_AREAS + NUM_PATH_INTERIOR_AREAS];
    Int32 NumNodes[NUM_PATH_MAP_AREAS + NUM_PATH_INTERIOR_AREAS];
    Int32 NumNodesCarNodes[NUM_PATH_MAP_AREAS + NUM_PATH_INTERIOR_AREAS];
    Int32 NumNodesPedNodes[NUM_PATH_MAP_AREAS + NUM_PATH_INTERIOR_AREAS];
    Int32 NumCarPathLinks[NUM_PATH_MAP_AREAS + NUM_PATH_INTERIOR_AREAS];
    Int32 NumAdjNodesOnList[NUM_PATH_MAP_AREAS + NUM_PATH_INTERIOR_AREAS];
    // the adjacent-node slots a region can have added at run time (OldAdjNodeIndex/NewAdjNodeIndex)
    enum
    {
        MAX_NUM_DYNAMIC_LINKS = 16,
    };
    Int32 OldAdjNodeIndex[NUM_PATH_MAP_AREAS][MAX_NUM_DYNAMIC_LINKS];
    Int32 NewAdjNodeIndex[NUM_PATH_MAP_AREAS][MAX_NUM_DYNAMIC_LINKS];
    Int32 NodesOnListDuringPathfinding;
    UInt32 InteriorID[NUM_PATH_INTERIOR_AREAS];
    Int32 NumNodeSwitches;
    CNodesSwitchedOnOrOff NodeSwitches[MAX_NUM_NODE_SWITCHES];
    bool bActiveRequestForRegions;
    float RequestMinX;
    float RequestMaxX;
    float RequestMinY;
    float RequestMaxY;
    CPathFind() {}
    void Init();
    void ReInit();
    void Shutdown();
    void PreparePathData();
    void LoadPathFindData(Int32 Region);
    void LoadPathFindData(RwStream *pStream, Int32 Region);
    void UnLoadPathFindData(Int32 Region);
    void SavePathFindData();
    void TryToMergeExternalNode(float, float, float, CPathInfoForObject *, float, CTempNode *, Int32, UInt8);
    void PreparePathDataForType(UInt8, CTempNode *, float, CPathInfoForObject *, Int32);
    void ComputeRoute(const UInt8 GraphType, const CVector &StartCoors, const CVector &TargetCoors,
                      const CNodeAddress &StartNode, CNodeRoute &route);
    void DoPathSearch(UInt8 GraphType, CVector StartCoors, CNodeAddress StartNode, CVector TargetCoors,
                      CNodeAddress *pNodeList, Int16 *pNumNodesGiven, Int32 NumNodesRequested, float *pDistance,
                      float CutoffDistForNodeSearch, CNodeAddress *pGivenTargetNode, float MaxSearchDistance,
                      bool bDontGoAgainstTraffic, CNodeAddress NodeToAvoid, bool bAmphibiousVehicle, bool bBoat);
    void RemoveBadStartNode(CVector StartCoors, CNodeAddress *pNodeList, Int16 *pNumNodes);
    void CountFloodFillGroups(UInt8 GraphType);
    void CheckGrid();
    float CalcDistToAnyConnectingLinks(CPathNode *pNode, CVector SearchCoors);
    void FindNodeClosestInRegion(CNodeAddress *pNodeFound, UInt16 Region, CVector SearchCoors, UInt8 GraphType,
                                 float *pClosestDist, bool bIgnoreSwitchedOff, bool bIgnoreAlreadyFound,
                                 bool bBoatNodes, bool bIgnoreInteriors);
    CNodeAddress FindNodeClosestToCoors(CVector SearchCoors, UInt8 GraphType, float CutoffDist, bool bIgnoreSwitchedOff,
                                        bool bIgnoreBetweenLevels, bool bIgnoreAlreadyFound, bool bBoatNodes,
                                        bool bIgnoreInteriors);
    CNodeAddress FindNthNodeClosestToCoors(CVector SearchCoors, UInt8 GraphType, float CutoffDist,
                                           bool bIgnoreSwitchedOff, bool bIgnoreBetweenLevels, Int32 N, bool bWaterNode,
                                           bool bIgnoreInteriors, CNodeAddress *pNMinus1th);
    void Find2NodesForCarCreation(CVector SearchCoors, CNodeAddress *ClosestNode, CNodeAddress *OtherNode,
                                  bool bIgnoreSwitchedOff);
    void RecordNodesClosestToCoors(CVector SearchCoors, UInt8 GraphType, Int32 NoOfNodes, CNodeAddress *ClosestNodes,
                                   float CutoffDist, bool bIgnoreSwitchedOff, bool bIgnoreBetweenLevels,
                                   bool bWaterNode, bool bIgnoreInteriors);
    bool These2NodesAreAdjacent(CNodeAddress Node1, CNodeAddress Node2);
    Int32 RecordNodesInCircle(const CVector &Centre, const float Radius, UInt8 GraphType, Int32 NoOfNodes,
                              CNodeAddress *Nodes, bool bIgnoreSwitchedOff, bool bIgnoreBetweenLevels,
                              bool bIgnoreAlreadyFound, bool bBoatNodes, bool bIgnoreInteriors);
    CNodeAddress FindNodeClosestToCoorsFavourDirection(CVector SearchCoors, UInt8 GraphType, float DirX, float DirY);
    void FindNodePairClosestToCoors(CVector SearchCoors, UInt8 GraphType, CNodeAddress *pNode1, CNodeAddress *pNode2,
                                    float *pOrientation, float MinDistApart, float CutoffDistForNodeSearch,
                                    bool bIgnoreSwitchedOff, bool bIgnoreBetweenLevels, bool bWaterNode);
    Int32 FindNodeNearCoors(CVector, UInt8, float, float);
    float FindNodeOrientationForCarPlacement(CNodeAddress CarNode);
    float FindNodeOrientationForCarPlacementFacingDestination(CNodeAddress CarNode, float DestX, float DestY,
                                                              bool bTowardsDest);
    Int16 FindHashValue(Int32 Dist) { return Dist & (PF_HASH_TABLE_SIZE - 1); }
    void FindNextNodeWandering(UInt8 GraphType, CVector CurrentCoors, CNodeAddress *pCurrentNode,
                               CNodeAddress *pResultNode, UInt8 Direction, UInt8 *pDirectionFound);
    UInt8 GenerateCarCreationCoors(float, float, float, float, float, float, bool, CVector *, CNodeAddress *,
                                   CNodeAddress *, float *, bool);
    UInt8 GeneratePedCreationCoors(float CentreX, float CentreY, float MinRad, float MaxRad, float MinRadClose,
                                   float MaxRadClose, CVector *pResult, CNodeAddress *pFromNode, CNodeAddress *pToNode,
                                   float *pFraction, bool bIncludeSwitchedOffs, CMatrix *pInvCam);
    bool GeneratePedCreationCoors_Interior(float CentreX, float CentreY, CVector *pResult, CNodeAddress *pFromNode,
                                           CNodeAddress *pToNode, float *pFraction);
    bool TestCoorsCloseness(CVector Coors, UInt8 GraphType, CVector PlayerCoors);
    float CalcRoadDensity(float TestX, float TestY);
    void RemoveNodeFromList(CPathNode *pNode);
    void AddNodeToList(CPathNode *pNode, Int32 Dist);
    void AllocatePathFindInfoMem();
    void StoreNodeInfoCar(Int16 ObjectNum, Int16 NodeNum, Int8 TypeOfNode, Int8 LinkedTo, Int16 X, Int16 Y, Int16 Z,
                          float Width, Int8 LanesIn, Int8 LanesOut, bool bSwitchedOff, bool bBetweenLevels, UInt8 Speed,
                          bool bRoadBlock, bool bWaterNode, UInt8 Density, UInt8 SpecialFunction);
    void StoreNodeInfoPed(Int16 ObjectNum, Int16 NodeNum, Int8 TypeOfNode, Int8 LinkedTo, Int16 X, Int16 Y, Int16 Z,
                          float Width, bool OnRoad, UInt8 Density, bool bDontWanderHere, UInt8 SpecialFunction);
    void StoreDetachedNodeInfoPed(Int32 NodeNumber, Int8 TypeOfNode, Int32 LinkedTo, float X, float Y, float Z,
                                  float Width, bool OnRoad, bool bSwitchedOff, bool bBetweenLevels, UInt8 Density,
                                  bool bDontWanderHere, UInt8 ArgSpecialFunction, bool bInteriorNode);
    void StoreDetachedNodeInfoCar(Int32 NodeNumber, Int8 TypeOfNode, Int32 LinkedTo, float X, float Y, float Z,
                                  float Width, Int8 LanesIn, Int8 LanesOut, bool bSwitchedOff, bool bBetweenLevels,
                                  UInt8 Speed, bool bRoadBlock, bool bWaterNode, UInt8 Density, bool bUnderBridge,
                                  UInt8 ArgSpecialFunction);
    void ArrangeOneNodeList(CPathInfoForObject *, Int16);
    void RegisterMarker(CVector *pCoors);
    bool ThisNodeWillLeadIntoADeadEnd(CPathNode *pToNode, CPathNode *pFromNode);
    void SwitchRoadsOffInArea(float MinX, float MaxX, float MinY, float MaxY, float MinZ, float MaxZ,
                              bool SwitchRoadsOff, bool bCars, bool bBackToOriginal);
    void TidyUpNodeSwitchesAfterMission();
    void SwitchPedRoadsOffInArea(float MinX, float MaxX, float MinY, float MaxY, float MinZ, float MaxZ,
                                 bool SwitchRoadsOff, bool bBackToOriginal);
    void SwitchRoadsOffInAreaForOneRegion(float MinX, float MaxX, float MinY, float MaxY, float MinZ, float MaxZ,
                                          bool SwitchRoadsOff, bool bCars, Int32 Region, bool bBackToOriginal);
    void SwitchRoadsInAngledArea(float X1, float Y1, float Z1, float X2, float Y2, float Z2, float DistanceFrom1To4,
                                 Bool8 bCarNodes, Bool8 bOnOrOff);
    void SwitchOffNodeAndNeighbours(CPathNode *pNode, CPathNode **ppNextNode1, CPathNode **ppNextNode2,
                                    bool bWhatToSwitchTo, bool bBackToOriginal);
    Int32 CountNeighboursToBeSwitchedOff(CPathNode *pNode);
    bool ThisNodeHasToBeSwitchedOff(CPathNode *pNode);
    void MarkRoadNodeAsDontWander(float NodeX, float NodeY, float NodeZ);
    void UnMarkAllRoadNodesAsDontWander();
    void MarkRoadsBetweenLevelsInArea(float MinX, float MaxX, float MinY, float MaxY, float MinZ, float MaxZ);
    void PedMarkRoadsBetweenLevelsInArea(float MinX, float MaxX, float MinY, float MaxY, float MinZ, float MaxZ);
    void MarkRoadsBetweenLevelsNodeAndNeighbours(Int32 Node);
    bool TestForPedTrafficLight(CNodeAddress Node1, CNodeAddress Node2);
    bool TestCrossesRoad(CNodeAddress Node1, CNodeAddress Node2);
    Int32 FindRegionForCoors(float X, float Y);
    Int32 FindXRegionForCoors(float X);
    Int32 FindYRegionForCoors(float Y);
    float FindXCoorsForRegion(Int32 Region);
    float FindYCoorsForRegion(Int32 Region);
    void FindStartPointOfRegion(Int32 RegionX, Int32 RegionY, float &ResultX, float &ResultY);
    void SetLinksBridgeLights(float MinX, float MaxX, float MinY, float MaxY, bool Value);
    CVector FindNodeCoorsForScript(CNodeAddress Node, bool *pSuccess);
    CVector FindNodeCoorsForScript(CNodeAddress CurrentNode, CNodeAddress NewNode, float *pOrientation, bool *pSuccess);
    bool Save();
    bool Load();
    CVector TakeWidthIntoAccountForWandering(CNodeAddress Node, UInt16 RandomSeed);
    void TakeWidthIntoAccountForCoors(CNodeAddress Node1, CNodeAddress Node2, UInt16 RandomSeed, float *pX, float *pY);
    bool IsRegionLoaded(CNodeAddress Node) { return pNodes[Node.GetRegion()] != NULL; }
    bool IsRegionLoaded(CLinkAddress Link) { return pNodes[Link.GetRegion()] != NULL; }
    CPathNode *FindNodePointer(CNodeAddress Node) { return &pNodes[Node.GetRegion()][Node.GetIndex()]; }
    CCarPathLink *FindLinkPointer(CLinkAddress Link) { return &pLinks[Link.GetRegion()][Link.GetIndex()]; }
    void MarkRegionsForCoors(CVector Coors, float Range);
    void SetPathsNeededAtPosition(const CVector &posn);
    void UpdateStreaming(bool bForceLoad);
    void MakeRequestForNodesToBeLoaded(float MinX, float MaxX, float MinY, float MaxY);
    void ReleaseRequestedNodes();
    bool HaveRequestedNodesBeenLoaded();
    void LoadSceneForPathNodes(CVector CenterCoors);
    void StartNewInterior(UInt32 ID);
    CNodeAddress AddNodeToNewInterior(float X, float Y, float Z, bool bDontWander, Int8 ConnectsTo1, Int8 ConnectsTo2,
                                      Int8 ConnectsTo3, Int8 ConnectsTo4, Int8 ConnectsTo5, Int8 ConnectsTo6);
    void AddInteriorLink(Int32 Node1, Int32 Node2);
    void AddInteriorLinkToExternalNode(Int32 Node, CNodeAddress ExternalNode);
    void RemoveInteriorLinks(Int32 Node);
    CNodeAddress FindNearestExteriorNodeToInteriorNode(Int32 Node);
    void CompleteNewInterior(CNodeAddress *pNearestExteriorNode);
    void AddDynamicLinkBetween2Nodes(CNodeAddress NodeAddress1, CNodeAddress NodeAddress2);
    void AddDynamicLinkBetween2Nodes_For1Node(CNodeAddress Node, CNodeAddress LinkedToNode);
    void RemoveInterior(UInt32 ID);
    CNodeAddress ReturnInteriorNodeIndex(UInt32 ID, Int32 Index);
    CLinkAddress FindLinkBetweenNodes(CNodeAddress Node1, CNodeAddress Node2);
    CVector FindParkingNodeInArea(float MinX, float MaxX, float MinY, float MaxY, float MinZ, float MaxZ);
    bool AreNodesLoadedForArea(float MinX, float MaxX, float MinY, float MaxY);
    bool IsWaterNodeNearby(CVector Coors, float Range);
};

extern CPathFind ThePaths;
extern CNodeAddress EmptyNodeAddress;
