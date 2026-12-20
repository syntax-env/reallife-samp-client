#include "CarFXRenderer.h"
#include "MBR/CustomCarEnvMapPipeline.h"
#include "../Clothes/ClothesBuilder.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../RwStuff/TxdStore.h"

// defined in PipelinePlugin.cpp
const uint32 GetPipelineID(RpAtomic *pAtomic);

RwTexture *CCarFXRenderer::ms_aDirtTextures[NUM_DIRT_TEXTURES];

RwBool CCarFXRenderer::Initialise()
{
    if (!CCustomCarEnvMapPipeline::CreatePipe())
        return FALSE;

    return TRUE;
}

void CCarFXRenderer::Shutdown()
{
    for (int32 i = 0; i < NUM_DIRT_TEXTURES; i++)
    {
        if (ms_aDirtTextures[i])
        {
            RwTextureDestroy(ms_aDirtTextures[i]);
            ms_aDirtTextures[i] = NULL;
        }
    }

    CCustomCarEnvMapPipeline::DestroyPipe();
}

RwBool CCarFXRenderer::RegisterPlugins()
{
    if (!CCustomCarEnvMapPipeline::RegisterPlugin())
        return FALSE;

    return TRUE;
}

void CCarFXRenderer::PreRenderUpdate()
{
    CCustomCarEnvMapPipeline::PreRenderUpdate();
}

RpAtomic *CCarFXRenderer::CustomCarPipeAtomicSetup(RpAtomic *pAtomic)
{
    return CCustomCarEnvMapPipeline::CustomPipeAtomicSetup(pAtomic);
}

static RpAtomic *customCarPipelineSetupAtomicCB(RpAtomic *pAtomic, void *data)
{
    return CCarFXRenderer::CustomCarPipeAtomicSetup(pAtomic);
}

RpClump *CCarFXRenderer::CustomCarPipeClumpSetup(RpClump *pClump)
{
    RpClumpForAllAtomics(pClump, customCarPipelineSetupAtomicCB, NULL);

    return pClump;
}

RpAtomic *CCarFXRenderer::SetCustomFXAtomicRenderPipelinesVMICB(RpAtomic *pAtomic, void *pData)
{
    CustomCarPipeAtomicSetup(pAtomic);

    return pAtomic;
}

RwBool CCarFXRenderer::IsCCPCPipelineAttached(RpAtomic *pAtomic)
{
    uint32 pipeID = GetPipelineID(pAtomic);
    return pipeID == CUSTOM_CAR_ENVMAP_PIPE_ID;
}

void CCarFXRenderer::SetFxEnvMapLightMult(float m)
{
    CCustomCarEnvMapPipeline::SetEnvMapLightingMult(m);
}

float CCarFXRenderer::GetFxEnvMapLightMult()
{
    return CCustomCarEnvMapPipeline::GetEnvMapLightingMult();
}

RwBool CCarFXRenderer::InitialiseDirtTexture()
{
    int32 vehicleTxdId = CTxdStore::FindTxdSlot("vehicle");
    CTxdStore::PushCurrentTxd();
    CTxdStore::SetCurrentTxd(vehicleTxdId, NULL);

    RwTexture *pDirtTex = RwTextureRead("vehiclegrunge256", NULL);
    RwTextureSetFilterMode(pDirtTex, rwFILTERLINEAR);

    RwRaster *pOldDirtRaster = RwTextureGetRaster(pDirtTex);

    const int32 drDepth = 4;
    const int32 drWidth = RwRasterGetWidth(pOldDirtRaster);
    const int32 drHeight = RwRasterGetHeight(pOldDirtRaster);

    for (int32 i = 0; i < NUM_DIRT_TEXTURES; i++)
    {
        ms_aDirtTextures[i] = CClothesBuilder::CopyTexture(pDirtTex);
        RwTextureSetName(ms_aDirtTextures[i], "vehiclegrunge256");

        RwRaster *pDirtRaster = RwTextureGetRaster(ms_aDirtTextures[i]);
        RwUInt8 *pPixelData = RwRasterLock(pDirtRaster, 0, rwRASTERLOCKREADWRITE);

        UInt32 pixelIndex = 0;
        float scale, invScale;

        // texture i fades the grunge from white (i = 0, clean) towards the full texture: each colour is i/16 of
        // the grunge's and (NUM_DIRT_TEXTURES - i)/16 of white (the alpha is left as it is)
        for (int j = 0; j < drHeight; j++)
        {
            for (int k = 0; k < drWidth; k++)
            {
                pixelIndex = (j * drWidth + k) * drDepth;

                pPixelData[pixelIndex] =
                    pPixelData[pixelIndex] * i / NUM_DIRT_TEXTURES + (NUM_DIRT_TEXTURES - i) * 255 / NUM_DIRT_TEXTURES;
                pPixelData[pixelIndex + 1] = pPixelData[pixelIndex + 1] * i / NUM_DIRT_TEXTURES +
                                             (NUM_DIRT_TEXTURES - i) * 255 / NUM_DIRT_TEXTURES;
                pPixelData[pixelIndex + 2] = pPixelData[pixelIndex + 2] * i / NUM_DIRT_TEXTURES +
                                             (NUM_DIRT_TEXTURES - i) * 255 / NUM_DIRT_TEXTURES;
            }
        }

        RwRasterUnlock(pDirtRaster);
    }

    CTxdStore::PopCurrentTxd();

    return TRUE;
}

// pData is the dirt level: the index of the dirt texture to use
RpMaterial *CCarFXRenderer::MaterialRemapDirtCB(RpMaterial *pMaterial, void *pData)
{
    UInt32 dirtLevel = (UInt32)(u_native)pData;
    RwTexture *pTexture = RpMaterialGetTexture(pMaterial);

    if (pTexture && !rwstrcmp(RwTextureGetName(pTexture), "vehiclegrunge256"))
        RpMaterialSetTexture(pMaterial, ms_aDirtTextures[dirtLevel]);

    return pMaterial;
}

RpAtomic *CCarFXRenderer::AtomicRemapDirtCB(RpAtomic *pAtomic, void *pData)
{
    RpGeometry *pGeom = RpAtomicGetGeometry(pAtomic);
    RpGeometryForAllMaterials(pGeom, MaterialRemapDirtCB, pData);

    return pAtomic;
}

void CCarFXRenderer::RemapDirt(CVehicleModelInfo *pModelInfo, UInt32 dirtLevel)
{
    // every slot of the model's dirt materials (m_aDirtMaterials)
    for (int32 i = 0; i < 64; i++)
    {
        RpMaterial *pMaterial = pModelInfo->GetDirtMaterial(i);

        if (pMaterial)
            RpMaterialSetTexture(pMaterial, ms_aDirtTextures[dirtLevel]);
    }
}
