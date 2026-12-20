#include "glass.h"
#include "Sprite.h"
#include "Shadows.h"
#include "../Audio/AudioEngine.h"
#include "../Audio/PC/GameAudioEvents.h"
#include "../Collision/ColModel.h"
#include "../Collision/ColSphere.h"
#include "../Collision/ColTriangle.h"
#include "../Collision/Collision.h"
#include "../Collision/CompressedFloat.h"
#include "../Core/Camera.h"
#include "../Core/General.h"
#include "../Core/Pools.h"
#include "../Core/Sector.h"
#include "../Core/SurfaceTable.h"
#include "../Core/TimeCycle.h"
#include "../Core/Timer.h"
#include "../Core/World.h"
#include "../Effects/fx.h"
#include "../Maths/Maths.h"
#include "../Objects/Object.h"
#include "../Objects/CutsceneObject.h"
#include "../Vehicles/Vehicle.h"
#include "color.h"
#include "../../RWMBR/SDK/src/pipe/p2/baim3d.h"
#include "../../RWMBR/SDK/src/plcore/baimmedi.h"

// defined in Shadows.cpp
extern RwTexture *gpShadowHeadLightsTex;
extern RwTexture *gpCrackedGlassTex;

UInt32 CGlass::NumGlassEntities;
CEntity *CGlass::apEntitiesToBeRendered[MAX_GLASS_ENTITIES];
CFallingGlassPane CGlass::aGlassPanes[MAX_FALLING_GLASS_PANES];

static float CoorsWithTriangle[30] = {
    0.0f, 0.0f, 0.0f, 1.0f, 0.4f, 0.5f, 0.0f, 1.0f, 1.0f, 1.0f, 0.4f, 0.5f, 0.0f, 0.0f, 0.4f,
    0.5f, 0.7f, 0.0f, 0.7f, 0.0f, 0.4f, 0.5f, 1.0f, 1.0f, 0.7f, 0.0f, 1.0f, 1.0f, 1.0f, 0.0f,
};

float CentersWithTriangle[10];

Int32 TempBufferIndicesStoredHiLight;
Int32 TempBufferVerticesStoredHiLight;
Int32 TempBufferIndicesStoredShattered;
Int32 TempBufferVerticesStoredShattered;
Int32 TempBufferIndicesStoredReflection;
Int32 TempBufferVerticesStoredReflection;

void CGlass::Init()
{
    Int32 C;
    UInt32 Segment;
    float CenterX, CenterY;

    for (C = 0; C < MAX_FALLING_GLASS_PANES; C++)
    {
        aGlassPanes[C].Active = false;
    }

    for (Segment = 0; Segment < 5; Segment++)
    {
        CenterX =
            (CoorsWithTriangle[Segment * 6] + CoorsWithTriangle[Segment * 6 + 2] + CoorsWithTriangle[Segment * 6 + 4]) /
            3.0f;
        CenterY = (CoorsWithTriangle[Segment * 6 + 1] + CoorsWithTriangle[Segment * 6 + 3] +
                   CoorsWithTriangle[Segment * 6 + 5]) /
                  3.0f;

        CentersWithTriangle[Segment * 2] = CenterX;
        CentersWithTriangle[Segment * 2 + 1] = CenterY;
    }
}

void CGlass::Update()
{
    Int32 C;

    for (C = 0; C < MAX_FALLING_GLASS_PANES; C++)
    {
        if (aGlassPanes[C].Active)
        {
            aGlassPanes[C].Update();
        }
    }
}

void CFallingGlassPane::Update()
{
    const float SLOMO = 1.0f;
    const float WINDSCREENSLOMO = 0.35f;

    if (CTimer::GetTimeInMilliseconds() >= TimeOfActivation)
    {
        // An if/else whose arms SimplifyCFG merges: the line table gives the whole block the condition's row (185:7)
        // and keeps one GetTimeStep on the line after next; a ternary per factor commutes the 0.01/0.02 multiply
        if (bWindScreen)
        {
            Matrix.GetTranslate().x += WINDSCREENSLOMO * (MoveSpeed.x * CTimer::GetTimeStep());
            Matrix.GetTranslate().y += WINDSCREENSLOMO * (MoveSpeed.y * CTimer::GetTimeStep());
            Matrix.GetTranslate().z += WINDSCREENSLOMO * (MoveSpeed.z * CTimer::GetTimeStep());
            MoveSpeed.z -= 0.01f * CTimer::GetTimeStep();
        }
        else
        {
            Matrix.GetTranslate().x += SLOMO * (MoveSpeed.x * CTimer::GetTimeStep());
            Matrix.GetTranslate().y += SLOMO * (MoveSpeed.y * CTimer::GetTimeStep());
            Matrix.GetTranslate().z += SLOMO * (MoveSpeed.z * CTimer::GetTimeStep());
            MoveSpeed.z -= 0.02f * CTimer::GetTimeStep();
        }

        CVector vec = CrossProduct(Spin, Matrix.GetRight());
        Matrix.xx += vec.x;
        Matrix.yx += vec.y;
        Matrix.zx += vec.z;
        vec = CrossProduct(Spin, Matrix.GetForward());
        Matrix.xy += vec.x;
        Matrix.yy += vec.y;
        Matrix.zy += vec.z;
        vec = CrossProduct(Spin, Matrix.GetUp());
        Matrix.xz += vec.x;
        Matrix.yz += vec.y;
        Matrix.zz += vec.z;

        if (Matrix.GetTranslate().z < GroundZ)
        {
            Active = false;

            CVector vecTemp(Matrix.GetTranslate().x, Matrix.GetTranslate().y, GroundZ);
            AudioEngine.ReportGlassCollisionEvent(AUDIO_EVENT_GLASS_HIT_GROUND, vecTemp);

            if (!bWindScreen)
            {
                CRGBA colGlass(255, 255, 255, 32);
                float size;

                size = CGeneral::GetRandomNumberInRange(0.02f, 0.06f);
                g_fx.AddGlass(vecTemp, colGlass, size, 1);
                size = CGeneral::GetRandomNumberInRange(0.02f, 0.06f);
                g_fx.AddGlass(vecTemp, colGlass, size, 1);
                size = CGeneral::GetRandomNumberInRange(0.02f, 0.06f);
                g_fx.AddGlass(vecTemp, colGlass, size, 1);
                size = CGeneral::GetRandomNumberInRange(0.02f, 0.06f);
                g_fx.AddGlass(vecTemp, colGlass, size, 1);
            }
        }
    }
}

