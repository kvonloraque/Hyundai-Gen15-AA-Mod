package pl.hyundai.relay;

import java.text.SimpleDateFormat;
import java.util.ArrayDeque;
import java.util.Date;
import java.util.Locale;

/** Small in-memory log for the status screen (also mirrored to logcat, tag HyundaiRelay). */
final class Log {
    private static final ArrayDeque<String> lines = new ArrayDeque<>();

    static synchronized void add(String s) {
        String t = new SimpleDateFormat("HH:mm:ss.SSS", Locale.ROOT).format(new Date()) + " " + s;
        lines.addFirst(t);
        while (lines.size() > 200) lines.removeLast();
        android.util.Log.i("HyundaiRelay", s);
    }

    static synchronized String text() { return String.join("\n", lines); }
}
