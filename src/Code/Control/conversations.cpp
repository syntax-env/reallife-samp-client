#include "conversations.h"
#include "gangwars.h"
#include "../Audio/AudioEngine.h"
#include "../Audio/AEPedSpeechAudioEntity.h"
#include "../Audio/PC/GlobalSpeechContexts.h"
#include "../Clothes/clothes.h"
#include "../Core/Clock.h"
#include "../Core/Debug.h"
#include "../Core/General.h"
#include "../Core/Pad.h"
#include "../Core/Pools.h"
#include "../Core/Stats.h"
#include "../Core/Timer.h"
#include "../Core/player.h"
#include "../Event/Events.h"
#include "../Ragdoll/IKChain.h"
#include "../Maths/Vector.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Peds/Ped.h"
#include "../Peds/copped.h"
#include "../Peds/PedGroup.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/PlayerPed.h"
#include "../Renderer/weather.h"
#include "../Task/TaskAttack.h"
#include "../Task/TaskBasic.h"
#include "../Task/TaskManager.h"
#include "../Text/messages.h"
#include "../Text/text.h"
#include "../Vehicles/Vehicle.h"
#include <string.h>

void MakeUpperCase(char *pString);

CConversationNode CConversations::m_aNodes[50];
CTempConversationNode CConversations::m_aTempNodes[12];
CConversationForPed CConversations::m_aConversations[14];
bool CConversations::m_bSettingUpConversation;
CPed *CConversations::m_pSettingUpConversationPed;
Int32 CConversations::m_SettingUpConversationNumNodes;
Int32 CConversations::m_AwkwardSayStatus;
UInt32 CPedToPlayerConversations::m_State;
CPed *CPedToPlayerConversations::m_pPed;
UInt32 CPedToPlayerConversations::m_Topic;
UInt32 CPedToPlayerConversations::m_StartTime;
UInt32 CPedToPlayerConversations::m_TimeOfLastPlayerConversation;
bool CPedToPlayerConversations::m_bPositiveOpening;
bool CPedToPlayerConversations::m_bPositiveReply;

void CConversationNode::Clear()
{
    m_Name[0] = '\0';
    m_NodeYes = m_NodeNo = -1;
    m_Speech = m_SpeechY = m_SpeechN = 0;
}

void CConversationNode::ClearRecursively()
{
    if (m_NodeYes >= 0)
    {
        CConversations::m_aNodes[m_NodeYes].ClearRecursively();
    }
    if (m_NodeNo >= 0)
    {
        CConversations::m_aNodes[m_NodeNo].ClearRecursively();
    }
    Clear();
}

void CConversationForPed::Clear(bool bDontClearNodes)
{
    if (!bDontClearNodes)
        CConversations::m_aNodes[m_FirstNode].ClearRecursively();

    m_FirstNode = -1;
    m_CurrentNode = -1;
    m_pPed = NULL;
    m_LastChange = 0;
    m_LastTimeWeWereCloseEnough = 0;
}

void CConversations::Clear()
{
    Int32 C;

    for (C = 0; C < 14; C++)
    {
        m_aConversations[C].Clear(true);
    }

    for (C = 0; C < 50; C++)
    {
        m_aNodes[C].Clear();
    }

    m_bSettingUpConversation = false;
    m_AwkwardSayStatus = AWKWARDSAY_INACTIVE;
}

void CConversations::Update()
{
    // a negative speech ID is mission audio (AwkwardSay): load it, play it, and hold the conversations till it's done
    switch (m_AwkwardSayStatus)
    {
    case AWKWARDSAY_INACTIVE:
        break;
    case AWKWARDSAY_LOADING:
        if (AudioEngine.GetMissionAudioLoadingStatus(0) == 1)
        {
            AudioEngine.PlayLoadedMissionAudio(0);
            m_AwkwardSayStatus = AWKWARDSAY_PLAYING;
        }
        return;
    case AWKWARDSAY_PLAYING:
        if (!AudioEngine.IsMissionAudioSampleFinished(0))
            return;
        m_AwkwardSayStatus = AWKWARDSAY_INACTIVE;
        break;
    }

    for (Int32 C = 0; C < 14; C++)
    {
        m_aConversations[C].Update();
    }
}

