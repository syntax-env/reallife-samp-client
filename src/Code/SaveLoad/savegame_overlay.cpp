// Matches: every function this unit links, with the statics and data as in the original. Its COMDAT copies of the
// task headers' ::Serialize bodies inline AddDataFence (defined here), as the original's discarded copies did (the
// DWARF has 44 inlined AddDataFence ranges at address 0), so funcdiff reports them against the linked copies from
// other units, which call it.
#include "GenericGameStorage.h"
#include "../Audio/AERadioTrackManager.h"
#include "../Audio/RadioStations.h"
#include "../Control/commands.h"
#include "../Audio/AudioEngine.h"
#include "../Buildings/Building.h"
#include "../Buildings/IplStore.h"
#include "../Control/carctrl.h"
#include "../Control/cheat.h"
#include "../Control/entryexits.h"
#include "../Control/gamelogic.h"
#include "../Control/gangwars.h"
#include "../Control/garages.h"
#include "../Control/onsctime.h"
#include "../Control/pathfind.h"
#include "../Control/pickups.h"
#include "../Control/restart.h"
#include "../Control/script.h"
#include "../Control/setpieces.h"
#include "../Control/shopping.h"
#include "../Control/stuntjump.h"
#include "../Control/tag.h"
#include "../Core/Arch64Serialize.h"
#include "../Core/Camera.h"
#include "../Core/Clock.h"
#include "../Core/Dummy.h"
#include "../Core/localisation.h"
#include "../Core/player.h"
#include "../Core/Pools.h"
#include "../Core/Stats.h"
#include "../Core/TimeCycle.h"
#include "../Core/Timer.h"
#include "../Core/user.h"
#include "../Core/World.h"
#include "../Core/zones.h"
#include "../Event/Events.h"
#include "../FrontEnd/Frontend.h"
#include "../FrontEnd/MobileMenu.h"
#include "../FrontEnd/MobileSettings.h"
#include "../FrontEnd/Radar.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Objects/CutsceneObject.h"
#include "../Objects/Object.h"
#include "../Peds/CivilianPed.h"
#include "../Peds/copped.h"
#include "../Peds/EmergencyPed.h"
#include "../Peds/Gangs.h"
#include "../Peds/Ped.h"
#include "../Peds/PedGroup.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/PedTaskRecord.h"
#include "../Peds/PedType.h"
#include "../Peds/PlayerPed.h"
#include "../Peds/population.h"
#include "../Renderer/2DEffect.h"
#include "../Renderer/font.h"
#include "../Renderer/mblur.h"
#include "../Renderer/PostEffects.h"
#include "../Renderer/specialfx.h"
#include "../Renderer/Streaming.h"
#include "../Renderer/weather.h"
#include "../Task/Task.h"
#include "../Task/TaskAnims.h"
#include "../Task/TaskAttack.h"
#include "../Task/TaskBasic.h"
#include "../Task/TaskCar.h"
#include "../Task/TaskCarAccessories.h"
#include "../Task/TaskCarUtils.h"
#include "../Task/TaskCollisionResponse.h"
#include "../Task/TaskEmergencyServices.h"
#include "../Task/TaskFlee.h"
#include "../Task/TaskGangs.h"
#include "../Task/TaskGoTo.h"
#include "../Task/TaskJumpFall.h"
#include "../Task/TaskPartner.h"
#include "../Task/TaskPlayer.h"
#include "../Task/TaskSecondary.h"
#include "../Task/TaskSeekEntity.h"
#include "../Task/TaskThreatResponse.h"
#include "../Text/messages.h"
#include "../Text/text.h"
#include "../Vehicles/Automobile.h"
#include "../Vehicles/Bike.h"
#include "../Vehicles/Bmx.h"
#include "../Vehicles/Boat.h"
#include "../Vehicles/cargen.h"
#include "../Vehicles/Heli.h"
#include "../Vehicles/MonsterTruck.h"
#include "../Vehicles/Planes.h"
#include "../Vehicles/QuadBike.h"
#include "../Vehicles/Trailer.h"
#include "../Vehicles/train.h"
#include "../Vehicles/Vehicle.h"
#include "../Vehicles/WaterLevel.h"
#include "../Core/ModelIds.h"

// names ours, not the original's (unconfirmed)
#define SCRIPT_SAVE_CHUNK_SIZE 65000  // the main script space is saved in chunks of this many bytes
#define MISSION_SCRIPT_SAVE_HALF 34500  // a mission script is saved in two halves of this many bytes
#define NUM_DUPLICATE_OBJECT_POSITIONS 23  // dupPos' entries
#define MAX_LOADED_OBJECTS 300  // the objects a load tracks for removal

int skipMissionStartCount;
bool IsMissionLoad;
bool IsMissionSave;
bool SaveStreamedScripts;
bool SaveAnyway = true;
CPed *loadingPed;
char CurrentScriptName[8];
const bool ShowSaveLog = false;
bool UseDataFence;
int currentLoadFenceCount;
int currentSaveFenceCount;

void ResetFenceCount()
{
    currentLoadFenceCount = 0;
    currentSaveFenceCount = 0;
}

short DataFence = 0x4000;

void AddDataFence()
{
    bool lastUseDataFence = UseDataFence;
    UseDataFence = false;
    short tDataFence = DataFence + currentSaveFenceCount++;
    CGenericGameStorage::SaveDataToWorkBuffer(&tDataFence, 2);
    UseDataFence = lastUseDataFence;
}

void ReadDataFence()
{
    short testDataFence;
    bool lastUseDataFence = UseDataFence;
    UseDataFence = false;
    CGenericGameStorage::LoadDataFromWorkBuffer(&testDataFence, 2);
    UseDataFence = lastUseDataFence;
}

void ClassSerializeError(int expectedTaskType, int realTaskType)
{
    char error[128];
    sprintf(error, "ERROR - class %d is not type %d serialize is not this class expected", realTaskType,
            expectedTaskType);
}

CRunningScript *missionScript;
int skipFirstMissionSave;

int GettPoolVehicleRef(CVehicle *veh)
{
    if (veh)
        return CPools::GetVehicleRef(veh);
    return -1;
}

CVehicle *GetPoolVehicle(int slot)
{
    if (slot != -1)
        return CPools::GetVehicle(slot);
    return NULL;
}

int GettPoolPedRef(CPed *ped)
{
    if (ped)
        return CPools::GetPedRef(ped);
    return -1;
}

CPed *GetPoolPed(int slot)
{
    if (slot != -1)
        return CPools::GetPed(slot);
    return NULL;
}

int GettPoolObjRef(CObject *obj)
{
    if (obj)
    {
        int slot = CPools::GetObjectRef(obj);
        return slot;
    }
    return -1;
}

CObject *GetPoolObj(int slot)
{
    if (slot == -1)
        return NULL;
    CObject *obj = CPools::GetObject(slot);
    return obj;
}

extern "C" int8 gbCineyCamMessageDisplayed;
extern int CPIndex;
extern "C" bool ForceGermanBuild;

void CSimpleVariablesSaveStructure::Construct()
{
    GxtChar MissionName[8];
    if (CStats::LastMissionPassedName[0])
        AsciiToGxtChar(CStats::LastMissionPassedName, MissionName);
    else
        AsciiToGxtChar("ITBEG", MissionName);

    // "..." (the apostrophe is cut off again), to end a name that's too long for the save slot's line
    char Dots[5] = "...'";
    GxtChar GxtCharDots[6];
    int MissionNameLength;
    AsciiToGxtChar(Dots, GxtCharDots);
    GxtCharDots[3] = 0;

    TextCopy(m_MissionName, MissionName);

    MissionNameLength = GxtCharStrlen(m_MissionName);
    m_MissionName[MissionNameLength] = 0;

    // more than 22 characters: keep 18 and the dots, ending at 21 (23 is always a terminator)
    if (MissionNameLength > 22)
    {
        TextCopy(&m_MissionName[18], GxtCharDots);
    }

    m_MissionName[23] = 0;

    m_VersionNumber = CGenericGameStorage::GetCurrentVersionNumber();
    m_MissionPackGame = CGame::bMissionPackGame;
    m_CurrLevel = CGame::currLevel;
    m_CameraPosition = TheCamera.GetMatrix().GetTranslate();
    m_MillisecondsPerGameMinute = CClock::ms_nMillisecondsPerGameMinute;
    m_LastClockTick = CClock::ms_nLastClockTick;
    m_GameClockMonths = CClock::ms_nGameClockMonths;
    m_GameClockDays = CClock::ms_nGameClockDays;
    m_GameClockHours = CClock::ms_nGameClockHours;
    m_GameClockMinutes = CClock::ms_nGameClockMinutes;
    m_CurrentDay = CClock::CurrentDay;
    m_StoredGameClockMonths = CClock::ms_Stored_nGameClockMonths;
    m_StoredGameClockDays = CClock::ms_Stored_nGameClockDays;
    m_StoredGameClockHours = CClock::ms_Stored_nGameClockHours;
    m_StoredGameClockMinutes = CClock::ms_Stored_nGameClockMinutes;
    m_ClockStored = CClock::bClockHasBeenStored;
    m_PadMode = 0;
    m_bHasPlayerCheated = CCheat::m_bHasPlayerCheated;
    m_TimeInMilliseconds = CTimer::m_snTimeInMilliseconds;
    m_TimeScale = CTimer::ms_fTimeScale;
    m_TimeStep = CTimer::ms_fTimeStep;
    m_TimeStepNonClipped = CTimer::ms_fTimeStepNonClipped;
    m_FrameCounter = CTimer::m_FrameCounter;
    m_OldWeatherType = CWeather::OldWeatherType;
    m_NewWeatherType = CWeather::NewWeatherType;
    m_ForcedWeatherType = CWeather::ForcedWeatherType;
    m_InterpolationValue = CWeather::InterpolationValue;
    m_WeatherTypeInList = CWeather::WeatherTypeInList;
    m_Rain = CWeather::Rain;
    m_CarZoom = TheCamera.m_nCarZoom;
    m_PedZoom = TheCamera.m_nPedZoom;
    m_bCineyCamMessageDisplayed = gbCineyCamMessageDisplayed;
    m_CurrArea = CGame::currArea;
    m_InvertLook4Pad = MobileSettings::Get(MS_InvertLook);
    m_ExtraColour = CTimeCycle::m_ExtraColour;
    m_ExtraColourOn = CTimeCycle::m_bExtraColourOn;
    m_ExtraColourInter = CTimeCycle::m_ExtraColourInter;
    m_ExtraColourWeatherType = CTimeCycle::m_ExtraColourWeatherType;
    m_WaterConfiguration = CWaterLevel::m_nWaterConfiguration;
    m_bLARiots = gbLARiots;
    m_bLARiots_NoPoliceCars = gbLARiots_NoPoliceCars;

    m_MaximumWantedLevel = CWanted::MaximumWantedLevel;
    m_nMaximumWantedLevel = CWanted::nMaximumWantedLevel;

    m_germanGame = CLocalisation::germanGame;
    m_frenchGame = CLocalisation::frenchGame;
    m_nastyGame = CLocalisation::nastyGame;

    m_BlurOn = CMBlur::BlurOn;
    m_PrefsMusicVolume = FrontEndMenuManager.m_PrefsMusicVolume;
    m_PrefsSfxVolume = FrontEndMenuManager.m_PrefsSfxVolume;
    m_PrefsUseVibration = FrontEndMenuManager.m_PrefsUseVibration;
    m_PrefsRadioStation = FrontEndMenuManager.m_PrefsRadioStation;
    m_PrefsShowSubtitles = FrontEndMenuManager.m_PrefsShowSubtitles;
    m_PrefsLanguage = FrontEndMenuManager.m_PrefsLanguage;
    m_PrefsUseWideScreen = FrontEndMenuManager.m_PrefsUseWideScreen;
    m_PrefsDisplayHud = FrontEndMenuManager.m_PrefsDisplayHud;
    m_PrefsUseBass = FrontEndMenuManager.m_PrefsUseBass;
    m_PrefsAutoRetune = FrontEndMenuManager.m_PrefsAutoRetune;
    m_PrefsAudioOutputMode = FrontEndMenuManager.m_PrefsAudioOutputMode;
    m_waypoint_blip = gMobileMenu.waypoint_blip;
    m_bHasDisplayedPlayerQuitEnterCarHelpText = CPlayerPed::bHasDisplayedPlayerQuitEnterCarHelpText;
    m_bTaxiNitroCheat = CCheat::IsCheatActive(CCheat::TAXINITRO_CHEAT);
    m_bPimpCheat = CCheat::IsCheatActive(CCheat::PIMP_CHEAT);

    m_CPIndex = CPIndex;
}

void CSimpleVariablesSaveStructure::Extract(uint32 &versionNum)
{
    versionNum = m_VersionNumber;
    CGame::bMissionPackGame = m_MissionPackGame;
    CGame::currLevel = m_CurrLevel;
    TheCamera.GetMatrix().SetTranslate(m_CameraPosition);
    CClock::ms_nMillisecondsPerGameMinute = m_MillisecondsPerGameMinute;
    CClock::ms_nLastClockTick = m_LastClockTick;
    CClock::ms_nGameClockMonths = m_GameClockMonths;
    CClock::ms_nGameClockDays = m_GameClockDays;
    CClock::ms_nGameClockHours = m_GameClockHours;
    CClock::ms_nGameClockMinutes = m_GameClockMinutes;
    CClock::CurrentDay = m_CurrentDay;
    CClock::ms_Stored_nGameClockMonths = m_StoredGameClockMonths;
    CClock::ms_Stored_nGameClockDays = m_StoredGameClockDays;
    CClock::ms_Stored_nGameClockHours = m_StoredGameClockHours;
    CClock::ms_Stored_nGameClockMinutes = m_StoredGameClockMinutes;
    CClock::bClockHasBeenStored = m_ClockStored;
    CCheat::m_bHasPlayerCheated = m_bHasPlayerCheated;
    CTimer::m_snTimeInMilliseconds = m_TimeInMilliseconds;

    // within about 1.8 hours of the 32-bit millisecond counter wrapping (after about 49.7 days): start again at 1
    if (CTimer::m_snTimeInMilliseconds > 4140000000u)
    {
        CClock::ms_nLastClockTick = 1;
        CTimer::m_snTimeInMilliseconds = 1;
    }

    CTimer::ms_fTimeScale = m_TimeScale;
    CTimer::ms_fTimeStep = m_TimeStep;
    CTimer::ms_fTimeStepNonClipped = m_TimeStepNonClipped;
    CTimer::m_FrameCounter = m_FrameCounter;
    CWeather::OldWeatherType = m_OldWeatherType;
    CWeather::NewWeatherType = m_NewWeatherType;
    CWeather::ForcedWeatherType = m_ForcedWeatherType;
    CWeather::InterpolationValue = m_InterpolationValue;
    CWeather::WeatherTypeInList = m_WeatherTypeInList;
    CWeather::Rain = m_Rain;
    TheCamera.m_nCarZoom = m_CarZoom;
    TheCamera.m_nPedZoom = m_PedZoom;
    gbCineyCamMessageDisplayed = m_bCineyCamMessageDisplayed;
    CGame::currArea = m_CurrArea;
    CTimeCycle::m_ExtraColour = m_ExtraColour;
    CTimeCycle::m_bExtraColourOn = m_ExtraColourOn;
    CTimeCycle::m_ExtraColourInter = m_ExtraColourInter;
    CTimeCycle::m_ExtraColourWeatherType = m_ExtraColourWeatherType;
    CWaterLevel::m_nWaterConfiguration = m_WaterConfiguration;
    gbLARiots = m_bLARiots;
    gbLARiots_NoPoliceCars = m_bLARiots_NoPoliceCars;

    CWanted::MaximumWantedLevel = m_MaximumWantedLevel;
    CWanted::nMaximumWantedLevel = m_nMaximumWantedLevel;

    CLocalisation::germanGame = m_germanGame;
    CLocalisation::frenchGame = m_frenchGame;
    CLocalisation::nastyGame = m_nastyGame;

    if (ForceGermanBuild)
    {
        CLocalisation::germanGame = false;
        CLocalisation::nastyGame = true;
    }

    gMobileMenu.waypoint_blip = m_waypoint_blip;

    CPlayerPed::bHasDisplayedPlayerQuitEnterCarHelpText = m_bHasDisplayedPlayerQuitEnterCarHelpText;

    if (m_bTaxiNitroCheat)
        CCheat::ActivateCheat(CCheat::TAXINITRO_CHEAT);

    if (m_bPimpCheat)
        CCheat::ActivateCheat(CCheat::PIMP_CHEAT);

    CPIndex = m_CPIndex;
}

// CObjectSaveStructure::m_FlagsNeededByScripts: the physical flags scripts set on an object, one bit each (names
// ours, not the original's (unconfirmed); defines, as the unit's DWARF has no enum for them)
#define OBJSAVE_INFINITE_MASS 1
#define OBJSAVE_COORS_FROZEN_BY_SCRIPT 2
#define OBJSAVE_NOT_DAMAGED_BY_BULLETS 4
#define OBJSAVE_NOT_DAMAGED_BY_FLAMES 8
#define OBJSAVE_NOT_DAMAGED_BY_COLLISIONS 16
#define OBJSAVE_NOT_DAMAGED_BY_MELEE 32
#define OBJSAVE_IGNORES_EXPLOSIONS 64

void CObjectSaveStructure::Construct(CObject *pObject)
{
    m_CompressedMatrix.CompressFromFullMatrix(pObject->GetMatrix());

    m_ObjMessage = pObject->ObjectMessage;
    m_ObjMessageAmount = pObject->ObjectMessageAmount;
    m_nEndOfLifeTime = pObject->m_nEndOfLifeTime;
    m_nEntityFlags = pObject->m_nFlags;

    m_pad = 0;

    m_nObjectFlags = pObject->m_nObjectFlags;
    m_ObjectCreatedBy = pObject->ObjectCreatedBy;
    m_CollisionDamageEffect = pObject->m_nCollisionDamageEffect;
    m_StoredCollisionDamageEffect = pObject->m_nStoredCollisionDamageEffect;
    StreamedScriptBrainToLoad = pObject->StreamedScriptBrainToLoad;

    m_FlagsNeededByScripts = 0;

    if (pObject->m_nPhysicalFlags.bInfiniteMass)
    {
        m_FlagsNeededByScripts |= OBJSAVE_INFINITE_MASS;
    }

    if (pObject->m_nPhysicalFlags.bCoorsFrozenByScript)
    {
        m_FlagsNeededByScripts |= OBJSAVE_COORS_FROZEN_BY_SCRIPT;
    }

    if (pObject->m_nPhysicalFlags.bNotDamagedByBullets)
    {
        m_FlagsNeededByScripts |= OBJSAVE_NOT_DAMAGED_BY_BULLETS;
    }

    if (pObject->m_nPhysicalFlags.bNotDamagedByFlames)
    {
        m_FlagsNeededByScripts |= OBJSAVE_NOT_DAMAGED_BY_FLAMES;
    }

    if (pObject->m_nPhysicalFlags.bNotDamagedByCollisions)
    {
        m_FlagsNeededByScripts |= OBJSAVE_NOT_DAMAGED_BY_COLLISIONS;
    }

    if (pObject->m_nPhysicalFlags.bNotDamagedByMelee)
    {
        m_FlagsNeededByScripts |= OBJSAVE_NOT_DAMAGED_BY_MELEE;
    }

    if (pObject->m_nPhysicalFlags.bIgnoresExplosions)
    {
        m_FlagsNeededByScripts |= OBJSAVE_IGNORES_EXPLOSIONS;
    }
}

void CObjectSaveStructure::Extract(CObject *pObject)
{
    m_CompressedMatrix.DecompressIntoFullMatrix(pObject->GetMatrix());

    pObject->ObjectMessage = m_ObjMessage;
    pObject->ObjectMessageAmount = m_ObjMessageAmount;
    pObject->m_nEndOfLifeTime = m_nEndOfLifeTime;
    pObject->m_nFlags = m_nEntityFlags;

    pObject->m_nObjectFlags = m_nObjectFlags;
    pObject->ObjectCreatedBy = MISSION_OBJECT;

    pObject->m_nCollisionDamageEffect = m_CollisionDamageEffect;
    pObject->m_nStoredCollisionDamageEffect = m_StoredCollisionDamageEffect;
    pObject->StreamedScriptBrainToLoad = StreamedScriptBrainToLoad;

    if (m_FlagsNeededByScripts & OBJSAVE_INFINITE_MASS)
    {
        pObject->m_nPhysicalFlags.bInfiniteMass = true;
    }
    else
    {
        pObject->m_nPhysicalFlags.bInfiniteMass = false;
    }

    if (m_FlagsNeededByScripts & OBJSAVE_COORS_FROZEN_BY_SCRIPT)
    {
        pObject->m_nPhysicalFlags.bCoorsFrozenByScript = true;
    }
    else
    {
        pObject->m_nPhysicalFlags.bCoorsFrozenByScript = false;
    }

    if (m_FlagsNeededByScripts & OBJSAVE_NOT_DAMAGED_BY_BULLETS)
    {
        pObject->m_nPhysicalFlags.bNotDamagedByBullets = true;
    }
    else
    {
        pObject->m_nPhysicalFlags.bNotDamagedByBullets = false;
    }

    if (m_FlagsNeededByScripts & OBJSAVE_NOT_DAMAGED_BY_FLAMES)
    {
        pObject->m_nPhysicalFlags.bNotDamagedByFlames = true;
    }
    else
    {
        pObject->m_nPhysicalFlags.bNotDamagedByFlames = false;
    }

    if (m_FlagsNeededByScripts & OBJSAVE_NOT_DAMAGED_BY_COLLISIONS)
    {
        pObject->m_nPhysicalFlags.bNotDamagedByCollisions = true;
    }
    else
    {
        pObject->m_nPhysicalFlags.bNotDamagedByCollisions = false;
    }

    if (m_FlagsNeededByScripts & OBJSAVE_NOT_DAMAGED_BY_MELEE)
    {
        pObject->m_nPhysicalFlags.bNotDamagedByMelee = true;
    }
    else
    {
        pObject->m_nPhysicalFlags.bNotDamagedByMelee = false;
    }

    if (m_FlagsNeededByScripts & OBJSAVE_IGNORES_EXPLOSIONS)
    {
        pObject->m_nPhysicalFlags.bIgnoresExplosions = true;
    }
    else
    {
        pObject->m_nPhysicalFlags.bIgnoresExplosions = false;
    }
}

void CPedSaveStructure::Construct(CPed *pPed)
{
    m_Position = pPed->GetPosition();
    m_heading = pPed->GetHeading();
    m_nHealth = pPed->m_nHealth;
    m_nArmour = pPed->m_nArmour;
    m_CharCreatedBy = pPed->GetCharCreatedBy();
    m_nCurrentWeapon = pPed->m_nCurrentWeapon;
    m_nAreaCode = pPed->GetAreaCode();
    m_nExtraMeleeCombo = pPed->m_nExtraMeleeCombo;
    m_nExtraMeleeComboFlags = pPed->m_nExtraMeleeComboFlags;
    m_nPedFlags = pPed->m_nPedFlags;

    m_lastEntryExit = -1;

    if (pPed->m_pLastEntryExit)
    {
        CEntryExit *pEE = pPed->m_pLastEntryExit;

        if ((pEE->pLink ? pEE->pLink : pEE)->areacode)
            m_lastEntryExit = CEntryExitManager::GetEntryExitPool().GetJustIndex(pEE);
    }

    // per architecture: the arm64 DWARF has a loop (a block-scoped `int i` on line 640, the copy on 641) where armv7's
    // has one copy on line 645 (CWeapon is 32 bytes on arm64, 28 on armv7, as CWeaponSaveStructure); which macro the
    // original tested is unconfirmed
#if defined(__aarch64__) || defined(__x86_64__)
    for (int i = 0; i < 13; i++)
        memcpy(&m_WeaponSlots[i], &pPed->m_WeaponSlots[i], sizeof(CWeaponSaveStructure));
#else
    memcpy(m_WeaponSlots, pPed->m_WeaponSlots, sizeof(m_WeaponSlots));
#endif
}

void CPedSaveStructure::Extract(CPed *pPed)
{
    pPed->SetPosition(m_Position);

    pPed->m_fDesiredHeading = m_heading;
    pPed->SetCurrentHeading(m_heading);
    pPed->m_nHealth = m_nHealth;
    pPed->m_nArmour = m_nArmour;
    pPed->m_nCurrentWeapon = m_nCurrentWeapon;
    pPed->SetCharCreatedBy(m_CharCreatedBy);
    pPed->m_nExtraMeleeCombo = m_nExtraMeleeCombo;
    pPed->m_nExtraMeleeComboFlags = m_nExtraMeleeComboFlags;

    // a plain struct assignment branches around the copy; the original if-converts it, as memcpy does
    if (IsMissionSave)
        memcpy(&pPed->m_nPedFlags, &m_nPedFlags, sizeof(CPedFlags));
    pPed->m_nPedFlags.bUsingMobilePhone = false;

    for (int32 i = 0; i < 13; i++)
    {
        CWeaponSaveStructure *pWeapon = &m_WeaponSlots[i];
        if (pWeapon->m_eWeaponType != WEAPONTYPE_UNARMED)
        {
            int32 modelId = CWeaponInfo::GetWeaponInfo(pWeapon->m_eWeaponType, WEAPONSKILL_STD)->GetModelId();
            if (modelId != -1)
            {
                CStreaming::RequestModel(modelId, STRFLAG_FORCE_LOAD);
                CStreaming::LoadAllRequestedModels(false);
            }
            modelId = CWeaponInfo::GetWeaponInfo(pWeapon->m_eWeaponType, WEAPONSKILL_STD)->GetModelId2();
            if (modelId != -1)
            {
                CStreaming::RequestModel(modelId, STRFLAG_FORCE_LOAD);
                CStreaming::LoadAllRequestedModels(false);
            }
            pPed->GiveWeapon(pWeapon->m_eWeaponType, pWeapon->m_nAmmoTotal, false);
            pPed->m_WeaponSlots[i].m_nAmmoInClip = pWeapon->m_nAmmoInClip;
        }
    }

    pPed->SetCurrentWeapon(m_nCurrentWeapon);

    pPed->SetAreaCode(m_nAreaCode);
    if (m_lastEntryExit != -1)
        pPed->m_pLastEntryExit = CEntryExitManager::GetEntryExitPool().GetSlot(m_lastEntryExit);
    else
        pPed->m_pLastEntryExit = NULL;
}

void CVehicleSaveStructure::Construct(CVehicle *pVehicle)
{
    m_Matrix = pVehicle->GetMatrix();
    m_Colour1 = pVehicle->m_colour1;
    m_Colour2 = pVehicle->m_colour2;
    m_Colour3 = pVehicle->m_colour3;
    m_Colour4 = pVehicle->m_colour4;
    m_CarAlarmState = pVehicle->CarAlarmState;
    m_nMaxPassengers = pVehicle->m_nMaxPassengers;
    m_fSteerAngle = pVehicle->m_fSteerAngle;
    m_fGasPedal = pVehicle->m_fGasPedal;
    m_fBrakePedal = pVehicle->m_fBrakePedal;
    m_nVehicleFlags = pVehicle->m_nVehicleFlags;
    m_VehicleCreatedBy = pVehicle->GetVehicleCreatedBy();
    m_nHealth = pVehicle->m_nHealth;

    m_eDoorLockState = pVehicle->m_eDoorLockState;
    m_nPhysicalFlags = pVehicle->m_nPhysicalFlags;
    m_fMass = pVehicle->m_fMass;
    m_fTurnMass = pVehicle->m_fTurnMass;
    m_fBuoyancyConstant = pVehicle->m_fBuoyancyConstant;
}

