#include "InteriorGroup.h"
#include "Interior.h"
#include "InteriorManager.h"
#include "../Animation/AnimManager.h"
#include "../Control/pathfind.h"
#include "../Control/script.h"
#include "../Core/Clock.h"
#include "../Core/General.h"
#include "../Core/Placeable.h"
#include "../Maths/Maths.h"
#include "../Maths/Vector.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/PedModelInfo.h"
#include "../Peds/Ped.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/PopCycle.h"
#include "../Peds/population.h"
#include "../Renderer/2DEffect.h"
#include "../Renderer/Streaming.h"
#include "../Task/TaskInterior.h"

void InteriorGroup_c::Init(CEntity *pEntity, int32 groupId)
{
    for (int32 i = 0; i < 8; i++)
    {
        m_pInteriors[i] = NULL;
    }

    for (int32 i = 0; i < MAX_INTERIOR_GROUP_PEDS; i++)
    {
        m_pPeds[i] = NULL;
        m_pPedsToRemove[i] = NULL;
    }

    m_pEntity = pEntity;
    m_groupId = groupId;
    m_numInteriors = 0;
    m_pathsSetup = false;
    m_pedsSetup = false;

    m_lastIsVisible = m_isVisible = false;

    m_animsReferenced = false;
}

void InteriorGroup_c::Exit()
{
    for (int32 i = 0; i < 8; i++)
    {
        if (m_pInteriors[i])
        {
            m_pInteriors[i]->Exit();
            g_interiorMan.ReturnInteriorToPool(m_pInteriors[i]);
        }
    }

    for (int32 i = 0; i < MAX_INTERIOR_GROUP_PEDS; i++)
    {
        if (m_pPeds[i])
        {
            if (m_pPeds[i]->IsPointerValid())
            {
                if (!m_pPeds[i]->IsAlive())
                    g_interiorMan.m_pedsAlive[i] = false;
                CPopulation::RemovePed(m_pPeds[i]);
            }
            else
                g_interiorMan.m_pedsAlive[i] = false;

            m_pPeds[i] = NULL;
        }
    }

    m_numPeds = 0;

    ThePaths.RemoveInterior(m_id);

    DereferenceAnims();
}

void InteriorGroup_c::Update()
{
    CalcIsVisible();

    if (!m_pathsSetup)
        SetupPaths();

    if (m_pathsSetup && !m_pedsSetup)
        SetupPeds();

    if (m_pedsSetup)
        UpdatePeds();

    ReferenceAnims();
}

void InteriorGroup_c::AddInterior(Interior_c *pInterior)
{
    for (int32 i = 0; i < 8; i++)
    {
        if (m_pInteriors[i] == NULL)
        {
            m_pInteriors[i] = pInterior;
            m_numInteriors++;
            return;
        }
    }
}

bool8 InteriorGroup_c::RemoveInterior(Interior_c *pInterior)
{
    int32 i;
    for (i = 0; i < 8; i++)
    {
        if (m_pInteriors[i] == pInterior)
        {
            m_pInteriors[i] = NULL;
            m_numInteriors--;
            break;
        }
    }

    bool8 isEmpty = true;
    for (int32 i = 0; i < 8; i++)
    {
        if (m_pInteriors[i])
        {
            isEmpty = false;
            break;
        }
    }

    return isEmpty;
}

Interior_c *InteriorGroup_c::GetRandomInterior()
{
    int32 randNum = CGeneral::GetRandomNumberInRange(0, m_numInteriors);

    int32 numInteriors = 0;
    for (int32 i = 0; i < 8; i++)
    {
        if (m_pInteriors[i])
        {
            if (numInteriors == randNum)
                return m_pInteriors[i];

            numInteriors++;
        }
    }

    return NULL;
}

int32 InteriorGroup_c::GetNumInteriorInfos(int32 infoType)
{
    int32 numInfos = 0;

    for (int32 j = 0; j < 8; j++)
    {
        if (m_pInteriors[j])
        {
            for (int32 k = 0; k < m_pInteriors[j]->m_numInteriorInfos; k++)
            {
                if (m_pInteriors[j]->m_interiorInfos[k].type == infoType)
                    numInfos++;
            }
        }
    }

    return numInfos;
}

