#include "baworld.h"
#include "babinwor.h"
#include "bageomet.h"
#include "baworobj.h"
#include "bameshop.h"
#include "pipe/p2/bapipew.h"
#include "pipe/p2/mbr/wrldpipe.h"
#include "../src/bacamera.h"
#include "../src/plcore/badevice.h"
#include "../src/plcore/baerr.h"
#include "../src/plcore/balibtyp.h"
#include "../src/pipe/p2/bapipe.h"

// RenderWare's (not in the DWARF)
#define rpWORLD 7
#define rwSECTORBUILD -2
#define RWWORLDGLOBAL(var) (RWPLUGINOFFSET(rpWorldGlobals, RwEngineInstance, worldModule.globalsOffset)->var)
#define rwMAXTEXTURECOORDS 8
#define GETCOORD(vect, y) (*(RwReal *)(((RwUInt8 *)(&(vect))) + (y)))

static RwModuleInfo worldModule;

RwPluginRegistry worldTKList = {sizeof(RpWorld), sizeof(RpWorld), 0, 0, NULL, NULL};

static RpWorldSector *WorldFindSector(RpWorldSector *sector, void *data)
{
    rpWorldFindSectorData *findSectorData = (rpWorldFindSectorData *)data;

    if (sector == findSectorData->sector)
    {
        findSectorData->foundSector = TRUE;
        return NULL;
    }

    return sector;
}

// An atomic can be in several sectors: renderFrame makes sure it's tested and rendered once per frame
static void WorldSectorRenderAtomics(RpWorldSector *worldSector)
{
    RwLLLink *cur, *end;
    RpTie *tie;
    RpAtomic *atomic;

    cur = rwLinkListGetFirstLLLink(&worldSector->collAtomicsInWorldSector);
    end = rwLinkListGetTerminator(&worldSector->collAtomicsInWorldSector);
    while (cur != end)
    {
        tie = rwLLLinkGetData(cur, RpTie, lAtomicInWorldSector);
        atomic = tie->apAtom;

        if (rwObjectTestFlags(atomic, rpATOMICRENDER))
        {
            if (atomic->renderFrame != RWSRCGLOBAL(renderFrame))
            {
                const RwSphere *atomicBoundingSphere = RpAtomicGetWorldBoundingSphere(atomic);

                if (RwCameraFrustumTestSphere((RwCamera *)RWSRCGLOBAL(curCamera), atomicBoundingSphere) !=
                    rwSPHEREOUTSIDE)
                {
                    RpAtomicRender(atomic);
                }

                atomic->renderFrame = RWSRCGLOBAL(renderFrame);
            }
        }

        cur = rwLLLinkGetNext(cur);
    }

    cur = rwLinkListGetFirstLLLink(&worldSector->noCollAtomicsInWorldSector);
    end = rwLinkListGetTerminator(&worldSector->noCollAtomicsInWorldSector);
    while (cur != end)
    {
        tie = rwLLLinkGetData(cur, RpTie, lAtomicInWorldSector);
        atomic = tie->apAtom;

        if (rwObjectTestFlags(atomic, rpATOMICRENDER))
        {
            if (atomic->renderFrame != RWSRCGLOBAL(renderFrame))
            {
                const RwSphere *atomicBoundingSphere = RpAtomicGetWorldBoundingSphere(atomic);

                if (RwCameraFrustumTestSphere((RwCamera *)RWSRCGLOBAL(curCamera), atomicBoundingSphere) !=
                    rwSPHEREOUTSIDE)
                {
                    RpAtomicRender(atomic);
                }

                atomic->renderFrame = RWSRCGLOBAL(renderFrame);
            }
        }

        cur = rwLLLinkGetNext(cur);
    }
}

static RpWorldSector *WorldSectorRender(RpWorldSector *sector, void *pData)
{
    if (RpWorldSectorRender(sector))
    {
        WorldSectorRenderAtomics(sector);
    }

    return sector;
}

