package mod.clockwise;

import android.app.AlertDialog;
import android.app.Dialog;
import android.app.Notification;
import android.app.NotificationChannel;
import android.app.NotificationManager;
import android.app.PendingIntent;
import android.content.ClipData;
import android.content.ClipboardManager;
import android.content.Context;
import android.content.Intent;
import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.ColorFilter;
import android.graphics.Paint;
import android.graphics.Path;
import android.graphics.PixelFormat;
import android.graphics.Rect;
import android.graphics.RectF;
import android.graphics.drawable.ColorDrawable;
import android.graphics.drawable.Drawable;
import android.hardware.display.DisplayManager;
import android.media.AudioAttributes;
import android.media.SoundPool;
import android.net.Uri;
import android.hardware.Sensor;
import android.hardware.SensorEvent;
import android.hardware.SensorEventListener;
import android.hardware.SensorManager;
import android.os.Build;
import android.os.Handler;
import android.os.Looper;
import android.os.SystemClock;
import android.text.Layout;
import android.text.StaticLayout;
import android.text.TextPaint;
import android.util.DisplayMetrics;
import android.util.Log;
import android.util.SparseArray;
import android.util.SparseIntArray;
import android.view.Choreographer;
import android.view.ContextThemeWrapper;
import android.view.Display;
import android.view.Gravity;
import android.view.KeyEvent;
import android.view.MotionEvent;
import android.view.View;
import android.view.ViewConfiguration;
import android.view.ViewGroup;
import android.view.Window;
import android.view.WindowInsets;
import android.view.WindowManager;
import android.view.WindowMetrics;
import android.view.inputmethod.EditorInfo;
import android.widget.EditText;
import android.widget.BaseAdapter;
import android.widget.FrameLayout;
import android.widget.LinearLayout;
import android.widget.ListView;
import android.widget.TextView;
import java.io.ByteArrayOutputStream;
import java.io.InputStream;
import java.io.OutputStream;
import java.net.HttpURLConnection;
import java.net.URL;
import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.util.ArrayList;
import java.util.List;
import org.json.JSONArray;
import org.json.JSONException;
import org.json.JSONObject;

/** Everything the engine (main_android.c) needs from Android: windows, drawing, touch, sound, menu, settings. */
final class Overlay {
    static { System.loadLibrary("clockwise"); }

    private static native void boot(int w, int h, float scale, int slop, int rot, double now);
    private static native void home();
    private static native void again(int w, int h, int rot, double now);
    private static native void frame(double now);
    private static native void dir(byte[] path);
    private static native byte[] ui(byte[] request);
    private static native void resize(int w, int h, int rot);
    private static native void sense(float x, float y, double t);
    private static native boolean down(int who, int x, int y, boolean dbl);
    private static native void pointer(int x, int y, boolean down);
    private static native void menu(int who);
    private static native void command(int who, int cmd);
    private static native void httpDone(int tag, int status, byte[] text);
    private static native void aiSeen(byte[] lines);
    private static native void aiKeys(byte[] lines);
    private static native void aiTalk(int who, byte[] text);
    private static native void aiConfirm(boolean yes);
    private static native void updateAt(int state, long got, long size);

    private static PetService service;
    private static Context ctx;
    private static WindowManager wm;
    private static float density;
    private static float res = 1;       // screen pixels per engine pixel: the engine draws small and the GPU scales it up
    private static int offX, offY, vw, vh, slop;
    private static boolean paused, stopped;
    private static Display display;
    private static MenuBox menuBox;
    private static String[] question;    // what the open question says: name, plan
    private static boolean layerSolid;
    private static Dialog asking;  // the box you write in, or the one that asks
    private static final Handler ui = new Handler(Looper.getMainLooper());
    private static final SparseArray<Item> pets = new SparseArray<>(), bubbles = new SparseArray<>();
    private static final SparseArray<Touch> touches = new SparseArray<>();
    private static final android.util.SparseBooleanArray tappable = new android.util.SparseBooleanArray();
    private static Layer layer;
    private static WindowManager layerWm;
    private static boolean dirty;
    static boolean showSpeed;
    private static String speed = "measuring...";
    private static long drawNs, movedNs, lastMove;
    private static int moves;
    private static SoundPool pool;
    private static final SparseIntArray sounds = new SparseIntArray();

    static void start(PetService s, int displayId) {
        service = s; stopped = paused = false;
        DisplayManager dm = s.getSystemService(DisplayManager.class);
        Display d = dm.getDisplay(displayId);
        if (d == null) d = dm.getDisplay(Display.DEFAULT_DISPLAY);
        shownOn = d.getDisplayId();
        Context dc = s.createDisplayContext(d);
        ctx = Build.VERSION.SDK_INT >= 30 ? dc.createWindowContext(WindowManager.LayoutParams.TYPE_APPLICATION_OVERLAY, null) : dc;
        wm = (WindowManager) ctx.getSystemService(Context.WINDOW_SERVICE);
        density = ctx.getResources().getDisplayMetrics().density;
        slop = ViewConfiguration.get(ctx).getScaledTouchSlop();
        res = Math.max(1f, Math.min(2f, density));
        if (!booted) pool = new SoundPool.Builder().setMaxStreams(6)
                .setAudioAttributes(new AudioAttributes.Builder().setUsage(AudioAttributes.USAGE_GAME).build()).build();
        size();
        display = d;
        addLayer(s, d);
        showSpeed = s.getSharedPreferences("app", 0).getBoolean("speed", false);
        if (booted) { again((int) (vw / res), (int) (vh / res), rotation(), System.nanoTime() / 1e9); listen(); }
        else dir(service.getFilesDir().getPath().getBytes(StandardCharsets.UTF_8));
        if (!booted) boot((int) (vw / res), (int) (vh / res), density * 0.8f / res, (int) (slop / res), rotation(), System.nanoTime() / 1e9);
        booted = true;
        Log.i("Clockwise", "started " + vw + "x" + vh + " pets=" + pets.size());
        Choreographer.getInstance().postFrameCallback(tick);
    }

    private static final Choreographer.FrameCallback tick = new Choreographer.FrameCallback() {
        int n, k;
        long since, work, worst;
        @Override public void doFrame(long t) {
            if (stopped || paused) return;
            long a = System.nanoTime();
            frame(a / 1e9);
            letThrough();
            follow();
            if (dirty) { dirty = false; layer.invalidate(); }
            long b = System.nanoTime(), took = b - a;
            work += took; worst = Math.max(worst, took); n++; k++;
            if (since == 0) since = a;
            if (b - since > 1_000_000_000L) {
                speed = "pets " + pets.size() + "  fps " + Math.round(k * 1e9 / (b - since)) + "  engine " + work / k / 100_000 / 10.0
                        + "ms (worst " + worst / 1_000_000 + ")  draw " + drawNs / k / 100_000 / 10.0 + "ms  touch " + movedNs / k / 100_000 / 10.0 + "ms";
                Touch first = touches.size() > 0 ? touches.valueAt(0) : null;
                Log.i("Clockwise", "alive frames=" + n + " " + speed + " moves=" + moves
                        + (first != null && first.shown ? " at=" + (first.lp.x + first.lp.width / 2) + "," + (first.lp.y + first.lp.height / 2) : ""));
                since = b; work = 0; worst = 0; k = 0; drawNs = 0; movedNs = 0; moves = 0;
                changed();
            }
            Choreographer.getInstance().postFrameCallback(this);
        }
    };

