// Standalone Android stubs for Rockstar Social Club (libSCAnd.so), OpenAL extra hooks,
// and Immersion haptics (libImmEmulatorJ.so) so libGTASA.so links cleanly without proprietary
// Rockstar companion libraries.
#include <android/log.h>
#include <dlfcn.h>
#include <fcntl.h>
#include <jni.h>
#include <signal.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <ucontext.h>
#include <unistd.h>
#include <unwind.h>

#ifdef SAMP_BUILD
#include "reallife/OmpCefHandshake.h"
#include "reallife/SampVoiceClient.h"
#include "ui/SampOverlay.h"
#endif

void NvAPKInit(jobject assetManager);

static char g_crashLogPath[512] = {};
static char g_deviceSummary[256] = {};

struct BacktraceState {
    void **frames;
    size_t count;
    size_t maxFrames;
};

static _Unwind_Reason_Code gtasa_unwind_cb(struct _Unwind_Context *ctx, void *arg) {
    auto *st = static_cast<BacktraceState *>(arg);
    uintptr_t ip = _Unwind_GetIP(ctx);
    if (ip) {
        if (st->count < st->maxFrames) {
            st->frames[st->count++] = reinterpret_cast<void *>(ip);
        } else {
            return _URC_END_OF_STACK;
        }
    }
    return _URC_NO_REASON;
}

