#include <math.h>
#include <string.h>
#include "balight.h"
#include "../os/mbr/ostypes.h"
#include "../src/batypehf.h"
#include "../src/baframe.h"
#include "../src/plcore/babinary.h"
#include "../src/plcore/baerr.h"
#include "../src/plcore/balibtyp.h"
#include "../src/plcore/bamath.h"
#include "../src/plcore/bamemory.h"
#include "../src/plcore/bastream.h"
#include "../src/plcore/batkreg.h"
#include "../src/plcore/batype.h"
#include "../src/plcore/bavector.h"

#define RWLIGHTGLOBAL(var) (RWPLUGINOFFSET(rpLightGlobals, RwEngineInstance, lightModule.globalsOffset)->var)

// RenderWare's (macros, not in the DWARF)
#define rwObjectHasFrameInitialize(o, type, subtype, syncFunc) \
    (rwObjectInitialize(o, type, subtype), ((RwObjectHasFrame *)(o))->sync = (syncFunc))

static RwModuleInfo lightModule;

static RwPluginRegistry lightTKList = {sizeof(RpLight), sizeof(RpLight), 0, 0, NULL, NULL};

static void LightTidyDestroyLight(void *object, void *data)
{
    RpLightDestroy((RpLight *)object);
}

static RwObjectHasFrame *LightSync(RwObjectHasFrame *type)
{
    return type;
}

RpLight *RpLightSetRadius(RpLight *light, RwReal radius)
{
    RwFrame *frame;

    light->radius = radius;

    frame = RpLightGetFrame(light);
    if (frame)
    {
        RwFrameUpdateObjects(frame);
    }

    return light;
}

RpLight *RpLightSetColor(RpLight *light, const RwRGBAReal *color)
{
    light->color = *color;

    if ((light->color.red == light->color.green) && (light->color.red == light->color.blue))
    {
        rwObjectSetPrivateFlags(light, rpLIGHTPRIVATENOCHROMA);
    }
    else
    {
        rwObjectSetPrivateFlags(light, 0);
    }

    return light;
}

RwReal RpLightGetConeAngle(const RpLight *light)
{
    RwReal result = (RwReal)0;

    RwIEEEACosfMacro(result, -light->minusCosAngle);

    return result;
}

RpLight *RpLightSetConeAngle(RpLight *light, RwReal angle)
{
    RwReal minusCosAngle;

    if ((angle < (RwReal)(0)) || (angle > rwPI))
    {
        return NULL;
    }

    minusCosAngle = -(RwReal)cos(angle);
    light->minusCosAngle = minusCosAngle;

    return light;
}

RwInt32 RpLightRegisterPlugin(RwInt32 size, RwUInt32 pluginID, RwPluginObjectConstructor constructCB,
                              RwPluginObjectDestructor destructCB, RwPluginObjectCopy copyCB)
{
    RwInt32 plug;

    plug = _rwPluginRegistryAddPlugin(&lightTKList, size, pluginID, constructCB, destructCB, copyCB);

    return plug;
}

RwInt32 RpLightRegisterPluginStream(RwUInt32 pluginID, RwPluginDataChunkReadCallBack readCB,
                                    RwPluginDataChunkWriteCallBack writeCB, RwPluginDataChunkGetSizeCallBack getSizeCB)
{
    RwInt32 plug;

    plug = _rwPluginRegistryAddPluginStream(&lightTKList, pluginID, readCB, writeCB, getSizeCB);

    return plug;
}

RwInt32 RpLightSetStreamAlwaysCallBack(RwUInt32 pluginID, RwPluginDataChunkAlwaysCallBack alwaysCB)
{
    RwInt32 plug;

    plug = _rwPluginRegistryAddPlgnStrmlwysCB(&lightTKList, pluginID, alwaysCB);

    return plug;
}

RwInt32 RpLightGetPluginOffset(RwUInt32 pluginID)
{
    RwInt32 offset;

    offset = _rwPluginRegistryGetPluginOffset(&lightTKList, pluginID);

    return offset;
}

RwBool RpLightValidatePlugins(const RpLight *light)
{
    return TRUE;
}

