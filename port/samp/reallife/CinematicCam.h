#pragma once

#include <stdint.h>

// Native 60-144 FPS Cinematic Camera & Photo Studio Engine (Windows, Android, iOS)
// Driven by Sky Blue Dark Glass CEF Director UI (/cam, /photo) via Aurora CEF events.
namespace CinematicCam {

enum class Mode : int {
    FreeFly = 0,
    Orbit = 1,
    Track = 2,
};

struct Keyframe {
    float x = 0.0f, y = 0.0f, z = 0.0f;
    float yaw = 0.0f;
    float pitch = 0.0f;
    float fov = 68.0f;
    float roll = 0.0f;
};

void Enter(float maxRadius, bool isAdmin);
void Exit();
bool IsActive();
bool IsCleanHideEnabled();
bool IsFlyControlActive();

// Handle CEF commands ("mode", "fov", "roll", "speed", "smooth", "orbitSpeed", "orbitRadius",
// "orbitHeight", "fly", "hideUi", "addKey", "clearKeys", "playRail", "stopRail", "loop",
// "duration", "preset", "reset")
void HandleCefCommand(const char *cmd, float fVal, int iVal);

// Called per frame from SampClient::Update (60-144 FPS smooth interpolation)
void Update(float dt);

// Called from platform mouse/key/wheel hooks when CinematicCam::IsFlyControlActive() is true
void OnMouseDelta(float dx, float dy);
void OnMouseWheel(float deltaY);
void OnRawKey(int vkCode, bool down);

// Reset on disconnect
void Reset();

} // namespace CinematicCam
