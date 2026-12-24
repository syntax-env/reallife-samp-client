#include "Game.h"
#include "fileMgr.h"
#include "FileLoader.h"
#include "localisation.h"
#include "Pad.h"
#include "player.h"
#include "World.h"
#include "Renderer.h"
#include "Camera.h"
#include "Pools.h"
#include "Timer.h"
#include "Clock.h"
#include "Stats.h"
#include "Wanted.h"
#include "user.h"
#include "zones.h"
#include "ropes.h"
#include "Fire.h"
#include "TimeCycle.h"
#include "LoadMonitor.h"
#include "../Animation/AnimManager.h"
#include "../Animation/AnimBlendHierarchy.h"
#include "../Animation/CutsceneMgr.h"
#include "../Audio/AudioEngine.h"
#include "../Audio/audiozones.h"
#include "../Collision/ColAccel.h"
#include "../Collision/ColModel.h"
#include "../Collision/Collision.h"
#include "../Collision/TempColModels.h"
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
#include "../Control/record.h"
#include "../Control/restart.h"
#include "../Control/roadblocks.h"
#include "../Control/script.h"
#include "../Control/setpieces.h"
#include "../Control/shopping.h"
#include "../Control/stuntjump.h"
#include "../Control/tag.h"
#include "../Effects/fx.h"
#include "../Event/Events.h"
#include "../FrontEnd/Frontend.h"
#include "../FrontEnd/HID.h"
#include "../FrontEnd/MobileMenu.h"
#include "../FrontEnd/MobileSettings.h"
#include "../FrontEnd/Radar.h"
#include "../FrontEnd/TouchInterface.h"
#include "../FrontEnd/hud.h"
#include "../FrontEnd/loadingscreen.h"
#include "../FrontEnd/menusystem.h"
#include "../Interiors/InteriorManager.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/AtomicModelInfo.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Objects/BreakObject.h"
#include "../Objects/ProcObjects.h"
#include "../Peds/Gangs.h"
#include "../Peds/Ped.h"
#include "../Peds/PedAttractor.h"
#include "../Peds/PedGroup.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/PedType.h"
#include "../Peds/PopCycle.h"
#include "../Peds/population.h"
#include "../Pipes/CarFXRenderer.h"
#include "../Pipes/CustomBuildingRenderer.h"
#include "../Pipes/PC_GrassRenderer.h"
#include "../Pipes/PC_PlantsMgr.h"
#include "../Ragdoll/BoneNode.h"
#include "../Ragdoll/IKChain.h"
#include "../Renderer/Coronas.h"
#include "../Renderer/CustomCarPlateMgr.h"
#include "../Renderer/CustomRoadsignMgr.h"
#include "../Renderer/Draw.h"
#include "../Renderer/PlayerSkin.h"
#include "../Renderer/PostEffects.h"
#include "../Renderer/RealTimeShadow.h"
#include "../Renderer/Shadows.h"
#include "../Renderer/Streaming.h"
#include "../Renderer/birds.h"
#include "../Renderer/clouds.h"
#include "../Renderer/fluff.h"
#include "../Renderer/font.h"
#include "../Renderer/glass.h"
#include "../Renderer/mblur.h"
#include "../Renderer/skidmarks.h"
#include "../Renderer/specialfx.h"
#include "../Renderer/sprite2d.h"
#include "../Renderer/watercannon.h"
#include "../Renderer/weather.h"
#include "../Renderer/windmodifiers.h"
#include "../Renderer/zonecull.h"
#include "../RwStuff/MemoryMgr.h"
#include "../RwStuff/TxdStore.h"
#include "../RwStuff/VisibilityPlugins.h"
#include "../RwStuff/setup.h"
#include "../SaveLoad/GenericGameStorage.h"
#include "../Task/TaskAttack.h"
#include "../Task/TaskBasic.h"
#include "../Task/TaskJumpFall.h"
#include "../Task/cover.h"
#include "../Text/messages.h"
#include "../Text/text.h"
#include "../Vehicles/Heli.h"
#include "../Vehicles/Planes.h"
#include "../Vehicles/Vehicle.h"
#include "../Vehicles/WaterCreatures.h"
#include "../Vehicles/WaterLevel.h"
#include "../Vehicles/cargen.h"
#include "../Vehicles/cranes.h"
#include "../Vehicles/train.h"
#include "../Weapons/Weapon.h"
#include "../Weapons/WeaponEffects.h"
#include "../Buildings/Building.h"
#include "Dummy.h"
#include "../../RWMBR/SDK/src/texdb/batexdb.h"
#include "../../RWMBR/SDK/world/baworld.h"
#include "../../RWMBR/SDK/world/baworobj.h"

