// Partial: declarations are added as decompiled units need them. War Drum's JNI glue for the WarMedia Java class,
// defined in OS_AND/BUILD/jnilibs/war_media/war_media.cpp; the header's name is unconfirmed (no header of
// war_media is in the DWARF's file table, which only lists files that left a line or a declaration).
#pragma once

#include <jni.h>
#include "../../../../OS_BASE/OS/OSFile.h"

void *AND_GetJNIFunc();
void *AND_GetJNI();
void *AND_GetObj();
void AND_MovieInit(JNIEnv *env);
int AND_FileDelete(const char *filename);
int AND_FileRename(const char *oldFilename, const char *newFilename, int overWrite);
bool AND_IsAppInstalled(const char *app);
void AND_OpenLink(const char *link);
const char *AND_GetAppId();
char *AND_FileGetArchiveName(OSFileArchive type);
void AND_PlayMovie(const char *filename, bool skippable, bool looping, float volume);
void AND_PlayMovie(const char *filename, bool skippable, bool looping, int offset, int length, float volume);
void AND_MoviePlayInWindow(const char *filename, int x, int y, int width, int height, bool skippable, bool looping,
                           int offset, int length, float volume);
void AND_MovieIsSkippable(bool bSkippable);
void AND_StopMovie();
int AND_IsMoviePlaying();
void AND_MovieSetText(const char *text, bool DisplayNow, bool isSubtitle);
void AND_MovieClearText(bool isSubtitle);
void AND_MovieDisplayText(bool disp);
void AND_MovieTextScale(int textScale);
int AND_DeviceLocale();
int AND_GetDeviceInfo(int index);
int AND_DeviceType();
const char *AND_GetAndroidBuildinfo(int index);
const char *AND_GetDeviceID();
int AND_GetSpecialBuildType();
void AND_ScreenSetWakeLock(bool enabled);
bool AND_DeviceIsTV();
void AND_CreateTextBox(int id, int x, int y, int x2, int y2);
bool AND_CreateBitmap(char *bytes, int length);
void AND_VibratePhone(int length);
void AND_VibratePhoneEffect(int effect);
