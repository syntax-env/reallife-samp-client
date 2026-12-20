#include "bacamera.h"
#include "baframe.h"
#include "babbox.h"
#include "basync.h"
#include "pipe/p2/bapipe.h"
#include "plcore/baerr.h"
#include "plcore/baimmedi.h"
#include "plcore/balibtyp.h"
#include "plcore/batype.h"
#include "plcore/bavector.h"

#define RWCAMERAGLOBAL(var) (RWPLUGINOFFSET(rwCameraGlobals, RwEngineInstance, cameraModule.globalsOffset)->var)

// RenderWare's (macros, not in the DWARF)
#define RwFrameGetLTMMacro(_f) (&(_f)->ltm)
#define rwObjectHasFrameInitialize(o, type, subtype, syncFunc) \
    (rwObjectInitialize(o, type, subtype), ((RwObjectHasFrame *)(o))->sync = (syncFunc))

extern "C" RwPluginRegistry cameraTKList = {sizeof(RwCamera), sizeof(RwCamera), 0, 0, NULL, NULL};

static RwInt32 _rwCameraFreeListBlockSize = 4;
static RwInt32 _rwCameraFreeListPreallocBlocks = 1;
static RwFreeList _rwCameraFreeList;

static RwModuleInfo cameraModule;

static RwCamera *CameraUpdateZShiftScale(RwCamera *camera)
{
    RwReal zOutInf, zOutSup;
    RwReal zInInf, zInSup;

    zOutInf = RwIm2DGetNearScreenZ();
    zOutSup = RwIm2DGetFarScreenZ();

    switch (camera->projectionType)
    {
    case rwPARALLEL:
    {
        zInSup = camera->farPlane;
        zInInf = camera->nearPlane;
        break;
    }
    default:
    {
        zInSup = ((RwReal)1) / (camera->farPlane);
        zInInf = ((RwReal)1) / (camera->nearPlane);
        break;
    }
    }

    {
        RwReal zScale, zShift;
        RwSplitBits zInWid;
        RwReal zOutWid;
        // keep the depth range a little inside the device's near and far screen Z
        const RwReal zDelta = (zOutSup - zOutInf) * 0.0001f;

        zOutSup -= zDelta;
        zOutInf += zDelta;

        zOutWid = zOutSup - zOutInf;

        zInWid.nReal = zInSup - zInInf;

        zScale = zOutWid / zInWid.nReal;
        zShift = 0.5f * ((zOutSup + zOutInf) - (zScale * (zInSup + zInInf)));

        camera->zScale = zScale;
        camera->zShift = zShift;
    }

    return camera;
}

// RenderWare's (macros, not in the DWARF)
#define RwV3dNegateMacro(o, a) \
    { \
        (o)->x = -((a)->x); \
        (o)->y = -((a)->y); \
        (o)->z = -((a)->z); \
    }
#define rwFrustumPlaneSetClosest(p) \
    { \
        (p)->closestX = (RwUInt8)(((p)->plane.normal.x < 0.0f) ? 0 : 1); \
        (p)->closestY = (RwUInt8)(((p)->plane.normal.y < 0.0f) ? 0 : 1); \
        (p)->closestZ = (RwUInt8)(((p)->plane.normal.z < 0.0f) ? 0 : 1); \
    }
#define rwV3dNormalizeInline(v) \
    { \
        RwReal length2 = RwV3dDotProduct((v), (v)); \
        recip = _rwInvSqrt(length2); \
        RwV3dScale((v), (v), recip); \
    }

