// Partial: declarations are added as decompiled units need them (NVIDIA's nv_file, modified by War Drum;
// docs/third-party.md). Types and names from the DWARF of OSWrapperInt.cpp.
#pragma once

#include <stddef.h>

typedef void NvFile;

void NvFInit();
NvFile *NvFOpen(const char *appPrefix, const char *path, bool userOnly, bool checkAPK);
int NvFIsApkFile(NvFile *file);
void NvFClose(NvFile *file);
int NvFGetc(NvFile *stream);
char *NvFGets(char *s, int size, NvFile *stream);
size_t NvFSize(NvFile *stream);
long int NvFSeek(NvFile *stream, long int offset, int type);
long int NvFTell(NvFile *stream);
size_t NvFRead(void *ptr, size_t size, size_t nmemb, NvFile *stream);
int NvFEOF(NvFile *stream);
