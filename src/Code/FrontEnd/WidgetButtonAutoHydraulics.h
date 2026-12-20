#pragma once

#include "WidgetButton.h"

class CWidgetButtonAutoHydraulics : public CWidgetButton
{
    Bool8 m_bIsPlayerOnAMission;

public:
    CWidgetButtonAutoHydraulics(const char *, const WidgetPosition &);
    virtual ~CWidgetButtonAutoHydraulics() {}
    virtual const char *GetName() { return "Auto Hydraulics"; }
    virtual void Update();
};
