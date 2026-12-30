// OSWrapper/OS_AND/ANDFile.cpp: part of the Code/Android/OSWrapperInt.cpp unity build (see its first comment).
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "OSWrapper/OS_AND/BUILD/jnilibs/nv_file/nv_file.h"
#include "OSWrapper/OS_BASE/OS/OSFile.h"
#include "OSWrapper/OS_BASE/OS/OSMutex.h"
#include "OSWrapper/OS_BASE/LIB/LIBZipFile.h"
#include "OSWrapper/OS_AND/BUILD/jnilibs/nv_util/nv_util.h"
#include "OSWrapper/OS_AND/BUILD/jnilibs/war_media/war_media.h"

// names ours, not the original's (unconfirmed)
// AND_FileUpdate's async read budget: the least frame time it counts (s), the kilobytes per second and the
// least it reads per file
#define AND_ASYNC_MIN_DELTA 0.1
#define AND_ASYNC_READ_KB_PER_S 768.0
#define AND_ASYNC_MIN_READ 0x1400
// The room the full paths get on top of their parts' lengths
#define AND_PATH_SLACK 10
// The directory listing: the most entries it returns and the size of the buffer their names go into
#define AND_DIR_MAX_ENTRIES 256
#define AND_DIR_NAMES_SIZE 0x10000

int MaxAsyncReadMultiply = 1;

void OS_FileSetAsyncReadMultiple(int val)
{
    MaxAsyncReadMultiply = val;
}

const char *BasePath;
OSMutex fileMutex;

void AND_FileInitialize()
{
    fileMutex = OS_MutexCreate("FileMutex");
}

void AND_FileCleanup()
{
    OS_MutexDelete(fileMutex);
    fileMutex = NULL;
}

void AsyncFileLock()
{
    OS_MutexObtain(fileMutex);
}

void AsyncFileUnlock()
{
    OS_MutexRelease(fileMutex);
}

// A file OS_FileOpen opened: read through NVIDIA's NvFile (from the APK or the file system), written through stdio.
// An async read (fileAsync, OSFAT_ReadAsync) only records its destination (readBuffer, numReadBytes); AND_FileUpdate
// reads it in chunks each frame, and AsyncFlush reads what's left at once. subOffset and subLength make the file a
// window into itself (OS_FileSubHandle; subLength -1: the whole file)
struct AndroidFile
{
    NvFile *readFileHandle;
    FILE *writeFileHandle;
    bool fileAsync;
    bool justCreated;
    char *readBuffer;
    int numReadBytes;
    AndroidFile *nextAsyncFile;
    int subLength;
    int subOffset;
    static AndroidFile *firstAsyncFile;

