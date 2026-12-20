// CBirds::Update: the flight update copies the bird's DesiredSpeed into the DWARF's function-scope local first (the
// original's line 922 loads DesiredSpeed.z): its loads then come before ms_fTimeStep's, so 1 - SpeedChange ranks
// above Speed.z and Reassociate keeps Speed.z * (1 - SpeedChange). The circling rotation is GetTimeStep() * 0.002f
// (the literal pool's 0x3b03126f).
#include "birds.h"
#include "clouds.h"
#include "Sprite.h"
#include "specialfx.h"
#include "weather.h"
#include "../Collision/ColLine.h"
#include "../Collision/ColSphere.h"
#include "../Collision/Collision.h"
#include "../Core/Camera.h"
#include "../Core/Clock.h"
#include "../Core/Game.h"
#include "../Core/General.h"
#include "../Core/Timer.h"
#include "../Core/World.h"
#include "../Maths/Maths.h"
#include "../Maths/matrix.h"
#include "../Vehicles/WaterLevel.h"
#include "../../RWMBR/SDK/src/pipe/p2/baim3d.h"
#include "../../RWMBR/SDK/src/plcore/baimmedi.h"

// name ours, not the original's (unconfirmed)
#define BIRDS_FIRST_HOUR 6  // flocks appear from this game hour
#define BIRDS_LAST_HOUR 22  // until this one
#define SEAGULL_MAX_WATER_DISTANCE 30.0f  // the camera this near water gets seagulls
#define MAX_NUM_VULTURES 3
#define SEAGULL_RANGE 45.0f  // how far from the camera each kind is created and flies
#define VULTURE_RANGE 80.0f
#define PIGEON_RANGE 40.0f

CBird CBirds::aBirds[MAX_NUM_BIRDS];
Int32 CBirds::NumberOfBirds;
bool CBirds::bHasBirdBeenShot;
CVector CBirds::BirdShotAt;

// each bird's offset from the flock's creation point, by its place in the flock
static const float BirdOffsetInFlockX[MAX_NUM_BIRDS] = {0.0f, -1.0f, 2.0f, -3.0f, 1.0f, -2.0f};
static const float BirdOffsetInFlockY[MAX_NUM_BIRDS] = {0.0f, -1.0f, -2.0f, 1.0f, 1.0f, -2.0f};
static const float BirdOffsetInFlockZ[MAX_NUM_BIRDS] = {0.0f, 0.5f, 1.0f, 0.7f, 2.0f, 1.2f};

void CBirds::Init()
{
    Int32 C;

    for (C = 0; C < MAX_NUM_BIRDS; C++)
        aBirds[C].bActive = false;

    NumberOfBirds = 0;
    bHasBirdBeenShot = false;
}

