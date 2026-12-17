// Android library module of the Rides Car plugin. The Android backend copies it into `plugins/rides-car/` of the Android project that it generates for Haylen Rides, whose app module depends on it. The `haylen-plugins` library brings the plugin API of the `haylen` library and the provider that loads the plugin when the process starts, and the Car App Library of AndroidX brings the navigation templates and the map surface of Android Auto and Android Automotive OS.
plugins {
    id("com.android.library")
}

android {
    namespace = "com.haylen.plugins.ridescar"
    compileSdk {
        version = release(37) {
            minorApiLevel = 2
        }
    }

    defaultConfig {
        // The activity of the Car App Library that shows the car display on Android Automotive OS runs from Android 10.
        minSdk = 29
    }

    compileOptions {
        sourceCompatibility = JavaVersion.VERSION_17
        targetCompatibility = JavaVersion.VERSION_17
    }
}

// The Android project of the app gives every module the engine version it builds with.
val haylenEngineVersion = extra["haylenEngineVersion"] as String

dependencies {
    implementation("dev.haylen:haylen-plugins:$haylenEngineVersion")
    implementation("androidx.car.app:app:1.8.0")
    implementation("androidx.car.app:app-automotive:1.8.0")
}