    AndroidFile()
    {
        readFileHandle = NULL;
        writeFileHandle = NULL;
        fileAsync = false;
        justCreated = false;
        readBuffer = NULL;
        nextAsyncFile = NULL;
        subLength = -1;
        subOffset = 0;
    }
    ~AndroidFile()
    {
        if (fileAsync)
        {
            if (readBuffer)
                AsyncFlush();
            RemoveFromList();
        }
    }
    void InitAsync()
    {
        AsyncFileLock();
        fileAsync = true;
        nextAsyncFile = firstAsyncFile;
        firstAsyncFile = this;
        AsyncFileUnlock();
    }
    void RemoveFromList()
    {
        AsyncFileLock();
        AndroidFile *curFile = firstAsyncFile;
        if (curFile == this)
            firstAsyncFile = nextAsyncFile;
        else
        {
            do
            {
                if (curFile->nextAsyncFile == this)
                {
                    curFile->nextAsyncFile = nextAsyncFile;
                    break;
                }
                curFile = curFile->nextAsyncFile;
            } while (curFile);
        }
        nextAsyncFile = NULL;
        AsyncFileUnlock();
    }
    // Reads up to numBytes of the pending async read; true once it's done (or there was none)
    bool UpdateRead(int numBytes)
    {
        AsyncFileLock();
        if (!readBuffer)
        {
            AsyncFileUnlock();
            return true;
        }
        if (numReadBytes > numBytes)
        {
            NvFRead(readBuffer, 1, numBytes, readFileHandle);
            readBuffer += numBytes;
            numReadBytes -= numBytes;
            AsyncFileUnlock();
            return false;
        }
        NvFRead(readBuffer, 1, numReadBytes, readFileHandle);
        readBuffer = NULL;
        AsyncFileUnlock();
        return true;
    }
    OSFileError ReadAsync(void *intoBuffer, int numBytes)
    {
        if (readBuffer)
            AsyncFlush();
        readBuffer = (char *)intoBuffer;
        numReadBytes = numBytes;
        return OSFE_NoError;
    }
    int SizeAsync()
    {
        if (readBuffer)
            AsyncFlush();
        return NvFSize(readFileHandle);
    }
    // The original loads readFileHandle before the subLength test (GVN reuses OS_FileSetPosition's load when there's
    // nothing to flush): one NvFSeek per case, each reading it first; `subOffset + position`, as the columns say
    // (156:33 the load, 156:43 the add). No local in the DWARF, so not a cached handle.
    OSFileError SetPositionAsync(int position)
    {
        if (readBuffer)
            AsyncFlush();
        if (subLength >= 0)
            return NvFSeek(readFileHandle, subOffset + position, SEEK_SET) == 0 ? OSFE_NoError : OSFE_UnknownError;
        return NvFSeek(readFileHandle, position, SEEK_SET) == 0 ? OSFE_NoError : OSFE_UnknownError;
    }
    OSFileError AsyncState()
    {
        if (readBuffer)
            return OSFE_IOPending;
        return OSFE_NoError;
    }
    OSFileError AsyncFlush()
    {
        AsyncFileLock();
        if (readBuffer)
        {
            NvFRead(readBuffer, 1, numReadBytes, readFileHandle);
            readBuffer = NULL;
        }
        AsyncFileUnlock();
        return OSFE_NoError;
    }
};

AndroidFile *AndroidFile::firstAsyncFile;

// The first file is updated before the loop: two UpdateRead calls (which the late passes merge into one, with no line;
// the original's call has line 0) make the inline cost 225, so NVEventAppMain calls this rather than inlining it.
// Columns: `curFile && deltaTime > 0` (203:14), the loop at 213:3; its next-file load is at 213:19 in the original, ours
// at the member name (the original's loop text isn't known, but the code matches).
// Each frame: every async file reads up to 768 KB per second of deltaTime (at least 0.1 s' worth), times
// MaxAsyncReadMultiply
void AND_FileUpdate(double deltaTime)
{
    AsyncFileLock();
    AndroidFile *curFile = AndroidFile::firstAsyncFile;
    if (deltaTime <= AND_ASYNC_MIN_DELTA)
        deltaTime = AND_ASYNC_MIN_DELTA;
    if (curFile && deltaTime > 0)
    {
        int maxRead = (int)(deltaTime * AND_ASYNC_READ_KB_PER_S * 1024.0) * MaxAsyncReadMultiply;
        if (maxRead < AND_ASYNC_MIN_READ)
            maxRead = AND_ASYNC_MIN_READ;
        curFile->UpdateRead(maxRead);
        while ((curFile = curFile->nextAsyncFile))
            curFile->UpdateRead(maxRead);
    }
    AsyncFileUnlock();
}

void OS_SetFilePathOffset(const char *offset)
{
    if (BasePath)
        free((void *)BasePath);
    BasePath = strdup(offset);
}

char *OS_FileGetArchiveName(OSFileArchive type)
{
    return AND_FileGetArchiveName(type);
}

bool OS_FileFromApk(OSFile *intoFile)
{
    return NvFIsApkFile(((AndroidFile *)intoFile)->readFileHandle);
}

