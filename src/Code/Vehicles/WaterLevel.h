// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../Core/dma.h"
#include "../Collision/ColData.h"

class CVector;
class CVector2D;
class CObject;
class CRGBA;
struct CWaterQuad;
struct CWaterTriangle;
struct CWaterVertex;

enum eBeachToy
{
    BEACHTOY_BEACHBALL = 1,
    BEACHTOY_LOUNGE_WOOD_UP,
    BEACHTOY_LOUNGE_TOWEL_UP,
    BEACHTOY_LOUNGE_WOOD_DN,
    BEACHTOY_LOUNGE_ANY,
    BEACHTOY_LOTION,
    BEACHTOY_BEACHTOWEL01,
    BEACHTOY_BEACHTOWEL02,
    BEACHTOY_BEACHTOWEL03,
    BEACHTOY_BEACHTOWEL04,
    BEACHTOY_BEACHTOWEL_ANY,
};

// The water's texture layers (the _OneLayer renderers' WaterLayer)
enum
{
    WATERLAYER_MAIN,
    WATERLAYER_SECOND,
    WATERLAYER_HIGHLIGHT,
};

struct CWaterTriangle
{
    Int16 Index1;
    Int16 Index2;
    Int16 Index3;
    UInt16 bToBeRendered : 1;
    UInt16 bInvisible : 1;
    UInt16 bLimitedDepth : 1;
};

struct CWaterQuad
{
    Int16 Index1;
    Int16 Index2;
    Int16 Index3;
    Int16 Index4;
    UInt16 bToBeRendered : 1;
    UInt16 bInvisible : 1;
    UInt16 bLimitedDepth : 1;
};

class CRenPar
{
public:
    CRenPar() {}
    CRenPar(float Z, float Big, float Small, float FlowX, float FlowY)
    {
        m_Z = Z;
        m_BigWaves = Big;
        m_SmallWaves = Small;
        m_FlowX = (Int8)(FlowX * 64.0f);
        m_FlowY = (Int8)(FlowY * 64.0f);
    }
    CRenPar(float Z, float Big, float Small, Int8 FlowX, Int8 FlowY)
    {
        m_Z = Z;
        m_BigWaves = Big;
        m_SmallWaves = Small;
        m_FlowX = FlowX;
        m_FlowY = FlowY;
    }

    static CRenPar Interpolate(CRenPar Par1, CRenPar Par2, float I)
    {
        return CRenPar(Par1.m_Z * (1.0f - I) + Par2.m_Z * I, Par1.m_BigWaves * (1.0f - I) + Par2.m_BigWaves * I,
                       Par1.m_SmallWaves * (1.0f - I) + Par2.m_SmallWaves * I, (Int8)0, (Int8)0);
    }

    static CRenPar InterpolateAll(CRenPar Par1, CRenPar Par2, float I)
    {
        return CRenPar((1.0f - I) * Par1.m_Z + I * Par2.m_Z, (1.0f - I) * Par1.m_BigWaves + I * Par2.m_BigWaves,
                       (1.0f - I) * Par1.m_SmallWaves + I * Par2.m_SmallWaves,
                       (Int8)((1.0f - I) * Par1.m_FlowX + I * Par2.m_FlowX),
                       (Int8)((1.0f - I) * Par1.m_FlowY + I * Par2.m_FlowY));
    }

    void SetOutSideWorldValues()
    {
        m_Z = 0.0f;
        m_BigWaves = 1.0f;
        m_SmallWaves = 0.0f;
        m_FlowX = 0;
        m_FlowY = 0;
    }

    float GetBigWaves() { return m_BigWaves; }
    float GetSmallWaves() { return m_SmallWaves; }
    float GetFlowX() { return m_FlowX * (1.0f / 64.0f); }
    float GetFlowY() { return m_FlowY * (1.0f / 64.0f); }

    float m_Z;
    float m_BigWaves, m_SmallWaves;
    Int8 m_FlowX, m_FlowY;
};

struct CWaterVertex
{
    Int16 m_X;
    Int16 m_Y;
    CRenPar m_P;
};

// What an entry of m_QuadsAndTrianglesInEachBlock or m_QuadsAndTrianglesList holds (its top two bits; the other 14
// are the index): nothing, a quad, a triangle, or (only in m_QuadsAndTrianglesInEachBlock) the index of the block's
// zero-terminated run in m_QuadsAndTrianglesList
enum
{
    QUADSTRIS_EMPTY,
    QUADSTRIS_QUAD,
    QUADSTRIS_TRI,
    QUADSTRIS_INDEX,
};