void CConversationForPed::Update()
{
    if (m_pPed && m_bEnabled)
    {
        if (IsPlayerInPositionForConversation(false) == true)
        {
            if (CTimer::GetTimeInMilliseconds() > m_LastTimeWeWereCloseEnough + 10000 ||
                (m_Status == STATUS_PLAYER_SPEAKING &&
                 (CTimer::GetTimeInMilliseconds() > m_LastChange + 4000 || CPad::GetPad(0)->ConversationNoJustDown() ||
                  CPad::GetPad(0)->ConversationYesJustDown())))
            {
                if (!m_bSuppressSubtitles)
                {
                    CMessages::ClearSmallMessagesOnly();
                    CMessages::AddMessageJumpQ(CConversations::m_aNodes[m_CurrentNode].m_Name,
                                               TheText.Get(CConversations::m_aNodes[m_CurrentNode].m_Name), 4000, 1,
                                               true);
                }
                if (CConversations::m_aNodes[m_CurrentNode].m_Speech > 0)
                    m_pPed->Say(CConversations::m_aNodes[m_CurrentNode].m_Speech, 0, 1.0f, false, false, false);
                if (CConversations::m_aNodes[m_CurrentNode].m_Speech < 0)
                    CConversations::AwkwardSay(-CConversations::m_aNodes[m_CurrentNode].m_Speech, m_pPed);
                m_Status = STATUS_PED_SPEAKING;
                m_LastChange = m_LastTimeWeWereCloseEnough = CTimer::GetTimeInMilliseconds();
            }
            else
            {
                if (CTimer::GetTimeInMilliseconds() > m_LastChange + 400 &&
                    (m_Status == STATUS_INACTIVE || m_Status == STATUS_PED_SPEAKING ||
                     m_Status == STATUS_WAITINGFORINPUT))
                {
                    if (CConversations::m_aNodes[m_CurrentNode].m_NodeNo >= 0 &&
                        CPad::GetPad(0)->ConversationNoJustDown())
                    {
                        if (!m_bSuppressSubtitles)
                        {
                            CMessages::ClearSmallMessagesOnly();
                            strcpy(gString, CConversations::m_aNodes[m_CurrentNode].m_Name);
                            strcat(gString, "N");
                            CMessages::AddMessageJumpQ(gString, TheText.Get(gString), 4000, 3, true);
                        }
                        if (CConversations::m_aNodes[m_CurrentNode].m_SpeechN > 0)
                            FindPlayerPed(-1)->Say(CConversations::m_aNodes[m_CurrentNode].m_SpeechN, 0, 1.0f, false,
                                                   false, false);
                        if (CConversations::m_aNodes[m_CurrentNode].m_SpeechN < 0)
                            CConversations::AwkwardSay(-CConversations::m_aNodes[m_CurrentNode].m_SpeechN,
                                                       FindPlayerPed(-1));
                        m_CurrentNode = CConversations::m_aNodes[m_CurrentNode].m_NodeNo;
                        m_LastChange = CTimer::GetTimeInMilliseconds();
                        if (!m_bSuppressSubtitles)
                            CMessages::AddMessage(CConversations::m_aNodes[m_CurrentNode].m_Name,
                                                  TheText.Get(CConversations::m_aNodes[m_CurrentNode].m_Name), 4000, 1,
                                                  true);
                        m_Status = STATUS_PLAYER_SPEAKING;
                    }
                    else if (CConversations::m_aNodes[m_CurrentNode].m_NodeYes >= 0 &&
                             CPad::GetPad(0)->ConversationYesJustDown() == true)
                    {
                        if (!m_bSuppressSubtitles)
                        {
                            CMessages::ClearSmallMessagesOnly();
                            strcpy(gString, CConversations::m_aNodes[m_CurrentNode].m_Name);
                            strcat(gString, "Y");
                            CMessages::AddMessageJumpQ(gString, TheText.Get(gString), 4000, 3, true);
                        }
                        if (CConversations::m_aNodes[m_CurrentNode].m_SpeechY > 0)
                            FindPlayerPed(-1)->Say(CConversations::m_aNodes[m_CurrentNode].m_SpeechY, 0, 1.0f, false,
                                                   false, false);
                        if (CConversations::m_aNodes[m_CurrentNode].m_SpeechY < 0)
                            CConversations::AwkwardSay(-CConversations::m_aNodes[m_CurrentNode].m_SpeechY,
                                                       FindPlayerPed(-1));
                        m_CurrentNode = CConversations::m_aNodes[m_CurrentNode].m_NodeYes;
                        m_LastChange = CTimer::GetTimeInMilliseconds();
                        if (!m_bSuppressSubtitles)
                            CMessages::AddMessage(CConversations::m_aNodes[m_CurrentNode].m_Name,
                                                  TheText.Get(CConversations::m_aNodes[m_CurrentNode].m_Name), 4000, 1,
                                                  true);
                        m_Status = STATUS_PLAYER_SPEAKING;
                    }
                }
                m_LastTimeWeWereCloseEnough = CTimer::GetTimeInMilliseconds();
            }

            if (m_Status == STATUS_PED_SPEAKING && CTimer::GetTimeInMilliseconds() > m_LastChange + 4000)
            {
                m_Status = STATUS_WAITINGFORINPUT;
            }
        }
        else
        {
            m_Status = STATUS_INACTIVE;
        }
    }
    else
    {
        m_Status = STATUS_INACTIVE;
    }
}

void CConversations::AwkwardSay(Int32 WhatToSay, CPed *pSpeakingPed)
{
    AudioEngine.PreloadMissionAudio(0, WhatToSay);

    AudioEngine.AttachMissionAudioToPed(0, pSpeakingPed);

    m_AwkwardSayStatus = AWKWARDSAY_LOADING;
}

bool CConversationForPed::IsPlayerInPositionForConversation(bool bRandomConversation)
{
    float Dist = (FindPlayerCoors(-1) - m_pPed->GetPosition()).Magnitude();

    if (Dist > 4.0f)
        return false;

    float DotPr = DotProduct(FindPlayerPed(-1)->GetMatrix().GetForward(), m_pPed->GetMatrix().GetForward());
    if (DotPr > 0.0f)
        return false;

    if (FindPlayerPed(-1)->GetMoveSpeed().Magnitude2D() > 0.01f)
        return false;

    if (m_pPed->pLastDamageEntity == FindPlayerPed(-1) &&
        CTimer::GetTimeInMilliseconds() < m_pPed->LastDamagedTime + 6000)
        return false;

    if (bRandomConversation == true)
    {
        if (CPedGroups::ms_groups[FindPlayerPed(-1)->GetPlayerData()->m_PlayerGroup]
                .GetGroupMembership()
                ->CountMembersExcludingLeader() > 0)
            return false;
    }

    if (FindPlayerPed(-1)->PedIsReadyForConversation(bRandomConversation) == true)
        return m_pPed->PedIsReadyForConversation(bRandomConversation);

    return false;
}

