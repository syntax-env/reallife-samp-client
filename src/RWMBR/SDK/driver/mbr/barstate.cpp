// The OpenGL driver's render states, sent to the render queue.
#include "baintogl.h"
#include "barstate.h"
#include "../common/barwtyp.h"
#include "../../gl2toes2/emuinternal.h"
#include "../../os/mbr/ostypes.h"
#include "../../rq/RQEnums.h"
#include "../../rq/RQTexture.h"
#include "../../src/baraster.h"
#include "../../src/plcore/bacolor.h"
#include "../../src/plcore/baimmedi.h"
#include "../../src/texdb/batexdb.h"

// OpenGL constants the emulation takes (not in stubbedgl.h yet)
#define GL_ALPHA_TEST 0x0BC0
#define GL_BLEND 0x0BE2
#define GL_TEXTURE_2D 0x0DE1

#define GL_SPECULAR 0x1202
#define GL_DEPTH_TEST 0x0B71

// defined in gl2toes2/EmuRenderState.cpp
void emu_glClearStencil(GLint s);
// defined in gl2toes2/EmuRenderTarget.cpp
void emu_glClearColor(GLclampf red, GLclampf green, GLclampf blue, GLclampf alpha);
// defined in gl2toes2/EmuImmRendering.cpp
void emu_glColor4f(GLfloat red, GLfloat green, GLfloat blue, GLfloat alpha);
// defined in the gl2toes2 emulation
void emu_TexturingSetEnhancedDetail(unsigned char on);
void emu_SetCameraBasedNormals(unsigned char on);
void emu_TextureSetDetailTexture(void *texture, unsigned int tiling);
void emu_DistanceFogSetEnabled(unsigned char on);
void emu_DistanceFogSetup(float a, float b, float c, float d, float e);
// defined in baim2dgl.cpp
void _rwOpenGLIm2DSetVertexFuncs(RwBool zTestOn, RwBool zWriteOn, RwBool alphaVertexOn);
// the game's
int GetMobileEffectSetting();
bool AllowDistanceFog();

typedef struct
{
    RwShadeMode shadeMode;
    RwUInt8 activeTexUnit;
    RwRaster **texRaster;
    RwTextureFilterMode *texFilterMode;
    RwTextureAddressMode *texAddressModeU;
    RwTextureAddressMode *texAddressModeV;
    RwBool lastTextureHadAlpha;
    RwBool depthTestOn;
    RwBool depthWriteOn;
    RwBlendFunction srcBlend;
    RwBlendFunction destBlend;
    RwBool alphaBlendingOn;
    RwBool fogOn;
    RwRGBA fogColor;
    RwFogType fogType;
    RwReal fogDensity;
    RwReal fogStart;
    RwReal fogEnd;
    RwBool stencilOn;
    RwStencilFunction stencilFunction;
    RwInt32 stencilReference;
    RwUInt32 stencilMask;
    RwUInt32 stencilWriteMask;
    RwStencilOperation stencilFail;
    RwStencilOperation stencilZFail;
    RwStencilOperation stencilZPass;
    RwUInt32 stencilClearVal;
    RwCullMode cullMode;
} rwOGlRenderState;

static rwOGlRenderState RenderState;

// indexed by RwBlendFunction; -1 where ES2 has no such factor
static RQBlendFactor SrcBlendModes[12] = {
    (RQBlendFactor)-1, RBF_Zero,     RBF_One,         (RQBlendFactor)-1, (RQBlendFactor)-1, RBF_SrcAlpha,
    RBF_InvSrcAlpha,   RBF_DstAlpha, RBF_InvDstAlpha, RBF_DstColor,      RBF_InvDstColor,   RBF_SrcAlpha,
};

static RQBlendFactor DstBlendModes[12] = {
    (RQBlendFactor)-1, RBF_Zero,     RBF_One,         RBF_SrcColor,      RBF_InvSrcColor,   RBF_SrcAlpha,
    RBF_InvSrcAlpha,   RBF_DstAlpha, RBF_InvDstAlpha, (RQBlendFactor)-1, (RQBlendFactor)-1, (RQBlendFactor)-1,
};

// indexed by RwCullMode
static RQCullMode cModes[4] = {(RQCullMode)-1, RCM_None, RCM_Back, RCM_Front};

