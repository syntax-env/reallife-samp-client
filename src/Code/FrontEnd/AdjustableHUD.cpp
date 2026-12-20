#include "AdjustableHUD.h"
#ifdef SAMP_BUILD
#include "samp_engine_hooks.h"
#endif
#include "Frontend.h"
#include "Widget.h"
#include "MobileSettings.h"
#include "../Core/fileMgr.h"
#include "../Core/player.h"
#include "../Peds/PlayerPed.h"
#include "../skeleton/skeleton.h"
#include "../Renderer/font.h"
#include "../Text/text.h"
#include "HID.h"
#include "../../OSWrapper/OS_BASE/LIB/LIBInput.h"
#include "../../OSWrapper/OS_BASE/OS/OSKeyboard.h"
#include "../../OSWrapper/OS_BASE/OS/OSPointer.h"
#include "../../OSWrapper/OS_BASE/OS/OSSystem.h"

// defined in MobileMenu.cpp
void PlayNavSound();
void PlaySelectSound();
void PlayBackSound();
void PlayErrorSound();
extern int lastDevice;
#include <stdio.h>
#include <string.h>

// the touch layout's 640x448 virtual screen: wide screens lose 30 units of width, and sizes on screens wider than
// 1.8 average the two scales
#define SCREEN_SCALE_X ((RsGlobal.screenWidth - (IsWideAspect() ? 30.0f : 0.0f)) / DEFAULT_HUD_WIDTH)
#define SCREEN_SCALE_Y HUD_MULT_Y
// a tap on a selected button steps it to the next size up, from the largest back to the smallest
#define NEXT_SCALE(cur, next) \
    if (fabsf(fButtonWidth - (cur)) < fSmallestDiff) \
    { \
        fSmallestDiff = fabsf(fButtonWidth - (cur)); \
        fNewScale = (next) * SCREEN_SCALE_X; \
    }
#define SCREEN_SCALE_SIZE \
    (SCREEN_WIDTH / SCREEN_HEIGHT > 1.8f ? (SCREEN_SCALE_X + SCREEN_SCALE_Y) * 0.5f : SCREEN_SCALE_X)

CTouchInterface::WidgetIDs WidgetIDs[NUM_ADJUSTABLE_BUTTONS] = {
    CTouchInterface::WIDGET_ENTER_CAR,
    CTouchInterface::WIDGET_ATTACK,
    CTouchInterface::WIDGET_VC_SHOOT,
    CTouchInterface::WIDGET_VC_SHOOT_ALT,
    CTouchInterface::WIDGET_SWAP_WEAPONS,
    CTouchInterface::WIDGET_MISSION_START,
    CTouchInterface::WIDGET_ACCELERATE,
    CTouchInterface::WIDGET_BRAKE,
    CTouchInterface::WIDGET_HANDBRAKE,
    CTouchInterface::WIDGET_VEHICLE_STEER_LEFT,
    CTouchInterface::WIDGET_VEHICLE_STEER_RIGHT,
    CTouchInterface::WIDGET_HORN,
    CTouchInterface::WIDGET_CAM_TOGGLE,
    CTouchInterface::WIDGET_VEHICLE_SHOOT_LEFT,
    CTouchInterface::WIDGET_VEHICLE_SHOOT_RIGHT,
    CTouchInterface::WIDGET_CAR_SHOOT,
    CTouchInterface::WIDGET_BUTTON_SPRINT,
    CTouchInterface::WIDGET_PHONE,
    CTouchInterface::WIDGET_HYDRAULICS,
};

CTouchInterface::WidgetPositionIDs PositionIDs[NUM_ADJUSTABLE_BUTTONS] = {
    CTouchInterface::WIDGET_POSITION_ENTER_CAR,
    CTouchInterface::WIDGET_POSITION_TARGETING_AND_ATTACK,
    CTouchInterface::WIDGET_POSITION_VC_SHOOT,
    CTouchInterface::WIDGET_POSITION_VC_SHOOT_ALT,
    CTouchInterface::WIDGET_POSITION_SWAP_WEAPONS,
    CTouchInterface::WIDGET_POSITION_MISSION_START_AND_MISSION_CANCEL,
    CTouchInterface::WIDGET_POSITION_ACCELERATE,
    CTouchInterface::WIDGET_POSITION_BRAKE,
    CTouchInterface::WIDGET_POSITION_HANDBRAKE_AND_AIR_SHOOT,
    CTouchInterface::WIDGET_POSITION_VEHICLE_STEER_LEFT,
    CTouchInterface::WIDGET_POSITION_VEHICLE_STEER_RIGHT,
    CTouchInterface::WIDGET_POSITION_HORN,
    CTouchInterface::WIDGET_POSITION_CAM_TOGGLE,
    CTouchInterface::WIDGET_POSITION_VEHICLE_SHOOT_LEFT,
    CTouchInterface::WIDGET_POSITION_VEHICLE_SHOOT_RIGHT,
    CTouchInterface::WIDGET_POSITION_CAR_SHOOT,
    CTouchInterface::WIDGET_POSITION_BUTTON_SPRINT_AND_SWIM,
    CTouchInterface::WIDGET_POSITION_PHONE,
    CTouchInterface::WIDGET_POSITION_HYDRAULICS,
};

int nAdjustmentModeFlags[NUM_ADJUSTABLE_BUTTONS] = {
    ADJUSTMENT_MODE_BOTH,    ADJUSTMENT_MODE_ON_FOOT, ADJUSTMENT_MODE_ON_FOOT, ADJUSTMENT_MODE_ON_FOOT,
    ADJUSTMENT_MODE_ON_FOOT, ADJUSTMENT_MODE_BOTH,    ADJUSTMENT_MODE_IN_CAR,  ADJUSTMENT_MODE_IN_CAR,
    ADJUSTMENT_MODE_IN_CAR,  ADJUSTMENT_MODE_IN_CAR,  ADJUSTMENT_MODE_IN_CAR,  ADJUSTMENT_MODE_IN_CAR,
    ADJUSTMENT_MODE_IN_CAR,  ADJUSTMENT_MODE_IN_CAR,  ADJUSTMENT_MODE_IN_CAR,  ADJUSTMENT_MODE_IN_CAR,
    ADJUSTMENT_MODE_ON_FOOT, ADJUSTMENT_MODE_ON_FOOT, ADJUSTMENT_MODE_IN_CAR,
};

CAdjustableHUD *CAdjustableHUD::m_pInstance;
static bool bUsedKeyboard;

void CAdjustableHUD::Toggle()
{
    if (m_pInstance)
    {
        delete m_pInstance;
        m_pInstance = NULL;
    }
    else
        m_pInstance = new CAdjustableHUD;
}

