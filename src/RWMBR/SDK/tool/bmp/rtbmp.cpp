#include <string.h>
#include "rtbmp.h"
#include "../../src/plcore/babinary.h"
#include "../../src/plcore/baerr.h"
#include "../../src/plcore/balibtyp.h"
#include "../../src/plcore/bastream.h"

typedef RwUInt8 RwPixel24[3];

typedef struct RwBmpHeader RwBmpHeader;

struct RwBmpHeader
{
    RwUInt8 caDummy[2];
    RwInt32 nFileSize;
    RwInt16 nResv1;
    RwInt16 nResv2;
    RwInt32 nOffset;
    RwInt32 nHeadSize;
    RwInt32 width;
    RwInt32 height;
    RwInt16 nPlanes;
    RwInt16 nBitsPixel;
    RwInt32 nCompress;
    RwInt32 nSize;
    RwInt32 nPixMeterX;
    RwInt32 nPixMeterY;
    RwInt32 nColsUsed;
    RwInt32 nImportantCols;
};

#define BMPCATEGORYWINDOWS 1

#define BMPFILEHEADERSIZE 14
#define BMPINFOHEADERSIZE 40  // a Windows BITMAPINFOHEADER: 4-byte palette entries

// names ours, not the original's (unconfirmed)
#define BMPCOREHEADERSIZE 12  // an OS/2 BITMAPCOREHEADER: 16-bit fields, 3-byte palette entries
#define BMPMAGIC 0x4d42  // "BM", read as a little-endian word

static RwUInt32 BMPLenLine(int category, RwUInt32 bitcount, RwUInt32 x)
{
    RwUInt32 bitsperline;
    RwUInt32 result;

    bitsperline = x * bitcount;

    if (bitsperline % 32)
    {
        bitsperline += 32 - (bitsperline % 32);
    }

    result = (bitsperline % 32) ? 0 : (bitsperline / 8);

    return result;
}

static RwUInt32 BMPLenBits(int category, RwUInt32 bitcount, RwUInt32 x, RwUInt32 y)
{
    return BMPLenLine(category, bitcount, x) * y;
}

static RwUInt32 BMPLenFile(int category, RwUInt32 bitcount, RwUInt32 x, RwUInt32 y)
{
    RwUInt32 result;

    result = BMPFILEHEADERSIZE + BMPINFOHEADERSIZE + BMPLenBits(category, bitcount, x, y);

    return result;
}

static RwInt32 BMPWriteFileHeader(RwStream *stream, RwInt32 category, RwUInt32 bitcount, RwUInt32 x, RwUInt32 y)
{
    {
        RwUInt8 v = 'B';
        RwStreamWrite(stream, &v, sizeof(v));
    }
    {
        RwUInt8 v = 'M';
        RwStreamWrite(stream, &v, sizeof(v));
    }
    {
        RwUInt32 v = BMPLenFile(category, bitcount, x, y);
        RwStreamWriteInt32(stream, (RwInt32 *)&v, sizeof(v));
    }
    {
        RwUInt16 v = 0;
        RwStreamWrite(stream, &v, sizeof(v));
    }
    {
        RwUInt16 v = 0;
        RwStreamWrite(stream, &v, sizeof(v));
    }
    {
        RwUInt32 v = BMPFILEHEADERSIZE + BMPINFOHEADERSIZE;
        RwStreamWriteInt32(stream, (RwInt32 *)&v, sizeof(v));
    }

    return 0;
}

