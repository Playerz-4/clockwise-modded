package mod.clockwise;

import android.Manifest;
import android.app.Activity;
import android.content.ClipData;
import android.content.ClipboardManager;
import android.util.Base64;
import java.io.ByteArrayOutputStream;
import java.io.InputStream;
import android.content.Intent;
import android.content.pm.PackageManager;
import android.os.Build;
import android.os.PowerManager;
import android.provider.Settings;
import org.json.JSONException;
import org.json.JSONObject;
import android.os.Bundle;
import android.webkit.JavascriptInterface;
import android.webkit.ValueCallback;
import android.webkit.WebChromeClient;
import android.webkit.WebResourceRequest;
import android.webkit.WebView;
import android.widget.Toast;
import android.webkit.WebViewClient;
import android.net.Uri;
import android.util.Log;

/** The app's only screen: the same page every version of Clockwise shows (ui/studio.html), plus the permissions. */
public class MainActivity extends Activity {
    private WebView web;
    private ValueCallback<Uri[]> picking;
    private boolean asked;
    static boolean wentHome;       // they were sent home while this screen stayed: opening it again brings them out again
    static MainActivity open;           // while it is in front

    @Override protected void onCreate(Bundle state) {
        super.onCreate(state);
        web = new WebView(this);
        web.setBackgroundColor(0xff1c1c1c);
        web.getSettings().setJavaScriptEnabled(true);
        web.getSettings().setAllowFileAccess(false);
        web.setWebViewClient(new WebViewClient() {          // only our own page, nowhere else
            @Override public boolean shouldOverrideUrlLoading(WebView v, WebResourceRequest r) { return true; }
            /** Android took the page's own process away (little memory, or WebView itself was updated): that would end the whole app. The page starts anew instead. */
            @Override public boolean onRenderProcessGone(WebView v, android.webkit.RenderProcessGoneDetail d) {
                Log.w("Clockwise", "the page went away");
                if (v == web) { web = null; ((android.view.ViewGroup) v.getParent()).removeView(v); v.destroy(); recreate(); }
                return true;
            }
        });
        web.setWebChromeClient(new WebChromeClient() {
            @Override public boolean onShowFileChooser(WebView v, ValueCallback<Uri[]> done, FileChooserParams p) {
                if (picking != null) picking.onReceiveValue(null);
                picking = done;
                try { startActivityForResult(p.createIntent(), 1); }
                catch (Exception e) { picking = null; return false; }
                return true;
            }
        });
        web.addJavascriptInterface(new Object() {
            @JavascriptInterface public void post(int id, String request) {
                runOnUiThread(() -> {
                    if (web == null) return;
                    String word = request.split("[ \n]", 2)[0];
                    boolean mine = word.equals("android") || word.equals("perm") || word.equals("start") || word.equals("stop") || word.equals("speed") || word.equals("export");
                    if (!mine && !Overlay.running()) return;
                    if (!word.equals("android")) Log.i("Clockwise", "studio " + word);
                    String reply = mine ? own(request) : request.equals("paste") ? "{data:'" + clipboard() + "'}"
                            : request.startsWith("copytext\n") ? Overlay.copyText(MainActivity.this, request.substring(9)) : request.equals("pastetext") ? "{text:" + JSONObject.quote(Overlay.clipText(MainActivity.this)) + "}" : Overlay.studio(request);
                    web.evaluateJavascript("cwReply(" + id + "," + reply + ")", null);
                });
            }
        }, "cwAndroid");
        setContentView(web);
        web.loadDataWithBaseURL("https://clockwise.invalid/", Overlay.studio("html"), "text/html", "utf-8", null);
    }

    @Override protected void onResume() {
        super.onResume();
        open = this;
        if (wentHome) { wentHome = false; asked = false; }
        if (!asked && Settings.canDrawOverlays(this)) { asked = true; start(); }     // opening the app brings them out
    }

    /** "See more" on the notification about a mod: the page is told once whose log to show. */
    private String seeMod() {
        Intent i = getIntent(); String mod = i == null || !Overlay.running() ? null : i.getStringExtra("mod");
        if (mod != null) i.removeExtra("mod");
        return mod == null ? "" : mod;
    }
    @Override protected void onNewIntent(Intent i) { super.onNewIntent(i); setIntent(i); }

    @Override protected void onPause() { if (open == this) open = null; super.onPause(); }

    private void start() {
        if (Overlay.running() || !Settings.canDrawOverlays(this)) return;
        startForegroundService(new Intent(this, PetService.class).putExtra("display", getWindowManager().getDefaultDisplay().getDisplayId()));
    }

