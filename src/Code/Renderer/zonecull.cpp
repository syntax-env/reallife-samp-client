#include "zonecull.h"
#include "../Core/Camera.h"
#include "../Core/Timer.h"
#include "../Core/player.h"
#include "../Maths/Maths.h"
#include "../Peds/PlayerPed.h"

Int32 CCullZones::NumAttributeZones;
Int32 CCullZones::NumMirrorAttributeZones;
Int32 CCullZones::NumTunnelAttributeZones;
Int32 CCullZones::CurrentFlags_Camera;
Int32 CCullZones::CurrentFlags_Player;
bool CCullZones::bRenderCullzones;
bool CCullZones::bMilitaryZonesDisabled;
CAttributeZone CCullZones::aAttributeZones[MAX_ATTRIBUTE_ZONES];
CAttributeZone CCullZones::aTunnelAttributeZones[MAX_TUNNEL_ATTRIBUTE_ZONES];
CMirrorAttributeZone CCullZones::aMirrorAttributeZones[MAX_MIRROR_ATTRIBUTE_ZONES];

void CCullZones::Init()
{
    NumAttributeZones = 0;

    CurrentFlags_Camera = CurrentFlags_Player = 0;
}

void CCullZones::Update()
{
    CVector TestCoors;

    // each test every eighth frame, on frames of their own
    switch (CTimer::m_FrameCounter & 7)
    {
    case 2:
        TestCoors = *TheCamera.GetGameCamPosition();

        CurrentFlags_Camera = FindAttributesForCoors(TestCoors);
        break;

    case 6:
        TestCoors = FindPlayerCoors(-1);

        CurrentFlags_Player = FindAttributesForCoors(TestCoors);

        if ((CurrentFlags_Player & ATTRZONE_MILITARYZONE) && !bMilitaryZonesDisabled)
        {
            if (FindPlayerPed(-1)->IsAlive() == true)
            {
                FindPlayerPed(-1)->SetWantedLevelNoDrop(WANTED_LEVEL5);
            }
        }
        break;
    }
}

CVector CZoneDef::FindCenter()
{
    return CVector(CornerX + Vec1X * 0.5f + Vec2X * 0.5f, CornerY + Vec1Y * 0.5f + Vec2Y * 0.5f, (MinZ + MaxZ) * 0.5f);
}

void CZoneDef::FindBoundingBox(CVector *pMin, CVector *pMax)
{
    pMin->x = CornerX + MIN(Vec1X, 0) + MIN(Vec2X, 0);
    pMax->x = CornerX + MAX(Vec1X, 0) + MAX(Vec2X, 0);
    pMin->y = CornerY + MIN(Vec1Y, 0) + MIN(Vec2Y, 0);
    pMax->y = CornerY + MAX(Vec1Y, 0) + MAX(Vec2Y, 0);
    pMin->z = MinZ;
    pMax->z = MaxZ;
}

bool CZoneDef::IsPointWithin(CVector TestCoors)
{
    if (TestCoors.z > MinZ && TestCoors.z < MaxZ)
    {
        float TestX = TestCoors.x - CornerX;
        float TestY = TestCoors.y - CornerY;
        float DotPr1 = TestX * Vec1X + TestY * Vec1Y;

        if (DotPr1 >= 0.0f && DotPr1 <= Vec1X * Vec1X + Vec1Y * Vec1Y)
        {
            float DotPr2 = TestX * Vec2X + TestY * Vec2Y;

            if (DotPr2 >= 0.0f && DotPr2 <= Vec2X * Vec2X + Vec2Y * Vec2Y)
            {
                return true;
            }
        }
    }

    return false;
}

Int32 CCullZones::FindAttributesForCoors(CVector TestCoors)
{
    Int32 Zone;
    Int32 Flags = 0;

    for (Zone = 0; Zone < NumAttributeZones; Zone++)
    {
        if (aAttributeZones[Zone].ZoneDef.IsPointWithin(TestCoors))
        {
            Flags |= aAttributeZones[Zone].Flags;
        }
    }

    return Flags;
}

Int32 CCullZones::FindTunnelAttributesForCoors(CVector TestCoors)
{
    Int32 Zone;
    Int32 Flags = 0;

    for (Zone = 0; Zone < NumTunnelAttributeZones; Zone++)
    {
        if (aTunnelAttributeZones[Zone].ZoneDef.IsPointWithin(TestCoors))
        {
            Flags |= aTunnelAttributeZones[Zone].Flags;
        }
    }

    return Flags;
}

