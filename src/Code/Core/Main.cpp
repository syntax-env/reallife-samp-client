#include "Game.h"
#include "Camera.h"
#include "Debug.h"
#include "player.h"
#include "Timer.h"
#include "TimeCycle.h"
#include "../Collision/CollisionPlugin.h"
#include "../Maths/Maths.h"
#include "../Maths/Rect.h"
#include "../Peds/PlayerPed.h"
#include "../Pipes/CarFXRenderer.h"
#include "../Pipes/CustomBuildingRenderer.h"
#include "../Renderer/2DEffect.h"
#include "../Renderer/Draw.h"
#include "../Renderer/clouds.h"
#include "../Renderer/color.h"
#include "../Renderer/font.h"
#include "../Renderer/specialfx.h"
#include "../Renderer/Sprite.h"
#include "../Renderer/sprite2d.h"
#include "../../RWMBR/SDK/world/baworobj.h"
#include "../RwStuff/TxdStore.h"
#include "../RwStuff/VisibilityPlugins.h"
#include "../RwStuff/setup.h"
#include "../Weapons/Weapon.h"
#include "../skeleton/skeleton.h"
#include "../../RWMBR/SDK/include/mbr/rpskin.h"
#include "../../RWMBR/SDK/plugin/hanim/rphanim.h"
#include "../../RWMBR/SDK/plugin/matfx/rpmatfx.h"
#include "../../RWMBR/SDK/plugin/uvanim/rpuvanim.h"
#include "../../RWMBR/SDK/tool/anim/rtanim.h"
#include "../../RWMBR/SDK/tool/bmp/rtbmp.h"
#include "../../RWMBR/SDK/world/baworld.h"
#include "Pad.h"
#include "Renderer.h"
#include "World.h"
#include "ropes.h"
#include "user.h"
#include "../Audio/AudioEngine.h"
#include "../Control/darkel.h"
#include "../Control/garages.h"
#include "../Control/pickups.h"
#include "../Control/record.h"
#include "../Control/script.h"
#include "../Effects/fx.h"
#include "../FrontEnd/MobileMenu.h"
#include "../FrontEnd/MobileSettings.h"
#include "../FrontEnd/TouchInterface.h"
#include "../FrontEnd/hud.h"
#include "../FrontEnd/loadingscreen.h"
#include "../Peds/PopCycle.h"
#include "../Renderer/RealTimeShadow.h"
#include "../FrontEnd/Frontend.h"
#include "../FrontEnd/HID.h"
#include "../FrontEnd/WidgetPlayerInfo.h"
#include "../RwStuff/lights.h"
#include "../../OSWrapper/OS_BASE/OS/OSSystem.h"
#include "../Objects/BreakObject.h"
#include "../Pipes/PC_PlantsMgr.h"
#include "../Renderer/Shadows.h"
#include "../Renderer/weather.h"
#include "../Vehicles/WaterLevel.h"
#include "../Renderer/Coronas.h"
#include "../Renderer/PostEffects.h"
#include "../Renderer/birds.h"
#include "../Renderer/credits.h"
#include "../Renderer/fluff.h"
#include "../Renderer/glass.h"
#include "../Renderer/pointlights.h"
#include "../Renderer/skidmarks.h"
#include "../Renderer/watercannon.h"
#include "../Text/messages.h"
#include "../Vehicles/Heli.h"
#include "../Weapons/WeaponEffects.h"
#include "../../OSWrapper/OS_BASE/OS/OSThread.h"
#include "../../RWMBR/SDK/gl2toes2/emuinternal.h"
#include <stdio.h>
#include <string.h>

// Which headers declare these isn't in the DWARF
extern bool JustLoadedDontFadeInYet;
extern bool StillToFadeOut;
extern uint32 TimeStartedCountingForFade;
extern uint32 TimeToStayFadedBeforeFadeOut;
void CameraSize(RwCamera *camera, RwRect *rect, RwReal viewWindow, RwReal aspectRatio);
void FlushObrsPrintfs();
RwBool NodeNamePluginAttach();
RwBool RpAnimBlendPluginAttach();
RwBool BreakablePluginAttach();
RwBool PipelinePluginAttach();
void DefinedState();
void AsciiToGxtChar(const char *pAscii, GxtChar *pGxt);
uint32 OS_TimeMS();
void emu_GammaSet(bool8 enable);
extern RwBool RwInitialized;
void SecuromStateDisplay();
bool NeedsAmazonDownload();
void ProcessShaderCache();
RwBool Initialise3D(void *param);
void Idle(void *param, bool firstFrame);
void TemporaryFPSVisualization();
void emu_SetCameraPosition(float *pos);
void emu_SetAltRenderTarget(int width, int height);
extern bool bPendingPause;
void emu_BindShadowRenderTarget();
void emu_ResolveShadowTarget(float strength);

extern "C" const char *versionString;
const char *versionString = "69XXX6";
extern "C" int extraOffset;
int extraOffset = 25;
extern "C" RwBool SkipAllMPEGs;
RwBool SkipAllMPEGs;
extern "C" bool8 g_bUsingAnimViewer;
bool8 g_bUsingAnimViewer;
extern "C" float gHorZ;
float gHorZ;
extern "C" CRGBA gColourTop;
CRGBA gColourTop;
extern "C" CRGBA gColourBottom;
CRGBA gColourBottom;
extern "C" uint16 version_number;
uint16 version_number;
extern "C" char version_name[64];
char version_name[64];
extern "C" bool gameAlreadyInitialised;
bool gameAlreadyInitialised;

