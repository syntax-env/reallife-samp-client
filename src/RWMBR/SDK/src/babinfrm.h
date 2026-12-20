#pragma once

#include "../os/mbr/ostypes.h"
#include "baframe.h"
#include "plcore/bastream.h"
#include "plcore/batkreg.h"
#include "plcore/batypes.h"

typedef struct rwFrameList rwFrameList;

struct rwFrameList
{
    RwFrame **frames;
    RwInt32 numFrames;
};

// functions (defined in babinfrm.cpp)
struct _rwStreamFrame;
struct _rwStreamFrameList;

typedef struct _rwStreamFrame rwStreamFrame;

struct _rwStreamFrame
{
    RwV3d right;
    RwV3d up;
    RwV3d at;
    RwV3d pos;
    RwInt32 parentIndex;
    RwUInt32 data;
};

typedef struct _rwStreamFrameList rwStreamFrameList;

struct _rwStreamFrameList
{
    RwInt32 numFrames;
};

RwInt32 RwFrameRegisterPluginStream(RwUInt32 pluginID, RwPluginDataChunkReadCallBack readCB,
                                    RwPluginDataChunkWriteCallBack writeCB, RwPluginDataChunkGetSizeCallBack getSizeCB);

RwInt32 RwFrameSetStreamAlwaysCallBack(RwUInt32 pluginID, RwPluginDataChunkAlwaysCallBack alwaysCB);

static RwBool rwFrameListMakeBreadthFirst(RwFrame ***frameListPos, RwFrame *frame);

rwFrameList *_rwFrameListInitialize(rwFrameList *frameList, RwFrame *frame);

RwBool _rwFrameListFindFrame(const rwFrameList *frameList, const RwFrame *frame, RwInt32 *npIndex);

rwFrameList *_rwFrameListDeinitialize(rwFrameList *frameList);

static RwUInt32 FrameListStreamGetSizeActual(const rwFrameList *frameList);

RwUInt32 _rwFrameListStreamGetSize(const rwFrameList *frameList);

const rwFrameList *_rwFrameListStreamWrite(const rwFrameList *frameList, RwStream *stream);

rwFrameList *_rwFrameListStreamRead(RwStream *stream, rwFrameList *frameList);
