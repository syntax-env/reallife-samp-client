#include "TaskPartner.h"
#include "TaskAnims.h"
#include "TaskBasic.h"
#include "TaskGangs.h"
#include "TaskGoTo.h"
#include "TaskManager.h"
#include "TaskSeekEntity.h"
#include "TaskCar.h"
#include "../Animation/AnimManager.h"
#include "../Animation/AnimBlendAssociation.h"
#include "../Animation/RpAnimBlend.h"
#include "../Audio/PC/GlobalSpeechContexts.h"
#include "../Maths/matrix.h"
#include "../Audio/AEPedSpeechAudioEntity.h"
#include "../Core/General.h"
#include "../Core/Timer.h"
#include "../Event/Events.h"
#include "../Event/EventTypes.h"
#include "../Maths/Vector2D.h"
#include "../Peds/Ped.h"
#include "../Peds/PedIntelligence.h"
#include "../Ragdoll/IKChain.h"
#include "../Renderer/Streaming.h"
#include <string.h>

CTaskComplexPartner::CTaskComplexPartner(char *idString, CPed *pPartner, bool8 isLeader, float meetDist, bool8 fineTune,
                                         int32 numLoops, CVector targetPos)
{
    m_pPartner = pPartner;
    m_isLeader = isLeader;
    m_meetDist = meetDist;
    m_fineTune = fineTune;
    m_numLoops = numLoops;
    m_targetPos = targetPos;

    m_state = PS_WAITING_TO_SYNC;
    m_abortTask = false;
    m_firstToTarget = -1;

    m_animsReferenced = false;
    m_animString[0] = '\0';

    if (m_pPartner)
    {
        REGREF(m_pPartner, (CEntity **)&m_pPartner);
    }
}

CTaskComplexPartner::~CTaskComplexPartner()
{
    TIDYREF(m_pPartner, (CEntity **)&m_pPartner);
    RemoveStreamedAnims();
}

CTask *CTaskComplexPartner::CreateNextSubTask(CPed *pPed)
{
    if (!m_pPartner || !IsPartnerStillValid(pPed))
    {
        return NULL;
    }

    if (m_state == PS_DOING_PARTNER_SEQ)
    {
        if (m_animsReferenced)
        {
            if (m_numLoops)
            {
                m_numLoops--;
                return GetPartnerSequence();
            }
        }
        return NULL;
    }
    else if (m_state == PS_FINE_TUNING)
    {
        if (!m_fineTune)
        {
            int32 partnerState = GetPartnerState();
            if (partnerState >= PS_FINE_TUNING)
            {
                CTask *pDefaultTask = pPed->GetPedIntelligence()->GetTaskDefault();
                if (pDefaultTask && pDefaultTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_WANDER &&
                    ((CTaskComplexWander *)pDefaultTask)->GetWanderType() == CTaskComplexWander::WANDER_TYPE_STANDARD)
                {
                    int32 newDir = CGeneral::GetNodeHeadingFromVector(-pPed->GetForward().x, -pPed->GetForward().y);
                    CTaskComplexWanderStandard *pTaskWander = new CTaskComplexWanderStandard(PEDMOVE_WALK, newDir);
                    pTaskWander->SetNextScanTime(CTimer::GetTimeInMilliseconds() +
                                                 CTaskComplexWanderStandard::ms_iScanFreeTime);
                    pPed->GetPedIntelligence()->AddTaskDefault(pTaskWander, false);
                }
                m_state = PS_DOING_PARTNER_SEQ;
            }
        }
        else if (m_firstToTarget == 1)
        {
            if (GetPartnerState() == PS_DOING_PARTNER_SEQ)
            {
                m_state = PS_DOING_PARTNER_SEQ;
            }
        }
        else
        {
            CVector2D ourPos = pPed->GetPosition();
            CVector2D partnerPos = m_pPartner->GetPosition();
            CVector2D vec = ourPos - partnerPos;
            float dist = vec.Magnitude();

            if (dist > 0.99f && dist < 1.01f)
            {
                m_state = PS_DOING_PARTNER_SEQ;
            }
            else
            {
                vec.Normalise();
                CVector2D target = partnerPos + vec;
                vec = target - ourPos;
                if (vec.Magnitude() > 0.02f)
                {
                    vec.Normalise();
                    vec *= 0.02f;
                }

                CVector pedRight = pPed->m_pMat->GetRight();
                CVector pedForward = pPed->m_pMat->GetForward();
                pPed->m_extractedVelocity.x = DotProduct(vec, pedRight);
                pPed->m_extractedVelocity.y = DotProduct(vec, pedForward);
            }
        }
        return new CTaskSimpleStandStill(50, false, false, 8.0f);
    }
    else if (m_state == PS_AT_TARGET)
    {
        int32 partnerState = GetPartnerState();
        if (partnerState == PS_AT_TARGET || partnerState == PS_FINE_TUNING)
        {
            SetFirstToTargetFlag(false);
            CTaskComplexPartner *pTaskPartner =
                (CTaskComplexPartner *)m_pPartner->GetPedIntelligence()->FindTaskActiveByType(m_taskType);
            pTaskPartner->SetFirstToTargetFlag(true);
            m_state = PS_FINE_TUNING;
        }
        else
        {
            SetFirstToTargetFlag(true);
            CTaskComplexPartner *pTaskPartner =
                (CTaskComplexPartner *)m_pPartner->GetPedIntelligence()->FindTaskActiveByType(m_taskType);
            pTaskPartner->SetFirstToTargetFlag(false);
            pTaskPartner->SetTargetPos(&m_targetPosOther);
        }
        return new CTaskSimpleStandStill(50, false, false, 8.0f);
    }
    else if (m_state == PS_GOING_TO_TARGET)
    {
        if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_GO_TO_POINT_AND_STAND_STILL)
        {
            return new CTaskComplexTurnToFaceEntityOrCoord(m_pPartner,
                                                           CTaskSimpleAchieveHeading::ms_fHeadingChangeRateFrac,
                                                           CTaskSimpleAchieveHeading::ms_fHeadingTolerance);
        }
        else if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_TURN_TO_FACE_ENTITY)
        {
            m_state = PS_AT_TARGET;
            return new CTaskSimpleStandStill(50, false, false, 8.0f);
        }
        return NULL;
    }
    else if (m_state == PS_WAITING_FOR_TARGET_PT)
    {
        if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_STAND_STILL)
        {
            if (m_targetPos.x == 0.0f && m_targetPos.y == 0.0f)
            {
                return new CTaskSimpleStandStill(50, false, false, 8.0f);
            }
            m_state = PS_GOING_TO_TARGET;
            m_timeout = 0;
            return new CTaskComplexGoToPointAndStandStill(PEDMOVE_WALK, m_targetPos, 0.1f, 0.0f, false, true);
        }
        return NULL;
    }
    else if (m_state == PS_WAITING_TO_SYNC)
    {
        if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_STAND_STILL)
        {
            if (m_isLeader)
            {
                CalcTargetPositions(pPed, &m_targetPos, &m_targetPosOther);

                CTaskComplexPartner *pTaskPartner =
                    (CTaskComplexPartner *)m_pPartner->GetPedIntelligence()->FindTaskActiveByType(m_taskType);
                pTaskPartner->SetTargetPos(&m_targetPosOther);
                m_state = PS_WAITING_FOR_TARGET_PT;
                return new CTaskSimpleStandStill(50, false, false, 8.0f);
            }
            m_state = PS_WAITING_FOR_TARGET_PT;
            return new CTaskSimpleStandStill(50, false, false, 8.0f);
        }
        return NULL;
    }

    return NULL;
}

