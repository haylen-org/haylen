package dev.haylen.plugin;

// A screen of a plugin that shows over the app until it ends with one result, such as a paywall, a sign-in flow or the activity of an SDK, which the app opens with `handle:openScreenAsync(name, params, options)`. The engine covers the app before the screen shows and until it ends. The first end counts, from any thread, and later ends are dropped.
public interface HaylenScreen {
    // Opens a screen that the plugin shows itself, such as through the launcher of an SDK, on the main thread. The plugin ends it through the screen, and a thrown exception fails it like `fail(Throwable)`.
    @FunctionalInterface
    interface Opener {
        void open(Object params, HaylenScreen screen) throws Exception;
    }

    // Turns the parameters of the app into the input of the Activity Result contract of a screen, on the main thread.
    @FunctionalInterface
    interface Input<I> {
        I create(Object params) throws Exception;
    }

    // Turns the output of the contract into the result of the screen, any value that `HaylenReply.success` takes. A thrown `HaylenFailure` fails the screen with its code and data.
    @FunctionalInterface
    interface Output<O> {
        Object convert(O output) throws Exception;
    }

    String name();

    // Whether the app asked for a screen that hides it completely.
    boolean isOpaque();

    // Whether the process ended while the screen showed, so its end reaches the next app as the retained event `screenRestored` with the state that the earlier app gave.
    boolean isRestored();

    // Ends the screen with its result, converted like the value of `HaylenReply.success`, with `byte[]` and `ByteBuffer` values as bytes.
    void finish(Object result);

    // Ends the screen with a failure, such as the code `cancelled` when the person closed it, whose code and data the call keeps.
    void fail(String message, String code, Object data);

    // Ends the screen with a thrown error: a `HaylenFailure` keeps its code and data, and any other error fails with the code `exception`.
    void fail(Throwable error);

    // Whether the app gave the screen up, with a cancel or a timeout.
    boolean isCancelled();

    // Runs the listener on the main thread when the app gives the screen up, at once when that already happened, so the plugin closes the UI that it shows itself and ends the screen.
    void onCancel(Runnable listener);
}
