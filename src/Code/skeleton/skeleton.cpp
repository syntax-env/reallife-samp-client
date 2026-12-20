#include <ctype.h>
#include <math.h>
#include <string.h>
#include "../RwStuff/setup.h"
#include "skeleton.h"
#include "platform.h"
#include "../../OSWrapper/OS_BASE/OS/OSSystem.h"
#include "../../RWMBR/SDK/os/mbr/ostypes.h"
#include "../../RWMBR/SDK/src/bacamera.h"
#include "../../RWMBR/SDK/src/baframe.h"
#include "../../RWMBR/SDK/src/baimage.h"
#include "../../RWMBR/SDK/src/batextur.h"
#include "../../RWMBR/SDK/src/plcore/badevice.h"
#include "../../RWMBR/SDK/src/plcore/bafsys.h"
#include "../../RWMBR/SDK/src/plcore/balibtyp.h"
#include "../../RWMBR/SDK/src/plcore/bamatrix.h"
#include "../../RWMBR/SDK/src/plcore/batypes.h"
#include "../../RWMBR/SDK/src/plcore/bavector.h"
#include "../RwStuff/MemoryMgr.h"

// names ours, not the original's (unconfirmed)
#define RESOURCE_ARENA_SIZE 0x400000  // RenderWare's resource arena: 4 MB
#define DEFAULT_MAX_FPS 30

static RwUInt16 KeysNormal[256] = {
    rsNULL, rsNULL,   rsNULL, rsNULL, rsNULL,  rsNULL,    rsNULL, rsNULL,  rsNULL, rsNULL, 13,     rsNULL, rsNULL,
    rsNULL, rsNULL,   rsNULL, rsNULL, rsNULL,  rsNULL,    rsNULL, rsNULL,  rsNULL, rsNULL, rsNULL, rsNULL, rsNULL,
    rsNULL, rsNULL,   rsNULL, rsNULL, rsNULL,  rsNULL,    ' ',    '!',     '"',    '#',    '$',    '%',    '&',
    '\'',   '(',      ')',    '*',    '+',     ',',       '-',    '.',     '/',    '0',    '1',    '2',    '3',
    '4',    '5',      '6',    '7',    '8',     '9',       ':',    ';',     '<',    '=',    '>',    '?',    '@',
    'A',    'B',      'C',    'D',    'E',     'F',       'G',    'H',     'I',    'J',    'K',    'L',    'M',
    'N',    'O',      'P',    'Q',    'R',     'S',       'T',    'U',     'V',    'W',    'X',    'Y',    'Z',
    '[',    '\\',     ']',    '^',    '_',     '`',       'a',    'b',     'c',    'd',    'e',    'f',    'g',
    'h',    'i',      'j',    'k',    'l',     'm',       'n',    'o',     'p',    'q',    'r',    's',    't',
    'u',    'v',      'w',    'x',    'y',     'z',       '{',    '|',     '}',    '~',    127,    27,     rsF1,
    rsF2,   rsF3,     rsF4,   rsF5,   rsF6,    rsF7,      rsF8,   rsF9,    rsF10,  rsF11,  rsF12,  rsINS,  127,
    rsHOME, rsEND,    rsPGUP, rsPGDN, rsUP,    rsDOWN,    rsLEFT, rsRIGHT, rsINS,  127,    rsHOME, rsEND,  rsPGUP,
    rsPGDN, rsUP,     rsDOWN, rsLEFT, rsRIGHT, rsNUMLOCK, '/',    '*',     '-',    '+',    13,     ' ',    8,
    9,      rsCAPSLK, 13,     rsNULL, rsNULL,  rsNULL,    rsNULL, rsNULL,  rsNULL, rsNULL, rsNULL, rsNULL, rsNULL,
    rsNULL, rsNULL,   rsNULL, rsNULL, rsNULL,  rsNULL,    rsNULL, rsNULL,  rsNULL, rsNULL, rsNULL, rsNULL, rsNULL,
    rsNULL, rsNULL,   rsNULL, rsNULL, rsNULL,  rsNULL,    rsNULL, rsNULL,  rsNULL, rsNULL, rsNULL, rsNULL, rsNULL,
    rsNULL, rsNULL,   rsNULL, rsNULL, rsNULL,  rsNULL,    rsNULL, rsNULL,  rsNULL, rsNULL, rsNULL, rsNULL, rsNULL,
    rsNULL, rsNULL,   rsNULL, rsNULL, rsNULL,  rsNULL,    rsNULL, rsNULL,  rsNULL, rsNULL, rsNULL, rsNULL, rsNULL,
    rsNULL, rsNULL,   rsNULL, rsNULL, rsNULL,  rsNULL,    rsNULL, rsNULL,  rsNULL, rsNULL, rsNULL, rsNULL, rsNULL,
    rsNULL, rsNULL,   rsNULL, rsNULL, rsNULL,  rsNULL,    rsNULL, rsNULL,  rsNULL,
};

