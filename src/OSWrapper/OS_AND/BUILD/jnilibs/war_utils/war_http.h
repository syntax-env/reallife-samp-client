// Partial: declarations are added as decompiled units need them. War Drum's JNI glue for the WarHttp Java class,
// defined in OS_AND/BUILD/jnilibs/war_utils/war_http.cpp; the header's name is unconfirmed (it isn't in the DWARF).
#pragma once

#include <jni.h>

void WarHttpInit(JNIEnv *env);
void WarHttp_EnsureInitialized();
void War_AddHttpGetLineFeeds(bool value);
const char *War_HttpPost(const char *url);
const char *War_HttpGet(const char *url);
unsigned int War_HttpGetData(const char *url, char **intoData);