void CConversations::StartSettingUpConversation(CPed *pPed)
{
    m_pSettingUpConversationPed = pPed;
    REGREF(m_pSettingUpConversationPed, (CEntity **)&m_pSettingUpConversationPed);
    m_SettingUpConversationNumNodes = 0;
    m_bSettingUpConversation = true;
}

void CConversations::DoneSettingUpConversation(bool bSuppressSubtitles)
{
    for (Int32 Node = 0; Node < m_SettingUpConversationNumNodes; Node++)
    {
        m_aTempNodes[Node].m_NodeYes = m_aTempNodes[Node].m_NodeNo = -1;
        for (Int32 LinkNode = 0; LinkNode < m_SettingUpConversationNumNodes; LinkNode++)
        {
            if (!strcmp(m_aTempNodes[Node].m_NameNodeYes, m_aTempNodes[LinkNode].m_Name))
            {
                m_aTempNodes[Node].m_NodeYes = LinkNode;
            }
            if (!strcmp(m_aTempNodes[Node].m_NameNodeNo, m_aTempNodes[LinkNode].m_Name))
            {
                m_aTempNodes[Node].m_NodeNo = LinkNode;
            }
        }
    }

    CConversationForPed *pConv = FindFreeConversationSlot();

    for (Int32 Node = 0; Node < m_SettingUpConversationNumNodes; Node++)
    {
        m_aTempNodes[Node].m_FinalSlot = FindFreeNodeSlot();
    }

    for (Int32 Node = 0; Node < m_SettingUpConversationNumNodes; Node++)
    {
        strcpy(m_aNodes[m_aTempNodes[Node].m_FinalSlot].m_Name, m_aTempNodes[Node].m_Name);
        if (m_aTempNodes[Node].m_NodeYes >= 0)
        {
            m_aNodes[m_aTempNodes[Node].m_FinalSlot].m_NodeYes = m_aTempNodes[m_aTempNodes[Node].m_NodeYes].m_FinalSlot;
        }
        else
        {
            m_aNodes[m_aTempNodes[Node].m_FinalSlot].m_NodeYes = -1;
        }

        if (m_aTempNodes[Node].m_NodeNo >= 0)
        {
            m_aNodes[m_aTempNodes[Node].m_FinalSlot].m_NodeNo = m_aTempNodes[m_aTempNodes[Node].m_NodeNo].m_FinalSlot;
        }
        else
        {
            m_aNodes[m_aTempNodes[Node].m_FinalSlot].m_NodeNo = -1;
        }

        m_aNodes[m_aTempNodes[Node].m_FinalSlot].m_Speech = m_aTempNodes[Node].m_Speech;
        m_aNodes[m_aTempNodes[Node].m_FinalSlot].m_SpeechY = m_aTempNodes[Node].m_SpeechY;
        m_aNodes[m_aTempNodes[Node].m_FinalSlot].m_SpeechN = m_aTempNodes[Node].m_SpeechN;
    }

    pConv->m_FirstNode = pConv->m_CurrentNode = m_aTempNodes[0].m_FinalSlot;
    pConv->m_pPed = m_pSettingUpConversationPed;
    REGREF(pConv->m_pPed, (CEntity **)&pConv->m_pPed);
    pConv->m_LastChange = CTimer::GetTimeInMilliseconds();
    pConv->m_LastTimeWeWereCloseEnough = 0;
    pConv->m_bEnabled = true;
    pConv->m_bSuppressSubtitles = bSuppressSubtitles;
    pConv->m_Status = CConversationForPed::STATUS_INACTIVE;

    m_SettingUpConversationNumNodes = 0;
    m_bSettingUpConversation = false;
}

void CConversations::SetUpConversationNode(char *pName, char *pLinkYes, char *pLinkNo, Int32 Speech, Int32 SpeechY,
                                           Int32 SpeechN)
{
    strncpy(m_aTempNodes[m_SettingUpConversationNumNodes].m_Name, pName, 6);
    MakeUpperCase(m_aTempNodes[m_SettingUpConversationNumNodes].m_Name);
    m_aTempNodes[m_SettingUpConversationNumNodes].m_Speech = Speech;
    m_aTempNodes[m_SettingUpConversationNumNodes].m_SpeechY = SpeechY;
    m_aTempNodes[m_SettingUpConversationNumNodes].m_SpeechN = SpeechN;

    if (pLinkYes)
    {
        strncpy(m_aTempNodes[m_SettingUpConversationNumNodes].m_NameNodeYes, pLinkYes, 6);
    }
    else
    {
        m_aTempNodes[m_SettingUpConversationNumNodes].m_NameNodeYes[0] = '\0';
        // the original upper-cases the empty name and not the one it copied
        MakeUpperCase(m_aTempNodes[m_SettingUpConversationNumNodes].m_NameNodeYes);
    }

    if (pLinkNo)
    {
        strncpy(m_aTempNodes[m_SettingUpConversationNumNodes].m_NameNodeNo, pLinkNo, 6);
        MakeUpperCase(m_aTempNodes[m_SettingUpConversationNumNodes].m_NameNodeNo);
    }
    else
    {
        m_aTempNodes[m_SettingUpConversationNumNodes].m_NameNodeNo[0] = '\0';
    }

    m_SettingUpConversationNumNodes++;
}

