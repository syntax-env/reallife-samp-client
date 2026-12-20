// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../Core/dma.h"
#include "../Maths/Rect.h"
#include "../Maths/Vector2D.h"
#include "../Maths/Vector.h"

class CEntryExit;
class CRGBA;
class CSprite2d;

// the radar's blip sprites (RadarBlipSprites's indices)
enum
{
    RADAR_SPRITE_NONE,
    RADAR_SPRITE_BORDER,
    RADAR_SPRITE_CENTRE,
    RADAR_SPRITE_MAP_HERE,
    RADAR_SPRITE_NORTH,
    RADAR_SPRITE_AIRYARD,
    RADAR_SPRITE_GUN,
    RADAR_SPRITE_BARBERS,
    RADAR_SPRITE_BIG_SMOKE,
    RADAR_SPRITE_BOATYARD,
    RADAR_SPRITE_BURGERSHOT,
    RADAR_SPRITE_BULLDOZER,
    RADAR_SPRITE_CAT_PINK,
    RADAR_SPRITE_CESAR,
    RADAR_SPRITE_CHICKEN,
    RADAR_SPRITE_CJ,
    RADAR_SPRITE_CRASH1,
    RADAR_SPRITE_DINER,
    RADAR_SPRITE_EMMETGUN,
    RADAR_SPRITE_ENEMYATTACK,
    RADAR_SPRITE_FIRE,
    RADAR_SPRITE_GIRLFRIEND,
    RADAR_SPRITE_HOSPITAL,
    RADAR_SPRITE_LOCO,
    RADAR_SPRITE_MADDOG,
    RADAR_SPRITE_MAFIA,
    RADAR_SPRITE_MCSTRAP,
    RADAR_SPRITE_MOD_GARAGE,
    RADAR_SPRITE_OGLOC,
    RADAR_SPRITE_PIZZA,
    RADAR_SPRITE_POLICE,
    RADAR_SPRITE_PROPERTY_GREEN,
    RADAR_SPRITE_PROPERTY_RED,
    RADAR_SPRITE_RACE,
    RADAR_SPRITE_RYDER,
    RADAR_SPRITE_SAVEHOUSE,
    RADAR_SPRITE_SCHOOL,
    RADAR_SPRITE_MYSTERY,
    RADAR_SPRITE_SWEET,
    RADAR_SPRITE_TATTOO,
    RADAR_SPRITE_TRUTH,
    RADAR_SPRITE_WAYPOINT,
    RADAR_SPRITE_TORENO_RANCH,
    RADAR_SPRITE_TRIADS,
    RADAR_SPRITE_TRIADS_CASINO,
    RADAR_SPRITE_TSHIRT,
    RADAR_SPRITE_WOOZIE,
    RADAR_SPRITE_ZERO,
    RADAR_SPRITE_DATE_DISCO,
    RADAR_SPRITE_DATE_DRINK,
    RADAR_SPRITE_DATE_FOOD,
    RADAR_SPRITE_TRUCK,
    RADAR_SPRITE_CASH,
    RADAR_SPRITE_FLAG,
    RADAR_SPRITE_GYM,
    RADAR_SPRITE_IMPOUND,
    RADAR_SPRITE_RUNWAY_LIGHT,
    RADAR_SPRITE_RUNWAY,
    RADAR_SPRITE_GANG_B,
    RADAR_SPRITE_GANG_P,
    RADAR_SPRITE_GANG_Y,
    RADAR_SPRITE_GANG_N,
    RADAR_SPRITE_GANG_G,
    RADAR_SPRITE_SPRAY,
    MAX_RADAR_SPRITE_BLIPS,
};

#define MAX_RADAR_TRACES 250  // CRadar::ms_RadarTrace's size; name ours, not the original's (unconfirmed)

// the radar map's tiles per side (gRadarTextures holds RADAR_NUM_TILES * RADAR_NUM_TILES); name ours, not the
// original's (unconfirmed)
#define RADAR_NUM_TILES 12
// a radar tile's size in world units, and the map's half width: the tiles cover -3000 to 3000 on both axes
// names ours, not the original's (unconfirmed)
#define RADAR_TILE_SIZE 500
#define RADAR_MAP_HALF_SIZE 3000

