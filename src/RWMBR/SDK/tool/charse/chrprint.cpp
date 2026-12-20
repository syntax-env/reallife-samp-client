#include "chrprint.h"
#include <string.h>
#include "../../src/bacamera.h"
#include "../../src/plcore/baerr.h"
#include "../../src/plcore/baimmedi.h"
#include "../../src/plcore/balibtyp.h"
#include "../../src/plcore/batypes.h"
#include "../../src/plcore/rwstring.h"

RtCharsetBuffer _rtgBuffer;

static RwInt32 CharsetProcessString(const RwChar *string, RwUInt32 length, RtCharset *charSet, RwInt32 x, RwInt32 y,
                                    RwIm2DVertex *vertices, RwImVertexIndex *indices, RwImVertexIndex indexOffset,
                                    RwBool hideSpaces)
{
    static RwChar space[2] = " ";
    RwInt32 chWidth, chHeight;
    RwCamera *camera;
    RwRaster *dest;
    RwInt32 rasWidth, rasHeight;
    RwReal xScale, yScale;
    RwRect rectUV, rectQuad;
    RtCharsetDesc desc;
    RwUInt32 numDrawnChars, i, index, j;
    RwReal nearScreenZ, recipCamZ;
    RwReal fOffsetU;
    RwReal fOffsetV;

    _rtCharsetAtariFontGet(&desc, &rasHeight);

    yScale = 1.0f / (RwReal)RwRasterGetHeight(charSet);
    xScale = 1.0f / (RwReal)RwRasterGetWidth(charSet);

    fOffsetU = xScale * 0.5f;
    fOffsetV = yScale * 0.5f;

    camera = RwCameraGetCurrentCamera();

    dest = RwCameraGetRaster(camera);

    rasHeight = RwRasterGetHeight(dest);
    rasWidth = RwRasterGetWidth(dest);

    nearScreenZ = RwIm2DGetNearScreenZ();
    recipCamZ = 1.0f / RwCameraGetNearClipPlane(camera);

    if (!hideSpaces)
        space[0] = '\0';

    numDrawnChars = 0;

    for (i = 0; i < length; i++)
    {
        if (string[i] != space[0])
        {
            rectQuad.x = x + (RwInt32)i * desc.width;
            rectQuad.y = y;
            rectQuad.w = rectQuad.x + desc.width;
            rectQuad.h = y + desc.height;

            if ((rectQuad.y < rasHeight) && (rectQuad.h > 0) && (rectQuad.x < rasWidth) && (rectQuad.w > 0))
            {
                index = string[i] - ' ';

                j = index / desc.tilewidth;
                index = index - j * desc.tilewidth;
                rectUV.x = index * desc.width_internal;
                rectUV.y = j * desc.height_internal;
                rectUV.w = rectUV.x + desc.width;
                rectUV.h = rectUV.y + desc.height;

                if (rectQuad.y < 0)
                {
                    rectUV.y -= rectQuad.y;
                    rectQuad.y = 0;
                }

                if (rectQuad.h >= rasHeight)
                {
                    rectQuad.h = rasHeight - 1;
                    rectUV.h = rectUV.y + (rectQuad.h - rectQuad.y);
                }

                if (rectQuad.x < 0)
                {
                    rectUV.x -= rectQuad.x;
                    rectQuad.x = 0;
                }

                if (rectQuad.w > (rasWidth - 1))
                {
                    rectQuad.w = rasWidth - 1;
                    rectUV.w = rectUV.x + (rectQuad.w - rectQuad.x);
                }

                RwIm2DVertexSetU(&vertices[(numDrawnChars << 2) + 0], fOffsetU + xScale * (RwReal)rectUV.x, recipCamZ);
                RwIm2DVertexSetV(&vertices[(numDrawnChars << 2) + 0], fOffsetV + yScale * (RwReal)rectUV.y, recipCamZ);
                RwIm2DVertexSetU(&vertices[(numDrawnChars << 2) + 1], fOffsetU + xScale * (RwReal)rectUV.x, recipCamZ);
                RwIm2DVertexSetV(&vertices[(numDrawnChars << 2) + 1], fOffsetV + yScale * (RwReal)rectUV.h, recipCamZ);
                RwIm2DVertexSetU(&vertices[(numDrawnChars << 2) + 2], fOffsetU + xScale * (RwReal)rectUV.w, recipCamZ);
                RwIm2DVertexSetV(&vertices[(numDrawnChars << 2) + 2], fOffsetV + yScale * (RwReal)rectUV.h, recipCamZ);
                RwIm2DVertexSetU(&vertices[(numDrawnChars << 2) + 3], fOffsetU + xScale * (RwReal)rectUV.w, recipCamZ);
                RwIm2DVertexSetV(&vertices[(numDrawnChars << 2) + 3], fOffsetV + yScale * (RwReal)rectUV.y, recipCamZ);

                RwIm2DVertexSetScreenX(&vertices[(numDrawnChars << 2) + 0], (RwReal)rectQuad.x + 0.5f);
                RwIm2DVertexSetScreenY(&vertices[(numDrawnChars << 2) + 0], (RwReal)rectQuad.y + 0.5f);
                RwIm2DVertexSetScreenX(&vertices[(numDrawnChars << 2) + 1], (RwReal)rectQuad.x + 0.5f);
                RwIm2DVertexSetScreenY(&vertices[(numDrawnChars << 2) + 1], (RwReal)rectQuad.h + 0.5f);
                RwIm2DVertexSetScreenX(&vertices[(numDrawnChars << 2) + 2], (RwReal)rectQuad.w + 0.5f);
                RwIm2DVertexSetScreenY(&vertices[(numDrawnChars << 2) + 2], (RwReal)rectQuad.h + 0.5f);
                RwIm2DVertexSetScreenX(&vertices[(numDrawnChars << 2) + 3], (RwReal)rectQuad.w + 0.5f);
                RwIm2DVertexSetScreenY(&vertices[(numDrawnChars << 2) + 3], (RwReal)rectQuad.y + 0.5f);

                for (j = 0; j < 4; j++)
                {
                    RwIm2DVertexSetRecipCameraZ(&vertices[(numDrawnChars << 2) + j], recipCamZ);
                    RwIm2DVertexSetScreenZ(&vertices[(numDrawnChars << 2) + j], nearScreenZ);
                    RwIm2DVertexSetIntRGBA(&vertices[(numDrawnChars << 2) + j], 255, 255, 255, 255);
                }

                index = numDrawnChars * 6;
                indices[index + 0] = (RwImVertexIndex)(indexOffset + (numDrawnChars << 2) + 0);
                indices[index + 1] = (RwImVertexIndex)(indexOffset + (numDrawnChars << 2) + 1);
                indices[index + 2] = (RwImVertexIndex)(indexOffset + (numDrawnChars << 2) + 2);
                indices[index + 3] = (RwImVertexIndex)(indexOffset + (numDrawnChars << 2) + 0);
                indices[index + 4] = (RwImVertexIndex)(indexOffset + (numDrawnChars << 2) + 2);
                indices[index + 5] = (RwImVertexIndex)(indexOffset + (numDrawnChars << 2) + 3);

                numDrawnChars++;
            }
        }
    }

    return numDrawnChars;
}

