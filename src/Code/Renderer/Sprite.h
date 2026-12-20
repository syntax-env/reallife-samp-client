#pragma once

#include "../Core/dma.h"
#include "../Maths/Rect.h"
#include "color.h"
#include "../../RWMBR/SDK/driver/mbr/drvmodel.h"
#include "../../RWMBR/SDK/src/pipe/p2/mbr/pip2model.h"

// The shared immediate-mode buffers' sizes. Names ours, not the original's (unconfirmed)
#define TEMPBUFFERVERTSIZE 2048
#define TEMPBUFFERINDEXSIZE 4096

typedef struct
{
    RwIm3DVertex m_3d[TEMPBUFFERVERTSIZE];
    RwIm2DVertex m_2d[TEMPBUFFERVERTSIZE];
} VertexBuffer;

// defined in Sprite.cpp
extern VertexBuffer TempVertexBuffer;
extern RwImVertexIndex TempBufferRenderIndexList[TEMPBUFFERINDEXSIZE];
extern Int32 TempBufferIndicesStored;
extern Int32 TempBufferVerticesStored;

class CSprite
{
public:
    static float m_f2DNearScreenZ;
    static float m_f2DFarScreenZ;
private:
    static float m_fRecipNearClipPlane;
    static bool32 m_bFlushSpriteBufferSwitchZTest;
public:
    CSprite();
    ~CSprite();
    static void Initialise();
    static void Draw3DSprite(float x, float y, float z, float sizeX, float sizeY, float r, float g, float b, float a);
    static bool CalcScreenCoors(const RwV3d &In, RwV3d *pResult, float *pScaleX, float *pScaleY, bool ClipFarPlane,
                                bool ClipNearPlane);
    static float CalcHorizonCoors();
    static void RenderOneXLUSprite(float ScreenX, float ScreenY, float ScreenZ, float SizeX, float SizeY, UInt8 R,
                                   UInt8 G, UInt8 B, Int16 Intensity16, float RecipZ, UInt8 Alpha, bool8 FlipU,
                                   bool8 FlipV, float uvPad1, float uvPad2);
    static void RenderOneXLUSprite_Triangle(float ScreenX1, float ScreenY1, float ScreenX2, float ScreenY2,
                                            float ScreenX3, float ScreenY3, float ScreenZ, UInt8 R, UInt8 G, UInt8 B,
                                            Int16 Intensity16, float RecipZ, UInt8 Alpha);
    static void RenderOneXLUSprite_Rotate_Aspect(float ScreenX, float ScreenY, float ScreenZ, float SizeX, float SizeY,
                                                 UInt8 R, UInt8 G, UInt8 B, Int16 Intensity16, float RecipZ,
                                                 float Rotation, UInt8 Alpha);
    static void RenderOneXLUSprite_Rotate_Dimension(float ScreenX, float ScreenY, float ScreenZ, float SizeX,
                                                    float SizeY, UInt8 R, UInt8 G, UInt8 B, Int16 Intensity16,
                                                    float RecipZ, float Rotation, UInt8 Alpha);
    static void RenderOneXLUSprite_Rotate_2Colours(float ScreenX, float ScreenY, float ScreenZ, float SizeX,
                                                   float SizeY, UInt8 R1, UInt8 G1, UInt8 B1, UInt8 R2, UInt8 G2,
                                                   UInt8 B2, float ToColour1X, float ToColour1Y, float RecipZ,
                                                   float Rotation, UInt8 Alpha);
    static void RenderOneXLUSprite2D(float ScreenX, float ScreenY, float SizeX, float SizeY, const RwRGBA &rgbaColor,
                                     int16 Intensity16, uint8 Alpha);
    static void RenderOneXLUSprite2D_Rotate_Dimension(float ScreenX, float ScreenY, float SizeX, float SizeY,
                                                      const RwRGBA &rgbaColor, int16 Intensity16, float Rotation,
                                                      uint8 Alpha);
    static void Set4Vertices2D(RwIm2DVertex *maVertices, const CRect &Rectangle, const CRGBA &TopLeftrgba,
                               const CRGBA &TopRightrgba, const CRGBA &BottomLeftrgba, const CRGBA &BottomRightrgba);
    static void Set6Vertices2D(RwIm2DVertex *, const CRect &, const CRGBA &, const CRGBA &, const CRGBA &,
                               const CRGBA &);
    static void Set4Vertices2D(RwIm2DVertex *maVertices, float x1, float y1, float x2, float y2, float x3, float y3,
                               float x4, float y4, const CRGBA &TopLeftrgba, const CRGBA &TopRightrgba,
                               const CRGBA &BottomLeftrgba, const CRGBA &BottomRightrgba);
    static void Set6Vertices2D(RwIm2DVertex *, float, float, float, float, float, float, float, float, const CRGBA &,
                               const CRGBA &, const CRGBA &, const CRGBA &);
    static void RenderBufferedOneXLUSprite(float ScreenX, float ScreenY, float ScreenZ, float SizeX, float SizeY,
                                           UInt8 R, UInt8 G, UInt8 B, Int16 Intensity16, float RecipZ, UInt8 Alpha);
    static void RenderBufferedOneXLUSprite_Rotate_Aspect(float ScreenX, float ScreenY, float ScreenZ, float SizeX,
                                                         float SizeY, UInt8 R, UInt8 G, UInt8 B, Int16 Intensity16,
                                                         float RecipZ, float Rotation, UInt8 Alpha);
    static void RenderBufferedOneXLUSprite_Rotate_Dimension(float ScreenX, float ScreenY, float ScreenZ, float SizeX,
                                                            float SizeY, UInt8 R, UInt8 G, UInt8 B, Int16 Intensity16,
                                                            float RecipZ, float Rotation, UInt8 Alpha);
    static void RenderBufferedOneXLUSprite_Rotate_2Colours(float ScreenX, float ScreenY, float ScreenZ, float SizeX,
                                                           float SizeY, UInt8 R1, UInt8 G1, UInt8 B1, UInt8 R2,
                                                           UInt8 G2, UInt8 B2, float ToColour1X, float ToColour1Y,
                                                           float RecipZ, float Rotation, UInt8 Alpha);
    static void RenderBufferedOneXLUSprite2D(float ScreenX, float ScreenY, float SizeX, float SizeY,
                                             const RwRGBA &rgbaColor, int16 Intensity16, uint8 Alpha);
    static void RenderBufferedOneXLUSprite2D_Rotate_Dimension(float ScreenX, float ScreenY, float SizeX, float SizeY,
                                                              const RwRGBA &rgbaColor, int16 Intensity16,
                                                              float Rotation, uint8 Alpha);
    static void InitSpriteBuffer2D();
    static void InitSpriteBuffer();
    static void FlushSpriteBuffer();
private:
    static void CheckSpriteBufferLoad();
};
