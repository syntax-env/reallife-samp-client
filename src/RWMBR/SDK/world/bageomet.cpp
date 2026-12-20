#include <string.h>
#include "bageomet.h"
#include "bamatlst.h"
#include "bamateri.h"
#include "bamesh.h"
#include "bameshop.h"
#include "../include/mbr/rpworld.rpe.h"
#include "../gl2toes2/emuinternal.h"
#include "../os/mbr/ostypes.h"
#include "../src/babbox.h"
#include "../src/plcore/babinary.h"
#include "../src/plcore/baerr.h"
#include "../src/plcore/balibtyp.h"
#include "../src/plcore/bamatrix.h"
#include "../src/plcore/baresour.h"
#include "../src/plcore/bastream.h"
#include "../src/plcore/batkreg.h"
#include "../src/plcore/batype.h"
#include "../src/plcore/bavector.h"

// RenderWare's (not in the DWARF)
#define rpGEOMETRY 8

static RwModuleInfo geometryModule;

static RwPluginRegistry geometryTKList = {sizeof(RpGeometry), sizeof(RpGeometry), 0, 0, NULL, NULL};

static RwBool GeometryAnnihilate(RpGeometry *geometry)
{
    if (geometry->repEntry)
    {
        RwResourcesFreeResEntry(geometry->repEntry);
    }

    geometry->refCount++;

    RpGeometryLock(geometry, rpGEOMETRYLOCKALL);

    _rwPluginRegistryDeInitObject(&geometryTKList, geometry);

    if (geometry->morphTarget)
    {
        RwFree(geometry->morphTarget);
        geometry->morphTarget = NULL;
    }

    _rpMaterialListDeinitialize(&geometry->matList);

    if (geometry->vertexBuffer)
    {
        emu_ArraysDelete(geometry->vertexBuffer);
        geometry->vertexBuffer = 0;
    }

    geometry->refCount--;

    RwFree(geometry);

    return TRUE;
}

void *_rpGeometryOpen(void *instance, RwInt32 offset, RwInt32 size)
{
    geometryModule.globalsOffset = offset;
    geometryModule.numInstances++;

    return instance;
}

void *_rpGeometryClose(void *instance, RwInt32 offset, RwInt32 size)
{
    geometryModule.numInstances--;

    return instance;
}

RwPluginRegEntry *_rpGeometryGetTKListFirstRegEntry()
{
    return geometryTKList.firstRegEntry;
}

RpGeometry *RpGeometryTransform(RpGeometry *geometry, const RwMatrix *matrix)
{
    RwInt32 i, j;

    if (RpGeometryLock(geometry, rpGEOMETRYLOCKVERTICES | rpGEOMETRYLOCKNORMALS))
    {
        for (i = 0; i < geometry->numMorphTargets; i++)
        {
            RpMorphTarget *morphTarget = &geometry->morphTarget[i];
            RwV3d *normals = morphTarget->normals;
            RwV3d *vpVert = morphTarget->verts;

            RwV3dTransformPoints(vpVert, vpVert, geometry->numVertices, matrix);

            if (normals)
            {
                RwV3dTransformVectors(normals, normals, geometry->numVertices, matrix);

                j = geometry->numVertices;
                while (j--)
                {
                    _rwV3dNormalize(normals, normals);
                    normals++;
                }
            }

            RpMorphTargetCalcBoundingSphere(morphTarget, &morphTarget->boundingSphere);
        }

        if (!RpGeometryUnlock(geometry))
        {
            RpGeometryDestroy(geometry);
            return NULL;
        }

        return geometry;
    }

    return NULL;
}

RpGeometry *RpGeometryCreateSpace(RwReal radius)
{
    RpGeometry *geometry;

    geometry = RpGeometryCreate(0, 0, 0);
    if (geometry)
    {
        RpMorphTarget *morphTarget = RpGeometryGetMorphTarget(geometry, 0);

        morphTarget->boundingSphere.center.x = (RwReal)(0);
        morphTarget->boundingSphere.center.y = (RwReal)(0);
        morphTarget->boundingSphere.center.z = (RwReal)(0);
        morphTarget->boundingSphere.radius = radius;
    }

    if (!RpGeometryUnlock(geometry))
    {
        RpGeometryDestroy(geometry);
        geometry = NULL;
    }

    return geometry;
}

