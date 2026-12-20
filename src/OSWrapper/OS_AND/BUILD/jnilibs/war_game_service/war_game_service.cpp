// OSWrapper/OS_AND/BUILD/jnilibs/war_game_service/war_game_service.cpp: part of the Code/Android/OSWrapperInt.cpp
// unity build (see its first comment). Functions sit at their original lines, padded with empty "//" lines: the
// JNI exception checks log __LINE__.
#include <android/log.h>
#include <stdlib.h>
#include <string.h>
#include <jni.h>
#include "OSWrapper/OS_BASE/LIB/LIBGameService.h"
#include "OSWrapper/OS_AND/BUILD/jnilibs/nv_thread/nv_thread.h"
#include "OSWrapper/OS_AND/BUILD/jnilibs/war_gamepad/war_gamepad.h"
#include "OSWrapper/OS_AND/BUILD/jnilibs/war_game_service/war_game_service.h"

// TODO(integration): the original's name and home of this macro are unknown (war_http.cpp has a similar one)
#define WAR_CHECK_JNI_EXCEPTION(env) \
    if ((env)->ExceptionCheck()) \
    { \
        __android_log_print(ANDROID_LOG_DEBUG, "OSWrapper", "JNI Exception (line %d):", __LINE__); \
        (env)->ExceptionDescribe(); \
    }

jobject s_warGameService;
jclass s_warGameService_class;
jmethodID s_showSignInUI;
jmethodID s_signOut;
jmethodID s_showAchievementList;
jmethodID s_getConnectionStatus;
jmethodID s_GameServiceExists;
jmethodID s_unlockAchievement;
jmethodID s_incrementAchievement;
jmethodID s_showLeaderboards;
jmethodID s_showLeaderboard;
jmethodID s_submitScore;
jmethodID s_SubmitLeaderboardQueryMethod;
jmethodID s_CancelLeaderboardQueryMethod;
jmethodID s_refreshData;
jmethodID s_warGameService_ctor;
jmethodID s_resolveState;
jmethodID s_saveToCloud;
jmethodID s_loadFromCloud;
jmethodID s_showSnapshotList;
jmethodID s_loadSnapshot;
jmethodID s_loadSnapshotCount;
jmethodID s_saveSnapshot;
jmethodID s_deleteSnapshot;
jmethodID s_deleteAllSnapshots;
jmethodID s_saveScreenshot;
jmethodID s_getPlayerName;
jmethodID s_startQuickGame;
jmethodID s_startInvitedGame;
jmethodID s_invitePlayers;
jmethodID s_sendData;
jmethodID s_leaveRoom;
jmethodID s_updateMuliplayer;
jmethodID s_setPopupView;

//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
void WarGameServiceInit(JNIEnv *env)
{
}

//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
void WarGameService_EnsureInitialized()
{
    if (s_warGameService == NULL)
    {
        JNIEnv *env = NVThreadGetCurrentJNIEnv();
        s_warGameService = env->NewObject(s_warGameService_class, s_warGameService_ctor, GetThiz());
        s_warGameService = env->NewGlobalRef(s_warGameService);
        //
        WAR_CHECK_JNI_EXCEPTION(env)
    }
}

//
void AND_StartInvitedGame(bool fromUI)
{
    WarGameService_EnsureInitialized();
    JNIEnv *env = NVThreadGetCurrentJNIEnv();
    env->CallVoidMethod(s_warGameService, s_startInvitedGame, fromUI);
    WAR_CHECK_JNI_EXCEPTION(env)
}

//
//
void AND_StartQuickGame()
{
    WarGameService_EnsureInitialized();
    JNIEnv *env = NVThreadGetCurrentJNIEnv();
    env->CallVoidMethod(s_warGameService, s_startQuickGame);
    WAR_CHECK_JNI_EXCEPTION(env)
}

void AND_SetPopupView()
{
    WarGameService_EnsureInitialized();
    JNIEnv *env = NVThreadGetCurrentJNIEnv();
    env->CallVoidMethod(s_warGameService, s_setPopupView);
    WAR_CHECK_JNI_EXCEPTION(env)
}

//
//
void AND_LeaveRoom()
{
    WarGameService_EnsureInitialized();
    JNIEnv *env = NVThreadGetCurrentJNIEnv();
    env->CallVoidMethod(s_warGameService, s_leaveRoom);
    WAR_CHECK_JNI_EXCEPTION(env)
}

void AND_UpdateMuliplayer()
{
    WarGameService_EnsureInitialized();
    JNIEnv *env = NVThreadGetCurrentJNIEnv();
    env->CallVoidMethod(s_warGameService, s_updateMuliplayer);
    WAR_CHECK_JNI_EXCEPTION(env)
}