static RwUInt16 KeysShifted[256] = {
    rsNULL, rsNULL,   rsNULL, rsNULL, rsNULL,  rsNULL,    rsNULL, rsNULL,  rsNULL, rsNULL, 13,     rsNULL, rsNULL,
    rsNULL, rsNULL,   rsNULL, rsNULL, rsNULL,  rsNULL,    rsNULL, rsNULL,  rsNULL, rsNULL, rsNULL, rsNULL, rsNULL,
    rsNULL, rsNULL,   rsNULL, rsNULL, rsNULL,  rsNULL,    ' ',    '!',     '"',    '#',    '$',    '%',    '&',
    '"',    '(',      ')',    '*',    '+',     '<',       '_',    '>',     '?',    ')',    '!',    '@',    '#',
    '$',    '%',      '^',    '&',    '*',     '(',       ':',    ':',     '<',    '+',    '>',    '?',    '@',
    'A',    'B',      'C',    'D',    'E',     'F',       'G',    'H',     'I',    'J',    'K',    'L',    'M',
    'N',    'O',      'P',    'Q',    'R',     'S',       'T',    'U',     'V',    'W',    'X',    'Y',    'Z',
    '{',    '|',      '}',    '^',    '_',     '~',       'A',    'B',     'C',    'D',    'E',    'F',    'G',
    'H',    'I',      'J',    'K',    'L',     'M',       'N',    'O',     'P',    'Q',    'R',    'S',    'T',
    'U',    'V',      'W',    'X',    'Y',     'Z',       '{',    '|',     '}',    '~',    127,    27,     rsF1,
    rsF2,   rsF3,     rsF4,   rsF5,   rsF6,    rsF7,      rsF8,   rsF9,    rsF10,  rsF11,  rsF12,  rsINS,  127,
    rsHOME, rsEND,    rsPGUP, rsPGDN, rsUP,    rsDOWN,    rsLEFT, rsRIGHT, rsINS,  127,    rsHOME, rsEND,  rsPGUP,
    rsPGDN, rsUP,     rsDOWN, rsLEFT, rsRIGHT, rsNUMLOCK, '/',    '*',     '-',    '+',    13,     ' ',    8,
    9,      rsCAPSLK, 13,     rsNULL, rsNULL,  rsNULL,    rsNULL, rsNULL,  rsNULL, rsNULL, rsNULL, rsNULL, rsNULL,
    rsNULL, rsNULL,   rsNULL, rsNULL, rsNULL,  rsNULL,    rsNULL, rsNULL,  rsNULL, rsNULL, rsNULL, rsNULL, rsNULL,
    rsNULL, rsNULL,   rsNULL, rsNULL, rsNULL,  rsNULL,    rsNULL, rsNULL,  rsNULL, rsNULL, rsNULL, rsNULL, rsNULL,
    rsNULL, rsNULL,   rsNULL, rsNULL, rsNULL,  rsNULL,    rsNULL, rsNULL,  rsNULL, rsNULL, rsNULL, rsNULL, rsNULL,
    rsNULL, rsNULL,   rsNULL, rsNULL, rsNULL,  rsNULL,    rsNULL, rsNULL,  rsNULL, rsNULL, rsNULL, rsNULL, rsNULL,
    rsNULL, rsNULL,   rsNULL, rsNULL, rsNULL,  rsNULL,    rsNULL, rsNULL,  rsNULL, rsNULL, rsNULL, rsNULL, rsNULL,
    rsNULL, rsNULL,   rsNULL, rsNULL, rsNULL,  rsNULL,    rsNULL, rsNULL,  rsNULL,
};

typedef struct PresetView PresetView;

