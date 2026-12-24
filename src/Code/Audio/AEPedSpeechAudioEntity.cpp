#include <string.h>
#include "AEPedSpeechAudioEntity.h"
#include "AEAudioHardware.h"
#include "AEAudioUtility.h"
#include "AESoundManager.h"
#include "AEVehicleAudioEntity.h"
#include "PC/GameAudioEvents.h"
#include "PC/SoundBankSlots.h"
#include "PC/GenSpeech.h"
#include "PC/EmgSpeech.h"
#include "PC/PlySpeech.h"
#include "PC/GngSpeech.h"
#include "PC/GfdSpeech.h"
#include "PC/Pain.h"
#include "PC/ModelToVoice.h"
#include "PC/GlobalSpeechContexts.h"
#include "PC/SpeechContexts.h"
#include "../Clothes/clothes.h"
#include "../Control/gamelogic.h"
#include "../Control/script.h"
#include "../Core/Camera.h"
#include "../Core/Game.h"
#include "../Core/KeyGen.h"
#include "../Core/Stats.h"
#include "../Core/Timer.h"
#include "../Core/player.h"
#include "../Maths/Maths.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/PedModelInfo.h"
#include "../Peds/Ped.h"
#include "../Peds/PedGroup.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/PlayerPed.h"
#include "../Renderer/HierarchyIds.h"
#include "../Renderer/Streaming.h"
#include "../Renderer/weather.h"
#include "../Task/TaskSecondary.h"

// the squared distance from the camera beyond which peds don't speak (40 units)
// name ours, not the original's (unconfirmed)
#define AE_PED_SPEECH_RANGE_SQR 1600.0f

// ModelToVoice's tables, from the original's data
#include "AEPedSpeechAudioEntityData.inl"

UInt32 gGlobalSpeechContextNextPlayTime[CONTEXT_GLOBAL_END];

Int16 CAEPedSpeechAudioEntity::s_PhraseMemory[150][2];
CAEPedSpeechSlot CAEPedSpeechAudioEntity::s_PedSpeechSlots[6];
Int16 CAEPedSpeechAudioEntity::s_NextSpeechSlot;
CPed *CAEPedSpeechAudioEntity::s_pConversationPed1;
CPed *CAEPedSpeechAudioEntity::s_pConversationPed2;
Int16 CAEPedSpeechAudioEntity::s_pConversationPedSlot1;
Int16 CAEPedSpeechAudioEntity::s_pConversationPedSlot2;
CPed *CAEPedSpeechAudioEntity::s_pPlayerConversationPed;
Bool8 CAEPedSpeechAudioEntity::s_bPedConversationHappening;
Bool8 CAEPedSpeechAudioEntity::s_bPlayerConversationHappening;
Int16 CAEPedSpeechAudioEntity::s_Conversation[4][2];
Int16 CAEPedSpeechAudioEntity::s_ConversationLength;
Bool8 CAEPedSpeechAudioEntity::s_bAllSpeechDisabled;
Bool8 CAEPedSpeechAudioEntity::s_bAPlayerSpeaking;
Bool8 CAEPedSpeechAudioEntity::s_bForceAudible;
UInt32 CAEPedSpeechAudioEntity::s_nCJMoodOverrideTime;
Int16 CAEPedSpeechAudioEntity::s_nCJBasicMood;
Int16 CAEPedSpeechAudioEntity::s_nCJGangBanging;
Int16 CAEPedSpeechAudioEntity::s_nCJFat;
Int16 CAEPedSpeechAudioEntity::s_nCJWellDressed;

Int32 tempTimeOffset;

const char *aAudioPedTypeNames[PED_TYPE_END] = {"PED_TYPE_GEN",  "PED_TYPE_EMG", "PED_TYPE_PLAYER",
                                                "PED_TYPE_GANG", "PED_TYPE_GFD", "PED_TYPE_SPC"};

CAEPedSpeechAudioEntity::CAEPedSpeechAudioEntity()
{
    b_Initialised = false;
    m_PedType = PED_TYPE_GEN;
    m_bPlayingSpeech = false;
    m_bSpeechDisabled = false;
    m_bSpeechDisabledForScriptSpeech = false;
    m_pGameEntity = NULL;

    m_pSound = NULL;
    m_SoundID = -1;
    m_BankID = -1;
    m_PedSpeechSlotID = -1;
    m_fEventVolume = AE_VOLUME_SILENT_DB;
    m_LastUsedGlobalSpeechContext = -1;
}

Int16 CAEPedSpeechAudioEntity::AddSayEvent(tAudioEvent AudioEvent, Int16 GlobalSpeechContext, UInt32 StartTimeDelay,
                                           float Probability, Bool8 OverideSilence, Bool8 bForceAudible,
                                           Bool8 bFrontEnd)
{
#ifdef SAMP_BUILD
    (void)AudioEvent;
    (void)GlobalSpeechContext;
    (void)StartTimeDelay;
    (void)Probability;
    (void)OverideSilence;
    (void)bForceAudible;
    (void)bFrontEnd;
    return -1;
#endif
    Int16 FreeSlot;
    Int16 PedTypeSpecificSpeechContext;
    Int16 SoundVariation;

    StartTimeDelay += tempTimeOffset;

    if (!b_Initialised)
        return -1;

    if (s_bAllSpeechDisabled)
        return -1;

    if (m_bSpeechDisabledForScriptSpeech)
        return -1;

    if (TheCamera.m_WideScreenOn && !IsGlobalContextImportantForWidescreen(GlobalSpeechContext))
        return -1;

    if (CGameLogic::GameState == CGameLogic::GAMESTATE_ARREST)
        return -1;

    if (GlobalSpeechContext == CONTEXT_GLOBAL_CHAT &&
        (CTimer::m_FrameCounter & 63 || s_bPedConversationHappening || s_bPlayerConversationHappening))
        return -1;

    if (GlobalSpeechContext == CONTEXT_GLOBAL_PAIN_CJ_DROWNING && CWeather::UnderWaterness < 0.5f)
        return -1;

    if (!CAEAudioUtility::ResolveProbability(Probability) || AudioEvent != AUDIO_EVENT_SPEECH_PED)
        return -1;

    if (m_bSpeechDisabled && !OverideSilence)
        return -1;

    if (IsGlobalContextPain(GlobalSpeechContext) || IsGlobalContextImportantForInterupting(GlobalSpeechContext))
    {
        if (m_bPlayingSpeech)
        {
            if (IsGlobalContextPain(s_PedSpeechSlots[m_PedSpeechSlotID].GetGlobalSpeechContext())
                    ? s_PedSpeechSlots[m_PedSpeechSlotID].GetGlobalSpeechContext() != CONTEXT_GLOBAL_PAIN_CJ_HIGH_FALL
                    : IsGlobalContextImportantForInterupting(
                          s_PedSpeechSlots[m_PedSpeechSlotID].GetGlobalSpeechContext()))
                return -1;

            StopCurrentSpeech();
        }
    }
    else
    {
        if (m_bPlayingSpeech)
            return -1;
    }

    if (!((CPed *)m_pGameEntity)->IsAlive() && !IsGlobalContextPain(GlobalSpeechContext))
        return -1;

    if (IsGlobalContextImportantForStreaming(GlobalSpeechContext) || bForceAudible || bFrontEnd)
    {
        if (CStreaming::GetNumberModelsRequested() >= 16 && CAEVehicleAudioEntity::s_pPlayerAttachedForRadio)
            return -1;
    }
    else
    {
        if (CStreaming::IsVeryBusy())
            return -1;
    }

    if (m_PedType == PED_TYPE_PLAYER)
    {
        if (s_bAPlayerSpeaking && !m_bPlayingSpeech && m_pGameEntity == FindPlayerPed(0))
            return -1;

        if (m_pGameEntity != FindPlayerPed(0))
            return -1;
    }

    CVector RelativePosition = m_pGameEntity->GetPosition() - TheCamera.GetPosition();
    if (RelativePosition.MagnitudeSqr() > AE_PED_SPEECH_RANGE_SQR)
        return -1;

    if (m_PedType == PED_TYPE_PLAYER)
    {
        if (CTimer::GetTimeInMilliseconds() < GetNextPlayTime(GlobalSpeechContext))
            return -1;

        FreeSlot = 5;  // the player's own slot, after the peds' five
    }
    else
    {
        FreeSlot = CanWePlayGlobalSpeechContext(GlobalSpeechContext);
        if (FreeSlot < 0 || FreeSlot > 4)
            return -1;
    }

    SoundVariation = GetSoundAndBankIDs(GlobalSpeechContext, &PedTypeSpecificSpeechContext);
    if (SoundVariation < 0)
        return -1;

    SetNextPlayTime(GlobalSpeechContext);

    m_fEventVolume = m_pAudioEventVolumes[AudioEvent];
    m_bFrontEnd = bFrontEnd;
    m_bForceAudible = bForceAudible;

    if (((CPed *)m_pGameEntity)->m_pMyVehicle && ((CPed *)m_pGameEntity)->m_nPedFlags.bInVehicle)
    {
        if (((CPed *)m_pGameEntity)->m_pMyVehicle == CAEAudioUtility::FindVehicleOfPlayer())
        {
            if (GlobalSpeechContext != CONTEXT_GLOBAL_STOMACH_RUMBLE)
                m_bFrontEnd = true;
        }
    }

    if (m_PedType == PED_TYPE_PLAYER)
        m_fEventVolume += 3.0f;

    m_PedSpeechSlotID = FreeSlot;
    m_bPlayingSpeech = true;

    if (m_PedType == PED_TYPE_PLAYER)
        s_bAPlayerSpeaking = true;

    m_LastUsedGlobalSpeechContext = GlobalSpeechContext;

    m_fEventVolume += GetSpeechContextVolumeOffset(GlobalSpeechContext);

    LoadAndPlaySpeech(StartTimeDelay);

    return SoundVariation;
}

