// Native iOS counterpart of Code/Android/OSWrapperInt.cpp.
// Reuses the POSIX OSWrapper files + ANDPointing.cpp (native 2-finger touch + SampHook_OnTouchEvent)
// and swaps the Android JNI/EGL layer for IOSBridge.cpp + IOSApp.mm (UIKit + EAGL + WKWebView).

#include "../../../src/OSWrapper/OS_AND/ANDDebug.cpp"
#include "../../../src/OSWrapper/OS_AND/ANDFile.cpp"
#include "../../../src/OSWrapper/OS_AND/ANDGamepad.cpp"
#include "../../../src/OSWrapper/OS_AND/ANDLanguage.cpp"
#include "../../../src/OSWrapper/OS_AND/ANDMain.cpp"
#include "../../../src/OSWrapper/OS_AND/ANDMovie.cpp"
#include "../../../src/OSWrapper/OS_AND/ANDPointing.cpp"
#include "../../../src/OSWrapper/OS_AND/ANDSystem.cpp"
#include "../../../src/OSWrapper/OS_AND/ANDThread.cpp"
#include "../../../src/OSWrapper/OS_AND/ANDTiming.cpp"
#include "../../../src/OSWrapper/OS_BASE/LIB/LIBZipFile.cpp"
#include "../../../src/OSWrapper/OS_BASE/LIB/LIBInput.cpp"
#include "../../../src/OSWrapper/OS_BASE/LIB/LIBStringUtils.cpp"
#include "../../../src/OSWrapper/OS_AND/BUILD/jnilibs/nv_file/nv_file.cpp"
#include "IOSBridge.cpp"
