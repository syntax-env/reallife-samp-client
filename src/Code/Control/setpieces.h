#pragma once

#include "../Core/dma.h"
#include "../Maths/Vector2D.h"

class CAutomobile;
class CCopPed;

class CSetPiece
{
public:
    // Type's values: the DWARF's anonymous enum in the class (setpieces.h:34)
    enum
    {
        SP_NONE,
        SP_TWOCOPCARSINALLEY,  // two cop cars drive slowly at a player on foot
        SP_CARBLOCKINGPLAYERFROMSIDE,  // a cop car comes out to block the player's car
        SP_CARRAMMINGPLAYERFROMSIDE,  // a cop car comes out to ram the player's car
        SP_CREATECOPPERONFOOT,  // a cop runs at a player on foot
        SP_CREATETWOCOPPERSONFOOT,  // two cops run at a player on foot
        SP_TWOCARSBLOCKINGPLAYERFROMSIDE,  // two cop cars come out to block the player's car
        SP_TWOCARSRAMMINGPLAYERFROMSIDE,  // two cop cars come out to ram the player's car
        SP_TWOFASTCOPCARSINALLEY,  // as SP_TWOCOPCARSINALLEY, faster
    };

    UInt32 LastActivationTime;
    Int16 iActivationAreaMinX;
    Int16 iActivationAreaMinY;
    Int16 iActivationAreaMaxX;
    Int16 iActivationAreaMaxY;
    Int16 iGenerationCoors1X;
    Int16 iGenerationCoors1Y;
    Int16 iGenerationCoors2X;
    Int16 iGenerationCoors2Y;
    Int16 iHelperPoint1X;
    Int16 iHelperPoint1Y;
    Int16 iHelperPoint2X;
    Int16 iHelperPoint2Y;
    UInt8 Type;
    // the coordinates are kept in quarter units (bodies at setpieces.h:44-69, from their users)
    void SetActivationAreaMin(CVector2D NewVal)
    {
        iActivationAreaMinX = NewVal.x * 4.0f;
        iActivationAreaMinY = NewVal.y * 4.0f;
    }
    void SetActivationAreaMax(CVector2D NewVal)
    {
        iActivationAreaMaxX = NewVal.x * 4.0f;
        iActivationAreaMaxY = NewVal.y * 4.0f;
    }
    void SetGenerationCoors1(CVector2D NewVal)
    {
        iGenerationCoors1X = NewVal.x * 4.0f;
        iGenerationCoors1Y = NewVal.y * 4.0f;
    }
    void SetGenerationCoors2(CVector2D NewVal)
    {
        iGenerationCoors2X = NewVal.x * 4.0f;
        iGenerationCoors2Y = NewVal.y * 4.0f;
    }
    void SetHelperPoint1(CVector2D NewVal)
    {
        iHelperPoint1X = NewVal.x * 4.0f;
        iHelperPoint1Y = NewVal.y * 4.0f;
    }
    void SetHelperPoint2(CVector2D NewVal)
    {
        iHelperPoint2X = NewVal.x * 4.0f;
        iHelperPoint2Y = NewVal.y * 4.0f;
    }
    float GetActivationAreaMinX() { return iActivationAreaMinX / 4.0f; }
    float GetActivationAreaMinY() { return iActivationAreaMinY / 4.0f; }
    float GetActivationAreaMaxX() { return iActivationAreaMaxX / 4.0f; }
    float GetActivationAreaMaxY() { return iActivationAreaMaxY / 4.0f; }
    float GetGenerationCoors1X() { return iGenerationCoors1X / 4.0f; }
    float GetGenerationCoors1Y() { return iGenerationCoors1Y / 4.0f; }
    float GetGenerationCoors2X() { return iGenerationCoors2X / 4.0f; }
    float GetGenerationCoors2Y() { return iGenerationCoors2Y / 4.0f; }
    float GetHelperPoint1X() { return iHelperPoint1X / 4.0f; }
    float GetHelperPoint1Y() { return iHelperPoint1Y / 4.0f; }
    float GetHelperPoint2X() { return iHelperPoint2X / 4.0f; }
    float GetHelperPoint2Y() { return iHelperPoint2Y / 4.0f; }
    CVector2D GetGenerationCoors1() { return CVector2D(GetGenerationCoors1X(), GetGenerationCoors1Y()); }
    CVector2D GetGenerationCoors2() { return CVector2D(GetGenerationCoors2X(), GetGenerationCoors2Y()); }
    CVector2D GetHelperPoint1() { return CVector2D(GetHelperPoint1X(), GetHelperPoint1Y()); }
    CVector2D GetHelperPoint2() { return CVector2D(GetHelperPoint2X(), GetHelperPoint2Y()); }
    // inline: the static initialiser's copies are at setpieces.h:71
    CSetPiece()
    {
        Type = SP_NONE;
        LastActivationTime = 0;
    }
    void Update();
    CAutomobile *TryToGenerateCopCar(CVector2D Coors, CVector2D DirectionPoint);
    CCopPed *TryToGenerateCopPed(CVector2D Coors);
};

#define NUM_SETPIECES (210)

class CSetPieces
{
public:
    static Int32 NumSetPieces;
    static bool bDebug;
    static CSetPiece aSetPieces[NUM_SETPIECES];
    static void Init();
    static void AddOne(UInt8 Type, CVector2D ActivationAreaMin, CVector2D ActivationAreaMax, CVector2D GenerationCoors1,
                       CVector2D HelperPoint1, CVector2D GenerationCoors2, CVector2D HelperPoint2);
    static void Update();
    static bool Save();
    static bool Load();
};