static RpWorld *WorldBuildMeshAtomicSector(RpWorld *world, RpBuildMesh *buildMesh, RpWorldSector *worldSector,
                                           RpMaterial **matBase)
{
    RpMeshHeader *mesh;
    RwInt32 i;

    for (i = 0; i < worldSector->numPolygons; i++)
    {
        RpPolygon *poly = &worldSector->polygons[i];
        RpMaterial *material = matBase[poly->matIndex];

        _rpBuildMeshAddTriangle(buildMesh, material, poly->vertIndex[0], poly->vertIndex[1], poly->vertIndex[2]);
    }

    // rpWORLDTRISTRIP and rpMESHHEADERTRISTRIP are both 1, so this compiles to the flag test alone; the original
    // names the mesh flag (RpMeshHeaderFlags is in its unit's DWARF here)
    mesh = _rpMeshOptimise(buildMesh, (RpWorldGetFlags(world) & rpWORLDTRISTRIP) ? rpMESHHEADERTRISTRIP : 0);
    if (!mesh)
    {
        return NULL;
    }

    worldSector->mesh = mesh;

    return world;
}

static void WorldSectorDeinstanceAll(RpSector *sector)
{
    switch (sector->type)
    {
    case rwSECTORATOMIC:
    {
        RpWorldSector *worldSector = (RpWorldSector *)sector;
        RwLLLink *cur, *end;
        RpTie *tie;
        RpLightTie *lightTie;

        if (worldSector->repEntry)
        {
            RwResourcesFreeResEntry(worldSector->repEntry);
        }

        cur = rwLinkListGetFirstLLLink(&worldSector->collAtomicsInWorldSector);
        end = rwLinkListGetTerminator(&worldSector->collAtomicsInWorldSector);
        while (cur != end)
        {
            tie = rwLLLinkGetData(cur, RpTie, lAtomicInWorldSector);
            cur = rwLLLinkGetNext(cur);
            _rpTieDestroy(tie);
        }

        cur = rwLinkListGetFirstLLLink(&worldSector->noCollAtomicsInWorldSector);
        end = rwLinkListGetTerminator(&worldSector->noCollAtomicsInWorldSector);
        while (cur != end)
        {
            tie = rwLLLinkGetData(cur, RpTie, lAtomicInWorldSector);
            cur = rwLLLinkGetNext(cur);
            _rpTieDestroy(tie);
        }

        cur = rwLinkListGetFirstLLLink(&worldSector->lightsInWorldSector);
        end = rwLinkListGetTerminator(&worldSector->lightsInWorldSector);
        while (cur != end)
        {
            lightTie = rwLLLinkGetData(cur, RpLightTie, lightInWorldSector);
            cur = rwLLLinkGetNext(cur);
            _rpLightTieDestroy(lightTie);
        }

        _rwPluginRegistryDeInitObject(&sectorTKList, worldSector);
        break;
    }
    case rwSECTORBUILD:
        break;
    default:
    {
        RpPlaneSector *planeSector = (RpPlaneSector *)sector;

        WorldSectorDeinstanceAll(planeSector->leftSubTree);
        WorldSectorDeinstanceAll(planeSector->rightSubTree);
        break;
    }
    }
}

