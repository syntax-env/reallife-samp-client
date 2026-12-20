// Partial: declarations are added as decompiled units need them.
#pragma once

struct DateTime
{
    int month;
    int day;
    int year;
    int hour;
    int minute;
    int second;
    int centisecond;
};

// defined in OS_AND/ANDTiming.cpp; this header declaring it is unconfirmed
double OS_TimeAccurate();
unsigned int OS_TimeMS();
void OS_GetDateTime(DateTime *ret);
