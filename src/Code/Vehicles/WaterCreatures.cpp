#include "WaterCreatures.h"
#include "WaterLevel.h"
#include "../Collision/ColPoint.h"
#include "../Core/Camera.h"
#include "../Core/Game.h"
#include "../Core/General.h"
#include "../Core/ModelIndices.h"
#include "../Core/Pools.h"
#include "../Core/Timer.h"
#include "../Core/World.h"
#include "../Core/player.h"
#include "../Maths/Maths.h"
#include "../Objects/CutsceneObject.h"
#include "../Objects/Object.h"
#include "../Peds/Ped.h"
#include "../Peds/PlayerPed.h"

// names ours, not the original's (unconfirmed)
#define WATER_CREATURE_MAX_TEMP_OBJECTS 150  // no creature is added while this many temporary objects exist
#define WATER_CREATURE_REMOVE_DIST_SQR 3600.0f  // a creature farther than this from the camera leaves its group
#define WATER_CREATURES_MIN_WATER_COVER 50  // creatures are added while the player is this much under water,
#define WATER_CREATURE_SPAWN_INTERVAL_MS 1000  // at most this often

WaterCreatureManager_c g_waterCreatureMan;

WaterCreatureInfo_t WaterCreatureManager_c::ms_waterCreatureInfos[MAX_WATER_CREATURE_MODELS] = {
    {&MI_FISH1SINGLE, 1, 20, 4.0f, 10.0f, 0.5f, 3.0f, 1.0f, 3.5f, 0.1f, 0.005f, 8.0f},
    {&MI_FISH2SINGLE, 1, 20, 4.0f, 10.0f, 0.5f, 3.0f, 1.0f, 3.5f, 0.1f, 0.005f, 8.0f},
    {&MI_FISH3SINGLE, 1, 20, 4.0f, 10.0f, 0.5f, 3.0f, 1.0f, 3.5f, 0.1f, 0.005f, 8.0f},
    {&MI_JELLYFISH, 10, 25, 0.0f, 20.0f, 0.5f, 5.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f},
    {&MI_JELLYFISH01, 10, 25, 0.0f, 20.0f, 0.5f, 5.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f},
    {&MI_TURTLE, 1, 2, 6.0f, 20.0f, 3.0f, 6.0f, 2.0f, 5.0f, 0.07f, 0.005f, 12.0f},
    {&MI_DOLPHIN, 1, 1, 8.0f, 30.0f, 8.0f, 10.0f, 4.0f, 7.0f, 0.05f, 0.005f, 20.0f},
};

WaterCreature_c::WaterCreature_c()
{
    m_pObject = NULL;
}

WaterCreature_c::~WaterCreature_c()
{
}

