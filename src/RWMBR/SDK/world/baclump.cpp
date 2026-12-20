#include <string.h>
#include "baclump.h"
#include "bageomet.h"
#include "balight.h"
#include "baworobj.h"
#include "../include/mbr/rpworld.rpe.h"
#include "../os/mbr/ostypes.h"
#include "../src/babincam.h"
#include "../src/babinfrm.h"
#include "../src/bacamera.h"
#include "../src/baframe.h"
#include "../src/batypehf.h"
#include "../src/pipe/p2/bapipe.h"
#include "../src/pipe/p2/p2core.h"
#include "../src/plcore/babinary.h"
#include "../src/plcore/baerr.h"
#include "../src/plcore/balibtyp.h"
#include "../src/plcore/bamatrix.h"
#include "../src/plcore/bamemory.h"
#include "../src/plcore/baresour.h"
#include "../src/plcore/bastream.h"
#include "../src/plcore/batkreg.h"
#include "../src/plcore/batype.h"
#include "../src/plcore/bavector.h"

#define RWCLUMPGLOBAL(var) (RWPLUGINOFFSET(rpClumpGlobals, RwEngineInstance, clumpModule.globalsOffset)->var)

// RenderWare's (macros, not in the DWARF)
#define rwObjectHasFrameInitialize(o, type, subtype, syncFunc) \
    (rwObjectInitialize(o, type, subtype), ((RwObjectHasFrame *)(o))->sync = (syncFunc))
#define rwObjectCopy(d, s) \
    do \
    { \
        ((RwObject *)(d))->type = ((const RwObject *)(s))->type; \
        ((RwObject *)(d))->subType = ((const RwObject *)(s))->subType; \
        ((RwObject *)(d))->flags = ((const RwObject *)(s))->flags; \
        ((RwObject *)(d))->privateFlags = ((const RwObject *)(s))->privateFlags; \
        ((RwObject *)(d))->parent = NULL; \
    } while (0)
// the clump extension of lights and cameras
#define RPCLUMPLIGHTEXTFROMLIGHT(light) ((RpClumpLightExt *)((RwUInt8 *)(light) + _rpClumpLightExtOffset))
#define RPLIGHTFROMCLUMPLIGHTEXT(ext) ((RpLight *)((RwUInt8 *)(ext) - _rpClumpLightExtOffset))
#define RPCLUMPCAMERAEXTFROMCAMERA(camera) ((RpClumpCameraExt *)((RwUInt8 *)(camera) + _rpClumpCameraExtOffset))
#define RPCAMERAFROMCLUMPCAMERAEXT(ext) ((RwCamera *)((RwUInt8 *)(ext) - _rpClumpCameraExtOffset))
#define RPCLUMPLIGHTEXTFROMCONSTLIGHT(light) \
    ((const RpClumpLightExt *)((const RwUInt8 *)(light) + _rpClumpLightExtOffset))
#define RPCLUMPCAMERAEXTFROMCONSTCAMERA(camera) \
    ((const RpClumpCameraExt *)((const RwUInt8 *)(camera) + _rpClumpCameraExtOffset))

// this file's own types (the original's DWARF declares them here, not in baclump.h)
typedef struct RpClumpCameraExt RpClumpCameraExt;

struct RpClumpCameraExt
{
    RpClump *clump;
    RwLLLink inClumpLink;
};

typedef struct RpClumpLightExt RpClumpLightExt;

struct RpClumpLightExt
{
    RpClump *clump;
    RwLLLink inClumpLink;
};

typedef struct rpGeometryList rpGeometryList;

struct rpGeometryList
{
    RpGeometry **geometries;
    RwInt32 numGeoms;
};

typedef struct RpClumpCloneStatus RpClumpCloneStatus;

struct RpClumpCloneStatus
{
    RpClump *oldClump;
    RpClump *newClump;
    RwBool success;
};

typedef struct RpClumpStreamWriteStatus RpClumpStreamWriteStatus;

struct RpClumpStreamWriteStatus
{
    RwStream *stream;
    rwFrameList fl;
    rpGeometryList gl;
    RwBool success;
};

typedef struct rpAtomicBinary _rpAtomicBinary;

struct rpAtomicBinary
{
    RwInt32 frameIndex;
    RwInt32 geomIndex;
    RwInt32 flags;
    RwInt32 unused;
};

static RwPluginRegistry atomicTKList = {sizeof(RpAtomic), sizeof(RpAtomic), 0, 0, NULL, NULL};

static RwPluginRegistry clumpTKList = {sizeof(RpClump), sizeof(RpClump), 0, 0, NULL, NULL};

static RwInt32 _rpClumpCameraExtOffset;

static RwInt32 _rpClumpLightExtOffset;

static RwModuleInfo clumpModule;

static void ClumpTidyDestroyClump(void *object, void *data)
{
    RpClumpDestroy((RpClump *)object);
}

static void ClumpTidyDestroyAtomic(void *object, void *data)
{
    RpAtomicDestroy((RpAtomic *)object);
}

static RwUInt32 lastSeenRightsPluginId;

static RwUInt32 lastSeenExtraData;

RwStream *_rpReadAtomicRights(RwStream *s, RwInt32 len, void *obj, RwInt32 off, RwInt32 size)
{
    if (!RwStreamReadInt32(s, (RwInt32 *)&lastSeenRightsPluginId, sizeof(RwInt32)))
    {
        return NULL;
    }

    if (len == sizeof(RwInt32) * 2)
    {
        if (!RwStreamReadInt32(s, (RwInt32 *)&lastSeenExtraData, sizeof(RwInt32)))
        {
            return NULL;
        }
    }

    return s;
}

RwStream *_rpWriteAtomicRights(RwStream *s, RwInt32 len, const void *obj, RwInt32 off, RwInt32 size)
{
    const RpAtomic *at = (const RpAtomic *)obj;

    if (!RwStreamWriteInt32(s, (RwInt32 *)&at->pipeline->pluginId, sizeof(RwInt32)))
    {
        return NULL;
    }

    if (!RwStreamWriteInt32(s, (RwInt32 *)&at->pipeline->pluginData, sizeof(RwInt32)))
    {
        return NULL;
    }

    return s;
}

RwInt32 _rpSizeAtomicRights(const void *obj, RwInt32 off, RwInt32 size)
{
    const RpAtomic *at = (const RpAtomic *)obj;

    if (at->pipeline && at->pipeline->pluginId)
    {
        return sizeof(RwInt32) * 2;
    }

    return 0;
}

static RpAtomic *CountAtomic(RpAtomic *atomic, void *pData)
{
    (*(RwInt32 *)pData)++;

    return atomic;
}

static RpLight *CountLight(RpLight *light, void *pData)
{
    (*(RwInt32 *)pData)++;

    return light;
}

static RwCamera *CountCamera(RwCamera *camera, void *pData)
{
    (*(RwInt32 *)pData)++;

    return camera;
}

static RwObjectHasFrame *AtomicSync(RwObjectHasFrame *object)
{
    RpAtomic *atomic = (RpAtomic *)object;
    RpInterpolator *interpolator = &atomic->interpolator;

    if (interpolator->flags & rpINTERPOLATORDIRTYSPHERE)
    {
        _rpAtomicResyncInterpolatedSphere(atomic);
    }

    rwObjectSetPrivateFlags(atomic, rwObjectGetPrivateFlags(atomic) | rpATOMICPRIVATEWORLDBOUNDDIRTY);

    return object;
}

