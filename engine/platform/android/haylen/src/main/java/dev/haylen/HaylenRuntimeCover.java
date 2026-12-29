package dev.haylen;

import dev.haylen.plugin.HaylenCover;
import java.util.concurrent.atomic.AtomicReference;

// A cover of the app that ends once with the action of its context.
final class HaylenRuntimeCover implements HaylenCover {
    private final AtomicReference<Runnable> end;

    // Takes the action that ends the cover, or none for a cover that covers nothing.
    HaylenRuntimeCover(Runnable end) {
        this.end = new AtomicReference<>(end);
    }

    @Override
    public void release() {
        Runnable ending = end.getAndSet(null);
        if (ending != null) {
            ending.run();
        }
    }
}
