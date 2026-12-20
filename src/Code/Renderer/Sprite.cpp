#include "Sprite.h"
#include "Draw.h"
#include "sprite2d.h"
#include "../Core/Camera.h"
#include "../Maths/Maths.h"
#include "../RwStuff/setup.h"
#include "../skeleton/skeleton.h"
#include "../../RWMBR/SDK/src/bacamera.h"
#include "../../RWMBR/SDK/src/plcore/baimmedi.h"
#include "../FrontEnd/Frontend.h"

// defined in ANDMain.cpp
unsigned int OS_ScreenGetWidth();
unsigned int OS_ScreenGetHeight();
// defined in handy.cpp
RwBool RwIm2DRenderPrimitive_BUGFIX(RwPrimitiveType primType, RwIm2DVertex *vertices, RwInt32 numVertices);
RwBool RwIm2DRenderIndexedPrimitive_BUGFIX(RwPrimitiveType primType, RwIm2DVertex *vertices, RwInt32 numVertices,
                                           RwImVertexIndex *indices, RwInt32 numIndices);

VertexBuffer TempVertexBuffer;
RwImVertexIndex TempBufferRenderIndexList[TEMPBUFFERINDEXSIZE];
Int32 TempBufferIndicesStored;
Int32 TempBufferVerticesStored;

float CSprite::m_f2DNearScreenZ;
float CSprite::m_f2DFarScreenZ;
float CSprite::m_fRecipNearClipPlane;
bool32 CSprite::m_bFlushSpriteBufferSwitchZTest;

static int32 nSpriteBufferIndex;
static RwIm2DVertex verts[4];

float GetZVal(float ScreenZ)
{
    float zFar = CDraw::GetFarClipZ();
    float zNear = CDraw::GetNearClipZ();
    float zDiff = zFar - zNear;

    ScreenZ = ScreenZ * 0.95f - 1.0f;

    const float ZVal1 = ScreenZ * ((zFar + zNear) / zDiff);
    const float ZVal2 = 2.0f * zFar * zNear / zDiff;

    const float WVal = -ScreenZ;
    return (ZVal2 - ZVal1) / WVal;
}

void CSprite::Initialise()
{
}

void CSprite::Draw3DSprite(float x, float y, float z, float sizeX, float sizeY, float r, float g, float b, float a)
{
}

bool CSprite::CalcScreenCoors(const RwV3d &In, RwV3d *pResult, float *pScaleX, float *pScaleY, bool ClipFarPlane,
                              bool ClipNearPlane)
{
    RwReal nearClip, farClip;

    nearClip = CDraw::GetNearClipZ();
    farClip = CDraw::GetFarClipZ();

    *pResult = TheCamera.m_viewMatrix * *(CVector *)&In;

    if ((pResult->z <= nearClip + 1.0f && ClipNearPlane) || (pResult->z >= farClip && ClipFarPlane))
        return false;
    else
    {
        RwReal recipZ = 1.0f / pResult->z;

        pResult->x *= recipZ * RsGlobal.screenWidth;
        pResult->y *= recipZ * RsGlobal.screenHeight;

        if (pScaleX)
        {
            *pScaleX = recipZ * RsGlobal.screenWidth;
            *pScaleX *= 50.0f / CDraw::GetFOV();

            float aspectAdjust =
                (DEFAULT_HUD_WIDTH / DEFAULT_HUD_HEIGHT) / ((float)OS_ScreenGetWidth() / (float)OS_ScreenGetHeight());
            *pScaleX *= aspectAdjust;
        }

        if (pScaleY)
        {
            *pScaleY = recipZ * RsGlobal.screenHeight;
            *pScaleY *= 70.0f / CDraw::GetFOV();
        }

        return true;
    }
}

float CSprite::CalcHorizonCoors()
{
    CVector In, Result;
    float recipZ;

    In.x = TheCamera.GetPosition().x;
    In.y = TheCamera.GetPosition().y;

    In.x += TheCamera.CamFrontXNorm * 3000.0f;
    In.y += TheCamera.CamFrontYNorm * 3000.0f;
    In.z = 0.0f;

    Result = TheCamera.m_viewMatrix * In;

    recipZ = 1.0f / Result.z;
    Result.y *= recipZ * RsGlobal.screenHeight;

    return Result.y;
}

inline void CSprite::CheckSpriteBufferLoad()
{
    // a sprite is a quad (4 vertices, 6 indices): flush when the vertex buffer is full
    if (nSpriteBufferIndex > TEMPBUFFERVERTSIZE / 4 - 1)
        FlushSpriteBuffer();
}

void CSprite::FlushSpriteBuffer()
{
    if (nSpriteBufferIndex > 0)
    {
        if (m_bFlushSpriteBufferSwitchZTest)
        {
            RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)FALSE);
            RwIm2DRenderIndexedPrimitive_BUGFIX(rwPRIMTYPETRILIST, TempVertexBuffer.m_2d, nSpriteBufferIndex * 4,
                                                TempBufferRenderIndexList, nSpriteBufferIndex * 6);
            RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
        }
        else
        {
            RwIm2DRenderIndexedPrimitive_BUGFIX(rwPRIMTYPETRILIST, TempVertexBuffer.m_2d, nSpriteBufferIndex * 4,
                                                TempBufferRenderIndexList, nSpriteBufferIndex * 6);
        }

        nSpriteBufferIndex = 0;
    }
}

void CSprite::InitSpriteBuffer()
{
    m_f2DNearScreenZ = RwIm2DGetNearScreenZ();
    m_f2DFarScreenZ = RwIm2DGetFarScreenZ();
}

void CSprite::InitSpriteBuffer2D()
{
    m_fRecipNearClipPlane = 1.0f / RwCameraGetNearClipPlane(Scene.camera);
    InitSpriteBuffer();
}

