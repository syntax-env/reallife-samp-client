#include "watercannon.h"
#include "../Collision/ColPoint.h"
#include "../Core/Camera.h"
#include "../Core/Fire.h"
#include "../Core/General.h"
#include "../Core/Pad.h"
#include "../Core/Pools.h"
#include "../Core/Timer.h"
#include "../Core/World.h"
#include "../Core/player.h"
#include "../Effects/fx.h"
#include "../Effects/fxSystem.h"
#include "../Effects/fxUtils.h"
#include "../Event/Events.h"
#include "../Maths/Maths.h"
#include "../Peds/Ped.h"
#include "../Peds/copped.h"
#include "../Peds/PedIntelligence.h"
#include "../Vehicles/Automobile.h"
#include "../../RWMBR/SDK/src/baframe.h"
#include "../../RWMBR/SDK/src/pipe/p2/baim3d.h"
#include "../Core/ModelIds.h"

// name ours, not the original's (unconfirmed): the original's macros aren't in the DWARF
#define DEGTORAD(x) ((x) * PI / 180.0f)

CWaterCannon CWaterCannons::aCannons[NUM_WATERCANNONS];

static RwIm3DVertex WaterCannonVertices[12];
static RwImVertexIndex WaterCannonIndexList[18];

void CWaterCannon::Init()
{
    ID = 0;
    PointClosestToOrigin = 0;
    LastTimeElementStored = CTimer::GetTimeInMilliseconds();

    for (Int16 i = 0; i < NUM_WATERCANNON_POINTS; i++)
    {
        aPointsUsed[i] = false;
    }

    for (int32 i = 0; i < 3; i++)
    {
        int32 indexOff = i * 6;
        int32 vertexOff = i * 4;

        WaterCannonIndexList[indexOff + 0] = vertexOff + 0;
        WaterCannonIndexList[indexOff + 1] = vertexOff + 1;
        WaterCannonIndexList[indexOff + 2] = vertexOff + 2;
        WaterCannonIndexList[indexOff + 3] = vertexOff + 1;
        WaterCannonIndexList[indexOff + 4] = vertexOff + 3;
        WaterCannonIndexList[indexOff + 5] = vertexOff + 2;
    }

    m_AEWaterCannonAudioEntity.Initialise(this);
}

void CWaterCannon::Update_OncePerFrame(Int16 StreamNumber)
{
    Int16 i, Point;

    // from 150 ms after Init on (nothing else sets LastTimeElementStored), the ring moves on a slot every frame,
    // freeing the oldest drop for the next input
    if (CTimer::GetTimeInMilliseconds() > LastTimeElementStored + 150)
    {
        PointClosestToOrigin = (PointClosestToOrigin + 1) % NUM_WATERCANNON_POINTS;
        aPointsUsed[PointClosestToOrigin] = false;
    }

    for (i = 0; i < NUM_WATERCANNON_POINTS; i++)
    {
        if (aPointsUsed[i])
        {
            aSpeed[i].z -= CTimer::ms_fTimeStep * 0.004f;
            aPoints[i] += aSpeed[i] * CTimer::ms_fTimeStep;
        }
    }

    for (i = 0; i < NUM_WATERCANNON_POINTS; i++)
    {
        if (aPointsUsed[i])
        {
            gFireManager.ExtinguishPointWithWater(aPoints[i], 2.0f, 0.5f);
        }
    }

    if (((CTimer::m_FrameCounter + StreamNumber) & 3) == 0)
    {
        PushPeds();
    }

    for (Point = 0; Point < NUM_WATERCANNON_POINTS; Point++)
    {
        if (aPointsUsed[Point])
            return;
    }

    ID = 0;
}

void CWaterCannon::Update_NewInput(CVector *pCoors, CVector *pSpeed)
{
    aPoints[PointClosestToOrigin] = *pCoors;
    aSpeed[PointClosestToOrigin] = *pSpeed;
    aPointsUsed[PointClosestToOrigin] = true;
}