void CVehicleSaveStructure::Extract(CVehicle *pVehicle)
{
    pVehicle->SetMatrix(m_Matrix);
    pVehicle->m_colour1 = m_Colour1;
    pVehicle->m_colour2 = m_Colour2;
    pVehicle->m_colour3 = m_Colour3;
    pVehicle->m_colour4 = m_Colour4;
    pVehicle->CarAlarmState = m_CarAlarmState;
    pVehicle->m_nMaxPassengers = m_nMaxPassengers;
    pVehicle->m_fSteerAngle = m_fSteerAngle;
    pVehicle->m_fGasPedal = m_fGasPedal;
    pVehicle->m_fBrakePedal = m_fBrakePedal;
    pVehicle->m_nVehicleFlags = m_nVehicleFlags;
    pVehicle->SetVehicleCreatedBy(m_VehicleCreatedBy, true);
    pVehicle->m_nHealth = m_nHealth;

    pVehicle->m_eDoorLockState = m_eDoorLockState;
    pVehicle->m_nPhysicalFlags = m_nPhysicalFlags;
    pVehicle->m_fMass = m_fMass;
    pVehicle->m_fTurnMass = m_fTurnMass;
    pVehicle->m_fBuoyancyConstant = m_fBuoyancyConstant;
}

void CPlayerPedDataSaveStructure::Construct(CPlayerPedData *pPlayerPedData)
{
    m_nWantedLevel = pPlayerPedData->m_Wanted->m_nWantedLevel;
    m_WantedLevel = pPlayerPedData->m_Wanted->m_WantedLevel;
    m_Clothes = *pPlayerPedData->m_pClothes;
    m_nChosenWeapon = pPlayerPedData->m_nChosenWeapon;
    m_fMultiplier = pPlayerPedData->m_Wanted->m_fMultiplier;
}

void CPlayerPedDataSaveStructure::Extract(CPlayerPedData *pPlayerPedData)
{
    pPlayerPedData->m_Wanted->m_nWantedLevel = m_nWantedLevel;
    pPlayerPedData->m_Wanted->m_WantedLevel = (eWantedLevel)m_WantedLevel;
    *pPlayerPedData->m_pClothes = m_Clothes;
    pPlayerPedData->m_nChosenWeapon = m_nChosenWeapon;
    pPlayerPedData->m_Wanted->m_fMultiplier = m_fMultiplier;
}

void CPlayerInfoSaveStructure::Construct(CPlayerInfo *pPlayerInfo)
{
    m_Score = pPlayerInfo->Score;

    m_CarDensityForCurrentZone = pPlayerInfo->CarDensityForCurrentZone;
    m_PlayerState = pPlayerInfo->PlayerState;
    m_RoadDensityAroundPlayer = pPlayerInfo->RoadDensityAroundPlayer;
    m_DisplayScore = pPlayerInfo->DisplayScore;
    m_TimeLastEaten = pPlayerInfo->TimeLastEaten;
    m_CollectablesPickedUp = pPlayerInfo->CollectablesPickedUp;
    m_TotalNumCollectables = pPlayerInfo->TotalNumCollectables;
    m_DoesNotGetTired = pPlayerInfo->DoesNotGetTired;
    m_FastReload = pPlayerInfo->FastReload;
    m_FireProof = pPlayerInfo->FireProof;
    m_MaxHealth = pPlayerInfo->MaxHealth;
    m_MaxArmour = pPlayerInfo->MaxArmour;
    m_bGetOutOfJailFree = pPlayerInfo->bGetOutOfJailFree;
    m_bFreeHealthCare = pPlayerInfo->bFreeHealthCare;
    m_bCanDoDriveBy = pPlayerInfo->bCanDoDriveBy;

    m_nBustedAudioStatus = pPlayerInfo->m_nBustedAudioStatus;
    m_nLastBustMessageNumber = pPlayerInfo->m_nLastBustMessageNumber;
}

void CPlayerInfoSaveStructure::Extract(CPlayerInfo *pPlayerInfo)
{
    pPlayerInfo->Score = m_Score;

    pPlayerInfo->CarDensityForCurrentZone = m_CarDensityForCurrentZone;
    pPlayerInfo->PlayerState = m_PlayerState;
    pPlayerInfo->CarDensityForCurrentZone = m_CarDensityForCurrentZone;
    pPlayerInfo->RoadDensityAroundPlayer = m_RoadDensityAroundPlayer;
    pPlayerInfo->DisplayScore = m_DisplayScore;
    pPlayerInfo->TimeLastEaten = m_TimeLastEaten;

    pPlayerInfo->CollectablesPickedUp = m_CollectablesPickedUp;
    pPlayerInfo->TotalNumCollectables = m_TotalNumCollectables;
    pPlayerInfo->DoesNotGetTired = m_DoesNotGetTired;
    pPlayerInfo->FastReload = m_FastReload;
    pPlayerInfo->FireProof = m_FireProof;
    pPlayerInfo->MaxHealth = m_MaxHealth;
    pPlayerInfo->MaxArmour = m_MaxArmour;
    pPlayerInfo->bGetOutOfJailFree = m_bGetOutOfJailFree;
    pPlayerInfo->bFreeHealthCare = m_bFreeHealthCare;
    pPlayerInfo->bCanDoDriveBy = m_bCanDoDriveBy;

    pPlayerInfo->m_nBustedAudioStatus = m_nBustedAudioStatus;
    pPlayerInfo->m_nLastBustMessageNumber = m_nLastBustMessageNumber;
}

void CGangWarsSaveStructure::Construct()
{
    int32 i;

    m_bGangWarsActive = CGangWars::bGangWarsActive;
    m_State = CGangWars::State;
    m_TimeStarted = CGangWars::TimeStarted;

    m_ZoneInfoToFightOver = -1;

    if (CGangWars::pZoneInfoToFightOver)
    {
        for (i = 0; i < CTheZones::TotalNumberOfZoneInfos; i++)
        {
            if (CGangWars::pZoneInfoToFightOver == &CTheZones::ZoneInfoArray[i])
            {
                m_ZoneInfoToFightOver = i;
                break;
            }
        }
    }

    m_ZoneToFightOver = -1;

    if (CGangWars::pZoneToFightOver)
    {
        for (i = 0; i < CTheZones::TotalNumberOfNavigationZones; i++)
        {
            if (CGangWars::pZoneToFightOver == &CTheZones::NavigationZoneArray[i])
            {
                m_ZoneToFightOver = i;
                break;
            }
        }
    }

    m_CoorsOfPlayerAtStartOfWar = CGangWars::CoorsOfPlayerAtStartOfWar;
    m_Gang1 = CGangWars::Gang1;
    m_Gang2 = CGangWars::Gang2;
    m_WarFerocity = CGangWars::WarFerocity;
    m_LastTimeInArea = CGangWars::LastTimeInArea;
    m_State2 = CGangWars::State2;
    m_TimeTillNextAttack = CGangWars::TimeTillNextAttack;
    m_PointOfAttack = CGangWars::PointOfAttack;
    m_FightTimer = CGangWars::FightTimer;
    m_RadarBlip = CGangWars::RadarBlip;
    m_bPlayerIsCloseby = CGangWars::bPlayerIsCloseby;
    m_TerritoryUnderControlPercentage = CGangWars::TerritoryUnderControlPercentage;
    m_Difficulty = CGangWars::Difficulty;
    m_CanTriggerGangWarWhenOnAMission = CGangWars::bCanTriggerGangWarWhenOnAMission;
    m_bTrainingMission = CGangWars::bTrainingMission;
    m_ZoneInfoForTraining = CGangWars::ZoneInfoForTraining;
}

void CGangWarsSaveStructure::Extract()
{
    CGangWars::bGangWarsActive = m_bGangWarsActive;
    CGangWars::State = m_State;
    CGangWars::TimeStarted = m_TimeStarted;

    if (m_ZoneInfoToFightOver == -1)
        CGangWars::pZoneInfoToFightOver = NULL;
    else
        CGangWars::pZoneInfoToFightOver = &CTheZones::ZoneInfoArray[m_ZoneInfoToFightOver];

    if (m_ZoneToFightOver == -1)
        CGangWars::pZoneToFightOver = NULL;
    else
        CGangWars::pZoneToFightOver = &CTheZones::NavigationZoneArray[m_ZoneToFightOver];

    CGangWars::CoorsOfPlayerAtStartOfWar = m_CoorsOfPlayerAtStartOfWar;
    CGangWars::Gang1 = m_Gang1;
    CGangWars::Gang2 = m_Gang2;
    CGangWars::WarFerocity = m_WarFerocity;
    CGangWars::LastTimeInArea = m_LastTimeInArea;
    CGangWars::State2 = m_State2;
    CGangWars::TimeTillNextAttack = m_TimeTillNextAttack;
    CGangWars::PointOfAttack = m_PointOfAttack;
    CGangWars::FightTimer = m_FightTimer;
    CGangWars::RadarBlip = m_RadarBlip;
    CGangWars::bPlayerIsCloseby = m_bPlayerIsCloseby;
    CGangWars::TerritoryUnderControlPercentage = m_TerritoryUnderControlPercentage;
    CGangWars::Difficulty = m_Difficulty;
    CGangWars::bCanTriggerGangWarWhenOnAMission = m_CanTriggerGangWarWhenOnAMission;
    CGangWars::bTrainingMission = m_bTrainingMission;
    CGangWars::ZoneInfoForTraining = m_ZoneInfoForTraining;
}

bool CObject::Save()
{
    CObjectSaveStructure ObjectSaveStructure;
    int32 SizeOfSaveStructure;
    ObjectSaveStructure.Construct(this);
    SizeOfSaveStructure = sizeof(CObjectSaveStructure);
    CGenericGameStorage::SaveDataToWorkBuffer(&SizeOfSaveStructure, sizeof(SizeOfSaveStructure));
    CGenericGameStorage::SaveDataToWorkBuffer(&ObjectSaveStructure, sizeof(CObjectSaveStructure));
    return true;
}

bool CObject::Load()
{
    int32 SizeOfSaveStructure;
    CObjectSaveStructure ObjectSaveStructure;
    CGenericGameStorage::LoadDataFromWorkBuffer(&SizeOfSaveStructure, sizeof(SizeOfSaveStructure));
    CGenericGameStorage::LoadDataFromWorkBuffer(&ObjectSaveStructure, sizeof(CObjectSaveStructure));
    ObjectSaveStructure.Extract(this);
    return true;
}

bool CPed::Save()
{
    int32 SizeOfSaveStructure;
    CPedSaveStructure PedSaveStructure;
    PedSaveStructure.Construct(this);
    SizeOfSaveStructure = sizeof(CPedSaveStructure);
    CGenericGameStorage::SaveDataToWorkBuffer(&SizeOfSaveStructure, sizeof(SizeOfSaveStructure));
    CGenericGameStorage::SaveDataToWorkBuffer(&PedSaveStructure, sizeof(CPedSaveStructure));
    return true;
}

bool CPed::Load()
{
    int32 SizeOfSaveStructure;
    CPedSaveStructure PedSaveStructure;
    CGenericGameStorage::LoadDataFromWorkBuffer(&SizeOfSaveStructure, sizeof(SizeOfSaveStructure));
    CGenericGameStorage::LoadDataFromWorkBuffer(&PedSaveStructure, sizeof(CPedSaveStructure));
    PedSaveStructure.Extract(this);
    return true;
}

bool CPlayerPed::Save()
{
    int32 SizeOfSaveStructure;
    CPlayerPedDataSaveStructure PlayerPedDataSaveStructure;
    PlayerPedDataSaveStructure.Construct(GetPlayerData());
    CPed::Save();
    SizeOfSaveStructure = sizeof(CPlayerPedDataSaveStructure);
    CGenericGameStorage::SaveDataToWorkBuffer(&SizeOfSaveStructure, sizeof(SizeOfSaveStructure));
    CGenericGameStorage::SaveDataToWorkBuffer(&PlayerPedDataSaveStructure, sizeof(CPlayerPedDataSaveStructure));
    return true;
}

bool CPlayerPed::Load()
{
    int32 SizeOfSaveStructure;
    CPlayerPedDataSaveStructure PlayerPedDataSaveStructure;
    CPed::Load();
    CGenericGameStorage::LoadDataFromWorkBuffer(&SizeOfSaveStructure, sizeof(SizeOfSaveStructure));
    CGenericGameStorage::LoadDataFromWorkBuffer(&PlayerPedDataSaveStructure, sizeof(CPlayerPedDataSaveStructure));
    PlayerPedDataSaveStructure.Extract(GetPlayerData());
    return true;
}

void CPedIntelligence::Save()
{
    int saveTasks = 0;
    CTaskManager *taskMan = &m_taskManager;
    for (int i = 0; i < CTaskManager::TASK_PRIORITY_MAX; i++)
    {
        CTask *task = taskMan->GetTask(i);
        if (task)
            saveTasks++;
    }

    if (UseDataFence)
        AddDataFence();
    CGenericGameStorage::SaveDataToWorkBuffer(&saveTasks, sizeof(saveTasks));
    if (saveTasks)
    {
        for (int i = 0; i < CTaskManager::TASK_PRIORITY_MAX; i++)
        {
            CTask *task = taskMan->GetTask(i);
            if (task == NULL)
            {
                int zero = -1;
                if (UseDataFence)
                    AddDataFence();
                CGenericGameStorage::SaveDataToWorkBuffer(&zero, sizeof(zero));
            }
            else
            {
                int taskType = task->GetTaskType();
                if (UseDataFence)
                    AddDataFence();
                CGenericGameStorage::SaveDataToWorkBuffer(&taskType, sizeof(taskType));
                task->Serialize();
            }
        }
    }

    for (int i = 0; i < CEventGroup::MAX_NUM_EVENTS; i++)
    {
        CEvent *ev = m_eventGroup.GetEvent(i);
        if (ev)
        {
            int eventType = ev->GetEventType();
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&eventType, sizeof(eventType));
            if (eventType == 32)  // EVENT_SCRIPT_COMMAND, a number here: the CU has no eEventType
            {
                CEventScriptCommand *evScript = (CEventScriptCommand *)ev;
                CTask *task = evScript->GetTask();
                task->Serialize();
            }
        }
        else
        {
            int eventType = -1;
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&eventType, sizeof(eventType));
        }
    }
}

void CPedIntelligence::Load()
{
    if (UseDataFence)
        ReadDataFence();
    int saveTasks;
    CGenericGameStorage::LoadDataFromWorkBuffer(&saveTasks, sizeof(saveTasks));
    if (saveTasks)
    {
        for (int i = 0; i < CTaskManager::TASK_PRIORITY_MAX; i++)
        {
            if (UseDataFence)
                ReadDataFence();
            int taskType;
            CGenericGameStorage::LoadDataFromWorkBuffer(&taskType, sizeof(taskType));
            if (taskType != -1)
            {
                CTask *task = CTask::CreateTask();
                int IndexNo = CPools::GetPedRef(loadingPed);
                if (task)
                {
                    if (i == CTaskManager::TASK_PRIORITY_PRIMARY)
                        AddTaskPrimary(task, false);
                    else if (i == CTaskManager::TASK_PRIORITY_DEFAULT)
                        AddTaskDefault(task, false);
                }
            }
        }
    }

    for (int i = 0; i < CEventGroup::MAX_NUM_EVENTS; i++)
    {
        if (UseDataFence)
            ReadDataFence();
        int eventType;
        CGenericGameStorage::LoadDataFromWorkBuffer(&eventType, sizeof(eventType));
        if (eventType == 32)  // EVENT_SCRIPT_COMMAND, a number here: the CU has no eEventType
        {
            CTask *task = CTask::CreateTask();
            int IndexNo = CPools::GetPedRef(loadingPed);
            missionScript->GivePedScriptedTask(IndexNo, task, COMMAND_TASK_ENTER_CAR_AS_DRIVER);
        }
    }
}

bool CVehicle::Save()
{
    int32 SizeOfSaveStructure;
    CVehicleSaveStructure VehicleSaveStructure;
    VehicleSaveStructure.Construct(this);
    SizeOfSaveStructure = sizeof(CVehicleSaveStructure);
    CGenericGameStorage::SaveDataToWorkBuffer(&SizeOfSaveStructure, sizeof(SizeOfSaveStructure));
    CGenericGameStorage::SaveDataToWorkBuffer(&VehicleSaveStructure, sizeof(CVehicleSaveStructure));
    return true;
}

bool CVehicle::Load()
{
    int32 SizeOfSaveStructure;
    CVehicleSaveStructure VehicleSaveStructure;
    CGenericGameStorage::LoadDataFromWorkBuffer(&SizeOfSaveStructure, sizeof(SizeOfSaveStructure));
    CGenericGameStorage::LoadDataFromWorkBuffer(&VehicleSaveStructure, sizeof(CVehicleSaveStructure));
    VehicleSaveStructure.Extract(this);
    return true;
}

bool CAutomobile::Save()
{
    CVehicle::Save();

    CGenericGameStorage::SaveDataToWorkBuffer(&Damage, sizeof(Damage));
    return true;
}

bool CAutomobile::Load()
{
    CVehicle::Load();

    CGenericGameStorage::LoadDataFromWorkBuffer(&Damage, sizeof(Damage));
    return true;
}

bool CStreaming::Save()
{
    uint8 flags;

    // each resource's streaming flags if it's loaded, else 0xff
    for (int32 i = 0; i < NUM_RESOURCE_IDS; i++)
    {
        flags = 0xff;

        if (ms_aInfoForModel[i].GetStatus() == STRINFO_LOADED)
            flags = ms_aInfoForModel[i].GetFlags();
        CGenericGameStorage::SaveDataToWorkBuffer(&flags, sizeof(flags));
    }
    return true;
}

bool CStreaming::Load()
{
    uint8 flags;

    for (int32 i = 0; i < NUM_RESOURCE_IDS; i++)
    {
        CGenericGameStorage::LoadDataFromWorkBuffer(&flags, sizeof(flags));

        if (ms_aInfoForModel[i].GetStatus() == STRINFO_LOADED && flags != 0xff)
            ms_aInfoForModel[i].SetFlag(flags);
    }
    return true;
}

bool CPools::SaveVehiclePool()
{
    int NumVehiclesToSave = 0;
    int SlotNo;
    int32 PoolIndex;
    int32 ModelIndex;
    UInt32 NoOfSlots;
    CVehicle *pVehicle;
    bool PassengerFound;
    int PassengerNumber;

    NoOfSlots = ms_pVehiclePool->GetSize();

    for (SlotNo = 0; SlotNo < NoOfSlots; SlotNo++)
    {
        pVehicle = GetVehiclePool().GetSlot(SlotNo);
        if (pVehicle && (pVehicle->GetVehicleCreatedBy() == MISSION_VEHICLE ||
                         (pVehicle->pDriver && pVehicle->pDriver->IsPlayer()) || IsMissionSave))
        {
            PassengerFound = false;
            PassengerNumber = 0;
            // the line table puts the exit test on the `while` keyword (1246:4), as this two-term condition does
            while (PassengerNumber < 8 && !PassengerFound)
            {
                if (pVehicle->pPassengers[PassengerNumber])
                    PassengerFound = true;
                PassengerNumber++;
            }
            if ((pVehicle->pDriver == NULL && !PassengerFound) ||
                (pVehicle->pDriver && pVehicle->pDriver->IsPlayer()) || IsMissionSave)
                NumVehiclesToSave++;
        }
    }

    CGenericGameStorage::SaveDataToWorkBuffer(&NumVehiclesToSave, sizeof(NumVehiclesToSave));

    for (SlotNo = 0; SlotNo < NoOfSlots; SlotNo++)
    {
        pVehicle = ms_pVehiclePool->GetSlot(SlotNo);
        if (pVehicle && (pVehicle->GetVehicleCreatedBy() == MISSION_VEHICLE ||
                         (pVehicle->pDriver && pVehicle->pDriver->IsPlayer()) || IsMissionSave))
        {
            PassengerFound = false;
            PassengerNumber = 0;
            while (PassengerNumber < 8 && !PassengerFound)
            {
                if (pVehicle->pPassengers[PassengerNumber])
                    PassengerFound = true;
                PassengerNumber++;
            }
            if ((pVehicle->pDriver == NULL && !PassengerFound) ||
                (pVehicle->pDriver && pVehicle->pDriver->IsPlayer()) || IsMissionSave)
            {
                PoolIndex = GetVehicleRef(pVehicle);
                ModelIndex = pVehicle->GetModelIndex();
                CGenericGameStorage::SaveDataToWorkBuffer(&PoolIndex, sizeof(PoolIndex));
                CGenericGameStorage::SaveDataToWorkBuffer(&ModelIndex, sizeof(ModelIndex));

                pVehicle->Save();

                if (pVehicle->GetVehicleType() == VEHICLE_TYPE_TRAIN)
                {
                    CTrain::CTrainFlags trainflags = ((CTrain *)pVehicle)->m_nTrainFlags;
                    CGenericGameStorage::SaveDataToWorkBuffer(&trainflags, sizeof(trainflags));
                    if (pVehicle->GetVehicleCreatedBy() == MISSION_VEHICLE)
                        CGenericGameStorage::SaveDataToWorkBuffer(&CTrain::bDisableRandomTrains,
                                                                  sizeof(CTrain::bDisableRandomTrains));
                }

                int IndexNo = -1;
                if (pVehicle->pDriver)
                    IndexNo = GetPedRef(pVehicle->pDriver);
                CGenericGameStorage::SaveDataToWorkBuffer(&IndexNo, sizeof(IndexNo));

                for (int PassengerNumber = 0; PassengerNumber < 8; PassengerNumber++)
                {
                    int IndexNo = -1;
                    if (pVehicle->pPassengers[PassengerNumber])
                        IndexNo = GetPedRef(pVehicle->pPassengers[PassengerNumber]);
                    CGenericGameStorage::SaveDataToWorkBuffer(&IndexNo, sizeof(IndexNo));
                }
            }
        }
    }

    {
        int slot = GettPoolVehicleRef(CWorld::Players[0].pRemoteVehicle);
        if (UseDataFence)
            AddDataFence();
        CGenericGameStorage::SaveDataToWorkBuffer(&slot, sizeof(slot));
    }
    if (TheCamera.pTargetEntity)
    {
        {
            int type = TheCamera.pTargetEntity->GetType();
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&type, sizeof(type));
        }
        if (TheCamera.pTargetEntity->GetIsTypePed())
        {
            int pslot = GettPoolPedRef((CPed *)TheCamera.pTargetEntity);
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&pslot, sizeof(pslot));
        }
        else if (TheCamera.pTargetEntity->GetIsTypeVehicle())
        {
            int pslot = GettPoolVehicleRef((CVehicle *)TheCamera.pTargetEntity);
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&pslot, sizeof(pslot));
        }
    }
    if (CWorld::Players[0].pPed->m_pMyVehicle)
    {
        CVehicle *towed = CWorld::Players[0].pPed->m_pMyVehicle->GetVehicleTowedByThisOne();
        {
            int slot = GettPoolVehicleRef(towed);
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&slot, sizeof(slot));
        }
    }
    else
    {
        int slot = -1;
        if (UseDataFence)
            AddDataFence();
        CGenericGameStorage::SaveDataToWorkBuffer(&slot, sizeof(slot));
    }
    return true;
}

bool CPools::LoadVehiclePool()
{
    int NumOfVehiclesToLoad;
    int NumOfVehiclesLoaded;
    int32 PoolIndex;
    int32 ModelIndex;
    CVehicle *pNewVehicle;

    CGenericGameStorage::LoadDataFromWorkBuffer(&NumOfVehiclesToLoad, sizeof(NumOfVehiclesToLoad));

    NumOfVehiclesLoaded = 0;
    while (NumOfVehiclesLoaded < NumOfVehiclesToLoad)
    {
        CGenericGameStorage::LoadDataFromWorkBuffer(&PoolIndex, sizeof(PoolIndex));
        CGenericGameStorage::LoadDataFromWorkBuffer(&ModelIndex, sizeof(ModelIndex));

        CStreaming::RequestModel(ModelIndex, STRFLAG_FORCE_LOAD);
        CStreaming::LoadAllRequestedModels(false);

        unsigned int driverInCar = CWorld::Players[0].pPed->m_nPedFlags.bInVehicle;
        CWorld::Players[0].pPed->m_nPedFlags.bInVehicle = false;

        switch (((CVehicleModelInfo *)CModelInfo::GetModelInfo(ModelIndex))->GetVehicleClass())
        {
        case VEHICLE_TYPE_BOAT:
            pNewVehicle = new (PoolIndex) CBoat(ModelIndex, RANDOM_VEHICLE);
            break;
        case VEHICLE_TYPE_TRAIN:
            pNewVehicle = new (PoolIndex) CTrain(ModelIndex, RANDOM_VEHICLE);
            break;
        case VEHICLE_TYPE_BIKE:
            pNewVehicle = new (PoolIndex) CBike(ModelIndex, RANDOM_VEHICLE);
            ((CBike *)pNewVehicle)->m_nBikeFlags.bOnSideStand = true;
            break;
        case VEHICLE_TYPE_BMX:
            pNewVehicle = new (PoolIndex) CBmx(ModelIndex, RANDOM_VEHICLE);
            ((CBike *)pNewVehicle)->m_nBikeFlags.bOnSideStand = true;
            break;
        case VEHICLE_TYPE_MONSTERTRUCK:
            pNewVehicle = new (PoolIndex) CMonsterTruck(ModelIndex, RANDOM_VEHICLE);
            break;
        case VEHICLE_TYPE_QUADBIKE:
            pNewVehicle = new (PoolIndex) CQuadBike(ModelIndex, RANDOM_VEHICLE);
            break;
        case VEHICLE_TYPE_HELI:
            pNewVehicle = new (PoolIndex) CHeli(ModelIndex, RANDOM_VEHICLE);
            break;
        case VEHICLE_TYPE_PLANE:
            pNewVehicle = new (PoolIndex) CPlane(ModelIndex, RANDOM_VEHICLE);
            break;
        case VEHICLE_TYPE_TRAILER:
            pNewVehicle = new (PoolIndex) CTrailer(ModelIndex, RANDOM_VEHICLE);
            break;
        default:
            pNewVehicle = new (PoolIndex) CAutomobile(ModelIndex, RANDOM_VEHICLE, true);
            break;
        }

        CWorld::Players[0].pPed->m_nPedFlags.bInVehicle = driverInCar;

        pNewVehicle->Load();

        if (pNewVehicle->GetVehicleType() == VEHICLE_TYPE_TRAIN)
        {
            CTrain::CTrainFlags *trainflags = &((CTrain *)pNewVehicle)->m_nTrainFlags;
            CGenericGameStorage::LoadDataFromWorkBuffer(trainflags, sizeof(CTrain::CTrainFlags));
            if (pNewVehicle->GetVehicleCreatedBy() == MISSION_VEHICLE)
                CGenericGameStorage::LoadDataFromWorkBuffer(&CTrain::bDisableRandomTrains,
                                                            sizeof(CTrain::bDisableRandomTrains));
        }

        CCarCtrl::NumRandomCars--;
        CCarCtrl::UpdateCarCount(pNewVehicle, false);

        CWorld::Add(pNewVehicle);

        NumOfVehiclesLoaded++;

        int IndexNo = -1;
        CGenericGameStorage::LoadDataFromWorkBuffer(&IndexNo, sizeof(IndexNo));
        if (IndexNo != -1)
        {
            CPed *pPed = CPools::GetPed(IndexNo);
            if (pPed)
            {
                pPed->GetPedIntelligence()->FlushImmediately(false);
                CTaskSimpleCarSetPedInAsDriver task(pNewVehicle, NULL);
                task.SetIsWarpingPedIntoCar();
                task.ProcessPed(pPed);
            }
        }

        for (int PassengerNumber = 0; PassengerNumber < 8; PassengerNumber++)
        {
            CGenericGameStorage::LoadDataFromWorkBuffer(&IndexNo, sizeof(IndexNo));
            if (IndexNo != -1)
            {
                CPed *pPed = CPools::GetPed(IndexNo);
                if (pPed)
                {
                    pPed->m_nPedFlags.bInVehicle = false;
                    int iTargetDoor = CCarEnterExit::ComputeTargetDoorToEnterAsPassenger(*pNewVehicle, PassengerNumber);
                    CTaskSimpleCarSetPedInAsPassenger *pTask =
                        new CTaskSimpleCarSetPedInAsPassenger(pNewVehicle, iTargetDoor, NULL);
                    pTask->SetIsWarpingPedIntoCar();
                    pTask->ProcessPed(pPed);
                }
            }
        }

        if (pNewVehicle->GetVehicleCreatedBy() == MISSION_VEHICLE)
        {
            int VehicleIndex = GetVehiclePool().GetIndex(pNewVehicle);
            CTheScripts::MissionCleanUp.AddEntityToList(VehicleIndex, CLEANUP_CAR);
        }
    }

    int slot;
    if (UseDataFence)
        ReadDataFence();
    CGenericGameStorage::LoadDataFromWorkBuffer(&slot, sizeof(slot));
    CVehicle *veh = GetPoolVehicle(slot);
    if (veh)
    {
        CWorld::Players[0].pRemoteVehicle = veh;
        if (FindPlayerVehicle(-1, false))
            // the vehicle the player sits in while driving the remote-controlled one
            FindPlayerVehicle(-1, false)->SetStatus(STATUS_PLAYER_DISABLED);
    }

    int enttype;
    if (UseDataFence)
        ReadDataFence();
    CGenericGameStorage::LoadDataFromWorkBuffer(&enttype, sizeof(enttype));
    if (enttype == ENTITY_TYPE_PED)
    {
        int pslot;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&pslot, sizeof(pslot));
        CPed *ped = GetPoolPed(pslot);
        if (ped)
            TheCamera.Cams[0].CamTargetEntity = ped;
    }
    else if (enttype == ENTITY_TYPE_VEHICLE)
    {
        int pslot;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&pslot, sizeof(pslot));
        CVehicle *veh = GetPoolVehicle(pslot);
        if (veh)
            TheCamera.Cams[0].CamTargetEntity = veh;
    }

    if (TheCamera.Cams[0].CamTargetEntity == NULL)
        TheCamera.Cams[0].CamTargetEntity = CWorld::Players[0].pPed;

    int tslot;
    if (UseDataFence)
        ReadDataFence();
    CGenericGameStorage::LoadDataFromWorkBuffer(&tslot, sizeof(tslot));
    if (tslot >= 0)
    {
        CVehicle *veh = GetPoolVehicle(tslot);
        if (veh)
        {
            veh->m_pTowingVehicle = CWorld::Players[0].pPed->m_pMyVehicle;
            veh->SetStatus(STATUS_TRAILER);
        }
    }

    return true;
}

