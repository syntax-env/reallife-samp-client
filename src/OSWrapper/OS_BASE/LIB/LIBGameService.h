// Partial: declarations are added as decompiled units need them. Types from the DWARF.
#pragma once

#include <stddef.h>

typedef enum
{
    GSCT_SignedIn,
    GSCT_SignedOut,
} LIBGameServiceChangeType;

typedef struct
{
    LIBGameServiceChangeType changeType;
} LIB_GameServiceChangeInfo;

typedef enum
{
    CLRS_ERROR = -1,
    CLRS_SUCCESS,
    CLRS_NOTFOUND,
    CLRS_CONFLICT,
} LIB_CloudLoadResultStatus;

typedef struct
{
    LIB_CloudLoadResultStatus status;
    int key;
    unsigned char *data;
    size_t dataLength;
} LIB_CloudLoadResult;

typedef struct
{
    bool success;
    unsigned char *data;
    size_t dataLength;
} LIB_GameServiceSnapshotData;

typedef void LIB_GameServiceConflictHandler(unsigned char *, int, unsigned char *, int, unsigned char **, int *);

struct LeaderboardQuerySt
{
    int queryId;
    int count;
    float *scores;
    const char **names;
    // the body is from its inlined copies (OS_AND/ANDGameService.cpp): queryId isn't set
    LeaderboardQuerySt()
    {
        count = 0;
        scores = NULL;
        names = NULL;
    }
    ~LeaderboardQuerySt();
};

// defined in OS_AND/ANDGameService.cpp
void LIB_GameServiceUpdate();
void LIB_GameServiceShowSignInUI();
void LIB_GameServiceSignOut();
void LIB_GameServiceTrySilentSignIn();
bool LIB_GameServiceExists();
bool LIB_GameServiceConnectionStatus();
void LIB_GameServiceShowAchievementList();
void LIB_GameServiceUnlockAchievement(const char *const id);
bool LIB_GameServiceIsAchievementUnlocked(const char *const id);
void LIB_GameServiceIncrementAchievement(const char *const id, int numSteps);
int LIB_GameServiceGetAchievementCurrentSteps(const char *const id);
int LIB_GameServiceGetAchievementTotalSteps(const char *const id);
void LIB_GameServiceRefreshData(bool forceReload);
void LIB_GameServiceShowLeaderboards();
void LIB_GameServiceShowLeaderboard(const char *const id);
void LIB_GameServiceSubmitScore(const char *const id, long long score);
void LIB_GameServiceSaveToCloud(const unsigned char *const data, size_t sizeInBytes);
void LIB_GameServiceLoadFromCloud();
void LIB_GameServiceSetConflictHandler(LIB_GameServiceConflictHandler *handler);
void LIB_GameServiceSaveSnapshot(const char *const name, const char *const description, const unsigned char *const data,
                                 int dataLength, int playedMS);
void LIB_GameServiceShowSnapshotList();
void LIB_GameServiceLoadSnapshot();
void LIB_GameServiceLoadSnapshotCount();
void LIB_GameServiceDeleteSnapshot(const char *const name);
void LIB_GameServiceDeleteAllSnapshots();
void LIB_GameServiceCancelLeaderboardQuery(int withQueryID);
void LIB_GameServiceSubmitLeaderboardQuery(const char *lbName, int numResults, int startIndex, int queryID,
                                           bool showFriends, bool sortAscending);
bool LIB_LeaderboardQueryFinished(int queryId, LeaderboardQuerySt *&lbQuery);
void LIB_ScreenshotSetData(const void *data, int dataLength);
bool LIB_ScreenshotIsDone();
void LIB_ScreenshotIsDone(bool value);
const char *LIB_GameServiceGetPlayerName();
