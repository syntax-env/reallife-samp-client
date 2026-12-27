// The radar doesn't treat the Vortex hovercraft as a plane. The blip colour indices are our BLIP_COLOUR_* defines
// (Radar.h), the DWARF has no enum for them.

// DrawCoordBlip passes false as GetRadarTraceColour's bFriend for normal coord blips (the original's case 7 gives 0
// there, so it can't read bFriendly). Three shapes rest on indirect evidence: the empty cases in Draw3dMarkers, the
// toggle in DrawYouAreHereSprite and the SetRadarMarkerState call in ClearActualBlip (see their comments).
// DrawEntityBlip's `if(pEntity || pSearchLight || pPickup || bAirStrip)`: the order of the last two terms is
// unconfirmed (both match).
#include "Radar.h"
#ifdef SAMP_BUILD
#include "samp_engine_hooks.h"
#endif
#include "hud.h"
#include "Frontend.h"
#include "MobileMenu.h"
#include "HID.h"
#include "TouchInterface.h"
#include "Widget.h"
#include "hud_colour.h"
#include "../Core/Camera.h"
#include "../Core/Game.h"
#include "../Core/player.h"
#include "../Core/zones.h"
#include "../Peds/PlayerPed.h"
#include "../skeleton/skeleton.h"
#include "../Control/script.h"
#include "../RwStuff/handy.h"
#include "../Core/Timer.h"
#include "../Core/World.h"
#include "../Control/gamelogic.h"
#include "../Control/gangwars.h"
#include "../Control/entryexits.h"
#include "../Control/pickups.h"
#include "../Core/Pools.h"
#include "../Objects/Object.h"
#include "../Objects/CutsceneObject.h"
#include "../Peds/copped.h"
#include "../Vehicles/Heli.h"
#include "../Vehicles/Planes.h"
#include "../ModelInfo/ModelInfo.h"
#include "../Vehicles/Vehicle.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Maths/Maths.h"
#include "../Renderer/Streaming.h"
#include "../Renderer/specialfx.h"
#include "../Renderer/sprite2d.h"
#include "../RwStuff/TxdStore.h"
#include "../../RWMBR/SDK/src/batextur.h"
#include "../../RWMBR/SDK/src/texdb/batexdb.h"
#include <stdio.h>
#include "../Core/ModelIds.h"

RwTexture *gRadarTextures[RADAR_NUM_TILES * RADAR_NUM_TILES];
CSprite2d circleTex;

Int16 CRadar::MapLegendList[250];
UInt16 CRadar::MapLegendCounter;
CRGBA CRadar::ArrowBlipColour[6];
sRadarTrace CRadar::ms_RadarTrace[MAX_RADAR_TRACES];
CVector2D CRadar::vec2DRadarOrigin;
float CRadar::m_radarRange;
CRect CRadar::m_radarRect;
int32 CRadar::airstrip_blip;
uint8 CRadar::airstrip_location;
CSprite2d CRadar::RadarBlipSprites[MAX_RADAR_SPRITE_BLIPS];

static float gTransformHeading;
static float gTransformSin;
static float gTransformCos;

sAirStripStruct airstrip_table[RADAR_AIRSTRIP_MAX] = {
    {1750.0f, -2494.0f, 180.0f, 1000.0f},
    {-1373.0f, 120.0f, 315.0f, 1500.0f},
    {1478.0f, 1461.0f, 90.0f, 1200.0f},
    {175.0f, 2502.0f, 180.0f, 1000.0f},
};

sFilename RadarBlipSpriteFilenames[MAX_RADAR_SPRITE_BLIPS] = {
    {"", ""},
    {"", ""},
    {"radar_centre", ""},
    {"arrow", ""},
    {"radar_north", ""},
    {"radar_airYard", ""},
    {"radar_ammugun", ""},
    {"radar_barbers", ""},
    {"radar_BIGSMOKE", ""},
    {"radar_boatyard", ""},
    {"radar_burgerShot", ""},
    {"radar_bulldozer", ""},
    {"radar_CATALINAPINK", ""},
    {"radar_CESARVIAPANDO", ""},
    {"radar_chicken", ""},
    {"radar_CJ", ""},
    {"radar_CRASH1", ""},
    {"radar_diner", ""},
    {"radar_emmetGun", ""},
    {"radar_enemyAttack", ""},
    {"radar_fire", ""},
    {"radar_girlfriend", ""},
    {"radar_hostpital", ""},
    {"radar_LocoSyndicate", ""},
    {"radar_MADDOG", ""},
    {"radar_mafiaCasino", ""},
    {"radar_MCSTRAP", ""},
    {"radar_modGarage", ""},
    {"radar_OGLOC", ""},
    {"radar_pizza", ""},
    {"radar_police", ""},
    {"radar_propertyG", ""},
    {"radar_propertyR", ""},
    {"radar_race", ""},
    {"radar_RYDER", ""},
    {"radar_saveGame", ""},
    {"radar_school", ""},
    {"radar_qmark", ""},
    {"radar_SWEET", ""},
    {"radar_tattoo", ""},
    {"radar_THETRUTH", ""},
    {"radar_waypoint", ""},
    {"radar_TorenoRanch", ""},
    {"radar_triads", ""},
    {"radar_triadsCasino", ""},
    {"radar_tshirt", ""},
    {"radar_WOOZIE", ""},
    {"radar_ZERO", ""},
    {"radar_dateDisco", ""},
    {"radar_dateDrink", ""},
    {"radar_dateFood", ""},
    {"radar_truck", ""},
    {"radar_cash", ""},
    {"radar_Flag", ""},
    {"radar_gym", ""},
    {"radar_impound", ""},
    {"radar_light", ""},
    {"radar_runway", ""},
    {"radar_gangB", ""},
    {"radar_gangP", ""},
    {"radar_gangY", ""},
    {"radar_gangN", ""},
    {"radar_gangG", ""},
    {"radar_spray", ""},
};

static RwImVertexIndex fanIndices[24] = {0, 1, 2, 0, 2, 3, 0, 3, 4, 0, 4, 5, 0, 5, 6, 0, 6, 7, 0, 7, 8, 0, 8, 9};

void CRadar::Initialise()
{
    int32 i;

    airstrip_blip = 0;
    airstrip_location = 0;
    for (i = 0; i < MAX_RADAR_TRACES; i++)
    {
        ClearActualBlip(i);
        ms_RadarTrace[i].ReferenceIndex = 1;
    }

    m_radarRange = 350.0f;

    // a leftover: the tiles' names are built and dropped (RequestMapSection loads each tile when it's needed)
    for (i = 0; i < RADAR_NUM_TILES * RADAR_NUM_TILES; i++)
    {
        char name[16];
        sprintf(name, "radar%02d", i);
    }
}

void CRadar::Shutdown()
{
    for (int32 Counter = 0; Counter < MAX_RADAR_SPRITE_BLIPS; Counter++)
    {
        RadarBlipSprites[Counter].Delete();
    }
    RemoveRadarSections();
    circleTex.Delete();
}

void CRadar::LoadTextures()
{
    CTxdStore::PushCurrentTxd();
    CTxdStore::SetCurrentTxd(CTxdStore::FindTxdSlot("hud"), NULL);
    for (int32 Counter = 0; Counter < MAX_RADAR_SPRITE_BLIPS; Counter++)
    {
        RadarBlipSprites[Counter].SetTexture(RadarBlipSpriteFilenames[Counter].pBitmapFileName);
    }
    circleTex.SetTexture("target256");
    CTxdStore::PopCurrentTxd();
}

int32 CRadar::GetNewUniqueBlipIndex(int32 ArrayIndex)
{
    int32 UniqueId;

    if (ms_RadarTrace[ArrayIndex].ReferenceIndex < 0xfffe)
        ms_RadarTrace[ArrayIndex].ReferenceIndex++;
    else
        ms_RadarTrace[ArrayIndex].ReferenceIndex = 1;

    // line 309: `UniqueId = ArrayIndex | ...` (the `|` at column 24), returned on its own line
    UniqueId = ArrayIndex | (ms_RadarTrace[ArrayIndex].ReferenceIndex << 16);
    return UniqueId;
}

int32 CRadar::GetActualBlipArrayIndex(int32 Index)
{
    UInt32 ReferenceIndexOfThisBlip;
    int32 ArrayIndex;

    if (Index == -1)
        return -1;

    ArrayIndex = (Index & 0xffff);
    ReferenceIndexOfThisBlip = (UInt32)Index >> 16;

    if (ReferenceIndexOfThisBlip == ms_RadarTrace[ArrayIndex].ReferenceIndex)
    {
        if (ms_RadarTrace[ArrayIndex].bTrackingBlip)
        {
            return ArrayIndex;
        }
        return -1;
    }
    return -1;
}

void CRadar::DrawMap()
{
    CalculateCachedSinCos();

    if (FindPlayerVehicle(-1, false) && !CWorld::Players[CWorld::PlayerInFocus].IsPlayerInRemoteMode())
    {
        float speed;

        if (FindPlayerVehicle(-1, false) && FindPlayerVehicle(-1, false)->GetVehicleType() == VEHICLE_TYPE_PLANE &&
            FindPlayerVehicle(-1, false)->GetModelIndex() != MODEL_VORTEX)
        {
            speed = FindPlayerVehicle(-1, false)->GetPosition().z / 200.0f;
            if (speed < 0.3f)
                m_radarRange = 340.0f;
            else if (speed < 0.9f)
                m_radarRange = (speed - 0.3f) * 10.0f / (0.9f - 0.3f) + 340.0f;
            else
                m_radarRange = 350.0f;
        }
        else
        {
            speed = FindPlayerSpeed(-1).Magnitude();
            if (speed < 0.3f)
                m_radarRange = 180.0f;
            else if (speed < 0.9f)
                m_radarRange = (speed - 0.3f) * 170.0f / (0.9f - 0.3f) + 180.0f;
            else
                m_radarRange = 350.0f;
        }
    }
    else
    {
        if (CTheScripts::RadarZoomValue != 0)
            m_radarRange = 180 - CTheScripts::RadarZoomValue;
        else
            m_radarRange = 180.0f;
    }

    if (!CGameLogic::IsCoopGameGoingOn())
    {
        vec2DRadarOrigin = CVector2D::ConvertTo2D(FindPlayerCentreOfWorldForMap(0));
    }
    else
    {
        switch (CGameLogic::n2PlayerPedInFocus)
        {
        case 0:
            vec2DRadarOrigin = CVector2D::ConvertTo2D(FindPlayerCentreOfWorldForMap(0));
            break;
        case 1:
            vec2DRadarOrigin = CVector2D::ConvertTo2D(FindPlayerCentreOfWorldForMap(1));
            break;
        default:
            vec2DRadarOrigin =
                CVector2D::ConvertTo2D((FindPlayerCentreOfWorldForMap(0) + FindPlayerCentreOfWorldForMap(1)) * 0.5f);
            break;
        }
    }

    if (CGame::currArea == AREA_MAIN_MAP && FindPlayerPed(-1)->GetAreaCode() == AREA_MAIN_MAP)
        DrawRadarMap();
}

void CRadar::InitFrontEndMap()
{
    CalculateCachedSinCos();

    vec2DRadarOrigin.x = vec2DRadarOrigin.y = 0.0f;

    m_radarRange = 2990.0f;

    for (UInt16 i = 0; i < 250; i++)
    {
        MapLegendList[i] = 0;
    }
    MapLegendCounter = 0;

    for (uint8 c = 0; c < 6; c++)
        ArrowBlipColour[c] = CRGBA(0, 0, 0, 0);
}

