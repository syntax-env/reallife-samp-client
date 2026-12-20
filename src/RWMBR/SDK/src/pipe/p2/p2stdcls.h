// Partial: declarations are added as decompiled units need them.
#pragma once

#include "p2core.h"

typedef struct RxCamSpace3DVertex RxCamSpace3DVertex;

typedef struct RxMeshStateVector RxMeshStateVector;

enum RxGeometryFlag
{
    rxGEOMETRY_TRISTRIP = 1,
    rxGEOMETRY_POSITIONS,
    rxGEOMETRY_TEXTURED = 4,
    rxGEOMETRY_PRELIT = 8,
    rxGEOMETRY_NORMALS = 16,
    rxGEOMETRY_LIGHT = 32,
    rxGEOMETRY_MODULATE = 64,
    rxGEOMETRY_TEXTURED2 = 128,
    rxGEOMETRY_COLORED = 256,
    rxGEOMETRY_PRELIT2 = 512,
    rxGEOMETRYFLAGFORCEENUMSIZEINT = 2147483647,
};

// defined in p2stdcls.cpp
extern RxClusterDefinition RxClObjSpace3DVertices;
extern RxClusterDefinition RxClCamSpace3DVertices;
extern RxClusterDefinition RxClScrSpace2DVertices;
extern RxClusterDefinition RxClInterpolants;
extern RxClusterDefinition RxClMeshState;
extern RxClusterDefinition RxClRenderState;
extern RxClusterDefinition RxClIndices;
extern RxClusterDefinition RxClScatter;
extern RxClusterDefinition RxClUVs;
extern RxClusterDefinition RxClVSteps;
extern RxClusterDefinition RxClRGBAs;
extern RxClusterDefinition RxClCamNorms;
extern RxClusterDefinition RxClTriPlanes;
