#include "AESoundManager.h"
#include "AEAudioEntity.h"
#include "AEAudioEnvironment.h"
#include "AEAudioHardware.h"
#include "AEAudioUtility.h"
#include "../Core/Camera.h"
#include "../Core/Entity.h"
#include "../Core/Timer.h"

static float AE_SLOW_MO_FREQ_SCALING_FACTOR = 0.5f;

CAESoundManager AESoundManager;

CAESound::CAESound(Int16 BankSlotID, Int16 SoundID, CAEAudioEntity *pAudioEntity, CVector Position, float Volume,
                   float RollOffFactor, float RelativeFrequency, float Doppler, UInt8 FrameDelay, UInt16 Environment,
                   float FrequencyVariance)
{
    m_BankSlotID = BankSlotID;
    m_SoundID = SoundID;
    m_pAudioEntity = pAudioEntity;
    m_pPhysicalEntity = NULL;

    m_ClientVariable = -1.0f;
    m_AudioEvent = -1;

    m_PositionLastFrame = CVector(0.0f, 0.0f, 0.0f);
    m_FramePositionLastUpdated = 0;
    SetPosition(Position);
    m_EmittedVolume = Volume;
    m_RollOffFactor = RollOffFactor;
    m_RelativeFrequency = RelativeFrequency;
    m_Doppler = Doppler;
    m_FrameDelay = FrameDelay;
    m_Environment = Environment;
    m_FrequencyVariance = FrequencyVariance;

    m_bCurrentlyInUse = TRUE;
    m_bPhysicallyPlaying = FALSE;
    m_nPlayTime = 0;
    m_ListenerVolume = AE_VOLUME_SILENT_DB;
    m_RelativePlaybackFrequency = 1.0f;

    m_fHeadroom = 0.0f;

    m_nLength = -1;
}

CAESound::CAESound(CAESound &CS)
{
    m_BankSlotID = CS.m_BankSlotID;
    m_SoundID = CS.m_SoundID;
    m_pAudioEntity = CS.m_pAudioEntity;

    m_AudioEvent = CS.m_AudioEvent;
    m_ClientVariable = CS.m_ClientVariable;
    m_EmittedVolume = CS.m_EmittedVolume;
    m_RollOffFactor = CS.m_RollOffFactor;
    m_RelativeFrequency = CS.m_RelativeFrequency;
    m_FrequencyVariance = CS.m_FrequencyVariance;
    m_Position = CS.m_Position;
    m_PositionLastFrame = CS.m_PositionLastFrame;
    m_FramePositionLastUpdated = CS.m_FramePositionLastUpdated;
    m_TimePositionUpdated = CS.m_TimePositionUpdated;
    m_TimeLastPositionUpdated = CS.m_TimeLastPositionUpdated;
    m_fDistanceFromCamera = CS.m_fDistanceFromCamera;
    m_fDistanceFromCameraLastFrame = CS.m_fDistanceFromCameraLastFrame;
    m_Doppler = CS.m_Doppler;
    m_FrameDelay = CS.m_FrameDelay;
    m_Environment = CS.m_Environment;
    m_bCurrentlyInUse = CS.m_bCurrentlyInUse;
    m_nPlayTime = CS.m_nPlayTime;
    m_bPhysicallyPlaying = CS.m_bPhysicallyPlaying;
    m_ListenerVolume = CS.m_ListenerVolume;
    m_RelativePlaybackFrequency = CS.m_RelativePlaybackFrequency;
    m_bRequestedStopped = CS.m_bRequestedStopped;
    m_fHeadroom = CS.m_fHeadroom;
    m_nLength = CS.m_nLength;

    m_pPhysicalEntity = NULL;

    if (CS.GetpPhysicalEntity())
    {
        m_pPhysicalEntity = CS.GetpPhysicalEntity();

        REGREF(CS.GetpPhysicalEntity(), &m_pPhysicalEntity);
    }
}

CAESound::~CAESound()
{
    UnregisterWithPhysicalEntity();
}

CAESound &CAESound::operator=(CAESound &CS)
{
    if (this == &CS)
        return *this;

    UnregisterWithPhysicalEntity();

    m_BankSlotID = CS.m_BankSlotID;
    m_SoundID = CS.m_SoundID;
    m_pAudioEntity = CS.m_pAudioEntity;

    m_AudioEvent = CS.m_AudioEvent;
    m_ClientVariable = CS.m_ClientVariable;
    m_EmittedVolume = CS.m_EmittedVolume;
    m_RollOffFactor = CS.m_RollOffFactor;
    m_RelativeFrequency = CS.m_RelativeFrequency;
    m_FrequencyVariance = CS.m_FrequencyVariance;
    m_Position = CS.m_Position;
    m_PositionLastFrame = CS.m_PositionLastFrame;
    m_FramePositionLastUpdated = CS.m_FramePositionLastUpdated;
    m_TimePositionUpdated = CS.m_TimePositionUpdated;
    m_TimeLastPositionUpdated = CS.m_TimeLastPositionUpdated;
    m_fDistanceFromCamera = CS.m_fDistanceFromCamera;
    m_fDistanceFromCameraLastFrame = CS.m_fDistanceFromCameraLastFrame;
    m_Doppler = CS.m_Doppler;
    m_FrameDelay = CS.m_FrameDelay;
    m_Environment = CS.m_Environment;
    m_bCurrentlyInUse = CS.m_bCurrentlyInUse;
    m_nPlayTime = CS.m_nPlayTime;
    m_bPhysicallyPlaying = CS.m_bPhysicallyPlaying;
    m_ListenerVolume = CS.m_ListenerVolume;
    m_RelativePlaybackFrequency = CS.m_RelativePlaybackFrequency;
    m_bRequestedStopped = CS.m_bRequestedStopped;
    m_fHeadroom = CS.m_fHeadroom;
    m_nLength = CS.m_nLength;

    m_pPhysicalEntity = NULL;

    if (CS.GetpPhysicalEntity())
    {
        m_pPhysicalEntity = CS.GetpPhysicalEntity();

        REGREF(CS.GetpPhysicalEntity(), &m_pPhysicalEntity);
    }

    return *this;
}

