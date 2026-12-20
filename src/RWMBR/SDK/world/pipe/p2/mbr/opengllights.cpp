#include "opengllights.h"
#include "../../../../gl2toes2/emuinternal.h"
#include "../../../../src/baframe.h"
#include "../../../../src/plcore/balibtyp.h"
#include "../../../../src/plcore/bamatrix.h"
#include "../../../../src/pipe/p2/p2stdcls.h"
#include "../../../baworld.h"
#include <string.h>

typedef struct _rpOpenGLLightData _rpOpenGLLightData;

struct _rpOpenGLLightData
{
    RwReal softSpotExponent;
    RpOpenGLLightAttentuation attenuationParams;
};

#define RPOPENGLLIGHTDATA(_light) ((_rpOpenGLLightData *)(((RwUInt8 *)(_light)) + rpOpenGLLightOffset))
#define RPOPENGLLIGHTDATACONST(_light) ((const _rpOpenGLLightData *)(((const RwUInt8 *)(_light)) + rpOpenGLLightOffset))

static RwInt32 rpOpenGLLightOffset;

static RwUInt32 openglLightsMaxLights;

static RwBool openglUseAmbientLight;

RwUInt32 openglLightApplied[rpOPENGLMAXLIGHTS];

RwRGBAReal openglAmbientLight;

static RwBool *openglLightStatus;

static RwReal openglOpaqueWhite[4];

RwReal _rwOpenGLOpaqueBlack[4];

RwBool _rwOpenGLLightingEnabled;

RwBool _rwOpenGLColorMaterialEnabled;

RwBool _rwOpenGLNormalizeEnabled;

static void *openglLightConstructor(void *object, RwInt32 offsetInObject, RwInt32 sizeInObject);
static void *openglLightCopy(void *dstObject, const void *srcObject, RwInt32 offsetInObject, RwInt32 sizeInObject);
static void *openglLightDestructor(void *object, RwInt32 offsetInObject, RwInt32 sizeInObject);
static void openglApplyDirectionalLight(const RpLight *light, const RwUInt32 lightIdx);

// The first free light after the main light's, or -1 if all are in use
int GetNextLightApplied()
{
    for (int i = 1; i < rpOPENGLMAXLIGHTS; i++)
    {
        if (!openglLightApplied[i])
        {
            return i;
        }
    }

    return -1;
}

void ClearLightApplied()
{
    memset(openglLightApplied, 0, sizeof(openglLightApplied));
}

RwBool _rpOpenGLLightPluginAttach()
{
    rpOpenGLLightOffset = RpLightRegisterPlugin(sizeof(_rpOpenGLLightData), rwID_OPENGLLIGHTPLUGIN,
                                                openglLightConstructor, openglLightDestructor, openglLightCopy);

    if (rpOpenGLLightOffset < 0)
    {
        return FALSE;
    }

    return TRUE;
}

RwBool _rwOpenGLLightsOpen()
{
    openglLightsMaxLights = rpOPENGLMAXLIGHTS;
    _rwOpenGLOpaqueBlack[0] = 0.0f;
    _rwOpenGLOpaqueBlack[1] = 0.0f;
    _rwOpenGLOpaqueBlack[2] = 0.0f;
    _rwOpenGLOpaqueBlack[3] = 1.0f;

    openglOpaqueWhite[0] = 1.0f;
    openglOpaqueWhite[1] = 1.0f;
    openglOpaqueWhite[2] = 1.0f;
    openglOpaqueWhite[3] = 1.0f;

    if (emu_glIsEnabled(GL_LIGHTING))
    {
        _rwOpenGLLightingEnabled = TRUE;
    }
    else
    {
        _rwOpenGLLightingEnabled = FALSE;
    }

    if (emu_glIsEnabled(GL_COLOR_MATERIAL))
    {
        _rwOpenGLColorMaterialEnabled = TRUE;
    }
    else
    {
        _rwOpenGLColorMaterialEnabled = FALSE;
    }

    if (emu_glIsEnabled(GL_NORMALIZE))
    {
        _rwOpenGLNormalizeEnabled = TRUE;
    }
    else
    {
        _rwOpenGLNormalizeEnabled = FALSE;
    }

    openglLightStatus =
        (RwBool *)RwMalloc(sizeof(RwBool) * openglLightsMaxLights, rwID_WORLDPIPEMODULE | rwMEMHINTDUR_GLOBAL);
    if (NULL == openglLightStatus)
    {
        return FALSE;
    }

    {
        RwUInt32 idx;

        for (idx = 0; idx < openglLightsMaxLights; idx++)
        {
            if (emu_glIsEnabled(GL_LIGHT0 + idx))
            {
                openglLightStatus[idx] = TRUE;
            }
            else
            {
                openglLightStatus[idx] = FALSE;
            }
        }
    }

    return TRUE;
}