    static void pause(boolean p) {
        if (p == paused) return;
        paused = p;
        listen();
        if (!p) Choreographer.getInstance().postFrameCallback(tick);
    }

    private static boolean booted;     // the engine is loaded already: it was sent home and comes back in the same process

    static void stop() {
        home();
        stopped = true;
        Choreographer.getInstance().removeFrameCallback(tick);
        listen();
        if (menuBox != null) { menuBox.box.dismiss(); menuBox = null; }
        hideBox();
        for (int i = 0; i < touches.size(); i++) touches.valueAt(i).remove();
        touches.clear(); tappable.clear(); pets.clear(); bubbles.clear(); flashes.clear();
        if (layer != null) { layerWm.removeViewImmediate(layer); layer = null; }
    }

    /** The accessibility service came or went: move to the layer that fits. */
    static void relayer() {
        ui.post(() -> {
            if (!running() || layer == null) return;
            Layer old = layer;
            WindowManager oldWm = layerWm;
            addLayer(service, display);
            layer.blood = old.blood;
            for (int i = 0; i < old.ropes.size(); i++) layer.ropes.put(old.ropes.keyAt(i), old.ropes.valueAt(i));
            try { oldWm.removeViewImmediate(old); } catch (RuntimeException e) { Log.w("Clockwise", e); }       // went away with its service
            if (asking instanceof AlertDialog && question != null) { hideBox(); ask("asks again"); }          // so did the question, or it can move there now
        });
    }

    /* With the optional accessibility service the layer is a trusted one and can be solid. Without it, Android 12+ blocks
       every touch underneath a see-through overlay that is more than 80% opaque. */
    private static void addLayer(PetService s, Display d) {
        // Which of its contexts may add such a window differs: a window context from Android 13 on (on 12 it has no permission to),
        // its display context on 11 and 12, only the service itself before that. So try them in turn
        SmoothService solid = SmoothService.instance;
        for (int way = 0; solid != null && way < 3; way++) {
            if (way == 0 && Build.VERSION.SDK_INT < 31 || way == 1 && Build.VERSION.SDK_INT < 30) continue;
            try {
                Context c = way == 2 ? solid : solid.createDisplayContext(d);
                if (way == 0) c = c.createWindowContext(WindowManager.LayoutParams.TYPE_ACCESSIBILITY_OVERLAY, null);
                show(c, WindowManager.LayoutParams.TYPE_ACCESSIBILITY_OVERLAY, 1);
                Log.i("Clockwise", "layer=accessibility (solid, " + way + ")");
                return;
            } catch (RuntimeException e) { Log.w("Clockwise", "no solid layer: " + way + " " + e); }
            // never take the accessibility service down with us: Android then calls it broken until it is switched off and on
        }
        show(ctx, WindowManager.LayoutParams.TYPE_APPLICATION_OVERLAY, 0.8f);
        Log.i("Clockwise", "layer=overlay (80%)");
    }
    private static void show(Context c, int type, float alpha) {
        WindowManager m = (WindowManager) c.getSystemService(Context.WINDOW_SERVICE);
        Layer l = new Layer(c);
        WindowManager.LayoutParams lp = params(WindowManager.LayoutParams.MATCH_PARENT, WindowManager.LayoutParams.MATCH_PARENT, false);
        lp.type = type; lp.alpha = alpha;
        m.addView(l, lp);
        layerWm = m; layer = l; layerSolid = type == WindowManager.LayoutParams.TYPE_ACCESSIBILITY_OVERLAY;
    }

    /* ---------- the screen: the part between the status bar and the navigation bar ---------- */
    private static void size() {
        if (Build.VERSION.SDK_INT >= 30) {
            WindowMetrics m = wm.getMaximumWindowMetrics();
            android.graphics.Insets in = m.getWindowInsets().getInsetsIgnoringVisibility(WindowInsets.Type.systemBars() | WindowInsets.Type.displayCutout());
            offX = in.left; offY = in.top;
            vw = m.getBounds().width() - in.left - in.right;
            vh = m.getBounds().height() - in.top - in.bottom;
        } else {
            DisplayMetrics m = new DisplayMetrics();
            wm.getDefaultDisplay().getMetrics(m);
            offX = 0; offY = 0; vw = m.widthPixels; vh = m.heightPixels;
        }
    }

    static void measure() { ui.postDelayed(() -> { if (!stopped) { size(); resize((int) (vw / res), (int) (vh / res), rotation()); } }, 200); }
    private static int rotation() { return display == null ? 0 : display.getRotation(); }

    /* ---------- gravity follows the device (tilt.h): the world may lie on its side ---------- */
    private static int side;            // how it is drawn: 0 its floor is the bottom of the screen, 1 the right edge, 2 the top, 3 the left
    static void side(int s) { if (s != side) Log.i("Clockwise", "floor side=" + s); side = s; changed(); }
    private static int worldW() { return (side & 1) == 0 ? vw : vh; }
    private static int worldH() { return (side & 1) == 0 ? vh : vw; }
    /** A point of the screen (without the system bars), in the world; both in screen pixels. */
    private static float worldX(float x, float y) { return side == 0 ? x : side == 1 ? vh - y : side == 2 ? vw - x : y; }
    private static float worldY(float x, float y) { return side == 0 ? y : side == 1 ? x : side == 2 ? vh - y : vw - x; }
    /** And back. */
    private static float screenX(float x, float y) { return side == 0 ? x : side == 1 ? y : side == 2 ? vw - x : vw - y; }
    private static float screenY(float x, float y) { return side == 0 ? y : side == 1 ? vh - x : side == 2 ? vh - y : x; }

    private static boolean tilting, listening;
    private static final SensorEventListener feel = new SensorEventListener() {
        @Override public void onSensorChanged(SensorEvent e) { if (!stopped) sense(e.values[0], e.values[1], e.timestamp / 1e9); }
        @Override public void onAccuracyChanged(Sensor s, int a) { }
    };
    static void tilt(boolean on) { tilting = on; listen(); }
    private static void listen() {
        boolean want = tilting && !paused && !stopped;
        SensorManager m = service.getSystemService(SensorManager.class);
        Sensor s = m == null ? null : m.getDefaultSensor(Sensor.TYPE_ACCELEROMETER);
        if (s == null || want == listening) return;
        listening = want;
        if (want) m.registerListener(feel, s, SensorManager.SENSOR_DELAY_GAME, ui); else m.unregisterListener(feel);
    }

