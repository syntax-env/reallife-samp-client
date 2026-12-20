#include "pedpath.h"
#include "../Collision/ColModel.h"
#include "../Core/Entity.h"
#include "../Core/PtrList.h"
#include "../Core/Sector.h"
#include "../Core/World.h"
#include "../Maths/Maths.h"
#include "../Maths/Vector.h"
#include "../ModelInfo/ModelInfo.h"

// names ours, not the original's (unconfirmed)
#define PEDPATH_NODE_SPACING 0.7f  // metres between the grid's nodes
#define PEDPATH_GRID_SIZE 28.0f  // the grid's side in metres (PEDPATH_GRID_NODES nodes PEDPATH_NODE_SPACING apart)
#define PEDPATH_NUM_DISTANCES 416  // aDistList's buckets, one per distance from the target
#define PEDPATH_MAX_DISTANCE 414  // the last distance searched before giving up
#define PEDPATH_STEP_COST 5  // a step to a side neighbour
#define PEDPATH_DIAGONAL_STEP_COST 7  // a step to a diagonal neighbour
#define PEDPATH_BLOCKADE_MARGIN 0.3f  // added round an entity's bounding box when it blocks nodes

// A route for a ped round vehicles and objects (not with PPFLG_CANJUMPCARS) over a 40x40 grid of 0.7 m cells, centred halfway
// between the two points; the target has to be within 85% of the grid's 28 m. aNodes[x][y]: a node pointer's
// +-40 is the next cell in x and +-1 in y. The search spreads out from the target with a queue bucketed by distance
// (aDistList; a straight step costs 5, a diagonal 7) until it reaches the start, then walks back down the distances
// from the start, writing up to NumNodesRequested points
UInt8 CPedPath::CalcPedRoute(UInt8 Flag, CVector StartCoors, CVector TargetCoors, CVector *pCoorsList,
                             Int16 *pNumNodesGiven, Int16 NumNodesRequested)
{
    CPedPathNode aNodes[PEDPATH_GRID_NODES][PEDPATH_GRID_NODES];
    Int16 CountX, CountY, StartX, StartY, TargetX, TargetY;
    CVector TopLeftPoint, BottomRightPoint;
    CVector Diff, NodeCoors;
    Int16 CurrentDist, C;
    CPedPathNode aDistList[PEDPATH_NUM_DISTANCES];
    CPedPathNode *pStartNode, *pTargetNode, *pCurrentNode, *pNextNode;
    Int32 nLeft, nRight, nTop, nBottom;
    UInt8 Done;
    Int32 LoopX, LoopY;

    *pNumNodesGiven = 0;

    Diff = TargetCoors - StartCoors;

    if (ABS(Diff.x) > PEDPATH_GRID_SIZE * 0.85f || ABS(Diff.y) > PEDPATH_GRID_SIZE * 0.85f ||
        ABS(Diff.z) > PEDPATH_GRID_SIZE * 0.85f)
        return false;

    TopLeftPoint = (StartCoors + TargetCoors) * 0.5f - CVector(14.0f, 14.0f, 0.0f);
    BottomRightPoint = TopLeftPoint + CVector(PEDPATH_GRID_SIZE, PEDPATH_GRID_SIZE, 0.0f);

    StartX = (StartCoors.x - TopLeftPoint.x) / PEDPATH_NODE_SPACING;
    StartY = (StartCoors.y - TopLeftPoint.y) / PEDPATH_NODE_SPACING;
    TargetX = (TargetCoors.x - TopLeftPoint.x) / PEDPATH_NODE_SPACING;
    TargetY = (TargetCoors.y - TopLeftPoint.y) / PEDPATH_NODE_SPACING;

    if (StartX == TargetX && StartY == TargetY)
        return false;

    for (CountX = 0; CountX < PEDPATH_GRID_NODES; CountX++)
    {
        for (CountY = 0; CountY < PEDPATH_GRID_NODES; CountY++)
        {
            aNodes[CountX][CountY].BlockedState = CPedPathNode::BLST_FREE;
            aNodes[CountX][CountY].DistanceToTarget = CPedPathNode::LARGESTPOSSIBLEDISTANCE;
            aNodes[CountX][CountY].X = CountX;
            aNodes[CountX][CountY].Y = CountY;
        }
    }

    CWorld::AdvanceCurrentScanCode();

    nLeft = MAX((Int32)CMaths::Floor(TopLeftPoint.x / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET), 0);
    nTop = MAX((Int32)CMaths::Floor(TopLeftPoint.y / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET), 0);
    nRight =
        MIN((Int32)CMaths::Floor(BottomRightPoint.x / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET), WORLD_MAX_SECTOR_X);
    nBottom =
        MIN((Int32)CMaths::Floor(BottomRightPoint.y / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET), WORLD_MAX_SECTOR_Y);

    if (Flag != PPFLG_CANJUMPCARS)
    {
        for (LoopY = nTop; LoopY <= nBottom; LoopY++)
        {
            for (LoopX = nLeft; LoopX <= nRight; LoopX++)
            {
                CRepeatSector &rsector = CWorld::GetRepeatSector(LoopX, LoopY);
                AddBlockadeSectorList(rsector.GetOverlapVehiclePtrList(), aNodes, &TopLeftPoint);
                AddBlockadeSectorList(rsector.GetOverlapObjectPtrList(), aNodes, &TopLeftPoint);
            }
        }
    }

    for (C = 0; C < PEDPATH_NUM_DISTANCES; C++)
    {
        aDistList[C].pNext = NULL;
        aDistList[C].pPrevious = NULL;
    }

    pStartNode = &aNodes[StartX][StartY];
    pTargetNode = &aNodes[TargetX][TargetY];

    pTargetNode->BlockedState = CPedPathNode::BLST_FREE;

    aDistList[0].pNext = pTargetNode;
    pTargetNode->DistanceToTarget = 0;
    pTargetNode->pNext = NULL;
    pTargetNode->pPrevious = &aDistList[0];

    CurrentDist = 0;
    Done = false;
    while (!Done)
    {
        for (pCurrentNode = aDistList[CurrentDist].pNext; pCurrentNode; pCurrentNode = pCurrentNode->pNext)
        {
            if (pCurrentNode == pStartNode)
            {
                Done = true;
                break;
            }
            if (pCurrentNode->X > 0)
            {
                PossiblyAddThisNode(pCurrentNode - 40, CurrentDist + PEDPATH_STEP_COST, aDistList);
                if (pCurrentNode->Y > 0)
                    PossiblyAddThisNode(pCurrentNode - 41, CurrentDist + PEDPATH_DIAGONAL_STEP_COST, aDistList);
                if (pCurrentNode->Y < 39)
                    PossiblyAddThisNode(pCurrentNode - 39, CurrentDist + PEDPATH_DIAGONAL_STEP_COST, aDistList);
            }
            if (pCurrentNode->X < 39)
            {
                PossiblyAddThisNode(pCurrentNode + 40, CurrentDist + PEDPATH_STEP_COST, aDistList);
                if (pCurrentNode->Y > 0)
                    PossiblyAddThisNode(pCurrentNode + 39, CurrentDist + PEDPATH_DIAGONAL_STEP_COST, aDistList);
                if (pCurrentNode->Y < 39)
                    PossiblyAddThisNode(pCurrentNode + 41, CurrentDist + PEDPATH_DIAGONAL_STEP_COST, aDistList);
            }
            if (pCurrentNode->Y > 0)
                PossiblyAddThisNode(pCurrentNode - 1, CurrentDist + PEDPATH_STEP_COST, aDistList);
            if (pCurrentNode->Y < 39)
                PossiblyAddThisNode(pCurrentNode + 1, CurrentDist + PEDPATH_STEP_COST, aDistList);
        }
        if (Done)
            break;
        if (CurrentDist == PEDPATH_MAX_DISTANCE)
            return false;
        CurrentDist++;
    }

    *pNumNodesGiven = 0;
    NodeCoors.z = StartCoors.z;

    while (*pNumNodesGiven < NumNodesRequested && pCurrentNode != pTargetNode)
    {
        if (pCurrentNode->X > 0 &&
            (pCurrentNode - 40)->DistanceToTarget + PEDPATH_STEP_COST == pCurrentNode->DistanceToTarget)
            pNextNode = pCurrentNode - 40;
        else if (pCurrentNode->X < 39 &&
                 (pCurrentNode + 40)->DistanceToTarget + PEDPATH_STEP_COST == pCurrentNode->DistanceToTarget)
            pNextNode = pCurrentNode + 40;
        else if (pCurrentNode->Y > 0 &&
                 (pCurrentNode - 1)->DistanceToTarget + PEDPATH_STEP_COST == pCurrentNode->DistanceToTarget)
            pNextNode = pCurrentNode - 1;
        else if (pCurrentNode->Y < 39 &&
                 (pCurrentNode + 1)->DistanceToTarget + PEDPATH_STEP_COST == pCurrentNode->DistanceToTarget)
            pNextNode = pCurrentNode + 1;
        else if (pCurrentNode->X > 0 && pCurrentNode->Y > 0 &&
                 (pCurrentNode - 41)->DistanceToTarget + PEDPATH_DIAGONAL_STEP_COST == pCurrentNode->DistanceToTarget)
            pNextNode = pCurrentNode - 41;
        else if (pCurrentNode->X > 0 && pCurrentNode->Y < 39 &&
                 (pCurrentNode - 39)->DistanceToTarget + PEDPATH_DIAGONAL_STEP_COST == pCurrentNode->DistanceToTarget)
            pNextNode = pCurrentNode - 39;
        else if (pCurrentNode->X < 39 && pCurrentNode->Y > 0 &&
                 (pCurrentNode + 39)->DistanceToTarget + PEDPATH_DIAGONAL_STEP_COST == pCurrentNode->DistanceToTarget)
            pNextNode = pCurrentNode + 39;
        else if (pCurrentNode->X < 39 && pCurrentNode->Y < 39 &&
                 (pCurrentNode + 41)->DistanceToTarget + PEDPATH_DIAGONAL_STEP_COST == pCurrentNode->DistanceToTarget)
            pNextNode = pCurrentNode + 41;
        else
            pNextNode = NULL;

        pCoorsList[*pNumNodesGiven] = TopLeftPoint;
        pCoorsList[*pNumNodesGiven].x += pNextNode->X * PEDPATH_NODE_SPACING;
        pCoorsList[*pNumNodesGiven].y += pNextNode->Y * PEDPATH_NODE_SPACING;
        (*pNumNodesGiven)++;

        pCurrentNode = pNextNode;
    }

    return true;
}