static bool displayFrameRate;

void ToggleDebugFPS()
{
    displayFrameRate = !displayFrameRate;
}

#define FPS_SAMPLE_COUNT 40  // the frame times DisplayFPS keeps; name ours, not the original's (unconfirmed)

extern "C" unsigned int msCollected[FPS_SAMPLE_COUNT];
unsigned int msCollected[FPS_SAMPLE_COUNT];
extern "C" unsigned int curMS;
unsigned int curMS;
extern "C" unsigned int maxIndex;
unsigned int maxIndex;

float Diag_GetFPS()
{
    int totalMS = msCollected[(curMS - 1) % FPS_SAMPLE_COUNT] - msCollected[curMS % FPS_SAMPLE_COUNT];
    return 39000.0f / totalMS;  // the FPS_SAMPLE_COUNT - 1 frames between them, times 1000 ms
}

void DisplayFPS()
{
    GxtChar GxtTempString[200];
    char TempString[200];

    msCollected[curMS++ % FPS_SAMPLE_COUNT] = OS_TimeMS();

    CFont::SetBackground(false, false);
    CFont::SetBackgroundColor(CRGBA(0, 0, 0, 128));
    CFont::SetScale(1.12f);
    CFont::SetOrientation(FO_LEFT);
    CFont::SetJustify(false);
    CFont::SetWrapx(DEFAULT_HUD_WIDTH);
    CFont::SetProportional(false);
    CFont::SetFontStyle(FO_FONT_STYLE_STANDARD);
    CFont::SetEdge(0);
    CFont::SetColor(CRGBA(255, 255, 255, 255));

    sprintf(TempString, "FPS: %.2f", Diag_GetFPS());
    AsciiToGxtChar(TempString, GxtTempString);
    CFont::PrintString(SCALE_HUD_X(4.0f), SCALE_HUD_Y(200.0f), GxtTempString);
}

void IdleThread(void *pData)
{
    while (true)
        ;
}

void CreateIdleThread()
{
}

RwBool RwGrabScreen(RwCamera *camera, RwChar *filename)
{
    char temp[255];
    RwImage *pImage = RsGrabScreen(camera);
    RwBool rt = TRUE;

    if (pImage)
    {
        strcpy(temp, filename);

        rt = RtBMPImageWrite(pImage, temp) != NULL;

        RwImageDestroy(pImage);

        return rt;
    }
    return FALSE;
}

bool TakeJPegPhoto(RwCamera *pCamera)
{
    return CWeapon::ms_bTakePhoto;
}

bool DoRWStuffStartOfFrame(Int16 TopRed, Int16 TopGreen, Int16 TopBlue, Int16 BottomRed, Int16 BottomGreen,
                           Int16 BottomBlue, Int16 alpha)
{
    CDraw::CalculateAspectRatio();
    CRGBA ColourTop;
    CRGBA ColourBottom;

    CFont::SetAlphaFade(255.0f);

    ColourTop.red = TopRed;
    ColourTop.green = TopGreen;
    ColourTop.blue = TopBlue;
    ColourTop.alpha = alpha;
    ColourBottom.red = BottomRed;
    ColourBottom.green = BottomGreen;
    ColourBottom.blue = BottomBlue;
    ColourBottom.alpha = alpha;

    float ViewWindow = CMaths::Tan(CDraw::GetFOV() * (PI / 360.0f));

    CameraSize(Scene.camera, NULL, ViewWindow, CDraw::GetAspectRatio());

    CVisibilityPlugins::SetRenderWareCamera(Scene.camera);

    RwCameraClear(Scene.camera, (RwRGBA *)&ColourTop, rwCAMERACLEARZ);

    if (!RsCameraBeginUpdate(Scene.camera))
        return false;

    CSprite2d::InitPerFrame();

    if (alpha != 0)
    {
        CSprite2d::DrawRect(CRect(0.0f, 0.0f, RsGlobal.screenWidth, RsGlobal.screenHeight), ColourBottom, ColourBottom,
                            ColourTop, ColourTop);
    }

    return true;
}

bool DoRWStuffStartOfFrame_Horizon(Int16 TopRed, Int16 TopGreen, Int16 TopBlue, Int16 BottomRed, Int16 BottomGreen,
                                   Int16 BottomBlue, Int16 alpha)
{
    float ViewWindow = CMaths::Tan(CDraw::GetFOV() * (PI / 360.0f));

    CDraw::CalculateAspectRatio();

    CameraSize(Scene.camera, NULL, ViewWindow, CDraw::GetAspectRatio());

    CVisibilityPlugins::SetRenderWareCamera(Scene.camera);

    CPlayerPed *ped = FindPlayerPed(-1);
    float playerZ = 0.0f;
    if (ped)
        playerZ = ped->GetPosition().z;

    unsigned int flags = rwCAMERACLEARZ;
    if (playerZ > 500.0f || TheCamera.GetPosition().z < 0.1f || (ped && !ped->IsAlive()))
        flags = rwCAMERACLEARIMAGE | rwCAMERACLEARZ;

    CRGBA clearColor(CTimeCycle::GetSkyTopRed(), CTimeCycle::GetSkyTopGreen(), CTimeCycle::GetSkyTopBlue(), 255);

    RwCameraClear(Scene.camera, (RwRGBA *)&clearColor, flags);

    if (!RsCameraBeginUpdate(Scene.camera))
        return false;

    DefinedState();
    TheCamera.UpdateViewMatrix();

    CClouds::RenderSkyPolys();

    return true;
}

