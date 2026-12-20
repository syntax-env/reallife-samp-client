#include "multiTexEffect.h"
#include <string.h>
#include "multiTex.h"
#include "../../src/babintex.h"
#include "../../src/plcore/babinary.h"
#include "../../src/plcore/baerr.h"
#include "../../src/plcore/balibtyp.h"
#include "../../src/plcore/rwstring.h"

typedef union RpPtrMTEffect RpPtrMTEffect;

union RpPtrMTEffect
{
    RpMTEffect *ptrMTEffect;
    const RpMTEffect *constptrMTEffect;
};

typedef union RpPtrMTEffectDict RpPtrMTEffectDict;

union RpPtrMTEffectDict
{
    RpMTEffectDict *ptrMTEffectDict;
    const RpMTEffectDict *constptrMTEffectDict;
};

typedef struct EffectRegEntry EffectRegEntry;

struct EffectRegEntry
{
    RwPlatformID platformID;
    rpMTEffectDestroyCallBack destroy;
    rpMTEffectStreamReadCallBack streamRead;
    rpMTEffectStreamWriteCallBack streamWrite;
    rpMTEffectStreamGetSizeCallBack streamGetSize;
};

typedef struct BinaryEffectDict BinaryEffectDict;

struct BinaryEffectDict
{
    RwUInt32 numEffects;
};

typedef struct BinaryEffect BinaryEffect;

struct BinaryEffect
{
    RwUInt32 platformID;
};

typedef struct Iterator Iterator;

struct Iterator
{
    const RwLLLink *cur;
    const RwLLLink *end;
};

static EffectRegEntry EffectRegEntries[9];
static RpMTEffectDict *DummyDict;

RwBool _rpMTEffectSystemInit()
{
    memset(EffectRegEntries, 0, sizeof(EffectRegEntries));

    return TRUE;
}

RwBool _rpMTEffectRegisterPlatform(RwPlatformID platformID, rpMTEffectStreamReadCallBack streamRead,
                                   rpMTEffectStreamWriteCallBack streamWrite,
                                   rpMTEffectStreamGetSizeCallBack streamGetSize, rpMTEffectDestroyCallBack destroy)
{
    EffectRegEntry *regEntry = &EffectRegEntries[platformID];

    regEntry->platformID = platformID;
    regEntry->destroy = destroy;
    regEntry->streamRead = streamRead;
    regEntry->streamWrite = streamWrite;
    regEntry->streamGetSize = streamGetSize;

    return TRUE;
}

RwBool _rpMTEffectOpen()
{
    RwUInt32 totalSize, pathSize;
    RwChar *path;

    rwLinkListInitialize(&RPMULTITEXTUREGLOBAL(effect.dictList));

    DummyDict = RpMTEffectDictCreate();

    if (!DummyDict)
    {
        return FALSE;
    }

    RPMULTITEXTUREGLOBAL(effect.currentDict) = DummyDict;

    pathSize = 256;
    // The path, then the scratch buffer a file name (up to 31 characters, an effect's name) is appended to it in
    totalSize = pathSize * 2 + 32;

    path = (RwChar *)RwMalloc(totalSize, 0);

    if (!path)
    {
        RpMTEffectDictDestroy(RPMULTITEXTUREGLOBAL(effect.currentDict));
        RWERROR((E_RW_NOMEM, totalSize));
        return FALSE;
    }

    memset(path, 0, totalSize);

    RPMULTITEXTUREGLOBAL(effect.path) = path;
    RPMULTITEXTUREGLOBAL(effect.scratchMem) = path + pathSize;
    RPMULTITEXTUREGLOBAL(effect.pathSize) = pathSize;

    return TRUE;
}