bool CConversations::IsConversationAtNode(char *pName, CPed *pPed)
{
    CConversationForPed *pConv = FindConversationForPed(pPed);

    if (pConv->m_CurrentNode < 0 || pConv->m_Status == CConversationForPed::STATUS_PLAYER_SPEAKING)
        return false;

    MakeUpperCase(pName);
    return strcmp(pName, m_aNodes[pConv->m_CurrentNode].m_Name) == 0;
}

void CConversations::RemoveConversationForPed(CPed *pPed)
{
    for (Int32 C = 0; C < 14; C++)
    {
        if (m_aConversations[C].m_pPed == pPed)
        {
            m_aConversations[C].Clear(false);
        }
    }
}

CConversationForPed *CConversations::FindFreeConversationSlot()
{
    for (Int32 C = 0; C < 14; C++)
    {
        if (m_aConversations[C].m_pPed == NULL)
            return &m_aConversations[C];
    }
    return NULL;
}

CConversationForPed *CConversations::FindConversationForPed(CPed *pPed)
{
    for (Int32 C = 0; C < 14; C++)
    {
        if (m_aConversations[C].m_pPed == pPed)
            return &m_aConversations[C];
    }
    return NULL;
}

Int32 CConversations::FindFreeNodeSlot()
{
    for (Int32 C = 0; C < 50; C++)
    {
        if (m_aNodes[C].m_Name[0] == '\0')
        {
            m_aNodes[C].m_Name[0] = 'X';
            m_aNodes[C].m_Name[1] = '\0';
            return C;
        }
    }
    return 0;
}

bool CConversations::IsPlayerInPositionForConversation(CPed *pPed, bool bRandomConversation)
{
    CConversationForPed *pConv = FindConversationForPed(pPed);
    return pConv->IsPlayerInPositionForConversation(bRandomConversation);
}

void CConversations::EnableConversation(CPed *pPed, bool bEnable)
{
    CConversationForPed *pConv = FindConversationForPed(pPed);
    pConv->m_bEnabled = bEnable;
}

Int32 CConversations::GetConversationStatus(CPed *pPed)
{
    CConversationForPed *pConv = FindConversationForPed(pPed);
    return pConv->m_Status;
}

bool CConversations::IsConversationGoingOn()
{
    for (Int32 C = 0; C < 14; C++)
    {
        if (m_aConversations[C].m_Status != CConversationForPed::STATUS_INACTIVE)
            return true;
    }
    return false;
}

void CPedToPlayerConversations::Clear()
{
    if (m_State != P2PSTATE_INACTIVE)
    {
        CAEPedSpeechAudioEntity::ReleasePlayerConversation();
        m_State = P2PSTATE_INACTIVE;
    }
    m_pPed = NULL;
    m_TimeOfLastPlayerConversation = 0;
}

