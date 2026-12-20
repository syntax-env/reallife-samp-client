#include "bapipe.h"

RwInt32 _rxPipelineGlobalsOffset = 0;

void *_rwRenderPipelineOpen(void *instance, RwInt32 offset, RwInt32 size)
{
    _rxPipelineGlobalsOffset = offset;

    if (!_rxPipelineOpen())
    {
        return NULL;
    }

    return instance;
}

void *_rwRenderPipelineClose(void *instance, RwInt32 offset, RwInt32 size)
{
    _rxPipelineClose();

    return instance;
}

RwBool _rwPipeAttach()
{
    return TRUE;
}

void _rwPipeInitForCamera(const RwCamera *camera)
{
}