// Move an unblocked node into the bucket for Distance if that's shorter than what it has (LARGESTPOSSIBLEDISTANCE: not reached yet)
inline void CPedPath::PossiblyAddThisNode(CPedPathNode *pNode, Int16 Distance, CPedPathNode *pDistList)
{
    if (!pNode->BlockedState && pNode->DistanceToTarget > Distance)
    {
        if (pNode->DistanceToTarget != CPedPathNode::LARGESTPOSSIBLEDISTANCE)
            RemoveNodeFromList(pNode);
        AddNodeToList(pNode, Distance, pDistList);
    }
}

inline void CPedPath::RemoveNodeFromList(CPedPathNode *pNode)
{
    pNode->pPrevious->pNext = pNode->pNext;
    if (pNode->pNext)
        pNode->pNext->pPrevious = pNode->pPrevious;
}

inline void CPedPath::AddNodeToList(CPedPathNode *pNode, Int16 Dist, CPedPathNode *pDistList)
{
    pNode->pNext = pDistList[Dist].pNext;
    pNode->pPrevious = &pDistList[Dist];
    if (pDistList[Dist].pNext)
        pDistList[Dist].pNext->pPrevious = pNode;
    pDistList[Dist].pNext = pNode;
    pNode->DistanceToTarget = Dist;
}