bool CPools::SaveObjectPool()
{
    int SlotNo;
    int NumObjects = 0;
    int32 PoolIndex;
    int32 ModelIndex;
    CObject *pObject;

    UInt32 NoOfSlots = ms_pObjectPool->GetSize();

    for (SlotNo = 0; SlotNo < NoOfSlots; SlotNo++)
    {
        pObject = GetObjectPool().GetSlot(SlotNo);
        if (pObject && pObject->ObjectCreatedBy == MISSION_OBJECT)
            NumObjects++;
    }

    if (UseDataFence)
        AddDataFence();
    CGenericGameStorage::SaveDataToWorkBuffer(&NumObjects, sizeof(NumObjects));

    if (NumObjects == 0)
    {
        CGenericGameStorage::SetStorageFailed(true);
        return false;
    }

    for (SlotNo = 0; SlotNo < NoOfSlots; SlotNo++)
    {
        pObject = ms_pObjectPool->GetSlot(SlotNo);
        if (pObject && pObject->ObjectCreatedBy == MISSION_OBJECT)
        {
            PoolIndex = GetObjectRef(pObject);
            ModelIndex = pObject->GetModelIndex();
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&PoolIndex, sizeof(PoolIndex));
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&ModelIndex, sizeof(ModelIndex));
            pObject->Save();
        }
    }
    return true;
}

// Mission objects at these positions may share them with another object (LoadObjectPool's isDup)
static CVector dupPos[NUM_DUPLICATE_OBJECT_POSITIONS] = {
    CVector(-2080.441f, 256.015f, 66.869f),     CVector(-2080.441f, 256.007f, 99.408f),
    CVector(-1582.4269f, 89.073135f, 26.9332f), CVector(-1582.4269f, 89.073135f, 26.9332f),
    CVector(-1582.4269f, 89.073135f, 26.9332f), CVector(-1582.1239f, 91.23703f, 35.4432f),
    CVector(2399.202f, 1879.139f, 37.55f),      CVector(2399.202f, 1879.139f, 70.071f),
    CVector(315.248f, 1086.9092f, 1908.6315f),  CVector(316.465f, 1086.9092f, 1908.6315f),
    CVector(316.465f, 1086.9092f, 1908.6315f),  CVector(-1547.9777f, 123.9883f, 26.9332f),
    CVector(-1547.9777f, 123.9883f, 26.9332f),  CVector(-1547.9777f, 123.9883f, 26.9332f),
    CVector(-1546.5731f, 125.6621f, 35.4432f),  CVector(-1610.6257f, 60.874172f, 26.9332f),
    CVector(-1610.6257f, 60.874172f, 26.9332f), CVector(-1610.6257f, 60.874172f, 26.9332f),
    CVector(-1609.0415f, 62.37895f, 35.4432f),  CVector(-1578.6163f, 92.88363f, 26.9332f),
    CVector(-1578.6163f, 92.88363f, 26.9332f),  CVector(-1578.6163f, 92.88363f, 26.9332f),
    CVector(-1577.1788f, 94.529175f, 35.4432f),
};

bool CPools::LoadObjectPool()
{
    int32 PoolIndex;
    int32 ModelIndex;
    int NumOfObjectsToLoad = 0;
    int NumOfObjectsLoaded;
    CObject *pNewObject;

    if (UseDataFence)
        ReadDataFence();
    // original bug (harmless): the count and, below, the pool and model indices are integers read through float
    // pointers (LoadDataFromWorkBuffer<float> in the DWARF); the bytes are copied as they are
    CGenericGameStorage::LoadDataFromWorkBuffer((float *)&NumOfObjectsToLoad, sizeof(NumOfObjectsToLoad));
    if (NumOfObjectsToLoad == 0)
    {
        CGenericGameStorage::SetStorageFailed(true);
        return false;
    }

    int removalIDsSize = 0;
    int removalIDs[MAX_LOADED_OBJECTS];
    int objectsLoadedSize = 0;
    CObject *objectsLoaded[MAX_LOADED_OBJECTS];
    for (unsigned int curObj = 0; curObj < MAX_LOADED_OBJECTS; curObj++)
    {
        removalIDs[curObj] = -1;
        objectsLoaded[curObj] = NULL;
    }

    for (NumOfObjectsLoaded = 0; NumOfObjectsLoaded < NumOfObjectsToLoad; NumOfObjectsLoaded++)
    {
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer((float *)&PoolIndex, sizeof(PoolIndex));
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer((float *)&ModelIndex, sizeof(ModelIndex));

        if ((pNewObject = ms_pObjectPool->GetSlot(PoolIndex >> 8)) != NULL)
        {
            CPopulation::ConvertToDummyObject(pNewObject);
        }

        pNewObject = new (PoolIndex) CObject(ModelIndex, false);
        pNewObject->Load();

        bool isDup = false;
        for (unsigned int curDup = 0; curDup < NUM_DUPLICATE_OBJECT_POSITIONS; curDup++)
        {
            if ((pNewObject->GetPosition() - dupPos[curDup]).Magnitude() < 0.01f)
            {
                isDup = true;
                break;
            }
        }

        // an object at an earlier one's position replaces it (the earlier one is removed at the end), unless it's at
        // one of dupPos or is model 3077 or 3085
        if (NumOfObjectsLoaded == 0)
        {
            // the increment is its own statement (the store's '=' is at column 37 in the arm64 line table; the two
            // increments are merged there, line 0)
            objectsLoaded[objectsLoadedSize] = pNewObject;
            objectsLoadedSize++;
        }
        else if (!isDup)
        {
            bool shared = false;
            for (int curPoint = 0; curPoint < objectsLoadedSize; curPoint++)
            {
                bool skipShareTest = false;
                if (pNewObject->GetModelIndex() == MODEL_NF_BLACKBOARD ||
                    pNewObject->GetModelIndex() == MODEL_NF_LIST_1)
                    skipShareTest = true;
                if (!skipShareTest && objectsLoaded[curPoint]->GetPosition() == pNewObject->GetPosition())
                {
                    removalIDs[removalIDsSize] = curPoint;
                    removalIDsSize++;
                    shared = true;
                    break;
                }
            }
            if (!shared)
            {
                objectsLoaded[objectsLoadedSize] = pNewObject;
                objectsLoadedSize++;
            }
        }

        CWorld::Add(pNewObject);
    }

    for (unsigned int curID = 0; curID < removalIDsSize; curID++)
        CWorld::Remove(objectsLoaded[removalIDs[curID]]);

    return true;
}

// defined in GenericGameStorage_overlap.cpp
extern "C" bool DoingCheckpointLoad;

void SaveSomeStaticSettings()
{
    CGenericGameStorage::SaveDataToWorkBuffer(&CCarCtrl::CarDensityMultiplier, sizeof(CCarCtrl::CarDensityMultiplier));
    CGenericGameStorage::SaveDataToWorkBuffer(&CCarCtrl::bAllowEmergencyServicesToBeCreated,
                                              sizeof(CCarCtrl::bAllowEmergencyServicesToBeCreated));
    CGenericGameStorage::SaveDataToWorkBuffer(&CPopulation::PedDensityMultiplier,
                                              sizeof(CPopulation::PedDensityMultiplier));
}

void LoadSomeStaticSettings()
{
    CGenericGameStorage::LoadDataFromWorkBuffer(&CCarCtrl::CarDensityMultiplier,
                                                sizeof(CCarCtrl::CarDensityMultiplier));
    CGenericGameStorage::LoadDataFromWorkBuffer(&CCarCtrl::bAllowEmergencyServicesToBeCreated,
                                                sizeof(CCarCtrl::bAllowEmergencyServicesToBeCreated));
    CGenericGameStorage::LoadDataFromWorkBuffer(&CPopulation::PedDensityMultiplier,
                                                sizeof(CPopulation::PedDensityMultiplier));
}

bool CPools::Save()
{
    SavePedPool();

    SaveVehiclePool();

    if (IsMissionSave)
    {
        SavePedTasks();
        CPedGroups::Save();
        CDecisionMakerTypes::Save();
        CUserDisplay::OnscnTimer.Save();
        CPedScriptedTaskRecord::Save();
        AudioEngine.Save();
        SaveSomeStaticSettings();
    }

    bool ret = SaveObjectPool();
    if (IsMissionSave)
    {
        if (UseDataFence)
            AddDataFence();
        CGenericGameStorage::SaveDataToWorkBuffer(&CPopulation::m_bDontCreateRandomGangMembers,
                                                  sizeof(CPopulation::m_bDontCreateRandomGangMembers));
        if (UseDataFence)
            AddDataFence();
        CGenericGameStorage::SaveDataToWorkBuffer(&CPopulation::m_bOnlyCreateRandomGangMembers,
                                                  sizeof(CPopulation::m_bOnlyCreateRandomGangMembers));

        CTheScripts::SaveAfter();
    }

    return ret;
}

bool CPools::Load()
{
    LoadPedPool();

    LoadVehiclePool();

    if (IsMissionSave)
    {
        DoingCheckpointLoad = true;

        LoadPedTasks();
        CPedGroups::Load();
        CDecisionMakerTypes::Load();
        CUserDisplay::OnscnTimer.Load();
        CPedScriptedTaskRecord::Load();
        AudioEngine.Load();
        LoadSomeStaticSettings();
    }

    bool ret = LoadObjectPool();
    if (IsMissionSave)
    {
        // original bug (harmless): two bools read through float pointers (LoadDataFromWorkBuffer<float> in the
        // DWARF); only sizeof(bool) bytes are copied
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer((float *)&CPopulation::m_bDontCreateRandomGangMembers,
                                                    sizeof(CPopulation::m_bDontCreateRandomGangMembers));
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer((float *)&CPopulation::m_bOnlyCreateRandomGangMembers,
                                                    sizeof(CPopulation::m_bOnlyCreateRandomGangMembers));

        CTheScripts::LoadAfter();
    }

    return ret;
}

void CDecisionMakerTypes::Save()
{
    CGenericGameStorage::SaveDataToWorkBuffer(m_bIsActive, sizeof(m_bIsActive));
    CGenericGameStorage::SaveDataToWorkBuffer(ScriptReferenceIndex, sizeof(ScriptReferenceIndex));
    CGenericGameStorage::SaveDataToWorkBuffer(m_types, sizeof(m_types));
    CGenericGameStorage::SaveDataToWorkBuffer(m_pPedDecisionTypes, sizeof(CDecisionMakerTypes));
}

void CDecisionMakerTypes::Load()
{
    CGenericGameStorage::LoadDataFromWorkBuffer(m_bIsActive, sizeof(m_bIsActive));
    CGenericGameStorage::LoadDataFromWorkBuffer(ScriptReferenceIndex, sizeof(ScriptReferenceIndex));
    CGenericGameStorage::LoadDataFromWorkBuffer(m_types, sizeof(m_types));
    CGenericGameStorage::LoadDataFromWorkBuffer(m_pPedDecisionTypes, sizeof(CDecisionMakerTypes));

    for (int i = 0; i < MAX_NUM_DECISION_MAKER_TYPES; i++)
    {
        // the active types from 15 on are reloaded by name from the ped decision makers' list (15, not
        // DECISION_MAKER_MISSION0's 10: why is unconfirmed)
        if (i >= 15 && m_bIsActive[i])
        {
            int index = CTheScripts::GetUniqueScriptThingIndex(i, SCRIPT_THING_DECISION_MAKER);
            char dmName[256];
            CDecisionMakerTypesFileLoader::GetPedDMName(i - 15, dmName);
            const int dm = CDecisionMakerTypesFileLoader::LoadDecisionMaker(dmName, m_types[i], true, i);

            CTheScripts::MissionCleanUp.AddEntityToList(index, CLEANUP_DECISION_MAKER);
        }
    }
}

void CPedGroups::Save()
{
    CGenericGameStorage::SaveDataToWorkBuffer(ms_activeGroups, sizeof(ms_activeGroups));
    // original bug: 8 bytes, only the first 4 of the 8 groups' references (the load reads the same)
    CGenericGameStorage::SaveDataToWorkBuffer(ScriptReferenceIndex, 8);
    for (int iGroupID = 0; iGroupID < CPedGroups::MAX_NUM_GROUPS; iGroupID++)
    {
        if (ms_activeGroups[iGroupID])
        {
            CPedGroup &pg = ms_groups[iGroupID];
            {
                int slot = GettPoolPedRef(pg.m_lastPedRespondedTo);
                if (UseDataFence)
                    AddDataFence();
                CGenericGameStorage::SaveDataToWorkBuffer(&slot, sizeof(slot));
            }
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&pg.m_followLeader, sizeof(pg.m_followLeader));
            int defaultTaskAllocType = pg.m_intelligence.m_pDefaultTaskAllocator->GetType();
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&defaultTaskAllocType, sizeof(defaultTaskAllocType));
            CPed *leader = pg.GetGroupMembership()->GetLeader();
            {
                int slot = GettPoolPedRef(leader);
                if (UseDataFence)
                    AddDataFence();
                CGenericGameStorage::SaveDataToWorkBuffer(&slot, sizeof(slot));
            }
            for (int gi = 0; gi < CPedGroupMembership::MAX_NUM_MEMBERS; gi++)
            {
                CPed *pPedThis = pg.GetGroupMembership()->GetMember(gi);
                {
                    int gslot = GettPoolPedRef(pPedThis);
                    if (UseDataFence)
                        AddDataFence();
                    CGenericGameStorage::SaveDataToWorkBuffer(&gslot, sizeof(gslot));
                }
            }
        }
    }
}

void CPedGroups::Load()
{
    CGenericGameStorage::LoadDataFromWorkBuffer(ms_activeGroups, sizeof(ms_activeGroups));
    CGenericGameStorage::LoadDataFromWorkBuffer(ScriptReferenceIndex, 8);
    for (int iGroupID = 0; iGroupID < CPedGroups::MAX_NUM_GROUPS; iGroupID++)
    {
        if (ms_activeGroups[iGroupID])
        {
            CPedGroup &pg = ms_groups[iGroupID];
            int slot;
            if (UseDataFence)
                ReadDataFence();
            CGenericGameStorage::LoadDataFromWorkBuffer(&slot, sizeof(slot));
            CPed *ped = GetPoolPed(slot);
            bool8 m_followLeader;
            if (UseDataFence)
                ReadDataFence();
            CGenericGameStorage::LoadDataFromWorkBuffer(&m_followLeader, sizeof(m_followLeader));
            int defaultTaskAllocType;
            if (UseDataFence)
                ReadDataFence();
            CGenericGameStorage::LoadDataFromWorkBuffer(&defaultTaskAllocType, sizeof(defaultTaskAllocType));
            pg.GetGroupIntelligence()->SetDefaultTaskAllocatorType(defaultTaskAllocType);
            int lslot;
            if (UseDataFence)
                ReadDataFence();
            CGenericGameStorage::LoadDataFromWorkBuffer(&lslot, sizeof(lslot));
            CPed *leader = GetPoolPed(lslot);
            if (leader)
            {
                if (!leader->IsPlayer() || pg.GetGroupMembership()->GetLeader() == NULL)
                {
                    CEventScriptCommand event(CTaskManager::TASK_PRIORITY_PRIMARY,
                                              new CTaskComplexBeInGroup(iGroupID, true), false);
                    leader->GetPedIntelligence()->AddEvent(event, false);
                    pg.GetGroupMembership()->SetLeader(leader);
                    pg.Process();
                }
            }
            for (int gi = 0; gi < CPedGroupMembership::MAX_NUM_MEMBERS; gi++)
            {
                int gslot;
                if (UseDataFence)
                    ReadDataFence();
                CGenericGameStorage::LoadDataFromWorkBuffer(&gslot, sizeof(gslot));
                // the DWARF has gped in a block of its own inside the loop's, starting at GetPoolPed's code
                if (CPed *gped = GetPoolPed(gslot))
                {
                    if (!gped->IsPlayer() && leader != gped)
                    {
                        CEventScriptCommand event(CTaskManager::TASK_PRIORITY_PRIMARY,
                                                  new CTaskComplexBeInGroup(iGroupID, false), false);
                        gped->GetPedIntelligence()->AddEvent(event, false);
                        pg.GetGroupMembership()->AddFollower(gped);
                        pg.Process();
                    }
                }
            }
        }
    }
}

bool CPools::SavePedTasks()
{
    CTaskSequences::Save();

    int NumOfPeds = 0;
    UInt32 NoOfSlots = ms_pPedPool->GetSize();
    for (int SlotNo = 0; SlotNo < NoOfSlots; SlotNo++)
    {
        CPed *pPed = ms_pPedPool->GetSlot(SlotNo);
        if (pPed && (!pPed->m_nPedFlags.bInVehicle || pPed->m_nPedType == PEDTYPE_PLAYER1 || IsMissionSave))
        {
            if (pPed->m_nPedType == PEDTYPE_PLAYER1 || IsMissionSave)
                NumOfPeds++;
        }
    }

    if (UseDataFence)
        AddDataFence();
    CGenericGameStorage::SaveDataToWorkBuffer(&NumOfPeds, sizeof(NumOfPeds));

    CPed *pPed;
    for (int SlotNo = 0; SlotNo < NoOfSlots; SlotNo++)
    {
        pPed = ms_pPedPool->GetSlot(SlotNo);
        if (pPed && ((!pPed->m_nPedFlags.bInVehicle && pPed->m_nPedType == PEDTYPE_PLAYER1) ||
                     pPed->m_nPedType == PEDTYPE_PLAYER1 || IsMissionSave))
        {
            int IndexNo = GetPedRef(pPed);
            if (pPed->GetCharCreatedBy() != MISSION_CHAR)
            {
                IndexNo = -1;
                CGenericGameStorage::SaveDataToWorkBuffer(&IndexNo, sizeof(IndexNo));
            }
            else
            {
                CGenericGameStorage::SaveDataToWorkBuffer(&IndexNo, sizeof(IndexNo));
                if (pPed->GetCharCreatedBy() == MISSION_CHAR)
                {
                    UInt8 saveTask = 0;  // unused
                    CPedIntelligence *pedInt = pPed->GetPedIntelligence();
                    if (pedInt)
                        pedInt->Save();
                }
            }
        }
    }
    return true;
}

bool CPools::LoadPedTasks()
{
    CTaskSequences::Load();

    int32 IndexNo;
    CPed *pNewPed;

    int NumOfPedsLoaded = 0;
    int NumOfPedToLoad;
    if (UseDataFence)
        ReadDataFence();
    CGenericGameStorage::LoadDataFromWorkBuffer(&NumOfPedToLoad, sizeof(NumOfPedToLoad));

    while (NumOfPedsLoaded < NumOfPedToLoad)
    {
        CGenericGameStorage::LoadDataFromWorkBuffer(&IndexNo, sizeof(IndexNo));
        if (IndexNo >= 0)
        {
            pNewPed = GetPed(IndexNo);
            if (pNewPed->GetCharCreatedBy() == MISSION_CHAR)
            {
                loadingPed = pNewPed;
                pNewPed->GetPedIntelligence()->Load();
                loadingPed = NULL;
            }
        }
        NumOfPedsLoaded++;
    }
    return true;
}

bool CPools::SavePedPool()
{
    int NumOfPeds = 0;
    CPed *pPed;
    int SlotNo;
    int32 IndexNo;
    int32 ModelIndex;
    int32 PedType;
    UInt32 NoOfSlots = ms_pPedPool->GetSize();

    for (SlotNo = 0; SlotNo < NoOfSlots; SlotNo++)
    {
        pPed = ms_pPedPool->GetSlot(SlotNo);
        if (pPed && (!pPed->m_nPedFlags.bInVehicle || pPed->m_nPedType == PEDTYPE_PLAYER1 || IsMissionSave))
        {
            if (pPed->m_nPedType == PEDTYPE_PLAYER1 || IsMissionSave)
                NumOfPeds++;
        }
    }

    CGenericGameStorage::SaveDataToWorkBuffer(&NumOfPeds, sizeof(NumOfPeds));

    for (SlotNo = 0; SlotNo < NoOfSlots; SlotNo++)
    {
        pPed = ms_pPedPool->GetSlot(SlotNo);
        if (pPed && ((!pPed->m_nPedFlags.bInVehicle && pPed->m_nPedType == PEDTYPE_PLAYER1) ||
                     pPed->m_nPedType == PEDTYPE_PLAYER1 || IsMissionSave))
        {
            IndexNo = GetPedRef(pPed);
            ModelIndex = pPed->GetModelIndex();
            PedType = pPed->GetPedType();
            CGenericGameStorage::SaveDataToWorkBuffer(&IndexNo, sizeof(IndexNo));
            CGenericGameStorage::SaveDataToWorkBuffer(&ModelIndex, sizeof(ModelIndex));
            CGenericGameStorage::SaveDataToWorkBuffer(&PedType, sizeof(PedType));

            // a special character's model: save its name too, to stream it again on load
            if (ModelIndex >= MODEL_SPECIAL01 && ModelIndex <= MODEL_SPECIAL10)
            {
                CBaseModelInfo *pModelInfo = CModelInfo::GetModelInfo(ModelIndex);
                char modelname[9];
                strncpy(modelname, pModelInfo->GetModelName(), 9);
                CGenericGameStorage::SaveDataToWorkBuffer(modelname, 9);
            }

            pPed->Save();
        }
    }
    return true;
}

bool CPools::LoadPedPool()
{
    int32 IndexNo;
    int32 ModelIndex;
    int32 PedType;
    int NumOfPedToLoad;
    int NumOfPedsLoaded;

    CPed *pNewPed;

    CGenericGameStorage::LoadDataFromWorkBuffer(&NumOfPedToLoad, sizeof(NumOfPedToLoad));

    for (NumOfPedsLoaded = 0; NumOfPedsLoaded < NumOfPedToLoad;)
    {
        CGenericGameStorage::LoadDataFromWorkBuffer(&IndexNo, sizeof(IndexNo));
        CGenericGameStorage::LoadDataFromWorkBuffer(&ModelIndex, sizeof(ModelIndex));
        CGenericGameStorage::LoadDataFromWorkBuffer(&PedType, sizeof(PedType));

        if (ModelIndex >= MODEL_SPECIAL01 && ModelIndex <= MODEL_SPECIAL10)
        {
            char modelname[9];
            CGenericGameStorage::LoadDataFromWorkBuffer(modelname, 9);

            CStreaming::RequestSpecialChar(ModelIndex - MODEL_SPECIAL01, modelname,
                                           STRFLAG_MISSION_REQUIRED | STRFLAG_FORCE_LOAD);
            CTheScripts::ScriptResourceManager.AddToResourceManager(ModelIndex, SCRIPT_RESOURCE_MODEL, missionScript);
        }

        if (ModelIndex != 0)
        {
            CStreaming::RequestModel(ModelIndex, STRFLAG_PRIORITY_LOAD);
            CStreaming::LoadAllRequestedModels(true);
        }

        switch (PedType)
        {
        case PEDTYPE_PLAYER1:
            pNewPed = new (IndexNo) CPlayerPed(0, false);
            pNewPed->SetShootingAccuracy(100);
            CWorld::Players[0].pPed = (CPlayerPed *)pNewPed;
            break;
        case PEDTYPE_COP:
            pNewPed = new (IndexNo) CCopPed(COPTYPE_NORMAL);
            break;
        case PEDTYPE_MEDIC:
        case PEDTYPE_FIRE:
            pNewPed = new (IndexNo) CEmergencyPed(PedType, ModelIndex);
            break;
        default:
            pNewPed = new (IndexNo) CCivilianPed((ePedType)PedType, ModelIndex);
            break;
        }

        pNewPed->Load();

        CWorld::Add(pNewPed);

        NumOfPedsLoaded++;
    }
    return true;
}

bool CTheZones::Save()
{
    UInt16 loop;
    CGenericGameStorage::SaveDataToWorkBuffer(&m_CurrLevel, sizeof(m_CurrLevel));
    CGenericGameStorage::SaveDataToWorkBuffer(&TotalNumberOfNavigationZones, sizeof(TotalNumberOfNavigationZones));
    CGenericGameStorage::SaveDataToWorkBuffer(&TotalNumberOfZoneInfos, sizeof(TotalNumberOfZoneInfos));
    CGenericGameStorage::SaveDataToWorkBuffer(&TotalNumberOfMapZones, sizeof(TotalNumberOfMapZones));

    for (loop = 0; loop < TotalNumberOfNavigationZones; loop++)
    {
        CGenericGameStorage::SaveDataToWorkBuffer(&NavigationZoneArray[loop], sizeof(CZone));
    }

    for (loop = 0; loop < TotalNumberOfZoneInfos; loop++)
    {
        CGenericGameStorage::SaveDataToWorkBuffer(&ZoneInfoArray[loop], sizeof(CZoneInfo));
    }

    for (loop = 0; loop < TotalNumberOfMapZones; loop++)
    {
        CGenericGameStorage::SaveDataToWorkBuffer(&MapZoneArray[loop], sizeof(CZone));
    }

    CGenericGameStorage::SaveDataToWorkBuffer(&ZonesVisited[0][0], sizeof(ZonesVisited));
    CGenericGameStorage::SaveDataToWorkBuffer(&ZonesRevealed, sizeof(ZonesRevealed));
    return true;
}

