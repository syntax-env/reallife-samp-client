#include <stdlib.h>
#include "bamesh.h"
#include "bageomet.h"
#include "bamateri.h"
#include "bamatlst.h"
#include "baworld.h"
#include "../os/mbr/ostypes.h"
#include "../gl2toes2/emuinternal.h"
#include "../src/baraster.h"
#include "../src/batextur.h"
#include "../src/plcore/babinary.h"
#include "../src/plcore/baerr.h"
#include "../src/plcore/balibtyp.h"
#include "../src/plcore/bamemory.h"
#include "../src/plcore/bastream.h"

// RenderWare's (not in the DWARF)
#define rpWORLD 7
#define rpGEOMETRY 8

RwModuleInfo meshModule;

static RpMeshStatic MeshStatic;

static void MeshFreeListsDestroy()
{
    if (MeshStatic.BuildMeshFreeList)
    {
        RwFreeListDestroy(MeshStatic.BuildMeshFreeList);
        MeshStatic.BuildMeshFreeList = NULL;
    }
}

static RwBool MeshFreeListsCreate()
{
    MeshStatic.BuildMeshFreeList = RwFreeListCreate(sizeof(RpBuildMesh), 50, sizeof(RwUInt32));

    return MeshStatic.BuildMeshFreeList != NULL;
}

void _rpMeshHeaderDestroy(RpMeshHeader *meshHeader)
{
    if (meshHeader->indexBuffer)
    {
        emu_ArraysDelete(meshHeader->indexBuffer);
        meshHeader->indexBuffer = 0;
    }

    RwFree(meshHeader);
}

RpMeshHeader *_rpMeshHeaderCreate(RwUInt32 size)
{
    RpMeshHeader *meshHeader = (RpMeshHeader *)RwMalloc(size, 0);

    meshHeader->indexBuffer = 0;

    return meshHeader;
}

void *_rpMeshClose(void *instance, RwInt32 offset, RwInt32 size)
{
    meshModule.numInstances--;
    if (meshModule.numInstances == 0)
        MeshFreeListsDestroy();

    return instance;
}

void *_rpMeshOpen(void *instance, RwInt32 offset, RwInt32 size)
{
    meshModule.globalsOffset = offset;

    if (meshModule.numInstances == 0)
    {
        if (!MeshFreeListsCreate())
            return NULL;
    }

    RWMESHGLOBAL(nextSerialNum) = 1;
    meshModule.numInstances++;

    RWMESHGLOBAL(meshFlagsToPrimType)[0] = rwPRIMTYPETRILIST;
    RWMESHGLOBAL(meshFlagsToPrimType)[rpMESHHEADERTRISTRIP] = rwPRIMTYPETRISTRIP;
    RWMESHGLOBAL(meshFlagsToPrimType)[rpMESHHEADERTRIFAN] = rwPRIMTYPETRIFAN;
    RWMESHGLOBAL(meshFlagsToPrimType)[rpMESHHEADERLINELIST] = rwPRIMTYPELINELIST;
    RWMESHGLOBAL(meshFlagsToPrimType)[rpMESHHEADERPOLYLINE] = rwPRIMTYPEPOLYLINE;
    RWMESHGLOBAL(meshFlagsToPrimType)[rpMESHHEADERPOINTLIST] = rwPRIMTYPEPOINTLIST;

    RWMESHGLOBAL(primTypeToMeshFlags)[rwPRIMTYPELINELIST] = rpMESHHEADERLINELIST;
    RWMESHGLOBAL(primTypeToMeshFlags)[rwPRIMTYPEPOLYLINE] = rpMESHHEADERPOLYLINE;
    RWMESHGLOBAL(primTypeToMeshFlags)[rwPRIMTYPETRILIST] = 0;
    RWMESHGLOBAL(primTypeToMeshFlags)[rwPRIMTYPETRISTRIP] = rpMESHHEADERTRISTRIP;
    RWMESHGLOBAL(primTypeToMeshFlags)[rwPRIMTYPETRIFAN] = rpMESHHEADERTRIFAN;
    RWMESHGLOBAL(primTypeToMeshFlags)[rwPRIMTYPEPOINTLIST] = rpMESHHEADERPOINTLIST;

    return instance;
}