static void CameraBuildPerspClipPlanes(RwCamera *camera)
{
    RwV3d vRight, vUp, vTmp, vCOP, vTmp2;
    RwMatrix *cameraLTM = RwFrameGetLTMMacro(RwCameraGetFrame(camera));
    RwReal recip;
    RwReal scale;
    RwInt32 i;
    RwV3d *frustumVerts;
    RwFrustumPlane *frustumPlanes;

    frustumVerts = camera->frustumCorners;
    frustumPlanes = camera->frustumPlanes;

    scale = -camera->viewOffset.x;
    RwV3dScale(&vCOP, &cameraLTM->right, scale);
    RwV3dIncrementScaled(&vCOP, &cameraLTM->up, camera->viewOffset.y);

    RwV3dScale(&vRight, &cameraLTM->right, camera->viewWindow.x);
    RwV3dAdd(&vTmp, &cameraLTM->at, &vRight);
    RwV3dScale(&vUp, &cameraLTM->up, camera->viewWindow.y);
    RwV3dAdd(&vTmp, &vTmp, &vUp);

    RwV3dScale(&vRight, &vRight, 2.0f);
    RwV3dScale(&vUp, &vUp, 2.0f);

    frustumVerts[0] = vTmp;
    RwV3dSub(&vTmp, &vTmp, &vRight);
    frustumVerts[1] = vTmp;
    RwV3dSub(&vTmp, &vTmp, &vUp);
    frustumVerts[2] = vTmp;
    RwV3dAdd(&vTmp, &vTmp, &vRight);
    frustumVerts[3] = vTmp;

    for (i = 0; i < 4; i++)
    {
        // the PC 1.0 build initialises target here (#2584); arm64's loop needs it set after the near corner
        RwV3d *target;

        RwV3dSub(&vTmp, &frustumVerts[i], &vCOP);
        RwV3dAdd(&frustumVerts[i], &vCOP, &cameraLTM->pos);
        RwV3dIncrementScaled(&frustumVerts[i], &vTmp, camera->nearPlane);

        target = &frustumVerts[i + 4];
        RwV3dAdd(target, &vCOP, &cameraLTM->pos);
        RwV3dIncrementScaled(target, &vTmp, camera->farPlane);
    }

    frustumPlanes[0].plane.normal = cameraLTM->at;
    frustumPlanes[0].plane.distance = RwV3dDotProduct(&frustumVerts[4], &cameraLTM->at);
    rwFrustumPlaneSetClosest(&frustumPlanes[0]);

    RwV3dNegateMacro(&frustumPlanes[1].plane.normal, &frustumPlanes[0].plane.normal);
    frustumPlanes[1].plane.distance = RwV3dDotProduct(&frustumVerts[0], &frustumPlanes[1].plane.normal);
    rwFrustumPlaneSetClosest(&frustumPlanes[1]);

    RwV3dSub(&vTmp, &frustumVerts[1], &frustumVerts[5]);
    RwV3dSub(&vTmp2, &frustumVerts[6], &frustumVerts[5]);
    RwV3dCrossProduct(&frustumPlanes[2].plane.normal, &vTmp, &vTmp2);
    rwV3dNormalizeInline(&frustumPlanes[2].plane.normal);
    frustumPlanes[2].plane.distance = RwV3dDotProduct(&frustumPlanes[2].plane.normal, &frustumVerts[1]);
    rwFrustumPlaneSetClosest(&frustumPlanes[2]);

    RwV3dSub(&vTmp2, &frustumVerts[4], &frustumVerts[5]);
    RwV3dCrossProduct(&frustumPlanes[3].plane.normal, &vTmp2, &vTmp);
    rwV3dNormalizeInline(&frustumPlanes[3].plane.normal);
    frustumPlanes[3].plane.distance = RwV3dDotProduct(&frustumPlanes[3].plane.normal, &frustumVerts[1]);
    rwFrustumPlaneSetClosest(&frustumPlanes[3]);

    RwV3dSub(&vTmp, &frustumVerts[3], &frustumVerts[7]);
    RwV3dSub(&vTmp2, &frustumVerts[4], &frustumVerts[7]);
    RwV3dCrossProduct(&frustumPlanes[4].plane.normal, &vTmp, &vTmp2);
    rwV3dNormalizeInline(&frustumPlanes[4].plane.normal);
    frustumPlanes[4].plane.distance = RwV3dDotProduct(&frustumPlanes[4].plane.normal, &frustumVerts[3]);
    rwFrustumPlaneSetClosest(&frustumPlanes[4]);

    RwV3dSub(&vTmp2, &frustumVerts[6], &frustumVerts[7]);
    RwV3dCrossProduct(&frustumPlanes[5].plane.normal, &vTmp2, &vTmp);
    rwV3dNormalizeInline(&frustumPlanes[5].plane.normal);
    frustumPlanes[5].plane.distance = RwV3dDotProduct(&frustumPlanes[5].plane.normal, &frustumVerts[3]);
    rwFrustumPlaneSetClosest(&frustumPlanes[5]);
}

