#include <setjmp.h>
#include <stddef.h>
#include "rtpng.h"
#include "../../src/plcore/baerr.h"
#include "../../src/plcore/balibtyp.h"
#include "../../src/plcore/bastream.h"

// libpng 1.6.34 is built from upstream (docs/third-party.md), so its headers (lpng1012/png.h, pngconf.h and the private
// pngstruct.h for io_ptr) aren't under src/: the declarations this file uses, with the DWARF's names
extern "C"
{
    typedef unsigned char png_byte;
    typedef unsigned short png_uint_16;
    typedef unsigned int png_uint_32;
    typedef size_t png_size_t;
    typedef void *png_voidp;
    typedef png_byte *png_bytep;
    typedef png_byte **png_bytepp;
    typedef const char *png_const_charp;

    struct png_struct_def
    {
#if defined(__aarch64__) || defined(__x86_64__)
        png_byte pad[0x140];
#else
        png_byte pad[0x120];
#endif
        png_voidp io_ptr;
    };
    typedef struct png_struct_def png_struct;
    typedef png_struct *png_structp;
    typedef png_struct **png_structpp;

    struct png_info_def;
    typedef struct png_info_def png_info;
    typedef png_info *png_infop;
    typedef png_info **png_infopp;

    struct png_color_struct
    {
        png_byte red;
        png_byte green;
        png_byte blue;
    };
    typedef struct png_color_struct png_color;
    typedef png_color *png_colorp;

    struct png_color_16_struct
    {
        png_byte index;
        png_uint_16 red;
        png_uint_16 green;
        png_uint_16 blue;
        png_uint_16 gray;
    };
    typedef struct png_color_16_struct png_color_16;
    typedef png_color_16 *png_color_16p;

    typedef void (*png_error_ptr)(png_structp, png_const_charp);
    typedef void (*png_rw_ptr)(png_structp, png_bytep, png_size_t);
    typedef void (*png_flush_ptr)(png_structp);
    typedef png_voidp (*png_malloc_ptr)(png_structp, png_size_t);
    typedef void (*png_free_ptr)(png_structp, png_voidp);
#ifdef GTASA_WINDOWS
    typedef void (*png_longjmp_ptr)(_JBTYPE *, int);
#else
    typedef void (*png_longjmp_ptr)(long int *, int);
#endif

    png_structp png_create_read_struct_2(png_const_charp user_png_ver, png_voidp error_ptr, png_error_ptr error_fn,
                                         png_error_ptr warn_fn, png_voidp mem_ptr, png_malloc_ptr malloc_fn,
                                         png_free_ptr free_fn);
    png_structp png_create_write_struct_2(png_const_charp user_png_ver, png_voidp error_ptr, png_error_ptr error_fn,
                                          png_error_ptr warn_fn, png_voidp mem_ptr, png_malloc_ptr malloc_fn,
                                          png_free_ptr free_fn);
    png_infop png_create_info_struct(png_structp png_ptr);
    void png_destroy_read_struct(png_structpp png_ptr_ptr, png_infopp info_ptr_ptr, png_infopp end_info_ptr_ptr);
    void png_destroy_write_struct(png_structpp png_ptr_ptr, png_infopp info_ptr_ptr);
    jmp_buf *png_set_longjmp_fn(png_structp png_ptr, png_longjmp_ptr longjmp_fn, size_t jmp_buf_size);
    void png_error(png_structp png_ptr, png_const_charp error_message) __attribute__((noreturn));
    void png_set_read_fn(png_structp png_ptr, png_voidp io_ptr, png_rw_ptr read_data_fn);
    void png_set_write_fn(png_structp png_ptr, png_voidp io_ptr, png_rw_ptr write_data_fn,
                          png_flush_ptr output_flush_fn);
    void png_set_IHDR(png_structp png_ptr, png_infop info_ptr, png_uint_32 width, png_uint_32 height, int bit_depth,
                      int color_type, int interlace_method, int compression_method, int filter_method);
    png_uint_32 png_get_IHDR(png_structp png_ptr, png_infop info_ptr, png_uint_32 *width, png_uint_32 *height,
                             int *bit_depth, int *color_type, int *interlace_method, int *compression_method,
                             int *filter_method);
    void png_set_PLTE(png_structp png_ptr, png_infop info_ptr, png_colorp palette, int num_palette);
    png_uint_32 png_get_PLTE(png_structp png_ptr, png_infop info_ptr, png_colorp *palette, int *num_palette);
    void png_set_tRNS(png_structp png_ptr, png_infop info_ptr, png_bytep trans_alpha, int num_trans,
                      png_color_16p trans_color);
    png_uint_32 png_get_tRNS(png_structp png_ptr, png_infop info_ptr, png_bytep *trans_alpha, int *num_trans,
                             png_color_16p *trans_color);
    png_uint_32 png_get_valid(png_structp png_ptr, png_infop info_ptr, png_uint_32 flag);
    void png_write_info(png_structp png_ptr, png_infop info_ptr);
    void png_write_image(png_structp png_ptr, png_bytepp image);
    void png_write_end(png_structp png_ptr, png_infop info_ptr);
    void png_read_info(png_structp png_ptr, png_infop info_ptr);
    void png_read_image(png_structp png_ptr, png_bytepp image);
    void png_read_end(png_structp png_ptr, png_infop info_ptr);
    void png_set_packing(png_structp png_ptr);
    void png_set_strip_16(png_structp png_ptr);
    void png_set_expand_gray_1_2_4_to_8(png_structp png_ptr);
    void png_set_gray_to_rgb(png_structp png_ptr);
    void png_set_filler(png_structp png_ptr, png_uint_32 filler, int flags);
}

