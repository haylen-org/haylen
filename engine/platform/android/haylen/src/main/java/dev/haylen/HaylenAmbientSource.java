package dev.haylen;

import androidx.activity.ComponentActivity;

// Follows the ambient mode of the screen of a watch. The library `haylen-wear` implements it with the observer of Wear OS and names its class in the meta-data `dev.haylen.ambient` of its manifest, so only the apps for watches carry the libraries of Wear OS.
public interface HaylenAmbientSource {
    // Follows the ambient mode of the activity while it lives, and tells the listener of each change and each update on the main thread.
    void start(ComponentActivity activity, Listener listener);

    // Hears the ambient mode of the screen.
    interface Listener {
        void onChanged(boolean active, boolean lowBit, boolean burnInProtection);

        void onUpdate();
    }
}
