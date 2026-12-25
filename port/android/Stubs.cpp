// Standalone Android stubs for Rockstar Social Club (libSCAnd.so), OpenAL extra hooks,
// and Immersion haptics (libImmEmulatorJ.so) so libGTASA.so links cleanly without proprietary
// Rockstar companion libraries.
#include <android/log.h>
#include <dlfcn.h>
#include <jni.h>
#include <signal.h>
#include <stddef.h>
#include <stdint.h>
#include <ucontext.h>

#ifdef SAMP_BUILD
#include "reallife/OmpCefHandshake.h"
#include "reallife/SampVoiceClient.h"
#include "ui/SampOverlay.h"
#endif

void NvAPKInit(jobject assetManager);

static void gtasa_crash_handler(int sig, siginfo_t *info, void *ucontext_ptr) {
    void *pc = nullptr;
    void *lr = nullptr;
#if defined(__aarch64__)
    if (ucontext_ptr) {
        auto *uc = static_cast<ucontext_t *>(ucontext_ptr);
        pc = reinterpret_cast<void *>(uc->uc_mcontext.pc);
        lr = reinterpret_cast<void *>(uc->uc_mcontext.regs[30]);
    }
#elif defined(__arm__)
    if (ucontext_ptr) {
        auto *uc = static_cast<ucontext_t *>(ucontext_ptr);
        pc = reinterpret_cast<void *>(uc->uc_mcontext.arm_pc);
        lr = reinterpret_cast<void *>(uc->uc_mcontext.arm_lr);
    }
#endif
    Dl_info dli_pc{}, dli_lr{};
    dladdr(pc, &dli_pc);
    dladdr(lr, &dli_lr);
    __android_log_print(
        ANDROID_LOG_ERROR, "GTASACrash",
        "sig=%d code=%d fault=%p pc=%p (%s+%#lx in %s) lr=%p (%s+%#lx in %s)",
        sig, info ? info->si_code : 0, info ? info->si_addr : nullptr,
        pc, dli_pc.dli_sname ? dli_pc.dli_sname : "?",
        pc && dli_pc.dli_saddr ? (unsigned long)((char *)pc - (char *)dli_pc.dli_saddr) : 0UL,
        dli_pc.dli_fname ? dli_pc.dli_fname : "?",
        lr, dli_lr.dli_sname ? dli_lr.dli_sname : "?",
        lr && dli_lr.dli_saddr ? (unsigned long)((char *)lr - (char *)dli_lr.dli_saddr) : 0UL,
        dli_lr.dli_fname ? dli_lr.dli_fname : "?");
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
