#include "sprite2d.h"
#include "font.h"
#include "Sprite.h"
#include "../Maths/Maths.h"
#include "../RwStuff/setup.h"
#include "../skeleton/skeleton.h"
#include "../../RWMBR/SDK/src/bacamera.h"
#include "../../RWMBR/SDK/src/baimage.h"
#include "../../RWMBR/SDK/src/baimras.h"
#include "../../RWMBR/SDK/src/baraster.h"
#include "../FrontEnd/Frontend.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

// defined in handy.cpp
RwBool RwIm2DRenderPrimitive_BUGFIX(RwPrimitiveType primType, RwIm2DVertex *vertices, RwInt32 numVertices);
RwBool RwIm2DRenderIndexedPrimitive_BUGFIX(RwPrimitiveType primType, RwIm2DVertex *vertices, RwInt32 numVertices,
                                           RwImVertexIndex *indices, RwInt32 numIndices);
// defined in rtpng.cpp
RwImage *RtPNGImageRead(const RwChar *imageName);

RwIm2DVertex CSprite2d::maVertices[8];
float CSprite2d::RecipNearClip;
float CSprite2d::NearScreenZ;
int32 CSprite2d::nextBufferVertex;
int32 CSprite2d::nextBufferIndex;

CSprite2d::CSprite2d()
{
    mpTexture = NULL;
}

CSprite2d::~CSprite2d()
{
    Delete();
}

void CSprite2d::Delete()
{
    if (mpTexture)
    {
        RwTextureDestroy(mpTexture);
        mpTexture = NULL;
    }
}

void CSprite2d::SetRecipNearClip()
{
}

void CSprite2d::SetTexture(char *pFilename)
{
    Delete();

    if (pFilename)
    {
        const int len = strlen(pFilename);
        if (len >= 4 && !strcmp(pFilename + len - 3, "png"))
        {
            RwChar *path = RsPathnameCreate(pFilename);
            RwImage *pImage = RtPNGImageRead(path);
            RsPathnameDestroy(path);

            int32 w, h, d, f;
            RwImageFindRasterFormat(pImage, rwRASTERTYPETEXTURE, &w, &h, &d, &f);

            RwRaster *pRaster = RwRasterCreate(w, h, d, f);
            RwRasterSetFromImage(pRaster, pImage);

            RwTexture *texture = RwTextureCreate(pRaster);

            if (char *pszTitle = strrchr(pFilename, '/'))
            {
                pszTitle++;
                char szTitleNoExt[32];
                strncpy(szTitleNoExt, pszTitle, strlen(pszTitle) - 4);
                szTitleNoExt[strlen(pszTitle) - 4] = '\0';
                RwTextureSetName(texture, szTitleNoExt);
            }

            RwImageDestroy(pImage);

            mpTexture = texture;
            if (mpTexture)
                RwTextureAddRef(mpTexture);
        }
        else
        {
            mpTexture = RwTextureRead(pFilename, NULL);
        }
    }
}

void CSprite2d::SetTexture(char *pFilename, char *pMaskFilename)
{
    Delete();

    if (pFilename && pMaskFilename)
        mpTexture = RwTextureRead(pFilename, pMaskFilename);
}

RwTexture *CSprite2d::SetAddressingUV(RwTextureAddressMode addressU, RwTextureAddressMode addressV)
{
    if (mpTexture)
    {
        RwTexture *tex1 = RwTextureSetAddressingU(mpTexture, addressU);
        RwTexture *tex2 = RwTextureSetAddressingV(mpTexture, addressV);

        return tex1;
    }

    return NULL;
}

RwTexture *CSprite2d::SetAddressing(RwTextureAddressMode address)
{
    if (!mpTexture)
        return NULL;

    RwTextureSetAddressing(mpTexture, address);

    return mpTexture;
}

void CSprite2d::InitPerFrame()
{
    nextBufferVertex = 0;
    nextBufferIndex = 0;

    RecipNearClip = 1.0f / RwCameraGetNearClipPlane(Scene.camera);
    NearScreenZ = RwIm2DGetNearScreenZ();
}

void CSprite2d::AddToBuffer(const CRect &Rectangle, const CRGBA &rgba, float tu1, float tv1, float tu2, float tv2,
                            float tu3, float tv3, float tu4, float tv4)
{
    SetVertices(&TempVertexBuffer.m_2d[nextBufferVertex], Rectangle, rgba, rgba, rgba, rgba, tu1, tv1, tu2, tv2, tu3,
                tv3, tu4, tv4);
    AddTrilistIndices(&TempBufferRenderIndexList[nextBufferIndex], nextBufferVertex);

    nextBufferIndex += 6;
    nextBufferVertex += 4;

    if (IsVertexBufferFull())
        RenderVertexBuffer();
}

bool CSprite2d::IsVertexBufferEmpty()
{
    return nextBufferVertex == 0;
}

bool CSprite2d::IsVertexBufferFull()
{
    // full when another quad (4 vertices, 6 indices) would not fit
    return nextBufferVertex > TEMPBUFFERVERTSIZE - 4 || nextBufferIndex > TEMPBUFFERINDEXSIZE - 6;
}

