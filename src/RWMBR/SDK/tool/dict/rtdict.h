// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../../os/mbr/ostypes.h"
#include "../../src/plcore/bastream.h"

struct RwSList;
typedef struct RwSList RwSList;

typedef struct RtDict RtDict;
typedef struct RtDictSchema RtDictSchema;

typedef void *RtDictEntryType;
typedef const void *RtDictEntryConstType;
typedef void *RtDictEntryAddRefCallBack(RtDictEntryType);
typedef RwBool RtDictEntryDestroyCallBack(RtDictEntryType);
typedef const RwChar *RtDictEntryGetNameCallBack(RtDictEntryConstType);
typedef RwUInt32 RtDictEntryStreamGetSizeCallBack(RtDictEntryConstType);
typedef RtDictEntryType RtDictEntryStreamReadCallBack(RwStream *);
typedef RtDict *RtDictStreamReadCompatibilityCallBack(RwStream *);
typedef const RtDictEntryType RtDictEntryStreamWriteCallBack(RtDictEntryConstType, RwStream *);

struct RtDict
{
    RtDictSchema *schema;
    RwSList *entries;
};

struct RtDictSchema
{
    const RwChar *name;
    RwUInt32 dictChunkType;
    RwUInt32 entryChunkType;
    RwUInt32 compatibilityVersion;
    RwSList *dictionaries;
    RtDict *current;
    RtDictEntryAddRefCallBack *addRefCB;
    RtDictEntryDestroyCallBack *destroyCB;
    RtDictEntryGetNameCallBack *getNameCB;
    RtDictEntryStreamGetSizeCallBack *streamGetSizeCB;
    RtDictEntryStreamReadCallBack *streamReadCB;
    RtDictStreamReadCompatibilityCallBack *streamReadCompatibilityCB;
    RtDictEntryStreamWriteCallBack *streamWriteCB;
};

typedef RtDict *RtDictCallBack(RtDict *, void *);
typedef RtDictEntryType RtDictEntryCallBack(RtDictEntryType, void *);

// defined in rtdict.cpp
RtDictSchema *RtDictSchemaInit(RtDictSchema *schema);
RwBool RtDictSchemaDestruct(RtDictSchema *schema);
RtDict *RtDictSchemaCreateDict(RtDictSchema *schema);
RtDictSchema *RtDictSchemaAddDict(RtDictSchema *schema, RtDict *dict);
RtDictSchema *RtDictSchemaRemoveDict(RtDictSchema *schema, RtDict *dict);
RtDict *RtDictSchemaGetCurrentDict(RtDictSchema *schema);
RtDictSchema *RtDictSchemaSetCurrentDict(RtDictSchema *schema, RtDict *dict);
RtDict *_rtDictSchemaInitDict(RtDictSchema *schema, RtDict *dict);
RwBool _rtDictDestruct(RtDict *dict);
RtDictEntryType RtDictAddEntry(RtDict *dict, RtDictEntryType entry);
RtDictEntryType RtDictFindNamedEntry(RtDict *dict, const RwChar *name);
const RtDict *RtDictForAllEntries(const RtDict *dict, RtDictEntryCallBack *callBack, void *data);
RtDict *RtDictRemoveEntry(RtDict *dict, RtDictEntryType entry);
RwBool RtDictDestroy(RtDict *dict);
RwUInt32 RtDictStreamGetSize(const RtDict *dict);
RtDict *RtDictSchemaStreamReadDict(RtDictSchema *schema, RwStream *stream);
const RtDict *RtDictStreamWrite(const RtDict *dict, RwStream *stream);
RwBool RtDictSchemaForAllDictionaries(RtDictSchema *schema, RtDictCallBack *callBack, void *data);
