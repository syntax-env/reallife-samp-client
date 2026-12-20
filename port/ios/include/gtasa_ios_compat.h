// Force-included (-include) into every unit of the native iOS (arm64) build.
#pragma once

#include <float.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>

#ifndef GLES_SILENCE_DEPRECATION
#define GLES_SILENCE_DEPRECATION 1
#endif
#ifndef OPENAL_DEPRECATED
#define OPENAL_DEPRECATED
#endif

// zlib-1.1.3 zconf.h skips `typedef unsigned char Byte;` when TARGET_OS_MAC is defined.
#ifndef __OBJC__
typedef unsigned char Byte;
#endif

// Case-insensitive + backslash-normalizing fopen for iOS APFS (GTA:SA expects case-insensitive FS).
#ifdef __cplusplus
extern "C" {
#endif
FILE *gtasa_ios_fopen(const char *path, const char *mode);
#ifdef __cplusplus
}
#endif
#if !defined(GTASA_IOS_REAL_FOPEN) && !defined(__OBJC__)
#define fopen gtasa_ios_fopen
#endif
