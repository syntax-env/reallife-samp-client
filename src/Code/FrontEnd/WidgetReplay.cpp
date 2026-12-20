#include "WidgetReplay.h"
#include "MobileSettings.h"
#include "../Core/Timer.h"
#include "ReplayScreen.h"
#include "../../OSWrapper/OS_BASE/OS/OSTime.h"

bool isRecording;

CWidgetReplay::CWidgetReplay(const char *pszSprite, const WidgetPosition &Position)
    : CWidget(pszSprite, Position, WIDGET_FLAG_PRESERVE_ASPECT | WIDGET_FLAG_RENDER_WHEN_IMPLEMENT_HID,
              HID_MAPPING_REPLAY)
{
    m_Color = CRGBA(255, 0, 0, 0);
    m_fExtraPaddingScale = 4.0f;
    ResponseWidgetActive = false;
    GangWidgetActive = false;
    waitingForSave = false;
    screenRecordingTouched = false;
    displayingRecordingTexture = false;
}

void CWidgetReplay::Update()
{
    CWidget::Update();

    ManageAlpha();

    if ((CTimer::m_UserPause || CTimer::m_CodePause) && waitingForSave)
    {
        CTimer::EndUserPause();
        waitingForSave = false;
    }

    if (MobileSettings::Get(MS_ReplayKit) && displayingRecordingTexture)
    {
        SetTexture(m_Sprite, (char *)"circle", true);
        displayingRecordingTexture = false;
        screenRecordingTouched = false;
    }
}

void CWidgetReplay::ForceStopRecording()
{
    SetTexture(m_Sprite, (char *)"circle", true);
    StopScreenRecording();
    screenRecordingTouched = false;
}

void CWidgetReplay::OnReleasedTouch()
{
    if (CTimer::m_UserPause || CTimer::m_CodePause)
    {
        CTimer::EndUserPause();
        waitingForSave = false;
        return;
    }

    if (!ResponseWidgetActive && !GangWidgetActive && MobileSettings::Get(MS_ReplayKit))
    {
        if (IsScreenRecording())
        {
            SetTexture(m_Sprite, (char *)"circle", true);
            displayingRecordingTexture = false;
            CTimer::StartUserPause();
            screenRecordingTouched = false;
            StopScreenRecording();
            waitingForSave = true;
        }
        else if (!screenRecordingTouched)
        {
            SetTexture(m_Sprite, (char *)"white", true);
            StartScreenRecording();
            startRecordTime = OS_TimeMS();
            screenRecordingTouched = true;
            displayingRecordingTexture = true;
        }
        else
        {
            OS_TimeMS();  // the original calls it here and drops the result
        }
    }
}

void CWidgetReplay::Draw()
{
    if (!ResponseWidgetActive && !GangWidgetActive)
    {
        if (m_Color.alpha && m_Sprite.mpTexture)
            m_Sprite.Draw(m_RectScreen, m_Color);
    }
}
