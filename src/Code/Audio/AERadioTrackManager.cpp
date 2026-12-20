#include "AERadioTrackManager.h"
#include "AEAudioHardware.h"
#include "AEAudioUtility.h"
#include "AudioEngine.h"
#include "AEAudioEnvironment.h"
#include "AEPedSpeechAudioEntity.h"
#include "AEStreamingChannel.h"
#include "RadioStations.h"
#include "RadioLookup.h"
#include "AECutsceneTrackManager.h"
#include "AudioTracks.h"
#include "PC/GameAudioEvents.h"
#include "../Core/Clock.h"
#include "../Core/Stats.h"
#include "../Core/Timer.h"
#include "../Core/Camera.h"
#include "../Core/player.h"
#include "../Core/Pad.h"
#include "../Core/Game.h"
#include "../Control/gamelogic.h"
#include "../Renderer/weather.h"
#include "../FrontEnd/WidgetHelpText.h"
#include "../FrontEnd/MobileSettings.h"
#include "../FrontEnd/Frontend.h"
#include "../FrontEnd/Widget.h"
#include "../FrontEnd/hud_colour.h"
#include "../Maths/Maths.h"
#include "../Renderer/font.h"
#include "../Text/text.h"
#include "../Vehicles/Vehicle.h"
#include "../skeleton/skeleton.h"
#include <stdio.h>
#include <string.h>

// name ours, not the original's (unconfirmed)
#define RADIO_RANDOM_START_MAX_MS 300000  // a station with nothing to pick up starts this far into its tracks at most
#define RADIO_AUTO_RETUNE_WINDOW_MS 60000  // back in a vehicle this soon after the last one, the radio retunes to its \
// station
#define RADIO_TRACKING_MAX_GAME_HOURS 5  // a station stopped longer ago than this starts afresh
#define RADIO_TRACKING_MIN_MS 7000.0f
#define RADIO_STATION_NAME_DISPLAY_MS 2500
#define RADIO_VOLUME_DB -4.0f
#define RADIO_WIDESCREEN_VOLUME_DB -16.0f
#define RADIO_AMBIENCE_VOLUME_OFFSET_DB -20.0f
#define RADIO_DUCKING_MISSION_AUDIO_RANGE 15.0f
#define RADIO_DUCKING_RELEASE_UPDATES -50.0f  // the ducking is released over this many updates (negated)
#define RADIO_RETUNE_DELAY_MS 1500  // the new station starts this long after the last press
#define RADIO_RETUNE_MIN_PLAY_MS 2000  // and no sooner than this after the last one started playing,
#define RADIO_RETUNE_MIN_PLAY_FAST_CAMERA_MS 4000  // or this when the camera moves fast
#define RADIO_RETUNE_PAUSE_DELAY_MS 700
#define DJ_BANTER_BRIDGE_OPEN_TIMEOUT_HOURS 24
#define DJ_BANTER_NEWS_TIMEOUT_HOURS 168

// m_nSpecialDJBanterIndex for DJ_BANTER_TYPE_NEWS: which mission the DJ talks about (from the DWARF, defined in the
// original's AERadioTrackManager.cpp)
enum eSpecificDJBanterTriggers
{
    SPECIFIC_DJ_BANTER_PASSED_CASINO3,
    SPECIFIC_DJ_BANTER_PASSED_CASINO6,
    SPECIFIC_DJ_BANTER_PASSED_CASINO10,
    SPECIFIC_DJ_BANTER_PASSED_CAT1,
    SPECIFIC_DJ_BANTER_PASSED_DESERT1,
    SPECIFIC_DJ_BANTER_PASSED_DESERT3,
    SPECIFIC_DJ_BANTER_PASSED_DESERT5,
    SPECIFIC_DJ_BANTER_PASSED_DESERT8,
    SPECIFIC_DJ_BANTER_PASSED_DESERT10,
    SPECIFIC_DJ_BANTER_PASSED_FARLIE3,
    SPECIFIC_DJ_BANTER_PASSED_LAFIN2,
    SPECIFIC_DJ_BANTER_PASSED_MANSION2,
    SPECIFIC_DJ_BANTER_PASSED_RYDER2,
    SPECIFIC_DJ_BANTER_PASSED_RIOT1,
    SPECIFIC_DJ_BANTER_PASSED_SCRASH1,
    SPECIFIC_DJ_BANTER_PASSED_STRAP4,
    SPECIFIC_DJ_BANTER_PASSED_SWEET2,
    SPECIFIC_DJ_BANTER_PASSED_TRUTH2,
    SPECIFIC_DJ_BANTER_PASSED_VCRASH2,
    SPECIFIC_DJ_BANTER_STARTED_BADLANDS,
    SPECIFIC_DJ_BANTER_STARTED_CAT2,
    SPECIFIC_DJ_BANTER_STARTED_CRASH1,
    NUM_SPECIFIC_DJ_BANTER_TRIGGERS,
};

// the radio channel's streams (the hardware client's channel), from the DWARF
enum eRadioStreams
{
    RADIO_STREAM_FULL,
};

enum eTalkRadioShows
{
    TALK_SHOW_AREA53_1,
    TALK_SHOW_AREA53_2,
    TALK_SHOW_AREA53_3,
    TALK_SHOW_ENTERTAIN_1,
    TALK_SHOW_ENTERTAIN_2,
    TALK_SHOW_ENTERTAIN_3,
    TALK_SHOW_ENTERTAIN_LAZ_PROMO,
    TALK_SHOW_I_SAY_U_SAY1,
    TALK_SHOW_I_SAY_U_SAY2,
    TALK_SHOW_LONELY_HEARTS1,
    TALK_SHOW_LONELY_HEARTS2,
    TALK_SHOW_LONELY_HEARTS3,
    TALK_SHOW_MAURICE_PROMO1,
    TALK_SHOW_MAURICE_PROMO2,
    TALK_SHOW_MAURICE_SHOW1,
    TALK_SHOW_MAURICE_SHOW2,
    TALK_SHOW_NEWS_1,
    TALK_SHOW_NEWS_2,
    TALK_SHOW_NEWS_3,
    TALK_SHOW_NEWS_4,
    TALK_SHOW_NEWS_5,
    TALK_SHOW_NEWS_6,
    TALK_SHOW_NEWS_7,
    TALK_SHOW_NEWS_8,
    TALK_SHOW_NEWS_9,
    TALK_SHOW_NEWS_10,
    TALK_SHOW_NEWS_11,
    TALK_SHOW_TIGHT_END1,
    TALK_SHOW_TIGHT_END2,
    TALK_SHOW_TRAVELLER1,
    TALK_SHOW_TRAVELLER2,
    NUM_TALK_SHOWS,
};

Int32 gnTalkRadioShowLengthsMs[NUM_TALK_SHOWS] = {
    156000, 167000, 178000, 356000, 282000, 400000, 21000,  334000, 272000, 219000, 178000,
    318000, 58000,  80000,  241000, 351000, 128000, 117000, 100000, 112000, 141000, 129000,
    129000, 120000, 46000,  58000,  165000, 355000, 243000, 325000, 351000,
};

