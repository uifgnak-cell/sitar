package jp.sitar.ongen;
final class Native {
    static { System.loadLibrary("sitar"); }
    static native void init(Class<?> act, byte[] state); static native void prepare(int sr); static native void render(float[] out, int frames);
    static native boolean tick(); static native void draw(int[] px, int w, int h); static native void touch(int kind, int id, float x, float y);
    static native byte[] state(); static native void opened(byte[] d, byte[] name); static native void toast(byte[] s);
    static native void midi(int a, int b, int c, int n, int dev); static native int devOf(byte[] name); static native void osc(byte[] d, int n); static native void sendOut(boolean on); static native int pollOut(byte[] osc);
    static native int cfg(int k); static native byte[] ip();
}
