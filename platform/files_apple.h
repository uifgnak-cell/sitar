// ファイルを開く・保存する (macOS)。iOS は app_ios.h
#pragma once
#include <TargetConditionals.h>
#if TARGET_OS_IPHONE
void iosOpen(); void iosSave(const char* n, const unsigned char* d, int l);
namespace st { void Files::open() { iosOpen(); } void Files::save(const char* n, const unsigned char* d, int l) { iosSave(n, d, l); } }
#else
#import <Cocoa/Cocoa.h>
namespace st {
void Files::open() { Files* me = this; dispatch_async(dispatch_get_main_queue(), ^{ NSOpenPanel* p = [NSOpenPanel openPanel]; p.allowsMultipleSelection = NO; p.message = @"MIDIファイルを選んでください"; if ([p runModal] == NSModalResponseOK && p.URL) me->openPath(p.URL.path.UTF8String); }); }
void Files::save(const char* nm, const unsigned char* d, int n) { NSData* b = [NSData dataWithBytes:d length:(NSUInteger)n]; NSString* s = [NSString stringWithUTF8String:safeName(nm).c_str()]; Files* me = this;
    dispatch_async(dispatch_get_main_queue(), ^{ NSSavePanel* p = [NSSavePanel savePanel]; p.nameFieldStringValue = s ?: @"sitar"; if ([p runModal] == NSModalResponseOK && p.URL) me->saved(p.URL.path.UTF8String, [b writeToURL:p.URL atomically:YES]); }); }
}
#endif