void CPedToPlayerConversations::Update()
{
    CPed *pPlayerPed = FindPlayerPed(-1);
    static CVehicle *pLastVehicle;
    static Int32 RandomPed;

    if (FindPlayerVehicle(-1, false))
    {
        pLastVehicle = FindPlayerVehicle(-1, false);
        REGREF(pLastVehicle, (CEntity **)&pLastVehicle);
    }

    // a random ped opens on a topic (m_Topic: 0 car, 1 clothes, 2 hair, 3 physique, 4 shoes, 5 smell, 6 tattoo,
    // 7 weather, 8 where you're from, 9 gang bang, the order of the CONV_LIKE/CONV_DISL contexts), the player answers
    // yes or no, and the ped has the last word
    switch (m_State)
    {
    case P2PSTATE_INACTIVE:
        if (CTimer::GetTimeInMilliseconds() > m_TimeOfLastPlayerConversation + 30000 && !FindPlayerVehicle(-1, false) &&
            FindPlayerPed(-1)->GetWantedLevel() == 0 && !CConversations::IsConversationGoingOn() &&
            pPlayerPed->PedIsReadyForConversation(true) == true && !CGangWars::bGangWarsActive)
        {
            CPedPool &pool = CPools::GetPedPool();
            for (Int32 Tries = 0; Tries < 8; Tries++)
            {
                RandomPed++;
                if (RandomPed >= pool.GetSize())
                    RandomPed = 0;

                CPed *pPed = pool.GetSlot(RandomPed);
                if (pPed && pPed->GetCharCreatedBy() == RANDOM_CHAR && pPed->PedIsReadyForConversation(true) == true &&
                    !pPed->m_nPedFlags.bHasAScriptBrain && pPed->GetIsOnScreen() == true &&
                    DotProduct(pPed->GetForward(), pPlayerPed->GetPosition() - pPed->GetPosition()) > 0.0f &&
                    DotProduct(pPlayerPed->GetForward(), pPed->GetPosition() - pPlayerPed->GetPosition()) > 0.0f)
                {
                    if ((pPed->GetPosition() - FindPlayerCoors(-1)).Magnitude() < 7.0f)
                    {
                        bool bConversationStarted = false;

                        switch (pPed->GetPedType())
                        {
                        case PEDTYPE_GANG1:
                        case PEDTYPE_GANG3:
                        case PEDTYPE_GANG4:
                        case PEDTYPE_GANG5:
                        case PEDTYPE_GANG6:
                        case PEDTYPE_GANG7:
                        case PEDTYPE_GANG8:
                        case PEDTYPE_GANG9:
                        case PEDTYPE_GANG10:
                            m_Topic = CGeneral::GetRandomNumberInRange(8, 10);
                            break;
                        default:
                            m_Topic = CGeneral::GetRandomNumberInRange(0, 7);
                            break;
                        }

                        if (pPed->m_PedSpeechAudioEntity.WillPedChatAboutTopic(m_Topic))
                        {
                            switch (m_Topic)
                            {
                            case AE_CONV_CAR:
                                if (pLastVehicle &&
                                    (pLastVehicle->GetPosition() - pPed->GetPosition()).Magnitude2D() < 20.0f)
                                {
                                    switch (
                                        ((CVehicleModelInfo *)CModelInfo::GetModelInfo(pLastVehicle->GetModelIndex()))
                                            ->GetVehicleList())
                                    {
                                    case 2:
                                    case 3:
                                    case 9:
                                        if (pLastVehicle->m_nHealth > 800.0f)
                                        {
                                            if (CAEPedSpeechAudioEntity::RequestPlayerConversation(pPed))
                                            {
                                                m_bPositiveOpening = true;
                                                pPed->Say(CONTEXT_GLOBAL_CONV_LIKE_CAR, 0, 1.0f, true, false, false);
                                                bConversationStarted = true;
                                            }
                                        }
                                        break;
                                    case 1:
                                    case 4:
                                    case 5:
                                    case 6:
                                        if (CAEPedSpeechAudioEntity::RequestPlayerConversation(pPed))
                                        {
                                            m_bPositiveOpening = false;
                                            pPed->Say(CONTEXT_GLOBAL_CONV_DISL_CAR, 0, 1.0f, true, false, false);
                                            bConversationStarted = true;
                                        }
                                        break;
                                    }
                                }
                                break;
                            case AE_CONV_CLOTHES:
                            {
                                Int32 RespectForClothes =
                                    CStats::GetStatValue(RESPECT_CLOTHES) + (pPed->RandomSeed & 511) + -256.0f;
                                if (RespectForClothes > 500)
                                {
                                    if (CAEPedSpeechAudioEntity::RequestPlayerConversation(pPed))
                                    {
                                        m_bPositiveOpening = true;
                                        pPed->Say(CONTEXT_GLOBAL_CONV_LIKE_CLOTHES, 0, 1.0f, true, false, false);
                                        bConversationStarted = true;
                                    }
                                }
                                else if (RespectForClothes < 150)
                                {
                                    if (CAEPedSpeechAudioEntity::RequestPlayerConversation(pPed))
                                    {
                                        m_bPositiveOpening = false;
                                        pPed->Say(CONTEXT_GLOBAL_CONV_DISL_CLOTHES, 0, 1.0f, true, false, false);
                                        bConversationStarted = true;
                                    }
                                }
                                break;
                            }
                            case AE_CONV_HAIR:
                            {
                                Int32 RespectForHair =
                                    CStats::GetStatValue(RESPECT_CLOTHES) + (pPed->RandomSeed & 511) + -256.0f;
                                if (FindPlayerPed(-1)->GetPlayerData()->m_pClothes->HasVisibleNewHairCut(0) == true)
                                {
                                    if (RespectForHair > 500)
                                    {
                                        if (CAEPedSpeechAudioEntity::RequestPlayerConversation(pPed))
                                        {
                                            m_bPositiveOpening = true;
                                            pPed->Say(CONTEXT_GLOBAL_CONV_LIKE_HAIR, 0, 1.0f, true, false, false);
                                            bConversationStarted = true;
                                        }
                                    }
                                    else if (RespectForHair < 150 || CStats::GetStatValue(HAIRDRESSING_BUDGET) < 5.0f)
                                    {
                                        if (CAEPedSpeechAudioEntity::RequestPlayerConversation(pPed))
                                        {
                                            m_bPositiveOpening = false;
                                            pPed->Say(CONTEXT_GLOBAL_CONV_DISL_HAIR, 0, 1.0f, true, false, false);
                                            bConversationStarted = true;
                                        }
                                    }
                                }
                                break;
                            }
                            case AE_CONV_PHYS:
                            {
                                Int32 Muscle = CStats::GetStatValue(BODY_MUSCLE) + (UInt8)pPed->RandomSeed + -128.0f;
                                Int32 Weight = CStats::GetStatValue(FAT) + (UInt8)pPed->RandomSeed + -128.0f;
                                if (Muscle > 400 && Weight < 250)
                                {
                                    if (CAEPedSpeechAudioEntity::RequestPlayerConversation(pPed))
                                    {
                                        m_bPositiveOpening = true;
                                        pPed->Say(CONTEXT_GLOBAL_CONV_LIKE_PHYS, 0, 1.0f, true, false, false);
                                        bConversationStarted = true;
                                    }
                                }
                                else if (Weight > 500 && Muscle - Weight < 200)
                                {
                                    if (CAEPedSpeechAudioEntity::RequestPlayerConversation(pPed))
                                    {
                                        m_bPositiveOpening = false;
                                        pPed->Say(CONTEXT_GLOBAL_CONV_DISL_PHYS, 0, 1.0f, true, false, false);
                                        bConversationStarted = true;
                                    }
                                }
                                break;
                            }
                            case AE_CONV_SHOES:
                            {
                                Int32 RespectForShoes =
                                    CStats::GetStatValue(RESPECT_CLOTHES) + (pPed->RandomSeed & 1023) + -512.0f;
                                if (RespectForShoes > 700)
                                {
                                    if (CAEPedSpeechAudioEntity::RequestPlayerConversation(pPed))
                                    {
                                        m_bPositiveOpening = true;
                                        pPed->Say(CONTEXT_GLOBAL_CONV_LIKE_SHOES, 0, 1.0f, true, false, false);
                                        bConversationStarted = true;
                                    }
                                }
                                else if (RespectForShoes < 300)
                                {
                                    if (CAEPedSpeechAudioEntity::RequestPlayerConversation(pPed))
                                    {
                                        m_bPositiveOpening = false;
                                        pPed->Say(CONTEXT_GLOBAL_CONV_DISL_SHOES, 0, 1.0f, true, false, false);
                                        bConversationStarted = true;
                                    }
                                }
                                break;
                            }
                            case AE_CONV_SMELL:
                            {
                                Int32 RespectForSmell =
                                    CStats::GetStatValue(SEX_APPEAL) + (pPed->RandomSeed & 511) + -256.0f;
                                if (RespectForSmell > 700)
                                {
                                    if (CAEPedSpeechAudioEntity::RequestPlayerConversation(pPed))
                                    {
                                        m_bPositiveOpening = true;
                                        pPed->Say(CONTEXT_GLOBAL_CONV_LIKE_SMELL, 0, 1.0f, true, false, false);
                                        bConversationStarted = true;
                                    }
                                }
                                else if (RespectForSmell < 300)
                                {
                                    if (CAEPedSpeechAudioEntity::RequestPlayerConversation(pPed))
                                    {
                                        m_bPositiveOpening = false;
                                        pPed->Say(CONTEXT_GLOBAL_CONV_DISL_SMELL, 0, 1.0f, true, false, false);
                                        bConversationStarted = true;
                                    }
                                }
                                break;
                            }
                            case AE_CONV_TATTOO:
                                if (FindPlayerPed(-1)->GetPlayerData()->m_pClothes->HasVisibleTattoo() == true)
                                {
                                    Int32 RespectForTattoo = CGeneral::GetRandomNumberInRange(0, 1000);
                                    if (RespectForTattoo > 700)
                                    {
                                        if (CAEPedSpeechAudioEntity::RequestPlayerConversation(pPed))
                                        {
                                            m_bPositiveOpening = true;
                                            pPed->Say(CONTEXT_GLOBAL_CONV_LIKE_TATTOO, 0, 1.0f, true, false, false);
                                            bConversationStarted = true;
                                        }
                                    }
                                    else if (RespectForTattoo < 300)
                                    {
                                        if (CAEPedSpeechAudioEntity::RequestPlayerConversation(pPed))
                                        {
                                            m_bPositiveOpening = false;
                                            pPed->Say(CONTEXT_GLOBAL_CONV_DISL_TATTOO, 0, 1.0f, true, false, false);
                                            bConversationStarted = true;
                                        }
                                    }
                                }
                                break;
                            case AE_CONV_WEATHER:
                                if (CWeather::Wind < 0.1f)
                                {
                                    if (CClock::GetGameClockHours() >= 7 && CClock::GetGameClockHours() <= 19)
                                    {
                                        if (CAEPedSpeechAudioEntity::RequestPlayerConversation(pPed))
                                        {
                                            m_bPositiveOpening = true;
                                            pPed->Say(CONTEXT_GLOBAL_CONV_LIKE_WEATHER, 0, 1.0f, true, false, false);
                                            bConversationStarted = true;
                                        }
                                    }
                                }
                                else if (CWeather::Wind > 0.5f)
                                {
                                    if (CAEPedSpeechAudioEntity::RequestPlayerConversation(pPed))
                                    {
                                        m_bPositiveOpening = false;
                                        pPed->Say(CONTEXT_GLOBAL_CONV_DISL_WEATHER, 0, 1.0f, true, false, false);
                                        bConversationStarted = true;
                                    }
                                }
                                break;
                            case AE_CONV_WHERE_YOU_FROM:
                                if (CAEPedSpeechAudioEntity::RequestPlayerConversation(pPed))
                                {
                                    pPed->Say(CONTEXT_GLOBAL_WHERE_YOU_FROM, 0, 1.0f, true, false, false);
                                    m_bPositiveOpening = true;
                                    bConversationStarted = true;
                                }
                                break;
                            case AE_CONV_GANGBANG:
                                if (CAEPedSpeechAudioEntity::RequestPlayerConversation(pPed))
                                {
                                    pPed->Say(CONTEXT_GLOBAL_GANGBANG, 0, 1.0f, true, false, false);
                                    m_bPositiveOpening = true;
                                    bConversationStarted = true;
                                }
                                break;
                            }

                            if (bConversationStarted)
                            {
                                m_State = P2PSTATE_PEDHASOPENED;
                                m_pPed = pPed;
                                REGREF(m_pPed, (CEntity **)&m_pPed);
                                m_StartTime = m_TimeOfLastPlayerConversation = CTimer::GetTimeInMilliseconds();
                                pPed->DisablePedSpeech(false);
                                g_ikChainMan.LookAt("Ped2Pl_Conversation", pPed, pPlayerPed, 100000, BONETAG_HEAD, NULL,
                                                    false, 0.25f, 500, 8, false);
                                g_ikChainMan.LookAt("Ped2Pl_ConversationP", pPlayerPed, pPed, 100000, BONETAG_HEAD,
                                                    NULL, false, 0.25f, 500, 8, false);
                                return;
                            }

                            if ((CGeneral::GetRandomNumber() & 4095) == 3)
                            {
                                pPed->Say(CONTEXT_GLOBAL_EYEING_PLAYER, 0, 1.0f, false, false, false);
                                return;
                            }
                        }
                    }
                }
            }
        }
        break;
    case P2PSTATE_PEDHASOPENED:
        if (m_pPed == NULL)
        {
            m_State = P2PSTATE_INACTIVE;
            CAEPedSpeechAudioEntity::ReleasePlayerConversation();
            if (g_ikChainMan.IsLooking(pPlayerPed))
            {
                g_ikChainMan.AbortLookAt(pPlayerPed, 250);
            }
        }
        else if (CTimer::GetTimeInMilliseconds() > m_StartTime + 4000)
        {
            m_State = P2PSTATE_INACTIVE;
            CAEPedSpeechAudioEntity::ReleasePlayerConversation();
            m_pPed->EnablePedSpeech();
            if (g_ikChainMan.IsLooking(pPlayerPed))
            {
                g_ikChainMan.AbortLookAt(pPlayerPed, 250);
            }
            if (g_ikChainMan.IsLooking(m_pPed))
            {
                g_ikChainMan.AbortLookAt(m_pPed, 250);
                if (m_bPositiveOpening)
                    m_pPed->Say(CONTEXT_GLOBAL_CONV_IGNORED, 0, 1.0f, false, false, false);
            }
        }
        else if (CPad::GetPad(0)->ConversationYesJustDown() == true)
        {
            if (m_bPositiveOpening)
            {
                switch (m_Topic)
                {
                case AE_CONV_CAR:
                    pPlayerPed->Say(CONTEXT_GLOBAL_LIKE_CAR_REPLY, 0, 1.0f, true, false, false);
                    break;
                case AE_CONV_CLOTHES:
                    pPlayerPed->Say(CONTEXT_GLOBAL_LIKE_CLOTHES_REPLY, 0, 1.0f, true, false, false);
                    break;
                case AE_CONV_HAIR:
                    pPlayerPed->Say(CONTEXT_GLOBAL_LIKE_HAIR_REPLY, 0, 1.0f, true, false, false);
                    break;
                case AE_CONV_PHYS:
                    pPlayerPed->Say(CONTEXT_GLOBAL_LIKE_PHYS_REPLY, 0, 1.0f, true, false, false);
                    break;
                case AE_CONV_SHOES:
                    pPlayerPed->Say(CONTEXT_GLOBAL_LIKE_SHOES_REPLY, 0, 1.0f, true, false, false);
                    break;
                case AE_CONV_SMELL:
                    pPlayerPed->Say(CONTEXT_GLOBAL_LIKE_SMELL_REPLY, 0, 1.0f, true, false, false);
                    break;
                case AE_CONV_TATTOO:
                    pPlayerPed->Say(CONTEXT_GLOBAL_LIKE_TATTOO_REPLY, 0, 1.0f, true, false, false);
                    break;
                case AE_CONV_WEATHER:
                    pPlayerPed->Say(CONTEXT_GLOBAL_WEATHER_LIKE_REPLY, 0, 1.0f, true, false, false);
                    break;
                case AE_CONV_WHERE_YOU_FROM:
                    pPlayerPed->Say(CONTEXT_GLOBAL_WHERE_YOU_FROM_POS, 0, 1.0f, true, false, false);
                    if (CGeneral::GetRandomNumberInRange(0, 100) < 75)
                    {
                        CTaskComplexSequence *pSeq = new CTaskComplexSequence();
                        pSeq->AddTask(new CTaskSimpleStandStill(2000, false, false, 8.0f));
                        pSeq->AddTask(new CTaskComplexKillPedOnFoot(pPlayerPed, -1,
                                                                    CTaskComplexKillPedOnFoot::NO_DUCKING, 0, 0,
                                                                    CTaskComplexKillPedOnFoot::COMPETENCE_CRAP));
                        CEventScriptCommand event(CTaskManager::TASK_PRIORITY_PRIMARY, pSeq, false);
                        m_pPed->GetPedIntelligence()->AddEvent(event, false);
                    }
                    EndConversation();
                    return;
                case AE_CONV_GANGBANG:
                    pPlayerPed->Say(CONTEXT_GLOBAL_GANGBANG_YES, 0, 1.0f, true, false, false);
                    if (CGeneral::GetRandomNumberInRange(0, 100) < 75)
                    {
                        CTaskComplexSequence *pSeq = new CTaskComplexSequence();
                        pSeq->AddTask(new CTaskSimpleStandStill(2000, false, false, 8.0f));
                        pSeq->AddTask(new CTaskComplexKillPedOnFoot(pPlayerPed, -1,
                                                                    CTaskComplexKillPedOnFoot::NO_DUCKING, 0, 0,
                                                                    CTaskComplexKillPedOnFoot::COMPETENCE_CRAP));
                        CEventScriptCommand event(CTaskManager::TASK_PRIORITY_PRIMARY, pSeq, false);
                        m_pPed->GetPedIntelligence()->AddEvent(event, false);
                    }
                    EndConversation();
                    return;
                }
            }
            else
            {
                if (CPedType::IsFemaleType(m_pPed->GetPedType()))
                    pPlayerPed->Say(CONTEXT_GLOBAL_LIKE_DISMISS_FEMALE, 0, 1.0f, true, false, false);
                else
                    pPlayerPed->Say(CONTEXT_GLOBAL_LIKE_DISMISS_MALE, 0, 1.0f, true, false, false);
            }
            m_State = P2PSTATE_WAITINGTOFINISH;
            m_StartTime = CTimer::GetTimeInMilliseconds();
        }
        else if (CPad::GetPad(0)->ConversationNoJustDown() == true)
        {
            if (m_bPositiveOpening)
            {
                if (m_Topic == AE_CONV_WHERE_YOU_FROM)
                {
                    pPlayerPed->Say(CONTEXT_GLOBAL_WHERE_YOU_FROM_NEG, 0, 1.0f, true, false, false);
                    EndConversation();
                    return;
                }
                if (m_Topic == AE_CONV_GANGBANG)
                {
                    pPlayerPed->Say(CONTEXT_GLOBAL_GANGBANG_NO, 0, 1.0f, true, false, false);
                    EndConversation();
                    return;
                }
                if (CPedType::IsFemaleType(m_pPed->GetPedType()))
                    pPlayerPed->Say(CONTEXT_GLOBAL_LIKE_DISMISS_FEMALE, 0, 1.0f, true, false, false);
                else
                    pPlayerPed->Say(CONTEXT_GLOBAL_LIKE_DISMISS_MALE, 0, 1.0f, true, false, false);
                m_State = P2PSTATE_WAITINGFORFINALWORD;
                m_StartTime = CTimer::GetTimeInMilliseconds();
                break;
            }
            else
            {
                if (CPedType::IsFemaleType(m_pPed->GetPedType()))
                    pPlayerPed->Say(CONTEXT_GLOBAL_LIKE_NEGATIVE_FEMALE, 0, 1.0f, true, false, false);
                else
                    pPlayerPed->Say(CONTEXT_GLOBAL_LIKE_NEGATIVE_MALE, 0, 1.0f, true, false, false);

                if (m_pPed->GetPedType() != PEDTYPE_GANG2)
                {
                    if (CGeneral::GetRandomNumberInRange(0, 100) < 40)
                    {
                        CTaskComplexSequence *pSeq = new CTaskComplexSequence();
                        pSeq->AddTask(new CTaskSimpleStandStill(2000, false, false, 8.0f));
                        pSeq->AddTask(new CTaskComplexKillPedOnFoot(pPlayerPed, -1,
                                                                    CTaskComplexKillPedOnFoot::NO_DUCKING, 0, 0,
                                                                    CTaskComplexKillPedOnFoot::COMPETENCE_CRAP));
                        CEventScriptCommand event(CTaskManager::TASK_PRIORITY_PRIMARY, pSeq, false);
                        m_pPed->GetPedIntelligence()->AddEvent(event, false);
                    }
                }
                m_State = P2PSTATE_WAITINGTOFINISH;
                m_StartTime = CTimer::GetTimeInMilliseconds();
            }
        }
        break;
    case P2PSTATE_WAITINGFORFINALWORD:
        if (m_pPed == NULL)
        {
            m_State = P2PSTATE_INACTIVE;
            CAEPedSpeechAudioEntity::ReleasePlayerConversation();
            if (g_ikChainMan.IsLooking(pPlayerPed))
            {
                g_ikChainMan.AbortLookAt(pPlayerPed, 250);
            }
        }
        else if (CTimer::GetTimeInMilliseconds() > m_StartTime + 3000)
        {
            if (!m_pPed->GetPedTalking())
            {
                m_pPed->Say(CONTEXT_GLOBAL_LIKE_DISMISS_REPLY, 0, 1.0f, true, false, false);
                m_State = P2PSTATE_WAITINGTOFINISH;
                m_StartTime = CTimer::GetTimeInMilliseconds();
            }
        }
        break;
    case P2PSTATE_WAITINGTOFINISH:
        if (CTimer::GetTimeInMilliseconds() > m_StartTime + 2500 || m_pPed == NULL)
        {
            EndConversation();
        }
        break;
    }
}

