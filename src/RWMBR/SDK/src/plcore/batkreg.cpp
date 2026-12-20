#include "batkreg.h"
#include "badevice.h"
#include "baerr.h"
#include "balibtyp.h"

static RwFreeList toolkitRegEntriesSpace;
static RwFreeList *toolkitRegEntries;
static RwUInt32 numRegToolkits;
static RwPluginRegistry **toolkitNonFLRegList;

static RwInt32 _rwPluginRegFreeListBlockSize = 64;
static RwInt32 _rwPluginRegListPreallocBlocks = 1;

void RwPluginRegistrySetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc)
{
    _rwPluginRegFreeListBlockSize = blockSize;
    _rwPluginRegListPreallocBlocks = numBlocksToPrealloc;
}

RwBool _rwPluginRegistryOpen()
{
    // aligned to a pointer's size: 8 on arm64 (the other free lists keep 4 there)
    toolkitRegEntries =
        RwFreeListCreateAndPreallocateSpace(sizeof(RwPluginRegEntry), _rwPluginRegFreeListBlockSize, sizeof(void *),
                                            _rwPluginRegListPreallocBlocks, &toolkitRegEntriesSpace);
    if (!toolkitRegEntries)
    {
        return FALSE;
    }

    numRegToolkits = 0;

    return TRUE;
}

static void rwDestroyEntry(void *object, void *freelist)
{
    RwPluginRegEntry *entry = (RwPluginRegEntry *)object;

    if (entry->parentRegistry->firstRegEntry)
    {
        entry->parentRegistry->sizeOfStruct = entry->parentRegistry->origSizeOfStruct;
        entry->parentRegistry->firstRegEntry = NULL;
        entry->parentRegistry->lastRegEntry = NULL;
    }

    RwFreeListFree((RwFreeList *)freelist, object);
}

RwBool _rwPluginRegistryClose()
{
    if (toolkitRegEntries)
    {
        RwFreeListForAllUsed(toolkitRegEntries, rwDestroyEntry, toolkitRegEntries);

        if (RWSRCGLOBAL(memoryAlloc) != _rwFreeListAllocReal)
        {
            RwUInt32 i;

            for (i = 0; i < numRegToolkits; i++)
            {
                RwPluginRegEntry *entry = toolkitNonFLRegList[i]->firstRegEntry;
                RwPluginRegistry *parentReg;

                if (entry)
                {
                    parentReg = entry->parentRegistry;

                    while (entry)
                    {
                        RwPluginRegEntry *nextEntry = entry->nextRegEntry;

                        RwFreeListFree(NULL, entry);
                        entry = nextEntry;
                    }

                    if (parentReg && parentReg->firstRegEntry)
                    {
                        parentReg->sizeOfStruct = parentReg->origSizeOfStruct;
                        parentReg->firstRegEntry = NULL;
                        parentReg->lastRegEntry = NULL;
                    }
                }
            }

            if (toolkitNonFLRegList)
            {
                RwFree(toolkitNonFLRegList);
                toolkitNonFLRegList = NULL;
            }
        }

        RwFreeListDestroy(toolkitRegEntries);
        toolkitRegEntries = NULL;
    }

    return TRUE;
}

static void *PluginDefaultConstructor(void *object, RwInt32 offsetInObject, RwInt32 sizeInObject)
{
    return object;
}

static void *PluginDefaultDestructor(void *object, RwInt32 offsetInObject, RwInt32 sizeInObject)
{
    return object;
}

static void *PluginDefaultCopy(void *dstObject, const void *srcObject, RwInt32 offsetInObject, RwInt32 sizeInObject)
{
    return dstObject;
}

RwBool _rwPluginRegistrySetStaticPluginsSize(RwPluginRegistry *reg, RwInt32 size)
{
    if (reg->sizeOfStruct != reg->origSizeOfStruct)
    {
        return FALSE;
    }

    if (reg->maxSizeOfStruct <= 0 || reg->maxSizeOfStruct > size)
    {
        reg->maxSizeOfStruct = size + reg->sizeOfStruct;
    }

    reg->staticAlloc = TRUE;

    return TRUE;
}

RwBool _rwPluginRegistryGetPluginOffset(const RwPluginRegistry *reg, RwUInt32 pluginID)
{
    const RwPluginRegEntry *entry = reg->firstRegEntry;

    while (entry)
    {
        if (entry->pluginID == pluginID)
        {
            return entry->offset;
        }

        entry = entry->nextRegEntry;
    }

    return -1;
}