    private static WindowManager.LayoutParams params(int w, int h, boolean touch) {
        int flags = WindowManager.LayoutParams.FLAG_NOT_FOCUSABLE | WindowManager.LayoutParams.FLAG_NOT_TOUCH_MODAL
                | WindowManager.LayoutParams.FLAG_LAYOUT_IN_SCREEN | WindowManager.LayoutParams.FLAG_LAYOUT_NO_LIMITS;
        if (!touch) flags |= WindowManager.LayoutParams.FLAG_NOT_TOUCHABLE;
        WindowManager.LayoutParams p = new WindowManager.LayoutParams(w, h, WindowManager.LayoutParams.TYPE_APPLICATION_OVERLAY, flags, PixelFormat.TRANSLUCENT);
        p.gravity = Gravity.TOP | Gravity.LEFT;
        if (Build.VERSION.SDK_INT >= 30) { p.setFitInsetsTypes(0); p.layoutInDisplayCutoutMode = 3; }
        return p;
    }

    /* ---------- drawing: everything goes on ONE see-through layer (dozens of moving windows are far too slow) ---------- */
    private static final class Item {
        Bitmap bmp;
        int x, y, alpha;          // engine pixels
        boolean shown;
    }

    private static final class Layer extends View {
        final SparseArray<int[]> ropes = new SparseArray<>();
        Bitmap blood;
        private final Paint p = new Paint(Paint.ANTI_ALIAS_FLAG), pic = new Paint(Paint.FILTER_BITMAP_FLAG);
        Layer(Context c) { super(c); }

        /** The pets walk behind our menu and boxes, also where this layer lies above them. */
        private void behind(Canvas c, AlertDialog d) {
            if (d == null || !d.isShowing()) return;
            View v = d.findViewById(android.R.id.content);
            if (v == null || v.getWidth() == 0) return;
            v.getLocationOnScreen(at); int x = at[0], y = at[1];
            getLocationOnScreen(at); x -= at[0]; y -= at[1];
            c.clipOutRect(x, y, x + v.getWidth(), y + v.getHeight());
        }
        private final int[] at = new int[2];

        @Override protected void onDraw(Canvas c) {
            long began = System.nanoTime();
            behind(c, menuBox != null ? menuBox.box : null);
            behind(c, asking instanceof AlertDialog ? (AlertDialog) asking : null);
            c.translate(offX, offY);
            c.save();
            if (side != 0) { c.translate(screenX(0, 0), screenY(0, 0)); c.rotate(-90 * side); }
            c.save();
            c.scale(res, res);
            if (blood != null) c.drawBitmap(blood, 0, 0, null);
            float w = 2.5f * density / res;
            for (int i = 0; i < ropes.size(); i++) {
                int id = ropes.keyAt(i);
                int[] q = ropes.valueAt(i);
                p.setStyle(Paint.Style.STROKE);
                p.setStrokeCap(Paint.Cap.ROUND);
                if (id >= 1002) {
                    p.setStyle(Paint.Style.FILL); p.setColor(0xff968470);
                    for (int k = 0; k + 1 < q.length; k += 2) c.drawRect(q[k] - w / 2, q[k + 1] - w / 2, q[k] + w / 2, q[k + 1] + w / 2, p);
                } else if (id >= 1000) {
                    p.setColor(0xffff1414); p.setStrokeWidth(w * 2); c.drawLine(q[0], q[1], q[2], q[3], p);
                    p.setColor(0xffffe0d6); p.setStrokeWidth(w * 0.7f); c.drawLine(q[0], q[1], q[2], q[3], p);
                } else {
                    p.setColor(0xffc79a52); p.setStrokeWidth(w);
                    for (int k = 0; k + 3 < q.length; k += 2) c.drawLine(q[k], q[k + 1], q[k + 2], q[k + 3], p);
                }
            }
            if (!flashes.isEmpty()) drawFlashes(c, p);
            for (int q = 0; q < 2; q++) for (int i = 0; i < pets.size(); i++) {      // first what the pets stand in front of
                Item s = pets.valueAt(i);
                if (!s.shown || under.get(pets.keyAt(i)) != (q == 0)) continue;
                pic.setAlpha(s.alpha);
                c.drawBitmap(s.bmp, s.x, s.y, pic);
            }
            c.restore();
            for (int i = 0; i < bubbles.size(); i++) {      // bubbles are drawn at full resolution so the text stays sharp
                Item s = bubbles.valueAt(i);
                if (!s.shown) continue;
                pic.setAlpha(s.alpha);
                // glued to the top of its pet, so the two can never drift apart or move at different times
                Item pet = pets.get(bubbles.keyAt(i));
                float bx = s.x * res, by = s.y * res;
                if (pet != null && pet.shown) {
                    bx = (pet.x + pet.bmp.getWidth() / 2f) * res - s.bmp.getWidth() / 2f;
                    by = pet.y * res - s.bmp.getHeight();
                    bx = Math.max(0, Math.min(bx, worldW() - s.bmp.getWidth()));
                    by = Math.max(0, by);
                }
                c.drawBitmap(s.bmp, bx, by, pic);
            }
            c.restore();
            drawNs += System.nanoTime() - began;
            if (showSpeed) {
                p.setStyle(Paint.Style.FILL); p.setTextSize(14 * density);
                p.setColor(0xff000000); c.drawRect(0, 0, p.measureText(speed) + 16 * density, 20 * density, p);
                p.setColor(0xffffffff); c.drawText(speed, 8 * density, 15 * density, p);
            }
        }
    }

    /* ---------- touch: an empty window over each pet. It draws nothing and is moved only now and then ---------- */
    private static final class Touch extends View {
        final int who;
        WindowManager.LayoutParams lp;
        boolean shown, held, second;
        Runnable lifted;
        private float downX, downY;
        private long lastTap;
        private final Runnable hold;

        Touch(int who) {
            super(ctx);
            this.who = who;
            hold = () -> menu(who);
        }

        private int wantX, wantY, wantW, wantH;

        /** How far the window is from where its pet is now; a missing window is added at once. */
        int want(Item s) {
            float x0 = s.x * res, y0 = s.y * res, x1 = x0 + s.bmp.getWidth() * res, y1 = y0 + s.bmp.getHeight() * res;
            float ax = screenX(x0, y0), ay = screenY(x0, y0), bx = screenX(x1, y1), by = screenY(x1, y1);
            wantW = (int) Math.abs(bx - ax); wantH = (int) Math.abs(by - ay);
            wantX = (int) Math.min(ax, bx) + offX; wantY = (int) Math.min(ay, by) + offY;
            if (!shown) {
                lp = params(wantW, wantH, !through);
                lp.x = wantX; lp.y = wantY;
                wm.addView(this, lp);
                shown = true;
                return 0;
            }
            if (held || SystemClock.uptimeMillis() - lastTap < 350) return 0;       // stay for the second tap of a double tap
            return Math.abs(lp.x - wantX) + Math.abs(lp.y - wantY) + Math.abs(lp.width - wantW) / 2 + Math.abs(lp.height - wantH) / 2;
        }

        void move() {
            lp.x = wantX; lp.y = wantY; lp.width = wantW; lp.height = wantH;
            wm.updateViewLayout(this, lp);
        }

        void remove() { removeCallbacks(hold); if (shown) { wm.removeViewImmediate(this); shown = false; } }

