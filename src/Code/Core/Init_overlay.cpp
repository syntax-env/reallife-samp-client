#include "Game.h"
#include "Camera.h"
#include "fileMgr.h"
#include "General.h"
#include "SurfaceTable.h"
#include "TimeCycle.h"
#include "Timer.h"
#include "../Audio/AudioEngine.h"
#include "../Collision/TempColModels.h"
#include "../Control/record.h"
#include "../FrontEnd/Frontend.h"
#include "../FrontEnd/hud.h"
#include "../FrontEnd/MobileMenu.h"
#include "../FrontEnd/TouchInterface.h"
#include "../FrontEnd/WidgetListShop.h"
#include "../Objects/BreakObject.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/PedType.h"
#include "../Peds/PopCycle.h"
#include "../Pipes/CarFXRenderer.h"
#include "../Pipes/CustomBuildingRenderer.h"
#include "../Pipes/PC_GrassRenderer.h"
#include "../Ragdoll/BoneNode.h"
#include "../Ragdoll/IKChain.h"
#include "../Renderer/font.h"
#include "../Renderer/PlayerSkin.h"
#include "../Renderer/PostEffects.h"
#include "../RwStuff/lights.h"
#include "../RwStuff/setup.h"
#include "../RwStuff/TxdStore.h"
#include "../RwStuff/VisibilityPlugins.h"
#include "../skeleton/skeleton.h"
#include "../Text/text.h"
#include "../Vehicles/handlingMgr.h"
#include "../Vehicles/VehicleAnimGroupData.h"
#include "inifile.h"
#include "ModelIndices.h"
#include "Pad.h"
#include "Placeable.h"
#include "Pools.h"
#include "QuadTree.h"
#include "references.h"
#include "Debug.h"
#include "World.h"
#include "player.h"
#include "FileLoader.h"
#include "Stats.h"
#include "Clock.h"
#include "ropes.h"
#include "zones.h"
#include "user.h"
#include "Renderer.h"
#include "../Animation/AnimManager.h"
#include "../Animation/CutsceneMgr.h"
#include "../Audio/audiozones.h"
#include "../Clothes/clothes.h"
#include "../Collision/Collision.h"
#include "../Control/bridge.h"
#include "../Control/carctrl.h"
#include "../Control/cheat.h"
#include "../Control/conversations.h"
#include "../Control/darkel.h"
#include "../Control/entryexits.h"
#include "../Control/gamelogic.h"
#include "../Control/gangwars.h"
#include "../Control/garages.h"
#include "../Control/pathfind.h"
#include "../Control/pickups.h"
#include "../Control/restart.h"
#include "../Control/roadblocks.h"
#include "../Control/script.h"
#include "../Control/setpieces.h"
#include "../Control/shopping.h"
#include "../Control/stuntjump.h"
#include "../Control/tag.h"
#include "../Effects/fx.h"
#include "../Event/Events.h"
#include "../FrontEnd/Radar.h"
#include "../Interiors/InteriorManager.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/WeaponModelInfo.h"
#include "../Objects/ProcObjects.h"
#include "../Peds/Gangs.h"
#include "../Peds/Ped.h"
#include "../Peds/PedGroup.h"
#include "../Peds/population.h"
#include "../Pipes/PC_PlantsMgr.h"
#include "../Renderer/birds.h"
#include "../Renderer/clouds.h"
#include "../Renderer/Coronas.h"
#include "../Renderer/credits.h"
#include "../Renderer/CustomCarPlateMgr.h"
#include "../Renderer/CustomRoadsignMgr.h"
#include "../Renderer/Draw.h"
#include "../Renderer/fluff.h"
#include "../Renderer/glass.h"
#include "../Renderer/gridref.h"
#include "../Renderer/occlusion.h"
#include "../Renderer/RealTimeShadow.h"
#include "../Renderer/Shadows.h"
#include "../Renderer/skidmarks.h"
#include "../Renderer/specialfx.h"
#include "../Renderer/Streaming.h"
#include "../Renderer/watercannon.h"
#include "../Renderer/weather.h"
#include "../Renderer/zonecull.h"
#include "../Task/cover.h"
#include "../Task/TaskAttack.h"
#include "../Text/messages.h"
#include "../Vehicles/cargen.h"
#include "../Vehicles/cranes.h"
#include "../Vehicles/Heli.h"
#include "../Vehicles/WaterCreatures.h"
#include "../Vehicles/WaterLevel.h"
#include "../Weapons/Weapon.h"
#include "../Weapons/WeaponInfo.h"
#include "../Audio/PC/GameAudioEvents.h"
#include "../Weapons/WeaponEffects.h"
#include "../Maths/Maths.h"
#include "../../RWMBR/SDK/src/bacamera.h"
#include "../../RWMBR/SDK/src/baframe.h"
#include "../../RWMBR/SDK/src/baraster.h"
#include "../../RWMBR/SDK/src/plcore/bamatrix.h"
#include "../../RWMBR/SDK/src/texdb/batexdb.h"
#include "../../RWMBR/SDK/world/balight.h"
#include "../../RWMBR/SDK/world/baworld.h"
#include "../../RWMBR/SDK/world/baworobj.h"
#include <stdio.h>
#include <stdlib.h>
#include <strings.h>
#include <string.h>

// defined in handlingMgr.cpp
extern "C" char VehicleNames[210][MAX_KEYWORD_LENGTH];
// defined in Main.cpp
extern "C" char version_name[64];
void LoadingScreen(const char *pMsg, const char *pMsg2, const char *pSplashName);
// defined in MobileMenu.cpp
bool NeedsAmazonDownload();
bool UseHiDetailPlayer();
// defined in RwCam.cpp
void CameraSize(RwCamera *camera, RwRect *rect, RwReal viewWindow, RwReal aspectRatio);
void CameraDestroy(RwCamera *camera);
// defined in handy.cpp
void CreateDebugFont();
// defined in Game.cpp
extern "C" int32 gameTxdSlot;
// defined in Camera.cpp
extern "C" bool gPlayerPedVisible;
// defined in WeaponInfo.cpp
extern "C" CWeaponInfo aWeaponInfo[80];
// defined in AnimManagerData.cpp
extern "C" CAnimManager::AnimDescriptor aStdAnimDescs[191];
// defined in pathfind.cpp
extern "C" bool bDontBuildPaths;
// defined in font.cpp
extern "C" bool IsInitialized;

RwBool Initialise3D(void *param);
void GameInit();
void ValidateVersion();
bool DoHaspChecks();
void ReadPlayerCoordsFile();
RwCamera *CameraCreate(RwInt32 width, RwInt32 height, RwBool zBuffer);
RpWorld *LightsCreate(RpWorld *world);
void InitModelIndices();

RwBool Initialise3D(void *param)
{
    if (RsRwInitialize(param))
    {
        return CGame::InitialiseRenderWare();
    }
    return FALSE;
}

void GameInit()
{
    Initialise3D(NULL);
    CGeneral::SetRandomSeed(RsTimer());
}

// peds.col hides a version string: every 100th byte from offset 100, each plus 23. It must start with pGta3, and what
// follows that is the version name; anything else stops the game here
void ValidateVersion()
{
    char buffer[128];
    const char *pGta3 = "grandtheftauto3";
    u_native id = CFileMgr::OpenFile("models\\coll\\peds.col", "rb");
    int32 i = 0;

    if (id)
    {
        CFileMgr::Seek(id, 100, 0);
        // the increment is before the Seek (arm64's line table: 484, then the Seek at 485)
        while (i < 128)
        {
            CFileMgr::ReadBytes(id, &buffer[i], 1);
            buffer[i] -= 23;
            if (buffer[i] == 0)
                break;
            i++;
            CFileMgr::Seek(id, 99, 1);
        }
        if (strncmp(buffer, pGta3, 15) == 0)
        {
            strncpy(version_name, &buffer[15], 64);
            CFileMgr::CloseFile(id);
            return;
        }
    }
    LoadingScreen("Invalid version", NULL, NULL);
    while (1)
        ;
}

bool CGame::InitialiseRenderWare()
{
    RwBBox bbox;

    ValidateVersion();

    CTxdStore::Initialise();
    CVisibilityPlugins::Initialise();

    TextureDatabaseRuntime::Load("mobile", false, DF_Default);
    TextureDatabaseRuntime::Load("txd", false, DF_Default);
    TextureDatabaseRuntime::Load("gta3", false, DF_Default);
    TextureDatabaseRuntime::Load("gta_int", false, DF_Default);
    TextureDatabaseRuntime::Load("cutscene", false, DF_Default);
    if (UseHiDetailPlayer())
        TextureDatabaseRuntime::Load("playerhi", false, DF_PVR);
    else
        TextureDatabaseRuntime::Load("player", false, DF_PVR);
    TextureDatabaseRuntime::Load("menu", false, DF_PVR);
#ifdef SAMP_BUILD
    TextureDatabaseRuntime::Load("samp", false, DF_ETC);
    TextureDatabaseRuntime::Load("reallife", false, DF_Default);
#endif

    Scene.camera = CameraCreate(RsGlobal.screenWidth, RsGlobal.screenHeight, TRUE);
    if (Scene.camera == NULL)
        return false;

    TheCamera.Init();
    TheCamera.SetRwCamera(Scene.camera);

    RwCameraSetFarClipPlane(Scene.camera, 2000.0f);
    RwCameraSetNearClipPlane(Scene.camera, 0.9f);

    CameraSize(Scene.camera, NULL, DEFAULT_VIEWWINDOW, DEFAULT_ASPECTRATIO);

    bbox.sup.x = bbox.sup.y = bbox.sup.z = 10000.0f;
    bbox.inf.x = bbox.inf.y = bbox.inf.z = -10000.0f;

    Scene.world = RpWorldCreate(&bbox);
    if (Scene.world == NULL)
    {
        CameraDestroy(Scene.camera);
        Scene.camera = NULL;
        return false;
    }

    RpWorldAddCamera(Scene.world, Scene.camera);

    LightsCreate(Scene.world);

    CreateDebugFont();

    CFont::Initialise();
    CHud::Initialise();

    CPlayerSkin::Initialise();

    CPostEffects::Initialise();

    m_pWorkingMatrix1 = RwMatrixCreate();
    m_pWorkingMatrix2 = RwMatrixCreate();

    return true;
}

bool DoHaspChecks()
{
    return true;
}

bool CGame::InitialiseEssentialsAfterRW()
{
    TheText.Load(false);

    if (!CCarFXRenderer::Initialise())
        return false;

    if (CGrassRenderer::Initialise() != true)
        return false;

    if (!CCustomBuildingRenderer::Initialise())
        return false;

    CTimer::Initialise();

    CTouchInterface::LoadTouchControls();
    CWidgetListShop::LoadFromFile();

    return true;
}

bool CGame::InitialiseCoreDataAfterRW()
{
    CTempColModels::Initialise();
    mod_HandlingManager.Initialise();
    g_surfaceInfos.Init();
    CPedStats::Initialise();
    CTimeCycle::Initialise(false);

    CPopCycle::Initialise();
    CVehicleRecording::InitAtStartOfGame();

    if (!NeedsAmazonDownload())
    {
        if (!AudioEngine.Initialise())
            return false;
    }

    if (!g_breakMan.Init())
        return false;

    if (!g_boneNodeMan.Init())
        return false;

    // the original returns true only when the IK chain manager fails to initialise; reproduced as it is
    if (!g_ikChainMan.Init())
        return true;

    return false;
}

bool CGame::Init1(const char *pDatFile)
{
    CMaths::InitMathsTables();

    strcpy(aDatFile, pDatFile);

    CPools::Initialise();

    CPlaceable::InitMatrixArray();

    CIniFile::LoadIniFile();

    currLevel = LEVEL_GENERIC;
    currArea = AREA_MAIN_MAP;

    gameTxdSlot = CTxdStore::AddTxdSlot("generic", "txd", false);
    CTxdStore::Create(gameTxdSlot);
    CTxdStore::AddRef(gameTxdSlot);

    int32 txdSlot = CTxdStore::AddTxdSlot("particle", "txd", true);
    CTxdStore::LoadTxd(txdSlot, "MODELS\\PARTICLE.TXD");
    CTxdStore::AddRef(txdSlot);

    CTxdStore::SetCurrentTxd(gameTxdSlot, NULL);

    CGameLogic::InitAtStartOfGame();
    CGangWars::InitAtStartOfGame();
    CConversations::Clear();
    CPedToPlayerConversations::Clear();

    CQuadTreeNode::InitPool();

    if (!CPlantMgr::Initialise())
        return false;

    if (!CCustomRoadsignMgr::Initialise())
        return false;

    CReferences::Init();

    CDebug::DebugInitTextBuffer();

    CTagManager::Init();
    CWeather::Init();
    CCover::Init();
    CCullZones::Init();
    COcclusion::Init();
    CCollision::Init();
    CBirds::Init();
    CEntryExitManager::Init();
    CStuntJumpManager::Init();
    CSetPieces::Init();
    CTheZones::Init();
    CUserDisplay::Init();
    CMessages::Init();

    CMessages::ClearAllMessagesDisplayedByGame(false);
    CVehicleRecording::Init();

    CRestart::Initialise();

    CWorld::Initialise();

    CAnimManager::Initialise();
    CCutsceneMgr::Initialise();

    CCarCtrl::Init();

    InitModelIndices();
    CModelInfo::Initialise();

    CPickups::Init();

    CTheCarGenerators::Init();
    CGarages::Init();
    CAudioZones::Init();

    CStreaming::InitImageList();
    CStreaming::ReadIniFile();

    ThePaths.Init();
    ThePaths.AllocatePathFindInfoMem();

    CTaskSimpleFight::LoadMeleeData();
    CCheat::ResetCheats();

    g_fx.Init();

    return true;
}

void ReadPlayerCoordsFile()
{
    char *pLine;
    CVector posn;
    u_native fid = CFileMgr::OpenFile("playercoords.txt", "r");

    if (fid)
    {
        pLine = CFileLoader::LoadLine(fid);
        if (sscanf(pLine, "%f%f%f", &posn.x, &posn.y, &posn.z) == 3)
        {
            CPed *pPlayer = CWorld::Players[0].pPed;
            if (pPlayer)
            {
                CStreaming::LoadScene(posn);
                pPlayer->SetPosition(posn);
            }
        }
        CFileMgr::CloseFile(fid);
    }
}

