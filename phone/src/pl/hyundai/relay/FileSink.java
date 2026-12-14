package pl.hyundai.relay;

import java.io.ByteArrayOutputStream;
import java.io.IOException;

/**
 * HLNK MODE_FILES, relay end: the DATA stream is a batch of files from the radio (its reports).
 * Record: "HLF1", u16 name length, name (ASCII), u32 size, data; "HLFE" ends the batch. Same as hlnk.FileSink.
 * Pure Java (no Android classes) so it is tested on the desktop JVM.
 */
public final class FileSink {
    public interface Saver {
        void save(String name, byte[] data) throws IOException;
        void done();
    }

    private final Saver saver;
    private final ByteArrayOutputStream acc = new ByteArrayOutputStream();
    public int files;
    public long bytes;
    public boolean finished;

    public FileSink(Saver saver) { this.saver = saver; }

    public void feed(byte[] b, int off, int n) throws IOException {
        acc.write(b, off, n);
        byte[] a = acc.toByteArray();
        int p = 0;
        for (;;) {
            if (a.length - p >= 4 && a[p] == 'H' && a[p + 1] == 'L' && a[p + 2] == 'F' && a[p + 3] == 'E') {
                p += 4; finished = true; saver.done(); continue;
            }
            if (a.length - p < 6) break;
            if (!(a[p] == 'H' && a[p + 1] == 'L' && a[p + 2] == 'F' && a[p + 3] == '1')) throw new IOException("zly rekord pliku");
            int nl = Hlnk.get16(a, p + 4);
            if (a.length - p < 10 + nl) break;
            long size = Hlnk.get32(a, p + 6 + nl) & 0xffffffffL;
            if (size > 64L * 1024 * 1024) throw new IOException("plik za duzy: " + size);
            if (a.length - p < 10 + nl + size) break;
            String name = safeName(new String(a, p + 6, nl, java.nio.charset.StandardCharsets.US_ASCII));
            byte[] d = new byte[(int) size];
            System.arraycopy(a, p + 10 + nl, d, 0, (int) size);
            saver.save(name, d); files++; bytes += size;
            p += 10 + nl + (int) size;
        }
        acc.reset();
        acc.write(a, p, a.length - p);
    }

    public static String safeName(String n) {
        StringBuilder s = new StringBuilder();
        for (char c : n.toCharArray()) s.append(Character.isLetterOrDigit(c) && c < 128 || c == '-' || c == '_' || c == '.' ? c : '_');
        String r = s.length() > 100 ? s.substring(0, 100) : s.toString();
        while (r.startsWith(".")) r = r.substring(1);
        return r.isEmpty() ? "plik" : r;
    }
}
