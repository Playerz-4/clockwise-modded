package mod.clockwise;

import android.accessibilityservice.AccessibilityService;
import android.accessibilityservice.GestureDescription;
import android.content.Intent;
import android.graphics.Path;
import android.graphics.Rect;
import android.os.Build;
import android.os.Bundle;
import android.os.Handler;
import android.os.HandlerThread;
import android.os.SystemClock;
import android.view.accessibility.AccessibilityEvent;
import android.view.accessibility.AccessibilityNodeInfo;
import android.view.accessibility.AccessibilityWindowInfo;
import java.util.ArrayList;
import java.util.List;

/** Optional. Being an accessibility service lets the pets' drawing layer be fully opaque without blocking touches underneath.
 *  For Pet AI it also looks at the screen and presses and types, but only at the moment the engine asks (Overlay.aiLook and
 *  friends), which it does only for the switches the user has turned on. Of events it is told only that windows changed (so that what Android remembers of them
 *  stays right), and does nothing with them itself. */
public class SmoothService extends AccessibilityService {
    static SmoothService instance;
    private static final int MAX = 160;                     // AI_ELS in ai.h
    private HandlerThread thread;
    private Handler back;
    private volatile List<AccessibilityNodeInfo> seen = new ArrayList<>();
    private volatile String target = "";
    private AccessibilityNodeInfo box;                      // the text box pressed last

    @Override protected void onServiceConnected() {
        instance = this;
        thread = new HandlerThread("look"); thread.start(); back = new Handler(thread.getLooper());
        Overlay.relayer();
    }
    @Override public void onAccessibilityEvent(AccessibilityEvent e) { }
    @Override public void onInterrupt() { }
    @Override public boolean onUnbind(Intent i) {
        instance = null;
        if (thread != null) thread.quitSafely();
        Overlay.relayer();
        return super.onUnbind(i);
    }

    private static String clean(CharSequence c, int cap) {
        if (c == null) return "";
        String s = c.toString().replaceAll("\\p{Cntrl}+", " ").trim();
        if (s.length() <= cap) return s;
        return s.substring(0, Character.isHighSurrogate(s.charAt(cap - 1)) ? cap - 1 : cap);
    }

    /* ---------- where the windows are, for the pets to stand on: their edges only, nothing in them ---------- */
    // asked for often, so never waited for: the last answer is given, and a new one is fetched where the screen is read
    private volatile int[] frames;
    private volatile boolean fetching;
    private long fetched;
    int[] windows(int display) {
        long now = SystemClock.uptimeMillis();
        if (back != null && !fetching && now - fetched >= 300) { fetching = true; fetched = now; back.post(() -> { frames = fetch(display); fetching = false; }); }
        return frames;
    }
    private int[] fetch(int display) {
        try {
            if (Build.VERSION.SDK_INT >= 33) clearCache();                  // moved windows, as they are now
            List<AccessibilityWindowInfo> all = Build.VERSION.SDK_INT >= 30 ? getWindowsOnAllDisplays().get(display) : getWindows();
            if (all == null) return null;
            int[] out = new int[all.size() * 5]; int n = 0; Rect r = new Rect();
            for (AccessibilityWindowInfo w : all) {
                if (w.getType() != AccessibilityWindowInfo.TYPE_APPLICATION) continue;
                w.getBoundsInScreen(r); int[] b = Overlay.toEngine(r);
                out[n++] = w.getId(); out[n++] = b[0]; out[n++] = b[1]; out[n++] = b[0] + b[2]; out[n++] = b[1] + b[3];
            }
            return java.util.Arrays.copyOf(out, n);
        } catch (RuntimeException e) { android.util.Log.w("Clockwise", "windows", e); return null; }
    }

