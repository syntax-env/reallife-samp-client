#include "hud.h"
#include "Frontend.h"
#include "HID.h"
#include "Widget.h"
#include "HoldEffect.h"
#include "MobileMenu.h"
#include "MobileSettings.h"
#include "Radar.h"
#include "TouchInterface.h"
#include "WidgetButtonSkipCutscene.h"
#include "WidgetHelpText.h"
#include "hud_colour.h"
#include "menusystem.h"
#include "../Animation/CutsceneMgr.h"
#include "../Control/entryexits.h"
#include "../Control/gamelogic.h"
#include "../Control/gangwars.h"
#include "../Control/garages.h"
#include "../Control/script.h"
#include "../Core/Camera.h"
#include "../Core/Debug.h"
#include "../Core/Pad.h"
#include "../Core/Game.h"
#include "../Core/World.h"
#include "../Core/player.h"
#include "../Peds/PlayerPed.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/PopCycle.h"
#include "../Core/user.h"
#include "../Core/Timer.h"
#include "../Maths/Maths.h"
#include "../Renderer/font.h"
#include "../Weapons/WeaponInfo.h"
#include "../Task/TaskAttack.h"
#include "../Renderer/Sprite.h"
#include "../RwStuff/TxdStore.h"
#include "../Text/text.h"
#include "../Vehicles/Vehicle.h"
#include "../Weapons/Weapon.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../../RWMBR/SDK/src/plcore/baimmedi.h"
#include "../../RWMBR/SDK/src/texdb/batexdb.h"
#include "../../OSWrapper/OS_BASE/OS/OSSystem.h"
#include "../Text/messages.h"
#include "../skeleton/skeleton.h"
#include <stdio.h>
#include <string.h>
#include "../Core/ModelIds.h"

// DrawCrossHairs' ch_size_y loads, converts, divides and multiplies on SCALE_HUD_Y's column (hud.cpp:1033:39 and
// 1049:22), as a macro does

Int16 CHud::m_ItemToFlash;
CSprite2d CHud::Sprites[HUD_END];
GxtChar *CHud::m_pZoneName;
GxtChar *CHud::m_pLastZoneName;
GxtChar *CHud::m_ZoneToPrint;
GxtChar CHud::m_Message[HUD_MESSAGE_LENGTH];
GxtChar CHud::m_BigMessage[NUM_BIG_MESSAGE_ROWS][HUD_BIG_MESSAGE_LENGTH];
GxtChar LastBigMessage[NUM_BIG_MESSAGE_ROWS][HUD_BIG_MESSAGE_LENGTH];
Int32 CHud::m_ZoneNameTimer;
Int32 CHud::m_ZoneFadeTimer;
Int32 CHud::m_ZoneState;
bool CHud::m_Wants_To_Draw_Hud;
bool CHud::m_Wants_To_Draw_3dMarkers;
bool8 CHud::bDrawingVitalStats;
GxtChar *CHud::m_pVehicleName;
GxtChar *CHud::m_pLastVehicleName;
Int32 CHud::m_VehicleNameTimer;
Int32 CHud::m_VehicleFadeTimer;
Int32 CHud::m_VehicleState;
GxtChar *CHud::m_pVehicleNameToPrint;
Int32 CHud::m_LastTimeEnergyLost;
Int32 CHud::m_EnergyLostTimer;
Int32 CHud::m_EnergyLostFadeTimer;
Int32 CHud::m_EnergyLostState;
Int32 CHud::m_LastDisplayScore;
Int32 CHud::m_DisplayScoreTimer;
Int32 CHud::m_DisplayScoreFadeTimer;
Int32 CHud::m_DisplayScoreState;
Int32 CHud::m_LastWanted;
Int32 CHud::m_WantedTimer;
Int32 CHud::m_WantedFadeTimer;
Int32 CHud::m_WantedState;
Int32 CHud::m_LastWeapon;
Int32 CHud::m_WeaponTimer;
Int32 CHud::m_WeaponFadeTimer;
Int32 CHud::m_WeaponState;
UInt32 CHud::m_LastBreathTime;
bool8 CHud::bScriptDontDisplayRadar;
bool8 CHud::bScriptForceDisplayWithCounters;
bool8 CHud::bScriptDontDisplayVehicleName;
bool8 CHud::bScriptDontDisplayAreaName;
float BigMessageInUse[NUM_BIG_MESSAGE_ROWS];
float BigMessageX[NUM_BIG_MESSAGE_ROWS];
float BigMessageAlpha[NUM_BIG_MESSAGE_ROWS];
Int16 OddJob2On;
Int16 OddJob2Timer;
float OddJob2XOffset;
float OddJob2OffTimer;
float PagerXOffset = 150.0f;

// defined in ImplEnvMap.cpp
void emu_GammaSet(unsigned char enabled);

void CHud::Shutdown()
{
    int32 hudTxdId;
    int32 i;

    for (i = 0; i < HUD_END; i++)
        Sprites[i].Delete();

    hudTxdId = CTxdStore::FindTxdSlot("hud");
    CTxdStore::RemoveTxdSlot(hudTxdId);
}

void CHud::ReInitialise()
{
    Int32 Counter, Counter2;

    m_Wants_To_Draw_Hud = true;
    m_Wants_To_Draw_3dMarkers = true;

    m_ZoneNameTimer = 0;
    m_pZoneName = NULL;
    m_pLastZoneName = NULL;
    m_ZoneState = ZONE_OFF;

    m_pVehicleName = NULL;
    m_pLastVehicleName = NULL;
    m_pVehicleNameToPrint = NULL;

    m_VehicleNameTimer = 0;
    m_VehicleFadeTimer = 0;
    m_VehicleState = ZONE_OFF;

    memset(m_Message, 0, sizeof(m_Message));

    for (Counter = 0; Counter < NUM_BIG_MESSAGE_ROWS; Counter++)
        BigMessageInUse[Counter] = 0.0f;

    memset(m_BigMessage, 0, sizeof(m_BigMessage));

    bScriptDontDisplayRadar = false;
    bScriptForceDisplayWithCounters = false;
    bScriptDontDisplayVehicleName = false;
    bScriptDontDisplayAreaName = false;
    m_ItemToFlash = -1;

    PagerXOffset = 150.0f;

    OddJob2On = 0;
    OddJob2Timer = 0;
    OddJob2XOffset = 0.0f;
    OddJob2OffTimer = 0.0f;

    m_LastTimeEnergyLost = CWorld::Players[CWorld::PlayerInFocus].LastTimeEnergyLost;
    m_EnergyLostTimer = 0;
    m_EnergyLostFadeTimer = 0;
    m_EnergyLostState = ZONE_FORCE_ON;
    m_LastDisplayScore = CWorld::Players[CWorld::PlayerInFocus].DisplayScore;
    m_DisplayScoreTimer = 0;
    m_DisplayScoreFadeTimer = 0;
    m_DisplayScoreState = ZONE_FORCE_ON;
    m_LastWanted = 0;
    m_WantedTimer = 0;
    m_WantedFadeTimer = 0;
    m_WantedState = ZONE_FORCE_ON;
    m_LastWeapon = 0;
    m_WeaponTimer = 0;
    m_WeaponFadeTimer = 0;
    m_WeaponState = ZONE_FORCE_ON;
    m_LastBreathTime = 0;
}

void CHud::GetRidOfAllHudMessages(bool8 bIgnoreMissionTitle)
{
    Int32 Counter, Counter2;

    m_ZoneNameTimer = 0;
    m_pZoneName = NULL;
    m_ZoneState = ZONE_OFF;

    m_pVehicleName = NULL;

    m_pVehicleNameToPrint = NULL;

    m_VehicleNameTimer = 0;
    m_VehicleFadeTimer = 0;
    m_VehicleState = ZONE_OFF;

    for (Counter = 0; Counter < HUD_MESSAGE_LENGTH; Counter++)
        m_Message[Counter] = 0;

    for (Counter = 0; Counter < NUM_BIG_MESSAGE_ROWS; Counter++)
    {
        if (BigMessageInUse[Counter] == 0.0f &&
            (!bIgnoreMissionTitle || (Counter != BIG_MESSAGE_TITLE && Counter != BIG_MESSAGE_5)))
        {
            for (Counter2 = 0; Counter2 < HUD_BIG_MESSAGE_LENGTH; Counter2++)
                m_BigMessage[Counter][Counter2] = 0;
        }
    }
}

float CHud::GetYPosBasedOnHealth(uint8 player, float initial_pos, int8 adjuster)
{
    float y_position = initial_pos;

    if (CWorld::Players[player].MaxHealth <= 100)
        y_position -= adjuster * HUD_MULT_Y;

    return y_position;
}

void CHud::SetZoneName(GxtChar *pZoneName, bool8 forced)
{
    if (forced || (CGame::currArea == AREA_MAIN_MAP && m_ZoneState == ZONE_OFF))
        m_pZoneName = pZoneName;
}

