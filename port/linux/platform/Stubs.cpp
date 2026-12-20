// Android services with nothing behind them on Linux: billing, Google Play, Social Club, cloud saves, haptics, ads.
#include <stddef.h>
#include "OSWrapper/OS_BASE/OS/OSFile.h"
#include "OSWrapper/OS_AND/BUILD/jnilibs/immersion/TouchSenseImm.h"

extern "C"
{
bool SigningOutfromApp;
bool hasTouchScreen;
void *EnterGameFromSCFunc;
bool IsProfileStatsBusy() { return false; }
const char *GetRockstarID() { return ""; }
int GetCloudUploadResult() { return 0; }
void AudioSetHRTF(void *device, int value) {}
void PauseOpenSLES(void *device, int value) {}
bool cloudIsBusy() { return false; }
void cloudGetFree() {}
void *cloudGetBufferPtr() { return NULL; }
int cloudGetBufferLen() { return 0; }
void *cloudModFind(const char *name) { return NULL; }
void cloudModReset(const char *name) {}
void cloudModAddWatch(const char *name) {}
void cloudStartCheckMod(const char *name) {}
bool cloudStartDownload(const char *name) { return false; }
void cloudStartUpload(const char *name, const char *type, void *data, int size) {}
void scmainUpdate() {}
}


// TouchSense's methods keep no state here, but the callers go through instance()
TouchSense *TouchSense::instance()
{
    static char storage[sizeof(TouchSense)];
    return (TouchSense *)storage;
}
bool TouchSense::playBuiltinEffect(int level, int effectIndex, int delay, int priority) { return false; }
bool TouchSense::startContinuousBuiltinEffect(int level, int effectIndex, int delay, int priority) { return false; }
void TouchSense::stopContinuousEffect() {}
void TouchSense::setHapticsLevel(int level) {}

int OS_ServiceAppCommand(const char *cmd, const char *args) { return 0; }
int OS_ServiceAppCommandValue(const char *cmd, const char *args) { return 0; }
void OS_ServiceRateApp(const char *appId) {}
void OS_ServiceOpenLink(const char *link) {}
bool OS_ServiceIsWifiAvailable() { return false; }
bool OS_ServiceIsNetworkAvailable() { return false; }

bool IsSCSignedIn() { return false; }
void EnterSocialCLub() {}
void SetJNEEnvFunc(void *(*func)()) {}
void *AND_GetJNIFunc() { return NULL; }
void TelemetryDataSend(const char *a, const char *b) {}
void TelemetryDataFlush() {}
void ProfileStatsSend(const char *a, int b) {}

void AND_BillingInit() {}
void AND_BillingUpdate(bool force) {}
void AND_BillingShutdown() {}
void AND_GameServiceInit() {}
void AND_GameServiceShutdown() {}

// no video decoder yet: the callers see a movie that ended at once
void AND_PlayMovie(const char *filename, bool skippable, bool looping, float volume) {}
void AND_PlayMovie(const char *filename, bool skippable, bool looping, int offset, int length, float volume) {}
void AND_MoviePlayInWindow(const char *filename, int x, int y, int width, int height, bool skippable, bool looping,
                           int offset, int length, float volume) {}
void AND_MovieIsSkippable(bool skippable) {}
void AND_StopMovie() {}
int AND_IsMoviePlaying() { return 0; }
void AND_MovieSetText(const char *text, bool displayNow, bool isSubtitle) {}
void AND_MovieClearText(bool isSubtitle) {}
void AND_MovieDisplayText(bool display) {}
void AND_MovieTextScale(int textScale) {}

bool resetPointer;