class CAutomobile;
class CBoat;

// Which headers declare these isn't in the DWARF
extern bool gbLARiots;
extern bool gbLARiots_NoPoliceCars;
extern "C" int skipFirstMissionSave;
void Menu_ApplyAudioSettings();
bool CdStreamInit(int32 numChannels);
void CdStreamShutdown();
void CdStreamRemoveImages();
void DestroyDebugFont();
void LightsDestroy(RpWorld *pWorld);
void CameraDestroy(RwCamera *pCamera);
void LoadingScreen(const char *pMsg1, const char *pMsg2, const char *pMsg3);

uint8 CGame::bMissionPackGame;
eLevelName CGame::currLevel;
eVisibleArea CGame::currArea;
char CGame::aDatFile[32];
extern "C" CAutomobile *gpCar;
CAutomobile *gpCar;
extern "C" CBoat *gpBoat;
CBoat *gpBoat;
extern "C" int32 gameTxdSlot;
int32 gameTxdSlot;
RwMatrix *CGame::m_pWorkingMatrix1;
RwMatrix *CGame::m_pWorkingMatrix2;

static int32 gNumMemMoved;

bool CGame::InitialiseOnceBeforeRW()
{
    CMemoryMgr::Init();
    MobileSettings::Initialize();
    CLocalisation::Initialise();
    CFileMgr::Initialise();
    CdStreamInit(5);
    CPad::Initialise();
    return true;
}

void CGame::ShutdownRenderWare()
{
    int32 i;

    RwMatrixDestroy(m_pWorkingMatrix1);
    RwMatrixDestroy(m_pWorkingMatrix2);

    CLoadingScreen::Shutdown(false);
    CHud::Shutdown();
    CFont::Shutdown();

    for (i = 0; i < 2; i++)
        CWorld::Players[i].DeletePlayerSkin();

    CPlayerSkin::Shutdown();
    DestroyDebugFont();
    LightsDestroy(Scene.world);

    CVisibilityPlugins::Shutdown();

    RpWorldRemoveCamera(Scene.world, Scene.camera);

    RpWorldDestroy(Scene.world);
    CameraDestroy(Scene.camera);
    Scene.world = NULL;
    Scene.camera = NULL;

    while (TextureDatabaseRuntime::loaded.n())
    {
        TextureDatabaseRuntime::loaded[0]->Unload();
        TextureDatabaseRuntime::loaded.Remove(0);
    }

    CPostEffects::Close();
}

void CGame::FinalShutdown()
{
    ThePaths.Shutdown();
    CTempColModels::Shutdown();
    CTxdStore::Shutdown();
    CPedStats::Shutdown();
    TheText.Unload(false);
    CdStreamShutdown();
}

bool CGame::Initialise(const char *pDatFile)
{
    Init1(pDatFile);

    CColAccel::startCache();

    CFileLoader::LoadLevel("DATA\\DEFAULT.DAT");
    CFileLoader::LoadLevel(pDatFile);

    CColAccel::endCache();

    Init2(pDatFile);

    LoadingScreen("Loading the Game", "Start script", NULL);

    CTheScripts::StartTestScript();
    skipFirstMissionSave = true;
    CTheScripts::Process();
    skipFirstMissionSave = false;

    TheCamera.Process();

    Init3(pDatFile);

    return true;
}

