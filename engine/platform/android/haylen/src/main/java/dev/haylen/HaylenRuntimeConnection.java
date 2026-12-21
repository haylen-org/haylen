package dev.haylen;

import dev.haylen.plugin.HaylenConnection;

// A connection that runs its end once, from any thread, the first time it disconnects.
final class HaylenRuntimeConnection implements HaylenConnection {
    private Runnable end;

    HaylenRuntimeConnection(Runnable end) {
        this.end = end;
    }

    @Override
    public void disconnect() {
        Runnable ending;
        synchronized (this) {
            ending = end;
            end = null;
        }

        if (ending != null) {
            ending.run();
        }
    }
}
