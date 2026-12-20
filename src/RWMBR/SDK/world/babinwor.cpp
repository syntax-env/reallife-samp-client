#include <string.h>
#include "babinwor.h"
#include "bamateri.h"
#include "bamatlst.h"
#include "basector.h"
#include "baworld.h"
#include "../os/mbr/ostypes.h"
#include "../src/plcore/babinary.h"
#include "../src/plcore/baerr.h"
#include "../src/plcore/balibtyp.h"
#include "../src/plcore/bastream.h"
#include "../src/plcore/batkreg.h"
#include "../src/plcore/batype.h"

// RenderWare's (not in the DWARF)
#define rpWORLD 7
#define rpWORLDMAXBSPDEPTH 64

static RwModuleInfo binWorldModule;

static RwUInt32 lastSeenWorldRightsPluginId;
static RwUInt32 lastSeenWorldExtraData;

RwStream *_rpReadWorldRights(RwStream *s, RwInt32 len, void *obj, RwInt32 off, RwInt32 size)
{
    if (!RwStreamReadInt32(s, (RwInt32 *)&lastSeenWorldRightsPluginId, sizeof(RwInt32)))
    {
        return NULL;
    }

    if (len == 8)
    {
        if (!RwStreamReadInt32(s, (RwInt32 *)&lastSeenWorldExtraData, sizeof(RwInt32)))
        {
            return NULL;
        }
    }

    return s;
}

RwStream *_rpWriteWorldRights(RwStream *s, RwInt32 len, const void *obj, RwInt32 off, RwInt32 size)
{
    const RpWorld *wrl = (const RpWorld *)obj;

    if (!RwStreamWriteInt32(s, (const RwInt32 *)&wrl->pipeline->pluginId, sizeof(RwInt32)))
    {
        return NULL;
    }

    if (!RwStreamWriteInt32(s, (const RwInt32 *)&wrl->pipeline->pluginData, sizeof(RwInt32)))
    {
        return NULL;
    }

    return s;
}

RwInt32 _rpSizeWorldRights(const void *obj, RwInt32 off, RwInt32 size)
{
    const RpWorld *wrl = (const RpWorld *)obj;

    // the rights chunk: the pipeline's plugin ID and its data
    if (wrl->pipeline && wrl->pipeline->pluginId)
    {
        return sizeof(RwUInt32) * 2;
    }

    return 0;
}

static RwUInt32 lastSeenSectRightsPluginId;
static RwUInt32 lastSeenSectExtraData;

RwStream *_rpReadSectRights(RwStream *s, RwInt32 len, void *obj, RwInt32 off, RwInt32 size)
{
    if (!RwStreamReadInt32(s, (RwInt32 *)&lastSeenSectRightsPluginId, sizeof(RwInt32)))
    {
        return NULL;
    }

    if (len == 8)
    {
        if (!RwStreamReadInt32(s, (RwInt32 *)&lastSeenSectExtraData, sizeof(RwInt32)))
        {
            return NULL;
        }
    }

    return s;
}

RwStream *_rpWriteSectRights(RwStream *s, RwInt32 len, const void *obj, RwInt32 off, RwInt32 size)
{
    const RpWorldSector *sect = (const RpWorldSector *)obj;

    if (!RwStreamWriteInt32(s, (const RwInt32 *)&sect->pipeline->pluginId, sizeof(RwInt32)))
    {
        return NULL;
    }

    if (!RwStreamWriteInt32(s, (const RwInt32 *)&sect->pipeline->pluginData, sizeof(RwInt32)))
    {
        return NULL;
    }

    return s;
}

RwInt32 _rpSizeSectRights(const void *obj, RwInt32 off, RwInt32 size)
{
    const RpWorldSector *sect = (const RpWorldSector *)obj;

    // the rights chunk: the pipeline's plugin ID and its data
    if (sect->pipeline && sect->pipeline->pluginId)
    {
        return sizeof(RwUInt32) * 2;
    }

    return 0;
}

static RwUInt32 WorldSectorStreamGetSizeActual(const RpWorldSector *worldSector, const RpWorld *world, RwUInt32 flags)
{
    RwUInt32 size;

    size = sizeof(_rpWorldSector);

    if (!(RpWorldGetFlags(world) & rpWORLDNATIVE))
    {
        size += sizeof(RwV3d) * worldSector->numVertices;

        if (flags & rpWORLDNORMALS)
        {
            size += sizeof(RpVertexNormal) * worldSector->numVertices;
        }

        if (flags & rpWORLDPRELIT)
        {
            size += sizeof(RwRGBA) * worldSector->numVertices;
        }

        size += sizeof(RwTexCoords) * world->numTexCoordSets * worldSector->numVertices;
        size += sizeof(RpPolygon) * worldSector->numPolygons;
    }

    return size;
}

static RwUInt32 WorldSectorStreamGetSize(const RpWorldSector *worldSector, const RpWorld *world, RwUInt32 flags)
{
    RwUInt32 size;

    size = WorldSectorStreamGetSizeActual(worldSector, world, flags) + rwCHUNKHEADERSIZE;
    size += rwCHUNKHEADERSIZE + _rwPluginRegistryGetSize(&sectorTKList, worldSector);

    return size;
}

