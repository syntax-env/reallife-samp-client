#include "stubbedgl.h"
#include "emuinternal.h"
#include "../rq/RQTexture.h"

extern "C" bool emu_TrilinearEnabled = true;
extern "C" bool emu_4444Conversion = true;
extern "C" float detailTilingFactor = 8.0f;

void emu_TexturingSetTrilinear(GLboolean enabled)
{
    emu_TrilinearEnabled = enabled;
}

void emu_TexturingSetEnhancedDetail(GLboolean with)
{
    if (with)
        curShaderStateFlags |= SHADERFLAG_ENHANCEDDETAIL;
    else
        curShaderStateFlags &= ~SHADERFLAG_ENHANCEDDETAIL;
}

GLboolean emu_TexturingGetEnhancedDetail()
{
    return (curShaderStateFlags & SHADERFLAG_ENHANCEDDETAIL) != 0;
}

void emu_TextureSetDetailTexture(void *texture, unsigned int tiling)
{
    if (texture)
    {
        curShaderStateFlags |= SHADERFLAG_DETAILTEXTURE;
        RQTexture *tex = (RQTexture *)texture;
        tex->Select(1);
        tex->SetWrap(WM_Repeat, WM_Repeat);
        detailTilingFactor = tiling / 10.0f;
    }
    else
        curShaderStateFlags &= ~SHADERFLAG_DETAILTEXTURE;
}

void emu_TexturingSet4444Conversion(GLboolean enabled)
{
    emu_4444Conversion = enabled == GL_TRUE;
}

GLboolean emu_TexturingGet4444Conversion()
{
    return emu_4444Conversion;
}
