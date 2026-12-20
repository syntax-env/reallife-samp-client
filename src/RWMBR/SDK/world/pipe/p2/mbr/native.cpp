#include "native.h"
#include "../../../../../../OSWrapper/OS_BASE/LIB/LIBArray.h"
#include "../../../../gl2toes2/emuinternal.h"
#include "../../../../include/mbr/rpskin.h"
#include "../../../../plugin/skin2/skin.h"
#include "../../../../rq/RQBuffer.h"
#include "../../../../rq/RQEnums.h"
#include "../../../../rq/RenderQueue.h"
#include "../../../../src/plcore/bastream.h"
#include "../../../baworld.h"
#include "../../../../src/plcore/babinary.h"

// names ours, not the original's (unconfirmed)
// Texture coordinates are stored as 16-bit fixed point in steps of 1/512
#define NATIVE_TEXCOORD_SCALE 512.0f
// What a geometry with both prelight sets has added to each colour channel of both
#define NATIVE_PRELIT_BOOST 18
// What the night prelight colours get added when the model asks for the night boost: red and green, then blue
#define NATIVE_NIGHT_BOOST_RG 12
#define NATIVE_NIGHT_BOOST_BLUE 16

// defined in CustomBuildingDNPipeline.cpp
RwRGBA *GetExtraColorPtr(RpGeometry *pGeom);

inline bool WriteInt(RwStream *stream, unsigned int val)
{
    return RwStreamWriteInt32(stream, (const RwInt32 *)&val, sizeof(val)) != NULL;
}

inline unsigned int ReadInt(RwStream *stream)
{
    RwUInt32 val;

    RwStreamReadInt32(stream, (RwInt32 *)&val, sizeof(val));
    return val;
}

struct _rpGeometryStreamBuilder
{
    RQVertexAttributeType type;
    RQVertexAttributeDescription desc;
    void *buffer;
    bool ownsBuffer;

    bool WriteStreamInfo(RwStream *stream) const
    {
        if (WriteInt(stream, type) && WriteInt(stream, desc.format) && WriteInt(stream, desc.normalized) &&
            WriteInt(stream, desc.count) && WriteInt(stream, desc.stride) && WriteInt(stream, desc.offset))
        {
            return true;
        }
        return false;
    }

    void ReadStreamInfo(RwStream *stream)
    {
        type = (RQVertexAttributeType)ReadInt(stream);
        desc.format = (RQVertexAttributeFormat)ReadInt(stream);
        desc.normalized = ReadInt(stream) != 0;
        desc.count = ReadInt(stream);
        desc.stride = ReadInt(stream);
        desc.offset = ReadInt(stream);
    }

    static int GetStreamInfoSize() { return 6 * sizeof(unsigned int); }
};

OSArray<_rpGeometryStreamBuilder> streams;

void RegisterStream(RQVertexAttributeType type, unsigned int count, RQVertexAttributeFormat form, bool normalized,
                    unsigned int stride, void *buffer, bool ownsBuffer)
{
    unsigned int i = streams.AddZeroed(1);

    streams[i].type = type;
    streams[i].desc.count = count;
    streams[i].desc.format = form;
    streams[i].desc.normalized = normalized;
    streams[i].desc.stride = stride;
    streams[i].buffer = buffer;
    streams[i].ownsBuffer = ownsBuffer;
}

// Whether a set has coordinates too large for 16-bit fixed point (1/512 steps), which then stay floats
bool _rpGeometryNeedsPrecideUVs(const RpGeometry *geometry, int texCoordIndex)
{
    const float maxUV = 32767.0f / NATIVE_TEXCOORD_SCALE;

    for (int vert = 0; vert < geometry->numVertices; vert++)
    {
        if (geometry->texCoords[texCoordIndex][vert].u > maxUV || geometry->texCoords[texCoordIndex][vert].v > maxUV)
        {
            return true;
        }
    }

    return false;
}

bool _rpGeometryNeedsPreciseSkin(const RpGeometry *geometry, RpSkin *skin)
{
    bool skin4Weights = skin->vertexMaps.maxWeights == 4;

    if (skin4Weights)
    {
        const RwMatrixWeights *boneWeights = RpSkinGetVertexBoneWeights(RpSkinGeometryGetSkin((RpGeometry *)geometry));
        unsigned int numVertices = geometry->numVertices;
        float largestWeight = 0.0f;

        while (numVertices--)
        {
            largestWeight = boneWeights->w3 > largestWeight ? boneWeights->w3 : largestWeight;
            boneWeights++;
        }

        return !(largestWeight < rpSKINPRECISEWEIGHTMIN);
    }

    return false;
}