CAdjustableHUD::CAdjustableHUD()
{
    m_nAdjustmentMode = (FindPlayerPed(-1) && FindPlayerPed(-1)->GetPedState() == PED_DRIVING)
                            ? ADJUSTMENT_MODE_IN_CAR
                            : ADJUSTMENT_MODE_ON_FOOT;
    m_nSelectedButton = -1;
    m_nInitialTouchID = ADJUSTABLE_TOUCH_NONE;
    m_vecDragOffset = CVector2D(0.0f, 0.0f);
    m_bMovedButton = false;
    m_bOverlappingDialog = false;
    m_bQueuedExit = false;

    TextureDatabaseRuntime *pMobileDB = CTouchInterface::LoadTextureDB();
    for (int ndx = 0; ndx < NUM_ADJUSTABLE_BUTTONS; ndx++)
    {
        float fOriginX = 0.0f, fOriginY = 0.0f, fScaleX = 0.0f, fScaleY = 0.0f;
        CTouchInterface::GetWidgetPosition(PositionIDs[ndx], fOriginX, fOriginY, fScaleX, fScaleY);
        m_AdjustableButtons[ndx].m_RectScreen = CRect(fOriginX * SCREEN_SCALE_X - fScaleX * SCREEN_SCALE_SIZE,
                                                      fOriginY * SCREEN_SCALE_Y - fScaleY * SCREEN_SCALE_SIZE,
                                                      fOriginX * SCREEN_SCALE_X + fScaleX * SCREEN_SCALE_SIZE,
                                                      fOriginY * SCREEN_SCALE_Y + fScaleY * SCREEN_SCALE_SIZE);
        m_SavedButtonPositions[ndx] = m_AdjustableButtons[ndx].m_RectScreen;
        m_AdjustableButtons[ndx].m_WidgetID = WidgetIDs[ndx];
        m_AdjustableButtons[ndx].m_WidgetPositionID = PositionIDs[ndx];
        m_AdjustableButtons[ndx].m_bShownAsRed = false;
        m_AdjustableButtons[ndx].m_bEnabled = true;
        m_AdjustableButtons[ndx].m_nAdjustmentModeFlags = nAdjustmentModeFlags[ndx];
        m_AdjustableButtons[ndx].m_Sprite.SetTexture(
            (char *)CTouchInterface::GetWidgetTextureName(m_AdjustableButtons[ndx].m_WidgetID));
    }
    CTouchInterface::UnloadTextureDB(pMobileDB);
    Update();
}

CAdjustableHUD::~CAdjustableHUD()
{
    SaveToDisk();
}

