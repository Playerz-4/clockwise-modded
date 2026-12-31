package mod.clockwise;

import android.app.Notification;
import android.app.NotificationChannel;
import android.app.NotificationManager;
import android.app.PendingIntent;
import android.app.Service;
import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;
import android.content.IntentFilter;
import android.content.pm.ServiceInfo;
import android.content.res.Configuration;
import android.os.Build;
import android.os.IBinder;
import android.util.Log;

/** Keeps the pets alive while other apps are in front. */
public class PetService extends Service {
    private boolean running;
    private final BroadcastReceiver screen = new BroadcastReceiver() {
        @Override public void onReceive(Context c, Intent i) { Overlay.pause(Intent.ACTION_SCREEN_OFF.equals(i.getAction())); }
    };

    /** Whether they are out, and on which display: an update ends this process, and brings them back. */
    static android.content.SharedPreferences out(Context c) { return c.getSharedPreferences("out", 0); }

    @Override public IBinder onBind(Intent intent) { return null; }

    @Override public int onStartCommand(Intent intent, int flags, int id) {
        if (intent != null && "stop".equals(intent.getAction())) { stopSelf(); return START_NOT_STICKY; }
        if (intent == null) Log.i("Clockwise", "Android ended the app, they come back");
        NotificationManager nm = getSystemService(NotificationManager.class);
        nm.createNotificationChannel(new NotificationChannel("pets", "Pets", NotificationManager.IMPORTANCE_LOW));
        PendingIntent stop = PendingIntent.getService(this, 0, new Intent(this, PetService.class).setAction("stop"), PendingIntent.FLAG_IMMUTABLE);
        PendingIntent show = PendingIntent.getActivity(this, 0, new Intent(this, MainActivity.class).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK), PendingIntent.FLAG_IMMUTABLE);
        Notification n = new Notification.Builder(this, "pets")
                .setSmallIcon(R.drawable.icon)
                .setContentTitle("Clockwise is out")
                .setContentText("Tap for settings")
                .setContentIntent(show)
                .addAction(new Notification.Action.Builder(null, "Send everyone home", stop).build())
                .build();
        if (Build.VERSION.SDK_INT >= 34) startForeground(1, n, ServiceInfo.FOREGROUND_SERVICE_TYPE_SPECIAL_USE);
        else startForeground(1, n);
        if (!android.provider.Settings.canDrawOverlays(this)) { stopSelf(); return START_NOT_STICKY; }
        if (!running) {
            running = true;
            IntentFilter f = new IntentFilter(Intent.ACTION_SCREEN_OFF);
            f.addAction(Intent.ACTION_SCREEN_ON);
            registerReceiver(screen, f);
            int display = intent == null ? out(this).getInt("display", 0) : intent.getIntExtra("display", 0);
            out(this).edit().putBoolean("out", true).putInt("display", display).apply();
            Overlay.start(this, display);
        }
        return START_STICKY;            // allowing "install unknown apps" ends the app, for example: without this they were simply gone
    }

    @Override public void onConfigurationChanged(Configuration c) { if (running) Overlay.measure(); }

    @Override public void onDestroy() {
        out(this).edit().putBoolean("out", false).commit();
        if (running) { unregisterReceiver(screen); Overlay.stop(); MainActivity.wentHome = true; }
        super.onDestroy();
        // A fresh process is a fresh start. But the accessibility service lives in this process too: ending it makes Android say
        // "This service is malfunctioning" and leave it off until the user switches it off and on
        if (SmoothService.instance == null) System.exit(0);
    }
}
