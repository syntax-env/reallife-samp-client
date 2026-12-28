// OSWrapper/OS_AND/BUILD/jnilibs/nv_file/nv_file.cpp: part of the Code/Android/OSWrapperInt.cpp unity build (see its first comment).
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#if defined(SAMP_BUILD) && !defined(_WIN32)
#include <ctype.h>
#include <dirent.h>
#include <strings.h>
#endif
#include "OSWrapper/OS_AND/BUILD/jnilibs/nv_file/nv_file.h"
#include "OSWrapper/OS_AND/BUILD/jnilibs/nv_apk_file/nv_apk_file.h"
#include "OSWrapper/OS_AND/BUILD/jnilibs/nv_util/nv_util.h"

#if defined(SAMP_BUILD) && !defined(_WIN32)
// Resolve case-insensitive relative paths on case-sensitive POSIX filesystems (iOS APFS, Android ext4/f2fs).
// Example: "<StorageRoot>/TEXDB/REALLIFE.IMG" -> "<StorageRoot>/texdb/reallife.img",
//          "<StorageRoot>/TEXDB/SAMPCOL.IMG"  -> "<StorageRoot>/texdb/SAMPCOL.img".
static FILE *SampFopenCaseInsensitive(const char *fullPath, const char *rootPrefix)
{
    FILE *fp = fopen(fullPath, "rb");
    if (fp)
        return fp;

    size_t rootLen = (rootPrefix && strncmp(fullPath, rootPrefix, strlen(rootPrefix)) == 0) ? strlen(rootPrefix) : 0;

    // Fast path: lowercase the relative portion (handles TEXDB/REALLIFE.IMG, ANIM/ANIM.IMG, etc.)
    char lowerBuf[512];
    size_t len = strlen(fullPath);
    if (len < sizeof(lowerBuf))
    {
        memcpy(lowerBuf, fullPath, rootLen);
        for (size_t i = rootLen; i <= len; ++i)
            lowerBuf[i] = (char)tolower((unsigned char)fullPath[i]);
        fp = fopen(lowerBuf, "rb");
        if (fp)
            return fp;
    }

    // Slow path: component-by-component case-insensitive directory walk (handles mixed-case like texdb/SAMPCOL.img)
    if (rootLen == 0 || rootLen >= sizeof(lowerBuf) - 2)
        return NULL;

    char curDir[512];
    memcpy(curDir, fullPath, rootLen);
    curDir[rootLen] = '\0';
    while (rootLen > 1 && curDir[rootLen - 1] == '/')
        curDir[--rootLen] = '\0';

    const char *p = fullPath + strlen(rootPrefix);
    while (*p == '/')
        ++p;

    while (*p)
    {
        const char *slash = strchr(p, '/');
        size_t compLen = slash ? (size_t)(slash - p) : strlen(p);
        if (compLen == 0)
        {
            p = slash + 1;
            continue;
        }
        char comp[256];
        if (compLen >= sizeof(comp))
            return NULL;
        memcpy(comp, p, compLen);
        comp[compLen] = '\0';

        DIR *d = opendir(curDir);
        if (!d)
            return NULL;
        const char *matched = NULL;
        char matchedName[256];
        struct dirent *ent;
        while ((ent = readdir(d)) != NULL)
        {
            if (strcasecmp(ent->d_name, comp) == 0)
            {
                strncpy(matchedName, ent->d_name, sizeof(matchedName) - 1);
                matchedName[sizeof(matchedName) - 1] = '\0';
                matched = matchedName;
                break;
            }
        }
        closedir(d);
        if (!matched)
            return NULL;

        size_t curLen = strlen(curDir);
        size_t mLen = strlen(matched);
        if (curLen + 1 + mLen >= sizeof(curDir))
            return NULL;
        curDir[curLen] = '/';
        memcpy(curDir + curLen + 1, matched, mLen + 1);

        if (!slash)
            break;
        p = slash + 1;
        while (*p == '/')
            ++p;
    }

    return fopen(curDir, "rb");
}
#endif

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
#if defined(SAMP_BUILD) && !defined(_WIN32)
        FILE *fp = SampFopenCaseInsensitive(buf, StorageRootBuffer);
#else
        FILE *fp = fopen(buf, "rb");
#endif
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
