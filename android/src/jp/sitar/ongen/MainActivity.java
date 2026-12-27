package jp.sitar.ongen;
import android.app.Activity; import android.content.ActivityNotFoundException; import android.content.Context; import android.content.Intent; import android.database.Cursor; import android.graphics.Bitmap; import android.graphics.Canvas; import android.graphics.Paint; import android.graphics.Rect; import android.media.AudioAttributes; import android.media.AudioFormat; import android.media.AudioManager; import android.media.AudioTrack; import android.media.midi.MidiDeviceInfo; import android.net.Uri; import android.os.Build; import android.os.Bundle; import android.provider.OpenableColumns; import android.view.Choreographer; import android.view.MotionEvent; import android.view.View; import android.view.WindowManager;
import java.io.*; import java.net.*; import java.nio.charset.Charset; import java.util.*;

public final class MainActivity extends Activity implements Choreographer.FrameCallback {
    static final Charset U8 = Charset.forName("UTF-8"); static MainActivity me; static boolean ready; static Audio audio; static Io io; static Context appCtx;
    static byte[] pendingSave; Surf surf; boolean front;

    static File stateFile(Context c) { return new File(c.getFilesDir(), "state.bin"); }
    static byte[] readStream(InputStream in, int lim) throws IOException { try { ByteArrayOutputStream o = new ByteArrayOutputStream(); byte[] b = new byte[65536]; int n; while ((n = in.read(b)) > 0) { o.write(b, 0, n); if (o.size() > lim) throw new IOException("too large"); } return o.toByteArray(); } finally { in.close(); } }
    static synchronized void ensureEngine(Context c) {
        if (ready) { if (audio == null) startAudio(); return; } appCtx = c.getApplicationContext(); byte[] s = null; try { File f = stateFile(c); if (f.exists()) s = readStream(new FileInputStream(f), 256 << 20); } catch (Throwable e) { s = null; }
        Native.init(MainActivity.class, s); ready = true; startAudio(); io = new Io(); io.start(); }
    static void startAudio() { audio = new Audio(); audio.start(); }

