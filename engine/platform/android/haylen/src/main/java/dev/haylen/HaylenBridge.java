package dev.haylen;

import android.os.Handler;
import android.os.Looper;
import android.util.Log;
import com.varn.VarnDataView;
import dev.haylen.plugin.HaylenConnection;
import dev.haylen.plugin.HaylenEmitOptions;
import dev.haylen.plugin.HaylenFailure;
import dev.haylen.plugin.HaylenHandler;
import dev.haylen.plugin.HaylenHandlerOptions;
import dev.haylen.plugin.HaylenListener;
import dev.haylen.plugin.HaylenReply;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.Collections;
import java.util.HashMap;
import java.util.LinkedHashSet;
import java.util.List;
import java.util.Map;
import java.util.Set;
import java.util.concurrent.ConcurrentHashMap;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;
import org.json.JSONException;
import org.json.JSONObject;

// Native side of the platform bridge on Android, which the handlers, the events and the listeners of the events of the engine of the plugins go through, through the context of each plugin. Handlers run on the main thread or on the shared background thread and may reply later from any thread. A handler that throws fails its call instead of crashing the app. Parameters, results and events carry bytes as `byte[]` and `ByteBuffer` values, which cross as byte buffers instead of text.
final class HaylenBridge {
    // Events that Java sends before the native library loads wait here, up to this many of each name, and the engine keeps those that come later while no app runs.
    private static final int KEPT_EVENTS_PER_NAME = 32;

    private static final Handler mainThread = new Handler(Looper.getMainLooper());

    // The bridge of the process, which `HaylenProcess` keeps: the handlers that the plugins add before the native library loads, the calls that wait for their replies, the background thread of the handlers, the events that wait for the native library, the listeners of the events of the engine with the native listener of each event and the running activity.
    static final class State {
        private final Map<String, Registration> handlers = new ConcurrentHashMap<>();
        private final Map<String, Set<Listener>> listeners = new HashMap<>();
        private final Map<String, Long> nativeListeners = new HashMap<>();
        private final Map<Long, PendingReply> pending = new ConcurrentHashMap<>();
        private final ExecutorService background = Executors.newSingleThreadExecutor(task -> {
            Thread thread = new Thread(task, "haylen-bridge");
            thread.setDaemon(true);
            return thread;
        });
        private final List<KeptEvent> keptEvents = new ArrayList<>();
        private boolean nativeAttached;
        private volatile HaylenActivity activity;
    }

    private HaylenBridge() {}

    private static State state() {
        return HaylenProcess.get().bridge();
    }

    // Answers the method with the handler on the thread of the options, until the connection ends or a later handler of the method replaces it.
    static HaylenConnection addHandler(String method, HaylenHandlerOptions options, HaylenHandler handler) {
        Registration registration = new Registration(handler, options.threading());
        state().handlers.put(method, registration);
        return new HaylenRuntimeConnection(() -> state().handlers.remove(method, registration));
    }

    // Hears an event of the engine by its name in Lua on the main thread, until the connection ends. The first listener of an event asks the engine for it once the native library loaded, and the last one that disconnects lets it go.
    static HaylenConnection listen(String plugin, String event, HaylenListener listener) {
        if (event == null || event.isEmpty()) {
            throw new IllegalArgumentException("The plugin \"" + plugin + "\" listens to an event without a name. Name an event of the engine, such as \"appErrorRaised\".");
        }

        State state = state();
        Listener entry = new Listener(plugin, listener);
        synchronized (state.keptEvents) {
            Set<Listener> listeners = state.listeners.computeIfAbsent(event, name -> new LinkedHashSet<>());
            listeners.add(entry);
            if (state.nativeAttached && !state.nativeListeners.containsKey(event)) {
                state.nativeListeners.put(event, nativeAddListener(utf8(event)));
            }
        }

        return new HaylenRuntimeConnection(() -> {
            synchronized (state.keptEvents) {
                Set<Listener> listeners = state.listeners.get(event);
                if (listeners == null || !listeners.remove(entry) || !listeners.isEmpty()) {
                    return;
                }

                state.listeners.remove(event);
                Long nativeListener = state.nativeListeners.remove(event);
                if (nativeListener != null) {
                    nativeRemoveListener(nativeListener);
                }
            }
        });
    }