CTask *CTaskComplexPartner::CreateFirstSubTask(CPed *pPed)
{
    if (m_isLeader && m_taskType == CTaskTypes::TASK_COMPLEX_PARTNER_CHAT)
    {
        CTaskComplexPartnerChat *pChatTask = (CTaskComplexPartnerChat *)this;
        if (pChatTask->m_useAudio)
        {
            if (CAEPedSpeechAudioEntity::RequestPedConversation(pPed, m_pPartner))
            {
                pChatTask->m_chatStarted = true;
            }
            else
            {
                if (!pChatTask->m_defaultToNonAudio)
                {
                    return NULL;
                }
                pChatTask->m_useAudio = false;
            }
        }
    }

    pPed->StopPlayingHandSignal();
    return new CTaskSimpleStandStill(50, false, false, 8.0f);
}

CTask *CTaskComplexPartner::ControlSubTask(CPed *pPed)
{
    if (m_state > PS_WAITING_TO_SYNC || !m_pPartner || m_abortTask)
    {
        if (!IsPartnerStillValid(pPed) || m_abortTask)
        {
            if (m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL))
            {
                return NULL;
            }
        }
    }

    if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_GO_TO_POINT_AND_STAND_STILL)
    {
        m_timeout++;
        if (m_timeout > 150)
        {
            if (m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL))
            {
                return NULL;
            }
        }
    }

    pPed->DropEntityThatThisPedIsHolding(true);
    StreamRequiredAnims();

    if (g_ikChainMan.IsLooking(pPed))
    {
        g_ikChainMan.AbortLookAt(pPed, 500);
    }

    return m_pSubTask;
}

void CTaskComplexPartner::CalcTargetPositions(CPed *pPed, CVector *target1, CVector *target2)
{
    CVector pos1 = pPed->GetPosition();
    CVector pos2 = m_pPartner->GetPosition();

    CVector vec = pos2 - pos1;
    CVector target = pos1 + vec * m_meetDist;
    vec.Normalise();

    if (GetTaskType() != CTaskTypes::TASK_COMPLEX_PARTNER_CHAT)
    {
        bool foundPt = false;
        int32 tries = 0;
        while (!foundPt)
        {
            if (tries > 10)
            {
                m_abortTask = true;
                return;
            }
            tries++;

            bool errorFound = false;

            CVector distVec = target - pos1;
            float dist = distVec.Magnitude2D();
            if (dist < 0.7f)
            {
                target += vec * (0.75f - dist);
                errorFound = true;
            }

            distVec = target - pos2;
            dist = distVec.Magnitude2D();
            if (dist < 0.7f)
            {
                target -= vec * (0.75f - dist);
                errorFound = true;
            }

            if (!errorFound)
            {
                foundPt = true;
            }
        }
    }

    *target1 = target - vec * 0.5f;
    *target2 = target + vec * 0.5f;
}

bool8 CTaskComplexPartner::IsPartnerStillValid(CPed *pPed)
{
    if (m_pPartner)
    {
        CTaskComplexPartner *pTaskPartner =
            (CTaskComplexPartner *)m_pPartner->GetPedIntelligence()->FindTaskActiveByType(m_taskType);
        if (pTaskPartner && pTaskPartner->m_pPartner == pPed)
        {
            return true;
        }
    }
    return false;
}

int32 CTaskComplexPartner::GetPartnerState()
{
    CTaskComplexPartner *pTaskPartner =
        (CTaskComplexPartner *)m_pPartner->GetPedIntelligence()->FindTaskActiveByType(m_taskType);
    if (pTaskPartner)
    {
        return pTaskPartner->m_state;
    }
    return PS_NOT_READY;
}

void CTaskComplexPartner::SetTargetPos(CVector *targetPos)
{
    m_targetPos = *targetPos;
}

void CTaskComplexPartner::SetFirstToTargetFlag(bool8 val)
{
    if (m_firstToTarget == -1)
    {
        m_firstToTarget = val;
    }
}