void CHud::SetHelpMessage(const char *helpLabel, GxtChar *pHelpMsg, bool bQuick, bool bDisplayForever, bool bAddToBrief,
                          unsigned int nConditionFlag)
{
    CWidgetHelpText *pWidgetHelpText = (CWidgetHelpText *)CTouchInterface::GetWidget(CTouchInterface::WIDGET_HELP_TEXT);

    if (pWidgetHelpText)
    {
        if (pHelpMsg)
            pWidgetHelpText->AddMessageToQueue(pHelpMsg, bDisplayForever, 0, 0.0f, 0.0f, nConditionFlag);
        else
            pWidgetHelpText->ClearQueue(false);
    }

    if (bAddToBrief)
        CMessages::AddToPreviousBriefArray(helpLabel, pHelpMsg, -1, -1, -1, -1, -1, -1, NULL);
}

void CHud::SetHelpMessageStatUpdate(bool8 bIncrement, UInt16 nStatID, float fValue, float fMaxValue)
{
    CWidgetHelpText *pWidgetHelpText = (CWidgetHelpText *)CTouchInterface::GetWidget(CTouchInterface::WIDGET_HELP_TEXT);

    if (pWidgetHelpText)
    {
        GxtChar HelpMessage[400];

        if (bIncrement)
            sprintf(gString, "+");
        if (!bIncrement)
            sprintf(gString, "-");
        AsciiToGxtChar(gString, HelpMessage);
        pWidgetHelpText->AddMessageToQueue(HelpMessage, false, nStatID, fValue, fMaxValue, 0);
    }
}

void CHud::SetVehicleName(GxtChar *pVehName)
{
    m_pVehicleName = pVehName;
}

void CHud::SetMessage(GxtChar *pMessage)
{
    UInt16 loop = 0;

    if (pMessage)
    {
        while (loop < HUD_MESSAGE_LENGTH && pMessage[loop] != 0)
        {
            m_Message[loop] = pMessage[loop];
            loop++;
        }
    }
    else
        m_Message[0] = 0;

    m_Message[loop] = 0;
}

void CHud::SetBigMessage(GxtChar *pMessage, UInt16 Row)
{
    if (BigMessageInUse[Row] == 0.0f)
    {
        UInt16 loop = 0, Changed = 0;  // Changed unused

        // a changed odd-job message restarts its slide-in
        if (Row == BIG_MESSAGE_6)
        {
            while (loop < HUD_BIG_MESSAGE_LENGTH && pMessage[loop] != 0)
            {
                if (pMessage[loop] != LastBigMessage[Row][loop])
                {
                    OddJob2OffTimer = 0.0f;
                    OddJob2On = 0;
                }

                m_BigMessage[Row][loop] = pMessage[loop];
                LastBigMessage[Row][loop] = pMessage[loop];
                loop++;
            }
        }
        else
        {
            while (loop < HUD_BIG_MESSAGE_LENGTH && pMessage[loop] != 0)
            {
                m_BigMessage[Row][loop] = pMessage[loop];
                loop++;
            }

            pMessage[0] = 0;
        }

        m_BigMessage[Row][loop] = 0;
        LastBigMessage[Row][loop] = 0;
    }
}

void CHud::ResetWastedText()
{
    BigMessageInUse[BIG_MESSAGE_WASTED] = 0.0f;
    m_BigMessage[BIG_MESSAGE_WASTED][0] = 0;

    BigMessageInUse[BIG_MESSAGE_COMPLETE] = 0.0f;
    m_BigMessage[BIG_MESSAGE_COMPLETE][0] = 0;
}