static void gtasa_crash_handler(int sig, siginfo_t *info, void *ucontext_ptr) {
    void *pc = nullptr;
    void *lr = nullptr;
#if defined(__aarch64__)
    const char *abi = "arm64-v8a";
    if (ucontext_ptr) {
        auto *uc = static_cast<ucontext_t *>(ucontext_ptr);
        pc = reinterpret_cast<void *>(uc->uc_mcontext.pc);
        lr = reinterpret_cast<void *>(uc->uc_mcontext.regs[30]);
    }
#elif defined(__arm__)
    const char *abi = "armeabi-v7a";
    if (ucontext_ptr) {
        auto *uc = static_cast<ucontext_t *>(ucontext_ptr);
        pc = reinterpret_cast<void *>(uc->uc_mcontext.arm_pc);
        lr = reinterpret_cast<void *>(uc->uc_mcontext.arm_lr);
    }
#else
    const char *abi = "unknown";
#endif
    Dl_info dli_pc{}, dli_lr{};
    dladdr(pc, &dli_pc);
    dladdr(lr, &dli_lr);
    unsigned long pcSymOff = (pc && dli_pc.dli_saddr) ? (unsigned long)((char *)pc - (char *)dli_pc.dli_saddr) : 0UL;
    unsigned long pcBaseOff = (pc && dli_pc.dli_fbase) ? (unsigned long)((char *)pc - (char *)dli_pc.dli_fbase) : 0UL;
    unsigned long lrSymOff = (lr && dli_lr.dli_saddr) ? (unsigned long)((char *)lr - (char *)dli_lr.dli_saddr) : 0UL;
    unsigned long lrBaseOff = (lr && dli_lr.dli_fbase) ? (unsigned long)((char *)lr - (char *)dli_lr.dli_fbase) : 0UL;

    __android_log_print(
        ANDROID_LOG_ERROR, "GTASACrash",
        "sig=%d code=%d fault=%p pc=%p (%s+%#lx base+%#lx in %s) lr=%p (%s+%#lx base+%#lx in %s)",
        sig, info ? info->si_code : 0, info ? info->si_addr : nullptr,
        pc, dli_pc.dli_sname ? dli_pc.dli_sname : "?", pcSymOff, pcBaseOff,
        dli_pc.dli_fname ? dli_pc.dli_fname : "?",
        lr, dli_lr.dli_sname ? dli_lr.dli_sname : "?", lrSymOff, lrBaseOff,
        dli_lr.dli_fname ? dli_lr.dli_fname : "?");

    int fd = -1;
    if (g_crashLogPath[0]) {
        fd = open(g_crashLogPath, O_WRONLY | O_CREAT | O_TRUNC, 0664);
        if (fd >= 0) {
            char hdrBuf[1536];
            int hdrLen = snprintf(
                hdrBuf, sizeof(hdrBuf),
                "=== Real Life SA-MP Android Native Crash ===\n"
                "Device: %s\n"
                "ABI: %s\n"
                "Signal: %d  Code: %d  FaultAddr: %p\n"
                "PC: %p (%s + 0x%lx | base + 0x%lx) in %s\n"
                "LR: %p (%s + 0x%lx | base + 0x%lx) in %s\n",
                g_deviceSummary[0] ? g_deviceSummary : "unknown",
                abi,
                sig, info ? info->si_code : 0, info ? info->si_addr : nullptr,
                pc, dli_pc.dli_sname ? dli_pc.dli_sname : "?", pcSymOff, pcBaseOff,
                dli_pc.dli_fname ? dli_pc.dli_fname : "?",
                lr, dli_lr.dli_sname ? dli_lr.dli_sname : "?", lrSymOff, lrBaseOff,
                dli_lr.dli_fname ? dli_lr.dli_fname : "?");
            if (hdrLen > 0) {
                if ((size_t)hdrLen >= sizeof(hdrBuf)) hdrLen = (int)sizeof(hdrBuf) - 1;
                (void)write(fd, hdrBuf, (size_t)hdrLen);
            }
        }
    }

    // Unwind AFTER persisting the PC/LR header so a corrupted stack can never lose the crash log
    void *btFrames[20] = {};
    BacktraceState btState{btFrames, 0, 20};
    _Unwind_Backtrace(gtasa_unwind_cb, &btState);

    if (btState.count > 0) {
        char btBuf[2560];
        int btLen = snprintf(btBuf, sizeof(btBuf), "Backtrace:\n");
        if (btLen < 0) btLen = 0;
        for (size_t i = 0; i < btState.count && (size_t)btLen < sizeof(btBuf) - 1; ++i) {
            Dl_info dli{};
            dladdr(btFrames[i], &dli);
            unsigned long symOff = (dli.dli_saddr) ? (unsigned long)((char *)btFrames[i] - (char *)dli.dli_saddr) : 0UL;
            unsigned long baseOff = (dli.dli_fbase) ? (unsigned long)((char *)btFrames[i] - (char *)dli.dli_fbase) : 0UL;
            __android_log_print(
                ANDROID_LOG_ERROR, "GTASACrash",
                "  #%02zu %p (%s+%#lx base+%#lx in %s)",
                i, btFrames[i], dli.dli_sname ? dli.dli_sname : "?", symOff, baseOff,
                dli.dli_fname ? dli.dli_fname : "?");
            int flen = snprintf(
                btBuf + btLen, sizeof(btBuf) - (size_t)btLen,
                "  #%02zu %p (%s + 0x%lx | base + 0x%lx) in %s\n",
                i, btFrames[i], dli.dli_sname ? dli.dli_sname : "?", symOff, baseOff,
                dli.dli_fname ? dli.dli_fname : "?");
            if (flen > 0) {
                btLen += flen;
                if ((size_t)btLen >= sizeof(btBuf)) btLen = (int)sizeof(btBuf) - 1;
            }
        }
        if (fd >= 0 && btLen > 0) {
            (void)write(fd, btBuf, (size_t)btLen);
        }
    }
    if (fd >= 0) {
        close(fd);
    }
    signal(sig, SIG_DFL);
    raise(sig);
}