void CBirds::Update()
{
    CBird *pBird;
    const CVector CamPosn = TheCamera.GetPosition();
    Int32 Type, Bird;

    // a new flock at most once every 512 frames, outside interiors and between 6:00 and 22:00
    if (CGame::currArea == AREA_MAIN_MAP && NumberOfBirds < MAX_NUM_BIRDS &&
        CClock::ms_nGameClockHours >= BIRDS_FIRST_HOUR && CClock::ms_nGameClockHours < BIRDS_LAST_HOUR &&
        (CTimer::m_FrameCounter & 511) == 6)
    {
        Int32 NumBirdsToBeCreated, Random, Random2;
        float Range, HeightOffset, Angle;
        CVector FlightDir;

        NumBirdsToBeCreated = CGeneral::GetRandomNumberInRange(0, MAX_NUM_BIRDS - NumberOfBirds) + 1;

        if (TheCamera.DistanceToWater < SEAGULL_MAX_WATER_DISTANCE)
        {
            Type = SEAGULL;
        }
        else if (CWeather::WeatherRegion == WEATHERREGION_DESERT)
        {
            Type = VULTURE;
            // no more than three vultures in the sky
            NumBirdsToBeCreated = MIN(NumBirdsToBeCreated, MAX_NUM_VULTURES - NumberOfBirds);
        }
        else
        {
            Type = PIGEON;
        }

        if (NumBirdsToBeCreated > 0)
        {
            Random = CGeneral::GetRandomNumber();
            Random2 = CGeneral::GetRandomNumber();

            switch (Type)
            {
            case SEAGULL:
                Range = SEAGULL_RANGE;
                HeightOffset = CGeneral::GetRandomNumberInRange(4.0f, 13.0f);
                break;
            case VULTURE:
                Range = VULTURE_RANGE;
                HeightOffset = CGeneral::GetRandomNumberInRange(15.0f, 25.0f);
                break;
            default:
                Range = PIGEON_RANGE;
                HeightOffset = CGeneral::GetRandomNumberInRange(2.0f, 10.0f);
                break;
            }

            float CreationZ = CamPosn.z + HeightOffset;

            if (CreationZ > 5.0f)
            {
                if (CGeneral::GetRandomNumber() & 1)
                {
                    Angle = (CGeneral::GetRandomNumber() & 255) * 0.024531251f;  // 6.28 / 256: any direction
                }
                else
                {
                    // ahead of the camera, within half a radian either side
                    CVector CamForward = TheCamera.GetMatrix().GetForward();
                    CamForward.z = 0.0f;
                    if (CamForward.x == 0.0f)
                        CamForward.x = 0.01f;
                    CamForward.Normalise();
                    float CamOrientation = CMaths::ATan2(CamForward.x, CamForward.y);
                    Angle = CamOrientation + ((CGeneral::GetRandomNumber() & 255) - 128) / 256.0f;
                }

                CVector CreationCoors(CamPosn.x + Range * CMaths::Sin(Angle), CamPosn.y + Range * CMaths::Cos(Angle),
                                      CreationZ);
                float WaterZ;

                if (!CWaterLevel::GetWaterLevelNoWaves(CreationCoors.x, CreationCoors.y, CreationCoors.z, &WaterZ, NULL,
                                                       NULL) ||
                    WaterZ + 4.0f < CreationZ)
                {
                    CVector FlightTarget;
                    CVector InFront = TheCamera.GetMatrix().GetForward();
                    InFront.z = 0.0f;
                    InFront.Normalise();
                    FlightTarget = CamPosn;
                    FlightTarget += InFront * 8.0f;
                    FlightTarget.z = CreationZ;

                    CreateNumberOfBirds(CreationCoors, FlightTarget, NumBirdsToBeCreated, Type, true);
                }
            }
        }
    }

    // one bird a frame is removed once it's out of its range of the camera
    Int32 TestBird = CTimer::m_FrameCounter % MAX_NUM_BIRDS;
    if (aBirds[TestBird].bActive)
    {
        if ((aBirds[TestBird].Coors.x - CamPosn.x) * (aBirds[TestBird].Coors.x - CamPosn.x) +
                (aBirds[TestBird].Coors.y - CamPosn.y) * (aBirds[TestBird].Coors.y - CamPosn.y) >
            aBirds[TestBird].Range * aBirds[TestBird].Range)
        {
            aBirds[TestBird].bActive = false;
            NumberOfBirds--;
        }
    }

    CVector CamPos;
    CVector CandidateCoors, DesiredSpeed;
    float SpeedChange;

    for (Bird = 0; Bird < MAX_NUM_BIRDS; Bird++)
    {
        pBird = &aBirds[Bird];

        if (pBird->bActive && pBird->Activity == CACT_FLYAWAYATRANDOM &&
            CTimer::GetTimeInMilliseconds() > pBird->StartMovementTime)
        {
            if (pBird->bCircle)
            {
                // a circling bird (some vultures) turns its desired heading a little every frame
                float Rotation = CTimer::GetTimeStep() * 0.002f;
                float OldSpeedX = pBird->DesiredSpeed.x;
                float OldSpeedY = pBird->DesiredSpeed.y;
                pBird->DesiredSpeed.x = OldSpeedX * CMaths::Cos(Rotation) + OldSpeedY * CMaths::Sin(Rotation);
                pBird->DesiredSpeed.y = OldSpeedY * CMaths::Cos(Rotation) - OldSpeedX * CMaths::Sin(Rotation);
            }

            DesiredSpeed = pBird->DesiredSpeed;
            SpeedChange = CMaths::Min(CTimer::GetTimeStepInSeconds() * 0.5f, 1.0f);
            pBird->Speed = DesiredSpeed * SpeedChange + pBird->Speed * (1.0f - SpeedChange);
            pBird->Coors += pBird->Speed * CTimer::GetTimeStepInSeconds();
            pBird->Orientation = CMaths::ATan2(DesiredSpeed.x, DesiredSpeed.y);
        }
    }
}