RpBuildMesh *_rpBuildMeshCreate(RwUInt32 bufferSize)
{
    RpBuildMesh *mesh;

    mesh = (RpBuildMesh *)RwFreeListAlloc(MeshStatic.BuildMeshFreeList, 0);
    if (mesh)
    {
        mesh->numTriangles = 0;

        if (bufferSize)
        {
            RwUInt32 size = sizeof(RpBuildMeshTriangle) * bufferSize;

            mesh->meshTriangles = (RpBuildMeshTriangle *)RwMalloc(size, 0);
            if (!mesh->meshTriangles)
            {
                RwFreeListFree(MeshStatic.BuildMeshFreeList, mesh);
                RWERROR((E_RW_NOMEM, size));
                return NULL;
            }

            mesh->triangleBufferSize = bufferSize;
        }
        else
        {
            mesh->meshTriangles = NULL;
            mesh->triangleBufferSize = 0;
        }

        return mesh;
    }

    RWERROR((E_RW_NOMEM, sizeof(RpBuildMesh)));
    return NULL;
}

RwBool _rpBuildMeshDestroy(RpBuildMesh *mesh)
{
    if (mesh->meshTriangles)
    {
        RwFree(mesh->meshTriangles);
        mesh->meshTriangles = NULL;
    }

    RwFreeListFree(MeshStatic.BuildMeshFreeList, mesh);

    return TRUE;
}

RwBool _rpMeshDestroy(RpMeshHeader *mesh)
{
    if (mesh->flags != 0 || mesh->numMeshes != 0 || mesh->serialNum != 0 || mesh->totalIndicesInMesh != 0 ||
        mesh->firstMeshOffset != 0)
        _rpMeshHeaderDestroy(mesh);

    return TRUE;
}

RpBuildMesh *_rpBuildMeshAddTriangle(RpBuildMesh *mesh, RpMaterial *material, RwInt32 vert1, RwInt32 vert2,
                                     RwInt32 vert3)
{
    if (mesh->numTriangles >= mesh->triangleBufferSize)
    {
        RpBuildMeshTriangle *newMeshTriangles;
        RwUInt32 size = sizeof(RpBuildMeshTriangle) * (mesh->numTriangles + 1);

        if (mesh->numTriangles)
            newMeshTriangles = (RpBuildMeshTriangle *)RwRealloc(mesh->meshTriangles, size, 0);
        else
            newMeshTriangles = (RpBuildMeshTriangle *)RwMalloc(size, 0);

        if (!newMeshTriangles)
        {
            RWERROR((E_RW_NOMEM, size));
            return NULL;
        }

        mesh->meshTriangles = newMeshTriangles;
        mesh->triangleBufferSize = mesh->numTriangles + 1;
    }

    mesh->meshTriangles[mesh->numTriangles].material = material;
    mesh->meshTriangles[mesh->numTriangles].vertIndex[0] = (RwUInt16)vert1;
    mesh->meshTriangles[mesh->numTriangles].vertIndex[1] = (RwUInt16)vert2;
    mesh->meshTriangles[mesh->numTriangles].vertIndex[2] = (RwUInt16)vert3;
    mesh->numTriangles++;

    return mesh;
}

RpMeshHeader *_rpMeshHeaderForAllMeshes(RpMeshHeader *meshHeader, RpMeshCallBack fpCallBack, void *pData)
{
    RwInt32 numMeshes;
    RpMesh *mesh;

    numMeshes = meshHeader->numMeshes;
    mesh = (RpMesh *)((RwUInt8 *)(meshHeader + 1) + meshHeader->firstMeshOffset);
    while (numMeshes--)
    {
        if (!fpCallBack(mesh, meshHeader, pData))
            break;
        mesh++;
    }

    return meshHeader;
}

