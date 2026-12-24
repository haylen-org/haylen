package dev.haylen;

import android.graphics.Rect;
import android.view.Surface;
import dev.haylen.plugin.HaylenDisplay;
import java.nio.charset.StandardCharsets;

// The display of a plugin in the displays of the engine, which its natives add, change and remove.
final class HaylenRuntimeDisplay implements HaylenDisplay {
    private final String id;
    private final byte[] idBytes;
    private final float density;
    private final Runnable gone;
    private boolean removed;

    HaylenRuntimeDisplay(String id, String plugin, String title, Surface surface, int width, int height, float density, Runnable gone) {
        this.id = id;
        this.density = density;
        this.gone = gone;
        idBytes = id.getBytes(StandardCharsets.UTF_8);
        nativeAdd(idBytes, plugin.getBytes(StandardCharsets.UTF_8), title.getBytes(StandardCharsets.UTF_8), surface, width, height, density);
    }

    @Override
    public String id() {
        return id;
    }

    @Override
    public synchronized void setWorkArea(Rect pixels) {
        if (!removed) {
            nativeWorkArea(idBytes, pixels.left, pixels.top, pixels.width(), pixels.height());
        }
    }

    @Override
    public synchronized void setAppearance(Appearance appearance) {
        if (!removed) {
            nativeAppearance(idBytes, appearance.ordinal());
        }
    }

    @Override
    public synchronized void setForeground(boolean foreground) {
        if (!removed) {
            nativeForeground(idBytes, foreground);
        }
    }

    @Override
    public synchronized void postScroll(float pixelsX, float pixelsY, ScrollPhase phase) {
        if (!removed) {
            nativeScroll(idBytes, pixelsX / density, pixelsY / density, phase.ordinal());
        }
    }

    @Override
    public synchronized void postKey(String key, boolean pressed) {
        if (!removed) {
            nativeKey(idBytes, key.getBytes(StandardCharsets.UTF_8), pressed);
        }
    }

    @Override
    public synchronized void remove() {
        if (removed) {
            return;
        }

        removed = true;
        nativeRemove(idBytes);
        gone.run();
    }

    private static native void nativeAdd(byte[] id, byte[] plugin, byte[] title, Surface surface, int width, int height, float density);

    private static native void nativeWorkArea(byte[] id, int left, int top, int width, int height);

    private static native void nativeAppearance(byte[] id, int appearance);

    private static native void nativeForeground(byte[] id, boolean foreground);

    private static native void nativeScroll(byte[] id, float x, float y, int phase);

    private static native void nativeKey(byte[] id, byte[] key, boolean pressed);

    private static native void nativeRemove(byte[] id);
}
