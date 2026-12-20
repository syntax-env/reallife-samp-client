#include "im3dpipe.h"
#include "nodeOpenGLSubmitNoLight.h"
#include "../p2define.h"
#include "../../../plcore/batype.h"

RwBool _rwIm3DCreatePlatformTransformPipeline(RxPipeline **globalPipe)
{
    RxPipeline *pipe;

    pipe = RxPipelineCreate();
    if (pipe != NULL)
    {
        pipe->pluginId = rwID_COREPLUGIN;

        RxLockedPipe *lockedPipe = RxPipelineLock(pipe);

        if (lockedPipe != NULL)
        {
            pipe = RxLockedPipeUnlock(
                RxLockedPipeAddFragment(lockedPipe, NULL, RxNodeDefinitionGetOpenGLImmInstance(), NULL));
            if (pipe != NULL)
            {
                *globalPipe = pipe;
                RwIm3DSetTransformPipeline(pipe);

                return TRUE;
            }
        }

        _rxPipelineDestroy(pipe);
    }

    return FALSE;
}

RwBool _rwIm3DCreatePlatformRenderPipelines(rwIm3DRenderPipelines *globalPipes)
{
    RxPipeline *pipe;

    pipe = RxPipelineCreate();
    if (pipe != NULL)
    {
        pipe->pluginId = rwID_COREPLUGIN;

        RxLockedPipe *lockedPipe = RxPipelineLock(pipe);

        if (lockedPipe != NULL)
        {
            pipe = RxLockedPipeUnlock(
                RxLockedPipeAddFragment(lockedPipe, NULL, RxNodeDefinitionGetOpenGLSubmitNoLight(), NULL));
            if (pipe != NULL)
            {
                globalPipes->triList = pipe;
                globalPipes->triFan = pipe;
                globalPipes->triStrip = pipe;
                globalPipes->lineList = pipe;
                globalPipes->polyLine = pipe;

                RwIm3DSetRenderPipeline(pipe, rwPRIMTYPETRILIST);
                RwIm3DSetRenderPipeline(pipe, rwPRIMTYPETRIFAN);
                RwIm3DSetRenderPipeline(pipe, rwPRIMTYPETRISTRIP);
                RwIm3DSetRenderPipeline(pipe, rwPRIMTYPELINELIST);
                RwIm3DSetRenderPipeline(pipe, rwPRIMTYPEPOLYLINE);

                return TRUE;
            }
        }

        _rxPipelineDestroy(pipe);
    }

    return FALSE;
}

void _rwIm3DDestroyPlatformTransformPipeline(RxPipeline **globalPipe)
{
    RwIm3DSetTransformPipeline(NULL);

    if (*globalPipe != NULL)
    {
        _rxPipelineDestroy(*globalPipe);
        *globalPipe = NULL;
    }
}

void _rwIm3DDestroyPlatformRenderPipelines(rwIm3DRenderPipelines *globalPipes)
{
    RwIm3DSetRenderPipeline(NULL, rwPRIMTYPETRILIST);
    RwIm3DSetRenderPipeline(NULL, rwPRIMTYPETRIFAN);
    RwIm3DSetRenderPipeline(NULL, rwPRIMTYPETRISTRIP);
    RwIm3DSetRenderPipeline(NULL, rwPRIMTYPELINELIST);
    RwIm3DSetRenderPipeline(NULL, rwPRIMTYPEPOLYLINE);

    if (globalPipes->triList != NULL)
    {
        _rxPipelineDestroy(globalPipes->triList);
        globalPipes->triList = NULL;
        globalPipes->triFan = NULL;
        globalPipes->triStrip = NULL;
        globalPipes->lineList = NULL;
        globalPipes->polyLine = NULL;
    }
}