void CSprite2d::RenderVertexBuffer()
{
    if (nextBufferVertex > 0)
    {
        RwRenderStateSet(rwRENDERSTATETEXTUREFILTER, (void *)rwFILTERLINEAR);
        RwIm2DRenderIndexedPrimitive_BUGFIX(rwPRIMTYPETRILIST, TempVertexBuffer.m_2d, nextBufferVertex,
                                            TempBufferRenderIndexList, nextBufferIndex);
        nextBufferVertex = 0;
        nextBufferIndex = 0;
    }
}

void CSprite2d::Draw(float x, float y, float Width, float Height, const CRGBA &rgba)
{
    SetVertices(CRect(x, y, x + Width, y + Height), rgba, rgba, rgba, rgba);
    SetRenderState();
    RwIm2DRenderPrimitive_BUGFIX(rwPRIMTYPETRISTRIP, maVertices, 4);
    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, NULL);
}

void CSprite2d::Draw(const CRect &Rectangle, const CRGBA &rgba)
{
    SetVertices(Rectangle, rgba, rgba, rgba, rgba);
    SetRenderState();
    RwIm2DRenderPrimitive_BUGFIX(rwPRIMTYPETRISTRIP, maVertices, 4);
    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, NULL);
}

void CSprite2d::DrawTriangle(float *pFloats, float *pTc, const CRGBA &rgba)
{
    SetVertices(3, pFloats, pTc, rgba);
    SetRenderState();
    RwIm2DRenderPrimitive_BUGFIX(rwPRIMTYPETRISTRIP, maVertices, 3);
    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, NULL);
}

void CSprite2d::DrawWithBilinearOffset(const CRect &Rectangle, const CRGBA &rgba)
{
    RwRaster *pRaster = RwTextureGetRaster(mpTexture);

    SetVertices(Rectangle, rgba, rgba, rgba, rgba);
    OffsetTexCoordForBilinearFiltering(RwRasterGetWidth(pRaster), RwRasterGetHeight(pRaster));
    SetRenderState();
    RwIm2DRenderPrimitive_BUGFIX(rwPRIMTYPETRISTRIP, maVertices, 4);
}

void CSprite2d::Draw(const CRect &Rectangle, const CRGBA &rgba, float tu1, float tv1, float tu2, float tv2, float tu3,
                     float tv3, float tu4, float tv4)
{
    SetVertices(Rectangle, rgba, rgba, rgba, rgba, tu1, tv1, tu2, tv2, tu3, tv3, tu4, tv4);
    SetRenderState();
    RwIm2DRenderPrimitive_BUGFIX(rwPRIMTYPETRISTRIP, maVertices, 4);
    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, NULL);
}

void CSprite2d::Draw(const CRect &Rectangle, const CRGBA &TopLeftrgba, const CRGBA &TopRightrgba,
                     const CRGBA &BottomLeftrgba, const CRGBA &BottomRightrgba)
{
    SetVertices(Rectangle, TopLeftrgba, TopRightrgba, BottomLeftrgba, BottomRightrgba);
    SetRenderState();
    RwIm2DRenderPrimitive_BUGFIX(rwPRIMTYPETRISTRIP, maVertices, 4);
    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, NULL);
}

CVector2D RotatePoint(float fX, float fY, float fRadians)
{
    return CVector2D(fX * cosf(fRadians) - fY * sinf(fRadians), fX * sinf(fRadians) + fY * cosf(fRadians));
}

void CSprite2d::DrawRotated(CRect &rect, float fRadians, const CRGBA &rgba)
{
    DrawRotated(rect.GetCenter(), rect.GetCenter().x - rect.Width() * 0.5f, rect.GetCenter().y - rect.Height() * 0.5f,
                rect.GetCenter().x + rect.Width() * 0.5f, rect.GetCenter().y - rect.Height() * 0.5f,
                rect.GetCenter().x - rect.Width() * 0.5f, rect.GetCenter().y + rect.Height() * 0.5f,
                rect.GetCenter().x + rect.Width() * 0.5f, rect.GetCenter().y + rect.Height() * 0.5f, fRadians, rgba);
}

void CSprite2d::DrawRotated(const CVector2D &vecCenter, float fX1, float fY1, float fX2, float fY2, float fX3,
                            float fY3, float fX4, float fY4, float fRadians, const CRGBA &rgba)
{
    CVector2D vecTopLeft = RotatePoint(fX1 - vecCenter.x, fY1 - vecCenter.y, fRadians) + vecCenter;
    CVector2D vecTopRight = RotatePoint(fX2 - vecCenter.x, fY2 - vecCenter.y, fRadians) + vecCenter;
    CVector2D vecBottomLeft = RotatePoint(fX3 - vecCenter.x, fY3 - vecCenter.y, fRadians) + vecCenter;
    CVector2D vecBottomRight = RotatePoint(fX4 - vecCenter.x, fY4 - vecCenter.y, fRadians) + vecCenter;

    Draw(vecTopLeft.x, vecTopLeft.y, vecTopRight.x, vecTopRight.y, vecBottomLeft.x, vecBottomLeft.y, vecBottomRight.x,
         vecBottomRight.y, rgba);
}

