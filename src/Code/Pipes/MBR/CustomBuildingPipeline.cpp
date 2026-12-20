#include "CustomBuildingPipeline.h"
#include "CustomCarEnvMapPipeline.h"
#include "CustomPipelinesCommon.h"
#include "../../../RWMBR/SDK/driver/mbr/barstate.h"
#include "../../../RWMBR/SDK/gl2toes2/emuinternal.h"
#include "../../../RWMBR/SDK/plugin/matfx/rpmatfx.h"
#include "../../../RWMBR/SDK/src/pipe/p2/p2define.h"
#include "../../../RWMBR/SDK/src/pipe/p2/p2stdcls.h"
#include "../../../RWMBR/SDK/world/pipe/p2/mbr/nodeOpenGLAtomicAllInOne.h"
#include "../../../RWMBR/SDK/world/pipe/p2/mbr/opengllights.h"
#include "../../../RWMBR/SDK/world/pipe/p2/mbr/openglpipe.h"

// defined in PipelinePlugin.cpp
uint32 SetPipelineID(RpAtomic *pAtomic, uint32 pipelineID);

// name ours, not the original's (unconfirmed): the material's slot in the env map plugin
#define ENVMAPPIPEDATAPTRPTR(_material) \
    ((CustomEnvMapPipeMaterialData **)((uint8 *)(_material) + CCustomCarEnvMapPipeline::ms_envMapPluginOffset))

RxPipeline *CCustomBuildingPipeline::ObjPipeline;

CCustomBuildingPipeline::CCustomBuildingPipeline()
{
}

CCustomBuildingPipeline::~CCustomBuildingPipeline()
{
}

RwBool CCustomBuildingPipeline::CreatePipe()
{
    ObjPipeline = CreateCustomObjPipe();
    if (!ObjPipeline)
        return FALSE;

    return TRUE;
}

void CCustomBuildingPipeline::DestroyPipe()
{
    if (ObjPipeline)
    {
        RxPipelineDestroy(ObjPipeline);
        ObjPipeline = NULL;
    }
}

RpMaterial *CCustomBuildingPipeline::CustomPipeMaterialSetup(RpMaterial *pMaterial, void *__unused__)
{
    CBMATFX_SET_PASS_CFG(pMaterial, 0);

    const RpMatFXMaterialFlags effects = RpMatFXMaterialGetEffects(pMaterial);
    if (effects == rpMATFXEFFECTENVMAP)
        SetFxEnvTexture(pMaterial, NULL);

    uint32 passMask = 0;

    if (GetFxEnvShininess(pMaterial) != 0.0f && GetFxEnvTexture(pMaterial))
        passMask |= CBMATFX_ENVMAP_PASS_BIT;

    uint32 matPassMask = CBMATFX_GET_PASS_CFG(pMaterial);
    matPassMask &= ~CBMATFX_PASS_BITS;
    matPassMask |= passMask;
    CBMATFX_SET_PASS_CFG(pMaterial, matPassMask);

    return pMaterial;
}

RpAtomic *CCustomBuildingPipeline::CustomPipeAtomicSetup(RpAtomic *pAtomic)
{
    RpGeometry *pGeometry = RpAtomicGetGeometry(pAtomic);

    RpGeometryForAllMaterials(pGeometry, CustomPipeMaterialSetup, NULL);
    pAtomic->pipeline = ObjPipeline;
    SetPipelineID(pAtomic, CUSTOM_BUILDING_PIPE_ID);

    return pAtomic;
}

