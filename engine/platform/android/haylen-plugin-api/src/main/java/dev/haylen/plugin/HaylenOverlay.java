package dev.haylen.plugin;

import android.graphics.Rect;
import android.view.View;

// Places native views of a plugin over the app, such as banner ads or forms. The views join the layout of the surface of the app, above it, so they draw, take the touches inside their frame and may take the focus and the keyboard, such as the fields of a form, while every other touch reaches the app. They follow the safe area, rotations and size changes, and end with the activity, so a plugin places its views again for a new activity. Every method runs on the main thread.
public interface HaylenOverlay {
    // A view over the app. It reserves the edge of its anchor while it shows, when its placement asks for it.
    interface Panel {
        // Moves or resizes the view.
        void update(HaylenPlacement placement);

        // Hides or shows the view. A hidden view reserves nothing.
        void setVisible(boolean visible);

        // Takes the view off the app for good and gives its edge back, so the plugin may place the view again.
        void remove();

        // The frame of the view in the pixels of the activity window, or `null` while it does not show.
        Rect bounds();
    }

    // Places the view over the app and returns its panel. Throws an `IllegalStateException` while no activity exists.
    Panel add(View view, HaylenPlacement placement);
}