bool CGame::Shutdown()
{
    g_breakMan.Exit();
    g_interiorMan.Exit();
    g_procObjMan.Exit();
    g_waterCreatureMan.Exit();

    CPlantMgr::Shutdown();
    CGrassRenderer::Shutdown();

    CRopes::Shutdown();
    CVehicleRecording::ShutDown();

    CTrain::Shutdown();

    CBirds::Shutdown();

    CSpecialFX::Shutdown();
    CGarages::Shutdown();

    CStuntJumpManager::Shutdown();
    CMovingThings::Shutdown();

    CWeapon::ShutdownWeapons();
    CPedType::Shutdown();

    for (Int32 C = 0; C < 2; C++)
    {
        if (CWorld::Players[C].pPed)
        {
            CWorld::Remove(CWorld::Players[C].pPed);
            delete CWorld::Players[C].pPed;
            CWorld::Players[C].pPed = NULL;
        }
        CWorld::Players[C].Clear();
    }

    CRenderer::Shutdown();
    CWorld::ShutDown();

    CEntryExitManager::Shutdown();

    g_fx.Exit();

    g_boneNodeMan.Exit();
    g_ikChainMan.Exit();

    g_realTimeShadowMan.Exit();

    CModelInfo::ShutDown();
    CAnimManager::Shutdown();
    CCutsceneMgr::Shutdown();
    CVehicleModelInfo::DeleteVehicleColourTextures();
    CVehicleModelInfo::ShutdownEnvironmentMaps();
    CRadar::Shutdown();
    CTouchInterface::DeleteAll();
    CStreaming::Shutdown();
    CTxdStore::GameShutdown();

    CCollision::Shutdown();

    CWaterLevel::Shutdown();

    CClouds::Shutdown();
    CShadows::Shutdown();
    CCoronas::Shutdown();
    CSkidmarks::Shutdown();
    CWeaponEffects::Shutdown();
    CTimeCycle::Shutdown();
    CCover::CleanUpForShutdown();

    CPedGroups::CleanUpForShutDown();
    CTaskSequences::CleanUpForShutdown();

    CInformGroupEventQueue::Flush();
    CInformFriendsEventQueue::Flush();

    CPools::ShutDown();

    CCarFXRenderer::Shutdown();

    CCustomBuildingRenderer::Shutdown();

    CVehicleModelInfo::ShutdownLightTexture();

    CVehicle::Shutdown();

    CCarFXRenderer::Shutdown();

    CCustomCarPlateMgr::Shutdown();
    CCustomRoadsignMgr::Shutdown();

    CHud::ReInitialise();

    CTxdStore::RemoveTxdSlot(gameTxdSlot);

    CTxdStore::RemoveTxdSlot(CTxdStore::FindTxdSlot("particle"));

    CTaskSimpleFight::Shutdown();
    CTaskSimpleClimb::Shutdown();
    CPedAttractor::Shutdown();
    CTheScripts::Shutdown();

    CMBlur::MotionBlurClose();
    CdStreamRemoveImages();

    return true;
}