RwInt8 _rpGeometryNativeCompressNormal(float val)
{
    if (val >= 0.0f)
    {
        RwInt32 newVal = (RwInt32)(val * 127.0f + 0.5f);

        if (newVal > 127)
        {
            newVal = 127;
        }
        return (RwInt8)newVal;
    }
    else
    {
        RwInt32 newVal = (RwInt32)(val * 128.0f + 0.5f);

        if (newVal < -128)
        {
            newVal = -128;
        }
        return (RwInt8)newVal;
    }
}

RwInt16 _rpGeometryNativeCompressTexCoord(float val)
{
    return (RwInt16)(val * NATIVE_TEXCOORD_SCALE);
}

RwStream *_rpGeometryNativeWrite(RwStream *stream, const RpGeometry *geometry)
{
    if (geometry->flags & rpGEOMETRYNATIVE)
    {
        streams.Clear();

        RegisterStream(VAT_Position, 3, VAF_Float, false, sizeof(RwV3d), geometry->morphTarget[0].verts, false);

        if (geometry->numTexCoordSets > 0)
        {
            if (_rpGeometryNeedsPrecideUVs(geometry, 0))
            {
                RegisterStream(VAT_TexCoord, 2, VAF_Float, false, sizeof(RwTexCoords), geometry->texCoords[0], false);
            }
            else
            {
                RwInt16 *compressedUVs = (RwInt16 *)malloc(geometry->numVertices * sizeof(RwInt16) * 2);
                RwInt16 *outUV = compressedUVs;
                RwTexCoords *curUV = geometry->texCoords[0];

                for (int i = 0; i < geometry->numVertices; i++)
                {
                    *outUV++ = _rpGeometryNativeCompressTexCoord(curUV->u);
                    *outUV++ = _rpGeometryNativeCompressTexCoord(curUV->v);
                    curUV++;
                }

                RegisterStream(VAT_TexCoord, 2, VAF_Short, false, 2 * sizeof(RwInt16), compressedUVs, true);
            }
        }

        if (geometry->flags & rpGEOMETRYNORMALS)
        {
            const int compressedSize = geometry->numVertices * sizeof(RwUInt32);
            RwInt8 *compressedNormals = (RwInt8 *)malloc(compressedSize);
            RwInt8 *outNormal = compressedNormals;
            RwV3d *curNormal = geometry->morphTarget[0].normals;

            for (int i = 0; i < geometry->numVertices; i++)
            {
                outNormal[0] = _rpGeometryNativeCompressNormal(curNormal->x);
                outNormal[1] = _rpGeometryNativeCompressNormal(curNormal->y);
                outNormal[2] = _rpGeometryNativeCompressNormal(curNormal->z);
                outNormal[3] = 0;
                outNormal += 4;
                curNormal++;
            }

            RegisterStream(VAT_Normal, 3, VAF_Byte, true, 4, compressedNormals, true);
        }

        if (geometry->flags & rpGEOMETRYPRELIT)
        {
            RegisterStream(VAT_Color, 4, VAF_UByte, true, sizeof(RwRGBA), geometry->preLitLum, false);
        }

        if (geometry->flags & rpGEOMETRYPRELIT2)
        {
            RegisterStream(VAT_Color2, 4, VAF_UByte, true, sizeof(RwRGBA), GetExtraColorPtr((RpGeometry *)geometry),
                           false);
        }

        if ((geometry->flags & (rpGEOMETRYPRELIT | rpGEOMETRYPRELIT2)) == (rpGEOMETRYPRELIT | rpGEOMETRYPRELIT2))
        {
            RwRGBA *extraColor = GetExtraColorPtr((RpGeometry *)geometry);

            // A geometry with both prelight sets (day and night) has both brightened by NATIVE_PRELIT_BOOST, clamped, in the geometry
            // itself: the streams registered above point at its arrays
            for (unsigned int i = 0; i < (unsigned int)geometry->numVertices; i++)
            {
                geometry->preLitLum[i].red = RQMin(geometry->preLitLum[i].red + NATIVE_PRELIT_BOOST, 255);
                geometry->preLitLum[i].green = RQMin(geometry->preLitLum[i].green + NATIVE_PRELIT_BOOST, 255);
                geometry->preLitLum[i].blue = RQMin(geometry->preLitLum[i].blue + NATIVE_PRELIT_BOOST, 255);
                extraColor[i].red = RQMin(extraColor[i].red + NATIVE_PRELIT_BOOST, 255);
                extraColor[i].green = RQMin(extraColor[i].green + NATIVE_PRELIT_BOOST, 255);
                extraColor[i].blue = RQMin(extraColor[i].blue + NATIVE_PRELIT_BOOST, 255);
            }
        }

        RpSkin *skin = RpSkinGeometryGetSkin((RpGeometry *)geometry);
        if (skin)
        {
            const RwMatrixWeights *boneWeights = RpSkinGetVertexBoneWeights(skin);

            if (_rpGeometryNeedsPreciseSkin(geometry, skin))
            {
                RwUInt16 *compressedWeights = (RwUInt16 *)malloc(geometry->numVertices * sizeof(RwUInt16) * 4);
                RwUInt16 *outWeights = compressedWeights;

                for (int i = 0; i < geometry->numVertices; i++)
                {
                    outWeights[0] = (RwUInt16)(boneWeights->w0 * 65535.0f);
                    outWeights[1] = (RwUInt16)(boneWeights->w1 * 65535.0f);
                    outWeights[2] = (RwUInt16)(boneWeights->w2 * 65535.0f);
                    outWeights[3] = (RwUInt16)(boneWeights->w3 * 65535.0f);
                    outWeights += 4;
                    boneWeights++;
                }

                RegisterStream(VAT_BoneWeight, 4, VAF_UShort, true, 4 * sizeof(RwUInt16), compressedWeights, true);
            }
            else
            {
                RwUInt8 *compressedWeights = (RwUInt8 *)malloc(geometry->numVertices * sizeof(RwUInt8) * 4);
                RwUInt8 *outWeights = compressedWeights;

                for (int i = 0; i < geometry->numVertices; i++)
                {
                    if (!boneWeights->w3)
                    {
                        outWeights[0] = (RwUInt8)(boneWeights->w0 * 255.0f);
                        outWeights[1] = (RwUInt8)(boneWeights->w1 * 255.0f);
                        outWeights[2] = (RwUInt8)(boneWeights->w2 * 255.0f);
                        outWeights[3] = 0;
                    }
                    else
                    {
                        float normFactor = 255.0f / (boneWeights->w0 + boneWeights->w1 + boneWeights->w2);

                        outWeights[0] = (RwUInt8)(boneWeights->w0 * normFactor);
                        outWeights[1] = (RwUInt8)(boneWeights->w1 * normFactor);
                        outWeights[2] = (RwUInt8)(boneWeights->w2 * normFactor);
                        outWeights[3] = 0;
                    }
                    outWeights += 4;
                    boneWeights++;
                }

                RegisterStream(VAT_BoneWeight, 4, VAF_UByte, true, 4, compressedWeights, true);
            }

            const RwUInt32 *boneIndices = RpSkinGetVertexBoneIndices(skin);
            RwUInt8 *compressedIndices = (RwUInt8 *)malloc(geometry->numVertices * 4);
            RwUInt8 *outIndices = compressedIndices;

            for (int i = 0; i < geometry->numVertices; i++)
            {
                outIndices[0] = (RwUInt8)*boneIndices;
                outIndices[1] = (RwUInt8)(*boneIndices >> 8);
                outIndices[2] = (RwUInt8)(*boneIndices >> 16);
                outIndices[3] = (RwUInt8)(*boneIndices >> 24);
                outIndices += 4;
                boneIndices++;
            }

            RegisterStream(VAT_BoneIndices, 4, VAF_UByte, false, 4, compressedIndices, true);
        }

        unsigned int totalStride = 0;
        for (unsigned int i = 0; i < streams.n(); i++)
        {
            streams[i].desc.offset = totalStride;
            totalStride += streams[i].desc.stride;
        }

        RwUInt8 *streamData = (RwUInt8 *)malloc(geometry->numVertices * totalStride);
        for (unsigned int i = 0; i < streams.n(); i++)
        {
            RwUInt8 *curDest = streamData + streams[i].desc.offset;
            RwUInt8 *curSrc = (RwUInt8 *)streams[i].buffer;

            for (int v = 0; v < geometry->numVertices; v++)
            {
                memcpy(curDest, curSrc, streams[i].desc.stride);
                curDest += totalStride;
                curSrc += streams[i].desc.stride;
            }

            if (streams[i].ownsBuffer)
            {
                free(streams[i].buffer);
                streams[i].buffer = NULL;
                streams[i].ownsBuffer = false;
            }
        }

        for (unsigned int i = 0; i < streams.n(); i++)
        {
            streams[i].desc.stride = totalStride;
        }

        WriteInt(stream, streams.n());
        for (unsigned int i = 0; i < streams.n(); i++)
        {
            if (!streams[i].WriteStreamInfo(stream))
            {
                return NULL;
            }
        }

        if (!RwStreamWrite(stream, streamData, geometry->numVertices * totalStride))
        {
            return NULL;
        }

        free(streamData);
    }

    return stream;
}

