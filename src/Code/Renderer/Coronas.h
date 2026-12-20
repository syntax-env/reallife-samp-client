// Partial: from the DWARF; declarations are added as decompiled units need them.
#pragma once

#include "../Core/dma.h"
#include "../Maths/Vector.h"
#include "../../OSWrapper/arch64define.h"
#include "../../RWMBR/SDK/src/batextur.h"

class CEntity;
class CRegisteredCorona;
class CVector;

struct CFlareDefinition
{
    float Position;
    float Size;
    Int16 RedMult;
    Int16 GreenMult;
    Int16 BlueMult;
    Int16 IntensityMult;
    Int16 Sprite;
};

class CRegisteredCorona
{
public:
    CVector Coordinates;
    u_native Identifier;
    RwTexture *pTex;
    float Size;
    float NormalAngle;
    float Range;
    float PullTowardsCam;
    float HeightAboveGround;
    float FadeSpeed;
    UInt8 Red;
    UInt8 Green;
    UInt8 Blue;
    UInt8 Intensity;
    UInt8 FadedIntensity;
    UInt8 RegisteredThisFrame;
    UInt8 FlareType;
    UInt8 ReflectionType;
    UInt8 LOSCheck : 1;
    UInt8 OffScreen : 1;
    UInt8 JustCreated;
    UInt8 NeonFade : 1;
    UInt8 OnlyFromBelow : 1;
    UInt8 bHasValidHeightAboveGround : 1;
    UInt8 WhiteCore : 1;
    UInt8 bIsAttachedToEntity : 1;
    CEntity *pEntityAttachedTo;
    void Update();
};

// Names ours, not the original's (unconfirmed): CCoronas::MAX_NUM_CORONAS's value, for the array below
#define NUM_CORONAS 64

class CCoronas
{
public:
    // the corona count, as the DWARF names it (an anonymous enum at the original's Coronas.h:90)
    enum
    {
        MAX_NUM_CORONAS = 64,
    };
    // the coronas' IDs are usually their owner's address; these small ones are the sun's and moon's: the DWARF's
    // (an anonymous enum at the original's Coronas.h:97)
    enum
    {
        SPECIALCORONA_NONE,
        SPECIALCORONA_SUNCORE,
        SPECIALCORONA_SUNCORONA,
        SPECIALCORONA_SUNMOON,
    };
    // The DWARF's (anonymous, in the original's Coronas.h at lines 92, 94, 95, 102 and 104)
    enum
    {
        CORONATYPE_SHINYSTAR,
        CORONATYPE_HEADLIGHT,
        CORONATYPE_MOON,
        CORONATYPE_REFLECTION,
        CORONATYPE_HEADLIGHTLINE,
        CORONATYPE_HEX,
        CORONATYPE_CIRCLE,
        CORONATYPE_RING,
        CORONATYPE_STREAK,
        CORONATYPE_TORUS,
        CORONATYPE_NONE,
    };
    enum
    {
        FLARETYPE_NONE,
        FLARETYPE_SUN,
        FLARETYPE_HEADLIGHTS,
    };
    enum
    {
        LOSCHECK_OFF,
        LOSCHECK_ON,
    };
    enum
    {
        CORREFL_NONE,
        CORREFL_SIMPLE,
    };
    enum
    {
        TRAIL_OFF,
        TRAIL_ON,
    };

    static float LightsMult;
    static float ScreenMult;
    static float SunScreenX;
    static float SunScreenY;
    static bool SunBlockedByClouds;
    static Int32 bChangeBrightnessImmediately;
    static UInt32 MoonSize;
    static Int32 NumCoronas;
    static CRegisteredCorona aCoronas[NUM_CORONAS];
    static void Update();
    static void Render();
    static void RenderReflections();
    static void RenderOutGeometryBufferForReflections();
    static void RenderSunReflection();
    static void Init();
    static void Shutdown();
    static void RegisterCorona(u_native ID, CEntity *pAttachedToEntity, UInt8 R, UInt8 G, UInt8 B, UInt8 Intensity,
                               const CVector &Coors, float Size, float Range, UInt8 CoronaType, UInt8 FlareType,
                               UInt8 ReflType, UInt8 LOSCheck, UInt8 UsesTrails, float fNormalAngle, bool bNeonFade,
                               float ArgPullTowardsCam, bool bFullBrightAtStart, float FadeSpeed, bool bOnlyFromBelow,
                               bool bWhiteCore);
    static void RegisterCorona(u_native ID, CEntity *pAttachedToEntity, UInt8 R, UInt8 G, UInt8 B, UInt8 Intensity,
                               const CVector &Coors, float Size, float Range, RwTexture *pCoronaTex, UInt8 FlareType,
                               UInt8 ReflType, UInt8 LOSCheck, UInt8 UsesTrails, float fNormalAngle, bool bNeonFade,
                               float ArgPullTowardsCam, bool bFullBrightAtStart, float FadeSpeed, bool bOnlyFromBelow,
                               bool bWhiteCore);
    static void UpdateCoronaCoors(UInt32 ID, const CVector &Coors, float Range, float fNormalAngle);
    static void DoSunAndMoon();
    static Int32 NumFreeCoronas();
};

// defined in Coronas.cpp
// the corona textures (one per CCoronas::CORONATYPE_*, CORONATYPE_NONE excluded)
// name ours, not the original's (unconfirmed)
#define NUM_CORONA_TEXTURES 10
extern "C" RwTexture *gpCoronaTexture[NUM_CORONA_TEXTURES];