const RpMorphTarget *RpMorphTargetCalcBoundingSphere(const RpMorphTarget *morphTarget, RwSphere *boundingSphere)
{
    RpGeometry *geometry = morphTarget->parentGeom;
    RwV3d *vert;
    RwInt32 numVerts = geometry->numVertices;
    RwSphere sphere;
    RwReal sphere_radius;
    RwBBox boundBox;

    RwBBoxCalculate(&boundBox, morphTarget->verts, numVerts);

    RwV3dAdd(&sphere.center, &boundBox.inf, &boundBox.sup);
    RwV3dScale(&sphere.center, &sphere.center, (RwReal)(0.5));

    sphere_radius = (RwReal)(0);
    vert = morphTarget->verts;
    while (numVerts--)
    {
        RwReal nDist;
        RwV3d vTmp;

        RwV3dSub(&vTmp, vert, &sphere.center);
        nDist = RwV3dDotProduct(&vTmp, &vTmp);

        if (nDist > sphere_radius)
        {
            sphere_radius = nDist;
        }

        vert++;
    }

    if (sphere_radius > (RwReal)(0))
    {
        sphere_radius = _rwSqrt(sphere_radius);
    }

    sphere.radius = sphere_radius * (RwReal)(1.001);

    *boundingSphere = sphere;

    return morphTarget;
}

RwInt32 RpGeometryAddMorphTargets(RpGeometry *geometry, RwInt32 mtcount)
{
    RwInt32 i;
    RwUInt32 mtsize, bytes;
    RpMorphTarget *morphTarget;
    RwV3d *vertexData;

    mtsize = sizeof(RpMorphTarget);
    if (!(RpGeometryGetFlags(geometry) & rpGEOMETRYNATIVE))
    {
        mtsize += sizeof(RwV3d) * geometry->numVertices;
        if (RpGeometryGetFlags(geometry) & rpGEOMETRYNORMALS)
        {
            mtsize += sizeof(RwV3d) * geometry->numVertices;
        }
    }

    bytes = mtsize * (geometry->numMorphTargets + mtcount);

    // The morph targets and their vertex arrays share one block, the array first: growing it moves the vertex data
    // up (copied from the end) to make room for the new entries
    if (geometry->morphTarget)
    {
        RwUInt8 *src, *dst;
        RwInt32 len;

        morphTarget = (RpMorphTarget *)RwRealloc(geometry->morphTarget, bytes, rwID_GEOMETRY);
        if (!morphTarget)
        {
            RWERROR((E_RW_NOMEM, bytes));
            return -1;
        }

        src = (RwUInt8 *)morphTarget + (mtsize * geometry->numMorphTargets) - 1;
        dst = src + (sizeof(RpMorphTarget) * mtcount);
        len = (mtsize * geometry->numMorphTargets) - (sizeof(RpMorphTarget) * geometry->numMorphTargets);

        while (len--)
        {
            *dst-- = *src--;
        }
    }
    else
    {
        morphTarget = (RpMorphTarget *)RwMalloc(bytes, rwID_GEOMETRY);
        if (!morphTarget)
        {
            RWERROR((E_RW_NOMEM, bytes));
            return -1;
        }
    }

    geometry->numMorphTargets += mtcount;
    geometry->morphTarget = morphTarget;

    vertexData = (RwV3d *)((RwUInt8 *)morphTarget + (sizeof(RpMorphTarget) * geometry->numMorphTargets));

    for (i = 0; i < geometry->numMorphTargets; i++)
    {
        RpMorphTarget *aMorph = &geometry->morphTarget[i];

        aMorph->verts = NULL;
        aMorph->normals = NULL;

        if (!(RpGeometryGetFlags(geometry) & rpGEOMETRYNATIVE) && geometry->numVertices)
        {
            aMorph->verts = vertexData;
            vertexData += geometry->numVertices;

            if (RpGeometryGetFlags(geometry) & rpGEOMETRYNORMALS)
            {
                aMorph->normals = vertexData;
                vertexData += geometry->numVertices;
            }
        }
    }

    for (i = geometry->numMorphTargets - mtcount; i < geometry->numMorphTargets; i++)
    {
        RpMorphTarget *aMorph = &geometry->morphTarget[i];

        aMorph->parentGeom = geometry;
        aMorph->boundingSphere.center.x = (RwReal)(0);
        aMorph->boundingSphere.center.y = (RwReal)(0);
        aMorph->boundingSphere.center.z = (RwReal)(0);
        aMorph->boundingSphere.radius = (RwReal)(0);
    }

    return geometry->numMorphTargets - mtcount;
}