void CSprite::RenderBufferedOneXLUSprite(float ScreenX, float ScreenY, float ScreenZ, float SizeX, float SizeY, UInt8 R,
                                         UInt8 G, UInt8 B, Int16 Intensity16, float RecipZ, UInt8 Alpha)
{
    // Line 340, before the arrays' declaration (349): the store precedes their lifetime markers in the entry block
    CSprite::m_bFlushSpriteBufferSwitchZTest = false;

    RwReal x[4], y[4], u[4], v[4];

    x[0] = ScreenX - SizeX;
    x[1] = ScreenX - SizeX;
    x[2] = ScreenX + SizeX;
    x[3] = ScreenX + SizeX;

    y[0] = ScreenY - SizeY;
    y[1] = ScreenY + SizeY;
    y[2] = ScreenY + SizeY;
    y[3] = ScreenY - SizeY;

    u[0] = 0.0f;
    u[1] = 0.0f;
    u[2] = 1.0f;
    u[3] = 1.0f;
    v[0] = 0.0f;
    v[1] = 1.0f;
    v[2] = 1.0f;
    v[3] = 0.0f;

    for (int32 count = 0; count < 4; count++)
    {
        if (x[count] < 0.0f)
        {
            u[count] = x[count] / SizeX * -0.5f;
            x[count] = 0.0f;
        }

        if (x[count] > RsGlobal.screenWidth)
        {
            const float offset = x[count] - RsGlobal.screenWidth;
            u[count] = 1.0f - offset * 0.5f / SizeX;
            x[count] = RsGlobal.screenWidth;
        }

        if (y[count] < 0.0f)
        {
            v[count] = y[count] / SizeY * -0.5f;
            y[count] = 0.0f;
        }

        if (y[count] > RsGlobal.screenHeight)
        {
            const float offset = y[count] - RsGlobal.screenHeight;
            v[count] = 1.0f - offset * 0.5f / SizeY;
            y[count] = RsGlobal.screenHeight;
        }
    }

    RwIm2DVertex *verts = &TempVertexBuffer.m_2d[nSpriteBufferIndex * 4];

    RwIm2DVertexSetScreenX(&verts[0], x[0]);
    RwIm2DVertexSetScreenX(&verts[1], x[1]);
    RwIm2DVertexSetScreenX(&verts[2], x[2]);
    RwIm2DVertexSetScreenX(&verts[3], x[3]);

    RwIm2DVertexSetScreenY(&verts[0], y[0]);
    RwIm2DVertexSetScreenY(&verts[1], y[1]);
    RwIm2DVertexSetScreenY(&verts[2], y[2]);
    RwIm2DVertexSetScreenY(&verts[3], y[3]);

    const float ZBufferVal = GetZVal(ScreenZ);

    RwRGBA col;
    col.red = R * Intensity16 >> 8;
    col.green = G * Intensity16 >> 8;
    col.blue = B * Intensity16 >> 8;
    col.alpha = Alpha;

    for (int32 i = 0; i < 4; i++)
    {
        RwIm2DVertex *pv = &verts[i];

        RwIm2DVertexSetScreenZ(pv, ZBufferVal);
        RwIm2DVertexSetRecipCameraZ(pv, RecipZ);
        RwIm2DVertexSetIntRGBA(pv, col.red, col.green, col.blue, col.alpha);
    }

    RwIm2DVertexSetU(&verts[0], u[0], RecipZ);
    RwIm2DVertexSetV(&verts[0], v[0], RecipZ);
    RwIm2DVertexSetU(&verts[1], u[1], RecipZ);
    RwIm2DVertexSetV(&verts[1], v[1], RecipZ);
    RwIm2DVertexSetU(&verts[2], u[2], RecipZ);
    RwIm2DVertexSetV(&verts[2], v[2], RecipZ);
    RwIm2DVertexSetU(&verts[3], u[3], RecipZ);
    RwIm2DVertexSetV(&verts[3], v[3], RecipZ);

    CSprite2d::AddTrilistIndices(&TempBufferRenderIndexList[nSpriteBufferIndex * 6], nSpriteBufferIndex * 4);

    nSpriteBufferIndex++;

    CheckSpriteBufferLoad();
}

void CSprite::RenderOneXLUSprite(float ScreenX, float ScreenY, float ScreenZ, float SizeX, float SizeY, UInt8 R,
                                 UInt8 G, UInt8 B, Int16 Intensity16, float RecipZ, UInt8 Alpha, bool8 FlipU,
                                 bool8 FlipV, float uvPad1, float uvPad2)
{
    RwReal x[4], y[4], u[4], v[4];

    x[0] = ScreenX - SizeX;
    x[1] = ScreenX - SizeX;
    x[2] = ScreenX + SizeX;
    x[3] = ScreenX + SizeX;

    y[0] = ScreenY - SizeY;
    y[1] = ScreenY + SizeY;
    y[2] = ScreenY + SizeY;
    y[3] = ScreenY - SizeY;

    if (FlipU)
    {
        u[0] = 1.0f - uvPad2;
        u[1] = 1.0f - uvPad2;
        u[2] = uvPad1;
        u[3] = uvPad1;
    }
    else
    {
        u[0] = uvPad1;
        u[1] = uvPad1;
        u[2] = 1.0f - uvPad2;
        u[3] = 1.0f - uvPad2;
    }

    if (FlipV)
    {
        v[0] = 1.0f - uvPad2;
        v[1] = uvPad1;
        v[2] = uvPad1;
        v[3] = 1.0f - uvPad2;
    }
    else
    {
        v[0] = uvPad1;
        v[1] = 1.0f - uvPad2;
        v[2] = 1.0f - uvPad2;
        v[3] = uvPad1;
    }

    for (int32 count = 0; count < 4; count++)
    {
        if (x[count] < 0.0f)
        {
            u[count] = x[count] / SizeX * -0.5f;
            x[count] = 0.0f;
        }

        if (x[count] > RsGlobal.screenWidth)
        {
            const float offset = x[count] - RsGlobal.screenWidth;
            u[count] = 1.0f - offset * 0.5f / SizeX;
            x[count] = RsGlobal.screenWidth;
        }

        if (y[count] < 0.0f)
        {
            v[count] = y[count] / SizeY * -0.5f;
            y[count] = 0.0f;
        }

        if (y[count] > RsGlobal.screenHeight)
        {
            const float offset = y[count] - RsGlobal.screenHeight;
            v[count] = 1.0f - offset * 0.5f / SizeY;
            y[count] = RsGlobal.screenHeight;
        }
    }

    RwIm2DVertexSetScreenX(&verts[0], x[0]);
    RwIm2DVertexSetScreenX(&verts[1], x[1]);
    RwIm2DVertexSetScreenX(&verts[2], x[3]);
    RwIm2DVertexSetScreenX(&verts[3], x[2]);

    RwIm2DVertexSetScreenY(&verts[0], y[0]);
    RwIm2DVertexSetScreenY(&verts[1], y[1]);
    RwIm2DVertexSetScreenY(&verts[2], y[3]);
    RwIm2DVertexSetScreenY(&verts[3], y[2]);

    const float ZBufferVal = GetZVal(ScreenZ);

    RwIm2DVertexSetScreenZ(&verts[0], ZBufferVal);
    RwIm2DVertexSetRecipCameraZ(&verts[0], RecipZ);
    RwIm2DVertexSetScreenZ(&verts[1], ZBufferVal);
    RwIm2DVertexSetRecipCameraZ(&verts[1], RecipZ);
    RwIm2DVertexSetScreenZ(&verts[2], ZBufferVal);
    RwIm2DVertexSetRecipCameraZ(&verts[2], RecipZ);
    RwIm2DVertexSetScreenZ(&verts[3], ZBufferVal);
    RwIm2DVertexSetRecipCameraZ(&verts[3], RecipZ);

    RwRGBA col;
    col.red = R * Intensity16 >> 8;
    col.green = G * Intensity16 >> 8;
    col.blue = B * Intensity16 >> 8;
    col.alpha = Alpha;

    RwIm2DVertexSetIntRGBA(&verts[0], col.red, col.green, col.blue, col.alpha);
    RwIm2DVertexSetIntRGBA(&verts[1], col.red, col.green, col.blue, col.alpha);
    RwIm2DVertexSetIntRGBA(&verts[2], col.red, col.green, col.blue, col.alpha);
    RwIm2DVertexSetIntRGBA(&verts[3], col.red, col.green, col.blue, col.alpha);

    RwIm2DVertexSetU(&verts[0], u[0], RecipZ);
    RwIm2DVertexSetV(&verts[0], v[0], RecipZ);
    RwIm2DVertexSetU(&verts[1], u[1], RecipZ);
    RwIm2DVertexSetV(&verts[1], v[1], RecipZ);
    RwIm2DVertexSetU(&verts[2], u[3], RecipZ);
    RwIm2DVertexSetV(&verts[2], v[3], RecipZ);
    RwIm2DVertexSetU(&verts[3], u[2], RecipZ);
    RwIm2DVertexSetV(&verts[3], v[2], RecipZ);

    RwIm2DRenderPrimitive_BUGFIX(rwPRIMTYPETRISTRIP, verts, 4);
}