RpAtomic *AtomicDefaultRenderCallBack(RpAtomic *atomic)
{
    RxPipeline *pipeline;

    pipeline = atomic->pipeline;
    if (!pipeline)
    {
        pipeline = RXPIPELINEGLOBAL(currentAtomicPipeline);
    }

    if (!RxPipelineExecute(pipeline, (void *)atomic, TRUE))
    {
        return NULL;
    }

    return atomic;
}

static RpAtomic *ClumpAtomicCloneAndAttach(RpAtomic *atomic, void *pData)
{
    RpClumpCloneStatus *cloneStatus = (RpClumpCloneStatus *)pData;
    RpAtomic *newAtomic;
    RwFrame *frame;

    newAtomic = RpAtomicClone(atomic);
    if (!newAtomic)
    {
        cloneStatus->success = FALSE;
        return NULL;
    }

    frame = RpAtomicGetFrame(atomic);
    if (!frame)
    {
        RpAtomicDestroy(newAtomic);
        RWERROR((E_RP_WORLD_ATOMICNOFRAME));
        return NULL;
    }

    RpAtomicSetFrame(newAtomic, frame->root);

    RpClumpAddAtomic(cloneStatus->newClump, newAtomic);

    return atomic;
}

static rpGeometryList *GeometryListDeinitialize(rpGeometryList *geomList)
{
    if (geomList->numGeoms)
    {
        RwInt32 i;

        for (i = 0; i < geomList->numGeoms; i++)
        {
            RpGeometryDestroy(geomList->geometries[i]);
        }

        RwFree(geomList->geometries);
    }

    return geomList;
}

static RwBool GeometryListFindGeometry(const rpGeometryList *geomList, const RpGeometry *geom, RwInt32 *npIndex)
{
    RwInt32 i;

    for (i = 0; i < geomList->numGeoms; i++)
    {
        if (geomList->geometries[i] == geom)
        {
            if (npIndex)
            {
                *npIndex = i;
            }

            return TRUE;
        }
    }

    return FALSE;
}

static RwUInt32 GeometryListStreamGetSize(const rpGeometryList *geomList)
{
    RwUInt32 size = rwCHUNKHEADERSIZE + sizeof(RwInt32);
    RwInt32 i;

    for (i = 0; i < geomList->numGeoms; i++)
    {
        RpGeometry *geom = geomList->geometries[i];

        size += RpGeometryStreamGetSize(geom) + rwCHUNKHEADERSIZE;
    }

    return size;
}

static rpGeometryList *GeometryListInitialize(rpGeometryList *geomList, RpClump *clump)
{
    RwInt32 numGeoms;
    RpGeometry **fppCur;
    RwLLLink *cur, *end;

    numGeoms = RpClumpGetNumAtomics(clump);
    if (numGeoms > 0)
    {
        geomList->geometries = (RpGeometry **)RwMalloc(sizeof(RpGeometry *) * numGeoms, 0);
        if (!geomList->geometries)
        {
            RWERROR((E_RW_NOMEM, sizeof(RpGeometry *) * numGeoms));
            return NULL;
        }
    }
    else
    {
        geomList->geometries = NULL;
    }

    geomList->numGeoms = 0;
    fppCur = geomList->geometries;

    cur = rwLinkListGetFirstLLLink(&clump->atomicList);
    end = rwLinkListGetTerminator(&clump->atomicList);
    while (cur != end)
    {
        RpAtomic *apAtom = rwLLLinkGetData(cur, RpAtomic, inClumpLink);
        RpGeometry *geom = RpAtomicGetGeometry(apAtom);

        if (!GeometryListFindGeometry(geomList, geom, NULL))
        {
            _rpGeometryAddRef(geom);
            *fppCur = geom;
            fppCur++;
            geomList->numGeoms++;
        }

        cur = rwLLLinkGetNext(cur);
    }

    return geomList;
}

static const rpGeometryList *GeometryListStreamWrite(const rpGeometryList *geomList, RwStream *stream)
{
    RwInt32 gl;
    RwInt32 i;

    if (!RwStreamWriteChunkHeader(stream, rwID_GEOMETRYLIST, GeometryListStreamGetSize(geomList)))
    {
        return NULL;
    }

    if (!RwStreamWriteChunkHeader(stream, rwID_STRUCT, sizeof(RwInt32)))
    {
        return NULL;
    }

    gl = geomList->numGeoms;
    RwMemLittleEndian32(&gl, sizeof(gl));
    if (!RwStreamWrite(stream, &gl, sizeof(gl)))
    {
        return NULL;
    }

    for (i = 0; i < geomList->numGeoms; i++)
    {
        RpGeometry *geom = geomList->geometries[i];

        if (!RpGeometryStreamWrite(geom, stream))
        {
            return NULL;
        }
    }

    return geomList;
}

static rpGeometryList *GeometryListStreamRead(RwStream *stream, rpGeometryList *geomList)
{
    RwInt32 gl;
    RwInt32 i;
    RwUInt32 size;
    RwUInt32 version;

    if (!RwStreamFindChunk(stream, rwID_STRUCT, &size, &version))
    {
        return NULL;
    }

    if ((version >= rwLIBRARYBASEVERSION) && (version <= rwLIBRARYCURRENTVERSION))
    {
        if (RwStreamRead(stream, &gl, sizeof(gl)) != sizeof(gl))
        {
            return NULL;
        }

        RwMemNative32(&gl, sizeof(gl));

        geomList->numGeoms = gl;

        if (gl > 0)
        {
            geomList->geometries = (RpGeometry **)RwMalloc(sizeof(RpGeometry *) * gl, 0);
            if (!geomList->geometries)
            {
                RWERROR((E_RW_NOMEM, sizeof(RpGeometry *) * gl));
                return NULL;
            }
        }
        else
        {
            geomList->geometries = NULL;
        }

        for (i = 0; i < gl; i++)
        {
            if (!RwStreamFindChunk(stream, rwID_GEOMETRY, NULL, &version))
            {
                return NULL;
            }

            if ((version >= rwLIBRARYBASEVERSION) && (version <= rwLIBRARYCURRENTVERSION))
            {
                if (!(geomList->geometries[i] = RpGeometryStreamRead(stream)))
                {
                    return NULL;
                }
            }
            else
            {
                return NULL;
            }
        }

        return geomList;
    }
    else
    {
        RWERROR((E_RW_BADVERSION));
        return NULL;
    }
}

static void *ClumpInitCameraExt(void *object, RwInt32 offsetInObject, RwInt32 sizeInObject)
{
    RpClumpCameraExt *cameraExt = RPCLUMPCAMERAEXTFROMCAMERA(object);

    cameraExt->clump = NULL;
    rwLLLinkInitialize(&cameraExt->inClumpLink);

    return object;
}

static void *ClumpDeInitCameraExt(void *object, RwInt32 offsetInObject, RwInt32 sizeInObject)
{
    return object;
}

static void *ClumpInitLightExt(void *object, RwInt32 offsetInObject, RwInt32 sizeInObject)
{
    RpClumpLightExt *lightExt = RPCLUMPLIGHTEXTFROMLIGHT(object);

    lightExt->clump = NULL;
    rwLLLinkInitialize(&lightExt->inClumpLink);

    return object;
}

static void *ClumpDeInitLightExt(void *object, RwInt32 offsetInObject, RwInt32 sizeInObject)
{
    return object;
}