RwInt32 RpGeometryAddMorphTarget(RpGeometry *geometry)
{
    return RpGeometryAddMorphTargets(geometry, 1);
}

RpGeometry *RpGeometryRemoveMorphTarget(RpGeometry *geometry, RwInt32 morphTargetIndex)
{
    RwInt32 i, numMorphs;
    RwUInt32 mtsize, bytes;
    RpMorphTarget *morphTarget;
    RwV3d *vertexData;
    RwUInt8 *srcData, *dstData;

    mtsize = sizeof(RpMorphTarget) + (sizeof(RwV3d) * geometry->numVertices);
    if (RpGeometryGetFlags(geometry) & rpGEOMETRYNORMALS)
    {
        mtsize += sizeof(RwV3d) * geometry->numVertices;
    }

    bytes = mtsize * (geometry->numMorphTargets - 1);

    morphTarget = (RpMorphTarget *)RwMalloc(bytes, rwID_GEOMETRY);
    if (!morphTarget)
    {
        RWERROR((E_RW_NOMEM, bytes));
        return NULL;
    }

    numMorphs = 0;
    for (i = 0; i < geometry->numMorphTargets; i++)
    {
        if (i != morphTargetIndex)
        {
            morphTarget[numMorphs] = geometry->morphTarget[i];
            numMorphs++;
        }
    }

    srcData = (RwUInt8 *)geometry->morphTarget + (sizeof(RpMorphTarget) * geometry->numMorphTargets);
    dstData = (RwUInt8 *)morphTarget + (sizeof(RpMorphTarget) * numMorphs);
    for (i = 0; i < geometry->numMorphTargets; i++)
    {
        if (i != morphTargetIndex)
        {
            memcpy(dstData, srcData, mtsize - sizeof(RpMorphTarget));
            dstData += mtsize - sizeof(RpMorphTarget);
        }
        srcData += mtsize - sizeof(RpMorphTarget);
    }

    RwFree(geometry->morphTarget);
    geometry->morphTarget = morphTarget;
    geometry->numMorphTargets--;

    vertexData = (RwV3d *)((RwUInt8 *)morphTarget + (sizeof(RpMorphTarget) * geometry->numMorphTargets));

    for (i = 0; i < geometry->numMorphTargets; i++)
    {
        RpMorphTarget *aMorph = &geometry->morphTarget[i];

        aMorph->verts = NULL;
        aMorph->normals = NULL;

        if (geometry->numVertices)
        {
            aMorph->verts = vertexData;
            vertexData += geometry->numVertices;

            if (RpGeometryGetFlags(geometry) & rpGEOMETRYNORMALS)
            {
                aMorph->normals = vertexData;
                vertexData += geometry->numVertices;
            }
        }
    }

    return geometry;
}

const RpGeometry *RpGeometryTriangleSetVertexIndices(const RpGeometry *geometry, RpTriangle *triangle, RwUInt16 vert1,
                                                     RwUInt16 vert2, RwUInt16 vert3)
{
    triangle->vertIndex[0] = vert1;
    triangle->vertIndex[1] = vert2;
    triangle->vertIndex[2] = vert3;

    return geometry;
}

RpGeometry *RpGeometryTriangleSetMaterial(RpGeometry *geometry, RpTriangle *triangle, RpMaterial *material)
{
    if (material)
    {
        RwInt32 i;

        i = _rpMaterialListFindMaterialIndex(&geometry->matList, material);
        if (i < 0)
        {
            i = _rpMaterialListAppendMaterial(&geometry->matList, material);
            if (i < 0)
            {
                return NULL;
            }
        }

        triangle->matIndex = (RwInt16)i;
    }
    else
    {
        triangle->matIndex = -1;
    }

    return geometry;
}

const RpGeometry *RpGeometryTriangleGetVertexIndices(const RpGeometry *geometry, const RpTriangle *triangle,
                                                     RwUInt16 *vert1, RwUInt16 *vert2, RwUInt16 *vert3)
{
    if (vert1)
    {
        *vert1 = triangle->vertIndex[0];
    }
    if (vert2)
    {
        *vert2 = triangle->vertIndex[1];
    }
    if (vert3)
    {
        *vert3 = triangle->vertIndex[2];
    }

    return geometry;
}

RpMaterial *RpGeometryTriangleGetMaterial(const RpGeometry *geometry, const RpTriangle *triangle)
{
    if (triangle->matIndex != -1)
    {
        RpMaterial *materialRet;

        materialRet = RpGeometryGetMaterial(geometry, triangle->matIndex);
        return materialRet;
    }

    return NULL;
}

