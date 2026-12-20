// Partial: declarations are added as decompiled units need them.
#pragma once

extern "C" bool isRecording;

inline bool IsScreenRecording()
{
    return isRecording;
}
inline void StartScreenRecording()
{
    isRecording = true;
}
inline void StopScreenRecording()
{
    isRecording = false;
}