static RpLight *DestroyClumpLight(RpLight *light, void *data)
{
    const RpClumpLightExt *lightExt = RPCLUMPLIGHTEXTFROMCONSTLIGHT(light);

    RpClumpRemoveLight(lightExt->clump, light);
    RpLightDestroy(light);

    return light;
}

static RwCamera *DestroyClumpCamera(RwCamera *camera, void *data)
{
    const RpClumpCameraExt *cameraExt = RPCLUMPCAMERAEXTFROMCONSTCAMERA(camera);

    RpClumpRemoveCamera(cameraExt->clump, camera);
    RwCameraDestroy(camera);

    return camera;
}

static RpLight *ClumpLightStreamWrite(RpLight *light, void *pData)
{
    RpClumpStreamWriteStatus *status = (RpClumpStreamWriteStatus *)pData;
    RwInt32 frameIndex;

    if (_rwFrameListFindFrame(&status->fl, RpLightGetFrame(light), &frameIndex) &&
        RwStreamWriteChunkHeader(status->stream, rwID_STRUCT, sizeof(RwInt32)) &&
        RwStreamWriteInt32(status->stream, &frameIndex, sizeof(RwInt32)) && RpLightStreamWrite(light, status->stream))
    {
        return light;
    }

    status->success = FALSE;
    return NULL;
}

static RwCamera *ClumpCameraStreamWrite(RwCamera *camera, void *pData)
{
    RpClumpStreamWriteStatus *status = (RpClumpStreamWriteStatus *)pData;
    RwInt32 frameIndex;

    if (_rwFrameListFindFrame(&status->fl, RwCameraGetFrame(camera), &frameIndex) &&
        RwStreamWriteChunkHeader(status->stream, rwID_STRUCT, sizeof(RwInt32)) &&
        RwStreamWriteInt32(status->stream, &frameIndex, sizeof(RwInt32)) && RwCameraStreamWrite(camera, status->stream))
    {
        return camera;
    }

    status->success = FALSE;
    return NULL;
}

static RpLight *ClumpLightAddSize(RpLight *light, void *pData)
{
    RwUInt32 *size = (RwUInt32 *)pData;

    *size += RpLightStreamGetSize(light) + rwCHUNKHEADERSIZE + sizeof(RwInt32) + rwCHUNKHEADERSIZE;

    return light;
}

static RwCamera *ClumpCameraAddSize(RwCamera *camera, void *pData)
{
    RwUInt32 *size = (RwUInt32 *)pData;

    *size += RwCameraStreamGetSize(camera) + rwCHUNKHEADERSIZE + sizeof(RwInt32) + rwCHUNKHEADERSIZE;

    return camera;
}

static RpClump *ClumpCallBack(RpClump *clump, void *data)
{
    return clump;
}

static RpAtomic *DestroyClumpAtomic(RpAtomic *atomic, void *pData)
{
    RpAtomicDestroy(atomic);

    return atomic;
}

static RwUInt32 ClumpAtomicStreamGetSize(RpAtomic *atomic)
{
    RwUInt32 size;

    size = sizeof(_rpAtomicBinary) + rwCHUNKHEADERSIZE;
    size += _rwPluginRegistryGetSize(&atomicTKList, atomic) + rwCHUNKHEADERSIZE;

    return size;
}

static RpAtomic *ClumpAtomicAddSize(RpAtomic *atomic, void *pData)
{
    RwUInt32 *size = (RwUInt32 *)pData;

    // ClumpAtomicStreamGetSize's sum spelled out (the original has no inlined call here; its line's columns put
    // _rwPluginRegistryGetSize first): the extensions, the struct, each with a chunk header, and the atomic's own
    (*size) += (_rwPluginRegistryGetSize(&atomicTKList, atomic) + rwCHUNKHEADERSIZE) +
               (sizeof(_rpAtomicBinary) + rwCHUNKHEADERSIZE) + rwCHUNKHEADERSIZE;

    return atomic;
}

static RpAtomic *ClumpAtomicStreamWrite(RpAtomic *atomic, void *pData)
{
    RpClumpStreamWriteStatus *status = (RpClumpStreamWriteStatus *)pData;
    _rpAtomicBinary a;

    if (!status->gl.numGeoms)
    {
        if (!RwStreamWriteChunkHeader(status->stream, rwID_ATOMIC, RpAtomicStreamGetSize(atomic)))
        {
            status->success = FALSE;
            return NULL;
        }
    }
    else
    {
        if (!RwStreamWriteChunkHeader(status->stream, rwID_ATOMIC, ClumpAtomicStreamGetSize(atomic)))
        {
            status->success = FALSE;
            return NULL;
        }
    }

    if (!RwStreamWriteChunkHeader(status->stream, rwID_STRUCT, sizeof(a)))
    {
        return NULL;
    }

    a.flags = RpAtomicGetFlags(atomic);
    a.unused = 0;

    if (status->fl.numFrames)
    {
        if (!_rwFrameListFindFrame(&status->fl, RpAtomicGetFrame(atomic), &a.frameIndex))
        {
            status->success = FALSE;
            return NULL;
        }
    }

    if (status->gl.numGeoms)
    {
        if (!GeometryListFindGeometry(&status->gl, RpAtomicGetGeometry(atomic), &a.geomIndex))
        {
            status->success = FALSE;
            return NULL;
        }
    }

    RwMemLittleEndian32(&a, sizeof(a));
    if (!RwStreamWrite(status->stream, &a, sizeof(a)))
    {
        status->success = FALSE;
        return NULL;
    }

    if (!status->gl.numGeoms)
    {
        if (!RpGeometryStreamWrite(atomic->geometry, status->stream))
        {
            status->success = FALSE;
            return NULL;
        }
    }

    if (!_rwPluginRegistryWriteDataChunks(&atomicTKList, status->stream, atomic))
    {
        status->success = FALSE;
        return NULL;
    }

    return atomic;
}

static RpAtomic *ClumpAtomicStreamRead(RwStream *stream, rwFrameList *fl, rpGeometryList *gl)
{
    RwBool status;
    RwUInt32 size;
    RwUInt32 version;

    if (!RwStreamFindChunk(stream, rwID_STRUCT, &size, &version))
    {
        RWERROR((E_RW_READ));
        return NULL;
    }

    if ((version >= rwLIBRARYBASEVERSION) && (version <= rwLIBRARYCURRENTVERSION))
    {
        RpAtomic *atom;
        _rpAtomicBinary a;
        RpGeometry *geom;

        memset(&a, 0, sizeof(a));
        if (size != RwStreamRead(stream, &a, size))
        {
            RWERROR((E_RW_READ));
            return NULL;
        }

        RwMemNative32(&a, sizeof(a));

        atom = RpAtomicCreate();
        if (!atom)
        {
            return NULL;
        }

        RpAtomicSetFlags(atom, a.flags);

        if (fl->numFrames)
        {
            RpAtomicSetFrame(atom, fl->frames[a.frameIndex]);
        }

        if (gl->numGeoms)
        {
            RpAtomicSetGeometry(atom, gl->geometries[a.geomIndex], 0);
        }
        else
        {
            status = RwStreamFindChunk(stream, rwID_GEOMETRY, NULL, &version);
            if (!status)
            {
                RpAtomicDestroy(atom);
                RWERROR((E_RW_READ));
                return NULL;
            }

            if ((version >= rwLIBRARYBASEVERSION) && (version <= rwLIBRARYCURRENTVERSION))
            {
                geom = RpGeometryStreamRead(stream);
                if (!geom)
                {
                    RpAtomicDestroy(atom);
                    RWERROR((E_RW_READ));
                    return NULL;
                }

                RpAtomicSetGeometry(atom, geom, 0);
                RpGeometryDestroy(geom);
            }
            else
            {
                RpAtomicDestroy(atom);
                RWERROR((E_RW_BADVERSION));
                return NULL;
            }
        }

        lastSeenRightsPluginId = 0;
        lastSeenExtraData = 0;

        if (!_rwPluginRegistryReadDataChunks(&atomicTKList, stream, atom))
        {
            RWERROR((E_RW_READ));
            return NULL;
        }

        if (lastSeenRightsPluginId)
        {
            _rwPluginRegistryInvokeRights(&atomicTKList, lastSeenRightsPluginId, atom, lastSeenExtraData);
        }

        return atom;
    }
    else
    {
        RWERROR((E_RW_BADVERSION));
        return NULL;
    }
}

