package dev.haylen;

import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.util.Log;
import androidx.activity.result.ActivityResultLauncher;
import androidx.activity.result.contract.ActivityResultContract;
import androidx.lifecycle.Lifecycle;
import androidx.savedstate.SavedStateRegistry;
import com.varn.VarnDataView;
import dev.haylen.plugin.HaylenConnection;
import dev.haylen.plugin.HaylenScreen;
import java.nio.charset.StandardCharsets;
import java.util.List;
import java.util.Map;
import java.util.concurrent.ConcurrentHashMap;

// The screens that plugins add and the screen that shows over the app, one at a time in the process. Every activity adds the launcher of each contract screen under the stable key `haylen.<id>.<screen>` before it starts, so a result that Android delivers to a new activity, after a recreation or the end of the process, finds its launcher. The activity keeps the screen that shows in its saved state, so when the process ended under it the next process reads it back, and its end reaches the next app as `screenRestored` with the state that the earlier app gave.
final class HaylenScreens {
    // A screen as its plugin added it: the launcher of an Activity Result contract that every activity adds, or an opener that shows the screen itself.
    abstract static class Registration {
        void attach(HaylenActivity activity, String key) {}

        abstract void open(Object params, HaylenRuntimeScreen screen) throws Exception;
    }

    // A `null` output, which the contracts of AndroidX give when the person backs out, ends the screen with the code `cancelled`.
    static final class ContractScreen<I, O> extends Registration {
        private final ActivityResultContract<I, O> contract;
        private final HaylenScreen.Input<I> input;
        private final HaylenScreen.Output<O> output;
        private ActivityResultLauncher<I> launcher;

        ContractScreen(ActivityResultContract<I, O> contract, HaylenScreen.Input<I> input, HaylenScreen.Output<O> output) {
            this.contract = contract;
            this.input = input;
            this.output = output;
        }

        @Override
        void attach(HaylenActivity activity, String key) {
            launcher = activity.getActivityResultRegistry().register(key, activity, contract, result -> deliver(key, result));
        }

        // The launcher starts the activity of the screen at once, through the activity of the app, which hands the request code to the screen that opens.
        @Override
        void open(Object params, HaylenRuntimeScreen screen) throws Exception {
            I value = input.create(params);
            State state = state();
            state.opening = screen;
            try {
                launcher.launch(value);
            } finally {
                state.opening = null;
            }
        }

        private void deliver(String key, O result) {
            HaylenRuntimeScreen screen = find(key);
            if (screen == null) {
                Log.i(TAG, "The screen \"" + key + "\" answered after it ended, so no app receives the answer.");
                return;
            }

            if (result == null) {
                screen.fail("The person closed the screen \"" + screen.name() + "\".", "cancelled", null);
                return;
            }

            try {
                screen.finish(output.convert(result));
            } catch (Exception error) {
                screen.fail(error);
            }
        }
    }

    static final class OpenerScreen extends Registration {
        private final HaylenScreen.Opener opener;

        OpenerScreen(HaylenScreen.Opener opener) {
            this.opener = opener;
        }

        @Override
        void open(Object params, HaylenRuntimeScreen screen) throws Exception {
            opener.open(params, screen);
        }
    }

    private static final String TAG = "haylen";
    // The key of the screen that shows in the saved state of the activity.
    private static final String SAVED_STATE_KEY = "haylen.screens";

    private static final Handler mainThread = new Handler(Looper.getMainLooper());

    // The screens of the process, which `HaylenProcess` keeps, with the screens that the plugins add.
    static final class State {
        private final Map<String, Registration> registrations = new ConcurrentHashMap<>();
        // The screen that this process opened, and the one that showed when the earlier process ended, until each ends.
        private HaylenRuntimeScreen showing;
        private HaylenRuntimeScreen restored;
        // The contract screen whose launcher starts its activity right now. Only the main thread reaches it.
        private HaylenRuntimeScreen opening;
    }

    private HaylenScreens() {}

    private static State state() {
        return HaylenProcess.get().screens();
    }

    static String key(String plugin, String name) {
        return "haylen." + plugin + "." + name;
    }

    // A later screen of the name replaces the earlier one, whose connection then removes nothing.
    static HaylenConnection add(String plugin, String name, Registration registration) {
        String key = key(plugin, name);
        state().registrations.put(key, registration);
        return new HaylenRuntimeConnection(() -> state().registrations.remove(key, registration));
    }

    // Called in `onCreate` of every activity, before it starts. A kept screen that this process still shows is the same screen, which only the activity outlived.
    static void activityCreated(HaylenActivity activity) {
        SavedStateRegistry saved = activity.getSavedStateRegistry();
        Bundle kept = saved.consumeRestoredStateForKey(SAVED_STATE_KEY);
        State state = state();
        synchronized (HaylenScreens.class) {
            if (kept != null && kept.containsKey("plugin") && state.showing == null && state.restored == null) {
                state.restored = new HaylenRuntimeScreen(kept.getLong("id"), kept.getString("plugin"), kept.getString("screen"), kept.getString("state"), kept.getBoolean("opaque"), true);
            }
        }

        saved.registerSavedStateProvider(SAVED_STATE_KEY, HaylenScreens::save);

        for (Map.Entry<String, Registration> entry : state.registrations.entrySet()) {
            entry.getValue().attach(activity, entry.getKey());
        }
    }

