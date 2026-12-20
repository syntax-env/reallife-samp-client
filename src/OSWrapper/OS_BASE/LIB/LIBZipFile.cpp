// OSWrapper/OS_BASE/LIB/LIBZipFile.cpp: part of the Code/Android/OSWrapperInt.cpp unity build (see its first comment).
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include "OSWrapper/OS_BASE/LIB/LIBZipFile.h"
#include "OSWrapper/OS_BASE/OS/OSFile.h"
#include "OSWrapper/OS_BASE/OS/OSMutex.h"
#include "OSWrapper/OS_BASE/OS/OSThread.h"
#include "OSWrapper/OS_BASE/OS/OSTime.h"
#include <stdio.h>

// names ours, not the original's (unconfirmed)
// The zip signatures: a local file header ("PK\3\4") and a data descriptor ("PK\7\8")
#define ZIP_LOCAL_HEADER_SIG 0x04034b50
#define ZIP_DATA_DESCRIPTOR_SIG 0x08074b50
// An index file smaller than this is read into memory whole
#define ZIP_INDEX_MEMORY_MAX 0x200000
// ZIPFile::Open's tries at opening the archive, and the wait between them (ms)
#define ZIP_OPEN_ATTEMPTS 20
#define ZIP_OPEN_RETRY_MS 30

bool UseAssetFile;

inline ZIPFile::ZIPFile()
{
    filename[0] = 0;
    pooledName = NULL;
}

class APKFile : public ZIPFile
{
public:
    // An APK keeps the game's files under assets/; a file not found is looked for again with .mp3 added
    virtual int Find(const char *filename)
    {
        char newFile[260];
        strcpy(newFile, "assets/");
        strcat(newFile, filename);
        int result = ZIPFile::Find(newFile);
        if (result == -1)
        {
            strcat(newFile, ".mp3");
            result = ZIPFile::Find(newFile);
        }
        return result;
    }
};

int ZIPFile::EntryCompare(const void *e1, const void *e2)
{
    ZipEntry *z1 = (ZipEntry *)e1;
    ZipEntry *z2 = (ZipEntry *)e2;
    return strcasecmp(z1->filename, z2->filename);
}

void ZIPFile::SortEntries()
{
    bool notSorted = false;
    for (unsigned int i = 1; i < entries.n(); i++)
    {
        if (EntryCompare(&entries[i - 1], &entries[i]) > 0)
        {
            notSorted = true;
            break;
        }
    }
    if (notSorted)
        qsort(&entries[0], entries.n(), sizeof(ZipEntry), EntryCompare);
}

ZIPFile::~ZIPFile()
{
    if (pooledName)
    {
        free(pooledName);
        pooledName = NULL;
    }
    else
    {
        for (unsigned int i = 0; i < entries.n(); i++)
            free(entries[i].filename);
    }
}