bool CTheZones::Load()
{
    UInt16 loop;
    Init();
    CGenericGameStorage::LoadDataFromWorkBuffer(&m_CurrLevel, sizeof(m_CurrLevel));
    CGenericGameStorage::LoadDataFromWorkBuffer(&TotalNumberOfNavigationZones, sizeof(TotalNumberOfNavigationZones));
    CGenericGameStorage::LoadDataFromWorkBuffer(&TotalNumberOfZoneInfos, sizeof(TotalNumberOfZoneInfos));
    CGenericGameStorage::LoadDataFromWorkBuffer(&TotalNumberOfMapZones, sizeof(TotalNumberOfMapZones));

    for (loop = 0; loop < TotalNumberOfNavigationZones; loop++)
    {
        CGenericGameStorage::LoadDataFromWorkBuffer(&NavigationZoneArray[loop], sizeof(CZone));
    }

    for (loop = 0; loop < TotalNumberOfZoneInfos; loop++)
    {
        CGenericGameStorage::LoadDataFromWorkBuffer(&ZoneInfoArray[loop], sizeof(CZoneInfo));
    }

    for (loop = 0; loop < TotalNumberOfMapZones; loop++)
    {
        CGenericGameStorage::LoadDataFromWorkBuffer(&MapZoneArray[loop], sizeof(CZone));
    }

    CGenericGameStorage::LoadDataFromWorkBuffer(&ZonesVisited[0][0], sizeof(ZonesVisited));
    CGenericGameStorage::LoadDataFromWorkBuffer(&ZonesRevealed, sizeof(ZonesRevealed));
    return true;
}

void CSaveGarage::CopyGarageIntoSaveGarage(CGarage *pGarage)
{
    Type = pGarage->Type;
    State = pGarage->State;

    Flags = pGarage->Flags;
    BaseX = pGarage->BaseX;
    BaseY = pGarage->BaseY;
    BaseZ = pGarage->BaseZ;
    Delta1X = pGarage->Delta1X;
    Delta1Y = pGarage->Delta1Y;
    Delta2X = pGarage->Delta2X;
    Delta2Y = pGarage->Delta2Y;
    CeilingZ = pGarage->CeilingZ;
    Delta1Length = pGarage->Delta1Length;
    Delta2Length = pGarage->Delta2Length;
    MinX = pGarage->MinX;
    MaxX = pGarage->MaxX;
    MinY = pGarage->MinY;
    MaxY = pGarage->MaxY;
    Openness = pGarage->Openness;
    TimeOfNextEvent = pGarage->TimeOfNextEvent;
    strcpy(Name, pGarage->Name);
    OriginalType = pGarage->OriginalType;
}

void CSaveGarage::CopyGarageOutOfSaveGarage(CGarage *pGarage)
{
    pGarage->Type = Type;
    pGarage->State = State;

    pGarage->Flags = Flags;
    pGarage->BaseX = BaseX;
    pGarage->BaseY = BaseY;
    pGarage->BaseZ = BaseZ;
    pGarage->Delta1X = Delta1X;
    pGarage->Delta1Y = Delta1Y;
    pGarage->Delta2X = Delta2X;
    pGarage->Delta2Y = Delta2Y;
    pGarage->CeilingZ = CeilingZ;
    pGarage->Delta1Length = Delta1Length;
    pGarage->Delta2Length = Delta2Length;
    pGarage->MinX = MinX;
    pGarage->MaxX = MaxX;
    pGarage->MinY = MinY;
    pGarage->MaxY = MaxY;
    pGarage->Openness = Openness;
    pGarage->TimeOfNextEvent = TimeOfNextEvent;
    pGarage->pCarToCollect = NULL;
    strcpy(pGarage->Name, Name);
    pGarage->OriginalType = OriginalType;
}

bool CGarages::Save()
{
    Int32 C, G, Garage;
    CSaveGarage SaveGarage;

    CloseHideOutGaragesBeforeSave();

    CGenericGameStorage::SaveDataToWorkBuffer(&NumGarages, sizeof(NumGarages));
    CGenericGameStorage::SaveDataToWorkBuffer(&BombsAreFree, sizeof(BombsAreFree));
    CGenericGameStorage::SaveDataToWorkBuffer(&RespraysAreFree, sizeof(RespraysAreFree));
    CGenericGameStorage::SaveDataToWorkBuffer(&NoResprays, sizeof(NoResprays));
    CGenericGameStorage::SaveDataToWorkBuffer(&CarsCollected, sizeof(CarsCollected));
    CGenericGameStorage::SaveDataToWorkBuffer(&BankVansCollected, sizeof(BankVansCollected));
    CGenericGameStorage::SaveDataToWorkBuffer(&PoliceCarsCollected, sizeof(PoliceCarsCollected));
    for (C = 0; C < 4; C++)
        CGenericGameStorage::SaveDataToWorkBuffer(&CarTypesCollected[C], sizeof(CarTypesCollected[C]));
    CGenericGameStorage::SaveDataToWorkBuffer(&LastTimeHelpMessage, sizeof(LastTimeHelpMessage));

    for (C = 0; C < 4; C++)
    {
        for (G = 0; G < 20; G++)
        {
            CGenericGameStorage::SaveDataToWorkBuffer(&aCarsInSafeHouse[G][C], sizeof(CStoredCar));
        }
    }

    for (Garage = 0; Garage < NumGarages; Garage++)
    {
        SaveGarage.CopyGarageIntoSaveGarage(&aGarages[Garage]);
        CGenericGameStorage::SaveDataToWorkBuffer(&SaveGarage, sizeof(SaveGarage));
    }

    return true;
}

bool CGarages::Load()
{
    Int32 C, G, Garage;
    CSaveGarage SaveGarage;

    CloseHideOutGaragesBeforeSave();

    CGenericGameStorage::LoadDataFromWorkBuffer(&NumGarages, sizeof(NumGarages));
    CGenericGameStorage::LoadDataFromWorkBuffer(&BombsAreFree, sizeof(BombsAreFree));
    CGenericGameStorage::LoadDataFromWorkBuffer(&RespraysAreFree, sizeof(RespraysAreFree));
    CGenericGameStorage::LoadDataFromWorkBuffer(&NoResprays, sizeof(NoResprays));
    CGenericGameStorage::LoadDataFromWorkBuffer(&CarsCollected, sizeof(CarsCollected));
    CGenericGameStorage::LoadDataFromWorkBuffer(&BankVansCollected, sizeof(BankVansCollected));
    CGenericGameStorage::LoadDataFromWorkBuffer(&PoliceCarsCollected, sizeof(PoliceCarsCollected));
    for (C = 0; C < 4; C++)
        CGenericGameStorage::LoadDataFromWorkBuffer(&CarTypesCollected[C], sizeof(CarTypesCollected[C]));
    CGenericGameStorage::LoadDataFromWorkBuffer(&LastTimeHelpMessage, sizeof(LastTimeHelpMessage));

    for (C = 0; C < 4; C++)
    {
        for (G = 0; G < 20; G++)
        {
            CGenericGameStorage::LoadDataFromWorkBuffer(&aCarsInSafeHouse[G][C], sizeof(CStoredCar));
        }
    }

    for (Garage = 0; Garage < NumGarages; Garage++)
    {
        CGenericGameStorage::LoadDataFromWorkBuffer(&SaveGarage, sizeof(SaveGarage));
        SaveGarage.CopyGarageOutOfSaveGarage(&aGarages[Garage]);
    }

    MessageStartTime = MessageEndTime = 0;
    bCamShouldBeOutside = false;

    return true;
}

// defined in GameState.cpp
extern "C" eSaveTypes SaveGameStateType;
extern "C" int missionReplaySetting;
extern "C" int IsOddJob;
// defined in GenericGameStorage.cpp
extern "C" char anytimeMissionScript[8];

// The save of an entity pointer (its type, then its pool slot) and its load. The line table puts each on one source
// line, so they're macros. The type tests come in the order ped, vehicle, object (the literal pools need it). The load
// isn't wrapped in braces: its locals live to the end of the enclosing scope, which LoadAfter's stack layout needs
// (the last fence's slot is shared with `slot`, not `entType`)
#define SAVE_ENTITY_POINTER(pEntity) \
    if (pEntity) \
    { \
        int entType = (pEntity)->GetType(); \
        if (UseDataFence) \
            AddDataFence(); \
        CGenericGameStorage::SaveDataToWorkBuffer(&entType, sizeof(entType)); \
        if ((pEntity)->GetIsTypePed()) \
        { \
            int slot = GettPoolPedRef((CPed *)(pEntity)); \
            if (UseDataFence) \
                AddDataFence(); \
            CGenericGameStorage::SaveDataToWorkBuffer(&slot, sizeof(slot)); \
        } \
        else if ((pEntity)->GetIsTypeVehicle()) \
        { \
            int slot = GettPoolVehicleRef((CVehicle *)(pEntity)); \
            if (UseDataFence) \
                AddDataFence(); \
            CGenericGameStorage::SaveDataToWorkBuffer(&slot, sizeof(slot)); \
        } \
        else if ((pEntity)->GetIsTypeObject()) \
        { \
            int slot = GettPoolObjRef((CObject *)(pEntity)); \
            if (UseDataFence) \
                AddDataFence(); \
            CGenericGameStorage::SaveDataToWorkBuffer(&slot, sizeof(slot)); \
        } \
    } \
    else \
    { \
        int entType = ENTITY_TYPE_NOTHING; \
        if (UseDataFence) \
            AddDataFence(); \
        CGenericGameStorage::SaveDataToWorkBuffer(&entType, sizeof(entType)); \
    }

#define LOAD_ENTITY_POINTER(pEntity) \
    int entType; \
    CEntity *tmpEnt = NULL; \
    if (UseDataFence) \
        ReadDataFence(); \
    CGenericGameStorage::LoadDataFromWorkBuffer(&entType, sizeof(entType)); \
    if (entType == ENTITY_TYPE_PED) \
    { \
        int slot; \
        if (UseDataFence) \
            ReadDataFence(); \
        CGenericGameStorage::LoadDataFromWorkBuffer(&slot, sizeof(slot)); \
        tmpEnt = GetPoolPed(slot); \
    } \
    else if (entType == ENTITY_TYPE_VEHICLE) \
    { \
        int slot; \
        if (UseDataFence) \
            ReadDataFence(); \
        CGenericGameStorage::LoadDataFromWorkBuffer(&slot, sizeof(slot)); \
        tmpEnt = GetPoolVehicle(slot); \
    } \
    else if (entType == ENTITY_TYPE_OBJECT) \
    { \
        int slot; \
        if (UseDataFence) \
            ReadDataFence(); \
        CGenericGameStorage::LoadDataFromWorkBuffer(&slot, sizeof(slot)); \
        tmpEnt = GetPoolObj(slot); \
    } \
    pEntity = tmpEnt;

void CScriptResourceManager::Save()
{
    UInt16 loop = 0, number_of_used_slots = 0;
    UInt16 ScriptIndex;

    for (loop = 0; loop < MAX_SCRIPT_RESOURCES; loop++)
    {
        if (ScriptResources[loop].ResourceType != SCRIPT_RESOURCE_NONE)
        {
            if ((!ScriptResources[loop].pUsedBy->bIsThisAStreamedScript &&
                 ScriptResources[loop].pUsedBy->ScriptBrainType == -1) ||
                SaveStreamedScripts)
                number_of_used_slots++;
        }
    }

    CGenericGameStorage::SaveDataToWorkBuffer(&number_of_used_slots, sizeof(number_of_used_slots));

    if (number_of_used_slots)
    {
        for (loop = 0; loop < MAX_SCRIPT_RESOURCES; loop++)
        {
            if (ScriptResources[loop].ResourceType != SCRIPT_RESOURCE_NONE)
            {
                if ((!ScriptResources[loop].pUsedBy->bIsThisAStreamedScript &&
                     ScriptResources[loop].pUsedBy->ScriptBrainType == -1) ||
                    SaveStreamedScripts)
                {
                    CGenericGameStorage::SaveDataToWorkBuffer(&loop, sizeof(loop));
                    ScriptIndex = CTheScripts::GetScriptIndexFromPointer(ScriptResources[loop].pUsedBy);
                    CGenericGameStorage::SaveDataToWorkBuffer(&ScriptIndex, sizeof(ScriptIndex));
                    CGenericGameStorage::SaveDataToWorkBuffer(&ScriptResources[loop].ResourceIndex, 4);
                    CGenericGameStorage::SaveDataToWorkBuffer(&ScriptResources[loop].ResourceType, 2);

                    if (ScriptResources[loop].ResourceType == SCRIPT_RESOURCE_MODEL)
                    {
                        // a special character's model: save its name too, to stream it again on load
                        if (ScriptResources[loop].ResourceIndex >= MODEL_SPECIAL01 &&
                            ScriptResources[loop].ResourceIndex <= MODEL_SPECIAL10)
                        {
                            CBaseModelInfo *pModelInfo = CModelInfo::GetModelInfo(ScriptResources[loop].ResourceIndex);
                            const char *name = pModelInfo->GetModelName();
                            int len = strlen(name) + 1;
                            CGenericGameStorage::SaveDataToWorkBuffer(&len, sizeof(len));
                            CGenericGameStorage::SaveDataToWorkBuffer((char *)name, len);
                        }
                    }
                }
            }
        }
    }
}

void CScriptResourceManager::Load()
{
    UInt16 number_of_used_slots, current_entry, array_entry;
    UInt16 ScriptIndex;

    CGenericGameStorage::LoadDataFromWorkBuffer(&number_of_used_slots, sizeof(number_of_used_slots));

    for (current_entry = 0; current_entry < number_of_used_slots; current_entry++)
    {
        CGenericGameStorage::LoadDataFromWorkBuffer(&array_entry, sizeof(array_entry));
        CGenericGameStorage::LoadDataFromWorkBuffer(&ScriptIndex, sizeof(ScriptIndex));
        ScriptResources[array_entry].pUsedBy = &CTheScripts::ScriptsArray[ScriptIndex];
        CGenericGameStorage::LoadDataFromWorkBuffer(&ScriptResources[array_entry].ResourceIndex, 4);
        CGenericGameStorage::LoadDataFromWorkBuffer(&ScriptResources[array_entry].ResourceType, 2);

        switch (ScriptResources[array_entry].ResourceType)
        {
        case SCRIPT_RESOURCE_ANIMATION:
            CStreaming::RequestAnimations(ScriptResources[array_entry].ResourceIndex, STRFLAG_MISSION_REQUIRED);
            break;
        case SCRIPT_RESOURCE_MODEL:
            if (ScriptResources[array_entry].ResourceIndex >= MODEL_SPECIAL01 &&
                ScriptResources[array_entry].ResourceIndex <= MODEL_SPECIAL10)
            {
                char ModelFilename[64] = {0};
                int len;
                CGenericGameStorage::LoadDataFromWorkBuffer(&len, sizeof(len));
                CGenericGameStorage::LoadDataFromWorkBuffer(ModelFilename, len);
                CStreaming::RequestSpecialChar(ScriptResources[array_entry].ResourceIndex - MODEL_SPECIAL01,
                                               ModelFilename, STRFLAG_MISSION_REQUIRED | STRFLAG_FORCE_LOAD);
            }
            else
                CStreaming::RequestModel(ScriptResources[array_entry].ResourceIndex,
                                         STRFLAG_MISSION_REQUIRED | STRFLAG_FORCE_LOAD);
            break;
        }
    }

    CStreaming::LoadAllRequestedModels(false);
}

void CTheScripts::SaveAfter()
{
    for (int loop = 0; loop < MAX_ENTITIES_WAITING_FOR_BRAIN; loop++)
    {
        SAVE_ENTITY_POINTER(EntitiesWaitingForScriptBrain[loop].pEntity);
        if (UseDataFence)
            AddDataFence();
        CGenericGameStorage::SaveDataToWorkBuffer(&EntitiesWaitingForScriptBrain[loop].ScriptBrainIndex, 2);
    }
}

// arm64 only (the armv7 build has neither): a script is saved as a CRunningScriptSerialize, its name and everything
// from StackDepth on (lines 2478-2486; CopyFromSerializedScript's body is indented with spaces, its columns say)
#if defined(__aarch64__) || defined(__x86_64__)
void CopyFromSerializedScript(CRunningScript *pNewScript, CRunningScriptSerialize &pNewScriptSerialize)
{
    memcpy(pNewScript->ScriptName, pNewScriptSerialize.ScriptName, 8);
    memcpy(&pNewScript->StackDepth, &pNewScriptSerialize.StackDepth,
           sizeof(CRunningScriptSerialize) - offsetof(CRunningScriptSerialize, StackDepth));
}

void CopyToSerializedScript(CRunningScript *pNewScript, CRunningScriptSerialize &pNewScriptSerialize)
{
    memcpy(pNewScriptSerialize.ScriptName, pNewScript->ScriptName, 8);
    memcpy(&pNewScriptSerialize.StackDepth, &pNewScript->StackDepth,
           sizeof(CRunningScriptSerialize) - offsetof(CRunningScriptSerialize, StackDepth));
}
#endif

void CTheScripts::Save()
{
    Int32 NumberOfBytesForGlobalVariables, NumberOfActiveScripts;
    UInt32 loop, EntType, BuildingIndex, EntityIndex;
    UInt8 *pTempProgramCounter;
    Int8 TempInt8;
    Int16 TempInt16;
    CRunningScript *pCurrActiveScript;
    UInt32 StackPointer;
    UInt16 ScriptIndex;
    UInt16 number_of_scripts_written = 0;
    Int32 ScriptSpaceIndex, BytesToSave;

    pTempProgramCounter = &ScriptSpace[3];
    NumberOfBytesForGlobalVariables = ReadInt32FromScript(pTempProgramCounter);
    CGenericGameStorage::SaveDataToWorkBuffer(&NumberOfBytesForGlobalVariables,
                                              sizeof(NumberOfBytesForGlobalVariables));

    ScriptSpaceIndex = 0;
    BytesToSave = NumberOfBytesForGlobalVariables;
    while (BytesToSave > SCRIPT_SAVE_CHUNK_SIZE)
    {
        CGenericGameStorage::SaveDataToWorkBuffer(&ScriptSpace[ScriptSpaceIndex], SCRIPT_SAVE_CHUNK_SIZE);
        ScriptSpaceIndex += SCRIPT_SAVE_CHUNK_SIZE;
        BytesToSave -= SCRIPT_SAVE_CHUNK_SIZE;
    }
    CGenericGameStorage::SaveDataToWorkBuffer(&ScriptSpace[ScriptSpaceIndex], BytesToSave);

    for (loop = 0; loop < MAX_SCRIPT_BRAINS; loop++)
        CGenericGameStorage::SaveDataToWorkBuffer(&ScriptsForBrains.ScriptBrainArray[loop],
                                                  sizeof(script_brain_struct));

    CGenericGameStorage::SaveDataToWorkBuffer(&OnAMissionFlag, sizeof(OnAMissionFlag));
    CGenericGameStorage::SaveDataToWorkBuffer(&LastMissionPassedTime, sizeof(LastMissionPassedTime));

    // the swapped buildings and the invisible entities as a code (0 none, 2 a building, 3 an object, 4 a dummy: the
    // script's own, not ENTITY_TYPE_*) and their pool index + 1 (0 for none)
    for (loop = 0; loop < MAX_BUILDING_SWAPS; loop++)
    {
        if (BuildingSwapArray[loop].pBuilding)
        {
            EntType = 2;
            BuildingIndex = CPools::GetBuildingPool().GetJustIndex_NoFreeAssert(BuildingSwapArray[loop].pBuilding) + 1;
        }
        else
        {
            EntType = 0;
            BuildingIndex = 0;
        }
        CGenericGameStorage::SaveDataToWorkBuffer(&EntType, sizeof(EntType));
        CGenericGameStorage::SaveDataToWorkBuffer(&BuildingIndex, sizeof(BuildingIndex));
        CGenericGameStorage::SaveDataToWorkBuffer(&BuildingSwapArray[loop].NewModelIndex, sizeof(Int32));
        CGenericGameStorage::SaveDataToWorkBuffer(&BuildingSwapArray[loop].OldModelIndex, sizeof(Int32));
    }

    for (loop = 0; loop < MAX_INVISIBILITY_SETTINGS; loop++)
    {
        if (InvisibilitySettingArray[loop].pEntity)
        {
            if (InvisibilitySettingArray[loop].pEntity->GetIsTypeBuilding())
            {
                EntType = 2;
                EntityIndex = CPools::GetBuildingPool().GetJustIndex_NoFreeAssert(
                                  (CBuilding *)InvisibilitySettingArray[loop].pEntity) +
                              1;
            }
            else if (InvisibilitySettingArray[loop].pEntity->GetIsTypeObject())
            {
                EntType = 3;
                EntityIndex = CPools::GetObjectPool().GetJustIndex_NoFreeAssert(
                                  (CObject *)InvisibilitySettingArray[loop].pEntity) +
                              1;
            }
            else if (InvisibilitySettingArray[loop].pEntity->GetIsTypeDummy())
            {
                EntType = 4;
                EntityIndex =
                    CPools::GetDummyPool().GetJustIndex_NoFreeAssert((CDummy *)InvisibilitySettingArray[loop].pEntity) +
                    1;
            }
        }
        else
        {
            EntType = 0;
            EntityIndex = 0;
        }
        CGenericGameStorage::SaveDataToWorkBuffer(&EntType, sizeof(EntType));
        CGenericGameStorage::SaveDataToWorkBuffer(&EntityIndex, sizeof(EntityIndex));
    }

    for (loop = 0; loop < MAX_VEHICLE_MODELS_BLOCKED; loop++)
        CGenericGameStorage::SaveDataToWorkBuffer(&VehicleModelsBlockedByScript[loop], sizeof(Int32));

    for (loop = 0; loop < MAX_CONNECT_LODS_OBJECTS; loop++)
        CGenericGameStorage::SaveDataToWorkBuffer(&ScriptConnectLodsObjects[loop], sizeof(connect_lods_objects));

    for (loop = 0; loop < MAX_ATTACHED_ANIM_GROUPS; loop++)
        CGenericGameStorage::SaveDataToWorkBuffer(&ScriptAttachedAnimGroups[loop], sizeof(anim_group_attached_to_char));

    CGenericGameStorage::SaveDataToWorkBuffer(&bUsingAMultiScriptFile, sizeof(bUsingAMultiScriptFile));
    CGenericGameStorage::SaveDataToWorkBuffer(&bPlayerHasMetDebbieHarry, sizeof(bPlayerHasMetDebbieHarry));
    CGenericGameStorage::SaveDataToWorkBuffer(&MainScriptSize, sizeof(MainScriptSize));
    CGenericGameStorage::SaveDataToWorkBuffer(&LargestMissionScriptSize, sizeof(LargestMissionScriptSize));
    CGenericGameStorage::SaveDataToWorkBuffer(&NumberOfMissionScripts, sizeof(NumberOfMissionScripts));
    CGenericGameStorage::SaveDataToWorkBuffer(&NumberOfExclusiveMissionScripts,
                                              sizeof(NumberOfExclusiveMissionScripts));
    CGenericGameStorage::SaveDataToWorkBuffer(&LargestNumberOfMissionScriptLocalVariables,
                                              sizeof(LargestNumberOfMissionScriptLocalVariables));

    NumberOfActiveScripts = 0;
    pCurrActiveScript = pActiveScripts;
    while (pCurrActiveScript)
    {
        if ((!pCurrActiveScript->bIsThisAStreamedScript && pCurrActiveScript->ScriptBrainType == -1) ||
            SaveStreamedScripts)
            NumberOfActiveScripts++;
        pCurrActiveScript = pCurrActiveScript->pNext;
    }
    CGenericGameStorage::SaveDataToWorkBuffer(&NumberOfActiveScripts, sizeof(NumberOfActiveScripts));

    // the scripts are saved from the last one back, so that loading them in order rebuilds the list
    pCurrActiveScript = pActiveScripts;
    while (pCurrActiveScript->pNext)
        pCurrActiveScript = pCurrActiveScript->pNext;

    if (UseDataFence)
        AddDataFence();
    CGenericGameStorage::SaveDataToWorkBuffer(&SaveGameStateType, sizeof(SaveGameStateType));
    IsMissionSave = false;
    IsMissionLoad = false;
    bool SaveMissionArea = false;

    while (pCurrActiveScript)
    {
        if ((!pCurrActiveScript->bIsThisAStreamedScript && pCurrActiveScript->ScriptBrainType == -1) ||
            SaveStreamedScripts)
        {
            ScriptIndex = GetScriptIndexFromPointer(pCurrActiveScript);
            if (pCurrActiveScript->IsThisAMissionScript)
            {
                ScriptIndex |= 0x8000;  // the top bit marks the mission script
                if (SaveGameStateType == eCheckpointSave)
                    IsMissionSave = true;
                strncpy(CurrentScriptName, pCurrActiveScript->ScriptName, 8);
            }
            CGenericGameStorage::SaveDataToWorkBuffer(&ScriptIndex, sizeof(ScriptIndex));

            // initialised, then an if with no else: the line table has the save on 2697 and baseStackSpace on 2699.
            // Its two stores keep it off mem2reg's quick path, which sets the invisibility loop's phi order on arm64
            int StreamedScriptIndex = -1;
            if (pCurrActiveScript->bIsThisAStreamedScript)
                StreamedScriptIndex =
                    StreamedScripts.GetStreamedScriptWithThisStartAddress(pCurrActiveScript->BaseAddressOfThisScript);
            CGenericGameStorage::SaveDataToWorkBuffer(&StreamedScriptIndex, sizeof(StreamedScriptIndex));

            UInt8 *baseStackSpace = ScriptSpace;
            // the mission's code and data after the main script's 270000 bytes of ScriptSpace, 69000 in two halves
            if (pCurrActiveScript->IsThisAMissionScript)
            {
                CGenericGameStorage::SaveDataToWorkBuffer(&ScriptSpace[SIZE_MAIN_SCRIPT], MISSION_SCRIPT_SAVE_HALF);
                CGenericGameStorage::SaveDataToWorkBuffer(&ScriptSpace[SIZE_MAIN_SCRIPT + MISSION_SCRIPT_SAVE_HALF],
                                                          MISSION_SCRIPT_SAVE_HALF);
                CGenericGameStorage::SaveDataToWorkBuffer(LocalVariablesForCurrentMission,
                                                          sizeof(LocalVariablesForCurrentMission));
                SaveMissionArea = true;
            }
            // per architecture: arm64 saves a CRunningScriptSerialize (lines 2717-2719), armv7 the script (2721)
#if defined(__aarch64__) || defined(__x86_64__)
            CRunningScriptSerialize pNewScriptSerialize;
            CopyToSerializedScript(pCurrActiveScript, pNewScriptSerialize);
            CGenericGameStorage::SaveDataToWorkBuffer(&pNewScriptSerialize, sizeof(CRunningScriptSerialize));
#else
            CGenericGameStorage::SaveDataToWorkBuffer(pCurrActiveScript, sizeof(CRunningScript));
#endif

            StackPointer = pCurrActiveScript->PCPointer - baseStackSpace;
            CGenericGameStorage::SaveDataToWorkBuffer(&StackPointer, sizeof(StackPointer));
            for (loop = 0; loop < 8; loop++)
            {
                StackPointer = pCurrActiveScript->PCStack[loop] ? pCurrActiveScript->PCStack[loop] - baseStackSpace : 0;
                CGenericGameStorage::SaveDataToWorkBuffer(&StackPointer, sizeof(StackPointer));
            }
        }
        pCurrActiveScript = pCurrActiveScript->pPrevious;
    }

    ScriptResourceManager.Save();

    CGenericGameStorage::SaveDataToWorkBuffer(&IsOddJob, sizeof(IsOddJob));
    if (IsOddJob == 1)
    {
        IsMissionSave = true;
        IsMissionLoad = true;
    }

    if (SaveMissionArea)
    {
        char missionText[8];
        TheText.GetNameOfLoadedMissionText(missionText);
        CGenericGameStorage::SaveDataToWorkBuffer(missionText, sizeof(missionText));
        CGenericGameStorage::SaveDataToWorkBuffer(&missionReplaySetting, sizeof(missionReplaySetting));
    }
}

