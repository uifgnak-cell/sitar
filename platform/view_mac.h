// macOS の画面。CPU で描いた絵を CALayer に貼る。アプリと VST3 で共用
#pragma once
#include "io_common.h"
#import <Cocoa/Cocoa.h>
#import <QuartzCore/QuartzCore.h>
#ifndef ST_VIEWCLASS
#define ST_VIEWCLASS SitarAppView      // プラグインでは別名にして、名前の衝突を防ぐ
#endif
namespace st { struct View; }
@interface ST_VIEWCLASS : NSView { @public st::View* v; }
@end
namespace st {
// 描いた画素から CGImage を作る (中身は複製する)
inline CGImageRef makeImage(const std::vector<Col>& px, int w, int h) {
    CFDataRef d = CFDataCreate(nullptr, (const UInt8*)px.data(), (CFIndex)((size_t)w * h * 4)); if (!d) return nullptr;
    CGDataProviderRef pr = CGDataProviderCreateWithCFData(d); CFRelease(d); CGColorSpaceRef cs = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    CGImageRef im = CGImageCreate((size_t)w, (size_t)h, 8, 32, (size_t)w * 4, cs, (CGBitmapInfo)((uint32_t)kCGImageAlphaNoneSkipFirst | (uint32_t)kCGBitmapByteOrder32Little), pr, nullptr, false, kCGRenderingIntentDefault);
    CGColorSpaceRelease(cs); CGDataProviderRelease(pr); return im; }
struct View {
    App* app = nullptr; ST_VIEWCLASS* view = nil; NSTimer* timer = nil; std::vector<Col> px; Files* files = nullptr; bool child = false, need = true; void (*onTick)() = nullptr; int lw = 0, lh = 0;
    bool create(void* parent, int W, int H) {
        view = [[ST_VIEWCLASS alloc] initWithFrame:NSMakeRect(0, 0, W, H)]; if (!view) return false; view->v = this; child = parent != nullptr; view.wantsLayer = YES; view.layer.contentsGravity = kCAGravityResize; view.layer.actions = @{@"contents" : [NSNull null], @"bounds" : [NSNull null]};
        if (parent) [(__bridge NSView*)parent addSubview:view];
        __weak ST_VIEWCLASS* wk = view; timer = [NSTimer timerWithTimeInterval:1.0 / 60 repeats:YES block:^(NSTimer*) { ST_VIEWCLASS* s = wk; if (s && s->v) s->v->frame(); }]; [[NSRunLoop mainRunLoop] addTimer:timer forMode:NSRunLoopCommonModes]; return true; }
    float scale() const { NSWindow* w = view.window; return w ? (float)w.backingScaleFactor : 1.f; }
    void frame() {
        if (!view) return; if (onTick) onTick(); if (app->tick()) need = true; float k = scale(); NSSize z = view.bounds.size; int w = (int)(z.width * k + .5), h = (int)(z.height * k + .5); if (w != lw || h != lh) need = true;
        if (!need || w < 8 || h < 8 || !view.window) return; need = false; lw = w; lh = h; px.resize((size_t)w * h); app->draw(px.data(), w, h, w); CGImageRef im = makeImage(px, w, h); if (im) { view.layer.contents = (__bridge id)im; CGImageRelease(im); } }
    void resize(int W, int H) { if (view) { [view setFrameSize:NSMakeSize(W, H)]; need = true; } }
    void destroy() { if (!view) return; app->up(0); [timer invalidate]; timer = nil; view->v = nullptr; [view removeFromSuperview]; view = nil; }
    NSPoint pt(NSEvent* e) const { NSPoint p = [view convertPoint:e.locationInWindow fromView:nil]; float k = scale(); return NSMakePoint(p.x * k, p.y * k); }
};
} // namespace st
@implementation ST_VIEWCLASS
- (BOOL)isFlipped { return YES; }
- (BOOL)acceptsFirstMouse:(NSEvent*)e { return YES; }
- (BOOL)acceptsFirstResponder { return v && !v->child; }
- (BOOL)mouseDownCanMoveWindow { return NO; }
- (void)updateTrackingAreas { [super updateTrackingAreas]; for (NSTrackingArea* a in [self.trackingAreas copy]) [self removeTrackingArea:a]; [self addTrackingArea:[[NSTrackingArea alloc] initWithRect:NSZeroRect options:NSTrackingMouseMoved | NSTrackingActiveInKeyWindow | NSTrackingInVisibleRect owner:self userInfo:nil]]; }
- (void)viewDidChangeBackingProperties { [super viewDidChangeBackingProperties]; if (v) v->need = true; }
- (void)mouseDown:(NSEvent*)e { if (!v) return; NSPoint p = v->pt(e); if (e.modifierFlags & NSEventModifierFlagControl) v->app->rightClick((float)p.x, (float)p.y); else v->app->down(0, (float)p.x, (float)p.y); }
- (void)mouseDragged:(NSEvent*)e { if (!v) return; NSPoint p = v->pt(e); v->app->moveTo(0, (float)p.x, (float)p.y); }
- (void)mouseMoved:(NSEvent*)e { if (!v) return; NSPoint p = v->pt(e); v->app->hover((float)p.x, (float)p.y); }
- (void)mouseUp:(NSEvent*)e { if (v) v->app->up(0); }
- (void)rightMouseDown:(NSEvent*)e { if (!v) return; NSPoint p = v->pt(e); v->app->rightClick((float)p.x, (float)p.y); }
- (void)scrollWheel:(NSEvent*)e { if (!v) return; double d = e.scrollingDeltaY; if (e.hasPreciseScrollingDeltas) d /= 16; if (d == 0) return; NSPoint p = v->pt(e); v->app->wheel((float)p.x, (float)p.y, (float)d); }
- (void)keyDown:(NSEvent*)e {
    if (!v || v->child) { [super keyDown:e]; return; } NSString* s = e.charactersIgnoringModifiers; if (!s.length) return; int c = [s characterAtIndex:0]; bool cmd = (e.modifierFlags & (NSEventModifierFlagCommand | NSEventModifierFlagControl)) != 0; if (v->app->typing(c == NSDeleteFunctionKey || c == NSDeleteCharacter || c == NSBackspaceCharacter ? 8 : c == NSEnterCharacter ? 13 : c)) return; if (c >= 'a' && c <= 'z') c -= 32;
    if (c == NSDeleteFunctionKey || c == NSDeleteCharacter || c == NSBackspaceCharacter) { v->app->editKey(0); return; } if (cmd) { [super keyDown:e]; return; }
    if (!e.isARepeat && !v->app->key(c, true)) [super keyDown:e]; }
- (void)keyUp:(NSEvent*)e { if (!v || v->child) { [super keyUp:e]; return; } NSString* s = e.charactersIgnoringModifiers; if (!s.length) return; int c = [s characterAtIndex:0]; if (c >= 'a' && c <= 'z') c -= 32; v->app->key(c, false); }
- (BOOL)resignFirstResponder { if (v) for (int i = 0; i < 256; i++) if (v->app->keyHeld[i]) v->app->key(i, false); return YES; }
@end