bool8 InteriorGroup_c::FindInteriorInfo(int32 infoType, InteriorInfo_t **ppInteriorInfo, Interior_c **ppInterior)
{
    int32 numInfos = 0;
    InteriorInfo_t *pInteriorInfos[64];
    Interior_c *pInteriors[64];

    for (int32 j = 0; j < 8; j++)
    {
        if (m_pInteriors[j])
        {
            for (int32 k = 0; k < m_pInteriors[j]->m_numInteriorInfos; k++)
            {
                if (m_pInteriors[j]->m_interiorInfos[k].type == infoType &&
                    !m_pInteriors[j]->m_interiorInfos[k].beingUsed)
                {
                    pInteriorInfos[numInfos] = &m_pInteriors[j]->m_interiorInfos[k];
                    pInteriors[numInfos] = m_pInteriors[j];
                    numInfos++;
                }
            }
        }
    }

    if (numInfos > 0)
    {
        int32 randId = CGeneral::GetRandomNumberInRange(0, numInfos);
        *ppInteriorInfo = pInteriorInfos[randId];
        *ppInterior = pInteriors[randId];
        return true;
    }

    *ppInteriorInfo = NULL;
    *ppInterior = NULL;
    return false;
}

bool8 InteriorGroup_c::FindClosestInteriorInfo(int32 infoType, CVector pos, float range,
                                               InteriorInfo_t **ppInteriorInfo, Interior_c **ppInterior, float *distSq)
{
    InteriorInfo_t *pClosestInfo = NULL;
    Interior_c *pClosestInterior = NULL;
    float minDistSq = 999999.0f;
    float rangeSq = range * range;

    for (int32 j = 0; j < 8; j++)
    {
        if (m_pInteriors[j] && m_pInteriors[j]->IsPtInside((RwV3d *)&pos, 0.0f, 0.0f, 0.0f))
        {
            for (int32 k = 0; k < m_pInteriors[j]->m_numInteriorInfos; k++)
            {
                if (infoType == -1 || m_pInteriors[j]->m_interiorInfos[k].type == infoType)
                {
                    if (!m_pInteriors[j]->m_interiorInfos[k].beingUsed)
                    {
                        CVector vec = pos - CVector(m_pInteriors[j]->m_interiorInfos[k].pos);
                        float thisDistSq = vec.MagnitudeSqr();

                        if (thisDistSq < rangeSq && thisDistSq < minDistSq)
                        {
                            minDistSq = thisDistSq;
                            pClosestInfo = &m_pInteriors[j]->m_interiorInfos[k];
                            pClosestInterior = m_pInteriors[j];
                        }
                    }
                }
            }
        }
    }

    if (pClosestInfo)
    {
        *ppInteriorInfo = pClosestInfo;
        *ppInterior = pClosestInterior;
        *distSq = minDistSq;
        return true;
    }

    return false;
}

CPed *InteriorGroup_c::GetPed(int32 id)
{
    return m_pPeds[id];
}

void InteriorGroup_c::MarkPedForRemoval(CPed *pPed)
{
    for (int32 i = 0; i < MAX_INTERIOR_GROUP_PEDS; i++)
    {
        if (m_pPedsToRemove[i] == NULL)
        {
            m_pPedsToRemove[i] = pPed;
            return;
        }
    }
}

CEntity *InteriorGroup_c::GetEntity()
{
    return m_pEntity;
}

CEntryExit *InteriorGroup_c::GetEntryExitPtr()
{
    return m_pEntryExit;
}

void InteriorGroup_c::Setup()
{
    if (ContainsInteriorType(IT_LOUNGE))
        m_groupType = INTGROUP_HOUSE;
    else if (ContainsInteriorType(IT_SHOP) || ContainsInteriorType(IT_OFFLICENSE))
        m_groupType = INTGROUP_SHOP;
    else if (ContainsInteriorType(IT_OFFICE))
        m_groupType = INTGROUP_OFFICE;
    else
        m_groupType = -1;

    ReferenceAnims();
}