void DoFade()
{
    if (CTimer::m_UserPause || CTimer::m_CodePause)
        return;

    if (JustLoadedDontFadeInYet)
    {
        TimeStartedCountingForFade = CTimer::GetTimeInMilliseconds();
        JustLoadedDontFadeInYet = false;
    }

    if (StillToFadeOut)
    {
        if (CTimer::GetTimeInMilliseconds() - TimeStartedCountingForFade > TimeToStayFadedBeforeFadeOut)
        {
            StillToFadeOut = false;
            TheCamera.Fade(3.0f, 1);
            TheCamera.ProcessFade();
            TheCamera.ProcessMusicFade();
        }
        else
        {
            TheCamera.SetFadeColour(0, 0, 0);
            TheCamera.Fade(0.0f, 0);
            TheCamera.ProcessFade();
        }
    }

    if (CDraw::FadeValue != 0)
    {
        CRGBA FadeColour;
        Int32 FadeVal32 = 0;  // unused
        CRect ScreenRect;

        if (TheCamera.m_FadeTargetIsSplashScreen)
        {
            FadeColour.red = 0;
            FadeColour.green = 0;
            FadeColour.blue = 0;
            FadeColour.alpha = 0;
        }
        else
        {
            FadeColour.red = CDraw::FadeRed;
            FadeColour.green = CDraw::FadeGreen;
            FadeColour.blue = CDraw::FadeBlue;
            FadeColour.alpha = CDraw::FadeValue;
        }

        ScreenRect.left = -5.0f;
        ScreenRect.right = RsGlobal.screenWidth + 5;
        ScreenRect.top = -5.0f;
        ScreenRect.bottom = RsGlobal.screenHeight + 5;

        CSprite2d::DrawRect(ScreenRect, FadeColour);
    }
}

void PrintMetrics()
{
}

void DoRWStuffEndOfFrame(bool fromIdle)
{
    CDebug::DebugDisplayTextBuffer();

    FlushObrsPrintfs();

    RwCameraEndUpdate(Scene.camera);

    if (!fromIdle)
        RsCameraShowRaster(Scene.camera);
}

RwBool PluginAttach()
{
    if (!RpWorldPluginAttach())
        return FALSE;

    if (!RpSkinPluginAttach())
        return FALSE;

    if (!RtAnimInitialize())
        return FALSE;

    if (!RpHAnimPluginAttach())
        return FALSE;

    if (!NodeNamePluginAttach())
        return FALSE;

    if (!CVisibilityPlugins::PluginAttach())
        return FALSE;

    if (!RpAnimBlendPluginAttach())
        return FALSE;

    if (CTxdStore::PluginAttach() != TRUE)
        return FALSE;

    if (!RpMatFXPluginAttach())
        return FALSE;

    if (!RpUVAnimPluginAttach())
        return FALSE;

    if (!CCustomBuildingRenderer::PluginAttach())
        return FALSE;

    if (!CCarFXRenderer::RegisterPlugins())
        return FALSE;

    if (!BreakablePluginAttach())
        return FALSE;

    if (CCollisionPlugin::PluginAttach() != TRUE)
        return FALSE;

    if (C2dEffect::PluginAttach() != TRUE)
        return FALSE;

    if (!PipelinePluginAttach())
        return FALSE;

    return TRUE;
}

static void Terminate3D(void *param)
{
    CGame::ShutdownRenderWare();

    RsRwTerminate();
}

