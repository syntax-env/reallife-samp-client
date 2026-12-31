// Native iOS UIKit + EAGL (OpenGL ES 2.0) + AVAudioSession + WKWebView CEF Overlay.
// Zero binary hooks — boots the decompiled GTA:SA v2.10 engine + shared port/samp/ directly.

#import <AVFoundation/AVFoundation.h>
#import <CoreText/CoreText.h>
#import <OpenGLES/EAGL.h>
#import <OpenGLES/ES2/gl.h>
#import <OpenGLES/ES2/glext.h>
#import <QuartzCore/QuartzCore.h>
#import <UIKit/UIKit.h>
#import <WebKit/WebKit.h>
#if defined(RL_HAS_FLUTTER_HEADERS)
#import <Flutter/Flutter.h>
#endif

#include <arpa/inet.h>
#include <execinfo.h>
#include <fcntl.h>
#include <mach-o/dyld.h>
#include <mach/mach.h>
#include <netdb.h>
#include <netinet/in.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>
#include <string>

static int g_logFd = -1;
static unsigned char g_altSigStack[65536];

static void IosWriteStr(int fd, const char *s)
{
    if (fd >= 0 && s) write(fd, s, strlen(s));
}

static void IosWriteHex(int fd, uintptr_t v)
{
    char buf[2 + sizeof(uintptr_t) * 2];
    buf[0] = '0';
    buf[1] = 'x';
    static const char kHex[] = "0123456789abcdef";
    for (int i = (int)(sizeof(uintptr_t) * 2) - 1; i >= 0; --i) {
        buf[2 + i] = kHex[v & 0xFu];
        v >>= 4;
    }
    write(fd, buf, sizeof(buf));
}

static void IosWriteDec(int fd, int v)
{
    char buf[16];
    int pos = 0;
    if (v < 0) {
        buf[pos++] = '-';
        v = -v;
    }
    char rev[16];
    int rlen = 0;
    do {
        rev[rlen++] = (char)('0' + (v % 10));
        v /= 10;
    } while (v > 0 && rlen < 15);
    while (rlen > 0) buf[pos++] = rev[--rlen];
    write(fd, buf, (size_t)pos);
}

static void IosCrashSignalHandler(int sig, siginfo_t *info, void *uap)
{
    (void)uap;
    if (g_logFd >= 0) {
        IosWriteStr(g_logFd, "\n[GTASA-iOS] FATAL SIGNAL CAUGHT: sig=");
        IosWriteDec(g_logFd, sig);
        IosWriteStr(g_logFd, " code=");
        IosWriteDec(g_logFd, info ? info->si_code : 0);
        IosWriteStr(g_logFd, " addr=");
        IosWriteHex(g_logFd, info ? (uintptr_t)info->si_addr : 0);
        IosWriteStr(g_logFd, " slide=");
        IosWriteHex(g_logFd, (uintptr_t)_dyld_get_image_vmaddr_slide(0));
        IosWriteStr(g_logFd, "\n");
        void *frames[48];
        int n = backtrace(frames, 48);
        backtrace_symbols_fd(frames, n, g_logFd);
        fsync(g_logFd);
    }
    signal(sig, SIG_DFL);
    raise(sig);
}

static void InstallIosCrashHandlers()
{
    stack_t ss{};
    ss.ss_sp = g_altSigStack;
    ss.ss_size = sizeof(g_altSigStack);
    ss.ss_flags = 0;
    sigaltstack(&ss, nullptr);

    struct sigaction sa{};
    sa.sa_sigaction = IosCrashSignalHandler;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = SA_SIGINFO | SA_ONSTACK | SA_RESETHAND;

    const int sigs[] = { SIGSEGV, SIGBUS, SIGABRT, SIGILL, SIGFPE, SIGTRAP };
    for (int s : sigs) {
        sigaction(s, &sa, nullptr);
    }
    signal(SIGPIPE, SIG_IGN);
}

static void IosUncaughtExceptionHandler(NSException *exception)
{
    if (g_logFd >= 0) {
        NSString *msg = [NSString stringWithFormat:
            @"\n[GTASA-iOS] UNCAUGHT NSException: %@ — %@\n%@\n",
            exception.name ?: @"(null)",
            exception.reason ?: @"(null)",
            [exception.callStackSymbols componentsJoinedByString:@"\n"] ?: @""];
        const char *utf8 = msg.UTF8String;
        if (utf8) write(g_logFd, utf8, strlen(utf8));
        fsync(g_logFd);
    }
}

static void InitIosFileLogging()
{
    NSArray<NSString *> *docs = NSSearchPathForDirectoriesInDomains(NSDocumentDirectory, NSUserDomainMask, YES);
    NSString *docsDir = docs.firstObject;
    if (!docsDir) return;
    NSString *logPath = [docsDir stringByAppendingPathComponent:@"gtasa_ios.log"];
    NSString *prevPath = [docsDir stringByAppendingPathComponent:@"gtasa_ios_prev.log"];

    // Preserve previous session's log before truncating so Crash Log tab can display it after a crash.
    NSFileManager *fm = [NSFileManager defaultManager];
    if ([fm fileExistsAtPath:logPath]) {
        NSDictionary *attrs = [fm attributesOfItemAtPath:logPath error:nil];
        unsigned long long sz = [attrs fileSize];
        if (sz > 0) {
            [fm removeItemAtPath:prevPath error:nil];
            [fm moveItemAtPath:logPath toPath:prevPath error:nil];
        }
    }

    int fd = open(logPath.UTF8String, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd >= 0) {
        g_logFd = fd;
        dup2(fd, STDOUT_FILENO);
        dup2(fd, STDERR_FILENO);
        setvbuf(stdout, NULL, _IONBF, 0);
        setvbuf(stderr, NULL, _IONBF, 0);
        printf("[GTASA-iOS] Log initialized: %s\n", logPath.UTF8String);
    }
    NSSetUncaughtExceptionHandler(&IosUncaughtExceptionHandler);
    InstallIosCrashHandlers();
}

#ifdef SAMP_BUILD
#include "reallife/OmpCefHandshake.h"
#include "ui/SampOverlay.h"
#endif

// Shared with GLES2/gl2.h FBO-0 redirect macro
extern "C" GLuint g_iosDefaultFBO = 0;

// Implemented in IOSBridge.cpp
extern "C" {
void IOS_PushEvent(int type, int a, int b);
void IOS_DispatchTouch(int actionType, int trackNum, int x, int y);
void IOS_DispatchTextUtf8(const char *utf8);
void IOS_DispatchSpecialKey(int keyKind);
void IOS_RunGameThread(const char *dataDir, int width, int height);
}

// NVEventType values matching nv_event.h
enum {
    IOS_NV_EVENT_QUIT = 1,
    IOS_NV_EVENT_WINDOW_SIZE = 2,
    IOS_NV_EVENT_RESUME = 3,
    IOS_NV_EVENT_PAUSE = 4,
};

@interface GTASAGLView : UIView
@property (nonatomic, assign) CGFloat renderScale;
@end

static constexpr int kIOSMaxTouchSlots = 10;

@implementation GTASAGLView {
    UITouch *_slots[kIOSMaxTouchSlots];
}

+ (Class)layerClass {
    return [CAEAGLLayer class];
}

- (instancetype)initWithFrame:(CGRect)frame {
    self = [super initWithFrame:frame];
    if (self) {
        self.multipleTouchEnabled = YES;
        self.userInteractionEnabled = YES;
        self.backgroundColor = [UIColor blackColor];
        CGFloat scale = [UIScreen mainScreen].nativeScale;
        if (scale < 1.0) scale = 1.0;
        if (scale > 2.0) scale = 2.0; // Cap at 2x for 60 FPS on high-DPI iPhones
        self.renderScale = scale;
        self.contentScaleFactor = scale;
        CAEAGLLayer *glLayer = (CAEAGLLayer *)self.layer;
        glLayer.opaque = YES;
        glLayer.contentsScale = scale;
        glLayer.drawableProperties = @{
            kEAGLDrawablePropertyRetainedBacking: @NO,
            kEAGLDrawablePropertyColorFormat: kEAGLColorFormatRGBA8,
        };
        for (int i = 0; i < kIOSMaxTouchSlots; ++i) {
            _slots[i] = nil;
        }
    }
    return self;
}

- (int)slotForTouch:(UITouch *)touch allocate:(BOOL)allocate {
    for (int i = 0; i < kIOSMaxTouchSlots; ++i) {
        if (_slots[i] == touch) return i;
    }
    if (!allocate) return -1;
    for (int i = 0; i < kIOSMaxTouchSlots; ++i) {
        if (_slots[i] == nil) {
            _slots[i] = touch;
            return i;
        }
    }
    return -1;
}

- (void)releaseSlot:(int)slot {
    if (slot >= 0 && slot < kIOSMaxTouchSlots) _slots[slot] = nil;
}