bool CGame::Init2(const char *pDatFile)
{
    LoadingScreen("Loading the Game", "Add Particles", NULL);

    CTheZones::PostZoneCreation();
    CEntryExitManager::PostEntryExitsCreation();

    LoadingScreen("Loading the Game", "Setup paths", NULL);

    ThePaths.PreparePathData();

    for (Int32 C = 0; C < 2; C++)
    {
        CWorld::Players[C].Clear();
    }
    CWorld::Players[0].LoadPlayerSkin();

    TestModelIndices();

    LoadingScreen("Loading the Game", "Setup water", NULL);

    CClothes::Init();
    CWaterLevel::WaterLevelInitialise();

    CDraw::SetFOV(120.0f, false);
    CDraw::SetLODDistance(500.0f);

    if (!CCustomCarPlateMgr::Initialise())
        return false;

    LoadingScreen("Loading the Game", "Setup streaming", NULL);
    CStreaming::LoadInitialVehicles();
    CStreaming::LoadInitialPeds();
    CStreaming::LoadAllRequestedModels(false);

    LoadingScreen("Loading the Game", "Load animations", NULL);
    CAnimManager::LoadAnimFiles();

    LoadingScreen("Loading the Game", "Setup streaming", NULL);
    CStreaming::LoadInitialWeapons();
    CStreaming::LoadAllRequestedModels(false);

    LoadingScreen("Loading the Game", "Ped Init", NULL);
    CPed::Initialise();

    CRenderer::Init();

    LoadingScreen("Loading the Game", "Setup game variables", NULL);
    CRadar::Initialise();
    CRadar::LoadTextures();

    LoadingScreen(NULL, NULL, NULL);
    CWeapon::InitialiseWeapons();

    CRoadBlocks::Init();

    LoadingScreen(NULL, NULL, NULL);
    CPopulation::Initialise();

    LoadingScreen(NULL, NULL, NULL);
    CWorld::PlayerInFocus = 0;
    CCoronas::Init();
    CShadows::Init();

    LoadingScreen(NULL, NULL, NULL);
    CWeaponEffects::Init();
    CSkidmarks::Init();

    CGlass::Init();
#ifndef SAMP_BUILD
    CGarages::Init_AfterRestart();
#endif

    LoadingScreen("Loading the Game", "Load scripts", NULL);

    CTheScripts::Init();

    CGangs::Initialise();

    LoadingScreen("Loading the Game", "Setup game variables", NULL);

    CClock::Initialise(1000);
    CHeli::InitHelis();
    CCranes::InitCranes();

    LoadingScreen(NULL, NULL, NULL);

    CMovingThings::Init();
    CDarkel::Init();

    LoadingScreen(NULL, NULL, NULL);

    CGridRef::Init();
    CStats::Init();

    CClouds::Init();
    CSpecialFX::Init();

    LoadingScreen(NULL, NULL, NULL);

    CRopes::Init();
    CWaterCannons::Init();

    CBridge::Init();

    CPedGroups::Init();

    CInformFriendsEventQueue::Init();

    CInformGroupEventQueue::Init();

    LoadingScreen(NULL, NULL, NULL);

    CCredits::Init();
    CShopping::Init();
    LoadingScreen(NULL, NULL, NULL);

    return true;
}

bool CGame::Init3(const char *pDatFile)
{
    LoadingScreen("Loading the Game", "Load scene", NULL);

    CPad::GetPad(0)->Clear(true, true);
    CPad::GetPad(1)->Clear(true, true);

    LoadingScreen("Loading the Game", "Procedural Interiors", NULL);
    g_interiorMan.Init();

    g_procObjMan.Init();

    g_waterCreatureMan.Init();

    g_realTimeShadowMan.Init();

    return true;
}

RwCamera *CameraCreate(RwInt32 width, RwInt32 height, RwBool zBuffer)
{
    RwCamera *camera;
    RwRect rect;

    // never used: the DWARF has the four values, no code reads them
    rect.x = 0;
    rect.y = 0;
    rect.w = width;
    rect.h = height;

    camera = RwCameraCreate();
    if (camera)
    {
        RwCameraSetFrame(camera, RwFrameCreate());
        RwCameraSetRaster(camera, RwRasterCreate(width, height, 0, rwRASTERTYPECAMERA));
        if (zBuffer)
            RwCameraSetZRaster(camera, RwRasterCreate(width, height, 0, rwRASTERTYPEZBUFFER));

        if (RwCameraGetFrame(camera) && RwCameraGetRaster(camera) && RwCameraGetRaster(camera)->parent &&
            (!zBuffer || (RwCameraGetZRaster(camera) && RwCameraGetZRaster(camera)->parent)))
        {
            return camera;
        }
    }
    CameraDestroy(camera);
    return NULL;
}

RpWorld *LightsCreate(RpWorld *world)
{
    RwFrame *frame;
    Int16 ExtraDirNum;

    if (world == NULL)
        return NULL;

    {
        RwRGBAReal color;
        RwV3d axis;

        pAmbient = RpLightCreate(rpLIGHTAMBIENT);
        RpLightSetFlags(pAmbient, rpLIGHTLIGHTATOMICS);
        color.red = 0.25f;
        color.green = 0.25f;
        color.blue = 0.2f;
        RpLightSetColor(pAmbient, &color);

        pDirect = RpLightCreate(rpLIGHTDIRECTIONAL);
        RpLightSetFlags(pDirect, rpLIGHTLIGHTATOMICS);
        color.red = 1.0f;
        color.green = 0.85f;
        color.blue = 0.45f;
        RpLightSetColor(pDirect, &color);
        RpLightSetRadius(pDirect, 2.0f);
        frame = RwFrameCreate();
        RpLightSetFrame(pDirect, frame);
        axis.x = 1.0f;
        axis.y = 1.0f;
        axis.z = 0.0f;
        RwFrameRotate(frame, &axis, 160.0f, rwCOMBINEPRECONCAT);

        RpWorldAddLight(world, pAmbient);
        RpWorldAddLight(world, pDirect);

        for (ExtraDirNum = 0; ExtraDirNum < 3; ExtraDirNum++)
        {
            pExtraDirectionals[ExtraDirNum] = RpLightCreate(rpLIGHTDIRECTIONAL);
            RpLightSetFlags(pExtraDirectionals[ExtraDirNum], 0);
            color.red = 1.0f;
            color.green = 0.5f;
            color.blue = 0.0f;
            RpLightSetColor(pExtraDirectionals[ExtraDirNum], &color);
            RpLightSetRadius(pExtraDirectionals[ExtraDirNum], 2.0f);
            frame = RwFrameCreate();
            RpLightSetFrame(pExtraDirectionals[ExtraDirNum], frame);
            RpWorldAddLight(world, pExtraDirectionals[ExtraDirNum]);
        }
    }

    return world;
}

void CFont::Initialise()
{
    int32 fontTxdId;

    ClearSpecialLanguages();
    IsInitialized = true;

    // clang folds this chain into a switch that keeps the first test's line for both compares (the line table's 1700)
    // and lowers its cases in value order (Russian, 5, before Japanese, 6); compared with ==, the int8 is loaded ldrb
    if (FrontEndMenuManager.m_PrefsLanguage == LANGUAGE_JAPANESE)
        AddJapaneseTexture();
    else if (FrontEndMenuManager.m_PrefsLanguage == LANGUAGE_RUSSIAN)
        AddRussianTexture();
    else
        AddEFIGSFont();

    LoadFontValues();

    SetScale(1.0f);
    SetSlantRefPoint(RsGlobal.screenWidth, 0.0f);
    SetSlant(0.0f);
    SetColor(CRGBA(255, 255, 255, 0));
    SetOrientation(FO_LEFT);
    SetJustify(false);
    SetWrapx(RsGlobal.screenWidth);
    SetCentreSize(RsGlobal.screenWidth);
    SetBackground(false, false);
    SetBackgroundColor(CRGBA(128, 128, 128, 128));
    SetProportional(true);
    SetFontStyle(FO_FONT_STYLE_BANK);
    SetRightJustifyWrap(0.0f);
    SetAlphaFade(255.0f);
    SetDropShadowPosition(0);

    fontTxdId = CTxdStore::AddTxdSlot("ps2btns", "txd", false);
    CTxdStore::LoadTxd(fontTxdId, "MODELS\\PCBTNS.TXD");
    CTxdStore::AddRef(fontTxdId);
    CTxdStore::PushCurrentTxd();
    CTxdStore::SetCurrentTxd(fontTxdId, NULL);
    PS2Sprite[1].SetTexture("up", "upA");
    PS2Sprite[2].SetTexture("down", "downA");
    PS2Sprite[3].SetTexture("left", "leftA");
    PS2Sprite[4].SetTexture("right", "rightA");
    CTxdStore::PopCurrentTxd();
}

// the HUD's sprites and their masks (the name and type are the DWARF's)
static sFilename WeaponFilenames[] = {
    {"fist", "fistm"},
    {"siteM16", "siteM16m"},
    {"siterocket", "siterocketm"},
    {"radardisc", "radardiscA"},
    {"radarRingPlane", "radarRingPlaneA"},
    {"skipicon", "SkipIconA"},
};

void CHud::Initialise()
{
    int32 hudTxdId = CTxdStore::AddTxdSlot("hud", "txd", false);
    CTxdStore::LoadTxd(hudTxdId, "MODELS\\HUD.TXD");
    CTxdStore::AddRef(hudTxdId);
    CTxdStore::PushCurrentTxd();
    CTxdStore::SetCurrentTxd(hudTxdId, NULL);

    for (uint8 Counter = 0; Counter < HUD_END; Counter++)
    {
        Sprites[Counter].SetTexture(WeaponFilenames[Counter].pBitmapFileName, WeaponFilenames[Counter].pMaskFileName);
    }

    CTxdStore::PopCurrentTxd();
    ReInitialise();
}