void CAEPedSpeechAudioEntity::AddScriptSayEvent(tAudioEvent AudioEvent, tAudioEvent ScriptID, Bool8 OverideSilence,
                                                Bool8 bForceAudible, Bool8 bFrontEnd)
{
    Int16 FreeSlot;

    if (AudioEvent == AUDIO_EVENT_SCRIPT_SPEECH_PED && b_Initialised)
    {
        if (s_bAllSpeechDisabled)
            return;

        if (TheCamera.m_WideScreenOn)
            return;

        if (m_bSpeechDisabled && !OverideSilence)
            return;

        if (m_bPlayingSpeech)
            return;

        if (CStreaming::IsVeryBusy())
            return;

        if (m_PedType == PED_TYPE_PLAYER)
        {
            if (s_bAPlayerSpeaking && !m_bPlayingSpeech)
                return;

            FreeSlot = 5;  // the player's own slot, after the peds' five
        }
        else
        {
            FreeSlot = CanWePlayScriptedSpeech();
            if (FreeSlot < 0 || FreeSlot > 4)
                return;
        }

        if (!GetSoundAndBankIDsForScriptedSpeech(ScriptID))
            return;

        m_fEventVolume = m_pAudioEventVolumes[AudioEvent];
        m_bFrontEnd = bFrontEnd;
        m_bForceAudible = bForceAudible;

        if (((CPed *)m_pGameEntity)->m_pMyVehicle && ((CPed *)m_pGameEntity)->m_nPedFlags.bInVehicle)
        {
            if (((CPed *)m_pGameEntity)->m_pMyVehicle == CAEAudioUtility::FindVehicleOfPlayer())
                m_bFrontEnd = true;
        }

        if (m_PedType == PED_TYPE_PLAYER)
            m_fEventVolume += 3.0f;

        m_PedSpeechSlotID = FreeSlot;
        m_bPlayingSpeech = true;

        if (m_PedType == PED_TYPE_PLAYER)
            s_bAPlayerSpeaking = true;

        m_LastUsedGlobalSpeechContext = -1;

        LoadAndPlaySpeech(0);
    }
}

void CAEPedSpeechAudioEntity::UpdateParameters(CAESound *pSound, Int16 PlayTime)
{
    // unused, as in the original
    CVector RelativePositionNoOrientation;
    CMatrix CameraMatrix;

    if (PlayTime == -1)
    {
        m_bPlayingSpeech = false;
        if (m_PedType == PED_TYPE_PLAYER)
            s_bAPlayerSpeaking = false;
        s_PedSpeechSlots[m_PedSpeechSlotID].Initialise();

        m_pSound = NULL;
        m_SoundID = -1;
        m_BankID = -1;

        if (s_bPedConversationHappening)
        {
            if ((&s_pConversationPed1->m_PedSpeechAudioEntity == this &&
                 m_PedSpeechSlotID == s_pConversationPedSlot1) ||
                (&s_pConversationPed2->m_PedSpeechAudioEntity == this && m_PedSpeechSlotID == s_pConversationPedSlot2))
            {
                s_PedSpeechSlots[m_PedSpeechSlotID].SetInUse(SPEECH_SLOT_RESERVED);
            }
        }
        else if (s_bPlayerConversationHappening)
        {
            if (&s_pPlayerConversationPed->m_PedSpeechAudioEntity == this &&
                s_pConversationPedSlot1 == m_PedSpeechSlotID)
            {
                s_PedSpeechSlots[m_PedSpeechSlotID].SetInUse(SPEECH_SLOT_RESERVED);
            }
        }

        m_PedSpeechSlotID = -1;
        m_bForceAudible = false;

        if (((CPed *)m_pGameEntity)->GetPedIntelligence() &&
            ((CPed *)m_pGameEntity)->GetPedIntelligence()->GetTaskSecondaryFacialComplex())
            ((CTaskComplexFacial *)((CPed *)m_pGameEntity)->GetPedIntelligence()->GetTaskSecondaryFacialComplex())
                ->StopAll();
    }
    else
    {
        s_PedSpeechSlots[m_PedSpeechSlotID].SetInUse(SPEECH_SLOT_PLAYING);

        if (((CPed *)m_pGameEntity)->m_nPedFlags.bRemoveHead && ((CPed *)m_pGameEntity)->m_nLimbRemoveIndex == PED_HEAD)
        {
            pSound->StopSound();
        }
        else if (!m_bFrontEnd && m_pGameEntity)
        {
            pSound->SetPosition(m_pGameEntity->GetPosition());
        }
    }
}

void CAEPedSpeechAudioEntity::Service()
{
    Int16 i;
    Bool8 bForceAudible = false;

    for (i = 0; i < 6; i++)
    {
        if (s_PedSpeechSlots[i].GetInUse() == SPEECH_SLOT_LOADING)
        {
            if (AEAudioHardware.IsSoundLoaded(s_PedSpeechSlots[i].GetBankID(), s_PedSpeechSlots[i].GetSoundID(),
                                              i + SND_BANK_SLOT_SPEECH1))
                s_PedSpeechSlots[i].SetInUse(SPEECH_SLOT_WAITING);
        }

        if (s_PedSpeechSlots[i].GetInUse() == SPEECH_SLOT_WAITING)
        {
            if (s_PedSpeechSlots[i].GetStartPlaybackTime() <= CTimer::GetTimeInMilliseconds())
            {
                if (s_PedSpeechSlots[i].GetAudioEntity())
                    s_PedSpeechSlots[i].GetAudioEntity()->PlayLoadedSound();
                else
                    s_PedSpeechSlots[i].SetInUse(SPEECH_SLOT_FREE);
            }
        }

        if (s_PedSpeechSlots[i].GetInUse() == SPEECH_SLOT_PLAYING ||
            s_PedSpeechSlots[i].GetInUse() == SPEECH_SLOT_REQUESTED)
        {
            if (s_PedSpeechSlots[i].GetForceAudible())
                bForceAudible = true;
        }
    }

    s_bForceAudible = bForceAudible ? true : false;
}

void CAEPedSpeechAudioEntity::Reset()
{
    Int16 i;
    for (i = 0; i < CONTEXT_GLOBAL_END; i++)
    {
        gGlobalSpeechContextNextPlayTime[i] =
            CTimer::GetTimeInMilliseconds() + CAEAudioUtility::GetRandomNumberInRange(3000, 7000);
    }

    s_nCJMoodOverrideTime = 0;
}

Bool8 CAEPedSpeechAudioEntity::ReservePedConversationSpeechSlots()
{
    int16 i;
    Int16 FirstFreeSlot = -1, SecondFreeSlot = -1;

    for (i = 0; i < 5; i++)
    {
        if (s_PedSpeechSlots[i].GetInUse() == SPEECH_SLOT_FREE)
        {
            if (FirstFreeSlot == -1)
                FirstFreeSlot = i;
            else
            {
                SecondFreeSlot = i;
                break;
            }
        }
    }

    if (FirstFreeSlot == -1 || SecondFreeSlot == -1)
        return false;

    s_PedSpeechSlots[FirstFreeSlot].SetReservedForPedConversation(true);
    s_PedSpeechSlots[SecondFreeSlot].SetReservedForPedConversation(true);
    s_PedSpeechSlots[FirstFreeSlot].SetInUse(SPEECH_SLOT_RESERVED);
    s_PedSpeechSlots[SecondFreeSlot].SetInUse(SPEECH_SLOT_RESERVED);
    s_pConversationPedSlot1 = FirstFreeSlot;
    s_pConversationPedSlot2 = SecondFreeSlot;
    return true;
}

Bool8 CAEPedSpeechAudioEntity::ReservePlayerConversationSpeechSlot()
{
    int16 i;
    Int16 FreeSlot = -1;

    for (i = 0; i < 5; i++)
    {
        if (s_PedSpeechSlots[i].GetInUse() == SPEECH_SLOT_FREE)
        {
            FreeSlot = i;
            break;
        }
    }

    if (FreeSlot == -1)
        return false;

    s_PedSpeechSlots[FreeSlot].SetReservedForPlayerConversation(true);
    s_PedSpeechSlots[FreeSlot].SetInUse(SPEECH_SLOT_RESERVED);
    s_pConversationPedSlot1 = FreeSlot;
    return true;
}

Bool8 CAEPedSpeechAudioEntity::RequestPlayerConversation(CPed *pPed)
{
    if (s_bAllSpeechDisabled)
        return false;

    if (pPed->m_PedSpeechAudioEntity.IsSpeechDisabledForScriptedSpeech())
        return false;

    if (pPed->m_PedSpeechAudioEntity.IsSpeechDisabled())
        return false;

    if (!FindPlayerPed(-1))
        return false;

    if (FindPlayerPed(-1)->m_PedSpeechAudioEntity.IsSpeechDisabled())
        return false;

    if (FindPlayerPed(-1)->m_PedSpeechAudioEntity.IsSpeechDisabledForScriptedSpeech())
        return false;

    if (s_bPedConversationHappening)
        return false;

    if (s_bPlayerConversationHappening)
        return false;

    if (pPed->GetPedTalking())
        return false;

    if (!ReservePlayerConversationSpeechSlot())
        return false;

    s_bPlayerConversationHappening = true;
    s_pPlayerConversationPed = pPed;
    return true;
}

void CAEPedSpeechAudioEntity::ReleasePlayerConversation()
{
    Int16 i = 0;  // unused, as in the original

    if (!s_bPlayerConversationHappening)
        return;

    if (s_pConversationPedSlot1 < 0)
    {
        s_bPlayerConversationHappening = false;
        return;
    }

    switch (s_PedSpeechSlots[s_pConversationPedSlot1].GetInUse())
    {
    case SPEECH_SLOT_FREE:
    case SPEECH_SLOT_RESERVED:
        s_PedSpeechSlots[s_pConversationPedSlot1].Initialise();
        break;
    }

    s_PedSpeechSlots[s_pConversationPedSlot1].SetReservedForPlayerConversation(false);

    s_bPlayerConversationHappening = false;
    s_pPlayerConversationPed = NULL;
    s_pConversationPedSlot1 = -1;
}

