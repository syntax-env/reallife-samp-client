#pragma once

#include "color.h"
#include "../Core/dma.h"
#include "../Maths/Vector.h"
#include "../Maths/matrix.h"
#include "../../OSWrapper/arch64define.h"
#include "../../RWMBR/SDK/src/baraster.h"
#include "../../RWMBR/SDK/world/baclump.h"
#include "../../RWMBR/SDK/world/bamateri.h"

class CEntity;

// the effect pools' sizes (the arrays below and the loops over them)
// names ours, not the original's (unconfirmed)
#define MAX_NUM_BULLETTRACES 16
#define MAX_NUM_MOTIONBLUR_STREAKS 4
#define MAX_NUM_3DMARKERS 32
#define MAX_NUM_USER_3DMARKERS 5
#define MAX_NUM_DIRECTION_ARROWS 5
#define MAX_NUM_CHECKPOINTS 32
#define MAX_NUM_LIGHTFX 32

struct CBulletTrace
{
    CVector Start;
    CVector End;
    bool bIsUsed;
    UInt32 TimeCreated;
    UInt32 LifeTime;
    float Size;
    UInt8 Opaqueness;
    void Update();
};

class CBulletTraces
{
public:
    static CBulletTrace aTraces[MAX_NUM_BULLETTRACES];
    static void Init();
    static void AddTrace(CVector *pStart, CVector *pEnd, Int32 WeaponType, CEntity *pFiredByEntity);
    static void AddTrace(CVector *pStart, CVector *pEnd, float SizeArg, UInt32 LifeTimeArg, UInt8 OpaquenessArg);
    static void Render();
    static void Update();
};

class CRegisteredMotionBlurStreak
{
public:
    u_native ID;
    UInt8 R;
    UInt8 G;
    UInt8 B;
    UInt8 A;
    CVector FirstPoints[3];
    CVector SecondPoints[3];
    bool bThisOneUsed[3];
    void Update();
    void Render();
};

class CMotionBlurStreaks
{
public:
    static CRegisteredMotionBlurStreak aStreaks[MAX_NUM_MOTIONBLUR_STREAKS];
    static void RegisterStreak(u_native ID, UInt8 R, UInt8 G, UInt8 B, UInt8 A, CVector FirstPoint,
                               CVector SecondPoint);
    static void Init();
    static void Render();
    static void Update();
};

class CBrightLight
{
public:
    CVector Coors;
    CVector Up;
    CVector Side;
    CVector Front;
    float DistToCam;
    UInt8 Type;
    UInt8 Red;
    UInt8 Green;
    UInt8 Blue;
    void Render();
    // Type's values: the DWARF's anonymous enum (specialfx.h:104)
    enum
    {
        NONE,
        TRAFFICLIGHT_GREEN,
        TRAFFICLIGHT_ORANGE,
        TRAFFICLIGHT_RED,
        CAR_WHITE_LONG,
        CAR_WHITE_SMALL,
        CAR_WHITE_BIG,
        CAR_WHITE_TALL,
        CAR_RED_LONG,
        CAR_RED_SMALL,
        CAR_RED_BIG,
        CAR_RED_TALL,
        SIREN,
        TRAFFICLIGHT_GREEN_SMALL,
        TRAFFICLIGHT_ORANGE_SMALL,
        TRAFFICLIGHT_RED_SMALL,
        LAST_BRIGHTLIGHT_TYPE,
    };
};

class CBrightLights
{
public:
    // the DWARF's anonymous enum (specialfx.h:120)
    enum
    {
        MAX_NUM_BRIGHTLIGHTS = 32,
    };
    static CBrightLight aBrightLights[MAX_NUM_BRIGHTLIGHTS];
    static Int32 NumBrightLights;
    static void Init();
    static void Render();
    static void RenderOutGeometryBuffer();
    static void RegisterOne(CVector Coors, CVector Up, CVector Side, CVector Front, UInt8 Type, UInt8 Red, UInt8 Green,
                            UInt8 Blue);
};

