#include "baframe.h"
#include "plcore/balibtyp.h"
#include "basync.h"
#include "batypehf.h"
#include <stddef.h>

// RenderWare's (macros, not in the DWARF)
#define RwFrameGetRootMacro(_f) ((_f)->root)
#define RWFRAMEGLOBAL(var) (RWPLUGINOFFSET(rwFrameGlobals, RwEngineInstance, frameModule.globalsOffset)->var)

#define rwMatrixInitializeIdentity(m, t) \
    { \
        (m)->right.x = (m)->up.y = (m)->at.z = (RwReal)((1.0)); \
        (m)->right.y = (m)->right.z = (m)->up.x = (RwReal)((0.0)); \
        (m)->up.z = (m)->at.x = (m)->at.y = (RwReal)((0.0)); \
        (m)->pos.x = (m)->pos.y = (m)->pos.z = (RwReal)((0.0)); \
        rwMatrixSetFlags((m), (t) | rwMATRIXINTERNALIDENTITY); \
    }

extern "C" RwPluginRegistry frameTKList = {sizeof(RwFrame), sizeof(RwFrame), 0, 0, NULL, NULL};

static RwInt32 _rwFrameFreeListBlockSize = 50;
static RwInt32 _rwFrameFreeListPreallocBlocks = 1;

static RwModuleInfo frameModule;

void RwFrameSetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc)
{
    _rwFrameFreeListBlockSize = blockSize;
    _rwFrameFreeListPreallocBlocks = numBlocksToPrealloc;
}

void *_rwFrameOpen(void *instance, RwInt32 offset, RwInt32 size)
{
    static RwFreeList frameFreeList;

    frameModule.globalsOffset = offset;

    RWFRAMEGLOBAL(frames) =
        RwFreeListCreateAndPreallocateSpace(frameTKList.sizeOfStruct, _rwFrameFreeListBlockSize, sizeof(RwUInt32),
                                            _rwFrameFreeListPreallocBlocks, &frameFreeList);
    if (!RWFRAMEGLOBAL(frames))
    {
        return NULL;
    }

    rwLinkListInitialize(&RWSRCGLOBAL(dirtyFrameList));

    frameModule.numInstances++;

    return instance;
}

void *_rwFrameClose(void *instance, RwInt32 offset, RwInt32 size)
{
    if (RWFRAMEGLOBAL(frames))
    {
        RwFreeListDestroy(RWFRAMEGLOBAL(frames));
        RWFRAMEGLOBAL(frames) = NULL;
    }

    frameModule.numInstances--;

    return instance;
}

static void rwSetHierarchyRoot(RwFrame *frame, RwFrame *root)
{
    frame->root = root;

    frame = frame->child;
    while (frame)
    {
        rwSetHierarchyRoot(frame, root);
        frame = frame->next;
    }
}

static RwFrame *rwFrameCloneRecurse(RwFrame *oldFrame, RwFrame *newRoot)
{
    RwFrame *newFrame;

    newFrame = (RwFrame *)RwFreeListAlloc(RWFRAMEGLOBAL(frames), 0);
    if (!newFrame)
    {
        return NULL;
    }

    if (!newRoot)
    {
        newRoot = newFrame;
    }

    newFrame->object.type = oldFrame->object.type;
    newFrame->object.subType = oldFrame->object.subType;
    newFrame->object.flags = oldFrame->object.flags;
    newFrame->object.privateFlags = oldFrame->object.privateFlags;

    rwLinkListInitialize(&newFrame->objectList);
    rwObjectSetParent(newFrame, NULL);

    newFrame->modelling = oldFrame->modelling;

    newFrame->child = NULL;
    newFrame->next = NULL;

    newFrame->root = newRoot;

    // the old frame's root points at its clone while the hierarchy is cloned (_rwFramePurgeClone restores it)
    oldFrame->root = newFrame;

    {
        RwFrame *child;

        child = oldFrame->child;
        while (child)
        {
            RwFrame *newChild = rwFrameCloneRecurse(child, newRoot);

            if (!newChild)
            {
                RwFrameDestroyHierarchy(newFrame);
                return NULL;
            }

            newChild->next = newFrame->child;
            newFrame->child = newChild;
            rwObjectSetParent(newChild, newFrame);

            child = child->next;
        }
    }

    _rwPluginRegistryInitObject(&frameTKList, newFrame);
    _rwPluginRegistryCopyObject(&frameTKList, newFrame, oldFrame);

    return newFrame;
}