void CAESound::Initialise(Int16 BankSlotID, Int16 SoundID, CAEAudioEntity *pAudioEntity, CVector Position, float Volume,
                          float RollOffFactor, float RelativeFrequency, float Doppler, UInt8 FrameDelay,
                          UInt16 Environment, float FrequencyVariance, Int16 PlayTime)
{
    m_BankSlotID = BankSlotID;
    m_SoundID = SoundID;

    m_pAudioEntity = pAudioEntity;
    UnregisterWithPhysicalEntity();

    m_AudioEvent = -1;
    m_ClientVariable = -1.0f;

    m_EmittedVolume = Volume;
    m_RollOffFactor = RollOffFactor;

    m_RelativeFrequency = RelativeFrequency;
    m_FrequencyVariance = FrequencyVariance;

    m_PositionLastFrame = CVector(0.0f, 0.0f, 0.0f);
    m_FramePositionLastUpdated = 0;
    SetPosition(Position);

    m_Doppler = Doppler;
    m_FrameDelay = FrameDelay;
    m_Environment = Environment;

    m_bCurrentlyInUse = TRUE;
    m_nPlayTime = PlayTime;

    m_bPhysicallyPlaying = FALSE;
    m_ListenerVolume = AE_VOLUME_SILENT_DB;

    m_RelativePlaybackFrequency = 1.0f;

    m_bRequestedStopped = FALSE;

    m_fHeadroom = 0.0f;

    m_nLength = -1;
}

void CAESound::NewVPSLentry()
{
    SetCurrentlyInUse(TRUE);
    SetPhysicallyPlaying(FALSE);
    SetRequestedStopped(FALSE);
    SetAudioHardwareAware(FALSE);

    m_fHeadroom = AEAudioHardware.GetSoundHeadroom(m_SoundID, m_BankSlotID);

    CalculateFrequency();
}

void CAESound::UpdateParameters(Int16 PlayTime)
{
    if (GetLifespanTiedToPhysicalEntity())
    {
        if (m_pPhysicalEntity)
        {
            SetPosition(m_pPhysicalEntity->GetPosition());
        }
        else
        {
            StopSound();
        }
    }

    if (GetRequestUpdates())
    {
        if (m_pAudioEntity)
        {
            m_pAudioEntity->UpdateParameters(this, PlayTime);
            UpdateFrequency();
        }
    }
}

void CAESound::RegisterWithPhysicalEntity(CEntity *pPhysicalEntity)
{
    UnregisterWithPhysicalEntity();

    if (pPhysicalEntity)
    {
        m_pPhysicalEntity = pPhysicalEntity;

        REGREF(m_pPhysicalEntity, &m_pPhysicalEntity);
    }
}

void CAESound::UnregisterWithPhysicalEntity()
{
    if (m_pPhysicalEntity)
    {
        m_pPhysicalEntity->CleanUpOldReference(&m_pPhysicalEntity);
        m_pPhysicalEntity = NULL;
    }
}

void CAESound::StopSound()
{
    SetRequestedStopped(TRUE);
    UnregisterWithPhysicalEntity();
}

void CAESound::StopSoundAndForget()
{
    SetRequestedStopped(TRUE);
    SetIndividualEnvironment(SOUND_REQUEST_UPDATES, FALSE);
    m_pAudioEntity = NULL;
    UnregisterWithPhysicalEntity();
}