RwInt32 _rwPluginRegistryAddPlugin(RwPluginRegistry *reg, RwInt32 size, RwUInt32 pluginID,
                                   RwPluginObjectConstructor constructCB, RwPluginObjectDestructor destructCB,
                                   RwPluginObjectCopy copyCB)
{
    RwPluginRegEntry *entry;
    RwInt32 newStructSize;

    if (!toolkitRegEntries)
    {
        return -1;
    }

    if (_rwGetNumEngineInstances())
    {
        RWERROR((E_RW_PLUGININIT));
        return -1;
    }

    if (RWSRCGLOBAL(memoryAlloc) != _rwFreeListAllocReal)
    {
        RwUInt32 i;

        for (i = 0; i < numRegToolkits; i++)
        {
            if (toolkitNonFLRegList[i] == reg)
            {
                break;
            }
        }

        if (numRegToolkits == i)
        {
            RwPluginRegistry **newRegistryList;
            RwUInt32 j = 0;

            newRegistryList = (RwPluginRegistry **)RwMalloc(sizeof(RwPluginRegistry *) * (numRegToolkits + 1), 0);

            if (toolkitNonFLRegList)
            {
                for (j = 0; j < numRegToolkits; j++)
                {
                    newRegistryList[j] = toolkitNonFLRegList[j];
                }

                RwFree(toolkitNonFLRegList);
                toolkitNonFLRegList = NULL;
            }

            newRegistryList[j] = reg;
            toolkitNonFLRegList = newRegistryList;
            numRegToolkits++;
        }
    }

    entry = reg->firstRegEntry;
    while (entry)
    {
        if (entry->pluginID == pluginID)
        {
            RWERROR((E_RW_PLUGININIT));
            return entry->offset;
        }

        entry = entry->nextRegEntry;
    }

    int val;  // unused in the original too
    // plugin data is aligned to a pointer's size: 8 bytes on arm64
    int unatsize = sizeof(void *);

    newStructSize = reg->sizeOfStruct + ((size + unatsize - 1) & ~(unatsize - 1));
    if (reg->maxSizeOfStruct && newStructSize > reg->maxSizeOfStruct)
    {
        return -1;
    }

    entry = (RwPluginRegEntry *)RwFreeListAlloc(toolkitRegEntries, 0);
    if (!entry)
    {
        return -1;
    }

    entry->offset = reg->sizeOfStruct;
    reg->sizeOfStruct = newStructSize;

    entry->size = size;
    entry->pluginID = pluginID;
    entry->readCB = NULL;
    entry->writeCB = NULL;
    entry->getSizeCB = NULL;
    entry->alwaysCB = NULL;
    entry->rightsCB = NULL;
    entry->constructCB = constructCB ? constructCB : PluginDefaultConstructor;
    entry->destructCB = destructCB ? destructCB : PluginDefaultDestructor;
    entry->copyCB = copyCB ? copyCB : PluginDefaultCopy;
    entry->errStrCB = NULL;
    entry->nextRegEntry = NULL;
    entry->prevRegEntry = NULL;
    entry->parentRegistry = reg;

    if (reg->firstRegEntry)
    {
        reg->lastRegEntry->nextRegEntry = entry;
        entry->prevRegEntry = reg->lastRegEntry;
    }
    else
    {
        reg->firstRegEntry = entry;
    }

    reg->lastRegEntry = entry;

    return entry->offset;
}

const RwPluginRegistry *_rwPluginRegistryInitObject(const RwPluginRegistry *reg, void *object)
{
    RwPluginRegEntry *entry = reg->firstRegEntry;

    while (entry)
    {
        if (!entry->constructCB(object, entry->offset, entry->size))
        {
            entry = entry->prevRegEntry;

            while (entry)
            {
                entry->destructCB(object, entry->offset, entry->size);
                entry = entry->prevRegEntry;
            }

            return NULL;
        }

        entry = entry->nextRegEntry;
    }

    return reg;
}

const RwPluginRegistry *_rwPluginRegistryDeInitObject(const RwPluginRegistry *reg, void *object)
{
    RwPluginRegEntry *entry = reg->lastRegEntry;

    while (entry)
    {
        const RwPluginObjectDestructor destructCB = entry->destructCB;
        const RwInt32 offsetInObject = entry->offset;
        const RwInt32 sizeInObject = entry->size;

        destructCB(object, offsetInObject, sizeInObject);
        entry = entry->prevRegEntry;
    }

    return reg;
}

const RwPluginRegistry *_rwPluginRegistryCopyObject(const RwPluginRegistry *reg, void *dstObject, const void *srcObject)
{
    RwPluginRegEntry *entry = reg->firstRegEntry;

    while (entry)
    {
        entry->copyCB(dstObject, srcObject, entry->offset, entry->size);
        entry = entry->nextRegEntry;
    }

    return reg;
}