GLenum VertexAttrFormatToGL(RQVertexAttributeFormat f)
{
    switch (f)
    {
    case VAF_Float:
        return GL_FLOAT;
    case VAF_Byte:
        return GL_BYTE;
    case VAF_UByte:
        return GL_UNSIGNED_BYTE;
    case VAF_Short:
        return GL_SHORT;
    case VAF_UShort:
        return GL_UNSIGNED_SHORT;
    default:
        return 0;
    }
}

bool modelNightBoost;
bool modelForceColorAlpha;

RpGeometry *_rpGeometryNativeRead(RwStream *stream, RpGeometry *geometry)
{
    if (RpGeometryGetFlags(geometry) & rpGEOMETRYNATIVE)
    {
        if (geometry->numTexCoordSets > 1)
        {
            geometry->numTexCoordSets = 1;
            geometry->flags = (geometry->flags & ~(rpGEOMETRYTEXTURED | rpGEOMETRYTEXTURED2)) | rpGEOMETRYTEXTURED;
        }

        emu_ArraysReset();

        unsigned int numStreams = ReadInt(stream);
        _rpGeometryStreamBuilder builder;
        OSArray<unsigned int> swapSizes;
        OSArray<unsigned int> swapCounts;
        OSArray<unsigned int> swapOffsets;
        int nightOffset = -1, dayOffset = -1;

        for (unsigned int i = 0; i < numStreams; i++)
        {
            builder.ReadStreamInfo(stream);

            emu_ArraysVertexAttrib(builder.type, builder.desc.count, VertexAttrFormatToGL(builder.desc.format),
                                   builder.desc.normalized, builder.desc.offset);

            if (builder.desc.format == VAF_Byte || builder.desc.format == VAF_UByte)
            {
                swapSizes.Add(4);
                swapCounts.Add(1);
            }
            else
            {
                switch (builder.desc.format)
                {
                case VAF_Float:
                    swapSizes.Add(4);
                    break;
                case VAF_Short:
                case VAF_UShort:
                    swapSizes.Add(2);
                    break;
                default:
                    swapSizes.Add(1);
                    break;
                }
                swapCounts.Add(builder.desc.count);
            }
            swapOffsets.Add(builder.desc.offset);

            if (builder.type == VAT_Color2)
            {
                nightOffset = builder.desc.offset;
            }
            else if (builder.type == VAT_Color)
            {
                dayOffset = builder.desc.offset;
            }
        }

        const int size = builder.desc.stride * geometry->numVertices;
        void *vertexData = malloc(size);

        if (!RwStreamRead(stream, vertexData, size))
        {
            return NULL;
        }

        unsigned char *baseData = (unsigned char *)vertexData;

        // The body of this loop is a reconstruction, undecidable from the binary (#798). The DWARF keeps only its
        // counter (v, line 438) and the loop left nothing but its numVertices load, yet the arrays filled above are
        // named swapSizes, swapCounts and swapOffsets: an endian swap of each stream, a no-op on little-endian
        // Android. What's evidenced: the loop writes memory, so it survives until GVN and dead store elimination
        // remove it (with an empty body it is deleted early and the nightBoost loop's guard isn't folded into line
        // 453's test: 1372 bytes against 1384 on armv7, 1884 against 1904 on arm64). Any body that writes memory
        // matches both builds (this one, one `*p = *p` per stream, a per-element or per-byte copy of each stream),
        // and its nested scopes leave no code, so the DWARF drops them with their locals either way. Bounds: the
        // body fits in the original's lines 439-452 (the header's columns give
        // `for (unsigned v = 0; v < geometry->numVertices; v++)`, as for the two loops below); it doesn't call
        // RwMemLittleEndian32/16 (out of line in the original, so a call would remain) nor the empty
        // SwapEndianness<T> helpers (an empty inline body doesn't keep the loop alive).
        for (unsigned v = 0; v < geometry->numVertices; v++)
        {
            for (unsigned int s = 0; s < swapSizes.n(); s++)
            {
                unsigned char *p = baseData + swapOffsets[s];

                for (unsigned int c = 0; c < swapCounts[s]; c++)
                {
                    if (swapSizes[s] == 4)
                    {
                        *(unsigned int *)p = *(unsigned int *)p;
                    }
                    else if (swapSizes[s] == 2)
                    {
                        *(unsigned short *)p = *(unsigned short *)p;
                    }
                    p += swapSizes[s];
                }
            }
            baseData += builder.desc.stride;
        }

        if (modelNightBoost && nightOffset != -1)
        {
            unsigned char *baseData = (unsigned char *)vertexData;

            for (unsigned v = 0; v < geometry->numVertices; v++)
            {
                RwRGBA *nightColor = (RwRGBA *)(baseData + nightOffset);

                // original bug: not clamped, so a channel above 243 (239 for blue) wraps around to a dark value
                nightColor->red += NATIVE_NIGHT_BOOST_RG;
                nightColor->green += NATIVE_NIGHT_BOOST_RG;
                nightColor->blue += NATIVE_NIGHT_BOOST_BLUE;
                baseData += builder.desc.stride;
            }
        }

        if (modelForceColorAlpha && nightOffset != -1 && dayOffset != -1)
        {
            unsigned char *baseData = (unsigned char *)vertexData;

            for (unsigned v = 0; v < geometry->numVertices; v++)
            {
                RwRGBA *nightColor = (RwRGBA *)(baseData + nightOffset);
                nightColor->alpha = 255;
                RwRGBA *dayColor = (RwRGBA *)(baseData + dayOffset);
                dayColor->alpha = 255;
                baseData += builder.desc.stride;
            }
        }

        emu_ArraysVertex(vertexData, size, geometry->numVertices, builder.desc.stride);
        geometry->vertexBuffer = emu_ArraysStore(GL_FALSE, GL_TRUE);
    }

    return geometry;
}

