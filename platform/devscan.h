// つながっている MIDI 機器の名前だけを調べる (ポートは開かない)。プラグイン用
#pragma once
#include "../core/novation.h"
#ifdef _WIN32
#include <mmsystem.h>
#elif defined(__APPLE__)
#import <CoreMIDI/CoreMIDI.h>
#endif
namespace st {
inline int devScanOs(void*) { int m = 0;
#ifdef _WIN32
    for (UINT i = 0, n = midiInGetNumDevs(); i < n; i++) { MIDIINCAPSW c; if (midiInGetDevCapsW(i, &c, sizeof c) == MMSYSERR_NOERROR) m |= 1 << devOf(utf8(c.szPname).c_str()); }
#elif defined(__APPLE__)
    for (ItemCount i = 0, n = MIDIGetNumberOfSources(); i < n; i++) { CFStringRef s = nullptr; char b[256] = ""; if (MIDIObjectGetStringProperty(MIDIGetSource(i), kMIDIPropertyDisplayName, &s) == noErr && s) { CFStringGetCString(s, b, sizeof b, kCFStringEncodingUTF8); CFRelease(s); } m |= 1 << devOf(b); }
#else
    FILE* f = fopen("/proc/asound/cards", "r"); if (f) { char b[256]; while (fgets(b, sizeof b, f)) m |= 1 << devOf(b); fclose(f); }
#endif
    return m & ~1; }
} // namespace st