        @Override public boolean onTouchEvent(MotionEvent e) {
            float px = e.getRawX() - offX, py = e.getRawY() - offY;
            int x = (int) (worldX(px, py) / res), y = (int) (worldY(px, py) / res);
            switch (e.getActionMasked()) {
                case MotionEvent.ACTION_DOWN:
                    if (pressing) { Log.i("Clockwise", "his own finger landed on " + who); return false; }       // nobody grabbed him
                    Log.i("Clockwise", "touched " + who);
                    if ((e.getButtonState() & MotionEvent.BUTTON_SECONDARY) != 0) { menu(who); return true; }
                    boolean dbl = e.getEventTime() - lastTap < 350;
                    lastTap = dbl ? 0 : e.getEventTime();
                    downX = e.getRawX(); downY = e.getRawY();
                    held = true; second = dbl; lifted = null;
                    if (down(who, x, y, dbl)) { removeCallbacks(hold); break; }
                    postDelayed(hold, ViewConfiguration.getLongPressTimeout());
                    break;
                case MotionEvent.ACTION_MOVE:
                    if (Math.abs(e.getRawX() - downX) + Math.abs(e.getRawY() - downY) > slop) { removeCallbacks(hold); pointer(x, y, true); }
                    break;
                case MotionEvent.ACTION_UP:
                case MotionEvent.ACTION_CANCEL:
                    held = false;
                    removeCallbacks(hold);
                    pointer(x, y, false);
                    if (lifted != null) { ui.post(lifted); lifted = null; }
                    break;
                default:
            }
            return true;
        }
    }

    private static Bitmap bitmap(int[] px, int w, int h, Bitmap old) {
        Bitmap b = old != null && old.getWidth() == w && old.getHeight() == h ? old : Bitmap.createBitmap(w, h, Bitmap.Config.ARGB_8888);
        b.copyPixelsFromBuffer(java.nio.IntBuffer.wrap(px));
        return b;
    }

    private static void changed() { dirty = true; }

    /* ---------- called by the engine ---------- */
    static void present(int id, int[] px, int w, int h, int x, int y, int alpha) {
        Item s = pets.get(id);
        if (s == null) pets.put(id, s = new Item());
        s.bmp = bitmap(px, w, h, s.bmp);
        s.x = x; s.y = y; s.alpha = alpha; s.shown = true;
        changed();
    }

    static void move(int id, int x, int y, int alpha) {
        Item s = pets.get(id);
        if (s != null) { s.x = x; s.y = y; s.alpha = alpha; changed(); }
    }

    /* Moving a window is slow (a round trip to the system), so all the touch windows share ten moves a second. */
    private static void follow() {
        Touch worstOne = null;
        int worstBy = 24;
        for (int i = 0; i < pets.size(); i++) {
            int id = pets.keyAt(i);
            if (id >= 1000 && !tappable.get(id)) continue;  // only a picture in the air
            Touch t = touches.get(id);
            if (t == null) touches.put(id, t = new Touch(id));
            int by = t.want(pets.valueAt(i));
            if (by > worstBy) { worstBy = by; worstOne = t; }
        }
        long now = System.nanoTime();
        if (worstOne != null && now - lastMove > 100_000_000L) {
            worstOne.move();
            lastMove = now; moves++;
            movedNs += System.nanoTime() - now;
        }
    }

    private static final android.util.SparseBooleanArray under = new android.util.SparseBooleanArray();
    static void under(int id) { under.put(id, true); changed(); }

    /** A picture of a mod that can be tapped, like a button. */
    static void tap(int id, boolean on) { if (on) tappable.put(id, true); else { tappable.delete(id); Touch t = touches.get(id); if (t != null) { t.remove(); touches.remove(id); } } }

    static void petGone(int id) {
        tappable.delete(id); under.delete(id);
        Touch t = touches.get(id);
        if (t != null) { if (t.held) pointer(-100000, -100000, false); t.remove(); touches.remove(id); }
        pets.remove(id);
        bubbles.remove(id);
        changed();
    }

    static int bubble(int id, String text) {
        TextPaint tp = new TextPaint(Paint.ANTI_ALIAS_FLAG);
        tp.setTextSize(13 * density);
        tp.setColor(0xff221e2a);
        int pad = (int) (8 * density), tail = (int) (8 * density), max = (int) (200 * density);
        int tw = (int) Math.min(max, Math.ceil(Layout.getDesiredWidth(text, tp)));
        StaticLayout l = StaticLayout.Builder.obtain(text, 0, text.length(), tp, Math.max(1, tw)).build();
        int w = tw + pad * 2 + 4, h = l.getHeight() + pad * 2 + tail + 4;
        Bitmap b = Bitmap.createBitmap(w, h, Bitmap.Config.ARGB_8888);
        Canvas c = new Canvas(b);
        Paint p = new Paint(Paint.ANTI_ALIAS_FLAG);
        android.graphics.Path path = new android.graphics.Path();
        path.addRoundRect(new RectF(2, 2, w - 2, h - tail - 2), pad, pad, android.graphics.Path.Direction.CW);
        p.setColor(0xf7ffffff);
        c.drawPath(path, p);
        p.setStyle(Paint.Style.STROKE); p.setStrokeWidth(1.5f * density); p.setColor(0xff2a2230);
        c.drawPath(path, p);
        p.setStyle(Paint.Style.FILL);
        android.graphics.Path t = new android.graphics.Path();
        t.moveTo(w / 2f - tail / 2f, h - tail - 3); t.lineTo(w / 2f, h - 2); t.lineTo(w / 2f + tail / 2f, h - tail - 3); t.close();
        c.drawPath(t, p);
        c.translate(pad + 2, pad + 2);
        l.draw(c);
        Item s = bubbles.get(id);
        if (s == null) bubbles.put(id, s = new Item());
        s.bmp = b;
        s.shown = false;
        return ((int) (w / res) & 0xffff) | (((int) (h / res) & 0xffff) << 16);
    }

    static void bubbleAt(int id, int x, int y, int alpha) {
        Item s = bubbles.get(id);
        if (s != null) { s.x = x; s.y = y; s.alpha = alpha; s.shown = true; changed(); }
    }

    static void bubbleHide(int id) { Item s = bubbles.get(id); if (s != null) { s.shown = false; changed(); } }

    static void rope(int id, int[] xy) {
        if (xy == null) { if (layer.ropes.get(id) == null) return; layer.ropes.remove(id); }
        else layer.ropes.put(id, xy);
        changed();
    }

    static void blood(int[] px, int x, int y, int w, int h) {
        int bw = (int) (worldW() / res), bh = (int) (worldH() / res);
        if (layer.blood == null || layer.blood.getWidth() != bw || layer.blood.getHeight() != bh) layer.blood = Bitmap.createBitmap(bw, bh, Bitmap.Config.ARGB_8888);
        Bitmap part = bitmap(px, w, h, null);
        Paint p = new Paint();
        p.setXfermode(new android.graphics.PorterDuffXfermode(android.graphics.PorterDuff.Mode.SRC));
        new Canvas(layer.blood).drawBitmap(part, null, new Rect(x, y, x + w, y + h), p);
        changed();
    }

    static void bloodClear() { if (layer != null && layer.blood != null) { layer.blood = null; changed(); } }

