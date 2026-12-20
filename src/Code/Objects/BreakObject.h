// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../Core/dma.h"
#include "../../RWMBR/SDK/src/batextur.h"
#include "../../RWMBR/SDK/src/plcore/bacolor.h"
#include "../../RWMBR/SDK/src/plcore/bamatrix.h"
#include "../../RWMBR/SDK/src/plcore/batypes.h"

class BreakObject_c;
class CObject;

// BreakManager_c::Add's breakStyle (names ours, not the original's (unconfirmed)): the object breaks into the groups
// its breakable plugin lists, or is smashed, every triangle flying off on its own (BreakObject_c::m_smashed)
#define BREAKSTYLE_GROUPS 0
#define BREAKSTYLE_SMASH 1

// BreakGroup_t::m_restAxisId: the group's matrix axis along its shortest extent, the one it settles on (names ours,
// not the original's (unconfirmed))
#define BREAK_REST_AXIS_RIGHT 0
#define BREAK_REST_AXIS_UP 1
#define BREAK_REST_AXIS_AT 2

typedef struct
{
    char name[32];
} Name32_t;

typedef struct
{
    uint32 version;
    uint16 numVerts;
    float *verts;
    float *texCoords;
    uint8 *preLitCols;
    uint16 numTris;
    uint16 *vtxIndices;
    uint16 *groupId;
    uint16 numGroups;
    RwTexture **pTexture;
    Name32_t *texNames;
    Name32_t *texMaskNames;
    float *matCols;
} BreakInfo_t;

typedef struct
{
    RwV3d m_verts[3];
    RwTexCoords m_texCoords[3];
    RwRGBA m_col[3];
} BreakTri_t;

typedef struct
{
    RwMatrix m_mat;
    RwV3d m_vel;
    bool8 m_atRest;
    uint16 m_numTris;
    BreakTri_t *m_tris;
    RwTexture *m_pTexture;
    uint8 m_restAxisId;
    float m_restHeight;
    float m_spinSpeed;
    RwV3d m_spinAxis;
    int32 m_timer;
} BreakGroup_t;

class BreakObject_c
{
    bool8 m_smashed;
    bool8 m_active;
    bool8 m_produceSparks;
    bool8 m_drawLast;
    int32 m_numGroups;
    BreakGroup_t *m_groups;
    int32 m_age;
    float m_groundZ;
    RwV3d m_groundNormal;
    // BreakManager_c reads m_active (not in the DWARF: friends never are)
    friend class BreakManager_c;
public:
    BreakObject_c();
    ~BreakObject_c();
    bool8 Init(CObject *pObj, RwV3d *vel, float error, int32 breakStyle);
    void Exit();
    void Update(float timeStep);
    void Render(bool8 renderAlphas);
    void DoCollision(BreakGroup_t *group, float timeStep);
    void DoCollisionResponse(BreakGroup_t *group, float timeStep, RwV3d *groundNormal, float groundZ);
    void CalcGroupCenter(BreakGroup_t *group);
    void SetGroupData(RwMatrix *objMat, RwV3d *vel, float error);
    void SetBreakInfo(BreakInfo_t *pInfo, int32 breakStyle);
};

class BreakManager_c
{
    BreakObject_c m_breakObjects[64];
public:
    BreakManager_c();
    ~BreakManager_c();
    bool8 Init();
    void Exit();
    void Update(float timeStep);
    void Render(bool8 renderAlphas);
    bool8 Add(CObject *pObject, RwV3d *vel, float error, int32 breakStyle);
    void ResetAll();
private:
    BreakObject_c *GetFirstFreeSlot();
};

// defined in BreakObject.cpp
extern BreakManager_c g_breakMan;