void CGame::ReInitGameObjectVariables()
{
    TheCamera.Init();

    CGameLogic::InitAtStartOfGame();
    CGangWars::InitAtStartOfGame();

    CWanted::InitialiseStaticVariables();

    TheCamera.Init();
    TheCamera.SetRwCamera(Scene.camera);

    CSkidmarks::Clear();
    CWeather::Init();
    CCover::Init();
    CUserDisplay::Init();
    CMessages::Init();

    CRestart::Initialise();
    CPostEffects::EffectsOff();

    CWorld::bDoingCarCollisions = false;

    CHud::ReInitialise();

    CRadar::Initialise();

    CCarCtrl::ReInit();
    ThePaths.ReInit();

    CTimeCycle::Initialise(false);

    CPopCycle::Initialise();

    CDraw::SetFOV(120.0f, false);

    CDraw::SetLODDistance(500.0f);
    currArea = AREA_MAIN_MAP;

    CPed::Initialise();

    CWeapon::InitialiseWeapons();

    CPopulation::Initialise();

    for (Int16 C = 0; C < 2; C++)
        CWorld::Players[C].Clear();

    CWorld::PlayerInFocus = 0;

    CGlass::Init();
    gbLARiots = gbLARiots_NoPoliceCars = false;

    CTheScripts::Init();

    CMenuSystem::Initialise();

    CGangs::Initialise();

    CTimer::Initialise();

    CClock::Initialise(1000);
    CTheCarGenerators::Init();

    CHeli::InitHelis();
    CMovingThings::Init();
    CDarkel::Init();

    CStats::Init();

#ifndef SAMP_BUILD
    CGarages::Init_AfterRestart();
#endif
    CRoadBlocks::Init();
    CStreaming::DisableCopBikes(false);

    CSpecialFX::Init();
    CRopes::Init();
    CWaterCannons::Init();

    CDecisionMakerTypesFileLoader::ReStart();
    CVehicleRecording::Init();
    gFireManager.Init();
    g_interiorMan.Init();
    g_procObjMan.Init();
    g_waterCreatureMan.Init();
    g_realTimeShadowMan.Init();
    CStreaming::RemoveInappropriatePedModels();

    AudioEngine.ResetStatistics();

    if (!gMobileMenu.WantsToLoad)
    {
#ifndef SAMP_BUILD
        CCranes::InitCranes();
#endif

        CTheScripts::StartTestScript();
        CTheScripts::Process();

        TheCamera.Process();
#ifndef SAMP_BUILD
        CTrain::InitTrains();
#endif
    }

    CPad::GetPad(0)->Clear(true, true);
    CPad::GetPad(1)->Clear(true, true);
}

void CGame::ReloadIPLs()
{
}

void CGame::ShutDownForRestart()
{
    CVehicleRecording::ShutDown();

    CMovingThings::Shutdown();

    for (Int16 C = 0; C < 2; C++)
        CWorld::Players[C].Clear();

    for (int32 i = 0; i < 10; i++)
    {
        for (int32 j = 0; j < 10; j++)
        {
            CTheZones::ZonesVisited[i][j] = false;
        }
    }

    CTheScripts::UndoBuildingSwaps();
    CTheScripts::UndoEntityInvisibilitySettings();

    g_interiorMan.Exit();

    g_procObjMan.Exit();

    g_waterCreatureMan.Exit();

    CRopes::Shutdown();
    CWorld::ClearForRestart();

    CGameLogic::ClearSkip(false);
    CTimer::Shutdown();

    CStreaming::ReInit();

    CRadar::RemoveRadarSections();

    FrontEndMenuManager.UnloadTextures();

    CSetPieces::Init();

    CConversations::Clear();
    CPedToPlayerConversations::Clear();

    CPedType::Shutdown();
    CSpecialFX::Shutdown();

    gFireManager.Shutdown();

    g_fx.Reset();
    g_breakMan.ResetAll();

    g_boneNodeMan.Reset();
    g_ikChainMan.Reset();

    g_realTimeShadowMan.Exit();

    CTheZones::ResetZonesRevealed();
    CEntryExitManager::ShutdownForRestart();
    CShopping::ShutdownForRestart();
    CTagManager::ShutdownForRestart();
    CStuntJumpManager::ShutdownForRestart();

    TidyUpMemory(false, false);

    CVehicle::ms_forceVehicleLightsOff = false;
}