void CRadar::DrawBlips(float circleSize)
{
    CVector2D radarPt;
    CVector2D screenPt;
    float PlayerHeading;
    int32 nTrace;

    int nWidgetAlpha = 255;
    if (!gMobileMenu.IsActive())
    {
        CWidget *pWidgetRadar = CTouchInterface::GetWidget(CTouchInterface::WIDGET_RADAR);
        nWidgetAlpha = pWidgetRadar ? pWidgetRadar->GetAlpha() : 255;
    }

    SetupAirstripBlips();

    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEFOGENABLE, (void *)FALSE);

    radarPt = CVector2D(0.0f, 0.0f);
    TransformRadarPointToScreenSpace(screenPt, radarPt);

    if (!gMobileMenu.DisplayingMap)
    {
        TransformRealWorldPointToRadarSpace(radarPt, vec2DRadarOrigin + CVector2D(0.0f, m_radarRange * 1.4142135f));
        LimitRadarPoint(radarPt);
        TransformRadarPointToScreenSpace(screenPt, radarPt);
        DrawRadarSprite(RADAR_SPRITE_NORTH, screenPt.x, screenPt.y, nWidgetAlpha);
    }

    // two passes, Order the blips' bDrawSpriteBlip: their sprites first, then the traces (arrows). Each pass draws in
    // three layers c: contacts' sprites, searchlights and airstrips only in the last (on top), the other coord blips
    // in the first two and entity blips in all three (so they're drawn more than once); the waypoint last of all
    bool8 Order = true;
    do
    {
        for (uint8 c = 1; c < 4; c++)
        {
            for (nTrace = 0; nTrace < MAX_RADAR_TRACES; nTrace++)
            {
                if (ms_RadarTrace[nTrace].bTrackingBlip)
                {
                    switch (ms_RadarTrace[nTrace].BlipType)
                    {
                    case BLIPTYPE_COORDS:
                    case BLIPTYPE_CONTACT:
                        if (ms_RadarTrace[nTrace].nBlipSprite != RADAR_SPRITE_WAYPOINT)
                        {
                            bool isContact;
                            switch (ms_RadarTrace[nTrace].nBlipSprite)
                            {
                            case RADAR_SPRITE_BIG_SMOKE:
                            case RADAR_SPRITE_CAT_PINK:
                            case RADAR_SPRITE_CESAR:
                            case RADAR_SPRITE_CJ:
                            case RADAR_SPRITE_CRASH1:
                            case RADAR_SPRITE_LOCO:
                            case RADAR_SPRITE_MADDOG:
                            case RADAR_SPRITE_MAFIA:
                            case RADAR_SPRITE_MCSTRAP:
                            case RADAR_SPRITE_OGLOC:
                            case RADAR_SPRITE_RACE:
                            case RADAR_SPRITE_RYDER:
                            case RADAR_SPRITE_MYSTERY:
                            case RADAR_SPRITE_SWEET:
                            case RADAR_SPRITE_TRUTH:
                            case RADAR_SPRITE_TORENO_RANCH:
                            case RADAR_SPRITE_TRIADS:
                            case RADAR_SPRITE_WOOZIE:
                                isContact = true;
                                break;
                            default:
                                isContact = false;
                                break;
                            }

                            if (isContact == (c == 3))
                            {
                                if (DisplayThisBlip(ms_RadarTrace[nTrace].nBlipSprite, Order))
                                    DrawCoordBlip(nTrace, Order, nWidgetAlpha, circleSize);
                            }
                        }
                        break;
                    case BLIPTYPE_CAR:
                    case BLIPTYPE_CHAR:
                    case BLIPTYPE_OBJECT:
                    case BLIPTYPE_PICKUP:
                        if (DisplayThisBlip(ms_RadarTrace[nTrace].nBlipSprite, Order))
                            DrawEntityBlip(nTrace, Order, nWidgetAlpha, circleSize);
                        break;
                    case BLIPTYPE_SEARCHLIGHT:
                    case BLIPTYPE_AIRSTRIP:
                        if (c == 3)
                        {
                            if (!CTheScripts::bPlayerIsOffTheMap || !gMobileMenu.DisplayingMap)
                                DrawEntityBlip(nTrace, Order, nWidgetAlpha, -1.0f);
                        }
                        break;
                    }
                }
            }
        }

        for (nTrace = 0; nTrace < MAX_RADAR_TRACES; nTrace++)
        {
            if (ms_RadarTrace[nTrace].bTrackingBlip)
            {
                switch (ms_RadarTrace[nTrace].BlipType)
                {
                case BLIPTYPE_COORDS:
                case BLIPTYPE_CONTACT:
                    if (ms_RadarTrace[nTrace].nBlipSprite == RADAR_SPRITE_WAYPOINT &&
                        (CGame::currArea == AREA_MAIN_MAP || gMobileMenu.IsActive()))
                    {
                        if (DisplayThisBlip(RADAR_SPRITE_WAYPOINT, Order))
                            DrawCoordBlip(nTrace, Order, nWidgetAlpha, circleSize);
                    }
                    break;
                }
            }
        }

        Order = !Order;
    } while (!Order);

    if (gMobileMenu.DisplayingMap)
    {
        CVector playerPosn = FindPlayerCentreOfWorldForMap(0);
        TransformRealWorldPointToRadarSpace(radarPt, CVector2D(playerPosn));
        LimitRadarPoint(radarPt);
        TransformRadarPointToScreenSpace(screenPt, radarPt);
        DrawYouAreHereSprite(screenPt.x, screenPt.y);
    }

    if (!gMobileMenu.DisplayingMap)
    {
        for (Int32 Player = 0; Player < 2; Player++)
        {
            if (FindPlayerPed(Player))
            {
                if (!FindPlayerVehicle(Player, false) ||
                    FindPlayerVehicle(Player, false)->GetVehicleType() != VEHICLE_TYPE_PLANE ||
                    FindPlayerVehicle(Player, false)->GetModelIndex() == MODEL_VORTEX)
                {
                    // original bug: every player's arrow is drawn at player 0's position (0 here, not Player)
                    CVector PlayerCoors = FindPlayerCentreOfWorldForMap(0);
                    TransformRealWorldPointToRadarSpace(radarPt, CVector2D(PlayerCoors));
                    LimitRadarPoint(radarPt);
                    TransformRadarPointToScreenSpace(screenPt, radarPt);

                    PlayerHeading = FindPlayerHeading(Player);

                    CRGBA PlayerBlipColour = CWorld::Players[Player].pPed->IsHidden() == true
                                                 ? CRGBA(50, 50, 80, nWidgetAlpha)
                                                 : CRGBA(255, 255, 255, nWidgetAlpha);

                    if (TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_TOPDOWN)
                        DrawRotatingRadarSprite(&RadarBlipSprites[RADAR_SPRITE_CENTRE], screenPt.x, screenPt.y,
                                                PlayerHeading + PI, 1.0f, PlayerBlipColour);
                    else
                        DrawRotatingRadarSprite(&RadarBlipSprites[RADAR_SPRITE_CENTRE], screenPt.x, screenPt.y,
                                                PlayerHeading - (gTransformHeading + PI), 1.0f, PlayerBlipColour);
                }
            }
        }
    }
}

void CRadar::DrawCoordBlip(int32 BlipIndex, bool8 bDrawSpriteBlip, int nWidgetAlpha, float circleSize)
{
    sRadarTrace *p_RadarTrace = &ms_RadarTrace[BlipIndex];

    if (p_RadarTrace->BlipType == BLIPTYPE_CONTACT && CTheScripts::IsPlayerOnAMission())
        return;

    UInt32 BlipColour;
    if (p_RadarTrace->nCoordBlipAppearance == COORD_BLIP_APPEARANCE_NORMAL)
        BlipColour = GetRadarTraceColour(p_RadarTrace->nColour, p_RadarTrace->bBright, false);
    else  // the original's line table puts this select at its line 931, column 2 (ours: the condition's column)
        BlipColour = HudColour.GetIntColour(p_RadarTrace->nCoordBlipAppearance == COORD_BLIP_APPEARANCE_FRIEND
                                                ? HUD_COLOUR_DARKBLUE_RADAR
                                                : HUD_COLOUR_RED);

    if (p_RadarTrace->nBlipDisplayFlag == BLIPDISPLAY_BOTH || p_RadarTrace->nBlipDisplayFlag == BLIPDISPLAY_MARKERONLY)
    {
        if (CTheScripts::DbgFlag)
        {
            ShowRadarMarker(p_RadarTrace->position, BlipColour, p_RadarTrace->fBlipMarkerScale);
            p_RadarTrace->fBlipMarkerScale -= 0.1f;
            if (p_RadarTrace->fBlipMarkerScale < 1.0f)
                p_RadarTrace->fBlipMarkerScale = 5.0f;
        }
    }

    if (bDrawSpriteBlip == (p_RadarTrace->nBlipSprite == RADAR_SPRITE_NONE))
        return;

    if (p_RadarTrace->nBlipDisplayFlag == BLIPDISPLAY_BLIPONLY || p_RadarTrace->nBlipDisplayFlag == BLIPDISPLAY_BOTH)
    {
        CVector realPosition = p_RadarTrace->position;
        if (p_RadarTrace->pEntryExit)
            p_RadarTrace->pEntryExit->GetPositionRelativeToOutsideWorld(realPosition);

        CVector2D radarPt;
        TransformRealWorldPointToRadarSpace(radarPt, CVector2D(realPosition));
        float AlphaMult = LimitRadarPoint(radarPt);
        UInt8 BlipAlpha = CalculateBlipAlpha(AlphaMult);
        if (CTheScripts::RadarZoomValue)
            AlphaMult = 255.0f;
        if (!p_RadarTrace->bBlipFade)
            BlipAlpha = BlipColour;  // the colour's own alpha (its low byte)

        CVector2D screenPt;
        TransformRadarPointToScreenSpace(screenPt, radarPt);

        if (bDrawSpriteBlip)
        {
            if (p_RadarTrace->nBlipSprite)
            {
                if (!p_RadarTrace->bShortRange || AlphaMult <= 1.0f || gMobileMenu.DisplayingMap)
                {
                    if (HasThisBlipBeenRevealed(BlipIndex))
                        DrawRadarSprite(p_RadarTrace->nBlipSprite, screenPt.x, screenPt.y, nWidgetAlpha);
                }
            }
        }
        else if (p_RadarTrace->nBlipSprite == RADAR_SPRITE_NONE)
        {
            uint8 newBlipHeight;
            float bh = realPosition.z;
            CVector vec2Pheight = FindPlayerCentreOfWorldForMap(0);
            float ph = vec2Pheight.z;

            if (ph < bh - 2.0f)
                newBlipHeight = BLIP_HEIGHER_THAN_PLAYER;
            else if (ph > bh + 4.0f)
                newBlipHeight = BLIP_LOWER_THAN_PLAYER;
            else
                newBlipHeight = BLIP_LEVEL_TO_PLAYER;

            if (circleSize > 0.0f)
            {
                const float scale = RsGlobal.screenHeight / 25.0f;
                circleTex.Draw(
                    CRect(screenPt.x * HUD_MULT_Y - scale * circleSize, screenPt.y * HUD_MULT_Y + scale * circleSize,
                          screenPt.x * HUD_MULT_Y + scale * circleSize, screenPt.y * HUD_MULT_Y - scale * circleSize),
                    CRGBA(255, 0, 0, 100));
            }

            ShowRadarTraceWithHeight(screenPt.x, screenPt.y, p_RadarTrace->nBlipScale, BlipColour >> 24,
                                     BlipColour >> 16, BlipColour >> 8, BlipAlpha, newBlipHeight);

            AddBlipToLegendList(true, BlipIndex);
        }
    }
}

