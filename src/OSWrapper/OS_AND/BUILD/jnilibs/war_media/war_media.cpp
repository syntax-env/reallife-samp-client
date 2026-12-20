// OSWrapper/OS_AND/BUILD/jnilibs/war_media/war_media.cpp: part of the Code/Android/OSWrapperInt.cpp unity build (see its first comment).
// Every call passes war_gamepad.cpp's GetThiz() (the DWARF's inlined copies of it, which inline
// NVEventGetPlatformAppHandle in turn), none reads nv_event.cpp's s_event_globalThiz directly.
#include <jni.h>
#include <stdlib.h>
#include <string.h>
#include "OSWrapper/OS_AND/BUILD/jnilibs/nv_thread/nv_thread.h"
#include "OSWrapper/OS_AND/BUILD/jnilibs/war_gamepad/war_gamepad.h"
#include "OSWrapper/OS_AND/BUILD/jnilibs/war_media/war_media.h"
#include "OSWrapper/OS_BASE/OS/OSEvent.h"
#include "OSWrapper/OS_BASE/OS/OSSystem.h"

extern bool AND_AppInitialized;

jmethodID s_PlayMovie;
jmethodID s_PlayMovieInFile;
jmethodID s_PlayMovieInWindow;
jmethodID s_StopMovie;
jmethodID s_MovieIsSkippable;
jmethodID s_IsMoviePlaying;
jmethodID s_DeleteFile;
jmethodID s_FileRename;
jmethodID s_GetDeviceLocale;
jmethodID s_GetDeviceType;
jmethodID s_GetDeviceInfo;
jmethodID s_GetAndroidBuildinfo;
jmethodID s_GetDeviceID;
jmethodID s_FileGetArchiveName;
jmethodID s_IsAppInstalled;
jmethodID s_OpenLink;
jmethodID s_LoadAllGamesFromCloud;
jmethodID s_LoadGameFromCloud;
jmethodID s_SaveGameToCloud;
jmethodID s_IsCloudAvailable;
jmethodID s_NewCloudSaveAvailable;
jmethodID s_MovieKeepAspectRatio;
jmethodID s_MovieSetText;
jmethodID s_MovieDisplayText;
jmethodID s_MovieTextScale;
jmethodID s_MovieClearText;
jmethodID s_GetSpecialBuildType;
jmethodID s_SendStatEvent;
jmethodID s_SendStatEventParam;
jmethodID s_SendTimedStatEventEnd;
jmethodID s_getTotalMemory;
jmethodID s_getLowThreshhold;
jmethodID s_getAvailableMemory;
jmethodID s_getScreenWidthInches;
jmethodID s_GetAppId;
jmethodID s_ScreenSetWakeLock;
jmethodID s_ServiceAppCommand;
jmethodID s_ServiceAppCommandValue;
jmethodID s_ServiceAppCommandInt;
jmethodID s_IsNetworkAvailable;
jmethodID s_IsWifiAvailable;
jmethodID s_IsTV;
jmethodID s_CreateTextBox;
jmethodID s_ConvertToBitmap;
jmethodID s_VibratePhone;
jmethodID s_VibratePhoneEffect;

void *AND_GetJNIFunc()
{
    return (void *)NVThreadGetCurrentJNIEnv;
}
void *AND_GetJNI()
{
    return NVThreadGetCurrentJNIEnv();
}
void *AND_GetObj()
{
    return GetThiz();
}