RwStream *_rpMeshWrite(const RpMeshHeader *meshHeader, const void *object, RwStream *stream,
                       const RpMaterialList *matList)
{
    binMeshHeader bmh;
    RwUInt32 numMeshes;
    const RpMesh *mesh;

    bmh.flags = meshHeader->flags;
    bmh.numMeshes = meshHeader->numMeshes;
    bmh.totalIndicesInMesh = meshHeader->totalIndicesInMesh;
    if (!RwStreamWriteInt32(stream, (RwInt32 *)&bmh, sizeof(bmh)))
        return NULL;

    numMeshes = meshHeader->numMeshes;
    mesh = (const RpMesh *)(meshHeader + 1);
    while (numMeshes--)
    {
        binMesh bm;
        RwUInt32 numIndices;
        RxVertexIndex *meshIndices;

        bm.numIndices = mesh->numIndices;
        bm.matIndex = _rpMaterialListFindMaterialIndex(matList, mesh->material);
        if (bm.matIndex < 0)
            bm.matIndex = 0;
        if (!RwStreamWriteInt32(stream, (RwInt32 *)&bm, sizeof(bm)))
            return NULL;

        if (((const RwObject *)object)->type == rpGEOMETRY ||
            (((const RwObject *)object)->type == rpWORLD && !(((const RpWorld *)object)->flags & rpWORLDNATIVE)))
        {
            numIndices = mesh->numIndices;
            meshIndices = mesh->indices;

            if (((const RwObject *)object)->type == rpGEOMETRY &&
                (((const RpGeometry *)object)->flags & rpGEOMETRYNATIVE))
                RwStreamWrite(stream, meshIndices, numIndices * sizeof(RxVertexIndex));
            else
            {
                while (numIndices)
                {
                    RpIndexBuffer IndexBuffer;
                    RwUInt32 writeIndices = numIndices > rpINDEXBUFFERLENGTH ? rpINDEXBUFFERLENGTH : numIndices;
                    RwUInt32 i;

                    for (i = 0; i < writeIndices; i++)
                        IndexBuffer[i] = *meshIndices++;

                    if (!RwStreamWriteInt32(stream, (RwInt32 *)IndexBuffer, writeIndices * sizeof(RwUInt32)))
                        return NULL;

                    numIndices -= writeIndices;
                }
            }
        }

        mesh++;
    }

    return stream;
}

// The game's order for a native geometry's meshes (_rpMeshRead sorts them by it, lowest first): textures whose raster
// has no alpha (888) with opaque materials first, then untextured opaque, the 888 textures translucent, untextured
// translucent, and other textures (which may have alpha) last
int GetMeshPriority(const RpMesh *mesh)
{
    if (mesh->material)
    {
        if (mesh->material->texture)
        {
            if ((mesh->material->texture->raster->cFormat & (rwRASTERFORMATPIXELFORMATMASK >> 8)) ==
                (rwRASTERFORMAT888 >> 8))
                return mesh->material->color.alpha == 255 ? 1 : 3;
            else
                return mesh->material->color.alpha == 255 ? 5 : 6;
        }
        else
            return mesh->material->color.alpha == 255 ? 2 : 4;
    }

    return 0;
}

int MeshSorter(const void *a, const void *b)
{
    return GetMeshPriority((const RpMesh *)a) - GetMeshPriority((const RpMesh *)b);
}

