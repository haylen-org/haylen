package dev.haylen;

import android.app.ActivityManager;
import android.content.Context;
import android.content.pm.PackageManager;
import android.os.Build;
import android.view.ViewConfiguration;
import java.nio.charset.StandardCharsets;
import java.util.HashMap;
import java.util.Map;
import org.json.JSONObject;

// What Android tells about the device, which `android::System` of the native side reads.
final class HaylenSystem {
    // The feature of the devices with the spatial APIs of Android XR, which the SDK does not name yet: https://developer.android.com/reference/androidx/xr/runtime/manifest/ManifestFeature.
    private static final String XR_SPATIAL_FEATURE = "android.software.xr.api.spatial";

    private HaylenSystem() {}

    // Called from the frame thread of the engine when the first app of the process starts, with what Android tells about the device as the JSON that `android::DeviceInfo` reads. A watch and a car declare the hardware of Wear OS and of Android Automotive OS, a headset declares the spatial APIs of Android XR or the head tracking of a VR device, a maker may set how a finger flings and drags, which goes over in points of the screen, a tablet is a device whose smallest screen side has the 600 dp that the tablet layouts of Android start at, the processor has a name from Android 12 on, and a value that the device reports as `Build.UNKNOWN` stays unknown.
    static byte[] info() {
        Context context = HaylenEngine.context();
        ActivityManager.MemoryInfo memory = new ActivityManager.MemoryInfo();
        context.getSystemService(ActivityManager.class).getMemoryInfo(memory);
        ViewConfiguration touch = ViewConfiguration.get(context);
        float density = context.getResources().getDisplayMetrics().density;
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
        info.put("scrollFriction", ViewConfiguration.getScrollFriction());
        info.put("touchSlop", touch.getScaledTouchSlop() / density);
        info.put("minimumFlingSpeed", touch.getScaledMinimumFlingVelocity() / density);
        info.put("maximumFlingSpeed", touch.getScaledMaximumFlingVelocity() / density);
        info.put("watch", context.getPackageManager().hasSystemFeature(PackageManager.FEATURE_WATCH));
        info.put("car", context.getPackageManager().hasSystemFeature(PackageManager.FEATURE_AUTOMOTIVE));
        info.put("headset", isHeadset(context.getPackageManager()));
        info.put("television", HaylenActivity.isTelevision(context));
        info.put("tablet", context.getResources().getConfiguration().smallestScreenWidthDp >= 600);
        return new JSONObject(info).toString().getBytes(StandardCharsets.UTF_8);
    }

    private static boolean isHeadset(PackageManager features) {
        return features.hasSystemFeature(XR_SPATIAL_FEATURE) || features.hasSystemFeature(PackageManager.FEATURE_VR_HEADTRACKING);
    }
}