Int32 gnRadioStationRestrictedAdverts[13][23] = {
    {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    {70, 71, 72, 77, 94, 95, 103, 106, 107, 120, 121, 122, 125, 127, 128, 129, -1, -1, -1, -1, -1, -1, -1},
    {68, 69, 76, 99, 100, 121, 123, 127, 129, 130, 133, 134, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    {76, 78, 92, 112, 118, 119, 122, 123, 126, 128, 130, 132, 133, 134, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    {70, 72, 77, 81, 95, 122, 123, 126, 128, 130, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    {67, 70, 72, 73, 74, 77, 78, 79, 81, 82, 83, 84, 86, 94, 113, 114, 121, 122, 123, 124, 126, 129, 130},
    {71, 72, 77, 81, 82, 92, 95, 103, 106, 107, 115, 116, 120, 121, 122, 125, 127, 128, 130, -1, -1, -1, -1},
    {70, 71, 73, 74, 75, 77, 78, 79, 86, 94, 113, 114, 121, 122, 127, 128, 129, 133, 134, -1, -1, -1, -1},
    {68, 69, 81, 85, 99, 118, 119, 122, 123, 126, 128, 129, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    {70, 72, 75, 76, 78, 92, 95, 103, 115, 116, 121, 123, 126, 129, 130, -1, -1, -1, -1, -1, -1, -1, -1},
    {68, 69, 72, 77, 95, 99, 121, 123, 127, 129, 130, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    {66, 68, 69, 74, 78, 99, 110, 133, 134, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
};

Int32 gnRadioStationSpecificNewsLookup[13][22] = {
    {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, 344, 341, 343, -1, 340, -1},
    {-1, -1, -1, -1, -1, -1, -1, -1, 487, -1, -1, -1, -1, -1, 485, -1, -1, 486, -1, -1, -1, -1},
    {-1, -1, -1, -1, -1, 803, -1, -1, -1, -1, -1, 804, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    {-1, -1, -1, 1082, -1, -1, -1, -1, -1, -1, 1084, -1, -1, 1085, -1, 1083, -1, -1, -1, -1, -1, -1},
    {1232, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, 1234, -1, -1, -1, 1233, -1, 1231, -1, -1},
    {-1, -1, -1, -1, -1, -1, 1377, -1, -1, 1379, -1, -1, -1, -1, -1, -1, -1, 1378, -1, -1, -1, -1},
    {-1, -1, -1, -1, -1, -1, -1, 1516, -1, -1, -1, 1518, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    {-1, 1683, 1684, -1, 1681, -1, -1, -1, -1, -1, -1, -1, 1682, -1, -1, -1, -1, -1, -1, -1, -1, 1685},
    {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
};

CAERadioTrackManager AERadioTrackManager;

Int8 CAERadioTrackManager::m_nSpecialDJBanterPending;
Int8 CAERadioTrackManager::m_nSpecialDJBanterIndex;
Int8 CAERadioTrackManager::m_nStatsCitiesPassed;
Int8 CAERadioTrackManager::m_nStatsPassedCasino3;
Int8 CAERadioTrackManager::m_nStatsPassedCasino6;
Int8 CAERadioTrackManager::m_nStatsPassedCasino10;
Int8 CAERadioTrackManager::m_nStatsPassedCat1;
Int8 CAERadioTrackManager::m_nStatsPassedDesert1;
Int8 CAERadioTrackManager::m_nStatsPassedDesert3;
Int8 CAERadioTrackManager::m_nStatsPassedDesert5;
Int8 CAERadioTrackManager::m_nStatsPassedDesert8;
Int8 CAERadioTrackManager::m_nStatsPassedDesert10;
Int8 CAERadioTrackManager::m_nStatsPassedFarlie3;
Int8 CAERadioTrackManager::m_nStatsPassedLAFin2;
Int8 CAERadioTrackManager::m_nStatsPassedMansion2;
Int8 CAERadioTrackManager::m_nStatsPassedRyder2;
Int8 CAERadioTrackManager::m_nStatsPassedRiot1;
Int8 CAERadioTrackManager::m_nStatsPassedSCrash1;
Int8 CAERadioTrackManager::m_nStatsPassedStrap4;
Int8 CAERadioTrackManager::m_nStatsPassedSweet2;
Int8 CAERadioTrackManager::m_nStatsPassedTruth2;
Int8 CAERadioTrackManager::m_nStatsPassedVCrash2;
Int8 CAERadioTrackManager::m_nStatsStartedBadlands;
Int8 CAERadioTrackManager::m_nStatsStartedCat2;
Int8 CAERadioTrackManager::m_nStatsStartedCrash1;
Int8 CAERadioTrackManager::m_nStatsLastHitGameClockDays;
Int8 CAERadioTrackManager::m_nStatsLastHitGameClockHours;
UInt8 CAERadioTrackManager::m_nStatsLastHitTimeOutHours;
Int8 CAERadioTrackManager::m_nMusicTrackIndexHistory[NUM_RADIO_STATIONS][RADIO_MUSIC_TRACK_HISTORY_SIZE];
Int32 CAERadioTrackManager::m_nIdentIndexHistory[NUM_RADIO_STATIONS][RADIO_IDENT_HISTORY_SIZE];
Int32 CAERadioTrackManager::m_nAdvertIndexHistory[NUM_RADIO_STATIONS][RADIO_ADVERT_HISTORY_SIZE];
Int32 CAERadioTrackManager::m_nDJBanterIndexHistory[NUM_RADIO_STATIONS][RADIO_DJ_BANTER_HISTORY_SIZE];

// The audio tracks (AudioTracks.h's IDs, in ranges) this release removed; ReplaceTrack gives the track that plays
// instead of a removed one
bool IsRemovedTrack(int index)
{
    return (index >= 294 && index <= 300) | (index >= 513 && index <= 519) | (index >= 527 && index <= 533) |
           (index >= 848 && index <= 854) | (index >= 883 && index <= 889) | (index >= 932 && index <= 938) |
           (index >= 1118 && index <= 1124) | (index >= 1152 && index <= 1157) | (index >= 1301 && index <= 1314) |
           (index >= 1556 && index <= 1569) | (index >= 1706 && index <= 1712) | (index >= 1741 && index <= 1747) |
           (index >= 1754 && index <= 1767) | (index >= 1782 && index <= 1786) | (index >= 1809 && index <= 1813);
}

bool ReplaceTrack(int index, int *newTrack)
{
    if (index >= 294 && index <= 300)
        *newTrack = index - 62;
    else if (index >= 513 && index <= 519)
        *newTrack = index + 57;
    else if (index >= 527 && index <= 533)
        *newTrack = index + 50;
    else if (index >= 848 && index <= 854)
        *newTrack = index + 29;
    else if (index >= 883 && index <= 889)
        *newTrack = index + 35;
    else if (index >= 932 && index <= 938)
        *newTrack = index - 98;
    else if (index >= 1118 && index <= 1124)
        *newTrack = index + 28;
    else if (index >= 1152 && index <= 1157)
        *newTrack = index + 43;
    else if (index >= 1301 && index <= 1307)
        *newTrack = index + 42;
    else if (index >= 1308 && index <= 1314)
        *newTrack = index + 42;
    else if (index >= 1556 && index <= 1569)
        *newTrack = index + 49;
    else if (index >= 1706 && index <= 1712)
        *newTrack = index + 28;
    else if (index >= 1741 && index <= 1747)
        *newTrack = index + 27;
    else if (index >= 1754 && index <= 1767)
        *newTrack = index + 33;
    else if (index >= 1782 && index <= 1786)
        *newTrack = index + 32;
    else if (index >= 1809 && index <= 1813)
        *newTrack = index - 89;
    else if (index == 177)
        *newTrack = 178;
    else if (index == 669)
        *newTrack = 670;
    else
        return false;
    return true;
}

void CAERadioTrackManager::Service(int TrackPlayTime)
{
    // StreamIndex and both statics are left over: nothing in this build reads them
    int StreamIndex;
    Int8 TrackIndex;
    static int OldPlayTime;

    m_ActiveSettings.PlayTime = TrackPlayTime;
    m_ActiveSettings.TrackLengthMs = AEAudioHardware.GetTrackLengthMs();
    m_ActiveSettings.PlayingTrackID = AEAudioHardware.GetPlayingTrackID();

    if (CTimer::m_UserPause || CTimer::m_CodePause)
        CheckForStationRetuneDuringPause();
    else
    {
        CheckForMissionStatsChanges();
        CheckForStationRetune();
    }

    if (m_bStationChangePending && m_nRadioStatus == RADIO_STOPPED)
    {
        if (m_RequestedSettings.StationID == RS_OFF)
        {
            m_ActiveSettings = m_RequestedSettings;
            if (IsVehicleRadioActive())
                m_bDisplayNewStationName = true;
            m_bStationChangePending = false;
        }
        else if (!AudioEngine.IsAmbienceTrackActive())
        {
            m_ActiveSettings = m_RequestedSettings;
            m_nRadioStatus = RADIO_STARTING;
            if (IsVehicleRadioActive())
                m_bDisplayNewStationName = true;
            m_bStationChangePending = false;
        }
    }

    static int RadioStartingDelayCount;
    switch (m_nRadioStatus)
    {
    case RADIO_STARTING:
        if (m_ActiveSettings.PlayTime < 0)
            m_ActiveSettings.PlayTime = 0;
        if (m_bUseBassEnhance)
            AEAudioHardware.SetBassSetting(m_ActiveSettings.BassSetting, m_ActiveSettings.BassFactor);
        else
            AEAudioHardware.SetBassSetting(BASS_EQ_NORMAL, m_ActiveSettings.BassFactor);
        AEAudioHardware.PlayTrack(m_ActiveSettings.TrackIDs[0], m_ActiveSettings.TrackIDs[1], m_ActiveSettings.PlayTime,
                                  m_ActiveSettings.TrackFlags, m_ActiveSettings.TrackTypes[0] == RADIO_TRACK_TYPE_USER,
                                  m_ActiveSettings.TrackTypes[1] == RADIO_TRACK_TYPE_USER);
        m_nRadioStatus = RADIO_WAITING_TO_PLAY;
        break;
    case RADIO_WAITING_TO_PLAY:
        // Service's TrackPlayTime is the hardware's play time, or a stream status when the track isn't playing
        // (AEStreamingChannel.h)
        if (m_ActiveSettings.PlayTime == STREAM_STATUS_READY)
        {
            AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_RADIO_RETUNE_STOP, 0.0f, 1.0f);
            StartTrackPlayback();
            m_nLastPlayStartTimeMs = CTimer::GetTimeInMilliseconds();
            m_StationTrackingList[m_ActiveSettings.StationID].GameTimeWhenStartedMs =
                CTimer::GetCurrentTimeInPauseMode();
            m_nRadioStatus = RADIO_PLAYING;
        }
        else if (m_ActiveSettings.PlayTime == STREAM_STATUS_NO_TRACK)
        {
            if (m_ActiveSettings.PlayingTrackID == m_ActiveSettings.TrackIDs[1] ||
                (m_ActiveSettings.PlayingTrackID == m_ActiveSettings.TrackIDs[0] && m_ActiveSettings.TrackIDs[1] == -1))
            {
                TrackIndex = 0;
                QueueUpTracksForStation(m_ActiveSettings.StationID, &TrackIndex, RADIO_TRACK_TYPE_ADVERT,
                                        &m_ActiveSettings);
                QueueUpTracksForStation(m_ActiveSettings.StationID, &TrackIndex, RADIO_TRACK_TYPE_MUSIC,
                                        &m_ActiveSettings);
                m_nRadioStatus = RADIO_STARTING;
            }
        }
        break;
    case RADIO_PLAYING:
        if (m_ActiveSettings.PlayTime == STREAM_STATUS_STOPPED)
        {
            if (AEAudioHardware.GetActiveTrackID() == m_ActiveSettings.TrackIDs[0] &&
                m_ActiveSettings.TrackIDs[1] != -1)
            {
                m_ActiveSettings.TrackIDs[0] = m_ActiveSettings.TrackIDs[1];
                m_ActiveSettings.TrackTypes[0] = m_ActiveSettings.TrackTypes[1];
                m_ActiveSettings.MusicTrackIndices[0] = m_ActiveSettings.MusicTrackIndices[1];
                TrackIndex = 1;
                QueueUpTracksForStation(m_ActiveSettings.StationID, &TrackIndex, RADIO_TRACK_TYPE_MUSIC,
                                        &m_ActiveSettings);
            }
            else
            {
                TrackIndex = 0;
                QueueUpTracksForStation(m_ActiveSettings.StationID, &TrackIndex, RADIO_TRACK_TYPE_MUSIC,
                                        &m_ActiveSettings);
                QueueUpTracksForStation(m_ActiveSettings.StationID, &TrackIndex, RADIO_TRACK_TYPE_MUSIC,
                                        &m_ActiveSettings);
            }
            m_nRadioStatus = RADIO_STARTING;
        }

        if (m_ActiveSettings.TrackIDs[0] == m_ActiveSettings.PlayingTrackID)
        {
            if (m_ActiveSettings.TrackTypes[0] == RADIO_TRACK_TYPE_INTRO ||
                m_ActiveSettings.TrackTypes[0] == RADIO_TRACK_TYPE_MUSIC ||
                m_ActiveSettings.TrackTypes[0] == RADIO_TRACK_TYPE_OUTRO ||
                m_ActiveSettings.TrackTypes[0] == RADIO_TRACK_TYPE_USER)
                AddMusicTrackIndexToHistory(m_ActiveSettings.StationID, m_ActiveSettings.MusicTrackIndices[0]);
            else if (m_ActiveSettings.TrackTypes[0] == RADIO_TRACK_TYPE_IDENT)
                AddIdentIndexToHistory(m_ActiveSettings.StationID, m_ActiveSettings.TrackIDs[0]);
            else if (m_ActiveSettings.TrackTypes[0] == RADIO_TRACK_TYPE_ADVERT)
                AddAdvertIndexToHistory(m_ActiveSettings.StationID, m_ActiveSettings.TrackIDs[0]);
            else if (m_ActiveSettings.TrackTypes[0] == RADIO_TRACK_TYPE_DJ)
                AddDJBanterIndexToHistory(m_ActiveSettings.StationID, m_ActiveSettings.TrackIDs[0]);
            m_ActiveSettings.PlayingTrackType = m_ActiveSettings.TrackTypes[0];
            m_ActiveSettings.PlayingTrackMusicTrackIndex = m_ActiveSettings.MusicTrackIndices[0];
        }
        else if (m_ActiveSettings.PreviousTrackID == m_ActiveSettings.PlayingTrackID)
        {
            if (m_ActiveSettings.PreviousTrackType == RADIO_TRACK_TYPE_INTRO ||
                m_ActiveSettings.PreviousTrackType == RADIO_TRACK_TYPE_MUSIC ||
                m_ActiveSettings.PreviousTrackType == RADIO_TRACK_TYPE_OUTRO ||
                m_ActiveSettings.PreviousTrackType == RADIO_TRACK_TYPE_USER)
                AddMusicTrackIndexToHistory(m_ActiveSettings.StationID, m_ActiveSettings.PreviousMusicTrackIndex);
            else if (m_ActiveSettings.PreviousTrackType == RADIO_TRACK_TYPE_IDENT)
                AddIdentIndexToHistory(m_ActiveSettings.StationID, m_ActiveSettings.PreviousTrackID);
            else if (m_ActiveSettings.PreviousTrackType == RADIO_TRACK_TYPE_ADVERT)
                AddAdvertIndexToHistory(m_ActiveSettings.StationID, m_ActiveSettings.PreviousTrackID);
            else if (m_ActiveSettings.PreviousTrackType == RADIO_TRACK_TYPE_DJ)
                AddDJBanterIndexToHistory(m_ActiveSettings.StationID, m_ActiveSettings.PreviousTrackID);
            m_ActiveSettings.PlayingTrackType = m_ActiveSettings.PreviousTrackType;
            m_ActiveSettings.PlayingTrackMusicTrackIndex = m_ActiveSettings.PreviousMusicTrackIndex;
        }

        CheckForPause();
        UpdateRadioVolumes();
        CheckForTrackConcatenation();
        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_RADIO_RETUNE_STOP, 0.0f, 1.0f);
        break;
    case RADIO_STOPPING:
        AEAudioHardware.StopTrack();
        m_nRadioStatus = RADIO_WAITING_TO_STOP;
        break;
    case RADIO_STOPPING_SILENCED:
        m_nRadioStatus = RADIO_STOPPING_CHANNELS_STOPPED;
        break;
    case RADIO_STOPPING_CHANNELS_STOPPED:
        AEAudioHardware.StopTrack();
        m_nRadioStatus = RADIO_WAITING_TO_STOP;
        break;
    case RADIO_WAITING_TO_STOP:
        switch (m_ActiveSettings.PlayTime)
        {
        case STREAM_STATUS_NO_TRACK:
        case STREAM_STATUS_STOPPED:
            m_nRadioStatus = RADIO_STOPPED;
            break;
        case STREAM_STATUS_PAUSED:
        case STREAM_STATUS_READY:
            AEAudioHardware.StopTrack();
            break;
        }
        break;
    }
}

void CAERadioTrackManager::Reset()
{
    int i, i2;

    m_bStationChangePending = false;
    m_bDisplayNewStationName = false;

    memcpy(m_nStationListenTimes, CStats::GetFullFavoriteRadioStationList(), sizeof(m_nStationListenTimes));

    for (i = 0; i < NUM_RADIO_STATIONS; i++)
    {
        for (i2 = 0; i2 < RADIO_MUSIC_TRACK_HISTORY_SIZE; i2++)
            m_nMusicTrackIndexHistory[i][i2] = -1;
        for (i2 = 0; i2 < RADIO_IDENT_HISTORY_SIZE; i2++)
            m_nIdentIndexHistory[i][i2] = -1;
        for (i2 = 0; i2 < RADIO_ADVERT_HISTORY_SIZE; i2++)
            m_nAdvertIndexHistory[i][i2] = -1;
        for (i2 = 0; i2 < RADIO_DJ_BANTER_HISTORY_SIZE; i2++)
            m_nDJBanterIndexHistory[i][i2] = -1;

        m_StationTrackingList[i].GameTimeWhenStartedMs = -1;
        m_StationTrackingList[i].GameTimeWhenStoppedMs = -1;
        m_StationTrackingList[i].GameClockDaysWhenStopped = -1;
        m_StationTrackingList[i].GameClockHoursWhenStopped = -1;
        m_StationTrackingList[i].OldPlayTimeMs = -1;
        for (i2 = 0; i2 < 3; i2++)
        {
            m_StationTrackingList[i].TrackingPeriodsMs[i2] = 0;
            m_StationTrackingList[i].OldTrackIDs[i2] = -1;
            m_StationTrackingList[i].OldTrackTypes[i2] = RADIO_TRACK_TYPE_NONE;
        }

        m_nTracksSinceLastAdvertOrDJList[i] = 0;
    }

    // a random station to start on: any but the police band (the range takes in the MP3 player and RS_OFF too)
    m_RequestedSettings.StationID = CAEAudioUtility::GetRandomNumberInRange(RS_CLASSIC_HIP_HOP, RS_OFF);
    m_RequestedSettings.BassSetting = BASS_NORMAL;
    m_RequestedSettings.TrackFlags = 2;
    for (i = 0; i < 5; i++)
    {
        m_RequestedSettings.MusicTrackIndices[i] = -1;
        m_RequestedSettings.TrackIDs[i] = -1;
        m_RequestedSettings.TrackTypes[i] = RADIO_TRACK_TYPE_NONE;
    }
    m_RequestedSettings.PlayingTrackType = RADIO_TRACK_TYPE_NONE;
    m_RequestedSettings.PreviousTrackType = RADIO_TRACK_TYPE_NONE;
    m_RequestedSettings.PlayingTrackMusicTrackIndex = -1;
    m_RequestedSettings.PreviousMusicTrackIndex = -1;
    m_RequestedSettings.PlayingTrackID = -1;
    m_RequestedSettings.PreviousTrackID = -1;
    m_RequestedSettings.PlayTime = 0;
    m_RequestedSettings.TrackLengthMs = 0;

    m_ActiveSettings = m_RequestedSettings;

    m_nRetunesPending = 0;
    m_nPreviousRetunesPending = 0;
    m_nLastRetuneTimeMs = 0;
    m_nStationNameDisplayEndTimeMs = 0;
    m_nLastVehicleExitTimeMs = 0;
    m_nLastVehicleExitGameClockDays = -1;
    m_nLastVehicleExitGameClockHours = -1;
    m_nLastVehicleStationID = -1;
    m_bReadyToRetune = false;
    m_nLastPlayStartTimeMs = 0;
    m_nRetuneStationID = -1;
    m_nRetuneTimeMs = 0;
    m_bPlayRadioDuringPause = false;
    m_nScriptRetuneStationID = -1;
    m_bUseRadioAutoRetune = MobileSettings::Get(MS_Autotune);
    m_bUseBassEnhance = true;
    m_nSpecialDJBanterPending = DJ_BANTER_TYPE_NONE;
    m_nSpecialDJBanterIndex = -1;
    m_bPausedLastFrame = false;
    m_bRetuneStartedThisFrame = false;
    m_fDialogueRadioDuckingVolume = 0.0f;
    m_fDialogueRadioDuckingReleaseStep = 0.0f;

    m_nStatsCitiesPassed = 0;
    m_nStatsLastHitGameClockDays = -1;
    m_nStatsLastHitGameClockHours = -1;
    m_nStatsLastHitTimeOutHours = 0xff;
    m_nStatsPassedCasino3 = 0;
    m_nStatsPassedCasino6 = 0;
    m_nStatsPassedCasino10 = 0;
    m_nStatsPassedCat1 = 0;
    m_nStatsPassedDesert1 = 0;
    m_nStatsPassedDesert3 = 0;
    m_nStatsPassedDesert5 = 0;
    m_nStatsPassedDesert8 = 0;
    m_nStatsPassedDesert10 = 0;
    m_nStatsPassedFarlie3 = 0;
    m_nStatsPassedLAFin2 = 0;
    m_nStatsPassedMansion2 = 0;
    m_nStatsPassedRyder2 = 0;
    m_nStatsPassedRiot1 = 0;
    m_nStatsPassedSCrash1 = 0;
    m_nStatsPassedStrap4 = 0;
    m_nStatsPassedSweet2 = 0;
    m_nStatsPassedTruth2 = 0;
    m_nStatsPassedVCrash2 = 0;
    m_nStatsStartedBadlands = 0;
    m_nStatsStartedCat2 = 0;
    m_nStatsStartedCrash1 = 0;
}

void CAERadioTrackManager::ResetStatistics()
{
    m_nStatsCitiesPassed = 0;
    m_nStatsLastHitGameClockDays = -1;
    m_nStatsLastHitGameClockHours = -1;
    m_nStatsLastHitTimeOutHours = 0xff;
    m_nStatsPassedCasino3 = 0;
    m_nStatsPassedCasino6 = 0;
    m_nStatsPassedCasino10 = 0;
    m_nStatsPassedCat1 = 0;
    m_nStatsPassedDesert1 = 0;
    m_nStatsPassedDesert3 = 0;
    m_nStatsPassedDesert5 = 0;
    m_nStatsPassedDesert8 = 0;
    m_nStatsPassedDesert10 = 0;
    m_nStatsPassedFarlie3 = 0;
    m_nStatsPassedLAFin2 = 0;
    m_nStatsPassedMansion2 = 0;
    m_nStatsPassedRyder2 = 0;
    m_nStatsPassedRiot1 = 0;
    m_nStatsPassedSCrash1 = 0;
    m_nStatsPassedStrap4 = 0;
    m_nStatsPassedSweet2 = 0;
    m_nStatsPassedTruth2 = 0;
    m_nStatsPassedVCrash2 = 0;
    m_nStatsStartedBadlands = 0;
    m_nStatsStartedCat2 = 0;
    m_nStatsStartedCrash1 = 0;
}

void CAERadioTrackManager::StartRadio(Int8 Station, Int8 BassSetting, float BassFactor, Bool8 bSkipTrack)
{
    if (Station > RS_OFF)
        Station = RS_OFF;

    if (CTimer::m_UserPause || CTimer::m_CodePause)
    {
        m_bPlayRadioDuringPause = true;
        if (IsRadioOn() && Station == m_ActiveSettings.StationID)
        {
            m_StationTrackingList[Station].GameTimeWhenStartedMs = CTimer::GetCurrentTimeInPauseMode();
            return;
        }
    }

    if (Station != RS_OFF && AudioEngine.IsAmbienceTrackActive())
    {
        if (!(CTimer::m_UserPause || CTimer::m_CodePause) && AudioEngine.DoesAmbienceTrackOverrideRadio())
        {
            AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_RADIO_RETUNE_STOP, 0.0f, 1.0f);
            return;
        }
        AudioEngine.StopAmbienceTrack(false);
    }

    m_RequestedSettings.StationID = Station;
    m_RequestedSettings.BassSetting = BassSetting;
    m_RequestedSettings.BassFactor = BassFactor;

    if (Station == RS_OFF)
    {
        for (int i = 0; i < 5; i++)
        {
            m_RequestedSettings.TrackIDs[i] = -1;
            m_RequestedSettings.TrackTypes[i] = RADIO_TRACK_TYPE_NONE;
            m_RequestedSettings.MusicTrackIndices[i] = -1;
        }
    }
    else if (m_StationTrackingList[Station].GameTimeWhenStoppedMs < 0 || !TrackRadioStation(Station, bSkipTrack))
    {
        ChooseTracksForStation(m_RequestedSettings.StationID);
        m_RequestedSettings.PlayTime = CAEAudioUtility::GetRandomNumberInRange(0, RADIO_RANDOM_START_MAX_MS);
    }

    m_bStationChangePending = true;
    switch (m_nRadioStatus)
    {
    case RADIO_STARTING:
    case RADIO_WAITING_TO_PLAY:
    case RADIO_PLAYING:
        m_nRadioStatus = RADIO_STOPPING;
        break;
    }

    m_StationTrackingList[m_RequestedSettings.StationID].GameTimeWhenStartedMs = -1;
}

void CAERadioTrackManager::StartRadio(tVehicleAudioSettings *pSettings)
{
    Int8 TrackIndex = 0, LastMonth;
    Int32 GameClockDaysPassed, GameClockHoursPassed;
    UInt32 CurrentTimeMs;

    if (pSettings->RadioType == AE_RADIO_ES)
        StartRadio(RS_POLICE_BAND, pSettings->BassSetting, pSettings->BassFactor, false);
    else if (pSettings->RadioType == AE_RADIO)
    {
        // Auto-retune: back in a vehicle within a minute of leaving the last one (and within 5 game hours), the radio
        // goes back to that vehicle's station instead of this one's
        CurrentTimeMs = CTimer::GetTimeInMilliseconds();
        if (m_bUseRadioAutoRetune && m_nLastVehicleStationID >= 0 &&
            m_nLastVehicleStationID != pSettings->RadioStation && m_nLastVehicleStationID != RS_POLICE_BAND &&
            m_nLastVehicleStationID != RS_OFF &&
            CurrentTimeMs <= m_nLastVehicleExitTimeMs + RADIO_AUTO_RETUNE_WINDOW_MS)
        {
            if (m_nLastVehicleExitGameClockHours >= 0 && m_nLastVehicleExitGameClockDays >= 0)
            {
                GameClockDaysPassed = CClock::GetGameClockDays() - m_nLastVehicleExitGameClockDays;
                if (GameClockDaysPassed < 0)
                {
                    LastMonth = CClock::GetGameClockMonths() - 1;
                    if (LastMonth < 0)
                        LastMonth += 12;
                    GameClockDaysPassed += CClock::daysInMonth[LastMonth];
                }
                GameClockHoursPassed =
                    CClock::GetGameClockHours() + GameClockDaysPassed * 24 - m_nLastVehicleExitGameClockHours;
                if (GameClockHoursPassed <= RADIO_TRACKING_MAX_GAME_HOURS)
                {
                    AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_RADIO_RETUNE_START, 0.0f, 1.0f);
                    StartRadio(m_nLastVehicleStationID, pSettings->BassSetting, pSettings->BassFactor, false);
                    return;
                }
            }
        }
        StartRadio(pSettings->RadioStation, pSettings->BassSetting, pSettings->BassFactor, false);
    }
}

void CAERadioTrackManager::StopRadio(tVehicleAudioSettings *pSettings, Bool8 bForceStop)
{
    int i;

    switch (m_nRadioStatus)
    {
    case RADIO_STARTING:
    case RADIO_WAITING_TO_PLAY:
    case RADIO_PLAYING:
        // in a pause the radio plays on unless forced to stop
        if ((CTimer::m_UserPause || CTimer::m_CodePause) && !bForceStop)
        {
        }
        else
            m_nRadioStatus = RADIO_STOPPING;

        // Remember where the station was (time, track and its place in it) so that TrackRadioStation can carry on
        // as if it had played on meanwhile

        for (i = 0; i < 3; i++)
        {
            m_StationTrackingList[m_ActiveSettings.StationID].TrackingPeriodsMs[i] = 0;
            m_StationTrackingList[m_ActiveSettings.StationID].OldPlayTimeMs = -1;
            m_StationTrackingList[m_ActiveSettings.StationID].OldTrackIDs[i] = -1;
            m_StationTrackingList[m_ActiveSettings.StationID].OldTrackTypes[i] = RADIO_TRACK_TYPE_NONE;
        }

        m_StationTrackingList[m_ActiveSettings.StationID].GameTimeWhenStoppedMs = CTimer::GetTimeInMilliseconds();
        m_StationTrackingList[m_ActiveSettings.StationID].GameClockDaysWhenStopped = CClock::GetGameClockDays();
        m_StationTrackingList[m_ActiveSettings.StationID].GameClockHoursWhenStopped = CClock::GetGameClockHours();

        if (m_StationTrackingList[m_ActiveSettings.StationID].GameTimeWhenStartedMs >= 0 &&
            m_ActiveSettings.StationID != RS_POLICE_BAND && m_ActiveSettings.StationID != RS_OFF)
        {
            m_nStationListenTimes[m_ActiveSettings.StationID] +=
                CTimer::GetCurrentTimeInPauseMode() -
                m_StationTrackingList[m_ActiveSettings.StationID].GameTimeWhenStartedMs;
        }

        if (m_ActiveSettings.StationID == RS_OFF)
        {
            m_StationTrackingList[m_ActiveSettings.StationID].TrackingPeriodsMs[0] = 0;
        }
        else
        {
            m_StationTrackingList[m_ActiveSettings.StationID].TrackingPeriodsMs[0] =
                m_ActiveSettings.TrackLengthMs - 100 - m_ActiveSettings.PlayTime;

            switch (m_ActiveSettings.PlayingTrackType)
            {
            case RADIO_TRACK_TYPE_IDENT:
            case RADIO_TRACK_TYPE_ADVERT:
            case RADIO_TRACK_TYPE_DJ:
            case RADIO_TRACK_TYPE_OUTRO:
                m_StationTrackingList[m_ActiveSettings.StationID].OldPlayTimeMs = m_ActiveSettings.PlayTime;
                m_StationTrackingList[m_ActiveSettings.StationID].OldTrackIDs[0] = m_ActiveSettings.PlayingTrackID;
                m_StationTrackingList[m_ActiveSettings.StationID].OldTrackTypes[0] = m_ActiveSettings.PlayingTrackType;
                break;
            case RADIO_TRACK_TYPE_INTRO:
                if (m_ActiveSettings.StationID == RS_TALK)
                    m_StationTrackingList[m_ActiveSettings.StationID].TrackingPeriodsMs[1] =
                        gnTalkRadioShowLengthsMs[m_ActiveSettings.MusicTrackIndices[0]];
                else
                    m_StationTrackingList[m_ActiveSettings.StationID].TrackingPeriodsMs[1] = 150000;
                m_StationTrackingList[m_ActiveSettings.StationID].TrackingPeriodsMs[2] = 5000;
                m_StationTrackingList[m_ActiveSettings.StationID].OldPlayTimeMs = m_ActiveSettings.PlayTime;
                if (m_ActiveSettings.TrackIDs[0] == m_ActiveSettings.PlayingTrackID)
                {
                    for (i = 0; i < 3; i++)
                    {
                        m_StationTrackingList[m_ActiveSettings.StationID].OldTrackIDs[i] = m_ActiveSettings.TrackIDs[i];
                        m_StationTrackingList[m_ActiveSettings.StationID].OldTrackTypes[i] =
                            m_ActiveSettings.TrackTypes[i];
                    }
                }
                else
                {
                    m_StationTrackingList[m_ActiveSettings.StationID].OldTrackIDs[0] = m_ActiveSettings.PlayingTrackID;
                    m_StationTrackingList[m_ActiveSettings.StationID].OldTrackTypes[0] =
                        m_ActiveSettings.PlayingTrackType;
                    for (i = 1; i < 3; i++)
                    {
                        m_StationTrackingList[m_ActiveSettings.StationID].OldTrackIDs[i] =
                            m_ActiveSettings.TrackIDs[i - 1];
                        m_StationTrackingList[m_ActiveSettings.StationID].OldTrackTypes[i] =
                            m_ActiveSettings.TrackTypes[i - 1];
                    }
                }
                break;
            case RADIO_TRACK_TYPE_MUSIC:
            case RADIO_TRACK_TYPE_USER:
                m_StationTrackingList[m_ActiveSettings.StationID].TrackingPeriodsMs[1] = 5000;
                m_StationTrackingList[m_ActiveSettings.StationID].OldPlayTimeMs = m_ActiveSettings.PlayTime;
                if (m_ActiveSettings.TrackIDs[0] == m_ActiveSettings.PlayingTrackID)
                {
                    for (i = 0; i < 2; i++)
                    {
                        m_StationTrackingList[m_ActiveSettings.StationID].OldTrackIDs[i] = m_ActiveSettings.TrackIDs[i];
                        m_StationTrackingList[m_ActiveSettings.StationID].OldTrackTypes[i] =
                            m_ActiveSettings.TrackTypes[i];
                    }
                }
                else
                {
                    m_StationTrackingList[m_ActiveSettings.StationID].OldTrackIDs[0] = m_ActiveSettings.PlayingTrackID;
                    m_StationTrackingList[m_ActiveSettings.StationID].OldTrackTypes[0] =
                        m_ActiveSettings.PlayingTrackType;
                    m_StationTrackingList[m_ActiveSettings.StationID].OldTrackIDs[1] = m_ActiveSettings.TrackIDs[0];
                    m_StationTrackingList[m_ActiveSettings.StationID].OldTrackTypes[1] = m_ActiveSettings.TrackTypes[0];
                }
                break;
            }
        }
        break;
    }

    m_bStationChangePending = false;
    m_bPlayRadioDuringPause = false;

    if ((CTimer::m_UserPause || CTimer::m_CodePause) && !bForceStop)
    {
        m_nRetuneStationID = -1;
        m_nRetuneTimeMs = 0;
    }

    if (pSettings)
    {
        m_nRetunesPending = 0;
        m_nPreviousRetunesPending = 0;
        m_nScriptRetuneStationID = -1;
        m_bDisplayNewStationName = false;
        m_bRetuneStartedThisFrame = false;
        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_RADIO_RETUNE_STOP, 0.0f, 1.0f);

        if (m_ActiveSettings.StationID == -1)
            m_ActiveSettings.StationID = RS_OFF;

        pSettings->RadioStation = m_ActiveSettings.StationID;
        pSettings->BassSetting = m_ActiveSettings.BassSetting;

        if (IsRadioOn())
        {
            m_nLastVehicleExitTimeMs = CTimer::GetTimeInMilliseconds();
            m_nLastVehicleExitGameClockDays = CClock::GetGameClockDays();
            m_nLastVehicleExitGameClockHours = CClock::GetGameClockHours();
            m_nLastVehicleStationID = m_ActiveSettings.StationID;
        }

        if (m_ActiveSettings.StationID == RS_POLICE_BAND)
            m_ActiveSettings.StationID = CAEAudioUtility::GetRandomNumberInRange(RS_CLASSIC_HIP_HOP, RS_OFF);
    }
    else if (bForceStop)
    {
        m_nRetunesPending = 0;
        m_nPreviousRetunesPending = 0;
        m_bRetuneStartedThisFrame = false;
    }
}

void CAERadioTrackManager::RetuneRadio(Int8 Station)
{
    if (Station == RS_MP3)
        Station = RS_OFF;

    if (CTimer::m_UserPause || CTimer::m_CodePause)
    {
        m_nRetuneStationID = Station;
        m_nRetuneTimeMs = CTimer::GetCurrentTimeInPauseMode();
    }
    else
        m_nScriptRetuneStationID = Station;
}

void CAERadioTrackManager::SetRadioAutoRetuneOnOff(Bool8 On)
{
    m_bUseRadioAutoRetune = On;
}

void CAERadioTrackManager::SetBassEnhanceOnOff(Bool8 On)
{
    m_bUseBassEnhance = On;

    if (m_nRadioStatus == RADIO_PLAYING)
        SetBassSetting(m_ActiveSettings.BassSetting, m_ActiveSettings.BassFactor);
}

void CAERadioTrackManager::SetBassSetting(Int8 Setting, float BassFactor)
{
    m_RequestedSettings.BassSetting = Setting;
    m_ActiveSettings.BassSetting = Setting;
    m_RequestedSettings.BassFactor = BassFactor;
    m_ActiveSettings.BassFactor = BassFactor;

    if (m_bUseBassEnhance)
        AEAudioHardware.SetBassSetting(Setting, BassFactor);
    else
        AEAudioHardware.SetBassSetting(BASS_EQ_NORMAL, BassFactor);
}

void CAERadioTrackManager::InitialiseRadioStationID(Int8 Station)
{
    m_RequestedSettings.StationID = Station;
    m_ActiveSettings.StationID = Station;
}

Bool8 CAERadioTrackManager::IsRadioOn()
{
    if (m_nRadioStatus == RADIO_STOPPED && !m_bStationChangePending && m_nRetunesPending == 0 &&
        m_nPreviousRetunesPending == 0)
        return false;
    return true;
}

Bool8 CAERadioTrackManager::HasRadioRetuneJustStarted()
{
    return m_bRetuneStartedThisFrame;
}

GxtChar *CAERadioTrackManager::GetRadioStationName(Int8 Station)
{
    char KeyName[8];

    if (Station > RS_POLICE_BAND)
    {
        GetRadioStationNameKey(Station, KeyName);
        return TheText.Get(KeyName);
    }
    return NULL;
}

void CAERadioTrackManager::GetRadioStationNameKey(Int8 Station, char *KeyName)
{
    if (Station == RS_OFF)
        strcpy(KeyName, "FEA_NON");
    else if (Station == RS_MP3)
        strcpy(KeyName, "FEA_MP3");
    else
        sprintf(KeyName, "FEA_R%d", Station - 1);
}

Int32 *CAERadioTrackManager::GetRadioStationListenTimes()
{
    return m_nStationListenTimes;
}

void CAERadioTrackManager::DisplayRadioStationName()
{
    int CurrentStationID;
    GxtChar *pStationName;

    if (!CTimer::m_UserPause && !CTimer::m_CodePause && !TheCamera.m_WideScreenOn && FindPlayerVehicle(-1, false) &&
        FindPlayerVehicle(-1, false)->GetVehicleType() != VEHICLE_TYPE_BMX &&
        FindPlayerVehicle(-1, false)->GetVehicleType() != VEHICLE_TYPE_TRAIN)
    {
        if (m_bDisplayNewStationName && IsVehicleRadioActive())
        {
            m_nStationNameDisplayEndTimeMs = CTimer::GetTimeInMilliseconds() + RADIO_STATION_NAME_DISPLAY_MS;
            m_bDisplayNewStationName = false;
        }

        if (CTimer::GetTimeInMilliseconds() < m_nStationNameDisplayEndTimeMs)
        {
            // the station the pending retunes land on, wrapping round past RS_OFF and skipping the MP3 player
            CurrentStationID = m_RequestedSettings.StationID + m_nRetunesPending;
            if (CurrentStationID == RS_MP3)
                CurrentStationID += m_nRetunesPending;
            if (CurrentStationID != RS_POLICE_BAND)
            {
                if (CurrentStationID <= 0)
                    CurrentStationID += RS_OFF;
                else if (CurrentStationID > RS_OFF)
                    CurrentStationID -= RS_OFF;
                pStationName = GetRadioStationName(CurrentStationID);
                CFont::SetFontStyle(FO_FONT_STYLE_SPACEAGE);
                CFont::SetJustify(false);
                CFont::SetBackground(false, false);
                CFont::SetWrapx(RsGlobal.screenWidth);
                CFont::SetScale(SCALE_HUD_Y(0.9f));
                CFont::SetProportional(true);
                CFont::SetOrientation(FO_LEFT);
                CFont::SetRightJustifyWrap(0.0f);
                CFont::SetEdge(1);
                CFont::SetDropColor(CRGBA(0, 0, 0, 255));
                if (m_nRetunesPending || m_nPreviousRetunesPending)
                    CFont::SetColor(HudColour.GetRGBA(HUD_COLOUR_GREY));
                else
                    CFont::SetColor(HudColour.GetRGBA(HUD_COLOUR_YELLOW));
                CFont::PrintString(
                    IsWideAspect() ? 100.0f : 0.0f,
                    CMaths::Min(HUD_BOTTOM_Y(20.0f),
                                RsGlobal.screenHeight - RsGlobal.screenHeight * 0.0f - CFont::GetHeight(false)),
                    pStationName);
                CFont::RenderFontBuffer();
            }
        }
    }
}

Int8 CAERadioTrackManager::GetCurrentRadioStationID()
{
    if (m_ActiveSettings.StationID == -1)
        return RS_OFF;
    return m_ActiveSettings.StationID;
}

void CAERadioTrackManager::PlayRadioAnnouncement(UInt32 AnnouncementID)
{
}

void CAERadioTrackManager::StartTrackPlayback()
{
    AEAudioHardware.SetChannelFlags(m_nHardwareClientHandle, RADIO_STREAM_FULL, 0x37);
    AEAudioHardware.StartTrackPlayback();
    UpdateRadioVolumes();
}

void CAERadioTrackManager::UpdateRadioVolumes()
{
    Bool8 bDialogueActive = FALSE, bInvertBass = TRUE;
    float fRadioVolume = RADIO_VOLUME_DB, fBassVolume;
    CVector *pvMissionAudioPosition, vRelativeMissionAudioPosition;

    if ((CTimer::m_UserPause || CTimer::m_CodePause) && m_bPlayRadioDuringPause)
        fRadioVolume = RADIO_VOLUME_DB;
    else
    {
        if (CTimer::GetIsSlowMotionActive())
            fRadioVolume = AE_VOLUME_SILENT_DB;
        else if (TheCamera.m_WideScreenOn)
            fRadioVolume = RADIO_WIDESCREEN_VOLUME_DB;
        else if (AEAudioHardware.GetEffectsMasterScalingFactor() > 0.0f &&
                 AEAudioHardware.GetMusicMasterScalingFactor() > 0.0f)
        {
            // Duck the radio under forced-audible speech and under mission audio that plays within 15 m of the
            // camera (or with no position); release the ducking over 50 updates once it stops
            if (CAEPedSpeechAudioEntity::s_bForceAudible)
                bDialogueActive = TRUE;
            else
            {
                for (int i = 0; i < 2; i++)
                {
                    if (!AudioEngine.IsMissionAudioSampleFinished(i) &&
                        AudioEngine.GetMissionAudioEvent(i) != 0xffff)  // 0xffff: none loaded
                    {
                        pvMissionAudioPosition = AudioEngine.GetMissionAudioPosition(i);
                        if (!pvMissionAudioPosition)
                        {
                            bDialogueActive = TRUE;
                            break;
                        }
                        CAEAudioEnvironment::GetPositionRelativeToCamera(&vRelativeMissionAudioPosition,
                                                                         pvMissionAudioPosition);
                        if (vRelativeMissionAudioPosition.Magnitude() <= RADIO_DUCKING_MISSION_AUDIO_RANGE)
                        {
                            bDialogueActive = TRUE;
                            break;
                        }
                    }
                }
            }

            if (bDialogueActive)
            {
                m_fDialogueRadioDuckingVolume =
                    CMaths::Min(20.0f * CMaths::Log10(AEAudioHardware.GetEffectsMasterScalingFactor() /
                                                      AEAudioHardware.GetMusicMasterScalingFactor()) -
                                    9.0f,
                                0.0f);
                m_fDialogueRadioDuckingReleaseStep = m_fDialogueRadioDuckingVolume / RADIO_DUCKING_RELEASE_UPDATES;
                fRadioVolume = m_fDialogueRadioDuckingVolume + RADIO_VOLUME_DB;
            }
            else if (m_fDialogueRadioDuckingVolume < 0.0f)
            {
                m_fDialogueRadioDuckingVolume =
                    CMaths::Min(m_fDialogueRadioDuckingVolume + m_fDialogueRadioDuckingReleaseStep, 0.0f);
                fRadioVolume = m_fDialogueRadioDuckingVolume + RADIO_VOLUME_DB;
            }
        }

        if (AudioEngine.IsAmbienceRadioActive())
            fRadioVolume += RADIO_AMBIENCE_VOLUME_OFFSET_DB;
    }

    if (m_bUseBassEnhance)
    {
        switch (m_ActiveSettings.BassSetting)
        {
        case BASS_BOOST:
            fRadioVolume += -2.0f;
            break;
        case BASS_CUT:
            fRadioVolume += 1.5f;
            break;
        }
    }

    // fBassVolume and bInvertBass are left over from a bass channel this build doesn't have: the DWARF has fBassVolume
    // hold the final volume here and nothing reads either
    fBassVolume = fRadioVolume;
    AEAudioHardware.SetChannelVolume(m_nHardwareClientHandle, RADIO_STREAM_FULL, fRadioVolume, false);
}

void CAERadioTrackManager::CheckForMissionStatsChanges()
{
    Int8 LastMonth;
    Int32 GameClockDaysPassed, GameClockHoursPassed;

    // A special DJ banter (a bridge opening, news of a mission) stays pending for its timeout in game hours after the
    // stat changed
    if (m_nSpecialDJBanterPending != DJ_BANTER_TYPE_NONE)
    {
        GameClockDaysPassed = CClock::GetGameClockDays() - m_nStatsLastHitGameClockDays;
        if (GameClockDaysPassed < 0)
        {
            LastMonth = CClock::GetGameClockMonths() - 1;
            if (LastMonth < 0)
                LastMonth += 12;
            GameClockDaysPassed += CClock::daysInMonth[LastMonth];
        }
        GameClockHoursPassed = CClock::GetGameClockHours() + GameClockDaysPassed * 24 - m_nStatsLastHitGameClockHours;
        if (GameClockHoursPassed >= m_nStatsLastHitTimeOutHours)
            m_nSpecialDJBanterPending = DJ_BANTER_TYPE_NONE;
    }

    if (CStats::GetStatValue(CITIES_PASSED) > m_nStatsCitiesPassed)
    {
        m_nStatsCitiesPassed = CStats::GetStatValue(CITIES_PASSED);
        if (m_nStatsCitiesPassed == 1 || m_nStatsCitiesPassed == 2)
        {
            m_nStatsLastHitGameClockDays = CClock::GetGameClockDays();
            m_nStatsLastHitGameClockHours = CClock::GetGameClockHours();
            m_nStatsLastHitTimeOutHours = DJ_BANTER_BRIDGE_OPEN_TIMEOUT_HOURS;
            m_nSpecialDJBanterPending = DJ_BANTER_TYPE_BRIDGE_OPEN;
            m_nSpecialDJBanterIndex = m_nStatsCitiesPassed - 1;
        }
    }

    if (CStats::GetStatValue(PASSED_CASINO3) > m_nStatsPassedCasino3)
    {
        m_nStatsPassedCasino3 = CStats::GetStatValue(PASSED_CASINO3);
        if (m_nStatsPassedCasino3 == 1)
        {
            m_nStatsLastHitGameClockDays = CClock::GetGameClockDays();
            m_nStatsLastHitGameClockHours = CClock::GetGameClockHours();
            m_nStatsLastHitTimeOutHours = DJ_BANTER_NEWS_TIMEOUT_HOURS;
            m_nSpecialDJBanterPending = DJ_BANTER_TYPE_NEWS;
            m_nSpecialDJBanterIndex = SPECIFIC_DJ_BANTER_PASSED_CASINO3;
        }
    }

    if (CStats::GetStatValue(PASSED_CASINO6) > m_nStatsPassedCasino6)
    {
        m_nStatsPassedCasino6 = CStats::GetStatValue(PASSED_CASINO6);
        if (m_nStatsPassedCasino6 == 1)
        {
            m_nStatsLastHitGameClockDays = CClock::GetGameClockDays();
            m_nStatsLastHitGameClockHours = CClock::GetGameClockHours();
            m_nStatsLastHitTimeOutHours = DJ_BANTER_NEWS_TIMEOUT_HOURS;
            m_nSpecialDJBanterPending = DJ_BANTER_TYPE_NEWS;
            m_nSpecialDJBanterIndex = SPECIFIC_DJ_BANTER_PASSED_CASINO6;
        }
    }

    if (CStats::GetStatValue(PASSED_CASINO10) > m_nStatsPassedCasino10)
    {
        m_nStatsPassedCasino10 = CStats::GetStatValue(PASSED_CASINO10);
        if (m_nStatsPassedCasino10 == 1)
        {
            m_nStatsLastHitGameClockDays = CClock::GetGameClockDays();
            m_nStatsLastHitGameClockHours = CClock::GetGameClockHours();
            m_nStatsLastHitTimeOutHours = DJ_BANTER_NEWS_TIMEOUT_HOURS;
            m_nSpecialDJBanterPending = DJ_BANTER_TYPE_NEWS;
            m_nSpecialDJBanterIndex = SPECIFIC_DJ_BANTER_PASSED_CASINO10;
        }
    }

    if (CStats::GetStatValue(PASSED_CAT1) > m_nStatsPassedCat1)
    {
        m_nStatsPassedCat1 = CStats::GetStatValue(PASSED_CAT1);
        if (m_nStatsPassedCat1 == 1)
        {
            m_nStatsLastHitGameClockDays = CClock::GetGameClockDays();
            m_nStatsLastHitGameClockHours = CClock::GetGameClockHours();
            m_nStatsLastHitTimeOutHours = DJ_BANTER_NEWS_TIMEOUT_HOURS;
            m_nSpecialDJBanterPending = DJ_BANTER_TYPE_NEWS;
            m_nSpecialDJBanterIndex = SPECIFIC_DJ_BANTER_PASSED_CAT1;
        }
    }

    if (CStats::GetStatValue(PASSED_DESERT1) > m_nStatsPassedDesert1)
    {
        m_nStatsPassedDesert1 = CStats::GetStatValue(PASSED_DESERT1);
        if (m_nStatsPassedDesert1 == 1)
        {
            m_nStatsLastHitGameClockDays = CClock::GetGameClockDays();
            m_nStatsLastHitGameClockHours = CClock::GetGameClockHours();
            m_nStatsLastHitTimeOutHours = DJ_BANTER_NEWS_TIMEOUT_HOURS;
            m_nSpecialDJBanterPending = DJ_BANTER_TYPE_NEWS;
            m_nSpecialDJBanterIndex = SPECIFIC_DJ_BANTER_PASSED_DESERT1;
        }
    }

    if (CStats::GetStatValue(PASSED_DESERT3) > m_nStatsPassedDesert3)
    {
        m_nStatsPassedDesert3 = CStats::GetStatValue(PASSED_DESERT3);
        if (m_nStatsPassedDesert3 == 1)
        {
            m_nStatsLastHitGameClockDays = CClock::GetGameClockDays();
            m_nStatsLastHitGameClockHours = CClock::GetGameClockHours();
            m_nStatsLastHitTimeOutHours = DJ_BANTER_NEWS_TIMEOUT_HOURS;
            m_nSpecialDJBanterPending = DJ_BANTER_TYPE_NEWS;
            m_nSpecialDJBanterIndex = SPECIFIC_DJ_BANTER_PASSED_DESERT3;
        }
    }

    if (CStats::GetStatValue(PASSED_DESERT5) > m_nStatsPassedDesert5)
    {
        m_nStatsPassedDesert5 = CStats::GetStatValue(PASSED_DESERT5);
        if (m_nStatsPassedDesert5 == 1)
        {
            m_nStatsLastHitGameClockDays = CClock::GetGameClockDays();
            m_nStatsLastHitGameClockHours = CClock::GetGameClockHours();
            m_nStatsLastHitTimeOutHours = DJ_BANTER_NEWS_TIMEOUT_HOURS;
            m_nSpecialDJBanterPending = DJ_BANTER_TYPE_NEWS;
            m_nSpecialDJBanterIndex = SPECIFIC_DJ_BANTER_PASSED_DESERT5;
        }
    }

    if (CStats::GetStatValue(PASSED_DESERT8) > m_nStatsPassedDesert8)
    {
        m_nStatsPassedDesert8 = CStats::GetStatValue(PASSED_DESERT8);
        if (m_nStatsPassedDesert8 == 1)
        {
            m_nStatsLastHitGameClockDays = CClock::GetGameClockDays();
            m_nStatsLastHitGameClockHours = CClock::GetGameClockHours();
            m_nStatsLastHitTimeOutHours = DJ_BANTER_NEWS_TIMEOUT_HOURS;
            m_nSpecialDJBanterPending = DJ_BANTER_TYPE_NEWS;
            m_nSpecialDJBanterIndex = SPECIFIC_DJ_BANTER_PASSED_DESERT8;
        }
    }

    if (CStats::GetStatValue(PASSED_DESERT10) > m_nStatsPassedDesert10)
    {
        m_nStatsPassedDesert10 = CStats::GetStatValue(PASSED_DESERT10);
        if (m_nStatsPassedDesert10 == 1)
        {
            m_nStatsLastHitGameClockDays = CClock::GetGameClockDays();
            m_nStatsLastHitGameClockHours = CClock::GetGameClockHours();
            m_nStatsLastHitTimeOutHours = DJ_BANTER_NEWS_TIMEOUT_HOURS;
            m_nSpecialDJBanterPending = DJ_BANTER_TYPE_NEWS;
            m_nSpecialDJBanterIndex = SPECIFIC_DJ_BANTER_PASSED_DESERT10;
        }
    }

    if (CStats::GetStatValue(PASSED_FARLIE3) > m_nStatsPassedFarlie3)
    {
        m_nStatsPassedFarlie3 = CStats::GetStatValue(PASSED_FARLIE3);
        if (m_nStatsPassedFarlie3 == 1)
        {
            m_nStatsLastHitGameClockDays = CClock::GetGameClockDays();
            m_nStatsLastHitGameClockHours = CClock::GetGameClockHours();
            m_nStatsLastHitTimeOutHours = DJ_BANTER_NEWS_TIMEOUT_HOURS;
            m_nSpecialDJBanterPending = DJ_BANTER_TYPE_NEWS;
            m_nSpecialDJBanterIndex = SPECIFIC_DJ_BANTER_PASSED_FARLIE3;
        }
    }

    if (CStats::GetStatValue(PASSED_LAFIN2) > m_nStatsPassedLAFin2)
    {
        m_nStatsPassedLAFin2 = CStats::GetStatValue(PASSED_LAFIN2);
        if (m_nStatsPassedLAFin2 == 1)
        {
            m_nStatsLastHitGameClockDays = CClock::GetGameClockDays();
            m_nStatsLastHitGameClockHours = CClock::GetGameClockHours();
            m_nStatsLastHitTimeOutHours = DJ_BANTER_NEWS_TIMEOUT_HOURS;
            m_nSpecialDJBanterPending = DJ_BANTER_TYPE_NEWS;
            m_nSpecialDJBanterIndex = SPECIFIC_DJ_BANTER_PASSED_LAFIN2;
        }
    }

    if (CStats::GetStatValue(PASSED_MANSION2) > m_nStatsPassedMansion2)
    {
        m_nStatsPassedMansion2 = CStats::GetStatValue(PASSED_MANSION2);
        if (m_nStatsPassedMansion2 == 1)
        {
            m_nStatsLastHitGameClockDays = CClock::GetGameClockDays();
            m_nStatsLastHitGameClockHours = CClock::GetGameClockHours();
            m_nStatsLastHitTimeOutHours = DJ_BANTER_NEWS_TIMEOUT_HOURS;
            m_nSpecialDJBanterPending = DJ_BANTER_TYPE_NEWS;
            m_nSpecialDJBanterIndex = SPECIFIC_DJ_BANTER_PASSED_MANSION2;
        }
    }

    if (CStats::GetStatValue(PASSED_RYDER2) > m_nStatsPassedRyder2)
    {
        m_nStatsPassedRyder2 = CStats::GetStatValue(PASSED_RYDER2);
        if (m_nStatsPassedRyder2 == 1)
        {
            m_nStatsLastHitGameClockDays = CClock::GetGameClockDays();
            m_nStatsLastHitGameClockHours = CClock::GetGameClockHours();
            m_nStatsLastHitTimeOutHours = DJ_BANTER_NEWS_TIMEOUT_HOURS;
            m_nSpecialDJBanterPending = DJ_BANTER_TYPE_NEWS;
            m_nSpecialDJBanterIndex = SPECIFIC_DJ_BANTER_PASSED_RYDER2;
        }
    }

    if (CStats::GetStatValue(PASSED_RIOT1) > m_nStatsPassedRiot1)
    {
        m_nStatsPassedRiot1 = CStats::GetStatValue(PASSED_RIOT1);
        if (m_nStatsPassedRiot1 == 1)
        {
            m_nStatsLastHitGameClockDays = CClock::GetGameClockDays();
            m_nStatsLastHitGameClockHours = CClock::GetGameClockHours();
            m_nStatsLastHitTimeOutHours = DJ_BANTER_NEWS_TIMEOUT_HOURS;
            m_nSpecialDJBanterPending = DJ_BANTER_TYPE_NEWS;
            m_nSpecialDJBanterIndex = SPECIFIC_DJ_BANTER_PASSED_RIOT1;
        }
    }

    if (CStats::GetStatValue(PASSED_SCRASH1) > m_nStatsPassedSCrash1)
    {
        m_nStatsPassedSCrash1 = CStats::GetStatValue(PASSED_SCRASH1);
        if (m_nStatsPassedSCrash1 == 1)
        {
            m_nStatsLastHitGameClockDays = CClock::GetGameClockDays();
            m_nStatsLastHitGameClockHours = CClock::GetGameClockHours();
            m_nStatsLastHitTimeOutHours = DJ_BANTER_NEWS_TIMEOUT_HOURS;
            m_nSpecialDJBanterPending = DJ_BANTER_TYPE_NEWS;
            m_nSpecialDJBanterIndex = SPECIFIC_DJ_BANTER_PASSED_SCRASH1;
        }
    }

    if (CStats::GetStatValue(PASSED_STRAP4) > m_nStatsPassedStrap4)
    {
        m_nStatsPassedStrap4 = CStats::GetStatValue(PASSED_STRAP4);
        if (m_nStatsPassedStrap4 == 1)
        {
            m_nStatsLastHitGameClockDays = CClock::GetGameClockDays();
            m_nStatsLastHitGameClockHours = CClock::GetGameClockHours();
            m_nStatsLastHitTimeOutHours = DJ_BANTER_NEWS_TIMEOUT_HOURS;
            m_nSpecialDJBanterPending = DJ_BANTER_TYPE_NEWS;
            m_nSpecialDJBanterIndex = SPECIFIC_DJ_BANTER_PASSED_STRAP4;
        }
    }

    if (CStats::GetStatValue(PASSED_SWEET2) > m_nStatsPassedSweet2)
    {
        m_nStatsPassedSweet2 = CStats::GetStatValue(PASSED_SWEET2);
        if (m_nStatsPassedSweet2 == 1)
        {
            m_nStatsLastHitGameClockDays = CClock::GetGameClockDays();
            m_nStatsLastHitGameClockHours = CClock::GetGameClockHours();
            m_nStatsLastHitTimeOutHours = DJ_BANTER_NEWS_TIMEOUT_HOURS;
            m_nSpecialDJBanterPending = DJ_BANTER_TYPE_NEWS;
            m_nSpecialDJBanterIndex = SPECIFIC_DJ_BANTER_PASSED_SWEET2;
        }
    }

    if (CStats::GetStatValue(PASSED_TRUTH2) > m_nStatsPassedTruth2)
    {
        m_nStatsPassedTruth2 = CStats::GetStatValue(PASSED_TRUTH2);
        if (m_nStatsPassedTruth2 == 1)
        {
            m_nStatsLastHitGameClockDays = CClock::GetGameClockDays();
            m_nStatsLastHitGameClockHours = CClock::GetGameClockHours();
            m_nStatsLastHitTimeOutHours = DJ_BANTER_NEWS_TIMEOUT_HOURS;
            m_nSpecialDJBanterPending = DJ_BANTER_TYPE_NEWS;
            m_nSpecialDJBanterIndex = SPECIFIC_DJ_BANTER_PASSED_TRUTH2;
        }
    }

    if (CStats::GetStatValue(PASSED_VCRASH2) > m_nStatsPassedVCrash2)
    {
        m_nStatsPassedVCrash2 = CStats::GetStatValue(PASSED_VCRASH2);
        if (m_nStatsPassedVCrash2 == 1)
        {
            m_nStatsLastHitGameClockDays = CClock::GetGameClockDays();
            m_nStatsLastHitGameClockHours = CClock::GetGameClockHours();
            m_nStatsLastHitTimeOutHours = DJ_BANTER_NEWS_TIMEOUT_HOURS;
            m_nSpecialDJBanterPending = DJ_BANTER_TYPE_NEWS;
            m_nSpecialDJBanterIndex = SPECIFIC_DJ_BANTER_PASSED_VCRASH2;
        }
    }

    if (CStats::GetStatValue(STARTED_BADLANDS) > m_nStatsStartedBadlands)
    {
        m_nStatsStartedBadlands = CStats::GetStatValue(STARTED_BADLANDS);
        if (m_nStatsStartedBadlands == 1)
        {
            m_nStatsLastHitGameClockDays = CClock::GetGameClockDays();
            m_nStatsLastHitGameClockHours = CClock::GetGameClockHours();
            m_nStatsLastHitTimeOutHours = DJ_BANTER_NEWS_TIMEOUT_HOURS;
            m_nSpecialDJBanterPending = DJ_BANTER_TYPE_NEWS;
            m_nSpecialDJBanterIndex = SPECIFIC_DJ_BANTER_STARTED_BADLANDS;
        }
    }

    if (CStats::GetStatValue(STARTED_CAT2) > m_nStatsStartedCat2)
    {
        m_nStatsStartedCat2 = CStats::GetStatValue(STARTED_CAT2);
        if (m_nStatsStartedCat2 == 1)
        {
            m_nStatsLastHitGameClockDays = CClock::GetGameClockDays();
            m_nStatsLastHitGameClockHours = CClock::GetGameClockHours();
            m_nStatsLastHitTimeOutHours = DJ_BANTER_NEWS_TIMEOUT_HOURS;
            m_nSpecialDJBanterPending = DJ_BANTER_TYPE_NEWS;
            m_nSpecialDJBanterIndex = SPECIFIC_DJ_BANTER_STARTED_CAT2;
        }
    }

    if (CStats::GetStatValue(STARTED_CRASH1) > m_nStatsStartedCrash1)
    {
        m_nStatsStartedCrash1 = CStats::GetStatValue(STARTED_CRASH1);
        if (m_nStatsStartedCrash1 == 1)
        {
            m_nStatsLastHitGameClockDays = CClock::GetGameClockDays();
            m_nStatsLastHitGameClockHours = CClock::GetGameClockHours();
            m_nStatsLastHitTimeOutHours = DJ_BANTER_NEWS_TIMEOUT_HOURS;
            m_nSpecialDJBanterPending = DJ_BANTER_TYPE_NEWS;
            m_nSpecialDJBanterIndex = SPECIFIC_DJ_BANTER_STARTED_CRASH1;
        }
    }
}

void CAERadioTrackManager::CheckForStationRetune()
{
    Int8 NewStationID;
    UInt32 CurrentTimeMs, PlayStartDelayTimeMs;

    if (m_ActiveSettings.StationID == RS_POLICE_BAND)
        return;

    m_bRetuneStartedThisFrame = false;

    if ((m_nRadioStatus == RADIO_STARTING || m_nRadioStatus == RADIO_WAITING_TO_PLAY ||
         m_nRadioStatus == RADIO_PLAYING || m_bStationChangePending || m_nRetunesPending || m_nPreviousRetunesPending ||
         m_ActiveSettings.StationID == RS_OFF) &&
        AudioEngine.GetCutsceneTrackStatus() == CUTSCENE_TRACK_STOPPED && IsVehicleRadioActive())
    {
        if (CAEVehicleAudioEntity::StaticGetPlayerVehicleAudioSettingsForRadio()->RadioType != AE_RADIO)
            return;

        if (m_nScriptRetuneStationID >= 0)
        {
            m_nPreviousRetunesPending = m_nRetunesPending;
            m_nRetunesPending = m_nScriptRetuneStationID - m_RequestedSettings.StationID;
            m_nScriptRetuneStationID = -1;
            m_nLastRetuneTimeMs = CTimer::GetTimeInMilliseconds();
            m_bDisplayNewStationName = true;
            m_bRetuneStartedThisFrame = true;
        }
        else if (CPad::GetPad(0)->NextStationJustUp() == true)
        {
            CWidgetHelpText::ConditionSatisfied(CWidgetHelpText::CONDITION_FLAG_RADIO_STATION);
            m_nPreviousRetunesPending = m_nRetunesPending;
            m_nRetunesPending++;
            m_nLastRetuneTimeMs = CTimer::GetTimeInMilliseconds();
            m_bDisplayNewStationName = true;
            m_bRetuneStartedThisFrame = true;
        }
        else if (CPad::GetPad(0)->LastStationJustUp() == true)
        {
            CWidgetHelpText::ConditionSatisfied(CWidgetHelpText::CONDITION_FLAG_RADIO_STATION);
            m_nPreviousRetunesPending = m_nRetunesPending;
            m_nRetunesPending--;
            m_nLastRetuneTimeMs = CTimer::GetTimeInMilliseconds();
            m_bDisplayNewStationName = true;
            m_bRetuneStartedThisFrame = true;
        }
    }

    if (m_nRetunesPending || m_nPreviousRetunesPending)
    {
        NewStationID = m_RequestedSettings.StationID + m_nRetunesPending;
        if (NewStationID < 1)
            NewStationID += RS_OFF;
        else if (NewStationID > RS_OFF)
            NewStationID -= RS_OFF;

        if (NewStationID == RS_MP3)
        {
            if (m_nRetunesPending > 0)
                NewStationID++;
            else
                NewStationID--;
        }

        if (NewStationID == RS_OFF)
        {
            StopRadio(NULL, false);
            AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_RADIO_CLICK_OFF, 0.0f, 1.0f);
            AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_RADIO_RETUNE_STOP, 0.0f, 1.0f);
            StartRadio(NewStationID, m_ActiveSettings.BassSetting, m_ActiveSettings.BassFactor, false);
            m_nRetunesPending = 0;
            m_nPreviousRetunesPending = 0;
        }
        else
        {
            if (m_ActiveSettings.StationID == RS_OFF)
            {
                AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_RADIO_CLICK_ON, 0.0f, 1.0f);
                m_ActiveSettings.StationID = -1;
            }
            else
                StopRadio(NULL, false);
            AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_RADIO_RETUNE_START, 0.0f, 1.0f);
            // the new station starts 1.5 s after the last press, and no sooner than 2 s (4 s when the camera moves
            // fast) after the last one started playing
            CurrentTimeMs = CTimer::GetTimeInMilliseconds();
            if (TheCamera.GetAverageCameraSpeed() > 0.9f)
                PlayStartDelayTimeMs = RADIO_RETUNE_MIN_PLAY_FAST_CAMERA_MS;
            else
                PlayStartDelayTimeMs = RADIO_RETUNE_MIN_PLAY_MS;
            if (CurrentTimeMs > m_nLastRetuneTimeMs + RADIO_RETUNE_DELAY_MS &&
                CurrentTimeMs > m_nLastPlayStartTimeMs + PlayStartDelayTimeMs)
            {
                StartRadio(NewStationID, m_ActiveSettings.BassSetting, m_ActiveSettings.BassFactor, false);
                m_nRetunesPending = 0;
                m_nPreviousRetunesPending = 0;
            }
        }
    }
}

void CAERadioTrackManager::CheckForStationRetuneDuringPause()
{
    if (m_ActiveSettings.StationID == RS_POLICE_BAND && IsRadioOn())
        return;

    if (m_nRetuneStationID == RS_OFF)
    {
        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_RADIO_CLICK_OFF, 0.0f, 1.0f);
        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_RADIO_RETUNE_STOP, 0.0f, 1.0f);
        StartRadio(RS_OFF, m_ActiveSettings.BassSetting, m_ActiveSettings.BassFactor, false);
        m_nRetuneStationID = -1;
    }
    else if (m_nRetuneStationID >= 0)
    {
        if (m_ActiveSettings.StationID == RS_OFF)
        {
            AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_RADIO_CLICK_ON, 0.0f, 1.0f);
            m_ActiveSettings.StationID = -1;
        }
        else
            AudioEngine.StopRadio(NULL, true);
        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_RADIO_RETUNE_START, 0.0f, 1.0f);
        if (CTimer::GetCurrentTimeInPauseMode() > m_nRetuneTimeMs + RADIO_RETUNE_PAUSE_DELAY_MS)
        {
            StartRadio(m_nRetuneStationID, m_ActiveSettings.BassSetting, m_ActiveSettings.BassFactor, false);
            m_nRetuneStationID = -1;
        }
    }
}

