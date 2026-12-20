#pragma once

#include "../Core/dma.h"

class CConversationForPed;
class CConversationNode;
class CPed;
class CTempConversationNode;

class CConversationNode
{
public:
    char m_Name[8];
    Int16 m_NodeYes;
    Int16 m_NodeNo;
    Int32 m_Speech;
    Int32 m_SpeechY;
    Int32 m_SpeechN;
    void Clear();
    void ClearRecursively();
};

class CTempConversationNode
{
public:
    char m_Name[8];
    char m_NameNodeYes[8];
    char m_NameNodeNo[8];
    Int32 m_FinalSlot;
    Int16 m_NodeYes;
    Int16 m_NodeNo;
    Int32 m_Speech;
    Int32 m_SpeechY;
    Int32 m_SpeechN;
    void Clear();
};

class CConversationForPed
{
public:
    // From the DWARF: an anonymous enum in the original's CConversationForPed (conversations.h line 63), m_Status's
    // values
    enum
    {
        STATUS_INACTIVE,
        STATUS_PLAYER_SPEAKING,
        STATUS_PED_SPEAKING,
        STATUS_WAITINGFORINPUT,
    };

    Int32 m_FirstNode;
    Int32 m_CurrentNode;
    CPed *m_pPed;
    UInt32 m_LastChange;
    UInt32 m_LastTimeWeWereCloseEnough;
    Int32 m_Status;
    bool m_bEnabled;
    bool m_bSuppressSubtitles;
    void Clear(bool bDontClearNodes);
    void Update();
    bool IsPlayerInPositionForConversation(bool bRandomConversation);
};

class CConversations
{
public:
    // From the DWARF: an anonymous enum in the original's CConversations (conversations.h line 96),
    // m_AwkwardSayStatus's values
    enum
    {
        AWKWARDSAY_INACTIVE,
        AWKWARDSAY_LOADING,
        AWKWARDSAY_PLAYING,
    };

    static CConversationNode m_aNodes[50];
    static CTempConversationNode m_aTempNodes[12];
    static CConversationForPed m_aConversations[14];
    static bool m_bSettingUpConversation;
    static CPed *m_pSettingUpConversationPed;
    static Int32 m_SettingUpConversationNumNodes;
    static Int32 m_AwkwardSayStatus;
    static void Clear();
    static void Update();
    static void AwkwardSay(Int32 WhatToSay, CPed *pSpeakingPed);
    static void StartSettingUpConversation(CPed *pPed);
    static void DoneSettingUpConversation(bool bSuppressSubtitles);
    static void SetUpConversationNode(char *pName, char *pLinkYes, char *pLinkNo, Int32 Speech, Int32 SpeechY,
                                      Int32 SpeechN);
    static bool IsConversationAtNode(char *pName, CPed *pPed);
    static void RemoveConversationForPed(CPed *pPed);
    static CConversationForPed *FindFreeConversationSlot();
    static CConversationForPed *FindConversationForPed(CPed *pPed);
    static Int32 FindFreeNodeSlot();
    static bool IsPlayerInPositionForConversation(CPed *pPed, bool bRandomConversation);
    static void EnableConversation(CPed *pPed, bool bEnable);
    static Int32 GetConversationStatus(CPed *pPed);
    static bool IsConversationGoingOn();
};

class CPedToPlayerConversations
{
public:
    // From the DWARF: an anonymous enum in the original's CPedToPlayerConversations (conversations.h line 139),
    // m_State's values
    enum
    {
        P2PSTATE_INACTIVE,
        P2PSTATE_PEDHASOPENED,
        P2PSTATE_WAITINGFORFINALWORD,
        P2PSTATE_WAITINGTOFINISH,
    };

    static UInt32 m_State;
    static CPed *m_pPed;
    static UInt32 m_Topic;
    static UInt32 m_StartTime;
    static UInt32 m_TimeOfLastPlayerConversation;
    static bool m_bPositiveOpening;
    static bool m_bPositiveReply;
    static void Clear();
    static void Update();
    static void EndConversation();
};
