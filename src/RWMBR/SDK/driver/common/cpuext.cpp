// CPU extension queries: none on ARM.
#include "../../src/plcore/batypes.h"

void _rwCPUGetCPUName(RwChar *cpuName)
{
    cpuName[0] = '\0';
}

RwBool _rwCPUHaveMMX()
{
    RwBool result = FALSE;

    return result;
}

RwBool _rwCPUHaveSSE()
{
    RwBool result = FALSE;

    return result;
}

RwBool _rwCPUHaveSSE2()
{
    RwBool result = FALSE;

    return result;
}

RwBool _rwCPUHave3DNow()
{
    RwBool result = FALSE;

    return result;
}
