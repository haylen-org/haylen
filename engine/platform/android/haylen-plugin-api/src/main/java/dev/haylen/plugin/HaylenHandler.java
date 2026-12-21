package dev.haylen.plugin;

// Answers the calls of one method of a plugin with the parameters of the app, where bytes arrive as `byte[]` values and data views as `VarnDataView` values that share the memory of the app, and replies once through the reply, at once or later from any thread. A handler that throws fails its call: a `HaylenFailure` with its code and data, and any other error with the code `exception`.
@FunctionalInterface
public interface HaylenHandler {
    void handle(Object params, HaylenReply reply) throws Exception;
}
