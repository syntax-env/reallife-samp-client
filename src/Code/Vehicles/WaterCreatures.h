// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../Core/Endianness.h"
#include "../Core/dma.h"
#include "../Effects/fxList.h"
#include "../Maths/Vector.h"

// WaterCreatureManager_c's pool of creatures (name ours, not the original's (unconfirmed))
#define WATER_CREATURE_POOL_SIZE 128

class CObject;

// The DWARF's anonymous enum (WaterCreatures.h:37): the index into WaterCreatureManager_c::ms_waterCreatureInfos
enum
{
    WC_FISH1,
    WC_FISH2,
    WC_FISH3,
    WC_JELLYFISH1,
    WC_JELLYFISH2,
    WC_TURTLE,
    WC_DOLPHIN,
    MAX_WATER_CREATURE_MODELS,
};

typedef struct
{
    uint16 *pModelIndex;
    uint8 minNum;
    uint8 maxNum;
    float minDepth;
    float minSpacing;
    float minGrouping;
    float maxGrouping;
    float minSpeed;
    float maxSpeed;
    float maxTurnAngle;
    float turnFreq;
    float collCheckDist;
} WaterCreatureInfo_t;

class WaterCreature_c : private ListItem_c
{
    friend class WaterCreatureManager_c;

    CObject *m_pObject;
    uint8 m_id;
    bool8 m_delete;
    int8 m_speedBurstMult;
    uint16 m_speedBurstTime;
    uint16 m_speedBurstLength;
    float m_speed;
    float m_speedBurst;
    WaterCreature_c *m_pLeader;
    CVector m_offsetPos;
    float m_targetHeading;
    bool8 m_processingCollision;

public:
    WaterCreature_c();
    ~WaterCreature_c();
    bool8 Init(int32 id, CVector *pos, WaterCreature_c *pLeader, float waterLevel, float waterDepth);
    void Exit();
    void Update(float deltaTime);
};

class WaterCreatureManager_c
{
    friend class WaterCreature_c;

    static WaterCreatureInfo_t ms_waterCreatureInfos[MAX_WATER_CREATURE_MODELS];
    WaterCreature_c m_waterCreatureItems[WATER_CREATURE_POOL_SIZE];
    List_c m_waterCreaturePool;
    List_c m_waterCreatureList;
    int32 m_lastUpdateTime;

public:
    WaterCreatureManager_c();
    ~WaterCreatureManager_c();
    bool8 Init();
    void Exit();
    void Update(float deltaTime);
    int32 TryToFreeUpWaterCreatures(int32 numToFree);

private:
    int32 GetRandomWaterCreatureId();
    bool8 CanAddWaterCreatureAtPos(int32 id, CVector pos);
    void TryToExitGroup(WaterCreature_c *pWaterCreature);
};

extern WaterCreatureManager_c g_waterCreatureMan;
