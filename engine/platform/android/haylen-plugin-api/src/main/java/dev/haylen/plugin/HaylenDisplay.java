package dev.haylen.plugin;

import android.graphics.Rect;

// A display that a plugin shows the app on through `HaylenPluginContext.addDisplay`, such as the surface that the Car App Library hands a navigation app, which the engine lists among its displays with the id `<plugin>.<name>` and the app opens an output on. The GPU device of the app draws into the surface of the plugin, and the input of the display reaches the input of the engine with the id of the display. Every method runs on any thread, and the plugin removes the display before Android ends its surface.
public interface HaylenDisplay {
    // The phase of the gesture that a pan or a scroll of the display belongs to.
    enum ScrollPhase {
        NONE,
        BEGAN,
        CHANGED,
        ENDED,
        MOMENTUM,
    }

    // Whether the display shows light or dark colors, such as the night mode of a car, or `UNSPECIFIED` where the plugin does not tell.
    enum Appearance {
        UNSPECIFIED,
        LIGHT,
        DARK,
    }

    String id();

    // The part of the surface that nothing covers, in its pixels, such as the map of a car display without the panels that the system draws over it. It is the whole surface until the plugin sets it.
    void setWorkArea(Rect pixels);

    void setAppearance(Appearance appearance);

    // Whether the display shows the app now. The output of the app hides while it is `false`, and the app keeps running its frames while it is `true`, also without an activity. A new display shows the app.
    void setForeground(boolean foreground);

    // Hands the engine a pan or a scroll of the display in pixels of its surface, with positive values for scrolling up and to the left, as the content follows a finger that moves down and to the right.
    void postScroll(float pixelsX, float pixelsY, ScrollPhase phase);

    // Hands the engine a key of the display that went down or up, named as the scripts name keys, such as `up`, `left` or `enter`, which a knob or the buttons of a car press.
    void postKey(String key, boolean pressed);

    // Removes the display, which ends the output of the app on it, and returns once the engine let go of the surface, so the plugin calls it before its surface ends, such as in `onSurfaceDestroyed`.
    void remove();
}