void CGlass::Render()
{
    // the temporary buffers in three parts: the highlights from vertex 0 (index 0), the shattered panes from vertex
    // 1024 (index 2048) and the reflections from vertex 1536 (index 3072)
    TempBufferVerticesStoredHiLight = 0;
    TempBufferIndicesStoredHiLight = 0;
    TempBufferVerticesStoredShattered = 1024;
    TempBufferIndicesStoredShattered = 2048;
    TempBufferVerticesStoredReflection = 1536;
    TempBufferIndicesStoredReflection = 3072;

    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATETEXTUREFILTER, (void *)rwFILTERLINEAR);
    RwRenderStateSet(rwRENDERSTATEFOGENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATEFOGCOLOR,
                     (void *)RWRGBALONG(CTimeCycle::GetFogRed(), CTimeCycle::m_CurrentColours.m_nSkyBottomGreen,
                                        CTimeCycle::m_CurrentColours.m_nSkyBottomBlue, 255));
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDONE);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDONE);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);

    for (int32 C = 0; C < MAX_FALLING_GLASS_PANES; C++)
    {
        if (aGlassPanes[C].Active)
        {
            aGlassPanes[C].Render();
        }
    }

    RenderHiLightPolys();
    RenderShatteredPolys();
    RenderReflectionPolys();

    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEFOGENABLE, (void *)FALSE);
}

CFallingGlassPane *CGlass::FindFreePane()
{
    for (int32 C = 0; C < MAX_FALLING_GLASS_PANES; C++)
    {
        if (!aGlassPanes[C].Active)
        {
            return &aGlassPanes[C];
        }
    }

    return NULL;
}