Bool8 CAERadioTrackManager::TrackRadioStation(Int8 Station, Bool8 bSkipTrack)
{
    int i;
    Int8 TrackIndex = 0, LastMonth;
    Int32 GameClockDaysPassed, GameClockHoursPassed;
    Int32 TotalTrackingPeriodMs = 0, CurrentTimeMs, TrackingTimeMs;

    // Pick the station up where it would be had it played on since StopRadio (at most 5 game hours ago): inside one of
    // the tracks it remembered, or else in the music that would follow them
    if (m_StationTrackingList[Station].GameClockHoursWhenStopped >= 0 &&
        m_StationTrackingList[Station].GameClockDaysWhenStopped >= 0)
    {
        GameClockDaysPassed = CClock::GetGameClockDays() - m_StationTrackingList[Station].GameClockDaysWhenStopped;
        if (GameClockDaysPassed < 0)
        {
            LastMonth = CClock::GetGameClockMonths() - 1;
            if (LastMonth < 0)
                LastMonth += 12;
            GameClockDaysPassed += CClock::daysInMonth[LastMonth];
        }
        GameClockHoursPassed = CClock::GetGameClockHours() + GameClockDaysPassed * 24 -
                               m_StationTrackingList[Station].GameClockHoursWhenStopped;
        if (GameClockHoursPassed > RADIO_TRACKING_MAX_GAME_HOURS)
            return false;
    }

    CurrentTimeMs = CTimer::GetTimeInMilliseconds();
    TrackingTimeMs = CMaths::Max((float)(CurrentTimeMs - m_StationTrackingList[Station].GameTimeWhenStoppedMs),
                                 RADIO_TRACKING_MIN_MS);
    if (bSkipTrack)
        TrackingTimeMs =
            CMaths::Max((float)TrackingTimeMs, (float)(m_StationTrackingList[Station].TrackingPeriodsMs[0] + 1));

    for (i = 0; i < 5; i++)
    {
        m_RequestedSettings.TrackIDs[i] = -1;
        m_RequestedSettings.TrackTypes[i] = RADIO_TRACK_TYPE_NONE;
        m_RequestedSettings.MusicTrackIndices[i] = -1;
    }

    for (i = 0; i < 3; i++)
    {
        TotalTrackingPeriodMs += m_StationTrackingList[Station].TrackingPeriodsMs[i];
        if (TrackingTimeMs <= TotalTrackingPeriodMs)
        {
            if (i == 0)
                m_RequestedSettings.PlayTime = m_StationTrackingList[Station].OldPlayTimeMs + TrackingTimeMs;
            else
                m_RequestedSettings.PlayTime =
                    TrackingTimeMs - (TotalTrackingPeriodMs - m_StationTrackingList[Station].TrackingPeriodsMs[i]);

            switch (m_StationTrackingList[Station].OldTrackTypes[i])
            {
            case RADIO_TRACK_TYPE_IDENT:
            case RADIO_TRACK_TYPE_ADVERT:
            case RADIO_TRACK_TYPE_DJ:
                m_RequestedSettings.TrackIDs[0] = m_StationTrackingList[Station].OldTrackIDs[i];
                m_RequestedSettings.TrackTypes[0] = m_StationTrackingList[Station].OldTrackTypes[i];
                TrackIndex = 1;
                if (Station == RS_MP3)
                    QueueUpTracksForStation(RS_MP3, &TrackIndex, RADIO_TRACK_TYPE_MUSIC, &m_RequestedSettings);
                else
                    QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_INTRO, &m_RequestedSettings);
                break;
            case RADIO_TRACK_TYPE_OUTRO:
                m_RequestedSettings.TrackIDs[0] = m_StationTrackingList[Station].OldTrackIDs[i];
                m_RequestedSettings.TrackTypes[0] = m_StationTrackingList[Station].OldTrackTypes[i];
                TrackIndex = 1;
                if (Station == RS_POLICE_BAND)
                    QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_DJ, &m_RequestedSettings);
                else
                {
                    if (CAEAudioUtility::ResolveProbability(0.5f))
                        QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_IDENT, &m_RequestedSettings);
                    if (!QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_DJ, &m_RequestedSettings))
                        QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_ADVERT, &m_RequestedSettings);
                }
                break;
            case RADIO_TRACK_TYPE_INTRO:
                for (int i2 = 0; i2 < 3; i2++)
                {
                    m_RequestedSettings.TrackIDs[i2] = m_StationTrackingList[Station].OldTrackIDs[i + i2];
                    m_RequestedSettings.TrackTypes[i2] = m_StationTrackingList[Station].OldTrackTypes[i + i2];
                }
                break;
            case RADIO_TRACK_TYPE_USER:
                for (int i2 = 0; i2 < 2; i2++)
                {
                    m_RequestedSettings.TrackIDs[i2] = m_StationTrackingList[Station].OldTrackIDs[i + i2];
                    m_RequestedSettings.TrackTypes[i2] = m_StationTrackingList[Station].OldTrackTypes[i + i2];
                }
                if (m_RequestedSettings.TrackIDs[1] == -1)
                {
                    TrackIndex = 1;
                    QueueUpTracksForStation(RS_MP3, &TrackIndex, RADIO_TRACK_TYPE_MUSIC, &m_RequestedSettings);
                }
                break;
            case RADIO_TRACK_TYPE_MUSIC:
                for (int i2 = 0; i2 < 2; i2++)
                {
                    m_RequestedSettings.TrackIDs[i2] = m_StationTrackingList[Station].OldTrackIDs[i + i2];
                    m_RequestedSettings.TrackTypes[i2] = m_StationTrackingList[Station].OldTrackTypes[i + i2];
                }
                break;
            default:
                return false;
            }
            return true;
        }
    }

    if (TrackingTimeMs <= (TotalTrackingPeriodMs + 7000))
    {
        if (Station == RS_MP3)
        {
            QueueUpTracksForStation(RS_MP3, &TrackIndex, RADIO_TRACK_TYPE_MUSIC, &m_RequestedSettings);
            QueueUpTracksForStation(RS_MP3, &TrackIndex, RADIO_TRACK_TYPE_MUSIC, &m_RequestedSettings);
        }
        else
            QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_INTRO, &m_RequestedSettings);
        m_RequestedSettings.PlayTime = CMaths::Min((float)(TrackingTimeMs - TotalTrackingPeriodMs), 5000.0f);
    }
    else if (TrackingTimeMs <= (TotalTrackingPeriodMs + 155000))
    {
        QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_MUSIC, &m_RequestedSettings);
        m_RequestedSettings.PlayTime = TrackingTimeMs - 5000 - TotalTrackingPeriodMs;
    }
    else if (TrackingTimeMs <= (TotalTrackingPeriodMs + 160000))
    {
        if (Station == RS_MP3)
        {
            QueueUpTracksForStation(RS_MP3, &TrackIndex, RADIO_TRACK_TYPE_MUSIC, &m_RequestedSettings);
            if (FrontEndMenuManager.m_PrefsPlayMode == AE_PLAY_MODE_RADIO && CAEAudioUtility::ResolveProbability(0.17f))
                QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_ADVERT, &m_RequestedSettings);
        }
        else
        {
            QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_OUTRO, &m_RequestedSettings);
            AddMusicTrackIndexToHistory(Station, m_RequestedSettings.MusicTrackIndices[0]);
            if (Station == RS_POLICE_BAND)
                QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_DJ, &m_RequestedSettings);
            else if (CAEAudioUtility::ResolveProbability(0.5f))
            {
                if (CAEAudioUtility::ResolveProbability(0.5f))
                    QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_IDENT, &m_RequestedSettings);
                QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_INTRO, &m_RequestedSettings);
            }
            else
            {
                if (CAEAudioUtility::ResolveProbability(0.5f))
                    QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_IDENT, &m_RequestedSettings);
                if (!QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_DJ, &m_RequestedSettings))
                    QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_ADVERT, &m_RequestedSettings);
            }
        }
        m_RequestedSettings.PlayTime = TrackingTimeMs - 155000 - TotalTrackingPeriodMs;
    }
    else
        return false;

    return true;
}

