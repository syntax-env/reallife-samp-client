#pragma once

namespace samp {

// Starts streaming an HTTP MP3/Icecast audio URL via mpg123 + OpenAL.
// If usePos is true, volume attenuates linearly from (x, y, z) out to radius.
void PlayAudioStream(const char *url, float x, float y, float z, float radius, bool usePos);

// Stops any active audio stream and releases its OpenAL resources.
void StopAudioStream();

// Per-frame update (called on main thread) to update 3D positional attenuation.
void TickAudioStream();

}  // namespace samp
