#include "fluff.h"
#include "Coronas.h"
#include "Sprite.h"
#include "pointlights.h"
#include "weather.h"
#include "../Core/Camera.h"
#include "../Core/Clock.h"
#include "../Core/Entity.h"
#include "../Core/ModelIndices.h"
#include "../Core/Pools.h"
#include "../Core/TimeCycle.h"
#include "../Core/Timer.h"
#include "../Core/World.h"
#include "../FrontEnd/MobileSettings.h"
#include "../Maths/Maths.h"
#include "../ModelInfo/ModelInfo.h"
#include "../Objects/CutsceneObject.h"
#include "../Objects/Object.h"
#include "../../RWMBR/SDK/src/pipe/p2/baim3d.h"

UInt8 ScrollCharSet[295] = {
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x1d, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x0a, 0x1f, 0x0a, 0x1f,
    0x0a, 0x00, 0x09, 0x1f, 0x12, 0x00, 0x18, 0x18, 0x00, 0x03, 0x03, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x01, 0x02, 0x04, 0x08, 0x10, 0x00, 0x00, 0x18, 0x00, 0x00, 0x15, 0x04, 0x1f, 0x04, 0x15, 0x00, 0x04,
    0x0e, 0x04, 0x00, 0x00, 0x00, 0x03, 0x00, 0x00, 0x00, 0x04, 0x04, 0x04, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x0e, 0x11, 0x11, 0x11, 0x0e, 0x01, 0x09, 0x1f, 0x01, 0x01, 0x03, 0x15, 0x15, 0x15, 0x09,
    0x11, 0x11, 0x15, 0x15, 0x0a, 0x02, 0x06, 0x0a, 0x1f, 0x02, 0x1d, 0x15, 0x15, 0x15, 0x12, 0x0e, 0x15, 0x15, 0x15,
    0x12, 0x18, 0x10, 0x13, 0x14, 0x18, 0x0a, 0x15, 0x15, 0x15, 0x0a, 0x08, 0x15, 0x15, 0x15, 0x0e, 0x00, 0x00, 0x0a,
    0x00, 0x00, 0x18, 0x18, 0x00, 0x03, 0x03, 0x04, 0x08, 0x1f, 0x08, 0x04, 0x00, 0x0a, 0x0a, 0x0a, 0x00, 0x04, 0x02,
    0x1f, 0x02, 0x04, 0x10, 0x10, 0x15, 0x14, 0x1d, 0x00, 0x1c, 0x14, 0x1c, 0x00, 0x0f, 0x12, 0x12, 0x12, 0x0f, 0x1f,
    0x15, 0x15, 0x15, 0x0a, 0x0e, 0x11, 0x11, 0x11, 0x0a, 0x1f, 0x11, 0x11, 0x11, 0x0e, 0x1f, 0x15, 0x15, 0x11, 0x11,
    0x1f, 0x14, 0x14, 0x10, 0x10, 0x0e, 0x11, 0x15, 0x15, 0x06, 0x1f, 0x04, 0x04, 0x04, 0x1f, 0x11, 0x11, 0x1f, 0x11,
    0x11, 0x02, 0x01, 0x01, 0x01, 0x1e, 0x1f, 0x04, 0x0c, 0x12, 0x01, 0x1f, 0x01, 0x01, 0x01, 0x01, 0x1f, 0x08, 0x06,
    0x08, 0x1f, 0x1f, 0x08, 0x04, 0x02, 0x1f, 0x0e, 0x11, 0x11, 0x11, 0x0e, 0x1f, 0x12, 0x12, 0x12, 0x0c, 0x0c, 0x12,
    0x12, 0x13, 0x0d, 0x1f, 0x14, 0x14, 0x16, 0x09, 0x09, 0x15, 0x15, 0x15, 0x02, 0x10, 0x10, 0x1f, 0x10, 0x10, 0x1e,
    0x01, 0x01, 0x01, 0x1e, 0x1c, 0x02, 0x01, 0x02, 0x1c, 0x1e, 0x01, 0x06, 0x01, 0x1e, 0x11, 0x0a, 0x04, 0x0a, 0x11,
    0x18, 0x04, 0x03, 0x04, 0x18, 0x11, 0x13, 0x15, 0x19, 0x11};

RwImVertexIndex TrailIndices[32] = {0, 1, 1, 2,  2,  3,  3,  4,  4,  5,  5,  6,  6,  7,  7,  8,
                                    8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13, 14, 14, 15, 15, 16};

CEscalator CEscalators::aArray[MAX_NUM_ESCALATORS];
Int32 CScrollBar::TonightsEvent;
CPlaneTrail CPlaneTrails::aArray[3];
bool deletingEscalator;