void CAESound::SetPosition(CVector position)
{
    CVector PositionRelativeToCamera;

    if (m_FramePositionLastUpdated == 0)
    {
        m_PositionLastFrame = position;
        m_Position = position;

        PositionRelativeToCamera = m_Position - TheCamera.GetPosition();
        m_fDistanceFromCamera = PositionRelativeToCamera.Magnitude();

        m_fDistanceFromCameraLastFrame = m_fDistanceFromCamera;

        m_FramePositionLastUpdated = CTimer::m_FrameCounter;
        m_TimeLastPositionUpdated = m_TimePositionUpdated = CTimer::GetTimeInMilliseconds();
    }
    else if (CTimer::m_FrameCounter != m_FramePositionLastUpdated)
    {
        m_PositionLastFrame = m_Position;
        m_fDistanceFromCameraLastFrame = m_fDistanceFromCamera;
        m_TimeLastPositionUpdated = m_TimePositionUpdated;

        m_Position = position;

        PositionRelativeToCamera = m_Position - TheCamera.GetPosition();
        m_fDistanceFromCamera = PositionRelativeToCamera.Magnitude();

        m_FramePositionLastUpdated = CTimer::m_FrameCounter;
        m_TimePositionUpdated = CTimer::GetTimeInMilliseconds();
    }
    else
    {
        m_Position = position;

        PositionRelativeToCamera = m_Position - TheCamera.GetPosition();
        m_fDistanceFromCamera = PositionRelativeToCamera.Magnitude();

        m_TimePositionUpdated = CTimer::GetTimeInMilliseconds();
    }
}

Bool16 CAESound::GetUncancellable()
{
    if (m_Environment & SOUND_UNCANCELLABLE)
        return TRUE;
    return FALSE;
}

Bool16 CAESound::GetFrontEnd()
{
    if (m_Environment & SOUND_FRONT_END)
        return TRUE;
    return FALSE;
}

Bool16 CAESound::GetRequestUpdates()
{
    if (m_Environment & SOUND_REQUEST_UPDATES)
        return TRUE;
    return FALSE;
}

Bool16 CAESound::GetUnpausable()
{
    if (m_Environment & SOUND_UNPAUSABLE)
        return TRUE;
    return FALSE;
}

Bool16 CAESound::GetPlayPhysically()
{
    if (m_Environment & SOUND_PLAY_PHYSICALLY)
        return TRUE;
    return FALSE;
}

Bool16 CAESound::GetStartPercentage()
{
    if (m_Environment & SOUND_START_PERCENTAGE)
        return TRUE;
    return FALSE;
}

Bool16 CAESound::GetMusicMastered()
{
    if (m_Environment & SOUND_MUSIC_MASTERED)
        return TRUE;
    return FALSE;
}

Bool16 CAESound::GetLifespanTiedToPhysicalEntity()
{
    if (m_Environment & SOUND_LIFESPAN_TIED_TO_PHYSICAL_ENTITY)
        return TRUE;
    return FALSE;
}

Bool16 CAESound::GetUnduckable()
{
    if (m_Environment & SOUND_UNDUCKABLE)
        return TRUE;
    return FALSE;
}

Bool16 CAESound::GetUncompressable()
{
    if (m_Environment & SOUND_UNCOMPRESSABLE)
        return TRUE;
    return FALSE;
}

Bool16 CAESound::GetRolledOff()
{
    if (m_Environment & SOUND_ROLLED_OFF)
        return TRUE;
    return FALSE;
}

Bool16 CAESound::GetSmoothDucking()
{
    if (m_Environment & SOUND_SMOOTH_DUCKING)
        return TRUE;
    return FALSE;
}

Bool16 CAESound::GetForcedFront()
{
    if (m_Environment & SOUND_FORCED_FRONT)
        return TRUE;
    return FALSE;
}

void CAESound::SetIndividualEnvironment(UInt16 environment, Bool16 tf)
{
    if (tf)
        m_Environment = m_Environment | environment;
    else
        m_Environment = m_Environment & (~environment);
}

void CAESound::SoundHasFinished()
{
    UpdateParameters(-1);  // a play time of -1 tells the owner the sound has ended

    m_bCurrentlyInUse = FALSE;

    UnregisterWithPhysicalEntity();

    m_bPhysicallyPlaying = FALSE;
    m_nPlayTime = 0;
}

void CAESound::UpdatePlayTime(Int16 VirtualChannelSoundLength, Int16 VirtualChannelSoundLoopStartTime,
                              Int16 TimeElapsed)
{
    SetLength(VirtualChannelSoundLength);

    if (m_bPhysicallyPlaying)
        return;

    if (GetRequestedStopped())
    {
        m_nPlayTime = -1;
        return;
    }

    m_nPlayTime = m_nPlayTime + m_RelativePlaybackFrequency * TimeElapsed;

    if (m_nPlayTime >= VirtualChannelSoundLength)
    {
        if (VirtualChannelSoundLength == 0 || VirtualChannelSoundLoopStartTime == -1)
        {
            m_nPlayTime = -1;
        }
        else
        {
            m_nPlayTime = VirtualChannelSoundLoopStartTime + (m_nPlayTime % VirtualChannelSoundLength);
        }
    }
}

void CAESound::CalculateVolume()
{
    float Distance;
    float NormalisedDistance;
    CVector RelativePosition;

    if (GetFrontEnd())
    {
        m_ListenerVolume = GetEmittedVolume();
    }
    else
    {
        GetRelativePosition(&RelativePosition);
        Distance = RelativePosition.Magnitude();
        NormalisedDistance = Distance / GetRollOffFactor();
        m_ListenerVolume = GetEmittedVolume() + CAEAudioEnvironment::GetDistanceAttenuation(NormalisedDistance) +
                           CAEAudioEnvironment::GetDirectionalMikeAttenuation(RelativePosition);
    }

    m_ListenerVolume -= GetHeadroom();
}

