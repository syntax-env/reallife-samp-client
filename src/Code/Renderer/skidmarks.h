#pragma once

#include "../Core/dma.h"
#include "../Maths/Vector.h"

class CActiveSkidmark;
class CVector;

// the skidmark pool's size and the points one skidmark holds
// names ours, not the original's (unconfirmed)
#define MAX_NUM_SKIDMARKS 32
#define MAX_SKIDMARK_POINTS 16

enum eSkidmarkType
{
    SKIDMARKTYPE_DEFAULT,
    SKIDMARKTYPE_MUDDY,
    SKIDMARKTYPE_SANDY,
    SKIDMARKTYPE_BLOODY,
};

class CActiveSkidmark
{
public:
    CVector aPoints[MAX_SKIDMARK_POINTS];
    float SidesX[MAX_SKIDMARK_POINTS];
    float SidesY[MAX_SKIDMARK_POINTS];
    UInt32 ID;
    UInt32 LastPointStoredTime;
    UInt32 FadeOutTime;
    UInt32 RemoveTime;
    eSkidmarkType Type;
    Int16 NumPoints;
    UInt8 Status;
    bool bUpdatedThisFrame;

    // Status's values: the DWARF's (anonymous, in the original's skidmarks.h at line 60). An active skidmark is
    // still being laid; an inactive one fades out and is removed
    enum
    {
        EMPTY,
        ACTIVE,
        INACTIVE,
    };
};

class CSkidmarks
{
public:
    static CActiveSkidmark aSkidmarks[MAX_NUM_SKIDMARKS];
    static void Init();
    static void Shutdown();
    static void Clear();
    static void Update();
    static void Render();
    static void RegisterOne(UInt32 ID, const CVector &Coors, float CarFrontX, float CarFrontY, bool *pMuddy,
                            bool *pBloody, float Width);
    static void RegisterOne(UInt32 ID, const CVector &Coors, float CarFrontX, float CarFrontY, eSkidmarkType Type,
                            bool *pBloody, float Width);
};