RwInt32 _rpGeometryNativeSize(const RpGeometry *geometry)
{
    RwUInt32 size = 0;

    if (geometry->flags & rpGEOMETRYNATIVE)
    {
        // Each stream's bytes per vertex, as _rpGeometryNativeWrite lays them out: positions, texture coordinates (floats,
        // or two 16-bit values), normals (three bytes and a pad), colours, skin weights (four 16-bit or 8-bit values) and
        // their four bone indices. original bug: the second prelight set (rpGEOMETRYPRELIT2), which the write adds as a
        // stream too, isn't counted, and every texture coordinate set is where the write only keeps the first
        size = geometry->numVertices * sizeof(RwV3d);
        unsigned int numAttributes = 1;

        if (geometry->numTexCoordSets > 0)
        {
            size += (geometry->numTexCoordSets << (_rpGeometryNeedsPrecideUVs(geometry, 0) ? 3 : 2)) *
                    geometry->numVertices;
            numAttributes = 2;
        }

        if (geometry->flags & rpGEOMETRYNORMALS)
        {
            numAttributes++;
            size += geometry->numVertices * 4;
        }

        if (geometry->flags & rpGEOMETRYPRELIT)
        {
            numAttributes++;
            size += geometry->numVertices * 4;
        }

        RpSkin *skin = RpSkinGeometryGetSkin((RpGeometry *)geometry);
        if (skin)
        {
            numAttributes += 2;
            if (_rpGeometryNeedsPreciseSkin(geometry, skin))
            {
                size += geometry->numVertices * 12;
            }
            else
            {
                size += geometry->numVertices * 8;
            }
        }

        return size + numAttributes * _rpGeometryStreamBuilder::GetStreamInfoSize() + sizeof(unsigned int);
    }

    return 0;
}

// The two world sector stubs keep only their world lookup (the DWARF lists world with no location); the
// RpWorldFlag, RpWorldRenderOrder and RxGeometryFlag enums the original's unit has were probably used in what was
// cut from them
RwStream *_rpWorldSectorNativeWrite(RwStream *stream, const RpWorldSector *sector)
{
    RpWorld *world = RpWorldSectorGetWorld(sector);

    return stream;
}

RpWorldSector *_rpWorldSectorNativeRead(RwStream *stream, RpWorldSector *sector)
{
    return sector;
}

RwInt32 _rpWorldSectorNativeSize(const RpWorldSector *sector)
{
    RwUInt32 size = 0;
    RpWorld *world = RpWorldSectorGetWorld(sector);

    return size;
}
