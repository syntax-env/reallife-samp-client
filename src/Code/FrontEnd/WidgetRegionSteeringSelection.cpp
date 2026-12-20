#include "WidgetRegionSteeringSelection.h"
#include "Frontend.h"
#include "HID.h"
#include "MobileSettings.h"
#include "TouchInterface.h"
#include "../Renderer/font.h"
#include "../Text/text.h"
#include "../skeleton/skeleton.h"
#include "../../OSWrapper/OS_BASE/LIB/LIBInput.h"
#include "../../OSWrapper/OS_BASE/OS/OSTime.h"

CWidgetRegionSteeringSelection::CWidgetRegionSteeringSelection(const char *pszSprite, const WidgetPosition &WidgetPos)
    : CWidgetRegion(pszSprite, WidgetPos, WIDGET_FLAG_ALT_INPUT_BACK, HID_MAPPING_UNKNOWN)
{
    SetTexture(mSpriteOverlay, (char *)"white", true);

    m_nCurrentSelection = m_nInitialSelection = -1;

    SetTexture(mSpriteNub, (char *)"hud_analognub", true);
    SetTexture(mSpriteCircle, (char *)"hud_circle", true);

    SetTexture(mSpriteLeft, (char *)"hud_left", true);
    SetTexture(mSpriteRight, (char *)"hud_right", true);

    SetTexture(mSpriteArrow, (char *)"Arrow", true);

    BuildRects();
}

void CWidgetRegionSteeringSelection::BuildRects()
{
    float fGap = 1.0f;
    float fClientHeight = m_RectScreen.Height() - 4.0f;

    mTitle =
        CRect(m_RectScreen.left, m_RectScreen.bottom, m_RectScreen.right, m_RectScreen.bottom + fClientHeight * 0.175f);
    mInfo = CRect(m_RectScreen.left, mTitle.top + fGap, m_RectScreen.right, mTitle.top + fGap + fClientHeight * 0.1f);
    mAnalogSelection =
        CRect(m_RectScreen.left, mInfo.top + fGap, m_RectScreen.right, mInfo.top + fGap + fClientHeight * 0.275f);
    mDigitalSelection = CRect(m_RectScreen.left, mAnalogSelection.top + fGap, m_RectScreen.right,
                              mAnalogSelection.top + fGap + fClientHeight * 0.225f);
    mFlickSelection = CRect(m_RectScreen.left, mDigitalSelection.top + fGap, m_RectScreen.right,
                            mDigitalSelection.top + fGap + fClientHeight * 0.225f);
}