extern "C" {

static void Hookless_InitApkAssets(jobject assetManager) {
    struct sigaction sa{};
    sa.sa_sigaction = gtasa_crash_handler;
    sa.sa_flags = SA_SIGINFO | SA_RESETHAND;
    sigemptyset(&sa.sa_mask);
    sigaction(SIGSEGV, &sa, nullptr);
    sigaction(SIGBUS, &sa, nullptr);
    sigaction(SIGABRT, &sa, nullptr);
    sigaction(SIGILL, &sa, nullptr);
    NvAPKInit(assetManager);
}

#define DEFINE_HOOKLESS_BASE_JNI(PREFIX)                                                         \
    void PREFIX##_initApkAssets(JNIEnv *, jobject, jobject assetManager) {                       \
        Hookless_InitApkAssets(assetManager);                                                    \
    }                                                                                            \
    void PREFIX##_nativeSetCrashLogInfo(JNIEnv *env, jobject, jstring logPath, jstring devInfo) {\
        if (logPath) {                                                                           \
            const char *p = env->GetStringUTFChars(logPath, nullptr);                            \
            if (p) {                                                                             \
                snprintf(g_crashLogPath, sizeof(g_crashLogPath), "%s", p);                       \
                env->ReleaseStringUTFChars(logPath, p);                                          \
            }                                                                                    \
        }                                                                                        \
        if (devInfo) {                                                                           \
            const char *d = env->GetStringUTFChars(devInfo, nullptr);                            \
            if (d) {                                                                             \
                snprintf(g_deviceSummary, sizeof(g_deviceSummary), "%s", d);                     \
                env->ReleaseStringUTFChars(devInfo, d);                                          \
            }                                                                                    \
        }                                                                                        \
    }

#ifdef SAMP_BUILD
#define DEFINE_HOOKLESS_SAMP_JNI(PREFIX)                                                         \
    jboolean PREFIX##_nativeIsCefReady(JNIEnv *, jobject) {                                      \
        return OmpCefHandshake::IsResourcesReady() ? JNI_TRUE : JNI_FALSE;                       \
    }                                                                                            \
    jstring PREFIX##_nativeGetCefUrl(JNIEnv *env, jobject) {                                     \
        std::string url = OmpCefHandshake::GetLocalHostUrl();                                    \
        return env->NewStringUTF(url.c_str());                                                   \
    }                                                                                            \
    jboolean PREFIX##_nativeHasCefFocus(JNIEnv *, jobject) {                                     \
        return OmpCefHandshake::HasFocusedBrowser() ? JNI_TRUE : JNI_FALSE;                      \
    }                                                                                            \
    jboolean PREFIX##_nativeIsGameMenuActive(JNIEnv *, jobject) {                                \
        return OmpCefHandshake::IsGameMenuActive() ? JNI_TRUE : JNI_FALSE;                       \
    }                                                                                            \
    jboolean PREFIX##_nativeIsOverlayInputCaptured(JNIEnv *, jobject) {                          \
        return SampOverlay::IsInputCaptured() ? JNI_TRUE : JNI_FALSE;                            \
    }                                                                                            \
    jboolean PREFIX##_nativeNeedsSoftKeyboard(JNIEnv *, jobject) {                               \
        return SampOverlay::NeedsSoftKeyboard() ? JNI_TRUE : JNI_FALSE;                          \
    }                                                                                            \
    jboolean PREFIX##_nativeOnKeyEvent(JNIEnv *, jobject, jint key, jboolean pressed) {          \
        return SampOverlay::OnKeyEvent((int)key, pressed == JNI_TRUE) ? JNI_TRUE : JNI_FALSE;    \
    }                                                                                            \
    void PREFIX##_nativeOnTextInput(JNIEnv *env, jobject, jstring text) {                        \
        if (!text) return;                                                                       \
        const char *utf8 = env->GetStringUTFChars(text, nullptr);                                \
        if (utf8) {                                                                              \
            SampOverlay::OnTextInput(utf8);                                                      \
            env->ReleaseStringUTFChars(text, utf8);                                              \
        }                                                                                        \
    }                                                                                            \
    jboolean PREFIX##_nativeOnCefKey(JNIEnv *, jobject, jint vkCode, jboolean pressed) {         \
        return OmpCefHandshake::OnKeyEvent((int32_t)vkCode, 0, pressed == JNI_TRUE, 0)           \
                   ? JNI_TRUE : JNI_FALSE;                                                       \
    }                                                                                            \
    jboolean PREFIX##_nativeIsVoiceConnected(JNIEnv *, jobject) {                                \
        return SampVoiceClient::IsConnected() ? JNI_TRUE : JNI_FALSE;                            \
    }                                                                                            \
    jboolean PREFIX##_nativeIsVoiceTalking(JNIEnv *, jobject) {                                  \
        return SampVoiceClient::IsTalking() ? JNI_TRUE : JNI_FALSE;                              \
    }                                                                                            \
    void PREFIX##_nativeSetVoiceTalking(JNIEnv *, jobject, jboolean talking) {                   \
        SampVoiceClient::SetTalking(talking == JNI_TRUE);                                        \
    }
