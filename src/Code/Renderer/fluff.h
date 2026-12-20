// Partial: from the DWARF; declarations are added as decompiled units need them.
#pragma once

#include "../Core/dma.h"
#include "../Maths/Vector.h"
#include "../Maths/matrix.h"

class CEntity;
class CEscalator;
class CObject;
class CPlaneBanner;
class CPlaneTrail;

// the points a plane trail keeps and the escalator pool's size
// names ours, not the original's (unconfirmed)
#define NUM_PLANE_TRAIL_POINTS 16
#define MAX_NUM_ESCALATORS 32
class CVector;

class CMovingThings
{
public:
    static void Init();
    static void Shutdown();
    static void Update();
    static void Render_BeforeClouds();
    static void Render();
};

class CScrollBar
{
public:
    UInt32 TimerInString;
    char *String;
    CVector Coors;
    UInt32 CurrCharInString;
    UInt32 NumCharsInCurrString;
    float dX;
    float dY;
    float dZ;
    float Brightness;
    UInt8 ScrollValues[40];
    UInt8 Type;
    bool Active;
    UInt8 R;
    UInt8 G;
    UInt8 B;
    float SpriteSize;
    static Int32 TonightsEvent;
    CScrollBar();
    void Init(CVector, CVector, UInt8, UInt8, UInt8, UInt8, float);
    void Update();
    void Render();
};

class CPlaneTrail
{
public:
    CVector aPoints[NUM_PLANE_TRAIL_POINTS];
    UInt32 aTimeWhenAdded[NUM_PLANE_TRAIL_POINTS];
    void Init();
    void Render(float WeatherAlpha);
    void RegisterPoint(CVector Coors);
};

class CPlaneTrails
{
public:
    static CPlaneTrail aArray[3];
    static void Init();
    static void Render();
    static void RegisterPoint(CVector Coors, UInt32 ID);
    static void Update();
};

class CPlaneBanner
{
public:
    CVector aPoints[8];
    void Init();
    void Render();
    void Update();
    void RegisterPoint(CVector Coors);
};

class CPlaneBanners
{
public:
    static CPlaneBanner aArray[5];
    static void Init();
    static void Render();
    static void Update();
    static void RegisterPoint(CVector Coors, UInt32 ID);
};

class CEscalator
{
public:
    CVector Point1;
    CVector Point2;
    CVector Point3;
    CVector Point4;
    CMatrix StepMatrix;
    bool bUsed;
    bool bActive;
    bool bGoingDown;
    Int32 NumNormalStepsNeeded;
    Int32 NumBiggerStepsNeeded1;
    Int32 NumBiggerStepsNeeded2;
    float FractionPoint2;
    float FractionPoint3;
    CVector SpriteCenter;
    float SpriteSize;
    float StepShift;
    CEntity *pOwnerEntity;
    CObject *pSteps[42];
    // the bodies aren't in the DWARF; from what the global array's constructor and destructor do
    CEscalator()
    {
        bActive = false;
        for (Int32 C = 0; C < 42; C++)
            pSteps[C] = NULL;
    }
    ~CEscalator() {}
    void AddThisOne(const CVector &ArgPoint1, const CVector &ArgPoint2, const CVector &ArgPoint3,
                    const CVector &ArgPoint4, bool ArgGoingDown, CEntity *pOwner);
    void Update();
    void SwitchOff();
};

class CEscalators
{
public:
    static CEscalator aArray[MAX_NUM_ESCALATORS];
    static void Init();
    static void Update();
    static void Shutdown();
    static void AddOne(const CVector &Point1, const CVector &Point2, const CVector &Point3, const CVector &Point4,
                       bool ArgGoingDown, CEntity *pOwner);
};
