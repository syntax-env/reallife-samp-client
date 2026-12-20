#include "skidmarks.h"
#include "color.h"
#include "Sprite.h"
#include "../Core/Camera.h"
#include "../Core/Timer.h"
#include "../Pipes/CustomBuildingRenderer.h"
#include "../RwStuff/TxdStore.h"
#include "../../RWMBR/SDK/src/batextur.h"
#include "../../RWMBR/SDK/src/plcore/baimmedi.h"
#include "../../RWMBR/SDK/src/pipe/p2/baim3d.h"

// defined in Pad.cpp; where the original declared it is unknown
void LittleTest();

// how long a skidmark waits before it stores its next point
// name ours, not the original's (unconfirmed)
#define SKIDMARK_POINT_INTERVAL_MS 100

CActiveSkidmark CSkidmarks::aSkidmarks[MAX_NUM_SKIDMARKS];

CRGBA SKID_COLOR_DEFAULT(0, 0, 0, 255);
CRGBA SKID_COLOR_SAND(69, 69, 61, 255);
CRGBA SKID_COLOR_MUD(45, 31, 4, 255);
CRGBA SKID_COLOR_BLOOD(32, 0, 0, 255);

static RwTexture *gpSkidTex;
static RwImVertexIndex SkidmarkIndexList[MAX_SKIDMARK_POINTS * 6];

void CSkidmarks::Init()
{
    CTxdStore::PushCurrentTxd();
    CTxdStore::SetCurrentTxd(CTxdStore::FindTxdSlot("particle"), NULL);

    gpSkidTex = RwTextureRead("particleskid", NULL);

    CTxdStore::PopCurrentTxd();

    for (int32 C = 0; C < MAX_NUM_SKIDMARKS; C++)
    {
        aSkidmarks[C].Status = CActiveSkidmark::EMPTY;
        aSkidmarks[C].bUpdatedThisFrame = false;
    }

    for (int32 C = 0; C < MAX_SKIDMARK_POINTS; C++)
    {
        SkidmarkIndexList[C * 6 + 0] = C * 2;
        SkidmarkIndexList[C * 6 + 1] = C * 2 + 2;
        SkidmarkIndexList[C * 6 + 2] = C * 2 + 1;

        SkidmarkIndexList[C * 6 + 3] = C * 2 + 1;
        SkidmarkIndexList[C * 6 + 4] = C * 2 + 2;
        SkidmarkIndexList[C * 6 + 5] = C * 2 + 3;
    }
}

void CSkidmarks::Shutdown()
{
    RwTextureDestroy(gpSkidTex);
    gpSkidTex = NULL;
}

void CSkidmarks::Clear()
{
    for (int32 C = 0; C < MAX_NUM_SKIDMARKS; C++)
    {
        aSkidmarks[C].Status = CActiveSkidmark::EMPTY;
        aSkidmarks[C].bUpdatedThisFrame = false;
    }
}

void CSkidmarks::Update()
{
    for (int32 C = 0; C < MAX_NUM_SKIDMARKS; C++)
    {
        CActiveSkidmark *pSkidmark = &aSkidmarks[C];

        if (aSkidmarks[C].Status == CActiveSkidmark::ACTIVE)
        {
            if (!aSkidmarks[C].bUpdatedThisFrame)
            {
                aSkidmarks[C].Status = CActiveSkidmark::INACTIVE;

                if (aSkidmarks[C].NumPoints < 4)
                {
                    aSkidmarks[C].FadeOutTime = CTimer::GetTimeInMilliseconds() + 2500;
                    aSkidmarks[C].RemoveTime = CTimer::GetTimeInMilliseconds() + 5000;
                }
                else if (pSkidmark->NumPoints < 9)
                {
                    aSkidmarks[C].FadeOutTime = CTimer::GetTimeInMilliseconds() + 5000;
                    aSkidmarks[C].RemoveTime = CTimer::GetTimeInMilliseconds() + 10000;
                }
                else
                {
                    aSkidmarks[C].FadeOutTime = CTimer::GetTimeInMilliseconds() + 10000;
                    aSkidmarks[C].RemoveTime = CTimer::GetTimeInMilliseconds() + 20000;
                }
            }
        }
        else if (aSkidmarks[C].Status == CActiveSkidmark::INACTIVE)
        {
            if (CTimer::GetTimeInMilliseconds() > aSkidmarks[C].RemoveTime)
            {
                aSkidmarks[C].Status = CActiveSkidmark::EMPTY;
            }
        }

        aSkidmarks[C].bUpdatedThisFrame = false;
    }
}

