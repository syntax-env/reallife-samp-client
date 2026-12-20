#include "CustomCarPlateMgr.h"
#include "weather.h"
#include "../Core/FileLoader.h"
#include "../Core/General.h"
#include "../Core/fileMgr.h"
#include "../RwStuff/TxdStore.h"
#include "../../RWMBR/SDK/src/baraster.h"
#include "../../RWMBR/SDK/world/bageomet.h"
#include <string.h>
#include <stdlib.h>

// defined in handy.cpp
bool8 RpGeometryReplaceOldMaterialWithNewMaterial(RpGeometry *pGeometry, RpMaterial *pOldMaterial,
                                                  RpMaterial *pNewMaterial);

RwTexture *CCustomCarPlateMgr::pCharsetTex;
RwTexture *CCustomCarPlateMgr::pPlatebackTexTab[CARPLATEMGR_PLATEDESIGN_NUM];
uint16 *CCustomCarPlateMgr::pPalette1555Tab[CARPLATEMGR_PLATEDESIGN_NUM];

static uint8 *pLockedCharsetRaster;
static uint8 currentCarPlateDesign;
static RpMaterial *pPlateMaterial;

static bool8 drawPlateTextEE(char *TheText, RwRaster *pCharsetRaster, uint16 *pPalette1555, RwRaster *pPlateRaster);

bool8 CCustomCarPlateMgr::Initialise()
{
    int32 particleTxdId = CTxdStore::FindTxdSlot("vehicle");

    CTxdStore::PushCurrentTxd();
    CTxdStore::SetCurrentTxd(particleTxdId, NULL);

    {
        RwTexture *texture = RwTextureRead("platecharset", NULL);
        RwTextureSetFilterMode(texture, rwFILTERNEAREST);
        RwTextureSetAddressing(texture, rwTEXTUREADDRESSCLAMP);
        pCharsetTex = texture;

        texture = RwTextureRead("plateback1", NULL);
        RwTextureSetFilterMode(texture, rwFILTERLINEAR);
        RwTextureSetAddressing(texture, rwTEXTUREADDRESSCLAMP);
        pPlatebackTexTab[CARPLATE_DESIGN_SF] = texture;

        texture = RwTextureRead("plateback2", NULL);
        RwTextureSetFilterMode(texture, rwFILTERLINEAR);
        RwTextureSetAddressing(texture, rwTEXTUREADDRESSCLAMP);
        pPlatebackTexTab[CARPLATE_DESIGN_VEGAS] = texture;

        texture = RwTextureRead("plateback3", NULL);
        RwTextureSetFilterMode(texture, rwFILTERLINEAR);
        RwTextureSetAddressing(texture, rwTEXTUREADDRESSCLAMP);
        pPlatebackTexTab[CARPLATE_DESIGN_LA] = texture;
    }

    CTxdStore::PopCurrentTxd();

    RwRaster *pCharsetRaster = RwTextureGetRaster(pCharsetTex);

    pLockedCharsetRaster = RwRasterLock(pCharsetRaster, 0, rwRASTERLOCKREAD);

    return pLockedCharsetRaster != NULL;
}

bool8 CCustomCarPlateMgr::GeneratePlateText(char *pDestBuf, int32 maxNumChars)
{
    if (maxNumChars < 4)
        return FALSE;

    pDestBuf[0] = CGeneral::GetRandomNumberInRange('A', 'X');
    pDestBuf[1] = CGeneral::GetRandomNumberInRange('A', 'X');
    pDestBuf[2] = CGeneral::GetRandomNumberInRange('0', '9');
    pDestBuf[3] = CGeneral::GetRandomNumberInRange('0', '9');

    for (int32 index = 4; index < maxNumChars; index += 4)
    {
        pDestBuf[index] = ' ';
        pDestBuf[index + 1] = CGeneral::GetRandomNumberInRange('0', '9');
        pDestBuf[index + 2] = CGeneral::GetRandomNumberInRange('A', 'X');
        pDestBuf[index + 3] = CGeneral::GetRandomNumberInRange('A', 'X');
    }

    return TRUE;
}