static void WorldSectorDestroyRecurse(RpSector *sector)
{
    switch (sector->type)
    {
    case rwSECTORATOMIC:
    {
        RpWorldSector *worldSector = (RpWorldSector *)sector;
        RwLLLink *cur, *end;
        RpTie *tie;
        RpLightTie *lightTie;
        RwInt32 i;

        if (worldSector->repEntry)
        {
            RwResourcesFreeResEntry(worldSector->repEntry);
        }

        cur = rwLinkListGetFirstLLLink(&worldSector->collAtomicsInWorldSector);
        end = rwLinkListGetTerminator(&worldSector->collAtomicsInWorldSector);
        while (cur != end)
        {
            tie = rwLLLinkGetData(cur, RpTie, lAtomicInWorldSector);
            cur = rwLLLinkGetNext(cur);
            _rpTieDestroy(tie);
        }

        cur = rwLinkListGetFirstLLLink(&worldSector->noCollAtomicsInWorldSector);
        end = rwLinkListGetTerminator(&worldSector->noCollAtomicsInWorldSector);
        while (cur != end)
        {
            tie = rwLLLinkGetData(cur, RpTie, lAtomicInWorldSector);
            cur = rwLLLinkGetNext(cur);
            _rpTieDestroy(tie);
        }

        cur = rwLinkListGetFirstLLLink(&worldSector->lightsInWorldSector);
        end = rwLinkListGetTerminator(&worldSector->lightsInWorldSector);
        while (cur != end)
        {
            lightTie = rwLLLinkGetData(cur, RpLightTie, lightInWorldSector);
            cur = rwLLLinkGetNext(cur);
            _rpLightTieDestroy(lightTie);
        }

        _rwPluginRegistryDeInitObject(&sectorTKList, worldSector);

        if (worldSector->vertices)
        {
            RwFree(worldSector->vertices);
            worldSector->vertices = NULL;
        }
        if (worldSector->normals)
        {
            RwFree(worldSector->normals);
            worldSector->normals = NULL;
        }
        if (worldSector->preLitLum)
        {
            RwFree(worldSector->preLitLum);
            worldSector->preLitLum = NULL;
        }
        if (worldSector->polygons)
        {
            RwFree(worldSector->polygons);
            worldSector->polygons = NULL;
        }
        for (i = 0; i < rwMAXTEXTURECOORDS; i++)
        {
            if (worldSector->texCoords[i])
            {
                RwFree(worldSector->texCoords[i]);
                worldSector->texCoords[i] = NULL;
            }
        }

        RwFree(sector);
        break;
    }
    case rwSECTORBUILD:
        RwFree(sector);
        break;
    default:
    {
        RpPlaneSector *planeSector = (RpPlaneSector *)sector;

        WorldSectorDestroyRecurse(planeSector->leftSubTree);
        planeSector->leftSubTree = NULL;
        WorldSectorDestroyRecurse(planeSector->rightSubTree);
        planeSector->rightSubTree = NULL;

        RwFree(sector);
        break;
    }
    }
}

static void *WorldClose(void *instance, RwInt32 offset, RwInt32 size)
{
    if (RWWORLDGLOBAL(worldListFreeList))
    {
        RwFreeListDestroy(RWWORLDGLOBAL(worldListFreeList));
        RWWORLDGLOBAL(worldListFreeList) = NULL;
    }

    _rpWorldPipelineClose();

    worldModule.numInstances--;

    return instance;
}

static RwFreeList _rpWorldListFreeList;

static void *WorldOpen(void *instance, RwInt32 offset, RwInt32 size)
{
    worldModule.globalsOffset = offset;

    if (!_rpWorldPipelineOpen())
    {
        return NULL;
    }

    RWWORLDGLOBAL(worldListFreeList) =
        RwFreeListCreateAndPreallocateSpace(sizeof(RpListedWorld), 8, 4, 1, &_rpWorldListFreeList);
    if (!RWWORLDGLOBAL(worldListFreeList))
    {
        return NULL;
    }

    rwLinkListInitialize(&RWWORLDGLOBAL(worldListHead));

    worldModule.numInstances++;

    return instance;
}

RpWorldSector *_rpSectorDefaultRenderCallBack(RpWorldSector *sector)
{
    RxPipeline *pipeline;

    if (sector->numPolygons)
    {
        pipeline = sector->pipeline;
        if (!pipeline)
        {
            pipeline = ((RpWorld *)RWSRCGLOBAL(curWorld))->pipeline;
            if (!pipeline)
            {
                pipeline = RXPIPELINEGLOBAL(currentWorldSectorPipeline);
            }
        }

        if (!RxPipelineExecute(pipeline, sector, TRUE))
        {
            return NULL;
        }

        return sector;
    }

    return sector;
}

