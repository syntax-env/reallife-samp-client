// Partial: declarations are added as decompiled units need them. The header's name is unconfirmed (the DWARF only
// has the definitions, in war_game_service.cpp and OS_AND/ANDGameService.cpp).
#pragma once

#include <jni.h>
#include "OSWrapper/OS_BASE/LIB/LIBGameService.h"

// defined in war_game_service.cpp
void WarGameServiceInit(JNIEnv *env);
void WarGameService_EnsureInitialized();
void AND_StartInvitedGame(bool fromUI);
void AND_StartQuickGame();
void AND_SetPopupView();
void AND_LeaveRoom();
void AND_UpdateMuliplayer();
void AND_InvitePLayers();
void AND_SendData(const char *peer, const unsigned char *message, unsigned int len, bool reliable);
void WarGameService_ShowSignInUI();
void WarGameService_SignOut();
bool WarGameService_GetConnectionStatus();
bool WarGameService_GameServiceExists();
void WarGameService_RefreshData(bool forceReload);
void WarGameService_ShowAchievementList();
void WarGameService_UnlockAchievement(const char *const id);
void WarGameService_IncrementAchievement(const char *const id, int numSteps);
void WarGameService_ShowLeaderboards();
void WarGameService_ShowLeaderboard(const char *const id);
void WarGameService_SubmitScore(const char *const leaderboardId, long long score);
void WarGameService_SubmitLeaderboardQuery(const char *lbName, int numResults, int startIndex, int queryID,
                                           bool showFriends, bool sortAscending);
void WarGameService_CancelLeaderboardQuery(int queryId);
void WarGameService_SaveToCloud(const unsigned char *data, int sizeInBytes);
void WarGameService_LoadFromCloud();
void WarGameService_ShowSnapshotList();
void WarGameService_LoadSnapshot();
void WarGameService_SaveSnapshot(const char *const name, const char *const description, const unsigned char *const data,
                                 int dataLength, int playedMS);
void WarGameService_LoadSnapshotCount();
void WarGameService_DeleteSnapshot(const char *const name);
void WarGameService_DeleteAllSnapshots();
void WarGameService_SaveScreenshot(const unsigned char *const screenshot, int screenshotLength);
const char *WarGameService_GetPlayerName();

// defined in OS_AND/ANDGameService.cpp
void AND_GameServiceInit();
void AND_ClearAchievementData(bool needMutex);
void AND_GameServiceShutdown();
void AND_OnSignInChange(bool isSignedIn);
void AND_OnSignInFailed();
void AND_OnAchievementsLoaded(int count, const char **ids, bool *unlockState, int *currentSteps, int *totalSteps);
void AND_OnStateConflict(unsigned char *local, int localNumBytes, unsigned char *remote, int remoteNumBytes,
                         unsigned char **result, int *resultNumBytes);
void AND_OnStateLoaded(LIB_CloudLoadResultStatus status, unsigned char *data, int numBytes);
void AND_ResolveConflict(unsigned char *latestbuffer, int latestsize, unsigned char *conflictbuffer, int conflictsize);
void AND_OnSnapshotLoading();
void AND_OnSnapshotSelected(unsigned char *data, int numBytes);
void AND_OnSnapshotCountLoaded(int count);
void AND_OnLeaderboardQuery(int queryId, int count, float *scores, const char **names);
