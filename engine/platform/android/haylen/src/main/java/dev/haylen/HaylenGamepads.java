package dev.haylen;

import android.Manifest;
import android.os.Build;
import android.os.CombinedVibration;
import android.os.VibrationEffect;
import android.os.Vibrator;
import android.os.VibratorManager;
import android.util.Log;
import android.view.InputDevice;
import android.view.MotionEvent;
import dev.haylen.plugin.HaylenRequirements;

// What `android::Gamepads` of the native side takes from the controllers themselves: whether a device is one, their vibrators, which it runs, and the kind of their triggers.
final class HaylenGamepads {
    // The drivers of fingerprint readers make their input devices through the `uinput` of Linux and name them after it, such as `uinput-egis`.
    private static final String READER_NAME = "uinput-";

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