void CCustomBuildingPipeline::CustomPipeRenderCB(RwResEntry *repEntry, void *object, RwUInt8 type, RwUInt32 flags)
{
    RxOpenGLResEntryHeader *resEntryHeader;

    RxOpenGLMeshInstanceData *instanceData;

    RwUInt16 numMeshes;

    resEntryHeader = (RxOpenGLResEntryHeader *)(repEntry + 1);

    instanceData = (RxOpenGLMeshInstanceData *)(resEntryHeader + 1);

    numMeshes = resEntryHeader->numMeshes;
    while (numMeshes--)
    {
        const RwRGBA *matColor;

        RwBool vertexAlphaEnabled;

        matColor = RpMaterialGetColor(instanceData->material);

        if (instanceData->vertexAlpha || (0xFF != matColor->alpha))
        {
            vertexAlphaEnabled = TRUE;

            if (0 == matColor->alpha)
            {
                instanceData++;
                continue;
            }

            emu_EnableAlphaModulate((RwReal)matColor->alpha / 255.0f);
        }
        else
        {
            vertexAlphaEnabled = FALSE;
        }

        _rwOpenGLSetRenderState(rwRENDERSTATEVERTEXALPHAENABLE, (void *)vertexAlphaEnabled);

        if (FALSE != _rwOpenGLLightingEnabled)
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

            if (0 == (flags & rxGEOMETRY_PRELIT))
            {
                emu_glColor4fv(_rwOpenGLOpaqueBlack);
            }
        }

        // RenderWare's spelling, rx and rp names mixed: this unit's DWARF lists RpGeometryFlag only after this test (which
        // half was rp's is unconfirmed)
        if (flags & (rxGEOMETRY_TEXTURED | rpGEOMETRYTEXTURED2))
        {
            RwTexture *matTexture;

            matTexture = instanceData->material->texture;
            if (NULL != matTexture)
            {
                RwRaster *matRaster;

                static int i;  // unused; static from the DWARF (function scope, no location)

                matRaster = RwTextureGetRaster(matTexture);

                if (matRaster->privateFlags & rwRASTERSKIPRENDER)
                {
                    if (vertexAlphaEnabled)
                        emu_DisableAlphaModulate();
                    instanceData++;
                    continue;
                }

                _rwOpenGLSetRenderStateNoExtras(rwRENDERSTATETEXTURERASTER, (void *)matRaster);

                _rwOpenGLSetRenderState(rwRENDERSTATETEXTUREFILTER, (void *)RwTextureGetFilterMode(matTexture));
            }
            else
            {
                _rwOpenGLSetRenderState(rwRENDERSTATETEXTURERASTER, (void *)NULL);
            }
        }
        else
        {
            _rwOpenGLSetRenderState(rwRENDERSTATETEXTURERASTER, (void *)NULL);
        }

        instanceData->DrawStored();

        instanceData++;

        if (vertexAlphaEnabled)
        {
            emu_DisableAlphaModulate();
        }
    }
}

RxPipeline *CCustomBuildingPipeline::CreateCustomObjPipe()
{
    RxPipeline *pipe = RxPipelineCreate();
    RxNodeDefinition *nodedef = RxNodeDefinitionGetOpenGLAtomicAllInOne();

    if (pipe)
    {
        RxLockedPipe *lpipe = RxPipelineLock(pipe);
        if (lpipe && RxLockedPipeAddFragment(lpipe, NULL, nodedef, NULL) && RxLockedPipeUnlock(lpipe))
        {
            RxPipelineNode *allinone = RxPipelineFindNodeByName(pipe, nodedef->name, NULL, NULL);

            RxOpenGLAllInOneSetRenderCallBack(allinone, CustomPipeRenderCB);

            pipe->pluginId = CUSTOM_BUILDING_PIPE_ID;
            pipe->pluginData = CUSTOM_BUILDING_PIPE_ID;

            return pipe;
        }

        RxPipelineDestroy(pipe);
    }

    return NULL;
}

// the material's MatFX environment map texture (its second pass's)
static RwTexture *GetFXMatEnvTexture(RpMaterial *pMaterial)
{
    if (!pMaterial)
        return NULL;

    rpMatFXMaterialData *pMaterialData = *MATFXMATERIALGETDATA(pMaterial);

    RwTexture *envTexture = pMaterialData->data[rpSECONDPASS].data.envMap.texture;
    return envTexture;
}