void CWidgetRegionSteeringSelection::Draw()
{
    if (m_Color.alpha)
    {
        float fAlpha = m_Color.alpha / 255.0f;

        float fEdge = m_RectScreen.Width() * 0.035f;

        CSprite2d::DrawRectXLU(mTitle, CRGBA(0, 0, 0, fAlpha * 150.0f), CRGBA(0, 0, 0, fAlpha * 150.0f),
                               CRGBA(0, 0, 0, fAlpha * 255.0f), CRGBA(0, 0, 0, fAlpha * 255.0f));
        CSprite2d::DrawRectXLU(mInfo, CRGBA(0, 0, 0, fAlpha * 150.0f), CRGBA(0, 0, 0, fAlpha * 150.0f),
                               CRGBA(0, 0, 0, fAlpha * 255.0f), CRGBA(0, 0, 0, fAlpha * 255.0f));
        CSprite2d::DrawRectXLU(mAnalogSelection, CRGBA(0, 0, 0, fAlpha * 150.0f), CRGBA(0, 0, 0, fAlpha * 150.0f),
                               CRGBA(0, 0, 0, fAlpha * 255.0f), CRGBA(0, 0, 0, fAlpha * 255.0f));
        CSprite2d::DrawRectXLU(mDigitalSelection, CRGBA(0, 0, 0, fAlpha * 150.0f), CRGBA(0, 0, 0, fAlpha * 150.0f),
                               CRGBA(0, 0, 0, fAlpha * 255.0f), CRGBA(0, 0, 0, fAlpha * 255.0f));
        CSprite2d::DrawRectXLU(mFlickSelection, CRGBA(0, 0, 0, fAlpha * 150.0f), CRGBA(0, 0, 0, fAlpha * 150.0f),
                               CRGBA(0, 0, 0, fAlpha * 255.0f), CRGBA(0, 0, 0, fAlpha * 255.0f));

        CFont::SetBackground(false, false);
        CFont::SetWrapx(RsGlobal.screenWidth);
        CFont::SetCentreSize(SCALE_HUD_X(DEFAULT_HUD_WIDTH));
        CFont::SetProportional(true);
        CFont::SetColor(CRGBA(255, 255, 255, fAlpha * 255.0f));
        CFont::SetDropColor(CRGBA(0, 0, 0, fAlpha * 255.0f));
        CFont::SetEdge(1);
        CFont::SetOrientation(FO_LEFT);

        CFont::SetFontStyle(FO_FONT_STYLE_BANK);

        float fTextScale = mTitle.Height() * 0.0265f;
        CFont::SetScale(fTextScale);

        float fWidthLimit = m_RectScreen.Width() - fEdge * 2.0f;

        float fWidth = CFont::GetStringWidth(TheText.Get("STR_HEA"), true, false);

        if (fWidth > fWidthLimit)
            CFont::SetScale(fTextScale * (fWidthLimit / fWidth));

        CFont::PrintString(mTitle.left + fEdge, mTitle.GetCenter().y - CFont::GetHeight(false) * 0.5f,
                           TheText.Get("STR_HEA"));
        CFont::RenderFontBuffer();

        CFont::SetFontStyle(FO_FONT_STYLE_STANDARD);

        fTextScale = mTitle.Height() * 0.015f;
        CFont::SetScale(fTextScale);

        fWidthLimit = m_RectScreen.Width() - fEdge * 2.0f;

        fWidth = CFont::GetStringWidth(TheText.Get("STR_TXT"), true, false);

        if (fWidth > fWidthLimit)
            CFont::SetScale(fTextScale * (fWidthLimit / fWidth));

        CFont::PrintString(mInfo.left + fEdge, mInfo.GetCenter().y - CFont::GetHeight(false) * 0.5f,
                           TheText.Get("STR_TXT"));
        CFont::RenderFontBuffer();

        CFont::SetFontStyle(FO_FONT_STYLE_SPACEAGE);

        fTextScale = mTitle.Height() * 0.0165f;
        CFont::SetScale(fTextScale);

        fWidthLimit = m_RectScreen.Width() * 0.62f;

        fWidth = CFont::GetStringWidth(TheText.Get("STR_A"), true, false);

        if (fWidth > fWidthLimit)
        {
            fTextScale *= fWidthLimit / fWidth;
            CFont::SetScale(fTextScale);
        }

        fWidth = CFont::GetStringWidth(TheText.Get("STR_B"), true, false);

        if (fWidth > fWidthLimit)
        {
            fTextScale *= fWidthLimit / fWidth;
            CFont::SetScale(fTextScale);
        }

        fWidth = CFont::GetStringWidth(TheText.Get("STR_F"), true, false);

        if (fWidth > fWidthLimit)
        {
            fTextScale *= fWidthLimit / fWidth;
            CFont::SetScale(fTextScale);
        }

        CFont::PrintString(mAnalogSelection.left + fEdge, mAnalogSelection.bottom + mAnalogSelection.Height() * 0.1f,
                           TheText.Get("STR_A"));
        CFont::RenderFontBuffer();

        CFont::PrintString(mDigitalSelection.left + fEdge, mDigitalSelection.bottom + mDigitalSelection.Height() * 0.1f,
                           TheText.Get("STR_B"));
        CFont::RenderFontBuffer();

        CFont::PrintString(mFlickSelection.left + fEdge, mFlickSelection.bottom + mFlickSelection.Height() * 0.1f,
                           TheText.Get("STR_F"));
        CFont::RenderFontBuffer();

        CFont::SetFontStyle(FO_FONT_STYLE_STANDARD);

        fTextScale = mDigitalSelection.Height() * 0.05f * 0.65f * 0.25f;
        CFont::SetScale(fTextScale);

        const char *pszTitles[3] = {"STR_ANA", "STR_BUT", "STR_FLI"};

        CFont::SetWrapx(m_RectScreen.left + m_RectScreen.Width() * 0.65f);

        for (int ndx = 0; ndx < 3; ndx++)
        {
            while (true)
            {
                int nLines = CFont::GetNumberLines(mDigitalSelection.left + fEdge,
                                                   mDigitalSelection.bottom + mDigitalSelection.Height() * 0.35f,
                                                   TheText.Get(pszTitles[ndx]));

                if (nLines * CFont::GetHeight(false) < mDigitalSelection.Height() * 0.575f)
                    break;

                fTextScale *= 0.98f;
                CFont::SetScale(fTextScale);
            }
        }

        CFont::SetColor(CRGBA(128, 128, 128, fAlpha * 255.0f));

        CFont::PrintString(mAnalogSelection.left + fEdge, mAnalogSelection.bottom + mAnalogSelection.Height() * 0.395f,
                           TheText.Get("STR_ANA"));
        CFont::RenderFontBuffer();

        CFont::PrintString(mDigitalSelection.left + fEdge,
                           mDigitalSelection.bottom + mDigitalSelection.Height() * 0.395f, TheText.Get("STR_BUT"));
        CFont::RenderFontBuffer();

        CFont::PrintString(mFlickSelection.left + fEdge, mFlickSelection.bottom + mFlickSelection.Height() * 0.395f,
                           TheText.Get("STR_FLI"));
        CFont::RenderFontBuffer();

        DrawButtons();

        switch (m_nCurrentSelection)
        {
        case MobileSettings::SM_ANALOG:
            mSpriteOverlay.Draw(mAnalogSelection, CRGBA(255, 255, 255, fAlpha * 75.0f));
            break;
        case MobileSettings::SM_DIGITAL:
            mSpriteOverlay.Draw(mDigitalSelection, CRGBA(255, 255, 255, fAlpha * 75.0f));
            break;
        case MobileSettings::SM_FLICK:
            mSpriteOverlay.Draw(mFlickSelection, CRGBA(255, 255, 255, fAlpha * 75.0f));
            break;
        }
    }
}

