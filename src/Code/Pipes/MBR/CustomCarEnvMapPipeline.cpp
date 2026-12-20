#include "CustomCarEnvMapPipeline.h"
#include "CustomPipelinesCommon.h"
#include "../../FrontEnd/MobileSettings.h"
#include "../../ModelInfo/VehicleModelInfo.h"
#include "../../Renderer/RealTimeShadow.h"
#include "../../Renderer/specialfx.h"
#include "../../RwStuff/VisibilityPlugins.h"
#include "../../../RWMBR/SDK/driver/mbr/barstate.h"
#include "../../../RWMBR/SDK/gl2toes2/emuinternal.h"
#include "../../../RWMBR/SDK/gl2toes2/stubbedgl.h"
#include "../../../RWMBR/SDK/plugin/matfx/rpmatfx.h"
#include "../../../RWMBR/SDK/rq/RenderQueue.h"
#include "../../../RWMBR/SDK/src/baframe.h"
#include "../../../RWMBR/SDK/src/pipe/p2/p2define.h"
#include "../../../RWMBR/SDK/src/pipe/p2/p2stdcls.h"
#include "../../../RWMBR/SDK/src/texdb/batexdb.h"
#include "../../../RWMBR/SDK/world/balight.h"
#include "../../../RWMBR/SDK/world/pipe/p2/mbr/nodeOpenGLAtomicAllInOne.h"
#include "../../../RWMBR/SDK/world/pipe/p2/mbr/opengllights.h"
#include "../../../RWMBR/SDK/world/pipe/p2/mbr/openglpipe.h"
#include <stdlib.h>
#include <string.h>

// names ours, not the original's (unconfirmed)
// The sector the env map's offset wraps in, in multiples of the material's translation scale
#define ENVMAP_SECTOR_SCALE 50.0f
// The faint reflection a specular-only material gets on the higher settings: below this shininess, unless a channel
// is at least this bright or red is 0, at this shininess
#define CARFX_FAINT_REFL_MAX_SHININESS 0.9
#define CARFX_FAINT_REFL_WHITE 240
#define CARFX_FAINT_REFL_SHININESS 0.2f
// The reflection's shininess on a blown-up car, the scale of a second env map pass's, the divisor of a light
// material's colour sum, and the scale with vertex alpha on the higher settings
#define CARFX_BLOWNUP_SHININESS 0.05f
#define CARFX_ENVMAP2_SHININESS_SCALE 0.125f
#define CARFX_LIGHT_COLOUR_DIVISOR 600.0f
#define CARFX_VERTEX_ALPHA_SHININESS_SCALE 5.0f
// A blown-up car's material is still drawn when its alpha is above this
#define CARFX_BLOWNUP_MIN_ALPHA 192
// The pipeline's data pools' sizes: material env map and spec map data, atomic data
#define ENVMAP_MATERIAL_POOL_SIZE 4096
#define ENVMAP_ATOMIC_POOL_SIZE 1024

// defined in PipelinePlugin.cpp
uint32 SetPipelineID(RpAtomic *pAtomic, uint32 pipelineID);
// defined in lights.cpp
extern "C" RpLight *pDirect;
// defined in Vehicle.cpp
extern "C" float carLodLerp;
// defined in CustomBuildingDNPipeline.cpp
void SetEnvMapTexture(RwTexture *tex, float shininess, float scaleX, float scaleY, RwV2d offset);
void SetReflMap(float shininess);
void ResetEnvMap();

static RwBool _rpMatFXSyncEnvMap1Data(RpAtomic *pAtomic, CustomEnvMapPipeMaterialData *pEnvMatData, RwV2d *outVec);
static RwTexture *GetFXMatEnvTexture(RpMaterial *pMaterial);
void CopyCustomEnvMapPipeMaterialDataDiskToMem(CustomEnvMapPipeMaterialDiskData *pDiskData,
                                               CustomEnvMapPipeMaterialData *pMemData);
void CopyCustomEnvMapPipeMaterialDataMemToDisk(CustomEnvMapPipeMaterialData *pMemData,
                                               CustomEnvMapPipeMaterialDiskData *pDiskData);

// names ours, not the original's (unconfirmed): a material's or atomic's slot in the plugins
#define ENVMAPPIPEDATAPTRPTR(_material) \
    ((CustomEnvMapPipeMaterialData **)((uint8 *)(_material) + CCustomCarEnvMapPipeline::ms_envMapPluginOffset))
#define SPECMAPPIPEDATAPTRPTR(_material) \
    ((CustomSpecMapPipeMaterialData **)((uint8 *)(_material) + CCustomCarEnvMapPipeline::ms_specularMapPluginOffset))

int32 CCustomCarEnvMapPipeline::ms_envMapPluginOffset = -1;
int32 CCustomCarEnvMapPipeline::ms_envMapAtmPluginOffset = -1;
int32 CCustomCarEnvMapPipeline::ms_specularMapPluginOffset = -1;
float CCustomCarEnvMapPipeline::m_EnvMapLightingMult = 1.0f;
RxPipeline *CCustomCarEnvMapPipeline::ObjPipeline;
CustomEnvMapPipeMaterialDataPool *CCustomCarEnvMapPipeline::m_gEnvMapPipeMatDataPool;
CustomEnvMapPipeAtomicDataPool *CCustomCarEnvMapPipeline::m_gEnvMapPipeAtmDataPool;
CustomSpecMapPipeMaterialDataPool *CCustomCarEnvMapPipeline::m_gSpecMapPipeMatDataPool;
CustomEnvMapPipeMaterialData CCustomCarEnvMapPipeline::fakeEnvMapPipeMatData;