- (void)dispatchTouches:(NSSet<UITouch *> *)touches action:(int)actionType {
    CGFloat scale = self.renderScale;
    for (UITouch *touch in touches) {
        int slot = [self slotForTouch:touch allocate:(actionType == 2)];
        if (slot < 0) continue;
        CGPoint pt = [touch locationInView:self];
        int px = (int)(pt.x * scale);
        int py = (int)(pt.y * scale);
        IOS_DispatchTouch(actionType, slot, px, py);
        if (actionType == 1 || actionType == 4) {
            [self releaseSlot:slot];
        }
    }
}

- (void)touchesBegan:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event {
    [self dispatchTouches:touches action:2]; // NV_MULTITOUCH_DOWN
}
- (void)touchesMoved:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event {
    [self dispatchTouches:touches action:3]; // NV_MULTITOUCH_MOVE
}
- (void)touchesEnded:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event {
    [self dispatchTouches:touches action:1]; // NV_MULTITOUCH_UP
}
- (void)touchesCancelled:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event {
    [self dispatchTouches:touches action:4]; // NV_MULTITOUCH_CANCEL
}

@end

// Hidden UITextField for iOS soft keyboard input into SampOverlay chat/dialogs
@interface GTASAKeyboardField : UITextField
@property (nonatomic, assign) BOOL backspaceHandledByDelegate;
@end

@implementation GTASAKeyboardField
- (void)deleteBackward {
    self.backspaceHandledByDelegate = NO;
    [super deleteBackward];
    if (!self.backspaceHandledByDelegate) {
        IOS_DispatchSpecialKey(1); // Backspace fallback when text was empty
    }
    self.backspaceHandledByDelegate = NO;
    // Always keep a single space in the hidden UITextField so subsequent Backspace taps fire reliably
    self.text = @" ";
}
@end

@interface RealLifeViewController : UIViewController <UITextFieldDelegate, WKNavigationDelegate>
@property (nonatomic, strong) GTASAGLView *glView;
@property (nonatomic, strong) WKWebView *cefWebView;
@property (nonatomic, strong) UILabel *cefStatusLabel;
@property (nonatomic, strong) GTASAKeyboardField *keyboardField;
@property (nonatomic, strong) NSTimer *cefTimer;
@property (nonatomic, assign) BOOL cefNavigated;
@property (nonatomic, assign) BOOL softKeyboardVisible;
@end

static RealLifeViewController *g_rootVC = nil;
static EAGLContext *g_eaglContext = nil;
static GLuint g_colorRB = 0;
static GLuint g_depthStencilRB = 0;
static GLint g_fbWidth = 0;
static GLint g_fbHeight = 0;
static pthread_t g_gameThread;
static BOOL g_gameThreadStarted = NO;

struct GameThreadArgs {
    std::string dataDir;
    int width;
    int height;
};

static void *GameThreadMain(void *arg)
{
    @autoreleasepool {
        // Re-install crash signal handlers after FlutterEngine teardown so Dart VM
        // cannot leave overridden handlers swallowing game-thread faults.
        InstallIosCrashHandlers();
        GameThreadArgs *a = (GameThreadArgs *)arg;
        std::string dir = a->dataDir;
        int w = a->width;
        int h = a->height;
        delete a;
        IOS_RunGameThread(dir.c_str(), w, h);
    }
    return NULL;
}

@implementation RealLifeViewController

- (BOOL)prefersStatusBarHidden { return YES; }
- (BOOL)prefersHomeIndicatorAutoHidden { return YES; }
- (UIInterfaceOrientationMask)supportedInterfaceOrientations {
    return UIInterfaceOrientationMaskLandscape;
}

- (void)viewDidLoad {
    [super viewDidLoad];
    self.view.backgroundColor = [UIColor blackColor];

    self.glView = [[GTASAGLView alloc] initWithFrame:self.view.bounds];
    self.glView.autoresizingMask = UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight;
    [self.view addSubview:self.glView];

    // Transparent WKWebView overlay for Aurora / OMP CEF (http://127.0.0.1:<port>/__cef_host.html)
    WKWebViewConfiguration *cfg = [[WKWebViewConfiguration alloc] init];
    cfg.allowsInlineMediaPlayback = YES;
    if (@available(iOS 10.0, *)) {
        cfg.mediaTypesRequiringUserActionForPlayback = WKAudiovisualMediaTypeNone;
    }
    // Match Android WebView 1:1 viewport so CEF pages never shrink to iOS's 980px default or auto-zoom on input focus.
    NSString *viewportJS =
        @"(function(){var head=document.head||document.documentElement;if(!head)return;"
        @"var vp=document.querySelector('meta[name=\"viewport\"]');"
        @"if(!vp){vp=document.createElement('meta');vp.name='viewport';head.appendChild(vp);}"
        @"vp.content='width=device-width, initial-scale=1.0, minimum-scale=1.0, maximum-scale=1.0, user-scalable=no, viewport-fit=cover';"
        @"})();";
    WKUserScript *vpScript = [[WKUserScript alloc] initWithSource:viewportJS
                                                    injectionTime:WKUserScriptInjectionTimeAtDocumentEnd
                                                 forMainFrameOnly:NO];
    [cfg.userContentController addUserScript:vpScript];

    self.cefWebView = [[WKWebView alloc] initWithFrame:self.view.bounds configuration:cfg];
    self.cefWebView.autoresizingMask = UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight;
    self.cefWebView.navigationDelegate = self;
    self.cefWebView.opaque = NO;
    self.cefWebView.backgroundColor = [UIColor clearColor];
    self.cefWebView.scrollView.backgroundColor = [UIColor clearColor];
    self.cefWebView.scrollView.bounces = NO;
    self.cefWebView.scrollView.scrollEnabled = NO;
    self.cefWebView.scrollView.minimumZoomScale = 1.0;
    self.cefWebView.scrollView.maximumZoomScale = 1.0;
    self.cefWebView.scrollView.zoomScale = 1.0;
    self.cefWebView.scrollView.showsHorizontalScrollIndicator = NO;
    self.cefWebView.scrollView.showsVerticalScrollIndicator = NO;
    if (@available(iOS 11.0, *)) {
        self.cefWebView.scrollView.contentInsetAdjustmentBehavior = UIScrollViewContentInsetAdjustmentNever;
    }
    self.cefWebView.hidden = YES;
    self.cefWebView.userInteractionEnabled = NO;
    [self.view addSubview:self.cefWebView];

    // Hidden text field for native iOS soft keyboard
    self.keyboardField = [[GTASAKeyboardField alloc] initWithFrame:CGRectMake(-100, -100, 10, 10)];
    self.keyboardField.autocorrectionType = UITextAutocorrectionTypeNo;
    self.keyboardField.autocapitalizationType = UITextAutocapitalizationTypeNone;
    self.keyboardField.spellCheckingType = UITextSpellCheckingTypeNo;
    self.keyboardField.returnKeyType = UIReturnKeySend;
    self.keyboardField.delegate = self;
    [self.view addSubview:self.keyboardField];

    self.cefTimer = [NSTimer scheduledTimerWithTimeInterval:0.05
                                                     target:self
                                                   selector:@selector(pollCefAndKeyboard)
                                                   userInfo:nil
                                                    repeats:YES];
}

- (void)viewDidLayoutSubviews {
    [super viewDidLayoutSubviews];
    self.glView.frame = self.view.bounds;
    self.cefWebView.frame = self.view.bounds;
}

- (void)showCefDebugBanner:(NSString *)msg {
    if (!self.cefStatusLabel) {
        self.cefStatusLabel = [[UILabel alloc] initWithFrame:CGRectMake(12, self.view.bounds.size.height - 34, self.view.bounds.size.width - 24, 24)];
        self.cefStatusLabel.font = [UIFont monospacedSystemFontOfSize:11 weight:UIFontWeightMedium];
        self.cefStatusLabel.textColor = [UIColor colorWithRed:1.0 green:0.85 blue:0.4 alpha:1.0];
        self.cefStatusLabel.backgroundColor = [UIColor colorWithWhite:0.0 alpha:0.65];
        self.cefStatusLabel.layer.cornerRadius = 4;
        self.cefStatusLabel.clipsToBounds = YES;
        self.cefStatusLabel.autoresizingMask = UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleTopMargin;
        [self.view addSubview:self.cefStatusLabel];
    }
    self.cefStatusLabel.text = [NSString stringWithFormat:@" %@ ", msg];
    self.cefStatusLabel.hidden = NO;
    [self.view bringSubviewToFront:self.cefStatusLabel];
}

- (void)webView:(WKWebView *)webView didFinishNavigation:(WKNavigation *)navigation {
    printf("[GTASA-iOS] WKWebView CEF didFinishNavigation: %s (frame=%.0fx%.0f)\n",
           webView.URL.absoluteString.UTF8String ?: "",
           webView.frame.size.width, webView.frame.size.height);
    if (self.cefStatusLabel) self.cefStatusLabel.hidden = YES;
}

