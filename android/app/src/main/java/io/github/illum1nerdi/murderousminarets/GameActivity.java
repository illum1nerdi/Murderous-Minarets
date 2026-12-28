package io.github.illum1nerdi.murderousminarets;

import android.content.Context;
import android.content.pm.ApplicationInfo;
import android.graphics.Insets;
import android.os.Build;
import android.view.View;
import android.view.WindowInsets;

import org.libsdl.app.SDLActivity;
import org.libsdl.app.SDLSurface;

/** SDL's activity, which runs the game in src/main.c. */
public class GameActivity extends SDLActivity {
    /**
     * The game fills the screen with the system bars hidden, so only cameras are in its
     * way. SDL also keeps clear of the edges that take swipes, which would shrink the picture.
     */
    private static final class Surface extends SDLSurface {
        Surface(Context context) {
            super(context);
        }

        @Override
        public WindowInsets onApplyWindowInsets(View view, WindowInsets insets) {
            WindowInsets result = super.onApplyWindowInsets(view, insets);
            if (Build.VERSION.SDK_INT >= 30) {
                Insets camera = insets.getInsets(WindowInsets.Type.displayCutout());
                SDLActivity.onNativeInsetsChanged(camera.left, camera.right, camera.top, camera.bottom);
            }
            return result;
        }
    }

    @Override
    protected SDLSurface createSDLSurface(Context context) {
        return new Surface(context);
    }

    /** For tests, in a debug build: am start ... --es args "--no-crt --touch-stick" */
    @Override
    protected String[] getArguments() {
        boolean debug = (getApplicationInfo().flags & ApplicationInfo.FLAG_DEBUGGABLE) != 0;
        String args = debug ? getIntent().getStringExtra("args") : null;
        return args == null || args.isEmpty() ? new String[0] : args.split(" ");
    }

    @Override
    protected void onDestroy() {
        super.onDestroy();
        /* The game's memory would live on, and a new start would find the old game in it. */
        if (isFinishing()) System.exit(0);
    }
}
