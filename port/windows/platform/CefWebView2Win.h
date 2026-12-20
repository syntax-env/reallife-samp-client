#pragma once

#ifdef _WIN32
#include <windows.h>

namespace CefWebView2Win {

void Init(HWND parentHwnd);
void Tick();
void Resize(int width, int height);
void ToggleVisible();
bool IsVisible();
void Shutdown();

} // namespace CefWebView2Win
#endif
