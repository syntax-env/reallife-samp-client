#include <stdlib.h>
#include <string.h>
#include "RQES2.h"
#include "../../../../OSWrapper/OS_BASE/OS/OSSystem.h"

bool RQCaps[RQC_MAXCAP];
int RQMaxBones;
const char *rqVendor;
const char *rqRenderer;

void RQ_Command_rqInit(char *&qData)
{
    glGetError();
    glFrontFace(GL_CCW);

    const char *glVendor = (const char *)glGetString(GL_VENDOR);
    rqVendor = strdup(glVendor);

    const char *glRenderer = (const char *)glGetString(GL_RENDERER);
    rqRenderer = strdup(glRenderer);

    const char *extensions = (const char *)glGetString(GL_EXTENSIONS);

    if (strcmp(glRenderer, "Adreno (TM) 320") == 0)
        RQCaps[RQC_IsAdreno320] = true;

    if (strstr(extensions, "GL_OES_depth24"))
        RQCaps[RQC_Depth24] = true;

    if (strstr(extensions, "GL_OES_packed_depth_stencil"))
        RQCaps[RQC_PackedDepthStencil] = true;

    if (strstr(extensions, "GL_NV_depth_nonlinear"))
        RQCaps[RQC_NonLinearZ] = true;

    if (strstr(extensions, "GL_EXT_texture_compression_dxt1") || strstr(extensions, "GL_EXT_texture_compression_s3tc"))
        RQCaps[RQC_DXT] = true;

    if (strstr(extensions, "GL_AMD_compressed_ATC_texture"))
    {
        RQCaps[RQC_ATC] = true;
        RQCaps[RQC_IsAdreno320] = true;
    }

    if (strstr(extensions, "GL_IMG_texture_compression_pvrtc"))
        RQCaps[RQC_PVR] = true;

    if (!RQCaps[RQC_DXT] && !RQCaps[RQC_ATC] && !RQCaps[RQC_PVR])
        RQCaps[RQC_IsMali] = true;

    if (strstr(extensions, "GL_OES_rgb8_rgba8"))
        RQCaps[RQC_RenderRGBA8] = true;

    if (strstr(extensions, "GL_EXT_texture_filter_anisotropic"))
        RQCaps[RQC_Aniso] = true;

    if (strstr(extensions, "GL_QCOM_alpha_test"))
        RQCaps[RQC_AlphaTest] = true;

    if (strstr(extensions, "GL_QCOM_binning_control"))
    {
        glHint(GL_BINNING_CONTROL_HINT_QCOM, GL_CPU_OPTIMIZED_QCOM);
        RQCaps[RQC_BinningControl] = true;
    }

    OSDeviceChip chip = OS_SystemChip();
    if (chip == OSDC_A3 || chip == OSDC_A4)
    {
        RQCaps[RQC_LowMemory] = true;
        RQCaps[RQC_SlowGPU] = true;
    }

    if (RQCaps[RQC_ATC] && strstr(glRenderer, "225"))
        RQCaps[RQC_SlowGPU] = true;

    if (RQCaps[RQC_PVR] && strstr(glRenderer, "540"))
        RQCaps[RQC_SlowGPU] = true;

    RQCaps[RQC_VertexState] = false;

    GLint maxUniforms = 128;
    glGetIntegerv(GL_MAX_VERTEX_UNIFORM_VECTORS, &maxUniforms);
    RQMaxBones = (maxUniforms - 32) / 3;
    if (RQMaxBones > 128)
        RQMaxBones = 128;

    if (RQCaps[RQC_Depth24] && !RQCaps[RQC_PVR] && !RQCaps[RQC_IsMali])
        glPolygonOffset(-0.15625f, -0.015625f);
    else
        glPolygonOffset(-10.0f, -1.0f);

    ES2InitTextures();
}

void RQ_Command_rqShutdown(char *&qData)
{
    free((void *)rqVendor);
    free((void *)rqRenderer);
}

const char *RQGetVendor()
{
    return rqVendor;
}

const char *RQGetRenderer()
{
    return rqRenderer;
}

void RQ_Command_rqReadPixels(char *&qData)
{
    unsigned int x = RQ_PopFromQueue<unsigned int>(qData);
    unsigned int y = RQ_PopFromQueue<unsigned int>(qData);
    unsigned int width = RQ_PopFromQueue<unsigned int>(qData);
    unsigned int height = RQ_PopFromQueue<unsigned int>(qData);
    void *dst = RQ_PopFromQueue<void *>(qData);
    glReadPixels(x, y, width, height, GL_RGBA, GL_UNSIGNED_BYTE, dst);
}

void RQ_Command_rqSwapBuffers(char *&qData)
{
    OS_ScreenSwapBuffers();
}

void RQ_Command_rqDebugMarker(char *&qData)
{
    glHint(GL_GENERATE_MIPMAP_HINT, GL_DONT_CARE);
}
