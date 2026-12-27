// iPhone / iPad アプリの枠 (main.cpp から取り込む)
#pragma once
#import <UIKit/UIKit.h>
#import <QuartzCore/QuartzCore.h>
#import <AVFoundation/AVFoundation.h>
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>
#include "canvas_ios.h"
@interface SitarController : UIViewController <UIDocumentPickerDelegate> { @public SitarCanvas* cv; CADisplayLink* link; BOOL saving; } @end
static __weak SitarController* gCtl;
@implementation SitarController
- (void)viewDidLoad { [super viewDidLoad]; gCtl = self; self.view.backgroundColor = [UIColor colorWithRed:11 / 255.0 green:29 / 255.0 blue:31 / 255.0 alpha:1]; cv = [[SitarCanvas alloc] initWithFrame:self.view.bounds]; cv->ap = app; [self.view addSubview:cv]; link = [CADisplayLink displayLinkWithTarget:self selector:@selector(tick)]; [link addToRunLoop:[NSRunLoop mainRunLoop] forMode:NSRunLoopCommonModes]; }
- (void)viewDidLayoutSubviews { [super viewDidLayoutSubviews]; UIEdgeInsets i = self.view.safeAreaInsets; CGRect b = self.view.bounds; cv.frame = CGRectMake(i.left, i.top, b.size.width - i.left - i.right, b.size.height - i.top - MIN(i.bottom, 12)); }
- (void)tick { static double l = 0; double t = nowMs(); if (t - l > 1500) { l = t; midiHotplug(); deviceNews(); } [cv frameTick]; }
- (BOOL)prefersStatusBarHidden { return YES; }
- (BOOL)prefersHomeIndicatorAutoHidden { return NO; }
- (UIRectEdge)preferredScreenEdgesDeferringSystemGestures { return UIRectEdgeAll; }   // 棹を弾く指で画面が切り替わらないように
- (UIInterfaceOrientationMask)supportedInterfaceOrientations { return UIInterfaceOrientationMaskLandscape; }
- (void)pickOpen { saving = NO; UTType* m = [UTType typeWithIdentifier:@"public.midi-audio"]; UIDocumentPickerViewController* p = [[UIDocumentPickerViewController alloc] initForOpeningContentTypes:m ? @[ m, UTTypeData ] : @[ UTTypeData ] asCopy:YES]; p.delegate = self; [cv releaseAll]; [self presentViewController:p animated:YES completion:nil]; }
- (void)pickSave:(NSURL*)u { saving = YES; UIDocumentPickerViewController* p = [[UIDocumentPickerViewController alloc] initForExportingURLs:@[ u ] asCopy:YES]; p.delegate = self; [cv releaseAll]; [self presentViewController:p animated:YES completion:nil]; }
- (void)documentPicker:(UIDocumentPickerViewController*)c didPickDocumentsAtURLs:(NSArray<NSURL*>*)u { if (!u.count) return; if (saving) { std::string s = std::string("「") + u[0].lastPathComponent.UTF8String + "」に保存しました"; app->toast(s.c_str()); } else openUrl(u[0]); }
@end
static void openUrl(NSURL* u) { BOOL a = [u startAccessingSecurityScopedResource]; files.openPath(u.path.UTF8String); if (a) [u stopAccessingSecurityScopedResource]; }
void iosOpen() { [gCtl pickOpen]; }
void iosSave(const char* n, const unsigned char* d, int l) { NSString* p = [NSTemporaryDirectory() stringByAppendingPathComponent:[NSString stringWithUTF8String:safeName(n).c_str()]]; if ([[NSData dataWithBytes:d length:(NSUInteger)l] writeToFile:p atomically:YES]) [gCtl pickSave:[NSURL fileURLWithPath:p]]; else app->toast("保存用のファイルを作れませんでした"); }

@interface SceneDelegate : UIResponder <UIWindowSceneDelegate> @property(nonatomic, strong) UIWindow* window; @end
@implementation SceneDelegate
- (void)scene:(UIScene*)s willConnectToSession:(UISceneSession*)se options:(UISceneConnectionOptions*)o { if (![s isKindOfClass:[UIWindowScene class]]) return; self.window = [[UIWindow alloc] initWithWindowScene:(UIWindowScene*)s]; self.window.rootViewController = [SitarController new]; [self.window makeKeyAndVisible]; for (UIOpenURLContext* c in o.URLContexts) openUrl(c.URL); }
- (void)scene:(UIScene*)s openURLContexts:(NSSet<UIOpenURLContext*>*)c { for (UIOpenURLContext* x in c) openUrl(x.URL); }
- (void)sceneWillResignActive:(UIScene*)s { SitarController* g = gCtl; if (g) [g->cv releaseAll]; }
- (void)sceneDidEnterBackground:(UIScene*)s { app->stopRec(); saveCfg(); SitarController* g = gCtl; if (g) g->link.paused = YES; if (!core->dispPlay && eps(false).empty() && audioOk) { ma_device_uninit(&dev); audioOk = false; } /* 使っていなければ電池のために音声を止める */ }
- (void)sceneWillEnterForeground:(UIScene*)s { SitarController* g = gCtl; if (g) g->link.paused = NO; netDirty = 1; restartAudio(); }
@end
@interface AppDelegate : UIResponder <UIApplicationDelegate> @end
@implementation AppDelegate
- (BOOL)application:(UIApplication*)a didFinishLaunchingWithOptions:(NSDictionary*)o { a.idleTimerDisabled = YES; startApp();
    [[NSNotificationCenter defaultCenter] addObserverForName:AVAudioSessionInterruptionNotification object:nil queue:[NSOperationQueue mainQueue] usingBlock:^(NSNotification* n) { if ([n.userInfo[AVAudioSessionInterruptionTypeKey] unsignedIntegerValue] == AVAudioSessionInterruptionTypeEnded) restartAudio(); }]; return YES; }
- (UISceneConfiguration*)application:(UIApplication*)a configurationForConnectingSceneSession:(UISceneSession*)s options:(UISceneConnectionOptions*)o { UISceneConfiguration* c = [[UISceneConfiguration alloc] initWithName:@"Main" sessionRole:s.role]; c.delegateClass = [SceneDelegate class]; return c; }
- (void)applicationWillTerminate:(UIApplication*)a { stopApp(true); }
@end
