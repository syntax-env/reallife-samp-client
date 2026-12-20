#pragma once

#include "../../os/mbr/ostypes.h"
#include "badevice.h"
#include "bafsys.h"
#include "bamemory.h"
#include "batypes.h"
#include "rwstring.h"

enum RwEngineStatus
{
    rwENGINESTATUSIDLE,
    rwENGINESTATUSINITED,
    rwENGINESTATUSOPENED,
    rwENGINESTATUSSTARTED,
    rwENGINESTATUSFORCEENUMSIZEINT = 2147483647,
};

typedef RwEngineStatus RwEngineStatus;

typedef struct RwGlobals RwGlobals;

struct RwGlobals
{
    void *curCamera;
    void *curWorld;
    RwUInt16 renderFrame;
    RwUInt16 lightFrame;
    RwUInt16 pad[2];
    RwDevice dOpenDevice;
    RwStandardFunc stdFunc[29];
    RwLinkList dirtyFrameList;
    RwFileFunctions fileFuncs;
    RwStringFunctions stringFuncs;
    RwMemoryFunctions memoryFuncs;
    RwMemoryAllocFn memoryAlloc;
    RwMemoryFreeFn memoryFree;
    RwMetrics *metrics;
    RwEngineStatus engineStatus;
    RwUInt32 resArenaInitSize;
};

typedef struct RwModuleInfo RwModuleInfo;

struct RwModuleInfo
{
    RwInt32 globalsOffset;
    RwInt32 numInstances;
};

// defined in badevice.cpp
extern void *RwEngineInstance;

#define RWSRCGLOBAL(variable) (((RwGlobals *)RwEngineInstance)->variable)

// RenderWare's indices into RwGlobals::stdFunc (its enum isn't in the DWARF; the offsets the callers use)
#define rwSTANDARDCAMERABEGINUPDATE 1
#define rwSTANDARDRGBTOPIXEL 2
#define rwSTANDARDPIXELTORGB 3
#define rwSTANDARDRASTERCREATE 4
#define rwSTANDARDRASTERDESTROY 5
#define rwSTANDARDIMAGEGETRASTER 6
#define rwSTANDARDRASTERSETIMAGE 7
#define rwSTANDARDTEXTURESETRASTER 8
#define rwSTANDARDIMAGEFINDRASTERFORMAT 9
#define rwSTANDARDCAMERAENDUPDATE 10
#define rwSTANDARDSETRASTERCONTEXT 11
#define rwSTANDARDRASTERSUBRASTER 12
#define rwSTANDARDRASTERCLEARRECT 13
#define rwSTANDARDRASTERCLEAR 14
#define rwSTANDARDRASTERLOCK 15
#define rwSTANDARDRASTERUNLOCK 16
#define rwSTANDARDRASTERRENDER 17
#define rwSTANDARDRASTERRENDERSCALED 18
#define rwSTANDARDRASTERRENDERFAST 19
#define rwSTANDARDRASTERSHOWRASTER 20
#define rwSTANDARDCAMERACLEAR 21
#define rwSTANDARDRASTERLOCKPALETTE 23
#define rwSTANDARDRASTERUNLOCKPALETTE 24
#define rwSTANDARDNATIVETEXTUREGETSIZE 25
#define rwSTANDARDNATIVETEXTUREREAD 26
#define rwSTANDARDNATIVETEXTUREWRITE 27
#define rwSTANDARDRASTERGETMIPLEVELS 28

// RenderWare's free list wrappers (macros: not in the DWARF)
#define RwFreeListAlloc(_f, _h) (RWSRCGLOBAL(memoryAlloc)(_f))
#define RwFreeListFree(_f, _p) (RWSRCGLOBAL(memoryFree)(_f, _p))
#define RwMalloc(_s, _h) (RWSRCGLOBAL(memoryFuncs).rwmalloc(_s))
#define RwFree(_p) (RWSRCGLOBAL(memoryFuncs).rwfree(_p))
#define RwRealloc(_p, _s, _h) (RWSRCGLOBAL(memoryFuncs).rwrealloc(_p, _s))
#define RwCalloc(_n, _s, _h) (RWSRCGLOBAL(memoryFuncs).rwcalloc(_n, _s))

// RenderWare's file system wrapper (a macro: not in the DWARF)
#define RwFexist(_name) (RWSRCGLOBAL(fileFuncs).rwfexist(_name))
#define RwFopen(_name, _mode) (RWSRCGLOBAL(fileFuncs).rwfopen(_name, _mode))
#define RwFclose(_fptr) (RWSRCGLOBAL(fileFuncs).rwfclose(_fptr))
#define RwFread(_addr, _size, _count, _fptr) (RWSRCGLOBAL(fileFuncs).rwfread(_addr, _size, _count, _fptr))
#define RwFwrite(_addr, _size, _count, _fptr) (RWSRCGLOBAL(fileFuncs).rwfwrite(_addr, _size, _count, _fptr))
#define RwFeof(_fptr) (RWSRCGLOBAL(fileFuncs).rwfeof(_fptr))
#define RwFseek(_fptr, _offset, _origin) (RWSRCGLOBAL(fileFuncs).rwfseek(_fptr, _offset, _origin))
#define RwFtell(_fptr) (RWSRCGLOBAL(fileFuncs).rwftell(_fptr))