struct PresetView
{
    RwV3d pos;
    RwReal el;
    RwReal az;
    RwReal nearClip;
    RwReal farClip;
    RwChar *description;
    PresetView *next;
};

static RwV3d Xaxis = {1.0f, 0.0f, 0.0f};
static RwV3d Yaxis = {0.0f, 1.0f, 0.0f};
// not in the DWARF: only read, so folded into the code and dropped (unconfirmed)
static RwV3d Zaxis = {0.0f, 0.0f, 1.0f};

static RwChar ViewsFileName[] = "./views.txt";

static PresetView *PresetViews = NULL;
static RwInt32 NumPresetViews = 0;
static RwInt32 CurrentPresetView = -1;

RsGlobalType RsGlobal;
GlobalScene Scene;

RwUInt8 RsKeyFromScanCode(RwUInt8 scan, RwBool shiftKeyDown)
{
    return shiftKeyDown ? KeysShifted[scan] : KeysNormal[scan];
}

RwUInt32 RsTimer()
{
    return psTimer();
}

void RsWindowSetText(const RwChar *text)
{
    OS_SystemSetEmulatorTitle(text);
}

void RsErrorMessage(const RwChar *text)
{
    RsKeyStatus ks;

    ks.keyCharCode = rsNULL;
    RsKeyboardEventHandler(rsKEYUP, &ks);

    psErrorMessage(text);
}

void RsWarningMessage(const RwChar *text)
{
    RsKeyStatus ks;

    ks.keyCharCode = rsNULL;
    RsKeyboardEventHandler(rsKEYUP, &ks);

    psWarningMessage(text);
}

RwChar RsPathGetSeparator()
{
    return psPathGetSeparator();
}

void RsCameraShowRaster(RwCamera *camera)
{
    psCameraShowRaster(camera);
}

RwBool RsCameraBeginUpdate(RwCamera *camera)
{
    return psCameraBeginUpdate(camera);
}

RwBool RsAlwaysOnTop(RwBool alwaysOnTop)
{
    return psAlwaysOnTop(alwaysOnTop);
}

RwBool RsRegisterImageLoader()
{
    return TRUE;
}

static RwBool RsSetDebug()
{
    return TRUE;
}

void RsMouseSetVisibility(RwBool visible)
{
    psMouseSetVisibility(visible);
}

void RsMouseSetPos(RwV2d *pos)
{
}

RwBool RsSelectDevice()
{
    return psSelectDevice();
}

RwBool RsInputDeviceAttach(RsInputDeviceType inputDevice, RsInputEventHandler inputEventHandler)
{
    switch (inputDevice)
    {
    case rsKEYBOARD:
        RsGlobal.keyboard.inputEventHandler = inputEventHandler;
        RsGlobal.keyboard.used = TRUE;
        break;
    case rsMOUSE:
        RsGlobal.mouse.inputEventHandler = inputEventHandler;
        RsGlobal.mouse.used = TRUE;
        break;
    case rsPAD:
        RsGlobal.pad.inputEventHandler = inputEventHandler;
        RsGlobal.pad.used = TRUE;
        break;
    default:
        return FALSE;
    }

    return TRUE;
}

static RwBool rsCommandLine(RwChar *arg)
{
    RsEventHandler(rsFILELOAD, arg);

    return TRUE;
}

static RwBool rsPreInitCommandLine(RwChar *arg)
{
    if (!strcmp(arg, "-vms"))
        return TRUE;

    return FALSE;
}

RsEventStatus RsKeyboardEventHandler(RsEvent event, void *param)
{
    if (RsGlobal.keyboard.used)
        return RsGlobal.keyboard.inputEventHandler(event, param);

    return rsEVENTNOTPROCESSED;
}

RsEventStatus RsMouseEventHandler(RsEvent event, void *param)
{
    if (RsGlobal.mouse.used)
        return RsGlobal.mouse.inputEventHandler(event, param);

    return rsEVENTNOTPROCESSED;
}

RsEventStatus RsPadEventHandler(RsEvent event, void *param)
{
    if (RsGlobal.pad.used)
        return RsGlobal.pad.inputEventHandler(event, param);

    return rsEVENTNOTPROCESSED;
}

void QuitApp()
{
    RsGlobal.quit = TRUE;
}

