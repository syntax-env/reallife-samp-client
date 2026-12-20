#include "CustomBuildingDNPipeline.h"
#include "CustomCarEnvMapPipeline.h"
#include "CustomPipelinesCommon.h"
#include "../../RwStuff/MemoryMgr.h"
#include "../../Renderer/specialfx.h"
#include "../../../RWMBR/SDK/driver/mbr/baintogl.h"
#include "../../../RWMBR/SDK/driver/mbr/barstate.h"
#include "../../../RWMBR/SDK/gl2toes2/emuinternal.h"
#include "../../../RWMBR/SDK/gl2toes2/stubbedgl.h"
#include "../../../RWMBR/SDK/plugin/matfx/rpmatfx.h"
#include "../../../RWMBR/SDK/rq/RQRenderTarget.h"
#include "../../../RWMBR/SDK/src/baframe.h"
#include "../../../RWMBR/SDK/src/plcore/bamatrix.h"
#include "../../../RWMBR/SDK/src/pipe/p2/p2define.h"
#include "../../../RWMBR/SDK/src/pipe/p2/p2stdcls.h"
#include "../../../RWMBR/SDK/world/pipe/p2/mbr/nodeOpenGLAtomicAllInOne.h"
#include "../../../RWMBR/SDK/world/pipe/p2/mbr/opengllights.h"
#include "../../../RWMBR/SDK/world/pipe/p2/mbr/openglpipe.h"
#include <stdlib.h>

// defined in PipelinePlugin.cpp
uint32 SetPipelineID(RpAtomic *pAtomic, uint32 pipelineID);
// defined in bautilgl.cpp
void _rwOpenGLApplyRwMatrix(RwMatrix *matrix);

void SwapColors(RpAtomic *at);
RwRGBA *GetExtraColorPtr(RpGeometry *pGeom);
static RwTexture *GetFXMatEnvTexture(RpMaterial *pMaterial);
void SetNormalMatrix(float scaleX, float scaleY, RwV2d offset);
void SetEnvMapTexture(RwTexture *tex, float shininess, float scaleX, float scaleY, RwV2d offset);
void SetReflMap(float shininess);
void ResetEnvMap();

// name ours, not the original's (unconfirmed): the material's slot in the env map plugin
#define ENVMAPPIPEDATAPTRPTR(_material) \
    ((CustomEnvMapPipeMaterialData **)((uint8 *)(_material) + CCustomCarEnvMapPipeline::ms_envMapPluginOffset))
// name ours, not the original's (unconfirmed): the geometry's day and night colour tables
#define DNGEOMEXTENSION(_geometry) \
    ((CDNGeomExtension *)((uint8 *)(_geometry) + CCustomBuildingDNPipeline::ms_extraVertColourPluginOffset))

int32 CCustomBuildingDNPipeline::ms_extraVertColourPluginOffset = -1;
float CCustomBuildingDNPipeline::m_fDNBalanceParam = 1.0f;
uint32 CCustomBuildingDNPipeline::m_AtmDNWorkingIndex;
RwBool CCustomBuildingDNPipeline::m_bCameraChange;
RxPipeline *CCustomBuildingDNPipeline::ObjPipeline;
RwBool CCustomBuildingDNPipeline::m_bDeviceSupportsVS11;

// false while SetEnvMapTexture's texture matrix is pushed (ResetEnvMap pops it); SetReflMap pushes none
static bool doPop;

CCustomBuildingDNPipeline::CCustomBuildingDNPipeline()
{
}

CCustomBuildingDNPipeline::~CCustomBuildingDNPipeline()
{
}

RwBool CCustomBuildingDNPipeline::CreatePipe()
{
    ObjPipeline = CreateCustomObjPipe();
    if (!ObjPipeline)
        return FALSE;

    return TRUE;
}

void CCustomBuildingDNPipeline::DestroyPipe()
{
    if (ObjPipeline)
    {
        RxPipelineDestroy(ObjPipeline);
        ObjPipeline = NULL;
    }
}

RpMaterial *CCustomBuildingDNPipeline::CustomPipeMaterialSetup(RpMaterial *pMaterial, void *__unused__)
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

