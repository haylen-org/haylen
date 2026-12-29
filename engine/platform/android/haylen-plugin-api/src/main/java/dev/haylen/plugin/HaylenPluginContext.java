package dev.haylen.plugin;

import android.app.Application;
import android.content.Intent;
import android.view.Surface;
import androidx.activity.result.contract.ActivityResultContract;
import androidx.appcompat.app.AppCompatActivity;
import org.json.JSONObject;

// What the runtime gives the native part of a plugin, once per plugin: its id, its parameters from `haylen.json` with the defaults of `plugin.json`, its overlay, the requirements it checks in the project of the app and the running activity. Methods, events, screens, streams and displays take the id of the plugin in front of their names, so `addHandler("show", ...)` answers `<id>.show`. Adding handlers and screens, emitting, covering, checking requirements and opening streams work from any thread, while the activity and the overlay belong to the main thread. A stream opens once the native library of the app loaded, which the first activity or the first hold of the engine does, so a plugin opens its streams when the app asks for them and not in its start, where both functions throw an `IllegalStateException`.
public interface HaylenPluginContext {
    String id();

    Application application();

    // The running activity, an `AppCompatActivity` and so a `FragmentActivity` and a `ComponentActivity`, or `null` while there is none.
    AppCompatActivity activity();

    // The parameter values that `haylen.json` gives the plugin, over the defaults of its `plugin.json`.
    JSONObject parameters();

    // Answers `<id>.<method>` with the handler on the main thread, until the connection ends or a later handler of the method replaces it.
    HaylenConnection addHandler(String method, HaylenHandler handler);

    // Answers `<id>.<method>` with the handler on the thread that the options name.
    HaylenConnection addHandler(String method, HaylenHandlerOptions options, HaylenHandler handler);

    // Opens the screen `<id>.<name>` with the opener, which shows the screen itself, such as through the launcher of an SDK, and ends it through the `HaylenScreen` it receives, until the connection ends or a later screen of the name replaces it.
    HaylenConnection addScreen(String name, HaylenScreen.Opener opener);

    // Opens the screen `<id>.<name>` through an Activity Result contract, whose launcher every activity adds under the key `haylen.<id>.<name>` before it starts, so a result that arrives after the end of the process reaches the next app as `screenRestored`. The input turns the parameters of the app into the input of the contract, and the output turns the output of the contract into the result of the screen, while a `null` output, as the contracts of AndroidX give when the person backs out, ends the screen with the code `cancelled`.
    <I, O> HaylenConnection addScreen(String name, ActivityResultContract<I, O> contract, HaylenScreen.Input<I> input, HaylenScreen.Output<O> output);

    // The screen of the plugin that showed when the process ended, which the plugin ends once its answer arrives, such as through the launcher of an SDK that the plugin added itself, so the end reaches the next app as `screenRestored`. It is `null` without one, and the screens of contracts end on their own.
    HaylenScreen restoredScreen();

    // Opens the video stream `name` of the plugin, which the app draws through `handle:videoStream(name)`, or returns the stream that is open already. Throws an `IllegalArgumentException` for an empty name, a negative size or a stream that is open with another format.
    HaylenVideoStream openVideoStream(String name, HaylenVideoStream.Options options);

    // Opens the audio stream `name` of the plugin, which the app plays through `handle:audioStream(name)`, or returns the stream that is open already. Throws an `IllegalArgumentException` for an empty name, a rate, channel count or capacity below 1, or a stream that is open with another rate, channel count or format.
    HaylenAudioStream openAudioStream(String name, HaylenAudioStream.Options options);

    // Hears the event of the engine with the name it has in Lua, such as `appErrorRaised`, without the id of the plugin in front, on the main thread with the fields of the event as one object, until the connection ends. Throws an `IllegalArgumentException` for an empty name.
    HaylenConnection on(String event, HaylenListener listener);

    // Sends the event `<id>.<event>` to the app. A payload carries `byte[]` and `ByteBuffer` values as bytes and `VarnDataView` values as data views, and a payload that is not JSON is logged and dropped. An event sent while no app runs waits for the next app.
    void emit(String event, Object payload);

    // Sends the event `<id>.<event>` to the app as the options say.
    void emit(String event, Object payload, HaylenEmitOptions options);

    // Places native views over the app. It works on the main thread while an activity exists.
    HaylenOverlay overlay();

    // The native views of the plugin, which the `nativeView` nodes of the GUIs show.
    HaylenViews views();

    // What the project of the app holds, which the plugin checks before it calls a system API that needs it.
    HaylenRequirements requirements();

    // Covers the app for native UI of the plugin that shows over it, such as a full screen ad, which halts and mutes the app until every cover ended. The cover ends with its `release` and when the activity is destroyed, and a cover made while no activity exists covers nothing.
    HaylenCover coverApp();

    // Keeps the engine of the process running for the reason, such as `car`, until the hold is released, also while no activity shows the app, and starts the app without an activity when none runs, such as for a service that a car binds to. A hold that a plugin makes in its start begins once every plugin started. The app reads the reason of the hold that started it with `haylen.launchReason()`. A hold never keeps the process: the plugin keeps it the way Android offers, such as a bound or foreground service. Throws an `IllegalArgumentException` for an empty reason.
    HaylenEngineHold holdEngine(String reason);

    // Starts the task `name` that the system woke the app for in the background, such as the unique name of a work of WorkManager, with the seconds that the system gives it, and holds the engine for it, which starts the app without an activity when none runs, so the app runs `source/background.lua` where it has it and hears `backgroundTaskStarted`. The finish runs on the frame thread of the engine once the app finished the task or its seconds passed, with `false` for work that failed or ran too long, and tells the system, such as with the result of the `Worker`.
    HaylenBackgroundTask startBackgroundTask(String name, double seconds, HaylenBackgroundTask.Finish finish);

    // Shows the app on the surface of the plugin as the display `<id>.<name>`, such as the surface of the `SurfaceCallback` of the Car App Library, with its size in pixels and the pixels in a point of the screen it lies on. The app lists it with `display.list()` and opens an output on it. Throws an `IllegalArgumentException` for an empty name or the name of a display that the plugin did not remove yet.
    HaylenDisplay addDisplay(String name, String title, Surface surface, int width, int height, float density);

    // An intent that opens the app through its link activity, which hands it to the running app or starts the app with it, such as the tap of a notification. The plugin sets the action, the data and the extras that tell it what the intent opens, and its module depends on `dev.haylen:haylen-links`, whose manifest declares the activity.
    Intent linkIntent();

    // Runs the task at once on the main thread, and posts it there from any other thread.
    void runOnMainThread(Runnable task);
}
