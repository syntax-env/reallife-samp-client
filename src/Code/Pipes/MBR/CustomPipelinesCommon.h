#pragma once

#include "../../Core/dma.h"
#include "../../../RWMBR/SDK/world/bamateri.h"

// the pass configuration is kept in the material's specular surface property: the passes CustomPipeMaterialSetup
// finds the material needs (names ours, not the original's (unconfirmed))
#define CARFX_ENVMAP1_PASS_BIT 0x1  // an environment map
#define CARFX_ENVMAP2_PASS_BIT 0x2  // an environment map on a texture named "x..." (IsTextureUsingEnvMap2FX)
#define CARFX_SPECMAP_PASS_BIT 0x4  // a specular map
#define CARFX_PASS_BITS 0x7
#define CBMATFX_ENVMAP_PASS_BIT 0x1  // an environment map
#define CBMATFX_PASS_BITS 0x7

inline uint32 CARFX_GET_PASS_CFG(RpMaterial *pMAT)
{
    const uint32 passMask = *(uint32 *)&pMAT->surfaceProps.specular;
    return passMask;
}

inline void CARFX_SET_PASS_CFG(RpMaterial *pMAT, uint32 passMask)
{
    *(uint32 *)&pMAT->surfaceProps.specular = passMask;
}

inline uint32 CBMATFX_GET_PASS_CFG(RpMaterial *pMAT)
{
    const uint32 passMask = *(uint32 *)&pMAT->surfaceProps.specular;
    return passMask;
}

inline void CBMATFX_SET_PASS_CFG(RpMaterial *pMAT, uint32 passMask)
{
    *(uint32 *)&pMAT->surfaceProps.specular = passMask;
}
