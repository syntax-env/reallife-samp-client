#include "script.h"
#include "cheat.h"
#include "commands.h"
#include "conversations.h"
#include "entryexits.h"
#include "gamelogic.h"
#include "gangwars.h"
#include "garages.h"
#include "pickups.h"
#include "restart.h"
#include "../Audio/AEPedSpeechAudioEntity.h"
#include "../Audio/AudioEngine.h"
#include "../Core/Camera.h"
#include "../Core/LoadMonitor.h"
#include "../Core/Pad.h"
#include "../Core/Pools.h"
#include "../Core/Stats.h"
#include "../Core/Timer.h"
#include "../Core/Wanted.h"
#include "../Core/World.h"
#include "../Core/player.h"
#include "../FrontEnd/Frontend.h"
#include "../FrontEnd/HID.h"
#include "../FrontEnd/MobileSettings.h"
#include "../FrontEnd/TouchInterface.h"
#include "../FrontEnd/Widget.h"
#include "../FrontEnd/WidgetHelpText.h"
#include "../FrontEnd/WidgetListShop.h"
#include "../FrontEnd/hud.h"
#include "../FrontEnd/menusystem.h"
#include "../Maths/Maths.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Objects/CutsceneObject.h"
#include "../Objects/Object.h"
#include "../Peds/Ped.h"
#include "../Peds/PedAttractor.h"
#include "../Peds/copped.h"
#include "../Peds/PedGroup.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/PlayerPed.h"
#include "../Peds/population.h"
#include "../Renderer/PostEffects.h"
#include "../Renderer/Streaming.h"
#include "../Renderer/font.h"
#include "../Renderer/pointlights.h"
#include "../Renderer/zonecull.h"
#include "../Core/Renderer.h"
#include "../Renderer/specialfx.h"
#include "../Task/TaskBasic.h"
#include "../Task/TaskCarAccessories.h"
#include "../Task/TaskCarUtils.h"
#include "../Task/TaskGangs.h"
#include "../Task/TaskGoTo.h"
#include "../Task/TaskPlayer.h"
#include "../Task/TaskSecondary.h"
#include "../Task/TaskTypes.h"
#include "../Text/messages.h"
#include "../Text/text.h"
#include "../Vehicles/Automobile.h"
#include "../Vehicles/Bike.h"
#include "../Vehicles/Heli.h"
#include "../Vehicles/Planes.h"
#include "../Vehicles/Vehicle.h"
#include "../Vehicles/cargen.h"
#include "../Vehicles/handlingMgr.h"
#include "../Vehicles/train.h"
#include "../Weapons/Weapon.h"
#include "../Weapons/WeaponEffects.h"
#include "../skeleton/skeleton.h"
#include <stdio.h>
#include <string.h>

// Camera.cpp
extern "C" bool gAllowScriptedFixedCameraCollision;
// GameState.cpp
bool SaveGameForPause(eSaveTypes state, char *Scriptname);
extern "C" bool SkipIntroCutscene;
extern "C" int missionReplaySetting;
extern "C" int IsOddJob;
// GenericGameStorage_overlap.cpp
bool IsGameResuming(bool reset);
// cheat.cpp
extern "C" int currentMissionPage;
extern "C" int currentSkipToMissionNumber;
extern "C" int numMissions[6];
extern "C" char missionLabel[6][256][16];

int SkipToMissionNumber = -1;
int SkipToMissionPage;
bool DoMissionSkip;