void CHud::DrawCrossHairs()
{
    CPlayerPed *pPlayerPed = CWorld::Players[CWorld::PlayerInFocus].pPed;

    if (!pPlayerPed)
        return;

    // the camera-mode tests are == chains: the original loads CameraMode zero-extended (ldrh), which a switch
    // (promoted to int, ldrsh) doesn't give
    bool bOrig1stPersonMode = false;
    Int16 CameraMode = TheCamera.Cams[TheCamera.ActiveCam].Mode;
    eWeaponType WeaponType = pPlayerPed->GetWeapon()->m_eWeaponType;

    if (CameraMode == CCam::MODE_1STPERSON)
    {
        // the Hydra (520) and the Hunter (425) aim from first person
        if (FindPlayerVehicle(-1, false) && (FindPlayerVehicle(-1, false)->GetModelIndex() == MODEL_HYDRA ||
                                             FindPlayerVehicle(-1, false)->GetModelIndex() == MODEL_HUNTER))
            bOrig1stPersonMode = true;
    }
    else if (CameraMode == CCam::MODE_SNIPER || CameraMode == CCam::MODE_ROCKETLAUNCHER ||
             CameraMode == CCam::MODE_M16_1STPERSON || CameraMode == CCam::MODE_HELICANNON_1STPERSON ||
             CameraMode == CCam::MODE_CAMERA || CameraMode == CCam::MODE_ROCKETLAUNCHER_HS)
    {
        if (!pPlayerPed->GetWeapon()->IsTypeMelee())
            bOrig1stPersonMode = true;
    }

    bool bExtraCrossHairMode = false;

    if (CameraMode == CCam::MODE_SNIPER_RUNABOUT || CameraMode == CCam::MODE_ROCKETLAUNCHER_RUNABOUT ||
        CameraMode == CCam::MODE_M16_1STPERSON_RUNABOUT || CameraMode == CCam::MODE_ROCKETLAUNCHER_RUNABOUT_HS)
        bExtraCrossHairMode = true;

    bool bDoFreeAimTarget = false;

    if (!pPlayerPed->GetWeaponLockOnTarget() && pPlayerPed->GetPlayerData()->m_bFreeAiming &&
        (!pPlayerPed->GetPedIntelligence()->GetTaskUseGun() ||
         !pPlayerPed->GetPedIntelligence()->GetTaskUseGun()->GetSkipAim()))
    {
        if ((CameraMode == CCam::MODE_AIMWEAPON || CameraMode == CCam::MODE_AIMWEAPON_FROMCAR ||
             CameraMode == CCam::MODE_AIMWEAPON_ATTACHED) &&
            pPlayerPed->GetPedState() != PED_CARJACK && pPlayerPed->GetPedState() != PED_ENTER_CAR &&
            ((WeaponType >= WEAPONTYPE_FLAMETHROWER && WeaponType <= WEAPONTYPE_MINIGUN) ||
             (WeaponType >= WEAPONTYPE_PISTOL && WeaponType <= WEAPONTYPE_COUNTRYRIFLE)))
        {
            bExtraCrossHairMode =
                CameraMode != CCam::MODE_AIMWEAPON || TheCamera.m_uiTransitionState == CCamera::TRANS_NONE;
        }
    }

    if (bOrig1stPersonMode || bExtraCrossHairMode || CTheScripts::bDrawCrossHair != SCRIPT_CROSSHAIR_OFF)
    {
        float fCenterX = RsGlobal.screenWidth * 0.5f;
        float fCenterY = RsGlobal.screenHeight * 0.5f;

        RwRenderStateSet(rwRENDERSTATETEXTUREFILTER, (void *)rwFILTERLINEAR);
        RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)FALSE);

        if (bExtraCrossHairMode && (CameraMode == CCam::MODE_AIMWEAPON || CameraMode == CCam::MODE_AIMWEAPON_FROMCAR ||
                                    CameraMode == CCam::MODE_AIMWEAPON_ATTACHED))
        {
            float f3rdPersonAimX = RsGlobal.screenWidth * CCamera::m_f3rdPersonCHairMultX;
            float f3rdPersonAimY = RsGlobal.screenHeight * CCamera::m_f3rdPersonCHairMultY;
            float fScopeSizeMult = pPlayerPed->GetWeaponRadiusOnScreen();

            if (fScopeSizeMult == 0.2f)
                CSprite2d::DrawRect(
                    CRect(f3rdPersonAimX - 1.0f, f3rdPersonAimY - 1.0f, f3rdPersonAimX + 1.0f, f3rdPersonAimY + 1.0f),
                    CRGBA(255, 255, 255, 255));

            float ch_size_y = fScopeSizeMult * SCALE_HUD_Y(64.0f);
            float ch_size_x = ch_size_y;

            // the crosshair sprite is one quarter, drawn four times mirrored around the aim point
            float ch_pos_x = f3rdPersonAimX + ch_size_x * 0.5f - ch_size_x;
            float ch_pos_y = f3rdPersonAimY + ch_size_y * 0.5f - ch_size_y;

            Sprites[HUD_STANDARD_CROSSHAIR].Draw(
                CRect(ch_pos_x, ch_pos_y, ch_pos_x + ch_size_x * 0.5f, ch_pos_y + ch_size_y * 0.5f),
                CRGBA(255, 255, 255, 255));
            Sprites[HUD_STANDARD_CROSSHAIR].Draw(
                CRect(ch_pos_x + ch_size_x, ch_pos_y, ch_pos_x + ch_size_x * 0.5f, ch_pos_y + ch_size_y * 0.5f),
                CRGBA(255, 255, 255, 255));
            Sprites[HUD_STANDARD_CROSSHAIR].Draw(
                CRect(ch_pos_x, ch_pos_y + ch_size_y, ch_pos_x + ch_size_x * 0.5f, ch_pos_y + ch_size_y * 0.5f),
                CRGBA(255, 255, 255, 255));
            Sprites[HUD_STANDARD_CROSSHAIR].Draw(CRect(ch_pos_x + ch_size_x, ch_pos_y + ch_size_y,
                                                       ch_pos_x + ch_size_x * 0.5f, ch_pos_y + ch_size_y * 0.5f),
                                                 CRGBA(255, 255, 255, 255));
        }
        else
        {
            if (CTheScripts::bDrawCrossHair != SCRIPT_CROSSHAIR_CAMERA &&
                (CameraMode == CCam::MODE_M16_1STPERSON || CameraMode == CCam::MODE_1STPERSON_RUNABOUT ||
                 CameraMode == CCam::MODE_M16_1STPERSON_RUNABOUT || CameraMode == CCam::MODE_HELICANNON_1STPERSON))
            {
                float ch_size_y = SCALE_HUD_Y(64.0f);
                float ch_size_x = ch_size_y;

                float ch_pos_x = fCenterX - ch_size_x * 0.5f;
                float ch_pos_y = fCenterY - ch_size_y * 0.5f;

                Sprites[HUD_STANDARD_CROSSHAIR].Draw(
                    CRect(ch_pos_x, ch_pos_y, ch_pos_x + ch_size_x * 0.5f, ch_pos_y + ch_size_y * 0.5f),
                    CRGBA(255, 255, 255, 255));
                Sprites[HUD_STANDARD_CROSSHAIR].Draw(
                    CRect(ch_pos_x + ch_size_x, ch_pos_y, ch_pos_x + ch_size_x * 0.5f, ch_pos_y + ch_size_y * 0.5f),
                    CRGBA(255, 255, 255, 255));
                Sprites[HUD_STANDARD_CROSSHAIR].Draw(
                    CRect(ch_pos_x, ch_pos_y + ch_size_y, ch_pos_x + ch_size_x * 0.5f, ch_pos_y + ch_size_y * 0.5f),
                    CRGBA(255, 255, 255, 255));
                Sprites[HUD_STANDARD_CROSSHAIR].Draw(CRect(ch_pos_x + ch_size_x, ch_pos_y + ch_size_y,
                                                           ch_pos_x + ch_size_x * 0.5f, ch_pos_y + ch_size_y * 0.5f),
                                                     CRGBA(255, 255, 255, 255));
            }
            else
            {
                float fSizex, fSizey;
                float fOffsetx = 0.0f, fOffsety = 0.0f;
                RwTexture *pTexture = NULL;

                RwRenderStateSet(rwRENDERSTATETEXTUREFILTER, (void *)rwFILTERLINEAR);

                float fScreenSize =
                    RsGlobal.screenWidth > RsGlobal.screenHeight ? RsGlobal.screenHeight : RsGlobal.screenWidth;

                if (WeaponType == WEAPONTYPE_CAMERA || WeaponType == WEAPONTYPE_SNIPERRIFLE ||
                    CTheScripts::bDrawCrossHair == SCRIPT_CROSSHAIR_CAMERA)
                {
                    fSizex =
                        fScreenSize * (WeaponType == WEAPONTYPE_CAMERA
                                           ? 0.275f
                                           : (CTheScripts::bDrawCrossHair == SCRIPT_CROSSHAIR_CAMERA ? 0.275f : 0.4f));
                    fSizey = fSizex;

                    CWeaponInfo *pWeaponInfo = CWeaponInfo::GetWeaponInfo(WeaponType, WEAPONSKILL_STD);

                    if (pWeaponInfo->m_modelId > 0 || CTheScripts::bDrawCrossHair == SCRIPT_CROSSHAIR_CAMERA)
                    {
                        TextureDatabaseRuntime::Register(TextureDatabaseRuntime::GetDatabase("gta3"));

                        pTexture = RwTextureRead(
                            (WeaponType == WEAPONTYPE_CAMERA || CTheScripts::bDrawCrossHair == SCRIPT_CROSSHAIR_CAMERA)
                                ? "cameraCrosshair"
                                : "SNIPERcrosshair",
                            "");
                    }
                }
                else
                {
                    if (CameraMode == CCam::MODE_ROCKETLAUNCHER || CameraMode == CCam::MODE_1STPERSON ||
                        CameraMode == CCam::MODE_ROCKETLAUNCHER_RUNABOUT ||
                        CameraMode == CCam::MODE_ROCKETLAUNCHER_HS ||
                        CameraMode == CCam::MODE_ROCKETLAUNCHER_RUNABOUT_HS)
                    {
                        fSizex = fScreenSize * 0.04f;
                        fSizey = fSizex;
                        fOffsetx = SCALE_HUD_X(20.0f);
                        fOffsety = SCALE_HUD_Y(20.0f);
                        pTexture = Sprites[HUD_ROCKET_CROSSHAIR].mpTexture;
                    }
                }

                if (pTexture)
                {
                    if (CameraMode == CCam::MODE_SNIPER)
                    {
                        CSprite2d::DrawRect(CRect(0.0f, 0.0f, RsGlobal.screenWidth, fCenterY - fSizex + 1.0f),
                                            CRGBA(0, 0, 0, 255));
                        CSprite2d::DrawRect(
                            CRect(0.0f, fCenterY + fSizex - 1.0f, RsGlobal.screenWidth, RsGlobal.screenHeight),
                            CRGBA(0, 0, 0, 255));
                        CSprite2d::DrawRect(CRect(0.0f, fCenterY - fSizex, fCenterX - fSizex + 1.0f, fCenterY + fSizex),
                                            CRGBA(0, 0, 0, 255));
                        CSprite2d::DrawRect(
                            CRect(fCenterX + fSizex - 1.0f, fCenterY - fSizex, RsGlobal.screenWidth, fCenterY + fSizex),
                            CRGBA(0, 0, 0, 255));
                    }

                    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)FALSE);
                    RwRenderStateSet(rwRENDERSTATETEXTUREADDRESS, (void *)rwTEXTUREADDRESSCLAMP);
                    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, RwTextureGetRaster(pTexture));

                    const float pad1 = 0.0125f;
                    const float pad2 = 0.0f;

                    CSprite::RenderOneXLUSprite(
                        fCenterX - fSizex * 0.5f - fOffsetx, fCenterY - fSizey * 0.5f - fOffsety, 10.0f, fSizex * 0.5f,
                        fSizey * 0.5f, 255, 255, 255, 255, 0.01f, 255, false, false, pad1, pad2);
                    CSprite::RenderOneXLUSprite(fCenterX + fSizex * 0.5f + fOffsetx,
                                                fCenterY - fSizey * 0.5f - fOffsety, 10.0f, fSizex * 0.5f,
                                                fSizey * 0.5f, 255, 255, 255, 255, 0.01f, 255, true, false, pad1, pad2);
                    CSprite::RenderOneXLUSprite(fCenterX - fSizex * 0.5f - fOffsetx,
                                                fCenterY + fSizey * 0.5f + fOffsety, 10.0f, fSizex * 0.5f,
                                                fSizey * 0.5f, 255, 255, 255, 255, 0.01f, 255, false, true, pad1, pad2);
                    CSprite::RenderOneXLUSprite(fCenterX + fSizex * 0.5f + fOffsetx,
                                                fCenterY + fSizey * 0.5f + fOffsety, 10.0f, fSizex * 0.5f,
                                                fSizey * 0.5f, 255, 255, 255, 255, 0.01f, 255, true, true, pad1, pad2);

                    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)FALSE);
                }
            }
        }

        RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
        RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
        RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)TRUE);
    }
}

void CHud::DrawVitalStats()
{
    if (TheCamera.m_WideScreenOn)
        return;

    CTouchInterface::IsReleased(CTouchInterface::WIDGET_VITAL_STATS, NULL, 2);
}

