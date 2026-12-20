#include "../Core/dma.h"
#include "../Core/Pad.h"
#include "../Core/controllerconfig.h"
#include "../skeleton/skeleton.h"

RwInt32 LastFiveKeyPresses[5];

static RsEventStatus HandlePadDown(int *PadNumber)
{
    int PadID;
    CPad *pPad;
    bool UsingDebugPad = false;
    eJOY_BUTTONS JoyButtonPressed;
    int ButtonNum;

    PadID = *PadNumber;

    pPad = CPad::GetPad(PadID);

    if (CPad::GetMapPadOneToPadTwo())
    {
        PadID = 1;
    }

    ControlsManager.UpdateJoyButtonState(PadID);

    for (ButtonNum = 0; ButtonNum < 16; ButtonNum++)
    {
        if (ControlsManager.m_arrJoyButtonState[PadID][ButtonNum])
            JoyButtonPressed = (eJOY_BUTTONS)(ButtonNum + 1);
        else
            JoyButtonPressed = NO_JOYBUTTONS;

        ControlsManager.UpdateJoyInConfigMenus_ButtonDown(JoyButtonPressed, PadID);
    }

    return rsEVENTPROCESSED;
}

static RsEventStatus HandlePadUp(int *PadNumber)
{
    int PadID;
    CPad *pPad;
    bool UsingDebugPad = false;
    bool InCutScene = false;
    eJOY_BUTTONS JoyButtonReleased;
    int ButtonNum;

    PadID = *PadNumber;

    pPad = CPad::GetPad(PadID);

    if (CPad::GetMapPadOneToPadTwo())
    {
        PadID = 1;
    }

    ControlsManager.UpdateJoyButtonState(PadID);

    for (ButtonNum = 1; ButtonNum < 16; ButtonNum++)
    {
        JoyButtonReleased = (ControlsManager.m_arrJoyButtonState[PadID][ButtonNum] == false)
                                ? (eJOY_BUTTONS)(ButtonNum + 1)
                                : NO_JOYBUTTONS;

        ControlsManager.UpdateJoyInConfigMenus_ButtonUp(JoyButtonReleased, PadID);
    }

    return rsEVENTPROCESSED;
}

static RsEventStatus PadHandler(RsEvent event, void *param)
{
    switch (event)
    {
    case rsPADBUTTONDOWN:
    {
        return HandlePadDown((int *)param);
    }

    case rsPADBUTTONUP:
    {
        return HandlePadUp((int *)param);
    }

    default:
    {
        return rsEVENTNOTPROCESSED;
    }
    }
}

RwBool AttachInputDevices()
{
    RsInputDeviceAttach(rsPAD, PadHandler);

    return TRUE;
}
