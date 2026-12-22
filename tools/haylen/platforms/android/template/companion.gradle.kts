// The identity of the app and the keys that sign it, which the Android backend of Haylen gives the watch app, so the watch takes it as the app of the phone.
android {
    defaultConfig {
        applicationId = {{IDENTIFIER}}
        versionCode = {{VERSION_CODE}}
        versionName = {{VERSION_NAME}}
    }
    signingConfigs {
        listOf("debug", "release").forEach { type ->
            val values = listOf("STORE_FILE", "STORE_PASSWORD", "KEY_ALIAS", "KEY_PASSWORD").map { providers.environmentVariable("HAYLEN_${type.uppercase()}_$it").orNull }
            if (values.all { it != null }) {
                maybeCreate(type).apply {
                    storeFile = file(values[0]!!)
                    storePassword = values[1]
                    keyAlias = values[2]
                    keyPassword = values[3]
                }
            }
        }
    }
    buildTypes {
        release {
            signingConfig = signingConfigs.findByName("release")
        }
    }
}
