#include "baintogl.h"
#include "barstate.h"
#include "../common/barwtyp.h"
#include "../../gl2toes2/emuinternal.h"
#include "../../os/mbr/ostypes.h"
#include "../../rq/RenderQueue.h"
#include "../../rq/RQRenderTarget.h"
#include "../../rq/RQTexture.h"
#include "../../src/bacamera.h"
#include "../../src/baframe.h"
#include "../../src/baraster.h"
#include "../../src/batextur.h"
#include "../../src/plcore/badevice.h"
#include "../../src/plcore/baerr.h"
#include "../../src/plcore/bamatrix.h"

// OpenGL constants the emulation takes (not in stubbedgl.h yet)
#define GL_UNSIGNED_BYTE 0x1401
#define GL_RGBA 0x1908
#define GL_DEPTH_BUFFER_BIT 0x00000100
#define GL_STENCIL_BUFFER_BIT 0x00000400
#define GL_COLOR_BUFFER_BIT 0x00004000
#define GL_STENCIL_TEST 0x0B90
#define GL_SCISSOR_TEST 0x0C11

// defined in gl2toes2 (EmuMatrices.cpp, EmuRenderTarget.cpp, EmuBufferReading.cpp)
void emu_glFrustum(GLdouble dleft, GLdouble dright, GLdouble dbottom, GLdouble dtop, GLdouble dzNear, GLdouble dzFar);
void emu_glOrtho(GLdouble dleft, GLdouble dright, GLdouble dbottom, GLdouble dtop, GLdouble dzNear, GLdouble dzFar);
void emu_glViewport(GLint x, GLint y, GLint width, GLint height);
void emu_glClear(GLuint mask);
void emu_glClearColor(GLfloat red, GLfloat green, GLfloat blue, GLfloat alpha);
void emu_glScissor(GLint x, GLint y, GLint width, GLint height);
void emu_glReadPixels(GLint x, GLint y, GLint width, GLint height, GLenum format, GLenum type, GLvoid *pixels);
// defined in bawines2.cpp
RwBool _rwOpenGLSystem(RwInt32 request, void *pOut, void *pInOut, RwInt32 nIn);
RwInt32 _rwOpenGLGetEngineWindowHeight();
RwInt32 _rwOpenGLGetEngineZBufferDepth();
// defined in bautilgl.cpp (and _rwOpenGLNextPowerOf2 further down)
RwBool _rwOpenGLDescribeMipLevel(RwInt32 mipLevel, RwInt32 width, RwInt32 height, RwInt32 bytesPerPixel,
                                 RwInt32 *mipWidth, RwInt32 *mipHeight, RwInt32 *stride);
RwInt32 _rwOpenGLDetermineMaxMipLevel(RwInt32 width, RwInt32 height);
RwUInt32 _rwOpenGLNextPowerOf2(RwUInt32 in);

extern "C"
{
    RwRwDeviceGlobals dgGGlobals;
    RwInt32 RasterExtOffset;
    RQRenderTarget *oldTarget;
    bool keepingCPU;
}

RQTextureFormat GetRQFormatForRaster(RwRaster *raster)
{
    RwRasterFormat format = (RwRasterFormat)(RwRasterGetFormat(raster) & rwRASTERFORMATPIXELFORMATMASK);

    switch (format)
    {
    case rwRASTERFORMAT1555:
        return TF_RGBA_5551;
    case rwRASTERFORMAT565:
        return TF_RGB_565;
    case rwRASTERFORMAT4444:
        return TF_RGBA_4444;
    case rwRASTERFORMATLUM8:
        return TF_RGBA_8888;
    case rwRASTERFORMAT8888:
        return TF_RGBA_8888;
    case rwRASTERFORMAT888:
        return TF_RGB_888;
    default:
        return TF_RGBA_8888;
    }
}

