package dev.haylen;

import android.content.Context;
import android.content.Intent;
import android.content.pm.ComponentInfo;
import android.content.pm.PackageInfo;
import android.content.pm.PackageManager;
import android.content.pm.ProviderInfo;
import android.content.pm.ResolveInfo;
import android.content.pm.ServiceInfo;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.util.Log;
import androidx.annotation.RequiresApi;
import dev.haylen.plugin.HaylenFailure;
import dev.haylen.plugin.HaylenRequirements;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.Collections;
import java.util.HashSet;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Map;
import java.util.Set;

// The requirements of a plugin or of the engine, read from the merged manifest of the app, which the process reads once, and logged once per owner and requirement.
final class HaylenRuntimeRequirements implements HaylenRequirements {
    private static final String TAG = "haylen";
    private static final int PACKAGE_FLAGS = PackageManager.GET_PERMISSIONS | PackageManager.GET_ACTIVITIES | PackageManager.GET_SERVICES | PackageManager.GET_PROVIDERS | PackageManager.GET_META_DATA;

    // The requirements of the process, which `HaylenProcess` keeps: the merged manifest, which stays the same while the process lives, so it is read once, and what was logged, by owner and requirement, so each one logs once.
    static final class State {
        private PackageInfo packageInfo;
        private final Set<String> logged = Collections.synchronizedSet(new HashSet<>());
    }

    private final Context context;
    private final String owner;

    // The owner names what needs the requirements at the start of a sentence, such as `The plugin "share-sheet"`.
    HaylenRuntimeRequirements(Context context, String owner) {
        this.context = context.getApplicationContext();
        this.owner = owner;
    }

    @Override
    public boolean hasPermission(String name) {
        String[] requested = readPackage().requestedPermissions;
        return requested != null && Arrays.asList(requested).contains(name);
    }

    @Override
    public boolean isGranted(String name) {
        return context.checkSelfPermission(name) == PackageManager.PERMISSION_GRANTED;
    }

    @Override
    public boolean hasClass(String name) {
        try {
            Class.forName(name, false, context.getClassLoader());
            return true;
        } catch (ClassNotFoundException | LinkageError error) {
            return false;
        }
    }

    @Override
    public boolean hasMetaData(String name) {
        Bundle metaData = readPackage().applicationInfo.metaData;
        return metaData != null && metaData.containsKey(name);
    }

    @Override
    public boolean hasActivity(String className) {
        return declares(readPackage().activities, className);
    }

    @Override
    public boolean hasService(String className) {
        return declares(readPackage().services, className);
    }

    // Whether the merged manifest declares a service of the foreground service type, such as `ServiceInfo.FOREGROUND_SERVICE_TYPE_MEDIA_PLAYBACK`, whose types Android 10 and later record.
    @RequiresApi(Build.VERSION_CODES.Q)
    boolean hasServiceOfType(int type) {
        ServiceInfo[] services = readPackage().services;
        for (int index = 0; services != null && index < services.length; ++index) {
            if ((services[index].getForegroundServiceType() & type) != 0) {
                return true;
            }
        }

        return false;
    }

    @Override
    public boolean hasProvider(String authority) {
        ProviderInfo[] providers = readPackage().providers;
        for (int index = 0; providers != null && index < providers.length; ++index) {
            if (providers[index].authority != null && Arrays.asList(providers[index].authority.split(";")).contains(authority)) {
                return true;
            }
        }

        return false;
    }

    @Override
    public boolean handlesScheme(String scheme) {
        Intent view = new Intent(Intent.ACTION_VIEW, Uri.parse(scheme + "://")).addCategory(Intent.CATEGORY_BROWSABLE).setPackage(context.getPackageName());
        return !queryActivities(view).isEmpty();
    }