RwCamera *NewTileRendererCB(RwCamera *camera, RwInt32 x, RwInt32 y, void *data)
{
    RwCamera *SaveCamera = Scene.camera;
    Scene.camera = camera;
    CDraw::CalculateAspectRatio();

    RpWorld *CamTileWorld = RpWorldAddCamera(Scene.world, Scene.camera);

    UInt8 alpha = 255;
    CVisibilityPlugins::SetRenderWareCamera(Scene.camera);

    RwCameraClear(Scene.camera, (RwRGBA *)&gColourTop, rwCAMERACLEARZ);

    RsCameraBeginUpdate(Scene.camera);

    gHorZ = CSprite::CalcHorizonCoors();

    if (gHorZ < 0.0f)
    {
        gColourTop.red = CTimeCycle::GetFogRed();
        gColourTop.green = CTimeCycle::GetFogGreen();
        gColourTop.blue = CTimeCycle::GetFogBlue();
        gColourTop.alpha = 255;
        gColourBottom.red = CTimeCycle::GetFogRed();
        gColourBottom.green = CTimeCycle::GetFogGreen();
        gColourBottom.blue = CTimeCycle::GetFogBlue();
        gColourBottom.alpha = 255;

        CSprite2d::DrawRect(CRect(0.0f, 0.0f, RsGlobal.screenWidth, RsGlobal.screenHeight), gColourBottom,
                            gColourBottom, gColourTop, gColourTop);
    }
    else if (gHorZ > RsGlobal.screenHeight)
    {
        gColourTop.red = CTimeCycle::GetSkyTopRed();
        gColourTop.green = CTimeCycle::GetSkyTopGreen();
        gColourTop.blue = CTimeCycle::GetSkyTopBlue();
        gColourTop.alpha = 255;
        gColourBottom.red = CTimeCycle::GetSkyBottomRed();
        gColourBottom.green = CTimeCycle::GetSkyBottomGreen();
        gColourBottom.blue = CTimeCycle::GetSkyBottomBlue();
        gColourBottom.alpha = 255;

        CSprite2d::DrawRect(CRect(0.0f, 0.0f, RsGlobal.screenWidth, gHorZ), gColourBottom, gColourBottom, gColourTop,
                            gColourTop);
    }
    else
    {
        if (y == 1)
        {
            gColourTop.red = CTimeCycle::GetSkyTopRed();
            gColourTop.green = CTimeCycle::GetSkyTopGreen();
            gColourTop.blue = CTimeCycle::GetSkyTopBlue();
            gColourTop.alpha = 255;
            gColourBottom.red = CTimeCycle::GetSkyBottomRed();
            gColourBottom.green = CTimeCycle::GetSkyBottomGreen();
            gColourBottom.blue = CTimeCycle::GetSkyBottomBlue();
            gColourBottom.alpha = 255;

            CSprite2d::DrawRect(CRect(0.0f, -RsGlobal.screenHeight, RsGlobal.screenWidth,
                                      gHorZ + 4.0f < RsGlobal.screenWidth ? gHorZ + 4.0f : RsGlobal.screenWidth),
                                gColourBottom, gColourBottom, gColourTop, gColourTop);
        }
        else
        {
            gColourTop.red = CTimeCycle::GetSkyTopRed();
            gColourTop.green = CTimeCycle::GetSkyTopGreen();
            gColourTop.blue = CTimeCycle::GetSkyTopBlue();
            gColourTop.alpha = 255;
            gColourBottom.red = CTimeCycle::GetSkyBottomRed();
            gColourBottom.green = CTimeCycle::GetSkyBottomGreen();
            gColourBottom.blue = CTimeCycle::GetSkyBottomBlue();
            gColourBottom.alpha = 255;

            CSprite2d::DrawRect(CRect(0.0f, 0.0f, RsGlobal.screenWidth,
                                      gHorZ + 4.0f < RsGlobal.screenWidth ? gHorZ + 4.0f : RsGlobal.screenWidth),
                                gColourBottom, gColourBottom, gColourTop, gColourTop);
        }

        gColourTop.red = CTimeCycle::GetFogRed();
        gColourTop.green = CTimeCycle::GetFogGreen();
        gColourTop.blue = CTimeCycle::GetFogBlue();
        gColourBottom.red = CTimeCycle::GetFogRed();
        gColourBottom.green = CTimeCycle::GetFogGreen();
        gColourBottom.blue = CTimeCycle::GetFogBlue();
    }

    DefinedState();

    RwCameraSetFarClipPlane(Scene.camera, CTimeCycle::GetFarClip());
    Scene.camera->fogPlane = CTimeCycle::GetFogStart();

    CMovingThings::Render_BeforeClouds();

    CClouds::Render();

    CRenderer::RenderRoads();

    CCoronas::RenderReflections();

    DefinedState();

    RwCameraSetFarClipPlane(Scene.camera, CTimeCycle::GetFarClip());
    Scene.camera->fogPlane = CTimeCycle::GetFogStart();

    RwRenderStateSet(rwRENDERSTATEFOGENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATEFOGTYPE, (void *)rwFOGTYPELINEAR);
    RwRenderStateSet(rwRENDERSTATEFOGCOLOR, (void *)RWRGBALONG(CTimeCycle::GetFogRed(), CTimeCycle::GetFogGreen(),
                                                               CTimeCycle::GetFogBlue(), 255));

    CRenderer::RenderEverythingBarRoads();

    DefinedState();

    CWaterLevel::RenderWater();

    float gDegreeShadowZBufferFix;
    float smallestZUnit;
    {
        float shadowZ;
        float clipNearOld = RwCameraGetNearClipPlane(Scene.camera);
        float clipFarOld = RwCameraGetFarClipPlane(Scene.camera);

        float z = TheCamera.Cams[TheCamera.ActiveCam].Front.z;
        if (z > 0.0f)
            shadowZ = 0.0f;
        else
            shadowZ = z * 8.940697e-8f;

        float n = (clipFarOld - clipNearOld) * (shadowZ + 1.1920929e-7f);
        RwCameraSetNearClipPlane(Scene.camera, clipNearOld + n);
        RwCameraSetFarClipPlane(Scene.camera, clipFarOld + n);

        CShadows::UpdateStaticShadows();
        if (!CMirrors::bRenderingReflection)
        {
            CShadows::RenderStaticShadows(true);
            CShadows::RenderStaticShadows(false);
        }
        if (!CMirrors::bRenderingReflection)
        {
            CShadows::RenderStoredShadows(false);
            CShadows::RenderStoredShadows(true);
        }

        RwCameraSetNearClipPlane(Scene.camera, clipNearOld);
        RwCameraSetFarClipPlane(Scene.camera, clipFarOld);
    }

    CBirds::Render();
    CGlass::Render();
    CWaterCannons::Render();
    CSpecialFX::Render();
    CRopes::Render();
    CVehicleRecording::Render();

    if (CHeli::GetNumberOfHeliSearchLights() || CTheScripts::GetNumberOfSearchLights())
    {
        CHeli::Pre_SearchLightCone();
        CHeli::RenderAllHeliSearchLights();
        CTheScripts::RenderAllSearchLights();
        CHeli::Post_SearchLightCone();
    }

    CSkidmarks::Render();

    CWeaponEffects::Render();
    CPointLights::RenderFogEffect();
    CMovingThings::Render();

    g_fx.Render(TheCamera.m_pRwCamera, false);

    RwCameraEndUpdate(Scene.camera);

    RpWorldRemoveCamera(Scene.world, Scene.camera);

    Scene.camera = SaveCamera;

    return camera;
}