#define PNG_LIBPNG_VER_STRING "1.6.34"
#define png_jmpbuf(png_ptr) (*png_set_longjmp_fn((png_ptr), longjmp, (sizeof(jmp_buf))))
#define PNG_COLOR_TYPE_GRAY 0
#define PNG_COLOR_TYPE_PALETTE 3
#define PNG_COLOR_TYPE_RGB 2
#define PNG_COLOR_TYPE_RGB_ALPHA 6
#define PNG_COLOR_TYPE_GRAY_ALPHA 4
#define PNG_INTERLACE_NONE 0
#define PNG_COMPRESSION_TYPE_DEFAULT 0
#define PNG_FILTER_TYPE_DEFAULT 0
#define PNG_FILLER_AFTER 1
#define PNG_INFO_PLTE 0x0008U
#define PNG_INFO_tRNS 0x0010U

typedef union RwUnionStream RwUnionStream;

union RwUnionStream
{
    RwStream *Stream;
    volatile RwStream *VolatileStream;
};

typedef union RwUnionPNGUInt32 RwUnionPNGUInt32;

union RwUnionPNGUInt32
{
    png_uint_32 UInt32;
    volatile png_uint_32 VolatileUInt32;
};

static png_voidp PNGMalloc(png_structp png_ptr, png_size_t size)
{
    png_voidp memPtr;

    memPtr = RwMalloc(size, rwMEMHINTDUR_EVENT);

    return memPtr;
}

static void PNGFree(png_structp png_ptr, png_voidp memPtr)
{
    RwFree(memPtr);
}

static void PNGRead(png_structp png_ptr, png_bytep destAddr, png_size_t length)
{
    RwStream *stream;

    stream = (RwStream *)png_ptr->io_ptr;

    if (stream)
    {
        RwStreamRead(stream, destAddr, length);
    }
    else
    {
        png_error(png_ptr, NULL);
    }
}

static void PNGWrite(png_structp png_ptr, png_bytep data, png_size_t length)
{
    RwStream *stream;

    stream = (RwStream *)png_ptr->io_ptr;

    if (stream)
    {
        RwStreamWrite(stream, data, length);
    }
    else
    {
        png_error(png_ptr, NULL);
    }
}

static void PNGFlush(png_structp png_ptr)
{
}