void CSprite::RenderBufferedOneXLUSprite_Rotate_Aspect(float ScreenX, float ScreenY, float ScreenZ, float SizeX,
                                                       float SizeY, UInt8 R, UInt8 G, UInt8 B, Int16 Intensity16,
                                                       float RecipZ, float Rotation, UInt8 Alpha)
{
    m_bFlushSpriteBufferSwitchZTest = false;

    const float SinRot = CMaths::Sin(Rotation);
    const float CosRot = CMaths::Cos(Rotation);

    RwReal x[4], y[4], u[4], v[4];

    x[0] = (-CosRot - SinRot) * SizeX + ScreenX;
    x[1] = (SinRot - CosRot) * SizeX + ScreenX;
    x[2] = (SinRot + CosRot) * SizeX + ScreenX;
    x[3] = (CosRot - SinRot) * SizeX + ScreenX;

    y[0] = (SinRot - CosRot) * SizeY + ScreenY;
    y[1] = (SinRot + CosRot) * SizeY + ScreenY;
    y[2] = (CosRot - SinRot) * SizeY + ScreenY;
    y[3] = (-CosRot - SinRot) * SizeY + ScreenY;

    u[0] = 0.0f;
    u[1] = 0.0f;
    u[2] = 1.0f;
    u[3] = 1.0f;
    v[0] = 0.0f;
    v[1] = 1.0f;
    v[2] = 1.0f;
    v[3] = 0.0f;

    if (x[0] < 0.0f && x[1] < 0.0f && x[2] < 0.0f && x[3] < 0.0f)
        return;
    if (y[0] < 0.0f && y[1] < 0.0f && y[2] < 0.0f && y[3] < 0.0f)
        return;
    if (x[0] > RsGlobal.screenWidth && x[1] > RsGlobal.screenWidth && x[2] > RsGlobal.screenWidth &&
        x[3] > RsGlobal.screenWidth)
        return;
    if (y[0] > RsGlobal.screenHeight && y[1] > RsGlobal.screenHeight && y[2] > RsGlobal.screenHeight &&
        y[3] > RsGlobal.screenHeight)
        return;

    RwIm2DVertex *verts = &TempVertexBuffer.m_2d[nSpriteBufferIndex * 4];

    RwIm2DVertexSetScreenX(&verts[0], x[0]);
    RwIm2DVertexSetScreenX(&verts[1], x[1]);
    RwIm2DVertexSetScreenX(&verts[2], x[2]);
    RwIm2DVertexSetScreenX(&verts[3], x[3]);

    RwIm2DVertexSetScreenY(&verts[0], y[0]);
    RwIm2DVertexSetScreenY(&verts[1], y[1]);
    RwIm2DVertexSetScreenY(&verts[2], y[2]);
    RwIm2DVertexSetScreenY(&verts[3], y[3]);

    const float ZBufferVal = GetZVal(ScreenZ);

    RwRGBA col;
    col.red = R * Intensity16 >> 8;
    col.green = G * Intensity16 >> 8;
    col.blue = B * Intensity16 >> 8;
    col.alpha = Alpha;

    for (int32 i = 0; i < 4; i++)
    {
        RwIm2DVertex *pv = &verts[i];

        RwIm2DVertexSetScreenZ(pv, ZBufferVal);
        RwIm2DVertexSetRecipCameraZ(pv, RecipZ);
        RwIm2DVertexSetIntRGBA(pv, col.red, col.green, col.blue, col.alpha);
    }

    RwIm2DVertexSetU(&verts[0], u[0], RecipZ);
    RwIm2DVertexSetV(&verts[0], v[0], RecipZ);
    RwIm2DVertexSetU(&verts[1], u[1], RecipZ);
    RwIm2DVertexSetV(&verts[1], v[1], RecipZ);
    RwIm2DVertexSetU(&verts[2], u[2], RecipZ);
    RwIm2DVertexSetV(&verts[2], v[2], RecipZ);
    RwIm2DVertexSetU(&verts[3], u[3], RecipZ);
    RwIm2DVertexSetV(&verts[3], v[3], RecipZ);

    CSprite2d::AddTrilistIndices(&TempBufferRenderIndexList[nSpriteBufferIndex * 6], nSpriteBufferIndex * 4);

    nSpriteBufferIndex++;

    CheckSpriteBufferLoad();
}

void CSprite::RenderOneXLUSprite_Triangle(float ScreenX1, float ScreenY1, float ScreenX2, float ScreenY2,
                                          float ScreenX3, float ScreenY3, float ScreenZ, UInt8 R, UInt8 G, UInt8 B,
                                          Int16 Intensity16, float RecipZ, UInt8 Alpha)
{
    Int32 Multiplier;

    if (ScreenZ < 2.3f)
    {
        if (ScreenZ < 1.3f)
            return;

        Multiplier = (ScreenZ - 1.3f) * 255.0f;
        R = (Multiplier * R) >> 8;
        G = (Multiplier * G) >> 8;
        B = (Multiplier * B) >> 8;
        Intensity16 = (Multiplier * Intensity16) >> 8;
    }

    RwIm2DVertexSetScreenX(&verts[0], ScreenX1);
    RwIm2DVertexSetScreenX(&verts[1], ScreenX2);
    RwIm2DVertexSetScreenX(&verts[2], ScreenX3);

    RwIm2DVertexSetScreenY(&verts[0], ScreenY1);
    RwIm2DVertexSetScreenY(&verts[1], ScreenY2);
    RwIm2DVertexSetScreenY(&verts[2], ScreenY3);

    const float ZBufferVal = GetZVal(ScreenZ);

    RwIm2DVertexSetScreenZ(&verts[0], ZBufferVal);
    RwIm2DVertexSetRecipCameraZ(&verts[0], RecipZ);
    RwIm2DVertexSetScreenZ(&verts[1], ZBufferVal);
    RwIm2DVertexSetRecipCameraZ(&verts[1], RecipZ);
    RwIm2DVertexSetScreenZ(&verts[2], ZBufferVal);
    RwIm2DVertexSetRecipCameraZ(&verts[2], RecipZ);

    RwRGBA col;
    col.red = R * Intensity16 >> 8;
    col.green = G * Intensity16 >> 8;
    col.blue = B * Intensity16 >> 8;
    col.alpha = Alpha;

    RwIm2DVertexSetIntRGBA(&verts[0], col.red, col.green, col.blue, col.alpha);
    RwIm2DVertexSetIntRGBA(&verts[1], col.red, col.green, col.blue, col.alpha);
    RwIm2DVertexSetIntRGBA(&verts[2], col.red, col.green, col.blue, col.alpha);

    RwIm2DRenderPrimitive_BUGFIX(rwPRIMTYPETRILIST, verts, 3);
}

