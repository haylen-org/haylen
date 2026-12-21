package dev.haylen;

import android.Manifest;
import android.app.Activity;
import android.app.ActivityManager;
import android.app.UiModeManager;
import android.content.ClipData;
import android.content.ClipboardManager;
import android.content.Context;
import android.content.Intent;
import android.content.IntentSender;
import android.content.pm.ActivityInfo;
import android.content.pm.ApplicationInfo;
import android.content.pm.PackageManager;
import android.content.res.Configuration;
import android.graphics.PixelFormat;
import android.graphics.Rect;
import android.hardware.input.InputManager;
import android.os.Build;
import android.os.Bundle;
import android.os.CombinedVibration;
import android.os.VibrationEffect;
import android.os.Vibrator;
import android.os.VibratorManager;
import android.util.DisplayMetrics;
import android.util.Log;
import android.view.InputDevice;
import android.view.KeyEvent;
import android.view.MotionEvent;
import android.view.View;
import android.view.Window;
import android.view.WindowManager;
import android.widget.FrameLayout;
import androidx.activity.BackEventCompat;
import androidx.activity.EdgeToEdge;
import androidx.activity.OnBackPressedCallback;
import androidx.core.graphics.Insets;
import androidx.core.view.DisplayCutoutCompat;
import androidx.core.view.ViewCompat;
import androidx.core.view.WindowCompat;
import androidx.core.view.WindowInsetsCompat;
import androidx.core.view.WindowInsetsControllerCompat;
import com.google.androidgamesdk.GameActivity;
import java.nio.charset.StandardCharsets;
import java.util.Arrays;
import java.util.Collections;
import java.util.HashMap;
import java.util.List;
import java.util.Map;
import org.json.JSONObject;

// Hosts a Haylen app. The class `GameActivity`, an `AppCompatActivity`, loads the native library that the `android.app.lib_name` meta-data names and draws the app in a `SurfaceView` of an ordinary view hierarchy, so plugins place views over the app, register Activity Result launchers and use fragments, dialogs and Compose.
// The manifest gives the activity the `Theme.Haylen.Splash` theme, whose splash screen hands over to a view with the same look that stays until the app has drawn its first frame.
// The template declares the activity single top, and `HaylenLinkActivity` hands it the links and notifications that open the app, so a screen of a plugin that shows over the app outlives the launcher icon and the links.
public class HaylenActivity extends GameActivity implements InputManager.InputDeviceListener {
    // The extra of the launch intent that names the development server of a debuggable app.
    private static final String DEVELOPMENT_SERVER_EXTRA = "dev.haylen.developmentServer";
    // The extra of the launch intent that holds the launch arguments of the app as a list of strings.
    private static final String ARGUMENTS_EXTRA = "dev.haylen.arguments";

    // The names of the values of the status bar, in the order of `Window::StatusBar` in the engine.
    private static final String[] STATUS_BARS = {"hidden", "auto", "light", "dark"};
    private static final int STATUS_BAR_HIDDEN = 0;
    private static final int STATUS_BAR_AUTO = 1;
    private static final int STATUS_BAR_DARK = 3;
    // The status bar before the engine applies one, when the activity shows the status bar of its meta-data.
    private static final int STATUS_BAR_UNAPPLIED = -1;

    // The values of `Window::SystemGestures` in the engine, and the height of each side edge that Android lets an app keep the back gesture off, which `View.setSystemGestureExclusionRects` documents.
    private static final int SYSTEM_GESTURES_SYSTEM = 0;
    private static final int SYSTEM_GESTURES_DEFERRED = 1;
    private static final int GESTURE_EXCLUSION_HEIGHT_DP = 200;

    // The link that `HaylenLinkActivity` received while no activity ran, which the next activity of the process takes. A launch that brings an existing task to the front keeps the intent that the task started with, even when Android restores its activity after the end of the process, so the link waits here instead of in the intent. Only the main thread reaches it.
    private static Intent pendingLink;

    // The launch arguments of the intent that started the activity, which the activity reads before the frame thread starts and before a link replaces its intent.
    private static volatile String[] launchArguments = new String[0];

