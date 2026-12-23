// Android library module of the Home Watch plugin, which answers the Wear OS app of the plugin from the app of the phone. The Android backend copies it into `plugins/home-watch/` of the Android project that it generates for Haylen Home, whose app module depends on it. The `haylen-plugin-api` library brings the faces that the plugin speaks, and the Wear OS services of Google Play bring the data layer, the one way in which a phone and its watch reach each other.
plugins {
    id("com.android.library")
}

android {
    namespace = "com.haylen.plugins.homewatch"
    compileSdk {
        version = release(37) {
            minorApiLevel = 2
        }
    }

    defaultConfig {
        minSdk = 27
    }

    compileOptions {
        sourceCompatibility = JavaVersion.VERSION_17
        targetCompatibility = JavaVersion.VERSION_17
    }
}

// The Android project of the app gives every module the engine version it builds with.
val haylenEngineVersion = extra["haylenEngineVersion"] as String

dependencies {
    implementation("dev.haylen:haylen-plugin-api:$haylenEngineVersion")
    implementation("com.google.android.gms:play-services-wearable:20.0.1")
}
