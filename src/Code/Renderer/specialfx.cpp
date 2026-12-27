#include "specialfx.h"
#include "PostEffects.h"
#include "../FrontEnd/hud_colour.h"
#include "../FrontEnd/MobileSettings.h"
#include "../Core/Timer.h"
#include "../Core/General.h"
#include "../Vehicles/Vehicle.h"
#include "../Effects/fx.h"
#include "../RwStuff/setup.h"
#include "RealTimeShadow.h"
#include "../skeleton/skeleton.h"
#include "../../RWMBR/SDK/src/bacamera.h"
#include "../RwStuff/lights.h"
#include "../../RWMBR/SDK/gl2toes2/emuinternal.h"
#include "../Core/World.h"
#include "../Core/fileMgr.h"
#include "../Collision/ColStore.h"
#include "../ModelInfo/ModelInfo.h"
#include "../Renderer/Streaming.h"
#include "../RwStuff/VisibilityPlugins.h"
#include "../Core/Camera.h"
#include "Sprite.h"
#include "../Core/TimeCycle.h"
#include "../Core/player.h"
#include "../Peds/PlayerPed.h"
#include "../RwStuff/TxdStore.h"
#include "../Weapons/WeaponInfo.h"
#include "../../RWMBR/SDK/src/batextur.h"
#include "../../RWMBR/SDK/src/pipe/p2/baim3d.h"
#include "../Maths/Maths.h"
#include "../../RWMBR/SDK/src/baframe.h"
#include "../../RWMBR/SDK/src/plcore/baimmedi.h"
#include "../../RWMBR/SDK/world/bageomet.h"
#include "../../RWMBR/SDK/rq/RenderQueue.h"
#include "../Animation/CutsceneMgr.h"
#include "../Core/Renderer.h"
#include "birds.h"
#include "../Collision/ColPoint.h"
#include "font.h"
#include "sprite2d.h"
#include "../Core/Debug.h"
#include "../Text/text.h"
#include <stdio.h>
#include "../RwStuff/handy.h"
#include "../Audio/AudioEngine.h"
#include "../Audio/PC/GameAudioEvents.h"
#include "../Vehicles/WaterLevel.h"
#include "Shadows.h"
#include "zonecull.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../FrontEnd/Frontend.h"

CBulletTrace CBulletTraces::aTraces[MAX_NUM_BULLETTRACES];
CRegisteredMotionBlurStreak CMotionBlurStreaks::aStreaks[MAX_NUM_MOTIONBLUR_STREAKS];
Int32 CBrightLights::NumBrightLights;
CBrightLight CBrightLights::aBrightLights[MAX_NUM_BRIGHTLIGHTS];
Int32 CShinyTexts::NumShinyTexts;
CShinyText CShinyTexts::aShinyTexts[MAX_NUM_SHINYTEXTS];
RpClump *C3dMarkers::m_pRpClumpArray[MARKER3D_NUM];
C3dMarker C3dMarkers::m_aMarkerArray[MAX_NUM_3DMARKERS];
int32 C3dMarkers::NumActiveMarkers;
CRGBA C3dMarkers::m_colDiamond(255, 255, 255, 255);
float C3dMarkers::m_angleDiamond;
bool8 C3dMarkers::IgnoreRenderLimit;
CCheckpoint CCheckpoints::m_aCheckPtArray[MAX_NUM_CHECKPOINTS];
int32 CCheckpoints::NumActiveCPts;
CLightFx CLightFxs::m_aLightFxArray[MAX_NUM_LIGHTFX];
int32 CLightFxs::NumActiveLightFxs;
RwRaster *CLightFxs::backBufferRas;
bool CSpecialFX::bVideoCam;
bool CSpecialFX::bLiftCam;
UInt32 CSpecialFX::SnapShotFrames;
bool CSpecialFX::bSnapShotActive;

static RwIm3DVertex StreakVertices[4];

RwTexture *gpFinishFlagTex;

void LittleTest();
void DefinedState();
// defined in gl2toes2/ImplEnvMap.cpp
void emu_SetRenderingSphere(float *direction, GLboolean with);
void emu_SetCameraPosition(GLfloat *cameraPosition);
void RenderScene(bool setCamPos);

C3dMarkers::user3dMarkers C3dMarkers::ms_user3dMarkers[MAX_NUM_USER_3DMARKERS];
RwRGBA C3dMarkers::m_user3dMarkerColor;

Int32 C3dMarkers::User3dMarkerFindFirstFreeSlot()
{
    for (Int32 i = 0; i < MAX_NUM_USER_3DMARKERS; i++)
    {
        if (!ms_user3dMarkers[i].bActive)
            return i;
    }
    return -1;
}

Int32 C3dMarkers::User3dMarkerSet(float x, float y, float z, Int32 colID)
{
    Int32 n = User3dMarkerFindFirstFreeSlot();
    if (n == -1)
        return -1;

    ms_user3dMarkers[n].pos.x = x;
    ms_user3dMarkers[n].pos.y = y;
    ms_user3dMarkers[n].pos.z = z;

    ms_user3dMarkers[n].r = HudColour.GetRGBA(colID).red;
    ms_user3dMarkers[n].g = HudColour.GetRGBA(colID).green;
    ms_user3dMarkers[n].b = HudColour.GetRGBA(colID).blue;

    ms_user3dMarkers[n].bActive = true;

    return n;
}

void C3dMarkers::User3dMarkerDelete(Int32 n)
{
    if (n < 0 || n >= 5)
        return;

    ms_user3dMarkers[n].bActive = false;
}

void C3dMarkers::User3dMarkerDeleteAll()
{
    for (Int32 i = 0; i < MAX_NUM_USER_3DMARKERS; i++)
        ms_user3dMarkers[i].bActive = false;
}

void C3dMarkers::User3dMarkersDraw()
{
    float fSize = 0.8f;  // DWARF: 0.8f, unused

    bool bRenderStatesWereChanged = false;

    for (Int32 i = 0; i < MAX_NUM_USER_3DMARKERS; i++)
    {
        if (ms_user3dMarkers[i].bActive)
        {
            if (!bRenderStatesWereChanged)
            {
                RwRenderStateGet(rwRENDERSTATECULLMODE, &CPostEffects::ms_imf.cullMode);
                RwRenderStateGet(rwRENDERSTATEZTESTENABLE, &CPostEffects::ms_imf.bZTest);
                RwRenderStateGet(rwRENDERSTATEZWRITEENABLE, &CPostEffects::ms_imf.bZWrite);

                RwRenderStateSet(rwRENDERSTATECULLMODE, (void *)rwCULLMODECULLNONE);
                RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
                RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)FALSE);

                bRenderStatesWereChanged = true;
            }

            RpClump *pClump = m_pRpClumpArray[MARKER3D_CONE];

            RwV3d pos = ms_user3dMarkers[i].pos;
            RwFrame *pFrame = RpClumpGetFrame(pClump);

            pos.z += CMaths::Sin(m_angleDiamond * PI / 180.0f) * 0.25f;

            RwFrameSetIdentity(pFrame);
            RwFrameTranslate(pFrame, &pos, rwCOMBINEREPLACE);

            m_user3dMarkerColor.red = ms_user3dMarkers[i].r;
            m_user3dMarkerColor.green = ms_user3dMarkers[i].g;
            m_user3dMarkerColor.blue = ms_user3dMarkers[i].b;
            m_user3dMarkerColor.alpha = 255;

            RpClumpForAllAtomics(pClump, User3dMarkerAtomicCB, NULL);

            RpClumpRender(pClump);
        }
    }

    if (bRenderStatesWereChanged)
    {
        RwRenderStateSet(rwRENDERSTATECULLMODE, (void *)CPostEffects::ms_imf.cullMode);
        RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)CPostEffects::ms_imf.bZTest);
        RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)CPostEffects::ms_imf.bZWrite);
    }
}

RpAtomic *C3dMarkers::User3dMarkerAtomicCB(RpAtomic *pAtomic, void *pData)
{
    RpGeometry *pGeometry = RpAtomicGetGeometry(pAtomic);

    RpMaterial *pMaterial = RpGeometryGetMaterial(pGeometry, 0);

    RpMaterialSetColor(pMaterial, &m_user3dMarkerColor);

    return NULL;
}

C3dMarkers::directionArrows C3dMarkers::ms_directionArrows[MAX_NUM_DIRECTION_ARROWS];

void C3dMarkers::DirectionArrowsInit()
{
    for (Int32 i = 0; i < MAX_NUM_DIRECTION_ARROWS; i++)
        ms_directionArrows[i].bActive = false;
}

Int32 C3dMarkers::DirectionArrowFindFirstFreeSlot()
{
    for (Int32 i = 0; i < MAX_NUM_DIRECTION_ARROWS; i++)
    {
        if (!ms_directionArrows[i].bActive)
            return i;
    }
    return -1;
}

void C3dMarkers::DirectionArrowSet(CVector pos, float fSize, Int32 r, Int32 g, Int32 b, Int32 a, float normalX,
                                   float normalY, float normalZ)
{
    Int32 n = DirectionArrowFindFirstFreeSlot();
    if (n == -1)
        return;

    ms_directionArrows[n].pos.x = pos.x;
    ms_directionArrows[n].pos.y = pos.y;
    ms_directionArrows[n].pos.z = pos.z + 3.0f;

    ms_directionArrows[n].fSize = fSize;

    ms_directionArrows[n].normal.x = normalX;
    ms_directionArrows[n].normal.y = normalY;
    ms_directionArrows[n].normal.z = normalZ;

    ms_directionArrows[n].r = r;
    ms_directionArrows[n].g = g;
    ms_directionArrows[n].b = b;
    ms_directionArrows[n].a = a;

    ms_directionArrows[n].bActive = true;
}

void C3dMarkers::DirectionArrowsDraw()
{
    bool bRenderStatesWereChanged = false;

    for (Int32 i = 0; i < MAX_NUM_DIRECTION_ARROWS; i++)
    {
        if (ms_directionArrows[i].bActive)
        {
            if (!bRenderStatesWereChanged)
            {
                RwRenderStateGet(rwRENDERSTATECULLMODE, &CPostEffects::ms_imf.cullMode);
                RwRenderStateGet(rwRENDERSTATEZTESTENABLE, &CPostEffects::ms_imf.bZTest);
                RwRenderStateGet(rwRENDERSTATEZWRITEENABLE, &CPostEffects::ms_imf.bZWrite);
                RwRenderStateGet(rwRENDERSTATEVERTEXALPHAENABLE, &CPostEffects::ms_imf.bVertexAlpha);

                RwRenderStateSet(rwRENDERSTATECULLMODE, (void *)rwCULLMODECULLNONE);
                RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
                RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)FALSE);
                RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)FALSE);

                bRenderStatesWereChanged = true;
            }

            RpClump *pClump = m_pRpClumpArray[MARKER3D_CONE];

            RwV3d pos = ms_directionArrows[i].pos;
            RwFrame *pFrame = RpClumpGetFrame(pClump);

            RwFrameSetIdentity(pFrame);
            RwFrameTranslate(pFrame, &pos, rwCOMBINEREPLACE);

            CVector norm;
            norm.x = ms_directionArrows[i].normal.x;
            norm.y = ms_directionArrows[i].normal.y;
            norm.z = ms_directionArrows[i].normal.z;

            CMatrix m_mat(RwFrameGetMatrix(pFrame), false);
            m_mat.UpdateRW();

            CMatrix matrix;
            matrix.Attach(m_mat.m_pRwMat, false);

            CMatrix aMat;
            aMat.SetUnity();

            if (!(norm.x == 0.0f && norm.y == 0.0f && norm.z == 1.0f))
            {
                CVector vec, vec2, z_vec;
                z_vec.x = 0.0f;
                z_vec.y = 0.0f;
                z_vec.z = 1.0f;
                vec = CrossProduct(z_vec, norm);
                vec.Normalise();
                vec2 = CrossProduct(norm, vec);
                vec2.Normalise();

                aMat.xx = vec.x;
                aMat.xy = vec2.x;
                aMat.xz = norm.x;

                aMat.yx = vec.y;
                aMat.yy = vec2.y;
                aMat.yz = norm.y;

                aMat.zx = vec.z;
                aMat.zy = vec2.z;
                aMat.zz = norm.z;
            }

            matrix *= aMat;

            matrix.Scale(ms_directionArrows[i].fSize);

            matrix.UpdateRW();

            RwFrameUpdateObjects(pFrame);

            m_user3dMarkerColor.red = 0;
            m_user3dMarkerColor.green = 0;
            m_user3dMarkerColor.blue = 0;
            m_user3dMarkerColor.alpha = 255;

            RpClumpForAllAtomics(pClump, User3dMarkerAtomicCB, NULL);

            RpClumpRender(pClump);

            RwV3d scale;
            scale.x = 1.2f;
            scale.y = 1.2f;
            scale.z = 1.2f;

            matrix.Scale(0.8f);

            matrix.UpdateRW();
            RwFrameUpdateObjects(pFrame);

            m_user3dMarkerColor.red = ms_directionArrows[i].r;
            m_user3dMarkerColor.green = ms_directionArrows[i].g;
            m_user3dMarkerColor.blue = ms_directionArrows[i].b;
            m_user3dMarkerColor.alpha = ms_directionArrows[i].a;

            RpClumpForAllAtomics(pClump, User3dMarkerAtomicCB, NULL);

            RpClumpRender(pClump);

            ms_directionArrows[i].bActive = false;
        }
    }

    if (bRenderStatesWereChanged)
    {
        RwRenderStateSet(rwRENDERSTATECULLMODE, (void *)CPostEffects::ms_imf.cullMode);
        RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)CPostEffects::ms_imf.bZTest);
        RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)CPostEffects::ms_imf.bZWrite);
        RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)CPostEffects::ms_imf.bVertexAlpha);
    }
}

static RwImVertexIndex StreakIndexList[12];

void CSpecialFX::Init()
{
    CBulletTraces::Init();

    C3dMarkers::User3dMarkerDeleteAll();
    C3dMarkers::DirectionArrowsInit();

    StreakIndexList[0] = 0;
    StreakIndexList[1] = 1;
    StreakIndexList[2] = 2;
    StreakIndexList[3] = 1;
    StreakIndexList[4] = 3;
    StreakIndexList[5] = 2;
    StreakIndexList[6] = 0;
    StreakIndexList[7] = 2;
    StreakIndexList[8] = 1;
    StreakIndexList[9] = 1;
    StreakIndexList[10] = 2;
    StreakIndexList[11] = 3;

    RwIm3DVertexSetU(&StreakVertices[0], 0.0f);
    RwIm3DVertexSetV(&StreakVertices[0], 0.0f);
    RwIm3DVertexSetU(&StreakVertices[1], 1.0f);
    RwIm3DVertexSetV(&StreakVertices[1], 0.0f);
    RwIm3DVertexSetU(&StreakVertices[2], 0.0f);
    RwIm3DVertexSetV(&StreakVertices[2], 0.0f);
    RwIm3DVertexSetU(&StreakVertices[3], 1.0f);
    RwIm3DVertexSetV(&StreakVertices[3], 0.0f);

    CMotionBlurStreaks::Init();
    CBrightLights::Init();
    CShinyTexts::Init();

    C3dMarkers::Init();
    CCheckpoints::Init();

    bVideoCam = false;
    bLiftCam = false;
    SnapShotFrames = 0;
    bSnapShotActive = false;

    CTxdStore::PushCurrentTxd();
    CTxdStore::SetCurrentTxd(CTxdStore::FindTxdSlot("particle"), NULL);

    if (gpFinishFlagTex == NULL)
    {
        // The embedded NUL: arm64 has these 12 bytes in plain .rodata, before traceIndices, not with the strings.
        gpFinishFlagTex = RwTextureRead("finishFlag\0", NULL);
    }
    CTxdStore::PopCurrentTxd();

    CMirrors::Init();
}

