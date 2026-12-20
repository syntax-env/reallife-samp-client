#include "effectPipesMBR.h"
#include <string.h>
#include "matfxplatform.h"
#include "../effectPipes.h"
#include "../rpmatfx.h"
#include "../../../driver/mbr/baintogl.h"
#include "../../../driver/mbr/barstate.h"
#include "../../../gl2toes2/emuinternal.h"
#include "../../../gl2toes2/stubbedgl.h"
#include "../../../src/bacamera.h"
#include "../../../src/pipe/p2/p2core.h"
#include "../../../src/pipe/p2/p2define.h"
#include "../../../src/pipe/p2/p2stdcls.h"
#include "../../../src/plcore/balibtyp.h"
#include "../../../world/baclump.h"
#include "../../../world/basector.h"
#include "../../../world/pipe/p2/mbr/nodeOpenGLAtomicAllInOne.h"
#include "../../../world/pipe/p2/mbr/nodeOpenGLWorldSectorAllInOne.h"
#include "../../../world/pipe/p2/mbr/opengllights.h"

// defined in Code/win/osw.cpp (its header isn't in the DWARF)
int GetMobileEffectSetting();
// defined in driver/mbr/bautilgl.cpp (its header isn't in the DWARF)
void _rwOpenGLApplyRwMatrix(RwMatrix *matrix);

// RenderWare's (not in the DWARF)
#define rwID_MATERIALEFFECTSPLUGIN MAKECHUNKID(rwVENDORID_CRITERIONTK, 0x20)

static RxPipeline *openglMatFXAtomicPipeline;
static RxPipeline *openglMatFXWorldSectorPipeline;
static RwTexCoords *openglBumpMapUVData;

_rpMatFXOpenGLEnvMapRenderCB _rpMatFXOpenGLEnvMapRender;
_rpMatFXOpenGLBumpMapRenderCB _rpMatFXOpenGLBumpMapRender;
_rpMatFXOpenGLDualRenderCB _rpMatFXOpenGLDualRender;
_rpMatFXOpenGLUVAnimRenderCB _rpMatFXOpenGLUVAnimRender;

static RxPipeline *openglMatFXWorldSectorPipelineCreate();
static void openglMatFXEnvMapRenderMP(RxOpenGLMeshInstanceData *instanceData, RwTexture *baseTexture,
                                      const RwUInt32 flags, const void *envMapDataVoid);
static void openglMatFXBumpMapRenderMP(RxOpenGLMeshInstanceData *instanceData, RwTexture *baseTexture,
                                       const RwUInt32 flags, const void *bumpMapDataVoid, const void *envMapDataVoid);
static void openglMatFXDualRenderMP(RxOpenGLMeshInstanceData *instanceData, RwTexture *baseTexture,
                                    const RwUInt32 flags, const void *dualDataVoid);
static void openglUVAnimRender(RxOpenGLMeshInstanceData *instanceData, RwTexture *baseTexture, const RwUInt32 flags,
                               const void *uvanimDataVoid);

RwBool _rpMatFXPipelinesCreate()
{
    openglMatFXAtomicPipeline = _rpMatFXOpenGLAtomicPipelineCreate();
    openglMatFXWorldSectorPipeline = openglMatFXWorldSectorPipelineCreate();

    _rpMatFXOpenGLEnvMapRender = openglMatFXEnvMapRenderMP;
    _rpMatFXOpenGLBumpMapRender = openglMatFXBumpMapRenderMP;
    _rpMatFXOpenGLDualRender = openglMatFXDualRenderMP;
    _rpMatFXOpenGLUVAnimRender = openglUVAnimRender;

    return TRUE;
}

RwBool _rpMatFXPipelinesDestroy()
{
    if (openglBumpMapUVData)
    {
        RwFree(openglBumpMapUVData);
        openglBumpMapUVData = NULL;
    }

    if (openglMatFXWorldSectorPipeline)
    {
        _rxPipelineDestroy(openglMatFXWorldSectorPipeline);
        openglMatFXWorldSectorPipeline = NULL;
    }

    if (openglMatFXAtomicPipeline)
    {
        _rxPipelineDestroy(openglMatFXAtomicPipeline);
        openglMatFXAtomicPipeline = NULL;
    }

    return TRUE;
}

