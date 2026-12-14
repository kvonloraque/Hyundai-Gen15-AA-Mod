import pl.hyundai.relay.Hlnk;

import java.io.DataInputStream;
import java.io.DataOutputStream;
import java.io.IOException;
import java.util.concurrent.LinkedBlockingQueue;

/** Desktop test peer: the relay end of HLNK in loopback. stdin/stdout carry USB transfers as [u32 BE length][bytes];
 *  delivered payload is echoed back through sendData from a separate thread (as the app's TCP side would). */
public class HlnkPeer {
    public static void main(String[] a) throws Exception {
        DataInputStream in = new DataInputStream(System.in);
        DataOutputStream out = new DataOutputStream(System.out);
        LinkedBlockingQueue<byte[]> echo = new LinkedBlockingQueue<>();
        Hlnk[] h = new Hlnk[1];
        // optional argument: directory for MODE_FILES sessions (files saved there through FileSink)
        final java.io.File dir = a.length > 0 ? new java.io.File(a[0]) : null;
        final pl.hyundai.relay.FileSink[] sink = new pl.hyundai.relay.FileSink[1];
        h[0] = new Hlnk(new Hlnk.Io() {
            public void writeFrame(byte[] f) throws IOException { synchronized (out) { out.writeInt(f.length); out.write(f); out.flush(); } }
            public void deliver(byte[] b, int off, int len) {
                if (sink[0] != null) { try { sink[0].feed(b, off, len); } catch (IOException x) { System.err.println("sink " + x); } return; }
                byte[] c = new byte[len]; System.arraycopy(b, off, c, 0, len); echo.add(c);
            }
            public void session(boolean up, long nonce, int mode) {
                System.err.println("session " + up + " " + nonce + " mode " + mode);
                if (up && mode == Hlnk.MODE_FILES && dir != null) sink[0] = new pl.hyundai.relay.FileSink(new pl.hyundai.relay.FileSink.Saver() {
                    public void save(String name, byte[] d) throws IOException { java.nio.file.Files.write(new java.io.File(dir, name).toPath(), d); }
                    public void done() { System.err.println("files done"); }
                });
                else if (!up && sink[0] != null) { System.err.println("files " + sink[0].files + " bytes " + sink[0].bytes + " finished " + sink[0].finished); sink[0] = null; }
            }
        });
        Thread e = new Thread(() -> {
            try { while (true) { byte[] c = echo.take(); if (c.length == 0) return; h[0].sendData(c, 0, c.length); } }
            catch (Exception x) { x.printStackTrace(); }
        });
        e.setDaemon(true); e.start();
        Thread t = new Thread(() -> {
            try { while (true) { Thread.sleep(20); h[0].poll(); } } catch (Exception x) { }
        });
        t.setDaemon(true); t.start();
        while (true) {
            int n;
            try { n = in.readInt(); } catch (IOException eof) { break; }
            if (n == 0) break;
            byte[] b = new byte[n]; in.readFully(b); h[0].feed(b, 0, n);
        }
        System.err.println("stats " + h[0].stats());
    }
}
