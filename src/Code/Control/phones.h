// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../Core/dma.h"
#include "../Maths/Vector.h"

class CAnimBlendAssociation;
class CEntity;

typedef enum
{
    VACANT,
    OCCUPIED,
    DESTROYED,
    SCRIPT_DISABLED,
    SCRIPT_RINGING_MESSAGEONCE,
    SCRIPT_RINGING_MESSAGEREPEATEDLY,
    SCRIPT_RINGING_MESSAGEREPEATEDLY_ALREADY,
    SCRIPT_QUIET_MESSAGEONCE,
    SCRIPT_QUIET_MESSAGEREPEATEDLY,
    SCRIPT_RINGING_NOMESSAGE,
} ePhoneState;

// arm64 lays CPhone out with 4-byte alignment (its DWARF: apMessages at 0x0c, pEntity at 0x40, 0x50 bytes), so the
// header packs it; armv7 is the same either way.
#pragma pack(push, 4)
class CPhone
{
public:
    CVector vecPosition;
    GxtChar *apMessages[6];
    UInt32 TimeStuffHappened;
    CEntity *pEntity;
    ePhoneState nState;
    bool bNearBy;
    CPhone();
    ~CPhone();
};
#pragma pack(pop)

class CPhoneInfo
{
public:
    Int32 nNumPhones;
    Int32 nNumScriptPhones;
    CPhone ms_aPhone[50];
    CPhoneInfo();
    ~CPhoneInfo();
    void Initialise();
    void Shutdown();
    int32 FindNearestFreePhone(CVector *vecPos);
    bool PhoneAtThisPosition(CVector vecPos);
    void Update();
    Int32 GrabPhone(float CoorX, float CoorY);
    void SetPhoneMessage_Repeatedly(Int32 Index, GxtChar *pMessage1, GxtChar *pMessage2, GxtChar *pMessage3,
                                    GxtChar *pMessage4, GxtChar *pMessage5, GxtChar *pMessage6);
    void SetPhoneMessage_JustOnce(Int32 Index, GxtChar *pMessage1, GxtChar *pMessage2, GxtChar *pMessage3,
                                  GxtChar *pMessage4, GxtChar *pMessage5, GxtChar *pMessage6);
    bool HasMessageBeenDisplayed(Int32 Index);
    bool IsMessageBeingDisplayed(Int32 Index);
};

extern CPhoneInfo gPhoneInfo;

// defined in phones.cpp; this header declaring them is unconfirmed
void PhonePickUpCB(CAnimBlendAssociation *pAnim, void *pData);
void PhonePutDownCB(CAnimBlendAssociation *pAnim, void *pData);
