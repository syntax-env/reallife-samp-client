#include "CustomRoadsignMgr.h"
#include "color.h"
#include "../Maths/Vector.h"
#include "../RwStuff/TxdStore.h"
#include "../../RWMBR/SDK/src/baframe.h"
#include "../../RWMBR/SDK/src/baraster.h"
#include "../../RWMBR/SDK/src/plcore/baimmedi.h"
#include "../../RWMBR/SDK/world/bageomet.h"
#include "../../RWMBR/SDK/world/bamateri.h"
#include <string.h>

RwTexture *CCustomRoadsignMgr::pCharsetTex;

static uint8 *pLockedCharsetRaster;

static bool8 drawPlateTextEE(char *TheText, int32 nNumLetters, RwRaster *pCharsetRaster, uint16 *pPalette1555,
                             RwRaster *pPlateRaster);

bool8 CCustomRoadsignMgr::Initialise()
{
    int32 particleTxdId = CTxdStore::FindTxdSlot("particle");

    CTxdStore::PushCurrentTxd();
    CTxdStore::SetCurrentTxd(particleTxdId, NULL);

    {
        RwTexture *texture = RwTextureRead("roadsignfont", NULL);
#ifdef SAMP_BUILD
        if (texture)
        {
            RwTextureSetFilterMode(texture, rwFILTERNEAREST);
            RwTextureSetAddressing(texture, rwTEXTUREADDRESSCLAMP);
        }
#else
        RwTextureSetFilterMode(texture, rwFILTERNEAREST);
        RwTextureSetAddressing(texture, rwTEXTUREADDRESSCLAMP);
#endif
        pCharsetTex = texture;
    }

    CTxdStore::PopCurrentTxd();

#ifdef SAMP_BUILD
    if (!pCharsetTex)
    {
        pLockedCharsetRaster = NULL;
        return TRUE;
    }
    RwRaster *pCharsetRaster = RwTextureGetRaster(pCharsetTex);
    pLockedCharsetRaster = pCharsetRaster ? RwRasterLock(pCharsetRaster, 0, rwRASTERLOCKREAD) : NULL;
#else
    RwRaster *pCharsetRaster = RwTextureGetRaster(pCharsetTex);

    pLockedCharsetRaster = RwRasterLock(pCharsetRaster, 0, rwRASTERLOCKREAD);
#endif

    return TRUE;
}

void CCustomRoadsignMgr::Shutdown()
{
    if (pCharsetTex)
    {
        RwRaster *pCharsetRaster = RwTextureGetRaster(pCharsetTex);

        if (pLockedCharsetRaster)
        {
            pLockedCharsetRaster = NULL;
            RwRasterUnlock(pCharsetRaster);
        }

        RwTextureDestroy(pCharsetTex);
        pCharsetTex = NULL;
    }
}

bool8 CCustomRoadsignMgr::RenderTest(const CVector &campos)
{
    return TRUE;
}

void CCustomRoadsignMgr::DebugDrawInternalTexture()
{
}

RwTexture *CCustomRoadsignMgr::CreateRoadsignTexture(char *PlateText, int32 numLettersInLine)
{
#ifdef SAMP_BUILD
    if (!pCharsetTex)
        return NULL;
#endif
    RwRaster *plateRaster;
    const uint32 BPP = 32;
    const uint32 flags = rwRASTERTYPETEXTURE | rwRASTERFORMAT8888 | 0x1000;

    plateRaster = RwRasterCreate(numLettersInLine * 8, 16, BPP, flags);
    if (!plateRaster)
        return NULL;

    RwRaster *pCharsetRaster = RwTextureGetRaster(pCharsetTex);
    if (!pCharsetRaster || !drawPlateTextEE(PlateText, numLettersInLine, pCharsetRaster, NULL, plateRaster))
    {
        RwRasterDestroy(plateRaster);
        return NULL;
    }

    RwTexture *pTex = RwTextureCreate(plateRaster);
    if (!pTex)
    {
        RwRasterDestroy(plateRaster);
        return NULL;
    }

    char textName[11] = {0};
    strncpy(textName, PlateText, 10);

    RwTextureSetName(pTex, textName);
    RwTextureSetFilterMode(pTex, rwFILTERLINEAR);

    return pTex;
}