bool rwIsDepthWriteOn()
{
    return RenderState.depthWriteOn;
}

bool rwIsAlphaBlendOn()
{
    return RenderState.alphaBlendingOn;
}

extern "C"
{
    int textureEnhanced;
    int textureDetail;
    int textureCameraNormals;
    int textureForceZOff;
    int textureDecalZ;
    int gNoDetailTextures;
}

inline void HandleEnhancedDetail(const RwUInt16 flags)
{
    if (flags & rwRASTERENHANCEDDETAIL)
    {
        if (!textureEnhanced)
        {
            emu_TexturingSetEnhancedDetail(1);
            textureEnhanced = 1;
        }
    }
    else if (textureEnhanced)
    {
        emu_TexturingSetEnhancedDetail(0);
        textureEnhanced = 0;
    }
}

inline void HandleCameraNormals(const RwUInt16 flags)
{
    if (flags & rwRASTERCAMERANORMALS)
    {
        if (!textureCameraNormals)
        {
            emu_SetCameraBasedNormals(1);
            textureCameraNormals = 1;
        }
    }
    else if (textureCameraNormals)
    {
        emu_SetCameraBasedNormals(0);
        textureCameraNormals = 0;
    }
}

inline void HandleForceZOff(const RwUInt16 flags)
{
    if (flags & rwRASTERFORCEZOFF)
    {
        if (!textureForceZOff)
        {
            if (RenderState.depthWriteOn)
            {
                EMU_QUEUE1(rqEnableDepthWrite, unsigned int, 0);
            }

            textureForceZOff = 1;
        }
    }
    else if (textureForceZOff)
    {
        if (RenderState.depthWriteOn)
        {
            EMU_QUEUE1(rqEnableDepthWrite, unsigned int, 1);
        }

        textureForceZOff = 0;
    }
}

inline void HandleDetailTexture(RwRaster *raster)
{
    if ((raster->privateFlags & rwRASTERDETAILTEXTURE) && !gNoDetailTextures && GetMobileEffectSetting() >= 2)
    {
        if (raster->dbEntry->HasDetailTexture())
        {
            // detailTexture counts from 1 (0: none)
            RwTexture *detailTex = TextureDatabaseRuntime::detailTextures[raster->dbEntry->detailTexture - 1];
            _rwGlRasterExt *rasExt = RASTEREXTFROMRASTER(detailTex->raster);

            emu_TextureSetDetailTexture(rasExt->tex, raster->dbEntry->detailTiling);

            textureDetail = 1;
        }
    }
    else if (textureDetail)
    {
        emu_TextureSetDetailTexture(NULL, 0);
        textureDetail = 0;
    }
}

inline void HandleDecalZ(const RwUInt16 flags)
{
    if (flags & rwRASTERDECALZ)
    {
        if (!textureDecalZ)
        {
            EMU_QUEUE1(rqSetZBias, unsigned int, 1);
            EMU_QUEUE1(rqSetCull, unsigned int, RCM_Back);
            textureDecalZ = 1;
        }
    }
    else if (textureDecalZ)
    {
        EMU_QUEUE1(rqSetZBias, unsigned int, 0);
        EMU_QUEUE1(rqSetCull, unsigned int, cModes[RenderState.cullMode]);
        textureDecalZ = 0;
    }
}

inline void HandleNoAlphaTest(const RwUInt16 flags)
{
    if (flags & rwRASTERNOALPHATEST)
        emu_glDisable(GL_ALPHA_TEST);
}

inline void HandleTextureEnhancements(RwRaster *texRaster)
{
    if (texRaster)
    {
        HandleEnhancedDetail(texRaster->privateFlags);
        HandleCameraNormals(texRaster->privateFlags);
        HandleDetailTexture(texRaster);
        HandleForceZOff(texRaster->privateFlags);
        HandleDecalZ(texRaster->privateFlags);
        HandleNoAlphaTest(texRaster->privateFlags);
    }
    else
    {
        HandleEnhancedDetail(0);
        HandleCameraNormals(0);
        HandleForceZOff(0);
        HandleDecalZ(0);
    }
}

