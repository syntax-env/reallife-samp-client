#include "WidgetHelpText.h"
#include "Frontend.h"
#include "TouchInterface.h"
#include "WidgetButtonAnimated.h"
#include "WidgetInfoFrame.h"
#include "hud_colour.h"
#include "../Audio/AudioEngine.h"
#include "../Audio/PC/GameAudioEvents.h"
#include "../Core/Debug.h"
#include "../Core/Stats.h"
#include "../Core/player.h"
#include "../Peds/PedGroup.h"
#include "../Peds/PlayerPed.h"
#include "../Text/text.h"
#include "../skeleton/skeleton.h"
#include <stdio.h>

// name ours, not the original's (unconfirmed)
#define HELP_MESSAGE_PERIOD 5.0f  // seconds on screen
#define HELP_MESSAGE_INFINITE_PERIOD 9.0f
#define HELP_TEXT_FADE_TIME 0.325f  // seconds to fade the text in or out

CWidgetHelpText *CWidgetHelpText::m_pInstance;

CWidgetHelpText::CWidgetHelpText(const char *pszSprite, const WidgetPosition &Position)
    : CWidget(pszSprite, Position, WIDGET_FLAG_ENABLED_IN_CUTSCENE, HID_MAPPING_UNKNOWN)
{
    m_pInstance = this;

    m_fTextAlpha = 0.0f;
    m_fBackdropAlpha = 0.0f;
    m_fStateTime = 0.0f;
    m_nState = STATE_IDLE;
    m_fYOffset = 0.0f;

    float fOriginX = 0.0f, fOriginY = 0.0f, fScaleX = 0.0f, fScaleY = 0.0f;
    CTouchInterface::GetWidgetPosition(CTouchInterface::WIDGET_POSITION_HELP_TEXT, fOriginX, fOriginY, fScaleX,
                                       fScaleY);

    m_fTextHeight = fScaleY * HUD_MULT_Y;
}

CWidgetHelpText::~CWidgetHelpText()
{
    m_pInstance = NULL;
}

// Queue a message (up to 10; a full queue drops it, and so does a plain message already queued). An "infinite" one
// shows for 9 seconds instead of 5, or until ConditionSatisfied cuts it to 5 by its condition flag
void CWidgetHelpText::AddMessageToQueue(GxtChar *pMessage, bool bInfinite, UInt16 nStatID, float fStatRate,
                                        float fStatMaxValue, unsigned int nConditionFlag)
{
    if (CMessages::GetGxtStringLength(m_messages[MAX_HELP_MESSAGES - 1].m_GxtString))
        return;

    if (!nStatID && IsStringQueued(pMessage))
        return;

    for (int ndx = 0; ndx < MAX_HELP_MESSAGES; ndx++)
    {
        if (CMessages::GetGxtStringLength(m_messages[ndx].m_GxtString) == 0)
        {
            m_messages[ndx] = QueuedMessage(pMessage, bInfinite ? HELP_MESSAGE_INFINITE_PERIOD : HELP_MESSAGE_PERIOD,
                                            nStatID, fStatRate, fStatMaxValue, nConditionFlag);
            return;
        }
    }
}

void CWidgetHelpText::Process()
{
    if (UseTopStyle() == true)
        ProcessTopStyle();
    else
        ProcessMidScreenStyle();
}

bool CWidgetHelpText::UseTopStyle()
{
    if (CWidgetInfoFrame::AnyObjectEnabled() || CWidgetButtonAnimated::AnyObjectEnabled())
        return true;

    CTouchInterface::WidgetIDs Widgets[8] = {
        CTouchInterface::WIDGET_STEERING_SELECTION,
        CTouchInterface::WIDGET_TOUCH_LAYOUT_SELECTION,
        CTouchInterface::WIDGET_WAGER,
        CTouchInterface::WIDGET_RACING,
        CTouchInterface::WIDGET_POOL,
        CTouchInterface::WIDGET_MISSION_TIMERS,
        CTouchInterface::WIDGET_VITAL_STATS,
        CTouchInterface::WIDGET_SHOP,
    };

    for (int ndx = 0; ndx < 8; ndx++)
    {
        if (CTouchInterface::GetWidget(Widgets[ndx]) && CTouchInterface::GetWidget(Widgets[ndx])->GetEnabled())
            return true;
    }

    return false;
}

