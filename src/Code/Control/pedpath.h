// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../Core/dma.h"

class CEntity;
class CPtrList;
class CVector;

// name ours, not the original's (unconfirmed)
#define PEDPATH_GRID_NODES 40  // the route grid's nodes along each side

class CPedPathNode
{
public:
    // BlockedState's values and the distance of a node not reached yet: the DWARF's anonymous enums in the class
    // (pedpath.h:40 and :41). The blockade functions store true (1) for buildings too
    enum
    {
        BLST_FREE,
        BLST_CAR,
        BLST_BUILDING,
    };
    enum
    {
        LARGESTPOSSIBLEDISTANCE = 32767,
    };

    UInt8 BlockedState;
    Int8 X;
    Int8 Y;
    Int16 DistanceToTarget;
    CPedPathNode *pNext;
    CPedPathNode *pPrevious;
};

class CPedPath
{
public:
    // CalcPedRoute's Flag: the DWARF's anonymous enum in the class (pedpath.h:63)
    enum
    {
        PPFLG_FREEPATHONLY,
        PPFLG_CANJUMPCARS,
        PPFLG_FREETHENJUMP,
    };

    static UInt8 CalcPedRoute(UInt8 Flag, CVector StartCoors, CVector TargetCoors, CVector *pCoorsList,
                              Int16 *pNumNodesGiven, Int16 NumNodesRequested);
    static void PossiblyAddThisNode(CPedPathNode *pNode, Int16 Distance, CPedPathNode *pDistList);
    static void RemoveNodeFromList(CPedPathNode *pNode);
    static void AddNodeToList(CPedPathNode *pNode, Int16 Dist, CPedPathNode *pDistList);
    static void AddBlockade(CEntity *pEntity, CPedPathNode (*aNodes)[PEDPATH_GRID_NODES], CVector *pTopLeftPoint);
    static void AddBlockadeSectorList(CPtrList &list, CPedPathNode (*aNodes)[PEDPATH_GRID_NODES],
                                      CVector *pTopLeftPoint);
    static void AddBuildingBlockade(CEntity *pEntity, CPedPathNode (*aNodes)[PEDPATH_GRID_NODES],
                                    CVector *pTopLeftPoint);
    static void AddBuildingBlockadeSectorList(CPtrList &list, CPedPathNode (*aNodes)[PEDPATH_GRID_NODES],
                                              CVector *pTopLeftPoint);
};