bool8 InteriorGroup_c::ArePathsLoaded()
{
    CVector bbMinLcl = CModelInfo::GetBoundingBox(m_pEntity->GetModelIndex()).GetBoundBoxMin();
    CVector bbMaxLcl = CModelInfo::GetBoundingBox(m_pEntity->GetModelIndex()).GetBoundBoxMax();

    CVector corners[8];
    corners[0].x = corners[1].x = corners[4].x = corners[5].x = bbMinLcl.x;
    corners[2].x = corners[3].x = corners[6].x = corners[7].x = bbMaxLcl.x;
    corners[0].y = corners[3].y = corners[4].y = corners[7].y = bbMinLcl.y;
    corners[1].y = corners[2].y = corners[5].y = corners[6].y = bbMaxLcl.y;
    corners[0].z = corners[1].z = corners[2].z = corners[3].z = bbMinLcl.z;
    corners[4].z = corners[5].z = corners[6].z = corners[7].z = bbMaxLcl.z;

    CVector bbMinWld(999999.0f, 999999.0f, 999999.0f);
    CVector bbMaxWld(-999999.0f, -999999.0f, -999999.0f);
    for (int32 i = 0; i < 8; i++)
    {
        corners[i] = m_pEntity->GetMatrix() * corners[i];

        bbMinWld.x = CMaths::Min(corners[i].x, bbMinWld.x);
        bbMinWld.y = CMaths::Min(corners[i].y, bbMinWld.y);
        bbMinWld.z = CMaths::Min(corners[i].z, bbMinWld.z);

        bbMaxWld.x = CMaths::Max(corners[i].x, bbMaxWld.x);
        bbMaxWld.y = CMaths::Max(corners[i].y, bbMaxWld.y);
        bbMaxWld.z = CMaths::Max(corners[i].z, bbMaxWld.z);
    }

    return ThePaths.AreNodesLoadedForArea(bbMinWld.x, bbMaxWld.x, bbMinWld.y, bbMaxWld.y);
}

