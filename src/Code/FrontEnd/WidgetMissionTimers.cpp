#include "WidgetMissionTimers.h"
#include "TouchInterface.h"
#include "hud.h"
#include "hud_colour.h"
#include "../Control/onsctime.h"
#include "../Control/script.h"
#include "../Core/user.h"
#include "../Renderer/font.h"
#include "../Text/text.h"
#include "../skeleton/skeleton.h"
#include <stdlib.h>
#include <string.h>

CWidgetMissionTimers::CWidgetMissionTimers(const char *pszSprite, const WidgetPosition &Position)
    : CWidget(pszSprite, Position, WIDGET_FLAG_ENABLED_IN_CUTSCENE, HID_MAPPING_UNKNOWN)
{
}

void CWidgetMissionTimers::Update()
{
    if (CHud::bDrawingVitalStats)
        SetEnabled(false);

    CWidget *pGangRegion = CTouchInterface::GetWidget(CTouchInterface::WIDGET_GANG_REGION);
    if (pGangRegion && pGangRegion->GetEnabled() == true && m_RectScreen.right > pGangRegion->GetScreenRect().left)
        SetEnabled(false);

    float fOriginX = 0.0f, fOriginY = 0.0f, fScaleX = 0.0f, fScaleY = 0.0f;
    CTouchInterface::GetWidgetPosition(CTouchInterface::WIDGET_POSITION_MISSION_TIMERS, fOriginX, fOriginY, fScaleX,
                                       fScaleY);

    if (CTheScripts::pActiveScripts && (!strcasecmp(CTheScripts::pActiveScripts->ScriptName, "gymls") ||
                                        !strcasecmp(CTheScripts::pActiveScripts->ScriptName, "gymbike") ||
                                        !strcasecmp(CTheScripts::pActiveScripts->ScriptName, "gymdumb")))
    {
        fOriginX = fScaleX + 10.0f;
        fOriginY = fScaleY + 10.0f;
    }

    SetOriginAndScale(fOriginX, fOriginY, fScaleX, fScaleY);

    CWidget::Update();
    ManageAlpha();
}

