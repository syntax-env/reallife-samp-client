#pragma once

#include <stdint.h>

// Platform-independent Khmer Pause Menu & 4-Tab Settings UI
// (Windows PC, Android, iOS) rendered via pure RenderWare RwIm2D Dear ImGui.

namespace SampPauseMenu {

bool IsOpen();
void Open();
void Close();
void Toggle();

// Returns true if the pause menu consumed the key event.
bool OnKeyEvent(int sampKey, bool pressed);

// Live keybind capture (PC keyboard + mouse buttons/wheel)
bool IsWaitingForKeybind();
bool OnRawOSKey(int osKey, bool pressed);
bool OnRawMouseBind(int mouseBtn);

// Render inside SampOverlay::Render() (between ImGui::NewFrame and ImGui::Render).
void Render(float screenW, float screenH, const char *serverName, uint16_t localPlayerId);

} // namespace SampPauseMenu