void CAERadioTrackManager::ChooseTracksForStation(Int8 Station)
{
    Int8 TrackIndex = 0;

    for (int i = 0; i < 5; i++)
    {
        m_RequestedSettings.TrackIDs[i] = -1;
        m_RequestedSettings.TrackTypes[i] = RADIO_TRACK_TYPE_NONE;
        m_RequestedSettings.MusicTrackIndices[i] = -1;
    }

    if (CAEAudioUtility::ResolveProbability(0.95f))
    {
        if (Station == RS_MP3)
        {
            QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_MUSIC, &m_RequestedSettings);
            QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_MUSIC, &m_RequestedSettings);
            if (FrontEndMenuManager.m_PrefsPlayMode == AE_PLAY_MODE_RADIO && CAEAudioUtility::ResolveProbability(0.17f))
                QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_ADVERT, &m_RequestedSettings);
        }
        else if (CAEAudioUtility::ResolveProbability(0.9f))
            QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_MUSIC, &m_RequestedSettings);
        else if (CAEAudioUtility::ResolveProbability(0.5f))
        {
            if (CAEAudioUtility::ResolveProbability(0.5f))
                QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_IDENT, &m_RequestedSettings);
            QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_INTRO, &m_RequestedSettings);
        }
        else
        {
            QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_OUTRO, &m_RequestedSettings);
            AddMusicTrackIndexToHistory(Station, m_RequestedSettings.MusicTrackIndices[0]);
            if (Station == RS_POLICE_BAND)
                QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_DJ, &m_RequestedSettings);
            // Both branches start with the same ResolveProbability call, which SimplifyCFG hoists above the branch
            else if (CAEAudioUtility::ResolveProbability(0.5f))
            {
                if (CAEAudioUtility::ResolveProbability(0.5f))
                    QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_IDENT, &m_RequestedSettings);
                QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_INTRO, &m_RequestedSettings);
            }
            else
            {
                if (CAEAudioUtility::ResolveProbability(0.5f))
                    QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_IDENT, &m_RequestedSettings);
                if (!QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_DJ, &m_RequestedSettings))
                    QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_ADVERT, &m_RequestedSettings);
            }
        }
    }
    else
    {
        if (Station == RS_POLICE_BAND)
            QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_DJ, &m_RequestedSettings);
        else
        {
            if (CAEAudioUtility::ResolveProbability(0.5f))
                QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_IDENT, &m_RequestedSettings);
            if (!QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_DJ, &m_RequestedSettings))
                QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_ADVERT, &m_RequestedSettings);
        }
        if (Station == RS_MP3)
            QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_MUSIC, &m_RequestedSettings);
        else
            QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_INTRO, &m_RequestedSettings);
    }
}

