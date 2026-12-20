#pragma once

#include "../Core/dma.h"

class CCredits
{
public:
    static bool bCreditsGoing;
    static UInt32 CreditsStartTime;
    static void Render();
    static void Start();
    static void Stop();
    static bool AreCreditsDone() { return !bCreditsGoing; }
    static void Init() { bCreditsGoing = false; }
    static void Update();
private:
    static void RenderCredits();
    static void PrintCreditText(float ScaleX, float ScaleY, GxtChar *pString, UInt32 &PixelsDown, float PixelsScrolled,
                                bool bHeader);
    static void PrintCreditSpace(float ScaleY, UInt32 &PixelsDown);
};