bool8 WaterCreature_c::Init(int32 id, CVector *pos, WaterCreature_c *pLeader, float waterLevel, float waterDepth)
{
    if (CObject::nNoTempObjects >= WATER_CREATURE_MAX_TEMP_OBJECTS)
        return false;

    WaterCreatureInfo_t creatureInfo = WaterCreatureManager_c::ms_waterCreatureInfos[id];

    if (pLeader == NULL)
    {
        float topZ = waterLevel - creatureInfo.minDepth;
        float bottomZ = CMaths::Max(waterLevel - waterDepth + 2.0f, waterLevel - 50.0f);

        if (topZ < bottomZ)
            return false;

        pos->z = CGeneral::GetRandomNumberInRange(bottomZ, topZ);
    }

    CPools::GetObjectPool().SetCanDealWithNoMemory(true);
    m_pObject = new CObject(*creatureInfo.pModelIndex, false);
    CPools::GetObjectPool().SetCanDealWithNoMemory(false);

    if (m_pObject == NULL)
        return false;

    m_pObject->SetAreaCode(CGame::currArea);
    m_pObject->SetIsStatic(true);
    m_pObject->m_nFlags.bUnderwater = true;
    m_pObject->m_nPhysicalFlags.bDoGravity = false;
    m_pObject->m_nFlags.bUsesCollision = false;
    m_pObject->ObjectCreatedBy = GAME_OBJECT;

    if (id == WC_JELLYFISH1 || id == WC_JELLYFISH2)
        m_pObject->m_nFlags.bDrawLast = true;

    m_id = id;
    m_pLeader = pLeader;
    m_delete = false;

    if (pLeader)
    {
        CVector offset;
        offset.x = CGeneral::GetRandomNumberInRange(-1.0f, 1.0f);
        offset.y = CGeneral::GetRandomNumberInRange(-1.0f, 1.0f);
        offset.z = CGeneral::GetRandomNumberInRange(-0.5f, 0.5f);
        float radius = CGeneral::GetRandomNumberInRange(creatureInfo.minGrouping, creatureInfo.maxGrouping);
        CVector newPos = *pos + offset * radius;
        m_offsetPos = *pos - newPos;
        m_pObject->SetPosition(newPos);
        m_targetHeading = pLeader->m_pObject->GetHeading();
        m_speed = CGeneral::GetRandomNumberInRange(creatureInfo.minSpeed, pLeader->m_speed);
    }
    else
    {
        m_offsetPos.x = m_offsetPos.y = m_offsetPos.z = 0.0f;
        m_pObject->SetPosition(*pos);
        m_targetHeading = CGeneral::GetRandomNumberInRange(-PI, PI);
        m_speed = CGeneral::GetRandomNumberInRange(creatureInfo.minSpeed, creatureInfo.maxSpeed);
    }

    m_speedBurstMult = 0;
    m_processingCollision = true;

    m_pObject->SetHeading(m_targetHeading);
    m_pObject->UpdateRwMatrix();
    m_pObject->UpdateRwFrame();

    CWorld::Add(m_pObject);

    CObject::nNoTempObjects++;

    return true;
}

void WaterCreature_c::Exit()
{
    g_waterCreatureMan.m_waterCreatureList.RemoveItem(this);
    g_waterCreatureMan.m_waterCreaturePool.AddItem(this);

    CWorld::Remove(m_pObject);
    delete m_pObject;
    m_pObject = NULL;

    CObject::nNoTempObjects--;
}

