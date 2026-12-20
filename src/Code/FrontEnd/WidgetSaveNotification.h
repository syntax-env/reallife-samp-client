#pragma once

#include "Widget.h"

class CWidgetSaveNotification : public CWidget
{
    float m_fTimeRemaining;
    float m_fTimeEnabled;

public:
    CWidgetSaveNotification(const char *, const WidgetPosition &);
    virtual ~CWidgetSaveNotification() {}
    virtual void Draw();
    virtual const char *GetName() { return "Save Notify"; }
    virtual void Update();
    void StartSave();
    void EndSave();
};
