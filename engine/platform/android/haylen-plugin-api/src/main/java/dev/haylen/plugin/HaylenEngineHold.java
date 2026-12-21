package dev.haylen.plugin;

// A hold of the engine that a plugin made through `HaylenPluginContext.holdEngine`, which keeps the app running without an activity until `release`. The engine ends the app once no activity shows it and no hold lasts.
public interface HaylenEngineHold {
    // Lets the engine go, once, from any thread.
    void release();
}