void CTheScripts::LoadAfter()
{
    for (int loop = 0; loop < MAX_ENTITIES_WAITING_FOR_BRAIN; loop++)
    {
        LOAD_ENTITY_POINTER(EntitiesWaitingForScriptBrain[loop].pEntity);
        if (UseDataFence)
            ReadDataFence();
        // the DWARF has the float instance here
        CGenericGameStorage::LoadDataFromWorkBuffer((float *)&EntitiesWaitingForScriptBrain[loop].ScriptBrainIndex, 2);
    }
}

void CTheScripts::Load()
{
    Int32 NumberOfBytesForGlobalVariables, NumberOfActiveScripts;
    UInt32 loop, EntType, BuildingIndex, EntityIndex, loop2;
    Int16 TempInt16;
    Int32 TempInt32;
    CRunningScript *pNewScript;
    CRunningScript *pTempNext, *pTempPrevious;
    uint8 TempBuffer[8];  // unused: the DWARF lists it (line 2784)
    UInt32 StackPointer;
    UInt16 ScriptIndex;
    Int32 ScriptSpaceIndex, BytesToLoad;

    Init();

    CGenericGameStorage::LoadDataFromWorkBuffer(&NumberOfBytesForGlobalVariables,
                                                sizeof(NumberOfBytesForGlobalVariables));

    ScriptSpaceIndex = 0;
    BytesToLoad = NumberOfBytesForGlobalVariables;
    while (BytesToLoad > SCRIPT_SAVE_CHUNK_SIZE)
    {
        CGenericGameStorage::LoadDataFromWorkBuffer(&ScriptSpace[ScriptSpaceIndex], SCRIPT_SAVE_CHUNK_SIZE);
        ScriptSpaceIndex += SCRIPT_SAVE_CHUNK_SIZE;
        BytesToLoad -= SCRIPT_SAVE_CHUNK_SIZE;
    }
    CGenericGameStorage::LoadDataFromWorkBuffer(&ScriptSpace[ScriptSpaceIndex], BytesToLoad);

    // clear bits 1 and 20 of the script global at byte 1556 (variable 389), and zero the one at 14368 (3592)
    Int32 *pGlobalVar = (Int32 *)&ScriptSpace[1556];
    Int32 nBit = 1;  // at function scope (the DWARF)
    if (*pGlobalVar & (1 << nBit))
        *pGlobalVar &= ~(1 << nBit);
    nBit = 20;
    if (*pGlobalVar & (1 << nBit))
        *pGlobalVar &= ~(1 << nBit);

    *(Int32 *)&ScriptSpace[14368] = 0;

    for (loop = 0; loop < MAX_SCRIPT_BRAINS; loop++)
        CGenericGameStorage::LoadDataFromWorkBuffer(&ScriptsForBrains.ScriptBrainArray[loop],
                                                    sizeof(script_brain_struct));

    CGenericGameStorage::LoadDataFromWorkBuffer(&OnAMissionFlag, sizeof(OnAMissionFlag));
    CGenericGameStorage::LoadDataFromWorkBuffer(&LastMissionPassedTime, sizeof(LastMissionPassedTime));

    for (loop = 0; loop < MAX_BUILDING_SWAPS; loop++)
    {
        CGenericGameStorage::LoadDataFromWorkBuffer(&EntType, sizeof(EntType));
        CGenericGameStorage::LoadDataFromWorkBuffer(&BuildingIndex, sizeof(BuildingIndex));
        CGenericGameStorage::LoadDataFromWorkBuffer(&BuildingSwapArray[loop].NewModelIndex, sizeof(Int32));
        CGenericGameStorage::LoadDataFromWorkBuffer(&BuildingSwapArray[loop].OldModelIndex, sizeof(Int32));

        // the codes CTheScripts::Save writes (2 a building; 1 isn't written)
        switch (EntType)
        {
        case 0:
            BuildingSwapArray[loop].pBuilding = NULL;
            break;
        case 1:
            BuildingIndex--;
            break;
        case 2:
            BuildingIndex--;
            BuildingSwapArray[loop].pBuilding = CPools::GetBuildingPool().GetSlot(BuildingIndex);
            break;
        }

        if (BuildingSwapArray[loop].pBuilding)
        {
            CBuilding *pBuilding = BuildingSwapArray[loop].pBuilding;
            CWorld::Remove(pBuilding);
            pBuilding->ReplaceWithNewModel(BuildingSwapArray[loop].NewModelIndex);
            CWorld::Add(pBuilding);
        }
    }

    // the invisible entities are read and dropped
    for (loop = 0; loop < MAX_INVISIBILITY_SETTINGS; loop++)
    {
        CGenericGameStorage::LoadDataFromWorkBuffer(&EntType, sizeof(EntType));
        CGenericGameStorage::LoadDataFromWorkBuffer(&EntityIndex, sizeof(EntityIndex));
    }

    for (loop = 0; loop < MAX_VEHICLE_MODELS_BLOCKED; loop++)
        CGenericGameStorage::LoadDataFromWorkBuffer(&VehicleModelsBlockedByScript[loop], sizeof(Int32));

    for (loop = 0; loop < MAX_CONNECT_LODS_OBJECTS; loop++)
        CGenericGameStorage::LoadDataFromWorkBuffer(&ScriptConnectLodsObjects[loop], sizeof(connect_lods_objects));

    for (loop = 0; loop < MAX_ATTACHED_ANIM_GROUPS; loop++)
    {
        CGenericGameStorage::LoadDataFromWorkBuffer(&ScriptAttachedAnimGroups[loop],
                                                    sizeof(anim_group_attached_to_char));
        if (ScriptAttachedAnimGroups[loop].CharModelIndex != -1)
            ScriptAttachAnimGroupToCharModel(ScriptAttachedAnimGroups[loop].CharModelIndex,
                                             ScriptAttachedAnimGroups[loop].AnimGroupName);
    }

    CGenericGameStorage::LoadDataFromWorkBuffer(&bUsingAMultiScriptFile, sizeof(bUsingAMultiScriptFile));
    CGenericGameStorage::LoadDataFromWorkBuffer(&bPlayerHasMetDebbieHarry, sizeof(bPlayerHasMetDebbieHarry));
    // the script sizes stay those of the loaded script file
    CGenericGameStorage::LoadDataFromWorkBuffer(&TempInt32, sizeof(TempInt32));
    CGenericGameStorage::LoadDataFromWorkBuffer(&TempInt32, sizeof(TempInt32));
    CGenericGameStorage::LoadDataFromWorkBuffer(&TempInt16, sizeof(TempInt16));
    CGenericGameStorage::LoadDataFromWorkBuffer(&TempInt16, sizeof(TempInt16));
    CGenericGameStorage::LoadDataFromWorkBuffer(&TempInt32, sizeof(TempInt32));

    NumberOfActiveScripts = 0;
    CRunningScript *pCurrActiveScript = pActiveScripts;
    while (pCurrActiveScript)
    {
        pCurrActiveScript = pCurrActiveScript->pNext;
        NumberOfActiveScripts++;
    }
    CGenericGameStorage::LoadDataFromWorkBuffer(&NumberOfActiveScripts, sizeof(NumberOfActiveScripts));

    if (UseDataFence)
        ReadDataFence();
    // the DWARF has the float instance here
    CGenericGameStorage::LoadDataFromWorkBuffer((float *)&SaveGameStateType, sizeof(SaveGameStateType));

    IsMissionSave = false;
    IsMissionLoad = false;
    bool LoadMissionArea = false;

    for (loop = 0; loop < NumberOfActiveScripts; loop++)
    {
        CGenericGameStorage::LoadDataFromWorkBuffer(&ScriptIndex, sizeof(ScriptIndex));
        int StreamedScriptIndex = -1;
        CGenericGameStorage::LoadDataFromWorkBuffer(&StreamedScriptIndex, sizeof(StreamedScriptIndex));
        UInt8 *baseStackSpace = ScriptSpace;

        if (ScriptIndex & 0x8000)  // the mission script
        {
            ScriptIndex &= 0x7FFF;
            switch (SaveGameStateType)
            {
            case eCheckpointSave:
                IsMissionSave = true;
                LoadMissionArea = true;
                bAlreadyRunningAMissionScript = true;
                break;
            case eStartmissionSave:
                skipMissionStartCount = 10;
                bAlreadyRunningAMissionScript = true;
                break;
            }
            CGenericGameStorage::LoadDataFromWorkBuffer(&ScriptSpace[SIZE_MAIN_SCRIPT], MISSION_SCRIPT_SAVE_HALF);
            CGenericGameStorage::LoadDataFromWorkBuffer(&ScriptSpace[SIZE_MAIN_SCRIPT + MISSION_SCRIPT_SAVE_HALF],
                                                        MISSION_SCRIPT_SAVE_HALF);
            CGenericGameStorage::LoadDataFromWorkBuffer(LocalVariablesForCurrentMission,
                                                        sizeof(LocalVariablesForCurrentMission));
            pNewScript = StartNewScript(&ScriptSpace[SIZE_MAIN_SCRIPT], ScriptIndex);
        }
        else if (StreamedScriptIndex >= 0)
            pNewScript = StreamedScripts.StartNewStreamedScript(StreamedScriptIndex);
        else
            pNewScript = StartNewScript(NULL, ScriptIndex);

        pTempNext = pNewScript->pNext;
        pTempPrevious = pNewScript->pPrevious;
        // per architecture: arm64 loads a CRunningScriptSerialize (lines 3070-3072), armv7 the script (3077)
#if defined(__aarch64__) || defined(__x86_64__)
        CRunningScriptSerialize pNewScriptSerialize;
        CGenericGameStorage::LoadDataFromWorkBuffer(&pNewScriptSerialize, sizeof(CRunningScriptSerialize));
        CopyFromSerializedScript(pNewScript, pNewScriptSerialize);
#else
        CGenericGameStorage::LoadDataFromWorkBuffer(pNewScript, sizeof(CRunningScript));
#endif

        // SkipStackPointer, DoMissionRetry and SetToBaseAddress are never used: the DWARF lists them as constant false
        // (lines 3080, 3086 and 3106), what is left of code the original switched off
        bool SkipStackPointer = false;
        if (pNewScript->IsThisAMissionScript)
        {
            pNewScript->BaseAddressOfThisScript = &ScriptSpace[SIZE_MAIN_SCRIPT];
            missionScript = pNewScript;
            bool DoMissionRetry = false;
            strncpy(CurrentScriptName, pNewScript->ScriptName, 8);
            LoadMissionArea = true;
        }

        pNewScript->pNext = pTempNext;
        pNewScript->pPrevious = pTempPrevious;

        CGenericGameStorage::LoadDataFromWorkBuffer(&StackPointer, sizeof(StackPointer));
        pNewScript->PCPointer = baseStackSpace + StackPointer;
        bool SetToBaseAddress = false;
        for (loop2 = 0; loop2 < 8; loop2++)
        {
            CGenericGameStorage::LoadDataFromWorkBuffer(&StackPointer, sizeof(StackPointer));
            // an if/else: the arm64 line table has the test on its own line (3126, column 8) and the sum on 3129
            if (StackPointer == 0)
                pNewScript->PCStack[loop2] = NULL;
            else
                pNewScript->PCStack[loop2] = baseStackSpace + StackPointer;
        }
    }

    ScriptResourceManager.Load();

    CGenericGameStorage::LoadDataFromWorkBuffer(&IsOddJob, sizeof(IsOddJob));
    if (IsOddJob)
    {
        if (IsOddJob == 1)
            IsMissionSave = true;
        IsMissionLoad = true;
    }
    anytimeMissionScript[0] = '\0';

    if (LoadMissionArea)
    {
        CGenericGameStorage::LoadDataFromWorkBuffer(anytimeMissionScript, sizeof(anytimeMissionScript));
        CGenericGameStorage::LoadDataFromWorkBuffer(&missionReplaySetting, sizeof(missionReplaySetting));
    }
}

void CTheScripts::DoScriptSetupAfterPoolsHaveLoaded()
{
    UInt32 loop;

    for (loop = 0; loop < MAX_CONNECT_LODS_OBJECTS; loop++)
    {
        if (ScriptConnectLodsObjects[loop].Object1ID != -1 && ScriptConnectLodsObjects[loop].Object2ID != -1)
        {
            if (!ScriptConnectLodsFunction(ScriptConnectLodsObjects[loop].Object1ID,
                                           ScriptConnectLodsObjects[loop].Object2ID))
            {
                ScriptConnectLodsObjects[loop].Object1ID = -1;
                ScriptConnectLodsObjects[loop].Object2ID = -1;
            }
        }
    }
}

bool CGameLogic::Save()
{
    Int32 C;

    CGenericGameStorage::SaveDataToWorkBuffer(&NumAfterDeathStartPoints, 4);
    CGenericGameStorage::SaveDataToWorkBuffer(&bPenaltyForDeathApplies, 1);
    CGenericGameStorage::SaveDataToWorkBuffer(&bPenaltyForArrestApplies, 1);
    CGenericGameStorage::SaveDataToWorkBuffer(&GameState, 1);
    CGenericGameStorage::SaveDataToWorkBuffer(&TimeOfLastEvent, 4);
    for (C = 0; C < NumAfterDeathStartPoints; C++)
    {
        CGenericGameStorage::SaveDataToWorkBuffer(&AfterDeathStartPoints[C], sizeof(CVector));
        CGenericGameStorage::SaveDataToWorkBuffer(&AfterDeathStartPointOrientations[C], 4);
    }
    return true;
}

bool CGameLogic::Load()
{
    Int32 C;

    CGenericGameStorage::LoadDataFromWorkBuffer(&NumAfterDeathStartPoints, 4);
    CGenericGameStorage::LoadDataFromWorkBuffer(&bPenaltyForDeathApplies, 1);
    CGenericGameStorage::LoadDataFromWorkBuffer(&bPenaltyForArrestApplies, 1);
    CGenericGameStorage::LoadDataFromWorkBuffer(&GameState, 1);
    CGenericGameStorage::LoadDataFromWorkBuffer(&TimeOfLastEvent, 4);
    for (C = 0; C < NumAfterDeathStartPoints; C++)
    {
        CGenericGameStorage::LoadDataFromWorkBuffer(&AfterDeathStartPoints[C], sizeof(CVector));
        CGenericGameStorage::LoadDataFromWorkBuffer(&AfterDeathStartPointOrientations[C], 4);
    }
    return true;
}

bool CPathFind::Save()
{
    CGenericGameStorage::SaveDataToWorkBuffer(&NumNodeSwitches, 4);
    for (Int32 C = 0; C < NumNodeSwitches; C++)
        CGenericGameStorage::SaveDataToWorkBuffer(&NodeSwitches[C], sizeof(CNodesSwitchedOnOrOff));
    return true;
}

bool CPathFind::Load()
{
    CGenericGameStorage::LoadDataFromWorkBuffer(&NumNodeSwitches, 4);
    for (Int32 C = 0; C < NumNodeSwitches; C++)
        CGenericGameStorage::LoadDataFromWorkBuffer(&NodeSwitches[C], sizeof(CNodesSwitchedOnOrOff));
    return true;
}

bool CPickups::Save()
{
    Int32 Pickup;
    UInt16 loop;
    CObject *pObject, *pObject2;

    for (Pickup = 0; Pickup < NUMPICKUPS; Pickup++)
    {
        // per architecture: the arm64 DWARF saves a local CPickupSerialize (lines 3273-3277: the value, the object
        // pointer cut to 32 bits, the rest copied in one go), armv7's the pickup itself (line 3279); which macro the
        // original tested is unconfirmed
#if defined(__aarch64__) || defined(__x86_64__)
        CPickupSerialize pickupSerialize;
        pickupSerialize.CurrentValue = aPickUps[Pickup].CurrentValue;
        pickupSerialize.pObject = (fakePtr)(u_native)aPickUps[Pickup].pObject;
        memcpy(&pickupSerialize.MonetaryValue, &aPickUps[Pickup].MonetaryValue,
               sizeof(CPickupSerialize) - offsetof(CPickupSerialize, MonetaryValue));
        CGenericGameStorage::SaveDataToWorkBuffer(&pickupSerialize, sizeof(CPickupSerialize));
#else
        CGenericGameStorage::SaveDataToWorkBuffer(&aPickUps[Pickup], sizeof(CPickup));
#endif
    }
    CGenericGameStorage::SaveDataToWorkBuffer(&CollectedPickUpIndex, 2);
    CGenericGameStorage::SaveDataToWorkBuffer(&DisplayHelpMessage, 1);
    for (loop = 0; loop < NUMCOLLECTEDPICKUPS; loop++)
        CGenericGameStorage::SaveDataToWorkBuffer(&aPickUpsCollected[loop], 4);
    return true;
}

bool CPickups::Load()
{
    Int32 Pickup;
    UInt16 loop;

    for (Pickup = 0; Pickup < NUMPICKUPS; Pickup++)
    {
        // per architecture: on arm64 the saved CPickupSerialize is read into the pickup and its tail moved up past the
        // wider pointer (lines 3317-3318, the DWARF's size 32); which macro the original tested is unconfirmed
#if defined(__aarch64__) || defined(__x86_64__)
        CGenericGameStorage::LoadDataFromWorkBuffer(&aPickUps[Pickup], sizeof(CPickupSerialize));
        memmove(&aPickUps[Pickup].MonetaryValue, (UInt8 *)&aPickUps[Pickup] + offsetof(CPickupSerialize, MonetaryValue),
                sizeof(CPickupSerialize) - offsetof(CPickupSerialize, MonetaryValue));
#else
        CGenericGameStorage::LoadDataFromWorkBuffer(&aPickUps[Pickup], sizeof(CPickup));
#endif
        // the saved object pointer is stale: the pickup makes its object again
        if (aPickUps[Pickup].Type != CPickup::PICKUP_NONE)
        {
            if (aPickUps[Pickup].pObject)
            {
                aPickUps[Pickup].pObject = NULL;
                aPickUps[Pickup].bIsPickupNearby = false;
            }
        }
    }
    NumMessages = 0;
    CGenericGameStorage::LoadDataFromWorkBuffer(&CollectedPickUpIndex, 2);
    CGenericGameStorage::LoadDataFromWorkBuffer(&DisplayHelpMessage, 1);
    for (loop = 0; loop < NUMCOLLECTEDPICKUPS; loop++)
        CGenericGameStorage::LoadDataFromWorkBuffer(&aPickUpsCollected[loop], 4);
    return true;
}

bool CRestart::Save()
{
    UInt16 loop;

    CGenericGameStorage::SaveDataToWorkBuffer(&NumberOfHospitalRestarts, 2);
    for (loop = 0; loop < NumberOfHospitalRestarts; loop++)
    {
        CGenericGameStorage::SaveDataToWorkBuffer(&HospitalRestartPoints[loop], sizeof(CVector));
        CGenericGameStorage::SaveDataToWorkBuffer(&HospitalRestartHeadings[loop], 4);
        CGenericGameStorage::SaveDataToWorkBuffer(&HospitalRestartWhenToUse[loop], 4);
    }
    CGenericGameStorage::SaveDataToWorkBuffer(&NumberOfPoliceRestarts, 2);
    for (loop = 0; loop < NumberOfPoliceRestarts; loop++)
    {
        CGenericGameStorage::SaveDataToWorkBuffer(&PoliceRestartPoints[loop], sizeof(CVector));
        CGenericGameStorage::SaveDataToWorkBuffer(&PoliceRestartHeadings[loop], 4);
        CGenericGameStorage::SaveDataToWorkBuffer(&PoliceRestartWhenToUse[loop], 4);
    }
    CGenericGameStorage::SaveDataToWorkBuffer(&bOverrideRestart, 1);
    CGenericGameStorage::SaveDataToWorkBuffer(&OverridePosition, sizeof(CVector));
    CGenericGameStorage::SaveDataToWorkBuffer(&bFadeInAfterNextDeath, 1);
    CGenericGameStorage::SaveDataToWorkBuffer(&bFadeInAfterNextArrest, 1);
    CGenericGameStorage::SaveDataToWorkBuffer(&ExtraHospitalRestartCoors, sizeof(CVector));
    CGenericGameStorage::SaveDataToWorkBuffer(&ExtraHospitalRestartRadius, 4);
    CGenericGameStorage::SaveDataToWorkBuffer(&ExtraHospitalRestartHeading, 4);
    CGenericGameStorage::SaveDataToWorkBuffer(&ExtraPoliceStationRestartCoors, sizeof(CVector));
    CGenericGameStorage::SaveDataToWorkBuffer(&ExtraPoliceStationRestartRadius, 4);
    CGenericGameStorage::SaveDataToWorkBuffer(&ExtraPoliceStationRestartHeading, 4);
    return true;
}

bool CRestart::Load()
{
    UInt16 loop;

    Initialise();
    CGenericGameStorage::LoadDataFromWorkBuffer(&NumberOfHospitalRestarts, 2);
    for (loop = 0; loop < NumberOfHospitalRestarts; loop++)
    {
        CGenericGameStorage::LoadDataFromWorkBuffer(&HospitalRestartPoints[loop], sizeof(CVector));
        CGenericGameStorage::LoadDataFromWorkBuffer(&HospitalRestartHeadings[loop], 4);
        CGenericGameStorage::LoadDataFromWorkBuffer(&HospitalRestartWhenToUse[loop], 4);
    }
    CGenericGameStorage::LoadDataFromWorkBuffer(&NumberOfPoliceRestarts, 2);
    for (loop = 0; loop < NumberOfPoliceRestarts; loop++)
    {
        CGenericGameStorage::LoadDataFromWorkBuffer(&PoliceRestartPoints[loop], sizeof(CVector));
        CGenericGameStorage::LoadDataFromWorkBuffer(&PoliceRestartHeadings[loop], 4);
        CGenericGameStorage::LoadDataFromWorkBuffer(&PoliceRestartWhenToUse[loop], 4);
    }
    CGenericGameStorage::LoadDataFromWorkBuffer(&bOverrideRestart, 1);
    CGenericGameStorage::LoadDataFromWorkBuffer(&OverridePosition, sizeof(CVector));
    CGenericGameStorage::LoadDataFromWorkBuffer(&bFadeInAfterNextDeath, 1);
    CGenericGameStorage::LoadDataFromWorkBuffer(&bFadeInAfterNextArrest, 1);
    CGenericGameStorage::LoadDataFromWorkBuffer(&ExtraHospitalRestartCoors, sizeof(CVector));
    CGenericGameStorage::LoadDataFromWorkBuffer(&ExtraHospitalRestartRadius, 4);
    CGenericGameStorage::LoadDataFromWorkBuffer(&ExtraHospitalRestartHeading, 4);
    CGenericGameStorage::LoadDataFromWorkBuffer(&ExtraPoliceStationRestartCoors, sizeof(CVector));
    CGenericGameStorage::LoadDataFromWorkBuffer(&ExtraPoliceStationRestartRadius, 4);
    CGenericGameStorage::LoadDataFromWorkBuffer(&ExtraPoliceStationRestartHeading, 4);
    return true;
}

void CopyToRadarTraceSerialize(sRadarTraceSerialize *pRadarTrace, sRadarTrace &radarTrace)
{
    pRadarTrace->nColour = radarTrace.nColour;
    pRadarTrace->PoolIndex = radarTrace.PoolIndex;
    pRadarTrace->position = radarTrace.position;
    pRadarTrace->ReferenceIndex = radarTrace.ReferenceIndex;
    pRadarTrace->fBlipMarkerScale = radarTrace.fBlipMarkerScale;
    pRadarTrace->nBlipScale = radarTrace.nBlipScale;
    pRadarTrace->pEntryExit = (fakePtr)(u_native)radarTrace.pEntryExit;
    pRadarTrace->nBlipSprite = radarTrace.nBlipSprite;
    pRadarTrace->bBright = radarTrace.bBright;
    pRadarTrace->bTrackingBlip = radarTrace.bTrackingBlip;
    pRadarTrace->bShortRange = radarTrace.bShortRange;
    pRadarTrace->bFriendly = radarTrace.bFriendly;
    pRadarTrace->bBlipRemain = radarTrace.bBlipRemain;
    pRadarTrace->bBlipFade = radarTrace.bBlipFade;
    pRadarTrace->nCoordBlipAppearance = radarTrace.nCoordBlipAppearance;
    pRadarTrace->nBlipDisplayFlag = radarTrace.nBlipDisplayFlag;
    pRadarTrace->BlipType = radarTrace.BlipType;
}

void CopyFromRadarTraceSerialize(sRadarTrace *pRadarTrace, sRadarTraceSerialize &radarTrace)
{
    pRadarTrace->nColour = radarTrace.nColour;
    pRadarTrace->PoolIndex = radarTrace.PoolIndex;
    pRadarTrace->position = radarTrace.position;
    pRadarTrace->ReferenceIndex = radarTrace.ReferenceIndex;
    pRadarTrace->fBlipMarkerScale = radarTrace.fBlipMarkerScale;
    pRadarTrace->nBlipScale = radarTrace.nBlipScale;
    pRadarTrace->pEntryExit = (CEntryExit *)radarTrace.pEntryExit;
    pRadarTrace->nBlipSprite = radarTrace.nBlipSprite;
    pRadarTrace->bBright = radarTrace.bBright;
    pRadarTrace->bTrackingBlip = radarTrace.bTrackingBlip;
    pRadarTrace->bShortRange = radarTrace.bShortRange;
    pRadarTrace->bFriendly = radarTrace.bFriendly;
    pRadarTrace->bBlipRemain = radarTrace.bBlipRemain;
    pRadarTrace->bBlipFade = radarTrace.bBlipFade;
    pRadarTrace->nCoordBlipAppearance = radarTrace.nCoordBlipAppearance;
    pRadarTrace->nBlipDisplayFlag = radarTrace.nBlipDisplayFlag;
    pRadarTrace->BlipType = radarTrace.BlipType;
}

bool CRadar::Save()
{
    UInt16 loop;
    CEntryExit *pEntryExit;
    bool bRestoreTheTrackingFlag;

    for (loop = 0; loop < MAX_RADAR_TRACES; loop++)
    {
        // an entry-exit pointer is saved as its pool index + 1
        pEntryExit = NULL;
        if (ms_RadarTrace[loop].pEntryExit &&
            CEntryExitManager::GetEntryExitPool().IsValidPtr(ms_RadarTrace[loop].pEntryExit))
        {
            pEntryExit = ms_RadarTrace[loop].pEntryExit;
            ms_RadarTrace[loop].pEntryExit =
                (CEntryExit *)(CEntryExitManager::GetEntryExitPool().GetJustIndex_NoFreeAssert(pEntryExit) + 1);
        }
        bRestoreTheTrackingFlag = false;
        if (!IsMissionSave && ms_RadarTrace[loop].BlipType != BLIPTYPE_COORDS &&
            ms_RadarTrace[loop].BlipType != BLIPTYPE_CONTACT)
        {
            if (ms_RadarTrace[loop].bTrackingBlip)
            {
                ms_RadarTrace[loop].bTrackingBlip = false;
                bRestoreTheTrackingFlag = true;
            }
        }
        // per architecture: the arm64 DWARF saves a local sRadarTraceSerialize (lines 3576-3578), armv7's the trace
        // itself (line 3580); which macro the original tested is unconfirmed
#if defined(__aarch64__) || defined(__x86_64__)
        sRadarTraceSerialize radarTrace;
        CopyToRadarTraceSerialize(&radarTrace, ms_RadarTrace[loop]);
        CGenericGameStorage::SaveDataToWorkBuffer(&radarTrace, sizeof(sRadarTraceSerialize));
#else
        CGenericGameStorage::SaveDataToWorkBuffer(&ms_RadarTrace[loop], sizeof(sRadarTrace));
#endif
        if (pEntryExit)
            ms_RadarTrace[loop].pEntryExit = pEntryExit;
        if (bRestoreTheTrackingFlag == true)
            ms_RadarTrace[loop].bTrackingBlip = true;
    }
    return true;
}