static RpMaterial *SetTextureMatCB(RpMaterial *pMaterial, void *pData)
{
    RwTexture *pNewTexture = (RwTexture *)pData;
    RpMaterialSetTexture(pMaterial, pNewTexture);

    return pMaterial;
}

RpAtomic *CCustomRoadsignMgr::SetupRoadsignAtomic(RpAtomic *pAtomic, char *RoadsignText, int32 nNumLetters)
{
    RpGeometry *pGeometry = RpAtomicGetGeometry(pAtomic);

    RwTexture *pTexture = CreateRoadsignTexture(RoadsignText, nNumLetters);
    if (!pTexture)
        return NULL;

    RpGeometryForAllMaterials(pGeometry, SetTextureMatCB, pTexture);

    return pAtomic;
}

static RpMaterial *SetMaterialAlphaCB(RpMaterial *pMaterial, void *data)
{
    uint32 alpha = (uint32)(u_native)data;
    RwRGBA *matCol = RpMaterialGetColor(pMaterial);

    RwRGBA color = *matCol;
    matCol->alpha = alpha;

    return pMaterial;
}

RpAtomic *CCustomRoadsignMgr::SetAtomicAlpha(RpAtomic *pAtomic, uint8 alpha)
{
    RpGeometry *pGeometry = RpAtomicGetGeometry(pAtomic);

    RpGeometryForAllMaterials(pGeometry, SetMaterialAlphaCB, (void *)(uint32)alpha);

    return pAtomic;
}