//
//
void AND_InvitePLayers()
{
    WarGameService_EnsureInitialized();
    JNIEnv *env = NVThreadGetCurrentJNIEnv();
    env->CallVoidMethod(s_warGameService, s_invitePlayers);
    WAR_CHECK_JNI_EXCEPTION(env)
}

//
void AND_SendData(const char *peer, const unsigned char *message, unsigned int len, bool reliable)
{
    WarGameService_EnsureInitialized();
    JNIEnv *env = NVThreadGetCurrentJNIEnv();
    jstring peerId = env->NewStringUTF(peer);
    jbyteArray buffer = env->NewByteArray(len);
    env->SetByteArrayRegion(buffer, 0, len, (const jbyte *)message);
    env->CallVoidMethod(s_warGameService, s_sendData, peerId, buffer, reliable);
    env->DeleteLocalRef(peerId);
    env->DeleteLocalRef(buffer);
    //
    //
    //
    //
    //
    WAR_CHECK_JNI_EXCEPTION(env)
}

//
void WarGameService_ShowSignInUI()
{
    WarGameService_EnsureInitialized();
    JNIEnv *env = NVThreadGetCurrentJNIEnv();
    env->CallVoidMethod(s_warGameService, s_showSignInUI);
    //
    WAR_CHECK_JNI_EXCEPTION(env)
}

void WarGameService_SignOut()
{
    WarGameService_EnsureInitialized();
    JNIEnv *env = NVThreadGetCurrentJNIEnv();
    env->CallVoidMethod(s_warGameService, s_signOut);
    //
    WAR_CHECK_JNI_EXCEPTION(env)
}

bool WarGameService_GetConnectionStatus()
{
    WarGameService_EnsureInitialized();
    JNIEnv *env = NVThreadGetCurrentJNIEnv();
    jboolean isConnected = env->CallBooleanMethod(s_warGameService, s_getConnectionStatus);
    //
    //
    WAR_CHECK_JNI_EXCEPTION(env)
    return isConnected == JNI_TRUE;
}

bool WarGameService_GameServiceExists()
{
    WarGameService_EnsureInitialized();
    JNIEnv *env = NVThreadGetCurrentJNIEnv();
    jboolean isConnected = env->CallBooleanMethod(s_warGameService, s_GameServiceExists);
    //
    //
    WAR_CHECK_JNI_EXCEPTION(env)
    return isConnected == JNI_TRUE;
}

void WarGameService_RefreshData(bool forceReload)
{
    WarGameService_EnsureInitialized();
    JNIEnv *env = NVThreadGetCurrentJNIEnv();
    env->CallVoidMethod(s_warGameService, s_refreshData, forceReload);
    //
    WAR_CHECK_JNI_EXCEPTION(env)
}

//
//
//
void WarGameService_ShowAchievementList()
{
    WarGameService_EnsureInitialized();
    JNIEnv *env = NVThreadGetCurrentJNIEnv();
    env->CallVoidMethod(s_warGameService, s_showAchievementList);
    //
    WAR_CHECK_JNI_EXCEPTION(env)
}

void WarGameService_UnlockAchievement(const char *const id)
{
    WarGameService_EnsureInitialized();
    JNIEnv *env = NVThreadGetCurrentJNIEnv();
    jstring idString = env->NewStringUTF(id);
    env->CallVoidMethod(s_warGameService, s_unlockAchievement, idString);
    env->DeleteLocalRef(idString);
    //
    WAR_CHECK_JNI_EXCEPTION(env)
}

void WarGameService_IncrementAchievement(const char *const id, int numSteps)
{
    WarGameService_EnsureInitialized();
    JNIEnv *env = NVThreadGetCurrentJNIEnv();
    jstring idString = env->NewStringUTF(id);
    env->CallVoidMethod(s_warGameService, s_incrementAchievement, idString, numSteps);
    env->DeleteLocalRef(idString);
    //
    WAR_CHECK_JNI_EXCEPTION(env)
}

//
//
//
//
void WarGameService_ShowLeaderboards()
{
    WarGameService_EnsureInitialized();
    JNIEnv *env = NVThreadGetCurrentJNIEnv();
    env->CallVoidMethod(s_warGameService, s_showLeaderboards);
    //
    WAR_CHECK_JNI_EXCEPTION(env)
}