void CRadar::DrawEntityBlip(int32 BlipIndex, bool8 bDrawSpriteBlip, int nWidgetAlpha, float circleSize)
{
    CPed *pPed;
    CEntity *pEntity = NULL;
    CVector2D radarPt;
    CVector2D screenPt;
    UInt8 BlipAlpha;
    float AlphaMult;
    int32 ActualSearchlightIndex;
    script_searchlight_struct *pSearchLight = NULL;
    bool8 bAirStrip = false;
    int32 ActualPickupIndex;
    CPickup *pPickup = NULL;
    CVector WorldPosition;

    switch (ms_RadarTrace[BlipIndex].BlipType)
    {
    case BLIPTYPE_CAR:
        pEntity = CPools::GetVehiclePool().GetAt(ms_RadarTrace[BlipIndex].PoolIndex);
        break;
    case BLIPTYPE_CHAR:
        pPed = CPools::GetPedPool().GetAt(ms_RadarTrace[BlipIndex].PoolIndex);
        if (pPed)
        {
            if (pPed->m_nPedFlags.bInVehicle)
            {
                pEntity = pPed->m_pMyVehicle;
            }
            else
            {
                pEntity = pPed;
            }
        }
        break;
    case BLIPTYPE_OBJECT:
        pEntity = CPools::GetObjectPool().GetAt(ms_RadarTrace[BlipIndex].PoolIndex);
        break;
    case BLIPTYPE_SEARCHLIGHT:
        ActualSearchlightIndex =
            CTheScripts::GetActualScriptThingIndex(ms_RadarTrace[BlipIndex].PoolIndex, SCRIPT_THING_SEARCHLIGHT);
        if (ActualSearchlightIndex > -1)
            pSearchLight = &CTheScripts::ScriptSearchLightArray[ActualSearchlightIndex];
        break;
    case BLIPTYPE_PICKUP:
        ActualPickupIndex = CPickups::GetActualPickupIndex(ms_RadarTrace[BlipIndex].PoolIndex);
        if (ActualPickupIndex > -1)
            pPickup = &CPickups::aPickUps[ActualPickupIndex];
        break;
    case BLIPTYPE_AIRSTRIP:
        bAirStrip = true;
        break;
    }

    // dont_display and Distance are declared after the switch (DWARF lines 1129-1130; the pickup case ends at 1120),
    // and Distance is computed under its own test (lines 1132-1133): with it in the airstrip case, jump threading
    // builds the join's pEntity/pSearchLight phis in the other order and the two swap r5 and r9
    static bool8 dont_display = false;
    float Distance;
    if (bAirStrip)
        Distance =
            CMaths::Sqrt((airstrip_table[airstrip_location].pos_x - FindPlayerVehicle(-1, false)->GetPosition().x) *
                             (airstrip_table[airstrip_location].pos_x - FindPlayerVehicle(-1, false)->GetPosition().x) +
                         (airstrip_table[airstrip_location].pos_y - FindPlayerVehicle(-1, false)->GetPosition().y) *
                             (airstrip_table[airstrip_location].pos_y - FindPlayerVehicle(-1, false)->GetPosition().y));

    if (pEntity || pSearchLight || pPickup || bAirStrip)
    {
        if (pEntity)
        {
            WorldPosition = pEntity->GetPosition();
            if (pEntity->GetIsTypePed())
            {
                CEntryExit *pEE = ((CPed *)pEntity)->m_pLastEntryExit;
                if (pEE)
                    pEE->GetPositionRelativeToOutsideWorld(WorldPosition);
            }
        }
        else if (pSearchLight)
        {
            WorldPosition = pSearchLight->SearchLightPointAt;
        }
        else if (bAirStrip)
        {
            if (Distance < 500.0f)
            {
                static int16 offset_pos = -airstrip_table[airstrip_location].length;
                static int16 old_offset_pos = -airstrip_table[airstrip_location].length;
                WorldPosition = ms_RadarTrace[BlipIndex].position;
                // a discarded conversion: the arm64 DWARF has ConvertTo2D inlined at line 1163, and its load of x
                // (CSE'd with line 1169's, cosf being readnone) is what loads WorldPosition.x before the cosf call
                CVector2D::ConvertTo2D(WorldPosition);

                static uint32 RunwayLightCounter = 0;

                WorldPosition.x += CMaths::Cos(airstrip_table[airstrip_location].dir * PI / 180.0f) * offset_pos;
                WorldPosition.y -= CMaths::Sin(airstrip_table[airstrip_location].dir * PI / 180.0f) * offset_pos;
                TransformRealWorldPointToRadarSpace(radarPt, CVector2D(WorldPosition));

                if (radarPt.Magnitude() >= 0.9f || GETTIMEINMILLISECONDS() - RunwayLightCounter >= 4)
                {
                    offset_pos += 100;
                    if (offset_pos > airstrip_table[airstrip_location].length)
                        offset_pos = -airstrip_table[airstrip_location].length;

                    if (old_offset_pos == offset_pos)
                        dont_display = false;

                    if (radarPt.Magnitude() < 0.9f)
                    {
                        old_offset_pos = offset_pos;
                        dont_display = true;
                    }

                    RunwayLightCounter = GETTIMEINMILLISECONDS();
                }
            }
            else
                dont_display = false;
        }
        else
        {
            // a plain else: the original doesn't test pPickup here (`else if (pPickup)` keeps a cbz)
            WorldPosition = pPickup->GetCoors();
        }

        UInt32 nEntColour = GetRadarTraceColour(ms_RadarTrace[BlipIndex].nColour, ms_RadarTrace[BlipIndex].bBright,
                                                ms_RadarTrace[BlipIndex].bFriendly);

        if (ms_RadarTrace[BlipIndex].nBlipDisplayFlag == BLIPDISPLAY_BOTH ||
            ms_RadarTrace[BlipIndex].nBlipDisplayFlag == BLIPDISPLAY_MARKERONLY)
        {
            if (CTheScripts::DbgFlag)
            {
                ShowRadarMarker(WorldPosition, nEntColour, ms_RadarTrace[BlipIndex].fBlipMarkerScale);
                ms_RadarTrace[BlipIndex].fBlipMarkerScale -= 0.1f;
                if (ms_RadarTrace[BlipIndex].fBlipMarkerScale < 1.0f)
                    ms_RadarTrace[BlipIndex].fBlipMarkerScale = 5.0f;
            }
        }

        if (ms_RadarTrace[BlipIndex].pEntryExit)
            ms_RadarTrace[BlipIndex].pEntryExit->GetPositionRelativeToOutsideWorld(WorldPosition);

        if (ms_RadarTrace[BlipIndex].nBlipDisplayFlag != BLIPDISPLAY_BLIPONLY &&
            ms_RadarTrace[BlipIndex].nBlipDisplayFlag != BLIPDISPLAY_BOTH)
            return;

        TransformRealWorldPointToRadarSpace(radarPt, CVector2D::ConvertTo2D(WorldPosition));
        AlphaMult = LimitRadarPoint(radarPt);
        TransformRadarPointToScreenSpace(screenPt, radarPt);

        if (ms_RadarTrace[BlipIndex].bShortRange && AlphaMult > 1.0f && !gMobileMenu.DisplayingMap)
            return;

        if (CTheScripts::RadarZoomValue && !FindPlayerVehicle(-1, false) &&
            ms_RadarTrace[BlipIndex].BlipType != BLIPTYPE_OBJECT &&
            ms_RadarTrace[BlipIndex].BlipType != BLIPTYPE_PICKUP)
        {
            if (bDrawSpriteBlip)
                return;

            if (!ms_RadarTrace[BlipIndex].bBlipRemain && radarPt.Magnitude() > 1.0f)
                return;

            float entity_dir;
            if (pEntity)
                entity_dir = pEntity->GetHeading();
            else
                entity_dir = 0.0f;

            CVector vbh = WorldPosition;
            float bh = vbh.z;
            CVector vec2Pheight = FindPlayerCentreOfWorldForMap(0);
            float ph = vec2Pheight.z;

            if (ph < bh - 2.0f)
            {
                if (CTheScripts::RadarShowBlipOnAllLevels)
                    ShowRadarTraceWithHeight(screenPt.x, screenPt.y, ms_RadarTrace[BlipIndex].nBlipScale,
                                             nEntColour >> 24, nEntColour >> 16, nEntColour >> 8, nEntColour,
                                             BLIP_HEIGHER_THAN_PLAYER);
            }
            else if (ph > bh + 4.0f)
            {
                if (CTheScripts::RadarShowBlipOnAllLevels)
                    ShowRadarTraceWithHeight(screenPt.x, screenPt.y, ms_RadarTrace[BlipIndex].nBlipScale,
                                             nEntColour >> 24, nEntColour >> 16, nEntColour >> 8, nEntColour,
                                             BLIP_LOWER_THAN_PLAYER);
            }
            else if (TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_TOPDOWN)
            {
                DrawRotatingRadarSprite(&RadarBlipSprites[RADAR_SPRITE_CENTRE], screenPt.x, screenPt.y, entity_dir + PI,
                                        1.0f, CRGBA(nEntColour >> 24, nEntColour >> 16, nEntColour >> 8, 255));
            }
            else
            {
                DrawRotatingRadarSprite(&RadarBlipSprites[RADAR_SPRITE_CENTRE], screenPt.x, screenPt.y,
                                        entity_dir - (gTransformHeading + PI), 1.0f,
                                        CRGBA(nEntColour >> 24, nEntColour >> 16, nEntColour >> 8, 255));
            }
            return;
        }

        if (!bDrawSpriteBlip)
        {
            if (!ms_RadarTrace[BlipIndex].nBlipSprite)
            {
                if (pSearchLight)
                {
                    if (radarPt.Magnitude() <= 0.9f && !gMobileMenu.DisplayingMap)
                    {
                        CWidget *pWidgetRadar = CTouchInterface::GetWidget(CTouchInterface::WIDGET_RADAR);
                        if (pWidgetRadar)
                        {
                            // the radius after the division: arm64's columns (1300:69 m_radarRange, :99 Radius)
                            float new_rad =
                                (pWidgetRadar->GetScreenRect().Width() / m_radarRange) * pSearchLight->Radius * 0.6f;
                            CSprite2d::DrawCircleAtNearClip(CVector2D(screenPt.x, screenPt.y), new_rad,
                                                            CRGBA(0, 0, 0, 150), 15);
                            // the inner ring is one 640th of the screen width smaller: the original adds the
                            // quotient by -640 (its literal pool has -640.0; the division and the width's load share
                            // column 94, a macro's mark)
                            CSprite2d::DrawCircleAtNearClip(CVector2D(screenPt.x, screenPt.y),
                                                            new_rad + RsGlobal.screenWidth / -DEFAULT_HUD_WIDTH,
                                                            CRGBA(220, 220, 220, 200), 15);
                        }
                    }
                    return;
                }

                if (bAirStrip)
                {
                    // line 1309: DisplayingMap's test in a block of its own (columns 26 and 40), then the Distance
                    // compare (82 and 94); the magnitude test comes between them in the source (its compare has line
                    // 0) and is evaluated last. The original's middle term is 12 characters longer than this one
                    if (!gMobileMenu.DisplayingMap && radarPt.Magnitude() < 0.9f && Distance < 500.0f)
                        DrawRotatingRadarSprite(&RadarBlipSprites[RADAR_SPRITE_RUNWAY_LIGHT], screenPt.x, screenPt.y,
                                                0.0f, 1.0f, CRGBA(255, 255, 255, nWidgetAlpha));

                    WorldPosition = ms_RadarTrace[BlipIndex].position;
                    TransformRealWorldPointToRadarSpace(radarPt, CVector2D::ConvertTo2D(WorldPosition));
                    LimitRadarPoint(radarPt);
                    TransformRadarPointToScreenSpace(screenPt, radarPt);

                    if (gMobileMenu.DisplayingMap)
                    {
                        float dir = airstrip_location == RADAR_AIRSTRIP_SF
                                        ? airstrip_table[airstrip_location].dir
                                        : airstrip_table[airstrip_location].dir - 90.0f;
                        DrawRotatingRadarSprite(&RadarBlipSprites[RADAR_SPRITE_RUNWAY], screenPt.x, screenPt.y,
                                                dir * PI / 180.0f, 2.0f, CRGBA(255, 255, 255, nWidgetAlpha));
                        // inlined at line 1326, in the block with dir: the other branch's call is tail-merged with
                        // the zoom path's DrawRotatingRadarSprite and returns
                        AddBlipToLegendList(false, RADAR_SPRITE_RUNWAY);
                    }
                    else if (!dont_display)
                    {
                        // the heading first: arm64's columns (1331:101 gTransformHeading, :119 the add, :121 the
                        // angle); `-gTransformHeading - (...) * PI / 180.0f` gives the same code (unconfirmed which)
                        DrawRotatingRadarSprite(&RadarBlipSprites[RADAR_SPRITE_RUNWAY], screenPt.x, screenPt.y,
                                                -gTransformHeading +
                                                    (airstrip_table[airstrip_location].dir - 90.0f) * -PI / 180.0f,
                                                2.0f, CRGBA(255, 255, 255, nWidgetAlpha));
                    }
                }
                else
                {
                    uint8 newBlipHeight;
                    CVector vbh = WorldPosition;
                    float bh = vbh.z;
                    CVector vec2Pheight = FindPlayerCentreOfWorldForMap(0);
                    float ph = vec2Pheight.z;

                    if (ph < bh - 2.0f)
                        newBlipHeight = BLIP_HEIGHER_THAN_PLAYER;
                    else if (ph > bh + 4.0f)
                        newBlipHeight = BLIP_LOWER_THAN_PLAYER;
                    else
                        newBlipHeight = BLIP_LEVEL_TO_PLAYER;

                    if (circleSize > 0.0f)
                    {
                        const float scale = RsGlobal.screenHeight / 25.0f;
                        circleTex.Draw(CRect(screenPt.x * HUD_MULT_Y - scale * circleSize,
                                             screenPt.y * HUD_MULT_Y + scale * circleSize,
                                             screenPt.x * HUD_MULT_Y + scale * circleSize,
                                             screenPt.y * HUD_MULT_Y - scale * circleSize),
                                       CRGBA(255, 0, 0, 100));
                    }

                    ShowRadarTraceWithHeight(screenPt.x, screenPt.y, ms_RadarTrace[BlipIndex].nBlipScale,
                                             nEntColour >> 24, nEntColour >> 16, nEntColour >> 8, nEntColour,
                                             newBlipHeight);
                }

                if (!bAirStrip && gMobileMenu.DisplayingMap)
                    AddBlipToLegendList(true, BlipIndex);
            }
        }
        else if (ms_RadarTrace[BlipIndex].nBlipSprite)
        {
            if (HasThisBlipBeenRevealed(BlipIndex))
                DrawRadarSprite(ms_RadarTrace[BlipIndex].nBlipSprite, screenPt.x, screenPt.y, nWidgetAlpha);
        }
    }
}

// The map legend's entries: a sprite id, or for an arrow blip (BlipIndex its trace) a negative code: -1 a coordinate,
// -2 an object, -3 a friendly and -4 an enemy car or character, -5 any other, its colour kept in ArrowBlipColour
void CRadar::AddBlipToLegendList(bool8 ArrowBlip, int32 BlipIndex)
{
    if (gMobileMenu.DisplayingMap)
    {
        int8 type_of_blip;
        if (ArrowBlip)
        {
            switch (ms_RadarTrace[BlipIndex].BlipType)
            {
            case BLIPTYPE_CAR:
            case BLIPTYPE_CHAR:
                if (ms_RadarTrace[BlipIndex].bFriendly)
                    type_of_blip = -3;
                else
                    type_of_blip = -4;
                break;
            case BLIPTYPE_OBJECT:
                type_of_blip = -2;
                break;
            case BLIPTYPE_COORDS:
                type_of_blip = -1;
                break;
            default:
                type_of_blip = -5;
                break;
            }
        }
        else
        {
            type_of_blip = BlipIndex;
        }

        {
            bool8 IsFound = false;
            for (UInt16 c = 0; c < 250; c++)
            {
                if (type_of_blip == MapLegendList[c])
                    IsFound = true;
            }

#ifdef SAMP_BUILD
            if (!IsFound && MapLegendCounter < 250)
#else
            if (!IsFound)
#endif
            {
                MapLegendList[MapLegendCounter] = type_of_blip;
                MapLegendCounter++;

                if (ArrowBlip)
                {
                    UInt32 BlipColour =
                        GetRadarTraceColour(ms_RadarTrace[BlipIndex].nColour, ms_RadarTrace[BlipIndex].bBright,
                                            ms_RadarTrace[BlipIndex].bFriendly);
                    ArrowBlipColour[-type_of_blip] =
                        CRGBA(BlipColour >> 24, (BlipColour >> 16) & 0xff, (BlipColour >> 8) & 0xff, 255);
                }
            }
        }
    }
}

