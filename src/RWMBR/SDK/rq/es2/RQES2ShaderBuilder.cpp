#include <stdio.h>
#include <string.h>
#include "RQES2.h"
#include "../RQShader.h"
#include "../../../../OSWrapper/OS_BASE/OS/OSSystem.h"

struct ShaderCreator
{
    char shaderSrc[8193];

    void Reset() { shaderSrc[0] = '\0'; }
    void AppendLine(const char *line) { strcat(shaderSrc, line); }
};

static ShaderCreator pixelSrc;
static ShaderCreator vertexSrc;

#define PXL(...) \
    { \
        char buffer[512]; \
        snprintf(buffer, 512, __VA_ARGS__); \
        pixelSrc.AppendLine(buffer); \
    }
#define VTX(...) \
    { \
        char buffer[512]; \
        snprintf(buffer, 512, __VA_ARGS__); \
        vertexSrc.AppendLine(buffer); \
    }

void BuildPixelSource(unsigned int flags)
{
    const bool isTegra2 = OS_SystemChip() == OSDC_Tegra3;

    PXL("precision mediump float;");
    if (flags & SHADERFLAG_TEXTURE)
    {
        PXL("uniform sampler2D Diffuse;");
        PXL("varying mediump vec2 Out_Tex0;");
    }
    if (flags & (SHADERFLAG_ENVMAP | SHADERFLAG_REFLECTION))
    {
        PXL("uniform sampler2D EnvMap;");
        PXL("uniform lowp float EnvMapCoefficient;");
#ifdef SAMP_BUILD
        PXL("varying lowp float Out_Fresnel;");
#endif
        if (flags & SHADERFLAG_ENVMAP)
            PXL("varying mediump vec2 Out_Tex1;")
        else
            PXL("varying mediump vec3 Out_Refl;")
    }
    else if (flags & SHADERFLAG_DETAILTEXTURE)
    {
        PXL("uniform sampler2D EnvMap;");
        PXL("uniform float DetailTiling;");
    }
    if (flags & SHADERFLAG_FOG)
    {
        PXL("varying mediump float Out_FogAmt;");
        PXL("uniform lowp vec3 FogColor;");
    }
    // Two tests, as the line table has them: the compare is on the `||` (column 45 here, 46 a level deeper, 39 characters
    // into the condition: longer than `(flags & 0x10) `, a name of 28 characters in `(flags & NAME) `), and
    // BuildVertexSource reuses the first test's `flags & SHADERFLAG_VERTEXCOLOR` (column 13). EarlyCSE merges only the
    // single-compare spellings, so with one `flags & (SHADERFLAG_VERTEXCOLOR | SHADERFLAG_LIGHTING)` the else arm's
    // branch below keeps its successor order and the literal pool its entries' order the other way round.
    if ((flags & SHADERFLAG_VERTEXCOLOR) || (flags & SHADERFLAG_LIGHTING))
        PXL("varying lowp vec4 Out_Color;");
    if ((flags & SHADERFLAG_DIRLIGHT1) && (flags & (SHADERFLAG_ENVMAP | SHADERFLAG_SKIN | SHADERFLAG_REFLECTION)))
        PXL("varying lowp vec3 Out_Spec;");
    if (flags & SHADERFLAG_ALPHAMODULATE)
        PXL("uniform lowp float AlphaModulate;");
    if (flags & SHADERFLAG_WATER)
    {
        PXL("varying mediump vec2 Out_WaterDetail;");
        PXL("varying mediump vec2 Out_WaterDetail2;");
        PXL("varying mediump float Out_WaterAlphaBlend;");
    }

    // Unused (the DWARF has it, a constant 0 from here on)
    float doAlphaDisacrd = 0.0f;

    PXL("void main()");
    PXL("{");
    PXL("lowp vec4 fcolor;");
    if (flags & SHADERFLAG_TEXTURE)
    {
        if (flags & SHADERFLAG_ENHANCEDDETAIL)
            PXL("lowp vec4 diffuseColor = texture2D(Diffuse, Out_Tex0, -1.5);")
        else if (RQHasCap(RQC_SlowGPU))
            PXL("lowp vec4 diffuseColor = texture2D(Diffuse, Out_Tex0);")
        else
            PXL("lowp vec4 diffuseColor = texture2D(Diffuse, Out_Tex0, -0.5);")
        PXL("fcolor = diffuseColor;");
        if ((flags & SHADERFLAG_VERTEXCOLOR) || (flags & SHADERFLAG_LIGHTING))
        {
            if (flags & SHADERFLAG_DETAILTEXTURE)
            {
                if (flags & SHADERFLAG_WATER)
                {
                    PXL("float waterDetail = texture2D(EnvMap, Out_WaterDetail, -1.0).x + texture2D(EnvMap, "
                        "Out_WaterDetail2, -1.0).x;");
                    PXL("fcolor *= vec4(Out_Color.xyz * waterDetail * 1.1, Out_Color.w);");
                }
                else
                    PXL("fcolor *= vec4(Out_Color.xyz * texture2D(EnvMap, Out_Tex0.xy * DetailTiling, -0.5).xyz * 2.0, "
                        "Out_Color.w);")
            }
            else
                PXL("fcolor *= Out_Color;")
        }
        if (flags & SHADERFLAG_WATER)
            PXL("fcolor.a += Out_WaterAlphaBlend;");
        if (flags & SHADERFLAG_ENVMAP)
#ifdef SAMP_BUILD
            PXL("fcolor.xyz = mix(fcolor.xyz, max(texture2D(EnvMap, Out_Tex1).xyz, fcolor.xyz * 0.72), clamp(EnvMapCoefficient * Out_Fresnel * 1.15, 0.0, 0.72));");
#else
            PXL("fcolor.xyz = mix(fcolor.xyz, texture2D(EnvMap, Out_Tex1).xyz, EnvMapCoefficient);");
#endif
    }
    else
    {
        if ((flags & SHADERFLAG_VERTEXCOLOR) || (flags & SHADERFLAG_LIGHTING))
            PXL("fcolor = Out_Color;")
        else
            PXL("fcolor = 0.0;")
        if (flags & SHADERFLAG_ENVMAP)
#ifdef SAMP_BUILD
            PXL("fcolor.xyz = mix(fcolor.xyz, max(texture2D(EnvMap, Out_Tex1).xyz, fcolor.xyz * 0.72), clamp(EnvMapCoefficient * Out_Fresnel * 1.15, 0.0, 0.72));");
#else
            PXL("fcolor.xyz = mix(fcolor.xyz, texture2D(EnvMap, Out_Tex1).xyz, EnvMapCoefficient);");
#endif
    }
    if (flags & SHADERFLAG_REFLECTION)
    {
#ifdef SAMP_BUILD
        if (!(flags & SHADERFLAG_DIRLIGHT1))
        {
            // Discrete organic rain-water puddles on roads (RenderRoads calls DeActivateDirectional()):
            // Use smooth paraboloid mapping (no zenith starburst pinch!) and multi-octave UV noise
            // so only organic puddle patches are wet & reflective while surrounding asphalt stays normal.
            PXL("vec2 pUV = Out_Refl.xy / (1.0 + max(Out_Refl.z, 0.0));");
            PXL("vec2 ReflPos = clamp(pUV * 0.48 + vec2(0.5, 0.5), 0.02, 0.98);");
            PXL("lowp vec4 ReflTexture = texture2D(EnvMap, ReflPos);");
            PXL("lowp float roadLuma = dot(fcolor.xyz, vec3(0.299, 0.587, 0.114));");
            if (flags & SHADERFLAG_TEXTURE)
            {
                PXL("lowp float n1 = sin(Out_Tex0.x * 5.3 + cos(Out_Tex0.y * 4.7) * 1.6);");
                PXL("lowp float n2 = cos(Out_Tex0.y * 7.1 - sin(Out_Tex0.x * 6.2) * 1.4);");
                PXL("lowp float n3 = sin((Out_Tex0.x + Out_Tex0.y) * 3.1);");
                PXL("lowp float pNoise = (n1 + n2 + n3 * 0.7) * 0.37 + 0.5;");
                PXL("lowp float puddleMask = smoothstep(0.54, 0.76, pNoise) * clamp(1.15 - roadLuma * 1.1, 0.0, 1.0);");
            }
            else
            {
                PXL("lowp float puddleMask = 0.0;");
            }
            PXL("lowp float roadRefl = clamp(EnvMapCoefficient * Out_Fresnel * 1.35 * puddleMask, 0.0, 0.55);");
            PXL("lowp vec3 wetDark = fcolor.xyz * mix(1.0, 0.70, puddleMask);");
            PXL("lowp vec3 reflCol = ReflTexture.xyz * ReflTexture.xyz * 1.10;");
            PXL("fcolor.xyz = mix(wetDark, max(reflCol, wetDark * 0.85), roadRefl);");
        }
        else
        {
            PXL("vec2 ReflPos = (Out_Refl.xy / max(length(Out_Refl.xy), 0.0001)) * (Out_Refl.z * 0.5 + 0.5);");
            PXL("ReflPos = (ReflPos * vec2(0.5,0.5)) + vec2(0.5,0.5);");
            PXL("lowp vec4 ReflTexture = texture2D(EnvMap, ReflPos);");
            PXL("lowp float reflAmt = clamp(EnvMapCoefficient * Out_Fresnel * 1.15, 0.0, 0.72);");
            PXL("fcolor.xyz = mix(fcolor.xyz, max(ReflTexture.xyz, fcolor.xyz * 0.72), reflAmt);");
            PXL("fcolor.w += ReflTexture.b * 0.125;");
        }
#else
        PXL("vec2 ReflPos = normalize(Out_Refl.xy) * (Out_Refl.z * 0.5 + 0.5);");
        PXL("ReflPos = (ReflPos * vec2(0.5,0.5)) + vec2(0.5,0.5);");
        PXL("lowp vec4 ReflTexture =  texture2D(EnvMap, ReflPos);");
        PXL("fcolor.xyz = mix(fcolor.xyz,ReflTexture.xyz, EnvMapCoefficient);");
        PXL("fcolor.w += ReflTexture.b * 0.125;");
#endif
    }
    if (!RQHasCap(RQC_LowMemory) && (flags & SHADERFLAG_DIRLIGHT1) &&
        (flags & (SHADERFLAG_ENVMAP | SHADERFLAG_SKIN | SHADERFLAG_REFLECTION)))
        PXL("fcolor.xyz += Out_Spec;");
    if (!RQHasCap(RQC_LowMemory) && (flags & SHADERFLAG_FOG))
        PXL("fcolor.xyz = mix(fcolor.xyz, FogColor, Out_FogAmt);");
    if (flags & SHADERFLAG_GAMMA)
        PXL("fcolor.xyz += fcolor.xyz * 0.5;");
#ifdef SAMP_BUILD
    // Subtle filmic S-curve + vibrance lift on 3D lit world (never touches 2D HUD/ImGui/CEF)
    if (flags & SHADERFLAG_LIGHTING)
    {
        PXL("lowp vec3 fc = clamp(fcolor.xyz, 0.0, 1.0);");
        PXL("lowp float luma = dot(fc, vec3(0.299, 0.587, 0.114));");
        PXL("fc = mix(vec3(luma), fc, 1.18);");
        PXL("fc = mix(fc, fc * fc * (3.0 - 2.0 * fc), 0.24);");
        PXL("fcolor.xyz = clamp(fc, 0.0, 1.0);");
    }
#endif
    PXL("gl_FragColor = fcolor;");

    if (flags & SHADERFLAG_ALPHATEST)
    {
        PXL("/*ATBEGIN*/");
        if (isTegra2 && (flags & SHADERFLAG_TEXTURE))
        {
            if (flags & SHADERFLAG_ENHANCEDDETAIL)
                PXL("if (diffuseColor.a < 0.8) { discard; }")
            else if (flags & SHADERFLAG_CAMERANORMALS)
            {
                PXL("gl_FragColor.a = Out_Color.a;");
                PXL("if (diffuseColor.a < 0.5) { discard; }");
            }
            else
                PXL("if (diffuseColor.a < 0.2) { discard; }")
        }
        else
        {
            if (flags & SHADERFLAG_ENHANCEDDETAIL)
                PXL("if (gl_FragColor.a < 0.8) { discard; }")
            else if (flags & SHADERFLAG_CAMERANORMALS)
            {
                PXL("if (gl_FragColor.a < 0.5) { discard; }");
                PXL("gl_FragColor.a = Out_Color.a;");
            }
            else
                PXL("if (gl_FragColor.a < 0.2) { discard; }")
        }
        PXL("/*ATEND*/");
    }
    if (flags & SHADERFLAG_ALPHAMODULATE)
        PXL("gl_FragColor.a *= AlphaModulate;");
    PXL("}");
}

