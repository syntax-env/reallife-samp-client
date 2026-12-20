#pragma once

#include "../os/mbr/ostypes.h"
#include "plcore/bacolor.h"
#include "plcore/bamemory.h"
#include "plcore/bastream.h"
#include "plcore/batkreg.h"

enum RwImageFlag
{
    rwNAIMAGEFLAG,
    rwIMAGEALLOCATED,
    rwIMAGEGAMMACORRECTED,
    rwIMAGEFLAGFORCEENUMSIZEINT = 2147483647,
};

typedef struct RwImage RwImage;

struct RwImage
{
    RwInt32 flags;
    RwInt32 width;
    RwInt32 height;
    RwInt32 depth;
    RwInt32 stride;
    RwUInt8 *cpPixels;
    RwRGBA *palette;
};

#define RwImageGetWidth(_image) ((_image)->width)
#define RwImageGetHeight(_image) ((_image)->height)
#define RwImageGetDepth(_image) ((_image)->depth)
#define RwImageSetStride(_image, _stride) ((_image)->stride = (_stride), (_image))
#define RwImageSetPixels(_image, _pixels) ((_image)->cpPixels = (_pixels), (_image))

typedef RwImage *(*RwImageCallBackRead)(const RwChar *);

typedef RwImage *(*RwImageCallBackWrite)(RwImage *, const RwChar *);

typedef struct rwImageFormat rwImageFormat;

struct rwImageFormat
{
    RwChar lcExtension[20];
    RwChar ucExtension[20];
    RwImageCallBackRead readImage;
    RwImageCallBackWrite writeImage;
    rwImageFormat *nextFormat;
};

typedef struct rwImageGlobals rwImageGlobals;

struct rwImageGlobals
{
    RwFreeList *imageFreeList;
    RwChar *imagePath;
    RwInt32 imagePathSize;
    RwUInt8 gammaTable[256];
    RwUInt8 invGammaTable[256];
    RwReal gammaVal;
    RwUInt8 *scratchMem;
    RwInt32 scratchMemSize;
    RwFreeList *imageFormatFreeList;
    rwImageFormat *imageFormats;
};

// functions (defined in baimage.cpp)
struct __rwImage;
struct _imageReadData;

typedef RwChar *rwPathCallBack(RwChar *, void *);

typedef struct _imageReadData imageReadData;

struct _imageReadData
{
    RwImageCallBackRead readImage;
    RwImage *image;
};

typedef struct __rwImage _rwImage;

struct __rwImage
{
    RwInt32 width;
    RwInt32 height;
    RwInt32 depth;
    RwInt32 stride;
};

// static RwPluginRegistry imageTKList;

// static RwInt32 _rwImageFreeListBlockSize;

// static RwInt32 _rwImageFreeListPreallocBlocks;

// static RwFreeList _rwImageFreeList;

void RwImageSetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc);

// static RwInt32 _rwImageFormatFreeListPreallocBlocks;

// static RwFreeList _rwImageFormatFreeList;

void RwImageFormatSetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc);

void *_rwImageOpen(void *instance, RwInt32 offset, RwInt32 size);

void *_rwImageClose(void *instance, RwInt32 offset, RwInt32 size);

static RwUInt8 *ImageGetScratchMem(RwInt32 size);

void _rwImageGammaUnCorrectArrayOfRGBA(RwRGBA *rgbaOut, RwRGBA *rgbaIn, RwInt32 numEls);

void _rwImageGammaCorrectArrayOfRGBA(RwRGBA *rgbaOut, RwRGBA *rgbaIn, RwInt32 numEls);

RwImage *RwImageCreate(RwInt32 width, RwInt32 height, RwInt32 depth);

RwBool RwImageDestroy(RwImage *image);

RwImage *RwImageAllocatePixels(RwImage *image);

RwImage *RwImageFreePixels(RwImage *image);

RwImage *RwImageResize(RwImage *image, RwInt32 width, RwInt32 height);

RwImage *RwImageMakeMask(RwImage *image);

RwImage *RwImageApplyMask(RwImage *image, const RwImage *mask);

const RwChar *RwImageSetPath(const RwChar *path);

RwChar *RwImageGetPath();

void _rwImageSwapPath(RwChar **path, RwInt32 *size);

static const RwChar *ImagePathForAllFullNames(const RwChar *filename, RwInt32 extraBytes, rwPathCallBack *callBack,
                                              void *data);

static RwChar *ImageAttempRead(RwChar *pathname, void *data);

RwImage *RwImageRead(const RwChar *imageName);

static RwChar *ImageDetermineExtender(RwChar *pathname, void *data);

const RwChar *RwImageFindFileType(const RwChar *imageName);

RwBool RwImageRegisterImageFormat(const RwChar *extension, RwImageCallBackRead imageRead,
                                  RwImageCallBackWrite imageWrite);

RwImage *RwImageWrite(RwImage *image, const RwChar *imageName);

RwImage *RwImageReadMaskedImage(const RwChar *imageName, const RwChar *maskName);

RwUInt32 RwRGBAToPixel(RwRGBA *rgbIn, RwInt32 rasterFormat);

RwRGBA *RwRGBASetFromPixel(RwRGBA *rgbOut, RwUInt32 pixelValue, RwInt32 rasterFormat);

static RwBool ImageStraightCopy(RwImage *ipDestin, const RwImage *ipSource);

static RwBool ImageConvertDepth(RwImage *ipDestin, const RwImage *ipSource);

RwImage *RwImageCopy(RwImage *destImage, const RwImage *sourceImage);

RwInt32 RwImageRegisterPlugin(RwInt32 size, RwUInt32 pluginID, RwPluginObjectConstructor constructCB,
                              RwPluginObjectDestructor destructCB, RwPluginObjectCopy copyCB);

RwInt32 RwImageGetPluginOffset(RwUInt32 pluginID);

RwBool RwImageValidatePlugins(const RwImage *image);

RwInt32 RwImageStreamGetSize(const RwImage *image);

RwImage *RwImageStreamRead(RwStream *stream);

const RwImage *RwImageStreamWrite(const RwImage *image, RwStream *stream);

RwRGBA *RwRGBAGammaCorrect(RwRGBA *rgb);

RwImage *RwImageGammaCorrect(RwImage *image);

RwReal RwImageGetGamma();

RwBool RwImageSetGamma(RwReal gammaValue);
