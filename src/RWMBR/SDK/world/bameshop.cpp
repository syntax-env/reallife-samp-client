#include "bameshop.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "../src/baraster.h"
#include "../src/batextur.h"
#include "../src/plcore/baerr.h"
#include "../src/plcore/balibtyp.h"
#include "../src/plcore/bamemory.h"

// The default and exhaustive tristrippers (TriStripMeshGenerate, BuildMeshGenerateExhaustiveTriStrip) work on these:
// one TriBinEntry per triangle, one Edge per pair of vertices with the one or two triangles on it, and the triangles
// binned by how many neighbours they have, so that strips start where they're least likely to strand a triangle. The
// RpTriStrip* functions further down are RenderWare's newer tristripper (RpBuildMeshGenerateTriStrip), on the
// polygons and edges of bameshop.h.

typedef struct TriStripListEntry TriStripListEntry;

// One strip: stripLen vertex indices in a buffer of stripSize (allocated as RwUInt32s, twice what it needs:
// RenderWare's)
struct TriStripListEntry
{
    RwUInt16 *strip;
    RwUInt32 stripLen;
    RwUInt32 stripSize;
    TriStripListEntry *next;
};

typedef struct TriStripList TriStripList;

struct TriStripList
{
    TriStripListEntry *head;
};

typedef struct TriBinEntry TriBinEntry;

typedef struct Edge Edge;

// An edge, from v1 to v2 as tri1 has them; tri2 is the neighbour that has it the other way round (NULL on a border)
struct Edge
{
    RwUInt16 v1;
    RwUInt16 v2;
    TriBinEntry *tri1;
    TriBinEntry *tri2;
    Edge *next;
};

// A triangle (tri: its index in the triangle list) with its edges and its links in the bin of its adjCount (its
// neighbours not in a strip yet, 0 to 3); used once it's in a strip, used2 while a trial attempt has it in its strip
struct TriBinEntry
{
    RwUInt32 tri;
    Edge *edge[3];
    TriBinEntry *next;
    TriBinEntry *prev;
    RwBool used;
    RwBool used2;
    RwUInt8 adjCount;
};

typedef struct TriBinList TriBinList;

// One bin: the triangles with the same adjCount
struct TriBinList
{
    TriBinEntry *head;
};

typedef struct MeshOpFreeLists MeshOpFreeLists;

struct MeshOpFreeLists
{
    RwFreeList *binEntryFreeList;
    RwFreeList *edgeFreeList;
};

typedef struct RpMeshopStatic RpMeshopStatic;

struct RpMeshopStatic
{
    RpMeshHeader nullMeshHeader;
    RpTriStripMeshCallBack meshTristripMethod;
    void *data;
};

typedef struct _rpTriStripTunnelStack _rpTriStripTunnelStack;

struct _rpTriStripTunnelStack
{
    RpTriStripEdge *edge;
    RpTriStripPolygon *polygon;
    RwUInt32 length;
};

typedef struct _rpTriStripVertex _rpTriStripVertex;

struct _rpTriStripVertex
{
    RwUInt32 numEdges;
    RwLinkList triangleList;
};

typedef struct _rpTriStripEdge _rpTriStripEdge;

struct _rpTriStripEdge
{
    RpTriStripEdge *edge;
    RwLLLink inVertexLink;
};

// RenderWare's (not in the DWARF): a triangle is used for the current attempt. currentAttempt 0 to 3 is a trial,
// which marks used2 (see TriStripStripTris); 4 is the real one, which marks used. EDGEFREE2 and EDGEFREE count an
// edge's triangles that are free in a trial and for real
#define TRIFREE(tri) ((currentAttempt <= 3) ? ((tri) && !(tri)->used2) : ((tri) && !(tri)->used))
#define EDGEFREE2(edge) (((edge)->tri1 && !(edge)->tri1->used2) + ((edge)->tri2 && !(edge)->tri2->used2))
#define EDGEFREE(edge) (((edge)->tri1 && !(edge)->tri1->used) + ((edge)->tri2 && !(edge)->tri2->used))
// RenderWare's (not in the DWARF): one column for the whole test in the line tables
#define rwLLLinkAttached(link) ((link)->next)
#define RwMin(a, b) (((a) > (b)) ? (b) : (a))
#define RwMax(a, b) (((a) > (b)) ? (a) : (b))

static RpMeshopStatic MeshopStatic = {{0, 0, 0, 0, 0}, RpBuildMeshGenerateDefaultTriStrip, NULL};

// SortPolygons' pixel-format test: one macro (its name is ours, unconfirmed). Its format load, mask and compares share
// one line-table row and column (bameshop.cpp:261:21, then 0:21), as only a macro expansion gives (a switch or an if
// chain written out puts the compares at the `switch`'s or the `||`'s column); the PC 1.0 build reads the format for
// each compare, so it's an if chain (#2445)
#define RASTERHASALPHA(raster) \
    ((RwRasterGetFormat(raster) & rwRASTERFORMATPIXELFORMATMASK) == rwRASTERFORMAT1555 || \
     (RwRasterGetFormat(raster) & rwRASTERFORMATPIXELFORMATMASK) == rwRASTERFORMAT4444 || \
     (RwRasterGetFormat(raster) & rwRASTERFORMATPIXELFORMATMASK) == rwRASTERFORMAT8888)

// qsort's comparison for the triangles of a build mesh: groups them by material, with every translucent one (a
// texture with alpha in its raster format, or a material colour that isn't opaque) after the opaque ones, then by
// raster, pipeline, texture and material pointer
static int SortPolygons(const void *pA, const void *pB)
{
    const RwUInt32 transBIT = 16;
    const RwUInt32 rastBIT = 8;
    const RwUInt32 pipeBIT = 4;
    const RwUInt32 texBIT = 2;
    const RwUInt32 matBIT = 1;
    const RpBuildMeshTriangle *const *mtpA = (const RpBuildMeshTriangle *const *)pA;
    const RpBuildMeshTriangle *const *mtpB = (const RpBuildMeshTriangle *const *)pB;
    RpMaterial *materialA = (*mtpA)->material;
    RpMaterial *materialB = (*mtpB)->material;
    RwRaster *rasterA;
    RwRaster *rasterB;
    RxPipeline *pipelineA;
    RxPipeline *pipelineB;
    RwTexture *textureA;
    RwTexture *textureB;
    RwUInt32 orderA;
    RwUInt32 orderB;

    if (materialA == materialB)
    {
        return 0;
    }

    orderA = 0;
    orderB = 0;

    if (materialA)
    {
        if (materialA->texture)
        {
            textureA = materialA->texture;
            rasterA = textureA->raster;
            if (RASTERHASALPHA(rasterA))
            {
                orderA |= transBIT;
            }
        }
        else
        {
            textureA = NULL;
            rasterA = NULL;
        }

        if (materialA->color.alpha != 0xFF)
        {
            orderA |= transBIT;
        }

        pipelineA = materialA->pipeline;
    }
    else
    {
        textureA = NULL;
        rasterA = NULL;
        pipelineA = NULL;
    }

    if (materialB)
    {
        if (materialB->texture)
        {
            textureB = materialB->texture;
            rasterB = textureB->raster;
            if (RASTERHASALPHA(rasterB))
            {
                orderB |= transBIT;
            }
        }
        else
        {
            textureB = NULL;
            rasterB = NULL;
        }

        if (materialB->color.alpha != 0xFF)
        {
            orderB |= transBIT;
        }

        pipelineB = materialB->pipeline;
    }
    else
    {
        textureB = NULL;
        rasterB = NULL;
        pipelineB = NULL;
    }

    orderA |= (rasterA > rasterB) ? rastBIT : 0;
    orderB |= (rasterA < rasterB) ? rastBIT : 0;
    orderA |= (pipelineA > pipelineB) ? pipeBIT : 0;
    orderB |= (pipelineA < pipelineB) ? pipeBIT : 0;
    orderA |= (textureA > textureB) ? texBIT : 0;
    orderB |= (textureA < textureB) ? texBIT : 0;
    orderA |= (materialA > materialB) ? matBIT : 0;
    orderB |= (materialA < materialB) ? matBIT : 0;

    return orderA - orderB;
}

// Reorders a triangle list's triangles in passes: each pass takes, in order, the triangles left that share no vertex
// with one the pass already took
static RpMesh *SortPolygonsInTriListMesh(RpMesh *mesh, RpMeshHeader *meshHeader __attribute__((unused)),
                                         void *pData __attribute__((unused)))
{
    RwUInt32 *vertexTagBuffer;
    RwUInt32 maxVertex, i, numTriangles;
    RxVertexIndex *indices;

    indices = mesh->indices;
    numTriangles = mesh->numIndices / 3;

    // Every index ORed together: at least the largest index
    maxVertex = 0;
    for (i = 0; i < mesh->numIndices; i++)
    {
        maxVertex |= indices[i];
    }

    // One bit per vertex, in 32-bit words. original bug: when maxVertex is a multiple of 32 this is a byte short of
    // the last word, which the tagging below reads and writes whole
    vertexTagBuffer = (RwUInt32 *)RwMalloc((maxVertex + 31) / 8, 0);
    if (vertexTagBuffer)
    {
        RxVertexIndex *oldIndices;
        RwUInt32 arraySize;

        arraySize = mesh->numIndices * sizeof(RxVertexIndex);
        oldIndices = (RxVertexIndex *)RwMalloc(arraySize, 0);
        if (oldIndices)
        {
            RwUInt32 outIndex;

            memcpy(oldIndices, indices, arraySize);

            outIndex = 0;
            while (outIndex < numTriangles)
            {
                RwUInt32 inIndex;

                {
                    RwUInt32 count = (maxVertex + 31) / 8;
                    char *cs = (char *)vertexTagBuffer;
                    char c = 0;

                    while (count--)
                    {
                        *cs++ = c;
                    }
                }

                for (inIndex = 0; inIndex < numTriangles; inIndex++)
                {
                    RxVertexIndex *testInds = &oldIndices[inIndex * 3];

                    // A triangle already output has all three indices set to 0xFFFF
                    if ((testInds[0] & testInds[1] & testInds[2]) != 0xFFFF &&
                        !(vertexTagBuffer[testInds[0] >> 5] & (1 << (testInds[0] & 31))) &&
                        !(vertexTagBuffer[testInds[1] >> 5] & (1 << (testInds[1] & 31))) &&
                        !(vertexTagBuffer[testInds[2] >> 5] & (1 << (testInds[2] & 31))))
                    {
                        vertexTagBuffer[testInds[0] >> 5] |= 1 << (testInds[0] & 31);
                        vertexTagBuffer[testInds[1] >> 5] |= 1 << (testInds[1] & 31);
                        vertexTagBuffer[testInds[2] >> 5] |= 1 << (testInds[2] & 31);

                        *indices++ = testInds[0];
                        *indices++ = testInds[1];
                        *indices++ = testInds[2];

                        testInds[0] = testInds[1] = testInds[2] = 0xFFFF;

                        outIndex++;
                    }
                }
            }

            RwFree(oldIndices);
        }

        RwFree(vertexTagBuffer);
    }

    return mesh;
}

// The edge v1 to v2 of triangle tri: the edge from v2 to v1 if another triangle has it and no neighbour yet (both
// triangles gain a neighbour), else a new edge at the head of the list
static Edge *TriStripAddEdge(RwFreeList *edgeFreeList, Edge **edgelist, RwUInt16 v1, RwUInt16 v2, RwUInt32 tri,
                             TriBinEntry **binEntryArray)
{
    Edge *temp;
    Edge *newEdge;

    temp = *edgelist;
    while (temp)
    {
        if (temp->v2 == v1 && temp->v1 == v2 && !temp->tri2)
        {
            temp->tri1->adjCount++;
            binEntryArray[tri]->adjCount++;
            temp->tri2 = binEntryArray[tri];
            return temp;
        }
        temp = temp->next;
    }

    newEdge = (Edge *)RwFreeListAlloc(edgeFreeList, 0);
    newEdge->v1 = v1;
    newEdge->v2 = v2;
    newEdge->tri1 = binEntryArray[tri];
    newEdge->tri2 = NULL;
    newEdge->next = *edgelist;
    *edgelist = newEdge;

    return newEdge;
}

static TriBinEntry **TriStripBinEntryArrayDestroy(RwUInt32 numTris, MeshOpFreeLists *meshOpFreeLists, Edge *edge,
                                                  TriBinEntry **binEntryArray)
{
    RwUInt32 i;

    while (edge)
    {
        Edge *next = edge->next;

        RwFreeListFree(meshOpFreeLists->edgeFreeList, edge);
        edge = next;
    }
    RwFreeListDestroy(meshOpFreeLists->edgeFreeList);
    meshOpFreeLists->edgeFreeList = NULL;

    for (i = 0; i < numTris; i++)
    {
        RwFreeListFree(meshOpFreeLists->binEntryFreeList, binEntryArray[i]);
        binEntryArray[i] = NULL;
    }
    RwFreeListDestroy(meshOpFreeLists->binEntryFreeList);
    meshOpFreeLists->binEntryFreeList = NULL;
    RwFree(binEntryArray);

    return NULL;
}

