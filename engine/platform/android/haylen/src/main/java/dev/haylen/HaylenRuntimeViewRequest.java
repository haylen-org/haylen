package dev.haylen;

import android.content.Context;
import android.util.Log;
import dev.haylen.plugin.HaylenViewRequest;
import org.json.JSONException;
import org.json.JSONObject;

// The request of one native view, which the factory of its plugin receives and the view keeps. Once the node let the view go, every call does nothing.
final class HaylenRuntimeViewRequest implements HaylenViewRequest {
    private static final String TAG = "haylen";

    private final long id;
    private final String plugin;
    private final String name;
    private final JSONObject params;
    private final String mode;
    private final String interaction;
    private final boolean focusable;
    private final HaylenNativeViewsLayer layer;
    private volatile boolean ended;
    private volatile boolean failed;

    HaylenRuntimeViewRequest(long id, String plugin, String name, String params, String mode, String interaction, boolean focusable, HaylenNativeViewsLayer shownIn) {
        this.id = id;
        this.plugin = plugin;
        this.name = name;
        this.params = parse(params);
        this.mode = mode;
        this.interaction = interaction;
        this.focusable = focusable;
        layer = shownIn;
    }

    String plugin() {
        return plugin;
    }

    String name() {
        return name;
    }

    boolean hasFailed() {
        return failed;
    }

    void end() {
        ended = true;
    }

    @Override
    public long id() {
        return id;
    }

    @Override
    public JSONObject params() {
        return params;
    }

    @Override
    public String mode() {
        return mode;
    }

    @Override
    public String interaction() {
        return interaction;
    }

    @Override
    public boolean focusable() {
        return focusable;
    }

    @Override
    public Context context() {
        return layer.getContext();
    }

    @Override
    public void emit(String event, Object data) {
        if (ended) {
            return;
        }

        Object wrapped = JSONObject.wrap(data);
        if (wrapped == null) {
            Log.e(TAG, "The native view \"" + name + "\" of the plugin \"" + plugin + "\" sends the event \"" + event + "\" with data that is no JSON value, so the event is dropped.");
            return;
        }

        try {
            report(HaylenNativeViews.PLUGIN, 0, 0, event, HaylenPayload.write(wrapped));
        } catch (JSONException error) {
            Log.e(TAG, "The native view \"" + name + "\" of the plugin \"" + plugin + "\" sends the event \"" + event + "\" with data that JSON cannot hold, so the event is dropped: " + error.getMessage());
        }
    }

    @Override
    public void setPreferredSize(int width, int height) {
        float scale = layer.getScale();
        report(HaylenNativeViews.PREFERRED_SIZE, width * scale, height * scale, null, null);
    }

    @Override
    public void showStream(String stream) {
        if (!mode.equals("stream")) {
            Log.e(TAG, "The native view \"" + name + "\" of the plugin \"" + plugin + "\" names a video stream in the \"" + mode + "\" mode, where the runtime shows the view itself.");
            return;
        }

        report(HaylenNativeViews.READY, 0, 0, stream, null);
    }

    @Override
    public void fail(String message) {
        fail(message, null);
    }

    // Fails the view with the code that apps compare, or without one for `failed`.
    void fail(String message, String code) {
        failed = true;
        if (!ended) {
            HaylenNativeViews.nativeEvent(id, HaylenNativeViews.FAILED, 0, 0, HaylenNativeViews.bytes(null), HaylenNativeViews.bytes(null), HaylenNativeViews.bytes(code), HaylenNativeViews.bytes(message));
        }
    }

    // Tells the engine what the view did, until the node let the view go.
    void report(int kind, float width, float height, String eventName, String data) {
        if (!ended) {
            HaylenNativeViews.nativeEvent(id, kind, width, height, HaylenNativeViews.bytes(eventName), HaylenNativeViews.bytes(data), HaylenNativeViews.bytes(null), HaylenNativeViews.bytes(null));
        }
    }

    private static JSONObject parse(String params) {
        try {
            return new JSONObject(params);
        } catch (JSONException error) {
            throw new IllegalArgumentException("The engine handed the parameters of a native view as no JSON object.", error);
        }
    }
}