RpGeometry *RpGeometryForAllMaterials(RpGeometry *geometry, RpMaterialCallBack fpCallBack, void *pData)
{
    RwInt32 numMaterials;
    RwInt32 i;

    numMaterials = geometry->matList.numMaterials;
    for (i = 0; i < numMaterials; i++)
    {
        RpMaterial *material = RpGeometryGetMaterial(geometry, i);

        if (!fpCallBack(material, pData))
        {
            break;
        }
    }

    return geometry;
}

RpGeometry *RpGeometryLock(RpGeometry *geometry, RwInt32 lockMode)
{
    geometry->lockedSinceLastInst |= lockMode;

    if (lockMode & rpGEOMETRYLOCKPOLYGONS)
    {
        if (geometry->mesh)
        {
            _rpMeshDestroy(geometry->mesh);
            geometry->mesh = NULL;
        }
    }

    return geometry;
}

RpGeometry *RpGeometryUnlock(RpGeometry *geometry)
{
    if (!geometry->mesh)
    {
        RpBuildMesh *buildMesh;

        buildMesh = _rpBuildMeshCreate(geometry->numTriangles);
        if (!buildMesh)
        {
            return NULL;
        }

        {
            RpMeshHeader *newMesh;
            RwInt32 i;

            for (i = 0; i < geometry->numTriangles; i++)
            {
                RpTriangle *triangle = &geometry->triangles[i];
                RpMaterial *material;

                if (triangle->matIndex != -1)
                {
                    material = _rpMaterialListGetMaterial(&geometry->matList, triangle->matIndex);
                }
                else
                {
                    material = NULL;
                }

                _rpBuildMeshAddTriangle(buildMesh, material, triangle->vertIndex[0], triangle->vertIndex[1],
                                        triangle->vertIndex[2]);
            }

            // rpGEOMETRYTRISTRIP and rpMESHHEADERTRISTRIP are both 1, so this compiles to the flag test alone; the
            // original names the mesh flag (RpMeshHeaderFlags is in its unit's DWARF here)
            newMesh = _rpMeshOptimise(buildMesh,
                                      (RpGeometryGetFlags(geometry) & rpGEOMETRYTRISTRIP) ? rpMESHHEADERTRISTRIP : 0);
            if (!newMesh)
            {
                _rpBuildMeshDestroy(buildMesh);
                return NULL;
            }

            geometry->mesh = newMesh;
        }
    }

    return geometry;
}

const RpGeometry *RpGeometryForAllMeshes(const RpGeometry *geometry, RpMeshCallBack fpCallBack, void *pData)
{
    if (geometry->mesh && _rpMeshHeaderForAllMeshes(geometry->mesh, fpCallBack, pData))
    {
        return geometry;
    }

    return NULL;
}

