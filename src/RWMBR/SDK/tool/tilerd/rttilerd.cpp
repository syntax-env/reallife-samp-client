#include "../../include/mbr/rttilerd.h"
#include <string.h>
#include "../../src/baframe.h"
#include "../../src/baimras.h"
#include "../../src/baraster.h"
#include "../../src/plcore/balibtyp.h"
#include "../../src/plcore/bamatrix.h"
#include "../../src/plcore/bastream.h"
#include "../../src/plcore/batypes.h"

// HEADER-TEMP: RenderWare's camera macros, for src/bacamera.h
#define RwCameraGetProjection(_camera) ((_camera)->projectionType)
#define RwCameraGetViewWindow(_camera) (&((_camera)->viewWindow))
#define RwCameraGetViewOffset(_camera) (&((_camera)->viewOffset))

// The tile render type RtTileRender asks for, which RtTileDefaultArchive clips the image to (the name is ours)
#define rtTILERENDERSCALE 1

typedef struct RwSunRasterHeader RwSunRasterHeader;

struct RwSunRasterHeader
{
    RwInt32 magic;
    RwInt32 width;
    RwInt32 height;
    RwInt32 bitsPerPixel;
    RwInt32 imageLength;
    RwInt32 type;
    RwInt32 mapType;
    RwInt32 mapLength;
};

typedef struct RtTileGlobalVars RtTileGlobalVars;

struct RtTileGlobalVars
{
    RwInt32 tileRenderType;
    RwChar *imageFilename;
    RwStream *imageStream;
    RwInt32 imageWidth;
    RwInt32 imageHeight;
    RwInt32 tileWidth;
    RwInt32 tileHeight;
    RwInt32 imageTileX;
    RwInt32 imageTileY;
    RwInt32 imageBufferSize;
    RwInt32 scaleOldWidth;
    RwInt32 scaleOldHeight;
    RwInt32 *imageBuffer;
};

static RtTileGlobalVars *_tkImageTileSetUpGlobals(RtTileGlobalVars *tkGlobals, RwInt32 iWidth, RwInt32 iHeight,
                                                  RwInt32 tWidth, RwInt32 tHeight, void *pData)
{
    RtTileGlobalVars *results;
    RwSunRasterHeader srHeader;
    RwInt32 i, stride;

    results = tkGlobals;

    stride = ((iWidth * 24) + 7) / 8;
    stride = (stride + 1) & ~1;

    srHeader.width = iWidth;
    srHeader.height = iHeight;
    srHeader.bitsPerPixel = 24;
    srHeader.imageLength = stride * iHeight;
    srHeader.type = 1;
    srHeader.mapType = 1;
    srHeader.mapLength = 0;

    // The magic number is set after the loop (line 236 against the swap's 230), already big-endian: its swap is a dead
    // store. npData's block and the swap's caTmp/cTmp are the DWARF's (the swap is one line, 230: a macro,
    // unconfirmed). The loop counts down from the word count: i's location list is =8 =7 =8 (its first value and its
    // first decrement), as here; counting up gives =1 =2 =1. The same code either way
    {
        RwInt32 *npData = (RwInt32 *)&srHeader;

        for (i = sizeof(srHeader) / sizeof(RwInt32); i > 0; i--, npData++)
        {
            RwUInt8 caTmp[4], cTmp;

            *(RwInt32 *)caTmp = *npData;
            cTmp = caTmp[0];
            caTmp[0] = caTmp[3];
            caTmp[3] = cTmp;
            cTmp = caTmp[1];
            caTmp[1] = caTmp[2];
            caTmp[2] = cTmp;
            *npData = *(RwInt32 *)caTmp;
        }
    }

    srHeader.magic = 0x956aa659;  // the Sun raster file magic, 0x59a66a95, byte-swapped

    tkGlobals->imageWidth = iWidth;
    tkGlobals->imageHeight = iHeight;
    tkGlobals->tileWidth = tWidth;
    tkGlobals->tileHeight = tHeight;
    tkGlobals->imageTileX = iWidth / tWidth;
    tkGlobals->imageTileY = iHeight / tHeight;

    tkGlobals->imageFilename = (RwChar *)pData;

    tkGlobals->imageStream = RwStreamOpen(rwSTREAMFILENAME, rwSTREAMWRITE, tkGlobals->imageFilename);

    if (tkGlobals->imageStream)
    {
        RwStreamWrite(tkGlobals->imageStream, &srHeader, sizeof(srHeader));

        tkGlobals->imageBufferSize = tWidth * tHeight * tkGlobals->imageTileX * 3;

        tkGlobals->imageBuffer = (RwInt32 *)RwMalloc(tkGlobals->imageBufferSize, 0);

        // The original clears it with __aeabi_memclr, not memclr4: the pointer has lost RwInt32's alignment
        memset((void *)tkGlobals->imageBuffer, 0, tkGlobals->imageBufferSize);
    }
    else
    {
        tkGlobals->imageBuffer = NULL;
    }

    return results;
}

