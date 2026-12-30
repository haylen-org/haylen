package dev.haylen;

import android.Manifest;
import android.app.Activity;
import android.app.UiModeManager;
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
import android.system.ErrnoException;
import android.system.Os;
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
import dev.haylen.plugin.HaylenRequirements;
import java.nio.charset.StandardCharsets;
import java.util.Arrays;
import java.util.Collections;
import java.util.List;

// Hosts a Haylen app. The class `GameActivity`, an `AppCompatActivity`, loads the native library that the `android.app.lib_name` meta-data names and draws the app in a `SurfaceView` of an ordinary view hierarchy, so plugins place views over the app, register Activity Result launchers and use fragments, dialogs and Compose.
// The manifest gives the activity the `Theme.Haylen.Splash` theme, whose splash screen hands over to a view with the same look that stays until the app has drawn its first frame.
// The template declares the activity single top, and `HaylenLinkActivity` hands it the links and notifications that open the app, so a screen of a plugin that shows over the app outlives the launcher icon and the links.
public class HaylenActivity extends GameActivity implements InputManager.InputDeviceListener {
    // The extra of the launch intent that names the development server of a debuggable app.
    private static final String DEVELOPMENT_SERVER_EXTRA = "dev.haylen.developmentServer";
    // The extra of the launch intent that holds the launch arguments of the app as a list of strings.
    private static final String ARGUMENTS_EXTRA = "dev.haylen.arguments";
    // The extra of the launch intent that names the graphics API which the window tries first, as `--graphics-api` of the command line of the other platforms does.
    private static final String GRAPHICS_API_EXTRA = "dev.haylen.graphicsApi";
    // The extra of the variables of the development environment of the plugins, as `NAME=value` texts, which `haylen app run` hands a Debug run.
    private static final String ENVIRONMENT_EXTRA = "dev.haylen.environment";
    private static final String TAG = "haylen";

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

    // What outlives the activity, which `HaylenProcess` keeps, so an activity that the system creates again applies it too.
    static final class State {
        // The orientation that the engine asked for, as a value of `ActivityInfo.screenOrientation`. The one of the manifest holds until the engine asks for one.
        private volatile int orientation = ActivityInfo.SCREEN_ORIENTATION_UNSPECIFIED;
        // The link that `HaylenLinkActivity` received while no activity ran, which the next activity of the process takes. A launch that brings an existing task to the front keeps the intent that the task started with, even when Android restores its activity after the end of the process, so the link waits here instead of in the intent. Only the main thread reaches it.
        private Intent pendingLink;
        // The launch arguments of the intent that started the activity, which the activity reads before the frame thread starts and before a link replaces its intent.
        private volatile String[] launchArguments = new String[0];
        // The graphics API of the same intent, or nothing.
        private volatile String graphicsApi;
        // Whether the app keeps the screen on.
        private volatile boolean screenKeptOn;
        // How the system gestures at the edges answer.
        private volatile int systemGestures = SYSTEM_GESTURES_SYSTEM;
        // The status bar that the engine applied.
        private volatile int statusBar = STATUS_BAR_UNAPPLIED;
        // Whether the navigation bar shows as the engine applied it, or nothing before it did, when the activity follows its meta-data.
        private volatile Boolean navigationBarVisible;
        // Whether the app takes back, which the engine reports only when it changes. Back stays with the app while an app starts, until the engine tells whether the app takes it, so a press during the splash screen reaches the app instead of leaving it before the app could say.
        private volatile boolean backCaptured = true;
    }