static RwInt32 BMPWriteInfoHeader(RwStream *stream, RwInt32 category, RwUInt32 bitcount, RwUInt32 x, RwUInt32 y)
{
    RwInt32 cbFix = BMPINFOHEADERSIZE;

    {
        RwUInt32 v = cbFix;
        RwStreamWriteInt32(stream, (RwInt32 *)&v, sizeof(v));
    }
    {
        RwUInt32 v = x;
        RwStreamWriteInt32(stream, (RwInt32 *)&v, sizeof(v));
    }
    {
        RwUInt32 v = y;
        RwStreamWriteInt32(stream, (RwInt32 *)&v, sizeof(v));
    }
    {
        RwUInt16 v = 1;
        RwStreamWrite(stream, &v, sizeof(v));
    }
    {
        RwUInt16 v = bitcount;
        RwStreamWrite(stream, &v, sizeof(v));
    }
    {
        RwUInt32 v = 0;
        RwStreamWriteInt32(stream, (RwInt32 *)&v, sizeof(v));
    }
    {
        RwUInt32 v = 0;
        RwStreamWriteInt32(stream, (RwInt32 *)&v, sizeof(v));
    }
    {
        RwUInt32 v = 0;
        RwStreamWriteInt32(stream, (RwInt32 *)&v, sizeof(v));
    }
    {
        RwUInt32 v = 0;
        RwStreamWriteInt32(stream, (RwInt32 *)&v, sizeof(v));
    }
    {
        RwUInt32 v = 0;
        RwStreamWriteInt32(stream, (RwInt32 *)&v, sizeof(v));
    }
    {
        RwUInt32 v = 0;
        RwStreamWriteInt32(stream, (RwInt32 *)&v, sizeof(v));
    }

    return 0;
}

static RwInt32 BMPWriteRow(RwStream *stream, RwImage *image, RwInt32 y, RwUInt32 cx, RwUInt32 bpp, RwPixel24 *packed)
{
    RwPixel24 staticPacked;
    RwUInt32 nbyte;
    RwUInt32 x;
    RwRGBA *pixel;

    nbyte = 0;

    if (packed)
    {
        for (x = 0; x < cx; x++)
        {
            switch (image->depth)
            {
            case 32:
                pixel = (RwRGBA *)&image->cpPixels[y * image->stride + x * 4];
                break;
            case 4:
            case 8:
                pixel = &image->palette[image->cpPixels[y * image->stride + x]];
                break;
            default:
                pixel = NULL;
                break;
            }
            packed[x][2] = pixel->red;
            packed[x][1] = pixel->green;
            packed[x][0] = pixel->blue;
            nbyte += bpp;
        }

        RwStreamWrite(stream, packed, nbyte);
    }
    else
    {
        for (x = 0; x < cx; x++)
        {
            switch (image->depth)
            {
            case 32:
                pixel = (RwRGBA *)&image->cpPixels[y * image->stride + x * 4];
                break;
            case 4:
            case 8:
                pixel = &image->palette[image->cpPixels[y * image->stride + x]];
                break;
            default:
                pixel = NULL;
                break;
            }
            staticPacked[2] = pixel->red;
            staticPacked[1] = pixel->green;
            staticPacked[0] = pixel->blue;
            RwStreamWrite(stream, staticPacked, bpp);
            nbyte += bpp;
        }
    }

    while (nbyte & 3)
    {
        RwUInt8 v = 0;
        RwStreamWrite(stream, &v, sizeof(v));
        nbyte++;
    }

    return 0;
}

static RwInt32 BMPWriteBits(RwStream *stream, RwUInt32 cx, RwUInt32 cy, RwUInt32 cBitCount, RwImage *image)
{
    RwInt32 y;
    RwInt32 nbyte;
    RwPixel24 *packed;

    nbyte = 0;
    packed = (RwPixel24 *)RwMalloc(cx * sizeof(RwPixel24), rwMEMHINTDUR_FUNCTION);

    // bottom-up, as BMP stores its rows
    for (y = cy - 1; y >= 0; y--)
    {
        RwInt32 rc;  // unused: the DWARF gives it no value

        BMPWriteRow(stream, image, y, cx, cBitCount / 8, packed);
    }

    if (packed)
    {
        RwFree(packed);
    }

    return 0;
}

static void BMPEncode(RwStream *stream, const RwInt32 category, const RwUInt32 x, const RwUInt32 y, RwImage *image)
{
    const RwUInt32 bpp = 24;
    RwUInt32 nbyte = 0;

    BMPWriteFileHeader(stream, category, bpp, x, y);
    BMPWriteInfoHeader(stream, category, bpp, x, y);
    // the bytes written so far, which nothing reads (the DWARF has nbyte 0, then 54); a 24-bit image has no palette
    nbyte += BMPFILEHEADERSIZE + BMPINFOHEADERSIZE;

    BMPWriteBits(stream, x, y, bpp, image);
}

