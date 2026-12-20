#include "pathfind.h"
#include "Route.h"
#include "../Core/Arch64Serialize.h"
#include "../Core/Camera.h"
#include "../Core/Debug.h"
#include "../Core/General.h"
#include "../Collision/Collision.h"
#include "../Maths/Maths.h"
#include "../Maths/Vector2D.h"
#include "../Renderer/Streaming.h"
#include "../Vehicles/Automobile.h"
#include "../Vehicles/Heli.h"
#include "../Vehicles/Planes.h"
#include "../Peds/Ped.h"
#include "../Core/Pools.h"
#include "../Core/World.h"
#include "../Core/player.h"
#include "../Vehicles/Vehicle.h"
#include "../Core/Timer.h"
#include "../RwStuff/MemoryMgr.h"
#include "../../RWMBR/SDK/src/plcore/babinary.h"
#include "../../RWMBR/SDK/src/plcore/bastream.h"
#include <stdio.h>

// names ours, not the original's (unconfirmed):
#define PF_REGIONS_RADIUS_PLAYER 350.0f  // path regions are loaded this far round the player (and a scene's centre)
#define PF_REGIONS_RADIUS 300.0f  // and round the other points that need them
#define PF_NODE_RANDOM_OFFSET 0.00775f  // a node's random offset per step of the RandomSeed, per unit of Width

class CTempExternalNode;

CPathFind ThePaths;

bool bDontBuildPaths;

CPathInfoForObject *DetachedInfoForTileCars;
CPathInfoForObject *DetachedInfoForTilePeds;
CTempExternalNode *TempExternalNodes;

CNodeAddress EmptyNodeAddress;

Int32 NumDetachedPedNodeGroups;
Int32 NumDetachedCarNodeGroups;

Int32 NumTempExternalNodes;

void BitfieldError(char *, char *, int)
{
}

template <class T>
void SwapEndianness(T *);

template <>
void SwapEndianness(CPathNode *)
{
}

void CPathFind::Init()
{
    Int32 C;

    NumTempExternalNodes = 0;
    NumNodeSwitches = 0;
    bActiveRequestForRegions = false;

    for (C = 0; C < NUM_PATH_MAP_AREAS + NUM_PATH_INTERIOR_AREAS; C++)
    {
        pNodes[C] = NULL;
        pLinks[C] = NULL;
        pAdjacentNodes[C] = NULL;
        pAdjacentNodesDist[C] = NULL;
        pAdjacentNodesFlags[C] = NULL;
        pAdjacentLinks[C] = NULL;
        pTNodes[C] = NULL;
    }

    for (C = 0; C < NUM_PATH_INTERIOR_AREAS; C++)
        InteriorID[C] = PF_NO_INTERIOR;
}

void CPathFind::ReInit()
{
    ReleaseRequestedNodes();
    NumNodeSwitches = 0;
}

void CPathFind::PreparePathData()
{
}

void CPathFind::LoadPathFindData(Int32 Region)
{
    CTimer::Suspend();

    sprintf(gString, "data\\paths\\nodes%d.dat", Region);
    RwStream *pStream = RwStreamOpen(rwSTREAMFILENAME, rwSTREAMREAD, gString);

    LoadPathFindData(pStream, Region);

    RwStreamClose(pStream, NULL);

    CTimer::Resume();
}

void CPathFind::LoadPathFindData(RwStream *pStream, Int32 Region)
{
    Int32 NodeSwitch;

    RwStreamReadInt32(pStream, &NumNodes[Region], 4);
    RwStreamReadInt32(pStream, &NumNodesCarNodes[Region], 4);
    RwStreamReadInt32(pStream, &NumNodesPedNodes[Region], 4);
    RwStreamReadInt32(pStream, &NumCarPathLinks[Region], 4);
    RwStreamReadInt32(pStream, &NumAdjNodesOnList[Region], 4);

    if (NumNodes[Region])
    {
        pNodes[Region] = (CPathNode *)CMemoryMgr::Malloc(NumNodes[Region] * sizeof(CPathNode));
#if defined(__aarch64__) || defined(__x86_64__)
        // arm64 (its DWARF and line table, lines 656-666): the file holds 32-bit list pointers, read into a
        // temporary array and widened node by node
        CPathNodeSerialize *pathNode =
            (CPathNodeSerialize *)CMemoryMgr::Malloc(NumNodes[Region] * sizeof(CPathNodeSerialize));
        RwStreamRead(pStream, pathNode, NumNodes[Region] * sizeof(CPathNodeSerialize));
        for (int i = 0; i < NumNodes[Region]; i++)
        {
            memcpy(&pNodes[Region][i].CoorsX, &pathNode[i].CoorsX, sizeof(CPathNodeSerialize) - 2 * sizeof(fakePtr));
            u_native next, prev;
            next = pathNode[i].pNext;
            prev = pathNode[i].pPrevious;

            pNodes[Region][i].SetNext((CPathNode *)next);
            pNodes[Region][i].SetPrevious((CPathNode *)prev);
        }
        free(pathNode);
#else
        RwStreamRead(pStream, pNodes[Region], NumNodes[Region] * sizeof(CPathNode));
#endif
    }
    else
    {
        pNodes[Region] = (CPathNode *)CMemoryMgr::Malloc(sizeof(CPathNode));
    }

    if (NumCarPathLinks[Region])
    {
        pLinks[Region] = (CCarPathLink *)CMemoryMgr::Malloc(NumCarPathLinks[Region] * sizeof(CCarPathLink));
        RwStreamRead(pStream, pLinks[Region], NumCarPathLinks[Region] * sizeof(CCarPathLink));
    }
    else
    {
        pLinks[Region] = NULL;
    }

    if (NumAdjNodesOnList[Region])
    {
        pAdjacentNodes[Region] = (CNodeAddress *)CMemoryMgr::Malloc(
            (NumAdjNodesOnList[Region] + PF_NUM_SPARE_ADJ_NODES) * sizeof(CNodeAddress));
        pAdjacentLinks[Region] = (CLinkAddress *)CMemoryMgr::Malloc(NumAdjNodesOnList[Region] * sizeof(CLinkAddress));
        pAdjacentNodesDist[Region] = (UInt8 *)CMemoryMgr::Malloc(NumAdjNodesOnList[Region] + PF_NUM_SPARE_ADJ_NODES);
        pAdjacentNodesFlags[Region] = (UInt8 *)CMemoryMgr::Malloc(NumAdjNodesOnList[Region] + PF_NUM_SPARE_ADJ_NODES);

        RwStreamRead(pStream, pAdjacentNodes[Region],
                     (NumAdjNodesOnList[Region] + PF_NUM_SPARE_ADJ_NODES) * sizeof(CNodeAddress));
        RwStreamRead(pStream, pAdjacentLinks[Region], NumAdjNodesOnList[Region] * sizeof(CLinkAddress));
        RwStreamRead(pStream, pAdjacentNodesDist[Region], NumAdjNodesOnList[Region] + PF_NUM_SPARE_ADJ_NODES);
        RwStreamRead(pStream, pAdjacentNodesFlags[Region], NumAdjNodesOnList[Region] + PF_NUM_SPARE_ADJ_NODES);
    }
    else
    {
        pAdjacentNodes[Region] = NULL;
        pAdjacentLinks[Region] = NULL;
        pAdjacentNodesDist[Region] = NULL;
        pAdjacentNodesFlags[Region] = NULL;
    }

    for (Int32 N = 0; N < NumNodes[Region]; N++)
    {
        pNodes[Region][N].SwitchedOffOriginal = pNodes[Region][N].SwitchedOff;
    }

    for (NodeSwitch = 0; NodeSwitch < NumNodeSwitches; NodeSwitch++)
    {
        SwitchRoadsOffInAreaForOneRegion(NodeSwitches[NodeSwitch].MinX, NodeSwitches[NodeSwitch].MaxX,
                                         NodeSwitches[NodeSwitch].MinY, NodeSwitches[NodeSwitch].MaxY,
                                         NodeSwitches[NodeSwitch].MinZ, NodeSwitches[NodeSwitch].MaxZ,
                                         NodeSwitches[NodeSwitch].bOff, NodeSwitches[NodeSwitch].bCars, Region, false);
    }

    for (Int32 C = 0; C < MAX_NUM_DYNAMIC_LINKS; C++)
        OldAdjNodeIndex[Region][C] = NewAdjNodeIndex[Region][C] = -1;
}

void CPathFind::UnLoadPathFindData(Int32 Region)
{
    if (pNodes[Region])
        CMemoryMgr::Free(pNodes[Region]);
    if (pLinks[Region])
        CMemoryMgr::Free(pLinks[Region]);
    if (pAdjacentNodes[Region])
        CMemoryMgr::Free(pAdjacentNodes[Region]);
    if (pAdjacentLinks[Region])
        CMemoryMgr::Free(pAdjacentLinks[Region]);
    if (pAdjacentNodesDist[Region])
        CMemoryMgr::Free(pAdjacentNodesDist[Region]);
    if (pAdjacentNodesFlags[Region])
        CMemoryMgr::Free(pAdjacentNodesFlags[Region]);

    pNodes[Region] = NULL;
    pLinks[Region] = NULL;
    pAdjacentNodes[Region] = NULL;
    pAdjacentLinks[Region] = NULL;
    pAdjacentNodesDist[Region] = NULL;
    pAdjacentNodesFlags[Region] = NULL;
}

static CNodeAddress aNodesToBeCleared[CPathFind::PF_MAXNUMNODES_INSEARCH];

void CPathFind::ComputeRoute(const UInt8 GraphType, const CVector &StartCoors, const CVector &TargetCoors,
                             const CNodeAddress &StartNode, CNodeRoute &route)
{
    Int16 iPathSize = 0;

    CNodeAddress pathNodes[8];

    DoPathSearch(GraphType, StartCoors, StartNode, TargetCoors, pathNodes, &iPathSize, 8, NULL, PF_UNLIMITED_DIST, NULL,
                 PF_UNLIMITED_DIST, false, EmptyNodeAddress, false, false);

    route.Clear();
    int i;
    for (i = 0; i < iPathSize; i++)
        route.Add(pathNodes[i]);
}

// The backtracking while tests the node count first (line 1983: the count's load and branch at column 11, the `&&` at
// 50, the target test after it); the other way round, the loop's block frequencies change and StartCoors, this and
// pNumNodesGiven get other registers. pNumNodesGiven[0] after the search: the columns of lines 1973, 1979 and 2000.
// `pCurrNode == pStartNode`: the cmp's operand order (the `==` at column 19 needs one more character before it).
// Finds the shortest route from the start node to the target node (the nodes closest to the coordinates when none
// are given): a Dijkstra search outwards from the target, its open nodes kept in apHashTable's buckets by distance,
// until the start node comes up. Every node it reaches then holds its distance to the target, so the route is read
// back from the start by stepping each time to the neighbour exactly one link's length nearer. Gives no nodes when
// the two are in different groups (CountFloodFillGroups), or the search runs past MaxSearchDistance or out of nodes.
void CPathFind::DoPathSearch(UInt8 GraphType, CVector StartCoors, CNodeAddress StartNode, CVector TargetCoors,
                             CNodeAddress *pNodeList, Int16 *pNumNodesGiven, Int32 NumNodesRequested, float *pDistance,
                             float CutoffDistForNodeSearch, CNodeAddress *pGivenTargetNode, float MaxSearchDistance,
                             bool bDontGoAgainstTraffic, CNodeAddress NodeToAvoid, bool bAmphibiousVehicle, bool bBoat)
{
    Int32 NumNodesToBeCleared;
    Int32 CandidateDist, Node;
    // CurrentRoughDist first (the DWARF lists it first): the loop's phis, and arm64's zeroing order, follow
    Int32 CurrentRoughDist, CurrentHashValue, C;
    Int32 Neighbours, LanesGoingOurWay;
    Int32 dbgNodesProcessed;
    bool bStartNodeFound, bDontConsiderThisNeighbour;
    CPathNode *pCurrNode, *pCandidateNode, *pNeighbourNode, *pBacktrackNode;
    CNodeAddress TargetNode, CandidateNode, NeighbourNode;
    CLinkAddress CandidateLink;
    CCarPathLink *pCandidateLink;

    NodesOnListDuringPathfinding = 0;
    dbgNodesProcessed = 0;
    NumNodesToBeCleared = 0;

    if (!pGivenTargetNode || pGivenTargetNode->IsEmpty() || !IsRegionLoaded(*pGivenTargetNode))
    {
        TargetNode =
            FindNodeClosestToCoors(TargetCoors, GraphType, CutoffDistForNodeSearch, false, false, false, bBoat, false);
    }
    else
    {
        TargetNode = *pGivenTargetNode;
    }

    if (TargetNode.IsEmpty())
    {
        *pNumNodesGiven = 0;
        if (pDistance)
            *pDistance = PF_NO_PATH_DIST;
        return;
    }

    if (StartNode.IsEmpty() || !IsRegionLoaded(StartNode))
    {
        StartNode =
            FindNodeClosestToCoors(StartCoors, GraphType, CutoffDistForNodeSearch, false, false, false, bBoat, false);
    }

    if (StartNode.IsEmpty())
    {
        *pNumNodesGiven = 0;
        if (pDistance)
            *pDistance = PF_NO_PATH_DIST;
        return;
    }

    if (StartNode == TargetNode)
    {
        *pNumNodesGiven = 0;
        if (pDistance)
            *pDistance = 0.0f;
        return;
    }

    CPathNode *pTargetNode = FindNodePointer(TargetNode);
    CPathNode *pStartNode = FindNodePointer(StartNode);

    if (pTargetNode->Group != pStartNode->Group)
    {
        *pNumNodesGiven = 0;
        if (pDistance)
            *pDistance = PF_NO_PATH_DIST;
        return;
    }

    memset(apHashTable, 0, sizeof(apHashTable));

    AddNodeToList(pTargetNode, 0);
    aNodesToBeCleared[0] = pTargetNode->Address;
    NumNodesToBeCleared = 1;

    CurrentHashValue = 0;
    CurrentRoughDist = 0;

    UInt16 dbgNumberOfLoops = 0;

    bStartNodeFound = false;

    while (!bStartNodeFound)
    {
        pCurrNode = apHashTable[CurrentHashValue];

        while (pCurrNode)
        {
            if (pCurrNode == pStartNode)
            {
                bStartNodeFound = true;
            }

            for (Neighbours = 0; Neighbours < pCurrNode->NumberAdjNodes; Neighbours++)
            {
                const int iRegionIndex = pCurrNode->Address.GetRegion();

                CNodeAddress *pNodeAddress = pAdjacentNodes[iRegionIndex];

                const int iNeighbourIndex = pCurrNode->IndexAdjacentNodes + Neighbours;

                CandidateNode = pNodeAddress[iNeighbourIndex];

                if (IsRegionLoaded(CandidateNode))
                {
                    pCandidateNode = FindNodePointer(CandidateNode);

                    bDontConsiderThisNeighbour = false;

                    if (bDontGoAgainstTraffic == true)
                    {
                        CLinkAddress *pLinkAddress = pAdjacentLinks[iRegionIndex];

                        if (IsRegionLoaded(pLinkAddress[iNeighbourIndex]))
                        {
                            pCandidateLink = FindLinkPointer(pLinkAddress[iNeighbourIndex]);

                            if (pCandidateLink->Node1 == CandidateNode)
                            {
                                LanesGoingOurWay = pCandidateLink->LanesFro;
                            }
                            else
                            {
                                LanesGoingOurWay = pCandidateLink->LanesTo;
                            }

                            if (LanesGoingOurWay == 0)
                                bDontConsiderThisNeighbour = true;
                        }
                    }

                    // NodeToAvoid on the left: arm64 hoists its Region and Index out of the loop
                    if (NodeToAvoid == CandidateNode)
                        bDontConsiderThisNeighbour = true;

                    if (pCandidateNode->WaterNode != pCurrNode->WaterNode && !bAmphibiousVehicle)
                        bDontConsiderThisNeighbour = true;

                    if (!bDontConsiderThisNeighbour)
                    {
                        CandidateDist = pCurrNode->DistanceToTarget + pAdjacentNodesDist[iRegionIndex][iNeighbourIndex];

                        if (CandidateDist < pCandidateNode->DistanceToTarget)
                        {
                            if (pCandidateNode->DistanceToTarget != PF_DISTANCE_UNREACHED)
                            {
                                RemoveNodeFromList(pCandidateNode);
                            }

                            if (pCandidateNode->DistanceToTarget == PF_DISTANCE_UNREACHED &&
                                NumNodesToBeCleared < PF_MAXNUMNODES_INSEARCH)
                            {
                                aNodesToBeCleared[NumNodesToBeCleared++] = pCandidateNode->Address;
                            }

                            AddNodeToList(pCandidateNode, CandidateDist);
                        }
                    }
                }
            }

            RemoveNodeFromList(pCurrNode);
            pCurrNode = pCurrNode->GetNext();
        }

        CurrentRoughDist++;
        CurrentHashValue = CurrentRoughDist & (PF_HASH_TABLE_SIZE - 1);

        if (NodesOnListDuringPathfinding == 0 || CurrentRoughDist > MaxSearchDistance ||
            NumNodesToBeCleared >= PF_MAXNUMNODES_INSEARCH - 50)
        {
            *pNumNodesGiven = 0;

            for (Node = 0; Node < NumNodesToBeCleared; Node++)
            {
                FindNodePointer(aNodesToBeCleared[Node])->DistanceToTarget = PF_DISTANCE_UNREACHED;
            }
            return;
        }
    }

    pNumNodesGiven[0] = 0;
    if (pDistance)
        *pDistance = pStartNode->DistanceToTarget;

    if (pNodeList)
    {
        pNodeList[(pNumNodesGiven[0])++] = pStartNode->Address;
    }

    pBacktrackNode = pStartNode;
    while ((pNumNodesGiven[0] < NumNodesRequested) && (pBacktrackNode != pTargetNode))
    {
        for (Neighbours = 0; Neighbours < pBacktrackNode->NumberAdjNodes; Neighbours++)
        {
            NeighbourNode =
                pAdjacentNodes[pBacktrackNode->Address.GetRegion()][pBacktrackNode->IndexAdjacentNodes + Neighbours];

            if (IsRegionLoaded(NeighbourNode))
            {
                pNeighbourNode = FindNodePointer(NeighbourNode);

                if (pBacktrackNode->DistanceToTarget -
                        pAdjacentNodesDist[pBacktrackNode->Address.GetRegion()]
                                          [pBacktrackNode->IndexAdjacentNodes + Neighbours] ==
                    pNeighbourNode->DistanceToTarget)
                {
                    pBacktrackNode = pNeighbourNode;
                    pNodeList[(pNumNodesGiven[0])++] = pBacktrackNode->Address;
                    Neighbours = 29030;  // ends the loop: on to the next step
                }
            }
        }
    }

    for (Node = 0; Node < NumNodesToBeCleared; Node++)
    {
        FindNodePointer(aNodesToBeCleared[Node])->DistanceToTarget = PF_DISTANCE_UNREACHED;
    }
}