#else
#define DEFINE_HOOKLESS_SAMP_JNI(PREFIX)
#endif

DEFINE_HOOKLESS_BASE_JNI(Java_com_reallife_gtasatest_BootTestActivity)
DEFINE_HOOKLESS_SAMP_JNI(Java_com_reallife_gtasatest_BootTestActivity)

DEFINE_HOOKLESS_BASE_JNI(Java_com_sampmobile_xyvern_game_HooklessSAMP)
DEFINE_HOOKLESS_SAMP_JNI(Java_com_sampmobile_xyvern_game_HooklessSAMP)

// Social Club (libSCAnd.so) symbols referenced by src/SC/ and src/Code/
bool SigningOutfromApp = false;
bool hasTouchScreen = true;
void *EnterGameFromSCFunc = nullptr;

bool IsProfileStatsBusy() { return false; }
const char *GetRockstarID() { return ""; }
int GetCloudUploadResult() { return 0; }
bool cloudIsBusy() { return false; }
void cloudGetFree() {}
void *cloudGetBufferPtr() { return nullptr; }
int cloudGetBufferLen() { return 0; }
void *cloudModFind(const char *name) { return nullptr; }
void cloudModReset(const char *name) {}
void cloudModAddWatch(const char *name) {}
void cloudStartCheckMod(const char *name) {}
bool cloudStartDownload(const char *name) { return false; }
void cloudStartUpload(const char *name, const char *type, void *data, int size) {}
void scmainUpdate() {}

#if !defined(__aarch64__)
// Immersion TouchSense haptics stubs (originally in libImmEmulatorJ.so on armv7)
int32_t ImmVibeInitialize2(int32_t, void *, void *) { return -4; }
int32_t ImmVibeTerminate() { return 0; }
int32_t ImmVibeOpenDevice(int32_t, int32_t *) { return -4; }
int32_t ImmVibeCloseDevice(int32_t) { return 0; }
int32_t ImmVibeGetEffectState(int32_t, int32_t, int32_t *state) {
    if (state) *state = 0;
    return 0;
}
int32_t ImmVibeStopPlayingEffect(int32_t, int32_t) { return 0; }
int32_t ImmVibePlayUHLEffect(int32_t, int32_t, int32_t *) { return -4; }
int32_t ImmVibeGetIVTEffectIndexFromName(const uint8_t *, const char *, int32_t *index) {
    if (index) *index = -1;
    return -4;
}
#endif

}  // extern "C"

bool IsSCSignedIn() { return false; }
void EnterSocialCLub() {}
void SetJNEEnvFunc(void *(*func)()) {}
void TelemetryDataSend(const char *a, const char *b) {}
void TelemetryDataFlush() {}
void ProfileStatsSend(const char *a, int b) {}

#include <jni.h>
#include <stdlib.h>

void *AND_GetJNIFunc();
#include <unistd.h>

static jobject g_androidMoulTypeface = nullptr;
static bool g_androidMoulTried = false;