    private final HaylenSplash splash = new HaylenSplash(this);
    private final HaylenAccessibility accessibility = new HaylenAccessibility(this);
    private HaylenAccessibilityTree accessibilityTree;
    private HaylenRequirements requirements;
    private HaylenOverlayLayer overlays;
    private HaylenTurnScreen turnScreen;
    private HaylenTextInput textInput;
    private HaylenKeyboardMotion keyboardMotion;
    private HaylenNetwork network;
    private HaylenFold fold;
    HaylenOutputs outputs;
    private OnBackPressedCallback backCallback;
    private final HaylenTouchpadSwipe touchpadSwipe = new HaylenTouchpadSwipe();
    // Whether the activity runs on a TV, whose remote reports the press and the release of back.
    private boolean television;
    // Whether the app heard back go down and waits for its release, which reaches it as the release of escape.
    private boolean backHeld;
    // The status bar of the meta-data of the activity.
    private int launchedStatusBar;
    // Whether the app keeps the screen on, which outlives the activity, so an activity that the system creates again keeps the screen on too.
    private static volatile boolean screenKeptOn;
    // How the system gestures at the edges answer, which outlives the activity like the screen that stays on.
    private static volatile int systemGestures = SYSTEM_GESTURES_SYSTEM;
    // The status bar that the engine applied, which outlives the activity like the screen that stays on.
    private static volatile int statusBar = STATUS_BAR_UNAPPLIED;
    // Whether the app takes back, which the engine reports only when it changes, so it outlives the activity like the screen that stays on. Back stays with the app while an app starts, until the engine tells whether the app takes it, so a press during the splash screen reaches the app instead of leaving it before the app could say.
    private static volatile boolean backCaptured = true;

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        splash.install();
        requirements = new HaylenRequirements(this, "The engine");
        HaylenBridge.attach(this);
        String[] arguments = getIntent().getStringArrayExtra(ARGUMENTS_EXTRA);
        launchArguments = arguments == null ? new String[0] : arguments;
        // The engine of the process loads the native library first, which may run the app already for a hold of a plugin, and the class `GameActivity` attaches the activity to that app here.
        HaylenEngine.load(this);
        super.onCreate(savedInstanceState);
        // A new activity starts with the link as its intent, while a restored one hands it to the plugins as a new intent once they heard of the activity.
        Intent link = pendingLink;
        pendingLink = null;

        if (link != null && savedInstanceState == null) {
            setIntent(link);
            reportLink(link);
        }

        television = isTelevision(this);
        nativeTelevision(television);
        nativeDensity(getResources().getDisplayMetrics().density);
        nativeOrientation(getResources().getConfiguration().orientation == Configuration.ORIENTATION_PORTRAIT);
        accessibility.register();
        accessibilityTree.reportWanted();
        fold = new HaylenFold(this);
        fold.register();
        outputs = new HaylenOutputs(this);
        HaylenEngine.reportDisplays();

        // The views over the app share the layout of its surface, above it.
        FrameLayout content = findViewById(contentViewId);
        overlays = new HaylenOverlayLayer(this, content);
        turnScreen = new HaylenTurnScreen(this, content);
        turnScreen.report(getResources().getConfiguration());
        textInput = new HaylenTextInput(this, content);
        HaylenTextInput.attach(textInput);
        splash.show();
        keyboardMotion = new HaylenKeyboardMotion(this, getWindow().getDecorView());
        ViewCompat.setWindowInsetsAnimationCallback(getWindow().getDecorView(), keyboardMotion);
        ViewCompat.setOnApplyWindowInsetsListener(getWindow().getDecorView(), this::applyInsets);
        getWindow().getDecorView().addOnLayoutChangeListener((view, left, top, right, bottom, oldLeft, oldTop, oldRight, oldBottom) -> layoutChanged());
        turnScreen.refresh();

        backCallback = new OnBackPressedCallback(backCaptured) {
            @Override
            public void handleOnBackStarted(BackEventCompat event) {
                pressBack();
            }

            @Override
            public void handleOnBackPressed() {
                onBack();
            }

            @Override
            public void handleOnBackCancelled() {
                releaseBack();
            }
        };
        getOnBackPressedDispatcher().addCallback(this, backCallback);
        getSystemService(InputManager.class).registerInputDeviceListener(this, null);

        for (int deviceId : InputDevice.getDeviceIds()) {
            onInputDeviceAdded(deviceId);
        }

        followNetwork();
        HaylenPlugins.checkLoaded(getApplication());

        // The audio focus follows the lifecycle before the plugins do, so it is requested before they hear of a resume and abandoned after they hear of a pause. The launchers of the screens of plugins are registered before the activity starts, like the launchers of the plugins.
        getLifecycle().addObserver(new HaylenAudioFocus(this));
        HaylenScreens.activityCreated(this);
        HaylenPlugins.activityCreated(this, savedInstanceState);

