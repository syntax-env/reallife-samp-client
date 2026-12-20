#include "AESmoothFadeThread.h"
#include "AEAudioChannel.h"
#include "AEAudioUtility.h"
#include "OALManagement.h"
#include "../Maths/Maths.h"

CAESmoothFadeThread::CAESmoothFadeThread()
    : m_bInitialised(false),
      m_bActive(false),
      m_numRequests(0),
      m_lastRequest(0)
{
    m_Thread = NULL;
    m_currentTime = 0;
    m_nSmoothFades = 0;
}

CAESmoothFadeThread::~CAESmoothFadeThread()
{
}

void CAESmoothFadeThread::InitialiseRequestSlots()
{
    for (int i = 0; i < MAX_FADE_REQUESTS; i++)
    {
        m_fadeRequests[i].state = AE_FADE_STATE_IDLE;
        m_fadeRequests[i].oalSource = NULL;
    }
}

bool CAESmoothFadeThread::Initialise()
{
    InitialiseRequestSlots();

    // the fade thread isn't started on this platform: every fade is done at once
    m_bSmoothFadesDisabled = true;

    m_bInitialised = true;
    return true;
}

void CAESmoothFadeThread::Start()
{
    m_bActive = true;
}

void CAESmoothFadeThread::Stop()
{
    m_bActive = false;
}

void CAESmoothFadeThread::WaitForExit()
{
    if (m_Thread)
        OS_ThreadWait(m_Thread);
}

bool CAESmoothFadeThread::RequestFade(OALSource *oalSource, float finishVolume, Int16 duration, bool shouldStop)
{
    bool foundSlot = false;
    float currentVol;
    int slot;

    if (!m_bInitialised || m_bSmoothFadesDisabled)
        return false;

    if (oalSource->GetState(false) != AL_PLAYING)
        return false;

    currentVol = oalSource->GetVolume();

    if (currentVol == finishVolume || CMaths::Eq(currentVol, finishVolume, 0.01f))
    {
        if (shouldStop)
            oalSource->Stop();

        return true;
    }

    for (int i = 0; i < m_nSmoothFades; i++)
    {
        if (m_fadeRequests[i].state == AE_FADE_STATE_IDLE)
        {
            if (!foundSlot)
                slot = i;

            foundSlot = true;
        }
        else if (m_fadeRequests[i].state == AE_FADE_STATE_ACTIVE)
        {
            if (m_fadeRequests[i].oalSource == oalSource &&
                duration - (m_currentTime - m_fadeRequests[i].timeRequested) > 1)
            {
                slot = i;
                foundSlot = true;
                break;
            }
        }
    }

    if (!foundSlot)
        return false;

    if (m_fadeRequests[slot].state == AE_FADE_STATE_ACTIVE)
    {
        if (m_fadeRequests[slot].shouldStop)
            return true;
    }
    else
    {
        g_numSoundChannelsUsed++;
        oalSource->AddRef();
        m_fadeRequests[slot].oalSource = oalSource;
    }

    // finishVol is on line 234 (`=` at column 33), startVol on 236 (`=` at 32) with the subtraction; currentVol's line
    // (233, before them) is unconfirmed. arm64 stores the second pair first only with currentVol before startVol
    m_fadeRequests[slot].currentVol = currentVol;
    m_fadeRequests[slot].finishVol = finishVolume;
    m_fadeRequests[slot].startVol = currentVol;
    m_fadeRequests[slot].volDiff = finishVolume - currentVol;
    m_fadeRequests[slot].shouldStop = shouldStop;

    switch (duration)
    {
    case -1:
        duration = 30;
        break;
    case -2:
        duration = 28;
        break;
    }

    m_fadeRequests[slot].duration = duration;
    m_fadeRequests[slot].timeRequested = m_currentTime;
    m_fadeRequests[slot].state = AE_FADE_STATE_ACTIVE;

    return true;
}