RwBool _rpWorldForAllGlobalLights(RpLightCallBack callBack, void *pData)
{
    RpWorld *world;
    RwLLLink *end, *cur, *next;

    world = (RpWorld *)RWSRCGLOBAL(curWorld);

    cur = rwLinkListGetFirstLLLink(&world->directionalLightList);
    end = rwLinkListGetTerminator(&world->directionalLightList);
    while (cur != end)
    {
        RpLight *light = rwLLLinkGetData(cur, RpLight, inWorld);

        next = rwLLLinkGetNext(cur);
        if (!callBack(light, pData))
        {
            break;
        }
        cur = next;
    }

    return TRUE;
}

RpWorldSector *_rpWorldSectorForAllLocalLights(RpWorldSector *sector, RpLightCallBack callBack, void *pData)
{
    RwLLLink *cur, *end, *next;

    cur = rwLinkListGetFirstLLLink(&sector->lightsInWorldSector);
    end = rwLinkListGetTerminator(&sector->lightsInWorldSector);
    while (cur != end)
    {
        RpLightTie *lightTie = rwLLLinkGetData(cur, RpLightTie, lightInWorldSector);

        next = rwLLLinkGetNext(cur);
        if (lightTie->light)
        {
            if (!callBack(lightTie->light, pData))
            {
                break;
            }
        }
        cur = next;
    }

    return sector;
}

// The union of the world sectors' tight boxes, walking the BSP tree with a stack (a negative type is a world sector,
// a leaf; the others are planes)
RwBool _rpWorldFindBBox(RpWorld *world, RwBBox *boundingBox)
{
    RpSector *sector;
    RpSector *sectorStack[rpWORLDMAXBSPDEPTH];
    RwInt32 stack;
    RwBool doneFirst;

    sector = world->rootSector;
    stack = 0;
    doneFirst = FALSE;

    do
    {
        if (sector->type < 0)
        {
            RpWorldSector *worldSector = (RpWorldSector *)sector;

            if (!doneFirst)
            {
                RwBBoxInitialize(boundingBox, &worldSector->tightBoundingBox.inf);
                doneFirst = TRUE;
            }
            else
            {
                RwBBoxAddPoint(boundingBox, &worldSector->tightBoundingBox.inf);
            }
            RwBBoxAddPoint(boundingBox, &worldSector->tightBoundingBox.sup);

            sector = sectorStack[stack--];
        }
        else
        {
            RpPlaneSector *planeSector = (RpPlaneSector *)sector;

            sector = planeSector->leftSubTree;
            sectorStack[++stack] = planeSector->rightSubTree;
        }
    } while (stack >= 0);

    return TRUE;
}

// Each world sector's box is the world's, cut by every plane above it: the left side's sup at leftValue, the right
// side's inf at rightValue (the two overlap where the planes do)
RpWorld *_rpWorldSetupSectorBoundingBoxes(RpWorld *world)
{
    RwInt32 nStack;
    RpSector *sector, *sectorStack[rpWORLDMAXBSPDEPTH];
    RwBBox bbox, bboxStack[rpWORLDMAXBSPDEPTH];

    sector = world->rootSector;
    nStack = 0;
    bbox = world->boundingBox;

    while (nStack >= 0)
    {
        if (sector->type < 0)
        {
            RpWorldSector *worldSector = (RpWorldSector *)sector;

            worldSector->boundingBox = bbox;

            sector = sectorStack[nStack];
            bbox = bboxStack[nStack];
            nStack--;
        }
        else
        {
            RpPlaneSector *plane = (RpPlaneSector *)sector;

            nStack++;
            sectorStack[nStack] = plane->rightSubTree;
            bboxStack[nStack] = bbox;
            GETCOORD(bboxStack[nStack].inf, plane->type) = plane->rightValue;

            GETCOORD(bbox.sup, plane->type) = plane->leftValue;
            sector = plane->leftSubTree;
        }
    }

    return world;
}

void _rpWorldRegisterWorld(RpWorld *world, RwUInt32 memorySize)
{
    RpListedWorld *listedWorld;

    listedWorld = (RpListedWorld *)RwFreeListAlloc(RWWORLDGLOBAL(worldListFreeList), 0);
    if (listedWorld)
    {
        listedWorld->world = world;
        listedWorld->memorySize = memorySize;
        rwLinkListAddLLLink(&RWWORLDGLOBAL(worldListHead), &listedWorld->nextEl);
    }
}

