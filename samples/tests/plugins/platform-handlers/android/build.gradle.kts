// Android library module of the plugin `platform-handlers`. The Android backend copies it into `plugins/platform-handlers/` of the Android project that it generates for the app, whose app module depends on it. The `haylen-plugin-api` library brings the faces that the plugin speaks, and the `haylen-coroutines` library the suspending handlers.
plugins {
    id("com.android.library")
}

android {
    namespace = "com.haylen.plugins.platformhandlers"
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
    implementation("dev.haylen:haylen-coroutines:$haylenEngineVersion")
}