    /* ---------- looking ---------- */
    @android.annotation.TargetApi(30) void shot() {
        takeScreenshot(android.view.Display.DEFAULT_DISPLAY, back::post, new TakeScreenshotCallback() {
            @Override public void onSuccess(ScreenshotResult r) {
                int[] px = null; int w = 0, h = 0;
                try (android.hardware.HardwareBuffer hb = r.getHardwareBuffer()) {
                    android.graphics.Bitmap hard = android.graphics.Bitmap.wrapHardwareBuffer(hb, r.getColorSpace());
                    android.graphics.Bitmap b = hard == null ? null : hard.copy(android.graphics.Bitmap.Config.ARGB_8888, false);
                    if (b != null) {
                        w = b.getWidth(); h = b.getHeight(); Overlay.full[0] = w; Overlay.full[1] = h;
                        px = new int[w * h]; b.getPixels(px, 0, w, 0, 0, w, h);
                    }
                } catch (RuntimeException e) { android.util.Log.w("Clockwise", "shot", e); px = null; }
                Overlay.shotDone(px, w, h);
            }
            @Override public void onFailure(int code) { android.util.Log.w("Clockwise", "no screenshot: " + code); Overlay.shotDone(null, 0, 0); }
        });
    }
    void look(boolean content) {
        back.post(() -> {
            StringBuilder o = new StringBuilder();
            List<AccessibilityNodeInfo> found = new ArrayList<>();
            String pkg = "";
            try {
                if (Build.VERSION.SDK_INT >= 33) clearCache();
                long until = SystemClock.uptimeMillis() + 2500;
                for (AccessibilityWindowInfo w : getWindows()) {            // front to back
                    if (w.getType() != AccessibilityWindowInfo.TYPE_APPLICATION) continue;
                    AccessibilityNodeInfo root = w.getRoot();
                    if (root == null || root.getPackageName() == null || root.getPackageName().toString().equals(getPackageName())) continue;
                    String title = clean(w.getTitle(), 150);
                    o.append("W\t").append(title.isEmpty() ? root.getPackageName() : title).append('\n');
                    if (!pkg.isEmpty()) continue;
                    pkg = root.getPackageName().toString();
                    Rect r = new Rect(); w.getBoundsInScreen(r); int[] b = Overlay.toEngine(r);
                    o.append("R\t").append(b[0]).append('\t').append(b[1]).append('\t').append(b[2]).append('\t').append(b[3]).append('\n');
                    if (content) walk(root, o, found, new int[1], until, 0);
                }
            } catch (RuntimeException e) { android.util.Log.w("Clockwise", "look", e); }        // the window went away while reading it
            target = pkg; seen = found;
            Overlay.seen(o.toString());
        });
    }

    private void walk(AccessibilityNodeInfo n, StringBuilder o, List<AccessibilityNodeInfo> found, int[] count, long until, int depth) {
        if (n == null || depth > 60 || ++count[0] > 2500 || found.size() >= MAX || SystemClock.uptimeMillis() > until || !n.isVisibleToUser()) return;
        if (n.isPassword()) return;
        String cls = n.getClassName() == null ? "" : n.getClassName().toString(), role = null, name = clean(n.getText(), 90);
        if (n.isEditable()) role = "text box";
        else if (n.isCheckable()) role = "check box";
        else if (n.isClickable()) role = cls.endsWith("Button") ? "button" : "item";
        else if (!name.isEmpty()) role = "text";
        if (!n.isEditable() && n.isFocused() && line()) {          // not a text box, but what is typed goes there: its last words say what happened
            String t = n.getText() != null ? n.getText().toString() : n.getContentDescription() != null ? n.getContentDescription().toString() : "";
            t = clean(t.trim(), 100000); role = "text box"; name = "typing area" + (t.isEmpty() ? "" : ", ends with: " + t.substring(Math.max(0, t.length() - 70)));
        }
        if (role != null) {
            Rect r = new Rect(); n.getBoundsInScreen(r);
            if (name.isEmpty()) name = clean(n.getContentDescription(), 90);
            if (role.equals("text box") && n.isEditable()) {
                boolean hint = n.isShowingHintText() || name.isEmpty();
                String label = clean(n.getHintText(), 60);
                name = (label.isEmpty() ? "text box" : label) + (hint ? " (empty)" : " (contains: " + name + ")");
            } else if (name.isEmpty()) name = clean(inside(n, 0), 90);
            if (name.isEmpty() && n.getViewIdResourceName() != null) name = n.getViewIdResourceName().replaceAll("^.*/", "").replace('_', ' ');
            if (role.equals("check box") && !name.isEmpty()) name += n.isChecked() ? " (on)" : " (off)";
            if (!name.isEmpty() && r.width() > 3 && r.height() > 3) {
                int[] b = Overlay.toEngine(r);
                o.append("E\t").append(role).append('\t').append(name).append('\t').append(b[0]).append('\t').append(b[1]).append('\t').append(b[2]).append('\t').append(b[3]).append('\t').append(html(n, role)).append('\n');
                found.add(n);
                if (n.isEditable() && !n.isShowingHintText() && n.getText() != null && n.getText().length() > 0) {       // the end of it: what was typed last
                    String t = clean(n.getText(), 100000);
                    o.append("T\t").append(t.substring(Math.max(0, t.length() - 600))).append('\n');
                }
            }
        }
        for (int i = 0; i < n.getChildCount(); i++) walk(n.getChild(i), o, found, count, until, depth + 1);
    }

