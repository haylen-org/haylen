package dev.haylen.plugin;

// The answer of one call of the app, which counts once: later answers, and answers after the app gave the call up, are dropped. The data views of the parameters belong to the call until it answers, so a handler keeps one longer with `retain`.
public interface HaylenReply {
    // Answers with `null`, a string, a number, a boolean, a `JSONObject`, a `JSONArray`, a map, a collection or an array, with `byte[]` and `ByteBuffer` values anywhere inside, which cross as bytes. Any other object, such as one of a class of the plugin, fails the call with the name of its class.
    void success(Object value);

    void failure(String message);

    // Fails the call with a code that tells failures apart and data for the app, both optional.
    void failure(String message, String code, Object data);

    // Fails the call with a thrown error: a `HaylenFailure` keeps its code and data, and any other error fails with the code `exception`.
    void failure(Throwable error);

    boolean isCancelled();

    // Runs the listener on the main thread once the app cancels the call or its timeout passes, at once when that already happened, so the handler stops working on it.
    void onCancel(Runnable listener);
}