// Both styles run the same state machine: IDLE until a message is queued, ANIMATING_IN (text and backdrop fade in),
// WAITING for its display period (a tap ends it early), then ANIMATING_OUT back to IDLE, or, when another message
// waits, TRANSITION_OUT and TRANSITION_IN to fade the text alone across to it. The top style also slides the backdrop
// to the text's height
void CWidgetHelpText::ProcessMidScreenStyle()
{
    float fPadding = m_RectScreen.Width() * 0.025f;
    m_RectClient = CRect(m_RectScreen.left + fPadding, m_RectScreen.bottom + fPadding, m_RectScreen.right - fPadding,
                         m_RectScreen.top - fPadding);

    if (CMessages::GetGxtStringLength(m_messages[0].m_GxtString) == 0)
        return;

    switch (m_nState)
    {
    case STATE_IDLE:
        m_fTextAlpha = 0.0f;
        m_fBackdropAlpha = 0.0f;

        if (CMessages::GetGxtStringLength(m_messages[0].m_GxtString))
        {
            m_nState = STATE_ANIMATING_IN;
            m_fStateTime = 0.0f;
            AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_DISPLAY_INFO, 0.0f, 1.0f);
        }
        break;

    case STATE_ANIMATING_IN:
        m_fStateTime = CMaths::Min(m_fStateTime + m_fElapsedTime, HELP_TEXT_FADE_TIME);
        m_fTextAlpha = CMaths::Min(m_fStateTime / HELP_TEXT_FADE_TIME, 1.0f);
        m_fBackdropAlpha = m_fTextAlpha;

        if (m_fTextAlpha == 1.0f)
        {
            m_nState = STATE_WAITING;
            m_fStateTime = 0.0f;
        }
        break;

    case STATE_WAITING:
        m_fStateTime = CMaths::Min(m_fStateTime + m_fElapsedTime, m_messages[0].m_fDisplayPeriod);
        m_fTextAlpha = 1.0f;
        m_fBackdropAlpha = 1.0f;

        if (CTouchInterface::IsReleased(CTouchInterface::WIDGET_HELP_TEXT, NULL, 1))
            m_fStateTime = m_messages[0].m_fDisplayPeriod;

        if (m_fStateTime == m_messages[0].m_fDisplayPeriod)
        {
            if (CMessages::GetGxtStringLength(m_messages[1].m_GxtString))
                m_nState = STATE_TRANSITION_OUT;
            else
                m_nState = STATE_ANIMATING_OUT;

            m_fStateTime = 0.0f;
        }
        break;

    case STATE_TRANSITION_OUT:
        m_fStateTime = CMaths::Min(m_fStateTime + m_fElapsedTime, HELP_TEXT_FADE_TIME);
        m_fTextAlpha = 1.0f - CMaths::Min(m_fStateTime / HELP_TEXT_FADE_TIME, 1.0f);
        m_fBackdropAlpha = 1.0f;

        if (m_fTextAlpha == 0.0f)
        {
            m_nState = STATE_TRANSITION_IN;
            m_fStateTime = 0.0f;

            for (int ndx = 0; ndx < 9; ndx++)
                m_messages[ndx] = m_messages[ndx + 1];

            m_messages[MAX_HELP_MESSAGES - 1].Clear();

            AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_DISPLAY_INFO, 0.0f, 1.0f);
        }
        break;

    case STATE_TRANSITION_IN:
        m_fStateTime = CMaths::Min(m_fStateTime + m_fElapsedTime, HELP_TEXT_FADE_TIME);
        m_fTextAlpha = CMaths::Min(m_fStateTime / HELP_TEXT_FADE_TIME, 1.0f);
        m_fBackdropAlpha = 1.0f;

        if (m_fTextAlpha == 1.0f)
        {
            m_nState = STATE_WAITING;
            m_fStateTime = 0.0f;
        }
        break;

    case STATE_ANIMATING_OUT:
        m_fStateTime = CMaths::Min(m_fStateTime + m_fElapsedTime, HELP_TEXT_FADE_TIME);
        m_fTextAlpha = 1.0f - CMaths::Min(m_fStateTime / HELP_TEXT_FADE_TIME, 1.0f);
        m_fBackdropAlpha = m_fTextAlpha;

        if (m_fTextAlpha == 0.0f)
        {
            m_nState = STATE_IDLE;
            m_fStateTime = 0.0f;
            AsciiToGxtChar("", m_messages[0].m_GxtString);
        }
        break;
    }

    CFont::SetProportional(true);
    CFont::SetOrientation(FO_LEFT);
    CFont::SetJustify(false);
    CFont::SetFontStyle(FO_FONT_STYLE_STANDARD);
    CFont::SetBackground(false, false);
    CFont::SetDropShadowPosition(0);
    CFont::SetColor(CRGBA(255, 255, 255, m_fTextAlpha * 255.0f));

    CFont::SetScale(1.0f);
    float fTextScale = m_fTextHeight / CMaths::Max(CFont::GetHeight(false), 1.0f) * 0.75f;
    CFont::SetScale(fTextScale);

    if (m_messages[0].m_nStatID)
    {
        CFont::SetWrapx(RsGlobal.screenWidth);
        m_RectClient.top = m_RectClient.bottom + 2.0f * CFont::GetHeight(false);
        m_RectScreen.top = fPadding + m_RectClient.top;
    }
    else
    {
        CFont::SetWrapx(m_RectClient.right);

        while (true)
        {
            int nLines = CFont::GetNumberLines(m_RectClient.left, m_RectClient.bottom, m_messages[0].m_GxtString);

            if (nLines * CFont::GetHeight(false) < m_RectClient.Height())
            {
                m_RectClient.top = m_RectClient.bottom + nLines * CFont::GetHeight(false);
                m_RectScreen.top = fPadding + m_RectClient.top;
                break;
            }

            fTextScale *= 0.98f;
            CFont::SetScale(fTextScale);
        }
    }

    CSprite2d::DrawRect(m_RectScreen, CRGBA(0, 0, 0, m_fBackdropAlpha * 128.0f),
                        CRGBA(0, 0, 0, m_fBackdropAlpha * 128.0f), CRGBA(0, 0, 0, m_fBackdropAlpha * 255.0f),
                        CRGBA(0, 0, 0, m_fBackdropAlpha * 255.0f));

    if (m_messages[0].m_nStatID)
        RenderStat(m_RectClient.left, m_RectClient.bottom, true, fTextScale);
    else
        CFont::PrintString(m_RectClient.left, m_RectClient.bottom, m_messages[0].m_GxtString);
}

