package dev.haylen.plugin;

// How a handler of a plugin runs: on the main thread, the default, or on the background thread that the handlers of every plugin share, so work that does not touch the UI, such as disk or database access, never holds up the main thread.
public final class HaylenHandlerOptions {
    // The `MAIN` handlers run on the main thread also while no activity runs, such as for an app that a plugin holds without a window, and a handler that needs the activity reads `activity()` of its context.
    public enum Threading {
        MAIN,
        BACKGROUND
    }

    public static final HaylenHandlerOptions MAIN = new HaylenHandlerOptions(Threading.MAIN);
    public static final HaylenHandlerOptions BACKGROUND = new HaylenHandlerOptions(Threading.BACKGROUND);

    private final Threading threading;

    public HaylenHandlerOptions(Threading threading) {
        this.threading = threading;
    }

    public Threading threading() {
        return threading;
    }
}
