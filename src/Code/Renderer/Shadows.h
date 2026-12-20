#pragma once

#include "../Core/dma.h"
#include "../Maths/Vector.h"
#include "../../OSWrapper/arch64define.h"
#include "../../RWMBR/SDK/driver/mbr/drvmodel.h"
#include "../../RWMBR/SDK/src/batextur.h"
#include "../../RWMBR/SDK/src/pipe/p2/mbr/pip2model.h"

// the shadow pools' sizes (CShadows's arrays and the loops over them)
// names ours, not the original's (unconfirmed)
#define MAX_STORED_SHADOWS 48
#define MAX_STATIC_SHADOWS 48
#define MAX_PERMANENT_SHADOWS 48
#define MAX_POLY_BUNCHES 360

class CEntity;
class CPhysical;
class CPtrList;
class CRealTimeShadow;
class CVehicle;

enum
{
    SHAD_TYPE_NONE,
    SHAD_TYPE_DARK,
    SHAD_TYPE_ADDITIVE,
    SHAD_TYPE_MASKCOLOR,
    SHAD_TYPE_OIL,
    SHAD_TYPE_OIL_BURNING,
    SHAD_TYPE_OIL_DONE_BURNING,
    SHAD_TYPE_OIL_JUST_IGNITED,
    SHAD_TYPE_SCRIPT_OIL,
};

struct CStoredShadow
{
    CVector Coors;
    float ForwardX;
    float ForwardY;
    float SideX;
    float SideY;
    float ShadowDepth;
    float TextureScale;
    RwTexture *pTex;
    CRealTimeShadow *pRealTimeShadow;
    Int16 Brightness;
    UInt8 Type;
    UInt8 Red;
    UInt8 Green;
    UInt8 Blue;
    UInt8 OnWater : 1;
    UInt8 bRendered : 1;
    UInt8 bIsPlayer : 1;
};

struct CPolyBunch
{
    CVector Coors[7];
    CPolyBunch *pNext;
    Int16 NumPoints;
    UInt8 nTextureX[7];
    UInt8 nTextureY[7];
};

class CStaticShadow
{
public:
    u_native ID;
    CPolyBunch *pFirstBunch;
    UInt32 TimeAdded;
    CVector Coors;
    float ForwardX;
    float ForwardY;
    float SideX;
    float SideY;
    float ShadowDepth;
    float TextureScale;
    RwTexture *pTex;
    Int16 Brightness;
    UInt8 Type;
    UInt8 Red;
    UInt8 Green;
    UInt8 Blue;
    UInt8 UpdatedThisFrame;
    bool bRendered;
    bool bFromTree;
    UInt8 lightingMult;
    void Free();
};

struct CPermanentShadow
{
    CVector Coors;
    float ForwardX;
    float ForwardY;
    float SideX;
    float SideY;
    float ShadowDepth;
    float TextureScale;
    UInt32 StartTime;
    UInt32 Duration;
    RwTexture *pTex;
    Int16 Brightness;
    UInt8 Type;
    UInt8 Red;
    UInt8 Green;
    UInt8 Blue;
};

enum VEH_SHD_TYPE
{
    VEHICLE_SHADOW_CAR,
    VEHICLE_SHADOW_BIKE,
    VEHICLE_SHADOW_HELI,
    VEHICLE_SHADOW_PLANE,
    VEHICLE_SHADOW_RCBARON,
    VEHICLE_SHADOW_HUGEPLANE,
    VEHICLE_SHADOW_DEFAULT = 0,
};