void CSpecialFX::Shutdown()
{
    C3dMarkers::Shutdown();

    if (gpFinishFlagTex)
    {
        RwTextureDestroy(gpFinishFlagTex);
        gpFinishFlagTex = NULL;
    }

    CMirrors::ShutDown();
}

void CSpecialFX::AddWeaponStreak(int32 nWeaponType)
{
    static CMatrix MatLTM;

    if (FindPlayerPed(-1) && FindPlayerPed(-1)->m_pWeaponClump)
    {
        RpClump *pWeaponClump = FindPlayerPed(-1)->m_pWeaponClump;

        switch (nWeaponType)
        {
        case WEAPONTYPE_BASEBALLBAT:
        {
            MatLTM = CMatrix(RwFrameGetLTM(RpClumpGetFrame(pWeaponClump)), false);

            CVector TempVec1 = MatLTM * CVector(0.02f, 0.05f, 0.07f);
            CVector TempVec2 = MatLTM * CVector(0.246f, 0.0325f, 0.796f);
            CMotionBlurStreaks::RegisterStreak((u_native)pWeaponClump, 100, 100, 100, 255, TempVec1, TempVec2);
            break;
        }
        case WEAPONTYPE_GOLFCLUB:
        {
            MatLTM = CMatrix(RwFrameGetLTM(RpClumpGetFrame(pWeaponClump)), false);

            CVector TempVec1 = MatLTM * CVector(0.02f, 0.05f, 0.07f);
            CVector TempVec2 = MatLTM * CVector(-0.054f, 0.0325f, 0.796f);
            CMotionBlurStreaks::RegisterStreak((u_native)pWeaponClump, 100, 100, 100, 255, TempVec1, TempVec2);
            break;
        }
        case WEAPONTYPE_KATANA:
        {
            MatLTM = CMatrix(RwFrameGetLTM(RpClumpGetFrame(pWeaponClump)), false);

            CVector TempVec1 = MatLTM * CVector(0.02f, 0.05f, 0.07f);
            CVector TempVec2 = MatLTM * CVector(0.096f, -0.0175f, 1.096f);
            CMotionBlurStreaks::RegisterStreak((u_native)pWeaponClump, 100, 100, 100, 255, TempVec1, TempVec2);
            break;
        }
        }
    }
}

void CSpecialFX::Update()
{
    CMotionBlurStreaks::Update();
    CBulletTraces::Update();
    CCheckpoints::Update();
    C3dMarkers::Update();
}

void CSpecialFX::Render()
{
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
    RwRenderStateSet(rwRENDERSTATECULLMODE, (void *)rwCULLMODECULLNONE);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, NULL);

    CMotionBlurStreaks::Render();

    // the Visuals setting: unconfirmed which value 3 is
    if (MobileSettings::Get(MS_Visuals) == 3)
        CBulletTraces::Render();

    CShinyTexts::Render();

    C3dMarkers::Render();

    CCheckpoints::Render();
}

void CSpecialFX::Render2DFXs()
{
    if (bVideoCam)
    {
        Int32 ScanLine, BarPos;

        CFont::SetScale(SCALE_HUD_Y(1.5f));
        CFont::SetBackground(false, false);
        CFont::SetProportional(true);
        CFont::SetOrientation(FO_LEFT);
        CFont::SetColor(CRGBA(0, 255, 0, 200));
        CFont::SetFontStyle(FO_FONT_STYLE_STANDARD);

        sprintf(gString, "%d", CTimer::m_FrameCounter & 63);
        AsciiToGxtChar(gString, gGxtString);
        CFont::PrintString(RsGlobal.screenWidth * 8 / 10, RsGlobal.screenHeight * 8 / 10, gGxtString);

        for (ScanLine = 0; ScanLine < RsGlobal.screenHeight; ScanLine += 4)
        {
            RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDONE);
            RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDONE);
            CSprite2d::Draw2DPolygon(0.0f, ScanLine, RsGlobal.screenWidth, ScanLine, 0.0f, ScanLine + 1,
                                     RsGlobal.screenWidth, ScanLine + 1, CRGBA(0, 100, 0, 100));

            RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
            RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
            CSprite2d::Draw2DPolygon(0.0f, ScanLine + 2, RsGlobal.screenWidth, ScanLine + 2, 0.0f, ScanLine + 3,
                                     RsGlobal.screenWidth, ScanLine + 3, CRGBA(0, 0, 0, 150));
        }

        BarPos = (CTimer::GetTimeInMilliseconds() & 2047) * ((RsGlobal.screenHeight + 70.0f) / 2048.0f);
        BarPos -= 70.0f;

        RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
        RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
        CSprite2d::Draw2DPolygon(0.0f, BarPos, RsGlobal.screenWidth, BarPos, 0.0f, BarPos + 70.0f, RsGlobal.screenWidth,
                                 BarPos + 70.0f, CRGBA(0, 100, 0, 60));
    }

    if (bLiftCam)
    {
        Int32 ScanLine, BarPos;

        CFont::SetScale(SCALE_HUD_Y(1.5f));
        CFont::SetBackground(false, false);
        CFont::SetOrientation(FO_LEFT);
        CFont::SetProportional(true);
        CFont::SetColor(CRGBA(100, 100, 100, 200));
        CFont::SetFontStyle(FO_FONT_STYLE_STANDARD);

        for (ScanLine = 0; ScanLine < RsGlobal.screenHeight; ScanLine += 4)
        {
            RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDONE);
            RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDONE);
            CSprite2d::Draw2DPolygon(0.0f, ScanLine, RsGlobal.screenWidth, ScanLine, 0.0f, ScanLine + 1,
                                     RsGlobal.screenWidth, ScanLine + 1, CRGBA(100, 100, 100, 100));

            RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
            RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
            CSprite2d::Draw2DPolygon(0.0f, ScanLine + 2, RsGlobal.screenWidth, ScanLine + 2, 0.0f, ScanLine + 3,
                                     RsGlobal.screenWidth, ScanLine + 3, CRGBA(0, 0, 0, 150));
        }

        BarPos = (CTimer::GetTimeInMilliseconds() & 2047) * ((RsGlobal.screenHeight + 70.0f) / 2048.0f);
        BarPos -= 70.0f;

        RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
        RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
        CSprite2d::Draw2DPolygon(0.0f, BarPos, RsGlobal.screenWidth, BarPos, 0.0f, BarPos + 70.0f, RsGlobal.screenWidth,
                                 BarPos + 70.0f, CRGBA(100, 100, 100, 60));

        for (Int32 C = 0; C < 200; C++)
        {
            Int32 X = CGeneral::GetRandomNumber() % RsGlobal.screenWidth;
            Int32 Y = CGeneral::GetRandomNumber() % RsGlobal.screenHeight;

            CSprite2d::DrawRect(CRect(X, Y, X + 20, Y + 2), CRGBA(255, 255, 255, 64));
        }
    }

    if (bSnapShotActive)
    {
        TheCamera.Cams[TheCamera.ActiveCam].AlphaSpeed = 0.0f;
        TheCamera.Cams[TheCamera.ActiveCam].BetaSpeed = 0.0f;

        UInt32 Flash;

        if (++SnapShotFrames > 20)
        {
            bSnapShotActive = false;
            CTimer::SetTimeScale(1.0f);
        }
        else
        {
            CTimer::SetTimeScale(0.0f);

            if (SnapShotFrames < 10)
            {
                Flash = 255 - SnapShotFrames * 255 / 10;
                Flash *= 0.65f;

                RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDONE);
                RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDONE);
                CSprite2d::Draw2DPolygon(0.0f, 0.0f, RsGlobal.screenWidth, 0.0f, 0.0f, RsGlobal.screenHeight,
                                         RsGlobal.screenWidth, RsGlobal.screenHeight,
                                         CRGBA(Flash, Flash, Flash, Flash));
                RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
                RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
            }
        }
    }
}

void CBulletTraces::Init()
{
    for (Int32 C = 0; C < MAX_NUM_BULLETTRACES; C++)
        aTraces[C].bIsUsed = false;
}

void CBulletTraces::AddTrace(CVector *pStart, CVector *pEnd, Int32 WeaponType, CEntity *pFiredByEntity)
{
    if (pFiredByEntity == FindPlayerPed(-1) ||
        (FindPlayerVehicle(-1, false) && FindPlayerVehicle(-1, false) == pFiredByEntity))
    {
        // the first-person aiming camera modes
        if (TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_SNIPER ||
            TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_ROCKETLAUNCHER ||
            TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_M16_1STPERSON ||
            TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_SNIPER_RUNABOUT ||
            TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_ROCKETLAUNCHER_RUNABOUT ||
            TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_M16_1STPERSON_RUNABOUT ||
            TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_HELICANNON_1STPERSON ||
            TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_CAMERA ||
            TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_ROCKETLAUNCHER_HS ||
            TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_ROCKETLAUNCHER_RUNABOUT_HS)
        {
            CVector Speed;
            if (FindPlayerVehicle(-1, false))
                Speed = FindPlayerVehicle(-1, false)->m_vecMoveSpeed;
            else
                Speed = FindPlayerPed(-1)->m_vecMoveSpeed;

            if (Speed.Magnitude() < 0.05f)
                return;
        }
    }

    CVector shotVec = *pEnd - *pStart;
    float shotLength = shotVec.Magnitude();
    shotVec.Normalise();
    float startDist = CGeneral::GetRandomNumberInRange(0.0f, shotLength);
    CVector newStart = *pStart + shotVec * startDist;
    float traceLength = CGeneral::GetRandomNumberInRange(2.0f, 5.0f) < shotLength - startDist
                            ? CGeneral::GetRandomNumberInRange(2.0f, 5.0f)
                            : shotLength - startDist;
    CVector newEnd = newStart + shotVec * traceLength;
    float fShotSize = 0.01f;
    UInt8 iShotOpacity = 70;

    AddTrace(&newStart, &newEnd, fShotSize, 300, iShotOpacity);
}

void CBulletTraces::AddTrace(CVector *pStart, CVector *pEnd, float SizeArg, UInt32 LifeTimeArg, UInt8 OpaquenessArg)
{
    Int32 C;
    Int32 NumUsed;

    NumUsed = 0;
    for (C = 0; C < MAX_NUM_BULLETTRACES; C++)
    {
        if (aTraces[C].bIsUsed)
            NumUsed++;
    }

    if (NumUsed >= 10)
        LifeTimeArg *= 0.25f;
    else if (NumUsed >= 5)
        LifeTimeArg *= 0.5f;

    C = 0;
    while (C < MAX_NUM_BULLETTRACES && aTraces[C].bIsUsed)
        C++;

    if (C < MAX_NUM_BULLETTRACES)
    {
        aTraces[C].Start = *pStart;
        aTraces[C].End = *pEnd;
        aTraces[C].bIsUsed = true;
        aTraces[C].TimeCreated = CTimer::GetTimeInMilliseconds();
        aTraces[C].Opaqueness = OpaquenessArg;
        aTraces[C].Size = SizeArg;
        aTraces[C].LifeTime = LifeTimeArg;
    }

    {
        CVector Point1InCamSpace, Point2InCamSpace, IntersectionPoint;
        float Inter, Dist;
        float fLinearVolumeScalingFactor, fVolumeScalingFactorDB;

        Point1InCamSpace.x = DotProduct(*pStart - TheCamera.GetPosition(), TheCamera.m_cameraMatrix.GetRight());
        Point1InCamSpace.y = DotProduct(*pStart - TheCamera.GetPosition(), TheCamera.m_cameraMatrix.GetUp());
        Point1InCamSpace.z = DotProduct(*pStart - TheCamera.GetPosition(), TheCamera.m_cameraMatrix.GetForward());
        Point2InCamSpace.x = DotProduct(*pEnd - TheCamera.GetPosition(), TheCamera.m_cameraMatrix.GetRight());
        Point2InCamSpace.y = DotProduct(*pEnd - TheCamera.GetPosition(), TheCamera.m_cameraMatrix.GetUp());
        Point2InCamSpace.z = DotProduct(*pEnd - TheCamera.GetPosition(), TheCamera.m_cameraMatrix.GetForward());

        if (Point1InCamSpace.z * Point2InCamSpace.z < 0.0f)
        {
            Inter = ABS(Point1InCamSpace.z) / (ABS(Point1InCamSpace.z) + ABS(Point2InCamSpace.z));
            IntersectionPoint = Point1InCamSpace + Inter * (Point2InCamSpace - Point1InCamSpace);

            Dist = CMaths::Sqrt(IntersectionPoint.x * IntersectionPoint.x + IntersectionPoint.y * IntersectionPoint.y);

            if (Dist < 2.0f)
            {
                fLinearVolumeScalingFactor = 1.0f - Dist * 0.5f;

                if (IntersectionPoint.x < 0.0f)
                {
                    if (fLinearVolumeScalingFactor == 0.0f)
                        fVolumeScalingFactorDB = -100.0f;
                    else
                        fVolumeScalingFactorDB = 20.0f * CMaths::Log10(fLinearVolumeScalingFactor);

                    if (Point1InCamSpace.z > 0.0f)
                        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_BULLET_PASS_RIGHT_FRONT,
                                                             fVolumeScalingFactorDB, 1.0f);
                    else
                        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_BULLET_PASS_RIGHT_REAR,
                                                             fVolumeScalingFactorDB, 1.0f);
                }
                else
                {
                    if (fLinearVolumeScalingFactor == 0.0f)
                        fVolumeScalingFactorDB = -100.0f;
                    else
                        fVolumeScalingFactorDB = 20.0f * CMaths::Log10(fLinearVolumeScalingFactor);

                    if (Point1InCamSpace.z > 0.0f)
                        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_BULLET_PASS_LEFT_FRONT,
                                                             fVolumeScalingFactorDB, 1.0f);
                    else
                        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_BULLET_PASS_LEFT_REAR,
                                                             fVolumeScalingFactorDB, 1.0f);
                }
            }
        }
    }
}

