#pragma once

#ifdef _WIN32
#include <windows.h>
#include <stdint.h>

// True CEF Off-Screen Rendering (OSR) backend via CEF's pure-C API loaded
// dynamically from <exeDir>/cef/libcef.dll. Renders CEF directly into gtasa.exe's
// RenderWare RwIm2D pass (inside ANGLE's D3D11 IDXGISwapChain), so NVIDIA ShadowPlay
// (Alt+F9 / Alt+F10) and OBS Game Capture record the 3D world + ImGui + CEF HUD
// together even on Optimus laptops without Desktop Capture.
namespace CefOsrWin {

// Returns true if <exeDir>/cef/libcef.dll + cef_helper.exe loaded and initialized CEF OSR.
// Returns false if CEF runtime is not installed (caller may fall back to CefWebView2Win).
bool Init(HWND parentHwnd, int width, int height);
bool IsActive();

void Tick();
void Resize(int width, int height);
void ToggleVisible();
bool IsInteractive(); // true when CEF has input focus and should consume mouse/keyboard

// Render CEF quad inside RenderWare's 2D pass (called from SampHook_OnRenderCef2D).
void RenderRW(int screenW, int screenH);

// Forward SDL mouse / wheel / keyboard / UTF-8 text input when interactive.
void OnMouseMove(int x, int y, uint32_t cefMods);
void OnMouseButton(int x, int y, int button /*0=L,1=R,2=M*/, bool down, uint32_t cefMods, int clickCount = 1);
void OnMouseWheel(int x, int y, int deltaX, int deltaY, uint32_t cefMods);
void OnKeyEvent(int vkCode, int scanCode, bool down, uint32_t cefMods);
void OnTextInput(const char *utf8);
void OnWindowFocusChanged(bool focused);

void Shutdown();

} // namespace CefOsrWin
#endif