    /** What the HTML of a web page says about an element: its id, its state and where a link goes (without what comes after ? or #). */
    private static String html(AccessibilityNodeInfo n, String role) {
        if (role.equals("text")) return "";
        String id = n.getViewIdResourceName(); StringBuilder s = new StringBuilder();
        if (id != null && !id.contains(":id/") && id.length() <= 32 && id.matches("[A-Za-z][A-Za-z_-]*[0-9]{0,2}")) s.append('#').append(id);
        if (!n.isEnabled()) s.append(s.length() > 0 ? ", " : "").append("disabled"); else if (n.isSelected()) s.append(s.length() > 0 ? ", " : "").append("selected");
        CharSequence to = n.getExtras() == null ? null : n.getExtras().getCharSequence("AccessibilityNodeInfo.targetUrl");
        if (to != null && to.toString().startsWith("http")) { String u = to.toString().replaceAll("^[a-z]+://", "").replaceAll("[?#].*$", "").replaceAll("^[^/]*@", "").replaceAll("\\s", "_"); s.append(s.length() > 0 ? " " : "").append("-> ").append(u.substring(0, Math.min(70, u.length()))); }
        return s.toString();
    }

    /** What is written on something that can be pressed but has no name of its own. */
    private static String inside(AccessibilityNodeInfo n, int depth) {
        StringBuilder s = new StringBuilder();
        for (int i = 0; i < n.getChildCount() && depth < 4 && s.length() < 90; i++) {
            AccessibilityNodeInfo c = n.getChild(i);
            if (c == null || c.isPassword()) continue;
            CharSequence t = c.getText() != null ? c.getText() : c.getContentDescription();
            String more = t != null ? t.toString() : inside(c, depth + 1);
            if (!more.isEmpty()) s.append(s.length() > 0 ? ", " : "").append(more);
        }
        return s.toString();
    }

    /* ---------- pressing ---------- */
    void press(int i, int x, int y, Runnable done) {        // screen pixels; done: when the finger is up again
        List<AccessibilityNodeInfo> list = seen;
        if (i >= 0 && i < list.size()) {
            AccessibilityNodeInfo n = list.get(i);
            try {
                if (n.refresh() && !n.isPassword()) {
                    if (n.isEditable()) { box = n; if (n.performAction(AccessibilityNodeInfo.ACTION_FOCUS) | n.performAction(AccessibilityNodeInfo.ACTION_CLICK)) { android.util.Log.i("Clockwise", "pressed a text box"); done.run(); return; } }
                    for (AccessibilityNodeInfo c = n; c != null; c = c.getParent()) if (c.isClickable() && c.performAction(AccessibilityNodeInfo.ACTION_CLICK)) { android.util.Log.i("Clockwise", "pressed a button"); done.run(); return; }
                }
            } catch (RuntimeException e) { android.util.Log.w("Clockwise", "press", e); }
        }
        if (x < 0 || y < 0) { done.run(); return; }
        Path p = new Path(); p.moveTo(x, y);
        android.util.Log.i("Clockwise", "pressed the screen");
        dispatchGesture(new GestureDescription.Builder().addStroke(new GestureDescription.StrokeDescription(p, 300, i == -7 ? 750 : 60)).build(), new GestureResultCallback() {     // the pets' windows need a moment to let it through
            @Override public void onCompleted(GestureDescription g) { done.run(); }
            @Override public void onCancelled(GestureDescription g) { done.run(); }
        }, null);
    }