void CBulletTraces::Render()
{
    RwImVertexIndex traceIndices[12] = {4, 1, 3, 1, 0, 3, 0, 2, 3, 3, 2, 5};
    RwIm3DVertex traceVertices[6];

    for (int32 i = 0; i < MAX_NUM_BULLETTRACES; i++)
    {
        if (aTraces[i].bIsUsed)
        {
            CVector camToStart = aTraces[i].Start - TheCamera.GetPosition();
            camToStart.Normalise();
            CVector traceVec = aTraces[i].End - aTraces[i].Start;
            float traceLength = traceVec.Magnitude();
            traceVec.Normalise();

            CVector offsetVec = CrossProduct(camToStart, traceVec);
            offsetVec.Normalise();

            uint32 lifeTime = CTimer::GetTimeInMilliseconds() - aTraces[i].TimeCreated;
            float lifeRatio = (float)lifeTime / (float)aTraces[i].LifeTime;
            float invLifeRatio = 1.0f - lifeRatio;

            float traceAlpha = invLifeRatio * aTraces[i].Opaqueness;
            RwIm3DVertexSetRGBA(&traceVertices[0], 255, 255, 128, 0);
            RwIm3DVertexSetRGBA(&traceVertices[1], 255, 255, 128, 0);
            RwIm3DVertexSetRGBA(&traceVertices[2], 255, 255, 128, 0);
            // A direct float-to-byte conversion: arm64 converts it signed (fcvtzs), armv7 unsigned (vcvt.u32), as the
            // original does; the macro's own conversion through RwUInt32 is unsigned on both (the cast's spelling is ours)
            RwIm3DVertexSetRGBA(&traceVertices[3], 255, 255, 128, (RwUInt8)traceAlpha);
            RwIm3DVertexSetRGBA(&traceVertices[4], 255, 255, 128, 0);
            RwIm3DVertexSetRGBA(&traceVertices[5], 255, 255, 128, 0);

            float traceSize = invLifeRatio * aTraces[i].Size;
            CVector scaledOffsetVec = offsetVec * traceSize;

            CVector newStartPos = aTraces[i].End - traceVec * traceLength * invLifeRatio;

            RwIm3DVertexSetPos(&traceVertices[0], newStartPos.x, newStartPos.y, newStartPos.z);
            RwIm3DVertexSetPos(&traceVertices[1], newStartPos.x + scaledOffsetVec.x, newStartPos.y + scaledOffsetVec.y,
                               newStartPos.z + scaledOffsetVec.z);
            RwIm3DVertexSetPos(&traceVertices[2], newStartPos.x - scaledOffsetVec.x, newStartPos.y - scaledOffsetVec.y,
                               newStartPos.z - scaledOffsetVec.z);
            RwIm3DVertexSetPos(&traceVertices[3], aTraces[i].End.x, aTraces[i].End.y, aTraces[i].End.z);
            RwIm3DVertexSetPos(&traceVertices[4], aTraces[i].End.x + scaledOffsetVec.x,
                               aTraces[i].End.y + scaledOffsetVec.y, aTraces[i].End.z + scaledOffsetVec.z);
            RwIm3DVertexSetPos(&traceVertices[5], aTraces[i].End.x - scaledOffsetVec.x,
                               aTraces[i].End.y - scaledOffsetVec.y, aTraces[i].End.z - scaledOffsetVec.z);

            if (RwIm3DTransform(traceVertices, 6, NULL, rwIM3D_VERTEXRGBA))
            {
                RwIm3DRenderIndexedPrimitive(rwPRIMTYPETRILIST, traceIndices, 12);
                RwIm3DEnd();
            }
        }
    }

    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
    RwRenderStateSet(rwRENDERSTATECULLMODE, (void *)rwCULLMODECULLBACK);
}

void CBulletTraces::Update()
{
    for (Int32 C = 0; C < MAX_NUM_BULLETTRACES; C++)
    {
        if (aTraces[C].bIsUsed)
            aTraces[C].Update();
    }
}

void CBulletTrace::Update()
{
    CVector Diff;
    UInt32 TimeOnTheGo;

    TimeOnTheGo = CTimer::GetTimeInMilliseconds() - TimeCreated;

    if (TimeOnTheGo >= LifeTime)
    {
        bIsUsed = false;
    }
}

void CMotionBlurStreaks::Init()
{
    Int32 i;

    for (i = 0; i < MAX_NUM_MOTIONBLUR_STREAKS; i++)
        aStreaks[i].ID = 0;
}

void CMotionBlurStreaks::Update()
{
    Int32 i;

    for (i = 0; i < MAX_NUM_MOTIONBLUR_STREAKS; i++)
    {
        if (aStreaks[i].ID)
            aStreaks[i].Update();
    }
}

void CMotionBlurStreaks::Render()
{
    Int32 i;
    bool bModeSetAllready = false;

    for (i = 0; i < MAX_NUM_MOTIONBLUR_STREAKS; i++)
    {
        if (aStreaks[i].ID)
        {
            if (!bModeSetAllready)
            {
                RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)FALSE);
                RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);
                RwRenderStateSet(rwRENDERSTATEFOGENABLE, (void *)TRUE);
                RwRenderStateSet(rwRENDERSTATEFOGCOLOR,
                                 (void *)RWRGBALONG(CTimeCycle::m_CurrentColours.m_nSkyBottomRed,
                                                    CTimeCycle::m_CurrentColours.m_nSkyBottomGreen,
                                                    CTimeCycle::m_CurrentColours.m_nSkyBottomBlue, 255));
                RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
                RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
                RwRenderStateSet(rwRENDERSTATETEXTURERASTER, NULL);

                bModeSetAllready = true;
            }

            aStreaks[i].Render();
        }
    }

    if (bModeSetAllready)
    {
        RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)TRUE);
        RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)FALSE);
    }
}

void CMotionBlurStreaks::RegisterStreak(u_native ID, UInt8 R, UInt8 G, UInt8 B, UInt8 A, CVector FirstPoint,
                                        CVector SecondPoint)
{
    Int32 i, C;

    for (i = 0; i < MAX_NUM_MOTIONBLUR_STREAKS; i++)
    {
        if (aStreaks[i].ID == ID)
        {
            aStreaks[i].R = R;
            aStreaks[i].G = G;
            aStreaks[i].B = B;
            aStreaks[i].A = A;
            aStreaks[i].FirstPoints[0] = FirstPoint;
            aStreaks[i].SecondPoints[0] = SecondPoint;
            aStreaks[i].bThisOneUsed[0] = true;
            return;
        }
    }

    i = 0;
    while (i < 4 && aStreaks[i].ID != 0)
        i++;

    if (i < 4)
    {
        aStreaks[i].ID = ID;
        aStreaks[i].R = R;
        aStreaks[i].G = G;
        aStreaks[i].B = B;
        aStreaks[i].A = A;
        aStreaks[i].FirstPoints[0] = FirstPoint;
        aStreaks[i].SecondPoints[0] = SecondPoint;
        aStreaks[i].bThisOneUsed[0] = true;
        for (C = 1; C < 3; C++)
            aStreaks[i].bThisOneUsed[C] = false;
    }
}

void CRegisteredMotionBlurStreak::Update()
{
    Int32 i;
    bool bAnyThingUsed = false;

    for (i = 2; i > 0; i--)
    {
        FirstPoints[i] = FirstPoints[i - 1];
        SecondPoints[i] = SecondPoints[i - 1];
        bThisOneUsed[i] = bThisOneUsed[i - 1];
        bAnyThingUsed = bAnyThingUsed || bThisOneUsed[i];
    }
    bThisOneUsed[0] = false;

    if (!bAnyThingUsed)
    {
        ID = 0;
    }
}

void CRegisteredMotionBlurStreak::Render()
{
    Int32 i, Intensity, IntensityNext;

    for (i = 0; i < 2; i++)
    {
        if (bThisOneUsed[i] && bThisOneUsed[i + 1])
        {
            Intensity = ((3 - i) * 85 / 3) * A / 255.0f;
            IntensityNext = ((2 - i) * 85 / 3) * A / 255.0f;
            RwIm3DVertexSetRGBA(&StreakVertices[0], R, G, B, Intensity);
            RwIm3DVertexSetRGBA(&StreakVertices[1], R, G, B, Intensity);
            RwIm3DVertexSetRGBA(&StreakVertices[2], R, G, B, IntensityNext);
            RwIm3DVertexSetRGBA(&StreakVertices[3], R, G, B, IntensityNext);
            RwIm3DVertexSetPos(&StreakVertices[0], FirstPoints[i].x, FirstPoints[i].y, FirstPoints[i].z);
            RwIm3DVertexSetPos(&StreakVertices[1], SecondPoints[i].x, SecondPoints[i].y, SecondPoints[i].z);
            RwIm3DVertexSetPos(&StreakVertices[2], FirstPoints[i + 1].x, FirstPoints[i + 1].y, FirstPoints[i + 1].z);
            RwIm3DVertexSetPos(&StreakVertices[3], SecondPoints[i + 1].x, SecondPoints[i + 1].y, SecondPoints[i + 1].z);

            LittleTest();
            if (RwIm3DTransform(StreakVertices, 4, NULL, rwIM3D_VERTEXUV))
            {
                RwIm3DRenderIndexedPrimitive(rwPRIMTYPETRILIST, StreakIndexList, 12);
                RwIm3DEnd();
            }
        }
    }
}

float TrafficLightsSide[6] = {-0.09f, 0.09f, 0.162f, 0.09f, -0.09f, -0.162f};
float TrafficLightsUp[6] = {0.162f, 0.162f, 0.0f, -0.162f, -0.162f, 0.0f};
UInt16 TrafficLightIndices[12] = {0, 1, 5, 1, 2, 3, 1, 3, 4, 1, 4, 5};

void CBrightLights::Init()
{
    NumBrightLights = 0;
}

void CBrightLights::Render()
{
    UInt8 CurrentType = 255;
    UInt8 Red, Green, Alpha, Blue;
    Int32 CurrentLight, Vertex, Index;
    float FlickerMin;

    if (NumBrightLights == 0)
        return;

    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, NULL);
    RwRenderStateSet(rwRENDERSTATECULLMODE, (void *)rwCULLMODECULLNONE);

    TempBufferIndicesStored = 0;
    TempBufferVerticesStored = 0;

    for (CurrentLight = 0; CurrentLight < NumBrightLights; CurrentLight++)
    {
        if (TempBufferIndicesStored > TEMPBUFFERINDEXSIZE - 40 || TempBufferVerticesStored > TEMPBUFFERVERTSIZE - 40)
            RenderOutGeometryBuffer();

        FlickerMin = (CGeneral::GetRandomNumber() & 255) * 0.2f;
        switch (aBrightLights[CurrentLight].Type)
        {
        case CBrightLight::TRAFFICLIGHT_RED:
        case CBrightLight::TRAFFICLIGHT_RED_SMALL:
            Red = 255;
            Green = FlickerMin;
            Blue = FlickerMin;
            break;
        case CBrightLight::TRAFFICLIGHT_GREEN:
        case CBrightLight::TRAFFICLIGHT_GREEN_SMALL:
            Red = FlickerMin;
            Green = 255;
            Blue = FlickerMin;
            break;
        case CBrightLight::TRAFFICLIGHT_ORANGE:
        case CBrightLight::TRAFFICLIGHT_ORANGE_SMALL:
            Red = 255;
            Green = 128;
            Blue = FlickerMin;
            break;
        }

        if (aBrightLights[CurrentLight].DistToCam < 45.0f)
            Alpha = 255;
        else
            Alpha = (1.0f - (aBrightLights[CurrentLight].DistToCam - 45.0f) * (1.0f / 15.0f)) * 255.0f;

        switch (aBrightLights[CurrentLight].Type)
        {
        case CBrightLight::TRAFFICLIGHT_GREEN:
        case CBrightLight::TRAFFICLIGHT_ORANGE:
        case CBrightLight::TRAFFICLIGHT_RED:
            Alpha *= 0.5f;

            for (Vertex = 0; Vertex < 6; Vertex++)
            {
                RwIm3DVertexSetRGBA(&TempVertexBuffer.m_3d[TempBufferVerticesStored + Vertex], Red, Green, Blue, Alpha);
                RwIm3DVertexSetPos(
                    &TempVertexBuffer.m_3d[TempBufferVerticesStored + Vertex],
                    aBrightLights[CurrentLight].Coors.x + TrafficLightsUp[Vertex] * aBrightLights[CurrentLight].Up.x +
                        TrafficLightsSide[Vertex] * aBrightLights[CurrentLight].Side.x,
                    aBrightLights[CurrentLight].Coors.y + TrafficLightsUp[Vertex] * aBrightLights[CurrentLight].Up.y +
                        TrafficLightsSide[Vertex] * aBrightLights[CurrentLight].Side.y,
                    aBrightLights[CurrentLight].Coors.z + TrafficLightsUp[Vertex] * aBrightLights[CurrentLight].Up.z +
                        TrafficLightsSide[Vertex] * aBrightLights[CurrentLight].Side.z);
            }

            for (Index = 0; Index < 12; Index++)
                TempBufferRenderIndexList[TempBufferIndicesStored + Index] =
                    TempBufferVerticesStored + TrafficLightIndices[Index];

            // the index count first: then both cases end alike and SimplifyCFG sinks their last index store into
            // the shared tail, as in the original
            TempBufferIndicesStored += 12;
            TempBufferVerticesStored += 6;
            break;
        case CBrightLight::TRAFFICLIGHT_GREEN_SMALL:
        case CBrightLight::TRAFFICLIGHT_ORANGE_SMALL:
        case CBrightLight::TRAFFICLIGHT_RED_SMALL:
        {
            static float Size = 0.1f;

            for (Vertex = 0; Vertex < 8; Vertex++)
            {
                float X = Size * CMaths::Sin(Vertex * (PI / 4.0f));
                float Z = Size * CMaths::Cos(Vertex * (PI / 4.0f));
                RwIm3DVertexSetRGBA(&TempVertexBuffer.m_3d[TempBufferVerticesStored + Vertex], Red, Green, Blue, Alpha);
                RwIm3DVertexSetPos(&TempVertexBuffer.m_3d[TempBufferVerticesStored + Vertex],
                                   aBrightLights[CurrentLight].Coors.x + Z * aBrightLights[CurrentLight].Up.x +
                                       X * aBrightLights[CurrentLight].Side.x,
                                   aBrightLights[CurrentLight].Coors.y + Z * aBrightLights[CurrentLight].Up.y +
                                       X * aBrightLights[CurrentLight].Side.y,
                                   aBrightLights[CurrentLight].Coors.z + Z * aBrightLights[CurrentLight].Up.z +
                                       X * aBrightLights[CurrentLight].Side.z);
            }

            for (Index = 0; Index < 6; Index++)
            {
                TempBufferRenderIndexList[TempBufferIndicesStored + Index * 3 + 0] = TempBufferVerticesStored;
                TempBufferRenderIndexList[TempBufferIndicesStored + Index * 3 + 1] =
                    TempBufferVerticesStored + Index + 1;
                TempBufferRenderIndexList[TempBufferIndicesStored + Index * 3 + 2] =
                    TempBufferVerticesStored + Index + 2;
            }

            TempBufferIndicesStored += 18;
            TempBufferVerticesStored += 8;
            break;
        }
        }
    }

    RenderOutGeometryBuffer();

    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)FALSE);
    NumBrightLights = 0;
}

