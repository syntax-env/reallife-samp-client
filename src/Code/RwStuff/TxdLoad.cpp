#include "../Core/dma.h"
#include "../Core/Directory.h"
#include "../Core/Pad.h"
#include "../Core/Timer.h"
#include "../Core/fileMgr.h"
#include "../FrontEnd/Frontend.h"
#include "../FrontEnd/loadingscreen.h"
#include "../Maths/Rect.h"
#include "../Renderer/color.h"
#include "../Renderer/font.h"
#include "../Renderer/sprite2d.h"
#include "../Text/text.h"
#include "../skeleton/skeleton.h"
#include "../../RWMBR/SDK/os/mbr/ostypes.h"
#include "../../RWMBR/SDK/src/batextur.h"
#include "../../RWMBR/SDK/src/plcore/babinary.h"
#include "../../RWMBR/SDK/src/plcore/balibtyp.h"
#include "../../RWMBR/SDK/src/plcore/bastream.h"

// names ours, not the original's (unconfirmed)
// ConvertingTexturesScreen's layout, on the DEFAULT_HUD_WIDTH x HEIGHT screen scaled to the real one: the progress bar, the panel behind
// the message (its sides and bottom as margins from the screen's edges) and the message
#define CONVERT_BAR_LEFT 200.0f
#define CONVERT_BAR_RIGHT 440.0f
#define CONVERT_BAR_WIDTH 240.0f
#define CONVERT_BAR_TOP 240.0f
#define CONVERT_BAR_BOTTOM 248.0f
#define CONVERT_PANEL_MARGIN_X 120.0f
#define CONVERT_PANEL_TOP 150.0f
#define CONVERT_PANEL_MARGIN_BOTTOM 220.0f
#define CONVERT_TEXT_MARGIN_X 170.0f
#define CONVERT_TEXT_Y 160.0f
#define CONVERT_TEXT_SCALE 0.7
// The entries CreateTxdImageForVideoCard's directory has room for
#define TXD_IMAGE_DIRECTORY_SIZE 5000

// defined elsewhere in the game (no header of theirs is known)
extern uint32 gGameState;
bool DoRWStuffStartOfFrame(Int16 TopRed, Int16 TopGreen, Int16 TopBlue, Int16 BottomRed, Int16 BottomGreen,
                           Int16 BottomBlue, Int16 alpha);
void DoRWStuffEndOfFrame(bool fromIdle);
void LoadingScreen(const char *pMsg, const char *pMsg2, const char *pSplashName);
void DefinedState2d();

typedef struct _rwStreamTexDictionary rwStreamTexDictionary;

struct _rwStreamTexDictionary
{
    RwUInt16 numTextures;  // 0x0
    RwUInt16 deviceId;  // 0x2
};

float texLoadTime;
int32 texNumLoaded;
float rasLoadTime;
int32 rasNumLoaded;
bool AnisoAvailable;

static int32 numberTextures = -1;
static int32 streamPosition;

RwTexture *destroyTexture(RwTexture *pTexture, void *data)
{
    RwTextureDestroy(pTexture);

    return NULL;
}

RwTexture *RwTextureGtaStreamRead(RwStream *stream)
{
    RwUInt32 size, version;
    RwTexture *pTexture;

    if (!RwStreamFindChunk(stream, rwID_TEXTURENATIVE, &size, &version))
    {
        return NULL;
    }

    float t = CTimer::GetCurrentTimeInCycles() / (float)CTimer::GetCyclesPerMillisecond();

    if (!RWSRCGLOBAL(stdFunc[rwSTANDARDNATIVETEXTUREREAD])(stream, &pTexture, size))
    {
        return NULL;
    }

    if (gGameState == 8)
    {
        t = CTimer::GetCurrentTimeInCycles() / (float)CTimer::GetCyclesPerMillisecond() - t;
        texLoadTime = (texLoadTime * texNumLoaded + t) / (texNumLoaded + 1);
        texNumLoaded++;
    }

    if (pTexture == NULL)
    {
        return NULL;
    }

    uint32 texFilterMode = RwTextureGetFilterMode(pTexture);

    if (texFilterMode == rwFILTERNEAREST)
    {
        RwTextureSetFilterMode(pTexture, rwFILTERLINEAR);
    }
    else if (texFilterMode == rwFILTERMIPNEAREST)
    {
        RwTextureSetFilterMode(pTexture, rwFILTERMIPLINEAR);
    }

    return pTexture;
}

RwTexDictionary *RwTexDictionaryGtaStreamRead(RwStream *pStream)
{
    RwUInt32 size, version;

    if (!RwStreamFindChunk(pStream, rwID_STRUCT, &size, &version))
    {
        return NULL;
    }

    {
        rwStreamTexDictionary binTexDict;
        RwTexDictionary *texDict;

        if (RwStreamRead(pStream, &binTexDict, size) != size)
        {
            return NULL;
        }

        texDict = RwTexDictionaryCreate();
        if (!texDict)
        {
            return NULL;
        }

        while (binTexDict.numTextures--)
        {
            RwTexture *pTexture = RwTextureGtaStreamRead(pStream);

            if (!pTexture)
            {
                RwTexDictionaryForAllTextures(texDict, destroyTexture, NULL);
                RwTexDictionaryDestroy(texDict);
                return NULL;
            }

            RwTexDictionaryAddTexture(texDict, pTexture);
        }

        return texDict;
    }
}

