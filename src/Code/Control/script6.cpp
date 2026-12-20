#include "script.h"
#include "cheat.h"
#include "gamelogic.h"
#include "pickups.h"
#include "remote.h"
#include "../Animation/CutsceneMgr.h"
#include "../Audio/AudioEngine.h"
#include "../Audio/RadioStations.h"
#include "../Core/Camera.h"
#include "../Core/Debug.h"
#include "../Core/Game.h"
#include "../Core/General.h"
#include "../Core/ModelIndices.h"
#include "../Core/Pad.h"
#include "../Core/Pools.h"
#include "../Core/Stats.h"
#include "../Core/Timer.h"
#include "../Core/World.h"
#include "../Core/fileMgr.h"
#include "../Core/localisation.h"
#include "../Core/player.h"
#include "../FrontEnd/Frontend.h"
#include "../FrontEnd/HID.h"
#include "../ModelInfo/ModelInfo.h"
#include "../Objects/CutsceneObject.h"
#include "../Objects/Object.h"
#include "../Peds/Ped.h"
#include "../Peds/copped.h"
#include "../Peds/PedGeometryAnalyser.h"
#include "../Peds/PedGroup.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/PlayerPed.h"
#include "../Renderer/credits.h"
#include "../Renderer/specialfx.h"
#include "../Task/TaskCarAccessories.h"
#include "../Task/TaskCarUtils.h"
#include "../Task/TaskTypes.h"
#include "../Text/messages.h"
#include "../Text/text.h"
#include "../Vehicles/Automobile.h"
#include "../Vehicles/Bike.h"
#include "../Vehicles/Heli.h"
#include "../Vehicles/Planes.h"
#include "../Vehicles/Vehicle.h"
#include "../skeleton/skeleton.h"
#include <stdio.h>
#include <string.h>
#include "../Core/ModelIds.h"

// defined in GameState.cpp (no header declares it)
extern "C" int missionReplaySetting;

void LoadMissionScript(int scriptIndex)
{
    const char *ScriptName;
    CRunningScript *pNewOne;
    Int32 SeekPosition;

    // with exclusive mission scripts, the script asks for them as 65535 - n (n up to 2); other ids do nothing
    if (CTheScripts::NumberOfExclusiveMissionScripts > 0)
    {
        if (scriptIndex >= 65533)
            scriptIndex = 65535 - scriptIndex;
        else
            return;
    }

    CTimer::Suspend();

    SeekPosition = CTheScripts::MultiScriptArray[scriptIndex].StartOfScriptIndex;

    CFileMgr::ChangeDir("\\");

    CFileMgr::SetDir("");

    if (!CGame::bMissionPackGame)
    {
        // a mission's code goes after the main script's 270000 bytes of ScriptSpace, in the 69000 left
        u_native id = CFileMgr::OpenFile("data\\script\\mainV1.scm", "rb");
        CFileMgr::Seek(id, SeekPosition, 0);
        CFileMgr::ReadBytes(id, (char *)&CTheScripts::ScriptSpace[270000], 69000);
        CFileMgr::CloseFile(id);

        CTheScripts::WipeLocalVariableMemoryForMissionScript();
        pNewOne = CTheScripts::StartNewScript(&CTheScripts::ScriptSpace[270000]);

        pNewOne->IsThisAMissionScript = TRUE;
        pNewOne->ThisMustBeTheOnlyMissionRunning = TRUE;
        pNewOne->BaseAddressOfThisScript = &CTheScripts::ScriptSpace[270000];

        CTheScripts::bAlreadyRunningAMissionScript = TRUE;

        CGameLogic::ClearSkip(false);
    }

    CTimer::Resume();
}

// MiamiViceFlag is unused: San Andreas has no Miami Vice cops
bool CRunningScript::ThisIsAValidRandomCop(uint32 PedModelIndex, Int32 CopFlag, Int32 SwatFlag, Int32 FBIFlag,
                                           Int32 ArmyFlag, Int32 MiamiViceFlag)
{
    // the rural cop, MODEL_CSHER, isn't a random cop
    switch (PedModelIndex)
    {
    case MODEL_LAPD1:
    case MODEL_SFPD1:
    case MODEL_LVPD1:
    case MODEL_LAPDM1:
        if (CopFlag)
            return true;
        break;
    case MODEL_SWAT:
        if (SwatFlag)
            return true;
        break;
    case MODEL_FBI:
        if (FBIFlag)
            return true;
        break;
    case MODEL_ARMY:
        if (ArmyFlag)
            return true;
        break;
    }
    return false;
}

bool CRunningScript::ThisIsAValidRandomPed(uint32 PedType, Int32 CivilianFlag, Int32 GangFlag, Int32 CriminalFlag)
{
    switch (PedType)
    {
    case PEDTYPE_CIVMALE:
    case PEDTYPE_CIVFEMALE:
        if (CivilianFlag)
            return true;
        break;
    case PEDTYPE_GANG1:
    case PEDTYPE_GANG2:
    case PEDTYPE_GANG3:
    case PEDTYPE_GANG4:
    case PEDTYPE_GANG5:
    case PEDTYPE_GANG6:
    case PEDTYPE_GANG7:
    case PEDTYPE_GANG8:
    case PEDTYPE_GANG9:
        if (GangFlag)
            return true;
        break;
    case PEDTYPE_CRIMINAL:
    case PEDTYPE_PROSTITUTE:
        if (CriminalFlag)
            return true;
        break;
    }
    return false;
}