RwImage *RtPNGImageWrite(RwImage *image, const RwChar *imageName)
{
    if (image && imageName)
    {
        RwStream *const stream = RwStreamOpen(rwSTREAMFILENAME, rwSTREAMWRITE, imageName);

        if (stream)
        {
            volatile RwInt32 bit_depth = 0;
            volatile RwInt32 color_type = 0;
            RwInt32 depth;
            RwInt32 i;
            RwRGBA *volatile imagePal = NULL;
            RwUInt32 imageStride;
            RwUInt8 *imagePixels;
            png_bytep trans;
            png_colorp palette;
            volatile png_bytepp rowPointers = NULL;
            volatile png_infop info_ptr = NULL;
            volatile png_structp png_ptr = NULL;
            volatile png_uint_32 width = 0, height = 0;

            png_ptr = png_create_write_struct_2(PNG_LIBPNG_VER_STRING, NULL, NULL, NULL, NULL, PNGMalloc, PNGFree);

            if (png_ptr == NULL)
            {
                RwStreamClose(stream, NULL);
                return NULL;
            }

            info_ptr = png_create_info_struct(png_ptr);
            if (info_ptr == NULL)
            {
                RwStreamClose(stream, NULL);
                png_destroy_write_struct((png_structpp)&png_ptr, NULL);
                return NULL;
            }

            if (setjmp(png_jmpbuf(png_ptr)))
            {
                RwStreamClose(stream, NULL);
                png_destroy_write_struct((png_structpp)&png_ptr, NULL);
                return NULL;
            }

            png_set_write_fn(png_ptr, stream, PNGWrite, PNGFlush);

            depth = image->depth;
            width = image->width;
            height = image->height;

            switch (depth)
            {
            case 32:
                bit_depth = 8;
                color_type = PNG_COLOR_TYPE_RGB_ALPHA;
                imagePal = NULL;
                break;
            case 8:
                bit_depth = 8;
                color_type = PNG_COLOR_TYPE_PALETTE;
                imagePal = image->palette;
                break;
            case 4:
                bit_depth = 4;
                color_type = PNG_COLOR_TYPE_PALETTE;
                imagePal = image->palette;
                break;
            }

            png_set_IHDR(png_ptr, info_ptr, width, height, bit_depth, color_type, PNG_INTERLACE_NONE,
                         PNG_COMPRESSION_TYPE_DEFAULT, PNG_FILTER_TYPE_DEFAULT);

            if (color_type == PNG_COLOR_TYPE_PALETTE)
            {
                palette = (png_colorp)PNGMalloc(png_ptr, (1 << depth) * sizeof(png_color));
                trans = (png_bytep)PNGMalloc(png_ptr, (1 << depth) * sizeof(png_byte));

                for (i = 0; i < (1 << depth); i++)
                {
                    palette[i].red = imagePal[i].red;
                    palette[i].green = imagePal[i].green;
                    palette[i].blue = imagePal[i].blue;
                    trans[i] = imagePal[i].alpha;
                }

                png_set_PLTE(png_ptr, info_ptr, palette, 1 << depth);

                png_set_tRNS(png_ptr, info_ptr, trans, 1 << depth, NULL);
            }
            else
            {
                palette = NULL;
                trans = NULL;
            }

            png_write_info(png_ptr, info_ptr);

            png_set_packing(png_ptr);

            imagePixels = image->cpPixels;
            imageStride = image->stride;

            i = height * sizeof(png_bytep);
            rowPointers = (png_bytepp)PNGMalloc(NULL, i);
            if (rowPointers == NULL)
            {
                png_destroy_write_struct((png_structpp)&png_ptr, NULL);
                RwStreamClose(stream, NULL);
                return NULL;
            }

            for (i = 0; i < (RwInt32)height; i++)
            {
                rowPointers[i] = imagePixels + i * imageStride;
            }

            png_write_image(png_ptr, rowPointers);

            png_write_end(png_ptr, info_ptr);

            if (palette)
            {
                PNGFree(png_ptr, palette);
                PNGFree(png_ptr, trans);
            }

            PNGFree(NULL, rowPointers);

            png_destroy_write_struct((png_structpp)&png_ptr, (png_infopp)&info_ptr);

            RwStreamClose(stream, NULL);
        }
        else
            image = NULL;
    }

    return image;
}

