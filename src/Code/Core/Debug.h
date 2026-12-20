#pragma once

#include "Endianness.h"
#include "dma.h"

class CVector;

typedef struct
{
} sStoredDebugLine;

class CDebug
{
public:
    Int32 NumMessagesInReleaseMode;
    static bool m_bUseZTestOnDebugStuff;
    static char ms_aTextBuffer[15][80];
    static int16 ms_nCurrentTextLine;
    static void DebugInitTextBuffer();
    static void DebugAddText(const char *pText);
    static void DebugDisplayTextBuffer();
    static void DebugLog(const char *fmt, ...) {}
    static void DebugMessage(const char *, ...);
    static void DebugString(const char *, int32, int32);
    static void DebugSystemError(const char *, int32);
    static void DebugLine2D(float, float, float, float, int32, int32);
    static void DebugCircle2D(float, float, float, float, int32);
    static void DebugLine3D(float, float, float, float, float, float, UInt32, UInt32);
    static void DebugLine3D(const CVector &, const CVector &, UInt32, UInt32);
    static void RenderTheDebugLines();
    static void RenderTheDebugSpheres();
    static void RenderDebugSphere3D(float, float, float, float);
    static void RenderDebugSphere3DWithFaceTex(float, float, float, float);
    static void RenderTheDebugPolys();
    static void DebugPoly(float, float, float, float, float, float, float, float, float, UInt8, UInt8, UInt8, bool);
    static void PrintToScreenCoors(char *, Int16, Int16);
    static void PrintBufferedStringsToScreen();
    static void Open();
    static void Close();
    static void DumpGameInfo();
};

// defined in Debug.cpp; which header declares them isn't in the DWARF (this one, unconfirmed)
extern char gString[352];
extern char gString2[352];
extern bool skipDebugLog;
void SetupExceptionHandler();
uint32 *GetReturnAddress();
uint32 *GetStackPointer();