void CAESound::GetRelativePosition(CVector *pRelativePosition)
{
    if (!GetFrontEnd())
    {
        CAEAudioEnvironment::GetPositionRelativeToCamera(pRelativePosition, GetpPosition());
    }
    else
    {
        *pRelativePosition = *GetpPosition();
    }
}

void CAESound::CalculateFrequency()
{
    if (m_FrequencyVariance > 0.0f && m_FrequencyVariance < m_RelativeFrequency)
    {
        m_RelativePlaybackFrequency =
            m_RelativeFrequency + CAEAudioUtility::GetRandomNumberInRange(-m_FrequencyVariance, m_FrequencyVariance);
    }
    else
    {
        m_RelativePlaybackFrequency = m_RelativeFrequency;
    }
}

void CAESound::UpdateFrequency()
{
    if (m_FrequencyVariance == 0.0f)
        m_RelativePlaybackFrequency = m_RelativeFrequency;
}

float CAESound::GetRelativePlaybackFrequencyWithDoppler()
{
    if (GetFrontEnd())
        return GetRelativePlaybackFrequency();

    return GetRelativePlaybackFrequency() * CAEAudioEnvironment::GetDopplerRelativeFrequency(
                                                GetDistanceFromCameraLastFrame(), m_fDistanceFromCamera,
                                                m_TimeLastPositionUpdated, m_TimePositionUpdated, GetDoppler());
}

float CAESound::GetSlowMoFrequencyScalingFactor()
{
    if (GetUnpausable())
        return 1.0f;
    if (CTimer::GetIsSlowMotionActive() == true)
    {
        if (TheCamera.Cams[TheCamera.ActiveCam].Mode != CCam::MODE_CAMERA)
            return AE_SLOW_MO_FREQ_SCALING_FACTOR;
    }
    return 1.0f;
}

void CAESoundManager::Terminate()
{
    delete[] m_PhysicallyPlayingSoundList;
    delete[] m_ChannelPosition;
    delete[] m_PrioritisedSoundList;

    m_PhysicallyPlayingSoundList = NULL;
    m_ChannelPosition = NULL;
    m_PrioritisedSoundList = NULL;
}

void CAESoundManager::Reset()
{
    Int16 i;

    for (i = 0; i < MAX_VIRTUAL_SOUNDS; i++)
    {
        if (m_VirtuallyPlayingSoundList[i].GetCurrentlyInUse())
        {
            m_VirtuallyPlayingSoundList[i].StopSound();
        }
    }
}

void CAESoundManager::PauseManually(Bool8 On)
{
    m_bManualPause = On;
}