void CFallingGlassPane::Render()
{
    CVector Coors1, Coors2, Coors3;
    CVector Normal;
    UInt8 Alpha;
    float AlphaMult, Dist;

    Dist = (TheCamera.GetPosition() - CVector(Matrix.tx, Matrix.ty, Matrix.tz)).Magnitude();

    Normal = Matrix.GetForward();
    Normal.Normalise();

    Alpha = CGlass::CalcAlphaWithNormal(&Normal);

    AlphaMult = MIN(500, MAX(0, (Int32)CTimer::GetTimeInMilliseconds() - (Int32)TimeOfActivation)) / 500.0f;

    Alpha = AlphaMult * Alpha;

    if (TempBufferIndicesStoredHiLight >= 2041 || TempBufferVerticesStoredHiLight >= 1020)
    {
        CGlass::RenderHiLightPolys();
    }

    if (bWindScreen)
    {
        Alpha = MAX(Alpha, 64);
    }

    RwIm3DVertexSetRGBA(&TempVertexBuffer.m_3d[TempBufferVerticesStoredHiLight], Alpha, Alpha, Alpha, Alpha);
    RwIm3DVertexSetRGBA(&TempVertexBuffer.m_3d[TempBufferVerticesStoredHiLight + 1], Alpha, Alpha, Alpha, Alpha);
    RwIm3DVertexSetRGBA(&TempVertexBuffer.m_3d[TempBufferVerticesStoredHiLight + 2], Alpha, Alpha, Alpha, Alpha);
    RwIm3DVertexSetU(&TempVertexBuffer.m_3d[TempBufferVerticesStoredHiLight], 0.5f);
    RwIm3DVertexSetV(&TempVertexBuffer.m_3d[TempBufferVerticesStoredHiLight], 0.5f);
    RwIm3DVertexSetU(&TempVertexBuffer.m_3d[TempBufferVerticesStoredHiLight + 1], 0.5f);
    RwIm3DVertexSetV(&TempVertexBuffer.m_3d[TempBufferVerticesStoredHiLight + 1], 0.6f);
    RwIm3DVertexSetU(&TempVertexBuffer.m_3d[TempBufferVerticesStoredHiLight + 2], 0.6f);
    RwIm3DVertexSetV(&TempVertexBuffer.m_3d[TempBufferVerticesStoredHiLight + 2], 0.6f);

    Coors1 = Matrix * CVector(CoorsWithTriangle[TriangleType * 6] - CentersWithTriangle[TriangleType * 2], 0.0f,
                              CoorsWithTriangle[TriangleType * 6 + 1] - CentersWithTriangle[TriangleType * 2 + 1]);
    Coors2 = Matrix * CVector(CoorsWithTriangle[TriangleType * 6 + 2] - CentersWithTriangle[TriangleType * 2], 0.0f,
                              CoorsWithTriangle[TriangleType * 6 + 3] - CentersWithTriangle[TriangleType * 2 + 1]);
    Coors3 = Matrix * CVector(CoorsWithTriangle[TriangleType * 6 + 4] - CentersWithTriangle[TriangleType * 2], 0.0f,
                              CoorsWithTriangle[TriangleType * 6 + 5] - CentersWithTriangle[TriangleType * 2 + 1]);

    RwIm3DVertexSetPos(&TempVertexBuffer.m_3d[TempBufferVerticesStoredHiLight], Coors1.x, Coors1.y, Coors1.z);
    RwIm3DVertexSetPos(&TempVertexBuffer.m_3d[TempBufferVerticesStoredHiLight + 1], Coors2.x, Coors2.y, Coors2.z);
    RwIm3DVertexSetPos(&TempVertexBuffer.m_3d[TempBufferVerticesStoredHiLight + 2], Coors3.x, Coors3.y, Coors3.z);

    TempBufferRenderIndexList[TempBufferIndicesStoredHiLight] = TempBufferVerticesStoredHiLight;
    TempBufferRenderIndexList[TempBufferIndicesStoredHiLight + 1] = TempBufferVerticesStoredHiLight + 1;
    TempBufferRenderIndexList[TempBufferIndicesStoredHiLight + 2] = TempBufferVerticesStoredHiLight + 2;
    TempBufferRenderIndexList[TempBufferIndicesStoredHiLight + 3] = TempBufferVerticesStoredHiLight;
    TempBufferRenderIndexList[TempBufferIndicesStoredHiLight + 4] = TempBufferVerticesStoredHiLight + 2;
    TempBufferRenderIndexList[TempBufferIndicesStoredHiLight + 5] = TempBufferVerticesStoredHiLight + 1;

    TempBufferIndicesStoredHiLight += 6;
    TempBufferVerticesStoredHiLight += 3;

    if (bShattered)
    {
        if (TempBufferIndicesStoredShattered >= 3065 || TempBufferVerticesStoredShattered >= 1532)
        {
            CGlass::RenderShatteredPolys();
        }

        if (Dist > 30.0f)
        {
            Alpha = ((Dist - 30.0f) * -4.0f / 40.0f + 1.0f) * 140.0f;
        }
        else
        {
            Alpha = 140;
        }

        RwIm3DVertexSetRGBA(&TempVertexBuffer.m_3d[TempBufferVerticesStoredShattered], Alpha, Alpha, Alpha, Alpha);
        RwIm3DVertexSetRGBA(&TempVertexBuffer.m_3d[TempBufferVerticesStoredShattered + 1], Alpha, Alpha, Alpha, Alpha);
        RwIm3DVertexSetRGBA(&TempVertexBuffer.m_3d[TempBufferVerticesStoredShattered + 2], Alpha, Alpha, Alpha, Alpha);
        RwIm3DVertexSetU(&TempVertexBuffer.m_3d[TempBufferVerticesStoredShattered],
                         CoorsWithTriangle[TriangleType * 6] * 4.0f * ScaleShatteredTexture);
        RwIm3DVertexSetV(&TempVertexBuffer.m_3d[TempBufferVerticesStoredShattered],
                         CoorsWithTriangle[TriangleType * 6 + 1] * 4.0f * ScaleShatteredTexture);
        RwIm3DVertexSetU(&TempVertexBuffer.m_3d[TempBufferVerticesStoredShattered + 1],
                         CoorsWithTriangle[TriangleType * 6 + 2] * 4.0f * ScaleShatteredTexture);
        RwIm3DVertexSetV(&TempVertexBuffer.m_3d[TempBufferVerticesStoredShattered + 1],
                         CoorsWithTriangle[TriangleType * 6 + 3] * 4.0f * ScaleShatteredTexture);
        RwIm3DVertexSetU(&TempVertexBuffer.m_3d[TempBufferVerticesStoredShattered + 2],
                         CoorsWithTriangle[TriangleType * 6 + 4] * 4.0f * ScaleShatteredTexture);
        RwIm3DVertexSetV(&TempVertexBuffer.m_3d[TempBufferVerticesStoredShattered + 2],
                         CoorsWithTriangle[TriangleType * 6 + 5] * 4.0f * ScaleShatteredTexture);

        RwIm3DVertexSetPos(&TempVertexBuffer.m_3d[TempBufferVerticesStoredShattered], Coors1.x, Coors1.y, Coors1.z);
        RwIm3DVertexSetPos(&TempVertexBuffer.m_3d[TempBufferVerticesStoredShattered + 1], Coors2.x, Coors2.y, Coors2.z);
        RwIm3DVertexSetPos(&TempVertexBuffer.m_3d[TempBufferVerticesStoredShattered + 2], Coors3.x, Coors3.y, Coors3.z);

        TempBufferRenderIndexList[TempBufferIndicesStoredShattered] = TempBufferVerticesStoredShattered - 1024;
        TempBufferRenderIndexList[TempBufferIndicesStoredShattered + 1] = TempBufferVerticesStoredShattered - 1024 + 1;
        TempBufferRenderIndexList[TempBufferIndicesStoredShattered + 2] = TempBufferVerticesStoredShattered - 1024 + 2;
        TempBufferRenderIndexList[TempBufferIndicesStoredShattered + 3] = TempBufferVerticesStoredShattered - 1024;
        TempBufferRenderIndexList[TempBufferIndicesStoredShattered + 4] = TempBufferVerticesStoredShattered - 1024 + 2;
        TempBufferRenderIndexList[TempBufferIndicesStoredShattered + 5] = TempBufferVerticesStoredShattered - 1024 + 1;

        TempBufferIndicesStoredShattered += 6;
        TempBufferVerticesStoredShattered += 3;
    }
}

