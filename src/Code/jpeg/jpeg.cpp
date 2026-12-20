#include "jpeg.h"
#include <stdio.h>
#include <string.h>
#include "../Core/dma.h"
// the original includes "JPEGLIB.H" and "Jconfig.h" from this directory: libjpeg 6b's, configured for the game
// (committed in thirdparty/jpeg-6b, docs/third-party.md)
#include "jpeglib.h"
#include "../../OSWrapper/arch64define.h"
#include "../../RWMBR/SDK/src/bacamera.h"
#include "../../RWMBR/SDK/src/baimage.h"
#include "../../RWMBR/SDK/src/baraster.h"
#include "../Core/fileMgr.h"
#include "../FrontEnd/Frontend.h"
#include "../Renderer/color.h"
#include "../skeleton/skeleton.h"

static unsigned char jpegBuffer[JPEG_BUFFER_SIZE];
static u_native gFileId;
static int32 gBufferId;
static uint8 gJPegScanline[JPEG_SCANLINE_BUFFER_SIZE] __attribute__((aligned(16)));

char **g_tmp_buffer;
unsigned int g_tmp_buffer_size;
unsigned int g_tmp_buffer_offset;
uint32 *pDst;

void JPegCompressScreen(RwCamera *pCamera, jpeg_destination_mgr &dest_mgr);
bool8 JPegDecompressToRaster(RwRaster *pRaster, jpeg_source_mgr &src_mgr);

void InitSource(j_decompress_ptr cinfo)
{
}

void TermSource(j_decompress_ptr cinfo)
{
}

void BufferInitDestination(j_compress_ptr cinfo)
{
    cinfo->dest->next_output_byte = jpegBuffer;
    cinfo->dest->free_in_buffer = sizeof(jpegBuffer);
}

// The buffer destination appends each full jpegBuffer to *g_tmp_buffer; once the caller's buffer would overflow,
// the data is dropped (the JPEG comes out truncated) rather than failing
boolean BufferEmptyOutputBuffer(j_compress_ptr cinfo)
{
    if (g_tmp_buffer_offset + sizeof(jpegBuffer) < g_tmp_buffer_size)
    {
        memcpy(*g_tmp_buffer + g_tmp_buffer_offset, jpegBuffer, sizeof(jpegBuffer));
        g_tmp_buffer_offset += sizeof(jpegBuffer);
    }

    cinfo->dest->next_output_byte = jpegBuffer;
    cinfo->dest->free_in_buffer = sizeof(jpegBuffer);
    return TRUE;
}

void BufferTermDestination(j_compress_ptr cinfo)
{
    int32 size = cinfo->dest->next_output_byte - jpegBuffer;

    if (g_tmp_buffer_offset + size < g_tmp_buffer_size)
    {
        memcpy(*g_tmp_buffer + g_tmp_buffer_offset, jpegBuffer, size);
        // original bug: advances by the whole buffer, not the size bytes copied, so the size the caller gets back
        // is rounded up to a multiple of sizeof(jpegBuffer)
        g_tmp_buffer_offset += sizeof(jpegBuffer);
    }
}

void JPegCompressScreenToBuffer(RwCamera *pCamera, char **buffer, unsigned int *size)
{
    g_tmp_buffer = buffer;
    g_tmp_buffer_size = *size;
    g_tmp_buffer_offset = 0;

    jpeg_destination_mgr dest_mgr;

    dest_mgr.init_destination = BufferInitDestination;
    dest_mgr.empty_output_buffer = BufferEmptyOutputBuffer;
    dest_mgr.term_destination = BufferTermDestination;

    JPegCompressScreen(pCamera, dest_mgr);

    *size = g_tmp_buffer_offset;
}

boolean BufferFillInputBuffer(j_decompress_ptr cinfo)
{
    int32 bytes = sizeof(jpegBuffer);  // DWARF: const 204800, unused

    memcpy(jpegBuffer, FrontEndMenuManager.gallery_image_buffer + gBufferId, sizeof(jpegBuffer));

    cinfo->src->next_input_byte = jpegBuffer;
    cinfo->src->bytes_in_buffer = sizeof(jpegBuffer);

    gBufferId += sizeof(jpegBuffer);

    return TRUE;
}

void BufferSkipInputData(j_decompress_ptr cinfo, long int numBytes)
{
}

// Decodes the menu's gallery image: buffer is only checked for NULL, the data comes from
// FrontEndMenuManager.gallery_image_buffer, read sizeof(jpegBuffer) at a time
bool8 JPegDecompressToVramFromBuffer(RwRaster *pRaster, char **buffer)
{
    jpeg_source_mgr src_mgr;

    if (buffer == NULL)
        return false;

    gBufferId = 0;

    int32 bytes = sizeof(jpegBuffer);  // DWARF: const 204800, unused
    memcpy(jpegBuffer, FrontEndMenuManager.gallery_image_buffer, sizeof(jpegBuffer));

    src_mgr.init_source = InitSource;
    src_mgr.fill_input_buffer = BufferFillInputBuffer;
    src_mgr.skip_input_data = BufferSkipInputData;
    src_mgr.resync_to_restart = jpeg_resync_to_restart;
    src_mgr.term_source = TermSource;

    src_mgr.next_input_byte = jpegBuffer;

    JPegDecompressToRaster(pRaster, src_mgr);

    return true;
}