void CMovingThings::Init()
{
    CPlaneTrails::Init();
    CPointLights::Init();
    CEscalators::Init();
}

void CMovingThings::Shutdown()
{
    CEscalators::Shutdown();
}

void CMovingThings::Update()
{
    CPlaneTrails::Update();
    CEscalators::Update();
}

void CMovingThings::Render_BeforeClouds()
{
    CPlaneTrails::Render();
}

void CMovingThings::Render()
{
}

void CPlaneTrail::Init()
{
    Int32 Point;

    for (Point = 0; Point < NUM_PLANE_TRAIL_POINTS; Point++)
        aTimeWhenAdded[Point] = 0;
}

// A trail is the last 16 positions of a distant plane, drawn as a line: a point lives 30 s and fades out over its
// last 10 s
void CPlaneTrail::Render(float WeatherAlpha)
{
    Int32 Segment;
    Int32 Alpha, Alpha2;
    UInt32 Age;
    Int32 PointsOnLine = 0;

    Alpha = WeatherAlpha * 110.0f;
    if (Alpha)
    {
        for (Segment = 0; Segment < NUM_PLANE_TRAIL_POINTS; Segment++)
        {
            Age = CTimer::GetTimeInMilliseconds() - aTimeWhenAdded[Segment];
            if (Age > 30000)
                aTimeWhenAdded[Segment] = 0;
            else if (aTimeWhenAdded[Segment])
            {
                Alpha2 = Alpha * MIN((30000.0f - Age) / 10000.0f, 1.0f);
                RwIm3DVertexSetRGBA(&TempVertexBuffer.m_3d[PointsOnLine], 255, 255, 255, Alpha2);
                RwIm3DVertexSetPos(&TempVertexBuffer.m_3d[PointsOnLine], aPoints[Segment].x, aPoints[Segment].y,
                                   aPoints[Segment].z);
                PointsOnLine++;
            }
        }

        if (PointsOnLine >= 2)
        {
            RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);
            RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
            RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
            RwRenderStateSet(rwRENDERSTATETEXTURERASTER, NULL);

            if (RwIm3DTransform(TempVertexBuffer.m_3d, PointsOnLine, NULL, rwIM3D_VERTEXXYZ | rwIM3D_VERTEXRGBA))
            {
                RwIm3DRenderIndexedPrimitive(rwPRIMTYPELINELIST, TrailIndices, PointsOnLine * 2 - 2);
                RwIm3DEnd();
            }
        }
    }
}

// The newest point follows the plane; every 2 s the points shift down one and a new one starts
void CPlaneTrail::RegisterPoint(CVector Coors)
{
    bool bShifted = false;

    if (aTimeWhenAdded[0] && CTimer::GetTimeInMilliseconds() - aTimeWhenAdded[0] > 2000)
    {
        for (Int32 C = NUM_PLANE_TRAIL_POINTS - 1; C > 0; C--)
        {
            aPoints[C] = aPoints[C - 1];
            aTimeWhenAdded[C] = aTimeWhenAdded[C - 1];
        }
        bShifted = true;
    }

    aPoints[0] = Coors;
    if (bShifted || aTimeWhenAdded[0] == 0)
        aTimeWhenAdded[0] = CTimer::GetTimeInMilliseconds();
}

void CPlaneTrails::Init()
{
    Int32 Trail;

    for (Trail = 0; Trail < 3; Trail++)
        aArray[Trail].Init();
}

// The trails fade with clouds, fog and rain, and with a dark sky
void CPlaneTrails::Render()
{
    Int32 Trail;
    float WeatherAlpha;

    WeatherAlpha = MIN(1.0f - CWeather::CloudCoverage, 1.0f - CWeather::Foggyness);
    WeatherAlpha = MIN(WeatherAlpha, 1.0f - CWeather::Rain);
    WeatherAlpha = MIN(WeatherAlpha, MAX(MAX(CTimeCycle::GetSkyBottomRed(), CTimeCycle::GetSkyBottomGreen()),
                                         CTimeCycle::GetSkyBottomBlue()) /
                                         256.0f);

    if (WeatherAlpha > 0.0001f)
    {
        for (Trail = 0; Trail < 3; Trail++)
            aArray[Trail].Render(WeatherAlpha);
    }
}

void CPlaneTrails::RegisterPoint(CVector Coors, UInt32 ID)
{
    aArray[ID].RegisterPoint(Coors);
}