void AND_MovieInit(JNIEnv *env)
{
    jclass WarMedia_class = env->FindClass("com/wardrumstudios/utils/WarMedia");
    s_PlayMovie = env->GetMethodID(WarMedia_class, "PlayMovie", "(Ljava/lang/String;F)V");
    s_PlayMovieInFile = env->GetMethodID(WarMedia_class, "PlayMovieInFile", "(Ljava/lang/String;FII)V");
    s_PlayMovieInWindow = env->GetMethodID(WarMedia_class, "PlayMovieInWindow", "(Ljava/lang/String;IIIIFIIIZ)V");
    s_StopMovie = env->GetMethodID(WarMedia_class, "StopMovie", "()V");
    s_MovieIsSkippable = env->GetMethodID(WarMedia_class, "MovieSetSkippable", "(Z)V");
    s_IsMoviePlaying = env->GetMethodID(WarMedia_class, "IsMoviePlaying", "()I");
    s_DeleteFile = env->GetMethodID(WarMedia_class, "DeleteFile", "(Ljava/lang/String;)Z");
    s_FileRename = env->GetMethodID(WarMedia_class, "FileRename", "(Ljava/lang/String;Ljava/lang/String;I)Z");
    s_GetDeviceLocale = env->GetMethodID(WarMedia_class, "GetDeviceLocale", "()I");
    s_GetDeviceType = env->GetMethodID(WarMedia_class, "GetDeviceType", "()I");
    s_GetDeviceInfo = env->GetMethodID(WarMedia_class, "GetDeviceInfo", "(I)I");
    s_GetAndroidBuildinfo = env->GetMethodID(WarMedia_class, "GetAndroidBuildinfo", "(I)Ljava/lang/String;");
    s_GetDeviceID = env->GetMethodID(WarMedia_class, "OBFU_GetDeviceID", "()Ljava/lang/String;");
    s_FileGetArchiveName = env->GetMethodID(WarMedia_class, "FileGetArchiveName", "(I)Ljava/lang/String;");
    s_IsAppInstalled = env->GetMethodID(WarMedia_class, "IsAppInstalled", "(Ljava/lang/String;)Z");
    s_OpenLink = env->GetMethodID(WarMedia_class, "OpenLink", "(Ljava/lang/String;)V");
    s_LoadAllGamesFromCloud = env->GetMethodID(WarMedia_class, "LoadAllGamesFromCloud", "()V");
    s_LoadGameFromCloud = env->GetMethodID(WarMedia_class, "LoadGameFromCloud", "(I[B)Ljava/lang/String;");
    s_SaveGameToCloud = env->GetMethodID(WarMedia_class, "SaveGameToCloud", "(I[BI)V");
    s_IsCloudAvailable = env->GetMethodID(WarMedia_class, "IsCloudAvailable", "()Z");
    s_NewCloudSaveAvailable = env->GetMethodID(WarMedia_class, "NewCloudSaveAvailable", "(I)Z");
    s_MovieKeepAspectRatio = env->GetMethodID(WarMedia_class, "MovieKeepAspectRatio", "(Z)V");
    s_MovieSetText = env->GetMethodID(WarMedia_class, "MovieSetText", "(Ljava/lang/String;ZZ)V");
    s_MovieDisplayText = env->GetMethodID(WarMedia_class, "MovieDisplayText", "(Z)V");
    s_MovieClearText = env->GetMethodID(WarMedia_class, "MovieClearText", "(Z)V");
    s_MovieTextScale = env->GetMethodID(WarMedia_class, "MovieSetTextScale", "(I)V");
    s_GetSpecialBuildType = env->GetMethodID(WarMedia_class, "GetSpecialBuildType", "()I");
    s_SendStatEvent = env->GetMethodID(WarMedia_class, "SendStatEvent", "(Ljava/lang/String;Z)V");
    s_SendStatEventParam =
        env->GetMethodID(WarMedia_class, "SendStatEvent", "(Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;Z)V");
    s_SendTimedStatEventEnd = env->GetMethodID(WarMedia_class, "SendTimedStatEventEnd", "(Ljava/lang/String;)V");
    s_getTotalMemory = env->GetMethodID(WarMedia_class, "GetTotalMemory", "()I");
    s_getLowThreshhold = env->GetMethodID(WarMedia_class, "GetLowThreshhold", "()I");
    s_getAvailableMemory = env->GetMethodID(WarMedia_class, "GetAvailableMemory", "()I");
    s_getScreenWidthInches = env->GetMethodID(WarMedia_class, "GetScreenWidthInches", "()F");
    s_GetAppId = env->GetMethodID(WarMedia_class, "GetAppId", "()Ljava/lang/String;");
    s_ScreenSetWakeLock = env->GetMethodID(WarMedia_class, "ScreenSetWakeLock", "(Z)V");
    s_ServiceAppCommand =
        env->GetMethodID(WarMedia_class, "ServiceAppCommand", "(Ljava/lang/String;Ljava/lang/String;)Z");
    s_ServiceAppCommandValue =
        env->GetMethodID(WarMedia_class, "ServiceAppCommandValue", "(Ljava/lang/String;Ljava/lang/String;)I");
    s_ServiceAppCommandInt = env->GetMethodID(WarMedia_class, "ServiceAppCommandInt", "(Ljava/lang/String;I)Z");
    s_IsNetworkAvailable = env->GetMethodID(WarMedia_class, "isNetworkAvailable", "()Z");
    s_IsWifiAvailable = env->GetMethodID(WarMedia_class, "isWiFiAvailable", "()Z");
    s_IsTV = env->GetMethodID(WarMedia_class, "isTV", "()Z");
    s_CreateTextBox = env->GetMethodID(WarMedia_class, "CreateTextBox", "(IIIII)V");
    s_ConvertToBitmap = env->GetMethodID(WarMedia_class, "ConvertToBitmap", "([BI)Z");
    s_VibratePhone = env->GetMethodID(WarMedia_class, "VibratePhone", "(I)V");
    s_VibratePhoneEffect = env->GetMethodID(WarMedia_class, "VibratePhoneEffect", "(I)V");
}