bool CRadar::Load()
{
    UInt16 loop;

    Initialise();
    // saves before version 4 had 175 traces
    int MaxRadarBlips = MAX_RADAR_TRACES;
    if (CGenericGameStorage::GetCurrentSlotVersionNumber() < 4)
        MaxRadarBlips = 175;
    for (loop = 0; loop < MaxRadarBlips; loop++)
    {
        // per architecture: the arm64 DWARF loads a local sRadarTraceSerialize (lines 3611-3613), armv7's the trace
        // itself (line 3615); which macro the original tested is unconfirmed
#if defined(__aarch64__) || defined(__x86_64__)
        sRadarTraceSerialize radarTrace;
        CGenericGameStorage::LoadDataFromWorkBuffer(&radarTrace, sizeof(sRadarTraceSerialize));
        CopyFromRadarTraceSerialize(&ms_RadarTrace[loop], radarTrace);
#else
        CGenericGameStorage::LoadDataFromWorkBuffer(&ms_RadarTrace[loop], sizeof(sRadarTrace));
#endif
        if (ms_RadarTrace[loop].pEntryExit)
            ms_RadarTrace[loop].pEntryExit =
                CEntryExitManager::GetEntryExitPool().GetSlot((int32)(u_native)ms_RadarTrace[loop].pEntryExit - 1);
    }
    return true;
}

bool CTheCarGenerators::Save()
{
    UInt16 loop;
    int32 count = 0;

    for (loop = 0; loop < 500; loop++)
    {
        if (CarGeneratorArray[loop].m_level == 0 && CarGeneratorArray[loop].m_used)
            count++;
    }
    CGenericGameStorage::SaveDataToWorkBuffer(&count, 4);
    CGenericGameStorage::SaveDataToWorkBuffer(&ProcessCounter, 1);
    CGenericGameStorage::SaveDataToWorkBuffer(&GenerateEvenIfPlayerIsCloseCounter, 1);
    for (loop = 0; loop < 500; loop++)
    {
        if (CarGeneratorArray[loop].m_level == 0 && CarGeneratorArray[loop].m_used)
        {
            CGenericGameStorage::SaveDataToWorkBuffer(&loop, 2);
            CGenericGameStorage::SaveDataToWorkBuffer(&CarGeneratorArray[loop], sizeof(CCarGenerator));
        }
    }
    CGenericGameStorage::SaveDataToWorkBuffer(&m_SpecialPlateHandler.m_nSpecialPlates, 4);
    for (loop = 0; loop < CSpecialPlateHandler::MAX_SPECIAL_PLATES; loop++)
        CGenericGameStorage::SaveDataToWorkBuffer(&m_SpecialPlateHandler.m_aSpecialPlates[loop], sizeof(TSpecialPlate));
    return true;
}

bool CTheCarGenerators::Load()
{
    UInt16 loop, slot_to_write_to;

    Init();
    CGenericGameStorage::LoadDataFromWorkBuffer(&NumOfCarGenerators, 4);
    CGenericGameStorage::LoadDataFromWorkBuffer(&ProcessCounter, 1);
    CGenericGameStorage::LoadDataFromWorkBuffer(&GenerateEvenIfPlayerIsCloseCounter, 1);
    for (loop = 0; loop < NumOfCarGenerators; loop++)
    {
        CGenericGameStorage::LoadDataFromWorkBuffer(&slot_to_write_to, 2);
        if (slot_to_write_to < 500)
            CGenericGameStorage::LoadDataFromWorkBuffer(&CarGeneratorArray[slot_to_write_to], sizeof(CCarGenerator));
    }
    CGenericGameStorage::LoadDataFromWorkBuffer(&m_SpecialPlateHandler.m_nSpecialPlates, 4);
    for (loop = 0; loop < CSpecialPlateHandler::MAX_SPECIAL_PLATES; loop++)
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_SpecialPlateHandler.m_aSpecialPlates[loop],
                                                    sizeof(TSpecialPlate));
    return true;
}

bool CGangs::Save()
{
    UInt16 loop;

    for (loop = 0; loop < 10; loop++)
        CGenericGameStorage::SaveDataToWorkBuffer(&Gang[loop], sizeof(CGangInfo));
    return true;
}

bool CGangs::Load()
{
    UInt16 loop;

    for (loop = 0; loop < 10; loop++)
        CGenericGameStorage::LoadDataFromWorkBuffer(&Gang[loop], sizeof(CGangInfo));
    return true;
}

void CAudioEngine::Save()
{
    for (int i = 0; i < 4; i++)
    {
        tMissionSlotSettings *mset = AudioEngine.m_ScriptAudioEntity.GetMissionSettings(i);
        if (UseDataFence)
            AddDataFence();
        CGenericGameStorage::SaveDataToWorkBuffer(mset, sizeof(tMissionSlotSettings));
    }
}

void CAudioEngine::Load()
{
    for (int i = 0; i < 4; i++)
    {
        // the fence is read before mission_settings' lifetime starts (one line in the original, 3773): they share
        // a stack slot
        if (UseDataFence)
            ReadDataFence();
        tMissionSlotSettings mission_settings;
        CGenericGameStorage::LoadDataFromWorkBuffer(&mission_settings, sizeof(tMissionSlotSettings));
        tMissionSlotSettings *mset = AudioEngine.m_ScriptAudioEntity.GetMissionSettings(i);
        // A memcpy, not an assignment: arm64 copies all 48 bytes, tail padding included, and the original's own struct
        // assignments with a CVector member copy only the data (CGrassRenderer::AddTriPlant's `*pDstPlant = *pSrcPlant`
        // copies 100 of PPTriPlant's 104 bytes on arm64), so its CVector wasn't POD either (armv7 has no tail padding here)
        memcpy(mset, &mission_settings, sizeof(tMissionSlotSettings));
    }
}

bool CPlayerInfo::Save()
{
    int32 SizeOfSaveStructure = sizeof(CPlayerInfoSaveStructure);
    CPlayerInfoSaveStructure PlayerInfoSaveStructure;

    PlayerInfoSaveStructure.Construct(this);
    CGenericGameStorage::SaveDataToWorkBuffer(&SizeOfSaveStructure, 4);
    CGenericGameStorage::SaveDataToWorkBuffer(&PlayerInfoSaveStructure, sizeof(CPlayerInfoSaveStructure));
    return true;
}

bool CPlayerInfo::Load()
{
    int32 SizeOfSaveStructure;
    CPlayerInfoSaveStructure PlayerInfoSaveStructure;

    CGenericGameStorage::LoadDataFromWorkBuffer(&SizeOfSaveStructure, 4);
    CGenericGameStorage::LoadDataFromWorkBuffer(&PlayerInfoSaveStructure, sizeof(CPlayerInfoSaveStructure));
    PlayerInfoSaveStructure.Extract(this);
    return true;
}

bool CStats::Save()
{
    // bank the kills since the last checkpoint
    IncrementStat(TOTAL_LEGITIMATE_KILLS, GetStatValue(KILLS_SINCE_LAST_CHECKPOINT));
    SetStatValue(KILLS_SINCE_LAST_CHECKPOINT, 0.0f);
    CGenericGameStorage::SaveDataToWorkBuffer(StatTypesFloat, MAX_FLOAT_STATS * sizeof(float));
    CGenericGameStorage::SaveDataToWorkBuffer(StatTypesInt, sizeof(StatTypesInt));
    CGenericGameStorage::SaveDataToWorkBuffer(PedsKilledOfThisType, sizeof(PedsKilledOfThisType));
    CGenericGameStorage::SaveDataToWorkBuffer(LastMissionPassedName, sizeof(LastMissionPassedName));
    PopulateFavoriteRadioStationList();
    CGenericGameStorage::SaveDataToWorkBuffer(FavoriteRadioStationList, sizeof(FavoriteRadioStationList));
    CGenericGameStorage::SaveDataToWorkBuffer(TimesMissionAttempted, sizeof(TimesMissionAttempted));
    for (uint32 c = 0; c < 128; c++)
        CGenericGameStorage::SaveDataToWorkBuffer(&StatMessage[c].processed, 1);
    return true;
}

bool CStats::Load()
{
    CGenericGameStorage::LoadDataFromWorkBuffer(StatTypesFloat, MAX_FLOAT_STATS * sizeof(float));
    CGenericGameStorage::LoadDataFromWorkBuffer(StatTypesInt, sizeof(StatTypesInt));
    CGenericGameStorage::LoadDataFromWorkBuffer(PedsKilledOfThisType, sizeof(PedsKilledOfThisType));
    CGenericGameStorage::LoadDataFromWorkBuffer(LastMissionPassedName, sizeof(LastMissionPassedName));
    CGenericGameStorage::LoadDataFromWorkBuffer(FavoriteRadioStationList, sizeof(FavoriteRadioStationList));
    CGenericGameStorage::LoadDataFromWorkBuffer(TimesMissionAttempted, sizeof(TimesMissionAttempted));
    for (uint32 c = 0; c < 128; c++)
        CGenericGameStorage::LoadDataFromWorkBuffer(&StatMessage[c].processed, 1);
    return true;
}

bool CSetPieces::Save()
{
    CGenericGameStorage::SaveDataToWorkBuffer(&NumSetPieces, 4);
    CGenericGameStorage::SaveDataToWorkBuffer(aSetPieces, sizeof(aSetPieces));
    return true;
}

bool CSetPieces::Load()
{
    CGenericGameStorage::LoadDataFromWorkBuffer(&NumSetPieces, 4);
    CGenericGameStorage::LoadDataFromWorkBuffer(aSetPieces, sizeof(aSetPieces));
    return true;
}

bool CPedType::Save()
{
    UInt32 loop, loop2;
    uint32 acquaintances;

    for (loop = 0; loop < PEDTYPE_LAST_PEDTYPE; loop++)
    {
        for (loop2 = 0; loop2 < MAX_NUM_ACQUAINTANCE_TYPES; loop2++)
        {
            acquaintances = ms_apPedTypes[loop].m_acquaintances.GetAcquaintances(loop2);
            CGenericGameStorage::SaveDataToWorkBuffer(&acquaintances, 4);
        }
    }
    return true;
}

bool CPedType::Load()
{
    UInt32 loop, loop2;
    uint32 acquaintances;

    for (loop = 0; loop < PEDTYPE_LAST_PEDTYPE; loop++)
    {
        for (loop2 = 0; loop2 < MAX_NUM_ACQUAINTANCE_TYPES; loop2++)
        {
            CGenericGameStorage::LoadDataFromWorkBuffer(&acquaintances, 4);
            ms_apPedTypes[loop].m_acquaintances.SetAcquaintances(loop2, acquaintances);
        }
    }
    return true;
}

bool CTagManager::Save()
{
    UInt32 loop;

    CGenericGameStorage::SaveDataToWorkBuffer(&ms_numTags, 4);
    for (loop = 0; loop < ms_numTags; loop++)
        CGenericGameStorage::SaveDataToWorkBuffer(&ms_tagDesc[loop].m_alpha, 1);
    return true;
}

bool CTagManager::Load()
{
    UInt32 loop;

    CGenericGameStorage::LoadDataFromWorkBuffer(&ms_numTags, 4);
    for (loop = 0; loop < ms_numTags; loop++)
        CGenericGameStorage::LoadDataFromWorkBuffer(&ms_tagDesc[loop].m_alpha, 1);
    return true;
}

bool CIplStore::Save()
{
    UInt32 poolSize, loop;
    IplDef *pIplDef;
    bool8 bSave;

    // the pool's size is a constant here: the original stores 256 and loops up to it
    poolSize = 256;
    CGenericGameStorage::SaveDataToWorkBuffer(&poolSize, 4);
    for (loop = 1; loop < poolSize; loop++)
    {
        pIplDef = ms_pPool->GetSlot(loop);
        bSave = pIplDef && pIplDef->loaded && pIplDef->ignore;
        CGenericGameStorage::SaveDataToWorkBuffer(&bSave, 1);
    }
    return true;
}

bool CIplStore::Load()
{
    UInt32 poolSize, loop;
    IplDef *pIplDef;
    bool8 bLoad;

    CGenericGameStorage::LoadDataFromWorkBuffer(&poolSize, 4);
    for (loop = 1; loop < 256; loop++)
    {
        pIplDef = ms_pPool->GetSlot(loop);
        CGenericGameStorage::LoadDataFromWorkBuffer(&bLoad, 1);
        if (pIplDef)
        {
            if (bLoad)
                RequestIplAndIgnore(loop);
            else if (pIplDef->loaded && pIplDef->ignore)
                RemoveIplAndIgnore(loop);
        }
    }
    return true;
}

bool CShopping::Save()
{
    UInt32 loop;

    CGenericGameStorage::SaveDataToWorkBuffer(&ms_numPriceModifiers, 4);
    for (loop = 0; loop < ms_numPriceModifiers; loop++)
        CGenericGameStorage::SaveDataToWorkBuffer(&ms_priceModifiers[loop], 8);
    CGenericGameStorage::SaveDataToWorkBuffer(&ms_numBuyableItems, 4);
    CGenericGameStorage::SaveDataToWorkBuffer(ms_bHasBought, ms_numBuyableItems);
    return true;
}

bool CShopping::Load()
{
    UInt32 loop;

    CGenericGameStorage::LoadDataFromWorkBuffer(&ms_numPriceModifiers, 4);
    for (loop = 0; loop < ms_numPriceModifiers; loop++)
        CGenericGameStorage::LoadDataFromWorkBuffer(&ms_priceModifiers[loop], 8);
    CGenericGameStorage::LoadDataFromWorkBuffer(&ms_numBuyableItems, 4);
    CGenericGameStorage::LoadDataFromWorkBuffer(ms_bHasBought, ms_numBuyableItems);
    return true;
}

bool CGangWars::Save()
{
    int32 SizeOfSaveStructure;
    CGangWarsSaveStructure GangWarsSaveStructure;

    GangWarsSaveStructure.Construct();
    SizeOfSaveStructure = sizeof(CGangWarsSaveStructure);
    CGenericGameStorage::SaveDataToWorkBuffer(&SizeOfSaveStructure, 4);
    CGenericGameStorage::SaveDataToWorkBuffer(&GangWarsSaveStructure, sizeof(CGangWarsSaveStructure));
    return true;
}

bool CGangWars::Load()
{
    int32 SizeOfSaveStructure;
    CGangWarsSaveStructure GangWarsSaveStructure;

    CGenericGameStorage::LoadDataFromWorkBuffer(&SizeOfSaveStructure, 4);
    CGenericGameStorage::LoadDataFromWorkBuffer(&GangWarsSaveStructure, sizeof(CGangWarsSaveStructure));
    GangWarsSaveStructure.Extract();
    return true;
}

bool CStuntJumpManager::Save()
{
    // numJumps is never used (the DWARF's constant 0, line 4162): the count is copied from the global after the
    // template's malloc
    int32 numJumps = 0;
    CGenericGameStorage::SaveDataToWorkBuffer(&m_iNumJumps, 4);

    for (int32 i = 0; i < 256; i++)
    {
        if (!mp_poolStuntJumps->GetIsFree(i))
        {
            CStuntJump *pStuntJump = mp_poolStuntJumps->GetSlot(i);
            CGenericGameStorage::SaveDataToWorkBuffer(pStuntJump, sizeof(CStuntJump));
        }
    }
    return true;
}

bool CStuntJumpManager::Load()
{
    int32 numJumps;

    CGenericGameStorage::LoadDataFromWorkBuffer(&numJumps, 4);
    for (int32 i = 0; i < numJumps; i++)
    {
        CStuntJump *pStuntJump = mp_poolStuntJumps->New();
        CGenericGameStorage::LoadDataFromWorkBuffer(pStuntJump, sizeof(CStuntJump));
    }
    m_iNumJumps = numJumps;
    return true;
}

bool CEntryExitManager::Save()
{
    int16 index;
    int32 i;

    CGenericGameStorage::SaveDataToWorkBuffer(&ms_entryExitStackPosn, 4);
    for (i = 0; i < ms_entryExitStackPosn; i++)
    {
        index = mp_poolEntryExits->GetJustIndex(ms_entryExitStack[i]);
        CGenericGameStorage::SaveDataToWorkBuffer(&index, 2);
    }

    // the pool's size is a constant here (455 entries)
    for (i = 0; i < 455; i++)
    {
        CEntryExit *pEE = GetEntryExit(i);
        if (pEE)
        {
            int16 linkIndex = -1;
            if (pEE->pLink && mp_poolEntryExits->IsValidPtr(pEE->pLink))
                linkIndex = mp_poolEntryExits->GetJustIndex(pEE->pLink);
            index = i;
            CGenericGameStorage::SaveDataToWorkBuffer(&index, 2);
            CGenericGameStorage::SaveDataToWorkBuffer(&pEE->flags, 2);
            CGenericGameStorage::SaveDataToWorkBuffer(&linkIndex, 2);
        }
    }

    index = -1;
    CGenericGameStorage::SaveDataToWorkBuffer(&index, 2);
    return true;
}

bool CEntryExitManager::Load()
{
    int16 index;
    int16 linkIndex;

    CGenericGameStorage::LoadDataFromWorkBuffer(&ms_entryExitStackPosn, 4);
    for (int32 i = 0; i < ms_entryExitStackPosn; i++)
    {
        CGenericGameStorage::LoadDataFromWorkBuffer(&index, 2);
        ms_entryExitStack[i] = mp_poolEntryExits->GetSlot(index);
    }

    CGenericGameStorage::LoadDataFromWorkBuffer(&index, 2);
    while (index != -1)
    {
        CEntryExit *pEE = mp_poolEntryExits->GetSlot(index);
        uint16 flags;
        CGenericGameStorage::LoadDataFromWorkBuffer(&flags, 2);
        CGenericGameStorage::LoadDataFromWorkBuffer(&linkIndex, 2);
        if (pEE)
        {
            pEE->flags = flags;
            if (linkIndex != -1)
                pEE->pLink = mp_poolEntryExits->GetSlot(linkIndex);
            else
                pEE->pLink = NULL;
        }
        CGenericGameStorage::LoadDataFromWorkBuffer(&index, 2);
    }
    return true;
}

bool CAERadioTrackManager::Save()
{
    int i, i2;

    for (i = 0; i < NUM_RADIO_STATIONS; i++)
    {
        for (i2 = 0; i2 < 20; i2++)
        {
            CGenericGameStorage::SaveDataToWorkBuffer(&m_nMusicTrackIndexHistory[i][i2], 1);
        }

        for (i2 = 0; i2 < 8; i2++)
        {
            CGenericGameStorage::SaveDataToWorkBuffer(&m_nIdentIndexHistory[i][i2], 4);
        }

        for (i2 = 0; i2 < 40; i2++)
        {
            CGenericGameStorage::SaveDataToWorkBuffer(&m_nAdvertIndexHistory[i][i2], 4);
        }

        for (i2 = 0; i2 < 15; i2++)
        {
            CGenericGameStorage::SaveDataToWorkBuffer(&m_nDJBanterIndexHistory[i][i2], 4);
        }
    }

    CGenericGameStorage::SaveDataToWorkBuffer(&m_nStatsCitiesPassed, 1);
    CGenericGameStorage::SaveDataToWorkBuffer(&m_nStatsPassedCasino3, 1);
    CGenericGameStorage::SaveDataToWorkBuffer(&m_nStatsPassedCasino6, 1);
    CGenericGameStorage::SaveDataToWorkBuffer(&m_nStatsPassedCasino10, 1);
    CGenericGameStorage::SaveDataToWorkBuffer(&m_nStatsPassedCat1, 1);
    CGenericGameStorage::SaveDataToWorkBuffer(&m_nStatsPassedDesert1, 1);
    CGenericGameStorage::SaveDataToWorkBuffer(&m_nStatsPassedDesert3, 1);
    CGenericGameStorage::SaveDataToWorkBuffer(&m_nStatsPassedDesert5, 1);
    CGenericGameStorage::SaveDataToWorkBuffer(&m_nStatsPassedDesert8, 1);
    CGenericGameStorage::SaveDataToWorkBuffer(&m_nStatsPassedDesert10, 1);
    CGenericGameStorage::SaveDataToWorkBuffer(&m_nStatsPassedFarlie3, 1);
    CGenericGameStorage::SaveDataToWorkBuffer(&m_nStatsPassedLAFin2, 1);
    CGenericGameStorage::SaveDataToWorkBuffer(&m_nStatsPassedMansion2, 1);
    CGenericGameStorage::SaveDataToWorkBuffer(&m_nStatsPassedRyder2, 1);
    CGenericGameStorage::SaveDataToWorkBuffer(&m_nStatsPassedRiot1, 1);
    CGenericGameStorage::SaveDataToWorkBuffer(&m_nStatsPassedSCrash1, 1);
    CGenericGameStorage::SaveDataToWorkBuffer(&m_nStatsPassedStrap4, 1);
    CGenericGameStorage::SaveDataToWorkBuffer(&m_nStatsPassedSweet2, 1);
    CGenericGameStorage::SaveDataToWorkBuffer(&m_nStatsPassedTruth2, 1);
    CGenericGameStorage::SaveDataToWorkBuffer(&m_nStatsPassedVCrash2, 1);
    CGenericGameStorage::SaveDataToWorkBuffer(&m_nStatsStartedBadlands, 1);
    CGenericGameStorage::SaveDataToWorkBuffer(&m_nStatsStartedCat2, 1);
    CGenericGameStorage::SaveDataToWorkBuffer(&m_nStatsStartedCrash1, 1);
    CGenericGameStorage::SaveDataToWorkBuffer(&m_nStatsLastHitGameClockDays, 1);
    CGenericGameStorage::SaveDataToWorkBuffer(&m_nStatsLastHitGameClockHours, 1);
    CGenericGameStorage::SaveDataToWorkBuffer(&m_nStatsLastHitTimeOutHours, 1);
    CGenericGameStorage::SaveDataToWorkBuffer(&m_nSpecialDJBanterPending, 1);
    CGenericGameStorage::SaveDataToWorkBuffer(&m_nSpecialDJBanterIndex, 1);
    return true;
}

bool CAERadioTrackManager::Load()
{
    int i, i2;

    for (i = 0; i < NUM_RADIO_STATIONS; i++)
    {
        for (i2 = 0; i2 < 20; i2++)
        {
            CGenericGameStorage::LoadDataFromWorkBuffer(&m_nMusicTrackIndexHistory[i][i2], 1);
        }

        for (i2 = 0; i2 < 8; i2++)
        {
            CGenericGameStorage::LoadDataFromWorkBuffer(&m_nIdentIndexHistory[i][i2], 4);
        }

        for (i2 = 0; i2 < 40; i2++)
        {
            CGenericGameStorage::LoadDataFromWorkBuffer(&m_nAdvertIndexHistory[i][i2], 4);
        }

        for (i2 = 0; i2 < 15; i2++)
        {
            CGenericGameStorage::LoadDataFromWorkBuffer(&m_nDJBanterIndexHistory[i][i2], 4);
        }
    }

    CGenericGameStorage::LoadDataFromWorkBuffer(&m_nStatsCitiesPassed, 1);
    CGenericGameStorage::LoadDataFromWorkBuffer(&m_nStatsPassedCasino3, 1);
    CGenericGameStorage::LoadDataFromWorkBuffer(&m_nStatsPassedCasino6, 1);
    CGenericGameStorage::LoadDataFromWorkBuffer(&m_nStatsPassedCasino10, 1);
    CGenericGameStorage::LoadDataFromWorkBuffer(&m_nStatsPassedCat1, 1);
    CGenericGameStorage::LoadDataFromWorkBuffer(&m_nStatsPassedDesert1, 1);
    CGenericGameStorage::LoadDataFromWorkBuffer(&m_nStatsPassedDesert3, 1);
    CGenericGameStorage::LoadDataFromWorkBuffer(&m_nStatsPassedDesert5, 1);
    CGenericGameStorage::LoadDataFromWorkBuffer(&m_nStatsPassedDesert8, 1);
    CGenericGameStorage::LoadDataFromWorkBuffer(&m_nStatsPassedDesert10, 1);
    CGenericGameStorage::LoadDataFromWorkBuffer(&m_nStatsPassedFarlie3, 1);
    CGenericGameStorage::LoadDataFromWorkBuffer(&m_nStatsPassedLAFin2, 1);
    CGenericGameStorage::LoadDataFromWorkBuffer(&m_nStatsPassedMansion2, 1);
    CGenericGameStorage::LoadDataFromWorkBuffer(&m_nStatsPassedRyder2, 1);
    CGenericGameStorage::LoadDataFromWorkBuffer(&m_nStatsPassedRiot1, 1);
    CGenericGameStorage::LoadDataFromWorkBuffer(&m_nStatsPassedSCrash1, 1);
    CGenericGameStorage::LoadDataFromWorkBuffer(&m_nStatsPassedStrap4, 1);
    CGenericGameStorage::LoadDataFromWorkBuffer(&m_nStatsPassedSweet2, 1);
    CGenericGameStorage::LoadDataFromWorkBuffer(&m_nStatsPassedTruth2, 1);
    CGenericGameStorage::LoadDataFromWorkBuffer(&m_nStatsPassedVCrash2, 1);
    CGenericGameStorage::LoadDataFromWorkBuffer(&m_nStatsStartedBadlands, 1);
    CGenericGameStorage::LoadDataFromWorkBuffer(&m_nStatsStartedCat2, 1);
    CGenericGameStorage::LoadDataFromWorkBuffer(&m_nStatsStartedCrash1, 1);
    CGenericGameStorage::LoadDataFromWorkBuffer(&m_nStatsLastHitGameClockDays, 1);
    CGenericGameStorage::LoadDataFromWorkBuffer(&m_nStatsLastHitGameClockHours, 1);
    CGenericGameStorage::LoadDataFromWorkBuffer(&m_nStatsLastHitTimeOutHours, 1);
    CGenericGameStorage::LoadDataFromWorkBuffer(&m_nSpecialDJBanterPending, 1);
    CGenericGameStorage::LoadDataFromWorkBuffer(&m_nSpecialDJBanterIndex, 1);
    return true;
}

bool C3dMarkers::LoadUser3dMarkers()
{
    for (int32 i = 0; i < 5; i++)
        CGenericGameStorage::LoadDataFromWorkBuffer(&ms_user3dMarkers[i], sizeof(user3dMarkers));
    return true;
}

bool C3dMarkers::SaveUser3dMarkers()
{
    for (int32 i = 0; i < 5; i++)
        CGenericGameStorage::SaveDataToWorkBuffer(&ms_user3dMarkers[i], sizeof(user3dMarkers));
    return true;
}

void COnscreenTimer::Save()
{
    CGenericGameStorage::SaveDataToWorkBuffer(TimerEntry, sizeof(TimerEntry));
    CGenericGameStorage::SaveDataToWorkBuffer(CounterEntry, sizeof(CounterEntry));
}

void COnscreenTimer::Load()
{
    CGenericGameStorage::LoadDataFromWorkBuffer(TimerEntry, sizeof(TimerEntry));
    CGenericGameStorage::LoadDataFromWorkBuffer(CounterEntry, sizeof(CounterEntry));
}

void CPedScriptedTaskRecord::Save()
{
    for (int i = 0; i < CPedScriptedTaskRecord::MAX_NUM_SCRIPTED_TASKS; i++)
    {
        if (ms_scriptedTasks[i].IsVacant())
        {
            int cmd = -1;
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&cmd, sizeof(cmd));
        }
        else
        {
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&ms_scriptedTasks[i].m_iCommandType,
                                                      sizeof(ms_scriptedTasks[i].m_iCommandType));
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&ms_scriptedTasks[i].m_iStage,
                                                      sizeof(ms_scriptedTasks[i].m_iStage));
            {
                int slot = GettPoolPedRef(ms_scriptedTasks[i].m_pPed);
                if (UseDataFence)
                    AddDataFence();
                CGenericGameStorage::SaveDataToWorkBuffer(&slot, sizeof(slot));
            }

            const CEventScriptCommand *ev = ms_scriptedTasks[i].m_pEvent;
            if (ev)
            {
                int eventType = ev->GetEventType();
                if (UseDataFence)
                    AddDataFence();
                CGenericGameStorage::SaveDataToWorkBuffer(&eventType, sizeof(eventType));
                if (eventType == 32)  // EVENT_SCRIPT_COMMAND, a number here: the CU has no eEventType
                {
                    CEventScriptCommand *evScript = (CEventScriptCommand *)ev;
                    CTask *task = evScript->GetTask();

                    task->Serialize();
                }
            }
            else
            {
                int ev = -1;
                if (UseDataFence)
                    AddDataFence();
                CGenericGameStorage::SaveDataToWorkBuffer(&ev, sizeof(ev));
            }
        }
    }
}

