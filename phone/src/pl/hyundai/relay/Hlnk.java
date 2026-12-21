package pl.hyundai.relay;

import java.io.IOException;
import java.util.ArrayDeque;
import java.util.zip.CRC32;

/**
 * HLNK, relay end (answers HELLO). Same wire format as Relay/hlnk.py (the reference):
 * 16-byte header (magic "HL", type, flags, seq, ack, len, session), payload, zero padding, CRC32.
 * Every frame length is a multiple of 4 and never of 512; one frame = one USB write (= one transfer).
 * Pure Java (no Android classes) so it is tested on the desktop JVM against the Python reference.
 */
public final class Hlnk {
    public interface Io {
        void writeFrame(byte[] f) throws IOException;          // one USB transfer
        void deliver(byte[] b, int off, int len);              // in-order payload from the head unit
        default boolean pending() { return false; }            // frames not yet written to USB
        void session(boolean up, long nonce, int mode);        // HELLO (new session, mode 0 AA / 1 files) / BYE
    }

    /** Version 2: HELLO may carry a mode word (MODE_FILES: the DATA stream is a batch of files, see FileSink). */
    /** Version 3: the HELLO answer carries the phone clock (u32 unix seconds UTC, u32 ms) for the radio's clock. */
    public static final int MAGIC = 0x4C48, VERSION = 3, DATA = 1, ACK = 2, HELLO = 3, BYE = 5;
    public static final int MODE_AA = 0, MODE_FILES = 1;
    public static final int MAX_PAYLOAD = 4000, WINDOW = 16, HDR = 16;
    public static final long RTO_MS = 300;     // was 150; the radio uses 300 (hlnk103.c HL_RTO): fewer useless repeats under load

    private final Io io;
    private final byte[] buf = new byte[65536];
    private int blen;
    private boolean up;
    private long nonce = -1;
    private int session, mode;
    private int txSeq, rxNext, lastAck, dupAcks;
    private long sentAt;
    private final ArrayDeque<Object[]> unacked = new ArrayDeque<>();   // {Integer seq, byte[] frame}

    public long txFrames, rxFrames, retransmits, fastRetransmits, crcErrors, resyncBytes, outOfOrder, sessions, byes;

    public Hlnk(Io io) { this.io = io; }

    public static int frameTotal(int n) {
        int t = HDR + n + ((4 - (n & 3)) & 3) + 4;
        return (t % 512 == 0) ? t + 4 : t;
    }

    public static byte[] build(int type, int seq, int ack, int session, byte[] p, int off, int n) {
        int t = frameTotal(n);
        byte[] f = new byte[t];
        put16(f, 0, MAGIC); f[2] = (byte) type; f[3] = 0;
        put32(f, 4, seq); put32(f, 8, ack); put16(f, 12, n); put16(f, 14, session);
        if (n > 0) System.arraycopy(p, off, f, HDR, n);
        CRC32 c = new CRC32(); c.update(f, 0, t - 4);
        put32(f, t - 4, (int) c.getValue());
        return f;
    }

    static void put16(byte[] b, int i, int v) { b[i] = (byte) v; b[i + 1] = (byte) (v >>> 8); }
    static void put32(byte[] b, int i, int v) { b[i] = (byte) v; b[i + 1] = (byte) (v >>> 8); b[i + 2] = (byte) (v >>> 16); b[i + 3] = (byte) (v >>> 24); }
    static int get16(byte[] b, int i) { return (b[i] & 0xff) | (b[i + 1] & 0xff) << 8; }
    static int get32(byte[] b, int i) { return (b[i] & 0xff) | (b[i + 1] & 0xff) << 8 | (b[i + 2] & 0xff) << 16 | (b[i + 3] & 0xff) << 24; }

    public synchronized boolean isUp() { return up; }

    private void send(byte[] f) throws IOException { io.writeFrame(f); txFrames++; }

    /** Bytes from the phone side (TCP); blocks while the window is full. Returns false if the session ended. */
    public synchronized boolean sendData(byte[] b, int off, int n) throws IOException, InterruptedException {
        int start = session;
        while (n > 0) {
            while (up && session == start && unacked.size() >= WINDOW) wait(50);
            if (!up || session != start) return false;
            int k = Math.min(n, MAX_PAYLOAD);
            byte[] f = build(DATA, txSeq, rxNext, session, b, off, k);
            if (unacked.isEmpty()) sentAt = System.currentTimeMillis();
            unacked.addLast(new Object[]{txSeq, f}); txSeq++;
            send(f); off += k; n -= k;
        }
        return true;
    }