- (void)webView:(WKWebView *)webView didFailProvisionalNavigation:(WKNavigation *)navigation withError:(NSError *)error {
    NSString *desc = error.localizedDescription ?: @"unknown";
    printf("[GTASA-iOS] WKWebView CEF didFailProvisionalNavigation: %s\n", desc.UTF8String);
    [self showCefDebugBanner:[NSString stringWithFormat:@"WKWebView err: %@", desc]];
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(1 * NSEC_PER_SEC)), dispatch_get_main_queue(), ^{
        self.cefNavigated = NO;
    });
}

- (void)webView:(WKWebView *)webView didFailNavigation:(WKNavigation *)navigation withError:(NSError *)error {
    NSString *desc = error.localizedDescription ?: @"unknown";
    printf("[GTASA-iOS] WKWebView CEF didFailNavigation: %s\n", desc.UTF8String);
    [self showCefDebugBanner:[NSString stringWithFormat:@"WKWebView nav err: %@", desc]];
}

- (void)webViewWebContentProcessDidTerminate:(WKWebView *)webView {
    printf("[GTASA-iOS] WKWebView CEF content process terminated — reloading\n");
    [webView reload];
}

- (void)pollCefAndKeyboard {
#ifdef SAMP_BUILD
    static std::string s_lastCefUrl;
    if (!OmpCefHandshake::IsResourcesReady()) {
        if (self.cefNavigated) {
            self.cefNavigated = NO;
            s_lastCefUrl.clear();
            self.cefWebView.userInteractionEnabled = NO;
            self.cefWebView.hidden = YES;
            [self.cefWebView loadRequest:[NSURLRequest requestWithURL:[NSURL URLWithString:@"about:blank"]]];
        }
    } else {
        std::string urlStr = OmpCefHandshake::GetLocalHostUrl();
        if (!urlStr.empty() && (!self.cefNavigated || urlStr != s_lastCefUrl)) {
            self.cefNavigated = YES;
            s_lastCefUrl = urlStr;
            NSURL *url = [NSURL URLWithString:[NSString stringWithUTF8String:urlStr.c_str()]];
            if (url) {
                self.cefWebView.frame = self.view.bounds;
                self.cefWebView.hidden = NO;
                [self.view bringSubviewToFront:self.cefWebView];
                [self.cefWebView loadRequest:[NSURLRequest requestWithURL:url]];
                printf("[GTASA-iOS] WKWebView CEF navigating to %s (frame=%.0fx%.0f)\n",
                       urlStr.c_str(), self.cefWebView.frame.size.width, self.cefWebView.frame.size.height);
            }
        }
    }
    if (self.cefNavigated) {
        BOOL menuOpen = OmpCefHandshake::IsGameMenuActive() ? YES : NO;
        BOOL overlayModal = SampOverlay::IsInputCaptured() ? YES : NO;
        BOOL hideWeb = (menuOpen || overlayModal) ? YES : NO;
        if (self.cefWebView.hidden != hideWeb) {
            self.cefWebView.hidden = hideWeb;
        }
        BOOL wantFocus = (!hideWeb && OmpCefHandshake::HasFocusedBrowser()) ? YES : NO;
        if (self.cefWebView.userInteractionEnabled != wantFocus) {
            self.cefWebView.userInteractionEnabled = wantFocus;
        }
    }
    // Auto-show soft keyboard when SA-MP chat OR input/password dialog is open
    BOOL wantKb = SampOverlay::NeedsSoftKeyboard() ? YES : NO;
    if (wantKb && !self.softKeyboardVisible) {
        self.softKeyboardVisible = YES;
        self.keyboardField.returnKeyType = UIReturnKeySend;
        self.keyboardField.autocorrectionType = UITextAutocorrectionTypeNo;
        self.keyboardField.autocapitalizationType = UITextAutocapitalizationTypeNone;
        self.keyboardField.text = @" ";
        [self.keyboardField becomeFirstResponder];
    } else if (!wantKb && self.softKeyboardVisible) {
        self.softKeyboardVisible = NO;
        [self.keyboardField resignFirstResponder];
    }
#endif
}

- (BOOL)textField:(UITextField *)textField shouldChangeCharactersInRange:(NSRange)range replacementString:(NSString *)string {
    // On iOS 14+, tapping Backspace on a non-empty UITextField (our sentinel @" ") routes directly
    // here with range.length > 0 && string.length == 0 without calling -[UITextField deleteBackward].
    if (string.length == 0 && range.length > 0) {
        if ([textField isKindOfClass:[GTASAKeyboardField class]]) {
            ((GTASAKeyboardField *)textField).backspaceHandledByDelegate = YES;
        }
        IOS_DispatchSpecialKey(1); // Backspace
    } else if (string.length > 0) {
        IOS_DispatchTextUtf8(string.UTF8String);
    }
    textField.text = @" "; // Keep non-empty so subsequent Backspace taps always fire
    return NO;
}

- (BOOL)textFieldShouldReturn:(UITextField *)textField {
    IOS_DispatchSpecialKey(2); // Enter
    [textField resignFirstResponder];
    self.softKeyboardVisible = NO;
    return NO;
}

- (BOOL)directoryHasGameData:(NSString *)dir {
    NSFileManager *fm = [NSFileManager defaultManager];
    NSArray<NSString *> *entries = [fm contentsOfDirectoryAtPath:dir error:nil];
    if (!entries || entries.count == 0) return NO;

    BOOL hasSamp = NO, hasData = NO, hasTexdb = NO, hasModels = NO;
    for (NSString *e in entries) {
        NSString *low = e.lowercaseString;
        if ([low isEqualToString:@"samp"]) hasSamp = YES;
        else if ([low isEqualToString:@"data"]) hasData = YES;
        else if ([low isEqualToString:@"texdb"]) hasTexdb = YES;
        else if ([low isEqualToString:@"models"]) hasModels = YES;
    }
    return (hasSamp || hasData) && (hasTexdb || hasModels);
}

- (NSString *)findGameDataDirectory {
    NSFileManager *fm = [NSFileManager defaultManager];
    NSArray<NSString *> *docs = NSSearchPathForDirectoriesInDomains(NSDocumentDirectory, NSUserDomainMask, YES);
    NSString *docsDir = docs.firstObject;

    // Create a helpful README in Documents/ so the RealLifeSA folder appears immediately in iOS Files app
    if (docsDir) {
        NSString *readmePath = [docsDir stringByAppendingPathComponent:@"PUT_GAME_DATA_HERE.txt"];
        if (![fm fileExistsAtPath:readmePath]) {
            NSString *msg = @"Copy your GTA:SA + SAMP game data files (SAMP/, models/, data/, texdb/, anim/, audio/, text/) into this folder via the iOS Files app or Finder/iTunes File Sharing, then relaunch RealLifeSA.\n";
            [msg writeToFile:readmePath atomically:YES encoding:NSUTF8StringEncoding error:nil];
        }
    }

    // 1. Check Documents/ directly
    if (docsDir && [self directoryHasGameData:docsDir]) {
        NSArray<NSString *> *entries = [fm contentsOfDirectoryAtPath:docsDir error:nil];
        printf("[GTASA-iOS] Found game data in Documents/: %s (entries: %s)\n",
               docsDir.UTF8String, [[entries componentsJoinedByString:@", "] UTF8String]);
        BOOL hasText = NO, hasTexdb = NO;
        for (NSString *e in entries) {
            NSString *low = e.lowercaseString;
            if ([low isEqualToString:@"text"]) hasText = YES;
            else if ([low isEqualToString:@"texdb"]) hasTexdb = YES;
        }
        if (!hasText) {
            printf("[GTASA-iOS] WARNING: Missing 'text/' folder (e.g. text/american.gxt) in Documents/!\n");
        }
        if (!hasTexdb) {
            printf("[GTASA-iOS] WARNING: Missing 'texdb/' folder in Documents/!\n");
        }
        return docsDir;
    }

    // 2. Check 1-level subdirectories of Documents/ (e.g. Documents/data-Iphone/ or Documents/gamedata/)
    if (docsDir) {
        NSArray<NSString *> *subs = [fm contentsOfDirectoryAtPath:docsDir error:nil];
        for (NSString *sub in subs) {
            NSString *full = [docsDir stringByAppendingPathComponent:sub];
            BOOL isDir = NO;
            if ([fm fileExistsAtPath:full isDirectory:&isDir] && isDir) {
                if ([self directoryHasGameData:full]) {
                    printf("[GTASA-iOS] Found game data in subfolder: %s\n", full.UTF8String);
                    return full;
                }
            }
        }
    }

    // 3. Check bundled gamedata/
    NSString *bundleData = [[[NSBundle mainBundle] resourcePath] stringByAppendingPathComponent:@"gamedata"];
    if (bundleData && [self directoryHasGameData:bundleData]) {
        printf("[GTASA-iOS] Found game data in app bundle: %s\n", bundleData.UTF8String);
        return bundleData;
    }

    printf("[GTASA-iOS] No game data found in Documents/ (%s)\n", docsDir ? docsDir.UTF8String : "null");
    return nil;
}