// basepathLen starts as strlen(BasePath) before the malloc (the original's strlen calls are shared: 275:16/35, and
// the malloc line has its own `+ strlen(StorageRootBuffer) + 10`, 278:70/72/98), and the read case tests
// `filename[0] == '/'` first (318:8 the load, 318:20 the compare, 318:27 the &&). strSize has no location in the
// DWARF, as here.
OSFileError OS_FileOpen(OSFileDataArea area, OSFile *intoFile, const char *filename, OSFileAccessType access)
{
    // User files and anything written live under the storage root (StorageRootBuffer); the rest is read from BasePath,
    // through NvFOpen (the APK's assets, or an absolute path)
    const bool useStorage = area == OSFDA_User || access == OSFAT_Write || access == OSFAT_ReadWrite;
    AndroidFile *file = new AndroidFile;
    if (!strncmp(filename, ".\\", 2))
        filename += 2;
    if (!strncmp(filename, "./", 2))
        filename += 2;
    if (!BasePath)
        BasePath = strdup("");
    int strSize = strlen(filename) + strlen(BasePath);
    int basepathLen = strlen(BasePath);
    char *newPath = (char *)malloc(strlen(filename) + strlen(BasePath) + strlen(StorageRootBuffer) + AND_PATH_SLACK);
    if (useStorage)
    {
        basepathLen = strlen(StorageRootBuffer) + basepathLen + 1;
        sprintf(newPath, "%s/%s", StorageRootBuffer, BasePath);
        mkdir(newPath, 0777);
        strcat(newPath, filename);
    }
    else
    {
        strcpy(newPath, BasePath);
        strcat(newPath, filename);
    }
    char *endChar = newPath + strlen(newPath) - 1;
    while (*endChar == ' ')
    {
        *endChar = 0;
        endChar--;
    }
    char *charToConvert = strchr(newPath, '\\');
    while (charToConvert)
    {
        *charToConvert = '/';
        charToConvert = strchr(newPath, '\\');
    }
    switch (access)
    {
    case OSFAT_Read:
    case OSFAT_ReadAsync:
        if (filename[0] == '/' && !useStorage)
            file->readFileHandle = NvFOpen(NULL, filename, false, true);
        if (!file->readFileHandle)
            file->readFileHandle = NvFOpen(BasePath, newPath + basepathLen, useStorage, true);
        break;
    case OSFAT_Write:
        file->writeFileHandle = fopen(newPath, "wb");
        break;
    case OSFAT_ReadWrite:
        file->writeFileHandle = fopen(newPath, "rb+");
        if (!file->writeFileHandle)
        {
            file->writeFileHandle = fopen(newPath, "wb+");
            file->justCreated = true;
        }
        break;
    }
    free(newPath);
    // Not found: look in the zip archives (ZIP_AddStorage)
    if (!useStorage && !file->readFileHandle)
    {
        OSFile zipFile = ZIPFile::OpenFromStorage(filename, access);
        if (zipFile)
        {
            *intoFile = zipFile;
            return OSFE_NoError;  // original bug: file leaks
        }
    }
    if (access == OSFAT_ReadAsync && file->readFileHandle && !NvFIsApkFile(file->readFileHandle))
        file->InitAsync();
    if (file->readFileHandle || file->writeFileHandle)
    {
        *intoFile = file;
        return OSFE_NoError;
    }
    *intoFile = NULL;
    delete file;
    return OSFE_FileNotFound;
}

void OS_FileSubHandle(OSFile file, int offset, int length)
{
    AndroidFile *aFile = (AndroidFile *)file;
    OS_FileSetPosition(file, offset);
    aFile->subLength = length;
    aFile->subOffset += offset;
}

OSFileError OS_FileClose(OSFile file)
{
    // The OS wrapper's close, write, size, position, state and flush cast the handle at each use, as the original
    // does: their DWARF has no local for it (the line table's columns put each member access after a cast)
    if (!file)
        return OSFE_FileNotFound;
    if (((AndroidFile *)file)->fileAsync)
        ((AndroidFile *)file)->AsyncFlush();
    if (((AndroidFile *)file)->writeFileHandle)
        fclose(((AndroidFile *)file)->writeFileHandle);
    else if (((AndroidFile *)file)->readFileHandle)
        NvFClose(((AndroidFile *)file)->readFileHandle);
    delete (AndroidFile *)file;
    return OSFE_NoError;
}

