#pragma once

#include "WidgetList.h"

class CWidgetListText : public CWidgetList
{
    static float m_fLastScroll;

public:
    CWidgetListText(const char *, const WidgetPosition &, const char **, int, bool, bool, bool);
    virtual ~CWidgetListText() {}
    virtual void Draw();
    virtual const char *GetName() { return "ListText"; }
    virtual void Update();
    static void SetScroll(float fScroll) { m_fLastScroll = fScroll; }
    static float GetScroll() { return m_fLastScroll; }
};
