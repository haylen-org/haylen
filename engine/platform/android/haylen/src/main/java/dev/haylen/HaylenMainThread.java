package dev.haylen;

import android.os.Handler;
import android.os.Looper;

// Runs on the main thread of Android, which owns the views of the activity, the works that the engine parts of plugins ask for through `haylen.platform.MainThread`.
final class HaylenMainThread {
    private static final Handler HANDLER = new Handler(Looper.getMainLooper());

    private HaylenMainThread() {}

    // Called from the frame thread with the address of a work, which the main thread hands back to the engine in the order of the calls.
    static void post(long work) {
        HANDLER.post(() -> nativeRun(work));
    }

    private static native void nativeRun(long work);
}