CCustomCarEnvMapPipeline::CCustomCarEnvMapPipeline()
{
}

CCustomCarEnvMapPipeline::~CCustomCarEnvMapPipeline()
{
}

RpMaterial *CCustomCarEnvMapPipeline::CustomPipeMaterialSetup(RpMaterial *pMaterial, void *__unused__)
{
    CARFX_SET_PASS_CFG(pMaterial, 0);

    const RpMatFXMaterialFlags effects = RpMatFXMaterialGetEffects(pMaterial);
    if (effects == rpMATFXEFFECTENVMAP)
        SetFxEnvTexture(pMaterial, NULL);

    uint32 passMask = 0;

    if (GetFxEnvShininess(pMaterial) != 0.0f)
    {
        RwTexture *pEnvMapTex = GetFxEnvTexture(pMaterial);
        if (pEnvMapTex)
        {
            // arm64 also skips a texture pointer of 0xCCCCCCCCCCCCCCCC (MSVC's fill for uninitialised memory); armv7
            // has no such test, so the original's comparison is a 64-bit one a 32-bit pointer can't equal. The
            // spelling (the cast, the literal) is ours (unconfirmed); the one-line ?: is armv7's line table (no
            // lines between the condition and the inlined IsTextureUsingEnvMap2FX), so the bits are spelled as numbers:
            // 2 is CARFX_ENVMAP2_PASS_BIT, 1 CARFX_ENVMAP1_PASS_BIT
            passMask = ((u_native)pEnvMapTex != 0xCCCCCCCCCCCCCCCCULL && IsTextureUsingEnvMap2FX(pEnvMapTex)) ? 2 : 1;
        }
    }

    if (GetFxSpecSpecularity(pMaterial) != 0.0f && GetFxSpecTexture(pMaterial))
        passMask |= CARFX_SPECMAP_PASS_BIT;

    uint32 matPassMask = CARFX_GET_PASS_CFG(pMaterial);
    matPassMask &= ~CARFX_PASS_BITS;
    matPassMask |= passMask;
    CARFX_SET_PASS_CFG(pMaterial, matPassMask);

    return pMaterial;
}

RpAtomic *CCustomCarEnvMapPipeline::CustomPipeAtomicSetup(RpAtomic *pAtomic)
{
    RpGeometry *pGeometry = RpAtomicGetGeometry(pAtomic);

    RpGeometryForAllMaterials(pGeometry, CustomPipeMaterialSetup, NULL);

    if (!RpAtomicSetPipeline(pAtomic, ObjPipeline))
        return NULL;

    SetPipelineID(pAtomic, CUSTOM_CAR_ENVMAP_PIPE_ID);

    return pAtomic;
}

RwBool CCustomCarEnvMapPipeline::CustomPipeInstanceCB(void *object, RxOpenGLMeshInstanceData *instanceData,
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
                    curOffset += sizeof(RwRGBA);
                }

                // a texture coordinate set is two shorts (4 bytes) compressed, or two floats (8)
                curOffset += numTexCoords << (!RwHackNoCompressedTexCoords ? 2 : 3);

                instanceData->vertexStride = curOffset;

                instanceData->vertexDataSize = instanceData->vertexStride * instanceData->numVertices;
            }

            baseVertexMem = (RwUInt8 *)malloc(instanceData->vertexDataSize);

            _rxOpenGLAllInOneAtomicInstanceVertexArray(instanceData, atomic, geometry, geomFlags, numTexCoords,
                                                       reinstance, baseVertexMem, NULL, NULL);

            emu_ArraysReset();

            if (NULL != instanceData->indexData)
            {
                emu_ArraysIndices(instanceData->indexData, GL_UNSIGNED_SHORT, instanceData->numIndices);
            }

            emu_ArraysVertex(baseVertexMem, instanceData->vertexDataSize, instanceData->numVertices,
                             instanceData->vertexStride);

            // the vertex attributes: 0 the position, 2 the normal, 3 the prelit colour, 1 the texture coordinates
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
                curOffset += sizeof(RwRGBA);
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

// The env map's offset follows the vehicle across the map: the fraction of its position within a sector 50 times the
// material's translation scale wide, negated
static RwBool _rpMatFXSyncEnvMap1Data(RpAtomic *pAtomic, CustomEnvMapPipeMaterialData *pEnvMatData, RwV2d *outVec)
{
    const float WIDTH_OF_SECTOR = pEnvMatData->GetfEnvTransSclX() * ENVMAP_SECTOR_SCALE;
    const float DEPTH_OF_SECTOR = pEnvMatData->GetfEnvTransSclY() * ENVMAP_SECTOR_SCALE;

    RpClump *currentClump = RpAtomicGetClump(pAtomic);
    RwMatrix *atomicLtm;

    if (currentClump)
        atomicLtm = RwFrameGetLTM(RpClumpGetFrame(currentClump));
    else
        atomicLtm = RwFrameGetLTM(RpAtomicGetFrame(pAtomic));

    const RwV3d MapPos = *RwMatrixGetPos(atomicLtm);
    float CoordU = (MapPos.x - WIDTH_OF_SECTOR * (int)(MapPos.x / WIDTH_OF_SECTOR)) / WIDTH_OF_SECTOR;
    float CoordV = (MapPos.y - DEPTH_OF_SECTOR * (int)(MapPos.y / DEPTH_OF_SECTOR)) / DEPTH_OF_SECTOR;

    outVec->x = -CoordU;
    outVec->y = -CoordV;

    return TRUE;
}

void CCustomCarEnvMapPipeline::PreRenderUpdate()
{
}

