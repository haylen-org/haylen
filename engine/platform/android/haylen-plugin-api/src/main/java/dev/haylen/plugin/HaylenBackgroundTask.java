package dev.haylen.plugin;

// A task that the system runs the app for in the background, which a plugin starts through `HaylenPluginContext.startBackgroundTask` once the system wakes the app for it, such as from the `doWork` of a `Worker` of WorkManager. It holds the engine until the app finishes it, its seconds pass or the plugin expires it.
public interface HaylenBackgroundTask {
    // Tells the system how the app finished the task, on the frame thread of the engine, with `false` for work that failed or ran past its seconds.
    @FunctionalInterface
    interface Finish {
        void finish(boolean succeeded);
    }

    // Ends the task because the system took its time back, such as from `onStopped` of a `Worker`, once, from any thread. The app hears that the task expired, and the finish does not run, since the system ended the task.
    void expire();
}