static RwCamera *CameraBuildPerspViewMatrix(RwCamera *camera)
{
    RwReal scale;
    RwV3d vVector;
    const RwMatrix *cameraLTM = RwFrameGetLTMMacro(RwCameraGetFrame(camera));
    RwMatrix *viewMatrix = &camera->viewMatrix;

    scale = camera->recipViewWindow.x * -0.5f;
    RwV3dScale(&vVector, &cameraLTM->right, scale);
    scale = 0.5f - camera->viewOffset.x * scale;
    RwV3dIncrementScaled(&vVector, &cameraLTM->at, scale);

    viewMatrix->right.x = vVector.x;
    viewMatrix->up.x = vVector.y;
    viewMatrix->at.x = vVector.z;
    viewMatrix->pos.x = 0.5f - (scale + RwV3dDotProduct(&vVector, &cameraLTM->pos));

    scale = camera->recipViewWindow.y * -0.5f;
    RwV3dScale(&vVector, &cameraLTM->up, scale);
    scale = camera->viewOffset.y * scale + 0.5f;
    RwV3dIncrementScaled(&vVector, &cameraLTM->at, scale);

    viewMatrix->right.y = vVector.x;
    viewMatrix->up.y = vVector.y;
    viewMatrix->at.y = vVector.z;
    viewMatrix->pos.y = 0.5f - (scale + RwV3dDotProduct(&vVector, &cameraLTM->pos));

    viewMatrix->right.z = cameraLTM->at.x;
    viewMatrix->up.z = cameraLTM->at.y;
    viewMatrix->at.z = cameraLTM->at.z;
    viewMatrix->pos.z = -RwV3dDotProduct(&cameraLTM->pos, &cameraLTM->at);

    RwMatrixOptimize(viewMatrix, NULL);

    return camera;
}