void CWidgetHelpText::ProcessTopStyle()
{
    int nLines = SetFontProps(m_messages[m_nState == STATE_TRANSITION_OUT ? 1 : 0].m_GxtString);
    float fTargetYOffset = 0.0f;

    switch (m_nState)
    {
    case STATE_IDLE:
        m_fTextAlpha = 0.0f;
        m_fBackdropAlpha = 0.0f;

        if (CMessages::GetGxtStringLength(m_messages[0].m_GxtString))
        {
            m_nState = STATE_ANIMATING_IN;
            m_fStateTime = 0.0f;
            AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_DISPLAY_INFO, 0.0f, 1.0f);
        }
        break;

    case STATE_ANIMATING_IN:
        m_fStateTime = CMaths::Min(m_fStateTime + m_fElapsedTime, HELP_TEXT_FADE_TIME);
        m_fTextAlpha = CMaths::Min(m_fStateTime / HELP_TEXT_FADE_TIME, 1.0f);
        m_fBackdropAlpha = m_fTextAlpha;
        fTargetYOffset = nLines * m_fTextHeight;

        if (m_fTextAlpha == 1.0f && m_fYOffset == fTargetYOffset)
        {
            m_nState = STATE_WAITING;
            m_fStateTime = 0.0f;
        }
        break;

    case STATE_WAITING:
        m_fStateTime = CMaths::Min(m_fStateTime + m_fElapsedTime, m_messages[0].m_fDisplayPeriod);
        m_fTextAlpha = 1.0f;
        m_fBackdropAlpha = 1.0f;
        fTargetYOffset = nLines * m_fTextHeight;

        if (CTouchInterface::IsReleased(CTouchInterface::WIDGET_HELP_TEXT, NULL, 1))
            m_fStateTime = m_messages[0].m_fDisplayPeriod;

        if (m_fStateTime == m_messages[0].m_fDisplayPeriod)
        {
            if (CMessages::GetGxtStringLength(m_messages[1].m_GxtString))
                m_nState = STATE_TRANSITION_OUT;
            else
                m_nState = STATE_ANIMATING_OUT;

            m_fStateTime = 0.0f;
        }
        break;

    case STATE_TRANSITION_OUT:
        m_fStateTime = CMaths::Min(m_fStateTime + m_fElapsedTime, HELP_TEXT_FADE_TIME);
        m_fTextAlpha = 1.0f - CMaths::Min(m_fStateTime / HELP_TEXT_FADE_TIME, 1.0f);
        m_fBackdropAlpha = 1.0f;
        fTargetYOffset = nLines * m_fTextHeight;

        if (m_fTextAlpha == 0.0f && m_fYOffset == fTargetYOffset)
        {
            m_nState = STATE_TRANSITION_IN;
            m_fStateTime = 0.0f;

            for (int ndx = 0; ndx < 9; ndx++)
                m_messages[ndx] = m_messages[ndx + 1];

            m_messages[MAX_HELP_MESSAGES - 1].Clear();

            AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_DISPLAY_INFO, 0.0f, 1.0f);
        }
        break;

    case STATE_TRANSITION_IN:
        m_fStateTime = CMaths::Min(m_fStateTime + m_fElapsedTime, HELP_TEXT_FADE_TIME);
        m_fTextAlpha = CMaths::Min(m_fStateTime / HELP_TEXT_FADE_TIME, 1.0f);
        m_fBackdropAlpha = 1.0f;
        fTargetYOffset = nLines * m_fTextHeight;

        if (m_fTextAlpha == 1.0f && m_fYOffset == fTargetYOffset)
        {
            m_nState = STATE_WAITING;
            m_fStateTime = 0.0f;
        }
        break;

    case STATE_ANIMATING_OUT:
        m_fStateTime = CMaths::Min(m_fStateTime + m_fElapsedTime, HELP_TEXT_FADE_TIME);
        m_fTextAlpha = 1.0f - CMaths::Min(m_fStateTime / HELP_TEXT_FADE_TIME, 1.0f);
        m_fBackdropAlpha = m_fTextAlpha;

        if (m_fTextAlpha == 0.0f && m_fYOffset == fTargetYOffset)
        {
            m_nState = STATE_IDLE;
            m_fStateTime = 0.0f;
            AsciiToGxtChar("", m_messages[0].m_GxtString);
        }
        break;
    }

    if (fTargetYOffset > m_fYOffset)
        m_fYOffset = CMaths::Min(fTargetYOffset, m_fYOffset + GetElapsedTime() * 0.225f * RsGlobal.screenHeight);
    else if (fTargetYOffset < m_fYOffset)
        m_fYOffset = CMaths::Max(fTargetYOffset, m_fYOffset - GetElapsedTime() * 0.225f * RsGlobal.screenHeight);

    m_RectScreen.top = m_RectScreen.bottom + m_fYOffset;

    if (m_nState != STATE_IDLE)
        RenderTopStyle();
}