int AND_FileDelete(const char *filename)
{
    JNIEnv *env = NVThreadGetCurrentJNIEnv();
    jstring file = env->NewStringUTF(filename);
    bool ret = env->CallBooleanMethod(GetThiz(), s_DeleteFile, file);
    env->DeleteLocalRef(file);
    return ret;
}

int AND_FileRename(const char *oldFilename, const char *newFilename, int overWrite)
{
    JNIEnv *env = NVThreadGetCurrentJNIEnv();
    jstring oldfile = env->NewStringUTF(oldFilename);
    jstring newfile = env->NewStringUTF(newFilename);
    bool ret = env->CallBooleanMethod(GetThiz(), s_FileRename, oldfile, newfile);  // overWrite isn't passed
    env->DeleteLocalRef(oldfile);
    env->DeleteLocalRef(newfile);
    return ret;
}

bool AND_IsAppInstalled(const char *app)
{
    JNIEnv *env = NVThreadGetCurrentJNIEnv();
    jstring appname = env->NewStringUTF(app);
    bool ret = env->CallBooleanMethod(GetThiz(), s_IsAppInstalled, appname);
    env->DeleteLocalRef(appname);
    return ret;
}

void AND_OpenLink(const char *link)
{
    JNIEnv *env = NVThreadGetCurrentJNIEnv();
    jstring linkname = env->NewStringUTF(link);
    env->CallVoidMethod(GetThiz(), s_OpenLink, linkname);
    env->DeleteLocalRef(linkname);
}

char staticAppId[256];

const char *AND_GetAppId()
{
    if (staticAppId[0] != 0)
        return staticAppId;
    JNIEnv *env = NVThreadGetCurrentJNIEnv();
    jstring str = (jstring)env->CallObjectMethod(GetThiz(), s_GetAppId);
    jboolean boolRet;
    const char *stringData = env->GetStringUTFChars(str, &boolRet);
    strcpy(staticAppId, stringData);
    env->ReleaseStringUTFChars(str, stringData);
    env->DeleteLocalRef(str);
    return staticAppId;
}

char *AND_FileGetArchiveName(OSFileArchive type)
{
    JNIEnv *env = NVThreadGetCurrentJNIEnv();
    jstring valueJava = (jstring)env->CallObjectMethod(GetThiz(), s_FileGetArchiveName, type);
    int len = 0;
    if (valueJava != NULL)
    {
        const char *string = env->GetStringUTFChars(valueJava, NULL);
        const char *baseStr = strstr(string, "/Android");
        if (baseStr == NULL)
            baseStr = strstr(string, "/android");
        if (baseStr == NULL)
            baseStr = string;
        len = strlen(baseStr);
        char *buffer = (char *)malloc(len + 1);
        strncpy(buffer, baseStr, len);
        env->ReleaseStringUTFChars(valueJava, string);
        env->DeleteLocalRef(valueJava);
        buffer[len] = 0;
        return buffer;
    }
    return NULL;
}