RwBool _rpMTEffectClose()
{
    Iterator iter;
    RwBool effectDictsExistOnShutdown;  // unused in this build (the DWARF gives it no location)

    if (RPMULTITEXTUREGLOBAL(effect.path))
    {
        RwFree(RPMULTITEXTUREGLOBAL(effect.path));
        RPMULTITEXTUREGLOBAL(effect.path) = NULL;
        RPMULTITEXTUREGLOBAL(effect.scratchMem) = NULL;
        RPMULTITEXTUREGLOBAL(effect.pathSize) = 0;
    }

    iter.cur = rwLinkListGetFirstLLLink(&RPMULTITEXTUREGLOBAL(effect.dictList));
    iter.end = rwLinkListGetTerminator(&RPMULTITEXTUREGLOBAL(effect.dictList));

    while (iter.cur != iter.end)
    {
        const RpMTEffectDict *dict = rwLLLinkGetData(iter.cur, const RpMTEffectDict, dictListLink);

        if (dict == DummyDict)
        {
            RpMTEffectDictDestroy(DummyDict);
            DummyDict = NULL;
            break;
        }

        iter.cur = rwLLLinkGetNext(iter.cur);
    }

    return TRUE;
}

RpMTEffect *_rpMTEffectInit(RpMTEffect *effect, RwPlatformID platformID)
{
    memset(effect->name, 0, sizeof(effect->name));
    effect->platformID = platformID;
    effect->refCount = 1;
    rwLLLinkInitialize(&effect->dictLink);

    if (platformID)
    {
        if (RPMULTITEXTUREGLOBAL(effect.currentDict))
        {
            RpMTEffectDictAddEffect(RPMULTITEXTUREGLOBAL(effect.currentDict), effect);
        }
    }

    return effect;
}

const RwChar *RpMTEffectSetPath(const RwChar *path)
{
    RwInt32 newPathSize;

    newPathSize = (RwInt32)rwstrlen(path) + 1;

    if (newPathSize > RPMULTITEXTUREGLOBAL(effect.pathSize))
    {
        RwUInt32 totalSize;
        RwChar *newPath;

        totalSize = newPathSize * 2 + 32;

        newPath = (RwChar *)RwRealloc(RPMULTITEXTUREGLOBAL(effect.path), totalSize, 0);

        if (!newPath)
        {
            RWERROR((E_RW_NOMEM, totalSize));
            return NULL;
        }

        RPMULTITEXTUREGLOBAL(effect.path) = newPath;
        RPMULTITEXTUREGLOBAL(effect.scratchMem) = newPath + newPathSize;
        RPMULTITEXTUREGLOBAL(effect.pathSize) = newPathSize;
    }

    memcpy(RPMULTITEXTUREGLOBAL(effect.path), path, newPathSize);

    return path;
}

RwChar *RpMTEffectGetPath()
{
    return RPMULTITEXTUREGLOBAL(effect.path);
}

RwUInt32 RpMTEffectDictStreamGetSize(const RpMTEffectDict *dict)
{
    RwUInt32 size;
    Iterator iter;

    size = rwCHUNKHEADERSIZE + sizeof(BinaryEffectDict);

    iter.cur = rwLinkListGetFirstLLLink(&dict->effectList);
    iter.end = rwLinkListGetTerminator(&dict->effectList);

    while (iter.cur != iter.end)
    {
        const RpMTEffect *effect = rwLLLinkGetData(iter.cur, const RpMTEffect, dictLink);

        size += rwCHUNKHEADERSIZE + RpMTEffectStreamGetSize(effect);

        iter.cur = rwLLLinkGetNext(iter.cur);
    }

    return size;
}

const RpMTEffectDict *RpMTEffectDictStreamWrite(const RpMTEffectDict *dict, RwStream *stream)
{
    RwUInt32 length;
    BinaryEffectDict binDict;
    Iterator iter;

    length = RpMTEffectDictStreamGetSize(dict);

    if (!length)
    {
        return NULL;
    }

    if (!RwStreamWriteChunkHeader(stream, rwID_MTEFFECTDICT, length))
    {
        return NULL;
    }

    if (!RwStreamWriteChunkHeader(stream, rwID_STRUCT, sizeof(BinaryEffectDict)))
    {
        return NULL;
    }

    binDict.numEffects = 0;

    iter.cur = rwLinkListGetFirstLLLink(&dict->effectList);
    iter.end = rwLinkListGetTerminator(&dict->effectList);

    while (iter.cur != iter.end)
    {
        binDict.numEffects++;
        iter.cur = rwLLLinkGetNext(iter.cur);
    }

    RwMemLittleEndian32(&binDict, sizeof(BinaryEffectDict));

    if (!RwStreamWrite(stream, &binDict, sizeof(BinaryEffectDict)))
    {
        return NULL;
    }

    iter.cur = rwLinkListGetFirstLLLink(&dict->effectList);
    iter.end = rwLinkListGetTerminator(&dict->effectList);

    while (iter.cur != iter.end)
    {
        const RpMTEffect *effect = rwLLLinkGetData(iter.cur, const RpMTEffect, dictLink);

        if (!RpMTEffectStreamWrite(effect, stream))
        {
            return NULL;
        }

        iter.cur = rwLLLinkGetNext(iter.cur);
    }

    return dict;
}