void CCustomCarPlateMgr::Shutdown()
{
    if (pCharsetTex)
    {
        RwRaster *pCharsetRaster = RwTextureGetRaster(pCharsetTex);
        RwRasterUnlock(pCharsetRaster);
        pLockedCharsetRaster = NULL;

        RwTextureDestroy(pCharsetTex);
        pCharsetTex = NULL;
    }

    for (int32 i = 0; i < 3; i++)
    {
        if (pPlatebackTexTab[i])
        {
            RwTextureDestroy(pPlatebackTexTab[i]);
            pPlatebackTexTab[i] = NULL;
        }
    }

    int32 vehicleTxdSlot = CTxdStore::FindTxdSlot("vehicle");
    if (vehicleTxdSlot != -1)
        CTxdStore::RemoveTxd(vehicleTxdSlot);
}

static RpMaterial *SetCarPlateMatCB(RpMaterial *pMaterial, void *pData)
{
    char *pText = (char *)pData;

    RwTexture *pTexture = RpMaterialGetTexture(pMaterial);
    if (pTexture)
    {
        char *pName = RwTextureGetName(pTexture);

        if (!strcasecmp("carplate", pName))
        {
            pPlateMaterial = pMaterial;
            CCustomCarPlateMgr::SetupMaterialPlateTexture(pMaterial, pText, currentCarPlateDesign);
        }
        else if (!strcasecmp("carpback", pName))
        {
            CCustomCarPlateMgr::SetupMaterialPlatebackTexture(pMaterial, currentCarPlateDesign);
        }
    }

    return pMaterial;
}

static RpAtomic *SetCustomCarPlateCB(RpAtomic *pAtomic, void *pData)
{
    RpGeometry *pGeom = RpAtomicGetGeometry(pAtomic);
    RpGeometryForAllMaterials(pGeom, SetCarPlateMatCB, pData);

    return pAtomic;
}

RpMaterial *CCustomCarPlateMgr::SetupClump(RpClump *pClump, char *pText, uint8 plateDesign)
{
    currentCarPlateDesign = plateDesign;
    pPlateMaterial = NULL;

    RpClumpForAllAtomics(pClump, SetCustomCarPlateCB, pText);

    return pPlateMaterial;
}

static RpMaterial *SetCarPlateMatAfterUpgradeCB(RpMaterial *pMaterial, void *pData)
{
    RpGeometry *pGeometry = (RpGeometry *)pData;

    RwTexture *pTexture = RpMaterialGetTexture(pMaterial);
    if (pTexture)
    {
        char *pName = RwTextureGetName(pTexture);

        if (!strcasecmp("carplate", pName))
        {
            RpGeometryReplaceOldMaterialWithNewMaterial(pGeometry, pMaterial, pPlateMaterial);
        }
        else if (!strcasecmp("carpback", pName))
        {
            CCustomCarPlateMgr::SetupMaterialPlatebackTexture(pMaterial, currentCarPlateDesign);
        }
    }

    return pMaterial;
}

static RpAtomic *SetCustomCarPlateAfterUpgradeCB(RpAtomic *pAtomic, void *pData)
{
    RpGeometry *pGeom = RpAtomicGetGeometry(pAtomic);
    RpGeometryForAllMaterials(pGeom, SetCarPlateMatAfterUpgradeCB, pGeom);

    return pAtomic;
}

bool8 CCustomCarPlateMgr::SetupClumpAfterVehicleUpgrade(RpClump *pClump, RpMaterial *pCarPlateMaterial,
                                                        uint8 plateDesign)
{
    if (!pCarPlateMaterial)
        return FALSE;

    currentCarPlateDesign = plateDesign;
    pPlateMaterial = pCarPlateMaterial;

    RpClumpForAllAtomics(pClump, SetCustomCarPlateAfterUpgradeCB, NULL);

    return TRUE;
}

RpMaterial *CCustomCarPlateMgr::SetupMaterialPlatebackTexture(RpMaterial *pMaterial, uint8 plateDesign)
{
    if (plateDesign == CARPLATE_DESIGN_DEFAULT)
        plateDesign = GetMapRegionPlateDesign();

    RpMaterialSetTexture(pMaterial, pPlatebackTexTab[plateDesign]);

    return pMaterial;
}

