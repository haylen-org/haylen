// The plugin API of Haylen on Android, published as `dev.haylen:haylen-plugin-api`: the faces that the native part of a plugin speaks, `HaylenPlugin` and its `HaylenPluginContext` with the types they hand out, in the package `dev.haylen.plugin`, and `com.varn.VarnDataView`, the data views that a plugin shares with the app. It holds interfaces and plain classes, which the `haylen` library implements, so a plugin module depends on this library alone and the app brings the runtime.
plugins {
    id("com.android.library")
}

val varnSourceDir = providers.gradleProperty("haylenVarnSourceDir").orNull
    ?: error("Pass \"-PhaylenVarnSourceDir\" with the Varn source folder. The command \"haylen sdk build --target android\" resolves it from the native build.")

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

// The Java folder of the Varn Android library holds the class of the data views alone.
androidComponents {
    onVariants { variant ->
        variant.sources.java?.addStaticSourceDirectory("$varnSourceDir/android/varn/src/main/java")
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
