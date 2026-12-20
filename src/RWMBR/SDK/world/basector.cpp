#include "basector.h"
#include "baworld.h"
#include "../src/plcore/balibtyp.h"

static RwModuleInfo sectorModule;

RwPluginRegistry sectorTKList = {sizeof(RpWorldSector), sizeof(RpWorldSector), 0, 0, NULL, NULL};

void *_rpSectorOpen(void *instance, RwInt32 offset __attribute__((unused)), RwInt32 size __attribute__((unused)))
{
    sectorModule.numInstances++;

    return instance;
}

void *_rpSectorClose(void *instance, RwInt32 offset __attribute__((unused)), RwInt32 size __attribute__((unused)))
{
    sectorModule.numInstances--;

    return instance;
}

RwInt32 RpWorldSectorGetNumVertices(const RpWorldSector *sector)
{
    return sector->numVertices;
}

RwInt32 RpWorldSectorGetNumPolygons(const RpWorldSector *sector)
{
    return sector->numPolygons;
}

RpWorldSector *RpWorldSectorRender(RpWorldSector *sector)
{
    return ((RpWorld *)RWSRCGLOBAL(curWorld))->renderCallBack(sector);
}

const RpWorldSector *RpWorldSectorForAllMeshes(const RpWorldSector *sector, RpMeshCallBack fpCallBack, void *pData)
{
    if (sector->mesh && _rpMeshHeaderForAllMeshes(sector->mesh, fpCallBack, pData))
    {
        return sector;
    }

    return NULL;
}

RwInt32 RpWorldSectorRegisterPlugin(RwInt32 size, RwUInt32 pluginID, RwPluginObjectConstructor constructCB,
                                    RwPluginObjectDestructor destructCB, RwPluginObjectCopy copyCB)
{
    RwInt32 plug;

    plug = _rwPluginRegistryAddPlugin(&sectorTKList, size, pluginID, constructCB, destructCB, copyCB);

    return plug;
}

RwInt32 RpWorldSectorRegisterPluginStream(RwUInt32 pluginID, RwPluginDataChunkReadCallBack readCB,
                                          RwPluginDataChunkWriteCallBack writeCB,
                                          RwPluginDataChunkGetSizeCallBack getSizeCB)
{
    RwInt32 plug;

    plug = _rwPluginRegistryAddPluginStream(&sectorTKList, pluginID, readCB, writeCB, getSizeCB);

    return plug;
}

RwInt32 RpWorldSectorSetStreamAlwaysCallBack(RwUInt32 pluginID, RwPluginDataChunkAlwaysCallBack alwaysCB)
{
    RwInt32 plug;

    plug = _rwPluginRegistryAddPlgnStrmlwysCB(&sectorTKList, pluginID, alwaysCB);

    return plug;
}

RwInt32 RpWorldSectorSetStreamRightsCallBack(RwUInt32 pluginID, RwPluginDataChunkRightsCallBack rightsCB)
{
    RwInt32 plug;

    plug = _rwPluginRegistryAddPlgnStrmRightsCB(&sectorTKList, pluginID, rightsCB);

    return plug;
}

RwInt32 RpWorldSectorGetPluginOffset(RwUInt32 pluginID)
{
    RwInt32 offset;

    offset = _rwPluginRegistryGetPluginOffset(&sectorTKList, pluginID);

    return offset;
}

RwBool RpWorldSectorValidatePlugins(const RpWorldSector *sector __attribute__((unused)))
{
    return TRUE;
}