void WaterCreature_c::Update(float deltaTime)
{
    WaterCreatureInfo_t creatureInfo = WaterCreatureManager_c::ms_waterCreatureInfos[m_id];

    if (m_pLeader)
    {
        CVector targetPos = m_pLeader->m_pObject->GetPosition() + m_offsetPos;
        CVector currToTarget = targetPos - m_pObject->GetPosition();
        float dist = currToTarget.NormaliseAndMag();

        if (dist > 0.0f)
        {
            float heading = CGeneral::GetRadianAngleBetweenPoints(currToTarget.x, currToTarget.y, 0.0f, 0.0f);
            heading = CGeneral::LimitRadianAngle(heading);
            m_pObject->SetHeading(heading);
        }

        if (CGeneral::GetRandomNumberInRange(0, 100) < 5)
            m_speed = CGeneral::GetRandomNumberInRange(creatureInfo.minSpeed, m_pLeader->m_speed);

        float speed = m_speed;
        if (m_pLeader->m_speedBurstMult > 0)
            speed = m_pLeader->m_speedBurst;

        if (dist > 2.0f)
        {
            float speedMult = (dist - 2.0f) * 1.1f;
            speed *= speedMult;
        }

        CVector pos = m_pObject->GetPosition();
        float distToTravel = MIN(speed * deltaTime, MAX(dist - 0.01f, 0.0f));
        pos += m_pObject->GetForward() * distToTravel;
        m_pObject->SetPosition(pos);

        if (dist > creatureInfo.maxGrouping * 5.0f)
            m_pLeader = NULL;
    }
    else
    {
        bool8 changedDir = false;
        if (!m_processingCollision && !m_speedBurstMult &&
            CGeneral::GetRandomNumberInRange(0.0f, 1.0f) < creatureInfo.turnFreq)
        {
            m_targetHeading = CGeneral::GetRandomNumberInRange(-PI, PI);
            changedDir = true;
        }

        CVector currPos = m_pObject->GetPosition();
        float randNum = CGeneral::GetRandomNumberInRange(0, 100);

        if (creatureInfo.collCheckDist > 0.0f && (changedDir || randNum < 10.0f || m_processingCollision))
        {
            CVector collCheckPos = m_pObject->GetPosition() + m_pObject->GetForward() * creatureInfo.collCheckDist;
            CColPoint colPoint;
            CEntity *pEntity;

            if (CWorld::ProcessLineOfSight(currPos, collCheckPos, colPoint, pEntity, true, false, false, false, false,
                                           false, false, false))
            {
                CVector targetDir = colPoint.GetNormal();
                float heading = CGeneral::GetRadianAngleBetweenPoints(targetDir.x, targetDir.y, 0.0f, 0.0f);
                heading = CGeneral::LimitRadianAngle(heading);
                m_targetHeading = heading;
                m_processingCollision = true;
            }
            else
            {
                m_processingCollision = false;
            }
        }

        float currHeading = m_pObject->GetHeading();

        if (currHeading + PI < m_targetHeading)
            m_targetHeading -= TWOPI;
        else if (currHeading - PI > m_targetHeading)
            m_targetHeading += TWOPI;

        float headingChange = m_targetHeading - currHeading;
        if (ABS(headingChange) > creatureInfo.maxTurnAngle)
        {
            if (headingChange >= 0.0f)
                currHeading += creatureInfo.maxTurnAngle;
            else
                currHeading -= creatureInfo.maxTurnAngle;
        }

        m_pObject->SetHeading(currHeading);

        if (m_processingCollision)
        {
            if (!m_speedBurstMult && CGeneral::GetRandomNumberInRange(0, 1000) < 8)
            {
                m_speedBurstMult = CGeneral::GetRandomNumberInRange(5, 15);
                m_speedBurstTime = 0;
                m_speedBurstLength = CGeneral::GetRandomNumberInRange(1000, 2500);
            }
        }
        else
        {
            CVector vec = currPos - FindPlayerPed(0)->GetPosition();
            float distToPlayer = vec.NormaliseAndMag();
            if (distToPlayer < 5.0f)
            {
                m_speedBurstMult = CGeneral::GetRandomNumberInRange(35, 50);
                m_speedBurstTime = 0;
                m_speedBurstLength = CGeneral::GetRandomNumberInRange(2000, 4500);
                float heading = CGeneral::GetRadianAngleBetweenPoints(vec.x, vec.y, 0.0f, 0.0f);
                m_targetHeading = CGeneral::LimitRadianAngle(heading);
                // the fish (the ids before the jellyfish) turn away at once
                if (m_id < WC_JELLYFISH1)
                    m_pObject->SetHeading(m_targetHeading);
            }
        }

        float speed = m_speed;
        if (m_speedBurstMult > 0)
        {
            m_speedBurstTime += (uint16)(deltaTime * 1000.0f);
            float burstRatio = 1.0f - m_speedBurstTime / (float)m_speedBurstLength;
            // The macro, not CMaths::Max (the DWARF has no inlined call here): before inlining, a call would stop
            // EarlyCSE forwarding the stored burst time to the compare below, which InstCombine then narrows to i16
            burstRatio = MAX(burstRatio, 0.0f);
            speed += speed * (m_speedBurstMult * 0.1f * burstRatio);
            if (m_speedBurstTime >= m_speedBurstLength)
                m_speedBurstMult = 0;
            m_speedBurst = speed;
        }

        currPos += m_pObject->GetForward() * deltaTime * speed;
        m_pObject->SetPosition(currPos);
    }

    if (m_id == WC_JELLYFISH1 || m_id == WC_JELLYFISH2)
    {
        float waterLevel;
        CVector pos = m_pObject->GetPosition();
        if (CWaterLevel::GetWaterLevel(pos.x, pos.y, pos.z, &waterLevel, true, NULL))
        {
            pos.z = waterLevel - 0.2f;
            m_pObject->SetPosition(pos);
        }
    }

    m_pObject->UpdateRwMatrix();
    m_pObject->UpdateRwFrame();

    CWorld::Remove(m_pObject);
    CWorld::Add(m_pObject);

    CVector vec = m_pObject->GetPosition() - TheCamera.GetPosition();
    float distToPlayerSqr = vec.MagnitudeSqr();
    if (distToPlayerSqr > WATER_CREATURE_REMOVE_DIST_SQR)
        g_waterCreatureMan.TryToExitGroup(this);
}

