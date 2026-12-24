#include "WidgetRegionGang.h"
#include "TouchInterface.h"
#include "WidgetReplay.h"

CWidgetRegionGang::CWidgetRegionGang(const char *pszSprite, const WidgetPosition &Position)
    : CWidgetRegion(pszSprite, Position,
                    WIDGET_FLAG_ENABLED_IN_CUTSCENE | WIDGET_FLAG_INPUT_FALLS_THROUGH |
                        WIDGET_FLAG_RENDER_WHEN_IMPLEMENT_HID | WIDGET_FLAG_DRAW_HELP_ICON,
                    HID_MAPPING_GANG_RECRUIT)
{
    SetTexture(mSpriteOverlay, (char *)"white", true);
    SetTexture(mGangTitle, (char *)"GangBackground", true);

    BuildRects();
}

void CWidgetRegionGang::BuildRects()
{
    float fSize = m_RectScreen.Width() * 0.4f;
    float offset;

    offset = m_RectScreen.Height() * 0.05f;

    CRect mLeftButton;
    mLeftButton.left = m_RectScreen.left + offset;
    mLeftButton.bottom = m_RectScreen.top - (fSize + offset);

    mLeftButton.right = mLeftButton.left + fSize;
    mLeftButton.top = mLeftButton.bottom + fSize;

    CRect mRightButton;
    mRightButton.right = m_RectScreen.right - offset;
    mRightButton.bottom = mLeftButton.bottom;

    mRightButton.left = mRightButton.right - fSize;
    mRightButton.top = mLeftButton.top;

    CWidget *pRecruit = CTouchInterface::GetWidget(CTouchInterface::WIDGET_GANG_RECRUIT);
    CWidget *pIgnore = CTouchInterface::GetWidget(CTouchInterface::WIDGET_GANG_IGNORE);
    CWidget *pFollow = CTouchInterface::GetWidget(CTouchInterface::WIDGET_GANG_FOLLOW);
    CWidget *pHoldPosition = CTouchInterface::GetWidget(CTouchInterface::WIDGET_GANG_HOLD_POSITION);

    CWidget *pNeg = CTouchInterface::GetWidget(CTouchInterface::WIDGET_NEGATIVE);
    CWidget *pPos = CTouchInterface::GetWidget(CTouchInterface::WIDGET_POSITIVE);

    if (pRecruit && pIgnore && pFollow && pHoldPosition && pNeg && pPos)
    {
        pRecruit->SetScreenRect(mLeftButton);
        pIgnore->SetScreenRect(mRightButton);
        pFollow->SetScreenRect(mLeftButton);
        pHoldPosition->SetScreenRect(mRightButton);

        pPos->SetScreenRect(mLeftButton);
        pNeg->SetScreenRect(mRightButton);

        if (pNeg->GetEnabled() || pPos->GetEnabled() == true)
        {
            pRecruit->SetEnabled(false);
            pIgnore->SetEnabled(false);
            pFollow->SetEnabled(false);
            pHoldPosition->SetEnabled(false);
        }
    }

    mTitle.left = m_RectScreen.left + offset * 0.45f;
    mTitle.bottom = m_RectScreen.bottom + offset;
    mTitle.right = mTitle.left + m_RectScreen.Width() * 0.5f;
    mTitle.top = mTitle.bottom + m_RectScreen.Height() * 0.22f;
}

// shown while any of the gang buttons or the yes/no buttons is
void CWidgetRegionGang::Update()
{
    SetEnabled(false);

#ifdef SAMP_BUILD
    {
        CTouchInterface::WidgetIDs sampHideIDs[6] = {
            CTouchInterface::WIDGET_GANG_RECRUIT, CTouchInterface::WIDGET_GANG_IGNORE,
            CTouchInterface::WIDGET_GANG_FOLLOW,  CTouchInterface::WIDGET_GANG_HOLD_POSITION,
            CTouchInterface::WIDGET_POSITIVE,     CTouchInterface::WIDGET_NEGATIVE,
        };
        for (int ndx = 0; ndx < 6; ndx++)
        {
            if (CTouchInterface::GetWidget(sampHideIDs[ndx]))
                CTouchInterface::GetWidget(sampHideIDs[ndx])->SetEnabled(false);
        }
        m_Color.alpha = 0;
        return;
    }
#endif

    CTouchInterface::WidgetIDs IDs[6] = {
        CTouchInterface::WIDGET_GANG_RECRUIT, CTouchInterface::WIDGET_GANG_IGNORE,
        CTouchInterface::WIDGET_GANG_FOLLOW,  CTouchInterface::WIDGET_GANG_HOLD_POSITION,
        CTouchInterface::WIDGET_POSITIVE,     CTouchInterface::WIDGET_NEGATIVE,
    };

    for (int ndx = 0; ndx < 6; ndx++)
    {
        if (CTouchInterface::GetWidget(IDs[ndx]) && CTouchInterface::GetWidget(IDs[ndx])->GetEnabled())
        {
            SetEnabled(true);
            break;
        }
    }

    CWidgetRegion::Update();
    ManageAlpha();

    CWidgetReplay *pWidget = (CWidgetReplay *)CTouchInterface::GetWidget(CTouchInterface::WIDGET_REPLAY);
    pWidget->GangWidgetActive = m_bEnabled;

    BuildRects();
}

void CWidgetRegionGang::Draw()
{
    if (m_Color.alpha)
    {
        CSprite2d::DrawRectXLU(GetScreenRect(), CRGBA(0, 0, 0, m_Color.alpha * 0.5f),
                               CRGBA(0, 0, 0, m_Color.alpha * 0.5f), CRGBA(0, 0, 0, m_Color.alpha),
                               CRGBA(0, 0, 0, m_Color.alpha));
        mGangTitle.Draw(mTitle, CRGBA(255, 255, 255, m_Color.alpha));
    }
}