void CGame::InitialiseWhenRestarting()
{
    CRect ScreenRect;
    CRGBA ScreenColor(255, 255, 255, 255);
    bool bWrongVersion;

    CTimer::Initialise();

    CEventScanner::m_sDeadPedWalkingTimer = 0;

    if (gMobileMenu.WantsToLoad)
    {
        CLoadingScreen::Pump();

        CGenericGameStorage::RestoreForStartLoad();

        CStreaming::RemoveBigBuildings();
    }

    ReInitGameObjectVariables();

    CTimeCycle::InitForRestart();

    CWeaponEffects::Init();

#ifndef SAMP_BUILD
    CPlane::InitPlaneGenerationAndRemoval();
#endif

    if (gMobileMenu.WantsToLoad)
    {
        CLoadingScreen::Pump();

        gMobileMenu.WantsToLoad = false;
        CGenericGameStorage::InitRadioStationPositionList();

        if (CGenericGameStorage::GenericLoad(bWrongVersion))
        {
#ifndef SAMP_BUILD
            CTrain::InitTrains();
#endif
        }
        else
        {
            int i;
            const int WaitLoopNumIterations = 50;
            for (i = 0; i < WaitLoopNumIterations; i++)
            {
                if (bWrongVersion)
                    FrontEndMenuManager.MessageScreen("FES_LOC", true, false);
                else
                    FrontEndMenuManager.MessageScreen("FED_LFL", true, false);
            }

            TheCamera.SetFadeColour(0, 0, 0);

            ShutDownForRestart();
            CTimer::Stop();
            CTimer::Initialise();
            gMobileMenu.WantsToLoad = false;

            ReInitGameObjectVariables();
            currLevel = LEVEL_GENERIC;
            bMissionPackGame = 0;
            CCollision::SortOutCollisionAfterLoad();

            if (CGenericGameStorage::GetStorageFailed())
            {
                CGenericGameStorage::SetStorageFailed(false);
                gMobileMenu.LoadFailed();
            }
        }
    }

    CTimer::Update();

    AudioEngine.ResetSoundEffects();
    AudioEngine.Restart();

    Menu_ApplyAudioSettings();
}

#ifdef SAMP_BUILD
#include "samp_engine_hooks.h"
#endif