void CTaskComplexPartner::StreamRequiredAnims()
{
    if (m_animsReferenced)
    {
        return;
    }

    if (m_animString[0] == '\0')
    {
        m_animsReferenced = true;
    }
    else
    {
        int32 blockIndex = CAnimManager::GetAnimationBlockIndex(m_animString);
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

void CTaskComplexPartner::RemoveStreamedAnims()
{
    if (!m_animsReferenced)
    {
        return;
    }

    if (m_animString[0] != '\0')
    {
        int32 blockIndex = CAnimManager::GetAnimationBlockIndex(m_animString);
        CAnimManager::RemoveAnimBlockRef(blockIndex);
    }
    m_animsReferenced = false;
}

CTaskComplexPartnerDeal::CTaskComplexPartnerDeal(char *idString, CPed *pPartner, bool8 isLeader, float meetDist,
                                                 CVector targetPos)
    : CTaskComplexPartner(idString, pPartner, isLeader, meetDist, true, 1, targetPos)
{
    m_taskType = GetTaskType();
    strcpy(m_animString, "gangs");
}

CTaskComplexPartnerDeal::~CTaskComplexPartnerDeal()
{
}

CTask *CTaskComplexPartnerDeal::CreateFirstSubTask(CPed *pPed)
{
    return CTaskComplexPartner::CreateFirstSubTask(pPed);
}

void CTaskComplexPartnerDeal::StreamRequiredAnims()
{
    if (!m_animsReferenced)
    {
        if (CTaskComplexGangLeader::ShouldLoadGangAnims())
        {
            int32 blockIndex = CAnimManager::GetAnimationBlockIndex(m_animString);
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
    else
    {
        if (!CTaskComplexGangLeader::ShouldLoadGangAnims())
        {
            int32 blockIndex = CAnimManager::GetAnimationBlockIndex(m_animString);
            CAnimManager::RemoveAnimBlockRef(blockIndex);
            m_animsReferenced = false;
        }
    }
}

CTask *CTaskComplexPartnerDeal::GetPartnerSequence()
{
    CTaskComplexSequence *pTaskSeq = new CTaskComplexSequence();

    if (m_isLeader)
    {
        pTaskSeq->AddTask(new CTaskComplexTurnToFaceEntityOrCoord(
            m_pPartner, CTaskSimpleAchieveHeading::ms_fHeadingChangeRateFrac, 0.02f));
        pTaskSeq->AddTask(new CTaskSimpleRunAnim(ANIM_GANG_PED, ANIM_GANG_DRUGS_DEAL, 4.0f, false));
    }
    else
    {
        pTaskSeq->AddTask(new CTaskComplexTurnToFaceEntityOrCoord(
            m_pPartner, CTaskSimpleAchieveHeading::ms_fHeadingChangeRateFrac, 0.02f));
        pTaskSeq->AddTask(new CTaskSimpleRunAnim(ANIM_GANG_PED, ANIM_GANG_DRUGS_BUY, 4.0f, false));
    }

    return pTaskSeq;
}

CTaskComplexPartnerGreet::CTaskComplexPartnerGreet(char *idString, CPed *pPartner, bool8 isLeader, float meetDist,
                                                   int32 subType, CVector targetPos)
    : CTaskComplexPartner(idString, pPartner, isLeader, meetDist, true, 1, targetPos)
{
    m_subType = subType;
    m_taskType = GetTaskType();
    strcpy(m_animString, "gangs");
}

CTaskComplexPartnerGreet::~CTaskComplexPartnerGreet()
{
}

CTask *CTaskComplexPartnerGreet::CreateFirstSubTask(CPed *pPed)
{
    return CTaskComplexPartner::CreateFirstSubTask(pPed);
}

void CTaskComplexPartnerGreet::StreamRequiredAnims()
{
    if (!m_animsReferenced)
    {
        if (CTaskComplexGangLeader::ShouldLoadGangAnims())
        {
            int32 blockIndex = CAnimManager::GetAnimationBlockIndex(m_animString);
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
    else
    {
        if (!CTaskComplexGangLeader::ShouldLoadGangAnims())
        {
            int32 blockIndex = CAnimManager::GetAnimationBlockIndex(m_animString);
            CAnimManager::RemoveAnimBlockRef(blockIndex);
            m_animsReferenced = false;
        }
    }
}

CTask *CTaskComplexPartnerGreet::GetPartnerSequence()
{
    CTaskComplexSequence *pTaskSeq = new CTaskComplexSequence();

    pTaskSeq->AddTask(new CTaskComplexTurnToFaceEntityOrCoord(
        m_pPartner, CTaskSimpleAchieveHeading::ms_fHeadingChangeRateFrac, 0.001f));

    switch (m_subType)
    {
    case 0:
        pTaskSeq->AddTask(new CTaskSimpleRunAnim(ANIM_GANG_PED, ANIM_GANG_GREET_A, 4.0f, false));
        break;
    case 1:
        pTaskSeq->AddTask(new CTaskSimpleRunAnim(ANIM_GANG_PED, ANIM_GANG_GREET_B, 4.0f, false));
        break;
    case 2:
        if (m_isLeader)
        {
            pTaskSeq->AddTask(new CTaskSimpleRunAnim(ANIM_GANG_PED, ANIM_GANG_GREET_CA, 4.0f, false));
        }
        else
        {
            pTaskSeq->AddTask(new CTaskSimpleRunAnim(ANIM_GANG_PED, ANIM_GANG_GREET_CB, 4.0f, false));
        }
        break;
    case 3:
        pTaskSeq->AddTask(new CTaskSimpleRunAnim(ANIM_GANG_PED, ANIM_GANG_GREET_D, 4.0f, false));
        break;
    case 4:
        pTaskSeq->AddTask(new CTaskSimpleRunAnim(ANIM_GANG_PED, ANIM_GANG_GREET_E, 4.0f, false));
        break;
    case 5:
        pTaskSeq->AddTask(new CTaskSimpleRunAnim(ANIM_GANG_PED, ANIM_GANG_GREET_F, 4.0f, false));
        break;
    }

    int32 time1 = CGeneral::GetRandomNumberInRange(3000, 7000);
    int32 time2 = CGeneral::GetRandomNumberInRange(3000, 7000);
    int32 time3 = CGeneral::GetRandomNumberInRange(3000, 7000);
    int32 time4 = CGeneral::GetRandomNumberInRange(3000, 7000);
    bool8 doTwo = CGeneral::GetRandomTrueFalse();

    if (m_isLeader)
    {
        pTaskSeq->AddTask(new CTaskSimpleDoHandSignal());
        pTaskSeq->AddTask(new CTaskSimpleStandStill(1000, false, false, 8.0f));
        pTaskSeq->AddTask(new CTaskSimpleStandStill(time1, false, false, 8.0f));
        pTaskSeq->AddTask(new CTaskSimpleChat(time2));
        if (doTwo)
        {
            pTaskSeq->AddTask(new CTaskSimpleStandStill(time3, false, false, 8.0f));
            pTaskSeq->AddTask(new CTaskSimpleChat(time4));
        }
    }
    else
    {
        pTaskSeq->AddTask(new CTaskSimpleStandStill(1000, false, false, 8.0f));
        pTaskSeq->AddTask(new CTaskSimpleDoHandSignal());
        pTaskSeq->AddTask(new CTaskSimpleChat(time1));
        pTaskSeq->AddTask(new CTaskSimpleStandStill(time2, false, false, 8.0f));
        if (doTwo)
        {
            pTaskSeq->AddTask(new CTaskSimpleStandStill(time3, false, false, 8.0f));
            pTaskSeq->AddTask(new CTaskSimpleChat(time4));
        }
    }

    return pTaskSeq;
}

CTaskComplexPartnerChat::CTaskComplexPartnerChat(char *idString, CPed *pPartner, bool8 isLeader, float meetDist,
                                                 int32 numLoops, bool8 useAudio, bool8 defaultToNonAudio,
                                                 CVector targetPos)
    : CTaskComplexPartner(idString, pPartner, isLeader, meetDist, false, numLoops, targetPos)
{
    m_taskType = GetTaskType();
    m_chatStarted = false;
    m_useAudio = useAudio;
    if (useAudio)
    {
        m_numLoops = 4;
    }
    m_defaultToNonAudio = defaultToNonAudio;

    strcpy(m_idString, idString);
}

CTaskComplexPartnerChat::~CTaskComplexPartnerChat()
{
    if (m_useAudio && m_chatStarted)
    {
        CAEPedSpeechAudioEntity::ReleasePedConversation();
    }
}

bool CTaskComplexPartnerChat::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    if (m_pSubTask->MakeAbortable(pPed, iPriority, pEvent) == true)
    {
        if (m_useAudio && m_chatStarted)
        {
            CAEPedSpeechAudioEntity::ReleasePedConversation();
            m_chatStarted = false;
        }
        return true;
    }
    return false;
}

CTask *CTaskComplexPartnerChat::GetPartnerSequence()
{
    Int16 LeaderContext;
    Int16 FollowerContext;
    CTaskComplexSequence *pTaskSeq = new CTaskComplexSequence();

    pTaskSeq->AddTask(new CTaskComplexTurnToFaceEntityOrCoord(
        m_pPartner, CTaskSimpleAchieveHeading::ms_fHeadingChangeRateFrac, 0.001f));

    // a pseudo-random split of the chat time between the two lines, from the loop count and the target position
    int32 perc = (int32)(m_numLoops * 16 + m_targetPos.x + m_targetPos.y + m_targetPos.z);
    perc &= 127;

    float ratio1 = perc / 128.0f;
    float ratio2 = 1.0f - ratio1;

    int32 chatTime1 = (int32)(ratio1 * 3000.0f + 3500.0f);
    int32 chatTime2 = (int32)(ratio2 * 3000.0f + 3500.0f);

    if (!m_isLeader)
    {
        CTaskComplexPartnerChat *pPartnerChatTask =
            (CTaskComplexPartnerChat *)m_pPartner->GetPedIntelligence()->FindTaskByType(
                CTaskTypes::TASK_COMPLEX_PARTNER_CHAT);
        m_useAudio = pPartnerChatTask->m_useAudio;
    }

    if (m_useAudio)
    {
        LeaderContext = CAEPedSpeechAudioEntity::s_Conversation[3 - m_numLoops][0];
        FollowerContext = CAEPedSpeechAudioEntity::s_Conversation[3 - m_numLoops][1];

        if (3 - m_numLoops == CAEPedSpeechAudioEntity::s_ConversationLength)
        {
            m_numLoops = 0;
        }

        if (m_isLeader)
        {
            pTaskSeq->AddTask(new CTaskComplexChat(true, m_pPartner, m_numLoops, LeaderContext));
            pTaskSeq->AddTask(new CTaskComplexChat(false, m_pPartner, m_numLoops, LeaderContext));
        }
        else
        {
            pTaskSeq->AddTask(new CTaskComplexChat(false, m_pPartner, m_numLoops, FollowerContext));
            pTaskSeq->AddTask(new CTaskComplexChat(true, m_pPartner, m_numLoops, FollowerContext));
        }
    }
    else
    {
        if (m_isLeader)
        {
            pTaskSeq->AddTask(new CTaskSimpleChat(chatTime1));
            pTaskSeq->AddTask(new CTaskSimpleStandStill(chatTime2, false, false, 8.0f));
        }
        else
        {
            pTaskSeq->AddTask(new CTaskSimpleStandStill(chatTime1, false, false, 8.0f));
            pTaskSeq->AddTask(new CTaskSimpleChat(chatTime2));
        }
    }

    return pTaskSeq;
}

CTaskComplexChat::CTaskComplexChat(bool8 isChatter, CPed *pPartner, int32 stage, Int16 globalSpeechContext)
{
    m_isChatter = isChatter;
    m_pPartner = pPartner;
    m_stage = stage;
    m_GlobalSpeechContext = globalSpeechContext;

    if (m_pPartner)
    {
        REGREF(m_pPartner, (CEntity **)&m_pPartner);
    }

    m_taskFinished = false;
    m_timeout = 0;
}

CTaskComplexChat::~CTaskComplexChat()
{
    TIDYREF(m_pPartner, (CEntity **)&m_pPartner);
}

CTask *CTaskComplexChat::Clone() const
{
    CTaskComplexChat *pTask = new CTaskComplexChat(m_isChatter, m_pPartner, m_stage, m_GlobalSpeechContext);
    pTask->m_taskFinished = m_taskFinished;
    return pTask;
}

CTask *CTaskComplexChat::CreateNextSubTask(CPed *pPed)
{
    return NULL;
}

CTask *CTaskComplexChat::CreateFirstSubTask(CPed *pPed)
{
    int32 rand;

    if (!m_pPartner)
    {
        return NULL;
    }

    if (m_isChatter)
    {
        if (m_GlobalSpeechContext >= 0)
        {
            pPed->Say(m_GlobalSpeechContext, 0, 1.0f, false, false, false);
        }

        g_InterestingEvents.Add(CInterestingEvents::EPedsChatting, pPed);

        switch (m_GlobalSpeechContext)
        {
        case CONTEXT_GLOBAL_PCONV_DISMISS:
        case CONTEXT_GLOBAL_PCONV_PART_FEM:
        case CONTEXT_GLOBAL_PCONV_PART_MALE:
            rand = CGeneral::GetRandomNumberInRange(0, 3);
            switch (rand)
            {
            case 0:
                return new CTaskSimpleRunAnim(ANIM_STD_PED, ANIM_STD_ENDCHAT1, 4.0f, false);
            case 1:
                return new CTaskSimpleRunAnim(ANIM_STD_PED, ANIM_STD_ENDCHAT2, 4.0f, false);
            case 2:
                return new CTaskSimpleRunAnim(ANIM_STD_PED, ANIM_STD_ENDCHAT3, 4.0f, false);
            }
            break;
        default:
            return new CTaskSimpleChat(999999);
        }
    }
    else
    {
        return new CTaskSimpleStandStill(999999, false, false, 8.0f);
    }

    return new CTaskSimpleChat(4000);
}

CTask *CTaskComplexChat::ControlSubTask(CPed *pPed)
{
    if (!m_pPartner)
    {
        return NULL;
    }

    if (m_taskFinished)
    {
        if (m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL))
        {
            return NULL;
        }
    }

    CTaskComplexChat *pPartnerChatTask =
        (CTaskComplexChat *)m_pPartner->GetPedIntelligence()->FindTaskByType(CTaskTypes::TASK_COMPLEX_CHAT);
    if (pPartnerChatTask)
    {
        if (pPartnerChatTask->m_stage < m_stage)
        {
            m_taskFinished = true;
        }

        if (!pPartnerChatTask->m_taskFinished)
        {
            if (m_isChatter == pPartnerChatTask->m_isChatter)
            {
                m_taskFinished = true;
            }
        }
    }

    if (m_isChatter && !pPed->GetPedTalking())
    {
        if (pPartnerChatTask && !pPartnerChatTask->m_taskFinished && !pPartnerChatTask->m_isChatter)
        {
            m_taskFinished = true;
            pPartnerChatTask->m_taskFinished = true;
        }

        m_timeout++;
        if (m_timeout > 50)
        {
            m_taskFinished = true;
            if (pPartnerChatTask)
            {
                pPartnerChatTask->m_taskFinished = true;
            }
        }
    }

    return m_pSubTask;
}

CTaskComplexPartnerShove::CTaskComplexPartnerShove(char *idString, CPed *pPartner, bool8 isLeader, float meetDist,
                                                   int32 numLoops, CVector targetPos)
    : CTaskComplexPartner(idString, pPartner, isLeader, meetDist, false, numLoops, targetPos)
{
    m_numLoops = numLoops;
    m_taskType = GetTaskType();
}

CTaskComplexPartnerShove::~CTaskComplexPartnerShove()
{
}

CTask *CTaskComplexPartnerShove::GetPartnerSequence()
{
    CTaskComplexSequence *pTaskSeq = new CTaskComplexSequence();

    pTaskSeq->AddTask(new CTaskComplexTurnToFaceEntityOrCoord(
        m_pPartner, CTaskSimpleAchieveHeading::ms_fHeadingChangeRateFrac, 0.001f));

    int32 perc;

    float ratio1;
    float ratio2;

    if (m_isLeader)
    {
        pTaskSeq->AddTask(new CTaskSimpleRunAnim(ANIM_STD_PED, ANIM_STD_SHOVE, 4.0f, false));
    }
    else
    {
        pTaskSeq->AddTask(new CTaskSimpleRunAnim(ANIM_STD_PED, ANIM_STD_HANDSUP, 4.0f, false));
    }

    return pTaskSeq;
}

const float CTaskComplexWalkAlongsidePed::ms_fTargetSlowDownDist = 5.0f;

CTaskComplexWalkAlongsidePed::CTaskComplexWalkAlongsidePed(CPed *pTargetPed, float giveUpDist)
    : m_pTargetPed(pTargetPed),
      m_giveUpDist(giveUpDist),
      m_Offset(0.0f, 0.0f, 0.0f)
{
    REGREF(m_pTargetPed, (CEntity **)&m_pTargetPed);

    m_giveUpDist = giveUpDist;
}

CTaskComplexWalkAlongsidePed::~CTaskComplexWalkAlongsidePed()
{
    TIDYREF(m_pTargetPed, (CEntity **)&m_pTargetPed);
}

bool CTaskComplexWalkAlongsidePed::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    return m_pSubTask->MakeAbortable(pPed, iPriority, pEvent);
}

CTask *CTaskComplexWalkAlongsidePed::CreateFirstSubTask(CPed *pPed)
{
    if (!m_pTargetPed)
    {
        return NULL;
    }

    if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle)
    {
        return CreateSubTask(CTaskTypes::TASK_COMPLEX_LEAVE_CAR, pPed);
    }

    return CreateSubTask(CTaskTypes::TASK_COMPLEX_SEEK_ENTITY, pPed);
}

CTask *CTaskComplexWalkAlongsidePed::CreateNextSubTask(CPed *pPed)
{
    if (!m_pTargetPed)
    {
        return NULL;
    }

    CTask *pNewSubTask = NULL;
    switch (m_pSubTask->GetTaskType())
    {
    case CTaskTypes::TASK_SIMPLE_STAND_STILL:
    case CTaskTypes::TASK_COMPLEX_LEAVE_CAR:
        pNewSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_SEEK_ENTITY, pPed);
        break;
    case CTaskTypes::TASK_COMPLEX_SEEK_ENTITY:
        pNewSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_STAND_STILL, pPed);
        break;
    }

    return pNewSubTask;
}

