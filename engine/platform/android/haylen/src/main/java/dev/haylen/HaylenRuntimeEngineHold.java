package dev.haylen;

import dev.haylen.plugin.HaylenEngineHold;

// A hold of the engine by its handle, which the engine counts until its release.
final class HaylenRuntimeEngineHold implements HaylenEngineHold {
    private long handle;

    HaylenRuntimeEngineHold(long handle) {
        this.handle = handle;
    }

    @Override
    public synchronized void release() {
        if (handle == 0) {
            return;
        }

        nativeRelease(handle);
        handle = 0;
    }

    private static native void nativeRelease(long handle);
}