// defined in Code/win/osw.cpp
int GetMobileEffectSetting();

void BuildVertexSource(unsigned int flags)
{
    VTX("#version 100\n");
    VTX("precision highp float;");
    VTX("uniform mat4 ProjMatrix;");
    VTX("uniform mat4 ViewMatrix;");
    VTX("uniform mat4 ObjMatrix;");
    if (flags & SHADERFLAG_LIGHTING)
    {
        VTX("uniform lowp vec3 AmbientLightColor;");
        VTX("uniform lowp vec4 MaterialEmissive;");
        VTX("uniform lowp vec4 MaterialAmbient;");
        VTX("uniform lowp vec4 MaterialDiffuse;");
        if (flags & SHADERFLAG_DIRLIGHT1)
        {
            VTX("uniform lowp vec3 DirLightDiffuseColor;");
            VTX("uniform vec3 DirLightDirection;");
            if (GetMobileEffectSetting() == 3 && (flags & (SHADERFLAG_SKIN | SHADERFLAG_BACKLIGHT)))
                VTX("uniform vec3 DirBackLightDirection;");
        }
        if (flags & SHADERFLAG_DIRLIGHT2)
        {
            VTX("uniform lowp vec3 DirLight2DiffuseColor;");
            VTX("uniform vec3 DirLight2Direction;");
        }
        if (flags & SHADERFLAG_DIRLIGHT3)
        {
            VTX("uniform lowp vec3 DirLight3DiffuseColor;");
            VTX("uniform vec3 DirLight3Direction;");
        }
    }
    VTX("attribute vec3 Position;");
    VTX("attribute vec3 Normal;");
    if (flags & SHADERFLAG_TEXTURE)
    {
        if (flags & SHADERFLAG_TEXCOORDPROJECTED)
            VTX("attribute vec4 TexCoord0;")
        else
            VTX("attribute vec2 TexCoord0;")
    }
    VTX("attribute vec4 GlobalColor;");
    if (flags & SHADERFLAG_SKIN)
    {
        VTX("attribute vec4 BoneWeight;");
        VTX("attribute vec4 BoneIndices;");
        VTX("uniform highp vec4 Bones[%d];", RQMaxBones * 3);
    }
    if (flags & SHADERFLAG_TEXTURE)
        VTX("varying mediump vec2 Out_Tex0;");
    if (flags & SHADERFLAG_TEXMATRIX)
        VTX("uniform mat3 NormalMatrix;");
    if (flags & (SHADERFLAG_ENVMAP | SHADERFLAG_REFLECTION))
    {
        if (flags & SHADERFLAG_ENVMAP)
            VTX("varying mediump vec2 Out_Tex1;")
        else
            VTX("varying mediump vec3 Out_Refl;")
#ifdef SAMP_BUILD
        VTX("varying lowp float Out_Fresnel;");
#endif
        VTX("uniform lowp float EnvMapCoefficient;");
    }
    if (flags & (SHADERFLAG_ENVMAP | SHADERFLAG_SKIN | SHADERFLAG_CAMERANORMALS | SHADERFLAG_FOG | SHADERFLAG_WATER |
                 SHADERFLAG_RENDERSPHERE | SHADERFLAG_REFLECTION))
        VTX("uniform vec3 CameraPosition;");
    if (flags & SHADERFLAG_FOG)
    {
        VTX("varying mediump float Out_FogAmt;");
        VTX("uniform vec3 FogDistances;");
    }
    if (flags & SHADERFLAG_WATER)
    {
        VTX("uniform vec3 WaterSpecs;");
        VTX("varying mediump vec2 Out_WaterDetail;");
        VTX("varying mediump vec2 Out_WaterDetail2;");
        VTX("varying mediump float Out_WaterAlphaBlend;");
    }
    if (flags & SHADERFLAG_COLOR2)
    {
        VTX("attribute vec4 Color2;");
        VTX("uniform lowp float ColorInterp;");
    }
    // two tests as in BuildPixelSource: the original's line 509 test reuses this one's `flags & SHADERFLAG_VERTEXCOLOR`
    if ((flags & SHADERFLAG_VERTEXCOLOR) || (flags & SHADERFLAG_LIGHTING))
        VTX("varying lowp vec4 Out_Color;");
    if ((flags & SHADERFLAG_DIRLIGHT1) && (flags & (SHADERFLAG_ENVMAP | SHADERFLAG_SKIN | SHADERFLAG_REFLECTION)))
        VTX("varying lowp vec3 Out_Spec;");

    VTX("void main() {");
    {
        if (flags & SHADERFLAG_SKIN)
        {
            VTX("\tivec4 BlendIndexArray = ivec4(BoneIndices);");
            VTX("\tmat4 BoneToLocal;");
            VTX("\tBoneToLocal[0] = Bones[BlendIndexArray.x*3] * BoneWeight.x;");
            VTX("\tBoneToLocal[1] = Bones[BlendIndexArray.x*3+1] * BoneWeight.x;");
            VTX("\tBoneToLocal[2] = Bones[BlendIndexArray.x*3+2] * BoneWeight.x;");
            VTX("\tBoneToLocal[3] = vec4(0.0,0.0,0.0,1.0);");
            VTX("\tBoneToLocal[0] += Bones[BlendIndexArray.y*3] * BoneWeight.y;");
            VTX("\tBoneToLocal[1] += Bones[BlendIndexArray.y*3+1] * BoneWeight.y;");
            VTX("\tBoneToLocal[2] += Bones[BlendIndexArray.y*3+2] * BoneWeight.y;");
            VTX("\tBoneToLocal[0] += Bones[BlendIndexArray.z*3] * BoneWeight.z;");
            VTX("\tBoneToLocal[1] += Bones[BlendIndexArray.z*3+1] * BoneWeight.z;");
            VTX("\tBoneToLocal[2] += Bones[BlendIndexArray.z*3+2] * BoneWeight.z;");
            if (flags & SHADERFLAG_SKIN4WEIGHTS)
            {
                VTX("\tBoneToLocal[0] += Bones[BlendIndexArray.w*3] * BoneWeight.w;");
                VTX("\tBoneToLocal[1] += Bones[BlendIndexArray.w*3+1] * BoneWeight.w;");
                VTX("\tBoneToLocal[2] += Bones[BlendIndexArray.w*3+2] * BoneWeight.w;");
            }
            VTX("\tvec4 WorldPos = ObjMatrix * (vec4(Position,1.0) * BoneToLocal);");
        }
        else
            VTX("\tvec4 WorldPos = ObjMatrix * vec4(Position,1.0);")

        if (flags & SHADERFLAG_RENDERSPHERE)
        {
            VTX("    vec3 ReflVector = WorldPos.xyz - CameraPosition.xyz;");
            VTX("\tvec3 ReflPos = normalize(ReflVector);");
#ifdef SAMP_BUILD
            VTX("    ReflPos.xy = (ReflPos.xy / max(length(ReflPos.xy), 0.0001)) * (ReflPos.z * 0.5 + 0.5);");
#else
            VTX("    ReflPos.xy = normalize(ReflPos.xy) * (ReflPos.z * 0.5 + 0.5);");
#endif
            VTX("\tgl_Position = vec4(ReflPos.xy, length(ReflVector) * 0.002, 1.0);");
        }
        else
        {
            VTX("\tvec4 ViewPos = ViewMatrix * WorldPos;");
            VTX("\tgl_Position = ProjMatrix * ViewPos;");
        }

        if (flags & SHADERFLAG_LIGHTING)
        {
            if ((flags & (SHADERFLAG_ALPHATEST | SHADERFLAG_CAMERANORMALS)) ==
                    (SHADERFLAG_ALPHATEST | SHADERFLAG_CAMERANORMALS) &&
                (flags & SHADERFLAG_DIRLIGHTS))
                VTX("vec3 WorldNormal = normalize(vec3(WorldPos.xy - CameraPosition.xy, 0.0001)) * 0.85;")
            else if (flags & SHADERFLAG_SKIN)
                VTX("vec3 WorldNormal = mat3(ObjMatrix) * (Normal * mat3(BoneToLocal));")
            else
                VTX("vec3 WorldNormal = (ObjMatrix * vec4(Normal,0.0)).xyz;")
        }
        else if (flags & (SHADERFLAG_ENVMAP | SHADERFLAG_REFLECTION))
#ifdef SAMP_BUILD
            VTX("vec3 WorldNormal = vec3(0.0, 0.0, 1.0);")
#else
            VTX("vec3 WorldNormal = vec3(0.0, 0.0, 0.0);")
#endif

        if (!RQHasCap(RQC_LowMemory) && (flags & SHADERFLAG_FOG))
            VTX("Out_FogAmt = clamp((length(WorldPos.xyz - CameraPosition.xyz) - FogDistances.x) * FogDistances.z, 0.0, "
                "0.90);");

        if (flags & SHADERFLAG_TEXTURE)
        {
            char texSrcBuffer[256];
            if (flags & SHADERFLAG_TEXCOORDPROJECTED)
                snprintf(texSrcBuffer, 256, "TexCoord0.xy / TexCoord0.w");
            else if (flags & SHADERFLAG_TEXCOORDFIXED)
                snprintf(texSrcBuffer, 256, "TexCoord0 / 512.0");
            else
                snprintf(texSrcBuffer, 256, "TexCoord0");
            if (flags & SHADERFLAG_TEXMATRIX)
                VTX("Out_Tex0 = (NormalMatrix * vec3(%s, 1.0)).xy;", texSrcBuffer)
            else
                VTX("Out_Tex0 = %s;", texSrcBuffer)
        }

        if (flags & (SHADERFLAG_ENVMAP | SHADERFLAG_REFLECTION))
        {
            VTX("vec3 reflVector = normalize(WorldPos.xyz - CameraPosition.xyz);");
#ifdef SAMP_BUILD
            if ((flags & SHADERFLAG_REFLECTION) && !(flags & SHADERFLAG_DIRLIGHT1))
            {
                VTX("vec3 roadN = vec3(0.0, 0.0, 1.0);");
                VTX("Out_Fresnel = clamp(0.04 + 0.96 * pow(1.0 - max(dot(roadN, -reflVector), 0.0), 4.0), 0.04, 1.0);");
                VTX("reflVector = reflVector - 2.0 * dot(reflVector, roadN) * roadN;");
            }
            else
            {
                VTX("Out_Fresnel = clamp(0.28 + 0.72 * pow(1.0 - max(dot(WorldNormal, -reflVector), 0.0), 3.0), 0.25, 1.0);");
                VTX("reflVector = reflVector - 2.0 * dot(reflVector, WorldNormal) * WorldNormal;");
            }
#else
            VTX("reflVector = reflVector - 2.0 * dot(reflVector, WorldNormal) * WorldNormal;");
#endif
            if (flags & SHADERFLAG_REFLECTION)
                VTX("Out_Refl = reflVector;")
            else
                VTX("Out_Tex1 = vec2(length(reflVector.xy), (reflVector.z * 0.5) + 0.25);")
        }

        char colorSource[512];
        if (flags & SHADERFLAG_COLOR2)
        {
            VTX("lowp vec4 InterpColor = mix(GlobalColor, Color2, ColorInterp);");
            strcpy(colorSource, "InterpColor");
        }
        else
            strcpy(colorSource, "GlobalColor");

        if (flags & SHADERFLAG_LIGHTING)
        {
            VTX("vec3 Out_LightingColor;");
#ifdef SAMP_BUILD
            // Sky-to-ground hemisphere ambient gradient for natural 3D depth on buildings, cars & peds
            VTX("float hemi = mix(0.86, 1.12, clamp(WorldNormal.z * 0.5 + 0.5, 0.0, 1.0));");
            if (flags & SHADERFLAG_COLORMATERIAL)
            {
                if (flags & SHADERFLAG_CAMERANORMALS)
                    VTX("Out_LightingColor = AmbientLightColor * MaterialAmbient.xyz * 1.5 * hemi;")
                else
                    VTX("Out_LightingColor = AmbientLightColor * MaterialAmbient.xyz * hemi + %s.xyz;", colorSource)
            }
            else
                VTX("Out_LightingColor = AmbientLightColor * MaterialAmbient.xyz * hemi + MaterialEmissive.xyz;")
#else
            if (flags & SHADERFLAG_COLORMATERIAL)
            {
                if (flags & SHADERFLAG_CAMERANORMALS)
                    VTX("Out_LightingColor = AmbientLightColor * MaterialAmbient.xyz * 1.5;")
                else
                    VTX("Out_LightingColor = AmbientLightColor * MaterialAmbient.xyz + %s.xyz;", colorSource)
            }
            else
                VTX("Out_LightingColor = AmbientLightColor * MaterialAmbient.xyz + MaterialEmissive.xyz;")
#endif
            if (flags & SHADERFLAG_DIRLIGHTS)
            {
                if (flags & SHADERFLAG_DIRLIGHT1)
                {
#ifdef SAMP_BUILD
                    if (GetMobileEffectSetting() == 3 && (flags & (SHADERFLAG_SKIN | SHADERFLAG_BACKLIGHT)))
                        VTX("Out_LightingColor += (max(dot(DirLightDirection, WorldNormal), 0.0) + "
                            "0.22 * max(dot(DirBackLightDirection, WorldNormal), 0.0)) * DirLightDiffuseColor;")
                    else
                        VTX("Out_LightingColor += max(dot(DirLightDirection, WorldNormal), 0.0) * DirLightDiffuseColor;")
#else
                    if (GetMobileEffectSetting() == 3 && (flags & (SHADERFLAG_SKIN | SHADERFLAG_BACKLIGHT)))
                        VTX("Out_LightingColor += (max(dot(DirLightDirection, WorldNormal), 0.0) + "
                            "max(dot(DirBackLightDirection, WorldNormal), 0.0)) * DirLightDiffuseColor;")
                    else
                        VTX("Out_LightingColor += max(dot(DirLightDirection, WorldNormal), 0.0) * DirLightDiffuseColor;")
#endif
                }
                if (flags & SHADERFLAG_DIRLIGHT2)
                    VTX("Out_LightingColor += max(dot(DirLight2Direction, WorldNormal), 0.0) * DirLight2DiffuseColor;");
                if (flags & SHADERFLAG_DIRLIGHT3)
                    VTX("Out_LightingColor += max(dot(DirLight3Direction, WorldNormal), 0.0) * DirLight3DiffuseColor;");
            }
        }

        if ((flags & SHADERFLAG_VERTEXCOLOR) || (flags & SHADERFLAG_LIGHTING))
        {
            if (flags & SHADERFLAG_LIGHTING)
            {
                if (flags & SHADERFLAG_VERTEXCOLOR)
                    VTX("Out_Color = vec4((Out_LightingColor.xyz + %s.xyz * 1.5) * MaterialDiffuse.xyz, "
                        "(MaterialAmbient.w) * %s.w);",
                        colorSource, colorSource)
                else
                    VTX("Out_Color = vec4(Out_LightingColor * MaterialDiffuse.xyz, MaterialAmbient.w * %s.w);",
                        colorSource)
                VTX("Out_Color = clamp(Out_Color, 0.0, 1.0);");
            }
            else
                VTX("Out_Color = %s;", colorSource)
        }

        if (!RQHasCap(RQC_LowMemory) && (flags & SHADERFLAG_DIRLIGHT1))
        {
            if (flags & (SHADERFLAG_ENVMAP | SHADERFLAG_REFLECTION))
            {
                float specPow = RQHasCap(RQC_IsMali) ? 9.0f : 10.0f;
#ifdef SAMP_BUILD
                // Dual-lobe clearcoat sun specular (clamped >= 0 before pow to prevent D3D11 NaN)
                VTX("float rDotL = max(dot(reflVector, DirLightDirection), 0.0);");
                VTX("float specAmt = (pow(rDotL, 28.0) * 1.35 + pow(rDotL, 8.0) * 0.45) * EnvMapCoefficient;");
#else
                VTX("float specAmt = max(pow(dot(reflVector, DirLightDirection), %.1f), 0.0) * EnvMapCoefficient * 2.0;",
                    specPow);
#endif
                VTX("Out_Spec = specAmt * DirLightDiffuseColor;");
            }
            else if (flags & SHADERFLAG_SKIN)
            {
#ifdef SAMP_BUILD
                // Keep human skin/outfits natural and matte without Mobile's plastic white specular glare.
                VTX("Out_Spec = vec3(0.0);");
#else
                VTX("vec3 reflVector = normalize(WorldPos.xyz - CameraPosition.xyz);");
                VTX("reflVector = reflVector - 2.0 * dot(reflVector, WorldNormal) * WorldNormal;");
                float specPow = RQHasCap(RQC_IsMali) ? 5.0f : 4.0f;
                VTX("float specAmt = max(pow(dot(reflVector, DirLightDirection), %.1f), 0.0) * 0.125;", specPow);
                VTX("Out_Spec = specAmt * DirLightDiffuseColor;");
#endif
            }
        }

        if (flags & SHADERFLAG_WATER)
        {
            VTX("Out_WaterDetail = (Out_Tex0 * 4.0) + vec2(WaterSpecs.x * -0.3, WaterSpecs.x * 0.21);");
            VTX("Out_WaterDetail2 = (Out_Tex0 * -8.0) + vec2(WaterSpecs.x * 0.12, WaterSpecs.x * -0.05);");
            VTX("Out_WaterAlphaBlend = distance(WorldPos.xy, CameraPosition.xy) * WaterSpecs.y;");
        }
    }
    VTX("}");
}