void CAdjustableHUD::Update()
{
    EnableButtons();
    SetTextures();

    if (CTouchInterface::IsTouchDown(lastDevice) == true)
    {
        m_bOverlappingDialog = false;
        int x = 0, y = 0;
        LIB_PointerGetCoordinates(lastDevice, &x, &y, NULL);
        m_vecCoords = CVector2D(x, y);

        if (m_nInitialTouchID == ADJUSTABLE_TOUCH_NONE)
        {
            if (CWidget::IsInsideRect(m_vecCoords, m_RectSave) == true)
                m_nInitialTouchID = ADJUSTABLE_TOUCH_SAVE;
            else if (CWidget::IsInsideRect(m_vecCoords, m_RectCancel) == true)
                m_nInitialTouchID = ADJUSTABLE_TOUCH_CANCEL;
            else if (CWidget::IsInsideRect(m_vecCoords, m_RectRestoreDefaults) == true)
                m_nInitialTouchID = ADJUSTABLE_TOUCH_RESTORE_DEFAULTS;
            else if (CWidget::IsInsideRect(m_vecCoords, m_RectOnFoot) == true)
                m_nInitialTouchID = ADJUSTABLE_TOUCH_ON_FOOT;
            else if (CWidget::IsInsideRect(m_vecCoords, m_RectInCar) == true)
                m_nInitialTouchID = ADJUSTABLE_TOUCH_IN_CAR;
        }

        if (m_nSelectedButton == -1)
        {
            m_vecDragAnchor = m_vecCoords;
            for (int ndx = 0; ndx < NUM_ADJUSTABLE_BUTTONS; ndx++)
            {
                if (m_nAdjustmentMode & m_AdjustableButtons[ndx].m_nAdjustmentModeFlags)
                {
                    CVector2D vecClickDistance = m_AdjustableButtons[ndx].m_RectScreen.GetCenter() - m_vecCoords;
                    if (vecClickDistance.Magnitude() < m_AdjustableButtons[ndx].m_RectScreen.Width() * 0.5f)
                    {
                        m_nSelectedButton = ndx;
                        m_vecDragOffset = vecClickDistance;
                        m_bMovedButton = false;
                        break;
                    }
                }
            }
        }
        else
        {
            CRect RectScreen = m_AdjustableButtons[m_nSelectedButton].m_RectScreen;
            if (LIB_KeyboardPressed(KK_ARROWLEFT) || LIB_KeyboardPressed(KK_A))
            {
                RectScreen.left -= 1.0f;
                RectScreen.right -= 1.0f;
                bUsedKeyboard = true;
            }
            if (LIB_KeyboardPressed(KK_ARROWRIGHT) || LIB_KeyboardPressed(KK_D))
            {
                RectScreen.left += 1.0f;
                RectScreen.right += 1.0f;
                bUsedKeyboard = true;
            }
            if (LIB_KeyboardPressed(KK_ARROWUP) || LIB_KeyboardPressed(KK_W))
            {
                RectScreen.top -= 1.0f;
                RectScreen.bottom -= 1.0f;
                bUsedKeyboard = true;
            }
            if (LIB_KeyboardPressed(KK_ARROWDOWN) || LIB_KeyboardPressed(KK_S))
            {
                RectScreen.top += 1.0f;
                RectScreen.bottom += 1.0f;
                bUsedKeyboard = true;
            }
            if (bUsedKeyboard == true)
            {
                float fSize = m_AdjustableButtons[m_nSelectedButton].m_RectScreen.Width() * 0.5f;
                CVector2D vecCandidate = RectScreen.GetCenter();
                ConstrainToDraggableRegion(vecCandidate, fSize);
                if (IsValidPosition(vecCandidate, m_AdjustableButtons[m_nSelectedButton].m_RectScreen.Width(), NULL))
                    m_AdjustableButtons[m_nSelectedButton].m_RectScreen = CRect(vecCandidate, fSize);
            }

            if ((m_vecCoords - m_vecDragAnchor).Magnitude() > RsGlobal.screenWidth * 0.0025f)
                m_bMovedButton = true;

            if (m_bMovedButton)
            {
                float fSize = m_AdjustableButtons[m_nSelectedButton].m_RectScreen.Width() * 0.5f;
                CVector2D vecCandidate = m_vecCoords + m_vecDragOffset;
                ConstrainToDraggableRegion(vecCandidate, fSize);
                CVector2D vecObstruction(0.0f, 0.0f);
                if (IsValidPosition(vecCandidate, m_AdjustableButtons[m_nSelectedButton].m_RectScreen.Width(),
                                    &vecObstruction))
                    m_AdjustableButtons[m_nSelectedButton].m_RectScreen = CRect(vecCandidate, fSize);
                else
                {
                    // slide away from the button in the way until there's room
                    for (int ndx = 0; ndx < 100; ndx++)
                    {
                        CVector2D vecAngle = m_vecCoords + m_vecDragOffset - vecObstruction;
                        vecAngle.Normalise();
                        float fDistance = ndx * (RsGlobal.screenWidth * 0.002f);
                        CVector2D vecLerp = vecObstruction + vecAngle * fDistance;
                        ConstrainToDraggableRegion(vecLerp, fSize);
                        if (IsValidPosition(vecLerp, m_AdjustableButtons[m_nSelectedButton].m_RectScreen.Width(), NULL))
                        {
                            m_AdjustableButtons[m_nSelectedButton].m_RectScreen = CRect(vecLerp, fSize);
                            break;
                        }
                    }
                }
            }
        }
    }
    else
    {
        if (m_nInitialTouchID == ADJUSTABLE_TOUCH_SAVE && CWidget::IsInsideRect(m_vecCoords, m_RectSave) == true)
            m_bQueuedExit = true;
        else if ((m_nInitialTouchID == ADJUSTABLE_TOUCH_CANCEL &&
                  CWidget::IsInsideRect(m_vecCoords, m_RectCancel) == true) ||
                 CHID::IsReleased(HID_MAPPING_MENU_BACK) == true)
        {
            RestoreButtonPositions();
            m_bQueuedExit = true;
        }
        else if (m_nInitialTouchID == ADJUSTABLE_TOUCH_RESTORE_DEFAULTS &&
                 CWidget::IsInsideRect(m_vecCoords, m_RectRestoreDefaults) == true)
        {
            RestoreDefaults();
            PlaySelectSound();
        }
        else if (m_nInitialTouchID == ADJUSTABLE_TOUCH_ON_FOOT && CWidget::IsInsideRect(m_vecCoords, m_RectOnFoot))
        {
            if (m_nAdjustmentMode != ADJUSTMENT_MODE_ON_FOOT)
            {
                PlayNavSound();
                m_nAdjustmentMode = ADJUSTMENT_MODE_ON_FOOT;
            }
        }
        else if (m_nInitialTouchID == ADJUSTABLE_TOUCH_IN_CAR &&
                 CWidget::IsInsideRect(m_vecCoords, m_RectInCar) == true)
        {
            if (m_nAdjustmentMode != ADJUSTMENT_MODE_IN_CAR)
            {
                PlayNavSound();
                m_nAdjustmentMode = ADJUSTMENT_MODE_IN_CAR;
            }
        }
        m_nInitialTouchID = ADJUSTABLE_TOUCH_NONE;

        if (m_nSelectedButton != -1 && !m_bMovedButton)
        {
            if (bUsedKeyboard == true)
                bUsedKeyboard = false;
            else
            {
                float fNewScale = 0.0f;
                CRect RectButton = m_AdjustableButtons[m_nSelectedButton].m_RectScreen;
                float fButtonWidth = RectButton.Width() / SCREEN_SCALE_X * 0.5f;
                float fSmallestDiff = 999.9f;
                OSDeviceForm DeviceForm = OS_SystemForm();
                if (DeviceForm == OSDF_Phone)
                {
                    NEXT_SCALE(SCALE_LARGEST_PHONE, SCALE_SMALLEST)
                    NEXT_SCALE(SCALE_LARGEST, SCALE_LARGEST_PHONE)
                    NEXT_SCALE(SCALE_LARGER, SCALE_LARGEST)
                    NEXT_SCALE(SCALE_LARGE, SCALE_LARGER)
                    NEXT_SCALE(SCALE_MEDIUM, SCALE_LARGE)
                    NEXT_SCALE(SCALE_SMALL, SCALE_MEDIUM)
                    NEXT_SCALE(SCALE_SMALLER, SCALE_SMALL)
                    NEXT_SCALE(SCALE_SMALLEST, SCALE_SMALLER)
                }
                else
                {
                    NEXT_SCALE(SCALE_LARGEST, SCALE_SMALLEST)
                    NEXT_SCALE(SCALE_LARGER, SCALE_LARGEST)
                    NEXT_SCALE(SCALE_LARGE, SCALE_LARGER)
                    NEXT_SCALE(SCALE_MEDIUM, SCALE_LARGE)
                    NEXT_SCALE(SCALE_SMALL, SCALE_MEDIUM)
                    NEXT_SCALE(SCALE_SMALLER, SCALE_SMALL)
                    NEXT_SCALE(SCALE_SMALLEST, SCALE_SMALLER)
                }

                CRect RectCandidate(RectButton.GetCenter(), fNewScale);
                CVector2D vecCandidate = RectCandidate.GetCenter();
                ConstrainToDraggableRegion(vecCandidate, fNewScale);
                CVector2D vecObstruction(0.0f, 0.0f);
                if (IsValidPosition(vecCandidate, RectCandidate.Width(), &vecObstruction))
                    m_AdjustableButtons[m_nSelectedButton].m_RectScreen = CRect(vecCandidate, fNewScale);
                else
                {
                    CVector2D vecAngle = m_vecCoords - vecObstruction;
                    vecAngle.Normalise();
                    for (int ndx = 0; ndx < 100; ndx++)
                    {
                        float fDistance = ndx * (RsGlobal.screenWidth * 0.002f);
                        CVector2D vecLerp = vecObstruction + vecAngle * fDistance;
                        ConstrainToDraggableRegion(vecLerp, fNewScale);
                        if (IsValidPosition(vecLerp, RectCandidate.Width(), &vecObstruction))
                        {
                            m_AdjustableButtons[m_nSelectedButton].m_RectScreen = CRect(vecLerp, fNewScale);
                            break;
                        }
                    }
                }
            }
        }
        m_nSelectedButton = -1;
    }

    if (m_bQueuedExit)
    {
        // leave only once every button of both modes sits clear of the others
        for (int nModes = ADJUSTMENT_MODE_ON_FOOT; nModes <= ADJUSTMENT_MODE_IN_CAR; nModes++)
        {
            m_nAdjustmentMode = nModes;
            for (int ndx = 0; ndx < NUM_ADJUSTABLE_BUTTONS; ndx++)
            {
                m_nSelectedButton = ndx;
                if (m_AdjustableButtons[ndx].m_bEnabled &&
                    (m_AdjustableButtons[ndx].m_nAdjustmentModeFlags & m_nAdjustmentMode) &&
                    !IsValidPosition(m_AdjustableButtons[ndx].m_RectScreen.GetCenter(),
                                     m_AdjustableButtons[ndx].m_RectScreen.Width(), NULL))
                {
                    m_nSelectedButton = -1;
                    m_bOverlappingDialog = true;
                    m_bQueuedExit = false;
                    PlayErrorSound();
                    return;
                }
            }
        }
        Toggle();
        PlayBackSound();
    }

    if (LIB_KeyboardState(KK_ESCAPE) == OSPS_ButtonReleased)
    {
        RestoreButtonPositions();
        m_bQueuedExit = true;
    }
}