void CHud::DrawRadar()
{
#ifdef SAMP_BUILD
    // Replaced by the cross-platform 3D Perspective Minimap (Minimap3D); keep full-screen Pause Map intact.
    if (!gMobileMenu.DisplayingMap)
        return;
#endif
    if (CEntryExitManager::GetEnterState() == EE_ENTERING || CEntryExitManager::GetEnterState() == EE_CAMERA_FADE)
        return;

    // flashing: hidden for 150 ms of every 350
    if (m_ItemToFlash == HUD_FLASH_RADAR && !SHOULD_FLASH(200, 150))
        return;

    RwRenderStateSet(rwRENDERSTATETEXTUREFILTER, (void *)rwFILTERLINEAR);
    RwRenderStateSet(rwRENDERSTATESHADEMODE, (void *)rwSHADEMODEFLAT);

    CRadar::DrawMap();

    {
        CVehicle *pPlayerVehicle = FindPlayerVehicle(-1, false);

        {
            CWidget *pWidgetRadar = CTouchInterface::GetWidget(CTouchInterface::WIDGET_RADAR);

            if (pWidgetRadar)
            {
                float fX = pWidgetRadar->GetScreenRect().GetCenter().x;
                float fY = pWidgetRadar->GetScreenRect().GetCenter().y;
                float fSizeX = pWidgetRadar->GetScreenRect().Width() * 0.5f;
                float fSizeY = pWidgetRadar->GetScreenRect().Height() * 0.5f;
                int nAlpha = FrontEndMenuManager.GetCurrentScreen() == SCR_MAP ? 255 : pWidgetRadar->GetAlpha();

                if (pPlayerVehicle && pPlayerVehicle->GetVehicleType() == VEHICLE_TYPE_PLANE &&
                    pPlayerVehicle->GetModelIndex() != MODEL_VORTEX)
                {
                    // a square round the radar, turned with the plane's roll: its corners an eighth of a turn off the
                    // roll and a quarter turn apart
                    float angle =
                        -PI / 4.0f - CMaths::ATan2(-pPlayerVehicle->GetMatrix().zx, pPlayerVehicle->GetMatrix().zz);
                    CVector2D verts[4];

                    for (int32 i = 0; i < 4; i++)
                    {
                        verts[i].x = fX + fSizeX * 1.6f * CMaths::Sin(angle + i * HALFPI);
                        verts[i].y = fY + fSizeY * 1.6f * CMaths::Cos(angle + i * HALFPI);
                    }

                    Sprites[HUD_AVIATION_RADAR].Draw(verts[1].x, verts[1].y, verts[0].x, verts[0].y, verts[2].x,
                                                     verts[2].y, verts[3].x, verts[3].y, CRGBA(255, 255, 255, nAlpha));
                }

                // the altimeter beside the radar (in an aircraft other than the Vortex, 539, or on a parachute): the
                // scale runs to 200 m, or 950 m above 200
                if ((pPlayerVehicle &&
                     (pPlayerVehicle->GetVehicleType() == VEHICLE_TYPE_PLANE ||
                      pPlayerVehicle->GetVehicleType() == VEHICLE_TYPE_HELI) &&
                     pPlayerVehicle->GetModelIndex() != MODEL_VORTEX) ||
                    FindPlayerPed(-1)->GetPedIntelligence()->GetUsingParachute() == true)
                {
                    float fCurrentHeight =
                        (pPlayerVehicle ? (CEntity *)pPlayerVehicle : (CEntity *)FindPlayerPed(-1))->GetPosition().z;
                    float fMaxHeight = fCurrentHeight > 200.0f ? 950.0f : 200.0f;

                    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, NULL);

                    float fThumbY = fY + fSizeY * 0.75f + fSizeY * (fCurrentHeight / fMaxHeight) * -1.5f;

                    CSprite2d::DrawRect(CRect(fX + fSizeX * 1.25f - 2.0f, fY - fSizeY * 0.75f - 2.0f,
                                              fX + fSizeX * 1.35f + 2.0f, fY + fSizeY * 0.75f + 2.0f),
                                        CRGBA(0, 0, 0, nAlpha));

                    CSprite2d::DrawRect(CRect(fX + fSizeX * 1.25f, fY - fSizeY * 0.75f, fX + fSizeX * 1.35f, fThumbY),
                                        CRGBA(96, 96, 96, nAlpha));

                    CSprite2d::DrawRect(CRect(fX + fSizeX * 1.25f, fThumbY, fX + fSizeX * 1.35f, fY + fSizeY * 0.75f),
                                        CRGBA(240, 240, 240, nAlpha));

                    CSprite2d::DrawRect(
                        CRect(fX + fSizeX * 1.2f, fThumbY, fX + fSizeX * 1.4f, fThumbY + (int)(fSizeY * 0.05f)),
                        CRGBA(0, 0, 0, nAlpha));

                    CSprite2d::DrawRect(CRect(fX + fSizeX * 1.2f + 1.0f, fThumbY + 1.0f, fX + fSizeX * 1.4f - 1.0f,
                                              fThumbY + (int)(fSizeY * 0.05f) - 1.0f),
                                        CRGBA(255, 255, 255, nAlpha));
                }

                Sprites[HUD_RADAR_DISC].Draw(CRect(fX - fSizeX * 1.02f, fY - fSizeY * 1.02f, fX, fY),
                                             CRGBA(0, 0, 0, nAlpha));
                Sprites[HUD_RADAR_DISC].Draw(CRect(fX + fSizeX * 1.02f, fY - fSizeY * 1.02f, fX, fY),
                                             CRGBA(0, 0, 0, nAlpha));
                Sprites[HUD_RADAR_DISC].Draw(CRect(fX - fSizeX * 1.02f, fY + fSizeY * 1.02f, fX, fY),
                                             CRGBA(0, 0, 0, nAlpha));
                Sprites[HUD_RADAR_DISC].Draw(CRect(fX + fSizeX * 1.02f, fY + fSizeY * 1.02f, fX, fY),
                                             CRGBA(0, 0, 0, nAlpha));

                if (pWidgetRadar->GetHoldEffect())
                    pWidgetRadar->GetHoldEffect()->ExplicitRender();
            }
        }

        CRadar::DrawBlips(-1.0f);
    }
}

void CHud::DrawAreaName()
{
    if (m_pZoneName)
    {
        // A new name: fade it in, or first fade out the one on screen (ZONE_FADEOUT_NEW_WAITING, which then shows
        // m_pLastZoneName, the new one). A zone name coming up fades the vehicle name out.
        if (m_pZoneName != m_pLastZoneName)
        {
            switch (m_ZoneState)
            {
            case ZONE_OFF:
                if ((!CTheScripts::bPlayerIsOffTheMap && CTheScripts::bDisplayHud) ||
                    CEntryExitManager::GetEnterState() == EE_ENTERING ||
                    CEntryExitManager::GetEnterState() == EE_CAMERA_FADE)
                {
                    m_ZoneState = ZONE_FADEIN;
                    m_ZoneNameTimer = 0;
                    m_ZoneFadeTimer = 0;
                    m_ZoneToPrint = m_pZoneName;

                    if (m_VehicleState == ZONE_ON || m_VehicleState == ZONE_FADEIN)
                        m_VehicleState = ZONE_FADEOUT;
                }
                break;
            case ZONE_ON:
                m_ZoneState = ZONE_FADEOUT_NEW_WAITING;
                m_ZoneNameTimer = 0;
                break;
            case ZONE_FADEIN:
                m_ZoneState = ZONE_FADEOUT_NEW_WAITING;
                m_ZoneNameTimer = 0;
                break;
            case ZONE_FADEOUT:
                m_ZoneState = ZONE_FADEOUT_NEW_WAITING;
                m_ZoneNameTimer = 0;
                break;
            case ZONE_FADEOUT_NEW_WAITING:
                m_ZoneNameTimer = 0;
                break;
            }

            m_pLastZoneName = m_pZoneName;
        }

        float ZoneTextAlpha = 255.0f;

        // One second to fade in, three seconds shown (m_ZoneNameTimer only runs while the name is drawn), one second to
        // fade out. The fades wait while the camera fades, a black screen hides the name, and a message or a big
        // title or wasted message on screen fades it out.
        if (m_ZoneState != ZONE_OFF)
        {
            switch (m_ZoneState)
            {
            case ZONE_FADEIN:
                if (!TheCamera.GetFading() && TheCamera.GetScreenFadeStatus() != DARK_SCREEN)
                    m_ZoneFadeTimer += CTimer::GetTimeElapsedInMilliseconds();

                if (m_ZoneFadeTimer > 1000)
                {
                    m_ZoneFadeTimer = 1000;
                    m_ZoneState = ZONE_ON;
                }

                if (TheCamera.GetScreenFadeStatus() == DARK_SCREEN)
                {
                    m_ZoneState = ZONE_FADEOUT;
                    m_ZoneFadeTimer = 1000;
                }
                else
                    ZoneTextAlpha = m_ZoneFadeTimer / 1000.0f * 255.0f;
                break;
            case ZONE_FADEOUT:
                if (!TheCamera.GetFading() && TheCamera.GetScreenFadeStatus() != DARK_SCREEN)
                    m_ZoneFadeTimer -= CTimer::GetTimeElapsedInMilliseconds();

                if (m_ZoneFadeTimer < 0)
                {
                    m_ZoneFadeTimer = 0;
                    m_ZoneState = ZONE_OFF;
                }

                if (TheCamera.GetScreenFadeStatus() == DARK_SCREEN)
                    m_ZoneFadeTimer = 1000;
                else
                    ZoneTextAlpha = m_ZoneFadeTimer / 1000.0f * 255.0f;
                break;
            case ZONE_FADEOUT_NEW_WAITING:
                m_ZoneFadeTimer -= CTimer::GetTimeElapsedInMilliseconds();

                if (m_ZoneFadeTimer < 0)
                {
                    m_ZoneFadeTimer = 0;
                    m_ZoneState = ZONE_FADEIN;
                    m_ZoneToPrint = m_pLastZoneName;
                }

                ZoneTextAlpha = m_ZoneFadeTimer / 1000.0f * 255.0f;
                break;
            case ZONE_ON:
                m_ZoneFadeTimer = 1000;

                if (m_ZoneNameTimer > 3000)
                {
                    m_ZoneState = ZONE_FADEOUT;
                    m_ZoneFadeTimer = 1000;
                }
                break;
            }

            if (!m_Message[0] && BigMessageInUse[BIG_MESSAGE_TITLE] == 0.0f &&
                BigMessageInUse[BIG_MESSAGE_WASTED] == 0.0f)
            {
                m_ZoneNameTimer += CTimer::GetTimeElapsedInMilliseconds();

                CFont::SetProportional(true);
                CFont::SetBackground(false, false);
                CFont::SetScale(SCALE_HUD_Y(1.2f));
                CFont::SetEdge(2);
                CFont::SetOrientation(FO_RIGHT);
                CFont::SetRightJustifyWrap(SCALE_HUD_X(180.0f));
                CFont::SetDropColor(CRGBA(0, 0, 0, ZoneTextAlpha));
                CFont::SetFontStyle(FO_FONT_STYLE_BANK);

                if (CGangWars::bGangWarsActive && CPopCycle::m_pCurrZoneInfo && CPopCycle::m_pCurrZoneInfo->RadarRed &&
                    CPopCycle::m_pCurrZoneInfo->RadarGreen && CPopCycle::m_pCurrZoneInfo->RadarBlue)
                    CFont::SetColor(CRGBA(CPopCycle::m_pCurrZoneInfo->RadarRed, CPopCycle::m_pCurrZoneInfo->RadarGreen,
                                          CPopCycle::m_pCurrZoneInfo->RadarBlue, ZoneTextAlpha));
                else
                    CFont::SetColor(HudColour.GetRGB(HUD_COLOUR_LIGHTBLUE, ZoneTextAlpha));

                CFont::PrintString(
                    CMaths::Min(HUD_RIGHT_X(10.0f), RsGlobal.screenWidth - RsGlobal.screenWidth * 0.0f),
                    CMaths::Min(HUD_BOTTOM_Y(30.0f),
                                RsGlobal.screenHeight - RsGlobal.screenHeight * 0.0f - CFont::GetHeight(false)),
                    m_ZoneToPrint);
                CFont::SetSlant(0.0f);
            }
            else
                m_ZoneState = ZONE_FADEOUT;
        }
    }
}

