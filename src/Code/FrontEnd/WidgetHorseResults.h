#pragma once

#include "Widget.h"

class CWidgetHorseResults : public CWidget
{
    SDataCell m_DataCell[7];

public:
    CWidgetHorseResults(const char *, const WidgetPosition &);
    virtual ~CWidgetHorseResults() {}
    virtual void Draw();
    virtual const char *GetName() { return "Horse Results"; }
    virtual void SetWidgetInfo2(int nValue0, int nValue1, int nValue2, int nValue3, char *pszText0, char *pszText1);
    virtual void Update();
};