void CWaterCannon::Render()
{
    Int16 i, Index, NextIndex;
    float Wider, TextCo;
    bool bOffsetCalculated = false;
    CVector Offset[3];

    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEFOGENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, NULL);

    RwRenderStateSet(rwRENDERSTATEALPHATESTFUNCTION, (void *)rwALPHATESTFUNCTIONGREATER);
    RwRenderStateSet(rwRENDERSTATEALPHATESTFUNCTIONREF, (void *)0);

    TextCo = (CGeneral::GetRandomNumber() & 255) / 256.0f;

    Index = PointClosestToOrigin % NUM_WATERCANNON_POINTS;
    NextIndex = Index - 1;
    if (NextIndex < 0)
        NextIndex += NUM_WATERCANNON_POINTS;

    bool8 bFinished = false;

    m_AEWaterCannonAudioEntity.ClearSplashInfo();

    i = 0;
    // the original's bound is an 18-character expression (the line table puts !bFinished at column 35), likely a
    // named constant minus one, shorter than ours (unconfirmed)
    while (i < NUM_WATERCANNON_POINTS - 1 && !bFinished)
    {
        if (aPointsUsed[Index] && aPointsUsed[NextIndex])
        {
            CVector Diff = aPoints[NextIndex] - aPoints[Index];
            if (Diff.MagnitudeSqr() < 25.0f)
            {
                if (!bOffsetCalculated)
                {
                    float Length;

                    Diff = aPoints[NextIndex] - aPoints[Index];
                    Offset[0] = CrossProduct(Diff, TheCamera.GetMatrix().GetForward());
                    Length = Offset[0].Magnitude();
                    Offset[0] *= 0.05f / Length;

                    Offset[1].x = CGeneral::GetRandomNumberInRange(0.0f, 1.0f);
                    Offset[1].y = CGeneral::GetRandomNumberInRange(0.0f, 1.0f);
                    Offset[1].z = CGeneral::GetRandomNumberInRange(0.0f, 1.0f);
                    Offset[1].Normalise();
                    Offset[1] *= 0.05f;

                    Offset[2].x = CGeneral::GetRandomNumberInRange(0.0f, 1.0f);
                    Offset[2].y = CGeneral::GetRandomNumberInRange(0.0f, 1.0f);
                    Offset[2].z = CGeneral::GetRandomNumberInRange(0.0f, 1.0f);
                    Offset[2].Normalise();
                    Offset[2] *= 0.05f;
                }

                Wider = i * i / 32.0f + 3.0f;

                int32 alpha = 64.0f - i / 32.0f * 64.0f;

                for (int32 vtx = 0; vtx < 12; vtx++)
                {
                    RwIm3DVertexSetRGBA(&WaterCannonVertices[vtx], 200, 200, 255, alpha);
                }

                for (int32 offId = 0; offId < 3; offId++)
                {
                    RwIm3DVertexSetPos(&WaterCannonVertices[offId * 4 + 0], aPoints[Index].x - Wider * Offset[offId].x,
                                       aPoints[Index].y - Wider * Offset[offId].y,
                                       aPoints[Index].z - Wider * Offset[offId].z);
                    RwIm3DVertexSetPos(&WaterCannonVertices[offId * 4 + 1], aPoints[Index].x + Wider * Offset[offId].x,
                                       aPoints[Index].y + Wider * Offset[offId].y,
                                       aPoints[Index].z + Wider * Offset[offId].z);
                    RwIm3DVertexSetPos(
                        &WaterCannonVertices[offId * 4 + 2], aPoints[NextIndex].x - Wider * Offset[offId].x,
                        aPoints[NextIndex].y - Wider * Offset[offId].y, aPoints[NextIndex].z - Wider * Offset[offId].z);
                    RwIm3DVertexSetPos(
                        &WaterCannonVertices[offId * 4 + 3], aPoints[NextIndex].x + Wider * Offset[offId].x,
                        aPoints[NextIndex].y + Wider * Offset[offId].y, aPoints[NextIndex].z + Wider * Offset[offId].z);
                }

                CColPoint testColPoint;
                CEntity *testEntity;
                if (CWorld::ProcessLineOfSight(aPoints[NextIndex], aPoints[Index], testColPoint, testEntity, true, true,
                                               false, false, false, false, false, false))
                {
                    FxPrtMult_c fxMults(1.0f, 1.0f, 1.0f, 0.15f, 0.75f, 1.0f, 0.2f);

                    CVector vel = testColPoint.GetNormal() * 3.0f;
                    vel.x *= CGeneral::GetRandomNumberInRange(0.2f, 1.8f);
                    vel.y *= CGeneral::GetRandomNumberInRange(0.2f, 1.8f);
                    vel.z *= CGeneral::GetRandomNumberInRange(0.2f, 1.8f);

                    CVector vel2 = vel * 0.6f;

                    for (int32 k = 0; k < 2; k++)
                    {
                        float timeSince = CTimer::GetTimeElapsedInMilliseconds();
                        g_fx.m_fxSysWaterSplash->AddParticle(&testColPoint.GetPosition(), &vel, k / timeSince, &fxMults,
                                                             -1.0f, 1.2f, 0.6f, false);
                        g_fx.m_fxSysSmoke2->AddParticle(&testColPoint.GetPosition(), &vel2, k / timeSince, &fxMults,
                                                        -1.0f, 1.2f, 0.6f, false);
                    }

                    m_AEWaterCannonAudioEntity.SetSplashInfo(testColPoint.GetPosition(), vel.Magnitude());

                    bFinished = true;
                }

                if (RwIm3DTransform(WaterCannonVertices, 12, NULL, rwIM3D_VERTEXRGBA))
                {
                    RwIm3DRenderIndexedPrimitive(rwPRIMTYPETRILIST, WaterCannonIndexList, 18);
                    RwIm3DEnd();
                }

                bOffsetCalculated = true;
            }
        }

        i++;

        Index = NextIndex;
        NextIndex = Index - 1;
        if (NextIndex < 0)
            NextIndex += NUM_WATERCANNON_POINTS;
    }

    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEFOGENABLE, (void *)FALSE);
}