void _rpWorldUnregisterWorld(RpWorld *world)
{
    RwLLLink *cur, *end;

    end = rwLinkListGetTerminator(&RWWORLDGLOBAL(worldListHead));
    cur = end;
    while ((cur = rwLLLinkGetNext(cur)) != end)
    {
        RpListedWorld *listedWorld = rwLLLinkGetData(cur, RpListedWorld, nextEl);

        if (listedWorld->world == world)
        {
            rwLinkListRemoveLLLink(cur);
            RwFreeListFree(RWWORLDGLOBAL(worldListFreeList), listedWorld);
            return;
        }
    }
}

RpWorld *RpWorldLock(RpWorld *world)
{
    RpSector *sector;
    RpSector *sectorStack[rpWORLDMAXBSPDEPTH];
    RwInt32 stack;

    sector = world->rootSector;
    stack = 0;

    while (stack >= 0)
    {
        if (sector->type < 0)
        {
            RpWorldSector *worldSector = (RpWorldSector *)sector;

            if (worldSector->mesh)
            {
                _rpMeshDestroy(worldSector->mesh);
                worldSector->mesh = NULL;
            }

            sector = sectorStack[stack--];
        }
        else
        {
            RpPlaneSector *planeSector = (RpPlaneSector *)sector;

            sector = planeSector->leftSubTree;
            sectorStack[++stack] = planeSector->rightSubTree;
        }
    }

    return world;
}

RpWorld *RpWorldUnlock(RpWorld *world)
{
    RpSector *sector;
    RpSector *sectorStack[rpWORLDMAXBSPDEPTH];
    RwInt32 stack;

    sector = world->rootSector;
    stack = 0;

    while (stack >= 0)
    {
        if (sector->type < 0)
        {
            RpWorldSector *worldSector = (RpWorldSector *)sector;
            RpMaterial **matBase = &world->matList.materials[worldSector->matListWindowBase];

            if (!worldSector->mesh)
            {
                RpBuildMesh *buildMesh = _rpBuildMeshCreate(worldSector->numPolygons);

                if (!buildMesh)
                {
                    return NULL;
                }

                if (!WorldBuildMeshAtomicSector(world, buildMesh, worldSector, matBase))
                {
                    _rpBuildMeshDestroy(buildMesh);
                    return NULL;
                }
            }

            sector = sectorStack[stack--];
        }
        else
        {
            RpPlaneSector *planeSector = (RpPlaneSector *)sector;

            sector = planeSector->leftSubTree;
            sectorStack[++stack] = planeSector->rightSubTree;
        }
    }

    return world;
}

RpWorld *RpWorldSectorGetWorld(const RpWorldSector *sector)
{
    RwLLLink *cur, *end;

    cur = rwLinkListGetFirstLLLink(&RWWORLDGLOBAL(worldListHead));
    end = rwLinkListGetTerminator(&RWWORLDGLOBAL(worldListHead));
    while (cur != end)
    {
        const RpListedWorld *listedWorld = rwLLLinkGetData(cur, RpListedWorld, nextEl);

        // a world read in one allocation holds its sectors in it; others are searched sector by sector
        if (rwObjectTestPrivateFlags(listedWorld->world, rpWORLDSINGLEMALLOC))
        {
            const void *endOfWorld = (const RwUInt8 *)listedWorld->world + listedWorld->memorySize;

            if ((const void *)sector >= (const void *)listedWorld->world && (const void *)sector < endOfWorld)
            {
                return listedWorld->world;
            }
        }
        else
        {
            rpWorldFindSectorData findSectorData;

            findSectorData.sector = sector;
            findSectorData.foundSector = FALSE;
            RpWorldForAllWorldSectors(listedWorld->world, WorldFindSector, &findSectorData);
            if (findSectorData.foundSector)
            {
                return listedWorld->world;
            }
        }

        cur = rwLLLinkGetNext(cur);
    }

    return NULL;
}