WaterCreatureManager_c::WaterCreatureManager_c()
{
}

WaterCreatureManager_c::~WaterCreatureManager_c()
{
}

bool8 WaterCreatureManager_c::Init()
{
    for (int32 i = 0; i < WATER_CREATURE_POOL_SIZE; i++)
        m_waterCreaturePool.AddItem(&m_waterCreatureItems[i]);

    m_lastUpdateTime = 0;

    return true;
}

void WaterCreatureManager_c::Exit()
{
    WaterCreature_c *pCreature = (WaterCreature_c *)m_waterCreatureList.GetHead();

    while (pCreature)
    {
        WaterCreature_c *pNextCreature = (WaterCreature_c *)m_waterCreatureList.GetNext(pCreature);
        pCreature->Exit();
        pCreature = pNextCreature;
    }

    m_waterCreaturePool.RemoveAll();
}

void WaterCreatureManager_c::Update(float deltaTime)
{
    if (FindPlayerPed(0)->GetPlayerData()->m_waterCoverPerc > WATER_CREATURES_MIN_WATER_COVER)
    {
        int32 currTime = CTimer::GetTimeInMilliseconds();

        if (currTime - m_lastUpdateTime > WATER_CREATURE_SPAWN_INTERVAL_MS && m_waterCreaturePool.GetNumItems() > 0)
        {
            m_lastUpdateTime = currTime;

            CVector creaturePos;
            creaturePos.x = CGeneral::GetRandomNumberInRange(-1.0f, 1.0f);
            creaturePos.y = CGeneral::GetRandomNumberInRange(-1.0f, 1.0f);
            creaturePos.z = 0.0f;
            creaturePos.Normalise();
            creaturePos *= CGeneral::GetRandomNumberInRange(25.0f, 40.0f);
            creaturePos += TheCamera.GetPosition();

            if (!TheCamera.IsSphereVisible(creaturePos, 3.0f))
            {
                float waterDepth, waterZ;

                if (CWaterLevel::GetWaterDepth(creaturePos, &waterDepth, &waterZ, NULL))
                {
                    if (waterDepth > 4.5f)
                    {
                        int32 id = GetRandomWaterCreatureId();

                        if (CanAddWaterCreatureAtPos(id, creaturePos))
                        {
                            WaterCreatureInfo_t creatureInfo = ms_waterCreatureInfos[id];
                            int32 randNumToCreate =
                                CGeneral::GetRandomNumberInRange(creatureInfo.minNum, creatureInfo.maxNum);
                            int32 numToCreate = MIN(m_waterCreaturePool.GetNumItems(), randNumToCreate);
                            WaterCreature_c *pLeader = NULL;

                            for (int32 i = 0; i < numToCreate; i++)
                            {
                                WaterCreature_c *pCreature = (WaterCreature_c *)m_waterCreaturePool.RemoveHead();

                                if (pCreature->Init(id, &creaturePos, pLeader, waterZ, waterDepth))
                                {
                                    m_waterCreatureList.AddItem(pCreature);
                                }
                                else
                                {
                                    m_waterCreaturePool.AddItem(pCreature);
                                    numToCreate = i;
                                }

                                if (pLeader == NULL)
                                    pLeader = pCreature;
                            }
                        }
                    }
                }
            }
        }
    }

    WaterCreature_c *pCreature = (WaterCreature_c *)m_waterCreatureList.GetHead();

    while (pCreature)
    {
        WaterCreature_c *pNextCreature = (WaterCreature_c *)m_waterCreatureList.GetNext(pCreature);
        pCreature->Update(deltaTime);
        pCreature = pNextCreature;
    }

    pCreature = (WaterCreature_c *)m_waterCreatureList.GetHead();

    while (pCreature)
    {
        WaterCreature_c *pNextCreature = (WaterCreature_c *)m_waterCreatureList.GetNext(pCreature);
        if (pCreature->m_delete)
            pCreature->Exit();
        pCreature = pNextCreature;
    }
}