// The header loop follows the line table: the seek and the signature read at the top of the loop (lines 173-176,
// headerSig in the loop's block), and buffPos advanced in steps ("buffPos += 6" at line 180, column 11 is its
// "+="). With the read repeated at the bottom, a DBG_VALUE of buffPos landed between "if (filenamelen)"'s compare
// and branch, which kept ARMConstantIslands from folding them into a cbz.
// Lists the archive's entries: from <archive>.idx when there is one (an entry count, then for each entry its offset,
// length, a 16-bit name length and the name; read whole when under 2 MB), else by walking the zip's local file
// headers. An entry is the stored data's offset and length: nothing is decompressed. original bug: zipFile is never
// closed
bool ZIPFile::Initialize(const char *withFilename)
{
    OSFile zipFile;
    OSFileError err = OS_FileOpen(OSFDA_Storage, &zipFile, withFilename, OSFAT_Read);
    if (err != OSFE_NoError)
        return false;
    strcpy(filename, withFilename);
    {
        char indexFilename[512];
        snprintf(indexFilename, sizeof(indexFilename), "%s.idx", filename);
        OSFile indexFile;
        err = OS_FileOpen(OSFDA_Storage, &indexFile, indexFilename, OSFAT_Read);
        bool readIntoMemory = true;
        if (err == OSFE_NoError)
        {
            int fileSize = OS_FileSize(indexFile);
            int startReadTime = OS_TimeMS();
            if (readIntoMemory && fileSize < ZIP_INDEX_MEMORY_MAX)
            {
                char *indexMemory = (char *)malloc(fileSize);
                OS_FileRead(indexFile, indexMemory, fileSize);
                OS_FileClose(indexFile);
                char *indexPtr = indexMemory;
                int numEntries = *(int *)indexPtr;
                indexPtr += 4;
                entries.Reserve(numEntries);
                entries.AddUninit(numEntries);
                unsigned int totalSize = fileSize - numEntries * 9;
                pooledName = (char *)malloc(totalSize);
                char *curNamePos = pooledName;
                for (int i = 0; i < numEntries; i++)
                {
                    entries[i].offset = *(unsigned int *)indexPtr;
                    entries[i].length = *(unsigned int *)(indexPtr + 4);
                    unsigned short strLen = 0;
                    memcpy(&strLen, indexPtr + 8, 2);
                    indexPtr += 10;
                    entries[i].filename = curNamePos;
                    memcpy(entries[i].filename, indexPtr, strLen);
                    indexPtr += strLen;
                    entries[i].filename[strLen] = 0;
                    curNamePos += strLen + 1;
                }
                free(indexMemory);
            }
            else
            {
                int numEntries;
                OS_FileRead(indexFile, &numEntries, 4);
                entries.Reserve(numEntries);
                entries.AddUninit(numEntries);
                unsigned int totalSize = OS_FileSize(indexFile) - numEntries * 9;
                pooledName = (char *)malloc(totalSize);
                char *curNamePos = pooledName;
                for (int i = 0; i < numEntries; i++)
                {
                    OS_FileRead(indexFile, &entries[i].offset, 4);
                    OS_FileRead(indexFile, &entries[i].length, 4);
                    unsigned short strLen = 0;
                    OS_FileRead(indexFile, &strLen, 2);
                    entries[i].filename = curNamePos;
                    OS_FileRead(indexFile, entries[i].filename, strLen);
                    entries[i].filename[strLen] = 0;
                    curNamePos += strLen + 1;
                }
                OS_FileClose(indexFile);
            }
            return true;
        }
    }
    unsigned int buffPos = 0;
    while (true)
    {
        OS_FileSetPosition(zipFile, buffPos);
        unsigned int headerSig;
        OS_FileRead(zipFile, &headerSig, 4);
        if (headerSig != ZIP_LOCAL_HEADER_SIG)
            break;
        buffPos += 6;
        OS_FileSetPosition(zipFile, buffPos);
        short bitFlag;
        OS_FileRead(zipFile, &bitFlag, 2);
        buffPos += 12;
        OS_FileSetPosition(zipFile, buffPos);
        short filenamelen;
        short extralen;
        unsigned int compSize;
        unsigned int uncompSize;
        OS_FileRead(zipFile, &compSize, 4);
        OS_FileRead(zipFile, &uncompSize, 4);
        OS_FileRead(zipFile, &filenamelen, 2);
        OS_FileRead(zipFile, &extralen, 2);
        char filename[128];
        if (filenamelen)
            OS_FileRead(zipFile, filename, filenamelen);
        filename[filenamelen] = 0;
        buffPos += 12 + filenamelen + extralen;
        if (filenamelen && filename[filenamelen - 1] != '/' && filename[filenamelen - 1] != '\\')
        {
            ZipEntry newEntry;
            newEntry.offset = buffPos;
            newEntry.length = compSize;
            newEntry.filename = strdup(filename);
            entries.Add(newEntry);
        }
        buffPos += compSize;
        // A data descriptor follows the data (bit 3), with or without its "PK\7\8" signature
        if (bitFlag & 8)
        {
            OS_FileSetPosition(zipFile, buffPos);
            OS_FileRead(zipFile, &headerSig, 4);
            if (headerSig == ZIP_DATA_DESCRIPTOR_SIG)
                buffPos += 4;
            buffPos += 12;
        }
    }
    entries.Shrink();
    SortEntries();
    return true;
}