static TriBinEntry **TriStripBinEntryArrayCreate(RwUInt32 numTris, MeshOpFreeLists *meshOpFreeLists, Edge **edgelist,
                                                 RpBuildMeshTriangle *triList)
{
    TriBinEntry **binEntryArray;
    RwUInt32 i;

    binEntryArray = (TriBinEntry **)RwMalloc(numTris * sizeof(TriBinEntry *), 0);
    meshOpFreeLists->binEntryFreeList = RwFreeListCreate(sizeof(TriBinEntry), numTris, 4);
    meshOpFreeLists->edgeFreeList = RwFreeListCreate(sizeof(Edge), numTris / 2 + 1, 4);

    for (i = 0; i < numTris; i++)
    {
        binEntryArray[i] = (TriBinEntry *)RwFreeListAlloc(meshOpFreeLists->binEntryFreeList, 0);
        binEntryArray[i]->adjCount = 0;
        binEntryArray[i]->tri = i;
        binEntryArray[i]->prev = NULL;
        binEntryArray[i]->next = NULL;
        binEntryArray[i]->used = FALSE;

        binEntryArray[i]->edge[0] = TriStripAddEdge(meshOpFreeLists->edgeFreeList, edgelist, triList[i].vertIndex[0],
                                                    triList[i].vertIndex[1], i, binEntryArray);
        binEntryArray[i]->edge[1] = TriStripAddEdge(meshOpFreeLists->edgeFreeList, edgelist, triList[i].vertIndex[1],
                                                    triList[i].vertIndex[2], i, binEntryArray);
        binEntryArray[i]->edge[2] = TriStripAddEdge(meshOpFreeLists->edgeFreeList, edgelist, triList[i].vertIndex[2],
                                                    triList[i].vertIndex[0], i, binEntryArray);
    }

    return binEntryArray;
}

static Edge *TriStripGetTriEdge(TriBinEntry *binEntry, RwUInt16 v1, RwUInt16 v2)
{
    if ((binEntry->edge[0]->v1 == v1 && binEntry->edge[0]->v2 == v2) ||
        (binEntry->edge[0]->v1 == v2 && binEntry->edge[0]->v2 == v1))
    {
        return binEntry->edge[0];
    }

    if ((binEntry->edge[1]->v1 == v1 && binEntry->edge[1]->v2 == v2) ||
        (binEntry->edge[1]->v1 == v2 && binEntry->edge[1]->v2 == v1))
    {
        return binEntry->edge[1];
    }

    if ((binEntry->edge[2]->v1 == v1 && binEntry->edge[2]->v2 == v2) ||
        (binEntry->edge[2]->v1 == v2 && binEntry->edge[2]->v2 == v1))
    {
        return binEntry->edge[2];
    }

    return NULL;
}

// Puts a triangle in a strip. A trial only marks used2; for real, the triangle leaves its bin and each neighbour not
// in a strip yet moves down one bin
static void TriStripMarkTriUsed(TriBinEntry *tri, TriBinList *binListArray, RwInt32 currentAttempt)
{
    RwUInt8 i;
    TriBinEntry *newTri;

    if (currentAttempt <= 3)
    {
        tri->used2 = TRUE;
        return;
    }

    tri->used = TRUE;

    if (binListArray[tri->adjCount].head == tri)
    {
        binListArray[tri->adjCount].head = binListArray[tri->adjCount].head->next;
        if (binListArray[tri->adjCount].head)
        {
            binListArray[tri->adjCount].head->prev = NULL;
        }
    }
    else
    {
        if (tri->next)
        {
            tri->next->prev = tri->prev;
        }
        if (tri->prev)
        {
            tri->prev->next = tri->next;
        }
    }

    for (i = 0; i < 3; i++)
    {
        if (tri->edge[i]->tri1 && tri->edge[i]->tri1 != tri && !tri->edge[i]->tri1->used)
        {
            newTri = tri->edge[i]->tri1;
        }
        else if (tri->edge[i]->tri2 && !tri->edge[i]->tri2->used)
        {
            newTri = tri->edge[i]->tri2;
        }
        else
        {
            continue;
        }

        if (binListArray[newTri->adjCount].head == newTri)
        {
            binListArray[newTri->adjCount].head = binListArray[newTri->adjCount].head->next;
            if (binListArray[newTri->adjCount].head)
            {
                binListArray[newTri->adjCount].head->prev = NULL;
            }
        }
        else
        {
            if (newTri->next)
            {
                newTri->next->prev = newTri->prev;
            }
            if (newTri->prev)
            {
                newTri->prev->next = newTri->next;
            }
        }

        newTri->adjCount--;
        newTri->next = binListArray[newTri->adjCount].head;
        if (newTri->next)
        {
            newTri->next->prev = newTri;
        }
        binListArray[newTri->adjCount].head = newTri;
        newTri->prev = NULL;
    }
}

// Grows a strip across nextEdge, one triangle at a time, while the edge has a free triangle; returns how many it added
static RwUInt32 TriStripFollow(TriStripListEntry *strip, Edge *nextEdge, TriBinList *binListArray,
                               RpBuildMeshTriangle *triList, RwInt32 currentAttempt)
{
    RwUInt32 addedTris;
    Edge *prevEdge;
    Edge *otherEdge;
    RwBool nextIsLast;
    RwBool otherIsLast;
    RwBool turnResult;

    addedTris = 0;
    otherEdge = NULL;
    nextIsLast = FALSE;
    otherIsLast = FALSE;

    // The two "is last" tests are written as `?:` conditions of their `if`s (maintainer's decision, #1068: kept as the
    // final form, as no other spelling found matches both bytes and DWARF). This matches armv7 and arm64, and dwcmp
    // (--loclists --scopes --inlined --types --frame) is clean: nextIsLast and otherIsLast are const 0,
    // only these FALSE stores, which also gives mem2reg's quick path the header phi order arm64 needs. The line table
    // disagrees: rows 942:36/942:40 and 947:36/947:40 fit `nextIsLast = !nextEdge || !EDGEFREE2(nextEdge);` at depth 3
    // in an `if (currentAttempt <= 3)`/`else` (940:13), and the original's tests have line-0 rows where this form
    // gives them the `?:`'s. Trace: written as assignments, the arms' compares reach one merge block and the first
    // module-level SimplifyCFG sinks them into it (SinkThenElseCodeToEnd, once FoldCondBranchOnPHI has threaded the
    // `!nextEdge` edges away), so the not-last block has one predecessor. RegisterCoalescer::joinAllIntervals then
    // visits the latch first (compareMBBPriority: same loop depth, pred+succ 3 against 2), joins the latch's nextEdge
    // into the header phi, and the not-last block keeps a `mov r1, r0` (590 bytes). With one test per arm (this form,
    // or the sunk test split back in the IR) the not-last block has two predecessors, ties the latch at 3 and wins on
    // block number: its copy joins first and the latch keeps the original's `mov r1, r0`. The assignment form needs
    // something that stops the sinking: each arm's value used twice, or a merge block FoldCondBranchOnPHI can't thread
    // (BlockIsSimpleEnoughToThreadThrough: a value used outside it), as the old `while (!nextIsLast && nextEdge)` did.
    while (nextEdge)
    {
        TriBinEntry *bestTri;
        RwUInt16 v1;
        RwUInt16 v2;
        RwUInt16 v3;

        // The strip's last two vertices: the edge it continues across
        if (strip->stripLen & 1)
        {
            v1 = strip->strip[strip->stripLen - 1];
            v2 = strip->strip[strip->stripLen - 2];
        }
        else
        {
            v1 = strip->strip[strip->stripLen - 2];
            v2 = strip->strip[strip->stripLen - 1];
        }

        bestTri = NULL;
        if (currentAttempt <= 3)
        {
            if (nextEdge->tri1 && !nextEdge->tri1->used2)
            {
                bestTri = nextEdge->tri1;
            }
            else if (nextEdge->tri2 && !nextEdge->tri2->used2)
            {
                bestTri = nextEdge->tri2;
            }
        }
        else
        {
            if (nextEdge->tri1 && !nextEdge->tri1->used)
            {
                bestTri = nextEdge->tri1;
            }
            else if (nextEdge->tri2 && !nextEdge->tri2->used)
            {
                bestTri = nextEdge->tri2;
            }
        }

        if (!bestTri)
        {
            return addedTris;
        }

        addedTris++;

        TriStripMarkTriUsed(bestTri, binListArray, currentAttempt);

        // The new triangle's third vertex
        v3 = 0;
        if (triList[bestTri->tri].vertIndex[0] != v1 && triList[bestTri->tri].vertIndex[0] != v2)
        {
            v3 = triList[bestTri->tri].vertIndex[0];
        }
        if (triList[bestTri->tri].vertIndex[1] != v1 && triList[bestTri->tri].vertIndex[1] != v2)
        {
            v3 = triList[bestTri->tri].vertIndex[1];
        }
        if (triList[bestTri->tri].vertIndex[2] != v1 && triList[bestTri->tri].vertIndex[2] != v2)
        {
            v3 = triList[bestTri->tri].vertIndex[2];
        }

        prevEdge = nextEdge;
        nextEdge = TriStripGetTriEdge(bestTri, strip->strip[strip->stripLen - 1], v3);

        // A dead end straight on: turn onto the triangle's third edge if a free triangle is there. The turn costs a
        // repeated vertex (a swap) and is only taken at an even length; at an odd one the strip ends here
        if ((currentAttempt <= 3) ? (!nextEdge || !EDGEFREE2(nextEdge)) : (!nextEdge || !EDGEFREE(nextEdge)))
        {
            turnResult = FALSE;

            if (bestTri->edge[0] != prevEdge && bestTri->edge[0] != nextEdge)
            {
                otherEdge = bestTri->edge[0];
            }
            else if (bestTri->edge[1] != prevEdge && bestTri->edge[1] != nextEdge)
            {
                otherEdge = bestTri->edge[1];
            }
            else if (bestTri->edge[2] != prevEdge && bestTri->edge[2] != nextEdge)
            {
                otherEdge = bestTri->edge[2];
            }

            if (!((currentAttempt <= 3) ? (!otherEdge || !EDGEFREE2(otherEdge)) : (!otherEdge || !EDGEFREE(otherEdge))))
            {
                turnResult = TRUE;
            }

            if (turnResult)
            {
                if (strip->stripLen & 1)
                {
                    strip->strip[strip->stripLen] = v3;
                    strip->stripLen++;
                    nextEdge = NULL;
                }
                else
                {
                    strip->strip[strip->stripLen] = strip->strip[strip->stripLen - 2];
                    strip->stripLen++;

                    strip->strip[strip->stripLen] = v3;
                    strip->stripLen++;
                    nextEdge = otherEdge;
                }
            }
            else
            {
                strip->strip[strip->stripLen] = v3;
                strip->stripLen++;
                nextEdge = NULL;
            }
        }
        else
        {
            strip->strip[strip->stripLen] = v3;
            strip->stripLen++;
        }
    }

    return addedTris;
}

// Joins a material's strips into one through degenerate triangles: the next strip is one that starts on the joined
// strip's last vertex, else on its second-to-last, else the first left, with repeated vertices between them (one more
// where maintainWinding keeps the next strip's winding). Returns FALSE either way; the callers ignore it
static RwBool TriStripJoin(TriStripList *stripList, RwBool maintainWinding)
{
    RwUInt32 i, j;
    TriStripListEntry *newStrip;
    TriStripListEntry *stripPtr;
    TriStripListEntry *next;

    if (!stripList->head)
    {
        return FALSE;
    }

    newStrip = (TriStripListEntry *)RwFreeListAlloc(RWMESHGLOBAL(triStripListEntryFreeList), 0);
    newStrip->stripLen = 0;
    newStrip->stripSize = 0;
    // Each strip plus room for the vertices that join it
    for (stripPtr = stripList->head; stripPtr; stripPtr = stripPtr->next)
    {
        newStrip->stripSize += stripPtr->stripLen + 6;
    }
    newStrip->strip = (RwUInt16 *)RwMalloc(newStrip->stripSize * sizeof(RwUInt32), 0);

    stripPtr = stripList->head;
    for (i = 0; i < stripPtr->stripLen; i++)
    {
        newStrip->strip[newStrip->stripLen] = stripPtr->strip[i];
        newStrip->stripLen++;
    }
    RwFree(stripPtr->strip);
    stripPtr->strip = NULL;
    next = stripPtr->next;
    RwFreeListFree(RWMESHGLOBAL(triStripListEntryFreeList), stripPtr);
    stripPtr = next;

    while (stripPtr)
    {
        TriStripListEntry *tempStrip;

        tempStrip = stripPtr;
        while (tempStrip)
        {
            if (newStrip->strip[newStrip->stripLen - 1] == tempStrip->strip[0])
            {
                j = 0;
                if ((newStrip->stripLen & 1) && maintainWinding)
                {
                    newStrip->strip[newStrip->stripLen] = newStrip->strip[newStrip->stripLen - 1];
                    j = 1;
                }
                break;
            }
            tempStrip = tempStrip->next;
        }

        if (!tempStrip)
        {
            tempStrip = stripPtr;
            while (tempStrip)
            {
                if (newStrip->strip[newStrip->stripLen - 2] == tempStrip->strip[0])
                {
                    if (!(newStrip->stripLen & 1) && maintainWinding)
                    {
                        newStrip->strip[newStrip->stripLen] = newStrip->strip[newStrip->stripLen - 2];
                        newStrip->strip[newStrip->stripLen + 1] = tempStrip->strip[0];
                        j = 2;
                    }
                    else
                    {
                        newStrip->strip[newStrip->stripLen] = newStrip->strip[newStrip->stripLen - 2];
                        j = 1;
                    }
                    break;
                }
                tempStrip = tempStrip->next;
            }
        }

        if (!tempStrip)
        {
            tempStrip = stripPtr;
            if ((newStrip->stripLen & 1) && maintainWinding)
            {
                newStrip->strip[newStrip->stripLen] = newStrip->strip[newStrip->stripLen - 1];
                newStrip->strip[newStrip->stripLen + 1] = tempStrip->strip[0];
                newStrip->strip[newStrip->stripLen + 2] = tempStrip->strip[0];
                j = 3;
            }
            else
            {
                newStrip->strip[newStrip->stripLen] = newStrip->strip[newStrip->stripLen - 1];
                newStrip->strip[newStrip->stripLen + 1] = tempStrip->strip[0];
                j = 2;
            }
        }

        newStrip->stripLen += j;
        for (i = 0; i < tempStrip->stripLen; i++)
        {
            newStrip->strip[newStrip->stripLen] = tempStrip->strip[i];
            newStrip->stripLen++;
        }
        RwFree(tempStrip->strip);
        tempStrip->strip = NULL;

        if (stripPtr == tempStrip)
        {
            next = stripPtr->next;
            RwFreeListFree(RWMESHGLOBAL(triStripListEntryFreeList), stripPtr);
            stripPtr = next;
        }
        else
        {
            TriStripListEntry *tempStrip2;

            for (tempStrip2 = stripPtr; tempStrip2->next != tempStrip; tempStrip2 = tempStrip2->next)
            {
            }
            tempStrip2->next = tempStrip->next;
            RwFreeListFree(RWMESHGLOBAL(triStripListEntryFreeList), tempStrip);
        }
    }

    stripList->head = newStrip;
    newStrip->next = NULL;

    return FALSE;
}