CMirrorAttributeZone *CCullZones::FindMirrorAttributesForCoors(CVector TestCoors)
{
    for (Int32 Zone = 0; Zone < NumMirrorAttributeZones; Zone++)
    {
        if (aMirrorAttributeZones[Zone].ZoneDef.IsPointWithin(TestCoors))
        {
            return &aMirrorAttributeZones[Zone];
        }
    }

    return NULL;
}

CAttributeZone *CCullZones::FindZoneWithStairsAttributeForPlayer()
{
    Int32 Zone;
    CVector TestCoors = FindPlayerCoors(-1);

    for (Zone = 0; Zone < NumAttributeZones; Zone++)
    {
        if ((aAttributeZones[Zone].Flags & ATTRZONE_STAIRS) && aAttributeZones[Zone].ZoneDef.IsPointWithin(TestCoors))
        {
            return &aAttributeZones[Zone];
        }
    }

    return NULL;
}

void CCullZones::AddCullZone(const CVector &posn, float ArgVec1X, float ArgVec1Y, float ArgMinZ, float ArgVec2X,
                             float ArgVec2Y, float ArgMaxZ, UInt16 ArgFlags, Int16 ArgWantedLevelDrop)
{
    // tunnel zones go in their own list (the renderer tests it) with all their flags, the rest in the main one
    if (ArgFlags & (ATTRZONE_TUNNEL | ATTRZONE_TUNNELTRANSITION))
    {
        AddTunnelAttributeZone(posn, ArgVec1X, ArgVec1Y, ArgMinZ, ArgVec2X, ArgVec2Y, ArgMaxZ, ArgFlags);

        ArgFlags &= ~(ATTRZONE_TUNNEL | ATTRZONE_TUNNELTRANSITION);
    }

    if (ArgFlags)
    {
        aAttributeZones[NumAttributeZones].ZoneDef.CornerX = posn.x - ArgVec1X - ArgVec2X;
        aAttributeZones[NumAttributeZones].ZoneDef.CornerY = posn.y - ArgVec1Y - ArgVec2Y;
        aAttributeZones[NumAttributeZones].ZoneDef.Vec1X = 2.0f * ArgVec1X;
        aAttributeZones[NumAttributeZones].ZoneDef.Vec1Y = 2.0f * ArgVec1Y;
        aAttributeZones[NumAttributeZones].ZoneDef.MinZ = ArgMinZ;
        aAttributeZones[NumAttributeZones].ZoneDef.Vec2X = 2.0f * ArgVec2X;
        aAttributeZones[NumAttributeZones].ZoneDef.Vec2Y = 2.0f * ArgVec2Y;
        aAttributeZones[NumAttributeZones].ZoneDef.MaxZ = ArgMaxZ;
        aAttributeZones[NumAttributeZones].Flags = ArgFlags;

        NumAttributeZones++;
    }
}

void CCullZones::AddTunnelAttributeZone(const CVector &posn, float ArgVec1X, float ArgVec1Y, float ArgMinZ,
                                        float ArgVec2X, float ArgVec2Y, float ArgMaxZ, UInt16 ArgFlags)
{
    aTunnelAttributeZones[NumTunnelAttributeZones].ZoneDef.CornerX = posn.x - ArgVec1X - ArgVec2X;
    aTunnelAttributeZones[NumTunnelAttributeZones].ZoneDef.CornerY = posn.y - ArgVec1Y - ArgVec2Y;
    aTunnelAttributeZones[NumTunnelAttributeZones].ZoneDef.Vec1X = 2.0f * ArgVec1X;
    aTunnelAttributeZones[NumTunnelAttributeZones].ZoneDef.Vec1Y = 2.0f * ArgVec1Y;
    aTunnelAttributeZones[NumTunnelAttributeZones].ZoneDef.MinZ = ArgMinZ;
    aTunnelAttributeZones[NumTunnelAttributeZones].ZoneDef.Vec2X = 2.0f * ArgVec2X;
    aTunnelAttributeZones[NumTunnelAttributeZones].ZoneDef.Vec2Y = 2.0f * ArgVec2Y;
    aTunnelAttributeZones[NumTunnelAttributeZones].ZoneDef.MaxZ = ArgMaxZ;
    aTunnelAttributeZones[NumTunnelAttributeZones].Flags = ArgFlags;

    NumTunnelAttributeZones++;
}

