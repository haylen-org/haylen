package dev.haylen;

import android.Manifest;
import android.content.pm.ApplicationInfo;
import android.content.pm.PackageManager;
import android.os.Bundle;
import android.util.Log;
import androidx.activity.ComponentActivity;
import dev.haylen.plugin.HaylenRequirements;

// Hands the engine the ambient mode of the screen of a watch, from the source that the meta-data `dev.haylen.ambient` of the application names, which the library `haylen-wear` declares.
final class HaylenAmbient implements HaylenAmbientSource.Listener {
    private static final String SOURCE_META_DATA = "dev.haylen.ambient";

    // A watch whose app carries no source, or lacks the permission that the source holds the screen on with, keeps the app on its screen without an ambient mode of its own, and every other device has none.
    static void start(ComponentActivity activity) {
        if (!activity.getPackageManager().hasSystemFeature(PackageManager.FEATURE_WATCH)) {
            return;
        }

        String name = sourceName(activity);
        if (name == null) {
            return;
        }

        HaylenRuntimeRequirements requirements = new HaylenRuntimeRequirements(activity, "The ambient mode of the watch");
        if (!requirements.hasPermission(Manifest.permission.WAKE_LOCK)) {
            requirements.report(HaylenRequirements.Requirement.permission(Manifest.permission.WAKE_LOCK), Log.WARN, "the app stays on the screen of the watch without an ambient mode of its own");
            return;
        }

        createSource(activity, name).start(activity, new HaylenAmbient());
    }

    @Override
    public void onChanged(boolean active, boolean lowBit, boolean burnInProtection) {
        nativeChanged(active, lowBit, burnInProtection);
    }

    @Override
    public void onUpdate() {
        nativeUpdate();
    }

    private static String sourceName(ComponentActivity activity) {
        try {
            ApplicationInfo info = activity.getPackageManager().getApplicationInfo(activity.getPackageName(), PackageManager.GET_META_DATA);
            Bundle metaData = info.metaData;
            return metaData == null ? null : metaData.getString(SOURCE_META_DATA);
        } catch (PackageManager.NameNotFoundException exception) {
            throw new IllegalStateException(exception);
        }
    }

    private static HaylenAmbientSource createSource(ComponentActivity activity, String name) {
        try {
            Class<?> type = Class.forName(name, true, activity.getClassLoader());
            return type.asSubclass(HaylenAmbientSource.class).getDeclaredConstructor().newInstance();
        } catch (ReflectiveOperationException | ClassCastException error) {
            throw new IllegalStateException("The meta-data \"" + SOURCE_META_DATA + "\" names the class \"" + name + "\", which is no source of the ambient mode with a public constructor without parameters. Prepare the app again with \"haylen app prepare\".", error);
        }
    }

    private static native void nativeChanged(boolean active, boolean lowBit, boolean burnInProtection);

    private static native void nativeUpdate();
}