static void CameraBuildParallelClipPlanes(RwCamera *camera)
{
    RwReal farPlane, nearPlane;
    RwReal width, height;
    RwMatrix *cameraLTM;
    RwReal offsetx, offsety;
    RwReal offset;
    RwV3d vTmp, vTmp2;
    RwReal recip;
    RwV3d *frustumVerts;

    frustumVerts = camera->frustumCorners;

    cameraLTM = RwFrameGetLTMMacro(RwCameraGetFrame(camera));

    width = camera->viewWindow.x;
    height = camera->viewWindow.y;

    nearPlane = camera->nearPlane;
    farPlane = camera->farPlane;

    offsetx = -camera->viewOffset.x;
    offsety = camera->viewOffset.y;

    frustumVerts[0].z = frustumVerts[1].z = frustumVerts[2].z = frustumVerts[3].z = nearPlane;
    frustumVerts[4].z = frustumVerts[5].z = frustumVerts[6].z = frustumVerts[7].z = farPlane;

    // the view offset shears the box: none at the camera's plane (z = 1), more the further a plane is from it
    offset = offsetx * (1.0f - nearPlane);
    frustumVerts[0].x = frustumVerts[3].x = width + offset;
    frustumVerts[1].x = frustumVerts[2].x = offset - width;

    offset = offsetx * (1.0f - farPlane);
    frustumVerts[4].x = frustumVerts[7].x = width + offset;
    frustumVerts[5].x = frustumVerts[6].x = offset - width;

    offset = (1.0f - nearPlane) * offsety;
    frustumVerts[0].y = frustumVerts[1].y = height + offset;
    frustumVerts[2].y = frustumVerts[3].y = offset - height;

    offset = (1.0f - farPlane) * offsety;
    frustumVerts[4].y = frustumVerts[5].y = height + offset;
    frustumVerts[6].y = frustumVerts[7].y = offset - height;

    RwV3dTransformPoints(frustumVerts, frustumVerts, 8, cameraLTM);

    camera->frustumPlanes[0].plane.normal = cameraLTM->at;
    camera->frustumPlanes[0].plane.distance =
        RwV3dDotProduct(&camera->frustumCorners[4], &camera->frustumPlanes[0].plane.normal);
    rwFrustumPlaneSetClosest(&camera->frustumPlanes[0]);

    RwV3dNegateMacro(&camera->frustumPlanes[1].plane.normal, &camera->frustumPlanes[0].plane.normal);
    camera->frustumPlanes[1].plane.distance =
        RwV3dDotProduct(&camera->frustumCorners[0], &camera->frustumPlanes[1].plane.normal);
    rwFrustumPlaneSetClosest(&camera->frustumPlanes[1]);

    RwV3dSub(&vTmp, &camera->frustumCorners[1], &camera->frustumCorners[5]);
    RwV3dSub(&vTmp2, &camera->frustumCorners[6], &camera->frustumCorners[5]);
    RwV3dCrossProduct(&camera->frustumPlanes[2].plane.normal, &vTmp, &vTmp2);
    rwV3dNormalizeInline(&camera->frustumPlanes[2].plane.normal);
    camera->frustumPlanes[2].plane.distance =
        RwV3dDotProduct(&camera->frustumPlanes[2].plane.normal, &camera->frustumCorners[1]);
    rwFrustumPlaneSetClosest(&camera->frustumPlanes[2]);

    RwV3dSub(&vTmp2, &camera->frustumCorners[4], &camera->frustumCorners[5]);
    RwV3dCrossProduct(&camera->frustumPlanes[3].plane.normal, &vTmp2, &vTmp);
    rwV3dNormalizeInline(&camera->frustumPlanes[3].plane.normal);
    camera->frustumPlanes[3].plane.distance =
        RwV3dDotProduct(&camera->frustumPlanes[3].plane.normal, &camera->frustumCorners[1]);
    rwFrustumPlaneSetClosest(&camera->frustumPlanes[3]);

    RwV3dNegateMacro(&camera->frustumPlanes[4].plane.normal, &camera->frustumPlanes[2].plane.normal);
    camera->frustumPlanes[4].plane.distance =
        RwV3dDotProduct(&camera->frustumPlanes[4].plane.normal, &camera->frustumCorners[3]);
    rwFrustumPlaneSetClosest(&camera->frustumPlanes[4]);

    RwV3dNegateMacro(&camera->frustumPlanes[5].plane.normal, &camera->frustumPlanes[3].plane.normal);
    camera->frustumPlanes[5].plane.distance =
        RwV3dDotProduct(&camera->frustumPlanes[5].plane.normal, &camera->frustumCorners[3]);
    rwFrustumPlaneSetClosest(&camera->frustumPlanes[5]);
}

