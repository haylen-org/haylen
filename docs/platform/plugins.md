# 🧩 Plugins

This guide is for developers who make native plugins, and for app developers who add them to an app. A plugin gives Lua apps a capability that each platform implements natively, such as ads, analytics, sign-in or purchases. The guide follows the path of a plugin author. It starts with `haylen plugin new` and `plugin.json`. Then it covers the Lua API, the services of the engine, the requirements and the native part of each platform. It ends with publishing the plugin in a git repository. The [`haylen.bridge` reference](../lua-api/bridge.md) lists the Lua API that plugins build on, and the [platform bridge guide](platform-bridge.md) explains the calls and events underneath.

[Kinds of plugins](plugin-kinds.md) lists every kind of plugin with the mechanisms, contributions, store rules and platform limits of each. [Extending the engine](../core/extending.md) helps to choose between a plugin of Lua, an engine part and native parts, and lists every registry that a plugin adds to.

## What a plugin is

A plugin is a folder with four kinds of content:

- A manifest, `plugin.json`, which says what the plugin is, which parts it has and what each platform needs.
- A Lua API under `source/`, which is the same on every platform.
- Assets under `content/`, such as models, textures, sounds, fonts and data files, which the app and the plugin load through the prefix `@<id>/`, as [Content of a plugin](#content-of-a-plugin) shows.
- A native part for each platform that it supports. Apple platforms take Swift or Objective-C sources with Swift packages, and Android takes a Gradle library module in Kotlin or Java. The web takes ES modules, and the desktops take the [engine part](#engine-parts), a CMake project of a plugin of the engine contract.

```text
<id>/                 The id in dash-case, such as network-rollback or cloud-analytics.
  plugin.json         The manifest.
  README.md           What the plugin does, its setup on each platform, its parameters and its complete Lua API with examples.
  source/             The Lua API: init.lua is require('<id>') and <name>.lua is require('<id>.<name>').
  content/            The assets of the plugin, which every asset path reaches as @<id>/<path>.
  apple/              Swift and Objective-C sources, compiled into the app targets of the platforms of the plugin.
  android/            Gradle Android library module with build.gradle.kts, src/main/AndroidManifest.xml and its Java or Kotlin sources.
  web/                ES modules, among them the module that plugin.json names.
  engine/             CMake project of the engine part, which every app links in and which answers the plugin on the desktops.
  native/             CMake projects of plain native libraries that Lua calls through ffi.
```

Choose an id that names the area of the plugin and what it does. The id is also the name of the Lua module, of the folder and the start of the names of its events and types. So a vague id, such as `camera`, clashes with a file `source/camera.lua` of a game, while `device-camera` does not. A plugin of a product or a service takes its full name, and an id that has one meaning alone, such as `bluetooth`, stays simple.

A plugin needs only the folders of the platforms it supports. The paths in `plugin.json` are relative to the plugin folder and stay inside it, and the tooling checks that each one exists.

An app lists the plugins it uses in its `haylen.json`, each from its folder `plugins/<id>/`, from a folder anywhere on disk, from a git repository or from a zip archive, at its root or in a folder of it. The tooling resolves them once per target, before any backend runs: it checks every manifest, orders the plugins by their dependencies, applies the parameters and merges their contributions with those of the app. Then it puts their Lua code into the package, and the backend of the target writes their native parts into the project that it generates for the app. The engine comes from the prebuilt SDK, so a plugin never makes an app compile the engine.

The native code of an app is a plugin too, so an app reaches native code in one way only. The command `haylen app new` creates the local plugin `app` in `plugins/app/` of every new app from the template of `haylen plugin new` and lists it in `haylen.json` as `"app": {}`. Its Swift in `apple/`, its Kotlin in `android/`, its JavaScript in `web/` and its engine part in `engine/`, which answers on Windows, Linux and in the desktop player, answer the method `app.echo` with the message they receive and send the event `app.echoed`, which the Lua API of `source/` offers as `echoAsync` and `on('echoed', listener)`. The app changes the plugin into its own native code, as the [distribution guide](../tools/distribution.md#the-native-code-of-the-app) describes.

These plugins are distributable folders. They are not the built-in plugins of the engine, the C++ subsystems that `plugins::BuiltInPlugins` adds to every engine. The plugins of system capabilities, such as the camera or notifications, and the plugins that bring third-party SDKs, such as ads, analytics, crash reporting, sign-in or purchases, live outside the engine repository, in a repository of [haylen-org](https://github.com/haylen-org) with one folder for each plugin. Apps add them with `haylen plugin add`, the address of the repository and the folder of the plugin, or reference that folder of the repository in `haylen.json`. The engine repository holds no third-party SDK. Instead, [the demo plugin of the test project](#demo-plugin) uses every capability of a plugin, built on the APIs of each platform alone.

An engine plugin knows nothing of Lua. A C++ project gives its engine plugin a Lua API of its own with a `lua::Module`, which the `lua::ScriptPlugin` installs, as [a module of your own](../core/lua.md#a-module-of-your-own) shows with a complete plugin and its module.

## Make a plugin

### Create it

```sh
haylen plugin new ~/plugins/my-plugin
haylen plugin add ~/plugins/my-plugin ~/apps/my-game
```

The command `plugin new` copies `templates/plugin/` into a folder named after the id of the plugin. It puts the id into the names of the files, classes and modules. The new plugin holds these files:

- `plugin.json`, a README and `source/init.lua` with the Lua API.
- `apple/<Name>Plugin.swift`, the Apple part.
- The Android module with `<Name>Plugin.kt` in the Kotlin package `com.haylen.plugins.<id without dashes>`, or the one that `--package` names, which the Android part names. An id that is a word of Java, such as `switch`, needs a `--package`, since no part of a Java package may be one.
- `web/<id>.js`, the web module.
- The CMake project of `engine/` with the class `<Name>Engine` in C++20, the [engine part](#engine-parts) of the plugin, which every app links in, which hooks the update stage of the frame and which answers the plugin as its [desktop part](#the-desktop-part) where no native part in the language of the platform runs. It finds the installed SDK with `find_package(haylen CONFIG REQUIRED)` and compiles against `haylen::native`, which gives it the headers of the contract and nlohmann/json, and its C++ namespace is the id with underscores for its dashes and the ending `_plugin`, such as `my_plugin_plugin`. The class `<Name>Process` is a plugin of the process scope from the same library, which the `processEntry` of the part names and which writes to the log once the process starts it, and `<Name>Contract` holds what both share.
- The CMake project of `tests/` with the tests of the engine part, `<Name>EngineTests.cpp` and `<Name>ProcessTests.cpp`, which run the part through its entries with the fakes of the services of the contract in place of the engine and which `haylen plugin test` builds and runs, as [the tests of a plugin](../tools/testing.md#the-tests-of-a-plugin) describe.
- The Python package of `tooling/` with its `pyproject.toml` and `uv.lock`, a [tool extension](../tools/extensions.md) named after the id in camelCase, whose command `<id in camelCase>Echo` the command `haylen plugin run` starts and which answers the words after `--` as its result.
- The files that the repository of a plugin keeps at its root. The file `.gitignore` keeps out the build folders of the Android module and of the CMake project in `engine/`, the environments that uv makes in `tooling/`, the caches of Gradle and Kotlin, and the files of Finder and the editors. The file `.editorconfig` sets the style of text files, and `.clang-format` sets the C, C++ and Objective-C style of the engine.

Each native part answers the method `<id>.echo` and sends the event `<id>.echoed`, so a new plugin works on every platform from its first build. The Lua API wraps both with the plugin handle:

```lua
-- plugins/my-plugin/source/init.lua, as plugin new writes it.
local bridge = require('haylen.bridge')

local handle = bridge.plugin('my-plugin')
local plugin = {}

local kEvents = {echoed = true}

function plugin.echoAsync(message)
    return handle:callAsync('echo', {message = message})
end

function plugin.on(event, listener, options)
    if not kEvents[event] then
        error(string.format('The plugin "my-plugin" has no event "%s". Its only event is "echoed".', tostring(event)), 2)
    end
    return handle:on(event, listener, options)
end

return plugin
```

To see it work, make an app with `haylen app new ~/apps/my-game`, add the plugin to it with the second command above and put this in the `source/main.lua` of the app:

```lua
local haylen = require('haylen')
local plugin = require('my-plugin')

plugin.on('echoed', function(event)
    print('The plugin sent "' .. event.message .. '".')
end)

haylen.spawn(function()
    local answer, problem = plugin.echoAsync('Hello'):await()
    print(answer and 'The plugin answered "' .. answer.message .. '".' or problem)
end)
```

The command `haylen app run ~/apps/my-game` then writes `The plugin sent "Hello".` and `The plugin answered "Hello".` to the log. On a computer the engine part answers. With `--target ios-simulator`, `--target android` or `--target web` the same lines come from the Swift, the Kotlin or the JavaScript of the plugin. From here, change the method `echo` of each part into what your plugin does.

### Commands

```sh
haylen plugin add ~/plugins/ads ~/apps/my-game
haylen plugin add https://example.com/plugins/ads.git --ref 1.2.0 ~/apps/my-game
haylen plugin add https://example.com/plugins.git --ref main --path share-sheet --reference ~/apps/my-game
haylen plugin add ~/plugins/device-camera --reference ~/apps/my-game
haylen plugin update share-sheet ~/apps/my-game
haylen plugin list ~/apps/my-game
haylen plugin remove ads ~/apps/my-game
haylen project inspect ~/apps/my-game --target ios-simulator
```

| Command | What it does |
| --- | --- |
| `plugin add <folder\|repository\|archive> [app] [--ref] [--path] [--reference]` | Copies a plugin into `plugins/<id>/` of the app, replacing an earlier copy, without its git history and build outputs. The source is a plugin folder, a git repository at the branch, tag or commit that `--ref` names, its default branch otherwise, or a zip archive, an `https` address or a path whose name ends in `.zip`. The plugin lies at the root of the repository or the archive, or in the folder inside it that `--path` names, such as `share-sheet`. The copy keeps the `.gitignore`, `.editorconfig` and `.clang-format` of the plugin, which never reach the package. With `--reference`, it copies nothing and lists the folder as `path`, the repository as `git`, `ref` and `path` or the archive as `archive` and `path`, as [references](#references) describes, deletes an earlier copy and pins a repository to the commit that its ref names now and an archive to its SHA-256 in [`haylen.lock`](#haylenlock). It lists the plugin in `haylen.json` with an empty text for every required parameter, which the developer fills in, and keeps the values that the app already gives under `parameters`. It writes no default, so every other parameter takes the default of `plugin.json`, also after a newer version of the plugin changed it. |
| `plugin update <id> [app]` | Fetches the ref of a plugin that the app references in a git repository and pins the commit that it names now, or reads the archive of a plugin that the app references in a zip file and pins its SHA-256, in `haylen.lock`, which every later build takes. |
| `plugin remove <id> [app]` | Deletes the entry of the plugin in `haylen.json`, its pin in `haylen.lock` and its copy in `plugins/<id>/` of the app, while a folder or a repository that the app references stays as it is. |
| `plugin list [app]` | Lists the plugins that `haylen.json` names with their version, their platforms, where each one comes from and what keeps it from building, such as a required parameter without a value or a folder without `plugin.json`. |
| `plugin new <folder> [--id] [--package]` | Makes a plugin, as [create it](#create-it) describes. The option `--id` defaults to the folder name, and `--package` to the Kotlin package that the id gives. |
| `plugin package <folder> --target --output` | Writes a copy of a plugin whose engine part ships as binaries, as [prebuilt engine parts](#prebuilt-engine-parts) describes. |
| `plugin run <command> [app]` | Runs a command of the [tool extension](../tools/extensions.md) of a plugin of the app with the arguments after `--`. |
| `plugin test <folder>` | Builds the tests of the folder `tests` of a plugin against the desktop SDK of this machine and runs them, as [the tests of a plugin](../tools/testing.md#the-tests-of-a-plugin) describe. |
| `project inspect [app] [--target] [--config]` | Shows what the plugins give one target: the plugins in load order with their parameters, every merged contribution with its owners, and every condition of a contribution with its result. |

The argument `app` after the plugin is the app folder, the current folder by default. The options `--ref` and `--path` belong to a git repository, so with a plugin folder they fail with a sentence that says to leave them out. A `--path` that leads outside the repository, as an absolute path, through `..` or through a symbolic link, fails too. The [command reference](../reference/commands.md) lists every option and the JSON result of each command.

## plugin.json

The manifest says what the plugin is, which platforms it supports, which parts it has, which values the app gives it, and what it brings to the project of each platform. It follows the JSON Schema `tools/haylen/schemas/plugin.schema.json`, and the backend of each platform checks the fields of the contributions of its types.

```json
{
    "contract": 41,
    "id": "ads",
    "name": "Ads",
    "version": "1.0.0",
    "description": "Banner, interstitial, rewarded and app open ads with consent.",
    "platforms": ["ios", "android", "web"],
    "parts": {
        "lua": {},
        "apple": {"class": "HaylenAdsPlugin", "sources": "apple"},
        "android": {"module": "android", "class": "com.haylen.plugins.ads.AdsPlugin"},
        "web": {"module": "web/ads.js"}
    },
    "dependencies": {"consent": "1.2"},
    "permissions": ["tracking"],
    "parameters": {
        "iosAppId": {"type": "string", "platforms": ["ios"], "required": true, "description": "App id of the iOS app in the ads service."},
        "androidAppId": {"type": "string", "platforms": ["android"], "required": true, "description": "App id of the Android app in the ads service."},
        "testMode": {"type": "boolean", "default": false, "description": "Serve test ads."},
        "trackingDescription": {"type": "string", "platforms": ["ios"], "default": "Your data is used to show you more relevant ads.", "description": "Text of the App Tracking Transparency prompt."}
    },
    "contributions": [
        {"type": "apple.swiftPackage", "platforms": ["ios"], "name": "AdsKit", "url": "https://example.com/ads-kit.git", "exactVersion": "2.4.0", "products": ["AdsKit"]},
        {"type": "apple.framework", "platforms": ["ios"], "name": "AppTrackingTransparency.framework"},
        {"type": "apple.infoPlist", "platforms": ["ios"], "values": {"AdsApplicationIdentifier": "${iosAppId}", "NSUserTrackingUsageDescription": "${trackingDescription}", "SKAdNetworkItems": [{"SKAdNetworkIdentifier": "cstr6suwn9.skadnetwork"}]}},
        {"type": "android.manifestPlaceholder", "platforms": ["android"], "name": "haylenAdsAppId", "value": "${androidAppId}"}
    ]
}
```

The [reference of `plugin.json`](../reference/plugin-json.md#keys) lists every key of the manifest.

The field `contract` names the oldest version of the [plugin contract](../tools/contract.md) that the plugin was written for, and the tooling refuses a plugin written for a newer contract than the one of the engine. Each part lies in `parts`: `lua` for the Lua API, `apple`, `android` and `web` for the native parts of those platforms, and `engine` for the engine part, which answers the plugin on the desktops. A native part applies to every platform of the plugin whose backend reads it, or only to the platforms that its own `platforms` names. A platform where no native part applies runs the Lua API alone, and there calls to the native side fail with the code `noHandler`. A contribution names any platforms that the plugin supports.

The [reference of `plugin.json`](../reference/plugin-json.md) lists the keys of the parts and the parameters, the placeholders and every type of contribution with its fields and how it merges.

### Validation

The tooling loads every plugin that `haylen.json` lists from where its entry takes it, and checks each `plugin.json` against its schema and the fields of its contributions against the types of their backends. It checks the values of the app against the parameters of the plugin for each platform it builds for. It fails with every problem at once, each with its file and its key. These are the problems:

- An entry with an unknown key, a `path`, `git`, `ref` or `archive` that is no text, `parameters` that are no object, or a `ref` without `git`.
- An id whose folder, or the folder or repository that its entry names, has no `plugin.json`.
- A `plugin.json` whose `id` differs from the key of its entry.
- Any problem of a `plugin.json`, such as a contribution of an unknown type, a part or a contribution for a platform that `platforms` does not list, a part that no backend reads, `source/init.lua` without the part `lua`, or a placeholder of an undeclared parameter.
- A plugin written for a newer version of the plugin contract than the one of the engine.
- A plugin whose dependency `haylen.json` does not list, or lists in an older version or another major version.
- A permission that two plugins of the app declare.
- Settings of a plugin that its schema refuses or that the plugin does not read, as [settings of a plugin](#settings-of-a-plugin) lists.
- A value for a parameter that the plugin does not declare.
- A value of the wrong type.
- A required parameter without a value for the platform.
- A `file` parameter whose file does not exist.
- Two contributions that conflict, such as one key of `Info.plist` with two values.
- A [product contribution](../reference/plugin-json.md#product-contributions) whose file does not exist or has no file for the architecture of the target, and a `launcher` that names no helper executable of its plugin.
- A prebuilt library or helper that does not run in the product of the target: a file of another system or architecture, a file that holds the intermediate code of a compiler, a Mach-O file built for a newer system than the app, and a 64-bit Android library whose loaded segments align to pages smaller than 16 KB.
- A plugin whose `platforms` leave out the platform of the target.
- A plugin of a git repository or an archive that `haylen.lock` does not pin, in a Release build.
- An archive whose SHA-256 differs from its pin in `haylen.lock`.

A parameter applies to the platforms it lists, or to every platform of the plugin when it lists none. So a missing required value and a missing file fail only the builds for those platforms. The same holds for a plugin that a platform does not support: it fails the builds for that platform alone, and the sentence names the platforms that the plugin supports.

The runtime reads `plugin.json` from the package too, for the version, the dependencies and the defaults of the parameters, and fails with a sentence that names the file when one of those has another form than the schema, since the player also runs package folders that the tooling never saw. The backends of the Apple platforms, Android and the web also write `haylen-plugins.json` into the product. The list carries what the runtime of a platform needs before the package opens, such as classes, scenes and roles. The `plugin.json` in the package keeps version, dependencies and defaults, which the engine reads on every platform, the desktop and headless players included. They are two different sets of data, not two paths.

### Load order

Plugins load in the order of `haylen.json`, except that every plugin loads after the plugins of its `dependencies` that the app lists. Two plugins that depend on each other fail the build. The same order loads the plugin classes on Apple platforms, which `haylen-plugins.json` of the app bundle lists, and the plugin classes on Android, which `haylen-plugins.json` of the APK assets lists. It also orders the web modules that the page side of the runtime loads.

## Use plugins in an app

### haylen.json

```json
{
    "plugins": {
        "ads": {"parameters": {"iosAppId": "ios-app-1234", "androidAppId": "android-app-1234", "testMode": true}},
        "cloud": {"parameters": {"servicesPlist": "config/cloud/Services-Info.plist", "servicesJson": "config/cloud/services.json"}},
        "cloud-analytics": {},
        "device-camera": {"path": "../plugins/device-camera", "parameters": {"cameraUsage": "Scans codes."}},
        "share-sheet": {"git": "https://example.com/plugins.git", "ref": "1.0.0", "path": "share-sheet"},
        "scanner": {"archive": "https://example.com/scanner-1.2.0.zip"}
    }
}
```

The key `plugins` maps the id of every plugin that the app uses to its entry, whose keys the [reference of `haylen.json`](../reference/haylen-json.md#plugins) lists.

An entry without `path`, `git` and `archive` is the folder `plugins/<id>/` of the app. The `id` of the `plugin.json` equals the key of its entry. The values of `parameters` are plain JSON values, and a parameter that the app leaves out takes its default. The README of every plugin lists its parameters.

A `file` parameter is a path relative to the app folder. Files such as `Services-Info.plist` and `services.json` belong outside `source/` and `content/`, for example under `config/`. So they never ship in the package, and the backends copy them into the generated projects that need them.

### Settings of a plugin

A plugin takes settings that apply to the whole app, and that it reads while the app runs, from the `settings` of its entry in the `plugins` of `haylen.json`. The [`settings`](../reference/plugin-json.md#settings) of its `plugin.json` give the JSON Schema of the object.

```json
{
    "plugins": {
        "maps": {"settings": {"style": "dark", "zoom": 12}}
    }
}
```

Parameters fill in the native project when the app builds, such as a key of a service in the `Info.plist`, and the native parts receive them, while the Lua API and the engine part of the plugin read settings only while the app runs. So a parameter is one plain value, and settings take any shape that their schema allows, such as a list of objects. One entry holds both:

```json
{
    "plugins": {
        "maps": {
            "parameters": {"iosApiKey": "ios-key-1234"},
            "settings": {"style": "dark", "zoom": 12}
        }
    }
}
```

When the app builds, the tooling checks the settings of every plugin against its schema, and an app that gives none as an empty object, and fails with every problem at once:

- A value that the schema refuses or a key that it requires, with the key as the app writes it, such as `plugins.maps.settings.style`.
- A parameter among the settings, or a setting among the parameters, with the key where it belongs.
- Settings of a plugin whose `plugin.json` has no `settings`, which nothing would read.
- A schema that is no valid JSON Schema.

When the app runs, the Lua API of the plugin reads them as the table [`handle.settings`](../lua-api/bridge.md#nativeplugin), which is empty when the app gives none, and its engine part as JSON text through `getSettings` of the service `haylen.core.AppConfig`, which answers an empty text then. Every key at the top of `haylen.json` belongs to Haylen, so a plugin never adds one, and a key that Haylen gains later never takes a name from a plugin.

A plugin that takes the place of a part of the engine, such as the 2D physics, also reads the section of that part, such as `physics2d`. The definition of its engine part names the section in `configSections`, and the service hands it over through `getSection`.

### References

A plugin that lives outside the app, such as one that several apps share or one that its author works on next to an app, stays where it is. The entry of `haylen.json` names its folder with `path`, its repository with `git` and `ref`, or a zip file of it with `archive`, such as the release of a closed plugin that its author publishes as one file. A repository or an archive that holds several plugins, one in each folder, adds `path` with the folder of the plugin. The command `plugin add` with `--reference` writes such an entry, with the path relative to the app folder after it resolved the symbolic links of both, such as `/tmp` of macOS, which leads to `/private/tmp`. A folder that shares no folder with the app but the root of the file system, or lies on another drive of Windows, stays absolute, since a path through the root breaks once the app moves:

```sh
haylen plugin add ../plugins/device-camera --reference
haylen plugin add https://example.com/plugins.git --ref 1.0.0 --path share-sheet --reference
haylen plugin add https://example.com/scanner-1.2.0.zip --reference
```

The tooling fetches each repository into `build/plugin-repositories/`, in a checkout of its own for each address and commit, at the commit that [`haylen.lock`](#haylenlock) pins. A full commit in `ref` needs no pin, and the checkout of a commit never fetches again. The tooling reads each archive from its `https` address, or from its path, absolute or relative to the app folder, checks its SHA-256 against the pin of `haylen.lock` and unpacks it into `build/plugin-archives/`, in a folder of its own for each SHA-256, so a pinned archive downloads once and an archive whose bytes differ from its pin stops the build. An address that is not `https` is refused, so nothing on the way changes the plugin. A reference and a copy of the same plugin in `plugins/<id>/` of the app stop the build, since a player that runs the folder directly would take the copy.

### haylen.lock

The file `haylen.lock` next to `haylen.json` pins every plugin that the app references in a git repository to one commit and every plugin that it references in an archive to the SHA-256 of that file, so every machine and every build takes the same code. The app keeps it in its repository. The commands `plugin add --reference` and `plugin update` write it, `plugin remove` deletes the pin, and no other command changes it.

```json
{
    "version": 1,
    "plugins": {
        "share-sheet": {"git": "https://example.com/plugins.git", "ref": "1.0.0", "commit": "4f2c9e1b7a3d5c8e0f6a2b9d1c7e3f5a8b0d2c4e"},
        "scanner": {"archive": "https://example.com/scanner-1.2.0.zip", "sha256": "9b1e4c7a2d5f8e0b3c6a9d2f5e8b1c4a7d0e3f6b9c2a5d8e1f4b7c0a3d6e9f2b"}
    }
}
```

A pin counts only while its `git` and `ref`, or its `archive`, equal those of the entry in `haylen.json`, so an entry that moves to another ref or archive needs `plugin update` again. A Debug build of a plugin without a pin takes the branch or tag, or the archive, as it is now. A Release build takes only pinned plugins, and stops at one without a pin with a sentence that names the command `haylen plugin update <id>`.

### The package

For every plugin that `haylen.json` lists, the package carries `plugins/<id>/plugin.json`, `plugins/<id>/source/` and `plugins/<id>/content/`, next to `haylen.json`, `source/` and `content/`, wherever the plugin comes from. So the runtime never resolves a reference. The staged package of every build, the zip of `haylen app zip`, the bundled package of the Apple apps, the assets of Android and the `app.zip` of the web all hold them. Nothing else of a plugin folder ships in the package: its native parts reach the generated projects, and its README stays behind.

The target `player` runs the staged package in the build folder of the app, which every run brings up to date first. Its development server watches the folders of the referenced plugins too, and it pushes their saved files under `plugins/<id>/` as hot reload does for the files of the app. A player that runs an app folder directly, such as `haylen --dev <folder>`, finds no referenced plugin there and stops with a sentence that names the plugin and the missing `plugins/<id>/plugin.json`.

### What each project receives

The backend of every target generates the native project of the app from its template, the resolved plugins and `haylen.json`, under the build folder of the app. The project is disposable: nobody edits it, and the same inputs write the same files. So a plugin brings everything its native part needs through its contributions, and the app through the sections of `platforms` in `haylen.json`, as the [distribution guide](../tools/distribution.md) describes.

#### Apple platforms

The Apple backend generates one XcodeGen project for each target, with one app target for the platform of the target:

1. The app target compiles the `sources` of the Apple parts of the plugins where they lie in the plugin folders, which Xcode synchronizes, next to the `sources` of the `apple` section of `haylen.json` and the `cpp` sources of a C++ app.
2. It links the products of every `apple.swiftPackage`, which Swift Package Manager of Xcode resolves at their exact versions, the system frameworks of every `apple.framework`, and the libraries of every `productLibrary`, embedding and signing the dynamic ones and linking the static ones, as their Mach-O files say. It copies every `productFile` and `license` into the resources of the bundle and, in a Mac app, every `helperExecutable` into `Contents/Helpers`. A framework that the engine already links joins the target once.
3. It joins the `Info.plist` of the template of the platform with the keys of the engine and the `apple.infoPlist` contributions of the plugins and the app. The `apple.entitlements` contributions make the entitlements of the app, and the `apple.privacy` contributions join the privacy manifest of the engine. Every conflict fails, as [contributions](../reference/plugin-json.md#contributions) describes.
4. It copies every `apple.resource` to the root of the app bundle, runs every `apple.buildScript` as a post-build phase and adds a target for every `apple.appExtension`, which the app embeds.
5. It writes `haylen-plugins.json` at the root of the app bundle, which lists, in load order, the id, the version and the parameter values of every plugin whose Apple part names a class or that brings an `apple.scene` for the platform, with the class in `class` and the scenes in `scenes`, each with its `role`, `delegateClass` and `sceneClass`. A plugin resource of that name fails the preparation.

Swift sources reach the engine through the bridging header `HaylenBridging.h` of the project. Every `apple.scene` joins the scene manifest of `Info.plist`, as [scenes of plugins](#scenes-of-plugins) describes. The runtime reads the plugin classes, their scenes and their order from that list, as [the Apple plugin class](#the-apple-plugin-class) describes. Since every target has a project of its own, a plugin that lists `ios` and leaves out `catalyst` simply brings nothing to the Mac Catalyst app.

#### Android

The Android backend writes the parts of the plugins into the Gradle project that it generates for the app:

1. It copies the library module that the Android part of every plugin names into `plugins/<id>/` of the project. The file `settings.gradle.kts` includes it as the project `:plugins:<id>`, so a plugin may have any id, that of the module `app` included, and `app/build.gradle.kts` depends on it. A plugin brings one module. The module of a plugin whose `dependencies` name plugins with modules gets them as `api(project(":plugins:<dependency>"))` at the end of its build script, as [dependencies between native parts](#dependencies-between-native-parts) describes.
2. It adds the address of every `android.mavenRepository` contribution to the repositories of `settings.gradle.kts` and of the build classpath, once and in the order of the plugins.
3. It puts the plugin marker of every `android.gradlePlugin` contribution, `<id>:<id>.gradle.plugin:<version>`, on the build classpath of the root `build.gradle.kts`, and `app/build.gradle.kts` applies each one by its id. A `plugins {}` block takes only literal ids, so a list that changes per app goes through the build classpath.
4. It adds every `android.manifestPlaceholder` contribution to the `manifestPlaceholders` of `app/build.gradle.kts`, where the manifests of the plugin modules find them when the manifests merge.
5. It copies the file or folder of every `android.projectFile` contribution, such as `services.json` for `app/`, to its path in the project.
6. It writes the attributes and children of every `android.manifest` contribution into the `application` element and the activity of the engine in the manifest of the app, which is how a plugin reaches that activity, such as for picture in picture, for the category of a game for cars or for the categories of the launchers of glasses. Two owners that give one attribute different values stop the preparation with both named.
7. It writes `app/src/main/assets/haylen-plugins.json`, which lists the id, the version and the parameter values of every plugin with a native part on Android, in load order, with the plugin class that its Android part names in `class`.

The manifest of every module merges into the app, with its permissions and its other entries, together with the manifests of the libraries that the module depends on. A permission that only some apps of the plugin need comes through an [`android.permissions`](../reference/plugin-json.md#android-contributions) contribution with its condition `when` instead, which the backend writes into the manifest of the app and `haylen project inspect` shows with its owner and its condition. Every plugin module depends on `dev.haylen:haylen-plugin-api`. The manifest of the app declares the provider that starts the plugin classes that `haylen-plugins.json` names when the app process starts, as [the Android plugin class](#the-android-plugin-class) describes, and only when a plugin of the app has a plugin class. So an app without plugin classes has no provider. A permission that `removedPermissions` of `platforms.android.manifest` in `haylen.json` removes stays out of the merged manifest. The verification of the built app warns about every plugin that needs it, and the plugin answers with `unsupported` at run time.

#### Web

The web backend copies the folder of the module that the web part of every plugin names to `plugins/<id>/` of the site. It lists `{id, version, parameters, module}` in `haylen-plugins.json` at the root of the site, in load order, where `parameters` holds the values of the parameters of the plugin with the defaults applied and `module` is the path of its module in the site, with `scripts`, the scripts of its SDKs with their hashes, and `userActivation`, the methods that need an input of the person, when it has them. The page downloads the list together with `config.json`. The other contributions of the plugins make the policy, the web app manifest, the service worker and the `.well-known` files of the site, as [the site of a plugin](#the-site-of-a-plugin) describes.

The loader names the list as `Module.haylen.pluginList`, and the page side of the runtime reads it as soon as its script runs, while the module still downloads and compiles. The import map that the tooling writes into the head of the page maps `haylen-plugin:<id>` to the module of every plugin, so the module of a plugin imports the module of a plugin it depends on by that name. The page loads the scripts of the SDKs and imports every module at once, and before the app starts it makes the class that each module exports as its default export and calls its `start(context)`, in load order, with the context that `Module.haylen.createPluginContext(id, parameters, userActivation)` makes with the `parameters` of the plugin, which the module reads as `context.parameters`, and it waits for the promise that `start` may return. A list that cannot be read, a script that does not load, a module that fails to import or a `start` that fails keeps the app from starting and shows the error on the loading page. A site isolated across origins cuts the popups of screens off from the app, so the preparation of a site whose policy sets `crossOriginIsolated` while plugin modules register screens stops and names them.

#### Native libraries

The [`native`](../reference/plugin-json.md#native-libraries) of `plugin.json` joins the native libraries of the plugin to those of the app, so the backend builds and places each one like an entry of the `native` section of `haylen.json`, as the [native code guide](native.md#packaging-libraries-with-an-app) describes, on the platforms of the library.

#### The engine part

Every app of the plugin links its [engine part](#engine-parts) in on every platform and lists it in `HaylenAppPlugins.cpp`, and the desktop player loads it as a library, as the [engine parts of the generated projects](../tools/distribution.md#engine-parts) describe.

#### C++ apps

C++ apps take plugins the same way, through the same backends as Lua apps, since the kind of an app changes only what compiles into it. Their package holds `plugin.json` and `source/` of every plugin at `plugins/<id>/`, and their generated projects take the Apple, Android, web and desktop parts of the plugins as the projects of Lua apps do.

### Content of a plugin

The assets of a plugin live in its folder `content/`, and the package carries them in `plugins/<id>/content/`. Every asset path that starts with `@` and the id of a plugin names a file of that folder, so `@ocean-kit/models/buoy.glb` is the file `content/models/buoy.glb` of the plugin `ocean-kit`. The prefix works wherever an asset path works: the loads of `haylen.assets`, the textures, fonts, sounds, maps, shaders and models that the modules of the engine read, the paths that one asset names inside another, `assets.list`, preload groups and the delivery rules of `haylen.json`.

```lua
local assets = require('haylen.assets')

-- Reads `plugins/ocean-kit/content/models/buoy.glb` from the package.
local buoy = assets.load('@ocean-kit/models/buoy.glb')
local waves = assets.list('@ocean-kit/sounds')
```

A plugin loads its own assets with its own id, so its Lua code works in every app that lists it. A path never leaves the content of its plugin, and the files of a plugin outside `content/`, such as its manifest and its Lua modules, are no assets. A path with the id of a plugin that the app does not list fails with `The asset "<path>" is in the content of the plugin "<id>", which the app does not list. Add the plugin to "plugins" of "haylen.json".`.

The content of a plugin ships like the content of the app. A protected release keeps it in its content domain, encrypted with the content of the app, and the `delivery` rules of the `content` section of `haylen.json` decide when each file reaches the device, with patterns such as `@ocean-kit/**`. Hot reload reads a saved file of the content of a plugin again, and the development server pushes it from the folder of a referenced plugin. The shaders under `content/shaders/` of a plugin compile with the shaders of the app, as [compiling shaders](../graphics/shaders.md#compiling) describes.

## The Lua API of a plugin

### Modules

The Lua API of a plugin lives in `source/` of its folder, and the package carries it as `plugins/<id>/source/`.

- The call `require('<id>')` loads `plugins/<id>/source/init.lua`.
- The call `require('<id>.<name>')` loads `plugins/<id>/source/<name>.lua` or, when that file is missing, `plugins/<id>/source/<name>/init.lua`. Dots of the name are folders, like any module.

Only the plugins that `haylen.json` lists have modules, so `require` looks for any other name in `source/` of the app. Plugin modules load like the modules of the app: as text in development, and as the bytecode of a protected release in release builds. Their chunk names are their paths in the package, so errors point at files such as `plugins/ads/source/init.lua`. An app in development restarts when a module or the `plugin.json` of one of its plugins changes, like it does for its own modules.

A module of the app whose first name part is the id of a plugin could never load, because `require` finds the module of the plugin first. So the app stops on the error screen when it starts, before `source/main.lua` runs, with both files named: `The app module "source/ads/banner.lua" has the name "ads.banner", which "require" resolves to "plugins/ads/source/banner.lua" of the plugin "ads". Rename the module of the app.`

### The plugin file

A plugin that runs Lua of its own keeps it in `source/plugin.lua`, which returns the table of the plugin. The file is the Lua part of the plugin, which joins the [plugin set](../core/plugins.md) of the engine in every app that runs Lua, a C++ app with Lua included, as a plugin with the id of the plugin, or with `.lua` after the id when the engine part of the plugin holds that id, such as `maps.lua`. It starts after the Lua layer, the tools of development, so the debugger halts in it, and the plugins that the `dependencies` of its `plugin.json` name, otherwise in the order of the ids, before the autoloads and `source/main.lua` run, and it stops in the reverse order after the scripts of the app stopped. The table takes these keys, and its other keys stay its own, such as its helpers.

| Key | Type | Meaning |
| --- | --- | --- |
| `start` | function | Runs as a method once the hooks and services of the plugin are in place. What it registers without an `owner`, such as a listener or a timer, belongs to the plugin. |
| `stop` | function | Runs as a method when the plugin stops, the last plugin first, after the autoloads stopped and the services of the plugin left. Then everything that the plugin owns ends. |
| `hooks` | list of tables | Functions in the stages of the frame, each a table with the name of its `stage`, its function `run`, which receives the seconds of the step as [`stages.add`](../lua-api/stages.md) describes, and its `before` and `after`. They belong to the id that the plugin takes in the set, so other plugins and scripts order themselves around them by that id. |
| `provides` | table | Tables or objects that scripts reach with [`plugins.service(name)`](../lua-api/plugins.md#pluginsservicename), by names that start with the id of the plugin, such as `maps.Geocoder`, and the tables of the services of the contract that `parts.lua.provides` of its `plugin.json` declares, as [services of the contract](#services-of-the-contract-in-lua) describes. |
| `wraps` | table | Functions that make the wrapper of each service of the contract that `parts.lua.wraps` of its `plugin.json` declares, by the name of the service, as [wrapping a service](#wrapping-a-service-in-lua) describes. |
| `contributes` | table | The entries that the plugin adds to each registry of the contract that `parts.lua.contributes` of its `plugin.json` declares, by the name of the registry, as [contributing to a registry](#contributing-to-a-registry-in-lua) describes. |

```lua
-- plugins/maps/source/plugin.lua
local Maps = {}

Maps.Geocoder = {}

function Maps.Geocoder.lookup(place)
    return Maps.places[place]
end

function Maps:start()
    self.places = {Lisbon = {38.72, -9.14}}
end

-- Moves the markers once the scripts of the app updated, every frame.
Maps.hooks = {
    {stage = 'haylen.stage.lateUpdate', run = function(seconds) Maps.moveMarkers(seconds) end, after = {'haylen.lua'}},
}

Maps.provides = {['maps.Geocoder'] = Maps.Geocoder}

function Maps.moveMarkers(seconds)
end

return Maps
```

A file that returns no table, a key of the wrong type, a hook without its `stage` or its function `run`, a stage that the frame does not have, a service whose name does not start with the id of the plugin and a dependency that `haylen.json` does not list stop the app on the error screen as it starts, with a sentence that names the plugin. A change of `source/plugin.lua` in development restarts the app, since the plugin started with it.

#### Services of the contract in Lua

The plugin file gives a service of the [plugin contract](../core/plugins.md) to the other plugins, the engine itself included, when `parts.lua.provides` of its `plugin.json` names the service and the `provides` of the file holds a table under that name. The plugin set reads the list before any Lua runs, so the plugins that require the service start after the Lua part, and `engine.choose` of `haylen.json` picks it over a provider of the engine, as [replacing a part of the engine](../core/plugins.md) describes. A Lua plugin belongs to an engine, so it gives none of the [services of the process](../core/plugins.md#services-of-the-process), such as the clipboard, and the app stops on the error screen with the name of the service. Each function of the service calls the method of the table with the same name, with the table first and then the arguments of the call, and reads its result back from what the method returns. The table gives every function of the service, as the reference lists them, and the app stops on the error screen as it starts, with the name of the first function that is missing. The functions of the example answer a callback, so each one returns the table of its answer.

```json
"parts": {"lua": {"provides": ["haylen.storage.Files"]}}
```

```lua
-- plugins/showroom/source/plugin.lua
-- The files of an app that runs in a shop window, which stay in memory, so every visitor finds the app as new.
local Files = {contents = {}}

function Files:read(path)
    local bytes = self.contents[path]
    return {found = bytes ~= nil, bytes = bytes or ''}
end

function Files:write(path, bytes)
    self.contents[path] = bytes
    return {}
end

function Files:remove(path)
    local removed = self.contents[path] ~= nil
    self.contents[path] = nil
    return {removed = removed}
end

function Files:list(folder)
    local paths = {}
    for path in pairs(self.contents) do
        if folder == '' or path:sub(1, #folder + 1) == folder .. '/' then
            paths[#paths + 1] = path
        end
    end
    table.sort(paths)
    return {paths = paths}
end

return {provides = {['haylen.storage.Files'] = Files}}
```

Every value of the contract has one form in Lua, in the arguments that a method receives and in what it returns:

| Value | Lua form |
| --- | --- |
| Numbers, booleans and texts | Numbers, booleans and strings. |
| Characters | Strings of one character, and `nil` for none. |
| Vectors, matrices, quaternions, colors, rectangles and 2D transforms | The values of `haylen.math`. |
| Enums | The names of their values, such as `'fill'`. |
| Names | Strings. |
| Handles and owners | Integers. An owner that a script passes may also be a table or an object that owns what it registers, such as a scene, or nothing for the default owner. |
| Variants | Lua values, with tables for lists and maps. The values of `read`, `write` and `invoke` of the service `haylen.core.Types` may also be objects of registered types, which every other variant refuses, since its receiver may keep it. |
| Bytes | Strings, and a script may also pass a view of [`dataview`](https://github.com/varn-org/varn/blob/main/docs/lua-api/dataview.md). |
| Views | Views of `dataview`, which share their memory with native code. |
| Instances | The objects of registered types, such as a node. |
| Structs | Tables with the names of their fields. |
| Lists | Tables of the forms of their items. |
| Callbacks | Callable objects, which a script calls with the table of the value and releases with `release`, and functions, or a callback that the script received, where a script hands a callback over. |
| Sinks | Callable objects that live for the call that hands them over, and functions, or a sink that the script received, where a script hands a sink over. |
| Objects of interfaces | Objects with the methods of the interface, and tables with those methods, or an object that the script received, where a script hands one over. A table gives the function `release` only when it has something to do as the engine lets the object go, such as a player who leaves a lobby. A missing object is `nil`, which a script hands over only where the reference of the [plugin contract](../reference/contract.md) writes `or none` after the type, while `nil` for any other object is an error. Some interfaces have objects that scripts call and never implement, such as the `parent` of the options of a timer, whose `getProcessMode` tells the mode that the timer follows, and a table in the place of one is an error with the reason. An object of an interface that stays out of Lua, such as a kind of behavior node that `find` of `haylen.ai.BehaviorNodes` returns, has no methods, so a script only hands it on as it is. Where the reference writes `taken` before the type, such as the `scene` of `pushScene`, the call takes the object over, also when it fails, and so does the caller of a function of the plugin that returns an object with the function `release`. A later use of the object in the script is an error that names who has it, so a script reads what it needs from an object before it hands it over. A function of the plugin that receives a `taken` object owns it, and calls its `release` or hands it on, also before it raises an error. |

An object or a sink that the engine lends to a method lives only for that call, so the method calls it there and keeps nothing of it. A table that a script hands over as an object lives for the call, or until the owner of the call ends when the call takes an owner, such as the `add` of a registry. The engine keeps one object for each table that a method gives it, so the `find` of a registry that a script provides must return the same table for the same entry, never a new one at each call. An object with a method `release`, such as the motion of a tween, is the exception: every table is an object of its own until the engine calls its `release`, once. The engine calls no `release` after the plugin stopped, so the `stop` of the plugin lets go of what its objects still hold.

Lua runs only on the frame thread, so a Lua plugin gives only the services whose functions all run there. The app stops on the error screen as it starts, with the reason, when the list names a service that a function of another thread has, such as `haylen.core.Log`, or that the key `lua` of its description keeps out of Lua, such as the content keys of `haylen.content.KeyProviders`, which the engine part of a plugin gives instead. It stops too when the table of a declared service is missing, and when the file gives a table under the name of a service of the engine that the list does not declare. A failure of a method reaches the caller as the failure of its call, and a function that answers no failure shows it on the error screen. A function whose last parameter is a callback and that returns nothing, such as the requests of `haylen.ui.LanguageProvider`, answers in one of three ways: its method returns the table of the answer, returns a promise that resolves with it, or returns nothing and calls the callback itself, in the call or in a later frame. A promise that rejects answers the call as failed, with its message and, where the answer has a state of the same name, its code, such as `cancelled` for a sign-in. An answer without a way to say that it failed, such as those of `haylen.ui.LanguageProvider`, comes empty, and the failure shows on the error screen unless its code is `cancelled`. The reference of the [plugin contract](../reference/contract.md) lists the thread and the values of every function.

#### Wrapping a service in Lua

A plugin stands in front of a service of the contract when `parts.lua.wraps` of its `plugin.json` names the service and the `wraps` of the file holds a function under that name. The function receives the provider that the plugin wraps, an object with the functions of the service, and returns the table that serves the service from then on, which calls the provider inside it as it needs. So a plugin counts, checks or changes what passes through a service without replacing it. A function that the service lets its providers leave out and that the table lacks reaches the provider inside by itself, so the plugin goes on when the service gains one.

```json
"parts": {"lua": {"wraps": ["haylen.storage.Preferences"]}}
```

```lua
-- plugins/counter/source/plugin.lua
local Counter = {writes = 0}

Counter.wraps = {
    ['haylen.storage.Preferences'] = function(inner)
        local service = {}

        function service:set(key, value)
            Counter.writes = Counter.writes + 1
            inner:set(key, value)
        end

        -- Every other function goes to the provider inside.
        return setmetatable(service, {__index = function(_, name)
            return function(_, ...) return inner[name](inner, ...) end
        end})
    end,
}

return Counter
```

#### Contributing to a registry in Lua

A plugin adds entries to a registry of the contract, such as an easing curve, a scene type, a layer of the UI or a source of the texts of a language, when `parts.lua.contributes` of its `plugin.json` names the registry and the `contributes` of the file holds a list of entries under that name. Each entry is a table whose keys are the parameters of the `add` of the registry, which the reference of the [plugin contract](../reference/contract.md) lists, without the owner: the plugin owns every entry it contributes, so its entries leave the registry as it stops. An object of an interface in an entry is a table with the methods of the interface.

```json
"parts": {"lua": {"contributes": ["haylen.tweens.Easings"]}}
```

```lua
-- plugins/curves/source/plugin.lua
local Half = {}

function Half:apply(progress)
    return progress * 0.5
end

return {contributes = {['haylen.tweens.Easings'] = {{name = 'curves.half', easing = Half}}}}
```

The app stops on the error screen as it starts when the list names no registry whose `add` takes an owner on the frame thread and objects that a table gives, when the file gives no list for a declared registry, and when an entry names a key that the `add` does not take or its owner.

### The plugin handle

The function [`bridge.plugin(id)`](../lua-api/bridge.md#nativeplugin) returns the handle of a plugin, which its Lua modules use to reach its native part. The handle has the `id`, the `version`, the `parameters` with the parameter values that the native parts receive too, and `native`, which tells whether the native part runs on this platform. Its methods `callAsync`, `send` and `on` reach the methods and events of the plugin. Its methods `videoStream`, `audioStream` and `openScreenAsync` reach its [streams](#streams) and [screens](#plugin-screens). The function `bridge.plugins()` lists the plugins of the app with their `id`, `version` and `native`.

### Names and platforms

- Methods and events of plugins use camelCase names. The native parts register and send them under the same names, and their contexts put the id in front.
- A platform without the native part of a plugin answers its calls with the code `noHandler`. The field `handle.native` tells the Lua API whether the native part exists at all.
- A native part that cannot offer a method on its platform fails the call with the code `unsupported` and a message that says why. So the Lua API stays the same everywhere.
- The Lua API wraps every method and screen in a function of its own, so apps never write method names.
- The events of a plugin reach `on(event, listener, {owner})` of its module, as those of the modules of the engine do, and `supported()` tells whether the native part runs on the platform.
- A name that the table of `source/init.lua` does not have raises an error where a script reads it, such as `The plugin "camera-scanner" has no member "scann". Did you mean "scan"?`, so a call of an earlier or a misspelled name never reads `nil` in silence. It holds for the table that `require('<id>')` returns, of every plugin, a closed one and one in the folder of the app included. `rawget` reads a name that may be missing, and a table with a metatable or an `__index` of its own answers its names itself.
- The Android part of a plugin logs under its id as the tag of `android.util.Log`, such as `Log.i("camera-scanner", ...)`. So the log that `haylen app run` streams from an Android device shows its lines next to those of the engine.

```lua
-- plugins/game-center/source/init.lua
local bridge = require('haylen.bridge')

local handle = bridge.plugin('game-center')
local gameCenter = {}

-- Signs the player in and returns a promise that resolves with {playerId, displayName}.
function gameCenter.signInAsync()
    return handle:callAsync('signIn', {showUi = handle.parameters.showSignInUi})
end

function gameCenter.submitScore(board, score)
    handle:send('submitScore', {board = board, score = score})
end

-- The native part sends playerChanged retained, so a listener added after launch still hears the player that signed in on its own.
function gameCenter.on(event, listener, options)
    if event ~= 'playerChanged' then
        error('The only event of "game-center" is "playerChanged".', 2)
    end
    return handle:on(event, listener, options)
end

-- Whether the native part runs on this platform. Without it every call fails with a code and a sentence.
function gameCenter.supported()
    return handle.native
end

return gameCenter
```

```lua
-- source/main.lua
local async = require('async')
local gameCenter = require('game-center')

gameCenter.on('playerChanged', function(player) print('Playing as ' .. player.displayName .. '.') end)
async.spawn(function()
    local player, message = gameCenter.signInAsync():await()
    print(player and player.playerId or message)
end)
```

## Engine services

The engine offers the native parts of plugins a few services on every platform. Native code reaches them through the plugin context of its platform, from any thread, and the engine applies them on the frame thread at the start of the next frame. The headless platform of the tests drives them the same way, as the [testing guide](../tools/testing.md) describes.

### Reserved edges

A native view over the app, such as a banner ad, reserves the edge of the screen it sits on. It reserves under a key of its own, with insets in the units of the window: points on Apple platforms and the web, and pixels of the window on Android. The safe area of the app becomes the safe area of the device, widened edge by edge to the largest reservation on that edge. So UI anchored to the safe area moves out of the way of the view on its own. The event `windowSafeAreaChanged` announces the change, and [`viewport.reservedInsets()`](../lua-api/viewport.md#viewportreservedinsets) reports the reservations in design units.

A view reserves again when it moves or changes size, and releasing its key gives the edge back. Reservations belong to the platform, so they outlive an app that restarts under them. The overlays of the plugin contexts reserve for the views they place with `reserve` set in their placement.

```lua
local events = require('haylen.events')
local viewport = require('haylen.viewport')

events.on('windowSafeAreaChanged', function(safe)
    print('The safe area is', safe.x, safe.y, safe.width, safe.height)
    print('The views of plugins reserve', viewport.reservedInsets())
end)
```

### Covering the app

Native UI that covers the app, such as a full screen ad, a consent form, a sign-in sheet or a purchase dialog, calls `coverApp` of its context when it shows, which returns a cover, and `release` of that cover when it goes away, `releaseCover` in Objective-C. Covers are counted, so they nest, and each one ends itself alone.

- While any cover lasts, the app is `inactive`, halted and muted, whatever its lifecycle options say. The function `haylen.appCovered()` returns `true`, and the app hears the usual events `appInactive` and `appActive`.
- The engine draws one frame once the cover begins, which stays on screen under the native UI. It draws no more until the cover ends, since a halted app would draw the same frame again.
- When the last cover ends, the app comes back as it was, as the [lifecycle guide](../core/lifecycle.md#covered-by-native-ui) describes.
- A cover ends once. A second `release` changes nothing, and a cover that a plugin left open ends with the window of the app.

Engine parts cover the app with `cover` of `haylen.platform.Covers`, whose cover ends with its `release`. A [screen](#plugin-screens) of a plugin covers the app on its own, so a native part never covers the app for its screens.

```lua
local events = require('haylen.events')
local haylen = require('haylen')

events.on('appInactive', function()
    print('Covered by native UI: ' .. tostring(haylen.appCovered()) .. '.')
end)
```

### Events of the engine

A native part hears the events of the engine and of the plugins of the app with `on(event, handler)` of its context, by the name that a script gives the event, such as `appErrorRaised`, `appBackground` or `languageChanged`, without the id of the plugin in front. The handler receives the registered fields of the event as one JSON object on the main thread, until the connection that `on` returns ends. Only the events that some native part listens to cross from the engine, once for each event however many parts hear it. A name that no event of the engine or of its plugins has is logged once the app started, and its listener never hears anything. The engine part of a plugin hears the same events through `haylen.core.Events` of the [plugin contract](../reference/contract.md) on the frame thread, which is how the [desktop part](#the-desktop-part) of a plugin hears them.

| Native part | Hears an event with |
| --- | --- |
| Web | `context.on(event, (fields) => ...)`, which returns a connection with `disconnect()`. |
| Apple | `[context on:event handler:^(NSDictionary* fields) { ... }]`, `context.on(_:handler:)` in Swift, which returns a `HaylenConnection`. |
| Android | `context.on(event, fields -> ...)` with a `HaylenListener` that receives a `JSONObject`, which returns a `HaylenConnection`. |
| Engine part | `on` of `haylen.core.Events` with the type that `find` of `haylen.core.Types` names, whose properties the type registry reads. |

Every error that stops the app, the one its error screen shows, is the event `appErrorRaised` with `{phase, message, file, line, traceback, frames}`. The text `traceback` is the stack of the Lua code, and the list `frames` holds `{source, line, function, kind}` from the innermost call outward, with the kind `script`, `native` or `main`. A crash reporter records it as a non-fatal error whose frames are the frames of the Lua stack.

```swift
context.on("appErrorRaised") { fields in
    let frames = fields["frames"] as? [[String: Any]] ?? []
    Reporter.recordError(fields["message"] as? String ?? "", frames: frames)
}
```

### What an app opened

The native part of a plugin belongs to the process or to the page, while the app that uses it may restart, such as after an error or with `haylen.requestRestart()`. So a banner, a camera, a connection or a timer that the app opened through the plugin would go on under the next app, which knows nothing of it. The engine sends the event `appStopping` as each app stops, before the next one starts, and the native part ends there everything that the app opened. The next app then starts with nothing open and opens what it needs again.

In Swift:

```swift
func start(with context: HaylenPluginContext) {
    context.on("appStopping") { [unowned self] _ in
        self.stopCapture()
        self.hideBanner()
    }
}
```

In Objective-C:

```objc
- (void)startWithContext:(HaylenPluginContext*)context {
    [context on:@"appStopping" handler:^(NSDictionary* fields) {
        [self stopCapture];
        [self hideBanner];
    }];
}
```

In Kotlin:

```kotlin
override fun start(context: HaylenPluginContext) {
    context.on("appStopping") {
        stopCapture()
        hideBanner()
    }
}
```

In Java:

```java
@Override
public void start(HaylenPluginContext context) {
    context.on("appStopping", fields -> {
        stopCapture();
        hideBanner();
    });
}
```

In JavaScript:

```js
start(context) {
    context.on("appStopping", () => {
        this.stopCapture();
        this.hideBanner();
    });
}
```

The engine part of a plugin needs no event. Every engine makes a part of its own, which the engine stops with the app, so the part ends what it opened in the `stop` of its definition:

```cpp
void MyPluginEngine::stop(void* self) {
    auto* plugin = static_cast<MyPluginEngine*>(self);
    plugin->stopCapture();
    plugin->hideBanner();
}
```

- **Calls that still wait.** A permission prompt or a connection may answer after the app stopped. The bridge [gives up the calls](platform-bridge.md#timeouts-and-cancellation) of an app that stops, so a handler that waited checks its call before it opens anything: `try Task.checkCancellation()` in Swift, the `signal` of the call in JavaScript and `reply.onCancel` on Android.
- **What goes on by design.** A plugin may keep something for the next app, such as music that plays on in the background, a purchase or the last error of the app. Say so in its README, and send what the next app has to hear as a [retained event](#retained-and-batched-events).
- **The end of the plugin.** The method `stop` of a plugin class is another moment. The runtime calls it once, when the app ends for good on Android or the page goes away, and never for a restart.

### Native crashes

The engine catches native crashes itself and writes a report that the next start of the app reads, as the [debug reference](../lua-api/debug.md#crashes-and-breadcrumbs) describes. It handles the fatal signals on macOS, iOS, iPadOS, tvOS, Mac Catalyst, Linux and Android, and the unhandled exceptions on Windows. A crash reporter of a plugin receives every crash too, whichever of the two installs its handlers first.

On every platform but Android, the platform runtime installs the handlers of the engine as the process starts, before the native parts of plugins load, and provides the reports through the service `haylen.platform.CrashReports` of the [plugin contract](../reference/contract.md). A crash reporter that a plugin starts later keeps them as the handlers that were there before it, as crash reporters do. So the reporter receives each crash first and hands it on to the engine.

On Android, the Java parts of plugins load before the library of the engine, so a reporter may install its handlers first. The engine keeps them and hands each crash on to them once it wrote its report. The handler receives the signal information and the context of the crash itself, so the reporter records the real crash, with the address of the fault and the stack where it happened. A signal that was ignored before the engine stays ignored, and a signal without a handler ends the process with its default action. On Windows, the filter of unhandled exceptions that was there before the engine decides in the same way what happens to each exception.

A reporter that installed its handlers before the engine and later checks whether they still come first finds the handlers of the engine, and it may log that as a conflict. The crash still reaches it with everything it records. A reporter that listens on the Mach exception ports of Apple platforms sees each crash before any signal handler, so the engine is never in its way.

### Retained and batched events

A plugin sends an event retained when it may come before the app listens, such as the deep link or the notification that opened the app, or a purchase that finished while it was closed. It sends events batched when it reports something many times per frame, such as a sensor, the location or the progress of a download. The [platform bridge guide](platform-bridge.md#retained-events) explains both, and its table shows how each plugin context sends them.

```lua
local bridge = require('haylen.bridge')

local sensor = bridge.plugin('motion-kit')

-- The native part sends its readings batched, so the listener runs once per frame with the readings of the frame.
sensor:on('reading', function(readings)
    print(#readings .. ' readings this frame.')
end)
```

### Bytes

Calls, answers and events carry bytes next to their JSON, such as a photo, a recording or a file, which never turn into text. The Lua API of a plugin marks a string that goes to the native part with [`bridge.bytes(data)`](../lua-api/bridge.md#bridgebytesdata). Every buffer that the native part sends arrives as a Lua string in its place. Each native part uses the byte type of its language, in its parameters and anywhere inside the values it answers and sends, as the [platform bridge guide](platform-bridge.md#byte-buffers) lists. The functions [`graphics.newTexture(bytes)`](../lua-api/graphics.md#graphicsnewtexturebytes-options) and [`audio.newSound(bytes)`](../lua-api/audio.md#audionewsoundbytes-options) turn the bytes of images and sounds into engine resources.

```lua
local async = require('async')
local graphics = require('haylen.graphics')
local bridge = require('haylen.bridge')

local camera = bridge.plugin('camera-kit')

async.spawn(function()
    local photo = camera:callAsync('takePhoto'):await()
    if photo then
        local texture = graphics.newTexture(photo.jpeg)
        print(texture.width, texture.height)
    end
end)
```

### Data views

A plugin that hands the app large data that changes often, such as the frames of a camera for a filter of the app, a depth map or a large buffer, shares it as a data view of Varn instead of bytes. The memory never moves: the JSON carries a token with the pointer and the size, and the app and the native part hold references to the same bytes. The Lua API of the plugin passes views of [`dataview`](https://github.com/varn-org/varn/blob/main/docs/lua-api/dataview.md) as they are, and every view that the native part sends arrives as one. The [platform bridge guide](platform-bridge.md#data-views) explains who owns a view, how long it lives and the class of each language, and when a stream fits better.

```lua
local async = require('async')
local graphics = require('haylen.graphics')
local bridge = require('haylen.bridge')

local scanner = bridge.plugin('depth-scanner')
local texture = graphics.newTexture(256, 192, {dynamic = true})

async.spawn(function()
    local scan, problem = scanner:callAsync('scan'):await()
    if not scan then
        print(problem)
        return
    end
    texture:update(scan.depth)
end)
```

### Streams

A plugin that produces video or audio without pause, such as a camera, a video decoder, a microphone or a synthesized voice, feeds a stream instead of sending events. Streams belong to the process and have a name within their plugin. The Lua API of the plugin reaches them with [`handle:videoStream(name)`](../lua-api/bridge.md#handlevideostreamname) and [`handle:audioStream(name)`](../lua-api/bridge.md#handleaudiostreamname), which return `nil` until the native part opens them. A video stream reaches Lua as its [`ExternalTexture`](../lua-api/graphics.md#externaltexture). The engine part of a plugin of any language draws a video stream with `addStream` of a draw list of `haylen.graphics2d.DrawLists2D`, which names the stream by its plugin and its name and draws its newest frame in every frame without recording it again.

- **Video.** Native code opens a `platform::VideoStream` with its pixel format, RGBA8 or BGRA8, and a size. It pushes frames from any thread, with a pointer, a stride, a size and a timestamp. The stream copies each frame on the thread that pushes it, turns BGRA into RGBA, drops the padding of the rows, and pushes it into its `graphics::ExternalTexture`, which keeps only the newest frame. At the start of every frame the graphics plugin uploads the newest frame of every external texture that an app holds, if it is new, into its dynamic texture through `graphics::Device`. So the texture changes at most once per frame, and a frame of another size resizes the texture in place. A frame in a buffer of the GPU, which the device samples without a copy, skips the upload, and the `copiedFrameCount` of the texture counts the frames that came as pixels.
- **Video without a copy.** A producer whose frames already live in a buffer of the platform on the GPU, such as a pixel buffer of the camera, hands the stream the buffer instead of its pixels, with its fence and a release. The graphics device imports the buffer without copying a pixel on the CPU and converts it once on the GPU, in the frame it arrives in, into the image of the texture of the stream, which every renderer then samples as any other texture. The producer keeps the buffer as it is until the release runs: at once for a frame that a newer one replaced before the engine took it, and otherwise once the GPU read it for the conversion. A frame of video in two planes, such as the 8-bit or 10-bit frames of a camera or a decoder, names the color matrix and the range of its video, so the conversion makes its colors from the planes. A producer of a hardware buffer of Android that does not know them, such as a camera that names no colors, leaves the `matrix` or the `range` of its `gpu::PlatformFrame` `unknown`, which is their default, and the driver picks them, while a frame of video in any other kind of buffer fails without both. The kinds of buffers and the formats that each graphics API imports are in the [graphics device guide](../graphics/rhi.md#frames-of-buffers-of-the-platform), and a push of a kind or a format that the graphics API of the app does not take fails with a sentence that names the kind or the format and the API, so the producer pushes its frames in another format or their pixels there instead.
- **Audio.** Native code opens a `platform::AudioStream` with its sample rate, its channels, its format, 32-bit float or 16-bit integer, and the frames its ring holds. It pushes interleaved samples from any thread, one thread at a time. The ring is lock-free, with one writer and one reader. The reader is the voice that plays the stream, which resamples it to the mixer, plays silence where samples are missing and counts each short read as an underrun. Samples that do not fit while the ring is full are dropped, and a push returns how many frames fit.

| Native part | Video | Audio |
| --- | --- | --- |
| Engine part, C | `openVideo` of `haylen.platform.Streams` with a `HaylenPlatformStreamsVideoOptions` of the plugin, the name, the format and the first size, and `push` of the `VideoStream` it returns with a `HaylenPlatformVideoStreamFrame`, or `pushGpuFrame` with a `HaylenGpuPlatformFrame` of a buffer of the platform, the time of the frame and a callback that hears with that time when the engine let go of the buffer. Its `importsGpuFrames` tells whether the graphics API of the app takes a `HaylenGpuFrameKind` and a `HaylenGpuFrameFormat` of buffers, which is `false` until the app drew the stream, and the `adapter` of the native handles of `haylen.gpu.NativeInterop` names the GPU to make the buffers on. | `openAudio` with a `HaylenPlatformStreamsAudioOptions` of the plugin, the name, the sample rate, the channels, the format and the capacity, and `push` of the `AudioStream` it returns with the bytes of whole frames. |
| Web | `context.openVideoStream(name)`, whose `push(source, timestamp)` takes an `ImageBitmap`, a `VideoFrame`, a `<video>`, an `<img>` or a `<canvas>`. In a browser that has `VideoFrame` the engine side keeps a `VideoFrame` of the source, a clone of a `VideoFrame` that shares its pixels, which WebGPU imports as an external texture and converts on the GPU and WebGL2 copies into its texture on the GPU, and then closes, so no pixel goes through wasm memory. In a browser without it the engine side draws the source into a canvas of its size and copies its RGBA pixels into wasm memory. In the Worker mode the page transfers a `VideoFrame` of the source to the worker, so the page never reads pixels back. The timestamp defaults to the one of a `VideoFrame`, the current time of a video or the time of the push. | `context.openAudioStream(name, {sampleRate, channels, capacity})`, whose `push(samples)` copies an interleaved `Float32Array` into the ring and returns how many frames fit. The capacity defaults to one second of frames. |
| C++, inside the engine | `engine.getService<platform::PlatformPlugin>().getStreams().openVideo(plugin, name, format, width, height)` and `VideoStream::push(pixels, width, height, stride, timestamp)`, or `VideoStream::push(frame, timestamp)` with the `gpu::Device::ExternalFrame` of a buffer. The function `VideoStream::getExternalTexture` returns the `graphics::ExternalTexture` that the stream feeds. | `getStreams().openAudio(plugin, name, sampleRate, channels, format, capacityFrames)` and `AudioStream::push(samples)`, with a span of floats or 16-bit integers. |
| Apple, Objective-C and Swift | `openVideoStream:options:` of the context, `openVideoStream(_:options:)` in Swift, with a `HaylenVideoStreamOptions` of the format and the first size, `HaylenVideoStream.Options(format: .BGRA8)` in Swift, returns a `HaylenVideoStream`. Its `pushPixels:width:height:stride:timestamp:` takes a pointer. Its `pushPixelBuffer:timestamp:`, `push(_:timestamp:)` in Swift, takes a `CVPixelBuffer` over an IOSurface of `kCVPixelFormatType_32BGRA`, `kCVPixelFormatType_32RGBA` or the 8-bit and 10-bit video in two planes of `kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange`, `FullRange` and their 10-bit siblings, such as a frame of the camera, which the stream holds with the color matrix that the buffer names and Metal samples without a copy. | `openAudioStream:options:`, `openAudioStream(_:options:)` in Swift, with a `HaylenAudioStreamOptions` of the sample rate, the channels, the format and the capacity, returns a `HaylenAudioStream`. Its `pushSamples:frames:`, `push(_:frames:)` in Swift, writes interleaved floats or 16-bit integers and returns how many frames fit. |
| Android | `openVideoStream(name, options)` of the context, with a `HaylenVideoStream.Options` of the format `HaylenVideoStream.Format.RGBA8` or `BGRA8` and the first size, `new HaylenVideoStream.Options(format, width, height)`, returns a `HaylenVideoStream`. Its `push(pixels, width, height, stride, timestamp)` takes a `ByteBuffer`, a direct one without a copy in Java. Its `push(bitmap, timestamp)` takes a `Bitmap` of `Bitmap.Config.ARGB_8888`, which Android keeps as RGBA bytes, for a stream of the format `RGBA8`, and locks its pixels instead of copying them in Java. Its `push(buffer, fence, dataSpace, timestamp, released)` takes a `HardwareBuffer` that the GPU samples, of `RGBA_8888`, or of video, such as a frame of the camera, in `YCBCR_420_888`, `YCBCR_P010` or a format of the driver, such as `ImageFormat.PRIVATE`. Vulkan imports the video without a copy where the GPU has the conversions of YCbCr, and OpenGL ES imports the video of 8 bits where the driver samples external textures. The push takes a `ParcelFileDescriptor` of its sync fence or `null` and the `DataSpace` of the frame, such as `Image.getDataSpace()` of an image of an `ImageReader` from Android 13 on, whose standard and range convert the colors of the video on Vulkan, or `DataSpace.DATASPACE_UNKNOWN` to convert them as the driver picks, as OpenGL ES always does, and runs the `Runnable` once the engine let go of the buffer. | `openAudioStream(name, options)` of the context, with a `HaylenAudioStream.Options` of the sample rate, the channels, the format `HaylenAudioStream.Format.FLOAT32` or `INT16` and the capacity, returns a `HaylenAudioStream`. Its `push(samples, frames)` writes the first `frames` interleaved frames of a `float[]` or a `short[]`, without a copy in Java, and returns how many frames fit. |

Opening a stream again returns the same stream, whose handle stays valid for good. Opening it with another format fails. The web page has one thread, so its pushes and the mixing of its voices take turns on the thread of the page. On Android a stream opens only once the first activity loaded the engine library. So a plugin opens its streams when the app asks for them, not in `start`. The methods of the Android streams throw an `IllegalArgumentException` for arguments they cannot take, and an `IllegalStateException` for samples of the other format or for a bitmap pushed into a stream of the format `BGRA8`.

```lua
local haylen = require('haylen')
local graphics2d = require('haylen.graphics2d')
local bridge = require('haylen.bridge')
local scene = require('haylen.scene')

local camera = bridge.plugin('camera-kit')

scene.push({
    enter = function(self)
        haylen.spawn(function()
            camera:callAsync('start'):await()
            self.preview = camera:videoStream('preview')
        end, {owner = self})
    end,
    render = function(self)
        if self.preview then
            graphics2d.beginScreen()
            graphics2d.draw(self.preview.texture, 0, 0, {pivotX = 0, pivotY = 0})
        end
    end,
})
```

### The native plugin list

The field `handle.native` and the `native` field of `bridge.plugins()` come from the platform, which reports the plugins whose native part it loaded:

- On the web, the plugins whose module received a context.
- On Apple platforms, the plugins whose class the runtime created.
- On Android, the plugins whose class the engine library created and loaded.
- On every platform, the plugins whose [engine part](#engine-parts) joined the plugin set of the engine.

The native part belongs to the process, so `handle.native` stays `true` for every app that the process runs after it, and it ends [what an app opened](#what-an-app-opened) when that app stops. The listeners that the Lua API of a plugin connects with `handle:on` belong to the app instead, and they end when the app ends or restarts. So the Lua API connects them again in every app.

## Plugin screens

A screen is native UI of a plugin that takes over the app until it ends with one result. Examples are a paywall, a sign-in flow, a payment page, the activity of an SDK, a popup page on the web or a window on the desktops. The Lua API of the plugin opens it with [`handle:openScreenAsync(name, params, options)`](../lua-api/bridge.md#screens). The engine takes care of what every such flow needs, so the native part only shows its UI and reports how it ended.

### The model

- **Cover first.** The engine covers the app at the start of the frame after the request, and only then hands the screen to the platform. So the app is `'inactive'`, halted and muted before the screen shows, as [covering the app](#covering-the-app) describes. While an opaque screen shows, which screens are by default, the engine draws nothing, and the last frame stays on screen. Under a screen that lets the app show through, it draws the halted app once and keeps that frame. The cover ends when the screen ends, however it ends.
- **One at a time, in the foreground.** A screen opens at once while the app is `'active'`. Sometimes the app asks for a screen while it is `'inactive'` in the foreground, such as right in the answer of a dialog before its window has the focus again. That screen waits until the app is `'active'`, within its `timeout`, and then opens. In the background the call fails with the code `notActive`, also when the app goes there while the screen waits. While a screen shows or waits, another one fails with the code `busy`. The whole process shares this one screen.
- **The result.** The end of the screen settles its promise, with the result or with a failure, such as `cancelled` when the person closed the screen.
- **Restored ends.** A screen outlives the app that opened it. The app may restart under it, after a hot reload or `haylen.requestRestart()`. The process may end while the screen shows, as Android ends apps in the background. A web page may leave for a redirect and load again. The end then reaches the next app as the retained event `<id>.screenRestored`, with `screen`, the name of the screen, `state`, the value that `options.state` gave, and `result`, or `error` with `message`, `code` and `data` for a failure. A restarted app starts covered by the screen that still shows, and `bridge.screenShowing()` tells it why.
- **Cancel.** The end of the owner of the screen, its [cancellation](../lua-api/haylen.md#cancellation) and a `timeout` fail the promise at once, and ask the platform to dismiss the screen. The cover lasts until the platform reports the screen gone, and that end reaches no app. A screen that waits ends at once and never reaches the platform.

```lua
-- plugins/paywall/source/init.lua
local bridge = require('haylen.bridge')

local handle = bridge.plugin('paywall')
local paywall = {}

-- Shows the paywall of the offering and returns a promise that resolves with the purchase. The state comes back with a restored end.
function paywall.showAsync(offering, state)
    return handle:openScreenAsync('offer', {offering = offering}, {state = state})
end

-- An end that arrived after the app started again, with the state that the earlier app gave.
function paywall.on(event, listener, options)
    if event ~= 'screenRestored' then
        error('The only event of "paywall" is "screenRestored".', 2)
    end
    return handle:on(event, listener, options)
end

return paywall
```

```lua
-- source/main.lua
local async = require('async')
local paywall = require('paywall')

paywall.on('screenRestored', function(ending)
    if ending.result then
        print('Bought ' .. ending.result.product .. ' on level ' .. ending.state.level .. '.')
    end
end)

async.spawn(function()
    local purchase, _, failure = paywall.showAsync('gold', {level = 12}):await()
    print(purchase and purchase.product or failure.code)
end)
```

### The native contract

Every platform implements the same contract, which the service `haylen.platform.Screens` of the [plugin contract](../reference/contract.md) states for the engine.

1. The engine hands the platform a `platform::ScreenRequest`. It holds the id of the screen, unique in the process, the id of the plugin, the name of the screen, the parameters as JSON with their byte buffers, the state and whether the screen is opaque.
2. The platform opens the screen that the native part of the plugin added under that name. A name that nothing added fails with the code `noHandler`. A platform that cannot present the screen at that moment fails it with the code `notActive`.
3. The platform keeps the pending screen, its id, plugin, name and state, where it survives the end of the process. That is the saved state of the activity on Android, and an entry of the session storage of the page on the web. Apple platforms keep it in the process, since the system brings back no controller of an app that it ended. The desktops keep it nowhere, since their processes do not end under an app.
4. The native side ends the screen exactly once, from any thread, through `finish(id, ok, resultJson, buffers)` of the `ScreenRelay` that the native replies of the process keep, or through the `finishScreen` of `haylen.platform.NativeReplies` in any language. It ends with its result, or with a failure of `message`, `code` and `data`, such as `cancelled` when the person closed the screen, or a code of its own.
5. When the app gives the screen up, the `cancel` of `haylen.platform.Screens` asks the platform to dismiss it where it can. The native side still ends it once it is gone.
6. When the process ended while the screen showed, the platform reads the pending screen back once the app starts again. It hands its end to `restore(plugin, name, stateJson, ok, resultJson, buffers)` of the same relay, which the engine delivers to the first app as `screenRestored`.

Engine parts come first, as with their handlers. A screen whose opener an engine part added to `haylen.platform.ScreenOpeners` opens there on every platform, and the platform gets every other screen.

| Platform | Screens |
| --- | --- |
| Web | Page screens that the web modules of plugins register, which open popups, redirect or show UI of the page, as [web screens](#web-screens) describes. |
| Desktop player, Windows and Linux apps | Screens of engine parts, as [desktop screens](#desktop-screens) describes. Every other screen fails with the code `noHandler`. |
| iOS, iPadOS, Mac Catalyst, tvOS, visionOS and the macOS app | Screens that plugin classes add, as [Apple screens](#apple-screens) describes. |
| Android | Screens that plugin classes add, as [Android screens](#android-screens) describes. |

### Web screens

The function `context.addScreen(name, open)` of the web module of a plugin adds the screen `<id>.<name>` and returns a connection whose `disconnect()` removes it. The runtime calls `open(params, screen)` while it opens the screen, in the frame after the app asked for it. The parameters arrive with the bytes of the app as `Uint8Array` values. The screen has these members:

| Member | Meaning |
| --- | --- |
| `screen.id`, `screen.name` | The id of the screen and its name. |
| `screen.token` | A random text that names the screen for the pages of its popup or its redirect. They bring it back with their answer, such as the `state` of an OAuth request. |
| `screen.signal` | An `AbortSignal` that aborts when the app gives the screen up. |
| `screen.resolve(value)`, `screen.reject(error)` | End the screen with its result, whose `ArrayBuffer` and `Uint8Array` values cross as bytes, or with an error. The call keeps the `code` and `data` of the error, like a failure of a handler. The first end counts. |
| `screen.popup(url, options)` | Opens a popup at once and returns a promise of its answer. The options `width` and `height` size it, 480 by 640 by default. The option `origin` names another origin whose pages may answer, besides the origin of the app. The promise fails with the code `popupBlocked` when the browser blocks the popup, and with the code `cancelled` when the popup closes without an answer. |
| `screen.redirect(url)` | Keeps the pending screen in the session storage of the page and leaves the page for the address. When the session storage cannot keep it, it ends the screen with the code `storageUnavailable`. |

The function `open` may be an async function. An error that it throws, or a promise that it returns and that fails, ends the screen with that error. A screen whose name no module added fails with the code `noHandler`. When the app gives the screen up, the runtime aborts `screen.signal`, closes the popup of the screen and ends the screen as `cancelled`.

**Popups.** The page in the popup answers with a message `{haylenScreen: token, result}` or `{haylenScreen: token, error: {message, code, data}}`. It posts the message to `window.opener` with the origin of the app. When it has no opener, such as after a page with `Cross-Origin-Opener-Policy: same-origin` cut the link, it posts it on the `BroadcastChannel` named `haylen-screens`, which only pages of the same origin reach. The runtime takes a message only when its token names the screen that shows, and it comes from the popup of the screen, with the origin of the app or `options.origin`, or from the channel. Then it closes the popup. So a sign-in or payment provider returns to a callback page on the site of the app, and that page posts the answer.

```js
// plugins/checkout/web/checkout.js
export default class Checkout {
    start(context) {
        context.addScreen("pay", (params, screen) => Checkout.pay(params, screen));
    }

    // The popup opens at once, inside the activation of the tap, and the provider returns to callback.html of this site with the answer.
    static async pay(params, screen) {
        const callback = new URL("callback.html", import.meta.url);
        callback.hash = screen.token;
        const answer = await screen.popup("https://pay.example.com/checkout?cart=" + params.cart + "&return=" + encodeURIComponent(callback.href), { width: 480, height: 700 });
        screen.resolve({ paid: answer.paid, receipt: answer.receipt });
    }
}
```

```html
<!-- plugins/checkout/web/callback.html -->
<script>
    class CheckoutCallback {
        static answer() {
            const query = new URLSearchParams(location.search);
            const message = { haylenScreen: location.hash.slice(1), result: { paid: query.get("status") === "paid", receipt: query.get("receipt") } };
            if (window.opener) {
                window.opener.postMessage(message, location.origin);
            } else {
                new BroadcastChannel("haylen-screens").postMessage(message);
            }
            window.close();
        }
    }

    CheckoutCallback.answer();
</script>
```

**Redirects.** Providers that only redirect, and phones that open popups as tabs, suit `screen.redirect(url)`. The runtime keeps `{id, plugin, screen, token, state}` in the session storage of the page and leaves for the address, which stops the app. The provider returns to the page of the app with the answer in the address, and the page loads again. The runtime hands the kept screen to the context of its plugin as `context.restoredScreen`, with `id`, `name`, `token`, `resolve(value)` and `reject(error)`, or `null` without one. The plugin reads the answer from the address in `start`, ends the screen and cleans the address with `history.replaceState`. The runtime delivers the end to the app that starts as `screenRestored`, with the state that the earlier app gave. A module that finds no answer in the address rejects the screen with the code `cancelled`, so the app learns that the flow ended. A page that the browser brings back from its cache after the redirect, with the app still in it, ends the pending screen as `cancelled` too.

```js
export default class SignIn {
    start(context) {
        context.addScreen("signIn", (params, screen) => {
            screen.redirect("https://accounts.example.com/authorize?client_id=" + context.parameters.clientId + "&state=" + screen.token + "&redirect_uri=" + encodeURIComponent(location.href));
        });

        if (context.restoredScreen) {
            SignIn.finish(context.restoredScreen);
        }
    }

    // The provider came back to this page with the code and the state that names the screen.
    static finish(returned) {
        const address = new URL(location.href);
        const code = address.searchParams.get("code");
        if (code && address.searchParams.get("state") === returned.token) {
            returned.resolve({ code });
        } else {
            returned.reject(Object.assign(new Error("The sign-in came back without a code."), { code: "cancelled" }));
        }
        address.search = "";
        history.replaceState(history.state, "", address.href);
    }
}
```

The rules of browsers apply to every page screen:

- **Activation.** Browsers open a popup only right after a click, a tap or a key press of the person. Otherwise `screen.popup` reports the code `popupBlocked`. The runtime opens the screen in the frame after the app asked for it. So an app that opens the screen in answer to a tap, such as from a button of `haylen.ui`, stays within the few seconds that browsers allow. An app that first awaits a network request may take too long. It opens the screen first and lets the page of the popup load what it needs, or it asks the person to tap again. Safari is stricter than other browsers with popups that do not open while the handler of the event runs.
- **Cross-origin opener policy.** The header `Cross-Origin-Opener-Policy: same-origin` on the page of the app puts every popup of another origin into a browsing context group of its own. That cuts the link between the popup and the app, so the popup cannot answer through `postMessage`, and the app cannot tell when it closes. The web runtime has one thread and needs no cross-origin isolation, so the site of an app leaves the header out unless a plugin or the app sets `crossOriginIsolated` in its [policy](#the-site-of-a-plugin), and a site whose plugins open screens refuses that setting. A site that needs isolation for other reasons sends `same-origin-allow-popups` itself, or lets its callback pages answer on the channel `haylen-screens`.
- **Mobile browsers** open popups as tabs. That hides the tab of the app and sends the app to the background while the popup shows.

### Desktop screens

The [desktop part](#the-desktop-part) of a plugin adds an opener for each screen to `haylen.platform.ScreenOpeners` with the plugin, the name of the screen and its owner. The engine calls `open` of the opener that `find` of `haylen.platform.ScreenOpeners` returns for the plugin and the screen on the frame thread once it covered the app, with the id, the parameters, the buffers and the views of the screen. The engine part opens a window of its own over the window of the app, whose handle `haylen.platform.NativeHandles` hands it, as [native handles](#native-handles-and-the-main-thread) describe. It ends the screen with `finishScreen` of `haylen.platform.NativeReplies`, from any thread, when the window closes. The function `cancel` of the opener asks it to close the window of a screen that the app gave up, and the engine part still ends the screen then. A screen stays over an app that restarts under it, as [restored ends](#plugin-screens) describe, while the engine part of the app that opened it goes with its engine, so a plugin whose window stays keeps the window in its process part, and one whose window ends in `stop` ends the screen as `cancelled`. The service `haylen.platform.Covers` covers the app for other native UI of an engine part, such as the overlay of an SDK.

| Desktop | Window of the app | Window of a screen |
| --- | --- | --- |
| macOS | `handle` is the address of the `NSWindow`, which Objective-C reads back with `(__bridge NSWindow*)(void*)(uintptr_t)handle`. The frame thread is the main thread of AppKit. | A sheet with `beginSheet:completionHandler:`, which keeps the events of the window of the app away while it shows, or a child window with `addChildWindow:ordered:`, which suits borderless and transparent windows. |
| Windows | `handle` is the `HWND`, read back with `(HWND)(uintptr_t)handle`. The frame thread runs the message loop of the app, which dispatches the messages of every window that the thread creates, and it is a single-threaded apartment of COM from the start of the process until it ends, so the engine part calls COM and the Windows Runtime there without `CoInitializeEx` or `RoInitialize`. | A window that the window of the app owns, created with it as `hWndParent`, which stays above it and hides with it. Before it shows, the engine part calls `EnableWindow(app, FALSE)`, which it undoes before it destroys its window. |
| Linux | `handle` is the X11 `Window`, read back with `(Window)handle`, and `display` is the address of the `Display` of the engine, which belongs to the frame thread. | A window on a connection of its own from `XOpenDisplay`, whose events a thread of the engine part reads. The library marks it with `XSetTransientForHint` for the window of the app, and with `_NET_WM_WINDOW_TYPE_DIALOG` and `_NET_WM_STATE_MODAL`. |

The confirm screen of the [demo plugin](#screens) opens each of these windows.

### Apple screens

The method `addScreen:opener:` of the context of a plugin class, `addScreen(_:opener:)` in Swift, adds the screen `<id>.<name>` until the `HaylenConnection` it returns disconnects. The runtime calls the opener on the main queue once the engine covered the app. It passes the parameters, where bytes arrive as `NSData` values, and a `HaylenScreen`, through which the opener shows its UI and which it ends. A name that no plugin added fails with the code `noHandler`. A screen that finds no window of the app to show over fails with the code `notActive`.

| Member | Meaning |
| --- | --- |
| `name`, `opaque` | The name of the screen, and whether the app asked for an opaque one. |
| `presentViewController:`, `present(_:)` in Swift | iOS, iPadOS, Mac Catalyst, tvOS and visionOS. Presents the controller from the topmost presented controller, once a running transition ended, inside a container that sees every way it goes away. A controller with the automatic presentation style presents full screen for an opaque screen, and as a sheet otherwise. SwiftUI views present through a `UIHostingController`. |
| `presentWindow:`, `presentWindow(_:)` | The controller in a window of its own. On Mac Catalyst, and on iPads that show several windows of an app, that is a scene of the app. Other devices fail the screen with the code `unsupported`. On macOS it is an `NSViewController`, such as an `NSHostingController`, in a child window of the window of the app, which moves with it and keeps its level. Closing the window ends the screen. Every other end of the screen, its answer, a failure, a cancel of the app or its timeout, closes the window. On Mac Catalyst and iPads that destroys its scene with `requestSceneSessionDestruction`, also when the scene connects only after the screen ended. |
| `presentSheet:`, `presentSheet(_:)` | macOS. The `NSViewController` in a sheet of the window of the app. |
| `presenter`, `window` | The topmost presented controller on iOS, iPadOS, Mac Catalyst, tvOS and visionOS, and the window of the app on macOS, for SDKs that present their UI themselves. |
| `finishWithResult:`, `finish(_:)` | Ends the screen with its result, any value that `NSJSONSerialization` accepts, with `NSData` values that cross as bytes. |
| `failWithMessage:code:data:`, `fail(_:code:data:)` | Ends the screen with a failure, whose code and data the call keeps. |
| `onCancel:`, `onCancel(_:)` in Swift | Adds a listener that runs when the app gives the screen up, after the runtime began to dismiss the UI it shows, so the UI of an SDK that presents itself closes too. A screen that shows nothing through the runtime and has no listener ends as `cancelled` at once. |

The first end counts. The runtime then dismisses the UI it shows, and hands the end to the engine once the UI is gone, so the cover lasts exactly as long as the UI. UI that goes away before the screen ended ends it with the code `cancelled`. That covers the swipe of the person, which the delegate of the presentation hears, the Menu button of a TV remote and the close button of a window. It also covers a dismissal by the controller itself, by the `dismiss` action of SwiftUI or by an SDK, which the disappearance of the container shows.

The `dismiss` action of SwiftUI does nothing in the root of a window of Mac Catalyst. So a SwiftUI view that `presentWindow` shows ends the screen with `fail` and the code `cancelled` to close itself. That closes its window on Mac Catalyst, and dismisses it wherever it presents. The methods `finish` and `fail` work from any thread. The pending screen lives in the process, so a plugin whose flow comes back through a link after the process ended sends that answer as an event of its own.

The app draws in one window. So on Mac Catalyst and iPad the windows of screens connect scenes with a delegate of their own. Any other scene of the app that the system connects, such as a second window that the person opens on an iPad, goes away at once instead of drawing the app twice. The `Info.plist` of the Apple template therefore declares support for several scenes.

```swift
// A paywall of an SDK in a controller that reports the purchase, which ends the screen and dismisses the controller.
context.addScreen("offer") { (params: Offer, screen: HaylenScreen) in
    let controller = PaywallController(offering: params.offering) { purchase in
        screen.finish(encoding: purchase)
    }
    screen.present(controller)
}
```

### Android screens

The context of a plugin class adds the screen `<id>.<name>` in `start`, in one of two ways, and `addScreen` returns a `HaylenConnection` whose `disconnect()` removes it:

- **An Activity Result contract.** The function `addScreen(name, contract, input, output)` takes an `ActivityResultContract` and two converters. A `HaylenScreen.Input` turns the parameters of the app into the input of the contract. A `HaylenScreen.Output` turns the output of the contract into the result of the screen, any value that `reply.success` takes. Every `HaylenActivity` registers the launcher of the contract under the stable key `haylen.<id>.<name>` in `onCreate`, before it starts. So a result that Android delivers to a new activity, after the activity was recreated or the process ended while the screen showed, finds its launcher. A `null` output, which the contracts of AndroidX give when the person backs out, ends the screen with the code `cancelled`. A thrown `HaylenFailure` ends it with its code and data.
- **An opener.** The function `addScreen(name, opener)` takes a `HaylenScreen.Opener`, for UI that the plugin shows itself, such as the launcher of an SDK that the plugin created in `onActivityCreated`. The runtime calls it on the main thread with the parameters and the `HaylenScreen`.

The runtime opens the screen on the main thread once the engine covered the app. A name that no plugin added fails with the code `noHandler`. A screen that finds the activity away from the foreground fails with the code `notActive`. `HaylenScreen` has these members:

| Member | Meaning |
| --- | --- |
| `name()`, `isOpaque()` | The name of the screen, and whether the app asked for an opaque one. |
| `finish(result)` | Ends the screen with its result, converted like the value of `reply.success`, with `byte[]` and `ByteBuffer` values as bytes. |
| `fail(message, code, data)`, `fail(throwable)` | End the screen with a failure, such as the code `cancelled` when the person closed the UI. The call keeps its code and data. A `HaylenFailure` keeps its code and data, and any other error fails with the code `exception`. |
| `onCancel(listener)`, `isCancelled()` | The listener runs on the main thread when the app gives the screen up, so the plugin closes the UI it shows and ends the screen. A screen without listeners, and every contract screen, ends with the code `cancelled` at once, and the answer that its launcher may still receive goes nowhere. A contract screen also finishes the activity that its launcher started. |
| `isRestored()` | Whether the process ended while the screen showed. |

The first end counts, from any thread. The activity keeps the screen that shows, its id, plugin, name, state and opacity, in its saved state, under the key `haylen.screens` of its `SavedStateRegistry`. When the process ended while the screen showed, the activity that Android recreates reads it back. The end of the screen then reaches the next app as the retained event `<id>.screenRestored`, with the state that the earlier app gave:

- The launcher of a contract screen receives the result that Android delivers again.
- The plugin of an opener screen receives its answer through its own launcher, and it ends the screen that `context.restoredScreen()` returns.

An activity that only the process outlived, such as one that Android recreated, keeps showing the screen of the running process. The end of that screen reaches the app that runs by then.

```kotlin
// plugins/confirm-kit/android/src/main/kotlin/ConfirmKitPlugin.kt
private var launcher: ActivityResultLauncher<String>? = null
private var pending: HaylenScreen? = null

override fun start(context: HaylenPluginContext) {
    // The activity of the plugin answers true or false, and Back gives null, which ends the screen as cancelled.
    context.addScreen("confirm", ConfirmContract(), HaylenScreen.Input { params -> params as JSONObject }, HaylenScreen.Output { confirmed -> JSONObject().put("confirmed", confirmed) })

    // A screen of an SDK, which reports its end through a callback of its own.
    context.addScreen("offer") { params, screen ->
        pending = screen
        launcher?.launch((params as JSONObject).getString("offering"))
    }
}

// The launcher of the SDK belongs to the activity. A purchase that ends after the process ended reaches the screen that the process ended under.
override fun onActivityCreated(activity: AppCompatActivity, savedInstanceState: Bundle?) {
    launcher = activity.activityResultRegistry.register("confirm-kit.offer", activity, OfferContract()) { purchase ->
        val screen = pending ?: context.restoredScreen()
        pending = null
        if (purchase == null) screen?.fail("The person closed the offer.", "cancelled", null) else screen?.finish(JSONObject().put("product", purchase))
    }
}
```

While another activity covers the app, the app keeps ticking in the background without drawing, as [the lifecycle guide](../core/lifecycle.md#app-states) describes. So a cancel or a timeout that the app asks for reaches the screen while it shows. That holds whether the screen is an activity or UI in the activity of the app, such as a dialog or a view of the overlay. `HaylenActivity` hands the request code of every activity that it starts for a result to the contract screen whose launcher starts it, and a cancel finishes that activity with `finishActivity`. The prompt of a contract that asks for permissions is no such activity, so it stays until the person answers it.

### Screens in C++

C++ apps and engine plugins open screens through `platform::Screens`, which `engine.getScreens()` returns.

| Member | Meaning |
| --- | --- |
| `open(plugin, screen, params, options, callback, owner)` | Asks the plugin to open its screen, with a `Bridge::Payload` of parameters and `Screens::Options` with `state`, `opaque` and `timeout`, and returns the id of the screen. A screen that the app asks for while it is inactive in the foreground waits until it is active. The callback receives the `Bridge::Result` of the screen at the start of a frame, `busy` and `notActive` included. |
| `cancel(id)` | Gives the screen up, which fails with the code `cancelled` at the next pump, and returns whether it was pending. |
| `isShowing()` | Whether the screen of a plugin shows, whichever app of the process opened it. |

```cpp
engine.getScreens().open("paywall", "offer", {.json = {{"offering", "gold"}}}, {.state = {{"level", 12}}}, [](haylen::platform::Bridge::Result result) {
    haylen::core::Log::info("The paywall ended with {}", result.isOk() ? result.getValue().json.dump() : result.getFailure().message);
});
```

## Requirements

The engine forces no permission, framework, component or declaration into the generated projects of an app. Each plugin declares what it needs in its contributions, and the app may take some out through `haylen.json`, such as a permission of Android in `removedPermissions`. The plugin then checks each requirement while the app runs, before it calls the system API that needs it.

When a requirement is missing, the plugin logs once what is missing and how to add it. It fails the call with the code `unsupported`, whose `data.missing` lists every missing requirement, instead of crashing the app. The features of the engine follow the same rule, as [Android permissions](../lua-api/system.md#android-permissions) describes. The ones that answer nothing, such as `input.rumble`, just do nothing after the log.

| Field of each entry of `data.missing` | Meaning |
| --- | --- |
| `kind` | What is missing, such as `permission` or `class`. |
| `name` | The name of what is missing, such as `android.permission.READ_CONTACTS`. |
| `file` | The file that adds the requirement. It is `haylen.json` of the app for what the app gives through the section of its platform under `platforms`, such as a permission of Android or a key of the `Info.plist`. It is a file of the [Android module](#the-android-part) of the plugin, relative to the module, for what only that module brings, such as `src/main/AndroidManifest.xml` for a component, and `plugin.json` of the plugin for what only a contribution brings, an Apple framework, which an `apple.framework` contribution links, and the URL scheme of Android, which a `urlScheme` contribution declares. The generated projects are never edited, since every preparation writes them again. It is empty on the web, where no file adds a requirement. |
| `snippet` | What the file takes. For `haylen.json` it is the JSON from the root of the file down to the key, such as `{"platforms": {"android": {"manifest": {"permissions": ["android.permission.READ_CONTACTS"]}}}}`. On the web it is the text that allows a feature of the permissions policy, and it is empty for the other requirements. |

```lua
local async = require('async')
local contacts = require('contacts')

async.spawn(function()
    local _, _, failure = contacts.pickAsync():await()
    if failure and failure.code == 'unsupported' and failure.data and failure.data.missing then
        for _, missing in ipairs(failure.data.missing) do
            if missing.file ~= '' then
                print(string.format('Add "%s" to "%s".', missing.snippet, missing.file))
            else
                print(string.format('The page lacks the %s "%s".', missing.kind, missing.name))
            end
        end
    end
end)
```

### Android requirements

The function `context.requirements()` of an Android plugin returns its `dev.haylen.plugin.HaylenRequirements`. It reads the merged manifest and the build of the app from any thread. The manifest stays the same while the process lives, so it reads the package once.

| Member | Meaning |
| --- | --- |
| `hasPermission(name)` | Whether the merged manifest declares the permission, from the `requestedPermissions` of the package. |
| `isGranted(name)` | Whether the app holds the permission now. A normal permission, such as `VIBRATE`, is granted exactly when it is declared. A dangerous one, such as `CAMERA`, needs the person to grant it, which the plugin asks for with the [Activity Result API](#activity-results-and-permissions). |
| `hasClass(name)` | Whether the build has the class, which a dependency brings and R8 may have removed. |
| `hasMetaData(name)` | Whether the `<application>` of the merged manifest has the meta-data entry. |
| `hasActivity(className)`, `hasService(className)` | Whether the merged manifest declares the component. |
| `hasProvider(authority)` | Whether the merged manifest declares a provider with the authority. |
| `hasUrlScheme(scheme)` | Whether an activity of the app opens the links with the scheme. |
| `require(requirements...)` | Throws a `HaylenFailure` with the code `unsupported` and the data `{missing}` when the project lacks any of the requirements, after it logged each missing one once with the tag `haylen`. A handler that lets it through fails its call with it. |

`HaylenRequirements.Requirement` makes the requirements that `require` takes, each with the file and the snippet that add it:

| Factory | `kind` | `file` and `snippet` |
| --- | --- | --- |
| `permission(name)` | `permission` | `haylen.json` with the permission in `platforms.android.manifest.permissions`, which must not name it in `removedPermissions` too. The manifest of the module of a plugin that needs the permission declares it, so an app adds it only when it took it out or no library brings it. |
| `className(name, dependency)` | `class` | `build.gradle.kts` of the module of the plugin with `implementation("<dependency>")`. |
| `metaData(name, value)` | `metaData` | `src/main/AndroidManifest.xml` of the module with `<meta-data android:name="<name>" android:value="<value>" />`. |
| `activity(className)`, `service(className)` | `activity`, `service` | The manifest of the module with the component, not exported. |
| `provider(authority, className)` | `provider` | The manifest of the module with the provider of the authority, not exported. |
| `urlScheme(scheme)` | `urlScheme` | `plugin.json` of the plugin with a `urlScheme` contribution of the scheme, which opens `HaylenLinkActivity` with it. |

A permission requirement checks what the merged manifest declares. So a dangerous permission passes once the manifest declares it, and the plugin then asks the person for it.

```kotlin
context.addHandler("pick") { _, reply ->
    context.requirements().require(HaylenRequirements.Requirement.permission(Manifest.permission.READ_CONTACTS))
    pending = reply
    picker?.launch(null)
}
```

The line of the log names the owner, what it needs, what happens without it and how to add it:

```text
The plugin "contacts" needs the permission "android.permission.READ_CONTACTS", which the app lacks, so the calls that need it fail with the code "unsupported". Add "{"platforms": {"android": {"manifest": {"permissions": ["android.permission.READ_CONTACTS"]}}}}" to "haylen.json", and leave the permission out of "platforms.android.manifest.removedPermissions".
```

### Apple requirements

The field `context.requirements` of an Apple plugin is its `HaylenRequirements`, declared in `haylen/platform/apple/HaylenRequirements.h`. It reads the `Info.plist`, the linked classes and, on macOS and Mac Catalyst, the entitlements of the app, from any thread. A usage description matters most. The system ends an app that asks for a permission without the usage description of that permission, so a plugin checks it before the call that asks.

| Member | Meaning |
| --- | --- |
| `hasInfoPlistKey:` | Whether the `Info.plist` has the key. |
| `hasUsageDescription:` | Whether the `Info.plist` gives the usage description a text, such as `NSCameraUsageDescription`. |
| `hasBackgroundMode:` | Whether `UIBackgroundModes` lists the mode. |
| `hasURLScheme:` | Whether a scheme of `CFBundleURLTypes` matches the scheme, ignoring case. |
| `hasClass:` | Whether the app links the class, which its framework or SDK brings. |
| `hasEntitlement:` | macOS and Mac Catalyst. Whether the app signs with the entitlement and its value is not `false`. It asks `SecTaskCopyValueForEntitlement` of the Security framework, which the runtime loads the first time a plugin asks, so apps need not link it. iOS and tvOS do not tell an app its entitlements. So a plugin there learns of a missing one from the error of the API that needs it, such as `application:didFailToRegisterForRemoteNotificationsWithError:` without `aps-environment`. |
| `missing:` | The requirements of a list that the project lacks, in their order, without a log. |
| `require:error:` | Returns `NO` with an error when the project lacks any of the requirements, after it logged each missing one once as a warning. The user info of the error holds the failure of the call: `message`, the code `unsupported`, and `data` with `missing`. So an Objective-C handler replies with `reply(NO, error.userInfo)`. |

`HaylenRequirement` makes the requirements, each with the file and the snippet that add it. Every kind but `class` names `haylen.json`, whose snippet goes under the section of the platform that runs, such as `platforms.ios.infoPlist`, and a plugin brings the same with the contribution of the table:

| Factory | `kind` | What brings it |
| --- | --- | --- |
| `infoPlistKey:value:`, `.infoPlistKey(_:value:)` in Swift | `infoPlistKey` | An `apple.infoPlist` contribution with the key and its text. |
| `usageDescription:`, `.usageDescription(_:)` | `usageDescription` | An `apple.infoPlist` contribution with the key and a text that tells the person why the app asks, usually from a parameter that the app may set. |
| `backgroundMode:`, `.backgroundMode(_:)` | `backgroundMode` | An `apple.infoPlist` contribution with `UIBackgroundModes` and the mode. |
| `urlScheme:`, `.urlScheme(_:)` | `urlScheme` | A `urlScheme` contribution with the scheme. |
| `className:framework:`, `.className(_:framework:)` | `class` | An `apple.framework` contribution, such as `{"type": "apple.framework", "platforms": ["ios"], "name": "UserNotifications.framework"}`. |
| `entitlement:`, `.entitlement(_:)` | `entitlement` | An `apple.entitlements` contribution with the key set to `true`. It counts as missing only on macOS and Mac Catalyst. |

An app that leaves a requirement out on purpose, or needs one that its plugins do not give, adds it through the `infoPlist` and `entitlements` keys of the section of its platform in `haylen.json`. Swift plugins check with the helper `context.require`, which throws the failure as a `HaylenFailure`:

```swift
context.addHandler("pick") { (_: Empty) async throws -> Contact in
    try context.require(.usageDescription("NSContactsUsageDescription"))
    return try await picker.pick()
}
```

```objc
HaylenRequirements* requirements = context.requirements;
[context addHandler:@"pick" handler:^HaylenCancel(id params, HaylenReply reply) {
    NSError* error = nil;
    if (![requirements require:@[ [HaylenRequirement usageDescription:@"NSContactsUsageDescription"] ] error:&error]) {
        reply(NO, error.userInfo);
        return nil;
    }
    [picker pickWithReply:reply];
    return nil;
}];
```

```text
The plugin "contacts" needs the usage description "NSContactsUsageDescription", which the app lacks, so the calls that need it fail with the code "unsupported". Add "{"platforms": {"ios": {"infoPlist": {"NSContactsUsageDescription": "Tell the person why the app asks for this."}}}}" to "haylen.json".
```

### Web requirements

The function `context.require(needs)` of the web module of a plugin checks what the page offers. When the page lacks any of it, the function logs each missing requirement once, as a warning on the console and through the `onLog` callback of the page. Then it throws an error with the code `unsupported` and `data.missing`, so a handler that lets it through fails its call with it. A key of `needs` other than the three of the table throws a `TypeError`.

| Key of `needs` | Value | Missing when | `kind` and `name` |
| --- | --- | --- | --- |
| `secureContext` | `true` | The page is not a secure context, such as a page served over http from an address other than `localhost`. Browsers hold back the camera, the microphone, the Contact Picker and other powerful features from such pages. | `secureContext` and `https`. |
| `api` | A path or a list of paths | The browser lacks the API, a path of properties from the global object such as `navigator.contacts`. | `api` and the path. |
| `permissionsPolicy` | A feature or a list of features | The permissions policy of the page does not allow the feature, such as `camera`. A page in a frame, as in a web editor, gets the policy from the `allow` attribute of its frame. A page on its own gets it from the `Permissions-Policy` header it comes with. Browsers that do not tell the policy, such as Firefox and Safari, count every feature as allowed, and so does a policy that does not govern the feature, which then allows it nowhere, so the error of the API tells instead. | `permissionsPolicy` and the feature, with the snippet `allow="camera"` for a page in a frame and `Permissions-Policy: camera=(self)` for a page on its own. |

```js
context.addHandler("pick", async () => {
    context.require({ secureContext: true, api: "navigator.contacts" });
    const [contact] = await navigator.contacts.select(["name"]);
    return { name: contact ? contact.name[0] : null };
});
```

```text
The plugin "contacts" needs the API "navigator.contacts", which the page lacks, so the calls that need it fail with the code "unsupported". Run the app in a browser that offers it.
```

## Dependencies between native parts

A plugin lists the plugins it builds on in `dependencies` of its `plugin.json`, and its native part reaches theirs directly on each platform, so plugins share native code, such as a base plugin that holds a contract the others follow:

| Platform | How the native part of a plugin reaches the native part of a plugin it depends on |
| --- | --- |
| Apple platforms | The sources of every plugin compile into the one app target, so its Swift and Objective-C code uses the types of the other plugin as its own, and the plugin classes load in the order of the dependencies. |
| Android | The backend adds `api(project(":plugins:<dependency>"))` to the build script of the module of the plugin, so its Kotlin and Java code uses the classes of the module of the other plugin, and so do the modules that depend on it in turn. |
| Web | The module of the plugin imports the module of the other plugin as `haylen-plugin:<dependency>`, which the import map of the page resolves, so both share one instance of it. |
| Windows, Linux and the desktop player | The [desktop part](#the-desktop-part) is an engine part, which reaches another plugin through the services of the contract that the other plugin adds, or through the Lua modules of the plugins. |

```javascript
// The web module of a plugin that depends on the plugin "native-base", whose module exports the class "NativeBase" as its default export.
import NativeBase from "haylen-plugin:native-base";

export default class NativeDemo {
    start(context) {
        context.addHandler("dependency", ({ text }) => NativeBase.describe(text));
    }
}
```

The plugin `native-demo` of the test project depends on the plugin `native-base` this way, and its test `PLG-024` calls through both on every platform that has native parts.

## Permissions

The engine owns, asks for and answers no permission. A capability that a platform gates, such as the camera, the microphone, the location, the motion sensors, notifications or the local network, is a permission of the plugin that serves it, which declares the names it owns in `permissions` of its `plugin.json`, in camelCase. The tooling checks that every name is camelCase and that no two plugins of an app declare the same name, so each permission has one owner.

```json
{
    "contract": 41,
    "id": "device-camera",
    "name": "Device Camera",
    "version": "1.0.0",
    "description": "The camera into a video stream.",
    "platforms": ["ios", "android", "web"],
    "parts": {
        "lua": {},
        "apple": {"class": "DeviceCameraPlugin", "sources": "apple"},
        "android": {"module": "android", "class": "com.haylen.plugins.devicecamera.DeviceCameraPlugin"},
        "web": {"module": "web/device-camera.js"}
    },
    "permissions": ["camera"]
}
```

The plugin asks the system for its permission through the API of each platform before a use, and its Lua API offers the app a check and a request of its own, so the app runs one flow on every platform, as the [API policy](../tools/api-policy.md#capabilities-that-a-platform-may-gate) describes. The plugins that share one vocabulary of states, one queue of prompts and one launcher of the Activity Result API on Android do so through a plugin that they depend on, as [dependencies between native parts](#dependencies-between-native-parts) describes, and never through the engine. A plugin checks the requirements of its permission with the [requirements](#requirements) of its context before it asks, such as the usage description of the `Info.plist` or the permission of the Android manifest, and fails with `unsupported` and `data.missing` where the project lacks one. On Android a plugin asks through a launcher of the Activity Result API that it registers under a stable key in `onActivityCreated`, or through a [plugin screen](#plugin-screens) whose contract is `RequestPermission` or `RequestMultiplePermissions`, so a result that arrives after the end of the process reaches the next app.

## The Apple part

The Apple part of a plugin is Swift or Objective-C in the folder or file that `sources` of the `apple` part names. It compiles into the app for the Apple platforms of the part, next to the files of the app. The bridging header `HaylenBridging.h` of the generated project imports `haylen/platform/apple/HaylenPlugin.h`, which imports every header of the plugin API. So Swift sources reach the whole plugin API without imports of their own. Objective-C sources import `HaylenPlugin.h`.

### The Apple plugin class

The `class` of the `apple` part names a class that conforms to the protocol `HaylenPlugin`. While the app launches, the runtime reads `haylen-plugins.json` at the root of the resources of the app, which the Apple backend writes with the plugins that bring a class or a scene for the platform, in [load order](#load-order). The list sits outside the package, so the runtime reads it without opening a protected release, and an executable that CMake builds, such as the desktop player, carries none and loads no plugin class. That happens inside `application:willFinishLaunchingWithOptions:` on iOS, tvOS, visionOS and Mac Catalyst, and inside `applicationWillFinishLaunching:` on macOS. The runtime creates the class that the list names for each plugin, once, with `init`. It calls `startWithContext:`, `start(with:)` in Swift, with the context and the parameters of the plugin, so SDKs set up before launching ends. When the system tells the app that it terminates, the runtime calls the optional `stop` of every plugin in the reverse order. The system ends an app in the background without telling it, so `stop` runs only when the app terminates in the foreground or on macOS. A Swift class names its Objective-C class with `@objc(Name)`, the name that `class` repeats. The runtime reports the ids it loaded, which `handle.native` and `bridge.plugins()` show in Lua.

- A plugin without a class for the destination, such as a plugin whose `apple` part lists `ios` alone on Mac Catalyst, is left out of the list, and runs without a native class there.
- A class that the app lacks is logged as an error. The error names the class and the plugin, and says that the `sources` of the Apple part do not define it, or that a Swift class of them names itself without `@objc`. A class that does not conform to `HaylenPlugin` is logged as an error too. The plugin then runs without its native part.

The desktop player bundles no package, since it runs the package that its command line names. So it creates no plugin classes, and it runs the [desktop part](#the-desktop-part) of the plugins instead. The macOS app built from the Apple template runs the Apple part.

```swift
// plugins/share-sheet/apple/ShareSheetPlugin.swift
import UIKit

@objc(ShareSheetPlugin)
final class ShareSheetPlugin: NSObject, HaylenPlugin {
    struct Share: Decodable {
        let text: String
    }

    struct Shared: Encodable {
        let completed: Bool
    }

    func start(with context: HaylenPluginContext) {
        // Answers share-sheet.share once the person closes the sheet, which covers the app while it shows.
        context.addHandler("share") { (params: Share) async throws -> Shared in
            guard let presenter = context.viewController else {
                throw HaylenFailure("The app has no window yet.", code: "noWindow")
            }
            let sheet = UIActivityViewController(activityItems: [params.text], applicationActivities: nil)
            sheet.popoverPresentationController?.sourceView = presenter.view
            let cover = context.coverApp()
            defer { cover.release() }
            return await withCheckedContinuation { continuation in
                sheet.completionWithItemsHandler = { _, completed, _, _ in continuation.resume(returning: Shared(completed: completed)) }
                presenter.present(sheet, animated: true)
            }
        }
    }
}
```

The same plugin in Objective-C:

```objc
// plugins/share-sheet/apple/ShareSheetPlugin.m
#import <UIKit/UIKit.h>

#import "haylen/platform/apple/HaylenPlugin.h"

@interface ShareSheetPlugin : NSObject <HaylenPlugin>
@property(nonatomic, nullable) HaylenPluginContext* context;
@end

@implementation ShareSheetPlugin

- (void)startWithContext:(HaylenPluginContext*)context {
    self.context = context;
    [context addHandler:@"share" handler:^HaylenCancel(id params, HaylenReply reply) {
        UIViewController* presenter = self.context.viewController;
        if (presenter == nil) {
            reply(NO, @{@"message" : @"The app has no window yet.", @"code" : @"noWindow"});
            return nil;
        }
        UIActivityViewController* sheet = [[UIActivityViewController alloc] initWithActivityItems:@[ params[@"text"] ] applicationActivities:nil];
        sheet.popoverPresentationController.sourceView = presenter.view;
        HaylenCover* cover = [self.context coverApp];
        sheet.completionWithItemsHandler = ^(UIActivityType type, BOOL completed, NSArray* items, NSError* error) {
            [cover releaseCover];
            reply(YES, @{@"completed" : @(completed)});
        };
        [presenter presentViewController:sheet animated:YES completion:nil];
        return nil;
    }];
}

@end
```

### The Apple context

`HaylenPluginContext` is the part of the runtime that a plugin sees. Adding handlers and screens, emitting, covering, checking requirements and opening streams work from any thread, so the context is `Sendable` in Swift. Handlers run on the main queue, which Swift sees as the main actor. The window, the view controller and the overlay belong to the main thread, which Swift enforces with the main actor.

| Member | Meaning |
| --- | --- |
| `identifier`, `id` in Swift | The id of the plugin. |
| `parameters` | The parameters of the plugin in `haylen.json`, over the `default` of every parameter of `plugin.json`, as an `NSDictionary`. These are the same values as `handle.parameters` in Lua. |
| `addHandler:handler:`, `addHandler(_:handler:)` in Swift | Answers `<id>.<method>` with a `HaylenHandler` on the main queue, which replies once and returns the block that stops the work of a call that the app gives up, or `nil`, as the [platform bridge guide](platform-bridge.md#apple-platforms) describes. It returns a `HaylenConnection` whose `disconnect` removes the handler, which a later handler of the method replaces too. |
| `addScreen:opener:`, `addScreen(_:opener:)` | Opens the screen `<id>.<name>` until the returned connection disconnects, as [Apple screens](#apple-screens) describes. |
| `openVideoStream:options:`, `openAudioStream:options:` | Open the video or audio [stream](#streams) of a name, or return the one that is open. They return `nil` and log why for arguments that the stream cannot take. |
| `on:handler:`, `on(_:handler:)` in Swift | Hears the [event of the engine](#events-of-the-engine) of the name, such as `appErrorRaised`, with a `HaylenListener` that receives its fields as an `NSDictionary` on the main queue, and returns a `HaylenConnection` whose `disconnect` ends it. |
| `emit:payload:options:`, `emit(_:payload:options:)` | Sends the event `<id>.<event>` with the `HaylenEmitOptions` `HaylenEmitOptionRetain` and `HaylenEmitOptionBatched`, `.retain` and `.batched` in Swift, which send it retained, batched or both, or none. A payload is `nil` or any value that `NSJSONSerialization` accepts, with `NSData` values that cross as bytes. |
| `overlay` | The overlay that places native views of the plugin over the app, as [Apple overlays](#apple-overlays) describes. |
| `views` | The native views of the plugin, which the `nativeView` nodes of the GUIs show, as [Apple native views](#apple-native-views) describes. |
| `requirements` | The `HaylenRequirements` of the plugin, as [Apple requirements](#apple-requirements) describes. |
| `coverApp` | Covers the app while native UI of the plugin shows over it, as [covering the app](#covering-the-app) describes. It returns a `HaylenCover` whose `releaseCover`, `release()` in Swift, ends the cover, which it also does once the plugin lets the cover go or the window of the app goes away. |
| `viewController`, `windowScene` | The topmost view controller that the window of the app presents, or the root view controller while nothing is presented, and the window scene of the app, on iOS, tvOS, visionOS and Mac Catalyst. SDKs that present UI or need a scene take them. Both are `nil` until the scene connects. |
| `window` | The window of the app, `nil` until the app finished launching on macOS and until the scene connects on iOS, tvOS, visionOS and Mac Catalyst. On visionOS its root view controller holds the ornaments of the plugins, as [ornaments](../xr/visionos.md#ornaments) describes. |
| `holdEngine:` | Holds the engine of the process for the reason, such as `@"car"`, on iOS, iPadOS, tvOS, visionOS and Mac Catalyst, and starts the app without a window when no scene of its window started it yet, as [the engine without a window](../core/lifecycle.md#the-engine-without-a-window) describes. It returns a `HaylenEngineHold` whose `releaseHold`, `release()` in Swift, lets the engine go, which it also does once the plugin lets the hold go, or `nil` with the reason in the log for an empty reason. |
| `startBackgroundTask:seconds:finish:` | Starts the [background task](../core/lifecycle.md#background-tasks) that the system woke the app for, such as a task of `BGTaskScheduler`, with its name and the seconds that the system gives it, on iOS, iPadOS, tvOS, visionOS and Mac Catalyst, and holds the engine for it. The block runs on the main thread once the app finished the task or its seconds passed, with `NO` for work that failed or ran too long, so the plugin calls `setTaskCompleted:` there. It returns a `HaylenBackgroundTask` whose `expire`, which the plugin calls from the `expirationHandler` of the task, ends the task as expired without the block, which it also does once the plugin lets the task go, or `nil` with the reason in the log for an empty name or seconds that are not positive. |
| `addDisplay:title:view:` | Adds the display `<id>.<name>` of the plugin over a view of the plugin, such as the window of the scene of CarPlay, on iOS, tvOS, visionOS and Mac Catalyst. It returns a `HaylenDisplay` whose `workArea`, `appearance` and `foreground` the plugin sets, whose `postScroll:phase:` and `postKey:pressed:` hand its input to the engine and whose `remove` takes it away, as [displays from plugins](displays.md#displays-from-plugins) describes. It returns `nil` and logs why for an empty name or the name of a display that the plugin did not remove yet. |

Events that native code sends while no app runs, such as while the app launches or restarts, wait in the runtime, up to 32 of each name with the oldest dropped first, and reach the next app in order once it starts. So a link that opens the app, which the plugin sends retained, reaches the first Lua listener of its name however late it comes.

### Events of the app

The application delegate of the runtime hands every event below to the plugins that implement its method, in load order, on the main thread. On iOS, tvOS, visionOS and Mac Catalyst that delegate is `HaylenSceneDelegate`, which also delegates the scene. On macOS it is `HaylenAppDelegate`. Both live in `engine/src/runtime/sdl/apple/`. The scene delegate derives from the one of SDL, whose name the runtime gives UIKit, and the delegate of macOS is the runtime's own, which SDL leaves in place.

| Platforms | Methods |
| --- | --- |
| iOS, tvOS, visionOS, Mac Catalyst | `application:willFinishLaunchingWithOptions:`, `application:didFinishLaunchingWithOptions:` |
| iOS, tvOS, visionOS, Mac Catalyst | `scene:willConnectToSession:options:`, `scene:openURLContexts:`, `scene:continueUserActivity:`, `windowScene:performActionForShortcutItem:completionHandler:` (not tvOS) |
| iOS, tvOS, visionOS, Mac Catalyst | `sceneDidBecomeActive:`, `sceneWillResignActive:`, `sceneWillEnterForeground:`, `sceneDidEnterBackground:` |
| iOS, tvOS, visionOS, Mac Catalyst | `application:didRegisterForRemoteNotificationsWithDeviceToken:`, `application:didFailToRegisterForRemoteNotificationsWithError:`, `application:didReceiveRemoteNotification:fetchCompletionHandler:`, `application:handleEventsForBackgroundURLSession:completionHandler:` |
| macOS | `applicationWillFinishLaunching:`, `applicationDidFinishLaunching:`, `application:openURLs:`, `application:didRegisterForRemoteNotificationsWithDeviceToken:`, `application:didFailToRegisterForRemoteNotificationsWithError:`, `application:didReceiveRemoteNotification:` |

- **Links that open the app.** UIKit hands the links, the user activities and the shortcut item that launch an app only to the connection options of its scene. Right after `scene:willConnectToSession:options:`, the runtime hands them to `scene:openURLContexts:`, `scene:continueUserActivity:` and `windowScene:performActionForShortcutItem:completionHandler:`. So one method serves a link, whether it opened the app or arrived while the app ran. The window of the app exists by then.
- **Completion handlers.** Each plugin that implements a method with a completion handler receives a handler of its own, which it calls once. The runtime calls the handler of the system once, after every plugin called its own, or at once when no plugin implements the method. A background fetch counts as new data when any plugin received new data, and otherwise as failed when any plugin failed. A shortcut action counts as handled when any plugin handled it.
- **Remote notifications in the background.** UIKit warns about an application delegate that implements `application:didReceiveRemoteNotification:fetchCompletionHandler:` in an app without the background mode `remote-notification`. So the runtime takes that method, and hands it to the plugins, only when the `Info.plist` of the app lists `remote-notification` in `UIBackgroundModes`. A plugin that receives remote notifications declares it with an `apple.infoPlist` contribution.
- **The window going away.** When the scene of the app disconnects, the runtime ends the covers that plugins left open and takes the overlay off the window. The overlay comes back when a scene connects again.

### Scenes of plugins

UIKit runs an app in scenes, and each scene has a role. The engine runs the scenes of its own roles: the window of the app, `UIWindowSceneSessionRoleApplication`, and the external displays of an iPhone or an iPad, `UIWindowSceneSessionRoleExternalDisplayNonInteractive`. A plugin runs the scenes of another role with an `apple.scene` contribution, such as the car display of CarPlay. The contribution names the role, the delegate class of the plugin and the class of the scene of the system:

```json
"contributions": [
    {"type": "apple.framework", "platforms": ["ios"], "name": "CarPlay.framework"},
    {
        "type": "apple.scene",
        "platforms": ["ios"],
        "role": "CPTemplateApplicationSceneSessionRoleApplication",
        "delegateClass": "CarSceneDelegate",
        "sceneClass": "CPTemplateApplicationScene"
    },
    {"type": "apple.entitlements", "platforms": ["ios"], "values": {"com.apple.developer.carplay-maps": true}}
]
```

- **The scene manifest.** The Apple backend writes each scene into `UISceneConfigurations` of `UIApplicationSceneManifest` in `Info.plist`, under the id of the plugin, so the system knows that the app runs scenes of that role. One plugin of an app runs each role, and one plugin may run several, such as the car display, the Dashboard and the instrument cluster of CarPlay, with the roles `CPTemplateApplicationSceneSessionRoleApplication`, `CPTemplateApplicationDashboardSceneSessionRoleApplication` and `CPTemplateApplicationInstrumentClusterSceneSessionRoleApplication`. A second plugin with the same role, or a plugin with a role of the engine, stops the preparation with the plugins named. A key that the system reads in the scene manifest beside the configurations, such as `CPSupportsDashboardNavigationScene` and `CPSupportsInstrumentClusterNavigationScene`, which tell CarPlay that a navigation app draws its map in the Dashboard and in the cluster, comes from an `apple.infoPlist` contribution, which joins the scene manifest key by key.
- **The connection.** When the system connects a scene, the runtime answers UIKit by its role. The roles of the engine keep the delegates of the engine. The role of an `apple.scene` of a plugin, which the runtime reads from `haylen-plugins.json` while the app launches, as it reads the plugin classes, takes the delegate class and the scene class of that plugin. A role that neither the engine nor a plugin runs connects a scene without a delegate, and the log says which role it was and how a plugin runs it. A delegate class that the app lacks, or a scene class that the app does not link, is logged as an error, and the scenes of that role do not run.
- **The delegate.** UIKit creates the delegate of each scene, so the delegate reaches the plugin through a reference that the plugin class keeps once it loads, which happens before any scene connects. The scenes of plugins never become the window of the app, so they receive none of the [events of the app](#events-of-the-app), which belong to the scene of the window, and their delegate hears its own scene.
- **The display of a scene.** A plugin that draws the app in its scene, such as the map of a navigation app under the templates of CarPlay, adds the view of the scene as a display of the engine with `addDisplay:title:view:` of its context, and the app opens an output there, as [displays from plugins](displays.md#displays-from-plugins) describes. The safe area of the view of a CarPlay map follows the panels and buttons of CarPlay, which makes the work area of the display.
- **A scene before the window.** A scene of a plugin that connects before the scene of the window, such as the car display when the person opens the app from the car, runs its delegate at once. Its plugin holds the engine there with `holdEngine:` of its context, which starts the app and its Lua without a window, and then adds the view of the scene as a display, so the app draws its output on the car display. The scene of the window that connects later, once the person opens the app on the phone, takes the window over with the app as it runs. A plugin that does not hold the engine shows what its native part knows alone until the scene of the window starts the app, and the events it sends wait for the app, as [the Apple context](#the-apple-context) describes.

```swift
// plugins/car-map/apple/CarMapSceneDelegate.swift
import CarPlay

final class CarMapSceneDelegate: UIResponder, CPTemplateApplicationSceneDelegate {
    private var hold: HaylenEngineHold?
    private var display: HaylenDisplay?

    func templateApplicationScene(_ scene: CPTemplateApplicationScene, didConnect controller: CPInterfaceController, to window: CPWindow) {
        guard let context = CarMapPlugin.shared?.context else {
            return
        }

        hold = context.holdEngine("car")
        display = context.addDisplay("map", title: "Car map", view: window)
    }

    func templateApplicationScene(_ scene: CPTemplateApplicationScene, didDisconnect controller: CPInterfaceController, from window: CPWindow) {
        display?.remove()
        hold?.release()
    }
}
```

- **Testing.** The Simulator app of Xcode 26 attaches the CarPlay display of an iOS simulator through I/O > External Displays > CarPlay, while the device tools of Xcode 27 attach one only to a physical iPhone, and no command attaches it without a window. Once the display shows, the UI tests of `haylen app test` reach it through the CarPlay apps of the system, `com.apple.CarPlayApp` and `com.apple.CarPlayTemplateUIHost`, whose home button moves between the home screen of apps and the Dashboard, and `xcrun simctl io <device> screenshot --display=external` captures it. The instrument cluster shows on a car whose cluster shows maps or on the CarPlay Simulator of the device tools with a physical iPhone.
- **A process that ends on the car display.** When the process of an app ends while its scene shows on the car display, as when a UI test ends the app, the CarPlay host of the system keeps that scene, and the car display stays blank for the later processes of the app, also when the person picks the app again on CarPlay, since the new process gets no scene of the car display. The system decides this, and no API lets an app ask for a new scene, so a UI test that shows the app on CarPlay leaves CarPlay on another screen, such as its home screen of apps, before the app ends. The CarPlay host of the iOS 26.5 simulator ends as soon as any map template loads, since it sends `vehicleSupportsDestinationSharing` to an object of its own that lacks it, so a navigation app runs its car display on a simulator of another iOS version, such as iOS 18.6. The scene manifest, the routing of roles and the data that a plugin hands its scenes are checked by the tests of the tooling, the engine and the app.

### Notifications

The engine links no framework for notifications and refers to none of UserNotifications. A plugin that posts or receives notifications declares `UserNotifications.framework` in an `apple.framework` contribution, so an app links it only when one of its plugins uses it.

The notification center has one delegate, which the system needs while the app launches to deliver the response to a notification that launched the app, through `userNotificationCenter(_:didReceive:withCompletionHandler:)`. So the plugin makes itself the delegate of `UNUserNotificationCenter` in `start(with:)`, which the runtime calls while the app launches, before launching ends. Several plugins of an app that show or receive notifications share the center through one plugin that they [depend on](#dependencies-between-native-parts), which owns the delegate and hands its events to them, since a second delegate would replace the first. The owner names the role `notificationCenter` in a [`systemRole`](../reference/plugin-json.md#roles-of-the-system) contribution, so an app that lists two owners stops at its preparation with both named. The center may call its delegate on any queue, so the methods are `nonisolated` and reach the plugin context on the main actor.

```swift
// plugins/reminders/apple/RemindersPlugin.swift
import UserNotifications

@objc(RemindersPlugin)
final class RemindersPlugin: NSObject, HaylenPlugin, UNUserNotificationCenterDelegate {
    private var context: HaylenPluginContext!

    func start(with context: HaylenPluginContext) {
        self.context = context
        UNUserNotificationCenter.current().delegate = self
    }

    // The reminders show while the app is in front too.
    nonisolated func userNotificationCenter(_ center: UNUserNotificationCenter, willPresent notification: UNNotification, withCompletionHandler completionHandler: @escaping (UNNotificationPresentationOptions) -> Void) {
        completionHandler(notification.request.identifier.hasPrefix("reminders.") ? [.banner, .sound] : [])
    }

    // A tap that launched the app waits for the first listener of reminderOpened.
    nonisolated func userNotificationCenter(_ center: UNUserNotificationCenter, didReceive response: UNNotificationResponse, withCompletionHandler completionHandler: @escaping () -> Void) {
        let identifier = response.notification.request.identifier
        Task { @MainActor in
            self.context.emit("reminderOpened", payload: ["identifier": identifier], options: .retain)
        }
        completionHandler()
    }
}
```

### Apple background tasks

A plugin that schedules work of the system, such as a refresh of `BGTaskScheduler`, declares the identifiers of its tasks in `BGTaskSchedulerPermittedIdentifiers` and the background mode `fetch` or `processing` through `apple.infoPlist` contributions, registers the launch handler of each task in `start(with:)`, which runs before launching ends as `BGTaskScheduler` asks, and submits its requests itself. Its launch handler starts a [background task](../core/lifecycle.md#background-tasks) of the engine, which starts the app without a window when none runs, and its expiration handler expires it. The iOS simulator refuses the requests of `BGTaskScheduler`, and only the debugger of Xcode launches a task there, with the command that the documentation of Apple gives, so a test on the simulator starts the task of the engine through the plugin itself.

```swift
// plugins/news-refresh/apple/NewsRefreshPlugin.swift
import BackgroundTasks

@objc(NewsRefreshPlugin)
final class NewsRefreshPlugin: NSObject, HaylenPlugin {
    func start(with context: HaylenPluginContext) {
        BGTaskScheduler.shared.register(forTaskWithIdentifier: "com.example.news.refresh", using: .main) { task in
            let running = context.startBackgroundTask(task.identifier, seconds: 25) { succeeded in
                task.setTaskCompleted(success: succeeded)
            }
            task.expirationHandler = { running?.expire() }
        }
    }
}
```

### Apple overlays

The property `context.overlay` places native views of the plugin over the app, such as a banner. Its method `addView:placement:`, `add(_:placement:)` in Swift, takes a view and a `HaylenPlacement`. It returns a `HaylenOverlayItem`, `HaylenOverlay.Item` in Swift:

| Member | Meaning |
| --- | --- |
| `updatePlacement:`, `update(_:)` in Swift | Places the view again with another placement. |
| `visible`, `isVisible` in Swift | Shows or hides the view. The view reserves its edge only while it shows. |
| `bounds` | The frame of the view over the app, in points from the top left corner, after the overlay laid it out. |
| `remove` | Takes the view off the overlay and gives its edge back. A removed item ignores later updates. |

A placement has the fields of the placements of the [web overlay](#web-overlays), in points:

| Field | Default | Meaning |
| --- | --- | --- |
| `anchor` | `HaylenPlacementAnchorBottom`, `.bottom` in Swift | Where the view sits: top, bottom, left, right, the four corners or center. |
| `margin` | `0` | The distance from the edges that the anchor names. |
| `insideSafeArea` | `YES` | Whether the view stays inside the safe area of the window, away from the home indicator, the camera housing and the overscan of TVs. |
| `reserve` | `NO` | Whether the view reserves the edge that its anchor names, from the edge of the window to its far side, while it shows. A centered view reserves nothing. |
| `width`, `height` | `0` | The size of the view. Zero keeps the size that its own constraints or its intrinsic content size give it, as for a button or a label. |

The overlay is a view over the view of the app. Touches and clicks reach the views of the overlay where they are, and the app everywhere else. The overlay places its views with Auto Layout, against its safe area layout guide, or against its edges when `insideSafeArea` is `NO`. So they follow rotation, iPad split view and resized Mac Catalyst and macOS windows. Whenever its layout changes, it reports the edges that views reserve in points, which the app sees as its safe area shrinking. A view added before the window exists shows once it does. On tvOS, and for the keyboard focus of iPad and Mac Catalyst, the views of the overlay never take the focus, so the remote and the keyboard keep driving the app. A plugin whose UI the remote must drive presents a view controller over the app, with a cover.

```swift
// Shows a banner at the bottom of the safe area, which the UI of the app anchored to the safe area moves above.
let placement = HaylenPlacement(anchor: .bottom)
placement.reserve = true
placement.width = 320
placement.height = 50
let banner = context.overlay.add(bannerView, placement: placement)

// Later, the banner moves to the top, and finally goes away.
banner.update(HaylenPlacement(anchor: .top))
banner.remove()
```

### Apple native views

The property `context.views` holds the views that the `nativeView` nodes of the GUIs show, as the [native views guide](../ui/native-views.md) describes. Its method `add:factory:`, `add(_:factory:)` in Swift, adds the view `name` and returns a `HaylenConnection` whose `disconnect` removes it, which a later factory of the name replaces too. For every node that names the plugin and `name`, the runtime calls the factory on the main thread with a `HaylenViewRequest`, and the factory returns an object of the protocol `HaylenView`, or `nil` after it failed the request with the reason. The request has these members:

| Member | Meaning |
| --- | --- |
| `viewId`, `id` in Swift | The number of the view, which the calls of the bridge name it by in `view`. |
| `params` | The parameters of the node as an `NSDictionary`. |
| `mode` | How the GUI shows the view: `layered` or `stream`. |
| `interaction` | Who takes the pointer over the view: `cooperative`, `nativeFirst` or `none`. |
| `focusable` | Whether the view takes the focus of the keyboard. |
| `emit:data:`, `emit(_:data:)` in Swift | Sends the event of the plugin with the JSON of the data, which the app hears on the node. |
| `setPreferredSize:` | Tells the size in points that the content prefers, which a node that fits its content takes. |
| `showStream:` | In the `stream` mode, names the video stream of the plugin that `openVideoStream:options:` opened, whose frames the node draws, and shows the view. |
| `fail:` | Fails the view with the sentence that says why, so the node shows its placeholder. |

Every member of `HaylenView` is optional, and the runtime calls them on the main thread:

| Member | Meaning |
| --- | --- |
| `view` | The `UIView` or `NSView` of the `layered` mode, which the runtime sizes to the node and places, clips, rounds, fades and transforms with it. |
| `setParams:` | Takes the parameters that the node holds now, every time the app changes them. A view without it fails then. |
| `focus:` | Takes the focus of the keyboard at the first control of the view for `first` or at its last control for `last`. Without it, the runtime moves the focus of the system into the view. |
| `setVisible:` | Hears that the view hides or shows again, such as when its node scrolls out of sight. |
| `pointer:`, `key:`, `text:` | In the `stream` mode, take the input that the node takes over the picture of the view, with positions in framebuffer pixels from the top left of the view. |
| `releaseView` | Ends the view, once its node left the GUI. |

```swift
// Shows a web page in every node that names the view "page" of the plugin.
context.views.add("page") { request in
    let page = PageView(request: request)
    page.load(request.params["url"] as? String ?? "about:blank")
    return page
}

@MainActor
final class PageView: NSObject, HaylenView {
    private let request: HaylenViewRequest
    private let web = WKWebView(frame: .zero)

    init(request: HaylenViewRequest) {
        self.request = request
    }

    var view: UIView {
        web
    }

    func load(_ url: String) {
        guard let address = URL(string: url) else {
            request.fail("The page \"\(url)\" is no address.")
            return
        }
        web.load(URLRequest(url: address))
        request.emit("loaded", data: ["url": url])
    }

    func setParams(_ params: [String: Any]) {
        load(params["url"] as? String ?? "about:blank")
    }
}
```

The keys that the person types while a control of a view holds the focus stay with the view, so the app does not hear them. The pointer over a part of a view that content of the GUI covers goes to the GUI.

### Info.plist keys, entitlements and resources

The `apple.infoPlist`, `apple.entitlements` and `apple.privacy` contributions merge into the files of every platform that they list, as [Apple platforms](#apple-platforms) describes. So a plugin declares there the URL schemes it answers, the background modes it needs, the usage descriptions of the permissions it asks for and the capabilities it uses:

```json
"contributions": [
    {"type": "apple.framework", "platforms": ["ios", "macos"], "name": "UserNotifications.framework"},
    {
        "type": "apple.infoPlist",
        "platforms": ["ios", "macos"],
        "values": {
            "CFBundleURLTypes": [{"CFBundleURLName": "com.haylen.plugins.push", "CFBundleURLSchemes": ["${urlScheme}"]}],
            "UIBackgroundModes": ["remote-notification"]
        }
    },
    {"type": "apple.entitlements", "platforms": ["ios", "macos"], "values": {"aps-environment": "${apsEnvironment}"}}
]
```

A URL scheme of `CFBundleURLTypes` opens the app. Its plugins receive the link in `scene:openURLContexts:`, or in `application:openURLs:` on macOS. Remote notifications need the entitlement `aps-environment`, which the app signs with through the entitlements file of its platform.

### Swift helpers

The folder `engine/platform/apple/swift/` adds Swift helpers on top of the Objective-C API, with `HaylenFailure.swift`, `HaylenJson.swift` with the conversions of `Codable` values that the other helpers share, and one file `Type+Subject.swift` for each class that it extends, such as `HaylenPluginContext+Async.swift`. The Apple SDK carries the folder, and the Apple backend writes it into the generated project of every app, Lua or C++, whose app target compiles it with the bridging header `HaylenBridging.h` of the project.

| Helper | Meaning |
| --- | --- |
| `context.addHandler(method) { (params: Params) async throws -> Result in ... }` | Answers `<id>.<method>` with an async function on the main actor and returns its `HaylenConnection`. `Params` decodes from the parameters of the call with `JSONDecoder`, and `Result` encodes the answer with `JSONEncoder`. A thrown `HaylenFailure(message, code:, data:)` fails the call with its code and data. Any other error fails it with the code `exception` and the type of the error in `data.type`. The task of the call is cancelled when the app cancels the call or its timeout passes. |
| `try context.emit(event, payload, options: [])` | Sends `<id>.<event>` with an `Encodable` payload as the `HaylenEmitOptions` say, `.retain`, `.batched`, both or none. It throws the error of the encoder when the payload does not encode. |
| `context.addScreen(name) { (params: Params, screen: HaylenScreen) in ... }` | Opens the screen `<id>.<name>` with an opener on the main actor, whose `Params` decode from the parameters of the app with `JSONDecoder`. A thrown `HaylenFailure` fails the screen with its code and data, and any other error fails it with the code `exception`. |
| `screen.finish(encoding: result)` | Ends a screen with an `Encodable` result. A result that does not encode fails the screen with the code `exception`. |
| `screen.fail(error)` | Ends a screen with an error, a `HaylenFailure` with its code and data and any other error with the code `exception`. |
| `try context.require(.usageDescription("NSCameraUsageDescription"), ...)` | Throws a `HaylenFailure` with the code `unsupported` and `data.missing` when the project lacks any of the [requirements](#apple-requirements), after it logged each missing one once. A handler that lets it through fails its call with it. |

These helpers carry JSON alone. So bytes cross through the dictionaries of `addHandler:handler:`, `emit:payload:options:` and `finishWithResult:`.

```swift
struct Purchase: Encodable {
    let product: String
    let token: String
}

// A purchase that finished while the app was closed reaches the first listener of purchaseUpdated.
try context.emit("purchaseUpdated", Purchase(product: "coins", token: transaction.jwsRepresentation), options: .retain)
```

## The Android part

The Android part of a plugin is the Android library module that `module` of the `android` part names. The Android backend includes it in the Gradle project that it generates for the app, as [Android](#android) describes. The module depends on `dev.haylen:haylen-plugin-api`, the faces of the package `dev.haylen.plugin` that a plugin speaks, with the AndroidX libraries they take as APIs, AppCompat, the activity library and core. The engine library implements them in the app, so a plugin never compiles against the engine itself. The `class` of the `android` part names the plugin class:

```kotlin
// plugins/share-sheet/android/build.gradle.kts
// The Android project of the app gives every module the engine version it builds with.
val haylenEngineVersion = extra["haylenEngineVersion"] as String

dependencies {
    implementation("dev.haylen:haylen-plugin-api:$haylenEngineVersion")
}
```

```json
"parts": {
    "lua": {},
    "android": {"module": "android", "class": "com.haylen.plugins.sharesheet.ShareSheetPlugin"}
}
```

### Verified dependencies

Gradle checks every artifact and every POM that the project of an app downloads against its SHA-256, so a dependency that a repository changes or that a network alters never reaches an app. The template of the Android backend lists the hashes of everything that the project of every app downloads, the Android Gradle plugin, Kotlin, the AndroidX libraries of the engine libraries and what they take, and trusts the engine libraries of the group `dev.haylen`, which come from the Android SDK that the developer built. A plugin module that depends on more, such as a library of AndroidX or the SDK of a service, lists the hashes of what it adds in `verification-metadata.xml` next to its build script, in the format of Gradle, and the backend joins it into `gradle/verification-metadata.xml` of the project. Two files that give one artifact different hashes stop the preparation with both owners named, and an artifact without a hash stops the build with a sentence that names the artifact and the plugin.

Gradle writes the file from what it downloads. Build an app that uses the plugin once with the option `--write-verification-metadata sha256` and an empty Gradle home, and keep in the file of the plugin the components that the file of the template does not list:

```bash
GRADLE_USER_HOME="$(mktemp -d)" gradle -p build/apps/<app>-<hash>/android-debug/project --write-verification-metadata sha256 :app:assembleDebug :app:assembleRelease
```

```xml
<?xml version="1.0" encoding="UTF-8"?>
<verification-metadata xmlns="https://schema.gradle.org/dependency-verification">
   <components>
      <component group="androidx.car.app" name="app" version="1.8.0">
         <artifact name="app-1.8.0.aar">
            <sha256 value="<the SHA-256 that Gradle wrote>"/>
         </artifact>
      </component>
   </components>
</verification-metadata>
```

### Engine libraries

The engine library declares only what every app needs. The faces of plugins and the parts that only some apps want are libraries of their own, which the Android SDK of the engine holds next to it in its local Maven repository, at the engine version, and a plugin module depends on the ones it uses.

| Library | What it brings | Who depends on it |
| --- | --- | --- |
| `dev.haylen:haylen` | The player, `HaylenActivity`, the platform bridge, the provider `HaylenPluginProvider` that starts the plugins and the implementations of the faces of plugins, with `haylen-plugin-api` and GameActivity as APIs. Its manifest declares OpenGL ES 3 alone, with no permission and no component. | The app module. |
| `dev.haylen:haylen-plugin-api` | The faces of the package `dev.haylen.plugin` that a plugin speaks, `HaylenPlugin`, `HaylenPluginContext` and the types they take, and the data views of `com.varn.VarnDataView`, with AppCompat, the activity library and core as APIs. | Every plugin module. |
| `dev.haylen:haylen-links` | The manifest that declares the activity that receives links and notification taps, `HaylenLinkActivity` of the engine library, exported so that plugins add their intent filters to it, as [links and notifications](#links-and-notifications) describes. | Plugins that receive links or post notifications. |
| `dev.haylen:haylen-wear` | The ambient mode of the screen of a watch, which the activity follows once an app links it, with `haylen` as an API. | The app module of a build of the format `wear`, which the Android backend adds. |
| `dev.haylen:haylen-coroutines` | Handlers of a plugin written as suspending functions, `HaylenCoroutines.addHandler`, with `haylen-plugin-api` and `kotlinx-coroutines-android` as APIs. | Kotlin plugins with suspending handlers. |

An app whose plugins have no plugin class and no link activity has no provider and no exported component besides its launcher activity. `HaylenActivity` logs an error with the tag `haylen` when `haylen-plugins.json` names plugin classes while the provider never ran, which happens when the manifest of the app lost the provider, and the error says to prepare the app again with `haylen app prepare`.

### The Android plugin class

A plugin class extends `dev.haylen.plugin.HaylenPlugin` and has a public constructor without parameters. `HaylenPluginProvider`, a content provider of the engine library that the generated manifest of the app declares, starts with the app process, before `Application.onCreate`. Its `initOrder` is 50, so the providers that SDKs start with at 100 have run by then.

The provider reads `haylen-plugins.json` of the APK assets. It creates the class that each plugin names in `class` once and calls `start` with the context of the plugin, in the [load order](#load-order) of the file. So SDKs set up before any app code runs. The Android backend writes that file into the generated project when it prepares it, with the id, the version, the parameter values and the plugin class of every plugin with an Android part, the class that the `dev.haylen.plugin.<id>` meta-data of its module names. The runtime never reads `haylen.json` or a `plugin.json` for them, which a protected release keeps in its encrypted app domain. The engine receives the ids of the plugins that loaded, which `handle.native` and `bridge.plugins()` show in Lua.

- Some classes cannot be found or created, such as a class that the module lacks or one without a public constructor without parameters. Such a class is logged as an error with the tag `haylen` that names the class and the plugin. So is a class that does not extend `HaylenPlugin`. The plugin then runs without its native part.
- A `start` that throws is logged the same way. The handlers and screens it added go away, and the plugin runs without its native part.
- Once the app ends for good, when the last activity finished and no hold of the engine lasts, the runtime calls the optional `stop(context)` of every plugin once on the main thread, the last plugin first, and then ends the handlers, screens and covers it added. A change of the configuration that recreates the activity is no end. A plugin that holds a camera, a sensor or a connection lets it go there. The process lives on, so the next activity, hold of the engine or background task creates the plugin classes again and starts them. Android, like iOS, ends a process in the background without telling it, so `stop` never runs then.

```kotlin
// plugins/share-sheet/android/src/main/kotlin/ShareSheetPlugin.kt
package com.haylen.plugins.sharesheet

import android.app.Activity
import android.content.Intent
import android.os.Bundle
import androidx.activity.result.ActivityResultLauncher
import androidx.activity.result.contract.ActivityResultContracts
import androidx.appcompat.app.AppCompatActivity
import dev.haylen.plugin.HaylenFailure
import dev.haylen.plugin.HaylenPlugin
import dev.haylen.plugin.HaylenPluginContext
import dev.haylen.plugin.HaylenReply
import org.json.JSONObject

class ShareSheetPlugin : HaylenPlugin() {
    private var chooser: ActivityResultLauncher<Intent>? = null
    private var pending: HaylenReply? = null

    override fun start(context: HaylenPluginContext) {
        // Answers share-sheet.share once the person leaves the chooser.
        context.addHandler("share") { params, reply ->
            val launcher = chooser ?: throw HaylenFailure("The app has no activity yet.", "noWindow", null)
            val send = Intent(Intent.ACTION_SEND).setType("text/plain").putExtra(Intent.EXTRA_TEXT, (params as JSONObject).getString("text"))
            pending = reply
            launcher.launch(Intent.createChooser(send, null))
        }
    }

    // Every activity takes the launcher before it starts, under a key of the plugin, so a result that Android delivers to a new activity finds it.
    override fun onActivityCreated(activity: AppCompatActivity, savedInstanceState: Bundle?) {
        chooser = activity.activityResultRegistry.register("share-sheet.share", activity, ActivityResultContracts.StartActivityForResult()) { result ->
            pending?.success(JSONObject().put("completed", result.resultCode == Activity.RESULT_OK))
            pending = null
        }
    }
}
```

The same plugin in Java:

```java
// plugins/share-sheet/android/src/main/java/com/haylen/plugins/sharesheet/ShareSheetPlugin.java
package com.haylen.plugins.sharesheet;

import android.app.Activity;
import android.content.Intent;
import android.os.Bundle;
import androidx.activity.result.ActivityResultLauncher;
import androidx.activity.result.contract.ActivityResultContracts;
import androidx.appcompat.app.AppCompatActivity;
import dev.haylen.plugin.HaylenFailure;
import dev.haylen.plugin.HaylenPlugin;
import dev.haylen.plugin.HaylenPluginContext;
import dev.haylen.plugin.HaylenReply;
import java.util.Collections;
import org.json.JSONObject;

public final class ShareSheetPlugin extends HaylenPlugin {
    private ActivityResultLauncher<Intent> chooser;
    private HaylenReply pending;

    @Override
    public void start(HaylenPluginContext context) {
        context.addHandler("share", (params, reply) -> {
            if (chooser == null) {
                throw new HaylenFailure("The app has no activity yet.", "noWindow", null);
            }
            Intent send = new Intent(Intent.ACTION_SEND).setType("text/plain").putExtra(Intent.EXTRA_TEXT, ((JSONObject) params).getString("text"));
            pending = reply;
            chooser.launch(Intent.createChooser(send, null));
        });
    }

    @Override
    public void onActivityCreated(AppCompatActivity activity, Bundle savedInstanceState) {
        chooser = activity.getActivityResultRegistry().register("share-sheet.share", activity, new ActivityResultContracts.StartActivityForResult(), result -> {
            if (pending != null) {
                pending.success(Collections.singletonMap("completed", result.getResultCode() == Activity.RESULT_OK));
                pending = null;
            }
        });
    }
}
```

### The Android context

`HaylenPluginContext` of `dev.haylen.plugin` is the part of the engine that a plugin sees, one for each plugin, which the engine library implements. Adding handlers and screens, emitting and covering work from any thread. The activity and the overlay belong to the main thread.

| Member | Meaning |
| --- | --- |
| `id()` | The id of the plugin. |
| `application()` | The `Application` of the app. |
| `activity()` | The running activity of the app as an `AppCompatActivity`, and so a `FragmentActivity` and a `ComponentActivity`, which SDKs take as it is, or `null` while there is none, as in `start`. |
| `parameters()` | The parameters of the plugin in `haylen.json`, over the `default` of every parameter of `plugin.json`, as a `JSONObject`. These are the same values as `handle.parameters` in Lua. |
| `addHandler(method, handler)`, `addHandler(method, options, handler)` | Answer `<id>.<method>` with a `HaylenHandler`, which replies once through its `HaylenReply`, as the [platform bridge guide](platform-bridge.md#android) describes, and return a `HaylenConnection` whose `disconnect()` removes the handler, which a later handler of the method replaces too. The handler runs on the main thread or, with `HaylenHandlerOptions.BACKGROUND`, on the shared background thread that [threads](#threads) describes. |
| `addScreen(name, contract, input, output)`, `addScreen(name, opener)` | Open the screen `<id>.<name>` through an Activity Result contract or an opener, as [Android screens](#android-screens) describes, and return a `HaylenConnection` whose `disconnect()` removes the screen. |
| `restoredScreen()` | The `HaylenScreen` of the plugin that showed when the process ended, which the plugin ends once its answer arrives, or `null`. |
| `openVideoStream(name, options)`, `openAudioStream(name, options)` | Open the video or audio [stream](#streams) of a name with a `HaylenVideoStream.Options` or a `HaylenAudioStream.Options`, or return the one that is open. They throw an `IllegalArgumentException` for arguments that the stream cannot take. |
| `on(event, listener)` | Hears the [event of the engine](#events-of-the-engine) of the name, such as `appErrorRaised`, with a `HaylenListener` that receives its fields as a `JSONObject` on the main thread, and returns a `HaylenConnection` whose `disconnect()` ends it. It throws an `IllegalArgumentException` for an empty name. |
| `emit(event, payload)`, `emit(event, payload, options)` | Send the event `<id>.<event>`. The options `HaylenEmitOptions.RETAIN` and `HaylenEmitOptions.BATCHED`, or `new HaylenEmitOptions(retain, batched)`, send it retained, batched or both. The payload is converted like the value of `reply.success`, with `byte[]` and `ByteBuffer` values as bytes. |
| `overlay()` | The overlay that places native views of the plugin over the app, as [Android overlays](#android-overlays) describes. |
| `views()` | The native views of the plugin, which the `nativeView` nodes of the GUIs show, as [Android native views](#android-native-views) describes. |
| `requirements()` | The `HaylenRequirements` of the plugin, as [Android requirements](#android-requirements) describes. |
| `coverApp()` | Covers the app while native UI of the plugin shows over it, as [covering the app](#covering-the-app) describes, and returns a `HaylenCover` whose `release()` ends the cover, which also ends with the activity. A cover made while no activity exists is logged as a warning and covers nothing. |
| `linkIntent()` | An intent for the activity of links and notifications, which the `dev.haylen:haylen-links` library declares, so the plugin sets its action and extras and starts it from a notification, as [links and notifications](#links-and-notifications) describes. |
| `runOnMainThread(task)` | Runs the task at once on the main thread, and posts it there from any other thread. Use it for callbacks of SDKs that arrive on threads of their own. |
| `holdEngine(reason)` | Holds the engine of the process for the reason, such as `"car"`, and starts it without an activity when none runs, as [the engine without a window](../core/lifecycle.md#the-engine-without-a-window) describes. It returns a `HaylenEngineHold`, whose `release()` lets the hold go once, and works from any thread. A hold made in `start` begins once every plugin started. It throws an `IllegalArgumentException` for an empty reason. |
| `startBackgroundTask(name, seconds, finish)` | Starts the [background task](../core/lifecycle.md#background-tasks) that the system woke the app for, such as a work of WorkManager, with its name and the seconds that the system gives it, and holds the engine for it, which starts the app without an activity when none runs. The `HaylenBackgroundTask.Finish` runs on the frame thread of the engine once the app finished the task or its seconds passed, with `false` for work that failed or ran too long, so the plugin hands the result to its `Worker` there. It returns a `HaylenBackgroundTask` whose `expire()`, which the plugin calls from `onStopped` of its `Worker`, ends the task as expired without the finish. It works from any thread and throws an `IllegalArgumentException` for an empty name, seconds that are not positive or a missing finish. |
| `addDisplay(name, title, surface, width, height, density)` | Adds the display `<id>.<name>` of the plugin over a `Surface` of the plugin, such as the one that the Car App Library hands a navigation app, with its size in pixels and the pixels in a density-independent pixel. It returns a `HaylenDisplay` whose `setWorkArea`, `setAppearance` and `setForeground` describe it, whose `postScroll` and `postKey` hand its input to the engine and whose `remove()` takes it away, as [displays from plugins](displays.md#displays-from-plugins) describes. It works from any thread and throws an `IllegalArgumentException` for an empty name or the name of a display that the plugin did not remove yet. |

Events that native code sends while no app runs wait in the engine library, up to 32 per name with the oldest dropped first. That covers events sent from `start` before the first activity loads the native library, while the app restarts and between two activities. They reach the next app in order once it starts. So a link that opens the app, which the plugin sends retained, reaches the first Lua listener of its name however late it comes.

A plugin adds a suspending handler with `HaylenCoroutines.addHandler(context, method) { params -> result }`, which answers `<id>.<method>` like its other handlers and returns their `HaylenConnection`. A plugin with suspending handlers adds `implementation("dev.haylen:haylen-coroutines:$haylenEngineVersion")` to its module:

```kotlin
import dev.haylen.plugin.HaylenCoroutines
import kotlinx.coroutines.delay

override fun start(context: HaylenPluginContext) {
    HaylenCoroutines.addHandler(context, "loadProfile") { params ->
        delay(100)
        mapOf("id" to (params as JSONObject).getString("id"), "name" to "Player")
    }
}
```

### Events of the activity

`HaylenActivity` hands its events to every plugin, in load order, on the main thread. The activity calls `onActivityCreated` and `onActivityDestroyed` itself. Its AndroidX lifecycle hands over the start, the resume, the pause and the stop, through an observer that the activity adds after `onActivityCreated`. So a plugin hears of a start or a resume after the activity handled it, and of a pause or a stop before.

| Method | When |
| --- | --- |
| `onActivityCreated(activity, savedInstanceState)` | A new activity loaded the native library and has not started yet. Plugins add their [Activity Result launchers](#activity-results-and-permissions) here. `activity.getIntent()` is the intent that launched it, such as a link or a notification that opened the app. |
| `onActivityStarted(activity)`, `onActivityResumed(activity)`, `onActivityPaused(activity)`, `onActivityStopped(activity)` | The lifecycle of the activity changes state. |
| `onActivityDestroyed(activity)` | The activity goes away after its app stopped. The views of the plugins over the app leave, and their covers end right after. |
| `onNewIntent(intent)` | A [link or a notification](#links-and-notifications) reaches the running app, or a launch reaches the activity while it is on top, as the launcher icon does. The activity already holds the intent, so `getIntent()` returns it too. |
| `onConfigurationChanged(configuration)` | A change that the activity handles itself, which the manifest of the template lists: orientation, screen size and layout, density, keyboard, navigation and UI mode. Other changes, such as the language, create a new activity. |
| `onWindowFocusChanged(hasFocus)` | The window of the activity gains or loses the focus. The app draws only while it has it. Views over the app take the focus inside the window without taking it from the window. |
| `onTrimMemory(level)` | The system asks for memory. |

### Activity results and permissions

The activity is a `ComponentActivity`. So plugins start activities for a result, and ask for permissions, with the Activity Result API, and no plugin shares request codes with another. A plugin makes each launcher in `onActivityCreated`, before the activity starts, as the API requires. It calls `activity.activityResultRegistry.register(key, activity, contract, callback)` with a key of its own, such as `<id>.<name>`, and the launcher ends with its activity. `ActivityResultContracts.RequestPermission` and `RequestMultiplePermissions` ask for permissions the same way.

Sometimes the activity is gone by the time the other activity returns, after the activity was recreated or the process ended while the other app showed. Then Android keeps the result, and delivers it to the launcher with the same key of the new activity once that one starts. No call of the app waits for it then, and no app of the new process listens yet. So a plugin that reports such a result to the app sends it retained, which waits for the first listener.

The activity makes launchers of its own, under keys that start with `haylen.`, for the [screens](#android-screens) of plugins. So plugins keep their keys out of that prefix, except for the key `haylen.<id>.<name>` of a screen of their own, and the plugins that share one launcher of permissions do so through a plugin they depend on, as [permissions](#permissions) describes.

```kotlin
override fun onActivityCreated(activity: AppCompatActivity, savedInstanceState: Bundle?) {
    scan = activity.activityResultRegistry.register("scanner.scan", activity, ActivityResultContracts.StartActivityForResult()) { result ->
        pending?.success(JSONObject().put("code", result.data?.getStringExtra("code")))
        pending = null
    }
}
```

SDKs that take an `ActivityResultCaller`, a `ComponentActivity`, a `FragmentActivity` or a `LifecycleOwner`, such as paywalls, payment sheets, biometric prompts and sign-in flows, take the activity itself. SDKs that add their views to the content of the activity, such as in-app messages, draw over the app. A plugin may add fragments with `activity.supportFragmentManager`, and place a `ComposeView` with the overlay. A plugin whose UI answers the back button itself, such as a sheet over the app, adds an `OnBackPressedCallback` to `activity.onBackPressedDispatcher`, with the activity as its lifecycle owner. That callback goes before the callback of the app while it is enabled.

### Links and notifications

The activity of the template is single top, so it stays the one activity that the native side of GameActivity needs. When the launcher icon brings the app back, every screen that showed over the app, such as a purchase, a bank check or a sign-in page, shows again as the person left it.

Links and notifications go to `dev.haylen.HaylenLinkActivity`, which shows nothing and runs in a task of its own. It hands them to the running `HaylenActivity`, whose plugins receive them in `onNewIntent`, and brings the task of the app to the front as the launcher icon does. When no activity runs, it keeps them for the `HaylenActivity` that the launch creates, whose plugins find them in `activity.getIntent()` in `onActivityCreated`. Android may also restore an activity after it ended the process in the background. That activity keeps the intent it started with, and hands the link to `onNewIntent` right after `onActivityCreated`.

The link activity is exported, since other apps start it. So only the manifest of `dev.haylen:haylen-links` declares it, and a plugin that posts notifications depends on that library. The scheme of the links of a plugin is a [`urlScheme` contribution](../reference/plugin-json.md#types-of-the-core), which the Android backend turns into an intent filter of that activity in the manifest of the app, with the library among the dependencies of the app. Other intent filters, such as those of App Links, go on that activity in the manifest of the module of the plugin. The notifications that a plugin posts start that activity through the intent that `context.linkIntent()` returns, so the plugin names no class of the engine:

```json
{"type": "urlScheme", "platforms": ["ios", "android", "windows", "linux"], "scheme": "${urlScheme}"}
```

```kotlin
val open = context.linkIntent().setAction("com.haylen.plugins.push.OPEN").putExtra("message", messageId).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK)
val tap = PendingIntent.getActivity(context.application(), messageId.hashCode(), open, PendingIntent.FLAG_IMMUTABLE or PendingIntent.FLAG_UPDATE_CURRENT)
```

The types of the files that open the app are [`fileType` contributions](../reference/plugin-json.md#types-of-the-core) too, which the Android backend turns into intent filters of the `content` scheme and their MIME types on the same activity. The link activity opens each file while the grant of the system lasts and the app copies it into its cache, so the app hears it as `fileOpened` with the path of the copy, as every other platform hands its files over, and the plugin reads no URI of a provider.

### Android background tasks

A plugin that schedules work of the system, such as a periodic work of WorkManager, depends on WorkManager in the module of its plugin and enqueues its work itself. Its `Worker` starts a [background task](../core/lifecycle.md#background-tasks) of the engine in `doWork`, which loads the native library and starts the app without an activity when none runs, waits for the finish and returns the result, and expires the task in `onStopped`. A `Worker` that WorkManager runs gets about ten minutes, and the seconds that the plugin names end the task as a failure before that.

```kotlin
// plugins/news-refresh/android/src/main/kotlin/NewsRefreshWorker.kt
class NewsRefreshWorker(context: Context, parameters: WorkerParameters) : Worker(context, parameters) {
    private val finished = CompletableFuture<Boolean>()
    private var running: HaylenBackgroundTask? = null

    override fun doWork(): Result {
        running = NewsRefreshPlugin.context.startBackgroundTask("newsRefresh", 540.0) { succeeded -> finished.complete(succeeded) }
        return if (finished.get()) Result.success() else Result.retry()
    }

    // The system took the time back, so the task expires and the work tries again later.
    override fun onStopped() {
        running?.expire()
        finished.complete(false)
    }
}
```

### Android overlays

The function `context.overlay().add(view, placement)` places a native view over the app, such as a banner, and returns a `HaylenOverlay.Item`:

| Member | Meaning |
| --- | --- |
| `update(placement)` | Places the view again with another placement. |
| `setVisible(visible)` | Shows or hides the view. The view reserves its edge only while it shows. |
| `bounds()` | The frame of the view in the pixels of the activity window, or `null` while it does not show. |
| `remove()` | Takes the view off the app and gives its edge back, so the plugin may place the view again. A removed item ignores later updates. |

A `HaylenPlacement` has the fields of the placements of the [web overlay](#web-overlays), in dp:

| Field | Default | Meaning |
| --- | --- | --- |
| `anchor` | `HaylenPlacement.Anchor.BOTTOM` | Where the view sits: `TOP`, `BOTTOM`, `LEFT`, `RIGHT`, `TOP_LEFT`, `TOP_RIGHT`, `BOTTOM_LEFT`, `BOTTOM_RIGHT` or `CENTER`. The view is centered along every axis that its anchor leaves free. |
| `margin` | `0` | The distance from the edges that the anchor names. |
| `insideSafeArea` | `true` | Whether the view stays inside the safe area of the device, the one that the app sees without reservations, clear of cutouts and of the system bars that stay on screen. |
| `reserve` | `false` | Whether the view reserves the edge that its anchor names, from the edge of the window to its far side, while it shows. A centered view reserves nothing. |
| `width`, `height` | `HaylenPlacement.MEASURED` | The size of the view. `MEASURED` keeps the size of the layout parameters that the view had when it was added, or its measured size when it had none. |

The overlay adds each view to the layout of the surface of the app, above the surface. So the view draws, takes the touches inside its frame and may take the focus and the keyboard, such as the fields of a form or a web view. Every other touch reaches the app, and several fingers split between the views and the app. The overlay places its views again when the safe area, the orientation, the density or the size of the window changes, such as in multi-window mode. The views leave with the activity, so a plugin places them again for a new activity, such as from `onActivityCreated` or when the app asks for them again.

Keys go to the view that has the focus first, and the keys that it leaves reach the app. The directional pad never moves the focus to a view of the overlay, and the sticks of controllers reach the app wherever the focus is. So a view that the remote of a TV must drive opens in a dialog or an activity of its own. The overlay works on the main thread, and `add` throws an `IllegalStateException` on other threads and while no activity exists.

```java
// Shows a banner at the bottom of the safe area, which the UI of the app anchored to the safe area moves above.
HaylenPlacement placement = new HaylenPlacement(HaylenPlacement.Anchor.BOTTOM);
placement.reserve = true;
placement.width = 320;
placement.height = 50;
HaylenOverlay.Item banner = context.overlay().add(bannerView, placement);

// Later, the banner moves to the top, and finally goes away.
banner.update(new HaylenPlacement(HaylenPlacement.Anchor.TOP));
banner.remove();
```

### Android native views

The function `context.views().add(name, factory)` adds the view `name` that the `nativeView` nodes of the GUIs show, as the [native views guide](../ui/native-views.md) describes, and returns a `HaylenConnection` whose `disconnect()` removes it, which a later factory of the name replaces too. For every node that names the plugin and `name`, the runtime calls the `HaylenView.Factory` on the main thread with a `HaylenViewRequest`, and the factory returns a `HaylenView`, or `null` after it failed the request with the reason. The request works from any thread and has these members:

| Member | Meaning |
| --- | --- |
| `id()` | The number of the view, which the calls of the bridge name it by in `view`. |
| `params()` | The parameters of the node as a `JSONObject`. |
| `mode()` | How the GUI shows the view: `layered`, `texture` or `stream`. |
| `interaction()` | Who takes the pointer over the view: `cooperative`, `nativeFirst` or `none`. |
| `focusable()` | Whether the view takes the focus of the keyboard. |
| `context()` | The activity that shows the node, which the view takes as its context. |
| `emit(event, data)` | Sends the event of the plugin with the JSON of the data, a value of `org.json` or `null`, which the app hears on the node. |
| `setPreferredSize(width, height)` | Tells the size in pixels of the screen that the content prefers, which a node that fits its content takes. |
| `showStream(name)` | In the `stream` mode, names the video stream of the plugin that `openVideoStream` opened, whose frames the node draws, and shows the view. |
| `fail(message)` | Fails the view with the sentence that says why, so the node shows its placeholder. |

Every method of `HaylenView` has a default, and the runtime calls them on the main thread:

| Method | Meaning |
| --- | --- |
| `view()` | The `View` of the `layered` and the `texture` modes, which the runtime sizes to the node and places, clips, rounds, fades and transforms with it, or draws into the picture of the node. |
| `setParams(params)` | Takes the parameters that the node holds now, every time the app changes them. A view without it fails then, and a `HaylenFailure` fails the view with its code and its sentence. |
| `focus(entry)` | Takes the focus of the keyboard at the first control of the view for `first` or at its last control for `last`, and returns whether it did. Without it, the runtime gives the focus to the first or the last view inside the view that takes it. |
| `setVisible(visible)` | Hears that the view hides or shows again, such as when its node scrolls out of sight. |
| `pointer(event)`, `key(event)`, `text(text)` | In the `stream` mode, take the input that the node takes over the picture of the view, with positions in framebuffer pixels from the top left of the view. |
| `release()` | Ends the view, once its node left the GUI. |

```kotlin
// Shows a web page in every node that names the view "page" of the plugin.
context.views().add("page") { request -> PageView(request) }

class PageView(private val request: HaylenViewRequest) : HaylenView {
    private val web = WebView(request.context())

    init {
        load(request.params().optString("url", "about:blank"))
    }

    override fun view(): View = web

    override fun setParams(params: JSONObject) {
        load(params.optString("url", "about:blank"))
    }

    override fun release() {
        web.destroy()
    }

    private fun load(url: String) {
        web.loadUrl(url)
        request.emit("loaded", JSONObject().put("url", url))
    }
}
```

The keys that the person types while a control of a view holds the focus stay with the view, so the app does not hear them. The pointer over a part of a view that content of the GUI covers goes to the GUI.

### Threads

Handlers run on the main thread, where they may touch the activity and views. A handler added with `HaylenHandlerOptions.BACKGROUND` runs on one background thread that every such handler shares, in the order the calls arrive. That suits work that does not touch the UI, such as disk, database or network access through blocking APIs. A handler that starts its own asynchronous work answers from any thread, and `onCancel` listeners always run on the main thread. The parameters of a call are parsed on the thread of its handler, so the frame thread of the app only hands the call over. The events of the activity, the listeners of the [events of the engine](#events-of-the-engine) and the overlay use the main thread, and `context.runOnMainThread` brings a callback of an SDK there.

### R8

The consumer rules of the engine library keep every class that extends `HaylenPlugin`, with its constructor. So the class names of the manifest survive minified release builds, and a plugin needs no rule for its own class. A plugin keeps what its own code or its SDKs reach by reflection in the `consumer-rules.pro` of its module, which its `build.gradle.kts` names with `consumerProguardFiles`. It never adds global options there, since they would change the build of the whole app.

## The web part

### Web modules

The web module of a plugin exports the class of the plugin with `export default class`, so the module keeps its functions and its state in the class and nothing else at its top level. The page side of the runtime makes one instance of the class with no arguments and calls its `start(context)` before the app starts, and awaits its promise. The context is a `HaylenPluginContext`, which `Module.haylen.createPluginContext(id, parameters, userActivation)` of the runtime makes once per plugin. The class may also have a method `stop(context)`, which the page calls once, the last plugin first, when an editor disposes of the runtime with `Module.haylen.editor.request("dispose")` or terminates its worker, and when the browser unloads the page for good, on a `pagehide` whose `persisted` is `false`. A plugin that holds a camera, a microphone, a socket or a worker lets it go there. The page begins every `stop` at once, since an unloading page runs no later turn, and a dispose waits for the promises that they return before it closes the audio contexts. A `stop` that throws is logged and keeps no other plugin from stopping. After its `stop`, the context lets go of what the plugin still holds: its handlers, screens, listeners, native views, overlay elements and covers, and whatever the plugin adds later, such as at the end of a download, ends at once.

| Member | Meaning |
| --- | --- |
| `context.id` | The id of the plugin. |
| `context.parameters` | The parameter values of `haylen.json`, with the defaults of `plugin.json` applied. |
| `context.addHandler(method, handler)` | Answers `<id>.<method>` with `handler(params, call)`, which returns the result or a promise of it, as the [platform bridge guide](platform-bridge.md#web) describes, and returns a connection whose `disconnect()` removes the handler, which a later handler of the method replaces too. |
| `context.addScreen(name, open)` | Opens the screen `<id>.<name>` with `open(params, screen)`, in a popup, with a redirect or with UI of the page, as [web screens](#web-screens) describes, and returns a connection whose `disconnect()` removes the screen. |
| `context.restoredScreen` | The screen of the plugin that a redirect left before the page loaded again, with `id`, `name`, `token`, `resolve(value)` and `reject(error)`, or `null`, as [web screens](#web-screens) describes. |
| `context.emit(event, payload, options)` | Sends `<id>.<event>`, retained when `options.retain` is `true` and batched when `options.batched` is `true`, with `ArrayBuffer` and `Uint8Array` values as bytes. |
| `context.openLink(url)` | Hands the app a link that opened the page, like `Module.haylen.openLink` in the [build guide](../tools/build.md), which the app hears as `linkOpened`. |
| `context.VarnDataView` | The class of the data views of Varn, which share memory of the heap with the app, so a plugin makes views with `VarnDataView.allocate` once the runtime started. It is `null` in the Worker mode, where the heap lives in the worker. |
| `context.openVideoStream(name)` | Opens the [video stream](#streams) `name` of the plugin once the runtime is ready, or takes the one that is open, and returns `{push(source, timestamp)}`. Its `push` returns `false` while it drops a frame, before the runtime is ready or while a video has no frame yet. |
| `context.openAudioStream(name, options)` | Opens the [audio stream](#streams) `name` of the plugin, with `options.sampleRate`, `options.channels` and `options.capacity` in frames, once the runtime is ready, or takes the one that is open, and returns `{push(samples)}`. |
| `context.overlay.add(element, placement)` | Places an HTML element over the canvas and returns `{update(placement), setVisible(visible), remove()}`, as [web overlays](#web-overlays) describes. |
| `context.views.add(name, factory)` | Adds the native view `name` of the plugin, which a `nativeView` node of a GUI shows, and returns a connection whose `disconnect()` removes it, as [web native views](#web-native-views) describes. |
| `context.xr.addFeatures(names, {required})` | Adds features of WebXR to every session that the page asks for, and returns a connection whose `disconnect()` takes them out, as the [WebXR guide](../xr/webxr.md) describes. |
| `context.xr.on('frame', listener)` | Calls the listener in every animation frame of a WebXR session, and returns a connection whose `disconnect()` ends it. |
| `context.coverApp()` | Covers the app while native UI shows, and returns a cover whose `release()` ends it. |
| `context.on(event, handler)` | Calls `handler(fields)` with the fields of every [event of the engine](#events-of-the-engine) of the name, such as `appErrorRaised`, and returns a connection whose `disconnect()` ends it. |
| `context.require(needs)` | Throws an error with the code `unsupported` and `data.missing` when the page lacks a secure context, an API or a feature of the permissions policy that `needs` names, as [web requirements](#web-requirements) describes. |
| `context.serviceWorker()` | A promise of the registration of the one service worker of the site once it is active, which fails with the code `unsupported` on a site whose plugins add no script to it or on a page that cannot hold one, as [the site of a plugin](#the-site-of-a-plugin) describes. |

A plugin may add handlers and screens, emit, cover and place elements from `start` already. The runtime keeps the events until the first app starts, up to 32 of each name with the oldest dropped first, and the covers and reservations until the WebAssembly runtime is ready.

```js
// plugins/banner-kit/web/banner-kit.js
export default class BannerKit {
    start(context) {
        this.context = context;
        this.banner = null;
        context.addHandler("showBanner", (params) => this.showBanner(params));
        context.addHandler("hideBanner", () => this.hideBanner());
        context.addHandler("showInterstitial", () => this.showInterstitial());
        context.on("appErrorRaised", (fields) => console.warn("The app failed: " + fields.message));
        context.on("appStopping", () => this.hideBanner());
    }

    showBanner(params) {
        const element = document.createElement("div");
        element.textContent = params.text || "Banner";
        element.style.cssText = "background:#1d3557;color:#fff;font:16px system-ui;display:flex;align-items:center;justify-content:center;";
        element.addEventListener("click", () => this.context.emit("clicked", { at: Date.now() }));
        this.banner = this.context.overlay.add(element, { anchor: "bottom", height: 60, width: 320, reserve: true });
        return { shown: true };
    }

    hideBanner() {
        if (this.banner) {
            this.banner.remove();
            this.banner = null;
        }
        return null;
    }

    async showInterstitial() {
        const cover = this.context.coverApp();
        try {
            await new Promise((resolve) => setTimeout(resolve, 3000));
        } finally {
            cover.release();
        }
        return { completed: true };
    }
}
```

### The site of a plugin

The web part of a plugin has two sides. The web module runs on the page, with the document, the scripts of SDKs and the screens. The [engine part](#engine-parts) links into the runtime of the app and runs with the engine, on the page or in the dedicated worker of the Worker mode. The two sides talk through the bridge, and the page hands frames to the engine through [streams](#streams), which the Worker mode transfers as `VideoFrame` objects. Besides its module, a plugin shapes the site of the app through the contributions of the web backend:

| Contribution | What the site gains |
| --- | --- |
| `web.script` | A classic script of an SDK, from an https address in `src` with the hash of its content in `integrity`, or from the plugin folder in `file`, whose hash the tooling writes. The page loads each address once, in the order the plugins name them, before it starts any plugin, and a script whose content does not match its hash does not run and keeps the app from starting. Two plugins that name one address with different hashes stop the preparation with both names. |
| `web.policy` | The sources that each directive of the Content Security Policy adds in `contentSecurityPolicy`, the origins of each feature of the Permissions-Policy in `permissionsPolicy` and the need of cross-origin isolation in `crossOriginIsolated`. A value that two owners give differently stops the preparation with both names. |
| `web.serviceWorker` | A classic script of the plugin folder in `file`, which the one service worker of the site, `haylen-service-worker.js`, imports, for push messages, clicks on notifications, background sync and caches. |
| `web.editorModule` | An ES module of the plugin folder in `file`, which a web editor starts with a context of the [editor contract](../tools/build.md#extending-the-editor) to add inspectors, property editors, gizmos, panels and commands for the types of the plugin. The site leaves it out, since only an editor runs it, and the preparation stops when the file is missing. |
| `web.manifest` | Keys of the web app manifest of the site, `manifest.webmanifest`, such as `icons`. Installing the page to the home screen needs the manifest, and web push on iPhones and iPads works only for an installed page. |
| `web.wellKnownFile` | JSON files of the folder `.well-known` of the site by their names, such as `apple-app-site-association` for universal links, `assetlinks.json` for Android App Links and the payment method manifests, which associate the domain with the apps of the stores. |

In a release the page reaches every module of the plugin by an [address that changes with its content](../tools/distribution.md#addresses-that-change-with-the-content), whoever imports it. A module that reads another file of its folder by an address of its own, such as `new URL("icon.png", import.meta.url)`, gets it by its plain name, which a browser may hold from an earlier build, so give such a file another name when its content changes.

The page of the site carries the Content Security Policy in a `<meta>` element of its head, and `headers.json` names for the server what only a header applies, such as the Permissions-Policy and the directive `frame-ancestors`, as [the web site](../tools/distribution.md#the-web-site) describes. The policy starts from what the runtime needs, and every source that a plugin adds to a directive joins the sources that the directive already allows, so a plugin widens the policy and never narrows it. The directives that name no kind of file, such as `frame-ancestors` and `sandbox`, start empty and hold exactly what the plugins and the app give them. The `policy` and `manifest` of `platforms.web` in `haylen.json` add to the same values as the app.

Browsers allow some calls, such as fullscreen, a share sheet or a popup, only shortly after the person touched, clicked or pressed a key. The web part of a plugin names those methods in `userActivation`, and a call of one of them after that moment answers the code `denied` with the reason, without running its handler. The runtime makes the call in the frame after the input, so a call that answers a tap stays within the moment. Browsers without the User Activation API run the handler, and their own API refuses a call that comes too late.

```json
{
    "parts": {"web": {"module": "web/pay-kit.js", "userActivation": ["checkout"]}},
    "contributions": [
        {"type": "web.script", "platforms": ["web"], "src": "https://pay.example.com/v3/sdk.js", "integrity": "sha384-oqVuAfXRKap7fdgcCY5uykM6+R9GqQ8K/uxy9rx7HNQlGYl1kPzQho1wx4JwY8wC"},
        {"type": "web.policy", "platforms": ["web"], "values": {"contentSecurityPolicy": {"frame-src": ["https://pay.example.com"]}, "permissionsPolicy": {"payment": ["self", "https://pay.example.com"]}}},
        {"type": "web.serviceWorker", "platforms": ["web"], "file": "web/pay-kit-worker.js"},
        {"type": "web.wellKnownFile", "platforms": ["web"], "values": {"apple-app-site-association": {"webcredentials": {"apps": ["${appleAppId}"]}}}}
    ]
}
```

```js
// plugins/pay-kit/web/pay-kit.js
export default class PayKit {
    start(context) {
        this.context = context;
        context.addHandler("checkout", (params) => this.checkout(params));
        context.addHandler("subscribe", () => this.subscribe());
    }

    // The runtime answers "denied" before this runs once the moment of the input passed.
    checkout(params) {
        return window.PaySdk.open({ amount: params.amount });
    }

    async subscribe() {
        const registration = await this.context.serviceWorker();
        const subscription = await registration.pushManager.subscribe({ userVisibleOnly: true, applicationServerKey: this.context.parameters.pushKey });
        return subscription.toJSON();
    }
}
```

### Web overlays

The overlay is a layer over the canvas that lets the pointer through. So the app keeps its clicks and touches everywhere but on the elements of plugins, which receive their own. Keys belong to the element that has the focus. The app receives the keys of the canvas and the page. An element of a plugin with the focus, such as the button of a modal dialog, receives its own keys with their default actions, like Escape closing the dialog. The focus that moves between the canvas and elements of the page never makes the app inactive, since only the focus of the window of the page does. So an element that should leave the keyboard with the app keeps the focus from moving to it, as a button that calls `preventDefault` on `pointerdown` does.

A placement has these fields:

| Field | Default | Meaning |
| --- | --- | --- |
| `anchor` | `'bottom'` | Where the element sits: `'top'`, `'bottom'`, `'left'`, `'right'`, `'topLeft'`, `'topRight'`, `'bottomLeft'`, `'bottomRight'` or `'center'`. |
| `margin` | `0` | The distance from the anchored edges, in page pixels. |
| `insideSafeArea` | `true` | Whether the element stays inside the safe area of the page, the CSS safe area insets that reach into the canvas. |
| `reserve` | `false` | Whether the element reserves the edge that its anchor names, from the edge of the canvas to its far side, while it is visible. A centered element reserves nothing. |
| `width`, `height` | the size of the element | The size of the element in page pixels. |

The overlay places the element again whenever the canvas, the page or the element changes size, and it reports its reservation in canvas pixels.

### Web native views

The function `context.views.add(name, factory)` adds a view that the `nativeView` nodes of the GUIs show, as the [native views guide](../ui/native-views.md) describes. For every node that names the plugin and `name`, the page calls `factory(request)`, which returns the view, or a promise of it. The request has these members:

| Member | Meaning |
| --- | --- |
| `id` | The number of the view, which the calls of the bridge name it by. |
| `params` | The parameters of the node as an object. |
| `mode` | How the GUI shows the view: `'layered'` or `'stream'`. |
| `interaction` | Who takes the pointer over the view: `'cooperative'`, `'nativeFirst'` or `'none'`. |
| `focusable` | Whether the view takes the focus of the keyboard. |
| `stream` | For the `stream` mode, the video stream whose `push(source, timestamp)` takes the frames of the view, as [streams](#streams) describes, and `null` otherwise. |
| `emit(event, data)` | Sends the event `event` of the plugin with the JSON of `data`, which the app hears on the node. |
| `setPreferredSize(width, height)` | Tells the size that the content prefers in page pixels, which a node that fits its content takes. |
| `fail(message)` | Fails the view with the sentence that says why, so the node shows its placeholder. |

The view is an object with these members, where only `element` is required, and only in the `layered` mode:

| Member | Meaning |
| --- | --- |
| `element` | The HTML element of the view, which the page sizes to the node. |
| `setParams(params)` | Takes the parameters that the node holds now, every time the app changes them. A view without it fails then, and an error that it throws fails the view with its `code` and the reason. |
| `focus(entry)` | Takes the focus of the keyboard at the first control of the view for `'first'` or at its last control for `'last'`. Without it, the page focuses the first or the last element inside `element` that Tab reaches, or `element` itself. |
| `setVisible(visible)` | Hears that the view hides or shows again, such as when its node scrolls out of sight. |
| `pointer(event)`, `key(event)`, `text(text)` | In the `stream` mode, take the input that the node takes over the picture of the view, with positions in framebuffer pixels from the top left of the view. |
| `release()` | Ends the view, once its node left the GUI. |

```js
// plugins/frame-kit/web/frame-kit.js
export default class FrameKit {
    start(context) {
        context.views.add("page", (request) => {
            const frame = document.createElement("iframe");
            frame.src = request.params.url;
            frame.style.border = "0";
            frame.addEventListener("load", () => request.emit("loaded", { url: frame.src }));
            return {
                element: frame,
                setParams: (params) => {
                    frame.src = params.url;
                },
            };
        });
    }
}
```

The keys that the person types while an element of a view holds the focus stay with the view, so the app does not hear them. The pointer over a part of a view that content of the GUI covers goes to the GUI.

An `<iframe>` is a window of its own. When it takes the focus, the browser takes the focus from the window of the page, so the app is [`'inactive'`](../core/lifecycle.md) until the person goes back to the canvas.

## The desktop part

The desktop part of a plugin is its [engine part](#engine-parts). The desktop player and the Windows and Linux apps have no registry of plugin classes in a language of their own, so the engine part answers the plugin there through services of the contract that every platform offers:

- It adds a handler for each method of the plugin to `haylen.platform.BridgeHandlers` under an owner, and answers from any thread with `resolve` of `haylen.platform.NativeReplies`, among them the check and the request of the [permissions](#permissions) that the plugin owns. The `call` of a handler runs on the frame thread with the parameters, the buffers and the views of the call.
- It sends events with `emit` of `haylen.platform.NativeReplies`, retained, batched or kept for the next app while no app runs.
- It hears the errors of the app through the event `AppErrorRaised` of `haylen.core.Events`.
- It feeds the [streams](#streams) of the plugin through `haylen.platform.Streams`, shares memory through `haylen.platform.DataViews` and opens its [screens](#desktop-screens) over the window of the app through `haylen.platform.ScreenOpeners`.
- It makes the [native views](#desktop-native-views) of the plugin through `haylen.platform.NativeViewMakers`.

The engine part runs on every platform, so it adds its handlers only where `getPlugins` of `haylen.platform.NativeCalls` lists no native part of the plugin in the language of the platform, such as the Swift part of the macOS app. The engine dispatches every call to the handler that `find` of `haylen.platform.BridgeHandlers` returns for its method first and to the native parts of the platform after it, so a plugin that provides or wraps the registry under its own id decides which handler answers a method. The handlers end with the owner, which the engine part ends when the engine stops it, and the next engine after a restart runs a part of its own that adds them again. The threads of the part end in `stop` too, before the services of the engine go. The engine part reads the parameters of the plugin through its Lua API, which passes what it needs in its calls. On Linux the frame thread dispatches the default main context of GLib once per frame without waiting, so an engine part that uses GLib or GTK 3 on the frame thread, such as for a dialog over the window of the app, receives their signals there. On Windows the frame thread is a single-threaded apartment of COM, which the entry of the app joins before anything else runs and keeps until the process ends, and its message loop delivers the calls of the COM objects and the events of the Windows Runtime that the thread makes, so an engine part uses them there without joining an apartment, while a thread of its own joins the apartment that its work needs.

The engine part that `plugin new` writes answers `<id>.echo` this way. Its handler reads and writes its JSON with nlohmann/json, returns every failure of the contract to the engine, which fails the call of the app with it, and lets no exception cross the contract, and `MyPluginContract::text` of `MyPluginContract.hpp` beside it hands a text to the contract:

```cpp
// plugins/my-plugin/engine/MyPluginEngine.cpp
HaylenResult MyPluginEngine::addHandler(HaylenError* error) {
    HaylenCoreLifetimesOptions options{};
    options.header.type = HAYLEN_CORE_LIFETIMES_OPTIONS_TYPE;
    const HaylenResult created = static_cast<const HaylenCoreLifetimesTable*>(lifetimes.table)->create(lifetimes.self, &options, &owner, error);
    if (created != HAYLEN_RESULT_OK) {
        return created;
    }

    HaylenHandle handle = 0;
    const HaylenObject handler{&kHandlerTable, this};
    return static_cast<const HaylenPlatformBridgeHandlersTable*>(handlers.table)->add(handlers.self, MyPluginContract::text("my-plugin.echo"), handler, owner, &handle, error);
}

HaylenResult MyPluginEngine::resolve(std::uint64_t call, bool ok, std::string_view json, HaylenError* error) const {
    HaylenPlatformNativeRepliesReply reply{};
    reply.header.type = HAYLEN_PLATFORM_NATIVE_REPLIES_REPLY_TYPE;
    reply.id = call;
    reply.ok = ok;
    reply.value = MyPluginContract::text(json);
    return static_cast<const HaylenPlatformNativeRepliesTable*>(replies.table)->resolve(replies.self, &reply, error);
}
```

### Desktop native views

The engine part adds a maker of the interface `haylen.platform.NativeViewMaker` for each view of the plugin to `haylen.platform.NativeViewMakers` under an owner, and the Windows and Linux apps and the desktop player ask it for the view of every `nativeView` node that names the plugin and the view, as the [native views guide](../ui/native-views.md#windows-and-linux) describes. Its `make` receives the request of the node, with its number, parameters, mode, interaction, focus and the window of the app in `parent`, and the callback that tells the node what happens to the view, and returns a `haylen.platform.NativeViewContent`:

| Function | Meaning |
| --- | --- |
| `getWindow` | The child window of a view of the `layered` mode, which the plugin made as a child of `parent`, an `HWND` on Windows and the X11 `Window` on Linux, whose display the engine part opens with `XOpenDisplay` or takes from its toolkit, and which the platform places, clips, fades on Windows and stacks with its node, or 0 in the `stream` mode. |
| `getAccessible` | The root of the accessible tree of a view of the `layered` mode on the accessibility bus of Linux, the unique name of its connection and the path of its object joined by a colon, as `atk_plug_get_id` of ATK gives it, which the element of the node embeds as its child, or an empty text for a view without such a tree and on Windows, which reads the tree of the child window itself. |
| `setParams` | Takes the parameters that the node holds now, every time the app changes them. A view without it fails then. |
| `setVisible` | Hears that the view hides or shows again. |
| `pointer`, `key`, `text` | In the `stream` mode, take the input that the node takes over the picture of the view. |
| `focus` | Takes the focus of the keyboard at the first or the last control of the view. |
| `release` | Lets the content go, once its node leaves the GUI. |

A view of the `stream` mode pushes its frames into a video stream of the plugin that `haylen.platform.Streams` opened and reports `ready` with the name of the stream through the callback, which also sends the events of the plugin, the preferred size, a failure and the focus that leaves the view.

## Native views

A plugin brings views of the system, such as a map or a web page, that a GUI shows inside its layout with a `nativeView` node, as the [native views guide](../ui/native-views.md) explains. The node names the plugin and the view, and the platform makes the view through the service `haylen.platform.NativeViews`. The calls of the app reach the native part of the plugin as the bridge methods `<id>.<method>` with the number of the view in `view`, so one handler serves every view of the plugin. A view of the `texture` or the `stream` mode draws as a picture: its native part pushes the frames of the view into a video stream of the plugin, which it names when the view is ready, and takes the pointers, keys and text that the node hands it.

```lua
local ui = require('haylen.ui')

local page
page = ui.mount(ui.nativeView{id = 'map', plugin = 'maps', view = 'map', width = 360, height = 320,
    -- The view takes calls once it is ready.
    onReady = function() page:node('map'):callAsync('setZoom', {zoom = 14}) end,
    ui.label{text = 'Loading'},
})
```

## Engine parts

A plugin may also bring a plugin of the engine, a plugin of the [plugin contract](../core/plugins.md) with its entry `haylen_plugin_<id>` of C linkage, which adds or replaces services, hooks stages of the frame and registers types like any plugin of the engine. It is the [`engine` part](../reference/plugin-json.md#parts) of its `plugin.json`, `{"cmake": "engine", "entry": "haylen_plugin_<id>"}`, a CMake project in the folder `engine/` of the plugin. Every engine of the app adds it after the built-ins, so the `engine` section of `haylen.json` removes it or chooses its services like any plugin. A part that also names a `processEntry`, `haylen_plugin_<id>_process`, brings a plugin of the process scope from the same library, which starts once in the kernel of the process, before the platform starts, so it provides, wraps or takes the services of the platform and the executor of the jobs, as [the scopes of plugins](../core/plugins.md#scopes) describe, and a part may name the `processEntry` alone. Every app links it in statically through the `core::AppPlugins` that the `HaylenAppPlugins.cpp` of its generated project defines, and the desktop player and `haylen-headless` load it as a shared library from the list that `--plugins` names, which [`haylen app run`](../reference/commands.md#app-run) writes, as [the plugins of the app](../core/plugins.md#plugins-of-the-app) describe. The entry carries `HAYLEN_PLUGIN_EXPORT` of the contract, so the shared library exports it whichever symbols its build hides.

```c
// plugins/my-plugin/engine/MyPluginEngine.c
#include "haylen/contract/c/HaylenContractVersion.h"

HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_my_plugin(const HaylenKernel* kernel, HaylenPluginDefinition* definition) {
    memset(definition, 0, sizeof *definition);
    definition->contractVersion = HAYLEN_CONTRACT_VERSION;
    definition->scope = HAYLEN_PLUGIN_SCOPE_ENGINE;
    definition->id = myPluginText("my-plugin");
    definition->name = myPluginText("My plugin");
    definition->version = myPluginText("1.0.0");
    return HAYLEN_RESULT_OK;
}
```

A part that keeps state makes a new object in its entry, hands it in `self` and frees it in `release`, since the engines of an app and of an [embedded app](embedded-apps.md) may hold the part at the same time, as [the object of a definition](../core/plugins.md#the-object-of-a-definition) describes. The part above keeps none, so it leaves both null.

The engine part that `plugin new` writes is the class `<Name>Engine` in the C++ namespace of the plugin, the id with underscores and the ending `_plugin`, such as `camera_scanner_plugin`, so no id gives a keyword of C++ or a name of the C library. It requires the services `haylen.core.Log`, `haylen.core.Lifetimes`, `haylen.platform.BridgeHandlers` and `haylen.platform.NativeReplies`, and `haylen.platform.NativeCalls` as an optional one, answers `<id>.echo` as the [desktop part](#the-desktop-part) where no native part in the language of the platform runs, and hooks the stage `haylen.stage.update`, where it writes a line to the log once the first frame of each engine updated, so a new plugin shows its engine part working from its first run.

An SDK that answers on the main dispatch queue of a Mac, as many frameworks of Apple and SDKs of stores do, gets its answers in every program. An app with a window takes them with the events of the window, and the headless player and the dedicated server run what the main queue and the main run loop hold before each frame, so the part needs no loop of its own.

### The parameters of an engine part

An engine part reads the values of the parameters of its plugin through `get` of `haylen.core.PluginParameters`, which the kernel provides from the start of the process, so a part of the process scope reads them in its start before any package opens, as a part of the engine scope does. The answer is a map of each name to its value, the value of `haylen.json` or the `default` of `plugin.json`, with the parameters that apply to the platform of the build, and an empty map for a plugin without parameters. A plugin that the app does not list fails with `notFound`. The values travel with the entry of the part, in the `HaylenAppPlugins.cpp` of the generated project of every backend and in the list of `--plugins` of the desktop player and `haylen-headless`, so they never come from the package, which a protected release keeps encrypted.

The example reads the parameter `speed`, which has a default, so the map always holds it.

```cpp
// plugins/my-plugin/engine/MyPluginEngine.cpp
HaylenResult MyPluginEngine::start(void* self, const HaylenKernel* kernel, HaylenError* error) {
    // clang-format off
    return haylen::core::ContractGuard::run(error, [self] {
        auto* engine = static_cast<MyPluginEngine*>(self);
        const haylen::core::Variant values = haylen::core::PluginParametersClient(engine->parameters).get("my-plugin");
        engine->speed = values.find("speed")->getNumber();
    });
    // clang-format on
}
```

A [secret parameter](../reference/plugin-json.md#parameters) whose `engine` is `true` reaches the engine part too, with the value that the environment variable has when the app builds, the one of its default or the one that the app names, such as `"$ENV{MY_GAME_MAPS_KEY}"`, such as the key of a client of a service that the part calls. Its value is compiled into the program of the app and written into the list of the desktop player in the build folder of the app, and it never reaches the package, the `haylen-plugins.json` of a product, `haylen project inspect` or the Lua API of the plugin. A required one that the environment lacks stops the build that writes the program or the list with the name of the variable, and an app with such a parameter prepares its project in every build, since the record of a preparation holds nothing of a secret. Whoever holds the binary of an app can read what it holds, so only a key that every client of the service holds belongs there, never a key of a server.

### Engine parts of 3D and XR

An engine part reaches 3D and XR through the same registries that the parts of the engine use, so a plugin adds a look, a solver or a headset without a change to the engine. Each registry takes an entry under an owner, and the entry leaves when the owner ends.

| What the plugin adds | Service of the contract | Guide |
| --- | --- | --- |
| Materials, parameters of the scene, passes, tone mappings and antialiasings | `haylen.graphics3d.Materials3D`, `Parameters3D`, `Passes3D`, `ToneMappings3D` and `Antialiasings3D` | [Rendering of 3D](../3d/rendering.md#plugins-of-any-language) |
| Effects of the screen, such as an ambient occlusion | `haylen.graphics3d.ViewEffects3D` | [Post-processing](../3d/post-processing.md#effects-of-plugins-of-any-language) |
| Effects of the camera | `haylen.graphics3d.PostEffects3D` | [Post-processing](../3d/post-processing.md#effects-of-plugins) |
| Places of its instances, which the gizmo of the inspector moves | `haylen.graphics3d.PickSources3D` | [Gizmos](../3d/gizmos.md#places-that-a-script-or-a-plugin-keeps) |
| Camera controls | `haylen.graphics3d.CameraControls3D` | [Cameras](../3d/cameras.md#controls-of-plugins) |
| Operations of the behavior graphs of glTF files | `haylen.graphics3d.BehaviorOperations3D` | [Behaviors](../3d/behaviors.md#plugins-of-any-language) |
| A physics engine, or hooks and queries of the worlds of 3D physics | `haylen.physics3d.Backends3D` and `Worlds3D` | [3D physics](../3d/physics.md#backends-of-the-plugin-contract) |
| A path finder and its meshes, or the paths and the agents of the app | `haylen.navigation3d.Backends3D`, `NavMeshes3D` and `Agents3D` | [3D navigation](../3d/navigation.md) |
| Spatial structures | `haylen.spatial3d.Indexes3D` | [3D spatial structures](../3d/spatial.md#indexes-from-plugins) |
| Booleans that join, cut and intersect meshes | `haylen.procedural3d.Booleans3D` | [Procedural generation 3D](../3d/procedural.md#booleans-from-plugins) |
| A headset, the augmented reality of a phone or a feature of every session | `haylen.xr.Runtimes` and `Extensions` | [XR in plugins](../xr/plugins.md) |

The native part of the same plugin brings what the system needs, such as the frameworks, the permission of the camera or the entries of the manifest, through its [contributions](../reference/plugin-json.md).

### Native handles and the main thread

The engine part reaches the window of the app as its system knows it through `haylen.platform.NativeHandles`, such as to open a child dialog, a tray icon or a menu of the Dock. Its `get` answers on the frame thread with the system of the window and the handles that the system has, and with `none` while the app has no window:

| System | Handles |
| --- | --- |
| `appKit` | The `NSWindow` in `window` and its content view in `view`. |
| `uiKit` | The `UIWindow` in `window`, the view of its root view controller in `view`, that controller in `viewController` and the `UIWindowScene` in `scene`. |
| `android` | The `ANativeWindow` in `window`, the `jobject` of the activity in `activity` and the `JavaVM` in `javaVm`. |
| `win32` | The `HWND` in `window`. |
| `x11` | The id of the X11 `Window` in `window` and the `Display` in `display`. |
| `wayland` | The `wl_surface` in `window` and the `wl_display` in `display`. |
| `web` | The CSS selector of the canvas in `canvas`. |

A handle belongs to the main thread of its system, where AppKit, UIKit and the views of Android take their calls. The field `frameOnMain` tells whether the frame thread is that thread, which it is on the desktops and Apple platforms and is not on Android and in the Worker mode of the web. The engine part runs its work on the main thread with `run` of `haylen.platform.MainThread`, whose callback runs there later than the call, in the order of the calls, unless its owner ended first, and is released on the frame thread. A failure of the work reaches the frame thread as an error of the engine. The Worker mode of the web has no main thread that a plugin reaches, so it has no `haylen.platform.MainThread`.

```cpp
// plugins/my-plugin/engine/MyPluginEngine.cpp
void MyPluginEngine::showMenu() {
    HaylenPlatformNativeHandlesHandles handles{};
    handles.header.type = HAYLEN_PLATFORM_NATIVE_HANDLES_HANDLES_TYPE;
    static_cast<const HaylenPlatformNativeHandlesTable*>(nativeHandles.table)->get(nativeHandles.self, &handles);
    if (handles.system != HAYLEN_PLATFORM_NATIVE_HANDLES_SYSTEM_ANDROID) {
        return;
    }

    HaylenPlatformMainThreadOptions options{};
    options.header.type = HAYLEN_PLATFORM_MAIN_THREAD_OPTIONS_TYPE;
    options.owner = owner;
    const HaylenCallback work{.invoke = &MyPluginEngine::openMenu, .user = this, .release = nullptr};
    static_cast<const HaylenPlatformMainThreadTable*>(mainThread.table)->run(mainThread.self, work, &options, nullptr);
}

// Runs on the main thread of Android, where the activity takes the calls of its views.
HaylenResult MyPluginEngine::openMenu(void* user, const HaylenStruct* arguments, HaylenError* error) {
    const auto* run = reinterpret_cast<const HaylenPlatformMainThreadRun*>(arguments);
    return static_cast<MyPluginEngine*>(user)->showPopup(run->frameThread, error);
}
```

On Windows the engine part sees the messages of the window of the app through `haylen.platform.WindowsMessages`, such as the messages of a tray icon or of a device that arrives. It adds a `haylen.platform.WindowsMessageHook` with its owner, whose `message` runs on the frame thread for every message that the queue of the window delivers, with the window, the message and its parameters, and returns `true` to keep a message from the app and the hooks after it. A message that Windows sends to the window procedure directly never reaches the queue, so no hook sees it.

### Libraries of Linux

A Linux app builds against [the sysroot of Linux](../tools/build.md#the-sysroot-of-linux), which holds the libraries that every distribution has, such as GLib, D-Bus and X11, and no others, such as ALSA, GTK or WebKitGTK. A program that links a library starts only on a system that holds it, so the engine part of a plugin opens every other library of the system while the app runs, with `haylen::native::SystemLibrary`. The app then builds without the headers of the library and starts on a system that lacks it, where only the calls of the plugin answer `unsupported`.

<!-- example
#include <nlohmann/json.hpp>
void unsupported(std::string_view message, const nlohmann::json& data);
-->
```cpp
#include <haylen/native/posix/SystemLibrary.hpp>

int (*open)(void** device, const char* name, int stream, int mode) = nullptr;
int (*close)(void* device) = nullptr;

haylen::native::SystemLibrary library("libasound.so.2");
library.find(open, "snd_pcm_open");
library.find(close, "snd_pcm_close");
if (!library.isComplete()) {
    return unsupported("This system lacks the library that records sound.", {{"missing", library.getMissing()}});
}
```

| Member | What it does |
| --- | --- |
| `SystemLibrary(name, others)` | Opens the library `name`, or else the first of `others` that the system holds, such as `libwebkit2gtk-4.0.so.37` for `libwebkit2gtk-4.1.so.0`. |
| `find(function, name)` | Points `function` at the function of this name, of the library or of one that it links, or at nothing. |
| `isComplete()` | Whether the system holds the library and every function that `find` looked for. |
| `getMissing()` | The library by its first name, or the functions that it lacks, for the `missing` of the answer. |
| `getFailure()` | Why each name that did not open failed, in the words of the system, for the log. |

The pointers stay valid until the process ends, since the code of the library stays in it, while the object only holds the library open for `find`. The sysroot holds no header of such a library, so the plugin declares the functions and the types that it calls itself, as the C interface of the library keeps them. The class belongs to the POSIX systems, so only the sources of Linux include it.

The plugin names the library in a [`systemLibrary`](../reference/plugin-json.md#libraries-of-linux) of its `plugin.json`, so the `.deb` of the app asks the system for its package.

### Files that a plugin shares with the app

A plugin whose native part runs outside the app, such as a widget, an extension of the share sheet or a service of Android, reads and writes the files of an app group, the folder that the app reaches with [`storage.shared`](../lua-api/storage.md#storagesharedgroup). The app lists the group in `storage.appGroups` of `haylen.json`. On Apple platforms the app extension of the plugin lists the same group in `com.apple.security.application-groups` of its own entitlements and reads the folder with `containerURLForSecurityApplicationGroupIdentifier`, followed by `Library/Caches` on tvOS, where an Apple TV lets nobody write into the rest of it, and on Android the component reads the folder of `Context.getDir("groups")` with the group as a folder in it. An engine part asks `haylen.storage.SharedContainer` for the folder of a group, which answers it on every platform, as the [storage guide](../core/storage.md#app-groups) lists, once `getAccess` of the same service answered `granted`. The widget of [Native Demo](../../samples/tests/plugins/native-demo/README.md#widget) shows a whole extension of this kind, with its contribution `apple.appExtension` and its sources.

```swift
import Foundation

final class NotesWidgetReader {
    static func title() -> String? {
        guard let folder = FileManager.default.containerURL(forSecurityApplicationGroupIdentifier: "group.com.example.notes") else {
            return nil
        }
        return try? String(contentsOf: folder.appendingPathComponent("widget/title.txt"), encoding: .utf8)
    }
}
```

### Prebuilt engine parts

A closed plugin ships its engine part as binaries instead of its source. The command [`haylen plugin package`](../reference/commands.md#plugin-package) builds the part for each target with the SDK of the engine, checks that every binary keeps its symbols to itself and writes a copy of the plugin whose engine part names the binaries with `prebuilt`. Apps take that copy like any plugin, and a web editor loads its side module of the web in the dynamic runtime of the web SDK. The binaries run only on the version of the plugin contract that built them, so each release of the engine needs binaries packaged with its SDK, as [prebuilt engine parts](../tools/distribution.md#prebuilt-engine-parts) describes.

```sh
haylen plugin package plugins/effects --target ios --target android --target web --output ../effects-release
```

## Publish a plugin

A plugin lives in a git repository, so many apps share it. The repository holds the plugin at its root, or several plugins with one folder each, as the plugins of system capabilities and third-party SDKs of [haylen-org](https://github.com/haylen-org) do, never in the engine repository.

1. **Keep the root files.** The repository keeps the `.gitignore`, `.editorconfig` and `.clang-format` that `plugin new` copies from `templates/plugin`.
2. **Write the README.** The `README.md` documents the complete Lua API with examples, the setup on each platform and every parameter.
3. **Declare what the SDK needs.** The `plugin.json` declares the SDK and what it needs from the project: its Swift package pinned to one exact version and its frameworks, its Gradle dependencies, the usage descriptions, entitlements, manifest entries and privacy declarations. Parameters carry the keys of the app, such as `iosAppId` and `androidAppId`. Every native handler checks its [requirements](#requirements) before it calls the SDK.
4. **Raise the version.** The `version` of `plugin.json` tells apps which release they hold, and `handle.version` and `bridge.plugins()` report it while the app runs.
5. **Name a release.** Apps add the plugin with `haylen plugin add <repository> --ref <tag>`, with `--path <folder>` in a repository of several plugins, or reference the repository at the tag with `--reference`. The command copies the root of the repository at that tag, or the folder of the plugin that `--path` names in a repository of several plugins, without its git history and its build outputs. Running it again with a new tag replaces the copy and keeps the values that the app gives. An app that references the repository moves to a new tag by changing `ref` in `haylen.json` and running `haylen plugin update <id>`.

```sh
haylen plugin add https://example.com/plugins/store.git --ref 2.1.0 ~/apps/my-game
haylen plugin add https://example.com/plugins.git --ref main --path store ~/apps/my-game
```

## Demo plugin

The test project, [`samples/tests`](../../samples/tests), carries the plugin [`native-demo`](../../samples/tests/plugins/native-demo). It uses every capability of this guide with the APIs of each platform alone. Those are UIKit, AppKit and SwiftUI on Apple platforms, and the views, dialogs and intents of Android. They are the DOM on the web, and the threads and the windows of the system in C++ on the desktops. It is the reference for writing a plugin. Each of its parts is a small, complete example of the platform side of one capability, and its [README](../../samples/tests/plugins/native-demo/README.md) documents its Lua API the way every plugin documents its own.

It also simulates the SDKs that real plugins bring, with the same APIs alone: a camera, a microphone, the location, a map, the share sheet, a store, ads and a sign-in. So it shows the shape that a plugin of a real SDK takes. The tests of the Plugins category of the project use it, and `PLG-022` measures the bridge with it. The [README of the project](../../samples/tests/README.md) lists the tests and explains how to run them on each platform.

### Its files

| File | What it shows |
| --- | --- |
| [`plugin.json`](../../samples/tests/plugins/native-demo/plugin.json) | Every platform, the parameters with their defaults, and the frameworks of the Apple part, such as `UserNotifications.framework` and `AVFoundation.framework`. It declares `${urlScheme}` in a `urlScheme` contribution, and puts `${cameraUsage}`, `${microphoneUsage}` and `${locationUsage}` in the usage descriptions of the Apple platforms. It puts `${macDevices}` in the entitlements of the hardened runtime, which only the macOS app receives, since the parameter has a value on macOS alone. Its `engine` part is the plugin of the engine contract in `engine/`, its `apple.appExtension` contribution brings the widget of `widget/`, and its `fileType` contribution declares the notes that open the app. |
| [`source/init.lua`](../../samples/tests/plugins/native-demo/source/init.lua) | The Lua API on the plugin handle and the `start` call that asks the native part for the error of the app before. |
| [`apple/`](../../samples/tests/plugins/native-demo/apple) | `NativeDemoPlugin.swift`, the plugin class and the delegate of the notification center, which also draws its image, asks the system for the camera, the microphone, the location and notifications before it uses them, schedules notifications and checks its requirements. `NativeDemoScene.swift` draws the picture of the plugin with CoreGraphics, an island with a palm under the sun in a sea with waves, for the image and the video. `NativeDemoBanner.swift`, `NativeDemoScreen.swift`, `NativeDemoPicker.swift` and `NativeDemoConfirm.swift` serve both UIKit and AppKit. `NativeDemoConfirmView.swift` is the SwiftUI screen. `NativeDemoVideo.swift` and `NativeDemoTone.swift` feed the streams from dispatch queues. The simulations of SDKs are `NativeDemoCamera.swift` and `NativeDemoMicrophone.swift`, for the camera and the microphone, `NativeDemoDevice.swift`, for the location, the map, sharing and other apps, with `NativeDemoSharing.swift` for the share picker of macOS, `NativeDemoStore.swift`, for the store, the ads and the sign-in, and `NativeDemoSheet.swift`, the alert and the sheet of their screens. |
| [`android/`](../../samples/tests/plugins/native-demo/android) | The library module with its manifest and its dependencies on `dev.haylen:haylen-plugin-api` and `dev.haylen:haylen-links`. `NativeDemoPlugin.kt` is the plugin class, which also draws its image and schedules notifications, and `NativeDemoAccess.kt` asks Android for the camera, the microphone, the location and notifications through screens of the plugin. `NativeDemoScene.kt` draws the same picture with a `Canvas`. `NativeDemoBanner.kt`, `NativeDemoScreen.kt`, `NativeDemoConfirm.kt` and `NativeDemoConfirmActivity.kt` hold the views, the contract and the AndroidX activity of the confirm screen. `NativeDemoNotifier.kt` posts the notifications. `NativeDemoVideo.kt` and `NativeDemoTone.kt` feed the streams from threads of their own. The simulations of SDKs are `NativeDemoDevice.kt`, for the camera, the microphone, the location, sharing and other apps, `NativeDemoMap.kt`, the drawn map, and `NativeDemoStore.kt`, for the store, the ads and the sign-in. |
| [`web/`](../../samples/tests/plugins/native-demo/web) | `native-demo.js`, the web module, `simulations.js`, the simulations of SDKs, `demo-shared.js`, what both share, and `screen.html`, the confirm page of its popup and redirect screens. |
| [`engine/`](../../samples/tests/plugins/native-demo/engine) | `CMakeLists.txt` and the class `NativeDemoEngine`, the engine part with its entry `haylen_plugin_native_demo`, which registers the type `native-demo.Engine` as the engine starts it, with `NativeDemoServices`, the services of the contract that it reaches, and `NativeDemoDesktop`, its desktop half, which answers the methods and screens of the plugin on macOS, Windows and Linux where no native part in the language of the platform does, with the picture of `NativeDemoPicture`, the PNG encoder of `NativeDemoPng` and the threads that feed its streams. `NativeDemoScreen.cpp` and `NativeDemoScreen.mm` hold the windows of its screens, `NativeDemoStore` holds the store and the account, `NativeDemoMemory` joins what outlives an engine, `NativeDemoViews` makes the native views, the `Loopback` and `Memory` classes add a transport and a matchmaker to the network, the `Ar` classes add a runtime of augmented reality, and `unavailable/` holds the half of the other systems, which adds nothing. |
| [`engine/NativeDemoProcess.cpp`](../../samples/tests/plugins/native-demo/engine/NativeDemoProcess.cpp) | The process part, the plugin of the process scope that the `processEntry` `haylen_plugin_native_demo_process` of the `engine` part names in the library of the engine part. It starts once with the process and provides the service `native-demo.Engines`, which counts the engines that start in the process and keeps the fake store, the screen that shows and the last error for the next app. The engine part reports the number of its engine in the answer of `engineInfo`, which `PLG-035` shows. |
| [`tests/`](../../samples/tests/plugins/native-demo/tests) | The tests of the process part, which [`haylen plugin test`](../reference/commands.md#plugin-test) builds against the desktop SDK of this machine and runs with the harness of the test kit. |
| [`web/native-demo-editor.js`](../../samples/tests/plugins/native-demo/web/native-demo-editor.js) | The editor module of the `web.editorModule` contribution, which a web editor starts and the site of an app leaves out. It adds an inspector of the type `native-demo.Engine`, a panel of the tides of the content of the plugin and a command, as [extending the editor](../tools/build.md#extending-the-editor) describes. |
| [`tooling/`](../../samples/tests/plugins/native-demo/tooling) | The tool extension `nativeDemo` of the `toolExtension` contribution, a Python package with its lock, whose command `nativeDemoTides`, which `haylen plugin run` starts, logs the tides of the content of the plugin and answers the highest one, as [tool extensions](../tools/extensions.md) describe. |

### Its Lua API

The file `source/init.lua` wraps every method and event of the plugin in a function of its own, so apps never write method names. It reads `handle.native` to tell whether the native part runs. Apple platforms, Android and the web load their native parts before any Lua runs. The desktop player and the Windows and Linux apps run the desktop half of its engine part, which adds its handlers as the engine starts it wherever no native part in the language of the platform answers the plugin, while the macOS app built from the Apple template runs the Swift part instead.

The module then sends `start`, and every native part answers it by sending the error that stopped the app before it in the process, if any, as the retained event `lastError`. The native parts end [what an app opened](#what-an-app-opened), such as the ticks, the streams and the banner, when that app stops.

### Calls

| Capability | Apple, Swift | Android, Kotlin | Web | Desktops, C++ |
| --- | --- | --- | --- | --- |
| An answer on the main thread, `echo` | `context.addHandler` with a handler of the Objective-C API, which takes any JSON value. | `context.addHandler`, whose handlers run on the main thread. | `context.addHandler`. | A handler of `haylen.platform.BridgeHandlers` in the engine part, whose `call` runs on the frame thread. |
| Work off the main thread, `compute` | `context.addHandler` with `Decodable` parameters and an `Encodable` result, awaiting a global dispatch queue. | `context.addHandler` with `HaylenHandlerOptions.BACKGROUND`. | An async handler that yields to the page between slices. | A thread of the engine part that calls `resolve` of `haylen.platform.NativeReplies`. |
| A typed failure, `fail` | A thrown `HaylenFailure` with a code and data. | `reply.failure(message, code, data)`, or a thrown `HaylenFailure`. | A thrown error with `code` and `data`. | `resolve` with `ok` 0 and an object with `message`, `code` and `data`. |
| Cancellation, `wait` | The task of the call is cancelled, which ends `Task.sleep`. | `reply.onCancel`. | The `abort` event of the `signal` of the call. | The `cancel` of the handler. |
| An unsupported call | `HaylenFailure` with the code `unsupported`, for `pickFile`, the camera and `notify` on tvOS. | A thrown `HaylenFailure` with the code `unsupported`, for the camera of a device without one. | | `resolve` with the code `unsupported`, for the banner, the covering screen, the picker and the parameters. |
| Bytes both ways, `echoBytes` | `addHandler` with a handler of the Objective-C API, whose parameters hold `Data` and whose answer returns it. | A `ByteArray` in the parameters, returned in a `JSONObject`. | A `Uint8Array` in the parameters, returned as it is. | The `HaylenBytes` of the call, handed back to `resolve`. |
| An image as bytes, `generatedImage` | The picture drawn in a `CGContext`, and `CGImageDestination` of ImageIO, which writes a PNG. | The picture drawn in a `Bitmap` with a `Canvas`, and `Bitmap.compress`, on the background thread. | The picture drawn in a `<canvas>`, and `toBlob`. | The picture drawn in memory, and a PNG encoder of the engine part with stored deflate blocks. |

### Events

The event `burst` shows [batched events](platform-bridge.md#batched-events). The call `burst(count, ticks)` sends `count` events 30 times per second for `ticks` ticks, each marked batched, and then `burstDone`. So the Lua listener receives one list of the events of each frame. The events come from a `Timer` on Apple platforms, the main `Handler` on Android, `setInterval` on the web and a thread of the engine part on the desktops.

The event `tick` comes from a `Timer` on the main run loop on Apple platforms, a `Runnable` posted to the main `Handler` on Android, `setInterval` on the web and a thread of the engine part on the desktops. Each part sends it with `context.emit`, `emit` of `haylen.platform.NativeReplies` or their equivalent, from its thread. The event `loaded` goes out retained from `start(with:)`, `start(context)` on Android and the web and the start of the engine part, before any app listens. It waits for the first listener of the process, which the sample connects only when its Events test opens.

### Streams

The method `startVideo` opens the video stream `island`. It draws the picture of the plugin into it 30 times per second, with its waves moving and its sun floating. The method `startTone` opens the audio stream `tone`, and synthesizes a sine wave into it a tenth of a second ahead of the clock.

- The engine part draws BGRA frames of 320 by 180 pixels and 16-bit mono samples at 44100 Hz, on threads of its own. The engine turns the frames into RGBA and resamples the samples to the mixer.
- The Swift part draws the picture with CoreGraphics into `CVPixelBuffer`s of a pool, and pushes them with `push(_:timestamp:)`. It pushes mono floats at 44100 Hz. Each stream has a dispatch queue of its own.
- The web module animates a `<canvas>` that it pushes into `context.openVideoStream('island')`. It pushes `Float32Array` blocks into `context.openAudioStream('tone', {sampleRate = 44100, channels = 1})`, from timers of the page.
- The Kotlin part draws the picture with a `Canvas` into an RGBA `Bitmap`, and pushes it with `push(bitmap, timestamp)`. It pushes mono floats at 44100 Hz with `push(samples, frames)`. Each stream has a `HandlerThread` of its own.

The Lua API returns the streams with `videoStream()` and `audioStream()`. The sample draws the texture of the video, plays the voice of the tone and shows a level meter from `read`.

### Data views

The method `captureFrame` fills a frame of RGBA pixels the way a camera would, in a data view that the native part makes, and answers with it. The method `checksumView` receives a view that the app made, sums its bytes in place and writes `NATIVE` into its first bytes, which the app reads back from its own view. The test `PLG-023` updates a texture with one frame after the other and checks both directions.

- The engine part makes the frame with `allocate` of `haylen.platform.DataViews`, fills it with `write`, answers with the token that `getToken` gives and releases its view after `resolve`. It finds the view of the app among the views of its call by the token of its parameters and reads it with `read`.
- The Swift part makes the frame with `VarnDataView(length:)`, which ARC releases after the reply, and reads the view of the app through its `bytes`.
- The Kotlin part makes the frame with `VarnDataView.allocate`, fills it through its direct `buffer()` and closes it with `use` after the reply. It reads and marks the view of the app through its buffer.
- The web module makes the frame with `context.VarnDataView.allocate`, fills its `bytes()` and returns it, which hands it over to the engine. It reads and marks the `bytes()` of the view of the app.

### Parameters

The native parts read their parameters from the context, `context.parameters` on Apple platforms and the web, and `context.parameters()` on Android, with the defaults of `plugin.json` applied. The function `nativeParametersAsync` answers with them. The Lua API passes what the engine part needs in its calls, such as the interval of `ticks`, and the engine part fails `parameters` with the code `unsupported`.

### Views over the app

The banner is a native view that the overlay of the context places at the top or the bottom of the safe area. It is 360 by 56 points, dp or page pixels, with `reserve` set or not. Apple platforms place it with `context.overlay.add(view, placement:)` and a `HaylenPlacement`. Android places it with `context.overlay().add(view, placement)`, over the surface of the app, and the web with `context.overlay.add(element, placement)`. The method `update`, the visibility and `remove` of the item that comes back move, hide and remove the banner. A native button inside it sends `bannerTapped`. The sample shows that its frame, laid out in the safe area, moves out of the way of a banner that reserves its edge, and that taps outside the banner reach the app.

### Native UI that covers the app

The native screen is a `UIViewController` presented full screen on iOS, iPadOS, Mac Catalyst and tvOS, a sheet of the window on macOS, a full screen `Dialog` on Android and a modal `<dialog>` element on the web. Each part calls `coverApp` right before it shows and releases the cover once it closed, with `defer` in Swift and `finally` in JavaScript, and answers the call after the cover ended. The file picker of Apple platforms covers the app the same way. The document picker of Android is an activity of its own, which pauses the app through its lifecycle.

### Screens

The method `confirm` is the [screen](#plugin-screens) of the plugin. It asks a question with Confirm and Decline, and answers with `{confirmed, via, language}`.

- **Web.** The web opens `web/screen.html` in a popup with `screen.popup`, and that page posts the answer to the app. It adds `redirect`, which leaves the page for the same confirm page and comes back with the answer and the token of the screen in the address. The module reads them through `context.restoredScreen` in `start`.
- **Desktops.** The desktops open a native window over the window of the app from `getWindow`: a sheet on macOS in `NativeDemoScreen.mm`, an owned window on Windows, and a transient X11 window on a connection of its own on Linux, in `NativeDemoScreen.cpp`. Their Close button and close box end the screen as `cancelled`.
- **Apple platforms.** They show a UIKit controller of `NativeDemoConfirm.swift`, presented full screen, whose swipe and Menu button end the screen as `cancelled`, and an AppKit sheet on macOS. They add `swiftUI`, the same question in the SwiftUI view of `NativeDemoConfirmView.swift` through a hosting controller. It presents over the app on iOS, iPadOS and tvOS, and in a window of its own on Mac Catalyst and macOS. Its Close button ends the screen as `cancelled` with `fail`, which closes the window of Mac Catalyst too.
- **Android.** Android registers the screen as the contract of `NativeDemoConfirm.kt`, which starts `NativeDemoConfirmActivity`, an `AppCompatActivity` of its own. Its Back button gives `null`, and so ends the screen as `cancelled`. A cancel of the app finishes the activity. When the process ended while it showed, its end reaches the next app as `screenRestored`.

The Native screen test of the sample opens the screen and shows that the app was covered and drew nothing under it. It tries a second screen, which fails with `busy`, and cancels one from a timer while it shows. It restarts the app under a screen with `haylen.requestRestart()`, so the next app receives `screenRestored` with the state.

### Native results

The method `pickFile` shows the platform side of a result:

- On Android it is `ActivityResultContracts.OpenDocument`, whose launcher the plugin class registers under the key `native-demo.pickFile` in `onActivityCreated`. The launcher answers the call, or logs a pick that ends after the process ended while the picker showed.
- On iOS, iPadOS and Mac Catalyst it is a `UIDocumentPickerViewController` that is its own delegate.
- On macOS it is `NSOpenPanel`.
- On the web it is an `<input type="file">` with its events `change` and `cancel`.

A cancelled picker answers `nil`.

### Permissions and notifications

The plugin asks the system for the camera, the microphone, the location and notifications right before a call needs them, through the API of each platform, as [permissions](#permissions) describes, so `startCamera` and `notify` fail with the code `denied` once the person refused. On Apple platforms the Swift code asks `AVCaptureDevice`, `CLLocationManager` and `UNUserNotificationCenter`, on Android the Lua module first opens a [screen](#android-screens) of the plugin whose contract is `RequestMultiplePermissions`, and on the web the APIs of the browser show their own prompts.

- **Apple platforms.** The camera prompt shows the `NSCameraUsageDescription` that an `apple.infoPlist` contribution of `plugin.json` gives, and the plugin leaves the camera out on tvOS. The call `notify(seconds)` schedules a local notification of the plugin. It shows while the app is in front too, since the plugin class answers `userNotificationCenter(_:willPresent:withCompletionHandler:)` for its own notifications. Its tap reaches `userNotificationCenter(_:didReceive:withCompletionHandler:)` of the plugin class, which makes itself the delegate of the notification center when it loads, while the app launches. That works also when the tap launches the closed app. The plugin sends the tap as `notificationOpened`, retained, so it waits for the listener of the test `PLG-025` of the sample.
- **Android.** The manifest of the module declares `android.permission.CAMERA` and `android.permission.POST_NOTIFICATIONS`. A device without a camera or a microphone, such as a TV, fails `startCamera` with `unsupported` and the reason instead of a prompt. Before Android 13 notifications need no permission, so the plugin checks whether the person left them on. The method `notify` sets an alarm, which starts the process when it was closed. The receiver of the alarm, `NativeDemoNotifier`, posts the notification through `NotificationManagerCompat` on a channel of its own. The tap starts `HaylenLinkActivity`, and the plugin sends `notificationOpened` from `onActivityCreated` or `onNewIntent`.

### Requirements of the demo

The call `requirementCheck` needs something that the plugin leaves out of its contributions on purpose, so it shows the [requirements](#requirements) of the projects.

- **Android.** Its handler calls `context.requirements().require` with the permission `android.permission.READ_CONTACTS`, which the manifest of the module never declares. So the call fails with the code `unsupported`, and `data.missing` holds the permission, with `haylen.json` and the snippet that adds it to `platforms.android.manifest.permissions`.
- **Apple platforms.** The Swift handler calls `try context.require(.usageDescription("NSContactsUsageDescription"))`, which no contribution of `plugin.json` gives. So `data.missing` holds the usage description, with `haylen.json` and the snippet that adds it to the `infoPlist` of the section of the platform.
- **Web.** The module calls `context.require({secureContext: true, api: 'navigator.contacts'})`. The Contact Picker API exists only in browsers of phones, so desktop browsers fail with the API in `data.missing`.

The log tells once what is missing on every platform. An app whose project has the requirement, and a phone browser with the API, get `{met, language}` instead. The Requirements test of the sample shows the failure and every missing requirement with its file and snippet.

### Links and errors of the app

The scheme of `urlScheme` opens the app. On Apple platforms `scene(_:openURLContexts:)` and `application(_:open:)` receive the links, including the one that launched the app. On Android the `urlScheme` contribution of the plugin becomes an intent filter of `HaylenLinkActivity`. There `onActivityCreated` receives the intent that launched the activity, and `onNewIntent` the ones that reach it later. Each part sends `urlOpened` retained, so a link that launched the app waits for the first listener. The web stands in with the hash of the page address. The errors of the app reach the listeners of the event `appErrorRaised`, and the desktop half hears the event `AppErrorRaised` of `haylen.core.Events`. They keep the message until the next app sends `start`.

### Simulations of SDKs

The plugin stands in for the SDKs that real plugins bring, with the APIs of each platform alone. So the test project shows every shape that such a plugin takes, without a third-party library, an account or the network. The [README of the plugin](../../samples/tests/plugins/native-demo/README.md#simulations-of-sdks) documents their Lua API, and the tests `PLG-016` to `PLG-021` use them.

| Simulation | Apple, Swift | Android, Kotlin | Web | Desktops, C++ |
| --- | --- | --- | --- | --- |
| Camera, `startCamera`, `takePhoto` and the video stream `camera` | An `AVCaptureSession`, whose `AVCaptureVideoDataOutput` pushes BGRA pixel buffers of 640 by 480 pixels, with the newest one encoded as a JPEG with ImageIO. tvOS has no camera for apps. | Camera2 with an `ImageReader`, whose YUV images become RGBA pixels pushed into the stream, after the permission `android.permission.CAMERA`. | `getUserMedia`, whose video element the module draws into a canvas that it pushes, and `toBlob` for the JPEG. | `unsupported`, since each desktop system captures video with an API of its own. |
| Microphone, `startMicrophone`, the audio stream `microphone` and `microphoneLevel` | An `AVAudioEngine` tap that pushes floats from the audio thread. The Lua API adds a request with `record` to the [audio session](../lua-api/audio.md#audioaddsessionrequestrequest-options) while it runs, so the session of iOS records. | An `AudioRecord` of floats, read on a thread of its own, after the permission `android.permission.RECORD_AUDIO`. | `getUserMedia`, with an audio worklet that posts its blocks to the module. | `unsupported`. |
| Location, `location` | Core Location, with the permission while the app is in use. | `LocationManagerCompat.getCurrentLocation`, after the permission `android.permission.ACCESS_FINE_LOCATION`. | The Geolocation API. | `unsupported`. |
| Map, `showMap` | An `MKMapView` in the overlay of the context. | `NativeDemoMap`, a view that draws the map, in the overlay. | A canvas that draws the map, in the overlay. | `unsupported`, since the desktops show the views of engine parts only inside the GUIs. |
| Sharing and other apps, `share` and `openApp` | `UIActivityViewController` and `NSSharingServicePicker`, and the links of the settings, the map app and the mail app. | The share chooser and intents. | The Web Share API, and the links of the map app and the mail app. | The shell of the system for the settings, the map app of macOS and the mail app, and `unsupported` for `share`. |
| Store, `products`, the screen `purchase`, `restorePurchases` and `purchaseUpdated` | An alert, or an `NSAlert` sheet, in `NativeDemoSheet.swift`, with the kept purchases in `UserDefaults`. | An `AlertDialog`, with the kept purchases in `SharedPreferences`. | A `<dialog>`, with the kept purchases in the local storage of the page. | The windows of `NativeDemoScreen`, with the kept purchases in memory for the life of the process. |
| Ads, the screens `interstitial` and `rewarded`, and `adRewarded` | The native screen of the plugin in other colors, presented full screen or as a sheet on macOS, and an alert for the reward. | The full screen `Dialog` of the plugin, and an `AlertDialog`. | `<dialog>` elements. | The windows of `NativeDemoScreen`. |
| Sign-in, the screen `signIn`, `currentUser`, `signOut` and `userChanged` | An alert with the fake accounts, with the account in `UserDefaults`. | An `AlertDialog`, with the account in `SharedPreferences`. | A `<dialog>`, with the account in the local storage of the page. | The windows of `NativeDemoScreen`, with the account in memory. |

Every part checks its requirements before it calls the system. That is the usage descriptions that `plugin.json` gives on Apple platforms, the permissions that the manifest of the module declares on Android, and a secure context with the API and the permissions policy on the web. So a project or a page that lacks one fails with `unsupported` and `data.missing`.

### A plugin for a real SDK

A plugin of a real SDK, such as a store, an ad network, a sign-in service or a map, takes the same shape as these simulations, with the SDK in place of the platform APIs:

- **Calls** answer with data that needs no interface, such as `products`, `restorePurchases`, `currentUser` and `signOut`. A call that waits on the network or on the SDK registers an asynchronous handler, which the bridge times out and cancels. It fails with a typed code, such as `denied`, `cancelled` or `unsupported`.
- **Screens.** A flow that takes over the app until it ends, such as a purchase, a full-screen ad or a sign-in, is a [screen](#plugin-screens) of the plugin, opened with `handle:openScreen`. The engine covers the app while it shows, and the app gives it up with a cancel. Its end reaches the next app as `screenRestored` when the process ended while it showed.
- **Events.** Updates that the SDK sends on its own, such as a purchase that completes later, a reward or an account that signs out on another device, are events. They are retained when they may arrive before the app listens.
- **Views.** A view of the SDK that shows next to the app, such as a banner ad or a map, is an item of the overlay of the context. It sits in the safe area, with `reserve` when the app moves out of its way.
- **Media.** Camera, microphone and other media go into the video and audio streams of the context. The app draws and plays them without a frame or a block crossing Lua.
- **Declarations.** The SDK and what it needs from the project are declared in `plugin.json`, as [publish a plugin](#publish-a-plugin) describes.
- **The Lua API** wraps every method, screen and event in a function of its own, as `source/init.lua` of the demo does. So apps never write method names, and they keep the same API on every platform that the plugin supports.

### Testing without the native part

The headless platform of the engine tests loads no native parts. So `bridge.plugins()` reports the plugin with `native` set to `false`, and the Plugins tests that need it show that the native part is missing. That is how a plugin with a Lua API of its own keeps an app running where its native part is missing.

```lua
local bridge = require('haylen.bridge')

local demo = bridge.plugin('native-demo')
if not demo.native then
    print('The native part of native-demo does not run here.')
end
```