// Its only call (in _rwOpenGLRasterLock, inlined) passes allocatePixels TRUE and allocatePalette FALSE, so the
// palette half (format and requiredPalSize, lines the original has before the pixels) left no code and isn't known
static RwBool OpenGLRasterAllocatePixelsAndPalette(RwRaster *raster, RwBool allocatePixels, RwBool allocatePalette)
{
    RwRasterFormat format = (RwRasterFormat)RwRasterGetFormat(raster);
    RwInt32 requiredPalSize = 0;

    if (allocatePixels)
    {
        if (raster->cpPixels == NULL)
        {
            if ((raster->cType & rwRASTERTYPEMASK) == rwRASTERTYPENORMAL)
            {
                raster->cpPixels = (RwUInt8 *)RwDriverMalloc(_rwOpenGLNextPowerOf2(raster->width) * 4 *
                                                             _rwOpenGLNextPowerOf2(raster->height));
            }
            else
            {
                raster->cpPixels = (RwUInt8 *)RwDriverMalloc(raster->stride * raster->height);
            }

            if (raster->cpPixels == NULL)
            {
                RWERROR((E_RW_NOMEM, raster->stride * raster->height));
                return FALSE;
            }
        }
    }

    return TRUE;
}

RwDevice *_rwDeviceGetHandle()
{
    static RwDevice OpenGLDevice = {1.0f,
                                    _rwOpenGLSystem,
                                    0.0f,
                                    1.0f,
                                    _rwOpenGLSetRenderState,
                                    _rwOpenGLGetRenderState,
                                    NULL,
                                    NULL,
                                    NULL,
                                    NULL,
                                    NULL,
                                    NULL,
                                    NULL,
                                    NULL};

    return &OpenGLDevice;
}

RwBool _rwOpenGLCameraBeginUpdate(void *out, void *cam, RwInt32 in)
{
    RwCamera *camera = (RwCamera *)cam;
    RwRaster *frameBuffer = camera->frameBuffer;
    RwRaster *rasterParent;
    const RwV2d *vw;
    const RwV2d *voffset;
    RwFrame *frame = RwCameraGetFrame(camera);
    RwMatrix *matrix = RwFrameGetLTM(frame);
    RwV3d *right;
    RwV3d *pos;
    RwV3d *up;
    RwReal nearClip = camera->nearPlane;
    RwReal farClip = camera->farPlane;
    // fogDistance, invMat, cop and the cached fog range are unused: the DWARF lists them with no location (the fog
    // setup was compiled out)
    RwReal fogDistance;
    GLfloat m[4][4] = {
        {1.0f, 0.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 0.0f, 1.0f}};
    RwMatrix invMat;
    RwV3d cop;
    static RwReal cachedFogStart;
    static RwReal cachedFogEnd;

    oldTarget = RQRenderTarget::GetSelectedTarget();

    if (dgGGlobals.curCamera != camera)
    {
        _rwGlRasterExt *rasExt = RASTEREXTFROMRASTER(frameBuffer);

        if (rasExt->rt)
        {
            RQRenderTarget::Select(rasExt->rt, false);

            RQRenderTarget::Viewport(0, 0, frameBuffer->width, frameBuffer->height);
        }

        dgGGlobals.curCamera = camera;
    }

    rasterParent = frameBuffer;
    while (rasterParent != rasterParent->parent)
    {
        rasterParent = rasterParent->parent;
    }

    emu_glMatrixMode(GL_PROJECTION);
    emu_glLoadIdentity();

    vw = &camera->viewWindow;
    voffset = &camera->viewOffset;

    if (camera->projectionType == rwPARALLEL)
    {
        GLfloat A = 1.0f / vw->x;
        GLfloat B = 1.0f / vw->y;
        GLfloat C = -2.0f / (farClip - nearClip);
        GLfloat tc = -(farClip + nearClip) / (farClip - nearClip);
        GLfloat alpha = voffset->x;
        GLfloat beta = voffset->y;
        static GLfloat projMat[16] = {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                                      0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f};

        projMat[0] = A;
        projMat[8] = -(A * alpha);
        projMat[5] = B;
        projMat[9] = -(B * beta);
        projMat[10] = C;
        projMat[14] = tc;

        emu_glMultMatrixf(projMat);
    }
    else
    {
        RwReal x, y;
        RwReal xoffset, yoffset;

        xoffset = -voffset->x * nearClip;
        yoffset = -voffset->y * nearClip;
        x = vw->x * nearClip;
        y = vw->y * nearClip;

        emu_glFrustum(-x + xoffset, x + xoffset, -y + yoffset, y + yoffset, nearClip, farClip);
    }

    emu_glMatrixMode(EMU_MATRIXMODE_VIEW);
    emu_glLoadIdentity();

    right = &matrix->right;
    up = &matrix->up;
    pos = &matrix->pos;

    m[0][0] = -right->x;
    m[1][0] = -right->y;
    m[2][0] = -right->z;

    m[0][1] = up->x;
    m[1][1] = up->y;
    m[2][1] = up->z;

    m[0][2] = -matrix->at.x;
    m[1][2] = -matrix->at.y;
    m[2][2] = -matrix->at.z;

    m[3][0] = right->x * pos->x + right->y * pos->y + right->z * pos->z;
    m[3][1] = -(up->x * pos->x + up->y * pos->y + up->z * pos->z);
    m[3][2] = matrix->at.x * pos->x + matrix->at.y * pos->y + matrix->at.z * pos->z;

    emu_glMultMatrixf(&m[0][0]);

    emu_glMatrixMode(GL_MODELVIEW);
    emu_glLoadIdentity();

    return TRUE;
}