void CBirds::CreateNumberOfBirds(CVector CreationCoors, CVector TargetCoors, Int32 NumBirdsToBeCreated, Int32 Type,
                                 bool bLineTest)
{
    Int32 FreeSlot;
    float Range;

    switch (Type)
    {
    case SEAGULL:
        Range = SEAGULL_RANGE;
        break;
    case VULTURE:
        Range = VULTURE_RANGE;
        break;
    default:
        Range = PIGEON_RANGE;
        break;
    }

    for (Int32 NumBird = 0; NumBird < NumBirdsToBeCreated; NumBird++)
    {
        FreeSlot = 0;
        while (FreeSlot < MAX_NUM_BIRDS && aBirds[FreeSlot].bActive)
            FreeSlot++;

        if (FreeSlot < MAX_NUM_BIRDS)
        {
            CBird *pBird = &aBirds[FreeSlot];
            pBird->Coors = CreationCoors;

            CVector FlightDir = TargetCoors - CreationCoors;
            FlightDir.Normalise();
            TargetCoors = FlightDir * Range * 2.4f + pBird->Coors;

            // with bLineTest, a bird whose flight path is blocked isn't created

            if (!bLineTest || CWorld::GetIsLineOfSightClear(pBird->Coors, TargetCoors, true, false, false, false, false,
                                                            false, false))
            {
                Int32 RandomSpeed = CGeneral::GetRandomNumber() % 31;
                pBird->bActive = true;
                pBird->Activity = CACT_FLYAWAYATRANDOM;
                pBird->Orientation = CMaths::ATan2(FlightDir.x, FlightDir.y);
                pBird->FlapTime = 1000 - 12 * RandomSpeed;
                pBird->StartMovementTime = 0;
                pBird->Coors.x += BirdOffsetInFlockX[NumBird];
                pBird->Coors.y += BirdOffsetInFlockY[NumBird];
                pBird->Coors.z += BirdOffsetInFlockZ[NumBird];
                pBird->bCircle = false;
                pBird->Range = Range;

                switch (Type)
                {
                case SEAGULL:
                    pBird->DesiredSpeed = FlightDir * (RandomSpeed * 0.02f + 4.0f);
                    pBird->Speed = pBird->DesiredSpeed;
                    pBird->R = pBird->G = pBird->B = (CGeneral::GetRandomNumber() & 63) + 80;
                    pBird->WingR = pBird->WingG = pBird->WingB = (CGeneral::GetRandomNumber() & 63) + 180;
                    pBird->Scale = CGeneral::GetRandomNumberInRange(0.8f, 1.2f);
                    pBird->FlapTime = 1000 - 12 * RandomSpeed;
                    break;
                case VULTURE:
                    pBird->DesiredSpeed = FlightDir * (RandomSpeed * 0.02f + 3.0f);
                    pBird->Speed = pBird->DesiredSpeed;
                    pBird->R = 30;
                    pBird->G = 15;
                    pBird->B = 10;
                    pBird->WingR = 80;
                    pBird->WingG = 15;
                    pBird->WingB = 10;
                    pBird->Scale = CGeneral::GetRandomNumberInRange(2.0f, 2.5f);
                    pBird->FlapTime = 1500 - 12 * RandomSpeed;
                    // about half the vultures glide (one flap every 1000 seconds), and about half circle
                    if (CGeneral::GetRandomNumber() & 4)
                        pBird->FlapTime = 1000000;
                    if (CGeneral::GetRandomNumber() & 8)
                        pBird->bCircle = true;
                    break;
                case PIGEON:
                    pBird->DesiredSpeed = FlightDir * (RandomSpeed * 0.02f + 5.0f);
                    pBird->Speed = pBird->DesiredSpeed;
                    pBird->R = pBird->G = pBird->B = CGeneral::GetRandomNumber() | 128;
                    pBird->WingR = pBird->WingG = pBird->WingB = CGeneral::GetRandomNumber() | 128;
                    pBird->Scale = CGeneral::GetRandomNumberInRange(0.5f, 0.6f);
                    pBird->FlapTime = 500 - 6 * RandomSpeed;
                    break;
                }

                NumberOfBirds++;
            }
        }
    }
}