// Three planes fly ellipses round the map at a fixed height, once every 0x20000 ms (about 131 s), each with a
// blinking light (coronas 101-103) at night
void CPlaneTrails::Update()
{
    if (MobileSettings::Get(MS_Visuals) < 2)
        return;

    CVector Coors;

    Coors = CVector(2590.0f * CMaths::Sin((CTimer::GetTimeInMilliseconds() & 0x1ffff) * (TWOPI / 0x20000)),
                    2200.0f * CMaths::Cos((CTimer::GetTimeInMilliseconds() & 0x1ffff) * (TWOPI / 0x20000)), 550.0f);
    aArray[0].RegisterPoint(Coors);
    if (CClock::ms_nGameClockHours > 22 || CClock::ms_nGameClockHours < 7)
    {
        if (CTimer::GetTimeInMilliseconds() & 0x200)
            CCoronas::RegisterCorona(101, NULL, 255, 0, 0, 255, Coors, 5.0f, 2000.0f, CCoronas::CORONATYPE_HEADLIGHT,
                                     CCoronas::FLARETYPE_NONE, CCoronas::CORREFL_NONE, CCoronas::LOSCHECK_OFF,
                                     CCoronas::TRAIL_OFF, 0.0f, false, 1.5f, false, 15.0f, false, false);
        else
            CCoronas::UpdateCoronaCoors(101, Coors, 2000.0f, 0.0f);
    }

    Coors = CVector(2000.0f * CMaths::Sin((CTimer::GetTimeInMilliseconds() & 0x1ffff) * (TWOPI / 0x20000)),
                    -2600.0f * CMaths::Cos((CTimer::GetTimeInMilliseconds() & 0x1ffff) * (TWOPI / 0x20000)), 500.0f);
    aArray[1].RegisterPoint(Coors);
    if (CClock::ms_nGameClockHours > 21 || CClock::ms_nGameClockHours < 7)
    {
        if ((CTimer::GetTimeInMilliseconds() + 350) & 0x200)
            CCoronas::RegisterCorona(102, NULL, 255, 255, 128, 255, Coors, 5.0f, 2000.0f,
                                     CCoronas::CORONATYPE_HEADLIGHT, CCoronas::FLARETYPE_NONE, CCoronas::CORREFL_NONE,
                                     CCoronas::LOSCHECK_OFF, CCoronas::TRAIL_OFF, 0.0f, false, 1.5f, false, 15.0f,
                                     false, false);
        else
            CCoronas::UpdateCoronaCoors(102, Coors, 2000.0f, 0.0f);
    }

    Coors = CVector(2100.0f * CMaths::Cos((CTimer::GetTimeInMilliseconds() & 0x1ffff) * (TWOPI / 0x20000)),
                    1300.0f * CMaths::Sin((CTimer::GetTimeInMilliseconds() & 0x1ffff) * (TWOPI / 0x20000)), 600.0f);
    aArray[2].RegisterPoint(Coors);
    if (CClock::ms_nGameClockHours > 20 || CClock::ms_nGameClockHours < 6)
    {
        if ((CTimer::GetTimeInMilliseconds() + 200) & 0x200)
            CCoronas::RegisterCorona(103, NULL, 255, 255, 255, 255, Coors, 5.0f, 2000.0f,
                                     CCoronas::CORONATYPE_HEADLIGHT, CCoronas::FLARETYPE_NONE, CCoronas::CORREFL_NONE,
                                     CCoronas::LOSCHECK_OFF, CCoronas::TRAIL_OFF, 0.0f, false, 1.5f, false, 15.0f,
                                     false, false);
        else
            CCoronas::UpdateCoronaCoors(103, Coors, 2000.0f, 0.0f);
    }
}

void CPlaneBanner::Init()
{
}

void CPlaneBanner::Render()
{
}

void CPlaneBanner::Update()
{
}

void CPlaneBanner::RegisterPoint(CVector Coors)
{
}

void CPlaneBanners::Init()
{
}

void CPlaneBanners::Render()
{
}

void CPlaneBanners::Update()
{
}

void CPlaneBanners::RegisterPoint(CVector Coors, UInt32 ID)
{
}

void CEscalators::Init()
{
    Shutdown();
    for (Int32 C = 0; C < MAX_NUM_ESCALATORS; C++)
        aArray[C].SwitchOff();
}

void CEntity::RemoveEscalatorsForEntity()
{
    for (Int32 C = 0; C < MAX_NUM_ESCALATORS; C++)
    {
        if (CEscalators::aArray[C].bUsed && CEscalators::aArray[C].pOwnerEntity == this)
        {
            CEscalators::aArray[C].SwitchOff();
            CEscalators::aArray[C].bUsed = false;
        }
    }
}