- (void)viewDidAppear:(BOOL)animated {
    [super viewDidAppear:animated];
    if ([AVAudioSession sharedInstance].recordPermission == AVAudioSessionRecordPermissionUndetermined) {
        [[AVAudioSession sharedInstance] requestRecordPermission:^(BOOL granted) {
            printf("[GTASA-iOS] Startup mic permission: %s\n", granted ? "granted" : "denied");
        }];
    }
    if (g_gameThreadStarted) return;

    NSString *dataDir = [self findGameDataDirectory];
    if (!dataDir) {
        UIAlertController *alert = [UIAlertController
            alertControllerWithTitle:@"Game Data Required"
                             message:@"Copy your GTA:SA + SA-MP game data (SAMP/, models/, data/, texdb/, anim/, audio/, text/) into:\n\nOn My iPhone → RealLifeSA\n\nvia the Files app (or Finder/iTunes), then tap Retry."
                      preferredStyle:UIAlertControllerStyleAlert];
        [alert addAction:[UIAlertAction actionWithTitle:@"Retry"
                                                  style:UIAlertActionStyleDefault
                                                handler:^(UIAlertAction * _Nonnull action) {
            [self viewDidAppear:NO];
        }]];
        [self presentViewController:alert animated:YES completion:nil];
        return;
    }

    g_gameThreadStarted = YES;
    [self.view layoutIfNeeded];
    self.glView.frame = self.view.bounds;
    CGSize sz = self.glView.bounds.size;
    CGFloat scale = self.glView.renderScale;
    int pxW = (int)(sz.width * scale);
    int pxH = (int)(sz.height * scale);
    if (pxW < pxH) { int tmp = pxW; pxW = pxH; pxH = tmp; }
    printf("[GTASA-iOS] RealLifeViewController viewDidAppear: data=%s bounds=%.0fx%.0f scale=%.1f px=%dx%d\n",
           dataDir.UTF8String, sz.width, sz.height, scale, pxW, pxH);

    GameThreadArgs *args = new GameThreadArgs();
    args->dataDir = std::string(dataDir.UTF8String);
    args->width = pxW > 0 ? pxW : 1280;
    args->height = pxH > 0 ? pxH : 720;

    pthread_attr_t attr;
    pthread_attr_init(&attr);
    pthread_attr_setstacksize(&attr, 8 * 1024 * 1024); // 8 MB stack for engine + Lua/CEF/RakNet
    pthread_create(&g_gameThread, &attr, GameThreadMain, args);
    pthread_attr_destroy(&attr);
}

@end

// --- C Bridge called by IOSBridge.cpp ---

static volatile bool g_iosInBackground = false;

extern "C" bool IOS_EGLInit(int *outW, int *outH)
{
    // If FBO is already initialized (e.g. app resume), return immediately without
    // touching EAGLContext on the main thread (prevents cross-thread context races).
    if (g_eaglContext && g_iosDefaultFBO != 0 && g_fbWidth > 0 && g_fbHeight > 0) {
        if (outW) *outW = g_fbWidth;
        if (outH) *outH = g_fbHeight;
        return true;
    }

    __block bool ok = false;
    void (^setupBlock)(void) = ^{
        if (!g_eaglContext) {
            g_eaglContext = [[EAGLContext alloc] initWithAPI:kEAGLRenderingAPIOpenGLES2];
            if (!g_eaglContext) {
                printf("[GTASA-iOS] Failed to create EAGLContext (ES2)\n");
                return;
            }
        }
        if (![EAGLContext setCurrentContext:g_eaglContext]) {
            printf("[GTASA-iOS] setCurrentContext failed during IOS_EGLInit\n");
            return;
        }

        if (g_iosDefaultFBO == 0) {
            glGenFramebuffers(1, &g_iosDefaultFBO);
            glBindFramebuffer(GL_FRAMEBUFFER, g_iosDefaultFBO);

            glGenRenderbuffers(1, &g_colorRB);
            glBindRenderbuffer(GL_RENDERBUFFER, g_colorRB);

            CAEAGLLayer *layer = (CAEAGLLayer *)g_rootVC.glView.layer;
            if (![g_eaglContext renderbufferStorage:GL_RENDERBUFFER fromDrawable:layer]) {
                printf("[GTASA-iOS] renderbufferStorage:fromDrawable failed\n");
                [EAGLContext setCurrentContext:nil];
                return;
            }
            glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, g_colorRB);

            glGetRenderbufferParameteriv(GL_RENDERBUFFER, GL_RENDERBUFFER_WIDTH, &g_fbWidth);
            glGetRenderbufferParameteriv(GL_RENDERBUFFER, GL_RENDERBUFFER_HEIGHT, &g_fbHeight);

            glGenRenderbuffers(1, &g_depthStencilRB);
            glBindRenderbuffer(GL_RENDERBUFFER, g_depthStencilRB);
            glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8_OES, g_fbWidth, g_fbHeight);
            glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, g_depthStencilRB);
            glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_STENCIL_ATTACHMENT, GL_RENDERBUFFER, g_depthStencilRB);

            GLenum status = glCheckFramebufferStatus(GL_FRAMEBUFFER);
            if (status != GL_FRAMEBUFFER_COMPLETE) {
                printf("[GTASA-iOS] Incomplete default FBO: 0x%X (size=%dx%d)\n", status, g_fbWidth, g_fbHeight);
                [EAGLContext setCurrentContext:nil];
                return;
            }
            printf("[GTASA-iOS] EAGL initialized: FBO=%u size=%dx%d\n", g_iosDefaultFBO, g_fbWidth, g_fbHeight);
        }

        [EAGLContext setCurrentContext:nil];
        ok = true;
    };

    if ([NSThread isMainThread]) {
        setupBlock();
    } else {
        dispatch_sync(dispatch_get_main_queue(), setupBlock);
    }

    if (ok) {
        if (outW) *outW = g_fbWidth;
        if (outH) *outH = g_fbHeight;
    }
    return ok;
}

extern "C" void IOS_EGLMakeCurrent()
{
    if (g_eaglContext) {
        [EAGLContext setCurrentContext:g_eaglContext];
        if (g_iosDefaultFBO) {
            glBindFramebuffer(GL_FRAMEBUFFER, g_iosDefaultFBO);
        }
    }
}

extern "C" void IOS_EGLUnmakeCurrent()
{
    [EAGLContext setCurrentContext:nil];
}

extern "C" void IOS_EGLSwapBuffers()
{
    if (g_iosInBackground) {
        // Park the game thread while backgrounded so no GL/Metal command buffers
        // are submitted in the background (avoids kIOGPUCommandBufferCallbackErrorBackgroundExecutionNotPermitted).
        while (g_iosInBackground) {
            usleep(16000);
        }
        return;
    }
    if (g_eaglContext && g_colorRB) {
        glBindRenderbuffer(GL_RENDERBUFFER, g_colorRB);
        [g_eaglContext presentRenderbuffer:GL_RENDERBUFFER];
    }
}

extern "C" void IOS_SetIdleTimerDisabled(bool disabled)
{
    dispatch_async(dispatch_get_main_queue(), ^{
        [UIApplication sharedApplication].idleTimerDisabled = disabled ? YES : NO;
    });
}

extern "C" void IOS_ShowSoftKeyboard(bool show)
{
    dispatch_async(dispatch_get_main_queue(), ^{
        if (!g_rootVC) return;
        g_rootVC.softKeyboardVisible = show ? YES : NO;
        if (show) {
            g_rootVC.keyboardField.text = @" ";
            [g_rootVC.keyboardField becomeFirstResponder];
        } else {
            [g_rootVC.keyboardField resignFirstResponder];
        }
    });
}

extern "C" bool IOS_IsSoftKeyboardVisible()
{
    return g_rootVC ? (g_rootVC.softKeyboardVisible ? true : false) : false;
}

// --- Pre-boot Launcher Helpers & Flutter Bridge ---

static NSString *const kRLPrefNickname = @"RealLifeRP.nickname";
static NSString *const kRLLockedHost   = @"199.119.136.178";
static const NSInteger kRLLockedPort   = 7777;
static NSString *const kRLPrefHost     = @"RealLifeRP.serverHost";
static NSString *const kRLPrefPort     = @"RealLifeRP.serverPort";
static NSString *const kRLPrefFpsLimit = @"RealLifeRP.fpsLimit";
static NSString *const kRLPrefQuality  = @"RealLifeRP.graphicsQuality";
static NSString *const kRLPrefVoice    = @"RealLifeRP.voiceEnabled";

static BOOL RLDirHasGameData(NSString *dir) {
    NSFileManager *fm = [NSFileManager defaultManager];
    NSArray<NSString *> *entries = [fm contentsOfDirectoryAtPath:dir error:nil];
    if (!entries || entries.count == 0) return NO;
    BOOL hasSamp = NO, hasData = NO, hasTexdb = NO, hasModels = NO;
    for (NSString *e in entries) {
        NSString *low = e.lowercaseString;
        if ([low isEqualToString:@"samp"]) hasSamp = YES;
        else if ([low isEqualToString:@"data"]) hasData = YES;
        else if ([low isEqualToString:@"texdb"]) hasTexdb = YES;
        else if ([low isEqualToString:@"models"]) hasModels = YES;
    }
    return (hasSamp || hasData) && (hasTexdb || hasModels);
}