void CSprite::RenderOneXLUSprite_Rotate_Aspect(float ScreenX, float ScreenY, float ScreenZ, float SizeX, float SizeY,
                                               UInt8 R, UInt8 G, UInt8 B, Int16 Intensity16, float RecipZ,
                                               float Rotation, UInt8 Alpha)
{
    RwReal x[4], y[4], u[4], v[4];
    float CosRot, SinRot;
    Int32 Multiplier;

    if (ScreenZ < 2.3f)
    {
        if (ScreenZ < 1.3f)
            return;

        Multiplier = (ScreenZ - 1.3f) * 255.0f;
        R = R * Multiplier >> 8;
        G = G * Multiplier >> 8;
        B = B * Multiplier >> 8;
        Intensity16 = Intensity16 * Multiplier >> 8;
    }

    SinRot = CMaths::Sin(Rotation);
    CosRot = CMaths::Cos(Rotation);

    x[0] = (-CosRot - SinRot) * SizeX + ScreenX;
    x[1] = (SinRot - CosRot) * SizeX + ScreenX;
    x[2] = (CosRot - SinRot) * SizeX + ScreenX;
    x[3] = (SinRot + CosRot) * SizeX + ScreenX;

    y[0] = (SinRot - CosRot) * SizeY + ScreenY;
    y[1] = (SinRot + CosRot) * SizeY + ScreenY;
    y[2] = (-CosRot - SinRot) * SizeY + ScreenY;
    y[3] = (CosRot - SinRot) * SizeY + ScreenY;

    u[0] = 0.0f;
    u[1] = 0.0f;
    u[2] = 1.0f;
    u[3] = 1.0f;
    v[0] = 0.0f;
    v[1] = 1.0f;
    v[2] = 0.0f;
    v[3] = 1.0f;

    if (x[0] < 0.0f && x[1] < 0.0f && x[2] < 0.0f && x[3] < 0.0f)
        return;
    if (y[0] < 0.0f && y[1] < 0.0f && y[2] < 0.0f && y[3] < 0.0f)
        return;
    if (x[0] > RsGlobal.screenWidth && x[1] > RsGlobal.screenWidth && x[2] > RsGlobal.screenWidth &&
        x[3] > RsGlobal.screenWidth)
        return;
    if (y[0] > RsGlobal.screenHeight && y[1] > RsGlobal.screenHeight && y[2] > RsGlobal.screenHeight &&
        y[3] > RsGlobal.screenHeight)
        return;

    RwIm2DVertexSetScreenX(&verts[0], x[0]);
    RwIm2DVertexSetScreenX(&verts[1], x[1]);
    RwIm2DVertexSetScreenX(&verts[2], x[2]);
    RwIm2DVertexSetScreenX(&verts[3], x[3]);

    RwIm2DVertexSetScreenY(&verts[0], y[0]);
    RwIm2DVertexSetScreenY(&verts[1], y[1]);
    RwIm2DVertexSetScreenY(&verts[2], y[2]);
    RwIm2DVertexSetScreenY(&verts[3], y[3]);

    const float ZBufferVal = GetZVal(ScreenZ);
    RecipZ = 1.0f;

    RwIm2DVertexSetScreenZ(&verts[0], ZBufferVal);
    RwIm2DVertexSetRecipCameraZ(&verts[0], RecipZ);
    RwIm2DVertexSetScreenZ(&verts[1], ZBufferVal);
    RwIm2DVertexSetRecipCameraZ(&verts[1], RecipZ);
    RwIm2DVertexSetScreenZ(&verts[2], ZBufferVal);
    RwIm2DVertexSetRecipCameraZ(&verts[2], RecipZ);
    RwIm2DVertexSetScreenZ(&verts[3], ZBufferVal);
    RwIm2DVertexSetRecipCameraZ(&verts[3], RecipZ);

    RwRGBA col;
    col.red = R * Intensity16 >> 8;
    col.green = G * Intensity16 >> 8;
    col.blue = B * Intensity16 >> 8;
    col.alpha = Alpha;

    RwIm2DVertexSetIntRGBA(&verts[0], col.red, col.green, col.blue, col.alpha);
    RwIm2DVertexSetIntRGBA(&verts[1], col.red, col.green, col.blue, col.alpha);
    RwIm2DVertexSetIntRGBA(&verts[2], col.red, col.green, col.blue, col.alpha);
    RwIm2DVertexSetIntRGBA(&verts[3], col.red, col.green, col.blue, col.alpha);

    RwIm2DVertexSetU(&verts[0], u[0], RecipZ);
    RwIm2DVertexSetV(&verts[0], v[0], RecipZ);
    RwIm2DVertexSetU(&verts[1], u[1], RecipZ);
    RwIm2DVertexSetV(&verts[1], v[1], RecipZ);
    RwIm2DVertexSetU(&verts[2], u[2], RecipZ);
    RwIm2DVertexSetV(&verts[2], v[2], RecipZ);
    RwIm2DVertexSetU(&verts[3], u[3], RecipZ);
    RwIm2DVertexSetV(&verts[3], v[3], RecipZ);

    RwIm2DRenderPrimitive_BUGFIX(rwPRIMTYPETRISTRIP, verts, 4);
}

void CSprite::RenderBufferedOneXLUSprite_Rotate_Dimension(float ScreenX, float ScreenY, float ScreenZ, float SizeX,
                                                          float SizeY, UInt8 R, UInt8 G, UInt8 B, Int16 Intensity16,
                                                          float RecipZ, float Rotation, UInt8 Alpha)
{
    m_bFlushSpriteBufferSwitchZTest = false;

    const float SinRot = CMaths::Sin(Rotation);
    const float CosRot = CMaths::Cos(Rotation);

    RwReal x[4], y[4], u[4], v[4];

    x[0] = ScreenX - CosRot * SizeX - SinRot * SizeY;
    x[1] = ScreenX - CosRot * SizeX + SinRot * SizeY;
    x[2] = ScreenX + CosRot * SizeX + SinRot * SizeY;
    x[3] = ScreenX + CosRot * SizeX - SinRot * SizeY;

    y[0] = ScreenY - CosRot * SizeY + SinRot * SizeX;
    y[1] = ScreenY + CosRot * SizeY + SinRot * SizeX;
    y[2] = ScreenY + CosRot * SizeY - SinRot * SizeX;
    y[3] = ScreenY - CosRot * SizeY - SinRot * SizeX;

    u[0] = 0.0f;
    u[1] = 0.0f;
    u[2] = 1.0f;
    u[3] = 1.0f;
    v[0] = 0.0f;
    v[1] = 1.0f;
    v[2] = 1.0f;
    v[3] = 0.0f;

    if (x[0] < 0.0f && x[1] < 0.0f && x[2] < 0.0f && x[3] < 0.0f)
        return;
    if (y[0] < 0.0f && y[1] < 0.0f && y[2] < 0.0f && y[3] < 0.0f)
        return;
    if (x[0] > RsGlobal.screenWidth && x[1] > RsGlobal.screenWidth && x[2] > RsGlobal.screenWidth &&
        x[3] > RsGlobal.screenWidth)
        return;
    if (y[0] > RsGlobal.screenHeight && y[1] > RsGlobal.screenHeight && y[2] > RsGlobal.screenHeight &&
        y[3] > RsGlobal.screenHeight)
        return;

    RwIm2DVertex *verts = &TempVertexBuffer.m_2d[nSpriteBufferIndex * 4];

    RwIm2DVertexSetScreenX(&verts[0], x[0]);
    RwIm2DVertexSetScreenX(&verts[1], x[1]);
    RwIm2DVertexSetScreenX(&verts[2], x[2]);
    RwIm2DVertexSetScreenX(&verts[3], x[3]);

    RwIm2DVertexSetScreenY(&verts[0], y[0]);
    RwIm2DVertexSetScreenY(&verts[1], y[1]);
    RwIm2DVertexSetScreenY(&verts[2], y[2]);
    RwIm2DVertexSetScreenY(&verts[3], y[3]);

    const float ZBufferVal = GetZVal(ScreenZ);

    RwRGBA col;
    col.red = R * Intensity16 >> 8;
    col.green = G * Intensity16 >> 8;
    col.blue = B * Intensity16 >> 8;
    col.alpha = Alpha;

    for (int32 i = 0; i < 4; i++)
    {
        RwIm2DVertex *pv = &verts[i];

        RwIm2DVertexSetScreenZ(pv, ZBufferVal);
        RwIm2DVertexSetRecipCameraZ(pv, RecipZ);
        RwIm2DVertexSetIntRGBA(pv, col.red, col.green, col.blue, col.alpha);
    }

    RwIm2DVertexSetU(&verts[0], u[0], RecipZ);
    RwIm2DVertexSetV(&verts[0], v[0], RecipZ);
    RwIm2DVertexSetU(&verts[1], u[1], RecipZ);
    RwIm2DVertexSetV(&verts[1], v[1], RecipZ);
    RwIm2DVertexSetU(&verts[2], u[2], RecipZ);
    RwIm2DVertexSetV(&verts[2], v[2], RecipZ);
    RwIm2DVertexSetU(&verts[3], u[3], RecipZ);
    RwIm2DVertexSetV(&verts[3], v[3], RecipZ);

    CSprite2d::AddTrilistIndices(&TempBufferRenderIndexList[nSpriteBufferIndex * 6], nSpriteBufferIndex * 4);

    nSpriteBufferIndex++;

    CheckSpriteBufferLoad();
}

