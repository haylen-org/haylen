package dev.haylen.plugin;

import android.view.View;
import org.json.JSONObject;

// A native view of a plugin that a `nativeView` node of a GUI shows, which the factory of the plugin makes for every node that names it. The runtime calls it on the main thread. A view of the `layered` or the `texture` mode gives its view, which the runtime sizes to the node and places, clips, fades and transforms with it or draws into the picture of the node, and a view of the `stream` mode draws its frames into a video stream of the plugin instead and takes the input that the node takes over its picture.
public interface HaylenView {
    // Makes the view that a node asks for, or returns `null` after it failed the request with the reason.
    interface Factory {
        HaylenView make(HaylenViewRequest request);
    }

    // The view of the `layered` and the `texture` modes, which the runtime holds while the node lives.
    default View view() {
        return null;
    }

    // Takes the parameters that the node holds now, every time the app changes them. A failure fails the view, whose node hears `failed` with its sentence, and a view that leaves it out fails too, since the app changed something that it cannot show.
    default void setParams(JSONObject params) throws HaylenFailure {
        throw new HaylenFailure("The view takes no parameters once it is made.", "unsupported", null);
    }

    // Takes the focus of the keyboard at the first control of the view for `first`, or at its last control for `last`, and returns whether it did. Without it, the runtime gives the focus to the first or the last view inside the view that takes it.
    default boolean focus(String entry) {
        return false;
    }

    // Hears that the view hides or shows again, such as when its node scrolls out of sight.
    default void setVisible(boolean visible) {}

    // In the `stream` mode, takes a pointer that the node takes over the picture of the view, as `kind`, `device`, `id`, `x`, `y`, `button`, `scrollX`, `scrollY`, `precise`, `shift`, `control`, `alt` and `super`, with positions in framebuffer pixels from the top left of the view.
    default void pointer(JSONObject event) {}

    // In the `stream` mode, takes a key that the node takes while it holds the focus, as `key`, `down`, `repeat`, `shift`, `control`, `alt` and `super`.
    default void key(JSONObject event) {}

    // In the `stream` mode, takes the text that a key typed while the node holds the focus.
    default void text(String text) {}

    // Lets the view go, once its node leaves the GUI.
    default void dispose() {}
}
