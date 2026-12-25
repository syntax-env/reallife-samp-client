// Minimal pure-C CEF subprocess executable (renderer / gpu-process / utility).
// Lives in <exeDir>/cef/cef_helper.exe alongside libcef.dll so Chromium subprocesses
// load quickly without initializing SDL2, OpenAL, or GTA:SA static constructors.
#include <windows.h>
#include <stdio.h>

#include "include/cef_api_hash.h"
#include "include/capi/cef_app_capi.h"

extern "C" {
__declspec(dllexport) unsigned long NvOptimusEnablement = 0x00000001;
__declspec(dllexport) int AmdPowerXpressRequestHighPerformance = 1;
}

using CefApiHashFn = const char *(*)(int version, int entry);
using CefExecuteProcessFn = int (*)(const cef_main_args_t *args, cef_app_t *app, void *sandbox_info);

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE, LPSTR, int) {
    wchar_t exePath[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, exePath, MAX_PATH);
    wchar_t *slash = wcsrchr(exePath, L'\\');
    if (slash) *(slash + 1) = L'\0';

    wchar_t dllPath[MAX_PATH] = {};
    _snwprintf(dllPath, MAX_PATH - 1, L"%slibcef.dll", exePath);

    HMODULE hCef = LoadLibraryExW(dllPath, nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
    if (!hCef) {
        return -1;
    }

    auto fnHash = (CefApiHashFn)GetProcAddress(hCef, "cef_api_hash");
    auto fnExec = (CefExecuteProcessFn)GetProcAddress(hCef, "cef_execute_process");
    if (!fnHash || !fnExec) {
        return -1;
    }

    fnHash(CEF_API_VERSION, 0);

    cef_main_args_t args{};
    args.instance = hInstance;
    return fnExec(&args, nullptr, nullptr);
}
