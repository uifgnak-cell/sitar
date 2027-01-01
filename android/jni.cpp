#include <time.h>
#include "../core/ui.h"
#include <jni.h>
using namespace st;
void* operator new(size_t n) { return malloc(n); } void operator delete(void* p) noexcept { free(p); } void operator delete(void* p, size_t) noexcept { free(p); }
extern "C" { void* __dso_handle = nullptr; int __cxa_atexit(void (*)(void*), void*, void*) { return 0; } }
static JavaVM* vm; static Core* core; static App* app; static jclass cls; static jmethodID mOpen, mSave, mCount_, mName_, mSel, mNet, mIp; static char dirtyIp[64];
static double T() { timespec t; clock_gettime(1, &t); return t.tv_sec * 1e3 + t.tv_nsec / 1e6; }
static JNIEnv* E() { JNIEnv* e = nullptr; vm->GetEnv((void**)&e, JNI_VERSION_1_6); return e; }
// JNI の NewStringUTF は 4 バイト文字を受け付けないので、バイト列で渡す
static jbyteArray bytes(JNIEnv* e, const void* d, int n) { jbyteArray a = e->NewByteArray(n); if (a) e->SetByteArrayRegion(a, 0, n, (const jbyte*)d); return a; }
static void copyStr(JNIEnv* e, jbyteArray a, char* o, int n) { int l = a ? tmin((int)e->GetArrayLength(a), n - 1) : 0; if (l) e->GetByteArrayRegion(a, 0, l, (jbyte*)o); o[l] = 0; while (l > 0 && !validUtf8(o)) o[--l] = 0; if (a) e->DeleteLocalRef(a); }
extern "C" {
JNIEXPORT jint JNI_OnLoad(JavaVM* v, void*) { vm = v; return JNI_VERSION_1_6; }
#define F(r, n) JNIEXPORT r JNICALL Java_jp_sitar_ongen_Native_##n
F(void, init)(JNIEnv* e, jclass, jclass act, jbyteArray stt) {
    if (cls) e->DeleteGlobalRef(cls); cls = (jclass)e->NewGlobalRef(act);
    mOpen = e->GetStaticMethodID(cls, "nOpen", "()V"); mSave = e->GetStaticMethodID(cls, "nSave", "([B[B[B)V"); mCount_ = e->GetStaticMethodID(cls, "nMidiCount", "(Z)I"); mName_ = e->GetStaticMethodID(cls, "nMidiName", "(ZI)[B"); mSel = e->GetStaticMethodID(cls, "nMidiSelect", "(ZI)V"); mNet = e->GetStaticMethodID(cls, "nNet", "()V"); mIp = e->GetStaticMethodID(cls, "nIp", "()[B");
    if (app) return; core = new Core; core->followHost = false; Plat p; p.android = true; p.nowMs = T;
    p.openFile = [](void*) { E()->CallStaticVoidMethod(cls, mOpen); };
    p.saveFile = [](void*, const char* n, const char* m, const unsigned char* d, int l) { JNIEnv* e = E(); jbyteArray a = bytes(e, n, (int)strlen(n)), b = bytes(e, m, (int)strlen(m)), c = bytes(e, d, l); if (e->ExceptionCheck() || !c) { e->ExceptionClear(); app->toast("メモリーが足りず書き出せませんでした"); } else e->CallStaticVoidMethod(cls, mSave, a, b, c); if (c) e->DeleteLocalRef(c); e->DeleteLocalRef(a); e->DeleteLocalRef(b); };
    p.midiCount = [](void*, bool o) { return (int)E()->CallStaticIntMethod(cls, mCount_, (jboolean)o); };
    p.midiName = [](void*, bool o, int i, char* b, int n) { JNIEnv* e = E(); copyStr(e, (jbyteArray)e->CallStaticObjectMethod(cls, mName_, (jboolean)o, i), b, n); };
    p.midiSelect = [](void*, bool o, int i) { E()->CallStaticVoidMethod(cls, mSel, (jboolean)o, i); };
    p.devScan = [](void*) { int m = 0; char b[160]; JNIEnv* e = E(); for (int i = 0, n = (int)e->CallStaticIntMethod(cls, mCount_, (jboolean)false); i < n; i++) { copyStr(e, (jbyteArray)e->CallStaticObjectMethod(cls, mName_, (jboolean)false, i), b, sizeof b); m |= 1 << st::devOf(b); } return m & ~1; };
    p.netConfig = [](void*) { E()->CallStaticVoidMethod(cls, mNet); };
    p.localIp = [](void*, char* b, int n) { JNIEnv* e = E(); copyStr(e, (jbyteArray)e->CallStaticObjectMethod(cls, mIp), b, n); };
    app = new App(core, p); app->keysView = false; if (stt) { int n = e->GetArrayLength(stt); jbyte* d = e->GetByteArrayElements(stt, nullptr); app->loadState((unsigned char*)d, n); e->ReleaseByteArrayElements(stt, d, JNI_ABORT); core->followHost = false; } }
F(void, prepare)(JNIEnv*, jclass, jint sr) { core->e.prepare((float)sr); }
F(void, render)(JNIEnv* e, jclass, jfloatArray out, jint n) {
#if defined(__aarch64__)
    unsigned long f; __asm__ volatile("mrs %0, fpcr" : "=r"(f)); __asm__ volatile("msr fpcr, %0" : : "r"(f | (1ul << 24)));
#endif
    static float L[4096], R[4096], O[8192]; n = tmin((int)n, 4096); core->process(L, R, n); for (int i = 0; i < n; i++) { O[2 * i] = L[i]; O[2 * i + 1] = R[i]; } e->SetFloatArrayRegion(out, 0, n * 2, O); }
F(jboolean, tick)(JNIEnv*, jclass) { return app->tick(); }
F(void, draw)(JNIEnv* e, jclass, jintArray px, jint w, jint h) { if (e->GetArrayLength(px) < w * h) return; jint* p = (jint*)e->GetPrimitiveArrayCritical(px, nullptr); if (!p) return; app->draw((Col*)p, w, h, w); e->ReleasePrimitiveArrayCritical(px, p, 0); }
F(void, touch)(JNIEnv*, jclass, jint kind, jint id, jfloat x, jfloat y) { if (kind == 0) app->down(id, x, y); else if (kind == 1) app->moveTo(id, x, y); else app->up(id); }
F(jbyteArray, state)(JNIEnv* e, jclass) { app->stopRec(); Vec<unsigned char> o; app->saveState(o); return bytes(e, o.d, o.n); }
F(void, opened)(JNIEnv* e, jclass, jbyteArray d, jbyteArray nm) { char b[200]; int l = tmin((int)e->GetArrayLength(nm), 199); e->GetByteArrayRegion(nm, 0, l, (jbyte*)b); b[l] = 0; int n = e->GetArrayLength(d); jbyte* p = e->GetByteArrayElements(d, nullptr); app->fileOpened((unsigned char*)p, n, b); e->ReleaseByteArrayElements(d, p, JNI_ABORT); }
F(void, toast)(JNIEnv* e, jclass, jbyteArray s) { char b[160]; int l = tmin((int)e->GetArrayLength(s), 159); e->GetByteArrayRegion(s, 0, l, (jbyte*)b); b[l] = 0; app->toast(b); }
F(void, midi)(JNIEnv*, jclass, jint a, jint b, jint c, jint n, jint dev) { unsigned char m[3] = {(unsigned char)a, (unsigned char)b, (unsigned char)c}; app->gotMidi(m, n, dev); }
F(jint, devOf)(JNIEnv* e, jclass, jbyteArray s) { char b[160]; int l = tmin((int)e->GetArrayLength(s), 159); e->GetByteArrayRegion(s, 0, l, (jbyte*)b); b[l] = 0; return st::devOf(b); }
F(void, osc)(JNIEnv* e, jclass, jbyteArray d, jint n) { unsigned char b[4096]; n = tmin((int)n, 4096); e->GetByteArrayRegion(d, 0, n, (jbyte*)b); app->oscIn_(b, n); }
F(void, sendOut)(JNIEnv*, jclass, jboolean on) { core->sendOut = on; }
// 0: なし。戻り値は st | d1<<8 | d2<<16、osc には送信用パケット(先頭 1 バイトが長さ)
F(jint, pollOut)(JNIEnv* e, jclass, jbyteArray osc) { OutMsg m; if (!core->out.pop(m)) return 0; unsigned char b[65]; int n = App::oscOutMsg(m, b + 1); b[0] = (unsigned char)n; e->SetByteArrayRegion(osc, 0, n + 1, (jbyte*)b); return m.st | m.d1 << 8 | m.d2 << 16; }
F(jint, cfg)(JNIEnv*, jclass, jint k) { return k == 0 ? app->oscIn : k == 1 ? app->oscOut : k == 2 ? app->portIn : k == 3 ? app->portOut : core->recording ? 1 : 0; }
F(jbyteArray, ip)(JNIEnv* e, jclass) { return bytes(e, app->ip, (int)strlen(app->ip)); }
}