void CGlass::GeneratePanesForWindow(UInt32 TypeOfAccident, CVector BaseCoors, CVector UpVec, CVector SideVec,
                                    CVector InitialSpeed, CVector CollisionPoint, float ExplodingForce, bool bShattered,
                                    bool bExplosion, Int32 NumberMultiplier, bool bArgWindScreen)
{
    float UpLength, SideLength, OurGroundZ;
    float SideScale, UpScale;
    float UpAlongVector, SideAlongVector;
    UInt32 UpRepetitions, SideRepetitions;
    UInt32 UpIndex, SideIndex;
    UInt32 Segment;
    CVector Temp, Temp2;
    CFallingGlassPane *pNewPane;
    bool bGround;

    UpLength = UpVec.Magnitude();
    SideLength = SideVec.Magnitude();

    UpRepetitions = MAX(1.0f, UpLength + 0.75f);
    SideRepetitions = MAX(1.0f, SideLength + 0.75f);

    UpRepetitions *= NumberMultiplier;
    SideRepetitions *= NumberMultiplier;

    UpRepetitions = MIN(UpRepetitions, 3);
    SideRepetitions = MIN(SideRepetitions, 3);

    if (bExplosion)
    {
        UpRepetitions = MIN(1, UpRepetitions);
        SideRepetitions = MIN(1, SideRepetitions);
    }

    UpScale = UpLength / UpRepetitions;
    SideScale = SideLength / SideRepetitions;

    OurGroundZ = CWorld::FindGroundZFor3DCoord(BaseCoors.x, BaseCoors.y, BaseCoors.z, &bGround, NULL);

    if (!bGround)
    {
        OurGroundZ = BaseCoors.z - 2.0f;
    }

    for (UpIndex = 0; UpIndex < UpRepetitions; UpIndex++)
    {
        for (SideIndex = 0; SideIndex < SideRepetitions; SideIndex++)
        {
            UpAlongVector = UpLength * UpIndex / UpRepetitions;
            SideAlongVector = SideLength * SideIndex / SideRepetitions;

            for (Segment = 0; Segment < 5; Segment++)
            {
                pNewPane = FindFreePane();

                if (pNewPane)
                {
                    pNewPane->TriangleType = Segment;

                    pNewPane->Matrix.xx = SideVec.x * SideScale / SideLength;
                    pNewPane->Matrix.yx = SideVec.y * SideScale / SideLength;
                    pNewPane->Matrix.zx = SideVec.z * SideScale / SideLength;

                    pNewPane->Matrix.xz = UpVec.x * UpScale / UpLength;
                    pNewPane->Matrix.yz = UpVec.y * UpScale / UpLength;
                    pNewPane->Matrix.zz = UpVec.z * UpScale / UpLength;

                    Temp = CrossProduct(pNewPane->Matrix.GetRight(), pNewPane->Matrix.GetUp());
                    Temp.Normalise();

                    pNewPane->Matrix.xy = Temp.x;
                    pNewPane->Matrix.yy = Temp.y;
                    pNewPane->Matrix.zy = Temp.z;

                    pNewPane->Matrix.tx =
                        BaseCoors.x +
                        UpVec.x / UpLength * (UpAlongVector + UpScale * CentersWithTriangle[Segment * 2 + 1]) +
                        SideVec.x / SideLength * (SideAlongVector + SideScale * CentersWithTriangle[Segment * 2]);
                    pNewPane->Matrix.ty =
                        BaseCoors.y +
                        UpVec.y / UpLength * (UpAlongVector + UpScale * CentersWithTriangle[Segment * 2 + 1]) +
                        SideVec.y / SideLength * (SideAlongVector + SideScale * CentersWithTriangle[Segment * 2]);
                    pNewPane->Matrix.tz =
                        BaseCoors.z +
                        UpVec.z / UpLength * (UpAlongVector + UpScale * CentersWithTriangle[Segment * 2 + 1]) +
                        SideVec.z / SideLength * (SideAlongVector + SideScale * CentersWithTriangle[Segment * 2]);

                    pNewPane->MoveSpeed =
                        InitialSpeed + CVector(((CGeneral::GetRandomNumber() & 127) - 64) * 0.0015f,
                                               ((CGeneral::GetRandomNumber() & 127) - 64) * 0.0015f, 0.0f);

                    if (ExplodingForce != 0.0f)
                    {
                        Temp2 = pNewPane->Matrix.GetTranslate() - CollisionPoint;
                        Temp2.Normalise();
                        pNewPane->MoveSpeed += Temp2 * ExplodingForce;
                    }

                    pNewPane->Spin = CVector(((CGeneral::GetRandomNumber() & 127) - 64) * 0.002f,
                                             ((CGeneral::GetRandomNumber() & 127) - 64) * 0.002f,
                                             ((CGeneral::GetRandomNumber() & 127) - 64) * 0.002f);

                    switch (TypeOfAccident)
                    {
                    case ALL_AT_ONCE:
                    case SMASH_CAR_WINDSCREEN:
                        pNewPane->TimeOfActivation = CTimer::GetTimeInMilliseconds();
                        break;

                    case SLOWLY_FROM_POINT:
                        pNewPane->TimeOfActivation =
                            CTimer::GetTimeInMilliseconds() +
                            (pNewPane->Matrix.GetTranslate() - CollisionPoint).Magnitude() * 100.0f;
                        break;
                    }

                    pNewPane->GroundZ = OurGroundZ;
                    pNewPane->bShattered = bShattered;
                    pNewPane->ScaleShatteredTexture = UpScale;
                    pNewPane->bWindScreen = bArgWindScreen;
                    pNewPane->Active = true;
                }
            }
        }
    }
}

