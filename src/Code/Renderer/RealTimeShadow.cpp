#include "RealTimeShadow.h"
#include "color.h"
#include "Shadows.h"
#include "../Core/Camera.h"
#include "../Core/Physical.h"
#include "../Core/TimeCycle.h"
#include "../Maths/Maths.h"
#include "../FrontEnd/MobileSettings.h"
#include "../Peds/Ped.h"
#include "../Peds/PedIK.h"
#include "../Peds/PedIntelligence.h"
#include "../RwStuff/handy.h"
#include "../RwStuff/VisibilityPlugins.h"
#include "../Task/TaskJumpFall.h"
#include "../Weapons/Weapon.h"
#include "../../RWMBR/SDK/driver/mbr/drvmodel.h"
#include "../../RWMBR/SDK/plugin/hanim/rphanim.h"
#include "../../RWMBR/SDK/src/baimage.h"
#include "../../RWMBR/SDK/src/baimras.h"
#include "../../RWMBR/SDK/src/plcore/baimmedi.h"
#include "../../RWMBR/SDK/src/plcore/bavector.h"
#include <stdlib.h>

// defined in Vehicle.cpp; where the original declared it is unknown
extern float carLodLerp;

CRealTimeShadowManager g_realTimeShadowMan;

CShadowCamera::CShadowCamera()
{
    m_pShadowCamera = NULL;
    m_pShadowTexture = NULL;
}

CShadowCamera::~CShadowCamera()
{
    Destroy();
}

RwCamera *CShadowCamera::Create(RwInt32 res)
{
    const int size = 1 << res;

    m_pShadowCamera = RwCameraCreate();
    if (m_pShadowCamera)
    {
        RwCameraSetFrame(m_pShadowCamera, RwFrameCreate());
        if (RwCameraGetFrame(m_pShadowCamera))
        {
            RwRaster *raster = RwRasterCreate(size, size, 0, rwRASTERTYPECAMERATEXTURE);

            if (raster)
            {
                RwCameraSetRaster(m_pShadowCamera, raster);

                m_pShadowTexture = RwTextureCreate(raster);
                if (m_pShadowTexture)
                {
                    RwTextureSetAddressing(m_pShadowTexture, rwTEXTUREADDRESSCLAMP);
                    RwTextureSetFilterMode(m_pShadowTexture, rwFILTERLINEAR);

                    RwCameraSetProjection(m_pShadowCamera, rwPARALLEL);

                    return m_pShadowCamera;
                }
            }
        }
    }

    Destroy();

    return NULL;
}

void CShadowCamera::Destroy()
{
    if (m_pShadowCamera)
    {
        RwFrame *frame = RwCameraGetFrame(m_pShadowCamera);
        if (frame)
        {
            RwCameraSetFrame(m_pShadowCamera, NULL);
            RwFrameDestroy(frame);
        }

        RwRaster *raster = RwCameraGetRaster(m_pShadowCamera);
        if (raster)
        {
            RwCameraSetRaster(m_pShadowCamera, NULL);
            RwRasterDestroy(raster);
        }

        if (m_pShadowTexture)
        {
            RwTextureSetRaster(m_pShadowTexture, NULL);
            RwTextureDestroy(m_pShadowTexture);
            m_pShadowTexture = NULL;
        }

        RwCameraDestroy(m_pShadowCamera);
        m_pShadowCamera = NULL;
    }
}

void CShadowCamera::ReInitRasters()
{
    RwRaster *pRaster = RwCameraGetRaster(m_pShadowCamera);

    int32 size = RwRasterGetWidth(pRaster);

    RwCameraSetRaster(m_pShadowCamera, NULL);
    RwRasterDestroy(pRaster);

    RwRaster *pNewRaster = RwRasterCreate(size, size, 0, rwRASTERTYPECAMERATEXTURE);

    RwCameraSetRaster(m_pShadowCamera, pNewRaster);
    RwTextureSetRaster(m_pShadowTexture, pNewRaster);
}

RwCamera *CShadowCamera::SetFrustum(RwReal objectRadius)
{
    RwCameraSetFarClipPlane(m_pShadowCamera, 2.0f * objectRadius);
    RwCameraSetNearClipPlane(m_pShadowCamera, objectRadius * 0.001f);

    RwV2d vw;
    vw.x = objectRadius;
    vw.y = -objectRadius;

    RwCameraSetViewWindow(m_pShadowCamera, &vw);

    return m_pShadowCamera;
}

RwCamera *CShadowCamera::SetLight(RpLight *light)
{
    RwFrame *camFrame = RwCameraGetFrame(m_pShadowCamera);
    RwFrame *lightFrame = RpLightGetFrame(light);
    RwMatrix *camMatrix = RwFrameGetMatrix(camFrame);
    RwMatrix *lightMatrix = RwFrameGetMatrix(lightFrame);

    *RwMatrixGetRight(camMatrix) = *RwMatrixGetRight(lightMatrix);
    *RwMatrixGetUp(camMatrix) = *RwMatrixGetUp(lightMatrix);
    *RwMatrixGetAt(camMatrix) = *RwMatrixGetAt(lightMatrix);

    RwMatrixUpdate(camMatrix);
    RwFrameUpdateObjects(camFrame);

    return m_pShadowCamera;
}

RwCamera *CShadowCamera::SetCenter(RwV3d *center)
{
    RwFrame *camFrame = RwCameraGetFrame(m_pShadowCamera);
    RwMatrix *camMatrix = RwFrameGetMatrix(camFrame);
    RwV3d *camPos = RwMatrixGetPos(camMatrix);

    *camPos = *center;
    RwV3dIncrementScaled(camPos, RwMatrixGetAt(camMatrix), -0.5f * RwCameraGetFarClipPlane(m_pShadowCamera));

    RwMatrixUpdate(camMatrix);
    RwFrameUpdateObjects(camFrame);
    RwFrameOrthoNormalize(camFrame);

    return m_pShadowCamera;
}

