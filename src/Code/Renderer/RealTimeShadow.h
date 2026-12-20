// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../Core/Endianness.h"
#include "../Core/dma.h"
#include "../../RWMBR/SDK/os/mbr/ostypes.h"
#include "../../RWMBR/SDK/src/bacamera.h"
#include "../../RWMBR/SDK/src/baframe.h"
#include "../../RWMBR/SDK/src/baraster.h"
#include "../../RWMBR/SDK/src/batextur.h"
#include "../../RWMBR/SDK/src/plcore/bacolor.h"
#include "../../RWMBR/SDK/src/plcore/batypes.h"
#include "../../RWMBR/SDK/world/baclump.h"
#include "../../RWMBR/SDK/world/balight.h"

// CRealTimeShadowManager's shadow pool (and the shadow cameras it makes for them)
// name ours, not the original's (unconfirmed)
#define MAX_REALTIME_SHADOWS 40

class CPed;
class CPhysical;
class CRealTimeShadow;
class CShadowCamera;

class CShadowCamera
{
    RwCamera *m_pShadowCamera;
    RwTexture *m_pShadowTexture;
public:
    CShadowCamera();
    ~CShadowCamera();
    RwCamera *Create(RwInt32 res);
    void Destroy();
    void ReInitRasters();
    RwCamera *SetFrustum(RwReal objectRadius);
    RwCamera *SetLight(RpLight *light);
    RwCamera *SetCenter(RwV3d *center);
    RwCamera *Update(RpClump *pClump, bool isVehicle, CPed *playerPed);
    RwCamera *Update(RpAtomic *pAtomic);
    RwRaster *ShadowRasterRender(RwV2d *_vx);
    RwRaster *GetRwRenderRaster();
    RwTexture *GetRwRenderTexture();
    RwCamera *GetRwCamera() { return m_pShadowCamera; }
    operator RwCamera *();
    RwRaster *RasterResample(RwRaster *pSourceRaster);
    RwRaster *RasterBlur(RwRaster *pSourceRaster, int numPass);
    RwRaster *RasterGradient(RwRaster *pSourceRaster);
    RwRaster *MakeGradientRaster();
    RwRaster *DrawOutlineBorder(const RwRGBA &color);
private:
    void InvertRaster();
    void ApplyAlphaMapToRaster();
};

class CRealTimeShadow
{
public:
    CPhysical *m_pPhysical;
    bool8 m_usedThisFrame;
    int8 m_fadeVal;
private:
    CShadowCamera *m_ShadowCamera;
    bool m_bAAResample;
    unsigned int m_nNumBlurPass;
    bool m_bGradientDistDisappear;
    RwUInt32 m_rpObjectType;
    RpLight *m_pDirectionalLight;
    RwSphere m_ClumpBoundingSphere;
    RwSphere m_ClumpWorldBoundingSphere;
    // CRealTimeShadowManager::Update hands out the cameras (not in the DWARF: friends never are)
    friend class CRealTimeShadowManager;
    // CShadows::RenderStoredShadows reads the world bounding sphere's radius directly
    friend class CShadows;
public:
    CRealTimeShadow();
    ~CRealTimeShadow();
    bool Create(int type, bool bResampleRaster, int NumBlurPass, bool bGradientDistDisappear);
    bool SetShadowedObject(CPhysical *pPhysical);
    void Destroy();
    RwTexture *Update();
    RwTexture *GetShadowRwTexture();
    void Render(int32 shadowNum, float ShadowStrength);
    RwFrame *SetLightProperties(float Azimuth, float Elevation, bool bUpdateCamera);
    void DrawBorderAroundTexture(const RwRGBA &borderColor);
    RwSphere *GetClumpBoundingSphere();
    RwSphere *GetClumpWorldBoundingSphere();
    CShadowCamera *GetShadowCamera();
};

class CRealTimeShadowManager
{
public:
    bool8 m_initialised;
    CRealTimeShadow *m_pRealTimeShadows[MAX_REALTIME_SHADOWS];
    bool m_updatingShadows;
    CShadowCamera m_IPCameraMB;
    CShadowCamera m_IPCameraGradient;
private:
    static int CamDistComp(const void *a, const void *b);
public:
    CRealTimeShadowManager();
    ~CRealTimeShadowManager();
    void Init();
    void Exit();
    void Update();
    void ReInit();
    void DoShadowThisFrame(CPhysical *pPhysical);
    CRealTimeShadow *GetRealTimeShadow(CPhysical *pPhysical);
    void ReturnRealTimeShadow(CRealTimeShadow *pRealTimeShadow);
};

// defined in RealTimeShadow.cpp
extern CRealTimeShadowManager g_realTimeShadowMan;
RwBool Im2DRenderQuad(float x1, float y1, float x2, float y2, float z, float recipCamZ, float uvOffset);
