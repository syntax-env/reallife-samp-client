#pragma once

#include "../../os/mbr/ostypes.h"
#include "matfx.h"
#include "mbr/effectPipesMBR.h"
#include "../../src/baframe.h"
#include "../../src/batextur.h"
#include "../../src/plcore/bamatrix.h"

typedef struct rpMatFXMaterialData rpMatFXMaterialData;

enum MatFXPass
{
    rpSECONDPASS,
    rpTHIRDPASS,
    rpMAXPASS,
};

typedef struct MatFXBumpMapData MatFXBumpMapData;

typedef struct MatFXEnvMapData MatFXEnvMapData;

struct MatFXEnvMapData
{
    RwFrame *frame;
    RwTexture *texture;
    RwReal coef;
    RwBool useFrameBufferAlpha;
};

typedef struct MatFXUVAnimData MatFXUVAnimData;

struct MatFXUVAnimData
{
    RwMatrix *baseTransform;
    RwMatrix *dualTransform;
};

typedef struct MatFXDualData MatFXDualData;

typedef union MatFXEffectUnion MatFXEffectUnion;

union MatFXEffectUnion
{
    MatFXBumpMapData bumpMap;
    MatFXEnvMapData envMap;
    MatFXDualData dual;
    MatFXUVAnimData uvAnim;
};

typedef struct MatFXEffectData MatFXEffectData;

struct MatFXEffectData
{
    MatFXEffectUnion data;
    RpMatFXMaterialFlags flag;
};

struct rpMatFXMaterialData
{
    MatFXEffectData data[2];
    RpMatFXMaterialFlags flags;
};