void WarGameService_ShowLeaderboard(const char *const id)
{
    WarGameService_EnsureInitialized();
    JNIEnv *env = NVThreadGetCurrentJNIEnv();
    jstring idString = env->NewStringUTF(id);
    env->CallVoidMethod(s_warGameService, s_showLeaderboard, idString);
    env->DeleteLocalRef(idString);
    //
    WAR_CHECK_JNI_EXCEPTION(env)
}

void WarGameService_SubmitScore(const char *const leaderboardId, long long score)
{
    WarGameService_EnsureInitialized();
    JNIEnv *env = NVThreadGetCurrentJNIEnv();
    jstring idString = env->NewStringUTF(leaderboardId);
    jlong newScore = score;
    env->CallVoidMethod(s_warGameService, s_submitScore, idString, newScore);
    env->DeleteLocalRef(idString);
    //
    WAR_CHECK_JNI_EXCEPTION(env)
}

//
//
// clang-format off
void WarGameService_SubmitLeaderboardQuery(const char *lbName, int numResults, int startIndex, int queryID, bool showFriends, bool sortAscending)
{
    WarGameService_EnsureInitialized();
    JNIEnv *env = NVThreadGetCurrentJNIEnv();
    jstring leaderboardName = env->NewStringUTF(lbName);
    env->CallVoidMethod(s_warGameService, s_SubmitLeaderboardQueryMethod, leaderboardName, numResults, startIndex, queryID, showFriends, sortAscending);
    env->DeleteLocalRef(leaderboardName);
//
    WAR_CHECK_JNI_EXCEPTION(env)
}
// clang-format on
void WarGameService_CancelLeaderboardQuery(int queryId)
{
    WarGameService_EnsureInitialized();
    JNIEnv *env = NVThreadGetCurrentJNIEnv();
    env->CallVoidMethod(s_warGameService, s_CancelLeaderboardQueryMethod, queryId);
    //
    WAR_CHECK_JNI_EXCEPTION(env)
}

//
//
//
void WarGameService_SaveToCloud(const unsigned char *data, int sizeInBytes)
{
    WarGameService_EnsureInitialized();
    JNIEnv *env = NVThreadGetCurrentJNIEnv();
    jbyteArray buffer = env->NewByteArray(sizeInBytes);
    env->SetByteArrayRegion(buffer, 0, sizeInBytes, (const jbyte *)data);
    env->CallVoidMethod(s_warGameService, s_saveToCloud, buffer);
    env->DeleteLocalRef(buffer);
    //
    //
    WAR_CHECK_JNI_EXCEPTION(env)
}

void WarGameService_LoadFromCloud()
{
    WarGameService_EnsureInitialized();
    JNIEnv *env = NVThreadGetCurrentJNIEnv();
    env->CallVoidMethod(s_warGameService, s_loadFromCloud);
    //
    //
    WAR_CHECK_JNI_EXCEPTION(env)
}

//
//
//
//
void WarGameService_notifySignInChange(JNIEnv *env, jobject clazz, jboolean isConnected)
{
    AND_OnSignInChange(isConnected == JNI_TRUE);
}

//
void WarGameService_notifySignInFailed(JNIEnv *env, jobject clazz)
{
    AND_OnSignInFailed();
}

void WarGameService_notifyAchievementsLoaded(JNIEnv *env, jobject clazz, jobjectArray idsArray,
                                             jbooleanArray unlockStateArray, jintArray currentStepsArray,
                                             jintArray totalStepsArray)
{
    int count = env->GetArrayLength(idsArray);
    const char **ids = new const char *[count];
    jstring *strings = new jstring[count];
    for (int i = 0; i < count; i++)
    {
        jstring s = (jstring)env->GetObjectArrayElement(idsArray, i);
        ids[i] = env->GetStringUTFChars(s, NULL);
        strings[i] = (jstring)env->NewGlobalRef(s);
        env->DeleteLocalRef(s);
    }
    jboolean *unlockState = env->GetBooleanArrayElements(unlockStateArray, NULL);
    jint *currentSteps = env->GetIntArrayElements(currentStepsArray, NULL);
    jint *totalSteps = env->GetIntArrayElements(totalStepsArray, NULL);
    AND_OnAchievementsLoaded(count, ids, (bool *)unlockState, currentSteps, totalSteps);
    env->ReleaseBooleanArrayElements(unlockStateArray, unlockState, JNI_ABORT);
    env->ReleaseIntArrayElements(currentStepsArray, currentSteps, JNI_ABORT);
    env->ReleaseIntArrayElements(totalStepsArray, totalSteps, JNI_ABORT);
    for (int i = 0; i < count; i++)
    {
        env->ReleaseStringUTFChars(strings[i], ids[i]);
        env->DeleteGlobalRef(strings[i]);
    }
    delete[] strings;
    delete[] ids;
    //
    //
    //
    //
    //
    //
    //
    WAR_CHECK_JNI_EXCEPTION(env)
}

