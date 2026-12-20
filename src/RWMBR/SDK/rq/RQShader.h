// Partial: declarations are added as decompiled units need them.
#pragma once

// Bits of the shader flags (gl2toes2's curShaderStateFlags, EmuShader::programFlags): the features a shader is built
// with, read off what RQShader::BuildSource (RQES2ShaderBuilder.cpp) writes for each and the emulator calls that set
// them. Macros: the DWARF names none, and no compile unit that uses them carries an enum for them. Names ours, not
// the original's (unconfirmed)
#define SHADERFLAG_ALPHATEST 0x1  // GL_ALPHA_TEST: discard below a threshold
#define SHADERFLAG_LIGHTING 0x2  // GL_LIGHTING: ambient, material and directional light uniforms
#define SHADERFLAG_ALPHAMODULATE 0x4  // AlphaModulate scales the output alpha (emu_EnableAlphaModulate)
#define SHADERFLAG_COLORMATERIAL 0x8  // lit, and the vertex colour is the emissive term (GL_COLOR_MATERIAL)
#define SHADERFLAG_VERTEXCOLOR 0x10  // the vertex (or global) colour modulates the output (Out_Color)
#define SHADERFLAG_TEXTURE 0x20  // GL_TEXTURE_2D: the diffuse texture
#define SHADERFLAG_ENVMAP 0x40  // the environment map from reflected texture coordinates (emu_SetEnvMap's mode 0)
#define SHADERFLAG_SKIN3WEIGHTS 0x80  // skinned, three bone weights
#define SHADERFLAG_SKIN4WEIGHTS 0x100  // skinned, four bone weights
#define SHADERFLAG_SKIN (SHADERFLAG_SKIN3WEIGHTS | SHADERFLAG_SKIN4WEIGHTS)
#define SHADERFLAG_CAMERANORMALS 0x200  // normals facing the camera (emu_SetCameraBasedNormals)
#define SHADERFLAG_FOG 0x400  // distance fog (emu_DistanceFogSetEnabled)
#define SHADERFLAG_ENHANCEDDETAIL 0x800  // sharper texture sampling (emu_TexturingSetEnhancedDetail)
#define SHADERFLAG_BACKLIGHT 0x1000  // a back light opposite the first directional light (emu_LightingSetBackLight)
#define SHADERFLAG_DIRLIGHT1 0x2000  // the first directional light
#define SHADERFLAG_DIRLIGHT2 0x4000  // the second directional light
#define SHADERFLAG_DIRLIGHT3 0x8000  // the third directional light
#define SHADERFLAG_DIRLIGHTS (SHADERFLAG_DIRLIGHT1 | SHADERFLAG_DIRLIGHT2 | SHADERFLAG_DIRLIGHT3)
#define SHADERFLAG_DETAILTEXTURE \
    0x10000  // a detail texture in the environment map's slot (emu_TextureSetDetailTexture)
#define SHADERFLAG_TEXCOORDFIXED 0x20000  // fixed-point texture coordinates (the shader divides by 512)
#define SHADERFLAG_TEXCOORDPROJECTED 0x40000  // four-component texture coordinates (the shader divides by w)
#define SHADERFLAG_WATER 0x80000  // the water's detail texture and alpha blend (WaterSpecs)
#define SHADERFLAG_COLOR2 0x100000  // a second vertex colour, mixed in by ColorInterp
#define SHADERFLAG_GLOBALCOLOR 0x200000  // no colour array: the global colour, a constant attribute
#define SHADERFLAG_BYTENORMALS 0x400000  // unsigned byte normals
#define SHADERFLAG_RENDERSPHERE 0x800000  // render into a sphere map around the camera (emu_SetRenderingSphere)
#define SHADERFLAG_REFLECTION 0x1000000  // the environment map from the reflection vector (emu_SetEnvMap's mode 1)
#define SHADERFLAG_TEXMATRIX 0x2000000  // texture coordinates through the texture matrix
#define SHADERFLAG_GAMMA 0x4000000  // brighten the output by half (emu_GammaSet)

enum RQShaderVectorConstantID
{
    SCV_AmbientLightColor,
    SCV_DirLightDiffuseColor,
    SCV_DirLightDirection,
    SCV_DirBackLightDirection,
    SCV_DirLight2DiffuseColor,
    SCV_DirLight2Direction,
    SCV_DirLight3DiffuseColor,
    SCV_DirLight3Direction,
    SCV_MaterialEmissive,
    SCV_MaterialAmbient,
    SCV_MaterialDiffuse,
    SCV_EnvMapCoefficient,
    SCV_CameraPosition,
    SCV_FogDistances,
    SCV_FogColor,
    SCV_ContrastMult,
    SCV_ContrastAdd,
    SCV_DetailTilingFactor,
    SCV_AlphaModulate,
    SCV_ColorInterp,
    SCV_RedGrade,
    SCV_GreenGrade,
    SCV_BlueGrade,
    SCV_WaterSpecs,
    SCV_MAX,
};

enum RQShaderMatrixConstantID
{
    SCM_ProjectionMatrix,
    SCM_ViewMatrix,
    SCM_ObjectMatrix,
    SCM_NormalMatrix,
    SCM_MAX,
};

enum RQConstantType
{
    RQCT_Float,
    RQCT_Vec2,
    RQCT_Vec3,
    RQCT_Vec4,
    RQCT_Mat33,
    RQCT_Mat44,
    RQCT_Bones,
    RQCT_Attribute,
    RQCT_MAX,
};

class RQShader
{
protected:
    RQShader() {}
public:
    virtual ~RQShader() {}
    virtual void SetVectorConstant(RQShaderVectorConstantID, const float *, int) = 0;
    virtual void SetMatrixConstant(RQShaderMatrixConstantID, const float *) = 0;
    virtual void SetBonesConstant(int, const float *) = 0;
    virtual void SetColorAttribute(const float *) = 0;
    virtual void Select() = 0;
    static bool BuildSource(unsigned int flags, const char **pixelSource, const char **vertexSource);
};