class CShinyText
{
public:
    CVector Coors1;
    CVector Coors2;
    CVector Coors3;
    CVector Coors4;
    float Tex1U;
    float Tex1V;
    float Tex2U;
    float Tex2V;
    float Tex3U;
    float Tex3V;
    float Tex4U;
    float Tex4V;
    float DistToCam;
    UInt8 Type;
    UInt8 Red;
    UInt8 Green;
    UInt8 Blue;
    void Render();
    // Type's values: the DWARF's anonymous enum (specialfx.h:141; only trafficlights.cpp names them)
    enum
    {
        NONE,
        HANDMAN,
        WINDOW,
    };
};

class CShinyTexts
{
public:
    // the DWARF's anonymous enum (specialfx.h:156)
    enum
    {
        MAX_NUM_SHINYTEXTS = 32,
    };
    static CShinyText aShinyTexts[MAX_NUM_SHINYTEXTS];
    static Int32 NumShinyTexts;
    static void Init();
    static void Render();
    static void RenderOutGeometryBuffer();
    static void RegisterOne(CVector Coors1, CVector Coors2, CVector Coors3, CVector Coors4, float Tex1U, float Tex1V,
                            float Tex2U, float Tex2V, float Tex3U, float Tex3V, float Tex4U, float Tex4V, UInt8 Type,
                            UInt8 Red, UInt8 Green, UInt8 Blue, float Range);
};

// Every unit that includes this header gets its own copies, built by its static initializer
static const CRGBA COLMISSIONMARKER(255, 0, 0, 255);
static const CRGBA COLMISSIONARROW(255, 255, 0, 255);
static const CRGBA COLMISSIONTUBE(255, 0, 0, 100);
static const CRGBA COLMISSIONTORUS(255, 0, 0, 255);

// C3dMarker::m_nType's values (and C3dMarkers::m_pRpClumpArray's slots): the DWARF's anonymous enum (specialfx.h:183).
// A free marker has type 257
enum
{
    MARKER3D_ARROW,
    MARKER3D_CYLINDER2,
    MARKER3D_TUBE,
    MARKER3D_ARROW2,
    MARKER3D_TORUS,
    MARKER3D_CONE,
    MARKER3D_CONE_NO_COLLISION,
    MARKER3D_NUM,
};

class C3dMarker
{
public:
    CMatrix m_mat;
    RwObject *m_pRwObject;
    RpMaterial *m_pMaterial;
    uint16 m_nType;
    bool m_bIsUsed;
    bool m_bIsActive;
    u_native m_nIdentifier;
    RwRGBA rwColour;
    uint16 m_nPulsePeriod;
    int16 m_nRotateRate;
    uint32 m_nStartTime;
    float m_fPulseFraction;
    float m_fStdSize;
    float m_fSize;
    float m_fBrightness;
    float m_fCameraRange;
    CVector m_normal;
    Int16 m_LastMapReadX;
    Int16 m_LastMapReadY;
    float m_LastMapReadResultZ;
    float m_roofHeight;
    CVector m_lastPosition;
    uint32 m_OnScreenTestTime;
    // inline (specialfx.h line 208 in the DWARF): the static initializer and the array destructor only run
    // CMatrix's
    C3dMarker() {}
    ~C3dMarker() {}
    bool8 AddMarker(u_native nIdentifier, uint16 nType, float fSize, uint8 setr, uint8 setg, uint8 setb, uint8 seta,
                    uint16 nPeriod, float fPulseFrac, int16 nRotRate);
    void DeleteMarkerObject();
    void Render();
    void UpdateZCoordinate(CVector vecTempPlayerPos, float fSize);
    void SetZCoordinateIfNotUpToDate(float NewZ);
    bool IsZCoordinateUpToDate();
};

