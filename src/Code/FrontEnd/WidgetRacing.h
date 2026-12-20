#pragma once

#include "Widget.h"

class CWidgetRacing : public CWidget
{
    int m_nPlace;
    int m_nOpponents;
    int m_nCurrentLap;
    int m_nMaxLaps;
    int m_nTimeInSeconds;
    void RenderRowText(const char *pszTitle, CRect RectCell, const char *pszStat, float fTextScale);

public:
    CWidgetRacing(const char *, const WidgetPosition &);
    virtual ~CWidgetRacing() {}
    virtual void Draw();
    virtual const char *GetName() { return "Race"; }
    virtual void SetWidgetValue2(float fValue0, float fValue1);
    virtual void SetWidgetValue3(float fValue0, float fValue1, float fValue2);
    virtual void Update();
};