// the original's names (its DWARF's file-scope tweak floats)
static TweakFloat WATER_CANNON_SPEED_FRACTION = 0.1f;
static TweakFloat WATER_CANNON_PUSH_FRACTION = 0.1f;

void CWaterCannon::PushPeds()
{
    Int32 i, Point;
    float MinX, MaxX, MinY, MaxY, MinZ, MaxZ;
    float DistSqr;

    MinX = MinY = MinZ = 10000.0f;
    MaxX = MaxY = MaxZ = -10000.0f;

    for (i = 0; i < NUM_WATERCANNON_POINTS; i++)
    {
        if (aPointsUsed[i])
        {
            MinX = MIN(MinX, aPoints[i].x);
            MaxX = MAX(MaxX, aPoints[i].x);
            MinY = MIN(MinY, aPoints[i].y);
            MaxY = MAX(MaxY, aPoints[i].y);
            MinZ = MIN(MinZ, aPoints[i].z);
            MaxZ = MAX(MaxZ, aPoints[i].z);
        }
    }

    CPedPool &PedPool = CPools::GetPedPool();
    CPed *pPed;

    i = PedPool.GetSize();
    while (i--)
    {
        pPed = PedPool.GetSlot(i);
        if (pPed && pPed->GetUsesCollision())
        {
            if (pPed->GetPosition().x > MinX && pPed->GetPosition().x < MaxX && pPed->GetPosition().y > MinY &&
                pPed->GetPosition().y < MaxY && pPed->GetPosition().z > MinZ && pPed->GetPosition().z < MaxZ)
            {
                for (Point = 0; Point < NUM_WATERCANNON_POINTS; Point++)
                {
                    if (aPointsUsed[Point])
                    {
                        DistSqr =
                            (aPoints[Point].x - pPed->GetPosition().x) * (aPoints[Point].x - pPed->GetPosition().x) +
                            (aPoints[Point].y - pPed->GetPosition().y) * (aPoints[Point].y - pPed->GetPosition().y) +
                            (aPoints[Point].z - pPed->GetPosition().z) * (aPoints[Point].z - pPed->GetPosition().z);

                        if (DistSqr < 5.0f)
                        {
                            const CVector &vWaterSpeed = aSpeed[Point];
                            const CVector &vWaterPos = aPoints[Point];
                            CEventHitByWaterCannon event(vWaterPos, vWaterSpeed);
                            pPed->GetPedIntelligence()->AddEvent(event, false);

                            pPed->SetIsStanding(false);
                            pPed->SetWasStanding(false);

                            pPed->ApplyMoveForce(CVector(0.0f, 0.0f, CTimer::GetTimeStep()));

                            float fPush = (vWaterSpeed.x * WATER_CANNON_SPEED_FRACTION - pPed->m_vecMoveSpeed.x) *
                                          WATER_CANNON_PUSH_FRACTION;
                            if (vWaterSpeed.x * fPush > 0.0f)
                                pPed->m_vecMoveSpeed.x += fPush;

                            fPush = (vWaterSpeed.y * WATER_CANNON_SPEED_FRACTION - pPed->m_vecMoveSpeed.y) *
                                    WATER_CANNON_PUSH_FRACTION;
                            if (vWaterSpeed.y * fPush > 0.0f)
                                pPed->m_vecMoveSpeed.y += fPush;

                            RwV3d pos = pPed->GetPosition();
                            RwV3d vel1 = 0.3f * pPed->m_vecMoveSpeed;
                            RwV3d vel2 = CVector(0.0f, 0.0f, 0.5f) + -0.3f * pPed->m_vecMoveSpeed;

                            FxPrtMult_c fxMults(1.0f, 1.0f, 1.0f, 0.6f, 0.75f, 0.0f, 0.2f);

                            g_fx.m_fxSysSmoke2->AddParticle(&pos, &vel1, 0.0f, &fxMults, -1.0f, 1.2f, 0.6f, false);
                            g_fx.m_fxSysSmoke2->AddParticle(&pos, &vel2, 0.0f, &fxMults, -1.0f, 1.2f, 0.6f, false);

                            Point = NUM_WATERCANNON_POINTS;  // pushed once: stop
                        }
                    }
                }
            }
        }
    }
}

