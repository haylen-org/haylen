package dev.haylen;

import dev.haylen.plugin.HaylenConnection;
import dev.haylen.plugin.HaylenView;
import dev.haylen.plugin.HaylenViews;

// The native views of one plugin, which its context hands it.
final class HaylenRuntimeViews implements HaylenViews {
    private final String plugin;

    HaylenRuntimeViews(String plugin) {
        this.plugin = plugin;
    }

    @Override
    public HaylenConnection add(String name, HaylenView.Factory factory) {
        return HaylenNativeViews.addFactory(plugin, name, factory);
    }
}
