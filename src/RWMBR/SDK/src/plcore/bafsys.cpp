#include "bafsys.h"
#include "balibtyp.h"
#include "../../../../OSWrapper/OS_BASE/OS/OSFile.h"

#include <stdio.h>
#include <string.h>

RwFileFunctions *RwOsGetFileInterface()
{
    return &RWSRCGLOBAL(fileFuncs);
}

static RwBool rwfexist(const RwChar *name)
{
    void *handle;
    RwBool fileExists;

    handle = RWSRCGLOBAL(fileFuncs).rwfopen(name, "rb");
    fileExists = (handle != NULL);
    if (handle)
    {
        RWSRCGLOBAL(fileFuncs).rwfclose(handle);
    }

    return fileExists;
}

#include "es2bafsys.inl"

RwBool _rwFileSystemOpen()
{
    RWSRCGLOBAL(fileFuncs).rwfexist = rwfexist;
    RWSRCGLOBAL(fileFuncs).rwfopen = rwES2fopen;
    RWSRCGLOBAL(fileFuncs).rwfclose = _rwES2fclose;
    RWSRCGLOBAL(fileFuncs).rwfread = _rwES2fread;
    RWSRCGLOBAL(fileFuncs).rwfwrite = _rwES2fwrite;
    RWSRCGLOBAL(fileFuncs).rwfgets = _rwES2fgets;
    RWSRCGLOBAL(fileFuncs).rwfputs = _rwES2fputs;
    RWSRCGLOBAL(fileFuncs).rwfeof = _rwES2feof;
    RWSRCGLOBAL(fileFuncs).rwfseek = _rwES2fseek;
    RWSRCGLOBAL(fileFuncs).rwfflush = _rwES2fflush;
    RWSRCGLOBAL(fileFuncs).rwftell = _rwES2ftell;

    return TRUE;
}

void _rwFileSystemClose()
{
}