RwBool _rwOpenGLLightsClose()
{
    if (NULL != openglLightStatus)
    {
        RwUInt32 idx;

        for (idx = 0; idx < openglLightsMaxLights; idx++)
        {
            if (openglLightStatus[idx])
            {
                emu_glDisable(GL_LIGHT0 + idx);
                openglLightStatus[idx] = FALSE;
            }
        }

        RwFree(openglLightStatus);
        openglLightStatus = NULL;
    }

    return TRUE;
}

void _rwOpenGLLightsEnable(const RwBool enableLighting)
{
    RwUInt32 idx;

    if (enableLighting)
    {
        if (openglUseAmbientLight)
        {
            emu_glLightModelfv(GL_LIGHT_MODEL_AMBIENT, openglOpaqueWhite);
        }
        else
        {
            emu_glLightModelfv(GL_LIGHT_MODEL_AMBIENT, _rwOpenGLOpaqueBlack);
        }

        if (!_rwOpenGLLightingEnabled)
        {
            emu_glEnable(GL_LIGHTING);
            _rwOpenGLLightingEnabled = TRUE;
        }
    }
    else
    {
        if (_rwOpenGLLightingEnabled)
        {
            emu_glDisable(GL_LIGHTING);
            _rwOpenGLLightingEnabled = FALSE;
        }
    }
}

RwBool _rwOpenGLLightsGlobalLightsEnable(const RpLightFlag lightFlags)
{
    RpWorld *world;

    RwLLLink *curDirLight;

    RwLLLink *endDirLight;

    RwBool lightingEnabled = FALSE;

    world = (RpWorld *)RWSRCGLOBAL(curWorld);

    curDirLight = rwLinkListGetFirstLLLink(&world->directionalLightList);
    endDirLight = rwLinkListGetTerminator(&world->directionalLightList);

    openglUseAmbientLight = FALSE;

    openglAmbientLight.red = 0.0f;
    openglAmbientLight.green = 0.0f;
    openglAmbientLight.blue = 0.0f;
    openglAmbientLight.alpha = 1.0f;

    ClearLightApplied();

    while (curDirLight != endDirLight)
    {
        RpLight *light;

        light = rwLLLinkGetData(curDirLight, RpLight, inWorld);

        if (rwObjectTestFlags(light, lightFlags))
        {
            if (rpLIGHTDIRECTIONAL == RpLightGetType(light))
            {
                int lightNum = light->isMainLight ? 0 : GetNextLightApplied();

                if (lightNum != -1)
                {
                    openglApplyDirectionalLight(light, lightNum);

                    openglLightApplied[lightNum] = TRUE;
                }

                lightingEnabled = TRUE;
            }
            else
            {
                const RwRGBAReal *ambLightColor;

                ambLightColor = &light->color;

                openglAmbientLight.red += ambLightColor->red;
                openglAmbientLight.green += ambLightColor->green;
                openglAmbientLight.blue += ambLightColor->blue;

                openglUseAmbientLight = TRUE;

                lightingEnabled = TRUE;
            }
        }

        curDirLight = rwLLLinkGetNext(curDirLight);
    }

    for (int i = 0; i < rpOPENGLMAXLIGHTS; i++)
    {
        if (!openglLightApplied[i] && openglLightStatus[i])
        {
            emu_glDisable(GL_LIGHT0 + i);
            openglLightStatus[i] = FALSE;
        }
    }

    return lightingEnabled;
}