Int8 CRunningScript::ProcessCommands2500To2599(Int32 CurrCommand)
{
    Bool8 LatestCmpFlagResult;
    CVehicle *pVehicle;
    CPed *pPed;
    CObject *pObject;
    CVector vec;

    UInt8 new_car_colour;

    Int32 iDecisionMakerIndex;

    switch (CurrCommand)
    {
    case COMMAND_SET_PETROL_TANK_WEAKPOINT:
        CollectParameters(2);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);

        pVehicle->m_nVehicleFlags.bPetrolTankIsWeakPoint = ScriptParams[1];
        return 0;
    case COMMAND_IS_CHAR_USING_MAP_ATTRACTOR:
        CollectParameters(1);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);

        UpdateCompareFlag(GetPedAttractorManager()->IsPedRegisteredWithEffect(pPed));
        return 0;
    case COMMAND_SET_ALL_CARS_IN_AREA_VISIBLE:
        return 0;
    case COMMAND_SET_PLAYER_MODEL:
        CollectParameters(2);
        pPed = CWorld::Players[ScriptParams[0]].pPed;
        {
            int32 modelID = ScriptParams[1];

            int32 animGrp = pPed->m_motionAnimGroup;

            pPed->DeleteRwObject();
            pPed->m_nModelIndex = -1;
            pPed->SetModelIndex(modelID);
            pPed->m_motionAnimGroup = (AssocGroupId)animGrp;
        }
        return 0;
    case COMMAND_ARE_SUBTITLES_SWITCHED_ON:
        UpdateCompareFlag(MobileSettings::Get(MS_Subtitles));
        return 0;
    case COMMAND_REMOVE_CHAR_FROM_CAR_MAINTAIN_POSITION:
        CollectParameters(2);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[1]);
        {
            const CVector vStartPos = pPed->GetPosition();
            const int iTargetDoor = CCarEnterExit::ComputeTargetDoorToExit(*pVehicle, *pPed);

            CTaskSimpleCarSetPedOut task(pVehicle, iTargetDoor, false);
            task.ProcessPed(pPed);

            pPed->SetPosition(vStartPos);
        }
        return 0;
    case COMMAND_SET_OBJECT_PROOFS:
        CollectParameters(6);
        pObject = CPools::GetObjectPool().GetAt(ScriptParams[0]);

        pObject->m_nPhysicalFlags.bNotDamagedByBullets = ScriptParams[1];
        pObject->m_nPhysicalFlags.bNotDamagedByFlames = ScriptParams[2];
        pObject->m_nPhysicalFlags.bIgnoresExplosions = ScriptParams[3];

        pObject->m_nPhysicalFlags.bNotDamagedByCollisions = ScriptParams[4];
        pObject->m_nPhysicalFlags.bNotDamagedByMelee = ScriptParams[5];
        return 0;
    case COMMAND_IS_CAR_TOUCHING_CAR:
        CollectParameters(2);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        {
            CVehicle *pVehicle2 = CPools::GetVehiclePool().GetAt(ScriptParams[1]);
            UpdateCompareFlag(pVehicle->GetHasCollidedWith(pVehicle2));
        }
        return 0;
    case COMMAND_DOES_OBJECT_HAVE_THIS_MODEL:
        CollectParameters(2);
        pObject = CPools::GetObjectPool().GetAt(ScriptParams[0]);
        {
            int32 ModelIndex = ScriptParams[1];
            // a negative model is an entry of the script's object names table (UsedObjectArray)
            if (ModelIndex < 0)
            {
                int32 ArrayIndex = -ModelIndex;

                ModelIndex = CTheScripts::UsedObjectArray[ArrayIndex].Index;
            }

            if (pObject->GetModelIndex() == ModelIndex)
                LatestCmpFlagResult = TRUE;
            else
                LatestCmpFlagResult = FALSE;
            UpdateCompareFlag(LatestCmpFlagResult);
        }
        return 0;
    case COMMAND_SET_TRAIN_FORCED_TO_SLOW_DOWN:
        CollectParameters(2);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);

        ((CTrain *)pVehicle)->m_nTrainFlags.bIsForcedToSlowDown = (ScriptParams[1] != 0);
        return 0;
    case COMMAND_IS_VEHICLE_ON_ALL_WHEELS:
        CollectParameters(1);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);

        if (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
        {
            LatestCmpFlagResult = ((CBike *)pVehicle)->nNoOfContactWheels == 4;
        }
        else if (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR)
        {
            LatestCmpFlagResult = ((CAutomobile *)pVehicle)->nNoOfContactWheels == 4;
        }
        else
            LatestCmpFlagResult = FALSE;
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_DOES_PICKUP_EXIST:
        CollectParameters(1);
        if (CPickups::GetActualPickupIndex(ScriptParams[0]) == -1)
            LatestCmpFlagResult = FALSE;
        else
            LatestCmpFlagResult = TRUE;
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_ENABLE_AMBIENT_CRIME:
        CollectParameters(1);
        if (ScriptParams[0])
            g_LoadMonitor.EnableAmbientCrime();
        else
            g_LoadMonitor.DisableAmbientCrime();
        return 0;
    case COMMAND_IS_AMBIENT_CRIME_ENABLED:
        return 0;
    case COMMAND_CLEAR_WANTED_LEVEL_IN_GARAGE:
        FindPlayerWanted(-1)->ClearWantedLevelAndGoOnParole();
        return 0;
    case COMMAND_SET_CHAR_SAY_CONTEXT_IMPORTANT:
        CollectParameters(5);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);

        ScriptParams[0] = pPed->Say(ScriptParams[1], 0, 1.0f, ScriptParams[2], ScriptParams[3], ScriptParams[4]);
        StoreParameters(1);
        return 0;
    case COMMAND_SET_CHAR_SAY_SCRIPT:
        CollectParameters(5);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);

        pPed->SayScript(ScriptParams[1], ScriptParams[2], ScriptParams[3], ScriptParams[4]);
        return 0;
    case COMMAND_FORCE_INTERIOR_LIGHTING_FOR_PLAYER:
        CollectParameters(2);
        pPed = CWorld::Players[ScriptParams[0]].pPed;

        if (ScriptParams[1])
            pPed->GetPlayerData()->m_bForceInteriorLighting = true;
        else
            pPed->GetPlayerData()->m_bForceInteriorLighting = false;
        return 0;
    case COMMAND_DISABLE_2ND_PAD_FOR_DEBUG:
        CollectParameters(1);
        return 0;
    case COMMAND_USE_DETONATOR:
        CWorld::UseDetonator(FindPlayerPed(-1));
        return 0;
    case COMMAND_IS_MONEY_PICKUP_AT_COORDS:
        CollectParameters(3);
        {
            CVector vecDiff;
            vec.x = *(float *)&ScriptParams[0];
            vec.y = *(float *)&ScriptParams[1];
            vec.z = *(float *)&ScriptParams[2];

            Bool8 bPickupFound = FALSE;
            UInt32 PickupIndex = 0;

            while (!bPickupFound && PickupIndex < NUMPICKUPS)
            {
                if (CPickups::aPickUps[PickupIndex].Type == CPickup::PICKUP_MONEY)
                {
                    vecDiff = CPickups::aPickUps[PickupIndex].GetCoors() - vec;

                    if (vecDiff.Magnitude() < 0.5f)
                    {
                        bPickupFound = TRUE;
                    }
                }

                PickupIndex++;
            }
            UpdateCompareFlag(bPickupFound);
        }
        return 0;
    case COMMAND_SET_MENU_COLUMN_WIDTH:
        CollectParameters(3);
        {
            uint16 width = ScriptParams[2];

            width *= HUD_MULT_X;

            CMenuSystem::SetColumnWidth(ScriptParams[0], ScriptParams[1], width);
        }
        return 0;
    case COMMAND_SET_CHAR_CAN_CLIMB_OUT_WATER:
        return 0;
    case COMMAND_MAKE_ROOM_IN_PLAYER_GANG_FOR_MISSION_PEDS:
        CollectParameters(1);
        {
            Int32 PlayerGroup = FindPlayerPed(-1)->GetPlayerData()->m_PlayerGroup;
            Int32 ToBeRemoved = CPedGroups::ms_groups[PlayerGroup].GetGroupMembership()->CountMembersExcludingLeader() -
                                FindPlayerPed(-1)->GetPlayerData()->m_nScriptLimitToGangSize - ScriptParams[0];
            if (ToBeRemoved > 0)
            {
                CPedGroups::ms_groups[PlayerGroup].GetGroupMembership()->RemoveNFollowers(ToBeRemoved);
            }
        }
        return 0;
    case COMMAND_IS_CHAR_GETTING_IN_TO_A_CAR:
        CollectParameters(1);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);

        if (pPed->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER) ||
            pPed->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER))
        {
            if (pPed->GetPedIntelligence()->FindTaskActiveByType(
                    CTaskTypes::TASK_COMPLEX_GO_TO_CAR_DOOR_AND_STAND_STILL) == NULL)
                LatestCmpFlagResult = TRUE;
            else
                LatestCmpFlagResult = FALSE;
        }
        else
            LatestCmpFlagResult = FALSE;
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_SET_UP_SKIP_FOR_SPECIFIC_VEHICLE:
        CollectParameters(5);
        vec.x = *(float *)&ScriptParams[0];
        vec.y = *(float *)&ScriptParams[1];
        vec.z = *(float *)&ScriptParams[2];
        {
            float fTemp = *(float *)&ScriptParams[3];

            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[4]);

            CGameLogic::SetUpSkip(vec, fTemp, false, pVehicle, false);
        }
        return 0;
    case COMMAND_GET_CAR_MODEL_VALUE:
        CollectParameters(1);
        {
            CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(ScriptParams[0]);
            int32 nHandlingIndex = pModelInfo->GetHandlingId();
            tHandlingData *pHandling = mod_HandlingManager.GetPointer(nHandlingIndex);

            ScriptParams[0] = pHandling->nMonetaryValue;
        }
        StoreParameters(1);
        return 0;
    case COMMAND_CREATE_CAR_GENERATOR_WITH_PLATE:
        CollectParameters(12);
        {
            Int32 CarGeneratorIndex;

            float NewX = *(float *)&ScriptParams[0];
            float NewY = *(float *)&ScriptParams[1];
            float NewZ = *(float *)&ScriptParams[2];

            if (NewZ > FIND_GROUND_Z_BELOW)
            {
                NewZ += 0.015f;
            }

            CarGeneratorIndex = CTheCarGenerators::CreateCarGenerator(
                NewX, NewY, NewZ, *(float *)&ScriptParams[3], ScriptParams[4], ScriptParams[5], ScriptParams[6],
                ScriptParams[7], ScriptParams[8], ScriptParams[9], ScriptParams[10], ScriptParams[11], 0, 1);

            Char CustomPlateString[9];

            ReadTextLabelFromScript(CustomPlateString, 9);

            for (int32 loop = 0; loop < 8; loop++)
            {
                if (CustomPlateString[loop] == '_' || CustomPlateString[loop] == 0)
                {
                    CustomPlateString[loop] = ' ';
                }
            }
            CustomPlateString[8] = 0;

            CTheCarGenerators::AddSpecialPlate(CarGeneratorIndex, CustomPlateString);

            ScriptParams[0] = CarGeneratorIndex;
        }
        StoreParameters(1);
        return 0;
    case COMMAND_FIND_TRAIN_DIRECTION:
        CollectParameters(1);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);

        UpdateCompareFlag(((CTrain *)pVehicle)->m_nTrainFlags.bDirection);
        return 0;
    case COMMAND_SET_AIRCRAFT_CARRIER_SAM_SITE:
        CollectParameters(1);
        if (ScriptParams[0])
            CObject::bAircraftCarrierSamSiteDisabled = false;
        else
            CObject::bAircraftCarrierSamSiteDisabled = true;
        return 0;
    case COMMAND_DRAW_LIGHT_WITH_RANGE:
        CollectParameters(7);
        vec.x = *(float *)&ScriptParams[0];
        vec.y = *(float *)&ScriptParams[1];
        vec.z = *(float *)&ScriptParams[2];
        {
            float RedFloat = ScriptParams[3] / 255.0f;
            float GreenFloat = ScriptParams[4] / 255.0f;
            float BlueFloat = ScriptParams[5] / 255.0f;

            float fRange = *(float *)&ScriptParams[6];

            CPointLights::AddLight(CPointLights::PLTYPE_POINTLIGHT, vec, CVector(0.0f, 0.0f, 0.0f), fRange, RedFloat,
                                   GreenFloat, BlueFloat, CPointLights::FOGEFF_OFF, true, NULL);
        }
        return 0;
    case COMMAND_ENABLE_BURGLARY_HOUSES:
        CollectParameters(1);
        CEntryExitManager::EnableBurglaryHouses(ScriptParams[0]);
        return 0;
    case COMMAND_IS_PLAYER_CONTROL_ON:
        CollectParameters(1);
        {
            CPlayerInfo *pPlayer = &CWorld::Players[ScriptParams[0]];

            CPad *pPad = CPad::GetPad(ScriptParams[0]);

            // 0x20: the script's own lock (CPad::DisableControlsScript)
            UpdateCompareFlag(!(pPad->DisablePlayerControls & 0x20));
        }
        return 0;
    case COMMAND_GET_CHAR_AREA_VISIBLE:
        CollectParameters(1);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);

        ScriptParams[0] = pPed->GetAreaCode();
        StoreParameters(1);
        return 0;
    case COMMAND_GIVE_NON_PLAYER_CAR_NITRO:
        CollectParameters(1);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);

        ((CAutomobile *)pVehicle)->NitrousControl(1);
        return 0;
    case COMMAND_PLAYER_PUT_ON_GOGGLES:
        return 0;
    case COMMAND_PLAYER_TAKE_OFF_GOGGLES:
        CollectParameters(2);
        pPed = CWorld::Players[ScriptParams[0]].pPed;

        if (ScriptParams[1])
        {
            if (pPed->IsWearingGoggles())
            {
                if (pPed->GetPedIntelligence()->GetTaskPrimary() == NULL)
                {
                    pPed->GetPedIntelligence()->AddTaskPrimary(new CTaskComplexUseGoggles(), false);
                    if (pPed->GetPlayerData())
                    {
                        pPed->GetPlayerData()->m_bDontAllowWeaponChange = true;
                    }
                }
            }
        }
        else
        {
            pPed->TakeOffGoggles();
        }
        return 0;
    case COMMAND_ALLOW_FIXED_CAMERA_COLLISION:
        CollectParameters(1);
        gAllowScriptedFixedCameraCollision = ScriptParams[0];
        return 0;
    case COMMAND_HAS_CHAR_SPOTTED_CHAR_IN_FRONT:
        CollectParameters(2);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        {
            CPed *pSecondPed = CPools::GetPedPool().GetAt(ScriptParams[1]);

            UpdateCompareFlag(pPed->OurPedCanSeeThisEntity(pSecondPed, false));
        }
        return 0;
    case COMMAND_FORCE_BIG_MESSAGE_AND_COUNTER:
        CollectParameters(1);
        CHud::bScriptForceDisplayWithCounters = ScriptParams[0];
        return 0;
    case COMMAND_SET_VEHICLE_CAMERA_TWEAK:
        CollectParameters(4);
        {
            int32 nModelId = ScriptParams[0];

            float fLen = *(float *)&ScriptParams[1];

            float fHeight = *(float *)&ScriptParams[2];

            float fPitch = *(float *)&ScriptParams[3];

            TheCamera.m_VehicleTweaks[4].Set(nModelId, fLen, fHeight, fPitch);  // the last tweak slot is the script's
        }
        return 0;
    case COMMAND_RESET_VEHICLE_CAMERA_TWEAK:
        TheCamera.m_VehicleTweaks[4].Reset();
        return 0;
    case COMMAND_REPORT_MISSION_AUDIO_EVENT_AT_CHAR:
        CollectParameters(2);
        {
            CPed *pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);

            AudioEngine.ReportMissionAudioEvent(ScriptParams[1], pPed);
        }
        return 0;
    case COMMAND_DOES_DECISION_MAKER_EXIST:
        CollectParameters(1);
        iDecisionMakerIndex = CTheScripts::GetActualScriptThingIndex(ScriptParams[0], 7);
        if (iDecisionMakerIndex >= 0 && iDecisionMakerIndex < CDecisionMakerTypes::MAX_NUM_DECISION_MAKER_TYPES)
            LatestCmpFlagResult = CDecisionMakerTypes::GetDecisionMakerTypes()->m_bIsActive[iDecisionMakerIndex];
        else
            LatestCmpFlagResult = FALSE;
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_GET_RANDOM_TRAIN_IN_SPHERE_NO_SAVE:
        return 0;
    case COMMAND_IGNORE_HEIGHT_DIFFERENCE_FOLLOWING_NODES:
        CollectParameters(2);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);

        pPed->m_nPedFlags.bIgnoreHeightDifferenceFollowingNodes = (ScriptParams[1] != 0);
        return 0;
    case COMMAND_SHUT_ALL_CHARS_UP:
        CollectParameters(1);
        if (ScriptParams[0])
            CAEPedSpeechAudioEntity::DisableAllPedSpeech();
        else
            CAEPedSpeechAudioEntity::EnableAllPedSpeech();
        return 0;
    case COMMAND_SET_CHAR_GET_OUT_UPSIDE_DOWN_CAR:
        CollectParameters(2);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);

        pPed->m_nPedFlags.bGetOutUpsideDownCar = (ScriptParams[1] != 0);
        return 0;
    case COMMAND_REPORT_MISSION_AUDIO_EVENT_AT_CAR:
        CollectParameters(2);
        {
            CVehicle *pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);

            AudioEngine.ReportMissionAudioEvent(ScriptParams[1], pVehicle);
        }
        return 0;
    case COMMAND_DO_WEAPON_STUFF_AT_START_OF_2P_GAME:
        CGameLogic::DoWeaponStuffAtStartOf2PlayerGame(true);
        return 0;
    case COMMAND_SET_MENU_HEADER_ORIENTATION:
        return 0;
    case COMMAND_HAS_GAME_JUST_RETURNED_FROM_FRONTEND:
        if (CPad::GetPad(0)->JustOutOfFrontEnd == true)
            LatestCmpFlagResult = TRUE;
        else
            LatestCmpFlagResult = FALSE;
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_GET_CURRENT_LANGUAGE:
        ScriptParams[0] = FrontEndMenuManager.m_PrefsLanguage;
        // the scripts only know the first five languages: the others read as English
        if (ScriptParams[0] > LANGUAGE_SPANISH)
            ScriptParams[0] = LANGUAGE_ENGLISH;

        StoreParameters(1);
        return 0;
    case COMMAND_IS_OBJECT_INTERSECTING_WORLD:
        CollectParameters(1);
        {
            CObject *pObject = CPools::GetObjectPool().GetAt(ScriptParams[0]);

            UpdateCompareFlag(pObject->TestCollision(false));
        }
        return 0;
    case COMMAND_GET_STRING_WIDTH:
    {
        char TextLabel[10];
        ReadTextLabelFromScript(TextLabel, 8);

        GxtChar *pString = TheText.Get(TextLabel);

        ScriptParams[0] = CFont::GetStringWidth(pString, true, true);
    }
        StoreParameters(1);
        return 0;
    case COMMAND_RESET_VEHICLE_HYDRAULICS:
        CollectParameters(1);
        {
            CVehicle *pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);

            if ((pVehicle->hFlagsLocal & HF_HYDRAULICS_INSTALLED) && pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR)
            {
                ((CAutomobile *)pVehicle)->m_nSuspensionHydraulics = 0;
            }
        }
        return 0;
    case COMMAND_SET_RESPAWN_POINT_FOR_DURATION_OF_MISSION:
        CollectParameters(3);
        {
            CVector vecDiff;
            vec.x = *(float *)&ScriptParams[0];
            vec.y = *(float *)&ScriptParams[1];
            vec.z = *(float *)&ScriptParams[2];

            CRestart::SetRespawnPointForDurationOfMission(vec);
        }
        return 0;
    case COMMAND_IS_THIS_MODEL_A_BIKE:
        return 0;
    case COMMAND_IS_THIS_MODEL_A_CAR:
        CollectParameters(1);
        if (CModelInfo::IsCarModel(ScriptParams[0]))
            LatestCmpFlagResult = TRUE;
        else
            LatestCmpFlagResult = FALSE;
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_SWITCH_ON_GROUND_SEARCHLIGHT:
        CollectParameters(2);
        {
            int32 ActualSearchlightIndex = CTheScripts::GetActualScriptThingIndex(ScriptParams[0], 2);

            if (ActualSearchlightIndex >= 0)
            {
                CTheScripts::ScriptSearchLightArray[ActualSearchlightIndex].bRenderGroundLight = ScriptParams[1];
            }
        }
        return 0;
    case COMMAND_IS_GANG_WAR_FIGHTING_GOING_ON:
        UpdateCompareFlag(CGangWars::GangWarFightingGoingOn());
        return 0;
    case COMMAND_SET_VEHICLE_FIRING_RATE_MULTIPLIER:
        return 0;
    case COMMAND_GET_VEHICLE_FIRING_RATE_MULTIPLIER:
        return 0;
    case COMMAND_IS_NEXT_STATION_ALLOWED:
        CollectParameters(1);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);

        UpdateCompareFlag(CTrain::IsNextStationAllowed((CTrain *)pVehicle));
        return 0;
    case COMMAND_SKIP_TO_NEXT_ALLOWED_STATION:
        CollectParameters(1);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);

        CTrain::SkipToNextAllowedStation((CTrain *)pVehicle);
        return 0;
    case COMMAND_GET_STRING_WIDTH_WITH_NUMBER:
    {
        char TextLabel[10];
        ReadTextLabelFromScript(TextLabel, 8);

        GxtChar *pString = TheText.Get(TextLabel);

        CollectParameters(1);
        int32 nNum = ScriptParams[0];

        GxtChar GxtString[256];
        CMessages::InsertNumberInString(pString, nNum, -1, -1, -1, -1, -1, GxtString);

        CFont::SetFontStyle(
            CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].ScriptTextFontStyle);
        CFont::SetScale(CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].ScriptTextYScale *
                        HUD_MULT_Y * 0.5f);
        ScriptParams[0] = CFont::GetStringWidth(GxtString, true, true);
    }
        StoreParameters(1);
        return 0;
    case COMMAND_SHUT_CHAR_UP_FOR_SCRIPTED_SPEECH:
        CollectParameters(2);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);

        if (ScriptParams[1])
        {
            if (pPed)
            {
                pPed->DisablePedSpeechForScriptSpeech(false);
            }
        }
        else
        {
            if (pPed)
            {
                pPed->EnablePedSpeechForScriptSpeech();
            }
        }
        return 0;
    case COMMAND_ENABLE_DISABLED_ATTACTORS_ON_OBJECT:
        CollectParameters(2);
        pObject = CPools::GetObjectPool().GetAt(ScriptParams[0]);

        pObject->m_nObjectFlags.bEnableDisabledAttractors = ScriptParams[1];
        return 0;
    case COMMAND_LOAD_SCENE_IN_DIRECTION:
        CollectParameters(4);
        {
            CVector vecDiff;
            vec.x = *(float *)&ScriptParams[0];
            vec.y = *(float *)&ScriptParams[1];
            vec.z = *(float *)&ScriptParams[2];

            float fHeading = *(float *)&ScriptParams[3];

            CTimer::Stop();
            CRenderer::RequestObjectsInDirection(vec, fHeading * PI / 180.0f, STRFLAG_LOADSCENE);
            CStreaming::LoadScene(vec);
            CTimer::Update();
        }
        return 0;
    case COMMAND_IS_PLAYER_USING_JETPACK:
        CollectParameters(1);
        pPed = CWorld::Players[ScriptParams[0]].pPed;

        UpdateCompareFlag(pPed->GetPedIntelligence()->GetTaskJetPack() != NULL);
        return 0;
    case COMMAND_BLOCK_VEHICLE_MODEL:
        return 0;
    case COMMAND_CLEAR_THIS_PRINT_BIG_NOW:
        CollectParameters(1);
        {
            uint32 nBigMessageRow = ScriptParams[0];

            CMessages::ClearThisBigPrintNow(nBigMessageRow - 1);
        }
        return 0;
    case COMMAND_HAS_LANGUAGE_CHANGED:
        UpdateCompareFlag(FrontEndMenuManager.HasLanguageChanged());
        return 0;
    case COMMAND_INCREMENT_INT_STAT_NO_MESSAGE:
        CollectParameters(2);
        CStats::IncrementStat(ScriptParams[0], ScriptParams[1]);
        return 0;
    case COMMAND_SET_EXTRA_CAR_COLOURS:
        CollectParameters(3);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);

        pVehicle->m_colour3 = ScriptParams[1];
        pVehicle->m_colour4 = ScriptParams[2];
        return 0;
    case COMMAND_GET_EXTRA_CAR_COLOURS:
        CollectParameters(1);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);

        ScriptParams[0] = pVehicle->m_colour3;
        ScriptParams[1] = pVehicle->m_colour4;
        StoreParameters(2);
        return 0;
    case COMMAND_MANAGE_ALL_POPULATION:
        CPopulation::ManageAllPopulation();
        return 0;
    case COMMAND_SET_NO_RESPRAYS:
        CollectParameters(1);
        CGarages::NoResprays = ScriptParams[0];
        CGarages::AllRespraysCloseOrOpen(!CGarages::NoResprays);
        return 0;
    case COMMAND_HAS_CAR_BEEN_RESPRAYED:
        CollectParameters(1);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);

        if (pVehicle->m_nVehicleFlags.bHasBeenResprayed)
        {
            pVehicle->m_nVehicleFlags.bHasBeenResprayed = false;
            LatestCmpFlagResult = TRUE;
        }
        else
            LatestCmpFlagResult = FALSE;
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_ATTACH_MISSION_AUDIO_TO_CAR:
        CollectParameters(2);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[1]);

        AudioEngine.AttachMissionAudioToPhysical(ScriptParams[0] - 1, pVehicle);
        return 0;
    case COMMAND_SET_HAS_BEEN_OWNED_FOR_CAR_GENERATOR:
        CollectParameters(2);
        {
            CCarGenerator *CurrCarGen = CTheCarGenerators::GetCarGenerator(ScriptParams[0]);

            CurrCarGen->SetPlayerHasAlreadyOwnedCar(ScriptParams[1]);
        }
        return 0;
    case COMMAND_SET_UP_CONVERSATION_NODE_WITH_SCRIPTED_SPEECH:
    {
        char ThisNode[8], YesNode[8], NoNode[8];

        ReadTextLabelFromScript(ThisNode, 8);
        ReadTextLabelFromScript(YesNode, 8);
        ReadTextLabelFromScript(NoNode, 8);

        CollectParameters(3);

        CConversations::SetUpConversationNode(ThisNode, YesNode, NoNode, -ScriptParams[0], -ScriptParams[1],
                                              -ScriptParams[2]);
    }
        return 0;
    case COMMAND_SET_AREA_NAME:
    {
        char ZoneLabel[8];
        ReadTextLabelFromScript(ZoneLabel, 8);

        GxtChar *pZoneName = TheText.Get(ZoneLabel);

        CHud::SetZoneName(pZoneName, true);
    }
        return 0;
    case COMMAND_TASK_PLAY_ANIM_SECONDARY:
        PlayAnimScriptCommand(COMMAND_TASK_PLAY_ANIM_SECONDARY);
        return 0;
    case COMMAND_IS_CHAR_TOUCHING_CHAR:
        CollectParameters(2);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        {
            CPed *pPed2 = CPools::GetPedPool().GetAt(ScriptParams[1]);

            if (pPed->m_nPedFlags.bInVehicle)
                pVehicle = pPed->m_pMyVehicle;
            else
                pVehicle = NULL;

            CVehicle *pVehicle2 = NULL;
            if (pPed2->m_nPedFlags.bInVehicle)
                pVehicle2 = pPed2->m_pMyVehicle;

            if (pVehicle && pVehicle2)
            {
                if (pVehicle->GetHasCollidedWith(pVehicle2))
                    LatestCmpFlagResult = TRUE;
                else
                    LatestCmpFlagResult = pVehicle2->GetHasCollidedWith(pVehicle);
            }
            else if (pVehicle)
                LatestCmpFlagResult = pPed2->GetHasCollidedWith(pVehicle);
            else if (pVehicle2)
                LatestCmpFlagResult = pPed->GetHasCollidedWith(pVehicle2);
            else
                LatestCmpFlagResult = pPed->GetHasCollidedWith(pPed2);
            UpdateCompareFlag(LatestCmpFlagResult);
        }
        return 0;
    case COMMAND_DISABLE_HELI_AUDIO:
        CollectParameters(2);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);

        if (ScriptParams[1])
        {
            pVehicle->m_VehicleAudioEntity.EnableHelicoptor();
        }
        else
        {
            pVehicle->m_VehicleAudioEntity.DisableHelicoptor();
        }
        return 0;
    case COMMAND_TASK_HAND_GESTURE:
        CollectParameters(2);
        {
            const int nPedID = ScriptParams[0];
            pPed = CPools::GetPedPool().GetAt(ScriptParams[1]);

            CTask *pTask = new CTaskComplexSignalAtPed(pPed, -1, false);
            GivePedScriptedTask(nPedID, pTask, COMMAND_TASK_HAND_GESTURE);
        }
        return 0;
    case COMMAND_TAKE_PHOTO:
        CollectParameters(1);
        CWeapon::ms_bTakePhoto = true;
        CWeapon::m_nTakePhotoFrames = 2;

        CPostEffects::m_bSavePhotoFromScript = ScriptParams[0];
        return 0;
    case COMMAND_INCREMENT_FLOAT_STAT_NO_MESSAGE:
        CollectParameters(2);
        {
            const float fInc = *(float *)&ScriptParams[1];

            CStats::IncrementStat(ScriptParams[0], fInc);
        }
        return 0;
    case COMMAND_SET_PLAYER_GROUP_TO_FOLLOW_ALWAYS:
        CollectParameters(2);

        FindPlayerPed(ScriptParams[0])->ForceGroupToAlwaysFollow(ScriptParams[1]);
        return 0;
    case COMMAND_IMPROVE_CAR_BY_CHEATING:
        CollectParameters(2);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);

        pVehicle->m_nVehicleFlags.bUseCarCheats = ScriptParams[1];
        return 0;
    case COMMAND_CHANGE_CAR_COLOUR_FROM_MENU:
        CollectParameters(4);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[1]);

        new_car_colour = CMenuSystem::GetCarColourFromGrid(ScriptParams[0], ScriptParams[3]);
        if (ScriptParams[2] == 1)
        {
            pVehicle->m_colour1 = new_car_colour;
        }
        else
        {
            pVehicle->m_colour2 = new_car_colour;
        }
        return 0;
    case COMMAND_HIGHLIGHT_MENU_ITEM:
        CollectParameters(3);
        {
            int32 nMenuID = ScriptParams[0];
            int32 nItemNum = ScriptParams[1];
            bool8 bHighlight = ScriptParams[2];

            CMenuSystem::HighlightOneItem(nMenuID, nItemNum, bHighlight);
        }
        return 0;
    case COMMAND_SET_DISABLE_MILITARY_ZONES:
        CollectParameters(1);
        CCullZones::bMilitaryZonesDisabled = ScriptParams[0];
        return 0;
    case COMMAND_SET_CAMERA_POSITION_UNFIXED:
        CollectParameters(2);
        {
            float fAlpha = *(float *)&ScriptParams[0];
            float fBeta = *(float *)&ScriptParams[1];

            TheCamera.Cams[TheCamera.ActiveCam].Alpha = fAlpha;
            TheCamera.Cams[TheCamera.ActiveCam].Beta = fBeta;

            if (TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_FOLLOWPED)
            {
                TheCamera.Cams[TheCamera.ActiveCam].Process_FollowPed_SA(FindPlayerPed(-1)->GetPosition(), 0.0f, 0.0f,
                                                                         0.0f, true);
            }
            else if (FindPlayerVehicle(-1, false) &&
                     (TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_CAM_ON_A_STRING ||
                      TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_BEHINDCAR ||
                      TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_BEHINDBOAT))
            {
                TheCamera.Cams[TheCamera.ActiveCam].Process_FollowCar_SA(FindPlayerVehicle(-1, false)->GetPosition(),
                                                                         0.0f, 0.0f, 0.0f, true);
            }
        }
        return 0;
    case COMMAND_SET_RADIO_TO_PLAYERS_FAVOURITE_STATION:
        AudioEngine.RetuneRadio(CStats::FindMostFavoriteRadioStation());
        return 0;
    case COMMAND_SET_DEATH_WEAPONS_PERSIST:
        CollectParameters(2);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);

        pPed->m_nPedFlags.bDeathPickupsPersist = (ScriptParams[1] != 0);
        return 0;
    }
    return -1;
}