Int8 CRunningScript::ProcessCommands1000To1099(Int32 CurrCommand)
{
    Bool8 LatestCmpFlagResult;
    CPed *pPed;
    CVehicle *pVehicle;
    CObject *pObj;
    CPlayerInfo *pPlayer;
    CVector TempCoors, NewCoors;
    CVector TempVec;
    float MinX, MinY, MinZ;
    float MaxX, MaxY, MaxZ;
    float temp_float;
    float NewX, NewY, NewZ;
    int loop;
    float NewTraction;
    float Distance;
    Int32 IntegerDistance;

    switch (CurrCommand)
    {
    case 1000:  // COMMAND_FLASH_RADAR_BLIP
        return 0;
    case 1002:  // COMMAND_SET_GENERATE_CARS_AROUND_CAMERA
        return 0;
    case 1003:  // COMMAND_CLEAR_SMALL_PRINTS
        CMessages::ClearSmallMessagesOnly();
        return 0;
    case 1005:  // COMMAND_SET_UPSIDEDOWN_CAR_NOT_DAMAGED
        CollectParameters(2);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        if (ScriptParams[1])
            ((CAutomobile *)pVehicle)->m_nAutomobileFlags.bDoesNotGetDamagedUpsideDown = true;
        else
            ((CAutomobile *)pVehicle)->m_nAutomobileFlags.bDoesNotGetDamagedUpsideDown = false;
        return 0;
    case 1006:  // COMMAND_CAN_PLAYER_START_MISSION
        CollectParameters(1);
        pPlayer = &CWorld::Players[ScriptParams[0]];
        UpdateCompareFlag(pPlayer->pPed->CanPlayerStartMission() != FALSE);
        return 0;
    case 1007:  // COMMAND_MAKE_PLAYER_SAFE_FOR_CUTSCENE
        CollectParameters(1);
        pPlayer = &CWorld::Players[ScriptParams[0]];
        CPad::GetPad(ScriptParams[0])->DisableControlsCutscenes();
        pPlayer->MakePlayerSafe(true, 10000.0f);
        CCutsceneMgr::SetProcessingCutscene();
        return 0;
    case 1008:  // COMMAND_USE_TEXT_COMMANDS
        CollectParameters(1);
        if (ScriptParams[0])
            CTheScripts::UseTextCommands = 2;
        else
            CTheScripts::UseTextCommands = 1;
        return 0;
    case 1011:  // COMMAND_GET_CAR_COLOURS
        CollectParameters(1);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        ScriptParams[0] = pVehicle->m_colour1;
        ScriptParams[1] = pVehicle->m_colour2;
        StoreParameters(2);
        return 0;
    case 1012:  // COMMAND_SET_ALL_CARS_CAN_BE_DAMAGED
        CollectParameters(1);
        if (ScriptParams[0])
            CWorld::SetAllCarsCanBeDamaged(true);
        else
        {
            CWorld::SetAllCarsCanBeDamaged(false);
            CWorld::ExtinguishAllCarFiresInArea(FindPlayerCoors(-1), 4000.0f);
        }
        return 0;
    case 1013:  // COMMAND_SET_CAR_CAN_BE_DAMAGED
        CollectParameters(2);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        if (ScriptParams[1])
            pVehicle->SetCanBeDamaged(true);
        else
        {
            pVehicle->ExtinguishCarFire();
            pVehicle->SetCanBeDamaged(false);
        }
        return 0;
    case 1021:  // COMMAND_SET_DRUNK_INPUT_DELAY
        CollectParameters(2);
        CPad::GetPad(ScriptParams[0])->SetDrunkInputDelay(ScriptParams[1]);
        return 0;
    case 1022:  // COMMAND_SET_CHAR_MONEY
        CollectParameters(2);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        pPed->m_MoneyCarried = ScriptParams[1];
        pPed->m_nPedFlags.bMoneyHasBeenGivenByScript = true;
        return 0;
    case 1024:  // COMMAND_GET_OFFSET_FROM_OBJECT_IN_WORLD_COORDS
        CollectParameters(4);
        pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
        TempVec = CVector(*(float *)&ScriptParams[1], *(float *)&ScriptParams[2], *(float *)&ScriptParams[3]);
        TempCoors = Multiply3x3(pObj->GetMatrix(), TempVec);
        TempCoors += pObj->GetPosition();
        *(CVector *)&ScriptParams[0] = TempCoors;
        StoreParameters(3);
        return 0;
    case 1031:  // COMMAND_GET_OFFSET_FROM_CAR_IN_WORLD_COORDS
        CollectParameters(4);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        TempVec = CVector(*(float *)&ScriptParams[1], *(float *)&ScriptParams[2], *(float *)&ScriptParams[3]);
        TempCoors = Multiply3x3(pVehicle->GetMatrix(), TempVec);
        TempCoors += pVehicle->GetPosition();
        *(CVector *)&ScriptParams[0] = TempCoors;
        StoreParameters(3);
        return 0;
    case 1033:  // COMMAND_BLOW_UP_RC_BUGGY
        return 0;
    case 1035:  // COMMAND_IS_FRENCH_GAME
        return 0;
    case 1036:  // COMMAND_IS_GERMAN_GAME
        UpdateCompareFlag(CLocalisation::GermanGame() != FALSE);
        return 0;
    case 1037:  // COMMAND_CLEAR_MISSION_AUDIO
        CollectParameters(1);
        AudioEngine.ClearMissionAudio(ScriptParams[0] - 1);  // the script counts mission audio slots from 1
        return 0;
    case 1044:  // COMMAND_SET_FREE_HEALTH_CARE
        CollectParameters(2);
        pPlayer = &CWorld::Players[ScriptParams[0]];
        pPlayer->bFreeHealthCare = ScriptParams[1] != 0;
        return 0;
    case 1046:  // COMMAND_LOAD_AND_LAUNCH_MISSION
        return 0;
    case 1047:  // COMMAND_LOAD_AND_LAUNCH_MISSION_INTERNAL
    {
        // LoadMissionScript's work, reading from the mission pack's SCR.SCM first when one is running
        CRunningScript *pNewOne;
        Int32 SeekPosition;

        CollectParameters(1);

        if (CTheScripts::NumberOfExclusiveMissionScripts > 0)
        {
            if (ScriptParams[0] < 65533)
                return 0;
            ScriptParams[0] = 65535 - ScriptParams[0];
        }

        CTimer::Suspend();

        SeekPosition = CTheScripts::MultiScriptArray[ScriptParams[0]].StartOfScriptIndex;

        CFileMgr::ChangeDir("\\");

        if (CGame::bMissionPackGame)
        {
            Int32 SizeRead = 0;

            while (SizeRead < 1 && FrontEndMenuManager.CheckMissionPackValidMenu())
            {
                CFileMgr::SetDirMyDocuments();

                sprintf(gString, "MPACK//MPACK%d//SCR.SCM", CGame::bMissionPackGame);
                u_native id = CFileMgr::OpenFile(gString, "rb");

                if (id)
                {
                    CFileMgr::Seek(id, SeekPosition, 0);
                    SizeRead = CFileMgr::ReadBytes(id, (char *)&CTheScripts::ScriptSpace[270000], 69000);
                    CFileMgr::CloseFile(id);
                }
            }

            if (SizeRead >= 1)
            {
                CTheScripts::WipeLocalVariableMemoryForMissionScript();
                pNewOne = CTheScripts::StartNewScript(&CTheScripts::ScriptSpace[270000]);

                pNewOne->IsThisAMissionScript = TRUE;
                pNewOne->ThisMustBeTheOnlyMissionRunning = TRUE;
                pNewOne->BaseAddressOfThisScript = &CTheScripts::ScriptSpace[270000];

                CTheScripts::bAlreadyRunningAMissionScript = TRUE;

                CGameLogic::ClearSkip(false);
            }
        }

        CFileMgr::SetDir("");

        if (!CGame::bMissionPackGame)
        {
            u_native id = CFileMgr::OpenFile("data\\script\\mainV1.scm", "rb");
            CFileMgr::Seek(id, SeekPosition, 0);
            CFileMgr::ReadBytes(id, (char *)&CTheScripts::ScriptSpace[270000], 69000);
            CFileMgr::CloseFile(id);

            CTheScripts::WipeLocalVariableMemoryForMissionScript();
            pNewOne = CTheScripts::StartNewScript(&CTheScripts::ScriptSpace[270000]);

            pNewOne->IsThisAMissionScript = TRUE;
            pNewOne->ThisMustBeTheOnlyMissionRunning = TRUE;
            pNewOne->BaseAddressOfThisScript = &CTheScripts::ScriptSpace[270000];

            CTheScripts::bAlreadyRunningAMissionScript = TRUE;

            CGameLogic::ClearSkip(false);
        }

        CTimer::Resume();

        missionReplaySetting = 0;
        return 0;
    }
    case 1048:  // COMMAND_SET_OBJECT_DRAW_LAST
        CollectParameters(2);
        pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
        if (ScriptParams[1])
            pObj->m_nFlags.bDrawLast = true;
        else
            pObj->m_nFlags.bDrawLast = false;
        return 0;
    case 1050:  // COMMAND_GET_AMMO_IN_CHAR_WEAPON
        CollectParameters(2);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        ScriptParams[0] = 0;
        for (loop = 0; loop < PED_NUM_WEAPON_SLOTS; loop++)
        {
            if (pPed->m_WeaponSlots[loop].m_eWeaponType == ScriptParams[1])
                ScriptParams[0] = pPed->m_WeaponSlots[loop].m_nAmmoTotal;
        }
        StoreParameters(1);
        return 0;
    case 1053:  // COMMAND_SET_NEAR_CLIP
        CollectParameters(1);
        TheCamera.SetNearClipScript(*(float *)&ScriptParams[0]);
        return 0;
    case 1054:  // COMMAND_SET_RADIO_CHANNEL
        CollectParameters(1);
        if (ScriptParams[0] != -1)
        {
            // the script's channels are eRadioStations less one (no police band): the user track player becomes
            // radio off (spelling ours: the DWARF only says the unit names an eRadioStations value)
            if (ScriptParams[0] == RS_MP3 - 1)
                ScriptParams[0] = RS_OFF - 1;
            AudioEngine.RetuneRadio(ScriptParams[0] + 1);
        }
        return 0;
    case 1059:  // COMMAND_SET_CAR_TRACTION
        CollectParameters(2);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        NewTraction = *(float *)&ScriptParams[1];
        if (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR)
            ((CAutomobile *)pVehicle)->m_fExtraTractionMult = NewTraction;
        else
            ((CBike *)pVehicle)->m_fExtraTractionMult = NewTraction;
        return 0;
    case 1060:  // COMMAND_ARE_MEASUREMENTS_IN_METRES
        if (CLocalisation::Metric())
            UpdateCompareFlag(TRUE);
        else
            UpdateCompareFlag(FALSE);
        return 0;
    case 1061:  // COMMAND_CONVERT_METRES_TO_FEET
        CollectParameters(1);
        Distance = *(float *)&ScriptParams[0];
        *(float *)&ScriptParams[0] = Distance / 0.3f;
        StoreParameters(1);
        return 0;
    case 1064:  // COMMAND_SET_CAR_AVOID_LEVEL_TRANSITIONS
        CollectParameters(2);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        if (ScriptParams[1])
            pVehicle->AutoPilot.AvoidLevelTransitions = true;
        else
            pVehicle->AutoPilot.AvoidLevelTransitions = false;
        return 0;
    case 1067:  // COMMAND_CLEAR_AREA_OF_CHARS
        CollectParameters(6);
        MinX = *(float *)&ScriptParams[0];
        MinY = *(float *)&ScriptParams[1];
        MinZ = *(float *)&ScriptParams[2];

        MaxX = *(float *)&ScriptParams[3];
        MaxY = *(float *)&ScriptParams[4];
        MaxZ = *(float *)&ScriptParams[5];

        if (MinX > MaxX)
        {
            temp_float = MinX;
            MinX = MaxX;
            MaxX = temp_float;
        }

        if (MinY > MaxY)
        {
            temp_float = MinY;
            MinY = MaxY;
            MaxY = temp_float;
        }

        if (MinZ > MaxZ)
        {
            temp_float = MinZ;
            MinZ = MaxZ;
            MaxZ = temp_float;
        }

        CWorld::ClearPedsFromArea(MinX, MinY, MinZ, MaxX, MaxY, MaxZ);
        return 0;
    case 1068:  // COMMAND_SET_TOTAL_NUMBER_OF_MISSIONS
        CollectParameters(1);
        CStats::SetStatValue(TOTAL_MISSIONS, ScriptParams[0]);
        return 0;
    case 1069:  // COMMAND_CONVERT_METRES_TO_FEET_INT
        CollectParameters(1);
        IntegerDistance = ScriptParams[0];
        Distance = IntegerDistance / 0.3f;
        ScriptParams[0] = Distance;
        StoreParameters(1);
        return 0;
    case 1070:  // COMMAND_REGISTER_FASTEST_TIME
        CollectParameters(2);
        CStats::RegisterFastestTime(ScriptParams[0], ScriptParams[1]);
        return 0;
    case 1071:  // COMMAND_REGISTER_HIGHEST_SCORE
        return 0;
    case 1072:  // COMMAND_WARP_CHAR_INTO_CAR_AS_PASSENGER
    {
        CollectParameters(3);
        const int iPedID = ScriptParams[0];
        const int iVehicleID = ScriptParams[1];
        pPed = CPools::GetPedPool().GetAt(iPedID);
        pVehicle = CPools::GetVehiclePool().GetAt(iVehicleID);
        int iTargetDoor = 0;
        const int iSeat = ScriptParams[2];
        if (iSeat >= 0)
            iTargetDoor = CCarEnterExit::ComputeTargetDoorToEnterAsPassenger(*pVehicle, iSeat);
        pPed->GetPedIntelligence()->FlushImmediately(false);
        CTaskSimpleCarSetPedInAsPassenger task(pVehicle, iTargetDoor, NULL);
        task.SetIsWarpingPedIntoCar();
        task.ProcessPed(pPed);
        return 0;
    }
    case 1073:  // COMMAND_IS_CAR_PASSENGER_SEAT_FREE
        CollectParameters(2);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        LatestCmpFlagResult = FALSE;
        if (ScriptParams[1] < pVehicle->m_nMaxPassengers)
        {
            if (pVehicle->pPassengers[ScriptParams[1]] == NULL)
                LatestCmpFlagResult = TRUE;
        }
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case 1074:  // COMMAND_GET_CHAR_IN_CAR_PASSENGER_SEAT
        CollectParameters(2);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        ScriptParams[0] = CPools::GetPedPool().GetIndex(pVehicle->pPassengers[ScriptParams[1]]);
        StoreParameters(1);
        return 0;
    case 1075:  // COMMAND_SET_CHAR_IS_CHRIS_CRIMINAL
        CollectParameters(2);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        if (ScriptParams[1])
            pPed->m_nPedFlags.bChrisCriminal = true;
        else
            pPed->m_nPedFlags.bChrisCriminal = false;
        return 0;
    case 1076:  // COMMAND_START_CREDITS
        CCredits::Start();
        return 0;
    case 1077:  // COMMAND_STOP_CREDITS
        CCredits::Stop();
        return 0;
    case 1078:  // COMMAND_ARE_CREDITS_FINISHED
        UpdateCompareFlag(CCredits::AreCreditsDone());
        return 0;
    case 1084:  // COMMAND_SET_MUSIC_DOES_FADE
        CollectParameters(1);
        if (ScriptParams[0])
            TheCamera.SetIgnoreFadingForMusic(false);
        else
            TheCamera.SetIgnoreFadingForMusic(true);
        return 0;
    case 1086:  // COMMAND_SET_PLAYER_HOOKER
        return 0;
    case 1087:  // COMMAND_PLAY_END_OF_GAME_TUNE
        return 0;
    case 1088:  // COMMAND_STOP_END_OF_GAME_TUNE
        return 0;
    case 1089:  // COMMAND_GET_CAR_MODEL
        CollectParameters(1);
        ScriptParams[0] = CPools::GetVehiclePool().GetAt(ScriptParams[0])->GetModelIndex();
        StoreParameters(1);
        return 0;
    case 1093:  // COMMAND_ARE_ANY_CAR_CHEATS_ACTIVATED
        UpdateCompareFlag(CCheat::IsCheatActive(CCheat::STRONGGRIP_CHEAT) ||
                          CCheat::IsCheatActive(CCheat::BACKTOTHEFUTURE_CHEAT) ||
                          CCheat::IsCheatActive(CCheat::FLYINGFISH_CHEAT));
        return 0;
    case 1094:  // COMMAND_SET_CHAR_SUFFERS_CRITICAL_HITS
        CollectParameters(2);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        if (ScriptParams[1])
            pPed->m_nPedFlags.bNoCriticalHits = false;
        else
            pPed->m_nPedFlags.bNoCriticalHits = true;
        return 0;
    case 1096:  // COMMAND_IS_CHAR_SITTING_IN_CAR
        CollectParameters(2);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[1]);
        LatestCmpFlagResult = FALSE;
        if (pPed->m_nPedFlags.bInVehicle)
        {
            if (pPed->m_pMyVehicle == pVehicle)
            {
                CTask *pTask = pPed->GetPedIntelligence()->GetTaskActiveSimplest();
                if (pTask && (pTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_CAR_DRIVE ||
                              pTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_GANG_DRIVEBY))
                    LatestCmpFlagResult = TRUE;
            }
        }
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case 1097:  // COMMAND_IS_CHAR_SITTING_IN_ANY_CAR
        CollectParameters(1);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        LatestCmpFlagResult = FALSE;
        if (pPed->m_nPedFlags.bInVehicle)
        {
            CTask *pTask = pPed->GetPedIntelligence()->GetTaskActiveSimplest();
            if (pTask && (pTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_CAR_DRIVE ||
                          pTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_GANG_DRIVEBY))
                LatestCmpFlagResult = TRUE;
        }
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case 1099:  // COMMAND_IS_CHAR_ON_FOOT
        CollectParameters(1);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        if (!pPed->m_nPedFlags.bInVehicle)
        {
            if (pPed->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER) ==
                    NULL &&
                pPed->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER) == NULL)
                LatestCmpFlagResult = TRUE;
            else
                LatestCmpFlagResult = FALSE;
        }
        else
            LatestCmpFlagResult = FALSE;
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    }
    return -1;
}

