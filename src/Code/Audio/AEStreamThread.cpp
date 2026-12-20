#include "AEStreamThread.h"
#include "AEAudioChannel.h"
#include "AEAudioUtility.h"
#include "AEMP3Decoder.h"
#include "AEMP3TrackLoader.h"
#include "AEStreamingChannel.h"
#include "../../OSWrapper/OS_BASE/OS/OSThread.h"

// defined in AERadioTrackManager.cpp (the DWARF declares it there, not in a header)
bool IsRemovedTrack(int index);

CAEStreamThread::CAEStreamThread()
{
}

CAEStreamThread::~CAEStreamThread()
{
    OS_MutexDelete(m_mutex);
    OS_MutexDelete(m_pauseMutex);

    if (m_sem)
        OS_SemaphoreDelete(m_sem);
}

bool CAEStreamThread::Initialise(CAEStreamingChannel *pStreamingChannel)
{
    m_bInitialised = true;
    m_bActive = false;
    m_bNeedService = false;
    m_bInvalidTrack = false;
    m_bShouldStop = false;

    if (pStreamingChannel)
    {
        m_playingTrackID = pStreamingChannel->GetPlayingTrackID();
        m_playTime = pStreamingChannel->GetPlayTime();
        m_activeTrackID = pStreamingChannel->GetActiveTrackID();
        m_trackLengthMs = pStreamingChannel->GetLength();

        m_bActive = true;
        m_sem = OS_SemaphoreCreate();
        m_mutex = OS_MutexCreate("StreamMutex");
        m_pauseMutex = OS_MutexCreate("StreamPauseMutex");

        m_thread = OS_ThreadLaunch(MainLoop, this, 3, "StreamThread", 0, OSTP_NORMAL);

        m_pStreamingChannel = pStreamingChannel;

        m_pTrackLoader = new CAEMP3TrackLoader;
        m_pTrackLoader->Initialise();
    }

    return m_bInitialised;
}

void CAEStreamThread::Start()
{
    m_bActive = true;
    OS_SemaphorePost(m_sem);
}

void CAEStreamThread::Stop()
{
    m_bActive = false;

    if (m_bInitialised)
    {
        if (m_pTrackLoader)
            delete m_pTrackLoader;
    }
    m_bInitialised = false;

    OS_ThreadClose(m_thread);
    m_thread = NULL;
}

void CAEStreamThread::Pause()
{
    OS_MutexObtain(m_pauseMutex);
}

void CAEStreamThread::Resume()
{
    OS_MutexRelease(m_pauseMutex);
}

void CAEStreamThread::WaitForExit()
{
    if (m_thread)
        OS_ThreadWait(m_thread);
}

void CAEStreamThread::Check()
{
    OS_MutexObtain(m_mutex);
    Service();
    m_pStreamingChannel->Service();
    OS_MutexRelease(m_mutex);
}

unsigned int CAEStreamThread::MainLoop(void *pData)
{
    CAEStreamThread *_this = (CAEStreamThread *)pData;
    UInt32 lastTime, now;

    OS_SemaphoreWait(_this->m_sem);

    bool wasForeground = true, Foreground = true, wasPlaying = false;  // unused: the DWARF declares them on one line

    while (_this->m_bActive)
    {
        lastTime = CAEAudioUtility::GetCurrentTimeInMilliseconds();
        _this->Check();
        now = CAEAudioUtility::GetCurrentTimeInMilliseconds();

        if (now - lastTime < 5)
            OS_ThreadSleep(5000);

        OS_MutexObtain(_this->m_pauseMutex);
        OS_MutexRelease(_this->m_pauseMutex);
    }

    return 0;
}

void CAEStreamThread::PlayTrack(unsigned int TrackID, int NextTrackID, unsigned int StartOffsetMs, char TrackFlags,
                                bool bUserTrack, bool bUserNextTrack)
{
    if (IsRemovedTrack(TrackID))
        return;

    OS_MutexObtain(m_mutex);

    if (m_pStreamingChannel->GetPlayTime() == STREAM_STATUS_READY)
        m_pStreamingChannel->Stop();

    m_trackID = TrackID;
    m_nextTrackID = NextTrackID;
    m_startOffsetMs = StartOffsetMs;
    m_trackFlags = TrackFlags;
    m_bUserTrack = bUserTrack;
    m_bUserNextTrack = bUserNextTrack;

    m_bNeedService = true;

    OS_MutexRelease(m_mutex);
}

