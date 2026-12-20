#pragma once

#include "../Core/dma.h"
#include "Widget.h"
#include "../Maths/Rect.h"
#include "../Renderer/sprite2d.h"

class CPed;

class CWidgetPlayerInfo : public CWidget
{
    Int32 m_LastWanted;
    UInt32 m_LastBreathTime;
    CRect m_RectWeapon;
    float m_fSwipeLeftTime;
    float m_fSwipeRightTime;
    CSprite2d m_SpriteSwipe;
    bool m_bAltDrawingMode;

public:
    CWidgetPlayerInfo(const char *, const WidgetPosition &);
    virtual ~CWidgetPlayerInfo() {}
    virtual bool CoordsAreInsideWidget(const CVector2D &vecCoords, bool bUseExtraPaddingScale);
    virtual void Draw();
    void DrawAmmo(CPed *pPlayerPed, CRect RectWeapon, float fWeaponAlpha);
    virtual void DrawHelpIcon(const char *pszCharacters, float fX, float fY, float fHeight, int nAlpha);
    void DrawWanted();
    void DrawWeaponIcon(CPed *pPlayerPed, CRect RectWeapon, float fWeaponAlpha);
    virtual const char *GetName() { return "PlayerInfo"; }
    virtual bool IsHeldDown();
    virtual bool IsSwipedLeft();
    virtual bool IsSwipedRight();
    bool PassesDisplayConditions();
    void RenderArmorBar(Int32 Player, float fTop);
    void RenderBreathBar(Int32 Player, float fTop);
    void RenderHealthBar(Int32 Player, float fTop);
    virtual void Update();
};