void CHud::DrawVehicleName()
{
    float VehicleNameTextAlpha;

    if (m_pVehicleName == NULL)
    {
        m_VehicleState = ZONE_OFF;
        m_VehicleNameTimer = 0;
        m_VehicleFadeTimer = 0;
        m_pLastVehicleName = NULL;
    }
    else
    {
        // the zone name's states (DrawAreaName) without its camera-fade checks; a vehicle name coming up fades the zone
        // name out
        if (m_pVehicleName != m_pLastVehicleName)
        {
            switch (m_VehicleState)
            {
            case ZONE_OFF:
                m_VehicleState = ZONE_FADEIN;
                m_VehicleNameTimer = 0;
                m_VehicleFadeTimer = 0;
                m_pVehicleNameToPrint = m_pVehicleName;

                if (m_ZoneState == ZONE_ON || m_ZoneState == ZONE_FADEIN)
                    m_ZoneState = ZONE_FADEOUT;
                break;
            case ZONE_ON:
            case ZONE_FADEIN:
            case ZONE_FADEOUT:
            case ZONE_FADEOUT_NEW_WAITING:
                m_VehicleState = ZONE_FADEOUT_NEW_WAITING;
                m_VehicleNameTimer = 0;
                break;
            }

            m_pLastVehicleName = m_pVehicleName;
        }

        if (m_VehicleState != ZONE_OFF)
        {
            switch (m_VehicleState)
            {
            case ZONE_FADEIN:
                m_VehicleFadeTimer += CTimer::GetTimeElapsedInMilliseconds();

                if (m_VehicleFadeTimer > 1000)
                {
                    m_VehicleFadeTimer = 1000;
                    m_VehicleState = ZONE_ON;
                }

                VehicleNameTextAlpha = m_VehicleFadeTimer / 1000.0f * 255.0f;
                break;
            case ZONE_FADEOUT:
                m_VehicleFadeTimer -= CTimer::GetTimeElapsedInMilliseconds();

                if (m_VehicleFadeTimer < 0)
                {
                    m_VehicleFadeTimer = 0;
                    m_VehicleState = ZONE_OFF;
                }

                VehicleNameTextAlpha = m_VehicleFadeTimer / 1000.0f * 255.0f;
                break;
            case ZONE_FADEOUT_NEW_WAITING:
                m_VehicleFadeTimer -= CTimer::GetTimeElapsedInMilliseconds();

                if (m_VehicleFadeTimer < 0)
                {
                    m_VehicleFadeTimer = 0;
                    m_VehicleNameTimer = 0;
                    m_VehicleState = ZONE_FADEIN;
                    m_pVehicleNameToPrint = m_pLastVehicleName;
                }

                VehicleNameTextAlpha = m_VehicleFadeTimer / 1000.0f * 255.0f;
                break;
            case ZONE_ON:
                VehicleNameTextAlpha = 255.0f;

                if (m_VehicleNameTimer > 3000)
                {
                    m_VehicleState = ZONE_FADEOUT;
                    m_VehicleFadeTimer = 1000;
                }
                break;
            }

            if (!m_Message[0])
            {
                m_VehicleNameTimer += CTimer::GetTimeElapsedInMilliseconds();

                CFont::SetProportional(true);
                CFont::SetBackground(false, false);
                CFont::SetScale(SCALE_HUD_Y(0.9f));
                CFont::SetOrientation(FO_RIGHT);
                CFont::SetRightJustifyWrap(0.0f);
                CFont::SetFontStyle(FO_FONT_STYLE_SPACEAGE);
                CFont::SetEdge(1);
                CFont::SetColor(HudColour.GetRGB(HUD_COLOUR_GREEN, VehicleNameTextAlpha));
                CFont::SetDropColor(CRGBA(0, 0, 0, VehicleNameTextAlpha));

                if (CTheScripts::bDisplayHud)
                    CFont::PrintString(
                        CMaths::Min(HUD_RIGHT_X(10.0f), RsGlobal.screenWidth - RsGlobal.screenWidth * 0.0f),
                        CMaths::Min(HUD_BOTTOM_Y(20.0f),
                                    RsGlobal.screenHeight - RsGlobal.screenHeight * 0.0f - CFont::GetHeight(false)),
                        m_pVehicleNameToPrint);

                CFont::SetSlant(0.0f);
            }
        }
    }
}

void CHud::DrawMissionTimers()
{
    // the call is at the function's depth in the line table (an early return, not an if body)
    if ((m_BigMessage[BIG_MESSAGE_5][0] && !bScriptForceDisplayWithCounters) || CGarages::MessageIDString[0] ||
        !CUserDisplay::OnscnTimer.ClockOrCountersToDisplay)
        return;

    CTouchInterface::IsReleased(CTouchInterface::WIDGET_MISSION_TIMERS, NULL, 2);
}

void CHud::DrawHelpText()
{
    if (CCutsceneMgr::IsCutsceneRunning() || CGarages::MessageIDString[0])
        return;

    if (CWidgetHelpText *pWidgetHelpText =
            (CWidgetHelpText *)CTouchInterface::GetWidget(CTouchInterface::WIDGET_HELP_TEXT))
    {
        pWidgetHelpText->Process();
    }
}

void CHud::DrawScriptText(Bool8 bBeforeFade)
{
    GxtChar TempString[400];

    CTheScripts::DrawScriptSpritesAndRectangles(bBeforeFade);

    for (uint16 loop = 0; loop < 96; loop++)
    {
        if (CTheScripts::IntroTextLines[loop].ScriptTextLabel[0])
        {
            if (CTheScripts::IntroTextLines[loop].ScriptTextBeforeFade == bBeforeFade)
            {
                CFont::SetScale(CTheScripts::IntroTextLines[loop].ScriptTextYScale * HUD_MULT_Y * 0.5f);
                CFont::SetColor(CTheScripts::IntroTextLines[loop].ScriptTextColor);

                CFont::SetJustify(CTheScripts::IntroTextLines[loop].ScriptTextJustify);

                if (CTheScripts::IntroTextLines[loop].ScriptTextRightJustify)
                    CFont::SetOrientation(FO_RIGHT);
                else if (CTheScripts::IntroTextLines[loop].ScriptTextCentre)
                    CFont::SetOrientation(FO_CENTRE);
                else
                    CFont::SetOrientation(FO_LEFT);

                CFont::SetWrapx(CTheScripts::IntroTextLines[loop].ScriptTextWrapX * HUD_MULT_X);
                CFont::SetCentreSize(CTheScripts::IntroTextLines[loop].ScriptTextCentreSize * HUD_MULT_X);
                CFont::SetBackground(CTheScripts::IntroTextLines[loop].ScriptTextBackgrnd, false);
                CFont::SetBackgroundColor(CTheScripts::IntroTextLines[loop].ScriptTextBackgrndColor);
                CFont::SetProportional(CTheScripts::IntroTextLines[loop].ScriptTextProportional);
                CFont::SetDropColor(CTheScripts::IntroTextLines[loop].ScriptTextDropShadowColour);

                if (CTheScripts::IntroTextLines[loop].ScriptTextEdge)
                    CFont::SetEdge(CTheScripts::IntroTextLines[loop].ScriptTextEdge);
                else
                    CFont::SetDropShadowPosition(CTheScripts::IntroTextLines[loop].ScriptTextDropShadow);

                CFont::SetFontStyle(CTheScripts::IntroTextLines[loop].ScriptTextFontStyle);

                GxtChar *pString = TheText.Get(CTheScripts::IntroTextLines[loop].ScriptTextLabel);

                CMessages::InsertNumberInString(pString, CTheScripts::IntroTextLines[loop].NumberToInsert1,
                                                CTheScripts::IntroTextLines[loop].NumberToInsert2, -1, -1, -1, -1,
                                                TempString);

                CFont::PrintString(
                    RsGlobal.screenWidth -
                        (DEFAULT_HUD_WIDTH - CTheScripts::IntroTextLines[loop].ScriptTextAtX) * HUD_MULT_X,
                    RsGlobal.screenHeight -
                        (DEFAULT_HUD_HEIGHT - CTheScripts::IntroTextLines[loop].ScriptTextAtY) * HUD_MULT_Y,
                    TempString);

                CFont::SetEdge(0);
            }
        }
    }
}