// RenderWare's (not in the DWARF): the number of unused triangles on an edge
#define EDGEAVAIL(e) (((e)->tri1 && !(e)->tri1->used) + ((e)->tri2 && !(e)->tri2->used))

// Strips one material's triangles into stripList. A triangle with no neighbours left is a strip of its own; otherwise
// a strip starts at the first triangle of the lowest bin, on the edge the free-triangle counts favour, and grows both
// ways: forwards across nextEdge, backwards (reversed, then prepended) across firstEdge. With preprocess, three trial
// attempts first try each of the triangle's edges (trisUsed counts what each would strip), and the real attempt
// takes the best
static RwBool TriStripStripTris(RpBuildMeshTriangle *triList, RwUInt32 numTris, TriStripList *stripList,
                                RwBool preprocess)
{
    Edge *edgelist = NULL;
    TriStripListEntry *newStrip, *buildStrip, *revBuildStrip;
    RwUInt32 i, j;
    RwUInt32 trisUsed = 0;
    RwUInt32 trisUsedTemp = 0;
    TriBinList binListArray[4];
    TriBinEntry **binEntryArray;
    Edge *nextEdge = NULL;
    Edge *firstEdge = NULL;
    RwUInt32 offset, cacheOffset;
    MeshOpFreeLists meshOpFreeLists;
    RwInt32 bestOffset, currentAttempt;
    RwUInt32 bestSize = 0;
    RwBool testResult;

    binListArray[0].head = NULL;
    binListArray[1].head = NULL;
    binListArray[2].head = NULL;
    binListArray[3].head = NULL;

    meshOpFreeLists.binEntryFreeList = NULL;
    meshOpFreeLists.edgeFreeList = NULL;

    binEntryArray = TriStripBinEntryArrayCreate(numTris, &meshOpFreeLists, &edgelist, triList);

    for (i = 0; i < numTris; i++)
    {
        binEntryArray[i]->next = binListArray[binEntryArray[i]->adjCount].head;
        if (binEntryArray[i]->next)
        {
            binEntryArray[i]->next->prev = binEntryArray[i];
        }
        binListArray[binEntryArray[i]->adjCount].head = binEntryArray[i];
        binEntryArray[i]->prev = NULL;
    }

    buildStrip = (TriStripListEntry *)RwFreeListAlloc(RWMESHGLOBAL(triStripListEntryFreeList), 0);
    buildStrip->stripSize = (numTris * 2) + 2;
    buildStrip->stripLen = 0;
    buildStrip->strip = (RwUInt16 *)RwMalloc(sizeof(RwUInt32) * buildStrip->stripSize, 0);

    revBuildStrip = (TriStripListEntry *)RwFreeListAlloc(RWMESHGLOBAL(triStripListEntryFreeList), 0);
    revBuildStrip->stripSize = (numTris * 2) + 2;
    revBuildStrip->stripLen = 0;
    revBuildStrip->strip = (RwUInt16 *)RwMalloc(sizeof(RwUInt32) * revBuildStrip->stripSize, 0);

    while (trisUsed < numTris)
    {
        bestOffset = 0;
        if (binListArray[0].head)
        {
            RwUInt32 tri = binListArray[0].head->tri;

            newStrip = (TriStripListEntry *)RwFreeListAlloc(RWMESHGLOBAL(triStripListEntryFreeList), 0);
            newStrip->next = stripList->head;
            stripList->head = newStrip;
            newStrip->stripSize = 3;
            newStrip->stripLen = 3;
            newStrip->strip = (RwUInt16 *)RwMalloc(sizeof(RwUInt32) * 3, 0);
            newStrip->strip[0] = triList[tri].vertIndex[0];
            newStrip->strip[1] = triList[tri].vertIndex[1];
            newStrip->strip[2] = triList[tri].vertIndex[2];
            binListArray[0].head->used = TRUE;
            binListArray[0].head->used2 = TRUE;
            binListArray[0].head = binListArray[0].head->next;
            if (binListArray[0].head)
            {
                binListArray[0].head->prev = NULL;
            }
            trisUsed++;
        }
        else
        {
            RpBuildMeshTriangle *source;

            i = 1;
            while (!binListArray[i].head)
            {
                i++;
            }

            if (EDGEAVAIL(binListArray[i].head->edge[2]) > 1 && EDGEAVAIL(binListArray[i].head->edge[1]) > 1)
            {
                bestOffset = 1;
            }
            else if (EDGEAVAIL(binListArray[i].head->edge[0]) > 1 && EDGEAVAIL(binListArray[i].head->edge[2]) > 1)
            {
                bestOffset = 2;
            }
            else if (EDGEAVAIL(binListArray[i].head->edge[1]) > 1 && EDGEAVAIL(binListArray[i].head->edge[0]) > 1)
            {
                bestOffset = 0;
            }
            else
            {
                if (EDGEAVAIL(binListArray[i].head->edge[0]) > EDGEAVAIL(binListArray[i].head->edge[1]))
                {
                    if (EDGEAVAIL(binListArray[i].head->edge[0]) > EDGEAVAIL(binListArray[i].head->edge[2]))
                    {
                        bestOffset = 2;
                    }
                    else
                    {
                        bestOffset = 1;
                    }
                }
                else
                {
                    if (EDGEAVAIL(binListArray[i].head->edge[1]) > EDGEAVAIL(binListArray[i].head->edge[2]))
                    {
                        bestOffset = 0;
                    }
                    else
                    {
                        bestOffset = 1;
                    }
                }
            }

            cacheOffset = bestOffset;
            bestSize = 0;
            trisUsedTemp = trisUsed;
            if (preprocess)
            {
                currentAttempt = 0;
            }
            else
            {
                currentAttempt = 3;
            }
        /* A goto loop: the line table puts its body (the j loop, the switch) at this block's depth */
        nextAttempt:
            trisUsed = trisUsedTemp;
            for (j = 0; j < numTris; j++)
            {
                binEntryArray[j]->used2 = binEntryArray[j]->used;
            }

            // Attempts 0 to 2 try each edge; 3 (the first and only one without preprocess) is the real one, with the
            // best edge. currentAttempt is then 1 to 3 for the trials and 4 for the real one
            switch (currentAttempt++)
            {
            case 0:
                offset = cacheOffset;
                break;
            case 1:
                offset = (cacheOffset + 1) % 3;
                break;
            case 2:
                offset = (cacheOffset + 2) % 3;
                break;
            default:
                offset = bestOffset;
                break;
            }

            switch (offset)
            {
            case 0:
                nextEdge = binListArray[i].head->edge[1];
                firstEdge = binListArray[i].head->edge[0];
                break;
            case 1:
                nextEdge = binListArray[i].head->edge[2];
                firstEdge = binListArray[i].head->edge[1];
                break;
            case 2:
                nextEdge = binListArray[i].head->edge[0];
                firstEdge = binListArray[i].head->edge[2];
                break;
            }

            source = &triList[binListArray[i].head->tri];

            buildStrip->strip[0] = source->vertIndex[(0 + offset) % 3];
            buildStrip->strip[1] = source->vertIndex[(1 + offset) % 3];
            buildStrip->strip[2] = source->vertIndex[(2 + offset) % 3];
            buildStrip->stripLen = 3;

            TriStripMarkTriUsed(binListArray[i].head, binListArray, currentAttempt);
            trisUsed++;

            trisUsed += TriStripFollow(buildStrip, nextEdge, binListArray, triList, currentAttempt);

            if (currentAttempt <= 3)
            {
                testResult = EDGEFREE2(firstEdge);
            }
            else
            {
                testResult = EDGEFREE(firstEdge);
            }
            if (testResult)
            {
                revBuildStrip->strip[0] = buildStrip->strip[1];
                revBuildStrip->strip[1] = buildStrip->strip[0];
                revBuildStrip->stripLen = 2;
                trisUsed += TriStripFollow(revBuildStrip, firstEdge, binListArray, triList, currentAttempt);

                // Prepended reversed, an odd-length backward strip would flip the forward one's winding: pad it
                if (revBuildStrip->stripLen & 1)
                {
                    revBuildStrip->strip[revBuildStrip->stripLen] = revBuildStrip->strip[revBuildStrip->stripLen - 2];
                    revBuildStrip->stripLen++;
                }

                if (trisUsed > bestSize)
                {
                    bestSize = trisUsed;
                    bestOffset = offset;
                }

                if (currentAttempt < 4)
                {
                    goto nextAttempt;
                }

                newStrip = (TriStripListEntry *)RwFreeListAlloc(RWMESHGLOBAL(triStripListEntryFreeList), 0);
                newStrip->next = stripList->head;
                stripList->head = newStrip;
                newStrip->stripSize = buildStrip->stripLen + revBuildStrip->stripLen - 2;
                newStrip->stripLen = 0;
                newStrip->strip = (RwUInt16 *)RwMalloc(sizeof(RwUInt32) * newStrip->stripSize, 0);
                while (revBuildStrip->stripLen > 2)
                {
                    newStrip->strip[newStrip->stripLen] = revBuildStrip->strip[revBuildStrip->stripLen - 1];
                    newStrip->stripLen++;
                    revBuildStrip->stripLen--;
                }
                memcpy(&newStrip->strip[newStrip->stripLen], buildStrip->strip,
                       sizeof(RwUInt32) * buildStrip->stripLen);
                newStrip->stripLen = newStrip->stripSize;
            }
            else
            {
                if (trisUsed > bestSize)
                {
                    bestSize = trisUsed;
                    bestOffset = offset;
                }

                if (currentAttempt < 4)
                {
                    goto nextAttempt;
                }

                newStrip = (TriStripListEntry *)RwFreeListAlloc(RWMESHGLOBAL(triStripListEntryFreeList), 0);
                newStrip->next = stripList->head;
                stripList->head = newStrip;
                newStrip->stripSize = buildStrip->stripLen;
                newStrip->stripLen = buildStrip->stripLen;
                newStrip->strip = (RwUInt16 *)RwMalloc(sizeof(RwUInt32) * buildStrip->stripLen, 0);
                memcpy(newStrip->strip, buildStrip->strip, buildStrip->stripLen * sizeof(RwUInt32));
            }
        }
    }

    RwFree(revBuildStrip->strip);
    revBuildStrip->strip = NULL;
    RwFreeListFree(RWMESHGLOBAL(triStripListEntryFreeList), revBuildStrip);
    /* The NULL stores fill the line table's gaps; buildStrip's only location is the next use of a null
     * TriStripListEntry pointer in the caller, where its dangling null dbg.value lands */
    revBuildStrip = NULL;

    RwFree(buildStrip->strip);
    buildStrip->strip = NULL;
    RwFreeListFree(RWMESHGLOBAL(triStripListEntryFreeList), buildStrip);
    buildStrip = NULL;

    TriStripBinEntryArrayDestroy(numTris, &meshOpFreeLists, edgelist, binEntryArray);

    return TRUE;
}

