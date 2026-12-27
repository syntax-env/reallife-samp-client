#include "MobileMenuMap.h"
#include <math.h>
#include "Frontend.h"
#include "HID.h"
#include "MobileMenu.h"
#include "Radar.h"
#include "TouchInterface.h"
#include "WidgetMap.h"
#include "../Audio/AudioEngine.h"
#include "../Audio/PC/GameAudioEvents.h"
#include "../Control/script.h"
#include "../Core/Timer.h"
#include "../Core/user.h"
#include "../Core/zones.h"
#include "../Maths/Rect.h"
#include "../Maths/Vector.h"
#include "../Maths/Vector2D.h"
#include "../Renderer/color.h"
#include "../Renderer/font.h"
#include "../Renderer/sprite2d.h"
#include "../Text/text.h"
#include "../skeleton/skeleton.h"
#include "../../OSWrapper/OS_BASE/LIB/LIBInput.h"
#include "../../OSWrapper/OS_BASE/OS/OSTime.h"
#include "../../RWMBR/SDK/gl2toes2/emuinternal.h"
#include "../../RWMBR/SDK/src/plcore/baimmedi.h"
#include "../../RWMBR/SDK/src/texdb/batexdb.h"

// defined in MobileMenu.cpp
extern int lastDevice;
extern float mapModeOpacity;
bool UpHeld();
bool DownHeld();
bool LeftHeld();
bool RightHeld();
bool ScrollUpHeld();
bool ScrollDownHeld();
bool ScrollLeftHeld();
bool ScrollRightHeld();

float mapScroll;

bool IsWideScreen()
{
    bool wideScreen = false;
    if (SCREEN_WIDTH / SCREEN_HEIGHT > 1.8f)
        wideScreen = true;
    return wideScreen;
}

inline float StretchX(float x)
{
    return x / DEFAULT_HUD_HEIGHT * RsGlobal.screenHeight;
}

inline float StretchY(float y)
{
    return y / DEFAULT_HUD_HEIGHT * RsGlobal.screenHeight;
}

void UpdateMapArea(bool bForceTouch)
{
    int nX = 0, nY = 0;

    if (CHID::GetInputType() == HID_INPUT_TYPE_JOYPAD && !bForceTouch)
    {
        nX = RsGlobal.screenWidth / 2;
        nY = RsGlobal.screenHeight / 2;
    }
    else
        LIB_PointerGetCoordinates(lastDevice, &nX, &nY, NULL);

    CVector2D vTouch(nX * DEFAULT_HUD_HEIGHT / RsGlobal.screenHeight, nY * DEFAULT_HUD_HEIGHT / RsGlobal.screenHeight);

    CVector2D vRadar;
    CRadar::TransformScreenSpaceToRadarPoint(vTouch, vRadar);

    CVector2D vWorld;
    CRadar::TransformRadarPointToRealWorldSpace(vWorld, vRadar);

    gMobileMenu.MAP_AREA_X = vWorld.x, gMobileMenu.MAP_AREA_Y = vWorld.y;
}

void CalculateMapLimits(float *pTop, float *pBottom, float *pLeft, float *pRight)
{
    *pTop = gMobileMenu.MAP_OFFSET_Y - gMobileMenu.NEW_MAP_SCALE;
    *pBottom = gMobileMenu.MAP_OFFSET_Y + gMobileMenu.NEW_MAP_SCALE;
    *pLeft = gMobileMenu.MAP_OFFSET_X - gMobileMenu.NEW_MAP_SCALE;
    if (IsWideScreen())
        *pRight = gMobileMenu.MAP_OFFSET_X + gMobileMenu.NEW_MAP_SCALE;
    else
        *pRight = gMobileMenu.MAP_OFFSET_X + gMobileMenu.NEW_MAP_SCALE * RsGlobal.screenWidth / RsGlobal.screenHeight;
}

bool ProcessMapTeleport(bool bClicked, float fElapsedTime)
{
    return false;
}

void PlaceRedMarker(bool bClicked)
{
    if ((bClicked || CHID::IsReleased(HID_MAPPING_WAYPOINT_BLIP)) && !CTheScripts::HideAllFrontEndMapBlips &&
        !CTheScripts::bPlayerIsOffTheMap)
    {
        if (gMobileMenu.waypoint_blip)
        {
            AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_BACK, 0.0f, 1.0f);
            CRadar::ClearBlip(gMobileMenu.waypoint_blip);
            gMobileMenu.waypoint_blip = 0;
        }
        else
        {
            AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_SELECT, 0.0f, 1.0f);
            gMobileMenu.waypoint_blip =
                CRadar::SetCoordBlip(BLIPTYPE_COORDS, CVector(gMobileMenu.MAP_AREA_X, gMobileMenu.MAP_AREA_Y, 0.0f), 0,
                                     BLIPDISPLAY_BLIPONLY, (Char *)"CODEWAY");
            CRadar::SetBlipSprite(gMobileMenu.waypoint_blip, RADAR_SPRITE_WAYPOINT);
        }
    }
}

void Menu_MapUpdate(float deltaTime);

