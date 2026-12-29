# The engine reaches these classes from C++ by name, so R8 must keep them in minified app builds. The test `tools/tests/repository/test_android_keep_rules.py` fails on a class or a method that the runtime looks up and these rules do not keep.

-keep class dev.haylen.HaylenBridge {
    static void dispatch(long, byte[], byte[], byte[][], long[]);
    static void cancel(long);
    static void attachNative();
    static void deliver(byte[], byte[]);
}

-keep class dev.haylen.HaylenPlugins {
    static byte[] ids();
    static void stop();
}

-keep class dev.haylen.HaylenNativeViews {
    static void create(long, byte[], byte[], byte[], int, int, boolean, int);
    static void update(long, float[], float[], boolean, int, boolean, boolean);
    static void setParams(long, byte[]);
    static void pointer(long, byte[]);
    static void key(long, byte[]);
    static void typed(long, byte[]);
    static void focus(long, boolean);
    static void blur(long);
    static void release(long);
    static void openOverlay(long, int);
    static void updateOverlay(long, int, int, int, int, int, boolean);
    static void releaseOverlay(long);
    static void commit(float);
}

-keep class dev.haylen.HaylenFrameTransactions {
    static boolean isAvailable();
    static android.view.SurfaceControl$Transaction begin(int, int, int, int, boolean);
    static android.view.SurfaceControl child();
    static void hide();
}

-keep class dev.haylen.HaylenTextInput {
    static void edit(byte[]);
    static void finish();
    static void setVisibleFields(byte[]);
    static void submitForm();
    static void showEditMenu(byte[]);
    static void hideEditMenu();
}

-keep class dev.haylen.HaylenActivity {
    static void lockOrientation(int);
    static void setStatusBar(int);
    static void setNavigationBarVisible(boolean);
    static void setSystemGestures(int);
    static void keepScreenOn(boolean);
    static void captureBack(boolean);
    static byte[] developmentServer();
    static byte[][] launchArguments();
    static byte[] graphicsApi();
    static boolean isRelaunching(android.app.Activity);
}

-keep class dev.haylen.HaylenNetwork {
    static boolean isLocalNetworkAllowed();
    static byte[] requirement();
}

-keep class dev.haylen.HaylenSystem {
    static byte[] info();
}

-keep class dev.haylen.HaylenRuntimeVideoStream {
    static void released(java.lang.Runnable);
}

-keep class dev.haylen.HaylenClipboard {
    static byte[] set(byte[]);
    static byte[] text();
}

-keep class dev.haylen.HaylenFormatter {
    static byte[] formatNumber(byte[], double, int, int, int, byte[], boolean, int);
    static byte[] formatDate(byte[], long, int, int, boolean, int);
    static byte[] formatList(byte[], byte[], boolean);
    static boolean joinsWithOr();
    static boolean choosesGroupingDigits();
    static int[] calendar(byte[]);
    static byte[] monthName(byte[], int, boolean);
    static byte[] dayName(byte[], int, boolean);
    static byte[] dayPeriodName(byte[], int);
}

-keep class dev.haylen.HaylenGamepads {
    static void rumble(int, float, float, long);
}

-keep class dev.haylen.HaylenScreens {
    static void open(long, byte[], byte[], byte[], byte[][], long[], byte[], boolean);
    static void cancel(long);
}

-keep class dev.haylen.HaylenAccessibilityTree {
    static void update(byte[]);
    static void updateOutput(int, byte[]);
    static void announce(byte[], boolean);
}

-keep class dev.haylen.HaylenOutputs {
    static void open(int, int, byte[]);
    static void close(int);
}

-keep class dev.haylen.HaylenTurnScreen {
    static void show(int, int, int, int, int);
    static void hide();
}

-keep class dev.haylen.HaylenPointer {
    static void setCursor(int);
    static void setMode(int, boolean);
}

-keep class dev.haylen.HaylenAudioSession {
    static void apply(boolean, boolean, boolean, boolean);
    static boolean endInterruption();
}

-keep class dev.haylen.HaylenAudioRoute {
    static byte[] headphones();
}

-keep class dev.haylen.HaylenOpenXr {
    static boolean startsAsPanel();
}

-keep class dev.haylen.HaylenBackgroundAudio {
    static boolean isDeclared();
    static void setEnabled(boolean);
}

-keep class dev.haylen.HaylenRuntimeBackgroundTask {
    static void finished(long, boolean);
}

-keep class dev.haylen.HaylenBackgroundHolds {
    static boolean begin();
    static void end();
}

-keep class dev.haylen.HaylenMainThread {
    static void post(long);
}

# The HTTP transport of Varn resolves its Kotlin classes, their fields and methods by name.
-keep class com.varn.VarnHttp { *; }
-keep class com.varn.VarnHttp$Outcome { *; }
-keep class com.varn.NativeExchange { *; }

# The data views of Varn register the natives of their Java class by name from the library of the engine.
-keep class com.varn.VarnDataView { *; }

-keepclasseswithmembernames class dev.haylen.**, com.varn.** {
    native <methods>;
}
