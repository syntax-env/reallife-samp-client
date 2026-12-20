// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../Core/Endianness.h"
#include "../Core/dma.h"
#include "Automobile.h"
#include "../Maths/Vector.h"

class CColModel;
class CEntity;
class CPed;
class FxSystem_c;

struct HeliSearchLight
{
    CVector vecSourcePosition;
    CVector vecTargetPosition;
    float radius;
    float brightness;
    UInt32 UniqueID;
    bool8 ClipIfColliding;
    bool8 bRenderGroundLight;
    CVector vecEllipseCentre;
    CVector vecEllipseForward;
    CVector vecEllipseSide;
};

class CHeli : public CAutomobile
{
public:
    static CHeli *pHelis[2];
    static HeliSearchLight HeliSearchLights[4];
    static UInt32 NumberOfSearchLights;
    static UInt32 TestForNewRandomHelisTimer;
    static bool bPoliceHelisAllowed;
    static bool bHeliControlsCheat;
    struct CHeliFlags
    {
        UInt8 bStopFlyingForAWhile : 1;
        UInt8 bUseSearchLightOnTarget : 1;
        UInt8 bWarnTarger : 1;
    };
    CHeli::CHeliFlags m_nHeliFlags;
    float m_fYawControl;
    float m_fPitchControl;
    float m_fRollControl;
    float m_fThrottleControl;
    float m_fEngineSpeed;
    float m_fMainRotorAngle;
    float m_fRearRotorAngle;
    float m_LowestFlightHeight;
    float m_DesiredHeight;
    float m_MinHeightAboveTerrain;
    float m_FlightDirection;
    bool m_bStopFlyingForAWhile;
    UInt8 m_nSwatOnBoard;
    UInt8 m_SwatRopeActive[4];
    float m_OldSearchLightX[6];
    float m_OldSearchLightY[6];
    UInt32 m_LastSearchLightSample;
    float m_SearchLightX;
    float m_SearchLightY;
    float m_SearchLightZ;
    float m_LightBrightness;
    UInt32 m_LastTimeSearchLightWasTooFarAwayToShoot;
    UInt32 m_nNextTalkTimer;
    FxSystem_c **m_GunflashFxPtrs;
    uint8 m_FiringRateMultiplier;
    bool8 m_bSearchLightOn;
    float m_crashAndBurnTurnSpeed;
    CHeli(int, UInt8);
    virtual ~CHeli();  // vtable 0
    virtual void ProcessControl();  // vtable 11
    virtual void ProcessControlInputs(uint8 CtrlNum);  // vtable 25
    virtual void ProcessFlyingCarStuff();  // vtable 69
    virtual void PreRender();  // vtable 18
    virtual void Render();  // vtable 19
    bool SendDownSwat();
    CVector FindSwatPositionRelativeToHeli(Int32 SwatNumber);
    virtual void BlowUpCar(CEntity *pCulprit, Bool8 bInACutscene);  // vtable 42
    virtual bool SetUpWheelColModel(CColModel *pColModel) { return false; }  // vtable 44
    virtual bool BurstTyre(uint8 nWheelPieceType, bool bApplyForce) { return false; }  // vtable 45
    virtual void Fix();  // vtable 51
    virtual void SetupDamageAfterLoad();  // vtable 52
    static void InitHelis();
    static void UpdateHelis();
    static void AddHeliSearchLight(const CVector &vecSource, const CVector &vecDest, const float radius,
                                   const float brightness, UInt32 UniqueID, bool8 clipIfColliding,
                                   bool8 bRenderGroundLight);
    static void SearchLightCone(Int32 UniqueID, CVector position, CVector targetPos, float radius, float brightness,
                                bool8 clipIfColliding, bool8 doGroundLight, CVector *pVecEllipseCentre,
                                CVector *pVecEllipseForward, CVector *pVecEllipseSide, bool bFromScript,
                                float topRadius, float normalX, float normalY, float normalZ);
    static void Pre_SearchLightCone();
    static void Post_SearchLightCone();
    static void RenderAllHeliSearchLights();
    static UInt32 GetNumberOfHeliSearchLights() { return NumberOfSearchLights; }
    static CHeli *GenerateHeli(CPed *pTargetPed, bool bNewsHeli);
    static bool TestSniperCollision(CVector *pStartCoors, CVector *pEndCoors);
    static void SwitchPoliceHelis(bool bSwitch);
};