void CTempColModels::Initialise()
{
    CCollisionData *pColData;

    ms_colModelBBox.GetBoundSphere().Set(2.0f, CVector(0.0f, 0.0f, 0.0f));
    ms_colModelBBox.GetBoundBox().Set(CVector(-2.0f, -2.0f, -2.0f), CVector(2.0f, 2.0f, 2.0f));
    ms_colModelBBox.m_level = LEVEL_GENERIC;

    ms_colModelCutObj[0].GetBoundSphere().Set(2.0f, CVector(0.0f, 0.0f, 0.0f));
    ms_colModelCutObj[0].GetBoundBox().Set(CVector(-2.0f, -2.0f, -2.0f), CVector(2.0f, 2.0f, 2.0f));
    ms_colModelCutObj[0].m_level = LEVEL_GENERIC;

    ms_colModelCutObj[1].GetBoundSphere().Set(2.0f, CVector(0.0f, 0.0f, 0.0f));
    ms_colModelCutObj[1].GetBoundBox().Set(CVector(-2.0f, -2.0f, -2.0f), CVector(2.0f, 2.0f, 2.0f));
    ms_colModelCutObj[1].m_level = LEVEL_GENERIC;

    ms_colModelCutObj[2].GetBoundSphere().Set(2.0f, CVector(0.0f, 0.0f, 0.0f));
    ms_colModelCutObj[2].GetBoundBox().Set(CVector(-2.0f, -2.0f, -2.0f), CVector(2.0f, 2.0f, 2.0f));
    ms_colModelCutObj[2].m_level = LEVEL_GENERIC;

    ms_colModelCutObj[3].GetBoundSphere().Set(2.0f, CVector(0.0f, 0.0f, 0.0f));
    ms_colModelCutObj[3].GetBoundBox().Set(CVector(-2.0f, -2.0f, -2.0f), CVector(2.0f, 2.0f, 2.0f));
    ms_colModelCutObj[3].m_level = LEVEL_GENERIC;

    ms_colModelCutObj[4].GetBoundSphere().Set(2.0f, CVector(0.0f, 0.0f, 0.0f));
    ms_colModelCutObj[4].GetBoundBox().Set(CVector(-2.0f, -2.0f, -2.0f), CVector(2.0f, 2.0f, 2.0f));
    ms_colModelCutObj[4].m_level = LEVEL_GENERIC;

    ms_colModelPed1.AllocateData(3, 0, 2, 0, 0, false);
    pColData = ms_colModelPed1.GetCollisionData();
    pColData->m_pSphereArray[0].Set(0.35f, CVector(0.0f, 0.0f, 0.8f - 1.0f), SURFACE_TYPE_PED, PED_COL_SPHERE_LEG, 255);
    pColData->m_pSphereArray[1].Set(0.35f, CVector(0.0f, 0.0f, 1.2f - 1.0f), SURFACE_TYPE_PED, PED_COL_SPHERE_MID, 255);
    pColData->m_pSphereArray[2].Set(0.35f, CVector(0.0f, 0.0f, 1.6f - 1.0f), SURFACE_TYPE_PED, PED_COL_SPHERE_HEAD,
                                    255);
    pColData->m_pLineArray[0].Set(CVector(0.0f, 0.0f, 0.0f), CVector(0.0f, 0.0f, -1.0f));
    pColData->m_pLineArray[1].Set(CVector(0.0f, 0.0f, 0.0f), CVector(0.0f, 0.0f, 1.0f));
    pColData->m_nNoOfLines = 0;
    ms_colModelPed1.GetBoundSphere().Set(1.0f, CVector(0.0f, 0.0f, 0.0f));
    ms_colModelPed1.GetBoundBox().Set(CVector(-0.35f, -0.35f, -1.0f), CVector(0.35f, 0.35f, 0.95f));
    ms_colModelPed1.m_level = LEVEL_GENERIC;

    ms_colModelPed2.AllocateData(9, 0, 2, 0, 0, false);
    pColData = ms_colModelPed2.GetCollisionData();
    pColData->m_pSphereArray[0].Set(0.35f, CVector(0.0f, 0.0f, 0.8f - 1.0f), SURFACE_TYPE_PED, PED_COL_SPHERE_LEG, 255);
    pColData->m_pSphereArray[1].Set(0.35f, CVector(0.0f, 0.0f, 1.2f - 1.0f), SURFACE_TYPE_PED, PED_COL_SPHERE_MID, 255);
    pColData->m_pSphereArray[2].Set(0.35f, CVector(0.0f, 0.0f, 1.6f - 1.0f), SURFACE_TYPE_PED, PED_COL_SPHERE_HEAD,
                                    255);
    pColData->m_pSphereArray[3].Set(0.13f, CVector(0.18f, 0.35f, 0.75f), SURFACE_TYPE_PED, PED_SPHERE_UPPERARM_R, 255);
    pColData->m_pSphereArray[4].Set(0.13f, CVector(0.18f, 0.5f, 0.75f), SURFACE_TYPE_PED, PED_SPHERE_UPPERARM_R, 255);
    pColData->m_pSphereArray[5].Set(0.13f, CVector(-0.18f, 0.35f, 0.75f), SURFACE_TYPE_PED, PED_SPHERE_UPPERARM_L, 255);
    pColData->m_pSphereArray[6].Set(0.13f, CVector(-0.18f, 0.5f, 0.75f), SURFACE_TYPE_PED, PED_SPHERE_UPPERARM_L, 255);
    pColData->m_pSphereArray[7].Set(0.2f, CVector(0.0f, 0.5f, 1.45f - 1.0f), SURFACE_TYPE_PED, PED_SPHERE_LEG_R, 255);
    pColData->m_pSphereArray[8].Set(0.35f, CVector(0.0f, 0.55f, 1.2f - 1.0f), SURFACE_TYPE_PED, PED_SPHERE_MIDSECTION,
                                    255);
    pColData->m_pLineArray[0].Set(CVector(0.0f, 0.0f, 0.0f), CVector(0.0f, 0.0f, -1.0f));
    pColData->m_pLineArray[1].Set(CVector(0.0f, 0.0f, 0.0f), CVector(0.0f, 0.0f, 1.0f));
    pColData->m_nNoOfLines = 0;
    ms_colModelPed2.GetBoundSphere().Set(1.0f, CVector(0.0f, 0.0f, 0.0f));
    ms_colModelPed2.GetBoundBox().Set(CVector(-0.35f, -0.35f, -1.0f), CVector(0.35f, 0.9f, 0.95f));
    ms_colModelPed2.m_level = LEVEL_GENERIC;

    ms_colModelDoor1.AllocateData(3, 0, 0, 0, 0, false);
    pColData = ms_colModelDoor1.GetCollisionData();
    pColData->m_pSphereArray[0].Set(0.15f, CVector(0.0f, -0.25f, -0.35f), SURFACE_TYPE_CAR_PANEL, 0, 255);
    pColData->m_pSphereArray[1].Set(0.15f, CVector(0.0f, -0.95f, -0.35f), SURFACE_TYPE_CAR_PANEL, 0, 255);
    pColData->m_pSphereArray[2].Set(0.25f, CVector(0.0f, -0.6f, 0.25f), SURFACE_TYPE_CAR_PANEL, 0, 255);
    ms_colModelDoor1.GetBoundSphere().Set(1.5f, CVector(0.0f, -0.6f, 0.0f));
    ms_colModelDoor1.GetBoundBox().Set(CVector(-0.3f, 0.0f, -0.6f), CVector(0.3f, -1.2f, 0.6f));
    ms_colModelDoor1.m_level = LEVEL_GENERIC;

    ms_colModelBumper1.AllocateData(4, 0, 0, 0, 0, false);
    pColData = ms_colModelBumper1.GetCollisionData();
    pColData->m_pSphereArray[0].Set(0.15f, CVector(0.85f, -0.05f, 0.0f), SURFACE_TYPE_CAR_PANEL, 0, 255);
    pColData->m_pSphereArray[1].Set(0.15f, CVector(0.4f, 0.05f, 0.0f), SURFACE_TYPE_CAR_PANEL, 0, 255);
    pColData->m_pSphereArray[2].Set(0.15f, CVector(-0.4f, 0.05f, 0.0f), SURFACE_TYPE_CAR_PANEL, 0, 255);
    pColData->m_pSphereArray[3].Set(0.15f, CVector(-0.85f, -0.05f, 0.0f), SURFACE_TYPE_CAR_PANEL, 0, 255);
    ms_colModelBumper1.GetBoundSphere().Set(2.2f, CVector(0.0f, 0.0f, 0.0f));
    ms_colModelBumper1.GetBoundBox().Set(CVector(-1.2f, -0.3f, -0.2f), CVector(1.2f, 0.3f, 0.2f));
    ms_colModelBumper1.m_level = LEVEL_GENERIC;

    ms_colModelPanel1.AllocateData(4, 0, 0, 0, 0, false);
    pColData = ms_colModelPanel1.GetCollisionData();
    pColData->m_pSphereArray[0].Set(0.15f, CVector(0.15f, 0.45f, 0.0f), SURFACE_TYPE_CAR_PANEL, 0, 255);
    pColData->m_pSphereArray[1].Set(0.15f, CVector(0.15f, -0.45f, 0.0f), SURFACE_TYPE_CAR_PANEL, 0, 255);
    pColData->m_pSphereArray[2].Set(0.15f, CVector(-0.15f, -0.45f, 0.0f), SURFACE_TYPE_CAR_PANEL, 0, 255);
    pColData->m_pSphereArray[3].Set(0.15f, CVector(-0.15f, 0.45f, 0.0f), SURFACE_TYPE_CAR_PANEL, 0, 255);
    ms_colModelPanel1.GetBoundSphere().Set(1.4f, CVector(0.0f, 0.0f, 0.0f));
    ms_colModelPanel1.GetBoundBox().Set(CVector(-0.3f, -0.6f, -0.15f), CVector(0.3f, 0.6f, 0.15f));
    ms_colModelPanel1.m_level = LEVEL_GENERIC;

    ms_colModelBonnet1.AllocateData(4, 0, 0, 0, 0, false);
    pColData = ms_colModelBonnet1.GetCollisionData();
    pColData->m_pSphereArray[0].Set(0.2f, CVector(-0.4f, 0.1f, 0.0f), SURFACE_TYPE_CAR_PANEL, 0, 255);
    pColData->m_pSphereArray[1].Set(0.2f, CVector(-0.4f, 0.9f, 0.0f), SURFACE_TYPE_CAR_PANEL, 0, 255);
    pColData->m_pSphereArray[2].Set(0.2f, CVector(0.4f, 0.1f, 0.0f), SURFACE_TYPE_CAR_PANEL, 0, 255);
    pColData->m_pSphereArray[3].Set(0.2f, CVector(0.4f, 0.9f, 0.0f), SURFACE_TYPE_CAR_PANEL, 0, 255);
    ms_colModelBonnet1.GetBoundSphere().Set(1.7f, CVector(0.0f, 0.5f, 0.0f));
    ms_colModelBonnet1.GetBoundBox().Set(CVector(-0.7f, -0.2f, -0.3f), CVector(0.7f, 1.2f, 0.3f));
    ms_colModelBonnet1.m_level = LEVEL_GENERIC;

    ms_colModelBoot1.AllocateData(4, 0, 0, 0, 0, false);
    pColData = ms_colModelBoot1.GetCollisionData();
    pColData->m_pSphereArray[0].Set(0.2f, CVector(-0.4f, -0.1f, 0.0f), SURFACE_TYPE_CAR_PANEL, 0, 255);
    pColData->m_pSphereArray[1].Set(0.2f, CVector(-0.4f, -0.6f, 0.0f), SURFACE_TYPE_CAR_PANEL, 0, 255);
    pColData->m_pSphereArray[2].Set(0.2f, CVector(0.4f, -0.1f, 0.0f), SURFACE_TYPE_CAR_PANEL, 0, 255);
    pColData->m_pSphereArray[3].Set(0.2f, CVector(0.4f, -0.6f, 0.0f), SURFACE_TYPE_CAR_PANEL, 0, 255);
    ms_colModelBoot1.GetBoundSphere().Set(1.4f, CVector(0.0f, -0.4f, 0.0f));
    ms_colModelBoot1.GetBoundBox().Set(CVector(-0.7f, -0.9f, -0.3f), CVector(0.7f, 0.2f, 0.3f));
    ms_colModelBoot1.m_level = LEVEL_GENERIC;

    ms_colModelWheel1.AllocateData(2, 0, 0, 0, 0, false);
    pColData = ms_colModelWheel1.GetCollisionData();
    pColData->m_pSphereArray[0].Set(0.35f, CVector(-0.3f, 0.0f, 0.0f), SURFACE_TYPE_WHEELBASE, 0, 255);
    pColData->m_pSphereArray[1].Set(0.35f, CVector(0.3f, 0.0f, 0.0f), SURFACE_TYPE_WHEELBASE, 0, 255);
    ms_colModelWheel1.GetBoundSphere().Set(1.4f, CVector(0.0f, 0.0f, 0.0f));
    ms_colModelWheel1.GetBoundBox().Set(CVector(-0.7f, -0.4f, -0.4f), CVector(0.7f, 0.4f, 0.4f));
    ms_colModelWheel1.m_level = LEVEL_GENERIC;

    ms_colModelBodyPart1.AllocateData(2, 0, 0, 0, 0, false);
    pColData = ms_colModelBodyPart1.GetCollisionData();
    pColData->m_pSphereArray[0].Set(0.2f, CVector(0.0f, 0.0f, 0.0f), SURFACE_TYPE_PED, 0, 255);
    pColData->m_pSphereArray[1].Set(0.2f, CVector(0.8f, 0.0f, 0.0f), SURFACE_TYPE_PED, 0, 255);
    ms_colModelBodyPart1.GetBoundSphere().Set(0.7f, CVector(0.4f, 0.0f, 0.0f));
    ms_colModelBodyPart1.GetBoundBox().Set(CVector(-0.3f, -0.3f, -0.3f), CVector(1.1f, 0.3f, 0.3f));
    ms_colModelBodyPart1.m_level = LEVEL_GENERIC;

    ms_colModelBodyPart2.AllocateData(2, 0, 0, 0, 0, false);
    pColData = ms_colModelBodyPart2.GetCollisionData();
    pColData->m_pSphereArray[0].Set(0.15f, CVector(0.0f, 0.0f, 0.0f), SURFACE_TYPE_PED, 0, 255);
    pColData->m_pSphereArray[1].Set(0.15f, CVector(0.5f, 0.0f, 0.0f), SURFACE_TYPE_PED, 0, 255);
    ms_colModelBodyPart2.GetBoundSphere().Set(0.5f, CVector(0.25f, 0.0f, 0.0f));
    ms_colModelBodyPart2.GetBoundBox().Set(CVector(-0.2f, -0.2f, -0.2f), CVector(0.7f, 0.2f, 0.2f));
    ms_colModelBodyPart2.m_level = LEVEL_GENERIC;

    ms_colModelWeapon.SetBoundRadius(0.25f);
    ms_colModelWeapon.SetBoundBoxMin(CVector(-0.25f, -0.25f, -0.25f));
    ms_colModelWeapon.SetBoundBoxMax(CVector(0.25f, 0.25f, 0.25f));
}

void cHandlingDataMgr::Initialise()
{
    LoadHandlingData();
    m_fCoefficientOfRestitution = 0.1f;
    m_fWheelFriction = 0.9f;
    m_aResistanceTable[RT_AIR] = 1.0f;
    m_aResistanceTable[RT_WATER] = 0.8f;
    m_aResistanceTable[RT_ROLLING] = 0.98f;
}