static const RpPlaneSector *PlaneSectorStreamWrite(const RpPlaneSector *planeSector, RwStream *stream,
                                                   const RpWorld *world, RwUInt32 flags);

static const RpWorldSector *WorldSectorStreamWrite(const RpWorldSector *worldSector, RwStream *stream,
                                                   const RpWorld *world, RwUInt32 flags)
{
    _rpWorldSector as;

    if (!RwStreamWriteChunkHeader(stream, rwID_ATOMICSECT, WorldSectorStreamGetSize(worldSector, world, flags)))
    {
        return NULL;
    }

    if (!RwStreamWriteChunkHeader(stream, rwID_STRUCT, WorldSectorStreamGetSizeActual(worldSector, world, flags)))
    {
        return NULL;
    }

    as.matListWindowBase = worldSector->matListWindowBase;
    as.numPolygons = worldSector->numPolygons;
    as.numVertices = worldSector->numVertices;
    as.inf = worldSector->tightBoundingBox.inf;
    as.sup = worldSector->tightBoundingBox.sup;
    as.unused = FALSE;

    RwMemRealToFloat32(&as.inf, sizeof(as.inf));
    RwMemRealToFloat32(&as.sup, sizeof(as.sup));
    RwMemLittleEndian32(&as, sizeof(as));

    if (!RwStreamWrite(stream, &as, sizeof(as)))
    {
        return NULL;
    }

    if (!(RpWorldGetFlags(world) & rpWORLDNATIVE))
    {
        if (worldSector->numVertices)
        {
            RwInt32 vertexSize = sizeof(RwV3d) * worldSector->numVertices;

            if (!RwStreamWriteReal(stream, (const RwReal *)worldSector->vertices, vertexSize))
            {
                return NULL;
            }

            if (flags & rpWORLDNORMALS)
            {
                RwInt32 normalSize = sizeof(RpVertexNormal) * worldSector->numVertices;

                if (!RwStreamWrite(stream, worldSector->normals, normalSize))
                {
                    return NULL;
                }
            }

            if (flags & rpWORLDPRELIT)
            {
                RwInt32 preLitLumSize = sizeof(RwRGBA) * worldSector->numVertices;

                if (!RwStreamWrite(stream, worldSector->preLitLum, preLitLumSize))
                {
                    return NULL;
                }
            }

            if (world->numTexCoordSets > 0)
            {
                RwInt32 i;
                RwInt32 vertexTexCoordSize = sizeof(RwTexCoords) * worldSector->numVertices;

                for (i = 0; i < world->numTexCoordSets; i++)
                {
                    if (!RwStreamWriteReal(stream, (const RwReal *)worldSector->texCoords[i], vertexTexCoordSize))
                    {
                        return NULL;
                    }
                }
            }
        }

        if (worldSector->numPolygons)
        {
            RwInt32 polygonSize = sizeof(RpPolygon) * worldSector->numPolygons;

            if (!RwStreamWriteInt16(stream, (const RwInt16 *)worldSector->polygons, polygonSize))
            {
                return NULL;
            }
        }
    }

    if (!_rwPluginRegistryWriteDataChunks(&sectorTKList, stream, worldSector))
    {
        return NULL;
    }

    return worldSector;
}

static void *BinaryWorldMalloc(RwUInt8 **binaryWorldMallocAddr, RwInt32 size)
{
    void *pMemory;

    pMemory = *binaryWorldMallocAddr;
    *binaryWorldMallocAddr += size;

    return pMemory;
}

static void Polygon4byteTo8ByteConvert(RpPolygon *polygons, RwInt32 numPolygons)
{
    RwUInt8 *indices;
    RwUInt8 *tempInds;
    RwInt32 i;

    tempInds = (RwUInt8 *)RwMalloc(sizeof(RwUInt32) * numPolygons, rwID_WORLD);
    memcpy(tempInds, polygons, sizeof(RwUInt32) * numPolygons);

    indices = tempInds;
    for (i = 0; i < numPolygons; i++)
    {
        polygons[i].matIndex = indices[0];
        polygons[i].vertIndex[0] = indices[1];
        polygons[i].vertIndex[1] = indices[2];
        polygons[i].vertIndex[2] = indices[3];
        indices += 4;
    }

    RwFree(tempInds);
}