void CAESoundManager::Service()
{
    Int16 i, j, k, l;

    tSoundReference FirstFreeSlot;
    tSoundReference NextPotentialPhysicalSlot;
    float AlreadyPrioritisedSoundVolume;
    Bool8 AlreadyPrioritisedPlayPhysically = FALSE;
    float ContenderSoundVolume = 0.0f;
    Bool8 ContenderPlayPhysically = FALSE;
    CAESound *pSoundPlaying;
    CAESound *pTempSound;
    Int16 TimeElapsed;
    uint32 TimeNow;
    CVector RelativePosition(1.0f, 0.0f, 0.0f);
    Int8 nFrameDelay;

    for (i = 0; i < m_AllocatedPhysicalChannels; i++)
        m_PrioritisedSoundList[i] = -1;

    if (CTimer::m_UserPause || CTimer::m_CodePause || m_bManualPause)
    {
        TimeNow = CTimer::GetCurrentTimeInPauseMode();
        if (!m_GamePausedLastFrame)
        {
            m_TimeLastCalledUnpaused = m_TimeLastCalled;
            m_TimeLastCalled = TimeNow;
            TimeElapsed = 0;
        }
        else
        {
            TimeElapsed = TimeNow - m_TimeLastCalled;
            m_TimeLastCalled = TimeNow;
        }
        m_GamePausedLastFrame = TRUE;
    }
    else
    {
        TimeNow = CTimer::GetTimeInMilliseconds();
        if (!m_GamePausedLastFrame)
        {
            TimeElapsed = TimeNow - m_TimeLastCalled;
            m_TimeLastCalled = TimeNow;
        }
        else
        {
            TimeElapsed = TimeNow - m_TimeLastCalledUnpaused;
            m_TimeLastCalled = TimeNow;
        }
        m_GamePausedLastFrame = FALSE;
    }

    AEAudioHardware.GetChannelPlayTimes(m_AudioHardwareHandle, m_ChannelPosition);
    AEAudioHardware.GetVirtualChannelSoundLengths(m_VirtualChannelSoundLengths);
    AEAudioHardware.GetVirtualChannelSoundLoopStartTimes(m_VirtualChannelSoundLoopStartTimes);

    for (i = 0; i < MAX_VIRTUAL_SOUNDS; i++)
    {
        if (m_VirtuallyPlayingSoundList[i].GetCurrentlyInUse() &&
            m_VirtuallyPlayingSoundList[i].GetAudioHardwareAware() &&
            m_VirtuallyPlayingSoundList[i].GetStartPercentage())
        {
            m_VirtuallyPlayingSoundList[i].SetIndividualEnvironment(SOUND_START_PERCENTAGE, FALSE);
            if (!m_VirtuallyPlayingSoundList[i].GetPhysicallyPlaying())
            {
                m_VirtuallyPlayingSoundList[i].SetPlayTime(m_VirtuallyPlayingSoundList[i].GetPlayTime() *
                                                           m_VirtualChannelSoundLengths[i] / 100.0f);
            }
        }
    }

    for (i = 0; i < m_AllocatedPhysicalChannels; i++)
    {
        if (m_PhysicallyPlayingSoundList[i].GetSoundReference() != -1)
        {
            m_VirtuallyPlayingSoundList[m_PhysicallyPlayingSoundList[i].GetSoundReference()].SetPlayTime(
                m_ChannelPosition[i]);

            if (m_VirtuallyPlayingSoundList[m_PhysicallyPlayingSoundList[i].GetSoundReference()].GetRequestedStopped())
            {
                AEAudioHardware.StopSound(m_AudioHardwareHandle, i);
            }
        }
    }

    for (i = 0; i < MAX_VIRTUAL_SOUNDS; i++)
    {
        if (m_VirtuallyPlayingSoundList[i].GetCurrentlyInUse() &&
            m_VirtuallyPlayingSoundList[i].GetAudioHardwareAware() &&
            m_VirtuallyPlayingSoundList[i].GetFrameDelay() == 0)
        {
            if ((CTimer::m_UserPause || CTimer::m_CodePause || m_bManualPause) &&
                !m_VirtuallyPlayingSoundList[i].GetUnpausable())
            {
                m_VirtuallyPlayingSoundList[i].UpdatePlayTime(m_VirtualChannelSoundLengths[i],
                                                              m_VirtualChannelSoundLoopStartTimes[i], 0);
            }
            else
            {
                m_VirtuallyPlayingSoundList[i].UpdatePlayTime(m_VirtualChannelSoundLengths[i],
                                                              m_VirtualChannelSoundLoopStartTimes[i], TimeElapsed);
            }
        }
    }

    for (i = 0; i < m_AllocatedPhysicalChannels; i++)
    {
        if (m_ChannelPosition[i] == -1)
        {
            m_PhysicallyPlayingSoundList[i].SetSoundReference(-1);
        }
    }

    for (i = 0; i < MAX_VIRTUAL_SOUNDS; i++)
    {
        if (m_VirtuallyPlayingSoundList[i].GetCurrentlyInUse() && m_VirtuallyPlayingSoundList[i].GetFrameDelay() == 0)
        {
            if (m_VirtuallyPlayingSoundList[i].GetPlayTime() == -1)
            {
                m_VirtuallyPlayingSoundList[i].SoundHasFinished();
            }
        }
    }

    for (i = 0; i < MAX_VIRTUAL_SOUNDS; i++)
    {
        if (m_VirtuallyPlayingSoundList[i].GetCurrentlyInUse())
        {
            m_VirtuallyPlayingSoundList[i].UpdateParameters(m_VirtuallyPlayingSoundList[i].GetPlayTime());
        }
    }

    for (i = 0; i < MAX_VIRTUAL_SOUNDS; i++)
    {
        if (m_VirtuallyPlayingSoundList[i].GetCurrentlyInUse())
        {
            m_VirtuallyPlayingSoundList[i].CalculateVolume();
        }
    }

    // Prioritise: uncancellable sounds that already have a channel keep it, then every other sound is inserted by
    // listener volume (ahead of quieter ones, and of ones that needn't play physically when it must)
    FirstFreeSlot = 0;
    for (i = 0; i < m_AllocatedPhysicalChannels; i++)
    {
        if (m_PhysicallyPlayingSoundList[i].GetSoundReference() != -1)
        {
            if (m_VirtuallyPlayingSoundList[m_PhysicallyPlayingSoundList[i].GetSoundReference()].GetUncancellable())
            {
                m_PrioritisedSoundList[FirstFreeSlot++] = m_PhysicallyPlayingSoundList[i].GetSoundReference();
            }
        }
    }

    for (i = 0; i < MAX_VIRTUAL_SOUNDS; i++)
    {
        if (m_VirtuallyPlayingSoundList[i].GetCurrentlyInUse() &&
            !(m_VirtuallyPlayingSoundList[i].GetPhysicallyPlaying() &&
              m_VirtuallyPlayingSoundList[i].GetUncancellable()) &&
            m_VirtuallyPlayingSoundList[i].GetFrameDelay() == 0)
        {
            ContenderSoundVolume = m_VirtuallyPlayingSoundList[i].GetListenerVolume();
            ContenderPlayPhysically = m_VirtuallyPlayingSoundList[i].GetPlayPhysically();

            for (j = m_AllocatedPhysicalChannels - 1; j >= FirstFreeSlot; j--)
            {
                if (m_PrioritisedSoundList[j] != -1)
                    break;
            }

            for (k = j; k >= FirstFreeSlot; k--)
            {
                AlreadyPrioritisedSoundVolume =
                    m_VirtuallyPlayingSoundList[m_PrioritisedSoundList[k]].GetListenerVolume();
                AlreadyPrioritisedPlayPhysically =
                    m_VirtuallyPlayingSoundList[m_PrioritisedSoundList[k]].GetPlayPhysically();

                if (ContenderSoundVolume < AlreadyPrioritisedSoundVolume &&
                    ContenderPlayPhysically <= AlreadyPrioritisedPlayPhysically)
                {
                    break;
                }
            }

            if (k != m_AllocatedPhysicalChannels - 1)
            {
                for (l = m_AllocatedPhysicalChannels - 1; l > k + 1; l--)
                {
                    m_PrioritisedSoundList[l] = m_PrioritisedSoundList[l - 1];
                }
                m_PrioritisedSoundList[k + 1] = i;
            }
        }
    }

    // Channels whose sound didn't make the list are stopped; sounds that kept theirs leave the list
    for (i = 0; i < m_AllocatedPhysicalChannels; i++)
    {
        if (m_PhysicallyPlayingSoundList[i].m_SoundReference != -1)
        {
            for (j = 0; j < m_AllocatedPhysicalChannels; j++)
            {
                if (m_PhysicallyPlayingSoundList[i].GetSoundReference() == m_PrioritisedSoundList[j])
                    break;
            }

            if (j == m_AllocatedPhysicalChannels)
            {
                m_VirtuallyPlayingSoundList[m_PhysicallyPlayingSoundList[i].GetSoundReference()].SetPhysicallyPlaying(
                    FALSE);
                m_PhysicallyPlayingSoundList[i].SetSoundReference(-1);
                AEAudioHardware.StopSound(m_AudioHardwareHandle, i);
            }
            else
            {
                m_PrioritisedSoundList[j] = -1;
            }
        }
    }

    // What's left in the list starts on the free channels
    NextPotentialPhysicalSlot = 0;
    for (i = 0; i < m_AllocatedPhysicalChannels; i++)
    {
        if (m_PrioritisedSoundList[i] != -1)
        {
            for (; NextPotentialPhysicalSlot < m_AllocatedPhysicalChannels; NextPotentialPhysicalSlot++)
            {
                if (m_PhysicallyPlayingSoundList[NextPotentialPhysicalSlot].m_SoundReference == -1)
                {
                    m_PhysicallyPlayingSoundList[NextPotentialPhysicalSlot].m_SoundReference =
                        m_PrioritisedSoundList[i];
                    m_VirtuallyPlayingSoundList[m_PrioritisedSoundList[i]].SetPhysicallyPlaying(TRUE);
                    pSoundPlaying = &m_VirtuallyPlayingSoundList[m_PrioritisedSoundList[i]];

                    float freq = pSoundPlaying->GetRelativePlaybackFrequencyWithDoppler() *
                                 pSoundPlaying->GetSlowMoFrequencyScalingFactor();

                    // The getters' Bool16 results, shifted: arm64's `and w8, w8, #0xffff` after the first eight terms is
                    // their zext of an i16 `or`. The columns leave more room after each getter than `<< n)`, so the
                    // shift's spelling (a named flag, `* n`, which gives the same code) is unconfirmed.
                    AEAudioHardware.PlaySound(
                        m_AudioHardwareHandle, NextPotentialPhysicalSlot, pSoundPlaying->GetSoundID(),
                        pSoundPlaying->m_BankSlotID, pSoundPlaying->m_nPlayTime,
                        pSoundPlaying->GetFrontEnd() | (pSoundPlaying->GetStartPercentage() << 3) |
                            (pSoundPlaying->GetMusicMastered() << 4) | (pSoundPlaying->GetUnduckable() << 2) |
                            (pSoundPlaying->GetUncompressable() << 1) | (pSoundPlaying->GetRolledOff() << 6) |
                            (pSoundPlaying->GetSmoothDucking() << 7) | (pSoundPlaying->GetForcedFront() << 8) |
                            (((pSoundPlaying->m_Environment & (SOUND_FRONT_END | SOUND_UNPAUSABLE)) ==
                              (SOUND_FRONT_END | SOUND_UNPAUSABLE))
                             << 9),
                        pSoundPlaying->GetRelativeFrequency());

                    AEAudioHardware.SetChannelVolume(m_AudioHardwareHandle, NextPotentialPhysicalSlot,
                                                     pSoundPlaying->m_ListenerVolume, FALSE);

                    pSoundPlaying->GetRelativePosition(&RelativePosition);
                    AEAudioHardware.SetChannelPosition(m_AudioHardwareHandle, NextPotentialPhysicalSlot,
                                                       &RelativePosition, FALSE);

                    AEAudioHardware.SetChannelFrequencyScalingFactor(m_AudioHardwareHandle, NextPotentialPhysicalSlot,
                                                                     freq);
                    NextPotentialPhysicalSlot++;
                    break;
                }
            }
        }
    }

    for (i = 0; i < m_AllocatedPhysicalChannels; i++)
    {
        if (m_PhysicallyPlayingSoundList[i].m_SoundReference != -1)
        {
            pTempSound = &m_VirtuallyPlayingSoundList[m_PhysicallyPlayingSoundList[i].GetSoundReference()];
            if (pTempSound->GetCurrentlyInUse())
            {
                if (CTimer::m_UserPause || CTimer::m_CodePause || m_bManualPause)
                {
                    if (pTempSound->GetUnpausable())
                    {
                        AEAudioHardware.SetChannelVolume(m_AudioHardwareHandle, i, pTempSound->m_ListenerVolume, FALSE);
                        AEAudioHardware.SetChannelFrequencyScalingFactor(
                            m_AudioHardwareHandle, i,
                            pTempSound->GetRelativePlaybackFrequencyWithDoppler() *
                                pTempSound->GetSlowMoFrequencyScalingFactor());
                    }
                    else
                    {
                        AEAudioHardware.SetChannelVolume(m_AudioHardwareHandle, i, AE_VOLUME_SILENT_DB, FALSE);
                        AEAudioHardware.SetChannelFrequencyScalingFactor(m_AudioHardwareHandle, i, 0.0f);
                    }
                }
                else
                {
                    AEAudioHardware.SetChannelVolume(m_AudioHardwareHandle, i, pTempSound->m_ListenerVolume, FALSE);
                    AEAudioHardware.SetChannelFrequencyScalingFactor(
                        m_AudioHardwareHandle, i,
                        pTempSound->GetRelativePlaybackFrequencyWithDoppler() *
                            pTempSound->GetSlowMoFrequencyScalingFactor());
                }

                pTempSound->GetRelativePosition(&RelativePosition);
                AEAudioHardware.SetChannelPosition(m_AudioHardwareHandle, i, &RelativePosition, FALSE);
            }
        }
    }

    AEAudioHardware.Service();

    for (i = 0; i < MAX_VIRTUAL_SOUNDS; i++)
    {
        if (m_VirtuallyPlayingSoundList[i].GetCurrentlyInUse())
        {
            m_VirtuallyPlayingSoundList[i].SetAudioHardwareAware(TRUE);
            nFrameDelay = m_VirtuallyPlayingSoundList[i].GetFrameDelay();

            if (nFrameDelay > 0)
            {
                if (!(CTimer::m_UserPause || CTimer::m_CodePause || m_bManualPause) ||
                    m_VirtuallyPlayingSoundList[i].GetUnpausable())
                {
                    m_VirtuallyPlayingSoundList[i].SetFrameDelay(nFrameDelay - 1);
                }
            }
        }
    }
}

