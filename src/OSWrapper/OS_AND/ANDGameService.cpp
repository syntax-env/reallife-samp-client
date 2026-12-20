// OSWrapper/OS_AND/ANDGameService.cpp: part of the Code/Android/OSWrapperInt.cpp unity build (see its first comment).
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include "OSWrapper/OS_BASE/LIB/LIBArray.h"
#include "OSWrapper/OS_BASE/LIB/LIBGameService.h"
#include "OSWrapper/OS_BASE/OS/OSEvent.h"
#include "OSWrapper/OS_BASE/OS/OSMutex.h"
#include "OSWrapper/OS_AND/BUILD/jnilibs/war_game_service/war_game_service.h"

// The original's (ANDGameService.cpp:8 in the DWARF, Min<int>'s parameters a and b)
template <class T>
T Min(T a, T b)
{
    return a < b ? a : b;
}

static bool s_isSignedIn;
static bool s_isPendingSignInChange;
static bool s_isPendingSignInFailed;
static bool s_isPendingAchievementsReadyNotification;
static bool s_isPendingLoadCompleteNotification;
static bool s_isPendingSnapshotLoadingNotification;
static bool s_isPendingSnapshotSelectedNotification;
static int s_snapshotCount = -1;
static LIB_CloudLoadResult s_loadedData;
static LIB_GameServiceSnapshotData s_snapshotData;
static LIB_GameServiceConflictHandler *s_conflictHandler;
OSMutex gameServiceMutex;
void *screenshotData;
int screenshotSize;
bool ScreenshotIsDone = true;

struct ANDAchievementItem
{
    char *id;
    bool unlockState;
    int currentSteps;
    int totalSteps;
};

ANDAchievementItem *achievements;
int achievementCount;

void AND_GameServiceInit()
{
    // The name is unconfirmed: see AND_BillingInit
    gameServiceMutex = OS_MutexCreate(NULL);
    s_conflictHandler = NULL;
}

void AND_ClearAchievementData(bool needMutex)
{
    if (needMutex)
        OS_MutexObtain(gameServiceMutex);
    if (achievements)
    {
        for (int i = 0; i < achievementCount; i++)
        {
            delete[] achievements[i].id;
            achievements[i].id = NULL;
        }
        delete[] achievements;
        achievements = NULL;
        achievementCount = 0;
    }
    if (needMutex)
        OS_MutexRelease(gameServiceMutex);
}

void AND_GameServiceShutdown()
{
    AND_ClearAchievementData(true);
    // the billing mutex, not gameServiceMutex (as in the original)
    OS_MutexDelete(billingMutex);
}

void AND_OnSignInChange(bool isSignedIn)
{
    OS_MutexObtain(gameServiceMutex);
    s_isSignedIn = isSignedIn;
    s_isPendingSignInChange = true;
    OS_MutexRelease(gameServiceMutex);
}

void AND_OnSignInFailed()
{
    OS_MutexObtain(gameServiceMutex);
    s_isSignedIn = false;
    s_isPendingSignInFailed = true;
    OS_MutexRelease(gameServiceMutex);
}

void LIB_GameServiceUpdate()
{
    WarGameService_EnsureInitialized();
    OS_MutexObtain(gameServiceMutex);
    if (s_isPendingSignInChange)
    {
        LIB_GameServiceChangeInfo info;
        info.changeType = s_isSignedIn ? GSCT_SignedIn : GSCT_SignedOut;
        OS_ApplicationEvent(OSET_GameServiceChange, &info);
        s_isPendingSignInChange = false;
    }
    if (s_isPendingSignInFailed)
    {
        OS_ApplicationEvent(OSET_GameServiceSignInFailed, NULL);
        s_isPendingSignInFailed = false;
    }
    if (s_isPendingAchievementsReadyNotification)
    {
        OS_ApplicationEvent(OSET_GameServiceAchievementsReady, NULL);
        s_isPendingAchievementsReadyNotification = false;
    }
    if (s_isPendingLoadCompleteNotification)
    {
        OS_ApplicationEvent(OSET_GameServiceCloudLoadReady, &s_loadedData);
        delete[] s_loadedData.data;
        s_isPendingLoadCompleteNotification = false;
    }
    if (s_isPendingSnapshotLoadingNotification)
    {
        OS_ApplicationEvent(OSET_GameServiceSnapshotLoading, NULL);
        s_isPendingSnapshotLoadingNotification = false;
    }
    if (s_isPendingSnapshotSelectedNotification)
    {
        OS_ApplicationEvent(OSET_GameServiceSnapshotSelected, &s_snapshotData);
        delete[] s_snapshotData.data;
        s_isPendingSnapshotSelectedNotification = false;
    }
    if (s_snapshotCount >= 0)
    {
        OS_ApplicationEvent(OSET_GameServiceSnapshotCountLoaded, &s_snapshotCount);
        s_snapshotCount = -1;
    }
    OS_MutexRelease(gameServiceMutex);
}

