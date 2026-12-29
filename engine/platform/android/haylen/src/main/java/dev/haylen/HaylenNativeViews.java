package dev.haylen;

import android.graphics.SurfaceTexture;
import android.os.Handler;
import android.os.Looper;
import android.util.SparseArray;
import android.view.Surface;
import android.view.View;
import dev.haylen.plugin.HaylenConnection;
import dev.haylen.plugin.HaylenView;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.HashMap;
import java.util.List;
import java.util.Map;
import java.util.function.Consumer;

// The native views that the `nativeView` nodes of the GUIs show, which the engine makes, places, feeds and ends on the frame thread, and which live on the main thread in the layer of the window that shows their GUI, the activity or the presentation of an output, over the surface of that window. Every call of a frame joins one batch, which the main thread applies together once the frame ended, so the views of a frame move together. What a view tells the engine goes back through `nativeEvent` from any thread.
final class HaylenNativeViews {
    // The kinds of `NativeViewsClient::EventKind`, in its order.
    static final int READY = 0;
    static final int FAILED = 1;
    static final int PREFERRED_SIZE = 2;
    static final int FOCUSED = 3;
    static final int BLURRED = 4;
    static final int FOCUS_NEXT = 5;
    static final int FOCUS_PREVIOUS = 6;
    static final int PLUGIN = 7;

    // The names of `NativeViewsClient::Mode` and `NativeViewsClient::Interaction`, in their order.
    static final String[] MODES = {"layered", "texture", "stream"};
    static final String[] INTERACTIONS = {"cooperative", "nativeFirst", "none"};

    private static final Handler mainThread = new Handler(Looper.getMainLooper());
    private static final Map<String, HaylenView.Factory> factories = new HashMap<>();
    private static final Object batchLock = new Object();
    private static List<Runnable> batch = new ArrayList<>();

    // Only the main thread reaches these.
    private static final Map<Long, HaylenNativeViewHost> hosts = new HashMap<>();
    private static final Map<Long, HaylenNativeOverlay> overlays = new HashMap<>();
    private static final SparseArray<HaylenNativeViewsLayer> outputLayers = new SparseArray<>();
    private static HaylenNativeViewsLayer layer;

    private HaylenNativeViews() {}

    static HaylenConnection addFactory(String plugin, String name, HaylenView.Factory factory) {
        if (name == null || name.isEmpty()) {
            throw new IllegalArgumentException("A native view of the plugin \"" + plugin + "\" needs a name.");
        }

        String key = plugin + "." + name;
        synchronized (factories) {
            factories.put(key, factory);
        }

        return () -> {
            synchronized (factories) {
                factories.remove(key, factory);
            }
        };
    }

    static HaylenView.Factory findFactory(String plugin, String name) {
        synchronized (factories) {
            return factories.get(plugin + "." + name);
        }
    }

    // The activity lays the layer right over its surface as it starts, and the views of an activity that goes fail, since their views belong to its window.
    static void attach(HaylenActivity activity) {
        layer = new HaylenNativeViewsLayer(activity);
        for (HaylenNativeOverlay overlay : overlays.values()) {
            if (overlay.getOutput() == 0) {
                overlay.attach(layer);
            }
        }
    }

    static void detach(HaylenActivity activity) {
        if (layer == null || layer.getActivity() != activity) {
            return;
        }

        for (HaylenNativeViewHost host : new ArrayList<>(hosts.values())) {
            if (host.getLayer() == layer) {
                host.fail("The activity that showed the native view went away, so the view went with its window.");
            }
        }

        for (HaylenNativeOverlay overlay : overlays.values()) {
            if (overlay.getOutput() == 0) {
                overlay.detach();
            }
        }

        layer = null;
    }

    // The presentation of an output lays a layer right over its surface once it shows, and the views of an output that closes fail, since their views belong to its window.
    static void attachOutput(int output, View surface, HaylenAccessibilityTree tree) {
        HaylenNativeViewsLayer shown = new HaylenNativeViewsLayer(surface, tree);
        outputLayers.put(output, shown);
        for (HaylenNativeOverlay overlay : overlays.values()) {
            if (overlay.getOutput() == output) {
                overlay.attach(shown);
            }
        }
    }

    static void detachOutput(int output) {
        HaylenNativeViewsLayer shown = outputLayers.get(output);
        if (shown == null) {
            return;
        }

        outputLayers.remove(output);
        for (HaylenNativeViewHost host : new ArrayList<>(hosts.values())) {
            if (host.getLayer() == shown) {
                host.fail("The output that showed the native view closed, so the view went with its window.");
            }
        }

        for (HaylenNativeOverlay overlay : overlays.values()) {
            if (overlay.getOutput() == output) {
                overlay.detach();
            }
        }
    }

    // The layer of the window of the app for the output 0, or of the window of an output.
    private static HaylenNativeViewsLayer findLayer(int output) {
        return output == 0 ? layer : outputLayers.get(output);
    }

    static HaylenNativeViewHost findHost(long id) {
        return hosts.get(id);
    }

    static void forget(long id) {
        hosts.remove(id);
    }