    /** Ends the session (phone side closed); the reason text travels in the BYE payload (UTF-8). */
    public synchronized void bye(String why) throws IOException {
        if (up) {
            byte[] r = why.getBytes(java.nio.charset.StandardCharsets.UTF_8);
            int n = Math.min(r.length, 200);
            send(build(BYE, 0, rxNext, session, r, 0, n)); up = false; byes++; notifyAll();
        }
    }

    /** Timer, about every 20 ms: retransmission after RTO. Not while earlier frames still wait for the cable: copies
     *  would only pile up behind them (radio busy for a moment, e.g. starting its player). */
    public synchronized void poll() throws IOException {
        if (!unacked.isEmpty() && io.pending()) { sentAt = System.currentTimeMillis(); return; }
        if (!unacked.isEmpty() && System.currentTimeMillis() - sentAt > RTO_MS) retransmit();
    }

    private void retransmit() throws IOException {
        for (Object[] u : unacked) { send((byte[]) u[1]); retransmits++; }
        sentAt = System.currentTimeMillis();
    }

    /** pure: an ACK frame (only those count as duplicates; DATA frames merely repeat the ack). */
    private void acked(int ack, boolean pure) throws IOException {
        int before = unacked.size();
        while (!unacked.isEmpty() && ((Integer) unacked.peekFirst()[0] - ack) < 0) unacked.pollFirst();
        if (unacked.size() < before) { sentAt = System.currentTimeMillis(); dupAcks = 0; notifyAll(); }
        else if (pure && !unacked.isEmpty() && ack == lastAck && ++dupAcks == 3) { fastRetransmits++; retransmit(); }
        lastAck = ack;
    }

    /** Bytes read from USB (one transfer or less/more; parsed as a stream). */
    public synchronized void feed(byte[] d, int off, int n) throws IOException {
        if (blen + n > buf.length) { blen = 0; resyncBytes += n; return; }
        System.arraycopy(d, off, buf, blen, n); blen += n;
        int p = 0;
        while (blen - p >= HDR) {
            int type = buf[p + 2] & 0xff, len = get16(buf, p + 12);
            if (get16(buf, p) != MAGIC || len > MAX_PAYLOAD || (type != DATA && type != ACK && type != HELLO && type != BYE)) {
                p += 4; resyncBytes += 4; continue;
            }
            int t = frameTotal(len);
            if (blen - p < t) break;
            CRC32 c = new CRC32(); c.update(buf, p, t - 4);
            if ((int) c.getValue() != get32(buf, p + t - 4)) { crcErrors++; p += 4; resyncBytes += 4; continue; }
            frame(type, get32(buf, p + 4), get32(buf, p + 8), get16(buf, p + 14), p + HDR, len);
            p += t;
        }
        System.arraycopy(buf, p, buf, 0, blen - p); blen -= p;
    }

    private void frame(int type, int seq, int ack, int sess, int po, int len) throws IOException {
        rxFrames++;
        if (type == HELLO && len >= 8) {
            long n = get32(buf, po) & 0xffffffffL;
            if (!(up && n == nonce)) {
                if (up) io.session(false, nonce, mode);
                nonce = n; session = (int) (n & 0xffff); txSeq = rxNext = lastAck = dupAcks = 0; unacked.clear();
                mode = len >= 12 ? get32(buf, po + 8) : MODE_AA;
                up = true; sessions++; notifyAll(); io.session(true, n, mode);
            }
            long now = System.currentTimeMillis();
            byte[] p = new byte[16]; put32(p, 0, (int) n); put32(p, 4, VERSION);
            put32(p, 8, (int) (now / 1000)); put32(p, 12, (int) (now % 1000));
            send(build(HELLO, 0, rxNext, session, p, 0, 16));
            return;
        }
        if (!up || sess != session) return;
        if (type == BYE) { up = false; byes++; notifyAll(); io.session(false, nonce, mode); return; }
        acked(ack, type == ACK);
        if (type == DATA) {
            if (seq == rxNext) { rxNext++; io.deliver(buf, po, len); } else outOfOrder++;
            send(build(ACK, 0, rxNext, session, null, 0, 0));
        }
    }

    public synchronized String stats() {
        return T.t("sesje ", "sessions ") + sessions + T.t(", ramki tx ", ", frames tx ") + txFrames + " rx " + rxFrames + T.t(", ponowienia ", ", repeated ") + retransmits
                + T.t(" (szybkie ", " (fast ") + fastRetransmits + T.t("), bledy CRC ", "), CRC errors ") + crcErrors + T.t(", poza kolejnoscia ", ", out of order ") + outOfOrder;
    }
}
