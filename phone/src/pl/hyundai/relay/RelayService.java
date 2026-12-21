package pl.hyundai.relay;

import android.app.Notification;
import android.app.NotificationChannel;
import android.app.NotificationManager;
import android.app.Service;
import android.content.Intent;
import android.content.pm.ServiceInfo;
import android.hardware.usb.UsbAccessory;
import android.hardware.usb.UsbManager;
import android.os.Build;
import android.os.IBinder;
import android.os.ParcelFileDescriptor;
import android.os.PowerManager;

import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.net.InetSocketAddress;
import java.net.Socket;
import java.util.concurrent.LinkedBlockingQueue;

/**
 * The relay: USB accessory (radio, HLNK) <-> TCP 127.0.0.1:5277 (Android Auto head unit server).
 * The Android Auto stream is copied unchanged; HLNK adds CRC32 + retransmission below TLS.
 * Threads: USB reader (feeds HLNK), timer (retransmission), per session: TCP reader (-> HLNK) and TCP writer
 * (HLNK deliveries via a queue, so the USB reader never blocks on TCP).
 */
public class RelayService extends Service {
    static volatile String status = T.t("nieaktywny", "not active");
    private static volatile Hlnk link;

    private ParcelFileDescriptor pfd;
    private FileOutputStream usbOut;
    private volatile boolean running;
    private volatile Socket sock;
    private volatile long sessionNonce;
    private volatile boolean connecting;
    private final LinkedBlockingQueue<byte[]> toTcp = new LinkedBlockingQueue<>();
    private final LinkedBlockingQueue<byte[]> toUsb = new LinkedBlockingQueue<>();
    private volatile boolean usbWriting;
    private PowerManager.WakeLock wake;
    // the wake lock had one 4 h limit and was never renewed: on longer trips the phone could sleep mid-session
    private static final long WAKE_MS = 4 * 3600 * 1000L, WAKE_RENEW_MS = 3600 * 1000L;
    private long wakeAt;

    static String linkStats() { Hlnk l = link; return l == null ? "" : "HLNK: " + l.stats(); }

    @Override public IBinder onBind(Intent i) { return null; }

    @Override
    public int onStartCommand(Intent intent, int flags, int id) {
        foreground();
        UsbAccessory a = intent == null ? null : intent.getParcelableExtra(UsbManager.EXTRA_ACCESSORY);
        if (a == null) { if (!running) stopSelf(); return START_NOT_STICKY; }
        if (running) { Log.add(T.t("Przekaznik juz dziala", "The relay is already running")); return START_NOT_STICKY; }
        pfd = ((UsbManager) getSystemService(USB_SERVICE)).openAccessory(a);
        if (pfd == null) { status = T.t("nie udalo sie otworzyc akcesorium USB", "could not open the USB accessory"); Log.add(status); stopSelf(); return START_NOT_STICKY; }
        usbOut = new FileOutputStream(pfd.getFileDescriptor());
        running = true;
        wake = ((PowerManager) getSystemService(POWER_SERVICE)).newWakeLock(PowerManager.PARTIAL_WAKE_LOCK, "HyundaiRelay:link");
        wake.setReferenceCounted(false);   // one release() frees it; acquire(timeout) again only moves the deadline
        wake.acquire(WAKE_MS);
        link = new Hlnk(new Hlnk.Io() {
            // never write USB on the reader/timer threads: if both ends block in a write, neither reads -> deadlock
            public void writeFrame(byte[] f) { toUsb.add(f); }
            public boolean pending() { return usbWriting || !toUsb.isEmpty(); }
            public void deliver(byte[] b, int off, int len) { byte[] c = new byte[len]; System.arraycopy(b, off, c, 0, len); (filesMode ? toFiles : toTcp).add(c); }
            public void session(boolean up, long nonce, int mode) {
                if (up && mode == Hlnk.MODE_FILES) { closeTcp(T.t("radio wysyla raporty", "the radio sends reports")); filesMode = true; toFiles.add(START); }
                else if (up) { filesMode = false; openTcp(nonce); }
                else if (filesMode) { filesMode = false; toFiles.add(END); }
                else closeTcp(T.t("koniec sesji radia", "session ended by the radio"));
            }
        });
        status = T.t("czeka na radio (HELLO)", "waiting for the radio (HELLO)");
        Log.add(T.t("USB otwarte, czekam na HELLO z radia", "USB open, waiting for HELLO from the radio"));
        new Thread(this::usbReader, "usb-reader").start();
        new Thread(this::timer, "hlnk-timer").start();
        new Thread(this::tcpWriter, "tcp-writer").start();
        new Thread(this::usbWriter, "usb-writer").start();
        new Thread(this::fileWriter, "file-writer").start();
        return START_NOT_STICKY;
    }

