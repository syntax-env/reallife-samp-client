// Native iOS UIKit + EAGL (OpenGL ES 2.0) + AVAudioSession + WKWebView CEF Overlay.
// Zero binary hooks — boots the decompiled GTA:SA v2.10 engine + shared port/samp/ directly.

#import <AVFoundation/AVFoundation.h>
#import <OpenGLES/EAGL.h>
#import <OpenGLES/ES2/gl.h>
#import <OpenGLES/ES2/glext.h>
#import <QuartzCore/QuartzCore.h>
#import <UIKit/UIKit.h>
#import <WebKit/WebKit.h>

#include <execinfo.h>
#include <fcntl.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <unistd.h>
#include <string>

static int g_logFd = -1;

static void IosCrashSignalHandler(int sig)
{
    if (g_logFd >= 0) {
        const char *hdr = "\n[GTASA-iOS] FATAL SIGNAL CAUGHT — BACKTRACE:\n";
        write(g_logFd, hdr, strlen(hdr));
        void *frames[32];
        int n = backtrace(frames, 32);
        backtrace_symbols_fd(frames, n, g_logFd);
        fsync(g_logFd);
    }
    signal(sig, SIG_DFL);
    raise(sig);
}

static void InitIosFileLogging()
{
    NSArray<NSString *> *docs = NSSearchPathForDirectoriesInDomains(NSDocumentDirectory, NSUserDomainMask, YES);
    NSString *docsDir = docs.firstObject;
    if (!docsDir) return;
    NSString *logPath = [docsDir stringByAppendingPathComponent:@"gtasa_ios.log"];
    int fd = open(logPath.UTF8String, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd >= 0) {
        g_logFd = fd;
        dup2(fd, STDOUT_FILENO);
        dup2(fd, STDERR_FILENO);
        setvbuf(stdout, NULL, _IONBF, 0);
        setvbuf(stderr, NULL, _IONBF, 0);
        printf("[GTASA-iOS] Log initialized: %s\n", logPath.UTF8String);
    }
    signal(SIGSEGV, IosCrashSignalHandler);
    signal(SIGBUS, IosCrashSignalHandler);
    signal(SIGABRT, IosCrashSignalHandler);
    signal(SIGILL, IosCrashSignalHandler);
    signal(SIGPIPE, SIG_IGN);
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

@implementation GTASAGLView {
    UITouch *_slots[2];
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
        _slots[0] = nil;
        _slots[1] = nil;
    }
    return self;
}

- (int)slotForTouch:(UITouch *)touch allocate:(BOOL)allocate {
    for (int i = 0; i < 2; ++i) {
        if (_slots[i] == touch) return i;
    }
    if (!allocate) return -1;
    for (int i = 0; i < 2; ++i) {
        if (_slots[i] == nil) {
            _slots[i] = touch;
            return i;
        }
    }
    return -1;
}