static RpWorldSector *WorldSectorStreamRead(RwStream *stream, RwUInt8 **binaryWorldMallocAddr, RpWorld *world,
                                            RwUInt32 flags)
{
    RpWorldSector *worldSector;
    _rpWorldSector as;
    RwUInt32 version;
    RwInt32 i;

    if (!RwStreamFindChunk(stream, rwID_STRUCT, NULL, &version))
    {
        return NULL;
    }

    if ((version < rwLIBRARYBASEVERSION) || (version > rwLIBRARYCURRENTVERSION))
    {
        RWERROR((E_RW_BADVERSION));
        return NULL;
    }

    if (RwStreamRead(stream, &as, sizeof(as)) != sizeof(as))
    {
        return NULL;
    }

    RwMemNative32(&as, sizeof(as));
    RwMemFloat32ToReal(&as.inf, sizeof(as.inf));
    RwMemFloat32ToReal(&as.sup, sizeof(as.sup));

    worldSector = (RpWorldSector *)BinaryWorldMalloc(binaryWorldMallocAddr, sectorTKList.sizeOfStruct);
    if (!worldSector)
    {
        RWERROR((E_RW_NOMEM, sectorTKList.sizeOfStruct));
        return NULL;
    }

    worldSector->type = rwSECTORATOMIC;

    worldSector->tightBoundingBox.inf = as.inf;
    worldSector->tightBoundingBox.sup = as.sup;

    worldSector->matListWindowBase = (RwUInt16)as.matListWindowBase;
    worldSector->numPolygons = (RwUInt16)as.numPolygons;
    worldSector->numVertices = (RwUInt16)as.numVertices;

    worldSector->polygons = NULL;
    worldSector->vertices = NULL;
    worldSector->normals = NULL;
    for (i = 0; i < 8; i++)
    {
        worldSector->texCoords[i] = NULL;
    }
    worldSector->preLitLum = NULL;
    worldSector->repEntry = NULL;

    worldSector->pipeline = NULL;

    worldSector->mesh = NULL;

    rwLinkListInitialize(&worldSector->collAtomicsInWorldSector);
    rwLinkListInitialize(&worldSector->noCollAtomicsInWorldSector);
    rwLinkListInitialize(&worldSector->lightsInWorldSector);

    if (!(RpWorldGetFlags(world) & rpWORLDNATIVE))
    {
        if (as.numVertices)
        {
            RwInt32 vertexSize = sizeof(RwV3d) * as.numVertices;

            worldSector->vertices = (RwV3d *)BinaryWorldMalloc(binaryWorldMallocAddr, vertexSize);
            if (!worldSector->vertices)
            {
                RWERROR((E_RW_NOMEM, vertexSize));
                return NULL;
            }

            if (!RwStreamReadReal(stream, (RwReal *)worldSector->vertices, vertexSize))
            {
                return NULL;
            }

            if (flags & rpWORLDNORMALS)
            {
                RwInt32 normalSize = sizeof(RpVertexNormal) * as.numVertices;

                worldSector->normals = (RpVertexNormal *)BinaryWorldMalloc(binaryWorldMallocAddr, normalSize);
                if (!worldSector->normals)
                {
                    RWERROR((E_RW_NOMEM, normalSize));
                    return NULL;
                }

                if (RwStreamRead(stream, worldSector->normals, normalSize) != (RwUInt32)normalSize)
                {
                    return NULL;
                }
            }

            if (flags & rpWORLDPRELIT)
            {
                RwInt32 preLitLumSize = sizeof(RwRGBA) * as.numVertices;

                worldSector->preLitLum = (RwRGBA *)BinaryWorldMalloc(binaryWorldMallocAddr, preLitLumSize);
                if (!worldSector->preLitLum)
                {
                    RWERROR((E_RW_NOMEM, preLitLumSize));
                    return NULL;
                }

                if (!RwStreamRead(stream, worldSector->preLitLum, preLitLumSize))
                {
                    return NULL;
                }
            }

            if (world->numTexCoordSets > 0)
            {
                RwInt32 texCoordSize = sizeof(RwTexCoords) * worldSector->numVertices;

                for (i = 0; i < world->numTexCoordSets; i++)
                {
                    worldSector->texCoords[i] = (RwTexCoords *)BinaryWorldMalloc(binaryWorldMallocAddr, texCoordSize);
                    if (!worldSector->texCoords[i])
                    {
                        RWERROR((E_RW_NOMEM, texCoordSize));
                        return NULL;
                    }

                    if (!RwStreamReadReal(stream, (RwReal *)worldSector->texCoords[i], texCoordSize))
                    {
                        return NULL;
                    }
                }
            }
        }

        if (as.numPolygons)
        {
            RwInt32 polygonSize = sizeof(RpPolygon) * as.numPolygons;
            RwInt32 sizeToRead;

            worldSector->polygons = (RpPolygon *)BinaryWorldMalloc(binaryWorldMallocAddr, polygonSize);
            if (!worldSector->polygons)
            {
                RWERROR((E_RW_NOMEM, polygonSize));
                return NULL;
            }

            // streams before 3.4 have 4-byte polygons, widened after the read
            sizeToRead = polygonSize;
            if (version < 0x30400)
            {
                sizeToRead = polygonSize / 2;
            }

            if (RwStreamRead(stream, worldSector->polygons, sizeToRead) != (RwUInt32)sizeToRead)
            {
                return NULL;
            }

            if (version < 0x30400)
            {
                Polygon4byteTo8ByteConvert(worldSector->polygons, worldSector->numPolygons);
            }
            else
            {
                RwMemNative16(worldSector->polygons, polygonSize);
            }
        }
    }

    _rwPluginRegistryInitObject(&sectorTKList, worldSector);

    lastSeenSectRightsPluginId = 0;
    lastSeenSectExtraData = 0;

    if (!_rwPluginRegistryReadDataChunks(&sectorTKList, stream, worldSector))
    {
        return NULL;
    }

    if (lastSeenSectRightsPluginId)
    {
        _rwPluginRegistryInvokeRights(&sectorTKList, lastSeenSectRightsPluginId, worldSector, lastSeenSectExtraData);
    }

    return worldSector;
}

