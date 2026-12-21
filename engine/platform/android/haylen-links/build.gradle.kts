// Declares `HaylenLinkActivity` of the `haylen` library, which receives the links and notification taps of the app, exported so the plugins that depend on this library add their intent filters to it and open it through `linkIntent` of their context. It holds the declaration alone, since every app brings the runtime, and an app without such plugins has no exported entry point besides its launcher.
plugins {
    id("com.android.library")
}

android {
    namespace = "dev.haylen.links"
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