    /* ---------- drawing: one line after the other, a new gesture would call off the one before ---------- */
    private final java.util.ArrayDeque<List<float[]>> lines = new java.util.ArrayDeque<>();
    private boolean drawing;
    void draw(List<float[]> l, Runnable done) {             // screen pixels, on the main thread
        lines.add(l);
        if (!drawing) nextLine(done);
    }
    private void nextLine(Runnable done) {
        List<float[]> l = lines.poll();
        drawing = l != null;
        if (l == null) { done.run(); return; }
        Path p = new Path(); float len = 0; float[] a = l.get(0);
        p.moveTo(Math.max(0, a[0]), Math.max(0, a[1]));
        for (float[] b : l) { len += (float) Math.hypot(b[0] - a[0], b[1] - a[1]); p.lineTo(Math.max(0, b[0]), Math.max(0, b[1])); a = b; }
        GestureResultCallback next = new GestureResultCallback() {
            @Override public void onCompleted(GestureDescription g) { nextLine(done); }
            @Override public void onCancelled(GestureDescription g) { lines.clear(); nextLine(done); }          // a finger on the screen: the user is first
        };
        android.util.Log.i("Clockwise", "drew a line");
        if (!dispatchGesture(new GestureDescription.Builder().addStroke(new GestureDescription.StrokeDescription(p, Overlay.settle(), (long) Math.min(1500, 60 + len / 3))).build(), next, null)) { lines.clear(); nextLine(done); }
    }

    /* ---------- the keyboard on the screen: where it is, and its keys if it tells ---------- */
    void keys() {
        back.post(() -> {
            StringBuilder o = new StringBuilder();
            try {
                for (AccessibilityWindowInfo w : getWindows()) {
                    if (w.getType() != AccessibilityWindowInfo.TYPE_INPUT_METHOD) continue;
                    Rect r = new Rect(); w.getBoundsInScreen(r);
                    AccessibilityNodeInfo root = w.getRoot();
                    Rect all = new Rect(); int[] n = new int[2];
                    if (root != null) letters(root, o, all, n, SystemClock.uptimeMillis() + 400, 0);
                    if (n[0] >= 20) r = all; else o.setLength(0);
                    android.graphics.Point s = new android.graphics.Point(); getSystemService(android.view.WindowManager.class).getDefaultDisplay().getRealSize(s);
                    String ime = String.valueOf(android.provider.Settings.Secure.getString(getContentResolver(), "default_input_method"));
                    android.util.Log.i("Clockwise", "keyboard " + r.toShortString() + " keys=" + n[0] + " " + ime);
                    if (r.height() < s.y * 0.1 || r.height() > s.y * 0.75 || r.width() < s.x * 0.3) { o.setLength(0); continue; }        // only a bar, or not to be told apart from the app
                    int[] b = Overlay.toEngine(r);
                    o.append("R\t").append(b[0]).append('\t').append(b[1]).append('\t').append(b[2]).append('\t').append(b[3]).append('\t').append(b[2] > b[3] * 2.2 ? (writing() == null ? 3 : 2) : ime.contains("honeyboard") ? 1 : 0).append('\n');      // 1 a row of numbers, 2 wide: a tablet
                    break;
                }
            } catch (RuntimeException e) { android.util.Log.w("Clockwise", "keys", e); o.setLength(0); }
            Overlay.keysFound(o.toString());
        });
    }
    private static void letters(AccessibilityNodeInfo n, StringBuilder o, Rect all, int[] c, long until, int depth) {
        if (n == null || depth > 25 || ++c[1] > 400 || SystemClock.uptimeMillis() > until) return;
        CharSequence t = n.getText() != null && n.getText().length() > 0 ? n.getText() : n.getContentDescription();
        String s = t == null ? "" : t.toString().toLowerCase(java.util.Locale.ROOT).trim();
        int code = s.equals("space") ? ' ' : !s.isEmpty() && s.codePointCount(0, s.length()) == 1 ? s.codePointAt(0) : 0;
        if (code != 0 && n.getChildCount() == 0) {
            Rect r = new Rect(); n.getBoundsInScreen(r);
            if (r.width() > 3 && r.height() > 3) {
                int[] b = Overlay.toEngine(r); all.union(r); c[0]++;
                o.append("K\t").append(code).append('\t').append(b[0]).append('\t').append(b[1]).append('\t').append(b[2]).append('\t').append(b[3]).append('\n');
            }
        }
        for (int i = 0; i < n.getChildCount(); i++) letters(n.getChild(i), o, all, c, until, depth + 1);
    }