// PlayMovieInWindow's arguments: the file, the window (x, y, width, height), the volume, the movie's offset and length
// in the file (0 for a whole file), looping and whether it plays in a window. skippable isn't used here.
void AND_PlayMovie(const char *filename, bool skippable, bool looping, float volume)
{
    JNIEnv *env = NVThreadGetCurrentJNIEnv();
    jstring file = env->NewStringUTF(filename);
    env->CallVoidMethod(GetThiz(), s_PlayMovieInWindow, file, 0, 0, OS_ScreenGetWidth(), OS_ScreenGetHeight(), volume,
                        0, 0, looping, false);
    env->DeleteLocalRef(file);
}

void AND_PlayMovie(const char *filename, bool skippable, bool looping, int offset, int length, float volume)
{
    JNIEnv *env = NVThreadGetCurrentJNIEnv();
    jstring file = env->NewStringUTF(filename);
    env->CallVoidMethod(GetThiz(), s_PlayMovieInWindow, file, 0, 0, OS_ScreenGetWidth(), OS_ScreenGetHeight(), volume,
                        offset, length, looping, false);
    env->CallVoidMethod(GetThiz(), s_MovieIsSkippable, skippable);
    env->DeleteLocalRef(file);
}

void AND_MoviePlayInWindow(const char *filename, int x, int y, int width, int height, bool skippable, bool looping,
                           int offset, int length, float volume)
{
    JNIEnv *env = NVThreadGetCurrentJNIEnv();
    jstring file = env->NewStringUTF(filename);
    env->CallVoidMethod(GetThiz(), s_PlayMovieInWindow, file, x, y, width, height, volume, offset, length, looping,
                        true);
    env->CallVoidMethod(GetThiz(), s_MovieIsSkippable, skippable);
    env->DeleteLocalRef(file);
}

void AND_MovieIsSkippable(bool bSkippable)
{
    JNIEnv *env = NVThreadGetCurrentJNIEnv();
    env->CallVoidMethod(GetThiz(), s_MovieIsSkippable, bSkippable);
}

void AND_StopMovie()
{
    JNIEnv *env = NVThreadGetCurrentJNIEnv();
    env->CallVoidMethod(GetThiz(), s_StopMovie);
}

int AND_IsMoviePlaying()
{
    JNIEnv *env = NVThreadGetCurrentJNIEnv();
    int ret = env->CallIntMethod(GetThiz(), s_IsMoviePlaying);
    return ret;
}

void AND_MovieSetText(const char *text, bool DisplayNow, bool isSubtitle)
{
    JNIEnv *env = NVThreadGetCurrentJNIEnv();
    jstring jText = env->NewStringUTF(text);
    env->CallVoidMethod(GetThiz(), s_MovieSetText, jText, DisplayNow, isSubtitle);
    env->DeleteLocalRef(jText);
}

void AND_MovieClearText(bool isSubtitle)
{
    JNIEnv *env = NVThreadGetCurrentJNIEnv();
    env->CallVoidMethod(GetThiz(), s_MovieClearText);  // isSubtitle isn't passed
}

void AND_MovieDisplayText(bool disp)
{
    JNIEnv *env = NVThreadGetCurrentJNIEnv();
    env->CallVoidMethod(GetThiz(), s_MovieDisplayText);  // disp isn't passed
}

void AND_MovieTextScale(int textScale)
{
    JNIEnv *env = NVThreadGetCurrentJNIEnv();
    env->CallVoidMethod(GetThiz(), s_MovieTextScale, textScale);
}

int AND_DeviceLocale()
{
    JNIEnv *env = NVThreadGetCurrentJNIEnv();
    return env->CallIntMethod(GetThiz(), s_GetDeviceLocale);
}

int AND_GetDeviceInfo(int index)
{
    JNIEnv *env = NVThreadGetCurrentJNIEnv();
    return env->CallIntMethod(GetThiz(), s_GetDeviceInfo, index);
}

int AND_DeviceType()
{
    JNIEnv *env = NVThreadGetCurrentJNIEnv();
    return env->CallIntMethod(GetThiz(), s_GetDeviceType);
}

char staticBuildinfo[3][256];