CAESound *CAESoundManager::RequestNewSound(CAESound *pRequestedSound)
{
    Int16 i;

    for (i = 0; i < MAX_VIRTUAL_SOUNDS; i++)
    {
        if (!m_VirtuallyPlayingSoundList[i].GetCurrentlyInUse())
        {
            m_VirtuallyPlayingSoundList[i] = *pRequestedSound;
            pRequestedSound->UnregisterWithPhysicalEntity();
            m_VirtuallyPlayingSoundList[i].NewVPSLentry();

            // The accessors (no code of their own left, as in the original's DWARF): reading `.m_SoundID` directly
            // lets the module-level InstCombine fold its GEP onto the loop's `sext(i)`, which then can't be sunk
            // into the loop body and LoopRotate turns it into an i32 phi (a pointer IV, 200 bytes).
            AEAudioHardware.RequestVirtualChannelSoundInfo(i, m_VirtuallyPlayingSoundList[i].GetSoundID(),
                                                           m_VirtuallyPlayingSoundList[i].GetBankSlotID());

            break;
        }
    }

    // 1535:6: the found `ret` carries this `if`'s location (SimplifyCondBranchToTwoReturns)
    if (i < MAX_VIRTUAL_SOUNDS)
        return &m_VirtuallyPlayingSoundList[i];

    return NULL;
}

