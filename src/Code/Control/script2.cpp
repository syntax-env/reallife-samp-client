#include "script.h"
#include "carctrl.h"
#include "pathfind.h"
#include "restart.h"
#include "../Animation/CutsceneMgr.h"
#include "../Audio/AudioEngine.h"
#include "../Core/Camera.h"
#include "../Core/Pad.h"
#include "../Core/Pools.h"
#include "../Core/Timer.h"
#include "../Core/Wanted.h"
#include "../Core/World.h"
#include "../Core/player.h"
#include "../Core/user.h"
#include "../Core/zones.h"
#include "../FrontEnd/Radar.h"
#include "../Maths/Maths.h"
#include "../Objects/CutsceneObject.h"
#include "../Objects/Object.h"
#include "../Peds/CivilianPed.h"
#include "../Peds/EmergencyPed.h"
#include "../Peds/PlayerPed.h"
#include "../Peds/copped.h"
#include "../Peds/population.h"
#include "../Renderer/Shadows.h"
#include "../Renderer/weather.h"
#include "../Task/TaskCarAccessories.h"
#include "../Task/TaskCarUtils.h"
#include "../Text/messages.h"
#include "../Text/text.h"
#include "../Vehicles/Heli.h"
#include "../Vehicles/Planes.h"
#include "../Vehicles/cargen.h"
#include "../Weapons/WeaponInfo.h"
#include <string.h>