void InteriorGroup_c::SetupPaths()
{
    if (!ArePathsLoaded())
        return;

    int32 nodeOffset = 0;
    int32 nodeOffsets[8];
    int32 currNode = 0;

    ThePaths.StartNewInterior(m_id);

    for (int32 i = 0; i < 8; i++)
    {
        if (m_pInteriors[i])
        {
            nodeOffsets[i] = nodeOffset;
            Interior_c *pInterior = m_pInteriors[i];

            if (pInterior->m_numGotoPts >= 3)
            {
                ThePaths.AddNodeToNewInterior(pInterior->m_gotoPts[0].pos.x, pInterior->m_gotoPts[0].pos.y,
                                              pInterior->m_gotoPts[0].pos.z, false, -1, -1, -1, -1, -1, -1);
                currNode++;

                ThePaths.AddNodeToNewInterior(pInterior->m_gotoPts[1].pos.x, pInterior->m_gotoPts[1].pos.y,
                                              pInterior->m_gotoPts[1].pos.z, false, -1, -1, -1, -1, -1, -1);
                ThePaths.AddInteriorLink(currNode, nodeOffset);
                currNode++;

                for (int32 j = 2; j < pInterior->m_numGotoPts; j++)
                {
                    ThePaths.AddNodeToNewInterior(pInterior->m_gotoPts[j].pos.x, pInterior->m_gotoPts[j].pos.y,
                                                  pInterior->m_gotoPts[j].pos.z, false, -1, -1, -1, -1, -1, -1);
                    ThePaths.AddInteriorLink(currNode, nodeOffset + j - 2);
                    if (j & 1)
                    {
                        ThePaths.AddInteriorLink(currNode, nodeOffset + j - 1);
                    }
                    currNode++;
                }
            }

            nodeOffset += pInterior->m_numGotoPts;
        }
    }

    int32 numNodes = 0;
    int32 nodeIds[16];
    RwV3d nodePositions[16];
    bool8 nodeJoined[16];

    CNodeAddress nodeAddr;
    for (int32 i = 0; i < 8; i++)
    {
        if (m_pInteriors[i])
        {
            int32 mainNode, leftNode, topNode, rightNode;
            Interior_c *pInterior = m_pInteriors[i];
            bool8 setupDoorNode = false;

            if (pInterior->m_box->m_door >= 0)
            {
                mainNode = nodeOffset;
                CNodeAddress doorAddr =
                    ThePaths.AddNodeToNewInterior(pInterior->m_exitPts[0].pos.x, pInterior->m_exitPts[0].pos.y,
                                                  pInterior->m_exitPts[0].pos.z, false, -1, -1, -1, -1, -1, -1);
                if (pInterior->m_exitPts[0].link1 >= 0)
                {
                    ThePaths.AddInteriorLink(nodeOffset, nodeOffsets[i] + pInterior->m_exitPts[0].link1);
                }
                if (pInterior->m_exitPts[0].link2 >= 0)
                {
                    ThePaths.AddInteriorLink(nodeOffset, nodeOffsets[i] + pInterior->m_exitPts[0].link2);
                }

                pInterior->m_doorAddr = doorAddr;
                pInterior->m_doorPos = pInterior->m_exitPts[0].pos;
                setupDoorNode = true;

                nodeOffset++;

                ThePaths.AddNodeToNewInterior(pInterior->m_exitPts[1].pos.x, pInterior->m_exitPts[1].pos.y,
                                              pInterior->m_exitPts[1].pos.z, m_groupType != 0, -1, -1, -1, -1, -1, -1);
                ThePaths.AddInteriorLink(nodeOffset, nodeOffset - 1);

                CNodeAddress exitNode = ThePaths.FindNearestExteriorNodeToInteriorNode(nodeOffset);
                if (!exitNode.IsEmpty())
                {
                    pInterior->m_exitAddr = exitNode;
                    pInterior->m_exitPos = ThePaths.pNodes[exitNode.GetRegion()][exitNode.GetIndex()].GetCoors();

                    if (m_groupType == 0)
                    {
                        CVector pos1, pos2, pos12;

                        pos1 = ThePaths.pNodes[exitNode.GetRegion()][exitNode.GetIndex()].GetCoors();
                        pos2 = CVector(pInterior->m_exitPts[1].pos);
                        pos12 = pos1 - pos2;
                        if (pos12.MagnitudeSqr() <= 9.0f)
                        {
                            ThePaths.AddInteriorLinkToExternalNode(nodeOffset, exitNode);
                        }
                    }
                }
                else
                {
                    nodeIds[numNodes] = nodeOffset;
                    nodePositions[numNodes] = pInterior->m_exitPts[1].pos;
                    nodeJoined[numNodes] = false;
                    numNodes++;
                }

                nodeOffset++;
            }

            if (pInterior->m_box->m_lDoorStart >= 0)
            {
                leftNode = nodeOffset;
                CNodeAddress doorAddr =
                    ThePaths.AddNodeToNewInterior(pInterior->m_exitPts[2].pos.x, pInterior->m_exitPts[2].pos.y,
                                                  pInterior->m_exitPts[2].pos.z, false, -1, -1, -1, -1, -1, -1);
                if (pInterior->m_exitPts[2].link1 != -1)
                {
                    ThePaths.AddInteriorLink(nodeOffset, nodeOffsets[i] + pInterior->m_exitPts[2].link1);
                }
                if (pInterior->m_exitPts[2].link2 != -1)
                {
                    ThePaths.AddInteriorLink(nodeOffset, nodeOffsets[i] + pInterior->m_exitPts[2].link2);
                }

                if (!setupDoorNode)
                {
                    pInterior->m_doorAddr = doorAddr;
                    pInterior->m_doorPos = pInterior->m_exitPts[2].pos;
                    setupDoorNode = true;
                }

                nodeOffset++;

                ThePaths.AddNodeToNewInterior(pInterior->m_exitPts[3].pos.x, pInterior->m_exitPts[3].pos.y,
                                              pInterior->m_exitPts[3].pos.z, false, -1, -1, -1, -1, -1, -1);
                ThePaths.AddInteriorLink(nodeOffset, nodeOffset - 1);

                CNodeAddress exitNode = ThePaths.FindNearestExteriorNodeToInteriorNode(nodeOffset);
                if (!exitNode.IsEmpty())
                {
                    pInterior->m_exitAddr = exitNode;
                    pInterior->m_exitPos = ThePaths.pNodes[exitNode.GetRegion()][exitNode.GetIndex()].GetCoors();

                    if (m_groupType == 0)
                    {
                        CVector pos1, pos2, pos12;

                        pos1 = ThePaths.pNodes[exitNode.GetRegion()][exitNode.GetIndex()].GetCoors();
                        pos2 = CVector(pInterior->m_exitPts[3].pos);
                        pos12 = pos1 - pos2;
                        if (pos12.MagnitudeSqr() <= 9.0f)
                        {
                            ThePaths.AddInteriorLinkToExternalNode(nodeOffset, exitNode);
                        }
                    }
                }
                else
                {
                    nodeIds[numNodes] = nodeOffset;
                    nodePositions[numNodes] = pInterior->m_exitPts[3].pos;
                    nodeJoined[numNodes] = false;
                    numNodes++;
                }

                nodeOffset++;
            }

            if (pInterior->m_box->m_tDoorStart >= 0)
            {
                topNode = nodeOffset;
                CNodeAddress doorAddr =
                    ThePaths.AddNodeToNewInterior(pInterior->m_exitPts[4].pos.x, pInterior->m_exitPts[4].pos.y,
                                                  pInterior->m_exitPts[4].pos.z, false, -1, -1, -1, -1, -1, -1);
                if (pInterior->m_exitPts[4].link1 != -1)
                {
                    ThePaths.AddInteriorLink(nodeOffset, nodeOffsets[i] + pInterior->m_exitPts[4].link1);
                }
                if (pInterior->m_exitPts[4].link2 != -1)
                {
                    ThePaths.AddInteriorLink(nodeOffset, nodeOffsets[i] + pInterior->m_exitPts[4].link2);
                }

                if (!setupDoorNode)
                {
                    pInterior->m_doorAddr = doorAddr;
                    pInterior->m_doorPos = pInterior->m_exitPts[4].pos;
                    setupDoorNode = true;
                }

                nodeOffset++;

                ThePaths.AddNodeToNewInterior(pInterior->m_exitPts[5].pos.x, pInterior->m_exitPts[5].pos.y,
                                              pInterior->m_exitPts[5].pos.z, false, -1, -1, -1, -1, -1, -1);
                ThePaths.AddInteriorLink(nodeOffset, nodeOffset - 1);

                CNodeAddress exitNode = ThePaths.FindNearestExteriorNodeToInteriorNode(nodeOffset);
                if (!exitNode.IsEmpty())
                {
                    pInterior->m_exitAddr = exitNode;
                    pInterior->m_exitPos = ThePaths.pNodes[exitNode.GetRegion()][exitNode.GetIndex()].GetCoors();

                    if (m_groupType == 0)
                    {
                        CVector pos1, pos2, pos12;

                        pos1 = ThePaths.pNodes[exitNode.GetRegion()][exitNode.GetIndex()].GetCoors();
                        pos2 = CVector(pInterior->m_exitPts[5].pos);
                        pos12 = pos1 - pos2;
                        if (pos12.MagnitudeSqr() <= 9.0f)
                        {
                            ThePaths.AddInteriorLinkToExternalNode(nodeOffset, exitNode);
                        }
                    }
                }
                else
                {
                    nodeIds[numNodes] = nodeOffset;
                    nodePositions[numNodes] = pInterior->m_exitPts[5].pos;
                    nodeJoined[numNodes] = false;
                    numNodes++;
                }

                nodeOffset++;
            }

            if (pInterior->m_box->m_rDoorStart >= 0)
            {
                rightNode = nodeOffset;
                CNodeAddress doorAddr =
                    ThePaths.AddNodeToNewInterior(pInterior->m_exitPts[6].pos.x, pInterior->m_exitPts[6].pos.y,
                                                  pInterior->m_exitPts[6].pos.z, false, -1, -1, -1, -1, -1, -1);
                if (pInterior->m_exitPts[6].link1 != -1)
                {
                    ThePaths.AddInteriorLink(nodeOffset, nodeOffsets[i] + pInterior->m_exitPts[6].link1);
                }
                if (pInterior->m_exitPts[6].link2 != -1)
                {
                    ThePaths.AddInteriorLink(nodeOffset, nodeOffsets[i] + pInterior->m_exitPts[6].link2);
                }

                if (!setupDoorNode)
                {
                    pInterior->m_doorAddr = doorAddr;
                    pInterior->m_doorPos = pInterior->m_exitPts[6].pos;
                    setupDoorNode = true;
                }

                nodeOffset++;

                ThePaths.AddNodeToNewInterior(pInterior->m_exitPts[7].pos.x, pInterior->m_exitPts[7].pos.y,
                                              pInterior->m_exitPts[7].pos.z, false, -1, -1, -1, -1, -1, -1);
                ThePaths.AddInteriorLink(nodeOffset, nodeOffset - 1);

                CNodeAddress exitNode = ThePaths.FindNearestExteriorNodeToInteriorNode(nodeOffset);
                if (!exitNode.IsEmpty())
                {
                    pInterior->m_exitAddr = exitNode;
                    pInterior->m_exitPos = ThePaths.pNodes[exitNode.GetRegion()][exitNode.GetIndex()].GetCoors();

                    if (m_groupType == 0)
                    {
                        CVector pos1, pos2, pos12;

                        pos1 = ThePaths.pNodes[exitNode.GetRegion()][exitNode.GetIndex()].GetCoors();
                        pos2 = CVector(pInterior->m_exitPts[7].pos);
                        pos12 = pos1 - pos2;
                        if (pos12.MagnitudeSqr() <= 9.0f)
                        {
                            ThePaths.AddInteriorLinkToExternalNode(nodeOffset, exitNode);
                        }
                    }
                }
                else
                {
                    nodeIds[numNodes] = nodeOffset;
                    nodePositions[numNodes] = pInterior->m_exitPts[7].pos;
                    nodeJoined[numNodes] = false;
                    numNodes++;
                }

                nodeOffset++;
            }

            if (pInterior->m_numGotoPts == 0)
            {
                if (pInterior->m_box->m_door >= 0)
                {
                    if (pInterior->m_box->m_lDoorStart >= 0)
                        ThePaths.AddInteriorLink(mainNode, leftNode);

                    if (pInterior->m_box->m_tDoorStart >= 0)
                        ThePaths.AddInteriorLink(mainNode, topNode);

                    if (pInterior->m_box->m_rDoorStart >= 0)
                        ThePaths.AddInteriorLink(mainNode, rightNode);
                }

                if (pInterior->m_box->m_tDoorStart >= 0)
                {
                    if (pInterior->m_box->m_lDoorStart >= 0)
                        ThePaths.AddInteriorLink(topNode, leftNode);

                    if (pInterior->m_box->m_rDoorStart >= 0)
                        ThePaths.AddInteriorLink(topNode, rightNode);
                }
            }
        }
    }

    for (int32 i = 0; i < numNodes; i++)
    {
        if (!nodeJoined[i])
        {
            float closestDistSq = 1000000000.0f;
            int32 nodeToJoinTo = -1;

            for (int32 j = i + 1; j < numNodes; j++)
            {
                if (!nodeJoined[j])
                {
                    RwV3d vec;
                    RwV3dSub(&vec, &nodePositions[i], &nodePositions[j]);

                    float distSq = vec.x * vec.x + vec.y * vec.y + vec.z * vec.z;

                    if (distSq < closestDistSq)
                    {
                        closestDistSq = distSq;
                        nodeToJoinTo = j;
                    }
                }
            }

            if (closestDistSq < 3.0f)
            {
                nodeJoined[i] = true;
                nodeJoined[nodeToJoinTo] = true;
                ThePaths.AddInteriorLink(nodeIds[i], nodeIds[nodeToJoinTo]);
            }
            else
            {
                ThePaths.RemoveInteriorLinks(nodeIds[i]);
            }
        }
    }

    ThePaths.CompleteNewInterior(NULL);

    m_pathsSetup = true;
}