void CWidgetMissionTimers::Draw()
{
    if (m_Color.alpha == 0)
        return;

    // a row for the timer and one for each of the four counters: a label on the left, and on the right the value or,
    // for a bar counter, an empty string and a bar
    GxtChar GxtLeftRowString[5][256];
    GxtChar GxtRightRowString[5][256];
    CRGBA RowTextColor[5];
    int nBarValue[5];
    CRGBA BarColor[5];

    for (int ndx = 0; ndx < 5; ndx++)
    {
        AsciiToGxtChar("", GxtLeftRowString[ndx]);
        AsciiToGxtChar("", GxtRightRowString[ndx]);
        RowTextColor[ndx] = CRGBA(255, 255, 255, 255);
        nBarValue[ndx] = 0;
        BarColor[ndx] = CRGBA(255, 255, 255, 255);
    }

    int nRows = 0;

    COnscreenTimerEntry *pCurrTimerEntry = &CUserDisplay::OnscnTimer.TimerEntry[0];
    if (pCurrTimerEntry->Clock && pCurrTimerEntry->ClockTextKey[0])
    {
        GxtCharStrcpy(GxtLeftRowString[nRows], TheText.Get(pCurrTimerEntry->ClockTextKey));
        AsciiToGxtChar(pCurrTimerEntry->ClockString, GxtRightRowString[nRows]);
        nRows++;
    }

    for (int ndx = 0; ndx < 4; ndx++)
    {
        COnscreenCounterEntry *pCurrCounterEntry = &CUserDisplay::OnscnTimer.CounterEntry[ndx];

        if (pCurrCounterEntry->Counter)
        {
            // no label without a text key (the row still counts)
            if (pCurrCounterEntry->CounterTextKey[0])
            {
                RowTextColor[nRows] = HudColour.GetRGBA(pCurrCounterEntry->GetColourID());
                GxtCharStrcpy(GxtLeftRowString[nRows], TheText.Get(pCurrCounterEntry->CounterTextKey));
            }

            if (pCurrCounterEntry->CounterDisplayMethod == COUNTER_DISPLAY_BAR)
            {
                nBarValue[nRows] = atoi(pCurrCounterEntry->CounterString);
                BarColor[nRows] = HudColour.GetRGBA(pCurrCounterEntry->GetColourID());
            }
            else if (!strcasecmp(pCurrCounterEntry->CounterTextKey, "GYM1_72"))
            {
                // the gym's weight counter: its value (in pounds) shown as that weight's text
                int nLbs = atoi(pCurrCounterEntry->CounterString);

                switch (nLbs)
                {
                case 40:
                    GxtCharStrcpy(GxtRightRowString[nRows], TheText.Get("GYM1_8"));
                    break;
                case 60:
                    GxtCharStrcpy(GxtRightRowString[nRows], TheText.Get("GYM1_9"));
                    break;
                case 80:
                    GxtCharStrcpy(GxtRightRowString[nRows], TheText.Get("GYM1_10"));
                    break;
                case 100:
                    GxtCharStrcpy(GxtRightRowString[nRows], TheText.Get("GYM1_11"));
                    break;
                case 120:
                    GxtCharStrcpy(GxtRightRowString[nRows], TheText.Get("GYM1_12"));
                    break;
                case 160:
                    GxtCharStrcpy(GxtRightRowString[nRows], TheText.Get("GYM1_13"));
                    break;
                case 200:
                    GxtCharStrcpy(GxtRightRowString[nRows], TheText.Get("GYM1_14"));
                    break;
                case 240:
                    GxtCharStrcpy(GxtRightRowString[nRows], TheText.Get("GYM1_15"));
                    break;
                case 280:
                    GxtCharStrcpy(GxtRightRowString[nRows], TheText.Get("GYM1_16"));
                    break;
                case 320:
                    GxtCharStrcpy(GxtRightRowString[nRows], TheText.Get("GYM1_17"));
                    break;
                case 20:
                    GxtCharStrcpy(GxtRightRowString[nRows], TheText.Get("GYM1_26"));
                    break;
                case 30:
                    GxtCharStrcpy(GxtRightRowString[nRows], TheText.Get("GYM1_27"));
                    break;
                case 50:
                    GxtCharStrcpy(GxtRightRowString[nRows], TheText.Get("GYM1_29"));
                    break;
                case 70:
                    GxtCharStrcpy(GxtRightRowString[nRows], TheText.Get("GYM1_31"));
                    break;
                case 90:
                    GxtCharStrcpy(GxtRightRowString[nRows], TheText.Get("GYM1_33"));
                    break;
                case 110:
                    GxtCharStrcpy(GxtRightRowString[nRows], TheText.Get("GYM1_35"));
                    break;
                }
            }
            else
                AsciiToGxtChar(pCurrCounterEntry->CounterString, GxtRightRowString[nRows]);

            nRows++;
        }
    }

    CFont::SetBackground(false, false);
    CFont::SetProportional(true);
    CFont::SetFontStyle(FO_FONT_STYLE_SPACEAGE);
    CFont::SetRightJustifyWrap(0.0f);
    CFont::SetEdge(0);
    CFont::SetWrapx(RsGlobal.screenWidth);

    float fGap = 1.0f;
    float fAlpha = m_Color.alpha / 255.0f;
    float fCellHeight = (m_RectScreen.Height() - fGap * 2.0f) / 3.0f;

    float fTextScale = fCellHeight * 0.0325f;
    CFont::SetScale(fTextScale);

    for (int ndx = 0; ndx < nRows; ndx++)
    {
        float fWidthLimit = m_RectScreen.Width() * 0.55f;
        float fWidth = CFont::GetStringWidth(GxtLeftRowString[ndx], true, false);

        if (fWidth > fWidthLimit)
        {
            fTextScale *= fWidthLimit / fWidth;
            CFont::SetScale(fTextScale);
        }

        fWidthLimit = m_RectScreen.Width() * 0.425f;
        fWidth = CFont::GetStringWidth(GxtRightRowString[ndx], true, false);

        if (fWidth > fWidthLimit)
        {
            fTextScale *= fWidthLimit / fWidth;
            CFont::SetScale(fTextScale);
        }
    }

    float fPadding = m_RectScreen.Width() * 0.03f;
    float fTop = m_RectScreen.bottom;

    for (int ndx = 0; ndx < nRows; ndx++)
    {
        CRect RectCell(m_RectScreen.left, fTop, m_RectScreen.right, fTop + fCellHeight);

        CSprite2d::DrawRect(RectCell, CRGBA(0, 0, 0, fAlpha * 128.0f), CRGBA(0, 0, 0, fAlpha * 128.0f),
                            CRGBA(0, 0, 0, fAlpha * 255.0f), CRGBA(0, 0, 0, fAlpha * 255.0f));

        CFont::SetColor(CRGBA(RowTextColor[ndx].red, RowTextColor[ndx].green, RowTextColor[ndx].blue,
                              fAlpha * RowTextColor[ndx].alpha));
        CFont::SetDropColor(CRGBA(0, 0, 0, fAlpha * 255.0f));
        CFont::SetOrientation(FO_LEFT);
        CFont::PrintString(fPadding + m_RectScreen.left, fCellHeight * 0.5f + fTop - CFont::GetHeight(false) * 0.5f,
                           GxtLeftRowString[ndx]);

        if (GxtRightRowString[ndx][0])
        {
            CFont::SetOrientation(FO_RIGHT);
            CFont::SetColor(CRGBA(93, 142, 190, fAlpha * 255.0f));
            CFont::PrintString(m_RectScreen.right - fPadding,
                               fCellHeight * 0.5f + fTop - CFont::GetHeight(false) * 0.5f, GxtRightRowString[ndx]);
        }
        else
        {
            CSprite2d::DrawBarChart((int)(m_RectScreen.right - fPadding * 0.5f - m_RectScreen.Width() * 0.39),
                                    (int)(fCellHeight * 0.225f + fTop), (int)(m_RectScreen.Width() * 0.39),
                                    (int)(fCellHeight * 0.575f), nBarValue[ndx], 0, false, true, BarColor[ndx],
                                    CRGBA(0, 0, 0, 0));
        }

        fTop += fCellHeight + fGap;
    }
}