// The default and preprocess tristrippers: sorts the triangles by material (SortPolygons), strips each material's
// triangles and joins them into one strip, and builds the mesh header with one mesh per strip
static RpMeshHeader *TriStripMeshGenerate(RpBuildMesh *mesh, RwBool preprocess, RwBool maintainWinding)
{
    RpMeshHeader *result;
    RpBuildMeshTriangle **triPointers;
    RpMesh *meshEl;
    RwUInt32 i;
    RwUInt32 j;
    RwUInt32 numMats;
    RwUInt32 meshSize;
    RwUInt32 triPointerIndex;
    RpBuildMeshTriangle **tempTriPtr;
    RpBuildMeshTriangle *triList;
    TriStripList stripList;
    TriStripListEntry *stripPtr;
    RwUInt16 numOutMeshes = 0;
    RwUInt16 numAllocatedOutMeshes = 0;
    RxVertexIndex *stripMeshInds;
    RpMesh **outMeshes;
    RpMesh *outMeshInfo = NULL;
    RwUInt32 totalIndices;

    triPointers = (RpBuildMeshTriangle **)RwMalloc(sizeof(RpBuildMeshTriangle *) * mesh->numTriangles, 0);
    if (!triPointers)
    {
        return NULL;
    }

    for (i = 0; i < mesh->numTriangles; i++)
    {
        triPointers[i] = &(mesh->meshTriangles[i]);
    }

    qsort(triPointers, mesh->numTriangles, sizeof(RpBuildMeshTriangle *), SortPolygons);

    numMats = 1;
    if (mesh->numTriangles > 1)
    {
        RpMaterial *lastMat = triPointers[0]->material;

        for (i = 1; i < mesh->numTriangles; i++)
        {
            if (triPointers[i]->material != lastMat)
            {
                numMats++;
                lastMat = triPointers[i]->material;
            }
        }
    }

    outMeshes = (RpMesh **)RwMalloc(sizeof(RpMesh *) * numMats, 0);
    outMeshInfo = (RpMesh *)RwMalloc(sizeof(RpMesh) * numMats, 0);

    // Each material's run of sorted triangles; numIndices counts triangles here, first as the run's start
    numMats = 1;
    outMeshInfo[0].material = triPointers[0]->material;
    outMeshInfo[0].numIndices = 0;
    outMeshInfo[0].indices = NULL;
    if (mesh->numTriangles > 1)
    {
        for (i = 0; i < mesh->numTriangles - 1; i++)
        {
            if (triPointers[i]->material != triPointers[i + 1]->material)
            {
                outMeshInfo[numMats].material = triPointers[i + 1]->material;
                outMeshInfo[numMats].numIndices = i + 1;
                outMeshInfo[numMats].indices = NULL;
                outMeshInfo[numMats - 1].numIndices = (i + 1) - outMeshInfo[numMats - 1].numIndices;
                numMats++;
            }
        }
    }
    outMeshInfo[numMats - 1].numIndices = mesh->numTriangles - outMeshInfo[numMats - 1].numIndices;

    RWMESHGLOBAL(triStripListEntryFreeList) =
        RwFreeListCreate(sizeof(TriStripListEntry), (mesh->numTriangles / 10) + 5, 4);

    tempTriPtr = triPointers;
    triPointerIndex = 0;
    stripList.head = NULL;
    for (i = 0; i < numMats; i++)
    {
        triList = (RpBuildMeshTriangle *)RwMalloc(sizeof(RpBuildMeshTriangle) * outMeshInfo[i].numIndices, 0);
        for (j = 0; j < outMeshInfo[i].numIndices; j++)
        {
            triList[j] = **tempTriPtr++;
        }

        TriStripStripTris(triList, outMeshInfo[i].numIndices, &stripList, preprocess);
        TriStripJoin(&stripList, maintainWinding);

        stripPtr = stripList.head;
        while (stripPtr)
        {
            RwUInt32 bytes;

            bytes = sizeof(RpMesh) + (stripPtr->stripLen * sizeof(RxVertexIndex));
            meshEl = (RpMesh *)RwMalloc(bytes, 0);
            meshEl->material = outMeshInfo[i].material;
            meshEl->numIndices = stripPtr->stripLen;
            meshEl->indices = (RxVertexIndex *)(meshEl + 1);
            for (j = 0; j < meshEl->numIndices; j++)
            {
                meshEl->indices[j] = stripPtr->strip[j];
            }

            outMeshes[numOutMeshes] = meshEl;
            numOutMeshes++;
            stripPtr = stripPtr->next;
        }

        while (NULL != stripList.head)
        {
            stripPtr = stripList.head;
            stripList.head = stripPtr->next;
            RwFree(stripPtr->strip);
            stripPtr->strip = NULL;
            RwFreeListFree(RWMESHGLOBAL(triStripListEntryFreeList), stripPtr);
            stripPtr = NULL;
        }

        RwFree(triList);
        triList = NULL;
    }

    RwFreeListDestroy(RWMESHGLOBAL(triStripListEntryFreeList));
    RWMESHGLOBAL(triStripListEntryFreeList) = NULL;

    meshSize = sizeof(RpMeshHeader);
    totalIndices = 0;
    for (i = 0; i < numOutMeshes; i++)
    {
        RwUInt32 indexSize;

        indexSize = sizeof(RxVertexIndex) * outMeshes[i]->numIndices;
        meshSize += sizeof(RpMesh) + indexSize;
        totalIndices += outMeshes[i]->numIndices;
    }

    result = _rpMeshHeaderCreate(meshSize);
    result->flags = rpMESHHEADERTRISTRIP;
    result->numMeshes = numOutMeshes;
    result->serialNum = RWMESHGLOBAL(nextSerialNum);
    result->firstMeshOffset = 0;
    result->totalIndicesInMesh = totalIndices;
    RWMESHGLOBAL(nextSerialNum)++;

    meshEl = (RpMesh *)(result + 1);
    stripMeshInds = (RxVertexIndex *)(meshEl + numOutMeshes);
    for (i = 0; i < numOutMeshes; i++)
    {
        meshEl->indices = stripMeshInds;
        meshEl->numIndices = outMeshes[i]->numIndices;
        meshEl->material = outMeshes[i]->material;
        meshSize = (sizeof(RxVertexIndex) * outMeshes[i]->numIndices);
        memcpy(stripMeshInds, outMeshes[i]->indices, meshSize);
        stripMeshInds += meshEl->numIndices;
        RwFree(outMeshes[i]);
        outMeshes[i] = NULL;
        meshEl++;
    }

    RwFree(triPointers);
    triPointers = NULL;

    RwFree(outMeshes);
    outMeshes = NULL;

    RwFree(outMeshInfo);
    outMeshInfo = NULL;

    return result;
}

// Whether the four polygons share a vertex (four strip triangles around one vertex: a fan)
static RwBool _rpTriStripPolygonSharedVertex4(RpTriStripPolygon *poly1, RpTriStripPolygon *poly2,
                                              RpTriStripPolygon *poly3, RpTriStripPolygon *poly4)
{
    RwUInt32 i, j, k, l;

    for (i = 0; i < poly1->numEdges; i++)
    {
        for (j = 0; j < poly2->numEdges; j++)
        {
            if (poly1->vertIndex[i] == poly2->vertIndex[j])
            {
                break;
            }
        }

        if (j < poly2->numEdges)
        {
            for (k = 0; k < poly3->numEdges; k++)
            {
                if (poly1->vertIndex[i] == poly3->vertIndex[k])
                {
                    break;
                }
            }

            if (k < poly3->numEdges)
            {
                for (l = 0; l < poly4->numEdges; l++)
                {
                    if (poly1->vertIndex[i] == poly4->vertIndex[l])
                    {
                        break;
                    }
                }

                // original bug: l is tested against poly3's edge count, not poly4's (RenderWare's; harmless, as
                // every polygon is a triangle)
                if (l < poly3->numEdges)
                {
                    return TRUE;
                }
            }
        }
    }

    return FALSE;
}

// The vertex the three polygons share (the callers know there is one)
static RxVertexIndex _rpTriStripPolygonSharedVertex3(RpTriStripPolygon *polygon1, RpTriStripPolygon *polygon2,
                                                     RpTriStripPolygon *polygon3)
{
    RwUInt32 i, j, k;

    for (i = 0; i < polygon1->numEdges; i++)
    {
        for (j = 0; j < polygon2->numEdges; j++)
        {
            if (polygon1->vertIndex[i] == polygon2->vertIndex[j])
            {
                for (k = 0; k < polygon3->numEdges; k++)
                {
                    if (polygon1->vertIndex[i] == polygon3->vertIndex[k])
                    {
                        goto found;
                    }
                }
            }
        }
    }

found:
    return polygon1->vertIndex[i];
}

static RxVertexIndex _rpTriStripPolygonSharedVertex2(RpTriStripPolygon *polygon1, RpTriStripPolygon *polygon2)
{
    RwUInt32 i, j;

    for (i = 0; i < polygon1->numEdges; i++)
    {
        for (j = 0; j < polygon2->numEdges; j++)
        {
            if (polygon1->vertIndex[i] == polygon2->vertIndex[j])
            {
                goto found;
            }
        }
    }

found:
    return polygon1->vertIndex[i];
}

static RxVertexIndex _rpTriStripPolygonOtherSharedVertex2(RpTriStripPolygon *polygon1, RpTriStripPolygon *polygon2,
                                                          RxVertexIndex index)
{
    RwUInt32 i, j;

    for (i = 0; i < polygon1->numEdges; i++)
    {
        if (polygon1->vertIndex[i] != index)
        {
            for (j = 0; j < polygon2->numEdges; j++)
            {
                if (polygon1->vertIndex[i] == polygon2->vertIndex[j])
                {
                    goto found;
                }
            }
        }
    }

found:
    return polygon1->vertIndex[i];
}

static RxVertexIndex _rpTriStripPolygonOtherVertex(RpTriStripPolygon *polygon, RxVertexIndex index1,
                                                   RxVertexIndex index2)
{
    RwUInt32 i;

    for (i = 0; i < polygon->numEdges; i++)
    {
        if (polygon->vertIndex[i] != index1 && polygon->vertIndex[i] != index2)
        {
            break;
        }
    }

    return polygon->vertIndex[i];
}

// Flips every edge of the tunnel in or out of the strips: applies it, or undoes it
static void _rpTriStripTunnelEdges(RpTriStripTunnel *tunnel)
{
    RwUInt32 i;

    for (i = 0; i < tunnel->length; i++)
    {
        tunnel->edges[i]->strip = !tunnel->edges[i]->strip;
    }
}

static RwUInt32 _rpTriStripPolygonNumStripEdges(RpTriStripPolygon *polygon)
{
    RwUInt32 i;
    RwUInt32 numStripEdges = 0;

    for (i = 0; i < polygon->numEdges; i++)
    {
        if (polygon->edges[i]->strip)
        {
            numStripEdges++;
        }
    }

    return numStripEdges;
}

// Applies a tunnel and keeps polygonEndList up to date: a polygon is a strip's end while at most one of its edges is in
// a strip
static void _rpTriStripMeshComplementTunnel(RpTriStripMesh *mesh, RpTriStripTunnel *tunnel)
{
    RwUInt32 i;
    RpTriStripPolygon *polygon;
    RwUInt32 numStripEdges;

    _rpTriStripTunnelEdges(tunnel);

    for (i = 0; i <= tunnel->length; i++)
    {
        polygon = tunnel->polygons[i];
        numStripEdges = _rpTriStripPolygonNumStripEdges(polygon);

        if (polygon->inEndLink.next)
        {
            if (numStripEdges >= 2)
            {
                rwLinkListRemoveLLLink(&polygon->inEndLink);
                rwLLLinkInitialize(&polygon->inEndLink);
            }
        }
        else if (numStripEdges <= 1)
        {
            rwLinkListAddLLLink(&mesh->polygonEndList, &polygon->inEndLink);
        }
    }
}

// With the tunnel applied: FALSE if following the strips from any of its new strip edges comes back round (a loop)
static RwBool _rpTriStripTunnelCheckStrips(RpTriStripTunnel *tunnel)
{
    RpTriStripPolygon *curr, *polygon, *next, *temp;
    RwUInt32 i;

    for (i = 0; i < tunnel->length; i += 2)
    {
        polygon = tunnel->polygons[i];
        curr = tunnel->polygons[i | 1];
        next = RpTriStripPolygonFollowStrip(curr, polygon);

        while (next && polygon != next)
        {
            temp = RpTriStripPolygonFollowStrip(next, curr);
            curr = next;
            next = temp;
        }

        if (next)
        {
            return FALSE;
        }
    }

    return TRUE;
}

// The cost (tunnelData's costCB) of the strips through the tunnel's polygons, each strip counted once: costCB stamps
// its polygons with testFrame
static RwUInt32 _rpTriStripTunnelCost(RpTriStripTunnel *tunnel, RpTriStripTunnelData *tunnelData)
{
    static RwUInt32 testFrame = 1;
    RwUInt32 i;
    RwUInt32 cost;
    RpTriStripPolygon *polygon, *next, *next2;

    cost = 0;
    for (i = 0; i <= tunnel->length; i++)
    {
        polygon = tunnel->polygons[i];
        if (testFrame != polygon->testFrame)
        {
            next = RpTriStripPolygonFollowStrip(polygon, NULL);
            while (next)
            {
                next2 = RpTriStripPolygonFollowStrip(next, polygon);
                polygon = next;
                next = next2;
            }

            cost += tunnelData->costCB(polygon, testFrame, tunnelData->data);
        }
    }

    testFrame++;

    return cost;
}

// Whether applying the tunnel helps: an odd length must end on a strip's end, the strips it makes mustn't loop, and
// (from length 2) they must cost less than before. The tunnel is left unapplied
static RwBool _rpTriStripTunnelValid(RpTriStripTunnel *tunnel, RpTriStripTunnelData *tunnelData)
{
    RwBool result;

    if ((tunnel->length & 1) && !tunnel->polygons[tunnel->length]->inEndLink.next)
    {
        return FALSE;
    }

    _rpTriStripTunnelEdges(tunnel);
    result = _rpTriStripTunnelCheckStrips(tunnel);

    if (!result || tunnel->length < 2)
    {
        _rpTriStripTunnelEdges(tunnel);
    }
    else
    {
        RwUInt32 oldCost, newCost;

        newCost = _rpTriStripTunnelCost(tunnel, tunnelData);
        _rpTriStripTunnelEdges(tunnel);
        oldCost = _rpTriStripTunnelCost(tunnel, tunnelData);

        result = oldCost > newCost;
    }

    return result;
}

// A depth-first search from tunnel->polygons[0] (a strip's end) for a valid tunnel of up to maxLength edges: a path
// whose edges alternate between not in a strip and in one, through polygons it hasn't visited
static RwBool _rpTriStripTunnelFind(RpTriStripTunnel *tunnel, RpTriStripTunnelData *tunnelData,
                                    _rpTriStripTunnelStack *stack)
{
    _rpTriStripTunnelStack *top;
    RpTriStripPolygon *polygon;
    RpTriStripEdge *edge;
    RwBool strip;
    RwUInt32 i, j;

    top = stack;
    for (i = 0; i < tunnel->polygons[0]->numEdges; i++)
    {
        edge = tunnel->polygons[0]->edges[i];

        if (!edge->strip)
        {
            polygon = tunnel->polygons[0] == edge->poly1 ? edge->poly2 : edge->poly1;

            if (polygon)
            {
                top->edge = edge;
                top->polygon = polygon;
                top->length = 1;
                top++;
            }
        }
    }

    while (top > stack)
    {
        top--;

        tunnel->length = top->length;
        tunnel->edges[tunnel->length - 1] = top->edge;
        tunnel->polygons[tunnel->length] = top->polygon;
        strip = tunnel->length & 1;

        if (_rpTriStripTunnelValid(tunnel, tunnelData))
        {
            return TRUE;
        }

        if (tunnel->length < tunnel->maxLength)
        {
            polygon = tunnel->polygons[tunnel->length];
            for (i = 0; i < polygon->numEdges; i++)
            {
                edge = polygon->edges[i];

                if (strip == edge->strip && edge != tunnel->edges[tunnel->length - 1])
                {
                    top->polygon = polygon == edge->poly1 ? edge->poly2 : edge->poly1;

                    if (top->polygon)
                    {
                        for (j = 0; j <= tunnel->length; j++)
                        {
                            if (top->polygon == tunnel->polygons[j])
                            {
                                break;
                            }
                        }

                        if (j > tunnel->length)
                        {
                            top->length = tunnel->length + 1;
                            top->edge = edge;
                            top++;
                        }
                    }
                }
            }
        }
    }

    return FALSE;
}