RpAtomic *CCustomRoadsignMgr::CreateRoadsignAtomicA(float fRsWidth, float fRsHeight, int32 nNumLines,
                                                    char *RoadsignText1, char *RoadsignText2, char *RoadsignText3,
                                                    char *RoadsignText4, int32 nNumLettersInLine, uint8 nPalID)
{
    RpAtomic *pAtomic;
    RwFrame *pFrame;

    char *pTextsTab[4] = {RoadsignText1, RoadsignText2, RoadsignText3, RoadsignText4};
    RpMaterial *pMaterials[4] = {NULL, NULL, NULL, NULL};
    RpGeometry *pGeometry;

    for (int32 i = 0; i < nNumLines; i++)
    {
        RwTexture *pTexture;
        RpMaterial *pMaterial = RpMaterialCreate();
        if (!pMaterial)
        {
            for (int32 i = 0; i < 4; i++)
            {
                if (pMaterials[i])
                    RpMaterialDestroy(pMaterials[i]);
            }
            return NULL;
        }

        // the text's colour: 1 black, 2 grey, 3 red, anything else white
        CRGBA matColor(255, 255, 255, 255);
        switch (nPalID)
        {
        case 1:
            matColor.red = 0;
            matColor.green = 0;
            matColor.blue = 0;
            break;
        case 2:
            matColor.red = 128;
            matColor.green = 128;
            matColor.blue = 128;
            break;
        case 3:
            matColor.red = 255;
            matColor.green = 0;
            matColor.blue = 0;
            break;
        default:
            matColor.red = 255;
            matColor.green = 255;
            matColor.blue = 255;
            break;
        }

        RpMaterialSetColor(pMaterial, (RwRGBA *)&matColor);

        pTexture = CreateRoadsignTexture(pTextsTab[i], nNumLettersInLine);
        if (!pTexture)
        {
            for (int32 i = 0; i < 4; i++)
            {
                if (pMaterials[i])
                    RpMaterialDestroy(pMaterials[i]);
            }
            return NULL;
        }

        RpMaterialSetTexture(pMaterial, pTexture);
        RwTextureDestroy(pTexture);

        RwSurfaceProperties surfProp;
        surfProp.ambient = 0.3f;
        surfProp.specular = 0.3f;
        surfProp.diffuse = 0.7f;
        RpMaterialSetSurfaceProperties(pMaterial, &surfProp);

        pMaterials[i] = pMaterial;
    }

    const int32 numVerts = nNumLines * 4;
    const int32 numTris = nNumLines * 2;
    pGeometry =
        RpGeometryCreate(numVerts, numTris,
                         rpGEOMETRYPOSITIONS | rpGEOMETRYTEXTURED | rpGEOMETRYPRELIT | rpGEOMETRYMODULATEMATERIALCOLOR);
    if (!pGeometry)
    {
        for (int32 i = 0; i < 4; i++)
        {
            if (pMaterials[i])
                RpMaterialDestroy(pMaterials[i]);
        }
        return NULL;
    }

    RpMorphTarget *pMorphTarget = RpGeometryGetMorphTarget(pGeometry, 0);
    RwV3d *verts = RpMorphTargetGetVertices(pMorphTarget);

    const float SCALE_X = 1.0f;
    const float SCALE_Y = 1.0f;
    const float SCALE_Z = 1.0f;
    CVector vtab[4] = {CVector(0.0f, 0.0f, 0.0f), CVector(1.0f, 0.0f, 0.0f), CVector(1.0f, 1.0f, 0.0f),
                       CVector(0.0f, 1.0f, 0.0f)};

    const float LineHeight = fRsHeight / float(nNumLines);
    const RwV3d scale = {fRsWidth * SCALE_X, LineHeight * 0.95f * SCALE_Y, SCALE_Z};

    for (int32 i = 0; i < nNumLines; i++)
    {
        RwV3d *currVerts = &verts[i * 4];

        currVerts[0].x = vtab[0].x;
        currVerts[0].y = vtab[0].y;
        currVerts[0].z = vtab[0].z;
        currVerts[1].x = vtab[1].x;
        currVerts[1].y = vtab[1].y;
        currVerts[1].z = vtab[1].z;
        currVerts[2].x = vtab[2].x;
        currVerts[2].y = vtab[2].y;
        currVerts[2].z = vtab[2].z;
        currVerts[3].x = vtab[3].x;
        currVerts[3].y = vtab[3].y;
        currVerts[3].z = vtab[3].z;

        currVerts[0].x *= scale.x;
        currVerts[0].y *= scale.y;
        currVerts[1].x *= scale.x;
        currVerts[1].y *= scale.y;
        currVerts[2].x *= scale.x;
        currVerts[2].y *= scale.y;
        currVerts[3].x *= scale.x;
        currVerts[3].y *= scale.y;

        RwV3d trans = {fRsWidth * -0.5f, 0.0f, 0.0f};
        const float TRANS_Y = -0.5f;

        // each line's height on the sign, the lines centred as a block
        switch (nNumLines)
        {
        case 4:
            switch (i)
            {
            case 0:
                trans.y = LineHeight * 1.0f;
                break;
            case 1:
                trans.y = LineHeight * 0.0f;
                break;
            case 2:
                trans.y = LineHeight * -1.0f;
                break;
            case 3:
                trans.y = LineHeight * -2.0f;
                break;
            }
            break;
        case 3:
            switch (i)
            {
            case 0:
                trans.y = LineHeight * 0.5f;
                break;
            case 1:
                trans.y = LineHeight * -0.5f;
                break;
            case 2:
                trans.y = LineHeight * -1.5f;
                break;
            }
            break;
        case 2:
            switch (i)
            {
            case 0:
                trans.y = LineHeight * 0.0f;
                break;
            case 1:
                trans.y = LineHeight * -1.0f;
                break;
            }
            break;
        case 1:
            trans.y = LineHeight * TRANS_Y;
            break;
        }

        RwV3dAdd(&currVerts[0], &trans, &currVerts[0]);
        RwV3dAdd(&currVerts[1], &trans, &currVerts[1]);
        RwV3dAdd(&currVerts[2], &trans, &currVerts[2]);
        RwV3dAdd(&currVerts[3], &trans, &currVerts[3]);
    }

    RwTexCoords *texCoord = RpGeometryGetVertexTexCoords(pGeometry, 1);
    for (int32 i = 0; i < nNumLines; i++)
    {
        RwTexCoords *currTC = &texCoord[i * 4];

        currTC[0].u = 0.0f;
        currTC[0].v = 1.0f;
        currTC[1].u = 1.0f;
        currTC[1].v = 1.0f;
        currTC[2].u = 1.0f;
        currTC[2].v = 0.0f;
        currTC[3].u = 0.0f;
        currTC[3].v = 0.0f;
    }

    RwRGBA *prelitColors = RpGeometryGetPreLightColors(pGeometry);
    for (int32 i = 0; i < nNumLines; i++)
    {
        RwRGBA *currCol = &prelitColors[i * 4];

        currCol[0].red = 255;
        currCol[0].green = 255;
        currCol[0].blue = 255;
        currCol[0].alpha = 255;
        currCol[1].red = 255;
        currCol[1].green = 255;
        currCol[1].blue = 255;
        currCol[1].alpha = 255;
        currCol[2].red = 255;
        currCol[2].green = 255;
        currCol[2].blue = 255;
        currCol[2].alpha = 255;
        currCol[3].red = 255;
        currCol[3].green = 255;
        currCol[3].blue = 255;
        currCol[3].alpha = 255;
    }

    RpTriangle *tlist = RpGeometryGetTriangles(pGeometry);
    for (int32 i = 0; i < nNumLines; i++)
    {
        RpGeometryTriangleSetVertexIndices(pGeometry, &tlist[i * 2], i * 4, i * 4 + 1, i * 4 + 2);
        RpGeometryTriangleSetMaterial(pGeometry, &tlist[i * 2], pMaterials[i]);

        RpGeometryTriangleSetVertexIndices(pGeometry, &tlist[i * 2 + 1], i * 4, i * 4 + 2, i * 4 + 3);
        RpGeometryTriangleSetMaterial(pGeometry, &tlist[i * 2 + 1], pMaterials[i]);

        RpMaterialDestroy(pMaterials[i]);
        pMaterials[i] = NULL;
    }

    RwSphere boundingSphere;
    RpMorphTargetCalcBoundingSphere(pMorphTarget, &boundingSphere);
    RpMorphTargetSetBoundingSphere(pMorphTarget, &boundingSphere);

    RpGeometryUnlock(pGeometry);

    pAtomic = RpAtomicCreate();
    if (!pAtomic)
    {
        for (int32 i = 0; i < 4; i++)
        {
            if (pMaterials[i])
                RpMaterialDestroy(pMaterials[i]);
        }
        RpGeometryDestroy(pGeometry);
        return NULL;
    }

    if (!RpAtomicSetGeometry(pAtomic, pGeometry, 0))
    {
        for (int32 i = 0; i < 4; i++)
        {
            if (pMaterials[i])
                RpMaterialDestroy(pMaterials[i]);
        }
        RpGeometryDestroy(pGeometry);
        RpAtomicDestroy(pAtomic);
        return NULL;
    }

    RpGeometryDestroy(pGeometry);

    rwObjectSetFlags(pAtomic, rpATOMICRENDER);

    pFrame = RwFrameCreate();
    RwFrameSetIdentity(pFrame);
    RpAtomicSetFrame(pAtomic, pFrame);

    return pAtomic;
}