void CBrightLights::RenderOutGeometryBuffer()
{
    if (TempBufferIndicesStored)
    {
        LittleTest();
        if (RwIm3DTransform(TempVertexBuffer.m_3d, TempBufferVerticesStored, NULL, rwIM3D_VERTEXUV))
        {
            RwIm3DRenderIndexedPrimitive(rwPRIMTYPETRILIST, TempBufferRenderIndexList, TempBufferIndicesStored);
            RwIm3DEnd();
        }

        TempBufferIndicesStored = TempBufferVerticesStored = 0;
    }
}

void CBrightLights::RegisterOne(CVector Coors, CVector Up, CVector Side, CVector Front, UInt8 Type, UInt8 Red,
                                UInt8 Green, UInt8 Blue)
{
    if (Type == CBrightLight::NONE)
        return;

    if (NumBrightLights >= MAX_NUM_BRIGHTLIGHTS)
        return;

    aBrightLights[NumBrightLights].DistToCam = (Coors - TheCamera.GetPosition()).Magnitude();

    aBrightLights[NumBrightLights].DistToCam /= TheCamera.LODDistMultiplier;

    if (aBrightLights[NumBrightLights].DistToCam > 60.0f)
        return;

    aBrightLights[NumBrightLights].Coors = Coors;
    aBrightLights[NumBrightLights].Up = Up;
    aBrightLights[NumBrightLights].Side = Side;
    aBrightLights[NumBrightLights].Front = Front;
    aBrightLights[NumBrightLights].Type = Type;
    aBrightLights[NumBrightLights].Red = Red;
    aBrightLights[NumBrightLights].Green = Green;
    aBrightLights[NumBrightLights].Blue = Blue;
    NumBrightLights++;
}

void CShinyTexts::Init()
{
    NumShinyTexts = 0;
}

void CShinyTexts::Render()
{
    UInt8 CurrentType = 255;
    UInt8 Alpha = 255, Red, Green, Blue;
    Int32 CurrentText;
    RwTexture *pCurrentTex;

    if (NumShinyTexts == 0)
        return;

    RwRenderStateSet(rwRENDERSTATECULLMODE, (void *)rwCULLMODECULLNONE);
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDONE);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDONE);

    TempBufferIndicesStored = 0;
    TempBufferVerticesStored = 0;

    pCurrentTex = NULL;

    for (CurrentText = 0; CurrentText < NumShinyTexts; CurrentText++)
    {
        if (TempBufferIndicesStored > TEMPBUFFERINDEXSIZE - 64 || TempBufferVerticesStored > TEMPBUFFERVERTSIZE - 64)
            RenderOutGeometryBuffer();

        Red = aShinyTexts[CurrentText].Red;
        Green = aShinyTexts[CurrentText].Green;
        Blue = aShinyTexts[CurrentText].Blue;

        switch (aShinyTexts[CurrentText].Type)
        {
        case 1:  // CShinyText::HANDMAN (a number here: this unit's DWARF lacks the enum)
            if (pCurrentTex != gpHandManTex)
            {
                RenderOutGeometryBuffer();
                RwRenderStateSet(rwRENDERSTATETEXTURERASTER, RwTextureGetRaster(gpHandManTex));
                pCurrentTex = gpHandManTex;
            }

            RwIm3DVertexSetRGBA(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 0], Red, Green, Blue, Alpha);
            RwIm3DVertexSetPos(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 0], aShinyTexts[CurrentText].Coors1.x,
                               aShinyTexts[CurrentText].Coors1.y, aShinyTexts[CurrentText].Coors1.z);
            RwIm3DVertexSetU(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 0], aShinyTexts[CurrentText].Tex1U);
            RwIm3DVertexSetV(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 0], aShinyTexts[CurrentText].Tex1V);
            RwIm3DVertexSetRGBA(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 1], Red, Green, Blue, Alpha);
            RwIm3DVertexSetPos(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 1], aShinyTexts[CurrentText].Coors2.x,
                               aShinyTexts[CurrentText].Coors2.y, aShinyTexts[CurrentText].Coors2.z);
            RwIm3DVertexSetU(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 1], aShinyTexts[CurrentText].Tex2U);
            RwIm3DVertexSetV(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 1], aShinyTexts[CurrentText].Tex2V);
            RwIm3DVertexSetRGBA(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 2], Red, Green, Blue, Alpha);
            RwIm3DVertexSetPos(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 2], aShinyTexts[CurrentText].Coors3.x,
                               aShinyTexts[CurrentText].Coors3.y, aShinyTexts[CurrentText].Coors3.z);
            RwIm3DVertexSetU(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 2], aShinyTexts[CurrentText].Tex3U);
            RwIm3DVertexSetV(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 2], aShinyTexts[CurrentText].Tex3V);
            RwIm3DVertexSetRGBA(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 3], Red, Green, Blue, Alpha);
            RwIm3DVertexSetPos(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 3], aShinyTexts[CurrentText].Coors4.x,
                               aShinyTexts[CurrentText].Coors4.y, aShinyTexts[CurrentText].Coors4.z);
            RwIm3DVertexSetU(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 3], aShinyTexts[CurrentText].Tex4U);
            RwIm3DVertexSetV(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 3], aShinyTexts[CurrentText].Tex4V);

            TempBufferRenderIndexList[TempBufferIndicesStored + 0] = TempBufferVerticesStored + 0;
            TempBufferRenderIndexList[TempBufferIndicesStored + 1] = TempBufferVerticesStored + 1;
            TempBufferRenderIndexList[TempBufferIndicesStored + 2] = TempBufferVerticesStored + 2;
            TempBufferRenderIndexList[TempBufferIndicesStored + 3] = TempBufferVerticesStored + 2;
            TempBufferRenderIndexList[TempBufferIndicesStored + 4] = TempBufferVerticesStored + 1;
            TempBufferRenderIndexList[TempBufferIndicesStored + 5] = TempBufferVerticesStored + 3;

            TempBufferIndicesStored += 6;
            TempBufferVerticesStored += 4;
            break;
        }
    }

    RenderOutGeometryBuffer();

    NumShinyTexts = 0;

    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
}

void CShinyTexts::RenderOutGeometryBuffer()
{
    if (TempBufferIndicesStored)
    {
        LittleTest();
        if (RwIm3DTransform(TempVertexBuffer.m_3d, TempBufferVerticesStored, NULL, rwIM3D_VERTEXUV))
        {
            RwIm3DRenderIndexedPrimitive(rwPRIMTYPETRILIST, TempBufferRenderIndexList, TempBufferIndicesStored);
            RwIm3DEnd();
        }

        TempBufferIndicesStored = TempBufferVerticesStored = 0;
    }
}

void CShinyTexts::RegisterOne(CVector Coors1, CVector Coors2, CVector Coors3, CVector Coors4, float Tex1U, float Tex1V,
                              float Tex2U, float Tex2V, float Tex3U, float Tex3V, float Tex4U, float Tex4V, UInt8 Type,
                              UInt8 Red, UInt8 Green, UInt8 Blue, float Range)
{
    float Multiplier;

    if (NumShinyTexts >= MAX_NUM_SHINYTEXTS)
        return;

    aShinyTexts[NumShinyTexts].DistToCam = (Coors1 - TheCamera.GetPosition()).Magnitude();

    if (aShinyTexts[NumShinyTexts].DistToCam > Range)
        return;

    aShinyTexts[NumShinyTexts].Coors1 = Coors1;
    aShinyTexts[NumShinyTexts].Coors2 = Coors2;
    aShinyTexts[NumShinyTexts].Coors3 = Coors3;
    aShinyTexts[NumShinyTexts].Coors4 = Coors4;
    aShinyTexts[NumShinyTexts].Tex1U = Tex1U;
    aShinyTexts[NumShinyTexts].Tex1V = Tex1V;
    aShinyTexts[NumShinyTexts].Tex2U = Tex2U;
    aShinyTexts[NumShinyTexts].Tex2V = Tex2V;
    aShinyTexts[NumShinyTexts].Tex3U = Tex3U;
    aShinyTexts[NumShinyTexts].Tex3V = Tex3V;
    aShinyTexts[NumShinyTexts].Tex4U = Tex4U;
    aShinyTexts[NumShinyTexts].Tex4V = Tex4V;
    aShinyTexts[NumShinyTexts].Type = Type;
    aShinyTexts[NumShinyTexts].Red = Red;
    aShinyTexts[NumShinyTexts].Green = Green;
    aShinyTexts[NumShinyTexts].Blue = Blue;
    if (aShinyTexts[NumShinyTexts].DistToCam > Range * 0.5f)
    {
        Multiplier = 1.0f - (aShinyTexts[NumShinyTexts].DistToCam - Range * 0.5f) / (Range * 0.5f);
        aShinyTexts[NumShinyTexts].Red = Multiplier * Red;
        aShinyTexts[NumShinyTexts].Green = Multiplier * Green;
        aShinyTexts[NumShinyTexts].Blue = Multiplier * Blue;
    }

    NumShinyTexts++;
}

RpAtomic *MarkerAtomicCB(RpAtomic *pAtomic, void *pData)
{
    *(RpAtomic **)pData = pAtomic;
    return pAtomic;
}

bool8 C3dMarker::AddMarker(u_native nIdentifier, uint16 nType, float fSize, uint8 setr, uint8 setg, uint8 setb,
                           uint8 seta, uint16 nPeriod, float fPulseFrac, int16 nRotRate)
{
    m_nIdentifier = nIdentifier;

    m_mat.SetUnity();

    RpAtomic *pLoadedAtomic = NULL;
    if (nType == MARKER3D_TUBE)
        RpClumpForAllAtomics(C3dMarkers::m_pRpClumpArray[MARKER3D_CYLINDER2], MarkerAtomicCB, &pLoadedAtomic);
    else if (nType == MARKER3D_ARROW2)
        RpClumpForAllAtomics(C3dMarkers::m_pRpClumpArray[MARKER3D_ARROW], MarkerAtomicCB, &pLoadedAtomic);
    else
        RpClumpForAllAtomics(C3dMarkers::m_pRpClumpArray[nType], MarkerAtomicCB, &pLoadedAtomic);

    RpAtomic *pCurrentAtomic = RpAtomicClone(pLoadedAtomic);
    RwFrame *pFrame = RwFrameCreate();

    RpAtomicSetFrame(pCurrentAtomic, pFrame);
    CVisibilityPlugins::SetAtomicRenderCallback(pCurrentAtomic, NULL);

    RpGeometry *pGeom = RpAtomicGetGeometry(pCurrentAtomic);

    RpGeometrySetFlags(pGeom, RpGeometryGetFlags(pGeom) | rpGEOMETRYMODULATEMATERIALCOLOR);

    m_pRwObject = (RwObject *)pCurrentAtomic;
    m_mat.Attach(RwFrameGetMatrix(RpAtomicGetFrame(pCurrentAtomic)), false);
    m_pMaterial = RpGeometryGetMaterial(pGeom, 0);

    m_fStdSize = m_fSize = fSize;
    rwColour.red = setr;
    rwColour.green = setg;
    rwColour.blue = setb;
    rwColour.alpha = seta;
    m_nPulsePeriod = nPeriod;
    m_fPulseFraction = fPulseFrac;
    m_nRotateRate = nRotRate;
    m_nStartTime = CTimer::GetTimeInMilliseconds();
    m_nType = nType;
    m_roofHeight = 65535.0f;
    m_lastPosition = CVector(0.0f, 0.0f, 0.0f);
    m_OnScreenTestTime = CTimer::GetTimeInMilliseconds();

    return m_pRwObject != NULL;
}

void C3dMarker::DeleteMarkerObject()
{
    m_nIdentifier = 0;
    m_nStartTime = 0;
    m_bIsUsed = false;
    m_bIsActive = false;
    m_nType = 257;

    RwFrame *pFrame = RpAtomicGetFrame((RpAtomic *)m_pRwObject);
    RpAtomicDestroy((RpAtomic *)m_pRwObject);
    RwFrameDestroy(pFrame);
    m_pRwObject = NULL;
}

void C3dMarker::Render()
{
    if (m_pRwObject == NULL)
        return;

    if (m_nType == MARKER3D_CYLINDER2)
    {
        RwRenderStateSet(rwRENDERSTATECULLMODE, (void *)rwCULLMODECULLNONE);
    }
    else
    {
        RwRenderStateSet(rwRENDERSTATECULLMODE, (void *)rwCULLMODECULLBACK);
    }

    m_mat.UpdateRW();

    CMatrix matrix;
    matrix.Attach(m_mat.m_pRwMat, false);

    if (m_nType == MARKER3D_ARROW2 || m_nType == MARKER3D_TORUS)
    {
        CMatrix aMat;
        aMat.SetUnity();

        if (!(m_normal.x == 0.0f && m_normal.y == 0.0f && m_normal.z == 1.0f))
        {
            CVector vec, vec2, z_vec;
            z_vec.x = 0.0f;
            z_vec.y = 0.0f;
            z_vec.z = 1.0f;
            vec = CrossProduct(z_vec, m_normal);
            vec.Normalise();
            vec2 = CrossProduct(m_normal, vec);
            vec2.Normalise();

            aMat.xx = vec.x;
            aMat.xy = vec2.x;
            aMat.xz = m_normal.x;

            aMat.yx = vec.y;
            aMat.yy = vec2.y;
            aMat.yz = m_normal.y;

            aMat.zx = vec.z;
            aMat.zy = vec2.z;
            aMat.zz = m_normal.z;
        }

        matrix *= aMat;
    }

    matrix.Scale(m_fSize);
    if (m_nType == MARKER3D_TUBE)
        matrix.Scale(1.0f, 1.0f, 20.0f);

    matrix.UpdateRW();
    RwFrameUpdateObjects(RpAtomicGetFrame((RpAtomic *)m_pRwObject));

    if (m_nType == MARKER3D_ARROW || m_nType == MARKER3D_CONE || m_nType == MARKER3D_CONE_NO_COLLISION)
    {
        rwColour.alpha = 255;
    }

    emu_EnableAlphaModulate(rwColour.alpha / 255.0f);

    RpMaterialSetColor(m_pMaterial, &rwColour);

    SetBrightMarkerColours(m_fBrightness);

    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)FALSE);

    if (m_nType == MARKER3D_ARROW2)
    {
        RwRenderStateSet(rwRENDERSTATECULLMODE, (void *)rwCULLMODECULLNONE);
    }

    RpAtomicRender((RpAtomic *)m_pRwObject);

    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)TRUE);

    emu_DisableAlphaModulate();

    ReSetAmbientAndDirectionalColours();
}