void CAdjustableHUD::Draw()
{
    float fScaleX = SCREEN_SCALE_X * 70.0f;
    float fScaleY = SCREEN_SCALE_X * 18.0f;

    m_RectOnFoot = CRect(SCREEN_SCALE_X * 320.0f - fScaleX * 3.1f, SCREEN_SCALE_Y * 70.0f - fScaleY,
                         SCREEN_SCALE_X * 320.0f - fScaleX * 0.1f, SCREEN_SCALE_Y * 70.0f + fScaleY);
    m_RectInCar = CRect(SCREEN_SCALE_X * 320.0f + fScaleX * 0.1f, SCREEN_SCALE_Y * 70.0f - fScaleY,
                        SCREEN_SCALE_X * 320.0f + fScaleX * 3.1f, SCREEN_SCALE_Y * 70.0f + fScaleY);
    m_RectRestoreDefaults = CRect(SCREEN_SCALE_X * 320.0f - fScaleX * 1.5f, SCREEN_SCALE_Y * 30.0f - fScaleY,
                                  SCREEN_SCALE_X * 320.0f + fScaleX * 1.5f, SCREEN_SCALE_Y * 30.0f + fScaleY);

    if (m_nAdjustmentMode == ADJUSTMENT_MODE_ON_FOOT)
        CSprite2d::DrawRect(m_RectOnFoot, CRGBA(240, 240, 240, 102), CRGBA(153, 204, 153, 102),
                            CRGBA(153, 204, 153, 50), CRGBA(153, 204, 153, 50));
    else
        CSprite2d::DrawRect(m_RectInCar, CRGBA(240, 240, 240, 102), CRGBA(153, 204, 153, 102), CRGBA(153, 204, 153, 50),
                            CRGBA(153, 204, 153, 50));

    CWidget::DrawTitleSafeArea();

    CFont::SetBackground(false, false);
    CFont::SetOrientation(FO_CENTRE);
    CFont::SetCentreSize(m_RectOnFoot.Width() * 0.875f);
    CFont::SetProportional(true);
    CFont::SetEdge(1);
    CFont::SetFontStyle(FO_FONT_STYLE_SPACEAGE);

    float fTextScale = m_RectOnFoot.Height() * 0.03f;
    CFont::SetScale(fTextScale);
    if (GxtChar *pString = TheText.Get("HUD_FOT"))
    {
        float fLength = CFont::GetStringWidth(pString, true, false);
        if (fLength > m_RectOnFoot.Width() * 0.875f)
        {
            fTextScale *= m_RectOnFoot.Width() * 0.875f / fLength;
            CFont::SetScale(fTextScale);
        }
    }
    if (GxtChar *pString = TheText.Get("HUD_VEH"))
    {
        float fLength = CFont::GetStringWidth(pString, true, false);
        if (fLength > m_RectInCar.Width() * 0.875f)
        {
            fTextScale *= m_RectInCar.Width() * 0.875f / fLength;
            CFont::SetScale(fTextScale);
        }
    }
    if (GxtChar *pString = TheText.Get("HUD_DEF"))
    {
        float fLength = CFont::GetStringWidth(pString, true, false);
        if (fLength > m_RectRestoreDefaults.Width() * 0.875f)
        {
            fTextScale *= m_RectRestoreDefaults.Width() * 0.875f / fLength;
            CFont::SetScale(fTextScale);
        }
    }

    CFont::SetColor(CRGBA(255, 255, 255, 255));
    CFont::SetDropColor(CRGBA(0, 0, 0, 255));
    CFont::PrintString(m_RectOnFoot.GetCenter().x, m_RectOnFoot.GetCenter().y - CFont::GetHeight(false) * 0.5f,
                       TheText.Get("HUD_FOT"));
    CFont::RenderFontBuffer();
    CFont::PrintString(m_RectInCar.GetCenter().x, m_RectInCar.GetCenter().y - CFont::GetHeight(false) * 0.5f,
                       TheText.Get("HUD_VEH"));
    CFont::RenderFontBuffer();
    CFont::PrintString(m_RectRestoreDefaults.GetCenter().x,
                       m_RectRestoreDefaults.GetCenter().y - CFont::GetHeight(false) * 0.5f, TheText.Get("HUD_DEF"));
    CFont::RenderFontBuffer();

    m_RectCancel = CRect(0.0f, RsGlobal.screenHeight - RsGlobal.screenHeight * 0.067f, RsGlobal.screenWidth * 0.1f,
                         RsGlobal.screenHeight);
    m_RectSave =
        CRect(RsGlobal.screenWidth - RsGlobal.screenWidth * 0.1f,
              RsGlobal.screenHeight - RsGlobal.screenHeight * 0.067f, RsGlobal.screenWidth, RsGlobal.screenHeight);

    CFont::SetFontStyle(FO_FONT_STYLE_BANK);
    fTextScale = m_RectSave.Height() * 0.0375f;
    CFont::SetScale(fTextScale);
    if (GxtChar *pString = TheText.Get("HUD_SAV"))
    {
        float fLength = CFont::GetStringWidth(pString, true, false);
        if (fLength > m_RectSave.Width() * 0.875f)
        {
            fTextScale *= m_RectSave.Width() * 0.875f / fLength;
            CFont::SetScale(fTextScale);
        }
    }
    if (GxtChar *pString = TheText.Get("HUD_CAN"))
    {
        float fLength = CFont::GetStringWidth(pString, true, false);
        if (fLength > m_RectCancel.Width() * 0.875f)
        {
            fTextScale *= m_RectCancel.Width() * 0.875f / fLength;
            CFont::SetScale(fTextScale);
        }
    }
    CFont::PrintString(m_RectSave.GetCenter().x, m_RectSave.GetCenter().y - CFont::GetHeight(false) * 0.5f,
                       TheText.Get("HUD_SAV"));
    CFont::RenderFontBuffer();
    CFont::PrintString(m_RectCancel.GetCenter().x, m_RectCancel.GetCenter().y - CFont::GetHeight(false) * 0.5f,
                       TheText.Get("HUD_CAN"));
    CFont::RenderFontBuffer();

    static CRGBA offColor(255, 80, 80, 255);
    static CRGBA highlightColor(240, 240, 240, 255);
    for (int ndx = 0; ndx < NUM_ADJUSTABLE_BUTTONS; ndx++)
    {
        if (m_AdjustableButtons[ndx].m_bEnabled &&
            (m_nAdjustmentMode & m_AdjustableButtons[ndx].m_nAdjustmentModeFlags))
        {
            CRect offsetRect = m_AdjustableButtons[ndx].m_RectScreen;
            offsetRect.left += 2.0f;
            offsetRect.top += 2.0f;
            offsetRect.right += 2.0f;
            offsetRect.bottom += 2.0f;
            if (m_AdjustableButtons[ndx].m_SpriteBackground.mpTexture)
            {
                m_AdjustableButtons[ndx].m_SpriteBackground.Draw(offsetRect, CRGBA(0, 0, 0, 255));
                m_AdjustableButtons[ndx].m_SpriteBackground.Draw(
                    m_AdjustableButtons[ndx].m_RectScreen,
                    m_AdjustableButtons[ndx].m_bShownAsRed
                        ? offColor
                        : (ndx == m_nSelectedButton ? highlightColor : CRGBA(255, 255, 255, 255)));
            }
            m_AdjustableButtons[ndx].m_Sprite.Draw(offsetRect, CRGBA(0, 0, 0, 255));
            m_AdjustableButtons[ndx].m_Sprite.Draw(
                m_AdjustableButtons[ndx].m_RectScreen,
                m_AdjustableButtons[ndx].m_bShownAsRed
                    ? offColor
                    : (ndx == m_nSelectedButton ? highlightColor : CRGBA(255, 255, 255, 255)));
        }
    }

    if (m_bOverlappingDialog)
    {
        m_RectOverlapDialog = CRect(RsGlobal.screenWidth * 0.5f - SCREEN_SCALE_X * 120.0f,
                                    RsGlobal.screenHeight * 0.5f - SCREEN_SCALE_X * 80.0f,
                                    RsGlobal.screenWidth * 0.5f + SCREEN_SCALE_X * 120.0f,
                                    RsGlobal.screenHeight * 0.5f + SCREEN_SCALE_X * 80.0f);
        CSprite2d::DrawRect(m_RectOverlapDialog, CRGBA(0, 0, 0, 64), CRGBA(0, 0, 0, 64), CRGBA(0, 0, 0, 192),
                            CRGBA(0, 0, 0, 192));

        CFont::SetFontStyle(FO_FONT_STYLE_SPACEAGE);
        CFont::SetCentreSize(m_RectOverlapDialog.Width() * 0.875f);
        CFont::SetColor(CRGBA(240, 240, 240, 255));
        CFont::SetDropColor(CRGBA(0, 0, 0, 255));
        float fTextScale = m_RectOverlapDialog.Height() * 0.00625f;
        CFont::SetScale(fTextScale);
        // the original measures the on-foot label here, not the message it prints below
        if (GxtChar *pString = TheText.Get("HUD_FOT"))
        {
            float fLength = CFont::GetStringWidth(pString, true, false);
            if (fLength > m_RectOverlapDialog.Width() * 0.875f)
            {
                fTextScale *= m_RectOverlapDialog.Width() * 0.875f / fLength;
                CFont::SetScale(fTextScale);
            }
        }
        CFont::PrintString(RsGlobal.screenWidth * 0.5f, RsGlobal.screenHeight * 0.5f - CFont::GetHeight(false) * 2.5f,
                           TheText.Get("HUD_OVR"));
        CFont::RenderFontBuffer();
    }
}