const char *AND_GetAndroidBuildinfo(int index)
{
    if (index < 0 || index > 2)
        return "UNKNOWN";
    JNIEnv *env = NVThreadGetCurrentJNIEnv();
    jstring str = (jstring)env->CallObjectMethod(GetThiz(), s_GetAndroidBuildinfo, index);
    jboolean boolRet;
    const char *stringData = env->GetStringUTFChars(str, &boolRet);
    strcpy(staticBuildinfo[index], stringData);
    env->ReleaseStringUTFChars(str, stringData);
    env->DeleteLocalRef(str);
    return staticBuildinfo[index];
}

char staticDeviceID[256];

const char *AND_GetDeviceID()
{
    JNIEnv *env = NVThreadGetCurrentJNIEnv();
    jstring str = (jstring)env->CallObjectMethod(GetThiz(), s_GetDeviceID);
    jboolean boolRet;
    const char *stringData = env->GetStringUTFChars(str, &boolRet);
    strncpy(staticDeviceID, stringData, 128);
    env->ReleaseStringUTFChars(str, stringData);
    env->DeleteLocalRef(str);
    return staticDeviceID;
}

int AND_GetSpecialBuildType()
{
    JNIEnv *env = NVThreadGetCurrentJNIEnv();
    return env->CallIntMethod(GetThiz(), s_GetSpecialBuildType);
}

void OS_SendStatEvent(const char *eventId, bool timedEvent)
{
    JNIEnv *env = NVThreadGetCurrentJNIEnv();
    jstring jeventId = env->NewStringUTF(eventId);
    env->CallVoidMethod(GetThiz(), s_SendStatEvent, jeventId, timedEvent);
    env->DeleteLocalRef(jeventId);
}

void OS_SendTimedStatEventEnd(const char *eventId)
{
    JNIEnv *env = NVThreadGetCurrentJNIEnv();
    jstring jeventId = env->NewStringUTF(eventId);
    env->CallVoidMethod(GetThiz(), s_SendTimedStatEventEnd, jeventId);
    env->DeleteLocalRef(jeventId);
}

void OS_SendStatEventValue(const char *eventId, const char *pName, const char *pValue, bool timedEvent)
{
    JNIEnv *env = NVThreadGetCurrentJNIEnv();
    jstring jeventId = env->NewStringUTF(eventId);
    jstring jpName = env->NewStringUTF(pName);
    jstring jpValue = env->NewStringUTF(pValue);
    env->CallVoidMethod(GetThiz(), s_SendStatEventParam, jeventId, jpName, jpValue, timedEvent);
    env->DeleteLocalRef(jpValue);
    env->DeleteLocalRef(jpName);
    env->DeleteLocalRef(jeventId);
}

void OS_SendStatEventFlush()
{
}

bool OS_ServiceAppCommand(const char *cmd, const char *args)
{
    JNIEnv *env = NVThreadGetCurrentJNIEnv();
    jstring jcmd = env->NewStringUTF(cmd);
    jstring jargs = env->NewStringUTF(args);
    bool ret = env->CallBooleanMethod(GetThiz(), s_ServiceAppCommand, jcmd, jargs);
    env->DeleteLocalRef(jcmd);
    env->DeleteLocalRef(jargs);
    return ret;
}

int OS_ServiceAppCommandValue(const char *cmd, const char *args)
{
    JNIEnv *env = NVThreadGetCurrentJNIEnv();
    jstring jcmd = env->NewStringUTF(cmd);
    jstring jargs = env->NewStringUTF(args);
    int ret = env->CallIntMethod(GetThiz(), s_ServiceAppCommandValue, jcmd, jargs);
    env->DeleteLocalRef(jcmd);
    env->DeleteLocalRef(jargs);
    return ret;
}

bool OS_ServiceAppCommandInt(const char *cmd, int args)
{
    JNIEnv *env = NVThreadGetCurrentJNIEnv();
    jstring jcmd = env->NewStringUTF(cmd);
    bool ret = env->CallBooleanMethod(GetThiz(), s_ServiceAppCommandInt, jcmd, args);
    env->DeleteLocalRef(jcmd);
    return ret;
}