class C3dMarkers
{
    static bool8 IgnoreRenderLimit;

public:
    struct user3dMarkers
    {
        bool bActive;
        CVector pos;
        Int32 r;
        Int32 g;
        Int32 b;
    };
    static C3dMarkers::user3dMarkers ms_user3dMarkers[MAX_NUM_USER_3DMARKERS];
    static RwRGBA m_user3dMarkerColor;
    static Int32 User3dMarkerFindFirstFreeSlot();
    static Int32 User3dMarkerSet(float x, float y, float z, Int32 colID);
    static void User3dMarkerDelete(Int32 n);
    static void User3dMarkerDeleteAll();
    static void User3dMarkersDraw();
    static RpAtomic *User3dMarkerAtomicCB(RpAtomic *pAtomic, void *pData);
    static bool LoadUser3dMarkers();
    static bool SaveUser3dMarkers();
    struct directionArrows
    {
        bool bActive;
        CVector pos;
        float fSize;
        CVector normal;
        Int32 r;
        Int32 g;
        Int32 b;
        Int32 a;
    };
    static C3dMarkers::directionArrows ms_directionArrows[MAX_NUM_DIRECTION_ARROWS];
    static void DirectionArrowsInit();
    static Int32 DirectionArrowFindFirstFreeSlot();
    static void DirectionArrowSet(CVector pos, float fSize, Int32 r, Int32 g, Int32 b, Int32 a, float normalX,
                                  float normalY, float normalZ);
    static void DirectionArrowsDraw();
    static RpClump *m_pRpClumpArray[MARKER3D_NUM];
    static C3dMarker m_aMarkerArray[MAX_NUM_3DMARKERS];
    static int32 NumActiveMarkers;
    static CRGBA m_colDiamond;
    static CRGBA m_colDiamondMat;
    static float m_angleDiamond;
    static void Init();
    static void Shutdown();
    static void Update();
    static void Render();
    static void ForceRender(bool8 value);
    static RpClump *LoadMarker(const char *name);
    static void PlaceMarkerCone(u_native nIdentifier, CVector &vecPosition, float fSize, uint8 r, uint8 g, uint8 b,
                                uint8 a, uint16 nPeriod, float fPulseFrac, int16 nRotRate, bool8 useCollision);
    static C3dMarker *PlaceMarker(u_native nIdentifier, uint16 nType, CVector &vecPosition, float fSize, uint8 r,
                                  uint8 g, uint8 b, uint8 a, uint16 nPeriod, float fPulseFrac, int16 nRotRate,
                                  float normalX, float normalY, float normalZ, bool zCheck);
    static C3dMarker *PlaceMarkerSet(u_native nIdentifier, uint16 nType, CVector &vecPosition, float fSize, uint8 r,
                                     uint8 g, uint8 b, uint8 a, uint16 nPeriod, float fPulseFrac, int16 nRotRate);
};

// CCheckpoint::m_nType's values: the DWARF's anonymous enum (specialfx.h:348). A free checkpoint has type 257
enum
{
    CHECKPOINT_TUBE,
    CHECKPOINT_ENDTUBE,
    CHECKPOINT_EMPTYTUBE,
    CHECKPOINT_TORUS,
    CHECKPOINT_TORUS_NOFADE,
    CHECKPOINT_TORUSROT,
    CHECKPOINT_TORUSTHROUGH,
    CHECKPOINT_TORUS_UPDOWN,
    CHECKPOINT_TORUS_DOWN,
    CHECKPOINT_NUM,
};

class CCheckpoint
{
public:
    uint16 m_nType;
    bool m_bIsUsed;
    bool m_rotFlag;
    uint32 m_nIdentifier;
    RwRGBA rwColour;
    uint16 m_nPulsePeriod;
    int16 m_nRotateRate;
    CVector m_pos;
    CVector m_pointDir;
    float m_fPulseFraction;
    float m_fSize;
    float m_fCameraRange;
    float m_multiSize;
    void Render();
};