static NSString *RLFindGameDataDir(void) {
    NSFileManager *fm = [NSFileManager defaultManager];
    NSString *docsDir = NSSearchPathForDirectoriesInDomains(NSDocumentDirectory, NSUserDomainMask, YES).firstObject;
    if (docsDir && RLDirHasGameData(docsDir)) return docsDir;
    if (docsDir) {
        NSArray<NSString *> *subs = [fm contentsOfDirectoryAtPath:docsDir error:nil];
        for (NSString *sub in subs) {
            NSString *full = [docsDir stringByAppendingPathComponent:sub];
            BOOL isDir = NO;
            if ([fm fileExistsAtPath:full isDirectory:&isDir] && isDir && RLDirHasGameData(full)) {
                return full;
            }
        }
    }
    NSString *bundleData = [[[NSBundle mainBundle] resourcePath] stringByAppendingPathComponent:@"gamedata"];
    if (bundleData && RLDirHasGameData(bundleData)) return bundleData;
    return nil;
}

static NSString *RLFindSettingsIniPath(NSString *dataDir) {
    if (!dataDir) return nil;
    NSString *sampDir = [dataDir stringByAppendingPathComponent:@"SAMP"];
    BOOL isDir = NO;
    if (![[NSFileManager defaultManager] fileExistsAtPath:sampDir isDirectory:&isDir] || !isDir) {
        sampDir = [dataDir stringByAppendingPathComponent:@"samp"];
    }
    return [sampDir stringByAppendingPathComponent:@"settings.ini"];
}

static void RLLoadSettingsFromIni(NSString *dataDir, NSString **outHost, NSInteger *outPort, NSString **outNick) {
    NSString *iniPath = RLFindSettingsIniPath(dataDir);
    if (!iniPath) return;
    NSString *text = [NSString stringWithContentsOfFile:iniPath encoding:NSUTF8StringEncoding error:nil];
    if (!text) return;
    for (NSString *rawLine in [text componentsSeparatedByCharactersInSet:[NSCharacterSet newlineCharacterSet]]) {
        NSString *line = [rawLine stringByTrimmingCharactersInSet:[NSCharacterSet whitespaceCharacterSet]];
        if (line.length == 0 || [line hasPrefix:@"#"] || [line hasPrefix:@";"] || [line hasPrefix:@"["]) continue;
        NSRange eq = [line rangeOfString:@"="];
        if (eq.location == NSNotFound) continue;
        NSString *k = [[line substringToIndex:eq.location] stringByTrimmingCharactersInSet:[NSCharacterSet whitespaceCharacterSet]].lowercaseString;
        NSString *v = [[line substringFromIndex:eq.location + 1] stringByTrimmingCharactersInSet:[NSCharacterSet whitespaceCharacterSet]];
        if ([k isEqualToString:@"host"] && v.length > 0 && outHost) *outHost = v;
        else if ([k isEqualToString:@"port"] && v.integerValue > 0 && outPort) *outPort = v.integerValue;
        else if ([k isEqualToString:@"name"] && v.length > 0 && outNick) *outNick = v;
    }
}

static void RLWriteSettingsIni(NSString *dataDir, NSString *host, NSInteger port, NSString *nick) {
    NSString *iniPath = RLFindSettingsIniPath(dataDir);
    if (!iniPath) return;
    NSString *parent = [iniPath stringByDeletingLastPathComponent];
    [[NSFileManager defaultManager] createDirectoryAtPath:parent withIntermediateDirectories:YES attributes:nil error:nil];
    NSString *content = [NSString stringWithFormat:
        @"[client]\n"
        @"name = %@\n"
        @"host = %@\n"
        @"port = %ld\n"
        @"online = 1\n",
        nick.length > 0 ? nick : @"Player_RL",
        kRLLockedHost,
        (long)kRLLockedPort];
    [content writeToFile:iniPath atomically:YES encoding:NSUTF8StringEncoding error:nil];
}

static void RLQuerySampServerUdp(NSString *host, NSInteger port,
                                 void (^completion)(BOOL online, NSInteger players, NSInteger maxPlayers,
                                                    NSInteger pingMs, NSString *serverName, NSString *gamemode)) {
    if (host.length == 0 || port <= 0 || port > 65535) {
        if (completion) dispatch_async(dispatch_get_main_queue(), ^{ completion(NO, 0, 500, 0, @"Real Life Roleplay", @"RL-RP"); });
        return;
    }
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{
        BOOL online = NO;
        NSInteger players = 0, maxPlayers = 500, pingMs = 0;
        NSString *srvName = @"Real Life Roleplay";
        NSString *gamemode = @"RL-RP";

        struct addrinfo hints = {}, *res = nullptr;
        hints.ai_family = AF_INET;
        hints.ai_socktype = SOCK_DGRAM;
        char portStr[16];
        snprintf(portStr, sizeof(portStr), "%ld", (long)port);
        if (getaddrinfo(host.UTF8String, portStr, &hints, &res) == 0 && res) {
            int sock = socket(res->ai_family, res->ai_socktype, res->ai_protocol);
            if (sock >= 0) {
                struct timeval tv = {0, 650000}; // 650ms per attempt (3 attempts = ~2s max)
                setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
                struct sockaddr_in *sin = (struct sockaddr_in *)res->ai_addr;
                uint32_t ip = sin->sin_addr.s_addr;
                uint8_t pkt[11];
                pkt[0] = 'S'; pkt[1] = 'A'; pkt[2] = 'M'; pkt[3] = 'P';
                memcpy(&pkt[4], &ip, 4);
                pkt[8] = (uint8_t)(port & 0xFF);
                pkt[9] = (uint8_t)((port >> 8) & 0xFF);
                pkt[10] = 'i';

                for (int attempt = 0; attempt < 3 && !online; ++attempt) {
                    struct timeval t0, t1;
                    gettimeofday(&t0, nullptr);
                    if (sendto(sock, pkt, sizeof(pkt), 0, res->ai_addr, res->ai_addrlen) == sizeof(pkt)) {
                        uint8_t buf[1024];
                        ssize_t n = recvfrom(sock, buf, sizeof(buf), 0, nullptr, nullptr);
                        gettimeofday(&t1, nullptr);
                        if (n > 11 && memcmp(buf, "SAMP", 4) == 0 && buf[10] == 'i') {
                            pingMs = (NSInteger)((t1.tv_sec - t0.tv_sec) * 1000 + (t1.tv_usec - t0.tv_usec) / 1000);
                            if (pingMs < 1) pingMs = 1;
                            size_t off = 11;
                            if (off + 5 <= (size_t)n) {
                                off += 1; // password byte
                                players = (NSInteger)(buf[off] | (buf[off + 1] << 8)); off += 2;
                                maxPlayers = (NSInteger)(buf[off] | (buf[off + 1] << 8)); off += 2;
                                online = YES;
                                if (off + 4 <= (size_t)n) {
                                    uint32_t hlen = (uint32_t)(buf[off] | (buf[off+1]<<8) | (buf[off+2]<<16) | (buf[off+3]<<24));
                                    off += 4;
                                    if (off + hlen <= (size_t)n && hlen > 0) {
                                        NSString *s = [[NSString alloc] initWithBytes:&buf[off] length:hlen encoding:NSUTF8StringEncoding];
                                        if (s) srvName = s;
                                        off += hlen;
                                    }
                                }
                                if (off + 4 <= (size_t)n) {
                                    uint32_t mlen = (uint32_t)(buf[off] | (buf[off+1]<<8) | (buf[off+2]<<16) | (buf[off+3]<<24));
                                    off += 4;
                                    if (off + mlen <= (size_t)n && mlen > 0) {
                                        NSString *s = [[NSString alloc] initWithBytes:&buf[off] length:mlen encoding:NSUTF8StringEncoding];
                                        if (s) gamemode = s;
                                    }
                                }
                            }
                        }
                    }
                }
                close(sock);
            }
            freeaddrinfo(res);
        }
        if (completion) {
            dispatch_async(dispatch_get_main_queue(), ^{
                completion(online, players, maxPlayers, pingMs, srvName, gamemode);
            });
        }
    });
}

// --- UIApplicationDelegate ---

@interface RealLifeAppDelegate : UIResponder <UIApplicationDelegate>
@property (nonatomic, strong) UIWindow *window;
#if defined(RL_HAS_FLUTTER_HEADERS)
@property (nonatomic, strong) FlutterEngine *flutterEngine;
@property (nonatomic, strong) FlutterMethodChannel *launcherChannel;
#endif
@end

@implementation RealLifeAppDelegate