    private HaylenSplash splash;
    private HaylenAccessibility accessibility;
    private HaylenAccessibilityTree accessibilityTree;
    private HaylenRuntimeRequirements requirements;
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
    // The status bar and the navigation bar of the meta-data of the activity.
    private int launchedStatusBar;
    private boolean launchedNavigationBar;

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        splash = new HaylenSplash(this);
        splash.install();
        accessibility = new HaylenAccessibility(this);
        requirements = new HaylenRuntimeRequirements(this, "The engine");
        HaylenBridge.attach(this);
        String[] arguments = getIntent().getStringArrayExtra(ARGUMENTS_EXTRA);
        state().launchArguments = arguments == null ? new String[0] : arguments;
        state().graphicsApi = getIntent().getStringExtra(GRAPHICS_API_EXTRA);
        setDevelopmentEnvironment();
        // The engine of the process loads the native library first, which may run the app already for a hold of a plugin, and the class `GameActivity` attaches the activity to that app here.
        HaylenEngine.load(this);
        super.onCreate(savedInstanceState);
        // A new activity starts with the link as its intent, while a restored one hands it to the plugins as a new intent once they heard of the activity.
        Intent link = state().pendingLink;
        state().pendingLink = null;

        if (link != null && savedInstanceState == null) {
            setIntent(link);
            reportLink(this, link);
        }

        television = isTelevision(this);
        nativeTelevision(television);
        nativeScreenRound(getResources().getConfiguration().isScreenRound());
        HaylenAmbient.start(this);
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
        content.setOnDragListener(new HaylenDroppedFiles(this));
        HaylenNativeViews.attach(this);
        HaylenFrameTransactions.attach(mSurfaceView);
        turnScreen = new HaylenTurnScreen(this, content);
        turnScreen.report(getResources().getConfiguration());
        textInput = new HaylenTextInput(this, content, HaylenActivity::nativeBack);
        HaylenTextInput.attach(textInput);
        splash.show();
        keyboardMotion = new HaylenKeyboardMotion(this, getWindow().getDecorView());
        ViewCompat.setWindowInsetsAnimationCallback(getWindow().getDecorView(), keyboardMotion);
        ViewCompat.setOnApplyWindowInsetsListener(getWindow().getDecorView(), this::applyInsets);
        getWindow().getDecorView().addOnLayoutChangeListener((view, left, top, right, bottom, oldLeft, oldTop, oldRight, oldBottom) -> layoutChanged());
        turnScreen.refresh();
        mSurfaceView.setOnCapturedPointerListener(HaylenPointer::receive);
        applyPointer();

        backCallback = new OnBackPressedCallback(state().backCaptured) {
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

        // The audio session follows the lifecycle before the plugins do, so it is requested before they hear of a resume and abandoned after they hear of a pause. The launchers of the screens of plugins are registered before the activity starts, like the launchers of the plugins.
        getLifecycle().addObserver(new HaylenAudioSession(this));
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
        window.setSoftInputMode(getKeyboardMode());
        EdgeToEdge.enable(this);
        WindowInsetsControllerCompat controller = WindowCompat.getInsetsController(window, window.getDecorView());
        controller.hide(WindowInsetsCompat.Type.systemBars());
        controller.setSystemBarsBehavior(WindowInsetsControllerCompat.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE);
        applyOrientation();
        readLaunchedBars();
        applySystemBars();
        excludeBackGesture();
        applyScreenKeptOn();
    }

    // Android 10 and earlier tell the height of the keyboard only to a window that resizes for it, which a window that draws edge to edge never does, so the keyboard lies over the app in both modes.
    private static int getKeyboardMode() {
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
            return WindowManager.LayoutParams.SOFT_INPUT_ADJUST_NOTHING;
        }