void _rpAtomicResyncInterpolatedSphere(RpAtomic *atomic)
{
    RpGeometry *geom;

    geom = RpAtomicGetGeometry(atomic);
    if (geom)
    {
        RpInterpolator *interpolator = &atomic->interpolator;

        if ((interpolator->startMorphTarget == interpolator->endMorphTarget) ||
            (interpolator->startMorphTarget >= geom->numMorphTargets) ||
            (interpolator->endMorphTarget >= geom->numMorphTargets))
        {
            if ((interpolator->startMorphTarget >= geom->numMorphTargets) ||
                (interpolator->endMorphTarget >= geom->numMorphTargets))
            {
                atomic->boundingSphere = geom->morphTarget[0].boundingSphere;
            }
            else
            {
                atomic->boundingSphere = geom->morphTarget[interpolator->startMorphTarget].boundingSphere;
            }
        }
        else
        {
            RpMorphTarget *startMorphTarget;
            RpMorphTarget *endMorphTarget;
            RwReal scale;

            startMorphTarget = &geom->morphTarget[interpolator->startMorphTarget];
            endMorphTarget = &geom->morphTarget[interpolator->endMorphTarget];

            scale = interpolator->recipTime * interpolator->position;

            // RenderWare's bracketed lerp, laid out as the line table has it: the end radius at 1502:54, the
            // subtraction alone at 1503:22, then the start radius, the multiply and the add at 1504:56, :66 and :78
            // clang-format off
            atomic->boundingSphere.radius =
                 ( ( (endMorphTarget->boundingSphere.radius)
                     -
                     (startMorphTarget->boundingSphere.radius) ) * (scale) ) +
                startMorphTarget->boundingSphere.radius;
            // clang-format on

            RwV3dSub(&atomic->boundingSphere.center, &endMorphTarget->boundingSphere.center,
                     &startMorphTarget->boundingSphere.center);
            RwV3dScale(&atomic->boundingSphere.center, &atomic->boundingSphere.center, scale);
            RwV3dAdd(&atomic->boundingSphere.center, &atomic->boundingSphere.center,
                     &startMorphTarget->boundingSphere.center);
        }

        interpolator->flags &= ~rpINTERPOLATORDIRTYSPHERE;

        rwObjectSetPrivateFlags(atomic, rwObjectGetPrivateFlags(atomic) | rpATOMICPRIVATEWORLDBOUNDDIRTY);
    }
}

const RwSphere *RpAtomicGetWorldBoundingSphere(RpAtomic *atomic)
{
    RwMatrix *matrix;
    RwFrame *frame;

    frame = RpAtomicGetFrame(atomic);

    if (atomic->interpolator.flags & rpINTERPOLATORDIRTYSPHERE)
    {
        _rpAtomicResyncInterpolatedSphere(atomic);
    }

    if (RwFrameDirty(frame) || (rwObjectGetPrivateFlags(atomic) & rpATOMICPRIVATEWORLDBOUNDDIRTY))
    {
        RwReal atomicXScale2;
        RwReal atomicYScale2;
        RwReal atomicZScale2;
        RwReal atomicScale;
        RwReal atomicScale2;
        RwV3d *right, *up, *at;

        matrix = RwFrameGetLTM(frame);
        RwV3dTransformPoints(&atomic->worldBoundingSphere.center, &atomic->boundingSphere.center, 1, matrix);

        if (rwMatrixTestFlags(matrix, rwMATRIXTYPEORTHONORMAL) != rwMATRIXTYPEORTHONORMAL)
        {
            right = &matrix->right;
            up = &matrix->up;
            at = &matrix->at;

            atomicXScale2 = RwV3dDotProduct(right, right);
            atomicYScale2 = RwV3dDotProduct(up, up);
            atomicZScale2 = RwV3dDotProduct(at, at);

            atomicScale2 = (atomicYScale2 >= atomicZScale2) ? atomicYScale2 : atomicZScale2;
            atomicScale2 = (atomicXScale2 >= atomicScale2) ? atomicXScale2 : atomicScale2;
            atomicScale = _rwSqrt(atomicScale2);

            atomicScale = atomicScale * atomic->boundingSphere.radius;
        }
        else
        {
            // no scaling: the radius stays
            atomicScale = atomic->boundingSphere.radius;
        }

        atomic->worldBoundingSphere.radius = atomicScale;

        rwObjectSetPrivateFlags(atomic, rwObjectGetPrivateFlags(atomic) & ~rpATOMICPRIVATEWORLDBOUNDDIRTY);
    }

    return &atomic->worldBoundingSphere;
}

void *_rpClumpClose(void *instance, RwInt32 offset, RwInt32 size)
{
    RwFreeListForAllUsed(RWCLUMPGLOBAL(clumpFreeList), ClumpTidyDestroyClump, NULL);
    RwFreeListForAllUsed(RWCLUMPGLOBAL(atomicFreeList), ClumpTidyDestroyAtomic, NULL);

    RwFreeListDestroy(RWCLUMPGLOBAL(atomicFreeList));
    RwFreeListDestroy(RWCLUMPGLOBAL(clumpFreeList));

    RWCLUMPGLOBAL(atomicFreeList) = NULL;
    RWCLUMPGLOBAL(clumpFreeList) = NULL;

    clumpModule.numInstances--;

    return instance;
}

static RwInt32 _rpAtomicFreeListBlockSize = 128;
static RwInt32 _rpAtomicFreeListPreallocBlocks = 1;
static RwFreeList _rpAtomicFreeList;

void RpAtomicSetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc)
{
    _rpAtomicFreeListBlockSize = blockSize;
    _rpAtomicFreeListPreallocBlocks = numBlocksToPrealloc;
}

static RwInt32 _rpClumpFreeListBlockSize = 128;
static RwInt32 _rpClumpFreeListPreallocBlocks = 1;
static RwFreeList _rpClumpFreeList;

void RpClumpSetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc)
{
    _rpClumpFreeListBlockSize = blockSize;
    _rpClumpFreeListPreallocBlocks = numBlocksToPrealloc;
}

void *_rpClumpOpen(void *instance, RwInt32 offset, RwInt32 size)
{
    clumpModule.globalsOffset = offset;

    RWCLUMPGLOBAL(atomicFreeList) =
        RwFreeListCreateAndPreallocateSpace(atomicTKList.sizeOfStruct, _rpAtomicFreeListBlockSize, sizeof(RwUInt32),
                                            _rpAtomicFreeListPreallocBlocks, &_rpAtomicFreeList);
    if (!RWCLUMPGLOBAL(atomicFreeList))
    {
        return NULL;
    }

    RWCLUMPGLOBAL(clumpFreeList) =
        RwFreeListCreateAndPreallocateSpace(clumpTKList.sizeOfStruct, _rpClumpFreeListBlockSize, sizeof(RwUInt32),
                                            _rpClumpFreeListPreallocBlocks, &_rpClumpFreeList);
    if (!RWCLUMPGLOBAL(clumpFreeList))
    {
        RwFreeListDestroy(RWCLUMPGLOBAL(atomicFreeList));
        RWCLUMPGLOBAL(atomicFreeList) = NULL;
        return NULL;
    }

    clumpModule.numInstances++;

    return instance;
}