RwBool _rwOpenGLLightsLocalLightEnable(const RpLight *const localLight)
{
    RwReal lightRadius;

    int lightNum = localLight->isMainLight ? 0 : GetNextLightApplied();

    if (-1 == lightNum)
    {
        return TRUE;
    }

    lightRadius = localLight->radius;

    if (0.0f != lightRadius)
    {
        const GLenum glLightIdx = GL_LIGHT0 + lightNum;

        const RwReal invLightRadius = 1.0f / lightRadius;

        const RwRGBAReal *lightColor;

        const RwFrame *lightFrame;

        const RwMatrix *lightLTM;

        const RwV3d *lightLTMPos;

        GLfloat lightPos[4];

        const _rpOpenGLLightData *lightData;

        RpOpenGLLightAttentuation attenuationParams;

        lightColor = &localLight->color;

        emu_glLightfv(glLightIdx, GL_DIFFUSE, (const GLfloat *)lightColor);

        lightFrame = RpLightGetFrame(localLight);

        lightLTM = RwFrameGetLTM((RwFrame *)lightFrame);

        lightLTMPos = RwMatrixGetPos(lightLTM);

        lightPos[0] = lightLTMPos->x;
        lightPos[1] = lightLTMPos->y;
        lightPos[2] = lightLTMPos->z;

        lightPos[3] = 1.0f;

        emu_glLightfv(glLightIdx, GL_POSITION, lightPos);

        lightData = RPOPENGLLIGHTDATACONST(localLight);

        attenuationParams = lightData->attenuationParams;

        attenuationParams.linear *= invLightRadius;
        attenuationParams.quadratic = attenuationParams.quadratic * invLightRadius * invLightRadius;

        emu_glLightf(glLightIdx, GL_CONSTANT_ATTENUATION, attenuationParams.constant);
        emu_glLightf(glLightIdx, GL_LINEAR_ATTENUATION, attenuationParams.linear);
        emu_glLightf(glLightIdx, GL_QUADRATIC_ATTENUATION, attenuationParams.quadratic);

        switch (RpLightGetType(localLight))
        {
        case rpLIGHTPOINT:
        {
            emu_glLightf(glLightIdx, GL_SPOT_CUTOFF, 180.0f);

            break;
        }

        case rpLIGHTSPOT:
        {
            const RwV3d *lightLTMAt;

            GLfloat lightSpotDir[3];

            lightLTMAt = RwMatrixGetAt(lightLTM);

            lightSpotDir[0] = lightLTMAt->x;
            lightSpotDir[1] = lightLTMAt->y;
            lightSpotDir[2] = lightLTMAt->z;

            emu_glLightfv(glLightIdx, GL_SPOT_DIRECTION, lightSpotDir);

            emu_glLightf(glLightIdx, GL_SPOT_CUTOFF, RpLightGetConeAngle(localLight) * 57.29578f);

            emu_glLightf(glLightIdx, GL_SPOT_EXPONENT, 0.0f);

            break;
        }

        case rpLIGHTSPOTSOFT:
        {
            const RwV3d *lightLTMAt;

            GLfloat lightSpotDir[3];

            lightLTMAt = RwMatrixGetAt(lightLTM);

            lightSpotDir[0] = lightLTMAt->x;
            lightSpotDir[1] = lightLTMAt->y;
            lightSpotDir[2] = lightLTMAt->z;

            emu_glLightfv(glLightIdx, GL_SPOT_DIRECTION, lightSpotDir);

            emu_glLightf(glLightIdx, GL_SPOT_CUTOFF, RpLightGetConeAngle(localLight) * 57.29578f);

            emu_glLightf(glLightIdx, GL_SPOT_EXPONENT, lightData->softSpotExponent);

            break;
        }

        default:
        {
            return FALSE;
        }
        }

        if (!openglLightStatus[lightNum])
        {
            emu_glEnable(glLightIdx);
            openglLightStatus[lightNum] = TRUE;
        }

        openglLightApplied[lightNum] = TRUE;
    }

    return TRUE;
}