RwBool _rwOpenGLCameraEndUpdate(void *out, void *cameraIn, RwInt32 in)
{
    RwCamera *camera = (RwCamera *)cameraIn;
    RwRaster *camRaster;  // unused (no location in the DWARF)

    dgGGlobals.curCamera = NULL;

    RQRenderTarget::Select(oldTarget, false);

    return TRUE;
}

RwBool _rwOpenGLCameraClear(void *inOut, void *in, RwInt32 nIn)
{
    RwCamera *camera = (RwCamera *)inOut;
    RwRaster *camRaster = camera->frameBuffer;
    RwRaster *rasParent;
    RwBool clearSubRect;
    GLbitfield clearType;
    RwBool stencilOn, depthWriteOn;
    RwCamera *oldCamera = dgGGlobals.curCamera;
    RQRenderTarget *prevTarget = RQRenderTarget::GetSelectedTarget();

    if (oldCamera != camera)
    {
        _rwGlRasterExt *rasExt = RASTEREXTFROMRASTER(camRaster);

        if (rasExt->rt)
        {
            RQRenderTarget::Select(rasExt->rt, false);
        }

        dgGGlobals.curCamera = camera;
    }

    if (nIn & rwCAMERACLEARIMAGE)
    {
        RwRGBA *col = (RwRGBA *)in;

        emu_glClearColor((RwReal)col->red * (1.0f / 255.0f), (RwReal)col->green * (1.0f / 255.0f),
                         (RwReal)col->blue * (1.0f / 255.0f), (RwReal)col->alpha * (1.0f / 255.0f));
    }

    clearType =
        ((nIn & rwCAMERACLEARIMAGE) ? GL_COLOR_BUFFER_BIT : 0) | ((nIn & rwCAMERACLEARZ) ? GL_DEPTH_BUFFER_BIT : 0);

    if (nIn & rwCAMERACLEARSTENCIL)
    {
        clearType |= GL_STENCIL_BUFFER_BIT;
    }

    rasParent = camRaster;
    while (rasParent != rasParent->parent)
    {
        rasParent = rasParent->parent;
    }

    if ((rasParent->width == camRaster->width) && (rasParent->height == camRaster->height) &&
        (rasParent->nOffsetX == camRaster->nOffsetX) && (rasParent->nOffsetY == camRaster->nOffsetY))
    {
        clearSubRect = FALSE;
    }
    else
    {
        emu_glEnable(GL_SCISSOR_TEST);
        emu_glScissor(camRaster->nOffsetX, _rwOpenGLGetEngineWindowHeight() - camRaster->nOffsetY - camRaster->height,
                      camRaster->width, camRaster->height);
        clearSubRect = TRUE;
    }

    _rwOpenGLGetRenderState(rwRENDERSTATESTENCILENABLE, &stencilOn);
    _rwOpenGLGetRenderState(rwRENDERSTATEZWRITEENABLE, &depthWriteOn);

    if (nIn & rwCAMERACLEARSTENCIL)
    {
        if (stencilOn)
        {
            emu_glDisable(GL_STENCIL_TEST);
        }
    }

    if ((nIn & rwCAMERACLEARZ) && !depthWriteOn)
    {
        renderQueue->QueueCommand(rqEnableDepthWrite);
        {
            const unsigned int send = 1;
            renderQueue->QueueData(&send, sizeof(send));
        }
        renderQueue->ApplyQueued();

        emu_glClear(clearType);

        renderQueue->QueueCommand(rqEnableDepthWrite);
        {
            const unsigned int send = 0;
            renderQueue->QueueData(&send, sizeof(send));
        }
        renderQueue->ApplyQueued();
    }
    else
    {
        emu_glClear(clearType);
    }

    if (nIn & rwCAMERACLEARSTENCIL)
    {
        if (stencilOn)
        {
            emu_glEnable(GL_STENCIL_TEST);
        }
    }

    if (clearSubRect == TRUE)
    {
        emu_glDisable(GL_SCISSOR_TEST);
    }

    dgGGlobals.curCamera = oldCamera;
    RQRenderTarget::Select(prevTarget, false);

    return TRUE;
}