OSFileError OS_FileRead(OSFile file, void *buffer, int numBytes)
{
#ifdef SAMP_BUILD
    if (!file)
        return OSFE_FileNotFound;
#endif
    AndroidFile *aFile = (AndroidFile *)file;
    if (numBytes == 0)
        return OSFE_NoError;
    if (aFile->fileAsync)
        return aFile->ReadAsync(buffer, numBytes);
    {
        int ret;
        if (aFile->subLength >= 0)
        {
            int pos = NvFTell(aFile->readFileHandle);
            int offset = pos - aFile->subOffset;
            if (offset + numBytes > aFile->subLength)
            {
                int readnum = aFile->subLength - offset;
                if (readnum > 0)
                    NvFRead(buffer, 1, readnum, aFile->readFileHandle);
                return OSFE_EndOfFile;
            }
        }
        if (aFile->readFileHandle)
            ret = NvFRead(buffer, 1, numBytes, aFile->readFileHandle);
        else
            ret = fread(buffer, 1, numBytes, aFile->writeFileHandle);
        if (ret == numBytes)
            return OSFE_NoError;
    }
    if (aFile->readFileHandle && NvFEOF(aFile->readFileHandle))
        return OSFE_EndOfFile;
    if (aFile->writeFileHandle && feof(aFile->writeFileHandle))
        return OSFE_EndOfFile;
    return OSFE_UnknownError;
}

OSFileError OS_FileWrite(OSFile file, const void *buffer, int numBytes)
{
#ifdef SAMP_BUILD
    if (!file || !((AndroidFile *)file)->writeFileHandle)
        return OSFE_FileNotFound;
#endif
    int ret = fwrite(buffer, 1, numBytes, ((AndroidFile *)file)->writeFileHandle);
    ((AndroidFile *)file)->justCreated = false;
    return ret == numBytes ? OSFE_NoError : OSFE_UnknownError;
}

OSFileError OS_FileDelete(OSFileDataArea area, const char *filename)
{
    bool ret = AND_FileDelete(filename);
    return OSFE_NoError;  // whatever ret says
}

int OS_FileSize(OSFile file)
{
#ifdef SAMP_BUILD
    if (!file)
        return -1;
#endif
    if (((AndroidFile *)file)->writeFileHandle)
    {
        if (((AndroidFile *)file)->justCreated)
            return 0;
        int curPos = ftell(((AndroidFile *)file)->writeFileHandle);
        fseek(((AndroidFile *)file)->writeFileHandle, 0, SEEK_END);
        int size = ftell(((AndroidFile *)file)->writeFileHandle);
        fseek(((AndroidFile *)file)->writeFileHandle, curPos, SEEK_SET);
        return size;
    }
    else if (((AndroidFile *)file)->readFileHandle)
    {
        if (((AndroidFile *)file)->fileAsync)
            return ((AndroidFile *)file)->SizeAsync();
        AndroidFile *tFile = (AndroidFile *)file;
        if (tFile->subLength >= 0)
            return tFile->subLength;
        return NvFSize(tFile->readFileHandle);
    }
    return -1;
}

OSFileError OS_FileSetPosition(OSFile file, int position)
{
#ifdef SAMP_BUILD
    if (!file)
        return OSFE_FileNotFound;
#endif
    if (((AndroidFile *)file)->writeFileHandle)
    {
        if (!fseek(((AndroidFile *)file)->writeFileHandle, position, SEEK_SET))
            return OSFE_NoError;
    }
    else if (((AndroidFile *)file)->readFileHandle)
    {
        if (((AndroidFile *)file)->fileAsync)
            return ((AndroidFile *)file)->SetPositionAsync(position);
        AndroidFile *tFile = (AndroidFile *)file;
        if (tFile->subLength >= 0)
            return NvFSeek(tFile->readFileHandle, tFile->subOffset + position, SEEK_SET) == 0 ? OSFE_NoError
                                                                                              : OSFE_UnknownError;
        if (!NvFSeek(tFile->readFileHandle, position, SEEK_SET))
            return OSFE_NoError;
    }
    return OSFE_UnknownError;
}