void LIB_GameServiceShowSignInUI()
{
    WarGameService_ShowSignInUI();
}

void LIB_GameServiceSignOut()
{
    WarGameService_SignOut();
    AND_ClearAchievementData(true);
}

void LIB_GameServiceTrySilentSignIn()
{
}

bool LIB_GameServiceExists()
{
    return WarGameService_GameServiceExists();
}

bool LIB_GameServiceConnectionStatus()
{
    return WarGameService_GetConnectionStatus();
}

ANDAchievementItem *AND_GameServiceGetAchievement(const char *const id)
{
    for (int i = 0; i < achievementCount; i++)
    {
        if (strcmp(id, achievements[i].id) == 0)
            return &achievements[i];
    }
    return NULL;
}

void LIB_GameServiceShowAchievementList()
{
    WarGameService_ShowAchievementList();
}

void LIB_GameServiceUnlockAchievement(const char *const id)
{
    OS_MutexObtain(gameServiceMutex);
    if (achievements)
    {
        ANDAchievementItem *achievement = AND_GameServiceGetAchievement(id);
        if (achievement)
            WarGameService_UnlockAchievement(id);
    }
    OS_MutexRelease(gameServiceMutex);
}

bool LIB_GameServiceIsAchievementUnlocked(const char *const id)
{
    bool result = false;
    OS_MutexObtain(gameServiceMutex);
    ANDAchievementItem *achievement = AND_GameServiceGetAchievement(id);
    if (achievement)
        result = achievement->unlockState;
    OS_MutexRelease(gameServiceMutex);
    return result;
}

void LIB_GameServiceIncrementAchievement(const char *const id, int numSteps)
{
    OS_MutexObtain(gameServiceMutex);
    if (achievements)
    {
        ANDAchievementItem *achievement = AND_GameServiceGetAchievement(id);
        if (achievement)
        {
            WarGameService_IncrementAchievement(id, numSteps);
            achievement->currentSteps = Min(achievement->currentSteps + numSteps, achievement->totalSteps);
            LIB_GameServiceRefreshData(false);
        }
    }
    OS_MutexRelease(gameServiceMutex);
}

int LIB_GameServiceGetAchievementCurrentSteps(const char *const id)
{
    int result = -1;
    OS_MutexObtain(gameServiceMutex);
    ANDAchievementItem *achievement = AND_GameServiceGetAchievement(id);
    if (achievement)
        result = achievement->currentSteps;
    OS_MutexRelease(gameServiceMutex);
    return result;
}

int LIB_GameServiceGetAchievementTotalSteps(const char *const id)
{
    int result = -1;
    OS_MutexObtain(gameServiceMutex);
    ANDAchievementItem *achievement = AND_GameServiceGetAchievement(id);
    if (achievement)
        result = achievement->totalSteps;
    OS_MutexRelease(gameServiceMutex);
    return result;
}

void AND_OnAchievementsLoaded(int count, const char **ids, bool *unlockState, int *currentSteps, int *totalSteps)
{
    OS_MutexObtain(gameServiceMutex);
    AND_ClearAchievementData(false);
    achievementCount = count;
    achievements = new ANDAchievementItem[count];
    for (int i = 0; i < count; i++)
    {
        achievements[i].id = new char[strlen(ids[i]) + 1];
        strcpy(achievements[i].id, ids[i]);
        achievements[i].unlockState = unlockState[i];
        achievements[i].currentSteps = currentSteps[i];
        achievements[i].totalSteps = totalSteps[i];
    }
    s_isPendingAchievementsReadyNotification = true;
    OS_MutexRelease(gameServiceMutex);
}

void LIB_GameServiceRefreshData(bool forceReload)
{
    WarGameService_RefreshData(forceReload);
}

void LIB_GameServiceShowLeaderboards()
{
    WarGameService_ShowLeaderboards();
}

void LIB_GameServiceShowLeaderboard(const char *const id)
{
    WarGameService_ShowLeaderboard(id);
}

void LIB_GameServiceSubmitScore(const char *const id, long long score)
{
    WarGameService_SubmitScore(id, score);
}

void LIB_GameServiceSaveToCloud(const unsigned char *const data, size_t sizeInBytes)
{
    WarGameService_SaveToCloud(data, sizeInBytes);
}

void LIB_GameServiceLoadFromCloud()
{
    WarGameService_LoadFromCloud();
}

void LIB_GameServiceSetConflictHandler(LIB_GameServiceConflictHandler *handler)
{
    s_conflictHandler = handler;
}

void AND_OnStateConflict(unsigned char *local, int localNumBytes, unsigned char *remote, int remoteNumBytes,
                         unsigned char **result, int *resultNumBytes)
{
    s_conflictHandler(local, localNumBytes, remote, remoteNumBytes, result, resultNumBytes);
}