RpWorld *RpWorldRender(RpWorld *world)
{
    RwCamera *camera = (RwCamera *)RWSRCGLOBAL(curCamera);

    RwCameraForAllSectorsInFrustum(camera, WorldSectorRender, world);

    return world;
}

RwBool RpWorldDestroy(RpWorld *world)
{
    _rpWorldUnregisterWorld(world);

    RpWorldLock(world);

    _rpMaterialListDeinitialize(&world->matList);

    if (rwObjectTestPrivateFlags(world, rpWORLDSINGLEMALLOC))
    {
        WorldSectorDeinstanceAll(world->rootSector);
        _rwPluginRegistryDeInitObject(&worldTKList, world);
        RwFree(world);
    }
    else
    {
        WorldSectorDestroyRecurse(world->rootSector);
        _rwPluginRegistryDeInitObject(&worldTKList, world);
        RwFree(world);
    }

    return TRUE;
}

RpWorld *RpWorldSetSectorRenderCallBack(RpWorld *world, RpWorldSectorCallBackRender fpCallBack)
{
    if (fpCallBack == NULL)
    {
        fpCallBack = _rpSectorDefaultRenderCallBack;
    }

    world->renderCallBack = fpCallBack;

    return world;
}

RpWorldSectorCallBackRender RpWorldGetSectorRenderCallBack(const RpWorld *world)
{
    return world->renderCallBack;
}

RpWorld *RpWorldCreate(RwBBox *boundingBox)
{
    RpWorld *world;
    RpWorldSector *worldSector;

    world = (RpWorld *)RwMalloc(worldTKList.sizeOfStruct, 0);
    if (!world)
    {
        RWERROR((E_RW_NOMEM, worldTKList.sizeOfStruct));
        return NULL;
    }

    rwObjectInitialize(world, rpWORLD, 0);

    _rpMaterialListInitialize(&world->matList);

    world->renderOrder = rpWORLDRENDERBACK2FRONT;
    world->flags = 0;

    worldSector = (RpWorldSector *)RwMalloc(sectorTKList.sizeOfStruct, 0);
    if (!worldSector)
    {
        RWERROR((E_RW_NOMEM, sizeof(RwInt32)));
        RwFree(world);
        return NULL;
    }

    worldSector->type = rwSECTORATOMIC;
    worldSector->repEntry = NULL;
    worldSector->mesh = NULL;
    rwLinkListInitialize(&worldSector->collAtomicsInWorldSector);
    rwLinkListInitialize(&worldSector->noCollAtomicsInWorldSector);
    rwLinkListInitialize(&worldSector->lightsInWorldSector);
    worldSector->numVertices = 0;
    worldSector->numPolygons = 0;
    worldSector->polygons = NULL;
    worldSector->vertices = NULL;
    worldSector->normals = NULL;
    worldSector->texCoords[0] = NULL;
    worldSector->texCoords[1] = NULL;
    worldSector->texCoords[2] = NULL;
    worldSector->texCoords[3] = NULL;
    worldSector->texCoords[4] = NULL;
    worldSector->texCoords[5] = NULL;
    worldSector->texCoords[6] = NULL;
    worldSector->texCoords[7] = NULL;
    worldSector->preLitLum = NULL;
    worldSector->boundingBox.inf = boundingBox->inf;
    worldSector->boundingBox.sup = boundingBox->sup;
    worldSector->tightBoundingBox.inf = boundingBox->inf;
    worldSector->tightBoundingBox.sup = boundingBox->sup;
    worldSector->pipeline = NULL;

    world->rootSector = (RpSector *)worldSector;
    world->numTexCoordSets = 0;
    // One chained assignment over lines 2013-2015 (x's `=` at column 26, the merged y/z store at 2014:30)
    world->worldOrigin.x = world->worldOrigin.y = world->worldOrigin.z = 0.0f;
    world->boundingBox.inf = boundingBox->inf;
    world->boundingBox.sup = boundingBox->sup;
    rwLinkListInitialize(&world->clumpList);
    world->numClumpsInWorld = 0;
    world->currentClumpLink = &world->clumpList.link;
    rwLinkListInitialize(&world->lightList);
    rwLinkListInitialize(&world->directionalLightList);
    RpWorldSetSectorRenderCallBack(world, NULL);
    world->pipeline = NULL;

    _rpWorldRegisterWorld(world, worldTKList.sizeOfStruct);

    _rwPluginRegistryInitObject(&worldTKList, world);
    _rwPluginRegistryInitObject(&sectorTKList, worldSector);

    if (!RpWorldUnlock(world))
    {
        RpWorldDestroy(world);
        return NULL;
    }

    return world;
}

