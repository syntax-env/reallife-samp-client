#pragma once

#include "AESoundManager.h"
#include "../Core/dma.h"

class CAESound;
class CEntity;

class CAEAudioEntity
{
public:
    static signed char *m_pAudioEventVolumes;
protected:
    CEntity *m_pGameEntity;
    CAESound ScratchSound;
public:
    CAEAudioEntity() {}
    ~CAEAudioEntity() {}
    virtual void UpdateParameters(CAESound *pSound, Int16 PlayPosition);  // vtable 0
};