void CRadar::DrawLegend(Int32 x_position, Int32 y_position, Int32 legend_list_num)
{
#ifdef SAMP_BUILD
    if (legend_list_num >= MAX_RADAR_SPRITE_BLIPS || legend_list_num < -5)
        return;
#endif
    if (legend_list_num >= 0)
    {
        RadarBlipSprites[legend_list_num].Draw(
            CRect(x_position, y_position, x_position + SCALE_HUD_X(16.0f), y_position + SCALE_HUD_X(16.0f)),
            CRGBA(255, 255, 255, 255));
    }
    else
    {
        static UInt32 LastFlash = 0;
        static UInt8 WhichToDisplay = 0;
        CRGBA thisBlipColour = ArrowBlipColour[-legend_list_num];

        if (GETTIMEINMILLISECONDS() - LastFlash > 600)
        {
            LastFlash = GETTIMEINMILLISECONDS();
            if (WhichToDisplay == 2)
                WhichToDisplay = 0;
            else
                WhichToDisplay++;
        }

        // An arrow blip's icon cycles through its three shapes every 0.6 seconds: above the player (a triangle up),
        // below (down) and level (a square)
        x_position = x_position + SCALE_HUD_X(8.0f);
        y_position = y_position + SCALE_HUD_Y(8.0f);

        switch (WhichToDisplay)
        {
        case 0:
            CSprite2d::Draw2DPolygon(x_position + SCALE_HUD_X(7.0f), y_position + SCALE_HUD_Y(6.0f),
                                     x_position - SCALE_HUD_X(7.0f), y_position + SCALE_HUD_Y(6.0f), x_position,
                                     y_position - SCALE_HUD_Y(7.0f), x_position, y_position - SCALE_HUD_Y(7.0f),
                                     CRGBA(0, 0, 0, 255));
            CSprite2d::Draw2DPolygon(x_position + SCALE_HUD_X(5.0f), y_position + SCALE_HUD_Y(5.0f),
                                     x_position - SCALE_HUD_X(5.0f), y_position + SCALE_HUD_Y(5.0f), x_position,
                                     y_position - SCALE_HUD_Y(5.0f), x_position, y_position - SCALE_HUD_Y(5.0f),
                                     thisBlipColour);
            break;
        case 1:
            CSprite2d::Draw2DPolygon(x_position, y_position + SCALE_HUD_Y(7.0f), x_position,
                                     y_position + SCALE_HUD_Y(7.0f), x_position + SCALE_HUD_X(7.0f),
                                     y_position + SCALE_HUD_Y(-6.0f), x_position - SCALE_HUD_X(7.0f),
                                     y_position + SCALE_HUD_Y(-6.0f), CRGBA(0, 0, 0, 255));
            CSprite2d::Draw2DPolygon(x_position, y_position + SCALE_HUD_Y(5.0f), x_position,
                                     y_position + SCALE_HUD_Y(5.0f), x_position + SCALE_HUD_X(5.0f),
                                     y_position - SCALE_HUD_Y(5.0f), x_position - SCALE_HUD_X(5.0f),
                                     y_position - SCALE_HUD_Y(5.0f), thisBlipColour);
            break;
        case 2:
            CSprite2d::DrawRect(CRect(x_position - SCALE_HUD_X(5.0f), y_position - SCALE_HUD_Y(5.0f),
                                      x_position + SCALE_HUD_X(5.0f), y_position + SCALE_HUD_Y(5.0f)),
                                CRGBA(0, 0, 0, 255));
            CSprite2d::DrawRect(CRect(x_position - SCALE_HUD_X(4.0f), y_position - SCALE_HUD_Y(4.0f),
                                      x_position + SCALE_HUD_X(4.0f), y_position + SCALE_HUD_Y(4.0f)),
                                thisBlipColour);
            break;
        }
    }
}

void CRadar::SetMapCentreToPlayerCoords()
{
    if (!FindPlayerPed(-1))
        return;

    float x, y;

    gMobileMenu.DisplayingMap = true;
    InitFrontEndMap();

    CVector2D screenPt;
    CVector2D radarPt;

    CVector playerPosn = FindPlayerCentreOfWorldForMap(0);

    if (CTheScripts::HideAllFrontEndMapBlips || CTheScripts::bPlayerIsOffTheMap)
    {
        playerPosn.x = 0.0f;
        playerPosn.y = 0.0f;
    }

    TransformRealWorldPointToRadarSpace(radarPt, CVector2D(playerPosn));
    LimitRadarPoint(radarPt);

    x = 320.0f - radarPt.x * gMobileMenu.NEW_MAP_SCALE;
    y = radarPt.y * gMobileMenu.NEW_MAP_SCALE + 224.0f;

    gMobileMenu.MAP_OFFSET_X = x;
    gMobileMenu.MAP_OFFSET_Y = y;

    gMobileMenu.DisplayingMap = false;
}

void CRadar::Draw3dMarkers()
{
    CEntity *pEntity;
    int32 ActualPickupIndex;

    for (int32 nTrace = 0; nTrace < MAX_RADAR_TRACES; nTrace++)
    {
        if (ms_RadarTrace[nTrace].bTrackingBlip)
        {
            UInt32 BlipColour = GetRadarTraceColour(ms_RadarTrace[nTrace].nColour, ms_RadarTrace[nTrace].bBright,
                                                    ms_RadarTrace[nTrace].bFriendly);
            switch (ms_RadarTrace[nTrace].BlipType)
            {
            case BLIPTYPE_CONTACT:
                if (!CTheScripts::IsPlayerOnAMission())
                {
                    if (ms_RadarTrace[nTrace].nBlipDisplayFlag == BLIPDISPLAY_BOTH ||
                        ms_RadarTrace[nTrace].nBlipDisplayFlag == BLIPDISPLAY_MARKERONLY)
                    {
                        if (FindPlayerPed(-1) &&
                            ((ms_RadarTrace[nTrace].pEntryExit && FindPlayerPed(-1)->GetAreaCode() != AREA_MAIN_MAP) ||
                             (!ms_RadarTrace[nTrace].pEntryExit && FindPlayerPed(-1)->GetAreaCode() == AREA_MAIN_MAP)))
                        {
                            C3dMarkers::PlaceMarkerSet(
                                (u_native)nTrace | ((u_native)ms_RadarTrace[nTrace].ReferenceIndex << 16),
                                MARKER3D_CYLINDER2, ms_RadarTrace[nTrace].position, 2.0f, COLMISSIONMARKER.red,
                                COLMISSIONMARKER.green, COLMISSIONMARKER.blue, 228, 2048, 0.2f, 0);
                        }
                    }
                }
                break;
            // unconfirmed which: three or four empty cases here are needed for the original's block order (literal
            // pool), and the line table leaves about eight lines between the contact and car cases
            case BLIPTYPE_UNUSED:
            case BLIPTYPE_COORDS:
            case BLIPTYPE_SEARCHLIGHT:
            case BLIPTYPE_AIRSTRIP:
                break;
            case BLIPTYPE_CAR:
            {
                CVehicle *pVehicle = CPools::GetVehiclePool().GetAt(ms_RadarTrace[nTrace].PoolIndex);
                if (ms_RadarTrace[nTrace].nBlipDisplayFlag == BLIPDISPLAY_BOTH ||
                    ms_RadarTrace[nTrace].nBlipDisplayFlag == BLIPDISPLAY_MARKERONLY)
                {
                    float fArrowSize = 2.0f;
                    float fVehicleTop = pVehicle->GetColModel().GetBoundBoxMax().z;
                    CVector vecPos = pVehicle->GetPosition();
                    fVehicleTop *= pVehicle->GetModelIndex() == MODEL_NEVADA ? 0.6f : 1.2f;
                    vecPos.z += fVehicleTop + fArrowSize;
                    C3dMarkers::PlaceMarkerCone(nTrace | (ms_RadarTrace[nTrace].ReferenceIndex << 16), vecPos,
                                                fArrowSize, BlipColour >> 24, BlipColour >> 16, BlipColour >> 8, 255,
                                                1024, 0.2f, 5, true);
                }
                break;
            }
            case BLIPTYPE_CHAR:
            {
                CPed *pPed = CPools::GetPedPool().GetAt(ms_RadarTrace[nTrace].PoolIndex);
                if (pPed)
                {
                    if (pPed->m_nPedFlags.bInVehicle)
                        pEntity = pPed->m_pMyVehicle;
                    else
                        pEntity = pPed;
                }
                else
                    pEntity = NULL;
                if (ms_RadarTrace[nTrace].nBlipDisplayFlag == BLIPDISPLAY_BOTH ||
                    ms_RadarTrace[nTrace].nBlipDisplayFlag == BLIPDISPLAY_MARKERONLY)
                {
                    float fArrowSize = 1.2f;
                    CVector vecPos = pEntity->GetPosition();
                    vecPos.z += 2.7f;
                    C3dMarkers::PlaceMarkerCone(nTrace | (ms_RadarTrace[nTrace].ReferenceIndex << 16), vecPos,
                                                fArrowSize, BlipColour >> 24, BlipColour >> 16, BlipColour >> 8, 255,
                                                1024, 0.2f, 5, true);
                }
                break;
            }
            case BLIPTYPE_OBJECT:
            case BLIPTYPE_PICKUP:
                if (ms_RadarTrace[nTrace].nBlipDisplayFlag == BLIPDISPLAY_BOTH ||
                    ms_RadarTrace[nTrace].nBlipDisplayFlag == BLIPDISPLAY_MARKERONLY)
                {
                    float fArrowSize = 0.8f;
                    float fVehicleTop = 2.0f;
                    CVector vecPos(0.0f, 0.0f, 0.0f);

                    if (ms_RadarTrace[nTrace].BlipType == BLIPTYPE_OBJECT)
                    {
                        pEntity = CPools::GetObjectPool().GetAt(ms_RadarTrace[nTrace].PoolIndex);
                        fVehicleTop = CModelInfo::GetColModel(pEntity->GetModelIndex()).GetBoundBoxMax().z;
                        vecPos = pEntity->GetPosition();
                    }
                    else
                    {
                        ActualPickupIndex = CPickups::GetActualPickupIndex(ms_RadarTrace[nTrace].PoolIndex);
                        if (ActualPickupIndex >= 0)
                            vecPos = CPickups::aPickUps[ActualPickupIndex].GetCoors();
                    }

                    fVehicleTop +=
                        (CGame::currArea == AREA_MAIN_MAP && FindPlayerPed(-1)->GetAreaCode() == AREA_MAIN_MAP) ? 1.0f
                                                                                                                : 0.8f;
                    vecPos.z += fVehicleTop + fArrowSize;
                    C3dMarkers::PlaceMarkerCone(nTrace | (ms_RadarTrace[nTrace].ReferenceIndex << 16), vecPos,
                                                fArrowSize, BlipColour >> 24, BlipColour >> 16, BlipColour >> 8, 255,
                                                1024, 0.2f, 5, true);
                }
                break;
            }
        }
    }
}

float CRadar::LimitRadarPoint(CVector2D &radarPt)
{
    if (gMobileMenu.DisplayingMap)
        return radarPt.Magnitude();
    else
    {
        float dist = radarPt.Magnitude();
        if (dist > 1.0f)
            radarPt /= dist;
        return dist;
    }
}

void CRadar::LimitToMap(float *pXPos, float *pYPos)
{
    if (CHID::GetInputType() == HID_INPUT_TYPE_JOYPAD)
        return;

    int16 limit_amount = gMobileMenu.IsActive() ? (int16)gMobileMenu.NEW_MAP_SCALE : 140;

    if (*pXPos < (gMobileMenu.MAP_OFFSET_X - limit_amount) * HUD_MULT_X)
        *pXPos = (gMobileMenu.MAP_OFFSET_X - limit_amount) * HUD_MULT_X;
    if (*pXPos > (limit_amount + gMobileMenu.MAP_OFFSET_X) * HUD_MULT_X)
        *pXPos = (limit_amount + gMobileMenu.MAP_OFFSET_X) * HUD_MULT_X;

    if (*pYPos < (gMobileMenu.MAP_OFFSET_Y - limit_amount) * HUD_MULT_Y)
        *pYPos = (gMobileMenu.MAP_OFFSET_Y - limit_amount) * HUD_MULT_Y;
    if (*pYPos > (limit_amount + gMobileMenu.MAP_OFFSET_Y) * HUD_MULT_Y)
        *pYPos = (limit_amount + gMobileMenu.MAP_OFFSET_Y) * HUD_MULT_Y;
}

UInt8 CRadar::CalculateBlipAlpha(float AlphaMultiplier)
{
    UInt32 FadeVal = 255;

    if (!gMobileMenu.DisplayingMap && AlphaMultiplier < 6.0f)
    {
        AlphaMultiplier /= 6.0f;
        FadeVal = 255.0f * AlphaMultiplier;
        FadeVal = CMaths::Max(70.0f, 255 - FadeVal);
    }
    return FadeVal;
}

void CRadar::TransformRadarPointToScreenSpace(CVector2D &screenPt, const CVector2D &radarPt)
{
    if (gMobileMenu.DisplayingMap)
    {
        screenPt.x = gMobileMenu.MAP_OFFSET_X + radarPt.x * gMobileMenu.NEW_MAP_SCALE;
        screenPt.y = gMobileMenu.MAP_OFFSET_Y - radarPt.y * gMobileMenu.NEW_MAP_SCALE;
    }
    else
    {
        CWidget *pWidgetRadar = CTouchInterface::GetWidget(CTouchInterface::WIDGET_RADAR);
        if (pWidgetRadar)
        {
            screenPt.x =
                pWidgetRadar->GetScreenRect().GetCenter().x + radarPt.x * pWidgetRadar->GetScreenRect().Width() * 0.5f;
            screenPt.y =
                pWidgetRadar->GetScreenRect().GetCenter().y - radarPt.y * pWidgetRadar->GetScreenRect().Height() * 0.5f;
        }
    }
}