    @Override
    public void require(Requirement... requirements) throws HaylenFailure {
        List<Requirement> missing = new ArrayList<>();
        for (Requirement requirement : requirements) {
            if (!has(requirement)) {
                missing.add(requirement);
            }
        }

        if (missing.isEmpty()) {
            return;
        }

        List<Map<String, Object>> data = new ArrayList<>();
        for (Requirement requirement : missing) {
            report(requirement, Log.WARN, "the calls that need it fail with the code \"unsupported\"");
            data.add(toMap(requirement));
        }

        throw new HaylenFailure(owner + " needs " + describe(missing) + ", which the app lacks.", "unsupported", Collections.singletonMap("missing", data));
    }

    // The descriptions of the requirements as one list of a sentence, such as "a, b and c".
    static String describe(List<Requirement> requirements) {
        List<String> descriptions = new ArrayList<>();
        for (Requirement requirement : requirements) {
            descriptions.add(requirement.description());
        }

        if (descriptions.size() == 1) {
            return descriptions.get(0);
        }

        String leading = String.join(", ", descriptions.subList(0, descriptions.size() - 1));
        return leading + " and " + descriptions.get(descriptions.size() - 1);
    }

    // Logs once per process what the owner needs, what happens without it and how to add it.
    void report(Requirement requirement, int priority, String consequence) {
        if (HaylenProcess.get().requirements().logged.add(owner + "\n" + requirement.kind().label() + "\n" + requirement.name())) {
            Log.println(priority, TAG, owner + " needs " + requirement.description() + ", which the app lacks, so " + consequence + ". " + requirement.instructions());
        }
    }

    private boolean has(Requirement requirement) {
        return switch (requirement.kind()) {
            case PERMISSION -> hasPermission(requirement.name());
            case CLASS -> hasClass(requirement.name());
            case META_DATA -> hasMetaData(requirement.name());
            case ACTIVITY -> hasActivity(requirement.name());
            case SERVICE -> hasService(requirement.name());
            case PROVIDER -> hasProvider(requirement.name());
            case URL_SCHEME -> handlesScheme(requirement.name());
        };
    }

    // A missing requirement as the data of a failure, `{kind, name, file, snippet}`.
    private static Map<String, Object> toMap(Requirement requirement) {
        Map<String, Object> map = new LinkedHashMap<>();
        map.put("kind", requirement.kind().label());
        map.put("name", requirement.name());
        map.put("file", requirement.file());
        map.put("snippet", requirement.snippet());
        return map;
    }

    private static boolean declares(ComponentInfo[] components, String className) {
        for (int index = 0; components != null && index < components.length; ++index) {
            if (components[index].name.equals(className)) {
                return true;
            }
        }

        return false;
    }

    private PackageInfo readPackage() {
        State state = HaylenProcess.get().requirements();
        synchronized (state) {
            if (state.packageInfo == null) {
                state.packageInfo = queryPackage();
            }

            return state.packageInfo;
        }
    }

    // Android 13 takes the flags of package queries as objects and deprecates the integer flags, which older versions take alone.
    private PackageInfo queryPackage() {
        PackageManager manager = context.getPackageManager();
        try {
            if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU) {
                return manager.getPackageInfo(context.getPackageName(), PackageManager.PackageInfoFlags.of(PACKAGE_FLAGS));
            }

            // Only Android 12L and older reach the integer flags, below the check of Android 13.
            @SuppressWarnings("deprecation")
            PackageInfo info = manager.getPackageInfo(context.getPackageName(), PACKAGE_FLAGS);
            return info;
        } catch (PackageManager.NameNotFoundException error) {
            throw new IllegalStateException("The package of the app is not installed.", error);
        }
    }

    private List<ResolveInfo> queryActivities(Intent intent) {
        PackageManager manager = context.getPackageManager();
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU) {
            return manager.queryIntentActivities(intent, PackageManager.ResolveInfoFlags.of(0));
        }

        // Only Android 12L and older reach the integer flags, below the check of Android 13.
        @SuppressWarnings("deprecation")
        List<ResolveInfo> activities = manager.queryIntentActivities(intent, 0);
        return activities;
    }
}