void CGlass::AskForObjectToBeRenderedInGlass(CEntity *pEntity)
{
    if (NumGlassEntities < 31)
    {
        apEntitiesToBeRendered[NumGlassEntities] = pEntity;
        NumGlassEntities++;
    }
}

UInt8 CGlass::CalcAlphaWithNormal(CVector *pNormal)
{
    CVector LightDir;
    CVector CamForward;
    CVector LookDir;
    float DotProductToSun;
    float DotProductOnNormal;

    CamForward = TheCamera.m_cameraMatrix.GetForward();
    DotProductOnNormal = DotProduct(CamForward, *pNormal);
    LookDir = CamForward - *pNormal * (2.0f * DotProductOnNormal);
    LightDir = CVector(0.57f, 0.57f, -0.57f);
    DotProductToSun = DotProduct(LookDir, LightDir);

    return DotProductToSun * DotProductToSun * DotProductToSun * DotProductToSun * DotProductToSun * DotProductToSun *
               235.0f +
           20.0f;
}

void CGlass::RenderHiLightPolys()
{
    if (TempBufferVerticesStoredHiLight)
    {
        RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDONE);
        RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDONE);
        RwRenderStateSet(rwRENDERSTATETEXTURERASTER, (void *)RwTextureGetRaster(gpShadowExplosionTex));

        if (RwIm3DTransform(TempVertexBuffer.m_3d, TempBufferVerticesStoredHiLight, NULL, rwIM3D_VERTEXUV))
        {
            RwIm3DRenderIndexedPrimitive(rwPRIMTYPETRILIST, TempBufferRenderIndexList, TempBufferIndicesStoredHiLight);
            RwIm3DEnd();
        }

        TempBufferIndicesStoredHiLight = 0;
        TempBufferVerticesStoredHiLight = 0;
    }
}

void CGlass::RenderShatteredPolys()
{
    if (TempBufferVerticesStoredShattered != 1024)
    {
        RwRenderStateSet(rwRENDERSTATETEXTURERASTER, (void *)RwTextureGetRaster(gpCrackedGlassTex));
        RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
        RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);

        if (RwIm3DTransform(&TempVertexBuffer.m_3d[1024], TempBufferVerticesStoredShattered - 1024, NULL,
                            rwIM3D_VERTEXUV))
        {
            RwIm3DRenderIndexedPrimitive(rwPRIMTYPETRILIST, &TempBufferRenderIndexList[2048],
                                         TempBufferIndicesStoredShattered - 2048);
            RwIm3DEnd();
        }

        TempBufferVerticesStoredShattered = 1024;
        TempBufferIndicesStoredShattered = 2048;
    }
}

void CGlass::RenderReflectionPolys()
{
    if (TempBufferVerticesStoredReflection != 1536)
    {
        RwRenderStateSet(rwRENDERSTATETEXTURERASTER, (void *)RwTextureGetRaster(gpShadowHeadLightsTex));
        RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
        RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);

        if (RwIm3DTransform(&TempVertexBuffer.m_3d[1536], TempBufferVerticesStoredReflection - 1536, NULL,
                            rwIM3D_VERTEXUV))
        {
            RwIm3DRenderIndexedPrimitive(rwPRIMTYPETRILIST, &TempBufferRenderIndexList[3072],
                                         TempBufferIndicesStoredReflection - 3072);
            RwIm3DEnd();
        }

        TempBufferVerticesStoredReflection = 1536;
        TempBufferIndicesStoredReflection = 3072;
    }
}

void CGlass::WindowRespondsToCollision(CEntity *pEntity, float ImpulsMagnitude, CVector OtherGuysSpeed,
                                       CVector CollisionCoors, bool bExplosion)
{
    CVector aVec[4];
    CVector Coors1, Coors2, Coors3, Coors4;
    float MinZ, MaxZ;

    if (((CObject *)pEntity)->m_nObjectFlags.bGlassBrokenAltogether)
    {
        return;
    }

    ((CObject *)pEntity)->m_nObjectFlags.bGlassShattered = true;

    CColModel &colModel = CModelInfo::GetColModel(pEntity->GetModelIndex());
    CCollisionData *pColData = colModel.GetCollisionData();

    if (pColData && pColData->m_nNoOfTriangles == 2)
    {
        DecompressTranslationVector(aVec[0], pColData->m_pTriCompressedVectorArray[0]);
        DecompressTranslationVector(aVec[1], pColData->m_pTriCompressedVectorArray[1]);
        DecompressTranslationVector(aVec[2], pColData->m_pTriCompressedVectorArray[2]);
        DecompressTranslationVector(aVec[3], pColData->m_pTriCompressedVectorArray[3]);

        MinZ = CMaths::Min(CMaths::Min(aVec[0].z, aVec[1].z), CMaths::Min(aVec[2].z, aVec[3].z));
        MaxZ = CMaths::Max(CMaths::Max(aVec[0].z, aVec[1].z), CMaths::Max(aVec[2].z, aVec[3].z));

        Int32 OtherPoint = 1;
        float OtherPointDist = (aVec[1] - aVec[0]).Magnitude2D();

        for (Int32 C = 2; C < 4; C++)
        {
            float Dist = (aVec[C] - aVec[0]).Magnitude2D();

            if (Dist > OtherPointDist)
            {
                OtherPointDist = Dist;
                OtherPoint = C;
            }
        }

        CVector Base = pEntity->GetMatrix() * CVector(aVec[0].x, aVec[0].y, MinZ);
        CVector Point1 = pEntity->GetMatrix() * CVector(aVec[OtherPoint].x, aVec[OtherPoint].y, MinZ);

        if (ImpulsMagnitude > 300.0f)
        {
            AudioEngine.ReportGlassCollisionEvent(AUDIO_EVENT_GLASS_BREAK_FAST, pEntity->GetPosition());

            GeneratePanesForWindow(ALL_AT_ONCE, Base, CVector(0.0f, 0.0f, MaxZ - MinZ), Point1 - Base, OtherGuysSpeed,
                                   CollisionCoors, 0.1f, ((CObject *)pEntity)->m_nObjectFlags.bGlassShattered,
                                   bExplosion, 1, false);
        }
        else
        {
            AudioEngine.ReportGlassCollisionEvent(AUDIO_EVENT_GLASS_BREAK_FAST, pEntity->GetPosition());

            GeneratePanesForWindow(SLOWLY_FROM_POINT, Base, CVector(0.0f, 0.0f, MaxZ - MinZ), Point1 - Base,
                                   OtherGuysSpeed, CollisionCoors, 0.1f,
                                   ((CObject *)pEntity)->m_nObjectFlags.bGlassShattered, bExplosion, 1, false);
        }
    }

    ((CObject *)pEntity)->m_nObjectFlags.bGlassBrokenAltogether = true;
    pEntity->m_nFlags.bUsesCollision = false;
    pEntity->m_nFlags.bIsVisible = false;
}