bool CAdjustableHUD::IsValidPosition(const CVector2D &vecOrigin, float fScale, CVector2D *pvecObstruction)
{
    float fClosestButton = 999999.9f;
    for (int ndx = 0; ndx < NUM_ADJUSTABLE_BUTTONS; ndx++)
    {
        if (ndx != m_nSelectedButton && m_AdjustableButtons[ndx].m_bEnabled &&
            (m_nAdjustmentMode & m_AdjustableButtons[ndx].m_nAdjustmentModeFlags))
        {
            float fOriginDistance = (m_AdjustableButtons[ndx].m_RectScreen.GetCenter() - vecOrigin).Magnitude();
            if (fOriginDistance < fScale * 0.5f + m_AdjustableButtons[ndx].m_RectScreen.Width() * 0.5f &&
                fOriginDistance < fClosestButton)
            {
                if (pvecObstruction)
                    *pvecObstruction = m_AdjustableButtons[ndx].m_RectScreen.GetCenter();
                fClosestButton = fOriginDistance;
            }
        }
    }
    return fClosestButton == 999999.9f;
}

void CAdjustableHUD::EnableButtons()
{
    m_AdjustableButtons[AB_VC_SHOOT].m_bShownAsRed = true;
    if (CTouchInterface::GetWidget(CTouchInterface::WIDGET_VC_SHOOT) &&
        CTouchInterface::GetWidget(CTouchInterface::WIDGET_VC_SHOOT)->GetCachedEnabled())
        m_AdjustableButtons[AB_VC_SHOOT].m_bShownAsRed = false;
    if (CTouchInterface::GetWidget(CTouchInterface::WIDGET_BUTTON_DIVE) &&
        CTouchInterface::GetWidget(CTouchInterface::WIDGET_BUTTON_DIVE)->GetCachedEnabled())
        m_AdjustableButtons[AB_VC_SHOOT].m_bShownAsRed = false;

    m_AdjustableButtons[AB_VC_SHOOT_ALT].m_bShownAsRed = true;
    if (CWidget *pWidgetVCShootAlt = CTouchInterface::GetWidget(CTouchInterface::WIDGET_VC_SHOOT_ALT))
        m_AdjustableButtons[AB_VC_SHOOT_ALT].m_bShownAsRed = !pWidgetVCShootAlt->GetCachedEnabled();

    m_AdjustableButtons[AB_SWAP_WEAPONS].m_bShownAsRed = true;
    CWidget *pWidgetSwapWeapons = CTouchInterface::GetWidget(CTouchInterface::WIDGET_SWAP_WEAPONS);
    if (pWidgetSwapWeapons && pWidgetSwapWeapons->GetCachedEnabled())
        m_AdjustableButtons[AB_SWAP_WEAPONS].m_bShownAsRed = false;

    m_AdjustableButtons[AB_MISSION_START].m_bShownAsRed = true;
    CWidget *pWidgetMissionStart = CTouchInterface::GetWidget(CTouchInterface::WIDGET_MISSION_START);
    CWidget *pWidgetMissionCancel = CTouchInterface::GetWidget(CTouchInterface::WIDGET_MISSION_CANCEL);
    CWidget *pWidgetMissionStartVigilante = CTouchInterface::GetWidget(CTouchInterface::WIDGET_MISSION_START_VIGILANTE);
    CWidget *pWidgetMissionCancelVigilante =
        CTouchInterface::GetWidget(CTouchInterface::WIDGET_MISSION_CANCEL_VIGILANTE);
    CWidget *pWidgetPurchase = CTouchInterface::GetWidget(CTouchInterface::WIDGET_PURCHASE);
    if ((pWidgetMissionStart && pWidgetMissionStart->GetCachedEnabled()) ||
        (pWidgetMissionCancel && pWidgetMissionCancel->GetCachedEnabled()) ||
        (pWidgetMissionStartVigilante && pWidgetMissionStartVigilante->GetCachedEnabled()) ||
        (pWidgetMissionCancelVigilante && pWidgetMissionCancelVigilante->GetCachedEnabled()) ||
        (pWidgetPurchase && pWidgetPurchase->GetCachedEnabled()))
        m_AdjustableButtons[AB_MISSION_START].m_bShownAsRed = false;

    CWidget *pWidgetVehicleShootLeft = CTouchInterface::GetWidget(CTouchInterface::WIDGET_VEHICLE_SHOOT_LEFT);
    CWidget *pWidgetVehicleTurretLeft = CTouchInterface::GetWidget(CTouchInterface::WIDGET_VEHICLE_TURRET_LEFT);
    m_AdjustableButtons[AB_VEHICLE_SHOOT_LEFT].m_bShownAsRed = true;
    if ((pWidgetVehicleShootLeft && pWidgetVehicleShootLeft->GetCachedEnabled()) ||
        (pWidgetVehicleTurretLeft && pWidgetVehicleTurretLeft->GetCachedEnabled()))
        m_AdjustableButtons[AB_VEHICLE_SHOOT_LEFT].m_bShownAsRed = false;

    CWidget *pWidgetVehicleShootRight = CTouchInterface::GetWidget(CTouchInterface::WIDGET_VEHICLE_SHOOT_RIGHT);
    CWidget *pWidgetVehicleTurretRight = CTouchInterface::GetWidget(CTouchInterface::WIDGET_VEHICLE_TURRET_RIGHT);
    m_AdjustableButtons[AB_VEHICLE_SHOOT_RIGHT].m_bShownAsRed = true;
    if ((pWidgetVehicleShootRight && pWidgetVehicleShootRight->GetCachedEnabled()) ||
        (pWidgetVehicleTurretRight && pWidgetVehicleTurretRight->GetCachedEnabled()))
        m_AdjustableButtons[AB_VEHICLE_SHOOT_RIGHT].m_bShownAsRed = false;

    m_AdjustableButtons[AB_STEER_LEFT].m_bShownAsRed = MobileSettings::Get(MS_SteerType) != MobileSettings::SM_DIGITAL;
    m_AdjustableButtons[AB_STEER_RIGHT].m_bShownAsRed = MobileSettings::Get(MS_SteerType) != MobileSettings::SM_DIGITAL;
    if (CTouchInterface::GetWidget(CTouchInterface::WIDGET_ZOOM_IN) &&
        CTouchInterface::GetWidget(CTouchInterface::WIDGET_ZOOM_IN)->GetCachedEnabled())
        m_AdjustableButtons[AB_STEER_LEFT].m_bShownAsRed = false;
    if (CTouchInterface::GetWidget(CTouchInterface::WIDGET_ZOOM_OUT) &&
        CTouchInterface::GetWidget(CTouchInterface::WIDGET_ZOOM_OUT)->GetCachedEnabled())
        m_AdjustableButtons[AB_STEER_RIGHT].m_bShownAsRed = false;

    m_AdjustableButtons[AB_ACCELERATE].m_bShownAsRed =
        MobileSettings::Get(MS_TouchLayout) != MobileSettings::TL_CLASSIC;
    m_AdjustableButtons[AB_BRAKE].m_bShownAsRed = MobileSettings::Get(MS_TouchLayout) != MobileSettings::TL_CLASSIC;
    m_AdjustableButtons[AB_SPRINT_AND_SWIM].m_bShownAsRed =
        MobileSettings::Get(MS_TouchLayout) != MobileSettings::TL_CLASSIC;
    m_AdjustableButtons[AB_HYDRAULICS].m_bShownAsRed = true;
    if (CTouchInterface::GetWidget(CTouchInterface::WIDGET_HYDRAULICS) &&
        CTouchInterface::GetWidget(CTouchInterface::WIDGET_HYDRAULICS)->GetCachedEnabled())
        m_AdjustableButtons[AB_HYDRAULICS].m_bShownAsRed = false;

    // with analog steering the steering buttons are the vehicle's guns
    if (MobileSettings::Get(MS_SteerType) != MobileSettings::SM_DIGITAL)
    {
        m_AdjustableButtons[AB_STEER_LEFT].m_bShownAsRed = m_AdjustableButtons[AB_VEHICLE_SHOOT_LEFT].m_bShownAsRed;
        m_AdjustableButtons[AB_STEER_RIGHT].m_bShownAsRed = m_AdjustableButtons[AB_VEHICLE_SHOOT_RIGHT].m_bShownAsRed;
        m_AdjustableButtons[AB_VEHICLE_SHOOT_LEFT].m_bShownAsRed = true;
        m_AdjustableButtons[AB_VEHICLE_SHOOT_RIGHT].m_bShownAsRed = true;
    }
}