static RwUInt32 PlaneSectorStreamGetSize(const RpPlaneSector *planeSector, const RpWorld *world, RwUInt32 flags)
{
    RwUInt32 size;

    size = sizeof(_rpPlaneSector) + rwCHUNKHEADERSIZE;

    if (planeSector->leftSubTree->type < 0)
    {
        size += rwCHUNKHEADERSIZE + WorldSectorStreamGetSize((RpWorldSector *)planeSector->leftSubTree, world, flags);
    }
    else
    {
        size += rwCHUNKHEADERSIZE + PlaneSectorStreamGetSize((RpPlaneSector *)planeSector->leftSubTree, world, flags);
    }

    if (planeSector->rightSubTree->type < 0)
    {
        size += rwCHUNKHEADERSIZE + WorldSectorStreamGetSize((RpWorldSector *)planeSector->rightSubTree, world, flags);
    }
    else
    {
        size += rwCHUNKHEADERSIZE + PlaneSectorStreamGetSize((RpPlaneSector *)planeSector->rightSubTree, world, flags);
    }

    return size;
}

static const RpPlaneSector *PlaneSectorStreamWrite(const RpPlaneSector *planeSector, RwStream *stream,
                                                   const RpWorld *world, RwUInt32 flags)
{
    _rpPlaneSector ps;

    if (!RwStreamWriteChunkHeader(stream, rwID_PLANESECT, PlaneSectorStreamGetSize(planeSector, world, flags)))
    {
        return NULL;
    }

    if (!RwStreamWriteChunkHeader(stream, rwID_STRUCT, sizeof(ps)))
    {
        return NULL;
    }

    ps.type = planeSector->type;
    ps.value = planeSector->value;
    ps.leftIsWorldSector = (planeSector->leftSubTree->type < 0);
    ps.rightIsWorldSector = (planeSector->rightSubTree->type < 0);
    ps.leftValue = planeSector->leftValue;
    ps.rightValue = planeSector->rightValue;

    RwMemRealToFloat32(&ps.value, sizeof(ps.value));
    RwMemRealToFloat32(&ps.leftValue, sizeof(ps.leftValue));
    RwMemRealToFloat32(&ps.rightValue, sizeof(ps.rightValue));
    RwMemLittleEndian32(&ps, sizeof(ps));

    if (!RwStreamWrite(stream, &ps, sizeof(ps)))
    {
        return NULL;
    }

    if (planeSector->leftSubTree->type < 0)
    {
        if (!WorldSectorStreamWrite((RpWorldSector *)planeSector->leftSubTree, stream, world, flags))
        {
            return NULL;
        }
    }
    else
    {
        if (!PlaneSectorStreamWrite((RpPlaneSector *)planeSector->leftSubTree, stream, world, flags))
        {
            return NULL;
        }
    }

    if (planeSector->rightSubTree->type < 0)
    {
        if (!WorldSectorStreamWrite((RpWorldSector *)planeSector->rightSubTree, stream, world, flags))
        {
            return NULL;
        }
    }
    else
    {
        if (!PlaneSectorStreamWrite((RpPlaneSector *)planeSector->rightSubTree, stream, world, flags))
        {
            return NULL;
        }
    }

    return planeSector;
}

