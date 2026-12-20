// The OpenGL driver's 2D immediate mode.
#include <stddef.h>
#include <string.h>

#include "drvmodel.h"
#include "../common/barwtyp.h"
#include "../../gl2toes2/emuinternal.h"
#include "../../gl2toes2/stubbedgl.h"
#include "../../src/bacamera.h"
#include "../../src/baraster.h"
#include "../../src/plcore/badevice.h"
#include "../../src/plcore/baimmedi.h"

static GLenum PrimLookup[7];
static RwDevice *GlobalDevice;

static RwBool OpenGLIm2DRenderLine(RwIm2DVertex *verts, RwInt32 numVerts, RwInt32 vert1, RwInt32 vert2)
{
    RwImVertexIndex indices[2];

    indices[0] = (RwImVertexIndex)vert1;
    indices[1] = (RwImVertexIndex)vert2;

    GlobalDevice->fpIm2DRenderIndexedPrimitive(rwPRIMTYPELINELIST, verts, numVerts, indices, 2);

    return TRUE;
}

static RwBool OpenGLIm2DRenderTriangle(RwIm2DVertex *verts, RwInt32 numVerts, RwInt32 vert1, RwInt32 vert2,
                                       RwInt32 vert3)
{
    RwImVertexIndex indices[3];

    indices[0] = (RwImVertexIndex)vert1;
    indices[1] = (RwImVertexIndex)vert2;
    indices[2] = (RwImVertexIndex)vert3;

    GlobalDevice->fpIm2DRenderIndexedPrimitive(rwPRIMTYPETRILIST, verts, numVerts, indices, 3);

    return TRUE;
}

inline void SetupScreenSpaceProjection()
{
    emu_glMatrixMode(GL_PROJECTION);
    emu_glPushMatrix();
    emu_glLoadIdentity();

    if (dgGGlobals.curCamera)
    {
        RwRaster *frameBuffer = RwCameraGetRaster(dgGGlobals.curCamera);
        RwRaster *rasterParent = frameBuffer;

        while (rasterParent != rasterParent->parent)
            rasterParent = rasterParent->parent;

        if (frameBuffer->cType == rwRASTERTYPECAMERATEXTURE)
            emu_glScalef(1.0f, -1.0f, 1.0f);

        emu_glScaled(2.0 / frameBuffer->width, -2.0 / frameBuffer->height, 1.0);
        emu_glTranslated(frameBuffer->width * -0.5, frameBuffer->height * -0.5, 0.0);
    }

    emu_glMatrixMode(EMU_MATRIXMODE_VIEW);
    emu_glPushMatrix();
    emu_glLoadIdentity();
    emu_glMatrixMode(GL_MODELVIEW);
    emu_glPushMatrix();
    emu_glLoadIdentity();
}

inline void CleanUpScreenSpaceProjection()
{
    emu_glMatrixMode(GL_PROJECTION);
    emu_glPopMatrix();
    emu_glMatrixMode(EMU_MATRIXMODE_VIEW);
    emu_glPopMatrix();
    emu_glMatrixMode(GL_MODELVIEW);
    emu_glPopMatrix();
}

static RwBool OpenGLIm2DRenderPrimitive(RwPrimitiveType primType, RwIm2DVertex *vertices, RwInt32 numVertices)
{
    RwInt32 index = 0;
    RwOpenGLVertex *vert = vertices;

    SetupScreenSpaceProjection();

    emu_ArraysReset();
    emu_ArraysVertex(vertices, numVertices * sizeof(RwIm2DVertex), numVertices, sizeof(RwIm2DVertex));
    emu_ArraysVertexAttrib(0, 3, GL_FLOAT, GL_FALSE, 0);
    emu_ArraysVertexAttrib(3, 4, GL_UNSIGNED_BYTE, GL_TRUE, offsetof(RwIm2DVertex, r));
    emu_ArraysVertexAttrib(1, 2, GL_FLOAT, GL_FALSE, offsetof(RwIm2DVertex, s));
    emu_ArraysDrawCurrent(PrimLookup[primType]);

    CleanUpScreenSpaceProjection();

    return TRUE;
}

static RwBool OpenGLIm2DRenderIndexedPrimitive(RwPrimitiveType primType, RwIm2DVertex *vertices, RwInt32 numVertices,
                                               RwImVertexIndex *indices, RwInt32 numIndices)
{
    SetupScreenSpaceProjection();

    emu_ArraysReset();
    emu_ArraysIndices(indices, GL_UNSIGNED_SHORT, numIndices);
    emu_ArraysVertex(vertices, numVertices * sizeof(RwIm2DVertex), numVertices, sizeof(RwIm2DVertex));
    emu_ArraysVertexAttrib(0, 3, GL_FLOAT, GL_FALSE, 0);
    emu_ArraysVertexAttrib(3, 4, GL_UNSIGNED_BYTE, GL_TRUE, offsetof(RwIm2DVertex, r));
    emu_ArraysVertexAttrib(1, 2, GL_FLOAT, GL_FALSE, offsetof(RwIm2DVertex, s));
    emu_ArraysDrawCurrent(PrimLookup[primType]);

    CleanUpScreenSpaceProjection();

    return TRUE;
}

void _rwOpenGLIm2DSetSubmitFuncs()
{
    GlobalDevice->fpIm2DRenderPrimitive = OpenGLIm2DRenderPrimitive;
    GlobalDevice->fpIm2DRenderIndexedPrimitive = OpenGLIm2DRenderIndexedPrimitive;
}

void _rwOpenGLIm2DSetVertexFuncs(RwBool zTestOn, RwBool zWriteOn, RwBool alphaVertexOn)
{
}

void _rwOpenGLIm2DOpen(RwDevice *device)
{
    GlobalDevice = device;

    memset(PrimLookup, 0, sizeof(PrimLookup));
    PrimLookup[rwPRIMTYPELINELIST] = GL_LINES;
    PrimLookup[rwPRIMTYPEPOLYLINE] = GL_LINE_STRIP;
    PrimLookup[rwPRIMTYPETRILIST] = GL_TRIANGLES;
    PrimLookup[rwPRIMTYPETRISTRIP] = GL_TRIANGLE_STRIP;
    PrimLookup[rwPRIMTYPETRIFAN] = GL_TRIANGLE_FAN;

    device->fpIm2DRenderLine = OpenGLIm2DRenderLine;
    device->fpIm2DRenderTriangle = OpenGLIm2DRenderTriangle;
    _rwOpenGLIm2DSetSubmitFuncs();
}

void _rwOpenGLIm2DClose()
{
}