RwBool _rpClumpRegisterExtensions()
{
    _rpClumpCameraExtOffset =
        RwCameraRegisterPlugin(sizeof(RpClumpCameraExt), rwID_CLUMP, ClumpInitCameraExt, ClumpDeInitCameraExt, NULL);
    if (_rpClumpCameraExtOffset < 0)
    {
        return FALSE;
    }

    _rpClumpLightExtOffset =
        RpLightRegisterPlugin(sizeof(RpClumpLightExt), rwID_CLUMP, ClumpInitLightExt, ClumpDeInitLightExt, NULL);
    if (_rpClumpLightExtOffset < 0)
    {
        return FALSE;
    }

    return TRUE;
}

RwInt32 RpClumpGetNumAtomics(RpClump *clump)
{
    RwInt32 nNumAtomics = 0;

    RpClumpForAllAtomics(clump, CountAtomic, &nNumAtomics);

    return nNumAtomics;
}

RwInt32 RpClumpGetNumLights(RpClump *clump)
{
    RwInt32 nNumLights = 0;

    RpClumpForAllLights(clump, CountLight, &nNumLights);

    return nNumLights;
}

RwInt32 RpClumpGetNumCameras(RpClump *clump)
{
    RwInt32 nNumCameras = 0;

    RpClumpForAllCameras(clump, CountCamera, &nNumCameras);

    return nNumCameras;
}

RpClump *RpClumpCreateSpace(const RwV3d *position, RwReal radius)
{
    RpClump *clump;
    RpGeometry *geometry;
    RwFrame *frame;
    RpAtomic *atomic;
    RwV3d *pos;

    geometry = RpGeometryCreateSpace(radius);
    if (!geometry)
    {
        return NULL;
    }

    frame = RwFrameCreate();
    if (!frame)
    {
        RpGeometryDestroy(geometry);
        return NULL;
    }

    pos = &RwFrameGetMatrix(frame)->pos;
    *pos = *position;

    atomic = RpAtomicCreate();
    if (!atomic)
    {
        RwFrameDestroy(frame);
        RpGeometryDestroy(geometry);
        return NULL;
    }

    clump = RpClumpCreate();
    if (!clump)
    {
        RpAtomicDestroy(atomic);
        RwFrameDestroy(frame);
        RpGeometryDestroy(geometry);
        return NULL;
    }

    RpAtomicSetFrame(atomic, frame);
    RpAtomicSetGeometry(atomic, geometry, 0);
    RpGeometryDestroy(geometry);

    RpClumpAddAtomic(clump, atomic);
    RpClumpSetFrame(clump, frame);

    return clump;
}

RpClump *RpClumpRender(RpClump *clump)
{
    RpClump *result = clump;
    RwLLLink *cur, *end;

    cur = rwLinkListGetFirstLLLink(&clump->atomicList);
    end = rwLinkListGetTerminator(&clump->atomicList);
    while (cur != end)
    {
        RpAtomic *apAtom = rwLLLinkGetData(cur, RpAtomic, inClumpLink);

        if (rwObjectTestFlags(apAtom, rpATOMICRENDER))
        {
            RwFrameGetLTM(RpAtomicGetFrame(apAtom));

            if (!RpAtomicRender(apAtom))
            {
                result = NULL;
            }
        }

        cur = rwLLLinkGetNext(cur);
    }

    return result;
}

RpClump *RpClumpForAllAtomics(RpClump *clump, RpAtomicCallBack callback, void *pData)
{
    RwLLLink *end, *cur, *next;

    cur = rwLinkListGetFirstLLLink(&clump->atomicList);
    end = rwLinkListGetTerminator(&clump->atomicList);
    while (cur != end)
    {
        RpAtomic *atomic = rwLLLinkGetData(cur, RpAtomic, inClumpLink);

        next = rwLLLinkGetNext(cur);

        if (!callback(atomic, pData))
        {
            break;
        }

        cur = next;
    }

    return clump;
}

RpClump *RpClumpForAllCameras(RpClump *clump, RwCameraCallBack callback, void *pData)
{
    RwLLLink *end, *cur, *next;

    cur = rwLinkListGetFirstLLLink(&clump->cameraList);
    end = rwLinkListGetTerminator(&clump->cameraList);
    while (cur != end)
    {
        RwCamera *camera = RPCAMERAFROMCLUMPCAMERAEXT(rwLLLinkGetData(cur, RpClumpCameraExt, inClumpLink));

        next = rwLLLinkGetNext(cur);

        if (!callback(camera, pData))
        {
            break;
        }

        cur = next;
    }

    return clump;
}

RpClump *RpClumpForAllLights(RpClump *clump, RpLightCallBack callback, void *pData)
{
    RwLLLink *end, *cur, *next;

    cur = rwLinkListGetFirstLLLink(&clump->lightList);
    end = rwLinkListGetTerminator(&clump->lightList);
    while (cur != end)
    {
        RpLight *light = RPLIGHTFROMCLUMPLIGHTEXT(rwLLLinkGetData(cur, RpClumpLightExt, inClumpLink));

        next = rwLLLinkGetNext(cur);

        if (!callback(light, pData))
        {
            break;
        }

        cur = next;
    }

    return clump;
}

RpAtomic *RpAtomicCreate()
{
    RpAtomic *atomic;

    atomic = (RpAtomic *)RwFreeListAlloc(RWCLUMPGLOBAL(atomicFreeList), rwID_ATOMIC);
    if (!atomic)
    {
        return NULL;
    }

    rwObjectHasFrameInitialize(atomic, rpATOMIC, 0, AtomicSync);
    atomic->repEntry = NULL;

    rwObjectSetFlags(atomic, rpATOMICCOLLISIONTEST | rpATOMICRENDER);
    rwObjectSetPrivateFlags(atomic, rpATOMICPRIVATEWORLDBOUNDDIRTY);

    RpAtomicSetFrame(atomic, NULL);

    atomic->geometry = NULL;

    atomic->boundingSphere.center.x = 0.0f;
    atomic->boundingSphere.center.y = 0.0f;
    atomic->boundingSphere.center.z = 0.0f;
    atomic->boundingSphere.radius = 0.0f;
    atomic->worldBoundingSphere.center.x = 0.0f;
    atomic->worldBoundingSphere.center.y = 0.0f;
    atomic->worldBoundingSphere.center.z = 0.0f;
    atomic->worldBoundingSphere.radius = 0.0f;

    atomic->renderCallBack = AtomicDefaultRenderCallBack;

    atomic->interpolator.time = 1.0f;
    atomic->interpolator.recipTime = 1.0f;
    atomic->interpolator.position = 0.0f;
    atomic->interpolator.flags = rpINTERPOLATORDIRTYINSTANCE | rpINTERPOLATORDIRTYSPHERE;
    atomic->interpolator.startMorphTarget = 0;
    atomic->interpolator.endMorphTarget = 0;

    rwLLLinkInitialize(&atomic->inClumpLink);
    atomic->clump = NULL;

    atomic->pipeline = NULL;

    rwLinkListInitialize(&atomic->llWorldSectorsInAtomic);

    _rwPluginRegistryInitObject(&atomicTKList, atomic);

    return atomic;
}