// Each subtree branch checks its own read (the line table has the merged compare as line 0); one check after the
// if/else makes clang fold the last one into a select, and planeSector loses r4 (the return value's register).
static RpPlaneSector *PlaneSectorStreamRead(RwStream *stream, RwUInt8 **binaryWorldMallocAddr, RpWorld *world,
                                            RwUInt32 flags)
{
    RpPlaneSector *planeSector;
    _rpPlaneSector ps;
    RwUInt32 size, version;

    if (!RwStreamFindChunk(stream, rwID_STRUCT, &size, &version))
    {
        return NULL;
    }

    if ((version < rwLIBRARYBASEVERSION) || (version > rwLIBRARYCURRENTVERSION))
    {
        RWERROR((E_RW_BADVERSION));
        return NULL;
    }

    memset(&ps, 0, sizeof(ps));
    if (RwStreamRead(stream, &ps, size) != size)
    {
        return NULL;
    }

    RwMemNative32(&ps, sizeof(ps));
    RwMemFloat32ToReal(&ps.value, sizeof(ps.value));
    RwMemFloat32ToReal(&ps.leftValue, sizeof(ps.leftValue));
    RwMemFloat32ToReal(&ps.rightValue, sizeof(ps.rightValue));

    planeSector = (RpPlaneSector *)BinaryWorldMalloc(binaryWorldMallocAddr, sizeof(RpPlaneSector));
    if (!planeSector)
    {
        RWERROR((E_RW_NOMEM, sizeof(RpPlaneSector)));
        return NULL;
    }

    planeSector->type = ps.type;
    planeSector->value = ps.value;

    if (flags & rpWORLDSECTORSOVERLAP)
    {
        planeSector->leftValue = ps.leftValue;
        planeSector->rightValue = ps.rightValue;
    }
    else
    {
        planeSector->leftValue = ps.value;
        planeSector->rightValue = ps.value;
    }

    if (ps.leftIsWorldSector)
    {
        if (!RwStreamFindChunk(stream, rwID_ATOMICSECT, NULL, &version))
        {
            return NULL;
        }

        if ((version < rwLIBRARYBASEVERSION) || (version > rwLIBRARYCURRENTVERSION))
        {
            RWERROR((E_RW_BADVERSION));
            return NULL;
        }

        planeSector->leftSubTree = (RpSector *)WorldSectorStreamRead(stream, binaryWorldMallocAddr, world, flags);

        if (!planeSector->leftSubTree)
        {
            return NULL;
        }
    }
    else
    {
        if (!RwStreamFindChunk(stream, rwID_PLANESECT, NULL, &version))
        {
            return NULL;
        }

        if ((version < rwLIBRARYBASEVERSION) || (version > rwLIBRARYCURRENTVERSION))
        {
            RWERROR((E_RW_BADVERSION));
            return NULL;
        }

        planeSector->leftSubTree = (RpSector *)PlaneSectorStreamRead(stream, binaryWorldMallocAddr, world, flags);

        if (!planeSector->leftSubTree)
        {
            return NULL;
        }
    }

    if (ps.rightIsWorldSector)
    {
        if (!RwStreamFindChunk(stream, rwID_ATOMICSECT, NULL, &version))
        {
            return NULL;
        }

        if ((version < rwLIBRARYBASEVERSION) || (version > rwLIBRARYCURRENTVERSION))
        {
            RWERROR((E_RW_BADVERSION));
            return NULL;
        }

        planeSector->rightSubTree = (RpSector *)WorldSectorStreamRead(stream, binaryWorldMallocAddr, world, flags);

        if (!planeSector->rightSubTree)
        {
            return NULL;
        }
    }
    else
    {
        if (!RwStreamFindChunk(stream, rwID_PLANESECT, NULL, &version))
        {
            return NULL;
        }

        if ((version < rwLIBRARYBASEVERSION) || (version > rwLIBRARYCURRENTVERSION))
        {
            RWERROR((E_RW_BADVERSION));
            return NULL;
        }

        planeSector->rightSubTree = (RpSector *)PlaneSectorStreamRead(stream, binaryWorldMallocAddr, world, flags);

        if (!planeSector->rightSubTree)
        {
            return NULL;
        }
    }

    return planeSector;
}

static void WorldFindSize(const RpWorld *world, RwInt32 *numPolygons, RwInt32 *numVertices, RwInt32 *numPlaneSectors,
                          RwInt32 *numWorldSectors)
{
    RwInt32 nStack = 0;
    RpSector *spaStack[rpWORLDMAXBSPDEPTH];
    RpSector *spSect = world->rootSector;

    *numPolygons = 0;
    *numVertices = 0;
    *numPlaneSectors = 0;
    *numWorldSectors = 0;

    do
    {
        if (spSect->type <= rwSECTORATOMIC)
        {
            RpWorldSector *worldSector = (RpWorldSector *)spSect;

            (*numWorldSectors)++;
            (*numPolygons) += worldSector->numPolygons;
            (*numVertices) += worldSector->numVertices;

            spSect = spaStack[nStack--];
        }
        else
        {
            RpPlaneSector *pspPlane = (RpPlaneSector *)spSect;

            (*numPlaneSectors)++;

            spSect = pspPlane->leftSubTree;
            spaStack[++nStack] = pspPlane->rightSubTree;
        }
    } while (nStack >= 0);
}

RwUInt32 RpWorldStreamGetSize(const RpWorld *world)
{
    RwUInt32 size;
    RwUInt32 flags = RpWorldGetFlags(world);

    size = sizeof(_rpWorld) + rwCHUNKHEADERSIZE;
    size += _rpMaterialListStreamGetSize(&world->matList) + rwCHUNKHEADERSIZE;

    if (world->rootSector->type < 0)
    {
        size += rwCHUNKHEADERSIZE + WorldSectorStreamGetSize((RpWorldSector *)world->rootSector, world, flags);
    }
    else
    {
        size += rwCHUNKHEADERSIZE + PlaneSectorStreamGetSize((RpPlaneSector *)world->rootSector, world, flags);
    }

    size += rwCHUNKHEADERSIZE + _rwPluginRegistryGetSize(&worldTKList, world);

    return size;
}