void CSprite::RenderOneXLUSprite_Rotate_Dimension(float ScreenX, float ScreenY, float ScreenZ, float SizeX, float SizeY,
                                                  UInt8 R, UInt8 G, UInt8 B, Int16 Intensity16, float RecipZ,
                                                  float Rotation, UInt8 Alpha)
{
    const float SinRot = CMaths::Sin(Rotation);
    const float CosRot = CMaths::Cos(Rotation);

    RwReal x[4], y[4], u[4], v[4];

    x[0] = ScreenX - CosRot * SizeX - SinRot * SizeY;
    x[1] = ScreenX - CosRot * SizeX + SinRot * SizeY;
    x[2] = ScreenX + CosRot * SizeX + SinRot * SizeY;
    x[3] = ScreenX + CosRot * SizeX - SinRot * SizeY;

    y[0] = ScreenY - CosRot * SizeY + SinRot * SizeX;
    y[1] = ScreenY + CosRot * SizeY + SinRot * SizeX;
    y[2] = ScreenY + CosRot * SizeY - SinRot * SizeX;
    y[3] = ScreenY - CosRot * SizeY - SinRot * SizeX;

    u[0] = 0.0f;
    u[1] = 0.0f;
    u[2] = 1.0f;
    u[3] = 1.0f;
    v[0] = 0.0f;
    v[1] = 1.0f;
    v[2] = 1.0f;
    v[3] = 0.0f;

    if (x[0] < 0.0f && x[1] < 0.0f && x[2] < 0.0f && x[3] < 0.0f)
        return;
    if (y[0] < 0.0f && y[1] < 0.0f && y[2] < 0.0f && y[3] < 0.0f)
        return;
    if (x[0] > RsGlobal.screenWidth && x[1] > RsGlobal.screenWidth && x[2] > RsGlobal.screenWidth &&
        x[3] > RsGlobal.screenWidth)
        return;
    if (y[0] > RsGlobal.screenHeight && y[1] > RsGlobal.screenHeight && y[2] > RsGlobal.screenHeight &&
        y[3] > RsGlobal.screenHeight)
        return;

    RwIm2DVertexSetScreenX(&verts[0], x[0]);
    RwIm2DVertexSetScreenX(&verts[1], x[1]);
    RwIm2DVertexSetScreenX(&verts[2], x[3]);
    RwIm2DVertexSetScreenX(&verts[3], x[2]);

    RwIm2DVertexSetScreenY(&verts[0], y[0]);
    RwIm2DVertexSetScreenY(&verts[1], y[1]);
    RwIm2DVertexSetScreenY(&verts[2], y[3]);
    RwIm2DVertexSetScreenY(&verts[3], y[2]);

    const float ZBufferVal = GetZVal(ScreenZ);

    RwIm2DVertexSetScreenZ(&verts[0], ZBufferVal);
    RwIm2DVertexSetRecipCameraZ(&verts[0], RecipZ);
    RwIm2DVertexSetScreenZ(&verts[1], ZBufferVal);
    RwIm2DVertexSetRecipCameraZ(&verts[1], RecipZ);
    RwIm2DVertexSetScreenZ(&verts[2], ZBufferVal);
    RwIm2DVertexSetRecipCameraZ(&verts[2], RecipZ);
    RwIm2DVertexSetScreenZ(&verts[3], ZBufferVal);
    RwIm2DVertexSetRecipCameraZ(&verts[3], RecipZ);

    RwRGBA col;
    col.red = R * Intensity16 >> 8;
    col.green = G * Intensity16 >> 8;
    col.blue = B * Intensity16 >> 8;
    col.alpha = Alpha;

    RwIm2DVertexSetIntRGBA(&verts[0], col.red, col.green, col.blue, col.alpha);
    RwIm2DVertexSetIntRGBA(&verts[1], col.red, col.green, col.blue, col.alpha);
    RwIm2DVertexSetIntRGBA(&verts[2], col.red, col.green, col.blue, col.alpha);
    RwIm2DVertexSetIntRGBA(&verts[3], col.red, col.green, col.blue, col.alpha);

    RwIm2DVertexSetU(&verts[0], u[0], RecipZ);
    RwIm2DVertexSetV(&verts[0], v[0], RecipZ);
    RwIm2DVertexSetU(&verts[1], u[1], RecipZ);
    RwIm2DVertexSetV(&verts[1], v[1], RecipZ);
    RwIm2DVertexSetU(&verts[2], u[3], RecipZ);
    RwIm2DVertexSetV(&verts[2], v[3], RecipZ);
    RwIm2DVertexSetU(&verts[3], u[2], RecipZ);
    RwIm2DVertexSetV(&verts[3], v[2], RecipZ);

    RwIm2DRenderPrimitive_BUGFIX(rwPRIMTYPETRISTRIP, verts, 4);
}