void CEscalators::Update()
{
    Int32 C;

    for (C = 0; C < MAX_NUM_ESCALATORS; C++)
    {
        if (aArray[C].bUsed)
            aArray[C].Update();
    }
}

void CEscalators::Shutdown()
{
    for (Int32 C = 0; C < MAX_NUM_ESCALATORS; C++)
    {
        aArray[C].SwitchOff();
        aArray[C].bUsed = false;
    }
}

void CEscalators::AddOne(const CVector &Point1, const CVector &Point2, const CVector &Point3, const CVector &Point4,
                         bool ArgGoingDown, CEntity *pOwner)
{
    for (Int32 Slot = 0; Slot < MAX_NUM_ESCALATORS; Slot++)
    {
        if (!aArray[Slot].bUsed)
        {
            aArray[Slot].AddThisOne(Point1, Point2, Point3, Point4, ArgGoingDown, pOwner);
            return;
        }
    }
}

// An escalator runs Point1 -> Point2 -> Point3 -> Point4 (lowered by a step's height): single 0.4 m steps along
// Point2-Point3, and bigger pieces (MI_ESCALATORSTEP8, 3.2 m: eight steps) along the two end runs. StepMatrix faces the
// steps along the escalator
void CEscalator::AddThisOne(const CVector &ArgPoint1, const CVector &ArgPoint2, const CVector &ArgPoint3,
                            const CVector &ArgPoint4, bool ArgGoingDown, CEntity *pOwner)
{
    float ZShift, LengthA, LengthB, LengthC;
    CVector Forward;

    bUsed = true;

    Point1 = ArgPoint1;
    Point2 = ArgPoint2;
    Point3 = ArgPoint3;
    Point4 = ArgPoint4;

    ZShift = CModelInfo::GetColModel(MI_ESCALATORSTEP).GetBoundBox().m_vecMax.z;
    Point1.z -= ZShift;
    Point2.z -= ZShift;
    Point3.z -= ZShift;
    Point4.z -= ZShift;

    LengthB = (Point1 - Point2).Magnitude();
    LengthA = (Point2 - Point3).Magnitude();
    LengthC = (Point3 - Point4).Magnitude();

    NumNormalStepsNeeded = LengthA / 0.4f + 1.0f;
    NumBiggerStepsNeeded1 = (Int32)(LengthB / 3.2f) + 1;
    NumBiggerStepsNeeded2 = (Int32)(LengthC / 3.2f) + 1;

    Forward = ArgPoint1 - ArgPoint2;
    Forward.z = 0.0f;
    Forward.Normalise();

    StepMatrix.xz = 0.0f;
    StepMatrix.yz = 0.0f;
    StepMatrix.zz = 1.0f;
    StepMatrix.xy = Forward.x;
    StepMatrix.yy = Forward.y;
    StepMatrix.zy = 0.0f;
    StepMatrix.xx = Forward.y;
    StepMatrix.yx = -Forward.x;
    StepMatrix.zx = 0.0f;
    StepMatrix.tx = StepMatrix.ty = StepMatrix.tz = 0.0f;

    bGoingDown = ArgGoingDown;

    SpriteCenter = (Point1 + Point4) * 0.5f;
    SpriteSize = (Point1 - SpriteCenter).Magnitude();

    pOwnerEntity = pOwner;
    REGREF(pOwner, &pOwnerEntity);
}

