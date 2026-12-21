package dev.haylen.plugin;

import android.content.Intent;
import android.content.res.Configuration;
import android.os.Bundle;
import androidx.appcompat.app.AppCompatActivity;
import org.json.JSONObject;

// The native part of a plugin on Android. The runtime creates one instance of the class of every plugin that `haylen-plugins.json` of the APK assets lists when the process starts, starts it with the context of the plugin in load order, and then hands it the events of the activity on the main thread. Android ends a process without telling it, so a plugin has no stop and keeps nothing that the end of the process would lose.
public abstract class HaylenPlugin {
    // Runs once per process, before `Application.onCreate` finishes, where the plugin adds its handlers and screens and sets up its SDKs. A plugin whose start throws is logged and left out, with the handlers and screens it added, so the app runs without its native part.
    public abstract void start(HaylenPluginContext context) throws Exception;

    // Runs before the activity starts, which is when it takes the Activity Result launchers of the plugins, added under stable keys so the results that arrive after a recreation or the end of the process reach them.
    public void onActivityCreated(AppCompatActivity activity, Bundle savedInstanceState) {}

    public void onActivityStarted(AppCompatActivity activity) {}

    public void onActivityResumed(AppCompatActivity activity) {}

    public void onActivityPaused(AppCompatActivity activity) {}

    public void onActivityStopped(AppCompatActivity activity) {}

    // The activity removes the views that the plugin placed over the app after this returns.
    public void onActivityDestroyed(AppCompatActivity activity) {}

    // The activity already holds the new intent, so `getIntent` returns it too.
    public void onNewIntent(Intent intent) {}

    public void onConfigurationChanged(Configuration configuration) {}

    public void onWindowFocusChanged(boolean hasFocus) {}

    public void onTrimMemory(int level) {}

    // Receives every error that stops the app as `{message, file, line, traceback, frames}`, where `frames` lists `{source, line, function, kind}` from the innermost call outward.
    public void onAppError(JSONObject error) {}
}