const RpWorld *RpWorldStreamWrite(const RpWorld *world, RwStream *stream)
{
    _rpWorld w;
    RwInt32 numPolygons, numVertices;
    RwInt32 numPlaneSectors, numWorldSectors;
    RwUInt32 flags;

    flags = RpWorldGetFlags(world);

    if (!RwStreamWriteChunkHeader(stream, rwID_WORLD, RpWorldStreamGetSize(world)))
    {
        return NULL;
    }

    if (!RwStreamWriteChunkHeader(stream, rwID_STRUCT, sizeof(w)))
    {
        return NULL;
    }

    WorldFindSize(world, &numPolygons, &numVertices, &numPlaneSectors, &numWorldSectors);

    w.format = flags | rpWORLDSECTORSOVERLAP | rpWORLDTEXCOORDSETS(world->numTexCoordSets);
    w.rootIsWorldSector = (world->rootSector->type < 0);
    w.invWorldOrigin.x = -world->worldOrigin.x;
    w.invWorldOrigin.y = -world->worldOrigin.y;
    w.invWorldOrigin.z = -world->worldOrigin.z;
    // numVertices read first, as the DWARF's local order (first DBG_VALUE) says; with the declaration order, it
    // gives the counters' loop phis the original's registers
    w.numVertices = numVertices;
    w.numPolygons = numPolygons;
    w.numPlaneSectors = numPlaneSectors;
    w.numWorldSectors = numWorldSectors;
    w.colSectorSize = 0;
    w.boundingBox = world->boundingBox;

    RwMemRealToFloat32(&w.invWorldOrigin, sizeof(w.invWorldOrigin));
    RwMemRealToFloat32(&w.boundingBox, sizeof(w.boundingBox));
    RwMemLittleEndian32(&w, sizeof(w));

    if (!RwStreamWrite(stream, &w, sizeof(w)))
    {
        return NULL;
    }

    if (!_rpMaterialListStreamWrite(&world->matList, stream))
    {
        return NULL;
    }

    if (world->rootSector->type < 0)
    {
        if (!WorldSectorStreamWrite((RpWorldSector *)world->rootSector, stream, world, flags))
        {
            return NULL;
        }
    }
    else
    {
        if (!PlaneSectorStreamWrite((RpPlaneSector *)world->rootSector, stream, world, flags))
        {
            return NULL;
        }
    }

    if (!_rwPluginRegistryWriteDataChunks(&worldTKList, stream, world))
    {
        return NULL;
    }

    return world;
}

