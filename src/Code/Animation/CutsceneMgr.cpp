#include "CutsceneMgr.h"
#include "../Clothes/clothes.h"
#include "../Collision/ColStore.h"
#include "../Control/script.h"
#include "../Core/Directory.h"
#include "../Core/Game.h"
#include "../Core/Pad.h"
#include "../Core/World.h"
#include "../FrontEnd/Radar.h"
#include "../FrontEnd/TouchInterface.h"
#include "../Peds/PlayerPed.h"
#include "../Renderer/Streaming.h"
#include "../Weapons/WeaponInfo.h"
#include "../../RWMBR/SDK/src/plcore/rwstring.h"
#include <string.h>
#include "../Core/ModelIds.h"

int32 CCutsceneMgr::ms_cutsceneLoadStatus;
bool CCutsceneMgr::ms_animLoaded;
bool CCutsceneMgr::ms_running;
bool CCutsceneMgr::ms_cutsceneProcessing;
bool CCutsceneMgr::ms_useLodMultiplier;
bool CCutsceneMgr::ms_wasCutsceneSkipped;
bool CCutsceneMgr::ms_hasFileInfo;
bool CCutsceneMgr::IntroTextIsActiveHack;
bool CCutsceneMgr::ms_useCutsceneShadows = true;
CDirectory *CCutsceneMgr::ms_pCutsceneDir;
int32 CCutsceneMgr::ms_numAppendObjectNames;
char CCutsceneMgr::ms_cAppendObjectName[50][32];
char CCutsceneMgr::ms_cAppendAnimName[50][32];

void CCutsceneMgr::Initialise()
{
    ms_cutsceneLoadStatus = CUTS_NOTLOADED;
    ms_running = false;
    ms_animLoaded = false;
    ms_cutsceneProcessing = false;
    ms_useLodMultiplier = false;
    ms_wasCutsceneSkipped = false;
    ms_hasFileInfo = false;

    ms_pCutsceneDir = new CDirectory(512);
}

void CCutsceneMgr::Shutdown()
{
    delete ms_pCutsceneDir;
}

void CCutsceneMgr::LoadAnimationUncompressed(const char *pAnimName)
{
    strcpy(ms_aUncompressedCutsceneAnims[ms_numUncompressedCutsceneAnims], pAnimName);
    ms_numUncompressedCutsceneAnims++;

    ms_aUncompressedCutsceneAnims[ms_numUncompressedCutsceneAnims][0] = '\0';
}

void CCutsceneMgr::LoadCutsceneData(const char *pName)
{
    int32 cutsceneImageId;

    BuildCutscenePlayer();

    if (ms_pCutsceneDir->IsEmpty())
        ms_pCutsceneDir->ReadDirFile("ANIM\\CUTS.IMG");

    LoadCutsceneData_overlay(pName);
}

static bool bEverythingRemoved;
static int32 gNumPlayerWeapons;
// the player's weapons and ammo, one per weapon slot (13; the slot enum isn't in this unit's CU), kept while a cutscene runs
static eWeaponType gPlayerWeapons[13];
static int32 gPlayerAmmo[13];

void CCutsceneMgr::DeleteCutsceneData()
{
    DeleteCutsceneData_overlay();

    RemoveCutscenePlayer();

    if (bEverythingRemoved == true)
        LoadEverythingBecauseCutsceneDeletedAllOfIt();
}

void CCutsceneMgr::RemoveEverythingBecauseCutsceneDoesntFitInMemory()
{
    if (bEverythingRemoved == true)
    {
        CGame::DrasticTidyUpMemory(true);
        return;
    }

    CWorld::ClearExcitingStuffFromArea(FindPlayerCoors(-1), 120.0f, true);
    CColStore::RemoveAllCollision();
    CWorld::bProcessCutsceneOnly = true;

    CStreaming::RemoveCurrentZonesModels();

    while (CStreaming::RemoveLoadedVehicle())
        ;

    CRadar::RemoveRadarSections();

    CStreaming::SetModelIsDeletable(MODEL_MALE01);
    CStreaming::SetModelTxdIsDeletable(MODEL_MALE01);

    CStreaming::SetModelIsDeletable(MODEL_COLT45);
    CStreaming::SetModelTxdIsDeletable(MODEL_COLT45);
    CStreaming::SetModelIsDeletable(MODEL_NITESTICK);
    CStreaming::SetModelTxdIsDeletable(MODEL_NITESTICK);
    CStreaming::SetModelIsDeletable(MODEL_MISSILE);
    CStreaming::SetModelTxdIsDeletable(MODEL_MISSILE);

    CPed *pPlayer = FindPlayerPed(-1);
    pPlayer->RemoveWeaponAnims(0, -1000.0f);
    gNumPlayerWeapons = 0;
    for (int32 i = 0; i < 13; i++)
    {
        if (pPlayer->m_WeaponSlots[i].m_eWeaponType)
        {
            gPlayerWeapons[gNumPlayerWeapons] = pPlayer->m_WeaponSlots[i].m_eWeaponType;
            gPlayerAmmo[gNumPlayerWeapons] = pPlayer->m_WeaponSlots[i].m_nAmmoTotal;
            gNumPlayerWeapons++;
        }
    }
    pPlayer->ClearWeapons();

    bEverythingRemoved = true;

    CGame::DrasticTidyUpMemory(true);
}

