// The plugin API of Haylen on Android, published as `dev.haylen:haylen-plugin-api`: the faces that the native part of a plugin speaks, `HaylenPlugin` and its `HaylenPluginContext` with the types they hand out, in the package `dev.haylen.plugin`. It holds interfaces and plain classes, which the `haylen` library implements, so a plugin module depends on this library alone and the app brings the runtime.
plugins {
    id("com.android.library")
}

android {
    namespace = "dev.haylen.plugin"
    compileSdk {
        version = release(37) {
            minorApiLevel = 2
        }
    }

    defaultConfig {
        minSdk = 27
        consumerProguardFiles("consumer-rules.pro")
    }

    compileOptions {
        sourceCompatibility = JavaVersion.VERSION_17
        targetCompatibility = JavaVersion.VERSION_17
    }

    publishing {
        singleVariant("release")
    }
}

// Every warning of javac fails the build of the library.
tasks.withType<JavaCompile>().configureEach {
    options.compilerArgs.addAll(listOf("-Xlint:all", "-Werror"))
}

// The activity that a plugin receives is an `AppCompatActivity`, and its screens take the contracts of the Activity Result API, so both libraries are part of the API.
dependencies {
    api("androidx.appcompat:appcompat:1.8.0")
    api("androidx.activity:activity:1.13.0")
}