- (NSDictionary *)currentLauncherStateDict {
    NSUserDefaults *ud = [NSUserDefaults standardUserDefaults];
    NSString *dataDir = RLFindGameDataDir();
    NSString *host = kRLLockedHost;
    NSInteger port = kRLLockedPort;
    NSString *nick = [ud stringForKey:kRLPrefNickname] ?: @"Player_RL";
    if (dataDir) {
        RLLoadSettingsFromIni(dataDir, NULL, NULL, &nick);
    }
    NSInteger fpsLimit = [ud integerForKey:kRLPrefFpsLimit];
    if (fpsLimit <= 0) fpsLimit = 60;
    NSString *quality = [ud stringForKey:kRLPrefQuality] ?: @"High";
    BOOL voice = ([ud objectForKey:kRLPrefVoice] != nil) ? [ud boolForKey:kRLPrefVoice] : YES;
    BOOL micGranted = ([AVAudioSession sharedInstance].recordPermission == AVAudioSessionRecordPermissionGranted);

    NSString *docsDir = NSSearchPathForDirectoriesInDomains(NSDocumentDirectory, NSUserDomainMask, YES).firstObject;
    NSString *prevLogPath = docsDir ? [docsDir stringByAppendingPathComponent:@"gtasa_ios_prev.log"] : nil;
    NSString *curLogPath = docsDir ? [docsDir stringByAppendingPathComponent:@"gtasa_ios.log"] : nil;
    NSString *logText = prevLogPath ? [NSString stringWithContentsOfFile:prevLogPath encoding:NSUTF8StringEncoding error:nil] : nil;
    if (logText.length == 0 && curLogPath) {
        logText = [NSString stringWithContentsOfFile:curLogPath encoding:NSUTF8StringEncoding error:nil] ?: @"";
    }
    if (!logText) logText = @"";
    if (logText.length > 16384) {
        logText = [logText substringFromIndex:logText.length - 16384];
    }
    BOOL hadCrash = ([logText rangeOfString:@"FATAL SIGNAL"].location != NSNotFound ||
                     [logText rangeOfString:@"UNCAUGHT NSException"].location != NSNotFound ||
                     [logText rangeOfString:@"MEMORY WARNING"].location != NSNotFound);

    NSString *bundleVer = [[NSBundle mainBundle] objectForInfoDictionaryKey:@"CFBundleShortVersionString"];
    if (![bundleVer isKindOfClass:[NSString class]] || bundleVer.length == 0) {
        bundleVer = @"1.0.12";
    }

    return @{
        @"platform": @"ios",
        @"nickname": nick,
        @"serverHost": host,
        @"serverPort": @(port),
        @"serverName": @"Real Life Roleplay",
        @"gamemode": @"RL-RP",
        @"onlinePlayers": @0,
        @"maxPlayers": @500,
        @"pingMs": @0,
        @"serverOnline": @NO,
        @"dataReady": @(dataDir != nil),
        @"dataDir": dataDir ?: (docsDir ?: @""),
        @"isSyncing": @NO,
        @"syncProgress": @(dataDir != nil ? 1.0 : 0.0),
        @"syncStatus": dataDir ? @"Game data ready" : @"Downloading game data...",
        @"appVersion": bundleVer,
        @"fpsLimit": @(fpsLimit),
        @"graphicsQuality": quality,
        @"voiceEnabled": @(voice),
        @"micPermissionGranted": @(micGranted),
        @"hasCrashLog": @(hadCrash),
        @"crashLog": logText,
    };
}

- (void)launchGameViewController {
    printf("[GTASA-iOS] launchGameViewController: switching from Flutter launcher to RealLifeViewController\n");
    g_rootVC = [[RealLifeViewController alloc] init];
    // Swap rootViewController directly (avoid UIView transitionWithView snapshot racing Flutter Metal vs EAGL).
    self.window.rootViewController = g_rootVC;
    [self.window makeKeyAndVisible];
#if defined(RL_HAS_FLUTTER_HEADERS)
    // Detach and destroy FlutterEngine after VC swap so Metal/Dart RAM (~100+ MB) is freed before GTA:SA boots.
    [self.launcherChannel setMethodCallHandler:nil];
    self.launcherChannel = nil;
    FlutterEngine *eng = self.flutterEngine;
    self.flutterEngine = nil;
    if (eng) {
        dispatch_async(dispatch_get_main_queue(), ^{
            eng.viewController = nil;
            [eng destroyContext];
            printf("[GTASA-iOS] FlutterEngine destroyed cleanly\n");
        });
    }
#endif
}