static RpAtomic *ShCamStdClumpRenderCB(RpAtomic *pAtomic, void *pData)
{
    RpAtomicCallBackRender pOldCB = RpAtomicGetRenderCallBack(pAtomic);
    RpAtomicSetRenderCallBack(pAtomic, AtomicDefaultRenderCallBack);
    RpAtomicRender(pAtomic);
    RpAtomicSetRenderCallBack(pAtomic, pOldCB);

    return pAtomic;
}

static RpAtomic *ShCamStdClumpRenderVehicleCB(RpAtomic *pAtomic, void *pData)
{
    if (RpAtomicGetFlags(pAtomic) & rpATOMICRENDER)
    {
        if (RpAtomicGetRenderCallBack(pAtomic) != CVisibilityPlugins::RenderVehicleReallyLowDetailCB)
            AtomicDefaultRenderCallBack(pAtomic);
    }

    return pAtomic;
}

#ifdef SAMP_BUILD
#include "../../../port/samp/samp_engine_hooks.h"
static CPed *g_sampShadowPed = NULL;
#endif

RwCamera *CShadowCamera::Update(RpClump *pClump, bool isVehicle, CPed *playerPed)
{
    CRGBA bgColor(255, 255, 255, 0);

    RwCameraClear(m_pShadowCamera, &bgColor, rwCAMERACLEARIMAGE | rwCAMERACLEARZ);

    if (RwCameraBeginUpdate(m_pShadowCamera))
    {
        RwRenderStateSet(rwRENDERSTATEFOGENABLE, (void *)FALSE);

        if (isVehicle == true)
        {
            RwRenderStateSet(rwRENDERSTATECULLMODE, (void *)rwCULLMODECULLNONE);
            CVisibilityPlugins::SetupVehicleVariables(pClump);
            carLodLerp = 1.0f;
        }

        RpGeometry *pGeometry = RpAtomicGetGeometry(GetFirstAtomic(pClump));

        RwUInt32 flags, oldFlags;
        flags = oldFlags = RpGeometryGetFlags(pGeometry);

        flags &= ~(rpGEOMETRYTEXTURED | rpGEOMETRYPRELIT | rpGEOMETRYLIGHT | rpGEOMETRYMODULATEMATERIALCOLOR |
                   rpGEOMETRYTEXTURED2);

        RpGeometrySetFlags(pGeometry, flags);

#ifdef SAMP_BUILD
        bool drewOutfitShadow = (!isVehicle && g_sampShadowPed && SampHook_OnRenderPedShadow(g_sampShadowPed));
        if (!drewOutfitShadow)
#endif
        {
            if (isVehicle == true)
                RpClumpForAllAtomics(pClump, ShCamStdClumpRenderVehicleCB, NULL);
            else
                RpClumpForAllAtomics(pClump, ShCamStdClumpRenderCB, NULL);
        }

        if (playerPed)
        {
            RpClump *gunClump = playerPed->m_pWeaponClump;

            if (gunClump)
            {
                int32 boneTag =
                    playerPed->GetWeapon()->GetWeaponType() == WEAPONTYPE_PARACHUTE ? BONETAG_SPINE1 : BONETAG_R_HAND;

                RpHAnimHierarchy *pHierarchy = GetAnimHierarchyFromSkinClump((RpClump *)playerPed->m_pRwObject);
                RwMatrix *pNodeMatrix =
                    &RpHAnimHierarchyGetMatrixArray(pHierarchy)[RpHAnimIDGetIndex(pHierarchy, boneTag)];

                RwFrame *pWeaponFrame = RpClumpGetFrame(playerPed->m_pWeaponClump);
                RwMatrix *pWeaponMatrix = RwFrameGetMatrix(pWeaponFrame);

                *pWeaponMatrix = *pNodeMatrix;

                if (playerPed->GetWeapon()->GetWeaponType() == WEAPONTYPE_PARACHUTE)
                {
                    static RwV3d parachuteOffset = {0.1f, -0.15f, 0.0f};
                    RwMatrixTranslate(pWeaponMatrix, &parachuteOffset, rwCOMBINEPRECONCAT);
                    RwMatrixRotate(pWeaponMatrix, &CPedIK::YaxisIK, 90.0f, rwCOMBINEPRECONCAT);
                }

                RwFrameUpdateObjects(pWeaponFrame);
            }

            if (playerPed->GetPedIntelligence()->GetTaskJetPack())
                playerPed->GetPedIntelligence()->GetTaskJetPack()->RenderJetPack(playerPed);

            if (gunClump)
                RpClumpForAllAtomics(gunClump, ShCamStdClumpRenderCB, NULL);
        }

        InvertRaster();

        CRGBA borderColor(0, 0, 0, 255);
        DrawOutlineBorder(borderColor);

        if (isVehicle == true)
            RwRenderStateSet(rwRENDERSTATECULLMODE, (void *)rwCULLMODECULLBACK);

        RpGeometrySetFlags(pGeometry, oldFlags);

        RwCameraEndUpdate(m_pShadowCamera);
    }

    return m_pShadowCamera;
}