void CPedScriptedTaskRecord::Load()
{
    for (int i = 0; i < CPedScriptedTaskRecord::MAX_NUM_SCRIPTED_TASKS; i++)
    {
        ms_scriptedTasks[i].Flush();
        int cmdTemp;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&cmdTemp, sizeof(cmdTemp));
        if (cmdTemp != -1)
        {
            ms_scriptedTasks[i].m_iCommandType = cmdTemp;
            int stageTmp;
            if (UseDataFence)
                ReadDataFence();
            CGenericGameStorage::LoadDataFromWorkBuffer(&stageTmp, sizeof(stageTmp));
            ms_scriptedTasks[i].m_iStage = stageTmp;
            int slot;
            if (UseDataFence)
                ReadDataFence();
            CGenericGameStorage::LoadDataFromWorkBuffer(&slot, sizeof(slot));
            ms_scriptedTasks[i].m_pPed = GetPoolPed(slot);

            int eventType;
            if (UseDataFence)
                ReadDataFence();
            CGenericGameStorage::LoadDataFromWorkBuffer(&eventType, sizeof(eventType));
            if (eventType == 32)  // EVENT_SCRIPT_COMMAND, a number here: the CU has no eEventType
            {
                // the event is a temporary, built and destroyed at once (no local in the DWARF): the task is read, then
                // deleted by the event's destructor, and the record is left with no event
                CTask *task = CTask::CreateTask();
                CEventScriptCommand(CTaskManager::TASK_PRIORITY_PRIMARY, task, false);
            }
        }
    }
}

void SaveBriefs()
{
    for (int i = 0; i < 20; i++)
    {
        if (CMessages::PreviousBriefs[i].pMessage == NULL)
        {
            int len = 0;
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&len, sizeof(len));
        }
        else
        {
            int len = strlen(CMessages::PreviousBriefs[i].TextLabel);
            if (UseDataFence)
                AddDataFence();
            CGenericGameStorage::SaveDataToWorkBuffer(&len, sizeof(len));
            if (len)
            {
                if (UseDataFence)
                    AddDataFence();
                CGenericGameStorage::SaveDataToWorkBuffer(CMessages::PreviousBriefs[i].TextLabel, len);
                if (UseDataFence)
                    AddDataFence();
                CGenericGameStorage::SaveDataToWorkBuffer(&CMessages::PreviousBriefs[i].NumberToInsert,
                                                          sizeof(CMessages::PreviousBriefs[i].NumberToInsert));
                if (UseDataFence)
                    AddDataFence();
                CGenericGameStorage::SaveDataToWorkBuffer(&CMessages::PreviousBriefs[i].NumberToInsert2,
                                                          sizeof(CMessages::PreviousBriefs[i].NumberToInsert2));
                if (UseDataFence)
                    AddDataFence();
                CGenericGameStorage::SaveDataToWorkBuffer(&CMessages::PreviousBriefs[i].NumberToInsert3,
                                                          sizeof(CMessages::PreviousBriefs[i].NumberToInsert3));
                if (UseDataFence)
                    AddDataFence();
                CGenericGameStorage::SaveDataToWorkBuffer(&CMessages::PreviousBriefs[i].NumberToInsert4,
                                                          sizeof(CMessages::PreviousBriefs[i].NumberToInsert4));
                if (UseDataFence)
                    AddDataFence();
                CGenericGameStorage::SaveDataToWorkBuffer(&CMessages::PreviousBriefs[i].NumberToInsert5,
                                                          sizeof(CMessages::PreviousBriefs[i].NumberToInsert5));
                if (UseDataFence)
                    AddDataFence();
                CGenericGameStorage::SaveDataToWorkBuffer(&CMessages::PreviousBriefs[i].NumberToInsert6,
                                                          sizeof(CMessages::PreviousBriefs[i].NumberToInsert6));
            }
        }
    }
}

void LoadBriefs()
{
    for (int i = 0; i < 20; i++)
    {
        int len;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&len, sizeof(len));
        if (len > 0)
        {
            memset(CMessages::PreviousBriefs[i].TextLabel, 0, sizeof(CMessages::PreviousBriefs[i].TextLabel));
            if (UseDataFence)
                ReadDataFence();
            CGenericGameStorage::LoadDataFromWorkBuffer(CMessages::PreviousBriefs[i].TextLabel, len);
            CMessages::PreviousBriefs[i].pMessage = TheText.Get(CMessages::PreviousBriefs[i].TextLabel);
            // original bug (harmless): the numbers are Int32 (SaveBriefs writes them as int), but the original reads
            // them through float pointers (LoadDataFromWorkBuffer<float> six times in the DWARF); the bytes are copied
            // as they are, so the values survive
            if (UseDataFence)
                ReadDataFence();
            CGenericGameStorage::LoadDataFromWorkBuffer((float *)&CMessages::PreviousBriefs[i].NumberToInsert,
                                                        sizeof(CMessages::PreviousBriefs[i].NumberToInsert));
            if (UseDataFence)
                ReadDataFence();
            CGenericGameStorage::LoadDataFromWorkBuffer((float *)&CMessages::PreviousBriefs[i].NumberToInsert2,
                                                        sizeof(CMessages::PreviousBriefs[i].NumberToInsert2));
            if (UseDataFence)
                ReadDataFence();
            CGenericGameStorage::LoadDataFromWorkBuffer((float *)&CMessages::PreviousBriefs[i].NumberToInsert3,
                                                        sizeof(CMessages::PreviousBriefs[i].NumberToInsert3));
            if (UseDataFence)
                ReadDataFence();
            CGenericGameStorage::LoadDataFromWorkBuffer((float *)&CMessages::PreviousBriefs[i].NumberToInsert4,
                                                        sizeof(CMessages::PreviousBriefs[i].NumberToInsert4));
            if (UseDataFence)
                ReadDataFence();
            CGenericGameStorage::LoadDataFromWorkBuffer((float *)&CMessages::PreviousBriefs[i].NumberToInsert5,
                                                        sizeof(CMessages::PreviousBriefs[i].NumberToInsert5));
            if (UseDataFence)
                ReadDataFence();
            CGenericGameStorage::LoadDataFromWorkBuffer((float *)&CMessages::PreviousBriefs[i].NumberToInsert6,
                                                        sizeof(CMessages::PreviousBriefs[i].NumberToInsert6));
        }
        else
        {
            CMessages::PreviousBriefs[i].TextLabel[0] = '\0';
            CMessages::PreviousBriefs[i].pMessage = NULL;
        }
    }
}

void CScripted2dEffects::Save()
{
}

void CScripted2dEffects::Load()
{
}

void CTask::Serialize()
{
    int taskType = GetTaskType();
    if (UseDataFence)
        AddDataFence();
    CGenericGameStorage::SaveDataToWorkBuffer(&taskType, sizeof(taskType));
}

CTask *CTask::CreateTask()
{
    CTask *task;
    if (UseDataFence)
        ReadDataFence();
    int iTaskType;
    CGenericGameStorage::LoadDataFromWorkBuffer(&iTaskType, sizeof(iTaskType));
    int slot;

    task = NULL;

    switch (iTaskType)
    {
    // The original lists the enum one value per line (its line table: values 100-110 on lines 4661-4671, 208-218
    // on 4681-4691, so 0 and 1 on the two lines before), the unhandled values commented out but at least one left as
    // an empty label: SimplifyCFG drops it and moves the last case (FINISH_BRAIN) into its slot, which the case
    // blocks' selection order needs (the Pause/AttractorRun/AttractorSprint tails and the literal pool). Which value is
    // unknown: one empty label for any unhandled value up to TASK_SIMPLE_DEAD's line matches
    // (tools/emptycases.py); 0 is the first such line.
    case CTaskTypes::TASK_SIMPLE_PLAYER_ON_FOOT:
        break;
    case CTaskTypes::TASK_COMPLEX_MEDIC_TREAT_INJURED_PED:
        task = CTaskComplexMedicTreatInjuredPed::CreateTask();
        break;
    case CTaskTypes::TASK_COMPLEX_TREAT_ACCIDENT:
        task = CTaskComplexTreatAccident::CreateTask();
        break;
    case CTaskTypes::TASK_SIMPLE_GIVE_CPR:
        task = CTaskSimpleGiveCPR::CreateTask();
        break;
    case CTaskTypes::TASK_COMPLEX_EXTINGUISH_FIRE_ON_FOOT:
        task = CTaskComplexExtinguishFireOnFoot::CreateTask();
        break;
    case CTaskTypes::TASK_SIMPLE_PAUSE:
        task = CTaskSimplePause::CreateTask();
        break;
    case CTaskTypes::TASK_SIMPLE_STAND_STILL:
        task = CTaskSimpleStandStill::CreateTask();
        break;
    case CTaskTypes::TASK_SIMPLE_SET_STAY_IN_SAME_PLACE:
        task = CTaskSimpleSetStayInSamePlace::CreateTask();
        break;
    case CTaskTypes::TASK_SIMPLE_GET_UP:
        task = CTaskSimpleGetUp::CreateTask();
        break;
    case CTaskTypes::TASK_SIMPLE_FALL:
        task = CTaskComplexGetUpAndStandStill::CreateTask();
        break;
    case CTaskTypes::TASK_COMPLEX_FALL_AND_GET_UP:
        task = CTaskComplexFallAndGetUp::CreateTask();
        break;
    case CTaskTypes::TASK_COMPLEX_FALL_AND_STAY_DOWN:
        task = CTaskComplexFallAndStayDown::CreateTask();
        break;
    case CTaskTypes::TASK_SIMPLE_JUMP:
        task = CTaskSimpleJump::CreateTask();
        break;
    case CTaskTypes::TASK_COMPLEX_JUMP:
        task = CTaskComplexJump::CreateTask();
        break;
    case CTaskTypes::TASK_SIMPLE_DROWN:
        task = CTaskSimpleDrown::CreateTask();
        break;
    case CTaskTypes::TASK_SIMPLE_DIE_IN_CAR:
        task = CTaskSimpleDieInCar::CreateTask();
        break;
    case CTaskTypes::TASK_COMPLEX_DIE_IN_CAR:
        task = CTaskComplexDieInCar::CreateTask();
        break;
    case CTaskTypes::TASK_SIMPLE_DROWN_IN_CAR:
        task = CTaskSimpleDrownInCar::CreateTask();
        break;
    case CTaskTypes::TASK_COMPLEX_DIE:
        task = CTaskComplexDie::CreateTask();
        break;
    case CTaskTypes::TASK_SIMPLE_DEAD:
        task = CTaskSimpleDead::CreateTask();
        break;
    case CTaskTypes::TASK_SIMPLE_TIRED:
        task = CTaskSimpleTired::CreateTask();
        break;
    case CTaskTypes::TASK_SIMPLE_SIT_DOWN:
        task = CTaskSimpleSitDown::CreateTask();
        break;
    case CTaskTypes::TASK_SIMPLE_SIT_IDLE:
        task = CTaskSimpleSitIdle::CreateTask();
        break;
    case CTaskTypes::TASK_SIMPLE_STAND_UP:
        task = CTaskSimpleStandUp::CreateTask();
        break;
    case CTaskTypes::TASK_COMPLEX_SIT_DOWN_THEN_IDLE_THEN_STAND_UP:
        task = CTaskComplexSitDownThenIdleThenStandUp::CreateTask();
        break;
    case CTaskTypes::TASK_COMPLEX_OBSERVE_TRAFFIC_LIGHTS:
        task = CTaskComplexObserveTrafficLights::CreateTask();
        break;
    case CTaskTypes::TASK_COMPLEX_OBSERVE_TRAFFIC_LIGHTS_AND_ACHIEVE_HEADING:
        task = CTaskComplexObserveTrafficLightsAndAchieveHeading::CreateTask();
        break;
    case CTaskTypes::TASK_COMPLEX_CROSS_ROAD_LOOK_AND_ACHIEVE_HEADING:
        task = CTaskComplexCrossRoadLookAndAchieveHeading::CreateTask();
        break;
    case CTaskTypes::TASK_SIMPLE_TURN_180:
        task = CTaskSimpleTurn180::CreateTask();
        break;
    case CTaskTypes::TASK_SIMPLE_HAIL_TAXI:
        task = CTaskSimpleHailTaxi::CreateTask();
        break;
    case CTaskTypes::TASK_COMPLEX_HIT_RESPONSE:
        task = CTaskComplexHitResponse::CreateTask();
        break;
    case CTaskTypes::TASK_COMPLEX_HIT_BY_GUN_RESPONSE:
        task = CTaskComplexHitByGunResponse::CreateTask();
        break;
    case CTaskTypes::TASK_COMPLEX_WAIT_FOR_DRY_WEATHER:
        task = CTaskComplexWaitForDryWeather::CreateTask();
        break;
    case CTaskTypes::TASK_COMPLEX_WAIT_FOR_BUS:
        task = CTaskComplexWaitForBus::CreateTask();
        break;
    case CTaskTypes::TASK_SIMPLE_WAIT_FOR_BUS:
        task = CTaskSimpleWaitForBus::CreateTask();
        break;
    case CTaskTypes::TASK_SIMPLE_WAIT_FOR_PIZZA:
        task = CTaskSimpleWaitForPizza::CreateTask();
        break;
    case CTaskTypes::TASK_COMPLEX_IN_AIR_AND_LAND:
        task = CTaskComplexInAirAndLand::CreateTask();
        break;
    case CTaskTypes::TASK_SIMPLE_IN_AIR:
        task = CTaskSimpleInAir::CreateTask();
        break;
    case CTaskTypes::TASK_SIMPLE_LAND:
        task = CTaskSimpleLand::CreateTask();
        break;
    case CTaskTypes::TASK_COMPLEX_BE_IN_GROUP:
        task = CTaskComplexBeInGroup::CreateTask();
        break;
    case CTaskTypes::TASK_COMPLEX_ON_FIRE:
        task = CTaskComplexOnFire::CreateTask();
        break;
    case CTaskTypes::TASK_SIMPLE_CLIMB:
        task = CTaskSimpleClimb::CreateTask();
        break;
    case CTaskTypes::TASK_SIMPLE_PLAYER_ON_FIRE:
        task = CTaskSimplePlayerOnFire::CreateTask();
        break;
    case CTaskTypes::TASK_COMPLEX_USE_CLOSEST_FREE_SCRIPTED_ATTRACTOR:
        task = CTaskComplexUseClosestFreeScriptedAttractor::CreateTask();
        break;
    case CTaskTypes::TASK_COMPLEX_USE_CLOSEST_FREE_SCRIPTED_ATTRACTOR_RUN:
        task = CTaskComplexUseClosestFreeScriptedAttractorRun::CreateTask();
        break;
    case CTaskTypes::TASK_COMPLEX_USE_CLOSEST_FREE_SCRIPTED_ATTRACTOR_SPRINT:
        task = CTaskComplexUseClosestFreeScriptedAttractorSprint::CreateTask();
        break;
    case CTaskTypes::TASK_SIMPLE_CHOKING:
        task = CTaskSimpleChoking::CreateTask();
        break;
    case CTaskTypes::TASK_COMPLEX_IN_WATER:
        task = CTaskComplexInWater::CreateTask();
        break;
    case CTaskTypes::TASK_SIMPLE_TRIGGER_LOOK_AT:
        task = CTaskSimpleTriggerLookAt::CreateTask();
        break;
    case CTaskTypes::TASK_SIMPLE_CLEAR_LOOK_AT:
        task = CTaskSimpleClearLookAt::CreateTask();
        break;
    case CTaskTypes::TASK_SIMPLE_SET_CHAR_DECISION_MAKER:
        task = CTaskSimpleSetCharDecisionMaker::CreateTask();
        break;
    case CTaskTypes::TASK_COMPLEX_BE_STILL:
        task = CTaskComplexBeStill::CreateTask();
        break;
    case CTaskTypes::TASK_COMPLEX_USE_SEQUENCE:
        task = CTaskComplexUseSequence::CreateTask();
        break;
    case CTaskTypes::TASK_SIMPLE_SET_KINDA_STAY_IN_SAME_PLACE:
        task = CTaskSimpleSetKindaStayInSamePlace::CreateTask();
        break;
    case CTaskTypes::TASK_COMPLEX_FALL_TO_DEATH:
        task = CTaskComplexFallToDeath::CreateTask();
        break;
    case CTaskTypes::TASK_WAIT_FOR_MATCHING_LEADER_AREA_CODES:
        task = CTaskSimpleWaitUntilLeaderAreaCodesMatch::CreateTask();
        break;
    case CTaskTypes::TASK_SIMPLE_HAIL_TAXI_PAUSE:
        task = CTaskSimpleHailTaxiAndPause::CreateTask();
        break;
    case CTaskTypes::TASK_SIMPLE_SAY:
        task = CTaskSimpleSay::CreateTask();
        break;
    case CTaskTypes::TASK_SIMPLE_SHAKE_FIST:
        task = CTaskSimpleShakeFist::CreateTask();
        break;
    case CTaskTypes::TASK_SIMPLE_FACIAL:
        task = CTaskSimpleFacial::CreateTask();
        break;
    case CTaskTypes::TASK_COMPLEX_FACIAL:
        task = CTaskComplexFacial::CreateTask();
        break;
    case CTaskTypes::TASK_COMPLEX_GO_PICKUP_ENTITY:
        task = CTaskComplexGoPickUpEntity::CreateTask();
        break;
    case CTaskTypes::TASK_SIMPLE_DUCK_WHILE_SHOTS_WHIZZING:
        task = CTaskSimpleDuckWhileShotsWhizzing::CreateTask();
        break;
    case CTaskTypes::TASK_SIMPLE_NAMED_ANIM:
        task = CTaskSimpleRunNamedAnim::CreateTask();
        break;
    case CTaskTypes::TASK_SIMPLE_HIT_BACK:
        task = CTaskSimpleHitFromBack::CreateTask();
        break;
    case CTaskTypes::TASK_SIMPLE_HIT_FRONT:
        task = CTaskSimpleHitFromFront::CreateTask();
        break;
    case CTaskTypes::TASK_SIMPLE_HIT_LEFT:
        task = CTaskSimpleHitFromLeft::CreateTask();
        break;
    case CTaskTypes::TASK_SIMPLE_HIT_RIGHT:
        task = CTaskSimpleHitFromRight::CreateTask();
        break;
    case CTaskTypes::TASK_SIMPLE_HIT_BY_GUN_BACK:
        task = CTaskSimpleHitByGunFromRear::CreateTask();
        break;
    case CTaskTypes::TASK_SIMPLE_HIT_BY_GUN_FRONT:
        task = CTaskSimpleHitByGunFromFront::CreateTask();
        break;
    case CTaskTypes::TASK_SIMPLE_HIT_BY_GUN_LEFT:
        task = CTaskSimpleHitByGunFromLeft::CreateTask();
        break;
    case CTaskTypes::TASK_SIMPLE_HIT_BY_GUN_RIGHT:
        task = CTaskSimpleHitByGunFromRight::CreateTask();
        break;
    case CTaskTypes::TASK_SIMPLE_HIT_WALL:
        task = CTaskSimpleHitWall::CreateTask();
        break;
    case CTaskTypes::TASK_SIMPLE_COWER:
        task = CTaskSimpleCower::CreateTask();
        break;
    case CTaskTypes::TASK_SIMPLE_HANDS_UP:
        task = CTaskSimpleHandsUp::CreateTask();
        break;
    case CTaskTypes::TASK_SIMPLE_HIT_BEHIND:
        task = CTaskSimpleHitFromBehind::CreateTask();
        break;
    case CTaskTypes::TASK_SIMPLE_DUCK:
        task = CTaskSimpleDuck::CreateTask();
        break;
    case CTaskTypes::TASK_SIMPLE_CHAT:
        task = CTaskSimpleChat::CreateTask();
        break;
    case CTaskTypes::TASK_SIMPLE_DETONATE:
        task = CTaskSimpleDetonate::CreateTask();
        break;
    case CTaskTypes::TASK_SIMPLE_USE_ATM:
        task = CTaskSimpleUseAtm::CreateTask();
        break;
    case CTaskTypes::TASK_SIMPLE_SCRATCH_HEAD:
        task = CTaskSimpleScratchHead::CreateTask();
        break;
    case CTaskTypes::TASK_SIMPLE_LOOK_ABOUT:
        task = CTaskSimpleLookAbout::CreateTask();
        break;
    case CTaskTypes::TASK_SIMPLE_ABSEIL:
        task = CTaskSimpleAbseil::CreateTask();
        break;
    case CTaskTypes::TASK_SIMPLE_HANDSIGNAL_ANIM:
        task = CTaskSimplePlayHandSignalAnim::CreateTask();
        break;
    case CTaskTypes::TASK_COMPLEX_HANDSIGNAL_ANIM:
        task = CTaskComplexPlayHandSignalAnim::CreateTask();
        break;
    case CTaskTypes::TASK_SIMPLE_HIT_HEAD:
        task = CTaskSimpleHitHead::CreateTask();
        break;
    case CTaskTypes::TASK_SIMPLE_EVASIVE_STEP:
        task = CTaskSimpleEvasiveStep::CreateTask();
        break;
    case CTaskTypes::TASK_COMPLEX_EVASIVE_STEP:
        task = CTaskComplexEvasiveStep::CreateTask();
        break;
    case CTaskTypes::TASK_SIMPLE_EVASIVE_DIVE:
        task = CTaskSimpleEvasiveDive::CreateTask();
        break;
    case CTaskTypes::TASK_COMPLEX_EVASIVE_DIVE_AND_GET_UP:
        task = CTaskComplexEvasiveDiveAndGetUp::CreateTask();
        break;
    case CTaskTypes::TASK_COMPLEX_HIT_PED_WITH_CAR:
        task = CTaskComplexHitPedWithCar::CreateTask();
        break;
    case CTaskTypes::TASK_SIMPLE_KILL_PED_WITH_CAR:
        task = CTaskSimpleKillPedWithCar::CreateTask();
        break;
    case CTaskTypes::TASK_SIMPLE_HURT_PED_WITH_CAR:
        task = CTaskSimpleHurtPedWithCar::CreateTask();
        break;
    case CTaskTypes::TASK_COMPLEX_WALK_ROUND_CAR:
        task = CTaskComplexWalkRoundCar::CreateTask();
        break;
    case CTaskTypes::TASK_COMPLEX_WALK_ROUND_BUILDING_ATTEMPT:
        task = CTaskComplexWalkRoundBuildingAttempt::CreateTask();
        break;
    case CTaskTypes::TASK_COMPLEX_WALK_ROUND_OBJECT:
        task = CTaskComplexWalkRoundObject::CreateTask();
        break;
    case CTaskTypes::TASK_COMPLEX_MOVE_BACK_AND_JUMP:
        task = CTaskComplexMoveBackAndJump::CreateTask();
        break;
    case CTaskTypes::TASK_COMPLEX_EVASIVE_COWER:
        task = CTaskComplexEvasiveCower::CreateTask();
        break;
    case CTaskTypes::TASK_COMPLEX_DIVE_FROM_ATTACHED_ENTITY_AND_GET_UP:
        task = CTaskComplexDiveFromAttachedEntityAndGetUp::CreateTask();
        break;
    case CTaskTypes::TASK_COMPLEX_WALK_ROUND_FIRE:
        task = CTaskComplexWalkRoundFire::CreateTask();
        break;
    case CTaskTypes::TASK_COMPLEX_STUCK_IN_AIR:
        task = CTaskComplexStuckInAir::CreateTask();
        break;
    case CTaskTypes::TASK_COMPLEX_INVESTIGATE_DEAD_PED:
        task = CTaskComplexInvestigateDeadPed::CreateTask();
        break;
    case CTaskTypes::TASK_COMPLEX_REACT_TO_GUN_AIMED_AT:
        task = CTaskComplexReactToGunAimedAt::CreateTask();
        break;
    case CTaskTypes::TASK_COMPLEX_WAIT_FOR_BACKUP:
        task = CTaskComplexWaitForBackup::CreateTask();
        break;
    case CTaskTypes::TASK_COMPLEX_EXTINGUISH_FIRES:
        task = CTaskComplexExtinguishFires::CreateTask();
        break;
    case CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER:
        task = CTaskComplexEnterCarAsPassenger::CreateTask();
        break;
    case CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER:
        task = CTaskComplexEnterCarAsDriver::CreateTask();
        break;
    case CTaskTypes::TASK_COMPLEX_STEAL_CAR:
        task = CTaskComplexStealCar::CreateTask();
        break;
    case CTaskTypes::TASK_COMPLEX_DRAG_PED_FROM_CAR:
        task = CTaskComplexDragPedFromCar::CreateTask();
        break;
    case CTaskTypes::TASK_COMPLEX_LEAVE_CAR:
        task = CTaskComplexLeaveCar::CreateTask();
        break;
    case CTaskTypes::TASK_COMPLEX_LEAVE_CAR_AND_DIE:
        task = CTaskComplexLeaveCarAndDie::CreateTask();
        break;
    case CTaskTypes::TASK_COMPLEX_LEAVE_CAR_AND_FLEE:
        task = CTaskComplexLeaveCarAndFlee::CreateTask();
        break;
    case CTaskTypes::TASK_COMPLEX_LEAVE_CAR_AND_WANDER:
        task = CTaskComplexLeaveCarAndWander::CreateTask();
        break;
    case CTaskTypes::TASK_COMPLEX_SCREAM_IN_CAR_THEN_LEAVE:
        task = CTaskComplexScreamInCarThenLeave::CreateTask();
        break;
    case CTaskTypes::TASK_SIMPLE_CAR_DRIVE:
        task = CTaskSimpleCarDrive::CreateTask();
        break;
    case CTaskTypes::TASK_COMPLEX_CAR_DRIVE_TO_POINT:
        task = CTaskComplexDriveToPoint::CreateTask();
        break;
    case CTaskTypes::TASK_COMPLEX_CAR_DRIVE_WANDER:
        task = CTaskComplexCarDriveWander::CreateTask();
        break;
    case CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER_TIMED:
        task = CTaskComplexEnterCarAsPassengerTimed::CreateTask();
        break;
    case CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER_TIMED:
    {
        CTask *task = CTaskComplexEnterCarAsDriverTimed::CreateTask();
        ((CTaskComplexEnterCarAsDriverTimed *)task)->SetMoveState(CPedIntelligence::ms_iDesiredMoveState);
        CPedIntelligence::ms_iDesiredMoveState = PEDMOVE_RUN;
        if (loadingPed)
        {
            int IndexNo = CPools::GetPedRef(loadingPed);
            missionScript->GivePedScriptedTask(IndexNo, task, COMMAND_TASK_ENTER_CAR_AS_DRIVER);
            return NULL;
        }
        return task;
    }
    case CTaskTypes::TASK_COMPLEX_LEAVE_ANY_CAR:
        task = CTaskComplexLeaveAnyCar::CreateTask();
        break;
    case CTaskTypes::TASK_COMPLEX_ENTER_BOAT_AS_DRIVER:
        task = CTaskComplexEnterBoatAsDriver::CreateTask();
        break;
    case CTaskTypes::TASK_COMPLEX_LEAVE_BOAT:
        task = CTaskComplexLeaveBoat::CreateTask();
        break;
    case CTaskTypes::TASK_COMPLEX_ENTER_ANY_CAR_AS_DRIVER:
        task = CTaskComplexEnterAnyCarAsDriver::CreateTask();
        break;
    case CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER_WAIT:
        task = CTaskComplexEnterCarAsPassengerWait::CreateTask();
        break;
    case CTaskTypes::TASK_SIMPLE_CAR_DRIVE_TIMED:
        task = CTaskSimpleCarDriveTimed::CreateTask();
        break;
    case CTaskTypes::TASK_COMPLEX_SHUFFLE_SEATS:
        task = CTaskComplexShuffleSeats::CreateTask();
        break;
    case CTaskTypes::TASK_COMPLEX_CAR_DRIVE_POINT_ROUTE:
        task = CTaskComplexDrivePointRoute::CreateTask();
        break;
    case CTaskTypes::TASK_COMPLEX_CAR_OPEN_DRIVER_DOOR:
        task = CTaskComplexOpenDriverDoor::CreateTask();
        break;
    case CTaskTypes::TASK_SIMPLE_CAR_SET_TEMP_ACTION:
        task = CTaskSimpleCarSetTempAction::CreateTask();
        break;
    case CTaskTypes::TASK_COMPLEX_CAR_DRIVE_MISSION:
        task = CTaskComplexCarDriveMission::CreateTask();
        break;
    case CTaskTypes::TASK_COMPLEX_CAR_DRIVE:
        task = CTaskComplexCarDrive::CreateTask();
        break;
    case CTaskTypes::TASK_COMPLEX_CAR_DRIVE_MISSION_FLEE_SCENE:
        task = CTaskComplexCarDriveMissionFleeScene::CreateTask();
        break;
    case CTaskTypes::TASK_COMPLEX_CAR_OPEN_PASSENGER_DOOR:
        task = CTaskComplexOpenPassengerDoor::CreateTask();
        break;
    case CTaskTypes::TASK_COMPLEX_CAR_DRIVE_MISSION_KILL_PED:
        task = CTaskComplexCarDriveMissionKillPed::CreateTask();
        break;
    case CTaskTypes::TASK_COMPLEX_LEAVE_CAR_AS_PASSENGER_WAIT:
        task = CTaskComplexLeaveCarAsPassengerWait::CreateTask();
        break;
    case CTaskTypes::TASK_COMPLEX_GO_TO_CAR_DOOR_AND_STAND_STILL:
        task = CTaskComplexGoToCarDoorAndStandStill::CreateTask();
        break;
    case CTaskTypes::TASK_COMPLEX_GO_TO_POINT_SHOOTING:
        task = CTaskComplexGoToPointShooting::CreateTask();
        break;
    case CTaskTypes::TASK_SIMPLE_ACHIEVE_HEADING:
        task = CTaskSimpleAchieveHeading::CreateTask();
        break;
    case CTaskTypes::TASK_COMPLEX_GO_TO_POINT_AND_STAND_STILL:
        task = CTaskComplexGoToPointAndStandStill::CreateTask();
        break;
    case CTaskTypes::TASK_COMPLEX_GO_TO_POINT_AND_STAND_STILL_AND_ACHIEVE_HEADING:
        task = CTaskComplexGoToPointAndStandStillAndAchieveHeading::CreateTask();
        break;
    case CTaskTypes::TASK_COMPLEX_FOLLOW_POINT_ROUTE:
        task = CTaskComplexFollowPointRoute::CreateTask();
        break;
    case CTaskTypes::TASK_COMPLEX_FOLLOW_NODE_ROUTE:
        task = CTaskComplexFollowNodeRoute::CreateTask();
        break;
    case CTaskTypes::TASK_COMPLEX_SEEK_ENTITY:
    {
        int seekType;
        if (UseDataFence)
            ReadDataFence();
        CGenericGameStorage::LoadDataFromWorkBuffer(&seekType, sizeof(seekType));
        switch (seekType)
        {
        case eCEntitySeekPosCalculator:
            task = CTaskComplexSeekEntity<CEntitySeekPosCalculator>::CreateTask();
            break;
        case eCEntitySeekPosCalculatorStandard:
            task = CTaskComplexSeekEntity<CEntitySeekPosCalculatorStandard>::CreateTask();
            break;
        case eCEntitySeekPosCalculatorRadiusAngleOffset:
            task = CTaskComplexSeekEntity<CEntitySeekPosCalculatorRadiusAngleOffset>::CreateTask();
            break;
        case eCEntitySeekPosCalculatorXYOffset:
            task = CTaskComplexSeekEntity<CEntitySeekPosCalculatorXYOffset>::CreateTask();
            break;
        case eCEntitySeekPosCalculatorEntitySurface:
            task = CTaskComplexSeekEntity<CEntitySeekPosCalculatorEntitySurface>::CreateTask();
            break;
        case eCEntitySeekPosCalculatorVehicleId:
            task = CTaskComplexSeekEntity<CEntitySeekPosCalculatorVehicleId>::CreateTask();
            break;
        case eCEntitySeekPosCalculatorDriving:
            task = CTaskComplexSeekEntity<CEntitySeekPosCalculatorDriving>::CreateTask();
            break;
        case eCEntitySeekPosCalculatorFixedPos:
            task = CTaskComplexSeekEntity<CEntitySeekPosCalculatorFixedPos>::CreateTask();
            break;
        }
        break;
    }
    case CTaskTypes::TASK_COMPLEX_SMART_FLEE_ENTITY:
        task = CTaskComplexSmartFleeEntity::CreateTask();
        break;
    case CTaskTypes::TASK_COMPLEX_AVOID_OTHER_PED_WHILE_WANDERING:
        task = CTaskComplexAvoidOtherPedWhileWandering::CreateTask();
        break;
    case CTaskTypes::TASK_COMPLEX_GO_TO_POINT_ANY_MEANS:
        task = CTaskComplexGoToPointAnyMeans::CreateTask();
        break;
    case CTaskTypes::TASK_COMPLEX_TURN_TO_FACE_ENTITY:
        task = CTaskComplexTurnToFaceEntityOrCoord::CreateTask();
        break;
    case CTaskTypes::TASK_COMPLEX_GO_TO_POINT_AIMING:
        task = CTaskComplexGoToPointAiming::CreateTask();
        break;
    case CTaskTypes::TASK_COMPLEX_FLEE_ANY_MEANS:
        task = CTaskComplexFleeAnyMeans::CreateTask();
        break;
    case CTaskTypes::TASK_COMPLEX_FOLLOW_PATROL_ROUTE:
        task = CTaskComplexFollowPatrolRoute::CreateTask();
        break;
    case CTaskTypes::TASK_COMPLEX_SEEK_ENTITY_AIMING:
        task = CTaskComplexSeekEntityAiming::CreateTask();
        break;
    case CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT:
        task = CTaskComplexKillPedOnFoot::CreateTask();
        break;
    case CTaskTypes::TASK_COMPLEX_DESTROY_CAR:
        task = CTaskComplexDestroyCar::CreateTask();
        break;
    case CTaskTypes::TASK_SIMPLE_USE_GUN:
        task = CTaskSimpleUseGun::CreateTask();
        break;
    case CTaskTypes::TASK_SIMPLE_GUN_CTRL:
        task = CTaskSimpleGunControl::CreateTask();
        break;
    case CTaskTypes::TASK_SIMPLE_GANG_DRIVEBY:
        task = CTaskSimpleGangDriveBy::CreateTask();
        break;
    case CTaskTypes::TASK_COMPLEX_PARTNER_CHAT:
        task = CTaskComplexPartnerChat::CreateTask();
        break;
    case CTaskTypes::TASK_COMPLEX_GANG_JOIN_RESPOND:
        task = CTaskComplexGangJoinRespond::CreateTask();
        break;
    case CTaskTypes::TASK_SIMPLE_TOGGLE_PED_THREAT_SCANNER:
        task = CTaskSimpleTogglePedThreatScanner::CreateTask();
        break;
    case CTaskTypes::TASK_SIMPLE_JETPACK:
        task = CTaskSimpleJetPack::CreateTask();
        break;
    case CTaskTypes::TASK_SIMPLE_SWIM:
        task = CTaskSimpleSwim::CreateTask();
        break;
    case CTaskTypes::TASK_SIMPLE_DUCK_TOGGLE:
        task = CTaskSimpleDuckToggle::CreateTask();
        break;
    case CTaskTypes::TASK_WAIT_FOR_MATCHING_AREA_CODES:
        task = CTaskSimpleWaitUntilAreaCodesMatch::CreateTask();
        break;
    case CTaskTypes::TASK_SIMPLE_ON_ESCALATOR:
        task = CTaskSimpleOnEscalator::CreateTask();
        break;
    case CTaskTypes::TASK_COMPLEX_PROSTITUTE_SOLICIT:
        task = CTaskComplexProstituteSolicit::CreateTask();
        break;
    case CTaskTypes::TASK_COMPLEX_USE_MOBILE_PHONE:
        task = CTaskComplexUseMobilePhone::CreateTask();
        break;
    case CTaskTypes::TASK_COMPLEX_USE_GOGGLES:
        task = CTaskComplexUseGoggles::CreateTask();
        break;
    case CTaskTypes::TASK_COMPLEX_USE_SCRIPTED_BRAIN:
        task = CTaskComplexUseScriptedBrain::CreateTask();
        break;
    case CTaskTypes::TASK_SIMPLE_FINISH_BRAIN:
        task = CTaskSimpleFinishBrain::CreateTask();
        break;
    }

    return task;
}