- (BOOL)application:(UIApplication *)application didFinishLaunchingWithOptions:(NSDictionary *)launchOptions {
    InitIosFileLogging();
#ifdef SAMP_BUILD
    {
        NSString *cacheBase = NSSearchPathForDirectoriesInDomains(NSCachesDirectory, NSUserDomainMask, YES).firstObject;
        if (cacheBase) {
            NSString *cefCacheDir = [cacheBase stringByAppendingPathComponent:@"cef_cache"];
            [[NSFileManager defaultManager] createDirectoryAtPath:cefCacheDir withIntermediateDirectories:YES attributes:nil error:nil];
            OmpCefHandshake::SetCacheDir(cefCacheDir.UTF8String);
        }
    }
#endif

    // Configure AVAudioSession for normal loud game/media loudspeaker output + SampVoice mic capture.
    // IMPORTANT: Do NOT use AVAudioSessionModeVideoChat or VoiceChat — those switch iOS into
    // phone-call audio mode (handset icon volume slider, low-volume earpiece/HFP routing).
    // Acoustic echo cancellation is handled cleanly in software by VoiceAec (320 ms PBFDAF).
    void (^configureGameAudioSession)(void) = ^{
        AVAudioSession *session = [AVAudioSession sharedInstance];
        NSError *err = nil;
        [session setCategory:AVAudioSessionCategoryPlayAndRecord
                        mode:AVAudioSessionModeDefault
                     options:(AVAudioSessionCategoryOptionDefaultToSpeaker |
                              AVAudioSessionCategoryOptionAllowBluetoothA2DP |
                              AVAudioSessionCategoryOptionAllowBluetooth |
                              AVAudioSessionCategoryOptionMixWithOthers)
                       error:&err];
        [session setActive:YES error:&err];
        // Ensure built-in loudspeaker is used when no wired/Bluetooth headset is attached
        BOOL hasExternalOut = NO;
        for (AVAudioSessionPortDescription *outPort in session.currentRoute.outputs) {
            AVAudioSessionPort p = outPort.portType;
            if ([p isEqualToString:AVAudioSessionPortHeadphones] ||
                [p isEqualToString:AVAudioSessionPortBluetoothA2DP] ||
                [p isEqualToString:AVAudioSessionPortBluetoothHFP] ||
                [p isEqualToString:AVAudioSessionPortBluetoothLE] ||
                [p isEqualToString:AVAudioSessionPortUSBAudio]) {
                hasExternalOut = YES;
                break;
            }
        }
        if (!hasExternalOut) {
            [session overrideOutputAudioPort:AVAudioSessionPortOverrideSpeaker error:&err];
        }
    };
    configureGameAudioSession();
    [[NSNotificationCenter defaultCenter]
        addObserverForName:AVAudioSessionRouteChangeNotification
                    object:nil
                     queue:[NSOperationQueue mainQueue]
                usingBlock:^(NSNotification *note) {
                    NSInteger reason = [note.userInfo[AVAudioSessionRouteChangeReasonKey] integerValue];
                    if (reason == AVAudioSessionRouteChangeReasonOldDeviceUnavailable ||
                        reason == AVAudioSessionRouteChangeReasonCategoryChange) {
                        configureGameAudioSession();
                    }
                }];

    self.window = [[UIWindow alloc] initWithFrame:[UIScreen mainScreen].bounds];

#if defined(RL_HAS_FLUTTER_HEADERS)
    self.flutterEngine = [[FlutterEngine alloc] initWithName:@"reallife_launcher"];
    if ([self.flutterEngine run]) {
        FlutterViewController *flutterVC = [[FlutterViewController alloc] initWithEngine:self.flutterEngine nibName:nil bundle:nil];
        self.launcherChannel = [FlutterMethodChannel methodChannelWithName:@"reallife.launcher/bridge"
                                                           binaryMessenger:flutterVC.binaryMessenger];
        __weak typeof(self) weakSelf = self;
        [self.launcherChannel setMethodCallHandler:^(FlutterMethodCall *call, FlutterResult result) {
            __strong typeof(weakSelf) strongSelf = weakSelf;
            if (!strongSelf) { result(nil); return; }
            NSDictionary *args = [call.arguments isKindOfClass:[NSDictionary class]] ? call.arguments : @{};
            NSUserDefaults *ud = [NSUserDefaults standardUserDefaults];

            if ([call.method isEqualToString:@"getInitialState"]) {
                NSDictionary *state = [strongSelf currentLauncherStateDict];
                result(state);
                RLQuerySampServerUdp(state[@"serverHost"], [state[@"serverPort"] integerValue],
                                     ^(BOOL online, NSInteger players, NSInteger maxP, NSInteger ping, NSString *sName, NSString *gm) {
                    [strongSelf.launcherChannel invokeMethod:@"onServerQuery" arguments:@{
                        @"serverOnline": @(online),
                        @"onlinePlayers": @(players),
                        @"maxPlayers": @(maxP),
                        @"pingMs": @(ping),
                        @"serverName": sName ?: @"Real Life Roleplay",
                        @"gamemode": gm ?: @"RL-RP",
                    }];
                });
            } else if ([call.method isEqualToString:@"saveNickname"]) {
                NSString *nick = [args[@"nickname"] isKindOfClass:[NSString class]] ? args[@"nickname"] : @"";
                if (nick.length > 0) {
                    [ud setObject:nick forKey:kRLPrefNickname];
                    NSString *dataDir = RLFindGameDataDir();
                    if (dataDir) {
                        RLWriteSettingsIni(dataDir, kRLLockedHost, kRLLockedPort, nick);
                    }
                }
                result(nil);
            } else if ([call.method isEqualToString:@"saveSettings"]) {
                [ud setObject:kRLLockedHost forKey:kRLPrefHost];
                [ud setInteger:kRLLockedPort forKey:kRLPrefPort];
                if ([args[@"fpsLimit"] respondsToSelector:@selector(integerValue)]) [ud setInteger:[args[@"fpsLimit"] integerValue] forKey:kRLPrefFpsLimit];
                if ([args[@"graphicsQuality"] isKindOfClass:[NSString class]]) [ud setObject:args[@"graphicsQuality"] forKey:kRLPrefQuality];
                if ([args[@"voiceEnabled"] respondsToSelector:@selector(boolValue)]) [ud setBool:[args[@"voiceEnabled"] boolValue] forKey:kRLPrefVoice];
                NSString *dataDir = RLFindGameDataDir();
                if (dataDir) {
                    RLWriteSettingsIni(dataDir, kRLLockedHost, kRLLockedPort,
                                       [ud stringForKey:kRLPrefNickname] ?: @"Player_RL");
                }
                result(nil);
            } else if ([call.method isEqualToString:@"queryServerStatus"]) {
                RLQuerySampServerUdp(kRLLockedHost, kRLLockedPort, ^(BOOL online, NSInteger players, NSInteger maxP, NSInteger ping, NSString *sName, NSString *gm) {
                    result(@{
                        @"serverOnline": @(online),
                        @"onlinePlayers": @(players),
                        @"maxPlayers": @(maxP),
                        @"pingMs": @(ping),
                        @"serverName": sName ?: @"Real Life Roleplay",
                        @"gamemode": gm ?: @"RL-RP",
                    });
                });
            } else if ([call.method isEqualToString:@"syncGameData"]) {
                NSString *dataDir = RLFindGameDataDir();
                [strongSelf.launcherChannel invokeMethod:@"onSyncProgress" arguments:@{
                    @"isSyncing": @NO,
                    @"dataReady": @(dataDir != nil),
                    @"syncProgress": @(dataDir != nil ? 1.0 : 0.0),
                    @"syncStatus": dataDir ? @"Game data verified!" : @"Missing game data in Files → On My iPhone → RealLifeSA",
                }];
                result(nil);
            } else if ([call.method isEqualToString:@"requestMicPermission"]) {
                [[AVAudioSession sharedInstance] requestRecordPermission:^(BOOL granted) {
                    dispatch_async(dispatch_get_main_queue(), ^{ result(@(granted)); });
                }];
            } else if ([call.method isEqualToString:@"clearCache"]) {
                NSString *cacheDir = NSSearchPathForDirectoriesInDomains(NSCachesDirectory, NSUserDomainMask, YES).firstObject;
                if (cacheDir) {
                    NSFileManager *fm = [NSFileManager defaultManager];
                    for (NSString *item in [fm contentsOfDirectoryAtPath:cacheDir error:nil]) {
                        [fm removeItemAtPath:[cacheDir stringByAppendingPathComponent:item] error:nil];
                    }
                }
                [strongSelf.launcherChannel invokeMethod:@"onSyncProgress" arguments:@{@"syncStatus": @"Cache cleared"}];
                result(nil);
            } else if ([call.method isEqualToString:@"openUrl"]) {
                NSString *urlStr = [args[@"url"] isKindOfClass:[NSString class]] ? args[@"url"] : @"";
                NSURL *u = urlStr.length ? [NSURL URLWithString:urlStr] : nil;
                if (u) [[UIApplication sharedApplication] openURL:u options:@{} completionHandler:nil];
                result(nil);
            } else if ([call.method isEqualToString:@"getCrashLog"]) {
                NSString *docsDir = NSSearchPathForDirectoriesInDomains(NSDocumentDirectory, NSUserDomainMask, YES).firstObject;
                NSString *prevPath = docsDir ? [docsDir stringByAppendingPathComponent:@"gtasa_ios_prev.log"] : nil;
                NSString *curPath = docsDir ? [docsDir stringByAppendingPathComponent:@"gtasa_ios.log"] : nil;
                NSString *txt = prevPath ? [NSString stringWithContentsOfFile:prevPath encoding:NSUTF8StringEncoding error:nil] : nil;
                if (txt.length == 0 && curPath) {
                    txt = [NSString stringWithContentsOfFile:curPath encoding:NSUTF8StringEncoding error:nil] ?: @"";
                }
                result(txt ?: @"");
            } else if ([call.method isEqualToString:@"clearCrashLog"]) {
                NSString *docsDir = NSSearchPathForDirectoriesInDomains(NSDocumentDirectory, NSUserDomainMask, YES).firstObject;
                if (docsDir) {
                    NSFileManager *fm = [NSFileManager defaultManager];
                    [fm removeItemAtPath:[docsDir stringByAppendingPathComponent:@"gtasa_ios_prev.log"] error:nil];
                }
                result(nil);
            } else if ([call.method isEqualToString:@"shareCrashLog"]) {
                NSString *text = [args[@"text"] isKindOfClass:[NSString class]] ? args[@"text"] : @"";
                NSString *fname = [args[@"filename"] isKindOfClass:[NSString class]] ? args[@"filename"] : @"RealLifeSA-crash-log.txt";
                if (text.length == 0) {
                    NSString *docsDir = NSSearchPathForDirectoriesInDomains(NSDocumentDirectory, NSUserDomainMask, YES).firstObject;
                    NSString *prevPath = docsDir ? [docsDir stringByAppendingPathComponent:@"gtasa_ios_prev.log"] : nil;
                    NSString *curPath = docsDir ? [docsDir stringByAppendingPathComponent:@"gtasa_ios.log"] : nil;
                    text = prevPath ? [NSString stringWithContentsOfFile:prevPath encoding:NSUTF8StringEncoding error:nil] : nil;
                    if (text.length == 0 && curPath) {
                        text = [NSString stringWithContentsOfFile:curPath encoding:NSUTF8StringEncoding error:nil] ?: @"";
                    }
                }
                if (text.length == 0) {
                    result(@NO);
                    return;
                }
                NSString *tmpPath = [NSTemporaryDirectory() stringByAppendingPathComponent:fname];
                NSError *writeErr = nil;
                [text writeToFile:tmpPath atomically:YES encoding:NSUTF8StringEncoding error:&writeErr];
                if (writeErr) {
                    result(@NO);
                    return;
                }
                NSURL *fileUrl = [NSURL fileURLWithPath:tmpPath];
                dispatch_async(dispatch_get_main_queue(), ^{
                    UIViewController *presenter = strongSelf.window.rootViewController;
                    if (!presenter) return;
                    UIActivityViewController *vc = [[UIActivityViewController alloc] initWithActivityItems:@[fileUrl] applicationActivities:nil];
                    if (vc.popoverPresentationController) {
                        vc.popoverPresentationController.sourceView = presenter.view;
                        vc.popoverPresentationController.sourceRect = CGRectMake(presenter.view.bounds.size.width * 0.5,
                                                                                 presenter.view.bounds.size.height * 0.25, 1, 1);
                    }
                    [presenter presentViewController:vc animated:YES completion:nil];
                });
                result(@YES);
            } else if ([call.method isEqualToString:@"getUpdateCacheDir"]) {
                NSString *dir = [NSTemporaryDirectory() stringByAppendingPathComponent:@"updates"];
                [[NSFileManager defaultManager] createDirectoryAtPath:dir
                                          withIntermediateDirectories:YES
                                                           attributes:nil
                                                                error:nil];
                result(dir);
            } else if ([call.method isEqualToString:@"shareFile"]) {
                NSString *path = [args[@"path"] isKindOfClass:[NSString class]] ? args[@"path"] : @"";
                if (path.length == 0 || ![[NSFileManager defaultManager] fileExistsAtPath:path]) {
                    result(@NO);
                    return;
                }
                NSURL *fileUrl = [NSURL fileURLWithPath:path];
                dispatch_async(dispatch_get_main_queue(), ^{
                    UIViewController *presenter = strongSelf.window.rootViewController;
                    if (!presenter) return;
                    UIActivityViewController *vc = [[UIActivityViewController alloc] initWithActivityItems:@[fileUrl] applicationActivities:nil];
                    if (vc.popoverPresentationController) {
                        vc.popoverPresentationController.sourceView = presenter.view;
                        vc.popoverPresentationController.sourceRect = CGRectMake(presenter.view.bounds.size.width * 0.5,
                                                                                 presenter.view.bounds.size.height * 0.25, 1, 1);
                    }
                    [presenter presentViewController:vc animated:YES completion:nil];
                });
                result(@YES);
            } else if ([call.method isEqualToString:@"startPlay"]) {
                NSString *nick = [args[@"nickname"] isKindOfClass:[NSString class]] ? args[@"nickname"] : ([ud stringForKey:kRLPrefNickname] ?: @"Player_RL");
                NSNumber *launchTsNum = [args[@"launchTs"] isKindOfClass:[NSNumber class]] ? args[@"launchTs"] : nil;
                NSString *launchSig = [args[@"launchSig"] isKindOfClass:[NSString class]] ? args[@"launchSig"] : nil;
                if (launchTsNum && launchSig.length > 0) {
                    char tsBuf[32];
                    snprintf(tsBuf, sizeof(tsBuf), "%lld", [launchTsNum longLongValue]);
                    setenv("RL_LAUNCH_TS", tsBuf, 1);
                    setenv("RL_LAUNCH_SIG", launchSig.UTF8String, 1);
                }
                NSString *host = kRLLockedHost;
                NSInteger port = kRLLockedPort;
                if (nick.length > 0) [ud setObject:nick forKey:kRLPrefNickname];
                [ud setObject:host forKey:kRLPrefHost];
                [ud setInteger:port forKey:kRLPrefPort];

                printf("[GTASA-iOS] startPlay requested: nick=%s host=%s port=%ld\n",
                       nick.UTF8String, host.UTF8String, (long)port);
                NSString *dataDir = RLFindGameDataDir();
                if (dataDir) {
                    RLWriteSettingsIni(dataDir, host, port, nick);
                    // Reply to Flutter BEFORE tearing down FlutterViewController / FlutterEngine.
                    result(nil);
                    dispatch_async(dispatch_get_main_queue(), ^{
                        [strongSelf launchGameViewController];
                    });
                } else {
                    UIAlertController *alert = [UIAlertController
                        alertControllerWithTitle:@"Game Data Required"
                                         message:@"Copy your GTA:SA + SA-MP game data (SAMP/, models/, data/, texdb/, anim/, audio/, text/) into:\n\nOn My iPhone → RealLifeSA\n\nvia the Files app, then tap Play again."
                                  preferredStyle:UIAlertControllerStyleAlert];
                    [alert addAction:[UIAlertAction actionWithTitle:@"OK" style:UIAlertActionStyleDefault handler:nil]];
                    [strongSelf.window.rootViewController presentViewController:alert animated:YES completion:nil];
                    result(nil);
                }
            } else {
                result(FlutterMethodNotImplemented);
            }
        }];
        self.window.rootViewController = flutterVC;
        [self.window makeKeyAndVisible];
        return YES;
    }
#endif

    g_rootVC = [[RealLifeViewController alloc] init];
    self.window.rootViewController = g_rootVC;
    [self.window makeKeyAndVisible];
    return YES;
}