RpAtomic *_rpMatFXPipelineAtomicSetup(RpAtomic *atomic)
{
    RpAtomicSetPipeline(atomic, openglMatFXAtomicPipeline);

    return atomic;
}

RpWorldSector *_rpMatFXPipelineWorldSectorSetup(RpWorldSector *worldSector)
{
    worldSector->pipeline = openglMatFXWorldSectorPipeline;

    return worldSector;
}

RwTexture *_rpMatFXSetupBumpMapTexture(const RwTexture *baseTexture, const RwTexture *effectTexture)
{
    RwTexture *texture;

    texture = _rpMatFXTextureMaskCreate(baseTexture, effectTexture);

    return texture;
}

RwBool _rpMatFXSetupDualRenderState(MatFXDualData *dualData, RwRenderState nState)
{
    return TRUE;
}

RxPipeline *RpMatFXGetOpenGLPipeline(RpMatFXOpenGLPipeline openglPipeline)
{
    RxPipeline *pipeline;

    switch (openglPipeline)
    {
    case rpMATFXOPENGLATOMICPIPELINE:
        pipeline = openglMatFXAtomicPipeline;
        break;

    case rpMATFXOPENGLWORLDSECTORPIPELINE:
        pipeline = openglMatFXWorldSectorPipeline;
        break;

    default:
        pipeline = NULL;
        break;
    }

    return pipeline;
}

void _rpMatFXOpenGLAllInOneRenderCB(RwResEntry *repEntry, void *object, const RwUInt8 type, const RwUInt32 flags)
{
    RxOpenGLResEntryHeader *resEntryHeader;
    RxOpenGLMeshInstanceData *instanceData;
    RwUInt16 numMeshes;

    resEntryHeader = (RxOpenGLResEntryHeader *)(repEntry + 1);
    instanceData = (RxOpenGLMeshInstanceData *)(resEntryHeader + 1);
    numMeshes = resEntryHeader->numMeshes;

    while (numMeshes--)
    {
        const RwRGBA *matColor = RpMaterialGetColor(instanceData->material);
        const rpMatFXMaterialData *matfxData;
        RpMatFXMaterialFlags effectType;

        if (instanceData->vertexAlpha || 0xFF != matColor->alpha)
        {
            if (0 == matColor->alpha)
            {
                instanceData++;
                continue;
            }

            _rwOpenGLSetRenderState(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);
        }
        else
        {
            _rwOpenGLSetRenderState(rwRENDERSTATEVERTEXALPHAENABLE, (void *)FALSE);
        }

        if (_rwOpenGLLightingEnabled)
        {
            _rwOpenGLLightsSetMaterialProperties(instanceData->material, flags);
        }
        else
        {
            if (_rwOpenGLColorMaterialEnabled)
            {
                emu_glDisable(GL_COLOR_MATERIAL);
                _rwOpenGLColorMaterialEnabled = FALSE;
            }

            // rx's name, as in RenderWare's other render callbacks: this unit's DWARF has RxGeometryFlag here, not RpGeometryFlag
            if (!(flags & rxGEOMETRY_PRELIT))
            {
                emu_glColor4fv(_rwOpenGLOpaqueBlack);
            }
        }

        matfxData = *MATFXMATERIALGETDATA(instanceData->material);

        if (!matfxData)
        {
            effectType = rpMATFXEFFECTNULL;
        }
        else
        {
            effectType = matfxData->flags;
        }

        switch (effectType)
        {
        case rpMATFXEFFECTBUMPMAP:
        {
            const MatFXBumpMapData *bumpMapData =
                &(*MATFXMATERIALGETDATA(instanceData->material))->data[rpSECONDPASS].data.bumpMap;

            _rpMatFXOpenGLBumpMapRender(instanceData, instanceData->material->texture, flags, bumpMapData, NULL);
            break;
        }

        case rpMATFXEFFECTENVMAP:
        {
            const MatFXEnvMapData *envMapData =
                &(*MATFXMATERIALGETDATA(instanceData->material))->data[rpSECONDPASS].data.envMap;

            _rpMatFXOpenGLEnvMapRender(instanceData, instanceData->material->texture, flags, envMapData);
            break;
        }

        case rpMATFXEFFECTBUMPENVMAP:
        {
            const MatFXEnvMapData *envMapData =
                &(*MATFXMATERIALGETDATA(instanceData->material))->data[rpTHIRDPASS].data.envMap;
            const MatFXBumpMapData *bumpMapData =
                &(*MATFXMATERIALGETDATA(instanceData->material))->data[rpSECONDPASS].data.bumpMap;

            _rpMatFXOpenGLBumpMapRender(instanceData, instanceData->material->texture, flags, bumpMapData, envMapData);
            break;
        }

        case rpMATFXEFFECTDUAL:
        {
            const MatFXDualData *dualData =
                &(*MATFXMATERIALGETDATA(instanceData->material))->data[rpSECONDPASS].data.dual;

            _rpMatFXOpenGLDualRender(instanceData, instanceData->material->texture, flags, dualData);
            break;
        }

        case rpMATFXEFFECTUVTRANSFORM:
        {
            const MatFXUVAnimData *uvanimData =
                &(*MATFXMATERIALGETDATA(instanceData->material))->data[rpSECONDPASS].data.uvAnim;

            _rpMatFXOpenGLUVAnimRender(instanceData, instanceData->material->texture, flags, uvanimData);
            break;
        }

        default:
            _rpMatFXOpenGLDefaultRender(instanceData, instanceData->material->texture, flags);
            break;
        }

        instanceData++;
    }
}