Bool8 CAERadioTrackManager::QueueUpTracksForStation(Int8 Station, Int8 *pTrackIndex, Int8 TrackType,
                                                    tRadioSettings *pSettings)
{
    switch (TrackType)
    {
    case RADIO_TRACK_TYPE_MUSIC:
    {
        pSettings->MusicTrackIndices[*pTrackIndex] = ChooseMusicTrackIndex(Station);
        pSettings->TrackIDs[*pTrackIndex] = gRadioMusicTracks[Station][pSettings->MusicTrackIndices[*pTrackIndex]];
        pSettings->TrackTypes[*pTrackIndex] = RADIO_TRACK_TYPE_MUSIC;
        (*pTrackIndex)++;
        pSettings->MusicTrackIndices[*pTrackIndex] = pSettings->MusicTrackIndices[*pTrackIndex - 1];
        int count = 0;
        do
        {
            pSettings->TrackIDs[*pTrackIndex] = CAEAudioUtility::GetRandomNumberInRange(
                gRadioMusicOutros[Station][pSettings->MusicTrackIndices[*pTrackIndex]][0],
                gRadioMusicOutros[Station][pSettings->MusicTrackIndices[*pTrackIndex]][1]);
            if (!IsRemovedTrack(pSettings->TrackIDs[*pTrackIndex]))
                break;
            if (++count >= 12)
            {
                pSettings->TrackIDs[*pTrackIndex] = -1;
                break;
            }
        } while (true);
        pSettings->TrackTypes[*pTrackIndex] = RADIO_TRACK_TYPE_OUTRO;
        (*pTrackIndex)++;
        break;
    }
    case RADIO_TRACK_TYPE_INTRO:
        if (Station == RS_MP3)
            return false;
        pSettings->MusicTrackIndices[*pTrackIndex] = ChooseMusicTrackIndex(Station);
        pSettings->TrackIDs[*pTrackIndex] = CAEAudioUtility::GetRandomNumberInRange(
            gRadioMusicIntros[Station][pSettings->MusicTrackIndices[*pTrackIndex]][0],
            gRadioMusicIntros[Station][pSettings->MusicTrackIndices[*pTrackIndex]][1]);
        pSettings->TrackTypes[*pTrackIndex] = RADIO_TRACK_TYPE_INTRO;
        (*pTrackIndex)++;
        pSettings->MusicTrackIndices[*pTrackIndex] = pSettings->MusicTrackIndices[*pTrackIndex - 1];
        pSettings->TrackIDs[*pTrackIndex] = gRadioMusicTracks[Station][pSettings->MusicTrackIndices[*pTrackIndex]];
        pSettings->TrackTypes[*pTrackIndex] = RADIO_TRACK_TYPE_MUSIC;
        (*pTrackIndex)++;
        pSettings->MusicTrackIndices[*pTrackIndex] = pSettings->MusicTrackIndices[*pTrackIndex - 1];
        pSettings->TrackIDs[*pTrackIndex] = CAEAudioUtility::GetRandomNumberInRange(
            gRadioMusicOutros[Station][pSettings->MusicTrackIndices[*pTrackIndex]][0],
            gRadioMusicOutros[Station][pSettings->MusicTrackIndices[*pTrackIndex]][1]);
        pSettings->TrackTypes[*pTrackIndex] = RADIO_TRACK_TYPE_OUTRO;
        (*pTrackIndex)++;
        break;
    case RADIO_TRACK_TYPE_OUTRO:
        if (Station == RS_MP3)
            return false;
        pSettings->MusicTrackIndices[*pTrackIndex] = ChooseMusicTrackIndex(Station);
        pSettings->TrackIDs[*pTrackIndex] = CAEAudioUtility::GetRandomNumberInRange(
            gRadioMusicOutros[Station][pSettings->MusicTrackIndices[*pTrackIndex]][0],
            gRadioMusicOutros[Station][pSettings->MusicTrackIndices[*pTrackIndex]][1]);
        pSettings->TrackTypes[*pTrackIndex] = RADIO_TRACK_TYPE_OUTRO;
        (*pTrackIndex)++;
        break;
    case RADIO_TRACK_TYPE_IDENT:
        if (Station == RS_MP3)
            return false;
        if ((pSettings->TrackIDs[*pTrackIndex] = ChooseIdentIndex(Station)) == -1)
            return false;
        pSettings->TrackTypes[*pTrackIndex] = RADIO_TRACK_TYPE_IDENT;
        (*pTrackIndex)++;
        break;
    case RADIO_TRACK_TYPE_ADVERT:
        pSettings->TrackIDs[*pTrackIndex] = ChooseAdvertIndex(Station);
        pSettings->TrackTypes[*pTrackIndex] = RADIO_TRACK_TYPE_ADVERT;
        (*pTrackIndex)++;
        break;
    case RADIO_TRACK_TYPE_DJ:
        if (Station == RS_MP3)
            return false;
        if ((pSettings->TrackIDs[*pTrackIndex] = ChooseDJBanterIndex(Station)) == -1)
            return false;
        pSettings->TrackTypes[*pTrackIndex] = RADIO_TRACK_TYPE_DJ;
        (*pTrackIndex)++;
        break;
    }
    return true;
}

