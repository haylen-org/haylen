package dev.haylen;

import android.app.Application;
import android.content.Intent;
import android.content.res.Configuration;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.util.Log;
import androidx.annotation.NonNull;
import androidx.lifecycle.DefaultLifecycleObserver;
import androidx.lifecycle.LifecycleOwner;
import dev.haylen.plugin.HaylenPlugin;
import java.io.ByteArrayOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.Collections;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Map;
import java.util.function.Consumer;
import org.json.JSONArray;
import org.json.JSONException;
import org.json.JSONObject;

// The native parts of the plugins of the app, in load order. The class `HaylenPluginProvider`, which the manifest that the tooling generates declares for an app whose plugins have native parts, starts them when the process starts, `HaylenActivity` forwards its creation, its destruction and its other events to them while the AndroidX lifecycle of the activity forwards its start, resume, pause and stop, and the engine reads their ids and hands them its errors.
final class HaylenPlugins {
    private static final String TAG = "haylen";
    // The file of the APK assets that the tooling writes when it prepares an app, with the plugins of `haylen.json` that run a native part on Android in load order, their versions, their parameter values and the class of each native part.
    private static final String PLUGINS_FILE = "haylen-plugins.json";

    private static final Handler mainThread = new Handler(Looper.getMainLooper());
    // The plugins of the process, which `HaylenProcess` keeps: the plugins that loaded, whether the provider loaded them and whether an activity checked that it did.
    static final class State {
        private List<Loaded> loaded = Collections.emptyList();
        private boolean started;
        private boolean checked;
    }

    private HaylenPlugins() {}

    private static State state() {
        return HaylenProcess.get().plugins();
    }

    // Creates the class of every plugin of `haylen-plugins.json` and starts it in its load order, where every plugin follows the plugins it depends on. A class that cannot be created, or a start that fails, is logged and leaves its plugin out with what it added, so the app runs without its native part.
    static void load(Application application) {
        List<Loaded> all = new ArrayList<>();
        for (Map.Entry<String, JSONObject> declared : readDeclared(application).entrySet()) {
            String id = declared.getKey();
            JSONObject entry = declared.getValue();
            String className = entry.optString("class");
            if (className.isEmpty()) {
                continue;
            }

            HaylenPlugin plugin = create(application, id, className);
            if (plugin == null) {
                continue;
            }

            JSONObject parameters = entry.optJSONObject("parameters");
            HaylenRuntimePluginContext context = new HaylenRuntimePluginContext(id, application, parameters != null ? parameters : new JSONObject());
            try {
                plugin.start(context);
            } catch (Exception error) {
                Log.e(TAG, "The plugin \"" + id + "\" failed to start, so the app runs without its native part.", error);
                context.disconnectAll();
                continue;
            }

            Log.i(TAG, "Started the plugin \"" + id + "\" " + entry.optString("version") + ".");
            all.add(new Loaded(plugin, context));
        }

        State state = state();
        state.loaded = Collections.unmodifiableList(all);
        state.started = true;
    }

    // Called on the main thread when an activity is created. A manifest without the provider, which only an app that was not prepared by the tooling has, leaves the plugins of `haylen-plugins.json` without their start, which the log tells once.
    static void checkLoaded(Application application) {
        State state = state();
        if (state.started || state.checked) {
            return;
        }

        state.checked = true;
        List<String> ids = new ArrayList<>();
        for (Map.Entry<String, JSONObject> declared : readDeclared(application).entrySet()) {
            if (!declared.getValue().optString("class").isEmpty()) {
                ids.add(declared.getKey());
            }
        }

        if (!ids.isEmpty()) {
            Log.e(TAG, "The app has the plugins \"" + String.join("\", \"", ids) + "\" with native parts, but \"dev.haylen.HaylenPluginProvider\" never ran, so the app runs without their native parts. Prepare the app again with \"haylen app prepare\", whose manifest declares the provider.");
        }
    }

    // Called from `JNI_OnLoad` of the native library, which reports the plugins to the engine.
    static byte[] ids() {
        JSONArray ids = new JSONArray();
        for (Loaded entry : state().loaded) {
            ids.put(entry.context.id());
        }

        return ids.toString().getBytes(StandardCharsets.UTF_8);
    }

    // Called from the frame thread of the engine with the JSON report of every error that stops the app.
    static void reportError(byte[] json) {
        String text = new String(json, StandardCharsets.UTF_8);
        mainThread.post(() -> {
            JSONObject error;
            try {
                error = new JSONObject(text);
            } catch (JSONException failure) {
                Log.e(TAG, "The engine reported an error that is not a JSON object.", failure);
                return;
            }

            notifyPlugins("onAppError", plugin -> plugin.onAppError(error));
        });
    }