void Menu_MapInitPause()
{
    float map_limit_top;
    float map_limit_bottom;
    float map_limit_left;
    float map_limit_right;
    CalculateMapLimits(&map_limit_top, &map_limit_bottom, &map_limit_left, &map_limit_right);

    if (map_limit_left > 0.0f)
        gMobileMenu.MAP_OFFSET_X -= map_limit_left;
    if (map_limit_right < DEFAULT_HUD_WIDTH)
        gMobileMenu.MAP_OFFSET_X += DEFAULT_HUD_WIDTH - map_limit_right;

    if (map_limit_top > 0.0f)
        gMobileMenu.MAP_OFFSET_Y -= map_limit_top;
    if (map_limit_bottom < DEFAULT_HUD_HEIGHT)
        gMobileMenu.MAP_OFFSET_Y += DEFAULT_HUD_HEIGHT - map_limit_bottom;

    CRadar::SetMapCentreToPlayerCoords();

    Menu_MapUpdate(0.0f);
}

void Menu_MapRender()
{
    gMobileMenu.DisplayingMap = true;

    CRadar::InitFrontEndMap();

    float SECTION_SCALE = gMobileMenu.NEW_MAP_SCALE / 6.0f;
    float SECTION_BLANK_SCALE = gMobileMenu.NEW_MAP_SCALE / 5.0f;

    int max_n = 0;
    int max_s = RsGlobal.screenHeight;
    int max_w = 0;
    int max_e = RsGlobal.screenWidth;

    {
        CWidgetMap *pWidgetMap = (CWidgetMap *)CTouchInterface::GetWidget(CTouchInterface::WIDGET_MAP);
        if (pWidgetMap)
            pWidgetMap->SetScreenRect(CRect(max_w, max_n, max_e, max_s));
    }

    int32 i, j;

    float xxx = StretchX(gMobileMenu.MAP_OFFSET_X - gMobileMenu.NEW_MAP_SCALE);
    float yyy = StretchY(gMobileMenu.MAP_OFFSET_Y - gMobileMenu.NEW_MAP_SCALE);

    bool8 status;
    uint32 MapTimeUpdater;

    CSprite2d::DrawRect(CRect(0.0f, 0.0f, RsGlobal.screenWidth, RsGlobal.screenHeight), CRGBA(0, 0, 0, 255));

    // First a brightness mask in the frame buffer: the visited zones (a 10x10 grid over the map) white with soft
    // borders, then times 0x60 plus 0xa0, which leaves them white and the rest at 0xa0. The sea and the map's sections
    // are then drawn multiplied by it, so unvisited zones show darker.
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDONE);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDONE);
    emu_glEnable(0xbe2);  // GL_BLEND

    for (i = 0; i < 10; i++)
    {
        for (j = 0; j < 10; j++)
        {
            CRGBA disc(255, 255, 255, 255);
            CRGBA zero(0, 0, 0, 255);

            float x1 = xxx + StretchX(SECTION_BLANK_SCALE) * i;
            float x2 = xxx + StretchX(SECTION_BLANK_SCALE) * (i + 1);
            float y1 = yyy + StretchY(SECTION_BLANK_SCALE) * j;
            float y2 = yyy + StretchY(SECTION_BLANK_SCALE) * (j + 1);

            if (CTheZones::ZonesVisited[i][j])
            {
                float borderSize = StretchX(SECTION_BLANK_SCALE) * 0.125f;
                CSprite2d::DrawRect(CRect(x1, y1, x2, y2), disc);

                CSprite2d::DrawRect(CRect(x1 - borderSize, y1 - borderSize, x1, y1), zero, disc, zero, zero);
                CSprite2d::DrawRect(CRect(x1, y1 - borderSize, x2, y1), disc, disc, zero, zero);
                CSprite2d::DrawRect(CRect(x2 + borderSize, y1 - borderSize, x2, y1), zero, disc, zero, zero);

                CSprite2d::DrawRect(CRect(x1 - borderSize, y1, x1, y2), zero, disc, zero, disc);
                CSprite2d::DrawRect(CRect(x2, y1, x2 + borderSize, y2), disc, zero, disc, zero);

                CSprite2d::DrawRect(CRect(x1, y2, x1 - borderSize, y2 + borderSize), zero, zero, disc, zero);
                CSprite2d::DrawRect(CRect(x1, y2, x2, y2 + borderSize), zero, zero, disc, disc);
                CSprite2d::DrawRect(CRect(x2, y2, x2 + borderSize, y2 + borderSize), zero, zero, disc, zero);
            }
        }
    }

    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDDESTCOLOR);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDZERO);

    CSprite2d::DrawRect(CRect(0.0f, 0.0f, RsGlobal.screenWidth, RsGlobal.screenHeight), CRGBA(0x60, 0x60, 0x60, 255));

    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDONE);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDONE);

    CSprite2d::DrawRect(CRect(0.0f, 0.0f, RsGlobal.screenWidth, RsGlobal.screenHeight), CRGBA(0xa0, 0xa0, 0xa0, 255));

    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDDESTCOLOR);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDZERO);

    CSprite2d::DrawRect(CRect(0.0f, yyy, xxx, yyy + StretchY(SECTION_SCALE) * 12.0f), CRGBA(0x6f, 0x89, 0xaa, 255));
    CSprite2d::DrawRect(CRect(xxx + StretchX(SECTION_SCALE) * 12.0f, yyy, xxx + StretchX(SECTION_SCALE) * 24.0f,
                              yyy + StretchY(SECTION_SCALE) * 12.0f),
                        CRGBA(0x6f, 0x89, 0xaa, 255));
    CSprite2d::DrawRect(CRect(0.0f, 0.0f, xxx + StretchX(SECTION_SCALE) * 24.0f, yyy), CRGBA(0x6f, 0x89, 0xaa, 255));
    CSprite2d::DrawRect(CRect(0.0f, yyy + StretchY(SECTION_SCALE) * 12.0f, xxx + StretchX(SECTION_SCALE) * 24.0f,
                              yyy + StretchY(SECTION_SCALE) * 24.0f),
                        CRGBA(0x6f, 0x89, 0xaa, 255));

    for (i = 0; i < 12; i++)
    {
        for (j = 0; j < 12; j++)
        {
            if (xxx + StretchX(SECTION_SCALE) * i > max_w - StretchX(SECTION_SCALE) &&
                yyy + StretchY(SECTION_SCALE) * j > max_n - StretchY(SECTION_SCALE) &&
                xxx + StretchX(SECTION_SCALE) * (i + 1) < max_e + StretchX(SECTION_SCALE) &&
                yyy + StretchY(SECTION_SCALE) * (j + 1) < max_s + StretchY(SECTION_SCALE))
            {
                CRadar::DrawRadarSectionMap(i, j,
                                            CRect(xxx + StretchX(SECTION_SCALE) * i, yyy + StretchY(SECTION_SCALE) * j,
                                                  xxx + StretchX(SECTION_SCALE) * (i + 1),
                                                  yyy + StretchY(SECTION_SCALE) * (j + 1)),
                                            1.0f);
            }
        }
    }

    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);

    CRadar::DrawRadarGangOverlay(true);

    if (!CTheScripts::HideAllFrontEndMapBlips && !CTheScripts::bPlayerIsOffTheMap)
        CRadar::DrawBlips(fmod(mapScroll, 1.0f));

    GxtChar *AreaName = CUserDisplay::PlaceName.GetForMap(gMobileMenu.MAP_AREA_X, gMobileMenu.MAP_AREA_Y);

    CSprite2d::DrawRect(CRect(0.0f, RsGlobal.screenHeight * 0.7f, RsGlobal.screenWidth, RsGlobal.screenHeight),
                        CRGBA(0, 0, 0, mapModeOpacity * 255.0f), CRGBA(0, 0, 0, mapModeOpacity * 255.0f),
                        CRGBA(0, 0, 0, 0), CRGBA(0, 0, 0, 0));

    if (gMobileMenu.isMouse || gMobileMenu.pointerState[lastDevice] == OSPS_ButtonDown)
    {
        if (CTheZones::ZonesRevealed >= 80 ||
            CTheZones::GetCurrentZoneLockedOrUnlocked(gMobileMenu.MAP_AREA_X, gMobileMenu.MAP_AREA_Y))
        {
            CFont::SetFontStyle(FO_FONT_STYLE_HEADING);
            CFont::SetWrapx(DEFAULT_HUD_WIDTH);
            CFont::SetDropColor(CRGBA(0, 0, 0, 255));
            CFont::SetScale(StretchY(0.8f));
            CFont::SetColor(CRGBA(240, 240, 240, 255));
            CFont::SetEdge(2);
            CFont::SetOrientation(FO_RIGHT);

            CFont::PrintString(MIN(max_e - StretchX(18.0f), RsGlobal.screenWidth - RsGlobal.screenWidth * 0.0f),
                               max_s - StretchY(90.0f), AreaName);
        }
    }

    if (mapModeOpacity != 0.0f)
    {
        CFont::SetWrapx(RsGlobal.screenWidth - 40);
        CFont::SetRightJustifyWrap(84.0f);
        CFont::SetDropShadowPosition(1);
        CFont::SetDropColor(CRGBA(0, 0, 0, mapModeOpacity * 255.0f));
        CFont::SetOrientation(FO_LEFT);
        CFont::SetFontStyle(FO_FONT_STYLE_SPACEAGE);
        CFont::SetScale(StretchY(0.55f));
        CFont::SetColor(CRGBA(0xac, 0xcb, 0xf1, mapModeOpacity * 255.0f));

        Int32 halfy;
        Int32 x_position = MAX(StretchX(10.0f), (IsWideScreen() ? RsGlobal.screenHeight * 0.05 : 0) * 2);
        Int32 y_position =
            MIN(StretchY(431.0f),
                RsGlobal.screenHeight - (IsWideScreen() ? RsGlobal.screenHeight * 0.05 : 0) - SCALE_HUD_X(16.0f));

        int columnPoint = MAX((CRadar::MapLegendCounter + 2) / 3, 4);

        for (Int32 i = 0; i < CRadar::MapLegendCounter; i++)
        {
            GxtChar *pLegendString = NULL;

            // A sprite's entry, or for arrow blips (CRadar::AddBlipToLegendList) -1 a coordinate, -2 an object,
            // -3 a friendly and -4 an enemy car or character, -5 any other
            switch (CRadar::MapLegendList[i])
            {
            case RADAR_SPRITE_MAP_HERE:
                pLegendString = TheText.Get("LG_01");
                break;
            case RADAR_SPRITE_AIRYARD:
                pLegendString = TheText.Get("LG_02");
                break;
            case RADAR_SPRITE_GUN:
                pLegendString = TheText.Get("LG_03");
                break;
            case RADAR_SPRITE_BARBERS:
                pLegendString = TheText.Get("LG_04");
                break;
            case RADAR_SPRITE_BIG_SMOKE:
                pLegendString = TheText.Get("LG_05");
                break;
            case RADAR_SPRITE_BOATYARD:
                pLegendString = TheText.Get("LG_06");
                break;
            case RADAR_SPRITE_BURGERSHOT:
                pLegendString = TheText.Get("LG_07");
                break;
            case RADAR_SPRITE_CAT_PINK:
                pLegendString = TheText.Get("LG_09");
                break;
            case RADAR_SPRITE_CESAR:
                pLegendString = TheText.Get("LG_10");
                break;
            case RADAR_SPRITE_CHICKEN:
                pLegendString = TheText.Get("LG_11");
                break;
            case RADAR_SPRITE_CJ:
                pLegendString = TheText.Get("LG_12");
                break;
            case RADAR_SPRITE_CRASH1:
                pLegendString = TheText.Get("LG_13");
                break;
            case RADAR_SPRITE_EMMETGUN:
                pLegendString = TheText.Get("LG_15");
                break;
            case RADAR_SPRITE_ENEMYATTACK:
                pLegendString = TheText.Get("LG_16");
                break;
            case RADAR_SPRITE_FIRE:
                pLegendString = TheText.Get("LG_17");
                break;
            case RADAR_SPRITE_GIRLFRIEND:
                pLegendString = TheText.Get("LG_18");
                break;
            case RADAR_SPRITE_HOSPITAL:
                pLegendString = TheText.Get("LG_19");
                break;
            case RADAR_SPRITE_LOCO:
                pLegendString = TheText.Get("LG_20");
                break;
            case RADAR_SPRITE_MADDOG:
                pLegendString = TheText.Get("LG_21");
                break;
            case RADAR_SPRITE_MAFIA:
                pLegendString = TheText.Get("LG_22");
                break;
            case RADAR_SPRITE_MCSTRAP:
                pLegendString = TheText.Get("LG_23");
                break;
            case RADAR_SPRITE_MOD_GARAGE:
                pLegendString = TheText.Get("LG_24");
                break;
            case RADAR_SPRITE_OGLOC:
                pLegendString = TheText.Get("LG_25");
                break;
            case RADAR_SPRITE_PIZZA:
                pLegendString = TheText.Get("LG_26");
                break;
            case RADAR_SPRITE_POLICE:
                pLegendString = TheText.Get("LG_27");
                break;
            case RADAR_SPRITE_PROPERTY_GREEN:
                pLegendString = TheText.Get("LG_28");
                break;
            case RADAR_SPRITE_PROPERTY_RED:
                pLegendString = TheText.Get("LG_29");
                break;
            case RADAR_SPRITE_RACE:
                pLegendString = TheText.Get("LG_30");
                break;
            case RADAR_SPRITE_RYDER:
                pLegendString = TheText.Get("LG_31");
                break;
            case RADAR_SPRITE_SAVEHOUSE:
                pLegendString = TheText.Get("LG_32");
                break;
            case RADAR_SPRITE_SCHOOL:
                pLegendString = TheText.Get("LG_33");
                break;
            case RADAR_SPRITE_SPRAY:
                pLegendString = TheText.Get("LG_34");
                break;
            case RADAR_SPRITE_SWEET:
                pLegendString = TheText.Get("LG_35");
                break;
            case RADAR_SPRITE_TATTOO:
                pLegendString = TheText.Get("LG_36");
                break;
            case RADAR_SPRITE_TRUTH:
                pLegendString = TheText.Get("LG_37");
                break;
            case RADAR_SPRITE_TORENO_RANCH:
                pLegendString = TheText.Get("LG_39");
                break;
            case RADAR_SPRITE_TRIADS:
                pLegendString = TheText.Get("LG_40");
                break;
            case RADAR_SPRITE_TRIADS_CASINO:
                pLegendString = TheText.Get("LG_41");
                break;
            case RADAR_SPRITE_TSHIRT:
                pLegendString = TheText.Get("LG_42");
                break;
            case RADAR_SPRITE_WOOZIE:
                pLegendString = TheText.Get("LG_43");
                break;
            case RADAR_SPRITE_ZERO:
                pLegendString = TheText.Get("LG_44");
                break;
            case RADAR_SPRITE_DATE_DISCO:
                pLegendString = TheText.Get("LG_45");
                break;
            case RADAR_SPRITE_DATE_DRINK:
                pLegendString = TheText.Get("LG_46");
                break;
            case RADAR_SPRITE_DATE_FOOD:
                pLegendString = TheText.Get("LG_47");
                break;
            case RADAR_SPRITE_TRUCK:
                pLegendString = TheText.Get("LG_48");
                break;
            case RADAR_SPRITE_CASH:
                pLegendString = TheText.Get("LG_51");
                break;
            case RADAR_SPRITE_FLAG:
                pLegendString = TheText.Get("LG_52");
                break;
            case RADAR_SPRITE_GYM:
                pLegendString = TheText.Get("LG_53");
                break;
            case RADAR_SPRITE_IMPOUND:
                pLegendString = TheText.Get("LG_57");
                break;
            case RADAR_SPRITE_GANG_B:
                pLegendString = TheText.Get("LG_58");
                break;
            case RADAR_SPRITE_GANG_P:
                pLegendString = TheText.Get("LG_59");
                break;
            case RADAR_SPRITE_GANG_Y:
                pLegendString = TheText.Get("LG_60");
                break;
            case RADAR_SPRITE_GANG_N:
                pLegendString = TheText.Get("LG_61");
                break;
            case RADAR_SPRITE_GANG_G:
                pLegendString = TheText.Get("LG_62");
                break;
            case RADAR_SPRITE_MYSTERY:
                pLegendString = TheText.Get("LG_63");
                break;
            case RADAR_SPRITE_WAYPOINT:
                pLegendString = TheText.Get("LG_64");
                break;
            case RADAR_SPRITE_BULLDOZER:
                pLegendString = TheText.Get("LG_66");
                break;
            case RADAR_SPRITE_DINER:
                pLegendString = TheText.Get("LG_67");
                break;
            case RADAR_SPRITE_RUNWAY:
                pLegendString = TheText.Get("LG_65");
                break;
            case -1:
                pLegendString = TheText.Get("LG_49");
                break;
            case -2:
                pLegendString = TheText.Get("LG_50");
                break;
            case -3:
                pLegendString = TheText.Get("LG_54");
                break;
            case -4:
                pLegendString = TheText.Get("LG_55");
                break;
            case -5:
                pLegendString = TheText.Get("LG_56");
                break;
            }

#ifdef SAMP_BUILD
            if (!pLegendString)
                continue;
#endif

            CFont::SetScale(StretchY(0.55f));
            float width = CFont::GetStringWidth(pLegendString, true, false, false);
            if (width > StretchX(125.0f))
                CFont::SetScale(StretchY(0.55f) * StretchX(125.0f) / width);

            CFont::PrintString(SCALE_HUD_X(20.0f) + x_position, SCALE_HUD_Y(3.0f) + y_position, pLegendString);

            CRadar::DrawLegend(x_position, y_position, CRadar::MapLegendList[i]);

            if ((i + 1) % columnPoint == 0)
            {
                x_position = StretchX(150.0f) + x_position;
                y_position =
                    MIN(StretchY(431.0f), RsGlobal.screenHeight - (IsWideScreen() ? RsGlobal.screenHeight * 0.05 : 0) -
                                              SCALE_HUD_X(16.0f));
            }
            else
                y_position -= SCALE_HUD_X(16.0f);
        }
    }

    CFont::SetWrapx(RsGlobal.screenWidth - 10);
    CFont::SetRightJustifyWrap(10.0f);

    CFont::RenderFontBuffer();

    if (CHID::GetInputType() == HID_INPUT_TYPE_JOYPAD && gMobileMenu.isMapMode)
    {
        CVector2D vMidpoint;
        float fSizeX = 15.0f;
        float fSizeY = 1.0f;

        vMidpoint = CVector2D(RsGlobal.screenWidth * 0.5f, RsGlobal.screenHeight * 0.5f);
        CSprite2d::DrawRect(CRect(vMidpoint.x - fSizeX - 1.0f, vMidpoint.y - fSizeY - 1.0f, vMidpoint.x + fSizeX + 1.0f,
                                  vMidpoint.y + fSizeY + 1.0f),
                            CRGBA(0, 0, 0, 255));
        vMidpoint = CVector2D(RsGlobal.screenWidth * 0.5f, RsGlobal.screenHeight * 0.5f);
        CSprite2d::DrawRect(
            CRect(vMidpoint.x - fSizeX, vMidpoint.y - fSizeY, vMidpoint.x + fSizeX, vMidpoint.y + fSizeY),
            CRGBA(255, 255, 255, 255));

        vMidpoint = CVector2D(RsGlobal.screenWidth * 0.5f, RsGlobal.screenHeight * 0.5f);
        CSprite2d::DrawRect(CRect(vMidpoint.x - fSizeY - 1.0f, vMidpoint.y - fSizeX - 1.0f, vMidpoint.x + fSizeY - 1.0f,
                                  vMidpoint.y + fSizeX - 1.0f),
                            CRGBA(0, 0, 0, 255));
        vMidpoint = CVector2D(RsGlobal.screenWidth * 0.5f, RsGlobal.screenHeight * 0.5f);
        CSprite2d::DrawRect(
            CRect(vMidpoint.x - fSizeY, vMidpoint.y - fSizeX, vMidpoint.x + fSizeY, vMidpoint.y + fSizeX),
            CRGBA(255, 255, 255, 255));
    }

    gMobileMenu.DisplayingMap = false;
}

