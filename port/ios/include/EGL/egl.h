#pragma once

#include <stdint.h>

typedef void *EGLDisplay;
typedef void *EGLContext;
typedef void *EGLSurface;
typedef void *EGLConfig;
typedef int32_t EGLint;
typedef unsigned int EGLBoolean;
typedef uint64_t EGLuint64NV;

#define EGL_FALSE 0
#define EGL_TRUE  1
#define EGL_NO_DISPLAY ((EGLDisplay)0)
#define EGL_NO_CONTEXT ((EGLContext)0)
#define EGL_NO_SURFACE ((EGLSurface)0)

typedef EGLuint64NV (*PFNEGLGETSYSTEMTIMEFREQUENCYNVPROC)(void);
typedef EGLuint64NV (*PFNEGLGETSYSTEMTIMENVPROC)(void);

#ifdef __cplusplus
extern "C" {
#endif

void *eglGetProcAddress(const char *procname);

#ifdef __cplusplus
}
#endif
