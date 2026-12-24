package dev.haylen;

import android.content.Context;
import dev.haylen.plugin.HaylenBackgroundTask;
import java.nio.charset.StandardCharsets;
import java.util.HashMap;
import java.util.Map;

// A background task by the handle that the engine gives it, which holds the engine until the app finishes it, its seconds pass or the plugin expires it.
final class HaylenRuntimeBackgroundTask implements HaylenBackgroundTask {
    // The tasks that run by their handle, which the engine names as it finishes one.
    private static final Map<Long, HaylenRuntimeBackgroundTask> running = new HashMap<>();

    private final Finish finish;
    private long handle;

    private HaylenRuntimeBackgroundTask(Finish finish) {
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
        HaylenPlugins.appStarting(context);
        HaylenRuntimeBackgroundTask task = new HaylenRuntimeBackgroundTask(finish);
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

    @Override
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
        HaylenRuntimeBackgroundTask task;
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