RpGeometry *RpGeometryCreate(RwInt32 numVerts, RwInt32 numTriangles, RwUInt32 format)
{
    RpGeometry *geometry;
    RwUInt8 *goffset;
    RwUInt32 gsize;
    RwUInt32 numTexCoordSets;
    RwInt32 flags;

    // triangles index their vertices with 16 bits
    if ((numVerts < 0) || (numVerts > 65535) || (numTriangles < 0))
    {
        if (numVerts > 65535)
        {
            RWERROR((E_RP_WORLD_TOOMANYVERTICES));
        }
        return NULL;
    }

    gsize = geometryTKList.sizeOfStruct;

    // The number of sets from the format's bits 16 to 23 (rpGEOMETRYTEXCOORDSETS), or from the flags of older streams
    numTexCoordSets = (format & 0xff0000)
                          ? ((format & 0xff0000) >> 16)
                          : ((format & rpGEOMETRYTEXTURED2) ? 2 : ((format & rpGEOMETRYTEXTURED) ? 1 : 0));

    flags = (format & ~(rpGEOMETRYTEXTURED | rpGEOMETRYTEXTURED2) & rpGEOMETRYFLAGSMASK) |
            ((numTexCoordSets == 1) ? rpGEOMETRYTEXTURED : ((numTexCoordSets > 1) ? rpGEOMETRYTEXTURED2 : 0));

    if (!(format & rpGEOMETRYNATIVE))
    {
        if (format & rpGEOMETRYPRELIT)
        {
            gsize += numVerts * sizeof(RwRGBA);
        }

        if (numTexCoordSets)
        {
            gsize += numVerts * numTexCoordSets * sizeof(RwTexCoords);
        }

        gsize += numTriangles * sizeof(RpTriangle);
    }

    geometry = (RpGeometry *)RwMalloc(gsize, rwID_GEOMETRY);
    if (!geometry)
    {
        return NULL;
    }

    if (!_rpMaterialListInitialize(&geometry->matList))
    {
        return NULL;
    }

    geometry->morphTarget = NULL;
    geometry->numMorphTargets = 0;

    rwObjectInitialize(geometry, rpGEOMETRY, 0);
    geometry->repEntry = NULL;
    geometry->lockedSinceLastInst = 0;
    geometry->refCount = 1;

    geometry->mesh = NULL;
    geometry->numTexCoordSets = numTexCoordSets;
    memset(geometry->texCoords, 0, sizeof(geometry->texCoords));
    geometry->preLitLum = NULL;
    geometry->triangles = NULL;
    geometry->numTriangles = numTriangles;
    geometry->vertexBuffer = 0;
    RpGeometrySetFlags(geometry, flags | (format & rpGEOMETRYNATIVEFLAGSMASK));
    geometry->numVertices = numVerts;

    if (!(format & rpGEOMETRYNATIVE))
    {
        goffset = (RwUInt8 *)geometry + geometryTKList.sizeOfStruct;

        if ((format & rpGEOMETRYPRELIT) && numVerts)
        {
            geometry->preLitLum = (RwRGBA *)goffset;
            goffset += numVerts * sizeof(RwRGBA);
        }

        if (numVerts && numTexCoordSets)
        {
            RwUInt32 i;

            for (i = 0; i < numTexCoordSets; i++)
            {
                geometry->texCoords[i] = (RwTexCoords *)goffset;
                goffset += numVerts * sizeof(RwTexCoords);
            }
        }

        if (numTriangles)
        {
            RwInt32 i;

            geometry->triangles = (RpTriangle *)goffset;

            for (i = 0; i < numTriangles; i++)
            {
                geometry->triangles[i].matIndex = -1;
            }
        }
    }

    if (RpGeometryAddMorphTarget(geometry) < 0)
    {
        _rpMaterialListDeinitialize(&geometry->matList);
        RwFree(geometry);
        return NULL;
    }

    _rwPluginRegistryInitObject(&geometryTKList, geometry);

    return geometry;
}

RpGeometry *_rpGeometryAddRef(RpGeometry *geometry)
{
    geometry->refCount++;

    return geometry;
}

RwBool RpGeometryDestroy(RpGeometry *geometry)
{
    RwBool result;

    geometry->refCount--;

    if (geometry->refCount <= 0)
    {
        result = GeometryAnnihilate(geometry);
    }
    else
    {
        result = TRUE;
    }

    return result;
}

RwInt32 RpGeometryRegisterPlugin(RwInt32 size, RwUInt32 pluginID, RwPluginObjectConstructor constructCB,
                                 RwPluginObjectDestructor destructCB, RwPluginObjectCopy copyCB)
{
    RwInt32 plug;

    plug = _rwPluginRegistryAddPlugin(&geometryTKList, size, pluginID, constructCB, destructCB, copyCB);

    return plug;
}

RwInt32 RpGeometryRegisterPluginStream(RwUInt32 pluginID, RwPluginDataChunkReadCallBack readCB,
                                       RwPluginDataChunkWriteCallBack writeCB,
                                       RwPluginDataChunkGetSizeCallBack getSizeCB)
{
    RwInt32 plug;

    plug = _rwPluginRegistryAddPluginStream(&geometryTKList, pluginID, readCB, writeCB, getSizeCB);

    return plug;
}

RwInt32 RpGeometrySetStreamAlwaysCallBack(RwUInt32 pluginID, RwPluginDataChunkAlwaysCallBack alwaysCB)
{
    RwInt32 plug;

    plug = _rwPluginRegistryAddPlgnStrmlwysCB(&geometryTKList, pluginID, alwaysCB);

    return plug;
}

RwInt32 RpGeometryGetPluginOffset(RwUInt32 pluginID)
{
    RwInt32 offset;

    offset = _rwPluginRegistryGetPluginOffset(&geometryTKList, pluginID);

    return offset;
}

RwBool RpGeometryValidatePlugins(const RpGeometry *geometry)
{
    RwBool valid = TRUE;

    return valid;
}

