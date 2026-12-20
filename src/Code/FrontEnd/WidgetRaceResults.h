#pragma once

#include "Widget.h"

class CWidgetRaceResults : public CWidget
{
    SDataCell m_DataCell[5];
    char m_szTitle[128];
    void RenderTitleText(CRect RectCell, float fAlpha);

public:
    CWidgetRaceResults(const char *, const WidgetPosition &);
    virtual ~CWidgetRaceResults() {}
    virtual void Draw();
    virtual const char *GetName() { return "Race Results"; }
    virtual void SetWidgetInfo2(int nValue0, int nValue1, int nValue2, int nValue3, char *pszText0, char *pszText1);
    virtual void Update();
};