RpAtomic *CCustomBuildingDNPipeline::CustomPipeAtomicSetup(RpAtomic *pAtomic)
{
    RpGeometry *pGeometry = RpAtomicGetGeometry(pAtomic);

    RpGeometryForAllMaterials(pGeometry, CustomPipeMaterialSetup, NULL);
    pAtomic->pipeline = ObjPipeline;
    SetPipelineID(pAtomic, CUSTOM_BUILDING_DN_PIPE_ID);

    return pAtomic;
}

RwBool CCustomBuildingDNPipeline::UsesThisPipeline(RpAtomic *pAtomic)
{
    RxPipeline *pPipeline;

    // RpAtomicGetPipeline in the original (unconfirmed): the load has the statement's column 2, a macro's
    pPipeline = pAtomic->pipeline;
    if (ObjPipeline == pPipeline)
        return TRUE;

    return FALSE;
}

RwBool CCustomBuildingDNPipeline::CustomPipeInstanceCB(void *object, RxOpenGLMeshInstanceData *instanceData,
                                                       const RwBool instanceDLandVA, const RwBool reinstance)
{
    const RpAtomic *atomic;

    const RpGeometry *geometry;

    RwInt32 numTexCoords;

    RpGeometryFlag geomFlags;

    RwInt32 numMorphTargets;

    atomic = (const RpAtomic *)object;

    geometry = RpAtomicGetGeometry(atomic);

    numTexCoords = RpGeometryGetNumTexCoordSets(geometry);

    geomFlags = (RpGeometryFlag)RpGeometryGetFlags(geometry);

    instanceData->vertexDesc = (RwUInt32)geomFlags;

    numMorphTargets = RpGeometryGetNumMorphTargets(geometry);

    if ((geometry->lockedSinceLastInst & rpGEOMETRYLOCKALL) || !reinstance)
    {
        if (!(RpGeometryGetFlags(geometry) & rpGEOMETRYNATIVE))
        {
            RwRGBA *pNightTable = DNGEOMEXTENSION(geometry)->m_pNightColTable;
            RwRGBA *pDayTable = DNGEOMEXTENSION(geometry)->m_pDayColTable;

            RwUInt8 *baseVertexMem;

            RwUInt32 curOffset;

            if (instanceData->emuArrayRef && reinstance)
            {
                emu_ArraysDelete(instanceData->emuArrayRef);
            }

            if (!reinstance)
            {
                curOffset = sizeof(RwV3d);

                // the vertex format tests use the pipeline's rxGEOMETRY_* names: the original unit's DWARF lists RxGeometryFlag
                // right after RpGeometryLockMode (which of the tests did is unconfirmed)
                if (geomFlags & rxGEOMETRY_NORMALS)
                {
                    curOffset += sizeof(RwV3d);
                }

                if (geomFlags & rxGEOMETRY_PRELIT)
                {
                    curOffset += 2 * sizeof(RwRGBA);
                }

                // a texture coordinate set is two shorts (4 bytes) compressed, or two floats (8)
                curOffset += numTexCoords << (!RwHackNoCompressedTexCoords ? 2 : 3);

                instanceData->vertexStride = curOffset;

                instanceData->vertexDataSize = instanceData->vertexStride * instanceData->numVertices;
            }

            baseVertexMem = (RwUInt8 *)malloc(instanceData->vertexDataSize);

            _rxOpenGLAllInOneAtomicInstanceVertexArray(instanceData, atomic, geometry, geomFlags, numTexCoords,
                                                       reinstance, baseVertexMem, pDayTable, pNightTable);

            emu_ArraysReset();

            if (NULL != instanceData->indexData)
            {
                emu_ArraysIndices(instanceData->indexData, GL_UNSIGNED_SHORT, instanceData->numIndices);
            }

            emu_ArraysVertex(baseVertexMem, instanceData->vertexDataSize, instanceData->numVertices,
                             instanceData->vertexStride);

            // the vertex attributes: 0 the position, 2 the normal, 3 and 6 the day and night prelit colours, 1 the
            // texture coordinates
            emu_ArraysVertexAttrib(0, 3, GL_FLOAT, GL_FALSE, 0);
            curOffset = sizeof(RwV3d);

            if (geomFlags & rxGEOMETRY_NORMALS)
            {
                emu_ArraysVertexAttrib(2, 3, GL_FLOAT, GL_FALSE, curOffset);
                curOffset += sizeof(RwV3d);
            }

            if (geomFlags & rxGEOMETRY_PRELIT)
            {
                emu_ArraysVertexAttrib(3, 4, GL_UNSIGNED_BYTE, GL_TRUE, curOffset);
                emu_ArraysVertexAttrib(6, 4, GL_UNSIGNED_BYTE, GL_TRUE, curOffset + sizeof(RwRGBA));
                curOffset += 2 * sizeof(RwRGBA);
            }

            if (numTexCoords > 0)
            {
                if (RwHackNoCompressedTexCoords)
                {
                    emu_ArraysVertexAttrib(1, 2, GL_FLOAT, GL_FALSE, curOffset);
                }
                else
                {
                    emu_ArraysVertexAttrib(1, 2, GL_UNSIGNED_SHORT, GL_FALSE, curOffset);
                }
            }

            instanceData->emuArrayRef = emu_ArraysStore(reinstance ? GL_TRUE : GL_FALSE, GL_TRUE);
        }
        else
        {
            instanceData->vertexBufferRef = geometry->vertexBuffer;
        }
    }

    return TRUE;
}