void _rwOpenGLRenderStateClose()
{
    if (RenderState.texRaster)
    {
        RwDriverFree(RenderState.texRaster);
        RenderState.texRaster = NULL;
    }

    if (RenderState.texFilterMode)
    {
        RwDriverFree(RenderState.texFilterMode);
        RenderState.texFilterMode = NULL;
    }

    if (RenderState.texAddressModeU)
    {
        RwDriverFree(RenderState.texAddressModeU);
        RenderState.texAddressModeU = NULL;
    }

    if (RenderState.texAddressModeV)
    {
        RwDriverFree(RenderState.texAddressModeV);
        RenderState.texAddressModeV = NULL;
    }
}

void _rwOpenGLInvalidateRStateCachedTexture()
{
    RenderState.texRaster[RenderState.activeTexUnit] = NULL;
}

RwUInt8 _rwOpenGLSetActiveTextureUnit(const RwUInt8 textureUnit)
{
    RenderState.activeTexUnit = 0;

    return 0;
}

RwUInt8 _rwOpenGLGetActiveTextureUnit()
{
    return RenderState.activeTexUnit;
}

void _rwGLHandleBlend(RwRaster *raster)
{
    bool useBlend = false;
    bool useAT = false;

    if ((raster != NULL) && (raster->dbEntry != NULL))
    {
        // AF_None and AF_Full (TDBAlphaFormat): numbers in the original, whose unit has no TDBAlphaFormat
        useAT = raster->dbEntry->alphaFormat != 0;
        useBlend = raster->dbEntry->alphaFormat == 2;
    }
    else
    {
        useBlend = useAT = (RwRasterGetFormat(raster) & rwRASTERFORMATPIXELFORMATMASK) != rwRASTERFORMAT888;
    }

    if (useBlend)
    {
        if (!RenderState.alphaBlendingOn)
        {
            emu_glEnable(GL_BLEND);
        }
    }
    else
    {
        if (!RenderState.alphaBlendingOn)
        {
            emu_glDisable(GL_BLEND);
        }
    }

    RenderState.lastTextureHadAlpha = useBlend;

    if (useAT == true)
    {
        emu_glEnable(GL_ALPHA_TEST);
    }
    else
    {
        emu_glDisable(GL_ALPHA_TEST);
    }
}

RwBool _rwOpenGLSetRenderStateNoExtras(RwRenderState state, void *param)
{
    if (state == rwRENDERSTATETEXTURERASTER)
    {
        RwRaster *texRaster = (RwRaster *)param;

        if (texRaster != NULL)
        {
            _rwGlRasterExt *rasExt;

            if (RenderState.texRaster[RenderState.activeTexUnit] == NULL)
            {
                emu_glEnable(GL_TEXTURE_2D);
            }

            if (RenderState.texRaster[RenderState.activeTexUnit] != texRaster)
            {
                rasExt = RASTEREXTFROMRASTER(texRaster);

                RenderState.texRaster[RenderState.activeTexUnit] = texRaster;

                _rwGLHandleBlend(texRaster);

                if (rasExt->tex)
                {
                    if (texRaster->dbEntry)
                    {
                        if (!emu_ArraysGetShareResource())
                        {
                            TextureDatabaseRuntime::RenderingTextureEntry(texRaster->dbEntry);
                        }
                    }

                    RQWrapMode mode = (RenderState.texAddressModeU[RenderState.activeTexUnit] == rwTEXTUREADDRESSCLAMP)
                                          ? WM_Clamp
                                          : WM_Repeat;

                    rasExt->tex->Select(0);
                    rasExt->tex->SetWrap(mode, mode);
                }

                HandleTextureEnhancements(texRaster);
            }
        }
        else if (RenderState.texRaster[RenderState.activeTexUnit] != NULL)
        {
            emu_glDisable(GL_TEXTURE_2D);
            emu_glDisable(GL_ALPHA_TEST);

            if (RenderState.lastTextureHadAlpha)
            {
                RenderState.lastTextureHadAlpha = FALSE;

                if (!RenderState.alphaBlendingOn)
                {
                    emu_glDisable(GL_BLEND);
                }
            }

            RenderState.texRaster[RenderState.activeTexUnit] = NULL;

            // the slot just cleared, not NULL: a constant argument makes HandleTextureEnhancements cheap enough to
            // inline here, which keeps it from inlining HandleForceZOff (the original does the opposite)
            HandleTextureEnhancements(RenderState.texRaster[RenderState.activeTexUnit]);
        }
    }

    return TRUE;
}

