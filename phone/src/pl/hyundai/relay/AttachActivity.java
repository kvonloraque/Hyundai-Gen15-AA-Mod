package pl.hyundai.relay;

import android.app.Activity;
import android.content.Intent;
import android.hardware.usb.UsbAccessory;
import android.hardware.usb.UsbManager;
import android.os.Build;
import android.os.Bundle;

/** Started by Android when the radio appears as a USB accessory (the system offers this only to activities). It has no
 *  window (Theme.NoDisplay): it hands the accessory to RelayService and is gone, so the phone keeps showing what it
 *  showed before. The status screen is MainActivity, opened from the icon or the notification. */
public class AttachActivity extends Activity {
    @Override
    protected void onCreate(Bundle b) {
        super.onCreate(b);
        try { attach(getIntent()); }
        catch (RuntimeException e) { Log.add("USB: " + e); }
        finish();                      // before onResume, required by Theme.NoDisplay
    }

    private void attach(Intent i) {
        if (i == null || !UsbManager.ACTION_USB_ACCESSORY_ATTACHED.equals(i.getAction())) return;
        UsbAccessory a = i.getParcelableExtra(UsbManager.EXTRA_ACCESSORY);
        if (a == null) return;
        Intent s = new Intent(this, RelayService.class).putExtra(UsbManager.EXTRA_ACCESSORY, a);
        if (Build.VERSION.SDK_INT >= 26) startForegroundService(s); else startService(s);
        Log.add(T.t("Akcesorium: ", "Accessory: ") + a.getManufacturer() + " / " + a.getModel() + T.t(" -> przekaznik uruchomiony", " -> relay started"));
    }
}