void _rwOpenGLLightsSetMaterialProperties(const RpMaterial *material, const RwUInt32 flags)
{
    GLfloat diffuse[4];

    GLfloat ambient[4];

    const RwSurfaceProperties *matSurfaceProps;

    const RwRGBA *matColor;

    diffuse[0] = ambient[0] = _rwOpenGLOpaqueBlack[0];
    diffuse[1] = ambient[1] = _rwOpenGLOpaqueBlack[1];
    diffuse[2] = ambient[2] = _rwOpenGLOpaqueBlack[2];
    diffuse[3] = ambient[3] = _rwOpenGLOpaqueBlack[3];

    matSurfaceProps = &material->surfaceProps;

    matColor = RpMaterialGetColor(material);

    if ((flags & rxGEOMETRY_MODULATE) && (0xFFFFFFFF != *((const RwUInt32 *)matColor)))
    {
        RwReal diffuseScale;

        RwReal ambientScale;

        diffuseScale = matSurfaceProps->diffuse * (1.0f / 255.0f);

        diffuse[0] = diffuseScale * matColor->red;
        diffuse[1] = diffuseScale * matColor->green;
        diffuse[2] = diffuseScale * matColor->blue;
        diffuse[3] = matColor->alpha * (1.0f / 255.0f);

        ambientScale = matSurfaceProps->ambient * (1.0f / 255.0f);

        ambient[0] = ambientScale * matColor->red * openglAmbientLight.red;
        ambient[1] = ambientScale * matColor->green * openglAmbientLight.green;
        ambient[2] = ambientScale * matColor->blue * openglAmbientLight.blue;
        ambient[3] = diffuse[3];
    }
    else
    {
        diffuse[0] = diffuse[1] = diffuse[2] = matSurfaceProps->diffuse;
        diffuse[3] = 1.0f;

        if (1.0f != matSurfaceProps->ambient)
        {
            ambient[0] = matSurfaceProps->ambient * openglAmbientLight.red;
            ambient[1] = matSurfaceProps->ambient * openglAmbientLight.green;
            ambient[2] = matSurfaceProps->ambient * openglAmbientLight.blue;
        }
        else
        {
            ambient[0] = openglAmbientLight.red;
            ambient[1] = openglAmbientLight.green;
            ambient[2] = openglAmbientLight.blue;
        }

        ambient[3] = 1.0f;
    }

    emu_glMaterialfv(GL_FRONT_AND_BACK, GL_DIFFUSE, diffuse);
    emu_glMaterialfv(GL_FRONT_AND_BACK, GL_AMBIENT, ambient);

    if (flags & rxGEOMETRY_PRELIT)
    {
        if (!_rwOpenGLColorMaterialEnabled)
        {
            emu_glEnable(GL_COLOR_MATERIAL);
            _rwOpenGLColorMaterialEnabled = TRUE;
        }
        emu_glColorMaterial(GL_FRONT_AND_BACK, GL_EMISSION);
    }
    else
    {
        if (_rwOpenGLColorMaterialEnabled)
        {
            emu_glDisable(GL_COLOR_MATERIAL);
            _rwOpenGLColorMaterialEnabled = FALSE;
        }
        emu_glMaterialfv(GL_FRONT_AND_BACK, GL_EMISSION, _rwOpenGLOpaqueBlack);
    }
}