RpAtomic *RpAtomicSetGeometry(RpAtomic *atomic, RpGeometry *geometry, RwUInt32 flags)
{
    if (geometry != atomic->geometry)
    {
        if (geometry)
        {
            _rpGeometryAddRef(geometry);
        }

        if (atomic->geometry)
        {
            RpGeometryDestroy(atomic->geometry);
        }

        atomic->geometry = geometry;

        if (!(flags & rpATOMICSAMEBOUNDINGSPHERE))
        {
            if (geometry)
            {
                atomic->boundingSphere = geometry->morphTarget[0].boundingSphere;
            }

            {
                RwFrame *frame = RpAtomicGetFrame(atomic);

                if (frame && RpAtomicGetWorld(atomic))
                {
                    RwFrameUpdateObjects(frame);
                }
            }
        }
    }

    return atomic;
}

RwBool RpAtomicDestroy(RpAtomic *atomic)
{
    _rwPluginRegistryDeInitObject(&atomicTKList, atomic);

    if (atomic->repEntry)
    {
        RwResourcesFreeResEntry(atomic->repEntry);
    }

    RpAtomicSetGeometry(atomic, NULL, 0);

    _rwObjectHasFrameReleaseFrame(atomic);

    RwFreeListFree(RWCLUMPGLOBAL(atomicFreeList), atomic);

    return TRUE;
}

RpClump *RpLightGetClump(const RpLight *light)
{
    const RpClumpLightExt *lightExt = RPCLUMPLIGHTEXTFROMCONSTLIGHT(light);

    return lightExt->clump;
}

RpClump *RwCameraGetClump(const RwCamera *camera)
{
    const RpClumpCameraExt *cameraExt = RPCLUMPCAMERAEXTFROMCONSTCAMERA(camera);

    return cameraExt->clump;
}

RpAtomic *RpAtomicClone(RpAtomic *atomic)
{
    RpAtomic *newAtomic;

    newAtomic = RpAtomicCreate();
    if (!newAtomic)
    {
        return NULL;
    }

    rwObjectCopy(newAtomic, atomic);
    RpAtomicSetFlags(newAtomic, RpAtomicGetFlags(atomic));

    RpAtomicSetFrame(newAtomic, NULL);

    RpAtomicSetGeometry(newAtomic, atomic->geometry, 0);

    newAtomic->boundingSphere = atomic->boundingSphere;
    newAtomic->renderCallBack = atomic->renderCallBack;
    newAtomic->pipeline = atomic->pipeline;
    newAtomic->interpolator = atomic->interpolator;

    _rwPluginRegistryCopyObject(&atomicTKList, newAtomic, atomic);

    return newAtomic;
}

RpClump *RpClumpClone(RpClump *clump)
{
    RpClumpCloneStatus clumpCloneStatus;
    RwFrame *clone;

    clumpCloneStatus.newClump = RpClumpCreate();
    if (!clumpCloneStatus.newClump)
    {
        return NULL;
    }

    clone = _rwFrameCloneAndLinkClones(RpClumpGetFrame(clump));
    RpClumpSetFrame(clumpCloneStatus.newClump, clone);
    if (!clone)
    {
        RpClumpDestroy(clumpCloneStatus.newClump);
        return NULL;
    }

    clumpCloneStatus.oldClump = clump;
    clumpCloneStatus.success = TRUE;
    RpClumpForAllAtomics(clump, ClumpAtomicCloneAndAttach, &clumpCloneStatus);

    _rwFramePurgeClone(RpClumpGetFrame(clump));

    if (!clumpCloneStatus.success)
    {
        RpClumpDestroy(clumpCloneStatus.newClump);
        return NULL;
    }

    clumpCloneStatus.newClump->callback = clump->callback;

    _rwPluginRegistryCopyObject(&clumpTKList, clumpCloneStatus.newClump, clump);

    return clumpCloneStatus.newClump;
}

RpClump *RpClumpSetCallBack(RpClump *clump, RpClumpCallBack callback)
{
    if (callback)
    {
        clump->callback = callback;
    }
    else
    {
        clump->callback = ClumpCallBack;
    }

    return clump;
}

RpClumpCallBack RpClumpGetCallBack(const RpClump *clump)
{
    if (clump->callback == ClumpCallBack)
    {
        return NULL;
    }

    return clump->callback;
}

RpClump *RpClumpCreate()
{
    RpClump *clump;

    clump = (RpClump *)RwFreeListAlloc(RWCLUMPGLOBAL(clumpFreeList), rwID_CLUMP);
    if (clump)
    {
        rwObjectInitialize(clump, rpCLUMP, 0);

        rwLinkListInitialize(&clump->atomicList);
        rwLinkListInitialize(&clump->lightList);
        rwLinkListInitialize(&clump->cameraList);

        rwLLLinkInitialize(&clump->inWorldLink);

        clump->callback = ClumpCallBack;

        _rwPluginRegistryInitObject(&clumpTKList, clump);
    }

    return clump;
}

RwBool RpClumpDestroy(RpClump *clump)
{
    RwFrame *frame;

    _rwPluginRegistryDeInitObject(&clumpTKList, clump);

    RpClumpForAllAtomics(clump, DestroyClumpAtomic, NULL);
    RpClumpForAllLights(clump, DestroyClumpLight, NULL);
    RpClumpForAllCameras(clump, DestroyClumpCamera, NULL);

    frame = RpClumpGetFrame(clump);
    if (frame)
    {
        RwFrameDestroyHierarchy(frame);
    }

    RwFreeListFree(RWCLUMPGLOBAL(clumpFreeList), clump);

    return TRUE;
}

RpClump *RpClumpAddAtomic(RpClump *clump, RpAtomic *atomic)
{
    rwLinkListAddLLLink(&clump->atomicList, &atomic->inClumpLink);
    atomic->clump = clump;

    return clump;
}

RpClump *RpClumpRemoveAtomic(RpClump *clump, RpAtomic *atomic)
{
    rwLinkListRemoveLLLink(&atomic->inClumpLink);
    atomic->clump = NULL;

    return clump;
}

RpClump *RpClumpAddLight(RpClump *clump, RpLight *light)
{
    RpClumpLightExt *lightExt = RPCLUMPLIGHTEXTFROMLIGHT(light);

    rwLinkListAddLLLink(&clump->lightList, &lightExt->inClumpLink);
    lightExt->clump = clump;

    return clump;
}

RpClump *RpClumpRemoveLight(RpClump *clump, RpLight *light)
{
    RpClumpLightExt *lightExt = RPCLUMPLIGHTEXTFROMLIGHT(light);

    rwLinkListRemoveLLLink(&lightExt->inClumpLink);
    lightExt->clump = NULL;
    rwLLLinkInitialize(&lightExt->inClumpLink);

    return clump;
}

RpClump *RpClumpAddCamera(RpClump *clump, RwCamera *camera)
{
    RpClumpCameraExt *cameraExt = RPCLUMPCAMERAEXTFROMCAMERA(camera);

    rwLinkListAddLLLink(&clump->cameraList, &cameraExt->inClumpLink);
    cameraExt->clump = clump;

    return clump;
}