    /* ---------- typing where there is no text box (a terminal, a game): Android 13+ lets the service write like a keyboard ---------- */
    @android.annotation.TargetApi(33) private static final class Line {
        static android.accessibilityservice.InputMethod.AccessibilityInputConnection open(SmoothService s) {
            android.accessibilityservice.InputMethod m = s.getInputMethod();
            android.view.inputmethod.EditorInfo e = m == null || !m.getCurrentInputStarted() ? null : m.getCurrentInputEditorInfo();
            if (e == null || !s.target.equals(e.packageName)) return null;
            int kind = e.inputType & android.text.InputType.TYPE_MASK_CLASS, how = e.inputType & android.text.InputType.TYPE_MASK_VARIATION;
            if (kind == android.text.InputType.TYPE_CLASS_TEXT && (how == android.text.InputType.TYPE_TEXT_VARIATION_PASSWORD || how == android.text.InputType.TYPE_TEXT_VARIATION_WEB_PASSWORD
                    || how == android.text.InputType.TYPE_TEXT_VARIATION_VISIBLE_PASSWORD && !e.packageName.equals("com.termux"))        // (terminals say this to get a plain keyboard)
                    || kind == android.text.InputType.TYPE_CLASS_NUMBER && how == android.text.InputType.TYPE_NUMBER_VARIATION_PASSWORD) return null;
            return m.getCurrentInputConnection();
        }
        static boolean write(SmoothService s, String t) {
            android.accessibilityservice.InputMethod.AccessibilityInputConnection c = open(s);
            if (c == null) return false;
            c.commitText(t, 1, null);
            return true;
        }
        static void edit(SmoothService s, int what) {
            android.accessibilityservice.InputMethod.AccessibilityInputConnection c = open(s);
            if (c != null) c.performContextMenuAction(what);
        }
        static boolean key(SmoothService s, int code) {
            android.accessibilityservice.InputMethod.AccessibilityInputConnection c = open(s);
            if (c == null) return false;
            long t = SystemClock.uptimeMillis();
            for (int a = 0; a < 2; a++) c.sendKeyEvent(new android.view.KeyEvent(t, t, a == 0 ? android.view.KeyEvent.ACTION_DOWN : android.view.KeyEvent.ACTION_UP, code, 0, 0, -1, 0, android.view.KeyEvent.FLAG_SOFT_KEYBOARD));
            return true;
        }
    }
    private boolean line() { try { return Build.VERSION.SDK_INT >= 33 && Line.open(this) != null; } catch (RuntimeException e) { return false; } }