    // The screen of the plugin that showed when the earlier process ended, which the plugin ends when its answer arrives, or `null`.
    static synchronized HaylenRuntimeScreen restoredScreen(String plugin) {
        HaylenRuntimeScreen restored = state().restored;
        return restored != null && restored.plugin().equals(plugin) ? restored : null;
    }

    // Called from the frame thread of the engine once it covered the app, which shows the screen on the main thread. A screen that no plugin added fails with the code `noHandler`, and one that finds the activity away from the foreground with the code `notActive`.
    // The views of the parameters live until the opener returns, so a plugin keeps one longer with `retain`.
    static void open(long id, byte[] plugin, byte[] name, byte[] params, byte[][] buffers, long[] views, byte[] state, boolean opaque) {
        HaylenRuntimeScreen screen = new HaylenRuntimeScreen(id, text(plugin), text(name), text(state), opaque, false);
        List<VarnDataView> held = HaylenPayload.share(views);
        mainThread.post(() -> {
            try {
                show(screen, params, buffers, held);
            } finally {
                HaylenPayload.close(held);
            }
        });
    }

    private static void show(HaylenRuntimeScreen screen, byte[] params, byte[][] buffers, List<VarnDataView> views) {
        Registration registration = state().registrations.get(screen.key());
        if (registration == null) {
            screen.fail("Nothing opens the screen \"" + screen.name() + "\" of the plugin \"" + screen.plugin() + "\" on this platform. Check that \"plugins\" of \"haylen.json\" lists the plugin, that it supports this platform and that the name is right.", "noHandler", null);
            return;
        }

        HaylenActivity activity = HaylenBridge.activity();
        if (activity == null || !activity.getLifecycle().getCurrentState().isAtLeast(Lifecycle.State.RESUMED)) {
            screen.fail("The screen \"" + screen.name() + "\" cannot show while the app is away from the foreground.", "notActive", null);
            return;
        }

        synchronized (HaylenScreens.class) {
            state().showing = screen;
        }

        try {
            registration.open(HaylenPayload.decode(params, buffers, views), screen);
        } catch (Exception error) {
            screen.fail(error);
        }
    }

    // Called from the frame thread of the engine when the app gives a screen up. The plugin closes the UI that it shows itself when its cancel listeners run, and a screen without listeners ends with the code `cancelled` at once, which drops the answer that its launcher may still receive. A contract screen finishes the activity that its launcher started.
    static void cancel(long id) {
        mainThread.post(() -> {
            HaylenRuntimeScreen screen;
            synchronized (HaylenScreens.class) {
                HaylenRuntimeScreen showing = state().showing;
                screen = showing != null && showing.id() == id ? showing : null;
            }

            if (screen == null) {
                return;
            }

            boolean listens = screen.hasCancelListeners();
            screen.cancel();

            if (listens) {
                return;
            }

            HaylenActivity activity = HaylenBridge.activity();
            if (activity != null && screen.requestCode() >= 0) {
                activity.finishActivity(screen.requestCode());
            }

            screen.fail("The app gave the screen \"" + screen.name() + "\" up.", "cancelled", null);
        });
    }

    // Called by the activity on the main thread whenever it starts an activity for a result, which is how the launcher of a contract screen starts the activity of the screen.
    static void activityStarted(int requestCode) {
        HaylenRuntimeScreen opening = state().opening;
        if (opening != null) {
            opening.startedActivity(requestCode);
        }
    }

    static synchronized void ended(HaylenRuntimeScreen screen) {
        State state = state();
        if (state.showing == screen) {
            state.showing = null;
        }

        if (state.restored == screen) {
            state.restored = null;
        }
    }

    private static synchronized HaylenRuntimeScreen find(String key) {
        State state = state();
        if (state.showing != null && state.showing.key().equals(key)) {
            return state.showing;
        }

        return state.restored != null && state.restored.key().equals(key) ? state.restored : null;
    }

    private static synchronized Bundle save() {
        Bundle bundle = new Bundle();
        State state = state();
        HaylenRuntimeScreen screen = state.showing != null ? state.showing : state.restored;
        if (screen != null) {
            bundle.putLong("id", screen.id());
            bundle.putString("plugin", screen.plugin());
            bundle.putString("screen", screen.name());
            bundle.putString("state", screen.state());
            bundle.putBoolean("opaque", screen.isOpaque());
        }

        return bundle;
    }

    private static String text(byte[] bytes) {
        return new String(bytes, StandardCharsets.UTF_8);
    }
}