RwUInt32 RpLightStreamGetSize(const RpLight *light)
{
    RwUInt32 size;

    size = sizeof(_rpLight) + rwCHUNKHEADERSIZE;
    size += rwCHUNKHEADERSIZE + _rwPluginRegistryGetSize(&lightTKList, light);

    return size;
}

const RpLight *RpLightStreamWrite(const RpLight *light, RwStream *stream)
{
    _rpLight lite;
    RpLightType type;

    if (!RwStreamWriteChunkHeader(stream, rwID_LIGHT, RpLightStreamGetSize(light)))
    {
        return NULL;
    }

    if (!RwStreamWriteChunkHeader(stream, rwID_STRUCT, sizeof(lite)))
    {
        return NULL;
    }

    lite.radius = light->radius;
    lite.red = light->color.red;
    lite.green = light->color.green;
    lite.blue = light->color.blue;
    lite.minusCosAngle = light->minusCosAngle;
    type = RpLightGetType(light);
    lite.typeAndFlags = (type << 16) | RpLightGetFlags(light);

    RwMemRealToFloat32(&lite.radius, sizeof(lite.radius));
    RwMemRealToFloat32(&lite.red, sizeof(lite.red));
    RwMemRealToFloat32(&lite.green, sizeof(lite.green));
    RwMemRealToFloat32(&lite.blue, sizeof(lite.blue));
    RwMemRealToFloat32(&lite.minusCosAngle, sizeof(lite.minusCosAngle));
    RwMemLittleEndian32(&lite, sizeof(lite));

    if (!RwStreamWrite(stream, &lite, sizeof(lite)))
    {
        return NULL;
    }

    if (!_rwPluginRegistryWriteDataChunks(&lightTKList, stream, light))
    {
        return NULL;
    }

    return light;
}

RpLight *RpLightStreamRead(RwStream *stream)
{
    RwUInt32 size;
    RwUInt32 version;

    if (!RwStreamFindChunk(stream, rwID_STRUCT, &size, &version))
    {
        return NULL;
    }

    if ((version >= rwLIBRARYBASEVERSION) && (version <= rwLIBRARYCURRENTVERSION))
    {
        RpLight *light;
        _rpLight lite;

        memset(&lite, 0, sizeof(lite));
        if (RwStreamRead(stream, &lite, size) != size)
        {
            return NULL;
        }

        RwMemNative32(&lite, sizeof(lite));

        light = RpLightCreate(lite.typeAndFlags >> 16);
        if (!light)
        {
            return NULL;
        }

        RwMemFloat32ToReal(&lite.radius, sizeof(lite.radius));
        RwMemFloat32ToReal(&lite.red, sizeof(lite.red));
        RwMemFloat32ToReal(&lite.green, sizeof(lite.green));
        RwMemFloat32ToReal(&lite.blue, sizeof(lite.blue));
        RwMemFloat32ToReal(&lite.minusCosAngle, sizeof(lite.minusCosAngle));

        light->radius = lite.radius;

        light->color.red = lite.red;
        light->color.green = lite.green;
        light->color.blue = lite.blue;

        if (version < 0x30300)
        {
            // older streams store the cone angle's tangent
            const RwReal TanAngle2 = lite.minusCosAngle * lite.minusCosAngle;
            const RwReal CosAngle2 = (RwReal)(1) / ((RwReal)(1) + TanAngle2);
            RwReal CosAngle = _rwSqrt(CosAngle2);

            light->minusCosAngle = -CosAngle;
        }
        else
        {
            light->minusCosAngle = lite.minusCosAngle;
        }

        if ((light->color.red == light->color.green) && (light->color.red == light->color.blue))
        {
            rwObjectSetPrivateFlags(light, rpLIGHTPRIVATENOCHROMA);
        }
        else
        {
            rwObjectSetPrivateFlags(light, 0);
        }

        RpLightSetFlags(light, lite.typeAndFlags & 0xff);

        if (!_rwPluginRegistryReadDataChunks(&lightTKList, stream, light))
        {
            return NULL;
        }

        return light;
    }
    else
    {
        RWERROR((E_RW_BADVERSION));
        return NULL;
    }
}

