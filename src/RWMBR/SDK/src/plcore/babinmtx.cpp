#include "babinmtx.h"
#include "babinary.h"
#include "baerr.h"
#include "batype.h"

#include <string.h>

RwUInt32 RwMatrixStreamGetSize(const RwMatrix *matrix)
{
    const RwUInt32 result = sizeof(rwStreamMatrix) + rwCHUNKHEADERSIZE;

    return result;
}

const RwMatrix *RwMatrixStreamWrite(const RwMatrix *matrix, RwStream *stream)
{
    RwBool status;
    rwStreamMatrix mat;
    RwStream *check;
    RwMatrix source;

    rwMatrixSetFlags(&source, 0);

    if (rwMatrixTestFlags(matrix, rwMATRIXTYPEMASK) == rwMATRIXTYPEORTHONORMAL)
    {
        RwMatrixOrthoNormalize(&source, matrix);
    }
    else
    {
        source = *matrix;
    }

    check = RwStreamWriteChunkHeader(stream, rwID_MATRIX, RwMatrixStreamGetSize(matrix));
    status = (check != NULL);

    if (status)
    {
        check = RwStreamWriteChunkHeader(stream, rwID_STRUCT, sizeof(rwStreamMatrix));
        status = (check != NULL);
    }

    if (!status)
    {
        RWERROR((E_RW_WRITE));
        return NULL;
    }

    mat.type = rwMatrixTestFlags(&source, rwMATRIXTYPEMASK);
    mat.right = source.right;
    mat.up = source.up;
    mat.at = source.at;
    mat.pos = source.pos;

    RwMemRealToFloat32(&mat.right, sizeof(mat.right));
    RwMemRealToFloat32(&mat.up, sizeof(mat.up));
    RwMemRealToFloat32(&mat.at, sizeof(mat.at));
    RwMemRealToFloat32(&mat.pos, sizeof(mat.pos));
    RwMemLittleEndian32(&mat, sizeof(mat));

    check = RwStreamWrite(stream, &mat, sizeof(mat));
    if (!check)
    {
        RWERROR((E_RW_WRITE));
        return NULL;
    }

    return matrix;
}

RwMatrixChunkInfo *RwMatrixChunkInfoRead(RwStream *stream, RwMatrixChunkInfo *matrixChunkInfo, RwInt32 *bytesRead)
{
    RwBool status;
    RwUInt32 size;
    RwUInt32 readSize;

    status = RwStreamFindChunk(stream, rwID_STRUCT, &size, NULL);
    if (!status)
    {
        RWERROR((E_RW_READ));
        return NULL;
    }

    memset(matrixChunkInfo, 0, sizeof(RwMatrixChunkInfo));
    readSize = sizeof(RwMatrixChunkInfo);
    status = (readSize == RwStreamRead(stream, matrixChunkInfo, readSize));
    if (!status)
    {
        RWERROR((E_RW_READ));
        return NULL;
    }

    *bytesRead = size + rwCHUNKHEADERSIZE;
    RwStreamSkip(stream, size - readSize);

    RwMemNative32(matrixChunkInfo, sizeof(RwMatrixChunkInfo));
    RwMemFloat32ToReal(&matrixChunkInfo->right, sizeof(matrixChunkInfo->right));
    RwMemFloat32ToReal(&matrixChunkInfo->up, sizeof(matrixChunkInfo->up));
    RwMemFloat32ToReal(&matrixChunkInfo->at, sizeof(matrixChunkInfo->at));
    RwMemFloat32ToReal(&matrixChunkInfo->pos, sizeof(matrixChunkInfo->pos));

    return matrixChunkInfo;
}

RwMatrix *RwMatrixStreamRead(RwStream *stream, RwMatrix *matrix)
{
    RwBool status;
    RwUInt32 size;
    RwUInt32 version;

    status = RwStreamFindChunk(stream, rwID_STRUCT, &size, &version);
    if (status)
    {
        if ((version >= rwLIBRARYBASEVERSION) && (version <= rwLIBRARYCURRENTVERSION))
        {
            rwStreamMatrix mat;
            RwUInt32 bytes;

            memset(&mat, 0, sizeof(mat));
            bytes = RwStreamRead(stream, &mat, size);
            if (size != bytes)
            {
                RWERROR((E_RW_READ));
                return NULL;
            }

            RwMemNative32(&mat, sizeof(mat));
            RwMemFloat32ToReal(&mat.right, sizeof(mat.right));
            RwMemFloat32ToReal(&mat.up, sizeof(mat.up));
            RwMemFloat32ToReal(&mat.at, sizeof(mat.at));
            RwMemFloat32ToReal(&mat.pos, sizeof(mat.pos));

            if (!matrix)
            {
                matrix = RwMatrixCreate();
            }

            if (matrix)
            {
                const RwUInt32 flags = mat.type & rwMATRIXTYPEMASK;

                rwMatrixSetFlags(matrix, 0);
                matrix->right = mat.right;
                matrix->up = mat.up;
                matrix->at = mat.at;
                matrix->pos = mat.pos;
                rwMatrixSetFlags(matrix, flags);

                if (flags == rwMATRIXTYPEORTHONORMAL)
                {
                    RwMatrixOrthoNormalize(matrix, matrix);
                }
            }
        }
        else
        {
            RWERROR((E_RW_BADVERSION));
            matrix = NULL;
        }
    }
    else
    {
        RWERROR((E_RW_READ));
        matrix = NULL;
    }

    return matrix;
}
