// Partial: declarations are added as decompiled units need them. The header's name is unconfirmed (the DWARF only
// has the definitions, in war_billing.cpp).
#pragma once

#include <jni.h>

void WarBillingInit(JNIEnv *env);
void WarBillingShutdown();
void WarBilling_AddSku(const char *id);
bool WarBilling_InitBilling();
bool WarBilling_RequestPurchase(const char *id);
const char *WarBilling_LocalizedPrice(const char *id);
void WarBilling_SetBillingKey(const char *key);