void CSkidmarks::Render()
{
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEFOGENABLE, (void *)TRUE);

    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, (void *)RwTextureGetRaster(gpSkidTex));

    for (int32 C = 0; C < MAX_NUM_SKIDMARKS; C++)
    {
        CActiveSkidmark *pSkidmark = &aSkidmarks[C];

        if (aSkidmarks[C].Status != CActiveSkidmark::EMPTY && aSkidmarks[C].NumPoints > 0)
        {
            CRGBA skidColor(0, 0, 0, 255);

            switch (aSkidmarks[C].Type)
            {
            case SKIDMARKTYPE_DEFAULT:
                skidColor = SKID_COLOR_DEFAULT;
                break;
            case SKIDMARKTYPE_MUDDY:
                skidColor = SKID_COLOR_MUD;
                break;
            case SKIDMARKTYPE_SANDY:
                skidColor = SKID_COLOR_SAND;
                break;
            case SKIDMARKTYPE_BLOODY:
                skidColor = SKID_COLOR_BLOOD;
                break;
            }

            float dayNightLightingMult = 1.0f - cbrGetDayNightBalanceParam();
            dayNightLightingMult = dayNightLightingMult * 0.6f + 0.4f;

            float colMult = dayNightLightingMult;

            skidColor.red = skidColor.red * colMult;
            skidColor.green = skidColor.green * colMult;
            skidColor.blue = skidColor.blue * colMult;

            int16 OverAllI;

            if (aSkidmarks[C].Status == CActiveSkidmark::ACTIVE ||
                CTimer::GetTimeInMilliseconds() < aSkidmarks[C].FadeOutTime)
            {
                OverAllI = 255;
            }
            else
            {
                OverAllI = 255 * (aSkidmarks[C].RemoveTime - CTimer::GetTimeInMilliseconds()) /
                           (aSkidmarks[C].RemoveTime - aSkidmarks[C].FadeOutTime);
            }

            const int32 numPoints = aSkidmarks[C].NumPoints;

            for (int32 Point = 0; Point <= numPoints; Point++)
            {
                int16 Brightness = 128;

                if (Point == 0 || (Point == numPoints && aSkidmarks[C].Status == CActiveSkidmark::INACTIVE))
                    Brightness = 0;

                RwIm3DVertex *vert = &TempVertexBuffer.m_3d[Point * 2];

                RwIm3DVertexSetRGBA(vert, skidColor.red, skidColor.green, skidColor.blue, (Brightness * OverAllI) >> 8);
                RwIm3DVertexSetPos(vert, aSkidmarks[C].aPoints[Point].x + aSkidmarks[C].SidesX[Point],
                                   aSkidmarks[C].aPoints[Point].y + aSkidmarks[C].SidesY[Point],
                                   aSkidmarks[C].aPoints[Point].z + 0.1f);
                RwIm3DVertexSetU(vert, 0.0f);
                RwIm3DVertexSetV(vert, Point * 5.01f);

                RwIm3DVertexSetRGBA(&TempVertexBuffer.m_3d[Point * 2 + 1], skidColor.red, skidColor.green,
                                    skidColor.blue, (Brightness * OverAllI) >> 8);
                RwIm3DVertexSetPos(&TempVertexBuffer.m_3d[Point * 2 + 1],
                                   aSkidmarks[C].aPoints[Point].x - aSkidmarks[C].SidesX[Point],
                                   aSkidmarks[C].aPoints[Point].y - aSkidmarks[C].SidesY[Point],
                                   aSkidmarks[C].aPoints[Point].z + 0.1f);
                RwIm3DVertexSetU(&TempVertexBuffer.m_3d[Point * 2 + 1], 1.0f);
                RwIm3DVertexSetV(&TempVertexBuffer.m_3d[Point * 2 + 1], Point * 5.01f);
            }

            LittleTest();

            if (RwIm3DTransform(TempVertexBuffer.m_3d, aSkidmarks[C].NumPoints * 2 + 2, NULL, rwIM3D_VERTEXUV))
            {
                RwIm3DRenderIndexedPrimitive(rwPRIMTYPETRILIST, SkidmarkIndexList, aSkidmarks[C].NumPoints * 6);
                RwIm3DEnd();
            }
        }
    }

    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
}

void CSkidmarks::RegisterOne(UInt32 ID, const CVector &Coors, float CarFrontX, float CarFrontY, bool *pMuddy,
                             bool *pBloody, float Width)
{
    eSkidmarkType type;

    if (*pBloody)
        type = SKIDMARKTYPE_BLOODY;
    else if (*pMuddy)
        type = SKIDMARKTYPE_MUDDY;
    else
        type = SKIDMARKTYPE_DEFAULT;

    RegisterOne(ID, Coors, CarFrontX, CarFrontY, type, pBloody, Width);
}

