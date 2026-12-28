package io.github.illum1nerdi.murderousminarets;

import android.app.Activity;
import android.app.Presentation;
import android.content.Context;
import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.Paint;
import android.graphics.Point;
import android.graphics.RectF;
import android.hardware.display.DisplayManager;
import android.os.Build;
import android.os.Handler;
import android.os.Looper;
import android.util.Log;
import android.view.Display;
import android.view.MotionEvent;
import android.view.View;
import android.view.WindowInsets;
import android.view.WindowManager;

import java.util.HashSet;
import java.util.Set;

/** Shows a picture on the screen the game is not on: src/platform/second.c sends it. All but show() is for the main thread. */
final class SecondScreen implements DisplayManager.DisplayListener {
    private static final String TAG = "MurderousMinarets";
    /** As SecondKind in src/platform/second.h. */
    private static final int NONE = 0, ADDED = 1, BUILT_IN = 2;
    /** Dots of the NES are 8/7 as wide as they are tall. */
    private static final float DOT = 8f / 7f;

    private static native void found(int kind);

    private final Activity activity;
    private final DisplayManager displays;
    private final Handler main = new Handler(Looper.getMainLooper());
    private final Set<Integer> refused = new HashSet<>();
    private Bitmap picture;
    private Window window;
    private boolean inSight;

    SecondScreen(Activity activity) {
        this.activity = activity;
        displays = (DisplayManager) activity.getSystemService(Context.DISPLAY_SERVICE);
        displays.registerDisplayListener(this, main);
        update();
    }

    void close() {
        displays.unregisterDisplayListener(this);
        inSight = false;
        update();
    }

    /** Whether the game itself can be seen. The other screen is only the game's meanwhile. */
    void setInSight(boolean now) {
        inSight = now;
        update();
    }

    /** From the game's thread. Without dots, the screen is left alone. */
    void show(int[] dots, int width) {
        final Bitmap next = dots == null ? null : enlarge(dots, width);
        main.post(() -> {
            picture = next;
            update();
        });
    }

    /** Whole dots first, so that scaling it to the screen only softens their edges. */
    private static Bitmap enlarge(int[] dots, int width) {
        final int times = 4, height = dots.length / width;
        Bitmap small = Bitmap.createBitmap(dots, width, height, Bitmap.Config.ARGB_8888);
        return Bitmap.createScaledBitmap(small, width * times, height * times, false);
    }

    @SuppressWarnings("deprecation")
    private int ownDisplay() {
        Display own = Build.VERSION.SDK_INT >= 30 ? activity.getDisplay() : activity.getWindowManager().getDefaultDisplay();
        return own == null ? Display.DEFAULT_DISPLAY : own.getDisplayId();
    }

    /**
     * Whether it is a screen of the device itself. Android has the answer but doesn't publish it;
     * without one, the player can still turn the map on. The AYN Odin 2 lists a second built-in
     * screen that doesn't exist, with the name and size of the real one, so such a twin is not trusted.
     */
    @SuppressWarnings("deprecation")
    private boolean builtIn(Display display) {
        final int internal = 1; /* Display.TYPE_INTERNAL, TYPE_BUILT_IN up to Android 10 */
        try {
            if (!Integer.valueOf(internal).equals(Display.class.getMethod("getType").invoke(display))) return false;
        } catch (ReflectiveOperationException | RuntimeException e) {
            return false;
        }
        Display first = displays.getDisplay(Display.DEFAULT_DISPLAY);
        if (first == null || first.getDisplayId() == display.getDisplayId() || !first.getName().equals(display.getName())) return true;
        Point a = new Point(), b = new Point();
        first.getRealSize(a);
        display.getRealSize(b);
        return Math.min(a.x, a.y) != Math.min(b.x, b.y) || Math.max(a.x, a.y) != Math.max(b.x, b.y);
    }