void cHandlingDataMgr::LoadHandlingData()
{
    u_native fid;

    CFileMgr::SetDir("DATA");
    fid = CFileMgr::OpenFile("HANDLING.CFG", "rb");
    CFileMgr::SetDir("");

    int veh = 0;
    char *pLine;
    tHandlingData *pHand = NULL;
    tBikeHandlingData *pBikeHand = NULL;
    tFlyingHandlingData *pFlyingHand = NULL;
    tBoatHandlingData *pBoatHand = NULL;

    while ((pLine = CFileLoader::LoadLine(fid)) != NULL)
    {
        if (!strcmp(pLine, ";the end"))
            break;

        switch (pLine[0])
        {
        case ';':
            break;
        case '!':
        {
            uint8 count = 0;
            char seps[] = " \t";
            char *token;

            token = strtok(pLine, seps);
            do
            {
                switch (count)
                {
                case 1:
                    veh = FindExactWord(token, (char *)VehicleNames, MAX_KEYWORD_LENGTH, 210);
                    pBikeHand = &m_aBikeHandlingData[veh - VT_BIKE];
                    pBikeHand->nVehicleID = (tVehicleType)veh;
                    break;
                case 2:
                    pBikeHand->fLeanFwdCOMMult = atof(token);
                    break;
                case 3:
                    pBikeHand->fLeanFwdForceMult = atof(token);
                    break;
                case 4:
                    pBikeHand->fLeanBakCOMMult = atof(token);
                    break;
                case 5:
                    pBikeHand->fLeanBakForceMult = atof(token);
                    break;
                case 6:
                    pBikeHand->fMaxBankAngle = atof(token);
                    break;
                case 7:
                    pBikeHand->fFullAnimAngle = atof(token);
                    break;
                case 8:
                    pBikeHand->fDesLeanReturnFrac = atof(token);
                    break;
                case 9:
                    pBikeHand->fSpeedSteerFrac = atof(token);
                    break;
                case 10:
                    pBikeHand->fSlippySpeedSteerMult = atof(token);
                    break;
                case 11:
                    pBikeHand->fNoRiderCOMz = atof(token);
                    break;
                case 12:
                    pBikeHand->fWheelieBalancePoint = atof(token);
                    break;
                case 13:
                    pBikeHand->fStoppieBalancePoint = atof(token);
                    break;
                case 14:
                    pBikeHand->fWheelieSteerMult = atof(token);
                    break;
                case 15:
                    pBikeHand->fRearBalanceMult = atof(token);
                    break;
                case 16:
                    pBikeHand->fFrontBalanceMult = atof(token);
                    break;
                }
                token = strtok(NULL, seps);
                count++;
            } while (token);
            ConvertBikeDataToGameUnits(pBikeHand);
        }
        break;
        case '$':
        {
            uint8 count = 0;
            char seps[] = " \t";
            char *token;

            token = strtok(pLine, seps);
            do
            {
                switch (count)
                {
                case 1:
                    veh = FindExactWord(token, (char *)VehicleNames, MAX_KEYWORD_LENGTH, 210);
                    pFlyingHand = &m_aFlyingHandlingData[veh - VT_SEAPLANE];
                    pFlyingHand->nVehicleID = (tVehicleType)veh;
                    break;
                case 2:
                    pFlyingHand->fThrust = atof(token);
                    break;
                case 3:
                    pFlyingHand->fThrustFallOff = atof(token);
                    break;
                case 4:
                    pFlyingHand->fYawMult = atof(token);
                    break;
                case 5:
                    pFlyingHand->fYawStabilise = atof(token);
                    break;
                case 6:
                    pFlyingHand->fSideSlipMult = atof(token);
                    break;
                case 7:
                    pFlyingHand->fRollMult = atof(token);
                    break;
                case 8:
                    pFlyingHand->fRollStabilise = atof(token);
                    break;
                case 9:
                    pFlyingHand->fPitchMult = atof(token);
                    break;
                case 10:
                    pFlyingHand->fPitchStabilise = atof(token);
                    break;
                case 11:
                    pFlyingHand->fFormLiftMult = atof(token);
                    break;
                case 12:
                    pFlyingHand->fAttackLiftMult = atof(token);
                    break;
                case 13:
                    pFlyingHand->fGearUpResMult = atof(token);
                    break;
                case 14:
                    pFlyingHand->fGearDownLiftMult = atof(token);
                    break;
                case 15:
                    pFlyingHand->fWindMult = atof(token);
                    break;
                case 16:
                    pFlyingHand->fMoveRes = atof(token);
                    break;
                case 17:
                    pFlyingHand->vecTurnRes.x = atof(token);
                    break;
                case 18:
                    pFlyingHand->vecTurnRes.y = atof(token);
                    break;
                case 19:
                    pFlyingHand->vecTurnRes.z = atof(token);
                    break;
                case 20:
                    pFlyingHand->vecSpeedRes.x = atof(token);
                    break;
                case 21:
                    pFlyingHand->vecSpeedRes.y = atof(token);
                    break;
                case 22:
                    pFlyingHand->vecSpeedRes.z = atof(token);
                    break;
                }
                token = strtok(NULL, seps);
                count++;
            } while (token);
        }
        break;
        case '%':
        {
            uint8 count = 0;
            char seps[] = " \t";
            char *token;

            token = strtok(pLine, seps);
            do
            {
                switch (count)
                {
                case 1:
                    veh = FindExactWord(token, (char *)VehicleNames, MAX_KEYWORD_LENGTH, 210);
                    pBoatHand = GetBoatPointer(veh);
                    pBoatHand->nVehicleID = (tVehicleType)veh;
                    break;
                case 2:
                    pBoatHand->fThrustOffsetY = atof(token);
                    break;
                case 3:
                    pBoatHand->fThrustOffsetZ = atof(token);
                    break;
                case 4:
                    pBoatHand->fThrustAppOffsetZ = atof(token);
                    break;
                case 5:
                    pBoatHand->fAquaplaneForce = atof(token);
                    break;
                case 6:
                    pBoatHand->fAquaplaneLimit = atof(token);
                    break;
                case 7:
                    pBoatHand->fAquaplaneOffsetY = atof(token);
                    break;
                case 8:
                    pBoatHand->fWaveAudioMult = atof(token);
                    break;
                case 9:
                    pBoatHand->vecMoveResistance.x = atof(token);
                    break;
                case 10:
                    pBoatHand->vecMoveResistance.y = atof(token);
                    break;
                case 11:
                    pBoatHand->vecMoveResistance.z = atof(token);
                    break;
                case 12:
                    pBoatHand->vecTurnResistance.x = atof(token);
                    break;
                case 13:
                    pBoatHand->vecTurnResistance.y = atof(token);
                    break;
                case 14:
                    pBoatHand->vecTurnResistance.z = atof(token);
                    break;
                case 15:
                    pBoatHand->Look_L_R_CamHeight = atof(token);
                    break;
                }
                token = strtok(NULL, seps);
                count++;
            } while (token);
        }
        break;
        case '^':
        {
            uint8 count = 0;
            char seps[] = " \t";
            char *token;
            int flag;

            int index;
            int firstGroup;
            int secondGroup;
            int flags = 0;
            int specialFlags = 0;
            float criticalAnimTimes[CVehicleAnimGroup::MAX_INOUT];
            float processDoorStartTimes[CVehicleAnimGroup::MAX_DOOR_TIMES];
            float processDoorStopTimes[CVehicleAnimGroup::MAX_DOOR_TIMES];

            token = strtok(pLine, seps);
            do
            {
                switch (count)
                {
                case 1:
                    index = atoi(token);
                    break;
                case 2:
                    firstGroup = atoi(token);
                    break;
                case 3:
                    secondGroup = atoi(token);
                    break;
                case 4:
                    flag = atoi(token);
                    if (flag)
                        flags |= 0x1;
                    break;
                case 5:
                    flag = atoi(token);
                    if (flag)
                        flags |= 0x2;
                    break;
                case 6:
                    flag = atoi(token);
                    if (flag)
                        flags |= 0x4;
                    break;
                case 7:
                    flag = atoi(token);
                    if (flag)
                        flags |= 0x8;
                    break;
                case 8:
                    flag = atoi(token);
                    if (flag)
                        flags |= 0x10;
                    break;
                case 9:
                    flag = atoi(token);
                    if (flag)
                        flags |= 0x20;
                    break;
                case 10:
                    flag = atoi(token);
                    if (flag)
                        flags |= 0x40;
                    break;
                case 11:
                    flag = atoi(token);
                    if (flag)
                        flags |= 0x80;
                    break;
                case 12:
                    flag = atoi(token);
                    if (flag)
                        flags |= 0x100;
                    break;
                case 13:
                    flag = atoi(token);
                    if (flag)
                        flags |= 0x200;
                    break;
                case 14:
                    flag = atoi(token);
                    if (flag)
                        flags |= 0x400;
                    break;
                case 15:
                    flag = atoi(token);
                    if (flag)
                        flags |= 0x800;
                    break;
                case 16:
                    flag = atoi(token);
                    if (flag)
                        flags |= 0x1000;
                    break;
                case 17:
                    flag = atoi(token);
                    if (flag)
                        flags |= 0x2000;
                    break;
                case 18:
                    flag = atoi(token);
                    if (flag)
                        flags |= 0x4000;
                    break;
                case 19:
                    flag = atoi(token);
                    if (flag)
                        flags |= 0x8000;
                    break;
                case 20:
                    flag = atoi(token);
                    if (flag)
                        flags |= 0x10000;
                    break;
                case 21:
                    flag = atoi(token);
                    if (flag)
                        flags |= 0x20000;
                    break;
                case 22:
                    criticalAnimTimes[CVehicleAnimGroup::GET_IN] = atof(token);
                    break;
                case 23:
                    criticalAnimTimes[CVehicleAnimGroup::JUMP_OUT] = atof(token);
                    break;
                case 24:
                    criticalAnimTimes[CVehicleAnimGroup::GET_OUT] = atof(token);
                    break;
                case 25:
                    criticalAnimTimes[CVehicleAnimGroup::JACKED_OUT] = atof(token);
                    break;
                case 26:
                    criticalAnimTimes[CVehicleAnimGroup::FALL_OUT] = atof(token);
                    break;
                case 27:
                    processDoorStartTimes[CVehicleAnimGroup::DOOR_TIME_OPEN_OUTSIDE] = atof(token);
                    break;
                case 28:
                    processDoorStopTimes[CVehicleAnimGroup::DOOR_TIME_OPEN_OUTSIDE] = atof(token);
                    break;
                case 29:
                    processDoorStartTimes[CVehicleAnimGroup::DOOR_TIME_CLOSE_INSIDE] = atof(token);
                    break;
                case 30:
                    processDoorStopTimes[CVehicleAnimGroup::DOOR_TIME_CLOSE_INSIDE] = atof(token);
                    break;
                case 31:
                    processDoorStartTimes[CVehicleAnimGroup::DOOR_TIME_OPEN_INSIDE] = atof(token);
                    break;
                case 32:
                    processDoorStopTimes[CVehicleAnimGroup::DOOR_TIME_OPEN_INSIDE] = atof(token);
                    break;
                case 33:
                    processDoorStartTimes[CVehicleAnimGroup::DOOR_TIME_CLOSE_OUTSIDE] = atof(token);
                    break;
                case 34:
                    processDoorStopTimes[CVehicleAnimGroup::DOOR_TIME_CLOSE_OUTSIDE] = atof(token);
                    break;
                case 35:
                    specialFlags = atoi(token);
                    break;
                }
                token = strtok(NULL, seps);
                count++;
            } while (token);

            CVehicleAnimGroup v;
            v.Set(firstGroup + ANIM_VEH_STD, secondGroup + ANIM_VEH_STD, flags, specialFlags, criticalAnimTimes,
                  processDoorStartTimes, processDoorStopTimes);
            CVehicleAnimGroupData::Set(index, v);
        }
        break;
        default:
        {
            uint8 count = 0;
            char seps[] = " \t";
            char *token;

            token = strtok(pLine, seps);
            do
            {
                switch (count)
                {
                case 0:
                    veh = FindExactWord(token, (char *)VehicleNames, MAX_KEYWORD_LENGTH, 210);
                    pHand = &m_aHandlingData[veh];
                    pHand->nVehicleID = (tVehicleType)veh;
                    break;
                case 1:
                    pHand->fMass = atof(token);
                    break;
                case 2:
                    pHand->fTurnMass = atof(token);
                    break;
                case 3:
                    pHand->fDragCoeff = atof(token);
                    break;
                case 4:
                    pHand->CentreOfMass.x = atof(token);
                    break;
                case 5:
                    pHand->CentreOfMass.y = atof(token);
                    break;
                case 6:
                    pHand->CentreOfMass.z = atof(token);
                    break;
                case 7:
                    pHand->nPercentSubmerged = atoi(token);
                    break;
                case 8:
                    pHand->fTractionMultiplier = atof(token);
                    break;
                case 9:
                    pHand->fTractionLoss = atof(token);
                    break;
                case 10:
                    pHand->fTractionBias = atof(token);
                    break;
                case 11:
                    pHand->Transmission.m_nNumberOfGears = atoi(token);
                    break;
                case 12:
                    pHand->Transmission.m_fMaxVelocity = atof(token);
                    break;
                case 13:
                    pHand->Transmission.m_fEngineAcceleration = atof(token) * 0.4;
                    break;
                case 14:
                    pHand->Transmission.m_fEngineInertia = atof(token);
                    break;
                case 15:
                    pHand->Transmission.m_nDriveType = token[0];
                    break;
                case 16:
                    pHand->Transmission.m_nEngineType = token[0];
                    break;
                case 17:
                    pHand->fBrakeDeceleration = atof(token);
                    break;
                case 18:
                    pHand->fBrakeBias = atof(token);
                    break;
                case 19:
                    pHand->bABS = atoi(token);
                    break;
                case 20:
                    pHand->fSteeringLock = atof(token);
                    break;
                case 21:
                    pHand->fSuspensionForce = atof(token);
                    break;
                case 22:
                    pHand->fSuspensionDamping = atof(token);
                    break;
                case 23:
                    pHand->fSuspensionHighSpdComDamp = atof(token);
                    break;
                case 24:
                    pHand->fSuspensionUpperLimit = atof(token);
                    break;
                case 25:
                    pHand->fSuspensionLowerLimit = atof(token);
                    break;
                case 26:
                    pHand->fSuspensionBias = atof(token);
                    break;
                case 27:
                    pHand->fSuspensionAntiDive = atof(token);
                    break;
                case 28:
                    pHand->fSeatOffsetDist = atof(token);
                    break;
                case 29:
                    pHand->fCollisionDamageMultiplier = atof(token);
                    break;
                case 30:
                    pHand->nMonetaryValue = atoi(token);
                    break;
                case 31:
                    sscanf(token, "%x", &pHand->mFlags);
                    break;
                case 32:
                    sscanf(token, "%x", &pHand->hFlags);
                    pHand->Transmission.m_nFlags = pHand->hFlags;
                    break;
                case 33:
                    pHand->HeadLightType = atoi(token);
                    break;
                case 34:
                    pHand->RearLightType = atoi(token);
                    break;
                case 35:
                    pHand->AnimGroup = atoi(token);
                    break;
                }
                token = strtok(NULL, seps);
                count++;
            } while (token);
            ConvertDataToGameUnits(pHand);
        }
        break;
        }
    }

    CFileMgr::CloseFile(fid);
}

void CPedStats::Initialise()
{
    ms_apPedStats = new CPedStats[PEDSTAT_NUM];

    for (uint16 i = 0; i < PEDSTAT_NUM; i++)
    {
        ms_apPedStats[i].m_ePedStatType = PEDSTAT_PLAYER;
        strcpy(ms_apPedStats[i].m_sPedStatName, "PLAYER");
        ms_apPedStats[i].m_fFleeDistance = 20.0f;
        ms_apPedStats[i].m_fMaxHeadingChange = 15.0f;
        ms_apPedStats[i].m_nFear = 50;
        ms_apPedStats[i].m_nTemper = 50;
        ms_apPedStats[i].m_nLawfulness = 50;
        ms_apPedStats[i].m_nSexiness = 50;
        ms_apPedStats[i].m_fAttackMult = 1.0f;
        ms_apPedStats[i].m_fDefendMult = 1.0f;
        ms_apPedStats[i].m_nStatFlags = 0;
        ms_apPedStats[i].m_iDefaultDecisionMaker = 0;
    }

    LoadPedStats();
    CDecisionMakerTypesFileLoader::LoadDefaultDecisionMaker();
}

void CPedStats::LoadPedStats()
{
    char *pLine;
    u_native fid;
    char aString[32];
    int32 nFear, nTemper, nLawfulness, nSexiness, nFlags, nDefaultDecisionMaker;
    float fFleeDist, fHeadingRate, fAttackMult, fDefendMult;

    // the DWARF: CurrentPedStat is const 43 (PEDSTAT_NUM, never used) and the index is an unsigned i (arm64's umull)
    ePedStats CurrentPedStat = PEDSTAT_NUM;
    uint32 i = 0;

    fid = CFileMgr::OpenFile("DATA\\PEDSTATS.DAT", "r");

    for (pLine = CFileLoader::LoadLine(fid); pLine; pLine = CFileLoader::LoadLine(fid))
    {
        if (*pLine == '#' || *pLine == '\0')
            continue;

        sscanf(pLine, "%s %f %f %d %d %d %d %f %f %d %d", aString, &fFleeDist, &fHeadingRate, &nFear, &nTemper,
               &nLawfulness, &nSexiness, &fAttackMult, &fDefendMult, &nFlags, &nDefaultDecisionMaker);

        ms_apPedStats[i].m_ePedStatType = (ePedStats)i;
        strcpy(ms_apPedStats[i].m_sPedStatName, aString);
        ms_apPedStats[i].m_fFleeDistance = fFleeDist;
        ms_apPedStats[i].m_fMaxHeadingChange = fHeadingRate;
        ms_apPedStats[i].m_nFear = nFear;
        ms_apPedStats[i].m_nTemper = nTemper;
        ms_apPedStats[i].m_nLawfulness = nLawfulness;
        ms_apPedStats[i].m_nSexiness = nSexiness;
        ms_apPedStats[i].m_fAttackMult = fAttackMult;
        ms_apPedStats[i].m_fDefendMult = fDefendMult;
        ms_apPedStats[i].m_nStatFlags = nFlags;
        ms_apPedStats[i].m_iDefaultDecisionMaker = nDefaultDecisionMaker;

        i++;
    }

    CFileMgr::CloseFile(fid);
}

void CDecisionMakerTypes::LoadEventIndices(int *pMap, const char *pName)
{
    int i;

    for (i = 0; i < CEventTypes::MAX_NUM_EVENT_TYPES; i++)
    {
        pMap[i] = 0;
    }

    CFileMgr::SetDir("");
    CFileMgr::SetDir("data\\decision\\");
    const u_native fileID = CFileMgr::OpenFile(pName, "r");
    CFileMgr::SetDir("");

    int index = 0;
    char line[256];

    while (CFileMgr::ReadLine(fileID, line, 256) == true)
    {
        if (line[0] != '\n' && line[0] != '\0')
        {
            int iEventType;
            char eventName[256];
            sscanf(line, "%s %d", eventName, &iEventType);
            pMap[iEventType] = index;
            index++;
        }
    }

    CFileMgr::CloseFile(fileID);
}

void CDecisionMakerTypesFileLoader::LoadDefaultDecisionMaker()
{
    CDecisionMakerTypes::GetDecisionMakerTypes()->LoadEventIndices();

    for (int8 i = 0; i < CDecisionMakerTypes::MAX_NUM_DECISION_MAKER_TYPES; i++)
    {
        UnloadDecisionMaker(i);
    }

    CDecisionMaker d;

    d.SetDefault();
    LoadDecisionMaker("RANDOM.ped", d);
    CDecisionMakerTypes::GetDecisionMakerTypes()->SetDefaultRandomPedDecisionMaker(d);

    d.SetDefault();
    LoadDecisionMaker("m_norm.ped", d);
    CDecisionMakerTypes::GetDecisionMakerTypes()->SetDefaultMissionPedDecisionMaker(d);

    d.SetDefault();
    LoadDecisionMaker("m_plyr.ped", d);
    CDecisionMakerTypes::GetDecisionMakerTypes()->SetDefaultPlayerPedDecisionMaker(d);

    d.SetDefault();
    LoadDecisionMaker("RANDOM.grp", d);
    CDecisionMakerTypes::GetDecisionMakerTypes()->SetDefaultRandomPedGroupDecisionMaker(d);

    d.SetDefault();
    LoadDecisionMaker("MISSION.grp", d);
    CDecisionMakerTypes::GetDecisionMakerTypes()->SetDefaultMissionPedGroupDecisionMaker(d);

    LoadDecisionMaker("GangMbr.ped", 0, false, -1);
    LoadDecisionMaker("Cop.ped", 0, false, -1);
    LoadDecisionMaker("R_Norm.ped", 0, false, -1);
    LoadDecisionMaker("R_Tough.ped", 0, false, -1);
    LoadDecisionMaker("R_Weak.ped", 0, false, -1);
    LoadDecisionMaker("Fireman.ped", 0, false, -1);
    LoadDecisionMaker("m_empty.ped", 0, false, -1);
    LoadDecisionMaker("Indoors.ped", 0, false, -1);

    LoadDecisionMaker("RANDOM.grp", 1, false, -1);
    LoadDecisionMaker("RANDOM2.grp", 1, false, -1);
}

