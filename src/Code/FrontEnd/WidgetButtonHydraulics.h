#pragma once

#include "WidgetButton.h"
#include "../Maths/Vector2D.h"
#include "../Renderer/sprite2d.h"

class CWidgetButtonHydraulics : public CWidgetButton
{
public:
    enum HydraulicStates
    {
        INACTIVE,
        FRONT_2_ACTIVE,
        BACK_2_ACTIVE,
        LEFT_2_ACTIVE,
        RIGHT_2_ACTIVE,
        FRONT_LEFT_ACTIVE,
        FRONT_RIGHT_ACTIVE,
        BACK_LEFT_ACTIVE,
        BACK_RIGHT_ACTIVE,
        NUM_STATES,
    };

private:
    int m_eHydraulicState;
    bool m_bLocked;
    bool m_bHasHydraulics;
    float fRadians;
    float fCurRadians;
    CVector2D vCurrAnchor;
    CVector2D vCurrPoint;
    CSprite2d m_SpriteLock;

public:
    CWidgetButtonHydraulics(const char *, const WidgetPosition &);
    virtual ~CWidgetButtonHydraulics() {}
    virtual const char *GetName() { return "Hydraulics"; }
    virtual void Draw();
    virtual void Update();
    const int GetHydraulicState() { return m_eHydraulicState; }
};
