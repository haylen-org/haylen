package dev.haylen.plugin;

// What a registration of a plugin returns, such as a handler or a screen, which ends it once, from any thread. A later registration of the same name replaces the earlier one, whose connection then ends nothing.
public interface HaylenConnection {
    void disconnect();
}