void CGame::Process()
{
    uint32 millisecondTimer;

    CPad::UpdatePads();

    CTouchInterface::Clear();
    CHID::Update();

    g_LoadMonitor.BeginFrame();

    millisecondTimer = CTimer::GetCurrentTimeInMilleseconds();
    CStreaming::Update();
    millisecondTimer = CTimer::GetCurrentTimeInMilleseconds() - millisecondTimer;

    CCutsceneMgr::Update();

    if (!CCutsceneMgr::IsCutsceneProcessing() && !CTimer::m_CodePause)
        gMobileMenu.Update();

    CTheZones::Update();
    CCover::Update();
#ifndef SAMP_BUILD
    CAudioZones::Update(false, TheCamera.GetPosition());
#endif

    CWindModifiers::Update();

    if (!CTimer::m_UserPause && !CTimer::m_CodePause)
    {
        CSprite2d::SetRecipNearClip();
        CSprite2d::InitPerFrame();
        CFont::InitPerFrame();

#ifndef SAMP_BUILD
        CCheat::DoCheats();
#endif

        CClock::Update();

        CWeather::Update();

        CTheScripts::Process();

        CCollision::Update();

        ThePaths.UpdateStreaming(false);

#ifndef SAMP_BUILD
        CTrain::UpdateTrains();
        CHeli::UpdateHelis();
        CDarkel::Update();
#endif

        CSkidmarks::Update();

        CGlass::Update();
#ifndef SAMP_BUILD
        CWanted::UpdateEachFrame();
#endif
        CCreepingFire::Update();

#ifndef SAMP_BUILD
        CSetPieces::Update();
#endif

        gFireManager.Update();

#ifdef SAMP_BUILD
        CPopulation::Update(false);
#else
        if (millisecondTimer < 4)
        {
            millisecondTimer = CTimer::GetCurrentTimeInMilleseconds();
            CPopulation::Update(true);
            if (MobileSettings::Get(MS_Visuals) >= 2)
                CPopulation::Update(true);
            millisecondTimer = CTimer::GetCurrentTimeInMilleseconds() - millisecondTimer;
        }
        else
        {
            CPopulation::Update(false);
        }
#endif

        CWeapon::UpdateWeapons();

#ifndef SAMP_BUILD
        if (!CCutsceneMgr::IsCutsceneRunning())
            CTheCarGenerators::Process();

        CCranes::UpdateCranes();
#endif

        CClouds::Update();

        CMovingThings::Update();
        CWaterCannons::Update();

        CUserDisplay::Process();

        CWorld::Process();

        static int eOldMode = -1;
        int eMode = MobileSettings::Get(MS_Traffic);
        switch (eMode)
        {
        // an empty case: it puts the cases' literal pool entries in the original's order (lines 1752-1753 are free)
        case 3:
            break;
        case 1:
        {
            Int32 TotalCarsOnMap;
            CCarCtrl::CarDensityMultiplier = 0.5f;
            break;
        }
        case 2:
            if (eOldMode != 2)
                CCarCtrl::CarDensityMultiplier = 1.0f;
            break;
        case 0:
            if (eOldMode != 0)
                CCarCtrl::CarDensityMultiplier = 1.0f;
            break;
        }
        eOldMode = eMode;

        static bool bCpraceActive = false;
        static bool bHeist4Active = false;

        if (CTheScripts::IsPlayerOnAMission())
        {
            if (!strcmp(CTheScripts::pActiveScripts->ScriptName, "cprace"))
                bCpraceActive = true;
            if (!strcmp(CTheScripts::pActiveScripts->ScriptName, "heist4"))
                bHeist4Active = true;
        }
        else
        {
            bCpraceActive = false;
            bHeist4Active = false;
        }

        if (bCpraceActive == true)
            CCarCtrl::CarDensityMultiplier = 0.75f;
        if (bHeist4Active)
            CCarCtrl::CarDensityMultiplier = 1.0f;

        g_LoadMonitor.EndFrame();

        if (!CTimer::bSkipProcessThisFrame)
        {
            CPickups::Update();
            CCarCtrl::PruneVehiclesOfInterest();

#ifndef SAMP_BUILD
            CGarages::Update();
            CEntryExitManager::Update();
            CStuntJumpManager::Update();
            CBirds::Update();
#endif

            CSpecialFX::Update();
            CRopes::Update();
        }

        CPostEffects::Update();

        CTimeCycle::Update();
#ifndef SAMP_BUILD
        CPopCycle::Update();

        if (g_InterestingEvents.IsActive())
            g_InterestingEvents.ScanForNearbyEntities();
#endif

        TheCamera.Process();

        CCullZones::Update();

        CGameLogic::Update();
#ifndef SAMP_BUILD
        CGangWars::Update();

        CConversations::Update();
        CPedToPlayerConversations::Update();
#endif

        CBridge::Update();

        CCoronas::DoSunAndMoon();
        CCoronas::Update();

        CShadows::UpdatePermanentShadows();

        CPlantMgr::Update(TheCamera.GetPosition());

        CCustomBuildingRenderer::Update();

#ifndef SAMP_BUILD
        if (millisecondTimer < 4)
            CCarCtrl::GenerateRandomCars();

        CRoadBlocks::GenerateRoadBlocks();
        CCarCtrl::RemoveDistantCars();
        CCarCtrl::RemoveCarsIfThePoolGetsFull();
#endif

        g_fx.Update(TheCamera.m_pRwCamera, CTimer::GetTimeStepInSeconds());

        g_breakMan.Update(CTimer::ms_fTimeStep);

#ifndef SAMP_BUILD
        g_interiorMan.Update();
#endif

        g_procObjMan.Update();

#ifndef SAMP_BUILD
        g_waterCreatureMan.Update(CTimer::GetTimeStepInSeconds());
#endif
    }

    if (CTimer::m_UserPause || CTimer::m_CodePause)
    {
        if (!gMobileMenu.IsActive())
            TheCamera.Process();

#ifndef SAMP_BUILD
        CHeli::UpdateHelis();
#endif
    }

#ifndef SAMP_BUILD
    CCheat::ProcessAllCheats();
#endif

    CWaterLevel::PreRenderWater();

#ifdef SAMP_BUILD
    SampHook_OnGameProcess();
#endif
}

void CGame::GenerateTempPedAtStartOfNetworkGame()
{
}