// Whether index1 then index2 runs the way winding wants round the polygon: 1 its own order, 2 the other way
static RwBool _rpTriStripPolygonWindingCorrect(RpTriStripPolygon *polygon, RxVertexIndex index1, RxVertexIndex index2,
                                               RwUInt32 winding)
{
    RwUInt32 i;

    for (i = 0; i < polygon->numEdges; i++)
    {
        if (index1 == polygon->vertIndex[i])
        {
            break;
        }
    }

    if (index2 == polygon->vertIndex[(i + 1) % polygon->numEdges])
    {
        return (winding == 1);
    }

    return (winding == 2);
}

// The polygon's vertex that isn't one of the three (index1 if it has none other), and whether it has index2
static RwBool _rpTriStripPolygonStripIndex(RpTriStripPolygon *polygon, RxVertexIndex index1, RxVertexIndex index2,
                                           RxVertexIndex index3, RxVertexIndex *index)
{
    RwUInt32 i;
    RwBool tristrip = FALSE;

    *index = index1;
    for (i = 0; i < polygon->numEdges; i++)
    {
        if (index1 == polygon->vertIndex[i] || index2 == polygon->vertIndex[i] || index3 == polygon->vertIndex[i])
        {
            if (index2 == polygon->vertIndex[i])
            {
                tristrip = TRUE;
            }
        }
        else
        {
            *index = polygon->vertIndex[i];
        }
    }

    return tristrip;
}

static RwUInt32 _rpTriStripPolygonSharedVertices(RpTriStripPolygon *polygon1, RpTriStripPolygon *polygon2)
{
    RwUInt32 numShared = 0;
    RwUInt32 i, j;

    for (i = 0; i < polygon1->numEdges; i++)
    {
        for (j = 0; j < polygon2->numEdges; j++)
        {
            if (polygon1->vertIndex[i] == polygon2->vertIndex[j])
            {
                numShared++;
                break;
            }
        }
    }

    return numShared;
}

// The polygon's neighbours still free (linked by inFreeLink, into RpTriStripMeshQuick's adjacency lists)
static RwUInt32 _rpTriStripPolygonAdjCount(RpTriStripPolygon *polygon)
{
    RwUInt32 i;
    RwUInt32 adj = 0;

    for (i = 0; i < polygon->numEdges; i++)
    {
        RpTriStripEdge *edge = polygon->edges[i];

        if ((edge->poly1 && edge->poly1 != polygon && edge->poly1->inFreeLink.next) ||
            (edge->poly2 && edge->poly2 != polygon && edge->poly2->inFreeLink.next))
        {
            adj++;
        }
    }

    return adj;
}

// The edge to leave polygon by after entering it across edge: one to a free polygon this walk (testFrame) hasn't
// visited, preferring an edge without otherIndex, the vertex the last two edges share (no swap needed)
static RpTriStripEdge *_rpTriStripEdgeFindNext(RpTriStripEdge *edge, RpTriStripPolygon *polygon,
                                               RxVertexIndex otherIndex, RwUInt32 testFrame)
{
    RwUInt32 i;
    RpTriStripEdge *testEdge;
    RpTriStripPolygon *testPolygon;

    for (i = 0; i < 3; i++)
    {
        testEdge = polygon->edges[i];
        if (testEdge != edge && testEdge->vert1 != otherIndex && testEdge->vert2 != otherIndex)
        {
            testPolygon = testEdge->poly1 == polygon ? testEdge->poly2 : testEdge->poly1;
            if (testPolygon && testPolygon->testFrame != testFrame && testPolygon->inFreeLink.next)
            {
                return testEdge;
            }
        }
    }

    for (i = 0; i < 3; i++)
    {
        testEdge = polygon->edges[i];
        if (testEdge != edge)
        {
            testPolygon = testEdge->poly1 == polygon ? testEdge->poly2 : testEdge->poly1;
            if (testPolygon && testPolygon->testFrame != testFrame && testPolygon->inFreeLink.next)
            {
                return testEdge;
            }
        }
    }

    return NULL;
}

// Builds the polygons and edges of one material's triangles (degenerate ones left out), every polygon a strip of its
// own (on polygonEndList); an edge is shared by at most two polygons, the second one with the same two vertices and
// two vertices in common with the first
static RpTriStripMesh *_rpTriStripMeshCreate(RpBuildMeshTriangle **triangles, RwUInt32 numTriangles)
{
    RwUInt32 i, j;
    RpTriStripMesh *mesh;
    RpTriStripEdge *edge, *testEdge;
    RpTriStripPolygon *poly;
    _rpTriStripVertex *vertices;
    _rpTriStripEdge *edges, *nextEdge;
    RwUInt32 numVertices;

    numVertices = 0;
    for (i = 0; i < numTriangles; i++)
    {
        for (j = 0; j < 3; j++)
        {
            if (triangles[i]->vertIndex[j] > numVertices)
            {
                numVertices = triangles[i]->vertIndex[j];
            }
        }
    }

    // The largest index, not the count: edges are looked up at their smaller vertex, which is always below it
    vertices = (_rpTriStripVertex *)RwMalloc(numVertices * sizeof(_rpTriStripVertex), 0);
    for (i = 0; i < numVertices; i++)
    {
        rwLinkListInitialize(&vertices[i].triangleList);
    }

    nextEdge = edges = (_rpTriStripEdge *)RwMalloc(numTriangles * 3 * sizeof(_rpTriStripEdge), 0);

    mesh = (RpTriStripMesh *)RwMalloc(
        sizeof(RpTriStripMesh) + numTriangles * (sizeof(RpTriStripPolygon) + 3 * sizeof(RpTriStripEdge)), 0);
    mesh->numPolygons = numTriangles;
    rwLinkListInitialize(&mesh->polygonEndList);
    rwLinkListInitialize(&mesh->polygonFreeList);
    rwLinkListInitialize(&mesh->polygonUsedList);
    rwLinkListInitialize(&mesh->edgeFreeList);
    rwLinkListInitialize(&mesh->edgeUsedList);

    poly = (RpTriStripPolygon *)(mesh + 1);
    edge = (RpTriStripEdge *)(poly + numTriangles);

    for (i = 0; i < numTriangles; i++)
    {
        poly->vertIndex[0] = triangles[i]->vertIndex[0];
        poly->vertIndex[1] = triangles[i]->vertIndex[1];
        poly->vertIndex[2] = triangles[i]->vertIndex[2];

        /* Bitwise &: one branch in the IR (50%), which gives the edge search the original's frequency */
        if ((poly->vertIndex[0] != poly->vertIndex[1]) & (poly->vertIndex[1] != poly->vertIndex[2]) &
            (poly->vertIndex[2] != poly->vertIndex[0]))
        {
            rwLinkListAddLLLink(&mesh->polygonUsedList, &poly->inUsedLink);
            rwLinkListAddLLLink(&mesh->polygonEndList, &poly->inEndLink);
            poly->numEdges = 3;
            poly->testFrame = 0;

            for (j = 0; j < 3; j++)
            {
                RxVertexIndex index1, index2;
                _rpTriStripVertex *vertex;
                RwLLLink *curr, *end;

                index1 = poly->vertIndex[j];
                index2 = poly->vertIndex[(j + 1) % 3];
                if (index1 > index2)
                {
                    index1 ^= index2;
                    index2 ^= index1;
                    index1 ^= index2;
                }
                vertex = &vertices[index1];

                curr = rwLinkListGetFirstLLLink(&vertex->triangleList);
                end = rwLinkListGetTerminator(&vertex->triangleList);
                while (curr != end)
                {
                    testEdge = rwLLLinkGetData(curr, _rpTriStripEdge, inVertexLink)->edge;
                    if (index2 == testEdge->vert2 && NULL == testEdge->poly2 &&
                        2 == _rpTriStripPolygonSharedVertices(poly, testEdge->poly1))
                    {
                        break;
                    }
                    curr = rwLLLinkGetNext(curr);
                }

                if (curr != end)
                {
                    poly->edges[j] = testEdge;
                    testEdge->poly2 = poly;
                }
                else
                {
                    rwLinkListAddLLLink(&mesh->edgeUsedList, &edge->inUsedLink);
                    poly->edges[j] = edge;
                    edge->poly1 = poly;
                    edge->poly2 = NULL;
                    edge->vert1 = index1;
                    edge->vert2 = index2;
                    edge->strip = FALSE;

                    nextEdge->edge = edge;
                    rwLinkListAddLLLink(&vertex->triangleList, &nextEdge->inVertexLink);
                    nextEdge++;
                    edge++;
                }
            }

            poly++;
        }
    }

    RwFree(edges);
    RwFree(vertices);

    return mesh;
}

// The strip that starts at an end polygon: its first three polygons (NULL past its end) and its first three vertices
static void _rpTriStripGetStrip(RwLLLink *link, RpTriStripPolygon **polygon1, RpTriStripPolygon **polygon2,
                                RpTriStripPolygon **polygon3, RxVertexIndex *index1, RxVertexIndex *index2,
                                RxVertexIndex *index3)
{
    *polygon1 = rwLLLinkGetData(link, RpTriStripPolygon, inEndLink);
    *polygon2 = RpTriStripPolygonFollowStrip(*polygon1, NULL);
    if (!*polygon2)
    {
        *index1 = (*polygon1)->vertIndex[0];
        *index2 = (*polygon1)->vertIndex[1];
        *index3 = (*polygon1)->vertIndex[2];
        *polygon3 = NULL;
    }
    else
    {
        *polygon3 = RpTriStripPolygonFollowStrip(*polygon2, *polygon1);
        if (!*polygon3)
        {
            *index3 = _rpTriStripPolygonSharedVertex2(*polygon1, *polygon2);
        }
        else
        {
            *index3 = _rpTriStripPolygonSharedVertex3(*polygon1, *polygon2, *polygon3);
        }

        *index2 = _rpTriStripPolygonOtherSharedVertex2(*polygon1, *polygon2, *index3);

        *index1 = _rpTriStripPolygonOtherVertex(*polygon1, *index2, *index3);
    }
}

// Writes the strips of inMesh as one strip into outMesh's indices, joined by degenerate triangles. winding is 0 when
// it's ignored, else the order (1 or 2, _rpTriStripPolygonWindingCorrect) the next triangle's first two vertices must
// have, flipped (winding ^= 3) as triangles go out. It prefers, as the next strip, one that starts on the last index
// written
static void _rpTriStripMeshCreateOutput(RpTriStripMesh *inMesh, RpMesh *outMesh, RpTriStripData *data)
{
    RwLLLink *curr, *end;
    RpTriStripPolygon *polygon1 = NULL, *polygon2 = NULL, *polygon3 = NULL;
    RwUInt32 winding;
    RxVertexIndex *indices;
    RxVertexIndex index1, index2, index3;
    RxVertexIndex index, testIndex;

    winding = data->ignoreWinding ? 0 : 1;
    indices = outMesh->indices;
    curr = end = rwLinkListGetTerminator(&inMesh->polygonEndList);

    for (;;)
    {
        if (curr == end)
        {
            for (curr = rwLinkListGetFirstLLLink(&inMesh->polygonEndList); curr != end; curr = rwLLLinkGetNext(curr))
            {
                _rpTriStripGetStrip(curr, &polygon1, &polygon2, &polygon3, &index1, &index2, &index3);
                if (!winding || _rpTriStripPolygonWindingCorrect(polygon1, index1, index2, winding))
                {
                    if (winding)
                    {
                        winding ^= 3;
                    }

                    if (indices != outMesh->indices)
                    {
                        *indices = indices[-1];
                        indices++;
                        *indices++ = index1;
                    }

                    break;
                }
            }
        }

        if (curr == end)
        {
            curr = rwLinkListGetFirstLLLink(&inMesh->polygonEndList);
            if (curr == end)
            {
                break;
            }

            _rpTriStripGetStrip(curr, &polygon1, &polygon2, &polygon3, &index1, &index2, &index3);
            if (indices != outMesh->indices)
            {
                *indices = indices[-1];
                indices++;
                *indices++ = index1;
            }
            *indices++ = index1;
        }

        *indices++ = index1;
        *indices++ = index2;
        *indices++ = index3;

        while (NULL != polygon2)
        {
            polygon1 = polygon2;
            polygon2 = polygon3;
            polygon3 = polygon2 ? RpTriStripPolygonFollowStrip(polygon2, polygon1) : NULL;

            if (polygon1->inEndLink.next)
            {
                rwLinkListRemoveLLLink(&polygon1->inEndLink);
                rwLLLinkInitialize(&polygon1->inEndLink);
            }

            if (_rpTriStripPolygonStripIndex(polygon1, indices[-3], indices[-2], indices[-1], &index))
            {
                if (winding)
                {
                    if (_rpTriStripPolygonWindingCorrect(polygon1, indices[-2], indices[-1], winding))
                    {
                        winding ^= 3;
                    }
                    else
                    {
                        *indices = indices[-2];
                        indices++;
                        *indices = indices[-1];
                        indices++;
                        *indices = indices[-3];
                        indices++;
                    }
                }
                *indices++ = index;
            }
            else if (NULL == polygon2 ||
                     _rpTriStripPolygonStripIndex(polygon2, indices[-3], indices[-1], index, &testIndex))
            {
                indices[0] = indices[-1];
                indices[-1] = indices[-3];
                indices++;
                if (winding)
                {
                    if (!_rpTriStripPolygonWindingCorrect(polygon1, indices[-2], indices[-1], winding ^ 3))
                    {
                        indices[1] = indices[-2];
                        indices[2] = indices[-1];
                        indices[0] = indices[-1];
                        indices[-2] = indices[-1];
                        indices += 3;
                        winding ^= 3;
                    }
                }
                *indices++ = index;
            }
            else if (NULL == polygon3 ||
                     _rpTriStripPolygonStripIndex(polygon3, indices[-3], index, testIndex, &testIndex))
            {
                index1 = indices[-3];
                *indices = indices[-1];
                indices++;
                if (winding)
                {
                    if (_rpTriStripPolygonWindingCorrect(polygon1, indices[-1], index1, winding))
                    {
                        winding ^= 3;
                    }
                    else
                    {
                        *indices = indices[-1];
                        indices++;
                    }
                }
                *indices++ = index1;
                *indices++ = index;
            }
            else
            {
                index1 = indices[-3];
                *indices = indices[-1];
                indices++;
                if (winding)
                {
                    if (_rpTriStripPolygonWindingCorrect(polygon1, indices[-1], index, winding))
                    {
                        winding ^= 3;
                    }
                    else
                    {
                        *indices = indices[-1];
                        indices++;
                    }
                }
                *indices++ = index;
                *indices++ = index1;
            }
        }

        rwLinkListRemoveLLLink(curr);
        rwLLLinkInitialize(curr);

        for (curr = rwLinkListGetFirstLLLink(&inMesh->polygonEndList); curr != end; curr = rwLLLinkGetNext(curr))
        {
            _rpTriStripGetStrip(curr, &polygon1, &polygon2, &polygon3, &index1, &index2, &index3);
            if (index1 == indices[-1])
            {
                if (!winding || _rpTriStripPolygonWindingCorrect(polygon1, index1, index2, winding))
                {
                    if (winding)
                    {
                        winding ^= 3;
                    }

                    break;
                }
            }
        }

        if (curr == end && winding)
        {
            for (curr = rwLinkListGetFirstLLLink(&inMesh->polygonEndList); curr != end; curr = rwLLLinkGetNext(curr))
            {
                _rpTriStripGetStrip(curr, &polygon1, &polygon2, &polygon3, &index1, &index2, &index3);
                if (index1 == indices[-1])
                {
                    *indices++ = index1;
                    break;
                }
            }
        }

        if (curr == end)
        {
            for (curr = rwLinkListGetFirstLLLink(&inMesh->polygonEndList); curr != end; curr = rwLLLinkGetNext(curr))
            {
                _rpTriStripGetStrip(curr, &polygon1, &polygon2, &polygon3, &index1, &index2, &index3);
                if (index1 == indices[-2])
                {
                    if (!winding || _rpTriStripPolygonWindingCorrect(polygon1, index1, index2, winding ^ 3))
                    {
                        *indices++ = index1;
                        break;
                    }
                }

                if (index2 == indices[-1])
                {
                    if (!winding || _rpTriStripPolygonWindingCorrect(polygon1, index1, index2, winding ^ 3))
                    {
                        *indices++ = index2;
                        break;
                    }
                }
            }
        }

        if (winding && curr == end)
        {
            for (curr = rwLinkListGetFirstLLLink(&inMesh->polygonEndList); curr != end; curr = rwLLLinkGetNext(curr))
            {
                _rpTriStripGetStrip(curr, &polygon1, &polygon2, &polygon3, &index1, &index2, &index3);
                if (index1 == indices[-2])
                {
                    winding ^= 3;
                    *indices++ = index1;
                    *indices++ = index1;
                    break;
                }

                if (index2 == indices[-1])
                {
                    winding ^= 3;
                    *indices++ = index2;
                    *indices++ = index2;
                    break;
                }
            }
        }
    }

    outMesh->numIndices = indices - outMesh->indices;
}