RpClump *RpClumpRemoveCamera(RpClump *clump, RwCamera *camera)
{
    RpClumpCameraExt *cameraExt = RPCLUMPCAMERAEXTFROMCAMERA(camera);

    rwLinkListRemoveLLLink(&cameraExt->inClumpLink);
    cameraExt->clump = NULL;
    rwLLLinkInitialize(&cameraExt->inClumpLink);

    return clump;
}

RwUInt32 RpAtomicStreamGetSize(RpAtomic *atomic)
{
    RwUInt32 size;

    size = sizeof(_rpAtomicBinary) + rwCHUNKHEADERSIZE;
    size += RpGeometryStreamGetSize(atomic->geometry) + rwCHUNKHEADERSIZE;
    size += _rwPluginRegistryGetSize(&atomicTKList, atomic) + rwCHUNKHEADERSIZE;

    return size;
}

RwUInt32 RpClumpStreamGetSize(RpClump *clump)
{
    RwUInt32 size;
    rwFrameList fl;
    rpGeometryList gl;

    size = sizeof(_rpClump) + rwCHUNKHEADERSIZE;

    if (!_rwFrameListInitialize(&fl, RpClumpGetFrame(clump)))
    {
        return 0;
    }

    size += _rwFrameListStreamGetSize(&fl) + rwCHUNKHEADERSIZE;
    _rwFrameListDeinitialize(&fl);

    gl.numGeoms = 0;
    if (!GeometryListInitialize(&gl, clump))
    {
        return 0;
    }

    size += GeometryListStreamGetSize(&gl) + rwCHUNKHEADERSIZE;
    GeometryListDeinitialize(&gl);

    RpClumpForAllAtomics(clump, ClumpAtomicAddSize, &size);
    RpClumpForAllLights(clump, ClumpLightAddSize, &size);
    RpClumpForAllCameras(clump, ClumpCameraAddSize, &size);

    size += _rwPluginRegistryGetSize(&clumpTKList, clump) + rwCHUNKHEADERSIZE;

    return size;
}

RpAtomic *RpAtomicStreamWrite(RpAtomic *atomic, RwStream *stream)
{
    RpClumpStreamWriteStatus streamStatus;

    streamStatus.success = TRUE;
    streamStatus.stream = stream;
    streamStatus.fl.numFrames = 0;
    streamStatus.gl.numGeoms = 0;

    return ClumpAtomicStreamWrite(atomic, &streamStatus);
}

RpClump *RpClumpStreamWrite(RpClump *clump, RwStream *stream)
{
    _rpClump cl;
    RpClumpStreamWriteStatus streamStatus;

    if (!RwStreamWriteChunkHeader(stream, rwID_CLUMP, RpClumpStreamGetSize(clump)))
    {
        return NULL;
    }

    if (!RwStreamWriteChunkHeader(stream, rwID_STRUCT, sizeof(cl)))
    {
        return NULL;
    }

    cl.numAtomics = RpClumpGetNumAtomics(clump);
    cl.numLights = RpClumpGetNumLights(clump);
    cl.numCameras = RpClumpGetNumCameras(clump);
    RwMemLittleEndian32(&cl, sizeof(cl));
    if (!RwStreamWrite(stream, &cl, sizeof(cl)))
    {
        return NULL;
    }

    if (!_rwFrameListInitialize(&streamStatus.fl, RpClumpGetFrame(clump)))
    {
        return NULL;
    }

    if (!_rwFrameListStreamWrite(&streamStatus.fl, stream))
    {
        _rwFrameListDeinitialize(&streamStatus.fl);
        return NULL;
    }

    streamStatus.gl.numGeoms = 0;
    if (!GeometryListInitialize(&streamStatus.gl, clump))
    {
        return NULL;
    }

    if (!GeometryListStreamWrite(&streamStatus.gl, stream))
    {
        GeometryListDeinitialize(&streamStatus.gl);
        return NULL;
    }

    streamStatus.success = TRUE;
    streamStatus.stream = stream;

    RpClumpForAllAtomics(clump, ClumpAtomicStreamWrite, &streamStatus);

    if (cl.numLights > 0 && streamStatus.success)
    {
        RpClumpForAllLights(clump, ClumpLightStreamWrite, &streamStatus);
    }

    if (cl.numCameras > 0 && streamStatus.success)
    {
        RpClumpForAllCameras(clump, ClumpCameraStreamWrite, &streamStatus);
    }

    GeometryListDeinitialize(&streamStatus.gl);
    _rwFrameListDeinitialize(&streamStatus.fl);

    if (!streamStatus.success)
    {
        return NULL;
    }

    if (!_rwPluginRegistryWriteDataChunks(&clumpTKList, stream, clump))
    {
        return NULL;
    }

    return clump;
}

RpAtomic *RpAtomicStreamRead(RwStream *stream)
{
    rwFrameList fl;
    rpGeometryList gl;

    fl.numFrames = 0;
    gl.numGeoms = 0;

    return ClumpAtomicStreamRead(stream, &fl, &gl);
}

RpClump *RpClumpStreamRead(RwStream *stream)
{
    RwBool status;
    RwUInt32 size;
    RwUInt32 version;

    status = RwStreamFindChunk(stream, rwID_STRUCT, &size, &version);
    if (!status)
    {
        RWERROR((E_RW_READ));
        return NULL;
    }

    if ((version >= rwLIBRARYBASEVERSION) && (version <= rwLIBRARYCURRENTVERSION))
    {
        RpClump *clump;
        RpAtomic *atom;
        _rpClump cl;
        rwFrameList fl;
        rpGeometryList gl;
        RwInt32 i;
        RwUInt32 chunkversion;

        if (RwStreamRead(stream, &cl, sizeof(cl)) != sizeof(cl))
        {
            RWERROR((E_RW_READ));
            return NULL;
        }

        RwMemNative32(&cl, sizeof(cl));

        clump = RpClumpCreate();
        if (!clump)
        {
            return NULL;
        }

        status = RwStreamFindChunk(stream, rwID_FRAMELIST, NULL, &chunkversion);
        if (!status)
        {
            RpClumpDestroy(clump);
            RWERROR((E_RW_READ));
            return NULL;
        }

        status = (NULL != _rwFrameListStreamRead(stream, &fl));
        if (!status)
        {
            RpClumpDestroy(clump);
            RWERROR((E_RW_READ));
            return NULL;
        }

        status = RwStreamFindChunk(stream, rwID_GEOMETRYLIST, NULL, &chunkversion);
        if (!status)
        {
            RWERROR((E_RW_READ));
            return NULL;
        }

        status = (NULL != GeometryListStreamRead(stream, &gl));
        if (!status)
        {
            _rwFrameListDeinitialize(&fl);
            RpClumpDestroy(clump);
            RWERROR((E_RW_READ));
            return NULL;
        }

        RpClumpSetFrame(clump, fl.frames[0]);

        for (i = 0; i < cl.numAtomics; i++)
        {
            status = RwStreamFindChunk(stream, rwID_ATOMIC, NULL, &version);
            if (status)
            {
                atom = ClumpAtomicStreamRead(stream, &fl, &gl);
                status = (atom != NULL);
            }

            if (!status)
            {
                GeometryListDeinitialize(&gl);
                _rwFrameListDeinitialize(&fl);
                RpClumpDestroy(clump);
                RWERROR((E_RW_READ));
                return NULL;
            }

            RpClumpAddAtomic(clump, atom);
        }

        for (i = 0; i < cl.numLights; i++)
        {
            RpLight *light;
            RwInt32 frameIndex;

            status = (RwStreamFindChunk(stream, rwID_STRUCT, NULL, NULL) &&
                      RwStreamReadInt32(stream, &frameIndex, sizeof(RwInt32)));

            if (status)
            {
                status = RwStreamFindChunk(stream, rwID_LIGHT, NULL, NULL);
            }

            if (status)
            {
                light = RpLightStreamRead(stream);
                status = (light != NULL);
            }

            if (!status)
            {
                GeometryListDeinitialize(&gl);
                _rwFrameListDeinitialize(&fl);
                RpClumpDestroy(clump);
                RWERROR((E_RW_READ));
                return NULL;
            }

            RpLightSetFrame(light, fl.frames[frameIndex]);
            RpClumpAddLight(clump, light);
        }

        for (i = 0; i < cl.numCameras; i++)
        {
            RwCamera *camera;
            RwInt32 frameIndex;

            status = (RwStreamFindChunk(stream, rwID_STRUCT, NULL, NULL) &&
                      RwStreamReadInt32(stream, &frameIndex, sizeof(RwInt32)));

            if (status)
            {
                status = RwStreamFindChunk(stream, rwID_CAMERA, NULL, NULL);
            }

            if (status)
            {
                camera = RwCameraStreamRead(stream);
                status = (camera != NULL);
            }

            if (!status)
            {
                GeometryListDeinitialize(&gl);
                _rwFrameListDeinitialize(&fl);
                RpClumpDestroy(clump);
                RWERROR((E_RW_READ));
                return NULL;
            }

            RwCameraSetFrame(camera, fl.frames[frameIndex]);
            RpClumpAddCamera(clump, camera);
        }

        GeometryListDeinitialize(&gl);
        _rwFrameListDeinitialize(&fl);

        status = (_rwPluginRegistryReadDataChunks(&clumpTKList, stream, clump) != NULL);
        if (!status)
        {
            RpClumpDestroy(clump);
            RWERROR((E_RW_READ));
            return NULL;
        }

        return clump;
    }
    else
    {
        RWERROR((E_RW_BADVERSION));
        return NULL;
    }
}