void WarGameService_notifyStateConflict(JNIEnv *env, jobject clazz, jint key, jstring versionString,
                                        jbyteArray localData, jbyteArray remoteData)
{
    int localSize = env->GetArrayLength(localData);
    int remoteSize = env->GetArrayLength(remoteData);
    unsigned char *local = new unsigned char[localSize];
    unsigned char *remote = new unsigned char[remoteSize];
    env->GetByteArrayRegion(localData, 0, localSize, (jbyte *)local);
    env->GetByteArrayRegion(remoteData, 0, remoteSize, (jbyte *)remote);
    unsigned char *result;
    int resultSize;
    AND_OnStateConflict(local, localSize, remote, remoteSize, &result, &resultSize);
    if (resultSize)
    {
        jbyteArray buffer = env->NewByteArray(resultSize);
        env->SetByteArrayRegion(buffer, 0, resultSize, (const jbyte *)result);
        env->CallVoidMethod(s_warGameService, s_resolveState, versionString, buffer);
    }
    delete[] local;
    delete[] remote;
    free(result);
    //
    WAR_CHECK_JNI_EXCEPTION(env)
}

void WarGameService_notifyStateLoaded(JNIEnv *env, jobject clazz, jint status, jint key, jbyteArray data)
{
    int size = 0;
    unsigned char *buffer = NULL;
    if (data)
    {
        size = env->GetArrayLength(data);
        buffer = new unsigned char[size];
        env->GetByteArrayRegion(data, 0, size, (jbyte *)buffer);
    }
    AND_OnStateLoaded((LIB_CloudLoadResultStatus)status, buffer, size);
    //
    //
    //
    WAR_CHECK_JNI_EXCEPTION(env)
}

void Java_com_wardrumstudios_utils_WarGameSerice_notifyConflict(JNIEnv *env, jobject clazz, jbyteArray conflict,
                                                                jbyteArray latest)
{
    int latestsize = 0;
    int conflictsize = 0;
    unsigned char *conflictbuffer = NULL;
    unsigned char *latestbuffer = NULL;
    if (conflict)
    {
        conflictsize = env->GetArrayLength(conflict);
        // the cast is unconfirmed: the DWARF says int, and a plain int count adds a negative check
        conflictbuffer = new unsigned char[conflictsize];
        env->GetByteArrayRegion(conflict, 0, conflictsize, (jbyte *)conflictbuffer);
    }
    if (latest)
    {
        latestsize = env->GetArrayLength(latest);
        latestbuffer = new unsigned char[latestsize];
        env->GetByteArrayRegion(latest, 0, latestsize, (jbyte *)latestbuffer);
    }
    AND_ResolveConflict(latestbuffer, latestsize, conflictbuffer, conflictsize);
    WAR_CHECK_JNI_EXCEPTION(env)
}

//
//
//
void WarGameService_ShowSnapshotList()
{
    WarGameService_EnsureInitialized();
    JNIEnv *env = NVThreadGetCurrentJNIEnv();
    env->CallVoidMethod(s_warGameService, s_showSnapshotList);
    //
    WAR_CHECK_JNI_EXCEPTION(env)
}

void WarGameService_LoadSnapshot()
{
    WarGameService_EnsureInitialized();
    JNIEnv *env = NVThreadGetCurrentJNIEnv();
    env->CallVoidMethod(s_warGameService, s_loadSnapshot);
    //
    WAR_CHECK_JNI_EXCEPTION(env)
}

void WarGameService_SaveSnapshot(const char *const name, const char *const description, const unsigned char *const data,
                                 int dataLength, int playedMS)
{
    WarGameService_EnsureInitialized();
    JNIEnv *env = NVThreadGetCurrentJNIEnv();
    jstring nameString = env->NewStringUTF(name);
    jstring descriptionString = env->NewStringUTF(description);
    jbyteArray buffer = env->NewByteArray(dataLength);
    env->SetByteArrayRegion(buffer, 0, dataLength, (const jbyte *)data);
    jlong jplayedMS = playedMS;
    env->CallVoidMethod(s_warGameService, s_saveSnapshot, nameString, descriptionString, buffer, jplayedMS);
    //
    WAR_CHECK_JNI_EXCEPTION(env)
    env->DeleteLocalRef(buffer);
    env->DeleteLocalRef(nameString);
    env->DeleteLocalRef(descriptionString);
}