void CPostEffects::Save()
{
    int32 SizeOfSaveStructure;
    CPostEffectsSaveStructure PostEffectsSaveStructure;

    PostEffectsSaveStructure.CopyValues(false);

    SizeOfSaveStructure = sizeof(PostEffectsSaveStructure);
    CGenericGameStorage::SaveDataToWorkBuffer(&SizeOfSaveStructure, sizeof(SizeOfSaveStructure));
    CGenericGameStorage::SaveDataToWorkBuffer(&PostEffectsSaveStructure, sizeof(PostEffectsSaveStructure));
}

void CPostEffects::Load()
{
    int32 SizeOfSaveStructure;
    CPostEffectsSaveStructure PostEffectsSaveStructure;

    CGenericGameStorage::LoadDataFromWorkBuffer(&SizeOfSaveStructure, sizeof(SizeOfSaveStructure));
    CGenericGameStorage::LoadDataFromWorkBuffer(&PostEffectsSaveStructure, sizeof(PostEffectsSaveStructure));

    PostEffectsSaveStructure.CopyValues(true);
}

void CPostEffectsSaveStructure::CopyValues(bool isExtract)
{
    if (isExtract)
    {
        CPostEffects::m_colour1Multiplier = m_colour1Multiplier;
        CPostEffects::m_colour2Multiplier = m_colour2Multiplier;
        CPostEffects::SCREEN_EXTRA_MULT_CHANGE_RATE = SCREEN_EXTRA_MULT_CHANGE_RATE;
        CPostEffects::SCREEN_EXTRA_MULT_BASE_CAP = SCREEN_EXTRA_MULT_BASE_CAP;
        CPostEffects::SCREEN_EXTRA_MULT_BASE_MULT = SCREEN_EXTRA_MULT_BASE_MULT;
        CPostEffects::m_colourLeftUOffset = m_colourLeftUOffset;
        CPostEffects::m_colourRightUOffset = m_colourRightUOffset;
        CPostEffects::m_colourTopVOffset = m_colourTopVOffset;
        CPostEffects::m_colourBottomVOffset = m_colourBottomVOffset;
        CPostEffects::m_bSeamRemover = m_bSeamRemover;
        CPostEffects::m_bSeamRemoverSeamSearchMode = m_bSeamRemoverSeamSearchMode;
        CPostEffects::m_bSeamRemoverDebugMode = m_bSeamRemoverDebugMode;
        CPostEffects::m_SeamRemoverMode = m_SeamRemoverMode;
        CPostEffects::m_SeamRemoverShiftTopLeft = m_SeamRemoverShiftTopLeft;
        CPostEffects::m_SeamRemoverShiftBottomRight = m_SeamRemoverShiftBottomRight;
        CPostEffects::m_smokeyEnable = m_smokeyEnable;
        CPostEffects::m_smokeyStrength = m_smokeyStrength;
        CPostEffects::m_smokeyDistance = m_smokeyDistance;
        CPostEffects::m_waterEnable = m_waterEnable;
        CPostEffects::m_VisionFXDayNightBalance = m_VisionFXDayNightBalance;
        CPostEffects::m_bHeatHazeFX = m_bHeatHazeFX;
        CPostEffects::m_bHeatHazeMaskModeTest = m_bHeatHazeMaskModeTest;
        CPostEffects::m_HeatHazeFXHourOfDayStart = m_HeatHazeFXHourOfDayStart;
        CPostEffects::m_HeatHazeFXHourOfDayEnd = m_HeatHazeFXHourOfDayEnd;
        CPostEffects::m_fHeatHazeFXFadeSpeed = m_fHeatHazeFXFadeSpeed;
        CPostEffects::m_fHeatHazeFXInsideBuildingFadeSpeed = m_fHeatHazeFXInsideBuildingFadeSpeed;
        CPostEffects::m_HeatHazeFXType = m_HeatHazeFXType;
        CPostEffects::m_HeatHazeFXTypeLast = m_HeatHazeFXTypeLast;
        CPostEffects::m_HeatHazeFXIntensity = m_HeatHazeFXIntensity;
        CPostEffects::m_HeatHazeFXRandomShift = m_HeatHazeFXRandomShift;
        CPostEffects::m_HeatHazeFXSpeedMin = m_HeatHazeFXSpeedMin;
        CPostEffects::m_HeatHazeFXSpeedMax = m_HeatHazeFXSpeedMax;
        CPostEffects::m_HeatHazeFXScanSizeX = m_HeatHazeFXScanSizeX;
        CPostEffects::m_HeatHazeFXScanSizeY = m_HeatHazeFXScanSizeY;
        CPostEffects::m_HeatHazeFXRenderSizeX = m_HeatHazeFXRenderSizeX;
        CPostEffects::m_HeatHazeFXRenderSizeY = m_HeatHazeFXRenderSizeY;
        CPostEffects::m_bDarknessFilter = m_bDarknessFilter;
        CPostEffects::m_DarknessFilterAlpha = m_DarknessFilterAlpha;
        CPostEffects::m_DarknessFilterAlphaDefault = m_DarknessFilterAlphaDefault;
        CPostEffects::m_DarknessFilterRadiosityIntensityLimit = m_DarknessFilterRadiosityIntensityLimit;
        CPostEffects::m_bCCTV = m_bCCTV;
        CPostEffects::m_CCTVcol = m_CCTVcol;
        CPostEffects::m_bFog = m_bFog;
        CPostEffects::m_bSpeedFX = m_bSpeedFX;
        CPostEffects::m_bSpeedFXTestMode = m_bSpeedFXTestMode;
        CPostEffects::m_SpeedFXAlpha = m_SpeedFXAlpha;
        CPostEffects::m_bSpeedFXUserFlag = m_bSpeedFXUserFlag;
        CPostEffects::m_bSpeedFXUserFlagCurrentFrame = m_bSpeedFXUserFlagCurrentFrame;
        CPostEffects::m_fSpeedFXManualSpeedCurrentFrame = m_fSpeedFXManualSpeedCurrentFrame;
        CPostEffects::m_bInCutscene = m_bInCutscene;
        CPostEffects::m_bNightVision = m_bNightVision;
        CPostEffects::m_NightVisionGrainStrength = m_NightVisionGrainStrength;
        CPostEffects::m_NightVisionMainCol = m_NightVisionMainCol;
        CPostEffects::m_fNightVisionSwitchOnFXTime = m_fNightVisionSwitchOnFXTime;
        CPostEffects::m_fNightVisionSwitchOnFXCount = m_fNightVisionSwitchOnFXCount;
        CPostEffects::m_fInfraredVisionSwitchOnFXCount = m_fInfraredVisionSwitchOnFXCount;
        CPostEffects::m_bInfraredVision = m_bInfraredVision;
        CPostEffects::m_InfraredVisionGrainStrength = m_InfraredVisionGrainStrength;
        CPostEffects::m_fInfraredVisionFilterRadius = m_fInfraredVisionFilterRadius;
        CPostEffects::m_fInfraredVisionHeatObjectCol = m_fInfraredVisionHeatObjectCol;
        CPostEffects::m_InfraredVisionCol = m_InfraredVisionCol;
        CPostEffects::m_InfraredVisionMainCol = m_InfraredVisionMainCol;
        CPostEffects::m_bRadiosity = m_bRadiosity;
        CPostEffects::m_bRadiosityLinearFilter = m_bRadiosityLinearFilter;
        CPostEffects::m_bRadiosityStripCopyMode = m_bRadiosityStripCopyMode;
        CPostEffects::m_RadiosityPixelsX = m_RadiosityPixelsX;
        CPostEffects::m_RadiosityPixelsY = m_RadiosityPixelsY;
        CPostEffects::m_RadiosityFilterPasses = m_RadiosityFilterPasses;
        CPostEffects::m_RadiosityRenderPasses = m_RadiosityRenderPasses;
        CPostEffects::m_RadiosityIntensityLimit = m_RadiosityIntensityLimit;
        CPostEffects::m_RadiosityIntensity = m_RadiosityIntensity;
        CPostEffects::m_RadiosityFilterUCorrection = m_RadiosityFilterUCorrection;
        CPostEffects::m_RadiosityFilterVCorrection = m_RadiosityFilterVCorrection;
        CPostEffects::m_bRadiosityDebug = m_bRadiosityDebug;
        CPostEffects::m_bRadiosityBypassTimeCycleIntensityLimit = m_bRadiosityBypassTimeCycleIntensityLimit;
        CPostEffects::m_bDisableAllPostEffect = m_bDisableAllPostEffect;
        CPostEffects::m_bSavePhotoFromScript = m_bSavePhotoFromScript;
        CPostEffects::m_bGrainEnable = m_bGrainEnable;
        CPostEffects::m_grainStrength = m_grainStrength;
        CPostEffects::m_bHilightEnable = m_bHilightEnable;
        CPostEffects::m_hilightStrength = m_hilightStrength;
        CPostEffects::m_hilightScale = m_hilightScale;
        CPostEffects::m_hilightOffset = m_hilightOffset;
        CPostEffects::m_hilightMblur = m_hilightMblur;
        CPostEffects::m_waterStrength = m_waterStrength;
        CPostEffects::m_xoffset = m_xoffset;
        CPostEffects::m_yoffset = m_yoffset;
        CPostEffects::m_waterSpeed = m_waterSpeed;
        CPostEffects::m_waterFreq = m_waterFreq;
        CPostEffects::m_waterCol = m_waterCol;
        CPostEffects::m_bWaterDepthDarkness = m_bWaterDepthDarkness;
        CPostEffects::m_fWaterFullDarknessDepth = m_fWaterFullDarknessDepth;
        CPostEffects::m_fWaterFXStartUnderWaterness = m_fWaterFXStartUnderWaterness;
        CPostEffects::m_bRainEnable = m_bRainEnable;
        CPostEffects::m_bColorEnable = m_bColorEnable;
        CPostEffects::m_defScreenXPosn = m_defScreenXPosn;
        CPostEffects::m_defScreenYPosn = m_defScreenYPosn;
    }
    else
    {
        m_colour1Multiplier = CPostEffects::m_colour1Multiplier;
        m_colour2Multiplier = CPostEffects::m_colour2Multiplier;
        SCREEN_EXTRA_MULT_CHANGE_RATE = CPostEffects::SCREEN_EXTRA_MULT_CHANGE_RATE;
        SCREEN_EXTRA_MULT_BASE_CAP = CPostEffects::SCREEN_EXTRA_MULT_BASE_CAP;
        SCREEN_EXTRA_MULT_BASE_MULT = CPostEffects::SCREEN_EXTRA_MULT_BASE_MULT;
        m_colourLeftUOffset = CPostEffects::m_colourLeftUOffset;
        m_colourRightUOffset = CPostEffects::m_colourRightUOffset;
        m_colourTopVOffset = CPostEffects::m_colourTopVOffset;
        m_colourBottomVOffset = CPostEffects::m_colourBottomVOffset;
        m_bSeamRemover = CPostEffects::m_bSeamRemover;
        m_bSeamRemoverSeamSearchMode = CPostEffects::m_bSeamRemoverSeamSearchMode;
        m_bSeamRemoverDebugMode = CPostEffects::m_bSeamRemoverDebugMode;
        m_SeamRemoverMode = CPostEffects::m_SeamRemoverMode;
        m_SeamRemoverShiftTopLeft = CPostEffects::m_SeamRemoverShiftTopLeft;
        m_SeamRemoverShiftBottomRight = CPostEffects::m_SeamRemoverShiftBottomRight;
        m_smokeyEnable = CPostEffects::m_smokeyEnable;
        m_smokeyStrength = CPostEffects::m_smokeyStrength;
        m_smokeyDistance = CPostEffects::m_smokeyDistance;
        m_waterEnable = CPostEffects::m_waterEnable;
        m_VisionFXDayNightBalance = CPostEffects::m_VisionFXDayNightBalance;
        m_bHeatHazeFX = CPostEffects::m_bHeatHazeFX;
        m_bHeatHazeMaskModeTest = CPostEffects::m_bHeatHazeMaskModeTest;
        m_HeatHazeFXHourOfDayStart = CPostEffects::m_HeatHazeFXHourOfDayStart;
        m_HeatHazeFXHourOfDayEnd = CPostEffects::m_HeatHazeFXHourOfDayEnd;
        m_fHeatHazeFXFadeSpeed = CPostEffects::m_fHeatHazeFXFadeSpeed;
        m_fHeatHazeFXInsideBuildingFadeSpeed = CPostEffects::m_fHeatHazeFXInsideBuildingFadeSpeed;
        m_HeatHazeFXType = CPostEffects::m_HeatHazeFXType;
        m_HeatHazeFXTypeLast = CPostEffects::m_HeatHazeFXTypeLast;
        m_HeatHazeFXIntensity = CPostEffects::m_HeatHazeFXIntensity;
        m_HeatHazeFXRandomShift = CPostEffects::m_HeatHazeFXRandomShift;
        m_HeatHazeFXSpeedMin = CPostEffects::m_HeatHazeFXSpeedMin;
        m_HeatHazeFXSpeedMax = CPostEffects::m_HeatHazeFXSpeedMax;
        m_HeatHazeFXScanSizeX = CPostEffects::m_HeatHazeFXScanSizeX;
        m_HeatHazeFXScanSizeY = CPostEffects::m_HeatHazeFXScanSizeY;
        m_HeatHazeFXRenderSizeX = CPostEffects::m_HeatHazeFXRenderSizeX;
        m_HeatHazeFXRenderSizeY = CPostEffects::m_HeatHazeFXRenderSizeY;
        m_bDarknessFilter = CPostEffects::m_bDarknessFilter;
        m_DarknessFilterAlpha = CPostEffects::m_DarknessFilterAlpha;
        m_DarknessFilterAlphaDefault = CPostEffects::m_DarknessFilterAlphaDefault;
        m_DarknessFilterRadiosityIntensityLimit = CPostEffects::m_DarknessFilterRadiosityIntensityLimit;
        m_bCCTV = CPostEffects::m_bCCTV;
        m_CCTVcol = CPostEffects::m_CCTVcol;
        m_bFog = CPostEffects::m_bFog;
        m_bSpeedFX = CPostEffects::m_bSpeedFX;
        m_bSpeedFXTestMode = CPostEffects::m_bSpeedFXTestMode;
        m_SpeedFXAlpha = CPostEffects::m_SpeedFXAlpha;
        m_bSpeedFXUserFlag = CPostEffects::m_bSpeedFXUserFlag;
        m_bSpeedFXUserFlagCurrentFrame = CPostEffects::m_bSpeedFXUserFlagCurrentFrame;
        m_fSpeedFXManualSpeedCurrentFrame = CPostEffects::m_fSpeedFXManualSpeedCurrentFrame;
        m_bInCutscene = CPostEffects::m_bInCutscene;
        m_bNightVision = CPostEffects::m_bNightVision;
        m_NightVisionGrainStrength = CPostEffects::m_NightVisionGrainStrength;
        m_NightVisionMainCol = CPostEffects::m_NightVisionMainCol;
        m_fNightVisionSwitchOnFXTime = CPostEffects::m_fNightVisionSwitchOnFXTime;
        m_fNightVisionSwitchOnFXCount = CPostEffects::m_fNightVisionSwitchOnFXCount;
        m_fInfraredVisionSwitchOnFXCount = CPostEffects::m_fInfraredVisionSwitchOnFXCount;
        m_bInfraredVision = CPostEffects::m_bInfraredVision;
        m_InfraredVisionGrainStrength = CPostEffects::m_InfraredVisionGrainStrength;
        m_fInfraredVisionFilterRadius = CPostEffects::m_fInfraredVisionFilterRadius;
        m_fInfraredVisionHeatObjectCol = CPostEffects::m_fInfraredVisionHeatObjectCol;
        m_InfraredVisionCol = CPostEffects::m_InfraredVisionCol;
        m_InfraredVisionMainCol = CPostEffects::m_InfraredVisionMainCol;
        m_bRadiosity = CPostEffects::m_bRadiosity;
        m_bRadiosityLinearFilter = CPostEffects::m_bRadiosityLinearFilter;
        m_bRadiosityStripCopyMode = CPostEffects::m_bRadiosityStripCopyMode;
        m_RadiosityPixelsX = CPostEffects::m_RadiosityPixelsX;
        m_RadiosityPixelsY = CPostEffects::m_RadiosityPixelsY;
        m_RadiosityFilterPasses = CPostEffects::m_RadiosityFilterPasses;
        m_RadiosityRenderPasses = CPostEffects::m_RadiosityRenderPasses;
        m_RadiosityIntensityLimit = CPostEffects::m_RadiosityIntensityLimit;
        m_RadiosityIntensity = CPostEffects::m_RadiosityIntensity;
        m_RadiosityFilterUCorrection = CPostEffects::m_RadiosityFilterUCorrection;
        m_RadiosityFilterVCorrection = CPostEffects::m_RadiosityFilterVCorrection;
        m_bRadiosityDebug = CPostEffects::m_bRadiosityDebug;
        m_bRadiosityBypassTimeCycleIntensityLimit = CPostEffects::m_bRadiosityBypassTimeCycleIntensityLimit;
        m_bDisableAllPostEffect = CPostEffects::m_bDisableAllPostEffect;
        m_bSavePhotoFromScript = CPostEffects::m_bSavePhotoFromScript;
        m_bGrainEnable = CPostEffects::m_bGrainEnable;
        m_grainStrength = CPostEffects::m_grainStrength;
        m_bHilightEnable = CPostEffects::m_bHilightEnable;
        m_hilightStrength = CPostEffects::m_hilightStrength;
        m_hilightScale = CPostEffects::m_hilightScale;
        m_hilightOffset = CPostEffects::m_hilightOffset;
        m_hilightMblur = CPostEffects::m_hilightMblur;
        m_waterStrength = CPostEffects::m_waterStrength;
        m_xoffset = CPostEffects::m_xoffset;
        m_yoffset = CPostEffects::m_yoffset;
        m_waterSpeed = CPostEffects::m_waterSpeed;
        m_waterFreq = CPostEffects::m_waterFreq;
        m_waterCol = CPostEffects::m_waterCol;
        m_bWaterDepthDarkness = CPostEffects::m_bWaterDepthDarkness;
        m_fWaterFullDarknessDepth = CPostEffects::m_fWaterFullDarknessDepth;
        m_fWaterFXStartUnderWaterness = CPostEffects::m_fWaterFXStartUnderWaterness;
        m_bRainEnable = CPostEffects::m_bRainEnable;
        m_bColorEnable = CPostEffects::m_bColorEnable;
        m_defScreenXPosn = CPostEffects::m_defScreenXPosn;
        m_defScreenYPosn = CPostEffects::m_defScreenYPosn;
    }
}
