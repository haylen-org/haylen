package dev.haylen;

import android.app.Activity;
import android.app.UiModeManager;
import android.database.ContentObserver;
import android.os.Build;
import android.os.Handler;
import android.os.Looper;
import android.provider.Settings;
import android.util.DisplayMetrics;
import android.util.TypedValue;
import android.view.ViewConfiguration;
import android.view.accessibility.AccessibilityManager;
import androidx.core.content.ContextCompat;

// Tells the engine the accessibility settings of the system while the activity lives: the sizes that the font scale of the configuration gives text of every size, the animator duration scale of the global settings, whose 0 means the user removed animations, the contrast of the UI mode on Android 14 and newer, whether touch exploration, which screen readers turn on, runs, and how fast two taps follow each other and how long a press rests, which the person sets for the hands. Android has no setting for reduced transparency, and its contrast forces no colors on apps.
final class HaylenAccessibility implements AccessibilityManager.TouchExplorationStateChangeListener {
    // The sizes of text that the engine measures the scale of the system at, which are those of `TextCurve::kSampleSizes` of the engine.
    private static final float[] TEXT_SAMPLE_SIZES = {8.0f, 10.0f, 12.0f, 14.0f, 16.0f, 18.0f, 20.0f, 24.0f, 30.0f, 36.0f, 48.0f, 100.0f};

    private final Activity activity;
    private final ContentObserver animations = new ContentObserver(new Handler(Looper.getMainLooper())) {
        @Override
        public void onChange(boolean selfChange) {
            report();
        }
    };
    private AccessibilityManager manager;
    private UiModeManager.ContrastChangeListener contrast;
    private float doubleTapInterval;
    private float longPressDuration;

    HaylenAccessibility(Activity activity) {
        this.activity = activity;
    }

    // The system services of the activity exist once it is created, which is when it registers.
    void register() {
        manager = activity.getSystemService(AccessibilityManager.class);
        manager.addTouchExplorationStateChangeListener(this);
        activity.getContentResolver().registerContentObserver(Settings.Global.getUriFor(Settings.Global.ANIMATOR_DURATION_SCALE), false, animations);

        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.UPSIDE_DOWN_CAKE) {
            contrast = level -> report();
            activity.getSystemService(UiModeManager.class).addContrastChangeListener(ContextCompat.getMainExecutor(activity), contrast);
        }

        report();
    }

    void unregister() {
        manager.removeTouchExplorationStateChangeListener(this);
        activity.getContentResolver().unregisterContentObserver(animations);

        if (contrast != null) {
            activity.getSystemService(UiModeManager.class).removeContrastChangeListener(contrast);
        }
    }

    @Override
    public void onTouchExplorationStateChanged(boolean enabled) {
        report();
    }

    // The activity handles changes of the font scale itself, so it reports them from its configuration changes.
    void report() {
        float[] textSizes = readTextSizes();
        boolean reducedMotion = Settings.Global.getFloat(activity.getContentResolver(), Settings.Global.ANIMATOR_DURATION_SCALE, 1.0f) == 0.0f;
        boolean highContrast = Build.VERSION.SDK_INT >= Build.VERSION_CODES.UPSIDE_DOWN_CAKE && activity.getSystemService(UiModeManager.class).getContrast() > 0.0f;
        doubleTapInterval = ViewConfiguration.getDoubleTapTimeout() / 1000.0f;
        longPressDuration = ViewConfiguration.getLongPressTimeout() / 1000.0f;
        nativeAccessibility(textSizes, reducedMotion, highContrast, manager.isTouchExplorationEnabled(), doubleTapInterval, longPressDuration);
    }

    // Android tells no app that the times of a press changed, so the activity asks for them again as it comes back from the settings of the system.
    void resume() {
        if (doubleTapInterval != ViewConfiguration.getDoubleTapTimeout() / 1000.0f || longPressDuration != ViewConfiguration.getLongPressTimeout() / 1000.0f) {
            report();
        }
    }

    // The size in density-independent pixels that text of each sample size in scaled pixels takes, which Android 14 and newer grow less for large text than for small text and older versions grow by the font scale alike.
    private float[] readTextSizes() {
        DisplayMetrics metrics = activity.getResources().getDisplayMetrics();
        float[] sizes = new float[TEXT_SAMPLE_SIZES.length];
        for (int index = 0; index < sizes.length; index++) {
            sizes[index] = TypedValue.applyDimension(TypedValue.COMPLEX_UNIT_SP, TEXT_SAMPLE_SIZES[index], metrics) / metrics.density;
        }

        return sizes;
    }

    private static native void nativeAccessibility(float[] textSizes, boolean reducedMotion, boolean highContrast, boolean screenReader, float doubleTapInterval, float longPressDuration);
}
