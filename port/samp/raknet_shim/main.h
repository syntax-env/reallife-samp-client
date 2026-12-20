#pragma once

#include <iterator>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define NETCODE_CONNCOOKIELULZ 0x6969
#define RAKSAMP_CLIENT 1

#if defined(__ANDROID__)
#include <android/log.h>
#define FLog(...) __android_log_print(ANDROID_LOG_DEBUG, "GTASARakNet", __VA_ARGS__)
#else
#define FLog(...) do { printf("[GTASARakNet] " __VA_ARGS__); printf("\n"); } while (0)
#endif