RwBool _rwOpenGLRasterLock(void *pPixels, void *rasterIn, RwInt32 accessMode)
{
    RwUInt8 **cppPixels = (RwUInt8 **)pPixels;
    RwRaster *raster = (RwRaster *)rasterIn;
    RwRaster *rasterParent;
    RwUInt8 mipLevel;

    rasterParent = raster;
    while (rasterParent != rasterParent->parent)
    {
        rasterParent = rasterParent->parent;
    }

    // RwRasterLock passes the mip level in the lock mode's second byte
    mipLevel = (RwUInt8)((accessMode & 0xFF00) >> 8);

    switch (raster->cType & rwRASTERTYPEMASK)
    {
    case rwRASTERTYPECAMERA:
        if ((!raster->cpPixels) && (mipLevel == 0))
        {
            _rwGlRasterExt *rasParentExt = RASTEREXTFROMRASTER(rasterParent);

            if (rasterParent->cpPixels == NULL)
            {
                RwInt32 y;
                RwUInt8 *dstPixels;

                // size_t: the sign extensions come before the multiply, and arm64 loads stride first
                rasterParent->cpPixels = (RwUInt8 *)RwDriverMalloc((size_t)rasterParent->stride * rasterParent->height);

                dstPixels = rasterParent->cpPixels;
                for (y = rasterParent->height - 1; y >= 0; y--)
                {
                    emu_glReadPixels(0, y, rasterParent->width, 1, GL_RGBA, GL_UNSIGNED_BYTE, dstPixels);

                    dstPixels += rasterParent->stride;
                }
            }

            rasParentExt->lockRefCount++;

            if (accessMode & rwRASTERLOCKREAD)
            {
                raster->privateFlags |= rwRASTERPIXELLOCKEDREAD;
            }

            if (accessMode & rwRASTERLOCKWRITE)
            {
                raster->privateFlags |= rwRASTERPIXELLOCKEDWRITE;
            }

            raster->cpPixels =
                rasterParent->cpPixels + (raster->nOffsetY * raster->stride) + (raster->nOffsetX * (raster->depth / 8));

            *cppPixels = raster->cpPixels;

            return TRUE;
        }
        break;

    case rwRASTERTYPENORMAL:
    case rwRASTERTYPETEXTURE:
    case rwRASTERTYPECAMERATEXTURE:
        if ((raster->parent == raster) && (raster->cpPixels == NULL))
        {
            _rwGlRasterExt *rasExt;
            RwRasterFormat format;
            RwInt32 bytesPerPixel;

            format = (RwRasterFormat)RwRasterGetFormat(raster);

            if (format & (rwRASTERFORMATPAL4 | rwRASTERFORMATPAL8))
            {
                bytesPerPixel = 1;
            }
            else
            {
                switch (format & rwRASTERFORMATPIXELFORMATMASK)
                {
                case rwRASTERFORMAT8888:
                    bytesPerPixel = 4;
                    break;
                case rwRASTERFORMAT1555:
                case rwRASTERFORMAT565:
                case rwRASTERFORMAT4444:
                    bytesPerPixel = 2;
                    break;
                case rwRASTERFORMAT888:
                    bytesPerPixel = 3;
                    break;
                default:
                    RWERROR((E_RW_INVRASTERFORMAT));
                    return FALSE;
                }
            }

            raster->originalWidth = raster->width;
            raster->originalHeight = raster->height;
            RwUInt32 originalStride = raster->stride;

            if (!_rwOpenGLDescribeMipLevel(mipLevel, raster->width, raster->height, bytesPerPixel, &raster->width,
                                           &raster->height, &raster->stride))
            {
                RWERROR((E_RW_INVRASTERMIPLEVEL));
                return FALSE;
            }

            if (!OpenGLRasterAllocatePixelsAndPalette(raster, TRUE, FALSE))
            {
                raster->width = raster->originalWidth;
                raster->height = raster->originalHeight;
                return FALSE;
            }
        }

        if (raster->cpPixels == NULL)
        {
            return TRUE;
        }

        raster->originalWidth = raster->width;
        raster->originalHeight = raster->height;

        if (accessMode & rwRASTERLOCKREAD)
        {
            raster->privateFlags |= rwRASTERPIXELLOCKEDREAD;
        }

        if (accessMode & rwRASTERLOCKWRITE)
        {
            raster->privateFlags |= rwRASTERPIXELLOCKEDWRITE;
        }

        *cppPixels = raster->cpPixels;

        return TRUE;

    default:
        break;
    }

    return FALSE;
}