void CTimeCycle::Initialise(bool bPalFile)
{
    int32 nAmbR, nAmbG, nAmbB, nAmbR_Obj, nAmbG_Obj, nAmbB_Obj, nSkyTopR, nSkyTopG, nSkyTopB, nSkyBotR, nSkyBotG,
        nSkyBotB;
    int32 nDirR, nDirG, nDirB, nSunCoreR, nSunCoreG, nSunCoreB, nSunCoronaR, nSunCoronaG, nSunCoronaB;
    float fSunSize, fSpriteSize, fSpriteBrightness, fFarClip, fFogStart, fLightsOnGroundBrightness;
    Int32 nShadowStrength, nLightShadowStrength, nPoleShadowStrength, nCloudR, nCloudG, nCloudB;
    Int32 nFluffBotR, nFluffBotG, nFluffBotB, nHighLightMinIntensity, nWaterFogAlpha;
    float fWaterRed, fWaterGreen, fWaterBlue, fWaterAlpha;
    float fPostFx1Red, fPostFx1Green, fPostFx1Blue, fPostFx1Alpha;
    float fPostFx2Red, fPostFx2Green, fPostFx2Blue, fPostFx2Alpha;
    float fCloudAlpha;
    float fDirLightMult = 1.28f;
    u_native fid;
    int i;
    Int16 Weathers;
    char *pLine;

    CFileMgr::SetDir("DATA");
    fid = CFileMgr::OpenFile("TIMECYC.DAT", "rb");
    CFileMgr::SetDir("");

    for (i = 0; i < 23; i++)
    {
        for (Weathers = 0; Weathers < 8; Weathers++)
        {
            while ((pLine = CFileLoader::LoadLine(fid)) && (pLine[0] == '/' || pLine[0] == '\0'))
                ;

            sscanf(pLine,
                   "%d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %f %f %f %d %d %d %f %f %f %d %d %d "
                   "%d %d %d %f %f %f %f  %f %f %f %f  %f %f %f %f %f %d %d %f",
                   &nAmbR, &nAmbG, &nAmbB, &nAmbR_Obj, &nAmbG_Obj, &nAmbB_Obj, &nDirR, &nDirG, &nDirB, &nSkyTopR,
                   &nSkyTopG, &nSkyTopB, &nSkyBotR, &nSkyBotG, &nSkyBotB, &nSunCoreR, &nSunCoreG, &nSunCoreB,
                   &nSunCoronaR, &nSunCoronaG, &nSunCoronaB, &fSunSize, &fSpriteSize, &fSpriteBrightness,
                   &nShadowStrength, &nLightShadowStrength, &nPoleShadowStrength, &fFarClip, &fFogStart,
                   &fLightsOnGroundBrightness, &nCloudR, &nCloudG, &nCloudB, &nFluffBotR, &nFluffBotG, &nFluffBotB,
                   &fWaterRed, &fWaterGreen, &fWaterBlue, &fWaterAlpha, &fPostFx1Alpha, &fPostFx1Red, &fPostFx1Green,
                   &fPostFx1Blue, &fPostFx2Alpha, &fPostFx2Red, &fPostFx2Green, &fPostFx2Blue, &fCloudAlpha,
                   &nHighLightMinIntensity, &nWaterFogAlpha, &fDirLightMult);

            m_nAmbientRed[Weathers][i] = nAmbR;
            m_nAmbientGreen[Weathers][i] = nAmbG;
            m_nAmbientBlue[Weathers][i] = nAmbB;
            m_nAmbientRed_Obj[Weathers][i] = nAmbR_Obj;
            m_nAmbientGreen_Obj[Weathers][i] = nAmbG_Obj;
            m_nAmbientBlue_Obj[Weathers][i] = nAmbB_Obj;
            m_nSkyTopRed[Weathers][i] = nSkyTopR;
            m_nSkyTopGreen[Weathers][i] = nSkyTopG;
            m_nSkyTopBlue[Weathers][i] = nSkyTopB;
            m_nSkyBottomRed[Weathers][i] = nSkyBotR;
            m_nSkyBottomGreen[Weathers][i] = nSkyBotG;
            m_nSkyBottomBlue[Weathers][i] = nSkyBotB;
            m_nSunCoreRed[Weathers][i] = nSunCoreR;
            m_nSunCoreGreen[Weathers][i] = nSunCoreG;
            m_nSunCoreBlue[Weathers][i] = nSunCoreB;
            m_nSunCoronaRed[Weathers][i] = nSunCoronaR;
            m_nSunCoronaGreen[Weathers][i] = nSunCoronaG;
            m_nSunCoronaBlue[Weathers][i] = nSunCoronaB;
            m_fSunSize[Weathers][i] = fSunSize * 10.0f + 0.5f;
            m_fSpriteSize[Weathers][i] = fSpriteSize * 10.0f + 0.5f;
            m_fSpriteBrightness[Weathers][i] = fSpriteBrightness * 10.0f + 0.5f;
            m_nShadowStrength[Weathers][i] = nShadowStrength;
            m_nLightShadowStrength[Weathers][i] = nLightShadowStrength;
            m_nPoleShadowStrength[Weathers][i] = nPoleShadowStrength;
            m_fFarClip[Weathers][i] = fFarClip;
            m_fFogStart[Weathers][i] = fFogStart;
            m_fLightsOnGroundBrightness[Weathers][i] = fLightsOnGroundBrightness * 10.0f + 0.5f;
            m_nLowCloudsRed[Weathers][i] = nCloudR;
            m_nLowCloudsGreen[Weathers][i] = nCloudG;
            m_nLowCloudsBlue[Weathers][i] = nCloudB;
            m_nFluffyCloudsBottomRed[Weathers][i] = nFluffBotR;
            m_nFluffyCloudsBottomGreen[Weathers][i] = nFluffBotG;
            m_nFluffyCloudsBottomBlue[Weathers][i] = nFluffBotB;
            m_fWaterRed[Weathers][i] = fWaterRed;
            m_fWaterGreen[Weathers][i] = fWaterGreen;
            m_fWaterBlue[Weathers][i] = fWaterBlue;
            m_fWaterAlpha[Weathers][i] = fWaterAlpha;
            m_fPostFx1Red[Weathers][i] = fPostFx1Red;
            m_fPostFx1Green[Weathers][i] = fPostFx1Green;
            m_fPostFx1Blue[Weathers][i] = fPostFx1Blue;
            m_fPostFx2Red[Weathers][i] = fPostFx2Red;
            m_fPostFx2Green[Weathers][i] = fPostFx2Green;
            m_fPostFx2Blue[Weathers][i] = fPostFx2Blue;
            m_fPostFx1Alpha[Weathers][i] = fPostFx1Alpha;
            m_fPostFx2Alpha[Weathers][i] = fPostFx2Alpha;
            m_fCloudAlpha[Weathers][i] = fCloudAlpha;
            m_nHighLightMinIntensity[Weathers][i] = nHighLightMinIntensity;
            m_nWaterFogAlpha[Weathers][i] = nWaterFogAlpha;
            m_nDirectionalMult[Weathers][i] = fDirLightMult * 100.0f;
        }
    }

    CFileMgr::CloseFile(fid);

    fid = CFileMgr::OpenFile("data/colorcycle.dat", "rb");

    // the counters swap roles here: Weathers (Int16) counts the hours and i (int) the weathers. The inner loop's exit
    // compare is at 3745:17, `<` of `for (i = 0; i < 8; i++)`, and with Weathers as the outer counter the inner IV's
    // use list (which LSR expands the colour addresses from) comes out as the original's
    for (Weathers = 0; Weathers < 23; Weathers++)
    {
        for (i = 0; i < 8; i++)
        {
            pLine = CFileLoader::LoadLine(fid);

            sscanf(pLine, "%f %f %f %f %f %f %f %f %f %f %f %f", &m_vRedGrade[i][Weathers].x,
                   &m_vRedGrade[i][Weathers].y, &m_vRedGrade[i][Weathers].z, &m_vRedGrade[i][Weathers].w,
                   &m_vGreenGrade[i][Weathers].x, &m_vGreenGrade[i][Weathers].y, &m_vGreenGrade[i][Weathers].z,
                   &m_vGreenGrade[i][Weathers].w, &m_vBlueGrade[i][Weathers].x, &m_vBlueGrade[i][Weathers].y,
                   &m_vBlueGrade[i][Weathers].z, &m_vBlueGrade[i][Weathers].w);

            float redAmt = m_vRedGrade[i][Weathers].x + m_vRedGrade[i][Weathers].y + m_vRedGrade[i][Weathers].z;
            m_vRedGrade[i][Weathers].w -= redAmt > 1.7f ? (redAmt - 1.7f) * 0.13f : 0.0f;
            float greenAmt = m_vGreenGrade[i][Weathers].x + m_vGreenGrade[i][Weathers].y + m_vGreenGrade[i][Weathers].z;
            m_vGreenGrade[i][Weathers].w -= greenAmt > 1.7f ? (greenAmt - 1.7f) * 0.13f : 0.0f;
            float blueAmt = m_vBlueGrade[i][Weathers].x + m_vBlueGrade[i][Weathers].y + m_vBlueGrade[i][Weathers].z;
            m_vBlueGrade[i][Weathers].w -= blueAmt > 1.7f ? (blueAmt - 1.7f) * 0.13f : 0.0f;

            m_vRedGrade[i][Weathers] *= 0.67f;
            m_vGreenGrade[i][Weathers] *= 0.67f;
            m_vBlueGrade[i][Weathers] *= 0.67f;
        }
    }

    CFileMgr::CloseFile(fid);

    // the direction folds to constants; what it was computed from isn't known
    m_vecDirnLightToSun.x = -0.49999997f;
    m_vecDirnLightToSun.y = -0.49999997f;
    m_vecDirnLightToSun.z = 0.70710677f;
    m_vecDirnLightToSun.Normalise();

    m_FogReduction = 0;

    m_bExtraColourOn = false;
}

void CPopCycle::Initialise()
{
    Int32 Zone, TimeOfWeek, Time;
    char *pLine;

    CFileMgr::SetDir("DATA");
    u_native fid = CFileMgr::OpenFile("POPCYCLE.DAT", "rb");
    CFileMgr::SetDir("");

    for (Zone = 0; Zone < POPCYCLE_ZONETYPES; Zone++)
    {
        for (TimeOfWeek = 0; TimeOfWeek < POPCYCLE_TIMESOFWEEK; TimeOfWeek++)
        {
            for (Time = 0; Time < 12; Time++)
            {
                while ((pLine = CFileLoader::LoadLine(fid)) && (pLine[0] == '/' || pLine[0] == '\0'))
                    ;

                Int32 nMaxNumPeds, nMaxNumCars, nPercDealers, nPercGang, nPercCops, nPercOther;
                Int32 nPercTypeGroup0, nPercTypeGroup1, nPercTypeGroup2, nPercTypeGroup3, nPercTypeGroup4,
                    nPercTypeGroup5, nPercTypeGroup6, nPercTypeGroup7, nPercTypeGroup8, nPercTypeGroup9;
                Int32 nPercTypeGroup10, nPercTypeGroup11, nPercTypeGroup12, nPercTypeGroup13, nPercTypeGroup14,
                    nPercTypeGroup15, nPercTypeGroup16, nPercTypeGroup17;

                sscanf(pLine, "%d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d", &nMaxNumPeds,
                       &nMaxNumCars, &nPercDealers, &nPercGang, &nPercCops, &nPercOther, &nPercTypeGroup0,
                       &nPercTypeGroup1, &nPercTypeGroup2, &nPercTypeGroup3, &nPercTypeGroup4, &nPercTypeGroup5,
                       &nPercTypeGroup6, &nPercTypeGroup7, &nPercTypeGroup8, &nPercTypeGroup9, &nPercTypeGroup10,
                       &nPercTypeGroup11, &nPercTypeGroup12, &nPercTypeGroup13, &nPercTypeGroup14, &nPercTypeGroup15,
                       &nPercTypeGroup16, &nPercTypeGroup17);

                m_nMaxNumPeds[Time][TimeOfWeek][Zone] = nMaxNumPeds;
                m_nMaxNumCars[Time][TimeOfWeek][Zone] = nMaxNumCars;
                m_nPercDealers[Time][TimeOfWeek][Zone] = nPercDealers;
                m_nPercGang[Time][TimeOfWeek][Zone] = nPercGang;
                m_nPercCops[Time][TimeOfWeek][Zone] = nPercCops;
                m_nPercOther[Time][TimeOfWeek][Zone] = nPercOther;
                m_nPercTypeGroup[Time][TimeOfWeek][Zone][0] = nPercTypeGroup0;
                m_nPercTypeGroup[Time][TimeOfWeek][Zone][1] = nPercTypeGroup1;
                m_nPercTypeGroup[Time][TimeOfWeek][Zone][2] = nPercTypeGroup2;
                m_nPercTypeGroup[Time][TimeOfWeek][Zone][3] = nPercTypeGroup3;
                m_nPercTypeGroup[Time][TimeOfWeek][Zone][4] = nPercTypeGroup4;
                m_nPercTypeGroup[Time][TimeOfWeek][Zone][5] = nPercTypeGroup5;
                m_nPercTypeGroup[Time][TimeOfWeek][Zone][6] = nPercTypeGroup6;
                m_nPercTypeGroup[Time][TimeOfWeek][Zone][7] = nPercTypeGroup7;
                m_nPercTypeGroup[Time][TimeOfWeek][Zone][8] = nPercTypeGroup8;
                m_nPercTypeGroup[Time][TimeOfWeek][Zone][9] = nPercTypeGroup9;
                m_nPercTypeGroup[Time][TimeOfWeek][Zone][10] = nPercTypeGroup10;
                m_nPercTypeGroup[Time][TimeOfWeek][Zone][11] = nPercTypeGroup11;
                m_nPercTypeGroup[Time][TimeOfWeek][Zone][12] = nPercTypeGroup12;
                m_nPercTypeGroup[Time][TimeOfWeek][Zone][13] = nPercTypeGroup13;
                m_nPercTypeGroup[Time][TimeOfWeek][Zone][14] = nPercTypeGroup14;
                m_nPercTypeGroup[Time][TimeOfWeek][Zone][15] = nPercTypeGroup15;
                m_nPercTypeGroup[Time][TimeOfWeek][Zone][16] = nPercTypeGroup16;
                m_nPercTypeGroup[Time][TimeOfWeek][Zone][17] = nPercTypeGroup17;
                Int32 TotalVal = 0;
                for (Int32 C = 0; C < POPCYCLE_TYPEGROUPS; C++)
                {
                    TotalVal += m_nPercTypeGroup[Time][TimeOfWeek][Zone][C];
                }
                for (Int32 C = 0; C < POPCYCLE_TYPEGROUPS; C++)
                {
                    m_nPercTypeGroup[Time][TimeOfWeek][Zone][C] =
                        m_nPercTypeGroup[Time][TimeOfWeek][Zone][C] * (100.0f / TotalVal);
                }

                Int32 HighestVal = 0, HighestC = 0;
                TotalVal = 0;
                for (Int32 C = 0; C < POPCYCLE_TYPEGROUPS; C++)
                {
                    TotalVal += m_nPercTypeGroup[Time][TimeOfWeek][Zone][C];
                    if (m_nPercTypeGroup[Time][TimeOfWeek][Zone][C] >= HighestVal)
                    {
                        HighestVal = m_nPercTypeGroup[Time][TimeOfWeek][Zone][C];
                        HighestC = C;
                    }
                }
                m_nPercTypeGroup[Time][TimeOfWeek][Zone][HighestC] += 100 - TotalVal;
            }
        }
    }

    m_nCurrentTimeIndex = 0;
    m_nCurrentTimeOfWeek = 0;
    m_pCurrZoneInfo = NULL;
    m_nCurrentZoneType = -1;

    CFileMgr::CloseFile(fid);
}

// the DWARF's file-scope constants (Init_overlay.cpp:3937 and :3939)
const float MIN_REAL_GROUND_DIST = 1.85f;
const float INIT_TARGET_ZM_CLOSE_IN = 2.08378f;

