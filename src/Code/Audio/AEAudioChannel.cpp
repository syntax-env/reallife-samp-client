#include "AEAudioChannel.h"
#include "AEAudioUtility.h"
#include "AESmoothFadeThread.h"
#include "OALManagement.h"
#include "../Maths/Maths.h"

int g_numSoundChannelsUsed;

CAEAudioChannel::CAEAudioChannel(UInt16 channelID, UInt32 frequency, UInt16 numChannels)
{
    m_dwFlags = 0;
    m_channelID = channelID;

    m_frequency = frequency;
    m_originalFrequency = frequency;

    m_fVol = AE_VOLUME_SILENT_DB;

    m_bPaused = false;
    m_bLooping = false;
    m_bShouldStop = false;

    oalSource = NULL;
}

CAEAudioChannel::~CAEAudioChannel()
{
    if (oalSource)
    {
        g_numSoundChannelsUsed--;
        oalSource->Release();
    }
    oalSource = NULL;
}

void CAEAudioChannel::SetVolume(float fVolume)
{
    if (oalSource && m_fVol != fVolume)
    {
        if (IsBufferPlaying() && ABS(fVolume - m_fVol) > 60.0f)
        {
            if (m_fVol < fVolume)
            {
                if (!AESmoothFadeThread.RequestFade(oalSource, fVolume, -2, false))
                    AESmoothFadeThread.SetBufferVolume(oalSource, fVolume);
            }
            else
            {
                if (!AESmoothFadeThread.RequestFade(oalSource, fVolume, -1, false))
                    AESmoothFadeThread.SetBufferVolume(oalSource, fVolume);
            }
        }
        else
        {
            AESmoothFadeThread.SetBufferVolume(oalSource, fVolume);
        }

        m_fVol = fVolume;
    }
}

void CAEAudioChannel::SetPosition(CVector *pPosition)
{
    if (oalSource)
        oalSource->SetPosition(pPosition);
}

float CAEAudioChannel::GetVolume()
{
    return m_fVol;
}

Bool8 CAEAudioChannel::IsBufferPlaying()
{
    if (oalSource)
        return oalSource->GetState(false) == AL_PLAYING;

    return false;
}

UInt32 CAEAudioChannel::GetCurrentPlaybackPosition()
{
    UInt32 dwPlaybackPos = 0;

    if (oalSource)
        dwPlaybackPos = oalSource->GetPlaybackPosition();

    return dwPlaybackPos;
}

Int16 CAEAudioChannel::ConvertFromBytesToMS(UInt32 dwBytes)
{
    Int32 ReturnVal = -1;

    ReturnVal = CAEAudioUtility::ConvertFromBytesToMS(dwBytes, m_originalFrequency, 1);
    return ReturnVal;
}

Int32 CAEAudioChannel::ConvertFromMsToBytes(UInt32 dwMs)
{
    Int32 ReturnVal = -1;  // never set (the DWARF: const -1)
    return CAEAudioUtility::ConvertFromMSToBytes(dwMs, m_originalFrequency, 1);
}

void CAEAudioChannel::SetFrequencyScalingFactor(float fScalingFactor)
{
    UInt32 frequency;

    if (fScalingFactor == 0.0f)
    {
        if (oalSource && !m_bPaused)
        {
            if (IsBufferPlaying())
            {
                if (!AESmoothFadeThread.RequestFade(oalSource, AE_VOLUME_SILENT_DB, -1, true))
                    oalSource->Stop();
            }
        }

        m_bPaused = true;
    }
    else
    {
        frequency = m_originalFrequency * fScalingFactor;
        SetFrequency(frequency);

        if (m_bPaused)
        {
            if (oalSource)
            {
                oalSource->SetLooping(m_bLooping);
                oalSource->Play();
            }

            m_bPaused = false;
        }
    }
}

void CAEAudioChannel::SetFrequency(UInt32 frequency)
{
    if (m_frequency != frequency)
    {
        m_frequency = frequency;

        if (oalSource)
            oalSource->SetPitch((float)frequency / (float)m_originalFrequency);
    }
}

void CAEAudioChannel::SetOriginalFrequency(UInt32 frequency)
{
    if (m_frequency != frequency)
        m_frequency = frequency;

    m_originalFrequency = frequency;
}

void CAEAudioChannel::UpdateStatus()
{
}
