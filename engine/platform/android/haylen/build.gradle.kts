import com.android.build.api.variant.DeviceTestBuilder

// Android side of the Haylen runtime: the activity with its splash screen, the platform bridge, the implementation of the plugin API and the provider that starts the plugins, the Kotlin transport of the Varn HTTP client and the Java class of Varn data views. Its manifest declares only what every app needs, so permissions and the components of plugins and links come from the app and from the libraries that need them.
// The command `haylen sdk build --target android` publishes this library as `dev.haylen:haylen` to the local Maven repository of the SDK, and every app loads the engine from its own native library, `haylen-app`, which links the SDK of each ABI.
plugins {
    id("com.android.library")
}

// The instrumented tests reach the native methods of the library through the engine library of the tests, `haylen-android-tests`, which `haylen engine test --libraries --target android` builds for the ABI of the device.
val testLibraries = providers.gradleProperty("haylenTestLibraries").orNull
val varnSourceDir = providers.gradleProperty("haylenVarnSourceDir").orNull
    ?: error("Pass \"-PhaylenVarnSourceDir\" with the Varn source folder. The command \"haylen sdk build --target android\" resolves it from the native build.")

android {
    namespace = "dev.haylen"
    compileSdk {
        version = release(37) {
            minorApiLevel = 2
        }
    }
    // Gradle strips the native library of the instrumented tests with the tools of the NDK that the SDK builds it with.
    ndkVersion = "30.0.16248370"

    // The miniaudio library plays through AAudio from Android 8.1 on, because AAudio of Android 8.0 has known faults, and the engine builds it without OpenSL ES.
    defaultConfig {
        minSdk = 27
        consumerProguardFiles("consumer-rules.pro")
        testInstrumentationRunner = "androidx.test.runner.AndroidJUnitRunner"
    }

    compileOptions {
        sourceCompatibility = JavaVersion.VERSION_17
        targetCompatibility = JavaVersion.VERSION_17
    }

    publishing {
        singleVariant("release")
    }
}

// Every warning of javac fails the build of the library and of its tests.
tasks.withType<JavaCompile>().configureEach {
    options.compilerArgs.addAll(listOf("-Xlint:all", "-Werror"))
}

// The class `HaylenActivity` extends `GameActivity`, whose native side the engine links into the library of every app from the AAR of the same version, so no other version of its Java classes may reach an app. The class `GameActivity` extends `AppCompatActivity`, and its POM declares no dependencies, so AppCompat and the activity library come from the plugin API, which the runtime implements, and core from here.
dependencies {
    api(project(":haylen-plugin-api"))
    api("androidx.games:games-activity") {
        version {
            strictly("4.4.2")
        }
    }
    api("androidx.core:core:1.19.1")
    implementation("androidx.core:core-splashscreen:1.2.0")
    implementation("androidx.customview:customview:1.2.0")
    implementation("androidx.window:window-java:1.5.1")

    // The tests of the classes of the library: those of `src/test` on the Java of the build machine, and those of `src/androidTest`, which need Android on a device or the emulator.
    testImplementation("junit:junit:4.13.2")
    androidTestImplementation("androidx.test:runner:1.7.0")
    androidTestImplementation("androidx.test.ext:junit:1.3.0")
}

// Only the HTTP transport and the data views of the Varn Android library run inside a Haylen app, because the engine links Varn into the library of the app and registers their natives from it.
abstract class VarnSourceTask : DefaultTask() {
    @get:InputFile
    abstract val source: RegularFileProperty

    @get:Input
    abstract val destination: Property<String>

    @get:OutputDirectory
    abstract val outputDir: DirectoryProperty

    @TaskAction
    fun copy() {
        val target = outputDir.file(destination.get()).get().asFile
        target.parentFile.mkdirs()
        source.get().asFile.copyTo(target, overwrite = true)
    }
}

val varnTransport = tasks.register<VarnSourceTask>("copyVarnTransport") {
    source.set(File(varnSourceDir, "android/varn/src/main/kotlin/com/varn/VarnHttp.kt"))
    destination.set("com/varn/VarnHttp.kt")
}

val varnDataView = tasks.register<VarnSourceTask>("copyVarnDataView") {
    source.set(File(varnSourceDir, "android/varn/src/main/java/com/varn/VarnDataView.java"))
    destination.set("com/varn/VarnDataView.java")
}

androidComponents {
    onVariants { variant ->
        variant.sources.kotlin?.addGeneratedSourceDirectory(varnTransport, VarnSourceTask::outputDir)
        variant.sources.java?.addGeneratedSourceDirectory(varnDataView, VarnSourceTask::outputDir)
        val deviceTest = variant.deviceTests[DeviceTestBuilder.ANDROID_TEST_TYPE] ?: return@onVariants
        if (testLibraries != null) {
            deviceTest.sources.jniLibs?.addStaticSourceDirectory(testLibraries)
        } else {
            deviceTest.configureTestTask { task ->
                task.doFirst {
                    throw GradleException("Pass \"-PhaylenTestLibraries\" with the folder that holds \"libhaylen-android-tests.so\" in a subfolder for each ABI. The command \"haylen engine test --libraries --target android\" builds it with the engine CMake project.")
                }
            }
        }
    }
}