class CShadows
{
public:
    static UInt16 ShadowsStoredToBeRendered;
    static CStoredShadow asShadowsStored[MAX_STORED_SHADOWS];
    static CPolyBunch aPolyBunches[MAX_POLY_BUNCHES];
    static CStaticShadow aStaticShadows[MAX_STATIC_SHADOWS];
    static CPolyBunch *pEmptyBunchList;
    static CPermanentShadow aPermanentShadows[MAX_PERMANENT_SHADOWS];
    static void Init();
    static void Shutdown();
    static void AddPermanentShadow(UInt8 Type, RwTexture *pTexture, CVector *pCoors, float ForwardX, float ForwardY,
                                   float SideX, float SideY, Int16 Brightness, UInt8 Red, UInt8 Green, UInt8 Blue,
                                   float ShadowDepth, UInt32 Duration, float TextureScale);
    static bool StoreStaticShadow(u_native ID, UInt8 Type, RwTexture *pTexture, CVector *pCoors, float ForwardX,
                                  float ForwardY, float SideX, float SideY, Int16 Brightness, UInt8 Red, UInt8 Green,
                                  UInt8 Blue, float ShadowDepth, float TextureScale, float MaxDist, bool bFromTree,
                                  float Margin);
    static void StoreShadowToBeRendered(UInt8 Type, CVector *pCoors, float ForwardX, float ForwardY, float SideX,
                                        float SideY, Int16 Brightness, UInt8 Red, UInt8 Green, UInt8 Blue);
    static void StoreShadowToBeRendered(UInt8 Type, RwTexture *pTexture, CVector *pCoors, float ForwardX,
                                        float ForwardY, float SideX, float SideY, Int16 Brightness, UInt8 Red,
                                        UInt8 Green, UInt8 Blue, float ShadowDepth, bool OnWater, float TextureScale,
                                        CRealTimeShadow *pRealTimeShadow, bool bIsPlayer);
    static void StoreShadowForVehicle(CVehicle *pVehicle, VEH_SHD_TYPE VehicleShadowType);
    static void StoreCarLightShadow(CVehicle *pCar, Int32 ID, RwTexture *pTexture, CVector *pShadowPos, float ForwardX,
                                    float ForwardY, float SideX, float SideY, UInt8 Red, UInt8 Green, UInt8 Blue,
                                    float Radius);
    static void StoreShadowForPedObject(CEntity *pPed, float ShadowDisplacementX, float ShadowDisplacementY,
                                        float ShadowFrontX, float ShadowFrontY, float ShadowSideX, float ShadowSideY);
    static bool StoreRealTimeShadow(CPhysical *pPhysical, float ShadowDisplacementX, float ShadowDisplacementY,
                                    float ShadowFrontX, float ShadowFrontY, float ShadowSideX, float ShadowSideY);
    static void StoreShadowForTree(CEntity *pTree);
    static void StoreShadowForPole(CEntity *pPole, float OffsetX, float OffsetY, float ShiftUp, float Length,
                                   float Width, UInt32 Number);
    static void SetRenderModeForShadowType(UInt8 ShadowType);
    static void RenderStoredShadows(bool renderAdditive);
    static void RenderStaticShadows(bool renderAdditive);
    static void GeneratePolysForStaticShadow(Int16 ShadowNum);
    static void CastShadowSectorList(CPtrList &list, float XMin, float YMin, float XMax, float YMax,
                                     CVector *pShadowPos, float ForwardX, float ForwardY, float SideX, float SideY,
                                     Int16 Brightness, UInt8 Red, UInt8 Green, UInt8 Blue, float ShadowDepth,
                                     float TextureScale, CPolyBunch **ppBunch, UInt8 *lightingMult, Int32 ShadowType);
    static void CastPlayerShadowSectorList(CPtrList &list, float XMin, float YMin, float XMax, float YMax,
                                           CVector *pShadowPos, float ForwardX, float ForwardY, float SideX,
                                           float SideY, Int16 Brightness, UInt8 Red, UInt8 Green, UInt8 Blue,
                                           float ShadowDepth, float TextureScale, CPolyBunch **ppBunch,
                                           UInt8 *lightingMult, Int32 ShadowType);
    static void CastRealTimeShadowSectorList(CPtrList &list, float XMin, float YMin, float XMax, float YMax,
                                             CVector *pShadowPos, float ForwardX, float ForwardY, float SideX,
                                             float SideY, Int16 Brightness, UInt8 Red, UInt8 Green, UInt8 Blue,
                                             float ShadowDepth, float TextureScale, CPolyBunch **ppBunch,
                                             CRealTimeShadow *pRealTimeShadow, UInt8 *lightingMult);
    static void CastShadowEntityXY(CEntity *pEntity, float XMin, float YMin, float XMax, float YMax,
                                   CVector *pShadowPos, float ForwardX, float ForwardY, float SideX, float SideY,
                                   Int16 Brightness, UInt8 Red, UInt8 Green, UInt8 Blue, float ShadowDepth,
                                   float TextureScale, CPolyBunch **ppBunch, UInt8 *lightingMult, Int32 ShadowType);
    static void CastShadowEntityXYZ(CEntity *pEntity, CVector *pShadowPos, float ForwardX, float ForwardY, float SideX,
                                    float SideY, Int16 Brightness, UInt8 Red, UInt8 Green, UInt8 Blue,
                                    float ShadowDepth, float TextureScale, CPolyBunch **ppBunch,
                                    CRealTimeShadow *pRealTimeShadow, UInt8 *lightingMult);
    static void UpdateStaticShadows();
    static void UpdatePermanentShadows();
    static void RemoveOilInArea(float MinX, float MaxX, float MinY, float MaxY);
    static void PrintDebugPoly(CVector *pVect1, CVector *pVect2, CVector *pVect3);
    static void CalcPedShadowValues(CVector UnitVecToLight, float *pShadowFrontX, float *pShadowFrontY,
                                    float *pShadowSideX, float *pShadowSideY, float *pShadowDisplacementX,
                                    float *pShadowDisplacementY);
    static void RenderExtraPlayerShadows();
    static void RenderIndicatorShadow(u_native ID, UInt8 Type, RwTexture *pTexture, CVector *pCoors, float ForwardX,
                                      float ForwardY, float SideX, float SideY, Int16 Brightness);
    static void TidyUpShadows();
    static void GunShotSetsOilOnFire(const CVector *pShotStart, const CVector *pShotEnd);
    static void AffectColourWithLighting(uint8 shadowType, uint8 lightingMult, uint8 origR, uint8 origG, uint8 origB,
                                         uint8 *r, uint8 *g, uint8 *b);
};

class RenderBuffer
{
    static int32 IndicesToBeStored;
    static int32 VerticesToBeStored;

public:
    static void ClearRenderBuffer();
    static void StartStoring(int32 IndicesWeNeed, int32 VerticesWeNeed, RwImVertexIndex **ppIndex,
                             RwIm3DVertex **ppVertex);
    static void StopStoring();
    static void RenderStuffInBuffer();
};

bool UseAdvancedShadows(Int32 Type);

extern RwTexture *gpShadowCarTex;
extern RwTexture *gpShadowPedTex;
extern RwTexture *gpShadowHeliTex;
extern RwTexture *gpShadowBikeTex;
extern RwTexture *gpShadowBaronTex;
extern RwTexture *gpShadowExplosionTex;
extern RwTexture *gpShadowHeadLightsTex;
extern RwTexture *gpShadowHeadLightsTex2;
extern RwTexture *gpBloodPoolTex;
extern RwTexture *gpHandManTex;
extern RwTexture *gpCrackedGlassTex;
extern RwTexture *gpPostShadowTex;
extern float MAX_DISTANCE_PED_SHADOWS;
extern float MAX_DISTANCE_PED_SHADOWS_SQR;