void CWidgetRegionSteeringSelection::DrawButtons()
{
    float fAlpha = m_Color.alpha / 255.0f;
    float fButtonScale = mDigitalSelection.Height() * 0.325f;
    float fPadding = mDigitalSelection.Width() * 0.035f;

    CRect RectRight(mDigitalSelection.right - fPadding - fButtonScale * 2.0f,
                    mDigitalSelection.GetCenter().y - fButtonScale, mDigitalSelection.right - fPadding,
                    mDigitalSelection.GetCenter().y + fButtonScale);

    mSpriteRight.Draw(RectRight, CRGBA(255, 255, 255, fAlpha * 255.0f));
    mSpriteRight.Draw(RectRight, CRGBA(255, 255, 255, fAlpha * 255.0f));

    CRect RectLeft(mDigitalSelection.right - fPadding * 1.5f - fButtonScale * 4.0f,
                   mDigitalSelection.GetCenter().y - fButtonScale,
                   mDigitalSelection.right - fPadding * 1.5f - fButtonScale * 2.0f,
                   mDigitalSelection.GetCenter().y + fButtonScale);

    mSpriteLeft.Draw(RectLeft, CRGBA(255, 255, 255, fAlpha * 255.0f));
    mSpriteLeft.Draw(RectLeft, CRGBA(255, 255, 255, fAlpha * 255.0f));

    float fCenterX = RectRight.GetCenter().x;

    fButtonScale = mDigitalSelection.Height() * 0.26f;

    RectRight = CRect(fCenterX - fButtonScale, mFlickSelection.GetCenter().y - fButtonScale, fCenterX + fButtonScale,
                      mFlickSelection.GetCenter().y + fButtonScale);

    fCenterX = RectLeft.GetCenter().x;

    mSpriteArrow.DrawRotated(RectRight, 0.0f, CRGBA(255, 255, 255, fAlpha * 255.0f));

    RectLeft = CRect(fCenterX - fButtonScale, mFlickSelection.GetCenter().y - fButtonScale, fCenterX + fButtonScale,
                     mFlickSelection.GetCenter().y + fButtonScale);

    mSpriteArrow.DrawRotated(RectLeft, 3.14f, CRGBA(255, 255, 255, fAlpha * 255.0f));

    float fAnalogScale = mAnalogSelection.Height() * 0.4125f;
    float fNubScale = mAnalogSelection.Height() * 0.15f;

    fCenterX = (RectLeft.GetCenter().x + RectRight.GetCenter().x) * 0.5f;

    CRect RectAnalog(fCenterX - fAnalogScale, mAnalogSelection.GetCenter().y - fAnalogScale, fCenterX + fAnalogScale,
                     mAnalogSelection.GetCenter().y + fAnalogScale);

    mSpriteCircle.Draw(RectAnalog, CRGBA(255, 255, 255, fAlpha * 255.0f));
    mSpriteCircle.Draw(RectAnalog, CRGBA(255, 255, 255, fAlpha * 255.0f));

    CRect RectNub(RectAnalog.left + RectAnalog.Width() * 0.35f - fNubScale,
                  RectAnalog.bottom + RectAnalog.Height() * 0.35f - fNubScale,
                  RectAnalog.left + RectAnalog.Width() * 0.35f + fNubScale,
                  RectAnalog.bottom + RectAnalog.Height() * 0.35f + fNubScale);

    mSpriteNub.Draw(RectNub, CRGBA(255, 255, 255, fAlpha * 255.0f));
    mSpriteNub.Draw(RectNub, CRGBA(255, 255, 255, fAlpha * 255.0f));
}

