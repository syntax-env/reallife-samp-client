#include "nodeOpenGLSubmitNoLight.h"
#include "../baim3d.h"
#include "../bapipe.h"
#include "../../../plcore/baerr.h"
#include "../../../plcore/rwdbgerr.h"
#include "../../../../gl2toes2/emuinternal.h"

#include <string.h>

typedef void (*rwOpenGLColorXFn)(const GLubyte *);

static rwIm3DPool *openGLImmPool;

static GLenum openGLPrimConvTbl[7];

static RwBool openGLImmInstanceNode(RxPipelineNodeInstance *self, const RxPipelineNodeParam *params);
static RwBool openGLSubmitNoLightNodeInit(RxNodeDefinition *self);
static RwBool openGLSubmitNoLightNode(RxPipelineNodeInstance *self, const RxPipelineNodeParam *params);

RxNodeDefinition *RxNodeDefinitionGetOpenGLImmInstance()
{
    static RwChar openglImmInstance_csl[] = "OpenGLImmInstance.csl";

    static RxNodeDefinition nodeOpenGLImmInstanceCSL = {
        openglImmInstance_csl,    {openGLImmInstanceNode, NULL, NULL, NULL, NULL, NULL, NULL},
        {0, NULL, NULL, 0, NULL}, 0,
        rxNODEDEFCONST,           0,
    };

    return &nodeOpenGLImmInstanceCSL;
}

RxNodeDefinition *RxNodeDefinitionGetOpenGLSubmitNoLight()
{
    static RwChar openglSubmitNoLight_csl[] = "OpenGLSubmitNoLight.csl";

    static RxNodeDefinition nodeOpenGLSubmitNoLight = {
        openglSubmitNoLight_csl,  {openGLSubmitNoLightNode, openGLSubmitNoLightNodeInit, NULL, NULL, NULL, NULL, NULL},
        {0, NULL, NULL, 0, NULL}, 0,
        rxNODEDEFCONST,           0,
    };

    return &nodeOpenGLSubmitNoLight;
}

static RwBool openGLImmInstanceNode(RxPipelineNodeInstance *self, const RxPipelineNodeParam *params)
{
    openGLImmPool = (rwIm3DPool *)RxPipelineNodeParamGetData(params);

    return TRUE;
}

static RwBool openGLSubmitNoLightNodeInit(RxNodeDefinition *self)
{
    memset(openGLPrimConvTbl, 0, sizeof(openGLPrimConvTbl));

    openGLPrimConvTbl[rwPRIMTYPELINELIST] = GL_LINES;
    openGLPrimConvTbl[rwPRIMTYPEPOLYLINE] = GL_LINE_STRIP;
    openGLPrimConvTbl[rwPRIMTYPETRILIST] = GL_TRIANGLES;
    openGLPrimConvTbl[rwPRIMTYPETRISTRIP] = GL_TRIANGLE_STRIP;
    openGLPrimConvTbl[rwPRIMTYPETRIFAN] = GL_TRIANGLE_FAN;

    return TRUE;
}

