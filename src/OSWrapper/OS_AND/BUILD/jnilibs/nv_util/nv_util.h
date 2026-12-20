// Partial: declarations are added as decompiled units need them (NVIDIA NvUtil, older samples pack;
// docs/third-party.md).
#pragma once

void NvUtilInit();
void NvUtilGetLocalAppValue(char *buffer, int bufferLength, const char *name);
bool NvUtilHasLocalAppValue(const char *name);
void NvUtilSetLocalAppValue(const char *name, const char *value);
void NvUtilGetParameter(char *buffer, int bufferLength, const char *parameter);

// defined in nv_util.cpp (used by ANDFile.cpp and nv_file.cpp)
extern char StorageRootBuffer[512];
extern char StorageBaseRootBuffer[512];