RxPipeline *_rpMatFXOpenGLAtomicPipelineCreate()
{
    RxPipeline *pipe;

    pipe = RxPipelineCreate();

    if (pipe)
    {
        RxLockedPipe *lockedPipe;

        pipe->pluginId = rwID_MATERIALEFFECTSPLUGIN;

        lockedPipe = RxPipelineLock(pipe);

        if (lockedPipe)
        {
            RxNodeDefinition *allinoneNodeDef = RxNodeDefinitionGetOpenGLAtomicAllInOne();
            RxPipelineNode *allinonePipeNode;

            lockedPipe = RxLockedPipeAddFragment(lockedPipe, NULL, allinoneNodeDef, NULL);
            lockedPipe = RxLockedPipeUnlock(lockedPipe);

            allinonePipeNode = RxPipelineFindNodeByName(pipe, allinoneNodeDef->name, NULL, NULL);

            RxOpenGLAllInOneSetRenderCallBack(allinonePipeNode, _rpMatFXOpenGLAllInOneRenderCB);
            RxOpenGLAllInOneSetInstanceDLandVA(allinonePipeNode, TRUE);

            return pipe;
        }

        _rxPipelineDestroy(pipe);
    }

    return NULL;
}

void _rpMatFXOpenGLDefaultRender(RxOpenGLMeshInstanceData *instanceData, RwTexture *baseTexture, const RwUInt32 flags)
{
    if (flags & (rpGEOMETRYTEXTURED | rpGEOMETRYTEXTURED2))
    {
        if (baseTexture)
        {
            RwRaster *baseRaster = RwTextureGetRaster(baseTexture);

            _rwOpenGLSetRenderStateNoExtras(rwRENDERSTATETEXTURERASTER, (void *)baseRaster);
            _rwOpenGLSetRenderState(rwRENDERSTATETEXTUREFILTER, (void *)RwTextureGetFilterMode(baseTexture));
        }
        else
        {
            _rwOpenGLSetRenderState(rwRENDERSTATETEXTURERASTER, NULL);
        }
    }
    else
    {
        _rwOpenGLSetRenderState(rwRENDERSTATETEXTURERASTER, NULL);
    }

    instanceData->DrawStored();
}

