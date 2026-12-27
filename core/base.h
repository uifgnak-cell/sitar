// 共通の小物。Android を NDK なしでもビルドできるよう STL は使わない。
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>
#include <stdio.h>

namespace st {
constexpr float kPi = 3.14159265358979f;
template <class T> inline T tmin(T a, T b) { return a < b ? a : b; }
template <class T> inline T tmax(T a, T b) { return a > b ? a : b; }
template <class T> inline T clampv(T v, T a, T b) { return v < a ? a : (v > b ? b : v); }

// trivially copyable な型だけを入れる可変長配列
template <class T> struct Vec {
    T* d = nullptr; int n = 0, cap = 0;
    Vec() {}
    Vec(const Vec& o) { *this = o; }
    Vec& operator=(const Vec& o) { if (this != &o) { resize(o.n); if (n) memcpy((void*)d, o.d, sizeof(T) * (size_t)n); } return *this; }
    ~Vec() { free(d); }
    bool reserve(int c) {
        if (c <= cap) return true;
        int nc = tmax(c, cap ? cap * 2 : 16);
        T* p = (T*)realloc((void*)d, sizeof(T) * (size_t)nc);
        if (!p) return false;
        d = p; cap = nc; return true;
    }
    void resize(int m) { if (reserve(m)) n = m; }
    void push(const T& v) { T t = v; if (reserve(n + 1)) d[n++] = t; }
    void append(const T* p, int m) { if (m > 0 && reserve(n + m)) { memcpy((void*)(d + n), p, sizeof(T) * (size_t)m); n += m; } }
    void clear() { n = 0; }
    void swap(Vec& o) { T* a = d; d = o.d; o.d = a; int t = n; n = o.n; o.n = t; t = cap; cap = o.cap; o.cap = t; }
    T& operator[](int i) { return d[i]; }
    const T& operator[](int i) const { return d[i]; }
};

// 1 producer / 1 consumer の待ちなしキュー
template <class T, int N> struct Ring {
    T b[N]; unsigned w = 0, r = 0;
    bool push(const T& v) {
        unsigned cw = __atomic_load_n(&w, __ATOMIC_RELAXED);
        if (cw - __atomic_load_n(&r, __ATOMIC_ACQUIRE) >= (unsigned)N) return false;
        b[cw % N] = v; __atomic_store_n(&w, cw + 1, __ATOMIC_RELEASE); return true;
    }
    bool pop(T& v) {
        unsigned cr = __atomic_load_n(&r, __ATOMIC_RELAXED);
        if (cr == __atomic_load_n(&w, __ATOMIC_ACQUIRE)) return false;
        v = b[cr % N]; __atomic_store_n(&r, cr + 1, __ATOMIC_RELEASE); return true;
    }
};
struct Rng { uint32_t s = 0x1234567; float next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (float)(int32_t)s * (1.f / 2147483648.f); } };
inline float loadf(const float& f) { float v; __atomic_load(&f, &v, __ATOMIC_RELAXED); return v; }
inline void storef(float& f, float v) { __atomic_store(&f, &v, __ATOMIC_RELAXED); }
} // namespace st