        if (link != null && savedInstanceState != null) {
            receiveIntent(link);
        }
    }

    // The class `GameActivity` sets up the window before it creates the activity. The app draws edge to edge, under every cutout that the version of Android lets a window cover and under system bars without a color of their own, so the drawing of the app shows behind them on every version of Android, with the system bars hidden until a swipe shows them, besides the status bar and the navigation bar that the app shows, and the software keyboard lies over the app without resizing it, while the engine lifts the focused field above it.
    @Override
    protected void onSetUpWindow() {
        Window window = getWindow();
        window.setFormat(PixelFormat.RGBX_8888);
        window.setSoftInputMode(WindowManager.LayoutParams.SOFT_INPUT_ADJUST_NOTHING);
        EdgeToEdge.enable(this);
        WindowInsetsControllerCompat controller = WindowCompat.getInsetsController(window, window.getDecorView());
        controller.hide(WindowInsetsCompat.Type.systemBars());
        controller.setSystemBarsBehavior(WindowInsetsControllerCompat.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE);
        launchedStatusBar = launchStatusBar();
        applyStatusBar();
        applySystemGestures();
        applyScreenKeptOn();
    }

    private void applyScreenKeptOn() {
        if (screenKeptOn) {
            getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        } else {
            getWindow().clearFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        }
    }

    // The meta-data `dev.haylen.statusBar` of the activity, which the template fills from `haylen.json`, launches the app with its status bar until the engine applies the same value, and without it the status bar starts hidden.
    private int launchStatusBar() {
        try {
            Bundle metaData = getPackageManager().getActivityInfo(getComponentName(), PackageManager.GET_META_DATA).metaData;
            String name = metaData == null ? null : metaData.getString("dev.haylen.statusBar");
            return Math.max(0, Arrays.asList(STATUS_BARS).indexOf(name));
        } catch (PackageManager.NameNotFoundException exception) {
            throw new IllegalStateException(exception);
        }
    }

    // A hidden status bar shows over the app for a while after a swipe, like the navigation bar, and a status bar that shows has light or dark content, which follows the night mode of the system for `auto`.
    private void applyStatusBar() {
        Window window = getWindow();
        WindowInsetsControllerCompat controller = WindowCompat.getInsetsController(window, window.getDecorView());
        int shown = statusBar == STATUS_BAR_UNAPPLIED ? launchedStatusBar : statusBar;
        if (shown == STATUS_BAR_HIDDEN) {
            controller.hide(WindowInsetsCompat.Type.statusBars());
            return;
        }

        controller.show(WindowInsetsCompat.Type.statusBars());
        controller.setAppearanceLightStatusBars(shown == STATUS_BAR_DARK || (shown == STATUS_BAR_AUTO && !HaylenSystemState.isDark(getResources().getConfiguration())));
    }

    // The navigation bar shows while the system takes its gestures at once, and otherwise hides like the status bar, so the first swipe from the bottom or a side only shows the bars for a while and a second swipe acts. The deferred gestures also keep the back gesture off the lower part of the side edges, where the thumbs hold the controls of a game.
    private void applySystemGestures() {
        Window window = getWindow();
        WindowInsetsControllerCompat controller = WindowCompat.getInsetsController(window, window.getDecorView());
        if (systemGestures == SYSTEM_GESTURES_SYSTEM) {
            controller.show(WindowInsetsCompat.Type.navigationBars());
        } else {
            controller.hide(WindowInsetsCompat.Type.navigationBars());
        }

        excludeBackGesture();
    }

    // The band at the bottom of the window covers both side edges and is as tall as Android allows on each edge.
    private void excludeBackGesture() {
        View view = getWindow().getDecorView();
        if (systemGestures != SYSTEM_GESTURES_DEFERRED) {
            ViewCompat.setSystemGestureExclusionRects(view, Collections.emptyList());
            return;
        }

        int height = Math.round(GESTURE_EXCLUSION_HEIGHT_DP * getResources().getDisplayMetrics().density);
        ViewCompat.setSystemGestureExclusionRects(view, Collections.singletonList(new Rect(0, Math.max(0, view.getHeight() - height), view.getWidth(), view.getHeight())));
    }

    @Override
    protected InputEnabledSurfaceView createSurfaceView() {
        AppSurface surface = new AppSurface();
        accessibilityTree = HaylenAccessibilityTree.attach(surface);
        return surface;
    }

    // A launch while the activity is on top, such as the launcher icon, arrives here and becomes its intent.
    @Override
    protected void onNewIntent(Intent intent) {
        super.onNewIntent(intent);
        receiveIntent(intent);
    }

    // The launchers of the Activity Result API start their activities through these methods, which hand the request code to the screen of a plugin that opens, so a screen that the app gives up finishes its activity. They stay deprecated for callers, who use the Activity Result API.
    @Deprecated
    @Override
    public void startActivityForResult(Intent intent, int requestCode, Bundle options) {
        HaylenScreens.activityStarted(requestCode);
        super.startActivityForResult(intent, requestCode, options);
    }

    @Deprecated
    @Override
    public void startIntentSenderForResult(IntentSender intent, int requestCode, Intent fillInIntent, int flagsMask, int flagsValues, int extraFlags, Bundle options) throws IntentSender.SendIntentException {
        HaylenScreens.activityStarted(requestCode);
        super.startIntentSenderForResult(intent, requestCode, fillInIntent, flagsMask, flagsValues, extraFlags, options);
    }

    // The manifest of the template lets the activity handle a change of the UI mode itself, which is how the night mode of the system reaches it.
    @Override
    public void onConfigurationChanged(Configuration configuration) {
        super.onConfigurationChanged(configuration);
        nativeDensity(configuration.densityDpi / (float) DisplayMetrics.DENSITY_DEFAULT);
        nativeOrientation(configuration.orientation == Configuration.ORIENTATION_PORTRAIT);
        applyStatusBar();
        accessibility.report();
        HaylenEngine.reportDisplays();
        overlays.refresh();
        turnScreen.report(configuration);
        turnScreen.refresh();
        HaylenPlugins.configurationChanged(configuration);
    }

    @Override
    public void onWindowFocusChanged(boolean hasFocus) {
        super.onWindowFocusChanged(hasFocus);
        HaylenPlugins.windowFocusChanged(hasFocus);
    }

    // A release goes to the app before the views, which takes it when it took the press, so a key never stays held in the app when a view took the focus between the two, such as the hidden field of a text field that the press started editing. The views get every other release, and back stays with the back callback.
    @Override
    public boolean dispatchKeyEvent(KeyEvent event) {
        if (event.getAction() == KeyEvent.ACTION_UP && event.getKeyCode() != KeyEvent.KEYCODE_BACK && onKeyUp(event.getKeyCode(), event)) {
            return true;
        }

        // Android 12 and earlier hand back to the window as keys, whose press the back callback never hears, and a release that the system cancels reaches no back callback either.
        if (event.getKeyCode() == KeyEvent.KEYCODE_BACK && backCallback.isEnabled()) {
            if (event.getAction() == KeyEvent.ACTION_DOWN && event.getRepeatCount() == 0) {
                pressBack();
            } else if (event.getAction() == KeyEvent.ACTION_UP && event.isCanceled()) {
                releaseBack();
            }
        }

        return super.dispatchKeyEvent(event);
    }

    // Android 14 and later hand the two-finger swipe of a touchpad over as the touch of one fake finger, which the app hears as the scroll of a precise device instead of a touch.
    @Override
    public boolean dispatchTouchEvent(MotionEvent event) {
        if (Build.VERSION.SDK_INT < Build.VERSION_CODES.UPSIDE_DOWN_CAKE || event.getClassification() != MotionEvent.CLASSIFICATION_TWO_FINGER_SWIPE) {
            return super.dispatchTouchEvent(event);
        }

        HaylenTouchpadSwipe.Scroll scroll = touchpadSwipe.next(event.getActionMasked(), event.getX(), event.getY(), getResources().getDisplayMetrics().density);
        if (scroll != null) {
            nativeTouchpadScroll(scroll.phase(), scroll.x(), scroll.y(), scroll.deltaX(), scroll.deltaY());
        }

        return true;
    }

    // Controllers send their sticks, triggers and hats to the focused view, which may be a view over the app, so they reach the app wherever the focus is.
    @Override
    public boolean dispatchGenericMotionEvent(MotionEvent event) {
        if (event.isFromSource(InputDevice.SOURCE_CLASS_JOYSTICK)) {
            return processMotionEvent(event);
        }

        return super.dispatchGenericMotionEvent(event);
    }

    // The activity leaves the engine inside `GameActivity`, which ends the app unless a plugin holds the engine or the activity relaunches, while the bridge, the text input and the listeners it may still use are attached. The plugins hear of it next, and the views they left over the app go with the activity.
    @Override
    protected void onDestroy() {
        super.onDestroy();
        HaylenPlugins.activityDestroyed(this);
        overlays.removeAll();
        splash.dismiss();
        accessibility.unregister();
        accessibilityTree.detach();
        fold.unregister();
        outputs.dismissAll();
        getSystemService(InputManager.class).unregisterInputDeviceListener(this);

        if (network != null) {
            network.unregister();
        }

        HaylenTextInput.detach(textInput);
        HaylenBridge.detach(this);
        HaylenEngine.reportDisplays();
    }

    // Hiding the interface is the only trim level that says nothing about memory pressure. The levels at which the system ends processes soon are critical, a running app whose device is about to end background processes and a cached app that comes first in the list of those that end. Android 14 and later send only the levels of the hidden interface and of the background, and earlier versions send every level.
    @Override
    public void onTrimMemory(int level) {
        super.onTrimMemory(level);

        // The SDK of API level 37 deprecates every level but the hidden interface and the background and offers no replacement for them, which the SDK of API level 38 brings.
        @SuppressWarnings("deprecation")
        boolean critical = level == TRIM_MEMORY_RUNNING_CRITICAL || level >= TRIM_MEMORY_COMPLETE;
        if (level != TRIM_MEMORY_UI_HIDDEN) {
            nativeLowMemory(critical);
        }

        HaylenPlugins.trimMemory(level);
    }

    // A controller connects as soon as Android adds it, with its name, while remotes and keyboards stay keys.
    @Override
    public void onInputDeviceAdded(int deviceId) {
        InputDevice device = InputDevice.getDevice(deviceId);
        if (device == null) {
            return;
        }

        int sources = device.getSources();
        if ((sources & InputDevice.SOURCE_GAMEPAD) == InputDevice.SOURCE_GAMEPAD || (sources & InputDevice.SOURCE_JOYSTICK) == InputDevice.SOURCE_JOYSTICK) {
            nativeControllerAdded(deviceId, device.getName().getBytes(StandardCharsets.UTF_8), device.getVendorId());
        }
    }

    @Override
    public void onInputDeviceRemoved(int deviceId) {
        nativeControllerRemoved(deviceId);
    }

    @Override
    public void onInputDeviceChanged(int deviceId) {}

    // Called from the frame thread of the engine with 0 for landscape, 1 for portrait and 2 for any orientation, the values `haylen.json` gives the manifest.
    static void lockOrientation(int value) {
        HaylenActivity activity = HaylenBridge.activity();
        if (activity == null) {
            return;
        }

        int requested = value == 0 ? ActivityInfo.SCREEN_ORIENTATION_SENSOR_LANDSCAPE : value == 1 ? ActivityInfo.SCREEN_ORIENTATION_SENSOR_PORTRAIT : ActivityInfo.SCREEN_ORIENTATION_FULL_SENSOR;
        activity.runOnUiThread(() -> activity.setRequestedOrientation(requested));
    }

    // Called from the frame thread of the engine with the value of `Window::StatusBar`, which follows the order of the names in `STATUS_BARS`.
    static void setStatusBar(int value) {
        statusBar = value;
        HaylenActivity activity = HaylenBridge.activity();
        if (activity != null) {
            activity.runOnUiThread(activity::applyStatusBar);
        }
    }

    // Called from the frame thread of the engine with the value of `Window::SystemGestures`.
    static void setSystemGestures(int value) {
        systemGestures = value;
        HaylenActivity activity = HaylenBridge.activity();
        if (activity != null) {
            activity.runOnUiThread(activity::applySystemGestures);
        }
    }

    // Called from the frame thread of the engine when the app keeps the screen on or leaves it to the system.
    static void keepScreenOn(boolean value) {
        screenKeptOn = value;
        HaylenActivity activity = HaylenBridge.activity();
        if (activity != null) {
            activity.runOnUiThread(activity::applyScreenKeptOn);
        }
    }

    // Called from the frame thread of the engine whenever the app starts or stops taking the back button, which it takes while it captures back or edits a text field. The back callback takes back while it is enabled, and otherwise Android leaves the app with its predictive back animation.
    static void captureBack(boolean captured) {
        backCaptured = captured;
        HaylenActivity activity = HaylenBridge.activity();
        if (activity != null) {
            activity.runOnUiThread(() -> activity.backCallback.setEnabled(backCaptured));
        }
    }

    // Called from the frame thread of the engine when the first app of the process starts, with what Android tells about the device as the JSON that `AndroidDeviceInfo` reads. A tablet is a device whose smallest screen side has the 600 dp that the tablet layouts of Android start at, the processor has a name from Android 12 on, and a value that the device reports as `Build.UNKNOWN` stays unknown.
    static byte[] systemInfo() {
        Context context = HaylenEngine.context();
        ActivityManager.MemoryInfo memory = new ActivityManager.MemoryInfo();
        context.getSystemService(ActivityManager.class).getMemoryInfo(memory);
        Map<String, Object> info = new HashMap<>();
        info.put("osVersion", Build.VERSION.RELEASE);
        info.put("deviceModel", Build.MODEL);

        if (!Build.MANUFACTURER.equals(Build.UNKNOWN)) {
            info.put("manufacturer", Build.MANUFACTURER);
        }

        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.S && !Build.SOC_MODEL.equals(Build.UNKNOWN)) {
            info.put("cpuName", Build.SOC_MODEL);
        }

        info.put("cpuCores", Runtime.getRuntime().availableProcessors());
        info.put("memoryBytes", memory.totalMem);
        info.put("television", isTelevision(context));
        info.put("tablet", context.getResources().getConfiguration().smallestScreenWidthDp >= 600);
        return new JSONObject(info).toString().getBytes(StandardCharsets.UTF_8);
    }

    // Called from the frame thread of the engine, which puts text on the clipboard of the system and hears the JSON of the answer, unsupported while no activity exists.
    static byte[] setClipboard(byte[] text) {
        HaylenActivity activity = HaylenBridge.activity();
        if (activity == null) {
            return answer("unsupported", "The clipboard is out of reach while the app has no activity.");
        }

        activity.getSystemService(ClipboardManager.class).setPrimaryClip(ClipData.newPlainText("text", new String(text, StandardCharsets.UTF_8)));
        return answer("granted", "");
    }

    // Called from the frame thread of the engine, which reads the text on the clipboard of the system, empty when it holds none or Android keeps it from an app without the focus.
    static byte[] clipboard() {
        HaylenActivity activity = HaylenBridge.activity();
        ClipData clip = activity != null ? activity.getSystemService(ClipboardManager.class).getPrimaryClip() : null;
        CharSequence text = clip != null && clip.getItemCount() > 0 ? clip.getItemAt(0).coerceToText(activity) : "";
        return text.toString().getBytes(StandardCharsets.UTF_8);
    }

    // The JSON of `SystemAnswer::fromJson`.
    private static byte[] answer(String state, String message) {
        Map<String, Object> answer = new HashMap<>();
        answer.put("state", state);
        answer.put("message", message);
        return new JSONObject(answer).toString().getBytes(StandardCharsets.UTF_8);
    }

    // Called from the frame thread of the engine with the low and the high frequency motors of a controller from 0 to 1, where both at 0 stop it. A controller with two vibrators gets one motor on each, one with a single vibrator gets the stronger motor, and a controller without one, or an app without the permission `VIBRATE`, which the log tells once, does nothing.
    static void rumbleGamepad(int deviceId, float low, float high, long milliseconds) {
        HaylenActivity activity = HaylenBridge.activity();
        InputDevice device = InputDevice.getDevice(deviceId);
        if (activity == null || device == null) {
            return;
        }

        if (!activity.requirements.isGranted(Manifest.permission.VIBRATE)) {
            activity.requirements.report(HaylenRequirements.Requirement.permission(Manifest.permission.VIBRATE), Log.WARN, "\"input.rumble\" does nothing");
            return;
        }

        boolean stop = low <= 0.0f && high <= 0.0f;
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.S) {
            VibratorManager manager = device.getVibratorManager();
            int[] ids = manager.getVibratorIds();
            if (ids.length == 0) {
                return;
            }

            if (stop) {
                manager.cancel();
                return;
            }

            CombinedVibration.ParallelCombination combination = CombinedVibration.startParallel();
            float first = ids.length > 1 ? low : Math.max(low, high);
            if (first > 0.0f) {
                combination.addVibrator(ids[0], oneShot(milliseconds, first));
            }

            if (ids.length > 1 && high > 0.0f) {
                combination.addVibrator(ids[1], oneShot(milliseconds, high));
            }

            manager.vibrate(combination.combine());
            return;
        }

        rumbleBeforeVibratorManagers(device, stop, Math.max(low, high), milliseconds);
    }

    // Android before 12 has no vibrator manager on input devices and reaches the motors of a controller only as one vibrator.
    private static void rumbleBeforeVibratorManagers(InputDevice device, boolean stop, float intensity, long milliseconds) {
        // Only Android 11 and older reach the one vibrator, below the check of Android 12 in `rumbleGamepad`.
        @SuppressWarnings("deprecation")
        Vibrator vibrator = device.getVibrator();
        if (!vibrator.hasVibrator()) {
            return;
        }

        if (stop) {
            vibrator.cancel();
            return;
        }

        vibrator.vibrate(oneShot(milliseconds, intensity));
    }

    // Android takes amplitudes from 1 to 255, so a weak motor still turns at the lowest one.
    private static VibrationEffect oneShot(long milliseconds, float intensity) {
        return VibrationEffect.createOneShot(Math.max(1, milliseconds), Math.max(1, Math.round(intensity * 255.0f)));
    }

    // Called from the frame thread of the engine when an app starts, with the sentence that the network errors of the engine end with while the app lacks the permission `INTERNET`, or nothing.
    static byte[] networkRequirement() {
        if (new HaylenRequirements(HaylenEngine.context(), "The engine").isGranted(Manifest.permission.INTERNET)) {
            return new byte[0];
        }

        HaylenRequirements.Requirement internet = HaylenRequirements.Requirement.permission(Manifest.permission.INTERNET);
        return ("The app lacks " + internet.description() + ", which network access needs on Android. " + internet.instructions()).getBytes(StandardCharsets.UTF_8);
    }

    // Called from the frame thread of the engine when an app starts, with the WebSocket address of the development server that `haylen app run` launches the app with, or nothing. Only a debuggable app reads it, so an app that ships never runs in development.
    static byte[] developmentServer() {
        HaylenActivity activity = HaylenBridge.activity();
        if (activity == null || (activity.getApplicationInfo().flags & ApplicationInfo.FLAG_DEBUGGABLE) == 0) {
            return new byte[0];
        }

        String address = activity.getIntent().getStringExtra(DEVELOPMENT_SERVER_EXTRA);
        return address == null ? new byte[0] : address.getBytes(StandardCharsets.UTF_8);
    }

    // Called from the frame thread of the engine when an app starts, with the launch arguments of the intent that started the activity, such as those of `adb shell am start --esa dev.haylen.arguments`.
    static byte[][] launchArguments() {
        String[] arguments = launchArguments;
        byte[][] encoded = new byte[arguments.length][];
        for (int index = 0; index < arguments.length; index++) {
            encoded[index] = arguments[index].getBytes(StandardCharsets.UTF_8);
        }

        return encoded;
    }

    // Called from the native side of `GameActivity` on the main thread while the activity is destroyed, which keeps the app that runs when the system makes the activity again at once.
    static boolean isRelaunching(Activity activity) {
        return activity.isChangingConfigurations();
    }

    // Called by `HaylenLinkActivity` on the main thread while no activity runs.
    static void keepLink(Intent link) {
        pendingLink = link;
    }

    // A link or a notification that reaches the running app, which becomes the intent of the activity before the plugins hear of it.
    void receiveIntent(Intent intent) {
        setIntent(intent);
        reportLink(intent);
        HaylenPlugins.newIntent(intent);
    }

    // A link that opens the app reaches it as `linkOpened`, while the other intents, such as the taps of notifications, reach only the plugins.
    private static void reportLink(Intent intent) {
        if (Intent.ACTION_VIEW.equals(intent.getAction()) && intent.getData() != null) {
            nativeLink(intent.getData().toString().getBytes(StandardCharsets.UTF_8));
        }
    }

    HaylenOverlayLayer overlays() {
        return overlays;
    }

    HaylenTurnScreen turnScreen() {
        return turnScreen;
    }

    // A window that the person resizes or turns changes its layout, which moves the edges that the back gesture leaves to the app and the shape that the engine fits the app into.
    private void layoutChanged() {
        excludeBackGesture();
        turnScreen.report(getResources().getConfiguration());
    }

    // What the project of the app holds, which the services of the engine check before they call a system API that needs it.
    HaylenRequirements requirements() {
        return requirements;
    }

    // Following the network needs the permission `ACCESS_NETWORK_STATE`, without which the engine never hears of the network, which the log tells once.
    private void followNetwork() {
        if (!requirements.isGranted(Manifest.permission.ACCESS_NETWORK_STATE)) {
            requirements.report(HaylenRequirements.Requirement.permission(Manifest.permission.ACCESS_NETWORK_STATE), Log.INFO, "the network state stays \"unknown\" and the events \"networkOnline\" and \"networkOffline\" never fire");
            return;
        }

        network = new HaylenNetwork(this);
        network.register();
    }

    // Hidden bars only appear transiently over the app, so the safe area covers the cutout and any bars that stay visible, as in multi-window mode.
    private WindowInsetsCompat applyInsets(View view, WindowInsetsCompat insets) {
        Insets safe = insets.getInsets(WindowInsetsCompat.Type.systemBars() | WindowInsetsCompat.Type.displayCutout());
        nativeSafeArea(safe.left, safe.top, safe.right, safe.bottom, insets.getInsets(WindowInsetsCompat.Type.statusBars()).top);
        nativeCutouts(describeCutouts(insets.getDisplayCutout()));
        overlays.setSafeArea(safe);

        if (!keyboardMotion.isMoving()) {
            reportKeyboard(view, HaylenKeyboardMotion.getRestingHeight(insets));
        }

        textInput.setKeyboardShown(insets.isVisible(WindowInsetsCompat.Type.ime()));
        return ViewCompat.onApplyWindowInsets(view, insets);
    }

    // The keyboard covers the bottom of the view up to its height in pixels, and a hidden keyboard covers nothing.
    void reportKeyboard(View view, int height) {
        nativeKeyboard(0, view.getHeight() - height, height > 0 ? view.getWidth() : 0, height);
    }

    // The bounding rectangle of each cutout, in pixels of the view, four numbers each, from the left and top edges to the right and bottom ones.
    private static int[] describeCutouts(DisplayCutoutCompat cutout) {
        if (cutout == null) {
            return new int[0];
        }

        List<Rect> rects = cutout.getBoundingRects();
        int[] edges = new int[rects.size() * 4];
        for (int index = 0; index < rects.size(); ++index) {
            Rect rect = rects.get(index);
            edges[index * 4] = rect.left;
            edges[index * 4 + 1] = rect.top;
            edges[index * 4 + 2] = rect.right;
            edges[index * 4 + 3] = rect.bottom;
        }

        return edges;
    }

    // Back lets the text field being edited go first, and otherwise reaches the engine as escape: on a TV from the press of its remote to the release, so a launcher or an app may hold it to leave, and elsewhere as one press once the back gesture completes.
    private void onBack() {
        if (backHeld) {
            releaseBack();
            return;
        }

        if (!textInput.dismiss()) {
            nativeBack();
        }
    }

    // Android 14 and later report the press of back on a TV remote as the start of the back callback, and Android 12 and earlier as a key, while Android 13 reports only its release, which reaches the app as one press.
    private void pressBack() {
        if (!television || textInput.isEditing()) {
            return;
        }

        backHeld = true;
        nativeBackKey(true);
    }

    private void releaseBack() {
        if (!backHeld) {
            return;
        }

        backHeld = false;
        nativeBackKey(false);
    }

    // A TV runs in the television UI mode, and some TV devices tell it only through the leanback feature.
    private static boolean isTelevision(Context context) {
        boolean televisionMode = context.getSystemService(UiModeManager.class).getCurrentModeType() == Configuration.UI_MODE_TYPE_TELEVISION;
        return televisionMode || context.getPackageManager().hasSystemFeature(PackageManager.FEATURE_LEANBACK);
    }

    // The surface the app draws on. The class `GameActivity` focuses it whenever its window gains the focus, which would take the focus and the keyboard from a text field over the app, such as the hidden field that edits a field of the UI or a form of a plugin, so it declines the focus while such a field has it.
    // Android marks the focused view with a highlight over it once keys drive the window, as on a TV, which would veil the whole app, while the app shows its own focus.
    private final class AppSurface extends InputEnabledSurfaceView {
        AppSurface() {
            super(HaylenActivity.this);
            setDefaultFocusHighlightEnabled(false);
        }

        // Screen readers that explore by touch hover over the elements of the UI, and a pen that hovers above the screen reaches the app, since the views hand hover events to no listener of motion events.
        @Override
        public boolean dispatchHoverEvent(MotionEvent event) {
            return accessibilityTree.dispatchHoverEvent(event) || (isPen(event) && processMotionEvent(event)) || super.dispatchHoverEvent(event);
        }

        private boolean isPen(MotionEvent event) {
            int tool = event.getToolType(0);
            return tool == MotionEvent.TOOL_TYPE_STYLUS || tool == MotionEvent.TOOL_TYPE_ERASER;
        }

        @Override
        public boolean requestFocus(int direction, Rect previouslyFocusedRect) {
            View focused = getCurrentFocus();
            if (focused != null && focused != this && focused.onCheckIsTextEditor()) {
                return false;
            }

            return super.requestFocus(direction, previouslyFocusedRect);
        }
    }

    private static native void nativeCutouts(int[] edges);

    private static native void nativeSafeArea(int left, int top, int right, int bottom, int statusBar);

    private static native void nativeControllerAdded(int deviceId, byte[] name, int vendorId);

    private static native void nativeControllerRemoved(int deviceId);

    private static native void nativeTelevision(boolean television);

    private static native void nativeLowMemory(boolean critical);

    private static native void nativeLink(byte[] url);

    // Takes a phase of `HaylenTouchpadSwipe`, the place of the fingers in pixels of the window and the distance in points.
    private static native void nativeTouchpadScroll(int phase, float x, float y, float deltaX, float deltaY);

    private static native void nativeKeyboard(int x, int y, int width, int height);

    private static native void nativeDensity(float density);

    private static native void nativeOrientation(boolean portrait);

    private static native void nativeBack();

    private static native void nativeBackKey(boolean down);
}