void CSprite::RenderBufferedOneXLUSprite_Rotate_2Colours(float ScreenX, float ScreenY, float ScreenZ, float SizeX,
                                                         float SizeY, UInt8 R1, UInt8 G1, UInt8 B1, UInt8 R2, UInt8 G2,
                                                         UInt8 B2, float ToColour1X, float ToColour1Y, float RecipZ,
                                                         float Rotation, UInt8 Alpha)
{
    m_bFlushSpriteBufferSwitchZTest = false;

    const float SinRot = CMaths::Sin(Rotation);
    const float CosRot = CMaths::Cos(Rotation);

    RwReal x[4], y[4], u[4], v[4];

    x[0] = (-CosRot - SinRot) * SizeX + ScreenX;
    x[1] = (SinRot - CosRot) * SizeX + ScreenX;
    x[2] = (SinRot + CosRot) * SizeX + ScreenX;
    x[3] = (CosRot - SinRot) * SizeX + ScreenX;

    y[0] = (SinRot - CosRot) * SizeY + ScreenY;
    y[1] = (SinRot + CosRot) * SizeY + ScreenY;
    y[2] = (CosRot - SinRot) * SizeY + ScreenY;
    y[3] = (-CosRot - SinRot) * SizeY + ScreenY;

    u[0] = 0.0f;
    u[1] = 0.0f;
    u[2] = 1.0f;
    u[3] = 1.0f;
    v[0] = 0.0f;
    v[1] = 1.0f;
    v[2] = 1.0f;
    v[3] = 0.0f;

    if (x[0] < 0.0f && x[1] < 0.0f && x[2] < 0.0f && x[3] < 0.0f)
        return;
    if (y[0] < 0.0f && y[1] < 0.0f && y[2] < 0.0f && y[3] < 0.0f)
        return;
    if (x[0] > RsGlobal.screenWidth && x[1] > RsGlobal.screenWidth && x[2] > RsGlobal.screenWidth &&
        x[3] > RsGlobal.screenWidth)
        return;
    if (y[0] > RsGlobal.screenHeight && y[1] > RsGlobal.screenHeight && y[2] > RsGlobal.screenHeight &&
        y[3] > RsGlobal.screenHeight)
        return;

    RwIm2DVertex *verts = &TempVertexBuffer.m_2d[nSpriteBufferIndex * 4];

    RwIm2DVertexSetScreenX(&verts[0], x[0]);
    RwIm2DVertexSetScreenX(&verts[1], x[1]);
    RwIm2DVertexSetScreenX(&verts[2], x[2]);
    RwIm2DVertexSetScreenX(&verts[3], x[3]);

    RwIm2DVertexSetScreenY(&verts[0], y[0]);
    RwIm2DVertexSetScreenY(&verts[1], y[1]);
    RwIm2DVertexSetScreenY(&verts[2], y[2]);
    RwIm2DVertexSetScreenY(&verts[3], y[3]);

    const float ZBufferVal = GetZVal(ScreenZ);

    for (int32 i = 0; i < 4; i++)
    {
        RwIm2DVertex *pv = &verts[i];

        RwIm2DVertexSetScreenZ(pv, ZBufferVal);
        RwIm2DVertexSetRecipCameraZ(pv, RecipZ);
    }

    RwRGBA col;
    col.alpha = Alpha;

    float Colour1 = ((-CosRot - SinRot) * ToColour1X + (SinRot - CosRot) * ToColour1Y) * 0.5f + 0.5f;
    Colour1 = CMaths::Min(CMaths::Max(Colour1, 0.0f), 1.0f);
    float Colour2 = 1.0f - Colour1;
    col.red = (Int32)(Colour1 * R1 + Colour2 * R2);
    col.green = (Int32)(Colour1 * G1 + Colour2 * G2);
    col.blue = (Int32)(Colour1 * B1 + Colour2 * B2);
    RwIm2DVertexSetIntRGBA(&verts[0], col.red, col.green, col.blue, col.alpha);

    Colour1 = ((SinRot - CosRot) * ToColour1X + (SinRot + CosRot) * ToColour1Y) * 0.5f + 0.5f;
    Colour1 = CMaths::Min(CMaths::Max(Colour1, 0.0f), 1.0f);
    Colour2 = 1.0f - Colour1;
    col.red = (Int32)(Colour1 * R1 + Colour2 * R2);
    col.green = (Int32)(Colour1 * G1 + Colour2 * G2);
    col.blue = (Int32)(Colour1 * B1 + Colour2 * B2);
    RwIm2DVertexSetIntRGBA(&verts[1], col.red, col.green, col.blue, col.alpha);

    Colour1 = ((SinRot + CosRot) * ToColour1X + (CosRot - SinRot) * ToColour1Y) * 0.5f + 0.5f;
    Colour1 = CMaths::Min(CMaths::Max(Colour1, 0.0f), 1.0f);
    Colour2 = 1.0f - Colour1;
    col.red = (Int32)(Colour1 * R1 + Colour2 * R2);
    col.green = (Int32)(Colour1 * G1 + Colour2 * G2);
    col.blue = (Int32)(Colour1 * B1 + Colour2 * B2);
    RwIm2DVertexSetIntRGBA(&verts[2], col.red, col.green, col.blue, col.alpha);

    Colour1 = ((CosRot - SinRot) * ToColour1X + (-CosRot - SinRot) * ToColour1Y) * 0.5f + 0.5f;
    Colour1 = CMaths::Min(CMaths::Max(Colour1, 0.0f), 1.0f);
    Colour2 = 1.0f - Colour1;
    col.red = (Int32)(Colour1 * R1 + Colour2 * R2);
    col.green = (Int32)(Colour1 * G1 + Colour2 * G2);
    col.blue = (Int32)(Colour1 * B1 + Colour2 * B2);
    RwIm2DVertexSetIntRGBA(&verts[3], col.red, col.green, col.blue, col.alpha);

    RwIm2DVertexSetU(&verts[0], u[0], RecipZ);
    RwIm2DVertexSetV(&verts[0], v[0], RecipZ);
    RwIm2DVertexSetU(&verts[1], u[1], RecipZ);
    RwIm2DVertexSetV(&verts[1], v[1], RecipZ);
    RwIm2DVertexSetU(&verts[2], u[2], RecipZ);
    RwIm2DVertexSetV(&verts[2], v[2], RecipZ);
    RwIm2DVertexSetU(&verts[3], u[3], RecipZ);
    RwIm2DVertexSetV(&verts[3], v[3], RecipZ);

    CSprite2d::AddTrilistIndices(&TempBufferRenderIndexList[nSpriteBufferIndex * 6], nSpriteBufferIndex * 4);

    nSpriteBufferIndex++;

    CheckSpriteBufferLoad();
}