// sRadarTrace::nColour's indices (CRadar::GetRadarTraceColour; 5 and 6 repeat red and blue): names ours, not the
// original's (unconfirmed). Any other value is an RGBA colour
#define BLIP_COLOUR_RED 0
#define BLIP_COLOUR_GREEN 1
#define BLIP_COLOUR_BLUE 2
#define BLIP_COLOUR_WHITE 3
#define BLIP_COLOUR_YELLOW 4
#define BLIP_COLOUR_THREAT 7  // red, or blue for a friendly blip
#define BLIP_COLOUR_DESTINATION 8

// ShowRadarTraceWithHeight's blip shapes: where the blip is against the player
enum
{
    BLIP_HEIGHER_THAN_PLAYER,
    BLIP_LOWER_THAN_PLAYER,
    BLIP_LEVEL_TO_PLAYER,
};

// the airstrips planes get a runway blip for (airstrip_table)
enum
{
    RADAR_AIRSTRIP_LA,
    RADAR_AIRSTRIP_SF,
    RADAR_AIRSTRIP_VEGAS,
    RADAR_AIRSTRIP_DESERT,
    RADAR_AIRSTRIP_MAX,
};

enum eBlipType
{
    BLIPTYPE_UNUSED,
    BLIPTYPE_CAR,
    BLIPTYPE_CHAR,
    BLIPTYPE_OBJECT,
    BLIPTYPE_COORDS,
    BLIPTYPE_CONTACT,
    BLIPTYPE_SEARCHLIGHT,
    BLIPTYPE_PICKUP,
    BLIPTYPE_AIRSTRIP,
};

enum eBlipDisplay
{
    BLIPDISPLAY_NEITHER,
    BLIPDISPLAY_MARKERONLY,
    BLIPDISPLAY_BLIPONLY,
    BLIPDISPLAY_BOTH,
};

enum eCoordBlipAppearance
{
    COORD_BLIP_APPEARANCE_NORMAL,
    COORD_BLIP_APPEARANCE_FRIEND,
    COORD_BLIP_APPEARANCE_ENEMY,
};

typedef struct
{
    float pos_x;
    float pos_y;
    float dir;
    float length;
} sAirStripStruct;

typedef struct
{
    UInt32 nColour;
    int32 PoolIndex;
    CVector position;
    UInt16 ReferenceIndex;
    float fBlipMarkerScale;
    int16 nBlipScale;
    CEntryExit *pEntryExit;
    Int8 nBlipSprite;
    UInt8 bBright : 1;
    UInt8 bTrackingBlip : 1;
    UInt8 bShortRange : 1;
    UInt8 bFriendly : 1;
    UInt8 bBlipRemain : 1;
    UInt8 bBlipFade : 1;
    UInt8 nCoordBlipAppearance : 2;
    UInt8 nBlipDisplayFlag : 2;
    UInt8 BlipType : 4;
} sRadarTrace;