RpMTEffectDict *RpMTEffectDictStreamRead(RwStream *stream)
{
    RwUInt32 size, version;
    BinaryEffectDict binDict;
    RpMTEffectDict *dict;

    if (!RwStreamFindChunk(stream, rwID_STRUCT, &size, &version))
    {
        return NULL;
    }

    if (!RwStreamRead(stream, &binDict, size))
    {
        return NULL;
    }

    RwMemNative32(&binDict, sizeof(BinaryEffectDict));

    dict = RpMTEffectDictCreate();

    if (!dict)
    {
        return NULL;
    }

    while (binDict.numEffects--)
    {
        RpMTEffect *effect;

        if (!RwStreamFindChunk(stream, rwID_MTEFFECTNATIVE, &size, &version) ||
            !(effect = RpMTEffectStreamRead(stream)))
        {
            RpMTEffectDictDestroy(dict);
            return NULL;
        }

        RpMTEffectDictAddEffect(dict, effect);

        RpMTEffectDestroy(effect);
    }

    return dict;
}

RpMTEffectDict *RpMTEffectDictCreate()
{
    RpMTEffectDict *dict;
    RwUInt32 size = sizeof(RpMTEffectDict);

    dict = (RpMTEffectDict *)RwMalloc(size, 0);

    if (!dict)
    {
        RWERROR((E_RW_NOMEM, size));
        return NULL;
    }

    rwLinkListInitialize(&dict->effectList);
    rwLinkListAddLLLink(&RPMULTITEXTUREGLOBAL(effect.dictList), &dict->dictListLink);

    return dict;
}

void RpMTEffectDictDestroy(RpMTEffectDict *dict)
{
    Iterator iter;

    if (RPMULTITEXTUREGLOBAL(effect.currentDict) == dict)
    {
        RPMULTITEXTUREGLOBAL(effect.currentDict) = NULL;
    }

    iter.cur = rwLinkListGetFirstLLLink(&dict->effectList);
    iter.end = rwLinkListGetTerminator(&dict->effectList);

    while (iter.cur != iter.end)
    {
        RpPtrMTEffect PtrMTEffect;

        PtrMTEffect.constptrMTEffect = rwLLLinkGetData(iter.cur, const RpMTEffect, dictLink);
        iter.cur = rwLLLinkGetNext(iter.cur);

        RpMTEffectDictRemoveEffect(PtrMTEffect.ptrMTEffect);
    }

    rwLinkListRemoveLLLink(&dict->dictListLink);

    RwFree(dict);
}

RwBool RpMTEffectDictForAllDictionaries(RpMTEffectDictCallBack callBack, void *data)
{
    Iterator iter;

    iter.cur = rwLinkListGetFirstLLLink(&RPMULTITEXTUREGLOBAL(effect.dictList));
    iter.end = rwLinkListGetTerminator(&RPMULTITEXTUREGLOBAL(effect.dictList));

    while (iter.cur != iter.end)
    {
        RpPtrMTEffectDict PtrMTEffectDict;

        PtrMTEffectDict.constptrMTEffectDict = rwLLLinkGetData(iter.cur, const RpMTEffectDict, dictListLink);
        iter.cur = rwLLLinkGetNext(iter.cur);

        if (!callBack(PtrMTEffectDict.ptrMTEffectDict, data))
        {
            break;
        }
    }

    return TRUE;
}

const RpMTEffectDict *RpMTEffectDictForAllEffects(const RpMTEffectDict *dict, RpMTEffectCallBack callBack, void *data)
{
    Iterator iter;

    iter.cur = rwLinkListGetFirstLLLink(&dict->effectList);
    iter.end = rwLinkListGetTerminator(&dict->effectList);

    while (iter.cur != iter.end)
    {
        RpPtrMTEffect PtrMTEffect;

        PtrMTEffect.constptrMTEffect = rwLLLinkGetData(iter.cur, const RpMTEffect, dictLink);
        iter.cur = rwLLLinkGetNext(iter.cur);

        if (!callBack(PtrMTEffect.ptrMTEffect, data))
        {
            break;
        }
    }

    return dict;
}

