// Partial: from the DWARF; declarations are added as decompiled units need them.
#pragma once

#include "../../os/mbr/ostypes.h"

typedef struct RwError RwError;

struct RwError
{
    RwInt32 pluginID;
    RwInt32 errorCode;
};

typedef struct rwErrorGlobals rwErrorGlobals;

struct rwErrorGlobals
{
    RwError errorCode;
};

enum RwErrorCodeCommon
{
    E_RW_NOERROR = -2147483648,
    E_RW_BADENGINESTATE,
    E_RW_BADOPEN,
    E_RW_BADPARAM,
    E_RW_BADVERSION,
    E_RW_DEBUGSTACK,
    E_RW_DEFAULTPIPELINECREATION,
    E_RW_FRAMENOMATRIX,
    E_RW_INVIMAGEDEPTH,
    E_RW_INVIMAGEFORMAT,
    E_RW_INVIMAGEMASK,
    E_RW_INVIMAGESIZE,
    E_RW_INVRASTERDEPTH,
    E_RW_INVRASTERFORMAT,
    E_RW_INVRASTERLOCKREQ,
    E_RW_INVRASTERMIPLEVEL,
    E_RW_INVRASTERSIZE,
    E_RW_INVRASTERUNLOCKREQ,
    E_RW_NOFRAME,
    E_RW_NOMEM,
    E_RW_NOMIPMAPGENERATIONCALLBACK,
    E_RW_NOTSSEENABLEDCPU,
    E_RW_NULLP,
    E_RW_PLUGININIT,
    E_RW_PLUGINNOTINIT,
    E_RW_RANGE,
    E_RW_READ,
    E_RW_REDUNDANT_FUNCTION,
    E_RW_WRITE,
    E_RX_MESHES_RANGES_OVERLAP,
    E_RW_STRING_TRUNCATION,
    E_RW_LASTERROR = 2147483647,
};

RwError *RwErrorSet(RwError *code);
RwError *RwErrorGet(RwError *code);
RwInt32 _rwerror(RwInt32 code, ...);

// RenderWare's (not in the DWARF): the plugin ID is the core's
#define RWERROR(ecode) \
    do \
    { \
        RwError _rwErrorCode; \
        _rwErrorCode.pluginID = 0; \
        _rwErrorCode.errorCode = _rwerror ecode; \
        RwErrorSet(&_rwErrorCode); \
    } while (0)

// As RWERROR, for the error sites that set the core plugin's ID (rwID_COREPLUGIN, batype.h) instead (not RenderWare's
// name)
#define RWERRORCORE(ecode) \
    do \
    { \
        RwError _rwErrorCode; \
        _rwErrorCode.pluginID = rwID_COREPLUGIN; \
        _rwErrorCode.errorCode = _rwerror ecode; \
        RwErrorSet(&_rwErrorCode); \
    } while (0)

// defined in baerr.cpp
void *_rwErrorOpen(void *object, RwInt32 offset, RwInt32 size);
void *_rwErrorClose(void *object, RwInt32 offset, RwInt32 size);
