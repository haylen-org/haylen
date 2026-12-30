package dev.haylen;

import android.Manifest;
import android.os.Build;
import android.os.CombinedVibration;
import android.os.VibrationEffect;
import android.os.Vibrator;
import android.os.VibratorManager;
import android.util.Log;
import android.view.InputDevice;
import android.view.KeyEvent;
import android.view.MotionEvent;
import dev.haylen.plugin.HaylenRequirements;
import java.util.ArrayList;
import java.util.List;

// What `android::Gamepads` of the native side takes from the controllers themselves: whether a device is one, their vibrators, which it runs, and the kind of their triggers.
final class HaylenGamepads {
    // The drivers of fingerprint readers make their input devices through the `uinput` of Linux and name them after it, such as `uinput-egis`.
    private static final String READER_NAME = "uinput-";

    // The keys that the list of controllers knows and the bit of each one in its lines.
    private static final int DPAD_BIT = 11;
    private static final int[] KEYS = {
        KeyEvent.KEYCODE_BUTTON_A, KeyEvent.KEYCODE_BUTTON_B, KeyEvent.KEYCODE_BUTTON_X, KeyEvent.KEYCODE_BUTTON_Y,
        KeyEvent.KEYCODE_BACK, KeyEvent.KEYCODE_MENU, KeyEvent.KEYCODE_BUTTON_MODE, KeyEvent.KEYCODE_BUTTON_START,
        KeyEvent.KEYCODE_BUTTON_THUMBL, KeyEvent.KEYCODE_BUTTON_THUMBR, KeyEvent.KEYCODE_BUTTON_L1, KeyEvent.KEYCODE_BUTTON_R1,
        KeyEvent.KEYCODE_DPAD_UP, KeyEvent.KEYCODE_DPAD_DOWN, KeyEvent.KEYCODE_DPAD_LEFT, KeyEvent.KEYCODE_DPAD_RIGHT,
        KeyEvent.KEYCODE_BUTTON_SELECT, KeyEvent.KEYCODE_DPAD_CENTER, KeyEvent.KEYCODE_BUTTON_L2, KeyEvent.KEYCODE_BUTTON_R2,
        KeyEvent.KEYCODE_BUTTON_C, KeyEvent.KEYCODE_BUTTON_Z,
        KeyEvent.KEYCODE_BUTTON_1, KeyEvent.KEYCODE_BUTTON_2, KeyEvent.KEYCODE_BUTTON_3, KeyEvent.KEYCODE_BUTTON_4,
        KeyEvent.KEYCODE_BUTTON_5, KeyEvent.KEYCODE_BUTTON_6, KeyEvent.KEYCODE_BUTTON_7, KeyEvent.KEYCODE_BUTTON_8,
        KeyEvent.KEYCODE_BUTTON_9, KeyEvent.KEYCODE_BUTTON_10, KeyEvent.KEYCODE_BUTTON_11, KeyEvent.KEYCODE_BUTTON_12,
        KeyEvent.KEYCODE_BUTTON_13, KeyEvent.KEYCODE_BUTTON_14, KeyEvent.KEYCODE_BUTTON_15, KeyEvent.KEYCODE_BUTTON_16,
    };
    private static final int[] KEY_BITS = {0, 1, 2, 3, 4, 6, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 4, 0, 15, 16, 17, 18, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35};

    private HaylenGamepads() {}

    // Whether Android lists a device among the controllers, which it does for every device with a single button of one, such as the fingerprint reader of a phone.
    static boolean isListed(InputDevice device) {
        return device.supportsSource(InputDevice.SOURCE_GAMEPAD) || device.supportsSource(InputDevice.SOURCE_JOYSTICK);
    }

    // Whether a person can play with a device. Android gives a controller number only to a device that has the buttons of a controller together with a stick, a hat or a whole directional pad. A reader that announces every key there is gets a number too, so a device without a stick or a hat also tells itself apart by its name.
    static boolean isController(InputDevice device) {
        return device.getControllerNumber() > 0 && (device.supportsSource(InputDevice.SOURCE_JOYSTICK) || !device.getName().startsWith(READER_NAME));
    }

    // Whether the triggers of a controller report how far they are pressed, on one of the axes that Android gives them.
    static boolean hasAnalogTriggers(InputDevice device) {
        for (int axis : new int[] {MotionEvent.AXIS_LTRIGGER, MotionEvent.AXIS_RTRIGGER, MotionEvent.AXIS_BRAKE, MotionEvent.AXIS_GAS}) {
            if (device.getMotionRange(axis) != null) {
                return true;
            }
        }

        return false;
    }

    // The keys that a controller has, one bit for each, by which the list of controllers of the native side tells the models of one maker apart. The list counts the back and the menu key as the back and the start button, the middle of a directional pad as the first one and a hat as the whole pad, and a controller with one of the last four keys without a name as one with every key.
    static int keys(InputDevice device) {
        boolean[] present = device.hasKeys(KEYS);
        int keys = device.getMotionRange(MotionEvent.AXIS_HAT_X) != null ? 0xF << DPAD_BIT : 0;
        for (int index = 0; index < KEYS.length; index++) {
            if (present[index]) {
                keys |= KEY_BITS[index] < Integer.SIZE ? 1 << KEY_BITS[index] : -1;
            }
        }

        return keys;
    }

    // The axes of a controller as three numbers each: the axis, its lowest and its highest value.
    static float[] axes(InputDevice device) {
        List<InputDevice.MotionRange> ranges = new ArrayList<>();
        for (InputDevice.MotionRange range : device.getMotionRanges()) {
            if ((range.getSource() & InputDevice.SOURCE_CLASS_JOYSTICK) != 0) {
                ranges.add(range);
            }
        }

        float[] axes = new float[ranges.size() * 3];
        for (int index = 0; index < ranges.size(); index++) {
            InputDevice.MotionRange range = ranges.get(index);
            axes[index * 3] = range.getAxis();
            axes[index * 3 + 1] = range.getMin();
            axes[index * 3 + 2] = range.getMax();
        }

        return axes;
    }

    // Called from the frame thread of the engine with the low and the high frequency motors of a controller from 0 to 1, where both at 0 stop it. A controller with two vibrators gets one motor on each, one with a single vibrator gets the stronger motor, and a controller without one, or an app without the permission `VIBRATE`, which the log tells once, does nothing.
    static void rumble(int deviceId, float low, float high, long milliseconds) {
        HaylenActivity activity = HaylenBridge.activity();
        InputDevice device = InputDevice.getDevice(deviceId);
        if (activity == null || device == null) {
            return;
        }

        if (!activity.requirements().isGranted(Manifest.permission.VIBRATE)) {
            activity.requirements().report(HaylenRequirements.Requirement.permission(Manifest.permission.VIBRATE), Log.WARN, "\"input.rumble\" does nothing");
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
        // Only Android 11 and older reach the one vibrator, below the check of Android 12 in `rumble`.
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
}