RpMaterial *CCustomCarPlateMgr::SetupMaterialPlateTexture(RpMaterial *pMaterial, char *PlateText, uint8 plateDesign)
{
    if (!pMaterial)
        return NULL;

    RwTexture *newPlateTex = CreatePlateTexture(PlateText, plateDesign);
    if (!newPlateTex)
        return NULL;

    RpMaterialSetTexture(pMaterial, newPlateTex);
    RwTextureDestroy(newPlateTex);

    return pMaterial;
}

uint8 CCustomCarPlateMgr::GetMapRegionPlateDesign()
{
    uint8 plateDesign = CARPLATE_DESIGN_SF;

    switch (CWeather::WeatherRegion)
    {
    case WEATHERREGION_LA:
        return CARPLATE_DESIGN_LA;
    case WEATHERREGION_SF:
        return CARPLATE_DESIGN_SF;
    case WEATHERREGION_VEGAS:
        return CARPLATE_DESIGN_VEGAS;
    case WEATHERREGION_DESERT:
        return CARPLATE_DESIGN_VEGAS;
    }

    return plateDesign;
}

RwTexture *CCustomCarPlateMgr::CreatePlateTexture(char *PlateText, uint8 plateDesign)
{
    RwRaster *plateRaster;
    const uint32 BPP = 32;
    const uint32 flags = rwRASTERTYPETEXTURE | rwRASTERFORMAT8888 | 0x1000;

    plateRaster = RwRasterCreate(64, 16, BPP, flags);
    if (!plateRaster)
        return NULL;

    RwRaster *pCharsetRaster = RwTextureGetRaster(pCharsetTex);
    if (!pCharsetRaster || !drawPlateTextEE(PlateText, pCharsetRaster, pPalette1555Tab[plateDesign], plateRaster))
    {
        RwRasterDestroy(plateRaster);
        return NULL;
    }

    RwTexture *pTex = RwTextureCreate(plateRaster);
    if (!pTex)
        return NULL;

    RwTextureSetName(pTex, PlateText);
    RwTextureSetFilterMode(pTex, rwFILTERNEAREST);

    return pTex;
}

static void getCharPXPY(uint8 letter, int32 *PX, int32 *PY)
{
    int32 px, py;

    switch (letter)
    {
    case 'A':
    case 'a':
        px = 0;
        py = 0;
        break;
    case 'B':
    case 'b':
        px = 1;
        py = 0;
        break;
    case 'C':
    case 'c':
        px = 2;
        py = 0;
        break;
    case 'D':
    case 'd':
        px = 3;
        py = 0;
        break;
    case 'E':
    case 'e':
        px = 0;
        py = 1;
        break;
    case 'F':
    case 'f':
        px = 1;
        py = 1;
        break;
    case 'G':
    case 'g':
        px = 2;
        py = 1;
        break;
    case 'H':
    case 'h':
        px = 3;
        py = 1;
        break;
    case 'I':
    case 'i':
        px = 0;
        py = 2;
        break;
    case 'J':
    case 'j':
        px = 1;
        py = 2;
        break;
    case 'K':
    case 'k':
        px = 2;
        py = 2;
        break;
    case 'L':
    case 'l':
        px = 3;
        py = 2;
        break;
    case 'M':
    case 'm':
        px = 0;
        py = 3;
        break;
    case 'N':
    case 'n':
        px = 1;
        py = 3;
        break;
    case 'O':
    case 'o':
        px = 2;
        py = 3;
        break;
    case 'P':
    case 'p':
        px = 3;
        py = 3;
        break;
    case 'Q':
    case 'q':
        px = 0;
        py = 4;
        break;
    case 'R':
    case 'r':
        px = 1;
        py = 4;
        break;
    case 'S':
    case 's':
        px = 2;
        py = 4;
        break;
    case 'T':
    case 't':
        px = 3;
        py = 4;
        break;
    case 'U':
    case 'u':
        px = 0;
        py = 5;
        break;
    case 'V':
    case 'v':
        px = 1;
        py = 5;
        break;
    case 'W':
    case 'w':
        px = 2;
        py = 5;
        break;
    case 'X':
    case 'x':
        px = 3;
        py = 5;
        break;
    case 'Y':
    case 'y':
        px = 0;
        py = 6;
        break;
    case 'Z':
    case 'z':
        px = 1;
        py = 6;
        break;
    case '0':
        px = 2;
        py = 6;
        break;
    case '1':
        px = 3;
        py = 6;
        break;
    case '2':
        px = 0;
        py = 7;
        break;
    case '3':
        px = 1;
        py = 7;
        break;
    case '4':
        px = 2;
        py = 7;
        break;
    case '5':
        px = 3;
        py = 7;
        break;
    case '6':
        px = 0;
        py = 8;
        break;
    case '7':
        px = 1;
        py = 8;
        break;
    case '8':
        px = 2;
        py = 8;
        break;
    case '9':
        px = 3;
        py = 8;
        break;
    case ' ':
        px = 0;
        py = 9;
        break;
    default:
        px = 0;
        py = 9;
        break;
    }

    *PX = px * 32;
    *PY = py * 16 * 128;
}