static RtCharset *CharsetPrintNoSubRaster(RtCharset *charSet, const RwChar *string, RwInt32 x, RwInt32 y)
{
    RwUInt32 numChars;
    RtCharset *result = charSet;
    RwInt32 numDrawn;
    RwBool zTestEnable, zWriteEnable;
    RwInt32 srcBlend, dstBlend;
    RwRaster *txtRaster;
    RwInt32 txtFilter;
    RwCullMode cullMode;

    numChars = strlen(string);

    if (numChars)
    {
        RwIm2DVertex *vertices;
        RwImVertexIndex *indices;

        vertices = (RwIm2DVertex *)RwMalloc(sizeof(RwIm2DVertex) * (4 * numChars), 0);
        indices = (RwImVertexIndex *)RwMalloc(sizeof(RwImVertexIndex) * (6 * numChars), 0);

        if (!vertices || !indices)
        {
            RwUInt32 i;

            if (vertices)
                RwFree(vertices);
            if (indices)
                RwFree(indices);

            i = sizeof(RwIm2DVertex) * (4 * numChars) + sizeof(RwImVertexIndex) * (6 * numChars);
            RWERROR((E_RW_NOMEM, i));
            return NULL;
        }

        numDrawn = CharsetProcessString(string, numChars, charSet, x, y, vertices, indices, 0, FALSE);

        if (numDrawn <= 0)
        {
            RwFree(indices);
            RwFree(vertices);
            return NULL;
        }

        RwRenderStateGet(rwRENDERSTATEZTESTENABLE, (void *)&zTestEnable);
        RwRenderStateGet(rwRENDERSTATEZWRITEENABLE, (void *)&zWriteEnable);

        RwRenderStateGet(rwRENDERSTATESRCBLEND, (void *)&srcBlend);
        RwRenderStateGet(rwRENDERSTATEDESTBLEND, (void *)&dstBlend);

        RwRenderStateGet(rwRENDERSTATETEXTURERASTER, (void *)&txtRaster);
        RwRenderStateGet(rwRENDERSTATETEXTUREFILTER, (void *)&txtFilter);

        RwRenderStateGet(rwRENDERSTATECULLMODE, (void *)&cullMode);

        RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)FALSE);
        RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)FALSE);

        RwRenderStateSet(rwRENDERSTATETEXTUREFILTER, (void *)rwFILTERNEAREST);

        RwRenderStateSet(rwRENDERSTATETEXTURERASTER, (void *)charSet);

        RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
        RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);

        RwRenderStateSet(rwRENDERSTATECULLMODE, (void *)rwCULLMODECULLNONE);

        RwIm2DRenderIndexedPrimitive(rwPRIMTYPETRILIST, vertices, numDrawn * 4, indices, numDrawn * 6);

        RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)zTestEnable);
        RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)zWriteEnable);

        RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)srcBlend);
        RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)dstBlend);

        RwRenderStateSet(rwRENDERSTATETEXTURERASTER, (void *)txtRaster);
        RwRenderStateSet(rwRENDERSTATETEXTUREFILTER, (void *)txtFilter);

        RwRenderStateSet(rwRENDERSTATECULLMODE, (void *)cullMode);

        RwFree(indices);
        RwFree(vertices);
    }

    return result;
}

