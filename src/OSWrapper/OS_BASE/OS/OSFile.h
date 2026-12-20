// Partial: declarations are added as decompiled units need them.
#pragma once

typedef void *OSFile;

typedef enum
{
    OSFAT_Read,
    OSFAT_Write,
    OSFAT_ReadWrite,
    OSFAT_ReadAsync,
    OSFAT_MAX,
} OSFileAccessType;

typedef enum
{
    OSFDA_Storage,
    OSFDA_User,
    OSFDA_MAX,
} OSFileDataArea;

typedef enum
{
    OSFE_NoError,
    OSFE_FileNotFound,
    OSFE_EndOfFile,
    OSFE_UnknownError,
    OSFE_IOPending,
    OSFE_IOStillInProgress,
    OSFE_MAX,
} OSFileError;

typedef enum
{
    OSFA_Application,
    OSFA_DataMain,
    OSFA_DataPatch,
} OSFileArchive;

typedef long long OSDate;

// defined in OS_AND/ANDFile.cpp
OSFileError OS_FileOpen(OSFileDataArea area, OSFile *intoFile, const char *filename, OSFileAccessType access);
OSFileError OS_FileClose(OSFile file);
OSFileError OS_FileDelete(OSFileDataArea area, const char *filename);
OSFileError OS_FileRead(OSFile file, void *buffer, int numBytes);
int OS_FileSize(OSFile file);
OSFileError OS_FileSetPosition(OSFile file, int position);
int OS_FileGetPosition(OSFile file);
OSFileError OS_FileWrite(OSFile file, const void *buffer, int numBytes);
void OS_FileSetAsyncReadMultiple(int val);
void OS_SetFilePathOffset(const char *offset);
char *OS_FileGetArchiveName(OSFileArchive type);
bool OS_FileFromApk(OSFile *intoFile);
void OS_FileSubHandle(OSFile file, int offset, int length);
OSFileError OS_FileGetState(OSFile file);
OSFileError OS_FileFlush(OSFile file);
OSFileError OS_FileRename(OSFileDataArea area, const char *oldFilename, const char *newFilename, bool overWrite);
void OS_FileSetNoBackup(const char *filename);
OSDate OS_FileGetDate(OSFileDataArea area, const char *filename);
bool OS_FileCreateDirectory(OSFileDataArea area, const char *filepath);
const char **OS_FileListUserFiles();
