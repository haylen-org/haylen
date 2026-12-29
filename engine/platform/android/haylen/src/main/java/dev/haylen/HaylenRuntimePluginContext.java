package dev.haylen;

import android.app.Application;
import android.content.Intent;
import android.os.Handler;
import android.os.Looper;
import android.util.Log;
import android.view.Surface;
import androidx.activity.result.contract.ActivityResultContract;
import androidx.appcompat.app.AppCompatActivity;
import dev.haylen.plugin.HaylenAudioStream;
import dev.haylen.plugin.HaylenBackgroundTask;
import dev.haylen.plugin.HaylenConnection;
import dev.haylen.plugin.HaylenCover;
import dev.haylen.plugin.HaylenDisplay;
import dev.haylen.plugin.HaylenEmitOptions;
import dev.haylen.plugin.HaylenEngineHold;
import dev.haylen.plugin.HaylenHandler;
import dev.haylen.plugin.HaylenHandlerOptions;
import dev.haylen.plugin.HaylenListener;
import dev.haylen.plugin.HaylenOverlay;
import dev.haylen.plugin.HaylenPluginContext;
import dev.haylen.plugin.HaylenRequirements;
import dev.haylen.plugin.HaylenScreen;
import dev.haylen.plugin.HaylenVideoStream;
import dev.haylen.plugin.HaylenViews;
import java.util.ArrayList;
import java.util.List;
import java.util.Set;
import java.util.concurrent.ConcurrentHashMap;
import org.json.JSONObject;

// The context of one plugin, which keeps the connections of what the plugin added, so a plugin whose start fails leaves nothing behind.
final class HaylenRuntimePluginContext implements HaylenPluginContext {
    // The activity that receives the links and the notification taps of the app, which the `haylen-links` library declares.
    private static final String LINK_ACTIVITY = "dev.haylen.HaylenLinkActivity";

    private static final Handler mainThread = new Handler(Looper.getMainLooper());

    private final String id;
    private final Application application;
    private final JSONObject parameters;
    private final HaylenRuntimeOverlay overlay;
    private final HaylenRuntimeViews views;
    private final HaylenRuntimeRequirements requirements;
    private final List<HaylenConnection> connections = new ArrayList<>();

    // The names of the displays that the plugin added and did not remove.
    private final Set<String> displays = ConcurrentHashMap.newKeySet();

    // The covers that last now, and the number of the activity that they cover.
    private int covers;
    private int coverRound;

    HaylenRuntimePluginContext(String id, Application application, JSONObject parameters) {
        this.id = id;
        this.application = application;
        this.parameters = parameters;
        overlay = new HaylenRuntimeOverlay(id);
        views = new HaylenRuntimeViews(id);
        requirements = new HaylenRuntimeRequirements(application, "The plugin \"" + id + "\"");
    }

    @Override
    public String id() {
        return id;
    }

    @Override
    public Application application() {
        return application;
    }

    @Override
    public AppCompatActivity activity() {
        return HaylenBridge.activity();
    }

    @Override
    public JSONObject parameters() {
        return parameters;
    }

    @Override
    public HaylenConnection addHandler(String method, HaylenHandler handler) {
        return addHandler(method, HaylenHandlerOptions.MAIN, handler);
    }

    @Override
    public HaylenConnection addHandler(String method, HaylenHandlerOptions options, HaylenHandler handler) {
        return keep(HaylenBridge.addHandler(id + "." + method, options, handler));
    }

    @Override
    public HaylenConnection addScreen(String name, HaylenScreen.Opener opener) {
        return keep(HaylenScreens.add(id, name, new HaylenScreens.OpenerScreen(opener)));
    }

    @Override
    public <I, O> HaylenConnection addScreen(String name, ActivityResultContract<I, O> contract, HaylenScreen.Input<I> input, HaylenScreen.Output<O> output) {
        return keep(HaylenScreens.add(id, name, new HaylenScreens.ContractScreen<>(contract, input, output)));
    }

    @Override
    public HaylenScreen restoredScreen() {
        return HaylenScreens.restoredScreen(id);
    }

    @Override
    public HaylenVideoStream openVideoStream(String name, HaylenVideoStream.Options options) {
        return HaylenRuntimeVideoStream.open(id, name, options);
    }

    @Override
    public HaylenAudioStream openAudioStream(String name, HaylenAudioStream.Options options) {
        return HaylenRuntimeAudioStream.open(id, name, options);
    }

    @Override
    public HaylenConnection on(String event, HaylenListener listener) {
        return keep(HaylenBridge.listen(id, event, listener));
    }

    @Override
    public void emit(String event, Object payload) {
        emit(event, payload, HaylenEmitOptions.NONE);
    }

    @Override
    public void emit(String event, Object payload, HaylenEmitOptions options) {
        HaylenBridge.emit(id + "." + event, payload, options);
    }

    @Override
    public HaylenOverlay overlay() {
        return overlay;
    }

    @Override
    public HaylenViews views() {
        return views;
    }

    @Override
    public HaylenRequirements requirements() {
        return requirements;
    }

    @Override
    public synchronized HaylenCover coverApp() {
        if (HaylenBridge.activity() == null) {
            Log.w("haylen", "The plugin \"" + id + "\" covered the app while no activity exists, which covers nothing.");
            return new HaylenRuntimeCover(null);
        }

        ++covers;
        nativeCoverApp();
        int round = coverRound;
        return new HaylenRuntimeCover(() -> endCover(round));
    }

    @Override
    public HaylenEngineHold holdEngine(String reason) {
        return HaylenEngine.hold(application, reason);
    }

    @Override
    public HaylenBackgroundTask startBackgroundTask(String name, double seconds, HaylenBackgroundTask.Finish finish) {
        return HaylenRuntimeBackgroundTask.start(application, name, seconds, finish);
    }

    @Override
    public HaylenDisplay addDisplay(String name, String title, Surface surface, int width, int height, float density) {
        if (name == null || name.isEmpty()) {
            throw new IllegalArgumentException("A display of the plugin \"" + id + "\" needs a name.");
        }

        HaylenEngine.load(application);
        if (!displays.add(name)) {
            throw new IllegalArgumentException("The display \"" + id + "." + name + "\" exists already. Remove it before adding it again.");
        }

        return new HaylenRuntimeDisplay(id + "." + name, id, title, surface, width, height, density, () -> displays.remove(name));
    }

    @Override
    public Intent linkIntent() {
        return new Intent().setClassName(application, LINK_ACTIVITY);
    }

    @Override
    public void runOnMainThread(Runnable task) {
        if (Looper.myLooper() == Looper.getMainLooper()) {
            task.run();
        } else {
            mainThread.post(task);
        }
    }

    // A cover of an activity that is gone ended with it, so its release ends no cover of the next one.
    private synchronized void endCover(int round) {
        if (round == coverRound) {
            --covers;
            nativeUncoverApp();
        }
    }

    synchronized void endCovers() {
        ++coverRound;
        for (; covers > 0; --covers) {
            nativeUncoverApp();
        }
    }

    // A plugin that failed to start answers nothing, so the handlers and the screens it added before failing go away with it.
    void disconnectAll() {
        List<HaylenConnection> added;
        synchronized (connections) {
            added = new ArrayList<>(connections);
            connections.clear();
        }

        for (HaylenConnection connection : added) {
            connection.disconnect();
        }
    }

    private HaylenConnection keep(HaylenConnection connection) {
        synchronized (connections) {
            connections.add(connection);
        }

        return connection;
    }

    private static native void nativeCoverApp();

    private static native void nativeUncoverApp();
}
