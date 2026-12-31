package mod.clockwise;

import android.app.PendingIntent;
import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;
import android.content.pm.PackageInstaller;
import android.os.Build;
import android.util.Log;
import android.widget.Toast;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.net.HttpURLConnection;
import java.net.URL;

/** Gets the new version and hands it to Android, which asks whether to update. Afterwards they come back by themselves. Android only takes
 *  an update that is signed with the same key as this app, whatever it was that got downloaded. */
public class Updater extends BroadcastReceiver {
    private static volatile boolean busy, copying;

    private static File file(Context c) { return new File(c.getCacheDir(), "update.apk"); }

    /** Which address the file that is here came from: after a "no" (or when Android has ended the app in between) it is not downloaded again. */
    private static android.content.SharedPreferences notes(Context c) { return c.getSharedPreferences("update", 0); }

    static void get(Context c, String url) {
        if (busy) return;
        Context app = c.getApplicationContext();
        if (file(app).length() > 0 && file(app).length() == notes(app).getLong("size", 0) && url.equals(notes(app).getString("url", ""))) { Log.i("Clockwise", "update is here already"); Overlay.updating(0, 1, 1); install(app); return; }
        busy = true;
        new Thread(() -> {
            boolean ok = false;
            File part = new File(app.getCacheDir(), "update.part");
            for (int tries = 0; tries < 3 && !ok; tries++) {
                HttpURLConnection w = null;
                try {
                    w = (HttpURLConnection) new URL(url).openConnection();
                    w.setConnectTimeout(15000); w.setReadTimeout(30000);
                    w.setRequestProperty("User-Agent", "Clockwise");
                    if (w.getResponseCode() != 200) throw new IOException("answer " + w.getResponseCode());
                    long size = w.getContentLengthLong(), got = 0, told = 0;
                    try (InputStream in = w.getInputStream(); OutputStream out = new FileOutputStream(part)) {
                        byte[] b = new byte[65536];
                        for (int n; (n = in.read(b)) > 0; ) {
                            out.write(b, 0, n); got += n;
                            if (got - told > 300_000) { told = got; Overlay.updating(0, got, size); }
                        }
                    }
                    if (size > 0 && got != size) throw new IOException("only " + got + " of " + size);
                    ok = part.renameTo(file(app));
                    if (ok) notes(app).edit().putString("url", url).putLong("size", file(app).length()).apply();
                } catch (Exception e) { Log.w("Clockwise", "update: " + e); }
                finally { if (w != null) w.disconnect(); }
            }
            busy = false;
            Log.i("Clockwise", "update downloaded: " + ok);
            if (ok) { Overlay.updating(0, 1, 1); install(app); } else Overlay.updating(-1, 0, 0);
        }, "update").start();
    }

    /** Android shows its own question; what became of it comes to onReceive. */
    static void install(Context c) {
        if (copying) return;                            // a second press would only stop the first one
        copying = true;
        Context app = c.getApplicationContext();
        new Thread(() -> {
            PackageInstaller pi = app.getPackageManager().getPackageInstaller();
            int id = -1;
            try {
                for (PackageInstaller.SessionInfo old : pi.getMySessions()) try { pi.abandonSession(old.getSessionId()); } catch (RuntimeException e) { /* it is gone already */ }
                PackageInstaller.SessionParams p = new PackageInstaller.SessionParams(PackageInstaller.SessionParams.MODE_FULL_INSTALL);
                p.setAppPackageName(app.getPackageName());
                id = pi.createSession(p);
                try (PackageInstaller.Session s = pi.openSession(id)) {
                    try (InputStream in = new FileInputStream(file(app)); OutputStream out = s.openWrite("app", 0, file(app).length())) {
                        byte[] b = new byte[65536];
                        for (int n; (n = in.read(b)) > 0; ) out.write(b, 0, n);
                        s.fsync(out);
                    }
                    s.commit(PendingIntent.getBroadcast(app, 7, new Intent(app, Updater.class).setAction("installed"),
                            PendingIntent.FLAG_UPDATE_CURRENT | (Build.VERSION.SDK_INT >= 31 ? PendingIntent.FLAG_MUTABLE : 0)).getIntentSender());
                }
            } catch (Exception e) {
                Log.w("Clockwise", "install: " + e);
                notes(app).edit().clear().apply();      // the next press downloads it anew
                if (id >= 0) try { pi.abandonSession(id); } catch (RuntimeException x) { /* never mind */ }
                Overlay.updating(-1, 0, 0);
            } finally { copying = false; }
        }, "install").start();
    }

    @Override public void onReceive(Context c, Intent i) {
        String what = String.valueOf(i.getAction());
        switch (what) {
            case Intent.ACTION_MY_PACKAGE_REPLACED:          // this is the new version: if they were out, they come out again
                file(c).delete(); notes(c).edit().clear().apply();
                Log.i("Clockwise", "updated, they were out: " + PetService.out(c).getBoolean("out", false));
                if (PetService.out(c).getBoolean("out", false) && android.provider.Settings.canDrawOverlays(c))
                    try { c.startForegroundService(new Intent(c, PetService.class).putExtra("display", PetService.out(c).getInt("display", 0))); } catch (RuntimeException e) { Log.w("Clockwise", "back: " + e); }
                break;
            case "get": if (i.getStringExtra("url") != null) get(c, i.getStringExtra("url")); break;       // (only this app and the tests can send this)
            case "installed":
                int st = i.getIntExtra(PackageInstaller.EXTRA_STATUS, PackageInstaller.STATUS_FAILURE);
                Log.i("Clockwise", "install answer " + st + " " + i.getStringExtra(PackageInstaller.EXTRA_STATUS_MESSAGE));
                if (st == PackageInstaller.STATUS_PENDING_USER_ACTION) {
                    Intent ask = i.getParcelableExtra(Intent.EXTRA_INTENT);
                    if (ask == null) Overlay.updating(-1, 0, 0);
                    else try { c.startActivity(ask.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK)); Overlay.updating(1, 0, 0); } catch (RuntimeException e) { Log.w("Clockwise", "ask: " + e); Overlay.updating(-1, 0, 0); }
                } else if (st == PackageInstaller.STATUS_FAILURE_CONFLICT || st == PackageInstaller.STATUS_FAILURE_INCOMPATIBLE) {
                    Toast.makeText(c, "This copy of Clockwise has a different signature. Delete it once and install the new one from GitHub.", Toast.LENGTH_LONG).show();
                    Overlay.updating(-1, 0, 0);
                } else if (st == PackageInstaller.STATUS_FAILURE_ABORTED) {      // told no: the button is there to ask again
                    if (!copying) Overlay.updating(2, 0, 0);
                } else if (st != PackageInstaller.STATUS_SUCCESS) {
                    Toast.makeText(c, "Android did not install the update.", Toast.LENGTH_LONG).show();
                    notes(c).edit().clear().apply();
                    Overlay.updating(-1, 0, 0);
                }
                break;
            default:
        }
    }
}
