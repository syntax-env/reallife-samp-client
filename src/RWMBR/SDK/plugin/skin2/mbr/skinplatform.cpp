#include "../../../include/mbr/rpskin.h"
#include "../../../src/pipe/p2/p2core.h"
#include "../skin.h"

extern "C" RxPipeline *RpSkinGetOpenGLPipeline(RpSkinOpenGLPipeline openglPipeline)
{
    RxPipeline *pipeline;

    pipeline = _rpSkinGlobals.platform.pipelines[openglPipeline - 1];

    return pipeline;
}
