// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../../../src/pipe/p2/p2core.h"
#include "../../bageomet.h"

// defined in bapipew.cpp; that this header declares them is unconfirmed
const RpGeometry *RpGeometryIsCorrectlySorted(const RpGeometry *geometry, RwBool *result);
RpGeometry *RpGeometrySortByMaterial(const RpGeometry *source, RpGeometrySortByMaterialCallBack callback);
RxPipeline *RpWorldSetDefaultSectorPipeline(RxPipeline *pipeline);
RxPipeline *RpAtomicSetDefaultPipeline(RxPipeline *pipeline);
RxPipeline *RpMaterialSetDefaultPipeline(RxPipeline *pipeline);
void _rpWorldPipelineClose();
RwBool _rpWorldPipelineOpen();
RwBool _rpWorldPipeAttach();