- (void)applicationWillResignActive:(UIApplication *)application {
    IOS_PushEvent(IOS_NV_EVENT_PAUSE, 0, 0);
}

- (void)applicationDidEnterBackground:(UIApplication *)application {
    // Fence GPU presentation immediately so iOS never kills us with gpus_ReturnNotPermittedKillClient
    g_iosInBackground = true;
    IOS_PushEvent(IOS_NV_EVENT_PAUSE, 0, 0);
    usleep(50000);
}

- (void)applicationWillEnterForeground:(UIApplication *)application {
    g_iosInBackground = false;
}

- (void)applicationDidBecomeActive:(UIApplication *)application {
    g_iosInBackground = false;
    IOS_PushEvent(IOS_NV_EVENT_RESUME, 0, 0);
}

- (void)applicationDidReceiveMemoryWarning:(UIApplication *)application {
    (void)application;
    task_vm_info_data_t vmInfo{};
    mach_msg_type_number_t count = TASK_VM_INFO_COUNT;
    double mb = 0.0;
    if (task_info(mach_task_self(), TASK_VM_INFO, (task_info_t)&vmInfo, &count) == KERN_SUCCESS) {
        mb = (double)vmInfo.phys_footprint / (1024.0 * 1024.0);
    }
    printf("[GTASA-iOS] MEMORY WARNING! phys_footprint=%.1f MB\n", mb);
    if (g_logFd >= 0) fsync(g_logFd);
}

- (void)applicationWillTerminate:(UIApplication *)application {
    g_iosInBackground = false;
    IOS_PushEvent(IOS_NV_EVENT_QUIT, 0, 0);
}

@end

extern "C" uint8_t *SampPlatform_RasterizeText(const char *utf8Text, int fontSizePx,
                                               int maxWidthPx, bool bold,
                                               int *outW, int *outH) {
    if (!utf8Text || !utf8Text[0] || fontSizePx <= 0 || !outW || !outH) return nullptr;
    @autoreleasepool {
        static bool s_iosMoulTried = false;
        if (bold && !s_iosMoulTried) {
            s_iosMoulTried = true;
            NSArray<NSString *> *docs = NSSearchPathForDirectoriesInDomains(NSDocumentDirectory, NSUserDomainMask, YES);
            if (docs.count > 0) {
                NSString *moulPath = [docs[0] stringByAppendingPathComponent:@"SAMP/fonts/Moul.ttf"];
                if ([[NSFileManager defaultManager] fileExistsAtPath:moulPath]) {
                    NSURL *url = [NSURL fileURLWithPath:moulPath];
                    CTFontManagerRegisterFontsForURL((__bridge CFURLRef)url, kCTFontManagerScopeProcess, nil);
                }
            }
        }
        NSString *str = [NSString stringWithUTF8String:utf8Text];
        if (!str || str.length == 0) return nullptr;
        UIFont *font = nil;
        if (bold) {
            font = [UIFont fontWithName:@"Moul" size:(CGFloat)fontSizePx];
            if (!font) font = [UIFont boldSystemFontOfSize:(CGFloat)fontSizePx];
        } else {
            font = [UIFont systemFontOfSize:(CGFloat)fontSizePx];
        }
        NSDictionary *attrs = @{
            NSFontAttributeName: font,
            NSForegroundColorAttributeName: [UIColor whiteColor],
        };
        CGSize constraint = CGSizeMake(maxWidthPx > 0 ? (CGFloat)maxWidthPx : 2048.0, 1024.0);
        CGRect bounds = [str boundingRectWithSize:constraint
                                          options:(NSStringDrawingUsesLineFragmentOrigin | NSStringDrawingUsesFontLeading)
                                       attributes:attrs
                                          context:nil];
        int w = ((int)ceil(bounds.size.width) + 6 + 3) & ~3;
        int h = (int)ceil(bounds.size.height) + 4;
        if (w < 4) w = 4;
        if (h < 4) h = 4;
        if (w > 2048) w = 2048;
        if (h > 1024) h = 1024;

        uint8_t *rgba = (uint8_t *)calloc((size_t)w * (size_t)h, 4);
        if (!rgba) return nullptr;

        CGColorSpaceRef cs = CGColorSpaceCreateDeviceRGB();
        CGContextRef ctx = CGBitmapContextCreate(rgba, (size_t)w, (size_t)h, 8, (size_t)w * 4, cs,
                                                 kCGImageAlphaPremultipliedLast | kCGBitmapByteOrder32Big);
        CGColorSpaceRelease(cs);
        if (!ctx) {
            free(rgba);
            return nullptr;
        }
        UIGraphicsPushContext(ctx);
        CGContextTranslateCTM(ctx, 0.0, (CGFloat)h);
        CGContextScaleCTM(ctx, 1.0, -1.0);
        [str drawInRect:CGRectMake(2.0, 1.0, (CGFloat)(w - 4), (CGFloat)(h - 2)) withAttributes:attrs];
        UIGraphicsPopContext();
        CGContextRelease(ctx);

        int total = w * h;
        for (int i = 0; i < total; ++i) {
            uint8_t a = rgba[i * 4 + 3];
            rgba[i * 4 + 0] = 255;
            rgba[i * 4 + 1] = 255;
            rgba[i * 4 + 2] = 255;
            rgba[i * 4 + 3] = a;
        }
        *outW = w;
        *outH = h;
        return rgba;
    }
}

int main(int argc, char *argv[])
{
    @autoreleasepool {
        return UIApplicationMain(argc, argv, nil, NSStringFromClass([RealLifeAppDelegate class]));
    }
}
