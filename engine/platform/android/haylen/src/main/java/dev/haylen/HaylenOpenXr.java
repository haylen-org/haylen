package dev.haylen;

import android.content.Context;
import android.content.pm.PackageManager;
import android.os.Build;

// How Android XR started an app that reaches OpenXR, which the manifest of the app declares with the property `android.window.PROPERTY_XR_ACTIVITY_START_MODE` that `platforms.android.xrStart` of `haylen.json` writes: as a panel in a space that the system manages, whose immersive sessions show through a spatial container of OpenXR, or immersive.
final class HaylenOpenXr {
    private static final String START_MODE = "android.window.PROPERTY_XR_ACTIVITY_START_MODE";
    private static final String PANEL = "XR_ACTIVITY_START_MODE_FULL_SPACE_MANAGED";

    private HaylenOpenXr() {}

    // Called from the frame thread when the app first reaches OpenXR. Android reads the properties of a manifest from Android 12, and Android XR runs on later versions.
    static boolean startsAsPanel() {
        if (Build.VERSION.SDK_INT < Build.VERSION_CODES.S) {
            return false;
        }

        Context context = HaylenEngine.context();
        try {
            PackageManager.Property property = context.getPackageManager().getProperty(START_MODE, context.getPackageName());
            return property.isString() && PANEL.equals(property.getString());
        } catch (PackageManager.NameNotFoundException missing) {
            return false;
        }
    }
}