CTask *CTaskComplexWalkAlongsidePed::CreateSubTask(const int iSubTaskType, CPed *pPed) const
{
    CTask *pSubTask;

    switch (iSubTaskType)
    {
    case CTaskTypes::TASK_COMPLEX_LEAVE_CAR:
        pSubTask = new CTaskComplexLeaveCar(pPed->m_pMyVehicle, 0, 0, true, false);
        break;

    case CTaskTypes::TASK_COMPLEX_SEEK_ENTITY:
    {
        pSubTask = new TTaskComplexSeekEntityXYOffset(m_pTargetPed, 50000, 1000, 0.5f, 5.0f, 2.0f, false, false);
        CEntitySeekPosCalculatorXYOffset seekPosCalculator(m_Offset);
        ((TTaskComplexSeekEntityXYOffset *)pSubTask)->SetEntitySeekPosCalculator(seekPosCalculator);
        ((TTaskComplexSeekEntityXYOffset *)pSubTask)->SetTrackingEntity(true);
        ((TTaskComplexSeekEntityXYOffset *)pSubTask)->SetMaximumMoveState(PEDMOVE_SPRINT);
        break;
    }

    case CTaskTypes::TASK_SIMPLE_STAND_STILL:
        pSubTask = new CTaskSimpleStandStill(10, false, false, 8.0f);
        break;

    default:
        pSubTask = NULL;
        break;
    }

    return pSubTask;
}