void CPedPath::AddBlockade(CEntity *pEntity, CPedPathNode (*aNodes)[PEDPATH_GRID_NODES], CVector *pTopLeftPoint)
{
    CVector Forward, Side;
    float DeltaX, DeltaY, DeltaThingX, DeltaThingY;
    float LengthFront, LengthBack, HalfWidth;
    float DotProductFront, DotProductSide;
    Int16 CountX, CountY;

    LengthFront = pEntity->GetColModel().GetBoundBoxMax().y + PEDPATH_BLOCKADE_MARGIN;
    LengthBack = pEntity->GetColModel().GetBoundBoxMin().y - PEDPATH_BLOCKADE_MARGIN;
    HalfWidth = pEntity->GetColModel().GetBoundBoxMax().x + PEDPATH_BLOCKADE_MARGIN;

    Forward.x = pEntity->GetMatrix().xy;
    Forward.y = pEntity->GetMatrix().yy;
    Side.x = pEntity->GetMatrix().GetRight().x;
    Side.y = pEntity->GetMatrix().GetRight().y;

    DeltaThingX = pTopLeftPoint->x - pEntity->GetMatrix().GetTranslate().x;
    DeltaThingY = pTopLeftPoint->y - pEntity->GetMatrix().GetTranslate().y;

    if (pEntity->GetBoundCentre().x + pEntity->GetBoundRadius() < pTopLeftPoint->x ||
        pEntity->GetBoundCentre().y + pEntity->GetBoundRadius() < pTopLeftPoint->y ||
        pEntity->GetBoundCentre().x - pEntity->GetBoundRadius() > pTopLeftPoint->x + PEDPATH_GRID_SIZE ||
        pEntity->GetBoundCentre().y - pEntity->GetBoundRadius() > pTopLeftPoint->y + PEDPATH_GRID_SIZE)
        return;

    for (CountX = 0; CountX < PEDPATH_GRID_NODES; CountX++)
    {
        DeltaX = DeltaThingX + CountX * PEDPATH_NODE_SPACING;
        for (CountY = 0; CountY < PEDPATH_GRID_NODES; CountY++)
        {
            if (!aNodes[CountX][CountY].BlockedState)
            {
                DeltaY = DeltaThingY + CountY * PEDPATH_NODE_SPACING;

                DotProductSide = Side.x * DeltaX + Side.y * DeltaY;
                if (ABS(DotProductSide) < HalfWidth)
                {
                    DotProductFront = DeltaX * Forward.x + DeltaY * Forward.y;
                    if (DotProductFront < LengthFront && DotProductFront > LengthBack)
                        aNodes[CountX][CountY].BlockedState = true;
                }
            }
        }
    }
}