void CCullZones::AddMirrorAttributeZone(const CVector &posn, float ArgVec1X, float ArgVec1Y, float ArgMinZ,
                                        float ArgVec2X, float ArgVec2Y, float ArgMaxZ, UInt16 ArgFlags,
                                        float ArgMirrorV, float ArgMirrorNormalX, float ArgMirrorNormalY,
                                        float ArgMirrorNormalZ)
{
    aMirrorAttributeZones[NumMirrorAttributeZones].ZoneDef.CornerX = posn.x - ArgVec1X - ArgVec2X;
    aMirrorAttributeZones[NumMirrorAttributeZones].ZoneDef.CornerY = posn.y - ArgVec1Y - ArgVec2Y;
    aMirrorAttributeZones[NumMirrorAttributeZones].ZoneDef.Vec1X = 2.0f * ArgVec1X;
    aMirrorAttributeZones[NumMirrorAttributeZones].ZoneDef.Vec1Y = 2.0f * ArgVec1Y;
    aMirrorAttributeZones[NumMirrorAttributeZones].ZoneDef.MinZ = ArgMinZ;
    aMirrorAttributeZones[NumMirrorAttributeZones].ZoneDef.Vec2X = 2.0f * ArgVec2X;
    aMirrorAttributeZones[NumMirrorAttributeZones].ZoneDef.Vec2Y = 2.0f * ArgVec2Y;
    aMirrorAttributeZones[NumMirrorAttributeZones].ZoneDef.MaxZ = ArgMaxZ;
    aMirrorAttributeZones[NumMirrorAttributeZones].Flags = ArgFlags;
    aMirrorAttributeZones[NumMirrorAttributeZones].MirrorV = ArgMirrorV;
    aMirrorAttributeZones[NumMirrorAttributeZones].MirrorNormalX = ArgMirrorNormalX * 100.0f;
    aMirrorAttributeZones[NumMirrorAttributeZones].MirrorNormalY = ArgMirrorNormalY * 100.0f;
    aMirrorAttributeZones[NumMirrorAttributeZones].MirrorNormalZ = ArgMirrorNormalZ * 100.0f;

    NumMirrorAttributeZones++;
}

bool CCullZones::CamCloseInForPlayer()
{
    return (CurrentFlags_Player & ATTRZONE_CAMCLOSEIN) != 0;
}

bool CCullZones::CamStairsForPlayer()
{
    return (CurrentFlags_Player & ATTRZONE_STAIRS) != 0;
}

bool CCullZones::Cam1stPersonForPlayer()
{
    return (CurrentFlags_Player & ATTRZONE_1STPERSON) != 0;
}

bool CCullZones::NoPolice()
{
    return (CurrentFlags_Player & ATTRZONE_NOPOLICE) != 0;
}

bool CCullZones::PoliceAbandonCars()
{
    return (CurrentFlags_Player & ATTRZONE_POLICEABANDONCARS) != 0;
}

bool CCullZones::InRoomForAudio()
{
    return (CurrentFlags_Camera & ATTRZONE_INROOMFORAUDIO) != 0;
}

bool CCullZones::FewerCars()
{
    return (CurrentFlags_Player & ATTRZONE_FEWERCARS) != 0;
}

bool CCullZones::FewerPeds()
{
    return (CurrentFlags_Player & ATTRZONE_FEWERPEDS) != 0;
}

bool CCullZones::DoINeedToLoadCollision()
{
    return (CurrentFlags_Player & ATTRZONE_LOADCOLLISION) != 0;
}

bool CCullZones::CamNoRain()
{
    return (CurrentFlags_Camera & ATTRZONE_NORAIN) != 0;
}

bool CCullZones::PlayerNoRain()
{
    return (CurrentFlags_Player & ATTRZONE_NORAIN) != 0;
}

bool CCullZones::DoExtraAirResistanceForPlayer()
{
    return (CurrentFlags_Player & ATTRZONE_EXTRAAIRRESISTANCE) != 0;
}

bool IsPointWithinArbitraryArea(float TestPointX, float TestPointY, float Point1X, float Point1Y, float Point2X,
                                float Point2Y, float Point3X, float Point3Y, float Point4X, float Point4Y)
{
    if ((TestPointX - Point1X) * (Point2Y - Point1Y) - (TestPointY - Point1Y) * (Point2X - Point1X) < 0.0f)
        return false;
    if ((TestPointX - Point2X) * (Point3Y - Point2Y) - (TestPointY - Point2Y) * (Point3X - Point2X) < 0.0f)
        return false;
    if ((TestPointX - Point3X) * (Point4Y - Point3Y) - (TestPointY - Point3Y) * (Point4X - Point3X) < 0.0f)
        return false;
    if ((TestPointX - Point4X) * (Point1Y - Point4Y) - (TestPointY - Point4Y) * (Point1X - Point4X) < 0.0f)
        return false;

    return true;
}