void InteriorGroup_c::SetupPeds()
{
    if (m_pEntryExit == NULL || !g_interiorMan.m_activePeds)
        return;

    if (m_groupType == 0)
    {
        SetupHousePeds();
    }
    else if (m_groupType == 1)
    {
        SetupShopPeds();
    }
    else if (m_groupType == 2)
    {
        SetupOfficePeds();
    }

    m_pedsSetup = true;
}

void InteriorGroup_c::SetupHousePeds()
{
    CStreaming::StreamPedsForInterior(0);
    CStreaming::LoadAllRequestedModels(false);

    m_numPeds = 0;

    CVector pedPos(0.0f, 0.0f, 0.0f);
    pedPos = m_pEntity->GetMatrix() * pedPos;

    int32 numPedsToCreate;
    int32 randNum = CGeneral::GetRandomNumberInRange(0, 100);
    if (randNum > 50)
        numPedsToCreate = 1;
    else
        numPedsToCreate = 2;

    ePedType gangPedType;
    bool8 useGangGuys = false;
    if (CPopCycle::m_pCurrZoneInfo)
    {
        gangPedType = CPopCycle::PickGangToCreateMembersOf();

        if (gangPedType != PEDTYPE_PLAYER1)
        {
            if (CPopulation::ChooseGangOccupation(gangPedType - PEDTYPE_GANG1) >= 0)
            {
                useGangGuys = true;
            }
        }
    }

    if (useGangGuys)
    {
        if (CGeneral::GetRandomNumberInRange(0, 100) > 15)
        {
            useGangGuys = false;
        }
        else
        {
            if (CGeneral::GetRandomTrueFalse())
            {
                numPedsToCreate = 3;
            }
            else
            {
                numPedsToCreate = 4;
            }
        }
    }

    for (int i = 0; i < numPedsToCreate; i++)
    {
        ePedType pedType;
        uint32 pedOccupation;

        if (useGangGuys)
        {
            pedOccupation = CPopulation::ChooseGangOccupation(gangPedType - PEDTYPE_GANG1);
        }
        else
        {
            if (numPedsToCreate == 1)
            {
                if (CGeneral::GetRandomTrueFalse())
                    pedOccupation = CStreaming::FindMIPedSlotForInterior(0);
                else
                    pedOccupation = CStreaming::FindMIPedSlotForInterior(1);
            }
            else
                pedOccupation = CStreaming::FindMIPedSlotForInterior(i);
        }

        pedType = ((CPedModelInfo *)CModelInfo::GetModelInfo(pedOccupation))->GetDefaultPedType();

        int32 pedId = m_numPeds;
        m_pPeds[pedId] = CPopulation::AddPed(pedType, pedOccupation, pedPos, false);
        if (m_pPeds[pedId])
        {
            m_numPeds++;

            CTheScripts::ScriptsForBrains.StartOrRequestNewStreamedScriptBrainWithThisName("house", m_pPeds[pedId],
                                                                                           CScriptsForBrains::CODE_PED);
            m_pPeds[pedId]->SetCharCreatedBy(MISSION_CHAR);
            m_pPeds[pedId]->GetPedIntelligence()->SetPedDecisionMakerType(
                CDecisionMakerTypes::DECISION_MAKER_PED_INDOORS);
            m_pPeds[pedId]->GetPedIntelligence()->AddTaskDefault(new CTaskInteriorBeInHouse(this), false);
        }

        if (!g_interiorMan.m_pedsAlive[i])
            RemovePed(m_pPeds[pedId]);
    }
}