void CAERadioTrackManager::CheckForTrackConcatenation()
{
    Int8 TrackIndex = 1;

    if (AEAudioHardware.GetActiveTrackID() == m_ActiveSettings.TrackIDs[1] && m_ActiveSettings.TrackIDs[1] >= 0)
    {
        m_ActiveSettings.PreviousTrackID = m_ActiveSettings.TrackIDs[0];
        m_ActiveSettings.PreviousTrackType = m_ActiveSettings.TrackTypes[0];
        m_ActiveSettings.PreviousMusicTrackIndex = m_ActiveSettings.MusicTrackIndices[0];
        for (int i = 0; i < 4; i++)
        {
            m_ActiveSettings.TrackIDs[i] = m_ActiveSettings.TrackIDs[i + 1];
            m_ActiveSettings.TrackTypes[i] = m_ActiveSettings.TrackTypes[i + 1];
            m_ActiveSettings.MusicTrackIndices[i] = m_ActiveSettings.MusicTrackIndices[i + 1];
        }
        m_ActiveSettings.TrackIDs[4] = -1;
        m_ActiveSettings.TrackTypes[4] = RADIO_TRACK_TYPE_NONE;
        m_ActiveSettings.MusicTrackIndices[4] = -1;

        if (m_ActiveSettings.TrackIDs[1] == -1)
        {
            if (m_ActiveSettings.StationID == RS_MP3)
            {
                if (FrontEndMenuManager.m_PrefsPlayMode == AE_PLAY_MODE_RADIO &&
                    CAEAudioUtility::ResolveProbability(0.17f))
                    QueueUpTracksForStation(RS_MP3, &TrackIndex, RADIO_TRACK_TYPE_ADVERT, &m_ActiveSettings);
                QueueUpTracksForStation(RS_MP3, &TrackIndex, RADIO_TRACK_TYPE_MUSIC, &m_ActiveSettings);
                QueueUpTracksForStation(RS_MP3, &TrackIndex, RADIO_TRACK_TYPE_MUSIC, &m_ActiveSettings);
            }
            else
            {
                if (m_ActiveSettings.TrackTypes[0] == RADIO_TRACK_TYPE_INTRO ||
                    m_ActiveSettings.TrackTypes[0] == RADIO_TRACK_TYPE_MUSIC ||
                    m_ActiveSettings.TrackTypes[0] == RADIO_TRACK_TYPE_OUTRO)
                {
                    if (m_ActiveSettings.StationID == RS_POLICE_BAND)
                        QueueUpTracksForStation(RS_POLICE_BAND, &TrackIndex, RADIO_TRACK_TYPE_DJ, &m_ActiveSettings);
                    else if (m_nTracksSinceLastAdvertOrDJList[m_ActiveSettings.StationID] > 1 ||
                             !CAEAudioUtility::ResolveProbability(0.5f))
                    {
                        if (CAEAudioUtility::ResolveProbability(0.5f))
                            QueueUpTracksForStation(m_ActiveSettings.StationID, &TrackIndex, RADIO_TRACK_TYPE_IDENT,
                                                    &m_ActiveSettings);
                        if (!QueueUpTracksForStation(m_ActiveSettings.StationID, &TrackIndex, RADIO_TRACK_TYPE_DJ,
                                                     &m_ActiveSettings))
                            QueueUpTracksForStation(m_ActiveSettings.StationID, &TrackIndex, RADIO_TRACK_TYPE_ADVERT,
                                                    &m_ActiveSettings);
                    }
                    else
                    {
                        if (CAEAudioUtility::ResolveProbability(0.5f))
                            QueueUpTracksForStation(m_ActiveSettings.StationID, &TrackIndex, RADIO_TRACK_TYPE_IDENT,
                                                    &m_ActiveSettings);
                        QueueUpTracksForStation(m_ActiveSettings.StationID, &TrackIndex, RADIO_TRACK_TYPE_INTRO,
                                                &m_ActiveSettings);
                    }
                }
                else
                    QueueUpTracksForStation(m_ActiveSettings.StationID, &TrackIndex, RADIO_TRACK_TYPE_INTRO,
                                            &m_ActiveSettings);
            }
        }

        AEAudioHardware.PlayTrack(m_ActiveSettings.TrackIDs[0], m_ActiveSettings.TrackIDs[1], 0,
                                  m_ActiveSettings.TrackFlags, m_ActiveSettings.TrackTypes[0] == RADIO_TRACK_TYPE_USER,
                                  m_ActiveSettings.TrackTypes[1] == RADIO_TRACK_TYPE_USER);
    }
}

