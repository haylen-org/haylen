package dev.haylen;

import android.media.AudioDeviceInfo;
import android.media.AudioManager;
import android.os.Build;
import java.nio.charset.StandardCharsets;

// The route of the audio output. Android plays the media of apps on the headphones or the headset that the person connected rather than on the speakers of the device. A device of Bluetooth A2DP names no kind, since it may be a speaker as well as a pair of headphones, so a route with one is unknown, while Android 12 and later name the headsets and the speakers of Bluetooth LE.
final class HaylenAudioRoute {
    private HaylenAudioRoute() {}

    // Called from the frame thread when the audio starts, when the app becomes active and whenever the route changes, and answers `connected`, `disconnected` or `unknown`.
    static byte[] headphones() {
        return findHeadphones().getBytes(StandardCharsets.UTF_8);
    }

    private static String findHeadphones() {
        AudioManager manager = HaylenEngine.context().getSystemService(AudioManager.class);
        boolean headphones = false;
        for (AudioDeviceInfo device : manager.getDevices(AudioManager.GET_DEVICES_OUTPUTS)) {
            int type = device.getType();
            if (type == AudioDeviceInfo.TYPE_BLUETOOTH_A2DP) {
                return "unknown";
            }

            headphones = headphones || isHeadphones(type);
        }

        return headphones ? "connected" : "disconnected";
    }

    private static boolean isHeadphones(int type) {
        switch (type) {
            case AudioDeviceInfo.TYPE_WIRED_HEADPHONES:
            case AudioDeviceInfo.TYPE_WIRED_HEADSET:
            case AudioDeviceInfo.TYPE_USB_HEADSET:
                return true;
            default:
                return Build.VERSION.SDK_INT >= Build.VERSION_CODES.S && type == AudioDeviceInfo.TYPE_BLE_HEADSET;
        }
    }
}
