#pragma once

#include <stdarg.h>
#include <stddef.h>
#include "../../os/mbr/ostypes.h"

typedef int (*vecSprintfFunc)(RwChar *, const RwChar *, ...);

typedef int (*vecVsprintfFunc)(RwChar *, const RwChar *, va_list);

typedef RwChar *(*vecStrcpyFunc)(RwChar *, const RwChar *);

typedef RwChar *(*vecStrncpyFunc)(RwChar *, const RwChar *, size_t);

typedef RwChar *(*vecStrcatFunc)(RwChar *, const RwChar *);

typedef RwChar *(*vecStrncatFunc)(RwChar *, const RwChar *, size_t);

typedef RwChar *(*vecStrrchrFunc)(const RwChar *, int);

typedef RwChar *(*vecStrchrFunc)(const RwChar *, int);

typedef int (*vecStrcmpFunc)(const RwChar *, const RwChar *);

typedef int (*vecStricmpFunc)(const RwChar *, const RwChar *);

typedef size_t (*vecStrlenFunc)(const RwChar *);

typedef RwChar *(*vecStruprFunc)(RwChar *);

typedef RwChar *(*vecStrlwrFunc)(RwChar *);

typedef RwChar *(*vecStrtokFunc)(RwChar *, const RwChar *);

typedef int (*vecSscanfFunc)(const RwChar *, const RwChar *, ...);

typedef struct RwStringFunctions RwStringFunctions;

struct RwStringFunctions
{
    vecSprintfFunc vecSprintf;
    vecVsprintfFunc vecVsprintf;
    vecStrcpyFunc vecStrcpy;
    vecStrncpyFunc vecStrncpy;
    vecStrcatFunc vecStrcat;
    vecStrncatFunc vecStrncat;
    vecStrrchrFunc vecStrrchr;
    vecStrchrFunc vecStrchr;
    vecStrcmpFunc vecStrcmp;
    vecStricmpFunc vecStricmp;
    vecStrlenFunc vecStrlen;
    vecStruprFunc vecStrupr;
    vecStrlwrFunc vecStrlwr;
    vecStrtokFunc vecStrtok;
    vecSscanfFunc vecSscanf;
};

// RenderWare's string wrappers (macros: they leave no trace in the DWARF; the names are RenderWare's)
#define rwstrcpy(_dst, _src) RWSRCGLOBAL(stringFuncs).vecStrcpy(_dst, _src)
#define rwstrlen(_str) RWSRCGLOBAL(stringFuncs).vecStrlen(_str)
#define rwstrcat(_dst, _src) RWSRCGLOBAL(stringFuncs).vecStrcat(_dst, _src)
#define rwstrncat(_dst, _src, _n) RWSRCGLOBAL(stringFuncs).vecStrncat(_dst, _src, _n)
#define rwstrchr(_str, _ch) RWSRCGLOBAL(stringFuncs).vecStrchr(_str, _ch)
#define rwstrrchr(_str, _ch) RWSRCGLOBAL(stringFuncs).vecStrrchr(_str, _ch)
#define rwstrncpy(_dst, _src, _n) RWSRCGLOBAL(stringFuncs).vecStrncpy(_dst, _src, _n)
#define rwstrcmp(_s1, _s2) RWSRCGLOBAL(stringFuncs).vecStrcmp(_s1, _s2)
#define rwsprintf RWSRCGLOBAL(stringFuncs).vecSprintf
#define rwsscanf RWSRCGLOBAL(stringFuncs).vecSscanf

// functions (defined in rwstring.cpp)
typedef union RwPtrChar RwPtrChar;

union RwPtrChar
{
    RwChar *ptrChar;
    const RwChar *constptrChar;
};

static int StrICmp(const RwChar *s1, const RwChar *s2);

static RwChar *StrUpr(RwChar *s);

static RwChar *StrLwr(RwChar *s);

static RwChar *StrChr(const RwChar *s, int c);

static RwChar *StrRChr(const RwChar *s, int c);

RwBool _rwStringOpen();

void _rwStringClose();

#define rwstrupr(_str) RWSRCGLOBAL(stringFuncs).vecStrupr(_str)
#define rwstrlwr(_str) RWSRCGLOBAL(stringFuncs).vecStrlwr(_str)
