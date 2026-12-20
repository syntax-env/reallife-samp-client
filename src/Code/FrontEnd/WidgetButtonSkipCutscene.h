#pragma once

#include "WidgetButton.h"

class CWidgetButtonSkipCutscene : public CWidgetButton
{
public:
    CWidgetButtonSkipCutscene(const char *, const WidgetPosition &);
    virtual ~CWidgetButtonSkipCutscene() {}
    virtual void Draw() {}
    virtual const char *GetName() { return "BT Skip"; }
    virtual void Update();
    void RenderExplicitly() { CWidgetButton::Draw(); }
};