    /* ---------- settings and sounds ---------- */
    static void store(byte[] b) {
        try (FileOutputStream o = new FileOutputStream(new File(service.getFilesDir(), "settings.txt"))) { o.write(b); }
        catch (IOException e) { Log.w("Clockwise", e); }
    }

    static byte[] load() {
        try { return Files.readAllBytes(new File(service.getFilesDir(), "settings.txt").toPath()); }
        catch (IOException e) { return null; }
    }

    static void soundLoad(int kind, byte[] wav) {
        File f = new File(service.getCacheDir(), "s" + kind + ".wav");
        try (FileOutputStream o = new FileOutputStream(f)) { o.write(wav); }
        catch (IOException e) { Log.w("Clockwise", e); return; }
        sounds.put(kind, pool.load(f.getPath(), 1));
    }

    static void soundPlay(int kind) {
        int id = sounds.get(kind, -1);
        if (id < 0) return;
        if (pool.play(id, 1, 1, 1, 0, 1) == 0) ui.postDelayed(() -> pool.play(id, 1, 1, 1, 0, 1), 300);   // still loading
    }

    static void quit() { ui.post(() -> service.stopSelf()); }

    /* ---------- the app's own screen ---------- */
    static boolean running() { return ctx != null && !stopped; }

    /** The settings screen's requests; call on the main thread, where the pets run. */
    static String studio(String request) { return new String(ui(request.getBytes(StandardCharsets.UTF_8)), StandardCharsets.UTF_8); }

    /* ---------- the menu, over other apps ---------- */
    static void menu(byte[] json, int who) {
        Runnable open = () -> {
            try { if (running()) show(new JSONArray(new String(json, StandardCharsets.UTF_8)), who); }
            catch (JSONException e) { Log.w("Clockwise", e); }
        };
        Touch t = touches.get(who);
        if (t != null && t.held && t.second) t.lifted = open;        // a double tap: once the finger is up again
        else open.run();
    }

    /** One window for the whole menu: a submenu takes its place, with a way back, instead of piling up on top. */
    private static final class MenuBox {
        final AlertDialog box;
        final ListView list;
        final Context c;
        final int who;
        final List<JSONArray> pages = new ArrayList<>();
        final List<String> titles = new ArrayList<>();
        final List<Integer> scrolls = new ArrayList<>();
        final List<JSONObject> rows = new ArrayList<>();
        String title;
        long since;                 // when this page came up

        MenuBox(int who) {
            this.who = who;
            c = new ContextThemeWrapper(ctx, android.R.style.Theme_DeviceDefault_Dialog_Alert);
            list = new ListView(c);
            list.setDivider(null);
            list.setAdapter(rowsShown);
            list.setOnItemClickListener((l, v, i, id) -> picked(i));
            box = new AlertDialog.Builder(c).setTitle("Clockwise").setView(list).create();
            box.setOnKeyListener((d, key, e) -> {
                if (key != KeyEvent.KEYCODE_BACK || pages.size() < 2) return false;
                if (e.getAction() == KeyEvent.ACTION_UP && !e.isCanceled()) back();
                return true;
            });
            box.setOnDismissListener(d -> { if (menuBox == this) menuBox = null; changed(); });
            box.getWindow().setType(WindowManager.LayoutParams.TYPE_APPLICATION_OVERLAY);
        }

        void open(JSONArray page, String name) throws JSONException {
            if (!pages.isEmpty()) scrolls.add(list.getFirstVisiblePosition());
            pages.add(page); titles.add(name);
            fill(0);
        }

        void back() {
            pages.remove(pages.size() - 1); titles.remove(titles.size() - 1);
            try { fill(scrolls.remove(scrolls.size() - 1)); } catch (JSONException e) { Log.w("Clockwise", e); }
        }

        void fill(int scroll) throws JSONException {
            JSONArray items = pages.get(pages.size() - 1);
            title = titles.get(titles.size() - 1);
            rows.clear();
            if (pages.size() > 1) rows.add(new JSONObject().put("y", BACK).put("t", "\u2039  Back"));
            for (int i = 0; i < items.length(); i++) {
                JSONObject o = items.getJSONObject(i);
                int kind = o.getInt("y");
                if (kind == 2) continue;
                if (kind == 1 && i == 0 && pages.size() == 1) { title = o.getString("t"); continue; }
                rows.add(o);
            }
            box.setTitle(title);
            rowsShown.notifyDataSetChanged();
            list.setSelection(scroll);
            since = SystemClock.uptimeMillis();
        }

        void picked(int i) {
            // the second half of a double tap must not press what has only just appeared under the finger
            if (i >= rows.size() || SystemClock.uptimeMillis() - since < ViewConfiguration.getDoubleTapTimeout()) return;
            JSONObject o = rows.get(i);
            int kind = o.optInt("y");
            try {
                if (kind == BACK) back();
                else if (kind == 3) { JSONArray sub = o.optJSONArray("s"); if (sub != null) open(sub, o.getString("t")); }
                else if (kind == 0) { box.dismiss(); if (running()) command(who, o.getInt("c")); }
            } catch (JSONException e) { Log.w("Clockwise", e); }
        }

        static final int BACK = 9;
        private final BaseAdapter rowsShown = new BaseAdapter() {
            @Override public int getCount() { return rows.size(); }
            @Override public Object getItem(int i) { return rows.get(i); }
            @Override public long getItemId(int i) { return i; }
            @Override public boolean areAllItemsEnabled() { return false; }
            @Override public boolean isEnabled(int i) { return i < rows.size() && rows.get(i).optInt("y") != 1; }       // a heading is not a button
            @Override public int getViewTypeCount() { return 2; }
            @Override public int getItemViewType(int i) { return rows.get(i).optInt("y") == 1 ? 1 : 0; }
            @Override public View getView(int i, View old, ViewGroup parent) {
                JSONObject o = rows.get(i);
                boolean heading = o.optInt("y") == 1;
                TextView t = (TextView) old;
                if (t == null) {
                    t = new TextView(c, null, 0, heading ? android.R.style.TextAppearance_DeviceDefault_Small : android.R.style.TextAppearance_DeviceDefault_Medium);
                    int side = (int) (24 * density);
                    t.setPadding(side, heading ? side / 2 : 0, side, 0);
                    t.setGravity(Gravity.CENTER_VERTICAL);
                    t.setMinHeight((int) ((heading ? 36 : 48) * density));
                    if (heading) t.setAlpha(0.7f);
                }
                t.setText((o.optInt("k") != 0 ? "\u2713 " : "") + o.optString("t") + (o.optInt("y") == 3 ? "  \u25b8" : ""));
                return t;
            }
        };
    }

    private static void show(JSONArray items, int who) throws JSONException {
        if (menuBox != null) menuBox.box.dismiss();
        MenuBox m = new MenuBox(who);
        m.open(items, "Clockwise");
        menuBox = m;
        m.box.show();
    }

    /* ---------- Pet AI ---------- */
    private static String str(byte[] b) { return new String(b, StandardCharsets.UTF_8); }
    private static byte[] bytes(String s) { return s.getBytes(StandardCharsets.UTF_8); }