void Menu_MapUpdate(float deltaTime)
{
    CVector2D radarPt;
    CVector2D screenPt;

    mapScroll += deltaTime;

    gMobileMenu.DisplayingMap = true;

    int max_n = 0;
    int max_s = 388;
    int max_w = IsWideScreen() ? RsGlobal.screenHeight * 0.05 : 0;
    int max_e = 640;

    if (CHID::GetInputType() == HID_INPUT_TYPE_JOYPAD)
    {
        max_n = 225;
        max_s = 228;

        float fZoomPct = (gMobileMenu.NEW_MAP_SCALE + -300.0f) / 800.0f;

        float fAspectDiff = SCREEN_WIDTH / SCREEN_HEIGHT - 1.0f;

        float fWestMinZoom = fAspectDiff * 220.0f + 220.0f;
        float fWestMaxZoom = fAspectDiff * 250.0f + 200.0f;

        max_w = fWestMinZoom + fZoomPct * (fWestMaxZoom - fWestMinZoom) + max_w;

        float fEastMinZoom = fAspectDiff * 530.0f + -410.0f;
        float fEastMaxZoom = fAspectDiff * 1300.0f + -400.0f;

        max_e = fEastMinZoom + fZoomPct * (fEastMaxZoom - fEastMinZoom) + DEFAULT_HUD_WIDTH;
    }

    float map_limit_top;
    float map_limit_bottom;
    float map_limit_left;
    float map_limit_right;
    CalculateMapLimits(&map_limit_top, &map_limit_bottom, &map_limit_left, &map_limit_right);

    static UInt32 LastMapPress;

    float centre_pos_x = 320.0f - gMobileMenu.MAP_OFFSET_X;
    float centre_pos_y = 224.0f - gMobileMenu.MAP_OFFSET_Y;
    float percentage_x = centre_pos_x / gMobileMenu.NEW_MAP_SCALE;
    float percentage_y = centre_pos_y / gMobileMenu.NEW_MAP_SCALE;

    UpdateMapArea(false);

    bool bClicked = false;

    static float fElapsedTime;
    static float fStationaryTime;
    static float fTime = OS_TimeAccurate();

    fElapsedTime = OS_TimeAccurate() - fTime;
    fTime = OS_TimeAccurate();

    int nButtonState = LIB_PointerGetButton(lastDevice, 0);
    static int nPressedX;
    static int nPressedY;

    if (nButtonState == OSPS_ButtonPressed || nButtonState == OSPS_ButtonDown)
    {
        if (nButtonState == OSPS_ButtonPressed)
            LIB_PointerGetCoordinates(lastDevice, &nPressedX, &nPressedY, NULL);

        fStationaryTime += fElapsedTime;
    }
    else if (nButtonState == OSPS_ButtonReleased)
    {
        if (fStationaryTime < 0.66f)
        {
            int nReleasedX = 0;
            int nReleasedY = 0;

            LIB_PointerGetCoordinates(lastDevice, &nReleasedX, &nReleasedY, NULL);
            int nDeltaX = nReleasedX - nPressedX;
            int nDeltaY = nReleasedY - nPressedY;

            if (nReleasedX > StretchX(max_w) && nReleasedX < StretchX(max_e))
            {
                if (nReleasedY > StretchY(max_n) && nReleasedY < StretchY(max_s))
                {
                    if (abs(nDeltaX) < 15 && abs(nDeltaY) < 15)
                        bClicked = true;
                }
            }
        }

        nPressedX = 0;
        nPressedY = 0;
        fStationaryTime = 0.0f;
    }

    float zDirection = 1.0f;
    static bool bZoomStarted;
    static float fStartingDistance;
    static float fPrevDistance;
    static float zoomPower;  // unused: the DWARF's, with no location (a folded static; its value unconfirmed)

    if (CTouchInterface::IsPinchZooming(CTouchInterface::WIDGET_MAP, NULL, 1))
    {
        CWidgetMap *pWidgetMap = (CWidgetMap *)CTouchInterface::GetWidget(CTouchInterface::WIDGET_MAP);
        if (pWidgetMap)
        {
            if (!bZoomStarted)
            {
                fPrevDistance = pWidgetMap->GetPinchDistance();
                bZoomStarted = true;
            }

            if (fPrevDistance != pWidgetMap->GetPinchDistance())
                zDirection = powf(pWidgetMap->GetPinchDistance() / fPrevDistance, 0.5f);

            fPrevDistance = pWidgetMap->GetPinchDistance();
        }
    }
    else
        bZoomStarted = false;

    if (zDirection > 1.0f || LIB_PointerGetWheel(0) > 0.0f || CHID::IsPressed(HID_MAPPING_MAP_ZOOM_OUT, NULL))
    {
        if (zDirection == 1.0f)
            gMobileMenu.NEW_MAP_SCALE += deltaTime * 7.0f * 100.0f;
        else
            gMobileMenu.NEW_MAP_SCALE *= zDirection;

        if (LIB_PointerGetWheel(0) > 0.0f)
            gMobileMenu.NEW_MAP_SCALE += 21.0f;

        if (gMobileMenu.NEW_MAP_SCALE > 1100.0f)
            gMobileMenu.NEW_MAP_SCALE = 1100.0f;

        float amount_to_adjust_x = percentage_x * gMobileMenu.NEW_MAP_SCALE - centre_pos_x;
        float amount_to_adjust_y = percentage_y * gMobileMenu.NEW_MAP_SCALE - centre_pos_y;

        gMobileMenu.MAP_OFFSET_X -= amount_to_adjust_x;
        gMobileMenu.MAP_OFFSET_Y -= amount_to_adjust_y;

        CRadar::TransformRealWorldPointToRadarSpace(
            radarPt, CVector2D(CVector(gMobileMenu.MAP_AREA_X, gMobileMenu.MAP_AREA_Y, 0.0f)));
        CRadar::LimitRadarPoint(radarPt);
        CRadar::TransformRadarPointToScreenSpace(screenPt, radarPt);

        while (screenPt.x > max_e - 4)
        {
            gMobileMenu.MAP_AREA_X -= 1.0f;
            CRadar::TransformRealWorldPointToRadarSpace(
                radarPt, CVector2D(CVector(gMobileMenu.MAP_AREA_X, gMobileMenu.MAP_AREA_Y, 0.0f)));
            CRadar::LimitRadarPoint(radarPt);
            CRadar::TransformRadarPointToScreenSpace(screenPt, radarPt);
        }

        while (screenPt.x < max_w + 4)
        {
            gMobileMenu.MAP_AREA_X += 1.0f;
            CRadar::TransformRealWorldPointToRadarSpace(
                radarPt, CVector2D(CVector(gMobileMenu.MAP_AREA_X, gMobileMenu.MAP_AREA_Y, 0.0f)));
            CRadar::LimitRadarPoint(radarPt);
            CRadar::TransformRadarPointToScreenSpace(screenPt, radarPt);
        }

        while (screenPt.y < max_n + 4)
        {
            gMobileMenu.MAP_AREA_Y -= 1.0f;
            CRadar::TransformRealWorldPointToRadarSpace(
                radarPt, CVector2D(CVector(gMobileMenu.MAP_AREA_X, gMobileMenu.MAP_AREA_Y, 0.0f)));
            CRadar::LimitRadarPoint(radarPt);
            CRadar::TransformRadarPointToScreenSpace(screenPt, radarPt);
        }

        while (screenPt.y > max_s - 4)
        {
            gMobileMenu.MAP_AREA_Y += 1.0f;
            CRadar::TransformRealWorldPointToRadarSpace(
                radarPt, CVector2D(CVector(gMobileMenu.MAP_AREA_X, gMobileMenu.MAP_AREA_Y, 0.0f)));
            CRadar::LimitRadarPoint(radarPt);
            CRadar::TransformRadarPointToScreenSpace(screenPt, radarPt);
        }
    }

    if (zDirection < 1.0f || LIB_PointerGetWheel(0) < 0.0f || CHID::IsPressed(HID_MAPPING_MAP_ZOOM_IN, NULL))
    {
        if (zDirection == 1.0f)
            gMobileMenu.NEW_MAP_SCALE -= deltaTime * 7.0f * 100.0f;
        else
            gMobileMenu.NEW_MAP_SCALE *= zDirection;

        if (LIB_PointerGetWheel(0) < 0.0f)
            gMobileMenu.NEW_MAP_SCALE -= 21.0f;

        if (gMobileMenu.NEW_MAP_SCALE < 300.0f)
            gMobileMenu.NEW_MAP_SCALE = 300.0f;

        float amount_to_adjust_x = percentage_x * gMobileMenu.NEW_MAP_SCALE - centre_pos_x;
        float amount_to_adjust_y = percentage_y * gMobileMenu.NEW_MAP_SCALE - centre_pos_y;

        gMobileMenu.MAP_OFFSET_X -= amount_to_adjust_x;
        gMobileMenu.MAP_OFFSET_Y -= amount_to_adjust_y;
    }

    CRadar::TransformRealWorldPointToRadarSpace(
        radarPt, CVector2D(CVector(gMobileMenu.MAP_AREA_X, gMobileMenu.MAP_AREA_Y, 0.0f)));
    CRadar::LimitRadarPoint(radarPt);
    CRadar::TransformRadarPointToScreenSpace(screenPt, radarPt);

    int16 XAxis;
    int16 YAxis;

    YAxis = 0;
    if (UpHeld() || ScrollUpHeld())
        YAxis = -128;
    if (DownHeld() || ScrollDownHeld())
        YAxis = 128;

    XAxis = 0;
    if (LeftHeld() || ScrollLeftHeld())
        XAxis = -128;
    if (RightHeld() || ScrollRightHeld())
        XAxis = 128;

    float fValue = 0.0f;

    if (CHID::Implements(HID_MAPPING_PED_MOVE_X) && CHID::IsPressed(HID_MAPPING_PED_MOVE_X, &fValue))
        XAxis = fValue * 128.0f;

    if (CHID::Implements(HID_MAPPING_PED_MOVE_Y) && CHID::IsPressed(HID_MAPPING_PED_MOVE_Y, &fValue))
        YAxis = fValue * 128.0f;

    if (XAxis > 0)
    {
        gMobileMenu.MAP_OFFSET_X -= XAxis / 128.0f * 300.0f * deltaTime;

        CRadar::TransformRealWorldPointToRadarSpace(
            radarPt, CVector2D(CVector(gMobileMenu.MAP_AREA_X, gMobileMenu.MAP_AREA_Y, 0.0f)));
        CRadar::LimitRadarPoint(radarPt);
        CRadar::TransformRadarPointToScreenSpace(screenPt, radarPt);

        while (map_limit_right > max_e && screenPt.x < 320.0f)
        {
            gMobileMenu.MAP_AREA_X += 1.0f;
            CRadar::TransformRealWorldPointToRadarSpace(
                radarPt, CVector2D(CVector(gMobileMenu.MAP_AREA_X, gMobileMenu.MAP_AREA_Y, 0.0f)));
            CRadar::LimitRadarPoint(radarPt);
            CRadar::TransformRadarPointToScreenSpace(screenPt, radarPt);
        }
    }

    if (XAxis < 0)
    {
        gMobileMenu.MAP_OFFSET_X += -XAxis / 128.0f * 300.0f * deltaTime;

        CRadar::TransformRealWorldPointToRadarSpace(
            radarPt, CVector2D(CVector(gMobileMenu.MAP_AREA_X, gMobileMenu.MAP_AREA_Y, 0.0f)));
        CRadar::LimitRadarPoint(radarPt);
        CRadar::TransformRadarPointToScreenSpace(screenPt, radarPt);

        while (map_limit_left < max_w && screenPt.x > 320.0f)
        {
            gMobileMenu.MAP_AREA_X -= 1.0f;
            CRadar::TransformRealWorldPointToRadarSpace(
                radarPt, CVector2D(CVector(gMobileMenu.MAP_AREA_X, gMobileMenu.MAP_AREA_Y, 0.0f)));
            CRadar::LimitRadarPoint(radarPt);
            CRadar::TransformRadarPointToScreenSpace(screenPt, radarPt);
        }
    }

    if (YAxis > 0)
    {
        gMobileMenu.MAP_OFFSET_Y -= YAxis / 128.0f * 300.0f * deltaTime;

        CRadar::TransformRealWorldPointToRadarSpace(
            radarPt, CVector2D(CVector(gMobileMenu.MAP_AREA_X, gMobileMenu.MAP_AREA_Y, 0.0f)));
        CRadar::LimitRadarPoint(radarPt);
        CRadar::TransformRadarPointToScreenSpace(screenPt, radarPt);

        while (map_limit_bottom > max_s && screenPt.y < 224.0f)
        {
            gMobileMenu.MAP_AREA_Y -= 1.0f;
            CRadar::TransformRealWorldPointToRadarSpace(
                radarPt, CVector2D(CVector(gMobileMenu.MAP_AREA_X, gMobileMenu.MAP_AREA_Y, 0.0f)));
            CRadar::LimitRadarPoint(radarPt);
            CRadar::TransformRadarPointToScreenSpace(screenPt, radarPt);
        }
    }

    if (YAxis < 0)
    {
        gMobileMenu.MAP_OFFSET_Y += -YAxis / 128.0f * 300.0f * deltaTime;

        CRadar::TransformRealWorldPointToRadarSpace(
            radarPt, CVector2D(CVector(gMobileMenu.MAP_AREA_X, gMobileMenu.MAP_AREA_Y, 0.0f)));
        CRadar::LimitRadarPoint(radarPt);
        CRadar::TransformRadarPointToScreenSpace(screenPt, radarPt);

        while (map_limit_top < max_n && screenPt.y > 224.0f)
        {
            gMobileMenu.MAP_AREA_Y += 1.0f;
            CRadar::TransformRealWorldPointToRadarSpace(
                radarPt, CVector2D(CVector(gMobileMenu.MAP_AREA_X, gMobileMenu.MAP_AREA_Y, 0.0f)));
            CRadar::LimitRadarPoint(radarPt);
            CRadar::TransformRadarPointToScreenSpace(screenPt, radarPt);
        }
    }

    static CVector2D curTouch(0.0f, 0.0f);
    CVector2D vecTouch(0.0f, 0.0f);

    if (CTouchInterface::IsTouched(CTouchInterface::WIDGET_MAP, &vecTouch, 2) && CTouchInterface::GetNumTouches() <= 1)
    {
        const float constant = DEFAULT_HUD_HEIGHT / RsGlobal.screenHeight;
        curTouch = vecTouch * constant;
    }
    else
    {
        float decelSpeed = 1.0f - MIN(deltaTime * 4.0f, 1.0f);
        curTouch *= decelSpeed;

        if (curTouch.x != 0.0f && curTouch.y != 0.0f && curTouch.Magnitude() < 0.01)
        {
            curTouch.x = 0.0f;
            curTouch.y = 0.0f;
        }
    }

    gMobileMenu.MAP_OFFSET_X += curTouch.x;
    gMobileMenu.MAP_OFFSET_Y += curTouch.y;

    CalculateMapLimits(&map_limit_top, &map_limit_bottom, &map_limit_left, &map_limit_right);

    int limitLeft = max_w - map_limit_left;
    int limitRight = map_limit_right - max_e;
    if (limitLeft + limitRight < 0)
        gMobileMenu.NEW_MAP_SCALE -= limitLeft + limitRight;

    if (map_limit_left > max_w)
        gMobileMenu.MAP_OFFSET_X -= map_limit_left - max_w;
    if (map_limit_right < max_e)
        gMobileMenu.MAP_OFFSET_X += max_e - map_limit_right;
    if (map_limit_top > max_n)
        gMobileMenu.MAP_OFFSET_Y -= map_limit_top - max_n;
    if (map_limit_bottom < max_s)
        gMobileMenu.MAP_OFFSET_Y += max_s - map_limit_bottom;

    if (gMobileMenu.MAP_AREA_X > 3000.0f)
        gMobileMenu.MAP_AREA_X = 3000.0f;
    if (gMobileMenu.MAP_AREA_X < -3000.0f)
        gMobileMenu.MAP_AREA_X = -3000.0f;
    if (gMobileMenu.MAP_AREA_Y > 3000.0f)
        gMobileMenu.MAP_AREA_Y = 3000.0f;
    if (gMobileMenu.MAP_AREA_Y < -3000.0f)
        gMobileMenu.MAP_AREA_Y = -3000.0f;

    if (GETTIMEINMILLISECONDS() - LastMapPress > 20)
    {
        LastMapPress = GETTIMEINMILLISECONDS();
    }

    PlaceRedMarker(bClicked);

    gMobileMenu.DisplayingMap = false;

    float SECTION_SCALE = gMobileMenu.NEW_MAP_SCALE / 6.0f;

    float xxx = gMobileMenu.MAP_OFFSET_X - gMobileMenu.NEW_MAP_SCALE;
    float yyy = gMobileMenu.MAP_OFFSET_Y - gMobileMenu.NEW_MAP_SCALE;

    // Stream in the map's sections (12x12) on screen or within SCALE_ADVANCE sections of it, and drop the others
    for (uint8 i = 0; i < 12; i++)
    {
        for (uint8 j = 0; j < 12; j++)
        {
            float SCALE_ADVANCE = CHID::GetInputType() == HID_INPUT_TYPE_JOYPAD ? 10.0f : 3.0f;
            if (IsWideScreen())
                SCALE_ADVANCE = 5.0f;

            if (xxx + i * SECTION_SCALE >
                    max_w - SECTION_SCALE * SCALE_ADVANCE - (IsWideScreen() ? RsGlobal.screenHeight * 0.05 : 0) &&
                yyy + j * SECTION_SCALE > max_n - SECTION_SCALE * SCALE_ADVANCE &&
                xxx + (i + 1) * SECTION_SCALE <
                    max_e + SECTION_SCALE * SCALE_ADVANCE + (IsWideScreen() ? RsGlobal.screenHeight * 0.05 : 0) &&
                yyy + (j + 1) * SECTION_SCALE < max_s + SECTION_SCALE * SCALE_ADVANCE)
                CRadar::RequestMapSection(i, j);
            else
                CRadar::RemoveMapSection(i, j);
        }
    }

    TextureDatabaseRuntime::UpdateStreaming(deltaTime * 2.0f, !gMobileMenu.isMapMode);
}
