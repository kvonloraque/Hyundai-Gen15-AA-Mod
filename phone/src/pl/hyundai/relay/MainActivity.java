package pl.hyundai.relay;

import android.app.Activity;
import android.content.Intent;
import android.hardware.usb.UsbAccessory;
import android.hardware.usb.UsbManager;
import android.os.Build;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.view.ViewGroup;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;

import java.io.InputStream;
import java.io.OutputStream;
import java.net.InetSocketAddress;
import java.net.Socket;

/** Status screen + "Autotest 5277". Started by Android when the radio's accessory ("Hyundai i40" / "AA Relay")
 *  attaches: hands the accessory to RelayService (foreground) and stays as the status view. */
public class MainActivity extends Activity {
    private TextView text;
    private final Handler ui = new Handler(Looper.getMainLooper());

    @Override
    protected void onCreate(Bundle b) {
        super.onCreate(b);
        LinearLayout l = new LinearLayout(this);
        l.setOrientation(LinearLayout.VERTICAL);
        l.setFitsSystemWindows(true);
        Button aa = new Button(this);
        aa.setText("Otworz Android Auto (wlaczenie serwera radioodtwarzacza)");
        aa.setOnClickListener(v -> openAndroidAuto(this));
        l.addView(aa);
        Button test = new Button(this);
        test.setText("Autotest 5277 (tylko w domu: zajmuje serwer, potem trzeba go wlaczyc od nowa)");
        test.setOnClickListener(v -> new Thread(this::selfTest).start());
        l.addView(test);
        Button stop = new Button(this);
        stop.setText("Zatrzymaj przekaznik");
        stop.setOnClickListener(v -> stopService(new Intent(this, RelayService.class)));
        l.addView(stop);
        text = new TextView(this);
        text.setTextIsSelectable(true);
        ScrollView sv = new ScrollView(this);
        sv.addView(text);
        l.addView(sv, new LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT));
        setContentView(l);
        if (Build.VERSION.SDK_INT >= 33) requestPermissions(new String[]{"android.permission.POST_NOTIFICATIONS"}, 1);
        handle(getIntent());
        refresh();
    }

    @Override
    protected void onNewIntent(Intent i) { super.onNewIntent(i); handle(i); }

    private void handle(Intent i) {
        if (i != null && i.getBooleanExtra("autotest", false)) new Thread(this::selfTest).start();   // adb: --ez autotest true
        if (i == null || !UsbManager.ACTION_USB_ACCESSORY_ATTACHED.equals(i.getAction())) return;
        UsbAccessory a = i.getParcelableExtra(UsbManager.EXTRA_ACCESSORY);
        if (a == null) return;
        Intent s = new Intent(this, RelayService.class).putExtra(UsbManager.EXTRA_ACCESSORY, a);
        if (Build.VERSION.SDK_INT >= 26) startForegroundService(s); else startService(s);
        Log.add("Akcesorium: " + a.getManufacturer() + " / " + a.getModel() + " -> przekaznik uruchomiony");
    }

    static void openAndroidAuto(android.content.Context c) {
        Intent i = androidAuto(c);
        try { if (i != null) { c.startActivity(i); return; } }
        catch (RuntimeException e) { Log.add("Android Auto: " + e); }
        Log.add("Nie udalo sie otworzyc Android Auto. Otworz je z ustawien telefonu (wyszukaj: Android Auto)");
    }

    /** Opens the Android Auto settings. From Android 10 on it is part of the system and may have no icon
     *  (no launch intent), so its settings screen is asked for by name; last resort: the system's page of the app. */
    static Intent androidAuto(android.content.Context c) {
        final String p = "com.google.android.projection.gearhead";
        Intent[] list = {
            c.getPackageManager().getLaunchIntentForPackage(p),
            new Intent("com.google.android.projection.gearhead.SETTINGS").setPackage(p),
            new Intent().setClassName(p, p + ".companion.settings.DefaultSettingsActivity"),
            new Intent(android.provider.Settings.ACTION_APPLICATION_DETAILS_SETTINGS, android.net.Uri.parse("package:" + p))
        };
        for (Intent i : list) {
            if (i == null) continue;
            android.content.pm.ResolveInfo r = c.getPackageManager().resolveActivity(i, 0);
            if (r != null && r.activityInfo != null && r.activityInfo.exported) return i.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK);
        }
        return null;
    }

    private void refresh() {
        String rep = RelayService.lastReports;
        text.setText((Build.VERSION.SDK_INT < 30 ? "UWAGA: ten telefon ma Androida " + Build.VERSION.RELEASE + ". Android Auto wymaga Androida 11 lub nowszego, wiec na tym telefonie nie zadziala.\n\n" : "") + "Stan: " + RelayService.status + "\n" + RelayService.linkStats()
                + (rep.isEmpty() ? "" : "\nOstatnie raporty z radia: " + rep) + "\n\n" + Log.text());
        ui.postDelayed(this::refresh, 500);
    }

    /** VERSION_REQUEST to the head unit server; expects VERSION_RESPONSE (channel 0, message 0x0002). */
    private void selfTest() {
        Log.add("Autotest: lacze z 127.0.0.1:5277 ...");
        try (Socket s = new Socket()) {
            s.connect(new InetSocketAddress("127.0.0.1", 5277), 2000);
            s.setSoTimeout(4000);
            OutputStream o = s.getOutputStream();
            o.write(new byte[]{0x00, 0x03, 0x00, 0x06, 0x00, 0x01, 0x00, 0x01, 0x00, 0x01});
            o.flush();
            InputStream in = s.getInputStream();
            byte[] r = new byte[64];
            int n = in.read(r);
            StringBuilder h = new StringBuilder();
            for (int k = 0; k < Math.max(n, 0); k++) h.append(String.format("%02x ", r[k]));
            boolean ok = n >= 6 && r[0] == 0 && (r[4] & 0xff) == 0x00 && (r[5] & 0xff) == 0x02;
            Log.add("Autotest: odpowiedz " + n + " B: " + h + (ok ? "-> VERSION_RESPONSE, AUTOTEST OK" : "-> nieoczekiwana odpowiedz"));
        } catch (Exception e) {
            Log.add("Autotest NIEUDANY: " + e + "\nWlacz w Android Auto: menu (3 kropki) -> Wlacz serwer radioodtwarzacza.");
        }
    }
}
