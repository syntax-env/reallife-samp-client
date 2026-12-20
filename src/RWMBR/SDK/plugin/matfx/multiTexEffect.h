#pragma once

#include "../../os/mbr/ostypes.h"
#include "../../src/plcore/bastream.h"
#include "../../src/plcore/batype.h"
#include "../../src/plcore/batypes.h"

typedef struct RpMTEffect RpMTEffect;

typedef struct RpMTEffectDict RpMTEffectDict;

typedef RpMTEffect *(*RpMTEffectCallBack)(RpMTEffect *, void *);

typedef RpMTEffectDict *(*RpMTEffectDictCallBack)(RpMTEffectDict *, void *);

struct RpMTEffectDict
{
    RwLinkList effectList;
    RwLLLink dictListLink;
};

typedef struct rpMTEffectGlobals rpMTEffectGlobals;

struct rpMTEffectGlobals
{
    RwLinkList dictList;
    RpMTEffectDict *currentDict;
    RwInt32 pathSize;
    RwChar *path;
    RwChar *scratchMem;
};

struct RpMTEffect
{
    RwPlatformID platformID;
    RwUInt32 refCount;
    RwChar name[32];
    RwLLLink dictLink;
};

typedef void (*rpMTEffectDestroyCallBack)(RpMTEffect *);

typedef RwInt32 (*rpMTEffectStreamGetSizeCallBack)(const RpMTEffect *);

typedef RpMTEffect *(*rpMTEffectStreamReadCallBack)(RwStream *, RwPlatformID, RwUInt32, RwUInt32);

typedef const RpMTEffect *(*rpMTEffectStreamWriteCallBack)(const RpMTEffect *, RwStream *);

// functions (defined in multiTexEffect.cpp)
RwBool _rpMTEffectSystemInit();
RwBool _rpMTEffectRegisterPlatform(RwPlatformID platformID, rpMTEffectStreamReadCallBack streamRead,
                                   rpMTEffectStreamWriteCallBack streamWrite,
                                   rpMTEffectStreamGetSizeCallBack streamGetSize, rpMTEffectDestroyCallBack destroy);
RwBool _rpMTEffectOpen();
RwBool _rpMTEffectClose();
RpMTEffect *_rpMTEffectInit(RpMTEffect *effect, RwPlatformID platformID);
const RwChar *RpMTEffectSetPath(const RwChar *path);
RwChar *RpMTEffectGetPath();
RwUInt32 RpMTEffectDictStreamGetSize(const RpMTEffectDict *dict);
const RpMTEffectDict *RpMTEffectDictStreamWrite(const RpMTEffectDict *dict, RwStream *stream);
RpMTEffectDict *RpMTEffectDictStreamRead(RwStream *stream);
RpMTEffectDict *RpMTEffectDictCreate();
void RpMTEffectDictDestroy(RpMTEffectDict *dict);
RwBool RpMTEffectDictForAllDictionaries(RpMTEffectDictCallBack callBack, void *data);
const RpMTEffectDict *RpMTEffectDictForAllEffects(const RpMTEffectDict *dict, RpMTEffectCallBack callBack, void *data);
RpMTEffectDict *RpMTEffectDictAddEffect(RpMTEffectDict *dict, RpMTEffect *effect);
RpMTEffect *RpMTEffectDictRemoveEffect(RpMTEffect *effect);
RpMTEffect *RpMTEffectDictFindNamedEffect(const RpMTEffectDict *dict, const RwChar *name);
RpMTEffectDict *RpMTEffectDictSetCurrent(RpMTEffectDict *dict);
RpMTEffectDict *RpMTEffectDictGetCurrent();
RpMTEffect *RpMTEffectCreateDummy();
void RpMTEffectDestroy(RpMTEffect *effect);
RwUInt32 RpMTEffectStreamGetSize(const RpMTEffect *effect);
const RpMTEffect *RpMTEffectStreamWrite(const RpMTEffect *effect, RwStream *stream);
RpMTEffect *RpMTEffectStreamRead(RwStream *stream);
RpMTEffect *RpMTEffectFind(RwChar *name);
const RpMTEffect *RpMTEffectWrite(const RpMTEffect *effect);
RpMTEffect *RpMTEffectSetName(RpMTEffect *effect, RwChar *name);
RwChar *RpMTEffectGetName(RpMTEffect *effect);
RpMTEffect *RpMTEffectAddRef(RpMTEffect *effect);