RwFrame *_rwFrameCloneAndLinkClones(RwFrame *root)
{
    RwFrame *newFrame;

    newFrame = rwFrameCloneRecurse(root, NULL);

    if (newFrame)
    {
        rwObjectSetPrivateFlags(newFrame, rwObjectGetPrivateFlags(newFrame) &
                                              ~(rwFRAMEPRIVATEHIERARCHYSYNCLTM | rwFRAMEPRIVATEHIERARCHYSYNCOBJ));
        RwFrameUpdateObjects(newFrame);
    }

    return newFrame;
}

RwFrame *_rwFramePurgeClone(RwFrame *root)
{
    RwFrame *parent;

    parent = RwFrameGetParent(root);
    if (parent)
    {
        rwSetHierarchyRoot(root, parent->root);
    }
    else
    {
        rwSetHierarchyRoot(root, root);
    }

    return root;
}

RwFrame *RwFrameCloneHierarchy(RwFrame *root)
{
    RwFrame *newFrame;

    newFrame = _rwFrameCloneAndLinkClones(root);

    _rwFramePurgeClone(root);

    return newFrame;
}

RwBool RwFrameDirty(const RwFrame *frame)
{
    RwBool ret;

    ret = rwObjectTestPrivateFlags(RwFrameGetRootMacro(frame),
                                   rwFRAMEPRIVATEHIERARCHYSYNCLTM | rwFRAMEPRIVATEHIERARCHYSYNCOBJ);

    return ret;
}

void _rwFrameInit(RwFrame *frame)
{
    rwObjectInitialize(frame, rwFRAME, 0);
    rwLinkListInitialize(&frame->objectList);

    rwMatrixInitializeIdentity(&frame->modelling, rwMATRIXTYPEORTHONORMAL);
    rwMatrixInitializeIdentity(&frame->ltm, rwMATRIXTYPEORTHONORMAL);

    frame->child = NULL;
    frame->next = NULL;

    frame->root = frame;

    _rwPluginRegistryInitObject(&frameTKList, frame);
}

RwFrame *RwFrameCreate()
{
    RwFrame *frame;

    frame = (RwFrame *)RwFreeListAlloc(RWFRAMEGLOBAL(frames), 0);
    if (!frame)
    {
        return NULL;
    }

    _rwFrameInit(frame);

    return frame;
}

RwBool RwFrameInit(RwFrame *frame)
{
    _rwFrameInit(frame);

    rwObjectSetPrivateFlags(frame, rwObjectGetPrivateFlags(frame) | rwFRAMEPRIVATESTATIC);

    return TRUE;
}

void _rwFrameDeInit(RwFrame *frame)
{
    RwFrame *parent, *child;

    _rwPluginRegistryDeInitObject(&frameTKList, frame);

    parent = RwFrameGetParent(frame);
    if (parent)
    {
        RwFrameRemoveChild(frame);
    }

    if (rwObjectTestPrivateFlags(frame, rwFRAMEPRIVATEHIERARCHYSYNCLTM | rwFRAMEPRIVATEHIERARCHYSYNCOBJ))
    {
        rwLinkListRemoveLLLink(&frame->inDirtyListLink);
    }

    child = frame->child;
    while (child)
    {
        rwObjectSetParent(child, NULL);
        child = child->next;
    }
}

RwBool RwFrameDestroy(RwFrame *frame)
{
    _rwFrameDeInit(frame);

    RwFreeListFree(RWFRAMEGLOBAL(frames), frame);

    return TRUE;
}

RwBool RwFrameDeInit(RwFrame *frame)
{
    _rwFrameDeInit(frame);

    return TRUE;
}

