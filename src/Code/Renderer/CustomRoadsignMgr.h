#pragma once

#include "../Core/dma.h"
#include "../../RWMBR/SDK/src/batextur.h"
#include "../../RWMBR/SDK/world/baclump.h"

class CVector;

class CCustomRoadsignMgr
{
    static RwTexture *pCharsetTex;
public:
    CCustomRoadsignMgr();
    ~CCustomRoadsignMgr();
    static bool8 Initialise();
    static void Shutdown();
    static RpAtomic *CreateRoadsignAtomic(float rsWidth, float rsHeight, int32 nNumLines, char *text1, char *text2,
                                          char *text3, char *text4, int32 nNumLettersInLine, uint8 nPalID);
    static RpAtomic *RenderRoadsignAtomic(RpAtomic *pAtomic, const CVector &camPos);
private:
    static RwTexture *CreateRoadsignTexture(char *PlateText, int32 numLettersInLine);
    static RpAtomic *CreateRoadsignAtomicA(float fRsWidth, float fRsHeight, int32 nNumLines, char *RoadsignText1,
                                           char *RoadsignText2, char *RoadsignText3, char *RoadsignText4,
                                           int32 nNumLettersInLine, uint8 nPalID);
    static RpAtomic *SetupRoadsignAtomic(RpAtomic *pAtomic, char *RoadsignText, int32 nNumLetters);
    static RpAtomic *SetAtomicAlpha(RpAtomic *pAtomic, uint8 alpha);
public:
    static bool8 RenderTest(const CVector &campos);
    static void DebugDrawInternalTexture();
};