class CRadar
{
public:
    static CVector2D vec2DRadarOrigin;
    static Int16 MapLegendList[250];
    static UInt16 MapLegendCounter;
    static CRGBA ArrowBlipColour[6];
    static sRadarTrace ms_RadarTrace[MAX_RADAR_TRACES];
    static float m_radarRange;
    static CRect m_radarRect;

private:
    static int32 airstrip_blip;
    static uint8 airstrip_location;

public:
    static CSprite2d RadarBlipSprites[MAX_RADAR_SPRITE_BLIPS];

private:
    static void ClearActualBlip(int32 ActualIndex);

public:
    static void Initialise();
    static void LoadTextures();
    static void RequestMapSection(int32 x, int32 y);
    static void RemoveMapSection(int32 x, int32 y);
    static void Shutdown();
    static int32 GetNewUniqueBlipIndex(int32 ArrayIndex);
    static int32 GetActualBlipArrayIndex(int32 Index);
    static void DrawMap();
    static void InitFrontEndMap();
    static void DrawCoordBlip(int32 BlipIndex, bool8 bDrawSpriteBlip, int nWidgetAlpha, float circleSize);
    static void DrawEntityBlip(int32 BlipIndex, bool8 bDrawSpriteBlip, int nWidgetAlpha, float circleSize);
    static void DrawLegend(Int32 x_position, Int32 y_position, Int32 legend_list_num);
    static void SetMapCentreToPlayerCoords();
    static void DrawBlips(float circleSize);
    static void Draw3dMarkers();
    static bool8 HasThisBlipBeenRevealed(int32 nIndex);
    static bool8 DisplayThisBlip(int32 nIndex, int8 force);
    static float LimitRadarPoint(CVector2D &radarPt);
    static void LimitToMap(float *pXPos, float *pYPos);
    static UInt8 CalculateBlipAlpha(float AlphaMultiplier);
    static void CalculateCachedSinCos();
    static void TransformScreenSpaceToRadarPoint(CVector2D &screenPt, CVector2D &radarPt);
    static void TransformRadarPointToScreenSpace(CVector2D &screenPt, const CVector2D &radarPt);
    static void TransformRealWorldPointToRadarSpace(CVector2D &radarPt, const CVector2D &worldPt);
    static void TransformRadarPointToRealWorldSpace(CVector2D &worldPt, const CVector2D &radar);
    static void TransformRealWorldToTexCoordSpace(CVector2D &texCoord, const CVector2D &worldPt, int32 tileX,
                                                  int32 tileY);
    static UInt32 GetRadarTraceColour(UInt32 nColourIndex, bool8 bBrightness, bool8 bFriend);
    static void ShowRadarTrace(float fXPos, float fYPos, UInt32 Size, UInt8 R, UInt8 G, UInt8 B, UInt8 A);
    static void ShowRadarTraceWithHeight(float fXPos, float fYPos, UInt32 Size, UInt8 R, UInt8 G, UInt8 B, UInt8 A,
                                         uint8 h);
    static void ShowRadarMarker(CVector vecTargetPos, UInt32 nColour, float fScale);
    static int32 SetCoordBlip(eBlipType BlpType, CVector vecPosition, UInt32 nColour, eBlipDisplay DispFlag,
                              Char *pScriptName);
    static int32 SetShortRangeCoordBlip(eBlipType BlpType, CVector vecPosition, UInt32 nColour, eBlipDisplay DispFlag,
                                        Char *pScriptName);
    static int32 SetEntityBlip(eBlipType BlpType, Int32 IndexInPool, UInt32 nColour, eBlipDisplay DispFlag,
                               Char *pScriptName);
    static void ClearBlipForEntity(eBlipType BlpType, Int32 IndexInPool);
    static void ClearBlip(int32 nIndex);
    static void ChangeBlipColour(int32 nIndex, UInt32 nNewColour);
    static void ChangeBlipBrightness(int32 nIndex, int32 OnOrOff);
    static void ChangeBlipScale(int32 nIndex, int32 NewScale);
    static void ChangeBlipDisplay(int32 nIndex, eBlipDisplay DispFlag);
    static void AddBlipToLegendList(bool8 ArrowBlip, int32 BlipIndex);
    static void SetRadarMarkerState(int32 ActualIndex, Bool8 NewState);
    static void SetupAirstripBlips();
    static void SetBlipSprite(int32 nIndex, int32 BlipSprite);
    static void SetBlipFade(int32 nIndex, Bool8 bFade);
    static void SetBlipAlwaysDisplayInZoom(int32 nIndex, Bool8 bAlwaysDisplay);
    static void SetCoordBlipAppearance(int32 nIndex, UInt8 Appearance);
    static void SetBlipFriendly(int32 nIndex, Bool8 bBlipIsFriendly);
    static void SetBlipEntryExit(int32 nIndex, CEntryExit *pEntryExit);
    static void DrawRotatingRadarSprite(CSprite2d *pSprite, float fXPos, float fYPos, float angle, float fScalingFactor,
                                        CRGBA colour);
    static void DrawRadarSprite(UInt16 SpriteID, float fXPos, float fYPos, UInt8 Alpha);
    static void DrawYouAreHereSprite(float fXPos, float fYPos);
    static void SetupRadarRect(int32 x, int32 y);
    static void StreamRadarSections(int32 x, int32 y);
    static void StreamRadarSections(const CVector &posn);
    static void RemoveRadarSections();
    static int32 ClipRadarPoly(CVector2D *pClipVerts, const CVector2D *pVerts);
    static void DrawRadarSection(int32 x, int32 y, int nWidgetAlpha);
    static void DrawRadarSectionMap(int32 x, int32 y, CRect Pos, float opacity);
    static void DrawAreaOnRadar(const CRect &rect, const CRGBA &rgba, bool bFullMap);
    static void DrawRadarGangOverlay(bool bFullMap);
    static void DrawRadarMask();
    static void DrawRadarMap();
    static bool Save();
    static bool Load();
    static Int32 GetBlipDifferenceToPlayer(const CVector);
};
