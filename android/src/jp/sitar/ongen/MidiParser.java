package jp.sitar.ongen;
import android.media.midi.MidiReceiver;
/** 届いたバイト列を 1 メッセージずつに分ける(ランニングステータス対応) */
final class MidiParser extends MidiReceiver {
    private final int dev; MidiParser(int dev) { this.dev = dev; }
    private int st, need, have, d1; private boolean syx;
    @Override public void onSend(byte[] m, int off, int n, long ts) {
        synchronized (MidiParser.class) { for (int i = off; i < off + n; i++) { int b = m[i] & 255;
            if (b >= 0xF8) { Native.midi(b, 0, 0, 1, dev); continue; }
            if (b >= 0x80) { syx = b == 0xF0; have = 0; if (b >= 0xF0) { st = 0; continue; } st = b; int h = b & 0xF0; need = h == 0xC0 || h == 0xD0 ? 1 : 2; continue; }
            if (syx || st == 0) continue;
            if (have == 0 && need == 2) { d1 = b; have = 1; } else { if (need == 1) Native.midi(st, b, 0, 2, dev); else Native.midi(st, d1, b, 3, dev); have = 0; } } } }
}
