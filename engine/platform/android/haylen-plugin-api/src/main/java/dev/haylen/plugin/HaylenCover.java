package dev.haylen.plugin;

// A cover of the app that a plugin made through `HaylenPluginContext.coverApp`, which halts and mutes the app until `release`, or until the activity is destroyed.
public interface HaylenCover {
    // Ends the cover, once, from any thread.
    void release();
}
