#include "credits.h"
#include "../Core/Timer.h"
#include "../FrontEnd/MobileMenu.h"
#include "../FrontEnd/TouchInterface.h"

bool CCredits::bCreditsGoing;
UInt32 CCredits::CreditsStartTime;

void CCredits::Start()
{
    bCreditsGoing = true;
    CreditsStartTime = CTimer::GetTimeInMilliseconds();
}

void CCredits::Stop()
{
    bCreditsGoing = false;
}

void CCredits::Update()
{
    if (bCreditsGoing && !gMobileMenu.IsActive())
    {
        if (CTouchInterface::IsReleased(CTouchInterface::WIDGET_SKIP_CUTSCENE, NULL, 2) == true)
            Stop();
    }
}
