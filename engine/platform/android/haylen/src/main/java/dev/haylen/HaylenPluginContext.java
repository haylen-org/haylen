package dev.haylen;

import android.app.Application;
import android.os.Handler;
import android.os.Looper;
import android.util.Log;
import android.view.Surface;
import androidx.activity.result.contract.ActivityResultContract;
import java.util.ArrayList;
import java.util.List;
import org.json.JSONObject;

// What a plugin reaches the app through, one per plugin. Methods and events take the id of the plugin in front of their names, as the Lua handle of the plugin expects.
public final class HaylenPluginContext {
    private static final Handler mainThread = new Handler(Looper.getMainLooper());

    private final String id;
    private final Application application;
    private final JSONObject parameters;
    private final HaylenOverlay overlay;
    private final HaylenRequirements requirements;
    private final List<String> methods = new ArrayList<>();
    private int covers;

    HaylenPluginContext(String id, Application application, JSONObject parameters) {
        this.id = id;
        this.application = application;
        this.parameters = parameters;
        overlay = new HaylenOverlay(id);
        requirements = new HaylenRequirements(application, "The plugin \"" + id + "\"");
    }

    public String id() {
        return id;
    }

    public Application application() {
        return application;
    }

    // The running activity, an `AppCompatActivity` and so a `ComponentActivity`, or `null` while there is none.
    public HaylenActivity activity() {
        return HaylenBridge.activity();
    }

    // The parameter values that `haylen.json` gives the plugin, over the defaults of its `plugin.json`.
    public JSONObject parameters() {
        return parameters;
    }

    // Answers `<id>.<method>` on the main thread.
    public void register(String method, HaylenBridge.MethodHandler handler) {
        register(method, handler, HaylenBridge.Threading.MAIN);
    }

    public void register(String method, HaylenBridge.MethodHandler handler, HaylenBridge.Threading threading) {
        String name = id + "." + method;
        HaylenBridge.register(name, handler, threading);
        synchronized (methods) {
            methods.add(name);
        }
    }

    // Opens the screen `<id>.<name>` through an Activity Result contract, whose launcher every activity registers under the key `haylen.<id>.<name>` before it starts, so a result that arrives after the end of the process reaches the next app as `screenRestored`. The input turns the parameters of the app into the input of the contract, and the output turns the output of the contract into the result of the screen, while a `null` output, as the contracts of AndroidX give when the person backs out, ends the screen with the code `cancelled`.
    public <I, O> void registerScreen(String name, ActivityResultContract<I, O> contract, HaylenScreen.Input<I> input, HaylenScreen.Output<O> output) {
        HaylenScreens.register(id, name, new HaylenScreens.ContractScreen<>(contract, input, output));
    }

    // Opens the screen `<id>.<name>` with the opener, which shows the screen itself, such as through the launcher of an SDK, and ends it through the `HaylenScreen` it receives.
    public void registerScreen(String name, HaylenScreen.Opener opener) {
        HaylenScreens.register(id, name, new HaylenScreens.OpenerScreen(opener));
    }

    // The screen of the plugin that showed when the process ended, which the plugin ends once its answer arrives, such as through the launcher of an SDK that the plugin registered itself, so the end reaches the next app as `screenRestored`. It is `null` without one, and the screens of contracts end on their own.
    public HaylenScreen restoredScreen() {
        return HaylenScreens.restoredScreen(id);
    }

    // Opens the video stream `name` of the plugin, which the app draws through `handle:videoStream(name)`, with a size, 0 by 0 until the first frame, and a format, or returns the stream that is open already. Throws an `IllegalArgumentException` for an empty name, a negative size or a stream that is open with another format.
    public HaylenVideoStream openVideoStream(String name, int width, int height, HaylenVideoStream.Format format) {
        return HaylenVideoStream.open(id, name, width, height, format);
    }

    // Opens the audio stream `name` of the plugin, which the app plays through `handle:audioStream(name)`, with its sample rate, its channels, its format and room for `capacity` frames, or returns the stream that is open already. Throws an `IllegalArgumentException` for an empty name, a rate, channel count or capacity below 1, or a stream that is open with another rate, channel count or format.
    public HaylenAudioStream openAudioStream(String name, int sampleRate, int channels, HaylenAudioStream.Format format, int capacity) {
        return HaylenAudioStream.open(id, name, sampleRate, channels, format, capacity);
    }