void C3dMarker::UpdateZCoordinate(CVector vecTempPlayerPos, float fSize)
{
    if (IsZCoordinateUpToDate())
        return;

    if ((vecTempPlayerPos.x - m_mat.tx) * (vecTempPlayerPos.x - m_mat.tx) +
                (vecTempPlayerPos.y - m_mat.ty) * (vecTempPlayerPos.y - m_mat.ty) <
            10000.0f &&
        CColStore::HasCollisionLoaded(m_mat.GetTranslate(), 0) == true)
    {
        bool bFoundGround;
        float GroundZ = CWorld::FindGroundZFor3DCoord(m_mat.tx, m_mat.ty, m_mat.tz + 1.0f, &bFoundGround, NULL);

        if (bFoundGround)
            m_mat.tz = GroundZ + fSize * -0.05f;

        m_LastMapReadX = m_mat.tx;
        m_LastMapReadY = m_mat.ty;
    }
}

void C3dMarker::SetZCoordinateIfNotUpToDate(float NewZ)
{
    if (!IsZCoordinateUpToDate())
    {
        m_mat.tz = NewZ;
    }
}

bool C3dMarker::IsZCoordinateUpToDate()
{
    if (m_LastMapReadX == (Int16)m_mat.tx && m_LastMapReadY == (Int16)m_mat.ty)
        return true;
    return false;
}

void C3dMarkers::Init()
{
    for (int32 i = 0; i < MAX_NUM_3DMARKERS; i++)
    {
        m_aMarkerArray[i].m_pRwObject = NULL;
        m_aMarkerArray[i].m_nType = 257;
        m_aMarkerArray[i].m_bIsUsed = false;
        m_aMarkerArray[i].m_bIsActive = false;
        m_aMarkerArray[i].m_nIdentifier = 0;
        m_aMarkerArray[i].rwColour.red = 255;
        m_aMarkerArray[i].rwColour.green = 255;
        m_aMarkerArray[i].rwColour.blue = 255;
        m_aMarkerArray[i].rwColour.alpha = 255;
        m_aMarkerArray[i].m_nPulsePeriod = 1024;
        m_aMarkerArray[i].m_nRotateRate = 5;
        m_aMarkerArray[i].m_nStartTime = 0;
        m_aMarkerArray[i].m_fPulseFraction = 0.25f;
        m_aMarkerArray[i].m_fStdSize = 1.0f;
        m_aMarkerArray[i].m_fSize = 1.0f;
        m_aMarkerArray[i].m_fBrightness = 1.0f;
        m_aMarkerArray[i].m_fCameraRange = 0.0f;
        m_aMarkerArray[i].m_normal.x = 0.0f;
        m_aMarkerArray[i].m_normal.y = 0.0f;
        m_aMarkerArray[i].m_normal.z = 1.0f;
        m_aMarkerArray[i].m_LastMapReadX = 30000;
        m_aMarkerArray[i].m_roofHeight = 65535.0f;
        m_aMarkerArray[i].m_lastPosition = CVector(0.0f, 0.0f, 0.0f);
    }

    for (int32 i = 0; i < MARKER3D_NUM; i++)
        m_pRpClumpArray[i] = NULL;

    NumActiveMarkers = 0;

    m_angleDiamond = 0.0f;

    int32 particleTxdId = CTxdStore::FindTxdSlot("particle");

    CTxdStore::PushCurrentTxd();
    CTxdStore::SetCurrentTxd(particleTxdId, NULL);

    CFileMgr::ChangeDir("\\");

    m_pRpClumpArray[MARKER3D_CYLINDER2] = LoadMarker("cylinder");

    m_pRpClumpArray[MARKER3D_TORUS] = LoadMarker("hoop");

    // one chained assignment: [0]'s store (its line, 2969) comes first, then [5] and [6] (2967)
    m_pRpClumpArray[MARKER3D_CONE] = m_pRpClumpArray[MARKER3D_CONE_NO_COLLISION] = m_pRpClumpArray[MARKER3D_ARROW] =
        LoadMarker("diamond_3");

    CTxdStore::PopCurrentTxd();
}

RpAtomic *RemoveRefsCB(RpAtomic *pAtomic, void *data)
{
    CVisibilityPlugins::GetModelInfo(pAtomic)->RemoveRef();
    return pAtomic;
}

void RemoveRefsForAtomic(RpClump *pClump)
{
    RpClumpForAllAtomics(pClump, RemoveRefsCB, NULL);
}

void C3dMarkers::Shutdown()
{
    for (int32 i = 0; i < MAX_NUM_3DMARKERS; i++)
    {
        if (m_aMarkerArray[i].m_pRwObject)
            m_aMarkerArray[i].DeleteMarkerObject();
    }

    for (int32 i = 0; i < MARKER3D_NUM; i++)
    {
        if (m_pRpClumpArray[i])
        {
            RemoveRefsForAtomic(m_pRpClumpArray[i]);

            RpClumpDestroy(m_pRpClumpArray[i]);

            for (int32 j = 0; j < MARKER3D_NUM; j++)
            {
                if (j != i && m_pRpClumpArray[j] == m_pRpClumpArray[i])
                    m_pRpClumpArray[j] = NULL;
            }

            m_pRpClumpArray[i] = NULL;
        }
    }
}

void C3dMarkers::Update()
{
    m_angleDiamond += 5.0f * CTimer::GetTimeStep();

    for (int32 i = 0; i < MAX_NUM_3DMARKERS; i++)
    {
        C3dMarker *pMarker = &m_aMarkerArray[i];

        if (pMarker->m_bIsUsed)
        {
            pMarker->m_mat.UpdateRW();
            RwFrameUpdateObjects((RwFrame *)rwObjectGetParent(pMarker->m_pRwObject));
            pMarker->m_bIsActive = true;
        }
    }
}

void C3dMarkers::Render()
{
    NumActiveMarkers = 0;

    ActivateDirectional();

    static RwRGBAReal AmbientL;
    static RwRGBAReal DirectL;

    SetAmbientColours(&AmbientL);
    SetDirectionalColours(&DirectL);

    User3dMarkersDraw();

    for (int32 i = 0; i < MAX_NUM_3DMARKERS; i++)
    {
        C3dMarker *pMarker = &m_aMarkerArray[i];

        if (pMarker->m_bIsActive)
        {
            if ((pMarker->m_fCameraRange < 150.0f || IgnoreRenderLimit || pMarker->m_nType == MARKER3D_TORUS) &&
                TheCamera.IsSphereVisible2d(pMarker->m_mat.GetTranslate(), 2.0f))
            {
                pMarker->Render();
            }

            pMarker->m_bIsUsed = false;
            pMarker->m_bIsActive = false;
            NumActiveMarkers++;
        }
        else if (pMarker->m_pRwObject)
        {
            pMarker->DeleteMarkerObject();
        }
    }

    DirectionArrowsDraw();
}

RpClump *C3dMarkers::LoadMarker(const char *name)
{
    RpAtomic *pAtomic;
    RpClump *pClump;
    RwFrame *pFrame;

    int index;
    CBaseModelInfo *pModelInfo = CModelInfo::GetModelInfo(name, &index);
    CStreaming::RequestModel(index, STRFLAG_DONTDELETE);
    CStreaming::LoadAllRequestedModels(false);

    pAtomic = (RpAtomic *)pModelInfo->CreateInstance();
    pModelInfo->AddRef();

    pClump = RpClumpCreate();

    pFrame = RpAtomicGetFrame(pAtomic);

    RwFrameSetIdentity(pFrame);

    RpClumpAddAtomic(pClump, pAtomic);
    RpClumpSetFrame(pClump, pFrame);

    return pClump;
}

void C3dMarkers::ForceRender(bool8 value)
{
    IgnoreRenderLimit = value;
}

void C3dMarkers::PlaceMarkerCone(u_native nIdentifier, CVector &vecPosition, float fSize, uint8 r, uint8 g, uint8 b,
                                 uint8 a, uint16 nPeriod, float fPulseFrac, int16 nRotRate, bool8 useCollision)
{
    float minMarkerDistance = 1.6f;

    float distMarker = (vecPosition - TheCamera.GetPosition()).Magnitude();
    if (distMarker < minMarkerDistance)
        return;

    a = m_colDiamond.alpha;

    if (useCollision)
    {
        PlaceMarker(nIdentifier, MARKER3D_CONE, vecPosition, fSize, r, g, b, a, nPeriod, fPulseFrac, 0, 0.0f, 0.0f,
                    0.0f, false);
    }
    else
    {
        PlaceMarker(nIdentifier, MARKER3D_CONE_NO_COLLISION, vecPosition, fSize, r, g, b, a, nPeriod, fPulseFrac, 0,
                    0.0f, 0.0f, 0.0f, false);
    }
}

C3dMarker *C3dMarkers::PlaceMarker(u_native nIdentifier, uint16 nType, CVector &vecPosition, float fSize, uint8 r,
                                   uint8 g, uint8 b, uint8 a, uint16 nPeriod, float fPulseFrac, int16 nRotRate,
                                   float normalX, float normalY, float normalZ, bool zCheck)
{
    const CVector vecTempPlayerPos = FindPlayerCentreOfWorld(0);
    float fSizeMult = 0.0f;
    C3dMarker *pMarker = NULL;

    float fWaterLevel;
    Bool8 bFoundWaterHeight;

    float fCamRange = CMaths::Sqrt((vecPosition.x - vecTempPlayerPos.x) * (vecPosition.x - vecTempPlayerPos.x) +
                                   (vecPosition.y - vecTempPlayerPos.y) * (vecPosition.y - vecTempPlayerPos.y));

    if (nType == MARKER3D_TUBE)
        fCamRange *= 0.25f;

    if (nType != MARKER3D_ARROW && nType != MARKER3D_CYLINDER2 && nType != MARKER3D_TUBE && nType != MARKER3D_ARROW2 &&
        nType != MARKER3D_TORUS && nType != MARKER3D_CONE && nType != MARKER3D_CONE_NO_COLLISION)
        return NULL;

    for (int32 i = 0; i < MAX_NUM_3DMARKERS; i++)
    {
        if (!m_aMarkerArray[i].m_bIsUsed && m_aMarkerArray[i].m_nIdentifier == nIdentifier)
        {
            pMarker = &m_aMarkerArray[i];
            break;
        }
    }

    if (pMarker == NULL)
    {
        for (int32 i = 0; i < MAX_NUM_3DMARKERS; i++)
        {
            if (m_aMarkerArray[i].m_nType == 257)
            {
                pMarker = &m_aMarkerArray[i];
                break;
            }
        }
    }

    if (pMarker == NULL && (nType == MARKER3D_ARROW || nType == MARKER3D_ARROW2 || nType == MARKER3D_CONE ||
                            nType == MARKER3D_CONE_NO_COLLISION))
    {
        for (int32 i = 0; i < MAX_NUM_3DMARKERS; i++)
        {
            if (fCamRange < m_aMarkerArray[i].m_fCameraRange &&
                (m_aMarkerArray[i].m_nType == 0 || m_aMarkerArray[i].m_nType == 3 || m_aMarkerArray[i].m_nType == 5 ||
                 m_aMarkerArray[i].m_nType == 6))
            {
                if (pMarker == NULL || m_aMarkerArray[i].m_fCameraRange > pMarker->m_fCameraRange)
                    pMarker = &m_aMarkerArray[i];
            }
        }

        if (pMarker)
            pMarker->m_nType = 257;
    }

    if (pMarker == NULL)
        return pMarker;

    pMarker->m_fCameraRange = fCamRange;
    if (pMarker->m_nIdentifier == nIdentifier && pMarker->m_nType == nType)
    {
        if (nType == MARKER3D_ARROW || nType == MARKER3D_CONE)
        {
            float radius = ((RpAtomic *)pMarker->m_pRwObject)->boundingSphere.radius;

            if (pMarker->m_lastPosition.MagnitudeSqr() < 0.0001f ||
                CTimer::GetTimeInMilliseconds() - pMarker->m_OnScreenTestTime >= 2000)
            {
                pMarker->m_OnScreenTestTime = CTimer::GetTimeInMilliseconds();

                if (pMarker->m_lastPosition != vecPosition)
                {
                    pMarker->m_lastPosition = vecPosition;

                    CVector bottom = vecPosition - CVector(0.0f, 0.0f, 1.5f);
                    CVector top = vecPosition;
                    CColPoint cp;
                    CEntity *pEntity;

                    if (CWorld::ProcessLineOfSight(bottom, top, cp, pEntity, true, false, false, false, false, false,
                                                   false, false))
                        pMarker->m_roofHeight = cp.GetPosition().z;
                    else
                        pMarker->m_roofHeight = 65535.0f;
                }
            }

            if (pMarker->m_roofHeight < 65535.0f)
            {
                fSize *= 0.5f;
                vecPosition.z = pMarker->m_roofHeight - radius * 0.1f;
            }
        }

        if (nType == MARKER3D_CONE || nType == MARKER3D_CONE_NO_COLLISION)
        {
            if (pMarker->m_roofHeight < 65535.0f)
                vecPosition.z += 0.15f * CMaths::Sin(m_angleDiamond * PI / 180.0f);
            else
                vecPosition.z += 0.3f * CMaths::Sin(m_angleDiamond * PI / 180.0f);
        }

        if (nType == MARKER3D_ARROW || nType == MARKER3D_ARROW2 || nType == MARKER3D_CONE ||
            nType == MARKER3D_CONE_NO_COLLISION)
        {
            if (fCamRange < 25.0f)
            {
                if (fCamRange > 5.0f)
                    pMarker->m_fStdSize = fSize - fSize * 0.3f * (25.0f - fCamRange) / (25.0f - 5.0f);
                else
                    pMarker->m_fStdSize = fSize - fSize * 0.3f;
            }
            else
                pMarker->m_fStdSize = fSize;
        }

        if (nType != 3)
        {
            if (fCamRange < fSize + 12.0f)
            {
                if (fCamRange > fSize + 1.0f)
                    pMarker->rwColour.alpha = a * (1.0f - (fSize + 12.0f - fCamRange) * (1.0f - 0.65f) / 11.0f);
                else
                    pMarker->rwColour.alpha = a * 0.65f;
            }
            else
                pMarker->rwColour.alpha = a;
        }

        pMarker->m_fSize = pMarker->m_fStdSize - pMarker->m_fStdSize * fPulseFrac * CMaths::Sin(fSizeMult);

        if (pMarker->m_nRotateRate)
        {
            CVector vecBackUp = pMarker->m_mat.GetTranslate();
            pMarker->m_mat.RotateZ(CTimer::GetTimeStep() * pMarker->m_nRotateRate * PI / 180.0f);
            pMarker->m_mat.tx = vecBackUp.x;
            pMarker->m_mat.ty = vecBackUp.y;
            pMarker->SetZCoordinateIfNotUpToDate(vecBackUp.z);
        }

        if (nType == MARKER3D_ARROW || nType == MARKER3D_CYLINDER2 || nType == MARKER3D_CONE ||
            nType == MARKER3D_CONE_NO_COLLISION)
        {
            pMarker->m_mat.tx = vecPosition.x;
            pMarker->m_mat.ty = vecPosition.y;
            pMarker->SetZCoordinateIfNotUpToDate(vecPosition.z);
        }

        if (nType == MARKER3D_TORUS || nType == MARKER3D_TUBE)
        {
            pMarker->m_mat.tx = vecPosition.x;
            pMarker->m_mat.ty = vecPosition.y;
            if (nType == MARKER3D_TUBE && zCheck)
            {
                if (!pMarker->IsZCoordinateUpToDate())
                    pMarker->m_mat.tz = vecPosition.z;

                pMarker->UpdateZCoordinate(vecPosition, 10.0f);
            }
            else
            {
                pMarker->m_mat.tz = vecPosition.z;
            }
        }
        if (nType == MARKER3D_CYLINDER2)
        {
            bFoundWaterHeight = false;
            if (CWaterLevel::GetWaterLevelNoWaves(pMarker->m_mat.tx, pMarker->m_mat.ty, pMarker->m_mat.tz, &fWaterLevel,
                                                  NULL, NULL))
            {
                if (fWaterLevel >= pMarker->m_mat.tz)
                {
                    pMarker->m_mat.tz = fWaterLevel;
                    bFoundWaterHeight = true;
                }
            }

            if (!bFoundWaterHeight)
                pMarker->UpdateZCoordinate(vecTempPlayerPos, fSize);
        }

        pMarker->m_normal.x = normalX;
        pMarker->m_normal.y = normalY;
        pMarker->m_normal.z = normalZ;
        pMarker->m_bIsUsed = true;
        return pMarker;
    }
    else
    {
        if (pMarker->m_nIdentifier)
            pMarker->DeleteMarkerObject();

        pMarker->m_LastMapReadX = 30000;

        if (nType == MARKER3D_CONE || nType == MARKER3D_CONE_NO_COLLISION)
            vecPosition.z += 0.3f * CMaths::Sin(m_angleDiamond * PI / 180.0f);

        pMarker->m_mat.SetTranslate(vecPosition);
        pMarker->AddMarker(nIdentifier, nType, fSize, r, g, b, a, nPeriod, fPulseFrac, nRotRate);

        if (nType == MARKER3D_CYLINDER2)
        {
            bFoundWaterHeight = false;
            if (CWaterLevel::GetWaterLevelNoWaves(pMarker->m_mat.tx, pMarker->m_mat.ty, pMarker->m_mat.tz, &fWaterLevel,
                                                  NULL, NULL))
            {
                if (fWaterLevel >= pMarker->m_mat.tz)
                {
                    pMarker->m_mat.tz = fWaterLevel;
                    bFoundWaterHeight = true;
                }
            }

            if (!bFoundWaterHeight)
                pMarker->UpdateZCoordinate(vecTempPlayerPos, fSize);
        }

        pMarker->m_mat.UpdateRW();

        if (nType == MARKER3D_ARROW || nType == MARKER3D_ARROW2 || nType == MARKER3D_CONE ||
            nType == MARKER3D_CONE_NO_COLLISION)
        {
            if (fCamRange < 25.0f)
            {
                if (fCamRange > 5.0f)
                    pMarker->m_fStdSize = fSize - fSize * 0.3f * (25.0f - fCamRange) / (25.0f - 5.0f);
                else
                    pMarker->m_fStdSize = fSize - fSize * 0.3f;
            }
            else
                pMarker->m_fStdSize = fSize;
        }

        if (nType != 3)
        {
            if (fCamRange < fSize + 12.0f)
            {
                if (fCamRange > fSize + 1.0f)
                    pMarker->rwColour.alpha = a * (1.0f - (fSize + 12.0f - fCamRange) * (1.0f - 0.65f) / 11.0f);
                else
                    pMarker->rwColour.alpha = a * 0.65f;
            }
            else
                pMarker->rwColour.alpha = a;
        }
    }

    pMarker->m_normal.x = normalX;
    pMarker->m_normal.y = normalY;
    pMarker->m_normal.z = normalZ;
    pMarker->m_bIsUsed = true;

    return pMarker;
}

