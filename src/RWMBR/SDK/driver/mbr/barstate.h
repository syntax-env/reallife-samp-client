// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../../os/mbr/ostypes.h"
#include "../../src/plcore/baimmedi.h"

// functions (defined in barstate.cpp)
RwUInt8 _rwOpenGLSetActiveTextureUnit(const RwUInt8 textureUnit);
RwBool _rwOpenGLSetRenderStateNoExtras(RwRenderState state, void *param);
RwBool _rwOpenGLSetRenderState(RwRenderState state, void *param);
RwBool _rwOpenGLGetRenderState(RwRenderState state, void *param);