char *GetLevelSplashScreen(int32 level)
{
    static char *splashScreens[4] = {NULL, "splash1", "splash2", "splash3"};

    return splashScreens[level];
}

void LoadingScreen(const char *pMsg, const char *pMsg2, const char *pSplashName)
{
    if (pMsg)
        CLoadingScreen::SetLoadingBarMsg(pMsg, pMsg2);

    CLoadingScreen::NewChunkLoaded();
}

void PrintRwUsageInfo()
{
    int32 line = 3;  // DWARF: const 3, unused
}

void MemoryCardVersionCheck()
{
}

#ifdef SAMP_BUILD
#include "../FrontEnd/AdjustableHUD.h"
#include "samp_engine_hooks.h"
#endif

void TheGame()
{
    CTimer::Initialise();

#ifdef SAMP_BUILD
    CGame::Initialise(SampHook_GetGtaDatPath());
#else
    CGame::Initialise("DATA\\GTA.DAT");
#endif

    LoadingScreen("Starting Game", NULL, NULL);
}

void RenderScene(bool setCamPos)
{
    if (setCamPos == true)
        emu_SetCameraPosition((float *)&TheCamera.GetPosition());

    bool bUnderWater = CWeather::UnderWaterness > 0.0f;

    float gBufferFixAmount;

    float smallestZUnit;

    {
        float zFix = 1.0f / 16384.0f;
        float clipNearOld = RwCameraGetNearClipPlane(Scene.camera);
        float clipFarOld = RwCameraGetFarClipPlane(Scene.camera);
        float n = (clipFarOld - clipNearOld) * zFix;

        RwCameraEndUpdate(Scene.camera);
        RwCameraSetNearClipPlane(Scene.camera, clipNearOld + n);
        RwCameraBeginUpdate(Scene.camera);

        RwRenderStateSet(rwRENDERSTATETEXTURERASTER, (void *)NULL);
        RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)FALSE);
        RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)FALSE);
        RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)FALSE);

        if (CMirrors::TypeOfMirror == CMirrors::MIRTYPE_NONE)
        {
            CMovingThings::Render_BeforeClouds();
            CClouds::Render();
        }

        RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
        RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)TRUE);
        RwRenderStateSet(rwRENDERSTATESHADEMODE, (void *)rwSHADEMODEGOURAUD);

        if (CMirrors::TypeOfMirror != CMirrors::MIRTYPE_SPHEREMAP)
            CCarFXRenderer::PreRenderUpdate();

        CRenderer::RenderRoads();

        if (CMirrors::TypeOfMirror != CMirrors::MIRTYPE_SPHEREMAP)
            CCoronas::RenderReflections();

        CRenderer::RenderEverythingBarRoads();

        if (CMirrors::TypeOfMirror != CMirrors::MIRTYPE_SPHEREMAP)
        {
            CRenderer::RenderFadingInUnderwaterEntities();
        }

        if (bUnderWater || CMirrors::TypeOfMirror == CMirrors::MIRTYPE_SPHEREMAP)
        {
        }
        else
        {
            RwRenderStateSet(rwRENDERSTATECULLMODE, (void *)rwCULLMODECULLNONE);
            CWaterLevel::RenderWater();
            RwRenderStateSet(rwRENDERSTATECULLMODE, (void *)rwCULLMODECULLBACK);
        }

        if (CMirrors::TypeOfMirror != CMirrors::MIRTYPE_SPHEREMAP || MobileSettings::Get(MS_CarReflections) == 3)
            CRenderer::RenderFadingInEntities();

        g_breakMan.Render(false);

        if (!CMirrors::bRenderingReflection)
        {
            CShadows::UpdateStaticShadows();

            if (MobileSettings::Get(MS_Shadows) == MS_SHADOWS_HIGH)
                emu_BindShadowRenderTarget();

            if (MobileSettings::Get(MS_Shadows) != MS_SHADOWS_OFF)
            {
                CShadows::RenderStaticShadows(false);
                CShadows::RenderStoredShadows(false);

                if (MobileSettings::Get(MS_Shadows) == MS_SHADOWS_HIGH)
                    emu_ResolveShadowTarget(CTimeCycle::GetShadowStrength() / 255.0f * 0.45f);
            }

            CShadows::RenderStaticShadows(true);
            CShadows::RenderStoredShadows(true);
        }

        g_breakMan.Render(true);

        if (CMirrors::TypeOfMirror != CMirrors::MIRTYPE_SPHEREMAP)
            CPlantMgr::Render();

        RwRenderStateSet(rwRENDERSTATECULLMODE, (void *)rwCULLMODECULLNONE);

        if (CMirrors::TypeOfMirror == CMirrors::MIRTYPE_NONE)
        {
            CClouds::RenderBottomFromHeight();
            CWeather::RenderRainStreaks();

            if (MobileSettings::Get(MS_Visuals) == 3)
                CCoronas::RenderSunReflection();
        }

        if (bUnderWater && CMirrors::TypeOfMirror != CMirrors::MIRTYPE_SPHEREMAP)
        {
            RwRenderStateSet(rwRENDERSTATECULLMODE, (void *)rwCULLMODECULLNONE);
            CWaterLevel::RenderWater();
            RwRenderStateSet(rwRENDERSTATECULLMODE, (void *)rwCULLMODECULLBACK);
        }
    }
}

