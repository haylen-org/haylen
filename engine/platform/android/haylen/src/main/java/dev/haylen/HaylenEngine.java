package dev.haylen;

import android.content.Context;
import android.content.pm.ApplicationInfo;
import android.content.pm.PackageManager;
import android.os.Bundle;
import dev.haylen.plugin.HaylenEngineHold;
import java.nio.charset.StandardCharsets;

// The engine of the process: it loads the native library of the app, which the meta-data `dev.haylen.library` of the application names, hands it the context of the process and starts following the state of the system, before the first activity or the first hold of a plugin starts the app.
final class HaylenEngine {
    private static final String LIBRARY_META_DATA = "dev.haylen.library";

    // The engine of the process, which `HaylenProcess` keeps: the context of the application once the library loaded, and the state of the system that it follows.
    static final class State {
        private volatile Context application;
        private HaylenSystemState systemState;
    }

    private HaylenEngine() {}

    // Loads the library once, from any thread, so the app can start without an activity, such as for a service that a car binds to.
    static synchronized void load(Context context) {
        State state = state();
        if (state.application != null) {
            return;
        }

        Context loading = context.getApplicationContext();
        System.loadLibrary(libraryName(loading));
        nativeContext(loading.getAssets(), loading.getFilesDir().getAbsolutePath().getBytes(StandardCharsets.UTF_8));
        state.systemState = new HaylenSystemState(loading);
        state.systemState.register();
        state.application = loading;
    }

    // Reports the displays again once an activity comes or goes or its configuration changes, so the engine knows which display shows the window.
    static synchronized void reportDisplays() {
        state().systemState.reportDisplays();
    }

    // The context of the application, which the engine reads what the device and the app are through, with or without an activity, once the library loaded.
    static Context context() {
        return state().application;
    }

    // Keeps the engine of the process running for the reason, also without an activity, until the hold is released. A hold that a plugin makes in its start begins once every plugin started, since the library asks for the plugins of the app as it loads and the app calls them from its first frame.
    static HaylenEngineHold hold(Context context, String reason) {
        if (reason == null || reason.isEmpty()) {
            throw new IllegalArgumentException("A hold of the engine needs a reason, the word that tells the app why it runs, such as \"car\".");
        }

        HaylenRuntimeEngineHold hold = new HaylenRuntimeEngineHold();
        HaylenPlugins.runOnceStarted(() -> hold.begin(context, reason));
        return hold;
    }

    private static State state() {
        return HaylenProcess.get().engine();
    }

    private static String libraryName(Context application) {
        try {
            ApplicationInfo info = application.getPackageManager().getApplicationInfo(application.getPackageName(), PackageManager.GET_META_DATA);
            Bundle metaData = info.metaData;
            String name = metaData == null ? null : metaData.getString(LIBRARY_META_DATA);
            if (name == null) {
                throw new IllegalStateException("The manifest of the app lacks the meta-data \"" + LIBRARY_META_DATA + "\" of the application, which names the native library of the app. Prepare the app again with \"haylen app prepare\".");
            }

            return name;
        } catch (PackageManager.NameNotFoundException exception) {
            throw new IllegalStateException(exception);
        }
    }

    private static native void nativeContext(Object assets, byte[] filesFolder);
}
