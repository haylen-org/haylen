package dev.haylen.plugin;

// How an event of a plugin reaches the app. A retained event waits for the first listener of its name, such as the link that opened the app, which arrives before the app listens. The batched events of a name that arrive in one frame reach the app as one list in order, such as the readings of a sensor.
public final class HaylenEmitOptions {
    public static final HaylenEmitOptions NONE = new HaylenEmitOptions(false, false);
    public static final HaylenEmitOptions RETAIN = new HaylenEmitOptions(true, false);
    public static final HaylenEmitOptions BATCHED = new HaylenEmitOptions(false, true);

    private final boolean retain;
    private final boolean batched;

    public HaylenEmitOptions(boolean retain, boolean batched) {
        this.retain = retain;
        this.batched = batched;
    }

    public boolean isRetained() {
        return retain;
    }

    public boolean isBatched() {
        return batched;
    }
}