void CHud::DrawSubtitles()
{
    if (m_Message[0] && (!m_BigMessage[BIG_MESSAGE_WASTED][0] || CGameLogic::IsCoopGameGoingOn() == true))
    {
        if (m_VehicleState != ZONE_OFF)
            m_VehicleState = ZONE_FADEOUT;
        if (m_ZoneState != ZONE_OFF)
            m_ZoneState = ZONE_FADEOUT;

        CFont::SetBackground(false, false);
        CFont::SetBackgroundColor(CRGBA(0, 0, 0, 128));
        CFont::SetOrientation(FO_CENTRE);
        CFont::SetProportional(true);
        CFont::SetDropShadowPosition(0);
        CFont::SetFontStyle(FO_FONT_STYLE_STANDARD);
        CFont::SetColor(CRGBA(225, 225, 225, 255));
        CFont::SetDropShadowPosition(2);
        CFont::SetDropColor(CRGBA(0, 0, 0, 255));
        CFont::SetEdge(1);

        static bool8 AreWeInCutScene = false;

        if (TheCamera.m_WideScreenOn)
        {
            AreWeInCutScene = true;

            if (MobileSettings::Get(MS_Subtitles))
            {
                CFont::SetCentreSize(RsGlobal.screenWidth - MAX(SCALE_HUD_X(40.0f), RsGlobal.screenWidth * 0.0f +
                                                                                        RsGlobal.screenWidth * 0.0f));

                float fScale = OS_SystemForm() == OSDF_Phone ? SCALE_HUD_Y(1.02f) : SCALE_HUD_Y(0.85f);

                CFont::SetScale(fScale);

                float BottomSafeArea = 0.0f;

                float fBarTop =
                    RsGlobal.screenHeight - CMaths::Max(TheCamera.GetCutsceneBarHeight(), RsGlobal.screenHeight * 0.0f);

                if (TheCamera.GetCutsceneBarHeight() - RsGlobal.screenHeight * 0.0f >
                    CFont::GetHeight(false) * CFont::GetNumberLines(RsGlobal.screenWidth * 0.5f, fBarTop, m_Message))
                    CFont::PrintString(RsGlobal.screenWidth * 0.5f, fBarTop, m_Message);
                else
                    CFont::PrintString(
                        RsGlobal.screenWidth * 0.5f,
                        fBarTop + CFont::GetHeight(false) *
                                      CFont::GetNumberLines(RsGlobal.screenWidth * 0.5f, fBarTop, m_Message) * -1.1f,
                        m_Message);
            }
        }
        else
        {
            if (AreWeInCutScene == true)
                m_Message[0] = 0;

            AreWeInCutScene = false;

            CFont::SetScale(SCALE_HUD_Y(1.22f));

            if (CTheScripts::bUseMessageFormatting)
            {
                CFont::SetCentreSize(CTheScripts::MessageWidth * HUD_MULT_X);
                CFont::PrintString(CTheScripts::MessageCentre * HUD_MULT_X,
                                   RsGlobal.screenHeight + SCALE_HUD_Y(-105.0f) + SCALE_HUD_Y(-2.0f), m_Message);
            }
            else
            {
                CFont::SetCentreSize(HUD_RIGHT_X(280.0f));

                if (CTouchInterface::GetWidget(CTouchInterface::WIDGET_WAGER) &&
                    CTouchInterface::GetWidget(CTouchInterface::WIDGET_WAGER)->GetEnabled() == true)
                    CFont::SetCentreSize(
                        RsGlobal.screenWidth -
                        CTouchInterface::GetWidget(CTouchInterface::WIDGET_WAGER)->GetScreenRect().Width() * 2.5f);

                if (CTouchInterface::GetWidget(CTouchInterface::WIDGET_SHOP) &&
                    CTouchInterface::GetWidget(CTouchInterface::WIDGET_SHOP)->GetEnabled() == true)
                    CFont::SetCentreSize(
                        RsGlobal.screenWidth -
                        CTouchInterface::GetWidget(CTouchInterface::WIDGET_SHOP)->GetScreenRect().Width() * 2.5f);

                CFont::SetScale(HUD_MULT_Y);

                int nHeight =
                    CFont::GetHeight(false) * CFont::GetNumberLines(RsGlobal.screenWidth / 2, 0.0f, m_Message);
                CFont::PrintString(RsGlobal.screenWidth * 0.5f, RsGlobal.screenHeight - nHeight + SCALE_HUD_Y(-25.0f),
                                   m_Message);
            }
        }

        CFont::SetDropShadowPosition(0);
    }
}

void CHud::DrawSuccessFailedMessage()
{
    static float complete_y_position = HUD_CENTER_Y(10.0f);

    // BigMessageInUse is 0 until the message starts, then counts frames: the message fades in while BigMessageX
    // runs to the right edge, stays 120 frames, then fades out and clears itself
    if (m_BigMessage[BIG_MESSAGE_COMPLETE][0])
    {
        if (BigMessageInUse[BIG_MESSAGE_COMPLETE] != 0.0f)
        {
            CFont::SetBackground(false, false);
            CFont::SetScale(SCALE_HUD_Y(1.8));
            CFont::SetProportional(true);
            CFont::SetJustify(false);
            CFont::SetOrientation(FO_CENTRE);
            CFont::SetCentreSize(SCALE_HUD_X(590.0f));
            CFont::SetFontStyle(FO_FONT_STYLE_HEADING);
            CFont::SetEdge(2);
            CFont::SetDropColor(CRGBA(0, 0, 0, BigMessageAlpha[BIG_MESSAGE_COMPLETE]));
            CFont::SetColor(HudColour.GetRGB(HUD_COLOUR_YELLOW, BigMessageAlpha[BIG_MESSAGE_COMPLETE]));

            if (BigMessageX[BIG_MESSAGE_COMPLETE] < RsGlobal.screenWidth - 20)
            {
                BigMessageX[BIG_MESSAGE_COMPLETE] += CTimer::GetTimeElapsedInMilliseconds() * 0.3f;
                BigMessageAlpha[BIG_MESSAGE_COMPLETE] += CTimer::GetTimeElapsedInMilliseconds() * 0.3f;

                if (BigMessageAlpha[BIG_MESSAGE_COMPLETE] > 255.0f)
                    BigMessageAlpha[BIG_MESSAGE_COMPLETE] = 255.0f;
            }
            else
            {
                BigMessageInUse[BIG_MESSAGE_COMPLETE] += CTimer::ms_fTimeStep;

                if (BigMessageInUse[BIG_MESSAGE_COMPLETE] >= 120.0f)
                {
                    BigMessageInUse[BIG_MESSAGE_COMPLETE] = 120.0f;
                    BigMessageAlpha[BIG_MESSAGE_COMPLETE] -= CTimer::GetTimeElapsedInMilliseconds() * 0.3f;
                }

                if (BigMessageAlpha[BIG_MESSAGE_COMPLETE] <= 0.0f)
                {
                    BigMessageAlpha[BIG_MESSAGE_COMPLETE] = 0.0f;
                    m_BigMessage[BIG_MESSAGE_COMPLETE][0] = 0;
                }
            }

            CFont::PrintString(RsGlobal.screenWidth / 2, complete_y_position, m_BigMessage[BIG_MESSAGE_COMPLETE]);
        }
        else
        {
            BigMessageX[BIG_MESSAGE_COMPLETE] = -60.0f;
            BigMessageInUse[BIG_MESSAGE_COMPLETE] = 1.0f;
            BigMessageAlpha[BIG_MESSAGE_COMPLETE] = 0.0f;

            if (m_BigMessage[BIG_MESSAGE_4][0] || m_BigMessage[BIG_MESSAGE_6][0])
                complete_y_position = RsGlobal.screenHeight / 2 - SCALE_HUD_Y(10.0f) + SCALE_HUD_Y(25.0f);
            else if (!m_BigMessage[BIG_MESSAGE_WASTED][0] &&
                     CFont::GetNumberLines(RsGlobal.screenWidth / 2, RsGlobal.screenHeight / 2 - SCALE_HUD_Y(10.0f),
                                           m_BigMessage[BIG_MESSAGE_COMPLETE]) >= 2)
                complete_y_position = RsGlobal.screenHeight / 2 + SCALE_HUD_Y(-10.0f) + SCALE_HUD_Y(-15.0f);
            else
                complete_y_position = HUD_CENTER_Y(10.0f);
        }
    }
    else
        BigMessageInUse[BIG_MESSAGE_COMPLETE] = 0.0f;
}

