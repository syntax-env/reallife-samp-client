// OSWrapper/OS_AND/ANDMovie.cpp: part of the Code/Android/OSWrapperInt.cpp unity build (see its first comment).
#include "OSWrapper/OS_AND/BUILD/jnilibs/war_media/war_media.h"
#include "OSWrapper/OS_BASE/LIB/LIBZipFile.h"

int currentLoops;

void OS_MoviePlay(const char *MovieName, bool skippable, bool loop, float volume)
{
    ZIPFile *zipFile = NULL;
    int zipIndex = ZIPFile::FindFromStorage(MovieName, &zipFile);
    if (zipIndex != -1)
    {
        unsigned int offset = zipFile->GetEntryOffset(zipIndex);
        unsigned int length = zipFile->GetEntryLength(zipIndex);
        AND_PlayMovie(zipFile->GetFilename(), skippable, loop, offset, length, volume);
    }
    else
        AND_PlayMovie(MovieName, skippable, loop, volume);
    currentLoops = loop;
}

void OS_MoviePlayinWindow(const char *MovieName, int x, int y, int width, int height, bool skippable, bool loop,
                          float volume)
{
    ZIPFile *zipFile = NULL;
    int zipIndex = ZIPFile::FindFromStorage(MovieName, &zipFile);
    if (zipIndex != -1)
    {
        unsigned int offset = zipFile->GetEntryOffset(zipIndex);
        unsigned int length = zipFile->GetEntryLength(zipIndex);
        AND_MoviePlayInWindow(zipFile->GetFilename(), x, y, width, height, skippable, loop, offset, length, volume);
    }
    else
        AND_MoviePlayInWindow(MovieName, x, y, width, height, skippable, loop, 0, 0, volume);
    currentLoops = loop;
}

void OS_MovieSetSkippable(bool newSkippable)
{
    AND_MovieIsSkippable(newSkippable);
}

void OS_MovieStop()
{
    AND_StopMovie();
}

int OS_MovieIsPlaying(int *isLooping)
{
    if (isLooping)
        *isLooping = currentLoops;
    return AND_IsMoviePlaying();
}

void OS_MovieSetText(const char *text, bool DisplayNow, bool isSubtitle)
{
    AND_MovieSetText(text, DisplayNow, isSubtitle);
}

void OS_MovieClearText(bool isSubtitle)
{
    AND_MovieClearText(isSubtitle);
}

void OS_MovieDisplayText(bool disp)
{
    AND_MovieDisplayText(disp);
}

void OS_MovieTextScale(int textScale)
{
    AND_MovieTextScale(textScale);
}