void CWaterCannons::Init()
{
    for (Int16 i = 0; i < NUM_WATERCANNONS; i++)
    {
        aCannons[i].Init();
    }
}

void CWaterCannons::UpdateOne(UInt32 ID, CVector *pCoors, CVector *pSpeed)
{
    Int16 i = 0;

    while (i < NUM_WATERCANNONS && aCannons[i].ID != ID)
        i++;

    if (i < NUM_WATERCANNONS)
    {
        aCannons[i].Update_NewInput(pCoors, pSpeed);
        return;
    }

    i = 0;
    while (i < NUM_WATERCANNONS && aCannons[i].ID != 0)
        i++;

    if (i < NUM_WATERCANNONS)
    {
        aCannons[i].Init();
        aCannons[i].ID = ID;
        aCannons[i].Update_NewInput(pCoors, pSpeed);
    }
}

void CWaterCannons::Update()
{
    Int16 i;

    for (i = 0; i < NUM_WATERCANNONS; i++)
    {
        aCannons[i].m_AEWaterCannonAudioEntity.Service();

        if (aCannons[i].ID)
        {
            aCannons[i].Update_OncePerFrame(i);
        }
    }
}

void CWaterCannons::Render()
{
    Int16 i;

    for (i = 0; i < NUM_WATERCANNONS; i++)
    {
        if (aCannons[i].ID)
        {
            aCannons[i].Render();
        }
    }
}