void CAdjustableHUD::SetTextures()
{
    TextureDatabaseRuntime *pMobileDB = CTouchInterface::LoadTextureDB();

    CWidget *pWidgetAttack = CTouchInterface::GetWidget(CTouchInterface::WIDGET_ATTACK);
    CWidget *pWidgetDropItem = CTouchInterface::GetWidget(CTouchInterface::WIDGET_DROP_ITEM);
    if (pWidgetAttack && pWidgetAttack->GetCachedEnabled())
        m_AdjustableButtons[AB_ATTACK].m_Sprite.SetTexture((char *)pWidgetAttack->GetSpriteTextureName());
    else if (pWidgetDropItem && pWidgetDropItem->GetCachedEnabled())
        m_AdjustableButtons[AB_ATTACK].m_Sprite.SetTexture((char *)pWidgetDropItem->GetSpriteTextureName());
    else
        m_AdjustableButtons[AB_ATTACK].m_Sprite.SetTexture(
            (char *)CTouchInterface::GetWidgetTextureName(CTouchInterface::WIDGET_ENTER_TARGETING));

    CWidget *pWidgetDive = CTouchInterface::GetWidget(CTouchInterface::WIDGET_BUTTON_DIVE);
    CWidget *pWidgetVCShoot = CTouchInterface::GetWidget(CTouchInterface::WIDGET_VC_SHOOT);
    if (pWidgetDive && pWidgetDive->GetCachedEnabled())
        m_AdjustableButtons[AB_VC_SHOOT].m_Sprite.SetTexture((char *)pWidgetDive->GetSpriteTextureName());
    else if (pWidgetVCShoot && pWidgetVCShoot->GetCachedEnabled())
        m_AdjustableButtons[AB_VC_SHOOT].m_Sprite.SetTexture((char *)pWidgetVCShoot->GetSpriteTextureName());

    m_AdjustableButtons[AB_SWAP_WEAPONS].m_Sprite.SetTexture(
        (char *)CTouchInterface::GetWidgetTextureName(CTouchInterface::WIDGET_SWAP_WEAPONS));

    CWidget *pWidgetPurchase = CTouchInterface::GetWidget(CTouchInterface::WIDGET_PURCHASE);
    CWidget *pWidgetMissionCancel = CTouchInterface::GetWidget(CTouchInterface::WIDGET_MISSION_CANCEL);
    CWidget *pWidgetMissionCancelVigilante =
        CTouchInterface::GetWidget(CTouchInterface::WIDGET_MISSION_CANCEL_VIGILANTE);
    if (pWidgetPurchase && pWidgetPurchase->GetCachedEnabled())
        m_AdjustableButtons[AB_MISSION_START].m_Sprite.SetTexture((char *)pWidgetPurchase->GetSpriteTextureName());
    else if (pWidgetMissionCancel && pWidgetMissionCancel->GetCachedEnabled())
        m_AdjustableButtons[AB_MISSION_START].m_Sprite.SetTexture((char *)pWidgetMissionCancel->GetSpriteTextureName());
    else if (pWidgetMissionCancelVigilante && pWidgetMissionCancelVigilante->GetCachedEnabled())
        m_AdjustableButtons[AB_MISSION_START].m_Sprite.SetTexture(
            (char *)pWidgetMissionCancelVigilante->GetSpriteTextureName());
    else
        m_AdjustableButtons[AB_MISSION_START].m_Sprite.SetTexture(
            (char *)CTouchInterface::GetWidgetTextureName(CTouchInterface::WIDGET_MISSION_START));

    m_AdjustableButtons[AB_CAR_SHOOT].m_Sprite.SetTexture(
        (char *)CTouchInterface::GetWidgetTextureName(CTouchInterface::WIDGET_CAR_SHOOT));
    {
        CWidget *pWidgetNitro = CTouchInterface::GetWidget(CTouchInterface::WIDGET_NITRO);
        if (pWidgetNitro && pWidgetNitro->GetCachedEnabled())
            m_AdjustableButtons[AB_CAR_SHOOT].m_Sprite.SetTexture(
                (char *)CTouchInterface::GetWidgetTextureName(CTouchInterface::WIDGET_NITRO));
    }
    {
        CWidget *pWidgetRocket = CTouchInterface::GetWidget(CTouchInterface::WIDGET_ROCKET);
        if (pWidgetRocket && pWidgetRocket->GetCachedEnabled())
            m_AdjustableButtons[AB_CAR_SHOOT].m_Sprite.SetTexture(
                (char *)CTouchInterface::GetWidgetTextureName(CTouchInterface::WIDGET_ROCKET));
    }
    {
        CWidget *pWidgetCraneUp = CTouchInterface::GetWidget(CTouchInterface::WIDGET_CRANE_UP);
        if (pWidgetCraneUp && pWidgetCraneUp->GetCachedEnabled())
            m_AdjustableButtons[AB_CAR_SHOOT].m_Sprite.SetTexture(
                (char *)CTouchInterface::GetWidgetTextureName(CTouchInterface::WIDGET_CRANE_UP));
    }

    m_AdjustableButtons[AB_HANDBRAKE].m_Sprite.SetTexture(
        (char *)CTouchInterface::GetWidgetTextureName(CTouchInterface::WIDGET_HANDBRAKE));
    {
        CWidget *pWidgetCraneDown = CTouchInterface::GetWidget(CTouchInterface::WIDGET_CRANE_DOWN);
        if (pWidgetCraneDown && pWidgetCraneDown->GetCachedEnabled())
            m_AdjustableButtons[AB_HANDBRAKE].m_Sprite.SetTexture(
                (char *)CTouchInterface::GetWidgetTextureName(CTouchInterface::WIDGET_CRANE_DOWN));
    }
    {
        CWidget *pWidgetMagnet = CTouchInterface::GetWidget(CTouchInterface::WIDGET_MAGNET);
        if (pWidgetMagnet && pWidgetMagnet->GetCachedEnabled())
            m_AdjustableButtons[AB_HANDBRAKE].m_Sprite.SetTexture(
                (char *)CTouchInterface::GetWidgetTextureName(CTouchInterface::WIDGET_MAGNET));
    }

    CWidget *pWidgetDropCrane = CTouchInterface::GetWidget(CTouchInterface::WIDGET_DROP_CRANE);
    CWidget *pWidgetMinigameStart = CTouchInterface::GetWidget(CTouchInterface::WIDGET_MINIGAME_START);
    if (pWidgetDropCrane && pWidgetDropCrane->GetCachedEnabled() && m_nAdjustmentMode == ADJUSTMENT_MODE_ON_FOOT)
        m_AdjustableButtons[AB_ENTER_CAR].m_Sprite.SetTexture((char *)pWidgetDropCrane->GetSpriteTextureName());
    else if (pWidgetMinigameStart && pWidgetMinigameStart->GetCachedEnabled() &&
             m_nAdjustmentMode == ADJUSTMENT_MODE_ON_FOOT)
        m_AdjustableButtons[AB_ENTER_CAR].m_Sprite.SetTexture((char *)pWidgetMinigameStart->GetSpriteTextureName());
    else if (CWidget *pWidgetEnterCar = CTouchInterface::GetWidget(CTouchInterface::WIDGET_ENTER_CAR))
        m_AdjustableButtons[AB_ENTER_CAR].m_Sprite.SetTexture((char *)pWidgetEnterCar->GetSpriteTextureName());

    CWidget *pWidgetSwim = CTouchInterface::GetWidget(CTouchInterface::WIDGET_BUTTON_SWIM);
    if (pWidgetSwim && pWidgetSwim->GetCachedEnabled())
    {
        m_AdjustableButtons[AB_SPRINT_AND_SWIM].m_SpriteBackground.SetTexture("hud_circle");
        m_AdjustableButtons[AB_SPRINT_AND_SWIM].m_Sprite.SetTexture("hud_swim");
    }
    else
    {
        m_AdjustableButtons[AB_SPRINT_AND_SWIM].m_SpriteBackground.SetTexture("hud_circle");
        m_AdjustableButtons[AB_SPRINT_AND_SWIM].m_Sprite.SetTexture("sprint");
    }

    CWidget *pWidgetVehicleTurretLeft = CTouchInterface::GetWidget(CTouchInterface::WIDGET_VEHICLE_TURRET_LEFT);
    CWidget *pWidgetVehicleShootLeft = CTouchInterface::GetWidget(CTouchInterface::WIDGET_VEHICLE_SHOOT_LEFT);
    if (pWidgetVehicleTurretLeft && pWidgetVehicleTurretLeft->GetCachedEnabled())
        m_AdjustableButtons[AB_VEHICLE_SHOOT_LEFT].m_Sprite.SetTexture(
            (char *)pWidgetVehicleTurretLeft->GetSpriteTextureName());
    else if (pWidgetVehicleShootLeft)
        m_AdjustableButtons[AB_VEHICLE_SHOOT_LEFT].m_Sprite.SetTexture(
            (char *)pWidgetVehicleShootLeft->GetSpriteTextureName());

    CWidget *pWidgetVehicleTurretRight = CTouchInterface::GetWidget(CTouchInterface::WIDGET_VEHICLE_TURRET_RIGHT);
    CWidget *pWidgetVehicleShootRight = CTouchInterface::GetWidget(CTouchInterface::WIDGET_VEHICLE_SHOOT_RIGHT);
    if (pWidgetVehicleTurretRight && pWidgetVehicleTurretRight->GetCachedEnabled())
        m_AdjustableButtons[AB_VEHICLE_SHOOT_RIGHT].m_Sprite.SetTexture(
            (char *)pWidgetVehicleTurretRight->GetSpriteTextureName());
    else if (pWidgetVehicleShootRight)
        m_AdjustableButtons[AB_VEHICLE_SHOOT_RIGHT].m_Sprite.SetTexture(
            (char *)pWidgetVehicleShootRight->GetSpriteTextureName());

    if (MobileSettings::Get(MS_SteerType) == MobileSettings::SM_DIGITAL)
    {
        m_AdjustableButtons[AB_STEER_LEFT].m_Sprite.SetTexture("hud_left");
        m_AdjustableButtons[AB_STEER_RIGHT].m_Sprite.SetTexture("hud_right");
        m_AdjustableButtons[AB_VEHICLE_SHOOT_LEFT].m_Sprite.SetTexture("leftshoot");
        m_AdjustableButtons[AB_VEHICLE_SHOOT_RIGHT].m_Sprite.SetTexture("shoot");
    }
    else
    {
        m_AdjustableButtons[AB_STEER_LEFT].m_Sprite.SetTexture("leftshoot");
        m_AdjustableButtons[AB_STEER_RIGHT].m_Sprite.SetTexture("shoot");
        m_AdjustableButtons[AB_VEHICLE_SHOOT_LEFT].m_Sprite.SetTexture("hud_tank_left");
        m_AdjustableButtons[AB_VEHICLE_SHOOT_RIGHT].m_Sprite.SetTexture("hud_tank_right");
    }

    CWidget *pWidgetZoomIn = CTouchInterface::GetWidget(CTouchInterface::WIDGET_ZOOM_IN);
    CWidget *pWidgetZoomOut = CTouchInterface::GetWidget(CTouchInterface::WIDGET_ZOOM_OUT);
    if (pWidgetZoomIn && pWidgetZoomIn->GetCachedEnabled())
    {
        m_AdjustableButtons[AB_STEER_LEFT].m_SpriteBackground.SetTexture("");
        m_AdjustableButtons[AB_STEER_LEFT].m_Sprite.SetTexture("hud_plus");
    }
    if (pWidgetZoomOut && pWidgetZoomOut->GetCachedEnabled())
    {
        m_AdjustableButtons[AB_STEER_RIGHT].m_SpriteBackground.SetTexture("");
        m_AdjustableButtons[AB_STEER_RIGHT].m_Sprite.SetTexture("hud_minus");
    }

    CTouchInterface::UnloadTextureDB(pMobileDB);
}

