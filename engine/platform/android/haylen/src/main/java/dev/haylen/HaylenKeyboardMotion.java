package dev.haylen;

import android.os.Build;
import android.view.View;
import androidx.core.view.ViewCompat;
import androidx.core.view.WindowInsetsAnimationCompat;
import androidx.core.view.WindowInsetsCompat;
import java.util.List;

// Follows the animation of the on-screen keyboard. The insets of the window take the place where the keyboard stops as soon as it starts to move, so the activity reports the insets of each step of the animation instead, and the UI moves with the keyboard.
final class HaylenKeyboardMotion extends WindowInsetsAnimationCompat.Callback {
    private final HaylenActivity activity;
    private final View view;
    private int moving;

    HaylenKeyboardMotion(HaylenActivity owner, View root) {
        super(DISPATCH_MODE_CONTINUE_ON_SUBTREE);
        activity = owner;
        view = root;
    }

    // The height that the keyboard covers at the bottom of the view once it stopped, in pixels.
    static int getRestingHeight(WindowInsetsCompat insets) {
        return insets.isVisible(WindowInsetsCompat.Type.ime()) ? insets.getInsets(WindowInsetsCompat.Type.ime()).bottom : 0;
    }

    // Whether an animation of the keyboard runs, while the insets of the window already hold where it stops.
    boolean isMoving() {
        return moving > 0;
    }

    @Override
    public void onPrepare(WindowInsetsAnimationCompat animation) {
        if (isKeyboard(animation)) {
            ++moving;
        }
    }

    @Override
    public WindowInsetsCompat onProgress(WindowInsetsCompat insets, List<WindowInsetsAnimationCompat> running) {
        if (isMoving()) {
            activity.reportKeyboard(view, insets.getInsets(WindowInsetsCompat.Type.ime()).bottom);
        }

        return insets;
    }

    @Override
    public void onEnd(WindowInsetsAnimationCompat animation) {
        if (!isKeyboard(animation)) {
            return;
        }

        --moving;
        WindowInsetsCompat insets = ViewCompat.getRootWindowInsets(view);
        if (isMoving() || insets == null) {
            return;
        }

        int height = getRestingHeight(insets);
        activity.reportKeyboard(view, height);
        if (height == 0 && Build.VERSION.SDK_INT < Build.VERSION_CODES.R) {
            activity.applySystemBars();
        }
    }

    private static boolean isKeyboard(WindowInsetsAnimationCompat animation) {
        return (animation.getTypeMask() & WindowInsetsCompat.Type.ime()) != 0;
    }
}