RsEventStatus RsEventHandler(RsEvent event, void *param)
{
    RsEventStatus result;
    RsEventStatus es;

    es = AppEventHandler(event, param);

    if (event == rsQUITAPP)
        RsGlobal.quit = TRUE;

    if (es == rsEVENTNOTPROCESSED)
    {
        switch (event)
        {
        case rsSELECTDEVICE:
            result = (RsSelectDevice() ? rsEVENTPROCESSED : rsEVENTERROR);
            break;
        case rsCOMMANDLINE:
            result = (rsCommandLine((RwChar *)param) ? rsEVENTPROCESSED : rsEVENTERROR);
            break;
        case rsPREINITCOMMANDLINE:
            result = (rsPreInitCommandLine((RwChar *)param) ? rsEVENTPROCESSED : rsEVENTERROR);
            break;
        case rsINITDEBUG:
            result = (RsSetDebug() ? rsEVENTPROCESSED : rsEVENTERROR);
            break;
        case rsREGISTERIMAGELOADER:
            result = (RsRegisterImageLoader() ? rsEVENTPROCESSED : rsEVENTERROR);
            break;
        case rsRWTERMINATE:
            RsRwTerminate();
            result = rsEVENTPROCESSED;
            break;
        case rsRWINITIALIZE:
            result = (RsRwInitialize(param) ? rsEVENTPROCESSED : rsEVENTERROR);
            break;
        case rsTERMINATE:
            RsTerminate();
            result = rsEVENTPROCESSED;
            break;
        case rsINITIALIZE:
            result = (RsInitialize() ? rsEVENTPROCESSED : rsEVENTERROR);
            break;
        default:
            result = es;
            break;
        }
    }
    else
        result = es;

    return result;
}

void RsPathnameDestroy(RwChar *buffer)
{
    psPathnameDestroy(buffer);
}

RwChar *RsPathnameCreate(const RwChar *srcBuffer)
{
    return psPathnameCreate(srcBuffer);
}

void RsRwTerminate()
{
    RwEngineStop();
    RwEngineClose();
    RwEngineTerm();
}

RwBool RsRwInitialize(void *displayID)
{
    RwEngineOpenParams openParams;

    if (!RwEngineInit(psGetMemoryFunctions(), 0, RESOURCE_ARENA_SIZE))
        return FALSE;

    RsEventHandler(rsINITDEBUG, NULL);

    psInstallFileSystem();

    if (RsEventHandler(rsPLUGINATTACH, NULL) == rsEVENTERROR)
        return FALSE;

    if (RsEventHandler(rsINPUTDEVICEATTACH, NULL) == rsEVENTERROR)
        return FALSE;

    openParams.displayID = displayID;

    if (!RwEngineOpen(&openParams))
    {
        RwEngineTerm();
        return FALSE;
    }

    if (RsEventHandler(rsSELECTDEVICE, displayID) == rsEVENTERROR)
    {
        RwEngineClose();
        RwEngineTerm();
        return FALSE;
    }

    if (!RwEngineStart())
    {
        RwEngineClose();
        RwEngineTerm();
        return FALSE;
    }

    RsEventHandler(rsREGISTERIMAGELOADER, NULL);

    psNativeTextureSupport();

    RwTextureSetMipmapping(TRUE);
    RwTextureSetAutoMipmapping(FALSE);

    return TRUE;
}

void RsTerminate()
{
    psTerminate();
}

RwBool RsInitialize()
{
    RwBool result;

    RsGlobal.appName = "GTA: San Andreas";
    RsGlobal.screenWidth = DEFAULT_SCREEN_WIDTH;
    RsGlobal.screenHeight = DEFAULT_SCREEN_HEIGHT;
    RsGlobal.maxFPS = DEFAULT_MAX_FPS;

    RsGlobal.quit = FALSE;

    RsGlobal.keyboard.inputDeviceType = rsKEYBOARD;
    RsGlobal.keyboard.inputEventHandler = NULL;
    RsGlobal.keyboard.used = FALSE;

    RsGlobal.mouse.inputDeviceType = rsMOUSE;
    RsGlobal.mouse.inputEventHandler = NULL;
    RsGlobal.mouse.used = FALSE;

    RsGlobal.pad.inputDeviceType = rsPAD;
    RsGlobal.pad.inputEventHandler = NULL;
    RsGlobal.pad.used = FALSE;

    result = psInitialize();

    return result;
}