void CCustomBuildingPipeline::SetFxEnvTexture(RpMaterial *pMaterial, RwTexture *fxTexture)
{
    CustomEnvMapPipeMaterialData *pData =
        CCustomCarEnvMapPipeline::DuplicateCustomEnvMapPipeMaterialData(ENVMAPPIPEDATAPTRPTR(pMaterial));
    if (!pData)
        return;

    RwTexture *pTexture = fxTexture;
    if (!pTexture)
        pTexture = GetFXMatEnvTexture(pMaterial);

    pData->pEnvTexture = pTexture;

    if (pTexture)
    {
        RwTextureSetFilterMode(pTexture, rwFILTERLINEAR);
        RwTextureSetAddressing(pTexture, rwTEXTUREADDRESSWRAP);
    }
}

RwTexture *CCustomBuildingPipeline::GetFxEnvTexture(RpMaterial *pMaterial)
{
    CustomEnvMapPipeMaterialData *pData = *ENVMAPPIPEDATAPTRPTR(pMaterial);
    if (pData)
        return pData->pEnvTexture;

    return NULL;
}

void CCustomBuildingPipeline::SetFxEnvScale(RpMaterial *pMaterial, float envScaleX, float envScaleY)
{
    CustomEnvMapPipeMaterialData *pData =
        CCustomCarEnvMapPipeline::DuplicateCustomEnvMapPipeMaterialData(ENVMAPPIPEDATAPTRPTR(pMaterial));
    if (!pData)
        return;

    pData->SetfEnvScaleX(envScaleX);
    pData->SetfEnvScaleY(envScaleY);
}

float CCustomBuildingPipeline::GetFxEnvScaleX(RpMaterial *pMaterial)
{
    CustomEnvMapPipeMaterialData *pData = *ENVMAPPIPEDATAPTRPTR(pMaterial);
    if (!pData)
        return 0.0f;

    return pData->GetfEnvScaleX();
}

float CCustomBuildingPipeline::GetFxEnvScaleY(RpMaterial *pMaterial)
{
    CustomEnvMapPipeMaterialData *pData = *ENVMAPPIPEDATAPTRPTR(pMaterial);
    if (!pData)
        return 0.0f;

    return pData->GetfEnvScaleY();
}

void CCustomBuildingPipeline::SetFxEnvTransScl(RpMaterial *pMaterial, float envTransX, float envTransY)
{
    CustomEnvMapPipeMaterialData *pData =
        CCustomCarEnvMapPipeline::DuplicateCustomEnvMapPipeMaterialData(ENVMAPPIPEDATAPTRPTR(pMaterial));
    if (!pData)
        return;

    pData->SetfEnvTransSclX(envTransX);
    pData->SetfEnvTransSclY(envTransY);
}

float CCustomBuildingPipeline::GetFxEnvTransSclX(RpMaterial *pMaterial)
{
    CustomEnvMapPipeMaterialData *pData = *ENVMAPPIPEDATAPTRPTR(pMaterial);
    if (!pData)
        return 0.0f;

    return pData->GetfEnvTransSclX();
}

float CCustomBuildingPipeline::GetFxEnvTransSclY(RpMaterial *pMaterial)
{
    CustomEnvMapPipeMaterialData *pData = *ENVMAPPIPEDATAPTRPTR(pMaterial);
    if (!pData)
        return 0.0f;

    return pData->GetfEnvTransSclY();
}

void CCustomBuildingPipeline::SetFxEnvShininess(RpMaterial *pMaterial, float envShininess)
{
    CustomEnvMapPipeMaterialData *pData =
        CCustomCarEnvMapPipeline::DuplicateCustomEnvMapPipeMaterialData(ENVMAPPIPEDATAPTRPTR(pMaterial));
    if (pData)
        pData->SetfShininess(envShininess);
}

float CCustomBuildingPipeline::GetFxEnvShininess(RpMaterial *pMaterial)
{
    CustomEnvMapPipeMaterialData *pData = *ENVMAPPIPEDATAPTRPTR(pMaterial);
    if (!pData)
        return 0.0f;

    return pData->GetfShininess();
}