    // Sends an event to the app. A retained event that arrives while nothing listens waits for the first listener. The batched events of a name that arrive in one frame reach the app once, as one list in order, which suits sensors and progress. An event sent while no app runs, such as before the first activity loads the native library or while the app restarts, waits for the next app. A payload that is not JSON is logged and dropped.
    static void emit(String event, Object payload, HaylenEmitOptions options) {
        HaylenPayload encoded;
        try {
            encoded = HaylenPayload.encode(payload);
        } catch (JSONException error) {
            Log.e("haylen", "The event \"" + event + "\" carried a payload that is not JSON and was dropped: " + reason(error));
            return;
        }

        KeptEvent kept = new KeptEvent(event, utf8(event), encoded, options.isRetained(), options.isBatched());
        State state = state();
        synchronized (state.keptEvents) {
            if (state.nativeAttached) {
                kept.send();
                return;
            }

            // The oldest event of the name gives way once the name has its limit.
            int oldest = -1;
            int count = 0;
            for (int index = 0; index < state.keptEvents.size(); ++index) {
                if (!state.keptEvents.get(index).event.equals(event)) {
                    continue;
                }

                if (oldest < 0) {
                    oldest = index;
                }

                ++count;
            }

            if (count == KEPT_EVENTS_PER_NAME) {
                state.keptEvents.remove(oldest);
            }

            state.keptEvents.add(kept);
        }
    }

    // The running activity, or `null` while there is none.
    static HaylenActivity activity() {
        return state().activity;
    }

    static void attach(HaylenActivity owner) {
        state().activity = owner;
    }

    // A newer activity may have attached itself before an older one goes away.
    static void detach(HaylenActivity owner) {
        State state = state();
        if (state.activity == owner) {
            state.activity = null;
        }
    }

    // Called by the native library once it loaded, which keeps the events that come while no app runs from then on, so the events kept here reach it first, in order, and the engine hands it the events that the plugins listen to.
    static void attachNative() {
        State state = state();
        synchronized (state.keptEvents) {
            state.nativeAttached = true;
            for (String event : state.listeners.keySet()) {
                state.nativeListeners.put(event, nativeAddListener(utf8(event)));
            }

            for (KeptEvent kept : state.keptEvents) {
                kept.send();
            }

            state.keptEvents.clear();
        }
    }

    // Called from the native frame thread for every call that no C++ handler answers, with the byte buffers of its parameters and the handles of its views, to which it takes references of its own before it returns. The parameters are parsed on the thread of the handler, so the frame thread only hands the call over. A call of an app that started before its plugins, such as for a background task after they stopped, waits until they started.
    static void dispatch(long call, byte[] methodBytes, byte[] paramsBytes, byte[][] buffers, long[] views) {
        String method = new String(methodBytes, StandardCharsets.UTF_8);
        PendingReply reply = new PendingReply(call, method, HaylenPayload.share(views));
        state().pending.put(call, reply);
        HaylenPlugins.runOnceStarted(() -> run(method, paramsBytes, buffers, reply));
    }

    private static void run(String method, byte[] paramsBytes, byte[][] buffers, PendingReply reply) {
        Registration registration = state().handlers.get(method);
        if (registration == null) {
            reply.failure("Nothing answers \"" + method + "\" on this platform. Check that \"plugins\" of \"haylen.json\" lists the plugin that adds it, that the plugin supports this platform and that the name is right.", "noHandler", null);
            return;
        }

        Runnable run = () -> handle(method, registration, paramsBytes, buffers, reply);
        if (registration.threading == HaylenHandlerOptions.Threading.BACKGROUND) {
            state().background.execute(run);
        } else {
            mainThread.post(run);
        }
    }

    // Called from the native frame thread with an event of the engine that a plugin listens to and its fields as a JSON object, which its listeners hear on the main thread.
    static void deliver(byte[] eventBytes, byte[] payloadBytes) {
        String event = new String(eventBytes, StandardCharsets.UTF_8);
        String payload = new String(payloadBytes, StandardCharsets.UTF_8);
        mainThread.post(() -> {
            List<Listener> listeners;
            State state = state();
            synchronized (state.keptEvents) {
                listeners = new ArrayList<>(state.listeners.getOrDefault(event, Collections.emptySet()));
            }

            for (Listener listener : listeners) {
                listener.hear(event, payload);
            }
        });
    }

    // Called from the native frame thread when the app cancels a call or its timeout passes.
    static void cancel(long call) {
        PendingReply reply = state().pending.remove(call);
        if (reply != null) {
            reply.cancel();
        }
    }

    private static void handle(String method, Registration registration, byte[] paramsBytes, byte[][] buffers, PendingReply reply) {
        if (reply.isCancelled()) {
            reply.closeViews();
            return;
        }

        Object params;
        try {
            params = HaylenPayload.decode(paramsBytes, buffers, reply.views);
        } catch (JSONException error) {
            reply.failure("The parameters of \"" + method + "\" are not JSON: " + reason(error));
            return;
        }

        try {
            registration.handler.handle(params, reply);
        } catch (Exception error) {
            reply.failure(error);
        }
    }

    // A failure as the JSON that the engine reads, `{message, code, data}`, whose code and data are optional. Failures carry JSON alone.
    static byte[] encodeFailure(String message, String code, Object data) {
        String text = message == null ? "The native call failed." : message;
        try {
            JSONObject failure = new JSONObject().put("message", text).putOpt("code", code);
            if (data != null) {
                failure.put("data", JSONObject.wrap(data));
            }

            return utf8(HaylenPayload.write(failure));
        } catch (JSONException error) {
            return utf8(JSONObject.quote(text));
        }
    }

