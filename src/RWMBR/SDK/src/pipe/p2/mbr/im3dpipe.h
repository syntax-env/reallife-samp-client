// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../baim3d.h"

// functions (defined in im3dpipe.cpp)
RwBool _rwIm3DCreatePlatformTransformPipeline(RxPipeline **globalPipe);
RwBool _rwIm3DCreatePlatformRenderPipelines(rwIm3DRenderPipelines *globalPipes);
void _rwIm3DDestroyPlatformTransformPipeline(RxPipeline **globalPipe);
void _rwIm3DDestroyPlatformRenderPipelines(rwIm3DRenderPipelines *globalPipes);