static RxPipeline *openglMatFXWorldSectorPipelineCreate()
{
    RxPipeline *pipe;

    pipe = RxPipelineCreate();

    if (pipe)
    {
        RxLockedPipe *lockedPipe;

        pipe->pluginId = rwID_MATERIALEFFECTSPLUGIN;

        lockedPipe = RxPipelineLock(pipe);

        if (lockedPipe)
        {
            RxNodeDefinition *allinoneNodeDef;
            RxPipelineNode *allinonePipeNode;

            lockedPipe =
                RxLockedPipeAddFragment(lockedPipe, NULL, RxNodeDefinitionGetOpenGLWorldSectorAllInOne(), NULL);
            lockedPipe = RxLockedPipeUnlock(lockedPipe);

            allinoneNodeDef = RxNodeDefinitionGetOpenGLWorldSectorAllInOne();
            allinonePipeNode = RxPipelineFindNodeByName(pipe, allinoneNodeDef->name, NULL, NULL);

            RxOpenGLAllInOneSetRenderCallBack(allinonePipeNode, _rpMatFXOpenGLAllInOneRenderCB);
            RxOpenGLAllInOneSetInstanceDLandVA(allinonePipeNode, TRUE);

            return pipe;
        }

        _rxPipelineDestroy(pipe);
    }

    return NULL;
}

static void openglMatFXApplyEnvMapES2(RxOpenGLMeshInstanceData *instanceData, const MatFXEnvMapData *envMapData)
{
    static const RwMatrix texMat = {{0.5f, 0.0f, 0.0f}, 0, {0.0f, -0.5f, 0.0f}, 0,
                                    {0.0f, 0.0f, 1.0f}, 0, {0.5f, 0.5f, 0.0f},  0};

    RwTexture *envMapTexture;
    RwRaster *envMapRaster;

    envMapTexture = envMapData->texture;
    envMapRaster = RwTextureGetRaster(envMapTexture);

    if (GetMobileEffectSetting())
    {
        emu_SetEnvMap(RASTEREXTFROMRASTER(envMapRaster)->tex, envMapData->coef, 0);
    }

    emu_glMatrixMode(GL_TEXTURE);
    emu_glPushMatrix();
    emu_glLoadIdentity();

    if (envMapData->frame && !emu_ArraysGetShareResource())
    {
        RwCamera *camera;
        RwFrame *camFrame;
        const RwMatrix *camLTM;
        RwMatrix *tmpMatrix;
        RwMatrix *result;

        tmpMatrix = RwMatrixCreate();
        result = RwMatrixCreate();

        camera = RwCameraGetCurrentCamera();
        camFrame = RwCameraGetFrame(camera);
        camLTM = RwFrameGetLTM(camFrame);

        *tmpMatrix = *camLTM;
        tmpMatrix->flags = 0;
        tmpMatrix->pos.x = 0.5f;
        tmpMatrix->pos.y = 0.5f;
        tmpMatrix->pos.z = 0.0f;

        RwMatrixMultiply(result, tmpMatrix, &texMat);
        _rwOpenGLApplyRwMatrix(result);

        RwMatrixDestroy(tmpMatrix);
        RwMatrixDestroy(result);
    }
}

// Only sizes the bump map's UV buffer in this build: the per-vertex calculation the locals were for isn't compiled in
static RwBool openglMatFXCalcBumpUVs(RxOpenGLMeshInstanceData *instanceData, const MatFXBumpMapData *bumpMapData)
{
    static RwUInt32 lastBumpUVDataSize = 0;
    RwUInt32 numVerts;
    RpMaterial *material;  // material and inds are unused, as in the original (its DWARF lists them)
    RwUInt8 *processedFlags;
    RwUInt16 *inds;
    RwUInt32 texCoordsOffset = sizeof(RwV3d);

    numVerts = instanceData->numVertices;

    processedFlags = (RwUInt8 *)RwMalloc(numVerts, 0);
    memset(processedFlags, 0, numVerts);

    if (numVerts > lastBumpUVDataSize)
    {
        if (openglBumpMapUVData)
        {
            RwFree(openglBumpMapUVData);
        }

        openglBumpMapUVData = (RwTexCoords *)RwMalloc(numVerts * sizeof(RwTexCoords), 0);
        lastBumpUVDataSize = numVerts;
    }

    RwFree(processedFlags);

    return TRUE;
}