static void FrameDestroyRecurseDeInitLeaf(RwFrame *frame)
{
    _rwPluginRegistryDeInitObject(&frameTKList, frame);

    if (rwObjectTestPrivateFlags(frame, rwFRAMEPRIVATEHIERARCHYSYNCLTM | rwFRAMEPRIVATEHIERARCHYSYNCOBJ))
    {
        rwLinkListRemoveLLLink(&frame->inDirtyListLink);
    }
}

static void rwFrameDestroyRecurseDestroyLeaf(RwFrame *frame)
{
    FrameDestroyRecurseDeInitLeaf(frame);

    RwFreeListFree(RWFRAMEGLOBAL(frames), frame);
}

static void rwFrameDestroyRecurse(RwFrame *frame)
{
    if (frame)
    {
        RwFrame *child = frame->child;

        while (child)
        {
            RwFrame *nextChild = child->next;

            rwFrameDestroyRecurse(child);

            child = nextChild;
        }

        rwFrameDestroyRecurseDestroyLeaf(frame);
    }
}

RwBool RwFrameDestroyHierarchy(RwFrame *frame)
{
    rwFrameDestroyRecurse(frame);

    return TRUE;
}

RwFrame *RwFrameUpdateObjects(RwFrame *frame)
{
    RwUInt32 oldFlags;

    oldFlags = rwObjectGetPrivateFlags(RwFrameGetRootMacro(frame));
    if (!(oldFlags & (rwFRAMEPRIVATEHIERARCHYSYNCLTM | rwFRAMEPRIVATEHIERARCHYSYNCOBJ)))
    {
        rwLinkListAddLLLink(&RWSRCGLOBAL(dirtyFrameList), &RwFrameGetRootMacro(frame)->inDirtyListLink);
    }

    rwObjectSetPrivateFlags(RwFrameGetRootMacro(frame),
                            oldFlags | (rwFRAMEPRIVATEHIERARCHYSYNCLTM | rwFRAMEPRIVATEHIERARCHYSYNCOBJ));

    rwObjectSetPrivateFlags(frame, rwObjectGetPrivateFlags(frame) |
                                       (rwFRAMEPRIVATESUBTREESYNCLTM | rwFRAMEPRIVATESUBTREESYNCOBJ));

    return frame;
}

RwMatrix *RwFrameGetLTM(RwFrame *frame)
{
    if (rwObjectTestPrivateFlags(RwFrameGetRootMacro(frame), rwFRAMEPRIVATEHIERARCHYSYNCLTM))
    {
        _rwFrameSyncHierarchyLTM(RwFrameGetRootMacro(frame));
    }

    return &frame->ltm;
}

RwFrame *RwFrameGetRoot(const RwFrame *frame)
{
    return frame->root;
}

RwFrame *RwFrameAddChild(RwFrame *parent, RwFrame *child)
{
    if (RwFrameGetParent(child))
    {
        RwFrameRemoveChild(child);
    }

    child->next = parent->child;
    parent->child = child;
    rwObjectSetParent(child, parent);
    rwSetHierarchyRoot(child, parent->root);

    if (rwObjectTestPrivateFlags(child, rwFRAMEPRIVATEHIERARCHYSYNCLTM | rwFRAMEPRIVATEHIERARCHYSYNCOBJ))
    {
        rwLinkListRemoveLLLink(&child->inDirtyListLink);

        rwObjectSetPrivateFlags(child, rwObjectGetPrivateFlags(child) &
                                           ~(rwFRAMEPRIVATEHIERARCHYSYNCLTM | rwFRAMEPRIVATEHIERARCHYSYNCOBJ));
    }

    RwFrameUpdateObjects(child);

    return parent;
}

RwFrame *RwFrameRemoveChild(RwFrame *child)
{
    RwFrame *curFrame;

    curFrame = RwFrameGetParent(child)->child;

    if (curFrame == child)
    {
        RwFrameGetParent(child)->child = child->next;
    }
    else
    {
        while (curFrame->next != child)
        {
            curFrame = curFrame->next;
        }

        curFrame->next = child->next;
    }

    rwObjectSetParent(child, NULL);
    child->next = NULL;

    rwSetHierarchyRoot(child, child);

    RwFrameUpdateObjects(child);

    return child;
}