// The selections are MobileSettings' steering modes (CPad sets MS_SteerType from GetCurrentSelection), -1 for none: the
// one touched first, kept while the touch stays on it
void CWidgetRegionSteeringSelection::OnInitialTouch()
{
    if (mAnalogSelection.IsInside(CTouchInterface::GetTouchPosition(m_nTouchIndex)))
        m_nInitialSelection = MobileSettings::SM_ANALOG;
    else if (mDigitalSelection.IsInside(CTouchInterface::GetTouchPosition(m_nTouchIndex)))
        m_nInitialSelection = MobileSettings::SM_DIGITAL;
    else if (mFlickSelection.IsInside(CTouchInterface::GetTouchPosition(m_nTouchIndex)))
        m_nInitialSelection = MobileSettings::SM_FLICK;
    else
        m_nInitialSelection = -1;
}

void CWidgetRegionSteeringSelection::Update()
{
    BuildRects();

    ManageAlpha();

    CWidgetRegion::Update();

    if (!m_bEnabled)
        return;

    if (this == m_pInitialTouchWidget[m_nTouchIndex])
    {
        if (IsTouched(NULL) == true)
        {
            if (m_nInitialSelection == MobileSettings::SM_ANALOG &&
                mAnalogSelection.IsInside(CTouchInterface::GetTouchPosition(m_nTouchIndex)))
                m_nCurrentSelection = MobileSettings::SM_ANALOG;
            else if (m_nInitialSelection == MobileSettings::SM_DIGITAL &&
                     mDigitalSelection.IsInside(CTouchInterface::GetTouchPosition(m_nTouchIndex)))
                m_nCurrentSelection = MobileSettings::SM_DIGITAL;
            else if (m_nInitialSelection == MobileSettings::SM_FLICK &&
                     mFlickSelection.IsInside(CTouchInterface::GetTouchPosition(m_nTouchIndex)))
                m_nCurrentSelection = MobileSettings::SM_FLICK;
            else
                m_nCurrentSelection = -1;
        }
        else if (!IsReleased(NULL))
        {
            m_nCurrentSelection = -1;
        }
    }

    static float fLastAnalogtime;

    if (CHID::Implements(HID_MAPPING_MENU_UP) || CHID::Implements(HID_MAPPING_MENU_DOWN) ||
        CHID::Implements(HID_MAPPING_PED_MOVE_Y) == true)
    {
        if (CHID::Replaces(HID_MAPPING_MENU_UP) || CHID::Replaces(HID_MAPPING_MENU_DOWN) ||
            CHID::Replaces(HID_MAPPING_PED_MOVE_Y) == true)
            m_nCurrentSelection = CMaths::Max(m_nCurrentSelection, 0.0f);

        if (CHID::IsReleased(HID_MAPPING_MENU_UP) ||
            (OS_TimeAccurate() - fLastAnalogtime > 0.25 && CHID::IsPressedNegative(HID_MAPPING_PED_MOVE_Y) == true))
        {
            m_nCurrentSelection--;

            fLastAnalogtime = OS_TimeAccurate();

            if (m_nCurrentSelection < 0)
                m_nCurrentSelection = MobileSettings::SM_FLICK;
        }

        if (CHID::IsReleased(HID_MAPPING_MENU_DOWN) ||
            (OS_TimeAccurate() - fLastAnalogtime > 0.25 && CHID::IsPressedPositive(HID_MAPPING_PED_MOVE_Y) == true))
        {
            m_nCurrentSelection++;

            fLastAnalogtime = OS_TimeAccurate();

            if (m_nCurrentSelection >= MobileSettings::SM_MAX)
                m_nCurrentSelection = MobileSettings::SM_ANALOG;
        }
    }
}

bool CWidgetRegionSteeringSelection::IsReleased(CVector2D *pVecOut)
{
    if (LIB_KeyboardState(KK_ESCAPE) == OSPS_ButtonReleased)
        m_nCurrentSelection = MobileSettings::SM_ANALOG;

    if (CWidget::IsReleased(pVecOut))
        return true;

    if (CHID::Implements(HID_MAPPING_ACCEPT) == true && CHID::IsReleased(HID_MAPPING_ACCEPT))
        return true;

    return false;
}