    @Override protected void onCreate(Bundle b) {
        super.onCreate(b); me = this; ensureEngine(this); getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON); setVolumeControlStream(AudioManager.STREAM_MUSIC);
        if (Build.VERSION.SDK_INT >= 28) try { WindowManager.LayoutParams p = getWindow().getAttributes(); WindowManager.LayoutParams.class.getField("layoutInDisplayCutoutMode").setInt(p, 1); getWindow().setAttributes(p); } catch (Exception e) { }
        surf = new Surf(this); setContentView(surf); Midi.start(this); if (b == null) openIntent(getIntent()); }
    @Override protected void onNewIntent(Intent i) { super.onNewIntent(i); openIntent(i); }
    void openIntent(Intent i) { if (i != null && Intent.ACTION_VIEW.equals(i.getAction()) && i.getData() != null) load(i.getData()); }
    @Override protected void onResume() { super.onResume(); me = this; front = true; if (audio == null) startAudio(); Choreographer.getInstance().postFrameCallback(this); surf.immersive(); }
    @Override protected void onPause() { super.onPause(); front = false; for (int i = 0; i < 10; i++) Native.touch(2, i, 0, 0); save(); }
    @Override protected void onStop() { super.onStop(); if (SitarMidiService.me == null && pendingSave == null && !choosing && audio != null) { audio.quit = true; audio = null; } }
    boolean choosing;
    @Override protected void onDestroy() { if (me == this) me = null; super.onDestroy(); }
    @Override public void onWindowFocusChanged(boolean f) { super.onWindowFocusChanged(f); if (f) surf.immersive(); }
    static void save() { try { File f = stateFile(appCtx), t = new File(f.getPath() + ".tmp"); FileOutputStream o = new FileOutputStream(t); try { o.write(Native.state()); } finally { o.close(); } t.renameTo(f); } catch (Throwable e) { } }
    @Override public void doFrame(long t) { if (!front) return; if (Native.tick()) surf.invalidate(); Choreographer.getInstance().postFrameCallback(this); }
    static void toast(String s) { Native.toast(s.getBytes(U8)); }

    // ---- C++ から呼ばれる ----
    static void nOpen() { MainActivity a = me; if (a == null) return; Intent i = new Intent(Intent.ACTION_OPEN_DOCUMENT); i.addCategory(Intent.CATEGORY_OPENABLE); i.setType("*/*"); i.putExtra(Intent.EXTRA_MIME_TYPES, new String[] {"audio/midi", "audio/x-midi", "audio/mid", "audio/sp-midi", "application/octet-stream"}); a.launch(i, 1); }
    static void nSave(byte[] name, byte[] mime, byte[] data) { MainActivity a = me; if (a == null) return; pendingSave = data; Intent i = new Intent(Intent.ACTION_CREATE_DOCUMENT); i.addCategory(Intent.CATEGORY_OPENABLE); i.setType(new String(mime, U8)); i.putExtra(Intent.EXTRA_TITLE, new String(name, U8)); a.launch(i, 2); }
    void launch(Intent i, int code) { try { choosing = true; startActivityForResult(i, code); } catch (ActivityNotFoundException e) { choosing = false; pendingSave = null; toast("ファイル選択アプリが見つかりません"); } }
    static int nMidiCount(boolean out) { return Midi.list(out).size(); }
    static byte[] nMidiName(boolean out, int i) { List<MidiDeviceInfo> l = Midi.list(out); return (i < l.size() ? Midi.name(l.get(i)) : "").getBytes(U8); }
    static void nMidiSelect(boolean out, int i) { Midi.select(out, i); }
    static void nNet() { if (io != null) io.dirty = true; }
    static long ipT; static byte[] ipB = new byte[0];
    static byte[] nIp() { long t = System.currentTimeMillis(); if (t - ipT > 5000) { ipT = t; ipB = new byte[0]; try { for (NetworkInterface n : Collections.list(NetworkInterface.getNetworkInterfaces())) if (n.isUp() && !n.isLoopback()) for (InetAddress a : Collections.list(n.getInetAddresses())) if (a instanceof Inet4Address && (ipB.length == 0 || n.getName().startsWith("wlan"))) ipB = a.getHostAddress().getBytes(U8); } catch (Exception e) { } } return ipB; }

    @Override protected void onActivityResult(int rq, int rc, Intent d) {
        choosing = false; byte[] s = pendingSave; if (rq == 2) pendingSave = null; if (rc != RESULT_OK || d == null || d.getData() == null) return; Uri u = d.getData();
        if (rq == 1) load(u); else if (rq == 2 && s != null) { String n = label(u); try { OutputStream o = getContentResolver().openOutputStream(u, "w"); try { o.write(s); } finally { o.close(); } toast("「" + n + "」に保存しました"); } catch (Exception e) { toast("「" + n + "」に保存できませんでした"); } } }
    String label(Uri u) { try { Cursor c = getContentResolver().query(u, new String[] {OpenableColumns.DISPLAY_NAME}, null, null, null); if (c != null) try { if (c.moveToFirst() && c.getString(0) != null) return c.getString(0); } finally { c.close(); } } catch (Exception e) { } String p = u.getLastPathSegment(); return p == null ? "曲" : p; }
    void load(Uri u) { try { Native.opened(readStream(getContentResolver().openInputStream(u), 32 << 20), label(u).getBytes(U8)); } catch (Exception e) { toast("ファイルを読めませんでした"); } }

    // ---- 画面 ----
    static final class Surf extends View {
        Bitmap bm; int[] px; int w, h; final Rect src = new Rect(), dst = new Rect(); final Paint p = new Paint(Paint.FILTER_BITMAP_FLAG);
        Surf(Context c) { super(c); setBackgroundColor(0xFF0B1D1F); }
        void immersive() { setSystemUiVisibility(SYSTEM_UI_FLAG_IMMERSIVE_STICKY | SYSTEM_UI_FLAG_FULLSCREEN | SYSTEM_UI_FLAG_HIDE_NAVIGATION | SYSTEM_UI_FLAG_LAYOUT_STABLE | SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN | SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION); }
        @Override protected void onSizeChanged(int W, int H, int ow, int oh) { if (W < 2 || H < 2) return; float k = Math.min(1f, 1600f / Math.max(W, H)); w = Math.max(2, Math.round(W * k)); h = Math.max(2, Math.round(H * k)); bm = Bitmap.createBitmap(w, h, Bitmap.Config.ARGB_8888); bm.setHasAlpha(false); px = new int[w * h]; src.set(0, 0, w, h); dst.set(0, 0, W, H); }
        @Override protected void onDraw(Canvas c) { if (bm == null) return; Native.draw(px, w, h); bm.setPixels(px, 0, w, 0, 0, w, h); c.drawBitmap(bm, src, dst, p); }
        @Override public boolean onTouchEvent(MotionEvent e) { if (bm == null) return true; float k = (float) w / getWidth(); int a = e.getActionMasked();
            if (a == MotionEvent.ACTION_DOWN || a == MotionEvent.ACTION_POINTER_DOWN) { int i = e.getActionIndex(); Native.touch(0, e.getPointerId(i), e.getX(i) * k, e.getY(i) * k); }
            else if (a == MotionEvent.ACTION_MOVE) for (int i = 0; i < e.getPointerCount(); i++) Native.touch(1, e.getPointerId(i), e.getX(i) * k, e.getY(i) * k);
            else if (a == MotionEvent.ACTION_UP || a == MotionEvent.ACTION_POINTER_UP) Native.touch(2, e.getPointerId(e.getActionIndex()), 0, 0); else if (a == MotionEvent.ACTION_CANCEL) for (int i = 0; i < 10; i++) Native.touch(2, i, 0, 0); return true; }
    }
    // ---- 音声 ----
    static final class Audio extends Thread {
        volatile boolean quit;
        Audio() { super("audio"); }
        static final Object lock = new Object();
        @Override public void run() { synchronized (lock) {
            android.os.Process.setThreadPriority(android.os.Process.THREAD_PRIORITY_URGENT_AUDIO); AudioManager am = (AudioManager) appCtx.getSystemService(Context.AUDIO_SERVICE); int sr = 48000, fr = 192; try { sr = Integer.parseInt(am.getProperty(AudioManager.PROPERTY_OUTPUT_SAMPLE_RATE)); fr = Integer.parseInt(am.getProperty(AudioManager.PROPERTY_OUTPUT_FRAMES_PER_BUFFER)); } catch (Exception e) { }
            fr = Math.max(64, Math.min(fr, 1024)); Native.prepare(sr); float[] b = new float[fr * 2];
            while (!quit) { AudioTrack t = null; try { t = make(sr, fr); t.play(); int xr = 0, n = 0; while (!quit) { Native.render(b, fr); if (t.write(b, 0, fr * 2, AudioTrack.WRITE_BLOCKING) < 0) break; if (Build.VERSION.SDK_INT >= 24 && (++n & 63) == 0) { int u = call(t, "getUnderrunCount"); if (u > xr) { xr = u; grow(t, fr); } } } } catch (Throwable e) { try { Thread.sleep(300); } catch (InterruptedException x) { return; } } finally { if (t != null) try { t.release(); } catch (Exception e) { } } } } }
        // 新しい Android の低遅延設定は、ある端末でだけ使う
        static AudioTrack make(int sr, int fr) {
            AudioFormat f = new AudioFormat.Builder().setEncoding(AudioFormat.ENCODING_PCM_FLOAT).setSampleRate(sr).setChannelMask(AudioFormat.CHANNEL_OUT_STEREO).build(); int min = AudioTrack.getMinBufferSize(sr, AudioFormat.CHANNEL_OUT_STEREO, AudioFormat.ENCODING_PCM_FLOAT);
            AudioAttributes.Builder at = new AudioAttributes.Builder().setUsage(AudioAttributes.USAGE_MEDIA).setContentType(AudioAttributes.CONTENT_TYPE_MUSIC); if (Build.VERSION.SDK_INT < 26) at.setFlags(256);
            AudioTrack.Builder b = new AudioTrack.Builder().setAudioAttributes(at.build()).setAudioFormat(f).setTransferMode(AudioTrack.MODE_STREAM).setBufferSizeInBytes(Math.max(min, fr * 8 * 4));
            if (Build.VERSION.SDK_INT >= 26) try { AudioTrack.Builder.class.getMethod("setPerformanceMode", int.class).invoke(b, 1); } catch (Exception e) { }
            AudioTrack t = b.build(); setSize(t, fr * 2); return t; }
        static int call(AudioTrack t, String m) { try { return (Integer) AudioTrack.class.getMethod(m).invoke(t); } catch (Exception e) { return 0; } }
        static void setSize(AudioTrack t, int n) { if (Build.VERSION.SDK_INT >= 24) try { AudioTrack.class.getMethod("setBufferSizeInFrames", int.class).invoke(t, n); } catch (Exception e) { } }
        static void grow(AudioTrack t, int fr) { int n = call(t, "getBufferSizeInFrames"); if (n > 0 && n < fr * 16) setSize(t, n + fr); }
    }
}