class CWaterLevel
{
public:
    static Int32 m_nNumOfWaterTriangles;
    static Int32 m_nNumOfWaterQuads;
    static Int32 m_nNumOfWaterVertices;
    static CWaterTriangle m_aTriangles[6];
    static CWaterQuad m_aQuads[301];
    static CWaterVertex m_aVertices[1021];
    static UInt16 m_QuadsAndTrianglesInEachBlock[12][12];
    static UInt16 m_QuadsAndTrianglesList[700];
    static Int32 m_ElementsOnQuadsAndTrianglesList;
    static Int32 m_NumBlocksOutsideWorldToBeRendered;
    static Int16 m_BlocksToBeRenderedOutsideWorldX[70];
    static Int16 m_BlocksToBeRenderedOutsideWorldY[70];
    static float m_CurrentFlowX;
    static float m_CurrentFlowY;
    static float m_CurrentDesiredFlowX;
    static float m_CurrentDesiredFlowY;
    static Int32 m_nWaterConfiguration;
    static UInt32 m_nWaterTimeOffset;
    static bool m_bWaterFog;
    static bool m_bWaterFogScript;
    static Int32 m_WaterFogHourOfDayStart;
    static Int32 m_WaterFogHourOfDayEnd;
    static Int32 m_WaterFogDensity;
    static float m_fWaterFogHeight;
    static CRGBA m_WaterFogCol;
    static CRGBA m_WaterFogInsideCol;
    static float m_fWaterFogInsideFadeSpeed;
    struct waterFog
    {
        Int16 minX[70];
        Int16 minY[70];
        Int16 maxX[70];
        Int16 maxY[70];
        float z[70];
    };
    static CWaterLevel::waterFog ms_WaterFog;
    static void WaterLevelInitialise();
    static void FixBadVertexSeams();
    static void FixVertexOnToLine(CWaterVertex *pVertex, CWaterVertex *pLineVertex1, CWaterVertex *pLineVertex2,
                                  float *pTotalChange);
    static void FillQuadsAndTrianglesList();
    static void AddToQuadsAndTrianglesList(Int32 BlockX, Int32 BlockY, Int32 Element, UInt32 Type);
    static void MarkQuadsAndPolysToBeRendered(Int32 BlockX, Int32 BlockY, bool bInInterior);
    static void Shutdown();
    static void AddWaterLevelTriangle(Int32 X1, Int32 Y1, CRenPar P1, Int32 X2, Int32 Y2, CRenPar P2, Int32 X3,
                                      Int32 Y3, CRenPar P3, UInt32 Flags);
    static void AddWaterLevelQuad(Int32 X1, Int32 Y1, CRenPar P1, Int32 X2, Int32 Y2, CRenPar P2, Int32 X3, Int32 Y3,
                                  CRenPar P3, Int32 X4, Int32 Y4, CRenPar P4, UInt32 Flags);
    static Int32 AddWaterLevelVertex(Int32 X, Int32 Y, CRenPar P);
    static void AddWaveToResult(float x, float y, float *pWaterZ, float BigWavesAmpl, float SmallWavesAmpl,
                                CVector *pNormal);
    static void AddWaveToResult(Int32 x, Int32 y, float *pWaterZ, float BigWavesAmpl, float SmallWavesAmpl);
    static bool GetWaterLevel(float x, float y, float z, float *pWaterZ, bool bForceResult, CVector *pNormal);
    static bool GetWaterLevelNoWaves(float x, float y, float z, float *pWaterZ, float *pBigWaves, float *pSmallWaves);
    static bool TestQuadToGetWaterLevel(CWaterQuad *pQuad, float x, float y, float z, float *pWaterZ, float *pBigWaves,
                                        float *pSmallWaves);
    static bool TestTriangleToGetWaterLevel(CWaterTriangle *pTriangle, float x, float y, float z, float *pWaterZ,
                                            float *pBigWaves, float *pSmallWaves);
    static bool TestLineAgainstWater(CVector StartCoors, CVector EndCoors, CVector *pPenetrationPoint);
    static void PreRenderWater();
    static void RenderSeaBedSegment(Int32 BlockX, Int32 BlockY, float MinX, float MaxX, float MinY, float MaxY);
    static void RenderDetailedSeaBedSegment(Int32 BlockX, Int32 BlockY, float MinX, float MaxX, float MinY, float MaxY);
    static void RenderWater();
    static void BlockHit(Int32 BlockX, Int32 BlockY);
    static void ScanThroughBlocks();
    static void CalculateWavesForCoordinate(Int32 X, Int32 Y, float BigWavesAmpl, float SmallWavesAmpl,
                                            float *pResultHeight, float *pResultShading, float *pResultHighLight,
                                            CVector *pNormal);
    static void CalculateWavesOnlyForCoordinate(Int32 X, Int32 Y, float BigWavesAmpl, float SmallWavesAmpl,
                                                float *pResultHeight);
    static void RenderHighDetailWaterTriangle(Int32 X1, Int32 Y1, CRenPar P1, Int32 X2, Int32 Y2, CRenPar P2, Int32 X3,
                                              Int32 Y3, CRenPar P3);
    static void RenderHighDetailWaterTriangle_OneLayer(Int32 X1, Int32 Y1, CRenPar P1, Int32 X2, Int32 Y2, CRenPar P2,
                                                       Int32 X3, Int32 Y3, CRenPar P3, Int32 WaterLayer,
                                                       Int32 PolysNeeded, Int32 VerticesNeeded, Int32 SizeInPolys);
    static void RenderFlatWaterTriangle(Int32 X1, Int32 Y1, CRenPar P1, Int32 X2, Int32 Y2, CRenPar P2, Int32 X3,
                                        Int32 Y3, CRenPar P3);
    static void RenderFlatWaterTriangle_OneLayer(Int32 X1, Int32 Y1, CRenPar P1, Int32 X2, Int32 Y2, CRenPar P2,
                                                 Int32 X3, Int32 Y3, CRenPar P3, Int32 WaterLayer);
    static void RenderHighDetailWaterRectangle(Int32 MinX, Int32 MaxX, Int32 Y1, Int32 Y2, CRenPar P1, CRenPar P2,
                                               CRenPar P3, CRenPar P4);
    static void RenderHighDetailWaterRectangle_OneLayer(Int32 MinX, Int32 MaxX, Int32 Y1, Int32 Y2, CRenPar P1,
                                                        CRenPar P2, CRenPar P3, CRenPar P4, Int32 WaterLayer,
                                                        Int32 PolysNeeded, Int32 VerticesNeeded, Int32 XSizeInPolys,
                                                        Int32 YSizeInPolys);
    static void RenderFlatWaterRectangle(Int32 MinX, Int32 MaxX, Int32 Y1, Int32 Y2, CRenPar P1, CRenPar P2, CRenPar P3,
                                         CRenPar P4);
    static void RenderFlatWaterRectangle_OneLayer(Int32 MinX, Int32 MaxX, Int32 Y1, Int32 Y2, CRenPar P1, CRenPar P2,
                                                  CRenPar P3, CRenPar P4, Int32 WaterLayer);
    static void SetCameraRange();
    static void RenderWaterTriangle(Int32 X1, Int32 Y1, CRenPar P1, Int32 X2, Int32 Y2, CRenPar P2, Int32 X3, Int32 Y3,
                                    CRenPar P3);
    static void RenderWaterRectangle(Int32 MinX, Int32 MaxX, Int32 Y1, Int32 Y2, CRenPar P1, CRenPar P2, CRenPar P3,
                                     CRenPar P4);
    static void SplitWaterTriangleAlongXLine(Int32 SplitX, Int32 X1, Int32 Y1, CRenPar P1, Int32 X2, Int32 Y2,
                                             CRenPar P2, Int32 X3, Int32 Y3, CRenPar P3);
    static void SplitWaterTriangleAlongYLine(Int32 SplitY, Int32 X1, Int32 Y1, CRenPar P1, Int32 X2, Int32 Y2,
                                             CRenPar P2, Int32 X3, Int32 Y3, CRenPar P3);
    static void SplitWaterRectangleAlongXLine(Int32 SplitX, Int32 MinX, Int32 MaxX, Int32 Y1, Int32 Y2, CRenPar P1,
                                              CRenPar P2, CRenPar P3, CRenPar P4);
    static void SplitWaterRectangleAlongYLine(Int32 SplitY, Int32 MinX, Int32 MaxX, Int32 Y1, Int32 Y2, CRenPar P1,
                                              CRenPar P2, CRenPar P3, CRenPar P4);
    static void FindNearestWaterAndItsFlow();
    static void RenderTransparentWater();
    static void RenderBoatWakes();
    static void RenderWakeSegment(CVector2D &vecA, CVector2D &vecB, CVector2D &vecC, CVector2D &vecD, float &fWidthA,
                                  float &fWidthB, float &fAlphaA, float &fAlphaB, float &fWakeZ);
    static void RenderAndEmptyRenderBuffer();
    static void ChangeWaterConfiguration(Int32 NewWaterConfig);
    static void SyncWater();
    static void RenderShipsOnHorizon();
    static void HandleBeachToysStuff();
    static CObject *CreateBeachToy(const CVector &pos, eBeachToy beachToy);
    static CObject *CreateSeaLifeForms(const CVector &, UInt16, int32);
    static bool GetGroundLevel(const CVector &pos, float *groundZ, ColData *pColData, float H);
    static bool GetGroundLevel_WS(const CVector &pos, float *groundZ, ColData *pColData, float H);
    static bool IsLocationOutOfWorldBounds_WS(const CVector &pos, int32 nBorderValue);
    static bool GetWaterDepth(const CVector &pos, float *pWaterDepth, float *pWaterZ, float *pGroundZ);
    static void SetUpWaterFog(Int32 minX, Int32 minY, Int32 maxX, Int32 maxY);
    static void RenderWaterFog();
    static void ScriptWaterFogToggle(bool n) { m_bWaterFogScript = n; }
};