static RwBool BMPImageSetSpan(RwImage *image, RwInt32 y, RwUInt8 *cpSpan, RwInt32 depth, RwBool bRGB)
{
    RwUInt8 cCur;
    RwInt32 shift;
    RwRGBA *rpPal;
    RwInt32 i = image->width;
    RwInt32 j;
    RwUInt32 switchKey;
    RwUInt8 *cpDestin;
    RwRGBA *rpDestin;

    cpDestin = image->cpPixels + y * image->stride;
    rpDestin = (RwRGBA *)cpDestin;
    rpPal = image->palette;

    switchKey = (depth << 8) | image->depth;
    switch (switchKey)
    {
    case (1 << 8) | 4:
    case (1 << 8) | 8:
        cCur = *cpSpan++;
        shift = 7;
        while (i--)
        {
            *cpDestin++ = (cCur >> shift) & 1;
            if (--shift < 0)
            {
                shift = 7;
                cCur = *cpSpan++;
            }
        }
        break;
    case (4 << 8) | 4:
    case (4 << 8) | 8:
        cCur = *cpSpan++;
        shift = 4;
        while (i--)
        {
            *cpDestin++ = (cCur >> shift) & 15;
            if ((shift -= 4) < 0)
            {
                shift = 4;
                cCur = *cpSpan++;
            }
        }
        break;
    case (8 << 8) | 8:
        memcpy(cpDestin, cpSpan, i);
        break;
    case (1 << 8) | 32:
        cCur = *cpSpan++;
        shift = 7;
        while (i--)
        {
            *rpDestin++ = rpPal[(cCur >> shift) & 1];
            if (--shift < 0)
            {
                shift = 7;
                cCur = *cpSpan++;
            }
        }
        break;
    case (4 << 8) | 32:
        cCur = *cpSpan++;
        shift = 4;
        while (i--)
        {
            *rpDestin++ = rpPal[(cCur >> shift) & 15];
            if ((shift -= 4) < 0)
            {
                shift = 4;
                cCur = *cpSpan++;
            }
        }
        break;
    case (8 << 8) | 32:
        while (i--)
        {
            *rpDestin++ = rpPal[*cpSpan++];
        }
        break;
    case (15 << 8) | 32:
        // 5:5:5 pixels, each channel's 5 bits as the top of a byte
        while (i--)
        {
            j = *(RwUInt16 *)cpSpan;
            cpSpan += 2;

            rpDestin->red = (RwUInt8)((j >> 7) & 0xf8);
            rpDestin->green = (RwUInt8)((j >> 2) & 0xf8);
            rpDestin->blue = (RwUInt8)(j << 3);
            rpDestin->alpha = 0xff;
            rpDestin++;
        }
        break;
    case (16 << 8) | 32:
        // 5:6:5 pixels
        while (i--)
        {
            j = *(RwUInt16 *)cpSpan;
            cpSpan += 2;

            rpDestin->red = (RwUInt8)((j >> 8) & 0xf8);
            rpDestin->green = (RwUInt8)((j >> 3) & 0xfc);
            rpDestin->blue = (RwUInt8)(j << 3);
            rpDestin->alpha = 0xff;
            rpDestin++;
        }
        break;
    case (24 << 8) | 32:
        if (bRGB)
        {
            while (i--)
            {
                rpDestin->red = cpSpan[0];
                rpDestin->green = cpSpan[1];
                rpDestin->blue = cpSpan[2];
                rpDestin->alpha = 0xff;
                rpDestin++;
                cpSpan += 3;
            }
        }
        else
        {
            while (i--)
            {
                rpDestin->blue = cpSpan[0];
                rpDestin->green = cpSpan[1];
                rpDestin->red = cpSpan[2];
                rpDestin->alpha = 0xff;
                rpDestin++;
                cpSpan += 3;
            }
        }
        break;
    case (32 << 8) | 32:
        while (i--)
        {
            rpDestin->red = cpSpan[0];
            rpDestin->green = cpSpan[1];
            rpDestin->blue = cpSpan[2];
            rpDestin->alpha = 0xff;
            rpDestin++;
            cpSpan += 4;
        }
        break;
    default:
        RWERROR((E_RW_INVIMAGEDEPTH));
        return FALSE;
    }

    return TRUE;
}

