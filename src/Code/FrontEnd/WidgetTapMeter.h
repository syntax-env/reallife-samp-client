#pragma once

#include "Widget.h"
#include "../Maths/Rect.h"

class CWidgetTapMeter : public CWidget
{
    static const int STATE_ANIMATING = 0;
    static const int STATE_DISPLAYING_RESULTS = 1;
    int m_nState;
    float m_fStateTime;
    float m_fLevel;
    float m_fLevelInc;
    float m_fLevelRate;
    float m_fSuccessLevelMin;
    float m_fSuccessLevelMax;
    CRect m_RectClient;

public:
    CWidgetTapMeter(const char *, const WidgetPosition &);
    virtual ~CWidgetTapMeter() {}
    virtual void Draw();
    virtual const char *GetName() { return "Tap"; }
    bool RespondToTap();
    virtual bool IsReleased(CVector2D *pVecOut);
    virtual void SetWidgetValue(float fValue);
    virtual void Update();
};