    // ---- radio reports (HLNK MODE_FILES) -> Download/HyundaiRaporty/<date_time>/ (MediaStore, no permission)
    private static final byte[] START = new byte[0], END = new byte[0];
    private volatile boolean filesMode;
    private final LinkedBlockingQueue<byte[]> toFiles = new LinkedBlockingQueue<>();
    static volatile String lastReports = "";

    private void fileWriter() {
        FileSink sink = null; String dir = null;
        try {
            while (running) {
                byte[] c = toFiles.take();
                if (c == START) {
                    dir = "HyundaiRaporty/" + new java.text.SimpleDateFormat("yyyy-MM-dd_HH-mm-ss", java.util.Locale.US).format(new java.util.Date());
                    final String d = dir;
                    sink = new FileSink(new FileSink.Saver() {
                        public void save(String name, byte[] data) throws IOException { saveDownload(d, name, data); }
                        public void done() { }
                    });
                    status = T.t("odbieram raporty z radia", "receiving reports from the radio"); Log.add(T.t("Radio wysyla raporty -> Pobrane/", "The radio sends reports -> Download/") + dir);
                } else if (c == END) {
                    if (sink != null) {
                        lastReports = T.t("Pobrane/", "Download/") + dir + T.t(": plikow ", ": files ") + sink.files + ", " + sink.bytes / 1024 + " KB" + (sink.finished ? "" : T.t(" (NIEPELNE)", " (INCOMPLETE)"));
                        Log.add(T.t("Raporty z radia zapisane: ", "Reports from the radio saved: ") + lastReports);
                    }
                    sink = null; if (running) status = T.t("czeka na radio (HELLO)", "waiting for the radio (HELLO)");
                } else if (sink != null) {
                    try { sink.feed(c, 0, c.length); }
                    catch (IOException e) { Log.add(T.t("Zapis raportu: ", "Saving a report: ") + e.getMessage()); sink = null; }
                }
            }
        } catch (InterruptedException ignored) { }
    }

    private void saveDownload(String dir, String name, byte[] data) throws IOException {
        if (Build.VERSION.SDK_INT < 29) {      // Android 8 and 9: no MediaStore.Downloads; the app's own folder needs no permission
            java.io.File f = new java.io.File(getExternalFilesDir(null), dir);
            if (!f.isDirectory() && !f.mkdirs()) throw new IOException("brak folderu " + f);
            try (FileOutputStream o = new FileOutputStream(new java.io.File(f, name))) { o.write(data); }
            Log.add(T.t("Zapisano ", "Saved ") + f + "/" + name + " (" + data.length / 1024 + " KB)");
            return;
        }
        android.content.ContentValues v = new android.content.ContentValues();
        v.put(android.provider.MediaStore.MediaColumns.DISPLAY_NAME, name);
        v.put(android.provider.MediaStore.MediaColumns.MIME_TYPE, "text/plain");
        v.put(android.provider.MediaStore.MediaColumns.RELATIVE_PATH, android.os.Environment.DIRECTORY_DOWNLOADS + "/" + dir);
        android.net.Uri u = getContentResolver().insert(android.provider.MediaStore.Downloads.EXTERNAL_CONTENT_URI, v);
        if (u == null) throw new IOException("MediaStore odmowil: " + name);
        try (OutputStream o = getContentResolver().openOutputStream(u)) {
            if (o == null) throw new IOException("brak strumienia: " + name);
            o.write(data);
        }
        Log.add(T.t("Zapisano ", "Saved ") + name + " (" + data.length / 1024 + " KB)");
    }