CTask *CTaskComplexWalkAlongsidePed::ControlSubTask(CPed *pPed)
{
    if (!m_pTargetPed)
    {
        if (m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL))
        {
            return NULL;
        }
        return m_pSubTask;
    }

    CAnimBlendAssociation *pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPed->GetRwObject(), ANIM_STD_WALK);
    CAnimBlendAssociation *pTargetAnim =
        RpAnimBlendClumpGetAssociation((RpClump *)m_pTargetPed->GetRwObject(), ANIM_STD_WALK);

    int eTargetMoveState = m_pTargetPed->GetPedIntelligence()->GetMoveStateFromGoToTask();
    bool bTargetIsMoving =
        eTargetMoveState == PEDMOVE_WALK || eTargetMoveState == PEDMOVE_RUN || eTargetMoveState == PEDMOVE_SPRINT;

    CVector vDiff = m_pTargetPed->GetPosition() - pPed->GetPosition();
    vDiff.z = 0.0f;

    float fDistSqr = vDiff.MagnitudeSqr();
    if (fDistSqr > m_giveUpDist * m_giveUpDist)
    {
        return NULL;
    }

    bool bFiddledWithAnimSpeed = false;
    bool bFiddledWithTargetPedAnimSpeed = false;

    if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_SEEK_ENTITY)
    {
        bool bStuck = pPed->GetPedIntelligence()->GetStaticCounter() > 8;

        TTaskComplexSeekEntityXYOffset *pSeekEntityTask = (TTaskComplexSeekEntityXYOffset *)m_pSubTask;
        CEntitySeekPosCalculatorXYOffset *xyoffset = pSeekEntityTask->GetEntitySeekPosCalculator();
        xyoffset->SetOffset(m_Offset);
        pSeekEntityTask->SetGoToPointDistance(3.0f);

        CTaskComplexFollowNodeRoute *pTaskNodeRoute =
            (CTaskComplexFollowNodeRoute *)pPed->GetPedIntelligence()->FindTaskActiveByType(
                CTaskTypes::TASK_COMPLEX_FOLLOW_NODE_ROUTE);
        CTaskSimpleGoToPoint *pTaskGoToPoint = (CTaskSimpleGoToPoint *)pPed->GetPedIntelligence()->FindTaskActiveByType(
            CTaskTypes::TASK_SIMPLE_GO_TO_POINT);

        if (!pTaskNodeRoute && pTaskGoToPoint)
        {
            CVector vTarget = m_pTargetPed->GetMatrix() * m_Offset;
            CVector vGotoTargetDiff = vTarget - pPed->GetPosition();
            vGotoTargetDiff.z = 0.0f;

            const float fDistToExtendTargetSqr = 2.0f;
            const float fDistToSlowDownSqr = 0.0625f;
            const float fDistToSpeedUpSqr = 0.0625f;

            const float fSpeedInc = 0.0125f;
            const float fSpeedEqual = 0.013f;
            const float fMinSpeed = 0.85f;
            const float fMaxSpeed = 1.25f;

            if (bTargetIsMoving)
            {
                float plane_d = DotProduct(vTarget, m_pTargetPed->GetMatrix().GetForward());
                float fDistInFront = DotProduct(pPed->GetPosition(), m_pTargetPed->GetMatrix().GetForward()) - plane_d;
                float fSpeed, fDesiredSpeed;

                if (fDistInFront < 0.0f)
                {
                    float fGotoTargetDistSqr = vGotoTargetDiff.MagnitudeSqr();

                    if (pAnim && fGotoTargetDistSqr < fDistToExtendTargetSqr)
                    {
                        vTarget += m_pTargetPed->GetMatrix().GetForward() * 2.0f;
                    }

                    if (pAnim && fGotoTargetDistSqr < fDistToSlowDownSqr)
                    {
                        pAnim->SetSpeed(CMaths::Max(pAnim->GetSpeed() - fSpeedInc, fMinSpeed));
                        bFiddledWithAnimSpeed = true;
                        if (pTargetAnim)
                        {
                            pTargetAnim->SetSpeed(CMaths::Min(pTargetAnim->GetSpeed() + fSpeedInc, fMaxSpeed));
                            bFiddledWithTargetPedAnimSpeed = true;
                        }
                    }
                    else if (pAnim && fGotoTargetDistSqr > fDistToSpeedUpSqr)
                    {
                        pAnim->SetSpeed(CMaths::Min(pAnim->GetSpeed() + fSpeedInc, fMaxSpeed));
                        bFiddledWithAnimSpeed = true;
                        if (pTargetAnim)
                        {
                            pTargetAnim->SetSpeed(CMaths::Max(pTargetAnim->GetSpeed() - fSpeedInc, fMinSpeed));
                            bFiddledWithTargetPedAnimSpeed = true;
                        }
                    }
                    else if (pAnim)
                    {
                        fSpeed = pAnim->GetSpeed();
                        pPed->SetMoveAnimSpeed(pAnim);
                        fDesiredSpeed = pAnim->GetSpeed();
                        if (!CMaths::Eq(fSpeed, fDesiredSpeed, fSpeedEqual))
                        {
                            if (fSpeed > fDesiredSpeed)
                            {
                                fSpeed -= fSpeedInc;
                            }
                            else
                            {
                                fSpeed += fSpeedInc;
                            }
                        }
                        pAnim->SetSpeed(fSpeed);
                        bFiddledWithAnimSpeed = true;

                        if (pTargetAnim)
                        {
                            fSpeed = pTargetAnim->GetSpeed();
                            m_pTargetPed->SetMoveAnimSpeed(pTargetAnim);
                            fDesiredSpeed = pTargetAnim->GetSpeed();
                            if (!CMaths::Eq(fSpeed, fDesiredSpeed, fSpeedEqual))
                            {
                                if (fSpeed > fDesiredSpeed)
                                {
                                    fSpeed -= fSpeedInc;
                                }
                                else
                                {
                                    fSpeed += fSpeedInc;
                                }
                            }
                            pTargetAnim->SetSpeed(fSpeed);
                            bFiddledWithTargetPedAnimSpeed = true;
                        }
                    }
                }
            }

            pTaskGoToPoint->SetTarget(vTarget, CTaskSimpleGoTo::ms_fTargetRadius, false);
        }

        if (fDistSqr < 4.0f && bStuck)
        {
            if (m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL) == true)
            {
                m_Offset = vDiff;
                return CreateSubTask(CTaskTypes::TASK_SIMPLE_STAND_STILL, pPed);
            }
        }
    }

    pPed->m_nPedFlags.bMoveAnimSpeedHasBeenSetByTask = bFiddledWithAnimSpeed;
    m_pTargetPed->m_nPedFlags.bMoveAnimSpeedHasBeenSetByTask = bFiddledWithTargetPedAnimSpeed;

    return m_pSubTask;
}

