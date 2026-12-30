# 🧾 `plugin.json`

This page lists every key of `plugin.json`, the manifest of a native plugin, with its parts, the keys of its parameters, its placeholders and every type of contribution that the backends read. The [plugins guide](../platform/plugins.md#pluginjson) explains what a plugin is and shows a complete manifest, and the schema `tools/haylen/schemas/plugin.schema.json` checks every manifest.

## Keys

| Key | Required | Value |
| --- | --- | --- |
| `contract` | Yes | The oldest version of the [plugin contract](../tools/contract.md) of Haylen that the plugin was written for, apart from the version of the plugin, such as `41`. The tooling refuses a plugin written for a newer contract than the one of the engine and names both versions. |
| `id` | Yes | The id in dash-case, which is the key of the plugin in the `plugins` of `haylen.json` and the name of its folder in the package. |
| `name` | Yes | The name that people read. |
| `version` | Yes | The release version of the plugin, one to three numbers separated by dots, such as `1.2.0`. |
| `description` | Yes | What the plugin does, in one sentence. |
| `platforms` | Yes | The platforms that the plugin supports, by the names `ios`, `catalyst`, `tvos`, `visionos`, `macos`, `android`, `web`, `windows` and `linux`. A platform that is missing does not support the plugin, and the build of the app for it fails. |
| `parts` | No | The [parts](#parts) of the plugin: its Lua API, its engine part and the native part of each platform. |
| `native` | No | The [native libraries](#native-libraries) of the plugin, by the name that `native.load` takes. |
| `dependencies` | No | The plugins that the app must list as well, by id, with the oldest version of the same major version that this plugin works with, such as `{"cloud": "1.2"}` for `cloud-analytics`. |
| `permissions` | No | The names of the [permissions](../platform/plugins.md#permissions) that the plugin owns, in camelCase, such as `camera`, and no two plugins of an app declare the same name. |
| `parameters` | No | The values that an app gives the plugin in `haylen.json`, by name in camelCase. |
| `contributions` | No | What the plugin brings to the projects of its platforms, as a list of [contributions](#contributions). |
| `settings` | No | The JSON Schema of the [settings](#settings) that an app gives the plugin in its entry of `haylen.json`. |

## Parts

Each part is an object under its name in `parts`. A native part applies to every platform of the plugin whose backend reads it, or only to the platforms that its own `platforms` names, which `platforms` of the plugin must list. Where no native part applies, the Lua API works alone.

| Part | Read on | Keys | Value |
| --- | --- | --- | --- |
| `lua` | Every platform | `provides`, `wraps`, `contributes` | The Lua of the plugin in its folder `source/`: its Lua API, whose `init.lua` is the module that `require('<id>')` loads, and its [plugin file](../platform/plugins.md#the-plugin-file) `plugin.lua`. A plugin with either file declares the part, and a plugin that declares it holds at least one of them. The list `provides` names the services of the [plugin contract](../core/plugins.md) that the plugin file gives, such as `haylen.storage.Preferences`, `wraps` the services that it wraps and `contributes` the registries that it adds entries to, such as `haylen.tweens.Easings`, each of which needs `plugin.lua`. |
| `engine` | Every platform | `cmake` or `prebuilt`, `entry`, `processEntry`, `platforms` | The engine part: a plugin of the [plugin contract](../core/plugins.md) in the folder of its CMake project, such as `engine`, whose target `haylen-plugin-<id>` the backend builds against the SDK, or in the folder of its [prebuilt binaries](../tools/distribution.md#prebuilt-engine-parts), which `haylen plugin package` writes, and its entries of C linkage, at least one: `entry`, the plugin of the engine scope, `haylen_plugin_` followed by the id with underscores, such as `haylen_plugin_camera_scanner`, and `processEntry`, the plugin of the process scope that starts once with the process before its first app, as [scopes](../core/plugins.md#scopes) describe, the same name followed by `_process`, such as `haylen_plugin_camera_scanner_process`. The definitions of both carry the id of the plugin and the scope of their entry. Every app links it in, and the desktop player loads it as a library, as [engine parts](../tools/distribution.md#engine-parts) describe. |
| `apple` | `ios`, `catalyst`, `tvos`, `visionos` and `macos` | `class`, `sources`, `platforms` | The Apple part: the folder or file of the Swift, Objective-C, C and C++ sources that the app compiles, and the Objective-C runtime name of the plugin class, which Swift classes declare with `@objc(Name)` and which the runtime creates while the app launches, as [the Apple plugin class](../platform/plugins.md#the-apple-plugin-class) describes. It names at least one of them. |
| `android` | `android` | `module`, `class`, `platforms` | The Android part: the folder of the Android library module, with `build.gradle.kts` and `src/main/AndroidManifest.xml`, and the plugin class, which extends `dev.haylen.plugin.HaylenPlugin` and which the runtime creates and starts when the process starts. The module applies `com.android.library`, depends on the faces of the engine with `implementation("dev.haylen:haylen-plugin-api:$haylenEngineVersion")` and on the [other engine libraries](../platform/plugins.md#engine-libraries) it uses, and reads the engine version that the Android project gives every module with `val haylenEngineVersion = extra["haylenEngineVersion"] as String`. |
| `web` | `web` | `module`, `userActivation`, `platforms` | The ES module that the page imports before the app starts, such as `web/ads.js`. Its default export is the class of the plugin, whose `start(context)` the page calls, and it may import the other modules of its folder with relative paths. The list `userActivation` names the methods that the browser allows only shortly after an input of the person, which answer `denied` after that moment, as [the site of a plugin](../platform/plugins.md#the-site-of-a-plugin) describes. |

```json
"parts": {
    "lua": {},
    "engine": {"cmake": "engine", "entry": "haylen_plugin_camera_scanner"},
    "apple": {"class": "CameraScannerPlugin", "sources": "apple"},
    "android": {"module": "android", "class": "com.haylen.plugins.camerascanner.CameraScannerPlugin"},
    "web": {"module": "web/camera-scanner.js"}
}
```

## Native libraries

Each native library is an object under its name in `native`, with the keys of an entry of the [`native` section](haylen-json.md#content-native-libraries-the-engine-and-plugins) of `haylen.json`: prebuilt `files` for each platform, or the folder of a `cmake` project with its `platforms`, which `platforms` of the plugin must list. The backends build and place it like a library of the app, and the Lua API of the plugin loads it with `native.load`. No two libraries of an app and its plugins share a name.

```json
"native": {
    "camera-scanner": {"cmake": "native", "platforms": ["macos", "windows", "linux"]}
}
```

## Parameters

Each parameter is an object with these keys:

| Key | Required | Value |
| --- | --- | --- |
| `type` | Yes | `string`, `number`, `integer`, `boolean`, `array`, `object` or `file`. A `file` is a path relative to the app folder. |
| `description` | Yes | What the value means. The tooling repeats it when a required value is missing. |
| `platforms` | No | The platforms of the plugin where the parameter applies and, when it is required, where a value must exist. It is every platform of the plugin by default. |
| `required` | No | Whether the app must give a value for the platforms of the parameter. It is `false` by default. |
| `default` | No | The value of a parameter that the app leaves out, of the type of the parameter. A required parameter takes one only with a [variable of the environment](#values-of-the-environment), such as `"$ENV{STORE_KEY}"`. The default of an optional parameter whose variable is missing is left out. |
| `secret` | No | Whether the value is a secret, such as the token of a service. A secret parameter is a `string` whose value is only `$ENV{NAME}`, in its `default` or in the `haylen.json` of the app, so each app may name a variable of its own. A value written there instead stops the build. It reaches the [tool extensions](../tools/extensions.md#secret-parameters) of the plugin. It is `false` by default. |
| `engine` | No, with `secret` | Whether the value of a secret parameter also reaches the engine part of the plugin, compiled into the program of the app and never into its package, as [the parameters of an engine part](../platform/plugins.md#the-parameters-of-an-engine-part) describe. It suits only a key that every client of the service holds, and it is `false` by default. |

A value that differs per platform uses one parameter per platform, such as `iosAppId` and `androidAppId`. So nothing resolves platform values while the app runs.

## Values of the environment

Any text of the file may hold `$ENV{NAME}`, the value of an environment variable of the machine that builds, as in [`haylen.json`](haylen-json.md#values-of-the-environment). A plugin gives the default of a parameter this way, which the app replaces with its own:

```json
"parameters": {
    "clientSecret": {"type": "string", "description": "The secret of the client.", "secret": true, "required": true, "default": "$ENV{STORE_CLIENT_SECRET}"}
}
```

An app with two games on one machine gives each one its own variable:

```json
"plugins": {"store": {"parameters": {"clientSecret": "$ENV{MY_GAME_STORE_SECRET}"}}}
```

A build reads the variable of a default only when the app gives no value, and the variables of a contribution only on its platforms and while its condition holds. The package carries a copy of the file with the values, without the defaults of the secret parameters.

## Settings

The key `settings` holds the JSON Schema of the settings that an app gives the plugin under `settings` of its entry in the `plugins` of `haylen.json`. Parameters fill in the native project when the app builds and reach the native parts, while settings change nothing of the project and the plugin reads them while the app runs, such as `{"maps": {"parameters": {"iosApiKey": "ios-key-1234"}, "settings": {"style": "dark"}}}`. The tooling checks the settings when the app builds, as [settings of a plugin](../platform/plugins.md#settings-of-a-plugin) explains.

```json
{
    "settings": {
        "type": "object",
        "properties": {
            "style": {"enum": ["light", "dark"]},
            "zoom": {"type": "number", "minimum": 1, "maximum": 20}
        },
        "additionalProperties": false
    }
}
```

The settings are always an object, and their schema is any JSON Schema of the draft 2020-12. An app that gives the plugin settings while its `plugin.json` has no `settings` does not build.

## Placeholders

The placeholder `${name}` in a string of a contribution becomes the value of the parameter `name`. Each placeholder must name a declared parameter.

- A string that is only a placeholder takes the value with its type. So `"${testMode}"` becomes a boolean in `Info.plist`.
- A placeholder inside longer text inserts the value as text.
- A key or an item whose placeholders name a parameter without a value is left out.
- A contribution takes only the parameters that apply to its platforms. So a parameter of `macos` alone, such as one that turns on the entitlements of the hardened runtime, leaves its keys out of the other platforms.
- Shell expansions such as `${BUILD_DIR%/Build/*}` are no placeholders, and they stay as they are.
- Build settings in paths and scripts use the form `$(NAME)`.
- The form `$ENV{NAME}` is no placeholder. It takes a variable of the [environment](#values-of-the-environment), while `${name}` takes a parameter. A contribution replaces both in one pass, so the value of one never expands the other.

## Contributions

Every contribution is an object with its `type`, the `platforms` it applies to, the fields of its type and, optionally, the [condition](#conditions) `when` on the parameters of the plugin. A type is a type of the core, such as `urlScheme`, or a type of one backend, whose name starts with the name of the backend and a dot, such as `apple.infoPlist` or `android.gradlePlugin`. The backend of each platform declares the types it reads, the types of the core that it applies among them, with the JSON Schema of their fields, the identity that tells two contributions of one type apart and the way contributions of several owners merge. Several backends of one platform, such as the ones of the apps and of the dedicated servers of Linux, read a type of the core in the same way. The tooling checks every contribution against its type when it resolves the plugins, so a field that the type refuses fails before a project exists, with the plugin and the key named. A type that no installed backend declares for a platform of the contribution fails the same way. A build takes only the contributions of the types of the backend that builds it, so the desktop player of a Mac never receives the `apple.` contributions that the Apple backend reads for `macos`.

Each type merges in one of four modes. The owners of a contribution are the plugins and, for the keys that the sections of `haylen.json` turn into contributions, the app. No owner wins by the order in which the files were read: every conflict stops the resolution with both owners and both files named.

| Mode | Rule |
| --- | --- |
| `accumulate` | Every contribution stays, such as every `apple.resource` and every `apple.buildScript`. |
| `unique` | One contribution stays for each identity, such as one `apple.swiftPackage` for each `url`. A second contribution with the same identity must be equal in every field, or the resolution fails with the fields that differ, except the lists that the type joins, such as the `products` of an `apple.swiftPackage`, which gather the items of every owner. |
| `dictionary` | The `values` objects merge key by key. Objects inside them merge the same way, arrays gain the items they lack, and two different values of one key fail. So two ad plugins share `SKAdNetworkItems` of `Info.plist`. |
| `exclusive` | One owner of an app alone may give the type, such as the delivery of the packs of the content. A type with an identity takes one owner for each identity instead, such as one plugin for each scene role of `apple.scene`. |

The app gives contributions of its own through the sections of `platforms` in `haylen.json`, of the types `apple.infoPlist`, `apple.entitlements` and `apple.privacy`: `infoPlist` and `entitlements` of the sections `ios`, `catalyst`, `tvos`, `visionos` and `macos`, and `privacy` of the section `apple`. They merge with those of the plugins under the owner `app`, by the rules of their type, so the app never replaces a key that a plugin needs. The command `haylen project inspect` shows every merged contribution with its owners. The [distribution guide](../tools/distribution.md) describes the sections of `platforms`.

### Conditions

A contribution of a plugin may take `when`, a condition on the parameters of the plugin, so the plugin gives it only to the apps whose values need it. The resolution evaluates the condition with the values of the app for the target, the defaults of the parameters included, and leaves out a contribution whose condition does not hold, while it still checks that its type is a type of the platform. The command `haylen project inspect` shows every condition with its result.

| Key | Required | Value |
| --- | --- | --- |
| `parameter` | Yes | The parameter that the condition reads, which `parameters` declares. A secret parameter has no value here, and the parameter applies to every platform of the contribution. |
| `equals` | No | The value that the parameter must have, of the type of the parameter. |
| `in` | No | The values of which the parameter must have one, each of the type of the parameter. |

A condition with `parameter` alone holds when the parameter has a value, and a condition takes `equals` or `in`, never both. So a plugin that serves several kinds of app declares each part for the apps that need it:

```json
{
    "parameters": {
        "carKind": {"type": "string", "description": "What the app shows in a car: media or template."}
    },
    "contributions": [
        {"type": "android.automotiveUses", "platforms": ["android"], "uses": ["template"], "when": {"parameter": "carKind", "equals": "template"}},
        {"type": "apple.entitlements", "platforms": ["ios"], "values": {"com.apple.developer.carplay-audio": true}, "when": {"parameter": "carKind", "in": ["media"]}}
    ]
}
```

A condition that reads several parameters joins their conditions in `all`, which holds when every one of them holds, or in `any`, which holds when one of them holds. Each item is a condition of the table above with the same checks, and a list holds at least two:

```json
{
    "type": "apple.infoPlist",
    "platforms": ["ios"],
    "values": {"UIApplicationSceneManifest": {"CPSupportsInstrumentClusterNavigationScene": true}},
    "when": {"all": [{"parameter": "carKind", "equals": "template"}, {"parameter": "cluster", "equals": true}]}
}
```

### Types of the core

The core names these types. It reads `assetFormat`, `languageRuntime`, `minimumSystemVersion`, `packageFormats`, `systemRole` and `toolExtension` itself on every platform, every backend that runs apps applies `developmentEnvironment` to its Debug runs, and every backend that registers links with its system applies `urlScheme`: the Apple backend joins it to `CFBundleURLTypes` of the `Info.plist`, the Android backend adds an intent filter of the scheme to `dev.haylen.HaylenLinkActivity` of the `haylen-links` library in the manifest of the app, and the projects of Windows and Linux register it, as the [distribution guide](../tools/distribution.md) describes. Each link reaches the app as the event [`linkOpened`](../lua-api/events.md#app-and-plugins), so the Lua API of a plugin hears links without a native part. A page is the link that opened it, so no backend of the web applies `urlScheme`, and the web module of a plugin reads the links of its scheme from the address of the page, such as from its hash, and hands each one to the app with `context.openLink(url)`, which the app hears as `linkOpened` too.

Every backend of the platforms that open files with an app applies `fileType`: the Apple backend joins it to `CFBundleDocumentTypes` of the `Info.plist` of iOS, iPadOS, Mac Catalyst, visionOS and macOS, with the type in `UTExportedTypeDeclarations` when the app owns it and in `UTImportedTypeDeclarations` otherwise, the Android backend adds an intent filter of its MIME types to `dev.haylen.HaylenLinkActivity`, the Windows installer and the MSIX package associate its extensions with the app, the Linux desktop entry lists its MIME types, with a package of shared MIME info for a type that the app owns, and the web backend adds it to the `file_handlers` of the manifest of the installed web app. A file that opens the app reaches it as the event [`fileOpened`](../lua-api/events.md#app-and-plugins) with the path of a copy that the app reads, as the [distribution guide](../tools/distribution.md#files-that-open-the-app) describes.

| Type | Fields | Merge | Value |
| --- | --- | --- | --- |
| `appVariant` | `content` with `invocations`, `minimumSystemVersion`, `infoPlist` and `entitlements` on iOS | `exclusive` | A second product of the app that runs the engine with part of its content, the App Clip of iOS, as [App variants](#app-variants) describes. |
| `assetFormat` | `files` | `accumulate` | The files of assets that the plugin loads or [converts](../content/loading.md#files-of-other-formats) at run time, by their suffixes in lowercase, such as `[".fbx"]`. The package carries them as they are, and the tooling converts none of them, as [models of other formats](../3d/models.md#models-in-the-content) otherwise do. |
| `companionApp` | `name` with `sources`, `minimumSystemVersion`, `widgets`, `frameworks`, `infoPlist`, `widgetsInfoPlist` and `entitlements` on iPhones, or `name` with `module` on Android | `exclusive` | The app of a watch that comes with the app and runs without the engine, as [Companion apps](#companion-apps) describes. |
| `developmentEnvironment` | One field for each variable | `dictionary` | The environment variables that the process of the app takes in its Debug runs, such as `STORE_APP_ID`, which no product carries, as the [guide of tool extensions](../tools/extensions.md#development-environment) describes. |
| `fileType` | `identifier`, `name`, `extensions`, `mimeTypes`, `role`, `owned` | `unique` by `identifier` | A type of file that opens the app: its identifier in reverse domain order, such as `com.example.level`, the name that people read, the extensions with their dot, such as `.level`, the MIME types, `viewer` or `editor` in `role`, `viewer` by default, and in `owned` whether the app owns the type, `false` by default. |
| `languageRuntime` | `kind`, `folder`, `extensions`, `entry`, `modes`, `compiler` and `code` together | `unique` by `kind` | The language runtime of the plugin, which runs the apps whose `kind` names its kind: the folder of the package with their sources, the suffixes of the sources, the entry that the runtime starts, its modes, `aheadOfTime`, `interpreted` and `justInTime`, and the `toolExtension` of the plugin that compiles the sources with the suffix of the code it writes, such as `.tinyc`, as the [guide of language runtimes](../core/languages.md) describes. |
| `minimumSystemVersion` | `version` | `accumulate` | The oldest version of the system of its platforms that the plugin runs on. An app that sets no `minimumSystemVersion` for the platform takes the newest one that its plugins need, and an app that sets an older one than a plugin needs stops with both named. |
| `packageFormats` | `formats` | `accumulate` | The package formats that the plugin works in, so `haylen app package` stops on any other format with both names. |
| `systemRole` | `role` | `exclusive` by `role` | A part of the system that one plugin of an app serves on a platform, as [Roles of the system](#roles-of-the-system) lists, such as `pushNotifications`. |
| `toolchainRequirement` | `tool`, `version` | `accumulate` | The oldest version of a tool of the build that the plugin needs, which the preparation checks, as [Toolchain requirements](#toolchain-requirements) lists. |
| `toolExtension` | `name`, `kinds`, `python` or `executables`, `files`, `commands`, `formats`, `seconds` | `unique` by `name` | A program of the plugin that the tooling runs for the tasks of its kinds, as the [guide of tool extensions](../tools/extensions.md) describes. |
| `urlScheme` | `scheme` | `unique` by `scheme` | The scheme of the links that open the app, such as `camera-scanner`, or a string parameter that holds one, such as `${scheme}`. |

```json
{"type": "minimumSystemVersion", "platforms": ["ios"], "version": "16.0"}
```

```json
{"type": "urlScheme", "platforms": ["ios", "android", "windows", "linux"], "scheme": "${scheme}"}
```

```json
{"type": "fileType", "platforms": ["ios", "macos", "android", "windows", "linux", "web"], "identifier": "com.example.level", "name": "Island level", "extensions": [".level"], "mimeTypes": ["application/x-island-level"], "role": "editor", "owned": true}
```

### Companion apps

A `companionApp` brings the app of a watch, which comes with the app of the phone and runs without the engine. One plugin of an app alone gives it. The Apple backend reads it for `ios` and the Android backend for `android`, each with the fields of its platform, so a plugin with both gives two contributions:

| Field | Platform | Value |
| --- | --- | --- |
| `name` | Both | The name of the companion, letters and digits that start with a capital letter, such as `Watch`, which names its target or its Gradle module. |
| `sources` | `ios` | The folder of the SwiftUI sources of the watch app, relative to the plugin folder. |
| `minimumSystemVersion` | `ios` | The oldest watchOS that the watch app runs on, such as `10.0`. |
| `widgets` | `ios` | The folder of the sources of its WidgetKit extension, the complications and the widgets of the Smart Stack, optional. |
| `frameworks` | `ios` | The system frameworks that the watch app links, optional. |
| `infoPlist` | `ios` | Keys of the `Info.plist` of the watch app, optional. |
| `widgetsInfoPlist` | `ios` | Keys of the `Info.plist` of the WidgetKit extension, which join the keys that the backend gives the extension, so a key that both give with different values stops the preparation with both named, optional. |
| `entitlements` | `ios` | Entitlements of the watch app and of its WidgetKit extension besides the app groups of the app, optional. |
| `module` | `android` | The Wear OS application module, a Gradle module with `build.gradle.kts` and `src/main/AndroidManifest.xml`, relative to the plugin folder, whose `verification-metadata.xml` joins the project as the one of a plugin module does. It gives its application no `android:label` or `android:icon` and holds no resource named `ic_launcher`, since the watch app takes the name and the icon of the app. A module that compiles Compose applies the plugin `org.jetbrains.kotlin.plugin.compose` without a version, which the project pins with the Kotlin of the engine. |

Both watch apps show the name of the app from `haylen.json` and the icon of the app of the phone. The [distribution guide](../tools/distribution.md#companion-apps) describes the products that the backends build from it and what the verification checks.

```json
{"type": "companionApp", "platforms": ["ios"], "name": "Watch", "sources": "watch/app", "minimumSystemVersion": "10.0", "widgets": "watch/widgets", "widgetsInfoPlist": {"NSHealthShareUsageDescription": "Shows the steps of today."}}
```

```json
{"type": "companionApp", "platforms": ["android"], "name": "Watch", "module": "wear"}
```

### App variants

An `appVariant` brings a second product of the app, which runs the engine with the code of the app and part of its content. One plugin of an app alone gives it, such as the local plugin `app` of the app. The Apple backend reads it for `ios` as the App Clip, the small app that the system installs on demand from a link, an App Clip Code, an NFC tag or a QR code. Android has no such product, since Google Play ended its instant apps, so no other backend declares the type and a plugin that gives it for another platform stops the preparation.

| Field | Value |
| --- | --- |
| `content` | The files and folders of the content that the App Clip keeps, each an asset path relative to `content` or under `@<id>/` for the content of a plugin, such as `order` or `@ocean-kit/sounds`. The App Clip also keeps the splash logo and the folder of `localization`, which the engine reads before any Lua runs, and every file outside the content, the Lua modules among them. |
| `invocations` | How people open the App Clip: `digital` for links in Safari, Messages, Maps and other apps, and `physical` for App Clip Codes, NFC tags and QR codes. |
| `minimumSystemVersion` | The oldest iOS that the App Clip runs on, such as `17.0`, which is never older than the one of the app and is the one of the app when the field is missing. |
| `infoPlist` | Keys of the `Info.plist` of the App Clip besides those of the app, such as the keys of `NSAppClip`, optional. |
| `entitlements` | Entitlements of the App Clip besides the app groups of the app and its parent app, such as `com.apple.developer.associated-domains` with the `appclips:` domains of its links, optional. |

The [distribution guide](../tools/distribution.md#app-clips) describes the product that the Apple backend builds from it, its size limit and what the verification checks, and the app tells which product runs with [`haylen.appVariant()`](../lua-api/haylen.md#haylenappvariant).

```json
{"type": "appVariant", "platforms": ["ios"], "content": ["order", "fonts"], "invocations": ["digital"], "minimumSystemVersion": "17.0", "entitlements": {"com.apple.developer.associated-domains": ["appclips:cafe.example.com"]}}
```

### Roles of the system

Some parts of the system take one owner in an app, and a second one replaces the first while the app runs, so one of the two plugins stops working without an error. A plugin that owns such a part names it with a `systemRole`, and two plugins of an app that name one role on a platform stop the preparation with both named, so the person removes one of them.

| Role | The plugin that names it |
| --- | --- |
| `notificationCenter` | Sets the delegate of the notification center on Apple platforms, as [notifications](../platform/plugins.md#notifications) describe. |
| `pushNotifications` | Receives the push messages of the app: the device token of Apple platforms, the messaging service of Android, the push subscription of the page or the notification channel of Windows. |

A plugin gives a part of the system that this table lacks a name in camelCase with its id in front, such as `camera-scanner.scanner`, and another plugin that serves the same part names the same role. A plugin that builds on the owner of a role, such as one that hears the notifications through it, lists the owner in `dependencies` and names no role.

```json
{"type": "systemRole", "platforms": ["ios", "android"], "role": "pushNotifications"}
```

### Toolchain requirements

A `toolchainRequirement` names a tool of the build and the oldest version of it that the plugin builds with, such as the SDK of a vendor that needs a newer Xcode. The backend of each platform names the tools it checks. A tool that the tooling pins builds every app at its pin, so a plugin that needs a newer one stops the preparation and asks for a version of the plugin that builds with the pin, or a newer Haylen. A tool of the machine stops the preparation, or on Windows and Linux the build once CMake chose the compiler, with what to install.

| Platform | Tool | Version it checks |
| --- | --- | --- |
| Apple platforms | `xcode` | The Xcode of the Mac, which `xcodebuild -version` reports. |
| Android | `androidGradlePlugin` | The pinned Android Gradle plugin of the generated project. |
| Android | `compileSdk` | The pinned API level that the app compiles against, with its minor level, such as `37.2`. |
| Android | `gradle` | The pinned Gradle of the generated project. |
| Android | `java` | The JDK of `JAVA_HOME`, or else the one on the path. |
| Android | `kotlin` | The pinned Kotlin of the generated project. |
| Android | `ndk` | The pinned NDK. |
| Linux | `clang` | The Clang that compiles the app. |
| Web | `emscripten` | The pinned Emscripten. |
| Windows | `msvc` | The version of the MSVC toolset that compiles the app, such as `14.44`. |

```json
{"type": "toolchainRequirement", "platforms": ["ios", "macos"], "tool": "xcode", "version": "27.0"}
```

### Product contributions

The core names the types that put prebuilt binaries and files of a plugin into the product, which each backend that declares them places where its system finds them:

| Platform | Types | Place |
| --- | --- | --- |
| Apple platforms | `productLibrary`, `productFile` and `license` on every Apple platform, and `helperExecutable` on macOS | As the [distribution guide](../tools/distribution.md#files-of-plugins-on-apple-platforms) describes. |
| Windows and Linux | Every type, and every type but `launcher` in a dedicated server | As the [distribution guide](../tools/distribution.md#files-of-plugins-on-windows-and-linux) and the [guide of the dedicated server](../network/dedicated-server.md#the-files-of-plugins) describe. |
| The player | Every type but `launcher` | In the folder of the engine parts, as the [distribution guide](../tools/distribution.md#files-of-plugins-in-the-player) describes. |
| Android | `productLibrary`, `productFile` and `license` | Each library in `jniLibs/<abi>/` of the APK, where the linker of Android finds it, and the files and the licenses among the assets of the APK, the licenses in `licenses/`. The folders `app` and `licenses` of the assets belong to the app. |
| Web | `productLibrary`, `productFile` and `license` | Each library, a static archive of WebAssembly objects, linked into the runtime of the page, and the files and the licenses in the site, the licenses in `licenses/`. A file never takes a path that the site holds, such as `index.html`. |

A binary gives one `file` for every architecture, or `files` with the file of each architecture by its name, such as `x86_64`, `arm64` or `arm64-v8a`, and a target without its file stops the resolution. Every path lies inside the plugin folder, and the resolution checks that each file exists and that each binary runs in the product of the target: an ELF file on Linux and Android, a PE file on Windows, a Mach-O file on Apple platforms and a static archive of WebAssembly objects on the web, of the architecture of the target, without the intermediate code of a compiler, on Apple platforms on the oldest system of the app, and on Android with every loaded segment of a 64-bit library aligned to pages of 16 KB, which Google Play requires. Each refusal names the plugin and the file.

| Type | Fields | Merge | Value |
| --- | --- | --- | --- |
| `productLibrary` | `name`, `file` or `files` | `unique` by `name` | A prebuilt library that the product carries under its `name`, such as `libvendor.so` or `vendor.dll`, beside the native libraries of the app. |
| `helperExecutable` | `name`, `file` or `files` | `unique` by `name` | A prebuilt executable that the product carries in the folder of the app under its `name`, such as `vendor-helper.exe`. |
| `productFile` | `file`, `destination` | `unique` by `destination` | A file that the product carries at `destination`, a path inside the folder of the app, such as `vendor/servers.json`. |
| `launcher` | `executable` | `exclusive` | A helper executable of the plugin that the packages, the installers and the entries of the system start instead of the app, which starts the app. |
| `license` | `name`, `license`, `file` | `unique` by `name` | A license that the product carries in its [notices](../tools/distribution.md#the-notices-of-an-app), the folder `licenses/` of the app. The `name` is what it covers, `license` its SPDX name, such as `MIT` or `LicenseRef-Vendor` for a license of its own, and `file` the text. |

```json
{"type": "productLibrary", "platforms": ["windows"], "name": "vendor.dll", "files": {"x86_64": "bin/windows/x86_64/vendor.dll", "arm64": "bin/windows/arm64/vendor.dll"}}
```

```json
{"type": "license", "platforms": ["windows"], "name": "vendor-sdk", "license": "LicenseRef-Vendor", "file": "licenses/vendor-sdk.txt"}
```

### Libraries of Linux

A `systemLibrary` names a library that a part of the plugin takes from the Linux system, which the apps and the dedicated servers of Linux read. The engine part [opens it while the app runs](../platform/plugins.md#libraries-of-linux), so the app builds without it.

| Type | Fields | Merge | Value |
| --- | --- | --- | --- |
| `systemLibrary` | `name`, `files`, `debian`, `need` | `unique` by `name` | A library of the system: its `name`, which plugins that share it give alike, the `files` that serve the plugin, any one of them, with the preferred one first, the package of Debian and Ubuntu in `debian`, with ` \| ` between several that serve alike, and in `need` how much the plugin needs it, `recommended` by default. |

| `need` | When | Field of the `.deb` |
| --- | --- | --- |
| `required` | The app does not start without the library, such as when a prebuilt binary of the plugin links it. | `Depends` |
| `recommended` | A feature of the plugin does not work without it, and the app starts. | `Recommends` |
| `suggested` | It only adds to a feature. | `Suggests` |

```json
{"type": "systemLibrary", "platforms": ["linux"], "name": "alsa", "files": ["libasound.so.2"], "debian": "libasound2t64 | libasound2"}
```

An AppImage and the container image of a server carry no library of the system. An app of an AppImage starts without a recommended one, and the image of a server that needs one takes a `Dockerfile` of the app that installs its package, through `platforms.server.files`. The [verification](../tools/distribution.md#linux) of a Linux build fails on a binary that links a library that neither the sysroot nor the product holds and that no plugin requires.

### Apple contributions

The Apple platforms are `ios`, `catalyst`, `tvos`, `visionos` and `macos`, and every Apple contribution names those it applies to.

| Type | Fields | Merge | Value |
| --- | --- | --- | --- |
| `apple.scene` | `role`, `delegateClass`, `sceneClass` | `exclusive` by `role` | A scene of a role of the system that the plugin runs with its own delegate, on `ios`, `catalyst`, `tvos` and `visionos`, such as the car display of CarPlay: the role of the scene session, such as `CPTemplateApplicationSceneSessionRoleApplication`, the Objective-C runtime name of the delegate class of the plugin and the class of the scene of the system, such as `CPTemplateApplicationScene`. It joins `UISceneConfigurations` of the scene manifest of `Info.plist` under the id of the plugin, and the runtime connects the scenes of the role with those classes, as [scenes of plugins](../platform/plugins.md#scenes-of-plugins) describes. One plugin of an app runs each role, and the roles of the engine, `UIWindowSceneSessionRoleApplication` and `UIWindowSceneSessionRoleExternalDisplayNonInteractive`, stop the preparation. |
| `apple.swiftPackage` | `name`, `url`, `exactVersion`, `products` | `unique` by `url` | A Swift package with its repository `url` (https or ssh), one `exactVersion` and the `products` that the app links. Two plugins that name one package by its url must agree on its `name` and `exactVersion`, and the app links the `products` of both, so several plugins of one SDK share its package. Another version of one package stops the resolution. |
| `apple.framework` | `name` | `unique` by `name` | A system framework or library, such as `StoreKit.framework` or `libz.tbd`. A plugin whose Swift code brings intents names `AppIntents.framework`, since Xcode lists the intents of an app for the system only then, and the verification of a build stops for an app that uses the framework without it. |
| `apple.infoPlist` | `values` | `dictionary` | Keys merged into the `Info.plist` of the app. A text may name the build settings of the identity of the app, `$(HAYLEN_BUNDLE_IDENTIFIER)`, `$(HAYLEN_PRODUCT_NAME)`, `$(HAYLEN_DISPLAY_NAME)`, `$(MARKETING_VERSION)` and `$(CURRENT_PROJECT_VERSION)`, such as `"group.$(HAYLEN_BUNDLE_IDENTIFIER)"`. |
| `apple.entitlements` | `values` | `dictionary` | Keys merged into the entitlements of the app, whose texts may name the same build settings. |
| `apple.privacy` | `values` | `dictionary` | Declarations merged into the privacy manifest of the app: `NSPrivacyAccessedAPITypes`, each with its `NSPrivacyAccessedAPIType` and `NSPrivacyAccessedAPITypeReasons`, `NSPrivacyCollectedDataTypes`, `NSPrivacyTracking` and `NSPrivacyTrackingDomains`, as the [privacy manifest](../tools/distribution.md) describes. |
| `apple.resource` | `file` | `accumulate` | A file copied to the root of the app bundle: a path inside the plugin, or a placeholder of a `file` parameter such as `"${servicesPlist}"`, which names a file of the app and is left out while the parameter has no value. |
| `apple.buildScript` | `name`, `script`, `inputFiles`, `outputFiles`, `basedOnDependencyAnalysis` | `accumulate` | A post-build phase. A script that writes no file sets `basedOnDependencyAnalysis` to `false`, so it runs on every build without a warning of Xcode. A script reaches the checkout of a Swift package of the plugins at `"${BUILD_DIR%/Build/*}/SourcePackages/checkouts/<package>"`, where `<package>` is the last part of the URL of the package. |
| `apple.appExtension` | `name`, `kind`, `point`, `sources`, `minimumSystemVersion`, `frameworks`, `infoPlist`, `entitlements` | `unique` by `name` | An app extension that the app embeds, such as the downloader extension of Background Assets, on iOS, tvOS, visionOS and macOS: its name of letters and digits that starts with a capital letter, `extensionKit` or `appExtension` as its kind, the extension point that the system runs it for, the folder of its code, and optionally the oldest system version it runs on, its system frameworks, its `Info.plist` keys and its entitlements. Its bundle identifier is the one of the app followed by its name in lowercase. Two plugins that add an extension of the same name stop the build. |
| `apple.assetPacks` | `prefetch` | `exclusive` | Declares that the plugin delivers the named [packs](../content/content.md#delivery) of the content from the App Store with Background Assets, such as `{"prefetch": "${prefetchPacks}"}`. The Apple release build then packs every named pack into an asset pack of Background Assets with `ba-package`, as [distribution](../tools/distribution.md) describes. The packs that `prefetch` lists download with the install and every update, and the others when the app asks for them. Only one plugin of an app may declare it. |

### Android contributions

| Type | Fields | Merge | Value |
| --- | --- | --- | --- |
| `android.mavenRepository` | `url` | `unique` by `url` | The https address of a Maven repository that the module and its Gradle plugins come from, besides Google and Maven Central, such as `https://maven.example.com/releases`, so a plugin brings an SDK that its vendor publishes in a repository of its own. |
| `android.gradlePlugin` | `id`, `version` | `unique` by `id` | A Gradle plugin that the app module applies, such as `{"id": "com.example.services", "version": "1.0.0"}`. |
| `android.manifestPlaceholder` | `name`, `value` | `unique` by `name` | A manifest placeholder, whose text value the manifest of the module reads as `${name}`. |
| `android.manifest` | `application`, `activity` | `dictionary` | Attributes and children of the `application` element and of the activity of the engine, `dev.haylen.HaylenActivity`, in the manifest of the app. Each of the two takes `attributes`, the attributes of Android by their names without the prefix `android:`, and `children`, each one element of XML, such as `{"activity": {"attributes": {"supportsPictureInPicture": "true"}, "children": ["<meta-data android:name=\"distractionOptimized\" android:value=\"true\" />"]}}`. Attributes join key by key and fail with both owners on two different values, also against the attributes that the engine needs, `orientation` and the `applicationAttributes` and `activityAttributes` of `platforms.android.manifest`, and children join in the order of the plugins. |
| `android.projectFile` | `file`, `destination` | `unique` by `destination` | A copy into the Android project. The value `file` is a path inside the plugin or a placeholder of a `file` parameter, and `destination` is a path inside the project, such as `app/services.json`. |
| `android.coreLibraryDesugaring` | — | `accumulate` | Turns on the desugaring of the core library of Java in the app module, such as `{"type": "android.coreLibraryDesugaring", "platforms": ["android"]}`, for an SDK of the plugin that calls Java APIs that older Android versions lack. The Android backend sets `isCoreLibraryDesugaringEnabled` and makes the app module depend on `desugar_jdk_libs` at the version that `engine/platform/android/gradle/libs.versions.toml` pins, whose hashes the `verification-metadata.xml` of the template holds, `project inspect` lists every plugin that asks for it, and an app without such a plugin builds without it. |
| `android.permissions` | `permissions` | `accumulate` | Permissions of the manifest of the app that the plugin needs, each a name or an object with its `name` and the newest API level it applies to, `maxSdkVersion`, such as `{"permissions": ["androidx.car.app.NAVIGATION_TEMPLATES"]}`. The Android backend writes them into the manifest of the app, where a permission that several plugins give holds on every API level that one of them needs it on, the `permissions` of `platforms.android.manifest` win and its `removedPermissions` remove them like any other, and the verification warns of a removed one. Through `when` a plugin asks for a permission only for the apps that need it, which a permission in the manifest of its module never does. |
| `android.automotiveUses` | `uses` | `accumulate` | What the app shows in a car through the plugin, each of `media`, `template` and `notification`, such as `{"uses": ["media"]}` for a plugin with a media browser. The Android backend joins the uses of every plugin into one `res/xml/automotive_app_desc.xml` of the app, which the meta-data `com.google.android.gms.car.application` of the application names, so the plugins of several kinds of car app live in one app. A plugin declares its uses only through this type, never with a descriptor or a meta-data of its own module, which would clash with the one of the app. |
| `android.assetPacks` | `fastFollow` | `exclusive` | Declares that the plugin delivers the named [packs](../content/content.md#delivery) of the content from Google Play, such as `{"fastFollow": "${fastFollowPacks}"}`. The Android release build then writes an asset pack of Google Play for every named pack, as [distribution](../tools/distribution.md) describes. Play downloads the packs that `fastFollow` lists, by their names in `content.delivery`, right after the install, and the others when the app asks for them. Only one plugin of an app may declare it. The plugin adds a source of packs with `content.addPackSource`, which answers each pack with the folder where Play placed it. |

### Web contributions

The site of the app takes these types, as [the site of a plugin](../platform/plugins.md#the-site-of-a-plugin) describes.

| Type | Fields | Merge | Value |
| --- | --- | --- | --- |
| `web.script` | `src` and `integrity`, or `file` | `accumulate` | A classic script of an SDK that the page loads once for each address before the web modules load: an https address with the hash of its content, such as `sha384-...`, or a script of the plugin folder, whose hash the tooling writes. Two plugins that name one address with different hashes stop the preparation. |
| `web.policy` | `values` | `dictionary` | The sources of each directive of the Content Security Policy in `contentSecurityPolicy`, the origins of each feature of the Permissions-Policy in `permissionsPolicy`, each `self`, `*` or an https origin, and `crossOriginIsolated`, which isolates the site across origins when it is `true`. |
| `web.serviceWorker` | `file` | `accumulate` | A classic script of the plugin folder that the one service worker of the site imports, for push messages, clicks on notifications, background sync and caches. |
| `web.editorModule` | `file` | `accumulate` | An ES module of the plugin folder that a web editor starts with a context of the [editor contract](../tools/build.md#extending-the-editor), which adds inspectors, property editors, gizmos, panels and commands for the types of the plugin. The site of an app leaves it out. |
| `web.manifest` | `values` | `dictionary` | Keys of the web app manifest of the site, such as `icons`, besides `name`, `short_name` and `lang`, which come from `haylen.json`. |
| `web.wellKnownFile` | `values` | `dictionary` | JSON files of the folder `.well-known` of the site by their names, such as `apple-app-site-association` and `assetlinks.json`. |

```json
{"type": "web.script", "platforms": ["web"], "src": "https://pay.example.com/v3/sdk.js", "integrity": "sha384-oqVuAfXRKap7fdgcCY5uykM6+R9GqQ8K/uxy9rx7HNQlGYl1kPzQho1wx4JwY8wC"}
```
