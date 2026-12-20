// Partial: from the DWARF; declarations are added as decompiled units need them.
#pragma once

#include "../../OSWrapper/OS_BASE/OS/OSMutex.h"
#include "../../OSWrapper/OS_BASE/OS/OSSemaphore.h"
#include "../../OSWrapper/OS_BASE/OS/OSThread.h"

class CAEMP3TrackLoader;
class CAEStreamingChannel;

class CAEStreamThread
{
    OSThreadHandle m_thread;
    OSMutex m_mutex;
    OSSemaphore m_sem;
    OSMutex m_pauseMutex;
    CAEStreamingChannel *m_pStreamingChannel;
    CAEMP3TrackLoader *m_pTrackLoader;
    bool m_bInitialised;
    bool m_bActive;
    bool m_bNeedService;
    bool m_bUserTrack;
    bool m_bUserNextTrack;
    bool m_bInvalidTrack;
    bool m_bShouldStop;
    unsigned int m_trackID;
    unsigned int m_startOffsetMs;
    int m_nextTrackID;
    char m_trackFlags;
    int m_playTime;
    int m_trackLengthMs;
    int m_activeTrackID;
    int m_playingTrackID;
public:
    CAEStreamThread();
    ~CAEStreamThread();
    bool Initialise(CAEStreamingChannel *pStreamingChannel);
    void Start();
    void Resume();
    void Pause();
    void Stop();
    void WaitForExit();
    void PlayTrack(unsigned int TrackID, int NextTrackID, unsigned int StartOffsetMs, char TrackFlags, bool bUserTrack,
                   bool bUserNextTrack);
    void StopTrack();
    long int GetTrackPlayTime();
    int GetTrackLengthMs();
    int GetActiveTrackID();
    int GetPlayingTrackID();
    void Check();
    bool IsUserTrack();
private:
    void Service();
    static unsigned int MainLoop(void *pData);
};