void CCamera::Init()
{
    // a byte pointer: the original clears it with __aeabi_memclr (alignment 1), where a member's address gives
    // __aeabi_memclr4. The line table splits it over two lines (the address at 3968:25, the call at 3969:15),
    // whose exact spelling is unconfirmed
    memset((uint8 *)this + sizeof(CPlaceable), 0, sizeof(CCamera) - sizeof(CPlaceable));

    TheCamera.InitialiseScriptableComponents();

    m_bPlayerWasOnBike = false;
    m_1rstPersonRunCloseToAWall = false;
    m_fPositionAlongSpline = 0.0f;
    m_bCameraJustRestored = false;
    Cams[0].Init();
    Cams[1].Init();
    Cams[2].Init();
    Cams[0].Mode = CCam::MODE_FOLLOWPED;
    Cams[1].Mode = CCam::MODE_FOLLOWPED;
    // Lines 3981-3999 (#576): the four bools at 0x3e-0x41 are one merged store at m_bVehicleSuspenHigh's line (3988,
    // two below m_bAllowShootingWith2PlayersInCar's, two above m_fMinRealGroundDist's), so at most one of the other
    // three follows it; the four Z extras are one vst1 at m_fTargetZoomOneZExtra's line (3995), the other three on
    // 3996-3998. Every placement of the three bools and order of the three Z extras the line table allows gives the
    // same code (144 tried); with all three bools after m_bVehicleSuspenHigh the DAG merges 0x224-0x230 instead
    m_bEnable1rstPersonCamCntrlsScript = false;
    m_bAllow1rstPersonWeaponsCamera = false;
    m_bCooperativeCamMode = false;
    m_bAllowShootingWith2PlayersInCar = true;

    m_bVehicleSuspenHigh = false;

    Cams[0].m_fMinRealGroundDist = MIN_REAL_GROUND_DIST;
    Cams[0].m_fTargetCloseInDist = INIT_TARGET_ZM_CLOSE_IN - MIN_REAL_GROUND_DIST;
    Cams[0].m_fTargetZoomGroundOne = -0.55f;
    Cams[0].m_fTargetZoomGroundTwo = 1.5f;
    Cams[0].m_fTargetZoomGroundThree = 3.6f;
    Cams[0].m_fTargetZoomOneZExtra = 0.06f;
    Cams[0].m_fTargetZoomTwoZExtra = -0.1f;
    Cams[0].m_fTargetZoomTwoInteriorZExtra = 0.0f;
    Cams[0].m_fTargetZoomThreeZExtra = -0.07f;
    Cams[0].m_fTargetZoomZCloseIn = 0.90040702f;

    m_bMoveCamToAvoidGeom = false;
    ClearPlayerWeaponMode();
    m_bInATunnelAndABigVehicle = false;

    Cams[0].CamTargetEntity = NULL;
    Cams[1].CamTargetEntity = NULL;
    Cams[2].CamTargetEntity = NULL;
    Cams[0].m_fCamBufferedHeight = 0.0f;
    Cams[0].m_fCamBufferedHeightSpeed = 0.0f;
    Cams[1].m_fCamBufferedHeight = 0.0f;
    Cams[1].m_fCamBufferedHeightSpeed = 0.0f;
    Cams[0].m_bCamLookingAtVector = false;
    Cams[1].m_bCamLookingAtVector = false;
    Cams[2].m_bCamLookingAtVector = false;
    Cams[0].SetPlayerVelocityFor1stPerson(0.0f);
    Cams[1].SetPlayerVelocityFor1stPerson(0.0f);
    Cams[2].SetPlayerVelocityFor1stPerson(0.0f);

    m_bHeadBob = false;
    m_fFractionInterToStopMoving = 0.25f;
    m_fFractionInterToStopCatchUp = 0.75f;
    m_fGaitSwayBuffer = 0.85f;

    m_bScriptParametersSetForInterPol = false;

    m_uiCamShakeStart = 0;
    m_fCamShakeForce = 0.0f;
    m_iModeObbeCamIsInForCar = NOT_IN_OBBE_MODE_YET;
    m_bIgnoreFadingStuffForMusic = false;
    m_bWaitForInterpolToFinish = false;
    pToGarageWeAreIn = NULL;
    pToGarageWeAreInForHackAvoidFirstPerson = NULL;
    m_bPlayerIsInGarage = false;
    m_bJustCameOutOfGarage = false;
    m_fNearClipScript = 0.9f;
    m_bUseNearClipScript = false;

    m_vecDoingSpecialInterPolation = false;
    m_bAboveGroundTrainNodesLoaded = false;
    m_bBelowGroundTrainNodesLoaded = false;

    m_ModeForTwoPlayersSeparateCars = CCam::MODE_TWOPLAYER_SEPARATE_CARS;
    m_ModeForTwoPlayersSameCarShootingAllowed = CCam::MODE_TWOPLAYER_IN_CAR_AND_SHOOTING;
    m_ModeForTwoPlayersSameCarShootingNotAllowed = CCam::MODE_BEHINDCAR;
    m_ModeForTwoPlayersNotBothInCar = CCam::MODE_TWOPLAYER;

    m_WideScreenOn = false;
    m_fFOV_Wide_Screen = 0.0f;
    m_bRestoreByJumpCut = false;
    m_nCarZoom = ZOOM_TWO;
    m_fCarZoomBase = 0.0f;
    m_nPedZoom = ZOOM_TWO;
    m_fCarZoomTotal = 0.0f;
    m_fCarZoomSmoothed = 0.0f;
    m_fPedZoomBase = 0.0f;
    m_fPedZoomTotal = 0.0f;
    m_fPedZoomSmoothed = 0.0f;
    pTargetEntity = NULL;
    if (FindPlayerVehicle(-1, false))
    {
        pTargetEntity = FindPlayerVehicle(-1, false);
    }
    else
    {
        pTargetEntity = CWorld::Players[CWorld::PlayerInFocus].pPed;
    }

    if (pTargetEntity)
    {
        REGREF(pTargetEntity, &pTargetEntity);
    }

    m_bInitialNodeFound = false;
    m_ScreenReductionPercentage = 0.0f;
    m_ScreenReductionSpeed = 0.0f;
    m_WideScreenOn = false;
    m_bWantsToSwitchWidescreenOff = false;
    WorldViewerBeingUsed = false;
    PlayerExhaustion = 1.0f;

    m_PedOrientForBehindOrInFront = 0.0f;

    if (gMobileMenu.m_WantsToRestartGame == FALSE)
    {
        m_bFading = false;
        CDraw::FadeValue = 0;
        m_fFloatingFade = 0.0f;
        m_bMusicFading = false;
        m_fTimeToFadeMusic = 0.0f;
        m_fFloatingFadeMusic = 0.0f;
        m_fMouseAccelHorzntl = 0.0025f;
        m_fMouseAccelVertical = 0.0015f;
    }

    // a separate if, not an else: line 4111's `if (` is at depth 1 (column 6), and arm64 tests FALSE first
    if (gMobileMenu.m_WantsToRestartGame == TRUE)
    {
        m_fTimeToFadeMusic = 0.0f;
    }

    m_bStartingSpline = false;
    m_iTypeOfSwitch = TRANS_INTERPOLATION;
    m_bUseScriptZoomValuePed = false;
    m_bUseScriptZoomValueCar = false;
    m_fPedZoomValueScript = 0.0f;
    m_fCarZoomValueScript = 0.0f;

    m_bUseSpecialFovTrain = false;
    m_fFovForTrain = 70.0f;

    m_iModeToGoTo = CCam::MODE_FOLLOWPED;
    m_bJust_Switched = false;
    m_bUseTransitionBeta = false;

    GetMatrix().SetScale(1.0f);
    m_bTargetJustBeenOnTrain = false;
    m_bInitialNoNodeStaticsSet = false;
    m_uiLongestTimeInMill = 5000;
    m_uiTimeLastChange = 0;

    m_bIdleOn = false;
    // after m_bIdleOn (line 4137): arm64 stores it with m_uiTimeLastChange as one 64-bit store placed after
    // m_bIdleOn's
    m_uiTimeWeLeftIdle_StillNoInput = 0;
    m_uiTimeWeEnteredIdle = 0;

    LODDistMultiplier = 1.0f;
    SetCamDirectlyBehind(false);

    m_motionBlur = 0;
    m_bGarageFixedCamPositionSet = false;
    SetMotionBlur(255, 255, 255, 0, 0);

    m_bCullZoneChecksOn = false;
    m_bFailedCullZoneTestPreviously = false;
    m_iCheckCullZoneThisNumFrames = 6;
    m_iZoneCullFrameNumWereAt = 0;

    m_CameraAverageSpeed = 0.0f;
    m_CameraSpeedSoFar = 0.0f;

    m_PreviousCameraPosition = CVector(0.0f, 0.0f, 0.0f);
    m_iWorkOutSpeedThisNumFrames = 4;
    m_iNumFramesSoFar = 0;
    m_bJustInitalised = true;
    m_uiTransitionState = 0;
    m_uiTimeTransitionStart = 0;
    m_bLookingAtPlayer = true;
    m_bLookingAtVector = false;

    m_f3rdPersonCHairMultX = 0.53f;
    m_f3rdPersonCHairMultY = 0.4f;

    m_fAvoidTheGeometryProbsTimer = 0.0f;
    m_nAvoidTheGeometryProbsDirn = 0;

    gPlayerPedVisible = true;
    m_bResetOldMatrix = true;
}

void CAnimManager::Initialise()
{
    ms_numAnimations = 0;
    ms_numAnimBlocks = 0;
    ms_numAnimAssocDefinitions = 118;
    ms_animCache.Init(50);
    ReadAnimAssociationDefinitions();
    RegisterAnimBlock("ped");
}

void CAnimManager::ReadAnimAssociationDefinitions()
{
    bool loadingAnims = false;
    char *pLine;
    u_native fid;
    char name[32];
    char file[32];
    char type[32];
    int32 numAnims;
    CAnimManager::AnimAssocDefinition *pDef = NULL;

    CFileMgr::SetDir("");
    fid = CFileMgr::OpenFile("DATA\\ANIMGRP.DAT", "rb");

    int32 j = 0;  // unused
    while ((pLine = CFileLoader::LoadLine(fid)) != NULL)
    {
        if (*pLine == '#' || *pLine == '\0')
            continue;

        if (!loadingAnims)
        {
            sscanf(pLine, "%s %s %s %d", name, file, type, &numAnims);
            pDef = AddAnimAssocDefinition(name, file, 7, numAnims, aStdAnimDescs);
            loadingAnims = true;
        }
        else
        {
            if (sscanf(pLine, "%s", name) == 1)
            {
                if (!strcmp(name, "end"))
                    loadingAnims = false;
                else
                    AddAnimToAssocDefinition(pDef, name);
            }
        }
    }

    CFileMgr::CloseFile(fid);
}

void InitModelIndices()
{
    MI_TRAFFICLIGHTS = -1;
    MI_TRAFFICLIGHTS_VERTICAL = -1;
    MI_TRAFFICLIGHTS_MIAMI = -1;
    MI_TRAFFICLIGHTS_VEGAS = -1;
    MI_TRAFFICLIGHTS_TWOVERTICAL = -1;
    MI_SINGLESTREETLIGHTS1 = -1;
    MI_SINGLESTREETLIGHTS2 = -1;
    MI_SINGLESTREETLIGHTS3 = -1;
    MI_DOUBLESTREETLIGHTS = -1;
    MI_STREETLAMP1 = -1;
    MI_STREETLAMP2 = -1;
    MODELID_CRANE_1 = -1;
    MODELID_CRANE_2 = -1;
    MODELID_CRANE_3 = -1;
    MODELID_CRANE_4 = -1;
    MODELID_CRANE_5 = -1;
    MODELID_CRANE_6 = -1;
    MI_PARKINGMETER = -1;
    MI_PARKINGMETER2 = -1;
    MI_MALLFAN = -1;
    MI_HOTELFAN_NIGHT = -1;
    MI_HOTELFAN_DAY = -1;
    MI_HOTROOMFAN = -1;
    MI_PHONEBOOTH1 = -1;
    MI_WASTEBIN = -1;
    MI_BIN = -1;
    MI_POSTBOX1 = -1;
    MI_NEWSSTAND = -1;
    MI_TRAFFICCONE = -1;
    MI_DUMP1 = -1;
    MI_ROADWORKBARRIER1 = -1;
    MI_ROADBLOCKFUCKEDCAR1 = -1;
    MI_ROADBLOCKFUCKEDCAR2 = -1;
    MI_BUSSIGN1 = -1;
    MI_NOPARKINGSIGN1 = -1;
    MI_PHONESIGN = -1;
    MI_FIRE_HYDRANT = -1;
    MI_COLLECTABLE1 = -1;
    MI_MONEY = -1;
    MI_CARMINE = -1;
    MI_NAUTICALMINE = -1;
    MI_TELLY = -1;
    MI_BRIEFCASE = -1;
    MI_GLASS1 = -1;
    MI_GLASS8 = -1;
    MI_EXPLODINGBARREL = -1;
    MI_PICKUP_ADRENALINE = -1;
    MI_PICKUP_BODYARMOUR = -1;
    MI_PICKUP_INFO = -1;
    MI_PICKUP_HEALTH = -1;
    MI_PICKUP_PROPERTY = -1;
    MI_PICKUP_PROPERTY_FORSALE = -1;
    MI_PICKUP_BONUS = -1;
    MI_PICKUP_BRIBE = -1;
    MI_PICKUP_KILLFRENZY = -1;
    MI_PICKUP_CAMERA = -1;
    MI_PICKUP_PARACHUTE = -1;
    MI_PICKUP_REVENUE = -1;
    MI_PICKUP_SAVEGAME = -1;
    MI_PICKUP_CLOTHES = -1;
    MI_PICKUP_2P_KILLFRENZY = -1;
    MI_PICKUP_2P_COOP = -1;
    MI_BOLLARDLIGHT = -1;
    MI_PARACHUTE_BACKPACK = -1;
    MI_OYSTER = -1;
    MI_HORSESHOE = -1;
    MI_LAMPPOST1 = -1;
    MI_MLAMPPOST = -1;
    MI_BARRIER1 = -1;
    MI_LITTLEHA_POLICE = -1;
    MI_TELPOLE02 = -1;
    MI_TRAFFICLIGHT01 = -1;
    MI_PARKBENCH = -1;
    MI_LIGHTBEAM = -1;
    MI_AIRPORTRADAR = -1;
    MI_RCBOMB = -1;
    MI_BEACHBALL = -1;
    MI_SANDCASTLE1 = -1;
    MI_SANDCASTLE2 = -1;
    MI_JELLYFISH = -1;
    MI_JELLYFISH01 = -1;
    MI_FISH1SINGLE = -1;
    MI_FISH1S = -1;
    MI_FISH2SINGLE = -1;
    MI_FISH2S = -1;
    MI_FISH3SINGLE = -1;
    MI_FISH3S = -1;
    MI_TURTLE = -1;
    MI_DOLPHIN = -1;
    MI_SHARK = -1;
    MI_SUBMARINE = -1;
    MI_ESCALATORSTEP = -1;
    MI_ESCALATORSTEP8 = -1;
    MI_LOUNGE_WOOD_UP = -1;
    MI_LOUNGE_TOWEL_UP = -1;
    MI_LOUNGE_WOOD_DN = -1;
    MI_LOTION = -1;
    MI_BEACHTOWEL01 = -1;
    MI_BEACHTOWEL02 = -1;
    MI_BEACHTOWEL03 = -1;
    MI_BEACHTOWEL04 = -1;
    MI_BLIMP_NIGHT = -1;
    MI_BLIMP_DAY = -1;
    MI_YT_MAIN_BODY = -1;
    MI_YT_MAIN_BODY2 = -1;
    MI_TRAFFICLIGHTS_3 = -1;
    MI_TRAFFICLIGHTS_4 = -1;
    MI_TRAFFICLIGHTS_5 = -1;
    MI_TRAFFICLIGHTS_GAY = -1;
    MI_IMY_SHASH_WALL = -1;
    MI_HYDRAULICS = -1;
    MI_STEREO_UPGRADE = -1;
    MI_BASKETBALL = -1;
    MI_POOL_CUE_BALL = -1;
    MI_PUNCHBAG = -1;
    MI_IMY_GRAY_CRATE = -1;
}