void CAdjustableHUD::RestoreDefaults()
{
    CFileMgr::SetDirMyDocuments();
    u_native fid = CFileMgr::OpenFileForWriting("Adjustable.cfg");
    CFileMgr::CloseFile(fid);
    CFileMgr::SetDir("");
    CTouchInterface::LoadDefaultConfigFile();
    CTouchInterface::LoadFromFile("Adjustable.cfg", false);
    for (int ndx = 0; ndx < NUM_ADJUSTABLE_BUTTONS; ndx++)
    {
        if (m_AdjustableButtons[ndx].m_nAdjustmentModeFlags & m_nAdjustmentMode)
        {
            float fOriginX = 0.0f, fOriginY = 0.0f, fScaleX = 0.0f, fScaleY = 0.0f;
            CTouchInterface::GetWidgetPosition(PositionIDs[ndx], fOriginX, fOriginY, fScaleX, fScaleY);
            m_AdjustableButtons[ndx].m_RectScreen = CRect(fOriginX * SCREEN_SCALE_X - fScaleX * SCREEN_SCALE_SIZE,
                                                          fOriginY * SCREEN_SCALE_Y - fScaleY * SCREEN_SCALE_SIZE,
                                                          fOriginX * SCREEN_SCALE_X + fScaleX * SCREEN_SCALE_SIZE,
                                                          fOriginY * SCREEN_SCALE_Y + fScaleY * SCREEN_SCALE_SIZE);
        }
    }
#ifdef SAMP_BUILD
    SampHook_OnAdjustableHudAction(2);
#endif
}

