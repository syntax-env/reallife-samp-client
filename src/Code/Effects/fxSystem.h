// Partial: declarations are added as decompiled units need them.
#pragma once

#include <stddef.h>

#include "fxList.h"
#include "../Audio/AEFireAudioEntity.h"
#include "../Core/dma.h"
#include "../../OSWrapper/arch64define.h"
#include "../Core/Endianness.h"
#include "../../RWMBR/SDK/src/bacamera.h"
#include "../../RWMBR/SDK/src/plcore/bamatrix.h"
#include "../../RWMBR/SDK/src/plcore/batypes.h"

class CEntity;
class FxPrimBP_c;
class CVector;
class FxPrim_c;
class FxPrtMult_c;
class FxSphere_c;
class FxSystemBP_c;

class Particle_c;

typedef void (*particleCB)(Particle_c *, int32, void **);

// The DWARF's copies here are declarations; fxLoad.cpp's complete one has the 32-byte name
typedef struct
{
    char txt[32];
} FxName32_t;

class FxBox_c
{
public:
    float minX;
    float maxX;
    float minY;
    float maxY;
    float minZ;
    float maxZ;
};

class FxPlane_c
{
public:
    RwV3d m_normal;
    float m_dist;
};

class FxSphere_c
{
public:
    RwV3d m_center;
    float m_radius;
    int32 m_lastPlaneRejected;
    FxSphere_c();
    static void *operator new(size_t nSize, int32 allocMethod);
    static void operator delete(void *pMem);
    bool8 IsCollision(FxSphere_c *sphere);
    float GetDistToPlane(FxPlane_c *plane);
};

class FxFrustumInfo_c
{
public:
    FxSphere_c m_boundingSphere;
    FxPlane_c m_planes[4];
    int32 IsCollision(FxSphere_c *sphere);
};

// FxSystemBP_c::m_cullDist_ui16.s fixed-point scale (name ours, not the original's (unconfirmed))
#define FX_SYSTEM_CULL_DIST_SCALE 256.0f

// FxSystemBP_c::m_playMode, what a system does at the end of its length (names ours, not the original's (unconfirmed))
#define FX_PLAY_ONCE 0  // stops (and is never culled by distance)
#define FX_PLAY_ONCE_HOLD 1  // stays on its last frame
#define FX_PLAY_LOOP 2  // starts again, after a random interval if the blueprint has one
#define FX_PLAY_IN_RANGE 3  // stops, and plays again when the camera comes back within its cull distance

// FxSystem_c::m_playStatus and m_killStatus (names ours, not the original's (unconfirmed))
#define FX_PLAYING 0
#define FX_STOPPED 1
#define FX_PAUSED 2
#define FX_NOT_KILLED 0
#define FX_KILL_WHEN_DONE 1  // PlayAndKill: killed once it stops
#define FX_KILL 2  // to be killed: the next update marks it killed
#define FX_KILLED 3  // the manager deletes it (an emitter's live particles set it back to FX_KILL)

class FxSystemBP_c : public ListItem_c
{
    // FxManager_c updates, renders and frees the blueprints; FxSystem_c reads its blueprint
    friend class FxManager_c;
    friend class FxSystem_c;
    friend class FxEmitterBP_c;
    friend class FxEmitter_c;

    uint32 m_hashName;
    float m_length;
    float m_loopIntervalMin;
    float m_loopIntervalMax;
    uint16 m_cullDist_ui16;
    int8 m_playMode;
    int8 m_numFxPrimBPs;
    FxPrimBP_c **m_fxPrimBPPtrs;
    FxSphere_c *m_boundingSphere;
public:
    FxSystemBP_c();
    ~FxSystemBP_c();
    static void *operator new(size_t nSize);
private:
    bool8 Load(char *filename, u_native fileId, int32 version);
    void Unload();
    int32 Update(float deltaTime);
    void Render(RwCamera *camPtr, float brightness, bool8 doHeatHaze);
    bool8 FreePrtFromSystem(FxSystem_c *pFxSys);
public:
    FxSphere_c *GetBoundingSphere();
    void SetBoundingSphere(RwV3d *center, float radius);
};

class FxSystem_c : public ListItem_c
{
    // FxManager_c creates, updates and destroys the systems; the emitters read their system's state
    friend class FxManager_c;
    friend class FxEmitterBP_c;
    friend class FxEmitter_c;

    FxSystemBP_c *m_bpPtr;
    RwMatrix *m_parentMat;
    CEntity *m_pEntity;
    RwMatrix m_offsetMat;
    int8 m_playStatus;
    int8 m_killStatus;
    bool8 m_useConstTime;
    float m_currTime;
    float m_distToCam;
    uint16 m_constTime_ui16;
    uint16 m_rateMult_ui16;
    uint16 m_timeMult_ui16;
    bool8 m_allocatedParentMat : 1;
    bool8 m_createLocal : 1;
    bool8 m_useZTest : 1;
    bool8 m_stopParticleCreation : 1;
    bool8 m_prevCulled : 1;
    bool8 m_mustCreatePrts : 1;
    float m_loopInterval;
    RwV3d m_velAdd;
    FxSphere_c *m_boundingSphere;
    FxPrim_c **m_fxPrimPtrs;
    CAEFireAudioEntity m_FireAudioEntity;
public:
    FxSystem_c();
    ~FxSystem_c();
    void Play();
    void Pause();
    void Stop();
    void PlayAndKill();
    void Kill();
    void AttachToBone(CEntity *pEntity, int32 boneTag);
    void AddParticle(RwV3d *pos, RwV3d *vel, float timeSince, FxPrtMult_c *fxMults, float zRot, float lightMult,
                     float lightMultLimit, bool8 createLocal);
    void AddParticle(RwMatrix *mat, RwV3d *vel, float timeSince, FxPrtMult_c *fxMults, float zRot, float lightMult,
                     float lightMultLimit, bool8 createLocal);
    void EnablePrim(int32 primId, bool8 on);
    void SetMatrix(RwMatrix *mat);
    void SetOffsetPos(RwV3d *pos);
    void AddOffsetPos(RwV3d *pos);
    void SetConstTime(bool8 on, float time);
    void SetRateMult(float rateMult);
    void SetTimeMult(float timeMult);
    void SetVelAdd(RwV3d *vel);
    void CopyParentMatrix();
    void GetCompositeMatrix(RwMatrix *compMat);
    int32 GetPlayStatus();
    void SetLocalParticles(bool8 on);
    int32 ForAllParticles(particleCB particleCB, void *userPtr);
    static void UpdateBoundingBoxCB(Particle_c *prtPtr, int32 type, void **userPtr);
    void GetBoundingBox(FxBox_c *bBox);
    bool8 GetBoundingSphereWld(FxSphere_c *bSphere);
    bool8 GetBoundingSphereLcl(FxSphere_c *bSphere);
    void SetBoundingSphere(FxSphere_c *bSphere);
    void ResetBoundingSphere();
    void SetZTestEnable(bool8 on);
    void SetMustCreatePrts(bool8 on);
    CEntity *GetBoneEntity() { return m_pEntity; }
    void ClearParentMat() { m_parentMat = NULL; }
private:
    bool8 Init(FxSystemBP_c *fxSysBPPtr, RwMatrix *offsetMat, RwMatrix *parentMat);
    void Exit();
    bool8 Update(RwCamera *camPtr, float deltaTime);
    bool8 IsVisible();
    void DoFxAudio(CVector fxPos);
};