Bool8 CAEPedSpeechAudioEntity::RequestPedConversation(CPed *pPed1, CPed *pPed2)
{
    CVector RelativePosition;

    if (s_bAllSpeechDisabled)
        return false;

    if (pPed1->m_PedSpeechAudioEntity.IsSpeechDisabledForScriptedSpeech())
        return false;

    if (pPed1->m_PedSpeechAudioEntity.IsSpeechDisabled())
        return false;

    if (pPed2->m_PedSpeechAudioEntity.IsSpeechDisabledForScriptedSpeech())
        return false;

    if (pPed2->m_PedSpeechAudioEntity.IsSpeechDisabled())
        return false;

    // The original's shape, its contents undecidable (#891): every ret of the original carries line 890 column 34, a
    // conditional branch inside this block. SimplifyCFG's SimplifyCondBranchToTwoReturns (from SimplifyReturn, in the
    // SimplifyCFG after TailCallElim) makes that ret: once the then-side is empty it is merged into the return block,
    // leaving `br %c, %cleanup, %cleanup`, and the new `ret` takes the branch's location. The then-side must empty only
    // after inlining (dead code through an inline helper; an empty block folds before inlining: 608 bytes), and the
    // return block must be pure by then (RelativePosition's lifetime markers gone). Any such dead computation under
    // any test gives the same code on armv7 and arm64, so what the original tested and computed here is unknown.
    // Column 34 is the test's first `&&`/`||` (a chain's surviving branch keeps its first operator's column).
    if (s_bPedConversationHappening)
    {
        if (s_pConversationPed1 == pPed1 && s_pConversationPed2 == pPed2)
        {
            RelativePosition = pPed1->GetPosition() - pPed2->GetPosition();
            return false;
        }
        return false;
    }

    if (s_bPlayerConversationHappening)
        return false;

    if (pPed1->m_PedSpeechAudioEntity.GetAllocatedVoice() == pPed2->m_PedSpeechAudioEntity.GetAllocatedVoice())
        return false;

    if (!pPed1->CanPedHoldConversation() || !pPed2->CanPedHoldConversation())
        return false;

    if (pPed1->GetPedTalking() || pPed2->GetPedTalking())
        return false;

    if ((pPed1->GetPosition() - TheCamera.GetPosition()).MagnitudeSqr() > AE_PED_SPEECH_RANGE_SQR)
        return false;

    if ((pPed2->GetPosition() - TheCamera.GetPosition()).MagnitudeSqr() > AE_PED_SPEECH_RANGE_SQR)
        return false;

    if (!ReservePedConversationSpeechSlots())
        return false;

    s_bPedConversationHappening = true;
    s_pConversationPed1 = pPed1;
    s_pConversationPed2 = pPed2;
    SetUpConversation();
    return true;
}

void CAEPedSpeechAudioEntity::ReleasePedConversation()
{
    Int16 i = 0;  // unused, as in the original

    if (!s_bPedConversationHappening)
        return;

    if (s_pConversationPedSlot1 < 0 || s_pConversationPedSlot2 < 0)
    {
        s_bPedConversationHappening = false;
        return;
    }

    switch (s_PedSpeechSlots[s_pConversationPedSlot1].GetInUse())
    {
    case SPEECH_SLOT_LOADING:
    case SPEECH_SLOT_WAITING:
    case SPEECH_SLOT_REQUESTED:
    case SPEECH_SLOT_PLAYING:
        s_PedSpeechSlots[s_pConversationPedSlot1].GetAudioEntity()->StopCurrentSpeech();
        break;
    }
    s_PedSpeechSlots[s_pConversationPedSlot1].Initialise();

    switch (s_PedSpeechSlots[s_pConversationPedSlot2].GetInUse())
    {
    case SPEECH_SLOT_LOADING:
    case SPEECH_SLOT_WAITING:
    case SPEECH_SLOT_REQUESTED:
    case SPEECH_SLOT_PLAYING:
        s_PedSpeechSlots[s_pConversationPedSlot2].GetAudioEntity()->StopCurrentSpeech();
        break;
    }
    s_PedSpeechSlots[s_pConversationPedSlot2].Initialise();

    s_bPedConversationHappening = false;
    s_pConversationPed1 = NULL;
    s_pConversationPed2 = NULL;
    s_pConversationPedSlot1 = -1;
    s_pConversationPedSlot2 = -1;
}

void CAEPedSpeechAudioEntity::SetUpConversation()
{
    Int16 i;
    Int16 ConversationType;

    for (i = 0; i < 4; i++)
    {
        s_Conversation[i][0] = 0;
        s_Conversation[i][1] = 0;
    }

    if (CPedType::IsFemaleType(s_pConversationPed2->GetPedType()))
        s_Conversation[0][0] = CONTEXT_GLOBAL_PCONV_GREET_FEM;
    else
        s_Conversation[0][0] = CONTEXT_GLOBAL_PCONV_GREET_MALE;
    if (CPedType::IsFemaleType(s_pConversationPed1->GetPedType()))
        s_Conversation[0][1] = CONTEXT_GLOBAL_PCONV_GREET_FEM;
    else
        s_Conversation[0][1] = CONTEXT_GLOBAL_PCONV_GREET_MALE;

    ConversationType = CAEAudioUtility::GetRandomNumberInRange(1, 10);
    switch (ConversationType)
    {
    case 1:
    case 2:
    case 3:
    case 4:
        s_ConversationLength = 3;

        i = CAEAudioUtility::GetRandomNumberInRange(0, 1);
        if (i != 0)
        {
            s_Conversation[1][0] = CONTEXT_GLOBAL_PCONV_STATE_GOOD;
            s_Conversation[1][1] = CONTEXT_GLOBAL_PCONV_AGREE_GOOD;
        }
        else
        {
            s_Conversation[1][0] = CONTEXT_GLOBAL_PCONV_STATE_BAD;
            s_Conversation[1][1] = CONTEXT_GLOBAL_PCONV_AGREE_BAD;
        }

        s_Conversation[2][0] = CONTEXT_GLOBAL_PCONV_QUESTION;
        i = CAEAudioUtility::GetRandomNumberInRange(0, 2);
        if (i == 0)
            s_Conversation[2][1] = CONTEXT_GLOBAL_PCONV_AGREE_GOOD;
        else if (i == 1)
            s_Conversation[2][1] = CONTEXT_GLOBAL_PCONV_AGREE_BAD;
        else
            s_Conversation[2][1] = CONTEXT_GLOBAL_PCONV_ANS_NO;

        if (CPedType::IsFemaleType(s_pConversationPed2->GetPedType()))
            s_Conversation[3][0] = CONTEXT_GLOBAL_PCONV_PART_FEM;
        else
            s_Conversation[3][0] = CONTEXT_GLOBAL_PCONV_PART_MALE;
        if (CPedType::IsFemaleType(s_pConversationPed1->GetPedType()))
            s_Conversation[3][1] = CONTEXT_GLOBAL_PCONV_PART_FEM;
        else
            s_Conversation[3][1] = CONTEXT_GLOBAL_PCONV_PART_MALE;
        break;
    case 5:
    case 6:
    case 7:
    case 8:
        s_ConversationLength = 2;

        CAEAudioUtility::GetRandomNumberInRange(0, 1);
        s_Conversation[1][0] = CONTEXT_GLOBAL_PCONV_QUESTION;
        i = CAEAudioUtility::GetRandomNumberInRange(0, 2);
        if (i == 0)
            s_Conversation[1][1] = CONTEXT_GLOBAL_PCONV_AGREE_GOOD;
        else if (i == 1)
            s_Conversation[1][1] = CONTEXT_GLOBAL_PCONV_AGREE_BAD;
        else
            s_Conversation[1][1] = CONTEXT_GLOBAL_PCONV_ANS_NO;

        if (CPedType::IsFemaleType(s_pConversationPed2->GetPedType()))
            s_Conversation[2][0] = CONTEXT_GLOBAL_PCONV_PART_FEM;
        else
            s_Conversation[2][0] = CONTEXT_GLOBAL_PCONV_PART_MALE;
        if (CPedType::IsFemaleType(s_pConversationPed1->GetPedType()))
            s_Conversation[2][1] = CONTEXT_GLOBAL_PCONV_PART_FEM;
        else
            s_Conversation[2][1] = CONTEXT_GLOBAL_PCONV_PART_MALE;
        break;
    case 9:
    case 10:
        s_ConversationLength = 1;

        i = CAEAudioUtility::GetRandomNumberInRange(0, 1);
        if (i != 0)
            s_Conversation[1][0] = CONTEXT_GLOBAL_PCONV_STATE_GOOD;
        else
            s_Conversation[1][0] = CONTEXT_GLOBAL_PCONV_STATE_BAD;

        s_Conversation[1][1] = CONTEXT_GLOBAL_PCONV_DISMISS;
        break;
    }
}

Int16 CAEPedSpeechAudioEntity::GetAudioPedType(char *pString)
{
    for (int i = 0; i < PED_TYPE_END; i++)
    {
        if (!strcmp(pString, aAudioPedTypeNames[i]))
            return i;
    }

    return -1;
}

Int16 CAEPedSpeechAudioEntity::GetVoice(char *pString, Int16 AudioPedType)
{
    switch (AudioPedType)
    {
    case PED_TYPE_GEN:
        for (int i = 0; i < VOICE_GEN_END; i++)
        {
            if (!strcmp(pString, gGenSpeechVoiceLookup[i]))
                return i;
        }
        break;
    case PED_TYPE_EMG:
        for (int i = 0; i < VOICE_EMG_END; i++)
        {
            if (!strcmp(pString, gEmgSpeechVoiceLookup[i]))
                return i;
        }
        break;
    case PED_TYPE_PLAYER:
        for (int i = 0; i < VOICE_PLY_END; i++)
        {
            if (!strcmp(pString, gPlySpeechVoiceLookup[i]))
                return i;
        }
        break;
    case PED_TYPE_GANG:
        for (int i = 0; i < VOICE_GNG_END; i++)
        {
            if (!strcmp(pString, gGngSpeechVoiceLookup[i]))
                return i;
        }
        break;
    case PED_TYPE_GIRLFRIEND:
        for (int i = 0; i < VOICE_GFD_END; i++)
        {
            if (!strcmp(pString, gGfdSpeechVoiceLookup[i]))
                return i;
        }
        break;
    }

    return -1;
}

void CAEPedSpeechAudioEntity::DisableAllPedSpeech()
{
    s_bAllSpeechDisabled = true;
}

void CAEPedSpeechAudioEntity::EnableAllPedSpeech()
{
    s_bAllSpeechDisabled = false;
}