    /** A place on the screen in the engine's pixels: x, y, width, height. */
    private static int shownOn;                             // the display the pets are on (a DeX monitor is not the first one)
    /** the windows there, front to back, as id, left, top, right, bottom; null without the accessibility permission */
    static int[] windows() {
        SmoothService s = SmoothService.instance;
        return s == null ? null : s.windows(shownOn);
    }

    static int[] toEngine(Rect r) {
        float l = r.left - offX, t = r.top - offY, rr = r.right - offX, b = r.bottom - offY;
        float ax = worldX(l, t), ay = worldY(l, t), bx = worldX(rr, b), by = worldY(rr, b);
        return new int[] { Math.round(Math.min(ax, bx) / res), Math.round(Math.min(ay, by) / res), Math.round(Math.abs(bx - ax) / res), Math.round(Math.abs(by - ay) / res) };
    }

    static void http(int tag, byte[] url, byte[] key, byte[] body) {
        new Thread(() -> {
            int status = 0;
            ByteArrayOutputStream out = new ByteArrayOutputStream();
            HttpURLConnection c = null;
            try {
                c = (HttpURLConnection) new URL(str(url)).openConnection();
                c.setConnectTimeout(12000); c.setReadTimeout(75000);
                c.setRequestProperty("User-Agent", "Clockwise");
                if (str(url).startsWith("https://mcp.exa.ai/")) c.setRequestProperty("Accept", "application/json, text/event-stream");       /* the web search wants to hear both */
                if (key.length > 0) { c.setRequestProperty("Authorization", "Bearer " + str(key)); c.setInstanceFollowRedirects(false); }
                if (body != null) {
                    c.setRequestMethod("POST"); c.setDoOutput(true); c.setRequestProperty("Content-Type", "application/json");
                    try (OutputStream o = c.getOutputStream()) { o.write(body); }
                }
                status = c.getResponseCode();
                InputStream in = status >= 400 ? c.getErrorStream() : c.getInputStream();
                byte[] b = new byte[16384];
                if (in != null) for (int n; (n = in.read(b)) > 0 && out.size() < 4_000_000; ) out.write(b, 0, n);
            } catch (Exception e) { Log.w("Clockwise", "web: " + e.getClass().getSimpleName()); status = 0; }
            finally { if (c != null) c.disconnect(); }
            int st = status;
            ui.post(() -> { if (running()) httpDone(tag, st, out.toByteArray()); });
        }, "web").start();
    }

    static int caps() { return SmoothService.instance == null ? 0 : Build.VERSION.SDK_INT >= 30 ? 31 : 15; }

    /** A picture of the screen: the pixels and the place they show go to the engine (null: there is none). */
    static void shot() {
        SmoothService s = SmoothService.instance;
        if (s != null && Build.VERSION.SDK_INT >= 30) s.shot(); else shotDone(null, 0, 0);
    }
    /** A screenshot the user asked for: into the gallery (needs no permission since Android 10, and pictures of the screen need 11). */
    static boolean savePicture(byte[] png, byte[] name) {
        if (Build.VERSION.SDK_INT < 29 || ctx == null) return false;
        android.content.ContentResolver r = ctx.getContentResolver(); android.net.Uri u = null;
        try {
            android.content.ContentValues v = new android.content.ContentValues();
            v.put(android.provider.MediaStore.MediaColumns.DISPLAY_NAME, str(name));
            v.put(android.provider.MediaStore.MediaColumns.MIME_TYPE, "image/png");
            v.put(android.provider.MediaStore.MediaColumns.RELATIVE_PATH, "Pictures/Clockwise");
            u = r.insert(android.provider.MediaStore.Images.Media.EXTERNAL_CONTENT_URI, v);
            if (u == null) return false;
            try (java.io.OutputStream o = r.openOutputStream(u)) { o.write(png); }
            return true;
        } catch (java.io.IOException | RuntimeException e) {
            android.util.Log.w("Clockwise", "save", e);
            if (u != null) try { r.delete(u, null, null); } catch (RuntimeException x) { /* nothing more to do */ }
            return false;
        }
    }
    static void shotDone(int[] px, int w, int h) {
        ui.post(() -> { if (!running()) return; int[] b = toEngine(new Rect(0, 0, full[0], full[1])); aiShot(px, w, h, b[0], b[1], b[2], b[3]); });
    }
    static final int[] full = new int[2];                   // the size of the screen that the last picture shows
    static native void aiShot(int[] px, int w, int h, int x, int y, int sw, int sh);

    /** act: 0 only looking, 1 the pet may want to do something, 2 it does: then our own screen, which hides all the others, gets out of the way. Not before:
        somebody who is only talking to a pet wants to stay in the app. */
    static void look(boolean content, int act) {
        SmoothService s = SmoothService.instance;
        if (s == null) { ui.post(() -> { if (running()) aiSeen(new byte[0]); }); return; }
        if (act == 1 && MainActivity.open != null) { ui.post(() -> { if (running()) aiSeen(bytes("O\n")); }); return; }
        boolean away = act == 2 && MainActivity.open != null;
        if (away) MainActivity.open.moveTaskToBack(true);
        ui.postDelayed(() -> { if (SmoothService.instance != null) SmoothService.instance.look(content); else if (running()) aiSeen(new byte[0]); }, away ? 900 : 0);
    }
    static void seen(String lines) { ui.post(() -> { if (running()) aiSeen(bytes(lines)); }); }

    /* The pets' touch windows lie above everything, so they must not take the taps that are meant for a button under a pet
       (while one presses it) or for our own menu and boxes. */
    private static boolean through, pressing;
    private static long throughAt;
    /** Android needs a moment until a touch really goes through them. */
    static long settle() { return Math.max(10, 300 - (SystemClock.uptimeMillis() - throughAt)); }
    private static void letThrough() {
        boolean on = pressing || menuBox != null || asking != null && asking.isShowing();
        if (on == through) return;
        through = on; if (on) throughAt = SystemClock.uptimeMillis();
        for (int i = 0; i < touches.size(); i++) {
            Touch t = touches.valueAt(i);
            if (!t.shown) continue;
            if (on) t.lp.flags |= WindowManager.LayoutParams.FLAG_NOT_TOUCHABLE; else t.lp.flags &= ~WindowManager.LayoutParams.FLAG_NOT_TOUCHABLE;
            wm.updateViewLayout(t, t.lp);
        }
    }
    private static final Runnable solidAgain = () -> { pressing = false; if (running()) letThrough(); };