void CCustomBuildingDNPipeline::CustomPipeRenderCB(RwResEntry *repEntry, void *object, RwUInt8 type, RwUInt32 flags)
{
    RxOpenGLResEntryHeader *resEntryHeader;

    RxOpenGLMeshInstanceData *instanceData;

    RwUInt16 numMeshes;

    // the shader blends the day and night colours by the day/night balance
    emu_SetSecondVertexColor(TRUE, m_fDNBalanceParam);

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

        const uint32 matPassMask = CBMATFX_GET_PASS_CFG(instanceData->material);
        const bool bUseEnvMap1 = matPassMask & CBMATFX_ENVMAP_PASS_BIT;

        if (bUseEnvMap1)
        {
            CustomEnvMapPipeMaterialData *pEnvMatData = *ENVMAPPIPEDATAPTRPTR(instanceData->material);

            RwTexture *pEnvTexture = pEnvMatData->pEnvTexture;

            RwV2d offset;
            offset.x = 0.0f;
            offset.y = 0.0f;

            SetEnvMapTexture(pEnvTexture, pEnvMatData->GetfShininess(), pEnvMatData->GetfEnvScaleX(),
                             pEnvMatData->GetfEnvScaleY(), offset);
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

        if (bUseEnvMap1)
            ResetEnvMap();
    }

    emu_SetSecondVertexColor(FALSE, 0.0f);
}

RxPipeline *CCustomBuildingDNPipeline::CreateCustomObjPipe()
{
    RxPipeline *pipe = RxPipelineCreate();
    RxNodeDefinition *nodedef = RxNodeDefinitionGetOpenGLAtomicAllInOne();

    if (pipe)
    {
        RxLockedPipe *lpipe = RxPipelineLock(pipe);
        if (lpipe && RxLockedPipeAddFragment(lpipe, NULL, nodedef, NULL) && RxLockedPipeUnlock(lpipe))
        {
            RxPipelineNode *allinone = RxPipelineFindNodeByName(pipe, nodedef->name, NULL, NULL);

            RxOpenGLAllInOneSetInstanceCallBack(allinone, CustomPipeInstanceCB);
            RxOpenGLAllInOneSetRenderCallBack(allinone, CustomPipeRenderCB);

            pipe->pluginId = CUSTOM_BUILDING_DN_PIPE_ID;
            pipe->pluginData = CUSTOM_BUILDING_DN_PIPE_ID;

            return pipe;
        }

        RxPipelineDestroy(pipe);
    }

    return NULL;
}