void CRadar::TransformScreenSpaceToRadarPoint(CVector2D &screenPt, CVector2D &radarPt)
{
    radarPt.x = (screenPt.x - gMobileMenu.MAP_OFFSET_X) / gMobileMenu.NEW_MAP_SCALE;
    radarPt.y = (screenPt.y - gMobileMenu.MAP_OFFSET_Y) / -gMobileMenu.NEW_MAP_SCALE;
}

void CRadar::TransformRealWorldPointToRadarSpace(CVector2D &radarPt, const CVector2D &worldPt)
{
    CVector2D temp;
    temp.x = worldPt.x - vec2DRadarOrigin.x;
    temp.y = worldPt.y - vec2DRadarOrigin.y;
    temp /= m_radarRange;

    radarPt.x = gTransformCos * temp.x + gTransformSin * temp.y;
    radarPt.y = -gTransformSin * temp.x + gTransformCos * temp.y;
}

void CRadar::TransformRadarPointToRealWorldSpace(CVector2D &worldPt, const CVector2D &radar)
{
    worldPt.x = gTransformCos * radar.x - gTransformSin * radar.y;
    worldPt.y = gTransformSin * radar.x + gTransformCos * radar.y;
    worldPt *= m_radarRange;

    worldPt.x += vec2DRadarOrigin.x;
    worldPt.y += vec2DRadarOrigin.y;
}

void CRadar::TransformRealWorldToTexCoordSpace(CVector2D &texCoord, const CVector2D &worldPt, int32 tileX, int32 tileY)
{
    texCoord.x = worldPt.x - (tileX * RADAR_TILE_SIZE - 3000.0f);
    texCoord.y = worldPt.y - ((RADAR_NUM_TILES - tileY) * RADAR_TILE_SIZE - 3000.0f);
    texCoord.y = -texCoord.y;
    texCoord /= 500.0f;
}

void CRadar::CalculateCachedSinCos()
{
    CVector OriginalFrontVect;
    float OriginalHeadingAngle = 0.0f;

    if (gMobileMenu.DisplayingMap)
    {
        gTransformSin = 0.0f;
        gTransformCos = 1.0f;
    }
    else if (TheCamera.GetLookDirection() != LOOKING_FORWARD)
    {
        if (TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_1STPERSON)
        {
            OriginalFrontVect = TheCamera.Cams[TheCamera.ActiveCam].CamTargetEntity->GetMatrix().GetForward();
            OriginalFrontVect.Normalise();
        }
        else
        {
            OriginalFrontVect = TheCamera.Cams[TheCamera.ActiveCam].CamTargetEntity->GetPosition() -
                                TheCamera.Cams[TheCamera.ActiveCam].SourceBeforeLookBehind;
        }

        if (TheCamera.GetLookDirection() == LOOKING_BEHIND)
        {
            OriginalFrontVect = TheCamera.Cams[TheCamera.ActiveCam].CamTargetEntity->GetMatrix().GetForward();
            OriginalFrontVect.Normalise();
        }

        OriginalHeadingAngle = CMaths::ATan2(-OriginalFrontVect.x, OriginalFrontVect.y);
        gTransformSin = CMaths::Sin(OriginalHeadingAngle);
        gTransformCos = CMaths::Cos(OriginalHeadingAngle);
        gTransformHeading = OriginalHeadingAngle;
    }
    else
    {
        gTransformHeading = TheCamera.GetHeading();
        gTransformSin = CMaths::Sin(gTransformHeading);
        gTransformCos = CMaths::Cos(gTransformHeading);
    }
}

int32 CRadar::SetCoordBlip(eBlipType BlpType, CVector vecPosition, UInt32 nColour, eBlipDisplay DispFlag,
                           Char *pScriptName)
{
    UInt32 Index = 0;
    // original bug (SetEntityBlip too): when every trace is in use, reads one past the last before testing the index
    while (ms_RadarTrace[Index].bTrackingBlip && Index < MAX_RADAR_TRACES)
        Index++;
    if (Index < MAX_RADAR_TRACES)
    {
        ms_RadarTrace[Index].BlipType = BlpType;
        ms_RadarTrace[Index].nColour = BLIP_COLOUR_DESTINATION;
        ms_RadarTrace[Index].bBright = true;
        ms_RadarTrace[Index].bTrackingBlip = true;
        ms_RadarTrace[Index].bShortRange = false;
        ms_RadarTrace[Index].bFriendly = false;
        ms_RadarTrace[Index].fBlipMarkerScale = 1.0f;
        ms_RadarTrace[Index].position = vecPosition;
        ms_RadarTrace[Index].PoolIndex = 0;
        ms_RadarTrace[Index].bBlipRemain = false;
        ms_RadarTrace[Index].bBlipFade = false;
        ms_RadarTrace[Index].nBlipScale = 1;
        ms_RadarTrace[Index].nBlipDisplayFlag = DispFlag;
        ms_RadarTrace[Index].nBlipSprite = RADAR_SPRITE_NONE;
        ms_RadarTrace[Index].nCoordBlipAppearance = COORD_BLIP_APPEARANCE_NORMAL;
        ms_RadarTrace[Index].pEntryExit = NULL;
        return GetNewUniqueBlipIndex(Index);
    }
    return -1;
}

int32 CRadar::SetShortRangeCoordBlip(eBlipType BlpType, CVector vecPosition, UInt32 nColour, eBlipDisplay DispFlag,
                                     Char *pScriptName)
{
    Int32 UniqueIndex, ActualIndex;

    UniqueIndex = SetCoordBlip(BlpType, vecPosition, nColour, DispFlag, pScriptName);
    if (UniqueIndex != -1)
    {
        ActualIndex = GetActualBlipArrayIndex(UniqueIndex);
        ms_RadarTrace[ActualIndex].bShortRange = true;
    }
    return UniqueIndex;
}

int32 CRadar::SetEntityBlip(eBlipType BlpType, Int32 IndexInPool, UInt32 nColour, eBlipDisplay DispFlag,
                            Char *pScriptName)
{
    UInt32 Index = 0;
    while (ms_RadarTrace[Index].bTrackingBlip && Index < MAX_RADAR_TRACES)
        Index++;
    if (Index < MAX_RADAR_TRACES)
    {
        ms_RadarTrace[Index].BlipType = BlpType;
        // the colour argument is ignored (SetCoordBlip's too): cars and peds get the threat colour (red, or blue when
        // friendly), everything else green
        if (BlpType == BLIPTYPE_CHAR || BlpType == BLIPTYPE_CAR)
            ms_RadarTrace[Index].nColour = BLIP_COLOUR_THREAT;
        else
            ms_RadarTrace[Index].nColour = BLIP_COLOUR_GREEN;
        ms_RadarTrace[Index].bBright = true;
        ms_RadarTrace[Index].bTrackingBlip = true;
        ms_RadarTrace[Index].bShortRange = false;
        ms_RadarTrace[Index].bFriendly = false;
        ms_RadarTrace[Index].bBlipRemain = false;
        ms_RadarTrace[Index].bBlipFade = false;
        ms_RadarTrace[Index].fBlipMarkerScale = 1.0f;
        ms_RadarTrace[Index].PoolIndex = IndexInPool;
        ms_RadarTrace[Index].nBlipScale = 1;
        ms_RadarTrace[Index].nBlipDisplayFlag = DispFlag;
        ms_RadarTrace[Index].nBlipSprite = RADAR_SPRITE_NONE;
        ms_RadarTrace[Index].nCoordBlipAppearance = COORD_BLIP_APPEARANCE_NORMAL;
        ms_RadarTrace[Index].pEntryExit = NULL;
        return GetNewUniqueBlipIndex(Index);
    }
    return -1;
}

void CRadar::ClearActualBlip(int32 ActualIndex)
{
    if (ActualIndex >= 0 && ActualIndex < MAX_RADAR_TRACES)
    {
        // unconfirmed: the original object has SetRadarMarkerState (empty) right after SetEntityBlip, so a function
        // defined between SetEntityBlip and ClearBlipForEntity calls it first: this one or SetEntityBlip
        SetRadarMarkerState(ActualIndex, false);
        ms_RadarTrace[ActualIndex].fBlipMarkerScale = 1.0f;
        ms_RadarTrace[ActualIndex].nBlipScale = 1;
        ms_RadarTrace[ActualIndex].pEntryExit = NULL;
        ms_RadarTrace[ActualIndex].nBlipSprite = RADAR_SPRITE_NONE;
        ms_RadarTrace[ActualIndex].bBright = true;
        ms_RadarTrace[ActualIndex].bTrackingBlip = false;
        ms_RadarTrace[ActualIndex].bShortRange = false;
        ms_RadarTrace[ActualIndex].bFriendly = false;
        ms_RadarTrace[ActualIndex].bBlipRemain = false;
        ms_RadarTrace[ActualIndex].bBlipFade = false;
        ms_RadarTrace[ActualIndex].nCoordBlipAppearance = COORD_BLIP_APPEARANCE_NORMAL;
        ms_RadarTrace[ActualIndex].nBlipDisplayFlag = BLIPDISPLAY_NEITHER;
        ms_RadarTrace[ActualIndex].BlipType = BLIPTYPE_UNUSED;
    }
}

void CRadar::ClearBlipForEntity(eBlipType BlpType, Int32 IndexInPool)
{
    for (UInt32 ActualIndex = 0; ActualIndex < MAX_RADAR_TRACES; ActualIndex++)
    {
        if (ms_RadarTrace[ActualIndex].BlipType == BlpType && ms_RadarTrace[ActualIndex].PoolIndex == IndexInPool)
            ClearActualBlip(ActualIndex);
    }
}

void CRadar::ClearBlip(int32 nIndex)
{
    int32 ActualIndex = GetActualBlipArrayIndex(nIndex);
    if (ActualIndex != -1)
        ClearActualBlip(ActualIndex);
}

void CRadar::ChangeBlipColour(int32 nIndex, UInt32 nNewColour)
{
    int32 ActualIndex = GetActualBlipArrayIndex(nIndex);
    if (ActualIndex != -1)
        ms_RadarTrace[ActualIndex].nColour = nNewColour;
}

bool8 CRadar::HasThisBlipBeenRevealed(int32 nIndex)
{
    // a short-range blip shows on the map once its zone is unlocked, or everywhere once 80 zones are revealed
    if (gMobileMenu.DisplayingMap && ms_RadarTrace[nIndex].bShortRange)
    {
        if (CTheZones::ZonesRevealed >= 80 || CTheZones::GetCurrentZoneLockedOrUnlocked(
                                                  ms_RadarTrace[nIndex].position.x, ms_RadarTrace[nIndex].position.y))
            return true;
        return false;
    }
    return true;
}

// Whether a blip sprite (nIndex) shows: all of them outside, only these inside an interior. force is unused
bool8 CRadar::DisplayThisBlip(int32 nIndex, int8 force)
{
    if (CGame::currArea == AREA_MAIN_MAP && FindPlayerPed(-1)->GetAreaCode() == AREA_MAIN_MAP)
        return true;

    switch (nIndex)
    {
    case RADAR_SPRITE_NONE:
    case RADAR_SPRITE_BORDER:
    case RADAR_SPRITE_CENTRE:
    case RADAR_SPRITE_MAP_HERE:
    case RADAR_SPRITE_NORTH:
    case RADAR_SPRITE_MAFIA:
    case RADAR_SPRITE_SCHOOL:
    case RADAR_SPRITE_WAYPOINT:
    case RADAR_SPRITE_TRIADS_CASINO:
    case RADAR_SPRITE_CASH:
        return true;
    default:
        return false;
    }
}

void CRadar::ChangeBlipBrightness(int32 nIndex, int32 OnOrOff)
{
    int32 ActualIndex = GetActualBlipArrayIndex(nIndex);
    if (ActualIndex != -1)
    {
        if (OnOrOff == 1)  // 1 dims the blip
            ms_RadarTrace[ActualIndex].bBright = false;
        else
            ms_RadarTrace[ActualIndex].bBright = true;
    }
}

void CRadar::ChangeBlipScale(int32 nIndex, int32 NewScale)
{
    int32 ActualIndex = GetActualBlipArrayIndex(nIndex);
    if (ActualIndex != -1)
    {
        if (gMobileMenu.DisplayingMap)
            NewScale = 1;
        ms_RadarTrace[ActualIndex].nBlipScale = NewScale;
    }
}

void CRadar::ChangeBlipDisplay(int32 nIndex, eBlipDisplay DispFlag)
{
    int32 ActualIndex = GetActualBlipArrayIndex(nIndex);
    if (ActualIndex != -1)
        ms_RadarTrace[ActualIndex].nBlipDisplayFlag = DispFlag;
}