void RenderDebugShit()
{
}

void RenderEffects()
{
    if (MobileSettings::Get(MS_Visuals) >= 2)
        CBirds::Render();

    RwRenderStateSet(rwRENDERSTATETEXTUREADDRESS, (void *)rwTEXTUREADDRESSWRAP);

    if (MobileSettings::Get(MS_Visuals) >= 1)
        CSkidmarks::Render();

    CRopes::Render();

    if (MobileSettings::Get(MS_Visuals) >= 1)
        CGlass::Render();

    CMovingThings::Render();

    CVisibilityPlugins::RenderReallyDrawLastObjects();

    CCoronas::Render();

    g_fx.Render(TheCamera.m_pRwCamera, false);

    CWaterCannons::Render();

    if (CHeli::GetNumberOfHeliSearchLights() || CTheScripts::GetNumberOfSearchLights())
    {
        CHeli::Pre_SearchLightCone();
        CHeli::RenderAllHeliSearchLights();
        CTheScripts::RenderAllSearchLights();
        CHeli::Post_SearchLightCone();
    }

    CWeaponEffects::Render();

    if (!CPad::GetPad(0)->IsDisabled())
        FindPlayerPed(-1)->DrawTriangleForMouseRecruitPed();

    CSpecialFX::Render();
    CVehicleRecording::Render();

    CPointLights::RenderFogEffect();

    CRenderer::RenderFirstPersonVehicle();

#ifdef SAMP_BUILD
    SampHook_OnRenderWorld();
#endif

    CPostEffects::MobileRender();
}

void Render2dStuff()
{
    if (emu_IsAltRenderTarget())
        emu_FlushAltRenderTarget();

    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEFOGENABLE, (void *)FALSE);

    RwRenderStateSet(rwRENDERSTATECULLMODE, (void *)rwCULLMODECULLNONE);

    CPopCycle::Display();

    CPickups::RenderPickUpText();

    if (TheCamera.m_WideScreenOn)
    {
        TheCamera.DrawBordersForWideScreen();
    }

    AudioEngine.DisplayRadioStationName();

    CHud::Draw();

    CTouchInterface::DrawAll(false);

    emu_GammaSet(true);

    CSpecialFX::Render2DFXs();
    CUserDisplay::OnscnTimer.ProcessForDisplay();
    CMessages::Display(true);
    CDarkel::DrawMessages();
    CGarages::PrintMessages();
    CFont::RenderFontBuffer();

    emu_GammaSet(false);

    if (CPlayerPed::bDebugTargetting)
    {
        FindPlayerPed(-1)->DisplayTargettingDebug();
    }

    if (CPlayerPed::bDebugTapToTarget)
    {
        FindPlayerPed(-1)->HandleTapToTarget(0.0f, 0.0f, true);
    }
}

void RenderMenus()
{
    if (emu_IsAltRenderTarget())
        emu_FlushAltRenderTarget();

    if (gMobileMenu.IsActive())
        gMobileMenu.Render();
}

void Render2dStuffAfterFade()
{
    CHud::DrawAfterFade();

    TemporaryFPSVisualization();

    emu_GammaSet(true);

    CMessages::Display(false);
    CFont::RenderFontBuffer();
    CCredits::Render();

    emu_GammaSet(false);

#ifdef SAMP_BUILD
    SampHook_OnRender2D();
#endif
}

extern "C" bool pumpHack;
bool pumpHack;
extern "C" int skipFrame;
int skipFrame;