void OS_SystemMemoryStats(int *AvailableMemory, int *TotalMemory, int *LowThreashhold)
{
    JNIEnv *env = NVThreadGetCurrentJNIEnv();
    // The original makes this call whether or not AvailableMemory is given (before the test), yet its line table puts
    // the test, the store and the call on one line (461:5, :39 and :46, as line 463's if does) and the DWARF has no
    // local for the value: an else making the same call, which SimplifyCFG hoists above the test, gives all three
    // (unconfirmed)
    if (AvailableMemory)
        *AvailableMemory = env->CallIntMethod(GetThiz(), s_getAvailableMemory);
    else
        env->CallIntMethod(GetThiz(), s_getAvailableMemory);
    if (TotalMemory)
        *TotalMemory = env->CallIntMethod(GetThiz(), s_getTotalMemory);
    if (LowThreashhold)
        *LowThreashhold = env->CallIntMethod(GetThiz(), s_getLowThreshhold);
}

float OS_ScreenGetInches()
{
    JNIEnv *env = NVThreadGetCurrentJNIEnv();
    return env->CallFloatMethod(GetThiz(), s_getScreenWidthInches);
}

void LoadAllGamesFromCloud()
{
    JNIEnv *env = NVThreadGetCurrentJNIEnv();  // unused
}

char *LoadGameFromCloud(unsigned int nIndex, int *pSizeInBytes)
{
    return NULL;
}

void SaveGameToCloud(unsigned int nSaveSlot, const char *pSaveGameData, unsigned int nBytes)
{
}

bool IsCloudAvailable()
{
    return false;
}

bool NewCloudSaveAvailable(int nIndex)
{
    return false;
}

void OS_MovieKeepAspectRatio(bool keep)
{
    JNIEnv *env = NVThreadGetCurrentJNIEnv();
    env->CallVoidMethod(GetThiz(), s_MovieKeepAspectRatio, keep);
}

void AND_ScreenSetWakeLock(bool enabled)
{
    JNIEnv *env = NVThreadGetCurrentJNIEnv();
    env->CallVoidMethod(GetThiz(), s_ScreenSetWakeLock, enabled);
}

bool AND_DeviceIsTV()
{
    JNIEnv *env = NVThreadGetCurrentJNIEnv();
    return env->CallBooleanMethod(GetThiz(), s_IsTV);
}

void AND_CreateTextBox(int id, int x, int y, int x2, int y2)
{
    JNIEnv *env = NVThreadGetCurrentJNIEnv();
    env->CallVoidMethod(GetThiz(), s_CreateTextBox, id, x, y, x2, y2);
}

bool AND_CreateBitmap(char *bytes, int length)
{
    JNIEnv *env = NVThreadGetCurrentJNIEnv();
    jbyteArray buffer = env->NewByteArray(length);
    env->SetByteArrayRegion(buffer, 0, length, (jbyte *)bytes);
    bool ret = env->CallBooleanMethod(GetThiz(), s_ConvertToBitmap, buffer, length);
    env->DeleteLocalRef(buffer);
    return ret;
}

// original bug: calls ConvertToBitmap (with the wrong signature), not VibratePhone
void AND_VibratePhone(int length)
{
    JNIEnv *env = NVThreadGetCurrentJNIEnv();
    env->CallVoidMethod(GetThiz(), s_ConvertToBitmap, length);
}

void AND_VibratePhoneEffect(int effect)
{
    JNIEnv *env = NVThreadGetCurrentJNIEnv();
    env->CallVoidMethod(GetThiz(), s_VibratePhoneEffect, effect);
}

bool OS_ServiceIsNetworkAvailable()
{
    JNIEnv *env = NVThreadGetCurrentJNIEnv();
    return env->CallBooleanMethod(GetThiz(), s_IsNetworkAvailable);
}

bool OS_ServiceIsWifiAvailable()
{
    JNIEnv *env = NVThreadGetCurrentJNIEnv();
    return env->CallBooleanMethod(GetThiz(), s_IsWifiAvailable);
}

extern "C" void Java_com_wardrumstudios_utils_WarMedia_NativeNotifyNetworkChange(JNIEnv *env, jobject clazz,
                                                                                 int networkState)
{
    if (AND_AppInitialized)
        OS_ApplicationEvent(OSET_NetworkChanged, &networkState);
}