        // Only Android 10 and older reach the constant, which Android 11 deprecates for the insets of the keyboard that they lack.
        @SuppressWarnings("deprecation")
        int mode = WindowManager.LayoutParams.SOFT_INPUT_ADJUST_RESIZE;
        return mode;
    }

    private void applyOrientation() {
        int requested = state().orientation;
        if (requested != ActivityInfo.SCREEN_ORIENTATION_UNSPECIFIED) {
            setRequestedOrientation(requested);
        }
    }

    private void applyScreenKeptOn() {
        if (state().screenKeptOn) {
            getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        } else {
            getWindow().clearFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        }
    }

    // The meta-data `dev.haylen.statusBar` and `dev.haylen.navigationBar` of the activity, which the template fills from `haylen.json`, launch the app with its bars until the engine applies the same values, and without them both bars start hidden.
    private void readLaunchedBars() {
        try {
            Bundle metaData = getPackageManager().getActivityInfo(getComponentName(), PackageManager.GET_META_DATA).metaData;
            if (metaData == null) {
                return;
            }

            launchedStatusBar = Math.max(0, Arrays.asList(STATUS_BARS).indexOf(metaData.getString("dev.haylen.statusBar")));
            launchedNavigationBar = metaData.getBoolean("dev.haylen.navigationBar");
        } catch (PackageManager.NameNotFoundException exception) {
            throw new IllegalStateException(exception);
        }
    }

    // Android 10 and earlier forget the hidden bars of a window on some devices after the keyboard, the notification shade or a dialog covered it, so the activity applies the bars again once each of them is gone.
    void applySystemBars() {
        applyStatusBar();
        applyNavigationBar();
    }

    // A hidden status bar shows over the app for a while after a swipe, like the navigation bar, and a status bar that shows has light or dark content, which follows the night mode of the system for `auto`.
    private void applyStatusBar() {
        Window window = getWindow();
        WindowInsetsControllerCompat controller = WindowCompat.getInsetsController(window, window.getDecorView());
        int applied = state().statusBar;
        int shown = applied == STATUS_BAR_UNAPPLIED ? launchedStatusBar : applied;
        if (shown == STATUS_BAR_HIDDEN) {
            controller.hide(WindowInsetsCompat.Type.statusBars());
            return;
        }

        controller.show(WindowInsetsCompat.Type.statusBars());
        controller.setAppearanceLightStatusBars(shown == STATUS_BAR_DARK || (shown == STATUS_BAR_AUTO && !HaylenSystemState.isDark(getResources().getConfiguration())));
    }

    // A hidden navigation bar shows over the app for a while after a swipe from the bottom or a side, and a second swipe acts.
    private void applyNavigationBar() {
        Window window = getWindow();
        WindowInsetsControllerCompat controller = WindowCompat.getInsetsController(window, window.getDecorView());
        Boolean applied = state().navigationBarVisible;
        boolean visible = applied == null ? launchedNavigationBar : applied;
        if (visible) {
            controller.show(WindowInsetsCompat.Type.navigationBars());
        } else {
            controller.hide(WindowInsetsCompat.Type.navigationBars());
        }
    }

    // The deferred gestures keep the back gesture off the lower part of the side edges, where the thumbs hold the controls of a game. The band at the bottom of the window covers both side edges and is as tall as Android allows on each edge.
    private void excludeBackGesture() {
        View view = getWindow().getDecorView();
        if (state().systemGestures != SYSTEM_GESTURES_DEFERRED) {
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
        HaylenOpenedFiles.clear(intent);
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
        if (hasFocus) {
            applyPointer();
            applySystemBars();
        }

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
            nativeTouchpadScroll(scroll.phase(), scroll.x(), scroll.y(), scroll.deltaX(), scroll.deltaY(), event.getEventTimeNanos());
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

    @Override
    protected void onResume() {
        super.onResume();
        accessibility.resume();
    }

    // The activity leaves the engine inside `GameActivity`, which ends the app unless a plugin holds the engine or the activity relaunches, while the bridge, the text input and the listeners it may still use are attached. The plugins hear of it next, and the views they left over the app go with the activity.
    @Override
    protected void onDestroy() {
        super.onDestroy();
        HaylenPlugins.activityDestroyed(this);
        overlays.removeAll();
        HaylenNativeViews.detach(this);
        HaylenFrameTransactions.detach(mSurfaceView);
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

    // A controller connects as soon as Android adds it, with its name, while remotes and keyboards stay keys, and so does a device that Android only lists as a controller.
    @Override
    public void onInputDeviceAdded(int deviceId) {
        InputDevice device = InputDevice.getDevice(deviceId);
        if (device == null || !HaylenGamepads.isListed(device)) {
            return;
        }

        if (!HaylenGamepads.isController(device)) {
            nativeControllerRefused(deviceId);
        } else {
            nativeControllerAdded(deviceId, device.getName().getBytes(StandardCharsets.UTF_8), device.getVendorId(), device.getProductId(), HaylenGamepads.keys(device), HaylenGamepads.axes(device), HaylenGamepads.hasAnalogTriggers(device));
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
        state().orientation = value == 0 ? ActivityInfo.SCREEN_ORIENTATION_SENSOR_LANDSCAPE : value == 1 ? ActivityInfo.SCREEN_ORIENTATION_SENSOR_PORTRAIT : ActivityInfo.SCREEN_ORIENTATION_FULL_SENSOR;
        HaylenActivity activity = HaylenBridge.activity();
        if (activity != null) {
            activity.runOnUiThread(activity::applyOrientation);
        }
    }

    // Called from the frame thread of the engine with the value of `Window::StatusBar`, which follows the order of the names in `STATUS_BARS`.
    static void setStatusBar(int value) {
        state().statusBar = value;
        HaylenActivity activity = HaylenBridge.activity();
        if (activity != null) {
            activity.runOnUiThread(activity::applyStatusBar);
        }
    }

    // Called from the frame thread of the engine when the app shows or hides the navigation bar.
    static void setNavigationBarVisible(boolean visible) {
        state().navigationBarVisible = visible;
        HaylenActivity activity = HaylenBridge.activity();
        if (activity != null) {
            activity.runOnUiThread(activity::applyNavigationBar);
        }
    }

    // Called from the frame thread of the engine with the value of `Window::SystemGestures`.
    static void setSystemGestures(int value) {
        state().systemGestures = value;
        HaylenActivity activity = HaylenBridge.activity();
        if (activity != null) {
            activity.runOnUiThread(activity::excludeBackGesture);
        }
    }

    // Called from the frame thread of the engine when the app keeps the screen on or leaves it to the system.
    static void keepScreenOn(boolean value) {
        state().screenKeptOn = value;
        HaylenActivity activity = HaylenBridge.activity();
        if (activity != null) {
            activity.runOnUiThread(activity::applyScreenKeptOn);
        }
    }

    // Called from the frame thread of the engine whenever the app starts or stops taking the back button, which it takes while it captures back or edits a text field. The back callback takes back while it is enabled, and otherwise Android leaves the app with its predictive back animation.
    static void captureBack(boolean captured) {
        state().backCaptured = captured;
        HaylenActivity activity = HaylenBridge.activity();
        if (activity != null) {
            activity.runOnUiThread(() -> activity.backCallback.setEnabled(state().backCaptured));
        }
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

    // Sets the variables of the development environment of the intent in the environment of the process before the engine loads, as the desktops start the process with them. Only a debuggable app reads them, as it reads the address of the development server.
    private void setDevelopmentEnvironment() {
        String[] variables = getIntent().getStringArrayExtra(ENVIRONMENT_EXTRA);
        if (variables == null || (getApplicationInfo().flags & ApplicationInfo.FLAG_DEBUGGABLE) == 0) {
            return;
        }

        for (String variable : variables) {
            int equals = variable.indexOf('=');
            if (equals <= 0) {
                Log.e(TAG, "The variable \"" + variable + "\" of the development environment has no name, so the app runs without it.");
                continue;
            }

            String name = variable.substring(0, equals);
            try {
                Os.setenv(name, variable.substring(equals + 1), true);
            } catch (ErrnoException error) {
                Log.e(TAG, "The variable \"" + name + "\" of the development environment could not be set, so the app runs without it: " + error.getMessage() + ".");
            }
        }
    }

    // Called from the frame thread of the engine when an app starts, with the launch arguments of the intent that started the activity, such as those of `adb shell am start --esa dev.haylen.arguments`.
    static byte[][] launchArguments() {
        String[] arguments = state().launchArguments;
        byte[][] encoded = new byte[arguments.length][];
        for (int index = 0; index < arguments.length; index++) {
            encoded[index] = arguments[index].getBytes(StandardCharsets.UTF_8);
        }

        return encoded;
    }

    // Called from the frame thread of the engine when an app starts, with the graphics API that the intent names, or nothing.
    static byte[] graphicsApi() {
        String name = state().graphicsApi;
        return name == null ? new byte[0] : name.getBytes(StandardCharsets.UTF_8);
    }

    // Called from the native side of `GameActivity` on the main thread while the activity is destroyed, which keeps the app that runs when the system makes the activity again at once.
    static boolean isRelaunching(Activity activity) {
        return activity.isChangingConfigurations();
    }

    // Called by `HaylenLinkActivity` on the main thread while no activity runs.
    static void keepLink(Intent link) {
        state().pendingLink = link;
    }

    private static State state() {
        return HaylenProcess.get().activity();
    }

    // A link or a notification that reaches the running app, which becomes the intent of the activity before the plugins hear of it.
    void receiveIntent(Intent intent) {
        setIntent(intent);
        reportLink(this, intent);
        HaylenPlugins.newIntent(intent);
    }

    // A link that opens the app reaches it as `linkOpened`, and a file that opens it as `fileOpened` once its copy is complete, while the other intents, such as the taps of notifications, reach only the plugins.
    private static void reportLink(Context context, Intent intent) {
        if (HaylenOpenedFiles.holds(intent)) {
            HaylenOpenedFiles.copy(context.getApplicationContext(), intent);
            return;
        }

        if (Intent.ACTION_VIEW.equals(intent.getAction()) && intent.getData() != null) {
            nativeLink(intent.getData().toString().getBytes(StandardCharsets.UTF_8));
        }
    }

    // Shows the cursor of the app on the surface and captures the pointer in the mode `locked`, on the main thread.
    void applyPointer() {
        HaylenPointer.apply(mSurfaceView);
    }

    HaylenOverlayLayer overlays() {
        return overlays;
    }

    View surface() {
        return mSurfaceView;
    }

    HaylenAccessibilityTree accessibilityTree() {
        return accessibilityTree;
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
    HaylenRuntimeRequirements requirements() {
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
    static boolean isTelevision(Context context) {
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

        // Android gathers the samples of a finger until the next refresh and hands them over from the main thread, while the frame thread of the app starts its frame at that same refresh, so whether a frame saw them would be a race. Each sample of a press therefore comes at once, and the engine places the finger at the time of each frame, as Android does for its own views.
        @Override
        public boolean dispatchTouchEvent(MotionEvent event) {
            if (event.getActionMasked() == MotionEvent.ACTION_DOWN) {
                requestUnbufferedDispatch(event);
            }

            return super.dispatchTouchEvent(event);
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

    private static native void nativeControllerAdded(int deviceId, byte[] name, int vendorId, int productId, int keys, float[] axes, boolean analogTriggers);

    private static native void nativeControllerRefused(int deviceId);

    private static native void nativeControllerRemoved(int deviceId);

    private static native void nativeTelevision(boolean television);

    private static native void nativeScreenRound(boolean round);

    private static native void nativeLowMemory(boolean critical);

    // Reports the `file` URL of the copy of a file that opened the app, from the thread that copied it.
    static void reportOpenedFile(String url) {
        nativeLink(url.getBytes(StandardCharsets.UTF_8));
    }

    private static native void nativeLink(byte[] url);

    // Takes a phase of `HaylenTouchpadSwipe`, the place of the fingers in pixels of the window and the distance in points.
    private static native void nativeTouchpadScroll(int phase, float x, float y, float deltaX, float deltaY, long nanoseconds);

    private static native void nativeKeyboard(int x, int y, int width, int height);

    private static native void nativeDensity(float density);

    private static native void nativeOrientation(boolean portrait);

    private static native void nativeBack();

    private static native void nativeBackKey(boolean down);
}