void CGlass::WindowRespondsToSoftCollision(CEntity *pEntity, float ImpulsMagnitude)
{
    if (pEntity->GetUsesCollision() && ImpulsMagnitude > 50.0f && !((CObject *)pEntity)->m_nObjectFlags.bGlassShattered)
    {
        AudioEngine.ReportGlassCollisionEvent(AUDIO_EVENT_GLASS_HIT, pEntity->GetPosition());

        ((CObject *)pEntity)->m_nObjectFlags.bGlassShattered = true;
    }
}

void CGlass::WasGlassHitByBullet(CEntity *pEntity, CVector CoorsOfImpact)
{
    if (IsObjectGlass(pEntity) && pEntity->GetUsesCollision())
    {
        if (!((CObject *)pEntity)->m_nObjectFlags.bGlassShattered)
        {
            ((CObject *)pEntity)->m_nObjectFlags.bGlassShattered = true;
        }
        else if ((CGeneral::GetRandomNumber() & 3) == 2)
        {
            WindowRespondsToCollision(pEntity, 0.0f, CVector(0.0f, 0.0f, 0.0f), CoorsOfImpact, false);
        }
    }
}

void CGlass::WindowRespondsToExplosion(CEntity *pEntity, CVector CoorsOfExplosion)
{
    if (!pEntity->GetUsesCollision())
    {
        return;
    }

    CVector DeltaVector = pEntity->GetPosition() - CoorsOfExplosion;
    float Distance = DeltaVector.Magnitude();

    if (Distance < 10.0f)
    {
        DeltaVector *= 0.3f / Distance;
        WindowRespondsToCollision(pEntity, 10000.0f, DeltaVector, pEntity->GetPosition(), true);
    }
    else if (Distance < 30.0f)
    {
        ((CObject *)pEntity)->m_nObjectFlags.bGlassShattered = true;
    }
}

