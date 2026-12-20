// OSWrapper/OS_AND/BUILD/jnilibs/war_billing/war_billing.cpp: part of the Code/Android/OSWrapperInt.cpp unity build
// (see its first comment).
#include <android/log.h>
#include <string.h>
#include <jni.h>
#include "OSWrapper/OS_AND/BUILD/jnilibs/war_billing/war_billing.h"
#include "OSWrapper/OS_AND/BUILD/jnilibs/nv_thread/nv_thread.h"
#include "OSWrapper/OS_AND/BUILD/jnilibs/war_gamepad/war_gamepad.h"

jmethodID s_addSku;
jmethodID s_initBilling;
jmethodID s_requestPurchase;
jmethodID s_localizedPrice;
jmethodID s_setBillingKey;

void WarBilling_notifyChange(JNIEnv *env, jobject clazz, jstring sku, int eventId);
void WarBilling_changeConnection(JNIEnv *env, jobject clazz, jboolean connected);

void WarBillingInit(JNIEnv *env)
{
    __android_log_print(ANDROID_LOG_DEBUG, "OSWrapper", "JNI Init (Billing)");
    jclass WarBilling_class = env->FindClass("com/wardrumstudios/utils/WarBilling");
    JNINativeMethod methods[] = {
        {"notifyChange", "(Ljava/lang/String;I)V", (void *)WarBilling_notifyChange},
        {"changeConnection", "(Z)V", (void *)WarBilling_changeConnection},
    };
    env->RegisterNatives(WarBilling_class, methods, 2);
    s_addSku = env->GetMethodID(WarBilling_class, "AddSKU", "(Ljava/lang/String;)V");
    s_initBilling = env->GetMethodID(WarBilling_class, "InitBilling", "()Z");
    s_requestPurchase = env->GetMethodID(WarBilling_class, "RequestPurchase", "(Ljava/lang/String;)Z");
    s_localizedPrice = env->GetMethodID(WarBilling_class, "LocalizedPrice", "(Ljava/lang/String;)Ljava/lang/String;");
    s_setBillingKey = env->GetMethodID(WarBilling_class, "SetBillingKey", "(Ljava/lang/String;)V");
    __android_log_print(ANDROID_LOG_DEBUG, "OSWrapper", "JNI Init Done (Billing)");
}

void WarBillingShutdown()
{
}

void WarBilling_AddSku(const char *id)
{
    JNIEnv *env = NVThreadGetCurrentJNIEnv();
    jstring idString = env->NewStringUTF(id);
    env->CallVoidMethod(GetThiz(), s_addSku, idString);
    env->DeleteLocalRef(idString);
}

bool WarBilling_InitBilling()
{
    JNIEnv *env = NVThreadGetCurrentJNIEnv();
    return env->CallBooleanMethod(GetThiz(), s_initBilling);
}

bool WarBilling_RequestPurchase(const char *id)
{
    JNIEnv *env = NVThreadGetCurrentJNIEnv();
    jstring idString = env->NewStringUTF(id);
    bool ret = env->CallBooleanMethod(GetThiz(), s_requestPurchase, idString) == JNI_TRUE;
    env->DeleteLocalRef(idString);
    return ret;
}

char priceBuffer[128];

const char *WarBilling_LocalizedPrice(const char *id)
{
    JNIEnv *env = NVThreadGetCurrentJNIEnv();
    jstring idString = env->NewStringUTF(id);
    jstring ret = (jstring)env->CallObjectMethod(GetThiz(), s_localizedPrice, idString);
    env->DeleteLocalRef(idString);
    const char *chars = env->GetStringUTFChars(ret, NULL);
    strcpy(priceBuffer, chars);
    env->ReleaseStringUTFChars(ret, chars);
    return priceBuffer;
}

void WarBilling_SetBillingKey(const char *key)
{
    JNIEnv *env = NVThreadGetCurrentJNIEnv();
    jstring keyString = env->NewStringUTF(key);
    env->CallVoidMethod(GetThiz(), s_setBillingKey, keyString);
    env->DeleteLocalRef(keyString);
}

void WarBilling_notifyChange(JNIEnv *env, jobject clazz, jstring sku, int eventId)
{
    const char *skuString = env->GetStringUTFChars(sku, NULL);
    AND_SkuChange(skuString, eventId);
    env->ReleaseStringUTFChars(sku, skuString);
}

void WarBilling_changeConnection(JNIEnv *env, jobject clazz, jboolean connected)
{
    AND_ConnectionChange(connected == JNI_TRUE);
}