static RpWorldSector *WorldSectorInstance(RpWorldSector *sector, void *data)
{
    if (sector->repEntry)
    {
        RwResourcesFreeResEntry(sector->repEntry);
    }

    RpWorldSectorRender(sector);

    return sector;
}

RwBool RpWorldInstance(RpWorld *world)
{
    if (!(world->flags & rpWORLDNATIVE))
    {
        world->flags |= rpWORLDNATIVEINSTANCE;
        RpWorldForAllWorldSectors(world, WorldSectorInstance, NULL);
        world->flags = (world->flags & ~rpWORLDNATIVEINSTANCE) | rpWORLDNATIVE;
    }

    return TRUE;
}

RpWorld *RpWorldForAllClumps(RpWorld *world, RpClumpCallBack fpCallBack, void *pData)
{
    if (rwLinkListGetFirstLLLink(&world->clumpList) != rwLinkListGetTerminator(&world->clumpList))
    {
        RwLLLink *cur, *next, *term;

        cur = rwLinkListGetFirstLLLink(&world->clumpList);
        term = rwLinkListGetTerminator(&world->clumpList);
        while (term != cur)
        {
            RpClump *clump = rwLLLinkGetData(cur, RpClump, inWorldLink);

            next = rwLLLinkGetNext(cur);
            if (!fpCallBack(clump, pData))
            {
                break;
            }
            cur = next;
        }
    }

    return world;
}

RpWorld *RpWorldForAllMaterials(RpWorld *world, RpMaterialCallBack fpCallBack, void *pData)
{
    RwInt32 numMaterials = world->matList.numMaterials;
    RwInt32 i;

    for (i = 0; i < numMaterials; i++)
    {
        RpMaterial *material = world->matList.materials[i];

        if (!fpCallBack(material, pData))
        {
            break;
        }
    }

    return world;
}

RpWorld *RpWorldForAllLights(RpWorld *world, RpLightCallBack fpCallBack, void *pData)
{
    RwLLLink *cur, *next, *term;

    if (rwLinkListGetFirstLLLink(&world->directionalLightList) != rwLinkListGetTerminator(&world->directionalLightList))
    {
        cur = rwLinkListGetFirstLLLink(&world->directionalLightList);
        term = rwLinkListGetTerminator(&world->directionalLightList);
        while (term != cur)
        {
            RpLight *light = rwLLLinkGetData(cur, RpLight, inWorld);

            next = rwLLLinkGetNext(cur);
            if (!fpCallBack(light, pData))
            {
                return world;
            }
            cur = next;
        }
    }

    if (rwLinkListGetFirstLLLink(&world->lightList) != rwLinkListGetTerminator(&world->lightList))
    {
        cur = rwLinkListGetFirstLLLink(&world->lightList);
        term = rwLinkListGetTerminator(&world->lightList);
        while (term != cur)
        {
            RpLight *light = rwLLLinkGetData(cur, RpLight, inWorld);

            next = rwLLLinkGetNext(cur);
            if (!fpCallBack(light, pData))
            {
                return world;
            }
            cur = next;
        }
    }

    return world;
}