static RwBool openGLSubmitNoLightNode(RxPipelineNodeInstance *self, const RxPipelineNodeParam *params)
{
    const _rwIm3DPoolStash *stash;
    RwIm3DVertex *vertices;
    RwBool popModelMatrix;
    rwOpenGLColorXFn glColorXFn;

    popModelMatrix = FALSE;

    stash = &openGLImmPool->stash;

    vertices = (RwIm3DVertex *)openGLImmPool->elements;

    emu_glMatrixMode(GL_MODELVIEW);

    glColorXFn = emu_glColor4ubv;

    if (stash->ltm != NULL)
    {
        popModelMatrix = !(stash->ltm->flags & rwMATRIXINTERNALIDENTITY);

        if (popModelMatrix)
        {
            emu_glPushAndLoadMatrix((float *)stash->ltm);
        }
    }

    if (stash->indices != NULL)
    {
        RwImVertexIndex *indices = stash->indices;

        emu_glBegin(openGLPrimConvTbl[stash->primType]);

        switch (stash->primType)
        {
        case rwPRIMTYPEPOLYLINE:
        case rwPRIMTYPETRISTRIP:
        case rwPRIMTYPETRIFAN:
        {
            RwUInt16 numVertices;

            numVertices = stash->numIndices;

            if (stash->flags & rwIM3D_VERTEXUV)
            {
                while (numVertices--)
                {
                    RwIm3DVertex *vert;

                    vert = &vertices[*indices++];

                    glColorXFn((const GLubyte *)&vert->color);
                    emu_glTexCoord2fv((const GLfloat *)&vert->texCoords);
                    emu_glVertex3fv((const GLfloat *)&vert->position);
                }
            }
            else
            {
                while (numVertices--)
                {
                    RwIm3DVertex *vert;

                    vert = &vertices[*indices++];

                    glColorXFn((const GLubyte *)&vert->color);
                    emu_glVertex3fv((const GLfloat *)&vert->position);
                }
            }
            break;
        }
        case rwPRIMTYPETRILIST:
        {
            RwUInt16 numTriangles;

            numTriangles = stash->numIndices / 3;

            if (stash->flags & rwIM3D_VERTEXUV)
            {
                while (numTriangles--)
                {
                    RwIm3DVertex *vert;

                    vert = &vertices[indices[0]];

                    glColorXFn((const GLubyte *)&vert->color);
                    emu_glTexCoord2fv((const GLfloat *)&vert->texCoords);
                    emu_glVertex3fv((const GLfloat *)&vert->position);

                    vert = &vertices[indices[1]];

                    glColorXFn((const GLubyte *)&vert->color);
                    emu_glTexCoord2fv((const GLfloat *)&vert->texCoords);
                    emu_glVertex3fv((const GLfloat *)&vert->position);

                    vert = &vertices[indices[2]];

                    glColorXFn((const GLubyte *)&vert->color);
                    emu_glTexCoord2fv((const GLfloat *)&vert->texCoords);
                    emu_glVertex3fv((const GLfloat *)&vert->position);

                    indices += 3;
                }
            }
            else
            {
                while (numTriangles--)
                {
                    RwIm3DVertex *vert;

                    vert = &vertices[indices[0]];

                    glColorXFn((const GLubyte *)&vert->color);
                    emu_glVertex3fv((const GLfloat *)&vert->position);

                    vert = &vertices[indices[1]];

                    glColorXFn((const GLubyte *)&vert->color);
                    emu_glVertex3fv((const GLfloat *)&vert->position);

                    vert = &vertices[indices[2]];

                    glColorXFn((const GLubyte *)&vert->color);
                    emu_glVertex3fv((const GLfloat *)&vert->position);

                    indices += 3;
                }
            }
            break;
        }
        case rwPRIMTYPELINELIST:
        {
            RwUInt16 numLines;

            numLines = stash->numIndices / 2;

            if (stash->flags & rwIM3D_VERTEXUV)
            {
                while (numLines--)
                {
                    RwIm3DVertex *vert;

                    vert = &vertices[indices[0]];

                    glColorXFn((const GLubyte *)&vert->color);
                    emu_glTexCoord2fv((const GLfloat *)&vert->texCoords);
                    emu_glVertex3fv((const GLfloat *)&vert->position);

                    vert = &vertices[indices[1]];

                    glColorXFn((const GLubyte *)&vert->color);
                    emu_glTexCoord2fv((const GLfloat *)&vert->texCoords);
                    emu_glVertex3fv((const GLfloat *)&vert->position);

                    indices += 2;
                }
            }
            else
            {
                while (numLines--)
                {
                    RwIm3DVertex *vert;

                    vert = &vertices[indices[0]];

                    glColorXFn((const GLubyte *)&vert->color);
                    emu_glVertex3fv((const GLfloat *)&vert->position);

                    vert = &vertices[indices[1]];

                    glColorXFn((const GLubyte *)&vert->color);
                    emu_glVertex3fv((const GLfloat *)&vert->position);

                    indices += 2;
                }
            }
            break;
        }
        default:
        {
            RWERROR((E_RX_INVALIDPRIMTYPE));
            break;
        }
        }
    }
    else
    {
        emu_glBegin(openGLPrimConvTbl[stash->primType]);

        switch (stash->primType)
        {
        case rwPRIMTYPEPOLYLINE:
        case rwPRIMTYPETRISTRIP:
        case rwPRIMTYPETRIFAN:
        {
            RwUInt16 numVertices;

            numVertices = openGLImmPool->numElements;

            if (stash->flags & rwIM3D_VERTEXUV)
            {
                while (numVertices--)
                {
                    glColorXFn((const GLubyte *)&vertices->color);
                    emu_glTexCoord2fv((const GLfloat *)&vertices->texCoords);
                    emu_glVertex3fv((const GLfloat *)&vertices->position);
                    vertices++;
                }
            }
            else
            {
                while (numVertices--)
                {
                    glColorXFn((const GLubyte *)&vertices->color);
                    emu_glVertex3fv((const GLfloat *)&vertices->position);
                    vertices++;
                }
            }
            break;
        }
        case rwPRIMTYPETRILIST:
        {
            RwUInt16 numTriangles;

            numTriangles = openGLImmPool->numElements / 3;

            if (stash->flags & rwIM3D_VERTEXUV)
            {
                while (numTriangles--)
                {
                    glColorXFn((const GLubyte *)&vertices[0].color);
                    emu_glTexCoord2fv((const GLfloat *)&vertices[0].texCoords);
                    emu_glVertex3fv((const GLfloat *)&vertices[0].position);

                    glColorXFn((const GLubyte *)&vertices[1].color);
                    emu_glTexCoord2fv((const GLfloat *)&vertices[1].texCoords);
                    emu_glVertex3fv((const GLfloat *)&vertices[1].position);

                    glColorXFn((const GLubyte *)&vertices[2].color);
                    emu_glTexCoord2fv((const GLfloat *)&vertices[2].texCoords);
                    emu_glVertex3fv((const GLfloat *)&vertices[2].position);
                    vertices += 3;
                }
            }
            else
            {
                while (numTriangles--)
                {
                    glColorXFn((const GLubyte *)&vertices[0].color);
                    emu_glVertex3fv((const GLfloat *)&vertices[0].position);

                    glColorXFn((const GLubyte *)&vertices[1].color);
                    emu_glVertex3fv((const GLfloat *)&vertices[1].position);

                    glColorXFn((const GLubyte *)&vertices[2].color);
                    emu_glVertex3fv((const GLfloat *)&vertices[2].position);
                    vertices += 3;
                }
            }
            break;
        }
        case rwPRIMTYPELINELIST:
        {
            RwUInt16 numLines;

            numLines = openGLImmPool->numElements / 2;

            if (stash->flags & rwIM3D_VERTEXUV)
            {
                while (numLines--)
                {
                    glColorXFn((const GLubyte *)&vertices[0].color);
                    emu_glTexCoord2fv((const GLfloat *)&vertices[0].texCoords);
                    emu_glVertex3fv((const GLfloat *)&vertices[0].position);

                    glColorXFn((const GLubyte *)&vertices[1].color);
                    emu_glTexCoord2fv((const GLfloat *)&vertices[1].texCoords);
                    emu_glVertex3fv((const GLfloat *)&vertices[1].position);
                    vertices += 2;
                }
            }
            else
            {
                while (numLines--)
                {
                    glColorXFn((const GLubyte *)&vertices[0].color);
                    emu_glVertex3fv((const GLfloat *)&vertices[0].position);

                    glColorXFn((const GLubyte *)&vertices[1].color);
                    emu_glVertex3fv((const GLfloat *)&vertices[1].position);
                    vertices += 2;
                }
            }
            break;
        }
        default:
        {
            RWERROR((E_RX_INVALIDPRIMTYPE));
            break;
        }
        }
    }

    emu_glEnd();

    if (popModelMatrix)
    {
        emu_glPopMatrix();
    }

    return TRUE;
}