Int8 CRunningScript::ProcessCommands300To399(Int32 CurrCommand)
{
    Bool8 LatestCmpFlagResult;
    CVehicle *pVehicle;
    CPed *pPed;
    CVector TempCoors;
    CObject *pObj;
    Char ZoneLabel[10];
    UInt64 FindZoneInt;
    Int32 BlipIndex;
    Int32 ActualIndex;
    float NewX, NewY, NewZ;
    float CosOfRot, SinOfRot;
    float fHeading;
    float NewHeading;

    switch (CurrCommand)
    {
    case 311:  // COMMAND_IS_CAR_MODEL
        CollectParameters(2);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        UpdateCompareFlag(ScriptParams[1] == pVehicle->m_nModelIndex);
        return 0;
    case 331:  // COMMAND_CREATE_CAR_GENERATOR
    {
        Int32 CarGeneratorIndex;

        CollectParameters(12);
        NewZ = *(float *)&ScriptParams[2];
        if (NewZ > FIND_GROUND_Z_BELOW)
            NewZ += 0.015f;
        CarGeneratorIndex = CTheCarGenerators::CreateCarGenerator(
            *(float *)&ScriptParams[0], *(float *)&ScriptParams[1], NewZ, *(float *)&ScriptParams[3], ScriptParams[4],
            ScriptParams[5], ScriptParams[6], ScriptParams[7], ScriptParams[8], ScriptParams[9], ScriptParams[10],
            ScriptParams[11], 0, true);
        ScriptParams[0] = CarGeneratorIndex;
        StoreParameters(1);
        return 0;
    }
    case 332:  // COMMAND_SWITCH_CAR_GENERATOR
    {
        CCarGenerator *CurrCarGen;

        CollectParameters(2);
        CurrCarGen = CTheCarGenerators::GetCarGenerator(ScriptParams[0]);
        if (ScriptParams[1] == 0)
            CurrCarGen->SwitchOff();
        else if (ScriptParams[1] > 100)
            CurrCarGen->SwitchOn();
        else
            CurrCarGen->GenerateNumber(ScriptParams[1]);
        return 0;
    }
    case 334:  // COMMAND_DISPLAY_ONSCREEN_TIMER
    {
        UInt16 VarIndex;

        VarIndex = GetIndexOfGlobalVariable();
        CollectParameters(1);
        if (ScriptParams[0])
            CUserDisplay::OnscnTimer.AddClock(VarIndex, NULL, true);
        else
            CUserDisplay::OnscnTimer.AddClock(VarIndex, NULL, false);
        return 0;
    }
    case 335:  // COMMAND_CLEAR_ONSCREEN_TIMER
    {
        UInt16 VarIndex;

        VarIndex = GetIndexOfGlobalVariable();
        CUserDisplay::OnscnTimer.ClearClock(VarIndex);
        return 0;
    }
    // an empty case (lines 977-1010 are free between 335 and 337): SimplifyCFG drops it and moves the last case (399)
    // into its slot, which gives the original's literal pool order; unconfirmed which value it was
    case 336:  // COMMAND_DISPLAY_ONSCREEN_COUNTER
        break;
    case 337:  // COMMAND_CLEAR_ONSCREEN_COUNTER
    {
        UInt16 VarIndex;

        VarIndex = GetIndexOfGlobalVariable();
        CUserDisplay::OnscnTimer.ClearCounter(VarIndex);
        return 0;
    }
    case 340:  // COMMAND_IS_CHAR_IN_ZONE
        CollectParameters(1);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        ReadTextLabelFromScript(ZoneLabel, 8);
        FindZoneInt = 0;
        strcpy((Char *)&FindZoneInt, ZoneLabel);
        if (pPed->IsPlayer())
        {
        }
        if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle)
            TempCoors = pPed->m_pMyVehicle->GetPosition();
        else
            TempCoors = pPed->GetPosition();
        UpdateCompareFlag(CTheZones::DoesPointLieWithinZoneWithGivenName(&TempCoors, FindZoneInt, ZONE_NAVIGATION) !=
                          FALSE);
        return 0;
    case 344:  // COMMAND_POINT_CAMERA_AT_CAR
        CollectParameters(3);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        if (pVehicle)
            TheCamera.TakeControl(pVehicle, ScriptParams[1], ScriptParams[2], 1);
        return 0;
    case 345:  // COMMAND_POINT_CAMERA_AT_CHAR
        CollectParameters(3);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        if (pPed)
        {
            if (pPed->IsPlayer())
                TheCamera.TakeControl(NULL, ScriptParams[1], ScriptParams[2], 1);
            else
                TheCamera.TakeControl(pPed, ScriptParams[1], ScriptParams[2], 1);
        }
        return 0;
    case 346:  // COMMAND_RESTORE_CAMERA
        TheCamera.Restore();
        return 0;
    case 347:  // COMMAND_SHAKE_PAD
        CollectParameters(3);
        CPad::GetPad(ScriptParams[0])->StartShake(ScriptParams[1], ScriptParams[2], 0);
        return 0;
    case 349:  // COMMAND_SET_TIME_SCALE
        CollectParameters(1);
        CTimer::SetTimeScale(*(float *)&ScriptParams[0]);
        return 0;
    case 351:  // COMMAND_SET_FIXED_CAMERA_POSITION
        CollectParameters(6);
        TheCamera.SetCamPositionForFixedMode(
            CVector(*(float *)&ScriptParams[0], *(float *)&ScriptParams[1], *(float *)&ScriptParams[2]),
            CVector(*(float *)&ScriptParams[3], *(float *)&ScriptParams[4], *(float *)&ScriptParams[5]));
        return 0;
    case 352:  // COMMAND_POINT_CAMERA_AT_POINT
        CollectParameters(4);
        NewX = *(float *)&ScriptParams[0];
        NewY = *(float *)&ScriptParams[1];
        NewZ = *(float *)&ScriptParams[2];
        if (NewZ <= FIND_GROUND_Z_BELOW)
            NewZ = CWorld::FindGroundZForCoord(NewX, NewY);
        TheCamera.TakeControlNoEntity(CVector(NewX, NewY, NewZ), ScriptParams[3], 1);
        return 0;
    case 353:  // COMMAND_ADD_BLIP_FOR_CAR_OLD
        CollectParameters(3);
        // the blip's old index is looked up but not used (also in the other ADD_BLIP commands)
        BlipIndex = CollectNextParameterWithoutIncreasingPC();
        ActualIndex = CRadar::GetActualBlipArrayIndex(BlipIndex);
        ScriptParams[0] = CRadar::SetEntityBlip(BLIPTYPE_CAR, ScriptParams[0], ScriptParams[1],
                                                (eBlipDisplay)ScriptParams[2], ScriptName);
        StoreParameters(1);
        return 0;
    case 354:  // COMMAND_ADD_BLIP_FOR_CHAR_OLD
        return 0;
    case 356:  // COMMAND_REMOVE_BLIP
        CollectParameters(1);
        CRadar::ClearBlip(ScriptParams[0]);
        return 0;
    case 357:  // COMMAND_CHANGE_BLIP_COLOUR
        CollectParameters(2);
        CRadar::ChangeBlipColour(ScriptParams[0], ScriptParams[1]);
        return 0;
    case 358:  // COMMAND_DIM_BLIP
        return 0;
    case 359:  // COMMAND_ADD_BLIP_FOR_COORD_OLD
        CollectParameters(5);
        NewX = *(float *)&ScriptParams[0];
        NewY = *(float *)&ScriptParams[1];
        NewZ = *(float *)&ScriptParams[2];
        if (NewZ <= FIND_GROUND_Z_BELOW)
            NewZ = CWorld::FindGroundZForCoord(NewX, NewY);
        BlipIndex = CollectNextParameterWithoutIncreasingPC();
        ActualIndex = CRadar::GetActualBlipArrayIndex(BlipIndex);
        ScriptParams[0] = CRadar::SetCoordBlip(BLIPTYPE_COORDS, CVector(NewX, NewY, NewZ), ScriptParams[3],
                                               (eBlipDisplay)ScriptParams[4], ScriptName);
        StoreParameters(1);
        return 0;
    case 360:  // COMMAND_CHANGE_BLIP_SCALE
        CollectParameters(2);
        CRadar::ChangeBlipScale(ScriptParams[0], ScriptParams[1]);
        return 0;
    case 361:  // COMMAND_SET_FADING_COLOUR
        CollectParameters(3);
        TheCamera.SetFadeColour(ScriptParams[0], ScriptParams[1], ScriptParams[2]);
        return 0;
    case 362:  // COMMAND_DO_FADE
        CollectParameters(2);
        TheCamera.Fade(ScriptParams[0] / 1000.0f, ScriptParams[1]);
        if (ScriptParams[1] == CCamera::FADE_IN)
        {
            if (IsThisAMissionScript)
                CTheScripts::bScriptHasFadedOut = false;
        }
        else
        {
            if (IsThisAMissionScript)
                CTheScripts::bScriptHasFadedOut = true;
        }
        return 0;
    case 363:  // COMMAND_GET_FADING_STATUS
        UpdateCompareFlag(TheCamera.GetFading() != FALSE);
        return 0;
    case 364:  // COMMAND_ADD_HOSPITAL_RESTART
        CollectParameters(5);
        NewX = *(float *)&ScriptParams[0];
        NewY = *(float *)&ScriptParams[1];
        NewZ = *(float *)&ScriptParams[2];
        NewHeading = *(float *)&ScriptParams[3];
        BlipIndex = ScriptParams[4];
        if (NewZ <= FIND_GROUND_Z_BELOW)
            NewZ = CWorld::FindGroundZForCoord(NewX, NewY);
        CRestart::AddHospitalRestartPoint(CVector(NewX, NewY, NewZ), NewHeading, BlipIndex);
        return 0;
    case 365:  // COMMAND_ADD_POLICE_RESTART
        CollectParameters(5);
        NewX = *(float *)&ScriptParams[0];
        NewY = *(float *)&ScriptParams[1];
        NewZ = *(float *)&ScriptParams[2];
        NewHeading = *(float *)&ScriptParams[3];
        BlipIndex = ScriptParams[4];
        if (NewZ <= FIND_GROUND_Z_BELOW)
            NewZ = CWorld::FindGroundZForCoord(NewX, NewY);
        CRestart::AddPoliceRestartPoint(CVector(NewX, NewY, NewZ), NewHeading, BlipIndex);
        return 0;
    case 366:  // COMMAND_OVERRIDE_NEXT_RESTART
        CollectParameters(4);
        NewX = *(float *)&ScriptParams[0];
        NewY = *(float *)&ScriptParams[1];
        NewZ = *(float *)&ScriptParams[2];
        NewHeading = *(float *)&ScriptParams[3];
        if (NewZ <= FIND_GROUND_Z_BELOW)
            NewZ = CWorld::FindGroundZForCoord(NewX, NewY);
        CRestart::OverrideNextRestart(CVector(NewX, NewY, NewZ), NewHeading);
        return 0;
    case 367:  // COMMAND_DRAW_SHADOW
        CollectParameters(10);
        TempCoors.x = *(float *)&ScriptParams[1];
        TempCoors.y = *(float *)&ScriptParams[2];
        TempCoors.z = *(float *)&ScriptParams[3];

        if (*(float *)&ScriptParams[4] == 0.0f)
        {
            CosOfRot = *(float *)&ScriptParams[5];
            SinOfRot = 0.0f;
        }
        else
        {
            CosOfRot = CMaths::Cos(*(float *)&ScriptParams[4]);
            SinOfRot = CMaths::Sin(*(float *)&ScriptParams[4]);
            CosOfRot = CosOfRot * *(float *)&ScriptParams[5];
            SinOfRot = SinOfRot * *(float *)&ScriptParams[5];
        }
        CShadows::StoreShadowToBeRendered(ScriptParams[0], &TempCoors, -SinOfRot, CosOfRot, CosOfRot, SinOfRot,
                                          ScriptParams[6], ScriptParams[7], ScriptParams[8], ScriptParams[9]);
        return 0;
    case 370:  // COMMAND_GET_CHAR_HEADING
        CollectParameters(1);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        if (pPed->m_nPedFlags.bInVehicle)
            pVehicle = pPed->m_pMyVehicle;
        else
            pVehicle = NULL;
        if (pVehicle)
            fHeading = pVehicle->GetHeading();
        else
            fHeading = pPed->GetHeading();
        fHeading = fHeading * 180.0f / PI;
        if (fHeading < 0.0f)
            fHeading += 360.0f;
        if (fHeading > 360.0f)
            fHeading -= 360.0f;
        *(float *)&ScriptParams[0] = fHeading;
        StoreParameters(1);
        return 0;
    case 371:  // COMMAND_SET_CHAR_HEADING
        CollectParameters(2);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        NewHeading = *(float *)&ScriptParams[1];
        if (NewHeading < 0.0f)
            NewHeading += 360.0f;
        if (NewHeading > 360.0f)
            NewHeading -= 360.0f;
        if (pPed->m_nPedFlags.bInVehicle)
            pVehicle = pPed->m_pMyVehicle;
        else
            pVehicle = NULL;
        if (!pVehicle)
        {
            pPed->m_fCurrentHeading = NewHeading * PI / 180.0f;
            pPed->m_fDesiredHeading = NewHeading * PI / 180.0f;
            pPed->SetHeading(NewHeading * PI / 180.0f);
            pPed->UpdateRwMatrix();
        }
        return 0;
    case 372:  // COMMAND_GET_CAR_HEADING
        CollectParameters(1);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        fHeading = pVehicle->GetHeading();
        fHeading = fHeading * 180.0f / PI;
        if (fHeading < 0.0f)
            fHeading += 360.0f;
        if (fHeading > 360.0f)
            fHeading -= 360.0f;
        *(float *)&ScriptParams[0] = fHeading;
        StoreParameters(1);
        return 0;
    case 373:  // COMMAND_SET_CAR_HEADING
        CollectParameters(2);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        NewHeading = *(float *)&ScriptParams[1];
        if (NewHeading < 0.0f)
            NewHeading += 360.0f;
        if (NewHeading > 360.0f)
            NewHeading -= 360.0f;
        pVehicle->SetHeading(NewHeading * PI / 180.0f);
        pVehicle->UpdateRwMatrix();
        return 0;
    case 374:  // COMMAND_GET_OBJECT_HEADING
        CollectParameters(1);
        pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
        fHeading = pObj->GetHeading();
        fHeading = fHeading * 180.0f / PI;
        if (fHeading < 0.0f)
            fHeading += 360.0f;
        if (fHeading > 360.0f)
            fHeading -= 360.0f;
        *(float *)&ScriptParams[0] = fHeading;
        StoreParameters(1);
        return 0;
    case 375:  // COMMAND_SET_OBJECT_HEADING
        CollectParameters(2);
        pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
        CWorld::Remove(pObj);
        NewHeading = *(float *)&ScriptParams[1];
        if (NewHeading < 0.0f)
            NewHeading += 360.0f;
        if (NewHeading > 360.0f)
            NewHeading -= 360.0f;
        pObj->SetHeading(NewHeading * PI / 180.0f);
        pObj->UpdateRwMatrix();
        pObj->UpdateRwFrame();
        CWorld::Add(pObj);
        return 0;
    case 377:  // COMMAND_IS_CHAR_TOUCHING_OBJECT
        CollectParameters(2);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        pObj = CPools::GetObjectPool().GetAt(ScriptParams[1]);
        if (pPed->m_nPedFlags.bInVehicle)
            pVehicle = pPed->m_pMyVehicle;
        else
            pVehicle = NULL;
        if (pVehicle)
            LatestCmpFlagResult = pVehicle->GetHasCollidedWith(pObj);
        else
            LatestCmpFlagResult = pPed->GetHasCollidedWith(pObj);
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case 379:  // COMMAND_SET_CHAR_AMMO
        CollectParameters(3);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        pPed->SetAmmo((eWeaponType)ScriptParams[1], ScriptParams[2]);
        return 0;
    case 384:  // COMMAND_DECLARE_MISSION_FLAG
    {
        Int8 ArgType;
        UInt16 VarIndex;

        ArgType = CTheScripts::ReadInt8FromScript(PCPointer);
        VarIndex = CTheScripts::ReadUInt16FromScript(PCPointer);
        CTheScripts::OnAMissionFlag = VarIndex;
        return 0;
    }
    case 385:  // COMMAND_DECLARE_MISSION_FLAG_FOR_CONTACT
        return 0;
    case 388:  // COMMAND_IS_CHAR_HEALTH_GREATER
        CollectParameters(2);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        UpdateCompareFlag(pPed->m_nHealth > ScriptParams[1]);
        return 0;
    case 389:  // COMMAND_IS_CAR_HEALTH_GREATER
        CollectParameters(2);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        UpdateCompareFlag(pVehicle->m_nHealth > ScriptParams[1]);
        return 0;
    case 390:  // COMMAND_ADD_BLIP_FOR_CAR
        CollectParameters(1);
        BlipIndex = CollectNextParameterWithoutIncreasingPC();
        ActualIndex = CRadar::GetActualBlipArrayIndex(BlipIndex);
        BlipIndex = CRadar::SetEntityBlip(BLIPTYPE_CAR, ScriptParams[0], 0, BLIPDISPLAY_BOTH, ScriptName);
        CRadar::ChangeBlipScale(BlipIndex, 3);
        ScriptParams[0] = BlipIndex;
        StoreParameters(1);
        return 0;
    case 391:  // COMMAND_ADD_BLIP_FOR_CHAR
        CollectParameters(1);
        BlipIndex = CollectNextParameterWithoutIncreasingPC();
        ActualIndex = CRadar::GetActualBlipArrayIndex(BlipIndex);
        BlipIndex = CRadar::SetEntityBlip(BLIPTYPE_CHAR, ScriptParams[0], 1, BLIPDISPLAY_BOTH, ScriptName);
        CRadar::ChangeBlipScale(BlipIndex, 3);
        ScriptParams[0] = BlipIndex;
        StoreParameters(1);
        return 0;
    case 392:  // COMMAND_ADD_BLIP_FOR_OBJECT
        CollectParameters(1);
        BlipIndex = CollectNextParameterWithoutIncreasingPC();
        ActualIndex = CRadar::GetActualBlipArrayIndex(BlipIndex);
        BlipIndex = CRadar::SetEntityBlip(BLIPTYPE_OBJECT, ScriptParams[0], 6, BLIPDISPLAY_BOTH, ScriptName);
        CRadar::ChangeBlipScale(BlipIndex, 3);
        ScriptParams[0] = BlipIndex;
        StoreParameters(1);
        return 0;
    case 393:  // COMMAND_ADD_BLIP_FOR_CONTACT_POINT
        return 0;
    case 394:  // COMMAND_ADD_BLIP_FOR_COORD
        CollectParameters(3);
        NewX = *(float *)&ScriptParams[0];
        NewY = *(float *)&ScriptParams[1];
        NewZ = *(float *)&ScriptParams[2];
        if (NewZ <= FIND_GROUND_Z_BELOW)
            NewZ = CWorld::FindGroundZForCoord(NewX, NewY);
        BlipIndex = CollectNextParameterWithoutIncreasingPC();
        ActualIndex = CRadar::GetActualBlipArrayIndex(BlipIndex);
        BlipIndex = CRadar::SetCoordBlip(BLIPTYPE_COORDS, CVector(NewX, NewY, NewZ), 5, BLIPDISPLAY_BOTH, ScriptName);
        CRadar::ChangeBlipScale(BlipIndex, 3);
        ScriptParams[0] = BlipIndex;
        StoreParameters(1);
        return 0;
    case 395:  // COMMAND_CHANGE_BLIP_DISPLAY
        CollectParameters(2);
        CRadar::ChangeBlipDisplay(ScriptParams[0], (eBlipDisplay)ScriptParams[1]);
        return 0;
    case 396:  // COMMAND_ADD_ONE_OFF_SOUND
    {
        CVector vPosition;

        CollectParameters(4);
        vPosition.x = *(float *)&ScriptParams[0];
        vPosition.y = *(float *)&ScriptParams[1];
        vPosition.z = *(float *)&ScriptParams[2];
        AudioEngine.ReportMissionAudioEvent(ScriptParams[3], vPosition);
        return 0;
    }
    case 397:  // COMMAND_ADD_CONTINUOUS_SOUND
        CollectParameters(4);
        StoreParameters(1);
        return 0;
    case 398:  // COMMAND_REMOVE_SOUND
        CollectParameters(1);
        return 0;
    case 399:  // COMMAND_IS_CAR_STUCK_ON_ROOF
        CollectParameters(1);
        UpdateCompareFlag(CTheScripts::UpsideDownCars.HasCarBeenUpsideDownForAWhile(ScriptParams[0]) != FALSE);
        return 0;
    }
    return -1;
}