RwCamera *CShadowCamera::Update(RpAtomic *pAtomic)
{
    CRGBA bgColor(255, 255, 255, 0);

    RwCameraClear(m_pShadowCamera, &bgColor, rwCAMERACLEARIMAGE | rwCAMERACLEARZ);

    if (RwCameraBeginUpdate(m_pShadowCamera))
    {
        RpGeometry *pGeometry = RpAtomicGetGeometry(pAtomic);

        RwUInt32 flags, oldFlags;
        flags = oldFlags = RpGeometryGetFlags(pGeometry);
        flags &= ~(rpGEOMETRYTEXTURED | rpGEOMETRYPRELIT | rpGEOMETRYNORMALS | rpGEOMETRYLIGHT |
                   rpGEOMETRYMODULATEMATERIALCOLOR | rpGEOMETRYTEXTURED2);

        RpGeometrySetFlags(pGeometry, flags);

        RpAtomicCallBackRender pOldCB = RpAtomicGetRenderCallBack(pAtomic);
        RpAtomicSetRenderCallBack(pAtomic, AtomicDefaultRenderCallBack);
        RpAtomicRender(pAtomic);
        RpAtomicSetRenderCallBack(pAtomic, pOldCB);

        RpGeometrySetFlags(pGeometry, oldFlags);

        InvertRaster();

        RwCameraEndUpdate(m_pShadowCamera);
    }

    return m_pShadowCamera;
}

void CShadowCamera::InvertRaster()
{
    RwRaster *camRas = RwCameraGetRaster(m_pShadowCamera);
    RwReal crw = (RwReal)RwRasterGetWidth(camRas) + 10.0f;
    RwReal crh = (RwReal)RwRasterGetHeight(camRas) + 10.0f;

    RwReal recipZ = 1.0f / RwCameraGetNearClipPlane(m_pShadowCamera);

    RwIm2DVertex vx[4];
    RwIm2DVertexSetScreenX(&vx[0], -10.0f);
    RwIm2DVertexSetScreenY(&vx[0], -10.0f);
    RwIm2DVertexSetScreenZ(&vx[0], RwIm2DGetNearScreenZ());
    RwIm2DVertexSetRecipCameraZ(&vx[0], recipZ);
    RwIm2DVertexSetIntRGBA(&vx[0], 255, 255, 255, 255);

    RwIm2DVertexSetScreenX(&vx[1], -10.0f);
    RwIm2DVertexSetScreenY(&vx[1], crh);
    RwIm2DVertexSetScreenZ(&vx[1], RwIm2DGetNearScreenZ());
    RwIm2DVertexSetRecipCameraZ(&vx[1], recipZ);
    RwIm2DVertexSetIntRGBA(&vx[1], 255, 255, 255, 255);

    RwIm2DVertexSetScreenX(&vx[2], crw);
    RwIm2DVertexSetScreenY(&vx[2], -10.0f);
    RwIm2DVertexSetScreenZ(&vx[2], RwIm2DGetNearScreenZ());
    RwIm2DVertexSetRecipCameraZ(&vx[2], recipZ);
    RwIm2DVertexSetIntRGBA(&vx[2], 255, 255, 255, 255);

    RwIm2DVertexSetScreenX(&vx[3], crw);
    RwIm2DVertexSetScreenY(&vx[3], crh);
    RwIm2DVertexSetScreenZ(&vx[3], RwIm2DGetNearScreenZ());
    RwIm2DVertexSetRecipCameraZ(&vx[3], recipZ);
    RwIm2DVertexSetIntRGBA(&vx[3], 255, 255, 255, 255);

    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, (void *)NULL);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDINVDESTCOLOR);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDZERO);

    RwIm2DRenderPrimitive_BUGFIX(rwPRIMTYPETRISTRIP, vx, 4);

    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
}

RwRaster *CShadowCamera::MakeGradientRaster()
{
    if (!m_pShadowCamera)
        return NULL;

    RwIm2DVertex vertex[2];
    RwIm2DVertex *v0 = &vertex[0];
    RwIm2DVertex *v1 = &vertex[1];

    const float RecipCamZ = 1.0f / RwCameraGetNearClipPlane(m_pShadowCamera);
    const float VertZ = RwIm2DGetNearScreenZ();

    RwRaster *pRaster = GetRwRenderRaster();
    const int Width = RwRasterGetWidth(pRaster);
    const int Height = RwRasterGetHeight(pRaster);

    if (Height < 1)
        return NULL;

    if (RwCameraBeginUpdate(m_pShadowCamera))
    {
        RwRenderStateSet(rwRENDERSTATETEXTURERASTER, (void *)NULL);
        RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)FALSE);
        RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)FALSE);
        RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDZERO);
        RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDINVDESTCOLOR);
        RwRenderStateSet(rwRENDERSTATESHADEMODE, (void *)rwSHADEMODEFLAT);

        static int startColor = 128;
        static int endColor = 64;

        const float stepColor = (float)(endColor - startColor) / Height;

        float currColor = startColor;

        // the PC 1.0 build stops at `y < Height` and ends each line at `Width - 1` (#2423); Android's code draws
        // Height + 1 lines out to Width
        for (int y = 0; y <= Height; y++)
        {
            const int col = currColor;

            RwIm2DVertexSetScreenX(v0, 0.0f);
            RwIm2DVertexSetScreenY(v0, y);
            RwIm2DVertexSetScreenZ(v0, VertZ);
            RwIm2DVertexSetRecipCameraZ(v0, RecipCamZ);
            RwIm2DVertexSetIntRGBA(v0, col, col, col, col);

            RwIm2DVertexSetScreenX(v1, Width);
            RwIm2DVertexSetScreenY(v1, y);
            RwIm2DVertexSetScreenZ(v1, VertZ);
            RwIm2DVertexSetRecipCameraZ(v1, RecipCamZ);
            RwIm2DVertexSetIntRGBA(v1, col, col, col, col);

            RwIm2DRenderLine_BUGFIX(vertex, 2, 0, 1);

            currColor += stepColor;
        }

        RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
        RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
        RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
        RwRenderStateSet(rwRENDERSTATESHADEMODE, (void *)rwSHADEMODEGOURAUD);

        RwCameraEndUpdate(m_pShadowCamera);
    }

    return pRaster;
}

