#include "WidgetButtonBasketballShoot.h"
#include "../Core/Stats.h"
#include "../Core/Timer.h"

CWidgetButtonBasketballShoot::CWidgetButtonBasketballShoot(const char *pszSprite, const WidgetPosition &Position)
    : CWidgetButton(pszSprite, Position, BUTTON_FLAGS_TURNS_RED, WIDGET_FLAG_ENABLED_IN_CUTSCENE,
                    HID_MAPPING_BASKETBALL_SHOOT)
{
}

void CWidgetButtonBasketballShoot::Update()
{
    CWidgetButton::Update();

    float fRed;
    float fGreen;
    static float fTimeDown;

    // The shot's power meter: held for fPeak seconds (longer with more muscle) gives the best shot, and within 15%
    // either side the button shows green; before that window it goes from red to green, after it back to red
    if (IsTouched(NULL) == true)
    {
        fTimeDown += CTimer::GetTimeStepInSeconds();

        float fMod = 1.0f;
        fMod = CStats::GetStatValue(BODY_MUSCLE);
        fMod /= 1000.0f;
        fMod += 1.0f;
        fMod *= 0.15f;

        float fPeak = 0.4f;
        fPeak += fMod;

        float fHigh = fPeak + fPeak * 0.15f;
        float fLow = fPeak - fPeak * 0.15f;

        int nRed = 0;
        if (fTimeDown < fLow)
            nRed = 200.0f - fTimeDown / fLow * 200.0f;
        else if (fTimeDown > fHigh)
            nRed = (fTimeDown - fHigh) / fHigh * 255.0f * 2.0f;

        nRed = nRed > 0 ? (nRed < 255 ? nRed : 255) : 0;
        m_Color.red = nRed;

        int nGreen = 0;
        if (fTimeDown < fLow)
            nGreen = fTimeDown / fLow * 200.0f;
        else if (fTimeDown > fHigh)
            nGreen = (fTimeDown - fHigh) / fHigh * 255.0f * -2.0f + 255.0f;
        else
            nGreen = 255;

        nGreen = nGreen > 0 ? (nGreen < 255 ? nGreen : 255) : 0;
        m_Color.green = nGreen;
        m_Color.blue = 0;
    }
    else
    {
        fTimeDown = 0.0f;

        m_Color.red = 255;
        m_Color.green = 255;
        m_Color.blue = 255;
    }

    ManageAlpha();
}