void CSprite::RenderOneXLUSprite_Rotate_2Colours(float ScreenX, float ScreenY, float ScreenZ, float SizeX, float SizeY,
                                                 UInt8 R1, UInt8 G1, UInt8 B1, UInt8 R2, UInt8 G2, UInt8 B2,
                                                 float ToColour1X, float ToColour1Y, float RecipZ, float Rotation,
                                                 UInt8 Alpha)
{
    const float SinRot = CMaths::Sin(Rotation);
    const float CosRot = CMaths::Cos(Rotation);

    RwReal x[4], y[4], u[4], v[4];

    x[0] = (-CosRot - SinRot) * SizeX + ScreenX;
    x[1] = (SinRot - CosRot) * SizeX + ScreenX;
    x[2] = (SinRot + CosRot) * SizeX + ScreenX;
    x[3] = (CosRot - SinRot) * SizeX + ScreenX;

    y[0] = (SinRot - CosRot) * SizeY + ScreenY;
    y[1] = (SinRot + CosRot) * SizeY + ScreenY;
    y[2] = (CosRot - SinRot) * SizeY + ScreenY;
    y[3] = (-CosRot - SinRot) * SizeY + ScreenY;

    u[0] = 0.0f;
    u[1] = 0.0f;
    u[2] = 1.0f;
    u[3] = 1.0f;
    v[0] = 0.0f;
    v[1] = 1.0f;
    v[2] = 1.0f;
    v[3] = 0.0f;

    if (x[0] < 0.0f && x[1] < 0.0f && x[2] < 0.0f && x[3] < 0.0f)
        return;
    if (y[0] < 0.0f && y[1] < 0.0f && y[2] < 0.0f && y[3] < 0.0f)
        return;
    if (x[0] > RsGlobal.screenWidth && x[1] > RsGlobal.screenWidth && x[2] > RsGlobal.screenWidth &&
        x[3] > RsGlobal.screenWidth)
        return;
    if (y[0] > RsGlobal.screenHeight && y[1] > RsGlobal.screenHeight && y[2] > RsGlobal.screenHeight &&
        y[3] > RsGlobal.screenHeight)
        return;

    RwIm2DVertexSetScreenX(&verts[0], x[0]);
    RwIm2DVertexSetScreenX(&verts[1], x[1]);
    RwIm2DVertexSetScreenX(&verts[2], x[3]);
    RwIm2DVertexSetScreenX(&verts[3], x[2]);

    RwIm2DVertexSetScreenY(&verts[0], y[0]);
    RwIm2DVertexSetScreenY(&verts[1], y[1]);
    RwIm2DVertexSetScreenY(&verts[2], y[3]);
    RwIm2DVertexSetScreenY(&verts[3], y[2]);

    const float ZBufferVal = GetZVal(ScreenZ);

    RwIm2DVertexSetScreenZ(&verts[0], ZBufferVal);
    RwIm2DVertexSetRecipCameraZ(&verts[0], RecipZ);
    RwIm2DVertexSetScreenZ(&verts[1], ZBufferVal);
    RwIm2DVertexSetRecipCameraZ(&verts[1], RecipZ);
    RwIm2DVertexSetScreenZ(&verts[2], ZBufferVal);
    RwIm2DVertexSetRecipCameraZ(&verts[2], RecipZ);
    RwIm2DVertexSetScreenZ(&verts[3], ZBufferVal);
    RwIm2DVertexSetRecipCameraZ(&verts[3], RecipZ);

    RwRGBA col;
    col.alpha = Alpha;

    float Colour1 = ((-CosRot - SinRot) * ToColour1X + (SinRot - CosRot) * ToColour1Y) * 0.5f + 0.5f;
    Colour1 = MIN(MAX(Colour1, 0.0f), 1.0f);
    float Colour2 = 1.0f - Colour1;
    col.red = Colour1 * R1 + Colour2 * R2;
    col.green = Colour1 * G1 + Colour2 * G2;
    col.blue = Colour1 * B1 + Colour2 * B2;
    RwIm2DVertexSetIntRGBA(&verts[0], col.red, col.green, col.blue, col.alpha);

    Colour1 = ((SinRot - CosRot) * ToColour1X + (SinRot + CosRot) * ToColour1Y) * 0.5f + 0.5f;
    Colour1 = MIN(MAX(Colour1, 0.0f), 1.0f);
    Colour2 = 1.0f - Colour1;
    col.red = Colour1 * R1 + Colour2 * R2;
    col.green = Colour1 * G1 + Colour2 * G2;
    col.blue = Colour1 * B1 + Colour2 * B2;
    RwIm2DVertexSetIntRGBA(&verts[1], col.red, col.green, col.blue, col.alpha);

    Colour1 = ((SinRot + CosRot) * ToColour1X + (CosRot - SinRot) * ToColour1Y) * 0.5f + 0.5f;
    Colour1 = MIN(MAX(Colour1, 0.0f), 1.0f);
    Colour2 = 1.0f - Colour1;
    col.red = Colour1 * R1 + Colour2 * R2;
    col.green = Colour1 * G1 + Colour2 * G2;
    col.blue = Colour1 * B1 + Colour2 * B2;
    RwIm2DVertexSetIntRGBA(&verts[3], col.red, col.green, col.blue, col.alpha);

    Colour1 = ((CosRot - SinRot) * ToColour1X + (-CosRot - SinRot) * ToColour1Y) * 0.5f + 0.5f;
    Colour1 = MIN(MAX(Colour1, 0.0f), 1.0f);
    Colour2 = 1.0f - Colour1;
    col.red = Colour1 * R1 + Colour2 * R2;
    col.green = Colour1 * G1 + Colour2 * G2;
    col.blue = Colour1 * B1 + Colour2 * B2;
    RwIm2DVertexSetIntRGBA(&verts[2], col.red, col.green, col.blue, col.alpha);

    RwIm2DVertexSetU(&verts[0], u[0], RecipZ);
    RwIm2DVertexSetV(&verts[0], v[0], RecipZ);
    RwIm2DVertexSetU(&verts[1], u[1], RecipZ);
    RwIm2DVertexSetV(&verts[1], v[1], RecipZ);
    RwIm2DVertexSetU(&verts[2], u[3], RecipZ);
    RwIm2DVertexSetV(&verts[2], v[3], RecipZ);
    RwIm2DVertexSetU(&verts[3], u[2], RecipZ);
    RwIm2DVertexSetV(&verts[3], v[2], RecipZ);

    RwIm2DRenderPrimitive_BUGFIX(rwPRIMTYPETRISTRIP, verts, 4);
}

void CSprite::RenderBufferedOneXLUSprite2D(float ScreenX, float ScreenY, float SizeX, float SizeY,
                                           const RwRGBA &rgbaColor, int16 Intensity16, uint8 Alpha)
{
    m_bFlushSpriteBufferSwitchZTest = true;

    CRGBA color;
    color.red = rgbaColor.red * Intensity16 >> 8;
    color.green = rgbaColor.green * Intensity16 >> 8;
    color.blue = rgbaColor.blue * Intensity16 >> 8;
    color.alpha = Alpha;

    Set4Vertices2D(&TempVertexBuffer.m_2d[nSpriteBufferIndex * 4],
                   CRect(ScreenX - SizeX, ScreenY - SizeY, ScreenX + SizeX, ScreenY + SizeY), color, color, color,
                   color);

    CSprite2d::AddTrilistIndices(&TempBufferRenderIndexList[nSpriteBufferIndex * 6], nSpriteBufferIndex * 4);

    nSpriteBufferIndex++;

    CheckSpriteBufferLoad();
}

void CSprite::RenderOneXLUSprite2D(float ScreenX, float ScreenY, float SizeX, float SizeY, const RwRGBA &rgbaColor,
                                   int16 Intensity16, uint8 Alpha)
{
    CRGBA color;
    color.red = rgbaColor.red * Intensity16 >> 8;
    color.green = rgbaColor.green * Intensity16 >> 8;
    color.blue = rgbaColor.blue * Intensity16 >> 8;
    color.alpha = Alpha;

    Set4Vertices2D(verts, CRect(ScreenX - SizeX, ScreenY - SizeY, ScreenX + SizeX, ScreenY + SizeY), color, color,
                   color, color);

    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)FALSE);

    RwImVertexIndex indices[6] = {0, 1, 2, 0, 2, 3};
    RwIm2DRenderIndexedPrimitive_BUGFIX(rwPRIMTYPETRILIST, verts, 4, indices, 6);

    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
}

void CSprite::RenderBufferedOneXLUSprite2D_Rotate_Dimension(float ScreenX, float ScreenY, float SizeX, float SizeY,
                                                            const RwRGBA &rgbaColor, int16 Intensity16, float Rotation,
                                                            uint8 Alpha)
{
    m_bFlushSpriteBufferSwitchZTest = true;

    const float SinRot = CMaths::Sin(Rotation);
    const float CosRot = CMaths::Cos(Rotation);

    float x1 = ScreenX + CosRot * SizeX - SinRot * SizeY;
    float y1 = ScreenY - CosRot * SizeY - SinRot * SizeX;

    float x2 = ScreenX + CosRot * SizeX + SinRot * SizeY;
    float y2 = ScreenY + CosRot * SizeY - SinRot * SizeX;

    float x3 = ScreenX - CosRot * SizeX - SinRot * SizeY;
    float y3 = ScreenY - CosRot * SizeY + SinRot * SizeX;

    float x4 = ScreenX - CosRot * SizeX + SinRot * SizeY;
    float y4 = ScreenY + CosRot * SizeY + SinRot * SizeX;

    CRGBA color;
    color.red = rgbaColor.red * Intensity16 >> 8;
    color.green = rgbaColor.green * Intensity16 >> 8;
    color.blue = rgbaColor.blue * Intensity16 >> 8;
    color.alpha = Alpha;

    Set4Vertices2D(&TempVertexBuffer.m_2d[nSpriteBufferIndex * 4], x1, y1, x2, y2, x3, y3, x4, y4, color, color, color,
                   color);

    CSprite2d::AddTrilistIndices(&TempBufferRenderIndexList[nSpriteBufferIndex * 6], nSpriteBufferIndex * 4);

    nSpriteBufferIndex++;

    CheckSpriteBufferLoad();
}