// The steps exist only near the camera: created within 20 m of the escalator (if the object pool has room) and
// removed past 23 m. StepShift is how far, in steps (0-1), they have moved; they're placed along the runs every frame
void CEscalator::Update()
{
    Int32 C;

    if (!bActive)
    {
        if ((TheCamera.GetPosition() - SpriteCenter).Magnitude() < SpriteSize + 20.0f)
        {
            if (CPools::GetObjectPool().GetNoOfFreeSpaces() >
                NumNormalStepsNeeded + NumBiggerStepsNeeded1 + NumBiggerStepsNeeded2 + 10)
            {
                bActive = true;
                StepShift = 0.0f;
                for (C = 0; C < NumNormalStepsNeeded; C++)
                {
                    pSteps[C] = new CObject(MI_ESCALATORSTEP, true);
                    if (pSteps[C])
                    {
                        pSteps[C]->SetPosition(Point2);
                        CWorld::Add(pSteps[C]);
                        pSteps[C]->ObjectCreatedBy = GAME_OBJECT;
                    }
                }
                for (C = 0; C < NumBiggerStepsNeeded1 + NumBiggerStepsNeeded2; C++)
                {
                    pSteps[NumNormalStepsNeeded + C] = new CObject(MI_ESCALATORSTEP8, true);
                    if (pSteps[NumNormalStepsNeeded + C])
                    {
                        pSteps[NumNormalStepsNeeded + C]->SetPosition(Point2);
                        CWorld::Add(pSteps[NumNormalStepsNeeded + C]);
                        pSteps[NumNormalStepsNeeded + C]->ObjectCreatedBy = GAME_OBJECT;
                    }
                }
            }
        }
    }

    if (bActive)
    {
        float StepShiftSpeed = 0.04f;
        float StepShiftChange = CTimer::GetTimeStep() * StepShiftSpeed;

        if (bGoingDown)
        {
            StepShift -= StepShiftChange;
            StepShift += 1.0f;
        }
        else
            StepShift += StepShiftChange;
        StepShift -= (Int32)StepShift;

        for (C = 0; C < NumNormalStepsNeeded; C++)
        {
            CVector Coors, MoveSpeed;
            CVector Diff = Point3 - Point2;
            Diff.Normalise();
            MoveSpeed = Diff * 0.016f;
            if (bGoingDown)
                MoveSpeed = -MoveSpeed;

            if (pSteps[C])
            {
                Coors = Point3 - Diff * (((float)C - StepShift + 1.0f) * 0.4f);
                pSteps[C]->GetMatrix() = StepMatrix;
                pSteps[C]->GetMatrix().tx = Coors.x;
                pSteps[C]->GetMatrix().ty = Coors.y;
                pSteps[C]->GetMatrix().tz = Coors.z;
                pSteps[C]->SetMoveSpeed(MoveSpeed);
                pSteps[C]->UpdateRwMatrix();
                pSteps[C]->UpdateRwFrame();
                pSteps[C]->RemoveAndAdd();
            }
        }

        for (C = 0; C < NumBiggerStepsNeeded1; C++)
        {
            CVector Coors, MoveSpeed;
            Int32 StepC = NumNormalStepsNeeded + C;
            CVector Diff = Point2 - Point1;
            Diff.Normalise();
            MoveSpeed = Diff * 0.016f;
            if (bGoingDown)
                MoveSpeed = -MoveSpeed;

            if (pSteps[StepC])
            {
                Coors = Point1 + Diff * ((C * 8 + 4) * 0.4f + StepShift * 0.4f);
                pSteps[StepC]->GetMatrix() = StepMatrix;
                pSteps[StepC]->GetMatrix().tx = Coors.x;
                pSteps[StepC]->GetMatrix().ty = Coors.y;
                pSteps[StepC]->GetMatrix().tz = Coors.z;
                pSteps[StepC]->SetMoveSpeed(MoveSpeed);
                pSteps[StepC]->UpdateRwMatrix();
                pSteps[StepC]->UpdateRwFrame();
                pSteps[StepC]->RemoveAndAdd();
            }
        }

        for (C = 0; C < NumBiggerStepsNeeded2; C++)
        {
            CVector Coors, MoveSpeed;
            Int32 StepC = NumNormalStepsNeeded + NumBiggerStepsNeeded1 + C;
            CVector Diff = Point4 - Point3;
            Diff.Normalise();
            MoveSpeed = Diff * 0.016f;
            if (bGoingDown)
                MoveSpeed = -MoveSpeed;

            if (pSteps[StepC])
            {
                Coors = Point3 + Diff * ((C * 8 + 4) * 0.4f + StepShift * 0.4f);
                pSteps[StepC]->GetMatrix() = StepMatrix;
                pSteps[StepC]->GetMatrix().tx = Coors.x;
                pSteps[StepC]->GetMatrix().ty = Coors.y;
                pSteps[StepC]->GetMatrix().tz = Coors.z;
                pSteps[StepC]->SetMoveSpeed(MoveSpeed);
                pSteps[StepC]->UpdateRwMatrix();
                pSteps[StepC]->UpdateRwFrame();
                pSteps[StepC]->RemoveAndAdd();
            }
        }

        if ((TheCamera.GetPosition() - SpriteCenter).Magnitude() > SpriteSize + 23.0f)
            SwitchOff();
    }
}

void CEscalator::SwitchOff()
{
    if (bActive)
    {
        for (Int32 C = 0; C < NumNormalStepsNeeded + NumBiggerStepsNeeded1 + NumBiggerStepsNeeded2; C++)
        {
            if (pSteps[C])
            {
                CWorld::Remove(pSteps[C]);
                deletingEscalator = true;
                delete pSteps[C];
                deletingEscalator = false;
                pSteps[C] = NULL;
            }
        }
        bActive = false;
    }
}