RpClumpChunkInfo *_rpClumpChunkInfoRead(RwStream *stream, RpClumpChunkInfo *clumpChunkInfo, RwInt32 *bytesRead)
{
    RwUInt32 size, version, readSize;

    if (!RwStreamFindChunk(stream, rwID_STRUCT, &size, &version))
    {
        return NULL;
    }

    // clumps up to 3.3 store only the atomic count
    if (version <= 0x33000)
    {
        readSize = sizeof(RwInt32);
        clumpChunkInfo->numLights = 0;
        clumpChunkInfo->numCameras = 0;
    }
    else
    {
        readSize = sizeof(RpClumpChunkInfo);
    }

    if (RwStreamRead(stream, clumpChunkInfo, readSize) != readSize)
    {
        return NULL;
    }

    RwMemNative32(clumpChunkInfo, readSize);

    *bytesRead = size + rwCHUNKHEADERSIZE;

    return clumpChunkInfo;
}

RwInt32 RpAtomicRegisterPlugin(RwInt32 size, RwUInt32 pluginID, RwPluginObjectConstructor constructCB,
                               RwPluginObjectDestructor destructCB, RwPluginObjectCopy copyCB)
{
    RwInt32 plug;

    plug = _rwPluginRegistryAddPlugin(&atomicTKList, size, pluginID, constructCB, destructCB, copyCB);

    return plug;
}

RwInt32 RpClumpRegisterPlugin(RwInt32 size, RwUInt32 pluginID, RwPluginObjectConstructor constructCB,
                              RwPluginObjectDestructor destructCB, RwPluginObjectCopy copyCB)
{
    RwInt32 plug;

    plug = _rwPluginRegistryAddPlugin(&clumpTKList, size, pluginID, constructCB, destructCB, copyCB);

    return plug;
}

RwInt32 RpAtomicRegisterPluginStream(RwUInt32 pluginID, RwPluginDataChunkReadCallBack readCB,
                                     RwPluginDataChunkWriteCallBack writeCB, RwPluginDataChunkGetSizeCallBack getSizeCB)
{
    RwInt32 plug;

    plug = _rwPluginRegistryAddPluginStream(&atomicTKList, pluginID, readCB, writeCB, getSizeCB);

    return plug;
}

RwInt32 RpAtomicSetStreamAlwaysCallBack(RwUInt32 pluginID, RwPluginDataChunkAlwaysCallBack alwaysCB)
{
    RwInt32 plug;

    plug = _rwPluginRegistryAddPlgnStrmlwysCB(&atomicTKList, pluginID, alwaysCB);

    return plug;
}

RwInt32 RpAtomicSetStreamRightsCallBack(RwUInt32 pluginID, RwPluginDataChunkRightsCallBack rightsCB)
{
    RwInt32 plug;

    plug = _rwPluginRegistryAddPlgnStrmRightsCB(&atomicTKList, pluginID, rightsCB);

    return plug;
}

RwInt32 RpClumpRegisterPluginStream(RwUInt32 pluginID, RwPluginDataChunkReadCallBack readCB,
                                    RwPluginDataChunkWriteCallBack writeCB, RwPluginDataChunkGetSizeCallBack getSizeCB)
{
    RwInt32 plug;

    plug = _rwPluginRegistryAddPluginStream(&clumpTKList, pluginID, readCB, writeCB, getSizeCB);

    return plug;
}

RwInt32 RpClumpSetStreamAlwaysCallBack(RwUInt32 pluginID, RwPluginDataChunkAlwaysCallBack alwaysCB)
{
    RwInt32 plug;

    plug = _rwPluginRegistryAddPlgnStrmlwysCB(&clumpTKList, pluginID, alwaysCB);

    return plug;
}

RwInt32 RpAtomicGetPluginOffset(RwUInt32 pluginID)
{
    RwInt32 offset;

    offset = _rwPluginRegistryGetPluginOffset(&atomicTKList, pluginID);

    return offset;
}

RwInt32 RpClumpGetPluginOffset(RwUInt32 pluginID)
{
    RwInt32 offset;

    offset = _rwPluginRegistryGetPluginOffset(&clumpTKList, pluginID);

    return offset;
}

RwBool RpAtomicValidatePlugins(const RpAtomic *atomic)
{
    return TRUE;
}

RwBool RpClumpValidatePlugins(const RpClump *clump)
{
    return TRUE;
}

RpAtomic *RpAtomicSetFrame(RpAtomic *atomic, RwFrame *frame)
{
    _rwObjectHasFrameSetFrame(atomic, frame);

    rwObjectSetPrivateFlags(atomic, rwObjectGetPrivateFlags(atomic) | rpATOMICPRIVATEWORLDBOUNDDIRTY);

    return atomic;
}

RwBool RpAtomicInstance(RpAtomic *atomic)
{
    RpGeometry *geometry = atomic->geometry;

    if (geometry->numMorphTargets != 1)
    {
        return FALSE;
    }

    if (geometry->flags & rpGEOMETRYNATIVE)
    {
        return TRUE;
    }

    if (geometry->repEntry)
    {
        RwResourcesFreeResEntry(geometry->repEntry);
    }

    geometry->flags |= rpGEOMETRYNATIVEINSTANCE;

    RpAtomicRender(atomic);

    geometry->flags &= ~rpGEOMETRYNATIVEINSTANCE;
    geometry->flags |= rpGEOMETRYNATIVE;

    return TRUE;
}