void CCutsceneMgr::LoadEverythingBecauseCutsceneDeletedAllOfIt()
{
    bEverythingRemoved = false;

    CStreaming::LoadInitialPeds();
    CStreaming::LoadInitialWeapons();

    CPed *pPlayer = FindPlayerPed(-1);
    for (int32 i = 0; i < gNumPlayerWeapons; i++)
    {
        int32 modelId = CWeaponInfo::GetWeaponInfo(gPlayerWeapons[i], 1)->GetModelId();
        int32 flags = CStreaming::GetModelFlags(modelId);

        CStreaming::RequestModel(modelId, STRFLAG_DONTDELETE);
        CStreaming::LoadAllRequestedModels(false);

        if (CWeaponInfo::GetWeaponInfo(gPlayerWeapons[i], 1)->GetModelId2() != -1)
        {
            CStreaming::RequestModel(CWeaponInfo::GetWeaponInfo(gPlayerWeapons[i], 1)->GetModelId2(), 0);
            CStreaming::LoadAllRequestedModels(false);
        }

        if (!(flags & STRFLAG_DONTDELETE))
            CStreaming::SetModelIsDeletable(modelId);

        pPlayer->GiveWeapon(gPlayerWeapons[i], gPlayerAmmo[i], true);
    }

    gNumPlayerWeapons = 0;
}

void CCutsceneMgr::Update()
{
    if (ms_cutsceneLoadStatus != CUTS_NOTLOADED)
        Update_overlay();
}

bool CCutsceneMgr::IsCutsceneSkipButtonBeingPressed()
{
    if (CTheScripts::pActiveScripts && (!strcmp(CTheScripts::pActiveScripts->ScriptName, "cat3") ||
                                        !strcmp(CTheScripts::pActiveScripts->ScriptName, "cat4") ||
                                        !strcmp(CTheScripts::pActiveScripts->ScriptName, "zero1") ||
                                        !strcmp(CTheScripts::pActiveScripts->ScriptName, "la1fin1") ||
                                        !strcmp(CTheScripts::pActiveScripts->ScriptName, "bcrash1")))
        return false;

    if (CPad::GetPad(0)->ButtonCrossJustDown() || CPad::GetPad(0)->GetReturnJustDown() ||
        CPad::GetPad(0)->GetKeyJustDown(' ') ||
        (!CTouchInterface::GetWidget(CTouchInterface::WIDGET_SKIP_CUTSCENE) &&
         CPad::GetPad(0)->GetLeftMouseButtonJustDown()) ||
        CTouchInterface::IsReleased(CTouchInterface::WIDGET_SKIP_CUTSCENE, NULL, 3))
        return true;

    return false;
}

void CCutsceneMgr::AppendToNextCutscene(const char *pModelName, const char *pAnimName)
{
    strcpy(ms_cAppendObjectName[ms_numAppendObjectNames], pModelName);
    rwstrlwr(ms_cAppendObjectName[ms_numAppendObjectNames]);

    strcpy(ms_cAppendAnimName[ms_numAppendObjectNames], pAnimName);
    rwstrlwr(ms_cAppendAnimName[ms_numAppendObjectNames]);

    ms_numAppendObjectNames++;
}

void CCutsceneMgr::BuildCutscenePlayer()
{
    CPlayerPed *pPed = FindPlayerPed(-1);

    CClothes::RebuildPlayerIfNeeded(pPed);

    CStreaming::RequestModel(1, STRFLAG_MISSION_REQUIRED | STRFLAG_FORCE_LOAD | STRFLAG_PRIORITY_LOAD);
    CStreaming::LoadAllRequestedModels(true);
    CClothes::RebuildCutscenePlayer(pPed, 1);
}

void CCutsceneMgr::RemoveCutscenePlayer()
{
    CStreaming::SetMissionDoesntRequireModel(1);
}
