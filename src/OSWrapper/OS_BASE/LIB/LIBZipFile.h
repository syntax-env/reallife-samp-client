// Partial: declarations are added as decompiled units need them.
#pragma once

#include "LIBArray.h"
#include "../OS/OSFile.h"

class ZIPFile
{
public:
    struct ZipEntry
    {
        unsigned int offset;
        unsigned int length;
        char *filename;
    };

private:
    OSArray<ZIPFile::ZipEntry> entries;
    char filename[260];
    static OSArray<ZIPFile *> storageFiles;

public:
    char *pooledName;

private:
    void SortEntries();
    static int EntryCompare(const void *e1, const void *e2);

public:
    ZIPFile();
    ~ZIPFile();
    const char *GetFilename() { return filename; }
    unsigned int GetEntryLength(unsigned int index) { return entries[index].length; }
    unsigned int GetEntryOffset(unsigned int index) { return entries[index].offset; }
    bool Initialize(const char *withFilename);
    virtual int Find(const char *filename);
    OSFile Open(int index, OSFileAccessType access, unsigned int *size);
    void ReadExisting(OSFile withHandle, int index, void *intoData, unsigned int size);
    static int FindFromStorage(const char *filename, ZIPFile **inZip);
    static OSFile OpenFromStorage(const char *filename, OSFileAccessType access);

    // free functions of LIBZipFile.cpp that use its private members (unconfirmed: how the original granted access)
    friend bool ZIP_AddStorage(ZIPFile *toAdd);
};

// defined in LIBZipFile.cpp; that this header declares it is unconfirmed
ZIPFile *ZIP_FileCreate(const char *path);
bool ZIP_AddStorage(ZIPFile *toAdd);