void CWidgetHelpText::RenderTopStyle()
{
    CSprite2d::DrawRect(CRect(m_RectScreen.left, m_RectScreen.bottom, m_RectScreen.right, m_RectScreen.top),
                        CRGBA(0, 0, 0, m_fBackdropAlpha * 255.0f));

    int nLines = SetFontProps(m_messages[0].m_GxtString);

    float fY = m_RectScreen.top - nLines * CFont::GetHeight(false) * 1.2f;
    float fX = m_RectScreen.left + m_RectScreen.Width() * 0.0125f;

    if (m_messages[0].m_nStatID)
        RenderStat(fX, fY, false, 1.0f);
    else
        CFont::PrintString(fX, fY, m_messages[0].m_GxtString);
}

void CWidgetHelpText::RenderStat(float fX, float fY, bool bMidScreenStyle, float fTextScale)
{
    if (m_messages[0].m_nStatID < 10)
        sprintf(gString, "STAT00%d", m_messages[0].m_nStatID);
    else if (m_messages[0].m_nStatID < 100)
        sprintf(gString, "STAT0%d", m_messages[0].m_nStatID);
    else
        sprintf(gString, "STAT%d", m_messages[0].m_nStatID);

    if (bMidScreenStyle == true)
    {
        float fLength = CFont::GetStringWidth(TheText.Get(gString), true, false);

        if (fLength > m_RectClient.Width())
            CFont::SetScale(m_RectClient.Width() / fLength * fTextScale);

        float fSpacing = CFont::GetHeight(false) * -0.1f;
        CFont::PrintString(fX, m_RectClient.GetCenter().y - CFont::GetHeight(false) + fSpacing, TheText.Get(gString));
    }
    else
        CFont::PrintString(fX, fY, TheText.Get(gString));

    // the gang member count is shown from the player's group (its members but the leader) rather than from the stats
    float fStatValue;
    if (m_messages[0].m_nStatID == GANG_MEMBER_COUNT)
        fStatValue = CPedGroups::ms_groups[FindPlayerPed(-1)->GetPlayerData()->m_PlayerGroup]
                         .GetGroupMembership()
                         ->CountMembersExcludingLeader();
    else
        fStatValue = CStats::GetStatValue(m_messages[0].m_nStatID);

    float fBarChartX = fX + CFont::GetStringWidth(TheText.Get(gString), true, false) + SCALE_HUD_X(5.0f);
    float fBarChartY = m_RectScreen.GetCenter().y + m_fTextHeight * -0.7f * 0.5f;

    if (bMidScreenStyle == true)
    {
        fBarChartX = fX;
        float fSpacing = CFont::GetHeight(false) * 0.1f;
        fBarChartY = fSpacing + m_RectClient.GetCenter().y;
    }

    float fBarChartWidth = CMaths::Min(SCALE_HUD_X(75.0f), m_RectScreen.right - fBarChartX + SCALE_HUD_X(-14.0f));

    // a message that is just "+" (a stat going up) draws the bar's change in HUD_COLOUR_GREEN, anything else in
    // HUD_COLOUR_RED: the bool is the colour's index
    AsciiToGxtChar("+", gGxtString);
    bool bPlusSign = CMessages::GxtStringCompare(gGxtString, m_messages[0].m_GxtString, 400);

    CSprite2d::DrawBarChart(fBarChartX, fBarChartY, fBarChartWidth, m_fTextHeight * 0.7f,
                            CMaths::Max(fStatValue / m_messages[0].m_fStatMaxValue * 100.0f, 2.0f),
                            CMaths::Max(m_messages[0].m_fStatRate / m_messages[0].m_fStatMaxValue, 3.0f), false, true,
                            HudColour.GetRGB(HUD_COLOUR_WHITE, m_fTextAlpha * 255.0f),
                            HudColour.GetRGB(bPlusSign, m_fTextAlpha * 255.0f));

    CFont::PrintString(fBarChartX + fBarChartWidth + SCALE_HUD_X(2.0f), fBarChartY, m_messages[0].m_GxtString);
}