void CSkidmarks::RegisterOne(UInt32 ID, const CVector &Coors, float CarFrontX, float CarFrontY, eSkidmarkType Type,
                             bool *pBloody, float Width)
{
    int32 C;

    // both searches are whiles with the test in their condition (each loop's exit branch is at its keyword's column,
    // 598:2 and 704:3, and the second's C++ is on a line of its own, 706:5), as in the PC 1.0 build (#2551)
    C = 0;
    while (C < MAX_NUM_SKIDMARKS && !(aSkidmarks[C].Status == CActiveSkidmark::ACTIVE && aSkidmarks[C].ID == ID))
        C++;

    if (C < MAX_NUM_SKIDMARKS)
    {
        CActiveSkidmark *pSkidmark = &aSkidmarks[C];

        if ((pSkidmark->Type == SKIDMARKTYPE_BLOODY) != *pBloody)
        {
            pSkidmark->Status = CActiveSkidmark::INACTIVE;
            pSkidmark->FadeOutTime = CTimer::GetTimeInMilliseconds() + 10000;
            pSkidmark->RemoveTime = CTimer::GetTimeInMilliseconds() + 20000;
        }
        else
        {
            pSkidmark->bUpdatedThisFrame = true;

            if (CTimer::GetTimeInMilliseconds() - pSkidmark->LastPointStoredTime > SKIDMARK_POINT_INTERVAL_MS)
            {
                pSkidmark->LastPointStoredTime = CTimer::GetTimeInMilliseconds();

                if (pSkidmark->NumPoints < MAX_SKIDMARK_POINTS - 1)
                {
                    pSkidmark->NumPoints++;
                    pSkidmark->aPoints[pSkidmark->NumPoints] = Coors;

                    float SideX =
                        pSkidmark->aPoints[pSkidmark->NumPoints].y - pSkidmark->aPoints[pSkidmark->NumPoints - 1].y;
                    float SideY =
                        -pSkidmark->aPoints[pSkidmark->NumPoints].x + pSkidmark->aPoints[pSkidmark->NumPoints - 1].x;

                    float Length = CMaths::Sqrt(SideX * SideX + SideY * SideY);

                    // the 1.0f arm first: the original's divides are six lines below each if (636, 642)
                    if (Length <= 0.0f)
                    {
                        SideX = 1.0f;
                    }
                    else
                    {
                        SideX /= Length;
                        SideY /= Length;
                    }

                    Length = CMaths::Sqrt(CarFrontX * CarFrontX + CarFrontY * CarFrontY);

                    if (Length <= 0.0f)
                    {
                        CarFrontX = 1.0f;
                    }
                    else
                    {
                        CarFrontX /= Length;
                        CarFrontY /= Length;
                    }

                    float Dot = CMaths::Abs(SideX * CarFrontX + SideY * CarFrontY);
                    SideX *= (1.0f + Dot);
                    SideY *= (1.0f + Dot);

                    SideX *= Width;
                    SideY *= Width;

                    pSkidmark->SidesX[pSkidmark->NumPoints] = 0.5f * SideX;
                    pSkidmark->SidesY[pSkidmark->NumPoints] = 0.5f * SideY;

                    if (pSkidmark->NumPoints == 1)
                    {
                        pSkidmark->SidesX[0] = pSkidmark->SidesX[1];
                        pSkidmark->SidesY[0] = pSkidmark->SidesY[1];
                    }

                    if (pSkidmark->NumPoints > 8)
                        *pBloody = false;
                }
                else
                {
                    pSkidmark->Status = CActiveSkidmark::INACTIVE;
                    pSkidmark->LastPointStoredTime = CTimer::GetTimeInMilliseconds();
                    pSkidmark->FadeOutTime = CTimer::GetTimeInMilliseconds() + 10000;
                    pSkidmark->RemoveTime = CTimer::GetTimeInMilliseconds() + 20000;
                    *pBloody = false;
                }
            }
            else
            {
                pSkidmark->aPoints[pSkidmark->NumPoints] = Coors;
            }
        }
    }
    else
    {
        int32 C = 0;

        while (C < MAX_NUM_SKIDMARKS && aSkidmarks[C].Status != CActiveSkidmark::EMPTY)
        {
            C++;
        }

        if (C >= MAX_NUM_SKIDMARKS)
        {
            Int32 Test, BestTest = -1;
            UInt32 BestTime = 0xFFFFFFFF;

            for (Test = 0; Test < MAX_NUM_SKIDMARKS; Test++)
            {
                if (!aSkidmarks[Test].bUpdatedThisFrame)
                {
                    if (aSkidmarks[Test].LastPointStoredTime < BestTime)
                    {
                        CVector Center =
                            (aSkidmarks[Test].aPoints[0] + aSkidmarks[Test].aPoints[aSkidmarks[Test].NumPoints]) * 0.5f;
                        float Radius = (aSkidmarks[Test].aPoints[0] - Center).Magnitude();

                        if (!TheCamera.IsSphereVisible(Center, Radius))
                        {
                            BestTime = aSkidmarks[Test].LastPointStoredTime;
                            BestTest = Test;
                        }
                    }
                }
            }

            if (BestTest >= 0)
                C = BestTest;
        }

        if (C < MAX_NUM_SKIDMARKS)
        {
            CActiveSkidmark *pSkidmark = &aSkidmarks[C];

            pSkidmark->Status = CActiveSkidmark::ACTIVE;
            pSkidmark->ID = ID;
            pSkidmark->aPoints[0] = Coors;
            pSkidmark->SidesX[0] = 0.0f;
            pSkidmark->SidesY[0] = 0.0f;
            pSkidmark->bUpdatedThisFrame = true;
            pSkidmark->NumPoints = 0;
            pSkidmark->LastPointStoredTime = CTimer::GetTimeInMilliseconds() - 1000;

            if (*pBloody)
                pSkidmark->Type = SKIDMARKTYPE_BLOODY;
            else
                pSkidmark->Type = Type;
        }
        else
        {
            *pBloody = false;
        }
    }
}
