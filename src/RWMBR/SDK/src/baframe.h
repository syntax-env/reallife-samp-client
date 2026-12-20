#pragma once

#include "plcore/bamatrix.h"
#include "plcore/bamemory.h"
#include "plcore/batype.h"
#include "plcore/batypes.h"
#include "../os/mbr/ostypes.h"
#include "plcore/batkreg.h"

struct RwFrame
{
    RwObject object;
    RwLLLink inDirtyListLink;
    RwMatrix modelling;
    RwMatrix ltm;
    RwLinkList objectList;
    RwFrame *child;
    RwFrame *next;
    RwFrame *root;
};

typedef struct RwFrame RwFrame;

typedef RwFrame *(*RwFrameCallBack)(RwFrame *, void *);

typedef struct rwFrameGlobals rwFrameGlobals;

struct rwFrameGlobals
{
    RwFreeList *frames;
};

// RenderWare's (a macro, not in the DWARF)
#define RwFrameGetMatrix(_frame) (&(_frame)->modelling)
#define RwFrameGetParent(_f) ((RwFrame *)rwObjectGetParent(_f))

// RenderWare's (not in the DWARF)
#define rwFRAME 0
#define rwFRAMEPRIVATEHIERARCHYSYNCLTM 0x01
#define rwFRAMEPRIVATEHIERARCHYSYNCOBJ 0x02
#define rwFRAMEPRIVATESUBTREESYNCLTM 0x04
#define rwFRAMEPRIVATESUBTREESYNCOBJ 0x08
#define rwFRAMEPRIVATESTATIC 0x10

// functions (defined in baframe.cpp)
extern "C" RwPluginRegistry frameTKList;

// static RwInt32 _rwFrameFreeListBlockSize;

// static RwInt32 _rwFrameFreeListPreallocBlocks;

void RwFrameSetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc);

void *_rwFrameOpen(void *instance, RwInt32 offset, RwInt32 size);

void *_rwFrameClose(void *instance, RwInt32 offset, RwInt32 size);

static void rwSetHierarchyRoot(RwFrame *frame, RwFrame *root);

static RwFrame *rwFrameCloneRecurse(RwFrame *oldFrame, RwFrame *newRoot);

RwFrame *_rwFrameCloneAndLinkClones(RwFrame *root);

RwFrame *_rwFramePurgeClone(RwFrame *root);

RwFrame *RwFrameCloneHierarchy(RwFrame *root);

RwBool RwFrameDirty(const RwFrame *frame);

void _rwFrameInit(RwFrame *frame);

RwFrame *RwFrameCreate();

RwBool RwFrameInit(RwFrame *frame);

void _rwFrameDeInit(RwFrame *frame);

RwBool RwFrameDestroy(RwFrame *frame);

RwBool RwFrameDeInit(RwFrame *frame);

static void FrameDestroyRecurseDeInitLeaf(RwFrame *frame);

static void rwFrameDestroyRecurseDestroyLeaf(RwFrame *frame);

static void rwFrameDestroyRecurse(RwFrame *frame);

RwBool RwFrameDestroyHierarchy(RwFrame *frame);

RwFrame *RwFrameUpdateObjects(RwFrame *frame);

RwMatrix *RwFrameGetLTM(RwFrame *frame);

RwFrame *RwFrameGetRoot(const RwFrame *frame);

RwFrame *RwFrameAddChild(RwFrame *parent, RwFrame *child);

RwFrame *RwFrameRemoveChild(RwFrame *child);

RwFrame *RwFrameForAllChildren(RwFrame *frame, RwFrameCallBack callBack, void *data);

RwInt32 RwFrameCount(RwFrame *frame);

RwFrame *RwFrameTranslate(RwFrame *frame, const RwV3d *translation, RwOpCombineType combineOp);

RwFrame *RwFrameScale(RwFrame *frame, const RwV3d *scale, RwOpCombineType combineOp);

RwFrame *RwFrameTransform(RwFrame *frame, const RwMatrix *transform, RwOpCombineType combineOp);

RwFrame *RwFrameRotate(RwFrame *frame, const RwV3d *axis, RwReal angle, RwOpCombineType combineOp);

RwFrame *RwFrameSetIdentity(RwFrame *frame);

RwFrame *RwFrameOrthoNormalize(RwFrame *frame);

RwFrame *RwFrameForAllObjects(RwFrame *frame, RwObjectCallBack callBack, void *data);

RwBool RwFrameSetStaticPluginsSize(RwInt32 size);

RwInt32 RwFrameRegisterPlugin(RwInt32 size, RwUInt32 pluginID, RwPluginObjectConstructor constructCB,
                              RwPluginObjectDestructor destructCB, RwPluginObjectCopy copyCB);

RwInt32 RwFrameGetPluginOffset(RwUInt32 pluginID);

RwBool RwFrameValidatePlugins(const RwFrame *frame);