RpWorld *RpWorldForAllWorldSectors(RpWorld *world, RpWorldSectorCallBack fpCallBack, void *pData)
{
    RpSector *spSect;
    RpSector *spaStack[rpWORLDMAXBSPDEPTH];
    RwInt32 nStack;

    spSect = world->rootSector;
    nStack = 0;

    while (nStack >= 0)
    {
        if (spSect->type < 0)
        {
            if (!fpCallBack((RpWorldSector *)spSect, pData))
            {
                return world;
            }

            spSect = spaStack[nStack--];
        }
        else
        {
            RpPlaneSector *pspPlane = (RpPlaneSector *)spSect;

            spSect = pspPlane->leftSubTree;
            spaStack[++nStack] = pspPlane->rightSubTree;
        }
    }

    return world;
}

RwInt32 RpWorldRegisterPlugin(RwInt32 size, RwUInt32 pluginID, RwPluginObjectConstructor constructCB,
                              RwPluginObjectDestructor destructCB, RwPluginObjectCopy copyCB)
{
    RwInt32 plug;

    plug = _rwPluginRegistryAddPlugin(&worldTKList, size, pluginID, constructCB, destructCB, copyCB);

    return plug;
}

RwInt32 RpWorldRegisterPluginStream(RwUInt32 pluginID, RwPluginDataChunkReadCallBack readCB,
                                    RwPluginDataChunkWriteCallBack writeCB, RwPluginDataChunkGetSizeCallBack getSizeCB)
{
    RwInt32 plug;

    plug = _rwPluginRegistryAddPluginStream(&worldTKList, pluginID, readCB, writeCB, getSizeCB);

    return plug;
}

RwInt32 RpWorldSetStreamAlwaysCallBack(RwUInt32 pluginID, RwPluginDataChunkAlwaysCallBack alwaysCB)
{
    RwInt32 plug;

    plug = _rwPluginRegistryAddPlgnStrmlwysCB(&worldTKList, pluginID, alwaysCB);

    return plug;
}

RwInt32 RpWorldSetStreamRightsCallBack(RwUInt32 pluginID, RwPluginDataChunkRightsCallBack rightsCB)
{
    RwInt32 plug;

    plug = _rwPluginRegistryAddPlgnStrmRightsCB(&worldTKList, pluginID, rightsCB);

    return plug;
}

RwInt32 RpWorldGetPluginOffset(RwUInt32 pluginID)
{
    RwInt32 offset;

    offset = _rwPluginRegistryGetPluginOffset(&worldTKList, pluginID);

    return offset;
}

RwBool RpWorldValidatePlugins(RpWorld *world)
{
    RwBool valid = TRUE;

    return valid;
}

RwBool RpWorldPluginAttach()
{
    RwInt32 state = 0;

    state = RwEngineRegisterPlugin(sizeof(rpMaterialGlobals), rwID_MATERIALMODULE, _rpMaterialOpen, _rpMaterialClose);
    state |= RwEngineRegisterPlugin(sizeof(rpMeshGlobals), rwID_MESHMODULE, _rpMeshOpen, _rpMeshClose);
    state |= RwEngineRegisterPlugin(sizeof(RwFreeList *), rwID_GEOMETRYMODULE, _rpGeometryOpen, _rpGeometryClose);
    state |= RwEngineRegisterPlugin(sizeof(rpClumpGlobals), rwID_CLUMPMODULE, _rpClumpOpen, _rpClumpClose);
    state |= RwEngineRegisterPlugin(sizeof(rpLightGlobals), rwID_LIGHTMODULE, _rpLightOpen, _rpLightClose);
    state |= RwEngineRegisterPlugin(0, rwID_SECTORMODULE, _rpSectorOpen, _rpSectorClose);
    state |= RwEngineRegisterPlugin(sizeof(rpWorldGlobals), rwID_WORLDMODULE, WorldOpen, WorldClose);
    state |= RwEngineRegisterPlugin(0, rwID_BINWORLDMODULE, _rpBinaryWorldOpen, _rpBinaryWorldClose);

    if (state < 0)
    {
        return FALSE;
    }

    if (!_rpWorldObjRegisterExtensions())
    {
        return FALSE;
    }

    if (!_rpClumpRegisterExtensions())
    {
        return FALSE;
    }

    if (!_rxWorldDevicePluginAttach())
    {
        return FALSE;
    }

    return TRUE;
}