const char *contrastVShader = "precision highp float;"
                              "attribute vec3 Position;"
                              "attribute vec2 TexCoord0;"
                              "varying mediump vec2 Out_Tex0;"
                              "varying mediump float Out_Z;"
                              "void main() {"
                              "\tgl_Position = vec4(Position.xy, 0.0, 1.0);"
                              "\tOut_Z = Position.z;"
                              "\tOut_Tex0 = TexCoord0;"
                              "}";

const char *contrastPShader = "precision mediump float;"
                              "uniform sampler2D Diffuse;"
                              "varying mediump vec2 Out_Tex0;"
                              "uniform mediump vec3 ContrastMult;"
                              "uniform mediump vec3 ContrastAdd;"
                              "void main(){"
                              "\tgl_FragColor = texture2D(Diffuse, Out_Tex0);"
                              "\tgl_FragColor.xyz = gl_FragColor.xyz * ContrastMult + ContrastAdd;"
                              "}";

const char *gradingPShader = "precision mediump float;"
                             "uniform sampler2D Diffuse;"
                             "varying mediump vec2 Out_Tex0;"
                             "uniform mediump vec4 RedGrade;"
                             "uniform mediump vec4 GreenGrade;"
                             "uniform mediump vec4 BlueGrade;"
                             "void main(){"
                             "\tvec4 color = texture2D(Diffuse, Out_Tex0);"
                             "\tgl_FragColor.x = dot(color, RedGrade);"
                             "\tgl_FragColor.y = dot(color, GreenGrade);"
                             "\tgl_FragColor.z = dot(color, BlueGrade);"
                             "}";