Int16 CAESoundManager::AreSoundsPlayingInBankSlot(Int16 BankSlotID)
{
    Int16 i;
    Bool8 VirtuallyPlaying = FALSE;

    for (i = 0; i < MAX_VIRTUAL_SOUNDS; i++)
    {
        if (m_VirtuallyPlayingSoundList[i].GetCurrentlyInUse())
        {
            if (m_VirtuallyPlayingSoundList[i].GetBankSlotID() == BankSlotID)
            {
                if (m_VirtuallyPlayingSoundList[i].GetPhysicallyPlaying())
                    return AE_SOUND_PHYSICALLY_PLAYING;
                VirtuallyPlaying = TRUE;
            }
        }
    }

    if (VirtuallyPlaying)
        return AE_SOUND_VIRTUALLY_PLAYING;

    return AE_SOUND_NOT_PLAYING;
}

Int16 CAESoundManager::AreSoundsOfThisEventPlayingForThisEntity(Int16 nAudioEvent, CAEAudioEntity *pAudioEntity)
{
    Int16 i;
    Bool8 VirtuallyPlaying = FALSE;

    for (i = 0; i < MAX_VIRTUAL_SOUNDS; i++)
    {
        if (m_VirtuallyPlayingSoundList[i].GetCurrentlyInUse())
        {
            if (m_VirtuallyPlayingSoundList[i].GetAudioEvent() == nAudioEvent &&
                m_VirtuallyPlayingSoundList[i].GetpAudioEntity() == pAudioEntity)
            {
                if (m_VirtuallyPlayingSoundList[i].GetPhysicallyPlaying())
                    return AE_SOUND_PHYSICALLY_PLAYING;
                VirtuallyPlaying = TRUE;
            }
        }
    }

    if (VirtuallyPlaying)
        return AE_SOUND_VIRTUALLY_PLAYING;

    return AE_SOUND_NOT_PLAYING;
}