CTaskComplexWaitForPed::CTaskComplexWaitForPed(CPed *pPed, float targetDist, int32 timeout, bool8 lookAtPed)
{
    m_pPed = pPed;
    m_targetDist = targetDist;
    m_timeout = timeout;
    m_lookAtPed = lookAtPed;

    REGREF(m_pPed, (CEntity **)&m_pPed);
}

CTaskComplexWaitForPed::~CTaskComplexWaitForPed()
{
    TIDYREF(m_pPed, (CEntity **)&m_pPed);
}

bool CTaskComplexWaitForPed::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    return true;
}

CTask *CTaskComplexWaitForPed::CreateNextSubTask(CPed *pPed)
{
    return NULL;
}

CTask *CTaskComplexWaitForPed::CreateFirstSubTask(CPed *pPed)
{
    if (m_pPed)
    {
        m_timer.Set(CTimer::GetTimeInMilliseconds(), m_timeout);
        m_frameCounter = 0;
        return new CTaskSimpleStandStill(999999, false, false, 8.0f);
    }
    return NULL;
}

CTask *CTaskComplexWaitForPed::ControlSubTask(CPed *pPed)
{
    if (!m_pPed)
    {
        return NULL;
    }

    if (!m_pPed->IsAlive())
    {
        CEventDeadPed event(m_pPed, false, CTimer::GetTimeInMilliseconds());
        event.SetResponseTaskType(CTaskTypes::TASK_COMPLEX_INVESTIGATE_DEAD_PED);
        pPed->GetPedIntelligence()->AddEvent(event, false);
        return NULL;
    }

    if (m_timer.IsSet() && m_timer.IsOutOfTime())
    {
        return NULL;
    }

    float distSq;
    CTaskComplexWalkAlongsidePed *pTaskWalkAlongsidePed =
        (CTaskComplexWalkAlongsidePed *)m_pPed->GetPedIntelligence()->FindTaskByType(
            CTaskTypes::TASK_COMPLEX_WALK_ALONGSIDE_PED);
    if (pTaskWalkAlongsidePed)
    {
        CVector vTargetPos = pPed->GetMatrix() * pTaskWalkAlongsidePed->GetTargetOffset();
        distSq = (vTargetPos - m_pPed->GetPosition()).MagnitudeSqr();
    }
    else
    {
        distSq = (pPed->GetPosition() - m_pPed->GetPosition()).MagnitudeSqr();
    }

    if (distSq < m_targetDist * m_targetDist)
    {
        return NULL;
    }

    if (m_lookAtPed && !m_frameCounter)
    {
        CVector pedToTarget = m_pPed->GetPosition() - pPed->GetPosition();
        float heading = CGeneral::GetRadianAngleBetweenPoints(pedToTarget.x, pedToTarget.y, 0.0f, 0.0f);
        heading = CGeneral::LimitRadianAngle(heading);
        pPed->SetDesiredHeading(heading);
    }

    if (++m_frameCounter > 10)
    {
        m_frameCounter = 0;
    }

    return m_pSubTask;
}