    // From here on the lifecycle of the activity hands the plugins its start, resume, pause and stop.
    static void activityCreated(HaylenActivity activity, Bundle savedInstanceState) {
        notifyPlugins("onActivityCreated", plugin -> plugin.onActivityCreated(activity, savedInstanceState));
        activity.getLifecycle().addObserver(new ActivityLifecycle(activity));
    }

    // The covers that plugins left open end with the activity, so the next app starts uncovered.
    static void activityDestroyed(HaylenActivity activity) {
        notifyPlugins("onActivityDestroyed", plugin -> plugin.onActivityDestroyed(activity));

        for (Loaded entry : state().loaded) {
            entry.context.endCovers();
        }
    }

    static void newIntent(Intent intent) {
        notifyPlugins("onNewIntent", plugin -> plugin.onNewIntent(intent));
    }

    static void configurationChanged(Configuration configuration) {
        notifyPlugins("onConfigurationChanged", plugin -> plugin.onConfigurationChanged(configuration));
    }

    static void windowFocusChanged(boolean hasFocus) {
        notifyPlugins("onWindowFocusChanged", plugin -> plugin.onWindowFocusChanged(hasFocus));
    }

    static void trimMemory(int level) {
        notifyPlugins("onTrimMemory", plugin -> plugin.onTrimMemory(level));
    }

    // Hands an event to every plugin in load order. A plugin that fails is logged, and the plugins after it still hear the event, so a plugin never takes the app down.
    private static void notifyPlugins(String event, Consumer<HaylenPlugin> call) {
        for (Loaded entry : state().loaded) {
            try {
                call.accept(entry.plugin);
            } catch (RuntimeException error) {
                Log.e(TAG, "The plugin \"" + entry.context.id() + "\" failed in \"" + event + "\".", error);
            }
        }
    }

    // The plugins of `haylen-plugins.json` by id, in load order.
    private static Map<String, JSONObject> readDeclared(Application application) {
        Map<String, JSONObject> declared = new LinkedHashMap<>();
        try (InputStream input = application.getAssets().open(PLUGINS_FILE)) {
            ByteArrayOutputStream text = new ByteArrayOutputStream();
            byte[] buffer = new byte[8192];
            for (int read; (read = input.read(buffer)) > 0; ) {
                text.write(buffer, 0, read);
            }

            JSONArray plugins = new JSONObject(new String(text.toByteArray(), StandardCharsets.UTF_8)).getJSONArray("plugins");
            for (int index = 0; index < plugins.length(); ++index) {
                JSONObject entry = plugins.getJSONObject(index);
                declared.put(entry.getString("id"), entry);
            }
        } catch (IOException | JSONException error) {
            Log.w(TAG, "The assets of the app have no readable \"" + PLUGINS_FILE + "\", which the tooling writes when it prepares the app: " + HaylenBridge.reason(error));
        }

        return declared;
    }

    private static HaylenPlugin create(Application application, String id, String className) {
        try {
            Class<?> type = Class.forName(className, true, application.getClassLoader());
            if (!HaylenPlugin.class.isAssignableFrom(type)) {
                Log.e(TAG, "The plugin \"" + id + "\" names the class \"" + className + "\", which does not extend \"dev.haylen.plugin.HaylenPlugin\", so the app runs without its native part.");
                return null;
            }

            return type.asSubclass(HaylenPlugin.class).getDeclaredConstructor().newInstance();
        } catch (ReflectiveOperationException | LinkageError error) {
            Log.e(TAG, "The plugin \"" + id + "\" names the class \"" + className + "\", which cannot be found or created with a public constructor without parameters, so the app runs without its native part.", error);
            return null;
        }
    }

    private static final class ActivityLifecycle implements DefaultLifecycleObserver {
        private final HaylenActivity activity;

        ActivityLifecycle(HaylenActivity activity) {
            this.activity = activity;
        }

        @Override
        public void onStart(@NonNull LifecycleOwner owner) {
            notifyPlugins("onActivityStarted", plugin -> plugin.onActivityStarted(activity));
        }

        @Override
        public void onResume(@NonNull LifecycleOwner owner) {
            notifyPlugins("onActivityResumed", plugin -> plugin.onActivityResumed(activity));
        }

        @Override
        public void onPause(@NonNull LifecycleOwner owner) {
            notifyPlugins("onActivityPaused", plugin -> plugin.onActivityPaused(activity));
        }

        @Override
        public void onStop(@NonNull LifecycleOwner owner) {
            notifyPlugins("onActivityStopped", plugin -> plugin.onActivityStopped(activity));
        }
    }

    private static final class Loaded {
        final HaylenPlugin plugin;
        final HaylenRuntimePluginContext context;

        Loaded(HaylenPlugin plugin, HaylenRuntimePluginContext context) {
            this.plugin = plugin;
            this.context = context;
        }
    }
}
