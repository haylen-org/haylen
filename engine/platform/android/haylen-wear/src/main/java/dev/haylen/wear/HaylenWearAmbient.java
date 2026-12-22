package dev.haylen.wear;

import androidx.activity.ComponentActivity;
import androidx.core.content.ContextCompat;
import androidx.wear.ambient.AmbientLifecycleObserver;
import androidx.wear.ambient.AmbientLifecycleObserverKt;
import dev.haylen.HaylenAmbientSource;

// Follows the ambient mode of a watch with the observer of Wear OS, which keeps the app on the screen dimmed while the person does not look at it and asks it for an update about once a minute.
public final class HaylenWearAmbient implements HaylenAmbientSource {
    @Override
    public void start(ComponentActivity activity, Listener listener) {
        AmbientLifecycleObserver observer = AmbientLifecycleObserverKt.AmbientLifecycleObserver(activity, ContextCompat.getMainExecutor(activity), new Callback(listener));
        activity.getLifecycle().addObserver(observer);
    }

    // Hands the listener each change of the mode, with what the screen of the watch keeps from the app while it lasts.
    private static final class Callback implements AmbientLifecycleObserver.AmbientLifecycleCallback {
        private final Listener listener;

        Callback(Listener listener) {
            this.listener = listener;
        }

        @Override
        public void onEnterAmbient(AmbientLifecycleObserver.AmbientDetails details) {
            listener.onChanged(true, details.getDeviceHasLowBitAmbient(), details.getBurnInProtectionRequired());
        }

        @Override
        public void onUpdateAmbient() {
            listener.onUpdate();
        }

        @Override
        public void onExitAmbient() {
            listener.onChanged(false, false, false);
        }
    }
}