void CWidgetHelpText::Visualize()
{
    CSprite2d::DrawRect(m_RectScreen, CRGBA(255, 255, 255, 255));
    CSprite2d::DrawRect(m_RectClient, CRGBA(128, 128, 128, 255));
}

int CWidgetHelpText::GetNumQueuedMessages()
{
    int nNumQueuedMessages = 0;

    for (int ndx = 0; ndx < MAX_HELP_MESSAGES; ndx++)
    {
        if (CMessages::GetGxtStringLength(m_messages[ndx].m_GxtString))
            nNumQueuedMessages++;
    }

    return nNumQueuedMessages;
}

bool CWidgetHelpText::IsStringQueued(GxtChar *pMessage)
{
    for (int ndx = 0; ndx < MAX_HELP_MESSAGES; ndx++)
    {
        if (CMessages::GxtStringCompare(pMessage, m_messages[ndx].m_GxtString, 400))
            return true;
    }

    return false;
}

void CWidgetHelpText::ConditionSatisfied(unsigned int nConditionFlag)
{
    if (m_pInstance)
        m_pInstance->ConditionSatisfiedInstance(nConditionFlag);
}

void CWidgetHelpText::ConditionSatisfiedInstance(unsigned int nConditionFlag)
{
    for (int ndx = 0; ndx < MAX_HELP_MESSAGES; ndx++)
    {
        if (m_messages[ndx].m_nConditionFlag == nConditionFlag)
            m_messages[ndx].m_fDisplayPeriod = HELP_MESSAGE_PERIOD;
    }
}