void CGlass::CarWindscreenShatters(CVehicle *pVehicle, bool bExplosion)
{
    CVector Coors[6];
    CVector vecColNormal, vecUp, vecSide;
    float fUpDotProd[6];
    float fSideDotProd[6];

    CColModel &colModel = pVehicle->GetColModel();
    CCollisionData *pColData = colModel.GetCollisionData();

    if (pColData == NULL || pColData->m_nNoOfTriangles < 2)
    {
        return;
    }

    CColTriangle *pTri1 = NULL, *pTri2 = NULL;
    int16 nTriIndex1 = -1;

    for (int i = 0; i < pColData->m_nNoOfTriangles; i++)
    {
        if (g_surfaceInfos.IsGlass(pColData->m_pTriangleArray[i].m_nSurfaceType))
        {
            if (pTri1 == NULL)
            {
                pTri1 = &pColData->m_pTriangleArray[i];
                nTriIndex1 = i;
            }
            else
            {
                pTri2 = &pColData->m_pTriangleArray[i];
                break;
            }
        }
    }

    if (pTri2 == NULL)
    {
        return;
    }

    CCollision::CalculateTrianglePlanes(&colModel);

    if (pColData->m_pTrianglePlaneArray == NULL)
    {
        return;
    }

    pColData->m_pTrianglePlaneArray[nTriIndex1].GetNormal(vecColNormal);
    vecColNormal = Multiply3x3(pVehicle->GetMatrix(), vecColNormal);

    vecUp = CrossProduct(pVehicle->GetMatrix().GetRight(), vecColNormal);
    vecUp.Normalise();
    vecSide = CrossProduct(vecColNormal, pVehicle->GetMatrix().GetUp());
    vecSide.Normalise();

    DecompressTranslationVector(Coors[0], pColData->m_pTriCompressedVectorArray[pTri1->m_nIndex1]);
    DecompressTranslationVector(Coors[1], pColData->m_pTriCompressedVectorArray[pTri1->m_nIndex2]);
    DecompressTranslationVector(Coors[2], pColData->m_pTriCompressedVectorArray[pTri1->m_nIndex3]);
    DecompressTranslationVector(Coors[3], pColData->m_pTriCompressedVectorArray[pTri2->m_nIndex1]);
    DecompressTranslationVector(Coors[4], pColData->m_pTriCompressedVectorArray[pTri2->m_nIndex2]);
    DecompressTranslationVector(Coors[5], pColData->m_pTriCompressedVectorArray[pTri2->m_nIndex3]);

    Coors[0] = pVehicle->GetMatrix() * Coors[0];
    Coors[1] = pVehicle->GetMatrix() * Coors[1];
    Coors[2] = pVehicle->GetMatrix() * Coors[2];
    Coors[3] = pVehicle->GetMatrix() * Coors[3];
    Coors[4] = pVehicle->GetMatrix() * Coors[4];
    Coors[5] = pVehicle->GetMatrix() * Coors[5];

    fUpDotProd[0] = DotProduct(Coors[0], vecUp);
    fSideDotProd[0] = DotProduct(Coors[0], vecSide);
    fUpDotProd[1] = DotProduct(Coors[1], vecUp);
    fSideDotProd[1] = DotProduct(Coors[1], vecSide);
    fUpDotProd[2] = DotProduct(Coors[2], vecUp);
    fSideDotProd[2] = DotProduct(Coors[2], vecSide);
    fUpDotProd[3] = DotProduct(Coors[3], vecUp);
    fSideDotProd[3] = DotProduct(Coors[3], vecSide);
    fUpDotProd[4] = DotProduct(Coors[4], vecUp);
    fSideDotProd[4] = DotProduct(Coors[4], vecSide);
    fUpDotProd[5] = DotProduct(Coors[5], vecUp);
    fSideDotProd[5] = DotProduct(Coors[5], vecSide);

    float fMinDotProdTotal = fUpDotProd[0] + fSideDotProd[0];
    float fMaxUpDotProd = fUpDotProd[0];
    float fMaxSideDotProd = fSideDotProd[0];
    int16 nMinDotProdIndex = 0;

    for (int16 i = 1; i < 6; i++)
    {
        if (fUpDotProd[i] + fSideDotProd[i] < fMinDotProdTotal)
        {
            fMinDotProdTotal = fUpDotProd[i] + fSideDotProd[i];
            nMinDotProdIndex = i;
        }

        fMaxUpDotProd = MAX(fUpDotProd[i], fMaxUpDotProd);
        fMaxSideDotProd = MAX(fSideDotProd[i], fMaxSideDotProd);
    }

    fMaxUpDotProd -= fUpDotProd[nMinDotProdIndex];
    fMaxSideDotProd -= fSideDotProd[nMinDotProdIndex];

    AudioEngine.ReportGlassCollisionEvent(AUDIO_EVENT_GLASS_BREAK_FAST, pVehicle->GetPosition());

    GeneratePanesForWindow(SMASH_CAR_WINDSCREEN, Coors[nMinDotProdIndex], vecUp * fMaxUpDotProd,
                           vecSide * fMaxSideDotProd, pVehicle->m_vecMoveSpeed,
                           Coors[nMinDotProdIndex] + vecUp * (fMaxUpDotProd * 0.5f) +
                               vecSide * (fMaxSideDotProd * 0.5f),
                           0.1f, false, false, 2, true);
}

bool CGlass::HasGlassBeenShatteredAtCoors(float CoorsX, float CoorsY, float CoorsZ)
{
    CEntity *pNearestGlassEnt = NULL;
    float ClosestDist = 20.0f;
    float MinX, MinY, MaxX, MaxY;
    Int32 nLeft, nTop, nRight, nBottom, LoopX, LoopY;

    MinX = CoorsX - 30.0f;
    MaxX = CoorsX + 30.0f;
    MinY = CoorsY - 30.0f;
    MaxY = CoorsY + 30.0f;

    nLeft = MAX((Int32)CMaths::Floor(MinX / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET), 0);
    nTop = MAX((Int32)CMaths::Floor(MinY / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET), 0);
    nRight = MIN((Int32)CMaths::Floor(MaxX / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET), WORLD_MAX_SECTOR_X);
    nBottom = MIN((Int32)CMaths::Floor(MaxY / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET), WORLD_MAX_SECTOR_Y);

    CWorld::AdvanceCurrentScanCode();

    for (LoopY = nTop; LoopY <= nBottom; LoopY++)
    {
        for (LoopX = nLeft; LoopX <= nRight; LoopX++)
        {
            CSector &sector = CWorld::GetSector(LoopX, LoopY);
            CRepeatSector &rsector = CWorld::GetRepeatSector(LoopX, LoopY);

            FindWindowSectorList(rsector.GetOverlapObjectPtrList(), &ClosestDist, &pNearestGlassEnt, CoorsX, CoorsY,
                                 CoorsZ);
            FindWindowSectorList(sector.GetOverlapDummyPtrList(), &ClosestDist, &pNearestGlassEnt, CoorsX, CoorsY,
                                 CoorsZ);
        }
    }

    return pNearestGlassEnt && !pNearestGlassEnt->GetIsTypeDummy() &&
           ((CObject *)pNearestGlassEnt)->m_nObjectFlags.bGlassBrokenAltogether;
}