void CRadar::SetupAirstripBlips()
{
    if (FindPlayerVehicle(-1, false) && FindPlayerVehicle(-1, false)->GetVehicleType() == VEHICLE_TYPE_PLANE &&
        FindPlayerVehicle(-1, false)->GetModelIndex() != MODEL_VORTEX)
    {
        if (FLASH_EVERY_N_FRAME(4))
        {
            float Distance[RADAR_AIRSTRIP_MAX];
            for (uint8 c = 0; c < RADAR_AIRSTRIP_MAX; c++)
            {
                Distance[c] =
                    CMaths::Sqrt((airstrip_table[c].pos_x - FindPlayerVehicle(-1, false)->GetPosition().x) *
                                     (airstrip_table[c].pos_x - FindPlayerVehicle(-1, false)->GetPosition().x) +
                                 (airstrip_table[c].pos_y - FindPlayerVehicle(-1, false)->GetPosition().y) *
                                     (airstrip_table[c].pos_y - FindPlayerVehicle(-1, false)->GetPosition().y));
            }

            uint8 Nearest;
            if (Distance[0] < Distance[1] && Distance[0] < Distance[2] && Distance[0] < Distance[3])
                Nearest = 0;
            else if (Distance[1] < Distance[0] && Distance[1] < Distance[2] && Distance[1] < Distance[3])
                Nearest = 1;
            else if (Distance[2] < Distance[0] && Distance[2] < Distance[1] && Distance[2] < Distance[3])
                Nearest = 2;
            else
                Nearest = 3;

            if (airstrip_location != Nearest && airstrip_blip)
            {
                ClearBlip(airstrip_blip);
                airstrip_blip = 0;
                airstrip_location = Nearest;
            }
        }

        if (airstrip_blip == 0)
        {
            airstrip_blip = SetCoordBlip(
                BLIPTYPE_AIRSTRIP,
                CVector(airstrip_table[airstrip_location].pos_x, airstrip_table[airstrip_location].pos_y, 0.0f), 0,
                BLIPDISPLAY_BLIPONLY, NULL);
        }
    }
    else if (airstrip_blip)
    {
        ClearBlip(airstrip_blip);
        airstrip_blip = 0;
    }
}

void CRadar::SetBlipSprite(int32 nIndex, int32 BlipSprite)
{
    int32 ActualIndex = GetActualBlipArrayIndex(nIndex);
    if (ActualIndex != -1)
        ms_RadarTrace[ActualIndex].nBlipSprite = BlipSprite;
}

void CRadar::SetBlipAlwaysDisplayInZoom(int32 nIndex, Bool8 bAlwaysDisplay)
{
    int32 ActualIndex = GetActualBlipArrayIndex(nIndex);
    if (ActualIndex != -1)
        ms_RadarTrace[ActualIndex].bBlipRemain = bAlwaysDisplay;
}

void CRadar::SetBlipFade(int32 nIndex, Bool8 bFade)
{
    int32 ActualIndex = GetActualBlipArrayIndex(nIndex);
    if (ActualIndex != -1)
        ms_RadarTrace[ActualIndex].bBlipFade = bFade;
}

void CRadar::SetCoordBlipAppearance(int32 nIndex, UInt8 Appearance)
{
    int32 ActualIndex = GetActualBlipArrayIndex(nIndex);
    if (ActualIndex != -1)
    {
        if (ms_RadarTrace[ActualIndex].BlipType == BLIPTYPE_COORDS && Appearance <= COORD_BLIP_APPEARANCE_ENEMY)
        {
            ms_RadarTrace[ActualIndex].nCoordBlipAppearance = Appearance;
        }
    }
}

void CRadar::SetBlipFriendly(int32 nIndex, Bool8 bBlipIsFriendly)
{
    int32 ActualIndex = GetActualBlipArrayIndex(nIndex);
    if (ActualIndex != -1)
        ms_RadarTrace[ActualIndex].bFriendly = bBlipIsFriendly;
}

void CRadar::SetBlipEntryExit(int32 nIndex, CEntryExit *pEntryExit)
{
    int32 ActualIndex = GetActualBlipArrayIndex(nIndex);
    if (ActualIndex != -1)
        ms_RadarTrace[ActualIndex].pEntryExit = pEntryExit;
}

void CRadar::ShowRadarTrace(float fXPos, float fYPos, UInt32 Size, UInt8 R, UInt8 G, UInt8 B, UInt8 A)
{
    if (gMobileMenu.DisplayingMap)
    {
        fXPos = HUD_MULT_Y * fXPos;
        fYPos = HUD_MULT_Y * fYPos;
        LimitToMap(&fXPos, &fYPos);
    }

    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, NULL);
    CSprite2d::DrawRect(CRect(fXPos - Size - 1.0f, fYPos - Size - 1.0f, fXPos + Size + 1.0f, fYPos + Size + 1.0f),
                        CRGBA(0, 0, 0, A));
    CSprite2d::DrawRect(CRect(fXPos - Size, fYPos - Size, fXPos + Size, fYPos + Size), CRGBA(R, G, B, A));
}

void CRadar::ShowRadarTraceWithHeight(float fXPos, float fYPos, UInt32 Size, UInt8 R, UInt8 G, UInt8 B, UInt8 A,
                                      uint8 h)
{
    if (gMobileMenu.DisplayingMap)
    {
        fXPos = HUD_MULT_Y * fXPos;
        fYPos = HUD_MULT_Y * fYPos;
        LimitToMap(&fXPos, &fYPos);
    }

    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, NULL);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);

    if (CWidget *pWidgetRadar = CTouchInterface::GetWidget(CTouchInterface::WIDGET_RADAR))
    {
        int Alpha = gMobileMenu.IsActive() ? 255 : pWidgetRadar->GetAlpha();
        A = Alpha / 255.0f * A;
    }

    if (CWidget *pWidgetRadar = CTouchInterface::GetWidget(CTouchInterface::WIDGET_RADAR))
    {
        float fScaleX = pWidgetRadar->GetScreenRect().Width() * 0.01f;
        float fScaleY = pWidgetRadar->GetScreenRect().Height() * 0.01f;

        switch (h)
        {
        case BLIP_HEIGHER_THAN_PLAYER:
            CSprite2d::Draw2DPolygon(fXPos + fScaleX * (Size + 3), fYPos + fScaleY * (Size + 2),
                                     fXPos - fScaleX * (Size + 3), fYPos + fScaleY * (Size + 2), fXPos,
                                     fYPos - fScaleY * (Size + 3), fXPos, fYPos - fScaleY * (Size + 3),
                                     CRGBA(0, 0, 0, A));
            CSprite2d::Draw2DPolygon(fXPos + fScaleX * (Size + 1), fYPos + fScaleY * (Size + 1),
                                     fXPos - fScaleX * (Size + 1), fYPos + fScaleY * (Size + 1), fXPos,
                                     fYPos - fScaleY * (Size + 1), fXPos, fYPos - fScaleY * (Size + 1),
                                     CRGBA(R, G, B, A));
            break;
        case BLIP_LOWER_THAN_PLAYER:
            CSprite2d::Draw2DPolygon(fXPos, fYPos + fScaleY * (Size + 3), fXPos, fYPos + fScaleY * (Size + 3),
                                     fXPos + fScaleX * (Size + 3), fYPos - fScaleY * (Size + 2),
                                     fXPos - fScaleX * (Size + 3), fYPos - fScaleY * (Size + 2), CRGBA(0, 0, 0, A));
            CSprite2d::Draw2DPolygon(fXPos, fYPos + fScaleY * (Size + 1), fXPos, fYPos + fScaleY * (Size + 1),
                                     fXPos + fScaleX * (Size + 1), fYPos - fScaleY * (Size + 1),
                                     fXPos - fScaleX * (Size + 1), fYPos - fScaleY * (Size + 1), CRGBA(R, G, B, A));
            break;
        case BLIP_LEVEL_TO_PLAYER:
            CSprite2d::DrawRect(CRect(fXPos - fScaleX * (Size + 1), fYPos - fScaleY * (Size + 1),
                                      fXPos + fScaleX * (Size + 1), fYPos + fScaleY * (Size + 1)),
                                CRGBA(0, 0, 0, A));
            CSprite2d::DrawRect(
                CRect(fXPos - fScaleX * Size, fYPos - fScaleY * Size, fXPos + fScaleX * Size, fYPos + fScaleY * Size),
                CRGBA(R, G, B, A));
            break;
        }
    }
}

void CRadar::ShowRadarMarker(CVector vecTargetPos, UInt32 nColour, float fScale)
{
    CVector TempVec1, TempVec2;

    TempVec1 = vecTargetPos + (fScale * 1.4f) * TheCamera.m_cameraMatrix.GetUp();
    TempVec2 = vecTargetPos + (fScale * 0.5f) * TheCamera.m_cameraMatrix.GetUp();
    CTheScripts::ScriptDebugLine3D(TempVec1.x, TempVec1.y, TempVec1.z, TempVec2.x, TempVec2.y, TempVec2.z, nColour,
                                   nColour);

    TempVec1 = vecTargetPos - (fScale * 1.4f) * TheCamera.m_cameraMatrix.GetUp();
    TempVec2 = vecTargetPos - (fScale * 0.5f) * TheCamera.m_cameraMatrix.GetUp();
    CTheScripts::ScriptDebugLine3D(TempVec1.x, TempVec1.y, TempVec1.z, TempVec2.x, TempVec2.y, TempVec2.z, nColour,
                                   nColour);

    TempVec1 = vecTargetPos + (fScale * 1.4f) * TheCamera.m_cameraMatrix.GetRight();
    TempVec2 = vecTargetPos + (fScale * 0.5f) * TheCamera.m_cameraMatrix.GetRight();
    CTheScripts::ScriptDebugLine3D(TempVec1.x, TempVec1.y, TempVec1.z, TempVec2.x, TempVec2.y, TempVec2.z, nColour,
                                   nColour);

    TempVec1 = vecTargetPos - (fScale * 1.4f) * TheCamera.m_cameraMatrix.GetRight();
    TempVec2 = vecTargetPos - (fScale * 0.5f) * TheCamera.m_cameraMatrix.GetRight();
    CTheScripts::ScriptDebugLine3D(TempVec1.x, TempVec1.y, TempVec1.z, TempVec2.x, TempVec2.y, TempVec2.z, nColour,
                                   nColour);
}

// A blip's colour: indices 0-8 pick a HUD colour (the dim one unless bBrightness, the threat colour red or blue by
// bFriend; 5 and 6 repeat red and blue); any other value already is an RGBA colour
UInt32 CRadar::GetRadarTraceColour(UInt32 nColourIndex, bool8 bBrightness, bool8 bFriend)
{
    switch (nColourIndex)
    {
    case BLIP_COLOUR_RED:
        return HudColour.GetIntColour(!bBrightness ? HUD_COLOUR_DARKRED : HUD_COLOUR_RED);
    case BLIP_COLOUR_GREEN:
        return HudColour.GetIntColour(!bBrightness ? HUD_COLOUR_DARKGREEN : HUD_COLOUR_GREEN);
    case BLIP_COLOUR_BLUE:
        return HudColour.GetIntColour(!bBrightness ? HUD_COLOUR_DARKBLUE_RADAR : HUD_COLOUR_LIGHTBLUE);
    case BLIP_COLOUR_WHITE:
        return HudColour.GetIntColour(!bBrightness ? HUD_COLOUR_GREY : HUD_COLOUR_WHITE);
    case BLIP_COLOUR_YELLOW:
        return HudColour.GetIntColour(!bBrightness ? HUD_COLOUR_YELLOW : HUD_COLOUR_LIGHTYELLOW);
    case 5:
        return HudColour.GetIntColour(!bBrightness ? HUD_COLOUR_DARKRED : HUD_COLOUR_RED);
    case 6:
        return HudColour.GetIntColour(!bBrightness ? HUD_COLOUR_DARKBLUE_RADAR : HUD_COLOUR_LIGHTBLUE);
    case BLIP_COLOUR_THREAT:
        if (!bFriend)
            return HudColour.GetIntColour(HUD_COLOUR_RED);
        else
            return HudColour.GetIntColour(HUD_COLOUR_DARKBLUE_RADAR);
    case BLIP_COLOUR_DESTINATION:
        return HudColour.GetIntColour(HUD_COLOUR_LIGHTYELLOW);
    default:
        return nColourIndex;
    }
}

// The original compiles to a bare return: only the three locals and an inlined CPool<CVehicle>::GetAt (line 2936) are
// left in its DWARF, so whatever used the entities is gone (unconfirmed: the switch's form and the other lookups)
void CRadar::SetRadarMarkerState(int32 ActualIndex, Bool8 NewState)
{
    CVehicle *pVehicle;
    CPed *pPed;
    CObject *pObj;

    switch (ms_RadarTrace[ActualIndex].BlipType)
    {
    case BLIPTYPE_CAR:
        pVehicle = CPools::GetVehiclePool().GetAt(ms_RadarTrace[ActualIndex].PoolIndex);
        break;
    case BLIPTYPE_CHAR:
        pPed = CPools::GetPedPool().GetAt(ms_RadarTrace[ActualIndex].PoolIndex);
        break;
    case BLIPTYPE_OBJECT:
        pObj = CPools::GetObjectPool().GetAt(ms_RadarTrace[ActualIndex].PoolIndex);
        break;
    }
}

void CRadar::DrawRotatingRadarSprite(CSprite2d *pSprite, float fXPos, float fYPos, float angle, float fScalingFactor,
                                     CRGBA colour)
{
    if (gMobileMenu.DisplayingMap)
    {
        fXPos = HUD_MULT_Y * fXPos;
        fYPos = HUD_MULT_Y * fYPos;
        LimitToMap(&fXPos, &fYPos);
    }

    // verts and temp are declared after the map block (DWARF lines 2992-2993, the block's `if` is at 2984), and
    // pWidgetRadar in the if's condition (its own lexical block; the test's column is the name's)
    CVector2D verts[4];
    CVector2D temp(0.0f, 1.0f);

    if (CWidget *pWidgetRadar = CTouchInterface::GetWidget(CTouchInterface::WIDGET_RADAR))
    {
        float fScale = pWidgetRadar->GetScreenRect().Width() * 0.1f * fScalingFactor;

        angle -= PI / 4.0f;
        for (int32 i = 0; i < 4; i++)
        {
            verts[i].x =
                fXPos + (CMaths::Cos(angle + i * HALFPI) * temp.x + CMaths::Sin(angle + i * HALFPI) * temp.y) * fScale;
            verts[i].y =
                fYPos + (-CMaths::Sin(angle + i * HALFPI) * temp.x + CMaths::Cos(angle + i * HALFPI) * temp.y) * fScale;
        }

        // the corners go to Draw in Z order (3, 2, 0, 1): the original passes the corner at angle + 3 * HALFPI first
        pSprite->Draw(verts[3].x, verts[3].y, verts[2].x, verts[2].y, verts[0].x, verts[0].y, verts[1].x, verts[1].y,
                      colour);
    }
}