void InteriorGroup_c::SetupOfficePeds()
{
    CStreaming::StreamPedsForInterior(2);
    CStreaming::LoadAllRequestedModels(false);

    m_numPeds = 0;
}

void InteriorGroup_c::SetupShopPeds()
{
    CStreaming::StreamPedsForInterior(1);
    CStreaming::LoadAllRequestedModels(false);

    m_numPeds = 0;

    int32 numPedsToCreate = m_numInteriors * CGeneral::GetRandomNumberInRange(2, 5);

    for (int i = 0; i <= numPedsToCreate; i++)
    {
        ePedType pedType;
        uint32 pedOccupation;

        if (i == 0)
        {
            pedOccupation = CStreaming::FindMIPedSlotForInterior(0);
        }
        else
        {
            pedOccupation = CStreaming::FindMIPedSlotForInterior(CGeneral::GetRandomNumberInRange(1, 8));
        }

        pedType = ((CPedModelInfo *)CModelInfo::GetModelInfo(pedOccupation))->GetDefaultPedType();

        int32 x, y;
        CVector pedPos(0.0f, 0.0f, 0.0f);
        Interior_c *pInterior = GetRandomInterior();
        pInterior->GetRandomTile(TILE_ROUTE, &x, &y);
        pInterior->GetTileCentre(x, y, (RwV3d *)&pedPos);
        pedPos.z += 1.0f;

        int32 pedId = m_numPeds;
        m_pPeds[pedId] = CPopulation::AddPed(pedType, pedOccupation, pedPos, false);
        if (m_pPeds[pedId])
        {
            m_numPeds++;

            m_pPeds[pedId]->SetCharCreatedBy(MISSION_CHAR);
            m_pPeds[pedId]->GetPedIntelligence()->SetPedDecisionMakerType(
                CDecisionMakerTypes::DECISION_MAKER_PED_INDOORS);
            if (i == 0)
                m_pPeds[pedId]->GetPedIntelligence()->AddTaskDefault(new CTaskInteriorShopKeeper(this, false), false);
            else
                m_pPeds[pedId]->GetPedIntelligence()->AddTaskDefault(new CTaskInteriorBeInShop(this), false);
        }
    }
}

