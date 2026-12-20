#pragma once

#include "WidgetRegion.h"
#include "../Maths/Rect.h"
#include "../Maths/Vector2D.h"
#include "../Renderer/sprite2d.h"

class CWidgetRegionHydraulics : public CWidgetRegion
{
    bool m_bActive;
    int m_eHydraulicState;
    float m_fDeltaX;
    float m_fDeltaY;
    float m_fFade;
    CVector2D OldTouchPosition;
    bool m_bLocked;
    CRect m_RectLock;
    CSprite2d m_SpriteLock;
    CVector2D vLastTouchPos[2];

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

    CWidgetRegionHydraulics(const char *, const WidgetPosition &);
    virtual ~CWidgetRegionHydraulics() {}
    virtual const char *GetName() { return "Hydraulics"; }
    virtual void Draw();
    virtual void Update();
    void ResetHydraulicRegion();
    const int GetHydraulicState();
};