RwFrame *RwFrameForAllChildren(RwFrame *frame, RwFrameCallBack callBack, void *data)
{
    RwFrame *childFrame;

    childFrame = frame->child;

    while (childFrame)
    {
        // the callback may destroy or move the child, so its sibling is read first
        RwFrame *nextChildFrame = childFrame->next;

        if (!callBack(childFrame, data))
        {
            return frame;
        }

        childFrame = nextChildFrame;
    }

    return frame;
}

RwInt32 RwFrameCount(RwFrame *frame)
{
    RwInt32 numFrames = 1;

    frame = frame->child;

    while (frame)
    {
        numFrames += RwFrameCount(frame);
        frame = frame->next;
    }

    return numFrames;
}

RwFrame *RwFrameTranslate(RwFrame *frame, const RwV3d *translation, RwOpCombineType combineOp)
{
    RwMatrixTranslate(&frame->modelling, translation, combineOp);

    RwFrameUpdateObjects(frame);

    return frame;
}

RwFrame *RwFrameScale(RwFrame *frame, const RwV3d *scale, RwOpCombineType combineOp)
{
    RwMatrixScale(&frame->modelling, scale, combineOp);

    RwFrameUpdateObjects(frame);

    return frame;
}

RwFrame *RwFrameTransform(RwFrame *frame, const RwMatrix *transform, RwOpCombineType combineOp)
{
    RwMatrixTransform(&frame->modelling, transform, combineOp);

    RwFrameUpdateObjects(frame);

    return frame;
}

RwFrame *RwFrameRotate(RwFrame *frame, const RwV3d *axis, RwReal angle, RwOpCombineType combineOp)
{
    RwMatrixRotate(&frame->modelling, axis, angle, combineOp);

    RwFrameUpdateObjects(frame);

    return frame;
}

RwFrame *RwFrameSetIdentity(RwFrame *frame)
{
    RwMatrixSetIdentityMacro(&frame->modelling);

    RwFrameUpdateObjects(frame);

    return frame;
}

RwFrame *RwFrameOrthoNormalize(RwFrame *frame)
{
    RwMatrixOrthoNormalize(&frame->modelling, &frame->modelling);

    RwFrameUpdateObjects(frame);

    return frame;
}

RwFrame *RwFrameForAllObjects(RwFrame *frame, RwObjectCallBack callBack, void *data)
{
    RwLLLink *current, *next, *end;

    end = rwLinkListGetTerminator(&frame->objectList);
    current = rwLinkListGetFirstLLLink(&frame->objectList);

    while (current != end)
    {
        RwObject *object = (RwObject *)rwLLLinkGetData(current, RwObjectHasFrame, lFrame);

        next = rwLLLinkGetNext(current);

        if (!callBack(object, data))
        {
            break;
        }

        current = next;
    }

    return frame;
}

RwBool RwFrameSetStaticPluginsSize(RwInt32 size)
{
    RwBool ret;

    // plugin data stays 4-byte aligned
    size = (size + 3) & ~3;

    ret = _rwPluginRegistrySetStaticPluginsSize(&frameTKList, size);

    return ret;
}

RwInt32 RwFrameRegisterPlugin(RwInt32 size, RwUInt32 pluginID, RwPluginObjectConstructor constructCB,
                              RwPluginObjectDestructor destructCB, RwPluginObjectCopy copyCB)
{
    RwInt32 ret;

    ret = _rwPluginRegistryAddPlugin(&frameTKList, size, pluginID, constructCB, destructCB, copyCB);

    return ret;
}

RwInt32 RwFrameGetPluginOffset(RwUInt32 pluginID)
{
    RwInt32 offset;

    offset = _rwPluginRegistryGetPluginOffset(&frameTKList, pluginID);

    return offset;
}

RwBool RwFrameValidatePlugins(const RwFrame *frame)
{
    return TRUE;
}