static RwCamera *CameraBuildParallelViewMatrix(RwCamera *camera)
{
    RwReal scale;
    RwV3d vVector;
    const RwMatrix *cameraLTM = RwFrameGetLTMMacro(RwCameraGetFrame(camera));
    RwMatrix *viewMatrix = &camera->viewMatrix;

    scale = camera->recipViewWindow.x * -0.5f;
    RwV3dScale(&vVector, &cameraLTM->right, scale);
    scale = -(camera->viewOffset.x * scale);
    RwV3dIncrementScaled(&vVector, &cameraLTM->at, scale);

    viewMatrix->right.x = vVector.x;
    viewMatrix->up.x = vVector.y;
    viewMatrix->at.x = vVector.z;
    viewMatrix->pos.x = 0.5f - (RwV3dDotProduct(&vVector, &cameraLTM->pos) + scale);

    scale = camera->recipViewWindow.y * -0.5f;
    RwV3dScale(&vVector, &cameraLTM->up, scale);
    scale = scale * camera->viewOffset.y;
    RwV3dIncrementScaled(&vVector, &cameraLTM->at, scale);

    viewMatrix->right.y = vVector.x;
    viewMatrix->up.y = vVector.y;
    viewMatrix->at.y = vVector.z;
    viewMatrix->pos.y = 0.5f - (scale + RwV3dDotProduct(&vVector, &cameraLTM->pos));

    viewMatrix->right.z = cameraLTM->at.x;
    viewMatrix->up.z = cameraLTM->at.y;
    viewMatrix->at.z = cameraLTM->at.z;
    viewMatrix->pos.z = -RwV3dDotProduct(&cameraLTM->pos, &cameraLTM->at);

    RwMatrixOptimize(viewMatrix, NULL);

    return camera;
}

static RwObjectHasFrame *CameraSync(RwObjectHasFrame *type)
{
    RwCamera *camera = (RwCamera *)type;

    if (camera->projectionType == rwPERSPECTIVE)
    {
        CameraBuildPerspViewMatrix(camera);
        CameraBuildPerspClipPlanes(camera);
    }
    else
    {
        CameraBuildParallelViewMatrix(camera);
        CameraBuildParallelClipPlanes(camera);
    }

    RwBBoxCalculate(&camera->frustumBoundBox, camera->frustumCorners, 8);

    return type;
}

static RwCamera *CameraEndUpdate(RwCamera *camera)
{
    RwStandardFunc CameraEndUpdateFunc;

    CameraEndUpdateFunc = RWSRCGLOBAL(stdFunc[rwSTANDARDCAMERAENDUPDATE]);

    if (!CameraEndUpdateFunc(NULL, (void *)camera, 0))
    {
        return NULL;
    }

    RWSRCGLOBAL(curCamera) = NULL;

    return camera;
}

static RwCamera *CameraBeginUpdate(RwCamera *camera)
{
    RwStandardFunc CameraBeginUpdateFunc;

    RWSRCGLOBAL(curCamera) = camera;

    _rwFrameSyncDirty();

    CameraBeginUpdateFunc = RWSRCGLOBAL(stdFunc[rwSTANDARDCAMERABEGINUPDATE]);

    if (!CameraBeginUpdateFunc(NULL, (void *)camera, 0))
    {
        return NULL;
    }

    _rwPipeInitForCamera(camera);

    return camera;
}

void *_rwCameraClose(void *instance, RwInt32 offset, RwInt32 size)
{
    if (RWCAMERAGLOBAL(cameraFreeList))
    {
        RwFreeListDestroy(RWCAMERAGLOBAL(cameraFreeList));
        RWCAMERAGLOBAL(cameraFreeList) = NULL;
    }

    cameraModule.numInstances--;

    return instance;
}

void RwCameraSetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc)
{
    _rwCameraFreeListBlockSize = blockSize;
    _rwCameraFreeListPreallocBlocks = numBlocksToPrealloc;
}

void *_rwCameraOpen(void *instance, RwInt32 offset, RwInt32 size)
{
    cameraModule.globalsOffset = offset;

    RWCAMERAGLOBAL(cameraFreeList) =
        RwFreeListCreateAndPreallocateSpace(cameraTKList.sizeOfStruct, _rwCameraFreeListBlockSize, sizeof(RwUInt32),
                                            _rwCameraFreeListPreallocBlocks, &_rwCameraFreeList);
    if (!RWCAMERAGLOBAL(cameraFreeList))
    {
        return NULL;
    }

    cameraModule.numInstances++;

    return instance;
}