Int8 CRunningScript::ProcessCommands400To499(Int32 CurrCommand)
{
    Bool8 LatestCmpFlagResult;
    CVehicle *pVehicle;
    CPed *pPed;
    CObject *pObj;
    CPlayerInfo *pPlayer;
    CVector TempCoors;
    CVector Diff;
    GxtChar *pString;
    Char TextLabel[10];
    float NewX, NewY, NewZ;
    float MinX, MaxX, MinY, MaxY, MinZ, MaxZ;
    float temp_float;
    UInt32 loop;
    UInt32 CurrentTime;
    Bool8 WeaponAlreadyAdded;
    Int32 WeaponSlot;

    switch (CurrCommand)
    {
    case 400:  // COMMAND_ADD_UPSIDEDOWN_CAR_CHECK
        CollectParameters(1);
        CTheScripts::UpsideDownCars.AddCarToCheck(ScriptParams[0]);
        return 0;
    case 401:  // COMMAND_REMOVE_UPSIDEDOWN_CAR_CHECK
        CollectParameters(1);
        CTheScripts::UpsideDownCars.RemoveCarFromCheck(ScriptParams[0]);
        return 0;
    case 417:  // COMMAND_IS_CHAR_IN_AREA_ON_FOOT_2D
    case 418:  // COMMAND_IS_CHAR_IN_AREA_IN_CAR_2D
    case 419:  // COMMAND_IS_CHAR_STOPPED_IN_AREA_2D
    case 420:  // COMMAND_IS_CHAR_STOPPED_IN_AREA_ON_FOOT_2D
    case 421:  // COMMAND_IS_CHAR_STOPPED_IN_AREA_IN_CAR_2D
    case 422:  // COMMAND_IS_CHAR_IN_AREA_ON_FOOT_3D
    case 423:  // COMMAND_IS_CHAR_IN_AREA_IN_CAR_3D
    case 424:  // COMMAND_IS_CHAR_STOPPED_IN_AREA_3D
    case 425:  // COMMAND_IS_CHAR_STOPPED_IN_AREA_ON_FOOT_3D
    case 426:  // COMMAND_IS_CHAR_STOPPED_IN_AREA_IN_CAR_3D
        CharInAreaCheckCommand(CurrCommand);
        return 0;
    case 427:  // COMMAND_IS_CAR_STOPPED_IN_AREA_2D
    case 428:  // COMMAND_IS_CAR_STOPPED_IN_AREA_3D
        CarInAreaCheckCommand(CurrCommand);
        return 0;
    case 429:  // COMMAND_LOCATE_CAR_2D
    case 430:  // COMMAND_LOCATE_STOPPED_CAR_2D
    case 431:  // COMMAND_LOCATE_CAR_3D
    case 432:  // COMMAND_LOCATE_STOPPED_CAR_3D
        LocateCarCommand(CurrCommand);
        return 0;
    case 434:  // COMMAND_GIVE_WEAPON_TO_CHAR
        CollectParameters(3);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        WeaponSlot = pPed->GiveWeapon((eWeaponType)ScriptParams[1], ScriptParams[2], true);
        if (pPed->IsPlayer())
        {
            pPed->GetPlayerData()->m_nChosenWeapon = WeaponSlot;
        }
        else
        {
            pPed->SetCurrentWeapon(WeaponSlot);
            if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle)
                pPed->RemoveWeaponModel(
                    CWeaponInfo::GetWeaponInfo(pPed->GetWeapon()->GetWeaponType(), WEAPONSKILL_STD)->GetModelId());
        }
        return 0;
    case 436:  // COMMAND_SET_PLAYER_CONTROL
        CollectParameters(2);
        pPlayer = &CWorld::Players[ScriptParams[0]];
        if (ScriptParams[1])
        {
            if (CCutsceneMgr::IntroTextIsActiveHack)
                CCutsceneMgr::IntroTextIsActiveHack = false;
            pPlayer->MakePlayerSafe(false, 10.0f);
        }
        else
        {
            pPlayer->MakePlayerSafe(true, 10.0f);
        }
        return 0;
    case 437:  // COMMAND_FORCE_WEATHER
        CollectParameters(1);
        CWeather::ForceWeather(ScriptParams[0]);
        return 0;
    case 438:  // COMMAND_FORCE_WEATHER_NOW
        CollectParameters(1);
        CWeather::ForceWeatherNow(ScriptParams[0]);
        return 0;
    case 439:  // COMMAND_RELEASE_WEATHER
        CWeather::ReleaseWeather();
        return 0;
    case 441:  // COMMAND_SET_CURRENT_CHAR_WEAPON
        CollectParameters(2);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        if (ScriptParams[1] == 0)
        {
            if (pPed->IsPlayer())
                pPed->GetPlayerData()->m_nChosenWeapon = WEAPONSLOT_TYPE_UNARMED;
            else
                pPed->SetCurrentWeapon(WEAPONSLOT_TYPE_UNARMED);
        }
        else
        {
            for (WeaponSlot = 0; WeaponSlot < PED_NUM_WEAPON_SLOTS; WeaponSlot++)
            {
                if (pPed->m_WeaponSlots[WeaponSlot].m_eWeaponType == ScriptParams[1])
                {
                    if (pPed->IsPlayer())
                        pPed->GetPlayerData()->m_nChosenWeapon = WeaponSlot;
                    else
                        pPed->SetCurrentWeapon(WeaponSlot);
                }
            }
        }
        return 0;
    case 443:  // COMMAND_GET_OBJECT_COORDINATES
        CollectParameters(1);
        pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
        TempCoors = pObj->GetPosition();
        *(float *)&ScriptParams[0] = TempCoors.x;
        *(float *)&ScriptParams[1] = TempCoors.y;
        *(float *)&ScriptParams[2] = TempCoors.z;
        StoreParameters(3);
        return 0;
    case 444:  // COMMAND_SET_OBJECT_COORDINATES
        CollectParameters(4);
        pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
        if (pObj)
        {
            NewX = *(float *)&ScriptParams[1];
            NewY = *(float *)&ScriptParams[2];
            NewZ = *(float *)&ScriptParams[3];
            if (NewZ <= FIND_GROUND_Z_BELOW)
                NewZ = CWorld::FindGroundZForCoord(NewX, NewY);
            pObj->Teleport(CVector(NewX, NewY, NewZ), false);
            CTheScripts::ClearSpaceForMissionEntity(CVector(NewX, NewY, NewZ), pObj);
        }
        return 0;
    case 445:  // COMMAND_GET_GAME_TIMER
        CurrentTime = CTimer::GetTimeInMilliseconds();
        ScriptParams[0] = CurrentTime;
        StoreParameters(1);
        return 0;
    case 448:  // COMMAND_STORE_WANTED_LEVEL
        CollectParameters(1);
        ScriptParams[0] = CWorld::Players[ScriptParams[0]].pPed->GetWantedLevel();
        StoreParameters(1);
        return 0;
    case 449:  // COMMAND_IS_CAR_STOPPED
        CollectParameters(1);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        UpdateCompareFlag(CTheScripts::IsVehicleStopped(pVehicle) != FALSE);
        return 0;
    case 450:  // COMMAND_MARK_CHAR_AS_NO_LONGER_NEEDED
        CollectParameters(1);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        CTheScripts::CleanUpThisPed(pPed);
        if (IsThisAMissionScript)
            CTheScripts::MissionCleanUp.RemoveEntityFromList(ScriptParams[0], CLEANUP_CHAR);
        return 0;
    case 451:  // COMMAND_MARK_CAR_AS_NO_LONGER_NEEDED
        CollectParameters(1);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        CTheScripts::CleanUpThisVehicle(pVehicle);
        if (IsThisAMissionScript)
            CTheScripts::MissionCleanUp.RemoveEntityFromList(ScriptParams[0], CLEANUP_CAR);
        return 0;
    case 452:  // COMMAND_MARK_OBJECT_AS_NO_LONGER_NEEDED
        CollectParameters(1);
        pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
        CTheScripts::CleanUpThisObject(pObj);
        if (IsThisAMissionScript)
            CTheScripts::MissionCleanUp.RemoveEntityFromList(ScriptParams[0], CLEANUP_OBJECT);
        return 0;
    case 453:  // COMMAND_DONT_REMOVE_CHAR
        CollectParameters(1);
        CTheScripts::MissionCleanUp.RemoveEntityFromList(ScriptParams[0], CLEANUP_CHAR);
        return 0;
    case 455:  // COMMAND_DONT_REMOVE_OBJECT
        CollectParameters(1);
        CTheScripts::MissionCleanUp.RemoveEntityFromList(ScriptParams[0], CLEANUP_OBJECT);
        return 0;
    case 456:  // COMMAND_CREATE_CHAR_AS_PASSENGER
        CollectParameters(4);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        GetCorrectPedModelIndexForEmergencyServiceType(ScriptParams[1], &ScriptParams[2]);
        if (ScriptParams[1] == PEDTYPE_COP)
            pPed = new CCopPed((eCopType)ScriptParams[2]);
        else if (ScriptParams[1] == PEDTYPE_MEDIC || ScriptParams[1] == PEDTYPE_FIRE)
            pPed = new CEmergencyPed(ScriptParams[1], ScriptParams[2]);
        else
            pPed = new CCivilianPed((ePedType)ScriptParams[1], ScriptParams[2]);
        pPed->SetCharCreatedBy(MISSION_CHAR);
        pPed->m_nPedFlags.bAllowMedicsToReviveMe = false;
        if (pVehicle->m_nVehicleFlags.bIsBus)
            pPed->m_nPedFlags.bRenderPedInCar = false;
        {
            int iTargetDoor;
            const int iSeat = ScriptParams[3];

            if (iSeat >= 0)
                iTargetDoor = CCarEnterExit::ComputeTargetDoorToEnterAsPassenger(*pVehicle, iSeat);
            else
                iTargetDoor = 0;
            CTaskSimpleCarSetPedInAsPassenger task(pVehicle, iTargetDoor, NULL);
            task.SetIsWarpingPedIntoCar();
            task.ProcessPed(pPed);
        }
        CPopulation::ms_nTotalMissionPeds++;
        CWorld::Add(pPed);
        ScriptParams[0] = CPools::GetPedPool().GetIndex(pPed);
        StoreParameters(1);
        if (IsThisAMissionScript)
            CTheScripts::MissionCleanUp.AddEntityToList(ScriptParams[0], CLEANUP_CHAR);
        return 0;
    case 483:  // COMMAND_PRINT_WITH_NUMBER_BIG
        ReadTextLabelFromScript(TextLabel, 8);
        pString = TheText.Get(TextLabel);
        CollectParameters(3);
        // the script numbers the big message styles from 1
        CMessages::AddBigMessageWithNumber(pString, ScriptParams[1], ScriptParams[2] - 1, ScriptParams[0], -1, -1, -1,
                                           -1, -1);
        return 0;
    case 484:  // COMMAND_PRINT_WITH_NUMBER
        ReadTextLabelFromScript(TextLabel, 8);
        pString = TheText.Get(TextLabel);
        CollectParameters(3);
        CMessages::AddMessageWithNumber(TextLabel, pString, ScriptParams[1], ScriptParams[2], ScriptParams[0], -1, -1,
                                        -1, -1, -1, CTheScripts::bAddNextMessageToPreviousBriefs);
        CTheScripts::bAddNextMessageToPreviousBriefs = true;
        return 0;
    case 485:  // COMMAND_PRINT_WITH_NUMBER_NOW
        ReadTextLabelFromScript(TextLabel, 8);
        pString = TheText.Get(TextLabel);
        CollectParameters(3);
        CMessages::AddMessageJumpQWithNumber(pString, ScriptParams[1], ScriptParams[2], ScriptParams[0], -1, -1, -1, -1,
                                             -1, CTheScripts::bAddNextMessageToPreviousBriefs);
        CTheScripts::bAddNextMessageToPreviousBriefs = true;
        return 0;
    case 487:  // COMMAND_SWITCH_ROADS_ON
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
        ThePaths.SwitchRoadsOffInArea(MinX, MaxX, MinY, MaxY, MinZ, MaxZ, false, true, false);
        return 0;
    case 488:  // COMMAND_SWITCH_ROADS_OFF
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
        ThePaths.SwitchRoadsOffInArea(MinX, MaxX, MinY, MaxY, MinZ, MaxZ, true, true, false);
        return 0;
    case 489:  // COMMAND_GET_NUMBER_OF_PASSENGERS
        CollectParameters(1);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        ScriptParams[0] = pVehicle->m_nNumPassengers;
        StoreParameters(1);
        return 0;
    case 490:  // COMMAND_GET_MAXIMUM_NUMBER_OF_PASSENGERS
        CollectParameters(1);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        ScriptParams[0] = pVehicle->m_nMaxPassengers;
        StoreParameters(1);
        return 0;
    case 491:  // COMMAND_SET_CAR_DENSITY_MULTIPLIER
        CollectParameters(1);
        CCarCtrl::CarDensityMultiplier = *(float *)&ScriptParams[0];
        return 0;
    case 492:  // COMMAND_SET_CAR_HEAVY
        CollectParameters(2);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        if (pVehicle)
        {
            if (ScriptParams[1])
            {
                pVehicle->m_nPhysicalFlags.bExtraHeavy = true;
                pVehicle->m_fMass = pVehicle->pHandling->fMass * 3.0f;
                pVehicle->m_fTurnMass = pVehicle->pHandling->fTurnMass * 5.0f;
                pVehicle->m_fBuoyancyConstant = pVehicle->pHandling->fBuoyancyConstant * 2.0f;
            }
            else
            {
                pVehicle->m_nPhysicalFlags.bExtraHeavy = false;
                pVehicle->m_fMass = pVehicle->pHandling->fMass;
                pVehicle->m_fTurnMass = pVehicle->pHandling->fTurnMass;
                pVehicle->m_fBuoyancyConstant = pVehicle->pHandling->fBuoyancyConstant;
            }
        }
        return 0;
    case 496:  // COMMAND_SET_MAX_WANTED_LEVEL
        CollectParameters(1);
        CWanted::SetMaximumWantedLevel(ScriptParams[0]);
        return 0;
    case 499:  // COMMAND_IS_CAR_IN_AIR_PROPER
        CollectParameters(1);
        LatestCmpFlagResult = TRUE;
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        for (loop = 0; loop < pVehicle->m_nNoOfCollisionRecords; loop++)
        {
            if (pVehicle->m_aCollisionRecordPtrs[loop])
            {
                if (pVehicle->m_aCollisionRecordPtrs[loop]->GetIsTypeBuilding() ||
                    pVehicle->m_aCollisionRecordPtrs[loop]->GetIsTypeVehicle())
                    LatestCmpFlagResult = FALSE;
            }
        }
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    }
    return -1;
}