void CShadowCamera::ApplyAlphaMapToRaster()
{
    RwRaster *pRaster = GetRwRenderRaster();

    if (pRaster)
    {
        int32 x = RwRasterGetWidth(pRaster);
        int32 y = RwRasterGetHeight(pRaster);

        RwImage *pImage = RwImageCreate(x, y, 32);
        if (pImage)
        {
            RwImageAllocatePixels(pImage);
            InvertRaster();
            RwImageSetFromRaster(pImage, pRaster);
            RwImageMakeMask(pImage);

            RwRasterSetFromImage(pRaster, pImage);
            RwImageDestroy(pImage);
        }
    }
}

RwRaster *CShadowCamera::ShadowRasterRender(RwV2d *_vx)
{
    RwV2d vx[2] = {{0.83f, 0.02f}, {0.98f, 0.17f}};

    if (_vx)
    {
        vx[0] = _vx[0];
        vx[1] = _vx[1];
    }

    RwCamera *camera = RwCameraGetCurrentCamera();

    RwRaster *camRas = RwCameraGetRaster(camera);
    RwReal crw = (RwReal)RwRasterGetWidth(camRas);
    RwReal crh = (RwReal)RwRasterGetHeight(camRas);

    RwReal recipCamZ = 1.0f / RwCameraGetNearClipPlane(camera);

    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDZERO);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDONE);
    RwRenderStateSet(rwRENDERSTATETEXTUREFILTER, (void *)rwFILTERLINEAR);
    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, (void *)GetRwRenderRaster());

    vx[0].x *= crw;
    vx[0].y *= crh;
    vx[1].x *= crw;
    vx[1].y *= crh;
    Im2DRenderQuad(vx[0].x, vx[0].y, vx[1].x, vx[1].y, RwIm2DGetNearScreenZ(), recipCamZ, 0.0f);

    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);

    return camRas;
}

RwRaster *CShadowCamera::GetRwRenderRaster()
{
    return RwCameraGetRaster(m_pShadowCamera);
}

RwTexture *CShadowCamera::GetRwRenderTexture()
{
    return m_pShadowTexture;
}

const float TEXELOFFSET = 0.0f;

RwRaster *CShadowCamera::RasterResample(RwRaster *pSourceRaster)
{
    if (m_pShadowCamera == NULL)
        return NULL;

    RwRaster *destRaster = GetRwRenderRaster();

    float size = (float)RwRasterGetWidth(destRaster);
    float uvOffset = TEXELOFFSET / size;
    float recipCamZ = 1.0f / RwCameraGetNearClipPlane(m_pShadowCamera);

    if (RwCameraBeginUpdate(m_pShadowCamera))
    {
        RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDONE);
        RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDZERO);
        RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)FALSE);
        RwRenderStateSet(rwRENDERSTATETEXTUREFILTER, (void *)rwFILTERLINEAR);
        RwRenderStateSet(rwRENDERSTATETEXTURERASTER, (void *)pSourceRaster);

        Im2DRenderQuad(0.0f, 0.0f, size, size, RwIm2DGetNearScreenZ(), recipCamZ, uvOffset);

        RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
        RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
        RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);

        RwCameraEndUpdate(m_pShadowCamera);
    }

    return destRaster;
}

RwRaster *CShadowCamera::RasterBlur(RwRaster *pSourceRaster, int numPass)
{
    if (m_pShadowCamera == NULL)
        return NULL;

    return pSourceRaster;
}

RwRaster *CShadowCamera::RasterGradient(RwRaster *pSourceRaster)
{
    RwRaster *shadowRaster = GetRwRenderRaster();
    RwRaster *gradientRaster = pSourceRaster;

    float size = (float)RwRasterGetWidth(pSourceRaster);
    float recipCamZ = 1.0f / RwCameraGetNearClipPlane(m_pShadowCamera);

    RwCameraSetRaster(m_pShadowCamera, pSourceRaster);

    if (RwCameraBeginUpdate(m_pShadowCamera))
    {
        RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDZERO);
        RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDSRCCOLOR);
        RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)FALSE);
        RwRenderStateSet(rwRENDERSTATETEXTUREFILTER, (void *)rwFILTERLINEAR);
        RwRenderStateSet(rwRENDERSTATETEXTURERASTER, (void *)shadowRaster);

        Im2DRenderQuad(0.0f, 0.0f, size, size, RwIm2DGetNearScreenZ(), recipCamZ, 0.0f);

        RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
        RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
        RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);

        RwCameraEndUpdate(m_pShadowCamera);
    }

    RwCameraSetRaster(m_pShadowCamera, shadowRaster);

    return gradientRaster;
}

static inline void SetVerts(RwIm2DVertex *v, float x1, float y1, float x2, float y2)
{
    RwIm2DVertexSetScreenX(&v[0], x1);
    RwIm2DVertexSetScreenY(&v[0], y1);

    RwIm2DVertexSetScreenX(&v[1], x2);
    RwIm2DVertexSetScreenY(&v[1], y1);

    RwIm2DVertexSetScreenX(&v[2], x2);
    RwIm2DVertexSetScreenY(&v[2], y2);

    RwIm2DVertexSetScreenX(&v[3], x1);
    RwIm2DVertexSetScreenY(&v[3], y2);
}