C3dMarker *C3dMarkers::PlaceMarkerSet(u_native nIdentifier, uint16 nType, CVector &vecPosition, float fSize, uint8 r,
                                      uint8 g, uint8 b, uint8 a, uint16 nPeriod, float fPulseFrac, int16 nRotRate)
{
    a = a / 3.0f;

    C3dMarker *pMarker = PlaceMarker(nIdentifier, nType, vecPosition, fSize, r, g, b, a, nPeriod, fPulseFrac, 1, 0.0f,
                                     0.0f, 0.0f, false);

    return pMarker;
}

void CCheckpoint::Render()
{
    switch (m_nType)
    {
    case CHECKPOINT_TUBE:
    case CHECKPOINT_ENDTUBE:
    case CHECKPOINT_EMPTYTUBE:
    {
        float fWaterLevel;
        bool zCheck = true;

        if (CWaterLevel::GetWaterLevelNoWaves(m_pos.x, m_pos.y, m_pos.z, &fWaterLevel, NULL, NULL))
        {
            if (fWaterLevel >= m_pos.z)
            {
                m_pos.z = fWaterLevel;
                zCheck = false;
            }
        }

        Int32 arrowRed = 255;
        Int32 arrowGreen = 64;
        Int32 arrowBlue = 64;
        Int32 arrowAlpha = 255;

        Int32 cylinderRed = rwColour.red;
        Int32 cylinderGreen = rwColour.green;
        Int32 cylinderBlue = rwColour.blue;
        Int32 cylinderAlpha = rwColour.alpha;

        bool bRenderArrow = true;

        CVector aPos = m_pos;
        aPos.z += 3.0f;
        if (m_nType == CHECKPOINT_ENDTUBE)
        {
            bRenderArrow = false;
            RwRenderStateSet(rwRENDERSTATETEXTURERASTER, RwTextureGetRaster(gpFinishFlagTex));
            RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)FALSE);
            RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
            RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);
            RwRenderStateSet(rwRENDERSTATETEXTUREADDRESS, (void *)rwTEXTUREADDRESSWRAP);

            RwV3d ScreenCoors;
            float ScaleX, ScaleY;

            if (CSprite::CalcScreenCoors(aPos, &ScreenCoors, &ScaleX, &ScaleY, false, true))
            {
                CSprite::RenderOneXLUSprite(ScreenCoors.x, ScreenCoors.y, ScreenCoors.z, m_fSize * ScaleX * 0.5f,
                                            m_fSize * ScaleY * 0.5f, rwColour.red, rwColour.green, rwColour.blue, 255,
                                            1.0f / ScreenCoors.z, rwColour.alpha, 0, 0, 0.0f, 0.0f);
            }

            RwRenderStateSet(rwRENDERSTATETEXTURERASTER, NULL);
            RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)TRUE);
            RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
            RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)FALSE);
        }

        C3dMarkers::PlaceMarker(m_nIdentifier, MARKER3D_TUBE, m_pos, m_fSize * 1.5f, cylinderRed, cylinderGreen,
                                cylinderBlue, cylinderAlpha, m_nPulsePeriod, m_fPulseFraction, 1, 0.0f, 0.0f, 0.0f,
                                zCheck);

        if (bRenderArrow)
        {
            if (m_nType == CHECKPOINT_TUBE)
            {
                C3dMarkers::DirectionArrowSet(m_pos, m_fSize / 1.6f, arrowRed, arrowGreen, arrowBlue, arrowAlpha,
                                              -m_pointDir.x, -m_pointDir.y, -m_pointDir.z);
            }
        }
        break;
    }
    case CHECKPOINT_TORUS:
        if ((FindPlayerCoors(-1) - m_pos).Magnitude() >= 2.0f * m_fSize)
        {
            C3dMarkers::PlaceMarker(m_nIdentifier, MARKER3D_TORUS, m_pos, m_fSize, rwColour.red, rwColour.green,
                                    rwColour.blue, rwColour.alpha, m_nPulsePeriod, m_fPulseFraction, m_nRotateRate,
                                    m_pointDir.x, m_pointDir.y, m_pointDir.z, false);
        }
        break;
    case CHECKPOINT_TORUSTHROUGH:
    {
        CVector pos;
        for (int32 i = 1; i < 4; i++)
        {
            pos = m_pos + (float)i * m_pointDir * m_multiSize;
            C3dMarkers::PlaceMarker(m_nIdentifier, MARKER3D_TORUS, pos, m_fSize, rwColour.red, rwColour.green,
                                    rwColour.blue, rwColour.alpha - 16 * i, m_nPulsePeriod, m_fPulseFraction,
                                    m_nRotateRate, m_pointDir.x, m_pointDir.y, m_pointDir.z, false);
        }
    }
    case CHECKPOINT_TORUS_NOFADE:
    case CHECKPOINT_TORUSROT:
    case CHECKPOINT_TORUS_UPDOWN:
    case CHECKPOINT_TORUS_DOWN:
        C3dMarkers::PlaceMarker(m_nIdentifier, MARKER3D_TORUS, m_pos, m_fSize, rwColour.red, rwColour.green,
                                rwColour.blue, rwColour.alpha, m_nPulsePeriod, m_fPulseFraction, m_nRotateRate,
                                m_pointDir.x, m_pointDir.y, m_pointDir.z, false);
        break;
    }
}

void CCheckpoints::Init()
{
    for (int32 i = 0; i < MAX_NUM_CHECKPOINTS; i++)
    {
        m_aCheckPtArray[i].m_nType = 257;
        m_aCheckPtArray[i].m_bIsUsed = false;
        m_aCheckPtArray[i].m_nIdentifier = 0;
        m_aCheckPtArray[i].rwColour.red = 255;
        m_aCheckPtArray[i].rwColour.green = 255;
        m_aCheckPtArray[i].rwColour.blue = 255;
        m_aCheckPtArray[i].rwColour.alpha = 255;
        m_aCheckPtArray[i].m_nPulsePeriod = 1024;
        m_aCheckPtArray[i].m_nRotateRate = 5;
        m_aCheckPtArray[i].m_pos = CVector(0.0f, 0.0f, 0.0f);
        m_aCheckPtArray[i].m_pointDir = CVector(0.0f, 0.0f, 0.0f);
        m_aCheckPtArray[i].m_fPulseFraction = 0.25f;
        m_aCheckPtArray[i].m_fSize = 1.0f;
        m_aCheckPtArray[i].m_fCameraRange = 0.0f;
        m_aCheckPtArray[i].m_multiSize = 0.0f;
        m_aCheckPtArray[i].m_rotFlag = true;
    }

    NumActiveCPts = 0;
}

void CCheckpoints::Shutdown()
{
}

void CCheckpoints::Update()
{
    CVector playerPos = FindPlayerCoors(-1);

    for (int32 i = 0; i < MAX_NUM_CHECKPOINTS; i++)
    {
        if (m_aCheckPtArray[i].m_nType == 5)
        {
            if (m_aCheckPtArray[i].m_multiSize > 0.5f && m_aCheckPtArray[i].m_rotFlag)
                m_aCheckPtArray[i].m_rotFlag = false;
            if (m_aCheckPtArray[i].m_multiSize < -0.5f && !m_aCheckPtArray[i].m_rotFlag)
                m_aCheckPtArray[i].m_rotFlag = true;
            m_aCheckPtArray[i].m_multiSize = m_aCheckPtArray[i].m_rotFlag ? 0.1f : -0.1f;

            m_aCheckPtArray[i].m_pointDir.x += m_aCheckPtArray[i].m_multiSize;
            m_aCheckPtArray[i].m_pointDir.y += m_aCheckPtArray[i].m_multiSize;
            m_aCheckPtArray[i].m_pointDir.z += m_aCheckPtArray[i].m_multiSize;
            m_aCheckPtArray[i].m_pointDir.Normalise();
        }

        if (m_aCheckPtArray[i].m_nType == 6)
        {
            if (m_aCheckPtArray[i].m_multiSize > 0.75f && m_aCheckPtArray[i].m_rotFlag)
                m_aCheckPtArray[i].m_rotFlag = false;
            if (m_aCheckPtArray[i].m_multiSize < 0.0f && !m_aCheckPtArray[i].m_rotFlag)
                m_aCheckPtArray[i].m_rotFlag = true;
            m_aCheckPtArray[i].m_multiSize += m_aCheckPtArray[i].m_rotFlag ? 0.01f : -0.01f;

            if (m_aCheckPtArray[i].m_multiSize < 0.0f)
                m_aCheckPtArray[i].m_nType = 257;
        }
        if (m_aCheckPtArray[i].m_nType == 7)
        {
            float x = playerPos.x - m_aCheckPtArray[i].m_pos.x;
            float y = playerPos.y - m_aCheckPtArray[i].m_pos.y;
            x = ABS(x);
            y = ABS(y);
            if (x * x + y * y <= m_aCheckPtArray[i].m_fSize * m_aCheckPtArray[i].m_fSize)
            {
                m_aCheckPtArray[i].m_nType = 8;
                m_aCheckPtArray[i].m_multiSize = -0.1f;
            }
            else
            {
                if (m_aCheckPtArray[i].m_multiSize > 0.2f && m_aCheckPtArray[i].m_rotFlag)
                    m_aCheckPtArray[i].m_rotFlag = false;
                if (m_aCheckPtArray[i].m_multiSize < -0.2f && !m_aCheckPtArray[i].m_rotFlag)
                    m_aCheckPtArray[i].m_rotFlag = true;
                m_aCheckPtArray[i].m_multiSize += m_aCheckPtArray[i].m_rotFlag ? 0.02f : -0.02f;

                m_aCheckPtArray[i].m_pos.z += m_aCheckPtArray[i].m_multiSize;
            }
        }
        if (m_aCheckPtArray[i].m_nType == 8)
        {
            float x = playerPos.x - m_aCheckPtArray[i].m_pos.x;
            float y = playerPos.y - m_aCheckPtArray[i].m_pos.y;
            x = ABS(x);
            y = ABS(y);
            if (x * x + y * y > m_aCheckPtArray[i].m_fSize * m_aCheckPtArray[i].m_fSize)
            {
                m_aCheckPtArray[i].m_nType = 7;
                m_aCheckPtArray[i].m_rotFlag = true;
                m_aCheckPtArray[i].m_multiSize = 0.02f;
            }

            if (m_aCheckPtArray[i].m_pos.z > playerPos.z - 0.75f)
                m_aCheckPtArray[i].m_pos.z += m_aCheckPtArray[i].m_multiSize;
        }
    }
}

void CCheckpoints::UpdatePos(uint32 nIdentifier, CVector &newPos)
{
    for (int32 i = 0; i < MAX_NUM_CHECKPOINTS; i++)
    {
        if (m_aCheckPtArray[i].m_nIdentifier == nIdentifier)
        {
            m_aCheckPtArray[i].m_pos.x = newPos.x;
            m_aCheckPtArray[i].m_pos.y = newPos.y;
            switch (m_aCheckPtArray[i].m_nType)
            {
            case 7:
                m_aCheckPtArray[i].m_pos.z = newPos.z + m_aCheckPtArray[i].m_multiSize;
                break;
            case 8:
                break;
            default:
                m_aCheckPtArray[i].m_pos.z = newPos.z;
                break;
            }
            return;
        }
    }
}