    // Makes a view in the window of the output that shows its GUI, or of the app for the output 0.
    static void create(long id, byte[] plugin, byte[] view, byte[] params, int mode, int interaction, boolean focusable, int output) {
        String pluginId = text(plugin);
        String name = text(view);
        String json = text(params);
        queue(() -> {
            HaylenNativeViewsLayer shown = findLayer(output);
            HaylenRuntimeViewRequest request = new HaylenRuntimeViewRequest(id, pluginId, name, json, MODES[mode], INTERACTIONS[interaction], focusable, shown);
            if (shown == null) {
                String window = output == 0 ? "No activity shows the app" : "The output of its GUI shows no window";
                request.fail(window + ", so the native view \"" + request.name() + "\" of the plugin \"" + request.plugin() + "\" has no window to show in.");
                return;
            }

            HaylenNativeViewHost host = new HaylenNativeViewHost(request, shown);
            hosts.put(id, host);
            host.start();
        });
    }

    // Takes the place of a view in one frame: the rectangle of its node, the linear part and the translation of its transform, its clip, the radii of its corners and its opacity, the regions that the GUI covers as the left, the top, the width and the height of each, whether it shows, its layer and the axes that the GUI around it drags along, all in framebuffer pixels.
    static void update(long id, float[] frame, float[] regions, boolean visible, int order, boolean dragsHorizontally, boolean dragsVertically) {
        HaylenNativeViewHost.Frame placed = new HaylenNativeViewHost.Frame(frame, regions, visible, order, dragsHorizontally, dragsVertically);
        queue(() -> withHost(id, host -> host.place(placed)));
    }

    static void setParams(long id, byte[] params) {
        String json = text(params);
        queue(() -> withHost(id, host -> host.setParams(json)));
    }

    static void pointer(long id, byte[] event) {
        String json = text(event);
        queue(() -> withHost(id, host -> host.pointer(json)));
    }

    static void key(long id, byte[] event) {
        String json = text(event);
        queue(() -> withHost(id, host -> host.key(json)));
    }

    static void typed(long id, byte[] value) {
        String typed = text(value);
        queue(() -> withHost(id, host -> host.typed(typed)));
    }

    static void focus(long id, boolean last) {
        queue(() -> withHost(id, host -> host.focus(last)));
    }

    static void blur(long id) {
        queue(() -> withHost(id, HaylenNativeViewHost::blur));
    }

    static void release(long id) {
        queue(() -> withHost(id, HaylenNativeViewHost::release));
    }

    // Opens the overlay on the frame thread, whose surface reaches the engine through `nativeOverlaySurface` before the call returns, so the GPU device draws into it from the first frame while the main thread lays its view out.
    static void openOverlay(long id, int output) {
        SurfaceTexture texture = new SurfaceTexture(false);
        Surface surface = new Surface(texture);
        nativeOverlaySurface(surface);
        queue(() -> {
            HaylenNativeOverlay overlay = new HaylenNativeOverlay(texture, surface, output);
            overlays.put(id, overlay);
            overlay.attach(findLayer(output));
        });
    }

    static void updateOverlay(long id, int left, int top, int width, int height, int order, boolean visible) {
        queue(() -> {
            HaylenNativeOverlay overlay = overlays.get(id);
            if (overlay != null) {
                overlay.place(left, top, width, height, order, visible);
            }
        });
    }

    static void releaseOverlay(long id) {
        queue(() -> {
            HaylenNativeOverlay overlay = overlays.remove(id);
            if (overlay != null) {
                overlay.release();
            }
        });
    }

    // Applies the calls of the frame that ended on the main thread, with the framebuffer pixels in a pixel of the window, which a pixel density cap of the app lowers, and the transaction of the window that shows the frame with them, so the views and the frame reach the screen together.
    static void commit(float scale) {
        Consumer<View> transaction = HaylenFrameTransactions.take();
        List<Runnable> calls;
        synchronized (batchLock) {
            if (batch.isEmpty() && transaction == null) {
                return;
            }

            calls = batch;
            batch = new ArrayList<>();
        }

        mainThread.post(() -> {
            if (layer != null) {
                layer.setScale(scale);
            }

            for (Runnable call : calls) {
                call.run();
            }

            if (layer != null) {
                layer.order();
            }

            for (int index = 0; index < outputLayers.size(); ++index) {
                outputLayers.valueAt(index).order();
            }

            if (transaction != null) {
                transaction.accept(layer);
            }
        });
    }

    private static void queue(Runnable call) {
        synchronized (batchLock) {
            batch.add(call);
        }
    }

    private static void withHost(long id, Consumer<HaylenNativeViewHost> call) {
        HaylenNativeViewHost host = hosts.get(id);
        if (host != null) {
            call.accept(host);
        }
    }

    static String text(byte[] bytes) {
        return new String(bytes, StandardCharsets.UTF_8);
    }

    static byte[] bytes(String text) {
        return text == null ? new byte[0] : text.getBytes(StandardCharsets.UTF_8);
    }

    // Tells the engine what a view did, from any thread, with the size in framebuffer pixels, the name, the JSON, the code and the sentence that its kind carries.
    static native void nativeEvent(long id, int kind, float width, float height, byte[] name, byte[] data, byte[] code, byte[] message);

    private static native void nativeOverlaySurface(Surface surface);
}