void InteriorGroup_c::RemovePed(CPed *pPed)
{
    for (int32 i = 0; i < MAX_INTERIOR_GROUP_PEDS; i++)
    {
        if (m_pPeds[i] && m_pPeds[i] == pPed)
        {
            CPopulation::RemovePed(pPed);
            m_pPeds[i] = NULL;
            m_numPeds--;
            return;
        }
    }
}

void InteriorGroup_c::UpdatePeds()
{
    if (m_pEntryExit == NULL || !g_interiorMan.m_activePeds)
        return;

    for (int32 i = 0; i < MAX_INTERIOR_GROUP_PEDS; i++)
    {
        if (m_pPedsToRemove[i])
        {
            if (m_pPedsToRemove[i]->IsPointerValid())
                RemovePed(m_pPedsToRemove[i]);

            m_pPedsToRemove[i] = NULL;
        }
    }

    switch (m_groupType)
    {
    case INTGROUP_HOUSE:
        UpdateHousePeds();
        break;
    case INTGROUP_OFFICE:
        UpdateOfficePeds();
        break;
    case INTGROUP_SHOP:
        UpdateShopPeds();
        break;
    }
}

void InteriorGroup_c::UpdateHousePeds()
{
}

void InteriorGroup_c::UpdateOfficePeds()
{
    if (m_isVisible && !m_lastIsVisible)
    {
        CVector pedPos(0.0f, 0.0f, 0.0f);
        pedPos = m_pEntity->GetMatrix() * pedPos;

        int32 numDeskInfos = GetNumInteriorInfos(INTINFO_DESK);
        int32 numPedsToCreate;
        if (CClock::GetIsTimeInRange(9, 18))
        {
            int32 randNum = CGeneral::GetRandomNumberInRange(numDeskInfos / 2, numDeskInfos);
            numPedsToCreate = MIN(randNum, MAX_INTERIOR_GROUP_PEDS);
        }
        else if (CClock::GetIsTimeInRange(18, 22) || CClock::GetIsTimeInRange(6, 9))
        {
            int32 randNum = CGeneral::GetRandomNumberInRange(0, numDeskInfos / 2);
            numPedsToCreate = MIN(randNum, MAX_INTERIOR_GROUP_PEDS);
        }
        else
        {
            numPedsToCreate = 0;
        }

        for (int i = 0; i < numPedsToCreate; i++)
        {
            ePedType pedType;
            uint32 pedOccupation;

            pedOccupation = CStreaming::FindMIPedSlotForInterior(CGeneral::GetRandomNumberInRange(0, 8));
            pedType = ((CPedModelInfo *)CModelInfo::GetModelInfo(pedOccupation))->GetDefaultPedType();

            int32 pedId = m_numPeds;
            m_pPeds[pedId] = CPopulation::AddPed(pedType, pedOccupation, pedPos, false);
            if (m_pPeds[pedId])
            {
                m_numPeds++;

                m_pPeds[pedId]->SetCharCreatedBy(MISSION_CHAR);
                m_pPeds[pedId]->GetPedIntelligence()->SetPedDecisionMakerType(
                    CDecisionMakerTypes::DECISION_MAKER_PED_INDOORS);
                m_pPeds[pedId]->GetPedIntelligence()->AddTaskDefault(new CTaskInteriorBeInOffice(this), false);
            }
        }
    }
    else if (!m_isVisible && m_lastIsVisible)
    {
        for (int32 i = 0; i < MAX_INTERIOR_GROUP_PEDS; i++)
        {
            if (m_pPeds[i])
            {
                if (m_pPeds[i]->IsPointerValid())
                    CPopulation::RemovePed(m_pPeds[i]);

                m_pPeds[i] = NULL;
            }
        }

        m_numPeds = 0;
    }
}