bool MoveMem(void **ppMem)
{
    void *pNewMem;

    if (*ppMem)
    {
        gNumMemMoved++;
        pNewMem = CMemoryMgr::MoveMemory(*ppMem);
        if (pNewMem != *ppMem)
        {
            *ppMem = pNewMem;
            return true;
        }
    }
    return false;
}

bool MoveColModelMemory(CColModel &colModel, bool bQuit)
{
    CCollisionData *pColData = colModel.GetCollisionData();

    if (pColData == NULL)
        return false;

    if (colModel.m_useSingleAlloc)
    {
        CCollisionData *pNewColData = (CCollisionData *)CMemoryMgr::MoveMemory(pColData);
        if (pColData != pNewColData)
        {
            // the arrays live in the same block (m_useSingleAlloc): move their pointers with it
            int32 offset = (uint8 *)pNewColData - (uint8 *)pColData;
            colModel.m_pColData = pNewColData;

            if (pNewColData->m_pSphereArray)
                pNewColData->m_pSphereArray = (CColSphere *)((uint8 *)pNewColData->m_pSphereArray + offset);
            if (pNewColData->m_pBoxArray)
                pNewColData->m_pBoxArray = (CColBox *)((uint8 *)pNewColData->m_pBoxArray + offset);
            if (pNewColData->m_pLineArray)
                pNewColData->m_pLineArray = (CColLine *)((uint8 *)pNewColData->m_pLineArray + offset);
            if (pNewColData->m_pTriCompressedVectorArray)
                pNewColData->m_pTriCompressedVectorArray =
                    (CollisionVector *)((uint8 *)pNewColData->m_pTriCompressedVectorArray + offset);
            if (pNewColData->m_pTriangleArray)
                pNewColData->m_pTriangleArray = (CColTriangle *)((uint8 *)pNewColData->m_pTriangleArray + offset);

            if (pNewColData->m_pTrianglePlaneArray)
            {
                CLink<CCollisionData *> *pLink = pNewColData->GetLinkPtr();
                pLink->item = pNewColData;
            }
            pColData = pNewColData;
            if (bQuit)
                return true;
        }
    }
    else
    {
        if (MoveMem((void **)&pColData->m_pSphereArray) && bQuit)
            return true;
        if (MoveMem((void **)&pColData->m_pLineArray) && bQuit)
            return true;
        if (MoveMem((void **)&pColData->m_pBoxArray) && bQuit)
            return true;
        if (MoveMem((void **)&pColData->m_pTriCompressedVectorArray) && bQuit)
            return true;
        if (MoveMem((void **)&pColData->m_pTriangleArray) && bQuit)
            return true;
    }

    return MoveMem((void **)&pColData->m_pTrianglePlaneArray) && bQuit;
}

RpGeometry *MoveGeometryMemory(RpGeometry *pGeom)
{
    RpGeometry *pNewGeom = (RpGeometry *)CMemoryMgr::MoveMemory(pGeom);
    int32 offset;

    if (pNewGeom != pGeom)
    {
        offset = (u_native)pNewGeom - (u_native)pGeom;

        if (pNewGeom->triangles)
            pNewGeom->triangles = (RpTriangle *)((u_native)pNewGeom->triangles + offset);
        if (pNewGeom->preLitLum)
            pNewGeom->preLitLum = (RwRGBA *)((u_native)pNewGeom->preLitLum + offset);
        if (pNewGeom->texCoords[0])
            pNewGeom->texCoords[0] = (RwTexCoords *)((u_native)pNewGeom->texCoords[0] + offset);
        if (pNewGeom->texCoords[1])
            pNewGeom->texCoords[1] = (RwTexCoords *)((u_native)pNewGeom->texCoords[1] + offset);
        pNewGeom->morphTarget->parentGeom = pNewGeom;
        return pNewGeom;
    }
    return NULL;
}

