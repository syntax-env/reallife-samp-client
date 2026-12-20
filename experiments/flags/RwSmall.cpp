// Flag-verification sample: small RenderWare (RWMBR) functions, written from the RW 3.x API.
// Not the final source layout. Check with:
//   tools/cc.sh experiments/flags/RwSmall.cpp build/obj/experiments/RwSmall.o
//   python tools/funcdiff.py lib/armeabi-v7a/libGTASA.so build/obj/experiments/RwSmall.o
typedef int RwInt32;
typedef unsigned int RwUInt32;
typedef unsigned char RwUInt8;
typedef int RwBool;
typedef float RwReal;

struct RwV3d { RwReal x, y, z; };
struct RwBBox { RwV3d sup; RwV3d inf; };
struct RwMatrixTag { RwV3d right; RwUInt32 flags; RwV3d up; RwUInt32 pad1; RwV3d at; RwUInt32 pad2; RwV3d pos; RwUInt32 pad3; };
typedef RwMatrixTag RwMatrix;

struct RwObject { RwUInt8 type, subType, flags, privateFlags; void *parent; };
struct RwLLLink { RwLLLink *next, *prev; };
struct RwFrame
{
    RwObject object;
    RwLLLink inDirtyListLink;
    RwMatrix modelling;
    RwMatrix ltm;
    RwLLLink objectList;
    RwFrame *child;
    RwFrame *next;
    RwFrame *root;
};

enum { rwMATRIXTYPEORTHONORMAL = 0x3, rwMATRIXINTERNALIDENTITY = 0x20000 };
enum { rwFRAMEPRIVATEHIERARCHYSYNCLTM = 0x1, rwFRAMEPRIVATEHIERARCHYSYNCOBJ = 0x2 };

#define rwMatrixSetFlags(m, flagsbit) ((m)->flags = (flagsbit))
#define rwMatrixGetFlags(m) ((m)->flags)
#define rwObjectTestPrivateFlags(c, flag) (((const RwObject *)(c))->privateFlags & (flag))

RwMatrix *RwMatrixUpdate(RwMatrix *matrix)
{
    rwMatrixSetFlags(matrix, rwMatrixGetFlags(matrix) & ~(rwMATRIXINTERNALIDENTITY | rwMATRIXTYPEORTHONORMAL));
    return matrix;
}

RwBBox *RwBBoxInitialize(RwBBox *boundBox, const RwV3d *vertex)
{
    boundBox->inf = *vertex;
    boundBox->sup = *vertex;
    return boundBox;
}

RwBBox *RwBBoxAddPoint(RwBBox *boundBox, const RwV3d *vertex)
{
    if (boundBox->inf.x > vertex->x) boundBox->inf.x = vertex->x;
    if (boundBox->inf.y > vertex->y) boundBox->inf.y = vertex->y;
    if (boundBox->inf.z > vertex->z) boundBox->inf.z = vertex->z;
    if (boundBox->sup.x < vertex->x) boundBox->sup.x = vertex->x;
    if (boundBox->sup.y < vertex->y) boundBox->sup.y = vertex->y;
    if (boundBox->sup.z < vertex->z) boundBox->sup.z = vertex->z;
    return boundBox;
}

RwBool RwBBoxContainsPoint(const RwBBox *boundBox, const RwV3d *vertex)
{
    return boundBox->inf.x <= vertex->x && boundBox->inf.y <= vertex->y && boundBox->inf.z <= vertex->z &&
           boundBox->sup.x >= vertex->x && boundBox->sup.y >= vertex->y && boundBox->sup.z >= vertex->z;
}

RwFrame *RwFrameGetRoot(const RwFrame *frame)
{
    return frame->root;
}

RwBool RwFrameDirty(const RwFrame *frame)
{
    return rwObjectTestPrivateFlags(frame->root, rwFRAMEPRIVATEHIERARCHYSYNCLTM | rwFRAMEPRIVATEHIERARCHYSYNCOBJ);
}