void Idle(void *param, bool firstFrame)
{
    if (bPendingPause)
    {
        gMobileMenu.InitForPause();
        bPendingPause = false;
    }

    int res = MobileSettings::Get(MS_Resolution);
    int desiredWidth =
        OS_ScreenGetWidth() > 640 ? 640 + (MobileSettings::GetMaxResWidth() - 640) * res / 100 : OS_ScreenGetWidth();
    int desiredHeight = OS_ScreenGetHeight() * desiredWidth / OS_ScreenGetWidth();

    desiredWidth = (desiredWidth + 3) & ~3;
    desiredHeight = (desiredHeight + 3) & ~3;

    if (gMobileMenu.IsActive() || TheCamera.GetScreenFadeStatus() == DARK_SCREEN)
    {
        desiredWidth = 0;
        desiredHeight = 0;
    }

    emu_SetAltRenderTarget(desiredWidth, desiredHeight);

    if (!pumpHack)
        CTimer::Update();

    CSprite2d::InitPerFrame();
    CFont::InitPerFrame();

    CPointLights::InitForFrame();

    if (!pumpHack)
        CGame::Process();

    AudioEngine.Service();

    SetLightsWithTimeOfDayColour(Scene.world);

    if ((int32)(u_native)param == 0)
        return;

    {
        CWidgetPlayerInfo *pWidgetPlayerInfo =
            (CWidgetPlayerInfo *)CTouchInterface::GetWidget(CTouchInterface::WIDGET_PLAYER_INFO);
        if (pWidgetPlayerInfo && pWidgetPlayerInfo->PassesDisplayConditions() == true)
            CTouchInterface::IsTouched(CTouchInterface::WIDGET_PLAYER_INFO, NULL, 1);
    }

    CTouchInterface::Update();

    CCredits::Update();

    if (desiredWidth)
    {
        if (!firstFrame)
            RsCameraShowRaster(Scene.camera);

        CMirrors::RenderReflections();

        CRenderer::ConstructRenderList();

        CRenderer::PreRender();
        CWorld::ProcessPedsAfterPreRender();

        g_realTimeShadowMan.Update();

        CMirrors::BeforeMainRender();

        if (CWeather::LightningFlash)
        {
            CTimeCycle::SetFogRed(255);
            CTimeCycle::SetFogGreen(255);
            CTimeCycle::SetFogBlue(255);
            if (!DoRWStuffStartOfFrame_Horizon(0, 0, 0, 0, 0, 0, 0))
                return;
        }
        else
        {
            if (DoRWStuffStartOfFrame_Horizon(0, 0, 0, 0, 0, 0, 0) != true)
                return;
        }

        DefinedState();

        RwCameraSetFarClipPlane(Scene.camera, CTimeCycle::GetFarClip());
        Scene.camera->fogPlane = CTimeCycle::GetFogStart();

        CMirrors::RenderMirrorBuffer(false);

        RenderScene(true);

        CMirrors::RenderMirrorBuffer(true);

        CVisibilityPlugins::RenderWeaponPedsForPC();
        CVisibilityPlugins::ResetWeaponPedsForPC();

        if (!pumpHack)
            RenderEffects();

        // blur types (SetMotionBlur's Type): 0 none, 1 the green-tinted filter, 2 the underwater colour
        if ((TheCamera.GetBlurType() == 0 || TheCamera.GetBlurType() == 2) &&
            TheCamera.m_ScreenReductionPercentage > 0.0f)
            TheCamera.SetMotionBlurAlpha(150);

        TheCamera.RenderMotionBlur();

        Render2dStuff();
    }
    else
    {
        if (!firstFrame && !CLoadingScreen::IsActive())
            RsCameraShowRaster(Scene.camera);

        CDraw::CalculateAspectRatio();
        float ViewWindow = CMaths::Tan(CDraw::GetFOV() * (PI / 360.0f));
        CameraSize(Scene.camera, NULL, ViewWindow, CDraw::GetAspectRatio());
        CVisibilityPlugins::SetRenderWareCamera(Scene.camera);
        RwCameraClear(Scene.camera, (RwRGBA *)&gColourTop, rwCAMERACLEARZ);
        if (!RsCameraBeginUpdate(Scene.camera))
            return;
    }

    CMirrors::RenderReflBuffer(true);

    RenderMenus();

    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, (void *)NULL);
    DoFade();

    if (desiredWidth)
    {
        Render2dStuffAfterFade();
        CCredits::Render();
    }
    else
    {
        CHud::DrawAfterFade();
        emu_GammaSet(true);
        CFont::RenderFontBuffer();
        CCredits::Render();
        emu_GammaSet(false);
#ifdef SAMP_BUILD
        if (CAdjustableHUD::GetInstance() != nullptr)
            SampHook_OnRender2D();
#endif
    }

    CHID::FlushQueuedText();

    if (FrontEndMenuManager.m_PrefsShowFPS)
    {
        DisplayFPS();
        CFont::RenderFontBuffer();
    }

    DoRWStuffEndOfFrame(true);

    CHID::CheckForInputChange();
}

void Pump_SwapBuffers()
{
    if (CDraw::FadeValue && RwInitialized)
    {
        pumpHack = true;
        Idle((void *)1, false);
        pumpHack = false;
    }
}

