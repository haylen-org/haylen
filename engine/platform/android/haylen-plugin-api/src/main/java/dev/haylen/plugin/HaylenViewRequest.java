package dev.haylen.plugin;

import android.content.Context;
import org.json.JSONObject;

// What a `nativeView` node asks the factory of a plugin for, and how the view talks back to the node. The view keeps the request while it lives, and every call after the node let the view go does nothing. Its methods work from any thread.
public interface HaylenViewRequest {
    // The number of the view, which the calls of the bridge to the plugin name it by in `view`.
    long id();

    JSONObject params();

    // How the GUI shows the view: `layered`, `texture` or `stream`.
    String mode();

    // Who takes the pointer over the view: `cooperative`, `nativeFirst` or `none`.
    String interaction();

    boolean focusable();

    // The activity that shows the node, which the view of the `layered` and the `texture` modes takes as its context.
    Context context();

    // Sends the event `event` of the plugin with the JSON of `data`, a value of `org.json` or `null`, which the app hears on the node as `nativeEvent`.
    void send(String event, Object data);

    // Tells the size in pixels of the screen that the content of the view prefers, which a node that fits its content takes.
    void setPreferredSize(int width, int height);

    // In the `stream` mode, names the video stream of the plugin, which `openVideoStream` of its context opened, whose frames the node draws, and shows the view.
    void showStream(String name);

    // Fails the view with the sentence that says why, so the node shows its placeholder.
    void fail(String message);
}