RpWorld *RpWorldStreamRead(RwStream *stream)
{
    RpWorld *world;
    _rpWorld w;
    RwInt32 i;
    RwUInt8 *binaryWorldMallocAddr;
    RwInt32 worldSize;
    RwUInt32 size, worldVersion, version;
    RwInt32 flags;
    RwUInt32 numTexCoordSets;

    if (!RwStreamFindChunk(stream, rwID_STRUCT, &size, &worldVersion))
    {
        return NULL;
    }

    if ((worldVersion < rwLIBRARYBASEVERSION) || (worldVersion > rwLIBRARYCURRENTVERSION))
    {
        RWERROR((E_RW_BADVERSION));
        return NULL;
    }

    memset(&w, 0, sizeof(w));

    if (worldVersion <= 0x34000)
    {
        rpWorldChunkInfo34000 tmpWorld34000;

        memset(&tmpWorld34000, 0, sizeof(tmpWorld34000));
        if (RwStreamRead(stream, &tmpWorld34000, size) != size)
        {
            return NULL;
        }

        w.rootIsWorldSector = tmpWorld34000.rootIsWorldSector;
        w.invWorldOrigin = tmpWorld34000.invWorldOrigin;
        w.numPolygons = tmpWorld34000.numPolygons;
        w.numVertices = tmpWorld34000.numVertices;
        w.numPlaneSectors = tmpWorld34000.numPlaneSectors;
        w.numWorldSectors = tmpWorld34000.numWorldSectors;
        w.colSectorSize = tmpWorld34000.colSectorSize;
        w.format = tmpWorld34000.format;
    }
    else
    {
        if (RwStreamRead(stream, &w, size) != size)
        {
            return NULL;
        }
    }

    if (w.colSectorSize > 0)
    {
        RWERROR((E_RW_BADVERSION));
        return NULL;
    }

    RwMemNative32(&w, sizeof(w));
    RwMemFloat32ToReal(&w.boundingBox, sizeof(w.boundingBox));
    RwMemFloat32ToReal(&w.invWorldOrigin, sizeof(w.invWorldOrigin));

    worldSize = worldTKList.sizeOfStruct + (sizeof(RpPlaneSector) * w.numPlaneSectors) +
                (w.numWorldSectors * sectorTKList.sizeOfStruct);

    flags = w.format;

    // The number of sets from the format's bits 16 to 23 (rpWORLDTEXCOORDSETS), or from the flags of older streams
    numTexCoordSets = (flags & 0xff0000) ? ((flags & 0xff0000) >> 16)
                                         : ((flags & rpWORLDTEXTURED2) ? 2 : ((flags & rpWORLDTEXTURED) ? 1 : 0));

    if (!(flags & rpWORLDNATIVE))
    {
        worldSize += sizeof(RwV3d) * w.numVertices;

        if (flags & rpWORLDNORMALS)
        {
            worldSize += sizeof(RpVertexNormal) * w.numVertices;
        }

        if (flags & rpWORLDPRELIT)
        {
            worldSize += sizeof(RwRGBA) * w.numVertices;
        }

        if (numTexCoordSets)
        {
            worldSize += sizeof(RwTexCoords) * numTexCoordSets * w.numVertices;
        }

        worldSize += sizeof(RpPolygon) * w.numPolygons;
    }

    world = (RpWorld *)RwMalloc(worldSize, rwID_WORLD);
    if (!world)
    {
        RWERROR((E_RW_NOMEM, worldSize));
        return NULL;
    }

    memset(world, 0, worldSize);

    binaryWorldMallocAddr = (RwUInt8 *)world + worldTKList.sizeOfStruct;

    rwObjectInitialize(world, rpWORLD, 0);
    rwObjectSetPrivateFlags(world, rpWORLDSINGLEMALLOC);

    _rpWorldRegisterWorld(world, worldSize);

    world->flags = flags;
    world->renderOrder = rpWORLDRENDERBACK2FRONT;

    world->worldOrigin.x = -w.invWorldOrigin.x;
    world->worldOrigin.y = -w.invWorldOrigin.y;
    world->worldOrigin.z = -w.invWorldOrigin.z;

    world->numTexCoordSets = numTexCoordSets;
    world->rootSector = NULL;
    world->pipeline = NULL;

    if (!RwStreamFindChunk(stream, rwID_MATLIST, NULL, &version))
    {
        _rpWorldUnregisterWorld(world);
        RwFree(world);
        return NULL;
    }

    if ((version < rwLIBRARYBASEVERSION) || (version > rwLIBRARYCURRENTVERSION))
    {
        RWERROR((E_RW_BADVERSION));
        return NULL;
    }

    if (!_rpMaterialListStreamRead(stream, &world->matList))
    {
        _rpWorldUnregisterWorld(world);
        RwFree(world);
        return NULL;
    }

    if (w.rootIsWorldSector)
    {
        if (!RwStreamFindChunk(stream, rwID_ATOMICSECT, NULL, &version))
        {
            _rpWorldUnregisterWorld(world);
            RwFree(world);
            return NULL;
        }

        if ((version < rwLIBRARYBASEVERSION) || (version > rwLIBRARYCURRENTVERSION))
        {
            RWERROR((E_RW_BADVERSION));
            _rpWorldUnregisterWorld(world);
            RwFree(world);
            return NULL;
        }

        world->rootSector = (RpSector *)WorldSectorStreamRead(stream, &binaryWorldMallocAddr, world, flags);
        if (!world->rootSector)
        {
            _rpWorldUnregisterWorld(world);
            RwFree(world);
            return NULL;
        }
    }
    else
    {
        if (!RwStreamFindChunk(stream, rwID_PLANESECT, NULL, &version))
        {
            _rpWorldUnregisterWorld(world);
            RwFree(world);
            return NULL;
        }

        if ((version < rwLIBRARYBASEVERSION) || (version > rwLIBRARYCURRENTVERSION))
        {
            RWERROR((E_RW_BADVERSION));
            _rpWorldUnregisterWorld(world);
            RwFree(world);
            return NULL;
        }

        world->rootSector = (RpSector *)PlaneSectorStreamRead(stream, &binaryWorldMallocAddr, world, flags);
        if (!world->rootSector)
        {
            _rpWorldUnregisterWorld(world);
            RwFree(world);
            return NULL;
        }
    }

    world->numClumpsInWorld = 0;
    world->currentClumpLink = rwLinkListGetTerminator(&world->clumpList);
    rwLinkListInitialize(&world->clumpList);
    rwLinkListInitialize(&world->lightList);
    rwLinkListInitialize(&world->directionalLightList);

    // streams before 3.4.0.3 have no bounding box: it's computed
    if (worldVersion < 0x34003)
    {
        _rpWorldFindBBox(world, &world->boundingBox);
    }
    else
    {
        world->boundingBox = w.boundingBox;
    }

    _rpWorldSetupSectorBoundingBoxes(world);

    RpWorldSetSectorRenderCallBack(world, NULL);

    for (i = 0; i < world->matList.numMaterials; i++)
    {
        RwTexture *tex;
        RpMaterial *mat;

        mat = world->matList.materials[i];
        tex = mat->texture;
        if (tex)
        {
            RpMaterialSetTexture(mat, tex);
        }
    }

    _rwPluginRegistryInitObject(&worldTKList, world);

    lastSeenWorldRightsPluginId = 0;
    lastSeenWorldExtraData = 0;

    if (!_rwPluginRegistryReadDataChunks(&worldTKList, stream, world))
    {
        _rpWorldUnregisterWorld(world);
        RwFree(world);
        return NULL;
    }

    if (lastSeenWorldRightsPluginId)
    {
        _rwPluginRegistryInvokeRights(&worldTKList, lastSeenWorldRightsPluginId, world, lastSeenWorldExtraData);
    }

    if (!RpWorldUnlock(world))
    {
        RpWorldDestroy(world);
        return NULL;
    }

    return world;
}