RwBool RsSetModelTexturePath(const RwChar *objectPathName)
{
    RwChar imagePath[1024], separator;
    RwChar texturesPath[1024];
    RwChar temp[16];
    RwInt32 i;

    separator = RsPathGetSeparator();

    rwstrcpy(imagePath, objectPathName);
    i = rwstrlen(imagePath);
    while (i-- > 0)
    {
        if (imagePath[i] == '.')
        {
            imagePath[i] = separator;
            imagePath[i + 1] = ';';
            imagePath[i + 2] = '\0';
            break;
        }
    }

    rwstrcpy(texturesPath, objectPathName);
    i = rwstrlen(texturesPath);
    while (i-- > 0)
    {
        if (texturesPath[i] == separator)
        {
            texturesPath[i + 1] = '\0';
            break;
        }
    }

    rwsprintf(temp, "textures%c", separator);

    rwstrcat(imagePath, texturesPath);
    rwstrcat(imagePath, temp);

    RwImageSetPath(imagePath);

    return TRUE;
}

RwBool RsSetPresetView(RwCamera *camera, RwInt32 viewNum)
{
    RwFrame *frame;
    RwMatrix *matrix;
    RwV3d *pos;
    PresetView *view;
    RwInt32 count;

    if (camera && NumPresetViews)
    {
        if (viewNum < 0 || viewNum >= NumPresetViews)
            return FALSE;

        CurrentPresetView = viewNum;

        view = PresetViews;
        count = NumPresetViews - viewNum;
        frame = RwCameraGetFrame(camera);

        while (--count > 0 && view)
            view = view->next;

        RwFrameSetIdentity(frame);
        RwFrameRotate(frame, &Xaxis, -view->el, rwCOMBINEREPLACE);
        RwFrameRotate(frame, &Yaxis, view->az, rwCOMBINEPOSTCONCAT);
        RwFrameTranslate(frame, &view->pos, rwCOMBINEPOSTCONCAT);
        RwFrameUpdateObjects(frame);

        RwCameraSetNearClipPlane(camera, view->nearClip);
        RwCameraSetFarClipPlane(camera, view->farClip);

        return TRUE;
    }

    return FALSE;
}

RwBool RsSetNextPresetView(RwCamera *camera)
{
    if (camera && NumPresetViews)
    {
        CurrentPresetView++;
        if (CurrentPresetView >= NumPresetViews)
            CurrentPresetView = 0;

        return RsSetPresetView(camera, CurrentPresetView) ? TRUE : FALSE;
    }

    return FALSE;
}

RwBool RsSetPreviousPresetView(RwCamera *camera)
{
    if (camera && NumPresetViews)
    {
        CurrentPresetView--;
        if (CurrentPresetView < 0)
            CurrentPresetView = NumPresetViews - 1;

        return RsSetPresetView(camera, CurrentPresetView) ? TRUE : FALSE;
    }

    return FALSE;
}

RwBool RsDestroyPresetViews()
{
    PresetView *view = PresetViews;
    PresetView *ptr;

    while (view)
    {
        ptr = view->next;
        if (view->description)
            CMemoryMgr::Free(view->description);
        CMemoryMgr::Free(view);
        view = ptr;
    }

    PresetViews = NULL;
    NumPresetViews = 0;

    return TRUE;
}