void CAdjustableHUD::SaveToDisk()
{
    CTouchInterface::LoadDefaultConfigFile();
    CFileMgr::SetDirMyDocuments();
    u_native fid = CFileMgr::OpenFileForWriting("Adjustable.cfg");
    char szLine[512];
    strcpy(szLine, ";User defined touch control placement. This file contains only positions that have\n; been "
                   "modified by the user and is loaded on top of the defaults file.\n");
    CFileMgr::Write(fid, szLine, strlen(szLine));
    for (int ndx = 0; ndx < NUM_ADJUSTABLE_BUTTONS; ndx++)
    {
        float fOriginX = 0.0f, fOriginY = 0.0f, fScaleX = 0.0f, fScaleY = 0.0f;
        CTouchInterface::GetWidgetPosition(m_AdjustableButtons[ndx].m_WidgetPositionID, fOriginX, fOriginY, fScaleX,
                                           fScaleY);
        CRect RectDefault(fOriginX * SCREEN_SCALE_X - fScaleX * SCREEN_SCALE_SIZE,
                          fOriginY * SCREEN_SCALE_Y - fScaleY * SCREEN_SCALE_SIZE,
                          fOriginX * SCREEN_SCALE_X + fScaleX * SCREEN_SCALE_SIZE,
                          fOriginY * SCREEN_SCALE_Y + fScaleY * SCREEN_SCALE_SIZE);
        if (RectDefault == m_AdjustableButtons[ndx].m_RectScreen)
            continue;

        float fScale = m_AdjustableButtons[ndx].m_RectScreen.Width() / SCREEN_SCALE_X * 0.5f;
        float fSmallestDiff = 999.9f;
        char szScale[32];
        strcpy(szScale, "ERROR");
        if (fabsf(fScale - SCALE_LARGEST_PHONE) < fSmallestDiff)
        {
            fSmallestDiff = fabsf(fScale - SCALE_LARGEST_PHONE);
            strcpy(szScale, "SCALE_LARGEST_PHONE");
        }
        if (fabsf(fScale - SCALE_LARGEST) < fSmallestDiff)
        {
            fSmallestDiff = fabsf(fScale - SCALE_LARGEST);
            strcpy(szScale, "SCALE_LARGEST");
        }
        if (fabsf(fScale - SCALE_LARGER) < fSmallestDiff)
        {
            fSmallestDiff = fabsf(fScale - SCALE_LARGER);
            strcpy(szScale, "SCALE_LARGER");
        }
        if (fabsf(fScale - SCALE_LARGE) < fSmallestDiff)
        {
            fSmallestDiff = fabsf(fScale - SCALE_LARGE);
            strcpy(szScale, "SCALE_LARGE");
        }
        if (fabsf(fScale - SCALE_MEDIUM) < fSmallestDiff)
        {
            fSmallestDiff = fabsf(fScale - SCALE_MEDIUM);
            strcpy(szScale, "SCALE_MEDIUM");
        }
        if (fabsf(fScale - SCALE_SMALL) < fSmallestDiff)
        {
            fSmallestDiff = fabsf(fScale - SCALE_SMALL);
            strcpy(szScale, "SCALE_SMALL");
        }
        if (fabsf(fScale - SCALE_SMALLER) < fSmallestDiff)
        {
            fSmallestDiff = fabsf(fScale - SCALE_SMALLER);
            strcpy(szScale, "SCALE_SMALLER");
        }
        if (fabsf(fScale - SCALE_SMALLEST) < fSmallestDiff)
        {
            fSmallestDiff = fabsf(fScale - SCALE_SMALLEST);
            strcpy(szScale, "SCALE_SMALLEST");
        }
        sprintf(szLine, "PositionAndScale %d, %d, %s ; %s\n",
                (int)(m_AdjustableButtons[ndx].m_RectScreen.GetCenter().x / SCREEN_SCALE_X),
                (int)(m_AdjustableButtons[ndx].m_RectScreen.GetCenter().y / SCREEN_SCALE_Y), szScale,
                CTouchInterface::GetWidgetPositionName(m_AdjustableButtons[ndx].m_WidgetPositionID));
        CFileMgr::Write(fid, szLine, strlen(szLine));
    }
    CFileMgr::CloseFile(fid);
    CFileMgr::SetDir("");
    CTouchInterface::LoadFromFile("Adjustable.cfg", false);
    if (CTouchInterface::GetWidget(CTouchInterface::WIDGET_ENTER_CAR))
        CTouchInterface::RepositionAdjustableWidgets();
#ifdef SAMP_BUILD
    SampHook_OnAdjustableHudAction(0);
#endif
}

void CAdjustableHUD::RestoreButtonPositions()
{
    for (int ndx = 0; ndx < NUM_ADJUSTABLE_BUTTONS; ndx++)
        m_AdjustableButtons[ndx].m_RectScreen = m_SavedButtonPositions[ndx];
#ifdef SAMP_BUILD
    SampHook_OnAdjustableHudAction(1);
#endif
}

void CAdjustableHUD::ConstrainToDraggableRegion(CVector2D &vecOrigin, float fSize)
{
    vecOrigin.x = CMaths::Min(CMaths::Max(vecOrigin.x, RsGlobal.screenWidth * 0.0f + fSize),
                              RsGlobal.screenWidth - RsGlobal.screenWidth * 0.0f - fSize);
    float fBottom = CMaths::Min(RsGlobal.screenHeight - fSize - RsGlobal.screenHeight * 0.067f,
                                RsGlobal.screenHeight - RsGlobal.screenHeight * 0.0f - fSize);
    vecOrigin.y = CMaths::Min(CMaths::Max(vecOrigin.y, GetTopAreaHeight() + fSize), fBottom);
}

float CAdjustableHUD::GetTopAreaHeight()
{
    float fOriginX = 0.0f, fOriginY = 0.0f, fScaleX = 0.0f, fScaleY = 0.0f;
    CTouchInterface::GetWidgetPosition(CTouchInterface::WIDGET_POSITION_PLAYER_INFO, fOriginX, fOriginY, fScaleX,
                                       fScaleY);
    // the player info widget is square: its vertical size is fScaleX too (only the top edge is used)
    CRect RectScreen(fOriginX * SCREEN_SCALE_X - fScaleX, fOriginY * SCREEN_SCALE_Y - fScaleX,
                     fOriginX * SCREEN_SCALE_X + fScaleX, fOriginY * SCREEN_SCALE_Y + fScaleX);
    return RectScreen.top;
}