RpWorldSectorChunkInfo *_rpWorldSectorChunkInfoRead(RwStream *stream, RpWorldSectorChunkInfo *worldSectorChunkInfo,
                                                    RwInt32 *bytesRead)
{
    RwUInt32 size, readSize;

    if (!RwStreamFindChunk(stream, rwID_STRUCT, &size, NULL))
    {
        return NULL;
    }

    readSize = sizeof(RpWorldSectorChunkInfo);
    memset(worldSectorChunkInfo, 0, readSize);
    if (RwStreamRead(stream, worldSectorChunkInfo, readSize) != readSize)
    {
        return NULL;
    }

    *bytesRead = size + rwCHUNKHEADERSIZE;
    RwStreamSkip(stream, size - readSize);

    RwMemNative32(worldSectorChunkInfo, sizeof(RpWorldSectorChunkInfo));
    RwMemFloat32ToReal(&worldSectorChunkInfo->inf, sizeof(worldSectorChunkInfo->inf));
    RwMemFloat32ToReal(&worldSectorChunkInfo->sup, sizeof(worldSectorChunkInfo->sup));

    return worldSectorChunkInfo;
}

RpPlaneSectorChunkInfo *_rpPlaneSectorChunkInfoRead(RwStream *stream, RpPlaneSectorChunkInfo *planeSectorChunkInfo,
                                                    RwInt32 *bytesRead)
{
    RwUInt32 size, readSize;

    if (!RwStreamFindChunk(stream, rwID_STRUCT, &size, NULL))
    {
        return NULL;
    }

    readSize = sizeof(RpPlaneSectorChunkInfo);
    memset(planeSectorChunkInfo, 0, readSize);
    if (RwStreamRead(stream, planeSectorChunkInfo, readSize) != readSize)
    {
        return NULL;
    }

    *bytesRead = size + rwCHUNKHEADERSIZE;
    RwStreamSkip(stream, size - readSize);

    RwMemNative32(planeSectorChunkInfo, sizeof(RpPlaneSectorChunkInfo));
    RwMemFloat32ToReal(&planeSectorChunkInfo->value, sizeof(planeSectorChunkInfo->value));
    RwMemFloat32ToReal(&planeSectorChunkInfo->leftValue, sizeof(planeSectorChunkInfo->leftValue));
    RwMemFloat32ToReal(&planeSectorChunkInfo->rightValue, sizeof(planeSectorChunkInfo->rightValue));

    return planeSectorChunkInfo;
}

RpWorldChunkInfo *_rpWorldChunkInfoRead(RwStream *stream, RpWorldChunkInfo *worldChunkInfo, RwInt32 *bytesRead)
{
    RwUInt32 size;
    RwUInt32 version;

    if (!RwStreamFindChunk(stream, rwID_STRUCT, &size, &version))
    {
        return NULL;
    }

    if ((version < rwLIBRARYBASEVERSION) || (version > rwLIBRARYCURRENTVERSION))
    {
        RWERROR((E_RW_BADVERSION));
        return NULL;
    }

    memset(worldChunkInfo, 0, sizeof(RpWorldChunkInfo));

    if (version <= 0x34000)
    {
        rpWorldChunkInfo34000 tmpWorld34000;

        memset(&tmpWorld34000, 0, sizeof(tmpWorld34000));
        if (RwStreamRead(stream, &tmpWorld34000, size) != size)
        {
            return NULL;
        }

        worldChunkInfo->rootIsWorldSector = tmpWorld34000.rootIsWorldSector;
        worldChunkInfo->invWorldOrigin = tmpWorld34000.invWorldOrigin;
        worldChunkInfo->numPolygons = tmpWorld34000.numPolygons;
        worldChunkInfo->numVertices = tmpWorld34000.numVertices;
        worldChunkInfo->numPlaneSectors = tmpWorld34000.numPlaneSectors;
        worldChunkInfo->numWorldSectors = tmpWorld34000.numWorldSectors;
        worldChunkInfo->colSectorSize = tmpWorld34000.colSectorSize;
        worldChunkInfo->format = tmpWorld34000.format;
    }
    else
    {
        if (RwStreamRead(stream, worldChunkInfo, size) != size)
        {
            return NULL;
        }
    }

    RwMemNative32(worldChunkInfo, sizeof(RpWorldChunkInfo));
    RwMemFloat32ToReal(&worldChunkInfo->boundingBox, sizeof(worldChunkInfo->boundingBox));
    RwMemFloat32ToReal(&worldChunkInfo->invWorldOrigin, sizeof(worldChunkInfo->invWorldOrigin));

    *bytesRead = size + rwCHUNKHEADERSIZE;

    return worldChunkInfo;
}

void *_rpBinaryWorldClose(void *instance, RwInt32 offset, RwInt32 size)
{
    binWorldModule.numInstances--;

    return instance;
}

void *_rpBinaryWorldOpen(void *instance, RwInt32 offset, RwInt32 size)
{
    binWorldModule.globalsOffset = offset;
    binWorldModule.numInstances++;

    return instance;
}
