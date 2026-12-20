#pragma once

#include <stdint.h>
#include <string>
#include <vector>

// Cross-platform Aurora / OMP CEF UDP+KCP+X25519 transport + VFS downloader
// + local HTTP/JS bridge (http://127.0.0.1:<port>/__cef_host.html).
// Works identically for Windows WebView2, Android WebView, and iOS WKWebView.

namespace OmpCefHandshake {

using ReadyCallback = void (*)(const char *hostUrl);

void SetReadyCallback(ReadyCallback cb);
void Start(const char *host, uint16_t gamePort, int32_t playerId);
void Stop();
bool IsConnected();
bool IsResourcesReady();
bool HasFocusedBrowser();
uint16_t GetHttpPort();
std::string GetLocalHostUrl();

// Forward a keyboard event (Windows VK code) if enabled via EnableKey / SetKeyCapture.
// Returns true if the key was consumed by CEF.
bool OnKeyEvent(int32_t vkCode, int32_t scancode, bool isDown, int32_t modifiers);

// Lookup a decrypted file in the in-memory VFS.
bool LookupVfs(const std::string &resource, const std::string &internalPath, std::vector<uint8_t> &out);

// Send a client->server CEF event over encrypted KCP.
void SendClientEventJson(int32_t browserId, const std::string &eventName, const std::string &argsJson);

} // namespace OmpCefHandshake