Int16 CAEPedSpeechAudioEntity::GetCurrentCJMood()
{
    CPlayerPed *pPlayerPed;
    UInt32 nCurrentTime = CTimer::GetTimeInMilliseconds();
    Bool8 bFat;
    Bool8 bWellDressed;
    Bool8 bGangBanging;
    Int16 nBaseMood;
    Int16 nMood;
    Int16 nNumGangMembers;
    Int16 i;

    pPlayerPed = FindPlayerPed(-1);
    if (!pPlayerPed)
        return MOOD_CR;

    if (CStats::GetStatValue(RESPECT_CLOTHES) >= 650.0f && CStats::GetStatValue(FASHION_BUDGET) >= 10000.0f)
        bWellDressed = true;
    else
        bWellDressed = false;

    nNumGangMembers = CPedGroups::ms_groups[FindPlayerPed(-1)->GetPlayerData()->m_PlayerGroup]
                          .GetGroupMembership()
                          ->CountMembersExcludingLeader();
    if (nNumGangMembers > 1)
    {
        bGangBanging = true;
    }
    else if (nNumGangMembers == 1)
    {
        CPedGroupMembership *pMembership =
            CPedGroups::ms_groups[FindPlayerPed(-1)->GetPlayerData()->m_PlayerGroup].GetGroupMembership();
        bGangBanging = false;
        for (i = 0; i < CPedGroupMembership::MAX_NUM_MEMBERS; i++)
        {
            CPed *pMember = pMembership->GetMember(i);
            if (pMember)
            {
                if (pMember->GetPedType() == PEDTYPE_GANG2)
                    bGangBanging = true;
                // CJ's homies count as gang members too. The voice pairs start on line 1292, column 7, in the
                // original, with m_VoiceID's load at column 39 and the first pair's `&&` at 66: VOICE_GNG_RYDER
                // fits with no spaces around its `==`. Only Ryder first gives the original's code (armv7 and arm64);
                // the other two pairs' order can't be told apart (their compares are on line 0 in both).
                else if ((pMember->m_PedSpeechAudioEntity.m_VoiceID == VOICE_GNG_RYDER &&
                          pMember->m_PedSpeechAudioEntity.m_PedType == PED_TYPE_GANG) ||
                         (pMember->m_PedSpeechAudioEntity.m_VoiceID == VOICE_GNG_SMOKE &&
                          pMember->m_PedSpeechAudioEntity.m_PedType == PED_TYPE_GANG) ||
                         (pMember->m_PedSpeechAudioEntity.m_VoiceID == VOICE_GNG_SWEET &&
                          pMember->m_PedSpeechAudioEntity.m_PedType == PED_TYPE_GANG))
                    bGangBanging = true;
            }
        }
    }
    else
    {
        bGangBanging = false;
    }

    if (IsCJDressedInForGangSpeech())
        bGangBanging = true;

    if (CStats::GetStatValue(FAT) >= 600.0f && CStats::GetStatValue(BODY_MUSCLE) < CStats::GetStatValue(FAT) - 200.0f)
        bFat = true;
    else
        bFat = false;

    if (pPlayerPed->GetWantedLevel() > 3)
    {
        nBaseMood = MOOD_PR;
    }
    else if (pPlayerPed->GetWantedLevel() > 1)
    {
        nBaseMood = MOOD_AR;
    }
    else
    {
        nBaseMood = MOOD_CR;
        if (CTheScripts::LastMissionPassedTime != 0xffffffff)
        {
            if (nCurrentTime >= CTheScripts::LastMissionPassedTime)
            {
                if (nCurrentTime < CTheScripts::LastMissionPassedTime + 180000)
                    nBaseMood = MOOD_WR;
            }
            else
            {
                CTheScripts::LastMissionPassedTime = nCurrentTime;
            }
        }
    }

    if (s_nCJMoodOverrideTime > nCurrentTime)
    {
        if (s_nCJBasicMood != -1)
            nBaseMood = s_nCJBasicMood;
        if (s_nCJGangBanging != -1)
            bGangBanging = s_nCJGangBanging;
        if (s_nCJFat != -1)
            bFat = s_nCJFat;
        if (s_nCJWellDressed != -1)
            bWellDressed = s_nCJWellDressed;
    }

    // CJ's mood picks his voice: MOOD_<A|C|P|W><R|G|F|D>. The first letter is the base mood (wanted level 2-3,
    // calm, wanted level 4 and up, a mission passed in the last three minutes), the second how he looks or who's
    // with him (regular, gang members or gang clothes, fat, well dressed); only a calm CJ can sound fat or dressed up.
    nMood = MOOD_CR;
    switch (nBaseMood)
    {
    case MOOD_CR:
        if (bGangBanging)
            nMood = MOOD_CG;
        else if (bFat)
            nMood = MOOD_CF;
        else if (bWellDressed)
            nMood = MOOD_CD;
        else
            nMood = MOOD_CR;
        break;
    case MOOD_AR:
        if (bGangBanging)
            nMood = MOOD_AG;
        else
            nMood = MOOD_AR;
        break;
    case MOOD_PR:
        if (bGangBanging)
            nMood = MOOD_PG;
        else
            nMood = MOOD_PR;
        break;
    case MOOD_WR:
        if (bGangBanging)
            nMood = MOOD_WG;
        else
            nMood = MOOD_WR;
        break;
    }

    return nMood;
}

void CAEPedSpeechAudioEntity::SetCJMood(Int16 nBasicMood, UInt32 nTimeInMilliseconds, Int16 nGangBanging, Int16 nFat,
                                        Int16 nWellDressed)
{
    s_nCJMoodOverrideTime = CTimer::GetTimeInMilliseconds() + nTimeInMilliseconds;
    switch (nBasicMood)
    {
    case MOOD_AR:
    case MOOD_CR:
    case MOOD_PR:
    case MOOD_WR:
        s_nCJBasicMood = nBasicMood;
        break;
    default:
        s_nCJBasicMood = -1;
        break;
    }
    s_nCJGangBanging = nGangBanging;
    s_nCJFat = nFat;
    s_nCJWellDressed = nWellDressed;
}

void CAEPedSpeechAudioEntity::Initialise(CEntity *pPed)
{
    Int32 iModel;
    Int16 i;

    m_pGameEntity = pPed;
    m_pSound = NULL;
    m_fEventVolume = AE_VOLUME_SILENT_DB;
    m_LastUsedGlobalSpeechContext = -1;

    for (i = 0; i < 19; i++)
        m_NextTimeCanSayPain[i] = 0;

    m_bFemale = false;
    m_bPlayingSpeech = false;
    m_bSpeechDisabled = false;
    m_bSpeechDisabledForScriptSpeech = false;
    m_bFrontEnd = false;
    m_bForceAudible = false;

    iModel = pPed->GetModelIndex();
    if (iModel < 0)
        return;

    if (!GetVoiceAndTypeFromModel(iModel))
        return;

    if (!GetSexFromModel(iModel))
        return;

    b_Initialised = true;
}

void CAEPedSpeechAudioEntity::Terminate()
{
    StopCurrentSpeech();

    m_pGameEntity = NULL;

    b_Initialised = false;
    m_PedType = -1;
    m_VoiceID = -1;

    m_bPlayingSpeech = false;
    m_bSpeechDisabled = false;
    m_bSpeechDisabledForScriptSpeech = false;

    m_pSound = NULL;
    m_SoundID = -1;
    m_BankID = -1;
    m_PedSpeechSlotID = -1;
    m_fEventVolume = AE_VOLUME_SILENT_DB;
}

Bool8 CAEPedSpeechAudioEntity::GetPedTalking()
{
    if (!b_Initialised)
        return false;

    return m_bPlayingSpeech;
}

void CAEPedSpeechAudioEntity::DisablePedSpeech(Int16 Curtail)
{
    if (b_Initialised)
    {
        m_bSpeechDisabled = true;

        if (Curtail)
            StopCurrentSpeech();
    }
}

void CAEPedSpeechAudioEntity::EnablePedSpeech()
{
    if (b_Initialised)
        m_bSpeechDisabled = false;
}

void CAEPedSpeechAudioEntity::DisablePedSpeechForScriptSpeech(Int16 Curtail)
{
    if (b_Initialised)
    {
        m_bSpeechDisabledForScriptSpeech = true;

        if (Curtail)
            StopCurrentSpeech();
    }
}

void CAEPedSpeechAudioEntity::EnablePedSpeechForScriptSpeech()
{
    if (b_Initialised)
        m_bSpeechDisabledForScriptSpeech = false;
}

void CAEPedSpeechAudioEntity::StopCurrentSpeech()
{
    if (!b_Initialised)
        return;

    if (!m_bPlayingSpeech)
        return;

    if (((CPed *)m_pGameEntity)->GetPedIntelligence() &&
        ((CPed *)m_pGameEntity)->GetPedIntelligence()->GetTaskSecondaryFacialComplex())
        ((CTaskComplexFacial *)((CPed *)m_pGameEntity)->GetPedIntelligence()->GetTaskSecondaryFacialComplex())
            ->StopAll();

    if (s_PedSpeechSlots[m_PedSpeechSlotID].GetInUse() == SPEECH_SLOT_PLAYING)
    {
        if (m_pSound)
            m_pSound->StopSoundAndForget();
        m_pSound = NULL;
    }

    if (s_PedSpeechSlots[m_PedSpeechSlotID].GetReservedForPedConversation())
    {
        s_PedSpeechSlots[m_PedSpeechSlotID].Initialise();
        s_PedSpeechSlots[m_PedSpeechSlotID].SetReservedForPedConversation(true);
        s_PedSpeechSlots[m_PedSpeechSlotID].SetInUse(SPEECH_SLOT_RESERVED);
    }
    else if (s_PedSpeechSlots[m_PedSpeechSlotID].GetReservedForPlayerConversation())
    {
        s_PedSpeechSlots[m_PedSpeechSlotID].Initialise();
        s_PedSpeechSlots[m_PedSpeechSlotID].SetReservedForPlayerConversation(true);
        s_PedSpeechSlots[m_PedSpeechSlotID].SetInUse(SPEECH_SLOT_RESERVED);
    }
    else
    {
        s_PedSpeechSlots[m_PedSpeechSlotID].Initialise();
    }

    m_bPlayingSpeech = false;
    if (m_PedType == PED_TYPE_PLAYER)
        s_bAPlayerSpeaking = false;
    m_PedSpeechSlotID = -1;
}

Bool8 CAEPedSpeechAudioEntity::CanPedHoldConversation()
{
    Int16 SampleConversationGlobalContext = CONTEXT_GLOBAL_PCONV_QUESTION;
    return CanPedSayGlobalContext(SampleConversationGlobalContext);
}

Int16 CAEPedSpeechAudioEntity::GetAllocatedVoice()
{
    return m_VoiceID;
}

