// OSWrapper/OS_AND/BUILD/jnilibs/nv_file/nv_file.cpp: part of the Code/Android/OSWrapperInt.cpp unity build (see its first comment).
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "OSWrapper/OS_AND/BUILD/jnilibs/nv_file/nv_file.h"
#include "OSWrapper/OS_AND/BUILD/jnilibs/nv_apk_file/nv_apk_file.h"
#include "OSWrapper/OS_AND/BUILD/jnilibs/nv_util/nv_util.h"

typedef struct
{
    int type;
    FILE *handle;
} NvFileHandle;

// NvFileHandle::type: a file in the APK (handle is an NvAPKFile) or on storage (a FILE); the DWARF's anonymous enum
// (nv_file.cpp:38)
enum
{
    APK_FILE,
    STD_FILE,
};

void NvFInit()
{
}

// Where a path is looked for: with appPrefix, in the APK first (when checkAPK and not userOnly), else under the storage
// root as <root>/<appPrefix><path>. Without one, an absolute path under /data/app (the APK itself: from then on files
// aren't looked for in the APK, ReadApkAsZip), another absolute path under the storage root's base (the part before its
// "/Android"), and a relative one under the storage root.
// ReadApkAsZip is read before the first if: the original loads it (an i1 after GlobalOpt, no debug location) at the
// start of the appPrefix branch, before its sprintf, which only an entry-block load sunk by InstCombine gives (moving
// the load above the sprintf in our IR matches). Lines 59-61 of the original have no rows, so a statement there that
// leaves no code of its own fits; `checkAPK = checkAPK && !ReadApkAsZip;` gives the same code (a free choice).
NvFile *NvFOpen(const char *appPrefix, const char *path, bool userOnly, bool checkAPK)
{
    NvFileHandle *handle = (NvFileHandle *)malloc(sizeof(NvFileHandle));
    static int baseRootIndex = -1;
    static char baseRoot[128];
    static bool ReadApkAsZip = false;
    char buf[512];
    if (ReadApkAsZip)
        checkAPK = false;
    if (!appPrefix)
    {
        if (path[0] == '/')
        {
            if (strstr(path, "/data/app"))
            {
                ReadApkAsZip = true;
                sprintf(buf, "%s", path);
            }
            else
            {
                if (baseRootIndex == -1)
                {
                    char *baseStr = strstr(StorageRootBuffer, "/Android");
                    if (!baseStr)
                        baseStr = strstr(StorageRootBuffer, "/android");
                    if (baseStr)
                    {
                        baseRootIndex = baseStr - StorageRootBuffer;
                        strncpy(baseRoot, StorageRootBuffer, baseRootIndex);
                        baseRoot[baseRootIndex] = 0;
                    }
                    else
                    {
                        strcpy(baseRoot, StorageBaseRootBuffer);
                        baseRootIndex = strlen(baseRoot);
                    }
                }
                sprintf(buf, "%s/%s", baseRoot, path);
            }
        }
        else
            sprintf(buf, "%s%s", StorageRootBuffer, path);
    }
    else
        sprintf(buf, "%s/%s%s", StorageRootBuffer, appPrefix, path);
    handle->type = APK_FILE;
    handle->handle = (appPrefix && checkAPK && !userOnly) ? (FILE *)NvAPKOpen(path) : NULL;
    if (!handle->handle)
    {
        FILE *fp = fopen(buf, "rb");
        if (fp)
        {
            handle->type = STD_FILE;
            handle->handle = fp;
        }
        else
        {
            free(handle);
            handle = NULL;
        }
    }
    return handle;
}

int NvFIsApkFile(NvFile *file)
{
    NvFileHandle *handle = (NvFileHandle *)file;
    return handle->type != STD_FILE;
}

void NvFClose(NvFile *file)
{
    NvFileHandle *handle = (NvFileHandle *)file;
    if (handle->type == STD_FILE)
        fclose(handle->handle);
    else
        NvAPKClose(handle->handle);
    free(handle);
}

int NvFGetc(NvFile *stream)
{
    NvFileHandle *handle = (NvFileHandle *)stream;
    if (handle->type == STD_FILE)
        return fgetc(handle->handle);
    else
        return NvAPKGetc(handle->handle);
}

char *NvFGets(char *s, int size, NvFile *stream)
{
    NvFileHandle *handle = (NvFileHandle *)stream;
    if (handle->type == STD_FILE)
        return fgets(s, size, handle->handle);
    else
        return NvAPKGets(s, size, handle->handle);
}

size_t NvFSize(NvFile *stream)
{
    NvFileHandle *handle = (NvFileHandle *)stream;
    if (handle->type == STD_FILE)
    {
        int pos = ftell(handle->handle);
        fseek(handle->handle, 0, SEEK_END);
        int size = ftell(handle->handle);
        fseek(handle->handle, pos, SEEK_SET);
        return size;
    }
    else
        return NvAPKSize(handle->handle);
}

long int NvFSeek(NvFile *stream, long int offset, int type)
{
    NvFileHandle *handle = (NvFileHandle *)stream;
    if (handle->type == STD_FILE)
        return fseek(handle->handle, offset, type);
    else
        return NvAPKSeek(handle->handle, offset, type);
}

long int NvFTell(NvFile *stream)
{
    NvFileHandle *handle = (NvFileHandle *)stream;
    if (handle->type == STD_FILE)
        return ftell(handle->handle);
    else
        return NvAPKTell(handle->handle);
}

size_t NvFRead(void *ptr, size_t size, size_t nmemb, NvFile *stream)
{
    NvFileHandle *handle = (NvFileHandle *)stream;
    if (handle->type == STD_FILE)
        return fread(ptr, size, nmemb, handle->handle);
    else
        return NvAPKRead(ptr, size, nmemb, handle->handle);
}

int NvFEOF(NvFile *stream)
{
    NvFileHandle *handle = (NvFileHandle *)stream;
    if (handle->type == STD_FILE)
        return feof(handle->handle);
    else
        return NvAPKEOF(handle->handle);
}