- (void)releaseSlot:(int)slot {
    if (slot >= 0 && slot < 2) _slots[slot] = nil;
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
@end

@implementation GTASAKeyboardField
- (void)deleteBackward {
    [super deleteBackward];
    IOS_DispatchSpecialKey(1); // Backspace
}
@end

@interface RealLifeViewController : UIViewController <UITextFieldDelegate, WKNavigationDelegate>
@property (nonatomic, strong) GTASAGLView *glView;
@property (nonatomic, strong) WKWebView *cefWebView;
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
    self.cefWebView = [[WKWebView alloc] initWithFrame:self.view.bounds configuration:cfg];
    self.cefWebView.autoresizingMask = UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight;
    self.cefWebView.navigationDelegate = self;
    self.cefWebView.opaque = NO;
    self.cefWebView.backgroundColor = [UIColor clearColor];
    self.cefWebView.scrollView.backgroundColor = [UIColor clearColor];
    self.cefWebView.scrollView.bounces = NO;
    self.cefWebView.scrollView.scrollEnabled = NO;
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

- (void)webView:(WKWebView *)webView didFinishNavigation:(WKNavigation *)navigation {
    printf("[GTASA-iOS] WKWebView CEF didFinishNavigation: %s (frame=%.0fx%.0f)\n",
           webView.URL.absoluteString.UTF8String ?: "",
           webView.frame.size.width, webView.frame.size.height);
}

- (void)webView:(WKWebView *)webView didFailProvisionalNavigation:(WKNavigation *)navigation withError:(NSError *)error {
    printf("[GTASA-iOS] WKWebView CEF didFailProvisionalNavigation: %s\n",
           error.localizedDescription.UTF8String ?: "unknown");
}

- (void)webView:(WKWebView *)webView didFailNavigation:(WKNavigation *)navigation withError:(NSError *)error {
    printf("[GTASA-iOS] WKWebView CEF didFailNavigation: %s\n",
           error.localizedDescription.UTF8String ?: "unknown");
}

- (void)webViewWebContentProcessDidTerminate:(WKWebView *)webView {
    printf("[GTASA-iOS] WKWebView CEF content process terminated — reloading\n");
    [webView reload];
}

- (void)pollCefAndKeyboard {
#ifdef SAMP_BUILD
    if (!self.cefNavigated && OmpCefHandshake::IsResourcesReady()) {
        std::string urlStr = OmpCefHandshake::GetLocalHostUrl();
        if (!urlStr.empty()) {
            self.cefNavigated = YES;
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
        BOOL wantFocus = OmpCefHandshake::HasFocusedBrowser() ? YES : NO;
        if (self.cefWebView.userInteractionEnabled != wantFocus) {
            self.cefWebView.userInteractionEnabled = wantFocus;
        }
    }
    // Auto-show soft keyboard when SA-MP chat or input dialog opens
    BOOL wantKb = SampOverlay::IsChatInputOpen() ? YES : NO;
    if (wantKb && !self.softKeyboardVisible) {
        self.softKeyboardVisible = YES;
        [self.keyboardField becomeFirstResponder];
    } else if (!wantKb && self.softKeyboardVisible) {
        self.softKeyboardVisible = NO;
        [self.keyboardField resignFirstResponder];
    }
#endif
}

- (BOOL)textField:(UITextField *)textField shouldChangeCharactersInRange:(NSRange)range replacementString:(NSString *)string {
    if (string.length == 0 && range.length > 0) {
        IOS_DispatchSpecialKey(1); // Backspace
    } else if (string.length > 0) {
        IOS_DispatchTextUtf8(string.UTF8String);
    }
    textField.text = @" "; // Keep non-empty so deleteBackward always fires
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
        printf("[GTASA-iOS] Found game data in Documents/: %s\n", docsDir.UTF8String);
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
    CGSize sz = self.glView.bounds.size;
    CGFloat scale = self.glView.renderScale;
    int pxW = (int)(sz.width * scale);
    int pxH = (int)(sz.height * scale);
    if (pxW < pxH) { int tmp = pxW; pxW = pxH; pxH = tmp; }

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

extern "C" bool IOS_EGLInit(int *outW, int *outH)
{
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

// --- UIApplicationDelegate ---

@interface RealLifeAppDelegate : UIResponder <UIApplicationDelegate>
@property (nonatomic, strong) UIWindow *window;
@end

@implementation RealLifeAppDelegate

- (BOOL)application:(UIApplication *)application didFinishLaunchingWithOptions:(NSDictionary *)launchOptions {
    InitIosFileLogging();

    // Configure AVAudioSession for OpenAL playback + SampVoice microphone capture
    AVAudioSession *session = [AVAudioSession sharedInstance];
    NSError *err = nil;
    [session setCategory:AVAudioSessionCategoryPlayAndRecord
             withOptions:(AVAudioSessionCategoryOptionDefaultToSpeaker |
                          AVAudioSessionCategoryOptionAllowBluetooth |
                          AVAudioSessionCategoryOptionMixWithOthers)
                   error:&err];
    [session setActive:YES error:&err];

    self.window = [[UIWindow alloc] initWithFrame:[UIScreen mainScreen].bounds];
    g_rootVC = [[RealLifeViewController alloc] init];
    self.window.rootViewController = g_rootVC;
    [self.window makeKeyAndVisible];
    return YES;
}

- (void)applicationWillResignActive:(UIApplication *)application {
    IOS_PushEvent(IOS_NV_EVENT_PAUSE, 0, 0);
}

- (void)applicationDidBecomeActive:(UIApplication *)application {
    IOS_PushEvent(IOS_NV_EVENT_RESUME, 0, 0);
}

- (void)applicationWillTerminate:(UIApplication *)application {
    IOS_PushEvent(IOS_NV_EVENT_QUIT, 0, 0);
}

@end

int main(int argc, char *argv[])
{
    @autoreleasepool {
        return UIApplicationMain(argc, argv, nil, NSStringFromClass([RealLifeAppDelegate class]));
    }
}