Bool8 CAEPedSpeechAudioEntity::CanPedSayGlobalContext(Int16 GlobalContext)
{
    if (!b_Initialised)
        return false;

    Int16 BankID;  // unused, as in the original
    Int16 PedTypeSpecificSpeechContext = GetSpecificSpeechContext(GlobalContext, m_PedType);
    if (PedTypeSpecificSpeechContext < 0)
        return false;

    switch (m_PedType)
    {
    case PED_TYPE_GEN:
        if (gGenSpeechLookup[PedTypeSpecificSpeechContext][m_VoiceID][0] == 255)
            return false;
        break;
    case PED_TYPE_EMG:
        if (gEmgSpeechLookup[PedTypeSpecificSpeechContext][m_VoiceID][0] == -1)
            return false;
        break;
    case PED_TYPE_PLAYER:
        if (gPlySpeechLookup[PedTypeSpecificSpeechContext][m_VoiceID][0] == -1)
            return false;
        break;
    case PED_TYPE_GANG:
        if (gGngSpeechLookup[PedTypeSpecificSpeechContext][m_VoiceID][0] == -1)
            return false;
        break;
    default:
        return false;
    }

    return true;
}

Bool8 CAEPedSpeechAudioEntity::WillPedChatAboutTopic(Int16 ConversationTopic)
{
    Int16 SampleGlobalSpeechContext;

    switch (ConversationTopic)
    {
    case AE_CONV_CAR:
        SampleGlobalSpeechContext = CONTEXT_GLOBAL_CONV_DISL_CAR;
        break;
    case AE_CONV_CLOTHES:
        SampleGlobalSpeechContext = CONTEXT_GLOBAL_CONV_DISL_CLOTHES;
        break;
    case AE_CONV_HAIR:
        SampleGlobalSpeechContext = CONTEXT_GLOBAL_CONV_DISL_HAIR;
        break;
    case AE_CONV_PHYS:
        SampleGlobalSpeechContext = CONTEXT_GLOBAL_CONV_DISL_PHYS;
        break;
    case AE_CONV_SHOES:
        SampleGlobalSpeechContext = CONTEXT_GLOBAL_CONV_DISL_SHOES;
        break;
    case AE_CONV_SMELL:
        SampleGlobalSpeechContext = CONTEXT_GLOBAL_CONV_DISL_SMELL;
        break;
    case AE_CONV_TATTOO:
        SampleGlobalSpeechContext = CONTEXT_GLOBAL_CONV_DISL_TATTOO;
        break;
    case AE_CONV_WEATHER:
        SampleGlobalSpeechContext = CONTEXT_GLOBAL_CONV_DISL_WEATHER;
        break;
    case AE_CONV_WHERE_YOU_FROM:
    case AE_CONV_GANGBANG:
        return true;
    default:
        return false;
    }

    return CanPedSayGlobalContext(SampleGlobalSpeechContext);
}

Int16 CAEPedSpeechAudioEntity::GetPedType()
{
    if (!b_Initialised)
        return -1;

    return m_PedType;
}

Bool8 CAEPedSpeechAudioEntity::IsPedFemaleForAudio()
{
    if (!b_Initialised)
        return false;

    return m_bFemale;
}

Bool8 CAEPedSpeechAudioEntity::GetVoiceAndTypeFromModel(Int32 iModel)
{
    CPedModelInfo *pModelInfo = (CPedModelInfo *)CModelInfo::GetModelInfo(iModel);

    m_PedType = pModelInfo->GetAudioPedType();
    if (m_PedType < 0 || m_PedType > PED_TYPE_SPECIAL)
        return false;

    if (m_PedType == PED_TYPE_SPECIAL)
        return GetVoiceAndTypeForSpecialPed(pModelInfo->GetHashKey());

    m_VoiceID = pModelInfo->GetNextVoice();
    if (m_VoiceID < 0)
        return false;

    pModelInfo->IncrementVoice();
    return true;
}

Bool8 CAEPedSpeechAudioEntity::GetVoiceAndTypeForSpecialPed(uint32 HashKey)
{
    Int16 i;

    for (i = 0; i < 45; i++)
    {
        if (CKeyGen::GetUppercaseKey(gSpecialPedVoiceNameLookup[i]) == HashKey)
            break;
    }

    if (i == 45)
        return false;

    Int16 nVoice = gSpecialPedVoiceLookup[i][0];
    Int16 nPedType = gSpecialPedVoiceLookup[i][1];
    Bool8 bFemale = gSpecialPedVoiceLookup[i][2];

    if (nVoice == -1 || nPedType == -1)
        return false;

    m_VoiceID = nVoice;
    m_PedType = nPedType;
    m_bFemale = bFemale;
    return true;
}

Bool8 CAEPedSpeechAudioEntity::GetSexFromModel(Int32 iModel)
{
    CPedModelInfo *pModelInfo = (CPedModelInfo *)CModelInfo::GetModelInfo(iModel);
    Int16 nOrigPedType;  // unused, as in the original

    if (pModelInfo->GetAudioPedType() < 0 || pModelInfo->GetAudioPedType() > PED_TYPE_SPECIAL)
        return false;

    if (pModelInfo->GetAudioPedType() == PED_TYPE_SPECIAL)
        return GetSexForSpecialPed(pModelInfo->GetHashKey());

    else
    {
        switch (pModelInfo->GetDefaultPedType())
        {
        case PEDTYPE_CIVFEMALE:
        case PEDTYPE_PROSTITUTE:
            m_bFemale = true;
            break;
        default:
            m_bFemale = false;
            break;
        }
    }

    return true;
}

Bool8 CAEPedSpeechAudioEntity::GetSexForSpecialPed(uint32 HashKey)
{
    return true;
}

Bool8 CAEPedSpeechAudioEntity::IsCJDressedInForGangSpeech()
{
    CPlayerPed *pPlayerPed = FindPlayerPed(0);
    if (!pPlayerPed)
        return false;

    uint32 nShirtTexture = pPlayerPed->GetPlayerData()->m_pClothes->GetTexture(CLOTHES_TEX_SHIRT);
    uint32 nTrouserTexture = pPlayerPed->GetPlayerData()->m_pClothes->GetTexture(CLOTHES_TEX_TROUSERS);
    uint32 nHatTexture = pPlayerPed->GetPlayerData()->m_pClothes->GetTexture(CLOTHES_TEX_HAT);
    uint32 nGlassesTexture = pPlayerPed->GetPlayerData()->m_pClothes->GetTexture(CLOTHES_TEX_GLASSES);
    int32 city = CGameLogic::FindCityClosestToPoint(pPlayerPed->GetPosition());

    if (city != LEVEL_LOSANGELES)
        return false;

    if (nShirtTexture == CKeyGen::GetUppercaseKey("hoodyagreen"))
        return true;
    if (nShirtTexture == CKeyGen::GetUppercaseKey("shirtbgang"))
        return true;
    if (nTrouserTexture == CKeyGen::GetUppercaseKey("tracktrgang"))
        return true;
    if (nTrouserTexture == CKeyGen::GetUppercaseKey("denimsgang"))
        return true;
    if (nHatTexture == CKeyGen::GetUppercaseKey("bandgang"))
        return true;
    if (nHatTexture == CKeyGen::GetUppercaseKey("hockey"))
        return true;
    if (nHatTexture == CKeyGen::GetUppercaseKey("capgang"))
        return true;
    if (nHatTexture == CKeyGen::GetUppercaseKey("capgangback"))
        return true;
    if (nHatTexture == CKeyGen::GetUppercaseKey("capgangside"))
        return true;
    if (nHatTexture == CKeyGen::GetUppercaseKey("capgangover"))
        return true;
    if (nHatTexture == CKeyGen::GetUppercaseKey("capgangup"))
        return true;
    if (nGlassesTexture == CKeyGen::GetUppercaseKey("bandred3"))
        return true;
    if (nGlassesTexture == CKeyGen::GetUppercaseKey("bandblue3"))
        return true;
    if (nGlassesTexture == CKeyGen::GetUppercaseKey("bandgang3"))
        return true;
    if (nGlassesTexture == CKeyGen::GetUppercaseKey("bandblack3"))
        return true;

    return false;
}