void CSprite2d::Draw(float x1, float y1, float x2, float y2, float x3, float y3, float x4, float y4, const CRGBA &rgba)
{
    SetVertices(x1, y1, x2, y2, x3, y3, x4, y4, rgba, rgba, rgba, rgba);
    SetRenderState();
    RwIm2DRenderPrimitive_BUGFIX(rwPRIMTYPETRISTRIP, maVertices, 4);
    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, NULL);
}

void CSprite2d::Draw2DPolygon(float x1, float y1, float x2, float y2, float x3, float y3, float x4, float y4,
                              const CRGBA &rgba)
{
    SetVertices(x1, y1, x2, y2, x3, y3, x4, y4, rgba, rgba, rgba, rgba);

    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, NULL);
    RwRenderStateSet(rwRENDERSTATESHADEMODE, (void *)rwSHADEMODEFLAT);

    if (rgba.alpha == 255)
        RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)FALSE);
    else
        RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);

    RwIm2DRenderPrimitive_BUGFIX(rwPRIMTYPETRISTRIP, maVertices, 4);
}

void CSprite2d::DrawBarChart(float x, float y, uint16 w, uint8 h, float value, int8 increase, bool8 legend,
                             bool8 border, CRGBA c, CRGBA c2)
{
    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, NULL);
    RwRenderStateSet(rwRENDERSTATESHADEMODE, (void *)rwSHADEMODEFLAT);

    if (value < 0.0f)
        value = 0.0f;

    DrawRect(CRect(x, y, CMaths::Min(x + value / 100.0f * w, x + w), y + h), c);
    DrawRect(CRect(CMaths::Min(x + value / 100.0f * w, x + w), y, x + w, y + h),
             CRGBA(c.red / 2, c.green / 2, c.blue / 2, c.alpha));

    if (increase)
        DrawRect(CRect(CMaths::Max(CMaths::Min(x + value / 100.0f * w, x + w) - increase, x - 1.0f), y,
                       CMaths::Min(x + value / 100.0f * w, x + w), y + h),
                 CRGBA(c2.red, c2.green, c2.blue, c.alpha));

    if (border)
    {
        float fBorderWidth = MAX(HUD_MULT_Y, 1.0f);

        DrawRect(CRect(x, y, x + w, y + fBorderWidth), CRGBA(0, 0, 0, c.alpha));
        DrawRect(CRect(x, y + h, x + w, y + h - fBorderWidth), CRGBA(0, 0, 0, c.alpha));
        DrawRect(CRect(x, y, x + fBorderWidth, y + h), CRGBA(0, 0, 0, c.alpha));
        DrawRect(CRect(x + w, y, x + w - fBorderWidth, y + h), CRGBA(0, 0, 0, c.alpha));
    }

    if (legend)
    {
        GxtChar bufGxt[10];
        char ttext[10];

        sprintf(ttext, "%d%%", (int)value);
        AsciiToGxtChar(ttext, bufGxt);

        CFont::SetWrapx(x);
        CFont::SetRightJustifyWrap(x + w);
        CFont::SetColor(CRGBA(0, 0, 0, c.alpha));
        CFont::SetEdge(0);
        CFont::SetFontStyle(FO_FONT_STYLE_STANDARD);
        CFont::SetScale(h * 0.04f);

        uint16 text_pos = x + value / 100.0f * w;
        if (x + 50.0f > text_pos)
        {
            CFont::SetOrientation(FO_LEFT);
            text_pos += 5;
        }
        else
        {
            CFont::SetOrientation(FO_RIGHT);
        }

        CFont::PrintString(text_pos, y + 2.0f, bufGxt);
    }
}

