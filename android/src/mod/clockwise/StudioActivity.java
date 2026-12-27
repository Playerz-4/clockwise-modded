package mod.clockwise;

import android.app.Activity;
import android.content.Intent;
import android.os.Bundle;
import android.webkit.JavascriptInterface;
import android.webkit.ValueCallback;
import android.webkit.WebChromeClient;
import android.webkit.WebResourceRequest;
import android.webkit.WebView;
import android.webkit.WebViewClient;
import android.net.Uri;
import android.util.Log;
import android.widget.Toast;

/** Settings and the character creator: the same page every version of Clockwise shows (ui/studio.html). */
public class StudioActivity extends Activity {
    private WebView web;
    private ValueCallback<Uri[]> picking;

    @Override protected void onCreate(Bundle state) {
        super.onCreate(state);
        if (!Overlay.running()) { Toast.makeText(this, "Press Start first", Toast.LENGTH_SHORT).show(); finish(); return; }
        web = new WebView(this);
        web.getSettings().setJavaScriptEnabled(true);
        web.getSettings().setAllowFileAccess(false);
        web.setWebViewClient(new WebViewClient() {          // only our own page, nowhere else
            @Override public boolean shouldOverrideUrlLoading(WebView v, WebResourceRequest r) { return true; }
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
                    if (web == null || !Overlay.running()) return;
                    Log.i("Clockwise", "studio " + request.split("\n", 2)[0]);
                    web.evaluateJavascript("cwReply(" + id + "," + Overlay.studio(request) + ")", null);
                });
            }
        }, "cwAndroid");
        setContentView(web);
        web.loadDataWithBaseURL("https://clockwise.invalid/", Overlay.studio("html"), "text/html", "utf-8", null);
    }

    @Override protected void onActivityResult(int code, int result, Intent data) {
        if (picking != null) picking.onReceiveValue(WebChromeClient.FileChooserParams.parseResult(result, data));
        picking = null;
    }

    @Override protected void onDestroy() { if (web != null) { web.destroy(); web = null; } super.onDestroy(); }
}
