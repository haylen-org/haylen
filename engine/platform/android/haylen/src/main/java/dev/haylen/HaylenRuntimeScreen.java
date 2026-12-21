package dev.haylen;

import android.os.Handler;
import android.os.Looper;
import dev.haylen.plugin.HaylenScreen;
import java.util.ArrayList;
import java.util.List;
import org.json.JSONException;

// A screen that the engine asked a plugin to show, which ends once through the natives of the engine, or through the restore of the relay when the process ended under it.
final class HaylenRuntimeScreen implements HaylenScreen {
    private static final Handler mainThread = new Handler(Looper.getMainLooper());

    private final long id;
    private final String plugin;
    private final String name;
    private final String state;
    private final boolean opaque;
    private final boolean restored;
    private final List<Runnable> cancelListeners = new ArrayList<>();
    private boolean ended;
    private boolean cancelled;
    // The request code of the activity that the launcher of a contract screen started, which a cancel finishes, or -1. Only the main thread reaches it.
    private int requestCode = -1;

    HaylenRuntimeScreen(long id, String plugin, String name, String state, boolean opaque, boolean restored) {
        this.id = id;
        this.plugin = plugin;
        this.name = name;
        this.state = state;
        this.opaque = opaque;
        this.restored = restored;
    }

    @Override
    public String name() {
        return name;
    }

    @Override
    public boolean isOpaque() {
        return opaque;
    }

    @Override
    public boolean isRestored() {
        return restored;
    }

    @Override
    public void finish(Object result) {
        HaylenPayload payload;
        try {
            payload = HaylenPayload.encode(result);
        } catch (JSONException error) {
            end(false, HaylenBridge.encodeFailure("The screen \"" + name + "\" ended with a value that is not JSON: " + HaylenBridge.reason(error), null, null), HaylenPayload.NO_BUFFERS);
            return;
        }

        end(true, payload.json, payload.buffers);
    }

    @Override
    public void fail(String message, String code, Object data) {
        end(false, HaylenBridge.encodeFailure(message, code, data), HaylenPayload.NO_BUFFERS);
    }

    @Override
    public void fail(Throwable error) {
        end(false, HaylenBridge.encodeFailure(error), HaylenPayload.NO_BUFFERS);
    }

    @Override
    public synchronized boolean isCancelled() {
        return cancelled;
    }

    @Override
    public void onCancel(Runnable listener) {
        synchronized (this) {
            if (!cancelled) {
                cancelListeners.add(listener);
                return;
            }
        }

        mainThread.post(listener);
    }

    long id() {
        return id;
    }

    String plugin() {
        return plugin;
    }

    String state() {
        return state;
    }

    // The key of the plugin and the screen, under which the activity registers the launcher of the screen.
    String key() {
        return HaylenScreens.key(plugin, name);
    }

    int requestCode() {
        return requestCode;
    }

    void startedActivity(int value) {
        requestCode = value;
    }

    synchronized boolean hasCancelListeners() {
        return !cancelListeners.isEmpty();
    }

    void cancel() {
        List<Runnable> listeners;
        synchronized (this) {
            if (cancelled || ended) {
                return;
            }

            cancelled = true;
            listeners = new ArrayList<>(cancelListeners);
            cancelListeners.clear();
        }

        for (Runnable listener : listeners) {
            listener.run();
        }
    }

    // A screen that the process ended under reaches the next app through the restore of the relay, with its kept state.
    private void end(boolean ok, byte[] json, Object[] buffers) {
        synchronized (this) {
            if (ended) {
                return;
            }

            ended = true;
        }

        HaylenScreens.ended(this);

        if (restored) {
            nativeRestore(HaylenBridge.utf8(plugin), HaylenBridge.utf8(name), HaylenBridge.utf8(state), ok, json, buffers);
        } else {
            nativeFinish(id, ok, json, buffers);
        }
    }

    private static native void nativeFinish(long id, boolean ok, byte[] json, Object[] buffers);

    private static native void nativeRestore(byte[] plugin, byte[] name, byte[] state, boolean ok, byte[] json, Object[] buffers);
}