RwBool RtCharsetBufferFlush()
{
    if (_rtgBuffer.numChars)
    {
        RwBool zTestEnable, zWriteEnable;
        RwInt32 srcBlend, dstBlend;
        RwRaster *txtRaster;
        RwInt32 txtFilter;
        RwCullMode cullMode;

        RwRenderStateGet(rwRENDERSTATEZTESTENABLE, (void *)&zTestEnable);
        RwRenderStateGet(rwRENDERSTATEZWRITEENABLE, (void *)&zWriteEnable);

        RwRenderStateGet(rwRENDERSTATESRCBLEND, (void *)&srcBlend);
        RwRenderStateGet(rwRENDERSTATEDESTBLEND, (void *)&dstBlend);

        RwRenderStateGet(rwRENDERSTATETEXTURERASTER, (void *)&txtRaster);
        RwRenderStateGet(rwRENDERSTATETEXTUREFILTER, (void *)&txtFilter);

        RwRenderStateGet(rwRENDERSTATECULLMODE, (void *)&cullMode);

        RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)FALSE);
        RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)FALSE);

        RwRenderStateSet(rwRENDERSTATETEXTUREFILTER, (void *)rwFILTERNEAREST);

        RwRenderStateSet(rwRENDERSTATETEXTURERASTER, (void *)_rtgBuffer.charSet);

        RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
        RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);

        RwRenderStateSet(rwRENDERSTATECULLMODE, (void *)rwCULLMODECULLNONE);

        RwIm2DRenderIndexedPrimitive(rwPRIMTYPETRILIST, _rtgBuffer.vertices, _rtgBuffer.numChars * 4,
                                     _rtgBuffer.indices, _rtgBuffer.numChars * 6);

        RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)zTestEnable);
        RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)zWriteEnable);

        RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)srcBlend);
        RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)dstBlend);

        RwRenderStateSet(rwRENDERSTATETEXTURERASTER, (void *)txtRaster);
        RwRenderStateSet(rwRENDERSTATETEXTUREFILTER, (void *)txtFilter);

        RwRenderStateSet(rwRENDERSTATECULLMODE, (void *)cullMode);
    }

    _rtgBuffer.numChars = 0;
    _rtgBuffer.charSet = NULL;

    return TRUE;
}

RtCharset *RtCharsetPrintBuffered(RtCharset *charSet, const RwChar *string, RwInt32 x, RwInt32 y, RwBool hideSpaces)
{
    RtCharset *result = NULL;
    RwInt32 numChars = rwstrlen(string);

    if (numChars)
    {
        RwUInt32 length;
        RtCharsetDesc desc;
        RwInt32 temp;

        _rtCharsetAtariFontGet(&desc, &temp);

        if (_rtgBuffer.charSet && _rtgBuffer.charSet != charSet)
            RtCharsetBufferFlush();

        _rtgBuffer.charSet = charSet;

        // The DWARF has length = 0 after the fitting call (no break), the line table strlen (576) before the loop test
        // (577) and the overflow path first (579-604, then 609). The header phi's constant 0 also keeps the first
        // InstCombine from swapping the compare (a trunc against a sub) as it does with the strlen in the condition.
        length = strlen(string);
        while (length)
        {
            if (length >= rtCHARSETBUFFERSIZE - _rtgBuffer.numChars)
            {
                length = rtCHARSETBUFFERSIZE - _rtgBuffer.numChars;
                _rtgBuffer.numChars +=
                    CharsetProcessString(string, length, charSet, x, y, &_rtgBuffer.vertices[_rtgBuffer.numChars * 4],
                                         &_rtgBuffer.indices[_rtgBuffer.numChars * 6],
                                         (RwImVertexIndex)(_rtgBuffer.numChars * 4), hideSpaces);
                RtCharsetBufferFlush();
                _rtgBuffer.charSet = charSet;
                x += desc.width * length;
                string += length;
                length = strlen(string);
            }
            else
            {
                _rtgBuffer.numChars +=
                    CharsetProcessString(string, length, charSet, x, y, &_rtgBuffer.vertices[_rtgBuffer.numChars * 4],
                                         &_rtgBuffer.indices[_rtgBuffer.numChars * 6],
                                         (RwImVertexIndex)(_rtgBuffer.numChars * 4), hideSpaces);
                length = 0;
            }
        }

        if (!_rtgBuffer.numChars)
            _rtgBuffer.charSet = NULL;

        result = charSet;
    }

    return result;
}

RtCharset *RtCharsetPrint(RtCharset *charSet, const RwChar *string, RwInt32 x, RwInt32 y)
{
    RtCharset *result;

    result = CharsetPrintNoSubRaster(charSet, string, x, y);

    return result;
}