RwRaster *CShadowCamera::DrawOutlineBorder(const RwRGBA &color)
{
    RwRaster *pRaster = GetRwRenderRaster();
    const float size = (float)RwRasterGetWidth(pRaster);
    const float screenZ = RwIm2DGetNearScreenZ();
    const float recipCamZ = 1.0f / RwCameraGetNearClipPlane(m_pShadowCamera);

    RwIm2DVertex verts[4];
    RwIm2DVertex *v = verts;

    RwIm2DVertexSetScreenZ(v, screenZ);
    RwIm2DVertexSetIntRGBA(v, color.red, color.green, color.blue, color.alpha);
    RwIm2DVertexSetRecipCameraZ(v, recipCamZ);
    v++;

    RwIm2DVertexSetScreenZ(v, screenZ);
    RwIm2DVertexSetIntRGBA(v, color.red, color.green, color.blue, color.alpha);
    RwIm2DVertexSetRecipCameraZ(v, recipCamZ);
    v++;

    RwIm2DVertexSetScreenZ(v, screenZ);
    RwIm2DVertexSetIntRGBA(v, color.red, color.green, color.blue, color.alpha);
    RwIm2DVertexSetRecipCameraZ(v, recipCamZ);
    v++;

    RwIm2DVertexSetScreenZ(v, screenZ);
    RwIm2DVertexSetIntRGBA(v, color.red, color.green, color.blue, color.alpha);
    RwIm2DVertexSetRecipCameraZ(v, recipCamZ);

    RwImVertexIndex indices[6] = {0, 1, 2, 0, 2, 3};

    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, (void *)NULL);

    {
        const float borderSize = 1.5f;

        SetVerts(verts, -borderSize, -borderSize, size + borderSize, borderSize);
        RwIm2DRenderIndexedPrimitive_BUGFIX(rwPRIMTYPETRILIST, verts, 4, indices, 6);
        SetVerts(verts, -borderSize, -borderSize, borderSize, size + borderSize);
        RwIm2DRenderIndexedPrimitive_BUGFIX(rwPRIMTYPETRILIST, verts, 4, indices, 6);
        SetVerts(verts, size - borderSize, -borderSize, size + borderSize, size + borderSize);
        RwIm2DRenderIndexedPrimitive_BUGFIX(rwPRIMTYPETRILIST, verts, 4, indices, 6);
        SetVerts(verts, -borderSize, size - borderSize, size + borderSize, size + borderSize);
        RwIm2DRenderIndexedPrimitive_BUGFIX(rwPRIMTYPETRILIST, verts, 4, indices, 6);
    }

    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);

    return pRaster;
}

CRealTimeShadow::CRealTimeShadow()
{
    m_pPhysical = NULL;
    m_rpObjectType = -1;
    m_pDirectionalLight = NULL;
    m_nNumBlurPass = 0;
    m_bAAResample = false;
    m_bGradientDistDisappear = false;
    m_usedThisFrame = false;
    m_fadeVal = 0;

    m_ShadowCamera = NULL;
}

CRealTimeShadow::~CRealTimeShadow()
{
    Destroy();
}

bool CRealTimeShadow::Create(int type, bool bResampleRaster, int NumBlurPass, bool bGradientDistDisappear)
{
    m_pDirectionalLight = RpLightCreate(rpLIGHTDIRECTIONAL);
    if (!m_pDirectionalLight)
        return false;

    RwRGBAReal col;
    col.red = col.green = col.blue = 0.8f;
    col.alpha = 0.0f;

    RpLightSetColor(m_pDirectionalLight, &col);

    RwFrame *frame = RwFrameCreate();
    RpLightSetFrame(m_pDirectionalLight, frame);

    // the shadow camera's raster is 1 << size pixels square: 512 for a big shadow (type 0), 256 for a small one, 16
    // for a tiny one
    int size = 4;
    if (type == 0)
        size = 9;
    else if (type == 1)
        size = 8;

    m_ShadowCamera = new CShadowCamera;
    if (!m_ShadowCamera->Create(size))
    {
        Destroy();
        return false;
    }

    m_ShadowCamera->SetLight(m_pDirectionalLight);

    m_nNumBlurPass = NumBlurPass;
    m_bAAResample = bResampleRaster;
    m_bGradientDistDisappear = bGradientDistDisappear;

    return true;
}

bool CRealTimeShadow::SetShadowedObject(CPhysical *pPhysical)
{
    m_pPhysical = pPhysical;
    RwObject *pShadowedObject = pPhysical->GetRwObject();

    if (pShadowedObject == NULL)
        return false;

    m_rpObjectType = RwObjectGetType(pShadowedObject);

    switch (m_rpObjectType)
    {
    case rpATOMIC:
    case rpCLUMP:
        break;
    default:
        Destroy();
        return false;
    }

    if (m_rpObjectType == rpCLUMP)
    {
        RpClump *pClump = (RpClump *)pShadowedObject;
        RpClumpGetBoundingSphere(pClump, &m_ClumpBoundingSphere, true);

        m_ClumpWorldBoundingSphere.radius = m_ClumpBoundingSphere.radius;
        RwV3dTransformPoints(&m_ClumpWorldBoundingSphere.center, &m_ClumpBoundingSphere.center, 1,
                             RwFrameGetMatrix(RpClumpGetFrame(pClump)));
    }
    else if (m_rpObjectType == rpATOMIC)
    {
        RpAtomic *pAtomic = (RpAtomic *)pShadowedObject;
        m_ClumpBoundingSphere = *RpAtomicGetBoundingSphere(pAtomic);

        m_ClumpWorldBoundingSphere.radius = m_ClumpBoundingSphere.radius;
        RwV3dTransformPoints(&m_ClumpWorldBoundingSphere.center, &m_ClumpBoundingSphere.center, 1,
                             RwFrameGetMatrix(RpAtomicGetFrame(pAtomic)));
    }

    m_ShadowCamera->SetFrustum(1.1f * m_ClumpBoundingSphere.radius);
    m_ShadowCamera->SetCenter(&m_ClumpWorldBoundingSphere.center);

    return true;
}