CTaskComplexBeInCouple::CTaskComplexBeInCouple(CPed *pPed, bool8 isLeader, bool8 holdHands, bool8 lookAtEachOther,
                                               float giveUpDist)
{
    m_pPed = pPed;
    m_isLeader = isLeader;
    m_holdHands = holdHands;
    m_lookAtEachOther = lookAtEachOther;
    m_giveUpDist = giveUpDist;

    m_prevSide = SIDE_NONE;

    if (m_pPed)
    {
        REGREF(m_pPed, (CEntity **)&m_pPed);
    }
}

CTaskComplexBeInCouple::~CTaskComplexBeInCouple()
{
    TIDYREF(m_pPed, (CEntity **)&m_pPed);
}

bool CTaskComplexBeInCouple::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    if (pEvent && m_pPed && pEvent->HasEditableResponse() == true)
    {
        CEventEditableResponse *pEventER = (CEventEditableResponse *)pEvent;
        bool witnessStore = pEventER->m_bWitnessedFirstHand;
        pEventER->m_bWitnessedFirstHand = false;

        if (pEvent->GetEventType() == CEventTypes::EVENT_DAMAGE ||
            pEvent->GetEventType() == CEventTypes::EVENT_GUN_AIMED_AT ||
            pEvent->GetEventType() == CEventTypes::EVENT_SHOT_FIRED)
        {
            m_pPed->GetPedIntelligence()->AddEvent(*pEventER, false);
        }

        pEventER->m_bWitnessedFirstHand = witnessStore;
    }

    AbortArmIK(pPed);
    return true;
}

CTask *CTaskComplexBeInCouple::CreateNextSubTask(CPed *pPed)
{
    if (!m_pPed)
    {
        AbortArmIK(pPed);
        return NULL;
    }

    if (m_isLeader)
    {
        AbortArmIK(pPed);
        return new CTaskComplexWanderStandard(PEDMOVE_WALK, CGeneral::GetRandomNumberInRange(0, 8));
    }
    else
    {
        AbortArmIK(pPed);
        return new CTaskComplexWalkAlongsidePed(m_pPed, m_giveUpDist);
    }
}

CTask *CTaskComplexBeInCouple::CreateFirstSubTask(CPed *pPed)
{
    return CreateNextSubTask(pPed);
}