    static void click(int i, int x, int y) {
        SmoothService s = SmoothService.instance;
        if (s == null) return;
        ui.removeCallbacks(solidAgain);
        pressing = true;
        letThrough();
        s.press(i, (int) screenX(x * res, y * res) + offX, (int) screenY(x * res, y * res) + offY,
                () -> { ui.removeCallbacks(solidAgain); ui.postDelayed(solidAgain, 200); });
        ui.postDelayed(solidAgain, 2500);                       // in case nobody answers
    }
    /** Drawing: 1 down, 2 along, 0 up (then the finished line is drawn), 3 nothing pressed. */
    private static final java.util.ArrayList<float[]> line = new java.util.ArrayList<>();
    static boolean pen(int how, int x, int y) {
        SmoothService s = SmoothService.instance;
        if (s == null) return false;
        ui.removeCallbacks(solidAgain);                         // from the way to the first line until the last one is drawn: the pen starts right where he is
        pressing = true;
        letThrough();
        ui.postDelayed(solidAgain, 4000);
        if (how == 3) return true;
        if (how == 1) line.clear();
        line.add(new float[] { screenX(x * res, y * res) + offX, screenY(x * res, y * res) + offY });
        if (how != 0) return true;
        ui.removeCallbacks(solidAgain);
        s.draw(new java.util.ArrayList<>(line), () -> { ui.removeCallbacks(solidAgain); ui.postDelayed(solidAgain, 1500); });
        return true;
    }
    static boolean type(byte[] text) { return SmoothService.instance != null && SmoothService.instance.write(str(text), 0); }
    static void keys() { if (SmoothService.instance != null) SmoothService.instance.keys(); }
    static void keysFound(String lines) { ui.post(() -> { if (running()) aiKeys(bytes(lines)); }); }
    /** A key a pet has jumped on lights up for a moment. Engine pixels. */
    private static final java.util.ArrayDeque<float[]> flashes = new java.util.ArrayDeque<>();       // x, y, w, h, when
    private static final long FLASH = 260;
    static void flash(int x, int y, int w, int h) {
        if (flashes.isEmpty()) flashFrom = SystemClock.uptimeMillis();
        flashes.add(new float[] { x, y, w, h, SystemClock.uptimeMillis() - flashFrom });
        Log.i("Clockwise", "tapped a key at " + x + "," + y);
        changed();
    }
    private static long flashFrom;
    private static void drawFlashes(Canvas c, Paint p) {
        float now = SystemClock.uptimeMillis() - flashFrom;
        while (!flashes.isEmpty() && now - flashes.peek()[4] > FLASH) flashes.poll();
        for (float[] f : flashes) {
            float u = Math.max(0, Math.min(1, (now - f[4]) / FLASH)), m = Math.min(f[2], f[3]) * 0.06f, g = m * 3 * u, r = f[3] * 0.18f;
            p.setStyle(Paint.Style.FILL); p.setColor(((int) (170 * (1 - u)) << 24) | 0x7ed491);
            c.drawRoundRect(f[0] + m, f[1] + m, f[0] + f[2] - m, f[1] + f[3] - m, r, r, p);
            p.setStyle(Paint.Style.STROKE); p.setStrokeWidth(m); p.setColor(((int) (230 * (1 - u)) << 24) | 0xffffff);
            c.drawRoundRect(f[0] - g, f[1] - g, f[0] + f[2] + g, f[1] + f[3] + g, r + g, r + g, p);
        }
        if (!flashes.isEmpty()) changed();
    }
    static void front(int i, byte[] name) { if (SmoothService.instance != null) SmoothService.instance.front(str(name)); }
    static void key(byte[] k) { if (SmoothService.instance != null) SmoothService.instance.key(str(k)); }

    static void hideBox() { if (asking != null) { Dialog d = asking; asking = null; try { d.dismiss(); } catch (RuntimeException e) { Log.w("Clockwise", e); } } }

    /** What is on the clipboard, if it is text. */
    static String clipText(Context c) {
        try {
            ClipData clip = ((ClipboardManager) c.getSystemService(Context.CLIPBOARD_SERVICE)).getPrimaryClip();
            CharSequence t = clip == null || clip.getItemCount() == 0 ? null : clip.getItemAt(0).getText();
            return t == null ? "" : t.toString();
        } catch (Exception e) { return ""; }
    }

    static String copyText(Context c, String t) {
        try { c.getSystemService(android.content.ClipboardManager.class).setPrimaryClip(android.content.ClipData.newPlainText("Clockwise", t)); return "{\"ok\":1}"; }
        catch (RuntimeException e) { return "{}"; }
    }