RwFrame *CRealTimeShadow::SetLightProperties(float Azimuth, float Elevation, bool bUpdateCamera)
{
    static const RwV3d Xaxis = {1.0f, 0.0f, 0.0f};
    static const RwV3d Yaxis = {0.0f, 1.0f, 0.0f};
    static const RwV3d Zaxis = {0.0f, 0.0f, 1.0f};

    RwFrame *pFrame = RpLightGetFrame(m_pDirectionalLight);
    if (!pFrame)
        return NULL;

    RwFrameRotate(pFrame, &Yaxis, -Azimuth, rwCOMBINEREPLACE);

    RwV3d newXaxis;
    RwV3dTransformVector(&newXaxis, &Xaxis, RwFrameGetMatrix(pFrame));
    RwFrameRotate(pFrame, &newXaxis, Elevation, rwCOMBINEPOSTCONCAT);

    if (bUpdateCamera == true)
        m_ShadowCamera->SetLight(m_pDirectionalLight);

    return pFrame;
}

void CRealTimeShadow::Destroy()
{
    if (m_ShadowCamera)
    {
        delete m_ShadowCamera;
        m_ShadowCamera = NULL;
    }

    m_pPhysical = NULL;
    m_rpObjectType = -1;

    if (m_pDirectionalLight)
    {
        RwFrame *frame = RpLightGetFrame(m_pDirectionalLight);
        RpLightSetFrame(m_pDirectionalLight, NULL);
        RwFrameDestroy(frame);
        RpLightDestroy(m_pDirectionalLight);
        m_pDirectionalLight = NULL;
    }
}

CShadowCamera *CRealTimeShadow::GetShadowCamera()
{
    return m_ShadowCamera;
}

RwTexture *CRealTimeShadow::Update()
{
    // a switch (the line table has its load at `switch(`'s column) with the same body in both cases, merged by the
    // compiler (the merged call is at line 0)
    switch (m_rpObjectType)
    {
    case rpCLUMP:
    {
        RpAtomic *pAtomic = (RpAtomic *)m_pPhysical->GetRwObject();
        RwFrame *frame = RpAtomicGetFrame(pAtomic);
        RwMatrix *matrix = RwFrameGetMatrix(frame);
        RwV3dTransformPoints(&m_ClumpWorldBoundingSphere.center, &m_ClumpBoundingSphere.center, 1, matrix);
    }
    break;
    case rpATOMIC:
    {
        RpAtomic *pAtomic = (RpAtomic *)m_pPhysical->GetRwObject();
        RwFrame *frame = RpAtomicGetFrame(pAtomic);
        RwMatrix *matrix = RwFrameGetMatrix(frame);
        RwV3dTransformPoints(&m_ClumpWorldBoundingSphere.center, &m_ClumpBoundingSphere.center, 1, matrix);
    }
    break;
    }

    CPed *playerPed = NULL;

    if (MobileSettings::Get(MS_Shadows) == MS_SHADOWS_HIGH && m_pPhysical->GetType() == ENTITY_TYPE_PED &&
        ((CPed *)m_pPhysical)->IsPlayer() == true)
        playerPed = (CPed *)m_pPhysical;

    m_ShadowCamera->SetFrustum(1.1f * m_ClumpBoundingSphere.radius);
    m_ShadowCamera->SetCenter(&m_ClumpWorldBoundingSphere.center);

    if (m_rpObjectType == rpCLUMP)
    {
#ifdef SAMP_BUILD
        g_sampShadowPed = (m_pPhysical->GetType() == ENTITY_TYPE_PED) ? (CPed *)m_pPhysical : NULL;
#endif
        m_ShadowCamera->Update((RpClump *)m_pPhysical->GetRwObject(), m_pPhysical->GetType() == ENTITY_TYPE_VEHICLE,
                               playerPed);
#ifdef SAMP_BUILD
        g_sampShadowPed = NULL;
#endif
    }
    else if (m_rpObjectType == rpATOMIC)
    {
        m_ShadowCamera->Update((RpAtomic *)m_pPhysical->GetRwObject());
    }

    RwRaster *shadowRaster = m_ShadowCamera->GetRwRenderRaster();

    if (m_nNumBlurPass)
        shadowRaster = g_realTimeShadowMan.m_IPCameraMB.RasterBlur(shadowRaster, m_nNumBlurPass);

    if (MobileSettings::Get(MS_Shadows) != MS_SHADOWS_HIGH && m_bGradientDistDisappear)
        g_realTimeShadowMan.m_IPCameraGradient.RasterGradient(shadowRaster);

    return GetShadowRwTexture();
}

RwTexture *CRealTimeShadow::GetShadowRwTexture()
{
    return m_ShadowCamera->GetRwRenderTexture();
}

void CRealTimeShadow::DrawBorderAroundTexture(const RwRGBA &borderColor)
{
    m_ShadowCamera->DrawOutlineBorder(borderColor);
}

void CRealTimeShadow::Render(int32 shadowNum, float ShadowStrength)
{
    int32 xPos = shadowNum % 4;
    int32 yPos = shadowNum / 4;

    RwV2d vx[2];
    vx[0].x = xPos * 0.2f + 0.02f;
    vx[0].y = yPos * 0.2f + 0.02f;
    vx[1].x = xPos * 0.2f + 0.22f;
    vx[1].y = yPos * 0.2f + 0.22f;

    m_ShadowCamera->ShadowRasterRender(vx);
}

