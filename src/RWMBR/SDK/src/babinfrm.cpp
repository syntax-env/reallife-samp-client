#include "babinfrm.h"
#include "plcore/babinary.h"
#include "plcore/baerr.h"
#include "plcore/balibtyp.h"
#include "plcore/batype.h"

// RenderWare's (a macro, not in the DWARF): a matrix read from a stream keeps its type only if it is still
// orthonormal within the tolerance
#define rwMatrixValidateType(m) \
    ((m)->flags &= ((!(_rwMatrixNormalError(m) > ((RwReal)0.01)) && !(_rwMatrixOrthogonalError(m) > ((RwReal)0.01)) && \
                     (_rwMatrixDeterminant(m) >= ((RwReal)0.99))) \
                        ? ~rwMATRIXINTERNALIDENTITY \
                        : ~(rwMATRIXINTERNALIDENTITY | rwMATRIXTYPEMASK)))

RwInt32 RwFrameRegisterPluginStream(RwUInt32 pluginID, RwPluginDataChunkReadCallBack readCB,
                                    RwPluginDataChunkWriteCallBack writeCB, RwPluginDataChunkGetSizeCallBack getSizeCB)
{
    RwInt32 plug;

    plug = _rwPluginRegistryAddPluginStream(&frameTKList, pluginID, readCB, writeCB, getSizeCB);

    return plug;
}

RwInt32 RwFrameSetStreamAlwaysCallBack(RwUInt32 pluginID, RwPluginDataChunkAlwaysCallBack alwaysCB)
{
    RwInt32 plug;

    plug = _rwPluginRegistryAddPlgnStrmlwysCB(&frameTKList, pluginID, alwaysCB);

    return plug;
}

static RwBool rwFrameListMakeBreadthFirst(RwFrame ***frameListPos, RwFrame *frame)
{
    if (frame)
    {
        **frameListPos = frame;
        (*frameListPos)++;

        rwFrameListMakeBreadthFirst(frameListPos, frame->next);

        rwFrameListMakeBreadthFirst(frameListPos, frame->child);
    }

    return TRUE;
}

rwFrameList *_rwFrameListInitialize(rwFrameList *frameList, RwFrame *frame)
{
    RwInt32 numFrames;
    RwFrame **fppFrames;
    RwFrame **fppCur;

    numFrames = RwFrameCount(frame);

    fppFrames = (RwFrame **)RwMalloc(sizeof(RwFrame *) * numFrames, 0);
    if (!fppFrames)
    {
        RWERROR((E_RW_NOMEM, sizeof(RwFrame *) * numFrames));
        return NULL;
    }

    fppCur = fppFrames;
    rwFrameListMakeBreadthFirst(&fppCur, frame);

    frameList->numFrames = numFrames;
    frameList->frames = fppFrames;

    return frameList;
}

RwBool _rwFrameListFindFrame(const rwFrameList *frameList, const RwFrame *frame, RwInt32 *npIndex)
{
    RwInt32 i;

    for (i = 0; i < frameList->numFrames; i++)
    {
        if (frameList->frames[i] == frame)
        {
            *npIndex = i;
            return TRUE;
        }
    }

    return FALSE;
}

rwFrameList *_rwFrameListDeinitialize(rwFrameList *frameList)
{
    if (frameList->numFrames)
    {
        RwFree(frameList->frames);
        frameList->frames = NULL;
    }

    return frameList;
}

static RwUInt32 FrameListStreamGetSizeActual(const rwFrameList *frameList)
{
    RwUInt32 size;

    size = sizeof(rwStreamFrameList);
    size += frameList->numFrames * sizeof(rwStreamFrame);

    return size;
}

RwUInt32 _rwFrameListStreamGetSize(const rwFrameList *frameList)
{
    RwUInt32 size;
    RwInt32 i;

    size = FrameListStreamGetSizeActual(frameList) + rwCHUNKHEADERSIZE;

    for (i = 0; i < frameList->numFrames; i++)
    {
        RwFrame *frame = frameList->frames[i];

        size += rwCHUNKHEADERSIZE + _rwPluginRegistryGetSize(&frameTKList, frame);
    }

    return size;
}