void CHud::DrawBustedWastedMessage()
{
    if (m_BigMessage[BIG_MESSAGE_WASTED][0])
    {
        static float wasted_y_position = HUD_CENTER_Y(30.0f);

        if (BigMessageInUse[BIG_MESSAGE_WASTED] == 0.0f)
        {
            BigMessageInUse[BIG_MESSAGE_WASTED] = 1.0f;
            BigMessageAlpha[BIG_MESSAGE_WASTED] = 0.0f;

            if (m_VehicleState != ZONE_OFF)
                m_VehicleState = ZONE_OFF;
            if (m_ZoneState != ZONE_OFF)
                m_ZoneState = ZONE_OFF;

            wasted_y_position = HUD_CENTER_Y(30.0f);
        }
        else
        {
            BigMessageAlpha[BIG_MESSAGE_WASTED] += CTimer::GetTimeElapsedInMilliseconds() * 0.4f;
            BigMessageAlpha[BIG_MESSAGE_WASTED] = MIN(BigMessageAlpha[BIG_MESSAGE_WASTED], 255.0f);

            CFont::SetBackground(false, false);
            CFont::SetScale(SCALE_HUD_Y(2.1f));
            CFont::SetProportional(true);
            CFont::SetJustify(false);
            CFont::SetOrientation(FO_CENTRE);
            CFont::SetFontStyle(FO_FONT_STYLE_BANK);
            CFont::SetEdge(3);
            CFont::SetDropColor(CRGBA(0, 0, 0, BigMessageAlpha[BIG_MESSAGE_WASTED]));
            CFont::SetColor(HudColour.GetRGB(HUD_COLOUR_WHITE, BigMessageAlpha[BIG_MESSAGE_WASTED]));

            CFont::PrintStringFromBottom(RsGlobal.screenWidth / 2, wasted_y_position, m_BigMessage[BIG_MESSAGE_WASTED]);
        }
    }
    else
        BigMessageInUse[BIG_MESSAGE_WASTED] = 0.0f;
}

void CHud::DrawOddJobMessage(Bool8 bBeforeFade)
{
    if (CTheScripts::bDrawOddJobTitleBeforeFade == bBeforeFade)
    {
        if (!m_BigMessage[BIG_MESSAGE_TITLE][0] && m_BigMessage[BIG_MESSAGE_5][0])
        {
            CFont::SetBackground(false, false);
            CFont::SetJustify(false);
            CFont::SetScale(SCALE_HUD_Y(1.35f));
            CFont::SetOrientation(FO_CENTRE);
            CFont::SetProportional(true);
            CFont::SetCentreSize(SCALE_HUD_X(350.0f));
            CFont::SetFontStyle(FO_FONT_STYLE_SPACEAGE);
            CFont::SetEdge(2);
            CFont::SetDropColor(CRGBA(0, 0, 0, 255));
            CFont::SetColor(HudColour.GetRGBA(HUD_COLOUR_YELLOW));
            CFont::PrintStringFromBottom(RsGlobal.screenWidth / 2, SCALE_HUD_Y(140.0f), m_BigMessage[BIG_MESSAGE_5]);
        }
    }

    if (bBeforeFade)
    {
        if (m_BigMessage[BIG_MESSAGE_7][0])
        {
            CFont::SetBackground(false, false);
            CFont::SetJustify(false);
            CFont::SetScale(SCALE_HUD_Y(1.8f));
            CFont::SetOrientation(FO_CENTRE);
            CFont::SetProportional(true);
            CFont::SetCentreSize(SCALE_HUD_X(500.0f));
            CFont::SetFontStyle(FO_FONT_STYLE_HEADING);
            CFont::SetEdge(2);
            CFont::SetDropColor(CRGBA(0, 0, 0, 255));
            CFont::SetColor(HudColour.GetRGBA(HUD_COLOUR_LIGHTBLUE));
            CFont::PrintString(RsGlobal.screenWidth / 2, SCALE_HUD_Y(60.0f), m_BigMessage[BIG_MESSAGE_7]);
        }

        if (m_BigMessage[BIG_MESSAGE_8][0])
        {
            CFont::SetBackground(false, false);
            CFont::SetJustify(true);
            CFont::SetScale(SCALE_HUD_Y(1.8f));
            CFont::SetOrientation(FO_CENTRE);
            CFont::SetProportional(true);
            CFont::SetCentreSize(SCALE_HUD_X(500.0f));
            CFont::SetFontStyle(FO_FONT_STYLE_HEADING);
            CFont::SetEdge(0);
            CFont::SetDropColor(CRGBA(0, 0, 0, 255));
            CFont::SetColor(HudColour.GetRGBA(HUD_COLOUR_LIGHTBLUE));
            CFont::PrintString(RsGlobal.screenWidth / 2,
                               CMaths::Max(RsGlobal.screenHeight * 0.025f, RsGlobal.screenHeight * 0.0f),
                               m_BigMessage[BIG_MESSAGE_8]);
        }

        if (m_BigMessage[BIG_MESSAGE_4][0])
        {
            CFont::SetBackground(false, false);
            CFont::SetJustify(false);
            CFont::SetScale(SCALE_HUD_Y(1.35f));
            CFont::SetOrientation(FO_CENTRE);
            CFont::SetProportional(true);
            CFont::SetCentreSize(SCALE_HUD_X(500.0f));
            CFont::SetFontStyle(FO_FONT_STYLE_SPACEAGE);
            CFont::SetEdge(2);
            CFont::SetDropColor(CRGBA(0, 0, 0, 255));
            CFont::SetColor(HudColour.GetRGBA(HUD_COLOUR_YELLOW));
            CFont::PrintString(RsGlobal.screenWidth / 2, SCALE_HUD_Y(155.0f), m_BigMessage[BIG_MESSAGE_4]);
        }

        if (OddJob2OffTimer > 0.0f)
            OddJob2OffTimer -= CTimer::GetTimeElapsedInMilliseconds();

        if (m_BigMessage[BIG_MESSAGE_6][0] && OddJob2OffTimer <= 0.0f)
        {
            // the message slides in from the right, stays 1.5 s, slides out to the left and then rests 5 s
            switch (OddJob2On)
            {
            case 0:
                OddJob2XOffset = 380.0f;
                OddJob2On = 1;
                break;
            case 1:
                if (OddJob2XOffset > 2.0f)
                {
                    float MoveAmount = OddJob2XOffset / 6.0f;
                    MoveAmount = MIN(MoveAmount, 40.0f);
                    OddJob2XOffset -= MoveAmount;
                }
                else
                {
                    OddJob2On = 2;
                    OddJob2Timer = 0;
                }
                break;
            case 2:
                OddJob2Timer += CTimer::GetTimeElapsedInMilliseconds();

                if (OddJob2Timer > 1500)
                    OddJob2On = 3;
                break;
            case 3:
            {
                float MoveAmount = OddJob2XOffset / 5.0f;
                MoveAmount = MAX(MoveAmount, 30.0f);
                OddJob2XOffset -= MoveAmount;

                if (OddJob2XOffset < -380.0f)
                {
                    OddJob2On = 0;
                    OddJob2OffTimer = 5000.0f;
                }
                break;
            }
            }

            if (!m_BigMessage[BIG_MESSAGE_TITLE][0])
            {
                CFont::SetBackground(false, false);
                CFont::SetScale(SCALE_HUD_Y(1.35f));
                CFont::SetOrientation(FO_CENTRE);
                CFont::SetProportional(true);
                CFont::SetCentreSize(SCALE_HUD_X(500.0f));

                CFont::SetFontStyle(FO_FONT_STYLE_SPACEAGE);
                CFont::SetEdge(2);
                CFont::SetDropColor(CRGBA(0, 0, 0, 255));

                CFont::SetColor(HudColour.GetRGBA(HUD_COLOUR_WHITE));
                CFont::PrintString(RsGlobal.screenWidth / 2, SCALE_HUD_Y(217.0f), m_BigMessage[BIG_MESSAGE_6]);
            }
        }
    }
}

void CHud::DrawMissionTitle()
{
    if (m_BigMessage[BIG_MESSAGE_TITLE][0])
    {
        if (BigMessageInUse[BIG_MESSAGE_TITLE] == 0.0f)
        {
            BigMessageX[BIG_MESSAGE_TITLE] = -60.0f;
            BigMessageInUse[BIG_MESSAGE_TITLE] = 1.0f;

            m_ZoneState = ZONE_OFF;
            m_ZoneFadeTimer = 0;

            SetHelpMessage(NULL, NULL, false, false, false, 0);
        }
        else
        {
            CFont::SetBackground(false, false);

            CFont::SetProportional(true);

            CFont::SetRightJustifyWrap(0.0f);
            CFont::SetOrientation(FO_RIGHT);
            CFont::SetFontStyle(FO_FONT_STYLE_HEADING);

            CFont::SetScale(SCALE_HUD_Y(1.3f));

            if (BigMessageX[BIG_MESSAGE_TITLE] < RsGlobal.screenWidth - 20)
            {
                BigMessageX[BIG_MESSAGE_TITLE] += CTimer::GetTimeElapsedInMilliseconds() * 0.3f;
                BigMessageAlpha[BIG_MESSAGE_TITLE] = 255.0f;
            }
            else
            {
                BigMessageInUse[BIG_MESSAGE_TITLE] += CTimer::ms_fTimeStep;

                if (BigMessageInUse[BIG_MESSAGE_TITLE] >= 120.0f)
                {
                    BigMessageInUse[BIG_MESSAGE_TITLE] = 120.0f;
                    BigMessageAlpha[BIG_MESSAGE_TITLE] -= CTimer::GetTimeElapsedInMilliseconds();
                }

                if (BigMessageAlpha[BIG_MESSAGE_TITLE] <= 0.0f)
                {
                    BigMessageAlpha[BIG_MESSAGE_TITLE] = 0.0f;
                    m_BigMessage[BIG_MESSAGE_TITLE][0] = 0;
                    BigMessageInUse[BIG_MESSAGE_TITLE] = 0.0f;
                }
            }

            CFont::SetEdge(2);
            CFont::SetDropColor(CRGBA(0, 0, 0, BigMessageAlpha[BIG_MESSAGE_TITLE]));

            CFont::SetColor(HudColour.GetRGB(HUD_COLOUR_YELLOW, BigMessageAlpha[BIG_MESSAGE_TITLE]));

            CFont::PrintStringFromBottom(
                CMaths::Min(HUD_RIGHT_X(20.0f), RsGlobal.screenWidth - RsGlobal.screenWidth * 0.0f),
                HUD_BOTTOM_Y(115.0f), m_BigMessage[BIG_MESSAGE_TITLE]);
            CFont::SetEdge(0);
        }
    }
    else
        BigMessageInUse[BIG_MESSAGE_TITLE] = 0.0f;
}