// Drop the queued messages; the one on screen goes too on a hard reset (or if there is none), else it's cut short to
// fade out within an eighth of a second
void CWidgetHelpText::ClearQueue(bool bHardReset)
{
    for (int ndx = 1; ndx < MAX_HELP_MESSAGES; ndx++)
        m_messages[ndx].Clear();

    if (!bHardReset && CMessages::GetGxtStringLength(m_messages[0].m_GxtString))
    {
        if (m_nState == STATE_WAITING)
            m_fStateTime = CMaths::Max(m_fStateTime, m_messages[0].m_fDisplayPeriod - 0.125f);
        else
            m_messages[0].m_fDisplayPeriod = 0.125f;
    }
    else
    {
        m_messages[0].Clear();
        m_nState = STATE_IDLE;
        m_fStateTime = 0.0f;
    }
}

int CWidgetHelpText::SetFontProps(GxtChar *pString)
{
    float fExtraSpace = 0.0f;

    if (CTouchInterface::GetWidget(CTouchInterface::WIDGET_SKIP_CUTSCENE) &&
        CTouchInterface::GetWidget(CTouchInterface::WIDGET_SKIP_CUTSCENE)->GetCachedEnabled())
        fExtraSpace = CTouchInterface::GetWidget(CTouchInterface::WIDGET_SKIP_CUTSCENE)->GetScreenRect().Width();

    CFont::SetWrapx(m_RectScreen.right - m_RectScreen.Width() * 0.0125f - fExtraSpace);
    CFont::SetProportional(true);
    CFont::SetOrientation(FO_LEFT);
    CFont::SetJustify(false);
    CFont::SetFontStyle(FO_FONT_STYLE_STANDARD);
    CFont::SetBackground(false, false);
    CFont::SetDropShadowPosition(0);
    CFont::SetColor(CRGBA(255, 255, 255, m_fTextAlpha * 255.0f));

    CFont::SetScale(1.0f);
    CFont::SetScale(m_fTextHeight / CMaths::Max(CFont::GetHeight(false), 1.0f) * 0.75f);

    return CFont::GetNumberLines(m_RectScreen.left + m_RectScreen.Width() * 0.0125f, m_RectScreen.bottom, pString);
}

void CWidgetHelpText::Update()
{
    if (UseTopStyle() == true)
        CTouchInterface::GetWidgetPosition(CTouchInterface::WIDGET_POSITION_HELP_TEXT, m_fOriginX, m_fOriginY,
                                           m_fScaleX, m_fScaleY);
    else
        CTouchInterface::GetWidgetPosition(CTouchInterface::WIDGET_POSITION_HELP_TEXT_ALT, m_fOriginX, m_fOriginY,
                                           m_fScaleX, m_fScaleY);

    CWidget::Update();
}