void CPathFind::RemoveBadStartNode(CVector StartCoors, CNodeAddress *pNodeList, Int16 *pNumNodes)
{
    float DeltaX1, DeltaY1, DeltaX2, DeltaY2;
    Int16 C;

    if (*pNumNodes < 2)
        return;

    if (!IsRegionLoaded(pNodeList[0]))
        return;
    if (!IsRegionLoaded(pNodeList[1]))
        return;

    CPathNode *pNode0 = FindNodePointer(pNodeList[0]);
    CPathNode *pNode1 = FindNodePointer(pNodeList[1]);

    DeltaX1 = pNode0->GetCoors().x - StartCoors.x;
    DeltaY1 = pNode0->GetCoors().y - StartCoors.y;
    DeltaX2 = pNode1->GetCoors().x - StartCoors.x;
    DeltaY2 = pNode1->GetCoors().y - StartCoors.y;

    if (DeltaX1 * DeltaX2 + DeltaY1 * DeltaY2 < 0.0f)
    {
        (*pNumNodes)--;

        for (C = 0; C < *pNumNodes; C++)
        {
            pNodeList[C] = pNodeList[C + 1];
        }
    }
}

// Colours one graph's nodes by the connected group they're in: each pass takes the first node still uncoloured (0),
// gives it the next colour and floods that through its neighbours, using the nodes' Next pointers as the to-do list.
// A colour that wraps to 0 in the 8-bit Group becomes 128, so a coloured node never looks uncoloured.
void CPathFind::CountFloodFillGroups(UInt8 GraphType)
{
    CPathNode *pCurrNode, *pCandidateNode;
    CPathNode *pSearchNode, *pToDoList;
    Int16 Neighbours;
    Int32 StartNode, EndNode, Node;
    CNodeAddress CandidateNode;
    UInt16 CurrentColour;

    for (Int32 Region = 0; Region < NUM_PATH_MAP_AREAS; Region++)
    {
        switch (GraphType)
        {
        case PFGRAPH_CARS:
            StartNode = 0;
            EndNode = NumNodesCarNodes[Region];
            break;
        case PFGRAPH_PEDS:
            StartNode = NumNodesCarNodes[Region];
            EndNode = NumNodes[Region];
            break;
        }

        for (Node = StartNode; Node < EndNode; Node++)
        {
            pNodes[Region][Node].Group = 0;
        }
    }

    CurrentColour = 0;

    while (1)
    {
        CurrentColour++;

        Int32 SearchRegion = 0;
        Int32 SearchNode;

        while (1)
        {
            switch (GraphType)
            {
            case PFGRAPH_CARS:
                StartNode = 0;
                EndNode = NumNodesCarNodes[SearchRegion];
                break;
            case PFGRAPH_PEDS:
                StartNode = NumNodesCarNodes[SearchRegion];
                EndNode = NumNodes[SearchRegion];
                break;
            }

            for (SearchNode = StartNode; SearchNode < EndNode; SearchNode++)
            {
                pSearchNode = &pNodes[SearchRegion][SearchNode];
                if (pSearchNode->Group == 0)
                {
                    // the original's goto: no flag local in its DWARF, and the line table has the found code at
                    // depth 2 straight after the search loops
                    goto FoundNode;
                }
            }
            SearchRegion++;
            if (SearchRegion >= NUM_PATH_MAP_AREAS)
            {
                return;
            }
        }
    FoundNode:
        pSearchNode->SetNext(NULL);
        pSearchNode->Group = CurrentColour;
        pToDoList = pSearchNode;

        while (pToDoList)
        {
            pCurrNode = pToDoList;
            pToDoList = pToDoList->GetNext();

            for (Neighbours = 0; Neighbours < pCurrNode->NumberAdjNodes; Neighbours++)
            {
                CandidateNode =
                    pAdjacentNodes[pCurrNode->Address.GetRegion()][pCurrNode->IndexAdjacentNodes + Neighbours];
                pCandidateNode = FindNodePointer(CandidateNode);

                if (pCandidateNode->Group == 0)
                {
                    pCandidateNode->Group = CurrentColour;
                    if (pCandidateNode->Group == 0)
                        pCandidateNode->Group = 128;
                    pCandidateNode->SetNext(pToDoList);
                    pToDoList = pCandidateNode;
                }
            }
        }
    }
}

void CPathFind::CheckGrid()
{
    Int32 Region, IsolatedNodes, Node, Neighbours, Node1, Node2;
    bool bAssertAtEnd = false;

    IsolatedNodes = 0;

    for (Region = 0; Region < NUM_PATH_MAP_AREAS; Region++)
    {
        for (Node = 0; Node < NumNodesCarNodes[Region] + NumNodesPedNodes[Region]; Node++)
        {
            // A stand-in (#697): the original's checks here (lines 2220-2363) compiled to nothing but kept this loop,
            // and used Node as an index (arm64 widens the counter to 64 bits: ldrsw, sxtw). Any side effect that
            // indexes with Node behind a test only IndVars folds (after LoopDeletion) gives both originals' code and
            // DWARF (IsolatedNodes and bAssertAtEnd constant 0, in that order; Neighbours, Node1 and Node2 never
            // live), so the binary can't tell what the checks were. They had no string literal: the numbering of
            // the static initializers (_GLOBAL__sub_I's __cxx_global_var_init.3 and .5) leaves no room for one.
            if (Node < 0)
            {
                IsolatedNodes++;
                CDebug::DebugLine3D(pNodes[Region][Node].GetCoors(), pNodes[Region][Node].GetCoors(), 0, 0);
            }
        }
    }
}

// A wandering ped's next node: from the current node (or the node nearest CurrentCoors once it's more than its width
// away), the neighbour whose link points most nearly in Direction (an octant, 0 north (+y) clockwise to 7), skipping
// switched-off and don't-wander nodes unless the start node is one too; *pDirectionFound gets that link's octant.
// When that is the node passed in itself, its first loaded neighbour instead.
void CPathFind::FindNextNodeWandering(UInt8 GraphType, CVector CurrentCoors, CNodeAddress *pCurrentNode,
                                      CNodeAddress *pResultNode, UInt8 Direction, UInt8 *pDirectionFound)
{
    float DiffX, DiffY, Length, DirX, DirY;
    float DotProd, HighestDotProd;
    Int16 Neighbours;
    CNodeAddress StartNode, AdjNode, OriginalNode;
    CPathNode *pStartNode, *pAdjNode;
    CVector vecStart, vecEnd;

    if (pCurrentNode)
    {
        OriginalNode = *pCurrentNode;
    }

    if (pCurrentNode && !pCurrentNode->IsEmpty())
    {
        if (!IsRegionLoaded(*pCurrentNode))
        {
            pResultNode->SetEmpty();
            *pDirectionFound = 0;
            return;
        }
    }

    // One test for both ways of needing the nearest node, as the original's line table has it: the call is at depth 2
    // (2407:15) under a one-line condition at depth 1 (2405) whose ->Width operand starts 32 columns before Width
    // (#1075). The re-tests of pCurrentNode are threaded away, so the near path reaches the IsEmpty test below directly
    if (!pCurrentNode || pCurrentNode->IsEmpty() ||
        (CurrentCoors - FindNodePointer(*pCurrentNode)->GetCoors()).Magnitude() >
            CMaths::Max(7.0f, FindNodePointer(*pCurrentNode)->Width / 8.0f))
        StartNode =
            FindNodeClosestToCoors(CurrentCoors, GraphType, PF_UNLIMITED_DIST, false, false, false, false, false);
    else
        StartNode = *pCurrentNode;

    if (StartNode.IsEmpty() || !IsRegionLoaded(StartNode))
    {
        pResultNode->SetEmpty();
        StartNode.SetEmpty();
    }
    else
    {
        pStartNode = FindNodePointer(StartNode);
        DirX = CMaths::Sin(Direction * (PI / 4.0f));
        DirY = CMaths::Cos(Direction * (PI / 4.0f));

        pResultNode->SetEmpty();

        HighestDotProd = -999999.0f;

        for (Neighbours = 0; Neighbours < pStartNode->NumberAdjNodes; Neighbours++)
        {
            AdjNode = pAdjacentNodes[pStartNode->Address.GetRegion()][pStartNode->IndexAdjacentNodes + Neighbours];

            if (IsRegionLoaded(AdjNode))
            {
                pAdjNode = FindNodePointer(AdjNode);

                if ((pStartNode->SwitchedOff || !pAdjNode->SwitchedOff) &&
                    (pStartNode->DontWanderHere || !pAdjNode->DontWanderHere))
                {
                    DiffX = pAdjNode->GetCoors().x - pStartNode->GetCoors().x;
                    DiffY = pAdjNode->GetCoors().y - pStartNode->GetCoors().y;

                    Length = CMaths::Sqrt(DiffX * DiffX + DiffY * DiffY);

                    DiffX /= Length;
                    DiffY /= Length;

                    DotProd = DiffX * DirX + DiffY * DirY;
                    if (DotProd >= HighestDotProd)
                    {
                        HighestDotProd = DotProd;
                        *pResultNode = AdjNode;

                        // the link's compass octant: 0 north (+y), clockwise to 7 north-west
                        if (DiffX >= 0.0f)
                        {
                            if (DiffX > CMaths::Abs(DiffY) * 2.0f)
                                *pDirectionFound = 2;
                            else if (DiffY > DiffX * 2.0f)
                                *pDirectionFound = 0;
                            else if (DiffY < DiffX * -2.0f)
                                *pDirectionFound = 4;
                            else if (DiffY > 0.0f)
                                *pDirectionFound = 1;
                            else
                                *pDirectionFound = 3;
                        }
                        else
                        {
                            if ((-DiffX) > CMaths::Abs(DiffY) * 2.0f)
                                *pDirectionFound = 6;
                            else if (DiffY > -DiffX * 2.0f)
                                *pDirectionFound = 0;
                            else if (DiffY < DiffX * 2.0f)
                                *pDirectionFound = 4;
                            else if (DiffY > 0.0f)
                                *pDirectionFound = 7;
                            else
                                *pDirectionFound = 5;
                        }
                    }
                }
            }
        }

        *pCurrentNode = StartNode;
    }

    if (pResultNode->IsEmpty())
    {
        *pDirectionFound = 0;
        *pResultNode = StartNode;
    }

    if (*pResultNode == OriginalNode)
    {
        if (OriginalNode.IsEmpty() || !IsRegionLoaded(OriginalNode))
            return;

        CPathNode *pSourceNode = FindNodePointer(OriginalNode);

        for (Int32 N = 0; N < pSourceNode->NumberAdjNodes; N++)
        {
            AdjNode = pAdjacentNodes[pSourceNode->Address.GetRegion()][pSourceNode->IndexAdjacentNodes + N];
            if (IsRegionLoaded(AdjNode))
            {
                *pResultNode = AdjNode;
                return;
            }
        }
    }
}