RwBool CCustomBuildingDNPipeline::ExtraVertColourPluginAttach()
{
    ms_extraVertColourPluginOffset = -1;

    ms_extraVertColourPluginOffset =
        RpGeometryRegisterPlugin(sizeof(CDNGeomExtension), rwID_EXTRAVERTCOLOURPLUGIN,
                                 pluginExtraVertColourConstructorCB, pluginExtraVertColourDestructorCB, NULL);
    if (ms_extraVertColourPluginOffset == -1)
        return FALSE;

    if (RpGeometryRegisterPluginStream(rwID_EXTRAVERTCOLOURPLUGIN, pluginExtraVertColourStreamReadCB,
                                       pluginExtraVertColourStreamWriteCB, pluginExtraVertColourStreamGetSizeCB) < 0)
        ms_extraVertColourPluginOffset = -1;

    return ms_extraVertColourPluginOffset != -1;
}

void *CCustomBuildingDNPipeline::pluginExtraVertColourConstructorCB(void *object, RwInt32 offset, RwInt32 size)
{
    RpGeometry *pGeom = (RpGeometry *)object;
    uint8 **ppInfo;

    if (ms_extraVertColourPluginOffset > 0)
    {
        // clears the CDNGeomExtension's three words (the night and day colour tables, and m_fCurrentDNValue as 0.0f)
        // through a uint8 ** (the DWARF's type for ppInfo)
        ppInfo = (uint8 **)((uint8 *)pGeom + ms_extraVertColourPluginOffset);
        ppInfo[0] = NULL;
        ppInfo[1] = NULL;
        ppInfo[2] = NULL;
    }

    return object;
}

void *CCustomBuildingDNPipeline::pluginExtraVertColourDestructorCB(void *object, RwInt32 offset, RwInt32 size)
{
    RpGeometry *pGeom = (RpGeometry *)object;
    RwRGBA *pTable;

    pTable = DNGEOMEXTENSION(pGeom)->m_pNightColTable;
    if (pTable)
    {
        CMemoryMgr::Free(pTable);
        DNGEOMEXTENSION(pGeom)->m_pNightColTable = NULL;
    }

    pTable = DNGEOMEXTENSION(pGeom)->m_pDayColTable;
    if (pTable)
    {
        CMemoryMgr::Free(pTable);
        DNGEOMEXTENSION(pGeom)->m_pDayColTable = NULL;
    }

    return object;
}

RwStream *CCustomBuildingDNPipeline::pluginExtraVertColourStreamWriteCB(RwStream *pStream, RwInt32 len,
                                                                        const void *pData, RwInt32 offset, RwInt32 size)
{
    RpGeometry *pGeom = (RpGeometry *)pData;
    uint8 *pInfo = (uint8 *)DNGEOMEXTENSION(pGeom)->m_pNightColTable;

    // original bug: the reader expects a 4-byte flag, but this writes the table's first sizeof(pInfo) bytes (8 on
    // 64-bit, where pluginExtraVertColourStreamGetSizeCB counts 4), from NULL when there's no table
    RwStreamWrite(pStream, pInfo, sizeof(pInfo));

    if (pInfo)
        RwStreamWrite(pStream, pInfo, pGeom->numVertices * sizeof(RwRGBA));

    return pStream;
}

RwInt32 CCustomBuildingDNPipeline::pluginExtraVertColourStreamGetSizeCB(const void *pData, RwInt32 offset, RwInt32 size)
{
    RpGeometry *pGeom = (RpGeometry *)pData;
    uint8 *pInfo = (uint8 *)DNGEOMEXTENSION(pGeom)->m_pNightColTable;

    if (pGeom == NULL || pInfo == NULL)
        return 0;

    const uint32 uiSize = sizeof(uint32) + pGeom->numVertices * sizeof(RwRGBA);
    return uiSize;
}

void SwapColors(RpAtomic *at)
{
    RpGeometry *geom = RpAtomicGetGeometry(at);

    uint32 *nightColors = (uint32 *)DNGEOMEXTENSION(geom)->m_pNightColTable;
    uint32 *dayColors = (uint32 *)geom->preLitLum;

    if (nightColors && dayColors)
        for (uint32 i = 0; i < geom->numVertices; i++, dayColors++, nightColors++)
        {
            uint32 cur = *dayColors;
            *dayColors = *nightColors;
            *nightColors = cur;
        }
}