void CRadar::DrawRadarSprite(UInt16 SpriteID, float fXPos, float fYPos, UInt8 Alpha)
{
    if (gMobileMenu.DisplayingMap)
    {
        fXPos = HUD_MULT_Y * fXPos;
        fYPos = HUD_MULT_Y * fYPos;
        LimitToMap(&fXPos, &fYPos);
    }

    if (CWidget *pWidgetRadar = CTouchInterface::GetWidget(CTouchInterface::WIDGET_RADAR))
    {
        if (DisplayThisBlip(SpriteID, -99))  // -99: DisplayThisBlip ignores force
        {
            float fScale = pWidgetRadar->GetScreenRect().Width() * 0.1f;
            RadarBlipSprites[SpriteID].Draw(CRect(fXPos - fScale, fYPos - fScale, fXPos + fScale, fYPos + fScale),
                                            CRGBA(255, 255, 255, Alpha));
            AddBlipToLegendList(false, SpriteID);
        }
    }
}

void CRadar::DrawYouAreHereSprite(float fXPos, float fYPos)
{
    uint32 SizeX, SizeY;
    uint32 HalfSizeX, HalfSizeY;

    static UInt32 LastFlash;
    static bool8 ToDisplayPlayer = true;

    if (ToDisplayPlayer)
    {
        if (GETTIMEINMILLISECONDS() - LastFlash > 500)
        {
            LastFlash = GETTIMEINMILLISECONDS();
            // a toggle, not `= false`: it keeps ToDisplayPlayer in .data with the value 1, as in the original (with
            // constant stores only, GlobalOpt shrinks it to an inverted flag in .bss); a toggle in the other branch
            // too doesn't match
            ToDisplayPlayer = !ToDisplayPlayer;
        }
    }
    else
    {
        if (GETTIMEINMILLISECONDS() - LastFlash > 200)
        {
            LastFlash = GETTIMEINMILLISECONDS();
            ToDisplayPlayer = true;
        }
    }

    if (ToDisplayPlayer)
    {
        float new_dir2 = FindPlayerHeading(0) + PI;
        float xa = fXPos + CMaths::Cos(new_dir2 + HALFPI) * 17.0f;
        float ya = fYPos - CMaths::Sin(new_dir2 + HALFPI) * 17.0f;
        DrawRotatingRadarSprite(&RadarBlipSprites[RADAR_SPRITE_MAP_HERE], xa, ya, new_dir2, 3.0f,
                                CRGBA(255, 255, 255, 255));
    }

    MapLegendList[MapLegendCounter] = RADAR_SPRITE_MAP_HERE;
    MapLegendCounter++;
}

// The radar map is RADAR_NUM_TILES x RADAR_NUM_TILES tiles of 500 units covering -3000 to 3000 on both axes; tile
// row 0 is the north edge (row 11 - y counted from the south). m_radarRect covers the 3 x 3 tiles around (x, y)
void CRadar::SetupRadarRect(int32 x, int32 y)
{
    int32 tx, ty;

    tx = x;
    ty = 11 - y;

    m_radarRect.left = (tx - 1) * RADAR_TILE_SIZE - RADAR_MAP_HALF_SIZE;
    m_radarRect.right = (tx + 2) * RADAR_TILE_SIZE - RADAR_MAP_HALF_SIZE;
    m_radarRect.bottom = (ty - 1) * RADAR_TILE_SIZE - RADAR_MAP_HALF_SIZE;
    m_radarRect.top = (ty + 2) * RADAR_TILE_SIZE - RADAR_MAP_HALF_SIZE;
}

bool ClipRadarTileCoords(int32 &x, int32 &y)
{
    bool bOffMap = false;
    if (x < 0)
    {
        x = 0;
        bOffMap = true;
    }
    else if (x > 11)
    {
        x = 11;
        bOffMap = true;
    }
    if (y < 0)
    {
        y = 0;
        bOffMap = true;
    }
    else if (y > 11)
    {
        y = 11;
        bOffMap = true;
    }
    return bOffMap;
}

void CRadar::RequestMapSection(int32 x, int32 y)
{
    if (!ClipRadarTileCoords(x, y))
    {
        int32 tex = x + y * RADAR_NUM_TILES;
        if (gRadarTextures[tex] == NULL)
        {
            TextureDatabaseRuntime::Register(TextureDatabaseRuntime::GetDatabase("gta3"));
            char name[32];
            snprintf(name, 32, "radar%02d", tex);
            gRadarTextures[tex] = TextureDatabaseRuntime::GetTexture(name);
            gRadarTextures[tex]->refCount++;
        }
    }
}

void CRadar::RemoveMapSection(int32 x, int32 y)
{
    if (x < 0 || x > 11 || y < 0 || y > 11)
        return;

    int32 tex = x + y * RADAR_NUM_TILES;
    if (gRadarTextures[tex])
    {
        RwTextureDestroy(gRadarTextures[tex]);
        gRadarTextures[tex] = NULL;
    }
}

void CRadar::RemoveRadarSections()
{
    for (int32 i = 0; i < RADAR_NUM_TILES; i++)
        for (int32 j = 0; j < RADAR_NUM_TILES; j++)
            RemoveMapSection(i, j);
}

void CRadar::StreamRadarSections(int32 x, int32 y)
{
    // keeps the 3 x 3 tiles around (x, y) loaded and frees the others
    for (int32 i = 0; i < RADAR_NUM_TILES; i++)
    {
        for (int32 j = 0; j < RADAR_NUM_TILES; j++)
        {
            if (i < x - 1 || i > x + 1 || j < y - 1 || j > y + 1)
                RemoveMapSection(i, j);
            else
                RequestMapSection(i, j);
        }
    }
}

bool IsPointInsideRadar(const CVector2D &pt)
{
    if (pt.x < -1 || pt.x > 1)
        return false;
    if (pt.y < -1 || pt.y > 1)
        return false;
    return true;
}

void GetTextureCorners(int32 x, int32 y, CVector2D *pVerts)
{
    int32 tx, ty;

    tx = x;
    ty = 11 - y;

    // the far corners as (t + 1) * 500 - 3000: lines 3298 and 3301 have their code at the `*` (column 23, four
    // columns after line 3296's `tx * 500`)
    pVerts[0].x = tx * RADAR_TILE_SIZE - RADAR_MAP_HALF_SIZE;
    pVerts[0].y = ty * RADAR_TILE_SIZE - RADAR_MAP_HALF_SIZE;
    pVerts[1].x = (tx + 1) * RADAR_TILE_SIZE - RADAR_MAP_HALF_SIZE;
    pVerts[1].y = ty * RADAR_TILE_SIZE - RADAR_MAP_HALF_SIZE;
    pVerts[2].x = (tx + 1) * RADAR_TILE_SIZE - RADAR_MAP_HALF_SIZE;
    pVerts[2].y = (ty + 1) * RADAR_TILE_SIZE - RADAR_MAP_HALF_SIZE;
    pVerts[3].x = tx * RADAR_TILE_SIZE - RADAR_MAP_HALF_SIZE;
    pVerts[3].y = (ty + 1) * RADAR_TILE_SIZE - RADAR_MAP_HALF_SIZE;
}

// the radar box's edge a line leaves it by (LineRadarBoxCollision)
enum
{
    NO_CLIP = -1,
    CLIP_DOWN,
    CLIP_RIGHT,
    CLIP_UP,
    CLIP_LEFT,
};

int32 LineRadarBoxCollision(CVector2D &result, const CVector2D &start, const CVector2D &end)
{
    CVector vecFinalPosition;
    CVector vecFinalNormal;
    float fFinalRatio = 1.0f;
    int32 rt = NO_CLIP;

    float fDistance1 = -1.0f - start.x;
    float fDistance2 = -1.0f - end.x;
    if (fDistance1 * fDistance2 < 0.0f)
    {
        float fRatio = fDistance1 / (fDistance1 - fDistance2);
        float y = (end.y - start.y) * fRatio + start.y;
        if ((y >= -1.0f) && (y <= 1.0f) && (fRatio <= fFinalRatio))
        {
            // the CVector2D call line puts the result third in the block; the order of the first two is unconfirmed
            fFinalRatio = fRatio;
            rt = CLIP_LEFT;
            result = CVector2D(-1.0f, y);
        }
    }
    fDistance1 = start.x + -1.0f;
    fDistance2 = end.x + -1.0f;
    if (fDistance1 * fDistance2 < 0.0f)
    {
        float fRatio = fDistance1 / (fDistance1 - fDistance2);
        float y = (end.y - start.y) * fRatio + start.y;
        if ((y >= -1.0f) && (y <= 1.0f) && (fRatio <= fFinalRatio))
        {
            fFinalRatio = fRatio;
            rt = CLIP_RIGHT;
            result = CVector2D(1.0f, y);
        }
    }
    fDistance1 = -1.0f - start.y;
    fDistance2 = -1.0f - end.y;
    if (fDistance1 * fDistance2 < 0.0f)
    {
        float fRatio = fDistance1 / (fDistance1 - fDistance2);
        float x = (end.x - start.x) * fRatio + start.x;
        if ((x >= -1.0f) && (x <= 1.0f) && (fRatio <= fFinalRatio))
        {
            fFinalRatio = fRatio;
            rt = CLIP_DOWN;
            result = CVector2D(x, -1.0f);
        }
    }
    fDistance1 = start.y + -1.0f;
    fDistance2 = end.y + -1.0f;
    if (fDistance1 * fDistance2 < 0.0f)
    {
        float fRatio = fDistance1 / (fDistance1 - fDistance2);
        float x = (end.x - start.x) * fRatio + start.x;
        if ((x >= -1.0f) && (x <= 1.0f) && (fRatio <= fFinalRatio))
        {
            fFinalRatio = fRatio;
            rt = CLIP_UP;
            result = CVector2D(x, 1.0f);
        }
    }

    return rt;
}

int32 CRadar::ClipRadarPoly(CVector2D *pClipVerts, const CVector2D *pVerts)
{
    int32 i, j;
    int32 before, after;
    int32 num = 0;
    bool bInsideRadar[4];
    int32 prevClip = NO_CLIP, beforeClip, afterClip;
    CVector2D radarCorners[4] = {CVector2D(1.0f, -1.0f), CVector2D(1.0f, 1.0f), CVector2D(-1.0f, 1.0f),
                                 CVector2D(-1.0f, -1.0f)};

    for (i = 0; i < 4; i++)
        bInsideRadar[i] = IsPointInsideRadar(pVerts[i]);

    for (i = 0; i < 4; i++)
    {
        if (bInsideRadar[i])
        {
            pClipVerts[num++] = pVerts[i];
        }
        else
        {
            before = (i + 3) & 3;
            after = (i + 1) & 3;
            beforeClip = LineRadarBoxCollision(pClipVerts[num], pVerts[i], pVerts[before]);
            if (beforeClip != NO_CLIP)
            {
                prevClip = beforeClip;
                num++;
            }
            afterClip = LineRadarBoxCollision(pClipVerts[num], pVerts[i], pVerts[after]);
            if (afterClip != NO_CLIP)
            {
                if (beforeClip == NO_CLIP)
                {
                    CVector2D temp;
                    if (prevClip == NO_CLIP)
                    {
                        for (j = 3; j >= i; j--)
                        {
                            before = j == 0 ? 3 : j - 1;
                            prevClip = LineRadarBoxCollision(temp, pVerts[j], pVerts[before]);
                            if (prevClip != NO_CLIP)
                                break;
                        }
                    }
                    temp = pClipVerts[num];
                    for (j = prevClip; j != afterClip; j = (j + 1) & 3)
                        pClipVerts[num++] = radarCorners[j];
                    pClipVerts[num] = temp;
                }
                num++;
            }
        }
    }

    if (num == 0)
    {
        float a1 = (pVerts[0].y - pVerts[1].y) / (pVerts[0].x - pVerts[1].x);
        float a2 = (pVerts[0].y - pVerts[3].y) / (pVerts[0].x - pVerts[3].x);
        if ((pVerts[0].x * a1 - pVerts[0].y) * (a1 * pVerts[3].x - pVerts[3].y) < 0.0f &&
            (pVerts[0].x * a2 - pVerts[0].y) * (pVerts[1].x * a2 - pVerts[1].y) < 0.0f)
        {
            for (i = 0; i < 4; i++)
                pClipVerts[num++] = radarCorners[i];
        }
    }

    return num;
}