void AND_OnStateLoaded(LIB_CloudLoadResultStatus status, unsigned char *data, int numBytes)
{
    if (status != CLRS_SUCCESS)
        return;
    OS_MutexObtain(gameServiceMutex);
    if (s_isPendingLoadCompleteNotification)
        delete[] s_loadedData.data;
    s_loadedData.status = CLRS_SUCCESS;
    s_loadedData.key = 0;
    s_loadedData.data = data;
    s_loadedData.dataLength = numBytes;
    s_isPendingLoadCompleteNotification = true;
    OS_MutexRelease(gameServiceMutex);
}

void AND_ResolveConflict(unsigned char *latestbuffer, int latestsize, unsigned char *conflictbuffer, int conflictsize)
{
}

void LIB_GameServiceSaveSnapshot(const char *const name, const char *const description, const unsigned char *const data,
                                 int dataLength, int playedMS)
{
    WarGameService_SaveSnapshot(name, description, data, dataLength, playedMS);
}

void LIB_GameServiceShowSnapshotList()
{
    WarGameService_ShowSnapshotList();
}

void LIB_GameServiceLoadSnapshot()
{
    WarGameService_LoadSnapshot();
}

void LIB_GameServiceLoadSnapshotCount()
{
    WarGameService_LoadSnapshotCount();
}

void LIB_GameServiceDeleteSnapshot(const char *const name)
{
    WarGameService_DeleteSnapshot(name);
}

void LIB_GameServiceDeleteAllSnapshots()
{
    WarGameService_DeleteAllSnapshots();
}

void AND_OnSnapshotLoading()
{
    s_isPendingSnapshotLoadingNotification = true;
}

void AND_OnSnapshotSelected(unsigned char *data, int numBytes)
{
    OS_MutexObtain(gameServiceMutex);
    if (s_isPendingSnapshotSelectedNotification)
        delete[] s_snapshotData.data;

    if (data)
    {
        s_snapshotData.success = true;
        s_snapshotData.data = data;
        s_snapshotData.dataLength = numBytes;
    }
    else
    {
        s_snapshotData.success = false;
        s_snapshotData.data = NULL;
        s_snapshotData.dataLength = 0;
    }
    s_isPendingSnapshotSelectedNotification = true;
    OS_MutexRelease(gameServiceMutex);
}

void AND_OnSnapshotCountLoaded(int count)
{
    OS_MutexObtain(gameServiceMutex);
    s_snapshotCount = count;
    OS_MutexRelease(gameServiceMutex);
}

OSArray<LeaderboardQuerySt *> queries;

void AND_OnLeaderboardQuery(int queryId, int count, float *scores, const char **names)
{
    OS_MutexObtain(gameServiceMutex);
    LeaderboardQuerySt *q = new LeaderboardQuerySt;
    q->queryId = queryId;
    q->count = count;
    if (count > 0)
    {
        q->scores = new float[count];
        q->names = new const char *[count];
        for (int i = 0; i < count; i++)
        {
            q->scores[i] = scores[i];
            q->names[i] = strdup(names[i]);
        }
    }
    queries.Add(q);
    OS_MutexRelease(gameServiceMutex);
}

void LIB_GameServiceCancelLeaderboardQuery(int withQueryID)
{
    WarGameService_CancelLeaderboardQuery(withQueryID);
}

void LIB_GameServiceSubmitLeaderboardQuery(const char *lbName, int numResults, int startIndex, int queryID,
                                           bool showFriends, bool sortAscending)
{
    WarGameService_SubmitLeaderboardQuery(lbName, numResults, startIndex, queryID, showFriends, sortAscending);
}

bool LIB_LeaderboardQueryFinished(int queryId, LeaderboardQuerySt *&lbQuery)
{
    bool ret = false;
    OS_MutexObtain(gameServiceMutex);
    for (int i = 0; i < queries.n(); i++)
    {
        if (queries[i]->queryId == queryId)
        {
            if (queries[i]->count > 0)
            {
                lbQuery = new LeaderboardQuerySt;
                lbQuery->count = queries[i]->count;
                lbQuery->scores = new float[queries[i]->count];
                lbQuery->names = new const char *[queries[i]->count];
                for (int lbi = 0; lbi < queries[i]->count; lbi++)
                {
                    lbQuery->scores[lbi] = queries[i]->scores[lbi];
                    lbQuery->names[lbi] = strdup(queries[i]->names[lbi]);
                }
            }
            // original bug: the query taken off the list (its scores, and the names strdup'ed into it) is never freed
            queries.Remove(i);
            ret = true;
            break;
        }
    }
    OS_MutexRelease(gameServiceMutex);
    return ret;
}

void LIB_ScreenshotSetData(const void *data, int dataLength)
{
    WarGameService_SaveScreenshot((const unsigned char *)data, dataLength);
}

bool LIB_ScreenshotIsDone()
{
    return ScreenshotIsDone;
}

void LIB_ScreenshotIsDone(bool value)
{
    ScreenshotIsDone = value;
}

const char *LIB_GameServiceGetPlayerName()
{
    return WarGameService_GetPlayerName();
}