RpAtomic *CCustomRoadsignMgr::CreateRoadsignAtomic(float rsWidth, float rsHeight, int32 nNumLines, char *text1,
                                                   char *text2, char *text3, char *text4, int32 nNumLettersInLine,
                                                   uint8 nPalID)
{
    char dummyLine[16] = " ";

    RpAtomic *pClump;
    RwFrame *clFrame;
    RpAtomic *pAtomic1;

    if (!text1)
        text1 = dummyLine;
    if (!text2)
        text2 = dummyLine;
    if (!text3)
        text3 = dummyLine;
    if (!text4)
        text4 = dummyLine;

    pAtomic1 =
        CreateRoadsignAtomicA(rsWidth, rsHeight, nNumLines, text1, text2, text3, text4, nNumLettersInLine, nPalID);

    return pAtomic1;
}

RpAtomic *CCustomRoadsignMgr::RenderRoadsignAtomic(RpAtomic *pAtomic, const CVector &camPos)
{
    RwFrame *pFrame = RpAtomicGetFrame(pAtomic);
    RwMatrix *pMat = RwFrameGetMatrix(pFrame);
    RwV3d *pAtmPos = RwMatrixGetPos(pMat);

    const CVector vecDist(camPos.x - pAtmPos->x, camPos.y - pAtmPos->y, camPos.z - pAtmPos->z);
    const float distSqr = vecDist.MagnitudeSqr();

    if (distSqr > 250000.0f)
        return pAtomic;

    if (distSqr >= 1600.0f)
    {
        const float ratio = (250000.0f - distSqr) / 248400.0f;
        const uint8 alpha = ratio * 254.0f;
        SetAtomicAlpha(pAtomic, alpha);
    }
    else
    {
        RwRenderStateSet(rwRENDERSTATEALPHATESTFUNCTIONREF, (void *)100);
        SetAtomicAlpha(pAtomic, 255);
    }

    RpAtomicRender(pAtomic);

    return pAtomic;
}

