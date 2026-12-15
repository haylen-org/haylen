package dev.haylen;

// A hold of the engine that a plugin made through `HaylenPluginContext.holdEngine`, which keeps the app running without an activity until `release`. The engine ends the app once no activity shows it and no hold lasts.
public final class HaylenEngineHold {
    private long handle;

    HaylenEngineHold(long handle) {
        this.handle = handle;
    }

    // Lets the engine go, once, from any thread.
    public synchronized void release() {
        if (handle == 0) {
            return;
        }

        nativeRelease(handle);
        handle = 0;
    }

    private static native void nativeRelease(long handle);
}