Int16 CAEPedSpeechAudioEntity::GetSoundAndBankIDs(Int16 GlobalSpeechContext, Int16 *pSpecificSpeechContext)
{
    Int16 FirstID, LastID;
    Int16 RepeatedPhrase;
    Int16 Try;
    Int16 PedTypeSpecificSpeechContext;
    Int16 PainVoice;
    Int16 BankID;  // unused, as in the original
    Int16 MoodToUse, VoiceToUse;

    if (GlobalSpeechContext < 0 || GlobalSpeechContext >= CONTEXT_GLOBAL_END)
        return -1;

    PedTypeSpecificSpeechContext = GetSpecificSpeechContext(GlobalSpeechContext, m_PedType);
    if (PedTypeSpecificSpeechContext < 0)
        return -1;

    *pSpecificSpeechContext = PedTypeSpecificSpeechContext;

    if (IsGlobalContextPain(GlobalSpeechContext))
    {
        if (m_PedType == PED_TYPE_PLAYER)
            PainVoice = VOICE_PAIN_CARL;
        else
            PainVoice = !m_bFemale ? VOICE_PAIN_MALE : VOICE_PAIN_FEMALE;

        m_BankID = gPainVoiceToBankLookup[PainVoice];
        FirstID = gPainLookup[PedTypeSpecificSpeechContext][PainVoice][0];
        LastID = gPainLookup[PedTypeSpecificSpeechContext][PainVoice][1];
        if (FirstID == -1)
            return -1;
    }
    else
    {
        switch (m_PedType)
        {
        // original bug: each test lets the END context through, one past its speech table
        case PED_TYPE_GEN:
            if (PedTypeSpecificSpeechContext > CONTEXT_GEN_END)
                return -1;
            m_BankID = gGenSpeechVoiceToBankLookup[m_VoiceID];
            FirstID = gGenSpeechLookup[PedTypeSpecificSpeechContext][m_VoiceID][0];
            LastID = gGenSpeechLookup[PedTypeSpecificSpeechContext][m_VoiceID][1];
            if (FirstID == 255)
                return -1;
            break;
        case PED_TYPE_EMG:
            if (PedTypeSpecificSpeechContext > CONTEXT_EMG_END)
                return -1;
            m_BankID = gEmgSpeechVoiceToBankLookup[m_VoiceID];
            FirstID = gEmgSpeechLookup[PedTypeSpecificSpeechContext][m_VoiceID][0];
            LastID = gEmgSpeechLookup[PedTypeSpecificSpeechContext][m_VoiceID][1];
            if (FirstID == -1)
                return -1;
            break;
        case PED_TYPE_PLAYER:
            if (PedTypeSpecificSpeechContext > CONTEXT_PLY_END)
                return -1;
            MoodToUse = GetCurrentCJMood();
            while (true)
            {
                VoiceToUse = GetVoiceForMood(MoodToUse);
                if (MoodToUse == MOOD_CR || gPlySpeechLookup[PedTypeSpecificSpeechContext][VoiceToUse][0] != -1)
                    break;
                MoodToUse = GetNextMoodToUse(MoodToUse);
            }
            m_BankID = gPlySpeechVoiceToBankLookup[VoiceToUse];
            FirstID = gPlySpeechLookup[PedTypeSpecificSpeechContext][VoiceToUse][0];
            LastID = gPlySpeechLookup[PedTypeSpecificSpeechContext][VoiceToUse][1];
            if (FirstID == -1)
                return -1;
            break;
        case PED_TYPE_GANG:
            if (PedTypeSpecificSpeechContext > CONTEXT_GNG_END)
                return -1;
            m_BankID = gGngSpeechVoiceToBankLookup[m_VoiceID];
            FirstID = gGngSpeechLookup[PedTypeSpecificSpeechContext][m_VoiceID][0];
            LastID = gGngSpeechLookup[PedTypeSpecificSpeechContext][m_VoiceID][1];
            if (FirstID == -1)
                return -1;
            break;
        case PED_TYPE_GIRLFRIEND:
            if (PedTypeSpecificSpeechContext > CONTEXT_GFD_END)
                return -1;
            m_BankID = gGfdSpeechVoiceToBankLookup[m_VoiceID];
            FirstID = gGfdSpeechLookup[PedTypeSpecificSpeechContext][m_VoiceID][0];
            LastID = gGfdSpeechLookup[PedTypeSpecificSpeechContext][m_VoiceID][1];
            if (FirstID == -1)
                return -1;
            break;
        default:
            return -1;
        }
    }

    Int16 RandomSoundID[20][2];
    Int16 nFirstTry = CAEAudioUtility::GetRandomNumberInRange(0, LastID - FirstID);
    Int16 nMaxTries = MIN(LastID + 1 - FirstID, 20);
    Int16 nOldestPhraseAge;
    Int16 nOldestPhrase;

    // Try up to 20 variations, from a random one on, and take the first that isn't among the last 150 phrases said
    // (s_PhraseMemory, newest first); if every one tried is, take the one said longest ago.
    RepeatedPhrase = 0;
    Try = 0;
    while (Try < nMaxTries && RepeatedPhrase != 150)
    {
        m_SoundID = FirstID + (Try + nFirstTry) % (LastID + 1 - FirstID);
        RandomSoundID[Try][0] = m_SoundID;
        for (RepeatedPhrase = 0; RepeatedPhrase < 150; RepeatedPhrase++)
        {
            if (s_PhraseMemory[RepeatedPhrase][0] == m_SoundID && m_BankID == s_PhraseMemory[RepeatedPhrase][1])

            {
                RandomSoundID[Try][1] = RepeatedPhrase;
                break;
            }
        }
        Try++;
    }

    if (Try == nMaxTries && RepeatedPhrase != 150)
    {
        nOldestPhrase = RandomSoundID[0][0];
        nOldestPhraseAge = 0;
        for (Int16 i = 0; i < nMaxTries; i++)
        {
            if (RandomSoundID[i][1] > nOldestPhraseAge)
            {
                nOldestPhrase = RandomSoundID[i][0];
                nOldestPhraseAge = RandomSoundID[i][1];
            }
        }
        m_SoundID = nOldestPhrase;
    }

    for (Int16 i = 149; i > 0; i--)
    {
        s_PhraseMemory[i][0] = s_PhraseMemory[i - 1][0];
        s_PhraseMemory[i][1] = s_PhraseMemory[i - 1][1];
    }

    s_PhraseMemory[0][0] = m_SoundID;
    s_PhraseMemory[0][1] = m_BankID;

    return m_SoundID - FirstID;
}

Bool8 CAEPedSpeechAudioEntity::GetSoundAndBankIDsForScriptedSpeech(tAudioEvent ScriptID)
{
    int BankID;
    int SoundID;

    m_BankID = -1;
    m_SoundID = -1;
    BankID = -1;
    SoundID = -1;

    CAEAudioUtility::GetBankAndSoundFromScriptSlotAudioEvent(&ScriptID, &BankID, &SoundID, -1);

    if (BankID < 0 || SoundID < 0)
        return false;

    m_BankID = BankID;
    m_SoundID = SoundID;
    return true;
}

Int16 CAEPedSpeechAudioEntity::GetSpecificSpeechContext(Int16 GlobalSpeechContext, Int16 m_PedType)
{
    Int16 i;

    if (GlobalSpeechContext < 0 || GlobalSpeechContext >= CONTEXT_GLOBAL_END)
        return -1;

    if (m_PedType < 0 || m_PedType > PED_TYPE_SPECIAL)
        return -1;

    i = 0;
    while (gSpeechContextLookup[i][0] != -1)
    {
        if (gSpeechContextLookup[i][0] == GlobalSpeechContext)
            break;
        i++;
    }

    if (gSpeechContextLookup[i][0] == -1)
        return -1;

    return gSpeechContextLookup[i][m_PedType + 1];
}

Bool8 CAEPedSpeechAudioEntity::IsGlobalContextPain(Int16 GlobalSpeechContext)
{
    if (GlobalSpeechContext >= CONTEXT_GLOBAL_PAIN_COUGH && GlobalSpeechContext <= CONTEXT_GLOBAL_PAIN_CJ_HIGH_FALL)
        return true;

    return false;
}

Bool8 CAEPedSpeechAudioEntity::IsGlobalContextImportantForStreaming(Int16 GlobalContext)
{
    if (m_PedType == PED_TYPE_PLAYER || m_PedType == PED_TYPE_GIRLFRIEND)
        return true;

    switch (GlobalContext)
    {
    case CONTEXT_GLOBAL_ARREST:
    case CONTEXT_GLOBAL_ARRESTED:
    case CONTEXT_GLOBAL_CONV_DISL_CAR:
    case CONTEXT_GLOBAL_CONV_DISL_CLOTHES:
    case CONTEXT_GLOBAL_CONV_DISL_HAIR:
    case CONTEXT_GLOBAL_CONV_DISL_PHYS:
    case CONTEXT_GLOBAL_CONV_DISL_SHOES:
    case CONTEXT_GLOBAL_CONV_DISL_SMELL:
    case CONTEXT_GLOBAL_CONV_DISL_TATTOO:
    case CONTEXT_GLOBAL_CONV_DISL_WEATHER:
    case CONTEXT_GLOBAL_CONV_IGNORED:
    case CONTEXT_GLOBAL_CONV_LIKE_CAR:
    case CONTEXT_GLOBAL_CONV_LIKE_CLOTHES:
    case CONTEXT_GLOBAL_CONV_LIKE_HAIR:
    case CONTEXT_GLOBAL_CONV_LIKE_PHYS:
    case CONTEXT_GLOBAL_CONV_LIKE_SHOES:
    case CONTEXT_GLOBAL_CONV_LIKE_SMELL:
    case CONTEXT_GLOBAL_CONV_LIKE_TATTOO:
    case CONTEXT_GLOBAL_CONV_LIKE_WEATHER:
    case CONTEXT_GLOBAL_JOIN_GANG_NO:
    case CONTEXT_GLOBAL_JOIN_GANG_YES:
    case CONTEXT_GLOBAL_JOIN_ME_ASK:
    case CONTEXT_GLOBAL_PCONV_AGREE_BAD:
    case CONTEXT_GLOBAL_PCONV_AGREE_GOOD:
    case CONTEXT_GLOBAL_PCONV_ANS_NO:
    case CONTEXT_GLOBAL_PCONV_DISMISS:
    case CONTEXT_GLOBAL_PCONV_GREET_FEM:
    case CONTEXT_GLOBAL_PCONV_GREET_MALE:
    case CONTEXT_GLOBAL_PCONV_PART_FEM:
    case CONTEXT_GLOBAL_PCONV_PART_MALE:
    case CONTEXT_GLOBAL_PCONV_QUESTION:
    case CONTEXT_GLOBAL_PCONV_STATE_BAD:
    case CONTEXT_GLOBAL_PCONV_STATE_GOOD:
        return true;
    default:
        return false;
    }
}

Bool8 CAEPedSpeechAudioEntity::IsGlobalContextImportantForInterupting(Int16 GlobalContext)
{
    switch (GlobalContext)
    {
    case CONTEXT_GLOBAL_JOIN_GANG_NO:
    case CONTEXT_GLOBAL_JOIN_GANG_YES:
    case CONTEXT_GLOBAL_JOIN_ME_ASK:
    case CONTEXT_GLOBAL_ARREST:
    case CONTEXT_GLOBAL_ARRESTED:
        return true;
    default:
        return false;
    }
}

Bool8 CAEPedSpeechAudioEntity::IsGlobalContextImportantForWidescreen(Int16 GlobalContext)
{
    if (m_PedType == PED_TYPE_PLAYER || m_PedType == PED_TYPE_GIRLFRIEND)
        return true;

    switch (GlobalContext)
    {
    case CONTEXT_GLOBAL_ARREST:
    case CONTEXT_GLOBAL_ARRESTED:
    case CONTEXT_GLOBAL_HAVING_SEX:
        return true;
    default:
        return false;
    }
}

Bool8 CAEPedSpeechAudioEntity::IsGlobalContextUberImportant(Int16 GlobalContext)
{
    return false;
}

Int16 CAEPedSpeechAudioEntity::GetNextMoodToUse(Int16 LastMood)
{
    switch (LastMood)
    {
    case MOOD_AG:
        return MOOD_AR;
    case MOOD_AR:
        return MOOD_CR;
    case MOOD_CD:
        return MOOD_CR;
    case MOOD_CF:
        return MOOD_CR;
    case MOOD_CG:
        return MOOD_CR;
    case MOOD_CR:
        return MOOD_CR;
    case MOOD_PG:
        return MOOD_AG;
    case MOOD_PR:
        return MOOD_AR;
    case MOOD_WG:
        return MOOD_CG;
    case MOOD_WR:
        return MOOD_CR;
    }

    return MOOD_CR;
}