void CStreaming::ReadIniFile()
{
    char *pLine;
    char *pToken1;
    char *pToken2;
    bool memFound = false;

    u_native fid = CFileMgr::OpenFile("stream.ini", "r");

    while ((pLine = CFileLoader::LoadLine(fid)) != NULL)
    {
        if (*pLine == '\0' || *pLine == '#')
            continue;

        pToken1 = strtok(pLine, " ,\t");
        pToken2 = strtok(NULL, " ,\t");
        if (!strcasecmp(pToken1, "memory") && !memFound)
        {
            ms_memoryAvailable = atoi(pToken2) * 1024;
        }
        else if (!strcasecmp(pToken1, "devkit_memory"))
        {
            ms_memoryAvailable = atoi(pToken2) * 1024;
            memFound = true;
        }
        else if (!strcasecmp(pToken1, "vehicles"))
        {
            desiredNumVehiclesLoaded = atoi(pToken2);
        }
        else if (!strcasecmp(pToken1, "dontbuildpaths"))
        {
            bDontBuildPaths = true;
        }
        else if (!strcasecmp(pToken1, "pe_lightchangerate"))
        {
            CPostEffects::SCREEN_EXTRA_MULT_CHANGE_RATE = atof(pToken2);
        }
        else if (!strcasecmp(pToken1, "pe_lightingbasecap"))
        {
            CPostEffects::SCREEN_EXTRA_MULT_BASE_CAP = atof(pToken2);
        }
        else if (!strcasecmp(pToken1, "pe_lightingbasemult"))
        {
            CPostEffects::SCREEN_EXTRA_MULT_BASE_MULT = atof(pToken2);
        }
        else if (!strcasecmp(pToken1, "pe_leftx"))
        {
            CPostEffects::m_colourLeftUOffset = atoi(pToken2);
        }
        else if (!strcasecmp(pToken1, "pe_rightx"))
        {
            CPostEffects::m_colourRightUOffset = atoi(pToken2);
        }
        else if (!strcasecmp(pToken1, "pe_topy"))
        {
            CPostEffects::m_colourTopVOffset = atoi(pToken2);
        }
        else if (!strcasecmp(pToken1, "pe_bottomy"))
        {
            CPostEffects::m_colourBottomVOffset = atoi(pToken2);
        }
        else if (!strcasecmp(pToken1, "pe_bRadiosity"))
        {
            CPostEffects::m_bRadiosity = atoi(pToken2) != 0;
        }
    }

    CFileMgr::CloseFile(fid);
}

void CWeaponInfo::Initialise()
{
    for (int32 i = 0; i < 80; i++)
    {
        aWeaponInfo[i].m_eFireType = FIRETYPE_MELEE;
        aWeaponInfo[i].m_fTargetRange = 0.0f;
        aWeaponInfo[i].m_fWeaponRange = 0.0f;
        aWeaponInfo[i].m_modelId = -1;
        aWeaponInfo[i].m_modelId2 = -1;
        aWeaponInfo[i].m_nWeaponSlot = -1;
        aWeaponInfo[i].m_animGroup = ANIM_STD_PED;
        aWeaponInfo[i].m_nAmmo = 0;
        aWeaponInfo[i].m_nDamage = 0;
        aWeaponInfo[i].m_vecFireOffset = CVector(0.0f, 0.0f, 0.0f);
        aWeaponInfo[i].m_SkillLevel = WEAPONSKILL_STD;
        aWeaponInfo[i].m_nReqStatLevel = 0;
        aWeaponInfo[i].m_fAccuracy = 1.0f;
        aWeaponInfo[i].m_fMoveSpeed = 1.0f;
        aWeaponInfo[i].m_nFlags = 0;
        aWeaponInfo[i].m_animLoopStart = 0.0f;
        aWeaponInfo[i].m_animLoopEnd = 0.0f;
        aWeaponInfo[i].m_animFireTime = 0.0f;
        aWeaponInfo[i].m_anim2LoopStart = 0.0f;
        aWeaponInfo[i].m_anim2LoopEnd = 0.0f;
        aWeaponInfo[i].m_anim2FireTime = 0.0f;
        aWeaponInfo[i].m_animBreakoutTime = 0.0f;
        aWeaponInfo[i].m_fSpeed = 0.0f;
        aWeaponInfo[i].m_fRadius = 0.0f;
        aWeaponInfo[i].m_fLifeSpan = 0.0f;
        aWeaponInfo[i].m_fSpread = 0.0f;
        aWeaponInfo[i].m_nAimOffsetIndex = 0;
        aWeaponInfo[i].m_defaultCombo = 4;
        aWeaponInfo[i].m_nCombosAvailable = 1;
    }

    for (int32 i = 0; i < 21; i++)
    {
        ms_aWeaponAimOffsets[i].fAimFromX = 0.0f;
        ms_aWeaponAimOffsets[i].fAimFromZ = 0.0f;
        ms_aWeaponAimOffsets[i].fDuckAimX = 0.0f;
        ms_aWeaponAimOffsets[i].fDuckAimZ = 0.0f;
        ms_aWeaponAimOffsets[i].nReloadSampleA = 0;
        ms_aWeaponAimOffsets[i].nReloadSampleB = 0;
        ms_aWeaponAimOffsets[i].nReloadSampleCrouchedA = 0;
        ms_aWeaponAimOffsets[i].nReloadSampleCrouchedB = 0;
    }

    LoadWeaponData();
}

// WEAPON.DAT's lines start with what they hold: 0xa3 (a Latin-1 pound sign) a melee weapon, '$' a gun at one skill level, '%' a gun animation
// group's aim offsets and reload sounds
void CWeaponInfo::LoadWeaponData()
{
    eWeaponType WeaponType;
    int16 WeaponTypeSlot;
    char *pLine;
    bool bAssocWeaponModel = false;
    char aIdent[8];
    char aWeaponName[32], aFireType[32];
    float fRange1, fRange2;
    int32 nModelId, nModelId2;
    int32 nRSampleA, nRSampleB;
    int32 nRSampleCrouchedA, nRSampleCrouchedB;
    int32 nSlot;
    char aComboName[32];
    int32 nNumCombos;
    char aAnimGroupName[32];
    int32 nAmmo, nDamage;
    CVector vecFireOffset;
    int32 nSkillLevel, nReqStatLevel;
    float fSkillAccuracy, fSkillMoveSpeed;
    int32 nLoopStart, nLoopEnd, nFireTime;
    int32 nLoopStart2, nLoopEnd2, nFireTime2;
    int32 nBreakTime;
    int32 nFlags;
    float fSpeed, fRadius, fLifeSpan, fSpread;

    u_native fid = CFileMgr::OpenFile("DATA\\WEAPON.DAT", "rb");

    for (pLine = CFileLoader::LoadLine(fid); pLine; pLine = CFileLoader::LoadLine(fid))
    {
        if (*pLine == '#' || *pLine == '\0')
            continue;

        aWeaponName[0] = '\0';
        aFireType[0] = '\0';
        aComboName[0] = '\0';
        aAnimGroupName[0] = '\0';

        if (*pLine == '\xa3')
        {
            sscanf(pLine, "%s %s %s %f %f %d %d %d %s %d %x %s", aIdent, aWeaponName, aFireType, &fRange1, &fRange2,
                   &nModelId, &nModelId2, &nSlot, aComboName, &nNumCombos, &nFlags, aAnimGroupName);

            WeaponType = FindWeaponType(aWeaponName);

            aWeaponInfo[WeaponType].m_eFireType = FindWeaponFireType(aFireType);
            aWeaponInfo[WeaponType].m_fTargetRange = fRange1;
            aWeaponInfo[WeaponType].m_fWeaponRange = fRange2;
            aWeaponInfo[WeaponType].m_modelId = nModelId;
            aWeaponInfo[WeaponType].m_modelId2 = nModelId2;
            aWeaponInfo[WeaponType].m_nWeaponSlot = nSlot;

            aWeaponInfo[WeaponType].m_nCombosAvailable = nNumCombos;
            aWeaponInfo[WeaponType].m_defaultCombo = CTaskSimpleFight::GetComboType(aComboName);

            aWeaponInfo[WeaponType].m_nFlags = nFlags;

            if (strncmp(aAnimGroupName, "null", 4))
            {
                for (int32 i = 0; i < CAnimManager::GetNumAnimAssocDefinitions(); i++)
                {
                    if (!strcmp(aAnimGroupName, CAnimManager::GetAnimGroupName((AssocGroupId)i)))
                    {
                        aWeaponInfo[WeaponType].m_animGroup = (AssocGroupId)i;
                        break;
                    }
                }
            }
            bAssocWeaponModel = true;
        }
        else if (*pLine == '$')
        {
            fSpeed = fRadius = fLifeSpan = fSpread = 0.0f;

            sscanf(pLine, "%s %s %s %f %f %d %d %d %s %d %d %f %f %f %d %d %f %f %d %d %d %d %d %d %d %x %f %f %f %f",
                   aIdent, aWeaponName, aFireType, &fRange1, &fRange2, &nModelId, &nModelId2, &nSlot, aAnimGroupName,
                   &nAmmo, &nDamage, &vecFireOffset.x, &vecFireOffset.y, &vecFireOffset.z, &nSkillLevel, &nReqStatLevel,
                   &fSkillAccuracy, &fSkillMoveSpeed, &nLoopStart, &nLoopEnd, &nFireTime, &nLoopStart2, &nLoopEnd2,
                   &nFireTime2, &nBreakTime, &nFlags, &fSpeed, &fRadius, &fLifeSpan, &fSpread);

            WeaponType = FindWeaponType(aWeaponName);
            if (WeaponType >= WEAPONTYPE_PISTOL && WeaponType <= WEAPONTYPE_TEC9)
            {
                switch (nSkillLevel)
                {
                case WEAPONSKILL_POOR:
                    WeaponTypeSlot = WeaponType + WEAPONTYPE_LAST_WEAPONTYPE - WEAPONTYPE_PISTOL;
                    break;
                case WEAPONSKILL_STD:
                    WeaponTypeSlot = WeaponType;
                    break;
                case WEAPONSKILL_PRO:
                    WeaponTypeSlot =
                        WeaponType + WEAPONTYPE_LAST_WEAPONTYPE - WEAPONTYPE_PISTOL + NUM_WEAPON_TYPES_WITH_SKILL;
                    break;
                case WEAPONSKILL_SPECIAL:
                    WeaponTypeSlot =
                        WeaponType + WEAPONTYPE_LAST_WEAPONTYPE - WEAPONTYPE_PISTOL + 2 * NUM_WEAPON_TYPES_WITH_SKILL;
                    break;
                }
            }
            else
            {
                WeaponTypeSlot = WeaponType;
                nSkillLevel = WEAPONSKILL_STD;
            }

            aWeaponInfo[WeaponTypeSlot].m_eFireType = FindWeaponFireType(aFireType);
            aWeaponInfo[WeaponTypeSlot].m_fTargetRange = fRange1;
            aWeaponInfo[WeaponTypeSlot].m_fWeaponRange = fRange2;
            aWeaponInfo[WeaponTypeSlot].m_modelId = nModelId;
            aWeaponInfo[WeaponTypeSlot].m_modelId2 = nModelId2;
            aWeaponInfo[WeaponTypeSlot].m_nWeaponSlot = nSlot;

            aWeaponInfo[WeaponTypeSlot].m_nAmmo = nAmmo;
            aWeaponInfo[WeaponTypeSlot].m_nDamage = nDamage;
            aWeaponInfo[WeaponTypeSlot].m_vecFireOffset = vecFireOffset;
            aWeaponInfo[WeaponTypeSlot].m_SkillLevel = (eWeaponSkill)nSkillLevel;
            aWeaponInfo[WeaponTypeSlot].m_nReqStatLevel = nReqStatLevel;
            aWeaponInfo[WeaponTypeSlot].m_fAccuracy = fSkillAccuracy;
            aWeaponInfo[WeaponTypeSlot].m_fMoveSpeed = fSkillMoveSpeed;
            aWeaponInfo[WeaponTypeSlot].m_animLoopStart = nLoopStart * (1.0f / 30.0f);
            aWeaponInfo[WeaponTypeSlot].m_animLoopEnd = nLoopEnd * (1.0f / 30.0f);
            aWeaponInfo[WeaponTypeSlot].m_animFireTime = nFireTime * (1.0f / 30.0f);
            aWeaponInfo[WeaponTypeSlot].m_anim2LoopStart = nLoopStart2 * (1.0f / 30.0f);
            aWeaponInfo[WeaponTypeSlot].m_anim2LoopEnd = nLoopEnd2 * (1.0f / 30.0f);
            aWeaponInfo[WeaponTypeSlot].m_anim2FireTime = nFireTime2 * (1.0f / 30.0f);

            aWeaponInfo[WeaponTypeSlot].m_animBreakoutTime = nBreakTime * (1.0f / 30.0f);
            aWeaponInfo[WeaponTypeSlot].m_nFlags = nFlags;

            aWeaponInfo[WeaponTypeSlot].m_fSpeed = fSpeed;
            aWeaponInfo[WeaponTypeSlot].m_fRadius = fRadius;
            aWeaponInfo[WeaponTypeSlot].m_fLifeSpan = fLifeSpan;
            aWeaponInfo[WeaponTypeSlot].m_fSpread = fSpread;

            if (strncmp(aAnimGroupName, "null", 4))
            {
                for (int32 i = 0; i < CAnimManager::GetNumAnimAssocDefinitions(); i++)
                {
                    if (!strcmp(aAnimGroupName, CAnimManager::GetAnimGroupName((AssocGroupId)i)))
                    {
                        aWeaponInfo[WeaponTypeSlot].m_animGroup = (AssocGroupId)i;
                        break;
                    }
                }
            }

            if (aWeaponInfo[WeaponTypeSlot].m_animGroup >= ANIM_ATTACK_PYTHON &&
                aWeaponInfo[WeaponTypeSlot].m_animGroup <= ANIM_ATTACK_SPRAYCAN)
                aWeaponInfo[WeaponTypeSlot].m_nAimOffsetIndex =
                    aWeaponInfo[WeaponTypeSlot].m_animGroup - ANIM_ATTACK_PYTHON;

            // a weapon's model takes the entry of the standard skill. The else and the reset at the loop's end, not at
            // its start, leave the DWARF's one value for the flag: the constant 0 of its declaration
            if (nSkillLevel == WEAPONSKILL_STD && WeaponType != WEAPONTYPE_DETONATOR)
            {
                bAssocWeaponModel = true;
            }
            else
            {
                bAssocWeaponModel = false;
            }

            // the loops' lengths, snapped to whole frames of BASE_FRAME and then shortened a little
            float BASE_FRAME = 0.02f;
            float fLoopLength = aWeaponInfo[WeaponTypeSlot].m_animLoopEnd - aWeaponInfo[WeaponTypeSlot].m_animLoopStart;
            fLoopLength = CMaths::Floor(fLoopLength / BASE_FRAME + 0.1f) * BASE_FRAME;
            fLoopLength -= 0.006f;
            aWeaponInfo[WeaponTypeSlot].m_animLoopEnd = aWeaponInfo[WeaponTypeSlot].m_animLoopStart + fLoopLength;

            fLoopLength = aWeaponInfo[WeaponTypeSlot].m_anim2LoopEnd - aWeaponInfo[WeaponTypeSlot].m_anim2LoopStart;
            fLoopLength = CMaths::Floor(fLoopLength / BASE_FRAME + 0.1f) * BASE_FRAME;
            fLoopLength -= 0.006f;
            aWeaponInfo[WeaponTypeSlot].m_anim2LoopEnd = aWeaponInfo[WeaponTypeSlot].m_anim2LoopStart + fLoopLength;
        }
        else if (*pLine == '%')
        {
            sscanf(pLine, "%s %s %f %f %f %f %d %d %d %d", aIdent, aAnimGroupName, &vecFireOffset.x, &vecFireOffset.z,
                   &fRange1, &fRange2, &nRSampleA, &nRSampleB, &nRSampleCrouchedA, &nRSampleCrouchedB);
            int32 nFindAnimGroup;
            for (nFindAnimGroup = 0; nFindAnimGroup < CAnimManager::GetNumAnimAssocDefinitions(); nFindAnimGroup++)
            {
                if (!strcmp(aAnimGroupName, CAnimManager::GetAnimGroupName((AssocGroupId)nFindAnimGroup)))
                    break;
            }
            nFindAnimGroup -= ANIM_ATTACK_PYTHON;
            ms_aWeaponAimOffsets[nFindAnimGroup].fAimFromX = vecFireOffset.x;
            ms_aWeaponAimOffsets[nFindAnimGroup].fAimFromZ = vecFireOffset.z;
            ms_aWeaponAimOffsets[nFindAnimGroup].fDuckAimX = fRange1;
            ms_aWeaponAimOffsets[nFindAnimGroup].fDuckAimZ = fRange2;
            ms_aWeaponAimOffsets[nFindAnimGroup].nReloadSampleA = nRSampleA;
            ms_aWeaponAimOffsets[nFindAnimGroup].nReloadSampleB = nRSampleB;
            ms_aWeaponAimOffsets[nFindAnimGroup].nReloadSampleCrouchedA = nRSampleCrouchedA;
            ms_aWeaponAimOffsets[nFindAnimGroup].nReloadSampleCrouchedB = nRSampleCrouchedB;
        }
        else
        {
            sscanf(pLine, "%s", aWeaponName);
            if (!strncmp(aWeaponName, "ENDWEAPONDATA", 13))
                break;
        }

        if (bAssocWeaponModel && nModelId > 0)
        {
            CWeaponModelInfo *pModelInfo = (CWeaponModelInfo *)CModelInfo::GetModelInfo(nModelId);
            pModelInfo->SetWeaponInfo(WeaponType);
        }
        bAssocWeaponModel = false;
    }

    CFileMgr::CloseFile(fid);
}

