// Native Windows counterpart of Code/Android/OSWrapperInt.cpp.
// Reuses the POSIX OSWrapper files (compiled under MinGW-w64 winpthreads)
// and swaps the Android JNI/EGL/Touch layer for SDL.cpp (SDL2 + ANGLE GLES2).
#include <time.h>
static inline struct tm *gtasa_localtime_r(const time_t *t, struct tm *out)
{
    return localtime_s(out, t) == 0 ? out : NULL;
}
#define localtime_r gtasa_localtime_r

#include "../../../src/OSWrapper/OS_AND/ANDDebug.cpp"
#include "../../../src/OSWrapper/OS_AND/ANDFile.cpp"
#include "../../../src/OSWrapper/OS_AND/ANDGamepad.cpp"
#include "../../../src/OSWrapper/OS_AND/ANDLanguage.cpp"
#include "../../../src/OSWrapper/OS_AND/ANDMain.cpp"
#include "../../../src/OSWrapper/OS_AND/ANDMovie.cpp"
#include "../../../src/OSWrapper/OS_AND/ANDSystem.cpp"
#include "../../../src/OSWrapper/OS_AND/ANDThread.cpp"
#include "../../../src/OSWrapper/OS_AND/ANDTiming.cpp"
#include "../../../src/OSWrapper/OS_BASE/LIB/LIBZipFile.cpp"
#include "../../../src/OSWrapper/OS_BASE/LIB/LIBInput.cpp"
#include "../../../src/OSWrapper/OS_BASE/LIB/LIBStringUtils.cpp"
#include "../../../src/OSWrapper/OS_AND/BUILD/jnilibs/nv_file/nv_file.cpp"
#include "SDL.cpp"