RwStream *CCustomBuildingDNPipeline::pluginExtraVertColourStreamReadCB(RwStream *pStream, RwInt32 len, void *pData,
                                                                       RwInt32 offset, RwInt32 size)
{
    RpGeometry *pGeom = (RpGeometry *)pData;
    CDNGeomExtension *pGeomExtension = DNGEOMEXTENSION(pGeom);

    uint32 trash;
    RwStreamRead(pStream, &trash, sizeof(uint32));

    if (!trash)
    {
        // no night colours: skip the rest of the chunk
        if (len > 4)
        {
            while (len != 4)
            {
                RwStreamRead(pStream, &trash, sizeof(uint32));
                len -= 4;
            }
        }
        return pStream;
    }

    // the geometry has night colours
    pGeom->flags |= rpGEOMETRYPRELIT2;

    pGeomExtension->m_pNightColTable = (RwRGBA *)CMemoryMgr::Malloc(pGeom->numVertices * sizeof(RwRGBA));
    pGeomExtension->m_pDayColTable = (RwRGBA *)CMemoryMgr::Malloc(pGeom->numVertices * sizeof(RwRGBA));
    pGeomExtension->m_fCurrentDNValue = 1.0f;

    RwStreamRead(pStream, pGeomExtension->m_pNightColTable, pGeom->numVertices * sizeof(RwRGBA));

    const int32 tableSize = pGeom->numVertices;
    RwRGBA *pColourTable = pGeom->preLitLum;

    if (pColourTable)
    {
        RwRGBA *pDayTable = DNGEOMEXTENSION(pGeom)->m_pDayColTable;
        RwRGBA *pNightTable = pColourTable;

        for (int32 i = 0; i < tableSize; i++)
        {
            pDayTable[i].red = pNightTable[i].red;
            pDayTable[i].blue = pNightTable[i].blue;
            pDayTable[i].green = pNightTable[i].green;
            pDayTable[i].alpha = pNightTable[i].alpha;
        }
    }

    return pStream;
}

uint8 *CCustomBuildingDNPipeline::GetExtraVertColourPtr(RpGeometry *pGeom)
{
    return (uint8 *)DNGEOMEXTENSION(pGeom)->m_pNightColTable;
}