void CCheckpoints::SetHeading(uint32 nIdentifier, float fHeading)
{
    for (int32 i = 0; i < MAX_NUM_CHECKPOINTS; i++)
    {
        if (m_aCheckPtArray[i].m_nIdentifier == nIdentifier)
        {
            CVector *pVec = &m_aCheckPtArray[i].m_pointDir;
            float fZTimesA = fHeading;

            pVec->x = cos(fHeading * PI / 180.0f);
            pVec->y = sin(fHeading * PI / 180.0f);
            pVec->Normalise();

            return;
        }
    }
}

void CCheckpoints::Render()
{
    CCheckpoint *pCP;

    for (int32 i = 0; i < MAX_NUM_CHECKPOINTS; i++)
    {
        if (m_aCheckPtArray[i].m_bIsUsed)
        {
            m_aCheckPtArray[i].Render();
        }
    }

    RwRenderStateSet(rwRENDERSTATECULLMODE, (void *)rwCULLMODECULLBACK);
}

CCheckpoint *CCheckpoints::PlaceMarker(uint32 nIdentifier, uint16 nType, CVector &vecPosition, CVector &pointDir,
                                       float fSize, uint8 r, uint8 g, uint8 b, uint8 a, uint16 nPeriod,
                                       float fPulseFrac, int16 nRotRate)
{
    const CVector vecTempPlayerPos = FindPlayerCentreOfWorld(0);
    CCheckpoint *pCP = NULL;
    float dist;
    int32 i;

    float fCamRange = CMaths::Sqrt((vecPosition.x - vecTempPlayerPos.x) * (vecPosition.x - vecTempPlayerPos.x) +
                                   (vecPosition.y - vecTempPlayerPos.y) * (vecPosition.y - vecTempPlayerPos.y));

    for (i = 0; i < MAX_NUM_CHECKPOINTS; i++)
    {
        if (m_aCheckPtArray[i].m_bIsUsed && m_aCheckPtArray[i].m_nIdentifier == nIdentifier)
        {
            pCP = &m_aCheckPtArray[i];

            if (nType == CHECKPOINT_TORUS || nType == CHECKPOINT_TORUSROT || nType == CHECKPOINT_TORUS_UPDOWN)
            {
                dist = CMaths::Sqrt((vecPosition.x - FindPlayerCoors(-1).x) * (vecPosition.x - FindPlayerCoors(-1).x) +
                                    (vecPosition.y - FindPlayerCoors(-1).y) * (vecPosition.y - FindPlayerCoors(-1).y));

                if (dist < 2.0f)
                {
                    if (nType == CHECKPOINT_TORUS_UPDOWN)
                        nType = CHECKPOINT_TORUS_DOWN;
                    else
                        nType = CHECKPOINT_TORUSTHROUGH;
                }
            }
            break;
        }
    }

    if (pCP == NULL)
    {
        for (i = 0; i < MAX_NUM_CHECKPOINTS; i++)
        {
            if (m_aCheckPtArray[i].m_nType == 257)
            {
                pCP = &m_aCheckPtArray[i];
                break;
            }
        }

        if (pCP == NULL)
        {
            for (i = 0; i < MAX_NUM_CHECKPOINTS; i++)
            {
                if (fCamRange < m_aCheckPtArray[i].m_fCameraRange)
                {
                    if (pCP == NULL || m_aCheckPtArray[i].m_fCameraRange > pCP->m_fCameraRange)
                        pCP = &m_aCheckPtArray[i];
                }
            }

            if (pCP == NULL)
                return NULL;

            pCP->m_nType = 257;
        }
    }

    pCP->m_fCameraRange = fCamRange;
    pCP->m_fSize = fSize;
    pCP->rwColour.red = r;
    pCP->rwColour.green = g;
    pCP->rwColour.blue = b;
    pCP->rwColour.alpha = a;
    pCP->m_nRotateRate = nRotRate;
    pCP->m_pos = vecPosition;
    pCP->m_pointDir = pointDir;
    pCP->m_bIsUsed = true;
    pCP->m_nIdentifier = nIdentifier;
    pCP->m_nType = nType;
    pCP->m_nPulsePeriod = nPeriod;
    pCP->m_fPulseFraction = fPulseFrac;
    pCP->m_pointDir -= pCP->m_pos;
    pCP->m_pointDir.Normalise();

    return pCP;
}

void CCheckpoints::DeleteCP(uint32 nIdentifier, uint16 nType)
{
    CCheckpoint *pCP;

    for (int32 i = 0; i < MAX_NUM_CHECKPOINTS; i++)
    {
        if (m_aCheckPtArray[i].m_bIsUsed)
        {
            if (m_aCheckPtArray[i].m_nIdentifier == nIdentifier && m_aCheckPtArray[i].m_nType == nType)
            {
                m_aCheckPtArray[i].m_bIsUsed = false;
                m_aCheckPtArray[i].m_nType = 257;
                m_aCheckPtArray[i].m_nIdentifier = 0;
            }
        }
    }
}

CScreenDefinition Screens8Track[2] = {{-1331.953f, -221.898f, 1079.141f, -1331.953f, -189.898f, 1079.141f, -1331.953f,
                                       -189.898f, 1067.141f, -1331.953f, -221.898f, 1067.141f},
                                      {-1479.345f, -189.969f, 1079.141f, -1479.345f, -221.969f, 1079.141f, -1479.345f,
                                       -221.969f, 1067.141f, -1479.345f, -189.969f, 1067.141f}};

RwRaster *CMirrors::pBuffer;
RwRaster *CMirrors::pZBuffer;
RwRaster *CMirrors::reflBuffer[2];
float CMirrors::MirrorV;
CVector CMirrors::MirrorNormal;
Int32 CMirrors::TypeOfMirror;
UInt32 CMirrors::MirrorFlags;
bool CMirrors::bRenderingReflection;
bool CMirrors::d3dRestored;
bool bFudgeNow;

void CMirrors::Init()
{
    TypeOfMirror = MIRTYPE_NONE;
    MirrorFlags = MIRROR_FLAGS_NONE;
}

void CMirrors::ShutDown()
{
    if (pBuffer)
    {
        RwRasterDestroy(pBuffer);
        pBuffer = NULL;
    }
    if (pZBuffer)
    {
        RwRasterDestroy(pZBuffer);
        pZBuffer = NULL;
    }
}

void CMirrors::BeforeConstructRenderList()
{
    bool bMirrorsGoingOn;
    CMirrorAttributeZone *pMirrorZone;

    if (d3dRestored)
    {
        d3dRestored = false;
        Init();
    }

    CVehicle *pPlayerVehicle = FindPlayerVehicle(-1, false);

    if (pPlayerVehicle && (pPlayerVehicle->GetVehicleType() == VEHICLE_TYPE_HELI ||
                           pPlayerVehicle->GetVehicleType() == VEHICLE_TYPE_PLANE))
    {
        pMirrorZone = NULL;
    }
    else
    {
        pMirrorZone = CCullZones::FindMirrorAttributesForCoors(TheCamera.GetPosition());
    }

    bMirrorsGoingOn = false;
    if (pMirrorZone)
    {
        if (pMirrorZone->Flags & 2)
        {
            for (Int32 S = 0; S < 2; S++)
            {
                TheCamera.m_bMirrorActive = false;
                if (TheCamera.IsSphereVisible(
                        CVector(
                            (Screens8Track[S].x1 + Screens8Track[S].x2 + Screens8Track[S].x3 + Screens8Track[S].x4) *
                                0.25f,
                            (Screens8Track[S].y1 + Screens8Track[S].y2 + Screens8Track[S].y3 + Screens8Track[S].y4) *
                                0.25f,
                            (Screens8Track[S].z1 + Screens8Track[S].z2 + Screens8Track[S].z3 + Screens8Track[S].z4) *
                                0.25f),
                        8.0f))
                {
                    bMirrorsGoingOn = true;
                }
            }
        }
        else
        {
            bMirrorsGoingOn = true;
        }
    }

    if (bMirrorsGoingOn)
    {
        MirrorV = pMirrorZone->MirrorV;
        MirrorNormal = CVector(pMirrorZone->MirrorNormalX / 100.0f, pMirrorZone->MirrorNormalY / 100.0f,
                               pMirrorZone->MirrorNormalZ / 100.0f);
        MirrorFlags = pMirrorZone->Flags;

        if (ABS(MirrorNormal.z) > 0.7f)
            TypeOfMirror = MIRTYPE_FLOOR;
        else
            TypeOfMirror = MIRTYPE_WALL;

        CreateBuffer();
    }
    else
    {
        Init();
    }

    if (MirrorFlags & MIRROR_FLAGS_SCREENS_1 || bFudgeNow)
    {
        CMatrix CamMatrix;
        BuildCameraMatrixForScreens(&CamMatrix);
        TheCamera.DealWithMirrorBeforeConstructRenderList(bMirrorsGoingOn, MirrorNormal, MirrorV, &CamMatrix);
    }
    else
    {
        TheCamera.DealWithMirrorBeforeConstructRenderList(bMirrorsGoingOn, MirrorNormal, MirrorV, NULL);
    }
}

void CMirrors::BeforeMainRender()
{
    if (TypeOfMirror)
    {
        RwRaster *OldRaster = RwCameraGetRaster(Scene.camera);
        RwRaster *OldZRaster = RwCameraGetZRaster(Scene.camera);
        RwCameraSetRaster(Scene.camera, pBuffer);
        RwCameraSetZRaster(Scene.camera, pZBuffer);

        TheCamera.SetCameraUpForMirror();

        CRGBA ClearColor(0, 0, 0, 255);

        RwCameraClear(Scene.camera, &ClearColor, rwCAMERACLEARIMAGE | rwCAMERACLEARZ);

        Scene.camera->viewWindow.y = -Scene.camera->viewWindow.y;

        if (!RsCameraBeginUpdate(Scene.camera))
            return;
        {
            bRenderingReflection = true;
            DefinedState();

            RenderScene(true);

            CVisibilityPlugins::RenderWeaponPedsForPC();
            CVisibilityPlugins::ResetWeaponPedsForPC();

            bRenderingReflection = false;

            RwCameraEndUpdate(Scene.camera);

            RwCameraSetRaster(Scene.camera, OldRaster);
            RwCameraSetZRaster(Scene.camera, OldZRaster);

            TheCamera.RestoreCameraAfterMirror();
        }
    }
}

void CMirrors::RenderReflections()
{
    if (MobileSettings::Get(MS_CarReflections) >= 2)
        CreateBuffer();

    if (MobileSettings::Get(MS_CarReflections) >= 2 && FindPlayerPed(-1) && reflBuffer[0])
    {
#ifdef GTASA_WINDOWS
        float radius = MobileSettings::Get(MS_CarReflections) == 2 ? 48.0f : 80.0f;
#else
        static float radius = MobileSettings::Get(MS_CarReflections) == 2 ? 40.0f : 60.0f;
#endif
        TheCamera.SetToSphereMap(radius);

        Int32 lastType = TypeOfMirror;

        TypeOfMirror = MIRTYPE_SPHEREMAP;
        RwRaster *OldRaster = RwCameraGetRaster(Scene.camera);
        RwRaster *OldZRaster = RwCameraGetZRaster(Scene.camera);

        RwCameraSetRaster(Scene.camera, reflBuffer[0]);
        RwCameraSetZRaster(Scene.camera, reflBuffer[1]);

        emu_SetRenderingSphere(NULL, true);

#ifdef SAMP_BUILD
        CRGBA ClearColor(RQMax<uint16>(CTimeCycle::GetSkyTopRed(), 12), RQMax<uint16>(CTimeCycle::GetSkyTopGreen(), 12),
                         RQMax<uint16>(CTimeCycle::GetSkyTopBlue(), 16), 255);
#else
        CRGBA ClearColor(RQMax<uint16>(CTimeCycle::GetSkyTopRed(), 64), RQMax<uint16>(CTimeCycle::GetSkyTopGreen(), 64),
                         RQMax<uint16>(CTimeCycle::GetSkyTopBlue(), 64), 255);
#endif

        RwCameraClear(Scene.camera, &ClearColor, rwCAMERACLEARIMAGE | rwCAMERACLEARZ);

        if (!RsCameraBeginUpdate(Scene.camera))
        {
            emu_SetRenderingSphere(NULL, false);
            TheCamera.SetToSphereMap(0.0f);
            return;
        }

        float backFar = Scene.camera->farPlane;
        float backFog = Scene.camera->fogPlane;

        Scene.camera->fogPlane = radius * 0.75f;
        Scene.camera->farPlane = radius;

        bRenderingReflection = true;

        CVector reflPosition;

        if (CCutsceneMgr::IsCutsceneRunning())
        {
            reflPosition = TheCamera.GetPosition();
        }
        else
        {
            FindPlayerPed(-1)->GetBonePosition(reflPosition, BONETAG_NECK, false);
            reflPosition.z -= 2.0f;
        }

        emu_SetCameraPosition((GLfloat *)&reflPosition);
        DefinedState();

        CRenderer::ConstructReflectionList();
        RenderScene(false);

        CBirds::Render();

        bRenderingReflection = false;

        RwCameraEndUpdate(Scene.camera);

        emu_SetRenderingSphere(NULL, false);

        RwCameraSetRaster(Scene.camera, OldRaster);
        RwCameraSetZRaster(Scene.camera, OldZRaster);

        TypeOfMirror = lastType;
        TheCamera.SetToSphereMap(0.0f);

        Scene.camera->farPlane = backFar;
        Scene.camera->fogPlane = backFog;
    }
}

void CMirrors::RenderReflBuffer(bool hidden)
{
    if (reflBuffer[0] && MobileSettings::Get(MS_CarReflections) >= 2)
    {
        RwV2d vx[2] = {{0.68f, 0.02f}, {0.98f, 0.32f}};

        RwCamera *camera = RwCameraGetCurrentCamera();

        RwRaster *camRas = RwCameraGetRaster(camera);
        RwReal crw = RwRasterGetWidth(camRas);
        RwReal crh = RwRasterGetHeight(camRas);

        RwReal recipCamZ = 1.0f / RwCameraGetNearClipPlane(camera);

        RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDZERO);
        RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDONE);
        RwRenderStateSet(rwRENDERSTATETEXTUREFILTER, (void *)rwFILTERLINEAR);
        RwRenderStateSet(rwRENDERSTATETEXTURERASTER, reflBuffer[0]);

        if (hidden)
        {
            Im2DRenderQuad(crw * vx[0].x, crh * vx[0].y, crw * vx[0].x, crh * vx[0].y, RwIm2DGetNearScreenZ(),
                           recipCamZ, 0.0f);
        }
        else
        {
            Im2DRenderQuad(crw * vx[0].x, crh * vx[0].y, crw * vx[1].x, crh * vx[1].y, RwIm2DGetNearScreenZ(),
                           recipCamZ, 0.0f);
        }

        RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
        RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
    }
}

