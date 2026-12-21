package dev.haylen;

import android.content.Context;
import java.nio.charset.StandardCharsets;
import java.util.HashMap;
import java.util.Map;

// A task that the system runs the app for in the background, which a plugin starts through `HaylenPluginContext.startBackgroundTask` once the system wakes the app for it, such as from the `doWork` of a `Worker` of WorkManager. It holds the engine until the app finishes it, its seconds pass or the plugin expires it.
public final class HaylenBackgroundTask {
    // Tells the system how the app finished the task, on the frame thread of the engine, with `false` for work that failed or ran past its seconds.
    public interface Finish {
        void finish(boolean succeeded);
    }

    // The tasks that run by their handle, which the engine names as it finishes one.
    private static final Map<Long, HaylenBackgroundTask> running = new HashMap<>();

    private final Finish finish;
    private long handle;

    private HaylenBackgroundTask(Finish finish) {
        this.finish = finish;
    }

    static HaylenBackgroundTask start(Context context, String name, double seconds, Finish finish) {
        if (name == null || name.isEmpty()) {
            throw new IllegalArgumentException("A background task needs the name that the system knows it by, such as the unique name of its work.");
        }

        if (!(seconds > 0) || Double.isInfinite(seconds)) {
            throw new IllegalArgumentException("The background task \"" + name + "\" needs the positive number of seconds that the system gives it.");
        }

        if (finish == null) {
            throw new IllegalArgumentException("The background task \"" + name + "\" needs the finish that tells the system how the app finished it.");
        }

        HaylenEngine.load(context);
        HaylenBackgroundTask task = new HaylenBackgroundTask(finish);
        // The engine names the task only once it is in the list, so its finish always finds it.
        synchronized (running) {
            task.handle = nativeStart(name.getBytes(StandardCharsets.UTF_8), (float) seconds);
            if (task.handle == 0) {
                throw new IllegalStateException("The engine could not start the background task \"" + name + "\", as its log tells.");
            }

            running.put(task.handle, task);
        }

        return task;
    }

    // Ends the task because the system took its time back, such as from `onStopped` of a `Worker`, once, from any thread. The app hears that the task expired, and the finish does not run, since the system ended the task.
    public void expire() {
        end();
    }

    private synchronized boolean end() {
        if (handle == 0) {
            return false;
        }

        synchronized (running) {
            running.remove(handle);
        }

        nativeEnd(handle);
        handle = 0;
        return true;
    }

    // The engine calls it on the frame thread once the app finished the task or its seconds passed, which reaches the finish of the plugin unless the plugin expired the task first.
    static void finished(long handle, boolean succeeded) {
        HaylenBackgroundTask task;
        synchronized (running) {
            task = running.get(handle);
        }

        if (task != null && task.end()) {
            task.finish.finish(succeeded);
        }
    }

    private static native long nativeStart(byte[] name, float seconds);

    private static native void nativeEnd(long handle);
}