void CCustomCarEnvMapPipeline::CustomPipeRenderCB(RwResEntry *repEntry, void *object, RwUInt8 type, RwUInt32 flags)
{
    RxOpenGLResEntryHeader *resEntryHeader = (RxOpenGLResEntryHeader *)(repEntry + 1);

    RxOpenGLMeshInstanceData *instanceData = (RxOpenGLMeshInstanceData *)(resEntryHeader + 1);

    RpAtomic *pAtomic = (RpAtomic *)object;

    RpGeometry *pGeometry = RpAtomicGetGeometry(pAtomic);

    const uint32 geomFlags = RpGeometryGetFlags(pGeometry);

    if (geomFlags & rpGEOMETRYISLOD)
        return;

    const bool bNoExtraPasses = (CVisibilityPlugins::GetAtomicId(pAtomic) &
                                 (VEHICLE_ATOMIC_PIPE_NO_EXTRA_PASSES_LOD | VEHICLE_ATOMIC_PIPE_NO_EXTRA_PASSES)) != 0;
    const bool bNoExtraPassesDmg =
        (CVisibilityPlugins::GetAtomicId(pAtomic) & VEHICLE_ATOMIC_PIPE_NO_EXTRA_PASSES) != 0;

    bool bRenderBlownUpAtomic = false;

    const uint32 flagsLightDirect = RpLightGetFlags(pDirect);

    // a damaged part (VEHICLE_ATOMIC_PIPE_NO_EXTRA_PASSES) with the directional light off is drawn darkened, as burnt
    bRenderBlownUpAtomic = !(flagsLightDirect & rpLIGHTLIGHTATOMICS) && bNoExtraPassesDmg;

    const bool allowReflections =
        (!bNoExtraPasses || bNoExtraPassesDmg) && MobileSettings::Get(MS_CarReflections) > 0 &&
        !g_realTimeShadowMan.m_updatingShadows && CMirrors::TypeOfMirror != CMirrors::MIRTYPE_SPHEREMAP;

    const bool renderingShadows = g_realTimeShadowMan.m_updatingShadows;

    RwUInt16 numMeshes;

    RwRGBA oldColor;
    float oldDiff, oldAmb;

    numMeshes = resEntryHeader->numMeshes;
    while (numMeshes--)
    {
        RwRGBA *matColor = &instanceData->material->color;

        RwBool vertexAlphaEnabled;

        if (bRenderBlownUpAtomic)
        {
            oldColor = *matColor;
            oldDiff = instanceData->material->surfaceProps.diffuse;
            oldAmb = instanceData->material->surfaceProps.ambient;

            // an eighth of its colour, no diffuse or ambient light; restored after the mesh is drawn
            matColor->red = matColor->red >> 3;
            matColor->green = matColor->green >> 3;
            matColor->blue = matColor->blue >> 3;
            instanceData->material->surfaceProps.diffuse = 0.0f;
            instanceData->material->surfaceProps.ambient = 0.0f;
        }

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

        CustomEnvMapPipeMaterialData *pEnvMatData = *ENVMAPPIPEDATAPTRPTR(instanceData->material);

        const uint32 matPassMask = CARFX_GET_PASS_CFG(instanceData->material);

        bool useEnvMap = allowReflections && (matPassMask & (CARFX_ENVMAP1_PASS_BIT | CARFX_ENVMAP2_PASS_BIT));

        float shininess = pEnvMatData == NULL ? 0.0f : pEnvMatData->GetfShininess();

        // a specular-only material that isn't white nor black nor an interior gets a faint reflection on the higher
        // settings
        if ((shininess < CARFX_FAINT_REFL_MAX_SHININESS) & (matPassMask == CARFX_SPECMAP_PASS_BIT) & allowReflections &&
            MobileSettings::Get(MS_CarReflections) > 1)
        {
            if ((matColor->red < CARFX_FAINT_REFL_WHITE || matColor->green < CARFX_FAINT_REFL_WHITE ||
                 matColor->blue < CARFX_FAINT_REFL_WHITE) &&
                matColor->red != 0)
            {
                if (instanceData->material->texture == NULL ||
                    strstr(instanceData->material->texture->name, "interior") == NULL)
                {
                    shininess = CARFX_FAINT_REFL_SHININESS;
                    useEnvMap = true;
                }
            }
        }

        // The original clears useEnvMap here (its location list is two constants, =1 at this merge then =0) and
        // tests it with carLodLerp in one condition on line 623 (`useEnvMap` at column 7, the `&&` at 17,
        // carLodLerp at 20), as again on line 713. The pointer test, a separate branch until GVN removes the
        // second compare, is merged into the and late, after Reassociate, so the and keeps useEnvMap first
        if (pEnvMatData == NULL)
            useEnvMap = false;

        if (useEnvMap && carLodLerp < 1.0f)
        {
            {
                RwV2d envOffset;
                _rpMatFXSyncEnvMap1Data(pAtomic, pEnvMatData, &envOffset);

                if (bRenderBlownUpAtomic)
                    shininess = CARFX_BLOWNUP_SHININESS;
                else if (matPassMask == CARFX_ENVMAP2_PASS_BIT)
                    shininess *= CARFX_ENVMAP2_SHININESS_SCALE;
                else if (!vertexAlphaEnabled)
                {
                    float totalColor = matColor->red + matColor->green + matColor->blue;
                    float mult = RQMax((255.0f - totalColor) * 2.0f / 255.0f, 1.0f);
                    if (matColor->red != 255 && mult == 1.0f)
                        mult =
                            RQMax((totalColor / CARFX_LIGHT_COLOUR_DIVISOR) * (totalColor / CARFX_LIGHT_COLOUR_DIVISOR),
                                  1.0f);
                    shininess *= mult;
                }

                if (carLodLerp > 0.0f)
                    shininess *= 1.0f - carLodLerp > 0.0f ? 1.0f - carLodLerp : 0.0f;

                // the higher reflection settings reflect the scene (the mirror buffer), the lower the material's env
                // map texture
                if (MobileSettings::Get(MS_CarReflections) > 1)
                {
                    if (vertexAlphaEnabled)
                        shininess *= CARFX_VERTEX_ALPHA_SHININESS_SCALE;

                    SetReflMap(shininess);
                }
                else
                {
                    RwTexture *pEnvTexture = pEnvMatData->pEnvTexture;

                    SetEnvMapTexture(pEnvTexture, shininess, pEnvMatData->GetfEnvScaleX(), pEnvMatData->GetfEnvScaleY(),
                                     envOffset);
                }
            }
        }

        if (bRenderBlownUpAtomic)
        {
            *matColor = oldColor;
            instanceData->material->surfaceProps.diffuse = oldDiff;
            instanceData->material->surfaceProps.ambient = oldAmb;
        }

        // RenderWare's spelling, rx and rp names mixed: this unit's DWARF lists RpGeometryFlag only after this test (which
        // half was rp's is unconfirmed)
        if (flags & (rxGEOMETRY_TEXTURED | rpGEOMETRYTEXTURED2))
        {
            RwTexture *matTexture;

            matTexture = instanceData->material->texture;

            if (renderingShadows)
            {
                if (!matTexture || !RwTextureGetRaster(matTexture) || !RwTextureGetRaster(matTexture)->dbEntry ||
                    !RwTextureGetRaster(matTexture)->dbEntry->alphaFormat)
                    matTexture = NULL;
            }

            if (NULL != matTexture)
            {
                RwRaster *matRaster;

                // Unused; the DWARF lists it at function scope with no location: a block-scope static.
                static int i;

                matRaster = RwTextureGetRaster(matTexture);

                if (!matRaster || (matRaster->privateFlags & rwRASTERSKIPRENDER))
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

        if (!renderingShadows || !vertexAlphaEnabled)
        {
            if (matColor->alpha > CARFX_BLOWNUP_MIN_ALPHA || !bRenderBlownUpAtomic)
                instanceData->DrawStored();
        }

        instanceData++;

        if (vertexAlphaEnabled)
        {
            emu_DisableAlphaModulate();
        }

        if (useEnvMap && carLodLerp < 1.0f)
            ResetEnvMap();
    }
}

RxPipeline *CCustomCarEnvMapPipeline::CreateCustomOpenGLObjPipe()
{
    RxPipeline *pipe = RxPipelineCreate();

    if (pipe)
    {
        RxLockedPipe *lpipe = RxPipelineLock(pipe);
        if (lpipe)
        {
            RxNodeDefinition *instanceNode = RxNodeDefinitionGetOpenGLAtomicAllInOne();

            lpipe = RxLockedPipeAddFragment(lpipe, NULL, instanceNode, NULL);
            if (RxLockedPipeUnlock(lpipe))
            {
                RxPipelineNode *allinone = RxPipelineFindNodeByName(pipe, instanceNode->name, NULL, NULL);

                RxOpenGLAllInOneSetInstanceCallBack(allinone, CustomPipeInstanceCB);
                RxOpenGLAllInOneSetRenderCallBack(allinone, CustomPipeRenderCB);

                pipe->pluginId = CUSTOM_CAR_ENVMAP_PIPE_ID;
                pipe->pluginData = CUSTOM_CAR_ENVMAP_PIPE_ID;

                return pipe;
            }
        }

        RxPipelineDestroy(pipe);
    }

    return NULL;
}

RwBool CCustomCarEnvMapPipeline::CreatePipe()
{
    ObjPipeline = CreateCustomOpenGLObjPipe();
    if (!ObjPipeline)
        return FALSE;

    m_gEnvMapPipeMatDataPool =
        new CustomEnvMapPipeMaterialDataPool(ENVMAP_MATERIAL_POOL_SIZE, "CustomEnvMapPipeMatDataPool");
    m_gEnvMapPipeAtmDataPool =
        new CustomEnvMapPipeAtomicDataPool(ENVMAP_ATOMIC_POOL_SIZE, "CustomEnvMapPipeAtmDataPool");
    m_gSpecMapPipeMatDataPool =
        new CustomSpecMapPipeMaterialDataPool(ENVMAP_MATERIAL_POOL_SIZE, "CustomSpecMapPipeMatDataPool");

    return TRUE;
}

void CCustomCarEnvMapPipeline::DestroyPipe()
{
    delete m_gEnvMapPipeMatDataPool;
    m_gEnvMapPipeMatDataPool = NULL;

    delete m_gEnvMapPipeAtmDataPool;
    m_gEnvMapPipeAtmDataPool = NULL;

    delete m_gSpecMapPipeMatDataPool;
    m_gSpecMapPipeMatDataPool = NULL;

    if (ObjPipeline)
    {
        RxPipelineDestroy(ObjPipeline);
        ObjPipeline = NULL;
    }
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

void CCustomCarEnvMapPipeline::SetFxEnvTexture(RpMaterial *pMaterial, RwTexture *fxTexture)
{
    CustomEnvMapPipeMaterialData *pData = DuplicateCustomEnvMapPipeMaterialData(ENVMAPPIPEDATAPTRPTR(pMaterial));
    if (!pData)
        return;

    if (!fxTexture)
    {
        pData->pEnvTexture = GetFXMatEnvTexture(pMaterial);

        if (pData->pEnvTexture == NULL || pData->GetfShininess() == 0.0f)
        {
            m_gEnvMapPipeMatDataPool->Delete(pData);
            CustomEnvMapPipeMaterialData **ppData = ENVMAPPIPEDATAPTRPTR(pMaterial);
            *ppData = &fakeEnvMapPipeMatData;
            pData = *ppData;
        }
    }
    else
    {
        pData->pEnvTexture = fxTexture;
    }

    RwTexture *pTexture = pData->pEnvTexture;
    if (pTexture)
    {
        RwTextureSetFilterMode(pTexture, rwFILTERLINEAR);
        RwTextureSetAddressing(pTexture, rwTEXTUREADDRESSWRAP);
    }
}

RwTexture *CCustomCarEnvMapPipeline::GetFxEnvTexture(RpMaterial *pMaterial)
{
    CustomEnvMapPipeMaterialData *pData = *ENVMAPPIPEDATAPTRPTR(pMaterial);
    if (pData)
        return pData->pEnvTexture;

    return NULL;
}

void CCustomCarEnvMapPipeline::SetFxEnvScale(RpMaterial *pMaterial, float envScaleX, float envScaleY)
{
    CustomEnvMapPipeMaterialData *pData = DuplicateCustomEnvMapPipeMaterialData(ENVMAPPIPEDATAPTRPTR(pMaterial));
    if (!pData)
        return;

    pData->SetfEnvScaleX(envScaleX);
    pData->SetfEnvScaleY(envScaleY);
}

float CCustomCarEnvMapPipeline::GetFxEnvScaleX(RpMaterial *pMaterial)
{
    CustomEnvMapPipeMaterialData *pData = *ENVMAPPIPEDATAPTRPTR(pMaterial);
    if (!pData)
        return 0.0f;

    return pData->GetfEnvScaleX();
}

float CCustomCarEnvMapPipeline::GetFxEnvScaleY(RpMaterial *pMaterial)
{
    CustomEnvMapPipeMaterialData *pData = *ENVMAPPIPEDATAPTRPTR(pMaterial);
    if (!pData)
        return 0.0f;

    return pData->GetfEnvScaleY();
}

void CCustomCarEnvMapPipeline::SetFxEnvTransScl(RpMaterial *pMaterial, float envTransX, float envTransY)
{
    CustomEnvMapPipeMaterialData *pData = DuplicateCustomEnvMapPipeMaterialData(ENVMAPPIPEDATAPTRPTR(pMaterial));
    if (!pData)
        return;

    pData->SetfEnvTransSclX(envTransX);
    pData->SetfEnvTransSclY(envTransY);
}

float CCustomCarEnvMapPipeline::GetFxEnvTransSclX(RpMaterial *pMaterial)
{
    CustomEnvMapPipeMaterialData *pData = *ENVMAPPIPEDATAPTRPTR(pMaterial);
    if (!pData)
        return 0.0f;

    return pData->GetfEnvTransSclX();
}

float CCustomCarEnvMapPipeline::GetFxEnvTransSclY(RpMaterial *pMaterial)
{
    CustomEnvMapPipeMaterialData *pData = *ENVMAPPIPEDATAPTRPTR(pMaterial);
    if (!pData)
        return 0.0f;

    return pData->GetfEnvTransSclY();
}

void CCustomCarEnvMapPipeline::SetFxEnvShininess(RpMaterial *pMaterial, float envShininess)
{
    CustomEnvMapPipeMaterialData *pData = DuplicateCustomEnvMapPipeMaterialData(ENVMAPPIPEDATAPTRPTR(pMaterial));
    if (pData)
        pData->SetfShininess(envShininess);
}

float CCustomCarEnvMapPipeline::GetFxEnvShininess(RpMaterial *pMaterial)
{
    CustomEnvMapPipeMaterialData *pData = *ENVMAPPIPEDATAPTRPTR(pMaterial);
    if (!pData)
        return 0.0f;

    return pData->GetfShininess();
}

void CCustomCarEnvMapPipeline::SetFxSpecTexture(RpMaterial *pMaterial, RwTexture *customTexture)
{
    CustomSpecMapPipeMaterialData *pData = *SPECMAPPIPEDATAPTRPTR(pMaterial);
    if (!pData)
        return;

    if (customTexture)
    {
        if (pData->pSpecularTexture)
        {
            RwTextureDestroy(pData->pSpecularTexture);
            pData->pSpecularTexture = NULL;
        }

        pData->pSpecularTexture = customTexture;
        RwTextureAddRef(customTexture);
    }

    RwTexture *pSpecTexture = pData->pSpecularTexture;
    if (pSpecTexture)
    {
        RwTextureSetFilterMode(pSpecTexture, rwFILTERLINEAR);
        RwTextureSetAddressing(pSpecTexture, rwTEXTUREADDRESSWRAP);
    }
}

RwTexture *CCustomCarEnvMapPipeline::GetFxSpecTexture(RpMaterial *pMaterial)
{
    CustomSpecMapPipeMaterialData *pData = *SPECMAPPIPEDATAPTRPTR(pMaterial);
    if (pData)
        return pData->pSpecularTexture;

    return NULL;
}

void CCustomCarEnvMapPipeline::SetFxSpecSpecularity(RpMaterial *pMaterial, float specularity)
{
    CustomSpecMapPipeMaterialData *pData = *SPECMAPPIPEDATAPTRPTR(pMaterial);
    if (pData)
        pData->fSpecularity = specularity;
}

float CCustomCarEnvMapPipeline::GetFxSpecSpecularity(RpMaterial *pMaterial)
{
    CustomSpecMapPipeMaterialData *pData = *SPECMAPPIPEDATAPTRPTR(pMaterial);
    if (pData)
        return pData->fSpecularity;

    return 0.0f;
}

RwBool CCustomCarEnvMapPipeline::RegisterPlugin()
{
    ms_envMapPluginOffset =
        RpMaterialRegisterPlugin(sizeof(CustomEnvMapPipeMaterialData *), rwID_CUSTOMENVMAPMATPLUGIN,
                                 pluginEnvMatConstructorCB, pluginEnvMatDestructorCB, pluginEnvMatCopyConstructorCB);
    if (ms_envMapPluginOffset < 0)
        return FALSE;

    if (RpMaterialRegisterPluginStream(rwID_CUSTOMENVMAPMATPLUGIN, pluginEnvMatStreamReadCB, pluginEnvMatStreamWriteCB,
                                       pluginEnvMatStreamGetSizeCB) < 0)
    {
        ms_envMapPluginOffset = -1;
        return FALSE;
    }

    SetCustomEnvMapPipeMaterialDataDefaults(&fakeEnvMapPipeMatData);

    ms_envMapAtmPluginOffset =
        RpAtomicRegisterPlugin(sizeof(CustomEnvMapPipeAtomicData *), rwID_CUSTOMENVMAPATMPLUGIN,
                               pluginEnvAtmConstructorCB, pluginEnvAtmDestructorCB, pluginEnvAtmCopyConstructorCB);
    if (ms_envMapAtmPluginOffset < 0)
        return FALSE;

    ms_specularMapPluginOffset =
        RpMaterialRegisterPlugin(sizeof(CustomSpecMapPipeMaterialData *), rwID_CUSTOMSPECMAPMATPLUGIN,
                                 pluginSpecMatConstructorCB, pluginSpecMatDestructorCB, pluginSpecMatCopyConstructorCB);
    if (ms_specularMapPluginOffset < 0)
        return FALSE;

    if (RpMaterialRegisterPluginStream(rwID_CUSTOMSPECMAPMATPLUGIN, pluginSpecMatStreamReadCB,
                                       pluginSpecMatStreamWriteCB, pluginSpecMatStreamGetSizeCB) < 0)
    {
        ms_specularMapPluginOffset = -1;
        return FALSE;
    }

    return TRUE;
}

void CCustomCarEnvMapPipeline::SetCustomEnvMapPipeMaterialDataDefaults(CustomEnvMapPipeMaterialData *pData)
{
    pData->SetfEnvScaleX(1.0f);
    pData->SetfEnvScaleY(1.0f);
    pData->SetfEnvTransSclX(1.0f);
    pData->SetfEnvTransSclY(1.0f);
    pData->SetfShininess(1.0f);
    pData->pEnvTexture = NULL;
    pData->nCurrentRenderFrame = 0;
}

// Materials with the default settings share fakeEnvMapPipeMatData: one about to change gets its own copy from the pool
// first (and keeps the shared one if the pool is full)
CustomEnvMapPipeMaterialData *
CCustomCarEnvMapPipeline::DuplicateCustomEnvMapPipeMaterialData(CustomEnvMapPipeMaterialData **ppData)
{
    CustomEnvMapPipeMaterialData *pData = *ppData;

    if (pData == &fakeEnvMapPipeMatData)
    {
        pData = m_gEnvMapPipeMatDataPool->New();
        *ppData = pData;
        if (pData)
            *pData = fakeEnvMapPipeMatData;
    }

    return pData;
}

void *CCustomCarEnvMapPipeline::pluginEnvMatConstructorCB(void *object, RwInt32 offsetInObject, RwInt32 sizeInObject)
{
    CustomEnvMapPipeMaterialData **ppData = (CustomEnvMapPipeMaterialData **)((uint8 *)object + offsetInObject);
    *ppData = &fakeEnvMapPipeMatData;
    return object;
}

void *CCustomCarEnvMapPipeline::pluginEnvMatDestructorCB(void *object, RwInt32 offsetInObject, RwInt32 sizeInObject)
{
    CustomEnvMapPipeMaterialData **ppData = (CustomEnvMapPipeMaterialData **)((uint8 *)object + offsetInObject);
    CustomEnvMapPipeMaterialData *pData = *ppData;

    if (pData != &fakeEnvMapPipeMatData && pData)
    {
        m_gEnvMapPipeMatDataPool->Delete(pData);
        *ppData = NULL;
    }

    return object;
}

void *CCustomCarEnvMapPipeline::pluginEnvMatCopyConstructorCB(void *dstObject, const void *srcObject,
                                                              RwInt32 offsetInObject, RwInt32 sizeInObject)
{
    CustomEnvMapPipeMaterialData **ppSrcData = (CustomEnvMapPipeMaterialData **)((uint8 *)srcObject + offsetInObject);
    CustomEnvMapPipeMaterialData **ppDstData = (CustomEnvMapPipeMaterialData **)((uint8 *)dstObject + offsetInObject);

    CustomEnvMapPipeMaterialData *pSrcData = *ppSrcData;
    CustomEnvMapPipeMaterialData *pDstData = *ppDstData;

    if (pSrcData)
    {
        if (!pDstData)
        {
            pDstData = m_gEnvMapPipeMatDataPool->New();
            *ppDstData = pDstData;
            if (!pDstData)
            {
                *ppDstData = &fakeEnvMapPipeMatData;
                return dstObject;
            }
        }

        // original bug: sizeInObject is the plugin's slot, a pointer, so only the data's first 4 bytes are copied
        memcpy(pDstData, pSrcData, sizeInObject);
    }

    return dstObject;
}

inline void CopyCustomEnvMapPipeMaterialDataDiskToMem(CustomEnvMapPipeMaterialDiskData *pDiskData,
                                                      CustomEnvMapPipeMaterialData *pMemData)
{
    if ((int)pDiskData->fShininess)
        pDiskData->fShininess -= (int)pDiskData->fShininess;

    pMemData->SetfEnvScaleX(pDiskData->fEnvScaleX);
    pMemData->SetfEnvScaleY(pDiskData->fEnvScaleY);
    pMemData->SetfEnvTransSclX(pDiskData->fEnvTransSclX);
    pMemData->SetfEnvTransSclY(pDiskData->fEnvTransSclY);
    pMemData->SetfShininess(pDiskData->fShininess);
    pMemData->pEnvTexture = pDiskData->pEnvTexture;
    pMemData->nCurrentRenderFrame = 0;
}

inline void CopyCustomEnvMapPipeMaterialDataMemToDisk(CustomEnvMapPipeMaterialData *pMemData,
                                                      CustomEnvMapPipeMaterialDiskData *pDiskData)
{
    pDiskData->fEnvScaleX = pMemData->GetfEnvScaleX();
    pDiskData->fEnvScaleY = pMemData->GetfEnvScaleY();
    pDiskData->fEnvTransSclX = pMemData->GetfEnvTransSclX();
    pDiskData->fEnvTransSclY = pMemData->GetfEnvTransSclY();
    pDiskData->fShininess = pMemData->GetfShininess();
    pDiskData->pEnvTexture = pMemData->pEnvTexture;
}

RwStream *CCustomCarEnvMapPipeline::pluginEnvMatStreamReadCB(RwStream *stream, RwInt32 binaryLength, void *object,
                                                             RwInt32 offsetInObject, RwInt32 sizeInObject)
{
    CustomEnvMapPipeMaterialDiskData tempDiskData;
    tempDiskData.pEnvTexture = NULL;

    RwStreamRead(stream, &tempDiskData, binaryLength);

    CustomEnvMapPipeMaterialData **ppData = (CustomEnvMapPipeMaterialData **)((uint8 *)object + offsetInObject);

    CustomEnvMapPipeMaterialData tempData;
    CopyCustomEnvMapPipeMaterialDataDiskToMem(&tempDiskData, &tempData);

    if (IsCustomEnvMapPipeMaterialDataDefault(&tempData))
    {
        *ppData = &fakeEnvMapPipeMatData;
    }
    else
    {
        CustomEnvMapPipeMaterialData *pData = m_gEnvMapPipeMatDataPool->New();
        *ppData = pData;
        if (pData == NULL)
        {
            *ppData = &fakeEnvMapPipeMatData;
            return stream;
        }
        *pData = tempData;
    }

    return stream;
}

RwStream *CCustomCarEnvMapPipeline::pluginEnvMatStreamWriteCB(RwStream *stream, RwInt32 binaryLength,
                                                              const void *object, RwInt32 offsetInObject,
                                                              RwInt32 sizeInObject)
{
    CustomEnvMapPipeMaterialData **ppData = (CustomEnvMapPipeMaterialData **)((uint8 *)object + offsetInObject);
    CustomEnvMapPipeMaterialData *pData = *ppData;
    CustomEnvMapPipeMaterialDiskData diskData;

    // the PC 1.0 build has this in an `if (pData)` with a second copy and write after it (#2488); on Android the two
    // copies merge and tempData's block goes, whose range in the original covers the write and not the return
    {
        CustomEnvMapPipeMaterialData tempData;
        CopyCustomEnvMapPipeMaterialDataMemToDisk(pData, &diskData);
        RwStreamWrite(stream, &diskData, binaryLength);
    }

    return stream;
}

RwInt32 CCustomCarEnvMapPipeline::pluginEnvMatStreamGetSizeCB(const void *object, RwInt32 offsetInObject,
                                                              RwInt32 sizeInObject)
{
    if (!object)
        return 0;

    return sizeof(CustomEnvMapPipeMaterialDiskData);
}

void CCustomCarEnvMapPipeline::SetCustomEnvMapPipeAtomicDataDefaults(CustomEnvMapPipeAtomicData *pData)
{
    pData->fOffsetU = 0.0f;
    pData->fPrevMapPosX = 0.0f;
    pData->fPrevMapPosY = 0.0f;
}

CustomEnvMapPipeAtomicData *CCustomCarEnvMapPipeline::AllocEnvMapPipeAtomicData(RpAtomic *pAtomic)
{
    CustomEnvMapPipeAtomicData **ppData = (CustomEnvMapPipeAtomicData **)((uint8 *)pAtomic + ms_envMapAtmPluginOffset);
    CustomEnvMapPipeAtomicData *pData = *ppData;

    if (pData == NULL)
    {
        *ppData = m_gEnvMapPipeAtmDataPool->New();
        if (*ppData == NULL)
            return NULL;
        pData = *ppData;
        SetCustomEnvMapPipeAtomicDataDefaults(pData);
    }

    return pData;
}

void *CCustomCarEnvMapPipeline::pluginEnvAtmConstructorCB(void *object, RwInt32 offsetInObject, RwInt32 sizeInObject)
{
    CustomEnvMapPipeAtomicData **ppData = (CustomEnvMapPipeAtomicData **)((uint8 *)object + offsetInObject);
    *ppData = NULL;
    return object;
}

void *CCustomCarEnvMapPipeline::pluginEnvAtmDestructorCB(void *object, RwInt32 offsetInObject, RwInt32 sizeInObject)
{
    CustomEnvMapPipeAtomicData **ppData = (CustomEnvMapPipeAtomicData **)((uint8 *)object + offsetInObject);
    CustomEnvMapPipeAtomicData *pData = *ppData;

    if (pData)
    {
        m_gEnvMapPipeAtmDataPool->Delete(pData);
        *ppData = NULL;
    }

    return object;
}

void *CCustomCarEnvMapPipeline::pluginEnvAtmCopyConstructorCB(void *dstObject, const void *srcObject,
                                                              RwInt32 offsetInObject, RwInt32 sizeInObject)
{
    CustomEnvMapPipeAtomicData **ppSrcData = (CustomEnvMapPipeAtomicData **)((uint8 *)srcObject + offsetInObject);
    CustomEnvMapPipeAtomicData **ppDstData = (CustomEnvMapPipeAtomicData **)((uint8 *)dstObject + offsetInObject);

    CustomEnvMapPipeAtomicData *pSrcData = *ppSrcData;
    CustomEnvMapPipeAtomicData *pDstData = *ppDstData;

    if (pSrcData)
    {
        if (!pDstData)
            *ppDstData = pDstData = m_gEnvMapPipeAtmDataPool->New();

        // original bug: sizeInObject is the plugin's slot, a pointer, so only the data's first 4 bytes are copied
        if (pDstData)
            memcpy(pDstData, pSrcData, sizeInObject);
    }

    return dstObject;
}

void *CCustomCarEnvMapPipeline::pluginSpecMatConstructorCB(void *object, int offsetInObject, int sizeInObject)
{
    CustomSpecMapPipeMaterialData **ppExtData = SPECMAPPIPEDATAPTRPTR(object);
    *ppExtData = NULL;
    return object;
}

void *CCustomCarEnvMapPipeline::pluginSpecMatDestructorCB(void *object, int offsetInObject, int sizeInObject)
{
    CustomSpecMapPipeMaterialData **ppExtData = SPECMAPPIPEDATAPTRPTR(object);
    CustomSpecMapPipeMaterialData *pExtData = *ppExtData;

    if (pExtData)
    {
        if (pExtData->pSpecularTexture)
        {
            RwTextureDestroy(pExtData->pSpecularTexture);
            pExtData->pSpecularTexture = NULL;
        }

        m_gSpecMapPipeMatDataPool->Delete(pExtData);
        *ppExtData = NULL;
    }

    return object;
}

void *CCustomCarEnvMapPipeline::pluginSpecMatCopyConstructorCB(void *dstObject, const void *srcObject,
                                                               int offsetInObject, int sizeInObject)
{
    CustomSpecMapPipeMaterialData *pSrcData = *SPECMAPPIPEDATAPTRPTR(srcObject);

    CustomSpecMapPipeMaterialData **ppDstData = SPECMAPPIPEDATAPTRPTR(dstObject);
    CustomSpecMapPipeMaterialData *pDstData = *ppDstData;

    if (pSrcData)
    {
        if (!pDstData)
        {
            pDstData = m_gSpecMapPipeMatDataPool->New();
            *ppDstData = pDstData;
        }

        if (pDstData)
        {
            pDstData->fSpecularity = pSrcData->fSpecularity;
            pDstData->pSpecularTexture = pSrcData->pSpecularTexture;
            if (pDstData->pSpecularTexture)
                RwTextureAddRef(pDstData->pSpecularTexture);
        }
    }

    return dstObject;
}

RwStream *CCustomCarEnvMapPipeline::pluginSpecMatStreamReadCB(RwStream *pStream, RwInt32 len, void *pData,
                                                              RwInt32 offset, RwInt32 size)
{
    CustomSpecMapPipeMaterialData **ppExtData = SPECMAPPIPEDATAPTRPTR(pData);
    CustomSpecMapPipeMaterialData *pExtData;

    CustomSpecMapPipeMaterialDiskData diskData;
    RwStreamRead(pStream, &diskData, len);

    TextureDatabaseRuntime::Register(TextureDatabaseRuntime::GetDatabase("txd"));

    if (diskData.fSpecularity != 0.0f)
    {
        RwTexture *specTex = RwTextureRead(diskData.cName, NULL);
        if (specTex)
        {
            pExtData = m_gSpecMapPipeMatDataPool->New();
            *ppExtData = pExtData;
            if (pExtData)
            {
                pExtData->pSpecularTexture = specTex;
                pExtData->fSpecularity = diskData.fSpecularity;
            }
        }
    }

    return pStream;
}

RwStream *CCustomCarEnvMapPipeline::pluginSpecMatStreamWriteCB(RwStream *pStream, RwInt32 len, const void *pData,
                                                               RwInt32 offset, RwInt32 size)
{
    CustomSpecMapPipeMaterialData *pExtData = *SPECMAPPIPEDATAPTRPTR(pData);
    CustomSpecMapPipeMaterialDiskData diskData;
    memset(&diskData, 0, sizeof(diskData));

    if (pExtData)
    {
        diskData.fSpecularity = pExtData->fSpecularity;
        if (pExtData->pSpecularTexture)
            strncpy(diskData.cName, pExtData->pSpecularTexture->name, sizeof(diskData.cName));
    }

    RwStreamWrite(pStream, &diskData, len);

    return pStream;
}

RwInt32 CCustomCarEnvMapPipeline::pluginSpecMatStreamGetSizeCB(const void *pData, RwInt32 offset, RwInt32 size)
{
    if (ms_specularMapPluginOffset == -1)
        return -1;

    CustomSpecMapPipeMaterialData *pExtData = *SPECMAPPIPEDATAPTRPTR(pData);  // unused, as in the original

    return sizeof(CustomSpecMapPipeMaterialDiskData);
}