RwCamera *RwCameraEndUpdate(RwCamera *camera)
{
    RwCamera *result;

    result = camera->endUpdate(camera);

    return result;
}

RwCamera *RwCameraBeginUpdate(RwCamera *camera)
{
    return camera->beginUpdate(camera);
}

RwCamera *RwCameraSetViewOffset(RwCamera *camera, const RwV2d *offset)
{
    RwFrame *frame;

    camera->viewOffset = *offset;

    frame = RwCameraGetFrame(camera);
    if (frame)
    {
        RwFrameUpdateObjects(frame);
    }

    return camera;
}

RwCamera *RwCameraSetNearClipPlane(RwCamera *camera, RwReal nearClip)
{
    RwFrame *frame;

    camera->nearPlane = nearClip;

    CameraUpdateZShiftScale(camera);

    frame = RwCameraGetFrame(camera);
    if (frame)
    {
        RwFrameUpdateObjects(frame);
    }

    return camera;
}

RwCamera *RwCameraSetFarClipPlane(RwCamera *camera, RwReal farClip)
{
    RwFrame *frame;

    camera->farPlane = farClip;

    CameraUpdateZShiftScale(camera);

    frame = RwCameraGetFrame(camera);
    if (frame)
    {
        RwFrameUpdateObjects(frame);
    }

    return camera;
}

RwFrustumTestResult RwCameraFrustumTestSphere(const RwCamera *camera, const RwSphere *sphere)
{
    const RwFrustumPlane *frustumPlane;
    RwInt32 numPlanes;
    RwFrustumTestResult result;

    frustumPlane = camera->frustumPlanes;
    numPlanes = 6;
    result = rwSPHEREINSIDE;

    while (numPlanes--)
    {
        RwReal nDot;

        nDot = RwV3dDotProduct(&sphere->center, &frustumPlane->plane.normal);
        nDot -= frustumPlane->plane.distance;

        if (nDot > sphere->radius)
        {
            return rwSPHEREOUTSIDE;
        }

        if (nDot > -sphere->radius)
        {
            result = rwSPHEREBOUNDARY;
        }

        frustumPlane++;
    }

    return result;
}

RwCamera *RwCameraClear(RwCamera *camera, RwRGBA *color, RwInt32 clearMode)
{
    RwStandardFunc CameraClearFunc;

    CameraClearFunc = RWSRCGLOBAL(stdFunc[rwSTANDARDCAMERACLEAR]);

    if (CameraClearFunc((void *)camera, (void *)color, clearMode))
    {
        return camera;
    }

    return NULL;
}

RwCamera *RwCameraShowRaster(RwCamera *camera, void *dev, RwUInt32 flags)
{
    if (RwRasterShowRaster(RwCameraGetRaster(camera), dev, flags))
    {
        return camera;
    }

    return NULL;
}

RwCamera *RwCameraSetProjection(RwCamera *camera, RwCameraProjection projection)
{
    if ((projection == rwPERSPECTIVE) || (projection == rwPARALLEL))
    {
        RwFrame *frame;

        camera->projectionType = projection;

        frame = RwCameraGetFrame(camera);
        if (frame)
        {
            RwFrameUpdateObjects(frame);
        }

        CameraUpdateZShiftScale(camera);

        return camera;
    }

    RWERROR((E_RW_BADPARAM, "Invalid projection type specified"));
    return NULL;
}

RwCamera *RwCameraSetViewWindow(RwCamera *camera, const RwV2d *viewWindow)
{
    RwFrame *frame;

    if ((viewWindow->x == 0.0f) && (viewWindow->y == 0.0f))
    {
        ((RwV2d *)viewWindow)->x = ((RwV2d *)viewWindow)->y = 1.0f;
    }

    camera->viewWindow = *viewWindow;
    camera->recipViewWindow.x = 1.0f / camera->viewWindow.x;
    camera->recipViewWindow.y = 1.0f / camera->viewWindow.y;

    frame = RwCameraGetFrame(camera);
    if (frame)
    {
        RwFrameUpdateObjects(frame);
    }

    return camera;
}