    private void foreground() {
        NotificationManager nm = (NotificationManager) getSystemService(NOTIFICATION_SERVICE);
        Notification.Builder nb;
        if (Build.VERSION.SDK_INT >= 26) {
            nm.createNotificationChannel(new NotificationChannel("relay", T.t("Przekaznik AA", "AA Relay"), NotificationManager.IMPORTANCE_LOW));
            nb = new Notification.Builder(this, "relay");
        } else nb = new Notification.Builder(this);
        Notification n = nb.setContentTitle(T.t("Przekaznik AA dziala", "AA Relay is running")).setContentText("Radio <-> Android Auto")
                .setContentIntent(android.app.PendingIntent.getActivity(this, 1, new Intent(this, MainActivity.class), android.app.PendingIntent.FLAG_IMMUTABLE))
                .setSmallIcon(android.R.drawable.stat_sys_upload).setOngoing(true).build();
        if (Build.VERSION.SDK_INT >= 29) startForeground(1, n, ServiceInfo.FOREGROUND_SERVICE_TYPE_CONNECTED_DEVICE);
        else startForeground(1, n);
    }

    /** Head unit server not listening (phone restarted / Android Auto killed): a loud notification that opens
     *  Android Auto, where the server is started from the developer menu. It cannot be started by another app. */
    private void serverAlert(boolean silent) {
        NotificationManager nm = (NotificationManager) getSystemService(NOTIFICATION_SERVICE);
        Notification.Builder nb;
        if (Build.VERSION.SDK_INT >= 26) {
            nm.createNotificationChannel(new NotificationChannel("server", T.t("Brak serwera Android Auto", "Android Auto server missing"), NotificationManager.IMPORTANCE_HIGH));
            nb = new Notification.Builder(this, "server");
        } else nb = new Notification.Builder(this);
        Intent i = MainActivity.androidAuto(this);
        if (i != null) nb.setContentIntent(android.app.PendingIntent.getActivity(this, 2, i, android.app.PendingIntent.FLAG_IMMUTABLE));
        String t = silent ? T.t("Android Auto -> menu (3 kropki): zatrzymaj serwer i wlacz go ponownie", "Android Auto -> menu (3 dots): stop the server and start it again")
                : T.t("Android Auto -> menu (3 kropki) -> Wlacz serwer radioodtwarzacza", "Android Auto -> menu (3 dots) -> Start head unit server");
        nm.notify(2, nb.setContentTitle(silent ? T.t("Serwer Android Auto nie odpowiada", "The Android Auto server does not answer") : T.t("Wlacz serwer radioodtwarzacza", "Start the head unit server"))
                .setContentText(t).setStyle(new Notification.BigTextStyle().bigText(t))
                .setSmallIcon(android.R.drawable.stat_notify_error).setAutoCancel(true).build());
    }

    private void usbReader() {
        byte[] b = new byte[16384];
        try (FileInputStream in = new FileInputStream(pfd.getFileDescriptor())) {
            while (running) {
                int n = in.read(b);
                if (n < 0) break;
                if (n > 0) link.feed(b, 0, n);
            }
        } catch (IOException e) {
            Log.add("USB: " + e.getMessage());
        }
        Log.add(T.t("Akcesorium odlaczone", "Accessory disconnected"));
        stopSelf();
    }

    private void usbWriter() {
        try {
            while (running) {
                byte[] f = toUsb.take();
                if (f.length == 0) continue;
                usbWriting = true; try { usbOut.write(f); } finally { usbWriting = false; }
            }
        } catch (Exception e) {
            if (running) Log.add(T.t("USB zapis: ", "USB write: ") + e.getMessage());
        }
    }

    private void timer() {
        try {
            wakeAt = System.currentTimeMillis();
            while (running) {
                Thread.sleep(20); link.poll();
                long now = System.currentTimeMillis();
                if (now - wakeAt >= WAKE_RENEW_MS) { wakeAt = now; synchronized (this) { if (running && wake != null) wake.acquire(WAKE_MS); } }
            }
        } catch (Exception e) { if (running) Log.add("timer: " + e); }
    }

