#pragma once

#include "Widget.h"
#include "../Maths/Rect.h"

class CWidgetWager : public CWidget
{
    char m_szTitle[128];
    SDataCell m_DataCell[4];
    bool m_bExtraCell;

    void RenderRowText(GxtChar *pGxtTop, GxtChar *pGxtBottom, CRect RectCell, int nColorIndex, float fAlpha);
    void RenderTitleText(CRect RectCell, float fAlpha);

public:
    CWidgetWager(const char *, const WidgetPosition &);
    virtual ~CWidgetWager() {}
    virtual void Draw();
    virtual const char *GetName() { return "Wager"; }
    virtual void SetWidgetInfo2(int nValue0, int nValue1, int nValue2, int nValue3, char *pszText0, char *pszText1);
    virtual void SetWidgetValue(float fValue) { m_bExtraCell = fValue == 1.0f; }
    virtual void Update();
};
