#pragma once

#include "../Core/Endianness.h"
#include "../Core/dma.h"
#include "../Maths/Rect.h"
#include "../Maths/Vector2D.h"
#include "color.h"
#include "../../RWMBR/SDK/driver/mbr/drvmodel.h"
#include "../../RWMBR/SDK/src/batextur.h"
#include "../../RWMBR/SDK/src/plcore/baimmedi.h"

class CSprite2d
{
public:
    RwTexture *mpTexture;
    static RwIm2DVertex maVertices[8];
    static float RecipNearClip;
    static float NearScreenZ;
    static int32 nextBufferVertex;
    static int32 nextBufferIndex;
    CSprite2d();
    ~CSprite2d();
    static void SetRecipNearClip();
    static void InitPerFrame();
    static void AddTrilistIndices(RwImVertexIndex *pIndices, RwImVertexIndex baseIndex)
    {
        pIndices[0] = baseIndex;
        pIndices[1] = baseIndex + 1;
        pIndices[2] = baseIndex + 2;
        pIndices[3] = baseIndex + 3;
        pIndices[4] = baseIndex;
        pIndices[5] = baseIndex + 2;
    }
    static void AddToBuffer(const CRect &Rectangle, const CRGBA &rgba, float tu1, float tv1, float tu2, float tv2,
                            float tu3, float tv3, float tu4, float tv4);
    static bool IsVertexBufferEmpty();
    static bool IsVertexBufferFull();
    static void RenderVertexBuffer();
    void Delete();
    void SetTexture(char *pFilename);
    void SetMask(char *);
    void SetTexture(char *pFilename, char *pMaskFilename);
    RwTexture *SetAddressingUV(RwTextureAddressMode addressU, RwTextureAddressMode addressV);
    RwTexture *SetAddressing(RwTextureAddressMode address);
    void DrawTriangle(float *pFloats, float *pTc, const CRGBA &rgba);
    void Draw(float x, float y, float Width, float Height, const CRGBA &rgba);
    void Draw(const CRect &Rectangle, const CRGBA &rgba);
    void Draw(const CRect &Rectangle, const CRGBA &TopLeftrgba, const CRGBA &TopRightrgba, const CRGBA &BottomLeftrgba,
              const CRGBA &BottomRightrgba);
    void Draw(float x1, float y1, float x2, float y2, float x3, float y3, float x4, float y4, const CRGBA &rgba);
    void DrawRotated(CRect &rect, float fRadians, const CRGBA &rgba);
    void DrawRotated(const CVector2D &vecCenter, float fX1, float fY1, float fX2, float fY2, float fX3, float fY3,
                     float fX4, float fY4, float fRadians, const CRGBA &rgba);
    void Draw(const CRect &Rectangle, const CRGBA &rgba, float tu1, float tv1, float tu2, float tv2, float tu3,
              float tv3, float tu4, float tv4);
    void DrawWithBilinearOffset(const CRect &Rectangle, const CRGBA &rgba);
    static void SetVertices(const CRect &Rectangle, const CRGBA &TopLeftrgba, const CRGBA &TopRightrgba,
                            const CRGBA &BottomLeftrgba, const CRGBA &BottomRightrgba);
    static void SetVertices(float x1, float y1, float x2, float y2, float x3, float y3, float x4, float y4,
                            const CRGBA &TopLeftrgba, const CRGBA &TopRightrgba, const CRGBA &BottomLeftrgba,
                            const CRGBA &BottomRightrgba);
    static void SetVertices(const CRect &Rectangle, const CRGBA &TopLeftrgba, const CRGBA &TopRightrgba,
                            const CRGBA &BottomLeftrgba, const CRGBA &BottomRightrgba, float tu1, float tv1, float tu2,
                            float tv2, float tu3, float tv3, float tu4, float tv4);
    static void SetVertices(int32 number, float *pVert, float *pTc, const CRGBA &rgba);
    static void SetVertices(int32 number, float *pVert, CRGBA *pRGBA);
    static void SetMaskVertices(int32 number, float *pVert, float z);
    static void SetVertices(RwIm2DVertex *pVerts, const CRect &Rectangle, const CRGBA &TopLeftrgba,
                            const CRGBA &TopRightrgba, const CRGBA &BottomLeftrgba, const CRGBA &BottomRightrgba,
                            float tu1, float tv1, float tu2, float tv2, float tu3, float tv3, float tu4, float tv4);
    void SetRenderState();
    static void DrawRect(const CRect &Rectangle, const CRGBA &rgba);
    static void DrawTxRect(const CRect &Rectangle, const CRGBA &rgba);
    static void Draw2DPolygon(float x1, float y1, float x2, float y2, float x3, float y3, float x4, float y4,
                              const CRGBA &rgba);
    static void DrawBarChart(float x, float y, uint16 w, uint8 h, float value, int8 increase, bool8 legend,
                             bool8 border, CRGBA c, CRGBA c2);
    static void DrawRect(const CRect &Rectangle, const CRGBA &topleftrgba, const CRGBA &toprightrgba,
                         const CRGBA &bottomleftrgba, const CRGBA &bottomrightrgba);
    static void DrawRectXLU(const CRect &Rectangle, const CRGBA &topleftrgba, const CRGBA &toprightrgba,
                            const CRGBA &bottomleftrgba, const CRGBA &bottomrightrgba);
    static void DrawAnyRect(float X1, float Y1, float X2, float Y2, float X3, float Y3, float X4, float Y4,
                            const CRGBA &RGBA1, const CRGBA &RGBA2, const CRGBA &RGBA3, const CRGBA &RGBA4);
    static void DrawCircleAtNearClip(const CVector2D &CenterOfCircle, float Radius, const CRGBA &rgba,
                                     int NumOfSectionsToCircle);
    static void DrawSpecialRectForSniper(const CRect &, const CRGBA &, const CRGBA &, const CRGBA &, const CRGBA &);
    static void SetVerticesForSniper(const CRect &Rectangle, const CRGBA &TopLeftrgba, const CRGBA &TopRightrgba,
                                     const CRGBA &BottomLeftrgba, const CRGBA &BottomRightrgba);
    static void OffsetTexCoordForBilinearFiltering(float xsize, float ysize);
    static int32 ClipVertices(RwIm2DVertex *, RwIm2DVertex *, int32);
};
