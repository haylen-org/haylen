package dev.haylen;

import android.os.Handler;
import android.os.Looper;
import android.util.Log;
import com.varn.VarnDataView;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.Collections;
import java.util.List;
import java.util.Map;
import java.util.concurrent.ConcurrentHashMap;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;
import org.json.JSONException;
import org.json.JSONObject;

// Native side of the platform bridge on Android. Handlers run on the main thread or on the shared background thread and may reply later from any thread. A handler that throws fails its call instead of crashing the app. Parameters, results and events carry bytes as `byte[]` and `ByteBuffer` values, which cross as byte buffers instead of text.
public final class HaylenBridge {
    // The thread a handler runs on. The `MAIN` handlers run on the main thread also while no activity runs, such as for an app that a plugin holds without a window, and a handler that needs the activity reads `activity()`. The `BACKGROUND` handlers share one background thread, so work that does not touch the UI, such as disk or database access, never holds up the main thread.
    public enum Threading {
        MAIN,
        BACKGROUND
    }

    public interface Reply {
        // Answers with `null`, a string, a number, a boolean, a `JSONObject`, a `JSONArray`, a map, a collection or an array, with `byte[]` and `ByteBuffer` values anywhere inside.
        void success(Object value);

        void failure(String message);

        // Fails the call with a code that tells failures apart and data for the app, both optional.
        void failure(String message, String code, Object data);

        // Fails the call with a thrown error: a `Failure` keeps its code and data, and any other error fails with the code `exception`.
        void failure(Throwable error);

        boolean isCancelled();

        // Runs the listener on the main thread once the app cancels the call or its timeout passes, at once when that already happened.
        void onCancel(Runnable listener);
    }

    public interface MethodHandler {
        void handle(Object params, Reply reply) throws Exception;
    }

    // Thrown by a handler to fail its call with a code and data.
    public static final class Failure extends Exception {
        private static final long serialVersionUID = 1L;
        private final String code;
        private final transient Object data;

        public Failure(String message, String code, Object data) {
            super(message);
            this.code = code;
            this.data = data;
        }

        public String code() {
            return code;
        }

        public Object data() {
            return data;
        }
    }

    // Events that Java sends before the native library loads wait here, up to this many of each name, and the engine keeps those that come later while no app runs.
    private static final int KEPT_EVENTS_PER_NAME = 32;

    private static final Handler mainThread = new Handler(Looper.getMainLooper());

    // The bridge of the process, which `HaylenProcess` keeps: the handlers that the app and its plugins register before the native library loads, the calls that wait for their replies, the background thread of the handlers, the events that wait for the native library and the running activity.
    static final class State {
        private final Map<String, Registration> handlers = new ConcurrentHashMap<>();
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

    public static void register(String method, MethodHandler handler) {
        register(method, handler, Threading.MAIN);
    }

    public static void register(String method, MethodHandler handler, Threading threading) {
        state().handlers.put(method, new Registration(handler, threading));
    }

    public static void unregister(String method) {
        state().handlers.remove(method);
    }

    // Sends an event to the app, which receives it through `haylen.platform.on`.
    public static void emit(String event, Object payload) {
        emit(event, payload, false, false);
    }

    public static void emit(String event, Object payload, boolean retain) {
        emit(event, payload, retain, false);
    }

    // Sends an event to the app. A retained event that arrives while nothing listens waits for the first listener. The batched events of a name that arrive in one frame reach the app once, as one list in order, which suits sensors and progress. An event sent while no app runs, such as before the first activity loads the native library or while the app restarts, waits for the next app. A payload that is not JSON is logged and dropped.
    public static void emit(String event, Object payload, boolean retain, boolean batched) {
        HaylenPayload encoded;
        try {
            encoded = HaylenPayload.encode(payload);
        } catch (JSONException error) {
            Log.e("haylen", "The event \"" + event + "\" carried a payload that is not JSON and was dropped: " + reason(error));
            return;
        }

        KeptEvent kept = new KeptEvent(event, utf8(event), encoded, retain, batched);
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
    public static HaylenActivity activity() {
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

    // Called by the native library once it loaded, which keeps the events that come while no app runs from then on, so the events kept here reach it first, in order.
    static void attachNative() {
        State state = state();
        synchronized (state.keptEvents) {
            state.nativeAttached = true;
            for (KeptEvent kept : state.keptEvents) {
                kept.send();
            }

            state.keptEvents.clear();
        }
    }

    // Called from the native frame thread for every call that no C++ handler answers, with the byte buffers of its parameters and the handles of its views, to which it takes references of its own before it returns. The parameters are parsed on the thread of the handler, so the frame thread only hands the call over.
    static void dispatch(long call, byte[] methodBytes, byte[] paramsBytes, byte[][] buffers, long[] views) {
        String method = new String(methodBytes, StandardCharsets.UTF_8);
        PendingReply reply = new PendingReply(call, HaylenPayload.share(views));
        Registration registration = state().handlers.get(method);
        if (registration == null) {
            reply.failure("No native handler is registered for \"" + method + "\".", "noHandler", null);
            return;
        }

        state().pending.put(call, reply);
        Runnable run = () -> handle(method, registration, paramsBytes, buffers, reply);
        if (registration.threading == Threading.BACKGROUND) {
            state().background.execute(run);
        } else {
            mainThread.post(run);
        }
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

            return utf8(failure.toString());
        } catch (JSONException error) {
            return utf8(JSONObject.quote(text));
        }
    }

    // A `Failure` keeps its code and data, and any other error fails with the code `exception` and the class of the error in `data.type`.
    static byte[] encodeFailure(Throwable error) {
        if (error instanceof Failure) {
            Failure failure = (Failure) error;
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
        final MethodHandler handler;
        final Threading threading;

        Registration(MethodHandler handler, Threading threading) {
            this.handler = handler;
            this.threading = threading;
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
    private static final class PendingReply implements Reply {
        private final long call;
        private final List<Runnable> cancelListeners = new ArrayList<>();
        private boolean settled;
        private boolean cancelled;
        final List<VarnDataView> views;

        PendingReply(long call, List<VarnDataView> views) {
            this.call = call;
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
                nativeResolve(call, false, encodeFailure("The native handler returned a value that is not JSON: " + reason(error), null, null), HaylenPayload.NO_BUFFERS);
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
}