RwBool Im2DRenderQuad(RwReal x1, RwReal y1, RwReal x2, RwReal y2, RwReal z, RwReal recipCamZ, RwReal uvOffset)
{
    RwIm2DVertex vx[4];

    RwIm2DVertexSetScreenX(&vx[0], x1);
    RwIm2DVertexSetScreenY(&vx[0], y1);
    RwIm2DVertexSetScreenZ(&vx[0], z);
    RwIm2DVertexSetIntRGBA(&vx[0], 255, 255, 255, 255);
    RwIm2DVertexSetRecipCameraZ(&vx[0], recipCamZ);
    RwIm2DVertexSetU(&vx[0], uvOffset, recipCamZ);
    RwIm2DVertexSetV(&vx[0], uvOffset, recipCamZ);

    RwIm2DVertexSetScreenX(&vx[1], x1);
    RwIm2DVertexSetScreenY(&vx[1], y2);
    RwIm2DVertexSetScreenZ(&vx[1], z);
    RwIm2DVertexSetIntRGBA(&vx[1], 255, 255, 255, 255);
    RwIm2DVertexSetRecipCameraZ(&vx[1], recipCamZ);
    RwIm2DVertexSetU(&vx[1], uvOffset, recipCamZ);
    RwIm2DVertexSetV(&vx[1], 1.0f + uvOffset, recipCamZ);

    RwIm2DVertexSetScreenX(&vx[2], x2);
    RwIm2DVertexSetScreenY(&vx[2], y1);
    RwIm2DVertexSetScreenZ(&vx[2], z);
    RwIm2DVertexSetIntRGBA(&vx[2], 255, 255, 255, 255);
    RwIm2DVertexSetRecipCameraZ(&vx[2], recipCamZ);
    RwIm2DVertexSetU(&vx[2], 1.0f + uvOffset, recipCamZ);
    RwIm2DVertexSetV(&vx[2], uvOffset, recipCamZ);

    RwIm2DVertexSetScreenX(&vx[3], x2);
    RwIm2DVertexSetScreenY(&vx[3], y2);
    RwIm2DVertexSetScreenZ(&vx[3], z);
    RwIm2DVertexSetIntRGBA(&vx[3], 255, 255, 255, 255);
    RwIm2DVertexSetRecipCameraZ(&vx[3], recipCamZ);
    RwIm2DVertexSetU(&vx[3], 1.0f + uvOffset, recipCamZ);
    RwIm2DVertexSetV(&vx[3], 1.0f + uvOffset, recipCamZ);

    RwIm2DRenderPrimitive_BUGFIX(rwPRIMTYPETRISTRIP, vx, 4);

    return TRUE;
}

CRealTimeShadowManager::CRealTimeShadowManager()
{
    m_initialised = false;

    for (int32 i = 0; i < MAX_REALTIME_SHADOWS; i++)
    {
        m_pRealTimeShadows[i] = NULL;
    }

    m_updatingShadows = false;
}

CRealTimeShadowManager::~CRealTimeShadowManager()
{
}

void CRealTimeShadowManager::Init()
{
    if (!m_initialised)
    {
        bool bRasterResample = false;

        int nNumBlurPass = 4;

        bool bGradientDistDisappear = true;

        for (int32 i = 0; i < MAX_REALTIME_SHADOWS; i++)
        {
            m_pRealTimeShadows[i] = new CRealTimeShadow;

            // four big shadows, eight small ones, the rest tiny
            int type;
            if (i < 4)
                type = 0;
            else if (i < 12)
                type = 1;
            else
                type = 2;

            m_pRealTimeShadows[i]->Create(type, bRasterResample, nNumBlurPass, bGradientDistDisappear);
        }

        m_IPCameraMB.Create(7);

        m_IPCameraGradient.Create(7);

        m_IPCameraGradient.MakeGradientRaster();
        m_initialised = true;
    }
}

void CRealTimeShadowManager::Exit()
{
    if (m_initialised)
    {
        for (int32 i = 0; i < MAX_REALTIME_SHADOWS; i++)
        {
            delete m_pRealTimeShadows[i];
            m_pRealTimeShadows[i] = NULL;
        }

        m_IPCameraMB.Destroy();
        m_IPCameraGradient.Destroy();
        m_initialised = false;
    }
}

int CRealTimeShadowManager::CamDistComp(const void *a, const void *b)
{
    const CRealTimeShadow *shadowA = *(const CRealTimeShadow **)a;
    const CRealTimeShadow *shadowB = *(const CRealTimeShadow **)b;

    if (shadowA->m_pPhysical == NULL)
    {
        if (shadowB->m_pPhysical == NULL)
            return 0;
        return 1;
    }

    if (shadowB->m_pPhysical == NULL)
        return -1;

    float DistSqA = (TheCamera.GetPosition() - shadowA->m_pPhysical->GetPosition()).MagnitudeSqr();
    float DistSqB = (TheCamera.GetPosition() - shadowB->m_pPhysical->GetPosition()).MagnitudeSqr();

    return DistSqA < DistSqB ? -1 : 1;
}