//
//
void WarGameService_LoadSnapshotCount()
{
    WarGameService_EnsureInitialized();
    JNIEnv *env = NVThreadGetCurrentJNIEnv();
    env->CallVoidMethod(s_warGameService, s_loadSnapshotCount);
    //
    WAR_CHECK_JNI_EXCEPTION(env)
}

void WarGameService_DeleteSnapshot(const char *const name)
{
    WarGameService_EnsureInitialized();
    JNIEnv *env = NVThreadGetCurrentJNIEnv();
    jstring nameString = env->NewStringUTF(name);
    env->CallVoidMethod(s_warGameService, s_deleteSnapshot, nameString);
    //
    WAR_CHECK_JNI_EXCEPTION(env)
    env->DeleteLocalRef(nameString);
}

//
void WarGameService_DeleteAllSnapshots()
{
    WarGameService_EnsureInitialized();
    JNIEnv *env = NVThreadGetCurrentJNIEnv();
    env->CallVoidMethod(s_warGameService, s_deleteAllSnapshots);
    //
    WAR_CHECK_JNI_EXCEPTION(env)
}

void WarGameService_notifySnapshotLoading(JNIEnv *env, jobject clazz)
{
    AND_OnSnapshotLoading();
}

void WarGameService_notifySnapshotSelected(JNIEnv *env, jobject clazz, jbyteArray data)
{
    int size = 0;
    unsigned char *buffer = NULL;
    if (data)
    {
        size = env->GetArrayLength(data);
        buffer = new unsigned char[size];
        env->GetByteArrayRegion(data, 0, size, (jbyte *)buffer);
    }
    AND_OnSnapshotSelected(buffer, size);
    //
    //
    //
    WAR_CHECK_JNI_EXCEPTION(env)
}

void WarGameService_notifySnapshotCountLoaded(JNIEnv *env, jobject clazz, jint count)
{
    AND_OnSnapshotCountLoaded(count);
    //
    //
    //
    WAR_CHECK_JNI_EXCEPTION(env)
}

void WarGameService_notifyLeaderboardQuery(JNIEnv *env, jobject clazz, jint queryId, jfloatArray scores,
                                           jobjectArray stringArray)
{
    float *myScores = env->GetFloatArrayElements(scores, NULL);
    int stringCount = env->GetArrayLength(stringArray);
    const char **names = new const char *[stringCount];
    jstring *strings = new jstring[stringCount];
    for (int i = 0; i < stringCount; i++)
    {
        jstring s = (jstring)env->GetObjectArrayElement(stringArray, i);
        names[i] = env->GetStringUTFChars(s, NULL);
        strings[i] = (jstring)env->NewGlobalRef(s);
        env->DeleteLocalRef(s);
    }
    AND_OnLeaderboardQuery(queryId, stringCount, myScores, names);
    for (int i = 0; i < stringCount; i++)
    {
        env->ReleaseStringUTFChars(strings[i], names[i]);
        env->DeleteGlobalRef(strings[i]);
    }
    delete[] strings;
    delete[] names;
    // original bug: myScores is never released (no ReleaseFloatArrayElements)
    //
    //
    //
    //
    //
    WAR_CHECK_JNI_EXCEPTION(env)
    //
    //
    //
    WAR_CHECK_JNI_EXCEPTION(env)
}

//
void WarGameService_SaveScreenshot(const unsigned char *const screenshot, int screenshotLength)
{
    WarGameService_EnsureInitialized();
    JNIEnv *env = NVThreadGetCurrentJNIEnv();
    jbyteArray ssBuffer = env->NewByteArray(screenshotLength);
    env->SetByteArrayRegion(ssBuffer, 0, screenshotLength, (const jbyte *)screenshot);
    env->CallVoidMethod(s_warGameService, s_saveScreenshot, ssBuffer);
    //
    //
    WAR_CHECK_JNI_EXCEPTION(env)
    env->DeleteLocalRef(ssBuffer);
}

//
//
//
const char *WarGameService_GetPlayerName()
{
    WarGameService_EnsureInitialized();
    JNIEnv *env = NVThreadGetCurrentJNIEnv();

    jstring returnString = (jstring)env->CallObjectMethod(s_warGameService, s_getPlayerName);

    if (!returnString)
        return "default";
    //
    const char *nameStr = env->GetStringUTFChars(returnString, NULL);

    int len = strlen(nameStr) + 1;
    char *name = (char *)malloc(len);
    strncpy(name, nameStr, len);
    env->ReleaseStringUTFChars(returnString, nameStr);
    //
    WAR_CHECK_JNI_EXCEPTION(env)
    return name;
}