void CHud::Draw()
{
    if (CWeapon::ms_bTakePhoto || gMobileMenu.IsActive())
        return;

    if (gbCineyCamProcessedOnFrame == CTimer::m_FrameCounter)
        return;

    RwRenderStateSet(rwRENDERSTATETEXTUREFILTER, (void *)rwFILTERNEAREST);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEFOGENABLE, (void *)FALSE);

    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATETEXTUREFILTER, (void *)rwFILTERLINEAR);
    RwRenderStateSet(rwRENDERSTATETEXTUREADDRESS, (void *)rwTEXTUREADDRESSCLAMP);
    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, (void *)NULL);
    RwRenderStateSet(rwRENDERSTATESHADEMODE, (void *)rwSHADEMODEFLAT);

    RwRenderStateSet(rwRENDERSTATEALPHATESTFUNCTION, (void *)rwALPHATESTFUNCTIONGREATER);
    RwRenderStateSet(rwRENDERSTATEALPHATESTFUNCTIONREF, (void *)0);

    if (!TheCamera.m_WideScreenOn)
    {
        DrawCrossHairs();

#ifndef SAMP_BUILD
        if (!bScriptDontDisplayVehicleName)
            DrawVehicleName();

        if (!bDrawingVitalStats)
            DrawMissionTimers();
#endif
    }

    if (!bScriptDontDisplayRadar && !TheCamera.m_WideScreenOn)
    {
        CPad::GetPad(0)->GetDisplayScreenRecord();

#ifndef SAMP_BUILD
        bDrawingVitalStats = CPad::GetPad(0)->GetDisplayVitalStats(FindPlayerPed(-1));

        if (bDrawingVitalStats)
            DrawVitalStats();
#endif

        DrawRadar();

        static bool DisplayedHelperTextForTripSkip = false;

        if (CGameLogic::SkipCanBeActivated())
        {
            if (!DisplayedHelperTextForTripSkip)
                DisplayedHelperTextForTripSkip = true;
        }
        else
            DisplayedHelperTextForTripSkip = false;
    }

    if (m_Wants_To_Draw_3dMarkers && !TheCamera.m_WideScreenOn)
        CRadar::Draw3dMarkers();

    if (CTimer::m_UserPause)
        return;

    emu_GammaSet(true);

    if (!m_BigMessage[BIG_MESSAGE_COMPLETE][0])
    {
        if (CMenuSystem::NumMenusInUse())
            CMenuSystem::Process(-99);

        DrawScriptText(true);
    }

    if (CTheScripts::bDrawSubtitlesBeforeFade)
        DrawSubtitles();

    DrawOddJobMessage(true);
    DrawSuccessFailedMessage();
    DrawBustedWastedMessage();

    emu_GammaSet(false);
}

void CHud::DrawAfterFade()
{
    RwRenderStateSet(rwRENDERSTATETEXTUREFILTER, (void *)rwFILTERNEAREST);
    RwRenderStateSet(rwRENDERSTATETEXTUREADDRESS, (void *)rwTEXTUREADDRESSCLAMP);

    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)FALSE);

    if (CTimer::m_UserPause || CWeapon::ms_bTakePhoto)
        return;

    emu_GammaSet(true);

    if ((!FindPlayerVehicle(-1, false) || (FindPlayerVehicle(-1, false)->GetVehicleType() != VEHICLE_TYPE_PLANE &&
                                           FindPlayerVehicle(-1, false)->GetVehicleType() != VEHICLE_TYPE_HELI)) &&
        !CCutsceneMgr::IsCutsceneProcessing() && !gMobileMenu.IsActive() && !TheCamera.m_WideScreenOn &&
        !bScriptDontDisplayAreaName)
    {
        if (m_VehicleState == ZONE_OFF)
            DrawAreaName();
    }

    if (!m_BigMessage[BIG_MESSAGE_COMPLETE][0])
        DrawScriptText(false);

    emu_GammaSet(false);

    if (CPad::GetPad(0)->GetRightMouseButtonOn() && CHID::GetInputType() != HID_INPUT_TYPE_KEYBOARD)
        CTouchInterface::VisualizeAll(CPad::GetPad(0)->GetLeftMouseButtonOn());

    CTouchInterface::DrawAll(true);

    DrawHelpText();

    if (CWidgetButtonSkipCutscene *pWidgetButtonSkipCutscene =
            (CWidgetButtonSkipCutscene *)CTouchInterface::GetWidget(CTouchInterface::WIDGET_SKIP_CUTSCENE))
    {
        pWidgetButtonSkipCutscene->RenderExplicitly();
    }

    if (!CTheScripts::bDrawSubtitlesBeforeFade)
        DrawSubtitles();

    DrawMissionTitle();

    DrawOddJobMessage(false);
}

// The HUD items that fade (the wanted level, health lost, the money, the weapon), each with its own state and timers
// (ZONE_* states): a change fades the item in over a second, it stays ten seconds, then fades out. The fade out
// starts from 3000 while alpha is worked out of 1000, so the alpha returned stays above 255 for its first two
// seconds. ZONE_FORCE_ON keeps the item on, untimed.
float CHud::DrawFadeState(DRAW_FADE_STATE flag, RwBool change)
{
    int32 state;
    int32 timer, fadeTimer;
    float alpha = 255.0f;

    switch (flag)
    {
    case DS_WANTED:
        state = m_WantedState;
        timer = m_WantedTimer;
        fadeTimer = m_WantedFadeTimer;
        break;
    case DS_ENERGY_LOST:
        state = m_EnergyLostState;
        timer = m_EnergyLostTimer;
        fadeTimer = m_EnergyLostFadeTimer;
        break;
    case DS_DISPLAY_SCORE:
        state = m_DisplayScoreState;
        timer = m_DisplayScoreTimer;
        fadeTimer = m_DisplayScoreFadeTimer;
        break;
    case DS_WEAPON:
        state = m_WeaponState;
        timer = m_WeaponTimer;
        fadeTimer = m_WeaponFadeTimer;
        break;
    }

    if (change)
    {
        switch (state)
        {
        case ZONE_OFF:
            fadeTimer = 0;
            // fall through
        case ZONE_ON:
        case ZONE_FADEOUT:
            timer = 5;
            state = ZONE_FADEIN;
            break;
        }
    }

    switch (state)
    {
    case ZONE_OFF:
    case ZONE_FORCE_ON:
        break;
    default:
        switch (state)
        {
        case ZONE_FADEIN:
            fadeTimer += CTimer::GetTimeElapsedInMilliseconds();
            if (fadeTimer > 1000)
            {
                fadeTimer = 1000;
                state = ZONE_ON;
            }
            alpha = fadeTimer / 1000.0f * 255.0f;
            break;
        case ZONE_FADEOUT:
            fadeTimer -= CTimer::GetTimeElapsedInMilliseconds();
            if (fadeTimer < 0)
            {
                fadeTimer = 0;
                state = ZONE_OFF;
            }
            alpha = fadeTimer / 1000.0f * 255.0f;
            break;
        case ZONE_ON:
            fadeTimer = 1000;
            if (timer > 10000)
            {
                fadeTimer = 3000;
                state = ZONE_FADEOUT;
            }
            break;
        }
        timer += CTimer::GetTimeElapsedInMilliseconds();
        break;
    }

    switch (flag)
    {
    case DS_WANTED:
        m_WantedState = state;
        m_WantedTimer = timer;
        m_WantedFadeTimer = fadeTimer;
        break;
    case DS_ENERGY_LOST:
        m_EnergyLostState = state;
        m_EnergyLostTimer = timer;
        m_EnergyLostFadeTimer = fadeTimer;
        break;
    case DS_DISPLAY_SCORE:
        m_DisplayScoreState = state;
        m_DisplayScoreTimer = timer;
        m_DisplayScoreFadeTimer = fadeTimer;
        break;
    case DS_WEAPON:
        m_WeaponState = state;
        m_WeaponTimer = timer;
        m_WeaponFadeTimer = fadeTimer;
        break;
    }

    if (alpha < 0.0f)
        alpha = 0.0f;
    if (alpha > 255.0f)
        alpha = 255.0f;

    return alpha;
}
