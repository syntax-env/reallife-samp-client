#pragma once

#include "Widget.h"

class CWidgetPool : public CWidget
{
    SDataCell m_DataCell[2];

public:
    CWidgetPool(const char *, const WidgetPosition &);
    virtual ~CWidgetPool() {}
    virtual void Draw();
    virtual const char *GetName() { return "Pool"; }
    virtual void SetWidgetInfo2(int nValue0, int nValue1, int nValue2, int nValue3, char *pszText0, char *pszText1);
    virtual void Update();
};
