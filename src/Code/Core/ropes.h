// Partial: declarations are added as decompiled units need them.
#pragma once

#include "dma.h"
#include "../Maths/Vector.h"
#include "../../OSWrapper/arch64define.h"

class CEntity;
class CObject;
class CPhysical;

// CRope::RopeType, the DWARF's anonymous enum (Ropes.h:11): the winches hanging from helicopters, the cranes'
// ropes and the others (the SWAT peds' ropes)
enum
{
    ROPETYPE_NONE,
    ROPETYPE_WINCHMAGNET,
    ROPETYPE_WINCHPEOPLEPICKUP,
    ROPETYPE_RCHELI,
    ROPETYPE_CRANEDOCKS,
    ROPETYPE_CRANEBUILDINGSITE,
    ROPETYPE_CRANEQUARRY,
    ROPETYPE_CRANELASVEGAS,
    ROPETYPE_OTHER,
};

// CRopes::PlayerControlsCrane: which crane the player is working, the DWARF's anonymous enum (Ropes.h:77)
enum
{
    CONTROL_NONE,
    CONTROL_DOCKCRANE,
    CONTROL_BUILDINGSITECRANE,
    CONTROL_LASVEGASCRANE,
    CONTROL_QUARRYCRANE,
};

// name ours, not the original's (unconfirmed)
#define NUM_ROPE_POINTS 32  // the points along a rope (aCoors' and aSpeeds' size)

class CRope
{
public:
    CVector aCoors[NUM_ROPE_POINTS];
    CVector aSpeeds[NUM_ROPE_POINTS];
    u_native ID;
    float GroundHeight;
    float m_RopeLength;
    float m_SegmentLength;
    CPhysical *pConnectedTo;
    CObject *m_pWinchHookObject;
    CPhysical *m_pWinchCarriedObject;
    float m_fWinchHeight;
    UInt32 TimeToBeKeptAliveTill;
    UInt8 FixedAtNode;
    UInt8 RopeType;
    UInt8 m_WinchDisabled;
    UInt8 bUpdatedThisFrame : 1;
    UInt8 bWeightInRope : 1;
    UInt8 bSitOnGround : 1;
    bool DoControlsApply();
    void Update();
    void Render();
    void Remove();
    bool UpdateWeightInRope(CVector WeightCoors, float RelativeWeight, CVector *pNewWeightCoors);
    void CreateHookObjectForRope();
    void ReleasePickedUpObject();
    void PickUpObject(CEntity *pToBePickedUp);
};

class CRopes
{
public:
    static CRope aRopes[8];
    static Int32 PlayerControlsCrane;
    static void Init();
    static void Update();
    static void Render();
    static void Shutdown();
    static Int32 RegisterRope(u_native ID, UInt32 ArgRopeType, CVector Coors, bool bKeepAliveForAWhile,
                              UInt8 ArgFixedAtNode, bool bArgSitOnGround, CPhysical *pArgConnectedTo, Int32 LifeTime);
    static void SetSpeedOfTopNode(UInt32 ID, CVector Speed);
    static bool FindCoorsAlongRope(UInt32 ID, float DistAlongRope, CVector *pResult, CVector *pResultSpeed);
    static bool IsCarriedByRope(CPhysical *pPhysical);
    static Int32 FindRope(u_native ID);
    static float FindPickUpHeight(CEntity *pCarried);
    static int CreateRopeForSwatPed(const CVector &Coors);
    // inline: no out-of-line copy in the original (CPlayerPed::ProcessControl inlines it, Ropes.h:108)
    static bool IsPlayerControllingACrane() { return PlayerControlsCrane != CONTROL_NONE; }
    static void GetPlayerToControlDockCrane() { PlayerControlsCrane = CONTROL_DOCKCRANE; }
    static void GetPlayerToControlBuildingSiteCrane() { PlayerControlsCrane = CONTROL_BUILDINGSITECRANE; }
    static void GetPlayerToControlQuarryCrane() { PlayerControlsCrane = CONTROL_QUARRYCRANE; }
    static void GetPlayerToControlLasVegasCrane() { PlayerControlsCrane = CONTROL_LASVEGASCRANE; }
    static void GetPlayerToNotControlAnyCranes() { PlayerControlsCrane = CONTROL_NONE; }
};