boolean HDFillInputBuffer(j_decompress_ptr cinfo)
{
    int32 bytes = CFileMgr::Read_old(gFileId, (char *)jpegBuffer, sizeof(jpegBuffer));

    if (bytes > 0)
    {
        cinfo->src->next_input_byte = jpegBuffer;
        cinfo->src->bytes_in_buffer = bytes;
        return TRUE;
    }

    return FALSE;
}

void HDSkipInputData(j_decompress_ptr cinfo, long int numBytes)
{
    CFileMgr::Seek(gFileId, numBytes, SEEK_CUR);
}

void InitDestination(j_compress_ptr cinfo)
{
    cinfo->dest->next_output_byte = jpegBuffer;
    cinfo->dest->free_in_buffer = sizeof(jpegBuffer);
}

boolean HDEmptyOutputBuffer(j_compress_ptr cinfo)
{
    CFileMgr::Write(gFileId, (char *)jpegBuffer, sizeof(jpegBuffer));

    cinfo->dest->next_output_byte = jpegBuffer;
    cinfo->dest->free_in_buffer = sizeof(jpegBuffer);
    return TRUE;
}

void HDTermDestination(j_compress_ptr cinfo)
{
    int32 size = cinfo->dest->next_output_byte - jpegBuffer;

    if (size > 0)
        CFileMgr::Write(gFileId, (char *)jpegBuffer, size);
}

void JPegCompressScreenToFile(RwCamera *pCamera, const char *pFilename)
{
    jpeg_destination_mgr dest_mgr;

    gFileId = CFileMgr::OpenFile(pFilename, "wb");
    if (gFileId == 0)
        return;

    dest_mgr.init_destination = InitDestination;
    dest_mgr.empty_output_buffer = HDEmptyOutputBuffer;
    dest_mgr.term_destination = HDTermDestination;

    JPegCompressScreen(pCamera, dest_mgr);

    CFileMgr::CloseFile(gFileId);
}

void JPegCompressScreen(RwCamera *pCamera, jpeg_destination_mgr &dest_mgr)
{
    jpeg_compress_struct cinfo;
    jpeg_error_mgr jerr;

    RwImage *pImage = RsGrabScreen(pCamera);

    cinfo.err = jpeg_std_error(&jerr);

    jpeg_create_compress(&cinfo);

    cinfo.in_color_space = JCS_RGB;
    jpeg_set_defaults(&cinfo);

    cinfo.image_width = pImage->width;
    cinfo.image_height = pImage->height;
    cinfo.input_components = 4;
    cinfo.dct_method = JDCT_FLOAT;

    cinfo.dest = &dest_mgr;

    jpeg_start_compress(&cinfo, TRUE);

    int32 scanline = 0;
    uint8 *pBuffer = pImage->cpPixels;

    uint8 *pScanBuffer = pBuffer;
    while (cinfo.next_scanline < cinfo.image_height)
    {
        pScanBuffer = pBuffer + scanline * pImage->width * 4;
        if (jpeg_write_scanlines(&cinfo, &pScanBuffer, 1) != 1)
            break;
        scanline++;
    }

    jpeg_finish_compress(&cinfo);
    jpeg_destroy_compress(&cinfo);

    if (pImage)
        RwImageDestroy(pImage);
}

bool CopyCameraRasterScanlineToTexture(RwRaster *pRaster, int32 scanline, uint32 start_x, uint32 end_x)
{
    for (uint32 i = start_x; i < end_x; i++)
    {
        CRGBA rgb(gJPegScanline[i * 4], gJPegScanline[i * 4 + 1], gJPegScanline[i * 4 + 2], 255);
        *pDst = RwRGBAToPixel((RwRGBA *)&rgb, RwRasterGetFormat(pRaster));
        pDst++;
    }

    return true;
}

bool8 JPegDecompressToRaster(RwRaster *pRaster, jpeg_source_mgr &src_mgr)
{
    jpeg_decompress_struct cinfo;
    jpeg_error_mgr jerr;

    cinfo.err = jpeg_std_error(&jerr);
    jpeg_create_decompress(&cinfo);

    cinfo.src = &src_mgr;

    if (jpeg_read_header(&cinfo, TRUE) != JPEG_HEADER_OK)
    {
        jpeg_destroy_decompress(&cinfo);
        return false;
    }

    cinfo.dct_method = JDCT_FLOAT;

    if (!jpeg_start_decompress(&cinfo))
    {
        jpeg_destroy_decompress(&cinfo);
        return false;
    }

    int32 scanline = 0;
    uint8 *pBuffer;
    bool8 success = false;

    pDst = (uint32 *)RwRasterLock(pRaster, 0, rwRASTERLOCKWRITE);

    while (cinfo.output_scanline < cinfo.output_height)
    {
        pBuffer = gJPegScanline;
        if (jpeg_read_scanlines(&cinfo, &pBuffer, 1) != 1)
        {
            success = false;
            break;
        }
        // only columns 64-576 of each scanline go into the raster (pDst advances 512 pixels a line)
        CopyCameraRasterScanlineToTexture(pRaster, scanline, JPEG_CAPTURE_START_X, JPEG_CAPTURE_END_X);
        scanline++;
        success = true;
    }

    RwRasterUnlock(pRaster);
    pDst = NULL;

    if (success)
        jpeg_finish_decompress(&cinfo);

    jpeg_destroy_decompress(&cinfo);

    return success;
}
