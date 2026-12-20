#pragma once

#include "Widget.h"

class CWidgetInfoFrame : public CWidget
{
public:
    enum ColorTypes
    {
        WHITE,
        BLUE,
        GREEN,
        RED,
        MONEY,
    };

private:
    static CWidgetInfoFrame *m_pChainHead;
    static CWidgetInfoFrame *m_pChainTail;
    CWidgetInfoFrame *m_pPrev;
    CWidgetInfoFrame *m_pNext;
    char TextLabel[10];
    int m_nValue;
    bool m_bHasTitle;
    bool m_bIsPercentage;
    bool m_bIsTime;
    bool m_bIsNumber;
    int m_nColorType;
    void RenderRowText(CRect RectCell, const char *pszStat, float fTextScale);

public:
    CWidgetInfoFrame(const char *, const WidgetPosition &);
    virtual ~CWidgetInfoFrame();
    virtual void Draw();
    virtual const char *GetName() { return "InfoFrame"; }
    virtual void SetWidgetInfo(char *pszText, float fValue, bool bTitle, bool bPercentage, bool bTime, bool bNumber,
                               int nColor);
    virtual void Update();
    static bool AnyObjectEnabled();
};
