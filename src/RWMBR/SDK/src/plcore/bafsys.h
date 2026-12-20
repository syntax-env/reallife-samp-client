#pragma once

#include <stddef.h>
#include "../../os/mbr/ostypes.h"

typedef RwBool (*rwFnFexist)(const RwChar *);

typedef void *(*rwFnFopen)(const RwChar *, const RwChar *);

typedef int (*rwFnFclose)(void *);

typedef size_t (*rwFnFread)(void *, size_t, size_t, void *);

typedef size_t (*rwFnFwrite)(const void *, size_t, size_t, void *);

typedef RwChar *(*rwFnFgets)(RwChar *, int, void *);

typedef int (*rwFnFputs)(const RwChar *, void *);

typedef int (*rwFnFeof)(void *);

typedef int (*rwFnFseek)(void *, long int, int);

typedef int (*rwFnFflush)(void *);

typedef int (*rwFnFtell)(void *);

typedef struct RwFileFunctions RwFileFunctions;

struct RwFileFunctions
{
    rwFnFexist rwfexist;
    rwFnFopen rwfopen;
    rwFnFclose rwfclose;
    rwFnFread rwfread;
    rwFnFwrite rwfwrite;
    rwFnFgets rwfgets;
    rwFnFputs rwfputs;
    rwFnFeof rwfeof;
    rwFnFseek rwfseek;
    rwFnFflush rwfflush;
    rwFnFtell rwftell;
};

// functions (defined in bafsys.cpp)
RwFileFunctions *RwOsGetFileInterface();

RwBool _rwFileSystemOpen();

void _rwFileSystemClose();
