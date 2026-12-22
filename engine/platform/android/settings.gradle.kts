// Builds the Haylen Android libraries, which `haylen sdk build --target android` publishes to the Maven repository of the Android SDK. The library `haylen-plugin-api` holds the faces that the native parts of plugins speak, `haylen` the runtime with the player, the activity and the implementation of those faces, and each of the others brings one thing that only some plugins or apps want: `haylen-links` the activity that receives links and notifications, `haylen-coroutines` the suspending handlers of Kotlin, and `haylen-wear` the ambient mode of watches.
pluginManagement {
    repositories {
        google()
        mavenCentral()
        gradlePluginPortal()
    }
}

dependencyResolutionManagement {
    repositoriesMode.set(RepositoriesMode.FAIL_ON_PROJECT_REPOS)
    repositories {
        google()
        mavenCentral()
    }
}

rootProject.name = "haylen-android"
include(":haylen-plugin-api", ":haylen", ":haylen-links", ":haylen-coroutines", ":haylen-wear")