void CBirds::Render()
{
    Int32 Bird;
    CVector SpriteCoors;
    float Scale, ScaleX, ScaleY;

    if (NumberOfBirds == 0)
        return;

    TempBufferIndicesStored = 0;
    TempBufferVerticesStored = 0;

    for (Bird = 0; Bird < MAX_NUM_BIRDS; Bird++)
    {
        CBird *pBird = &aBirds[Bird];

        if (pBird->bActive)
        {
            CMatrix BirdMat;
            BirdMat.SetTranslate(pBird->Coors);

            // flying birds bob up and down once a flap
            if (pBird->Activity == CACT_FLYAWAYATRANDOM || pBird->Activity == CACT_FLYTOWARDSCAM)
                BirdMat.tz += 0.1f * CMaths::Sin(((CTimer::GetTimeInMilliseconds() + Bird * 100) % (pBird->FlapTime)) *
                                                 (6.28f / (pBird->FlapTime)));

            RwV3d ScreenCoors;
            if (CSprite::CalcScreenCoors(BirdMat.GetTranslate(), &ScreenCoors, &ScaleX, &ScaleY, false, true))
            {
                float DisplayOrientation = pBird->Orientation;
                BirdMat.xz = BirdMat.yz = 0.0f;
                BirdMat.zz = pBird->Scale;
                BirdMat.xx = pBird->Scale * CMaths::Cos(DisplayOrientation);
                BirdMat.yx = -pBird->Scale * CMaths::Sin(DisplayOrientation);
                BirdMat.zx = 0.0f;
                BirdMat.xy = pBird->Scale * CMaths::Sin(DisplayOrientation);
                BirdMat.yy = pBird->Scale * CMaths::Cos(DisplayOrientation);
                BirdMat.zy = 0.0f;

                if (pBird->Activity == CACT_FLYAWAYATRANDOM || pBird->Activity == CACT_FLYTOWARDSCAM)
                {
                    // each bird is two mirrored halves of 8 vertices (body and wing, Vertex 0-7 below) and 10
                    // triangles each: 16 vertices and 60 indices
                    static UInt32 BirdIndices[30] = {0, 3, 1, 0, 2, 3, 2, 4, 5, 2, 5, 3, 0, 1, 3,
                                                     0, 3, 2, 2, 5, 4, 2, 3, 5, 0, 6, 7, 0, 7, 6};

                    for (Int32 C = 0; C < 30; C++)
                    {
                        TempBufferRenderIndexList[TempBufferIndicesStored + C] =
                            TempBufferVerticesStored + BirdIndices[C];
                        TempBufferRenderIndexList[TempBufferIndicesStored + C + 30] =
                            TempBufferVerticesStored + 8 + BirdIndices[C];
                    }

                    Scale = 0.5f;

                    // the wing's two segments flap a sixth of a flap apart, and birds bigger than scale 1 flap less far
                    float Angle1 = -CMaths::Sin(
                        (((CTimer::GetTimeInMilliseconds() + Bird * 100) + (pBird->FlapTime / 6)) % (pBird->FlapTime)) *
                        (6.28f / (pBird->FlapTime)));
                    float Angle2 = -CMaths::Sin(((CTimer::GetTimeInMilliseconds() + Bird * 100) % (pBird->FlapTime)) *
                                                (6.28f / (pBird->FlapTime)));

                    Angle1 /= MAX(pBird->Scale, 1.0f);
                    Angle2 /= MAX(pBird->Scale, 1.0f);

                    float Segment1X = Scale * CMaths::Cos(Angle1);
                    float Segment1Z = Scale * CMaths::Sin(Angle1);
                    float Segment2X = Scale * CMaths::Cos(Angle2);
                    float Segment2Z = Scale * CMaths::Sin(Angle2);

                    static float YCoors[8] = {0.25f, -0.25f, 0.25f, -0.25f, 0.0f, -0.25f, -0.35f, -0.35f};
                    static float UCoors[8] = {0.0f, 1.0f, 0.0f, 1.0f, 0.0f, 1.0f, 1.0f, 0.5f};
                    static float VCoors[8] = {0.5f, 0.5f, 0.75f, 0.75f, 1.0f, 1.0f, 1.0f, 0.5f};

                    CVector Diff = pBird->Coors - TheCamera.GetPosition();
                    float Dist = Diff.Magnitude();
                    UInt32 Opaqueness = 255;

                    // fades out over the last 30% of the bird's range
                    if (Dist > pBird->Range * 0.7f)
                        Opaqueness =
                            255.0f * CMaths::Max(0.0f, 1.0f + (Dist - pBird->Range * 0.7f) / (pBird->Range * -0.3f));

                    for (Int32 Vertex = 0; Vertex < 8; Vertex++)
                    {
                        CVector VtxCoorsOrg, VtxCoors;
                        UInt8 VertR, VertG, VertB;

                        switch (Vertex)
                        {
                        case 0:
                        case 1:
                        case 7:
                            VtxCoorsOrg.x = 0.0f;
                            VtxCoorsOrg.z = 0.0f;
                            VertR = pBird->R;
                            VertG = pBird->G;
                            VertB = pBird->B;
                            break;
                        case 6:
                            VtxCoorsOrg.x = 0.1f;
                            VtxCoorsOrg.z = 0.0f;
                            VertR = pBird->R;
                            VertG = pBird->G;
                            VertB = pBird->B;
                            break;
                        case 2:
                        case 3:
                            VtxCoorsOrg.x = Segment1X;
                            VtxCoorsOrg.z = Segment1Z;
                            VertR = pBird->R;
                            VertG = pBird->G;
                            VertB = pBird->B;
                            break;
                        case 4:
                        case 5:
                            VtxCoorsOrg.x = Segment1X + Segment2X;
                            VtxCoorsOrg.z = Segment1Z + Segment2Z;
                            VertR = pBird->WingR;
                            VertG = pBird->WingG;
                            VertB = pBird->WingB;
                            break;
                        }

                        VtxCoorsOrg.y = YCoors[Vertex];
                        VtxCoors = BirdMat * VtxCoorsOrg;

                        RwIm3DVertexSetRGBA(&TempVertexBuffer.m_3d[TempBufferVerticesStored + Vertex], VertR, VertG,
                                            VertB, Opaqueness);
                        RwIm3DVertexSetPos(&TempVertexBuffer.m_3d[TempBufferVerticesStored + Vertex], VtxCoors.x,
                                           VtxCoors.y, VtxCoors.z);
                        RwIm3DVertexSetU(&TempVertexBuffer.m_3d[TempBufferVerticesStored + Vertex], UCoors[Vertex]);
                        RwIm3DVertexSetV(&TempVertexBuffer.m_3d[TempBufferVerticesStored + Vertex], VCoors[Vertex]);

                        // the other half: mirrored and a little darker
                        VtxCoorsOrg.x = -VtxCoorsOrg.x;
                        VtxCoors = BirdMat * VtxCoorsOrg;
                        VertR *= 0.8f;
                        VertG *= 0.8f;
                        VertB *= 0.8f;

                        RwIm3DVertexSetRGBA(&TempVertexBuffer.m_3d[TempBufferVerticesStored + Vertex + 8], VertR, VertG,
                                            VertB, Opaqueness);
                        RwIm3DVertexSetPos(&TempVertexBuffer.m_3d[TempBufferVerticesStored + Vertex + 8], VtxCoors.x,
                                           VtxCoors.y, VtxCoors.z);
                        RwIm3DVertexSetU(&TempVertexBuffer.m_3d[TempBufferVerticesStored + Vertex + 8], UCoors[Vertex]);
                        RwIm3DVertexSetV(&TempVertexBuffer.m_3d[TempBufferVerticesStored + Vertex + 8], VCoors[Vertex]);
                    }

                    TempBufferIndicesStored += 60;
                    TempBufferVerticesStored += 16;
                }
            }
        }
    }

    if (TempBufferIndicesStored)
    {
        RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
        RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
        RwRenderStateSet(rwRENDERSTATETEXTUREADDRESS, (void *)rwTEXTUREADDRESSCLAMP);
        RwRenderStateSet(rwRENDERSTATEFOGENABLE, (void *)FALSE);
        RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);
        RwRaster *pRaster = RwTextureGetRaster(gpCloudTex[1]);
        RwRenderStateSet(rwRENDERSTATETEXTURERASTER, pRaster);

        CBrightLights::RenderOutGeometryBuffer();
    }
}

void CBirds::Shutdown()
{
    Int32 Bird;

    for (Bird = 0; Bird < MAX_NUM_BIRDS; Bird++)
    {
        if (aBirds[Bird].bActive)
            aBirds[Bird].bActive = false;
    }

    NumberOfBirds = 0;
}

void CBirds::HandleGunShot(const CVector *pShotStart, const CVector *pShotEnd)
{
    Int32 Bird;

    for (Bird = 0; Bird < MAX_NUM_BIRDS; Bird++)
    {
        if (aBirds[Bird].bActive)
        {
            CColLine ShotLine(*pShotStart, *pShotEnd);
            CColSphere BirdSphere;
            BirdSphere.m_vecCentre = aBirds[Bird].Coors;
            BirdSphere.m_fRadius = 0.5f;

            if (CCollision::TestLineSphere(ShotLine, BirdSphere))
            {
                bHasBirdBeenShot = true;
                BirdShotAt = aBirds[Bird].Coors;
                aBirds[Bird].bActive = false;
                NumberOfBirds--;
            }
        }
    }
}
