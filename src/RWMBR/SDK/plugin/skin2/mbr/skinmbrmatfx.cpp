#include "../../../include/mbr/rpskin.h"
#include "../../../os/mbr/ostypes.h"
#include "../../../world/baclump.h"
#include "../../matfx/rpmatfx.h"
#include "../../matfx/mbr/effectPipesMBR.h"
#include "../skin.h"
#include "skinmbrmatfx.h"

RwBool _rpSkinPipelinesCreate(RwUInt32 pipes)
{
    {
        RwUInt32 pipeline;

        // The DWARF's pipeline is 1 (the loop is unrolled)
        for (pipeline = rpSKINOPENGLPIPELINEGENERIC; pipeline < rpSKINOPENGLPIPELINEMAX; pipeline++)
            _rpSkinGlobals.platform.pipelines[pipeline - 1] = NULL;
    }

    _rpSkinGlobals.platform.pipelines[rpSKINOPENGLPIPELINEGENERIC - 1] =
        _rpSkinOpenGLPipelineCreate(rpSKINTYPEGENERIC, NULL);
    _rpSkinGlobals.platform.pipelines[rpSKINOPENGLPIPELINEMATFX - 1] =
        _rpSkinOpenGLPipelineCreate(rpSKINTYPEMATFX, _rpMatFXOpenGLAllInOneRenderCB);

    return TRUE;
}

RpAtomic *_rpSkinPipelinesAttach(RpAtomic *atomic, RpSkinType type)
{
    RpSkinOpenGLPipeline pipelineIdx;
    RxPipeline *skinPipeline;

    switch (type)
    {
    case rpSKINTYPEGENERIC:
        pipelineIdx = rpSKINOPENGLPIPELINEGENERIC;
        break;
    case rpSKINTYPEMATFX:
        pipelineIdx = rpSKINOPENGLPIPELINEMATFX;
        break;
    default:
        if (RpAtomicGetPluginOffset(rwID_MATERIALEFFECTSPLUGIN) > 0 && RpMatFXAtomicQueryEffects(atomic))
            pipelineIdx = rpSKINOPENGLPIPELINEMATFX;
        else
            pipelineIdx = rpSKINOPENGLPIPELINEGENERIC;
        break;
    }

    skinPipeline = _rpSkinGlobals.platform.pipelines[pipelineIdx - 1];
    RpAtomicSetPipeline(atomic, skinPipeline);

    return atomic;
}
