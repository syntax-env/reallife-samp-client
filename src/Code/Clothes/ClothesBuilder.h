#pragma once

#include "../Core/Endianness.h"
#include "../Core/dma.h"
#include "../../RWMBR/SDK/include/mbr/rpskin.h"
#include "../../RWMBR/SDK/plugin/hanim/rphanim.h"
#include "../../RWMBR/SDK/src/batextur.h"
#include "../../RWMBR/SDK/src/plcore/bacolor.h"
#include "../../RWMBR/SDK/world/baclump.h"
#include "../../RWMBR/SDK/world/bageomet.h"
#include "../../RWMBR/SDK/world/bamateri.h"

class CPedClothesDesc;
class CClothes;

class CClothesBuilder
{
    static const CPedClothesDesc *ms_pOldClothesState;
    static bool ms_ratiosHaveChanged;
    static bool ms_geometryHasChanged;
    static bool ms_textureHasChanged;
    // not in the DWARF (friends never are): CClothes::ConstructPedModel calls CreateSkinnedClump
    friend class CClothes;

public:
    static RwTexture *CopyTexture(RwTexture *pSrc);
private:
    static RpClump *CreateSkinnedClump(RpClump *pBones, RwTexDictionary *pTxd, CPedClothesDesc &clothesDesc,
                                       const CPedClothesDesc *pOldClothesDesc, bool bCutsceneVersion);
    static void ConstructTextures(RwTexDictionary *pTargetTxd, uint32 *pTextureKeys, float normal, float fatness,
                                  float strength);
    static void ConstructGeometryArray(RpGeometry **ppGeometry, uint32 *pModelKeys, float normal, float fatness,
                                       float strength);
    static void PreprocessClothesDesc(CPedClothesDesc &clothesDesc, bool bCutscene);
    static void LoadCdDirectory();
    static void RequestGeometry(int32 index, uint32 key);
    static void StoreBoneArray(RpClump *pClump, int32 num);
    static void ReleaseGeometry(int32 num);
    static RpGeometry *BlendGeometry(RpClump *pClump, const char *pName1, const char *pName2, const char *pName3,
                                     float r1, float r2, float r3);
    static RpGeometry *BlendGeometry(RpClump *pClump, const char *pName1, const char *pName2, float r1, float r2);
    static RpGeometry *CopyGeometry(RpClump *pClump, const char *pName1, const char *pName2);
    static void ConstructGeometryAndSkinArrays(RpHAnimHierarchy *pBoneHier, RpGeometry **ppGeometry,
                                               RwMatrixWeights **ppWeights, uint32 **ppIndices, uint32 numModels,
                                               RpGeometry **pGeometrys, RpMaterial **pMaterials);
    static void DestroySkinArrays(RwMatrixWeights *pWeights, uint32 *pBones);
    static void BuildBoneIndexConversionTable(uint8 *pTable, RpHAnimHierarchy *pSkinHier, int32 index);
    static void PlaceTextureOnTopOfTexture(RwTexture *pDest, RwTexture *pSrc, bool isTattoo);
    static void BlendTextures(RwTexture *pDest, RwTexture *pSrc, float r1, float r2, int32 numColours);
    static void BlendTextures(RwTexture *pDest, RwTexture *pSrc, RwTexture *pSrc2, float r1, float r2, float r3,
                              int32 numColours);
    static void BlendTextures(RwTexture *pDest, RwTexture *pSrc, RwTexture *pSrc2, float r1, float r2, float r3,
                              int32 numColours, RwTexture *pTattoos);
    static void ReducePaletteSize(RwTexture *pTex, int32 size);
    static void InitPaletteOctTree(int32 size);
    static void ShutdownPaletteOctTree();
    static void ReducePaletteOctTree(int32 size);
    static void AddColour(RwRGBA *pRGBA);
    static void FillPalette(RwRGBA *pRGBA);
    static int32 FindNearestColour(RwRGBA *pRGBA);
    static RwTexture *GetClothesTexture(uint32 key, const char *name);
    static RwTexture *PutOnClothes(RwTexture *pDest, RwTexture *source, bool isTattoo);
};
