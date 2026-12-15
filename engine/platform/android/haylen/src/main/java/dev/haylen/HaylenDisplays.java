package dev.haylen;

import android.app.Activity;
import android.content.Context;
import android.graphics.Insets;
import android.hardware.display.DisplayManager;
import android.os.Build;
import android.os.Handler;
import android.os.Looper;
import android.view.Display;
import android.view.Surface;
import android.view.WindowInsets;
import java.nio.charset.StandardCharsets;
import org.json.JSONArray;
import org.json.JSONException;
import org.json.JSONObject;

// Tells the engine the displays of the device through the display manager, which reports when a display connects, disconnects or changes, such as an external display, a cast screen or a secondary screen, and which display shows the activity, or none while no activity runs. Each display has its own points from its top left corner, in density-independent pixels. It follows the displays for the whole process.
final class HaylenDisplays implements DisplayManager.DisplayListener {
    // The display of the window while no activity shows the app.
    private static final int NO_WINDOW = -1;

    private final Context context;
    private final DisplayManager manager;

    HaylenDisplays(Context context) {
        this.context = context;
        manager = context.getSystemService(DisplayManager.class);
    }

    void register() {
        manager.registerDisplayListener(this, new Handler(Looper.getMainLooper()));
        report();
    }

    @Override
    public void onDisplayAdded(int displayId) {
        report();
    }

    @Override
    public void onDisplayRemoved(int displayId) {
        report();
    }

    @Override
    public void onDisplayChanged(int displayId) {
        report();
    }

    @SuppressWarnings("deprecation")
    private static int getWindowDisplay(Activity activity) {
        if (activity == null) {
            return NO_WINDOW;
        }

        Display display = Build.VERSION.SDK_INT >= Build.VERSION_CODES.R ? activity.getDisplay() : activity.getWindowManager().getDefaultDisplay();
        return display.getDisplayId();
    }

    void report() {
        HaylenActivity activity = HaylenBridge.activity();
        int windowDisplay = getWindowDisplay(activity);
        try {
            JSONArray list = new JSONArray();
            for (Display display : manager.getDisplays()) {
                list.put(describe(display, activity, windowDisplay));
            }

            nativeDisplays(list.toString().getBytes(StandardCharsets.UTF_8), windowDisplay);
        } catch (JSONException exception) {
            throw new IllegalStateException("The displays could not be described.", exception);
        }
    }

    // The modes of a display give its pixels in its natural orientation, which a quarter turn swaps. The work area of the display of the activity leaves out the bars of the system where Android reports them.
    private JSONObject describe(Display display, Activity activity, int windowDisplay) throws JSONException {
        float density = context.createDisplayContext(display).getResources().getDisplayMetrics().density;
        Display.Mode current = display.getMode();
        boolean turned = display.getRotation() == Surface.ROTATION_90 || display.getRotation() == Surface.ROTATION_270;
        float width = (turned ? current.getPhysicalHeight() : current.getPhysicalWidth()) / density;
        float height = (turned ? current.getPhysicalWidth() : current.getPhysicalHeight()) / density;
        float left = 0;
        float top = 0;
        float right = 0;
        float bottom = 0;
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R && display.getDisplayId() == windowDisplay) {
            Insets bars = activity.getWindowManager().getMaximumWindowMetrics().getWindowInsets().getInsets(WindowInsets.Type.systemBars());
            left = bars.left / density;
            top = bars.top / density;
            right = bars.right / density;
            bottom = bars.bottom / density;
        }

        JSONArray modes = new JSONArray();
        for (Display.Mode mode : display.getSupportedModes()) {
            modes.put(new JSONArray().put(mode.getPhysicalWidth()).put(mode.getPhysicalHeight()).put(mode.getRefreshRate()));
        }

        return new JSONObject()
            .put("id", String.valueOf(display.getDisplayId()))
            .put("name", display.getName())
            .put("width", width)
            .put("height", height)
            .put("workArea", new JSONArray().put(left).put(top).put(width - left - right).put(height - top - bottom))
            .put("scale", density)
            .put("refreshRate", display.getRefreshRate())
            .put("primary", display.getDisplayId() == Display.DEFAULT_DISPLAY)
            .put("modes", modes);
    }

    private static native void nativeDisplays(byte[] json, int windowDisplay);
}