Int8 CRunningScript::ProcessCommands1100To1199(Int32 CurrCommand)
{
    Bool8 LatestCmpFlagResult;
    CPed *pPed;
    CVehicle *pVehicle;
    CObject *pObj;
    CPlayerInfo *pPlayer;
    CVector TempCoors;
    CVector TempVec;
    float temp_float;
    float NewX, NewY, NewZ;
    Char FileName[50];
    UInt8 CharLoop;
    GxtChar *pString;
    Char TextLabel[10];
    UInt32 loop;
    float HeadingLimit;
    CRunningScript *pCurrent, *pNextOne;
    float PercentageToStopMoving, PercentageToCatchUp;
    UInt8 NumberOfFollowers;
    CBaseModelInfo *pBaseInfo;
    Bool8 bPickupFound;
    CPad *pPad;
    Int32 *pGlobalVar, *pLocalVar;
    Int32 ActualIndex, PickupIndex;
    float fLowestFlightHeight, fMinHeightAboveTerrain;

    switch (CurrCommand)
    {
    case 1101:  // COMMAND_LOAD_SPLASH_SCREEN
        return 0;
    case 1104:  // COMMAND_SET_JAMES_CAR_ON_PATH_TO_PLAYER
        return 0;
    case 1105:  // COMMAND_LOAD_END_OF_GAME_TUNE
        return 0;
    case 1107:  // COMMAND_SET_OBJECT_ROTATION
        CollectParameters(4);
        pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
        CWorld::Remove(pObj);
        pObj->SetOrientation(*(float *)&ScriptParams[1] * PI / 180.0f, *(float *)&ScriptParams[2] * PI / 180.0f,
                             *(float *)&ScriptParams[3] * PI / 180.0f);
        pObj->UpdateRwMatrix();
        pObj->UpdateRwFrame();
        CWorld::Add(pObj);
        return 0;
    case 1108:  // COMMAND_GET_DEBUG_CAMERA_COORDINATES
        *(float *)&ScriptParams[0] = TheCamera.Cams[2].Source.x;
        *(float *)&ScriptParams[1] = TheCamera.Cams[2].Source.y;
        *(float *)&ScriptParams[2] = TheCamera.Cams[2].Source.z;
        StoreParameters(3);
        return 0;
    case 1111:  // COMMAND_IS_PLAYER_TARGETTING_CHAR
        CollectParameters(2);
        pPlayer = &CWorld::Players[ScriptParams[0]];
        pPed = CPools::GetPedPool().GetAt(ScriptParams[1]);
        LatestCmpFlagResult = FALSE;
        if (pPlayer->pPed->GetWeaponLockOnTarget())
        {
            if (pPlayer->pPed->GetWeaponLockOnTarget()->GetIsTypePed())
            {
                if (pPlayer->pPed->GetWeaponLockOnTarget() == pPed)
                    LatestCmpFlagResult = TRUE;
            }
        }
        if (CHID::GetInputType() == HID_INPUT_TYPE_KEYBOARD &&
            pPlayer->pPed->GetPadFromPlayer()->GetTarget(false) == true)
        {
            if (pPlayer->pPed->m_pMouseLockOnRecruitPed && pPlayer->pPed->m_pMouseLockOnRecruitPed == pPed)
                LatestCmpFlagResult = TRUE;
        }
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case 1112:  // COMMAND_IS_PLAYER_TARGETTING_OBJECT
        CollectParameters(2);
        pPlayer = &CWorld::Players[ScriptParams[0]];
        pObj = CPools::GetObjectPool().GetAt(ScriptParams[1]);
        LatestCmpFlagResult = FALSE;
        if (pPlayer->pPed->GetWeaponLockOnTarget())
        {
            if (pPlayer->pPed->GetWeaponLockOnTarget()->GetIsTypeObject())
            {
                if (pPlayer->pPed->GetWeaponLockOnTarget() == pObj)
                    LatestCmpFlagResult = TRUE;
            }
        }
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case 1113:  // COMMAND_TERMINATE_ALL_SCRIPTS_WITH_THIS_NAME
        ReadTextLabelFromScript(FileName, 8);
        for (CharLoop = 0; CharLoop < 8; CharLoop++)
        {
            if (FileName[CharLoop] >= 'A' && FileName[CharLoop] <= 'Z')
                FileName[CharLoop] = FileName[CharLoop] - 'A' + 'a';
        }
        pCurrent = CTheScripts::pActiveScripts;
        while (pCurrent)
        {
            pNextOne = pCurrent->pNext;
            if (strcmp(pCurrent->ScriptName, FileName) == 0)
            {
                pCurrent->RemoveScriptFromList(&CTheScripts::pActiveScripts);
                pCurrent->AddScriptToList(&CTheScripts::pIdleScripts);
                pCurrent->ShutdownThisScript();
            }
            pCurrent = pNextOne;
        }
        return 0;
    case 1114:  // COMMAND_DISPLAY_TEXT_WITH_NUMBER
        if (CTheScripts::NumberOfIntroTextLinesThisFrame < 96)
        {
            CollectParameters(2);
            ReadTextLabelFromScript(TextLabel, 8);
            pString = TheText.Get(TextLabel);
            {
                float x = *(float *)&ScriptParams[0];
                float y = *(float *)&ScriptParams[1];
                float width = 1.0f, height = 1.0f;

                CorrectAspect(x, y, width, height);

                CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].ScriptTextAtX =
                    x / HUD_MULT_X;
                CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].ScriptTextAtY =
                    y / HUD_MULT_Y;
            }
            CollectParameters(1);

            strncpy(CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].ScriptTextLabel,
                    TextLabel, 8);
            CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].NumberToInsert1 = ScriptParams[0];
            CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].NumberToInsert2 = -1;
            CTheScripts::NumberOfIntroTextLinesThisFrame++;
        }
        return 0;
    case 1115:  // COMMAND_DISPLAY_TEXT_WITH_2_NUMBERS
        if (CTheScripts::NumberOfIntroTextLinesThisFrame < 96)
        {
            CollectParameters(2);
            ReadTextLabelFromScript(TextLabel, 8);
            pString = TheText.Get(TextLabel);
            {
                float x = *(float *)&ScriptParams[0];
                float y = *(float *)&ScriptParams[1];
                float width = 1.0f, height = 1.0f;

                CorrectAspect(x, y, width, height);

                CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].ScriptTextAtX =
                    x / HUD_MULT_X;
                CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].ScriptTextAtY =
                    y / HUD_MULT_Y;
            }
            CollectParameters(2);

            strncpy(CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].ScriptTextLabel,
                    TextLabel, 8);
            CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].NumberToInsert1 = ScriptParams[0];
            CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].NumberToInsert2 = ScriptParams[1];
            CTheScripts::NumberOfIntroTextLinesThisFrame++;
        }
        return 0;
    case 1116:  // COMMAND_FAIL_CURRENT_MISSION
        CTheScripts::FailCurrentMission = 2;
        return 0;
    case 1117:  // COMMAND_GET_CLOSEST_OBJECT_OF_TYPE
        return 0;
    case 1120:  // COMMAND_SET_INTERPOLATION_PARAMETERS
        CollectParameters(2);
        PercentageToStopMoving = *(float *)&ScriptParams[0];
        PercentageToCatchUp = 100.0f - PercentageToStopMoving;
        TheCamera.SetParametersForScriptInterpolation(PercentageToStopMoving, PercentageToCatchUp, ScriptParams[1]);
        return 0;
    case 1123:  // COMMAND_GET_DEBUG_CAMERA_POINT_AT
        TempCoors.x = TheCamera.Cams[2].Source.x + TheCamera.Cams[2].Front.x;
        *(float *)&ScriptParams[0] = TempCoors.x;
        TempCoors.y = TheCamera.Cams[2].Source.y + TheCamera.Cams[2].Front.y;
        *(float *)&ScriptParams[1] = TempCoors.y;
        TempCoors.z = TheCamera.Cams[2].Source.z + TheCamera.Cams[2].Front.z;
        *(float *)&ScriptParams[2] = TempCoors.z;
        StoreParameters(3);
        return 0;
    case 1124:  // COMMAND_ATTACH_CHAR_TO_CAR
        CollectParameters(8);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[1]);
        NewX = *(float *)&ScriptParams[2];
        NewY = *(float *)&ScriptParams[3];
        NewZ = *(float *)&ScriptParams[4];
        HeadingLimit = *(float *)&ScriptParams[6] * PI / 180.0f;
        pPed->AttachPedToEntity(pVehicle, CVector(NewX, NewY, NewZ), ScriptParams[5], HeadingLimit,
                                (eWeaponType)ScriptParams[7]);
        return 0;
    case 1125:  // COMMAND_DETACH_CHAR_FROM_CAR
        CollectParameters(1);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        if (pPed)
        {
            if (pPed->m_pAttachToEntity)
                pPed->DettachPedFromEntity();
        }
        return 0;
    case 1126:  // COMMAND_SET_CAR_STAY_IN_FAST_LANE
        CollectParameters(2);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        if (ScriptParams[1])
            pVehicle->AutoPilot.bAlwaysInFastLane = true;
        else
            pVehicle->AutoPilot.bAlwaysInFastLane = false;
        return 0;
    case 1127:  // COMMAND_CLEAR_CHAR_LAST_WEAPON_DAMAGE
        CollectParameters(1);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        if (pPed)
            pPed->LastDamagedWeaponType = -1;
        return 0;
    case 1128:  // COMMAND_CLEAR_CAR_LAST_WEAPON_DAMAGE
        CollectParameters(1);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        if (pVehicle)
            pVehicle->LastDamagedWeaponType = -1;
        return 0;
    case 1129:  // COMMAND_GET_RANDOM_COP_IN_AREA
        return 0;
    case 1132:  // COMMAND_GET_DRIVER_OF_CAR
        CollectParameters(1);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        if (pVehicle->pDriver)
            ScriptParams[0] = CPools::GetPedPool().GetIndex(pVehicle->pDriver);
        else
            ScriptParams[0] = -1;
        StoreParameters(1);
        return 0;
    case 1133:  // COMMAND_GET_NUMBER_OF_FOLLOWERS
    {
        CollectParameters(1);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        CPedGroup *pPedGroup = CPedGroups::GetPedsGroup(pPed);
        if (pPedGroup && pPedGroup->GetGroupMembership()->IsLeader(pPed) == true)
            NumberOfFollowers = pPedGroup->GetGroupMembership()->CountMembersExcludingLeader();
        else
            NumberOfFollowers = 0;
        ScriptParams[0] = NumberOfFollowers;
        StoreParameters(1);
        return 0;
    }
    case 1134:  // COMMAND_GIVE_REMOTE_CONTROLLED_MODEL_TO_PLAYER
        CollectParameters(6);
        NewX = *(float *)&ScriptParams[1];
        NewY = *(float *)&ScriptParams[2];
        NewZ = *(float *)&ScriptParams[3];
        if (NewZ <= FIND_GROUND_Z_BELOW)
            NewZ = CWorld::FindGroundZForCoord(NewX, NewY);
        CRemote::GivePlayerRemoteControlledCar(NewX, NewY, NewZ, *(float *)&ScriptParams[4] * PI / 180.0f,
                                               ScriptParams[5]);
        return 0;
    case 1136:  // COMMAND_GET_CURRENT_CHAR_WEAPON
        CollectParameters(1);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        ScriptParams[0] = pPed->GetWeapon()->m_eWeaponType;
        StoreParameters(1);
        return 0;
    case 1137:  // COMMAND_LOCATE_CHAR_ANY_MEANS_OBJECT_2D
    case 1138:  // COMMAND_LOCATE_CHAR_ON_FOOT_OBJECT_2D
    case 1139:  // COMMAND_LOCATE_CHAR_IN_CAR_OBJECT_2D
    case 1140:  // COMMAND_LOCATE_CHAR_ANY_MEANS_OBJECT_3D
    case 1141:  // COMMAND_LOCATE_CHAR_ON_FOOT_OBJECT_3D
    case 1142:  // COMMAND_LOCATE_CHAR_IN_CAR_OBJECT_3D
        LocateCharObjectCommand(CurrCommand);
        return 0;
    case 1143:  // COMMAND_SET_CAR_TEMP_ACTION
        CollectParameters(3);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        pVehicle->AutoPilot.TempAction = ScriptParams[1];
        pVehicle->AutoPilot.TempActionFinish = CTimer::GetTimeInMilliseconds() + ScriptParams[2];
        return 0;
    case 1146:  // COMMAND_IS_CHAR_ON_ANY_BIKE
        CollectParameters(1);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        LatestCmpFlagResult = FALSE;
        if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle)
        {
            if (pPed->m_pMyVehicle->GetVehicleAppearance() == APR_BIKE)
                LatestCmpFlagResult = TRUE;
        }
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case 1152:  // COMMAND_CAN_CHAR_SEE_DEAD_CHAR
    {
        ePedType PedType;
        CollectParameters(2);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        PedType = (ePedType)ScriptParams[1];
        const int N = CEntityScanner::MAX_NUM_ENTITIES;
        CEntity **ppNearbyEntities = pPed->GetPedIntelligence()->GetNearbyPeds();
        LatestCmpFlagResult = FALSE;
        for (loop = 0; loop < N; loop++)
        {
            CEntity *pNearbyEntity = ppNearbyEntities[loop];
            if (pNearbyEntity)
            {
                CPed *pNearbyPed = (CPed *)pNearbyEntity;
                if (!pNearbyPed->IsAlive() && CPedGeometryAnalyser::CanPedTargetPed(*pPed, *pNearbyPed, true))
                {
                    LatestCmpFlagResult = TRUE;
                    break;
                }
            }
        }
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    }
    case 1153:  // COMMAND_SET_ENTER_CAR_RANGE_MULTIPLIER
        return 0;
    case 1154:  // COMMAND_SET_THREAT_REACTION_RANGE_MULTIPLIER
        return 0;
    case 1156:  // COMMAND_GET_REMOTE_CONTROLLED_CAR
        CollectParameters(1);
        pPlayer = &CWorld::Players[ScriptParams[0]];
        if (pPlayer->pRemoteVehicle)
            ScriptParams[0] = CPools::GetVehiclePool().GetIndex(pPlayer->pRemoteVehicle);
        else
            ScriptParams[0] = -1;
        StoreParameters(1);
        return 0;
    case 1157:  // COMMAND_IS_PC_VERSION
        UpdateCompareFlag(TRUE);
        return 0;
    case 1160:  // COMMAND_IS_MODEL_AVAILABLE
        CollectParameters(1);
        pBaseInfo = CModelInfo::GetModelInfo(ScriptParams[0]);
        if (pBaseInfo)
            LatestCmpFlagResult = TRUE;
        else
            LatestCmpFlagResult = FALSE;
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case 1161:  // COMMAND_SHUT_CHAR_UP
        CollectParameters(2);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        if (ScriptParams[1])
        {
            if (pPed)
                pPed->DisablePedSpeech(false);
        }
        else
        {
            if (pPed)
                pPed->EnablePedSpeech();
        }
        return 0;
    case 1162:  // COMMAND_SET_ENABLE_RC_DETONATE
        CollectParameters(1);
        if (ScriptParams[0])
            CVehicle::bDisableRemoteDetonation = false;
        else
            CVehicle::bDisableRemoteDetonation = true;
        return 0;
    case 1163:  // COMMAND_SET_CAR_RANDOM_ROUTE_SEED
        CollectParameters(2);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        pVehicle->ForcedRandomSeed = ScriptParams[1];
        return 0;
    case 1164:  // COMMAND_IS_ANY_PICKUP_AT_COORDS
    {
        CVector vecFirst, vecDiff;
        UInt32 PickupIndex;

        CollectParameters(3);
        NewX = *(float *)&ScriptParams[0];
        NewY = *(float *)&ScriptParams[1];
        NewZ = *(float *)&ScriptParams[2];

        vecFirst = CVector(NewX, NewY, NewZ);

        bPickupFound = FALSE;
        for (PickupIndex = 0; PickupIndex < NUMPICKUPS; PickupIndex++)
        {
            if (CPickups::aPickUps[PickupIndex].Type != CPickup::PICKUP_NONE)
            {
                vecDiff = CPickups::aPickUps[PickupIndex].GetCoors() - vecFirst;
                if (vecDiff.Magnitude() < 0.5f)
                {
                    bPickupFound = TRUE;
                    break;
                }
            }
        }
        UpdateCompareFlag(bPickupFound);
        return 0;
    }
    case 1167:  // COMMAND_REMOVE_ALL_CHAR_WEAPONS
        CollectParameters(1);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        pPed->ClearWeapons();
        return 0;
    case 1169:  // COMMAND_HAS_CHAR_GOT_WEAPON
        CollectParameters(2);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        LatestCmpFlagResult = FALSE;
        for (loop = 0; loop < PED_NUM_WEAPON_SLOTS; loop++)
        {
            if (pPed->m_WeaponSlots[loop].m_eWeaponType == ScriptParams[1])
            {
                LatestCmpFlagResult = TRUE;
                break;
            }
        }
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case 1171:  // COMMAND_SET_TANK_DETONATE_CARS
        return 0;
    case 1172:  // COMMAND_GET_POSITION_OF_ANALOGUE_STICKS
        CollectParameters(1);
        pPad = CPad::GetPad(ScriptParams[0]);
        {
            CVector2D vec(0.0f, 0.0f);
            pPad->GetLeftAnalogue(&vec);
            ScriptParams[0] = vec.x;
            ScriptParams[1] = vec.y;
            pPad->GetRightAnalogue(&vec);
            ScriptParams[2] = vec.x;
            ScriptParams[3] = vec.y;
        }
        StoreParameters(4);
        return 0;
    case 1173:  // COMMAND_IS_CAR_ON_FIRE
        CollectParameters(1);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        // on fire: a fire attached, a car's engine damaged past 224 (burning, as in Fire.cpp's >= 225) or health
        // under 250 (where bikes and boats catch fire)
        LatestCmpFlagResult = pVehicle->m_pFire != NULL;
        if (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR)
            LatestCmpFlagResult |= ((CAutomobile *)pVehicle)->Damage.GetEngineStatus() > 224;
        LatestCmpFlagResult |= pVehicle->m_nHealth < VEHICLE_HEALTH_ON_FIRE;
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case 1174:  // COMMAND_IS_CAR_TYRE_BURST
        CollectParameters(2);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        // the script names a car's wheel (0-3) or 4 for any of them
        if (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
        {
            if (ScriptParams[1] == 4)
            {
                LatestCmpFlagResult = FALSE;
                for (loop = 0; loop < 2; loop++)
                {
                    if (((CBike *)pVehicle)->m_nWheelStatus[loop] == DT_WHEEL_BURST)
                        LatestCmpFlagResult = TRUE;
                }
            }
            else
            {
                // a bike has two wheels, front (0) and rear (1): the car's wheels 2 and 3 fold onto them
                if (ScriptParams[1] == 2)
                    ScriptParams[1] = 0;
                else if (ScriptParams[1] == 3)
                    ScriptParams[1] = 1;
                LatestCmpFlagResult = ((CBike *)pVehicle)->m_nWheelStatus[ScriptParams[1]] == DT_WHEEL_BURST;
            }
        }
        else
        {
            if (ScriptParams[1] == 4)
            {
                LatestCmpFlagResult = FALSE;
                for (loop = 0; loop < 4; loop++)
                {
                    if (((CAutomobile *)pVehicle)->Damage.GetWheelStatus(loop) == DT_WHEEL_BURST)
                        LatestCmpFlagResult = TRUE;
                }
            }
            else
                LatestCmpFlagResult =
                    ((CAutomobile *)pVehicle)->Damage.GetWheelStatus(ScriptParams[1]) == DT_WHEEL_BURST;
        }
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case 1180:  // COMMAND_INITIALISE_OBJECT_PATH
        return 0;
    case 1182:  // COMMAND_SET_OBJECT_PATH_SPEED
        return 0;
    case 1183:  // COMMAND_SET_OBJECT_PATH_POSITION
        return 0;
    case 1185:  // COMMAND_CLEAR_OBJECT_PATH
        return 0;
    case 1186:  // COMMAND_HELI_GOTO_COORDS
        CollectParameters(6);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        NewX = *(float *)&ScriptParams[1];
        NewY = *(float *)&ScriptParams[2];
        NewZ = *(float *)&ScriptParams[3];
        fMinHeightAboveTerrain = *(float *)&ScriptParams[4];
        fLowestFlightHeight = *(float *)&ScriptParams[5];
        ((CAutomobile *)pVehicle)->TellHeliToGoToCoors(NewX, NewY, NewZ, fMinHeightAboveTerrain, fLowestFlightHeight);
        return 0;
    case 1187:  // COMMAND_IS_INT_VAR_EQUAL_TO_CONSTANT
        pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
        CollectParameters(1);
        if (*pGlobalVar == ScriptParams[0])
            LatestCmpFlagResult = TRUE;
        else
            LatestCmpFlagResult = FALSE;
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case 1188:  // COMMAND_IS_INT_LVAR_EQUAL_TO_CONSTANT
        pLocalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
        CollectParameters(1);
        if (*pLocalVar == ScriptParams[0])
            LatestCmpFlagResult = TRUE;
        else
            LatestCmpFlagResult = FALSE;
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case 1189:  // COMMAND_GET_DEAD_CHAR_PICKUP_COORDS
        CollectParameters(1);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        pPed->CreateDeadPedPickupCoors(&NewX, &NewY, &NewZ);
        *(float *)&ScriptParams[0] = NewX;
        *(float *)&ScriptParams[1] = NewY;
        *(float *)&ScriptParams[2] = NewZ;
        StoreParameters(3);
        return 0;
    case 1190:  // COMMAND_CREATE_PROTECTION_PICKUP
        CollectParameters(5);
        NewX = *(float *)&ScriptParams[0];
        NewY = *(float *)&ScriptParams[1];
        NewZ = *(float *)&ScriptParams[2];
        if (NewZ <= FIND_GROUND_Z_BELOW)
        {
            NewZ = CWorld::FindGroundZForCoord(NewX, NewY);
            NewZ += 0.5f;
        }
        PickupIndex = CollectNextParameterWithoutIncreasingPC();
        ActualIndex = CPickups::GetActualPickupIndex(PickupIndex);
        ScriptParams[0] =
            CPickups::GenerateNewOne(CVector(NewX, NewY, NewZ), MI_PICKUP_REVENUE, CPickup::PICKUP_ASSET_REVENUE,
                                     ScriptParams[3], ScriptParams[4], false, NULL);
        StoreParameters(1);
        return 0;
    case 1191:  // COMMAND_IS_CHAR_IN_ANY_BOAT
        CollectParameters(1);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        LatestCmpFlagResult = FALSE;
        if (pPed->m_nPedFlags.bInVehicle)
        {
            if (pPed->m_pMyVehicle->GetVehicleAppearance() == APR_BOAT)
                LatestCmpFlagResult = TRUE;
        }
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case 1193:  // COMMAND_IS_CHAR_IN_ANY_HELI
        CollectParameters(1);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        LatestCmpFlagResult = FALSE;
        if (pPed->m_nPedFlags.bInVehicle)
        {
            if (pPed->m_pMyVehicle->GetVehicleAppearance() == APR_HELI)
                LatestCmpFlagResult = TRUE;
        }
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case 1195:  // COMMAND_IS_CHAR_IN_ANY_PLANE
        CollectParameters(1);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        LatestCmpFlagResult = FALSE;
        if (pPed->m_nPedFlags.bInVehicle)
        {
            if (pPed->m_pMyVehicle->GetVehicleAppearance() == APR_PLANE)
                LatestCmpFlagResult = TRUE;
        }
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case 1197:  // COMMAND_IS_CHAR_IN_WATER
        CollectParameters(1);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        LatestCmpFlagResult = FALSE;
        if (pPed)
            LatestCmpFlagResult = pPed->m_nPhysicalFlags.bIsInWater;
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case 1198:  // COMMAND_SET_VAR_INT_TO_CONSTANT
        pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
        CollectParameters(1);
        *pGlobalVar = ScriptParams[0];
        return 0;
    case 1199:  // COMMAND_SET_LVAR_INT_TO_CONSTANT
        pLocalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
        CollectParameters(1);
        *pLocalVar = ScriptParams[0];
        return 0;
    }
    return -1;
}