// Every triangle a strip of its own
RpMeshHeader *RpBuildMeshGenerateTrivialTriStrip(RpBuildMesh *buildMesh, void *data __attribute__((unused)))
{
    /* Two stores take result off mem2reg's quick path, which puts numStrips' loop phi before meshTriangles' (the
     * original's register order); the DWARF lists no other local that could */
    RpMeshHeader *result = NULL;
    RpBuildMeshTriangle *meshTriangles;
    RwUInt32 numIndices;
    RwUInt32 numTriangles;
    RwInt32 numStrips;
    RwUInt32 meshSize;
    RxVertexIndex *FillStripInds;
    RpMesh *FillStripEl;

    numTriangles = buildMesh->numTriangles;
    meshTriangles = buildMesh->meshTriangles;
    numStrips = numTriangles;
    numIndices = numTriangles * 3;

    meshSize = sizeof(RpMeshHeader) + numStrips * sizeof(RpMesh) + numIndices * sizeof(RxVertexIndex);
    result = _rpMeshHeaderCreate(meshSize);
    memset(result, 0xCD, meshSize);  // a fill that shows bytes left unwritten

    result->flags = rpMESHHEADERTRISTRIP;
    result->numMeshes = numStrips;
    result->serialNum = 0;
    result->totalIndicesInMesh = numIndices;
    result->firstMeshOffset = 0;

    FillStripEl = (RpMesh *)(result + 1);
    FillStripInds = (RxVertexIndex *)(FillStripEl + numStrips);
    while (--numStrips >= 0)
    {
        FillStripEl->indices = FillStripInds;
        FillStripEl->numIndices = 3;
        FillStripEl->material = meshTriangles->material;
        *FillStripInds++ = meshTriangles->vertIndex[0];
        *FillStripInds++ = meshTriangles->vertIndex[1];
        *FillStripInds++ = meshTriangles->vertIndex[2];
        FillStripEl++;
        meshTriangles++;
    }

    return result;
}

RpMeshHeader *RpBuildMeshGenerateDefaultTriStrip(RpBuildMesh *buildMesh, void *data __attribute__((unused)))
{
    return TriStripMeshGenerate(buildMesh, FALSE, TRUE);
}

RpMeshHeader *RpBuildMeshGenerateDefaultIgnoreWindingTriStrip(RpBuildMesh *buildMesh,
                                                              void *data __attribute__((unused)))
{
    return TriStripMeshGenerate(buildMesh, FALSE, FALSE);
}

RpMeshHeader *RpBuildMeshGeneratePreprocessTriStrip(RpBuildMesh *buildMesh, void *data __attribute__((unused)))
{
    return TriStripMeshGenerate(buildMesh, TRUE, TRUE);
}

RpMeshHeader *RpBuildMeshGeneratePreprocessIgnoreWindingTriStrip(RpBuildMesh *buildMesh,
                                                                 void *data __attribute__((unused)))
{
    return TriStripMeshGenerate(buildMesh, TRUE, FALSE);
}

// TriStripStripTris that, for each strip, tries every triangle with neighbours and each of its edges (as a trial) and
// starts from the one with the best score
static RwBool TriStripStripTrisExhaustive(RpBuildMeshTriangle *triList, RwUInt32 numTris, TriStripList *stripList)
{
    Edge *edgelist = NULL;
    TriStripListEntry *newStrip, *buildStrip, *revBuildStrip;
    RwUInt32 i;
    RwUInt32 trisUsed = 0;
    TriBinList binListArray[4];
    TriBinEntry **binEntryArray;
    Edge *nextEdge = NULL;
    Edge *firstEdge = NULL;
    RwUInt32 offset = 0;
    MeshOpFreeLists meshOpFreeLists;
    TriBinEntry *bestTri;
    RwInt32 bestLength = 0;

    binListArray[0].head = NULL;
    binListArray[1].head = NULL;
    binListArray[2].head = NULL;
    binListArray[3].head = NULL;

    meshOpFreeLists.binEntryFreeList = NULL;
    meshOpFreeLists.edgeFreeList = NULL;

    binEntryArray = TriStripBinEntryArrayCreate(numTris, &meshOpFreeLists, &edgelist, triList);

    for (i = 0; i < numTris; i++)
    {
        binEntryArray[i]->next = binListArray[binEntryArray[i]->adjCount].head;
        if (binEntryArray[i]->next)
        {
            binEntryArray[i]->next->prev = binEntryArray[i];
        }
        binListArray[binEntryArray[i]->adjCount].head = binEntryArray[i];
        binEntryArray[i]->prev = NULL;
    }

    buildStrip = (TriStripListEntry *)RwFreeListAlloc(RWMESHGLOBAL(triStripListEntryFreeList), 0);
    buildStrip->stripSize = (numTris * 2) + 2;
    buildStrip->stripLen = 0;
    buildStrip->strip = (RwUInt16 *)RwMalloc(sizeof(RwUInt32) * buildStrip->stripSize, 0);

    revBuildStrip = (TriStripListEntry *)RwFreeListAlloc(RWMESHGLOBAL(triStripListEntryFreeList), 0);
    revBuildStrip->stripSize = (numTris * 2) + 2;
    revBuildStrip->stripLen = 0;
    revBuildStrip->strip = (RwUInt16 *)RwMalloc(sizeof(RwUInt32) * revBuildStrip->stripSize, 0);

    while (trisUsed < numTris)
    {
        if (binListArray[0].head)
        {
            RwUInt32 tri = binListArray[0].head->tri;

            newStrip = (TriStripListEntry *)RwFreeListAlloc(RWMESHGLOBAL(triStripListEntryFreeList), 0);
            newStrip->next = stripList->head;
            stripList->head = newStrip;
            newStrip->stripSize = 3;
            newStrip->stripLen = 3;
            newStrip->strip = (RwUInt16 *)RwMalloc(sizeof(RwUInt32) * 3, 0);
            newStrip->strip[0] = triList[tri].vertIndex[0];
            newStrip->strip[1] = triList[tri].vertIndex[1];
            newStrip->strip[2] = triList[tri].vertIndex[2];
            binListArray[0].head->used = TRUE;
            binListArray[0].head = binListArray[0].head->next;
            if (binListArray[0].head)
            {
                binListArray[0].head->prev = NULL;
            }
            trisUsed++;
        }
        else
        {
            RpBuildMeshTriangle *source;
            RwInt32 startTrisUsed = trisUsed;

            bestLength = -0x7FFFFFFF - 1;
            /* bestTri's first location is the register holding the null stored to binListArray[0].head here */
            bestTri = NULL;
            for (i = 1; i < 4; i++)
            {
                TriBinEntry *entry = binListArray[i].head;

                while (entry)
                {
                    RwUInt32 j;
                    RwInt32 length;

                    for (j = 0; j < 3; j++)
                    {
                        if (EDGEAVAIL(entry->edge[(1 + j) % 3]))
                        {
                            RwUInt32 k;

                            for (k = 0; k < numTris; k++)
                            {
                                binEntryArray[k]->used2 = binEntryArray[k]->used;
                            }

                            switch (j)
                            {
                            case 0:
                                nextEdge = entry->edge[1];
                                firstEdge = entry->edge[0];
                                break;
                            case 1:
                                nextEdge = entry->edge[2];
                                firstEdge = entry->edge[1];
                                break;
                            case 2:
                                nextEdge = entry->edge[0];
                                firstEdge = entry->edge[2];
                                break;
                            }

                            source = &triList[entry->tri];

                            buildStrip->strip[0] = source->vertIndex[(0 + j) % 3];
                            buildStrip->strip[1] = source->vertIndex[(1 + j) % 3];
                            buildStrip->strip[2] = source->vertIndex[(2 + j) % 3];
                            buildStrip->stripLen = 3;

                            TriStripMarkTriUsed(entry, binListArray, 1);
                            trisUsed =
                                startTrisUsed + 1 + TriStripFollow(buildStrip, nextEdge, binListArray, triList, 1);
                            // The score: the strip's triangles less the indices it has beyond one per triangle
                            // (two, plus one for each swap)
                            length = (trisUsed - startTrisUsed) - (buildStrip->stripLen - (trisUsed - startTrisUsed));

                            if (length > bestLength)
                            {
                                bestTri = entry;
                                offset = j;
                                bestLength = length;
                            }
                        }
                    }

                    entry = entry->next;
                }
            }

            switch (offset)
            {
            case 0:
                nextEdge = bestTri->edge[1];
                firstEdge = bestTri->edge[0];
                break;
            case 1:
                nextEdge = bestTri->edge[2];
                firstEdge = bestTri->edge[1];
                break;
            case 2:
                nextEdge = bestTri->edge[0];
                firstEdge = bestTri->edge[2];
                break;
            }

            source = &triList[bestTri->tri];

            buildStrip->strip[0] = source->vertIndex[(0 + offset) % 3];
            buildStrip->strip[1] = source->vertIndex[(1 + offset) % 3];
            buildStrip->strip[2] = source->vertIndex[(2 + offset) % 3];
            buildStrip->stripLen = 3;

            TriStripMarkTriUsed(bestTri, binListArray, 4);
            trisUsed = startTrisUsed + 1;
            trisUsed += TriStripFollow(buildStrip, nextEdge, binListArray, triList, 4);

            if (EDGEAVAIL(firstEdge))
            {
                revBuildStrip->strip[0] = buildStrip->strip[1];
                revBuildStrip->strip[1] = buildStrip->strip[0];
                revBuildStrip->stripLen = 2;
                trisUsed += TriStripFollow(revBuildStrip, firstEdge, binListArray, triList, 4);

                if (revBuildStrip->stripLen & 1)
                {
                    revBuildStrip->strip[revBuildStrip->stripLen] = revBuildStrip->strip[revBuildStrip->stripLen - 2];
                    revBuildStrip->stripLen++;
                }

                newStrip = (TriStripListEntry *)RwFreeListAlloc(RWMESHGLOBAL(triStripListEntryFreeList), 0);
                newStrip->next = stripList->head;
                stripList->head = newStrip;
                newStrip->stripSize = buildStrip->stripLen + revBuildStrip->stripLen - 2;
                newStrip->stripLen = 0;
                newStrip->strip = (RwUInt16 *)RwMalloc(sizeof(RwUInt32) * newStrip->stripSize, 0);
                while (revBuildStrip->stripLen > 2)
                {
                    newStrip->strip[newStrip->stripLen] = revBuildStrip->strip[revBuildStrip->stripLen - 1];
                    newStrip->stripLen++;
                    revBuildStrip->stripLen--;
                }
                memcpy(&newStrip->strip[newStrip->stripLen], buildStrip->strip,
                       sizeof(RwUInt32) * buildStrip->stripLen);
                newStrip->stripLen = newStrip->stripSize;
            }
            else
            {
                newStrip = (TriStripListEntry *)RwFreeListAlloc(RWMESHGLOBAL(triStripListEntryFreeList), 0);
                newStrip->next = stripList->head;
                stripList->head = newStrip;
                newStrip->stripSize = buildStrip->stripLen;
                newStrip->stripLen = buildStrip->stripLen;
                newStrip->strip = (RwUInt16 *)RwMalloc(sizeof(RwUInt32) * buildStrip->stripLen, 0);
                memcpy(newStrip->strip, buildStrip->strip, buildStrip->stripLen * sizeof(RwUInt32));
            }
        }
    }

    RwFree(revBuildStrip->strip);
    revBuildStrip->strip = NULL;
    RwFreeListFree(RWMESHGLOBAL(triStripListEntryFreeList), revBuildStrip);
    /* The NULL stores fill the line table's gaps; buildStrip's only location is the next use of a null
     * TriStripListEntry pointer in the caller, where its dangling null dbg.value lands */
    revBuildStrip = NULL;

    RwFree(buildStrip->strip);
    buildStrip->strip = NULL;
    RwFreeListFree(RWMESHGLOBAL(triStripListEntryFreeList), buildStrip);
    buildStrip = NULL;

    TriStripBinEntryArrayDestroy(numTris, &meshOpFreeLists, edgelist, binEntryArray);

    return TRUE;
}