int32 WaterCreatureManager_c::GetRandomWaterCreatureId()
{
    int32 randNum = CGeneral::GetRandomNumberInRange(0, 100);

    if (randNum < 80)
        return CGeneral::GetRandomNumberInRange(WC_FISH1, WC_JELLYFISH1);

    if (randNum < 90)
        return CGeneral::GetRandomNumberInRange(WC_JELLYFISH1, WC_TURTLE);

    if (randNum < 97)
        return WC_TURTLE;

    return WC_DOLPHIN;
}

bool8 WaterCreatureManager_c::CanAddWaterCreatureAtPos(int32 id, CVector pos)
{
    WaterCreature_c *pCreature = (WaterCreature_c *)m_waterCreatureList.GetHead();
    WaterCreatureInfo_t creatureInfo = ms_waterCreatureInfos[id];

    while (pCreature)
    {
        WaterCreature_c *pNextCreature = (WaterCreature_c *)m_waterCreatureList.GetNext(pCreature);

        if (pCreature->m_id == id && pCreature->m_pLeader == NULL)
        {
            CVector vec = pos - pCreature->m_pObject->GetPosition();
            vec.z = 0.0f;
            float distSqr = vec.MagnitudeSqr();
            if (distSqr < creatureInfo.minSpacing * creatureInfo.minSpacing)
                return false;
        }

        pCreature = pNextCreature;
    }

    return true;
}

void WaterCreatureManager_c::TryToExitGroup(WaterCreature_c *pWaterCreature)
{
    WaterCreature_c *pCreaturesInGroup[32];
    int32 numCreaturesInGroup = 0;

    WaterCreature_c *pLeader = pWaterCreature->m_pLeader;
    if (pLeader == NULL)
        pLeader = pWaterCreature;

    WaterCreature_c *pCreature = (WaterCreature_c *)m_waterCreatureList.GetHead();

    while (pCreature)
    {
        WaterCreature_c *pNextCreature = (WaterCreature_c *)m_waterCreatureList.GetNext(pCreature);

        if (pCreature == pLeader || pCreature->m_pLeader == pLeader)
        {
            pCreaturesInGroup[numCreaturesInGroup] = pCreature;
            numCreaturesInGroup++;
        }

        pCreature = pNextCreature;
    }

    for (int32 i = 0; i < numCreaturesInGroup; i++)
    {
        CVector vec = pCreaturesInGroup[i]->m_pObject->GetPosition() - TheCamera.GetPosition();
        float distToPlayerSqr = vec.MagnitudeSqr();
        if (distToPlayerSqr <= WATER_CREATURE_REMOVE_DIST_SQR)
            return;
    }

    for (int32 i = 0; i < numCreaturesInGroup; i++)
        pCreaturesInGroup[i]->m_delete = true;
}

int32 WaterCreatureManager_c::TryToFreeUpWaterCreatures(int32 numToFree)
{
    int32 numFreed = 0;

    WaterCreature_c *pCreature = (WaterCreature_c *)m_waterCreatureList.GetHead();

    while (pCreature)
    {
        WaterCreature_c *pNextCreature = (WaterCreature_c *)m_waterCreatureList.GetNext(pCreature);

        if (pCreature->m_pObject->m_nFlags.bOffscreen && pCreature->m_pLeader)
        {
            pCreature->Exit();
            numFreed++;
            if (numFreed >= numToFree)
                return numFreed;
        }

        pCreature = pNextCreature;
    }

    return numFreed;
}
