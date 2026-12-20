#include "ClumpLoad.h"
#include "MemoryMgr.h"
#include "../../RWMBR/SDK/os/mbr/ostypes.h"
#include "../../RWMBR/SDK/src/babinfrm.h"
#include "../../RWMBR/SDK/src/plcore/babinary.h"
#include "../../RWMBR/SDK/src/plcore/bastream.h"
#include "../../RWMBR/SDK/world/bageomet.h"
#include <string.h>

typedef struct rpAtomicBinary304 _rpAtomicBinary304;

struct rpAtomicBinary304
{
    RwInt32 frameIndex;  // 0x0
    RwInt32 geomIndex;  // 0x4
    RwInt32 flags;  // 0x8
    RwInt32 unused;  // 0xc
};

// baclump.cpp's, copied here (the original's DWARF declares it in this file too)
typedef struct rpGeometryList rpGeometryList;

struct rpGeometryList
{
    RpGeometry **geometries;
    RwInt32 numGeoms;
};

static RpClumpChunkInfo gClumpInfo;
static rwFrameList gFrameList;
static rpGeometryList gGeomList;
static RwInt32 streamPosition;
static RwInt32 numberGeometrys = -1;

bool RpClumpStreamReadAtomics(RwStream *pStream, LoadAtomicCallback atomCB)
{
    return true;
}

static rpGeometryList *GeometryListStreamRead(RwStream *pStream, rpGeometryList *geomList)
{
    RwInt32 i, gl;
    RwUInt32 size, version;

    if (!RwStreamFindChunk(pStream, rwID_STRUCT, &size, &version))
    {
        return NULL;
    }

    if (RwStreamRead(pStream, &gl, sizeof(gl)) != sizeof(gl))
    {
        return NULL;
    }

    geomList->numGeoms = gl;

    if (gl > 0)
    {
        geomList->geometries = (RpGeometry **)CMemoryMgr::Malloc(sizeof(RpGeometry *) * gl);
        if (!geomList->geometries)
        {
            return NULL;
        }
    }
    else
    {
        geomList->geometries = NULL;
    }

    for (i = 0; i < gl; i++)
    {
        if (!RwStreamFindChunk(pStream, rwID_GEOMETRY, NULL, &version))
        {
            return NULL;
        }

        if (!(geomList->geometries[i] = RpGeometryStreamRead(pStream)))
        {
            return NULL;
        }
    }

    return geomList;
}

static rpGeometryList *GeometryListStreamRead1(RwStream *pStream, rpGeometryList *geomList)
{
    RwInt32 i, gl;
    RwUInt32 size, version;

    numberGeometrys = 0;
    if (!RwStreamFindChunk(pStream, rwID_STRUCT, &size, &version))
    {
        return NULL;
    }

    if (RwStreamRead(pStream, &gl, sizeof(gl)) != sizeof(gl))
    {
        return NULL;
    }

    numberGeometrys = gl / 2;

    geomList->numGeoms = gl;

    if (gl > 0)
    {
        geomList->geometries = (RpGeometry **)CMemoryMgr::Malloc(sizeof(RpGeometry *) * gl);
        if (!geomList->geometries)
        {
            return NULL;
        }

        memset(geomList->geometries, 0, sizeof(RpGeometry *) * gl);
    }
    else
    {
        geomList->geometries = NULL;
    }

    for (i = 0; i < numberGeometrys; i++)
    {
        if (!RwStreamFindChunk(pStream, rwID_GEOMETRY, NULL, &version))
        {
            return NULL;
        }

        if (!(geomList->geometries[i] = RpGeometryStreamRead(pStream)))
        {
            return NULL;
        }
    }

    return geomList;
}

static rpGeometryList *GeometryListStreamRead2(RwStream *pStream, rpGeometryList *geomList)
{
    RwInt32 i;
    RwUInt32 version;

    for (i = numberGeometrys; i < geomList->numGeoms; i++)
    {
        if (!RwStreamFindChunk(pStream, rwID_GEOMETRY, NULL, &version))
        {
            return NULL;
        }

        if (!(geomList->geometries[i] = RpGeometryStreamRead(pStream)))
        {
            return NULL;
        }
    }

    return geomList;
}

static RpAtomic *ClumpAtomicGtaStreamRead(RwStream *pStream, rwFrameList *fl, rpGeometryList *gl)
{
    RwBool status;
    RwUInt32 size;
    RwUInt32 version;
    RpAtomic *pAtomic;

    status = RwStreamFindChunk(pStream, rwID_STRUCT, &size, &version);
    if (!status)
    {
        return NULL;
    }

    {
        _rpAtomicBinary304 a304;
        RpGeometry *geom;

        if (size != RwStreamRead(pStream, &a304, size))
        {
            return NULL;
        }

        pAtomic = RpAtomicCreate();
        if (!pAtomic)
        {
            return NULL;
        }

        rwObjectSetFlags(pAtomic, a304.flags);

        if (fl->numFrames)
        {
            RpAtomicSetFrame(pAtomic, fl->frames[a304.frameIndex]);
        }

        if (gl->numGeoms)
        {
            RpAtomicSetGeometry(pAtomic, gl->geometries[a304.geomIndex], 0);
        }
        else
        {
            status = RwStreamFindChunk(pStream, rwID_GEOMETRY, NULL, &version);
            if (!status)
            {
                RpAtomicDestroy(pAtomic);
                return NULL;
            }

            geom = RpGeometryStreamRead(pStream);
            if (!geom)
            {
                RpAtomicDestroy(pAtomic);
                return NULL;
            }

            RpAtomicSetGeometry(pAtomic, geom, 0);

            RpGeometryDestroy(geom);
        }

        return pAtomic;
    }
}