UInt8 CPathFind::GeneratePedCreationCoors(float CentreX, float CentreY, float MinRad, float MaxRad, float MinRadClose,
                                          float MaxRadClose, CVector *pResult, CNodeAddress *pFromNode,
                                          CNodeAddress *pToNode, float *pFraction, bool bIncludeSwitchedOffs,
                                          CMatrix *pInvCam)
{
    CNodeAddress TargetNode;
    Int32 Tries, Region, RandomLink, Tries2;
    float TestDist, TestDistSqr, GroundZ, OuterRingDistSqr;
    CVector Coors;
    float DiffX, DiffY;
    float DistNode1, DistNode2, Dist;
    bool bOnScreen, FoundGround;
    Int32 Node1;
    CPathNode *pNode1, *pTargetNode;
    Int32 DensityWeAreLookingFor = CGeneral::GetRandomNumberInRange(0, 15);

    TestDist = MaxRad + 30.0f;
    TestDistSqr = TestDist * TestDist;

    Region = FindRegionForCoors(CentreX, CentreY);

    for (Tries = 0; Tries < 300; Tries++)
    {
        if (pNodes[Region] && NumNodesPedNodes[Region])
        {
            Node1 = NumNodesCarNodes[Region] + CGeneral::GetRandomNumber() % NumNodesPedNodes[Region];
            pNode1 = &pNodes[Region][Node1];

            DistNode1 = (pNode1->GetCoors().x - CentreX) * (pNode1->GetCoors().x - CentreX) +
                        (pNode1->GetCoors().y - CentreY) * (pNode1->GetCoors().y - CentreY);

            if (DistNode1 < TestDistSqr && DensityWeAreLookingFor < pNode1->Density)
            {
                int32 adj = pNode1->NumberAdjNodes;

                for (RandomLink = 0; RandomLink < adj; RandomLink++)
                {
                    if (pAdjacentNodesFlags[Region][pNode1->IndexAdjacentNodes + RandomLink] & ANFLAG_CROSSESROAD)
                        continue;

                    TargetNode = pAdjacentNodes[Region][pNode1->IndexAdjacentNodes + RandomLink];
                    if (TargetNode.GetRegion() < NUM_PATH_MAP_AREAS && IsRegionLoaded(TargetNode))
                    {
                        pTargetNode = FindNodePointer(TargetNode);

                        if (((!pNode1->SwitchedOff && !pTargetNode->SwitchedOff) || bIncludeSwitchedOffs) &&
                            DensityWeAreLookingFor < pTargetNode->Density)
                        {
                            DistNode1 = CMaths::Sqrt(DistNode1);
                            DistNode2 = CMaths::Sqrt(
                                (pTargetNode->GetCoors().x - CentreX) * (pTargetNode->GetCoors().x - CentreX) +
                                (pTargetNode->GetCoors().y - CentreY) * (pTargetNode->GetCoors().y - CentreY));

                            if (DistNode1 < MaxRad || DistNode2 < MaxRad)
                            {
                                for (Tries2 = 0; Tries2 < 5; Tries2++)
                                {
                                    *pFraction = (CGeneral::GetRandomNumber() & 255) / 256.0f;

                                    Coors =
                                        pNode1->GetCoors() * (1.0f - *pFraction) + pTargetNode->GetCoors() * *pFraction;

                                    DiffX = Coors.x - CentreX;
                                    DiffY = Coors.y - CentreY;
                                    Dist = CMaths::Sqrt(DiffX * DiffX + DiffY * DiffY);

                                    if (pInvCam)
                                    {
                                        bOnScreen = TheCamera.IsSphereVisible(Coors, 2.0f, pInvCam);
                                    }
                                    else
                                    {
                                        bOnScreen = TheCamera.IsSphereVisible(Coors, 2.0f);
                                    }

                                    if ((bOnScreen && Dist > MinRad && Dist < MaxRad * 2.0f) ||
                                        (!bOnScreen && Dist > MinRadClose && Dist < MaxRadClose &&
                                         (CGeneral::GetRandomNumber() & 3) < 2))
                                    {
                                        *pFromNode = pNode1->Address;
                                        *pToNode = pTargetNode->Address;
                                        *pResult = Coors;

                                        GroundZ = CWorld::FindGroundZFor3DCoord(Coors.x, Coors.y, Coors.z + 2.0f,
                                                                                &FoundGround, NULL);
                                        if (FoundGround)
                                        {
                                            if (CMaths::Abs(GroundZ - Coors.z) > 3.0f)
                                            {
                                                return false;
                                            }
                                            pResult->z = GroundZ;
                                            return true;
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }
    return false;
}

bool CPathFind::GeneratePedCreationCoors_Interior(float CentreX, float CentreY, CVector *pResult,
                                                  CNodeAddress *pFromNode, CNodeAddress *pToNode, float *pFraction)
{
    CNodeAddress TargetNode;
    Int32 Tries, Region, RandomLink, Tries2;
    float GroundZ;
    CVector Coors;
    float DistNode1;
    bool FoundGround;
    Int32 Node1;
    CPathNode *pNode1, *pTargetNode;

    Region = FindRegionForCoors(CentreX, CentreY);

    for (Tries = 0; Tries < 200; Tries++)
    {
        if (pNodes[Region] && NumNodesPedNodes[Region])
        {
            Node1 = NumNodesCarNodes[Region] + CGeneral::GetRandomNumber() % NumNodesPedNodes[Region];
            pNode1 = &pNodes[Region][Node1];

            DistNode1 = (pNode1->GetCoors().x - CentreX) * (pNode1->GetCoors().x - CentreX) +
                        (pNode1->GetCoors().y - CentreY) * (pNode1->GetCoors().y - CentreY);

            if (pNode1->GetCoors().z > 900.0f && DistNode1 < 50.0f * 50.0f)
            {
                int32 adj = pNode1->NumberAdjNodes;

                for (RandomLink = 0; RandomLink < adj; RandomLink++)
                {
                    TargetNode = pAdjacentNodes[Region][pNode1->IndexAdjacentNodes + RandomLink];

                    if (TargetNode.GetRegion() < NUM_PATH_MAP_AREAS && IsRegionLoaded(TargetNode))
                    {
                        pTargetNode = FindNodePointer(TargetNode);

                        for (Tries2 = 0; Tries2 < 5; Tries2++)
                        {
                            *pFraction = (CGeneral::GetRandomNumber() & 255) / 256.0f;

                            *pResult = pNode1->GetCoors() * (1.0f - *pFraction) + pTargetNode->GetCoors() * *pFraction;

                            GroundZ = CWorld::FindGroundZFor3DCoord(pResult->x, pResult->y, pResult->z + 2.0f,
                                                                    &FoundGround, NULL);
                            if (FoundGround)
                            {
                                if (CMaths::Abs(GroundZ - pResult->z) < 3.0f)
                                {
                                    pResult->z = GroundZ;
                                    return true;
                                }
                            }
                        }
                    }
                }
            }
        }
    }
    return false;
}

Int16 DummyResult;
Int16 DummyResult2;
CNodeAddress NodeList[32];

bool CPathFind::TestCoorsCloseness(CVector Coors, UInt8 GraphType, CVector PlayerCoors)
{
    float Distance;
    CNodeAddress Empty;

    DoPathSearch(GraphType, PlayerCoors, Empty, Coors, NULL, &DummyResult2, 0, &Distance, 50.0f, NULL, 100.0f, false,
                 EmptyNodeAddress, false, false);

    if (Distance < 100.0f)
        return true;
    else
        return false;
}

float CPathFind::CalcRoadDensity(float TestX, float TestY)
{
    float DensityCount = 0.0f;
    Int32 Region, Node, Link;
    Int32 DbgNodesInArea = 0;  // unused
    float DeltaX, DeltaY, Length;
    CPathNode *pNode, *pOtherNode;
    CNodeAddress OtherNode;

    for (Region = 0; Region < NUM_PATH_MAP_AREAS; Region++)
    {
        if (pNodes[Region])
        {
            for (Node = 0; Node < NumNodesCarNodes[Region]; Node++)
            {
                pNode = &pNodes[Region][Node];
                if (CMaths::Abs(pNode->GetCoors().x - TestX) < 80.0f &&
                    CMaths::Abs(pNode->GetCoors().y - TestY) < 80.0f)
                {
                    for (Link = 0; Link < pNode->NumberAdjNodes; Link++)
                    {
                        OtherNode = pAdjacentNodes[Region][pNode->IndexAdjacentNodes + Link];
                        if (IsRegionLoaded(OtherNode))
                        {
                            pOtherNode = FindNodePointer(OtherNode);

                            DeltaX = pNode->GetCoors().x - pOtherNode->GetCoors().x;
                            DeltaY = pNode->GetCoors().y - pOtherNode->GetCoors().y;
                            Length = CMaths::Sqrt(DeltaX * DeltaX + DeltaY * DeltaY);

                            CLinkAddress AdjacentLink = pAdjacentLinks[Region][pNode->IndexAdjacentNodes + Link];
                            if (IsRegionLoaded(AdjacentLink))
                            {
                                DensityCount += Length * FindLinkPointer(AdjacentLink)->LanesTo;
                                DensityCount += Length * FindLinkPointer(AdjacentLink)->LanesFro;
                            }
                        }
                    }
                }
            }
        }
    }

    return DensityCount / 2500.0f;
}

void CPathFind::RemoveNodeFromList(CPathNode *pNode)
{
    pNode->GetPrevious()->SetNext(pNode->GetNext());
    if (pNode->GetNext())
        pNode->GetNext()->SetPrevious(pNode->GetPrevious());

    NodesOnListDuringPathfinding--;
}

void CPathFind::AddNodeToList(CPathNode *pNode, Int32 Dist)
{
    Int16 HashEntry = FindHashValue(Dist);

    pNode->SetNext(apHashTable[HashEntry]);
    pNode->SetPrevious((CPathNode *)&apHashTable[HashEntry]);

    if (apHashTable[HashEntry])
        apHashTable[HashEntry]->SetPrevious(pNode);

    apHashTable[HashEntry] = pNode;

    pNode->DistanceToTarget = Dist;

    NodesOnListDuringPathfinding++;
}

float CPathFind::CalcDistToAnyConnectingLinks(CPathNode *pNode, CVector SearchCoors)
{
    float SmallestDist = 999999.9f;

    for (Int32 AdjNode = 0; AdjNode < pNode->NumberAdjNodes; AdjNode++)
    {
        CNodeAddress OtherNode = pAdjacentNodes[pNode->Address.GetRegion()][pNode->IndexAdjacentNodes + AdjNode];

        if (IsRegionLoaded(OtherNode))
        {
            CPathNode *pOtherNode = FindNodePointer(OtherNode);

            CVector Crs1 = pNode->GetCoors();
            CVector Crs2 = pOtherNode->GetCoors();

            SmallestDist = CMaths::Min(SmallestDist, CCollision::DistToLineSqr(&Crs1, &Crs2, &SearchCoors));
        }
    }

    return CMaths::Sqrt(SmallestDist);
}

void CPathFind::FindNodeClosestInRegion(CNodeAddress *pNodeFound, UInt16 Region, CVector SearchCoors, UInt8 GraphType,
                                        float *pClosestDist, bool bIgnoreSwitchedOff, bool bIgnoreAlreadyFound,
                                        bool bBoatNodes, bool bIgnoreInteriors)
{
    Int32 StartNode, EndNode, Node;

    if (pNodes[Region])
    {
        switch (GraphType)
        {
        case PFGRAPH_CARS:
            StartNode = 0;
            EndNode = NumNodesCarNodes[Region];
            break;
        case PFGRAPH_PEDS:
            StartNode = NumNodesCarNodes[Region];
            EndNode = NumNodes[Region];
            break;
        }

        for (Node = StartNode; Node < EndNode; Node++)
        {
            CPathNode *pNode = &pNodes[Region][Node];

            if ((!bIgnoreSwitchedOff || !pNode->SwitchedOff) && (!bIgnoreAlreadyFound || !pNode->AlreadyFound) &&
                bBoatNodes == pNode->WaterNode)
            {
                float DistToNode = (CMaths::Abs(pNode->GetCoors().x - SearchCoors.x) +
                                    CMaths::Abs(pNode->GetCoors().y - SearchCoors.y) +
                                    3.0f * CMaths::Abs(pNode->GetCoors().z - SearchCoors.z)) *
                                   0.3f;

                if (DistToNode < *pClosestDist)
                {
                    float TotalDist = DistToNode + CalcDistToAnyConnectingLinks(pNode, SearchCoors) * 0.2f;

                    if (TotalDist < *pClosestDist)
                    {
                        *pClosestDist = TotalDist;
                        pNodeFound->Set(Region, Node);
                    }
                }
            }
        }
    }
}

CNodeAddress CPathFind::FindNodeClosestToCoors(CVector SearchCoors, UInt8 GraphType, float CutoffDist,
                                               bool bIgnoreSwitchedOff, bool bIgnoreBetweenLevels,
                                               bool bIgnoreAlreadyFound, bool bBoatNodes, bool bIgnoreInteriors)
{
    Int32 CenterRegionX, CenterRegionY, RegionX, RegionY;
    Int32 Area;
    CNodeAddress ClosestNode;
    float ClosestDist = CutoffDist, DistToBorderOfRegion;
    UInt16 Region;

    ClosestNode.SetEmpty();

    CenterRegionX = FindXRegionForCoors(SearchCoors.x);
    CenterRegionY = FindYRegionForCoors(SearchCoors.y);
    Region = CenterRegionX + CenterRegionY * NUM_PATH_MAP_AREA_X;

    DistToBorderOfRegion = SearchCoors.x - FindXCoorsForRegion(CenterRegionX);
    DistToBorderOfRegion = MIN(DistToBorderOfRegion, FindXCoorsForRegion(CenterRegionX + 1) - SearchCoors.x);
    DistToBorderOfRegion = MIN(DistToBorderOfRegion, SearchCoors.y - FindYCoorsForRegion(CenterRegionY));
    DistToBorderOfRegion = MIN(DistToBorderOfRegion, FindYCoorsForRegion(CenterRegionY + 1) - SearchCoors.y);
    FindNodeClosestInRegion(&ClosestNode, Region, SearchCoors, GraphType, &ClosestDist, bIgnoreSwitchedOff,
                            bIgnoreAlreadyFound, bBoatNodes, false);

    if (ClosestDist > DistToBorderOfRegion)
    {
        for (Area = 1; Area <= 4; Area++)
        {
            RegionX = CenterRegionX - Area;
            if (RegionX >= 0 && RegionX < NUM_PATH_MAP_AREA_X)
            {
                for (RegionY = CenterRegionY - Area; RegionY <= CenterRegionY + Area; RegionY++)
                {
                    if (RegionY >= 0 && RegionY < NUM_PATH_MAP_AREA_Y)
                    {
                        FindNodeClosestInRegion(&ClosestNode, RegionX + RegionY * NUM_PATH_MAP_AREA_X, SearchCoors,
                                                GraphType, &ClosestDist, bIgnoreSwitchedOff, bIgnoreAlreadyFound,
                                                bBoatNodes, false);
                    }
                }
            }

            RegionX = CenterRegionX + Area;
            if (RegionX >= 0 && RegionX < NUM_PATH_MAP_AREA_X)
            {
                for (RegionY = CenterRegionY - Area; RegionY <= CenterRegionY + Area; RegionY++)
                {
                    if (RegionY >= 0 && RegionY < NUM_PATH_MAP_AREA_Y)
                    {
                        FindNodeClosestInRegion(&ClosestNode, RegionX + RegionY * NUM_PATH_MAP_AREA_X, SearchCoors,
                                                GraphType, &ClosestDist, bIgnoreSwitchedOff, bIgnoreAlreadyFound,
                                                bBoatNodes, false);
                    }
                }
            }

            RegionY = CenterRegionY - Area;
            if (RegionY >= 0 && RegionY < NUM_PATH_MAP_AREA_Y)
            {
                for (RegionX = CenterRegionX - Area + 1; RegionX < CenterRegionX + Area; RegionX++)
                {
                    if (RegionX >= 0 && RegionX < NUM_PATH_MAP_AREA_X)
                    {
                        FindNodeClosestInRegion(&ClosestNode, RegionX + RegionY * NUM_PATH_MAP_AREA_X, SearchCoors,
                                                GraphType, &ClosestDist, bIgnoreSwitchedOff, bIgnoreAlreadyFound,
                                                bBoatNodes, false);
                    }
                }
            }

            RegionY = CenterRegionY + Area;
            if (RegionY >= 0 && RegionY < NUM_PATH_MAP_AREA_Y)
            {
                for (RegionX = CenterRegionX - Area + 1; RegionX < CenterRegionX + Area; RegionX++)
                {
                    if (RegionX >= 0 && RegionX < NUM_PATH_MAP_AREA_X)
                    {
                        FindNodeClosestInRegion(&ClosestNode, RegionX + RegionY * NUM_PATH_MAP_AREA_X, SearchCoors,
                                                GraphType, &ClosestDist, bIgnoreSwitchedOff, bIgnoreAlreadyFound,
                                                bBoatNodes, false);
                    }
                }
            }

            DistToBorderOfRegion += PATH_MAP_AREA_SIZE;

            if (ClosestDist < DistToBorderOfRegion)
                break;
        }
    }

    if (!bIgnoreInteriors)
    {
        for (Region = NUM_PATH_MAP_AREAS; Region < NUM_PATH_MAP_AREAS + NUM_PATH_INTERIOR_AREAS; Region++)
        {
            FindNodeClosestInRegion(&ClosestNode, Region, SearchCoors, GraphType, &ClosestDist, bIgnoreSwitchedOff,
                                    bIgnoreAlreadyFound, bBoatNodes, false);
        }
    }

    return ClosestNode;
}

CNodeAddress CPathFind::FindNthNodeClosestToCoors(CVector SearchCoors, UInt8 GraphType, float CutoffDist,
                                                  bool bIgnoreSwitchedOff, bool bIgnoreBetweenLevels, Int32 N,
                                                  bool bWaterNode, bool bIgnoreInteriors, CNodeAddress *pNMinus1th)
{
    Int32 Region, StartNode, EndNode, Node;
    CNodeAddress NodeFound;

    for (Region = 0; Region < NUM_PATH_MAP_AREAS + NUM_PATH_INTERIOR_AREAS; Region++)
    {
        if (pNodes[Region])
        {
            switch (GraphType)
            {
            case PFGRAPH_CARS:
                StartNode = 0;
                EndNode = NumNodesCarNodes[Region];
                break;
            case PFGRAPH_PEDS:
                StartNode = NumNodesCarNodes[Region];
                EndNode = NumNodes[Region];
                break;
            }

            for (Node = StartNode; Node < EndNode; Node++)
            {
                CPathNode *pNode = &pNodes[Region][Node];
                pNode->AlreadyFound = false;
            }
        }
    }

    while (N > 0)
    {
        NodeFound = FindNodeClosestToCoors(SearchCoors, GraphType, CutoffDist, bIgnoreSwitchedOff, false, true,
                                           bWaterNode, bIgnoreInteriors);
        if (pNMinus1th)
        {
            *pNMinus1th = NodeFound;
        }
        if (NodeFound.IsEmpty())
        {
            return NodeFound;
        }
        else
        {
            FindNodePointer(NodeFound)->AlreadyFound = true;
        }
        N--;
    }

    return FindNodeClosestToCoors(SearchCoors, GraphType, CutoffDist, bIgnoreSwitchedOff, false, true, bWaterNode,
                                  false);
}

void CPathFind::Find2NodesForCarCreation(CVector SearchCoors, CNodeAddress *ClosestNode, CNodeAddress *OtherNode,
                                         bool bIgnoreSwitchedOff)
{
    CNodeAddress aNodes[4];

    RecordNodesClosestToCoors(SearchCoors, PFGRAPH_CARS, 4, aNodes, PF_UNLIMITED_DIST, bIgnoreSwitchedOff, false, false,
                              true);

    if (aNodes[0].IsEmpty())
    {
        ClosestNode->SetEmpty();
        OtherNode->SetEmpty();
        return;
    }

    *ClosestNode = aNodes[0];

    for (Int32 C = 1; C < 4; C++)
    {
        if (!aNodes[C].IsEmpty())
        {
            // *ClosestNode, not aNodes[0]: the original reloads ThePaths from the GOT in each unrolled copy (a load
            // through a pointer argument isn't hoisted out of the loop, so the GEPs stay per iteration).
            if (!These2NodesAreAdjacent(*ClosestNode, aNodes[C]))
            {
                *OtherNode = aNodes[C];
                return;
            }
        }
    }
}

bool CPathFind::These2NodesAreAdjacent(CNodeAddress Node1, CNodeAddress Node2)
{
    CPathNode *pNode = ThePaths.FindNodePointer(Node1);

    for (Int32 Neighbour = 0; Neighbour < pNode->NumberAdjNodes; Neighbour++)
    {
        if (ThePaths.pAdjacentNodes[Node1.GetRegion()][pNode->IndexAdjacentNodes + Neighbour] == Node2)
        {
            return true;
        }
    }
    return false;
}

void CPathFind::RecordNodesClosestToCoors(CVector SearchCoors, UInt8 GraphType, Int32 NoOfNodes,
                                          CNodeAddress *ClosestNodes, float CutoffDist, bool bIgnoreSwitchedOff,
                                          bool bIgnoreBetweenLevels, bool bWaterNode, bool bIgnoreInteriors)
{
    Int32 Region, StartNode, EndNode, Node;
    CNodeAddress NodeFound;

    for (Region = 0; Region < NUM_PATH_MAP_AREAS + NUM_PATH_INTERIOR_AREAS; Region++)
    {
        if (pNodes[Region])
        {
            switch (GraphType)
            {
            case PFGRAPH_CARS:
                StartNode = 0;
                EndNode = NumNodesCarNodes[Region];
                break;
            case PFGRAPH_PEDS:
                StartNode = NumNodesCarNodes[Region];
                EndNode = NumNodes[Region];
                break;
            }

            for (Node = StartNode; Node < EndNode; Node++)
            {
                pNodes[Region][Node].AlreadyFound = false;
            }
        }
    }

    // N counts down (the line table: `while (N > 0)`'s `>` at 4020:11, the store's `=` at 4031:32 after the 27
    // characters of `ClosestNodes[NoOfNodes - N]`; the DWARF's N is const 4 then 3 in Find2NodesForCarCreation).
    // The empty branch could equally be `break;` or `N = 0;` (same code and DWARF).
    Int32 N = NoOfNodes;
    while (N > 0)
    {
        NodeFound = FindNodeClosestToCoors(SearchCoors, GraphType, CutoffDist, bIgnoreSwitchedOff, false, true,
                                           bWaterNode, bIgnoreInteriors);
        if (NodeFound.IsEmpty())
        {
            return;
        }
        else
        {
            FindNodePointer(NodeFound)->AlreadyFound = true;
            ClosestNodes[NoOfNodes - N] = NodeFound;
            N--;
        }
    }
}

Int32 CPathFind::RecordNodesInCircle(const CVector &Centre, const float Radius, UInt8 GraphType, Int32 NoOfNodes,
                                     CNodeAddress *Nodes, bool bIgnoreSwitchedOff, bool bIgnoreBetweenLevels,
                                     bool bIgnoreAlreadyFound, bool bBoatNodes, bool bIgnoreInteriors)
{
    Int32 Region, ClosestNode = 0, Node;
    float ClosestDist = 10000.0f;  // DWARF: ClosestNode const 0, ClosestDist 10000.0f, both unused
    Int32 StartNode, EndNode;
    Int32 iNoOfNodes = 0;

    for (Region = 0; Region < NUM_PATH_MAP_AREAS + NUM_PATH_INTERIOR_AREAS; Region++)
    {
        if (pNodes[Region])
        {
            switch (GraphType)
            {
            case PFGRAPH_CARS:
                StartNode = 0;
                EndNode = NumNodesCarNodes[Region];
                break;
            case PFGRAPH_PEDS:
                StartNode = NumNodesCarNodes[Region];
                EndNode = NumNodes[Region];
                break;
            }

            const float fRadiusSquared = Radius * Radius;

            for (Node = StartNode; Node < EndNode; Node++)
            {
                CPathNode *pNode = &pNodes[Region][Node];

                if ((!bIgnoreSwitchedOff || !pNode->SwitchedOff) && (!bIgnoreAlreadyFound || !pNode->AlreadyFound) &&
                    bBoatNodes == pNode->WaterNode)
                {
                    const CVector vNodePos = pNode->GetCoors();
                    const CVector vDiff = Centre - vNodePos;
                    const float fDistanceSquared = vDiff.MagnitudeSqr();

                    if (fDistanceSquared < fRadiusSquared)
                    {
                        // the increment on its own line (the line table: Set at 4086, the add at 4087); in one
                        // statement arm64 allocates the count to w8 instead of the return register
                        Nodes[iNoOfNodes].Set(Region, Node);
                        iNoOfNodes++;
                    }
                    if (iNoOfNodes == NoOfNodes)
                        return iNoOfNodes;
                }
            }
        }
    }

    return iNoOfNodes;
}

CNodeAddress CPathFind::FindNodeClosestToCoorsFavourDirection(CVector SearchCoors, UInt8 GraphType, float DirX,
                                                              float DirY)
{
    Int32 Region, Node;
    float ClosestDist, ThisDist;
    Int32 StartNode, EndNode;
    float DiffX, DiffY, Length;
    CNodeAddress ClosestNode;

    Length = CMaths::Sqrt(DirX * DirX + DirY * DirY);
    if (Length != 0.0f)
    {
        DirX /= Length;
        DirY /= Length;
    }
    else
    {
        DirX = 1.0f;
    }

    ClosestDist = 10000.0f;

    for (Region = 0; Region < NUM_PATH_MAP_AREAS + NUM_PATH_INTERIOR_AREAS; Region++)
    {
        if (pNodes[Region])
        {
            switch (GraphType)
            {
            case PFGRAPH_CARS:
                StartNode = 0;
                EndNode = NumNodesCarNodes[Region];
                break;
            case PFGRAPH_PEDS:
                StartNode = NumNodesCarNodes[Region];
                EndNode = NumNodes[Region];
                break;
            }

            for (Node = StartNode; Node < EndNode; Node++)
            {
                CPathNode *pNode = &pNodes[Region][Node];

                DiffX = pNode->GetCoors().x - SearchCoors.x;
                DiffY = pNode->GetCoors().y - SearchCoors.y;
                ThisDist =
                    CMaths::Abs(DiffX) + CMaths::Abs(DiffY) + CMaths::Abs(pNode->GetCoors().z - SearchCoors.z) * 3.0f;

                if (ThisDist < ClosestDist)
                {
                    Length = CMaths::Sqrt(DiffX * DiffX + DiffY * DiffY);
                    if (Length != 0.0f)
                    {
                        DiffX /= Length;
                        DiffY /= Length;
                    }
                    else
                    {
                        DiffX = 1.0f;
                    }

                    ThisDist += (DirX * DiffX + DirY * DiffY - 1.0f) * -20.0f;

                    if (ThisDist < ClosestDist)
                    {
                        ClosestDist = ThisDist;
                        ClosestNode.Set(Region, Node);
                    }
                }
            }
        }
    }

    return ClosestNode;
}

void CPathFind::FindNodePairClosestToCoors(CVector SearchCoors, UInt8 GraphType, CNodeAddress *pNode1,
                                           CNodeAddress *pNode2, float *pOrientation, float MinDistApart,
                                           float CutoffDistForNodeSearch, bool bIgnoreSwitchedOff,
                                           bool bIgnoreBetweenLevels, bool bWaterNode)
{
    float ClosestDist, ThisDist, Length;
    Int32 Region, StartNode, EndNode, Node, Neighbour;
    CNodeAddress ClosestNode, ClosestOtherNode, OtherNode;
    CVector Diff;

    ClosestDist = 10000.0f;

    for (Region = 0; Region < NUM_PATH_MAP_AREAS + NUM_PATH_INTERIOR_AREAS; Region++)
    {
        if (pNodes[Region])
        {
            switch (GraphType)
            {
            case PFGRAPH_CARS:
                StartNode = 0;
                EndNode = NumNodesCarNodes[Region];
                break;
            case PFGRAPH_PEDS:
                StartNode = NumNodesCarNodes[Region];
                EndNode = NumNodes[Region];
                break;
            }

            for (Node = StartNode; Node < EndNode; Node++)
            {
                CPathNode *pNode = &pNodes[Region][Node];

                if ((!bIgnoreSwitchedOff || !pNode->SwitchedOff) && bWaterNode == pNode->WaterNode)
                {
                    ThisDist = CMaths::Abs(pNode->GetCoors().x - SearchCoors.x) +
                               CMaths::Abs(pNode->GetCoors().y - SearchCoors.y) +
                               CMaths::Abs(pNode->GetCoors().z - SearchCoors.z) * 3.0f;
                    if (ThisDist < ClosestDist)
                    {
                        for (Neighbour = 0; Neighbour < pNode->NumberAdjNodes; Neighbour++)
                        {
                            OtherNode = pAdjacentNodes[Region][pNode->IndexAdjacentNodes + Neighbour];
                            if (IsRegionLoaded(OtherNode))
                            {
                                CPathNode *pOtherNode = &pNodes[OtherNode.GetRegion()][OtherNode.GetIndex()];

                                if ((!bIgnoreSwitchedOff || !pOtherNode->SwitchedOff) &&
                                    bWaterNode == pOtherNode->WaterNode)
                                {
                                    if ((pNode->GetCoors() - pOtherNode->GetCoors()).Magnitude() > MinDistApart)
                                    {
                                        ClosestDist = ThisDist;
                                        ClosestNode.Set(Region, Node);
                                        ClosestOtherNode = OtherNode;
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    if (ClosestDist < CutoffDistForNodeSearch)
    {
        *pNode1 = ClosestNode;
        *pNode2 = ClosestOtherNode;
        CPathNode *pNodeClosest = &pNodes[ClosestNode.GetRegion()][ClosestNode.GetIndex()];
        CPathNode *pNodeClosestOther = &pNodes[ClosestOtherNode.GetRegion()][ClosestOtherNode.GetIndex()];
        Diff = pNodeClosest->GetCoors() - pNodeClosestOther->GetCoors();
        Diff.z = 0.0f;
        Diff.Normalise();
        *pOrientation = CMaths::ATan2(-Diff.x, Diff.y) * 180.0f / PI;
    }
    else
    {
        pNode1->SetEmpty();
        pNode2->SetEmpty();
        *pOrientation = 0.0f;
    }
}

float CPathFind::FindNodeOrientationForCarPlacement(CNodeAddress CarNode)
{
    CVector Diff;
    CNodeAddress AdjNode;
    Int32 NodeToUse;

    if (!pNodes[CarNode.GetRegion()])
        return 0.0f;

    CPathNode *pNode = &pNodes[CarNode.GetRegion()][CarNode.GetIndex()];

    if (pNode->NumberAdjNodes == 0)
        return 0.0f;

    for (NodeToUse = 0; NodeToUse < pNode->NumberAdjNodes - 1; NodeToUse++)
    {
        CNodeAddress AdjNode = pAdjacentNodes[CarNode.GetRegion()][pNode->IndexAdjacentNodes + NodeToUse];
        CLinkAddress AdjLink = pAdjacentLinks[CarNode.GetRegion()][pNode->IndexAdjacentNodes + NodeToUse];

        if (IsRegionLoaded(AdjLink))
        {
            if (pLinks[AdjLink.GetRegion()][AdjLink.GetIndex()].Node1 == CarNode)
            {
                if (pLinks[AdjLink.GetRegion()][AdjLink.GetIndex()].LanesFro)
                    break;
            }
            else
            {
                if (pLinks[AdjLink.GetRegion()][AdjLink.GetIndex()].LanesTo)
                    break;
            }
        }
    }

    AdjNode = pAdjacentNodes[CarNode.GetRegion()][pNode->IndexAdjacentNodes + NodeToUse];
    if (!pNodes[AdjNode.GetRegion()])
        return 0.0f;

    CPathNode *pAdjNode = &pNodes[AdjNode.GetRegion()][AdjNode.GetIndex()];
    Diff = pAdjNode->GetCoors() - pNode->GetCoors();

    Diff.z = 0.0f;
    Diff.Normalise();

    return CMaths::ATan2(-Diff.x, Diff.y) * 180.0f / PI;
}

float CPathFind::FindNodeOrientationForCarPlacementFacingDestination(CNodeAddress CarNode, float DestX, float DestY,
                                                                     bool bTowardsDest)
{
    return 0.0f;
}

void CPathFind::AllocatePathFindInfoMem()
{
}

void CPathFind::StoreNodeInfoCar(Int16 ObjectNum, Int16 NodeNum, Int8 TypeOfNode, Int8 LinkedTo, Int16 X, Int16 Y,
                                 Int16 Z, float Width, Int8 LanesIn, Int8 LanesOut, bool bSwitchedOff,
                                 bool bBetweenLevels, UInt8 Speed, bool bRoadBlock, bool bWaterNode, UInt8 Density,
                                 UInt8 SpecialFunction)
{
}

void CPathFind::StoreNodeInfoPed(Int16 ObjectNum, Int16 NodeNum, Int8 TypeOfNode, Int8 LinkedTo, Int16 X, Int16 Y,
                                 Int16 Z, float Width, bool OnRoad, UInt8 Density, bool bDontWanderHere,
                                 UInt8 SpecialFunction)
{
}

void CPathFind::StoreDetachedNodeInfoPed(Int32 NodeNumber, Int8 TypeOfNode, Int32 LinkedTo, float X, float Y, float Z,
                                         float Width, bool OnRoad, bool bSwitchedOff, bool bBetweenLevels,
                                         UInt8 Density, bool bDontWanderHere, UInt8 ArgSpecialFunction,
                                         bool bInteriorNode)
{
}

void CPathFind::StoreDetachedNodeInfoCar(Int32 NodeNumber, Int8 TypeOfNode, Int32 LinkedTo, float X, float Y, float Z,
                                         float Width, Int8 LanesIn, Int8 LanesOut, bool bSwitchedOff,
                                         bool bBetweenLevels, UInt8 Speed, bool bRoadBlock, bool bWaterNode,
                                         UInt8 Density, bool bUnderBridge, UInt8 ArgSpecialFunction)
{
}

void CPathFind::RegisterMarker(CVector *pCoors)
{
}

// Follows the road from pFromNode on through pToNode for as long as it doesn't fork (parking and other special nodes
// don't count as a way on): true if it ends.
bool CPathFind::ThisNodeWillLeadIntoADeadEnd(CPathNode *pToNode, CPathNode *pFromNode)
{
    CPathNode *pSuccessFullCandidate;

    while (1)
    {
        pSuccessFullCandidate = NULL;

        for (Int32 Neighbour = 0; Neighbour < pToNode->NumberAdjNodes; Neighbour++)
        {
            CPathNode *pCandidate = NULL;
            CNodeAddress Candidate =
                ThePaths.pAdjacentNodes[pToNode->Address.GetRegion()][pToNode->IndexAdjacentNodes + Neighbour];

            if (IsRegionLoaded(Candidate))
            {
                pCandidate = FindNodePointer(Candidate);
                if (pCandidate != pFromNode)
                {
                    switch (pCandidate->SpecialFunction)
                    {
                    case CPathNode::SPECIAL_PARKING_PARALLEL:
                    case CPathNode::SPECIAL_PARKING_PERPENDICULAR:
                    case CPathNode::SPECIAL_VALET:
                    case CPathNode::SPECIAL_NIGHTCLUB:
                    case CPathNode::SPECIAL_DELIVERIES:
                    case CPathNode::SPECIAL_VALET_UNLOAD:
                    case CPathNode::SPECIAL_NIGHTCLUB_UNLOAD:
                    case CPathNode::SPECIAL_DRIVE_THROUGH:
                    case CPathNode::SPECIAL_DRIVE_THROUGH_WINDOW:
                    case CPathNode::SPECIAL_DELIVERIES_UNLOAD:
                        break;
                    default:
                        if (pSuccessFullCandidate)
                            return false;
                        pSuccessFullCandidate = pCandidate;
                        break;
                    }
                }
            }
        }

        if (pSuccessFullCandidate)
        {
            pFromNode = pToNode;
            pToNode = pSuccessFullCandidate;
        }
        else
        {
            return true;
        }
    }
}

// Switches the car (or ped) nodes in the box off or on, or back to how the map had them, in every loaded region, and
// keeps the box (dropping the ones it contains) so LoadPathFindData switches the regions loaded later.
void CPathFind::SwitchRoadsOffInArea(float MinX, float MaxX, float MinY, float MaxY, float MinZ, float MaxZ,
                                     bool SwitchRoadsOff, bool bCars, bool bBackToOriginal)
{
    Int32 Region;
    Int32 OldSwitch, ClearSwitch;

    for (Region = 0; Region < NUM_PATH_MAP_AREAS; Region++)
    {
        SwitchRoadsOffInAreaForOneRegion(MinX, MaxX, MinY, MaxY, MinZ, MaxZ, SwitchRoadsOff, bCars, Region,
                                         bBackToOriginal);
    }

    for (OldSwitch = 0; OldSwitch < NumNodeSwitches; OldSwitch++)
    {
        if (NodeSwitches[OldSwitch].MinX >= MinX && NodeSwitches[OldSwitch].MinY >= MinY &&
            NodeSwitches[OldSwitch].MinZ >= MinZ && NodeSwitches[OldSwitch].MaxX <= MaxX &&
            NodeSwitches[OldSwitch].MaxY <= MaxY && NodeSwitches[OldSwitch].MaxZ <= MaxZ)
        {
            for (ClearSwitch = OldSwitch; ClearSwitch < NumNodeSwitches - 1; ClearSwitch++)
            {
                // original bug: indexed by OldSwitch, not ClearSwitch, so it copies the same entry every time instead
                // of closing the gap (the list loses the wrong entries)
                NodeSwitches[OldSwitch] = NodeSwitches[OldSwitch + 1];
            }
            NumNodeSwitches--;
            OldSwitch--;
        }
    }

    if (NumNodeSwitches < MAX_NUM_NODE_SWITCHES && !bBackToOriginal)
    {
        NodeSwitches[NumNodeSwitches].MinX = MinX;
        NodeSwitches[NumNodeSwitches].MaxX = MaxX;
        NodeSwitches[NumNodeSwitches].MinY = MinY;
        NodeSwitches[NumNodeSwitches].MaxY = MaxY;
        NodeSwitches[NumNodeSwitches].MinZ = MinZ;
        NodeSwitches[NumNodeSwitches].MaxZ = MaxZ;
        NodeSwitches[NumNodeSwitches].bOff = SwitchRoadsOff;
        NodeSwitches[NumNodeSwitches].bCars = bCars;
        NumNodeSwitches++;
    }
}

// Forgets the switched areas past the first 54, presumably the ones the game sets up before any mission (the number
// is the original's; unconfirmed what it counts).
void CPathFind::TidyUpNodeSwitchesAfterMission()
{
    NumNodeSwitches = MIN(NumNodeSwitches, 54);
}

void CPathFind::SwitchPedRoadsOffInArea(float MinX, float MaxX, float MinY, float MaxY, float MinZ, float MaxZ,
                                        bool SwitchRoadsOff, bool bBackToOriginal)
{
    SwitchRoadsOffInArea(MinX, MaxX, MinY, MaxY, MinZ, MaxZ, SwitchRoadsOff, false, bBackToOriginal);
}

// A node switched in the box carries the change along the road on both sides of it, beyond the box, until a junction
// (a node with more than two neighbours to switch).
void CPathFind::SwitchRoadsOffInAreaForOneRegion(float MinX, float MaxX, float MinY, float MaxY, float MinZ, float MaxZ,
                                                 bool SwitchRoadsOff, bool bCars, Int32 Region, bool bBackToOriginal)
{
    Int32 StartNode, EndNode, Node;

    if (pNodes[Region])
    {
        if (bCars)
        {
            StartNode = 0;
            EndNode = NumNodesCarNodes[Region];
        }
        else
        {
            StartNode = NumNodesCarNodes[Region];
            EndNode = NumNodes[Region];
        }

        for (Node = StartNode; Node < EndNode; Node++)
        {
            CPathNode *pNode = &pNodes[Region][Node];

            if (pNode->GetCoors().x >= MinX && pNode->GetCoors().x <= MaxX && pNode->GetCoors().y >= MinY &&
                pNode->GetCoors().y <= MaxY && pNode->GetCoors().z >= MinZ && pNode->GetCoors().z <= MaxZ)
            {
                if (ThisNodeHasToBeSwitchedOff(pNode))
                {
                    bool bNeedsChanged = false;

                    if (bBackToOriginal)
                    {
                        if (pNode->SwitchedOff != pNode->SwitchedOffOriginal)
                            bNeedsChanged = true;
                    }
                    else
                    {
                        if (pNode->SwitchedOff != SwitchRoadsOff)
                            bNeedsChanged = true;
                    }

                    if (bNeedsChanged)
                    {
                        CPathNode *pNextNodeToBeSwitchedOff1, *pNextNodeToBeSwitchedOff2;

                        SwitchOffNodeAndNeighbours(pNode, &pNextNodeToBeSwitchedOff1, &pNextNodeToBeSwitchedOff2,
                                                   SwitchRoadsOff, bBackToOriginal);

                        CPathNode *pNodeToBeSwitchedOff = pNextNodeToBeSwitchedOff1;
                        while (pNodeToBeSwitchedOff)
                        {
                            SwitchOffNodeAndNeighbours(pNodeToBeSwitchedOff, &pNextNodeToBeSwitchedOff1, NULL,
                                                       SwitchRoadsOff, bBackToOriginal);
                            pNodeToBeSwitchedOff = pNextNodeToBeSwitchedOff1;
                        }

                        pNodeToBeSwitchedOff = pNextNodeToBeSwitchedOff2;
                        while (pNodeToBeSwitchedOff)
                        {
                            SwitchOffNodeAndNeighbours(pNodeToBeSwitchedOff, &pNextNodeToBeSwitchedOff2, NULL,
                                                       SwitchRoadsOff, bBackToOriginal);
                            pNodeToBeSwitchedOff = pNextNodeToBeSwitchedOff2;
                        }
                    }
                }
            }
        }
    }
}

void CPathFind::SwitchRoadsInAngledArea(float X1, float Y1, float Z1, float X2, float Y2, float Z2,
                                        float DistanceFrom1To4, Bool8 bCarNodes, Bool8 bOnOrOff)
{
}

void CPathFind::SwitchOffNodeAndNeighbours(CPathNode *pNode, CPathNode **ppNextNode1, CPathNode **ppNextNode2,
                                           bool bWhatToSwitchTo, bool bBackToOriginal)
{
    Int32 Neighbour;
    CNodeAddress NeighbourNode;

    if (bBackToOriginal)
    {
        pNode->SwitchedOff = pNode->SwitchedOffOriginal;
    }
    else
    {
        pNode->SwitchedOff = bWhatToSwitchTo;
    }

    *ppNextNode1 = NULL;
    if (ppNextNode2)
        *ppNextNode2 = NULL;

    if (CountNeighboursToBeSwitchedOff(pNode) <= 2)
    {
        for (Neighbour = 0; Neighbour < pNode->NumberAdjNodes; Neighbour++)
        {
            NeighbourNode = pAdjacentNodes[pNode->Address.GetRegion()][pNode->IndexAdjacentNodes + Neighbour];
            if (IsRegionLoaded(NeighbourNode))
            {
                CPathNode *pNeighbourNode = FindNodePointer(NeighbourNode);

                if (ThisNodeHasToBeSwitchedOff(pNeighbourNode))
                {
                    bool bNeedsChanged = false;
                    if (bBackToOriginal)
                    {
                        if (pNeighbourNode->SwitchedOff != pNeighbourNode->SwitchedOffOriginal)
                            bNeedsChanged = true;
                    }
                    else
                    {
                        if (pNeighbourNode->SwitchedOff != bWhatToSwitchTo)
                            bNeedsChanged = true;
                    }

                    if (bNeedsChanged && CountNeighboursToBeSwitchedOff(pNeighbourNode) <= 2)
                    {
                        if (*ppNextNode1 == NULL)
                            *ppNextNode1 = pNeighbourNode;
                        else
                            *ppNextNode2 = pNeighbourNode;
                    }
                }
            }
        }
    }
}

Int32 CPathFind::CountNeighboursToBeSwitchedOff(CPathNode *pNode)
{
    Int32 Result = 0;

    for (Int32 Neighbour = 0; Neighbour < pNode->NumberAdjNodes; Neighbour++)
    {
        CNodeAddress NeighbourNode = pAdjacentNodes[pNode->Address.GetRegion()][pNode->IndexAdjacentNodes + Neighbour];

        if (IsRegionLoaded(NeighbourNode))
        {
            CPathNode *pNeighbourNode = FindNodePointer(NeighbourNode);

            if (ThisNodeHasToBeSwitchedOff(pNeighbourNode))
            {
                Result++;
            }
        }
    }

    return Result;
}

bool CPathFind::ThisNodeHasToBeSwitchedOff(CPathNode *pNode)
{
    if (pNode->SpecialFunction == CPathNode::SPECIAL_PARKING_PARALLEL ||
        pNode->SpecialFunction == CPathNode::SPECIAL_PARKING_PERPENDICULAR)
        return false;
    return true;
}

void CPathFind::MarkRoadNodeAsDontWander(float NodeX, float NodeY, float NodeZ)
{
    CNodeAddress Node = FindNodeClosestToCoors(CVector(NodeX, NodeY, NodeZ), PFGRAPH_CARS, PF_UNLIMITED_DIST, false,
                                               false, false, false, false);

    if (!Node.IsEmpty())
    {
        FindNodePointer(Node)->DontWanderHere = true;
    }
}

void CPathFind::UnMarkAllRoadNodesAsDontWander()
{
    for (Int32 Region = 0; Region < NUM_PATH_MAP_AREAS; Region++)
    {
        if (pNodes[Region])
        {
            for (Int32 Node = 0; Node < NumNodesCarNodes[Region]; Node++)
            {
                CPathNode *pNode = &pNodes[Region][Node];
                pNode->DontWanderHere = false;
            }
        }
    }
}

void CPathFind::MarkRoadsBetweenLevelsInArea(float MinX, float MaxX, float MinY, float MaxY, float MinZ, float MaxZ)
{
}

void CPathFind::PedMarkRoadsBetweenLevelsInArea(float MinX, float MaxX, float MinY, float MaxY, float MinZ, float MaxZ)
{
}

void CPathFind::MarkRoadsBetweenLevelsNodeAndNeighbours(Int32 Node)
{
}

bool CPathFind::TestForPedTrafficLight(CNodeAddress Node1, CNodeAddress Node2)
{
    Int16 Neighbours;

    if (!IsRegionLoaded(Node1) || !IsRegionLoaded(Node2))
        return false;

    for (Neighbours = 0; Neighbours < FindNodePointer(Node1)->NumberAdjNodes; Neighbours++)
    {
        if (pAdjacentNodes[Node1.GetRegion()][FindNodePointer(Node1)->IndexAdjacentNodes + Neighbours] == Node2)
        {
            return (pAdjacentNodesFlags[Node1.GetRegion()][FindNodePointer(Node1)->IndexAdjacentNodes + Neighbours] &
                    ANFLAG_TRAFFICLIGHT) != 0;
        }
    }
    return false;
}

bool CAutomobile::HasCarStoppedBecauseOfLight() const
{
    if (GetStatus() == STATUS_SIMPLE || GetStatus() == STATUS_PHYSICS)
    {
        Int32 Neighbours;

        if (ThePaths.IsRegionLoaded(AutoPilot.OldNode) && ThePaths.IsRegionLoaded(AutoPilot.NewNode))
        {
            for (Neighbours = 0; Neighbours < ThePaths.FindNodePointer(AutoPilot.OldNode)->NumberAdjNodes; Neighbours++)
            {
                if (ThePaths
                        .pAdjacentNodes[AutoPilot.OldNode.GetRegion()]
                                       [ThePaths.FindNodePointer(AutoPilot.OldNode)->IndexAdjacentNodes + Neighbours] ==
                    AutoPilot.NewNode)
                {
                    CLinkAddress Link =
                        ThePaths.pAdjacentLinks[AutoPilot.OldNode.GetRegion()]
                                               [ThePaths.FindNodePointer(AutoPilot.OldNode)->IndexAdjacentNodes +
                                                Neighbours];
                    if (ThePaths.IsRegionLoaded(Link) && ThePaths.FindLinkPointer(Link)->TrafficLightsCycle)
                        return true;
                }
            }

            if (!AutoPilot.VeryOldNode.IsEmpty() && ThePaths.IsRegionLoaded(AutoPilot.VeryOldNode))
            {
                for (Neighbours = 0; Neighbours < ThePaths.FindNodePointer(AutoPilot.VeryOldNode)->NumberAdjNodes;
                     Neighbours++)
                {
                    if (ThePaths.pAdjacentNodes[AutoPilot.VeryOldNode.GetRegion()]
                                               [ThePaths.FindNodePointer(AutoPilot.VeryOldNode)->IndexAdjacentNodes +
                                                Neighbours] == AutoPilot.OldNode)
                    {
                        CLinkAddress Link =
                            ThePaths
                                .pAdjacentLinks[AutoPilot.VeryOldNode.GetRegion()]
                                               [ThePaths.FindNodePointer(AutoPilot.VeryOldNode)->IndexAdjacentNodes +
                                                Neighbours];
                        if (ThePaths.IsRegionLoaded(Link) && ThePaths.FindLinkPointer(Link)->TrafficLightsCycle)
                            return true;
                    }
                }
            }
        }
    }
    return false;
}

bool CPathFind::TestCrossesRoad(CNodeAddress Node1, CNodeAddress Node2)
{
    Int16 Neighbours;

    if (!IsRegionLoaded(Node1) || !IsRegionLoaded(Node2))
        return false;

    for (Neighbours = 0; Neighbours < FindNodePointer(Node1)->NumberAdjNodes; Neighbours++)
    {
        if (pAdjacentNodes[Node1.GetRegion()][FindNodePointer(Node1)->IndexAdjacentNodes + Neighbours] == Node2)
        {
            return pAdjacentNodesFlags[Node1.GetRegion()][FindNodePointer(Node1)->IndexAdjacentNodes + Neighbours] &
                   ANFLAG_CROSSESROAD;
        }
    }
    return false;
}

Int32 CPathFind::FindRegionForCoors(float X, float Y)
{
    Int32 ResultX = (X + PATH_MAP_HALF_WIDTH) / PATH_MAP_AREA_SIZE;
    ResultX = MAX(ResultX, 0);
    ResultX = MIN(ResultX, NUM_PATH_MAP_AREA_X - 1);
    Int32 ResultY = (Y + PATH_MAP_HALF_WIDTH) / PATH_MAP_AREA_SIZE;
    ResultY = MAX(ResultY, 0);
    ResultY = MIN(ResultY, NUM_PATH_MAP_AREA_Y - 1);

    return ResultX + ResultY * NUM_PATH_MAP_AREA_X;
}

Int32 CPathFind::FindXRegionForCoors(float X)
{
    Int32 ResultX = (X + PATH_MAP_HALF_WIDTH) / PATH_MAP_AREA_SIZE;
    ResultX = MAX(ResultX, 0);
    ResultX = MIN(ResultX, NUM_PATH_MAP_AREA_X - 1);
    return ResultX;
}

Int32 CPathFind::FindYRegionForCoors(float Y)
{
    Int32 ResultY = (Y + PATH_MAP_HALF_WIDTH) / PATH_MAP_AREA_SIZE;
    ResultY = MAX(ResultY, 0);
    ResultY = MIN(ResultY, NUM_PATH_MAP_AREA_Y - 1);
    return ResultY;
}

float CPathFind::FindXCoorsForRegion(Int32 Region)
{
    return Region * PATH_MAP_AREA_SIZE - PATH_MAP_HALF_WIDTH;
}

float CPathFind::FindYCoorsForRegion(Int32 Region)
{
    return Region * PATH_MAP_AREA_SIZE - PATH_MAP_HALF_WIDTH;
}

void CPathFind::FindStartPointOfRegion(Int32 RegionX, Int32 RegionY, float &ResultX, float &ResultY)
{
    ResultX = RegionX * PATH_MAP_AREA_SIZE - PATH_MAP_HALF_WIDTH;
    ResultY = RegionY * PATH_MAP_AREA_SIZE - PATH_MAP_HALF_WIDTH;
}

void CPathFind::SetLinksBridgeLights(float MinX, float MaxX, float MinY, float MaxY, bool Value)
{
    Int32 Links;

    for (Int32 Region = 0; Region < NUM_PATH_MAP_AREAS; Region++)
    {
        if (pNodes[Region])
        {
            for (Links = 0; Links < NumCarPathLinks[Region]; Links++)
            {
                CCarPathLink *pLink = &pLinks[Region][Links];
                if (pLink->GetCoorsX() > MinX && pLink->GetCoorsX() < MaxX && pLink->GetCoorsY() > MinY &&
                    pLink->GetCoorsY() < MaxY)
                {
                    pLink->BridgeLights = Value;
                }
            }
        }
    }
}

CVector CPathFind::FindNodeCoorsForScript(CNodeAddress Node, bool *pSuccess)
{
    if (Node.IsEmpty() || !IsRegionLoaded(Node))
    {
        if (pSuccess)
        {
            *pSuccess = false;
        }
        return CVector(0.0f, 0.0f, 0.0f);
    }

    if (pSuccess)
    {
        *pSuccess = true;
    }

    CPathNode *pNode = FindNodePointer(Node);

    if (pNode->Width == 0)
    {
        return pNode->GetCoors();
    }

    if (pNode->NumberAdjNodes == 0)
    {
        return pNode->GetCoors();
    }

    // a node with width: beside it, to the right of the way to its first neighbour (taken eastwards)
    {
        CNodeAddress AdjNode;
        CVector2D Dir;
        AdjNode = pAdjacentNodes[Node.GetRegion()][ThePaths.FindNodePointer(Node)->IndexAdjacentNodes];
        if (!IsRegionLoaded(AdjNode))
        {
            return pNode->GetCoors();
        }
        CPathNode *pAdjNode = FindNodePointer(AdjNode);
        Dir.x = pAdjNode->GetCoors().x - pNode->GetCoors().x;
        Dir.y = pAdjNode->GetCoors().y - pNode->GetCoors().y;
        Dir.Normalise();

        if (Dir.x < 0.0f)
        {
            Dir.x = -Dir.x;
            Dir.y = -Dir.y;
        }

        return pNode->GetCoors() + CVector(-Dir.y, Dir.x, 0.0f) * (pNode->Width / 16.0f + 2.7f);
    }
}

CVector CPathFind::FindNodeCoorsForScript(CNodeAddress CurrentNode, CNodeAddress NewNode, float *pOrientation,
                                          bool *pSuccess)
{
    if (CurrentNode.IsEmpty() || NewNode.IsEmpty() || !IsRegionLoaded(CurrentNode) || !IsRegionLoaded(NewNode))
    {
        if (pSuccess)
        {
            *pSuccess = false;
        }
        return CVector(0.0f, 0.0f, 0.0f);
    }

    if (pSuccess)
    {
        *pSuccess = true;
    }

    CPathNode *pCurrentNode = FindNodePointer(CurrentNode);
    CPathNode *pNewNode = FindNodePointer(NewNode);

    *pOrientation = CMaths::ATan2(-(pNewNode->GetCoors().x - pCurrentNode->GetCoors().x),
                                  pNewNode->GetCoors().y - pCurrentNode->GetCoors().y) *
                    180.0f / PI;

    if (pCurrentNode->Width == 0)
    {
        return pCurrentNode->GetCoors();
    }

    {
        CVector Dir;
        Dir.x = pNewNode->GetCoors().x - pCurrentNode->GetCoors().x;
        Dir.y = pNewNode->GetCoors().y - pCurrentNode->GetCoors().y;
        Dir.Normalise();
        return pCurrentNode->GetCoors() + CVector(Dir.y, -Dir.x, 0.0f) * (pCurrentNode->Width / 16.0f + 2.7f);
    }
}

void CPathFind::Shutdown()
{
    for (Int32 RegionX = 0; RegionX < NUM_PATH_MAP_AREA_X; RegionX++)
    {
        for (Int32 RegionY = 0; RegionY < NUM_PATH_MAP_AREA_Y; RegionY++)
        {
            Int32 RegionIndex = RegionX + RegionY * NUM_PATH_MAP_AREA_X;
            if (pNodes[RegionIndex])
            {
                CStreaming::RemovePathRegion(RegionIndex);
            }
        }
    }
}

CVector CPathFind::TakeWidthIntoAccountForWandering(CNodeAddress Node, UInt16 RandomSeed)
{
    // the line table: the `||` at 6002:21, the two offsets at depth 1 after the early return
    if (Node.IsEmpty() || !IsRegionLoaded(Node))
        return CVector(0.0f, 0.0f, 0.0f);

    CPathNode *pNode = FindNodePointer(Node);

    CVector Result = pNode->GetCoors();
    Result.x += (((Int16)RandomSeed & 15) - 7) * pNode->Width * PF_NODE_RANDOM_OFFSET;
    Result.y += ((((Int16)RandomSeed >> 4) & 15) - 7) * pNode->Width * PF_NODE_RANDOM_OFFSET;
    return Result;
}

void CPathFind::TakeWidthIntoAccountForCoors(CNodeAddress Node1, CNodeAddress Node2, UInt16 RandomSeed, float *pX,
                                             float *pY)
{
    if (Node1.IsEmpty() || Node2.IsEmpty() || !IsRegionLoaded(Node1) || !IsRegionLoaded(Node2))
        return;

    CPathNode *pNode1 = FindNodePointer(Node1);
    CPathNode *pNode2 = FindNodePointer(Node2);

    *pX += (((Int16)RandomSeed & 15) - 7) * MIN(pNode1->Width, pNode2->Width) * PF_NODE_RANDOM_OFFSET;
    *pY += ((((Int16)RandomSeed >> 4) & 15) - 7) * MIN(pNode1->Width, pNode2->Width) * PF_NODE_RANDOM_OFFSET;
}

float CCarPathLink::OneWayLaneOffset()
{
    if (LanesTo == 0)
        return 0.5f - LanesFro * 0.5f;
    if (LanesFro == 0)
        return 0.5f - LanesTo * 0.5f;
    return Width / 86.4f + 0.5f;
}

UInt8 ToBeStreamed[NUM_PATH_MAP_AREA_X][NUM_PATH_MAP_AREA_Y];
UInt8 ToBeStreamedForScript[NUM_PATH_MAP_AREA_X][NUM_PATH_MAP_AREA_Y];

void CPathFind::MarkRegionsForCoors(CVector Coors, float Range)
{
    Int32 MinRegionX = FindXRegionForCoors(Coors.x - Range);
    Int32 MaxRegionX = FindXRegionForCoors(Coors.x + Range);
    Int32 MinRegionY = FindXRegionForCoors(Coors.y - Range);  // FindXRegionForCoors in the original too (same sum)
    Int32 MaxRegionY = FindYRegionForCoors(Coors.y + Range);

    for (Int32 RegionX = MinRegionX; RegionX <= MaxRegionX; RegionX++)
    {
        for (Int32 RegionY = MinRegionY; RegionY <= MaxRegionY; RegionY++)
        {
            ToBeStreamed[RegionX][RegionY] = true;
        }
    }
}

static bool gNeedExtraPaths;
static CVector gPathPosn;

void CPathFind::SetPathsNeededAtPosition(const CVector &posn)
{
    gPathPosn = posn;
    gNeedExtraPaths = true;
}

// Every half second (or when forced, or asked for paths elsewhere): the regions near the player, the requested
// position, mission vehicles and the script's requested area are wanted; the others are thrown out. The original's
// shape, from its DWARF and line table: everything in the time test's block (RegionY and RegionX declared there,
// line 6097), the two arrays cleared by nested loops (the stores at 6103:36 and 6104:45, depth 4).
void CPathFind::UpdateStreaming(bool bForceLoad)
{
    if (bForceLoad || gNeedExtraPaths ||
        (CTimer::GetTimeInMilliseconds() & ~511) != (CTimer::GetPreviousTimeInMilliseconds() & ~511))
    {
        Int32 RegionY, RegionX;

        for (RegionX = 0; RegionX < NUM_PATH_MAP_AREA_X; RegionX++)
        {
            for (RegionY = 0; RegionY < NUM_PATH_MAP_AREA_Y; RegionY++)
            {
                ToBeStreamed[RegionX][RegionY] = false;
                ToBeStreamedForScript[RegionX][RegionY] = false;
            }
        }

        if (FindPlayerPed(-1))
        {
            MarkRegionsForCoors(FindPlayerCoors(-1), PF_REGIONS_RADIUS_PLAYER);
        }

        if (gNeedExtraPaths)
        {
            MarkRegionsForCoors(gPathPosn, PF_REGIONS_RADIUS);
            gNeedExtraPaths = false;
        }

        CVehiclePool &VehPool = CPools::GetVehiclePool();
        CVehicle *pVehicle;
        int32 i = VehPool.GetSize();
        while (i--)
        {
            pVehicle = VehPool.GetSlot(i);
            if (pVehicle)
            {
                if (pVehicle->GetVehicleType() != VEHICLE_TYPE_HELI &&
                    pVehicle->GetVehicleType() != VEHICLE_TYPE_PLANE &&
                    pVehicle->GetVehicleType() != VEHICLE_TYPE_BOAT &&
                    pVehicle->GetVehicleType() != VEHICLE_TYPE_TRAIN &&
                    pVehicle->GetVehicleType() != VEHICLE_TYPE_FAKE_PLANE)
                {
                    if (pVehicle->GetVehicleCreatedBy() == MISSION_VEHICLE)
                    {
                        MarkRegionsForCoors(pVehicle->GetPosition(), PF_REGIONS_RADIUS);
                    }
                }
            }
        }

        Int32 NumRegionsToBeLoaded = 0;  // unused (the DWARF's const 0)

        if (bActiveRequestForRegions)
        {
            Int32 MinRegionX = FindXRegionForCoors(RequestMinX);
            Int32 MaxRegionX = FindXRegionForCoors(RequestMaxX);
            Int32 MinRegionY = FindYRegionForCoors(RequestMinY);
            Int32 MaxRegionY = FindYRegionForCoors(RequestMaxY);

            for (RegionX = MinRegionX; RegionX <= MaxRegionX; RegionX++)
            {
                for (RegionY = MinRegionY; RegionY <= MaxRegionY; RegionY++)
                {
                    ToBeStreamed[RegionX][RegionY] = true;
                    ToBeStreamedForScript[RegionX][RegionY] = true;
                }
            }
        }

        for (RegionX = 0; RegionX < NUM_PATH_MAP_AREA_X; RegionX++)
        {
            for (RegionY = 0; RegionY < NUM_PATH_MAP_AREA_Y; RegionY++)
            {
                Int32 RegionIndex = RegionX + RegionY * NUM_PATH_MAP_AREA_X;
                if (ToBeStreamed[RegionX][RegionY])
                {
                    if (!pNodes[RegionIndex])
                    {
                        if (ToBeStreamedForScript[RegionX][RegionY])
                            CStreaming::RequestPathRegion(RegionIndex, STREAMING_MISSION_REQUIRED);
                        else
                            CStreaming::RequestPathRegion(RegionIndex, STREAMING_KEEP_IN_MEMORY);
                    }
                }
                else
                {
                    if (pNodes[RegionIndex])
                    {
                        CStreaming::RemovePathRegion(RegionIndex);
                    }
                }
            }
        }
    }
}

void CPathFind::MakeRequestForNodesToBeLoaded(float MinX, float MaxX, float MinY, float MaxY)
{
    bActiveRequestForRegions = true;
    RequestMinX = MinX;
    RequestMaxX = MaxX;
    RequestMinY = MinY;
    RequestMaxY = MaxY;

    UpdateStreaming(true);
}

void CPathFind::ReleaseRequestedNodes()
{
    bActiveRequestForRegions = false;
}

bool CPathFind::HaveRequestedNodesBeenLoaded()
{
    return AreNodesLoadedForArea(RequestMinX, RequestMaxX, RequestMinY, RequestMaxY);
}

bool CPathFind::AreNodesLoadedForArea(float MinX, float MaxX, float MinY, float MaxY)
{
    Int32 BlockXMin, BlockYMin, BlockXMax, BlockYMax, LoopX, LoopY;

    BlockXMin = FindXRegionForCoors(MinX);
    BlockYMin = FindYRegionForCoors(MinY);
    BlockXMax = FindXRegionForCoors(MaxX);
    BlockYMax = FindYRegionForCoors(MaxY);

    for (LoopX = BlockXMin; LoopX <= BlockXMax; LoopX++)
    {
        for (LoopY = BlockYMin; LoopY <= BlockYMax; LoopY++)
        {
            if (!pNodes[LoopX + LoopY * NUM_PATH_MAP_AREA_X])
                return false;
        }
    }
    return true;
}

void CPathFind::LoadSceneForPathNodes(CVector CenterCoors)
{
    Int32 RegionX, RegionY;

    memset(ToBeStreamed, 0, sizeof(ToBeStreamed));

    MarkRegionsForCoors(CenterCoors, PF_REGIONS_RADIUS_PLAYER);

    for (RegionX = 0; RegionX < NUM_PATH_MAP_AREA_X; RegionX++)
    {
        for (RegionY = 0; RegionY < NUM_PATH_MAP_AREA_Y; RegionY++)
        {
            if (ToBeStreamed[RegionX][RegionY])
            {
                Int32 RegionIndex = RegionX + RegionY * NUM_PATH_MAP_AREA_X;

                CStreaming::RequestPathRegion(RegionIndex, 0);
            }
        }
    }
}

bool CPathFind::IsWaterNodeNearby(CVector Coors, float Range)
{
    Int32 Block, Node;

    for (Block = 0; Block < NUM_PATH_MAP_AREAS; Block++)
    {
        if (pNodes[Block])
        {
            for (Node = 0; Node < NumNodesCarNodes[Block]; Node++)
            {
                if (pNodes[Block][Node].WaterNode)
                {
                    if ((Coors - pNodes[Block][Node].GetCoors()).Magnitude2D() < Range)
                    {
                        return true;
                    }
                }
            }
        }
    }
    return false;
}

// An interior's nodes and links as the script gives them, until CompleteNewInterior builds its region. Names ours,
// not the original's (unconfirmed).
#define MAX_NUM_INTERIOR_NODES 64
#define MAX_NUM_INTERIOR_NODE_LINKS 6
#define MAX_NUM_INTERIOR_EXTERIOR_LINKS 8

bool bInteriorBeingBuilt;
UInt32 InteriorIDBeingBuilt;
Int32 NewInteriorSlot;
Int32 NumNodesGiven;
float XCoorGiven[MAX_NUM_INTERIOR_NODES];
float YCoorGiven[MAX_NUM_INTERIOR_NODES];
float ZCoorGiven[MAX_NUM_INTERIOR_NODES];
bool DontWanderGiven[MAX_NUM_INTERIOR_NODES];
Int8 ConnectsToGiven[MAX_NUM_INTERIOR_NODES][MAX_NUM_INTERIOR_NODE_LINKS];  // -1: unused

Int32 NumLinksToExteriorNodes;
Int32 aInteriorNodeLinkedToExterior[MAX_NUM_INTERIOR_EXTERIOR_LINKS];
CNodeAddress aExteriorNodeLinkedTo[MAX_NUM_INTERIOR_EXTERIOR_LINKS];

void CPathFind::StartNewInterior(UInt32 ID)
{
    bInteriorBeingBuilt = true;
    InteriorIDBeingBuilt = ID;
    NumNodesGiven = 0;
    NumLinksToExteriorNodes = 0;

    NewInteriorSlot = 0;
    while (InteriorID[NewInteriorSlot] != PF_NO_INTERIOR)
    {
        NewInteriorSlot++;
    }
}

CNodeAddress CPathFind::AddNodeToNewInterior(float X, float Y, float Z, bool bDontWander, Int8 ConnectsTo1,
                                             Int8 ConnectsTo2, Int8 ConnectsTo3, Int8 ConnectsTo4, Int8 ConnectsTo5,
                                             Int8 ConnectsTo6)
{
    XCoorGiven[NumNodesGiven] = X;
    YCoorGiven[NumNodesGiven] = Y;
    ZCoorGiven[NumNodesGiven] = Z;
    DontWanderGiven[NumNodesGiven] = bDontWander;
    ConnectsToGiven[NumNodesGiven][0] = ConnectsTo1;
    ConnectsToGiven[NumNodesGiven][1] = ConnectsTo2;
    ConnectsToGiven[NumNodesGiven][2] = ConnectsTo3;
    ConnectsToGiven[NumNodesGiven][3] = ConnectsTo4;
    ConnectsToGiven[NumNodesGiven][4] = ConnectsTo5;
    ConnectsToGiven[NumNodesGiven][5] = ConnectsTo6;

    CNodeAddress ReturnVal;
    ReturnVal.Set(NewInteriorSlot + NUM_PATH_MAP_AREAS, NumNodesGiven);

    NumNodesGiven++;
    return ReturnVal;
}

void CPathFind::AddInteriorLink(Int32 Node1, Int32 Node2)
{
    Int32 FreeLink;

    // The slot is tested before the bound (reading ConnectsToGiven[Node1][6] when all six are used): with the bound
    // first, LoopRotate rotates and unrolls the loops where the original's stay unrotated.
    FreeLink = 0;
    while (ConnectsToGiven[Node1][FreeLink] >= 0 && FreeLink < MAX_NUM_INTERIOR_NODE_LINKS)
    {
        FreeLink++;
    }
    ConnectsToGiven[Node1][FreeLink] = Node2;

    FreeLink = 0;
    while (ConnectsToGiven[Node2][FreeLink] >= 0 && FreeLink < MAX_NUM_INTERIOR_NODE_LINKS)
    {
        FreeLink++;
    }
    ConnectsToGiven[Node2][FreeLink] = Node1;
}

void CPathFind::AddInteriorLinkToExternalNode(Int32 Node, CNodeAddress ExternalNode)
{
    aInteriorNodeLinkedToExterior[NumLinksToExteriorNodes] = Node;
    aExteriorNodeLinkedTo[NumLinksToExteriorNodes] = ExternalNode;

    NumLinksToExteriorNodes++;
}

void CPathFind::RemoveInteriorLinks(Int32 Node)
{
    Int32 TestNode, Link;

    for (TestNode = 0; TestNode < NumNodesGiven; TestNode++)
    {
        for (Link = 0; Link < MAX_NUM_INTERIOR_NODE_LINKS; Link++)
        {
            if (TestNode == Node || ConnectsToGiven[TestNode][Link] == Node)
            {
                ConnectsToGiven[TestNode][Link] = -1;
            }
        }
    }
}

CNodeAddress CPathFind::FindNearestExteriorNodeToInteriorNode(Int32 Node)
{
    CNodeAddress NearestWorldNode =
        ThePaths.FindNodeClosestToCoors(CVector(XCoorGiven[Node], YCoorGiven[Node], ZCoorGiven[Node]), PFGRAPH_PEDS,
                                        3.0f, false, false, false, false, true);

    return NearestWorldNode;
}

void MakeSureLinkExists(Int8 Node, Int8 LinkedTo)
{
    Int32 C;

    for (C = 0; C < MAX_NUM_INTERIOR_NODE_LINKS; C++)
    {
        if (ConnectsToGiven[LinkedTo][C] == Node)
            return;
    }

    for (C = 0; C < MAX_NUM_INTERIOR_NODE_LINKS; C++)
    {
        if (ConnectsToGiven[LinkedTo][C] < 0)
        {
            ConnectsToGiven[LinkedTo][C] = Node;
            return;
        }
    }
}

void SetOneAdjacentNodeForThisNode(Int32 Region, Int8 Node, Int32 AdjRegion, Int32 AdjNode, Int32 FreeSlot,
                                   Int32 &CurrentAdjacentNode)
{
    ThePaths.pAdjacentNodes[FreeSlot + NUM_PATH_MAP_AREAS][CurrentAdjacentNode].Set(AdjRegion, AdjNode);
    ThePaths.pAdjacentNodesDist[FreeSlot + NUM_PATH_MAP_AREAS][CurrentAdjacentNode] = MAX(
        1,
        (UInt8)MIN(
            255.0f,
            (ThePaths.pNodes[Region][Node].GetCoors() - ThePaths.pNodes[AdjRegion][AdjNode].GetCoors()).Magnitude()));
    ThePaths.pAdjacentNodesFlags[FreeSlot + NUM_PATH_MAP_AREAS][CurrentAdjacentNode] = 0;
    ThePaths.pNodes[FreeSlot + NUM_PATH_MAP_AREAS][Node].NumberAdjNodes++;
    CurrentAdjacentNode++;
}

void CPathFind::CompleteNewInterior(CNodeAddress *pNearestExteriorNode)
{
    Int32 TotalAdjacentNodes, Node, C, CurrentAdjacentNode;

    if (pNearestExteriorNode)
    {
        pNearestExteriorNode->SetEmpty();
    }

    if (NumNodesGiven == 0)
    {
        bInteriorBeingBuilt = false;
        return;
    }

    UInt8 InteriorGroup = NewInteriorSlot + 100;
    if (NumLinksToExteriorNodes > 0)
    {
        CPathNode *pNode = FindNodePointer(aExteriorNodeLinkedTo[0]);
        InteriorGroup = pNode->Group;
    }

    InteriorID[NewInteriorSlot] = InteriorIDBeingBuilt;

    pNodes[NewInteriorSlot + NUM_PATH_MAP_AREAS] = (CPathNode *)CMemoryMgr::Malloc(NumNodesGiven * sizeof(CPathNode));

    for (Node = 0; Node < NumNodesGiven; Node++)
    {
        pNodes[NewInteriorSlot + NUM_PATH_MAP_AREAS][Node].SetCoors(XCoorGiven[Node], YCoorGiven[Node],
                                                                    ZCoorGiven[Node]);
        pNodes[NewInteriorSlot + NUM_PATH_MAP_AREAS][Node].Address.Set(NewInteriorSlot + NUM_PATH_MAP_AREAS, Node);
        pNodes[NewInteriorSlot + NUM_PATH_MAP_AREAS][Node].Width = 0;
        pNodes[NewInteriorSlot + NUM_PATH_MAP_AREAS][Node].Group = InteriorGroup;
        pNodes[NewInteriorSlot + NUM_PATH_MAP_AREAS][Node].OnDeadEnd = false;
        pNodes[NewInteriorSlot + NUM_PATH_MAP_AREAS][Node].SwitchedOff = true;
        pNodes[NewInteriorSlot + NUM_PATH_MAP_AREAS][Node].SwitchedOffOriginal = true;
        pNodes[NewInteriorSlot + NUM_PATH_MAP_AREAS][Node].RoadBlock = false;

        pNodes[NewInteriorSlot + NUM_PATH_MAP_AREAS][Node].WaterNode = false;

        pNodes[NewInteriorSlot + NUM_PATH_MAP_AREAS][Node].AlreadyFound = false;
        pNodes[NewInteriorSlot + NUM_PATH_MAP_AREAS][Node].DontWanderHere = DontWanderGiven[Node];
        pNodes[NewInteriorSlot + NUM_PATH_MAP_AREAS][Node].InteriorNode = true;

        pNodes[NewInteriorSlot + NUM_PATH_MAP_AREAS][Node].Speed = 0;
        pNodes[NewInteriorSlot + NUM_PATH_MAP_AREAS][Node].Density = 15;
        pNodes[NewInteriorSlot + NUM_PATH_MAP_AREAS][Node].SpecialFunction = CPathNode::SPECIAL_NONE;
        pNodes[NewInteriorSlot + NUM_PATH_MAP_AREAS][Node].DistanceToTarget = PF_DISTANCE_UNREACHED;
    }

    for (Node = 0; Node < NumNodesGiven; Node++)
    {
        for (C = 0; C < MAX_NUM_INTERIOR_NODE_LINKS; C++)
        {
            if (ConnectsToGiven[Node][C] >= 0)
            {
                MakeSureLinkExists(Node, ConnectsToGiven[Node][C]);
            }
        }
    }

    TotalAdjacentNodes = 0;
    for (Node = 0; Node < NumNodesGiven; Node++)
    {
        for (C = 0; C < MAX_NUM_INTERIOR_NODE_LINKS; C++)
        {
            if (ConnectsToGiven[Node][C] >= 0)
                TotalAdjacentNodes++;
        }
    }

    pAdjacentNodes[NewInteriorSlot + NUM_PATH_MAP_AREAS] =
        (CNodeAddress *)CMemoryMgr::Malloc((TotalAdjacentNodes + PF_NUM_SPARE_ADJ_NODES) * sizeof(CNodeAddress));
    pAdjacentNodesDist[NewInteriorSlot + NUM_PATH_MAP_AREAS] =
        (UInt8 *)CMemoryMgr::Malloc(TotalAdjacentNodes + PF_NUM_SPARE_ADJ_NODES);
    pAdjacentNodesFlags[NewInteriorSlot + NUM_PATH_MAP_AREAS] =
        (UInt8 *)CMemoryMgr::Malloc(TotalAdjacentNodes + PF_NUM_SPARE_ADJ_NODES);

    CurrentAdjacentNode = 0;
    for (Node = 0; Node < NumNodesGiven; Node++)
    {
        pNodes[NewInteriorSlot + NUM_PATH_MAP_AREAS][Node].IndexAdjacentNodes = CurrentAdjacentNode;
        pNodes[NewInteriorSlot + NUM_PATH_MAP_AREAS][Node].NumberAdjNodes = 0;

        for (C = 0; C < MAX_NUM_INTERIOR_NODE_LINKS; C++)
        {
            if (ConnectsToGiven[Node][C] >= 0)
            {
                SetOneAdjacentNodeForThisNode(NewInteriorSlot + NUM_PATH_MAP_AREAS, Node,
                                              NewInteriorSlot + NUM_PATH_MAP_AREAS, ConnectsToGiven[Node][C],
                                              NewInteriorSlot, CurrentAdjacentNode);
            }
        }
    }

    for (C = TotalAdjacentNodes; C < TotalAdjacentNodes + PF_NUM_SPARE_ADJ_NODES; C++)
    {
        pAdjacentNodes[NewInteriorSlot + NUM_PATH_MAP_AREAS][C].SetEmpty();
    }

    NumNodes[NewInteriorSlot + NUM_PATH_MAP_AREAS] = NumNodesGiven;
    NumNodesCarNodes[NewInteriorSlot + NUM_PATH_MAP_AREAS] = 0;
    NumNodesPedNodes[NewInteriorSlot + NUM_PATH_MAP_AREAS] = NumNodesGiven;
    NumCarPathLinks[NewInteriorSlot + NUM_PATH_MAP_AREAS] = 0;
    NumAdjNodesOnList[NewInteriorSlot + NUM_PATH_MAP_AREAS] = TotalAdjacentNodes;

    for (C = 0; C < NumLinksToExteriorNodes; C++)
    {
        CNodeAddress Temp;
        Temp.Set(NewInteriorSlot + NUM_PATH_MAP_AREAS, aInteriorNodeLinkedToExterior[C]);
        AddDynamicLinkBetween2Nodes(Temp, aExteriorNodeLinkedTo[C]);
    }

    bInteriorBeingBuilt = false;
}

void CPathFind::AddDynamicLinkBetween2Nodes(CNodeAddress NodeAddress1, CNodeAddress NodeAddress2)
{
    AddDynamicLinkBetween2Nodes_For1Node(NodeAddress1, NodeAddress2);
    AddDynamicLinkBetween2Nodes_For1Node(NodeAddress2, NodeAddress1);
}

void CPathFind::AddDynamicLinkBetween2Nodes_For1Node(CNodeAddress Node, CNodeAddress LinkedToNode)
{
    CPathNode *pNode = &pNodes[Node.GetRegion()][Node.GetIndex()];
    Int32 Region = Node.GetRegion();
    Int32 FromIndex, ToIndex;

    if (pNode->IndexAdjacentNodes < NumAdjNodesOnList[Region])
    {
        // FreeBlock counts blocks of 12: the original's FreeBlock has no DWARF location (LSR replaced its {0,+,1}
        // phi with one {NumAdj,+,12} IV whose increment has the while's line), and the copy loop starts its index
        // IV from that IV minus 12. Searching by index (FreeBlock += 12) leaves the phi for the copy loop's LSR to
        // reuse (two IVs, 614 bytes).
        Int32 FreeBlock = 0;

        while (!pAdjacentNodes[Region][NumAdjNodesOnList[Region] + FreeBlock * PF_DYNAMIC_LINK_BLOCK_SIZE].IsEmpty())
        {
            FreeBlock++;
        }

        FromIndex = pNode->IndexAdjacentNodes;
        ToIndex = NumAdjNodesOnList[Region] + FreeBlock * PF_DYNAMIC_LINK_BLOCK_SIZE;

        for (Int32 C = 0; C < pNode->NumberAdjNodes; C++)
        {
            pAdjacentNodes[Region][ToIndex + C] = pAdjacentNodes[Region][FromIndex + C];
            pAdjacentNodesDist[Region][ToIndex + C] = pAdjacentNodesDist[Region][FromIndex + C];
            pAdjacentNodesFlags[Region][ToIndex + C] = pAdjacentNodesFlags[Region][FromIndex + C];
        }

        if (Region < NUM_PATH_MAP_AREAS)
        {
            for (Int32 k = 0; k < MAX_NUM_DYNAMIC_LINKS; k++)
            {
                if (OldAdjNodeIndex[Region][k] < 0)
                {
                    OldAdjNodeIndex[Region][k] = pNode->IndexAdjacentNodes;
                    NewAdjNodeIndex[Region][k] = ToIndex;
                    break;
                }
            }
        }
    }
    else
    {
        ToIndex = pNode->IndexAdjacentNodes;
    }

    pAdjacentNodes[Region][ToIndex + pNode->NumberAdjNodes] = LinkedToNode;
    pAdjacentNodesDist[Region][ToIndex + pNode->NumberAdjNodes] = 5;
    pAdjacentNodesFlags[Region][ToIndex + pNode->NumberAdjNodes] = 0;

    pNode->NumberAdjNodes++;
    pNode->IndexAdjacentNodes = ToIndex;
}

void CPathFind::RemoveInterior(UInt32 ID)
{
    Int32 Slot;

    for (Slot = 0; Slot < NUM_PATH_INTERIOR_AREAS; Slot++)
    {
        if (InteriorID[Slot] == ID)
        {
            InteriorID[Slot] = -1;

            for (Int32 Region = 0; Region < NUM_PATH_MAP_AREAS; Region++)
            {
                if (pNodes[Region])
                {
                    for (Int32 Node = NumNodesCarNodes[Region]; Node < NumNodes[Region]; Node++)
                    {
                        CPathNode *pNode = &pNodes[Region][Node];

                        if (pNode->IndexAdjacentNodes >= NumAdjNodesOnList[Region])
                        {
                            bool bRemovedOne = false;
                            bool bStillOneLeft = false;

                            for (Int32 C = 0; C < pNode->NumberAdjNodes; C++)
                            {
                                CNodeAddress TestNode = pAdjacentNodes[Region][pNode->IndexAdjacentNodes + C];

                                if (TestNode.GetRegion() == Slot + NUM_PATH_MAP_AREAS)
                                {
                                    // the original shifts the region pointers, not the region's adjacent nodes
                                    for (Int32 Clear = C; Clear < pNode->NumberAdjNodes - 1; Clear++)
                                    {
                                        pAdjacentNodes[pNode->IndexAdjacentNodes + Clear] =
                                            pAdjacentNodes[pNode->IndexAdjacentNodes + Clear + 1];
                                    }
                                    pNode->NumberAdjNodes--;
                                    C--;
                                    bRemovedOne = true;
                                }
                                else if (TestNode.GetRegion() >= NUM_PATH_MAP_AREAS)
                                {
                                    bStillOneLeft = true;
                                }
                            }

                            if (bRemovedOne && !bStillOneLeft)
                            {
                                for (Int32 k = 0; k < PF_DYNAMIC_LINK_BLOCK_SIZE; k++)
                                {
                                    pAdjacentNodes[Region][pNode->IndexAdjacentNodes + k].SetEmpty();
                                }

                                for (Int32 k = 0; k < MAX_NUM_DYNAMIC_LINKS; k++)
                                {
                                    if (NewAdjNodeIndex[Region][k] == pNode->IndexAdjacentNodes)
                                    {
                                        pNode->IndexAdjacentNodes = OldAdjNodeIndex[Region][k];
                                        OldAdjNodeIndex[Region][k] = -1;
                                        NewAdjNodeIndex[Region][k] = -1;
                                        break;
                                    }
                                }
                            }
                        }
                    }
                }
            }

            CMemoryMgr::Free(pNodes[Slot + NUM_PATH_MAP_AREAS]);
            pNodes[Slot + NUM_PATH_MAP_AREAS] = NULL;

            CMemoryMgr::Free(pAdjacentNodes[Slot + NUM_PATH_MAP_AREAS]);
            pAdjacentNodes[Slot + NUM_PATH_MAP_AREAS] = NULL;

            CMemoryMgr::Free(pAdjacentNodesDist[Slot + NUM_PATH_MAP_AREAS]);
            pAdjacentNodesDist[Slot + NUM_PATH_MAP_AREAS] = NULL;

            CMemoryMgr::Free(pAdjacentNodesFlags[Slot + NUM_PATH_MAP_AREAS]);
            pAdjacentNodesFlags[Slot + NUM_PATH_MAP_AREAS] = NULL;

            NumNodes[Slot + NUM_PATH_MAP_AREAS] = 0;
            NumNodesCarNodes[Slot + NUM_PATH_MAP_AREAS] = 0;
            NumNodesPedNodes[Slot + NUM_PATH_MAP_AREAS] = 0;
            NumCarPathLinks[Slot + NUM_PATH_MAP_AREAS] = 0;
            NumAdjNodesOnList[Slot + NUM_PATH_MAP_AREAS] = 0;
        }
    }
}

CNodeAddress CPathFind::ReturnInteriorNodeIndex(UInt32 ID, Int32 Index)
{
    Int32 Slot;
    CNodeAddress Node;

    for (Slot = 0; Slot < NUM_PATH_INTERIOR_AREAS; Slot++)
    {
        if (InteriorID[Slot] == ID)
        {
            Node.Set(NUM_PATH_MAP_AREAS + Slot, Index);
            return Node;
        }
    }

    return Node;
}

CLinkAddress CPathFind::FindLinkBetweenNodes(CNodeAddress Node1, CNodeAddress Node2)
{
    CLinkAddress ReturnVal;

    if (!IsRegionLoaded(Node1))
        return ReturnVal;
    if (!IsRegionLoaded(Node2))
        return ReturnVal;

    Int32 Link = 0;
    while (ThePaths.pAdjacentNodes[Node1.GetRegion()][ThePaths.FindNodePointer(Node1)->IndexAdjacentNodes + Link] !=
           Node2)
    {
        Link++;
    }

    ReturnVal = ThePaths.pAdjacentLinks[Node1.GetRegion()][ThePaths.FindNodePointer(Node1)->IndexAdjacentNodes + Link];

    return ReturnVal;
}

CVector CPathFind::FindParkingNodeInArea(float MinX, float MaxX, float MinY, float MaxY, float MinZ, float MaxZ)
{
    Int32 Region, Index;
    Int32 StartNode, Node, EndNode;
    static Int32 LookingForIndex = 0;
    CVector Found0, FoundIndex;
    bool bFound0, bFoundIndex;

    Index = 0;
    bFound0 = false;
    bFoundIndex = false;

    for (Region = 0; Region < NUM_PATH_MAP_AREAS; Region++)
    {
        if (pNodes[Region])
        {
            StartNode = 0;
            EndNode = NumNodesCarNodes[Region];

            for (Node = StartNode; Node < EndNode; Node++)
            {
                CPathNode *pNode = &pNodes[Region][Node];

                if (pNode->GetCoors().x > MinX && pNode->GetCoors().x < MaxX && pNode->GetCoors().y > MinY &&
                    pNode->GetCoors().y < MaxY && pNode->GetCoors().z > MinZ && pNode->GetCoors().z < MaxZ &&
                    pNode->SpecialFunction == CPathNode::SPECIAL_PARKING_PERPENDICULAR)
                {
                    if (Index == 0)
                    {
                        Found0 = pNode->GetCoors();
                        bFound0 = true;
                    }
                    if (Index == LookingForIndex)
                    {
                        FoundIndex = pNode->GetCoors();
                        bFoundIndex = true;
                    }
                    Index++;
                }
            }
        }
    }

    LookingForIndex++;
    if (LookingForIndex >= Index)
        LookingForIndex = 0;

    if (bFound0)
    {
        if (bFoundIndex)
            return FoundIndex;
        return Found0;
    }

    return CVector(0.0f, 0.0f, 0.0f);
}