static void openglMatFXEnvMapRenderMP(RxOpenGLMeshInstanceData *instanceData, RwTexture *baseTexture,
                                      const RwUInt32 flags, const void *envMapDataVoid)
{
    const MatFXEnvMapData *envMapData = (const MatFXEnvMapData *)envMapDataVoid;
    RwTexture *envMapTexture = envMapData->texture;

    if (envMapTexture)
    {
        openglMatFXApplyEnvMapES2(instanceData, envMapData);

        // _rpMatFXOpenGLDefaultRender's body, spelled out (the original's line table and its matRaster local)
        if (flags & (rpGEOMETRYTEXTURED | rpGEOMETRYTEXTURED2))
        {
            if (baseTexture)
            {
                RwRaster *matRaster;

                matRaster = RwTextureGetRaster(baseTexture);

                _rwOpenGLSetRenderStateNoExtras(rwRENDERSTATETEXTURERASTER, (void *)matRaster);

                _rwOpenGLSetRenderState(rwRENDERSTATETEXTUREFILTER, (void *)RwTextureGetFilterMode(baseTexture));
            }
            else
            {
                _rwOpenGLSetRenderState(rwRENDERSTATETEXTURERASTER, NULL);
            }
        }
        else
        {
            _rwOpenGLSetRenderState(rwRENDERSTATETEXTURERASTER, NULL);
        }

        instanceData->DrawStored();

        emu_ResetEnvMap();
        emu_glPopMatrix();
        emu_glMatrixMode(GL_MODELVIEW);
    }
    else
    {
        _rpMatFXOpenGLDefaultRender(instanceData, baseTexture, flags);
    }
}