RpLightChunkInfo *_rpLightChunkInfoRead(RwStream *stream, RpLightChunkInfo *lightChunkInfo, RwInt32 *bytesRead)
{
    RwUInt32 size, readSize;

    if (!RwStreamFindChunk(stream, rwID_STRUCT, &size, NULL))
    {
        return NULL;
    }

    readSize = sizeof(RpLightChunkInfo);
    memset(lightChunkInfo, 0, readSize);
    if (RwStreamRead(stream, lightChunkInfo, readSize) != readSize)
    {
        return NULL;
    }

    *bytesRead = size + rwCHUNKHEADERSIZE;

    RwStreamSkip(stream, size - readSize);

    RwMemNative32(lightChunkInfo, size);
    RwMemFloat32ToReal(&lightChunkInfo->radius, sizeof(lightChunkInfo->radius));
    RwMemFloat32ToReal(&lightChunkInfo->red, sizeof(lightChunkInfo->red));
    RwMemFloat32ToReal(&lightChunkInfo->green, sizeof(lightChunkInfo->green));
    RwMemFloat32ToReal(&lightChunkInfo->blue, sizeof(lightChunkInfo->blue));
    RwMemFloat32ToReal(&lightChunkInfo->minusCosAngle, sizeof(lightChunkInfo->minusCosAngle));

    return lightChunkInfo;
}

RwBool RpLightDestroy(RpLight *light)
{
    _rwPluginRegistryDeInitObject(&lightTKList, light);

    _rwObjectHasFrameReleaseFrame(light);

    RwFreeListFree(RWLIGHTGLOBAL(lightFreeList), light);

    return TRUE;
}

RpLight *RpLightCreate(RwInt32 type)
{
    RpLight *light;

    light = (RpLight *)RwFreeListAlloc(RWLIGHTGLOBAL(lightFreeList), rwID_LIGHT);
    if (!light)
    {
        return NULL;
    }

    rwObjectHasFrameInitialize(light, rpLIGHT, type, LightSync);

    light->radius = (RwReal)(0);

    light->isMainLight = FALSE;

    light->color.red = (RwReal)(1);
    light->color.green = (RwReal)(1);
    light->color.blue = (RwReal)(1);
    light->color.alpha = (RwReal)(1);
    light->minusCosAngle = (RwReal)(1);

    rwObjectSetPrivateFlags(light, rpLIGHTPRIVATENOCHROMA);

    rwLinkListInitialize(&light->WorldSectorsInLight);
    rwLLLinkInitialize(&light->inWorld);

    light->lightFrame = RWSRCGLOBAL(lightFrame) - 1;

    RpLightSetFlags(light, rpLIGHTLIGHTATOMICS | rpLIGHTLIGHTWORLD);

    _rwPluginRegistryInitObject(&lightTKList, light);

    return light;
}

void *_rpLightClose(void *instance, RwInt32 offset, RwInt32 size)
{
    RwFreeListForAllUsed(RWLIGHTGLOBAL(lightFreeList), LightTidyDestroyLight, NULL);
    RwFreeListDestroy(RWLIGHTGLOBAL(lightFreeList));
    RWLIGHTGLOBAL(lightFreeList) = NULL;

    lightModule.numInstances--;

    return instance;
}

static RwInt32 _rpLightFreeListBlockSize = 32;
static RwInt32 _rpLightFreeListPreallocBlocks = 1;
static RwFreeList _rpLightFreeList;

void RpLightSetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc)
{
    _rpLightFreeListBlockSize = blockSize;
    _rpLightFreeListPreallocBlocks = numBlocksToPrealloc;
}

void *_rpLightOpen(void *instance, RwInt32 offset, RwInt32 size)
{
    lightModule.globalsOffset = offset;

    RWLIGHTGLOBAL(lightFreeList) =
        RwFreeListCreateAndPreallocateSpace(lightTKList.sizeOfStruct, _rpLightFreeListBlockSize, sizeof(RwUInt32),
                                            _rpLightFreeListPreallocBlocks, &_rpLightFreeList);
    if (!RWLIGHTGLOBAL(lightFreeList))
    {
        return NULL;
    }

    lightModule.numInstances++;

    return instance;
}