int OS_FileGetPosition(OSFile file)
{
#ifdef SAMP_BUILD
    if (!file)
        return 0;
#endif
    if (((AndroidFile *)file)->writeFileHandle)
        return ftell(((AndroidFile *)file)->writeFileHandle);
    else
    {
        int pos = NvFTell(((AndroidFile *)file)->readFileHandle);
        AndroidFile *tFile = (AndroidFile *)file;
        if (tFile->subLength >= 0)
            pos -= tFile->subOffset;
        return pos;
    }
}

OSFileError OS_FileGetState(OSFile file)
{
    if (!((AndroidFile *)file)->fileAsync)
        return OSFE_NoError;
    return ((AndroidFile *)file)->AsyncState();
}

OSFileError OS_FileFlush(OSFile file)
{
    if (((AndroidFile *)file)->fileAsync)
        return ((AndroidFile *)file)->AsyncFlush();
    return OSFE_NoError;
}

OSFileError OS_FileRename(OSFileDataArea area, const char *oldFilename, const char *newFilename, bool overWrite)
{
    bool ret = AND_FileRename(oldFilename, newFilename, overWrite);
    return ret ? OSFE_NoError : OSFE_UnknownError;
}

void OS_FileSetNoBackup(const char *filename)
{
}

OSDate OS_FileGetDate(OSFileDataArea area, const char *filename)
{
    // strSize and basepathLen are the DWARF's, unused (their strlen calls merge with the malloc's: an int sum passed to
    // malloc would be sign-extended on arm64, where the original adds the size_t lengths)
    int strSize = strlen(filename) + strlen(BasePath);
    int basepathLen = strlen(BasePath);
    char *newPath = (char *)malloc(strlen(filename) + strlen(BasePath) + strlen(StorageRootBuffer) + AND_PATH_SLACK);
    if (area == OSFDA_User)
    {
        sprintf(newPath, "%s/%s", StorageRootBuffer, BasePath);
        strcat(newPath, filename);
    }
    else
    {
        strcpy(newPath, BasePath);
        strcat(newPath, filename);
    }
    // one stat call (631) and the free's test on the next line (632:26: "free" after the if's condition)
    struct stat attrib;
    int err = stat(newPath, &attrib);
    if (area == OSFDA_User)
        free(newPath);  // original bug: the other areas' newPath leaks
    if (err == 0)
        return attrib.st_mtime;
    return 0;
}

bool OS_FileCreateDirectory(OSFileDataArea area, const char *filepath)
{
    return false;
}

// The names of the files in the user storage directory, but for hidden ones and fs_*: a NULL-terminated array of up to
// 256 (unchecked) and the names after it, in one malloc'd block of 64 KB plus the array
const char **OS_FileListUserFiles()
{
    char newPath[512];
    sprintf(newPath, "%s/%s", StorageRootBuffer, BasePath);
    DIR *dir = opendir(newPath);
    const char **ret = (const char **)malloc(AND_DIR_MAX_ENTRIES * sizeof(char *) + AND_DIR_NAMES_SIZE);
    memset(ret, 0, AND_DIR_MAX_ENTRIES * sizeof(char *));
    char *retBuffer = (char *)(ret + AND_DIR_MAX_ENTRIES);
    int found = 0;
    if (dir)
    {
        struct dirent *dp;
        while ((dp = readdir(dir)))
        {
            if (dp->d_name[0] != '.' && strncmp(dp->d_name, "fs_", 3))
            {
                strcpy(retBuffer, dp->d_name);
                ret[found] = retBuffer;
                retBuffer += strlen(retBuffer) + 1;
                found++;
            }
        }
        closedir(dir);
    }
    return ret;
}