    // Sends `<id>.<event>` to the app.
    public void emit(String event, Object payload) {
        HaylenBridge.emit(id + "." + event, payload, false);
    }

    // Sends `<id>.<event>` retained, so it waits for the first listener of its name, such as the deep link that opened the app.
    public void emitRetained(String event, Object payload) {
        HaylenBridge.emit(id + "." + event, payload, true);
    }

    // Sends `<id>.<event>`, retained or not, and batched, so the events of the name that arrive in one frame reach the app as one list in order, such as the readings of a sensor.
    public void emit(String event, Object payload, boolean retain, boolean batched) {
        HaylenBridge.emit(id + "." + event, payload, retain, batched);
    }

    // Places native views over the app. It works on the main thread while an activity exists.
    public HaylenOverlay overlay() {
        return overlay;
    }

    // What the project of the app holds, which the plugin checks before it calls a system API that needs it, from any thread.
    public HaylenRequirements requirements() {
        return requirements;
    }

    // Tells the app that native UI of the plugin covers it, such as a full screen ad, which halts and mutes the app until the matching `uncoverApp`. Covers nest, and the ones still open when the activity is destroyed end with it.
    public synchronized void coverApp() {
        if (HaylenBridge.activity() == null) {
            Log.w("haylen", "The plugin \"" + id + "\" covered the app while no activity exists, which covers nothing.");
            return;
        }

        ++covers;
        nativeCoverApp();
    }

    public synchronized void uncoverApp() {
        if (covers == 0) {
            Log.e("haylen", "The plugin \"" + id + "\" uncovered the app without covering it first.");
            return;
        }

        --covers;
        nativeUncoverApp();
    }

    // Keeps the engine of the process running for the reason, such as `car`, until the hold is released, also while no activity shows the app, and starts the app without an activity when none runs, such as for a service that a car binds to. The app reads the reason of the hold that started it with `haylen.launchReason()`. A hold never keeps the process: the plugin keeps it the way Android offers, such as a bound or foreground service.
    public HaylenEngineHold holdEngine(String reason) {
        return HaylenEngine.hold(application, reason);
    }

    // Starts the task `name` that the system woke the app for in the background, such as the unique name of a work of WorkManager, with the seconds that the system gives it, and holds the engine for it, which starts the app without an activity when none runs, so the app runs `source/background.lua` where it has it and hears `backgroundTaskStarted`. The finish runs on the frame thread of the engine once the app finished the task or its seconds passed, with `false` for work that failed or ran too long, and tells the system, such as with the result of the `Worker`.
    public HaylenBackgroundTask startBackgroundTask(String name, double seconds, HaylenBackgroundTask.Finish finish) {
        return HaylenBackgroundTask.start(application, name, seconds, finish);
    }

    // Shows the app on the surface of the plugin as the display `<id>.<name>`, such as the surface of the `SurfaceCallback` of the Car App Library, with its size in pixels and the pixels in a point of the screen it lies on. The app lists it with `display.list()` and opens an output on it.
    public HaylenDisplay addDisplay(String name, String title, Surface surface, int width, int height, float density) {
        if (name == null || name.isEmpty()) {
            throw new IllegalArgumentException("A display of the plugin \"" + id + "\" needs a name.");
        }

        HaylenEngine.load(application);
        return new HaylenDisplay(id + "." + name, id, title, surface, width, height, density);
    }

    // Runs the task at once on the main thread, and posts it there from any other thread.
    public void runOnMainThread(Runnable task) {
        if (Looper.myLooper() == Looper.getMainLooper()) {
            task.run();
        } else {
            mainThread.post(task);
        }
    }

    synchronized void endCovers() {
        for (; covers > 0; --covers) {
            nativeUncoverApp();
        }
    }

    // A plugin that failed to load answers nothing, so the methods and the screens it registered before failing go away with it.
    void unregisterAll() {
        HaylenScreens.unregister(id);
        synchronized (methods) {
            for (String name : methods) {
                HaylenBridge.unregister(name);
            }

            methods.clear();
        }
    }

    private static native void nativeCoverApp();

    private static native void nativeUncoverApp();
}