eFireType CWeaponInfo::FindWeaponFireType(const char *pString)
{
    if (!strcmp(pString, "MELEE"))
        return FIRETYPE_MELEE;
    else if (!strcmp(pString, "INSTANT_HIT"))
        return FIRETYPE_INSTANT_HIT;
    else if (!strcmp(pString, "PROJECTILE"))
        return FIRETYPE_PROJECTILE;
    else if (!strcmp(pString, "AREA_EFFECT"))
        return FIRETYPE_AREA_EFFECT;
    else if (!strcmp(pString, "CAMERA"))
        return FIRETYPE_CAMERA;
    else if (!strcmp(pString, "USE"))
        return FIRETYPE_USE;

    return FIRETYPE_INSTANT_HIT;
}

void CPopulation::LoadPedGroups()
{
    u_native fd;
    char line[1024];
    char modelname[256];
    int32 start, end;
    int32 pedgrp, i, pedsingroup;
    CBaseModelInfo *pModelInfo;

    CFileMgr::ChangeDir("\\DATA\\");
    fd = CFileMgr::OpenFile("PEDGRP.DAT", "r");
    CFileMgr::ChangeDir("\\");

    pedgrp = 0;
    while (CFileMgr::ReadLine(fd, line, sizeof(line)) == true)
    {
        bool bIsAGroup = false;

        for (i = 0; line[i] != '\n'; i++)
        {
            if (line[i] == ',' || line[i] == '\r')
                line[i] = ' ';
        }
        line[i] = '\0';

        start = 0;
        pedsingroup = 0;
        for (i = 0; i < 21; i++)
        {
            while (line[start] != '\0' && line[start] <= ' ')
                start++;

            if (line[start] == '#')
                break;

            end = start;
            while (line[end] > ' ')
                end++;

            if (start == end)
                break;

            strncpy(modelname, &line[start], end - start);
            modelname[end - start] = '\0';

            Int32 MI;
            pModelInfo = CModelInfo::GetModelInfo(modelname, &MI);
            if (pModelInfo)
            {
                SetPedGroupPed(pedgrp, pedsingroup, MI);
                pedsingroup++;
            }
            bIsAGroup = true;

            start = end;
        }

        if (bIsAGroup)
        {
            SetNumPedsInGroup(pedgrp, pedsingroup);
            for (i = pedsingroup; i < 21; i++)
                SetPedGroupPedIsEmpty(pedgrp, i);
            pedgrp++;
        }
    }

    CFileMgr::CloseFile(fd);
}

void CPopulation::LoadCarGroups()
{
    char line[1024];
    char modelname[256];
    int32 start, end;
    // i before carsingroup: mem2reg then promotes carsingroup first, and arm64 gets the original's loop phi order
    // (carsingroup zeroed before i ahead of the loop). The DWARF doesn't record the order within the line.
    int32 cargrp, i, carsingroup;
    CBaseModelInfo *pModelInfo;

    CFileMgr::ChangeDir("\\DATA\\");
    u_native fd = CFileMgr::OpenFile("CARGRP.DAT", "r");
    CFileMgr::ChangeDir("\\");

    cargrp = 0;
    while (CFileMgr::ReadLine(fd, line, sizeof(line)) == true)
    {
        for (i = 0; line[i] != '\n'; i++)
        {
            if (line[i] == ',' || line[i] == '\r')
                line[i] = ' ';
        }
        line[i] = '\0';

        start = 0;
        carsingroup = 0;
        for (i = 0; i < 23; i++)
        {
            while (line[start] != '\0' && line[start] <= ' ')
                start++;

            if (line[start] == '#')
                break;

            end = start;
            while (line[end] > ' ')
                end++;

            if (start == end)
                break;

            strncpy(modelname, &line[start], end - start);
            modelname[end - start] = '\0';

            Int32 MI;
            pModelInfo = CModelInfo::GetModelInfo(modelname, &MI);
            if (pModelInfo)
            {
                SetCarGroupCar(cargrp, carsingroup, MI);
                carsingroup++;
            }

            start = end;
        }

        if (carsingroup > 0)
        {
            SetNumCarsInGroup(cargrp, carsingroup);
            for (; carsingroup < 23; carsingroup++)
                SetCarGroupCarIsEmpty(cargrp, carsingroup);
            cargrp++;
        }
    }

    CFileMgr::CloseFile(fd);
}

void CTaskSimpleFight::LoadMeleeData()
{
    for (int32 i = 0; i < MCOMBO_NUM - MCOMBO_UNARMED_1; i++)
    {
        m_aComboData[i].nAnimGroup = ANIM_MELEE_UNARMED_1;
        m_aComboData[i].fGroupRange = 1.5f;
        for (int32 j = 0; j < 5; j++)
        {
            m_aComboData[i].aFireTime[j] = 100.0f;
            m_aComboData[i].aComboTime[j] = 100.0f;
            m_aComboData[i].aRadius[j] = 1.0f;
            m_aComboData[i].aHitLevel[j] = MHIT_LEVEL_NUM;
            m_aComboData[i].aDamage[j] = 0;

            m_aComboData[i].aHitSound[j] = 0;
            m_aComboData[i].aAltHitSound[j] = 0;
        }
        m_aComboData[i].aGroundLoopStart = 0.0f;
        m_aComboData[i].aBlockLoopStart = 100.0f;
        m_aComboData[i].aBlockLoopEnd = 100.0f;
        m_aComboData[i].nFlags = 0;
    }

    for (int32 i = 0; i < 7; i++)
    {
        m_aHitOffset[i] = CVector(0.0f, 0.75f, 0.0f);
    }

    uint32 filePosn = 0;
    uint8 lineNo = 0;

    char aDataType[32], aTempName[32];
    float fRange;
    float fHitTime, fChainTime, fRadius;
    int32 nDamage, nFlags;
    int32 nHitSound, nAltHitSound;
    float fGroundLoop;
    CVector vecHitLevel;

    u_native fid = CFileMgr::OpenFile("DATA\\melee.dat", "rb");
    char *pLine;

    int32 nCurrentCombo = 0;
    int32 nCurrentLine = 0;
    int32 nCurrentAttack = 0;
    bool bReadingCombo = false;
    bool bReadingLevels = false;

    while ((pLine = CFileLoader::LoadLine(fid)) != NULL)
    {
        if (*pLine == '#' || *pLine == '\0')
            continue;

        if (!strncmp(pLine, "END_MELEE_DATA", 14))
            break;

        if (bReadingCombo || bReadingLevels)
        {
            if (!strncmp(pLine, "END_COMBO", 9))
            {
                if (bReadingCombo)
                    nCurrentCombo++;
                bReadingCombo = false;
                bReadingLevels = false;
                nCurrentLine = 0;
            }
            else if (bReadingLevels)
            {
                sscanf(pLine, "%s %f %f %f", aDataType, &vecHitLevel.x, &vecHitLevel.y, &vecHitLevel.z);
                m_aHitOffset[nCurrentLine] = vecHitLevel;
                nCurrentLine++;
            }
            else
            {
                nCurrentLine++;
                switch (nCurrentLine)
                {
                case 1:
                    sscanf(pLine, "%s %s", aDataType, aTempName);
                    for (int32 i = 0; i < CAnimManager::GetNumAnimAssocDefinitions(); i++)
                    {
                        if (!strcmp(aTempName, CAnimManager::GetAnimGroupName((AssocGroupId)i)))
                        {
                            m_aComboData[nCurrentCombo].nAnimGroup = (AssocGroupId)i;
                            break;
                        }
                    }
                    break;
                case 2:
                    sscanf(pLine, "%s %f", aDataType, &fRange);
                    m_aComboData[nCurrentCombo].fGroupRange = fRange;
                    break;
                case 3:
                case 4:
                case 5:
                case 6:
                case 7:
                    fGroundLoop = 0.0f;
                    sscanf(pLine, "%s %f %f %f %s %d %d %d %f", aDataType, &fHitTime, &fChainTime, &fRadius, aTempName,
                           &nDamage, &nHitSound, &nAltHitSound, &fGroundLoop);
                    switch (nCurrentLine)
                    {
                    case 3:
                        nCurrentAttack = 0;
                        break;
                    case 4:
                        nCurrentAttack = 1;
                        break;
                    case 5:
                        nCurrentAttack = 2;
                        break;
                    case 6:
                        nCurrentAttack = 3;
                        break;
                    case 7:
                        nCurrentAttack = 4;
                        break;
                    }

                    m_aComboData[nCurrentCombo].aFireTime[nCurrentAttack] = fHitTime * (1.0f / 30.0f);
                    m_aComboData[nCurrentCombo].aComboTime[nCurrentAttack] = fChainTime * (1.0f / 30.0f);
                    m_aComboData[nCurrentCombo].aRadius[nCurrentAttack] = fRadius;
                    m_aComboData[nCurrentCombo].aHitLevel[nCurrentAttack] = GetHitLevel(aTempName);
                    m_aComboData[nCurrentCombo].aDamage[nCurrentAttack] = nDamage;
                    m_aComboData[nCurrentCombo].aHitSound[nCurrentAttack] = GetHitSound(nHitSound);
                    m_aComboData[nCurrentCombo].aAltHitSound[nCurrentAttack] = GetHitSound(nAltHitSound);

                    if (fGroundLoop > 0.0f)
                    {
                        m_aComboData[nCurrentCombo].aGroundLoopStart = fGroundLoop * (1.0f / 30.0f);
                    }
                    break;
                case 8:
                    sscanf(pLine, "%s %f %f", aDataType, &fHitTime, &fChainTime);
                    m_aComboData[nCurrentCombo].aBlockLoopStart = fHitTime * (1.0f / 30.0f);
                    m_aComboData[nCurrentCombo].aBlockLoopEnd = fChainTime * (1.0f / 30.0f);
                    break;
                case 9:
                    sscanf(pLine, "%s %x", aDataType, &nFlags);
                    m_aComboData[nCurrentCombo].nFlags = nFlags;
                    break;
                }
            }
        }
        else
        {
            if (!strncmp(pLine, "START_COMBO", 11))
                bReadingCombo = true;
            else if (!strncmp(pLine, "START_LEVELS", 12))
                bReadingLevels = true;
        }

        // the DWARF has lineNo as a constant 0: the increment is dead, but it gives every pass that doesn't
        // `continue` one common tail (lines 5284-5291 have no code), which puts the loop's latch after the
        // '#'/'\0' test as in the original (a dead filePosn++ compiles the same)
        lineNo++;
    }

    CFileMgr::CloseFile(fid);
}

uint8 CTaskSimpleFight::GetHitLevel(const char *pString)
{
    switch (pString[0])
    {
    case 'H':
        return MHIT_LEVEL_HIGH;
    case 'L':
        return MHIT_LEVEL_LOW;
    case 'G':
        return MHIT_LEVEL_GROUND;
    case 'B':
        return MHIT_LEVEL_BEHIND;
    }

    if (!strcmp(pString, "HL"))
        return MHIT_LEVEL_HIGH_LONG;
    else if (!strcmp(pString, "LL"))
        return MHIT_LEVEL_LOW_LONG;
    else if (!strcmp(pString, "GL"))
        return MHIT_LEVEL_GROUND_LONG;

    return MHIT_LEVEL_NUM;
}

Int16 CTaskSimpleFight::GetHitSound(const int32 nHitSound)
{
    tAudioEvent AudioEvent;
    switch (nHitSound)
    {
    case 1:
        AudioEvent = AUDIO_EVENT_PED_HIT_HIGH;
        break;
    case 2:
        AudioEvent = AUDIO_EVENT_PED_HIT_LOW;
        break;
    case 3:
        AudioEvent = AUDIO_EVENT_PED_HIT_GROUND;
        break;
    case 4:
        AudioEvent = AUDIO_EVENT_PED_HIT_GROUND_KICK;
        break;
    case 5:
        AudioEvent = AUDIO_EVENT_PED_HIT_HIGH_UNARMED;
        break;
    case 6:
        AudioEvent = AUDIO_EVENT_PED_HIT_LOW_UNARMED;
        break;
    case 7:
        AudioEvent = AUDIO_EVENT_PED_HIT_MARTIAL_PUNCH;
        break;
    case 8:
        AudioEvent = AUDIO_EVENT_PED_HIT_MARTIAL_KICK;
        break;
    default:
        AudioEvent = AUDIO_EVENT_PED_HIT_LOW;
        break;
    }

    return AudioEvent;
}