void CMirrors::CreateBuffer()
{
    if (pBuffer == NULL)
    {
        Int32 depth = RwRasterGetDepth(RwCameraGetRaster(Scene.camera));

        bool bBuffersAllocated = false;

        if (g_fx.GetFxQuality() >= FX_QUALITY_MEDIUM)
        {
            pBuffer = RwRasterCreate(1024, 512, depth, rwRASTERTYPECAMERATEXTURE);
            if (pBuffer)
            {
                pZBuffer = RwRasterCreate(1024, 512, depth, rwRASTERTYPEZBUFFER);
                if (pZBuffer)
                {
                    bBuffersAllocated = true;
                }
                else
                {
                    RwRasterDestroy(pBuffer);
                    pBuffer = NULL;
                }
            }
        }

        if (!bBuffersAllocated)
        {
            pBuffer = RwRasterCreate(512, 256, depth, rwRASTERTYPECAMERATEXTURE);
            pZBuffer = RwRasterCreate(512, 256, depth, rwRASTERTYPEZBUFFER);
        }
    }

    int needReflBuffer = 0;
    if (MobileSettings::Get(MS_CarReflections) == 2)
        needReflBuffer = 256;
    if (MobileSettings::Get(MS_CarReflections) == 3)
#ifdef GTASA_WINDOWS
        needReflBuffer = 1024;
#else
        needReflBuffer = 512;
#endif

    if (needReflBuffer && (reflBuffer[0] == NULL || RwRasterGetHeight(reflBuffer[0]) != needReflBuffer))
    {
        Int32 depth = RwRasterGetDepth(RwCameraGetRaster(Scene.camera));

        if (reflBuffer[0])
        {
            RwRasterDestroy(reflBuffer[0]);
            RwRasterDestroy(reflBuffer[1]);
        }

        reflBuffer[0] = RwRasterCreate(needReflBuffer, needReflBuffer, depth, rwRASTERTYPECAMERATEXTURE);
        reflBuffer[1] = RwRasterCreate(needReflBuffer, needReflBuffer, depth, rwRASTERTYPEZBUFFER);
    }
    else if (!needReflBuffer && reflBuffer[0])
    {
        RwRasterDestroy(reflBuffer[0]);
        RwRasterDestroy(reflBuffer[1]);
        reflBuffer[0] = NULL;
        reflBuffer[1] = NULL;
    }
}

static RwImVertexIndex MirrorIndex[6] = {0, 1, 2, 0, 2, 3};
static RwIm2DVertex MirrorVertex[4];

void CMirrors::RenderMirrorBuffer(bool withZ)
{
    if (TypeOfMirror == MIRTYPE_NONE)
        return;

    float ScreenWidth = RwRasterGetWidth(RwCameraGetRaster(Scene.camera));
    float ScreenHeight = RwRasterGetHeight(RwCameraGetRaster(Scene.camera));

    DefinedState();

    RwRenderStateSet(rwRENDERSTATETEXTUREFILTER, (void *)rwFILTERLINEAR);
    RwRenderStateSet(rwRENDERSTATEFOGENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, pBuffer);

    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDONE);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDZERO);

    if (MirrorFlags & MIRROR_FLAGS_SCREENS_1 || bFudgeNow)
    {
        if (!withZ)
            return;

        RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)TRUE);
        RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
        RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)FALSE);
        RwRenderStateSet(rwRENDERSTATEFOGENABLE, (void *)TRUE);

        Int32 NumScreens = 2;
        CScreenDefinition *pScreenDefs = Screens8Track;

        // The Screen loop is unrolled only when its body costs less than LLVM's full-unroll threshold, and indexing
        // pScreenDefs[Screen] (or Screens8Track[Screen]) costs a few instructions too many (it unrolls with
        // -unroll-threshold=157). Stepping the pointer gives the original's code on both builds (armv7 and arm64,
        // whose cost models differ), the indexed forms on neither; and the local pointer only has a use if it's
        // stepped (#936).
        for (Int32 Screen = 0; Screen < NumScreens; Screen++, pScreenDefs++)
        {
            RwIm3DVertexSetPos(&TempVertexBuffer.m_3d[0], pScreenDefs->x1, pScreenDefs->y1, pScreenDefs->z1);
            RwIm3DVertexSetPos(&TempVertexBuffer.m_3d[1], pScreenDefs->x2, pScreenDefs->y2, pScreenDefs->z2);
            RwIm3DVertexSetPos(&TempVertexBuffer.m_3d[2], pScreenDefs->x3, pScreenDefs->y3, pScreenDefs->z3);
            RwIm3DVertexSetPos(&TempVertexBuffer.m_3d[3], pScreenDefs->x4, pScreenDefs->y4, pScreenDefs->z4);
            RwIm3DVertexSetRGBA(&TempVertexBuffer.m_3d[0], 255, 255, 255, 255);
            RwIm3DVertexSetRGBA(&TempVertexBuffer.m_3d[1], 255, 255, 255, 255);
            RwIm3DVertexSetRGBA(&TempVertexBuffer.m_3d[2], 255, 255, 255, 255);
            RwIm3DVertexSetRGBA(&TempVertexBuffer.m_3d[3], 255, 255, 255, 255);
            RwIm3DVertexSetU(&TempVertexBuffer.m_3d[0], 0.0f);
            RwIm3DVertexSetV(&TempVertexBuffer.m_3d[0], 0.0f);
            RwIm3DVertexSetU(&TempVertexBuffer.m_3d[1], 1.0f);
            RwIm3DVertexSetV(&TempVertexBuffer.m_3d[1], 0.0f);
            RwIm3DVertexSetU(&TempVertexBuffer.m_3d[2], 1.0f);
            RwIm3DVertexSetV(&TempVertexBuffer.m_3d[2], 1.0f);
            RwIm3DVertexSetU(&TempVertexBuffer.m_3d[3], 0.0f);
            RwIm3DVertexSetV(&TempVertexBuffer.m_3d[3], 1.0f);
            // Two indices a pass: a one-index loop becomes a memcpy (loop idiom), copied through a d register. C's
            // location list (1, 0, 1 over the same ranges as the original's) and the second copy's lack of rows agree
            for (Int32 C = 0; C < 3; C++)
            {
                TempBufferRenderIndexList[C * 2] = MirrorIndex[C * 2];
                TempBufferRenderIndexList[C * 2 + 1] = MirrorIndex[C * 2 + 1];
            }
            TempBufferIndicesStored = 6;
            TempBufferVerticesStored = 4;
            if (RwIm3DTransform(TempVertexBuffer.m_3d, 4, NULL, rwIM3D_VERTEXUV))
            {
                RwIm3DRenderIndexedPrimitive(rwPRIMTYPETRILIST, TempBufferRenderIndexList, TempBufferIndicesStored);
                RwIm3DEnd();
            }
        }
    }
    else
    {
        if (withZ)
            return;

        RwIm2DVertexSetScreenX(&MirrorVertex[0], 0.0f);
        RwIm2DVertexSetScreenY(&MirrorVertex[0], 0.0f);
        RwIm2DVertexSetScreenZ(&MirrorVertex[0], RwIm2DGetNearScreenZ());
        RwIm2DVertexSetRecipCameraZ(&MirrorVertex[0], 1.0f / RwCameraGetNearClipPlane(Scene.camera));
        RwIm2DVertexSetU(&MirrorVertex[0], 1.0f, 1.0f / RwCameraGetNearClipPlane(Scene.camera));
        RwIm2DVertexSetV(&MirrorVertex[0], 0.0f, 1.0f / RwCameraGetNearClipPlane(Scene.camera));
        RwIm2DVertexSetIntRGBA(&MirrorVertex[0], 220, 220, 255, 255);

        RwIm2DVertexSetScreenX(&MirrorVertex[1], 0.0f);
        RwIm2DVertexSetScreenY(&MirrorVertex[1], ScreenHeight);
        RwIm2DVertexSetScreenZ(&MirrorVertex[1], RwIm2DGetNearScreenZ());
        RwIm2DVertexSetRecipCameraZ(&MirrorVertex[1], 1.0f / RwCameraGetNearClipPlane(Scene.camera));
        RwIm2DVertexSetU(&MirrorVertex[1], 1.0f, 1.0f / RwCameraGetNearClipPlane(Scene.camera));
        RwIm2DVertexSetV(&MirrorVertex[1], 1.0f, 1.0f / RwCameraGetNearClipPlane(Scene.camera));
        RwIm2DVertexSetIntRGBA(&MirrorVertex[1], 220, 220, 255, 255);

        RwIm2DVertexSetScreenX(&MirrorVertex[2], ScreenWidth);
        RwIm2DVertexSetScreenY(&MirrorVertex[2], ScreenHeight);
        RwIm2DVertexSetScreenZ(&MirrorVertex[2], RwIm2DGetNearScreenZ());
        RwIm2DVertexSetRecipCameraZ(&MirrorVertex[2], 1.0f / RwCameraGetNearClipPlane(Scene.camera));
        RwIm2DVertexSetU(&MirrorVertex[2], 0.0f, 1.0f / RwCameraGetNearClipPlane(Scene.camera));
        RwIm2DVertexSetV(&MirrorVertex[2], 1.0f, 1.0f / RwCameraGetNearClipPlane(Scene.camera));
        RwIm2DVertexSetIntRGBA(&MirrorVertex[2], 220, 220, 255, 255);

        RwIm2DVertexSetScreenX(&MirrorVertex[3], ScreenWidth);
        RwIm2DVertexSetScreenY(&MirrorVertex[3], 0.0f);
        RwIm2DVertexSetScreenZ(&MirrorVertex[3], RwIm2DGetNearScreenZ());
        RwIm2DVertexSetRecipCameraZ(&MirrorVertex[3], 1.0f / RwCameraGetNearClipPlane(Scene.camera));
        RwIm2DVertexSetU(&MirrorVertex[3], 0.0f, 1.0f / RwCameraGetNearClipPlane(Scene.camera));
        RwIm2DVertexSetV(&MirrorVertex[3], 0.0f, 1.0f / RwCameraGetNearClipPlane(Scene.camera));
        RwIm2DVertexSetIntRGBA(&MirrorVertex[3], 220, 220, 255, 255);

        RwIm2DRenderIndexedPrimitive_BUGFIX(rwPRIMTYPETRILIST, MirrorVertex, 4, MirrorIndex, 6);
    }

    if ((TheCamera.GetPosition() - CVector(216.0f, -42.0f, 1003.0f)).Magnitude() < 50.0f)
    {
        RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)TRUE);
        RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)FALSE);
        RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDZERO);
        RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDONE);

        RwIm3DVertexSetPos(&TempVertexBuffer.m_3d[0], 216.0f, -45.0f, 1000.0f);
        RwIm3DVertexSetPos(&TempVertexBuffer.m_3d[1], 216.0f, -45.0f, 1006.0f);
        RwIm3DVertexSetPos(&TempVertexBuffer.m_3d[2], 216.0f, -39.0f, 1006.0f);
        RwIm3DVertexSetPos(&TempVertexBuffer.m_3d[3], 216.0f, -39.0f, 1000.0f);
        RwIm3DVertexSetRGBA(&TempVertexBuffer.m_3d[0], 255, 255, 255, 255);
        RwIm3DVertexSetRGBA(&TempVertexBuffer.m_3d[1], 255, 255, 255, 255);
        RwIm3DVertexSetRGBA(&TempVertexBuffer.m_3d[2], 255, 255, 255, 255);
        RwIm3DVertexSetRGBA(&TempVertexBuffer.m_3d[3], 255, 255, 255, 255);
        RwIm3DVertexSetU(&TempVertexBuffer.m_3d[0], 0.0f);
        RwIm3DVertexSetV(&TempVertexBuffer.m_3d[0], 0.0f);
        RwIm3DVertexSetU(&TempVertexBuffer.m_3d[1], 1.0f);
        RwIm3DVertexSetV(&TempVertexBuffer.m_3d[1], 0.0f);
        RwIm3DVertexSetU(&TempVertexBuffer.m_3d[2], 1.0f);
        RwIm3DVertexSetV(&TempVertexBuffer.m_3d[2], 1.0f);
        RwIm3DVertexSetU(&TempVertexBuffer.m_3d[3], 0.0f);
        RwIm3DVertexSetV(&TempVertexBuffer.m_3d[3], 1.0f);
        for (Int32 C = 0; C < 3; C++)
        {
            TempBufferRenderIndexList[C * 2] = MirrorIndex[C * 2];
            TempBufferRenderIndexList[C * 2 + 1] = MirrorIndex[C * 2 + 1];
        }
        TempBufferIndicesStored = 6;
        TempBufferVerticesStored = 4;
        if (RwIm3DTransform(TempVertexBuffer.m_3d, 4, NULL, rwIM3D_VERTEXUV))
        {
            RwIm3DRenderIndexedPrimitive(rwPRIMTYPETRILIST, TempBufferRenderIndexList, TempBufferIndicesStored);
            RwIm3DEnd();
        }
    }

    RwRenderStateSet(rwRENDERSTATEFOGENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, NULL);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
}

void CMirrors::BuildCameraMatrixForScreens(CMatrix *pCamMatrix)
{
    Int32 TimeVal = (CTimer::GetTimeInMilliseconds() / 1000) % 32;
    Int32 TimeValSmall = CTimer::GetTimeInMilliseconds() % 1000;
    float Slide;

    switch (TimeVal)
    {
    case 0:
    case 1:
    case 2:
    case 3:
        Slide = TimeVal + (TimeValSmall / 1000.0f);
        BuildCamMatrix(pCamMatrix, CVector(Slide * 6.0f + -1249.3f, -224.5f, 1064.2f),
                       CVector(-1265.4f, -207.5f, 1053.2f));
        break;
    case 10:
    case 11:
    case 12:
    case 13:
        BuildCamMatrix(pCamMatrix, CVector(-1406.4f, -135.3f, 1045.65f), CVector(-1402.5f, -146.8f, 1043.1f));
        break;
    case 22:
    case 23:
    case 24:
    case 25:
        Slide = TimeVal - 22 + (TimeValSmall / 1000.0f);
        BuildCamMatrix(pCamMatrix, CVector(-1479.0f, -290.5f, 1099.54f),
                       CVector(-1428.0f, -256.7f, Slide * 3.0f + 1057.3f));
        break;
    default:
        pCamMatrix->SetRotateZOnly((CTimer::GetTimeInMilliseconds() & 16383) * (TWOPI / 16384.0f));
        pCamMatrix->SetTranslateOnly(-1397.0f, -219.0f, 1054.0f);
        break;
    }
}

void CMirrors::BuildCamMatrix(CMatrix *pCamMatrix, CVector Source, CVector Dest)
{
    pCamMatrix->SetTranslateOnly(Source);
    pCamMatrix->GetForward() = Dest - Source;
    pCamMatrix->GetForward().Normalise();
    pCamMatrix->GetUp() = CVector(0.0f, 0.0f, 1.0f);

    pCamMatrix->GetRight() = CrossProduct(pCamMatrix->GetUp(), pCamMatrix->GetForward());
    pCamMatrix->GetRight().Normalise();
    pCamMatrix->GetUp() = CrossProduct(pCamMatrix->GetForward(), pCamMatrix->GetRight());
}