void CSprite2d::SetVertices(const CRect &Rectangle, const CRGBA &TopLeftrgba, const CRGBA &TopRightrgba,
                            const CRGBA &BottomLeftrgba, const CRGBA &BottomRightrgba)
{
    float fScreenZ = NearScreenZ;
    float fRecipCameraZ = RecipNearClip;

    RwIm2DVertexSetScreenX(&maVertices[0], Rectangle.left);
    RwIm2DVertexSetScreenY(&maVertices[0], Rectangle.bottom);
    RwIm2DVertexSetScreenZ(&maVertices[0], fScreenZ);
    RwIm2DVertexSetRecipCameraZ(&maVertices[0], fRecipCameraZ);
    RwIm2DVertexSetU(&maVertices[0], 0.0009765625f, fRecipCameraZ);
    RwIm2DVertexSetV(&maVertices[0], 0.0009765625f, fRecipCameraZ);
    RwIm2DVertexSetIntRGBA(&maVertices[0], BottomLeftrgba.red, BottomLeftrgba.green, BottomLeftrgba.blue,
                           BottomLeftrgba.alpha);

    RwIm2DVertexSetScreenX(&maVertices[1], Rectangle.right);
    RwIm2DVertexSetScreenY(&maVertices[1], Rectangle.bottom);
    RwIm2DVertexSetScreenZ(&maVertices[1], fScreenZ);
    RwIm2DVertexSetRecipCameraZ(&maVertices[1], fRecipCameraZ);
    RwIm2DVertexSetU(&maVertices[1], 1.0009765625f, fRecipCameraZ);
    RwIm2DVertexSetV(&maVertices[1], 0.0009765625f, fRecipCameraZ);
    RwIm2DVertexSetIntRGBA(&maVertices[1], BottomRightrgba.red, BottomRightrgba.green, BottomRightrgba.blue,
                           BottomRightrgba.alpha);

    RwIm2DVertexSetScreenX(&maVertices[2], Rectangle.left);
    RwIm2DVertexSetScreenY(&maVertices[2], Rectangle.top);
    RwIm2DVertexSetScreenZ(&maVertices[2], fScreenZ);
    RwIm2DVertexSetRecipCameraZ(&maVertices[2], fRecipCameraZ);
    RwIm2DVertexSetU(&maVertices[2], 0.0009765625f, fRecipCameraZ);
    RwIm2DVertexSetV(&maVertices[2], 1.0009765625f, fRecipCameraZ);
    RwIm2DVertexSetIntRGBA(&maVertices[2], TopLeftrgba.red, TopLeftrgba.green, TopLeftrgba.blue, TopLeftrgba.alpha);

    RwIm2DVertexSetScreenX(&maVertices[3], Rectangle.right);
    RwIm2DVertexSetScreenY(&maVertices[3], Rectangle.top);
    RwIm2DVertexSetScreenZ(&maVertices[3], fScreenZ);
    RwIm2DVertexSetRecipCameraZ(&maVertices[3], fRecipCameraZ);
    RwIm2DVertexSetU(&maVertices[3], 1.0009765625f, fRecipCameraZ);
    RwIm2DVertexSetV(&maVertices[3], 1.0009765625f, fRecipCameraZ);
    RwIm2DVertexSetIntRGBA(&maVertices[3], TopRightrgba.red, TopRightrgba.green, TopRightrgba.blue, TopRightrgba.alpha);
}

void CSprite2d::SetVertices(float x1, float y1, float x2, float y2, float x3, float y3, float x4, float y4,
                            const CRGBA &TopLeftrgba, const CRGBA &TopRightrgba, const CRGBA &BottomLeftrgba,
                            const CRGBA &BottomRightrgba)
{
    float fNearScreenZ = NearScreenZ;

    RwIm2DVertexSetScreenX(&maVertices[0], x3);
    RwIm2DVertexSetScreenY(&maVertices[0], y3);
    RwIm2DVertexSetScreenZ(&maVertices[0], fNearScreenZ);
    RwIm2DVertexSetRecipCameraZ(&maVertices[0], RecipNearClip);
    RwIm2DVertexSetU(&maVertices[0], 0.0f, RecipNearClip);
    RwIm2DVertexSetV(&maVertices[0], 0.0f, RecipNearClip);
    RwIm2DVertexSetIntRGBA(&maVertices[0], BottomLeftrgba.red, BottomLeftrgba.green, BottomLeftrgba.blue,
                           BottomLeftrgba.alpha);

    RwIm2DVertexSetScreenX(&maVertices[1], x4);
    RwIm2DVertexSetScreenY(&maVertices[1], y4);
    RwIm2DVertexSetScreenZ(&maVertices[1], fNearScreenZ);
    RwIm2DVertexSetRecipCameraZ(&maVertices[1], RecipNearClip);
    RwIm2DVertexSetU(&maVertices[1], 1.0f, RecipNearClip);
    RwIm2DVertexSetV(&maVertices[1], 0.0f, RecipNearClip);
    RwIm2DVertexSetIntRGBA(&maVertices[1], BottomRightrgba.red, BottomRightrgba.green, BottomRightrgba.blue,
                           BottomRightrgba.alpha);

    RwIm2DVertexSetScreenX(&maVertices[2], x1);
    RwIm2DVertexSetScreenY(&maVertices[2], y1);
    RwIm2DVertexSetScreenZ(&maVertices[2], fNearScreenZ);
    RwIm2DVertexSetRecipCameraZ(&maVertices[2], RecipNearClip);
    RwIm2DVertexSetU(&maVertices[2], 0.0f, RecipNearClip);
    RwIm2DVertexSetV(&maVertices[2], 1.0f, RecipNearClip);
    RwIm2DVertexSetIntRGBA(&maVertices[2], TopLeftrgba.red, TopLeftrgba.green, TopLeftrgba.blue, TopLeftrgba.alpha);

    RwIm2DVertexSetScreenX(&maVertices[3], x2);
    RwIm2DVertexSetScreenY(&maVertices[3], y2);
    RwIm2DVertexSetScreenZ(&maVertices[3], fNearScreenZ);
    RwIm2DVertexSetRecipCameraZ(&maVertices[3], RecipNearClip);
    RwIm2DVertexSetU(&maVertices[3], 1.0f, RecipNearClip);
    RwIm2DVertexSetV(&maVertices[3], 1.0f, RecipNearClip);
    RwIm2DVertexSetIntRGBA(&maVertices[3], TopRightrgba.red, TopRightrgba.green, TopRightrgba.blue, TopRightrgba.alpha);
}