static void openglMatFXBumpMapRenderMP(RxOpenGLMeshInstanceData *instanceData, RwTexture *baseTexture,
                                       const RwUInt32 flags, const void *bumpMapDataVoid, const void *envMapDataVoid)
{
    const MatFXBumpMapData *bumpMapData = (const MatFXBumpMapData *)bumpMapDataVoid;
    const MatFXEnvMapData *envMapData = (const MatFXEnvMapData *)envMapDataVoid;
    RwTexture *bumpTexture = bumpMapData->texture;
    RwTexture *envMapTexture;
    RwUInt32 envMapCoeff;
    RwBool vertexAlphaEnabled;
    RwBlendFunction srcBlend;
    RwBlendFunction destBlend;
    RwBool zWriteEnabled;
    GLboolean alphaTestEnabled;

    if (bumpTexture)
    {
        RwRaster *bumpRaster = RwTextureGetRaster(bumpTexture);

        _rwOpenGLSetRenderStateNoExtras(rwRENDERSTATETEXTURERASTER, (void *)bumpRaster);
        _rwOpenGLSetRenderState(rwRENDERSTATETEXTUREFILTER, (void *)RwTextureGetFilterMode(bumpTexture));

        _rwOpenGLGetRenderState(rwRENDERSTATEVERTEXALPHAENABLE, (void *)&vertexAlphaEnabled);
        _rwOpenGLGetRenderState(rwRENDERSTATESRCBLEND, (void *)&srcBlend);
        _rwOpenGLGetRenderState(rwRENDERSTATEDESTBLEND, (void *)&destBlend);

        _rwOpenGLSetRenderState(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);
        _rwOpenGLSetRenderState(rwRENDERSTATESRCBLEND, (void *)rwBLENDINVSRCALPHA);
        _rwOpenGLSetRenderState(rwRENDERSTATEDESTBLEND, (void *)rwBLENDZERO);

        alphaTestEnabled = emu_glIsEnabled(GL_ALPHA_TEST);
        emu_glDisable(GL_ALPHA_TEST);

        instanceData->DrawStored();

        _rwOpenGLGetRenderState(rwRENDERSTATEZWRITEENABLE, (void *)&zWriteEnabled);

        _rwOpenGLSetRenderState(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
        _rwOpenGLSetRenderState(rwRENDERSTATEDESTBLEND, (void *)rwBLENDONE);
        _rwOpenGLSetRenderState(rwRENDERSTATEZWRITEENABLE, (void *)FALSE);

        openglMatFXCalcBumpUVs(instanceData, bumpMapData);

        instanceData->DrawStored();

        if (alphaTestEnabled)
        {
            emu_glEnable(GL_ALPHA_TEST);
        }

        _rwOpenGLSetRenderState(rwRENDERSTATEVERTEXALPHAENABLE, (void *)vertexAlphaEnabled);
        _rwOpenGLSetRenderState(rwRENDERSTATESRCBLEND, (void *)srcBlend);
        _rwOpenGLSetRenderState(rwRENDERSTATEDESTBLEND, (void *)destBlend);
        _rwOpenGLSetRenderState(rwRENDERSTATEZWRITEENABLE, (void *)zWriteEnabled);
    }
    else
    {
        _rpMatFXOpenGLDefaultRender(instanceData, baseTexture, flags);
    }
}

static void openglMatFXDualRenderMP(RxOpenGLMeshInstanceData *instanceData, RwTexture *baseTexture,
                                    const RwUInt32 flags, const void *dualDataVoid)
{
    const MatFXDualData *dualData = (const MatFXDualData *)dualDataVoid;
    RwTexture *dualTexture;

    _rpMatFXOpenGLDefaultRender(instanceData, baseTexture, flags);

    dualTexture = dualData->texture;

    if (dualTexture)
    {
        RwBool vertexAlphaEnabled;
        RwBlendFunction srcBlend;
        RwBlendFunction destBlend;
        RwBool zWriteEnabled;

        _rwOpenGLGetRenderState(rwRENDERSTATEVERTEXALPHAENABLE, (void *)&vertexAlphaEnabled);
        _rwOpenGLGetRenderState(rwRENDERSTATESRCBLEND, (void *)&srcBlend);
        _rwOpenGLGetRenderState(rwRENDERSTATEDESTBLEND, (void *)&destBlend);
        _rwOpenGLGetRenderState(rwRENDERSTATEZWRITEENABLE, (void *)&zWriteEnabled);

        _rwOpenGLSetRenderState(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);
        _rwOpenGLSetRenderState(rwRENDERSTATESRCBLEND, (void *)dualData->srcBlendMode);
        _rwOpenGLSetRenderState(rwRENDERSTATEDESTBLEND, (void *)dualData->dstBlendMode);
        _rwOpenGLSetRenderState(rwRENDERSTATEZWRITEENABLE, (void *)FALSE);

        if (flags & (rpGEOMETRYTEXTURED | rpGEOMETRYTEXTURED2))
        {
            RwRaster *dualRaster = RwTextureGetRaster(dualTexture);

            _rwOpenGLSetRenderStateNoExtras(rwRENDERSTATETEXTURERASTER, (void *)dualRaster);
            _rwOpenGLSetRenderState(rwRENDERSTATETEXTUREFILTER, (void *)RwTextureGetFilterMode(dualTexture));
        }
        else
        {
            _rwOpenGLSetRenderState(rwRENDERSTATETEXTURERASTER, NULL);
        }

        instanceData->DrawStored();

        _rwOpenGLSetRenderState(rwRENDERSTATEVERTEXALPHAENABLE, (void *)vertexAlphaEnabled);
        _rwOpenGLSetRenderState(rwRENDERSTATESRCBLEND, (void *)srcBlend);
        _rwOpenGLSetRenderState(rwRENDERSTATEDESTBLEND, (void *)destBlend);
        _rwOpenGLSetRenderState(rwRENDERSTATEZWRITEENABLE, (void *)zWriteEnabled);
    }
}

static void openglUVAnimRender(RxOpenGLMeshInstanceData *instanceData, RwTexture *baseTexture, const RwUInt32 flags,
                               const void *uvanimDataVoid)
{
    const MatFXUVAnimData *uvanimData = (const MatFXUVAnimData *)uvanimDataVoid;

    if (uvanimData->baseTransform && !rwMatrixTestFlags(uvanimData->baseTransform, rwMATRIXINTERNALIDENTITY))
    {
        emu_SetTextureMatrixEnabled((float *)uvanimData->baseTransform, TRUE);
        _rpMatFXOpenGLDefaultRender(instanceData, baseTexture, flags);
        emu_SetTextureMatrixEnabled(NULL, FALSE);
    }
    else
    {
        _rpMatFXOpenGLDefaultRender(instanceData, baseTexture, flags);
    }
}
