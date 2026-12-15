package dev.haylen;

import android.graphics.Rect;
import android.view.Surface;
import java.nio.charset.StandardCharsets;

// A display that a plugin shows the app on, such as the surface that the Car App Library hands a navigation app, which the engine lists among its displays with the id `<plugin>.<name>` and the app opens an output on. The GPU device of the app draws into the surface of the plugin, and the input of the display reaches the input of the engine with the id of the display. Every method runs on any thread, and the plugin removes the display before Android ends its surface.
public final class HaylenDisplay {
    // The phase of the gesture that a pan or a scroll of the display belongs to.
    public enum ScrollPhase {
        NONE,
        BEGAN,
        CHANGED,
        ENDED,
        MOMENTUM,
    }

    // Whether the display shows light or dark colors, such as the night mode of a car, or `UNSPECIFIED` where the plugin does not tell.
    public enum Appearance {
        UNSPECIFIED,
        LIGHT,
        DARK,
    }

    private final String id;
    private final byte[] idBytes;
    private final float density;
    private boolean removed;

    HaylenDisplay(String id, String plugin, String title, Surface surface, int width, int height, float density) {
        this.id = id;
        this.density = density;
        idBytes = id.getBytes(StandardCharsets.UTF_8);
        nativeAdd(idBytes, plugin.getBytes(StandardCharsets.UTF_8), title.getBytes(StandardCharsets.UTF_8), surface, width, height, density);
    }

    public String id() {
        return id;
    }

    // The part of the surface that nothing covers, in its pixels, such as the map of a car display without the panels that the system draws over it. It is the whole surface until the plugin sets it.
    public synchronized void setWorkArea(Rect pixels) {
        if (!removed) {
            nativeWorkArea(idBytes, pixels.left, pixels.top, pixels.width(), pixels.height());
        }
    }

    public synchronized void setAppearance(Appearance appearance) {
        if (!removed) {
            nativeAppearance(idBytes, appearance.ordinal());
        }
    }

    // Whether the display shows the app now. The output of the app hides while it is `false`, and the app keeps running its frames while it is `true`, also without an activity. A new display shows the app.
    public synchronized void setForeground(boolean foreground) {
        if (!removed) {
            nativeForeground(idBytes, foreground);
        }
    }

    // Hands the engine a pan or a scroll of the display in pixels of its surface, with positive values for scrolling up and to the left, as the content follows a finger that moves down and to the right.
    public synchronized void postScroll(float pixelsX, float pixelsY, ScrollPhase phase) {
        if (!removed) {
            nativeScroll(idBytes, pixelsX / density, pixelsY / density, phase.ordinal());
        }
    }

    // Hands the engine a key of the display that went down or up, named as the scripts name keys, such as `up`, `left` or `enter`, which a knob or the buttons of a car press.
    public synchronized void postKey(String key, boolean pressed) {
        if (!removed) {
            nativeKey(idBytes, key.getBytes(StandardCharsets.UTF_8), pressed);
        }
    }

    // Removes the display, which ends the output of the app on it, and returns once the engine let go of the surface, so the plugin calls it before its surface ends, such as in `onSurfaceDestroyed`.
    public synchronized void remove() {
        if (removed) {
            return;
        }

        removed = true;
        nativeRemove(idBytes);
    }

    private static native void nativeAdd(byte[] id, byte[] plugin, byte[] title, Surface surface, int width, int height, float density);

    private static native void nativeWorkArea(byte[] id, int left, int top, int width, int height);

    private static native void nativeAppearance(byte[] id, int appearance);

    private static native void nativeForeground(byte[] id, boolean foreground);

    private static native void nativeScroll(byte[] id, float x, float y, int phase);

    private static native void nativeKey(byte[] id, byte[] key, boolean pressed);

    private static native void nativeRemove(byte[] id);
}