Int16 CAEPedSpeechAudioEntity::GetVoiceForMood(Int16 Mood)
{
    Int16 nOffset = CAEAudioUtility::GetRandomNumberInRange(0, 1);

    switch (Mood)
    {
    case MOOD_AG:
        return nOffset;
    case MOOD_AR:
        return nOffset + VOICE_PLY_AR;
    case MOOD_CD:
        return nOffset + VOICE_PLY_CD;
    case MOOD_CF:
        return nOffset + VOICE_PLY_CF;
    case MOOD_CG:
        return nOffset + VOICE_PLY_CG;
    case MOOD_CR:
        return nOffset + VOICE_PLY_CR;
    case MOOD_PG:
        return nOffset + VOICE_PLY_PG;
    case MOOD_PR:
        return nOffset + VOICE_PLY_PR;
    case MOOD_WG:
        return nOffset + VOICE_PLY_WG;
    case MOOD_WR:
        return nOffset + VOICE_PLY_WR;
    default:
        return nOffset + VOICE_PLY_CR;
    }
}

Int16 CAEPedSpeechAudioEntity::GetRepeatTime(Int16 GlobalSpeechContext)
{
    Int16 i;

    if (GlobalSpeechContext < 0 || GlobalSpeechContext >= CONTEXT_GLOBAL_END)
        return 0;

    i = 0;
    while (gSpeechContextLookup[i][0] != -1)
    {
        if (gSpeechContextLookup[i][0] == GlobalSpeechContext)
            break;
        i++;
    }

    if (gSpeechContextLookup[i][0] == -1)
        return 0;

    return gSpeechContextLookup[i][6];
}

void CAEPedSpeechAudioEntity::LoadAndPlaySpeech(UInt32 StartTimeDelay)
{
    if (s_PedSpeechSlots[m_PedSpeechSlotID].GetInUse() == SPEECH_SLOT_FREE ||
        s_PedSpeechSlots[m_PedSpeechSlotID].GetInUse() == SPEECH_SLOT_RESERVED)
    {
        AEAudioHardware.LoadSound(m_BankID, m_SoundID, m_PedSpeechSlotID + SND_BANK_SLOT_SPEECH1);
        s_PedSpeechSlots[m_PedSpeechSlotID].SetInUse(SPEECH_SLOT_LOADING);
        s_PedSpeechSlots[m_PedSpeechSlotID].SetBankID(m_BankID);
        s_PedSpeechSlots[m_PedSpeechSlotID].SetSoundID(m_SoundID);
        s_PedSpeechSlots[m_PedSpeechSlotID].SetAudioEntity(this);
        s_PedSpeechSlots[m_PedSpeechSlotID].SetStartPlaybackTime(CTimer::GetTimeInMilliseconds() + StartTimeDelay);
        s_PedSpeechSlots[m_PedSpeechSlotID].SetPedType(m_PedType);
        s_PedSpeechSlots[m_PedSpeechSlotID].SetGlobalSpeechContext(m_LastUsedGlobalSpeechContext);
        s_PedSpeechSlots[m_PedSpeechSlotID].SetForceAudible(m_bForceAudible);
    }
}

void CAEPedSpeechAudioEntity::PlayLoadedSound()
{
    CVector vFront(0.0f, 1.0f, 0.0f);
    CVector Position;
    CAESound newSound;

    if (!m_pGameEntity)
        return;

    Position = m_pGameEntity->GetPosition();

    if (m_bFrontEnd)
    {
        newSound.Initialise(m_PedSpeechSlotID + SND_BANK_SLOT_SPEECH1, m_SoundID, this, vFront, 3.0f, 1.0f, 1.0f, 1.0f,
                            0, 0, 0.0f, 0);
        newSound.SetEnvironment(SOUND_FRONT_END | SOUND_UNCANCELLABLE | SOUND_REQUEST_UPDATES | SOUND_UNDUCKABLE |
                                SOUND_UNCOMPRESSABLE);
    }
    else
    {
        newSound.Initialise(m_PedSpeechSlotID + SND_BANK_SLOT_SPEECH1, m_SoundID, this, Position, m_fEventVolume, 1.0f,
                            1.0f, 1.0f, 0, 0, 0.0f, 0);
        newSound.SetEnvironment(SOUND_UNCANCELLABLE | SOUND_REQUEST_UPDATES);
        if (CAEVehicleAudioEntity::s_pPlayerAttachedForRadio)
            newSound.SetRollOffFactor(3.0f);
        else
            newSound.SetRollOffFactor(2.0f);
    }

    if (m_bForceAudible)
        newSound.SetEmittedVolume(3.0f);

    m_pSound = AESoundManager.RequestNewSound(&newSound);

    if (m_pSound)
    {
        s_PedSpeechSlots[m_PedSpeechSlotID].SetSound(m_pSound);
        s_PedSpeechSlots[m_PedSpeechSlotID].SetInUse(SPEECH_SLOT_PLAYING);

        if (m_LastUsedGlobalSpeechContext != CONTEXT_GLOBAL_STOMACH_RUMBLE &&
            m_LastUsedGlobalSpeechContext != CONTEXT_GLOBAL_BREATHING)
            ((CTaskComplexFacial *)((CPed *)m_pGameEntity)->GetPedIntelligence()->GetTaskSecondaryFacialComplex())
                ->SetRequest(CTaskSimpleFacial::FACIAL_TALKING, 2800, -1, 0);
    }
    else
    {
        s_PedSpeechSlots[m_PedSpeechSlotID].Initialise();
        m_bPlayingSpeech = false;
        if (m_PedType == PED_TYPE_PLAYER)
            s_bAPlayerSpeaking = false;
        m_PedSpeechSlotID = -1;
    }
}

Int16 CAEPedSpeechAudioEntity::CanWePlayGlobalSpeechContext(Int16 GlobalSpeechContext)
{
    Int16 FreeSlot = -1;
    Int16 i;

    if (s_bPedConversationHappening && !IsGlobalContextImportantForInterupting(GlobalSpeechContext) &&
        !IsGlobalContextPain(GlobalSpeechContext))
    {
        if (&s_pConversationPed1->m_PedSpeechAudioEntity == this)
            FreeSlot = s_pConversationPedSlot1;
        else if (&s_pConversationPed2->m_PedSpeechAudioEntity == this)
            FreeSlot = s_pConversationPedSlot2;

        if (FreeSlot != -1)
        {
            if (s_PedSpeechSlots[FreeSlot].GetInUse() == SPEECH_SLOT_RESERVED)
                return FreeSlot;
            return -1;
        }
    }

    if (s_bPlayerConversationHappening && !IsGlobalContextImportantForInterupting(GlobalSpeechContext) &&
        !IsGlobalContextPain(GlobalSpeechContext))
    {
        if (&s_pPlayerConversationPed->m_PedSpeechAudioEntity == this)
            FreeSlot = s_pConversationPedSlot1;

        if (FreeSlot != -1)
        {
            if (s_PedSpeechSlots[FreeSlot].GetInUse() == SPEECH_SLOT_RESERVED)
                return FreeSlot;
            return -1;
        }
    }

    for (i = 0; i < 5; i++)
    {
        FreeSlot = (s_NextSpeechSlot + i) % 5;
        if (s_PedSpeechSlots[FreeSlot].GetInUse() == SPEECH_SLOT_FREE)
            break;
    }

    if (i == 5)
        return -1;

    s_NextSpeechSlot = (FreeSlot + 1) % 5;

    if (CTimer::GetTimeInMilliseconds() < GetNextPlayTime(GlobalSpeechContext))
        return -1;

    return FreeSlot;
}

Int16 CAEPedSpeechAudioEntity::CanWePlayScriptedSpeech()
{
    Int16 FreeSlot;
    Int16 i;

    for (i = 0; i < 5; i++)
    {
        FreeSlot = (s_NextSpeechSlot + i) % 5;
        if (s_PedSpeechSlots[FreeSlot].GetInUse() == SPEECH_SLOT_FREE)
            break;
    }

    if (i == 5)
        return -1;

    s_NextSpeechSlot = (FreeSlot + 1) % 5;

    return FreeSlot;
}

Int16 CAEPedSpeechAudioEntity::GetNumSlotsPlayingContext(Int16 GlobalSpeechContext)
{
    Int16 i;
    Int16 count = 0;

    for (i = 0; i < 5; i++)
    {
        if (s_PedSpeechSlots[i].GetInUse())
        {
            if (s_PedSpeechSlots[i].GetGlobalSpeechContext() == GlobalSpeechContext)
                count++;
        }
    }

    return count;
}

UInt32 CAEPedSpeechAudioEntity::GetNextPlayTime(Int16 GlobalSpeechContext)
{
    Int16 PainContext;

    if (GlobalSpeechContext < 0 || GlobalSpeechContext >= CONTEXT_GLOBAL_END)
        return 0;

    if (IsGlobalContextPain(GlobalSpeechContext))
    {
        PainContext = GlobalSpeechContext - CONTEXT_GLOBAL_PAIN_COUGH;
        return m_NextTimeCanSayPain[PainContext];
    }

    return gGlobalSpeechContextNextPlayTime[GlobalSpeechContext];
}

void CAEPedSpeechAudioEntity::SetNextPlayTime(Int16 GlobalSpeechContext)
{
    Int16 i;
    Int16 TimeGap;
    Int16 PainContext;

    if (GlobalSpeechContext < 0 || GlobalSpeechContext >= CONTEXT_GLOBAL_END)
        return;

    i = 0;
    while (gSpeechContextLookup[i][0] != -1)
    {
        if (gSpeechContextLookup[i][0] == GlobalSpeechContext)
            break;
        i++;
    }

    if (gSpeechContextLookup[i][0] == -1)
        return;

    TimeGap = gSpeechContextLookup[i][6] + CAEAudioUtility::GetRandomNumberInRange(1, 1000);

    if (IsGlobalContextPain(GlobalSpeechContext))
    {
        PainContext = GlobalSpeechContext - CONTEXT_GLOBAL_PAIN_COUGH;
        m_NextTimeCanSayPain[PainContext] = CTimer::GetTimeInMilliseconds() + TimeGap;
    }
    else
    {
        gGlobalSpeechContextNextPlayTime[GlobalSpeechContext] = CTimer::GetTimeInMilliseconds() + TimeGap;
    }
}