RwBool _rwOpenGLRasterUnlock(void *inOut, void *ras, RwInt32 flags)
{
    RwRaster *raster = (RwRaster *)ras;
    RwRaster *rasterParent;

    rasterParent = raster;
    while (rasterParent != rasterParent->parent)
    {
        rasterParent = rasterParent->parent;
    }

    switch (raster->cType & rwRASTERTYPEMASK)
    {
    case rwRASTERTYPECAMERA:
        if ((rasterParent->cpPixels != NULL) && (raster->cpPixels != NULL))
        {
            RwInt32 winHeight = _rwOpenGLGetEngineWindowHeight();
            // unused, as is winHeight's value: the DWARF lists them with no location (the write-back of the pixels
            // to the frame buffer was compiled out)
            RwInt32 starty;
            RwInt32 endy;
            RwUInt8 *srcPixels;
            _rwGlRasterExt *rasParentExt = RASTEREXTFROMRASTER(rasterParent);

            emu_glViewport(0, 0, rasterParent->width, rasterParent->height);

            emu_glMatrixMode(GL_PROJECTION);
            emu_glLoadIdentity();
            emu_glOrtho(0.0, (GLdouble)rasterParent->width, 0.0, (GLdouble)rasterParent->height, -1.0, 1.0);

            emu_glMatrixMode(EMU_MATRIXMODE_VIEW);
            emu_glLoadIdentity();

            emu_glMatrixMode(GL_MODELVIEW);
            emu_glLoadIdentity();

            if (raster != rasterParent)
            {
                raster->cpPixels = NULL;
            }

            if (--rasParentExt->lockRefCount == 0)
            {
                RwDriverFree(rasterParent->cpPixels);
                rasterParent->cpPixels = NULL;
            }

            raster->privateFlags &= ~(rwRASTERPIXELLOCKEDREAD | rwRASTERPIXELLOCKEDWRITE);
        }
        return TRUE;

    case rwRASTERTYPENORMAL:
    case rwRASTERTYPETEXTURE:
    case rwRASTERTYPECAMERATEXTURE:
        if ((raster->parent == raster) && (raster->cpPixels != NULL))
        {
            _rwGlRasterExt *rasExt = RASTEREXTFROMRASTER(raster);

            if (raster->privateFlags & rwRASTERPIXELLOCKEDWRITE)
            {
                RQTextureFormat f = GetRQFormatForRaster(raster);
                bool makeMips =
                    (RwRasterGetFormat(raster) & rwRASTERFORMATAUTOMIPMAP) && (f == TF_RGBA_8888 || f == TF_RGB_888);

                if ((rasExt->tex == NULL) || (rasExt->tex->GetFormat() != f))
                {
                    rasExt->tex = RQTexture::Create(f, raster->width, raster->height, makeMips);
                    rasExt->tex->SetWrap(WM_Repeat, WM_Repeat);
                }

                rasExt->tex->UploadMip(0, raster->cpPixels);

                if (makeMips == true)
                {
                    int nextWidth = raster->width;
                    int nextHeight = raster->height;
                    int curlevel = 0;

                    while (nextWidth + nextHeight > 2)
                    {
                        unsigned int lastWidth = nextWidth;

                        nextWidth = (nextWidth >> 1) ? (nextWidth >> 1) : 1;
                        nextHeight = (nextHeight >> 1) ? (nextHeight >> 1) : 1;

                        curlevel++;

                        if (rasExt->tex->GetNumComponents() == 4)
                        {
                            RwRGBA *data = (RwRGBA *)raster->cpPixels;

                            for (int y = 0; y < nextHeight; y++)
                            {
                                for (int x = 0; x < nextWidth; x++)
                                {
                                    const int srcPixel = (y * 2) * lastWidth + x * 2;
                                    RwUInt32 newColor;

                                    newColor =
                                        ((data[srcPixel].red + data[srcPixel + 1].red + data[srcPixel + lastWidth].red +
                                          data[srcPixel + lastWidth + 1].red) >>
                                         2) |
                                        (((data[srcPixel].green + data[srcPixel + 1].green +
                                           data[srcPixel + lastWidth].green + data[srcPixel + lastWidth + 1].green) >>
                                          2)
                                         << 8) |
                                        (((data[srcPixel].blue + data[srcPixel + 1].blue +
                                           data[srcPixel + lastWidth].blue + data[srcPixel + lastWidth + 1].blue) >>
                                          2)
                                         << 16) |
                                        (((data[srcPixel].alpha + data[srcPixel + 1].alpha +
                                           data[srcPixel + lastWidth].alpha + data[srcPixel + lastWidth + 1].alpha) >>
                                          2)
                                         << 24);

                                    ((RwUInt32 *)raster->cpPixels)[y * nextWidth + x] = newColor;
                                }
                            }
                        }
                        else
                        {
                            RwUInt8 *data = raster->cpPixels;
                            int stride = lastWidth * 3;

                            for (int y = 0; y < nextHeight; y++)
                            {
                                for (int x = 0; x < nextWidth; x++)
                                {
                                    const int srcPixel = ((y * 2) * lastWidth + x * 2) * 3;
                                    RwUInt32 newColor;

                                    newColor = ((data[srcPixel + 0] + data[srcPixel + 3] + data[srcPixel + stride + 0] +
                                                 data[srcPixel + stride + 3]) >>
                                                2) |
                                               (((data[srcPixel + 1] + data[srcPixel + 4] +
                                                  data[srcPixel + stride + 1] + data[srcPixel + stride + 4]) >>
                                                 2)
                                                << 8) |
                                               (((data[srcPixel + 2] + data[srcPixel + 5] +
                                                  data[srcPixel + stride + 2] + data[srcPixel + stride + 5]) >>
                                                 2)
                                                << 16);

                                    data[(y * nextWidth + x) * 3] = newColor & 0xFF;
                                    data[(y * nextWidth + x) * 3 + 1] = (newColor & 0xFF00) >> 8;
                                    data[(y * nextWidth + x) * 3 + 2] = (newColor & 0xFF0000) >> 16;
                                }
                            }
                        }

                        rasExt->tex->UploadMip(curlevel, raster->cpPixels);
                    }
                }

                if ((raster->cpPixels != NULL) && !(raster->privateFlags & rwRASTERMAINTAINCPU))
                {
                    RwDriverFree(raster->cpPixels);
                    raster->cpPixels = NULL;
                }
            }

            raster->privateFlags &= ~(rwRASTERPIXELLOCKEDREAD | rwRASTERPIXELLOCKEDWRITE);
            raster->width = raster->originalWidth;
            raster->height = raster->originalHeight;
        }
        return TRUE;

    default:
        break;
    }

    return FALSE;
}