    /* ---------- typing ---------- */
    private AccessibilityNodeInfo writing() {
        AccessibilityNodeInfo n = null;
        for (AccessibilityWindowInfo w : getWindows()) {
            AccessibilityNodeInfo root = w.getType() == AccessibilityWindowInfo.TYPE_APPLICATION ? w.getRoot() : null;
            if (root == null || root.getPackageName() == null || root.getPackageName().toString().equals(getPackageName())) continue;
            if (!root.getPackageName().toString().equals(target)) return null;        // another app came to the front
            n = root.findFocus(AccessibilityNodeInfo.FOCUS_INPUT);
            break;
        }
        if ((n == null || !n.isEditable()) && box != null && box.refresh()) n = box;
        return n != null && n.isEditable() && !n.isPassword() && target.contentEquals(n.getPackageName()) ? n : null;
    }

    /** The cursor is in a password box. */
    private boolean secret() {
        for (AccessibilityWindowInfo w : getWindows()) {
            AccessibilityNodeInfo r = w.getType() == AccessibilityWindowInfo.TYPE_APPLICATION ? w.getRoot() : null, n = r == null ? null : r.findFocus(AccessibilityNodeInfo.FOCUS_INPUT);
            if (n != null && n.isPassword()) return true;
        }
        return false;
    }

    boolean write(String more, int cut) {                    // adds to what is there, or takes cut characters away
        try {
            AccessibilityNodeInfo n = writing();
            if (n == null) return cut == 0 && Build.VERSION.SDK_INT >= 33 && !secret() && Line.write(this, more);
            n.refresh();
            String t = n.getText() == null || n.isShowingHintText() ? "" : n.getText().toString();
            if (cut > 0) {                                       // what is selected, or the letter before the cursor (2: after it)
                int a = n.getTextSelectionStart(), z = n.getTextSelectionEnd();
                if (a < 0 || z < 0 || a > t.length() || z > t.length()) a = z = t.length();
                if (a > z) { int q = a; a = z; z = q; }
                if (a == z && cut == 1 && a > 0) a = t.offsetByCodePoints(a, -1);
                else if (a == z && cut == 2 && z < t.length()) z = t.offsetByCodePoints(z, 1);
                if (a == z) return true;
                Bundle c = new Bundle();
                c.putCharSequence(AccessibilityNodeInfo.ACTION_ARGUMENT_SET_TEXT_CHARSEQUENCE, t.substring(0, a) + t.substring(z));
                if (!n.performAction(AccessibilityNodeInfo.ACTION_SET_TEXT, c)) return false;
                Bundle at = new Bundle();
                at.putInt(AccessibilityNodeInfo.ACTION_ARGUMENT_SELECTION_START_INT, a);
                at.putInt(AccessibilityNodeInfo.ACTION_ARGUMENT_SELECTION_END_INT, a);
                n.performAction(AccessibilityNodeInfo.ACTION_SET_SELECTION, at);
                return true;
            }
            Bundle b = new Bundle();
            b.putCharSequence(AccessibilityNodeInfo.ACTION_ARGUMENT_SET_TEXT_CHARSEQUENCE, t + more);
            return n.performAction(AccessibilityNodeInfo.ACTION_SET_TEXT, b);
        } catch (RuntimeException e) { return false; }
    }