float CAEPedSpeechAudioEntity::GetSpeechContextVolumeOffset(Int16 GlobalSpeechContext)
{
    float fRatio;

    switch (GlobalSpeechContext)
    {
    case CONTEXT_GLOBAL_STOMACH_RUMBLE:
        return -6.0f;
    case CONTEXT_GLOBAL_BREATHING:
        return -12.0f;
    // CJ's strain is louder the fatter he is than muscular
    case CONTEXT_GLOBAL_PAIN_CJ_STRAIN:
        fRatio = MAX(-1.0f, MIN(1.0f, (CStats::GetStatValue(FAT) - CStats::GetStatValue(BODY_MUSCLE)) / 1000.0f));
        return -18.0f + 18.0f * (float)(fRatio * 0.5 + 0.5);
    case CONTEXT_GLOBAL_PAIN_CJ_STRAIN_EXHALE:
        fRatio = MAX(-1.0f, MIN(1.0f, (CStats::GetStatValue(FAT) - CStats::GetStatValue(BODY_MUSCLE)) / 1000.0f));
        return -21.0f + 21.0f * (float)(fRatio * 0.5 + 0.5);
    case CONTEXT_GLOBAL_PAIN_CJ_DROWNING:
        return 3.0f;
    default:
        return 0.0f;
    }
}

CAEPedlessSpeechAudioEntity::CAEPedlessSpeechAudioEntity()
{
}

Int16 CAEPedlessSpeechAudioEntity::AddSayEvent(tAudioEvent AudioEvent, Int16 GlobalSpeechContext,
                                               CEntity *pEntityAttachedTo, UInt32 StartTimeDelay, float Probability,
                                               Bool8 OverideSilence, Bool8 bForceAudible, Bool8 bFrontEnd)
{
    Int16 FreeSlot;
    Int16 PedTypeSpecificSpeechContext;
    Int16 SoundVariation;

    // `|`, not `||`: both tests are in the entry block, so the -1 for their early returns is set once before them
    // (arm64's `mov w24, #0xffff` ahead of the first `cbz`, and its two tests branch straight to the return); with
    // `||` the second test gets its own block and its own copy of the -1. The original's spelling is unconfirmed
    // (its line table puts both tests at the `if`'s column).
    if (!pEntityAttachedTo | !b_Initialised)
        return -1;

    if (s_bAllSpeechDisabled)
        return -1;

    if (m_bSpeechDisabledForScriptSpeech)
        return -1;

    if (TheCamera.m_WideScreenOn && !IsGlobalContextImportantForWidescreen(GlobalSpeechContext))
        return -1;

    if (CGameLogic::GameState == CGameLogic::GAMESTATE_ARREST)
        return -1;

    if (!CAEAudioUtility::ResolveProbability(Probability) || AudioEvent != AUDIO_EVENT_SPEECH_PED)
        return -1;

    if (m_bSpeechDisabled && !OverideSilence)
        return -1;

    if (m_bPlayingSpeech)
        return -1;

    switch (GlobalSpeechContext)
    {
    case CONTEXT_GLOBAL_POLICE_BOAT:
    case CONTEXT_GLOBAL_POLICE_HELICOPTER:
    case CONTEXT_GLOBAL_POLICE_OVERBOARD:
        break;
    default:
        return -1;
    }

    // the police announcer
    m_PedType = PED_TYPE_GIRLFRIEND;
    m_VoiceID = VOICE_GFD_POL_ANN;

    if (CStreaming::GetNumberModelsRequested() >= 16 && CAEVehicleAudioEntity::s_pPlayerAttachedForRadio)
        return -1;

    CVector RelativePosition = pEntityAttachedTo->GetPosition() - TheCamera.GetPosition();
    if (RelativePosition.MagnitudeSqr() > 3600.0f)
        return -1;

    FreeSlot = CanWePlayGlobalSpeechContext(GlobalSpeechContext);
    if (FreeSlot < 0 || FreeSlot > 4)
        return -1;

    SoundVariation = GetSoundAndBankIDs(GlobalSpeechContext, &PedTypeSpecificSpeechContext);
    if (SoundVariation < 0)
        return -1;

    if (m_pEntityAttachedTo)
    {
        m_pEntityAttachedTo->CleanUpOldReference(&m_pEntityAttachedTo);
        m_pEntityAttachedTo = NULL;
    }

    m_pEntityAttachedTo = pEntityAttachedTo;
    REGREF(m_pEntityAttachedTo, &m_pEntityAttachedTo);

    SetNextPlayTime(GlobalSpeechContext);

    m_fEventVolume = m_pAudioEventVolumes[AudioEvent];
    m_bFrontEnd = bFrontEnd;
    m_bForceAudible = bForceAudible;
    m_PedSpeechSlotID = FreeSlot;
    m_bPlayingSpeech = true;
    m_LastUsedGlobalSpeechContext = GlobalSpeechContext;

    LoadAndPlaySpeech(StartTimeDelay);

    return SoundVariation;
}

void CAEPedlessSpeechAudioEntity::UpdateParameters(CAESound *pSound, Int16 PlayTime)
{
    // unused, as in the original
    CVector RelativePositionNoOrientation;
    CMatrix CameraMatrix;

    if (PlayTime == -1)
    {
        m_bPlayingSpeech = false;
        s_PedSpeechSlots[m_PedSpeechSlotID].Initialise();
        m_pSound = NULL;
        m_SoundID = -1;
        m_BankID = -1;
        m_PedSpeechSlotID = -1;
        m_bForceAudible = false;
    }
    else
    {
        s_PedSpeechSlots[m_PedSpeechSlotID].SetInUse(SPEECH_SLOT_PLAYING);
        if (!m_bFrontEnd)
        {
            if (pSound->GetAudioEvent() == AUDIO_EVENT_SPEECH_PED)
            {
                if (m_pEntityAttachedTo)
                    pSound->SetPosition(m_pEntityAttachedTo->GetPosition());
            }
        }
    }
}

void CAEPedlessSpeechAudioEntity::Initialise()
{
    Int16 i;

    m_pGameEntity = NULL;
    m_pEntityAttachedTo = NULL;
    m_pSound = NULL;
    m_fEventVolume = AE_VOLUME_SILENT_DB;
    m_LastUsedGlobalSpeechContext = -1;

    for (i = 0; i < 19; i++)
    {
        m_NextTimeCanSayPain[i] = 0;
    }

    // m_bFemale is cleared twice, after the flags and again after m_PedType: the first store is dead, but it is what
    // makes the flags one `store i40` and puts m_bFemale's store before m_PedType's, as in both originals (#530). The
    // line table fits it: the flags from 3089, the first m_bFemale on the free line 3094, m_PedType 3096, m_bFemale
    // 3098, b_Initialised 3100, the same spacing as here; the braced loop puts its body at 3086, three lines above.
    m_bPlayingSpeech = false;
    m_bSpeechDisabled = false;
    m_bSpeechDisabledForScriptSpeech = false;
    m_bFrontEnd = false;
    m_bForceAudible = false;
    m_bFemale = false;

    m_PedType = 4;

    m_bFemale = false;

    b_Initialised = true;
}

void CAEPedlessSpeechAudioEntity::Terminate()
{
    StopCurrentSpeech();

    m_pGameEntity = NULL;

    b_Initialised = false;
    m_PedType = -1;
    m_VoiceID = -1;
    m_bPlayingSpeech = false;
    m_bSpeechDisabled = false;
    m_bSpeechDisabledForScriptSpeech = false;

    m_pSound = NULL;
    m_SoundID = -1;
    m_BankID = -1;
    m_PedSpeechSlotID = -1;
    m_fEventVolume = AE_VOLUME_SILENT_DB;

    if (m_pEntityAttachedTo)
    {
        m_pEntityAttachedTo->CleanUpOldReference(&m_pEntityAttachedTo);
        m_pEntityAttachedTo = NULL;
    }
}

void CAEPedlessSpeechAudioEntity::PlayLoadedSound()
{
    CVector vFront;  // unused, as in the original

    if (!m_pEntityAttachedTo)
    {
        StopCurrentSpeech();
        return;
    }

    CVector Position = m_pEntityAttachedTo->GetPosition();

    if (m_bFrontEnd)
    {
        ScratchSound.Initialise(m_PedSpeechSlotID + SND_BANK_SLOT_SPEECH1, m_SoundID, this, CVector(0.0f, 1.0f, 0.0f),
                                3.0f, 1.0f, 1.0f, 1.0f, 0, 0, 0.0f, 0);
        ScratchSound.SetEnvironment(SOUND_FRONT_END | SOUND_UNCANCELLABLE | SOUND_REQUEST_UPDATES |
                                    SOUND_LIFESPAN_TIED_TO_PHYSICAL_ENTITY | SOUND_UNDUCKABLE | SOUND_UNCOMPRESSABLE);
    }
    else
    {
        ScratchSound.Initialise(m_PedSpeechSlotID + SND_BANK_SLOT_SPEECH1, m_SoundID, this, Position, 12.0f, 1.0f, 1.0f,
                                1.0f, 0, 0, 0.0f, 0);
        ScratchSound.SetRollOffFactor(3.5f);
        ScratchSound.SetEnvironment(SOUND_UNCANCELLABLE | SOUND_REQUEST_UPDATES |
                                    SOUND_LIFESPAN_TIED_TO_PHYSICAL_ENTITY);
    }

    if (m_bForceAudible)
        ScratchSound.SetEmittedVolume(3.0f);

    if (m_pEntityAttachedTo)
    {
        ScratchSound.RegisterWithPhysicalEntity(m_pEntityAttachedTo);
        m_pEntityAttachedTo->CleanUpOldReference(&m_pEntityAttachedTo);
        m_pEntityAttachedTo = NULL;
    }

    m_pSound = AESoundManager.RequestNewSound(&ScratchSound);

    if (m_pSound)
    {
        s_PedSpeechSlots[m_PedSpeechSlotID].SetSound(m_pSound);
        s_PedSpeechSlots[m_PedSpeechSlotID].SetInUse(SPEECH_SLOT_PLAYING);
    }
    else
    {
        s_PedSpeechSlots[m_PedSpeechSlotID].Initialise();
        m_bPlayingSpeech = false;
        if (m_PedType == PED_TYPE_PLAYER)
            s_bAPlayerSpeaking = false;
        m_PedSpeechSlotID = -1;
    }
}

void CAEPedlessSpeechAudioEntity::StopCurrentSpeech()
{
    if (!b_Initialised)
        return;

    if (m_bPlayingSpeech)
    {
        if (s_PedSpeechSlots[m_PedSpeechSlotID].GetInUse() == SPEECH_SLOT_PLAYING)
        {
            if (m_pSound)
                m_pSound->StopSoundAndForget();
            m_pSound = NULL;
        }

        s_PedSpeechSlots[m_PedSpeechSlotID].Initialise();
        m_bPlayingSpeech = false;
        m_PedSpeechSlotID = -1;
    }
}