RpMTEffectDict *RpMTEffectDictAddEffect(RpMTEffectDict *dict, RpMTEffect *effect)
{
    if (effect->dictLink.next)
    {
        rwLinkListRemoveLLLink(&effect->dictLink);
        RpMTEffectDestroy(effect);
    }

    rwLinkListAddLLLink(&dict->effectList, &effect->dictLink);
    RpMTEffectAddRef(effect);

    return dict;
}

RpMTEffect *RpMTEffectDictRemoveEffect(RpMTEffect *effect)
{
    if (effect->dictLink.next)
    {
        rwLinkListRemoveLLLink(&effect->dictLink);
        RpMTEffectDestroy(effect);
    }

    return effect;
}

RpMTEffect *RpMTEffectDictFindNamedEffect(const RpMTEffectDict *dict, const RwChar *name)
{
    Iterator iter;

    iter.cur = rwLinkListGetFirstLLLink(&dict->effectList);
    iter.end = rwLinkListGetTerminator(&dict->effectList);

    while (iter.cur != iter.end)
    {
        RpPtrMTEffect PtrMTEffect;

        PtrMTEffect.constptrMTEffect = rwLLLinkGetData(iter.cur, const RpMTEffect, dictLink);

        if (!rwstrcmp(PtrMTEffect.constptrMTEffect->name, name))
        {
            return PtrMTEffect.ptrMTEffect;
        }

        iter.cur = rwLLLinkGetNext(iter.cur);
    }

    return NULL;
}

RpMTEffectDict *RpMTEffectDictSetCurrent(RpMTEffectDict *dict)
{
    RPMULTITEXTUREGLOBAL(effect.currentDict) = dict;

    return dict;
}

RpMTEffectDict *RpMTEffectDictGetCurrent()
{
    return RPMULTITEXTUREGLOBAL(effect.currentDict);
}

RpMTEffect *RpMTEffectCreateDummy()
{
    RpMTEffect *effect;
    RwUInt32 size;

    size = sizeof(RpMTEffect);

    effect = (RpMTEffect *)RwMalloc(size, 0);

    if (!effect)
    {
        RWERROR((E_RW_NOMEM, size));
        return NULL;
    }

    _rpMTEffectInit(effect, (RwPlatformID)0);

    return effect;
}

void RpMTEffectDestroy(RpMTEffect *effect)
{
    if (--effect->refCount == 0)
    {
        RpMTEffectDictRemoveEffect(effect);

        {
            EffectRegEntry *regEntry = &EffectRegEntries[effect->platformID];

            if (effect->platformID && regEntry->destroy)
            {
                regEntry->destroy(effect);
            }
            else
            {
                RwFree(effect);
            }
        }
    }
}

RwUInt32 RpMTEffectStreamGetSize(const RpMTEffect *effect)
{
    EffectRegEntry *regEntry;
    RwInt32 size;

    regEntry = &EffectRegEntries[effect->platformID];

    // the effect's three chunks: its header, its name and its platform's data
    size = _rwStringStreamGetSize(effect->name);
    size += rwCHUNKHEADERSIZE + sizeof(BinaryEffect) + rwCHUNKHEADERSIZE + rwCHUNKHEADERSIZE +
            regEntry->streamGetSize(effect);

    return size;
}

const RpMTEffect *RpMTEffectStreamWrite(const RpMTEffect *effect, RwStream *stream)
{
    const RpMTEffect *effectOut;
    RwInt32 chunkSize;
    BinaryEffect binEffect;
    EffectRegEntry *regEntry;

    chunkSize = RpMTEffectStreamGetSize(effect);

    binEffect.platformID = effect->platformID;
    RwMemLittleEndian32(&binEffect, sizeof(BinaryEffect));

    if (!RwStreamWriteChunkHeader(stream, rwID_MTEFFECTNATIVE, chunkSize))
    {
        return NULL;
    }

    if (!RwStreamWriteChunkHeader(stream, rwID_STRUCT, sizeof(BinaryEffect)))
    {
        return NULL;
    }

    if (!RwStreamWrite(stream, &binEffect, sizeof(BinaryEffect)))
    {
        return NULL;
    }

    if (!_rwStringStreamWrite(effect->name, stream))
    {
        return NULL;
    }

    regEntry = &EffectRegEntries[effect->platformID];

    effectOut = regEntry->streamWrite(effect, stream);

    return effectOut;
}

