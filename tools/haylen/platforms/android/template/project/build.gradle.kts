// The Gradle plugins that the plugins of the app apply to the app module, from the repositories of the engine and of the plugins, whose plugin markers put them on the build classpath like plugins declared with `apply false`. The Kotlin plugin sets the Kotlin that the Android plugin builds Kotlin sources with, newer than the one the Android plugin brings by default, and the plugin of the Compose compiler of the same Kotlin lets a module written in Compose, such as the Wear OS app of a companion, apply `org.jetbrains.kotlin.plugin.compose` without a version.
buildscript {
    repositories {
        google()
        mavenCentral()
        gradlePluginPortal()
{{REPOSITORIES}}
    }
    dependencies {
        classpath("org.jetbrains.kotlin:kotlin-gradle-plugin:{{KOTLIN}}")
        classpath("org.jetbrains.kotlin:compose-compiler-gradle-plugin:{{KOTLIN}}")
{{GRADLE_PLUGINS}}
    }
}

plugins {
    id("com.android.application") version "{{ANDROID_GRADLE_PLUGIN}}" apply false
    id("com.android.library") version "{{ANDROID_GRADLE_PLUGIN}}" apply false
    id("com.android.asset-pack") version "{{ANDROID_GRADLE_PLUGIN}}" apply false
}
