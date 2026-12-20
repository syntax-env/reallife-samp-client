#pragma once

#include "dma.h"
#include "../Control/onsctime.h"

class CVehicle;
class CZone;

class CPlaceName
{
    CZone *pNavZone;
    UInt16 Timer;
public:
    CPlaceName();
    void Init();
    GxtChar *GetForMap(float x, float y);
    void Process();
    void ProcessAfterFrontEndShutDown();
    void Display();
};

class CCurrentVehicle
{
    CVehicle *pCurrentVehicle;
public:
    CCurrentVehicle();
    void Init();
    void Process();
    void Display();
};

class CUserDisplay
{
public:
    static CPlaceName PlaceName;
    static COnscreenTimer OnscnTimer;
    static CCurrentVehicle CurrentVehicle;
    static void Init();
    static void Process();
};
