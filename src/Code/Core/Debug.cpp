#include "Debug.h"

char gString[352];
char gString2[352];
bool skipDebugLog = true;

int16 CDebug::ms_nCurrentTextLine;
bool CDebug::m_bUseZTestOnDebugStuff;

void SetupExceptionHandler()
{
}

void CDebug::DebugInitTextBuffer()
{
    ms_nCurrentTextLine = 0;
}

void CDebug::DebugAddText(const char *pText)
{
}

void CDebug::DebugDisplayTextBuffer()
{
}

uint32 *GetReturnAddress()
{
    return NULL;
}

uint32 *GetStackPointer()
{
    return NULL;
}