    // A `HaylenFailure` keeps its code and data, and any other error fails with the code `exception` and the class of the error in `data.type`.
    static byte[] encodeFailure(Throwable error) {
        if (error instanceof HaylenFailure failure) {
            return encodeFailure(failure.getMessage(), failure.code(), failure.data());
        }

        return encodeFailure(reason(error), "exception", Collections.singletonMap("type", error.getClass().getName()));
    }

    // The message of an error, or the name of its class when it has none, which the messages of the engine put after their own sentence.
    static String reason(Throwable error) {
        return error.getMessage() != null ? error.getMessage() : error.getClass().getSimpleName();
    }

    // Text crosses JNI as UTF-8 bytes, because the JNI string functions use a modified UTF-8 that breaks characters outside the Basic Multilingual Plane, such as emoji.
    static byte[] utf8(String text) {
        return text.getBytes(StandardCharsets.UTF_8);
    }

    private static final class Registration {
        final HaylenHandler handler;
        final HaylenHandlerOptions.Threading threading;

        Registration(HaylenHandler handler, HaylenHandlerOptions.Threading threading) {
            this.handler = handler;
            this.threading = threading;
        }
    }

    private static final class Listener {
        final String plugin;
        final HaylenListener listener;

        Listener(String plugin, HaylenListener listener) {
            this.plugin = plugin;
            this.listener = listener;
        }

        // Every listener reads its own object, so one listener that changes the fields changes nothing that another hears.
        void hear(String event, String payload) {
            try {
                listener.hear(new JSONObject(payload));
            } catch (Exception error) {
                Log.e("haylen", "The listener of the plugin \"" + plugin + "\" for the event \"" + event + "\" failed: " + reason(error), error);
            }
        }
    }

    private static final class KeptEvent {
        final String event;
        final byte[] name;
        final HaylenPayload payload;
        final boolean retain;
        final boolean batched;

        KeptEvent(String event, byte[] name, HaylenPayload payload, boolean retain, boolean batched) {
            this.event = event;
            this.name = name;
            this.payload = payload;
            this.retain = retain;
            this.batched = batched;
        }

        void send() {
            nativeEmit(name, payload.json, payload.buffers, retain, batched);
        }
    }

    // A call answers once: later answers, and answers after a cancel, are dropped. The views of its parameters belong to the call until its handler answers, even after a cancel, so a handler keeps one longer with `retain`.
    private static final class PendingReply implements HaylenReply {
        private final long call;
        private final String method;
        private final List<Runnable> cancelListeners = new ArrayList<>();
        private boolean settled;
        private boolean cancelled;
        final List<VarnDataView> views;

        PendingReply(long call, String method, List<VarnDataView> views) {
            this.call = call;
            this.method = method;
            this.views = views;
        }

        @Override
        public void success(Object value) {
            if (!settle()) {
                closeViews();
                return;
            }

            try {
                HaylenPayload payload = HaylenPayload.encode(value);
                nativeResolve(call, true, payload.json, payload.buffers);
            } catch (JSONException error) {
                nativeResolve(call, false, encodeFailure("The native handler for \"" + method + "\" returned a value that is not JSON: " + reason(error), null, null), HaylenPayload.NO_BUFFERS);
            }

            closeViews();
        }

        @Override
        public void failure(String message) {
            failure(message, null, null);
        }

        @Override
        public void failure(String message, String code, Object data) {
            if (settle()) {
                nativeResolve(call, false, encodeFailure(message, code, data), HaylenPayload.NO_BUFFERS);
            }

            closeViews();
        }

        @Override
        public void failure(Throwable error) {
            if (settle()) {
                nativeResolve(call, false, encodeFailure(error), HaylenPayload.NO_BUFFERS);
            }

            closeViews();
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

        void cancel() {
            List<Runnable> listeners;
            synchronized (this) {
                if (settled) {
                    return;
                }

                settled = true;
                cancelled = true;
                listeners = new ArrayList<>(cancelListeners);
                cancelListeners.clear();
            }

            for (Runnable listener : listeners) {
                mainThread.post(listener);
            }
        }

        void closeViews() {
            HaylenPayload.close(views);
        }

        private synchronized boolean settle() {
            if (settled) {
                return false;
            }

            settled = true;
            state().pending.remove(call);
            return true;
        }
    }

    private static native void nativeResolve(long call, boolean ok, byte[] json, Object[] buffers);

    private static native void nativeEmit(byte[] event, byte[] json, Object[] buffers, boolean retain, boolean batched);

    private static native long nativeAddListener(byte[] event);

    private static native void nativeRemoveListener(long listener);
}
