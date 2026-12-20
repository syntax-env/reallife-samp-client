// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../Core/dma.h"
#include "../Maths/Vector.h"
#include "color.h"
#include "../../RWMBR/SDK/os/mbr/ostypes.h"
#include "../../RWMBR/SDK/src/batextur.h"

// defined in clouds.cpp; that this header declares them is unconfirmed
extern RwTexture *gpCloudTex[2];
extern RwTexture *gpMoonMask;

// Names ours, not the original's (unconfirmed)
#define NUM_VOLUMETRIC_CLOUDS 180
#define NUM_VOLUMETRIC_CLOUD_VERTICES 18  // three crossed quads, two triangles (six vertices) each
#define NUM_MOVING_FOG 50
#define NUM_MOVING_FOG_VERTICES 6  // a quad, two triangles

class CClouds
{
public:
    // The DWARF's (anonymous, in the original's clouds.h at line 68)
    enum
    {
        V_CLOUD_TEXTURE_1,
        V_CLOUD_TEXTURES_TOTAL
    };

    static float CloudRotation;
    static UInt32 IndividualRotation;
    static CRGBA ms_colourTop;
    static CRGBA ms_colourBottom;
    static float ms_horizonZ;
    static float ms_cameraRoll;
    static float ms_HorizonTilt;
    static float m_fFrothIntensity;
    static CVector m_FrothCoors;
    static void Init();
    static void Shutdown();
    static void Update();
    static void Render();
    static void SetUpOneSkyPoly(CVector Coors1, CVector Coors2, CVector Coors3, CVector Coors4, UInt8 R_1and2,
                                UInt8 G_1and2, UInt8 B_1and2, UInt8 R_3and4, UInt8 G_3and4, UInt8 B_3and4);
    static void RenderSkyPolys();
    static void RenderBottomFromHeight();
    static float m_fVolumetricCloudDensity;
    static Int32 m_VolumetricCloudsUsedNum;
    static bool m_bVolumetricCloudHeightSwitch;
    static float m_fVolumetricCloudMaxDistance;
    static float m_fVolumetricCloudWindMoveFactor;
    struct volumeClouds
    {
        bool bUsed[NUM_VOLUMETRIC_CLOUDS];
        bool bJustCreated[NUM_VOLUMETRIC_CLOUDS];
        CVector pos[NUM_VOLUMETRIC_CLOUDS];
        CVector size[NUM_VOLUMETRIC_CLOUDS];
        Int32 alpha[NUM_VOLUMETRIC_CLOUDS];
        RwTexture *pTexture[V_CLOUD_TEXTURES_TOTAL];
        CVector quadNormal[3];
        RwReal modelX[NUM_VOLUMETRIC_CLOUD_VERTICES];
        RwReal modelY[NUM_VOLUMETRIC_CLOUD_VERTICES];
        RwReal modelZ[NUM_VOLUMETRIC_CLOUD_VERTICES];
        RwReal modelU[NUM_VOLUMETRIC_CLOUD_VERTICES];
        RwReal modelV[NUM_VOLUMETRIC_CLOUD_VERTICES];
    };
    static CClouds::volumeClouds ms_vc;
    static void VolumetricCloudsInit();
    static Int32 VolumetricClouds_GetFirstFreeSlot();
    static void VolumetricClouds_Delete(Int32 id);
    static Int32 VolumetricClouds_Create(CVector *pPos);
    static float VolumetricCloudsGetMaxDistance();
    static void VolumetricCloudsRender();
    struct movingFog
    {
        bool bUsed[NUM_MOVING_FOG];
        CVector pos[NUM_MOVING_FOG];
        RwReal fSize[NUM_MOVING_FOG];
        float fAlpha[NUM_MOVING_FOG];
        float fAlphaMax[NUM_MOVING_FOG];
        CVector windVector;
        float fSpeedFactor[NUM_MOVING_FOG];
        RwReal modelU[NUM_MOVING_FOG_VERTICES];
        RwReal modelV[NUM_MOVING_FOG_VERTICES];
        Int32 quadVT[NUM_MOVING_FOG_VERTICES];
    };
    static CClouds::movingFog ms_mf;
    static void MovingFogInit();
    static float MovingFog_GetFXIntensity();
    static CVector MovingFog_GetWind();
    static Int32 MovingFog_GetFirstFreeSlot();
    static void MovingFog_Delete(Int32 id);
    static void MovingFog_Create(CVector *pPos);
    static void MovingFog_Update();
    static void MovingFogRender();
};