// the original's names (its DWARF's file-scope tweak floats)
static TweakFloat PLAYER_FIRETRUCK_ELEVATION_MAX = DEGTORAD(20.0f);
static TweakFloat PLAYER_FIRETRUCK_ELEVATION_MIN = DEGTORAD(-20.0f);
static TweakFloat PLAYER_FIRETRUCK_GUN_ELEVATION = DEGTORAD(15.0f);
static TweakFloat PLAYER_SWATVAN_ELEVATION_MAX = DEGTORAD(35.0f);
static TweakFloat PLAYER_SWATVAN_ELEVATION_MIN = DEGTORAD(-10.0f);
static TweakFloat PLAYER_SWATVAN_GUN_ELEVATION = DEGTORAD(22.0f);
static TweakFloat PLAYER_FIRETRUCK_ROTATE_RATE = 0.05f;
static TweakFloat PLAYER_FIRETRUCK_ELEVATE_RATE = 0.02f;
static TweakFloat FIRETRUCK_NOZZLE_LENGTH = 1.2f;
static TweakFloat SWATVAN_NOZZLE_LENGTH = 2.0f;
static TweakFloat FIRETRUCK_JET_SPEED = 0.5f;
static TweakFloat SWATVAN_JET_SPEED = 0.4f;

void CAutomobile::FireTruckControl(CFire *pFire)
{
    bool bFireWaterCannon = false;
    // unused (no location in the DWARF), but its GetPosition left this + 4 at the entry, shared with the later ones
    CVector vecOffset = GetPosition();

    if (this == FindPlayerVehicle(-1, false))
    {
        if (TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_CAM_ON_A_STRING)
        {
            CVector vecForward = TheCamera.Cams[TheCamera.ActiveCam].Front;
            vecForward = Multiply3x3(vecForward, GetMatrix());

            float fDesGunOrientation = CMaths::ATan2(-vecForward.x, vecForward.y);
            float fDesGunElevation = CMaths::ATan2(vecForward.z, vecForward.Magnitude2D());

            fDesGunElevation +=
                (GetModelIndex() == MODEL_SWATVAN) ? PLAYER_SWATVAN_GUN_ELEVATION : PLAYER_FIRETRUCK_GUN_ELEVATION;

            if (fDesGunOrientation > GunOrientation + PI)
                fDesGunOrientation -= TWOPI;
            else if (fDesGunOrientation < GunOrientation - PI)
                fDesGunOrientation += TWOPI;

            float fMove = fDesGunOrientation - GunOrientation;
            if (fMove > CTimer::GetTimeStep() * PLAYER_FIRETRUCK_ROTATE_RATE)
                GunOrientation += CTimer::GetTimeStep() * PLAYER_FIRETRUCK_ROTATE_RATE;
            else if (fMove < CTimer::GetTimeStep() * -PLAYER_FIRETRUCK_ROTATE_RATE)
                GunOrientation -= CTimer::GetTimeStep() * PLAYER_FIRETRUCK_ROTATE_RATE;
            else
                GunOrientation = fDesGunOrientation;

            fMove = fDesGunElevation - GunElevation;
            if (fMove > CTimer::GetTimeStep() * PLAYER_FIRETRUCK_ELEVATE_RATE)
                GunElevation += CTimer::GetTimeStep() * PLAYER_FIRETRUCK_ELEVATE_RATE;
            else if (fMove < CTimer::GetTimeStep() * -PLAYER_FIRETRUCK_ELEVATE_RATE)
                GunElevation -= CTimer::GetTimeStep() * PLAYER_FIRETRUCK_ELEVATE_RATE;
            else
                GunElevation = fDesGunElevation;
        }

        if (GunOrientation < -PI)
            GunOrientation += TWOPI;
        else if (GunOrientation > PI)
            GunOrientation -= TWOPI;

        float fMin = PLAYER_FIRETRUCK_ELEVATION_MIN;
        float fMax = PLAYER_FIRETRUCK_ELEVATION_MAX;
        if (GetModelIndex() == MODEL_SWATVAN)
        {
            fMin = PLAYER_SWATVAN_ELEVATION_MIN;
            fMax = PLAYER_SWATVAN_ELEVATION_MAX;
        }

        if (GunElevation < fMin)
            GunElevation = fMin;
        else if (GunElevation > fMax)
            GunElevation = fMax;

        if (CPad::GetPad(0)->GetCarGunFired(true, false))
            bFireWaterCannon = true;
    }
    else
    {
        // a nested if, not an else-if: the line table's columns put it a level deeper (as its body), and the status
        // test comes first (pFire's test at the condition's start, GetStatus()'s == at column 19)
        if (GetStatus() == STATUS_PHYSICS && pFire)
        {
            float fHeadingToFire =
                CMaths::ATan2(-(pFire->m_vLocation.x - GetPosition().x), pFire->m_vLocation.y - GetPosition().y);
            float fHeadingOfTruck = GetHeading();

            if (fHeadingToFire > fHeadingOfTruck + PI)
                fHeadingToFire -= TWOPI;
            else if (fHeadingToFire < fHeadingOfTruck - PI)
                fHeadingToFire += TWOPI;

            float fDesiredOrientation = fHeadingToFire - fHeadingOfTruck;

            if (fDesiredOrientation > GunOrientation + PI)
                fDesiredOrientation -= TWOPI;
            else if (fDesiredOrientation < GunOrientation - PI)
                fDesiredOrientation += TWOPI;

            float fDiff = fDesiredOrientation - GunOrientation;
            float fMaxChange = CTimer::GetTimeStep() * 0.01f;

            if (CMaths::Abs(fDiff) < fMaxChange)
                GunOrientation = fDesiredOrientation;
            else
                GunOrientation += (fDiff > 0.0f) ? fMaxChange : -fMaxChange;

            GunElevation = CMaths::Sin((CTimer::GetTimeInMilliseconds() & 4095) * 6.28f / 4096.0f) * 0.15f + 0.0f;

            bFireWaterCannon = true;
        }
    }

    if (bFireWaterCannon)
    {
        CVector Offset, XFormed, Speed;

        if (m_aCarNodes[CAR_MISC_A])
        {
            XFormed = *RwMatrixGetPos(RwFrameGetLTM(m_aCarNodes[CAR_MISC_A]));
        }
        else
        {
            Offset = CVector(0.0f, 1.5f, 1.8f);
            XFormed = GetMatrix() * Offset;
        }

        Offset = CVector(-CMaths::Sin(GunOrientation) * CMaths::Cos(GunElevation),
                         CMaths::Cos(GunOrientation) * CMaths::Cos(GunElevation), CMaths::Sin(GunElevation));
        Speed = Multiply3x3(GetMatrix(), Offset);

        if (m_aCarNodes[CAR_MISC_A])
        {
            if (GetModelIndex() == MODEL_SWATVAN)
                XFormed += SWATVAN_NOZZLE_LENGTH * Speed;
            else
                XFormed += FIRETRUCK_NOZZLE_LENGTH * Speed;

            Offset = XFormed - GetPosition();
            Offset = GetSpeed(Offset);
            XFormed += Offset * CTimer::GetTimeStep();
        }

        Speed.z += (CGeneral::GetRandomNumber() & 15) * 0.001f;
        Speed *= (GetModelIndex() == MODEL_SWATVAN) ? SWATVAN_JET_SPEED : FIRETRUCK_JET_SPEED;

        CVector vehSpeed = m_vecMoveSpeed;
        vehSpeed.z *= 0.3f;
        Speed += vehSpeed;

        CWaterCannons::UpdateOne((UInt32)(u_native)this, &XFormed, &Speed);
    }
}