void CGlass::FindWindowSectorList(CPtrList &list, float *pClosestDist, CEntity **ppNearestGlassEnt, float CoorsX,
                                  float CoorsY, float CoorsZ)
{
    CPtrNode *pNode;
    float Distance;

    for (pNode = list.GetHeadPtr(); pNode;)
    {
        CEntity *pEntity = (CEntity *)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (IsObjectGlass(pEntity) && pEntity->GetScanCode() != CWorld::GetCurrentScanCode())
        {
            pEntity->SetScanCode(CWorld::GetCurrentScanCode());

            Distance = CMaths::Sqrt((CoorsX - pEntity->GetPosition().x) * (CoorsX - pEntity->GetPosition().x) +
                                    (CoorsY - pEntity->GetPosition().y) * (CoorsY - pEntity->GetPosition().y) +
                                    (CoorsZ - pEntity->GetPosition().z) * (CoorsZ - pEntity->GetPosition().z));

            if (Distance < *pClosestDist)
            {
                *pClosestDist = Distance;
                *ppNearestGlassEnt = pEntity;
            }
        }
    }
}

void CGlass::BreakGlassPhysically(CVector Coors, float Radius)
{
    CObjectPool &ObjPool = CPools::GetObjectPool();
    CObject *pObject;
    Int32 i = ObjPool.GetSize();
    bool bGlassHit = false;
    CColSphere Sphere;
    CVector RelCoors;

    static UInt32 LastTimeGlassBroken;

    if (CTimer::GetTimeInMilliseconds() >= LastTimeGlassBroken &&
        CTimer::GetTimeInMilliseconds() < LastTimeGlassBroken + 1000)
    {
        return;
    }

    Sphere.m_fRadius = Radius;
    Sphere.m_data.m_nPieceType = 0;
    // SURFACE_TYPE_DEFAULT, as a number: the original's DWARF for glass.cpp has no surface type enum
    Sphere.m_data.m_nSurfaceType = 0;

    while (i--)
    {
        pObject = ObjPool.GetSlot(i);

        if (pObject && IsObjectGlass(pObject) && pObject->GetUsesCollision())
        {
            CColModel &colModel = CModelInfo::GetColModel(pObject->GetModelIndex());
            CCollisionData *pColData = colModel.GetCollisionData();

            if (pColData && pColData->m_nNoOfTriangles >= 2)
            {
                RelCoors = Coors - pObject->GetPosition();

                Sphere.m_vecCentre.x = DotProduct(RelCoors, pObject->GetMatrix().GetRight());
                Sphere.m_vecCentre.y = DotProduct(RelCoors, pObject->GetMatrix().GetForward());
                Sphere.m_vecCentre.z = DotProduct(RelCoors, pObject->GetMatrix().GetUp());

                CCollision::CalculateTrianglePlanes(&colModel);

                bGlassHit = false;

                for (int32 C = 0; C < pColData->m_nNoOfTriangles; C++)
                {
                    if (CCollision::TestSphereTriangle(Sphere, pColData->m_pTriCompressedVectorArray,
                                                       pColData->m_pTriangleArray[C],
                                                       pColData->m_pTrianglePlaneArray[C]))
                        bGlassHit = true;
                }

                if (bGlassHit)
                {
                    LastTimeGlassBroken = CTimer::GetTimeInMilliseconds();

                    if (pObject->m_nObjectFlags.bGlassShattered)
                    {
                        CVector Coors1, Coors2, Coors3, Coors4;
                        float MinZ, MaxZ;
                        CVector aVec[4];

                        DecompressTranslationVector(aVec[0], pColData->m_pTriCompressedVectorArray[0]);
                        DecompressTranslationVector(aVec[1], pColData->m_pTriCompressedVectorArray[1]);
                        DecompressTranslationVector(aVec[2], pColData->m_pTriCompressedVectorArray[2]);
                        DecompressTranslationVector(aVec[3], pColData->m_pTriCompressedVectorArray[3]);

                        MinZ = CMaths::Min(CMaths::Min(aVec[0].z, aVec[1].z), CMaths::Min(aVec[2].z, aVec[3].z));
                        MaxZ = CMaths::Max(CMaths::Max(aVec[0].z, aVec[1].z), CMaths::Max(aVec[2].z, aVec[3].z));

                        Int32 OtherPoint = 1;
                        float OtherPointDist = (aVec[1] - aVec[0]).Magnitude2D();

                        for (Int32 C = 2; C < 4; C++)
                        {
                            float Dist = (aVec[C] - aVec[0]).Magnitude2D();

                            if (Dist > OtherPointDist)
                            {
                                OtherPointDist = Dist;
                                OtherPoint = C;
                            }
                        }

                        CVector Base = pObject->GetMatrix() * CVector(aVec[0].x, aVec[0].y, MinZ);
                        CVector Point1 = pObject->GetMatrix() * CVector(aVec[OtherPoint].x, aVec[OtherPoint].y, MinZ);

                        AudioEngine.ReportGlassCollisionEvent(AUDIO_EVENT_GLASS_BREAK_FAST, pObject->GetPosition());

                        GeneratePanesForWindow(SLOWLY_FROM_POINT, Base, CVector(0.0f, 0.0f, MaxZ - MinZ), Point1 - Base,
                                               CVector(0.0f, 0.0f, 0.0f), Coors, 0.1f,
                                               pObject->m_nObjectFlags.bGlassShattered, false, 1, false);

                        pObject->m_nObjectFlags.bGlassBrokenAltogether = true;
                        pObject->m_nFlags.bUsesCollision = false;
                        pObject->m_nFlags.bIsVisible = false;
                    }
                    else
                    {
                        AudioEngine.ReportGlassCollisionEvent(AUDIO_EVENT_GLASS_HIT, pObject->GetPosition());

                        pObject->m_nObjectFlags.bGlassShattered = true;
                    }
                }
            }
        }
    }
}