class CCheckpoints
{
public:
    static CCheckpoint m_aCheckPtArray[MAX_NUM_CHECKPOINTS];
    static int32 NumActiveCPts;
    static void Init();
    static void Shutdown();
    static void Update();
    static void UpdatePos(uint32 nIdentifier, CVector &newPos);
    static void SetHeading(uint32 nIdentifier, float fHeading);
    static void Render();
    static CCheckpoint *PlaceMarker(uint32 nIdentifier, uint16 nType, CVector &vecPosition, CVector &pointDir,
                                    float fSize, uint8 r, uint8 g, uint8 b, uint8 a, uint16 nPeriod, float fPulseFrac,
                                    int16 nRotRate);
    static void DeleteCP(uint32 nIdentifier, uint16 nType);
};

class CLightFx
{
public:
    CVector Coors;
    CVector Up;
    CVector Side;
    CVector Front;
    float DistToCam;
    UInt8 Red;
    UInt8 Green;
    UInt8 Blue;
    UInt8 Alpha;
    float intensityMin;
    float intensityMax;
    float sizeXMin;
    float sizeXMax;
    float sizeYMin;
    float sizeYMax;
    void DrawQuad(float, float, float, float, float, float, float, float, float, float, float, float, float, UInt8,
                  UInt8, UInt8, UInt8, UInt8, UInt8, UInt8, UInt8, UInt8, UInt8, UInt8, UInt8, UInt8, UInt8, UInt8,
                  UInt8);
    void Render();
};

class CLightFxs
{
public:
    static CLightFx m_aLightFxArray[MAX_NUM_LIGHTFX];
    static int32 NumActiveLightFxs;
    static RwRaster *backBufferRas;
    static void Init();
    static void Render();
    static void Update();
    static void Shutdown();
    static void RegisterOne(CVector, CVector, CVector, CVector, UInt8, UInt8, UInt8, UInt8, float, float, float, float,
                            float, float);
};

class CSpecialFX
{
public:
    static bool bVideoCam;
    static bool bLiftCam;
    static UInt32 SnapShotFrames;
    static bool bSnapShotActive;
    static void Init();
    static void Shutdown();
    static void Update();
    static void Render();
    static void Render2DFXs();
    static void TriggerCameraFlash()
    {
        bSnapShotActive = true;
        SnapShotFrames = 0;
    }
    static void AddWeaponStreak(int32 nWeaponType);
};

class CMirrors
{
public:
    // TypeOfMirror's values: the DWARF's anonymous enum (specialfx.h:522)
    enum
    {
        MIRTYPE_NONE,
        MIRTYPE_WALL,  // a mirror zone whose normal is mostly horizontal
        MIRTYPE_FLOOR,  // a mirror zone whose normal is mostly vertical
        MIRTYPE_SPHEREMAP,  // RenderReflections drawing the cars' reflection map
    };

    static RwRaster *pBuffer;
    static RwRaster *pZBuffer;
    static RwRaster *reflBuffer[2];
    static float MirrorV;
    static CVector MirrorNormal;
    static Int32 TypeOfMirror;
    static UInt32 MirrorFlags;
    static bool bRenderingReflection;
    static bool d3dRestored;
    static void Init();
    static void ShutDown();
    static void BeforeConstructRenderList();
    static void BeforeMainRender();
    static void RenderReflections();
    static void CreateBuffer();
    static void RenderMirrorBuffer(bool withZ);
    static void BuildCameraMatrixForScreens(CMatrix *pCamMatrix);
    static void BuildCamMatrix(CMatrix *pCamMatrix, CVector Source, CVector Dest);
    static void RenderReflBuffer(bool hidden);
};

struct CScreenDefinition
{
    float x1;
    float y1;
    float z1;
    float x2;
    float y2;
    float z2;
    float x3;
    float y3;
    float z3;
    float x4;
    float y4;
    float z4;
};