static RwCamera *_tkTileRender(RwCamera *camera, RwInt32 iWidth, RwInt32 iHeight, RwInt32 tWidth, RwInt32 tHeight,
                               RtTileRenderCallBack renderCallBack, RtTileArchiveCallBack archiveCallBack, void *pData,
                               RwInt32 tileRenderType)
{
    RwCamera *tileCamera, *result;
    RwImage *imageTile;
    RwRaster *camRaster, *camZRaster, *subRaster, *subZRaster;
    RwCameraProjection rwProjection;
    RwFrame *oldFrame, *newFrame;
    RwMatrix *oldLTM, *newMatrix;
    RwV2d oldWindow, newWindow, oldOffset, newOffset;
    RwV2d tmpWindow;
    RwRect tileRect;
    RwInt32 nX, nY, tileScaleX, tileScaleY;
    RwReal imageScaleX, imageScaleY;
    RwReal invTileScaleX, invTileScaleY;
    RwReal imageXProgress, imageYProgress;
    RwReal oldRatio, newRatio;
    const RwV2d *oldView;
    RwInt32 rasWidth, rasHeight;
    RtTileGlobalVars tkGlobals;
    void *usePData;

    result = NULL;
    subRaster = NULL;
    subZRaster = NULL;
    imageTile = NULL;
    newFrame = NULL;

    if ((tHeight <= 0) || (tWidth <= 0) || (iHeight <= 0) || (iWidth <= 0) || (iWidth < tWidth))
        return NULL;

    if ((iHeight < tHeight) || (camera == NULL))
        return NULL;

    if (((iWidth % tWidth) > 0) || ((iHeight % tHeight) > 0))
        return NULL;

    tkGlobals.tileRenderType = tileRenderType;
    tkGlobals.imageStream = NULL;
    tkGlobals.imageBuffer = NULL;

    tileCamera = RwCameraCreate();

    rwProjection = RwCameraGetProjection(camera);

    camRaster = RwCameraGetRaster(camera);
    camZRaster = RwCameraGetZRaster(camera);

    oldFrame = RwCameraGetFrame(camera);
    oldLTM = RwFrameGetLTM(oldFrame);

    oldView = RwCameraGetViewOffset(camera);
    oldOffset.x = oldView->x;
    oldOffset.y = oldView->y;

    oldView = RwCameraGetViewWindow(camera);
    oldWindow.x = oldView->x;
    oldWindow.y = oldView->y;

    // A block the compiler proves taken (#707): the line table has the code from here on one indent deeper (lines 365
    // on, against 343-359) after five lines without code, and the original jump-threads the rasWidth/rasHeight
    // failure past `if (tileCamera)`, which LazyValueInfo only does if RwCameraCreate's call and the first
    // dereference of tileCamera are in different blocks. Its condition can't be recovered from the binary: `camera`
    // (checked above), `tkGlobals.tileRenderType == rtTILERENDERSCALE` and `tkGlobals.imageStream == NULL` give the
    // same code and DWARF; `tileCamera` keeps its test (4 bytes more); the parameter `tileRenderType ==
    // rtTILERENDERSCALE`, `if (1)` and `do { } while (0)` fold before jump threading (other code).
    if (camera)
    {
        tileCamera->beginUpdate = camera->beginUpdate;
        tileCamera->endUpdate = camera->endUpdate;

        RwCameraSetNearClipPlane(tileCamera, RwCameraGetNearClipPlane(camera));

        RwCameraSetFarClipPlane(tileCamera, RwCameraGetFarClipPlane(camera));

        RwCameraSetProjection(tileCamera, rwProjection);

        rasWidth = RwRasterGetWidth(camRaster);
        rasHeight = RwRasterGetHeight(camRaster);

        if ((rasWidth >= tWidth) && (rasHeight >= tHeight))
        {
            tileRect.x = 0;
            tileRect.y = 0;
            tileRect.w = tWidth;
            tileRect.h = tHeight;

            subRaster = RwRasterCreate(0, 0, 0, rwRASTERTYPECAMERA);

            if (subRaster)
            {
                RwRasterSubRaster(subRaster, camRaster, &tileRect);
                RwCameraSetRaster(tileCamera, subRaster);
            }

            subZRaster = RwRasterCreate(0, 0, 0, rwRASTERTYPEZBUFFER);

            if (subRaster)
            {
                RwRasterSubRaster(subZRaster, camZRaster, &tileRect);
                RwCameraSetZRaster(tileCamera, subZRaster);

                imageTile = RwImageCreate(tWidth, tHeight, 32);

                if (imageTile)
                {
                    if (RwImageAllocatePixels(imageTile))
                    {
                        newFrame = RwFrameCreate();

                        if (newFrame)
                        {
                            newMatrix = RwFrameGetMatrix(newFrame);
                            RwMatrixCopy(newMatrix, oldLTM);

                            RwCameraSetFrame(tileCamera, newFrame);

                            tileScaleX = iWidth / tWidth;
                            tileScaleY = iHeight / tHeight;

                            imageScaleX = (RwReal)tileScaleX;
                            imageScaleY = (RwReal)tileScaleY;

                            if (iWidth <= iHeight)
                            {
                                newWindow.x = oldWindow.x / imageScaleX;
                                newWindow.y = newWindow.x * (RwReal)tHeight / (RwReal)tWidth;
                            }
                            else
                            {
                                newWindow.y = oldWindow.y / imageScaleY;
                                newWindow.x = newWindow.y * (RwReal)tWidth / (RwReal)tHeight;
                            }

                            oldRatio = oldWindow.y / oldWindow.x;
                            newRatio = (RwReal)iHeight / (RwReal)iWidth;

                            if (oldRatio > newRatio)
                            {
                                tkGlobals.scaleOldWidth = (RwInt32)((newRatio / oldRatio) * (RwReal)iWidth);
                                tkGlobals.scaleOldHeight = iHeight;
                            }
                            else
                            {
                                tkGlobals.scaleOldWidth = iWidth;
                                tkGlobals.scaleOldHeight = (RwInt32)((oldRatio / newRatio) * (RwReal)iHeight);
                            }

                            RwCameraSetViewWindow(tileCamera, &newWindow);

                            tmpWindow.y = newWindow.y;

                            newWindow.x *= 2.0f;
                            newWindow.y *= 2.0f;

                            if ((archiveCallBack == RtTileDefaultArchive) && pData)
                            {
                                _tkImageTileSetUpGlobals(&tkGlobals, iWidth, iHeight, tWidth, tHeight, pData);
                                usePData = &tkGlobals;
                            }
                            else
                            {
                                usePData = pData;
                            }

                            result = camera;

                            newOffset.y = -(oldWindow.y - (newWindow.y * 0.5f));
                            imageYProgress = oldWindow.y;

                            for (nY = 0; nY < tileScaleY; nY++)
                            {
                                tmpWindow.x = newWindow.x * 0.5f;
                                imageXProgress = oldWindow.x;
                                newOffset.x = oldWindow.x - tmpWindow.x;

                                for (nX = 0; nX < tileScaleX; nX++)
                                {
                                    // Declared in the loop body, not in the `if` below (the DWARF has them on the
                                    // two lines after the `for`): both breaks then leave their scope through one
                                    // shared cleanup block (lifetime.end), and tileScaleX is reloaded before the beq
                                    RwV2d tmpV2d;
                                    RwV3d tmpV3d;

                                    if ((tmpWindow.y > 0.0f) && (tmpWindow.x > 0.0f))
                                    {
                                        RwV3dScale(&tmpV3d, &oldLTM->right, newOffset.x);
                                        RwV3dAdd(&newMatrix->pos, &tmpV3d, &oldLTM->pos);

                                        RwV3dScale(&tmpV3d, &oldLTM->up, -newOffset.y);
                                        RwV3dAdd(&newMatrix->pos, &newMatrix->pos, &tmpV3d);

                                        RwMatrixOptimize(newMatrix, NULL);

                                        if (rwProjection == rwPERSPECTIVE)
                                        {
                                            tmpV2d.x = oldOffset.x + newOffset.x;
                                            tmpV2d.y = oldOffset.y + newOffset.y;

                                            RwCameraSetViewOffset(tileCamera, &tmpV2d);
                                        }

                                        RwFrameUpdateObjects(newFrame);

                                        if (renderCallBack(tileCamera, nX, nY, pData) != tileCamera)
                                        {
                                            result = NULL;
                                            break;
                                        }
                                    }
                                    else
                                    {
                                        nX = tileScaleX;
                                    }

                                    RwImageSetFromRaster(imageTile, subRaster);

                                    if (!archiveCallBack(imageTile, nX, nY, usePData))
                                    {
                                        result = NULL;
                                        break;
                                    }

                                    imageXProgress -= (newWindow.x * 0.5f);
                                    tmpWindow.x = newWindow.x * 0.5f;
                                    tmpWindow.x = (imageXProgress < tmpWindow.x) ? imageXProgress : tmpWindow.x;

                                    newOffset.x -= newWindow.x;
                                }

                                if (!result)
                                    break;

                                imageYProgress -= (newWindow.y * 0.5f);
                                tmpWindow.y = newWindow.y * 0.5f;
                                tmpWindow.y = (imageYProgress < tmpWindow.y) ? imageYProgress : tmpWindow.y;

                                newOffset.y += newWindow.y;
                            }
                        }
                    }
                }
            }
        }
    }

    if (newFrame)
        RwFrameDestroy(newFrame);
    if (imageTile)
        RwImageDestroy(imageTile);
    if (subRaster)
        RwRasterDestroy(subRaster);
    if (subZRaster)
        RwRasterDestroy(subZRaster);
    if (tileCamera)
        RwCameraDestroy(tileCamera);

    if (tkGlobals.imageStream)
        RwStreamClose(tkGlobals.imageStream, NULL);
    if (tkGlobals.imageBuffer)
        RwFree(tkGlobals.imageBuffer);

    return result;
}