RwBool _rwOpenGLRasterLockPalette(void *pPalette, void *rasterIn, RwInt32 accessMode)
{
    return FALSE;
}

RwBool _rwOpenGLRasterUnlockPalette(void *inOut, void *ras, RwInt32 flags)
{
    return TRUE;
}

RwBool _rwOpenGLRasterGetMipLevels(void *pOut, void *pInOut, RwInt32 nI)
{
    RwRaster *raster = (RwRaster *)pInOut;
    RwInt32 *numMipLevels = (RwInt32 *)pOut;

    *numMipLevels = _rwOpenGLDetermineMaxMipLevel(raster->width, raster->height);

    return TRUE;
}

RwBool _rwOpenGLGetRasterFormat(void *inOut, void *ras, RwInt32 flags)
{
    RwRaster *raster = (RwRaster *)ras;
    RwInt32 format = flags & rwRASTERFORMATMASK;

    raster->cType = (RwUInt8)(flags & rwRASTERTYPEMASK);
    raster->cFlags = (RwUInt8)(flags & ~rwRASTERTYPEMASK);

    switch (raster->cType)
    {
    case rwRASTERTYPETEXTURE:
        if (!(flags & rwRASTERFORMATPIXELFORMATMASK))
        {
            format |= rwRASTERFORMAT8888;
            raster->depth = 32;
        }
        else
        {
            if (flags & rwRASTERFORMAT888)
            {
                raster->depth = 24;
            }
            else if (flags & rwRASTERFORMAT8888)
            {
                raster->depth = 32;
            }
            else
            {
                RWERROR((E_RW_INVRASTERFORMAT));
                return FALSE;
            }
        }
        break;

    // Two identical cases, not one with three labels (the original's lines leave about 50 for them between the
    // texture case's 1052 and the z-buffer case's 1106). Their copies of the format = 8888 block are only tail-merged
    // inside block placement, which then redoes the layout and leaves the z-buffer test's branch as bne to the error
    // (one case gives beq to the 16 block). Which labels go in which copy is unconfirmed: every split matches
    case rwRASTERTYPECAMERATEXTURE:
        if (format == rwRASTERFORMATDEFAULT)
        {
            format = rwRASTERFORMAT8888;
        }
        else if (format != rwRASTERFORMAT8888)
        {
            RWERROR((E_RW_INVRASTERFORMAT));
            return FALSE;
        }
        raster->depth = 32;
        break;

    case rwRASTERTYPENORMAL:
    case rwRASTERTYPECAMERA:
        if (format == rwRASTERFORMATDEFAULT)
        {
            format = rwRASTERFORMAT8888;
        }
        else if (format != rwRASTERFORMAT8888)
        {
            RWERROR((E_RW_INVRASTERFORMAT));
            return FALSE;
        }
        raster->depth = 32;
        break;

    case rwRASTERTYPEZBUFFER:
    {
        RwInt32 zdepth = _rwOpenGLGetEngineZBufferDepth();

        if (format == rwRASTERFORMATDEFAULT)
        {
            switch (zdepth)
            {
            case 16:
                format = rwRASTERFORMAT16;
                break;
            case 24:
                format = rwRASTERFORMAT24;
                break;
            case 32:
                format = rwRASTERFORMAT32;
                break;
            default:
                RWERROR((E_RW_INVRASTERFORMAT));
                return FALSE;
            }
        }
        else
        {
            // 1123's && at column 52 fits this spelling here (the original's case bodies sit 4 columns further right)
            if (!((format == rwRASTERFORMAT16) && (zdepth == 16)))
            {
                RWERROR((E_RW_INVRASTERFORMAT));
                return FALSE;
            }
        }

        raster->depth = zdepth;
        break;
    }

    default:
        break;
    }

    raster->cFormat = (RwUInt8)(format >> 8);

    return TRUE;
}

