// The OpenGL ES 2 file system: RenderWare's file functions over the OS wrapper's (included by bafsys.cpp).
#pragma once

#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include "../../../../OSWrapper/OS_BASE/OS/OSFile.h"
#include "../../os/mbr/ostypes.h"

static OSFileError lastError;

static void *rwES2fopen(const RwChar *name, const RwChar *access)
{
    OSFile file;
    OSFileError ret;

    ret = OS_FileOpen(OSFDA_Storage, &file, name, strstr(access, "w") ? OSFAT_Write : OSFAT_Read);
    if (ret != OSFE_NoError)
    {
        return NULL;
    }

    return file;
}

int _rwES2fclose(void *fptr)
{
    OSFileError ret = OS_FileClose(fptr);

    return ret != OSFE_NoError;
}

size_t _rwES2fread(void *addr, size_t size, size_t count, void *fptr)
{
    lastError = OS_FileRead(fptr, addr, size * count);
    if (lastError != OSFE_NoError)
    {
        return 0;
    }

    return count;
}

size_t _rwES2fwrite(const void *addr, size_t size, size_t count, void *fptr)
{
    OSFileError ret = OS_FileWrite(fptr, addr, size * count);

    if (ret != OSFE_NoError)
    {
        return 0;
    }

    return count;
}

RwChar *_rwES2fgets(RwChar *buffer, int maxLen, void *fptr)
{
    RwChar charRead;
    int numRead = 0;

    while (numRead < maxLen - 1)
    {
        if (!_rwES2fread(&buffer[numRead], 1, 1, fptr))
        {
            break;
        }

        charRead = buffer[numRead];
        numRead++;

        if (charRead != '\r')
        {
            if (charRead == '\n')
            {
                break;
            }
        }
        else
        {
            numRead--;
        }
    }

    if (numRead > 0)
    {
        buffer[numRead] = '\0';
        return buffer;
    }

    return NULL;
}

int _rwES2fputs(const RwChar *buffer, void *fptr)
{
    return 0;
}

int _rwES2feof(void *fptr)
{
    return lastError == OSFE_EndOfFile;
}

int _rwES2fseek(void *fptr, long int offset, int origin)
{
    RwUInt32 moveOrigin = 0;

    // original bug: SEEK_END seeks from the start, as SEEK_SET does
    if (origin == SEEK_CUR)
    {
        moveOrigin = OS_FileGetPosition(fptr);
    }

    lastError = OS_FileSetPosition(fptr, moveOrigin + offset);
    if (lastError != OSFE_NoError)
    {
        return -1;
    }

    return 0;
}

int _rwES2ftell(void *fptr)
{
    return OS_FileGetPosition(fptr);
}

int _rwES2fflush(void *fptr)
{
    return 0;
}
