/* glibc 2.35 でも動くように、新しい関数を古い関数で置き換える */
#include <stdarg.h>
extern unsigned long strtoul(const char*, char**, int); extern int vsscanf(const char*, const char*, va_list); extern long getrandom(void*, unsigned long, unsigned);
#define H __attribute__((visibility("hidden")))
H unsigned long __isoc23_strtoul(const char* s, char** e, int b) { return strtoul(s, e, b); }
H int __isoc23_sscanf(const char* s, const char* f, ...) { va_list a; va_start(a, f); int r = vsscanf(s, f, a); va_end(a); return r; }
H unsigned arc4random(void) { unsigned v = 0; if (getrandom(&v, sizeof v, 0) < 0) v = 0x9E3779B9u; return v; }