static RwInt32 GeometryStreamGetSizeActual(const RpGeometry *geometry)
{
    RwInt32 size;
    RwInt32 i;

    size = sizeof(_rpGeometry);

    if (!(RpGeometryGetFlags(geometry) & rpGEOMETRYNATIVE))
    {
        if (geometry->numVertices)
        {
            if (RpGeometryGetFlags(geometry) & rpGEOMETRYPRELIT)
            {
                size += geometry->numVertices * sizeof(RwRGBA);
            }

            size += sizeof(RwTexCoords) * geometry->numVertices * geometry->numTexCoordSets;
            size += geometry->numTriangles * sizeof(_rpTriangle);
        }

        for (i = 0; i < geometry->numMorphTargets; i++)
        {
            RpMorphTarget *morphTarget = &geometry->morphTarget[i];

            size += sizeof(_rpMorphTarget);

            if (morphTarget->verts)
            {
                size += geometry->numVertices * sizeof(RwV3d);
            }

            if (morphTarget->normals)
            {
                size += geometry->numVertices * sizeof(RwV3d);
            }
        }
    }
    else
    {
        size += sizeof(_rpMorphTarget);
    }

    return size;
}

RwUInt32 RpGeometryStreamGetSize(const RpGeometry *geometry)
{
    RwUInt32 size;

    size = GeometryStreamGetSizeActual(geometry) + rwCHUNKHEADERSIZE;
    size += _rpMaterialListStreamGetSize(&geometry->matList) + rwCHUNKHEADERSIZE;
    size += _rwPluginRegistryGetSize(&geometryTKList, geometry) + rwCHUNKHEADERSIZE;

    return size;
}

const RpGeometry *RpGeometryStreamWrite(const RpGeometry *geometry, RwStream *stream)
{
    _rpGeometry geom;
    RwInt32 i;
    RwInt32 flags;

    if (!RwStreamWriteChunkHeader(stream, rwID_GEOMETRY, RpGeometryStreamGetSize(geometry)))
    {
        return NULL;
    }

    if (!RwStreamWriteChunkHeader(stream, rwID_STRUCT, GeometryStreamGetSizeActual(geometry)))
    {
        return NULL;
    }

    flags = RpGeometryGetFlags(geometry);
    geom.format = flags | rpGEOMETRYTEXCOORDSETS(geometry->numTexCoordSets);
    geom.numTriangles = geometry->numTriangles;
    geom.numVertices = geometry->numVertices;
    geom.numMorphTargets = geometry->numMorphTargets;

    RwMemLittleEndian32(&geom, sizeof(geom));
    if (!RwStreamWrite(stream, &geom, sizeof(geom)))
    {
        return NULL;
    }

    if (!(RpGeometryGetFlags(geometry) & rpGEOMETRYNATIVE))
    {
        if (geometry->numVertices)
        {
            if (RpGeometryGetFlags(geometry) & rpGEOMETRYPRELIT)
            {
                if (!RwStreamWrite(stream, geometry->preLitLum, sizeof(RwRGBA) * geometry->numVertices))
                {
                    return NULL;
                }
            }

            if (geometry->numTexCoordSets > 0)
            {
                const RwUInt32 sizeTC = sizeof(RwTexCoords) * geometry->numVertices;

                for (i = 0; i < geometry->numTexCoordSets; i++)
                {
                    if (!RwStreamWriteReal(stream, (const RwReal *)geometry->texCoords[i], sizeTC))
                    {
                        return NULL;
                    }
                }
            }

            if (geometry->numTriangles)
            {
                _rpTriangle tri;
                RwInt32 numTris = geometry->numTriangles;
                RpTriangle *srceTri = geometry->triangles;

                // streamed as two 32-bit words, vertices 0 and 1, then vertex 2 and the material
                while (numTris--)
                {
                    tri.vertex01 = ((RwUInt32)srceTri->vertIndex[0] << 16) | (RwUInt32)srceTri->vertIndex[1];
                    tri.vertex2Mat = ((RwUInt32)srceTri->vertIndex[2] << 16) | (RwUInt16)srceTri->matIndex;
                    srceTri++;

                    RwMemLittleEndian32(&tri, sizeof(tri));
                    if (!RwStreamWrite(stream, &tri, sizeof(tri)))
                    {
                        return NULL;
                    }
                }
            }
        }
    }

    for (i = 0; i < geometry->numMorphTargets; i++)
    {
        _rpMorphTarget kf;

        kf.boundingSphere = geometry->morphTarget[i].boundingSphere;

        if (!(RpGeometryGetFlags(geometry) & rpGEOMETRYNATIVE))
        {
            kf.pointsPresent = geometry->morphTarget[i].verts ? TRUE : FALSE;
            kf.normalsPresent = geometry->morphTarget[i].normals ? TRUE : FALSE;
        }
        else
        {
            kf.pointsPresent = FALSE;
            kf.normalsPresent = FALSE;
        }

        RwMemRealToFloat32(&kf.boundingSphere, sizeof(kf.boundingSphere));
        RwMemLittleEndian32(&kf, sizeof(kf));
        if (!RwStreamWrite(stream, &kf, sizeof(kf)))
        {
            return NULL;
        }

        if (kf.pointsPresent)
        {
            if (!RwStreamWriteReal(stream, (const RwReal *)geometry->morphTarget[i].verts,
                                   sizeof(RwV3d) * geometry->numVertices))
            {
                return NULL;
            }
        }

        if (kf.normalsPresent)
        {
            if (!RwStreamWriteReal(stream, (const RwReal *)geometry->morphTarget[i].normals,
                                   sizeof(RwV3d) * geometry->numVertices))
            {
                return NULL;
            }
        }
    }

    if (!_rpMaterialListStreamWrite(&geometry->matList, stream))
    {
        return NULL;
    }

    if (!_rwPluginRegistryWriteDataChunks(&geometryTKList, stream, geometry))
    {
        return NULL;
    }

    return geometry;
}