RwInt32 RwCameraRegisterPlugin(RwInt32 size, RwUInt32 pluginID, RwPluginObjectConstructor constructCB,
                               RwPluginObjectDestructor destructCB, RwPluginObjectCopy copyCB)
{
    RwInt32 plug;

    plug = _rwPluginRegistryAddPlugin(&cameraTKList, size, pluginID, constructCB, destructCB, copyCB);

    return plug;
}

RwInt32 RwCameraGetPluginOffset(RwUInt32 pluginID)
{
    RwInt32 offset;

    offset = _rwPluginRegistryGetPluginOffset(&cameraTKList, pluginID);

    return offset;
}

RwBool RwCameraValidatePlugins(const RwCamera *camera)
{
    return TRUE;
}

RwBool RwCameraDestroy(RwCamera *camera)
{
    _rwPluginRegistryDeInitObject(&cameraTKList, camera);

    _rwObjectHasFrameReleaseFrame(camera);

    RwFreeListFree(RWCAMERAGLOBAL(cameraFreeList), camera);

    return TRUE;
}

RwCamera *RwCameraCreate()
{
    RwCamera *camera;

    camera = (RwCamera *)RwFreeListAlloc(RWCAMERAGLOBAL(cameraFreeList), rwID_CAMERA);
    if (!camera)
    {
        return NULL;
    }

    rwObjectHasFrameInitialize(camera, rwCAMERA, 0, CameraSync);

    camera->beginUpdate = CameraBeginUpdate;
    camera->endUpdate = CameraEndUpdate;

    camera->viewWindow.x = camera->viewWindow.y = camera->recipViewWindow.x = camera->recipViewWindow.y = 1.0f;

    camera->viewOffset.x = camera->viewOffset.y = 0.0f;
    camera->nearPlane = 0.05f;
    camera->farPlane = 10.0f;
    camera->fogPlane = 5.0f;

    camera->frameBuffer = NULL;
    camera->zBuffer = NULL;

    camera->projectionType = rwPERSPECTIVE;
    CameraUpdateZShiftScale(camera);

    camera->viewMatrix.flags = 0;

    _rwPluginRegistryInitObject(&cameraTKList, camera);

    return camera;
}

RwCamera *RwCameraClone(RwCamera *camera)
{
    RwCamera *oldCamera = camera;
    RwCamera *newCamera;

    newCamera = RwCameraCreate();
    if (!newCamera)
    {
        return NULL;
    }

    RwCameraSetFrame(newCamera, RwCameraGetFrame(oldCamera));

    newCamera->beginUpdate = oldCamera->beginUpdate;
    newCamera->endUpdate = oldCamera->endUpdate;

    newCamera->viewWindow.x = oldCamera->viewWindow.x;
    newCamera->viewWindow.y = oldCamera->viewWindow.y;

    newCamera->recipViewWindow.x = oldCamera->recipViewWindow.x;
    newCamera->recipViewWindow.y = oldCamera->recipViewWindow.y;

    newCamera->viewOffset.x = oldCamera->viewOffset.x;
    newCamera->viewOffset.y = oldCamera->viewOffset.y;

    newCamera->nearPlane = oldCamera->nearPlane;
    newCamera->farPlane = oldCamera->farPlane;
    newCamera->fogPlane = oldCamera->fogPlane;

    newCamera->frameBuffer = oldCamera->frameBuffer;
    newCamera->zBuffer = oldCamera->zBuffer;

    newCamera->projectionType = oldCamera->projectionType;

    CameraUpdateZShiftScale(newCamera);

    _rwPluginRegistryCopyObject(&cameraTKList, newCamera, oldCamera);

    return newCamera;
}