extern "C" uint8_t *SampPlatform_RasterizeText(const char *utf8Text, int fontSizePx,
                                               int maxWidthPx, bool bold,
                                               int *outW, int *outH) {
    if (!utf8Text || !utf8Text[0] || fontSizePx <= 0 || !outW || !outH) return nullptr;
    typedef JNIEnv *(*GetEnvFn)();
    GetEnvFn getEnv = (GetEnvFn)AND_GetJNIFunc();
    JNIEnv *env = getEnv ? getEnv() : nullptr;
    if (!env) return nullptr;

    jstring jText = env->NewStringUTF(utf8Text);
    if (!jText) return nullptr;

    jclass paintCls = env->FindClass("android/text/TextPaint");
    jclass staticLayoutCls = env->FindClass("android/text/StaticLayout");
    jclass alignCls = env->FindClass("android/text/Layout$Alignment");
    jclass bitmapCls = env->FindClass("android/graphics/Bitmap");
    jclass cfgCls = env->FindClass("android/graphics/Bitmap$Config");
    jclass canvasCls = env->FindClass("android/graphics/Canvas");
    if (!paintCls || !staticLayoutCls || !alignCls || !bitmapCls || !cfgCls || !canvasCls) {
        env->ExceptionClear();
        env->DeleteLocalRef(jText);
        return nullptr;
    }

    jobject paint = env->NewObject(paintCls, env->GetMethodID(paintCls, "<init>", "(I)V"), 1 /* ANTI_ALIAS_FLAG */);
    env->CallVoidMethod(paint, env->GetMethodID(paintCls, "setTextSize", "(F)V"), (jfloat)fontSizePx);
    env->CallVoidMethod(paint, env->GetMethodID(paintCls, "setColor", "(I)V"), (jint)0xFFFFFFFF);
    if (bold) {
        if (!g_androidMoulTried) {
            g_androidMoulTried = true;
            char cwd[384] = {};
            if (getcwd(cwd, sizeof(cwd) - 1) && cwd[0]) {
                char fontPath[512];
                snprintf(fontPath, sizeof(fontPath), "%s/SAMP/fonts/Moul.ttf", cwd);
                jclass tfCls = env->FindClass("android/graphics/Typeface");
                if (tfCls) {
                    jmethodID fromFile = env->GetStaticMethodID(
                        tfCls, "createFromFile", "(Ljava/lang/String;)Landroid/graphics/Typeface;");
                    jstring jPath = env->NewStringUTF(fontPath);
                    jobject tf = env->CallStaticObjectMethod(tfCls, fromFile, jPath);
                    if (env->ExceptionCheck()) {
                        env->ExceptionClear();
                        tf = nullptr;
                    }
                    if (tf) {
                        g_androidMoulTypeface = env->NewGlobalRef(tf);
                        env->DeleteLocalRef(tf);
                    }
                    env->DeleteLocalRef(jPath);
                    env->DeleteLocalRef(tfCls);
                }
            }
        }
        if (g_androidMoulTypeface) {
            env->CallObjectMethod(
                paint, env->GetMethodID(paintCls, "setTypeface",
                                        "(Landroid/graphics/Typeface;)Landroid/graphics/Typeface;"),
                g_androidMoulTypeface);
        } else {
            env->CallVoidMethod(paint, env->GetMethodID(paintCls, "setFakeBoldText", "(Z)V"), JNI_TRUE);
        }
    }

    int layoutW = maxWidthPx > 0 ? maxWidthPx : (int)(env->CallFloatMethod(
        paint, env->GetMethodID(paintCls, "measureText", "(Ljava/lang/String;)F"), jText) + 8.0f);
    if (layoutW < 8) layoutW = 8;
    if (layoutW > 2048) layoutW = 2048;

    jfieldID alignNormalFld = env->GetStaticFieldID(alignCls, "ALIGN_NORMAL", "Landroid/text/Layout$Alignment;");
    jobject alignNormal = env->GetStaticObjectField(alignCls, alignNormalFld);

    jmethodID slCtor = env->GetMethodID(
        staticLayoutCls, "<init>",
        "(Ljava/lang/CharSequence;Landroid/text/TextPaint;ILandroid/text/Layout$Alignment;FFZ)V");
    jobject layout = env->NewObject(staticLayoutCls, slCtor, jText, paint, (jint)layoutW,
                                    alignNormal, (jfloat)1.0f, (jfloat)0.0f, JNI_TRUE);
    int w = (layoutW + 3) & ~3;
    int h = env->CallIntMethod(layout, env->GetMethodID(staticLayoutCls, "getHeight", "()I")) + 4;
    if (h < 4) h = 4;
    if (h > 1024) h = 1024;

    jfieldID argbFld = env->GetStaticFieldID(cfgCls, "ARGB_8888", "Landroid/graphics/Bitmap$Config;");
    jobject argbCfg = env->GetStaticObjectField(cfgCls, argbFld);
    jmethodID createBmp = env->GetStaticMethodID(
        bitmapCls, "createBitmap", "(IILandroid/graphics/Bitmap$Config;)Landroid/graphics/Bitmap;");
    jobject bmp = env->CallStaticObjectMethod(bitmapCls, createBmp, (jint)w, (jint)h, argbCfg);

    jobject canvas = env->NewObject(canvasCls, env->GetMethodID(canvasCls, "<init>", "(Landroid/graphics/Bitmap;)V"), bmp);
    env->CallVoidMethod(layout, env->GetMethodID(staticLayoutCls, "draw", "(Landroid/graphics/Canvas;)V"), canvas);

    jintArray pxArr = env->NewIntArray(w * h);
    env->CallVoidMethod(bmp, env->GetMethodID(bitmapCls, "getPixels", "([IIIIIII)V"),
                        pxArr, 0, w, 0, 0, w, h);

    uint8_t *rgba = (uint8_t *)malloc((size_t)w * (size_t)h * 4);
    if (rgba && pxArr) {
        jint *px = env->GetIntArrayElements(pxArr, nullptr);
        if (px) {
            int total = w * h;
            for (int i = 0; i < total; ++i) {
                uint32_t c = (uint32_t)px[i];
                rgba[i * 4 + 0] = 255;
                rgba[i * 4 + 1] = 255;
                rgba[i * 4 + 2] = 255;
                rgba[i * 4 + 3] = (uint8_t)((c >> 24) & 0xFF);
            }
            env->ReleaseIntArrayElements(pxArr, px, JNI_ABORT);
            *outW = w;
            *outH = h;
        } else {
            free(rgba);
            rgba = nullptr;
        }
    }

    env->CallVoidMethod(bmp, env->GetMethodID(bitmapCls, "recycle", "()V"));
    env->DeleteLocalRef(pxArr);
    env->DeleteLocalRef(canvas);
    env->DeleteLocalRef(bmp);
    env->DeleteLocalRef(argbCfg);
    env->DeleteLocalRef(layout);
    env->DeleteLocalRef(alignNormal);
    env->DeleteLocalRef(paint);
    env->DeleteLocalRef(jText);
    env->DeleteLocalRef(paintCls);
    env->DeleteLocalRef(staticLayoutCls);
    env->DeleteLocalRef(alignCls);
    env->DeleteLocalRef(bitmapCls);
    env->DeleteLocalRef(cfgCls);
    env->DeleteLocalRef(canvasCls);
    if (env->ExceptionCheck()) {
        env->ExceptionClear();
    }
    return rgba;
}

#include "reallife/DiscordRpc.h"
namespace DiscordRpc {
void Init(const char *) {}
void Update(bool, bool, const char *, uint16_t, const char *, int) {}
void Shutdown() {}
int GetVoiceMembers(VoiceMember *, int) { return 0; }
bool CopyAvatarRgba(const char *, uint8_t *) { return false; }
VoiceOverlayConfig GetVoiceOverlayConfig() { VoiceOverlayConfig c; c.enabled = false; return c; }
bool ToggleVoiceOverlay() { return false; }
bool ToggleVoicePreview() { return false; }
void TriggerVoiceAuthorize() {}
void GetVoiceStatusText(char *outBuf, int outBufSize) { if (outBuf && outBufSize > 0) outBuf[0] = '\0'; }
}
