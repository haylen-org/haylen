package dev.haylen;

import android.media.AudioDeviceInfo;
import android.media.AudioManager;
import android.os.Build;

// The route of the audio output. Android plays the media of apps on the headphones or the headset that the person connected rather than on the speakers of the device, so headphones play the output while any of them is connected.
final class HaylenAudioRoute {
    private HaylenAudioRoute() {}

    // Called from the frame thread when the audio starts, when the app becomes active and whenever the route changes.
    static boolean hasHeadphones() {
        AudioManager manager = HaylenEngine.context().getSystemService(AudioManager.class);
        for (AudioDeviceInfo device : manager.getDevices(AudioManager.GET_DEVICES_OUTPUTS)) {
            if (isHeadphones(device.getType())) {
                return true;
            }
        }

        return false;
    }

    private static boolean isHeadphones(int type) {
        switch (type) {
            case AudioDeviceInfo.TYPE_WIRED_HEADPHONES:
            case AudioDeviceInfo.TYPE_WIRED_HEADSET:
            case AudioDeviceInfo.TYPE_BLUETOOTH_A2DP:
            case AudioDeviceInfo.TYPE_USB_HEADSET:
                return true;
            default:
                return Build.VERSION.SDK_INT >= Build.VERSION_CODES.S && type == AudioDeviceInfo.TYPE_BLE_HEADSET;
        }
    }
}