void RpOpenGLLightSetAttenuationParams(void *const voidLight, const RpOpenGLLightAttentuation *params)
{
    RpLight *light;

    _rpOpenGLLightData *lightData;

    light = (RpLight *)voidLight;
    lightData = RPOPENGLLIGHTDATA(voidLight);

    lightData->attenuationParams = *params;
}

RpOpenGLLightAttentuation RpOpenGLLightGetAttenuationParams(const void *const voidLight)
{
    RpLight *light;

    const _rpOpenGLLightData *lightData;

    light = (RpLight *)voidLight;
    lightData = RPOPENGLLIGHTDATACONST(voidLight);

    return lightData->attenuationParams;
}

void RpOpenGLLightSetSoftSpotExponent(void *const voidLight, const RwReal exponent)
{
    RpLight *light;

    _rpOpenGLLightData *lightData;

    light = (RpLight *)voidLight;
    if (rpLIGHTSPOTSOFT == RpLightGetType(light))
    {
        lightData = RPOPENGLLIGHTDATA(voidLight);

        lightData->softSpotExponent = exponent;
    }
}

RwReal RpOpenGLLightGetSoftSpotExponent(const void *const voidLight)
{
    RpLight *light;

    const _rpOpenGLLightData *lightData;

    light = (RpLight *)voidLight;
    if (rpLIGHTSPOTSOFT != RpLightGetType(light))
    {
        return 0.0f;
    }

    lightData = RPOPENGLLIGHTDATACONST(voidLight);

    return lightData->softSpotExponent;
}

static void *openglLightConstructor(void *object, RwInt32 offsetInObject, RwInt32 sizeInObject)
{
    if (NULL != object)
    {
        _rpOpenGLLightData *lightData;

        lightData = RPOPENGLLIGHTDATA(object);

        lightData->softSpotExponent = 5.0f;

        lightData->attenuationParams.constant = 1.0f;
        lightData->attenuationParams.linear = 0.0f;
        lightData->attenuationParams.quadratic = 5.0f;

        return object;
    }

    return NULL;
}

static void *openglLightCopy(void *dstObject, const void *srcObject, RwInt32 offsetInObject, RwInt32 sizeInObject)
{
    if ((NULL != dstObject) && (NULL != srcObject))
    {
        const _rpOpenGLLightData *srcLightData;

        _rpOpenGLLightData *dstLightData;

        srcLightData = RPOPENGLLIGHTDATACONST(srcObject);

        dstLightData = RPOPENGLLIGHTDATA(dstObject);

        *dstLightData = *srcLightData;

        return dstObject;
    }

    return NULL;
}

static void *openglLightDestructor(void *object, RwInt32 offsetInObject, RwInt32 sizeInObject)
{
    return object;
}

static void openglApplyDirectionalLight(const RpLight *light, const RwUInt32 lightIdx)
{
    GLfloat lightDirection[4];

    const RwFrame *lightFrame;

    const RwMatrix *lightLTM;

    const RwV3d *lightAt;

    lightFrame = RpLightGetFrame(light);

    lightLTM = RwFrameGetLTM((RwFrame *)lightFrame);

    lightAt = RwMatrixGetAt(lightLTM);

    lightDirection[0] = -lightAt->x;
    lightDirection[1] = -lightAt->y;
    lightDirection[2] = -lightAt->z;
    lightDirection[3] = 0.0f;

    emu_glLightfv(GL_LIGHT0 + lightIdx, GL_POSITION, lightDirection);

    emu_glLightfv(GL_LIGHT0 + lightIdx, GL_AMBIENT, _rwOpenGLOpaqueBlack);

    emu_glLightfv(GL_LIGHT0 + lightIdx, GL_DIFFUSE, (const GLfloat *)&light->color);

    emu_glLightf(GL_LIGHT0 + lightIdx, GL_SPOT_CUTOFF, 180.0f);

    if (!openglLightStatus[lightIdx])
    {
        emu_glEnable(GL_LIGHT0 + lightIdx);
        openglLightStatus[lightIdx] = TRUE;
    }
}