void CSprite2d::SetVertices(const CRect &Rectangle, const CRGBA &TopLeftrgba, const CRGBA &TopRightrgba,
                            const CRGBA &BottomLeftrgba, const CRGBA &BottomRightrgba, float tu1, float tv1, float tu2,
                            float tv2, float tu3, float tv3, float tu4, float tv4)
{
    float fNearScreenZ = NearScreenZ;

    RwIm2DVertexSetScreenX(&maVertices[0], Rectangle.left);
    RwIm2DVertexSetScreenY(&maVertices[0], Rectangle.bottom);
    RwIm2DVertexSetScreenZ(&maVertices[0], fNearScreenZ);
    RwIm2DVertexSetRecipCameraZ(&maVertices[0], RecipNearClip);
    RwIm2DVertexSetU(&maVertices[0], tu1, RecipNearClip);
    RwIm2DVertexSetV(&maVertices[0], tv1, RecipNearClip);
    RwIm2DVertexSetIntRGBA(&maVertices[0], BottomLeftrgba.red, BottomLeftrgba.green, BottomLeftrgba.blue,
                           BottomLeftrgba.alpha);

    RwIm2DVertexSetScreenX(&maVertices[1], Rectangle.right);
    RwIm2DVertexSetScreenY(&maVertices[1], Rectangle.bottom);
    RwIm2DVertexSetScreenZ(&maVertices[1], fNearScreenZ);
    RwIm2DVertexSetRecipCameraZ(&maVertices[1], RecipNearClip);
    RwIm2DVertexSetU(&maVertices[1], tu2, RecipNearClip);
    RwIm2DVertexSetV(&maVertices[1], tv2, RecipNearClip);
    RwIm2DVertexSetIntRGBA(&maVertices[1], BottomRightrgba.red, BottomRightrgba.green, BottomRightrgba.blue,
                           BottomRightrgba.alpha);

    RwIm2DVertexSetScreenX(&maVertices[2], Rectangle.left);
    RwIm2DVertexSetScreenY(&maVertices[2], Rectangle.top);
    RwIm2DVertexSetScreenZ(&maVertices[2], fNearScreenZ);
    RwIm2DVertexSetRecipCameraZ(&maVertices[2], RecipNearClip);
    RwIm2DVertexSetU(&maVertices[2], tu3, RecipNearClip);
    RwIm2DVertexSetV(&maVertices[2], tv3, RecipNearClip);
    RwIm2DVertexSetIntRGBA(&maVertices[2], TopLeftrgba.red, TopLeftrgba.green, TopLeftrgba.blue, TopLeftrgba.alpha);

    RwIm2DVertexSetScreenX(&maVertices[3], Rectangle.right);
    RwIm2DVertexSetScreenY(&maVertices[3], Rectangle.top);
    RwIm2DVertexSetScreenZ(&maVertices[3], fNearScreenZ);
    RwIm2DVertexSetRecipCameraZ(&maVertices[3], RecipNearClip);
    RwIm2DVertexSetU(&maVertices[3], tu4, RecipNearClip);
    RwIm2DVertexSetV(&maVertices[3], tv4, RecipNearClip);
    RwIm2DVertexSetIntRGBA(&maVertices[3], TopRightrgba.red, TopRightrgba.green, TopRightrgba.blue, TopRightrgba.alpha);
}

void CSprite2d::SetVertices(int32 number, float *pVert, float *pTc, const CRGBA &rgba)
{
    float fNearScreenZ = NearScreenZ;

    for (int32 i = 0; i < number; i++)
    {
        RwIm2DVertexSetScreenX(&maVertices[i], pVert[i * 2]);
        RwIm2DVertexSetScreenY(&maVertices[i], pVert[i * 2 + 1]);
        RwIm2DVertexSetScreenZ(&maVertices[i], fNearScreenZ + 1.0f);
        RwIm2DVertexSetRecipCameraZ(&maVertices[i], RecipNearClip);
        RwIm2DVertexSetU(&maVertices[i], pTc[i * 2], RecipNearClip);
        RwIm2DVertexSetV(&maVertices[i], pTc[i * 2 + 1], RecipNearClip);
        RwIm2DVertexSetIntRGBA(&maVertices[i], rgba.red, rgba.green, rgba.blue, rgba.alpha);
    }
}