RpGeometry *RpGeometryStreamRead(RwStream *stream)
{
    RpGeometry *geometry;
    _rpGeometry geom;
    RwSurfaceProperties surfProps;
    RwUInt32 version;

    if (!RwStreamFindChunk(stream, rwID_STRUCT, NULL, &version))
    {
        return NULL;
    }

    if ((version < rwLIBRARYBASEVERSION) || (version > rwLIBRARYCURRENTVERSION))
    {
        RWERROR((E_RW_BADVERSION));
        return NULL;
    }

    // Streams before 3.4.0.1 keep the surface properties in the geometry; they become its materials' defaults
    if (version < 0x34001)
    {
        if (RwStreamRead(stream, &geom, sizeof(geom)) != sizeof(geom))
        {
            return NULL;
        }

        if (RwStreamRead(stream, &surfProps, sizeof(surfProps)) != sizeof(surfProps))
        {
            return NULL;
        }

        RwMemNative32(&surfProps, sizeof(surfProps));
        RwMemRealToFloat32(&surfProps, sizeof(surfProps));
    }
    else
    {
        if (RwStreamRead(stream, &geom, sizeof(geom)) != sizeof(geom))
        {
            return NULL;
        }
    }

    RwMemNative32(&geom, sizeof(geom));

    geometry = RpGeometryCreate(geom.numVertices, geom.numTriangles, geom.format);
    if (!geometry)
    {
        return NULL;
    }

    if (geom.numMorphTargets > 1)
    {
        if (RpGeometryAddMorphTargets(geometry, geom.numMorphTargets - 1) < 0)
        {
            RpGeometryDestroy(geometry);
            return NULL;
        }
    }

    if (!(RpGeometryGetFlags(geometry) & rpGEOMETRYNATIVE))
    {
        if (geometry->numVertices)
        {
            if (geom.format & rpGEOMETRYPRELIT)
            {
                RwUInt32 sizeLum = sizeof(RwRGBA) * geometry->numVertices;

                if (RwStreamRead(stream, geometry->preLitLum, sizeLum) != sizeLum)
                {
                    RpGeometryDestroy(geometry);
                    return NULL;
                }

                RwMemNative32(geometry->preLitLum, sizeLum);
            }

            if (geometry->numTexCoordSets > 0)
            {
                RwInt32 i;
                const RwUInt32 sizeTC = sizeof(RwTexCoords) * geometry->numVertices;

                for (i = 0; i < geometry->numTexCoordSets; i++)
                {
                    if (!RwStreamReadReal(stream, (RwReal *)geometry->texCoords[i], sizeTC))
                    {
                        RpGeometryDestroy(geometry);
                        return NULL;
                    }
                }
            }

            if (geometry->numTriangles)
            {
                RpTriangle *destTri = geometry->triangles;
                RwInt32 numTris = geometry->numTriangles;
                RwUInt32 size = sizeof(_rpTriangle) * numTris;

                if (RwStreamRead(stream, destTri, size) != size)
                {
                    RpGeometryDestroy(geometry);
                    return NULL;
                }

                RwMemNative32(destTri, size);

                while (numTris--)
                {
                    RwUInt16 hi, lo;
                    _rpTriangle *srceTri = (_rpTriangle *)destTri;

                    hi = (RwUInt16)(srceTri->vertex01 >> 16);
                    lo = (RwUInt16)(srceTri->vertex01 & 0xffff);
                    destTri->vertIndex[0] = hi;
                    destTri->vertIndex[1] = lo;

                    hi = (RwUInt16)(srceTri->vertex2Mat >> 16);
                    lo = (RwUInt16)(srceTri->vertex2Mat & 0xffff);
                    destTri->vertIndex[2] = hi;
                    destTri->matIndex = lo;

                    destTri++;
                }
            }
        }
    }

    {
        RwInt32 i;

        for (i = 0; i < geometry->numMorphTargets; i++)
        {
            _rpMorphTarget kf;
            RpMorphTarget *morphTarget = &geometry->morphTarget[i];

            if (RwStreamRead(stream, &kf, sizeof(kf)) != sizeof(kf))
            {
                RpGeometryDestroy(geometry);
                return NULL;
            }

            RwMemNative32(&kf, sizeof(kf));
            RwMemFloat32ToReal(&kf.boundingSphere.center, sizeof(kf.boundingSphere.center));
            RwMemFloat32ToReal(&kf.boundingSphere.radius, sizeof(kf.boundingSphere.radius));

            RpMorphTargetSetBoundingSphere(morphTarget, &kf.boundingSphere);

            if (kf.pointsPresent && kf.normalsPresent)
            {
                if (!RwStreamReadReal(stream, (RwReal *)morphTarget->verts, sizeof(RwV3d) * geometry->numVertices * 2))
                {
                    RpGeometryDestroy(geometry);
                    return NULL;
                }
            }
            else
            {
                if (kf.pointsPresent)
                {
                    if (!RwStreamReadReal(stream, (RwReal *)morphTarget->verts, sizeof(RwV3d) * geometry->numVertices))
                    {
                        RpGeometryDestroy(geometry);
                        return NULL;
                    }
                }

                if (kf.normalsPresent)
                {
                    if (!RwStreamReadReal(stream, (RwReal *)morphTarget->normals,
                                          sizeof(RwV3d) * geometry->numVertices))
                    {
                        RpGeometryDestroy(geometry);
                        return NULL;
                    }
                }
            }
        }
    }

    if (!RwStreamFindChunk(stream, rwID_MATLIST, NULL, &version))
    {
        return NULL;
    }

    if ((version < rwLIBRARYBASEVERSION) || (version > rwLIBRARYCURRENTVERSION))
    {
        RpGeometryDestroy(geometry);
        RWERROR((E_RW_BADVERSION));
        return NULL;
    }

    if (version < 0x34001)
    {
        _rpMaterialSetDefaultSurfaceProperties(&surfProps);
    }

    if (!_rpMaterialListStreamRead(stream, &geometry->matList))
    {
        RpGeometryDestroy(geometry);
        return NULL;
    }

    if (version < 0x34001)
    {
        _rpMaterialSetDefaultSurfaceProperties(NULL);
    }

    if (!_rwPluginRegistryReadDataChunks(&geometryTKList, stream, geometry))
    {
        RpGeometryDestroy(geometry);
        return NULL;
    }

    if (!RpGeometryUnlock(geometry))
    {
        RpGeometryDestroy(geometry);
        return NULL;
    }

    return geometry;
}

RpGeometryChunkInfo *_rpGeometryChunkInfoRead(RwStream *stream, RpGeometryChunkInfo *geometryChunkInfo,
                                              RwInt32 *bytesRead)
{
    RwUInt32 size, version, readSize;

    if (!RwStreamFindChunk(stream, rwID_STRUCT, &size, &version))
    {
        return NULL;
    }

    readSize = sizeof(RpGeometryChunkInfo);
    memset(geometryChunkInfo, 0, readSize);
    if (RwStreamRead(stream, geometryChunkInfo, readSize) != readSize)
    {
        return NULL;
    }

    RwStreamSkip(stream, size - readSize);

    *bytesRead = size + rwCHUNKHEADERSIZE;

    RwMemNative32(geometryChunkInfo, sizeof(RpGeometryChunkInfo));

    return geometryChunkInfo;
}