bool TidyUpModelInfo2(CEntity *pEntity, bool bQuit)
{
    CAtomicModelInfo *pModelInfo = CModelInfo::GetModelInfo(pEntity->GetModelIndex())->AsAtomicModelInfoPtr();
    if (pModelInfo == NULL)
        return false;

    RpAtomic *pAtomic;
    if (pModelInfo->GetNumRefs() > 1)
        return false;

    pAtomic = pModelInfo->GetAtomic();
    RpAtomic *pLodAtomic = (RpAtomic *)pEntity->GetRwObject();
    RpGeometry *pGeom = MoveGeometryMemory(pAtomic->geometry);
    if (pGeom)
    {
        if (pLodAtomic->geometry == pAtomic->geometry)
            pLodAtomic->geometry = pGeom;
        pAtomic->geometry = pGeom;
        if (bQuit)
            return true;
    }
    return false;
}

void CGame::DrasticTidyUpMemory(bool bWait)
{
    static bool bInside = false;
    bool bRemoveCollision = false;  // unused
    bool bRemoveBigBuildings = false;  // unused

    if (bInside)
        return;
    bInside = true;

    CTimer::Suspend();

    TidyUpMemory(false, false);

    CStreaming::LoadAllRequestedModels(false);

    CTimer::Resume();
    bInside = false;
}

void CGame::TidyUpMemory(bool bMoveTextures, bool bWait)
{
    int32 i, j;

    CTimer::Suspend();

    CBuildingPool &pool = CPools::GetBuildingPool();
    CBuilding *pBuilding;
    i = pool.GetSize();
    while (i--)
    {
        pBuilding = pool.GetSlot(i);
        if (pBuilding && pBuilding->GetRwObject())
            TidyUpModelInfo2(pBuilding, false);
    }

    CDummyPool &pool2 = CPools::GetDummyPool();
    CDummy *pDummy;
    j = pool2.GetSize();
    while (j--)
    {
        pDummy = pool2.GetSlot(j);
        if (pDummy && pDummy->GetRwObject())
            TidyUpModelInfo2(pDummy, false);
    }

    CTimer::Resume();
}

void CGame::ProcessTidyUpMemory()
{
    int32 modelIndex;
    static int32 animIndex = 0;
    int32 txdIndex;
    static int32 buildingIndex = 0;
    static int32 dummyIndex = 0;
    CBaseModelInfo *pModelInfo;
    CAnimBlendHierarchy *pAnim;
    RwTexDictionary *pTxd;
    int32 i, j;
    bool hasMoved = false;  // unused

    gNumMemMoved = 0;

    for (i = 0; i < 10; i++)
    {
        CBuildingPool &pool = CPools::GetBuildingPool();
        CBuilding *pBuilding;

        int32 count = 0;
        do
        {
            pBuilding = pool.GetSlot(buildingIndex++);
            if (buildingIndex >= pool.GetSize())
                buildingIndex = 0;
            count++;
            if (count > 1000)
                break;
        } while (pBuilding == NULL || pBuilding->GetRwObject() == NULL);
        if (count > 1000)
            break;

        TidyUpModelInfo2(pBuilding, false);
    }

    for (j = 0; j < 10; j++)
    {
        CDummyPool &pool = CPools::GetDummyPool();
        CDummy *pDummy;

        int32 count = 0;
        do
        {
            pDummy = pool.GetSlot(dummyIndex++);
            if (dummyIndex >= pool.GetSize())
                dummyIndex = 0;
            count++;
            if (count > 1000)
                break;
        } while (pDummy == NULL || pDummy->GetRwObject() == NULL);
        if (count > 1000)
            break;

        TidyUpModelInfo2(pDummy, false);
    }

    do
    {
        pAnim = CAnimManager::GetAnimation(animIndex++);
        if (animIndex >= 2500)
            animIndex = 0;
    } while (pAnim == NULL);
    pAnim->MoveMemory();
}

bool CGame::CanSeeOutSideFromCurrArea()
{
    return currArea == AREA_MAIN_MAP;
}

bool CGame::CanSeeWaterFromCurrArea()
{
    return currArea == AREA_MAIN_MAP || currArea == AREA_STRIP_CLUB;
}
