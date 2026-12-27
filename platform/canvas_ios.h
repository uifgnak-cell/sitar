// iOS の画面。アプリと AUv3 で共用
#pragma once
#include "io_common.h"
#import <UIKit/UIKit.h>
#import <QuartzCore/QuartzCore.h>
using st::App; using st::Col;
static CGImageRef makeImage(const std::vector<Col>& px, int w, int h) {
    CFDataRef d = CFDataCreate(nullptr, (const UInt8*)px.data(), (CFIndex)((size_t)w * h * 4)); if (!d) return nullptr; CGDataProviderRef pr = CGDataProviderCreateWithCFData(d); CFRelease(d); CGColorSpaceRef cs = CGColorSpaceCreateDeviceRGB();
    CGImageRef im = CGImageCreate((size_t)w, (size_t)h, 8, 32, (size_t)w * 4, cs, (CGBitmapInfo)((uint32_t)kCGImageAlphaNoneSkipFirst | (uint32_t)kCGBitmapByteOrder32Little), pr, nullptr, false, kCGRenderingIntentDefault); CGColorSpaceRelease(cs); CGDataProviderRelease(pr); return im; }
@interface SitarCanvas : UIView { @public App* ap; std::vector<Col> px; const void* tc[10]; CGFloat k; int lw, lh; BOOL need; }
- (void)frameTick;
- (void)releaseAll;
@end
@implementation SitarCanvas
- (instancetype)initWithFrame:(CGRect)f { if ((self = [super initWithFrame:f])) { self.multipleTouchEnabled = YES; self.layer.contentsGravity = kCAGravityResize; self.layer.actions = @{@"contents" : [NSNull null]}; for (int i = 0; i < 10; i++) tc[i] = nullptr; ap = nullptr; k = 1; need = YES; } return self; }
- (void)frameTick {
    if (!ap) return; if (ap->tick()) need = YES; CGSize z = self.bounds.size; if (z.width < 40 || z.height < 40) return; CGFloat s = self.window ? self.window.screen.scale : 2; k = MIN(s, 1700.0 / MAX(z.width, z.height)); int w = (int)(z.width * k), h = (int)(z.height * k); if (w != lw || h != lh) need = YES; if (!need) return; need = NO; lw = w; lh = h;
    px.resize((size_t)w * h); ap->draw(px.data(), w, h, w); CGImageRef im = makeImage(px, w, h); if (im) { self.layer.contents = (__bridge id)im; CGImageRelease(im); } }
- (int)slot:(UITouch*)t add:(BOOL)a { const void* p = (__bridge const void*)t; for (int i = 0; i < 10; i++) if (tc[i] == p) return i; if (a) for (int i = 0; i < 10; i++) if (!tc[i]) { tc[i] = p; return i; } return -1; }
- (void)touchesBegan:(NSSet<UITouch*>*)ts withEvent:(UIEvent*)e { if (!ap) return; for (UITouch* t in ts) { int i = [self slot:t add:YES]; CGPoint p = [t locationInView:self]; if (i >= 0) ap->down(i, (float)(p.x * k), (float)(p.y * k)); } }
- (void)touchesMoved:(NSSet<UITouch*>*)ts withEvent:(UIEvent*)e { if (!ap) return; for (UITouch* t in ts) { int i = [self slot:t add:NO]; CGPoint p = [t locationInView:self]; if (i >= 0) ap->moveTo(i, (float)(p.x * k), (float)(p.y * k)); } }
- (void)touchesEnded:(NSSet<UITouch*>*)ts withEvent:(UIEvent*)e { for (UITouch* t in ts) { int i = [self slot:t add:NO]; if (i >= 0) { if (ap) ap->up(i); tc[i] = nullptr; } } }
- (void)touchesCancelled:(NSSet<UITouch*>*)ts withEvent:(UIEvent*)e { [self touchesEnded:ts withEvent:e]; }
- (void)releaseAll { for (int i = 0; i < 10; i++) { if (ap) ap->up(i); tc[i] = nullptr; } }
@end