void CSprite2d::SetVertices(int32 number, float *pVert, CRGBA *pRGBA)
{
    float fNearScreenZ = NearScreenZ;

    for (int32 i = 0; i < number; i++)
    {
        RwIm2DVertexSetScreenX(&maVertices[i], *(pVert + i * 2));
        RwIm2DVertexSetScreenY(&maVertices[i], *(pVert + i * 2 + 1));
        RwIm2DVertexSetScreenZ(&maVertices[i], fNearScreenZ);
        RwIm2DVertexSetRecipCameraZ(&maVertices[i], RecipNearClip);
        RwIm2DVertexSetU(&maVertices[i], 1.0f, RecipNearClip);
        RwIm2DVertexSetV(&maVertices[i], 1.0f, RecipNearClip);
        RwIm2DVertexSetIntRGBA(&maVertices[i], pRGBA[i].red, pRGBA[i].green, pRGBA[i].blue, pRGBA[i].alpha);
    }
}

void CSprite2d::SetMaskVertices(int32 number, float *pVert, float z)
{
    for (int32 i = 0; i < number; i++)
    {
        RwIm2DVertexSetScreenX(&maVertices[i], pVert[i * 2]);
        RwIm2DVertexSetScreenY(&maVertices[i], pVert[i * 2 + 1]);
        RwIm2DVertexSetScreenZ(&maVertices[i], z);
        RwIm2DVertexSetRecipCameraZ(&maVertices[i], RecipNearClip);
        RwIm2DVertexSetIntRGBA(&maVertices[i], 0, 0, 0, 0);
    }
}

void CSprite2d::SetVertices(RwIm2DVertex *pVerts, const CRect &Rectangle, const CRGBA &TopLeftrgba,
                            const CRGBA &TopRightrgba, const CRGBA &BottomLeftrgba, const CRGBA &BottomRightrgba,
                            float tu1, float tv1, float tu2, float tv2, float tu3, float tv3, float tu4, float tv4)
{
    float fNearScreenZ = NearScreenZ;

    RwIm2DVertexSetScreenX(&pVerts[0], Rectangle.left);
    RwIm2DVertexSetScreenY(&pVerts[0], Rectangle.bottom);
    RwIm2DVertexSetScreenZ(&pVerts[0], fNearScreenZ);
    RwIm2DVertexSetRecipCameraZ(&pVerts[0], RecipNearClip);
    RwIm2DVertexSetU(&pVerts[0], tu1, RecipNearClip);
    RwIm2DVertexSetV(&pVerts[0], tv1, RecipNearClip);
    RwIm2DVertexSetIntRGBA(&pVerts[0], BottomLeftrgba.red, BottomLeftrgba.green, BottomLeftrgba.blue,
                           BottomLeftrgba.alpha);

    RwIm2DVertexSetScreenX(&pVerts[1], Rectangle.right);
    RwIm2DVertexSetScreenY(&pVerts[1], Rectangle.bottom);
    RwIm2DVertexSetScreenZ(&pVerts[1], fNearScreenZ);
    RwIm2DVertexSetRecipCameraZ(&pVerts[1], RecipNearClip);
    RwIm2DVertexSetU(&pVerts[1], tu2, RecipNearClip);
    RwIm2DVertexSetV(&pVerts[1], tv2, RecipNearClip);
    RwIm2DVertexSetIntRGBA(&pVerts[1], BottomRightrgba.red, BottomRightrgba.green, BottomRightrgba.blue,
                           BottomRightrgba.alpha);

    RwIm2DVertexSetScreenX(&pVerts[2], Rectangle.right);
    RwIm2DVertexSetScreenY(&pVerts[2], Rectangle.top);
    RwIm2DVertexSetScreenZ(&pVerts[2], fNearScreenZ);
    RwIm2DVertexSetRecipCameraZ(&pVerts[2], RecipNearClip);
    RwIm2DVertexSetU(&pVerts[2], tu4, RecipNearClip);
    RwIm2DVertexSetV(&pVerts[2], tv4, RecipNearClip);
    RwIm2DVertexSetIntRGBA(&pVerts[2], TopRightrgba.red, TopRightrgba.green, TopRightrgba.blue, TopRightrgba.alpha);

    RwIm2DVertexSetScreenX(&pVerts[3], Rectangle.left);
    RwIm2DVertexSetScreenY(&pVerts[3], Rectangle.top);
    RwIm2DVertexSetScreenZ(&pVerts[3], fNearScreenZ);
    RwIm2DVertexSetRecipCameraZ(&pVerts[3], RecipNearClip);
    RwIm2DVertexSetU(&pVerts[3], tu3, RecipNearClip);
    RwIm2DVertexSetV(&pVerts[3], tv3, RecipNearClip);
    RwIm2DVertexSetIntRGBA(&pVerts[3], TopLeftrgba.red, TopLeftrgba.green, TopLeftrgba.blue, TopLeftrgba.alpha);
}

void CSprite2d::SetRenderState()
{
    if (mpTexture == NULL)
        RwRenderStateSet(rwRENDERSTATETEXTURERASTER, NULL);
    else
        RwRenderStateSet(rwRENDERSTATETEXTURERASTER, RwTextureGetRaster(mpTexture));
}