CTask *CTaskComplexBeInCouple::ControlSubTask(CPed *pPed)
{
    if (!m_pPed || !m_pPed->IsAlive())
    {
        AbortArmIK(pPed);
        return NULL;
    }

    bool8 endTask = false;
    if (m_isLeader)
    {
        CTaskComplexBeInCouple *pTask = (CTaskComplexBeInCouple *)m_pPed->GetPedIntelligence()->FindTaskByType(
            CTaskTypes::TASK_COMPLEX_BE_IN_COUPLE);
        if (!pTask || pTask->m_isLeader || pTask->m_pPed != pPed)
        {
            endTask = true;
        }
    }
    else
    {
        CTaskComplexBeInCouple *pTask = (CTaskComplexBeInCouple *)m_pPed->GetPedIntelligence()->FindTaskByType(
            CTaskTypes::TASK_COMPLEX_BE_IN_COUPLE);
        if (!pTask || !pTask->m_isLeader || pTask->m_pPed != pPed)
        {
            endTask = true;
        }
    }

    if (endTask)
    {
        AbortArmIK(pPed);
        return NULL;
    }

    CTaskComplexBeInCouple *pMyActiveTask = (CTaskComplexBeInCouple *)pPed->GetPedIntelligence()->FindTaskActiveByType(
        CTaskTypes::TASK_COMPLEX_BE_IN_COUPLE);
    CTaskComplexBeInCouple *pTheirActiveTask =
        (CTaskComplexBeInCouple *)m_pPed->GetPedIntelligence()->FindTaskActiveByType(
            CTaskTypes::TASK_COMPLEX_BE_IN_COUPLE);

    int32 currSide = GetPartnerSide(pPed);

    if (!m_isLeader)
    {
        CTaskComplexWalkAlongsidePed *pWalkAlongsidePedTask =
            (CTaskComplexWalkAlongsidePed *)pPed->GetPedIntelligence()->FindTaskByType(
                CTaskTypes::TASK_COMPLEX_WALK_ALONGSIDE_PED);
        if (pWalkAlongsidePedTask)
        {
            float fOffset = 1.05f;
            if (currSide == SIDE_LEFT)
            {
                pWalkAlongsidePedTask->SetTargetOffset(CVector(-fOffset, 0.0f, 0.0f));
            }
            else
            {
                pWalkAlongsidePedTask->SetTargetOffset(CVector(fOffset, 0.0f, 0.0f));
            }
        }
    }

    CVector pedToTarget = m_pPed->GetPosition() - pPed->GetPosition();
    pedToTarget.z = 0.0f;
    float pedPedDistSqr = pedToTarget.MagnitudeSqr();

    if (pedPedDistSqr > m_giveUpDist * m_giveUpDist || !pMyActiveTask || !pTheirActiveTask)
    {
        AbortArmIK(pPed);
        return NULL;
    }

    if (pedPedDistSqr > 4.0f && m_isLeader)
    {
        AbortArmIK(pPed);
        CTaskComplexWaitForPed *pTaskWait =
            (CTaskComplexWaitForPed *)pPed->GetPedIntelligence()->FindTaskByType(CTaskTypes::TASK_COMPLEX_WAIT_FOR_PED);
        if (!pTaskWait)
        {
            return new CTaskComplexWaitForPed(m_pPed, 0.75f, 20000, false);
        }
    }

    if (m_holdHands)
    {
        CVector handPos = pedToTarget * 0.5f + pPed->GetPosition();

        if (pedPedDistSqr < 2.25f)
        {
            if (currSide != m_prevSide)
            {
                AbortArmIK(pPed);
            }

            if (currSide == SIDE_LEFT)
            {
                g_ikChainMan.PointArm("CTaskComplexBeInCouple", 0, pPed, NULL, -1, &handPos, 0.5f, 250, 30.0f);
                m_prevSide = SIDE_LEFT;
            }
            else
            {
                g_ikChainMan.PointArm("CTaskComplexBeInCouple", 1, pPed, NULL, -1, &handPos, 0.5f, 250, 30.0f);
                m_prevSide = SIDE_RIGHT;
            }
        }
        else
        {
            AbortArmIK(pPed);
        }
    }

    if (m_lookAtEachOther)
    {
        if (!g_ikChainMan.IsLooking(pPed))
        {
            if (CGeneral::GetRandomNumberInRange(0, 100) > 80)
            {
                int32 time = CGeneral::GetRandomNumberInRange(2000, 4000);
                g_ikChainMan.LookAt("TaskBeInCouple", pPed, m_pPed, time, BONETAG_HEAD, NULL, false, IK_LOOK_AT_SPEED,
                                    IK_LOOK_AT_BLEND_TIME, IK_LOOK_AT_PRIORITY, false);
            }
        }

        if (!g_ikChainMan.IsLooking(m_pPed))
        {
            if (CGeneral::GetRandomNumberInRange(0, 100) > 80)
            {
                int32 time = CGeneral::GetRandomNumberInRange(2000, 4000);
                g_ikChainMan.LookAt("TaskBeInCouple", m_pPed, pPed, time, BONETAG_HEAD, NULL, false, IK_LOOK_AT_SPEED,
                                    IK_LOOK_AT_BLEND_TIME, IK_LOOK_AT_PRIORITY, false);
            }
        }
    }

    return m_pSubTask;
}

void CTaskComplexBeInCouple::AbortArmIK(CPed *pPed)
{
    if (g_ikChainMan.IsArmPointing(0, pPed))
    {
        g_ikChainMan.AbortPointArm(0, pPed, 250);
    }

    if (g_ikChainMan.IsArmPointing(1, pPed))
    {
        g_ikChainMan.AbortPointArm(1, pPed, 250);
    }
}

// the compare's select has the row of `return SIDE_LEFT;` (two tabs in, two lines above the `}`), which this form
// gives and `if (fDist >= fEps) return SIDE_RIGHT;` doesn't (#2626); the DotProduct operand order and the negated
// fPlaneDist are the DWARF's (DotProduct's v1 in r1/r3, fPlaneDist with no location)
int32 CTaskComplexBeInCouple::GetPartnerSide(CPed *pPed)
{
    CVector vRight = m_pPed->GetMatrix().GetRight();
    float fPlaneDist = -DotProduct(m_pPed->GetPosition(), vRight);
    float fDist = DotProduct(pPed->GetPosition(), vRight) + fPlaneDist;
    float fEps = 0.0f;

    if (fDist < fEps)
        return SIDE_LEFT;
    return SIDE_RIGHT;
}