void InteriorGroup_c::UpdateShopPeds()
{
}

void InteriorGroup_c::ReferenceAnims()
{
    if (!m_animsReferenced)
    {
        int32 blockIndex;
        switch (m_groupType)
        {
        case INTGROUP_HOUSE:
            blockIndex = CAnimManager::GetAnimationBlockIndex("int_house");
            break;
        case INTGROUP_SHOP:
            blockIndex = CAnimManager::GetAnimationBlockIndex("int_shop");
            break;
        case INTGROUP_OFFICE:
            blockIndex = CAnimManager::GetAnimationBlockIndex("int_office");
            break;
        }

        CAnimBlock *pAnimBlock = &CAnimManager::ms_aAnimBlocks[blockIndex];
        if (pAnimBlock->m_loaded != true)
        {
            CStreaming::RequestAnimations(blockIndex, STRFLAG_FORCE_LOAD);
        }
        else
        {
            CAnimManager::AddAnimBlockRef(blockIndex);
            m_animsReferenced = true;
        }
    }
}

void InteriorGroup_c::DereferenceAnims()
{
    if (m_animsReferenced)
    {
        int32 blockIndex;
        switch (m_groupType)
        {
        case INTGROUP_HOUSE:
            blockIndex = CAnimManager::GetAnimationBlockIndex("int_house");
            break;
        case INTGROUP_SHOP:
            blockIndex = CAnimManager::GetAnimationBlockIndex("int_shop");
            break;
        case INTGROUP_OFFICE:
            blockIndex = CAnimManager::GetAnimationBlockIndex("int_office");
            break;
        }

        CAnimManager::RemoveAnimBlockRef(blockIndex);
        m_animsReferenced = false;
    }
}

void InteriorGroup_c::CalcIsVisible()
{
    m_lastIsVisible = m_isVisible;
    m_isVisible = false;

    for (int32 i = 0; i < m_numInteriors; i++)
    {
        if (m_pInteriors[i]->IsVisible())
        {
            m_isVisible = true;
            break;
        }
    }
}

bool8 InteriorGroup_c::ContainsInteriorType(int32 interiorType)
{
    for (int32 i = 0; i < 8; i++)
    {
        if (m_pInteriors[i])
        {
            if (m_pInteriors[i]->m_box->m_type == interiorType)
                return true;
        }
    }

    return false;
}