    /** The app of that name comes to the front (a window's title is mostly its app's name). */
    void front(String name) {
        android.content.pm.PackageManager pm = getPackageManager();
        String want = name.toLowerCase(java.util.Locale.ROOT).trim();
        Intent best = null; int score = 0;
        for (android.content.pm.ResolveInfo r : pm.queryIntentActivities(new Intent(Intent.ACTION_MAIN).addCategory(Intent.CATEGORY_LAUNCHER), 0)) {
            String pkg = r.activityInfo.packageName, l = String.valueOf(r.loadLabel(pm)).toLowerCase(java.util.Locale.ROOT).trim();
            int s = l.equals(want) || pkg.equals(want) ? 3 : l.isEmpty() || want.isEmpty() ? 0 : l.contains(want) ? 2 : want.contains(l) ? 1 : 0;
            if (s > score && !pkg.equals(getPackageName())) { score = s; best = pm.getLaunchIntentForPackage(pkg); }
        }
        android.util.Log.i("Clockwise", best == null ? "no such app" : "opened an app");
        if (best == null) return;
        target = best.getPackage() != null ? best.getPackage() : best.getComponent().getPackageName();
        try { startActivity(best.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK)); } catch (RuntimeException e) { android.util.Log.w("Clockwise", "front", e); }
    }

    void key(String k) {
        try {
            if (Build.VERSION.SDK_INT >= 33 && writing() == null && !secret()) {
                String[] names = { "enter", "tab", "escape", "backspace", "space", "up", "down", "left", "right", "pageup", "pagedown", "delete" };
                int[] codes = { 66, 61, 111, 67, 62, 19, 20, 21, 22, 92, 93, 112 };          // KeyEvent.KEYCODE_
                for (int i = 0; i < names.length; i++) if (names[i].equals(k) && Line.key(this, codes[i])) return;
            }
            switch (k) {
                case "copy": case "cut": case "paste": case "selectall": edit(k); break;
                case "enter":
                    AccessibilityNodeInfo n = writing();
                    if (n != null && Build.VERSION.SDK_INT >= 30) n.performAction(AccessibilityNodeInfo.AccessibilityAction.ACTION_IME_ENTER.getId());
                    break;
                case "space": write(" ", 0); break;
                case "backspace": write("", 1); break;
                case "delete": write("", 2); break;
                case "escape": performGlobalAction(GLOBAL_ACTION_BACK); break;
                case "pagedown": case "down": scroll(AccessibilityNodeInfo.ACTION_SCROLL_FORWARD); break;
                case "pageup": case "up": scroll(AccessibilityNodeInfo.ACTION_SCROLL_BACKWARD); break;
                default:
            }
        } catch (RuntimeException e) { android.util.Log.w("Clockwise", "key", e); }
    }

    /** With the box itself; where there is none (a terminal), as if it were chosen from the menu of the keyboard. */
    private void edit(String k) {
        if (secret()) return;                                   // nothing goes out of or into a password box
        AccessibilityNodeInfo n = writing();
        if (n == null) {
            if (Build.VERSION.SDK_INT >= 33) Line.edit(this, k.equals("copy") ? android.R.id.copy : k.equals("cut") ? android.R.id.cut : k.equals("paste") ? android.R.id.paste : android.R.id.selectAll);
            return;
        }
        n.refresh();
        int len = n.getText() == null || n.isShowingHintText() ? 0 : n.getText().length();
        n.performAction(AccessibilityNodeInfo.ACTION_FOCUS);
        if (k.equals("paste")) { n.performAction(AccessibilityNodeInfo.ACTION_PASTE); return; }
        if (k.equals("selectall") || n.getTextSelectionStart() == n.getTextSelectionEnd()) {      // nothing selected: all of it is meant
            Bundle b = new Bundle();
            b.putInt(AccessibilityNodeInfo.ACTION_ARGUMENT_SELECTION_START_INT, 0);
            b.putInt(AccessibilityNodeInfo.ACTION_ARGUMENT_SELECTION_END_INT, len);
            n.performAction(AccessibilityNodeInfo.ACTION_SET_SELECTION, b);
        }
        if (!k.equals("selectall")) n.performAction(k.equals("cut") ? AccessibilityNodeInfo.ACTION_CUT : AccessibilityNodeInfo.ACTION_COPY);
    }
    private void scroll(int action) {
        for (AccessibilityWindowInfo w : getWindows()) {
            AccessibilityNodeInfo root = w.getType() == AccessibilityWindowInfo.TYPE_APPLICATION ? w.getRoot() : null;
            if (root == null || !target.contentEquals(String.valueOf(root.getPackageName()))) continue;
            scroll(root, action, new int[1]);
            return;
        }
    }
    private static boolean scroll(AccessibilityNodeInfo n, int action, int[] count) {
        if (n == null || ++count[0] > 800) return false;
        if (n.isScrollable() && n.performAction(action)) return true;
        for (int i = 0; i < n.getChildCount(); i++) if (scroll(n.getChild(i), action, count)) return true;
        return false;
    }
}