static RpMeshHeader *BuildMeshGenerateExhaustiveTriStrip(RpBuildMesh *buildMesh, void *data __attribute__((unused)),
                                                         RwBool maintainWinding)
{
    RpMeshHeader *result;
    RpBuildMeshTriangle **triPointers;
    RpMesh *meshEl;
    RwUInt32 i;
    RwUInt32 j;
    RwUInt32 numMats;
    RwUInt32 meshSize;
    RwUInt32 triPointerIndex;
    RpBuildMeshTriangle **tempTriPtr;
    RpBuildMeshTriangle *triList;
    TriStripList stripList;
    TriStripListEntry *stripPtr;
    RwUInt16 numOutMeshes = 0;
    RwUInt16 numAllocatedOutMeshes = 0;
    RxVertexIndex *stripMeshInds;
    RpMesh **outMeshes;
    RpMesh *outMeshInfo = NULL;
    RwUInt32 totalIndices;

    triPointers = (RpBuildMeshTriangle **)RwMalloc(sizeof(RpBuildMeshTriangle *) * buildMesh->numTriangles, 0);
    if (!triPointers)
    {
        return NULL;
    }

    for (i = 0; i < buildMesh->numTriangles; i++)
    {
        triPointers[i] = &(buildMesh->meshTriangles[i]);
    }

    qsort(triPointers, buildMesh->numTriangles, sizeof(RpBuildMeshTriangle *), SortPolygons);

    numMats = 1;
    if (buildMesh->numTriangles > 1)
    {
        RpMaterial *lastMat = triPointers[0]->material;

        for (i = 1; i < buildMesh->numTriangles; i++)
        {
            if (triPointers[i]->material != lastMat)
            {
                numMats++;
                lastMat = triPointers[i]->material;
            }
        }
    }

    outMeshes = (RpMesh **)RwMalloc(sizeof(RpMesh *) * numMats, 0);
    outMeshInfo = (RpMesh *)RwMalloc(sizeof(RpMesh) * numMats, 0);

    numMats = 1;
    outMeshInfo[0].material = triPointers[0]->material;
    outMeshInfo[0].numIndices = 0;
    outMeshInfo[0].indices = NULL;
    if (buildMesh->numTriangles > 1)
    {
        for (i = 0; i < buildMesh->numTriangles - 1; i++)
        {
            if (triPointers[i]->material != triPointers[i + 1]->material)
            {
                outMeshInfo[numMats].material = triPointers[i + 1]->material;
                outMeshInfo[numMats].numIndices = i + 1;
                outMeshInfo[numMats].indices = NULL;
                outMeshInfo[numMats - 1].numIndices = (i + 1) - outMeshInfo[numMats - 1].numIndices;
                numMats++;
            }
        }
    }
    outMeshInfo[numMats - 1].numIndices = buildMesh->numTriangles - outMeshInfo[numMats - 1].numIndices;

    RWMESHGLOBAL(triStripListEntryFreeList) =
        RwFreeListCreate(sizeof(TriStripListEntry), (buildMesh->numTriangles / 10) + 5, 4);

    tempTriPtr = triPointers;
    triPointerIndex = 0;
    stripList.head = NULL;
    for (i = 0; i < numMats; i++)
    {
        triList = (RpBuildMeshTriangle *)RwMalloc(sizeof(RpBuildMeshTriangle) * outMeshInfo[i].numIndices, 0);
        for (j = 0; j < outMeshInfo[i].numIndices; j++)
        {
            triList[j] = **tempTriPtr++;
        }

        TriStripStripTrisExhaustive(triList, outMeshInfo[i].numIndices, &stripList);
        TriStripJoin(&stripList, maintainWinding);

        stripPtr = stripList.head;
        while (stripPtr)
        {
            RwUInt32 bytes;

            bytes = sizeof(RpMesh) + (stripPtr->stripLen * sizeof(RxVertexIndex));
            meshEl = (RpMesh *)RwMalloc(bytes, 0);
            meshEl->material = outMeshInfo[i].material;
            meshEl->numIndices = stripPtr->stripLen;
            meshEl->indices = (RxVertexIndex *)(meshEl + 1);
            for (j = 0; j < meshEl->numIndices; j++)
            {
                meshEl->indices[j] = stripPtr->strip[j];
            }

            outMeshes[numOutMeshes] = meshEl;
            numOutMeshes++;
            stripPtr = stripPtr->next;
        }

        while (NULL != stripList.head)
        {
            stripPtr = stripList.head;
            stripList.head = stripPtr->next;
            RwFree(stripPtr->strip);
            stripPtr->strip = NULL;
            RwFreeListFree(RWMESHGLOBAL(triStripListEntryFreeList), stripPtr);
            stripPtr = NULL;
        }

        RwFree(triList);
        triList = NULL;
    }

    RwFreeListDestroy(RWMESHGLOBAL(triStripListEntryFreeList));
    RWMESHGLOBAL(triStripListEntryFreeList) = NULL;

    meshSize = sizeof(RpMeshHeader);
    totalIndices = 0;
    for (i = 0; i < numOutMeshes; i++)
    {
        RwUInt32 indexSize;

        indexSize = sizeof(RxVertexIndex) * outMeshes[i]->numIndices;
        meshSize += sizeof(RpMesh) + indexSize;
        totalIndices += outMeshes[i]->numIndices;
    }

    result = _rpMeshHeaderCreate(meshSize);
    result->flags = rpMESHHEADERTRISTRIP;
    result->numMeshes = numOutMeshes;
    result->serialNum = RWMESHGLOBAL(nextSerialNum);
    result->firstMeshOffset = 0;
    result->totalIndicesInMesh = totalIndices;
    RWMESHGLOBAL(nextSerialNum)++;

    meshEl = (RpMesh *)(result + 1);
    stripMeshInds = (RxVertexIndex *)(meshEl + numOutMeshes);
    for (i = 0; i < numOutMeshes; i++)
    {
        meshEl->indices = stripMeshInds;
        meshEl->numIndices = outMeshes[i]->numIndices;
        meshEl->material = outMeshes[i]->material;
        meshSize = (sizeof(RxVertexIndex) * outMeshes[i]->numIndices);
        memcpy(stripMeshInds, outMeshes[i]->indices, meshSize);
        stripMeshInds += meshEl->numIndices;
        RwFree(outMeshes[i]);
        outMeshes[i] = NULL;
        meshEl++;
    }

    RwFree(triPointers);
    triPointers = NULL;

    RwFree(outMeshes);
    outMeshes = NULL;

    RwFree(outMeshInfo);
    outMeshInfo = NULL;

    return result;
}

RpMeshHeader *RpBuildMeshGenerateExhaustiveTriStrip(RpBuildMesh *buildMesh, void *data)
{
    RpMeshHeader *result;  // unused (the DWARF lists it, with no location)

    return BuildMeshGenerateExhaustiveTriStrip(buildMesh, data, TRUE);
}

RpMeshHeader *RpBuildMeshGenerateExhaustiveIgnoreWindingTriStrip(RpBuildMesh *buildMesh, void *data)
{
    RpMeshHeader *result;  // unused (the DWARF lists it, with no location)

    return BuildMeshGenerateExhaustiveTriStrip(buildMesh, data, FALSE);
}

// The tunneller's default cost of the strip from startPolygon: 40000 for the strip, 10000 for each fan in it (four
// triangles round one vertex), plus the shorter of its runs before the first fan and after the last
RwUInt32 RpTriStripDefaultCost(RpTriStripPolygon *startPolygon, RwUInt32 testFrame, void *data __attribute__((unused)))
{
    RwUInt32 cost;
    RpTriStripPolygon *polygon, *next, *next2, *next3;
    RwUInt32 beforeFan, afterFan;

    cost = 40000;
    beforeFan = 1;
    afterFan = 0;

    polygon = startPolygon;
    polygon->testFrame = testFrame;
    next = RpTriStripPolygonFollowStrip(polygon, NULL);
    if (next)
    {
        next->testFrame = testFrame;
        next2 = RpTriStripPolygonFollowStrip(next, polygon);
        if (next2)
        {
            next2->testFrame = testFrame;
            next3 = RpTriStripPolygonFollowStrip(next2, next);
        }
        else
        {
            next3 = NULL;
        }
    }
    else
    {
        next2 = NULL;
        next3 = NULL;
    }

    while (next3)
    {
        next3->testFrame = testFrame;
        if (_rpTriStripPolygonSharedVertex4(polygon, next, next2, next3))
        {
            cost += 10000;
            afterFan = 1;
        }
        else if (afterFan)
        {
            afterFan++;
        }
        else
        {
            beforeFan++;
        }

        polygon = next;
        next = next2;
        next2 = next3;
        next3 = RpTriStripPolygonFollowStrip(next2, next);
    }

    return cost + RwMin(afterFan, beforeFan);
}

// A strip callback: improves the strips with tunnels (_rpTriStripTunnelFind), searching from every strip end with the
// tunnel length limit growing by one each pass, until the passes stop finding enough tunnels (coeff, a decaying
// average of tunnels per polygon, below 0.001 to the power quality) or the length reaches lengthLimit
RpTriStripMesh *RpTriStripMeshTunnel(RpTriStripMesh *mesh, void *data)
{
    RpTriStripTunnelData *tunnelData;
    RpTriStripTunnel *tunnel;
    RwLLLink *curr, *end;
    _rpTriStripTunnelStack *stack;
    RwUInt32 numTunnels;
    RwReal coeff;
    RwReal minCoeff;

    tunnelData = (RpTriStripTunnelData *)data;
    if (tunnelData->lengthLimit)
    {
        tunnel =
            (RpTriStripTunnel *)RwMalloc(sizeof(RpTriStripTunnel) + tunnelData->lengthLimit * sizeof(RpTriStripEdge *) +
                                             (tunnelData->lengthLimit + 1) * sizeof(RpTriStripPolygon *),
                                         0);
        tunnel->edges = (RpTriStripEdge **)(tunnel + 1);
        tunnel->polygons = (RpTriStripPolygon **)(tunnel->edges + tunnelData->lengthLimit);
        tunnel->length = 0;
        tunnel->maxLength = 1;
        stack = (_rpTriStripTunnelStack *)RwMalloc(3 * tunnelData->lengthLimit * sizeof(_rpTriStripTunnelStack), 0);

        minCoeff = pow(0.001f, tunnelData->quality);
        coeff = 0.0f;
        do
        {
            numTunnels = 0;
            curr = rwLinkListGetFirstLLLink(&mesh->polygonEndList);
            end = rwLinkListGetTerminator(&mesh->polygonEndList);
            while (curr != end)
            {
                tunnel->polygons[0] = rwLLLinkGetData(curr, RpTriStripPolygon, inEndLink);
                if (_rpTriStripTunnelFind(tunnel, tunnelData, stack))
                {
                    _rpTriStripMeshComplementTunnel(mesh, tunnel);
                    tunnel->length = 0;
                    numTunnels++;
                    curr = rwLinkListGetFirstLLLink(&mesh->polygonEndList);
                }
                else
                {
                    curr = rwLLLinkGetNext(curr);
                }
            }

            coeff = coeff * 0.5f + (RwReal)numTunnels / (RwReal)mesh->numPolygons;
            tunnel->maxLength++;
        } while (!(coeff < minCoeff) && tunnel->maxLength < tunnelData->lengthLimit);

        RwFree(stack);
        RwFree(tunnel);
    }

    return mesh;
}