void CSprite2d::DrawRect(const CRect &Rectangle, const CRGBA &rgba)
{
    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, NULL);

    SetVertices(Rectangle, rgba, rgba, rgba, rgba);

    if (rgba.alpha == 255)
        RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)FALSE);
    else
        RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);

    RwIm2DRenderPrimitive_BUGFIX(rwPRIMTYPETRISTRIP, maVertices, 4);

    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)FALSE);
}

void CSprite2d::DrawTxRect(const CRect &Rectangle, const CRGBA &rgba)
{
    SetVertices(Rectangle, rgba, rgba, rgba, rgba);
    RwIm2DRenderPrimitive_BUGFIX(rwPRIMTYPETRISTRIP, maVertices, 4);
}

void CSprite2d::DrawRect(const CRect &Rectangle, const CRGBA &TopLeftrgba, const CRGBA &TopRightrgba,
                         const CRGBA &BottomLeftrgba, const CRGBA &BottomRightrgba)
{
    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, NULL);

    SetVertices(Rectangle, TopLeftrgba, TopRightrgba, BottomLeftrgba, BottomRightrgba);

    if (TopLeftrgba.alpha == 255 && TopRightrgba.alpha == 255 && BottomLeftrgba.alpha == 255 &&
        BottomRightrgba.alpha == 255)
        RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)FALSE);
    else
        RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);

    RwIm2DRenderPrimitive_BUGFIX(rwPRIMTYPETRISTRIP, maVertices, 4);
}

void CSprite2d::DrawRectXLU(const CRect &Rectangle, const CRGBA &TopLeftrgba, const CRGBA &TopRightrgba,
                            const CRGBA &BottomLeftrgba, const CRGBA &BottomRightrgba)
{
    SetVertices(Rectangle, TopLeftrgba, TopRightrgba, BottomLeftrgba, BottomRightrgba);

    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, NULL);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
    RwIm2DRenderPrimitive_BUGFIX(rwPRIMTYPETRISTRIP, maVertices, 4);
}

void CSprite2d::DrawAnyRect(float X1, float Y1, float X2, float Y2, float X3, float Y3, float X4, float Y4,
                            const CRGBA &RGBA1, const CRGBA &RGBA2, const CRGBA &RGBA3, const CRGBA &RGBA4)
{
    SetVertices(X1, Y1, X2, Y2, X3, Y3, X4, Y4, RGBA1, RGBA2, RGBA3, RGBA4);

    if (RGBA1.alpha == 255 && RGBA2.alpha == 255 && RGBA3.alpha == 255 && RGBA4.alpha == 255)
        RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)FALSE);
    else
        RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);

    RwIm2DRenderPrimitive_BUGFIX(rwPRIMTYPETRISTRIP, maVertices, 4);
}

void CSprite2d::DrawCircleAtNearClip(const CVector2D &CenterOfCircle, float Radius, const CRGBA &rgba,
                                     int NumOfSectionsToCircle)
{
    int counter;
    float AngleWeAreAt = 0.0f;
    float NumDegreesEachSection = 0.0f;

    RwIm2DVertexSetScreenX(&maVertices[0], CenterOfCircle.x);
    RwIm2DVertexSetScreenY(&maVertices[0], CenterOfCircle.y);
    RwIm2DVertexSetScreenZ(&maVertices[0], NearScreenZ);
    RwIm2DVertexSetRecipCameraZ(&maVertices[0], RecipNearClip);
    RwIm2DVertexSetU(&maVertices[0], 0.5f, RecipNearClip);
    RwIm2DVertexSetV(&maVertices[0], 0.5f, RecipNearClip);

    // The original stores rhw a second time here (line 953, the store DSE keeps; its load stays on line 948)
    RwIm2DVertexSetRecipCameraZ(&maVertices[0], RecipNearClip);
    RwIm2DVertexSetIntRGBA(&maVertices[0], rgba.red, rgba.green, rgba.blue, rgba.alpha);

    NumDegreesEachSection = 360 / NumOfSectionsToCircle;

    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, NULL);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);

    for (counter = 0; counter < NumOfSectionsToCircle; counter++)
    {
        AngleWeAreAt = counter * NumDegreesEachSection * PI / 180.0f;

        RwIm2DVertexSetScreenX(&maVertices[1], CenterOfCircle.x + CMaths::CosTabel(AngleWeAreAt) * Radius);
        RwIm2DVertexSetScreenY(&maVertices[1], CenterOfCircle.y + CMaths::SinTabel(AngleWeAreAt) * Radius);
        RwIm2DVertexSetScreenZ(&maVertices[1], NearScreenZ);
        RwIm2DVertexSetRecipCameraZ(&maVertices[1], RecipNearClip);
        RwIm2DVertexSetIntRGBA(&maVertices[1], rgba.red, rgba.green, rgba.blue, rgba.alpha);
        RwIm2DVertexSetU(&maVertices[1], (CMaths::CosTabel(AngleWeAreAt) + 1.0f) * 0.5f, RecipNearClip);
        RwIm2DVertexSetV(&maVertices[1], (CMaths::SinTabel(AngleWeAreAt) + 1.0f) * 0.5f, RecipNearClip);

        AngleWeAreAt += NumDegreesEachSection * PI / 180.0f;

        RwIm2DVertexSetScreenX(&maVertices[2], CenterOfCircle.x + CMaths::CosTabel(AngleWeAreAt) * Radius);
        RwIm2DVertexSetScreenY(&maVertices[2], CenterOfCircle.y + CMaths::SinTabel(AngleWeAreAt) * Radius);
        RwIm2DVertexSetScreenZ(&maVertices[2], NearScreenZ);
        RwIm2DVertexSetRecipCameraZ(&maVertices[2], RecipNearClip);
        RwIm2DVertexSetIntRGBA(&maVertices[2], rgba.red, rgba.green, rgba.blue, rgba.alpha);
        RwIm2DVertexSetU(&maVertices[2], (CMaths::CosTabel(AngleWeAreAt) + 1.0f) * 0.5f, RecipNearClip);
        RwIm2DVertexSetV(&maVertices[2], (CMaths::SinTabel(AngleWeAreAt) + 1.0f) * 0.5f, RecipNearClip);

        RwIm2DRenderTriangle(maVertices, 3, 2, 1, 0);
    }
}

