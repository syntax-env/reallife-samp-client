#pragma once

#include "TouchInterface.h"
#include "../Maths/Rect.h"
#include "../Maths/Vector2D.h"
#include "../Renderer/sprite2d.h"

enum ButtonsWeCanAdjust
{
    AB_ENTER_CAR,
    AB_ATTACK,
    AB_VC_SHOOT,
    AB_VC_SHOOT_ALT,
    AB_SWAP_WEAPONS,
    AB_MISSION_START,
    AB_ACCELERATE,
    AB_BRAKE,
    AB_HANDBRAKE,
    AB_STEER_LEFT,
    AB_STEER_RIGHT,
    AB_HORN,
    AB_CAM_TOGGLE,
    AB_VEHICLE_SHOOT_LEFT,
    AB_VEHICLE_SHOOT_RIGHT,
    AB_CAR_SHOOT,
    AB_SPRINT_AND_SWIM,
    AB_PHONE,
    AB_HYDRAULICS,
    NUM_ADJUSTABLE_BUTTONS,
};

// the modes the screen edits, also each button's m_nAdjustmentModeFlags: from the DWARF, const ints at the original's
// AdjustableHUD.h:43-44 (not an enum)
const int ADJUSTMENT_MODE_ON_FOOT = 1;
const int ADJUSTMENT_MODE_IN_CAR = 2;
// name ours, not the original's (unconfirmed): the DWARF has no third constant, so a macro (no debug info)
#define ADJUSTMENT_MODE_BOTH (ADJUSTMENT_MODE_ON_FOOT | ADJUSTMENT_MODE_IN_CAR)

// what a touch started on (m_nInitialTouchID; name ours, not the original's (unconfirmed))
#define ADJUSTABLE_TOUCH_NONE (-1)
#define ADJUSTABLE_TOUCH_ON_FOOT 0
#define ADJUSTABLE_TOUCH_IN_CAR 1
#define ADJUSTABLE_TOUCH_SAVE 2
#define ADJUSTABLE_TOUCH_CANCEL 3
#define ADJUSTABLE_TOUCH_RESTORE_DEFAULTS 4

struct AdjustableButton
{
    CTouchInterface::WidgetIDs m_WidgetID;  // 0x0
    CTouchInterface::WidgetPositionIDs m_WidgetPositionID;  // 0x4
    CRect m_RectScreen;  // 0x8
    CSprite2d m_SpriteBackground;  // 0x18
    CSprite2d m_Sprite;  // 0x1c
    int m_nAdjustmentModeFlags;  // 0x20
    bool m_bShownAsRed;  // 0x24
    bool m_bEnabled;  // 0x25
};

class CAdjustableHUD
{
    static CAdjustableHUD *m_pInstance;
    int m_nAdjustmentMode;  // 0x0
    CRect m_RectOnFoot;  // 0x4
    CRect m_RectInCar;  // 0x14
    CRect m_RectCancel;  // 0x24
    CRect m_RectSave;  // 0x34
    CRect m_RectRestoreDefaults;  // 0x44
    CRect m_RectOverlapDialog;  // 0x54
    int m_nInitialTouchID;  // 0x64
    AdjustableButton m_AdjustableButtons[19];  // 0x68
    CRect m_SavedButtonPositions[19];  // 0x360
    int m_nSelectedButton;  // 0x490
    bool m_bMovedButton;  // 0x494
    bool m_bOverlappingDialog;  // 0x495
    bool m_bQueuedExit;  // 0x496
    CVector2D m_vecDragOffset;  // 0x498
    CVector2D m_vecDragAnchor;  // 0x4a0
    CVector2D m_vecCoords;  // 0x4a8
    void ConstrainToDraggableRegion(CVector2D &vecOrigin, float fSize);
    void EnableButtons();
    bool IsValidPosition(const CVector2D &vecOrigin, float fScale, CVector2D *pvecObstruction);
    void RestoreDefaults();
    void SaveToDisk();
    void SetTextures();
public:
    CAdjustableHUD();
    ~CAdjustableHUD();
    void Update();
    void Draw();
    int GetMode() { return m_nAdjustmentMode; }
    void RestoreButtonPositions();
    static CAdjustableHUD *GetInstance() { return m_pInstance; }
    static float GetTopAreaHeight();
    static void Toggle();
};
