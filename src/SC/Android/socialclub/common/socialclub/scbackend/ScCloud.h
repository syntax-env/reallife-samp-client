// Partial: declarations are added as decompiled units need them.
#pragma once

typedef struct
{
    bool IsModified;
    char Path[128];
    char Date[64];
} cloudMod;

// C, defined in the Social Club library (no DWARF); their declarations here and their exact types are unconfirmed
extern "C" void *cloudGetBufferPtr();
extern "C" int cloudGetBufferLen();
extern "C" void cloudGetFree();
extern "C" bool cloudIsBusy();
extern "C" bool cloudStartDownload(const char *pszFilename);
extern "C" void cloudStartUpload(const char *pszFilename, const char *pszContentType, const char *pData, int nBytes);
extern "C" void cloudStartCheckMod(const char *pszFilename);
extern "C" cloudMod *cloudModFind(const char *pszFilename);
extern "C" void cloudModReset(const char *pszFilename);
extern "C" void cloudModAddWatch(const char *pszFilename);
extern "C" void scmainUpdate();