void CSprite2d::SetVerticesForSniper(const CRect &Rectangle, const CRGBA &TopLeftrgba, const CRGBA &TopRightrgba,
                                     const CRGBA &BottomLeftrgba, const CRGBA &BottomRightrgba)
{
    float fRecipCameraZ, fScreenZ;

    fScreenZ = NearScreenZ + 1e-6f;
    fRecipCameraZ = RecipNearClip;

    RwIm2DVertexSetScreenX(&maVertices[0], Rectangle.left);
    RwIm2DVertexSetScreenY(&maVertices[0], Rectangle.bottom);
    RwIm2DVertexSetScreenZ(&maVertices[0], fScreenZ);
    RwIm2DVertexSetRecipCameraZ(&maVertices[0], fRecipCameraZ);
    RwIm2DVertexSetU(&maVertices[0], 0.0f, fRecipCameraZ);
    RwIm2DVertexSetV(&maVertices[0], 0.0f, fRecipCameraZ);
    RwIm2DVertexSetIntRGBA(&maVertices[0], BottomLeftrgba.red, BottomLeftrgba.green, BottomLeftrgba.blue,
                           BottomLeftrgba.alpha);

    RwIm2DVertexSetScreenX(&maVertices[1], Rectangle.right);
    RwIm2DVertexSetScreenY(&maVertices[1], Rectangle.bottom);
    RwIm2DVertexSetScreenZ(&maVertices[1], fScreenZ);
    RwIm2DVertexSetRecipCameraZ(&maVertices[1], fRecipCameraZ);
    RwIm2DVertexSetU(&maVertices[1], 1.0f, fRecipCameraZ);
    RwIm2DVertexSetV(&maVertices[1], 0.0f, fRecipCameraZ);
    RwIm2DVertexSetIntRGBA(&maVertices[1], BottomRightrgba.red, BottomRightrgba.green, BottomRightrgba.blue,
                           BottomRightrgba.alpha);

    RwIm2DVertexSetScreenX(&maVertices[2], Rectangle.left);
    RwIm2DVertexSetScreenY(&maVertices[2], Rectangle.top);
    RwIm2DVertexSetScreenZ(&maVertices[2], fScreenZ);
    RwIm2DVertexSetRecipCameraZ(&maVertices[2], fRecipCameraZ);
    RwIm2DVertexSetU(&maVertices[2], 0.0f, fRecipCameraZ);
    RwIm2DVertexSetV(&maVertices[2], 1.0f, fRecipCameraZ);
    RwIm2DVertexSetIntRGBA(&maVertices[2], TopLeftrgba.red, TopLeftrgba.green, TopLeftrgba.blue, TopLeftrgba.alpha);

    RwIm2DVertexSetScreenX(&maVertices[3], Rectangle.right);
    RwIm2DVertexSetScreenY(&maVertices[3], Rectangle.top);
    RwIm2DVertexSetScreenZ(&maVertices[3], fScreenZ);
    RwIm2DVertexSetRecipCameraZ(&maVertices[3], fRecipCameraZ);
    RwIm2DVertexSetU(&maVertices[3], 1.0f, fRecipCameraZ);
    RwIm2DVertexSetV(&maVertices[3], 1.0f, fRecipCameraZ);
    RwIm2DVertexSetIntRGBA(&maVertices[3], TopRightrgba.red, TopRightrgba.green, TopRightrgba.blue, TopRightrgba.alpha);
}

void CSprite2d::OffsetTexCoordForBilinearFiltering(float xsize, float ysize)
{
    for (int32 i = 0; i < 4; i++)
    {
        maVertices[i].s += 1.0f / (xsize * 2.0f);
        maVertices[i].t += 1.0f / (ysize * 2.0f);
    }
}
