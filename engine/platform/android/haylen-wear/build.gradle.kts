// Follows the ambient mode of the screen of a watch with the observer of Wear OS, for the apps for watches, so the apps for phones carry none of the libraries of Wear OS. Its manifest names `HaylenWearAmbient` in the meta-data `dev.haylen.ambient`, which `HaylenActivity` of the `haylen` library starts on a watch.
plugins {
    id("com.android.library")
}

android {
    namespace = "dev.haylen.wear"
    compileSdk {
        version = release(37) {
            minorApiLevel = 2
        }
    }

    defaultConfig {
        minSdk = 27
        consumerProguardFiles("consumer-rules.pro")
    }

    publishing {
        singleVariant("release")
    }
}

// Every warning of javac fails the build of the library.
tasks.withType<JavaCompile>().configureEach {
    options.compilerArgs.addAll(listOf("-Xlint:all", "-Werror"))
}

dependencies {
    api(project(":haylen"))
    implementation("androidx.wear:wear:1.4.0")
}
