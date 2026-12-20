package dev.haylen;

import android.content.ComponentCallbacks;
import android.content.Context;
import android.content.res.Configuration;
import android.os.LocaleList;
import java.nio.charset.StandardCharsets;
import org.json.JSONArray;

// Tells the engine of the process the state of the system from the moment the native library loads until the process ends, with or without an activity, such as for an app that a car display starts: the displays, the theme, the languages, the battery, the power saving, the thermal status and the time zone. The configuration of the application reports the changes of the theme, the languages and the displays.
final class HaylenSystemState implements ComponentCallbacks {
    private final Context application;
    private final HaylenDisplays displays;
    private final HaylenBattery battery;
    private final HaylenPowerSaving powerSaving;
    private final HaylenThermalState thermalState;
    private final HaylenTimeZone timeZone;

    HaylenSystemState(Context application) {
        this.application = application;
        displays = new HaylenDisplays(application);
        battery = new HaylenBattery(application);
        powerSaving = new HaylenPowerSaving(application);
        thermalState = new HaylenThermalState(application);
        timeZone = new HaylenTimeZone(application);
    }

    // Reports everything once and follows the changes from the main thread.
    void register() {
        reportConfiguration(application.getResources().getConfiguration());
        battery.register();
        powerSaving.register();
        thermalState.register();
        timeZone.register();
        displays.register();
        application.registerComponentCallbacks(this);
    }

    // Reports the displays again once an activity comes or goes, or its window moves to another display, so the engine knows which display shows the window.
    void reportDisplays() {
        displays.report();
    }

    @Override
    public void onConfigurationChanged(Configuration configuration) {
        reportConfiguration(configuration);
        displays.report();
    }

    // Android 14 and later never call it, and the activity hears of the memory that runs low through the levels of its trims, so it does nothing, as the deprecation of the callback asks.
    @Deprecated
    @Override
    public void onLowMemory() {}

    static boolean isDark(Configuration configuration) {
        return (configuration.uiMode & Configuration.UI_MODE_NIGHT_MASK) == Configuration.UI_MODE_NIGHT_YES;
    }

    private static void reportConfiguration(Configuration configuration) {
        nativeTheme(isDark(configuration));
        nativeLanguages(readLanguages(configuration));
    }

    // The locales of the configuration are the languages the person prefers, or the language that the settings of Android 13 and later give the app alone, as a JSON array of tags.
    private static byte[] readLanguages(Configuration configuration) {
        LocaleList locales = configuration.getLocales();
        JSONArray languages = new JSONArray();
        for (int index = 0; index < locales.size(); ++index) {
            languages.put(locales.get(index).toLanguageTag());
        }

        return languages.toString().getBytes(StandardCharsets.UTF_8);
    }

    private static native void nativeTheme(boolean dark);

    private static native void nativeLanguages(byte[] languages);
}