static void getCharPXPY(uint8 letter, int32 *PX, int32 *PY)
{
    int32 px, py;

    switch (letter)
    {
    case '!':
        px = 0;
        py = 0;
        break;
    case '&':
        px = 2;
        py = 0;
        break;
    case '(':
        px = 0;
        py = 1;
        break;
    case ')':
        px = 1;
        py = 1;
        break;
    case '+':
        px = 2;
        py = 1;
        break;
    case '-':
        px = 0;
        py = 2;
        break;
    case '.':
        px = 1;
        py = 2;
        break;
    case '0':
        px = 3;
        py = 2;
        break;
    case '1':
        px = 0;
        py = 3;
        break;
    case '2':
        px = 1;
        py = 3;
        break;
    case '3':
        px = 2;
        py = 3;
        break;
    case '4':
        px = 3;
        py = 3;
        break;
    case '5':
        px = 0;
        py = 4;
        break;
    case '6':
        px = 1;
        py = 4;
        break;
    case '7':
        px = 2;
        py = 4;
        break;
    case '8':
        px = 3;
        py = 4;
        break;
    case '9':
        px = 0;
        py = 5;
        break;
    case ';':
        px = 1;
        py = 5;
        break;
    case ':':
        px = 2;
        py = 5;
        break;
    case '?':
        px = 3;
        py = 5;
        break;
    case 'A':
        px = 0;
        py = 6;
        break;
    case 'B':
        px = 1;
        py = 6;
        break;
    case 'C':
        px = 2;
        py = 6;
        break;
    case 'D':
        px = 3;
        py = 6;
        break;
    case 'E':
        px = 0;
        py = 7;
        break;
    case 'F':
        px = 1;
        py = 7;
        break;
    case 'G':
        px = 2;
        py = 7;
        break;
    case 'H':
        px = 3;
        py = 7;
        break;
    case 'I':
        px = 0;
        py = 8;
        break;
    case 'J':
        px = 1;
        py = 8;
        break;
    case 'K':
        px = 2;
        py = 8;
        break;
    case 'L':
        px = 3;
        py = 8;
        break;
    case 'M':
        px = 0;
        py = 9;
        break;
    case 'N':
        px = 1;
        py = 9;
        break;
    case 'O':
        px = 2;
        py = 9;
        break;
    case 'P':
        px = 3;
        py = 9;
        break;
    case 'Q':
        px = 0;
        py = 10;
        break;
    case 'R':
        px = 1;
        py = 10;
        break;
    case 'S':
        px = 2;
        py = 10;
        break;
    case 'T':
        px = 3;
        py = 10;
        break;
    case 'U':
        px = 0;
        py = 11;
        break;
    case 'V':
        px = 1;
        py = 11;
        break;
    case 'W':
        px = 2;
        py = 11;
        break;
    case 'X':
        px = 3;
        py = 11;
        break;
    case 'Y':
        px = 0;
        py = 12;
        break;
    case 'Z':
        px = 1;
        py = 12;
        break;
    case '[':
        px = 2;
        py = 12;
        break;
    case ']':
        px = 0;
        py = 13;
        break;
    case 'a':
        px = 1;
        py = 13;
        break;
    case 'b':
        px = 2;
        py = 13;
        break;
    case 'c':
        px = 3;
        py = 13;
        break;
    case 'd':
        px = 0;
        py = 14;
        break;
    case 'e':
        px = 1;
        py = 14;
        break;
    case 'f':
        px = 2;
        py = 14;
        break;
    case 'g':
        px = 3;
        py = 14;
        break;
    case 'h':
        px = 0;
        py = 15;
        break;
    case 'i':
        px = 1;
        py = 15;
        break;
    case 'j':
        px = 2;
        py = 15;
        break;
    case 'k':
        px = 3;
        py = 15;
        break;
    case 'l':
        px = 0;
        py = 16;
        break;
    case 'm':
        px = 1;
        py = 16;
        break;
    case 'n':
        px = 2;
        py = 16;
        break;
    case 'o':
        px = 3;
        py = 16;
        break;
    case 'p':
        px = 0;
        py = 17;
        break;
    case 'q':
        px = 1;
        py = 17;
        break;
    case 'r':
        px = 2;
        py = 17;
        break;
    case 's':
        px = 3;
        py = 17;
        break;
    case 't':
        px = 0;
        py = 18;
        break;
    case 'u':
        px = 1;
        py = 18;
        break;
    case 'v':
        px = 2;
        py = 18;
        break;
    case 'w':
        px = 3;
        py = 18;
        break;
    case 'x':
        px = 0;
        py = 19;
        break;
    case 'y':
        px = 1;
        py = 19;
        break;
    case 'z':
        px = 2;
        py = 19;
        break;
    case '<':
        px = 2;
        py = 20;
        break;
    case '>':
        px = 3;
        py = 20;
        break;
    case '^':
        px = 0;
        py = 21;
        break;
    case '~':
        px = 1;
        py = 21;
        break;
    case '%':
        px = 2;
        py = 21;
        break;
    case '#':
        px = 3;
        py = 21;
        break;
    case '$':
        px = 0;
        py = 22;
        break;
    case '*':
        px = 1;
        py = 22;
        break;
    case '@':
        px = 2;
        py = 22;
        break;
    case '|':
        px = 3;
        py = 22;
        break;
    case '{':
        px = 0;
        py = 23;
        break;
    case '}':
        px = 2;
        py = 23;
        break;
    default:
        px = 0;
        py = 26;
        break;
    }

    *PX = px * 32;
    *PY = py * 16 * 128;
}

