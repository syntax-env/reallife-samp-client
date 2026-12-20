#pragma once

#include "../Core/dma.h"
#include "../../RWMBR/SDK/src/batextur.h"

class CPlayerSkin
{
    static uint32 m_txdSlot;

public:
    static void Initialise();
    static void Shutdown();
    static RwTexture *GetSkinTexture(const char *pName);
    static void BeginFrontendSkinEdit();
    static void RenderFrontendSkinEdit();
    static void EndFrontendSkinEdit();
};
