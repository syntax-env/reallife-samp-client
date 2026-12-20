// Types only: the game's headers name them (Core/Haptics.h through immersion/CUHL.h). Nothing on Linux calls into Java.
#pragma once

#include <stdint.h>

typedef uint8_t jboolean;
typedef int8_t jbyte;
typedef uint16_t jchar;
typedef int16_t jshort;
typedef int32_t jint;
typedef int64_t jlong;
typedef float jfloat;
typedef double jdouble;
typedef jint jsize;

typedef void *jobject;
typedef jobject jclass;
typedef jobject jstring;
typedef jobject jarray;
typedef jarray jobjectArray;
typedef jarray jbyteArray;
typedef jarray jintArray;
typedef jarray jfloatArray;
typedef jobject jthrowable;
typedef jobject jweak;
typedef struct _jfieldID *jfieldID;
typedef struct _jmethodID *jmethodID;

struct _JNIEnv;
struct _JavaVM;
typedef struct _JNIEnv JNIEnv;
typedef struct _JavaVM JavaVM;

#define JNIEXPORT __attribute__((visibility("default")))
#define JNICALL
#define JNI_OK 0
#define JNI_ERR (-1)
#define JNI_FALSE 0
#define JNI_TRUE 1
#define JNI_VERSION_1_4 0x00010004
#define JNI_VERSION_1_6 0x00010006