    /** The one to use, a built-in one before others, or null. */
    private Display find() {
        final int own = ownDisplay();
        Display best = null;
        for (Display display : displays.getDisplays()) {
            final int flags = display.getFlags();
            if (display.getDisplayId() == own || refused.contains(display.getDisplayId())) continue;
            if ((flags & Display.FLAG_PRESENTATION) == 0 || (flags & Display.FLAG_PRIVATE) != 0) continue;
            if (!display.isValid() || display.getState() == Display.STATE_OFF) continue;
            if (best == null || (builtIn(display) && !builtIn(best))) best = display;
        }
        return best;
    }

    private void update() {
        Display display = find();
        if (window != null && (!inSight || picture == null || display == null || window.getDisplay().getDisplayId() != display.getDisplayId() || !window.isShowing())) {
            window.dismiss();
            window = null;
        }
        if (inSight && picture != null && display != null) {
            if (window == null) {
                try {
                    window = new Window(activity, display);
                    window.show();
                } catch (WindowManager.InvalidDisplayException | WindowManager.BadTokenException e) {
                    Log.w(TAG, "The second screen takes no window", e);
                    window = null;
                    refused.add(display.getDisplayId());
                    display = find();
                }
            }
            if (window != null) window.view.show(picture);
        }
        found(display == null ? NONE : builtIn(display) ? BUILT_IN : ADDED);
    }

    @Override
    public void onDisplayAdded(int id) {
        update();
    }

    @Override
    public void onDisplayRemoved(int id) {
        refused.remove(id);
        update();
    }

    @Override
    public void onDisplayChanged(int id) {
        update();
    }

    private static final class Window extends Presentation {
        final Picture view;

        Window(Context context, Display display) {
            super(context, display, R.style.AppTheme);
            view = new Picture(getContext());
            setCancelable(false);
            /* The controller belongs to the screen that has the focus, so a finger here must not take it. */
            getWindow().addFlags(WindowManager.LayoutParams.FLAG_NOT_FOCUSABLE | WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
            setContentView(view);
        }
    }

    private static final class Picture extends View {
        private final Paint paint = new Paint(Paint.FILTER_BITMAP_FLAG);
        private final RectF place = new RectF();
        private Bitmap picture;

        @SuppressWarnings("deprecation")
        Picture(Context context) {
            super(context);
            setBackgroundColor(Color.BLACK);
            setSystemUiVisibility(SYSTEM_UI_FLAG_FULLSCREEN | SYSTEM_UI_FLAG_HIDE_NAVIGATION | SYSTEM_UI_FLAG_IMMERSIVE_STICKY
                    | SYSTEM_UI_FLAG_LAYOUT_STABLE | SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN | SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION);
        }

        void show(Bitmap next) {
            if (picture == next) return;
            picture = next;
            invalidate();
        }

        /** Clear of bars that stay, and of cameras. */
        @Override
        @SuppressWarnings("deprecation")
        public WindowInsets onApplyWindowInsets(WindowInsets insets) {
            setPadding(insets.getSystemWindowInsetLeft(), insets.getSystemWindowInsetTop(), insets.getSystemWindowInsetRight(), insets.getSystemWindowInsetBottom());
            return insets;
        }

        @Override
        protected void onDraw(Canvas canvas) {
            super.onDraw(canvas);
            if (picture == null) return;
            final float w = getWidth() - getPaddingLeft() - getPaddingRight(), h = getHeight() - getPaddingTop() - getPaddingBottom();
            final float wide = picture.getWidth() * DOT, times = Math.min(w / wide, h / picture.getHeight());
            final float left = getPaddingLeft() + (w - wide * times) / 2, top = getPaddingTop() + (h - picture.getHeight() * times) / 2;
            place.set(left, top, left + wide * times, top + picture.getHeight() * times);
            canvas.drawBitmap(picture, null, place, paint);
        }

        /** Nothing to touch here, but what lies behind must not get it either. */
        @Override
        @SuppressWarnings("ClickableViewAccessibility")
        public boolean onTouchEvent(MotionEvent event) {
            return true;
        }
    }
}