RwRGBA *GetExtraColorPtr(RpGeometry *pGeom)
{
    return DNGEOMEXTENSION(pGeom)->m_pNightColTable;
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

void CCustomBuildingDNPipeline::SetFxEnvTexture(RpMaterial *pMaterial, RwTexture *fxTexture)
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

RwTexture *CCustomBuildingDNPipeline::GetFxEnvTexture(RpMaterial *pMaterial)
{
    CustomEnvMapPipeMaterialData *pData = *ENVMAPPIPEDATAPTRPTR(pMaterial);
    if (pData)
        return pData->pEnvTexture;

    return NULL;
}

void CCustomBuildingDNPipeline::SetFxEnvScale(RpMaterial *pMaterial, float envScaleX, float envScaleY)
{
    CustomEnvMapPipeMaterialData *pData =
        CCustomCarEnvMapPipeline::DuplicateCustomEnvMapPipeMaterialData(ENVMAPPIPEDATAPTRPTR(pMaterial));
    if (!pData)
        return;

    pData->SetfEnvScaleX(envScaleX);
    pData->SetfEnvScaleY(envScaleY);
}

float CCustomBuildingDNPipeline::GetFxEnvScaleX(RpMaterial *pMaterial)
{
    CustomEnvMapPipeMaterialData *pData = *ENVMAPPIPEDATAPTRPTR(pMaterial);
    if (!pData)
        return 0.0f;

    return pData->GetfEnvScaleX();
}

float CCustomBuildingDNPipeline::GetFxEnvScaleY(RpMaterial *pMaterial)
{
    CustomEnvMapPipeMaterialData *pData = *ENVMAPPIPEDATAPTRPTR(pMaterial);
    if (!pData)
        return 0.0f;

    return pData->GetfEnvScaleY();
}

void CCustomBuildingDNPipeline::SetFxEnvTransScl(RpMaterial *pMaterial, float envTransX, float envTransY)
{
    CustomEnvMapPipeMaterialData *pData =
        CCustomCarEnvMapPipeline::DuplicateCustomEnvMapPipeMaterialData(ENVMAPPIPEDATAPTRPTR(pMaterial));
    if (!pData)
        return;

    pData->SetfEnvTransSclX(envTransX);
    pData->SetfEnvTransSclY(envTransY);
}

float CCustomBuildingDNPipeline::GetFxEnvTransSclX(RpMaterial *pMaterial)
{
    CustomEnvMapPipeMaterialData *pData = *ENVMAPPIPEDATAPTRPTR(pMaterial);
    if (!pData)
        return 0.0f;

    return pData->GetfEnvTransSclX();
}

float CCustomBuildingDNPipeline::GetFxEnvTransSclY(RpMaterial *pMaterial)
{
    CustomEnvMapPipeMaterialData *pData = *ENVMAPPIPEDATAPTRPTR(pMaterial);
    if (!pData)
        return 0.0f;

    return pData->GetfEnvTransSclY();
}

void CCustomBuildingDNPipeline::SetFxEnvShininess(RpMaterial *pMaterial, float envShininess)
{
    CustomEnvMapPipeMaterialData *pData =
        CCustomCarEnvMapPipeline::DuplicateCustomEnvMapPipeMaterialData(ENVMAPPIPEDATAPTRPTR(pMaterial));
    if (pData)
        pData->SetfShininess(envShininess);
}

float CCustomBuildingDNPipeline::GetFxEnvShininess(RpMaterial *pMaterial)
{
    CustomEnvMapPipeMaterialData *pData = *ENVMAPPIPEDATAPTRPTR(pMaterial);
    if (!pData)
        return 0.0f;

    return pData->GetfShininess();
}

void SetNormalMatrix(float scaleX, float scaleY, RwV2d offset)
{
    const RwMatrix texMat = {
        {scaleX, 0.0f, 0.0f}, 0, {0.0f, scaleY, 0.0f}, 0, {0.0f, 0.0f, 1.0f}, 0, {scaleX, scaleY, 0.0f}, 0,
    };

    emu_glMatrixMode(GL_TEXTURE);
    emu_glPushMatrix();
    emu_glLoadIdentity();

    RwCamera *camera;
    RwFrame *camFrame;
    const RwMatrix *camLTM;
    RwMatrix *tmpMatrix = RwMatrixCreate();
    RwMatrix *result = RwMatrixCreate();

    camera = RwCameraGetCurrentCamera();
    camFrame = RwCameraGetFrame(camera);
    camLTM = RwFrameGetLTM(camFrame);

    RwMatrixCopy(tmpMatrix, camLTM);
    tmpMatrix->flags = 0;
    tmpMatrix->pos.x = offset.x;
    RwMatrixGetPos(tmpMatrix)->y = offset.y;
    tmpMatrix->pos.z = 0.0f;

    RwMatrixMultiply(result, tmpMatrix, &texMat);
    _rwOpenGLApplyRwMatrix(result);

    RwMatrixDestroy(tmpMatrix);
    RwMatrixDestroy(result);
}

void SetEnvMapTexture(RwTexture *tex, float shininess, float scaleX, float scaleY, RwV2d offset)
{
    RwRaster *envMapRaster = RwTextureGetRaster(tex);

    RwTextureSetAddressing(tex, rwTEXTUREADDRESSWRAP);
    emu_SetEnvMap(RASTEREXTFROMRASTER(envMapRaster)->tex, shininess * 1.5f, 0);
    SetNormalMatrix(scaleX, scaleY, offset);

    doPop = false;
}

void SetReflMap(float shininess)
{
    RwRaster *reflRaster = CMirrors::reflBuffer[0];

    if (reflRaster)
        emu_SetEnvMap(RASTEREXTFROMRASTER(reflRaster)->rt->GetTexture(), shininess, 1);

    doPop = true;
}

void ResetEnvMap()
{
    emu_ResetEnvMap();

    if (!doPop)
    {
        emu_glPopMatrix();
        emu_glMatrixMode(GL_MODELVIEW);
    }
}