void CSprite::RenderOneXLUSprite2D_Rotate_Dimension(float ScreenX, float ScreenY, float SizeX, float SizeY,
                                                    const RwRGBA &rgbaColor, int16 Intensity16, float Rotation,
                                                    uint8 Alpha)
{
    const float SinRot = CMaths::Sin(Rotation);
    const float CosRot = CMaths::Cos(Rotation);

    float x1 = ScreenX + CosRot * SizeX - SinRot * SizeY;
    float y1 = ScreenY - CosRot * SizeY - SinRot * SizeX;

    float x2 = ScreenX + CosRot * SizeX + SinRot * SizeY;
    float y2 = ScreenY + CosRot * SizeY - SinRot * SizeX;

    float x3 = ScreenX - CosRot * SizeX - SinRot * SizeY;
    float y3 = ScreenY - CosRot * SizeY + SinRot * SizeX;

    float x4 = ScreenX - CosRot * SizeX + SinRot * SizeY;
    float y4 = ScreenY + CosRot * SizeY + SinRot * SizeX;

    CRGBA color;
    color.red = rgbaColor.red * Intensity16 >> 8;
    color.green = rgbaColor.green * Intensity16 >> 8;
    color.blue = rgbaColor.blue * Intensity16 >> 8;
    color.alpha = Alpha;

    Set4Vertices2D(verts, x1, y1, x2, y2, x3, y3, x4, y4, color, color, color, color);

    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)FALSE);

    RwImVertexIndex indices[6] = {0, 1, 2, 0, 2, 3};
    RwIm2DRenderIndexedPrimitive_BUGFIX(rwPRIMTYPETRILIST, verts, 4, indices, 6);

    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
}

void CSprite::Set4Vertices2D(RwIm2DVertex *maVertices, const CRect &Rectangle, const CRGBA &TopLeftrgba,
                             const CRGBA &TopRightrgba, const CRGBA &BottomLeftrgba, const CRGBA &BottomRightrgba)
{
    const float fScreenZ = m_f2DNearScreenZ;
    const float fRecipCameraZ = m_fRecipNearClipPlane;

    RwIm2DVertex *pv = maVertices;

    RwIm2DVertexSetScreenX(pv, Rectangle.left);
    RwIm2DVertexSetScreenY(pv, Rectangle.bottom);
    RwIm2DVertexSetScreenZ(pv, fScreenZ);
    RwIm2DVertexSetRecipCameraZ(pv, fRecipCameraZ);
    RwIm2DVertexSetU(pv, 0.0f, fRecipCameraZ);
    RwIm2DVertexSetV(pv, 0.0f, fRecipCameraZ);
    RwIm2DVertexSetIntRGBA(pv, BottomLeftrgba.red, BottomLeftrgba.green, BottomLeftrgba.blue, BottomLeftrgba.alpha);
    pv = &maVertices[1];

    RwIm2DVertexSetScreenX(pv, Rectangle.right);
    RwIm2DVertexSetScreenY(pv, Rectangle.bottom);
    RwIm2DVertexSetScreenZ(pv, fScreenZ);
    RwIm2DVertexSetRecipCameraZ(pv, fRecipCameraZ);
    RwIm2DVertexSetU(pv, 1.0f, fRecipCameraZ);
    RwIm2DVertexSetV(pv, 0.0f, fRecipCameraZ);
    RwIm2DVertexSetIntRGBA(pv, BottomRightrgba.red, BottomRightrgba.green, BottomRightrgba.blue, BottomRightrgba.alpha);
    pv = &maVertices[2];

    RwIm2DVertexSetScreenX(pv, Rectangle.right);
    RwIm2DVertexSetScreenY(pv, Rectangle.top);
    RwIm2DVertexSetScreenZ(pv, fScreenZ);
    RwIm2DVertexSetRecipCameraZ(pv, fRecipCameraZ);
    RwIm2DVertexSetU(pv, 1.0f, fRecipCameraZ);
    RwIm2DVertexSetV(pv, 1.0f, fRecipCameraZ);
    RwIm2DVertexSetIntRGBA(pv, TopRightrgba.red, TopRightrgba.green, TopRightrgba.blue, TopRightrgba.alpha);
    pv = &maVertices[3];

    RwIm2DVertexSetScreenX(pv, Rectangle.left);
    RwIm2DVertexSetScreenY(pv, Rectangle.top);
    RwIm2DVertexSetScreenZ(pv, fScreenZ);
    RwIm2DVertexSetRecipCameraZ(pv, fRecipCameraZ);
    RwIm2DVertexSetU(pv, 0.0f, fRecipCameraZ);
    RwIm2DVertexSetV(pv, 1.0f, fRecipCameraZ);
    RwIm2DVertexSetIntRGBA(pv, TopLeftrgba.red, TopLeftrgba.green, TopLeftrgba.blue, TopLeftrgba.alpha);
}

void CSprite::Set4Vertices2D(RwIm2DVertex *maVertices, float x1, float y1, float x2, float y2, float x3, float y3,
                             float x4, float y4, const CRGBA &TopLeftrgba, const CRGBA &TopRightrgba,
                             const CRGBA &BottomLeftrgba, const CRGBA &BottomRightrgba)
{
    const float fNearScreenZ = m_f2DNearScreenZ;
    const float fRecipCameraZ = m_fRecipNearClipPlane;

    RwIm2DVertex *pv = maVertices;

    RwIm2DVertexSetScreenX(pv, x3);
    RwIm2DVertexSetScreenY(pv, y3);
    RwIm2DVertexSetScreenZ(pv, fNearScreenZ);
    RwIm2DVertexSetRecipCameraZ(pv, fRecipCameraZ);
    RwIm2DVertexSetU(pv, 0.0f, fRecipCameraZ);
    RwIm2DVertexSetV(pv, 0.0f, fRecipCameraZ);
    RwIm2DVertexSetIntRGBA(pv, BottomLeftrgba.red, BottomLeftrgba.green, BottomLeftrgba.blue, BottomLeftrgba.alpha);
    pv = &maVertices[1];

    RwIm2DVertexSetScreenX(pv, x4);
    RwIm2DVertexSetScreenY(pv, y4);
    RwIm2DVertexSetScreenZ(pv, fNearScreenZ);
    RwIm2DVertexSetRecipCameraZ(pv, fRecipCameraZ);
    RwIm2DVertexSetU(pv, 1.0f, fRecipCameraZ);
    RwIm2DVertexSetV(pv, 0.0f, fRecipCameraZ);
    RwIm2DVertexSetIntRGBA(pv, BottomRightrgba.red, BottomRightrgba.green, BottomRightrgba.blue, BottomRightrgba.alpha);
    pv = &maVertices[2];

    RwIm2DVertexSetScreenX(pv, x2);
    RwIm2DVertexSetScreenY(pv, y2);
    RwIm2DVertexSetScreenZ(pv, fNearScreenZ);
    RwIm2DVertexSetRecipCameraZ(pv, fRecipCameraZ);
    RwIm2DVertexSetU(pv, 1.0f, fRecipCameraZ);
    RwIm2DVertexSetV(pv, 1.0f, fRecipCameraZ);
    RwIm2DVertexSetIntRGBA(pv, TopRightrgba.red, TopRightrgba.green, TopRightrgba.blue, TopRightrgba.alpha);
    pv = &maVertices[3];

    RwIm2DVertexSetScreenX(pv, x1);
    RwIm2DVertexSetScreenY(pv, y1);
    RwIm2DVertexSetScreenZ(pv, fNearScreenZ);
    RwIm2DVertexSetRecipCameraZ(pv, fRecipCameraZ);
    RwIm2DVertexSetU(pv, 0.0f, fRecipCameraZ);
    RwIm2DVertexSetV(pv, 1.0f, fRecipCameraZ);
    RwIm2DVertexSetIntRGBA(pv, TopLeftrgba.red, TopLeftrgba.green, TopLeftrgba.blue, TopLeftrgba.alpha);
}
