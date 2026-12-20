#pragma once

#include "IOPAudioRPC.h"
#include "../../OSWrapper/OS_BASE/LIB/LIBArray.h"
#include "../../OSWrapper/arch64define.h"

// Names ours, not the original's (unconfirmed): fixed track metadata and filename capacities. Macros, as the
// original's DWARF for this unit has no enum for them.
#define MAX_TRACK_BEATS 1000
#define MAX_TRACK_STREAMS 8
#define STREAM_PACK_BASENAME_SIZE 9
#define MP3_TRACK_FILENAME_SIZE 64

class CAEDataStream;
class ZIPFile;

typedef struct
{
    char BaseFilename[STREAM_PACK_BASENAME_SIZE];
    unsigned int FileLSN;
} tStreamPackFile;

typedef struct
{
    unsigned char PackFile;
    unsigned int FileOffset;
    unsigned int NumBytes;
} tTrackLookup;

typedef struct
{
    unsigned int NumBytes;
    unsigned short Frequency;
    short Headroom;
} tStream;

struct tTrackHeader
{
    tBeatInfoBeat BeatInfoList[MAX_TRACK_BEATS];
    tStream Streams[MAX_TRACK_STREAMS];
    short NumStreams;
};

class CAEMP3TrackLoader
{
    bool m_bInitialised;
    unsigned int m_numTracks;
    unsigned int m_numPacks;
    tTrackLookup *m_pTrackLookupTable;
    tStreamPackFile *m_pStreamPackTable;
    u_native headerFile;
    OSArray<ZIPFile *> zipFiles;

public:
    CAEMP3TrackLoader();
    ~CAEMP3TrackLoader();
    CAEDataStream *GetDataStream(unsigned int TrackID);
    bool Initialise();

private:
    bool LoadTrackLookupTable();
    bool LoadStreamPackTable();
};
