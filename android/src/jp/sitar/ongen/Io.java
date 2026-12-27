package jp.sitar.ongen;
import java.net.*;
/** OSC の送受信と MIDI 出力 */
final class Io extends Thread {
    volatile boolean dirty = true; Io() { super("io"); setDaemon(true); }
    @Override public void run() {
        DatagramSocket in = null, out = null; InetAddress to = null; int port = 9001; byte[] rb = new byte[4096], ob = new byte[65], mb = new byte[3], pk = new byte[64]; DatagramPacket rp = new DatagramPacket(rb, rb.length);
        while (true) { try {
            if (dirty) { dirty = false; if (in != null) { in.close(); in = null; } if (Native.cfg(0) != 0) try { in = new DatagramSocket(null); in.setReuseAddress(true); in.bind(new InetSocketAddress(Native.cfg(2))); in.setSoTimeout(3); } catch (Exception e) { if (in != null) in.close(); in = null; }
                to = null; port = Native.cfg(3); if (Native.cfg(1) != 0) { String s = new String(Native.ip(), MainActivity.U8); if (s.matches("\\d{1,3}(\\.\\d{1,3}){3}")) { to = InetAddress.getByName(s); if (out == null) out = new DatagramSocket(); } } }
            Native.sendOut(to != null || Midi.outPort != null || SitarMidiService.me != null); int m;
            while ((m = Native.pollOut(ob)) != 0) { mb[0] = (byte) m; mb[1] = (byte) (m >> 8); mb[2] = (byte) (m >> 16); int h = m & 0xF0, n = h == 0xC0 || h == 0xD0 ? 2 : 3; Midi.send(mb, n); SitarMidiService.send(mb, n); if (to != null && ob[0] > 0) { System.arraycopy(ob, 1, pk, 0, ob[0]); out.send(new DatagramPacket(pk, ob[0], to, port)); } }
            if (in == null) { Thread.sleep(3); continue; } rp.setLength(rb.length); try { in.receive(rp); Native.osc(rb, rp.getLength()); } catch (SocketTimeoutException e) { }
        } catch (InterruptedException e) { return; } catch (Exception e) { try { Thread.sleep(50); } catch (InterruptedException x) { return; } } } }
}