extern "C" RwTextureAddressMode curGlobalMode = rwTEXTUREADDRESSWRAP;

void ResetBlend()
{
    RenderState.srcBlend = rwBLENDZERO;
    RenderState.destBlend = rwBLENDZERO;
}

RwBool _rwOpenGLSetRenderState(RwRenderState state, void *param)
{
    switch (state)
    {
    case rwRENDERSTATEFOGENABLE:
        if (RenderState.fogOn != (RwBool)(RwInt32)(u_native)param)
        {
            RenderState.fogOn = (RwBool)(RwInt32)(u_native)param;

            if (RenderState.fogOn && AllowDistanceFog() == true)
            {
                // red, green, blue: the fog colour state keeps the 0xAARRGGBB long, whose low byte (the RwRGBA's
                // blue) is red
                emu_DistanceFogSetEnabled(1);
                emu_DistanceFogSetup(dgGGlobals.curCamera->fogPlane, dgGGlobals.curCamera->farPlane,
                                     RenderState.fogColor.blue / 255.0f, RenderState.fogColor.green / 255.0f,
                                     RenderState.fogColor.red / 255.0f);
            }
            else
            {
                emu_DistanceFogSetEnabled(0);
            }
        }
        break;

    case rwRENDERSTATEFOGCOLOR:
        *(RwUInt32 *)&RenderState.fogColor = (RwUInt32)(u_native)param;
        break;

    case rwRENDERSTATETEXTUREADDRESS:
    {
        RwTextureAddressMode addressMode = (RwTextureAddressMode)(RwInt32)(u_native)param;

        RenderState.texAddressModeU[RenderState.activeTexUnit] = addressMode;
        RenderState.texAddressModeV[RenderState.activeTexUnit] = addressMode;
        break;
    }

    case rwRENDERSTATETEXTURERASTER:
    {
        RwRaster *texRaster = (RwRaster *)param;

        if (texRaster != NULL)
        {
            _rwGlRasterExt *rasExt;

            if (RenderState.texRaster[RenderState.activeTexUnit] == NULL)
            {
                emu_glEnable(GL_TEXTURE_2D);
            }

            rasExt = RASTEREXTFROMRASTER(texRaster);

            if (RenderState.texRaster[RenderState.activeTexUnit] != texRaster)
            {
                RenderState.texRaster[RenderState.activeTexUnit] = texRaster;

                _rwGLHandleBlend(texRaster);

                if (rasExt->tex)
                {
                    if (texRaster->dbEntry && !emu_ArraysGetShareResource())
                    {
                        TextureDatabaseRuntime::RenderingTextureEntry(texRaster->dbEntry);
                    }

                    RQWrapMode mode = (RenderState.texAddressModeU[RenderState.activeTexUnit] == rwTEXTUREADDRESSCLAMP)
                                          ? WM_Clamp
                                          : WM_Repeat;

                    rasExt->tex->Select(0);
                    rasExt->tex->SetWrap(mode, mode);
                }

                HandleTextureEnhancements(texRaster);
            }
        }
        else if (RenderState.texRaster[RenderState.activeTexUnit] != NULL)
        {
            emu_glDisable(GL_TEXTURE_2D);
            emu_glDisable(GL_ALPHA_TEST);

            if (RenderState.lastTextureHadAlpha)
            {
                RenderState.lastTextureHadAlpha = FALSE;

                if (!RenderState.alphaBlendingOn)
                {
                    emu_glDisable(GL_BLEND);
                }
            }

            RenderState.texRaster[RenderState.activeTexUnit] = NULL;

            // the slot just cleared, not NULL: a constant argument makes HandleTextureEnhancements cheap enough to
            // inline here, which keeps it from inlining HandleForceZOff (the original does the opposite)
            HandleTextureEnhancements(RenderState.texRaster[RenderState.activeTexUnit]);
        }
        break;
    }

    case rwRENDERSTATEVERTEXALPHAENABLE:
        if ((RwBool)(RwInt32)(u_native)param)
        {
            if (!RenderState.alphaBlendingOn)
            {
                RenderState.alphaBlendingOn = TRUE;

                if (!RenderState.lastTextureHadAlpha)
                {
                    emu_glEnable(GL_BLEND);
                }

                _rwOpenGLIm2DSetVertexFuncs(RenderState.depthTestOn, RenderState.depthWriteOn, TRUE);
            }
        }
        else
        {
            if (RenderState.alphaBlendingOn)
            {
                emu_glColor4f(0.0f, 0.0f, 0.0f, 1.0f);

                RenderState.alphaBlendingOn = FALSE;

                if (!RenderState.lastTextureHadAlpha)
                {
                    emu_glDisable(GL_BLEND);
                }

                _rwOpenGLIm2DSetVertexFuncs(RenderState.depthTestOn, RenderState.depthWriteOn, FALSE);
            }
        }
        break;

    case rwRENDERSTATESRCBLEND:
    {
        RwBlendFunction blendFunc = (RwBlendFunction)(RwInt32)(u_native)param;

        if (blendFunc < rwBLENDZERO || blendFunc > rwBLENDSRCALPHASAT)
            return FALSE;
        if (SrcBlendModes[blendFunc] == (RQBlendFactor)-1)
            return FALSE;

        if (RenderState.srcBlend != blendFunc)
        {
            RenderState.srcBlend = blendFunc;
            EMU_QUEUE2(rqBlendFunc, unsigned int, SrcBlendModes[blendFunc], unsigned int,
                       DstBlendModes[RenderState.destBlend]);
        }
        break;
    }

    case rwRENDERSTATEDESTBLEND:
    {
        RwBlendFunction blendFunc = (RwBlendFunction)(RwInt32)(u_native)param;

        if (blendFunc < rwBLENDZERO || blendFunc > rwBLENDINVDESTALPHA)
            return FALSE;

        if (RenderState.destBlend != blendFunc)
        {
            RenderState.destBlend = blendFunc;
            EMU_QUEUE2(rqBlendFunc, unsigned int, SrcBlendModes[RenderState.srcBlend], unsigned int,
                       DstBlendModes[RenderState.destBlend]);
        }
        break;
    }

    case rwRENDERSTATEZWRITEENABLE:
        if (RenderState.depthWriteOn != (RwBool)(RwInt32)(u_native)param)
        {
            RenderState.depthWriteOn = (RwBool)(RwInt32)(u_native)param;
            EMU_QUEUE1(rqEnableDepthWrite, unsigned int, RenderState.depthWriteOn);

            _rwOpenGLIm2DSetVertexFuncs(RenderState.depthTestOn, RenderState.depthWriteOn, RenderState.alphaBlendingOn);
        }
        break;

    case rwRENDERSTATEZTESTENABLE:
        if (RenderState.depthTestOn != (RwBool)(RwInt32)(u_native)param)
        {
            RenderState.depthTestOn = (RwBool)(RwInt32)(u_native)param;

            if (param)
            {
                EMU_QUEUE1(rqDepthFunc, unsigned int, RDF_LEqual);
            }
            else
            {
                EMU_QUEUE1(rqDepthFunc, unsigned int, RDF_Always);
            }

            _rwOpenGLIm2DSetVertexFuncs(RenderState.depthTestOn, RenderState.depthWriteOn, RenderState.alphaBlendingOn);
        }
        break;

    case rwRENDERSTATETEXTUREFILTER:
    {
        RwTextureFilterMode filter = (RwTextureFilterMode)(RwInt32)(u_native)param;

        if (RenderState.texRaster[RenderState.activeTexUnit])
        {
            _rwGlRasterExt *rasExt = RASTEREXTFROMRASTER(RenderState.texRaster[RenderState.activeTexUnit]);

            if (rasExt->tex->HasMips() && rasExt->filterMode != filter)
            {
                // indexed by RwTextureFilterMode
                static RQMipMode filters[7] = {MM_None,          MM_None,         MM_None,        MM_NearestLinear,
                                               MM_NearestLinear, MM_LinearLinear, MM_LinearLinear};
                RwRasterFormat format =
                    (RwRasterFormat)RwRasterGetFormat(RenderState.texRaster[RenderState.activeTexUnit]);

                if (!(format & rwRASTERFORMATMIPMAP))
                {
                    if (filter == rwFILTERMIPNEAREST || filter == rwFILTERMIPLINEAR)
                        filter = rwFILTERNEAREST;
                    else if (filter == rwFILTERLINEARMIPNEAREST || filter == rwFILTERLINEARMIPLINEAR)
                        filter = rwFILTERLINEAR;
                }

                if (filter < rwFILTERNEAREST || filter > rwFILTERLINEARMIPLINEAR)
                    return FALSE;

                rasExt->tex->SetMipMode(filters[filter]);

                rasExt->filterMode = filter;
                RenderState.texFilterMode[RenderState.activeTexUnit] = filter;
            }
        }
        break;
    }

    case rwRENDERSTATETEXTUREPERSPECTIVE:
        return (param != NULL);

    case rwRENDERSTATECULLMODE:
    {
        const RwCullMode cParam = (RwCullMode)(RwInt32)(u_native)param;

        if (RenderState.cullMode != cParam)
        {
            RenderState.cullMode = cParam;
            EMU_QUEUE1(rqSetCull, unsigned int, cModes[cParam]);
        }
        break;
    }

    case rwRENDERSTATESHADEMODE:
    case rwRENDERSTATEALPHATESTFUNCTION:
    case rwRENDERSTATEALPHATESTFUNCTIONREF:
        break;

    default:
        return FALSE;
    }

    return TRUE;
}