const char *blurPShader = "precision mediump float;"
                          "uniform sampler2D Diffuse;"
                          "varying mediump vec2 Out_Tex0;"
                          "varying mediump float Out_Z;"
                          "uniform mediump vec4 RedGrade;"
                          "uniform mediump vec4 GreenGrade;"
                          "uniform mediump vec4 BlueGrade;"
                          "void main(){"
                          "\tvec4 color = texture2D(Diffuse, Out_Tex0) * 0.25;"
                          "   mediump vec2 dist = vec2(0.001, 0.001) * Out_Z;"
                          "\tcolor += texture2D(Diffuse, Out_Tex0 + dist) * 0.175;"
                          "\tcolor += texture2D(Diffuse, Out_Tex0 - dist) * 0.175;"
                          "\tcolor += texture2D(Diffuse, Out_Tex0 + vec2(dist.x, -dist.y)) * 0.2;"
                          "\tcolor += texture2D(Diffuse, Out_Tex0 + vec2(-dist.x, dist.y)) * 0.2;"
                          "\tgl_FragColor.x = dot(color, RedGrade);"
                          "\tgl_FragColor.y = dot(color, GreenGrade);"
                          "\tgl_FragColor.z = dot(color, BlueGrade);"
                          "}";

const char *shadowResolvePShader = "precision mediump float;"
                                   "uniform sampler2D Diffuse;"
                                   "varying mediump vec2 Out_Tex0;"
                                   "uniform mediump vec4 RedGrade;"
                                   "void main(){"
                                   "\tvec4 color = texture2D(Diffuse, Out_Tex0);"
                                   "\tgl_FragColor = vec4(0, 0, 0, (1.0 - color.x) * RedGrade.a);"
                                   "}";

bool RQShader::BuildSource(unsigned int flags, const char **pixelSource, const char **vertexSource)
{
    pixelSrc.Reset();
    vertexSrc.Reset();
    BuildPixelSource(flags);
    BuildVertexSource(flags);
    *pixelSource = pixelSrc.shaderSrc;
    *vertexSource = vertexSrc.shaderSrc;
    return true;
}