Int8 CRunningScript::ProcessCommands2600To2699(Int32 CurrCommand)
{
    Bool8 LatestCmpFlagResult;
    CPed *pPed;
    CVehicle *pVehicle;
    CVector vec;
    CPlayerInfo *pPlayer;
    GxtChar *pString;

    Char TextLabel[10];
    Char TextLabel1[10];
    Char TextLabel2[10];

    Int32 ModelIndex, ArrayIndex;

    float temp_float;

    Char ScriptDebugLog[256];

    switch (CurrCommand)
    {
    case COMMAND_SET_SWIM_SPEED:
        CollectParameters(2);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        {
            float fSpeed = *(float *)&ScriptParams[1];

            if (pPed && pPed->GetPedIntelligence()->GetTaskSwim())
            {
                pPed->GetPedIntelligence()->GetTaskSwim()->SetSwimSpeed(fSpeed);
            }
        }
        return 0;
    case COMMAND_IS_PLAYER_CLIMBING:
        CollectParameters(1);
        pPed = CWorld::Players[ScriptParams[0]].pPed;

        UpdateCompareFlag(pPed->GetPedIntelligence()->GetTaskClimb() != NULL);
        return 0;
    case COMMAND_IS_THIS_HELP_MESSAGE_BEING_DISPLAYED:
    {
        GxtChar TestMessage[400];

        ReadTextLabelFromScript(TextLabel, 8);
        GxtChar *pString = TheText.Get(TextLabel);

        if (CWidgetHelpText *pWidgetHelpText =
                (CWidgetHelpText *)CTouchInterface::GetWidget(CTouchInterface::WIDGET_HELP_TEXT))
        {
            CMessages::GxtStringCopy(TestMessage, pString, 400);

            LatestCmpFlagResult = pWidgetHelpText->IsStringQueued(TestMessage);
        }
        else
            LatestCmpFlagResult = FALSE;
        UpdateCompareFlag(LatestCmpFlagResult);
    }
        return 0;
    case COMMAND_IS_WIDESCREEN_ON_IN_OPTIONS:
        UpdateCompareFlag(FrontEndMenuManager.m_PrefsUseWideScreen);
        return 0;
    case COMMAND_DRAW_SUBTITLES_BEFORE_FADE:
        CollectParameters(1);
        CTheScripts::bDrawSubtitlesBeforeFade = ScriptParams[0];
        return 0;
    case COMMAND_DRAW_ODDJOB_TITLE_BEFORE_FADE:
        CollectParameters(1);
        CTheScripts::bDrawOddJobTitleBeforeFade = ScriptParams[0];
        return 0;
    case COMMAND_TASK_FOLLOW_PATH_NODES_TO_COORD_WITH_RADIUS:
        CollectParameters(7);
        {
            const int iPedID = ScriptParams[0];
            const float x = *(float *)&ScriptParams[1];
            const float y = *(float *)&ScriptParams[2];
            const float z = *(float *)&ScriptParams[3];
            CVector vTarget(x, y, z);
            const int iMoveState = ScriptParams[4];
            int iTime = ScriptParams[5];
            const float fRadius = *(float *)&ScriptParams[6];
            if (iTime == -2)
                iTime = -1;
            else if (iTime == -1)
                iTime = CTaskComplexFollowNodeRoute::ms_iDefaultTime;

            CTask *pTask = new CTaskComplexFollowNodeRoute(
                iMoveState, vTarget, fRadius, CTaskComplexFollowNodeRoute::ms_fSlowDownDistance,
                CTaskComplexFollowNodeRoute::ms_fFollowNodeThresholdHeightChange, true, iTime, true);

            GivePedScriptedTask(iPedID, pTask, COMMAND_TASK_FOLLOW_PATH_NODES_TO_COORD_WITH_RADIUS);
        }
        return 0;
    case COMMAND_SET_PHOTO_CAMERA_EFFECT:
        CollectParameters(1);
        if (ScriptParams[0])
            CTheScripts::bDrawCrossHair = SCRIPT_CROSSHAIR_CAMERA;
        else
            CTheScripts::bDrawCrossHair = SCRIPT_CROSSHAIR_OFF;
        return 0;
    case COMMAND_FIX_CAR:
        CollectParameters(1);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);

        pVehicle->Fix();
        pVehicle->m_nHealth = 1000.0f;
        return 0;
    case COMMAND_SET_PLAYER_GROUP_TO_FOLLOW_NEVER:
        CollectParameters(2);
        FindPlayerPed(ScriptParams[0])->ForceGroupToNeverFollow(ScriptParams[1]);
        return 0;
    case COMMAND_IS_CHAR_ATTACHED_TO_ANY_CAR:
        CollectParameters(1);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);

        UpdateCompareFlag(pPed->m_pAttachToEntity && pPed->m_pAttachToEntity->GetType() == ENTITY_TYPE_VEHICLE);
        return 0;
    case COMMAND_STORE_CAR_CHAR_IS_ATTACHED_TO_NO_SAVE:
        CollectParameters(1);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        {
            int32 nIndex = -1;
            if (pPed->m_pAttachToEntity && pPed->m_pAttachToEntity->GetType() == ENTITY_TYPE_VEHICLE)
            {
                nIndex = CPools::GetVehiclePool().GetIndex((CVehicle *)pPed->m_pAttachToEntity);
            }

            ScriptParams[0] = nIndex;
        }
        StoreParameters(1);
        return 0;
    case COMMAND_SET_UP_SKIP_TO_BE_FINISHED_BY_SCRIPT:
        return 0;
    case COMMAND_SET_UP_SKIP_FOR_VEHICLE_FINISHED_BY_SCRIPT:
        CollectParameters(5);
        vec.x = *(float *)&ScriptParams[0];
        vec.y = *(float *)&ScriptParams[1];
        vec.z = *(float *)&ScriptParams[2];
        {
            float fTemp = *(float *)&ScriptParams[3];

            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[4]);

            CGameLogic::SetUpSkip(vec, fTemp, false, pVehicle, true);
        }
        return 0;
    case COMMAND_IS_SKIP_WAITING_FOR_SCRIPT_TO_FADE_IN:
        UpdateCompareFlag(CGameLogic::IsSkipWaitingForScriptToFadeIn());
        return 0;
    case COMMAND_FORCE_ALL_VEHICLE_LIGHTS_OFF:
        CollectParameters(1);
        CVehicle::ms_forceVehicleLightsOff = ScriptParams[0];
        return 0;
    case COMMAND_SET_RENDER_PLAYER_WEAPON:
        return 0;
    case COMMAND_GET_PLAYER_IN_CAR_CAMERA_MODE:
        ScriptParams[0] = TheCamera.m_nCarZoom;
        StoreParameters(1);
        return 0;
    case COMMAND_IS_LAST_BUILDING_MODEL_SHOT_BY_PLAYER:
        CollectParameters(2);

        pPlayer = &CWorld::Players[ScriptParams[0]];
        ModelIndex = ScriptParams[1];

        if (ModelIndex < 0)
        {
            ArrayIndex = -ModelIndex;

            ModelIndex = CTheScripts::UsedObjectArray[ArrayIndex].Index;
        }

        if (pPlayer->PlayerPedData.m_nModelIndexOfLastBuildingShot == ModelIndex)
            LatestCmpFlagResult = TRUE;
        else
            LatestCmpFlagResult = FALSE;
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_CLEAR_LAST_BUILDING_MODEL_SHOT_BY_PLAYER:
        CollectParameters(1);
        pPlayer = &CWorld::Players[ScriptParams[0]];

        pPlayer->PlayerPedData.m_nModelIndexOfLastBuildingShot = -1;
        return 0;
    case COMMAND_SET_UP_CONVERSATION_END_NODE_WITH_SCRIPTED_SPEECH:
    {
        char ThisNode[8];
        ReadTextLabelFromScript(ThisNode, 8);

        CollectParameters(1);
        CConversations::SetUpConversationNode(ThisNode, NULL, NULL, -ScriptParams[0], 0, 0);
    }
        return 0;
    case COMMAND_ACTIVATE_PIMP_CHEAT:
        CollectParameters(1);
        if (ScriptParams[0])
            CCheat::ActivateCheat(CCheat::PIMP_CHEAT);
        else
            CCheat::ClearCheat(CCheat::PIMP_CHEAT);
        return 0;
    case COMMAND_GET_RANDOM_CHAR_IN_AREA_OFFSET_NO_SAVE:
        CollectParameters(6);
        vec.x = *(float *)&ScriptParams[0];
        vec.y = *(float *)&ScriptParams[1];
        vec.z = *(float *)&ScriptParams[2];
        {
            CVector vec2;
            vec2.x = *(float *)&ScriptParams[3];
            vec2.y = *(float *)&ScriptParams[4];
            vec2.z = *(float *)&ScriptParams[5];

            CVector vecTemp = vec;
            vecTemp -= vec2;
            vec += vec2;

            int32 PedPoolIndex;

            int32 RandomPedIndex = -1;
            CVector CharPos;

            PedPoolIndex = CPools::GetPedPool().GetSize();
            while (PedPoolIndex--)
            {
                pPed = CPools::GetPedPool().GetSlot(PedPoolIndex);
                if (pPed)
                {
                    if (pPed->GetCharCreatedBy() == RANDOM_CHAR && !pPed->m_nFlags.bRemoveFromWorld &&
                        !pPed->m_nPedFlags.bFadeOut && !IsPedDead(pPed) && !pPed->m_nPedFlags.bInVehicle)
                    {
                        if (CPedGroups::GetPedsGroup(pPed) == NULL)
                        {
                            CharPos = pPed->GetPosition();

                            if (CharPos.x >= vecTemp.x && CharPos.x <= vec.x && CharPos.y >= vecTemp.y &&
                                CharPos.y <= vec.y && CharPos.z >= vecTemp.z && CharPos.z <= vec.z)
                            {
                                RandomPedIndex = CPools::GetPedPool().GetIndex(pPed);
                                break;
                            }
                        }
                    }
                }
            }

            ScriptParams[0] = RandomPedIndex;
        }
        StoreParameters(1);
        return 0;
    case COMMAND_SET_SCRIPT_COOP_GAME:
        CollectParameters(1);
        CGameLogic::bScriptCoopGameGoingOn = ScriptParams[0];
        return 0;
    case COMMAND_CREATE_USER_3D_MARKER:
        CollectParameters(4);
        {
            vec.x = *(float *)&ScriptParams[0];
            vec.y = *(float *)&ScriptParams[1];
            vec.z = *(float *)&ScriptParams[2];

            int32 nColID = ScriptParams[3];

            int32 nMarkerIndex = C3dMarkers::User3dMarkerSet(vec.x, vec.y, vec.z, nColID);

            ScriptParams[0] = nMarkerIndex;
        }
        StoreParameters(1);
        return 0;
    case COMMAND_REMOVE_USER_3D_MARKER:
        CollectParameters(1);
        C3dMarkers::User3dMarkerDelete(ScriptParams[0]);
        return 0;
    case COMMAND_REMOVE_ALL_USER_3D_MARKERS:
        return 0;
    case COMMAND_GET_RID_OF_PLAYER_PROSTITUTE:
        CTaskComplexProstituteSolicit::GetRidOfPlayerProstitute();
        return 0;
    case COMMAND_DISPLAY_NON_MINIGAME_HELP_MESSAGES:
        CollectParameters(1);
        CTheScripts::bDisplayNonMiniGameHelpMessages = (ScriptParams[0] != 0);
        return 0;
    case COMMAND_SET_RAILTRACK_RESISTANCE_MULT:
        CollectParameters(1);
        {
            float fMult = *(float *)&ScriptParams[0];

            if (fMult > 0.0f)
            {
                CVehicle::ms_fRailTrackResistance = fMult * CVehicle::ms_fRailTrackResistanceDefault;
            }
            else
            {
                CVehicle::ms_fRailTrackResistance = CVehicle::ms_fRailTrackResistanceDefault;
            }
        }
        return 0;
    case COMMAND_SWITCH_OBJECT_BRAINS:
        CollectParameters(2);

        if (ScriptParams[1])
        {
            CTheScripts::ScriptsForBrains.SwitchAllObjectBrainsWithThisID(ScriptParams[0], true);
        }
        else
        {
            CTheScripts::ScriptsForBrains.SwitchAllObjectBrainsWithThisID(ScriptParams[0], false);
        }
        return 0;
    case COMMAND_FINISH_SETTING_UP_CONVERSATION_NO_SUBTITLES:
        CConversations::DoneSettingUpConversation(true);
        return 0;
    case COMMAND_ALLOW_PAUSE_IN_WIDESCREEN:
        CollectParameters(1);
        FrontEndMenuManager.bPauseWhenInWidescreen = (ScriptParams[0] != 0);
        return 0;
    case COMMAND_IS_XBOX_VERSION:
        UpdateCompareFlag(FALSE);
        return 0;
    case COMMAND_GET_PC_MOUSE_MOVEMENT:
        *(float *)&ScriptParams[0] = CPad::GetPad(0)->GetAmountMouseMoved().x;

        *(float *)&ScriptParams[1] = CPad::GetPad(0)->GetAmountMouseMoved().y;
        StoreParameters(2);
        return 0;
    case COMMAND_IS_PC_USING_JOYPAD:
        UpdateCompareFlag(CHID::GetInputType() == HID_INPUT_TYPE_JOYPAD);
        return 0;
    case COMMAND_IS_MOUSE_USING_VERTICAL_INVERSION:
        UpdateCompareFlag(MousePointerStateHelper.m_bUpAndDownInverted);
        return 0;
    case COMMAND_IS_JAPANESE_VERSION:
        UpdateCompareFlag(FALSE);
        return 0;
    case COMMAND_IS_XBOX_PLAYER2_PRESSING_START:
        UpdateCompareFlag(FALSE);
        return 0;
    case COMMAND_FINISHED_WITH_XBOX_PLAYER2:
        UpdateCompareFlag(FALSE);
        return 0;
    case COMMAND_DO_DEBUG_STUFF:
        static int32 nDebugInt32;
        nDebugInt32++;
        return 0;
    case COMMAND_IS_WIDGET_PRESSED:
        CollectParameters(1);

        UpdateCompareFlag(CTouchInterface::IsTouched((CTouchInterface::WidgetIDs)ScriptParams[0], NULL, 2));
        return 0;
    case COMMAND_IS_WIDGET_RELEASED:
        CollectParameters(1);

        LatestCmpFlagResult = FALSE;
        if (CTouchInterface::IsReleased((CTouchInterface::WidgetIDs)ScriptParams[0], NULL, 2) == true)
        {
            LatestCmpFlagResult = TRUE;
            if (ScriptParams[0] == CTouchInterface::WIDGET_RHYTHM_EXIT)
            {
                CPad::GetPad(0)->bStopRhythmSprites = TRUE;
            }
        }

        if (ScriptParams[0] == CTouchInterface::WIDGET_GANG_REGION)
            LatestCmpFlagResult = FALSE;
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_IS_WIDGET_DOUBLETAPPED:
        CollectParameters(1);

        UpdateCompareFlag(CTouchInterface::IsDoubleTapped((CTouchInterface::WidgetIDs)ScriptParams[0], false, 1));
        return 0;
    case COMMAND_IS_WIDGET_SWIPED:
        CollectParameters(1);

        if (CTouchInterface::IsSwiped((CTouchInterface::WidgetIDs)ScriptParams[0], 1))
            LatestCmpFlagResult = TRUE;
        else
            LatestCmpFlagResult = FALSE;
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_IS_WIDGET_SWIPED_LEFT:
        CollectParameters(1);

        UpdateCompareFlag(CTouchInterface::IsSwipedLeft((CTouchInterface::WidgetIDs)ScriptParams[0], 1));
        return 0;
    case COMMAND_IS_WIDGET_SWIPED_RIGHT:
        CollectParameters(1);

        UpdateCompareFlag(CTouchInterface::IsSwipedRight((CTouchInterface::WidgetIDs)ScriptParams[0], 1));
        return 0;
    case COMMAND_DO_MISSION_SKIP:
        if (DoMissionSkip)
        {
            DoMissionSkip = false;
            LatestCmpFlagResult = TRUE;

            ScriptParams[0] = currentMissionPage;
            ScriptParams[1] = currentSkipToMissionNumber;
        }
        else
        {
            LatestCmpFlagResult = FALSE;
            ScriptParams[0] = 0;
            ScriptParams[1] = 0;
        }
        StoreParameters(2);
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_GET_MISSION_NUM:
    {
        LatestCmpFlagResult = FALSE;
        int nSelectedEntry = -1;
        if (SkipToMissionNumber != -1)
        {
            LatestCmpFlagResult = TRUE;
            nSelectedEntry = SkipToMissionNumber;
            SkipToMissionNumber = -1;
            DoMissionSkip = true;
        }
        ScriptParams[0] = nSelectedEntry;
        StoreParameters(1);
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    }
    case COMMAND_GET_MISSION_PAGE:
        if (SkipToMissionPage != 0)
        {
            LatestCmpFlagResult = TRUE;
            ScriptParams[0] = SkipToMissionPage;
            if (SkipToMissionPage != -2)
                SkipToMissionPage = 0;
        }
        else
        {
            LatestCmpFlagResult = FALSE;
            ScriptParams[0] = 0;
        }
        StoreParameters(1);
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_GET_WIDGET_VALUE:
        CollectParameters(1);
        {
            float fReturn = CTouchInterface::GetWidgetValue((CTouchInterface::WidgetIDs)ScriptParams[0]);

            LatestCmpFlagResult = fReturn > 0.0f;
            UpdateCompareFlag(LatestCmpFlagResult);

            *(float *)&ScriptParams[0] = fReturn;
        }
        StoreParameters(1);
        return 0;
    case COMMAND_GET_WIDGET_VALUE2:
        CollectParameters(1);
        {
            float val0 = 0.0f;
            float val1 = 0.0f;

            CTouchInterface::GetWidgetValue2((CTouchInterface::WidgetIDs)ScriptParams[0], &val0, &val1);

            UpdateCompareFlag(FALSE);

            *(float *)&ScriptParams[0] = val0;
            *(float *)&ScriptParams[1] = val1;
        }
        StoreParameters(2);
        return 0;
    case COMMAND_DISPLAY_TEXT_WIDGET:
        CollectParameters(2);

        ReadTextLabelFromScript(TextLabel, 8);

        // fills the mission skip menu: a first argument of 0 starts page n (the second argument, from 1), anything
        // else adds the label to the current page
        static int currentMissionSlot;
        if (*(float *)&ScriptParams[0] == 0.0f)
        {
            currentMissionSlot = *(float *)&ScriptParams[1];
            currentMissionSlot--;
            numMissions[currentMissionSlot] = 0;
        }
        else
        {
            strncpy(missionLabel[currentMissionSlot][numMissions[currentMissionSlot]], TextLabel, 8);
            numMissions[currentMissionSlot]++;
        }
        return 0;
    case COMMAND_GET_WIDGET_POSITION:
        CollectParameters(1);
        {
            float x, y, xscale, yscale;

            bool fReturn =
                CTouchInterface::GetWidgetPosition((CTouchInterface::WidgetIDs)ScriptParams[0], x, y, xscale, yscale);

            if (fReturn == true)
            {
                *(float *)&ScriptParams[0] = x;
                *(float *)&ScriptParams[1] = y;
                *(float *)&ScriptParams[2] = xscale;
                *(float *)&ScriptParams[3] = yscale;
                StoreParameters(4);
            }
            UpdateCompareFlag(fReturn);
        }
        return 0;
    case COMMAND_SET_WIDGET_VALUE:
    case COMMAND_SET_EQUIPPED_ITEM:
        CollectParameters(2);

        if (CurrCommand == COMMAND_SET_WIDGET_VALUE)
        {
            float val = *(float *)&ScriptParams[1];
            CTouchInterface::SetWidgetValue((CTouchInterface::WidgetIDs)ScriptParams[0], val);
        }
        else
        {
            int val = ScriptParams[1];
            CTouchInterface::SetEquippedItem((CTouchInterface::WidgetIDs)ScriptParams[0], val);
        }
        return 0;
    case COMMAND_SET_SLIDER_RANGE:
        CollectParameters(3);
        {
            float val0 = *(float *)&ScriptParams[1];
            float val1 = *(float *)&ScriptParams[2];

            CTouchInterface::SetSliderRange((CTouchInterface::WidgetIDs)ScriptParams[0], val0, val1);
        }
        return 0;
    case COMMAND_ADD_WIDGET_FLAG:
        CollectParameters(2);
        {
            int flag = ScriptParams[1];
            CTouchInterface::AddWidgetFlag((CTouchInterface::WidgetIDs)ScriptParams[0], flag);
        }
        return 0;
    case COMMAND_REMOVE_WIDGET_FLAG:
        CollectParameters(2);
        {
            int flag = ScriptParams[1];
            CTouchInterface::RemoveWidgetFlag((CTouchInterface::WidgetIDs)ScriptParams[0], flag);
        }
        return 0;
    case COMMAND_ADD_BUTTON_FLAG:
        CollectParameters(2);
        {
            int flag = ScriptParams[1];
            CTouchInterface::AddButtonFlag((CTouchInterface::WidgetIDs)ScriptParams[0], flag);
        }
        return 0;
    case COMMAND_REMOVE_BUTTON_FLAG:
        CollectParameters(2);
        {
            int flag = ScriptParams[1];
            CTouchInterface::RemoveButtonFlag((CTouchInterface::WidgetIDs)ScriptParams[0], flag);
        }
        return 0;
    case COMMAND_IS_TOUCH_ENABLED:
        UpdateCompareFlag(CHID::GetInputType() == HID_INPUT_TYPE_TOUCH);
        return 0;
    case COMMAND_WRITE_LOG:
        for (UInt16 CharLoop = 0; CharLoop < 128; CharLoop++)
        {
            ScriptDebugLog[CharLoop] = CTheScripts::ReadInt8FromScript(PCPointer);
        }
        return 0;
    case COMMAND_IS_FINALBUILD:
        UpdateCompareFlag(!SkipIntroCutscene);
        return 0;
    case COMMAND_WRITE_LOG_INT:
        CollectParameters(3);
        for (UInt16 CharLoop = 0; CharLoop < 128; CharLoop++)
        {
            ScriptDebugLog[CharLoop] = CTheScripts::ReadInt8FromScript(PCPointer);
        }
        return 0;
    case COMMAND_WRITE_LOG_FLOAT:
        CollectParameters(3);
        {
            for (UInt16 CharLoop = 0; CharLoop < 128; CharLoop++)
            {
                ScriptDebugLog[CharLoop] = CTheScripts::ReadInt8FromScript(PCPointer);
            }

            float f1 = *(float *)&ScriptParams[0];
            float f2 = *(float *)&ScriptParams[1];
            float f3 = *(float *)&ScriptParams[2];
        }
        return 0;
    case COMMAND_CREATE_SHOP_WIDGET:
    {
        ReadTextLabelFromScript(TextLabel, 8);

        float offsetX = 100.0f;
        WidgetPosition WidgetPos(100.0f, 250.0f, 100.0f, 150.0f);

        if (strcasecmp(TextLabel, "IE09") == 0)
        {
            WidgetPos.m_fOriginY = 244.0f;
            WidgetPos.m_fScaleY = 150.0f;
            CTouchInterface::CreateShopWidget(TextLabel, NULL, 0, WidgetPos, false);
        }
        else
            CTouchInterface::CreateShopWidget(TextLabel, NULL, 0, WidgetPos, true);
    }
        return 0;
    case COMMAND_ADD_SHOP_ITEM:
    {
        ReadTextLabelFromScript(TextLabel, 8);
        CollectParameters(1);

        CWidgetListShop *pWidgetListShip = (CWidgetListShop *)CTouchInterface::GetWidget(CTouchInterface::WIDGET_SHOP);
        if (pWidgetListShip)
        {
            char szPrice[256];
            sprintf(szPrice, "%d", ScriptParams[0]);
            pWidgetListShip->AddItem(TextLabel, szPrice);
        }
    }
        return 0;
    case COMMAND_DELETE_WIDGET:
        CollectParameters(1);
        CTouchInterface::DeleteWidget((CTouchInterface::WidgetIDs)ScriptParams[0]);
        return 0;
    case COMMAND_PRINT_HELP_FOREVER_CONDITIONAL:
    case COMMAND_PRINT_HELP_FOREVER_CONDITIONAL_TOUCH:
    case COMMAND_PRINT_HELP_FOREVER_CONDITIONAL_HID:
    case COMMAND_PRINT_HELP_FOREVER_CONDITIONAL_TOUCH_CLASSIC:
    case COMMAND_PRINT_HELP_FOREVER_CONDITIONAL_TOUCH_ADAPTED:
    case COMMAND_PRINT_HELP_FOREVER_CONDITIONAL_HID_JOYPAD:
    case COMMAND_PRINT_HELP_FOREVER_CONDITIONAL_HID_KEYBOARD:
    case COMMAND_PRINT_HELP_FOREVER_CONDITIONAL_TOUCH_ANALOG:
    case COMMAND_PRINT_HELP_FOREVER_CONDITIONAL_TOUCH_DIGITAL:
    case COMMAND_PRINT_HELP_FOREVER_CONDITIONAL_TOUCH_FLICK:
        ReadTextLabelFromScript(TextLabel, 8);
        pString = TheText.Get(TextLabel);

        CollectParameters(1);

        switch (CurrCommand)
        {
        case COMMAND_PRINT_HELP_FOREVER_CONDITIONAL_TOUCH:
            if (CHID::GetInputType() != HID_INPUT_TYPE_TOUCH)
                return 0;
            break;
        case COMMAND_PRINT_HELP_FOREVER_CONDITIONAL_HID:
            if (CHID::GetInputType() != HID_INPUT_TYPE_JOYPAD && CHID::GetInputType() != HID_INPUT_TYPE_KEYBOARD)
                return 0;
            break;
        case COMMAND_PRINT_HELP_FOREVER_CONDITIONAL_TOUCH_CLASSIC:
            if (CHID::GetInputType() != HID_INPUT_TYPE_TOUCH ||
                MobileSettings::Get(MS_TouchLayout) != MobileSettings::TL_CLASSIC)
                return 0;
            break;
        case COMMAND_PRINT_HELP_FOREVER_CONDITIONAL_TOUCH_ADAPTED:
            if (CHID::GetInputType() != HID_INPUT_TYPE_TOUCH ||
                MobileSettings::Get(MS_TouchLayout) != MobileSettings::TL_ADAPTED)
                return 0;
            break;
        case COMMAND_PRINT_HELP_FOREVER_CONDITIONAL_HID_JOYPAD:
            if (CHID::GetInputType() != HID_INPUT_TYPE_JOYPAD)
                return 0;
            break;
        case COMMAND_PRINT_HELP_FOREVER_CONDITIONAL_HID_KEYBOARD:
            if (CHID::GetInputType() != HID_INPUT_TYPE_KEYBOARD)
                return 0;
            break;
        case COMMAND_PRINT_HELP_FOREVER_CONDITIONAL_TOUCH_ANALOG:
            if (CHID::GetInputType() != HID_INPUT_TYPE_TOUCH ||
                MobileSettings::Get(MS_SteerType) != MobileSettings::SM_ANALOG)
                return 0;
            break;
        case COMMAND_PRINT_HELP_FOREVER_CONDITIONAL_TOUCH_DIGITAL:
            if (CHID::GetInputType() != HID_INPUT_TYPE_TOUCH ||
                MobileSettings::Get(MS_SteerType) != MobileSettings::SM_DIGITAL)
                return 0;
            break;
        case COMMAND_PRINT_HELP_FOREVER_CONDITIONAL_TOUCH_FLICK:
            if (CHID::GetInputType() != HID_INPUT_TYPE_TOUCH ||
                MobileSettings::Get(MS_SteerType) != MobileSettings::SM_FLICK)
                return 0;
            break;
        }

        if (CTheScripts::bDisplayNonMiniGameHelpMessages || bIsThisAMiniGameScript || !CTheScripts::bMiniGameInProgress)
        {
            CHud::SetHelpMessage(TextLabel, pString, false, true, false, ScriptParams[0]);

            if (CTheScripts::bAddNextMessageToPreviousBriefs)
            {
                CMessages::AddToPreviousBriefArray(TextLabel, pString, -1, -1, -1, -1, -1, -1, NULL);
            }
        }
        CTheScripts::bAddNextMessageToPreviousBriefs = TRUE;
        return 0;
    case COMMAND_PRINT_HELP_CONDITIONAL:
    case COMMAND_PRINT_HELP_CONDITIONAL_TOUCH:
    case COMMAND_PRINT_HELP_CONDITIONAL_HID:
    case COMMAND_PRINT_HELP_CONDITIONAL_TOUCH_CLASSIC:
    case COMMAND_PRINT_HELP_CONDITIONAL_TOUCH_ADAPTED:
    case COMMAND_PRINT_HELP_CONDITIONAL_HID_JOYPAD:
    case COMMAND_PRINT_HELP_CONDITIONAL_HID_KEYBOARD:
    case COMMAND_PRINT_HELP_CONDITIONAL_TOUCH_ANALOG:
        ReadTextLabelFromScript(TextLabel, 8);
        pString = TheText.Get(TextLabel);

        CollectParameters(1);

        switch (CurrCommand)
        {
        case COMMAND_PRINT_HELP_CONDITIONAL_TOUCH:
            if (CHID::GetInputType() != HID_INPUT_TYPE_TOUCH)
                return 0;
            break;
        case COMMAND_PRINT_HELP_CONDITIONAL_HID:
            if (CHID::GetInputType() != HID_INPUT_TYPE_JOYPAD && CHID::GetInputType() != HID_INPUT_TYPE_KEYBOARD)
                return 0;
            break;
        case COMMAND_PRINT_HELP_CONDITIONAL_TOUCH_CLASSIC:
            if (CHID::GetInputType() != HID_INPUT_TYPE_TOUCH ||
                MobileSettings::Get(MS_TouchLayout) != MobileSettings::TL_CLASSIC)
                return 0;
            break;
        case COMMAND_PRINT_HELP_CONDITIONAL_TOUCH_ADAPTED:
            if (CHID::GetInputType() != HID_INPUT_TYPE_TOUCH ||
                MobileSettings::Get(MS_TouchLayout) != MobileSettings::TL_ADAPTED)
                return 0;
            break;
        case COMMAND_PRINT_HELP_CONDITIONAL_HID_JOYPAD:
            if (CHID::GetInputType() != HID_INPUT_TYPE_JOYPAD)
                return 0;
            break;
        case COMMAND_PRINT_HELP_CONDITIONAL_HID_KEYBOARD:
            if (CHID::GetInputType() != HID_INPUT_TYPE_KEYBOARD)
                return 0;
            break;
        case COMMAND_PRINT_HELP_CONDITIONAL_TOUCH_ANALOG:
            if (CHID::GetInputType() != HID_INPUT_TYPE_TOUCH ||
                MobileSettings::Get(MS_SteerType) != MobileSettings::SM_ANALOG)
                return 0;
            break;
        }

        if (CTheScripts::bDisplayNonMiniGameHelpMessages || bIsThisAMiniGameScript || !CTheScripts::bMiniGameInProgress)
        {
            CHud::SetHelpMessage(TextLabel, pString, false, false, false, 0);

            if (CTheScripts::bAddNextMessageToPreviousBriefs)
            {
                CMessages::AddToPreviousBriefArray(TextLabel, pString, -1, -1, -1, -1, -1, -1, NULL);
            }
        }
        CTheScripts::bAddNextMessageToPreviousBriefs = TRUE;
        return 0;
    case COMMAND_SET_WIDGET_TEXTURE:
        CollectParameters(1);
        for (UInt16 CharLoop = 0; CharLoop < 128; CharLoop++)
        {
            ScriptDebugLog[CharLoop] = CTheScripts::ReadInt8FromScript(PCPointer);
        }

        CTouchInterface::SetWidgetTexture((CTouchInterface::WidgetIDs)ScriptParams[0], ScriptDebugLog);
        return 0;
    case COMMAND_CHECKPOINT_SAVE:
        CollectParameters(1);

        if (ScriptParams[0] != 99)
        {
            missionReplaySetting = 1;
            SaveGameForPause(eCheckpointSave, ScriptName);
        }
        return 0;
    case COMMAND_DISPLAY_TEXT_CLAMPED:
        if (CTheScripts::NumberOfIntroTextLinesThisFrame < 96)
        {
            CollectParameters(2);

            ReadTextLabelFromScript(TextLabel, 8);
            pString = TheText.Get(TextLabel);

            float x = *(float *)&ScriptParams[0];
            float y = *(float *)&ScriptParams[1];
            CollectParameters(1);
            float width = *(float *)&ScriptParams[0];
            float height = 1.0f;

            CorrectAspect(x, y, width, height);

            CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].ScriptTextAtX = x / HUD_MULT_X;
            CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].ScriptTextAtY = y / HUD_MULT_Y;

            CFont::SetFontStyle(
                CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].ScriptTextFontStyle);
            CFont::SetScale(CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].ScriptTextYScale *
                            HUD_MULT_Y * 0.5f);
            float fInitialHeight = CFont::GetHeight(false);

            float fLength = CFont::GetStringWidth(TheText.Get(TextLabel), true, false);

            float fAvailableWidth = width;

            if (fLength > fAvailableWidth)
            {
                CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].ScriptTextXScale =
                    fAvailableWidth / fLength *
                    CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].ScriptTextXScale;
                CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].ScriptTextYScale =
                    fAvailableWidth / fLength *
                    CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].ScriptTextYScale;
            }

            CFont::SetScale(CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].ScriptTextYScale *
                            HUD_MULT_Y * 0.5f);
            float fHeightDifference = (fInitialHeight - CFont::GetHeight(false)) * 0.5f;
            CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].ScriptTextAtY +=
                fHeightDifference;

            strncpy(CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].ScriptTextLabel,
                    TextLabel, 8);
            CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].NumberToInsert1 = -1;
            CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].NumberToInsert2 = -1;

            CTheScripts::NumberOfIntroTextLinesThisFrame++;
        }
        return 0;
    case COMMAND_DISPLAY_TEXT_WITH_NUMBER_CLAMPED:
        if (CTheScripts::NumberOfIntroTextLinesThisFrame < 96)
        {
            CollectParameters(2);

            ReadTextLabelFromScript(TextLabel, 8);
            pString = TheText.Get(TextLabel);

            float x = *(float *)&ScriptParams[0];
            float y = *(float *)&ScriptParams[1];
            CollectParameters(2);
            float width = *(float *)&ScriptParams[1], height = 1.0f;

            CorrectAspect(x, y, width, height);

            CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].ScriptTextAtX = x / HUD_MULT_X;
            CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].ScriptTextAtY = y / HUD_MULT_Y;

            strncpy(CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].ScriptTextLabel,
                    TextLabel, 8);
            CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].NumberToInsert1 = ScriptParams[0];
            CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].NumberToInsert2 = -1;

            CFont::SetFontStyle(
                CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].ScriptTextFontStyle);
            CFont::SetScale(CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].ScriptTextYScale *
                            HUD_MULT_Y * 0.5f);
            float fInitialHeight = CFont::GetHeight(false);

            GxtChar TempString[400];
            CMessages::InsertNumberInString(TheText.Get(TextLabel), ScriptParams[0], -1, -1, -1, -1, -1, TempString);
            float fLength = CFont::GetStringWidth(TempString, true, false);

            float fAvailableWidth = width;

            if (fLength > fAvailableWidth)
            {
                CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].ScriptTextXScale =
                    fAvailableWidth / fLength *
                    CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].ScriptTextXScale;
                CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].ScriptTextYScale =
                    fAvailableWidth / fLength *
                    CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].ScriptTextYScale;
            }

            CFont::SetScale(CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].ScriptTextYScale *
                            HUD_MULT_Y * 0.5f);
            float fHeightDifference = (fInitialHeight - CFont::GetHeight(false)) * 0.5f;
            CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].ScriptTextAtY +=
                fHeightDifference;

            CTheScripts::NumberOfIntroTextLinesThisFrame++;
        }
        return 0;
    case COMMAND_AUTO_SAVE:
        SaveGameForPause(eAutoSave, NULL);
        return 0;
    case COMMAND_SET_WIDGET_VALUE3:
        CollectParameters(4);
        {
            float val0 = *(float *)&ScriptParams[1];
            float val1 = *(float *)&ScriptParams[2];
            float val2 = *(float *)&ScriptParams[3];

            CTouchInterface::SetWidgetValue3((CTouchInterface::WidgetIDs)ScriptParams[0], val0, val1, val2);
        }
        return 0;
    case COMMAND_IS_CHECKPOINT_RESUMING:
        CollectParameters(1);
        UpdateCompareFlag(IsGameResuming(ScriptParams[0]));
        return 0;
    case COMMAND_SET_ACTIVE_MENU_ITEM_CAR_MODS:
        CollectParameters(2);
        {
            int8 MenuIndex = ScriptParams[0];
            int8 ItemIndex = ScriptParams[1];

            LatestCmpFlagResult = CMenuSystem::IsCarColourInGrid(MenuIndex, ItemIndex);
            UpdateCompareFlag(LatestCmpFlagResult);

            ItemIndex = CMenuSystem::FindCarColourFromGrid(MenuIndex, ItemIndex);

            CMenuSystem::SetActiveMenuItem(MenuIndex, ItemIndex);
        }
        return 0;
    case COMMAND_HID_IMPLEMENTS:
        CollectParameters(1);
        UpdateCompareFlag(CHID::Implements((HIDMapping)ScriptParams[0]));
        return 0;
    case COMMAND_CHECKPOINT_SAVE_ODDJOB:
        CollectParameters(1);

        if (strcmp(ScriptName, "crane2") || !CTheScripts::IsPlayerOnAMission())
        {
            missionReplaySetting = 0;
            IsOddJob = ScriptParams[0];
            SaveGameForPause(eOddjobSave, ScriptName);
        }
        return 0;
    case COMMAND_SET_WIDGET_VALUE2:
        CollectParameters(3);
        {
            float val0 = *(float *)&ScriptParams[1];
            float val1 = *(float *)&ScriptParams[2];

            CTouchInterface::SetWidgetValue2((CTouchInterface::WidgetIDs)ScriptParams[0], val0, val1);
        }
        return 0;
    case COMMAND_SET_WIDGET_INFO:
        CollectParameters(7);
        {
            float fValue = *(float *)&ScriptParams[6];
            ReadTextLabelFromScript(TextLabel, 8);

            CTouchInterface::SetWidgetInfo((CTouchInterface::WidgetIDs)ScriptParams[0], TextLabel, fValue,
                                           ScriptParams[1], ScriptParams[2], ScriptParams[3], ScriptParams[4],
                                           ScriptParams[5]);
        }
        return 0;
    case COMMAND_SET_WIDGET_INFO2:
        CollectParameters(5);
        ReadTextLabelFromScript(TextLabel, 8);
        ReadTextLabelFromScript(TextLabel1, 8);

        CTouchInterface::SetWidgetInfo2((CTouchInterface::WidgetIDs)ScriptParams[0], ScriptParams[1], ScriptParams[2],
                                        ScriptParams[3], ScriptParams[4], TextLabel, TextLabel1);
        return 0;
    case COMMAND_LOAD_ALL_STREAMING_MODELS:
        CStreaming::LoadAllRequestedModels(false);
        return 0;
    case COMMAND_IS_HID_RELEASED:
        CollectParameters(1);
        UpdateCompareFlag(CHID::IsReleased((HIDMapping)ScriptParams[0]));
        return 0;
    case COMMAND_UNLOCK_ACHIEVEMENT:
        CollectParameters(1);
        return 0;
    case COMMAND_RELEASE_WEAPON_LOCK:
        CWeaponEffects::ClearAllCrosshairs();
        {
            CPlayerPed *pPlayerPed = CWorld::Players[CWorld::PlayerInFocus].pPed;
            pPlayerPed->SetWeaponLockOnTarget(NULL);
        }
        return 0;
    case COMMAND_IS_HID_PRESSED:
        CollectParameters(1);
        UpdateCompareFlag(CHID::IsPressed((HIDMapping)ScriptParams[0], NULL));
        return 0;
    }
    return -1;
}