void CAESmoothFadeThread::CancelFade(OALSource *oalSource)
{
    if (m_bSmoothFadesDisabled)
        return;

    for (int i = 0; i < MAX_FADE_REQUESTS; i++)
    {
        if (m_fadeRequests[i].state == AE_FADE_STATE_ACTIVE && m_fadeRequests[i].oalSource == oalSource)
            m_fadeRequests[i].state = AE_FADE_STATE_CANCELLED;
    }
}

void CAESmoothFadeThread::SetBufferVolume(OALSource *oalSource, float volume)
{
    if (!m_bSmoothFadesDisabled)
    {
        for (int i = 0; i < MAX_FADE_REQUESTS; i++)
        {
            if (m_fadeRequests[i].state == AE_FADE_STATE_ACTIVE && m_fadeRequests[i].oalSource == oalSource)
            {
                if (m_fadeRequests[i].shouldStop)
                    return;

                if (m_fadeRequests[i].finishVol == volume || CMaths::Eq(m_fadeRequests[i].finishVol, volume, 0.01f))
                    return;

                m_fadeRequests[i].state = AE_FADE_STATE_CANCELLED;
                break;
            }
        }
    }

    oalSource->SetVolume(volume);
}

DWORD CAESmoothFadeThread::SmoothFadeProc(LPVOID param)
{
    // the thread's parameter is the object (the DWARF's name for it)
    CAESmoothFadeThread *_this = (CAESmoothFadeThread *)param;

    while (_this->m_bActive)
    {
        _this->Service();
        OS_ThreadSleep(1000);
    }

    return 0;
}

void CAESmoothFadeThread::Service()
{
    float currentVol;

    m_currentTime = CAEAudioUtility::GetCurrentTimeInMilliseconds();

    for (int i = 0; i < MAX_FADE_REQUESTS; i++)
    {
        if (m_fadeRequests[i].state == AE_FADE_STATE_ACTIVE)
        {
            if (m_fadeRequests[i].oalSource && m_currentTime >= m_fadeRequests[i].timeRequested)
            {
                if (m_currentTime - m_fadeRequests[i].timeRequested >= m_fadeRequests[i].duration)
                {
                    currentVol = m_fadeRequests[i].oalSource->GetVolume();

                    if (m_fadeRequests[i].shouldStop || currentVol == m_fadeRequests[i].currentVol ||
                        CMaths::Eq(currentVol, m_fadeRequests[i].currentVol, 0.01f))
                    {
                        m_fadeRequests[i].oalSource->SetVolume(m_fadeRequests[i].finishVol);

                        if (m_fadeRequests[i].shouldStop)
                            m_fadeRequests[i].oalSource->Stop();
                    }

                    g_numSoundChannelsUsed--;

                    if (m_fadeRequests[i].oalSource)
                        m_fadeRequests[i].oalSource->Release();

                    m_fadeRequests[i].oalSource = NULL;
                    m_fadeRequests[i].state = AE_FADE_STATE_IDLE;
                }
                else
                {
                    float LinearVolDiff = CMaths::Pow(10.0f, m_fadeRequests[i].volDiff / 20.0f) - 1.0f;

                    // The fade's progress comes first, on lines 484-485 of its own, and the DWARF has no local
                    // for it: currentVol is reused (unconfirmed; armv7 can't tell, arm64 loads startVol after it)
                    currentVol =
                        (float)(m_currentTime - m_fadeRequests[i].timeRequested) / (float)m_fadeRequests[i].duration;
                    m_fadeRequests[i].currentVol =
                        m_fadeRequests[i].startVol + CMaths::Log10(currentVol * LinearVolDiff + 1.0f) * 20.0f;
                    m_fadeRequests[i].oalSource->SetVolume(m_fadeRequests[i].currentVol);
                }
            }
        }
        else if (m_fadeRequests[i].state == AE_FADE_STATE_CANCELLED)
        {
            g_numSoundChannelsUsed--;

            if (m_fadeRequests[i].oalSource)
                m_fadeRequests[i].oalSource->Release();

            m_fadeRequests[i].oalSource = NULL;
            m_fadeRequests[i].state = AE_FADE_STATE_IDLE;
        }
    }
}
