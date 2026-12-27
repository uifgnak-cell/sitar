// macOS アプリの枠 (main.cpp から取り込む)
#pragma once
static NSWindow* gWin; static View gView;
@interface SitarDelegate : NSObject <NSApplicationDelegate, NSWindowDelegate, NSMenuItemValidation> @end
@implementation SitarDelegate
- (void)applicationDidFinishLaunching:(NSNotification*)n {
    NSRect r = NSMakeRect(0, 0, 1100, 580); gWin = [[NSWindow alloc] initWithContentRect:r styleMask:NSWindowStyleMaskTitled | NSWindowStyleMaskClosable | NSWindowStyleMaskMiniaturizable | NSWindowStyleMaskResizable backing:NSBackingStoreBuffered defer:NO];
    gWin.title = @"Sitar"; gWin.releasedWhenClosed = NO; gWin.delegate = self; gWin.contentMinSize = NSMakeSize(820, 430); gWin.collectionBehavior = NSWindowCollectionBehaviorFullScreenPrimary; gView.app = app; gView.files = &files; gView.onTick = [] { static double l = 0; double t = nowMs(); if (t - l > 1500) { l = t; midiHotplug(); deviceNews(); } };
    gView.create(nullptr, 1100, 580); gWin.contentView = gView.view; [gWin center]; [gWin makeKeyAndOrderFront:nil]; [gWin makeFirstResponder:gView.view]; [NSApp activateIgnoringOtherApps:YES]; }
- (void)application:(NSApplication*)a openURLs:(NSArray<NSURL*>*)u { if (u.count) files.openPath(u[0].path.UTF8String); }
- (BOOL)applicationShouldTerminateAfterLastWindowClosed:(NSApplication*)a { return YES; }
- (void)applicationWillTerminate:(NSNotification*)n { gView.destroy(); stopApp(true); }
- (BOOL)validateMenuItem:(NSMenuItem*)m { return m.action == @selector(doOpen:) || app->edit; }
- (void)doOpen:(id)s { files.open(); }
- (void)doUndo:(id)s { app->editKey(1); }
- (void)doRedo:(id)s { app->editKey(2); }
- (void)doAll:(id)s { app->editKey(3); }
@end
static NSMenuItem* mitem(NSMenu* m, NSString* t, SEL a, NSString* k, id tg) { NSMenuItem* i = [m addItemWithTitle:t action:a keyEquivalent:k]; i.target = tg; return i; }
static int macMain() {
    @autoreleasepool { [NSApplication sharedApplication]; [NSApp setActivationPolicy:NSApplicationActivationPolicyRegular]; static SitarDelegate* d = [SitarDelegate new]; NSApp.delegate = d;
        NSMenu* bar = [NSMenu new]; NSMenu* a = [[NSMenu alloc] initWithTitle:@"Sitar"]; mitem(a, @"Sitarを隠す", @selector(hide:), @"h", nil); mitem(a, @"Sitarを終了", @selector(terminate:), @"q", nil);
        NSMenu* f = [[NSMenu alloc] initWithTitle:@"ファイル"]; mitem(f, @"MIDIを開く…", @selector(doOpen:), @"o", d); NSMenu* e = [[NSMenu alloc] initWithTitle:@"編集"]; mitem(e, @"音符の編集を戻す", @selector(doUndo:), @"z", d); mitem(e, @"やり直す", @selector(doRedo:), @"y", d); mitem(e, @"音符をすべて選ぶ", @selector(doAll:), @"a", d);
        for (NSMenu* m in @[ a, f, e ]) { NSMenuItem* i = [NSMenuItem new]; i.submenu = m; [bar addItem:i]; } NSApp.mainMenu = bar; startApp(); [NSApp run]; }
    return 0; }