bool8 CCustomCarPlateMgr::LoadPlatecharsetDat(const char *pFilename, uint8 *pDstPal, int32 maxNumPalettes,
                                              int32 maxNumPalColors)
{
    CFileMgr::SetDir("DATA");
    u_native fid = CFileMgr::OpenFile(pFilename, "r");
    CFileMgr::SetDir("");

    const uint32 maxDestPalCount = maxNumPalettes * maxNumPalColors;
    uint32 *pDestPal = (uint32 *)pDstPal;
    uint32 pDestPalCount = 0;

    char *pLine;
    uint32 tokenCount;
    int32 lineCount = 0;

    while ((pLine = CFileLoader::LoadLine(fid)) != NULL)
    {
        if (!strcmp(pLine, ";the end"))
            break;

        if (pLine[0] == ';')
            continue;

        char seps[3] = {' ', '\t', '\0'};
        char *token = strtok(pLine, seps);
        RwRGBA rgba;

        tokenCount = 0;
        do
        {
            switch (tokenCount)
            {
            case 0:
            {
                uint16 r = atoi(token);
                rgba.red = r > 255 ? 255 : r;
                break;
            }
            case 1:
            {
                uint16 g = atoi(token);
                rgba.green = g > 255 ? 255 : g;
                break;
            }
            case 2:
            {
                uint16 b = atoi(token);
                rgba.blue = b > 255 ? 255 : b;
                break;
            }
            }

            token = strtok(NULL, seps);
            tokenCount++;
        } while (token);

        if (tokenCount < 3)
            return FALSE;

        rgba.alpha = 128;

        const uint32 elem = *(uint32 *)&rgba;
        pDestPal[pDestPalCount++] = elem;
        lineCount++;
    }

    CFileMgr::CloseFile(fid);

    return TRUE;
}

static bool8 drawPlateTextEE(char *TheText, RwRaster *pCharsetRaster, uint16 *pPalette1555, RwRaster *pPlateRaster)
{
    uint8 *pDestRaster = RwRasterLock(pPlateRaster, 0, rwRASTERLOCKWRITE | rwRASTERLOCKNOFETCH);
    if (!pDestRaster)
        return FALSE;

    uint8 *pCharset = pLockedCharsetRaster;
    if (!pCharset)
        return FALSE;

    int32 srcStride = RwRasterGetStride(pCharsetRaster);
    if (!srcStride)
        return FALSE;

    int32 dstStride = RwRasterGetStride(pPlateRaster);
    if (!dstStride)
        return FALSE;

    for (int32 LETTER = 0; LETTER < 8; LETTER++)
    {
        int32 PX, PY;
        getCharPXPY(TheText[LETTER], &PX, &PY);

        uint8 *pSrc = pCharset + PY + PX;
        uint8 *pDst = &pDestRaster[LETTER * 32];

        for (int32 j = 0; j < 16; j++)
        {
            for (int32 k = 0; k < 32; k++)
                pDst[k] = pSrc[k];

            pSrc += srcStride;
            pDst += dstStride;
        }
    }

    RwRasterUnlock(pPlateRaster);
    pPlateRaster->privateFlags |= rwRASTERDECALZ;

    return TRUE;
}
