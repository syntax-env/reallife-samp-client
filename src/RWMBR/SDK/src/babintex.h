// Partial: from the DWARF; declarations are added as decompiled units need them.
#pragma once

#include "batextur.h"
#include "plcore/baimmedi.h"
#include "plcore/bastream.h"
#include "plcore/batkreg.h"

typedef struct rpTextureChunkInfo RwTextureChunkInfo;

struct rpTextureChunkInfo
{
    RwTextureFilterMode filtering;
    RwTextureAddressMode addressingU;
    RwTextureAddressMode addressingV;
};

enum RwTextureStreamFlags
{
    rwNATEXTURESTREAMFLAG,
    rwTEXTURESTREAMFLAGSUSERMIPMAPS,
    rwTEXTURESTREAMFLAGSFORCEENUMSIZEINT = 2147483647,
};

// defined in babintex.cpp
RwBool _rwStringDestroy(RwChar *string);
RwUInt32 _rwStringStreamGetSize(const RwChar *string);
const RwChar *_rwStringStreamWrite(const RwChar *string, RwStream *stream);
RwChar *_rwStringStreamFindAndRead(RwChar *string, RwStream *stream);
RwInt32 RwTextureRegisterPluginStream(RwUInt32 pluginID, RwPluginDataChunkReadCallBack readCB,
                                      RwPluginDataChunkWriteCallBack writeCB,
                                      RwPluginDataChunkGetSizeCallBack getSizeCB);
RwInt32 RwTextureSetStreamAlwaysCallBack(RwUInt32 pluginID, RwPluginDataChunkAlwaysCallBack alwaysCB);
RwUInt32 RwTextureStreamGetSize(const RwTexture *texture);
const RwTexture *RwTextureStreamWrite(const RwTexture *texture, RwStream *stream);
RwTexture *RwTextureStreamRead(RwStream *stream);
RwInt32 RwTexDictionaryRegisterPluginStream(RwUInt32 pluginID, RwPluginDataChunkReadCallBack readCB,
                                            RwPluginDataChunkWriteCallBack writeCB,
                                            RwPluginDataChunkGetSizeCallBack getSizeCB);
RwInt32 RwTexDictionarySetStreamAlwaysCallBack(RwUInt32 pluginID, RwPluginDataChunkAlwaysCallBack alwaysCB);
RwUInt32 RwTexDictionaryStreamGetSize(const RwTexDictionary *texDict);
const RwTexDictionary *RwTexDictionaryStreamWrite(const RwTexDictionary *texDict, RwStream *stream);
RwTexDictionary *RwTexDictionaryStreamRead(RwStream *stream);
RwTextureChunkInfo *_rwTextureChunkInfoRead(RwStream *stream, RwTextureChunkInfo *textureChunkInfo, RwInt32 *bytesRead);
