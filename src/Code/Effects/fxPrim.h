// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../Core/Endianness.h"
#include "../Core/dma.h"
#include "fxInfo.h"
#include "fxList.h"
#include "fxSystem.h"
#include "../../OSWrapper/arch64define.h"
#include "../../RWMBR/SDK/src/bacamera.h"
#include "../../RWMBR/SDK/src/batextur.h"
#include "../../RWMBR/SDK/src/plcore/bamatrix.h"
#include "../../RWMBR/SDK/src/plcore/batypes.h"

// FxPrimBP_c::m_type, the kind of primitive (and of particle FxManager_c::GetParticle hands out): only emitters exist
// (name ours, not the original's (unconfirmed))
#define FX_PRIM_EMITTER 0

// FxPrimBP_c::m_matVals_i16's fixed-point scale: each matrix value is stored as a 16-bit fraction of this (name ours,
// not the original's (unconfirmed))
#define FX_PRIM_MATRIX_SCALE 32767.0f

class FxPrimBP_c;
class FxPrim_c;
class FxPrtMult_c;
class FxSystem_c;

class Particle_c : public ListItem_c
{
};

class FxPrimBP_c
{
    // FxManager_c::DestroyFxSystem takes the particles out of m_particleList; FxSystemBP_c and FxSystem_c call the
    // virtuals and walk the particles; FxEmitter_c reads its blueprint's infos and matrix
    friend class FxManager_c;
    friend class FxSystemBP_c;
    friend class FxSystem_c;
    friend class FxEmitter_c;

protected:
    int8 m_type;  // FX_PRIM_*
    int8 m_srcBlendId;
    int8 m_dstBlendId;
    bool8 m_alphaOn;
    int16 *m_matVals_i16;
    RwTexture *m_texturePtr;
    RwTexture *m_texturePtr2;
    RwTexture *m_texturePtr3;
    RwTexture *m_texturePtr4;
    int32 m_txdIndex;
    List_c m_particleList;
    FxInfoManager_c m_fxInfoMan;
    FxPrimBP_c();
    virtual ~FxPrimBP_c() = 0;
    virtual bool8 Load(u_native fileId, int32 version, FxName32_t *textureInfo) = 0;
    virtual bool8 LoadTextures(FxName32_t *, int32) = 0;
    virtual FxPrim_c *CreateInstance() = 0;
    virtual int32 Update(float) = 0;
    virtual void Render(RwCamera *, uint32, float, bool8) = 0;
    virtual bool8 FreePrtFromPrim(FxSystem_c *) = 0;
    void GetRWMatrix(RwMatrix *mat);
};

class FxPrim_c
{
    // FxSystem_c drives its prims (Init, Update, Reset, AddParticle) and reads m_enabled
    friend class FxSystem_c;

protected:
    FxPrimBP_c *m_bpPtr;
    FxSystem_c *m_fxSysPtr;
    bool8 m_enabled;
    FxPrim_c();
    virtual ~FxPrim_c() = 0;
    virtual bool8 Init(FxPrimBP_c *, FxSystem_c *) = 0;
    virtual void Update(float, float) = 0;
    virtual void Reset() = 0;
    virtual void AddParticle(RwV3d *, RwV3d *, float, FxPrtMult_c *, float, float, bool8) = 0;
    virtual void AddParticle(RwMatrix *, RwV3d *, float, FxPrtMult_c *, float, float, bool8) = 0;
    void Enable(bool8 on);
};

// defined in fxPrim.cpp; that this header declares it is unconfirmed (FxEmitterBP_c::Render uses it)
extern RwBlendFunction g_blendFunctions[11];
