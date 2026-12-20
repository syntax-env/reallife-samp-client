#pragma once

#include "Widget.h"
#include "../Renderer/sprite2d.h"

class CWidgetReplay : public CWidget
{
public:
    CSprite2d mSpriteCrossHairs;
    bool ResponseWidgetActive;
    bool GangWidgetActive;
    bool waitingForSave;
    bool screenRecordingTouched;
    bool displayingRecordingTexture;
    unsigned int startRecordTime;

    CWidgetReplay(const char *, const WidgetPosition &);
    virtual ~CWidgetReplay() {}
    virtual const char *GetName() { return "Replay"; }
    virtual void Update();
    virtual void Draw();
    virtual void OnReleasedTouch();
    void ForceStopRecording();
};