    /** A text box above a pet, looking like the speech bubble it answers in. The keyboard's send key (or Enter) sends, a tap next to it
        or Back closes it. It is a see-through window over everything, so it always knows how much the keyboard covers. */
    static void talk(int who, byte[] name) {
        hideBox();
        Context c = new ContextThemeWrapper(ctx, android.R.style.Theme_DeviceDefault_Light);
        int pad = (int) (12 * density), tail = (int) (9 * density), gap = (int) (6 * density);
        FrameLayout all = new FrameLayout(c);
        LinearLayout bubble = new LinearLayout(c);
        bubble.setGravity(Gravity.CENTER_VERTICAL);
        bubble.setPadding(pad, 0, pad / 2, tail);
        bubble.setBackground(new Drawable() {
            private final Paint p = new Paint(Paint.ANTI_ALIAS_FLAG);
            @Override public void draw(Canvas v) {
                Rect r = getBounds(); float in = density, b = r.bottom - tail, m = r.exactCenterX(), round = 11 * density;
                Path a = new Path(), t = new Path();
                a.addRoundRect(new RectF(r.left + in, r.top + in, r.right - in, b), round, round, Path.Direction.CW);
                t.moveTo(m - tail * 0.8f, b - in); t.lineTo(m, r.bottom - in); t.lineTo(m + tail * 0.8f, b - in); t.close();
                a.op(t, Path.Op.UNION);
                p.setStyle(Paint.Style.FILL); p.setColor(0xffffffff); v.drawPath(a, p);
                p.setStyle(Paint.Style.STROKE); p.setStrokeWidth(1.5f * density); p.setColor(0xff2a2230); v.drawPath(a, p);
            }
            @Override public void setAlpha(int a) { }
            @Override public void setColorFilter(ColorFilter f) { }
            @Override public int getOpacity() { return PixelFormat.TRANSLUCENT; }
        });
        EditText e = new EditText(c);
        e.setHint(str(name));
        e.setTextSize(15); e.setTextColor(0xff221e2a); e.setHintTextColor(0xff77737f); e.setBackground(null); e.setPadding(0, pad / 2, 0, pad / 2);
        e.setSingleLine(true); e.setMaxLines(4); e.setHorizontallyScrolling(false);
        e.setImeOptions(EditorInfo.IME_ACTION_SEND | EditorInfo.IME_FLAG_NO_EXTRACT_UI);
        e.setFilters(new android.text.InputFilter[] { new android.text.InputFilter.LengthFilter(880) });
        TextView paste = new TextView(c);
        paste.setText("Paste"); paste.setTextSize(14); paste.setTextColor(0xff2a6d57); paste.setPadding(pad, pad, pad, pad);
        paste.setOnClickListener(v -> { String t = clipText(c); if (t.isEmpty()) paste.setText("Nothing copied"); else e.getText().replace(Math.max(0, e.getSelectionStart()), Math.max(0, e.getSelectionEnd()), t); });
        bubble.addView(e, new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1));
        bubble.addView(paste);
        all.addView(bubble, new FrameLayout.LayoutParams((int) Math.min(320 * density, Math.min(vw, vh) - 2 * gap), ViewGroup.LayoutParams.WRAP_CONTENT));
        Dialog d = new Dialog(c, android.R.style.Theme_DeviceDefault_Light_NoActionBar);
        d.setContentView(all);
        boolean[] sent = new boolean[1];
        Runnable send = () -> {
            String t = e.getText().toString().trim();
            sent[0] = true;
            hideBox();
            if (running()) ui.postDelayed(() -> { if (running()) aiTalk(who, bytes(t)); }, t.isEmpty() ? 0 : 350);
        };
        e.setOnEditorActionListener((v, a, k) -> { if (k == null || k.getAction() == KeyEvent.ACTION_DOWN) send.run(); return true; });
        all.setOnClickListener(v -> d.cancel());
        bubble.setClickable(true);
        // right above his head, or as low as the keyboard lets it
        int[] keys = new int[1], at = new int[2];
        Runnable place = new Runnable() {
            @Override public void run() {
                if (asking != d) return;
                Item s = pets.get(who);
                if (s == null) { d.cancel(); return; }
                float wx = (s.x + s.bmp.getWidth() / 2f) * res, wy = s.y * res;
                all.getLocationOnScreen(at);
                float x = screenX(wx, wy) + offX - at[0] - bubble.getWidth() / 2f, y = screenY(wx, wy) + offY - at[1] - bubble.getHeight();
                bubble.setX(Math.max(gap, Math.min(x, all.getWidth() - bubble.getWidth() - gap)));
                bubble.setY(Math.max(offY + gap, Math.min(y, all.getHeight() - keys[0] - bubble.getHeight() - gap)));
                ui.postDelayed(this, 50);
            }
        };
        all.setOnApplyWindowInsetsListener((v, in) -> {
            keys[0] = Build.VERSION.SDK_INT >= 30 ? in.getInsets(WindowInsets.Type.ime()).bottom : in.getSystemWindowInsetBottom();
            return in;
        });
        d.setOnDismissListener(q -> { if (asking == d) asking = null; if (!sent[0] && running()) aiTalk(who, new byte[0]); });
        Window w = d.getWindow();
        w.setType(WindowManager.LayoutParams.TYPE_APPLICATION_OVERLAY);
        w.setBackgroundDrawable(new ColorDrawable(0));
        w.clearFlags(WindowManager.LayoutParams.FLAG_DIM_BEHIND);
        w.setLayout(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT);
        if (Build.VERSION.SDK_INT >= 30) w.setDecorFitsSystemWindows(false);
        w.setStatusBarColor(0); w.setNavigationBarColor(0);
        w.setSoftInputMode(WindowManager.LayoutParams.SOFT_INPUT_STATE_ALWAYS_VISIBLE | WindowManager.LayoutParams.SOFT_INPUT_ADJUST_RESIZE);
        asking = d;
        d.show();
        e.requestFocus();
        ui.post(place);
        Log.i("Clockwise", "talk box");
    }

    static void confirm(byte[] name, byte[] plan) { hideBox(); question = new String[] { str(name), str(plan) }; ask("asks first"); }
    /** Some apps (forms, permission questions) hide what ordinary apps show on top of them. The layer of the accessibility service stays,
        so the question goes there when there is one: otherwise he would wait for an answer to a question nobody can see. */
    private static void ask(String log) {
        SmoothService s = SmoothService.instance;
        Context solid = s != null && layer != null && layerSolid ? layer.getContext() : null;
        if (solid != null) try { ask(solid, WindowManager.LayoutParams.TYPE_ACCESSIBILITY_OVERLAY, log); return; }
            catch (RuntimeException e) { Log.w("Clockwise", "asks on the ordinary layer: " + e); }
        ask(ctx, WindowManager.LayoutParams.TYPE_APPLICATION_OVERLAY, log);
    }
    private static void ask(Context c, int type, String log) {
        boolean[] said = new boolean[1];
        AlertDialog d = new AlertDialog.Builder(new ContextThemeWrapper(c, android.R.style.Theme_DeviceDefault_Dialog_Alert))
                .setTitle(question[0] + " wants to do this for you").setMessage(question[1])
                .setPositiveButton("Do it", (q, w) -> { said[0] = true; asking = null; ui.postDelayed(() -> { if (running()) aiConfirm(true); }, 350); })
                .setNegativeButton("No", null).create();
        d.setOnDismissListener(q -> { if (!said[0] && asking == d) { asking = null; if (running()) aiConfirm(false); } });
        d.getWindow().setType(type);
        d.show();
        asking = d;
        android.view.View yes = d.getButton(AlertDialog.BUTTON_POSITIVE);
        yes.postDelayed(() -> { int[] at = new int[2]; yes.getLocationOnScreen(at); Log.i("Clockwise", log + " yes=" + (at[0] + yes.getWidth() / 2) + "," + (at[1] + yes.getHeight() / 2)); }, 600);
    }

    private static Intent app() { return new Intent(service, MainActivity.class).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK); }
    static void settings() { service.startActivity(app()); }

    static void open(byte[] url) {
        try { service.startActivity(new Intent(Intent.ACTION_VIEW, Uri.parse(str(url))).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK)); }
        catch (Exception e) { Log.w("Clockwise", "no browser"); }
    }

    /** An empty address: the one that is here already is offered again. */
    static void update(byte[] url) { if (url.length > 0) Updater.get(service, str(url)); else Updater.install(service); }
    /** 0 so much of it is here, 1 all of it, 2 the user said no: as before, the button is there again, -1 it did not work. */
    static void updating(int state, long got, long size) { ui.post(() -> { if (running()) updateAt(state, got, size); }); }

    static void notice(byte[] title, byte[] text) {
        NotificationManager nm = service.getSystemService(NotificationManager.class);
        nm.createNotificationChannel(new NotificationChannel("updates", "New versions", NotificationManager.IMPORTANCE_DEFAULT));
        nm.notify(2, new Notification.Builder(service, "updates").setSmallIcon(R.drawable.icon).setContentTitle(str(title)).setContentText(str(text))
                .setAutoCancel(true).setContentIntent(PendingIntent.getActivity(service, 2, app(), PendingIntent.FLAG_IMMUTABLE)).build());
    }

    /** A mod went wrong: its name, what failed, and a button that opens its log. */
    static void modNotice(byte[] title, byte[] text, byte[] mod) {
        NotificationManager nm = service.getSystemService(NotificationManager.class);
        nm.createNotificationChannel(new NotificationChannel("mods", "Mods that fail", NotificationManager.IMPORTANCE_DEFAULT));
        String id = str(mod);
        PendingIntent see = PendingIntent.getActivity(service, 100 + (id.hashCode() & 0xffff), app().putExtra("mod", id), PendingIntent.FLAG_IMMUTABLE | PendingIntent.FLAG_UPDATE_CURRENT);
        nm.notify("mod " + id, 3, new Notification.Builder(service, "mods").setSmallIcon(R.drawable.icon).setContentTitle(str(title)).setContentText(str(text))
                .setStyle(new Notification.BigTextStyle().bigText(str(text))).setAutoCancel(true).setContentIntent(see)
                .addAction(new Notification.Action.Builder(null, "See more", see).build()).build());
    }
}