RwCamera *RtTileRender(RwCamera *camera, RwInt32 iWidth, RwInt32 iHeight, RwInt32 tWidth, RwInt32 tHeight,
                       RtTileRenderCallBack renderCallBack, RtTileArchiveCallBack archiveCallBack, void *pData)
{
    RwCamera *result;

    result = _tkTileRender(camera, iWidth, iHeight, tWidth, tHeight, renderCallBack, archiveCallBack, pData,
                           rtTILERENDERSCALE);

    return result;
}

RwImage *RtTileDefaultArchive(RwImage *image, RwInt32 x, RwInt32 y, void *pData)
{
    if (pData)
    {
        RwInt32 i, j, iX, iY, inStride, outStride;
        RwChar *in, *out, *outPix;
        RwRGBA *inPix;
        RtTileGlobalVars *tkGlobals = (RtTileGlobalVars *)pData;

        if (x < tkGlobals->imageTileX)
        {
            iY = y * tkGlobals->tileHeight;

            in = (RwChar *)image->cpPixels;
            inStride = image->stride;

            out = (RwChar *)tkGlobals->imageBuffer + x * tkGlobals->tileWidth * 3;
            outStride = tkGlobals->imageWidth * 3;

            for (j = 0; j < tkGlobals->tileHeight; j++)
            {
                iX = x * tkGlobals->tileWidth;
                outPix = out;
                inPix = (RwRGBA *)in;

                for (i = 0; i < tkGlobals->tileWidth; i++)
                {
                    outPix[0] = inPix->blue;
                    outPix[1] = inPix->green;
                    outPix[2] = inPix->red;

                    if (tkGlobals->tileRenderType == rtTILERENDERSCALE)
                    {
                        if (iX > tkGlobals->scaleOldWidth)
                            break;
                    }

                    outPix += 3;
                    inPix++;

                    iX++;
                }

                out += outStride;
                in += inStride;

                if (tkGlobals->tileRenderType == rtTILERENDERSCALE)
                {
                    if (iY > tkGlobals->scaleOldHeight)
                        break;
                }

                iY++;
            }
        }

        if (x >= tkGlobals->imageTileX - 1)
        {
            RwStreamWrite(tkGlobals->imageStream, tkGlobals->imageBuffer, tkGlobals->imageBufferSize);

            memset((void *)tkGlobals->imageBuffer, 0, tkGlobals->imageBufferSize);
        }
    }

    return image;
}
