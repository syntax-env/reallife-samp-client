#pragma once

#include "bugstarinterface.h"

class CBugstarNetwork;

class CBugstarPC : public CBugstarInterface
{
public:
    CBugstarPC(CBugstarNetwork *);
    virtual void Init();
    virtual void ReadConfigData();
};
