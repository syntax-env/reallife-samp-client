// Android-only services stubbed out on iOS (billing, Google Play, Social Club, cloud saves, haptics, movies).
#include <stddef.h>
#include "OSWrapper/OS_BASE/OS/OSFile.h"
#include "OSWrapper/OS_AND/BUILD/jnilibs/immersion/TouchSenseImm.h"

extern "C"
{
bool SigningOutfromApp;
bool hasTouchScreen = true;
void *EnterGameFromSCFunc;
bool IsProfileStatsBusy() { return false; }
const char *GetRockstarID() { return ""; }
int GetCloudUploadResult() { return 0; }
void AudioSetHRTF(void *device, int value) { (void)device; (void)value; }
void PauseOpenSLES(void *device, int value) { (void)device; (void)value; }
bool cloudIsBusy() { return false; }
void cloudGetFree() {}
void *cloudGetBufferPtr() { return NULL; }
int cloudGetBufferLen() { return 0; }
void *cloudModFind(const char *name) { (void)name; return NULL; }
void cloudModReset(const char *name) { (void)name; }
void cloudModAddWatch(const char *name) { (void)name; }
void cloudStartCheckMod(const char *name) { (void)name; }
bool cloudStartDownload(const char *name) { (void)name; return false; }
void cloudStartUpload(const char *name, const char *type, void *data, int size)
{
    (void)name; (void)type; (void)data; (void)size;
}
void scmainUpdate() {}
}

TouchSense *TouchSense::instance()
{
    static char storage[sizeof(TouchSense)];
    return (TouchSense *)storage;
}
bool TouchSense::playBuiltinEffect(int level, int effectIndex, int delay, int priority)
{
    (void)level; (void)effectIndex; (void)delay; (void)priority;
    return false;
}
bool TouchSense::startContinuousBuiltinEffect(int level, int effectIndex, int delay, int priority)
{
    (void)level; (void)effectIndex; (void)delay; (void)priority;
    return false;
}
void TouchSense::stopContinuousEffect() {}
void TouchSense::setHapticsLevel(int level) { (void)level; }

int OS_ServiceAppCommand(const char *cmd, const char *args) { (void)cmd; (void)args; return 0; }
int OS_ServiceAppCommandValue(const char *cmd, const char *args) { (void)cmd; (void)args; return 0; }
void OS_ServiceRateApp(const char *appId) { (void)appId; }
void OS_ServiceOpenLink(const char *link) { (void)link; }
bool OS_ServiceIsWifiAvailable() { return true; }
bool OS_ServiceIsNetworkAvailable() { return true; }

bool IsSCSignedIn() { return false; }
void EnterSocialCLub() {}
void SetJNEEnvFunc(void *(*func)()) { (void)func; }
void *AND_GetJNIFunc() { return NULL; }
void TelemetryDataSend(const char *a, const char *b) { (void)a; (void)b; }
void TelemetryDataFlush() {}
void ProfileStatsSend(const char *a, int b) { (void)a; (void)b; }

void AND_BillingInit() {}
void AND_BillingUpdate(bool force) { (void)force; }
void AND_BillingShutdown() {}
void AND_GameServiceInit() {}
void AND_GameServiceShutdown() {}

void AND_PlayMovie(const char *filename, bool skippable, bool looping, float volume)
{
    (void)filename; (void)skippable; (void)looping; (void)volume;
}
void AND_PlayMovie(const char *filename, bool skippable, bool looping, int offset, int length, float volume)
{
    (void)filename; (void)skippable; (void)looping; (void)offset; (void)length; (void)volume;
}
void AND_MoviePlayInWindow(const char *filename, int x, int y, int width, int height, bool skippable, bool looping,
                           int offset, int length, float volume)
{
    (void)filename; (void)x; (void)y; (void)width; (void)height;
    (void)skippable; (void)looping; (void)offset; (void)length; (void)volume;
}
void AND_MovieIsSkippable(bool skippable) { (void)skippable; }
void AND_StopMovie() {}
int AND_IsMoviePlaying() { return 0; }
void AND_MovieSetText(const char *text, bool displayNow, bool isSubtitle)
{
    (void)text; (void)displayNow; (void)isSubtitle;
}
void AND_MovieClearText(bool isSubtitle) { (void)isSubtitle; }
void AND_MovieDisplayText(bool display) { (void)display; }
void AND_MovieTextScale(int textScale) { (void)textScale; }

// Telemetry.cpp references CStats methods via ELF-mangled __asm__("_ZN6CStats...")
// without Mach-O's leading underscore. Forward those raw Mach-O names to real CStats.
class CStats {
public:
    static float GetPercentageProgress();
    static unsigned char GetTimesMissionAttempted(unsigned char MissionNumber);
};

extern "C" float gtasa_ios_stats_progress() __asm__("_ZN6CStats21GetPercentageProgressEv");
extern "C" float gtasa_ios_stats_progress()
{
    return CStats::GetPercentageProgress();
}

extern "C" unsigned char gtasa_ios_stats_mission(unsigned char m) __asm__("_ZN6CStats24GetTimesMissionAttemptedEh");
extern "C" unsigned char gtasa_ios_stats_mission(unsigned char m)
{
    return CStats::GetTimesMissionAttempted(m);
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