Int8 CAERadioTrackManager::ChooseMusicTrackIndex(Int8 Station)
{
    Bool8 bDuplicateTrack;
    int DuplicateCheckCount = 0;
    Int8 i, MusicTrackIndex;

    if (Station == RS_TALK)
        return ChooseTalkRadioShow();

    do
    {
        MusicTrackIndex = CAEAudioUtility::GetRandomNumberInRange(0, gRadioNumMusicTracksPerStation[Station] - 1);
        bDuplicateTrack = FALSE;
        if (DuplicateCheckCount++ < gRadioNumMusicTracksPerStation[Station])
        {
            for (i = 0; i < MIN(20, gRadioNumMusicTracksPerStation[Station] - 2); i++)
            {
                if (MusicTrackIndex == m_nMusicTrackIndexHistory[Station][i])
                {
                    bDuplicateTrack = TRUE;
                    break;
                }
            }
        }
        if (IsRemovedTrack(gRadioMusicTracks[Station][MusicTrackIndex]))
            bDuplicateTrack = TRUE;
    } while (bDuplicateTrack);

    return MusicTrackIndex;
}

Int8 CAERadioTrackManager::ChooseTalkRadioShow()
{
    Bool8 bDuplicateTrack;
    Int8 ShowHotList[NUM_TALK_SHOWS], i, ShowIndex = 0, SelectedShow;

    for (i = 0; i < NUM_TALK_SHOWS; i++)
        ShowHotList[i] = -1;

    if (CStats::GetStatValue(PASSED_RYDER2) && !CStats::GetStatValue(PASSED_FARLIE3))
    {
        ShowHotList[ShowIndex] = TALK_SHOW_MAURICE_SHOW1;
        ShowIndex++;
    }
    else if (CStats::GetStatValue(PASSED_HEIST1))
    {
        ShowHotList[ShowIndex] = TALK_SHOW_MAURICE_SHOW2;
        ShowIndex++;
    }

    if (!CStats::GetStatValue(PASSED_SYNDICATE2))
    {
        ShowHotList[ShowIndex] = TALK_SHOW_MAURICE_PROMO1;
        ShowIndex++;
    }
    else if (CStats::GetStatValue(PASSED_SYNDICATE2) && !CStats::GetStatValue(PASSED_HEIST1))
    {
        ShowHotList[ShowIndex] = TALK_SHOW_MAURICE_PROMO2;
        ShowIndex++;
    }

    if (CStats::GetStatValue(PASSED_CAT2) && !CStats::GetStatValue(PASSED_SYNDICATE1))
    {
        ShowHotList[ShowIndex] = TALK_SHOW_ENTERTAIN_LAZ_PROMO;
        ShowIndex++;
    }

    if (CStats::GetStatValue(PASSED_SWEET2) && !CStats::GetStatValue(PASSED_LAFIN1))
    {
        ShowHotList[ShowIndex] = TALK_SHOW_ENTERTAIN_1;
        ShowIndex++;
    }
    else if (CStats::GetStatValue(PASSED_SYNDICATE1) && !CStats::GetStatValue(PASSED_CASINO4))
    {
        ShowHotList[ShowIndex] = TALK_SHOW_ENTERTAIN_2;
        ShowIndex++;
    }
    else if (CStats::GetStatValue(PASSED_CASINO4))
    {
        ShowHotList[ShowIndex] = TALK_SHOW_ENTERTAIN_3;
        ShowIndex++;
    }

    if (!CStats::GetStatValue(PASSED_CAT1))
    {
        ShowHotList[ShowIndex] = TALK_SHOW_I_SAY_U_SAY1;
        ShowIndex++;
    }
    else if (CStats::GetStatValue(PASSED_CAT1))
    {
        ShowHotList[ShowIndex] = TALK_SHOW_I_SAY_U_SAY2;
        ShowIndex++;
    }

    if (!CStats::GetStatValue(PASSED_BCRASH1))
    {
        ShowHotList[ShowIndex] = TALK_SHOW_LONELY_HEARTS1;
        ShowIndex++;
    }
    else if (CStats::GetStatValue(PASSED_BCRASH1) && !CStats::GetStatValue(PASSED_ZERO1) &&
             !CStats::GetStatValue(PASSED_DESERT1))
    {
        ShowHotList[ShowIndex] = TALK_SHOW_LONELY_HEARTS2;
        ShowIndex++;
    }
    else if (CStats::GetStatValue(PASSED_DESERT1))
    {
        ShowHotList[ShowIndex] = TALK_SHOW_LONELY_HEARTS3;
        ShowIndex++;
    }

    if (!CStats::GetStatValue(PASSED_GARAGE1))
    {
        ShowHotList[ShowIndex] = TALK_SHOW_TIGHT_END1;
        ShowIndex++;
    }
    else if (CStats::GetStatValue(PASSED_GARAGE1))
    {
        ShowHotList[ShowIndex] = TALK_SHOW_TIGHT_END2;
        ShowIndex++;
    }

    if (!CStats::GetStatValue(PASSED_BCESAR4))
    {
        ShowHotList[ShowIndex] = TALK_SHOW_TRAVELLER1;
        ShowIndex++;
    }
    else if (CStats::GetStatValue(PASSED_BCESAR4))
    {
        ShowHotList[ShowIndex] = TALK_SHOW_TRAVELLER2;
        ShowIndex++;
    }

    if (!CStats::GetStatValue(PASSED_LAFIN2))
    {
        ShowHotList[ShowIndex] = TALK_SHOW_AREA53_1;
        ShowIndex++;
    }
    else if (CStats::GetStatValue(PASSED_GARAGE2) && !CStats::GetStatValue(PASSED_DESERT4))
    {
        ShowHotList[ShowIndex] = TALK_SHOW_AREA53_2;
        ShowIndex++;
    }
    else if (CStats::GetStatValue(PASSED_DESERT12))
    {
        ShowHotList[ShowIndex] = TALK_SHOW_AREA53_3;
        ShowIndex++;
    }

    if (!CStats::GetStatValue(PASSED_SWEET2))
    {
        ShowHotList[ShowIndex] = TALK_SHOW_NEWS_1;
        ShowIndex++;
    }
    else if (CStats::GetStatValue(PASSED_SWEET2) && !CStats::GetStatValue(PASSED_STRAP3))
    {
        ShowHotList[ShowIndex] = TALK_SHOW_NEWS_2;
        ShowIndex++;
    }
    else if (CStats::GetStatValue(PASSED_STRAP3) && !CStats::GetStatValue(PASSED_LAFIN2))
    {
        ShowHotList[ShowIndex] = TALK_SHOW_NEWS_3;
        ShowIndex++;
    }
    else if (CStats::GetStatValue(PASSED_LAFIN2) && !CStats::GetStatValue(PASSED_ZERO1))
    {
        ShowHotList[ShowIndex] = TALK_SHOW_NEWS_4;
        ShowIndex++;
    }
    else if (CStats::GetStatValue(PASSED_ZERO1) && !CStats::GetStatValue(PASSED_SYNDICATE_AND_WOOZIE))
    {
        ShowHotList[ShowIndex] = TALK_SHOW_NEWS_5;
        ShowIndex++;
    }
    else if (CStats::GetStatValue(PASSED_SYNDICATE_AND_WOOZIE) && !CStats::GetStatValue(PASSED_CASINO7))
    {
        ShowHotList[ShowIndex] = TALK_SHOW_NEWS_6;
        ShowIndex++;
    }
    else if (CStats::GetStatValue(PASSED_CASINO7) && !CStats::GetStatValue(PASSED_HEIST8))
    {
        ShowHotList[ShowIndex] = TALK_SHOW_NEWS_7;
        ShowIndex++;
    }
    else if (CStats::GetStatValue(PASSED_HEIST8) && !CStats::GetStatValue(PASSED_MANSION2))
    {
        ShowHotList[ShowIndex] = TALK_SHOW_NEWS_8;
        ShowIndex++;
    }
    else if (CStats::GetStatValue(PASSED_MANSION2) && !CStats::GetStatValue(STARTED_RIOT1))
    {
        ShowHotList[ShowIndex] = TALK_SHOW_NEWS_9;
        ShowIndex++;
    }
    else if (CStats::GetStatValue(STARTED_RIOT1) && CStats::GetStatValue(CITIES_PASSED) != 4.0f)
    {
        ShowHotList[ShowIndex] = TALK_SHOW_NEWS_10;
        ShowIndex++;
    }
    else if (CStats::GetStatValue(CITIES_PASSED) == 4.0f)
    {
        ShowHotList[ShowIndex] = TALK_SHOW_NEWS_11;
        ShowIndex++;
    }

    int DuplicateCheckCount = 0;
    do
    {
        SelectedShow = ShowHotList[CAEAudioUtility::GetRandomNumberInRange(0, ShowIndex - 1)];
        bDuplicateTrack = FALSE;
        if (DuplicateCheckCount++ < gRadioNumMusicTracksPerStation[ShowIndex] && ShowIndex >= 2)
        {
            for (i = 0; i < ShowIndex - 1; i++)
            {
                if (SelectedShow == m_nMusicTrackIndexHistory[RS_TALK][i])
                {
                    bDuplicateTrack = TRUE;
                    break;
                }
            }
        }
        if (IsRemovedTrack(SelectedShow))
            bDuplicateTrack = TRUE;
    } while (bDuplicateTrack);

    return SelectedShow;
}