RwUInt32 _rwOpenGLNextPowerOf2(RwUInt32 in)
{
    in--;
    in |= in >> 16;
    in |= in >> 8;
    in |= in >> 4;
    in |= in >> 2;
    in |= in >> 1;
    in++;

    return in;
}

void RwRasterSetKeepCPU(bool keep)
{
    keepingCPU = keep;
}

RwBool _rwOpenGLRasterCreate(void *inOut, void *ras, RwInt32 flags)
{
    RwRaster *raster = (RwRaster *)ras;
    _rwGlRasterExt *rasExt = RASTEREXTFROMRASTER(raster);
    RwRasterFormat format;

    if (!_rwOpenGLGetRasterFormat(inOut, ras, flags))
    {
        return FALSE;
    }

    format = (RwRasterFormat)RwRasterGetFormat(raster);

    rasExt->rt = NULL;
    raster->cpPixels = NULL;
    rasExt->tex = NULL;
    rasExt->dxtFormat = 0;
    rasExt->cube = 0;
    rasExt->addressModeU = rwTEXTUREADDRESSNATEXTUREADDRESS;
    rasExt->addressModeV = rwTEXTUREADDRESSNATEXTUREADDRESS;
    rasExt->filterMode = rwFILTERNAFILTERMODE;
    rasExt->lockRefCount = 0;

    if ((raster->width != 0) && (raster->height != 0))
    {
        switch (raster->cType)
        {
        case rwRASTERTYPECAMERA:
            raster->depth = 32;
            raster->stride = raster->width * 4;
            break;

        case rwRASTERTYPECAMERATEXTURE:
            rasExt->rt = RQRenderTarget::Create(raster->width, raster->height, TCT_RGB_565, TDT_LowAcc);
            rasExt->tex = rasExt->rt->GetTexture();
            // fall through
        case rwRASTERTYPENORMAL:
        case rwRASTERTYPETEXTURE:
            switch (format & rwRASTERFORMATPIXELFORMATMASK)
            {
            case rwRASTERFORMAT1555:
                raster->depth = 16;
                raster->stride = raster->width * 2;
                break;

            case rwRASTERFORMAT565:
                raster->depth = 16;
                raster->stride = raster->width * 2;
                break;

            case rwRASTERFORMAT4444:
                raster->depth = 16;
                raster->stride = raster->width * 2;
                break;

            case rwRASTERFORMAT8888:
                raster->depth = 32;
                raster->stride =
                    (format & (rwRASTERFORMATPAL4 | rwRASTERFORMATPAL8)) == 0 ? raster->width * 4 : raster->width;
                break;

            case rwRASTERFORMAT888:
                raster->depth = 24;
                raster->stride =
                    (format & (rwRASTERFORMATPAL4 | rwRASTERFORMATPAL8)) == 0 ? raster->width * 3 : raster->width;
                break;

            default:
                RWERROR((E_RW_INVRASTERFORMAT));
                return FALSE;
            }
            break;

        default:
            break;
        }
    }
    else
    {
        raster->cFlags = rwRASTERDONTALLOCATE;
        raster->stride = raster->width * 4;
        if (raster->depth == 0)
        {
            raster->depth = 32;
        }
    }

    if (keepingCPU)
    {
        raster->privateFlags |= rwRASTERMAINTAINCPU;
    }

    return TRUE;
}