void CAEStreamThread::Service()
{
    unsigned int TrackID, StartOffsetMs;
    int NextTrackID;
    char TrackFlags;
    bool bNextTrackInvalid, bUserTrack, bUserNextTrack;
    CAEStreamingDecoder *nextTrack, *track;

    m_pStreamingChannel->UpdatePlayTime();

    if (m_bShouldStop)
    {
        m_bShouldStop = false;
        m_pStreamingChannel->Stop();
    }

    if (!m_bNeedService)
    {
        if (!m_bInvalidTrack)
        {
            m_playingTrackID = m_pStreamingChannel->GetPlayingTrackID();
            m_playTime = m_pStreamingChannel->GetPlayTime();
            m_activeTrackID = m_pStreamingChannel->GetActiveTrackID();
            m_trackLengthMs = m_pStreamingChannel->GetLength();

            if (!IsUserTrack() && m_playTime > m_pStreamingChannel->GetLength() && m_pStreamingChannel->IsSmallStream())
                m_bShouldStop = true;
        }
        return;
    }

    // The order of the original's lines: TrackID 333, NextTrackID 334, TrackFlags 337 (their loads); the unused flags
    // fit 335-336 and StartOffsetMs, whose load is paired with NextTrackID's, 338. Loading StartOffsetMs before
    // TrackFlags schedules TrackID's load between them on arm64
    TrackID = m_trackID;
    NextTrackID = m_nextTrackID;
    bUserTrack = m_bUserTrack;
    bUserNextTrack = m_bUserNextTrack;
    TrackFlags = m_trackFlags;
    StartOffsetMs = m_startOffsetMs;

    m_bNeedService = false;

    if (NextTrackID != -1)
    {
        nextTrack = new CAEMP3Decoder(m_pTrackLoader->GetDataStream(NextTrackID), false);

        if (!nextTrack->Initialise())
        {
            delete nextTrack;
            nextTrack = NULL;
        }
    }
    else
    {
        m_pStreamingChannel->SetNextStream(NULL);
        nextTrack = NULL;
    }

    if (NextTrackID != -1 && m_pStreamingChannel->GetPlayingTrackID() == TrackID)
    {
        if (nextTrack)
            m_pStreamingChannel->SetNextStream(nextTrack);

        m_pStreamingChannel->SetReady();
    }
    else
    {
        track = new CAEMP3Decoder(m_pTrackLoader->GetDataStream(TrackID), false);

        if (track->Initialise() == true)
        {
            track->SetCursor(StartOffsetMs % track->GetStreamLengthMs());

            if (nextTrack)
                m_pStreamingChannel->SetNextStream(nextTrack);
            else
                m_pStreamingChannel->SetNextStream(NULL);

            m_pStreamingChannel->PrepareStream(track, TrackFlags, true);
            bNextTrackInvalid = false;
        }
        else
        {
            delete track;
            m_pStreamingChannel->SetNextStream(NULL);

            if (nextTrack)
            {
                m_pStreamingChannel->PrepareStream(nextTrack, TrackFlags, true);
                bNextTrackInvalid = false;
            }
            else
                bNextTrackInvalid = true;
        }

        m_bInvalidTrack = bNextTrackInvalid;
    }

    if (!m_bInvalidTrack)
    {
        m_playingTrackID = m_pStreamingChannel->GetPlayingTrackID();
        m_playTime = m_pStreamingChannel->GetPlayTime();
        m_activeTrackID = m_pStreamingChannel->GetActiveTrackID();
        m_trackLengthMs = m_pStreamingChannel->GetLength();
    }
    else
    {
        if (NextTrackID == -1)
        {
            m_activeTrackID = TrackID;
            m_playingTrackID = TrackID;
        }
        else
        {
            m_activeTrackID = NextTrackID;
            m_playingTrackID = NextTrackID;
        }
    }
}

long int CAEStreamThread::GetTrackPlayTime()
{
    if (!m_bInvalidTrack && m_pStreamingChannel)
        return m_pStreamingChannel->GetPlayTime();
    return STREAM_STATUS_NO_TRACK;
}

int CAEStreamThread::GetTrackLengthMs()
{
    return m_trackLengthMs;
}

int CAEStreamThread::GetActiveTrackID()
{
    return m_activeTrackID;
}

int CAEStreamThread::GetPlayingTrackID()
{
    return m_playingTrackID;
}

void CAEStreamThread::StopTrack()
{
    m_bShouldStop = true;
}

bool CAEStreamThread::IsUserTrack()
{
    return m_bUserTrack;
}
