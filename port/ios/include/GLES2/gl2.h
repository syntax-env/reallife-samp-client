#pragma once

#ifndef GLES_SILENCE_DEPRECATION
#define GLES_SILENCE_DEPRECATION 1
#endif

#include <OpenGLES/ES2/gl.h>

#ifdef __cplusplus
extern "C" {
#endif

// On iOS EAGL, there is no default framebuffer 0; redirect FBO 0 to the
// CAEAGLLayer-backed drawable framebuffer created by GTASAGLView.
extern GLuint g_iosDefaultFBO;

static inline void gtasa_ios_glBindFramebuffer(GLenum target, GLuint framebuffer)
{
    glBindFramebuffer(target, framebuffer == 0 ? g_iosDefaultFBO : framebuffer);
}

#ifdef __cplusplus
}
#endif

#ifndef GTASA_IOS_NO_FBO_REDIRECT
#define glBindFramebuffer gtasa_ios_glBindFramebuffer
#endif
