package jp.sitar.ongen;
import android.media.midi.MidiDeviceService;
import android.media.midi.MidiReceiver;
/** 他のアプリから MIDI 楽器として見えるようにする仮想ポート */
public final class SitarMidiService extends MidiDeviceService {
    static volatile SitarMidiService me;
    @Override public void onCreate() { super.onCreate(); me = this; MainActivity.ensureEngine(this); }
    @Override public void onDestroy() { me = null; MainActivity a = MainActivity.me; if ((a == null || !a.front) && MainActivity.audio != null) { MainActivity.audio.quit = true; MainActivity.audio = null; } super.onDestroy(); }
    @Override public MidiReceiver[] onGetInputPortReceivers() { MainActivity.ensureEngine(this); return new MidiReceiver[] { new MidiParser(0) }; }
    static void send(byte[] b, int n) { SitarMidiService s = me; if (s == null) return; try { for (MidiReceiver r : s.getOutputPortReceivers()) r.send(b, 0, n); } catch (Exception e) { } }
}