const rwFrameList *_rwFrameListStreamWrite(const rwFrameList *frameList, RwStream *stream)
{
    rwStreamFrameList fl;
    RwInt32 i;

    if (!RwStreamWriteChunkHeader(stream, rwID_FRAMELIST, _rwFrameListStreamGetSize(frameList)))
    {
        return NULL;
    }

    if (!RwStreamWriteChunkHeader(stream, rwID_STRUCT, FrameListStreamGetSizeActual(frameList)))
    {
        return NULL;
    }

    fl.numFrames = frameList->numFrames;

    RwMemLittleEndian32(&fl, sizeof(fl));

    if (!RwStreamWrite(stream, &fl, sizeof(fl)))
    {
        return NULL;
    }

    for (i = 0; i < frameList->numFrames; i++)
    {
        rwStreamFrame f;
        RwFrame *frame = frameList->frames[i];
        RwFrame *parent;
        RwMatrix *mat;

        mat = &frame->modelling;

        f.right = mat->right;
        f.up = mat->up;
        f.at = mat->at;
        f.pos = mat->pos;

        parent = RwFrameGetParent(frame);
        if (parent)
        {
            if (!_rwFrameListFindFrame(frameList, parent, &f.parentIndex))
            {
                return NULL;
            }
        }
        else
        {
            f.parentIndex = -1;
        }

        RwMemRealToFloat32(&f.right, sizeof(f.right));
        RwMemRealToFloat32(&f.up, sizeof(f.up));
        RwMemRealToFloat32(&f.at, sizeof(f.at));
        RwMemRealToFloat32(&f.pos, sizeof(f.pos));
        f.data = rwMatrixGetFlags(mat);
        RwMemLittleEndian32(&f, sizeof(f));

        if (!RwStreamWrite(stream, &f, sizeof(f)))
        {
            return NULL;
        }
    }

    for (i = 0; i < frameList->numFrames; i++)
    {
        RwFrame *frame = frameList->frames[i];

        if (!_rwPluginRegistryWriteDataChunks(&frameTKList, stream, frame))
        {
            return NULL;
        }
    }

    return frameList;
}

rwFrameList *_rwFrameListStreamRead(RwStream *stream, rwFrameList *frameList)
{
    rwStreamFrameList fl;
    RwInt32 i;
    RwUInt32 size;
    RwUInt32 version;

    if (!RwStreamFindChunk(stream, rwID_STRUCT, &size, &version))
    {
        return NULL;
    }

    if ((version >= rwLIBRARYBASEVERSION) && (version <= rwLIBRARYCURRENTVERSION))
    {
        if (RwStreamRead(stream, &fl, sizeof(fl)) != sizeof(fl))
        {
            return NULL;
        }

        RwMemNative32(&fl, sizeof(fl));

        frameList->numFrames = fl.numFrames;

        frameList->frames = (RwFrame **)RwMalloc(sizeof(RwFrame *) * fl.numFrames, 0);
        if (!frameList->frames)
        {
            RWERROR((E_RW_NOMEM, sizeof(RwFrame *) * fl.numFrames));
            return NULL;
        }

        for (i = 0; i < fl.numFrames; i++)
        {
            rwStreamFrame f;
            RwFrame *frame;
            RwMatrix *mat;

            if (RwStreamRead(stream, &f, sizeof(f)) != sizeof(f))
            {
                RwFree(frameList->frames);
                return NULL;
            }

            RwMemNative32(&f, sizeof(f));
            RwMemFloat32ToReal(&f.right, sizeof(f.right));
            RwMemFloat32ToReal(&f.up, sizeof(f.up));
            RwMemFloat32ToReal(&f.at, sizeof(f.at));
            RwMemFloat32ToReal(&f.pos, sizeof(f.pos));

            frame = RwFrameCreate();
            if (!frame)
            {
                RwFree(frameList->frames);
                return NULL;
            }

            mat = &frame->modelling;
            mat->right = f.right;
            mat->up = f.up;
            mat->at = f.at;
            mat->pos = f.pos;

            rwMatrixValidateType(mat);

            frameList->frames[i] = frame;

            if (f.parentIndex >= 0)
            {
                RwFrameAddChild(frameList->frames[f.parentIndex], frame);
            }
        }

        for (i = 0; i < fl.numFrames; i++)
        {
            RwFrame *frame = frameList->frames[i];

            if (!_rwPluginRegistryReadDataChunks(&frameTKList, stream, frame))
            {
                return NULL;
            }
        }

        return frameList;
    }
    else
    {
        RWERROR((E_RW_BADVERSION));
        return NULL;
    }
}