static rpGeometryList *GeometryListDeinitialize(rpGeometryList *geomList)
{
    if (geomList->numGeoms)
    {
        RwInt32 i;

        for (i = 0; i < geomList->numGeoms; i++)
        {
            if (geomList->geometries[i])
            {
                RpGeometryDestroy(geomList->geometries[i]);
            }
        }

        CMemoryMgr::Free(geomList->geometries);
    }

    geomList->numGeoms = 0;

    return geomList;
}

RpClump *RpClumpGtaStreamRead(RwStream *pStream)
{
    RwBool status;
    RwUInt32 size;
    RwUInt32 version;

    status = RwStreamFindChunk(pStream, rwID_STRUCT, &size, &version);
    if (!status)
    {
        return NULL;
    }

    {
        RpClump *pClump;
        RpAtomic *pAtomic;
        RpClumpChunkInfo cl;
        rwFrameList fl;
        rpGeometryList gl;
        RwInt32 i;
        RwUInt32 chunkversion;

        if (RwStreamRead(pStream, &cl, sizeof(cl)) != sizeof(cl))
        {
            return NULL;
        }

        pClump = RpClumpCreate();
        if (!pClump)
        {
            return NULL;
        }

        status = RwStreamFindChunk(pStream, rwID_FRAMELIST, NULL, &chunkversion);
        if (!status)
        {
            return NULL;
        }

        if (!_rwFrameListStreamRead(pStream, &fl))
        {
            RpClumpDestroy(pClump);
            return NULL;
        }

        status = RwStreamFindChunk(pStream, rwID_GEOMETRYLIST, NULL, &chunkversion);
        if (!status)
        {
            _rwFrameListDeinitialize(&fl);
            RpClumpDestroy(pClump);
            return NULL;
        }

        if (!GeometryListStreamRead(pStream, &gl))
        {
            _rwFrameListDeinitialize(&fl);
            RpClumpDestroy(pClump);
            return NULL;
        }

        RpClumpSetFrame(pClump, fl.frames[0]);

        for (i = 0; i < cl.numAtomics; i++)
        {
            status = RwStreamFindChunk(pStream, rwID_ATOMIC, NULL, &version);
            if (!status)
            {
                GeometryListDeinitialize(&gl);
                _rwFrameListDeinitialize(&fl);
                RpClumpDestroy(pClump);
                return NULL;
            }

            pAtomic = ClumpAtomicGtaStreamRead(pStream, &fl, &gl);
            if (!pAtomic)
            {
                GeometryListDeinitialize(&gl);
                _rwFrameListDeinitialize(&fl);
                RpClumpDestroy(pClump);
                return NULL;
            }

            RpClumpAddAtomic(pClump, pAtomic);
        }

        GeometryListDeinitialize(&gl);
        _rwFrameListDeinitialize(&fl);

        return pClump;
    }
}

bool RpClumpGtaStreamRead1(RwStream *pStream)
{
    RwBool status;
    RwUInt32 size;
    RwUInt32 version;

    status = RwStreamFindChunk(pStream, rwID_STRUCT, &size, &version);
    if (!status)
    {
        return false;
    }

    {
        RwUInt32 chunkversion;

        if (RwStreamRead(pStream, &gClumpInfo, sizeof(gClumpInfo)) != sizeof(gClumpInfo))
        {
            return false;
        }

        status = RwStreamFindChunk(pStream, rwID_FRAMELIST, NULL, &chunkversion);
        if (!status)
        {
            return false;
        }

        if (!_rwFrameListStreamRead(pStream, &gFrameList))
        {
            return false;
        }

        status = RwStreamFindChunk(pStream, rwID_GEOMETRYLIST, NULL, &chunkversion);
        if (!status)
        {
            _rwFrameListDeinitialize(&gFrameList);
            return false;
        }

        if (!GeometryListStreamRead1(pStream, &gGeomList))
        {
            _rwFrameListDeinitialize(&gFrameList);
            return false;
        }

        streamPosition = pStream->Type.memory.position;

        return true;
    }
}

RpClump *RpClumpGtaStreamRead2(RwStream *pStream)
{
    RwBool status;
    RwUInt32 version;
    int i;
    RpClump *pClump;
    RpAtomic *pAtomic;

    pClump = RpClumpCreate();
    if (!pClump)
    {
        return NULL;
    }

    RwStreamSkip(pStream, streamPosition - pStream->Type.memory.position);

    if (!GeometryListStreamRead2(pStream, &gGeomList))
    {
        GeometryListDeinitialize(&gGeomList);
        _rwFrameListDeinitialize(&gFrameList);
        RpClumpDestroy(pClump);
        return NULL;
    }

    RpClumpSetFrame(pClump, gFrameList.frames[0]);

    for (i = 0; i < gClumpInfo.numAtomics; i++)
    {
        status = RwStreamFindChunk(pStream, rwID_ATOMIC, NULL, &version);
        if (!status)
        {
            GeometryListDeinitialize(&gGeomList);
            _rwFrameListDeinitialize(&gFrameList);
            RpClumpDestroy(pClump);
            return NULL;
        }

        pAtomic = ClumpAtomicGtaStreamRead(pStream, &gFrameList, &gGeomList);
        if (!pAtomic)
        {
            GeometryListDeinitialize(&gGeomList);
            _rwFrameListDeinitialize(&gFrameList);
            RpClumpDestroy(pClump);
            return NULL;
        }

        RpClumpAddAtomic(pClump, pAtomic);
    }

    GeometryListDeinitialize(&gGeomList);
    _rwFrameListDeinitialize(&gFrameList);

    return pClump;
}

void RpClumpGtaCancelStream()
{
    GeometryListDeinitialize(&gGeomList);
    _rwFrameListDeinitialize(&gFrameList);
    gFrameList.numFrames = 0;
}
