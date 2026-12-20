// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../../RWMBR/SDK/os/mbr/ostypes.h"
#include "../../RWMBR/SDK/src/plcore/batypes.h"

struct RwCamera;
struct RwImage;

enum RsInputDeviceType
{
    rsKEYBOARD,
    rsMOUSE,
    rsPAD,
};

typedef RsInputDeviceType RsInputDeviceType;

enum RsEventStatus
{
    rsEVENTERROR,
    rsEVENTPROCESSED,
    rsEVENTNOTPROCESSED,
};

typedef RsEventStatus RsEventStatus;

enum RsEvent
{
    rsCAMERASIZE,
    rsCOMMANDLINE,
    rsFILELOAD,
    rsINITDEBUG,
    rsINPUTDEVICEATTACH,
    rsLEFTBUTTONDOWN,
    rsLEFTBUTTONUP,
    rsMOUSEMOVE,
    rsMOUSEWHEELMOVE,
    rsPLUGINATTACH,
    rsREGISTERIMAGELOADER,
    rsRIGHTBUTTONDOWN,
    rsRIGHTBUTTONUP,
    rsMIDDLEBUTTONDOWN,
    rsMIDDLEBUTTONUP,
    rsMOUSEWHEELMOVEDUP,
    rsMOUSEWHEELMOVEDDOWN,
    rsFIRST_XBUTTONUP,
    rsSECOND_XBUTTONUP,
    rsFIRST_XBUTTONDOWN,
    rsSECOND_XBUTTONDOWN,
    rsRWINITIALIZE,
    rsRWTERMINATE,
    rsSELECTDEVICE,
    rsINITIALIZE,
    rsTERMINATE,
    rsIDLE,
    rsFRONTENDIDLE,
    rsKEYDOWN,
    rsKEYUP,
    rsQUITAPP,
    rsPADBUTTONDOWN,
    rsPADBUTTONUP,
    rsPADANALOGUELEFT,
    rsPADANALOGUELEFTRESET,
    rsPADANALOGUERIGHT,
    rsPADANALOGUERIGHTRESET,
    rsPREINITCOMMANDLINE,
    rsACTIVATE,
    rsSETMEMORYFUNCS,
};

typedef RsEvent RsEvent;

typedef RsEventStatus (*RsInputEventHandler)(RsEvent, void *);

typedef struct RsInputDevice RsInputDevice;

struct RsInputDevice
{
    RsInputDeviceType inputDeviceType;
    RwBool used;
    RsInputEventHandler inputEventHandler;
};

typedef struct RsGlobalType RsGlobalType;

struct RsGlobalType
{
    const RwChar *appName;
    RwInt32 screenWidth;
    RwInt32 screenHeight;
    RwInt32 maxFPS;
    RwBool quit;
    void *ps;
    RsInputDevice keyboard;
    RsInputDevice mouse;
    RsInputDevice pad;
};

enum RsKeyCodes
{
    rsESC = 1000,
    rsF1,
    rsF2,
    rsF3,
    rsF4,
    rsF5,
    rsF6,
    rsF7,
    rsF8,
    rsF9,
    rsF10,
    rsF11,
    rsF12,
    rsINS,
    rsDEL,
    rsHOME,
    rsEND,
    rsPGUP,
    rsPGDN,
    rsUP,
    rsDOWN,
    rsLEFT,
    rsRIGHT,
    rsNUMPAD_FRW_SLASH,
    rsNUMPAD_STAR,
    rsNUMPAD_PLUS_SIGN,
    rsNUMPAD_MINUS,
    rsNUMPAD_DOT,
    rsNUMPAD_ONE,
    rsNUMPAD_TWO,
    rsNUMPAD_THREE,
    rsNUMPAD_FOUR,
    rsNUMPAD_FIVE,
    rsNUMLOCK,
    rsNUMPAD_SIX,
    rsNUMPAD_SEVEN,
    rsNUMPAD_EIGHT,
    rsNUMPAD_NINE,
    rsNUMPAD_ZERO,
    rsNUMPAD_ENTER,
    rsSCROLL_LOCK,
    rsPAUSE_BREAK,
    rsBACKSP,
    rsTAB,
    rsCAPSLK,
    rsENTER,
    rsLSHIFT,
    rsRSHIFT,
    rsSHIFT,
    rsLCTRL,
    rsRCTRL,
    rsLALT,
    rsRALT,
    rsLEFT_WINDOW_KEY,
    rsRIGHT_WINDOW_KEY,
    rsRIGHT_CLICK_MENU,
    rsNULL,
};

typedef RsKeyCodes RsKeyCodes;

typedef struct RsKeyStatus RsKeyStatus;

struct RsKeyStatus
{
    RwInt32 keyCharCode;
};

extern RsGlobalType RsGlobal;

// defined in Core/Main.cpp
RsEventStatus AppEventHandler(RsEvent event, void *param);

RwUInt8 RsKeyFromScanCode(RwUInt8 scan, RwBool shiftKeyDown);
RwUInt32 RsTimer();
void RsWindowSetText(const RwChar *text);
void RsErrorMessage(const RwChar *text);
void RsWarningMessage(const RwChar *text);
RwChar RsPathGetSeparator();
void RsCameraShowRaster(RwCamera *camera);
RwBool RsCameraBeginUpdate(RwCamera *camera);
RwBool RsAlwaysOnTop(RwBool alwaysOnTop);
RwBool RsRegisterImageLoader();
void RsMouseSetVisibility(RwBool visible);
void RsMouseSetPos(RwV2d *pos);
RwBool RsSelectDevice();
RwBool RsInputDeviceAttach(RsInputDeviceType inputDevice, RsInputEventHandler inputEventHandler);
RsEventStatus RsKeyboardEventHandler(RsEvent event, void *param);
RsEventStatus RsMouseEventHandler(RsEvent event, void *param);
RsEventStatus RsPadEventHandler(RsEvent event, void *param);
void QuitApp();
RsEventStatus RsEventHandler(RsEvent event, void *param);
void RsPathnameDestroy(RwChar *buffer);
RwChar *RsPathnameCreate(const RwChar *srcBuffer);
void RsRwTerminate();
RwBool RsRwInitialize(void *displayID);
void RsTerminate();
RwBool RsInitialize();
RwBool RsSetModelTexturePath(const RwChar *objectPathName);
RwBool RsSetPresetView(RwCamera *camera, RwInt32 viewNum);
RwBool RsSetNextPresetView(RwCamera *camera);
RwBool RsSetPreviousPresetView(RwCamera *camera);
RwBool RsDestroyPresetViews();
RwBool RsLoadPresetViews();
RwChar *RsGetPresetViewDescription();
RwBool RsSavePresetView(RwCamera *camera);
RwImage *RsGrabScreen(RwCamera *camera);
