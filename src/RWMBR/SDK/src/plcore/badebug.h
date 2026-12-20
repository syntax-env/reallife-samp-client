#pragma once

#include "../../os/mbr/ostypes.h"
enum RwDebugType
{
    rwNADEBUGTYPE,
    rwDEBUGASSERT,
    rwDEBUGERROR,
    rwDEBUGMESSAGE,
    rwDEBUGTRACE,
    rwDEBUGTYPEFORCEENUMSIZEINT = 2147483647,
};

typedef RwDebugType RwDebugType;

// functions (defined in badebug.cpp)
extern "C" const RwChar *rw_errcomstr[31];

extern "C" const RwChar *rw_errcomcstr[31];