Int32 CAERadioTrackManager::ChooseIdentIndex(Int8 Station)
{
    Bool8 bDuplicateTrack;
    Int32 IdentIndex = -1, i;
    int DuplicateCheckCount = 0;

    if (gRadioIdents[Station][0] == NUM_AUDIO_TRACKS)
        return -1;

    do
    {
        do
        {
            IdentIndex = CAEAudioUtility::GetRandomNumberInRange(gRadioIdents[Station][0], gRadioIdents[Station][1]);
        } while (Station == RS_MODERN_HIP_HOP && IdentIndex == AUDIO_TRACK_MH_ID_MH_001 &&
                 CStats::GetStatValue(PASSED_TRUTH2) == 0.0f);

        bDuplicateTrack = FALSE;
        if (DuplicateCheckCount++ < gRadioIdents[Station][1] - gRadioIdents[Station][0] &&
            gRadioIdents[Station][1] - gRadioIdents[Station][0] >= 2)
        {
            for (i = 0; i < MIN(8, gRadioIdents[Station][1] - gRadioIdents[Station][0] - 1); i++)
            {
                if (IdentIndex == m_nIdentIndexHistory[Station][i])
                {
                    bDuplicateTrack = TRUE;
                    break;
                }
            }
        }
        if (IsRemovedTrack(IdentIndex))
            bDuplicateTrack = TRUE;
    } while (bDuplicateTrack);

    return IdentIndex;
}

Int32 CAERadioTrackManager::ChooseAdvertIndex(Int8 Station)
{
    Bool8 bDuplicateTrack;
    Int32 AdvertIndex, i;
    int DuplicateCheckCount = 0;

    do
    {
        AdvertIndex = CAEAudioUtility::GetRandomNumberInRange(gRadioAdverts[0], gRadioAdverts[1]);

        bDuplicateTrack = FALSE;
        for (i = 0; i < 23; i++)
        {
            if (AdvertIndex == gnRadioStationRestrictedAdverts[Station][i])
            {
                bDuplicateTrack = TRUE;
                break;
            }
        }

        if (!bDuplicateTrack && DuplicateCheckCount++ < 40)
        {
            for (i = 0; i < 40; i++)
            {
                if (AdvertIndex == m_nAdvertIndexHistory[Station][i])
                {
                    bDuplicateTrack = TRUE;
                    break;
                }
            }
        }
        if (IsRemovedTrack(AdvertIndex))
            bDuplicateTrack = TRUE;
    } while (bDuplicateTrack);

    return AdvertIndex;
}

Int32 CAERadioTrackManager::ChooseDJBanterIndex(Int8 Station)
{
    Bool8 bDuplicateTrack = false;
    UInt8 CurrentGameHours;
    Int32 DJBanterIndex = -1;
    int i;

    // A pending special banter (bridge closed or open, news) comes first unless it played lately
    switch (m_nSpecialDJBanterPending)
    {
    case DJ_BANTER_TYPE_BRIDGE_CLOSED:
        DJBanterIndex = gRadioDJBanterBC[Station][0];
        break;
    case DJ_BANTER_TYPE_BRIDGE_OPEN:
        if (m_nSpecialDJBanterIndex == 0 ||
            (m_nSpecialDJBanterIndex == 1 && gRadioDJBanterBO[Station][0] != gRadioDJBanterBO[Station][1]))
            DJBanterIndex = gRadioDJBanterBO[Station][m_nSpecialDJBanterIndex];
        else
            DJBanterIndex = -1;
        break;
    case DJ_BANTER_TYPE_NEWS:
        DJBanterIndex = gnRadioStationSpecificNewsLookup[Station][m_nSpecialDJBanterIndex];
        break;
    default:
        DJBanterIndex = -1;
        break;
    }

    if (DJBanterIndex == NUM_AUDIO_TRACKS)
        DJBanterIndex = -1;

    if (DJBanterIndex >= 0)
    {
        for (i = 0; i < 15; i++)
        {
            if (DJBanterIndex == m_nDJBanterIndexHistory[Station][i])
            {
                bDuplicateTrack = true;
                break;
            }
        }
    }
    if (DJBanterIndex != -1 && !bDuplicateTrack)
        return DJBanterIndex;

    if (Station == RS_POLICE_BAND)
    {
        if (CGameLogic::LaRiotsActiveHere())
            return ChooseDJBanterIndexFromList(RS_POLICE_BAND, gRadioDJBanterTN);
        return ChooseDJBanterIndexFromList(RS_POLICE_BAND, gRadioDJBanterGN);
    }

    if (!CAEAudioUtility::ResolveProbability(0.6f) || CGame::currArea != AREA_MAIN_MAP)
        return -1;

    // Then weather banter (rain, fog), banter for the time of day, and general banter
    CurrentGameHours = CClock::GetGameClockHours();

    if (CWeather::ForecastWeather(WEATHER_RAINY_COUNTRYSIDE, 3) ||
        CWeather::ForecastWeather(WEATHER_RAINY_SF, 3) == true)
    {
        if (CAEAudioUtility::ResolveProbability(0.5f))
        {
            DJBanterIndex = ChooseDJBanterIndexFromList(Station, gRadioDJBanterWR);
            if (DJBanterIndex != -1)
                return DJBanterIndex;
        }
    }
    else
    {
        // the sunny forecast is tested but nothing is done with it (no sunny banter list in this build; the
        // original has no local for it, and its calls stay)
        if (CWeather::ForecastWeather(WEATHER_EXTRASUNNY_LA, 3) ||
            CWeather::ForecastWeather(WEATHER_EXTRASUNNY_SMOG_LA, 3) ||
            CWeather::ForecastWeather(WEATHER_EXTRASUNNY_COUNTRYSIDE, 3) ||
            CWeather::ForecastWeather(WEATHER_EXTRASUNNY_SF, 3) ||
            CWeather::ForecastWeather(WEATHER_EXTRASUNNY_VEGAS, 3) ||
            CWeather::ForecastWeather(WEATHER_EXTRASUNNY_DESERT, 3))
        {
        }
        if (CWeather::ForecastWeather(WEATHER_FOGGY_SF, 3) == true && CAEAudioUtility::ResolveProbability(0.5f))
        {
            DJBanterIndex = ChooseDJBanterIndexFromList(Station, gRadioDJBanterWF);
            if (DJBanterIndex != -1)
                return DJBanterIndex;
        }
    }

    if (CurrentGameHours >= 6 && CurrentGameHours <= 8)
    {
        if (CAEAudioUtility::ResolveProbability(0.3f))
        {
            DJBanterIndex = ChooseDJBanterIndexFromList(Station, gRadioDJBanterTM);
            if (DJBanterIndex != -1)
                return DJBanterIndex;
        }
    }
    else if (CurrentGameHours >= 18 && CurrentGameHours <= 20)
    {
        if (CAEAudioUtility::ResolveProbability(0.3f))
        {
            DJBanterIndex = ChooseDJBanterIndexFromList(Station, gRadioDJBanterTE);
            if (DJBanterIndex != -1)
                return DJBanterIndex;
        }
    }
    else if (CurrentGameHours < 3 || CurrentGameHours >= 22)
    {
        if (CAEAudioUtility::ResolveProbability(0.3f))
        {
            DJBanterIndex = ChooseDJBanterIndexFromList(Station, gRadioDJBanterTN);
            if (DJBanterIndex != -1)
                return DJBanterIndex;
        }
    }

    return ChooseDJBanterIndexFromList(Station, gRadioDJBanterGN);
}

Int32 CAERadioTrackManager::ChooseDJBanterIndexFromList(Int8 Station, int (*DJBanterList)[2])
{
    Bool8 bDuplicateTrack = TRUE;
    Int32 DJBanterIndex = -1, DJBanterOffsetIndex = 0, DJBanterStartOffset, NumDJBanterVariations, i;
    int DuplicateCheckCount = 0;

    // NUM_AUDIO_TRACKS marks a station with no banter of this kind
    if (DJBanterList[Station][0] == NUM_AUDIO_TRACKS)
        return -1;

    NumDJBanterVariations = DJBanterList[Station][1] - DJBanterList[Station][0] + 1;
    DJBanterStartOffset = CAEAudioUtility::GetRandomNumberInRange(0, NumDJBanterVariations - 1);

    for (DJBanterOffsetIndex = 0; DJBanterOffsetIndex < NumDJBanterVariations; DJBanterOffsetIndex++)
    {
        DJBanterIndex = DJBanterList[Station][0] + (DJBanterOffsetIndex + DJBanterStartOffset) % NumDJBanterVariations;
        bDuplicateTrack = FALSE;
        // the history check bounds itself by the general banter list's size, whatever list it was given
        if (DuplicateCheckCount++ < 15)
        {
            for (i = 0; i < MIN(15, gRadioDJBanterGN[Station][1] - gRadioDJBanterGN[Station][0] - 1); i++)
            {
                if (DJBanterIndex == m_nDJBanterIndexHistory[Station][i])
                {
                    bDuplicateTrack = TRUE;
                    break;
                }
            }
        }
        if (IsRemovedTrack(DJBanterIndex))
            bDuplicateTrack = TRUE;
        if (!bDuplicateTrack)
            return DJBanterIndex;
    }

    return -1;
}

void CAERadioTrackManager::AddMusicTrackIndexToHistory(Int8 Station, Int8 MusicTrackIndex)
{
    if (MusicTrackIndex >= 0 && m_nMusicTrackIndexHistory[Station][0] != MusicTrackIndex)
    {
        for (int i = 19; i > 0; i--)
            m_nMusicTrackIndexHistory[Station][i] = m_nMusicTrackIndexHistory[Station][i - 1];
        m_nMusicTrackIndexHistory[Station][0] = MusicTrackIndex;
        m_nTracksSinceLastAdvertOrDJList[Station]++;
    }
}

void CAERadioTrackManager::AddIdentIndexToHistory(Int8 Station, Int32 IdentIndex)
{
    if (m_nIdentIndexHistory[Station][0] != IdentIndex)
    {
        for (int i = 7; i > 0; i--)
            m_nIdentIndexHistory[Station][i] = m_nIdentIndexHistory[Station][i - 1];
        m_nIdentIndexHistory[Station][0] = IdentIndex;
    }
}

void CAERadioTrackManager::AddAdvertIndexToHistory(Int8 Station, Int32 AdvertIndex)
{
    if (m_nAdvertIndexHistory[Station][0] != AdvertIndex)
    {
        for (int i = 39; i > 0; i--)
            m_nAdvertIndexHistory[Station][i] = m_nAdvertIndexHistory[Station][i - 1];
        m_nAdvertIndexHistory[Station][0] = AdvertIndex;
        m_nTracksSinceLastAdvertOrDJList[Station] = 0;
    }
}

void CAERadioTrackManager::AddDJBanterIndexToHistory(Int8 Station, Int32 DJBanterIndex)
{
    if (m_nDJBanterIndexHistory[Station][0] != DJBanterIndex)
    {
        for (int i = 14; i > 0; i--)
            m_nDJBanterIndexHistory[Station][i] = m_nDJBanterIndexHistory[Station][i - 1];
        m_nDJBanterIndexHistory[Station][0] = DJBanterIndex;
        m_nTracksSinceLastAdvertOrDJList[Station] = 0;
    }
}

void CAERadioTrackManager::CheckForPause()
{
    float fFrequencyScalingFactor;
    if (CTimer::m_UserPause || CTimer::m_CodePause)
    {
        fFrequencyScalingFactor = !m_bPlayRadioDuringPause ? 0.0f : 1.0f;
        m_bPausedLastFrame = true;
    }
    else if (IsVehicleRadioActive() || AudioEngine.IsAmbienceRadioActive())
    {
        fFrequencyScalingFactor = 1.0f;
        m_bPausedLastFrame = false;
    }
    else
    {
        StopRadio(NULL, false);
        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_RADIO_RETUNE_STOP, 0.0f, 1.0f);
        m_bPausedLastFrame = false;
        return;
    }
    // the radio channel's one stream
    for (int StreamIndex = 0; StreamIndex < 1; StreamIndex++)
        AEAudioHardware.SetChannelFrequencyScalingFactor(m_nHardwareClientHandle, StreamIndex, fFrequencyScalingFactor);
}

Bool8 CAERadioTrackManager::IsVehicleRadioActive()
{
    tVehicleAudioSettings *pSettings = CAEVehicleAudioEntity::StaticGetPlayerVehicleAudioSettingsForRadio();
    if (pSettings)
    {
        if (pSettings->RadioType == AE_RADIO || pSettings->RadioType == AE_RADIO_OFF ||
            pSettings->RadioType == AE_RADIO_ES)
            return true;
    }
    return false;
}
