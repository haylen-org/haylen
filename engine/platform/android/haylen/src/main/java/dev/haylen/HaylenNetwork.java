package dev.haylen;

import android.Manifest;
import android.content.Context;
import android.content.pm.PackageManager;
import android.net.ConnectivityManager;
import android.net.Network;
import android.os.Build;
import dev.haylen.plugin.HaylenRequirements;
import java.nio.charset.StandardCharsets;

// Tells the engine whether the device has a network, when the app starts and whenever the default network comes or goes.
final class HaylenNetwork extends ConnectivityManager.NetworkCallback {
    private final ConnectivityManager manager;

    HaylenNetwork(Context context) {
        manager = context.getSystemService(ConnectivityManager.class);
    }

    // The callback only speaks when a default network exists, so the state it starts from is reported first.
    void register() {
        nativeNetwork(manager.getActiveNetwork() != null);
        manager.registerDefaultNetworkCallback(this);
    }

    void unregister() {
        manager.unregisterNetworkCallback(this);
    }

    @Override
    public void onAvailable(Network network) {
        nativeNetwork(true);
    }

    @Override
    public void onLost(Network network) {
        nativeNetwork(false);
    }

    // Called from any thread of the engine, such as a thread of the HTTP client whose request failed, and answers at once whether Android lets the app reach the local network, which an app that targets Android 17 reaches only with the permission `ACCESS_LOCAL_NETWORK`.
    static boolean isLocalNetworkAllowed() {
        Context context = HaylenEngine.context();
        if (Build.VERSION.SDK_INT < Build.VERSION_CODES.CINNAMON_BUN || context.getApplicationInfo().targetSdkVersion < Build.VERSION_CODES.CINNAMON_BUN) {
            return true;
        }

        return context.checkSelfPermission(Manifest.permission.ACCESS_LOCAL_NETWORK) == PackageManager.PERMISSION_GRANTED;
    }

    // Called from the frame thread of the engine when an app starts, with the sentence that the network errors of the engine end with while the app lacks the permission `INTERNET`, or nothing.
    static byte[] requirement() {
        if (new HaylenRuntimeRequirements(HaylenEngine.context(), "The engine").isGranted(Manifest.permission.INTERNET)) {
            return new byte[0];
        }

        HaylenRequirements.Requirement internet = HaylenRequirements.Requirement.permission(Manifest.permission.INTERNET);
        return ("The app lacks " + internet.description() + ", which network access needs on Android. " + internet.instructions()).getBytes(StandardCharsets.UTF_8);
    }

    private static native void nativeNetwork(boolean online);
}