void CRealTimeShadowManager::Update()
{
    if (MobileSettings::Get(MS_Shadows) == MS_SHADOWS_OFF)
        return;

    CShadowCamera *cameraObjs[MAX_REALTIME_SHADOWS];

    // the shadows' cameras by raster size: the big ones first (0-3), then the small (4-11) and the tiny (12-39)
    int numBig = 0;

    int numSmall = 4;
    int numTiny = 12;

    for (int32 i = 0; i < MAX_REALTIME_SHADOWS; i++)
    {
        if (m_pRealTimeShadows[i]->GetShadowCamera())
        {
            if (RwRasterGetWidth(m_pRealTimeShadows[i]->GetShadowCamera()->GetRwRenderRaster()) == 16)
                cameraObjs[numTiny++] = m_pRealTimeShadows[i]->GetShadowCamera();
            else if (RwRasterGetWidth(m_pRealTimeShadows[i]->GetShadowCamera()->GetRwRenderRaster()) > 256)
                cameraObjs[numBig++] = m_pRealTimeShadows[i]->GetShadowCamera();
            else
                cameraObjs[numSmall++] = m_pRealTimeShadows[i]->GetShadowCamera();
        }
    }

    // nearest first (the first shadow stays where it is), then the four nearest vehicles get the big cameras
    qsort(&m_pRealTimeShadows[1], 39, sizeof(CRealTimeShadow *), CamDistComp);

    numBig = 0;

    for (int32 i = 0; i < MAX_REALTIME_SHADOWS; i++)
    {
        if (m_pRealTimeShadows[i]->m_pPhysical != NULL &&
            m_pRealTimeShadows[i]->m_pPhysical->GetType() == ENTITY_TYPE_VEHICLE && numBig < 4)
            m_pRealTimeShadows[i]->m_ShadowCamera = cameraObjs[numBig++];
        else
            m_pRealTimeShadows[i]->m_ShadowCamera = NULL;
    }

    // the others take the cameras left, in order: big ones the vehicles didn't use, then small, then tiny
    for (int32 i = 0; i < MAX_REALTIME_SHADOWS; i++)
    {
        if (m_pRealTimeShadows[i]->m_ShadowCamera == NULL)
            m_pRealTimeShadows[i]->m_ShadowCamera = cameraObjs[numBig++];
    }

    m_updatingShadows = true;

    for (int32 i = 0; i < MAX_REALTIME_SHADOWS; i++)
    {
        if (m_pRealTimeShadows[i]->m_pPhysical)
        {
            // a shadow used this frame among the twelve nearest fades in, any other fades out (and is returned once
            // gone)
            if (m_pRealTimeShadows[i]->m_usedThisFrame && i < 12)
                m_pRealTimeShadows[i]->m_fadeVal =
                    m_pRealTimeShadows[i]->m_fadeVal < 90 ? m_pRealTimeShadows[i]->m_fadeVal + 10 : 100;
            else
                m_pRealTimeShadows[i]->m_fadeVal =
                    m_pRealTimeShadows[i]->m_fadeVal - 10 > 0 ? m_pRealTimeShadows[i]->m_fadeVal - 10 : 0;

            if (m_pRealTimeShadows[i]->m_fadeVal == 0)
            {
                ReturnRealTimeShadow(m_pRealTimeShadows[i]);
            }
            else if (m_pRealTimeShadows[i]->m_ShadowCamera)
            {
                bool ret =
                    CShadows::StoreRealTimeShadow(m_pRealTimeShadows[i]->m_pPhysical,
                                                  CTimeCycle::m_fShadowDisplacementX[CTimeCycle::m_CurrentStoredValue],
                                                  CTimeCycle::m_fShadowDisplacementY[CTimeCycle::m_CurrentStoredValue],
                                                  CTimeCycle::m_fShadowFrontX[CTimeCycle::m_CurrentStoredValue],
                                                  CTimeCycle::m_fShadowFrontY[CTimeCycle::m_CurrentStoredValue],
                                                  CTimeCycle::m_fShadowSideX[CTimeCycle::m_CurrentStoredValue],
                                                  CTimeCycle::m_fShadowSideY[CTimeCycle::m_CurrentStoredValue]);
                if (ret == true)
                    m_pRealTimeShadows[i]->Update();
            }
        }
    }

    m_updatingShadows = false;

    for (int32 i = 0; i < MAX_REALTIME_SHADOWS; i++)
    {
        m_pRealTimeShadows[i]->m_usedThisFrame = false;
    }
}

void CRealTimeShadowManager::ReInit()
{
    for (int32 i = 0; i < MAX_REALTIME_SHADOWS; i++)
    {
        if (m_pRealTimeShadows[i]->m_ShadowCamera)
            m_pRealTimeShadows[i]->GetShadowCamera()->ReInitRasters();
    }

    m_IPCameraMB.ReInitRasters();
    m_IPCameraGradient.ReInitRasters();

    m_IPCameraGradient.MakeGradientRaster();
}

void CRealTimeShadowManager::DoShadowThisFrame(CPhysical *pPhysical)
{
    bool8 isPlayer = false;
    if (pPhysical->GetIsTypePed())
        isPlayer = ((CPed *)pPhysical)->GetPedType() == PEDTYPE_PLAYER1;

    if (MobileSettings::Get(MS_Shadows) == MS_SHADOWS_HIGH || isPlayer)
    {
        if (pPhysical->m_pRealTimeShadow)
            pPhysical->m_pRealTimeShadow->m_usedThisFrame = true;
        else
            GetRealTimeShadow(pPhysical);
    }
}

CRealTimeShadow *CRealTimeShadowManager::GetRealTimeShadow(CPhysical *pPhysical)
{
    CRealTimeShadow *pRealTimeShadow = NULL;
    bool8 shadowsAllowed = true;

    bool8 isPlayer = false;
    if (pPhysical->GetIsTypePed())
        isPlayer = ((CPed *)pPhysical)->GetPedType() == PEDTYPE_PLAYER1;

    if (m_initialised && shadowsAllowed)
    {
        if (isPlayer)
        {
            pRealTimeShadow = m_pRealTimeShadows[0];
        }
        else
        {
            for (int i = 1; i < MAX_REALTIME_SHADOWS; i++)
            {
                if (m_pRealTimeShadows[i]->m_pPhysical == NULL)
                    pRealTimeShadow = m_pRealTimeShadows[i];
            }
        }
    }

    if (pRealTimeShadow == NULL)
        return NULL;

    pRealTimeShadow->SetShadowedObject(pPhysical);
    pPhysical->m_pRealTimeShadow = pRealTimeShadow;
    pRealTimeShadow->m_usedThisFrame = true;
    pRealTimeShadow->m_fadeVal = 0;

    return pRealTimeShadow;
}

void CRealTimeShadowManager::ReturnRealTimeShadow(CRealTimeShadow *pRealTimeShadow)
{
    bool8 isPlayer = false;  // unused

    if (m_initialised)
    {
        pRealTimeShadow->m_pPhysical->m_pRealTimeShadow = NULL;
        pRealTimeShadow->m_pPhysical = NULL;
    }
}