RwImage *RtPNGImageRead(const RwChar *imageName)
{
    if (imageName)
    {
        RwUnionStream UnionStream;

        UnionStream.Stream = RwStreamOpen(rwSTREAMFILENAME, rwSTREAMREAD, imageName);

        if (UnionStream.Stream)
        {
            RwStream *unqualified_stream = UnionStream.Stream;
            RwImage *image;
            int bit_depth, color_type, interlace_type;
            volatile png_bytepp rowPointers = NULL;
            volatile png_infop info_ptr = NULL;
            volatile png_structp png_ptr = NULL;
            volatile png_uint_32 depth = 0;
            RwUnionPNGUInt32 width;
            RwUnionPNGUInt32 height;

            width.VolatileUInt32 = 0;
            height.VolatileUInt32 = 0;

            png_ptr = png_create_read_struct_2(PNG_LIBPNG_VER_STRING, NULL, NULL, NULL, NULL, PNGMalloc, PNGFree);

            if (png_ptr == NULL)
            {
                RwStreamClose(unqualified_stream, NULL);
                return NULL;
            }

            info_ptr = png_create_info_struct(png_ptr);
            if (info_ptr == NULL)
            {
                RwStreamClose(unqualified_stream, NULL);
                png_destroy_read_struct((png_structpp)&png_ptr, NULL, NULL);
                return NULL;
            }

            if (setjmp(png_jmpbuf(png_ptr)))
            {
                if (rowPointers)
                {
                    PNGFree(NULL, rowPointers);
                    rowPointers = NULL;
                }

                RwStreamClose(unqualified_stream, NULL);

                png_destroy_read_struct((png_structpp)&png_ptr, (png_infopp)&info_ptr, NULL);

                png_ptr = NULL;
                info_ptr = NULL;

                return NULL;
            }

            png_set_read_fn(png_ptr, unqualified_stream, PNGRead);

            png_read_info(png_ptr, info_ptr);

            png_get_IHDR(png_ptr, info_ptr, (png_uint_32 *)&width.VolatileUInt32, (png_uint_32 *)&height.VolatileUInt32,
                         &bit_depth, &color_type, &interlace_type, NULL, NULL);

            png_set_strip_16(png_ptr);

            switch (color_type)
            {
            case PNG_COLOR_TYPE_PALETTE:
                depth = 8;
                if (bit_depth < 8)
                {
                    png_set_packing(png_ptr);
                    depth = 4;
                }
                break;
            case PNG_COLOR_TYPE_GRAY:
                depth = 8;
                if (bit_depth < 8)
                {
                    png_set_expand_gray_1_2_4_to_8(png_ptr);
                }
                break;
            case PNG_COLOR_TYPE_GRAY_ALPHA:
                depth = 32;
                png_set_gray_to_rgb(png_ptr);
                break;
            case PNG_COLOR_TYPE_RGB:
                depth = 32;
                png_set_filler(png_ptr, 0xff, PNG_FILLER_AFTER);
                break;
            case PNG_COLOR_TYPE_RGB_ALPHA:
                depth = 32;
                break;
            }

            image = RwImageCreate(width.VolatileUInt32, height.VolatileUInt32, depth);
            if (image)
            {
                RwInt32 i;
                RwUInt8 *imagePixels;
                RwRGBA *imagePallette;
                RwUInt32 imageStride;

                if (!RwImageAllocatePixels(image))
                {
                    RwImageDestroy(image);
                    RwStreamClose(unqualified_stream, NULL);
                    return NULL;
                }

                imagePallette = image->palette;
                imageStride = image->stride;
                imagePixels = image->cpPixels;

                i = height.VolatileUInt32 * sizeof(png_bytep);
                rowPointers = (png_bytepp)PNGMalloc(NULL, i);
                if (!rowPointers)
                {
                    RwImageFreePixels(image);
                    RwImageDestroy(image);
                    RwStreamClose(unqualified_stream, NULL);
                    return NULL;
                }

                for (i = 0; i < (RwInt32)height.VolatileUInt32; i++)
                {
                    rowPointers[i] = imagePixels + i * imageStride;
                }

                if ((depth == 4 || depth == 8) && imagePallette)
                {
                    for (i = 0; i < (1 << depth); i++)
                    {
                        imagePallette[i].red = imagePallette[i].green = imagePallette[i].blue = (RwUInt8)i;
                        imagePallette[i].alpha = 0xff;
                    }

                    if (png_get_valid(png_ptr, info_ptr, PNG_INFO_PLTE))
                    {
                        png_colorp palette;
                        int num_palette;

                        png_get_PLTE(png_ptr, info_ptr, &palette, &num_palette);

                        for (i = 0; i < num_palette; i++)
                        {
                            imagePallette[i].red = palette[i].red;
                            imagePallette[i].green = palette[i].green;
                            imagePallette[i].blue = palette[i].blue;
                        }
                    }

                    if (png_get_valid(png_ptr, info_ptr, PNG_INFO_tRNS))
                    {
                        png_bytep trans;
                        int num_trans;
                        png_color_16p trans_values;

                        png_get_tRNS(png_ptr, info_ptr, &trans, &num_trans, &trans_values);

                        for (i = 0; i < num_trans; i++)
                        {
                            imagePallette[i].alpha = trans[i];
                        }
                    }
                }

                png_read_image(png_ptr, rowPointers);

                png_read_end(png_ptr, info_ptr);

                png_destroy_read_struct((png_structpp)&png_ptr, (png_infopp)&info_ptr, NULL);

                png_ptr = NULL;
                info_ptr = NULL;

                PNGFree(NULL, rowPointers);
                rowPointers = NULL;
            }
            else
                // A null stored on this edge, not the failed test's `image`: armv7 needs the phi's constant (without
                // it, `image` stays in a register across RwStreamClose), and line 835 is the only line free for it.
                // How it was spelled (`NULL`, `(RwImage *)NULL`, braces) changes nothing (#2196)
                image = NULL;

            RwStreamClose(unqualified_stream, NULL);

            return image;
        }

        return NULL;
    }

    RWERROR((E_RW_NULLP));
    return NULL;
}