RwImage *RtBMPImageRead(const RwChar *imageName)
{
    RwStream *stream;

    stream = RwStreamOpen(rwSTREAMFILENAME, rwSTREAMREAD, imageName);
    if (stream)
    {
        RwUInt32 marker;
        RwImage *image;
        RwBmpHeader bhHeader;
        RwUInt8 caClutBuffer[1024];
        RwInt32 position;
        RwInt32 stride;
        RwUInt8 *scanLineBuf;
        RwInt32 nX, y;
        RwUInt32 size;
        RwUInt32 targetDepth;

        if (RwStreamRead(stream, &marker, sizeof(marker)) != sizeof(marker))
        {
            RwStreamClose(stream, NULL);
            return NULL;
        }

        RwMemNative32(&marker, sizeof(marker));

        if ((marker & 0xffff) != BMPMAGIC)
        {
            RwStreamClose(stream, NULL);
            return NULL;
        }

        if (RwStreamRead(stream, &caClutBuffer[2], 14) != 14)
        {
            RwStreamClose(stream, NULL);
            return NULL;
        }

        memcpy(&bhHeader.nFileSize, caClutBuffer, 16);
        position = sizeof(marker) + 14;

        size = bhHeader.nHeadSize - 4;
        if (RwStreamRead(stream, caClutBuffer, size) != size)
        {
            RwStreamClose(stream, NULL);
            return NULL;
        }

        position += size;

        if (bhHeader.nHeadSize == BMPCOREHEADERSIZE)
        {
            bhHeader.width = *(RwInt16 *)&caClutBuffer[0];
            bhHeader.height = *(RwInt16 *)&caClutBuffer[2];
            bhHeader.nPlanes = *(RwInt16 *)&caClutBuffer[4];
            bhHeader.nBitsPixel = *(RwInt16 *)&caClutBuffer[6];
            bhHeader.nCompress = 0;
            bhHeader.nColsUsed = 0;
            bhHeader.nImportantCols = 0;
        }
        else
        {
            memcpy(&bhHeader.width, caClutBuffer, BMPINFOHEADERSIZE - 4);

            if (bhHeader.nCompress == 2)
            {
                RWERROR((E_RW_INVIMAGEFORMAT));
                RwStreamClose(stream, NULL);
                return NULL;
            }
        }

        if (bhHeader.nColsUsed <= 0 || bhHeader.nColsUsed > (1 << bhHeader.nBitsPixel))
        {
            bhHeader.nColsUsed = 1 << bhHeader.nBitsPixel;
        }

        switch (bhHeader.nBitsPixel)
        {
        case 1:
        case 4:
            targetDepth = 4;
            break;
        case 8:
            targetDepth = 8;
            break;
        default:
            targetDepth = 32;
            break;
        }

        image = RwImageCreate(bhHeader.width, bhHeader.height, targetDepth);
        if (!image)
        {
            RwStreamClose(stream, NULL);
            return NULL;
        }

        if (!RwImageAllocatePixels(image))
        {
            RwImageDestroy(image);
            RwStreamClose(stream, NULL);
            return NULL;
        }

        if (bhHeader.nBitsPixel <= 8)
        {
            RwRGBA *rpPal = image->palette;

            if (bhHeader.nHeadSize == BMPCOREHEADERSIZE)
            {
                size = 3 * bhHeader.nColsUsed;
                if (RwStreamRead(stream, caClutBuffer, size) != size)
                {
                    RwStreamClose(stream, NULL);
                    return NULL;
                }

                for (nX = 0; nX < bhHeader.nColsUsed; nX++)
                {
                    rpPal[nX].red = caClutBuffer[nX * 3 + 2];
                    rpPal[nX].green = caClutBuffer[nX * 3 + 1];
                    rpPal[nX].blue = caClutBuffer[nX * 3 + 0];
                    rpPal[nX].alpha = 0xff;
                }
            }
            else if (bhHeader.nHeadSize == BMPINFOHEADERSIZE)
            {
                size = 4 * bhHeader.nColsUsed;
                if (RwStreamRead(stream, caClutBuffer, size) != size)
                {
                    RwStreamClose(stream, NULL);
                    return NULL;
                }

                for (nX = 0; nX < bhHeader.nColsUsed; nX++)
                {
                    rpPal[nX].red = caClutBuffer[nX * 4 + 2];
                    rpPal[nX].green = caClutBuffer[nX * 4 + 1];
                    rpPal[nX].blue = caClutBuffer[nX * 4 + 0];
                    rpPal[nX].alpha = 0xff;
                }
            }
            else
            {
                RWERROR((E_RW_INVIMAGEFORMAT));
                RwStreamClose(stream, NULL);
                return NULL;
            }

            position += size;
        }

        if (!RwStreamSkip(stream, bhHeader.nOffset - position))
        {
            RwImageDestroy(image);
            RwStreamClose(stream, NULL);
            return NULL;
        }

        stride = (bhHeader.nBitsPixel * bhHeader.width + 7) / 8;
        stride = (stride + 3) & ~3;

        scanLineBuf = (RwUInt8 *)RwMalloc(nX = sizeof(RwPixel24) * ((bhHeader.width + 7) & ~7), rwMEMHINTDUR_FUNCTION);
        if (!scanLineBuf)
        {
            RWERROR((E_RW_NOMEM, nX));
            RwImageDestroy(image);
            RwStreamClose(stream, NULL);
            return NULL;
        }

        if (bhHeader.nBitsPixel == 24 || bhHeader.nCompress == 0)
        {
            for (y = 0; y < bhHeader.height; y++)
            {
                if (RwStreamRead(stream, scanLineBuf, stride) != (RwUInt32)stride)
                {
                    RwFree(scanLineBuf);
                    RwImageDestroy(image);
                    RwStreamClose(stream, NULL);
                    return NULL;
                }

                BMPImageSetSpan(image, bhHeader.height - 1 - y, scanLineBuf, bhHeader.nBitsPixel, FALSE);
            }
        }
        else if (bhHeader.nCompress == 1)
        {
            for (y = 0; y < bhHeader.height; y++)
            {
                RwBool bEofLine = FALSE;

                nX = 0;

                while (!bEofLine)
                {
                    RwUInt8 caValues[2];

                    if (RwStreamRead(stream, caValues, 2) != 2)
                    {
                        RwFree(scanLineBuf);
                        RwImageDestroy(image);
                        RwStreamClose(stream, NULL);
                        return NULL;
                    }

                    if (caValues[0])
                    {
                        memset(&scanLineBuf[nX], caValues[1], caValues[0]);
                        nX += caValues[0];
                    }
                    else if (caValues[1] > 2)
                    {
                        size = caValues[1];
                        if (RwStreamRead(stream, &scanLineBuf[nX], size) != size)
                        {
                            RwFree(scanLineBuf);
                            RwImageDestroy(image);
                            RwStreamClose(stream, NULL);
                            return NULL;
                        }

                        nX += caValues[1];

                        if (caValues[1] & 1)
                        {
                            if (RwStreamRead(stream, caValues, 1) != 1)
                            {
                                RwFree(scanLineBuf);
                                RwImageDestroy(image);
                                RwStreamClose(stream, NULL);
                                return NULL;
                            }
                        }
                    }
                    else
                    {
                        switch (caValues[1])
                        {
                        case 0:
                            bEofLine = TRUE;
                            break;
                        case 1:
                            bEofLine = TRUE;
                            y = bhHeader.height - 1;
                            break;
                        default:
                            RwFree(scanLineBuf);
                            RwImageDestroy(image);
                            RwStreamClose(stream, NULL);
                            return NULL;
                        }
                    }
                }

                BMPImageSetSpan(image, bhHeader.height - 1 - y, scanLineBuf, bhHeader.nBitsPixel, TRUE);
            }
        }
        else
        {
            RWERROR((E_RW_INVIMAGEFORMAT));
            RwFree(scanLineBuf);
            RwImageDestroy(image);
            RwStreamClose(stream, NULL);
            return NULL;
        }

        RwFree(scanLineBuf);

        RwStreamClose(stream, NULL);

        return image;
    }

    return NULL;
}

RwImage *RtBMPImageWrite(RwImage *image, const RwChar *imageName)
{
    RwStream *stream;

    stream = RwStreamOpen(rwSTREAMFILENAME, rwSTREAMWRITE, imageName);
    if (stream)
    {
        const RwInt32 category = BMPCATEGORYWINDOWS;
        const RwUInt32 rows = image->height;
        const RwUInt32 cols = image->width;

        BMPEncode(stream, category, cols, rows, image);

        RwStreamClose(stream, NULL);

        return image;
    }

    return NULL;
}
