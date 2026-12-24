package dev.haylen;

import android.content.Context;
import dev.haylen.plugin.HaylenEngineHold;
import java.nio.charset.StandardCharsets;

// A hold of the engine by its handle, which the engine counts from its begin until its release.
final class HaylenRuntimeEngineHold implements HaylenEngineHold {
    private long handle;
    private boolean released;

    // Holds the engine, unless the plugin released the hold before it began.
    synchronized void begin(Context context, String reason) {
        if (released) {
            return;
        }

        HaylenEngine.load(context);
        HaylenPlugins.appStarting(context);
        handle = nativeHold(reason.getBytes(StandardCharsets.UTF_8));
    }

    @Override
    public synchronized void release() {
        released = true;
        if (handle == 0) {
            return;
        }

        nativeRelease(handle);
        handle = 0;
    }

    private static native long nativeHold(byte[] reason);

    private static native void nativeRelease(long handle);
}
