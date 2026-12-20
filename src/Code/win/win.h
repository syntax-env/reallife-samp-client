#pragma once

#include "../MSVC PC files/msvc_pch_emu.h"
#include "../../RWMBR/SDK/os/mbr/ostypes.h"
#include "../../RWMBR/SDK/src/plcore/batypes.h"

typedef struct
{
    RwBool fullScreen;
    RwV2d lastMousePos;
    RwUInt32 lastRenderTime;
} psGlobalType;

// the original's (its DWARF: win.h:228, a constant)
const int NUM_OF_GAME_JOYS = 2;

struct JoyStruct
{
    UINT wDeviceID;
    bool bJoyAttachedToPort;
    bool bZAxisPresent;
    bool bZRotPresent;
    DWORD wVendorID;
    DWORD wProductID;
};

class CJoySticks
{
public:
    JoyStruct JoyStickNum[NUM_OF_GAME_JOYS];
    CJoySticks();
    void ClearJoyInfo(int JoyNumber);
};