RwTexDictionary *RwTexDictionaryGtaStreamRead1(RwStream *pStream)
{
    RwUInt32 size, version;

    numberTextures = 0;

    if (!RwStreamFindChunk(pStream, rwID_STRUCT, &size, &version))
    {
        return NULL;
    }

    {
        rwStreamTexDictionary binTexDict;
        RwTexDictionary *texDict;

        if (RwStreamRead(pStream, &binTexDict, size) != size)
        {
            return NULL;
        }

        texDict = RwTexDictionaryCreate();
        if (!texDict)
        {
            return NULL;
        }

        numberTextures = binTexDict.numTextures / 2;

        while (numberTextures < binTexDict.numTextures)
        {
            RwTexture *pTexture = RwTextureGtaStreamRead(pStream);

            if (!pTexture)
            {
                RwTexDictionaryForAllTextures(texDict, destroyTexture, NULL);
                RwTexDictionaryDestroy(texDict);
                return NULL;
            }

            RwTexDictionaryAddTexture(texDict, pTexture);
            binTexDict.numTextures--;
        }

        numberTextures = binTexDict.numTextures;
        streamPosition = pStream->Type.memory.position;

        return texDict;
    }
}

RwTexDictionary *RwTexDictionaryGtaStreamRead2(RwStream *pStream, RwTexDictionary *texDict)
{
    RwStreamSkip(pStream, streamPosition - pStream->Type.memory.position);

    while (numberTextures--)
    {
        RwTexture *pTexture = RwTextureGtaStreamRead(pStream);

        if (!pTexture)
        {
            RwTexDictionaryForAllTextures(texDict, destroyTexture, NULL);
            RwTexDictionaryDestroy(texDict);
            return NULL;
        }

        RwTexDictionaryAddTexture(texDict, pTexture);
    }

    return texDict;
}

void ReadVideoCardCapsFile(uint32 &regRasterType32, uint32 &regRasterType24, uint32 &regRasterType16,
                           uint32 &regRasterType8)
{
    regRasterType32 = -1;
    regRasterType24 = -1;
    regRasterType16 = -1;
    regRasterType8 = -1;

    u_native fid = CFileMgr::OpenFile("DATA\\CAPS.DAT", "rb");
    if (fid)
    {
        CFileMgr::ReadEndian(fid, &regRasterType32, 1);
        CFileMgr::ReadEndian(fid, &regRasterType24, 1);
        CFileMgr::ReadEndian(fid, &regRasterType16, 1);
        CFileMgr::ReadEndian(fid, &regRasterType8, 1);
        CFileMgr::CloseFile(fid);
    }
}

bool CanVideoCardDoDXT()
{
    return true;
}

bool CheckVideoCardCaps()
{
    return true;
}

void WriteVideoCardCapsFile()
{
}

void ConvertingTexturesScreen(uint32 num, uint32 total, const char *pMsg)
{
    float y = 80.0f;  // DWARF: 80.0f, unused

    if (DoRWStuffStartOfFrame(0, 0, 0, 0, 0, 0, 255) != true)
        return;

    CFont::InitPerFrame();
    DefinedState2d();

    CLoadingScreen::RenderSplash();

    float barSize = (float)num / (float)total;

    CSprite2d::DrawRect(CRect(SCALE_HUD_X(CONVERT_BAR_LEFT), SCALE_HUD_Y(CONVERT_BAR_TOP),
                              SCALE_HUD_X(CONVERT_BAR_RIGHT), SCALE_HUD_Y(CONVERT_BAR_BOTTOM)),
                        CRGBA(64, 64, 64, 255));
    CSprite2d::DrawRect(CRect(SCALE_HUD_X(CONVERT_BAR_LEFT), SCALE_HUD_Y(CONVERT_BAR_TOP),
                              HUD_MULT_X * (CONVERT_BAR_LEFT + barSize * CONVERT_BAR_WIDTH),
                              SCALE_HUD_Y(CONVERT_BAR_BOTTOM)),
                        CRGBA(255, 217, 106, 255));
    CSprite2d::DrawRect(CRect(SCALE_HUD_X(CONVERT_PANEL_MARGIN_X), SCALE_HUD_Y(CONVERT_PANEL_TOP),
                              HUD_RIGHT_X(CONVERT_PANEL_MARGIN_X), HUD_BOTTOM_Y(CONVERT_PANEL_MARGIN_BOTTOM)),
                        CRGBA(50, 50, 50, 210));

    CFont::SetBackground(false, false);
    CFont::SetProportional(true);
    CFont::SetScale(SCALE_HUD_Y(CONVERT_TEXT_SCALE));
    CFont::SetWrapx(HUD_RIGHT_X(CONVERT_TEXT_MARGIN_X));
    CFont::SetOrientation(FO_LEFT);
    CFont::SetColor(CRGBA(255, 217, 106, 255));
    CFont::SetFontStyle(FO_FONT_STYLE_STANDARD);

    CFont::PrintString(SCALE_HUD_X(CONVERT_TEXT_MARGIN_X), SCALE_HUD_Y(CONVERT_TEXT_Y), TheText.Get(pMsg));

    CFont::RenderFontBuffer();
    DoRWStuffEndOfFrame(false);
}

void DealWithTxdWriteError(uint32 num, uint32 total, const char *pError)
{
    while (!RsGlobal.quit)
    {
        ConvertingTexturesScreen(num, total, pError);
        CPad::UpdatePads();

        if (CPad::GetPad(0)->GetEscapeJustDown())
            break;
    }

    RsGlobal.quit = FALSE;
    LoadingScreen(NULL, NULL, NULL);
    RsGlobal.quit = TRUE;
}

bool CreateTxdImageForVideoCard()
{
    char filename[64];
    int32 i;
    char *pZero;
    CDirectory *pDirectory = new CDirectory(TXD_IMAGE_DIRECTORY_SIZE);
    CDirectory::DirectoryInfo dirInfo;

    return true;
}
