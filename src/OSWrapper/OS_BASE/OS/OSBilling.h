// Partial: declarations are added as decompiled units need them. Types from the DWARF.
#pragma once

typedef enum
{
    OSBC_Connected,
    OSBC_Disconnected,
    OSBC_Disqualified,
} OSBillingConnection;

typedef enum
{
    OSIC_Purchased,
    OSIC_Restored,
    OSIC_Cancelled,
    OSIC_Refunded,
    OSIC_Cached,
    OSIC_Error,
    OSIC_MAX,
} OSBillingItemChangeType;

typedef struct
{
    const char *identifier;
} OS_BillingPurchaseID;

typedef struct
{
    OS_BillingPurchaseID *id;
    OSBillingItemChangeType changeType;
} OS_BillingChangeInfo;

// defined in OS_AND/ANDBilling.cpp
void OS_BillingUpdate();
void OS_BillingSubmitPurchaseIDs(OS_BillingPurchaseID *ids, int num);
void OS_BillingSetKey(const char *key);
void OS_BillingRestorePurchases();
bool OS_BillingPurchaseRequest(const char *identifier);
bool OS_BillingIsPurchased(const char *identifier);
const char *OS_BillingPurchasePrice(const char *identifier);
OSBillingConnection OS_BillingConnectionStatus();