Int16 CAESoundManager::AreSoundsOfThisEventPlayingForThisEntityAndPhysical(Int16 nAudioEvent,
                                                                           CAEAudioEntity *pAudioEntity,
                                                                           CPhysical *pPhysical)
{
    Int16 i;
    Bool8 VirtuallyPlaying = FALSE;

    for (i = 0; i < MAX_VIRTUAL_SOUNDS; i++)
    {
        if (m_VirtuallyPlayingSoundList[i].GetCurrentlyInUse())
        {
            if (m_VirtuallyPlayingSoundList[i].GetAudioEvent() == nAudioEvent &&
                m_VirtuallyPlayingSoundList[i].GetpAudioEntity() == pAudioEntity &&
                m_VirtuallyPlayingSoundList[i].GetpPhysicalEntity() == (CEntity *)pPhysical)
            {
                if (m_VirtuallyPlayingSoundList[i].GetPhysicallyPlaying())
                    return AE_SOUND_PHYSICALLY_PLAYING;
                VirtuallyPlaying = TRUE;
            }
        }
    }

    if (VirtuallyPlaying)
        return AE_SOUND_VIRTUALLY_PLAYING;

    return AE_SOUND_NOT_PLAYING;
}

void CAESoundManager::CancelSoundsOfThisEventPlayingForThisEntity(Int16 nAudioEvent, CAEAudioEntity *pAudioEntity)
{
    Int16 i;

    for (i = 0; i < MAX_VIRTUAL_SOUNDS; i++)
    {
        if (m_VirtuallyPlayingSoundList[i].GetCurrentlyInUse())
        {
            if (m_VirtuallyPlayingSoundList[i].GetAudioEvent() == nAudioEvent &&
                m_VirtuallyPlayingSoundList[i].GetpAudioEntity() == pAudioEntity)
            {
                m_VirtuallyPlayingSoundList[i].StopSoundAndForget();
            }
        }
    }
}

void CAESoundManager::CancelSoundsOfThisEventPlayingForThisEntityAndPhysical(Int16 nAudioEvent,
                                                                             CAEAudioEntity *pAudioEntity,
                                                                             CPhysical *pPhysical)
{
    Int16 i;

    for (i = 0; i < MAX_VIRTUAL_SOUNDS; i++)
    {
        if (m_VirtuallyPlayingSoundList[i].GetCurrentlyInUse())
        {
            if (m_VirtuallyPlayingSoundList[i].GetAudioEvent() == nAudioEvent &&
                m_VirtuallyPlayingSoundList[i].GetpAudioEntity() == pAudioEntity &&
                m_VirtuallyPlayingSoundList[i].GetpPhysicalEntity() == (CEntity *)pPhysical)
            {
                m_VirtuallyPlayingSoundList[i].StopSoundAndForget();
            }
        }
    }
}

void CAESoundManager::CancelSoundsInBankSlot(Int16 BankSlotID, Bool8 Forget)
{
    Int16 i;
    Bool8 VirtuallyPlaying = FALSE;  // unused (the DWARF has it)

    for (i = 0; i < MAX_VIRTUAL_SOUNDS; i++)
    {
        if (m_VirtuallyPlayingSoundList[i].GetCurrentlyInUse())
        {
            if (m_VirtuallyPlayingSoundList[i].GetBankSlotID() == BankSlotID)
            {
                if (Forget)
                    m_VirtuallyPlayingSoundList[i].StopSoundAndForget();
                else
                    m_VirtuallyPlayingSoundList[i].StopSound();
            }
        }
    }
}

void CAESoundManager::CancelSoundsOwnedByAudioEntity(CAEAudioEntity *pAudioEntity, Bool8 Forget)
{
    Int16 i;

    for (i = 0; i < MAX_VIRTUAL_SOUNDS; i++)
    {
        if (m_VirtuallyPlayingSoundList[i].GetCurrentlyInUse())
        {
            if (m_VirtuallyPlayingSoundList[i].GetpAudioEntity() == pAudioEntity)
            {
                if (Forget)
                    m_VirtuallyPlayingSoundList[i].StopSoundAndForget();
                else
                    m_VirtuallyPlayingSoundList[i].StopSound();
            }
        }
    }
}

tSoundReference CAESoundManager::GetVirtualChannelForPhysicalChannel(tSoundReference PhysicalChannel)
{
    PhysicalChannel -= m_AudioHardwareHandle;  // now the index in this manager's channels

    if (PhysicalChannel >= 0 && PhysicalChannel < m_AllocatedPhysicalChannels)
        return m_PhysicallyPlayingSoundList[PhysicalChannel].m_SoundReference;

    return -1;
}