int ZIPFile::Find(const char *filename)
{
    char normalizedFile[128];
    if (filename[0] == '.' && (filename[1] == '\\' || filename[1] == '/'))
        filename += 2;
    unsigned int length = strlen(filename);
    for (unsigned int i = 0; i <= length; i++)
        normalizedFile[i] = filename[i] == '\\' ? '/' : filename[i];
    while (length && normalizedFile[length - 1] == ' ')
    {
        normalizedFile[length - 1] = 0;
        length--;
    }
    int lower = 0;
    int upper = entries.n() - 1;
    while (lower <= upper)
    {
        int mid = lower + (upper - lower) / 2;
        int result = strcasecmp(normalizedFile, entries[mid].filename);
        if (result > 0)
            lower = mid + 1;
        else if (result < 0)
            upper = mid - 1;
        else
            return mid;
    }
    return -1;
}

// Opens the archive again as a window onto the entry (OS_FileSubHandle), trying 20 times, 30 ms apart. original bug:
// when every try fails, subFile is NULL and OS_FileSubHandle dereferences it
OSFile ZIPFile::Open(int index, OSFileAccessType access, unsigned int *size)
{
    int attempts = ZIP_OPEN_ATTEMPTS;
    OSFile subFile;
    OSFileError err;
    while (true)
    {
        err = OS_FileOpen(OSFDA_Storage, &subFile, filename, access);
        if (err == OSFE_NoError)
            break;
        OS_ThreadSleep(ZIP_OPEN_RETRY_MS);
        if (--attempts <= 0)
            break;
    }
    OS_FileSubHandle(subFile, entries[index].offset, entries[index].length);
    if (size)
        *size = entries[index].length;
    return subFile;
}

void ZIPFile::ReadExisting(OSFile withHandle, int index, void *intoData, unsigned int size)
{
    OS_FileSetPosition(withHandle, entries[index].offset);
    OS_FileRead(withHandle, intoData, entries[index].length);
}

ZIPFile *ZIP_FileCreate(const char *path)
{
    ZIPFile *newFile;
    if (strstr(path, ".apk"))
        newFile = new APKFile();
    else
        newFile = new ZIPFile();
    if (!newFile->Initialize(path))
    {
        delete newFile;
        return NULL;
    }
    return newFile;
}

// Defined here, not at the top: arm64's function order (its .eh_frame) puts ~OSArray<ZIPFile *>, which this
// definition's atexit registration first references, after ZIP_FileCreate. .bss keeps UseAssetFile, storageFiles,
// storageMutex either way.
OSArray<ZIPFile *> ZIPFile::storageFiles;

OSMutex storageMutex;

void LockStorage()
{
    if (!storageMutex)
        storageMutex = OS_MutexCreate("StorageMutex");
    OS_MutexObtain(storageMutex);
}

void UnlockStorage()
{
    OS_MutexRelease(storageMutex);
}

bool ZIP_AddStorage(ZIPFile *toAdd)
{
    LockStorage();
    bool found = false;
    for (unsigned int i = 0; i < ZIPFile::storageFiles.n(); i++)
    {
        if (!strcasecmp(ZIPFile::storageFiles[i]->filename, toAdd->filename))
        {
            found = true;
            break;
        }
    }
    if (!found)
        ZIPFile::storageFiles.Add(toAdd);
    UnlockStorage();
    return !found;
}

int ZIPFile::FindFromStorage(const char *filename, ZIPFile **inZip)
{
    LockStorage();
    for (unsigned int i = 0; i < storageFiles.n(); i++)
    {
        int index = storageFiles[i]->Find(filename);
        if (index != -1)
        {
            *inZip = storageFiles[i];
            UnlockStorage();
            return index;
        }
    }
    UnlockStorage();
    *inZip = NULL;
    return -1;
}

OSFile ZIPFile::OpenFromStorage(const char *filename, OSFileAccessType access)
{
    ZIPFile *zip;
    int index = FindFromStorage(filename, &zip);
    if (index == -1)
        return NULL;
    return zip->Open(index, access, NULL);
}

OSFileError ZIP_FileSet(const char *zipfilename)
{
    ZIPFile *zip = ZIP_FileCreate(zipfilename);
    if (!zip)
        return OSFE_FileNotFound;
    if (!ZIP_AddStorage(zip))
    {
        delete zip;
        return OSFE_FileNotFound;
    }
    return OSFE_NoError;
}