RwBool _rwOpenGLGetRenderState(RwRenderState state, void *param)
{
    switch (state)
    {
    case rwRENDERSTATEFOGENABLE:
        *(RwBool *)param = RenderState.fogOn;
        break;

    case rwRENDERSTATEFOGCOLOR:
        *(RwRGBA *)param = RenderState.fogColor;
        break;

    case rwRENDERSTATEFOGTYPE:
        *(RwFogType *)param = RenderState.fogType;
        break;

    case rwRENDERSTATETEXTUREADDRESS:
        if (RenderState.texAddressModeU[RenderState.activeTexUnit] ==
            RenderState.texAddressModeV[RenderState.activeTexUnit])
        {
            *(RwTextureAddressMode *)param = RenderState.texAddressModeU[RenderState.activeTexUnit];
        }
        else
        {
            *(RwTextureAddressMode *)param = rwTEXTUREADDRESSNATEXTUREADDRESS;
        }
        break;

    case rwRENDERSTATETEXTURERASTER:
        *(RwRaster **)param = RenderState.texRaster[RenderState.activeTexUnit];
        break;

    case rwRENDERSTATESHADEMODE:
        *(RwShadeMode *)param = RenderState.shadeMode;
        break;

    case rwRENDERSTATEVERTEXALPHAENABLE:
        *(RwBool *)param = RenderState.alphaBlendingOn;
        break;

    case rwRENDERSTATESRCBLEND:
        *(RwBlendFunction *)param = RenderState.srcBlend;
        break;

    case rwRENDERSTATEDESTBLEND:
        *(RwBlendFunction *)param = RenderState.destBlend;
        break;

    case rwRENDERSTATEZWRITEENABLE:
        *(RwBool *)param = RenderState.depthWriteOn;
        break;

    case rwRENDERSTATEZTESTENABLE:
        *(RwBool *)param = RenderState.depthTestOn;
        break;

    case rwRENDERSTATETEXTUREFILTER:
        *(RwTextureFilterMode *)param = RenderState.texFilterMode[RenderState.activeTexUnit];
        break;

    case rwRENDERSTATETEXTUREPERSPECTIVE:
        *(RwBool *)param = TRUE;
        break;

    case rwRENDERSTATECULLMODE:
        *(RwCullMode *)param = RenderState.cullMode;
        break;

    default:
        return FALSE;
    }

    return TRUE;
}