void CRadar::DrawRadarSection(int32 x, int32 y, int nWidgetAlpha)
{
    CVector2D pt[8];
    GetTextureCorners(x, y, pt);

    Int32 xTemp = x;
    Int32 yTemp = y;
    bool bOffMap = ClipRadarTileCoords(xTemp, yTemp);

    RwTexture *pTexture = NULL;
    if (!bOffMap && !CTheScripts::bPlayerIsOffTheMap)
    {
        int32 tex = x + y * RADAR_NUM_TILES;
        pTexture = gRadarTextures[tex];
        if (pTexture == NULL)
            return;
    }

    CVector2D rd[4];
    for (int32 i = 0; i < 4; i++)
        TransformRealWorldPointToRadarSpace(rd[i], pt[i]);

    CVector2D cliprd[8];
    int32 num = ClipRadarPoly(cliprd, rd);
    if (num == 0)
        return;

    CVector2D tc[8];
    CVector2D sc[8];
    for (int32 i = 0; i < num; i++)
    {
        TransformRadarPointToRealWorldSpace(pt[i], cliprd[i]);
        TransformRealWorldToTexCoordSpace(tc[i], pt[i], x, y);
        TransformRadarPointToScreenSpace(sc[i], cliprd[i]);
    }

    if (bOffMap)
    {
        RwRenderStateSet(rwRENDERSTATETEXTURERASTER, NULL);
        CSprite2d::SetVertices(num, (float *)sc, (float *)tc, CRGBA(111, 137, 170, nWidgetAlpha));
    }
    else if (CTheScripts::bPlayerIsOffTheMap)
    {
        RwRenderStateSet(rwRENDERSTATETEXTURERASTER, NULL);
        CSprite2d::SetVertices(num, (float *)sc, (float *)tc, CRGBA(204, 204, 204, nWidgetAlpha));
    }
    else
    {
        RwRenderStateSet(rwRENDERSTATETEXTURERASTER, RwTextureGetRaster(pTexture));
        CSprite2d::SetVertices(num, (float *)sc, (float *)tc, CRGBA(255, 255, 255, nWidgetAlpha));
    }

    if (num >= 3)
        RwIm2DRenderIndexedPrimitive_BUGFIX(rwPRIMTYPETRILIST, CSprite2d::maVertices, 8, fanIndices, (num - 2) * 3);
}

void CRadar::DrawRadarSectionMap(int32 x, int32 y, CRect Pos, float opacity)
{
    int32 tex;
    RwTexDictionary *pTxd;
    RwTexture *pTexture;

    Int32 xTemp = x;
    Int32 yTemp = y;
    if (!ClipRadarTileCoords(xTemp, yTemp))
    {
        tex = x + y * RADAR_NUM_TILES;
        pTexture = gRadarTextures[tex];
        if (pTexture)
        {
            RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);
            RwRenderStateSet(rwRENDERSTATETEXTURERASTER, RwTextureGetRaster(pTexture));
            CSprite2d::SetVertices(Pos, CRGBA(255, 255, 255, opacity * 255.0f), CRGBA(255, 255, 255, opacity * 255.0f),
                                   CRGBA(255, 255, 255, opacity * 255.0f), CRGBA(255, 255, 255, opacity * 255.0f));
            RwIm2DRenderPrimitive_BUGFIX(rwPRIMTYPETRISTRIP, CSprite2d::maVertices, 4);
        }
    }
}

void CRadar::DrawAreaOnRadar(const CRect &rect, const CRGBA &rgba, bool bFullMap)
{
    CVector2D pt[8];
    CVector2D tc[8];
    CVector2D sc[8];
    CVector2D cliprd[8];
    CVector2D rd[4];
    int32 i, num;

    if (!bFullMap && !rect.DoesIntersect(m_radarRect))
        return;

    pt[0].x = rect.left;
    pt[0].y = rect.bottom;
    pt[1].x = rect.right;
    pt[1].y = rect.bottom;
    pt[2].x = rect.right;
    pt[2].y = rect.top;
    pt[3].x = rect.left;
    pt[3].y = rect.top;

    for (i = 0; i < 4; i++)
        TransformRealWorldPointToRadarSpace(rd[i], pt[i]);

    num = ClipRadarPoly(cliprd, rd);
    if (num == 0)
        return;

    for (i = 0; i < num; i++)
    {
        TransformRadarPointToRealWorldSpace(pt[i], cliprd[i]);
        TransformRadarPointToScreenSpace(sc[i], cliprd[i]);
        if (gMobileMenu.DisplayingMap)
        {
            sc[i].x *= HUD_MULT_Y;
            tc[i].x *= HUD_MULT_Y;
            sc[i].y *= HUD_MULT_Y;
            tc[i].y *= HUD_MULT_Y;
        }
    }

    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, NULL);
    CSprite2d::SetVertices(num, (float *)sc, (float *)tc, rgba);
    if (num >= 3)
        RwIm2DRenderIndexedPrimitive_BUGFIX(rwPRIMTYPETRILIST, CSprite2d::maVertices, 8, fanIndices, (num - 2) * 3);
}

void CRadar::DrawRadarGangOverlay(bool bFullMap)
{
    static CRect rect;

#ifdef SAMP_BUILD
    SampHook_OnRenderRadarGangOverlay(bFullMap);
#endif

    if (!CGangWars::bGangWarsActive)
        return;

    if (!gMobileMenu.IsActive())
    {
        CWidget *pWidgetRadar = CTouchInterface::GetWidget(CTouchInterface::WIDGET_RADAR);
        if (pWidgetRadar && pWidgetRadar->GetAlpha() == 0)
            return;
    }

    for (Int32 C = 0; C < CTheZones::TotalNumberOfNavigationZones; C++)
    {
        UInt16 ZoneInfoI = CTheZones::NavigationZoneArray[C].ZoneInfoIndex;
        if (ZoneInfoI)
        {
            if (CTheZones::ZoneInfoArray[ZoneInfoI].RadarMode != RADARMODE_OFF &&
                CGangWars::CanPlayerStartAGangWarHere(&CTheZones::ZoneInfoArray[ZoneInfoI]))
            {
                rect.left = CTheZones::NavigationZoneArray[C].x1;
                rect.right = CTheZones::NavigationZoneArray[C].x2;
                rect.top = CTheZones::NavigationZoneArray[C].y2;
                rect.bottom = CTheZones::NavigationZoneArray[C].y1;

                switch (CTheZones::ZoneInfoArray[ZoneInfoI].RadarMode)
                {
                case RADARMODE_ON:
                    DrawAreaOnRadar(rect,
                                    CRGBA(CTheZones::ZoneInfoArray[ZoneInfoI].RadarRed,
                                          CTheZones::ZoneInfoArray[ZoneInfoI].RadarGreen,
                                          CTheZones::ZoneInfoArray[ZoneInfoI].RadarBlue,
                                          CTheZones::ZoneInfoArray[ZoneInfoI].RadarAlpha),
                                    bFullMap);
                    break;
                case RADARMODE_FLASHING:
                {
                    // FlashingAlpha is declared on line 3795 and set from the Sin on 3800; the time has no local (the
                    // DWARF has none) and the original selects the counter's address and loads it once at 3797:24
                    // (a macro's column). A ternary there selects the other way round; this if/else matches
                    // (unconfirmed)
                    UInt8 FlashingAlpha;
                    if (gMobileMenu.DisplayingMap)
                        FlashingAlpha =
                            CTheZones::ZoneInfoArray[ZoneInfoI].RadarAlpha *
                            (CMaths::Sin((CTimer::m_snTimeInMillisecondsPauseMode & 1023) * (TWOPI / 1024.0f)) * 0.5f +
                             0.5f);
                    else
                        FlashingAlpha =
                            CTheZones::ZoneInfoArray[ZoneInfoI].RadarAlpha *
                            (CMaths::Sin((CTimer::m_snTimeInMilliseconds & 1023) * (TWOPI / 1024.0f)) * 0.5f + 0.5f);
                    DrawAreaOnRadar(rect,
                                    CRGBA(CTheZones::ZoneInfoArray[ZoneInfoI].RadarRed,
                                          CTheZones::ZoneInfoArray[ZoneInfoI].RadarGreen,
                                          CTheZones::ZoneInfoArray[ZoneInfoI].RadarBlue, FlashingAlpha),
                                    bFullMap);
                    break;
                }
                }
            }
        }
    }
}

void CRadar::DrawRadarMask()
{
    CVector2D radarCorners[4] = {CVector2D(-1.0f, 1.0f), CVector2D(1.0f, 1.0f), CVector2D(1.0f, -1.0f),
                                 CVector2D(-1.0f, -1.0f)};
    CVector2D screenPt[8];
    CVector2D radarPt;
    int32 i, j;

    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, NULL);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEFOGENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATETEXTUREFILTER, (void *)rwFILTERLINEAR);
    RwRenderStateSet(rwRENDERSTATESHADEMODE, (void *)rwSHADEMODEFLAT);
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATEALPHATESTFUNCTION, (void *)rwALPHATESTFUNCTIONALWAYS);

    for (i = 0; i < 4; i++)
        TransformRadarPointToScreenSpace(screenPt[i], radarCorners[i]);

    CSprite2d::SetMaskVertices(4, (float *)screenPt, RwIm2DGetFarScreenZ());
    RwIm2DRenderIndexedPrimitive_BUGFIX(rwPRIMTYPETRILIST, CSprite2d::maVertices, 4, fanIndices, 6);

    for (i = 0; i < 4; i++)
    {
        radarPt = radarCorners[i];
        TransformRadarPointToScreenSpace(screenPt[0], radarPt);
        for (j = 0; j < 7; j++)
        {
            radarPt.x = CMaths::Cos(j * HALFPI / 6.0f) * radarCorners[i].x;
            radarPt.y = CMaths::Sin(j * HALFPI / 6.0f) * radarCorners[i].y;
            TransformRadarPointToScreenSpace(screenPt[j + 1], radarPt);
        }
        CSprite2d::SetMaskVertices(8, (float *)screenPt, CSprite2d::NearScreenZ);
        RwIm2DRenderIndexedPrimitive_BUGFIX(rwPRIMTYPETRILIST, CSprite2d::maVertices, 8, fanIndices, 18);
    }

    RwRenderStateSet(rwRENDERSTATEALPHATESTFUNCTION, (void *)rwALPHATESTFUNCTIONGREATER);
}

void CRadar::DrawRadarMap()
{
    DrawRadarMask();

    CVector2D posn;
    posn.x = vec2DRadarOrigin.x + 3000.0f;
    posn.y = vec2DRadarOrigin.y + 3000.0f;

    int32 tileX = CMaths::Floor(posn.x / 500.0f);
    int32 tileY = CMaths::Ceil(11.0f - posn.y / 500.0f);

    SetupRadarRect(tileX, tileY);
    StreamRadarSections(tileX, tileY);

    RwRenderStateSet(rwRENDERSTATEFOGENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
    RwRenderStateSet(rwRENDERSTATETEXTUREFILTER, (void *)rwFILTERLINEAR);
    RwRenderStateSet(rwRENDERSTATESHADEMODE, (void *)rwSHADEMODEFLAT);
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATETEXTUREADDRESS, (void *)rwTEXTUREADDRESSCLAMP);
    RwRenderStateSet(rwRENDERSTATETEXTUREPERSPECTIVE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);

    if (CWidget *pWidgetRadar = CTouchInterface::GetWidget(CTouchInterface::WIDGET_RADAR))
    {
        int nAlpha = gMobileMenu.IsActive() ? 255 : pWidgetRadar->GetAlpha();

        DrawRadarSection(tileX - 1, tileY - 1, nAlpha);
        DrawRadarSection(tileX, tileY - 1, nAlpha);
        DrawRadarSection(tileX + 1, tileY - 1, nAlpha);
        DrawRadarSection(tileX - 1, tileY, nAlpha);
        DrawRadarSection(tileX, tileY, nAlpha);
        DrawRadarSection(tileX + 1, tileY, nAlpha);
        DrawRadarSection(tileX - 1, tileY + 1, nAlpha);
        DrawRadarSection(tileX, tileY + 1, nAlpha);
        DrawRadarSection(tileX + 1, tileY + 1, nAlpha);

        DrawRadarGangOverlay(false);

        if (FindPlayerVehicle(-1, false) && FindPlayerVehicle(-1, false)->GetVehicleType() == VEHICLE_TYPE_PLANE &&
            FindPlayerVehicle(-1, false)->GetModelIndex() != MODEL_VORTEX)
        {
            CVector vec2Pheight = FindPlayerCentreOfWorldForMap(0);

            float tempSin = gTransformSin;
            float tempCos = gTransformCos;
            gTransformSin = CMaths::Sin(PI);
            gTransformCos = CMaths::Cos(PI);

            float horizon = CMaths::ATan2(-FindPlayerVehicle(-1, false)->GetMatrix().GetForward().z,
                                          FindPlayerVehicle(-1, false)->GetMatrix().GetUp().z) *
                            -180.0f / PI * 2.0f;

            DrawAreaOnRadar(CRect(vec2Pheight.x - 1000.0f, vec2Pheight.y + horizon, vec2Pheight.x + 1000.0f,
                                  vec2Pheight.y + 2000.0f),
                            CRGBA(20, 175, 20, nAlpha * 0.8f), false);

            gTransformSin = tempSin;
            gTransformCos = tempCos;
        }
    }

    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)FALSE);
}

void CRadar::StreamRadarSections(const CVector &posn)
{
    int32 tileX = CMaths::Floor((posn.x + 3000.0f) / 500.0f);
    int32 tileY = CMaths::Ceil(11.0f - (posn.y + 3000.0f) / 500.0f);
    if (!CStreaming::IsStreamingDisabled())
        StreamRadarSections(tileX, tileY);
}
