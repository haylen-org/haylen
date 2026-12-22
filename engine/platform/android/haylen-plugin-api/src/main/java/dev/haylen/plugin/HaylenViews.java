package dev.haylen.plugin;

// The native views of a plugin, which the `nativeView` nodes of the GUIs show by the id of the plugin and the name of the view.
public interface HaylenViews {
    // Adds the view `name`, which the factory makes on the main thread for every node that names the plugin and `name`, until the connection ends or a later factory of the name replaces it. Throws an `IllegalArgumentException` for an empty name.
    HaylenConnection add(String name, HaylenView.Factory factory);
}