RwBool RsLoadPresetViews()
{
    RwChar *path;
    RwFileFunctions *fileFuncs;
    RwChar line[1024];
    void *fp;
    RwReal el, az;
    RwV3d pos;
    RwReal farClip;
    RwReal nearClip;
    PresetView *view;
    RwChar description[64];
    RwInt32 result;
    RwInt32 length;

    RsDestroyPresetViews();

    CurrentPresetView = -1;

    fileFuncs = RwOsGetFileInterface();
    if (fileFuncs)
    {
        path = RsPathnameCreate(ViewsFileName);
        fp = fileFuncs->rwfopen(path, "r");
        RsPathnameDestroy(path);

        if (fp)
        {
            while (fileFuncs->rwfgets(line, 1023, fp))
            {
                RwChar *dst, *src;

                length = rwstrlen(line);

                src = dst = line;
                while (*src)
                {
                    if (isprint(*src))
                        *dst++ = *src;
                    src++;
                }
                *dst = '\0';

                result = rwsscanf(line, "%f%f%f%f%f%f%f %[^\0]", &pos.x, &pos.y, &pos.z, &el, &az, &nearClip, &farClip,
                                  description);
                if (result >= 7)
                {
                    if (result == 7)
                        rwsprintf(description, "%s%d", "View", NumPresetViews);

                    view = (PresetView *)CMemoryMgr::Malloc(sizeof(PresetView));
                    if (!view)
                    {
                        RsErrorMessage("Out of memory - not all preset views loaded");
                        return FALSE;
                    }

                    view->pos = pos;
                    view->el = el;
                    view->az = az;
                    view->nearClip = nearClip;
                    view->farClip = farClip;

                    view->description = (RwChar *)CMemoryMgr::Malloc(rwstrlen(description) + 1);
                    if (!view->description)
                    {
                        RsErrorMessage("Out of memory - not all preset views loaded");
                        CMemoryMgr::Free(view);
                        return FALSE;
                    }

                    rwstrcpy(view->description, description);

                    view->next = PresetViews;
                    PresetViews = view;
                    NumPresetViews++;
                }
            }

            fileFuncs->rwfclose(fp);
        }
    }

    return NumPresetViews != 0 ? TRUE : FALSE;
}

static void CameraElAzPosFromLTM(RwCamera *camera, RwReal *elevation, RwReal *azimuth, RwV3d *pos)
{
    RwFrame *frame;
    RwV3d *at;
    RwMatrix *matrix;
    RwReal dot;
    RwV3d projAt;

    frame = RwCameraGetFrame(camera);
    matrix = RwFrameGetLTM(frame);
    at = RwMatrixGetAt(matrix);

    *pos = *RwMatrixGetPos(matrix);

    dot = RwV3dDotProduct(at, &Yaxis);
    if (dot > 1.0f)
        dot = 1.0f;
    else if (dot < -1.0f)
        dot = -1.0f;

    *elevation = -acos(dot) * 180.0f / rwPI + 90.0f;

    RwV3dScale(&projAt, &Yaxis, dot);
    RwV3dSub(&projAt, at, &projAt);

    RwV3dNormalize(&projAt, &projAt);

    dot = RwV3dDotProduct(&projAt, &Zaxis);
    if (dot > 1.0f)
        dot = 1.0f;
    else if (dot < -1.0f)
        dot = -1.0f;

    *azimuth = acos(dot) * 180.0f / rwPI;
    if (RwV3dDotProduct(&projAt, &Xaxis) < 0.0f)
        *azimuth = -*azimuth;
}

RwChar *RsGetPresetViewDescription()
{
    PresetView *view;
    RwInt32 count;

    if (!NumPresetViews || CurrentPresetView == -1)
        return NULL;

    view = PresetViews;
    count = NumPresetViews - CurrentPresetView;

    while (--count > 0 && view)
        view = view->next;

    return view->description;
}

RwBool RsSavePresetView(RwCamera *camera)
{
    RwChar *path;
    RwFileFunctions *fileFuncs;
    RwChar line[1024];
    void *fp;
    RwReal el, az;
    RwV3d pos;
    RwUInt32 length;
    RwBool result = FALSE;

    fileFuncs = RwOsGetFileInterface();
    if (fileFuncs)
    {
        path = RsPathnameCreate(ViewsFileName);
        fp = fileFuncs->rwfopen(path, "a");
        RsPathnameDestroy(path);

        if (fp)
        {
            CameraElAzPosFromLTM(camera, &el, &az, &pos);

            rwsprintf(line, "%0.6f %0.6f %0.6f  %0.6f %0.6f  %0.6f %0.6f %s%d\n", pos.x, pos.y, pos.z, el, az,
                      RwCameraGetNearClipPlane(camera), RwCameraGetFarClipPlane(camera), "View", NumPresetViews);

            length = rwstrlen(line);

            if (fileFuncs->rwfputs(line, fp) > 0)
            {
                result = RsLoadPresetViews();
                if (result)
                    RsSetPresetView(camera, NumPresetViews - 1);
            }
            else
            {
                RsErrorMessage("Cannot write to preset view file");
                result = FALSE;
            }

            fileFuncs->rwfclose(fp);
        }
        else
            RsErrorMessage("Cannot open preset view file");
    }

    return result;
}

RwImage *RsGrabScreen(RwCamera *camera)
{
    return psGrabScreen(camera);
}