RpMeshHeader *_rpMeshRead(RwStream *stream, const void *object, const RpMaterialList *matList)
{
    binMeshHeader bmh;
    RpMeshHeader *meshHeader;
    RwUInt32 size;
    bool isNative;

    if (!RwStreamReadInt32(stream, (RwInt32 *)&bmh, sizeof(bmh)))
        return NULL;

    // Pointer-sized on arm64 (40 per mesh where RpMesh is 32; 20 on armv7); the columns (the `*` at 73, numMeshes at
    // 79) fit an 18-character sizeof: which pointer type is unconfirmed
    size = sizeof(RpMeshHeader) + (sizeof(RpMesh) + sizeof(RwUInt32 *)) * bmh.numMeshes;
    if (((const RwObject *)object)->type == rpGEOMETRY && (((const RpGeometry *)object)->flags & rpGEOMETRYNATIVE))
        isNative = true;
    else
    {
        size += sizeof(RxVertexIndex) * bmh.totalIndicesInMesh;
        isNative = false;
    }

    meshHeader = _rpMeshHeaderCreate(size);
    if (meshHeader)
    {
        RpMesh *mesh;
        RxVertexIndex *meshIndices;
        RwUInt32 numMeshes;
        RwUInt32 curMeshOffset;
        RxVertexIndex *meshBufferStart;

        mesh = (RpMesh *)(meshHeader + 1);
        if (isNative)
            meshBufferStart = (RxVertexIndex *)malloc(sizeof(RxVertexIndex) * bmh.totalIndicesInMesh);
        else
            meshBufferStart = (RxVertexIndex *)(mesh + bmh.numMeshes);

        meshHeader->flags = bmh.flags;
        meshHeader->numMeshes = bmh.numMeshes;
        meshHeader->serialNum = RWMESHGLOBAL(nextSerialNum);
        meshHeader->totalIndicesInMesh = bmh.totalIndicesInMesh;
        meshHeader->firstMeshOffset = 0;
        RWMESHGLOBAL(nextSerialNum)++;

        numMeshes = meshHeader->numMeshes;
        meshIndices = meshBufferStart;
        curMeshOffset = 0;
        while (numMeshes--)
        {
            binMesh bm;

            if (!RwStreamReadInt32(stream, (RwInt32 *)&bm, sizeof(bm)))
                return NULL;

            mesh->numIndices = bm.numIndices;
            mesh->material = _rpMaterialListGetMaterial(matList, bm.matIndex);

            if (isNative)
            {
                mesh->indices = NULL;
                mesh->indexOffset = curMeshOffset;
                RwStreamRead(stream, meshIndices, mesh->numIndices * sizeof(RxVertexIndex));
                meshIndices += mesh->numIndices;
                curMeshOffset += mesh->numIndices;
            }
            else
            {
                mesh->indices = meshIndices;
                mesh->indexOffset = 0;

                if (((const RwObject *)object)->type == rpGEOMETRY ||
                    (((const RwObject *)object)->type == rpWORLD &&
                     !(((const RpWorld *)object)->flags & rpWORLDNATIVE)))
                {
                    RwUInt32 remainingIndices = mesh->numIndices;

                    while (remainingIndices)
                    {
                        RpIndexBuffer IndexBuffer;
                        RwInt32 *source;
                        RwUInt32 readIndices =
                            remainingIndices > rpINDEXBUFFERLENGTH ? rpINDEXBUFFERLENGTH : remainingIndices;

                        if (!RwStreamReadInt32(stream, (RwInt32 *)IndexBuffer, readIndices * sizeof(RwInt32)))
                            return NULL;

                        remainingIndices -= readIndices;

                        source = (RwInt32 *)IndexBuffer;
                        while (readIndices--)
                            *meshIndices++ = (RxVertexIndex)*source++;
                    }
                }
            }

            mesh++;
        }

        if (isNative)
        {
            qsort(meshHeader + 1, meshHeader->numMeshes, sizeof(RpMesh), MeshSorter);
            emu_ArraysReset();
            emu_ArraysIndices(meshBufferStart, GL_UNSIGNED_SHORT, bmh.totalIndicesInMesh);
            meshHeader->indexBuffer = emu_ArraysStore(0, 0);
            free(meshBufferStart);
        }
        else
            meshHeader->indexBuffer = 0;
    }

    return meshHeader;
}

RwInt32 _rpMeshSize(const RpMeshHeader *meshHeader, const void *object)
{
    bool isNative =
        ((const RwObject *)object)->type == rpGEOMETRY && (((const RpGeometry *)object)->flags & rpGEOMETRYNATIVE);

    if (((const RwObject *)object)->type == rpWORLD && (((const RpWorld *)object)->flags & rpWORLDNATIVE))
        return sizeof(binMeshHeader) + sizeof(binMesh) * meshHeader->numMeshes;

    if (isNative)
        return sizeof(binMeshHeader) + sizeof(binMesh) * meshHeader->numMeshes +
               sizeof(RxVertexIndex) * meshHeader->totalIndicesInMesh;

    return sizeof(binMeshHeader) + sizeof(binMesh) * meshHeader->numMeshes +
           sizeof(RwUInt32) * meshHeader->totalIndicesInMesh;
}

RwInt16 _rpMeshGetNextSerialNumber()
{
    RwInt16 serialNum;

    serialNum = RWMESHGLOBAL(nextSerialNum);
    RWMESHGLOBAL(nextSerialNum)++;

    return serialNum;
}
