// Adds the handlers of plugins written in Kotlin as suspending functions, for the plugins that depend on this library, which brings the plugin API and `kotlinx-coroutines-android` with it.
plugins {
    id("com.android.library")
}

android {
    namespace = "dev.haylen.coroutines"
    compileSdk {
        version = release(37) {
            minorApiLevel = 2
        }
    }

    defaultConfig {
        minSdk = 27
    }

    publishing {
        singleVariant("release")
    }
}

dependencies {
    api(project(":haylen-plugin-api"))
    api("org.jetbrains.kotlinx:kotlinx-coroutines-android:1.11.0")
}