static bool8 drawPlateTextEE(char *TheText, int32 nNumLetters, RwRaster *pCharsetRaster, uint16 *pPalette1555,
                             RwRaster *pPlateRaster)
{
    uint8 *pDestRaster = RwRasterLock(pPlateRaster, 0, rwRASTERLOCKWRITE | rwRASTERLOCKNOFETCH);
    if (!pDestRaster)
        return FALSE;

    uint8 *pCharset = pLockedCharsetRaster;
    if (!pCharset)
        return FALSE;

    const int32 srcStride = RwRasterGetStride(pCharsetRaster);
    if (!srcStride)
        return FALSE;

    const int32 dstStride = RwRasterGetStride(pPlateRaster);
    if (!dstStride)
        return FALSE;

    for (int32 LETTER = 0; LETTER < nNumLetters; LETTER++)
    {
        int32 PX, PY;
        getCharPXPY(TheText[LETTER], &PX, &PY);

        uint8 *Src = pCharset + PY + PX;
        uint8 *Dst = pDestRaster + LETTER * 32;

        for (int32 j = 0; j < 16; j++)
        {
            uint64 *_src64 = (uint64 *)Src;
            uint64 *_dst64 = (uint64 *)Dst;

            _dst64[0] = _src64[0];
            _dst64[1] = _src64[1];
            _dst64[2] = _src64[2];
            _dst64[3] = _src64[3];

            Src += srcStride;
            Dst += dstStride;
        }
    }

    RwRasterUnlock(pPlateRaster);
    pPlateRaster->privateFlags |= rwRASTERDECALZ;

    return TRUE;
}