void CPedToPlayerConversations::EndConversation()
{
    CPed *pPlayerPed = FindPlayerPed(-1);

    m_State = P2PSTATE_INACTIVE;
    CAEPedSpeechAudioEntity::ReleasePlayerConversation();
    if (m_pPed)
        m_pPed->EnablePedSpeech();

    if (g_ikChainMan.IsLooking(pPlayerPed))
    {
        g_ikChainMan.AbortLookAt(pPlayerPed, 250);
    }

    if (m_pPed && g_ikChainMan.IsLooking(m_pPed))
    {
        g_ikChainMan.AbortLookAt(m_pPed, 250);
    }
}

bool CPed::PedIsInvolvedInConversation()
{
    return this == CPedToPlayerConversations::m_pPed;
}

bool CPed::PedIsReadyForConversation(bool bRandomConversation)
{
    if (m_nPedFlags.bInVehicle || GetPedIntelligence()->GetTaskFighting())
        return false;

    if (bRandomConversation == true && ((CPlayerPed *)FindPlayerPed(-1))->GetWantedLevel())
        return false;

    if (GetMoveState() == PEDMOVE_JOG || GetMoveState() == PEDMOVE_RUN || GetMoveState() == PEDMOVE_SPRINT)
        return false;

    if (GetCharCreatedBy() != MISSION_CHAR)
    {
        if (GetPedIntelligence()->FindTaskByType(CTaskTypes::TASK_COMPLEX_PARTNER_CHAT) ||
            GetPedIntelligence()->GetEventOfType(CEventTypes::EVENT_CHAT_PARTNER))
            return false;
    }

    return true;
}