void CPedPath::AddBlockadeSectorList(CPtrList &list, CPedPathNode (*aNodes)[PEDPATH_GRID_NODES], CVector *pTopLeftPoint)
{
    CPtrNode *pNode = list.GetHeadPtr();

    while (pNode)
    {
        CEntity *pEntity = (CEntity *)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pEntity->GetScanCode() != CWorld::GetCurrentScanCode() && pEntity->GetUsesCollision())
        {
            pEntity->SetScanCode(CWorld::GetCurrentScanCode());
            AddBlockade(pEntity, aNodes, pTopLeftPoint);
        }
    }
}

void CPedPath::AddBuildingBlockade(CEntity *pEntity, CPedPathNode (*aNodes)[PEDPATH_GRID_NODES], CVector *pTopLeftPoint)
{
    CVector Forward, Side;
    float DeltaX, DeltaY, DeltaThingX, DeltaThingY;
    float LengthFront, LengthBack, HalfWidth;
    float DotProductFront, DotProductSide;
    Int16 CountX, CountY;

    if (!pEntity->GetIsTypeBuilding())
        return;

    LengthFront = pEntity->GetColModel().GetBoundBoxMax().y + PEDPATH_BLOCKADE_MARGIN;
    LengthBack = pEntity->GetColModel().GetBoundBoxMin().y - PEDPATH_BLOCKADE_MARGIN;
    HalfWidth = pEntity->GetColModel().GetBoundBoxMax().x + PEDPATH_BLOCKADE_MARGIN;

    Forward.x = pEntity->GetMatrix().xy;
    Forward.y = pEntity->GetMatrix().yy;
    Side.x = pEntity->GetMatrix().GetRight().x;
    Side.y = pEntity->GetMatrix().GetRight().y;

    DeltaThingX = pTopLeftPoint->x - pEntity->GetMatrix().GetTranslate().x;
    DeltaThingY = pTopLeftPoint->y - pEntity->GetMatrix().GetTranslate().y;

    if (pEntity->GetBoundCentre().x + pEntity->GetBoundRadius() < pTopLeftPoint->x ||
        pEntity->GetBoundCentre().y + pEntity->GetBoundRadius() < pTopLeftPoint->y ||
        pEntity->GetBoundCentre().x - pEntity->GetBoundRadius() > pTopLeftPoint->x + PEDPATH_GRID_SIZE ||
        pEntity->GetBoundCentre().y - pEntity->GetBoundRadius() > pTopLeftPoint->y + PEDPATH_GRID_SIZE)
        return;

    for (CountX = 0; CountX < PEDPATH_GRID_NODES; CountX++)
    {
        DeltaX = DeltaThingX + CountX * PEDPATH_NODE_SPACING;
        for (CountY = 0; CountY < PEDPATH_GRID_NODES; CountY++)
        {
            if (!aNodes[CountX][CountY].BlockedState)
            {
                DeltaY = DeltaThingY + CountY * PEDPATH_NODE_SPACING;

                DotProductSide = Side.x * DeltaX + Side.y * DeltaY;
                if (ABS(DotProductSide) < HalfWidth)
                {
                    DotProductFront = DeltaX * Forward.x + DeltaY * Forward.y;
                    if (DotProductFront < LengthFront && DotProductFront > LengthBack)
                        aNodes[CountX][CountY].BlockedState = true;
                }
            }
        }
    }
}

void CPedPath::AddBuildingBlockadeSectorList(CPtrList &list, CPedPathNode (*aNodes)[PEDPATH_GRID_NODES],
                                             CVector *pTopLeftPoint)
{
    CPtrNode *pNode = list.GetHeadPtr();

    while (pNode)
    {
        CEntity *pEntity = (CEntity *)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pEntity->GetScanCode() != CWorld::GetCurrentScanCode() && pEntity->GetUsesCollision())
        {
            pEntity->SetScanCode(CWorld::GetCurrentScanCode());
            AddBuildingBlockade(pEntity, aNodes, pTopLeftPoint);
        }
    }
}