    /** What the page asks the app itself: the permissions, start and stop. Always answers with how things are. */
    private String own(String request) {
        if (request.startsWith("export ")) export(request);
        try {
            switch (request) {
                case "start": start(); break;
                case "stop": finishAndRemoveTask(); stopService(new Intent(this, PetService.class)); break;
                case "speed": Overlay.showSpeed = !speed(); getSharedPreferences("app", 0).edit().putBoolean("speed", Overlay.showSpeed).apply(); break;
                case "perm overlay": asked = false; go(Settings.ACTION_MANAGE_OVERLAY_PERMISSION, true); break;
                case "perm access": go(Settings.ACTION_ACCESSIBILITY_SETTINGS, false); break;
                case "perm info": go(Settings.ACTION_APPLICATION_DETAILS_SETTINGS, true); break;
                case "perm battery": go(Settings.ACTION_REQUEST_IGNORE_BATTERY_OPTIMIZATIONS, true); break;
                case "perm notif":
                    boolean before = getSharedPreferences("app", 0).getBoolean("notif", false);
                    if (Build.VERSION.SDK_INT >= 33 && (!before || shouldShowRequestPermissionRationale(Manifest.permission.POST_NOTIFICATIONS))) {
                        getSharedPreferences("app", 0).edit().putBoolean("notif", true).apply();
                        requestPermissions(new String[] { Manifest.permission.POST_NOTIFICATIONS }, 2);
                    } else startActivity(new Intent(Settings.ACTION_APP_NOTIFICATION_SETTINGS).putExtra(Settings.EXTRA_APP_PACKAGE, getPackageName()));
                    break;
                default:
            }
            return new JSONObject().put("mod", request.equals("android") ? seeMod() : "").put("overlay", Settings.canDrawOverlays(this)).put("running", Overlay.running())
                    .put("notif", Build.VERSION.SDK_INT < 33 || checkSelfPermission(Manifest.permission.POST_NOTIFICATIONS) == PackageManager.PERMISSION_GRANTED)
                    .put("access", SmoothService.instance != null).put("stuck", SmoothService.instance == null && switchedOn()).put("sdk", Build.VERSION.SDK_INT).put("speed", speed())
                    .put("battery", getSystemService(PowerManager.class).isIgnoringBatteryOptimizations(getPackageName())).toString();
        } catch (JSONException e) { return "{}"; }
    }

    /** Switched on in Android's settings. If the service is not here all the same, Android has given up on it. */
    private boolean switchedOn() {
        String on = Settings.Secure.getString(getContentResolver(), Settings.Secure.ENABLED_ACCESSIBILITY_SERVICES);
        return on != null && on.contains(getPackageName() + "/");
    }

    private boolean speed() { return getSharedPreferences("app", 0).getBoolean("speed", false); }

    private void go(String action, boolean us) {
        try { startActivity(us ? new Intent(action, Uri.parse("package:" + getPackageName())) : new Intent(action)); }
        catch (Exception e) { startActivity(new Intent(Settings.ACTION_APPLICATION_DETAILS_SETTINGS, Uri.parse("package:" + getPackageName()))); }
    }

    /** The picture on the clipboard, base64 encoded, or nothing. */
    private String clipboard() {
        try {
            ClipData clip = ((ClipboardManager) getSystemService(CLIPBOARD_SERVICE)).getPrimaryClip();
            Uri uri = clip == null ? null : clip.getItemAt(0).getUri();
            if (uri == null) return "";
            try (InputStream in = getContentResolver().openInputStream(uri)) {
                ByteArrayOutputStream out = new ByteArrayOutputStream();
                byte[] b = new byte[65536];
                for (int n; (n = in.read(b)) > 0 && out.size() < 20_000_000; ) out.write(b, 0, n);
                return Base64.encodeToString(out.toByteArray(), Base64.NO_WRAP);
            }
        } catch (Exception e) { return ""; }
    }

    private byte[] exported;

    /** "export NAME" and the file: Android asks where it should go. */
    private void export(String request) {
        String[] part = request.substring(7).split("\n", 2);
        if (part.length < 2) return;
        try {
            exported = Base64.decode(part[1], Base64.DEFAULT);
            startActivityForResult(new Intent(Intent.ACTION_CREATE_DOCUMENT).addCategory(Intent.CATEGORY_OPENABLE)
                    .setType("application/octet-stream").putExtra(Intent.EXTRA_TITLE, part[0]), 3);
        } catch (Exception e) { Toast.makeText(this, "Could not export that character.", Toast.LENGTH_LONG).show(); }
    }

    @Override protected void onActivityResult(int code, int result, Intent data) {
        if (code == 3) {
            byte[] file = exported; exported = null;
            if (result != RESULT_OK || data == null || data.getData() == null || file == null) return;
            String say = "Exported";
            try (java.io.OutputStream out = getContentResolver().openOutputStream(data.getData(), "wt")) { out.write(file); }
            catch (Exception e) { say = "Could not write that file."; }
            Toast.makeText(this, say, Toast.LENGTH_LONG).show();
            return;
        }
        if (picking != null) picking.onReceiveValue(WebChromeClient.FileChooserParams.parseResult(result, data));
        picking = null;
    }

    @Override protected void onDestroy() { if (web != null) { web.destroy(); web = null; } super.onDestroy(); }
}
