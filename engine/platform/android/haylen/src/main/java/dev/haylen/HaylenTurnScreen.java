package dev.haylen;

import android.content.pm.ApplicationInfo;
import android.content.res.Configuration;
import android.os.Build;
import android.util.TypedValue;
import android.view.Gravity;
import android.view.View;
import android.widget.FrameLayout;
import android.widget.ImageView;
import android.widget.LinearLayout;
import android.widget.TextView;
import androidx.core.view.ViewCompat;
import androidx.window.layout.WindowMetricsCalculator;

// The shape of the window of the activity and the turn screen over it. Android 16 ignores the orientation that an app asks for on a display whose smallest width is 600 density-independent pixels or more, for an app that targets API level 36 or later and is no game by its `android:appCategory`, so the person turns and resizes its window there. The engine then fits the design of an app of one orientation into a window of the other shape, and covers such a window with this screen while it fills the display, where only turning the device gives the app its shape.
final class HaylenTurnScreen {
    private static final int LARGE_SCREEN_DP = 600;
    private static final String LANDSCAPE_CAPTION = "Turn your device to landscape.";
    private static final String PORTRAIT_CAPTION = "Turn your device to portrait.";

    // What the engine asks the screen to show, which `HaylenProcess` keeps, so an activity that Android makes again shows it too: whether it shows, 0 for landscape or 1 for portrait, and the colors of the background and the text in light and dark mode.
    static final class State {
        private volatile boolean shown;
        private volatile int orientation;
        private volatile int[] colors = new int[4];
    }

    private final HaylenActivity activity;
    private final FrameLayout content;
    private View cover;

    HaylenTurnScreen(HaylenActivity activity, FrameLayout content) {
        this.activity = activity;
        this.content = content;
    }

    // Called from the frame thread with the colors of the background and the text in light mode and in dark mode.
    static void show(int value, int background, int text, int darkBackground, int darkText) {
        State state = state();
        state.orientation = value;
        state.colors = new int[] {background, text, darkBackground, darkText};
        state.shown = true;
        refreshActivity();
    }

    // Called from the frame thread.
    static void hide() {
        state().shown = false;
        refreshActivity();
    }

    private static State state() {
        return HaylenProcess.get().turnScreen();
    }

    private static void refreshActivity() {
        HaylenActivity activity = HaylenBridge.activity();
        if (activity != null) {
            activity.runOnUiThread(() -> activity.turnScreen().refresh());
        }
    }

    // Tells the engine whether Android leaves the shape of the window free and whether the window fills the display, by the metrics of Jetpack WindowManager, which the activity reports when it starts and whenever its layout or its configuration changes.
    void report(Configuration configuration) {
        ApplicationInfo application = activity.getApplicationInfo();
        boolean ignoresOrientation = Build.VERSION.SDK_INT >= Build.VERSION_CODES.BAKLAVA && application.targetSdkVersion >= Build.VERSION_CODES.BAKLAVA;
        boolean free = ignoresOrientation && configuration.smallestScreenWidthDp >= LARGE_SCREEN_DP && application.category != ApplicationInfo.CATEGORY_GAME;
        WindowMetricsCalculator calculator = WindowMetricsCalculator.getOrCreate();
        boolean filling = calculator.computeCurrentWindowMetrics(activity).getBounds().equals(calculator.computeMaximumWindowMetrics(activity).getBounds());
        nativeWindowShape(free, filling);
    }

    // Shows, recolors or removes the cover, which lies above the app and the views of plugins, takes the touches and tells screen readers what it asks.
    void refresh() {
        if (cover != null) {
            content.removeView(cover);
            cover = null;
        }

        State state = state();
        if (!state.shown) {
            return;
        }

        boolean dark = (activity.getResources().getConfiguration().uiMode & Configuration.UI_MODE_NIGHT_MASK) == Configuration.UI_MODE_NIGHT_YES;
        int[] palette = state.colors;
        int background = dark ? palette[2] : palette[0];
        int text = dark ? palette[3] : palette[1];
        boolean landscape = state.orientation == 0;
        String caption = landscape ? LANDSCAPE_CAPTION : PORTRAIT_CAPTION;

        ImageView symbol = new ImageView(activity);
        symbol.setImageResource(R.drawable.haylen_turn_device);
        symbol.setColorFilter(text);
        symbol.setRotation(landscape ? -90.0f : 0.0f);
        symbol.setImportantForAccessibility(View.IMPORTANT_FOR_ACCESSIBILITY_NO);
        int size = Math.round(TypedValue.applyDimension(TypedValue.COMPLEX_UNIT_DIP, 96.0f, activity.getResources().getDisplayMetrics()));

        TextView label = new TextView(activity);
        label.setText(caption);
        label.setTextColor(text);
        label.setTextSize(TypedValue.COMPLEX_UNIT_SP, 20.0f);
        label.setGravity(Gravity.CENTER);

        LinearLayout column = new LinearLayout(activity);
        column.setOrientation(LinearLayout.VERTICAL);
        column.setGravity(Gravity.CENTER);
        column.addView(symbol, new LinearLayout.LayoutParams(size, size));
        column.addView(label, new LinearLayout.LayoutParams(LinearLayout.LayoutParams.WRAP_CONTENT, LinearLayout.LayoutParams.WRAP_CONTENT));

        FrameLayout screen = new FrameLayout(activity);
        screen.setBackgroundColor(background);
        screen.setClickable(true);
        screen.addView(column, new FrameLayout.LayoutParams(FrameLayout.LayoutParams.WRAP_CONTENT, FrameLayout.LayoutParams.WRAP_CONTENT, Gravity.CENTER));
        ViewCompat.setAccessibilityPaneTitle(screen, caption);
        content.addView(screen, new FrameLayout.LayoutParams(FrameLayout.LayoutParams.MATCH_PARENT, FrameLayout.LayoutParams.MATCH_PARENT));
        cover = screen;
    }

    private static native void nativeWindowShape(boolean free, boolean filling);
}