RpMTEffect *RpMTEffectStreamRead(RwStream *stream)
{
    BinaryEffect binEffect;
    EffectRegEntry *regEntry;
    RpMTEffect *effect;
    RwChar name[32];
    RwUInt32 version, length;

    if (!RwStreamFindChunk(stream, rwID_STRUCT, NULL, NULL))
    {
        return NULL;
    }

    if (!RwStreamRead(stream, &binEffect, sizeof(BinaryEffect)))
    {
        return NULL;
    }

    RwMemNative32(&binEffect, sizeof(BinaryEffect));

    regEntry = &EffectRegEntries[binEffect.platformID];

    if (!regEntry->streamRead)
    {
        return NULL;
    }

    if (!_rwStringStreamFindAndRead(name, stream))
    {
        return NULL;
    }

    if (!RwStreamFindChunk(stream, rwID_EXTENSION, &length, &version))
    {
        return NULL;
    }

    effect = regEntry->streamRead(stream, (RwPlatformID)binEffect.platformID, version, length);

    if (!effect)
    {
        return NULL;
    }

    RpMTEffectSetName(effect, name);

    return effect;
}

RpMTEffect *RpMTEffectFind(RwChar *name)
{
    RpMTEffect *effect;
    RwStream *stream;
    RwChar *scratch;

    if (RPMULTITEXTUREGLOBAL(effect.currentDict))
    {
        effect = RpMTEffectDictFindNamedEffect(RPMULTITEXTUREGLOBAL(effect.currentDict), name);
    }
    else
    {
        Iterator iter;

        effect = NULL;

        iter.cur = rwLinkListGetFirstLLLink(&RPMULTITEXTUREGLOBAL(effect.dictList));
        iter.end = rwLinkListGetTerminator(&RPMULTITEXTUREGLOBAL(effect.dictList));

        while (iter.cur != iter.end)
        {
            const RpMTEffectDict *dict = rwLLLinkGetData(iter.cur, const RpMTEffectDict, dictListLink);

            effect = RpMTEffectDictFindNamedEffect(dict, name);

            if (effect)
            {
                break;
            }

            iter.cur = rwLLLinkGetNext(iter.cur);
        }
    }

    if (effect)
    {
        RpMTEffectAddRef(effect);
        return effect;
    }

    scratch = RPMULTITEXTUREGLOBAL(effect.scratchMem);
    rwstrcpy(scratch, RPMULTITEXTUREGLOBAL(effect.path));
    rwstrncat(scratch, name, 31);  // the 32 bytes _rpMTEffectOpen leaves after the path

    stream = RwStreamOpen(rwSTREAMFILENAME, rwSTREAMREAD, scratch);

    if (!stream)
    {
        return NULL;
    }

    if (!RwStreamFindChunk(stream, rwID_MTEFFECTNATIVE, NULL, NULL))
    {
        RwStreamClose(stream, NULL);
        return NULL;
    }

    effect = RpMTEffectStreamRead(stream);

    RwStreamClose(stream, NULL);

    return effect;
}

const RpMTEffect *RpMTEffectWrite(const RpMTEffect *effect)
{
    const RpMTEffect *effectOut;
    RwStream *stream;

    stream = RwStreamOpen(rwSTREAMFILENAME, rwSTREAMWRITE, effect->name);

    if (!stream)
    {
        return NULL;
    }

    effectOut = RpMTEffectStreamWrite(effect, stream);

    RwStreamClose(stream, NULL);

    return effectOut;
}

RpMTEffect *RpMTEffectSetName(RpMTEffect *effect, RwChar *name)
{
    rwstrncpy(effect->name, name, sizeof(effect->name) - 1);

    return effect;
}

RwChar *RpMTEffectGetName(RpMTEffect *effect)
{
    return effect->name;
}

RpMTEffect *RpMTEffectAddRef(RpMTEffect *effect)
{
    effect->refCount++;

    return effect;
}