    /** New HLNK session from the radio: fresh TCP connection to the head unit server. */
    private void openTcp(long nonce) {
        closeTcp(T.t("nowa sesja", "new session"));
        toTcp.clear();                 // runs on the USB reader before any DATA of the new session is delivered
        sessionNonce = nonce; connecting = true;
        new Thread(() -> {
            Socket s = new Socket();
            try {
                s.connect(new InetSocketAddress("127.0.0.1", 5277), 3000);
                s.setTcpNoDelay(true);
            } catch (IOException e) {
                connecting = false;
                status = T.t("BRAK serwera radioodtwarzacza (127.0.0.1:5277)", "NO head unit server (127.0.0.1:5277)");
                Log.add(status + ": " + e.getMessage() + T.t(" - wlacz go w menu Android Auto", " - start it in the menu of Android Auto"));
                serverAlert(false);
                try { link.bye("telefon: brak serwera radioodtwarzacza 127.0.0.1:5277: " + e.getMessage()); } catch (IOException ignored) { }
                return;
            }
            if (sessionNonce != nonce) { try { s.close(); } catch (IOException ignored) { } return; }
            sock = s; connecting = false;
            status = T.t("polaczono: radio <-> Android Auto", "connected: radio <-> Android Auto");
            Log.add(T.t("Sesja ", "Session ") + Long.toHexString(nonce) + T.t(": TCP 5277 polaczone", ": TCP 5277 connected"));
            byte[] b = new byte[16384];
            boolean heard = false;
            try (InputStream in = s.getInputStream()) {
                s.setSoTimeout(6000);          // the server answers the first message at once; a hung one only accepts
                while (running && sock == s) {
                    int n;
                    try { n = in.read(b); }
                    catch (java.net.SocketTimeoutException e) {
                        s.setSoTimeout(0);
                        if (heard || sock != s) continue;
                        status = T.t("serwer Android Auto nie odpowiada", "the Android Auto server does not answer");
                        Log.add(T.t("Serwer Android Auto przyjal polaczenie, ale milczy: zatrzymaj go i wlacz ponownie (menu Android Auto)", "The Android Auto server accepted the connection but stays silent: stop it and start it again (menu of Android Auto)"));
                        serverAlert(true);
                        continue;
                    }
                    if (n > 0 && !heard) { heard = true; s.setSoTimeout(0); ((NotificationManager) getSystemService(NOTIFICATION_SERVICE)).cancel(2); }
                    if (n < 0) break;
                    if (n > 0 && !link.sendData(b, 0, n)) break;
                }
            } catch (Exception e) {
                if (sock == s) Log.add("TCP: " + e.getMessage());
            }
            if (sock == s) { closeTcp(T.t("Android Auto zamknal polaczenie", "Android Auto closed the connection")); try { link.bye("telefon: Android Auto zamknal TCP"); } catch (IOException ignored) { } }
        }, "tcp-reader").start();
    }

    private void tcpWriter() {
        try {
            while (running) {
                byte[] c = toTcp.take();
                if (c.length == 0) continue;
                Socket s = sock;
                while (s == null && connecting && running) { Thread.sleep(5); s = sock; }   // keep bytes until connected
                if (s == null) continue;                       // no connection for this session: dropped (BYE sent)
                try { OutputStream o = s.getOutputStream(); o.write(c); }
                catch (IOException e) { if (sock == s) { Log.add(T.t("TCP zapis: ", "TCP write: ") + e.getMessage()); closeTcp(T.t("blad zapisu TCP", "TCP write error")); link.bye("telefon: blad zapisu TCP: " + e.getMessage()); } }
            }
        } catch (Exception ignored) { }
    }

    private void closeTcp(String why) {
        Socket s = sock; sock = null;
        if (s != null) { try { s.close(); } catch (IOException ignored) { } Log.add(T.t("TCP zamkniete: ", "TCP closed: ") + why); }
        if (running) status = T.t("czeka na radio (HELLO)", "waiting for the radio (HELLO)");
    }

    @Override
    public void onDestroy() {
        running = false;
        closeTcp(T.t("koniec", "end"));
        toTcp.add(new byte[0]); toUsb.add(new byte[0]);
        if (filesMode) { filesMode = false; toFiles.add(END); }
        toFiles.add(new byte[1]);
        try { if (pfd != null) pfd.close(); } catch (IOException ignored) { }
        synchronized (this) { if (wake != null && wake.isHeld()) wake.release(); }   // after running = false: the timer cannot renew it again
        status = T.t("zatrzymany", "stopped");
        Log.add(T.t("Przekaznik zatrzymany. ", "The relay has stopped. ") + linkStats());
        super.onDestroy();
    }
}
