// The Kotlin that the Android plugin builds Kotlin sources with, newer than the one the plugin brings by default. The versions come from the catalog of the Android libraries of the engine.
buildscript {
    repositories {
        mavenCentral()
    }
    dependencies {
        classpath(libs.kotlin.gradle.plugin)
    }
}

// The runner builds into the folder that the tooling names, outside the engine sources, with the reports of Gradle.
plugins {
    alias(libs.plugins.android.application) apply false
    alias(libs.plugins.android.test) apply false
}

val buildDirectory = providers.gradleProperty("haylenBuildDirectory").orNull
    ?: error("Pass \"-PhaylenBuildDirectory\" with the folder that receives the build outputs. The command \"haylen app test\" passes a folder of \"build/engine\".")

layout.buildDirectory.set(file(buildDirectory))
subprojects {
    layout.buildDirectory.set(file("$buildDirectory/$name"))
}