// A strip callback: greedy strips. It takes a free polygon with the fewest free neighbours (adjList's bins), walks
// each of the six ways a strip could leave it (three edges, each starting on either of its vertices), makes the
// longest walk a strip, re-bins the strip's free neighbours and starts again from the lowest bin
RpTriStripMesh *RpTriStripMeshQuick(RpTriStripMesh *mesh, void *data __attribute__((unused)))
{
    RwLLLink *end, *curr;
    RwLinkList adjList[4];
    RwUInt32 i, j;
    RpTriStripPolygon *polygon;
    RwUInt32 bestLength, bestDir;
    RwUInt32 testFrame;

    for (i = 0; i < 4; i++)
    {
        rwLinkListInitialize(&adjList[i]);
    }

    curr = rwLinkListGetFirstLLLink(&mesh->polygonUsedList);
    end = rwLinkListGetTerminator(&mesh->polygonUsedList);
    while (curr != end)
    {
        RwUInt32 adj;
        RpTriStripEdge *edge;

        polygon = rwLLLinkGetData(curr, RpTriStripPolygon, inUsedLink);
        adj = 0;
        for (i = 0; i < polygon->numEdges; i++)
        {
            edge = polygon->edges[i];

            if ((NULL != edge->poly1 && edge->poly1 != polygon) || (NULL != edge->poly2 && edge->poly2 != polygon))
            {
                adj++;
            }
        }

        rwLinkListAddLLLink(&adjList[adj], &polygon->inFreeLink);
        curr = rwLLLinkGetNext(curr);
    }

    testFrame = 0;

    i = 0;
    while (i < 4)
    {
        curr = rwLinkListGetFirstLLLink(&adjList[i]);
        end = rwLinkListGetTerminator(&adjList[i]);

        if (curr != end)
        {
            RpTriStripEdge *edge, *next;
            RpTriStripPolygon *test;
            RxVertexIndex oldIndex;

            bestLength = 0;
            bestDir = 0;
            polygon = rwLLLinkGetData(curr, RpTriStripPolygon, inFreeLink);

            for (j = 0; j < 6; j++)
            {
                RwUInt32 length;

                length = 1;
                edge = polygon->edges[j % 3];
                test = polygon == edge->poly1 ? edge->poly2 : edge->poly1;
                if (test != NULL && rwLLLinkAttached(&test->inFreeLink))
                {
                    oldIndex = j < 3 ? edge->vert1 : edge->vert2;
                    testFrame++;
                    if (!testFrame)
                    {
                        testFrame = 1;
                    }
                    polygon->testFrame = testFrame;

                    while (test != NULL && testFrame != test->testFrame)
                    {
                        test->testFrame = testFrame;
                        length++;

                        next = _rpTriStripEdgeFindNext(edge, test, oldIndex, testFrame);

                        if (next)
                        {
                            if (edge->vert1 == next->vert1 || edge->vert1 == next->vert2)
                            {
                                oldIndex = edge->vert1;
                            }
                            else
                            {
                                oldIndex = edge->vert2;
                            }

                            test = test == next->poly1 ? next->poly2 : next->poly1;
                            edge = next;
                        }
                        else
                        {
                            test = NULL;
                        }
                    }
                }

                if (length > bestLength)
                {
                    bestLength = length;
                    bestDir = j;
                }
            }

            rwLinkListRemoveLLLink(&polygon->inFreeLink);
            rwLLLinkInitialize(&polygon->inFreeLink);

            edge = polygon->edges[bestDir % 3];
            test = polygon == edge->poly1 ? edge->poly2 : edge->poly1;
            if (test != NULL && rwLLLinkAttached(&test->inFreeLink))
            {
                oldIndex = bestDir < 3 ? edge->vert1 : edge->vert2;

                while (test != NULL && 0 != test->testFrame)
                {
                    edge->strip = TRUE;
                    test->testFrame = 0;

                    rwLinkListRemoveLLLink(&test->inFreeLink);
                    rwLLLinkInitialize(&test->inFreeLink);

                    next = _rpTriStripEdgeFindNext(edge, test, oldIndex, 0);

                    if (next)
                    {
                        if (edge->vert1 == next->vert1 || edge->vert1 == next->vert2)
                        {
                            oldIndex = edge->vert1;
                        }
                        else
                        {
                            oldIndex = edge->vert2;
                        }

                        rwLinkListRemoveLLLink(&test->inEndLink);
                        rwLLLinkInitialize(&test->inEndLink);
                        test = test == next->poly1 ? next->poly2 : next->poly1;
                        edge = next;
                    }
                    else
                    {
                        test = NULL;
                    }
                }
            }

            {
                RpTriStripPolygon *prev, *curr, *next;

                prev = NULL;
                curr = polygon;
                next = RpTriStripPolygonFollowStrip(curr, prev);
                while (next)
                {
                    prev = curr;
                    curr = next;
                    next = RpTriStripPolygonFollowStrip(curr, prev);
                }

                while (curr)
                {
                    for (j = 0; j < 3; j++)
                    {
                        RpTriStripPolygon *temp;

                        temp = curr == curr->edges[j]->poly1 ? curr->edges[j]->poly2 : curr->edges[j]->poly1;
                        if (temp != NULL && rwLLLinkAttached(&temp->inFreeLink))
                        {
                            rwLinkListRemoveLLLink(&temp->inFreeLink);
                            rwLLLinkInitialize(&temp->inFreeLink);
                            rwLinkListAddLLLink(&adjList[_rpTriStripPolygonAdjCount(temp)], &temp->inFreeLink);
                        }
                    }

                    next = curr;
                    curr = prev;
                    prev = curr ? RpTriStripPolygonFollowStrip(curr, next) : NULL;
                }
            }

            i = 0;
        }
        else
        {
            i++;
        }
    }

    return mesh;
}

// The next polygon of curr's strip, away from prev (NULL: either way)
RpTriStripPolygon *RpTriStripPolygonFollowStrip(RpTriStripPolygon *curr, RpTriStripPolygon *prev)
{
    RwUInt32 i;
    RpTriStripPolygon *next;

    for (i = 0; i < curr->numEdges; i++)
    {
        if (curr->edges[i]->strip && curr->edges[i]->poly1 != prev && curr->edges[i]->poly2 != prev)
        {
            next = curr->edges[i]->poly1 == curr ? curr->edges[i]->poly2 : curr->edges[i]->poly1;
            return next;
        }
    }

    return NULL;
}

// The newer tristripper: sorts the triangles by material (SortPolygons), builds each material's polygon mesh, has
// data's stripCB (RpTriStripMeshQuick, RpTriStripMeshTunnel...) choose the strip edges and writes each material's
// strips as one mesh
RpMeshHeader *RpBuildMeshGenerateTriStrip(RpBuildMesh *buildMesh, void *data)
{
    RpBuildMeshTriangle **triangles;
    RpTriStripMesh **meshes;
    RwUInt32 i;
    RwUInt32 numMaterials;
    RwUInt32 materialNum;
    RwUInt32 materialStart;
    RpTriStripData *triStripData;
    RpMeshHeader *header;
    RpMesh *mesh;
    RxVertexIndex *indices;

    triStripData = (RpTriStripData *)data;

    triangles = (RpBuildMeshTriangle **)RwMalloc(sizeof(RpBuildMeshTriangle *) * buildMesh->numTriangles, 0);
    for (i = 0; i < buildMesh->numTriangles; i++)
    {
        triangles[i] = &buildMesh->meshTriangles[i];
    }

    qsort(triangles, buildMesh->numTriangles, sizeof(RpBuildMeshTriangle *), SortPolygons);

    numMaterials = 1;
    for (i = 1; i < buildMesh->numTriangles; i++)
    {
        if (triangles[i - 1]->material != triangles[i]->material)
        {
            numMaterials++;
        }
    }

    meshes = (RpTriStripMesh **)RwMalloc(sizeof(RpTriStripMesh *) * numMaterials, 0);

    materialStart = 0;
    materialNum = 0;
    for (i = 1; i < buildMesh->numTriangles; i++)
    {
        if (triangles[i - 1]->material != triangles[i]->material)
        {
            meshes[materialNum] = _rpTriStripMeshCreate(&triangles[materialStart], i - materialStart);
            triStripData->stripCB(meshes[materialNum], triStripData->data);
            materialNum++;
            materialStart = i;
        }
    }
    meshes[materialNum] = _rpTriStripMeshCreate(&triangles[materialStart], i - materialStart);
    triStripData->stripCB(meshes[materialNum], triStripData->data);

    // Room for six indices per triangle, the worst case; shrunk to what's written below
    header = (RpMeshHeader *)RwMalloc(
        sizeof(RpMeshHeader) + numMaterials * sizeof(RpMesh) + buildMesh->numTriangles * 6 * sizeof(RxVertexIndex), 0);
    header->flags = rpMESHHEADERTRISTRIP;
    header->numMeshes = numMaterials;
    header->serialNum = 0;
    header->totalIndicesInMesh = 0;
    header->firstMeshOffset = 0;

    mesh = (RpMesh *)(header + 1);
    indices = (RxVertexIndex *)(mesh + numMaterials);
    materialNum = 0;
    for (i = 1; i < buildMesh->numTriangles; i++)
    {
        if (triangles[i - 1]->material != triangles[i]->material)
        {
            mesh->indices = indices;
            mesh->material = triangles[i - 1]->material;
            _rpTriStripMeshCreateOutput(meshes[materialNum], mesh, triStripData);
            indices += mesh->numIndices;
            header->totalIndicesInMesh += mesh->numIndices;
            mesh++;
            materialNum++;
        }
    }
    mesh->indices = indices;
    mesh->material = triangles[i - 1]->material;
    _rpTriStripMeshCreateOutput(meshes[materialNum], mesh, triStripData);
    indices += mesh->numIndices;
    header->totalIndicesInMesh += mesh->numIndices;

    header = (RpMeshHeader *)RwRealloc(header, (RwUInt8 *)indices - (RwUInt8 *)header, 0);

    // The block may have moved: point the meshes at their indices again
    mesh = (RpMesh *)(header + 1);
    indices = (RxVertexIndex *)(mesh + numMaterials);
    for (i = 0; i < numMaterials; i++)
    {
        mesh->indices = indices;
        indices += mesh->numIndices;
        mesh++;
    }

    for (i = 0; i < numMaterials; i++)
    {
        RwFree(meshes[i]);
    }
    RwFree(meshes);

    return header;
}

RwBool RpMeshSetTriStripMethod(RpTriStripMeshCallBack callback, void *data)
{
    if (!callback)
    {
        callback = RpBuildMeshGenerateDefaultTriStrip;
        data = NULL;
    }

    MeshopStatic.meshTristripMethod = callback;
    MeshopStatic.data = data;

    return TRUE;
}

RwBool RpMeshGetTriStripMethod(RpTriStripMeshCallBack *callback, void **data)
{
    if (callback)
    {
        *callback = MeshopStatic.meshTristripMethod;
    }
    if (data)
    {
        *data = MeshopStatic.data;
    }

    return TRUE;
}

// A triangle list: the triangles sorted by material, one mesh per material, each mesh's triangles reordered by
// SortPolygonsInTriListMesh
RpMeshHeader *_rpTriListMeshGenerate(RpBuildMesh *buildMesh, void *data __attribute__((unused)))
{
    RpBuildMeshTriangle **triPointers;

    triPointers = (RpBuildMeshTriangle **)RwMalloc(sizeof(RpBuildMeshTriangle *) * buildMesh->numTriangles, 0);
    if (triPointers)
    {
        RpMeshHeader *result;
        RwUInt32 i;
        RwUInt32 numMats;
        RwUInt32 meshSize;
        RpMesh *meshEl;
        RxVertexIndex *meshTriInds;

        for (i = 0; i < buildMesh->numTriangles; i++)
        {
            triPointers[i] = &buildMesh->meshTriangles[i];
        }

        qsort(triPointers, buildMesh->numTriangles, sizeof(RpBuildMeshTriangle *), SortPolygons);

        numMats = 1;
        {
            RpMaterial *lastMat = triPointers[0]->material;

            for (i = 1; i < buildMesh->numTriangles; i++)
            {
                if (triPointers[i]->material != lastMat)
                {
                    numMats++;
                }
                lastMat = triPointers[i]->material;
            }
        }

        meshSize =
            sizeof(RpMeshHeader) + sizeof(RpMesh) * numMats + sizeof(RxVertexIndex) * buildMesh->numTriangles * 3;
        result = _rpMeshHeaderCreate(meshSize);
        if (!result)
        {
            RwFree(triPointers);
            RWERROR((E_RW_NOMEM, meshSize));
            return NULL;
        }

        result->flags = 0;
        result->numMeshes = 1;
        result->serialNum = RWMESHGLOBAL(nextSerialNum);
        result->firstMeshOffset = 0;

        result->totalIndicesInMesh = buildMesh->numTriangles * 3;
        RWMESHGLOBAL(nextSerialNum)++;

        meshEl = (RpMesh *)(result + 1);
        meshTriInds = (RxVertexIndex *)(meshEl + numMats);

        meshEl->numIndices = 0;
        meshEl->material = triPointers[0]->material;
        meshEl->indices = meshTriInds;

        i = 0;
        do
        {
            if (triPointers[i]->material != meshEl->material)
            {
                meshEl++;
                meshEl->numIndices = 0;
                meshEl->material = triPointers[i]->material;
                meshEl->indices = meshTriInds;

                result->numMeshes++;
            }

            meshTriInds[0] = triPointers[i]->vertIndex[0];
            meshTriInds[1] = triPointers[i]->vertIndex[1];
            meshTriInds[2] = triPointers[i]->vertIndex[2];

            meshEl->numIndices += 3;

            i++;
            meshTriInds += 3;
        } while (i < buildMesh->numTriangles);

        _rpMeshHeaderForAllMeshes(result, SortPolygonsInTriListMesh, NULL);

        RwFree(triPointers);

        return result;
    }

    RWERROR((E_RW_NOMEM, sizeof(RpBuildMeshTriangle *) * buildMesh->numTriangles));
    return NULL;
}

// Turns a build mesh into a mesh header (tristrips with the method RpMeshSetTriStripMethod set, or a triangle list)
// and destroys it; an empty one gives the shared empty header
RpMeshHeader *_rpMeshOptimise(RpBuildMesh *mesh, RwUInt32 flags)
{
    RpTriStripMeshCallBack func;
    void *data;

    if (!mesh)
    {
        return NULL;
    }

    if (mesh->numTriangles)
    {
        RpMeshHeader *newMesh;

        if (flags & rpMESHHEADERTRISTRIP)
        {
            func = MeshopStatic.meshTristripMethod;
            data = MeshopStatic.data;
        }
        else
        {
            func = _rpTriListMeshGenerate;
            data = NULL;
        }

        newMesh = func(mesh, data);
        if (!newMesh)
        {
            return NULL;
        }

        _rpBuildMeshDestroy(mesh);
        return newMesh;
    }

    _rpBuildMeshDestroy(mesh);
    return &MeshopStatic.nullMeshHeader;
}