RwBool _rwOpenGLRasterDestroy(void *inOut, void *ras, RwInt32 flags)
{
    _rwGlRasterExt *rasExt;
    RwRaster *raster = (RwRaster *)ras;
    RwRaster *boundRaster;

    rasExt = RASTEREXTFROMRASTER(raster);

    _rwOpenGLGetRenderState(rwRENDERSTATETEXTURERASTER, &boundRaster);
    if (boundRaster == raster)
    {
        _rwOpenGLSetRenderState(rwRENDERSTATETEXTURERASTER, NULL);
    }

    if ((raster->cType == rwRASTERTYPECAMERATEXTURE) && (rasExt->rt != NULL))
    {
        RQRenderTarget::Delete(rasExt->rt);
    }
    else if (rasExt->tex != NULL)
    {
        RQTexture::Delete(rasExt->tex);
        rasExt->tex = NULL;
    }

    if (raster->parent == raster)
    {
        if (raster->cpPixels)
        {
            RwDriverFree(raster->cpPixels);
        }

        if (raster->palette)
        {
            RwDriverFree(raster->palette);
        }
    }

    return TRUE;
}

RwBool _rwOpenGLTextureSetRaster(void *inOut, void *ras, RwInt32 flags)
{
    RwTexture *tex = (RwTexture *)inOut;
    RwRaster *rpRas = (RwRaster *)ras;

    tex->raster = rpRas;

    return TRUE;
}

RwBool _rwOpenGLRasterSubRaster(void *subRas, void *rasIn, RwInt32 nIn)
{
    RwRaster *subRaster = (RwRaster *)subRas;
    RwRaster *rasterIn = (RwRaster *)rasIn;

    subRaster->stride = rasterIn->stride;
    subRaster->depth = rasterIn->depth;
    subRaster->cType = rasterIn->cType;
    subRaster->cFormat = rasterIn->cFormat;

    if ((subRaster->cType == rwRASTERTYPENORMAL) || (subRaster->cType == rwRASTERTYPETEXTURE))
    {
        RwRasterLock(subRaster, 0, rwRASTERLOCKWRITE);
        RwRasterUnlock(subRaster);
    }

    return TRUE;
}

RwBool _rwOpenGLOpen()
{
    return TRUE;
}

void _rwOpenGLClose()
{
}