void FrontendIdle()
{
    CDraw::CalculateAspectRatio();
    CTimer::Update();
    CSprite2d::SetRecipNearClip();
    CSprite2d::InitPerFrame();
    CFont::InitPerFrame();
    CPad::UpdatePads();

    gMobileMenu.Update();

    if (RsGlobal.quit)
        return;

    OS_ThreadSleep(16000);

    if (!NeedsAmazonDownload())
        AudioEngine.Service();

    float ViewWindow = CMaths::Tan(CDraw::GetFOV() * (PI / 360.0f));
    CameraSize(Scene.camera, NULL, ViewWindow, CDraw::GetAspectRatio());
    CVisibilityPlugins::SetRenderWareCamera(Scene.camera);
    RwCameraClear(Scene.camera, (RwRGBA *)&gColourTop, rwCAMERACLEARZ);
    if (!RsCameraBeginUpdate(Scene.camera))
        return;

    DefinedState();

    gMobileMenu.Render();

    SecuromStateDisplay();

    DoFade();
    Render2dStuffAfterFade();
    CFont::RenderFontBuffer();
    DoRWStuffEndOfFrame(false);
}

void InitialiseGame()
{
    char *MultiPlayerMapDatFiles[8];

    ProcessShaderCache();

#ifdef SAMP_BUILD
    CGame::Initialise(SampHook_GetGtaDatPath());
    SampHook_OnGameInitialised();
#else
    CGame::Initialise("DATA\\GTA.DAT");
#endif

    AudioEngine.Restart();

    if (gMobileMenu.WantsToLoad)
    {
        gMobileMenu.m_WantsToRestartGame = true;
    }
}

RsEventStatus AppEventHandler(RsEvent event, void *param)
{
    static bool firstFrame;

    if (event != rsIDLE)
        firstFrame = false;

    switch (event)
    {
    case rsINITIALIZE:
        CGame::InitialiseOnceBeforeRW();
        return RsInitialize() ? rsEVENTPROCESSED : rsEVENTERROR;

    case rsCAMERASIZE:
    {
        float ViewWindow = CMaths::Tan(CDraw::GetFOV() * (PI / 360.0f));
        CameraSize(Scene.camera, (RwRect *)param, ViewWindow, DEFAULT_ASPECTRATIO);
        return rsEVENTPROCESSED;
    }

    case rsRWINITIALIZE:
    {
        RwBool rt = Initialise3D(param);
        return rt ? rsEVENTPROCESSED : rsEVENTERROR;
    }

    case rsRWTERMINATE:
        Terminate3D(param);
        return rsEVENTPROCESSED;

    case rsTERMINATE:
        CGame::FinalShutdown();
        return rsEVENTPROCESSED;

    case rsPLUGINATTACH:
        return PluginAttach() ? rsEVENTPROCESSED : rsEVENTERROR;

    case rsIDLE:
        Idle(param, !firstFrame);
        firstFrame = true;
        return rsEVENTPROCESSED;

    case rsFRONTENDIDLE:
        FrontendIdle();
        return rsEVENTPROCESSED;

    default:
        return rsEVENTNOTPROCESSED;
    }
}

void TemporaryFPSVisualization()
{
    static float FramesPerSecondCounter = 0.0f;
    static float FramesPerSecond = 30.0f;
    static Int32 FrameSamples = 0;

    if (gMobileMenu.IsActive())
        return;

    if (displayFrameRate && CWorld::Players[0].pPed)
    {
        if (CTimer::GetTimeElapsedInMillisecondsNonClipped() != 0)
        {
            FramesPerSecondCounter += 50.0f / CTimer::ms_fTimeStepNonClipped;
            FrameSamples++;
            FramesPerSecond = FramesPerSecondCounter / FrameSamples + 0.05f;
        }
        else
            FramesPerSecond = 0.0f;

        if (FrameSamples > 30)
        {
            FrameSamples = 0;
            FramesPerSecondCounter = 0.0f;
        }

        CFont::SetFontStyle(FO_FONT_STYLE_STANDARD);
        CFont::SetBackground(false, false);
        CFont::SetWrapx(SCALE_HUD_X(640.0f));
        CFont::SetScale(SCALE_HUD_Y(0.66));
        CFont::SetOrientation(FO_LEFT);
        CFont::SetProportional(true);
        CFont::SetColor(CRGBA(255, 255, 0, 200));
        CFont::SetDropColor(CRGBA(64, 64, 64, 255));
        CFont::SetEdge(1);
        CFont::SetDropColor(CRGBA(0, 0, 0, 255));
        {
            char TempString[200];
            char16 TempString16[200];

            CFont::SetScale(0.77f);
            CFont::SetOrientation(FO_CENTRE);

            sprintf(TempString, "FrameRate: %.1f", FramesPerSecond);
            AsciiToGxtChar(TempString, TempString16);
            CFont::PrintString(88.0f, RsGlobal.screenHeight - extraOffset - CFont::GetHeight(false) * 0.8f,
                               TempString16);

            CVector posn = FindPlayerCoors(-1);
            sprintf(TempString, "Player: X:%4.0f Y:%4.0f Z:%.1f", posn.x, posn.y, posn.z);
            AsciiToGxtChar(TempString, TempString16);
            CFont::PrintString(RsGlobal.screenWidth * 0.5f,
                               RsGlobal.screenHeight - extraOffset - CFont::GetHeight(false) * 0.8f, TempString16);

            sprintf(TempString, "Version: %s", versionString);
            AsciiToGxtChar(TempString, TempString16);
            CFont::PrintString(RsGlobal.screenWidth - 88, RsGlobal.screenHeight - CFont::GetHeight(false) * 0.8f,
                               TempString16);
        }
    }
}
