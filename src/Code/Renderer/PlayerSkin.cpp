#include "PlayerSkin.h"
#include "../Core/Debug.h"
#include "../Core/Timer.h"
#include "../RwStuff/TxdStore.h"
#include "../RwStuff/lights.h"
#include "../RwStuff/setup.h"
#include "../../RWMBR/SDK/src/bacamera.h"
#include "../../RWMBR/SDK/src/baframe.h"
#include "../../RWMBR/SDK/world/baclump.h"
#include <stdio.h>
#include <string.h>

uint32 CPlayerSkin::m_txdSlot;

// never set on this platform: its loads fold to NULL
static RpClump *gpPlayerClump;

void CPlayerSkin::Initialise()
{
    m_txdSlot = CTxdStore::AddTxdSlot("skin", "player", false);
    CTxdStore::Create(m_txdSlot);
    CTxdStore::AddRef(m_txdSlot);
}

void CPlayerSkin::Shutdown()
{
    CTxdStore::RemoveTxdSlot(m_txdSlot);
}

RwTexture *CPlayerSkin::GetSkinTexture(const char *pName)
{
    RwTexture *pSkin;

    CTxdStore::PushCurrentTxd();
    CTxdStore::SetCurrentTxd(m_txdSlot, NULL);
    pSkin = RwTextureRead(pName, NULL);
    CTxdStore::PopCurrentTxd();

    if (pSkin == NULL)
    {
        if (!strcmp(pName, "$$\"\"") || pName[0] == '\0')
            sprintf(gString, "models\\generic\\player.bmp", pName);
        else
            sprintf(gString, "skins\\%s.bmp", pName);

        // unused in this build (no location in the DWARF): whatever read the image into it is gone
        RwImage *pImage;
    }

    return pSkin;
}

void CPlayerSkin::BeginFrontendSkinEdit()
{
}

void CPlayerSkin::EndFrontendSkinEdit()
{
}

void CPlayerSkin::RenderFrontendSkinEdit()
{
    static float rotation = 0.0f;
    RwMatrix *pCamMat = RwFrameGetMatrix(RwCameraGetFrame(Scene.camera));
    // xaxis and zaxis are unused (no location in the DWARF); their values are ours (unconfirmed)
    RwV3d xaxis = {1.0f, 0.0f, 0.0f};
    RwV3d yaxis = {0.0f, 1.0f, 0.0f};
    RwV3d zaxis = {0.0f, 0.0f, 1.0f};
    RwV3d offset = {1.35f, 0.1f, 7.725f};
    RwFrame *pFrame = RpClumpGetFrame(gpPlayerClump);
    RwRGBAReal ambColour = {0.65f, 0.65f, 0.65f, 1.0f};

    static UInt32 LastFlash = 0;
    if (CTimer::GetCurrentTimeInPauseMode() - LastFlash >= 8)
    {
        rotation += 2.0f;
        if (rotation > 360.0f)
            rotation -= 360.0f;

        LastFlash = CTimer::m_snTimeInMillisecondsPauseMode;
    }

    RwFrameTransform(pFrame, pCamMat, rwCOMBINEREPLACE);
    RwFrameTranslate(pFrame, &offset, rwCOMBINEPRECONCAT);
    RwFrameRotate(pFrame, &yaxis, rotation, rwCOMBINEPRECONCAT);
    RwFrameUpdateObjects(pFrame);

    SetAmbientColours(&ambColour);

    RpClumpRender(gpPlayerClump);
}