void _rwOpenGLSetInitialRenderState()
{
    RwUInt8 idx;

    RenderState.depthTestOn = TRUE;
    RenderState.depthWriteOn = TRUE;
    RenderState.srcBlend = rwBLENDSRCALPHA;
    RenderState.destBlend = rwBLENDINVSRCALPHA;
    RenderState.alphaBlendingOn = FALSE;

    RenderState.texRaster = (RwRaster **)RwDriverMalloc(sizeof(RwRaster *));
    RenderState.texFilterMode = (RwTextureFilterMode *)RwDriverMalloc(sizeof(RwTextureFilterMode));
    RenderState.texAddressModeU = (RwTextureAddressMode *)RwDriverMalloc(sizeof(RwTextureAddressMode));
    RenderState.texAddressModeV = (RwTextureAddressMode *)RwDriverMalloc(sizeof(RwTextureAddressMode));

    // one texture unit (_rwOpenGLSetActiveTextureUnit always selects unit 0)
    for (idx = 0; idx < 1; idx++)
    {
        RenderState.texRaster[idx] = NULL;
        RenderState.texAddressModeU[idx] = rwTEXTUREADDRESSWRAP;
        RenderState.texAddressModeV[idx] = rwTEXTUREADDRESSWRAP;
        RenderState.texFilterMode[idx] = rwFILTERLINEAR;
    }

    RenderState.activeTexUnit = 0;
    RenderState.lastTextureHadAlpha = FALSE;
    RenderState.shadeMode = rwSHADEMODEGOURAUD;

    RenderState.stencilOn = FALSE;
    RenderState.stencilFunction = rwSTENCILFUNCTIONALWAYS;
    RenderState.stencilReference = 0;
    RenderState.stencilMask = 1;
    RenderState.stencilWriteMask = 1;
    RenderState.stencilFail = rwSTENCILOPERATIONKEEP;
    RenderState.stencilZFail = rwSTENCILOPERATIONKEEP;
    RenderState.stencilZPass = rwSTENCILOPERATIONKEEP;
    RenderState.stencilClearVal = 0;

    RenderState.fogStart = -1.0f;
    RenderState.fogEnd = -1.0f;

    emu_glClearColor(0.0f, 0.0f, 0.0f, 1.0f);

    emu_glEnable(GL_DEPTH_TEST);
    EMU_QUEUE1(rqEnableDepthWrite, unsigned int, 1);
    EMU_QUEUE1(rqDepthFunc, unsigned int, RDF_LEqual);

    EMU_QUEUE2(rqBlendFunc, unsigned int, RBF_SrcAlpha, unsigned int, RBF_InvSrcAlpha);
    EMU_QUEUE1(rqEnableBlend, unsigned int, 0);

    emu_glDisable(GL_ALPHA_TEST);

    {
        RwInt32 i;
        GLfloat zerocol[4] = {0.0f, 0.0f, 0.0f, 1.0f};

        emu_glLightModelfv(GL_LIGHT_MODEL_AMBIENT, zerocol);

        // the emulator's eight lights
        for (i = 0; i < 8; i++)
        {
            emu_glLightfv(GL_LIGHT0 + i, GL_AMBIENT, zerocol);
            emu_glLightfv(GL_LIGHT0 + i, GL_DIFFUSE, zerocol);
            emu_glLightfv(GL_LIGHT0 + i, GL_SPECULAR, zerocol);
            emu_glDisable(GL_LIGHT0 + i);
        }

        emu_glMaterialfv(GL_FRONT_AND_BACK, GL_AMBIENT, zerocol);
        emu_glMaterialfv(GL_FRONT_AND_BACK, GL_DIFFUSE, zerocol);
        emu_glMaterialfv(GL_FRONT_AND_BACK, GL_SPECULAR, zerocol);
    }

    emu_glDisable(GL_LIGHTING);

    RenderState.cullMode = rwCULLMODECULLBACK;
    EMU_QUEUE1(rqSetCull, unsigned int, cModes[RenderState.cullMode]);

    emu_glMatrixMode(GL_PROJECTION);
    emu_glLoadIdentity();

    emu_glMatrixMode(EMU_MATRIXMODE_VIEW);
    emu_glLoadIdentity();

    emu_glMatrixMode(GL_MODELVIEW);
    emu_glLoadIdentity();
}

void RwOpenGLSetStencilClear(RwUInt32 stencilValue)
{
    if (RenderState.stencilClearVal != stencilValue)
    {
        RenderState.stencilClearVal = stencilValue;
        emu_glClearStencil(stencilValue);
    }
}

RwUInt32 RwOpenGLGetStencilClear()
{
    return RenderState.stencilClearVal;
}
